/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/u.h"
#include "jets/w.h"

#include "noun.h"
#include "jets/c/bitwise.h"


  u3_noun
  u3qc_con(u3_atom a,
           u3_atom b)
  {
    return _cqc_bitwise(a, b, _cqc_bit_ior);
  }

  u3_noun
  u3wc_con(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    if ( (c3n == u3ud(a)) ||
         (c3n == u3ud(b)) )
    {
      return u3m_bail(c3__exit);
    } else {
      return u3qc_con(a, b);
    }
  }

u3_noun
u3kc_con(u3_noun a,
         u3_noun b)
{
  u3_noun c = u3qc_con(a, b);
  u3z(a); u3z(b);
  return c;
}

/* u3uc_con(): array driver of u3wc_con.
*/
u3_noun
u3uc_con(u3_noun* arg)
{
  if (  (c3n == u3ud(arg[0]))
     || (c3n == u3ud(arg[1])) )
  {
    return u3m_bail(c3__exit);
  }
  return u3qc_con(arg[0], arg[1]);
}
