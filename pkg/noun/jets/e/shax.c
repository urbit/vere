/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"
#include "urcrypt.h"
#include <nettle/sha2.h>


  /* _cqe_sha_done(): the bytes hashed are done with.
  */
  static void
  _cqe_sha_done(c3_y* fre_y)
  {
    if ( fre_y ) {
      u3a_free(fre_y);
    }
  }

  /*  a far atom is hashed a piece at a time, as its bytes are read:
  **  [len_d] bytes of it, zeros past its end. urcrypt's are the same
  **  hashes, of bytes all in one place.
  */
  static c3_o
  _cqe_sha_256_scan(void* ptr_v, const c3_y* byt_y, c3_d len_d)
  {
    sha256_update(ptr_v, len_d, byt_y);
    return c3y;
  }

  static c3_o
  _cqe_sha_512_scan(void* ptr_v, const c3_y* byt_y, c3_d len_d)
  {
    sha512_update(ptr_v, len_d, byt_y);
    return c3y;
  }

  /* _cqe_sha_far(): the spans of [len_d] bytes of [dat], if it's a far
  **   atom: at [spa_u], which holds one more than an atom can have, for
  **   zeros past its end. produces their count, or 0.
  */
  static c3_w
  _cqe_sha_far(u3_atom dat, c3_d len_d, u3f_span* spa_u)
  {
    if ( c3y == u3a_is_pug(dat) ) {
      u3a_atom* vat_u = u3a_to_ptr(dat);

      if ( u3a_atom_far(vat_u) ) {
        u3a_far* far_u = u3a_far_of(vat_u);
        c3_w     num_w = (c3_w)far_u->num_d;
        c3_d     hav_d = 0;
        c3_w     i_w;

        for ( i_w = 0; (i_w < num_w) && (hav_d < len_d); i_w++ ) {
          spa_u[i_w] = far_u->spa_u[i_w];
          spa_u[i_w].len_d = c3_min(spa_u[i_w].len_d, len_d - hav_d);
          hav_d += spa_u[i_w].len_d;
        }

        if ( hav_d < len_d ) {
          memset(&spa_u[i_w], 0, sizeof(*spa_u));
          spa_u[i_w++].len_d = len_d - hav_d;
        }
        return i_w;
      }
    }
    return 0;
  }

  /* _cqe_sha_256(), _cqe_sha_512(): hash [len_d] bytes of [dat].
  */
  static void
  _cqe_sha_256(u3_atom dat, c3_d len_d, c3_y* out_y)
  {
    u3f_span spa_u[u3f_span_max + 1];
    c3_w     num_w = _cqe_sha_far(dat, len_d, spa_u);

    if ( num_w ) {
      struct sha256_ctx ctx_u;

      sha256_init(&ctx_u);

      if ( c3n == u3f_scan(spa_u, num_w, _cqe_sha_256_scan, &ctx_u) ) {
        u3m_bail(c3__fail);
      }
      sha256_digest(&ctx_u, out_y);
    }
    else {
      c3_y*       fre_y;
      const c3_y* dat_y = u3r_bytes_lend(dat, len_d, &fre_y);

      urcrypt_shay(dat_y, len_d, out_y);
      _cqe_sha_done(fre_y);
    }
  }

  static void
  _cqe_sha_512(u3_atom dat, c3_d len_d, c3_y* out_y)
  {
    u3f_span spa_u[u3f_span_max + 1];
    c3_w     num_w = _cqe_sha_far(dat, len_d, spa_u);

    if ( num_w ) {
      struct sha512_ctx ctx_u;

      sha512_init(&ctx_u);

      if ( c3n == u3f_scan(spa_u, num_w, _cqe_sha_512_scan, &ctx_u) ) {
        u3m_bail(c3__fail);
      }
      sha512_digest(&ctx_u, out_y);
    }
    else {
      c3_y*       fre_y;
      const c3_y* dat_y = u3r_bytes_lend(dat, len_d, &fre_y);

      urcrypt_shal(dat_y, len_d, out_y);
      _cqe_sha_done(fre_y);
    }
  }

  static u3_atom
  _cqe_shay(u3_atom wid,
            u3_atom dat)
  {
    c3_d len_d;
    if ( c3n == u3r_safe_chub(wid, &len_d) ) {
      return u3m_bail(c3__fail);
    }
    else {
      c3_y out_y[32];

      _cqe_sha_256(dat, len_d, out_y);
      return u3i_bytes(32, out_y);
    }
  }

  static u3_atom
  _cqe_shax(u3_atom a)
  {
    c3_y out_y[32];

    _cqe_sha_256(a, u3r_met_d(3, a), out_y);
    return u3i_bytes(32, out_y);
  }

  static u3_atom
  _cqe_shal(u3_atom wid,
            u3_atom dat)
  {
    c3_d len_d;
    if ( c3n == u3r_safe_chub(wid, &len_d) ) {
      return u3m_bail(c3__fail);
    }
    else {
      c3_y out_y[64];

      _cqe_sha_512(dat, len_d, out_y);
      return u3i_bytes(64, out_y);
    }
  }

  static u3_atom
  _cqe_shas(u3_atom sal,
            u3_atom ruz)
  {
    c3_w sal_w, ruz_w;
    c3_y *sal_y, *ruz_y, out_y[32];

    sal_y = u3r_bytes_all(&sal_w, sal);
    ruz_y = u3r_bytes_all(&ruz_w, ruz);
    urcrypt_shas(sal_y, sal_w, ruz_y, ruz_w, out_y);
    u3a_free(sal_y);
    u3a_free(ruz_y);
    return u3i_bytes(32, out_y);
  }

  u3_noun
  u3we_shax(u3_noun cor)
  {
    u3_noun a;

    if ( (u3_none == (a = u3r_at(u3x_sam, cor))) ||
         (c3n == u3ud(a)) )
    {
      return u3m_bail(c3__exit);
    } else {
      return _cqe_shax(a);
    }
  }

  u3_noun
  u3we_shay(u3_noun cor)
  {
    u3_noun a, b;

    if ( (u3_none == (a = u3r_at(u3x_sam_2, cor))) ||
         (u3_none == (b = u3r_at(u3x_sam_3, cor))) ||
         (c3n == u3ud(a)) ||
         (c3n == u3ud(b)) )
    {
      return u3m_bail(c3__exit);
    } else {
      return _cqe_shay(a, b);
    }
  }

  u3_noun
  u3we_shal(u3_noun cor)
  {
    u3_noun a, b;

    if ( (u3_none == (a = u3r_at(u3x_sam_2, cor))) ||
         (u3_none == (b = u3r_at(u3x_sam_3, cor))) ||
         (c3n == u3ud(a)) ||
         (c3n == u3ud(b)) )
    {
      return u3m_bail(c3__exit);
    } else {
      return _cqe_shal(a, b);
    }
  }

  u3_noun
  u3we_shas(u3_noun cor)
  {
    u3_noun sal, ruz;

    if ( (u3_none == (sal = u3r_at(u3x_sam_2, cor))) ||
         (u3_none == (ruz = u3r_at(u3x_sam_3, cor))) ||
         (c3n == u3ud(sal)) ||
         (c3n == u3ud(ruz)) )
    {
      return u3m_bail(c3__exit);
    } else {
      return _cqe_shas(sal, ruz);
    }
  }

  static u3_noun
  _og_list(u3_noun a,
           u3_noun b,
           u3_noun c)
  {
    u3_noun l = u3_nul;

    if ( !_(u3a_is_cat(b)) ) {
      return u3m_bail(c3__fail);
    }
    while ( 0 != b ) {
      u3_noun x = u3qc_mix(a, c);
      u3_noun y = u3qc_mix(b, x);
      u3_noun d = _cqe_shas(c3_s4('o','g','-','b'), y);
      u3_noun m;

      u3z(x); u3z(y);

      if ( b < 256 ) {
        u3_noun e = u3qc_end(0, b, d);

        u3z(d);
        m = u3nc(b, e);
        b = 0;
      } else {
        m = u3nc(256, d);
        c = d;

        b -= 256;
      }
      l = u3nc(m, l);
    }
    return u3kb_flop(l);
  }

  u3_noun
  u3qeo_raw(u3_atom a,
            u3_atom b)
  {
    u3_noun x = u3qc_mix(b, a);
    u3_noun c = _cqe_shas(c3_s4('o','g','-','a'), x);
    u3_noun l = _og_list(a, b, c);
    u3_noun r = u3qc_can(0, l);

    u3z(l);
    u3z(c);
    u3z(x);

    return r;
  }

  u3_noun
  u3weo_raw(u3_noun cor)
  {
    u3_noun a, b;

    b = u3h(u3t(cor));
    a = u3h(u3t(u3t(u3t(cor))));
    return u3qeo_raw(a, b);
  }
