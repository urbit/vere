/// @file

#include "jets/q.h"
#include "jets/u.h"
#include "jets/w.h"

#include "noun.h"
#include "jets/c/bitwise.h"


  u3_noun
  u3qc_dis(u3_atom a,
           u3_atom b)
  {
    return _cqc_bitwise(a, b, _cqc_bit_and);
  }

  u3_noun
  u3wc_dis(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    //  the formula's first test: either atom 0
    //
    if ( (0 == a) || (0 == b) ) {
      return 0;
    }

    if ( (c3n == u3ud(a)) ||
         (c3n == u3ud(b)) )
    {
      return u3m_bail(c3__exit);
    } else {
      return u3qc_dis(a, b);
    }
  }


/* u3uc_dis(): array driver of u3wc_dis.
*/
u3_noun
u3uc_dis(u3_noun* arg)
{
  if ( (0 == arg[0]) || (0 == arg[1]) ) {
    return 0;
  }

  if (  (c3n == u3ud(arg[0]))
     || (c3n == u3ud(arg[1])) )
  {
    return u3m_bail(c3__exit);
  }
  return u3qc_dis(arg[0], arg[1]);
}
