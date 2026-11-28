/// @file
#pragma once

#include "tree_find.h"

/* _tree_del(): +del. [a] without [key]; both retained.
**
**   find the node, join its branches in heap order, and rebuild the
**   one path that changed: each ancestor gets one new child. a miss
**   produces [a] itself.
**
**   https://www.cs.cmu.edu/~scandal/papers/treaps-spaa98.html
*/
static u3_noun
_tree_del(u3_noun a, u3_noun key, c3_t map_t)
{
  typedef struct { u3_noun tre; c3_o lef_o; } _del_fram;

  u3a_pile   pil_u;
  _del_fram* fam_u;
  u3_noun    n_t, l_t, r_t, lr_t, piv, l, r, pro;
  u3_noun      tre = a;
  c3_h       mug_h = 0;
  c3_h       oth_h;
  c3_o       lef_o;

  if ( u3_nul == a ) {
    return u3_nul;
  }

  u3a_pile_prep(&pil_u, sizeof(*fam_u), __alignof__(*fam_u));

  //  down the search path
  //
  while ( u3_nul != tre ) {
    u3x_trel(tre, &n_t, &l_t, &r_t);
    piv = map_t ? u3h(n_t) : n_t;

    if ( key == piv ) {
      break;
    }

    if ( !mug_h ) {
      if ( c3y == u3r_sing(piv, key) ) {
        break;
      }
      if ( (u3_nul == l_t) && (u3_nul == r_t) ) {
        tre = u3_nul;
        break;
      }
      mug_h = u3r_mug(key);
    }

    oth_h = u3r_mug(piv);
    lef_o = __(mug_h < oth_h);

    if ( mug_h == oth_h ) {
      if ( c3y == u3r_sing(piv, key) ) {
        break;
      }
      lef_o = u3qc_dor(key, piv);
    }

    fam_u  = u3a_push(&pil_u);
    *fam_u = (_del_fram){ tre, lef_o };

    lr_t = u3t(tre);
    tre  = ( c3y == lef_o ) ? u3h(lr_t) : u3t(lr_t);
  }

  if ( u3_nul == tre ) {
    u3R->cap_p = pil_u.beg_p;
    return u3k(a);
  }

  //  join the branches of the node: down the two inner spines,
  //  the root that wins +mor goes onto the path
  //
  u3x_cell(u3t(tre), &l, &r);

  while ( (u3_nul != l) && (u3_nul != r) ) {
    //  the gate reads the branches of the side it takes only
    //
    u3_noun n_l = u3h(l);
    u3_noun n_r = u3h(r);

    if ( c3y == u3qc_mor(map_t ? u3h(n_l) : n_l, map_t ? u3h(n_r) : n_r) ) {
      fam_u  = u3a_push(&pil_u);
      *fam_u = (_del_fram){ l, c3n };
      l      = u3t(u3t(l));
    }
    else {
      fam_u  = u3a_push(&pil_u);
      *fam_u = (_del_fram){ r, c3y };
      r      = u3h(u3t(r));
    }
  }

  pro = u3k(( u3_nul != l ) ? l : r);

  //  back up the path. comparing keys can unify nouns, so the
  //  branch that stays is read here, not on the way down
  //
  while ( c3n == u3a_pile_done(&pil_u) ) {
    fam_u = u3a_peek(&pil_u);
    tre   = fam_u->tre;
    lef_o = fam_u->lef_o;
    u3a_drop(&pil_u);

    lr_t = u3t(tre);
    pro  = ( c3y == lef_o )
           ? u3nt(u3k(u3h(tre)), pro, u3k(u3t(lr_t)))
           : u3nt(u3k(u3h(tre)), u3k(u3h(lr_t)), pro);
  }

  return pro;
}
