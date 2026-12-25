/// @file

#include "jets/q.h"
#include "jets/u.h"
#include "jets/w.h"

#include "noun.h"


  u3_noun
  u3qc_pow(u3_atom a,
           u3_atom b)
  {
    if ( !_(u3a_is_cat(b)) ) {
      return u3m_bail(c3__fail);
    }
    else {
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

/* u3uc_pow(): array driver of u3wc_pow.
*/
u3_noun
u3uc_pow(u3_noun* arg)
{
  if ( 0 == arg[1] ) {
    return 1;
  }
  else if ( 1 == arg[1] ) {
    return u3k(arg[0]);
  }

  if (  (c3n == u3ud(arg[0]))
     || (c3n == u3ud(arg[1])) )
  {
    return u3m_bail(c3__exit);
  }
  return u3qc_pow(arg[0], arg[1]);
}

