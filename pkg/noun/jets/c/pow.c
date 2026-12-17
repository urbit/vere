/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"


  /* u3qc_pow(): [a] to the power [b]: a base of 0 or 1 is itself; a
  **             power that fits a chub by squaring and multiplying in
  **             one, else through GMP.
  */
  u3_noun
  u3qc_pow(u3_atom a,
           u3_atom b)
  {
    if ( 0 == b ) {
      return 1;
    }

    //  whatever the exponent: the formula's squares of 0 and 1
    //
    if ( (0 == a) || (1 == a) ) {
      return a;
    }

    //  a base of 2 or more to an exponent past a direct atom: past any
    //  atom's length (the formula runs out of memory)
    //
    if ( !_(u3a_is_cat(b)) ) {
      return u3m_bail(c3__fail);
    }

    if ( _(u3a_is_cat(a)) ) {
      c3_d pro_d = 1;
      c3_d bas_d = a;
      c3_w exp_w = b;

      while ( 1 ) {
        if ( (exp_w & 1) && __builtin_mul_overflow(pro_d, bas_d, &pro_d) ) {
          break;
        }
        if ( !(exp_w >>= 1) ) {
          return u3i_chub(pro_d);
        }
        if ( __builtin_mul_overflow(bas_d, bas_d, &bas_d) ) {
          break;
        }
      }
    }

    {
      mpz_t a_mp;

      u3r_mp(a_mp, a);
      mpz_pow_ui(a_mp, a_mp, b);

      return u3i_mp(a_mp);
    }
  }
  u3_noun
  u3wc_pow(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    //  the formula returns 1 for an exponent of 0 and the base for 1,
    //  without reading the base
    //
    if ( 0 == b ) {
      return 1;
    }
    else if ( 1 == b ) {
      return u3k(a);
    }

    if ( (c3n == u3ud(a)) ||
         (c3n == u3ud(b)) )
    {
      return u3m_bail(c3__exit);
    } else {
      return u3qc_pow(a, b);
    }
  }

