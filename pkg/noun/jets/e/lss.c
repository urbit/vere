/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"
#include "urcrypt.h"

/* _lss_out: a blake3 output (+$output:blake3-impl:blake:crypto in
**           zuse): a node of the tree before its last compression.
*/
  typedef struct {
    c3_y cv_y[32];
    c3_y blk_y[64];
    c3_y len_y;
    c3_d ctr_d;
    c3_y fag_y;
  } _lss_out;

/* _lss_bil: the state of +builder:lss.
*/
  typedef struct {
    _lss_out  tre_u[64];                //  subtree at each height
    c3_d      lev_d;                    //  leaves so far
    c3_y      pof_y[66][32];            //  proof, in its final order
    c3_w      pof_w;                    //  hashes in [pof_y]
    c3_y*     par_y;                    //  pairs, 64 bytes a leaf
    c3_y*     has_y;                    //  whether a leaf has a pair
  } _lss_bil;

  static const c3_y _lss_iv_y[32] = {
    103, 230,   9, 106, 133, 174, 103, 187,
    114, 243, 110,  60,  58, 245,  79, 165,
    127,  82,  14,  81, 140, 104,   5, 155,
    171, 217, 131,  31,  25, 205, 224,  91
  };

#   define _lss_fag_parent  (1 << 2)
#   define _lss_fag_root    (1 << 3)

  static inline c3_w
  _lss_bits(c3_d a_d)
  {
    return ( 0 == a_d ) ? 0 : (64 - c3_lz_d(a_d));
  }

  /* _lss_chunk(): +chunk-output:blake3 of a leaf.
  */
  static void
  _lss_chunk(_lss_out* out_u, c3_y* dat_y, c3_w len_w, c3_d ctr_d)
  {
    memcpy(out_u->cv_y, _lss_iv_y, 32);
    memset(out_u->blk_y, 0, 64);
    out_u->len_y = 0;
    out_u->ctr_d = ctr_d;
    out_u->fag_y = 0;
    urcrypt_blake3_chunk_output(len_w, dat_y, out_u->cv_y, out_u->blk_y,
                                &out_u->len_y, &out_u->ctr_d, &out_u->fag_y);
  }

  /* _lss_parent(): +parent-output:blake3 of two chaining values.
  */
  static void
  _lss_parent(_lss_out* out_u, c3_y* lef_y, c3_y* rit_y)
  {
    memcpy(out_u->cv_y, _lss_iv_y, 32);
    memcpy(out_u->blk_y, lef_y, 32);
    memcpy(out_u->blk_y + 32, rit_y, 32);
    out_u->len_y = 64;
    out_u->ctr_d = 0;
    out_u->fag_y = _lss_fag_parent;
  }

  /* _lss_cv(): +output-cv:blake3.
  */
  static void
  _lss_cv(_lss_out* out_u, c3_y fag_y, c3_y* has_y)
  {
    c3_y tmp_y[64];
    urcrypt_blake3_compress(out_u->cv_y, out_u->blk_y, out_u->len_y,
                            out_u->ctr_d, out_u->fag_y | fag_y, tmp_y);
    memcpy(has_y, tmp_y, 32);
  }

  /* _lss_pair(): +add-pair:builder:lss.
  */
  static void
  _lss_pair(_lss_bil* bil_u, c3_w hit_w, c3_y* lef_y, c3_y* rit_y)
  {
    c3_d lev_d = bil_u->lev_d;

    if ( (hit_w + 1) < _lss_bits(lev_d) ) {
      c3_d i_d = lev_d - ( (lev_d & (((c3_d)1 << (hit_w + 1)) - 1))
                         + ((c3_d)1 << hit_w) );
      memcpy(bil_u->par_y + (64 * i_d), lef_y, 32);
      memcpy(bil_u->par_y + (64 * i_d) + 32, rit_y, 32);
      bil_u->has_y[i_d] = 1;
    }
    else {
      if ( 0 == bil_u->pof_w ) {
        memcpy(bil_u->pof_y[bil_u->pof_w++], lef_y, 32);
      }
      memcpy(bil_u->pof_y[bil_u->pof_w++], rit_y, 32);
    }
  }

  /* _lss_merge(): join [out_u] to the subtree at [hit_w].
  */
  static void
  _lss_merge(_lss_bil* bil_u, c3_w hit_w, _lss_out* out_u)
  {
    c3_y lef_y[32], rit_y[32];

    _lss_cv(&bil_u->tre_u[hit_w], 0, lef_y);
    _lss_cv(out_u, 0, rit_y);
    _lss_pair(bil_u, hit_w, lef_y, rit_y);
    _lss_parent(out_u, lef_y, rit_y);
  }

  u3_noun
  u3qe_lss_build(u3_atom wid, u3_atom dat)
  {
    c3_d wid_d;

    //  an empty message is one hash and no tree: leave it to the hoon
    //
    if (  (c3n == u3r_safe_chub(wid, &wid_d))
       || (0 == wid_d) )
    {
      return u3_none;
    }

    c3_d      lev_d = (wid_d + 1023) >> 10;
    c3_d      met_d = u3r_met(3, dat);
    c3_y*     dat_y;
    c3_y      one_y[sizeof(u3_noun)];
    _lss_bil* bil_u = u3a_malloc(sizeof(*bil_u));

    bil_u->lev_d = 0;
    bil_u->pof_w = 0;
    bil_u->par_y = u3a_malloc(64 * lev_d);
    bil_u->has_y = u3a_calloc(lev_d, 1);

    //  an indirect atom's buffer is its bytes, low byte first: hash them
    //  where they are (see jets/e/shax.c). the atom may be a clob.
    //
    //    XX assumes little-endian
    //
    if ( c3n == u3a_is_cat(dat) ) {
      dat_y = (c3_y*)((u3a_atom*)u3a_to_ptr(dat))->buf_w;
    }
    else {
      memset(one_y, 0, sizeof(one_y));
      u3r_bytes(0, sizeof(one_y), one_y, dat);
      dat_y = one_y;
    }

    //  +build:lss: every leaf, in order (+add-leaf:builder:lss)
    //
    {
      c3_d off_d;
      c3_y pad_y[1024];

      for ( off_d = 0; off_d < wid_d; off_d += 1024 ) {
        c3_w     len_w = (c3_w)c3_min((c3_d)1024, wid_d - off_d);
        c3_y*    lef_y;
        c3_w     hit_w = 0;
        _lss_out out_u;

        //  [wid] may reach past the atom's last byte: the rest is zeros
        //
        if ( (off_d + len_w) <= met_d ) {
          lef_y = dat_y + off_d;
        }
        else {
          memset(pad_y, 0, 1024);
          if ( off_d < met_d ) {
            memcpy(pad_y, dat_y + off_d, met_d - off_d);
          }
          lef_y = pad_y;
        }

        _lss_chunk(&out_u, lef_y, len_w, bil_u->lev_d);

        while ( bil_u->lev_d & ((c3_d)1 << hit_w) ) {
          _lss_merge(bil_u, hit_w, &out_u);
          hit_w++;
        }
        bil_u->tre_u[hit_w] = out_u;
        bil_u->lev_d++;
      }
    }

    //  +finalize:builder:lss
    //
    u3_noun rut;
    {
      c3_w     hit_w = c3_tz_d(lev_d);
      c3_w     top_w = _lss_bits(lev_d);
      _lss_out out_u = bil_u->tre_u[hit_w];
      c3_y     rut_y[32];

      for ( hit_w++; hit_w != top_w; hit_w++ ) {
        if ( lev_d & ((c3_d)1 << hit_w) ) {
          _lss_merge(bil_u, hit_w, &out_u);
        }
      }
      _lss_cv(&out_u, _lss_fag_root, rut_y);
      rut = u3i_bytes(32, rut_y);
    }

    u3_noun pof = u3_nul;
    {
      c3_w i_w = bil_u->pof_w;
      while ( i_w-- ) {
        pof = u3nc(u3i_bytes(32, bil_u->pof_y[i_w]), pof);
      }
    }

    u3_noun pas = u3_nul;
    {
      c3_d i_d = lev_d;
      while ( i_d-- ) {
        if ( bil_u->has_y[i_d] ) {
          c3_y* par_y = bil_u->par_y + (64 * i_d);
          pas = u3nc(u3nt(u3_nul, u3i_bytes(32, par_y),
                                  u3i_bytes(32, par_y + 32)),
                     pas);
        }
        else {
          pas = u3nc(u3_nul, pas);
        }
      }
    }

    u3a_free(bil_u->has_y);
    u3a_free(bil_u->par_y);
    u3a_free(bil_u);

    return u3nt(rut, pof, pas);
  }

  u3_noun
  u3we_lss_build(u3_noun cor)
  {
    u3_noun wid, dat;

    if (  (c3n == u3r_cell(u3x_at(u3x_sam, cor), &wid, &dat))
       || (c3n == u3ud(wid))
       || (c3n == u3ud(dat)) )
    {
      return u3m_bail(c3__exit);
    }
    return u3qe_lss_build(wid, dat);
  }
