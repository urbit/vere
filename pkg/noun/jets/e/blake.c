/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"
#include "urcrypt.h"
#include "blake3.h"

  static u3_atom
  _cqe_blake2b(u3_atom wid, u3_atom dat,
             u3_atom wik, u3_atom dak,
             u3_atom out)
  {
    c3_w wid_w;
    if ( !u3r_word_fit(&wid_w, wid) ) {
      // impossible to represent an atom this large
      return u3m_bail(c3__fail);
    }
    else {
      // the hoon adjusts these widths to its liking
      int err;
      c3_y  out_y[64], dak_y[64];
      c3_w  wik_w = c3_min(wik, 64),
            out_w = c3_max(1, c3_min(out, 64));
      c3_y *dat_y = u3r_bytes_alloc(0, wid_w, dat);

      u3r_bytes(0, wik_w, dak_y, dak);
      err = urcrypt_blake2(wid_w, dat_y, wik_w, dak_y, out_w, out_y);
      u3a_free(dat_y);

      if ( 0 == err ) {
        return u3i_bytes(out_w, out_y);
      }
      else {
        return u3_none;
      }
    }
  }

  u3_noun
  u3we_blake2b(u3_noun cor)
  {
    u3_noun msg, key, out, wid, dat, wik, dak;

    msg = u3h(u3h(u3t(cor)));
    key = u3h(u3t(u3h(u3t(cor))));
    out = u3t(u3t(u3h(u3t(cor))));
    wid = u3h(msg);
    dat = u3t(msg);
    wik = u3h(key);
    dak = u3t(key);

    if ( u3ud(wid) || u3ud(dat) || u3ud(wik) || u3ud(dak) || u3ud(out) )
    {
      return u3m_bail(c3__exit);
    } else {
      return u3l_punt("blake2b", _cqe_blake2b(wid, dat, wik, dak, out));
    }
  }

  //  blake3's first chaining value, and its flags (see +blake3 in zuse)
  //
  static const c3_y _cqe_blake3_iv_y[32] = {
    0x67, 0xe6, 0x09, 0x6a, 0x85, 0xae, 0x67, 0xbb,
    0x72, 0xf3, 0x6e, 0x3c, 0x3a, 0xf5, 0x4f, 0xa5,
    0x7f, 0x52, 0x0e, 0x51, 0x8c, 0x68, 0x05, 0x9b,
    0xab, 0xd9, 0x83, 0x1f, 0x19, 0xcd, 0xe0, 0x5b
  };

