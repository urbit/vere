/*  jam by value numbering.
**
**    NB: static functions, for serial.c only.
**
**    two passes. the first numbers the noun in postorder: every
**    distinct atom has a number, and so has every distinct pair of child
**    numbers, so two nouns are equal exactly when their numbers are
**    the same. as it goes it follows the bit position each token will
**    be written at, and gives each number the first position it has.
**    the second writes the numbers, preorder: in full where a number
**    comes first, and anywhere else as a reference back to that
**    position (or, for an atom no longer than the reference, in full
**    again).
**
**    no two nouns are ever compared by walking them, and the bytes
**    depend on nothing but the noun's value. cells are only read.
**    indirect atoms are mugged.
**
**    the tables are on the road's heap; a bail leaves them to the road.
*/

#ifndef U3_JAM_NUMB_H
#define U3_JAM_NUMB_H

#include "c3/c3.h"
#include "allocate.h"
#include "retrieve.h"
#include "ur/ur.h"

static inline void
_cs_jam_bsw_atom(ur_bsw_t* rit_u, c3_w met_w, u3_atom a);

/* _cs_numb: a number. number [i] is at index [i - 1]; 0 is no number.
*/
typedef struct {
  c3_w lef_w;  //  head's number; for an atom, the atom
  c3_w rit_w;  //  tail's number; for an atom, 0
  c3_d fis_d;  //  the first bit position it has; c3_d_max until it has one
} _cs_numb;

/* _cs_numb_seen: the number of a cell that can be reached again.
*/
typedef struct {
  u3_noun som;
  c3_w  num_w;
} _cs_numb_seen;

/* _cs_numb_slot: a number, by its hash.
*/
typedef struct {
  c3_w num_w;
  c3_h has_h;
} _cs_numb_slot;

/* _cs_numbs: the numbers of a noun.
**
**   a small noun's tables are the ones in here: nothing is allocated.
*/
typedef struct {
  _cs_numb*       num_u;       //  numbers, in postorder
  _cs_numb_seen*  sen_u;       //  cells seen, by address
  _cs_numb_slot*  sot_u;       //  numbers, by hash
  c3_w            len_w;       //  numbers
  c3_w            cap_w;       //  room for numbers
  c3_w            sel_w;       //  cells seen
  c3_w            sec_w;       //  slots for them, a power of two
  c3_w            sol_w;       //  numbers that have a slot
  c3_w            soc_w;       //  slots for them, a power of two
  c3_d            bit_d;       //  bit position
  c3_t            def_t;       //  a deferral window is open
  c3_w            sma_w[256];  //  numbers of the atoms under 256
  _cs_numb        loc_u[32];
  _cs_numb_seen   los_u[64];
  _cs_numb_slot   lot_u[32];
} _cs_numbs;

/* _cs_numb_mix(): hash a word or two.
*/
static inline c3_h
_cs_numb_mix(c3_d x_d)
{
  x_d ^= x_d >> 33;
  x_d *= 0xff51afd7ed558ccdULL;
  x_d ^= x_d >> 33;
  return (c3_h)x_d;
}

/* _cs_numb_twice(): twice [len_w] entries of [wid_z] bytes, or bail.
*/
static c3_w
_cs_numb_twice(c3_w len_w, c3_z wid_z)
{
  if (  (len_w > (c3_w_max / 2))
     || (len_w > ((SIZE_MAX - 64) / wid_z / 2)) )
  {
    return (c3_w)u3m_bail(c3__meme);
  }
  return len_w * 2;
}

/* _cs_numb_drop(): free a table, unless it is the one in the struct.
*/
static inline void
_cs_numb_drop(void* tab_v, void* loc_v)
{
  if ( tab_v != loc_v ) {
    u3a_free(tab_v);
  }
}

/* _cs_numb_seek(): the slot of cell [som], or the empty one it goes in.
*/
static inline _cs_numb_seen*
_cs_numb_seek(_cs_numbs* nus_u, u3_noun som)
{
  c3_w mas_w = nus_u->sec_w - 1;
  c3_w   i_w = _cs_numb_mix(som) & mas_w;

  while (  nus_u->sen_u[i_w].num_w
        && (nus_u->sen_u[i_w].som != som) )
  {
    i_w = (i_w + 1) & mas_w;
  }

  return &nus_u->sen_u[i_w];
}

