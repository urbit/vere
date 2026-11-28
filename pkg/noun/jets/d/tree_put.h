/// @file
#pragma once

#include "jets/q.h"
#include "noun.h"

/* _put_node(): the node for [key], and for [val] in a map.
*/
static inline u3_noun
_put_node(u3_noun key, u3_noun val, c3_t map_t)
{
  return map_t ? u3nc(u3k(key), u3k(val)) : u3k(key);
}

/* _put_before(): [a] is before [b]: by [a_h] and [b_h], then by +dor.
*/
static inline c3_o
_put_before(u3_noun a, c3_h a_h, u3_noun b, c3_h b_h)
{
  return ( a_h == b_h ) ? u3qc_dor(a, b) : __(a_h < b_h);
}

/* _put_walk(): put [key] into [a], which is not empty.
**
**   [mug_h] is the mug of [key], or 0 before it's needed. it goes
**   down the search path; the heap rank of the root produced comes
**   back in [pri_h], so each node on the path is ranked once. ties
**   fall to noun order, as in +gor and +mor. a tree that comes back
**   unchanged is the tree that was given.
**
**   https://faculty.washington.edu/aragon/pubs/rst89.pdf
*/
static u3_noun
_put_walk(u3_noun a,
          u3_noun key,
          u3_noun val,
          c3_t    map_t,
          c3_h    mug_h,
          c3_h*   pri_h)
{
  u3_noun n_a, lr_a, l_a, r_a, piv, kid, pro;
  c3_h    oth_h, ran_h;
  c3_o    lef_o;

  u3x_cell(a, &n_a, &lr_a);

  //  the gate reads a map node's branches after its key is compared
  //
  if ( map_t ) {
    u3_noun v_a;
    u3x_cell(n_a, &piv, &v_a);

    if ( c3y == u3r_sing(piv, key) ) {
      *pri_h = mug_h ? u3r_mug_word(mug_h) : 0;

      return ( c3y == u3r_sing(v_a, val) )
             ? u3k(a)
             : u3nc(_put_node(key, val, map_t), u3k(lr_a));
    }
  }
  else {
    piv = n_a;

    if ( c3y == u3r_sing(piv, key) ) {
      *pri_h = mug_h ? u3r_mug_word(mug_h) : 0;
      return u3k(a);
    }
  }

  u3x_cell(lr_a, &l_a, &r_a);

  if ( !mug_h ) {
    mug_h = u3r_mug(key);
  }

  oth_h = u3r_mug(piv);
  ran_h = u3r_mug_word(oth_h);
  lef_o = _put_before(key, mug_h, piv, oth_h);
  kid   = ( c3y == lef_o ) ? l_a : r_a;

  if ( u3_nul == kid ) {
    u3_noun n_p = _put_node(key, val, map_t);
    c3_h  kan_h = u3r_mug_word(mug_h);

    //  at an empty branch, a rotation makes all of [a] one child
    //
    if ( c3n == _put_before(piv, ran_h, key, kan_h) ) {
      *pri_h = kan_h;

      return ( c3y == lef_o )
             ? u3nt(n_p, u3_nul, u3k(a))
             : u3nt(n_p, u3k(a), u3_nul);
    }

    pro = u3nt(n_p, u3_nul, u3_nul);
  }
  else {
    u3_noun n_p;

    pro = _put_walk(kid, key, val, map_t, mug_h, pri_h);
    n_p = u3h(pro);

    //  the root that came back wins: rotate it up
    //
    if ( c3n == _put_before(piv, ran_h, map_t ? u3h(n_p) : n_p, *pri_h) ) {
      u3_noun l_p, r_p, new;
      u3x_cell(u3t(pro), &l_p, &r_p);

      new = ( c3y == lef_o )
            ? u3nt(u3k(n_p), u3k(l_p), u3nt(u3k(n_a), u3k(r_p), u3k(r_a)))
            : u3nt(u3k(n_p), u3nt(u3k(n_a), u3k(l_a), u3k(l_p)), u3k(r_p));

      u3z(pro);
      return new;
    }

    if ( pro == kid ) {
      u3z(pro);
      *pri_h = ran_h;
      return u3k(a);
    }
  }

  *pri_h = ran_h;

  return ( c3y == lef_o )
         ? u3nt(u3k(n_a), pro, u3k(r_a))
         : u3nt(u3k(n_a), u3k(l_a), pro);
}

/* _tree_put(): +put. [a] with [key], and with [val] in a map.
*/
static u3_noun
_tree_put(u3_noun a, u3_noun key, u3_noun val, c3_t map_t)
{
  if ( u3_nul == a ) {
    return u3nt(_put_node(key, val, map_t), u3_nul, u3_nul);
  }
  else {
    c3_h pri_h;

    return _put_walk(a, key, val, map_t, 0, &pri_h);
  }
}