# define _cqe_blake3_parent  (1 << 2)
# define _cqe_blake3_root    (1 << 3)
# define _cqe_blake3_keyed   (1 << 4)

  static c3_o
  _cqe_blake3_scan(void* ptr_v, const c3_y* byt_y, c3_d len_d)
  {
    blake3_hasher_update(ptr_v, byt_y, len_d);
    return c3y;
  }

  static u3_atom
  _cqe_blake3_hash(u3_atom wid, u3_atom dat,
             u3_atom key, u3_atom flags, u3_atom out)
  {
    c3_w wid_w, out_w;
    c3_d wid_d;

    //  a far message (see far.h) is hashed a piece at a time, as its
    //  bytes are read: plainly or with a key, which is all the library
    //  hashes that way
    //
    if (  (c3y == u3r_safe_chub(wid, &wid_d))
       && u3r_word_fit(&out_w, out)
       && (u3r_met_d(3, dat) <= wid_d)
       && (u3r_met(3, key) <= 32) )
    {
      u3f_span spa_u[u3f_span_max + 1];
      c3_w     num_w = u3r_spans(dat, wid_d, spa_u);
      c3_y     key_y[32];
      c3_o     iv_o;

      u3r_bytes(0, 32, key_y, key);
      iv_o = __(0 == memcmp(key_y, _cqe_blake3_iv_y, 32));

      if (  num_w
         && (  ((0 == flags) && _(iv_o))
            || (_cqe_blake3_keyed == flags) ) )
      {
        blake3_hasher has_u;
        u3i_slab      sab_u;

        if ( 0 == flags ) {
          blake3_hasher_init(&has_u);
        }
        else {
          blake3_hasher_init_keyed(&has_u, key_y);
        }

        if ( c3n == u3f_scan(spa_u, num_w, _cqe_blake3_scan, &has_u) ) {
          return u3m_bail(c3__fail);
        }

        u3i_slab_bare(&sab_u, 3, out_w);
        sab_u.buf_w[sab_u.len_w - 1] = 0;
        blake3_hasher_finalize(&has_u, sab_u.buf_y, out_w);
        return u3i_slab_mint(&sab_u);
      }
    }

    if ( !u3r_word_fit(&wid_w, wid) || !u3r_word_fit(&out_w, out) ) {
      return u3m_bail(c3__fail);
    }
    //  the formula reads data past the message's length, and 32 bits of
    //  the flags, where urcrypt takes the length's bytes and 8 bits:
    //  punt on more
    //
    else if ( (u3r_met(3, dat) > wid_w) || (u3r_met(3, flags) > 1) ) {
      return u3_none;
    }
    else {
      c3_y key_y[32];
      u3r_bytes(0, 32, key_y, key);
      c3_y flags_y = u3r_byte(0, flags);
      c3_y *dat_y = u3r_bytes_alloc(0, wid_w, dat);
      u3i_slab sab_u;
      u3i_slab_bare(&sab_u, 3, out_w);
      //  the hash writes [out_w] bytes: zero the rest of the last word,
      //  or the atom carries whatever the slab held there
      //
      sab_u.buf_w[sab_u.len_w - 1] = 0;
      c3_y* out_y = sab_u.buf_y;
      urcrypt_blake3_hash(wid_w, dat_y, key_y, flags_y, out_w, out_y);
      u3a_free(dat_y);
      return u3i_slab_mint(&sab_u);
    }
  }

  u3_noun
  u3we_blake3_hash(u3_noun cor)
  {
    u3_noun out, msg, wid, dat, sam, key, flags;

    out = u3h(u3h(u3t(cor)));
    msg = u3t(u3h(u3t(cor)));
    sam = u3h(u3t(u3t(u3t(cor))));
    wid = u3h(msg);
    dat = u3t(msg);
    key = u3h(sam);
    flags = u3t(sam);

    if ( u3ud(out) || u3ud(wid) || u3ud(dat) || u3ud(key) || u3ud(flags) )
    {
      return u3m_bail(c3__exit);
    } else {
      return u3l_punt("blake3_hash", _cqe_blake3_hash(wid, dat, key, flags, out));
    }
  }

  static u3_noun
  _cqe_blake3_chunk_output(u3_atom wid, u3_atom dat, u3_atom cv, u3_atom counter, u3_atom flags)
  {
    c3_w wid_w;
    if ( !u3r_word_fit(&wid_w, wid) ) {
      return u3m_bail(c3__fail);
    }
    //  the formula keeps data past the chunk's length, all of the flags,
    //  and all of a chaining value it doesn't compress, where urcrypt
    //  takes the length's bytes, 8 bits and 32 bytes: punt on more
    //
    else if (  (u3r_met(3, dat) > wid_w)
            || (u3r_met(3, flags) > 1)
            || (u3r_met(3, cv) > 32) )
    {
      return u3_none;
    }
    else {
      c3_y  cv_y[32], block_y[64], block_len;
      c3_y *dat_y = u3r_bytes_alloc(0, wid_w, dat);
      c3_d counter_d = u3r_chub(0, counter);
      c3_y flags_y = u3r_byte(0, flags);
      u3r_bytes(0, 32, cv_y, cv);
      urcrypt_blake3_chunk_output(wid_w, dat_y, cv_y, block_y, &block_len, &counter_d, &flags_y);
      u3a_free(dat_y);
      return u3i_cell(u3i_bytes(32, cv_y), u3i_qual(u3k(counter), u3i_bytes(64, block_y), block_len, flags_y));
    }
  }

  u3_noun
  u3we_blake3_chunk_output(u3_noun cor)
  {
    u3_noun counter, msg, wid, dat, key, flags;

    counter = u3h(u3h(u3t(cor)));
    msg = u3t(u3h(u3t(cor)));
    key = u3h(u3h(u3t(u3t(u3t(cor)))));
    flags = u3t(u3h(u3t(u3t(u3t(cor)))));
    wid = u3h(msg);
    dat = u3t(msg);

    if ( u3ud(wid) || u3ud(dat) || u3ud(key) || u3ud(flags))
    {
      return u3m_bail(c3__exit);
    } else {
      return u3l_punt("blake3_chunk_output", _cqe_blake3_chunk_output(wid, dat, key, counter, flags));
    }
  }

  static u3_weak
  _cqe_blake3_compress(u3_atom cv, u3_atom counter,
                       u3_atom block, u3_atom block_len, u3_atom flags)
  {
    //  the formula takes 32 bits of the length and of the flags, where
    //  urcrypt takes 8: punt on more
    //
    if ( (u3r_met(3, block_len) > 1) || (u3r_met(3, flags) > 1) ) {
      return u3_none;
    }
    else {
      //  and 64 bits of the counter, as an atom: not the noun
      //
      c3_y cv_y[32], block_y[64], out_y[64];
      c3_d counter_d = u3r_chub(0, counter);

      u3r_bytes(0, 32, cv_y, cv);
      u3r_bytes(0, 64, block_y, block);
      urcrypt_blake3_compress(cv_y, block_y, (c3_y)block_len, counter_d,
                              (c3_y)flags, out_y);
      return u3i_bytes(64, out_y);
    }
  }

  u3_noun
  u3we_blake3_compress(u3_noun cor)
  {
    u3_noun output = u3x_at(u3x_sam, cor);
    u3_noun cv, counter, block, block_len, flags;  // destructured output

    if ( u3r_quil(output, &cv, &counter, &block, &block_len, &flags) ||
         u3ud(cv) || u3ud(block) || u3ud(block_len) || u3ud(counter) || u3ud(flags))
    {
      return u3m_bail(c3__exit);
    } else {
      return u3l_punt("blake3_compress", _cqe_blake3_compress(cv, counter, block, block_len,  flags));
    }
  }

  /*  +build:lss (zuse): the blake3 tree of a message in leaves of 1.024
  **  bytes, as its bytes are read: the root, the proof (the hashes that
  **  come before any leaf), and for each leaf the pair of hashes that
  **  goes with it, if one does.
  */
    typedef struct {
      c3_y cv_y[32];                      //  chaining value
      c3_d cnt_d;                         //  counter
      c3_y blk_y[64];                     //  last block
      c3_y len_y;                         //  its length
      c3_y fla_y;                         //  flags
    } _lss_out;

    typedef struct {
      _lss_out tre_u[64];                 //  subtrees, by height
      c3_d     lev_d;                     //  leaves so far
      u3_noun* par;                       //  pairs, by leaf
      c3_y     pof_y[68][32];             //  proof
      c3_w     pof_w;                     //  its length
      c3_y     buf_y[1024];               //  part of a leaf
      c3_w     buf_w;                     //  its length
    } _lss_tree;

  /* _lss_bits(): the length of [num_d] in bits.
  */
  static c3_w
  _lss_bits(c3_d num_d)
  {
    c3_w bit_w = 0;

    for ( ; num_d; num_d >>= 1 ) {
      bit_w++;
    }
    return bit_w;
  }

  /* _lss_cv(): the chaining value of [out_u].
  */
  static void
  _lss_cv(_lss_out* out_u, c3_y* cv_y)
  {
    c3_y out_y[64];

    urcrypt_blake3_compress(out_u->cv_y, out_u->blk_y, out_u->len_y,
                            out_u->cnt_d, out_u->fla_y, out_y);
    memcpy(cv_y, out_y, 32);
  }

  /* _lss_join(): [out_u] becomes the parent of [tre_u] at [hit_w] and
  **   itself; their pair goes with a leaf, or to the proof.
  */
  static void
  _lss_join(_lss_tree* tre_u, c3_w hit_w, _lss_out* out_u)
  {
    c3_y par_y[64];

    _lss_cv(&tre_u->tre_u[hit_w], par_y);
    _lss_cv(out_u, par_y + 32);

    if ( (hit_w + 1) < _lss_bits(tre_u->lev_d) ) {
      c3_d     low_d = tre_u->lev_d & ((1ULL << (hit_w + 1)) - 1);
      c3_d     i_d   = tre_u->lev_d - (low_d + (1ULL << hit_w));
      //  no pairs are kept for +spine
      //
      if ( tre_u->par ) {
        u3_noun* par = &tre_u->par[i_d];

        u3z(*par);
        *par = u3nt(u3_nul, u3i_bytes(32, par_y), u3i_bytes(32, par_y + 32));
      }
    }
    else {
      if ( !tre_u->pof_w ) {
        memcpy(tre_u->pof_y[tre_u->pof_w++], par_y, 32);
      }
      memcpy(tre_u->pof_y[tre_u->pof_w++], par_y + 32, 32);
    }

    memcpy(out_u->cv_y, _cqe_blake3_iv_y, 32);
    memcpy(out_u->blk_y, par_y, 64);
    out_u->cnt_d = 0;
    out_u->len_y = 64;
    out_u->fla_y = _cqe_blake3_parent;
  }

  /* _lss_leaf(): the next leaf.
  */
  static void
  _lss_leaf(_lss_tree* tre_u, const c3_y* byt_y, c3_w len_w)
  {
    _lss_out out_u;
    c3_w     hit_w = 0;

    memcpy(out_u.cv_y, _cqe_blake3_iv_y, 32);
    out_u.cnt_d = tre_u->lev_d;
    out_u.fla_y = 0;
    urcrypt_blake3_chunk_output(len_w, (c3_y*)byt_y, out_u.cv_y,
                                out_u.blk_y, &out_u.len_y,
                                &out_u.cnt_d, &out_u.fla_y);

    while ( (tre_u->lev_d >> hit_w) & 1 ) {
      _lss_join(tre_u, hit_w++, &out_u);
    }

    tre_u->tre_u[hit_w] = out_u;
    tre_u->lev_d++;
  }

  /* _lss_scan(): bytes of the message, in order.
  */
  static c3_o
  _lss_scan(void* ptr_v, const c3_y* byt_y, c3_d len_d)
  {
    _lss_tree* tre_u = ptr_v;

    if ( tre_u->buf_w ) {
      c3_w now_w = (c3_w)c3_min(len_d, (c3_d)(1024 - tre_u->buf_w));

      memcpy(tre_u->buf_y + tre_u->buf_w, byt_y, now_w);
      tre_u->buf_w += now_w;
      byt_y += now_w;
      len_d -= now_w;

      if ( 1024 == tre_u->buf_w ) {
        _lss_leaf(tre_u, tre_u->buf_y, 1024);
        tre_u->buf_w = 0;
      }
    }

    while ( len_d >= 1024 ) {
      _lss_leaf(tre_u, byt_y, 1024);
      byt_y += 1024;
      len_d -= 1024;
    }

    if ( len_d ) {
      memcpy(tre_u->buf_y, byt_y, len_d);
      tre_u->buf_w = (c3_w)len_d;
    }
    return c3y;
  }

  /* _cqe_lss_build(): +build:lss, or +spine:lss without [par_t]: the
  **   root and the proof, and no pair for each leaf.
  */
  static u3_weak
  _cqe_lss_build(u3_atom wid, u3_atom dat, c3_t par_t)
  {
    c3_d wid_d, num_d;

    if ( c3n == u3r_safe_chub(wid, &wid_d) ) {
      return u3m_bail(c3__fail);
    }
    //  the formula's last leaf keeps data past the message's length:
    //  punt on it
    //
    else if ( u3r_met_d(3, dat) > wid_d ) {
      return u3_none;
    }
    else if ( !wid_d ) {
      c3_y out_y[32];

      urcrypt_blake3_hash(0, out_y, (c3_y*)_cqe_blake3_iv_y, 0, 32, out_y);
      return par_t ? u3nt(u3i_bytes(32, out_y), u3_nul, u3_nul)
                   : u3nc(u3i_bytes(32, out_y), u3_nul);
    }

    num_d = (wid_d + 1023) >> 10;

    if ( par_t && (num_d > (c3_w_max / sizeof(u3_noun))) ) {
      return u3m_bail(c3__meme);
    }

    {
      _lss_tree* tre_u = u3a_calloc(1, sizeof(*tre_u));
      u3f_span   spa_u[u3f_span_max + 1];
      c3_w       num_w = u3r_spans(dat, wid_d, spa_u);
      _lss_out   out_u;
      c3_y       rut_y[32];
      c3_w       hit_w, top_w;
      u3_noun    pof = u3_nul, par = u3_nul;

      tre_u->par = par_t ? u3a_calloc((c3_w)num_d, sizeof(u3_noun)) : 0;

      if ( num_w ) {
        if ( c3n == u3f_scan(spa_u, num_w, _lss_scan, tre_u) ) {
          return u3m_bail(c3__fail);
        }
      }
      else {
        c3_y*       fre_y;
        const c3_y* dat_y = u3r_bytes_lend(dat, wid_d, &fre_y);

        _lss_scan(tre_u, dat_y, wid_d);

        if ( fre_y ) {
          u3a_free(fre_y);
        }
      }

      if ( tre_u->buf_w ) {
        _lss_leaf(tre_u, tre_u->buf_y, tre_u->buf_w);
      }

      //  the subtrees left, from the least, are joined into the root
      //
      hit_w = 0;
      top_w = _lss_bits(tre_u->lev_d);

      while ( !((tre_u->lev_d >> hit_w) & 1) ) {
        hit_w++;
      }
      out_u = tre_u->tre_u[hit_w++];

      for ( ; hit_w < top_w; hit_w++ ) {
        if ( (tre_u->lev_d >> hit_w) & 1 ) {
          _lss_join(tre_u, hit_w, &out_u);
        }
      }

      out_u.fla_y |= _cqe_blake3_root;
      _lss_cv(&out_u, rut_y);

      while ( tre_u->pof_w ) {
        pof = u3nc(u3i_bytes(32, tre_u->pof_y[--tre_u->pof_w]), pof);
      }

      if ( !par_t ) {
        u3a_free(tre_u);
        return u3nc(u3i_bytes(32, rut_y), pof);
      }

      while ( num_d ) {
        par = u3nc(tre_u->par[--num_d], par);
      }

      u3a_free(tre_u->par);
      u3a_free(tre_u);

      return u3nt(u3i_bytes(32, rut_y), pof, par);
    }
  }

  u3_noun
  u3we_lss_build(u3_noun cor)
  {
    u3_noun msg = u3x_at(u3x_sam, cor);
    u3_noun wid, dat;

    if ( u3r_cell(msg, &wid, &dat) || u3ud(wid) || u3ud(dat) ) {
      return u3m_bail(c3__exit);
    }
    else {
      return u3l_punt("lss_build", _cqe_lss_build(wid, dat, 1));
    }
  }

  u3_noun
  u3we_lss_spine(u3_noun cor)
  {
    u3_noun msg = u3x_at(u3x_sam, cor);
    u3_noun wid, dat;

    if ( u3r_cell(msg, &wid, &dat) || u3ud(wid) || u3ud(dat) ) {
      return u3m_bail(c3__exit);
    }
    else {
      return u3l_punt("lss_spine", _cqe_lss_build(wid, dat, 0));
    }
  }