/* _cs_numb_note(): cell [som], not seen before, has number [num_w].
*/
static void
_cs_numb_note(_cs_numbs* nus_u, u3_noun som, c3_w num_w)
{
  if ( nus_u->sel_w == (nus_u->sec_w - (nus_u->sec_w / 4)) ) {
    _cs_numb_seen*  old_u = nus_u->sen_u;
    c3_w            old_w = nus_u->sec_w;
    c3_w              i_w;

    nus_u->sec_w = _cs_numb_twice(old_w, sizeof(*old_u));
    nus_u->sen_u = u3a_calloc(nus_u->sec_w, sizeof(*old_u));

    for ( i_w = 0; i_w < old_w; i_w++ ) {
      if ( old_u[i_w].num_w ) {
        *_cs_numb_seek(nus_u, old_u[i_w].som) = old_u[i_w];
      }
    }

    _cs_numb_drop(old_u, nus_u->los_u);
  }

  *_cs_numb_seek(nus_u, som) = (_cs_numb_seen){ som, num_w };
  nus_u->sel_w++;
}

/* _cs_numb_hash(): hash a pair of numbers, or an atom ([rit_w] 0).
*/
static inline c3_h
_cs_numb_hash(c3_w lef_w, c3_w rit_w)
{
  if ( rit_w ) {
    return _cs_numb_mix(((c3_d)lef_w << 32) ^ rit_w);
  }

  return ( c3y == u3a_is_cat(lef_w) )
         ? _cs_numb_mix(lef_w)
         : u3r_mug(lef_w);
}

/* _cs_numb_same(): is [num_u] the pair, or the atom ([rit_w] 0)?
**   atoms that reach here have been through _cs_numb_hash().
*/
static inline c3_t
_cs_numb_same(const _cs_numb* num_u, c3_w lef_w, c3_w rit_w)
{
  if ( num_u->rit_w != rit_w ) {
    return 0;
  }
  else if ( num_u->lef_w == lef_w ) {
    return 1;
  }
  else if (  rit_w
          || (c3y == u3a_is_cat(lef_w))
          || (c3y == u3a_is_cat(num_u->lef_w)) )
  {
    return 0;
  }
  else {
    u3a_atom* a_u = u3a_to_ptr(lef_w);
    u3a_atom* b_u = u3a_to_ptr(num_u->lef_w);

    return (a_u->len_w == b_u->len_w)
        && (a_u->mug_w == b_u->mug_w)
        && !memcmp(a_u->buf_w, b_u->buf_w, a_u->len_w * sizeof(c3_w));
  }
}

/* _cs_numb_grow(): double the slots.
*/
static void
_cs_numb_grow(_cs_numbs* nus_u)
{
  c3_w            new_w = _cs_numb_twice(nus_u->soc_w, sizeof(*nus_u->sot_u));
  _cs_numb_slot*  new_u = u3a_calloc(new_w, sizeof(*new_u));
  c3_w        i_w, j_w;

  for ( i_w = 0; i_w < nus_u->soc_w; i_w++ ) {
    _cs_numb_slot  sot_u = nus_u->sot_u[i_w];

    if ( sot_u.num_w ) {
      j_w = sot_u.has_h & (new_w - 1);

      while ( new_u[j_w].num_w ) {
        j_w = (j_w + 1) & (new_w - 1);
      }
      new_u[j_w] = sot_u;
    }
  }

  _cs_numb_drop(nus_u->sot_u, nus_u->lot_u);
  nus_u->sot_u = new_u;
  nus_u->soc_w = new_w;
}

