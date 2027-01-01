/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/u.h"
#include "jets/w.h"

#include "noun.h"
#include "jets/c/bitwise.h"


  u3_noun
  u3qc_mix(u3_atom a,
           u3_atom b)
  {
    return _cqc_bitwise(a, b, _cqc_bit_xor);
  }

  u3_noun
  u3wc_mix(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    if ( (c3n == u3ud(a)) ||
         (c3n == u3ud(b)) )
    {
      return u3m_bail(c3__exit);
    } else {
      return u3qc_mix(a, b);
    }
  }
  u3_noun
  u3kc_mix(u3_atom a,
           u3_atom b)
  {
    u3_noun res = u3qc_mix(a, b);
    u3z(a); u3z(b);
    return res;
  }

/* u3uc_mix(): array driver of u3wc_mix.
*/
u3_noun
u3uc_mix(u3_noun* arg)
{
  if (  (c3n == u3ud(arg[0]))
     || (c3n == u3ud(arg[1])) )
  {
    return u3m_bail(c3__exit);
  }
  return u3qc_mix(arg[0], arg[1]);
}
