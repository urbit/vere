/// @file

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "bao.h"
#include "blake3_impl.h"
#include "error.h"

#include <errno.h>
#include <string.h>
#include <unistd.h>

const uint32_t u3_bao_b3_iv[8] = {
  0x6A09E667u, 0xBB67AE85u, 0x3C6EF372u, 0xA54FF53Au,
  0x510E527Fu, 0x9B05688Cu, 0x1F83D9ABu, 0x5BE0CD19u
};

#define _B3_CHUNK_START 1u
#define _B3_CHUNK_END   2u
#define _B3_PARENT      4u
#define _B3_ROOT        8u
#define _BAO_IO_CHUNK   ((size_t)1u << 30)

/* u3_bao_write_all(): write [len_i] bytes to [fd_i], retrying EINTR.
*/
c3_i
u3_bao_write_all(c3_i fd_i, const void* buf_v, size_t len_i)
{
  const c3_y* p_y   = buf_v;
  size_t      off_i = 0;

  while ( off_i < len_i ) {
    size_t  ask_i = c3_min(len_i - off_i, _BAO_IO_CHUNK);
    ssize_t w_i   = write(fd_i, p_y + off_i, ask_i);
    if ( w_i < 0 ) {
      if ( EINTR == errno ) continue;
      return -errno;
    }
    if ( 0 == w_i ) return -EIO;
    off_i += (size_t)w_i;
  }
  return 0;
}

/* u3_bao_pwrite_all(): write [len_i] bytes to [fd_i] at [off_d], retrying EINTR.
*/
c3_i
u3_bao_pwrite_all(c3_i fd_i, const void* buf_v, size_t len_i, c3_d off_d)
{
  const c3_y* p_y   = buf_v;
  size_t      put_i = 0;

  while ( put_i < len_i ) {
    size_t  ask_i = c3_min(len_i - put_i, _BAO_IO_CHUNK);
    ssize_t w_i   = pwrite(fd_i, p_y + put_i, ask_i, (off_t)(off_d + put_i));
    if ( w_i < 0 ) {
      if ( EINTR == errno ) continue;
      return -errno;
    }
    if ( 0 == w_i ) return -EIO;
    put_i += (size_t)w_i;
  }
  return 0;
}

