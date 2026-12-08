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
**    the hashes are keyed, once a process (u3s_init()): where a number
**    lands among the slots can't be chosen by whoever makes the noun.
**    a mug can be chosen, so only one indirect atom is kept under a
**    hash of its mug, and any other that has that hash is kept under
**    a keyed hash of its words.
**
**    a small noun's tables are in the caller's frame. past that:
**
**      - the numbers, which only grow at the end and are read by both
**        passes, are in the scratch yard (see crib.h): they grow in
**        place, where the road's heap would copy them at every
**        doubling. the jam is a scope of the yard, on any road: it
**        takes nothing from a yard that another user is growing in,
**        and puts the end back when it's done. more numbers than the
**        yard has room for is a %meme on an inner road; at home, where
**        a bail ends the process, they move off the loom (c3_malloc)
**        and double there. they are the jam's own, not a result, and
**        the scratch yard is the larger: the result yard is left to
**        what a caller keeps.
**      - the two hash tables of the first pass are rebuilt at every
**        doubling, so a table needs the old and the new at once, and
**        a place that takes the old one back: not a yard. on an inner
**        road that is the road's heap, in whole pages, which an unwind
**        gives back with the road. on the home road it is off the
**        loom (c3_calloc): nothing unwinds from there, and the heap
**        there is the image, where a table would be pages for a save
**        to write.
**
**    a bail leaves the tables to the road, and the yard's end to the
**    reset that an excursion's end or a signal brings. (a bail on the
**    home road ends the process.)
*/

#ifndef U3_JAM_NUMB_H
#define U3_JAM_NUMB_H

#include "c3/c3.h"
#include "allocate.h"
#include "retrieve.h"
#include "ur/ur.h"
#include "vortex.h"

static inline void
_cs_jam_bsw_atom(ur_bsw_t* rit_u, c3_w met_w, u3_atom a);

/* _cs_numb: a number. number [i] is at index [i - 1]; 0 is no number.
*/
typedef struct {
  c3_w lef_w;  //  head's number; for an atom, the atom
  c3_h rit_h;  //  tail's number; for an atom, 0
  c3_d fis_d;  //  the first bit position it has; c3_d_max until it has one
} _cs_numb;

/* _cs_numb_seen: the number of a cell that can be reached again.
*/
typedef struct {
  u3_noun som;
  c3_h  num_h;
} _cs_numb_seen;

/* _cs_numb_slot: a number, by its hash.
*/
typedef struct {
  c3_h num_h;
  c3_h has_h;
} _cs_numb_slot;

/* _cs_numbs: the numbers of a noun.
**
**   a small noun's tables are the ones in here: nothing is allocated.
**   [sma_h] is not cleared: [smb_d] says which of it is set.
*/
typedef struct {
  _cs_numb*       num_u;       //  numbers, in postorder
  _cs_numb_seen*  sen_u;       //  cells seen, by address
  _cs_numb_slot*  sot_u;       //  numbers, by hash
  c3_z            wok_z;       //  the scratch yard's end under the numbers
  c3_h            len_h;       //  numbers
  c3_h            cap_h;       //  room for numbers
  c3_w            sel_w;       //  cells seen
  c3_w            sec_w;       //  slots for them, a power of two
  c3_w            sol_w;       //  numbers that have a slot
  c3_w            soc_w;       //  slots for them, a power of two
  c3_d            bit_d;       //  bit position
  c3_t            def_t;       //  a deferral window is open
  c3_t            ext_t;       //  the hash tables are off the loom
  c3_t            yar_t;       //  the numbers are in the yard
  c3_t            mal_t;       //  the numbers are off the loom
  c3_d            smb_d[4];    //  the atoms under 256 that have a number
  c3_h            sma_h[256];  //  their numbers
  _cs_numb        loc_u[32];
  _cs_numb_seen   los_u[64];
  _cs_numb_slot   lot_u[32];
} _cs_numbs;

