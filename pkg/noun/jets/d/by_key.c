/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

//  [a] is RETAINED, [set] is TRANSFERRED
//
static u3_noun
_by_key(u3_noun a, u3_noun set)
{
  if ( u3_nul == a ) {
    return set;
  }
  else {
    u3_noun n_a, l_a, r_a;
    u3x_trel(a, &n_a, &l_a, &r_a);

    {
      u3_noun new = u3qdi_put(set, u3h(n_a));
      u3z(set);
      set = new;
    }

    set = _by_key(l_a, set);

    return _by_key(r_a, set);
  }
}

/* _by_key_project(): the set of the keys of [a], a valid map.
**
**   a map in +gor and +mor order has the shape of its set of keys:
**   the shape is copied, in postorder.
*/
static u3_noun
_by_key_project(u3_noun a)
{
  typedef struct { u3_noun key; u3_noun r_a; u3_weak lef; } _key_fram;

  u3a_pile   pil_u;
  _key_fram* fam_u;
  u3_noun    key, lr_a, l_a, r_a;
  u3_noun      pro = u3_nul;

  u3a_pile_prep(&pil_u, sizeof(*fam_u), __alignof__(*fam_u));

  while ( 1 ) {
    //  down the left spine, to a leaf or off the tree
    //
    while ( u3_nul != a ) {
      key  = u3h(u3h(a));
      lr_a = u3t(a);
      l_a  = u3h(lr_a);
      r_a  = u3t(lr_a);

      if ( (u3_nul == l_a) && (u3_nul == r_a) ) {
        pro = u3nc(u3k(key), u3k(lr_a));
        break;
      }

      fam_u  = u3a_push(&pil_u);
      *fam_u = (_key_fram){ key, r_a, u3_none };
      a      = l_a;
    }

    //  back up: a node without its left branch takes [pro] for it
    //  and goes right; a node with one is finished
    //
    while ( 1 ) {
      if ( c3y == u3a_pile_done(&pil_u) ) {
        return pro;
      }

      fam_u = u3a_peek(&pil_u);

      if ( u3_none == fam_u->lef ) {
        fam_u->lef = pro;
        a          = fam_u->r_a;
        pro        = u3_nul;
        break;
      }

      pro = u3nt(u3k(fam_u->key), fam_u->lef, pro);
      u3a_drop(&pil_u);
    }
  }
}

u3_noun
u3qdb_key_135(u3_noun a)
{
  if ( c3y == u3qdb_apt(a) ) {
    return _by_key_project(a);
  }

  return _by_key(a, u3_nul);
}

u3_noun
u3wdb_key_135(u3_noun cor)
{
  return u3qdb_key_135(u3x_at(u3x_con_sam, cor));
}

//  as of the kelvin after 135: the arm copies the map's shape
//
u3_noun
u3qdb_key(u3_noun a)
{
  return _by_key_project(a);
}

//  the arm's core holds no accumulator now: its parent is at +3
//  (register it so, as +wyt), and the map is at +14, not +30
//
u3_noun
u3wdb_key(u3_noun cor)
{
  return u3qdb_key(u3x_at(u3x_con_2, cor));
}
