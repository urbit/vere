/// @file

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "bao.h"

#ifdef U3_OS_windows
#include "c3/portable.h"
#endif

#include <errno.h>
#include <string.h>
#include <unistd.h>

extern void blake3_hash_many(const uint8_t* const* inputs,
                             size_t                num_inputs,
                             size_t                blocks,
                             const uint32_t        key[8],
                             uint64_t              counter,
                             bool                  increment_counter,
                             uint8_t               flags,
                             uint8_t               flags_start,
                             uint8_t               flags_end,
                             uint8_t*              out);

extern void blake3_compress_xof(const uint32_t cv[8],
                                const uint8_t  block[64],
                                uint8_t        block_len,
                                uint64_t       counter,
                                uint8_t        flags,
                                uint8_t        out[64]);

static const uint32_t _B3_IV[8] = {
  0x6A09E667u, 0xBB67AE85u, 0x3C6EF372u, 0xA54FF53Au,
  0x510E527Fu, 0x9B05688Cu, 0x1F83D9ABu, 0x5BE0CD19u
};

#define _B3_CHUNK_START 1u
#define _B3_CHUNK_END   2u
#define _B3_PARENT      4u
#define _B3_ROOT        8u

/* u3_bao_write_all(): write [len] bytes to [fd], retrying EINTR.
*/
int
u3_bao_write_all(int fd, const void* buf, size_t len)
{
  const uint8_t* p = buf;
  size_t off = 0;

  while ( off < len ) {
    ssize_t w = write(fd, p + off, len - off);
    if ( w < 0 ) {
      if ( EINTR == errno ) continue;
      return -errno;
    }
    off += (size_t)w;
  }
  return 0;
}

/* u3_bao_pread_all(): read [len] bytes from [fd] at [off], retrying EINTR.
*/
int
u3_bao_pread_all(int fd, void* buf, size_t len, uint64_t off)
{
  uint8_t* p = buf;
  size_t got = 0;

  while ( got < len ) {
    ssize_t r = pread(fd, p + got, len - got, (off_t)(off + got));
    if ( r < 0 ) {
      if ( EINTR == errno ) continue;
      return -errno;
    }
    if ( 0 == r ) return -EIO;
    got += (size_t)r;
  }
  return 0;
}