/* _cs_numb_key_d: the key of the hashes below: a word to xor and an
**   odd multiplier, drawn once a process by u3s_init(). without one,
**   a noun can be built whose numbers all meet in one run of slots.
*/
static c3_d _cs_numb_key_d[2] = { 0, 1 };

/* _cs_numb_mix(): hash a word or two, under the key.
*/
static inline c3_h
_cs_numb_mix(c3_d x_d)
{
  x_d ^= _cs_numb_key_d[0];
  x_d *= _cs_numb_key_d[1];
  x_d ^= x_d >> 33;
  x_d *= 0xff51afd7ed558ccdULL;
  x_d ^= x_d >> 33;
  return (c3_h)x_d;
}

/* _cs_numb_deep(): hash an indirect atom by its words, under the key.
**   the high bit is set: no hash of a mug has it (_cs_numb_hash()).
*/
static c3_h
_cs_numb_deep(u3_atom a)
{
  u3a_atom* a_u = u3a_to_ptr(a);
  c3_d      h_d = _cs_numb_key_d[0] ^ a_u->len_w;
  c3_w      i_w;

  for ( i_w = 0; i_w < a_u->len_w; i_w++ ) {
    h_d  = (h_d ^ a_u->buf_w[i_w]) * _cs_numb_key_d[1];
    h_d ^= h_d >> 29;
  }
  return _cs_numb_mix(h_d) | 0x80000000;
}

/* _cs_numb_slab(): a hash table of [len_w] slots of [wid_z] bytes,
**   zeroed: on the road's heap, or off the loom ([ext_t]).
*/
static inline void*
_cs_numb_slab(const _cs_numbs* nus_u, c3_w len_w, c3_z wid_z)
{
  return nus_u->ext_t
         ? c3_calloc((c3_z)len_w * wid_z)
         : u3a_calloc(len_w, wid_z);
}

/* _cs_numb_drop(): free a table, unless it is the one in the struct.
*/
static inline void
_cs_numb_drop(const _cs_numbs* nus_u, void* tab_v, void* loc_v)
{
  if ( tab_v == loc_v ) {
    return;
  }
  else if ( nus_u->ext_t ) {
    c3_free(tab_v);
  }
  else {
    u3a_free(tab_v);
  }
}

/* _cs_numb_done(): free the numbers.
*/
static void
_cs_numb_done(_cs_numbs* nus_u)
{
  if ( nus_u->yar_t ) {
    u3a_yard_back(&u3a_Yard_wok, nus_u->wok_z);
    nus_u->yar_t = 0;
  }
  else if ( nus_u->mal_t ) {
    c3_free(nus_u->num_u);
    nus_u->num_u = nus_u->loc_u;
    nus_u->mal_t = 0;
  }
}

/* _cs_numb_wide(): the slots after [len_w] of [wid_z] bytes, a table
**   of the first pass: from the one in the struct to a page of them
**   (anything less is a chunk of another size at every doubling, and
**   a page made for each), then twice as many. a slot is found by 32
**   bits of hash, so there are 2^31 at most.
*/
static c3_w
_cs_numb_wide(c3_w len_w, c3_z wid_z, c3_t loc_t)
{
  c3_z pag_z = ((c3_z)1 << u3a_page) * sizeof(c3_w);

  if ( loc_t && (len_w < (pag_z / wid_z)) ) {
    return (c3_w)(pag_z / wid_z);
  }
  if ( len_w > ((c3_w)1 << 30) ) {
    return (c3_w)u3m_bail(c3__meme);
  }
  return len_w * 2;
}

/* _cs_numb_spill(): the numbers off the loom, with room for [add_h]
**   more: at home, where the yard has no more room.
*/
static void
_cs_numb_spill(_cs_numbs* nus_u, c3_h add_h)
{
  c3_z siz_z = ((c3_z)nus_u->cap_h + add_h) * sizeof(_cs_numb);

  if ( nus_u->mal_t ) {
    nus_u->num_u = c3_realloc(nus_u->num_u, siz_z);
  }
  else {
    _cs_numb* new_u = c3_malloc(siz_z);

    memcpy(new_u, nus_u->num_u, (c3_z)nus_u->len_h * sizeof(*new_u));
    _cs_numb_done(nus_u);
    nus_u->num_u = new_u;
    nus_u->mal_t = 1;
  }

  nus_u->cap_h += add_h;
}

