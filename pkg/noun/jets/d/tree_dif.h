/// @file
#pragma once

#include "bif.h"

/* _tree_sew(): +sew. join [a] and [b], where every key of [a] is before
** every key of [b]. both retained.
*/
static u3_noun
_tree_sew(u3_noun a, u3_noun b, c3_t map_t)
{
  if ( u3_nul == a ) {
    return u3k(b);
  }
  else if ( u3_nul == b ) {
    return u3k(a);
  }
  else {
    u3_noun n_a = u3h(a);
    u3_noun n_b = u3h(b);

    if ( c3y == u3qc_mor(map_t ? u3h(n_a) : n_a, map_t ? u3h(n_b) : n_b) ) {
      u3_noun r = _tree_sew(u3t(u3t(a)), b, map_t);

      return u3nt(u3k(u3h(a)), u3k(u3h(u3t(a))), r);
    }
    else {
      u3_noun l = _tree_sew(a, u3h(u3t(b)), map_t);

      return u3nt(u3k(u3h(b)), l, u3k(u3t(u3t(b))));
    }
  }
}

/* _tree_dif_135(): +dif through 135. [a] without the keys of [b]; both retained.
**
**   split [a] around the root of [b], take each branch of [b] from
**   its side, and join what is left.
**
**   https://arxiv.org/abs/1602.02120
*/
static u3_noun
_tree_dif_135(u3_noun a, u3_noun b, c3_t map_t)
{
  if ( u3_nul == b ) {
    return u3k(a);
  }
  else {
    u3_noun n_b, key, r_a, l, r, pro;
    u3_noun par[2];
    u3_weak lr_a;

    u3x_trel(b, &n_b, 0, 0);
    key  = map_t ? u3h(n_b) : n_b;
    lr_a = _bif_parts(a, key, map_t, par);

    if ( u3_none != lr_a ) {
      u3x_cell(lr_a, &par[0], &par[1]);
    }

    l = _tree_dif_135(par[0], u3h(u3t(b)), map_t);

    //  comparing keys on the left can unify nouns: a branch that
    //  was not gained is read again
    //
    r_a = ( u3_none == lr_a ) ? par[1] : u3t(u3t(a));
    r   = _tree_dif_135(r_a, u3t(u3t(b)), map_t);

    if ( u3_none == lr_a ) {
      u3z(par[0]); u3z(par[1]);
    }

    if ( u3_nul == l ) {
      return r;
    }
    else if ( u3_nul == r ) {
      return l;
    }

    pro = _tree_sew(l, r, map_t);
    u3z(l); u3z(r);
    return pro;
  }
}
