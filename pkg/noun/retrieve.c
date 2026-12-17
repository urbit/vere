/// @file

#include "retrieve.h"

#include "allocate.h"
#include "events.h"
#include "hashtable.h"
#include "imprison.h"
#include "murmur3.h"
#include "trace.h"
#include "vortex.h"
#include "xtract.h"


//  declarations of inline functions
//
c3_o
u3r_cell(u3_noun a, u3_noun* b, u3_noun* c);
c3_h
u3r_mug(u3_noun veb);
c3_o
u3r_trel(u3_noun a, u3_noun* b, u3_noun* c, u3_noun* d);
c3_o
u3r_qual(u3_noun  a,
         u3_noun* b,
         u3_noun* c,
         u3_noun* d,
         u3_noun* e);
c3_o
u3r_quil(u3_noun  a,
         u3_noun* b,
         u3_noun* c,
         u3_noun* d,
         u3_noun* e,
         u3_noun* f);
c3_o
u3r_hext(u3_noun  a,
         u3_noun* b,
         u3_noun* c,
         u3_noun* d,
         u3_noun* e,
         u3_noun* f,
         u3_noun* g);
/* u3r_cat: assert direct atom
*/
u3_atom u3r_cat(u3_noun a);

/* _frag_word(): fast fragment/branch prediction for top word.
*/
static u3_weak
_frag_word(c3_w a_w, u3_noun b)
{
  u3_assert(0 != a_w);

  {
    c3_w dep_w = u3x_dep(a_w);

    while ( dep_w ) {
      if ( c3n == u3a_is_cell(b) ) {
        return u3_none;
      }
      else {
        u3a_cell* b_u = u3a_to_ptr(b);

        b = *(((u3_noun*)&(b_u->hed)) + (1 & (a_w >> (dep_w - 1))));
        dep_w--;
      }
    }
    return b;
  }
}

/* _frag_deep(): fast fragment/branch for deep words.
*/
static u3_weak
_frag_deep(c3_w a_w, u3_noun b)
{
  c3_w dep_w = u3a_word_bits;

  while ( dep_w ) {
    if ( c3n == u3a_is_cell(b) ) {
      return u3_none;
    }
    else {
      u3a_cell* b_u = u3a_to_ptr(b);

      b = *(((u3_noun*)&(b_u->hed)) + (1 & (a_w >> (dep_w - 1))));
      dep_w--;
    }
  }
  return b;
}

/* u3r_at():
**
**   Return fragment (a) of (b), or u3_none if not applicable.
*/
u3_weak
u3r_at(u3_atom a, u3_noun b)
{
  u3_assert(u3_none != a);
  u3_assert(u3_none != b);

  u3t_on(far_o);

  if ( 0 == a ) {
    u3t_off(far_o);
    return u3_none;
  }

  if ( _(u3a_is_cat(a)) ) {
    u3t_off(far_o);
    return _frag_word(a, b);
  }
  else {
    if ( !_(u3a_is_pug(a)) ) {
      u3t_off(far_o);
      return u3_none;
    }
    else {
      u3r_peek a_u_v;
      const u3r_peek* a_u = u3r_look(&a_u_v, u3a_to_ptr(a));
      c3_w len_w      = a_u->len_w;

      b = _frag_word(a_u->buf_w[len_w - 1], b);
      len_w -= 1;

      if ( u3_none == b ) {
        u3t_off(far_o);
        return b;
      }

      while ( len_w ) {
        b = _frag_deep(a_u->buf_w[len_w - 1], b);

        if ( u3_none == b ) {
          u3t_off(far_o);

          return b;
        } else {
          len_w--;
        }
      }
      u3t_off(far_o);

      return b;
    }
  }
}

/* u3r_mean():
**
**   Attempt to deconstruct `a` by axis, noun pairs.
**   Axes must be sorted in tree order.
*/
  static c3_w
  _mean_cut(c3_w           len_w,
            u3r_mean_pair* prs_m)
  {
    c3_w i_w, cut_t, cut_w;

    cut_t = 0;
    cut_w = 0;
    for ( i_w = 0; i_w < len_w; i_w++ ) {
      c3_w axe_w = prs_m[i_w].axe_w;

      if ( (cut_t == 0) && (3 == u3x_cap(axe_w)) ) {
        cut_t = 1;
        cut_w = i_w;
      }
      prs_m[i_w].axe_w = u3x_mas(axe_w);
    }
    return cut_t ? cut_w : i_w;
  }

  static c3_o
  _mean_extract(u3_noun        som,
                c3_w           len_w,
                u3r_mean_pair* prs_m)
  {
    if ( len_w == 0 ) {
      return c3y;
    }
    else if ( (len_w == 1) && (1 == prs_m[0].axe_w) ) {
      *prs_m->som = som;
      return c3y;
    }
    else {
      if ( c3n == u3a_is_cell(som) ) {
        return c3n;
      } else {
        c3_w cut_w = _mean_cut(len_w, prs_m);

        return c3a
          (_mean_extract(u3a_h(som), cut_w, prs_m),
           _mean_extract(u3a_t(som), (len_w - cut_w), (prs_m + cut_w)));
      }
    }
  }

c3_o
u3r_vmean(u3_noun a, u3r_mean_pair pairs[], c3_z len_z)
{
  u3_assert(len_z < c3_w_max);
  return _mean_extract(a, (c3_w)len_z, pairs);
}

//  stack frame for tracking noun comparison and unification
//
//    we always compare arbitrary nouns in a none-frame.
//    when we compare two cells, we change the none-frame to a head-frame
//    and push a new none-frame for their heads. if the heads are equal,
//    we get the cells from the head-frame and unify their head pointers.
//    then, we convert the head-frame to a tail-frame and repeat with
//    the tails, mutatis mutandis.
//
//    in Hoon, this structure would be:
//
//    $%  [%none a=* b=*]
//        [%head a=^ b=^]
//        [%tail a=^ b=^]
//    ==
//
#define SING_NONE 0
#define SING_HEAD 1
#define SING_TAIL 2

typedef struct {
  c3_y     sat_y;
  u3_noun  a;
  u3_noun  b;
} eqframe;

/* _cr_sing_push(): push a new stack frame, initialized as SING_NONE.
*/
static inline eqframe*
_cr_sing_push(u3a_pile* pil_u, u3_noun a, u3_noun b)
{
  eqframe* fam_u = u3a_push(pil_u);
  fam_u->sat_y   = SING_NONE;
  fam_u->a       = a;
  fam_u->b       = b;
  return fam_u;
}

/* _cr_sing_mug(): short-circuit comparison if mugs are present and not equal.
*/
static inline c3_o
_cr_sing_mug(u3a_noun* a_u, u3a_noun* b_u)
{
  //  a noun that has left (u3a_take()) holds the address of its copy in
  //  its mug slot, not a mug: nothing is known from it
  //
  if (  a_u->mug_w && b_u->mug_w && (a_u->mug_w != b_u->mug_w)
     && !((a_u->mug_w | b_u->mug_w) >> 31) )
  {
    return c3n;
  }

  return c3y;
}

/* u3r_far_words(): the words of a far atom, [*len_w] of them: mapped,
**   until the event ends (see u3f_tidy()).
*/
const c3_w*
u3r_far_words(const u3a_atom* vat_u, c3_w* len_w)
{
  const u3a_far* far_u = u3a_far_of(vat_u);
  c3_d           wor_d = (far_u->len_d + sizeof(c3_w) - 1) / sizeof(c3_w);
  const c3_y*    byt_y;

  if ( wor_d > c3_w_max ) {
    u3m_bail(c3__fail);
  }
  if ( !(byt_y = u3f_flat(far_u->spa_u, (c3_w)far_u->num_d)) ) {
    u3m_bail(c3__fail);
  }

  *len_w = (c3_w)wor_d;
  return (const c3_w*)(const void*)byt_y;
}

/* u3r_far_bytes(): the bytes of a far atom, [*len_d] of them: mapped,
**   until the event ends.
*/
const c3_y*
u3r_far_bytes(const u3a_atom* vat_u, c3_d* len_d)
{
  const u3a_far* far_u = u3a_far_of(vat_u);
  const c3_y*    byt_y = u3f_flat(far_u->spa_u, (c3_w)far_u->num_d);

  if ( !byt_y ) {
    u3m_bail(c3__fail);
  }

  *len_d = far_u->len_d;
  return byt_y;
}

