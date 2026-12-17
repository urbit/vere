/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"


  u3_noun
  u3qc_cat(u3_atom a,
           u3_atom b,
           u3_atom c)
  {
    {
      c3_g   a_g;
      c3_w   dif_w, lew_w, ler_w, all_w;

      //  [c] goes above [b] in whole bloqs of [a]
      //
      u3r_bloq_fit(a, &a_g, &dif_w);
      ler_w = u3r_met(a_g, c);

      if ( 0 == ler_w ) {
        return u3k(b);
      }
      lew_w = u3r_met_fit(a_g, dif_w, b);

      //  the length must not wrap: the slab is sized by it, and [c]
      //  is written at [lew_w]. past a word, the formula runs out of
      //  memory
      //
      if (  (u3r_step_max == lew_w)
         || __builtin_add_overflow(lew_w, ler_w, &all_w) )
      {
        return u3m_bail(c3__fail);
      }

      if ( 0 == all_w ) {
        return 0;
      }
      else {
        u3i_slab sab_u;
        u3i_slab_bare(&sab_u, a_g, all_w);

        u3r_chop(a_g, 0, lew_w, 0, sab_u.buf_w, b);
        u3r_chop(a_g, 0, ler_w, lew_w, sab_u.buf_w, c);

        return u3i_slab_mint(&sab_u);
      }
    }
  }

  u3_noun
  u3wc_cat(u3_noun cor)
  {
    u3_noun a, b, c;

    a = u3h(u3h(u3t(cor)));
    b = u3h(u3t(u3h(u3t(cor))));
    c = u3t(u3t(u3h(u3t(cor))));

    if ( (c3n == u3ud(a)) ||
         (c3n == u3ud(b)) ||
         (c3n == u3ud(c)) )
    {
      return u3m_bail(c3__exit);
    } else {
      return u3qc_cat(a, b, c);
    }
  }

