/// @file
#pragma once

#include "tree_find.h"

/* _bif_parts(): split [a] around [key] along one search path.
**
**   [a] and [key] are retained. where [key] is at the root, the
**   product is the root's own pair of branches, not gained, and
**   [par] is left alone. otherwise the product is u3_none and [par]
**   gets the two sides, produced: the path is rebuilt from the key
**   outward, so each side keeps the branches of [a] that lie wholly
**   within it.
**
**   https://www.cs.cmu.edu/~scandal/papers/treaps-spaa98.pdf
*/
static u3_weak
_bif_parts(u3_noun a, u3_noun key, c3_t map_t, u3_noun par[2])
{
  typedef struct { u3_noun tre; c3_o lef_o; } _bif_fram;

  u3a_pile   pil_u;
  _bif_fram* fam_u;
  u3_noun    n_a, lr_a, piv;
  u3_noun        l = u3_nul;
  u3_noun        r = u3_nul;
  c3_h       mug_h = 0;
  c3_h       oth_h;
  c3_o       lef_o;

  u3a_pile_prep(&pil_u, sizeof(*fam_u), __alignof__(*fam_u));

  //  down the search path
  //
  while ( u3_nul != a ) {
    u3x_cell(a, &n_a, &lr_a);
    piv = map_t ? u3h(n_a) : n_a;

    if ( !mug_h ) {
      if ( (key == piv) || (c3y == u3r_sing(key, piv)) ) {
        u3R->cap_p = pil_u.beg_p;
        return u3t(a);
      }
      mug_h = u3r_mug(key);
    }
    else if ( key == piv ) {
      break;
    }

    oth_h = u3r_mug(piv);
    lef_o = __(mug_h < oth_h);

    if ( mug_h == oth_h ) {
      if ( c3y == u3r_sing(key, piv) ) {
        break;
      }
      lef_o = u3qc_dor(key, piv);
    }

    fam_u  = u3a_push(&pil_u);
    *fam_u = (_bif_fram){ a, lef_o };

    lr_a = u3t(a);
    a    = ( c3y == lef_o ) ? u3h(lr_a) : u3t(lr_a);
  }

  //  the branches of the node at [key] are the innermost sides
  //
  if ( u3_nul != a ) {
    l = u3k(u3h(u3t(a)));
    r = u3k(u3t(u3t(a)));
  }

  //  back up the path: each node joins the side away from [key],
  //  whole if its branch on that side is the side so far
  //
  while ( c3n == u3a_pile_done(&pil_u) ) {
    fam_u = u3a_peek(&pil_u);
    a     = fam_u->tre;
    lef_o = fam_u->lef_o;
    u3a_drop(&pil_u);

    lr_a = u3t(a);

    if ( c3y == lef_o ) {
      if ( r == u3h(lr_a) ) {
        u3z(r);
        r = u3k(a);
      }
      else {
        r = u3nt(u3k(u3h(a)), r, u3k(u3t(lr_a)));
      }
    }
    else {
      if ( l == u3t(lr_a) ) {
        u3z(l);
        l = u3k(a);
      }
      else {
        l = u3nt(u3k(u3h(a)), u3k(u3h(lr_a)), l);
      }
    }
  }

  par[0] = l;
  par[1] = r;
  return u3_none;
}

/* _bif_split(): +bif. the two sides of [a] around [key], as a cell.
*/
static inline u3_noun
_bif_split(u3_noun a, u3_noun key, c3_t map_t)
{
  u3_noun par[2];
  u3_weak lr_a = _bif_parts(a, key, map_t, par);

  return ( u3_none == lr_a ) ? u3nc(par[0], par[1]) : u3k(lr_a);
}