/* _cr_sing_far(): the equality of two indirect atoms, one far at least.
*/
static c3_o
_cr_sing_far(u3a_atom* a_u, u3a_atom* b_u)
{
  if ( !u3a_atom_far(a_u) ) {
    u3a_atom* c_u = a_u;

    a_u = b_u;
    b_u = c_u;
  }

  {
    u3a_far* far_u = u3a_far_of(a_u);

    if ( u3a_atom_far(b_u) ) {
      u3a_far* fab_u = u3a_far_of(b_u);

      return u3f_sing(far_u->spa_u, (c3_w)far_u->num_d,
                      fab_u->spa_u, (c3_w)fab_u->num_d);
    }

    //  a loom atom: its last word is its only one that's short
    //
    {
      c3_d        len_d = (c3_d)b_u->len_w * sizeof(c3_w);
      const c3_y* byt_y = (const c3_y*)b_u->buf_w;
      c3_y        buf_y[1 << 15];
      c3_d        off_d = 0;

      if (  (far_u->len_d > len_d)
         || ((far_u->len_d + sizeof(c3_w)) <= len_d) )
      {
        return c3n;
      }

      while ( off_d < len_d ) {
        c3_d now_d = c3_min(len_d - off_d, sizeof(buf_y));

        if ( c3n == u3f_read(far_u->spa_u, (c3_w)far_u->num_d,
                             off_d, now_d, buf_y) )
        {
          return u3m_bail(c3__fail);
        }
        if ( 0 != memcmp(buf_y, byt_y + off_d, now_d) ) {
          return c3n;
        }
        off_d += now_d;
      }
    }
  }
  return c3y;
}

/* _cr_sing_atom(): check if atom [a] is indirect and equal to noun [b]
*/
static inline c3_o
_cr_sing_atom(u3_atom a, u3_noun b)
{
  //  [a] is an atom, not pointer-equal to noun [b].
  //  if they're not both indirect atoms, they can't be equal.
  //
  if (  (c3n == u3a_is_pug(a))
     || (c3n == u3a_is_pug(b)) )
  {
    return c3n;
  }
  else {
    u3a_atom* a_u = u3a_to_ptr(a);
    u3a_atom* b_u = u3a_to_ptr(b);

    //  [a] and [b] are not equal if their mugs are present and not equal.
    //
    if ( c3n == _cr_sing_mug((u3a_noun*)a_u, (u3a_noun*)b_u) ) {
      return c3n;
    }
    else if ( c3_unlikely(u3a_atom_far(a_u) || u3a_atom_far(b_u)) ) {
      return _cr_sing_far(a_u, b_u);
    }
    else {
      c3_w a_w = a_u->len_w;
      c3_w b_w = b_u->len_w;

      //  [a] and [b] are not equal if their lengths are not equal
      //
      if ( a_w != b_w ) {
        return c3n;
      }
      //  the byte count in size_t, so it can't wrap at 32 bits
      //
      else if ( 0 != memcmp(a_u->buf_w, b_u->buf_w,
                            (size_t)a_w * sizeof(*a_u->buf_w)) )
      {
        return c3n;
      }
    }
  }

  return c3y;
}

/* _cr_sing_wed(): unify the children [*a] and [*b] of equal cells.
*/
static inline __attribute__((always_inline)) void
_cr_sing_wed(u3_noun *restrict a, u3_noun *restrict b)
{
  if ( *a != *b ) {
    u3a_wed(a, b);
  }
}

/* _cr_sing_walk(): unifying equality, and with [ord_f] order.
**
**   each equal pair of children met is unified: merged on a road, or
**   (if both are senior to every road below home) through one of their
**   slots, deferring the loss of the old value (see u3a_wed()). a pair
**   met again is then pointer-equal, so a comparison, and its repeats,
**   stay linear on every road, promoting or not. only a pair u3a_wed()
**   leaves (both on a promoting road's child, a home count at its limit,
**   or under memory debugging a lose list out of room) is compared again
**   in full.
**
**   produces 0 if [a] and [b] are equal. without [ord_f], 1 if not. with
**   it, the order of the first unequal pair in a head-first walk of both
**   nouns: an atom before a cell, two atoms by [ord_f], which is 0 only
**   for equal atoms, so each pair of atoms is compared once. unequal mugs
**   on two cells then end nothing, as they say that the cells differ but
**   not where.
*/
static inline __attribute__((always_inline)) c3_i
_cr_sing_walk(u3_noun a, u3_noun b, c3_i (*ord_f)(u3_atom, u3_atom))
{
  u3a_cell*    a_u;
  u3a_cell*    b_u;
  eqframe*     fam_u;
  u3a_pile     pil_u;
  c3_i         ret_i;

  //  initialize stack control, push arguments onto the stack (none-frame)
  //
  u3a_pile_prep(&pil_u, sizeof(eqframe), alignof(eqframe));
  fam_u = _cr_sing_push(&pil_u, a, b);

  //  loop while arguments are on the stack
  //
  while ( c3n == u3a_pile_done(&pil_u) ) {
    a = fam_u->a;
    b = fam_u->b;

    switch ( fam_u->sat_y ) {

      //  [a] and [b] are arbitrary nouns
      //
      case SING_NONE: {
        if ( a == b ) {
          break;
        }
        else if ( c3y == u3a_is_atom(a) ) {
          if ( ord_f ) {
            if ( c3n == u3a_is_atom(b) ) {
              ret_i = -1;
              goto unequal;
            }
            else if ( 0 != (ret_i = ord_f(a, b)) ) {
              goto unequal;
            }
            else {
              break;
            }
          }
          else if ( c3n == _cr_sing_atom(a, b) ) {
            ret_i = 1;
            goto unequal;
          }
          else {
            break;
          }
        }
        else if ( c3y == u3a_is_atom(b) ) {
          ret_i = 1;
          goto unequal;
        }
        //  [a] and [b] are cells
        //
        else {
          a_u = u3a_to_ptr(a);
          b_u = u3a_to_ptr(b);

          //  short-circuiting mug check
          //
          if (  !ord_f
             && (c3n == _cr_sing_mug((u3a_noun*)a_u, (u3a_noun*)b_u)) )
          {
            ret_i = 1;
            goto unequal;
          }
          //  upgrade none-frame to head-frame, check heads
          //
          else {
            fam_u->sat_y = SING_HEAD;
            fam_u = _cr_sing_push(&pil_u, a_u->hed, b_u->hed);
            continue;
          }
        }
      } break;

      //  cells [a] and [b] have equal heads
      //
      case SING_HEAD: {
        a_u = u3a_to_ptr(a);
        b_u = u3a_to_ptr(b);
        _cr_sing_wed(&(a_u->hed), &(b_u->hed));

        //  upgrade head-frame to tail-frame, check tails
        //
        fam_u->sat_y = SING_TAIL;
        fam_u = _cr_sing_push(&pil_u, a_u->tel, b_u->tel);
        continue;
      }

      //  cells [a] and [b] are equal
      //
      case SING_TAIL: {
        a_u = u3a_to_ptr(a);
        b_u = u3a_to_ptr(b);
        _cr_sing_wed(&(a_u->tel), &(b_u->tel));
      } break;

      default: {
        u3_assert(0);
      } break;
    }

    fam_u = u3a_pop(&pil_u);
  }

  return 0;

unequal:
  u3R->cap_p = pil_u.top_p;
  return ret_i;
}

/* _cr_sing(): unifying equality.
*/
static c3_o
_cr_sing(u3_noun a, u3_noun b)
{
  return ( 0 == _cr_sing_walk(a, b, 0) ) ? c3y : c3n;
}

/* u3r_sing(): Yes iff [a] and [b] are the same noun.
*/
c3_o
u3r_sing_imp(u3_noun a, u3_noun b)
{
  c3_o ret_o;
  u3t_on(euq_o);
  ret_o = _cr_sing(a, b);
  u3t_off(euq_o);
  return ret_o;
}

/* u3r_sing_wed(): u3r_sing() on two slots, unifying the slots themselves
**   when equal, as unification does for the children it compares. see
**   retrieve.h for what a slot must be: a slot off the loom, or on u3R's
**   stack, is u3R's, and is written as u3R's heap would be. one on an
**   older road's stack, or off the loom but holding a count on home, is
**   not allowed.
*/
c3_o
u3r_sing_wed_imp(u3_noun* a, u3_noun* b)
{
  if ( *a == *b ) {
    return c3y;
  }

  if ( c3n == u3r_sing(*a, *b) ) {
    return c3n;
  }
  else if ( *a != *b ) {
    //  cores sharing a call site converge on one battery: each check
    //  keeps the value u3a_wed() prefers, in the cache or the core
    //
    u3a_wed(a, b);
  }
  return c3y;
}

/* u3r_rift(): order [a] and [b] where they first differ, head first: an
**   atom before a cell, two atoms by [ord_f] (0 only if they are equal).
**   <0, 0 if they are equal, or >0. unifies as u3r_sing().
*/
c3_i
u3r_rift(u3_noun a, u3_noun b, c3_i (*ord_f)(u3_atom, u3_atom))
{
  c3_i ret_i;

  if ( a == b ) {
    return 0;
  }

  u3t_on(euq_o);
  ret_i = _cr_sing_walk(a, b, ord_f);
  u3t_off(euq_o);
  return ret_i;
}

c3_o
u3r_fing(u3_noun a,
           u3_noun b)
{
  return (a == b) ? c3y : c3n;
}

/* u3r_sing_cell():
**
**   Yes iff `[p q]` and `b` are the same noun.
*/
c3_o
u3r_sing_cell(u3_noun p,
                u3_noun q,
                u3_noun b)
{
  return c3a(_(u3a_is_cell(b)),
                c3a(u3r_sing(p, u3a_h(b)),
                       u3r_sing(q, u3a_t(b))));
}
c3_o
u3r_fing_cell(u3_noun p,
                u3_noun q,
                u3_noun b)
{
  return c3a(_(u3a_is_cell(b)),
                c3a(u3r_fing(p, u3a_h(b)),
                       u3r_fing(q, u3a_t(b))));
}

