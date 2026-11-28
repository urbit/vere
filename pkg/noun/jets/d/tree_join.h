/// @file
#pragma once

#include "tree_dif.h"

/* +uni, +int and +dif by split and join, for sets and for maps ([map_t]).
**
**   These follow the arms as of the kelvin after 135: split the tree
**   whose root loses +mor around the other root in one walk (+cut),
**   recurse on the two sides, keep the winning root; +int joins the
**   two sides (+sew) when the root is in one tree only. +dif splits
**   [b] around each root of [a], and joins where [b] has the root.
**
**   Like the arms, they take any noun: every read the arm makes, and
**   no other, is made here, and bails %exit where the arm crashes.
**   Comparing keys can unify nouns, and a unified cell's old head or
**   tail may be freed: fields of a retained tree are read again after
**   any call that compares, and what must outlive one is gained.
*/

/* _tree_cut(): +cut. split [a] around [key].
**
**   [a] is retained; [*lef] and [*rit] are produced. the product is
**   the node of [a] whose key is [key], gained, or u3_none.
*/
static u3_weak
_tree_cut(u3_noun  a,
          u3_noun  key,
          c3_t     map_t,
          u3_noun* lef,
          u3_noun* rit)
{
  typedef struct { u3_noun tre; c3_o lef_o; } _cut_fram;

  u3a_pile   pil_u;
  _cut_fram* fam_u;
  u3_weak    fon = u3_none;
  u3_noun      l = u3_nul;
  u3_noun      r = u3_nul;
  c3_h     mug_h = 0;

  u3a_pile_prep(&pil_u, sizeof(*fam_u), __alignof__(*fam_u));

  //  down the search path: every node on it is a full node
  //
  while ( u3_nul != a ) {
    u3_noun n_a, l_a, r_a, piv;
    c3_h    oth_h;
    c3_o    lef_o;

    u3x_trel(a, &n_a, &l_a, &r_a);
    piv = map_t ? u3h(n_a) : n_a;

    if ( !mug_h ) {
      if ( (key == piv) || (c3y == u3r_sing(key, piv)) ) {
        break;
      }
      mug_h = u3r_mug(key);
    }
    else if ( key == piv ) {
      break;
    }

    //  +gor: by mug, then by +dor
    //
    oth_h = u3r_mug(piv);
    lef_o = __(mug_h < oth_h);

    if ( mug_h == oth_h ) {
      if ( c3y == u3r_sing(key, piv) ) {
        break;
      }
      lef_o = u3qc_dor(key, piv);
    }

    fam_u  = u3a_push(&pil_u);
    *fam_u = (_cut_fram){ a, lef_o };

    a = ( c3y == lef_o ) ? u3h(u3t(a)) : u3t(u3t(a));
  }

  if ( u3_nul != a ) {
    fon = u3k(u3h(a));
    l   = u3k(u3h(u3t(a)));
    r   = u3k(u3t(u3t(a)));
  }

  //  back up it: each node goes to the side its key is on, and stays
  //  as it is if the child it keeps is the child it had
  //
  while ( c3n == u3a_pile_done(&pil_u) ) {
    _cut_fram fam = *(_cut_fram*)u3a_peek(&pil_u);
    u3_noun  lr_a = u3t(fam.tre);

    u3a_drop(&pil_u);

    if ( c3y == fam.lef_o ) {
      if ( r == u3h(lr_a) ) {
        u3z(r);
        r = u3k(fam.tre);
      }
      else {
        r = u3nt(u3k(u3h(fam.tre)), r, u3k(u3t(lr_a)));
      }
    }
    else {
      if ( l == u3t(lr_a) ) {
        u3z(l);
        l = u3k(fam.tre);
      }
      else {
        l = u3nt(u3k(u3h(fam.tre)), u3k(u3h(lr_a)), l);
      }
    }
  }

  *lef = l;
  *rit = r;
  return fon;
}