/* _cs_numb_make(): the number of the pair of numbers [lef_w] and [rit_w];
**   or of the atom [lef_w], with [rit_w] 0. a new one if there is none.
**
**   three ways to find a number:
**
**     - an atom under 256, by its value.
**     - a pair made just after the later of its children, by position:
**       it is the number after that child. in postorder that is common
**       (the cell whose tail was just finished), and it needs no slot.
**     - anything else, by its hash.
*/
static c3_w
_cs_numb_make(_cs_numbs* nus_u, c3_w lef_w, c3_w rit_w)
{
  c3_t sma_t = !rit_w && (256 > lef_w);
  c3_w kid_w = rit_w ? c3_max(lef_w, rit_w) : 0;
  c3_t sot_t = !sma_t && (!rit_w || (kid_w < nus_u->len_w));
  c3_h has_h = 0;
  c3_w   i_w = 0;
  c3_w num_w;

  if ( sma_t ) {
    if ( nus_u->sma_w[lef_w] ) {
      return nus_u->sma_w[lef_w];
    }
  }
  else if ( sot_t ) {
    if ( rit_w ) {
      const _cs_numb* num_u = &nus_u->num_u[kid_w];

      if ( (num_u->lef_w == lef_w) && (num_u->rit_w == rit_w) ) {
        return kid_w + 1;
      }
    }

    {
      c3_w mas_w = nus_u->soc_w - 1;

      has_h = _cs_numb_hash(lef_w, rit_w);
      i_w   = has_h & mas_w;

      while ( nus_u->sot_u[i_w].num_w ) {
        _cs_numb_slot  sot_u = nus_u->sot_u[i_w];

        if (  (sot_u.has_h == has_h)
           && _cs_numb_same(&nus_u->num_u[sot_u.num_w - 1], lef_w, rit_w) )
        {
          return sot_u.num_w;
        }
        i_w = (i_w + 1) & mas_w;
      }
    }
  }

  if ( nus_u->len_w == nus_u->cap_w ) {
    c3_w       new_w = _cs_numb_twice(nus_u->cap_w, sizeof(*nus_u->num_u));
    _cs_numb*  new_u = u3a_malloc((c3_z)new_w * sizeof(*new_u));

    memcpy(new_u, nus_u->num_u, (c3_z)nus_u->len_w * sizeof(*new_u));
    _cs_numb_drop(nus_u->num_u, nus_u->loc_u);
    nus_u->num_u = new_u;
    nus_u->cap_w = new_w;
  }

  num_w = ++nus_u->len_w;
  nus_u->num_u[num_w - 1] = (_cs_numb){ lef_w, rit_w, c3_d_max };

  if ( sma_t ) {
    nus_u->sma_w[lef_w] = num_w;
  }
  else if ( sot_t ) {
    nus_u->sot_u[i_w] = (_cs_numb_slot){ num_w, has_h };

    if ( ++nus_u->sol_w == (nus_u->soc_w - (nus_u->soc_w / 4)) ) {
      _cs_numb_grow(nus_u);
    }
  }

  return num_w;
}

/* _cs_numb_step(): the bit position after a token at [sat_d]: [tag_d]
**   bits of tag and a run-length prefixed [wid_d] bits. bails if the
**   position doesn't fit.
*/
static inline c3_d
_cs_numb_step(c3_d sat_d, c3_d tag_d, c3_d wid_d)
{
  c3_d pre_d = tag_d + (wid_d ? (2 * c3_bits_chub(wid_d)) : 1);

  if (  (sat_d > (c3_d_max - pre_d))
     || (wid_d > (c3_d_max - pre_d - sat_d)) )
  {
    return u3m_bail(c3__fail);
  }
  return sat_d + pre_d + wid_d;
}

/* _cs_numb_fore: a cell under way in the first pass.
*/
typedef struct {
  u3_noun som;    //  the cell
  c3_w  hed_w;    //  its head's number; 0 while the head is under way
  c3_d  sat_d;    //  the bit position it starts at
  c3_t  sen_t;    //  it can be reached again: note its number
} _cs_numb_fore;

/* _cs_numb_count(): the first pass. produces the number of [som]; sets
**   every number's first position, and [bit_d] to the length in bits.
*/
static c3_w
_cs_numb_count(_cs_numbs* nus_u, u3_noun som)
{
  u3a_pile        pil_u;
  _cs_numb_fore*  fam_u;
  _cs_numb*       num_u;
  c3_w            num_w;

  u3a_pile_prep(&pil_u, sizeof(*fam_u), alignof(*fam_u));

  while ( 1 ) {
    if ( c3y == u3a_is_cell(som) ) {
      //  a cell on this road with a count of one has one way in, and
      //  is met once: its number needn't be kept. counts on other roads
      //  don't show who borrows, and while gains are deferred none of
      //  them is exact
      //
      c3_t sen_t = nus_u->def_t
                || (c3y == u3a_is_senior(u3R, som))
                || (c3y == u3a_is_junior(u3R, som))
                || (1 != u3a_use(som));

      num_w = sen_t ? _cs_numb_seek(nus_u, som)->num_w : 0;

      if ( !num_w ) {
        fam_u  = u3a_push(&pil_u);
        *fam_u = (_cs_numb_fore){ som, 0, nus_u->bit_d, sen_t };

        if ( nus_u->bit_d > (c3_d_max - 2) ) {
          return (c3_w)u3m_bail(c3__fail);
        }
        nus_u->bit_d += 2;
        som = u3h(som);
        continue;
      }
    }
    else {
      num_w = _cs_numb_make(nus_u, som, 0);
    }

    //  [som] is an atom, or a cell met before: a token
    //
    {
      c3_w met_w;

      num_u = &nus_u->num_u[num_w - 1];
      met_w = num_u->rit_w ? 0 : u3r_met(0, som);

      if (  (c3_d_max != num_u->fis_d)
         && (num_u->rit_w || (met_w > c3_bits_chub(num_u->fis_d))) )
      {
        nus_u->bit_d = _cs_numb_step(nus_u->bit_d, 2,
                                     c3_bits_chub(num_u->fis_d));
      }
      else {
        if ( c3_d_max == num_u->fis_d ) {
          num_u->fis_d = nus_u->bit_d;
        }
        nus_u->bit_d = _cs_numb_step(nus_u->bit_d, 1, met_w);
      }
    }

    //  finish the cells whose tail this was
    //
    while ( 1 ) {
      if ( c3y == u3a_pile_done(&pil_u) ) {
        return num_w;
      }

      fam_u = u3a_peek(&pil_u);

      if ( !fam_u->hed_w ) {
        fam_u->hed_w = num_w;
        som = u3t(fam_u->som);
        break;
      }

      num_w = _cs_numb_make(nus_u, fam_u->hed_w, num_w);

      if ( fam_u->sen_t ) {
        _cs_numb_note(nus_u, fam_u->som, num_w);
      }

      num_u = &nus_u->num_u[num_w - 1];

      if ( c3_d_max == num_u->fis_d ) {
        num_u->fis_d = fam_u->sat_d;
      }
      //  an equal cell was finished before this one was begun, and
      //  everything under it had its first position then: this one
      //  gave none, and is a reference back. what was counted for it
      //  is taken back
      //
      else {
        nus_u->bit_d = _cs_numb_step(fam_u->sat_d, 2,
                                     c3_bits_chub(num_u->fis_d));
      }

      u3a_drop(&pil_u);
    }
  }
}