/* u3r_sing_mixt():
**
**   Yes iff `[p q]` and `b` are the same noun.
*/
c3_o
u3r_sing_mixt(const c3_c* p_c,
                u3_noun     q,
                u3_noun     b)
{
  return c3a(_(u3a_is_cell(b)),
                c3a(u3r_sing_c(p_c, u3a_h(b)),
                       u3r_sing(q, u3a_t(b))));
}
c3_o
u3r_fing_mixt(const c3_c* p_c,
                u3_noun     q,
                u3_noun     b)
{
  return c3a(_(u3a_is_cell(b)),
                c3a(u3r_sing_c(p_c, u3a_h(b)),
                       u3r_fing(q, u3a_t(b))));
}

/* u3r_sing_trel():
**
**   Yes iff `[p q r]` and `b` are the same noun.
*/
c3_o
u3r_sing_trel(u3_noun p,
                u3_noun q,
                u3_noun r,
                u3_noun b)
{
  return c3a(_(u3a_is_cell(b)),
                c3a(u3r_sing(p, u3a_h(b)),
                       u3r_sing_cell(q, r, u3a_t(b))));
}
c3_o
u3r_fing_trel(u3_noun p,
                u3_noun q,
                u3_noun r,
                u3_noun b)
{
  return c3a(_(u3a_is_cell(b)),
                c3a(u3r_fing(p, u3a_h(b)),
                       u3r_fing_cell(q, r, u3a_t(b))));
}

/* u3r_sing_qual():
**
**   Yes iff `[p q r]` and `b` are the same noun.
*/
c3_o
u3r_sing_qual(u3_noun p,
                u3_noun q,
                u3_noun r,
                u3_noun s,
                u3_noun b)
{
  return c3a(_(u3a_is_cell(b)),
                c3a(u3r_sing(p, u3a_h(b)),
                       u3r_sing_trel(q, r, s, u3a_t(b))));
}
c3_o
u3r_fing_qual(u3_noun p,
                u3_noun q,
                u3_noun r,
                u3_noun s,
                u3_noun b)
{
  return c3a(_(u3a_is_cell(b)),
                c3a(u3r_fing(p, u3a_h(b)),
                       u3r_fing_trel(q, r, s, u3a_t(b))));
}

/* u3r_nord():
**
**   Return 0, 1 or 2 if `a` is below, equal to, or above `b`.
*/
u3_atom
u3r_nord(u3_noun a,
        u3_noun b)
{
  u3_assert(u3_none != a);
  u3_assert(u3_none != b);

  if ( a == b ) {
    return 1;
  }
  else {
    if ( _(u3a_is_atom(a)) ) {
      if ( !_(u3a_is_atom(b)) ) {
        return 0;
      } else {
        if ( _(u3a_is_cat(a)) ) {
          if ( _(u3a_is_cat(b)) ) {
            return (a < b) ? 0 : 2;
          }
          else return 0;
        }
        else if ( _(u3a_is_cat(b)) ) {
          return 2;
        }
        else {
          u3r_peek a_u_v;
          const u3r_peek* a_u = u3r_look(&a_u_v, u3a_to_ptr(a));
          u3r_peek b_u_v;
          const u3r_peek* b_u = u3r_look(&b_u_v, u3a_to_ptr(b));

          c3_w w_rez = a_u->len_w;
          c3_w w_mox = b_u->len_w;

          if ( w_rez != w_mox ) {
            return (w_rez < w_mox) ? 0 : 2;
          }
          else {
            c3_w i_w;

            for ( i_w = 0; i_w < w_rez; i_w++ ) {
              c3_w ai_w = a_u->buf_w[i_w];
              c3_w bi_w = b_u->buf_w[i_w];

              if ( ai_w != bi_w ) {
                return (ai_w < bi_w) ? 0 : 2;
              }
            }
            return 1;
          }
        }
      }
    } else {
      if ( _(u3a_is_atom(b)) ) {
        return 2;
      } else {
        u3_atom c = u3r_nord(u3a_h(a), u3a_h(b));

        if ( 1 == c ) {
          return u3r_nord(u3a_t(a), u3a_t(b));
        } else {
          return c;
        }
      }
    }
  }
}

/* u3r_sing_c(): cord/C-string value equivalence.
*/
c3_o
u3r_sing_c(const c3_c* a_c,
           u3_noun     b)
{
  u3_assert(u3_none != b);

  if ( !_(u3a_is_atom(b)) ) {
    return c3n;
  }
  else {
    size_t len_i = strlen(a_c);
    c3_w   wor_w;

    //  an atom's bytes are in order in its words on a little-endian host
    //
    STATIC_ASSERT( __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__,
                   "atom byte order" );

    if ( len_i != u3r_met(3, b) ) {
      return c3n;
    }
    return __( 0 == memcmp(u3r_word_buffer(&b, &wor_w), a_c, len_i) );
  }
}

/* u3r_bush():
**
**   Factor [a] as a bush [b.[p q] c].
*/
c3_o
u3r_bush(u3_noun  a,
           u3_noun* b,
           u3_noun* c)
{
  u3_assert(u3_none != a);

  if ( _(u3a_is_atom(a)) ) {
    return c3n;
  }
  else {
    *b = u3a_h(a);

    if ( _(u3a_is_atom(*b)) ) {
      return c3n;
    } else {
      *c = u3a_t(a);
      return c3y;
    }
  }
}

/* u3r_bite(): retrieve/default $bloq and $step from $bite.
*/
c3_o
u3r_bite(u3_noun bite, u3_atom* bloq, u3_atom *step)
{
  u3_noun hed, tal;

  if ( c3n == u3r_cell(bite, &hed, &tal) ) {
    *bloq = bite;
    *step = 1;
    return c3y;
  }
  else if (  (c3n == u3a_is_atom(hed))
          || (c3n == u3a_is_atom(tal)) )
  {
    return c3n;
  }
  else {
    *bloq = hed;
    *step = tal;
    return c3y;
  }
}

/* u3r_p():
**
**   & [0] if [a] is of the form [b *c].
*/
c3_o
u3r_p(u3_noun  a,
        u3_noun  b,
        u3_noun* c)
{
  u3_noun feg, nux;

  if ( (c3y == u3r_cell(a, &feg, &nux)) &&
       (c3y == u3r_sing(feg, b)) )
  {
    if ( c ) *c = nux;
    return c3y;
  }
  else return c3n;
}

/* u3r_pq():
**
**   & [0] if [a] is of the form [b *c d].
*/
c3_o
u3r_pq(u3_noun  a,
         u3_noun  b,
         u3_noun* c,
         u3_noun* d)
{
  u3_noun nux;

  if ( (c3y == u3r_p(a, b, &nux)) &&
       (c3y == u3r_cell(nux, c, d)) )
  {
    return c3y;
  }
  else return c3n;
}

/* u3r_pqr():
**
**   & [0] if [a] is of the form [b *c *d *e].
*/
c3_o
u3r_pqr(u3_noun  a,
          u3_noun  b,
          u3_noun* c,
          u3_noun* d,
          u3_noun* e)
{
  u3_noun nux;

  if ( (c3y == u3r_p(a, b, &nux)) &&
       (c3y == u3r_trel(nux, c, d, e)) )
  {
    return c3y;
  }
  else return c3n;
}

/* u3r_pqrs():
**
**   & [0] if [a] is of the form [b *c *d *e *f].
*/
c3_o
u3r_pqrs(u3_noun  a,
           u3_noun  b,
           u3_noun* c,
           u3_noun* d,
           u3_noun* e,
           u3_noun* f)
{
  u3_noun nux;

  if ( (c3y == u3r_p(a, b, &nux)) &&
       (c3y == u3r_qual(nux, c, d, e, f)) )
  {
    return c3y;
  }
  else return c3n;
}

/* u3r_met():
**
**   Return the size of (b) in bits, rounded up to
**   (1 << a_y).
**
**   For example, (a_y == 3) returns the size in bytes.
**   NB: (a_y) must be < 37.
*/
// XX: 64 make 64 in 32 bit case too, change all callsites to c3_d
c3_w
u3r_met(c3_y  a_y,
        u3_atom b)
{
  c3_dessert(u3_none != b);
  c3_dessert(_(u3a_is_atom(b)));

  if ( b == 0 ) {
    return 0;
  }
  /* gal_w: number of words besides (daz_w) in (b).
  ** daz_w: top word in (b).
  */
  c3_w gal_w;
  c3_w daz_w;

  if ( _(u3a_is_cat(b)) ) {
    gal_w = 0;
    daz_w = b;
  }
  else {
    u3a_atom* b_u = u3a_to_ptr(b);

    if ( c3_unlikely(u3a_atom_far(b_u)) ) {
      c3_d met_d = u3r_met_d(a_y, b);

      if ( met_d > c3_w_max ) {
        return u3m_bail(c3__fail);
      }
      return (c3_w)met_d;
    }

    gal_w = (b_u->len_w) - 1;
    daz_w = b_u->buf_w[gal_w];
  }

  /* 5 because 1<<2 bytes in c3_w, 1<<3 bits in byte.
     aka log2(CHAR_BIT * sizeof gal_w)
     a_y < 5 informs whether we shift return left or right
     */
  if (a_y < u3a_word_bits_log) {
    c3_y max_y = (1 << a_y) - 1;
    c3_y gow_y = u3a_word_bits_log - a_y;

    if (gal_w > ((c3_w_max - (u3a_word_bits + max_y)) >> gow_y))
      return u3m_bail(c3__fail);

    return (gal_w << gow_y)
      + ((c3_bits_word(daz_w) + max_y)
         >> a_y);
  }
  c3_y gow_y = (a_y - u3a_word_bits_log);
  return ((gal_w + 1) + (((c3_w)1 << gow_y) - 1)) >> gow_y;
}