/* u3_bao_pread_all(): read [len_i] bytes from [fd_i] at [off_d], retrying EINTR.
*/
c3_i
u3_bao_pread_all(c3_i fd_i, void* buf_v, size_t len_i, c3_d off_d)
{
  c3_y*  p_y   = buf_v;
  size_t got_i = 0;

  while ( got_i < len_i ) {
    size_t  ask_i = c3_min(len_i - got_i, _BAO_IO_CHUNK);
    ssize_t r_i   = pread(fd_i, p_y + got_i, ask_i, (off_t)(off_d + got_i));
    if ( r_i < 0 ) {
      if ( EINTR == errno ) continue;
      return -errno;
    }
    if ( 0 == r_i ) return -EIO;
    got_i += (size_t)r_i;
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

  memcpy(cv, u3_bao_b3_iv, sizeof(cv));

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
  blake3_compress_xof(u3_bao_b3_iv, blk, 64, 0,
                      (uint8_t)(_B3_PARENT | (is_root ? _B3_ROOT : 0)), xof);
  memcpy(out, xof, 32);
}

/* u3_bao_vu_cv(): compute BLAKE3 CV for one <= 64 KiB verification unit.
*/
void
u3_bao_vu_cv(const c3_y* data, size_t len, c3_d vu_idx,
             bool is_root, c3_y out_cv[32])
{
  u3_assert(len <= U3_BAO_VU_SIZE);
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
    blake3_hash_many(ptrs, full_c, 16, u3_bao_b3_iv, base_c, true, 0,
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

/* u3_bao_extract_batch_proof(): extract leaf CVs and ancestor siblings for an
**   aligned 8-VU batch starting at [batch_idx * U3_BAO_BATCH_VUS].
*/
bool
u3_bao_extract_batch_proof(int bao_fd, const uint8_t* bao_mem,
                           size_t bao_mem_len, size_t n_units,
                           const uint8_t root[32], size_t batch_idx,
                           uint8_t out_leaves[U3_BAO_BATCH_VUS * 32],
                           uint8_t* out_leaf_cnt,
                           uint8_t out_sibs[U3_BAO_MAX_SIBS * 32],
                           uint8_t* out_sib_cnt)
{
  if ( (0 == n_units) || !root || !out_leaves || !out_leaf_cnt ||
       !out_sibs || !out_sib_cnt )
  {
    return false;
  }
  if ( batch_idx > ((n_units - 1) / U3_BAO_BATCH_VUS) ) return false;

  size_t vu0   = batch_idx * U3_BAO_BATCH_VUS;
  size_t exp_k = n_units - vu0;
  if ( exp_k > U3_BAO_BATCH_VUS ) exp_k = U3_BAO_BATCH_VUS;
  size_t vu1   = vu0 + exp_k - 1;

  size_t  pair_idx = 0;
  size_t  lo       = 0;
  size_t  count    = n_units;
  bool    is_root  = true;
  uint8_t exp_cv[32];
  uint8_t sib_cnt  = 0;
  memcpy(exp_cv, root, 32);

  while ( count > exp_k ) {
    if ( sib_cnt >= U3_BAO_MAX_SIBS ) return false;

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

    if ( vu0 < mid ) {
      memcpy(out_sibs + sib_cnt * 32, pair + 32, 32);
      pair_idx += 1;
      count     = lc;
      memcpy(exp_cv, pair, 32);
    }
    else {
      memcpy(out_sibs + sib_cnt * 32, pair, 32);
      pair_idx += lc;
      lo        = mid;
      count    -= lc;
      memcpy(exp_cv, pair + 32, 32);
    }
    sib_cnt++;
    is_root = false;
  }

  if ( (lo != vu0) || (count != exp_k) ) return false;

  if ( 1 == count ) {
    memcpy(out_leaves, exp_cv, 32);
  }
  else if ( !_verify_rec(bao_fd, bao_mem, bao_mem_len, pair_idx, lo, count,
                         is_root, exp_cv, vu0, vu1, out_leaves) )
  {
    return false;
  }

  *out_leaf_cnt = (uint8_t)exp_k;
  *out_sib_cnt  = sib_cnt;
  return true;
}

/* u3_bao_verify_batch_proof(): verify leaf CVs and ancestor siblings for an
**   aligned 8-VU batch against [root].
*/
bool
u3_bao_verify_batch_proof(size_t n_units, const uint8_t root[32],
                          size_t batch_idx,
                          const uint8_t* leaves, uint8_t leaf_cnt,
                          const uint8_t* sibs, uint8_t sib_cnt)
{
  if ( (0 == n_units) || !root || !leaves || (sib_cnt && !sibs) ) return false;
  if ( batch_idx > ((n_units - 1) / U3_BAO_BATCH_VUS) ) return false;

  size_t vu0   = batch_idx * U3_BAO_BATCH_VUS;
  size_t exp_k = n_units - vu0;
  if ( exp_k > U3_BAO_BATCH_VUS ) exp_k = U3_BAO_BATCH_VUS;
  if ( leaf_cnt != exp_k ) return false;

  bool    went_right[U3_BAO_MAX_SIBS];
  size_t  lo    = 0;
  size_t  count = n_units;
  uint8_t depth = 0;

  while ( count > exp_k ) {
    if ( depth >= U3_BAO_MAX_SIBS ) return false;
    size_t lc  = _left_pow2(count);
    size_t mid = lo + lc;
    if ( vu0 < mid ) {
      went_right[depth++] = false;
      count = lc;
    }
    else {
      went_right[depth++] = true;
      lo    = mid;
      count -= lc;
    }
  }

  if ( (lo != vu0) || (count != exp_k) || (sib_cnt != depth) ) return false;

  uint8_t cur[32];
  size_t  cursor = 0;
  _build_rec(leaves, leaf_cnt, (0 == depth), NULL, &cursor, cur);

  for ( int d = (int)depth - 1; d >= 0; d-- ) {
    bool is_root = (0 == d);
    if ( went_right[d] ) {
      _parent_cv(sibs + (size_t)d * 32, cur, is_root, cur);
    }
    else {
      _parent_cv(cur, sibs + (size_t)d * 32, is_root, cur);
    }
  }

  return 0 == memcmp(cur, root, 32);
}
