/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "gas.h"

u3_noun
u3qdb_gas(u3_noun a,
          u3_noun b)
{
  if ( u3_nul == b ) {
    return u3k(a);
  }
  else if ( u3_nul == a ) {
    return u3qdi_gas_list(b, 1);
  }
  else {
    u3_noun pro = u3k(a);
    u3_noun i_b, t_b, pi_b, qi_b, nex;

    //  a loop, not a call per item: the list can be long
    //
    do {
      u3x_cell(b, &i_b, &t_b);
      u3x_cell(i_b, &pi_b, &qi_b);

      nex = u3qdb_put(pro, pi_b, qi_b);
      u3z(pro);
      pro = nex;
      b   = t_b;
    }
    while ( u3_nul != b );

    return pro;
  }
}

u3_noun
u3wdb_gas(u3_noun cor)
{
  u3_noun a, b;
  u3x_mean(cor, {u3x_sam, &b}, {u3x_con_sam, &a});
  return u3qdb_gas(a, b);
}

u3_noun
u3kdb_gas(u3_noun a,
          u3_noun b)
{
  u3_noun c = u3qdb_gas(a, b);
  u3z(a); u3z(b);
  return c;
}