/* u3r_bytes_lend(): the first [len_d] bytes of [a], in place if they
**   are all there.
*/
const c3_y*
u3r_bytes_lend(u3_atom a, c3_d len_d, c3_y** fre_y)
{
  *fre_y = 0;

  if ( c3y == u3a_is_pug(a) ) {
    u3a_atom* vat_u = u3a_to_ptr(a);

    if ( u3a_atom_far(vat_u) ) {
      c3_d        hav_d;
      const c3_y* byt_y = u3r_far_bytes(vat_u, &hav_d);

      //  zeros follow them to an 8-byte boundary (see u3f_flat())
      //
      if ( len_d <= ((hav_d + 7) & ~7ULL) ) {
        return byt_y;
      }
    }
    else if ( len_d <= ((c3_d)vat_u->len_w * sizeof(c3_w)) ) {
      return (const c3_y*)vat_u->buf_w;
    }
  }

  if ( len_d > c3_w_max ) {
    u3m_bail(c3__fail);
  }

  *fre_y = u3a_malloc((c3_w)len_d);
  u3r_bytes(0, (c3_w)len_d, *fre_y, a);
  return *fre_y;
}

/* u3r_spans(): the spans of [len_d] bytes of [a], if it's a far
**   atom: at [spa_u], which holds one more than an atom can have, for
**   zeros past its end. produces their count, or 0.
*/
c3_w
u3r_spans(u3_atom a, c3_d len_d, u3f_span* spa_u)
{
  if ( c3y == u3a_is_pug(a) ) {
    u3a_atom* vat_u = u3a_to_ptr(a);

    if ( u3a_atom_far(vat_u) ) {
      u3a_far* far_u = u3a_far_of(vat_u);
      c3_w     num_w = (c3_w)far_u->num_d;
      c3_d     hav_d = 0;
      c3_w     i_w;

      for ( i_w = 0; (i_w < num_w) && (hav_d < len_d); i_w++ ) {
        spa_u[i_w] = far_u->spa_u[i_w];
        spa_u[i_w].len_d = c3_min(spa_u[i_w].len_d, len_d - hav_d);
        hav_d += spa_u[i_w].len_d;
      }

      if ( hav_d < len_d ) {
        memset(&spa_u[i_w], 0, sizeof(*spa_u));
        spa_u[i_w++].len_d = len_d - hav_d;
      }
      return i_w;
    }
  }
  return 0;
}

/* u3r_met_d(): as u3r_met(), whatever the length.
*/
c3_d
u3r_met_d(c3_y    a_y,
          u3_atom b)
{
  c3_d bit_d;

  if ( b == 0 ) {
    return 0;
  }
  else if ( _(u3a_is_cat(b)) ) {
    bit_d = c3_bits_word(b);
  }
  else {
    u3a_atom* b_u = u3a_to_ptr(b);

    if ( c3_unlikely(u3a_atom_far(b_u)) ) {
      u3a_far* far_u = u3a_far_of(b_u);
      c3_y     top_y;

      if ( a_y >= 3 ) {
        c3_y gow_y = a_y - 3;

        return (far_u->len_d + ((1ULL << gow_y) - 1)) >> gow_y;
      }

      if ( c3n == u3f_read(far_u->spa_u, (c3_w)far_u->num_d,
                           far_u->len_d - 1, 1, &top_y) )
      {
        return u3m_bail(c3__fail);
      }
      if ( far_u->len_d > (c3_d_max >> 3) ) {
        return u3m_bail(c3__fail);
      }
      bit_d = ((far_u->len_d - 1) << 3) + c3_bits_word((c3_w)top_y);
    }
    else {
      c3_w gal_w = b_u->len_w - 1;

      bit_d = ((c3_d)gal_w << u3a_word_bits_log)
            + c3_bits_word(b_u->buf_w[gal_w]);
    }
  }

  return (bit_d + ((1ULL << a_y) - 1)) >> a_y;
}

/* u3r_bit():
**
**   Return bit (a_w) of (b).
*/
c3_b
u3r_bit(c3_w    a_w,
          u3_atom b)
{
  u3_assert(u3_none != b);
  u3_assert(_(u3a_is_atom(b)));

  if ( _(u3a_is_cat(b)) ) {
    if ( a_w >= (u3a_word_bits - 1) ) {
      return 0;
    }
    else return (1 & (b >> a_w));
  }
  else {
    u3r_peek b_u_v;
    const u3r_peek* b_u = u3r_look(&b_u_v, u3a_to_ptr(b));
    c3_y        vut_y = (a_w & (u3a_word_bits - 1));
    c3_w        pix_w = (a_w >> u3a_word_bits_log);

    if ( pix_w >= b_u->len_w ) {
      return 0;
    }
    else {
      c3_w nys_w = b_u->buf_w[pix_w];

      return (1 & (nys_w >> vut_y));
    }
  }
}

/* u3r_byte():
**
**   Return byte (a_w) of (b).
*/
c3_y
u3r_byte(c3_w    a_w,
           u3_atom b)
{
  u3_assert(u3_none != b);
  u3_assert(_(u3a_is_atom(b)));

  if ( _(u3a_is_cat(b)) ) {
    if ( a_w > (u3a_word_bytes - 1) ) {
      return 0;
    }
    else return (255 & (b >> (a_w << 3)));
  }
  else {
    u3r_peek b_u_v;
    const u3r_peek* b_u = u3r_look(&b_u_v, u3a_to_ptr(b));
    c3_y      vut_y = (a_w & (u3a_word_bytes - 1));
    c3_w      pix_w = (a_w >> u3a_word_bytes_shift);

    if ( pix_w >= b_u->len_w ) {
      return 0;
    }
    else {
      c3_w nys_w = b_u->buf_w[pix_w];

      return (255 & (nys_w >> (vut_y << 3)));
    }
  }
}

/* u3r_bytes():
**
**  Copy bytes (a_w) through (a_w + b_w - 1) from (d) to (c).
*/
void
u3r_bytes(c3_w    a_w,
          c3_w    b_w,
          c3_y*   c_y,
          u3_atom d)
{
  u3_assert(u3_none != d);
  u3_assert(_(u3a_is_atom(d)));

  c3_y* buf_y;
  c3_w  len_w;

  STATIC_ASSERT(c3_endian == c3_endian_little, "");
  if ( _(u3a_is_cat(d)) ) {
    buf_y = (c3_y*)&d;
    len_w = sizeof(c3_w);
  }
  else {
    u3a_atom* d_u = u3a_to_ptr(d);

    if ( c3_unlikely(u3a_atom_far(d_u)) ) {
      u3a_far* far_u = u3a_far_of(d_u);

      if ( c3n == u3f_read(far_u->spa_u, (c3_w)far_u->num_d, a_w, b_w, c_y) ) {
        u3m_bail(c3__fail);
      }
      return;
    }

    buf_y = (c3_y*)d_u->buf_w;
    len_w = d_u->len_w * sizeof(c3_w);
  }

  {
    c3_w hav_w = ( a_w < len_w ) ? (len_w - a_w) : 0;
    c3_w z_w   = c3_min(b_w, hav_w);

    //  guarded so [buf_y + a_w] is only formed when in bounds
    //
    if ( z_w ) {
      memcpy(c_y, buf_y + a_w, z_w);
    }
    memset(c_y + z_w, 0, b_w - z_w);
  }
}

/* u3r_bytes_fit():
**
**  Copy (len_w) bytes of (a) into (buf_y) if it fits, returning overage
*/
c3_w
u3r_bytes_fit(c3_w len_w, c3_y *buf_y, u3_atom a)
{
  c3_w met_w = u3r_met(3, a);
  if ( met_w <= len_w ) {
    u3r_bytes(0, len_w, buf_y, a);
    return 0;
  }
  else {
    return met_w - len_w;
  }
}

/* u3r_bytes_alloc():
**
**  Copy (len_w) bytes starting at (a_w) from (b) into a fresh allocation.
*/
c3_y*
u3r_bytes_alloc(c3_w    a_w,
                c3_w    len_w,
                u3_atom b)
{
  c3_y* b_y = u3a_malloc(len_w);
  u3r_bytes(a_w, len_w, b_y, b);
  return b_y;
}