/* _cs_numb_yard(): room for up to [add_h] more numbers in the yard:
**   as many as it has room for. 0 if it has none.
*/
static c3_t
_cs_numb_yard(_cs_numbs* nus_u, c3_h add_h)
{
  u3a_yard*  yar_u = &u3a_Yard_wok;
  c3_z       lef_z = u3a_yard_room(yar_u, alignof(_cs_numb))
                   / sizeof(_cs_numb);
  _cs_numb*  new_u;

  //  the first take is of the numbers there are, too
  //
  if ( !nus_u->yar_t ) {
    lef_z = ( lef_z > nus_u->cap_h ) ? (lef_z - nus_u->cap_h) : 0;
  }
  if ( lef_z < add_h ) {
    add_h = (c3_h)lef_z;
  }

  if ( !add_h ) {
    return 0;
  }
  else if ( !nus_u->yar_t ) {
    nus_u->wok_z = u3a_yard_here(yar_u);
    new_u = u3a_yard_take(yar_u, ((c3_z)nus_u->cap_h + add_h) * sizeof(*new_u),
                                 alignof(_cs_numb));
    if ( !new_u ) {
      return 0;
    }
    memcpy(new_u, nus_u->num_u, (c3_z)nus_u->len_h * sizeof(*new_u));
    nus_u->num_u = new_u;
    nus_u->yar_t = 1;
  }
  else {
    new_u = u3a_yard_take(yar_u, (c3_z)add_h * sizeof(*new_u),
                                 alignof(_cs_numb));
    if ( !new_u ) {
      return 0;
    }

    //  nothing else grows in the yard while the jam does
    //
    u3_assert( new_u == (nus_u->num_u + nus_u->cap_h) );
  }

  nus_u->cap_h += add_h;
  return 1;
}

/* _cs_numb_more(): room for more numbers: twice as many, in the yard,
**   or as many as it has room for. past that, off the loom at home,
**   and a %meme on an inner road. a number is 32 bits.
*/
static void
_cs_numb_more(_cs_numbs* nus_u)
{
  c3_h dub_h = c3_min(nus_u->cap_h, c3_h_max - nus_u->cap_h);

  if ( !nus_u->mal_t && _cs_numb_yard(nus_u, dub_h) ) {
    return;
  }
  if ( nus_u->ext_t && dub_h ) {
    _cs_numb_spill(nus_u, dub_h);
    return;
  }

  _cs_numb_drop(nus_u, nus_u->sen_u, nus_u->los_u);
  _cs_numb_drop(nus_u, nus_u->sot_u, nus_u->lot_u);
  _cs_numb_done(nus_u);
  u3m_bail(c3__meme);
}

/* _cs_numb_seek(): the slot of cell [som], or the empty one it goes in.
*/
static inline _cs_numb_seen*
_cs_numb_seek(_cs_numbs* nus_u, u3_noun som)
{
  c3_w mas_w = nus_u->sec_w - 1;
  c3_w   i_w = _cs_numb_mix(som) & mas_w;

  while (  nus_u->sen_u[i_w].num_h
        && (nus_u->sen_u[i_w].som != som) )
  {
    i_w = (i_w + 1) & mas_w;
  }

  return &nus_u->sen_u[i_w];
}

