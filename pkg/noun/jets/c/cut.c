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
    c3_g a_g;
    c3_w dif_w, b_w, c_w;

    u3r_bloq_fit(a, &a_g, &dif_w);
    b_w = u3r_step_fit(b, dif_w);
    c_w = u3r_step_fit(c, dif_w);

    {
      c3_w len_w = u3r_met(a_g, d);

      //  .len_w always fits a word: an offset that doesn't (saturated)
      //  starts past the end of .d, and a width that doesn't runs past it
      //
      if ( b_w >= len_w ) {
        return 0;
      }
      //  .b_w < .len_w here, so this can't wrap like .b_w + .c_w
      //
      if ( c_w > len_w - b_w ) {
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
        u3i_slab_bare(&sab_u, a_g, c_w);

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