/* u3r_bytes_all():
**
**  Allocate and return a new byte array with all the bytes of (a),
**  storing the length in (len_w).
*/
c3_y*
u3r_bytes_all(c3_w* len_w, u3_atom a)
{
  c3_w met_w = *len_w = u3r_met(3, a);
  return u3r_bytes_alloc(0, met_w, a);
}

/* _mpz_init_set_word():
**
**   Initialize (a_mp) from a single word (b_w).
**   Uses mpz_import when unsigned long is narrower than c3_w (e.g. Windows).
*/
static void
_mpz_init_set_word(mpz_t a_mp, c3_w b_w)
{
  if ( sizeof(unsigned long int) >= sizeof(b_w) ) {
    mpz_init_set_ui(a_mp, b_w);
  }
  else {
    mpz_init2(a_mp, u3a_word_bits);
    mpz_import(a_mp, 1, -1, sizeof(c3_w), 0, 0, &b_w);
  }
}

/* u3r_mp():
**
**   Copy (b) into (a_mp).
*/
void
u3r_mp(mpz_t   a_mp,
       u3_atom b)
{
  u3_assert(u3_none != b);
  u3_assert(_(u3a_is_atom(b)));

  if ( _(u3a_is_cat(b)) ) {
    _mpz_init_set_word(a_mp, b);
  }
  else {
    u3r_peek b_u_v;
    const u3r_peek* b_u = u3r_look(&b_u_v, u3a_to_ptr(b));
    c3_w    len_w = b_u->len_w;
    c3_d    bit_d = (c3_d)len_w << u3a_word_bits_log;

    //  avoid reallocation on import, if possible
    //
    //mpz_init2(a_mp, (c3_w)c3_min(bit_d, UINT32_MAX));
    assert(bit_d <= c3_w_max);
    mpz_init2(a_mp, bit_d);
    mpz_import(a_mp, len_w, -1, sizeof(c3_w), 0, 0, b_u->buf_w);
  }
}

/* u3r_short():
**
**   Return short (a_w) of (b).
*/
// XX: what
c3_s
u3r_short(c3_w  a_w,
          u3_atom b)
{
  u3_assert( u3_none != b );
  u3_assert( c3y == u3a_is_atom(b) );

  c3_w wor_w;

  if ( c3y == u3a_is_cat(b) ) wor_w = b;
  else {
    u3r_peek b_u_v;
    const u3r_peek* b_u = u3r_look(&b_u_v, u3a_to_ptr(b));
    c3_w    nix_w = a_w >> u3a_word_words;

    if ( nix_w >= b_u->len_w ) {
      return 0;
    }
    else {
      wor_w = b_u->buf_w[nix_w];
      a_w &= (1 << u3a_word_words) - 1;
    }
  }

  switch ( a_w ) {
#ifndef VERE64
    case 0:  return wor_w & 0xffff;
    case 1:  return wor_w >> 16;
#else
    case 0:  return wor_w & 0xffff;
    case 1:  return (wor_w >> 16) & 0xffff;
    case 2:  return (wor_w >> 32) & 0xffff;
    case 3:  return wor_w >> 48;
#endif
  }
  return 0; // unreachable, but needed for return in all code paths
}

