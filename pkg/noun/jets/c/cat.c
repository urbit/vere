/// @file

#include "jets/q.h"
#include "jets/u.h"
#include "jets/w.h"

#include "noun.h"


  u3_noun
  u3qc_cat(u3_atom a,
           u3_atom b,
           u3_atom c)
  {
    if ( !_(u3a_is_cat(a)) || (a >= u3a_word_bits) ) {
      return u3m_bail(c3__fail);
    }
    else {
      c3_g   a_g = a;
      c3_w   lew_w = u3r_met(a_g, b);
      c3_w   ler_w = u3r_met(a_g, c);
      c3_w   all_w;

      //  the length must not wrap: the slab is sized by it, and [c]
      //  is written at [lew_w]
      //
      if ( __builtin_add_overflow(lew_w, ler_w, &all_w) ) {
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


/* u3uc_cat(): array driver of u3wc_cat.
*/
u3_noun
u3uc_cat(u3_noun* arg)
{
  if (  (c3n == u3ud(arg[0]))
     || (c3n == u3ud(arg[1]))
     || (c3n == u3ud(arg[2])) )
  {
    return u3m_bail(c3__exit);
  }
  return u3qc_cat(arg[0], arg[1], arg[2]);
}