/* _cs_numb_note(): cell [som], not seen before, has number [num_h].
*/
static void
_cs_numb_note(_cs_numbs* nus_u, u3_noun som, c3_h num_h)
{
  if ( nus_u->sel_w == (nus_u->sec_w - (nus_u->sec_w / 4)) ) {
    _cs_numb_seen*  old_u = nus_u->sen_u;
    c3_w            old_w = nus_u->sec_w;
    c3_w              i_w;

    nus_u->sec_w = _cs_numb_wide(old_w, sizeof(*old_u),
                                 old_u == nus_u->los_u);
    nus_u->sen_u = _cs_numb_slab(nus_u, nus_u->sec_w, sizeof(*old_u));

    for ( i_w = 0; i_w < old_w; i_w++ ) {
      if ( old_u[i_w].num_h ) {
        *_cs_numb_seek(nus_u, old_u[i_w].som) = old_u[i_w];
      }
    }

    _cs_numb_drop(nus_u, old_u, nus_u->los_u);
  }

  *_cs_numb_seek(nus_u, som) = (_cs_numb_seen){ som, num_h };
  nus_u->sel_w++;
}

/* _cs_numb_hash(): hash a pair of numbers, or an atom ([rit_h] 0).
*/
static inline c3_h
_cs_numb_hash(c3_w lef_w, c3_h rit_h)
{
  if ( rit_h ) {
    return _cs_numb_mix(((c3_d)lef_w << 32) ^ rit_h);
  }

  return ( c3y == u3a_is_cat(lef_w) )
         ? _cs_numb_mix(lef_w)
         : (_cs_numb_mix(u3r_mug(lef_w)) & 0x7fffffff);
}

