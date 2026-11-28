/// @file
#pragma once

#include "jets/q.h"
#include "noun.h"

/* _tree_find(): the node of [a] at [key], or u3_none.
**
**   [a] and [key] are retained, and the product is not gained.
**   one mug of [key] serves the whole search: different mugs choose
**   a side; equal mugs need equality and then +dor, as in +gor.
*/
static u3_weak
_tree_find(u3_noun a, u3_noun key, c3_t map_t)
{
  u3_noun n_a, lr_a, piv;
  c3_h    mug_h = 0;
  c3_h    oth_h;
  c3_o    lef_o;

  while ( u3_nul != a ) {
    u3x_cell(a, &n_a, &lr_a);
    piv = map_t ? u3h(n_a) : n_a;

    if ( key == piv ) {
      return n_a;
    }

    if ( !mug_h ) {
      u3_noun l_a, r_a;

      //  a match at the root, or two identical branches, need no mug
      //
      if ( c3y == u3r_sing(key, piv) ) {
        return n_a;
      }

      u3x_cell(lr_a, &l_a, &r_a);

      if ( l_a == r_a ) {
        a = l_a;
        continue;
      }

      mug_h = u3r_mug(key);
    }

    oth_h = u3r_mug(piv);
    lef_o = __(mug_h < oth_h);

    if ( mug_h == oth_h ) {
      if ( c3y == u3r_sing(key, piv) ) {
        return n_a;
      }
      lef_o = u3qc_dor(key, piv);
    }

    a = ( c3y == lef_o ) ? u3h(lr_a) : u3t(lr_a);
  }

  return u3_none;
}
