/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"


  u3_noun
  u3qc_cut(u3_atom a,
           u3_atom b,
           u3_atom c,
           u3_atom d)
  {
    c3_w b_w, c_w;
    if ( !_(u3a_is_cat(a)) || (a >= 64) ) {
      return u3m_bail(c3__fail);
    }

    //  whole bytes of a far atom: a slice, with nothing copied
    //
    if ( (a >= 3) && u3r_is_far(d) ) {
      c3_d off_d, len_d;

      u3r_bloq_bytes((c3_g)a, b, &off_d);
      u3r_bloq_bytes((c3_g)a, c, &len_d);
      return u3i_far_cut(d, off_d, len_d);
    }
    //  blocks longer than a word: as their bytes
    //
    else if ( a >= u3a_word_bits ) {
      c3_d    off_d, len_d;
      u3_atom off, len, pro;

      u3r_bloq_bytes((c3_g)a, b, &off_d);
      u3r_bloq_bytes((c3_g)a, c, &len_d);

      off = u3i_chub(off_d);
      len = u3i_chub(len_d);
      pro = u3qc_cut(3, off, len, d);
      u3z(off); u3z(len);
      return pro;
    }

    {
      c3_g a_g   = a;
      c3_w len_w = u3r_met(a_g, d);

      //  .len_w always fits a word: an offset that doesn't starts past
      //  the end of .d, and a width that doesn't runs past it
      //
      if ( !_(u3r_safe_word(b, &b_w)) || (b_w >= len_w) ) {
        return 0;
      }
      //  .b_w < .len_w here, so this can't wrap like .b_w + .c_w
      //
      if ( !_(u3r_safe_word(c, &c_w)) || (c_w > len_w - b_w) ) {
        c_w = len_w - b_w;
      }
      if ( 0 == c_w ) {
        return 0;
      }
      if ( (b_w == 0) && (c_w == len_w) ) {
        return u3k(d);
      }
      else {
        u3i_slab sab_u;
        u3i_slab_init(&sab_u, a_g, c_w);

        u3r_chop(a_g, b_w, c_w, 0, sab_u.buf_w, d);

        return u3i_slab_mint(&sab_u);
      }
    }
  }
  u3_noun
  u3wc_cut(u3_noun cor)
  {
    u3_noun a, b, c, d;

    a = u3h(u3h(u3t(cor)));
    b = u3h(u3h(u3t(u3h(u3t(cor)))));
    c = u3t(u3h(u3t(u3h(u3t(cor)))));
    d = u3t(u3t(u3h(u3t(cor))));

    if ( (c3n == u3ud(a)) ||
         (c3n == u3ud(b)) ||
         (c3n == u3ud(c)) ||
         (c3n == u3ud(d)) )
    {
      return u3m_bail(c3__exit);
    } else {
      return u3qc_cut(a, b, c, d);
    }
  }