/* _tree_uni(): +uni, below its test for equal arguments (sets).
**
**   [a] and [b] are retained. in a map, the value of [b] wins.
*/
static u3_noun
_tree_uni(u3_noun a, u3_noun b, c3_t map_t)
{
  if ( u3_nul == b ) {
    return u3k(a);
  }
  else if ( u3_nul == a ) {
    return u3k(b);
  }
  else {
    u3_noun n_a = u3h(a);
    u3_noun n_b = u3h(b);
    u3_noun k_a = map_t ? u3h(n_a) : n_a;
    u3_noun k_b = map_t ? u3h(n_b) : n_b;
    u3_noun l_c, r_c, l, r, n, old;
    u3_weak fon;

    if ( c3y == u3qc_mor(k_a, k_b) ) {
      fon = _tree_cut(b, k_a, map_t, &l_c, &r_c);

      //  the root of [a] stays, with the value of [b] if it has one
      //  (the node found has the same key: it is the node to keep,
      //  unless its value is the same noun. the arm compares no
      //  values, so nor does this: equal copies get a new node)
      //
      if (  map_t
         && (u3_none != fon)
         && (u3t(fon) != u3t(u3h(a))) )
      {
        n = u3k(fon);
      }
      else {
        n = u3k(u3h(a));
      }

      l = _tree_uni(u3h(u3t(a)), l_c, map_t);
      r = _tree_uni(u3t(u3t(a)), r_c, map_t);
      old = a;
    }
    else {
      fon = _tree_cut(a, k_b, map_t, &l_c, &r_c);

      l = _tree_uni(l_c, u3h(u3t(b)), map_t);
      r = _tree_uni(r_c, u3t(u3t(b)), map_t);
      n = u3k(u3h(b));
      old = b;
    }

    if ( u3_none != fon ) {
      u3z(fon);
    }
    u3z(l_c); u3z(r_c);

    //  nothing new under the root that stays: the tree it roots, as it is
    //
    if (  (n == u3h(old))
       && (l == u3h(u3t(old)))
       && (r == u3t(u3t(old))) )
    {
      u3z(n); u3z(l); u3z(r);
      return u3k(old);
    }

    return u3nt(n, l, r);
  }
}

/* _tree_int(): +int. [a] and [b] are retained.
**
**   in a map, the value of [b] is kept.
*/
static u3_noun
_tree_int(u3_noun a, u3_noun b, c3_t map_t)
{
  if (  (u3_nul == b)
     || (u3_nul == a) )
  {
    return u3_nul;
  }
  else {
    u3_noun n_b = u3h(b);
    u3_noun l_c, r_c, d, e, pro;
    u3_weak fon;

    fon = _tree_cut(a, map_t ? u3h(n_b) : n_b, map_t, &l_c, &r_c);

    d = _tree_int(l_c, u3h(u3t(b)), map_t);
    e = _tree_int(r_c, u3t(u3t(b)), map_t);

    u3z(l_c); u3z(r_c);

    if ( u3_none != fon ) {
      u3z(fon);

      //  all of [b] here is in [a]: [b] as it is
      //
      if (  (d == u3h(u3t(b)))
         && (e == u3t(u3t(b))) )
      {
        u3z(d); u3z(e);
        pro = u3k(b);
      }
      else {
        pro = u3nt(u3k(u3h(b)), d, e);
      }
    }
    else {
      pro = _tree_sew(d, e, map_t);
      u3z(d); u3z(e);
    }

    return pro;
  }
}

/* _tree_dif(): +dif. [a] and [b] are retained.
**
**   [b] is split around the root of [a], and each side taken from
**   the branch of [a] it falls under; a root that [b] has goes, and
**   its two branches are joined.
*/
static u3_noun
_tree_dif(u3_noun a, u3_noun b, c3_t map_t)
{
  if ( u3_nul == a ) {
    return u3_nul;
  }
  else if ( u3_nul == b ) {
    return u3k(a);
  }
  else {
    u3_noun n_a = u3h(a);
    u3_noun l_c, r_c, d, e, pro;
    u3_weak fon;

    fon = _tree_cut(b, map_t ? u3h(n_a) : n_a, map_t, &l_c, &r_c);

    d = _tree_dif(u3h(u3t(a)), l_c, map_t);
    e = _tree_dif(u3t(u3t(a)), r_c, map_t);

    u3z(l_c); u3z(r_c);

    if ( u3_none != fon ) {
      u3z(fon);
      pro = _tree_sew(d, e, map_t);
      u3z(d); u3z(e);
    }
    //  nothing of [b] under this root: [a] as it is
    //
    else if (  (d == u3h(u3t(a)))
            && (e == u3t(u3t(a))) )
    {
      u3z(d); u3z(e);
      pro = u3k(a);
    }
    else {
      pro = u3nt(u3k(u3h(a)), d, e);
    }

    return pro;
  }
}