/* _cs_numb_open(): number [som]: the first pass. produces its number.
**   finish with _cs_numb_emit(), or _cs_numb_done().
*/
static c3_w
_cs_numb_open(_cs_numbs* nus_u, u3_noun som)
{
  c3_w num_w;

  memset(nus_u, 0, offsetof(_cs_numbs, loc_u));
  memset(nus_u->los_u, 0, sizeof(nus_u->los_u));
  memset(nus_u->lot_u, 0, sizeof(nus_u->lot_u));

  nus_u->def_t = u3a_defer_active();
  nus_u->num_u = nus_u->loc_u;
  nus_u->sen_u = nus_u->los_u;
  nus_u->sot_u = nus_u->lot_u;
  nus_u->cap_w = sizeof(nus_u->loc_u) / sizeof(*nus_u->loc_u);
  nus_u->sec_w = sizeof(nus_u->los_u) / sizeof(*nus_u->los_u);
  nus_u->soc_w = sizeof(nus_u->lot_u) / sizeof(*nus_u->lot_u);

  num_w = _cs_numb_count(nus_u, som);

  //  the second pass reads the numbers alone
  //
  _cs_numb_drop(nus_u->sen_u, nus_u->los_u);
  _cs_numb_drop(nus_u->sot_u, nus_u->lot_u);

  return num_w;
}

/* _cs_numb_done(): free the numbers.
*/
static void
_cs_numb_done(_cs_numbs* nus_u)
{
  _cs_numb_drop(nus_u->num_u, nus_u->loc_u);
}

/* _cs_numb_emit(): the second pass: write the numbers from [num_w]
**   down through [rit_u], which is at bit 0, and free them.
**
**   a number is written in full where the writer is at its first
**   position, which the first pass found by taking the same steps.
*/
static void
_cs_numb_emit(_cs_numbs* nus_u, c3_w num_w, ur_bsw_t* rit_u)
{
  u3a_pile pil_u;

  u3a_pile_prep(&pil_u, sizeof(c3_w), alignof(c3_w));

  while ( 1 ) {
    _cs_numb*  num_u = &nus_u->num_u[num_w - 1];
    c3_d       fis_d = num_u->fis_d;

    if ( num_u->rit_w ) {
      if ( rit_u->bits == fis_d ) {
        ur_bsw_cell(rit_u);
        *(c3_w*)u3a_push(&pil_u) = num_u->rit_w;
        num_w = num_u->lef_w;
        continue;
      }

      ur_bsw_back64(rit_u, (c3_y)c3_bits_chub(fis_d), fis_d);
    }
    else {
      c3_w met_w = u3r_met(0, num_u->lef_w);
      c3_y bak_y = (c3_y)c3_bits_chub(fis_d);

      if ( (rit_u->bits != fis_d) && (met_w > bak_y) ) {
        ur_bsw_back64(rit_u, bak_y, fis_d);
      }
      else {
        _cs_jam_bsw_atom(rit_u, met_w, num_u->lef_w);
      }
    }

    if ( c3y == u3a_pile_done(&pil_u) ) {
      break;
    }
    num_w = *(c3_w*)u3a_peek(&pil_u);
    u3a_drop(&pil_u);
  }

  //  the passes took the same steps
  //
  u3_assert( nus_u->bit_d == rit_u->bits );

  _cs_numb_done(nus_u);
}

#endif /* ifndef U3_JAM_NUMB_H */