/* u3r_half():
**
**   Return half (a_w) of (b).
*/
c3_h
u3r_half(c3_w    a_w,
           u3_atom b)
{
  u3_assert(u3_none != b);
  u3_assert(_(u3a_is_atom(b)));

  if ( _(u3a_is_cat(b)) ) {
#ifdef VERE64
    if ( a_w > 1 )
      return 0;
    else
      return (c3_h)((a_w == 0) ? b : b >> u3a_half_bits);
#else
    if ( a_w > 0 )
      return 0;
    else
      return b;
#endif
  }
  else {
    u3r_peek b_u_v;
    const u3r_peek* b_u = u3r_look(&b_u_v, u3a_to_ptr(b));
#ifdef VERE64
    if ( a_w >= (b_u->len_w * 2) ) {
#else
    if ( a_w >= b_u->len_w ) {
#endif
      return 0;
    }
    else return ((c3_h*)b_u->buf_w)[a_w];
  }
}

/* u3r_chub():
**
**   Return double-word (a_w) of (b).
*/
c3_d
u3r_chub(c3_w  a_w,
           u3_atom b)
{
#ifndef VERE64
  c3_w wlo_w = u3r_half(a_w * 2, b);
  c3_w whi_w = u3r_half(1 + (a_w * 2), b);

  return (((uint64_t)whi_w) << 32ULL) | ((uint64_t)wlo_w);
#else
  u3_assert(u3_none != b);
  u3_assert(_(u3a_is_atom(b)));

  if ( _(u3a_is_cat(b)) ) {
    if ( a_w > 0 ) {
      return 0;
    }
    else return b;
  }
  else {
    u3r_peek b_u_v;
    const u3r_peek* b_u = u3r_look(&b_u_v, u3a_to_ptr(b));

    if ( a_w >= b_u->len_w ) {
      return 0;
    }
    else return ((c3_d*)b_u->buf_w)[a_w];
  }
#endif
}

/* u3r_word():
**
**   Return word (a_w) of (b).
*/
c3_w
u3r_word(c3_w    a_w,
           u3_atom b)
{
#ifndef VERE64
  return u3r_half(a_w, b);
#else
  return u3r_chub(a_w, b);
#endif
}

/* u3r_half_fit():
**
**   Fill (out_w) with (a) if it fits, returning success.
*/
c3_t
u3r_half_fit(c3_h *out_h, u3_atom a)
{
  if ( u3r_met(5, a) > 1 ) {
    return 0;
  }
  else {
    *out_h = u3r_half(0, a);
    return 1;
  }
}

/* u3r_chub_fit():
**
**   Fill (out_w) with (a) if it fits, returning success.
*/
c3_t
u3r_chub_fit(c3_d *out_d, u3_atom a)
{
  if ( u3r_met(6, a) > 1 ) {
    return 0;
  }
  else {
    *out_d = u3r_chub(0, a);
    return 1;
  }
}

/* u3r_chub_fit():
**
**   Fill (out_w) with (a) if it fits, returning success.
*/
c3_t
u3r_word_fit(c3_w *out_w, u3_atom a)
{
#ifndef VERE64
  return u3r_half_fit(out_w, a);
#else
  return u3r_chub_fit(out_w, a);
#endif
}

/* u3r_halfs():
**
**  Copy words (a_w) through (a_w + b_w - 1) from (d) to (c).
*/
void
u3r_halfs(c3_w    a_w,
          c3_w    b_w,
          c3_h*   c_h,
          u3_atom d)
{
  //  XX: assumes little-endian
  //
  u3r_bytes(a_w << 2, b_w << 2, (c3_y*)c_h, d);
}

/* u3r_chubs():
**
**  Copy double-words (a_w) through (a_w + b_w - 1) from (d) to (c).
*/
void
u3r_chubs(c3_w    a_w,
          c3_w    b_w,
          c3_d*   c_d,
          u3_atom d)
{
  //  XX: assumes little-endian
  //
  u3r_bytes(a_w << 3, b_w << 3, (c3_y*)c_d, d);
}

/* u3r_words():
**
**  Copy words (a_w) through (a_w + b_w - 1) from (d) to (c).
*/
void
u3r_words(c3_w    a_w,
          c3_w    b_w,
          c3_w*   c_w,
          u3_atom d)
{
  //  XX: assumes little-endian
  //
  u3r_bytes(a_w << u3a_word_bytes_shift,
            b_w << u3a_word_bytes_shift, (c3_y*)c_w, d);
}

/* u3r_safe_byte(): validate and retrieve byte.
*/
c3_o
u3r_safe_byte(u3_noun dat, c3_y* out_y)
{
  if (  (c3n == u3a_is_atom(dat))
     || (1 < u3r_met(3, dat)) )
  {
    return c3n;
  }

  *out_y = u3r_byte(0, dat);
  return c3y;
}

/* u3r_safe_word(): validate and retrieve word.
*/
c3_o
u3r_safe_half(u3_noun dat, c3_h* out_h)
{
  if (  (c3n == u3a_is_atom(dat))
     || (1 < u3r_met(5, dat)) )
  {
    return c3n;
  }

  *out_h = u3r_half(0, dat);
  return c3y;
}

/* u3r_safe_chub(): validate and retrieve chub.
*/
c3_o
u3r_safe_chub(u3_noun dat, c3_d* out_d)
{
  if (  (c3n == u3a_is_atom(dat))
     || (1 < u3r_met(6, dat)) )
  {
    return c3n;
  }

  *out_d = u3r_chub(0, dat);
  return c3y;
}

/* u3r_safe_chub(): validate and retrieve chub.
*/
c3_o
u3r_safe_word(u3_noun dat, c3_w* out_w)
{
#ifndef VERE64
  return u3r_safe_half(dat, out_w);
#else
  return u3r_safe_chub(dat, out_w);
#endif
}

/* _cr_chop_read(): [wid_g] bits (1 to a word's) of [src_w] from bit [bif_g],
**                  reading [src_w[1]] only where the bits reach it.
*/
static inline c3_w
_cr_chop_read(const c3_w* src_w, c3_g bif_g, c3_g wid_g)
{
  c3_w val_w = src_w[0] >> bif_g;

  if ( (c3_w)bif_g + wid_g > u3a_word_bits ) {
    val_w |= src_w[1] << (u3a_word_bits - bif_g);
  }

  return val_w & (~(c3_w)0 >> (u3a_word_bits - wid_g));
}

/* _cr_chop_put(): set [wid_g] bits (1 to a word's) of [*dst_w] at [bit_g]
**                 to [val_w], which has no bits above them.
*/
static inline void
_cr_chop_put(c3_w* dst_w, c3_g bit_g, c3_g wid_g, c3_w val_w)
{
  c3_w mas_w = (~(c3_w)0 >> (u3a_word_bits - wid_g)) << bit_g;

  *dst_w = (*dst_w & ~mas_w) | (val_w << bit_g);
}

/* _cr_chop_cap(): [a_w << sif_g], or [cap_d] where that is less;
**                 no shift overflows.
*/
static inline c3_d
_cr_chop_cap(c3_w a_w, c3_g sif_g, c3_d cap_d)
{
  if ( !a_w ) {
    return 0;
  }
  else if ( (sif_g >= u3a_chub_bits) || ((c3_d)a_w > (cap_d >> sif_g)) ) {
    return cap_d;
  }
  else {
    return (c3_d)a_w << sif_g;
  }
}

/* _cr_chop_bits(): u3r_chop_bits(), inlined into each entry point.
*/
static inline __attribute__((always_inline)) void
_cr_chop_bits(c3_g  bif_g,
              c3_d  wid_d,
              c3_g  bit_g,
              c3_w* dst_w,
        const c3_w* src_w)
{
  if ( !wid_d ) {
    return;
  }

  //  the first destination word
  //
  if ( bit_g || (wid_d < u3a_word_bits) ) {
    c3_g tib_g = u3a_word_bits - bit_g;

    if ( wid_d <= tib_g ) {
      _cr_chop_put(dst_w, bit_g, (c3_g)wid_d, _cr_chop_read(src_w, bif_g, (c3_g)wid_d));
      return;
    }

    _cr_chop_put(dst_w++, bit_g, tib_g, _cr_chop_read(src_w, bif_g, tib_g));
    wid_d -= tib_g;
    bif_g += tib_g;
    src_w += bif_g >> u3a_word_bits_log;
    bif_g &= u3a_word_bits - 1;
  }

  //  whole destination words
  //
  {
    size_t i_i, len_i = wid_d >> u3a_word_bits_log;

    if ( len_i ) {
      if ( !bif_g ) {
        memcpy(dst_w, src_w, len_i * sizeof(c3_w));
      }
      else {
        c3_g fib_g = u3a_word_bits - bif_g;

        for ( i_i = 0; i_i < len_i; i_i++ ) {
          dst_w[i_i] = (src_w[i_i] >> bif_g) | (src_w[i_i + 1] << fib_g);
        }
      }

      src_w += len_i;
      dst_w += len_i;
      wid_d &= u3a_word_bits - 1;
    }
  }

  //  the last, partial word
  //
  if ( wid_d ) {
    _cr_chop_put(dst_w, 0, (c3_g)wid_d, _cr_chop_read(src_w, bif_g, (c3_g)wid_d));
  }
}

/* _cr_chop_zero(): clear [wid_d] (not 0) bits of [dst_w] from bit [bit_g].
*/
static inline __attribute__((always_inline)) void
_cr_chop_zero(c3_w* dst_w, c3_g bit_g, c3_d wid_d)
{
  if ( bit_g ) {
    c3_g tib_g = u3a_word_bits - bit_g;

    if ( wid_d <= tib_g ) {
      _cr_chop_put(dst_w, bit_g, (c3_g)wid_d, 0);
      return;
    }

    _cr_chop_put(dst_w++, bit_g, tib_g, 0);
    wid_d -= tib_g;
  }

  if ( wid_d >> u3a_word_bits_log ) {
    memset(dst_w, 0, (size_t)(wid_d >> u3a_word_bits_log) * sizeof(c3_w));
    dst_w += wid_d >> u3a_word_bits_log;
    wid_d &= u3a_word_bits - 1;
  }

  if ( wid_d ) {
    _cr_chop_put(dst_w, 0, (c3_g)wid_d, 0);
  }
}

/* u3r_chop_bits():
**
**   Set `wid_d` bits of `dst_w` at bit `bit_g` to those
**   of `src_w` at bit `bif_g`.
**
**   NB: [dst_w] must have space for [bit_g + wid_d] bits;
**       [src_w] must hold [bif_g + wid_d] bits.
*/
void
u3r_chop_bits(c3_g  bif_g,
              c3_d  wid_d,
              c3_g  bit_g,
              c3_w* dst_w,
        const c3_w* src_w)
{
  _cr_chop_bits(bif_g, wid_d, bit_g, dst_w, src_w);
}

/* _cr_chop_words(): u3r_chop_words(), inlined into each entry point.
*/
static inline __attribute__((always_inline)) void
_cr_chop_words(c3_g  met_g,
               c3_w  fum_w,
               c3_w  wid_w,
               c3_w  tou_w,
               c3_w* dst_w,
               c3_w  len_w,
         const c3_w* src_w)
{
  //  operate on words
  //
  if ( met_g >= u3a_word_bits_log ) {
    c3_g hut_g = met_g - u3a_word_bits_log;
    c3_d fum_d = _cr_chop_cap(fum_w, hut_g, len_w);
    //  the span fits: [dst_w] has space for it
    //
    c3_d tot_d = _cr_chop_cap(wid_w, hut_g, ~(c3_d)0);
    c3_d cop_d = ( fum_d >= len_w ) ? 0 : c3_min(tot_d, len_w - fum_d);

    dst_w += _cr_chop_cap(tou_w, hut_g, ~(c3_d)0);

    if ( cop_d ) {
      memcpy(dst_w, src_w + fum_d, (size_t)cop_d * sizeof(c3_w));
    }
    if ( tot_d > cop_d ) {
      memset(dst_w + cop_d, 0, (size_t)(tot_d - cop_d) * sizeof(c3_w));
    }
  }
  //  operate on bits
  //
  else {
    c3_d len_d = (c3_d)len_w << u3a_word_bits_log;
    c3_d fum_d = _cr_chop_cap(fum_w, met_g, len_d);
    c3_d tot_d = _cr_chop_cap(wid_w, met_g, ~(c3_d)0);
    c3_d cop_d = ( fum_d >= len_d ) ? 0 : c3_min(tot_d, len_d - fum_d);
    c3_d tou_d = (c3_d)tou_w << met_g;
    c3_d end_d = tou_d + cop_d;

    _cr_chop_bits(fum_d & (u3a_word_bits - 1),
                  cop_d,
                  tou_d & (u3a_word_bits - 1),
                  dst_w + (tou_d >> u3a_word_bits_log),
                  src_w + (fum_d >> u3a_word_bits_log));

    //  past the end of the source
    //
    if ( tot_d > cop_d ) {
      _cr_chop_zero(dst_w + (end_d >> u3a_word_bits_log),
                    end_d & (u3a_word_bits - 1),
                    tot_d - cop_d);
    }
  }
}

/* u3r_chop_words():
**
**   Into the bloq space of `met`, set `wid` bloqs of `dst_w`
**   at `tou` to those of `src_w` (`len_w` words) at `fum`,
**   which are zero past its end. Bits of `dst_w` outside
**   that span are unchanged.
**
**   NB: [dst_w] must have space for [tou_w + wid_w] bloqs
*/
void
u3r_chop_words(c3_g  met_g,
               c3_w  fum_w,
               c3_w  wid_w,
               c3_w  tou_w,
               c3_w* dst_w,
               c3_w  len_w,
         const c3_w* src_w)
{
  _cr_chop_words(met_g, fum_w, wid_w, tou_w, dst_w, len_w, src_w);
}

/* _cr_chop_far(): as u3r_chop_words(), from a far atom (see far.h):
**   its bytes are read a window at a time, and never mapped.
*/
static void
_cr_chop_far(c3_g            met_g,
             c3_w            fum_w,
             c3_w            wid_w,
             c3_w            tou_w,
             c3_w*           dst_w,
             const u3a_atom* vat_u)
{
  const u3a_far* far_u = u3a_far_of(vat_u);
  c3_d           end_d = far_u->len_d << 3;
  c3_w           cop_w;

  //  the bloqs of the span the atom holds
  //
  if (  (met_g > 60)
     || ((c3_d)fum_w > ((c3_d_max >> 1) >> met_g))
     || (((c3_d)fum_w << met_g) >= end_d) )
  {
    cop_w = 0;
  }
  else {
    c3_d hav_d = (end_d - ((c3_d)fum_w << met_g)
                  + ((1ULL << met_g) - 1)) >> met_g;

    cop_w = ( (c3_d)wid_w > hav_d ) ? (c3_w)hav_d : wid_w;
  }

  //  past the atom's end: zeros
  //
  if ( wid_w > cop_w ) {
    static const c3_w zer_w = 0;

    u3r_chop_words(met_g, 0, wid_w - cop_w, tou_w + cop_w, dst_w, 1, &zer_w);
  }

  wid_w = cop_w;

  if ( !wid_w ) {
    return;
  }

  {
    //  a megabyte at a time, or a block if that's more
    //
    c3_w  per_w = (met_g >= 23) ? 1 : c3_min(wid_w, (c3_w)1 << (23 - met_g));
    c3_d  cap_d = ((((c3_d)per_w << met_g) + 7) >> 3) + 1;
    c3_w  cap_w = (c3_w)((cap_d + sizeof(c3_w) - 1) / sizeof(c3_w));
    c3_w  sak_w[64];
    c3_w* buf_w = (cap_w <= 64) ? sak_w : u3a_malloc((c3_z)cap_w * sizeof(c3_w));

    while ( wid_w ) {
      c3_w now_w = c3_min(wid_w, per_w);
      c3_d pos_d = (c3_d)fum_w << met_g;
      c3_d ned_d = ((pos_d & 7) + ((c3_d)now_w << met_g) + 7) >> 3;
      c3_w ned_w = (c3_w)((ned_d + sizeof(c3_w) - 1) / sizeof(c3_w));

      buf_w[ned_w - 1] = 0;

      if ( c3n == u3f_read(far_u->spa_u, (c3_w)far_u->num_d,
                           pos_d >> 3, ned_d, (c3_y*)buf_w) )
      {
        u3m_bail(c3__fail);
      }

      u3r_chop_words(met_g, (c3_w)((pos_d & 7) >> met_g), now_w, tou_w,
                     dst_w, ned_w, buf_w);

      fum_w += now_w;
      tou_w += now_w;
      wid_w -= now_w;
    }

    if ( buf_w != sak_w ) {
      u3a_free(buf_w);
    }
  }
}

/* u3r_chop_atom(): u3r_chop() out of line.
*/
void
u3r_chop_atom(c3_g    met_g,
              c3_w    fum_w,
              c3_w    wid_w,
              c3_w    tou_w,
              c3_w*   dst_w,
              u3_atom src)
{
  if ( _(u3a_is_cat(src)) ) {
    _cr_chop_words(met_g, fum_w, wid_w, tou_w, dst_w, src ? 1 : 0, &src);
  }
  else {
    u3a_atom* vat_u = u3a_to_ptr(src);

    u3_assert(u3_none != src);
    u3_assert(_(u3a_is_atom(src)));

    if ( c3_unlikely(u3a_atom_far(vat_u)) ) {
      _cr_chop_far(met_g, fum_w, wid_w, tou_w, dst_w, vat_u);
      return;
    }

    //  bloqs under a word, into a span within one destination word,
    //  from bits the source holds
    //
    if ( (met_g < u3a_word_bits_log)
       && wid_w
       && (wid_w <= (c3_w)(u3a_word_bits >> met_g)) )
    {
      c3_g wid_g = wid_w << met_g;
      c3_d tou_d = (c3_d)tou_w << met_g;
      c3_g bit_g = tou_d & (u3a_word_bits - 1);
      c3_d len_d = (c3_d)vat_u->len_w << u3a_word_bits_log;

      if (  ((c3_w)bit_g + wid_g <= u3a_word_bits)
         && (fum_w <= ((len_d - wid_g) >> met_g)) )
      {
        c3_d fum_d = (c3_d)fum_w << met_g;

        _cr_chop_put(dst_w + (tou_d >> u3a_word_bits_log),
                     bit_g,
                     wid_g,
                     _cr_chop_read(vat_u->buf_w + (fum_d >> u3a_word_bits_log),
                                   fum_d & (u3a_word_bits - 1),
                                   wid_g));
        return;
      }
    }

    _cr_chop_words(met_g, fum_w, wid_w, tou_w, dst_w, vat_u->len_w, vat_u->buf_w);
  }
}

/* u3r_string(): `a` as malloced C string.
*/
c3_c*
u3r_string(u3_atom a)
{
  c3_w  met_w = u3r_met(3, a);
  c3_c* str_c = c3_malloc(met_w + 1);

  u3r_bytes(0, met_w, (c3_y*)str_c, a);
  str_c[met_w] = 0;
  return str_c;
}

/* u3r_tape(): `a`, a list of bytes, as malloced C string.
*/
c3_y*
u3r_tape(u3_noun a)
{
  u3_noun b;
  c3_w    i_w;
  c3_y    *a_y;

  for ( i_w = 0, b=a; c3y == u3a_is_cell(b); i_w++, b=u3a_t(b) )
    ;
  a_y = c3_malloc(i_w + 1);

  for ( i_w = 0, b=a; c3y == u3a_is_cell(b); i_w++, b=u3a_t(b) ) {
    a_y[i_w] = u3a_h(b);
  }
  a_y[i_w] = 0;

  return a_y;
}

/* u3r_mug_both(): Join two mugs.
*/
c3_m
u3r_mug_both(c3_m lef_l, c3_m rit_l)
{
  c3_y len_y = 4 + ((c3_bits_half(rit_l) + 0x7) >> 3);
  c3_h syd_h = 0xdeadbeef;
  c3_h   i_h = 0;
  c3_y buf_y[8];

  buf_y[0] = lef_l         & 0xff;
  buf_y[1] = (lef_l >>  8) & 0xff;
  buf_y[2] = (lef_l >> 16) & 0xff;
  buf_y[3] = (lef_l >> 24) & 0xff;
  buf_y[4] = rit_l         & 0xff;
  buf_y[5] = (rit_l >>  8) & 0xff;
  buf_y[6] = (rit_l >> 16) & 0xff;
  buf_y[7] = (rit_l >> 24) & 0xff;

  while ( i_h < 8 ) {
    c3_h haz_h;
    c3_m ham_m;

    MurmurHash3_x86_32(buf_y, len_y, syd_h, &haz_h);
    ham_m = (haz_h >> 31) ^ (haz_h & 0x7fffffff);

    if ( 0 == ham_m ) {
      syd_h++; i_h++;
    }
    else {
      return ham_m;
    }
  }

  return 0xfffe;
}

/* u3r_mug_bytes(): Compute the mug of `buf`, `len`, LSW first.
*/
c3_m
u3r_mug_bytes(const c3_y *buf_y,
              c3_d        len_d)
{
  c3_h syd_h = 0xcafebabe;
  c3_h   i_h = 0;

  while ( i_h < 8 ) {
    c3_h haz_h;
    c3_m ham_m;

    //  the whole length, not its low 32 bits: +muk hashes every block
    //  and only folds (end 5 len) into the final mix, as murmur3 does
    //
    MurmurHash3_x86_32(buf_y, (size_t)len_d, syd_h, &haz_h);
    ham_m = (haz_h >> 31) ^ (haz_h & 0x7fffffff);

    if ( 0 == ham_m ) {
      syd_h++; i_h++;
    }
    else {
      return ham_m;
    }
  }

  return 0x7fff;
}

/* u3r_mug_c(): Compute the mug of `a`, LSB first.
*/
c3_m
u3r_mug_c(const c3_c* a_c)
{
  return u3r_mug_bytes((c3_y*)a_c, strlen(a_c));
}

/* u3r_mug_cell(): Compute the mug of the cell `[hed tel]`.
*/
c3_m
u3r_mug_cell(u3_noun hed,
             u3_noun tel)
{
  c3_h lus_h = u3r_mug(hed);
  c3_h biq_h = u3r_mug(tel);

  return u3r_mug_both(lus_h, biq_h);
}

/* u3r_mug_chub(): Compute the mug of `num`, LSW first.
*/
c3_m
u3r_mug_chub(c3_d num_d)
{
  return u3r_mug_chubs(&num_d, 1);
}

/* u3r_mug_words(): 31-bit nonzero MurmurHash3 on raw words.
*/
c3_m
u3r_mug_halfs(const c3_h* key_h, c3_w len_w)
{
  c3_d byt_d;

  //  ignore trailing zeros
  //
  while ( len_w && !key_h[len_w - 1] ) {
    len_w--;
  }

  //  calculate byte-width a la u3r_met(3, ...), in 64 bits: 2^30 halfs
  //  or more are 4GiB or more
  //
  if ( !len_w ) {
    byt_d = 0;
  }
  else {
    c3_d gal_d = len_w - 1;
    c3_h daz_h = key_h[gal_d];

    byt_d = (gal_d << 2) + ((c3_bits_half(daz_h) + 7) >> 3);
  }

  //  XX: assumes little-endian
  //
  return u3r_mug_bytes((c3_y*)key_h, byt_d);
}

/* u3r_mug_chubs(): 31-bit nonzero MurmurHash3 on raw chubs.
*/
c3_m
u3r_mug_chubs(const c3_d* key_d, c3_w len_w)
{
  c3_d byt_w;

  //  ignore trailing zeros
  //
  while ( len_w && !key_d[len_w - 1] ) {
    len_w--;
  }

  //  calculate byte-width a la u3r_met(3, ...)
  //
  if ( !len_w ) {
    byt_w = 0;
  }
  else {
    c3_d gal_w = len_w - 1;
    c3_d daz_w = key_d[gal_w];

    byt_w = (gal_w << 3) + ((c3_bits_chub(daz_w) + 7) >> 3);
  }

  //  XX: assumes little-endian
  //
  return u3r_mug_bytes((c3_y*)key_d, byt_w);
}

/* u3r_mug_words(): 31-bit nonzero MurmurHash3 on raw words.
*/
c3_m
u3r_mug_words(const c3_w* key_w, c3_w len_w)
{
#ifndef VERE64
  return u3r_mug_halfs(key_w, len_w);
#else
  return u3r_mug_chubs(key_w, len_w);
#endif
}

/* u3r_mug_word(): 31-bit nonzero MurmurHash3 of a single word.
*/
c3_l
u3r_mug_word(c3_w key_w)
{
  return u3r_mug_words(&key_w, 1);
}


/* _cr_mug: stack frame for recording cell traversal
**          !mug == head-frame
*/
typedef struct {
  c3_h  mug_h;
  u3_cell cel;
} _cr_mugf;

/* _cr_mug_next(): advance mug calculation, pushing cells onto the stack.
*/
static inline c3_h
_cr_mug_next(u3a_pile* pil_u, u3_noun veb)
{
  while ( 1 ) {
    //  veb is a direct atom, mug is not memoized
    //
    if ( c3y == u3a_is_cat(veb) ) {
      return (c3_h)u3r_mug_words(&veb, 1);
    }
    //  veb is indirect, a pointer into the loom
    //
    else {
      u3a_noun* veb_u = u3a_to_ptr(veb);

      //  veb has already been mugged, return memoized value
      //
      //    a noun that has left (u3a_take()) holds the address of its
      //    copy there: the copy's mug is its own
      //
      if ( veb_u->mug_w ) {
        if ( c3_unlikely(veb_u->mug_w >> 31) ) {
          veb = (u3_noun)veb_u->mug_w;
          continue;
        }
        return (c3_h)veb_u->mug_w;
      }
      //  veb is an indirect atom, mug its bytes and memoize
      //
      else if ( c3y == u3a_is_atom(veb) ) {
        u3a_atom* vat_u = (u3a_atom*)veb_u;
        c3_h      mug_h;

        if ( c3_unlikely(u3a_atom_far(vat_u)) ) {
          u3a_far* far_u = u3a_far_of(vat_u);

          if ( !(mug_h = u3f_mug(far_u->spa_u, (c3_w)far_u->num_d)) ) {
            return u3m_bail(c3__fail);
          }
        }
        else {
          mug_h = u3r_mug_words(vat_u->buf_w, vat_u->len_w);
        }
        vat_u->mug_w = mug_h;
        return mug_h;
      }
      //  veb is a cell, push a stack frame to mark head-recursion
      //  and read the head
      //
      else {
        u3a_cell* cel_u = (u3a_cell*)veb_u;
        _cr_mugf* fam_u = u3a_push(pil_u);

        fam_u->mug_h = 0;
        fam_u->cel   = veb;

        veb = cel_u->hed;
        continue;
      }
    }
  }
}

/* u3r_mug_cold(): mug a noun, whatever its mug slot holds.
*/
c3_h
u3r_mug_cold(u3_noun veb)
{
  u3a_pile  pil_u;
  _cr_mugf* fam_u;
  c3_h      mug_h;

  //  sanity check
  //
  u3_assert( u3_none != veb );

  u3a_pile_prep(&pil_u, sizeof(*fam_u), __alignof__(*fam_u));

  //  commence mugging
  //
  mug_h = _cr_mug_next(&pil_u, veb);

  //  process cell results
  //
  if ( c3n == u3a_pile_done(&pil_u) ) {
    fam_u = u3a_peek(&pil_u);

    do {
      //  head-frame: stash mug and continue into the tail
      //
      if ( !fam_u->mug_h ) {
        u3a_cell* cel_u = u3a_to_ptr(fam_u->cel);

        fam_u->mug_h = mug_h;
        mug_h        = _cr_mug_next(&pil_u, cel_u->tel);
        fam_u        = u3a_peek(&pil_u);
      }
      //  tail-frame: calculate/memoize cell mug and pop the stack
      //
      else {
        u3a_cell* cel_u = u3a_to_ptr(fam_u->cel);

        mug_h        = u3r_mug_both(fam_u->mug_h, mug_h);
        cel_u->mug_w = mug_h;
        fam_u        = u3a_pop(&pil_u);
      }
    }
    while ( c3n == u3a_pile_done(&pil_u) );
  }

  return mug_h;
}

/* u3r_skip():
**
**  Extract a constant from a formula, ignoring
**  safe/static hints, doing no computation.
*/
u3_weak
u3r_skip(u3_noun fol)
{
  while ( c3y == u3du(fol) ) {
    switch ( u3h(fol) ) {
      default: return u3_none;
      case 1:  return u3t(fol);
      case 11: {
        u3_noun arg = u3t(fol),
                hod = u3h(arg);

        if ( (c3y == u3du(hod)) && (u3_none == u3r_skip(u3t(hod))) ) {
          return u3_none;
        }
        fol = u3t(arg);
      }
    }
  }
  return u3_none;
}

/* u3r_safe():
**
**  Returns yes if the formula won't crash
**  and has no hints, returning constant result
**  if possible. *out is undefined if the return
**  is c3n
*/
c3_o
u3r_safe(u3_noun fol, u3_weak* out)
{
  u3_noun h_fol, t_fol;
  c3_o saf_o;

  if ( c3n == u3r_cell(fol, &h_fol, &t_fol) ) {
    return c3n;
  }
  switch ( h_fol ) {
    default: return c3n;
    case 0:
      *out = u3_none;
      return __(1 == t_fol);
      
    case 1:
      *out = t_fol;
      return c3y;

    case 3: {
      u3_weak o;
      saf_o = u3r_safe(t_fol, &o);
      if ( _(saf_o) ) {
        *out = (u3_none == o) ? u3_none : u3du(o);
      }
      return saf_o;
    }

    case 5: {
      u3_noun p, q;
      u3_weak o1, o2;
      saf_o = c3a(u3r_cell(t_fol, &p, &q),
              c3a(u3r_safe(p, &o1), u3r_safe(q, &o2)));

      if ( _(saf_o) ) {
        *out = (u3_none == o1) ? u3_none
             : (u3_none == o2) ? u3_none
             : u3r_sing(o1, o2);
      }
      return saf_o;
    }

    case 6: {
      u3_noun p, q, r;
      u3_weak o;
      saf_o = c3a(u3r_trel(t_fol, &p, &q, &r), u3r_safe(p, &o));

      if ( _(saf_o) ) {
        switch ( o ) {
          case c3y:  return u3r_safe(q, out);
          case c3n:  return u3r_safe(r, out);
          default:   return c3n;
        }
      }
      else {
        return c3n;
      }
    }

    case 7:
    case 8: {
      u3_noun p, q;
      u3_weak o;
      return c3a(u3r_cell(t_fol, &p, &q),
             c3a(u3r_safe(p, &o), u3r_safe(q, out)));
    }
  }
}

/* u3r_word_buffer(): returns word buffer pointer of atom `*a`
** and the length of the buffer
*/
c3_w*
u3r_word_buffer(u3_atom* a, c3_w* len_w)
{
  if ( _(u3a_is_cat(*a)) ) {
    *len_w = 1;
    return a;
  }
  u3a_atom* pug_u = u3a_to_ptr(*a);

  if ( c3_unlikely(u3a_atom_far(pug_u)) ) {
    return (c3_w*)u3r_far_words(pug_u, len_w);
  }
  *len_w = pug_u->len_w;
  return pug_u->buf_w;
}

static inline c3_ys
_comp_words(c3_w a_w, c3_w b_w)
{
  return (c3_ys)(a_w > b_w) - (c3_ys)(a_w < b_w);
}

/* u3r_comp(): compares two atoms:
** returns 1 if a > b, -1 if a < b, 0 if they are equal
*/
c3_ys
u3r_comp(u3_atom a, u3_atom b)
{
  if (c3y == u3a_is_cat(a) || c3y == u3a_is_cat(b)) {
    return _comp_words(a, b);
  }
  
  if ( a == b ) return 0;

  u3r_peek a_u_v;
  const u3r_peek* a_u = u3r_look(&a_u_v, u3a_to_ptr(a));
  u3r_peek b_u_v;
  const u3r_peek* b_u = u3r_look(&b_u_v, u3a_to_ptr(b));

  if (a_u->len_w != b_u->len_w) {
    return _comp_words(a_u->len_w, b_u->len_w);
  }

  const c3_w* a_w = a_u->buf_w;
  const c3_w* b_w = b_u->buf_w;

  for (c3_w i_w = a_u->len_w; i_w--;) {
    if ( a_w[i_w] != b_w[i_w] ) {
      return _comp_words(a_w[i_w], b_w[i_w]);
    }
  }

  return 0;
}