/* _cs_numb_same(): is [num_u] the pair, or the atom ([rit_h] 0)?
**   atoms that reach here have been through _cs_numb_hash().
*/
static inline c3_t
_cs_numb_same(const _cs_numb* num_u, c3_w lef_w, c3_h rit_h)
{
  if ( num_u->rit_h != rit_h ) {
    return 0;
  }
  else if ( num_u->lef_w == lef_w ) {
    return 1;
  }
  else if (  rit_h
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

/* _cs_numb_grow(): more slots.
*/
static void
_cs_numb_grow(_cs_numbs* nus_u)
{
  c3_w            new_w = _cs_numb_wide(nus_u->soc_w, sizeof(*nus_u->sot_u),
                                        nus_u->sot_u == nus_u->lot_u);
  _cs_numb_slot*  new_u = _cs_numb_slab(nus_u, new_w, sizeof(*new_u));
  c3_w        i_w, j_w;

  for ( i_w = 0; i_w < nus_u->soc_w; i_w++ ) {
    _cs_numb_slot  sot_u = nus_u->sot_u[i_w];

    if ( sot_u.num_h ) {
      j_w = sot_u.has_h & (new_w - 1);

      while ( new_u[j_w].num_h ) {
        j_w = (j_w + 1) & (new_w - 1);
      }
      new_u[j_w] = sot_u;
    }
  }

  _cs_numb_drop(nus_u, nus_u->sot_u, nus_u->lot_u);
  nus_u->sot_u = new_u;
  nus_u->soc_w = new_w;
}

/* _cs_numb_make(): the number of the pair of numbers [lef_w] and [rit_h];
**   or of the atom [lef_w], with [rit_h] 0. a new one if there is none.
**
**   three ways to find a number:
**
**     - an atom under 256, by its value.
**     - a pair made just after the later of its children, by position:
**       it is the number after that child. in postorder that is common
**       (the cell whose tail was just finished), and it needs no slot.
**     - anything else, by its hash.
*/
static c3_h
_cs_numb_make(_cs_numbs* nus_u, c3_w lef_w, c3_h rit_h)
{
  c3_t sma_t = !rit_h && (256 > lef_w);
  c3_h kid_h = rit_h ? c3_max((c3_h)lef_w, rit_h) : 0;
  c3_t sot_t = !sma_t && (!rit_h || (kid_h < nus_u->len_h));
  c3_h has_h = 0;
  c3_w   i_w = 0;
  c3_h num_h;

  if ( sma_t ) {
    if ( (nus_u->smb_d[lef_w >> 6] >> (lef_w & 63)) & 1 ) {
      return nus_u->sma_h[lef_w];
    }
  }
  else if ( sot_t ) {
    if ( rit_h ) {
      const _cs_numb* num_u = &nus_u->num_u[kid_h];

      if ( (num_u->lef_w == lef_w) && (num_u->rit_h == rit_h) ) {
        return kid_h + 1;
      }
    }

    {
      c3_w mas_w = nus_u->soc_w - 1;

      has_h = _cs_numb_hash(lef_w, rit_h);
      i_w   = has_h & mas_w;

      c3_t ind_t = !rit_h && (c3n == u3a_is_cat(lef_w));

      while ( nus_u->sot_u[i_w].num_h ) {
        _cs_numb_slot  sot_u = nus_u->sot_u[i_w];

        if ( sot_u.has_h == has_h ) {
          const _cs_numb* num_u = &nus_u->num_u[sot_u.num_h - 1];

          if ( _cs_numb_same(num_u, lef_w, rit_h) ) {
            return sot_u.num_h;
          }
          //  one indirect atom at most is kept under a hash of its mug:
          //  another with that hash is kept under a hash of its words
          //
          if (  ind_t && !(has_h >> 31)
             && !num_u->rit_h && (c3n == u3a_is_cat(num_u->lef_w)) )
          {
            has_h = _cs_numb_deep(lef_w);
            i_w   = has_h & mas_w;
            continue;
          }
        }
        i_w = (i_w + 1) & mas_w;
      }
    }
  }

  if ( nus_u->len_h == nus_u->cap_h ) {
    _cs_numb_more(nus_u);
  }

  num_h = ++nus_u->len_h;
  nus_u->num_u[num_h - 1] = (_cs_numb){ lef_w, rit_h, c3_d_max };

  if ( sma_t ) {
    nus_u->sma_h[lef_w]       = num_h;
    nus_u->smb_d[lef_w >> 6] |= (c3_d)1 << (lef_w & 63);
  }
  else if ( sot_t ) {
    nus_u->sot_u[i_w] = (_cs_numb_slot){ num_h, has_h };

    if ( ++nus_u->sol_w == (nus_u->soc_w - (nus_u->soc_w / 4)) ) {
      _cs_numb_grow(nus_u);
    }
  }

  return num_h;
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

/* _cs_numb_fore: a cell under way in the first pass. there is one for
**   every cell from the root to where the walk is, so a list has one
**   for each of its elements at its end: it is kept to two words and
**   a position (16 bytes at 32 bits, 24 at 64).
*/
typedef struct {
  u3_noun som;    //  the cell
  c3_h  hed_h;    //  its head's number; 0 while the head is under way
  c3_d  sat_d;    //  the bit position it starts at, under 2^63; and
                  //  in the high bit, that it can be reached again:
                  //  its number is to be noted
} _cs_numb_fore;

#define _cs_numb_fore_sen  ((c3_d)1 << 63)

/* _cs_numb_count(): the first pass. produces the number of [som]; sets
**   every number's first position, and [bit_d] to the length in bits.
*/
static c3_h
_cs_numb_count(_cs_numbs* nus_u, u3_noun som)
{
  u3a_pile        pil_u;
  _cs_numb_fore*  fam_u;
  _cs_numb*       num_u;
  c3_h            num_h;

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

      num_h = sen_t ? _cs_numb_seek(nus_u, som)->num_h : 0;

      if ( !num_h ) {
        fam_u  = u3a_push(&pil_u);
        *fam_u = (_cs_numb_fore){ som, 0,
                                   nus_u->bit_d
                                   | (sen_t ? _cs_numb_fore_sen : 0) };

        if ( nus_u->bit_d > ((_cs_numb_fore_sen - 1) - 2) ) {
          return (c3_h)u3m_bail(c3__fail);
        }
        nus_u->bit_d += 2;
        som = u3h(som);
        continue;
      }
    }
    else {
      num_h = _cs_numb_make(nus_u, som, 0);
    }

    //  [som] is an atom, or a cell met before: a token
    //
    {
      c3_w met_w;

      num_u = &nus_u->num_u[num_h - 1];
      met_w = num_u->rit_h ? 0 : u3r_met(0, som);

      if (  (c3_d_max != num_u->fis_d)
         && (num_u->rit_h || (met_w > c3_bits_chub(num_u->fis_d))) )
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
        return num_h;
      }

      fam_u = u3a_peek(&pil_u);

      if ( !fam_u->hed_h ) {
        fam_u->hed_h = num_h;
        som = u3t(fam_u->som);
        break;
      }

      num_h = _cs_numb_make(nus_u, fam_u->hed_h, num_h);

      if ( fam_u->sat_d & _cs_numb_fore_sen ) {
        _cs_numb_note(nus_u, fam_u->som, num_h);
      }

      num_u = &nus_u->num_u[num_h - 1];

      if ( c3_d_max == num_u->fis_d ) {
        num_u->fis_d = fam_u->sat_d & ~_cs_numb_fore_sen;
      }
      //  an equal cell was finished before this one was begun, and
      //  everything under it had its first position then: this one
      //  gave none, and is a reference back. what was counted for it
      //  is taken back
      //
      else {
        nus_u->bit_d = _cs_numb_step(fam_u->sat_d & ~_cs_numb_fore_sen, 2,
                                     c3_bits_chub(num_u->fis_d));
      }

      u3a_drop(&pil_u);
    }
  }
}