static inline uint32_t
_le32(const uint8_t* p)
{
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline size_t
_left_pow2(size_t n)
{
  return (size_t)1 << (63 - __builtin_clzll((unsigned long long)(n - 1)));
}

/* _chunk_cv(): compute BLAKE3 chaining value for one <= 1 KiB chunk.
*/
static void
_chunk_cv(const uint8_t* chunk, size_t len, uint64_t ctr,
          bool is_root, uint8_t out[32])
{
  uint32_t cv[8];
  uint8_t  xof[64];
  size_t   off = 0;

  memcpy(cv, _B3_IV, sizeof(cv));

  do {
    size_t  take = (len - off > 64u) ? 64u : (len - off);
    bool    lst  = (off + take == len);
    uint8_t blk[64];

    if ( take == 64u ) {
      memcpy(blk, chunk + off, 64u);
    }
    else {
      memset(blk, 0, 64u);
      if ( take > 0 ) memcpy(blk, chunk + off, take);
    }

    uint8_t fl = ((0 == off) ? _B3_CHUNK_START : 0) |
                 (lst ? _B3_CHUNK_END : 0) |
                 ((lst && is_root) ? _B3_ROOT : 0);
    blake3_compress_xof(cv, blk, (uint8_t)take, ctr, fl, xof);

    if ( lst ) {
      memcpy(out, xof, 32);
    }
    else {
      for ( int i = 0; i < 8; i++ ) {
        cv[i] = _le32(xof + i * 4);
      }
    }
    off += take;
  } while ( off < len );
}

/* _parent_cv(): compute BLAKE3 parent chaining value from left and right CVs.
*/
static inline void
_parent_cv(const uint8_t l[32], const uint8_t r[32],
           bool is_root, uint8_t out[32])
{
  uint8_t blk[64], xof[64];
  memcpy(blk,      l, 32);
  memcpy(blk + 32, r, 32);
  blake3_compress_xof(_B3_IV, blk, 64, 0,
                      (uint8_t)(_B3_PARENT | (is_root ? _B3_ROOT : 0)), xof);
  memcpy(out, xof, 32);
}

/* u3_bao_vu_cv(): compute BLAKE3 CV for one <= 64 KiB verification unit.
*/
void
u3_bao_vu_cv(const uint8_t* data, size_t len, uint64_t vu_idx,
             bool is_root, uint8_t out_cv[32])
{
  if ( 0 == len ) {
    _chunk_cv(NULL, 0, 0, is_root, out_cv);
    return;
  }

  uint64_t base_c = vu_idx * 64ULL;
  size_t   full_c = len / 1024u;
  size_t   tail   = len % 1024u;
  size_t   n_c    = full_c + (tail ? 1u : 0u);

  if ( 1 == n_c ) {
    _chunk_cv(data, len, base_c, is_root, out_cv);
    return;
  }

  uint8_t        cvs[64 * 32];
  const uint8_t* ptrs[64];

  if ( full_c > 0 ) {
    for ( size_t i = 0; i < full_c; i++ ) {
      ptrs[i] = data + i * 1024u;
    }
    blake3_hash_many(ptrs, full_c, 16, _B3_IV, base_c, true, 0,
                     _B3_CHUNK_START, _B3_CHUNK_END, cvs);
  }
  if ( tail > 0 ) {
    _chunk_cv(data + full_c * 1024u, tail, base_c + full_c, false,
              cvs + full_c * 32);
  }

  uint8_t stk[8][32];
  int sp = 0;

  for ( size_t i = 0; i < n_c; i++ ) {
    uint8_t cur[32];
    memcpy(cur, cvs + i * 32, 32);
    for ( size_t t = i + 1; (0 == (t & 1u)) && (sp > 0); t >>= 1 ) {
      _parent_cv(stk[sp - 1], cur,
                 is_root && (i + 1 == n_c) && (sp == 1), cur);
      sp--;
    }
    memcpy(stk[sp++], cur, 32);
  }
  while ( sp > 1 ) {
    _parent_cv(stk[sp - 2], stk[sp - 1], is_root && (sp == 2), stk[sp - 2]);
    sp--;
  }
  memcpy(out_cv, stk[0], 32);
}

static void
_build_rec(const uint8_t* leaves, size_t count, bool is_root,
           uint8_t* pairs, size_t* cursor, uint8_t out_cv[32])
{
  if ( 1 == count ) {
    memcpy(out_cv, leaves, 32);
    return;
  }

  size_t  slot = (*cursor)++;
  size_t  lc   = _left_pow2(count);
  uint8_t lcv[32], rcv[32];

  _build_rec(leaves,           lc,         false, pairs, cursor, lcv);
  _build_rec(leaves + lc * 32, count - lc, false, pairs, cursor, rcv);

  if ( pairs ) {
    memcpy(pairs + slot * 64,      lcv, 32);
    memcpy(pairs + slot * 64 + 32, rcv, 32);
  }
  _parent_cv(lcv, rcv, is_root, out_cv);
}

/* u3_bao_build_tree(): build preorder Bao pair array and root from leaf CVs.
*/
void
u3_bao_build_tree(const uint8_t* leaf_cvs, size_t n_units,
                  uint8_t* out_pairs, uint8_t out_root[32])
{
  if ( 0 == n_units ) return;
  if ( 1 == n_units ) {
    memcpy(out_root, leaf_cvs, 32);
    return;
  }

  size_t cursor = 0;
  _build_rec(leaf_cvs, n_units, true, out_pairs, &cursor, out_root);
}

static bool
_verify_rec(int bao_fd, const uint8_t* bao_mem, size_t bao_mem_len,
            size_t pair_idx, size_t lo, size_t count, bool is_root,
            const uint8_t exp_cv[32], size_t vu0, size_t vu1, uint8_t* out_cvs)
{
  if ( 1 == count ) {
    memcpy(out_cvs + (lo - vu0) * 32, exp_cv, 32);
    return true;
  }

  uint8_t pair[64];
  if ( bao_mem ) {
    if ( pair_idx >= bao_mem_len / 64 ) return false;
    memcpy(pair, bao_mem + pair_idx * 64, 64);
  }
  else if ( 0 != u3_bao_pread_all(bao_fd, pair, 64,
                                  (uint64_t)pair_idx * 64ULL) )
  {
    return false;
  }

  uint8_t chk[32];
  _parent_cv(pair, pair + 32, is_root, chk);
  if ( 0 != memcmp(chk, exp_cv, 32) ) return false;

  size_t lc  = _left_pow2(count);
  size_t mid = lo + lc;

  if ( (vu0 < mid) &&
       !_verify_rec(bao_fd, bao_mem, bao_mem_len, pair_idx + 1,
                    lo, lc, false, pair, vu0, vu1, out_cvs) )
  {
    return false;
  }
  if ( (vu1 >= mid) &&
       !_verify_rec(bao_fd, bao_mem, bao_mem_len, pair_idx + lc,
                    mid, count - lc, false, pair + 32, vu0, vu1, out_cvs) )
  {
    return false;
  }
  return true;
}

/* u3_bao_verify_cvs(): verify Merkle paths from [root] for units [vu0..vu1].
*/
bool
u3_bao_verify_cvs(int bao_fd, const uint8_t* bao_mem, size_t bao_mem_len,
                  size_t n_units, const uint8_t root[32],
                  size_t vu0, size_t vu1, uint8_t* out_cvs)
{
  if ( (0 == n_units) || (vu0 > vu1) || (vu1 >= n_units) ) return false;
  if ( 1 == n_units ) {
    memcpy(out_cvs, root, 32);
    return true;
  }
  return _verify_rec(bao_fd, bao_mem, bao_mem_len, 0, 0, n_units, true,
                     root, vu0, vu1, out_cvs);
}
