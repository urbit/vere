/// @file

#include "jets/q.h"
#include "jets/u.h"
#include "jets/w.h"

#include "noun.h"

u3_noun
u3wdb_bif(u3_noun cor)
{
  u3_noun a, b;
  u3x_mean(cor, {u3x_sam, &b}, {u3x_con_sam, &a});
  return u3qdb_bif(a, b);
}

/* u3udb_bif(): array driver of u3wdb_bif.
*/
u3_noun
u3udb_bif(u3_noun* arg)
{
  return u3qdb_bif(arg[1], arg[0]);
}

//  NB: as the hoon, the product is the tail of the node whose key
//  is [b], whatever that is: not a cell if the node has no children
//
u3_noun
u3qdb_bif(u3_noun a,
          u3_noun b)
{
  if ( u3_nul == a ) {
    return u3nc(u3_nul, u3_nul);
  }
  else {
    u3_noun n_a, lr_a, p_n_a;
    u3x_cell(a, &n_a, &lr_a);
    p_n_a = u3h(n_a);

    if ( c3y == u3r_sing(b, p_n_a) ) {
      return u3k(lr_a);
    }
    else {
      u3_noun l_a, r_a;
      u3_noun d, l_d, r_d;
      u3_noun pro;
      u3x_cell(lr_a, &l_a, &r_a);

      if ( c3y == u3qc_gor(b, p_n_a) ) {
        d = u3qdb_bif(l_a, b);
        u3x_cell(d, &l_d, &r_d);
        pro = u3nc(u3k(l_d),
                   u3nt(u3k(n_a), u3k(r_d), u3k(r_a)));
      }
      else {
        d = u3qdb_bif(r_a, b);
        u3x_cell(d, &l_d, &r_d);
        pro = u3nc(u3nt(u3k(n_a), u3k(l_a), u3k(l_d)),
                   u3k(r_d));
      }

      u3z(d);
      return pro;
    }
  }
}