/* _cs_numb_open(): number [som]: the first pass. produces its number.
**   finish with _cs_numb_emit(), or _cs_numb_done().
*/
static c3_h
_cs_numb_open(_cs_numbs* nus_u, u3_noun som)
{
  c3_h num_h;

  memset(nus_u, 0, offsetof(_cs_numbs, sma_h));
  memset(nus_u->los_u, 0, sizeof(nus_u->los_u));
  memset(nus_u->lot_u, 0, sizeof(nus_u->lot_u));

  nus_u->def_t = u3a_defer_active();
  nus_u->ext_t = ( &(u3H->rod_u) == u3R );
  nus_u->num_u = nus_u->loc_u;
  nus_u->sen_u = nus_u->los_u;
  nus_u->sot_u = nus_u->lot_u;
  nus_u->cap_h = sizeof(nus_u->loc_u) / sizeof(*nus_u->loc_u);
  nus_u->sec_w = sizeof(nus_u->los_u) / sizeof(*nus_u->los_u);
  nus_u->soc_w = sizeof(nus_u->lot_u) / sizeof(*nus_u->lot_u);

  num_h = _cs_numb_count(nus_u, som);

  //  the second pass reads the numbers alone
  //
  _cs_numb_drop(nus_u, nus_u->sen_u, nus_u->los_u);
  _cs_numb_drop(nus_u, nus_u->sot_u, nus_u->lot_u);
  nus_u->sen_u = nus_u->los_u;
  nus_u->sot_u = nus_u->lot_u;

  return num_h;
}

/* _cs_numb_emit(): the second pass: write the numbers from [num_h]
**   down through [rit_u], which is at bit 0, and free them.
**
**   a number is written in full where the writer is at its first
**   position, which the first pass found by taking the same steps.
*/
static void
_cs_numb_emit(_cs_numbs* nus_u, c3_h num_h, ur_bsw_t* rit_u)
{
  u3a_pile pil_u;

  //  a frame is a number, in a word
  //
  u3a_pile_prep(&pil_u, sizeof(c3_w), alignof(c3_w));

  while ( 1 ) {
    _cs_numb*  num_u = &nus_u->num_u[num_h - 1];
    c3_d       fis_d = num_u->fis_d;

    if ( num_u->rit_h ) {
      if ( rit_u->bits == fis_d ) {
        ur_bsw_cell(rit_u);
        *(c3_w*)u3a_push(&pil_u) = num_u->rit_h;
        num_h = (c3_h)num_u->lef_w;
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
    num_h = (c3_h)*(c3_w*)u3a_peek(&pil_u);
    u3a_drop(&pil_u);
  }

  //  the passes took the same steps
  //
  u3_assert( nus_u->bit_d == rit_u->bits );

  _cs_numb_done(nus_u);
}

#endif /* ifndef U3_JAM_NUMB_H */
