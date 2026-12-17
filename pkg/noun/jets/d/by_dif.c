/// @file

#include "jets/w.h"
#include "tree_join.h"

u3_noun
u3qdb_dif_135(u3_noun a, u3_noun b)
{
  return _tree_dif_135(a, b, 1);
}

u3_noun
u3wdb_dif_135(u3_noun cor)
{
  u3_noun a, b;
  u3x_mean(cor, {u3x_sam, &b}, {u3x_con_sam, &a});
  return u3qdb_dif_135(a, b);
}

//  as of the kelvin after 135: split and join
//
u3_noun
u3qdb_dif(u3_noun a, u3_noun b)
{
  return _tree_dif(a, b, 1);
}

u3_noun
u3wdb_dif(u3_noun cor)
{
  u3_noun a, b;
  u3x_mean(cor, {u3x_sam, &b}, {u3x_con_sam, &a});
  return u3qdb_dif(a, b);
}
