/// @file

#include "serial.h"

#include <errno.h>
#include <fcntl.h>

#include "allocate.h"
#include "crib.h"
#include "cue_rank.h"
#include "events.h"
#include "hashtable.h"
#include "jets/k.h"
#include "jets/q.h"
#include "log.h"
#include "retrieve.h"
#include "serial.h"
#include "ur/ur.h"
#include "vortex.h"
#include "xtract.h"

const c3_y u3s_dit_y[64] = {
  '0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
  'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm',
  'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z',
  'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M',
  'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
  '-', '~'
};

/* _cs_coin_chub(): shortcircuit u3i_chubs().
*/
static inline u3_atom
_cs_coin_chub(c3_d a_d)
{
  return ( ((c3_d)u3a_direct_max) >= a_d ) ? a_d : u3i_chubs(1, &a_d);
}

/* _cs_jam_bsw_atom(): encode in/direct atom in bitstream.
*/
static inline void
_cs_jam_bsw_atom(ur_bsw_t* rit_u, c3_w met_w, u3_atom a)
{
  if ( c3y == u3a_is_cat(a) ) {
    //  XX need a ur_bsw_atom32()
    //
    ur_bsw_atom64(rit_u, (c3_y)met_w, (c3_d)a);
  }
  else {
    u3a_atom* vat_u = u3a_to_ptr(a);
    //  XX assumes little-endian
    //  XX need a ur_bsw_atom_words()
    //
    c3_y*     byt_y = (c3_y*)vat_u->buf_w;
    ur_bsw_atom_bytes(rit_u, (c3_d)met_w, byt_y);
  }
}

/*  backreferences by pointer, for u3s_ram_xeno().
**
**    a table maps each noun met to its position in the output:
**    open-addressed with linear probing, at most half full, keyed by
**    address, so nouns equal in value but apart in memory are each
**    written out, and the bytes depend on the noun's layout. a small
**    noun's table is in the frame; past that, it doubles off the loom
**    (c3_calloc), made for the call. it takes no references: what it
**    holds, and the walk's stack of tails, are held only by the noun
**    being jammed. the tails are in the scratch yard (crib.h). nothing
**    on the loom is read but the noun, or written.
**
**    it writes into a sink (u3s_ram_xeno_sink()). a position is counted
**    in bits from where the jam starts in it, not from the sink's start:
**    what the sink held before is not part of the jam.
**
**    a bail or a signal that unwinds it leaks the table, if it grew past
**    the frame's (and the output, if the jam made its own sink); the
**    trap that catches it gives the tails back.
**
**    the jam by value, u3s_jam_xeno(), numbers the noun (jam_numb.h).
*/
typedef struct {
  u3_noun key;      //  noun
  c3_h    has_h;    //  its address's hash
  c3_d    bit_d;    //  its position plus one; 0 if the slot is empty
} _cs_ram_slot;

#define _CS_RAM_SLOTS  64

typedef struct {
  _cs_ram_slot* tab_u;                 //  table
  c3_w          cap_w;                 //  slots, a power of two
  c3_w          len_w;                 //  slots filled
  ur_bsw_t      rit_u;                 //  output
  _cs_ram_slot  loc_u[_CS_RAM_SLOTS];  //  a small noun's table
} _cs_ram_back;

/* _cs_ram_back_init(): an empty table, the one in [ram_u].
*/
static inline void
_cs_ram_back_init(_cs_ram_back* ram_u)
{
  memset(ram_u->loc_u, 0, sizeof(ram_u->loc_u));
  ram_u->tab_u = ram_u->loc_u;
  ram_u->cap_w = _CS_RAM_SLOTS;
  ram_u->len_w = 0;
}

/* _cs_ram_back_free(): free the table, unless it is the one in [ram_u].
*/
static inline void
_cs_ram_back_free(_cs_ram_back* ram_u)
{
  if ( ram_u->tab_u != ram_u->loc_u ) {
    c3_free(ram_u->tab_u);
  }
}

/* _cs_ram_hash(): hash a noun's address.
*/
static inline c3_h
_cs_ram_hash(u3_noun a)
{
  c3_d x_d = (c3_d)a;

  x_d ^= x_d >> 33;
  x_d *= 0xff51afd7ed558ccdULL;
  x_d ^= x_d >> 33;
  return (c3_h)x_d;
}

/* _cs_ram_find(): [a]'s slot, or the empty slot where it would go.
*/
static inline _cs_ram_slot*
_cs_ram_find(_cs_ram_back* ram_u, u3_noun a, c3_h has_h)
{
  c3_w msk_w = ram_u->cap_w - 1;
  c3_w idx_w = has_h & msk_w;

  while ( 1 ) {
    _cs_ram_slot* sot_u = &ram_u->tab_u[idx_w];

    if ( !sot_u->bit_d || (a == sot_u->key) ) {
      return sot_u;
    }
    idx_w = (idx_w + 1) & msk_w;
  }
}

/* _cs_ram_hole(): the empty slot for hash [has_h] in [tab_u]: for
**   rehashing, where every key is new.
*/
static inline _cs_ram_slot*
_cs_ram_hole(_cs_ram_slot* tab_u, c3_w cap_w, c3_h has_h)
{
  c3_w msk_w = cap_w - 1;
  c3_w idx_w = has_h & msk_w;

  while ( tab_u[idx_w].bit_d ) {
    idx_w = (idx_w + 1) & msk_w;
  }

  return &tab_u[idx_w];
}

/* _cs_ram_fill(): rehash [old_w] slots at [tab_u] into an empty table.
*/
static void
_cs_ram_fill(_cs_ram_slot* new_u, c3_w cap_w, _cs_ram_slot* tab_u, c3_w old_w)
{
  c3_w i_w;

  for ( i_w = 0; i_w < old_w; i_w++ ) {
    if ( tab_u[i_w].bit_d ) {
      *_cs_ram_hole(new_u, cap_w, tab_u[i_w].has_h) = tab_u[i_w];
    }
  }
}

/* _cs_ram_grow(): double the table.
*/
static void
_cs_ram_grow(_cs_ram_back* ram_u)
{
  c3_w          old_w = ram_u->cap_w;
  c3_w          cap_w = old_w << 1;
  _cs_ram_slot* new_u;

  //  unreachable: the heap runs out first
  //
  u3_assert( cap_w > old_w );

  new_u = c3_calloc((size_t)cap_w * sizeof(_cs_ram_slot));
  _cs_ram_fill(new_u, cap_w, ram_u->tab_u, old_w);
  _cs_ram_back_free(ram_u);

  ram_u->tab_u = new_u;
  ram_u->cap_w = cap_w;
}

/* _cs_ram_look(): [a]'s position plus one, or 0 after entering it at
**   the output's end.
*/
static inline c3_d
_cs_ram_look(_cs_ram_back* ram_u, u3_noun a)
{
  c3_h          has_h = _cs_ram_hash(a);
  _cs_ram_slot* sot_u = _cs_ram_find(ram_u, a, has_h);

  if ( sot_u->bit_d ) {
    return sot_u->bit_d;
  }

  sot_u->key   = a;
  sot_u->has_h = has_h;
  sot_u->bit_d = ram_u->rit_u.bits + 1;

  if ( ++ram_u->len_w > (ram_u->cap_w >> 1) ) {
    _cs_ram_grow(ram_u);
  }

  return 0;
}

/* _cs_ram_back_atom(): encode atom or backref.
*/
static inline void
_cs_ram_back_atom(_cs_ram_back* ram_u, u3_atom a)
{
  ur_bsw_t* rit_u = &(ram_u->rit_u);
  c3_w      met_w = u3r_met(0, a);
  c3_d      bak_d = _cs_ram_look(ram_u, a);
  c3_w      bak_w;

  if ( bak_d ) {
    bak_d--;
    bak_w = c3_bits_chub(bak_d);

    if ( met_w > bak_w ) {
      ur_bsw_back64(rit_u, (c3_y)bak_w, bak_d);
      return;
    }
  }

  _cs_jam_bsw_atom(rit_u, met_w, a);
}

/* _cs_ram_back_cell(): encode cell or backref; c3y if its head and tail
**   are to follow.
*/
static inline c3_o
_cs_ram_back_cell(_cs_ram_back* ram_u, u3_noun a)
{
  ur_bsw_t* rit_u = &(ram_u->rit_u);
  c3_d      bak_d = _cs_ram_look(ram_u, a);

  if ( !bak_d ) {
    ur_bsw_cell(rit_u);
    return c3y;
  }

  bak_d--;
  ur_bsw_back64(rit_u, (c3_y)c3_bits_chub(bak_d), bak_d);
  return c3n;
}

/* _cs_ram_walk(): encode [a], preorder, with the stack of tails in the
**   scratch yard: a word for each cell whose head is under way, so never
**   more than the yard reserves (a word per cell the loom can hold, see
**   u3m_yard_size()) unless an enclosing user holds the difference.
*/
static void
_cs_ram_walk(_cs_ram_back* ram_u, u3_noun a)
{
  u3a_yard* yar_u = &u3a_Yard_wok;
  size_t    end_i = u3a_yard_here(yar_u);
  size_t    bot_i;
  u3_noun*  top;

  //  align the end, so that a frame is the last [sizeof(u3_noun)]
  //  bytes taken: an enclosing user may have left it anywhere. the end
  //  goes back where it was
  //
  (void)u3a_yard_take(yar_u, 0, alignof(u3_noun));
  bot_i = u3a_yard_here(yar_u);

  while ( 1 ) {
    if ( c3y == u3a_is_atom(a) ) {
      _cs_ram_back_atom(ram_u, a);
    }
    else if ( c3y == _cs_ram_back_cell(ram_u, a) ) {
      top = u3a_yard_take(yar_u, sizeof(u3_noun), alignof(u3_noun));

      //  the yard is full, or the system has no memory to commit: as
      //  fatal as a table that can't be allocated
      //
      u3_assert( top );

      *top = u3t(a);
      a    = u3h(a);
      continue;
    }

    if ( u3a_yard_here(yar_u) > bot_i ) {
      u3a_yard_give(yar_u, sizeof(u3_noun));
      a = *(u3_noun*)(void*)(yar_u->buf_y + u3a_yard_here(yar_u));
    }
    else {
      u3a_yard_back(yar_u, end_i);
      return;
    }
  }
}

/* u3s_ram_xeno_sink(): jam by pointer into a sink, at its cursor.
*/
c3_d
u3s_ram_xeno_sink(u3_noun a, ur_sink_t* sik_u)
{
  _cs_ram_back ram_u;

  _cs_ram_back_init(&ram_u);
  ur_bsw_open(&ram_u.rit_u, sik_u);

  _cs_ram_walk(&ram_u, a);

  _cs_ram_back_free(&ram_u);

  return ur_bsw_shut(&ram_u.rit_u);
}

/* u3s_ram_xeno(): jam by pointer, with off-loom buffer (re-)allocation.
*/
c3_d
u3s_ram_xeno(u3_noun a, c3_d* len_d, c3_y** byt_y)
{
  ur_sink_t sik_u;
  c3_d      bit_d;

  ur_sink_mem(&sik_u, ur_fib12);
  bit_d = u3s_ram_xeno_sink(a, &sik_u);
  ur_sink_mem_done(&sik_u, len_d, byt_y);

  return bit_d;
}

#include "ent/ent.h"
#include "jam_numb.h"

/* u3s_init(): draw the key of the jam's hashes. once a process.
*/
void
u3s_init(void)
{
  c3_d key_d[2];

  if ( 0 != ent_getentropy(key_d, sizeof(key_d)) ) {
    u3l_log("jam: no entropy for a key: %s", strerror(errno));
    exit(1);
  }

  _cs_numb_key_d[0] = key_d[0];
  _cs_numb_key_d[1] = key_d[1] | 1;
}

/* _cs_jam_slab_full(): the slab under the sink was sized for the jam.
*/
static void
_cs_jam_slab_full(ur_sink_t* sik_u, c3_d wan_d)
{
  (void)sik_u;
  (void)wan_d;
  u3_assert(!"jam: slab full");
}

/* u3s_jam(): jam into a slab.
**
**   returns the length in bits; [sab_u] holds the bytes, with zeros
**   to the end of its last word. finish with u3i_slab_mint(), or
**   dispose of it with u3i_slab_free().
*/
c3_d
u3s_jam(u3i_slab* sab_u, u3_noun a)
{
  _cs_numbs   nus_u;
  ur_bsw_t    rit_u;
  ur_sink_t   sik_u = {0};
  c3_h        num_h = _cs_numb_open(&nus_u, a);
  c3_d        bit_d = nus_u.bit_d;
  c3_d        fil_d;

  //  the bytes of the jam, and the room the writer wants past its
  //  cursor: it never asks for more
  //
  u3i_slab_bare(sab_u, 3, (bit_d >> 3) + 1 + ur_sink_min);

  sik_u.start = sik_u.cursor = sab_u->buf_y;
  sik_u.end   = sik_u.start + ((c3_z)sab_u->len_w * u3a_word_bytes);
  sik_u.pour  = _cs_jam_slab_full;
  sik_u.fd    = -1;

  ur_bsw_open(&rit_u, &sik_u);
  _cs_numb_emit(&nus_u, num_h, &rit_u);
  ur_bsw_shut(&rit_u);

  fil_d = (c3_d)(sik_u.cursor - sik_u.start);

  //  trim the slab to the words written, zeroing the rest of the last
  //
  {
    c3_w wor_w = (c3_w)((fil_d + (u3a_word_bytes - 1)) / u3a_word_bytes);

    memset(sab_u->buf_y + fil_d, 0,
           ((c3_z)wor_w * u3a_word_bytes) - (c3_z)fil_d);
    sab_u->len_w = wor_w;
  }

  return bit_d;
}

/* u3s_jam_xeno_sink(): jam into a sink, at its cursor.
*/
c3_d
u3s_jam_xeno_sink(u3_noun a, ur_sink_t* sik_u)
{
  _cs_numbs nus_u;
  ur_bsw_t  rit_u;
  c3_h      num_h = _cs_numb_open(&nus_u, a);

  ur_bsw_open(&rit_u, sik_u);

  //  the first pass gave the length: room for all of it at once, and
  //  what the writer wants past its cursor (see u3s_jam())
  //
  ur_bsw_grow(&rit_u, (nus_u.bit_d >> 3) + 1 + ur_sink_min);

  _cs_numb_emit(&nus_u, num_h, &rit_u);

  return ur_bsw_shut(&rit_u);
}

/* u3s_jam_xeno(): jam with off-loom buffer (re-)allocation.
*/
c3_d
u3s_jam_xeno(u3_noun a, c3_d* len_d, c3_y** byt_y)
{
  ur_sink_t sik_u;
  c3_d      bit_d;

  ur_sink_mem(&sik_u, ur_fib12);
  bit_d = u3s_jam_xeno_sink(a, &sik_u);
  ur_sink_mem_done(&sik_u, len_d, byt_y);

  return bit_d;
}

/*
**  stack frame for recording head vs tail iteration
**
**    $?  [u3_none bits=@]
**    [hed=* bits=@]
*/
typedef struct _cue_frame_s {
  u3_weak ref;
  c3_w  sot_w;  //  the cell's slot (see cue_rank.h)
} _cue_frame_t;

/* _cs_cue_next(): read the next token: a cell begun (a frame pushed),
**                 or a noun whole in [out].
*/
static inline __attribute__((always_inline)) ur_cue_res_e
_cs_cue_next(u3a_pile* pil_u,
             _cs_rank* ran_u,
             ur_bsr_t* red_u,
             u3_noun*    out)
{
  while ( 1 ) {
    c3_d         bit_d = red_u->bits;
    ur_cue_tok_t tok_u;
    ur_cue_res_e res_e;

    if ( ur_cue_good != (res_e = ur_bsr_next(red_u, &tok_u)) ) {
      return res_e;
    }

    switch ( tok_u.tag ) {
      default: u3_assert(0);

      case ur_jam_cell: {
        c3_w          sot_w = _cs_rank_open(ran_u, bit_d);
        _cue_frame_t* fam_u;

        if ( _CS_RANK_NONE == sot_w ) {
          return ur_cue_meme;
        }

        fam_u = u3a_push(pil_u);
        fam_u->ref   = u3_none;
        fam_u->sot_w = sot_w;
        continue;
      }

      case ur_jam_back: {
        //  XX: not 63?
        if ( 62 < tok_u.len ) {
          return ur_cue_meme;
        }
        else {
          u3_weak bak = _cs_rank_at(ran_u, tok_u.val);

          if ( u3_none == bak ) {
            return ur_cue_back;
          }

          *out = u3k(bak);
          return ur_cue_good;
        }
      }

      case ur_jam_atom: {
        u3_atom vat;

        //  the token carries values of up to 62 bits
        //
        if ( 62 >= tok_u.len ) {
          vat = ( (u3a_word_bits-1) >= tok_u.len )
              ? (u3_noun)tok_u.val
              : u3i_chub(tok_u.val);
        }
        //  read no more than the stream has: the rest is zeros,
        //  which the atom would lose anyway
        //
        else {
          c3_d     len_d = tok_u.len;
          c3_d     red_d = c3_min(len_d, ur_bsr_left(red_u));
          u3i_slab sab_u;

          if ( c3_w_max < ((red_d + 0x7) >> 3) ) {
            return ur_cue_meme;
          }

          u3i_slab_init(&sab_u, 0, red_d);
          ur_bsr_bytes_any(red_u, red_d, sab_u.buf_y);

          if ( red_d != len_d ) {
            ur_bsr_skip_any(red_u, len_d - red_d);
          }

          vat = u3i_slab_mint_bytes(&sab_u);
        }

        {
          c3_w sot_w = _cs_rank_open(ran_u, bit_d);

          if ( _CS_RANK_NONE == sot_w ) {
            u3z(vat);
            return ur_cue_meme;
          }

          ran_u->sot[sot_w] = vat;
        }

        *out = vat;
        return ur_cue_good;
      }
    }
  }
}

/* u3s_Cue_two: see serial.h. the first pass costs about what reading
**              the input does: a third more for a cue of a few MB,
**              whose tables are small and stay in the caches, and 4 to
**              10% for a pill or a rock, whose tables don't (and are
**              a tenth or less when read twice). below this, the
**              tables are too small to matter.
*/
c3_d u3s_Cue_two = (c3_d)1 << 24;

/* _cs_cue_mark(): the first of two passes: mark what the
**                 backreferences name (see cue_rank.h). 0 if the
**                 input doesn't read as a jam: the cue then reads it
**                 in one pass, and fails as that does.
*/
static c3_t
_cs_cue_mark(_cs_rank* ran_u, ur_bsr_t* red_u)
{
  c3_d pen_d = 1;  //  nouns yet to read

  while ( pen_d ) {
    c3_d         bit_d = red_u->bits;
    ur_cue_tok_t tok_u;

    if ( ur_cue_good != ur_bsr_next(red_u, &tok_u) ) {
      return 0;
    }

    switch ( tok_u.tag ) {
      default: u3_assert(0);

      case ur_jam_cell: {
        pen_d++;
      } break;

      case ur_jam_back: {
        if ( 62 < tok_u.len ) {
          return 0;
        }

        //  a reference forward, or to nothing, fails in the second
        //
        if ( tok_u.val < bit_d ) {
          _cs_rank_mark(ran_u, tok_u.val);
        }
        pen_d--;
      } break;

      case ur_jam_atom: {
        if ( 62 < tok_u.len ) {
          ur_bsr_skip_any(red_u, tok_u.len);
        }
        pen_d--;
      } break;
    }
  }

  return 1;
}

/* _cs_cue_twice(): the first of two passes, if the input is long
**                  enough and the reader can start again (else the
**                  input is read once): ur_cue_gone if it couldn't.
*/
static ur_cue_res_e
_cs_cue_twice(_cs_rank* ran_u, ur_bsr_t* red_u)
{
  c3_d len_d = ur_bsr_left(red_u);

  //  the reader was just opened: positions count from where it is
  //
  u3_assert( !red_u->bits );

  if (  (red_u->font && (!red_u->font->seek || red_u->font->error))
     || (UINT64_MAX == len_d)
     || ((len_d >> 3) < u3s_Cue_two)
     || !_cs_rank_twice(ran_u, len_d) )
  {
    return ur_cue_good;
  }

  if ( !_cs_cue_mark(ran_u, red_u) ) {
    _cs_rank_done(ran_u);
    _cs_rank_init(ran_u, ran_u->ext_t);
  }

  return ur_bsr_restart(red_u) ? ur_cue_gone : ur_cue_good;
}

/* _cs_cue(): cue onto the road from an open reader: the noun, or
**            u3_none and the failure in [res_e]. its tables are in the
**            yards, the tiers on an inner road's heap or off the loom
**            at home (see cue_rank.h). a long input that can be read
**            again is read twice, keeping only what is referred to.
**
**   past a yard's ceiling, a cue on an inner road bails (%meme); at
**   home its table moves off the loom. any other failure frees what
**   the cue had made and returns.
*/
static u3_weak
_cs_cue(ur_bsr_t* red_u, ur_cue_res_e* res_e)
{
  u3a_pile      pil_u;
  _cue_frame_t* fam_u;
  _cs_rank      ran_u;
  ur_cue_res_e  rez_e;
  u3_noun         ref;
  c3_o          don_o = c3y;

  //  initialize stack control
  //
  u3a_pile_prep(&pil_u, sizeof(*fam_u), __alignof__(*fam_u));

  _cs_rank_init(&ran_u, ( &(u3H->rod_u) == u3R ));

  //  a reader that couldn't start again has nothing left to read
  //
  if ( ur_cue_good != (rez_e = _cs_cue_twice(&ran_u, red_u)) ) {
    _cs_rank_done(&ran_u);
    *res_e = rez_e;
    return u3_none;
  }

  //  one call site for the read: it is inlined into this loop
  //
  do {
    //  advance into stream
    //
    if ( ur_cue_good != (rez_e = _cs_cue_next(&pil_u, &ran_u, red_u, &ref)) ) {
      break;
    }

    //  process cell results
    //
    while ( c3n == (don_o = u3a_pile_done(&pil_u)) ) {
      fam_u = u3a_peek(&pil_u);

      //  f is a head-frame; stash result and read the tail from the stream
      //
      if ( u3_none == fam_u->ref ) {
        fam_u->ref = ref;
        break;
      }
      //  f is a tail-frame; pop the stack and continue
      //
      else {
        ref = u3nc(fam_u->ref, ref);
        ran_u.sot[fam_u->sot_w] = ref;
        u3a_pop(&pil_u);
      }
    }
  }
  while ( c3n == don_o );

  if ( ur_cue_good != rez_e ) {
    //  dispose of the heads read; the read can fail with frames pushed
    //
    while ( c3n == u3a_pile_done(&pil_u) ) {
      fam_u = u3a_peek(&pil_u);

      if ( u3_none != fam_u->ref ) {
        u3z(fam_u->ref);
      }

      u3a_drop(&pil_u);
    }

    ref = u3_none;
  }

  _cs_rank_done(&ran_u);

  *res_e = rez_e;
  return ref;
}

/* _cs_cue_open(): a reader on [len_d] bytes at [byt_y], if a cue can
**                 read them: the bit-cursor (and backreferences) must
**                 fit in 62-bit direct atoms.
*/
static ur_cue_res_e
_cs_cue_open(ur_bsr_t* red_u, c3_d len_d, const c3_y* byt_y)
{
  ur_cue_res_e res_e = ur_bsr_init(red_u, len_d, byt_y);

  //  XX: not 63?
  //
  if ( (ur_cue_good == res_e) && (0x7ffffffffffffffULL < len_d) ) {
    res_e = ur_cue_meme;
  }

  return res_e;
}

/* u3s_cue_xeno(): cue bytes onto the home road: u3_none if they aren't
**                 a jam.
*/
u3_weak
u3s_cue_xeno(c3_d        len_d,
             const c3_y* byt_y)
{
  ur_bsr_t     red_u;
  ur_cue_res_e res_e;

  u3_assert( &(u3H->rod_u) == u3R );

  if ( ur_cue_good != _cs_cue_open(&red_u, len_d, byt_y) ) {
    return u3_none;
  }

  return _cs_cue(&red_u, &res_e);
}

/* u3s_cue_xeno_font(): cue onto the home road from a font.
*/
u3_weak
u3s_cue_xeno_font(ur_font_t* fon_u)
{
  ur_bsr_t     red_u;
  ur_cue_res_e res_e;
  u3_weak        som;

  u3_assert( &(u3H->rod_u) == u3R );

  ur_bsr_open(&red_u, fon_u);

  //  bit-cursor (and backreferences) must fit in 62-bit direct atoms,
  //  which can be said in advance only of a font that knows its length
  //
  if ( fon_u->done && ((0x7ffffffffffffffULL << 3) < ur_bsr_left(&red_u)) ) {
    return u3_none;
  }

  som = _cs_cue(&red_u, &res_e);

  //  a font that failed has served zeros for what it could not read,
  //  and the unchecked reads (an atom's bytes) took them
  //
  if ( fon_u->error && (u3_none != som) ) {
    u3z(som);
    som = u3_none;
  }

  return som;
}

/* _cs_cue_need(): bail on ur_cue_* read failures.
*/
static inline void
_cs_cue_need(ur_cue_res_e res_e)
{
  if ( ur_cue_good == res_e ) {
    return;
  }
  else {
    c3_m mot_m = (ur_cue_meme == res_e) ? c3__meme : c3__exit;
    u3m_bail(mot_m);
  }
}

/* u3s_cue_bytes(): cue bytes onto the loom.
*/
u3_noun
u3s_cue_bytes(c3_d len_d, const c3_y* byt_y)
{
  ur_bsr_t     red_u;
  ur_cue_res_e res_e;
  u3_weak        som;

  _cs_cue_need(_cs_cue_open(&red_u, len_d, byt_y));

  som = _cs_cue(&red_u, &res_e);
  _cs_cue_need(res_e);

  return som;
}

/* u3s_cue_atom(): cue atom.
*/
u3_noun
u3s_cue_atom(u3_atom a)
{
  c3_w  len_w = u3r_met(3, a);
  c3_y* byt_y;

  // XX assumes little-endian
  //
  if ( c3y == u3a_is_cat(a) ) {
     byt_y = (c3_y*)&a;
   }
   else {
    u3a_atom* vat_u = u3a_to_ptr(a);
    byt_y = (c3_y*)vat_u->buf_w;
  }

  return u3s_cue_bytes((c3_d)len_w, byt_y);
}

/* _cs_etch_ud_size(): output length in @ud for given mpz_t.
*/
static inline size_t
_cs_etch_ud_size(mpz_t a_mp)
{
  size_t len_i = mpz_sizeinbase(a_mp, 10);
  return len_i + (len_i / 3); // separators
}

/* _cs_etch_ud_bytes(): atom to @ud impl.
*/
static size_t
_cs_etch_ud_bytes(mpz_t a_mp, size_t len_i, c3_y* hun_y)
{
  c3_y*   buf_y = hun_y + (len_i - 1);
  mpz_t   b_mp;
  c3_w     b_w;

  mpz_init2(b_mp, 10);

  if ( !mpz_size(a_mp) ) {
    *buf_y-- = '0';
  }
  else {
    while ( 1 ) {
      b_w = mpz_tdiv_qr_ui(a_mp, b_mp, a_mp, 1000);
      u3_assert( mpz_get_ui(b_mp) == b_w ); // XX

      if ( !mpz_size(a_mp) ) {
        while ( b_w ) {
          *buf_y-- = '0' + (b_w % 10);
          b_w /= 10;
        }
        break;
      }

      *buf_y-- = '0' + (b_w % 10);
      b_w /= 10;
      *buf_y-- = '0' + (b_w % 10);
      b_w /= 10;
      *buf_y-- = '0' + (b_w % 10);
      *buf_y-- = '.';
    }
  }

  buf_y++;

  u3_assert( buf_y >= hun_y ); // XX

  //  mpz_sizeinbase may overestimate by 1
  //
  {
    size_t dif_i = buf_y - hun_y;

    if ( dif_i ) {
      len_i -= dif_i;
      memmove(hun_y, buf_y, len_i);
      memset(hun_y + len_i, 0, dif_i);
    }
  }

  mpz_clear(b_mp);

  return len_i;
}

/* u3s_etch_ud_smol(): c3_d to @ud
**
**   =(26 (met 3 (scot %ud (dec (bex 64)))))
*/
c3_y*
u3s_etch_ud_smol(c3_d a_d, c3_y hun_y[26])
{
  c3_y*  buf_y = hun_y + 25;
  c3_w     b_w;

  if ( !a_d ) {
    *buf_y-- = '0';
  }
  else {
    while ( 1 ) {
      b_w  = a_d % 1000;
      a_d /= 1000;

      if ( !a_d ) {
        while ( b_w ) {
          *buf_y-- = '0' + (b_w % 10);
          b_w /= 10;
        }
        break;
      }

      *buf_y-- = '0' + (b_w % 10);
      b_w /= 10;
      *buf_y-- = '0' + (b_w % 10);
      b_w /= 10;
      *buf_y-- = '0' + (b_w % 10);
      *buf_y-- = '.';
    }
  }

  return buf_y + 1;
}

/* u3s_etch_ud(): atom to @ud.
*/
u3_atom
u3s_etch_ud(u3_atom a)
{
  c3_d a_d;

  if ( c3y == u3r_safe_chub(a, &a_d) ) {
    c3_y  hun_y[26];
    c3_y* buf_y = u3s_etch_ud_smol(a_d, hun_y);
    c3_w  dif_w = (c3_p)buf_y - (c3_p)hun_y;
    return u3i_bytes(26 - dif_w, buf_y);
  }

  u3i_slab sab_u;
  size_t   len_i;
  mpz_t     a_mp;
  u3r_mp(a_mp, a);

  len_i = _cs_etch_ud_size(a_mp);
  u3i_slab_bare(&sab_u, 3, len_i);
  sab_u.buf_w[sab_u.len_w - 1] = 0;

  _cs_etch_ud_bytes(a_mp, len_i, sab_u.buf_y);

  mpz_clear(a_mp);
  return u3i_slab_mint_bytes(&sab_u);
}

/* u3s_etch_ud_c(): atom to @ud, as a malloc'd c string.
*/
size_t
u3s_etch_ud_c(u3_atom a, c3_c** out_c)
{
  c3_d     a_d;
  size_t len_i;
  c3_y*  buf_y;

  if ( c3y == u3r_safe_chub(a, &a_d) ) {
    c3_y  hun_y[26];

    buf_y = u3s_etch_ud_smol(a_d, hun_y);
    len_i = 26 - ((c3_p)buf_y - (c3_p)hun_y);

    *out_c = c3_malloc(len_i + 1);
    (*out_c)[len_i] = 0;
    memcpy(*out_c, buf_y, len_i);

    return len_i;
  }

  mpz_t   a_mp;
  u3r_mp(a_mp, a);

  len_i = _cs_etch_ud_size(a_mp);
  buf_y = c3_malloc(len_i + 1);
  buf_y[len_i] = 0;

  len_i = _cs_etch_ud_bytes(a_mp, len_i, buf_y);

  mpz_clear(a_mp);

  *out_c = (c3_c*)buf_y;
  return len_i;
}

/* _cs_etch_ux_bytes(): atom to @ux impl.
*/
static void
_cs_etch_ux_bytes(u3_atom a, c3_w len_w, c3_y* buf_y)
{
  c3_w   i_w;
  c3_s inp_s;

  for ( i_w = 0; i_w < len_w; i_w++ ) {
    inp_s = u3r_short(i_w, a);

    *buf_y-- = u3s_dit_y[(inp_s >>  0) & 0xf];
    *buf_y-- = u3s_dit_y[(inp_s >>  4) & 0xf];
    *buf_y-- = u3s_dit_y[(inp_s >>  8) & 0xf];
    *buf_y-- = u3s_dit_y[(inp_s >> 12) & 0xf];
    *buf_y-- = '.';
  }

  inp_s = u3r_short(len_w, a);

  while ( inp_s ) {
    *buf_y-- = u3s_dit_y[inp_s & 0xf];
    inp_s >>= 4;
  }

  *buf_y-- = 'x';
  *buf_y   = '0';
}

/* u3s_etch_ux(): atom to @ux.
*/
u3_atom
u3s_etch_ux(u3_atom a)
{
  if ( u3_blip == a ) {
    return c3_s3('0', 'x', '0');
  }

  c3_w     sep_w = u3r_met(4, a) - 1;                //  number of separators
  c3_w     las_w = u3r_met(2, u3r_short(sep_w, a));  //  digits before separator
  c3_w     len_w = 2 + las_w + (sep_w * 5);          //  output bytes
  u3i_slab sab_u;
  u3i_slab_bare(&sab_u, 3, len_w);
  sab_u.buf_w[sab_u.len_w - 1] = 0;

  _cs_etch_ux_bytes(a, sep_w, sab_u.buf_y + len_w - 1);

  return u3i_slab_moot_bytes(&sab_u);
}

/* u3s_etch_ux_c(): atom to @ux, as a malloc'd c string.
*/
size_t
u3s_etch_ux_c(u3_atom a, c3_c** out_c)
{
  if ( u3_blip == a ) {
    *out_c = strdup("0x0");
    return 3;
  }

  c3_y*  buf_y;
  c3_w   sep_w = u3r_met(4, a) - 1;
  c3_w   las_w = u3r_met(2, u3r_short(sep_w, a));
  size_t len_i = 2 + las_w + (sep_w * 5);

  buf_y = c3_malloc(1 + len_i);
  buf_y[len_i] = 0;
  _cs_etch_ux_bytes(a, sep_w, buf_y + len_i - 1);

  *out_c = (c3_c*)buf_y;
  return len_i;
}

//  uint div+ceil non-zero
//
#define _divc_nz(x, y)  (((x) + ((y) - 1)) / (y))

/* _cs_etch_uv_size(): output length in @uv (and aligned bits).
*/
static inline size_t
_cs_etch_uv_size(u3_atom a, c3_w* out_w)
{
  c3_w met_w = u3r_met(0, a);
  c3_w sep_w = _divc_nz(met_w, 25) - 1;  //  number of separators
  c3_w max_w = sep_w * 25;
  c3_w end_w = 0;
  u3r_chop(0, max_w, 25, 0, &end_w, a);

  // XX: 64 what do 
  c3_w bit_w = c3_bits_word(end_w);
  c3_w las_w = _divc_nz(bit_w, 5);       //  digits before separator

  *out_w = max_w;
  return 2 + las_w + (sep_w * 6);
}


/* _cs_etch_uv_bytes(): atom to @uv impl.
*/
static void
_cs_etch_uv_bytes(u3_atom a, c3_w max_w, c3_y* buf_y)
{
  c3_w   i_w;
  c3_w inp_w;

  for ( i_w = 0; i_w < max_w; i_w += 25 ) {
    inp_w = 0;
    u3r_chop(0, i_w, 25, 0, &inp_w, a);

    *buf_y-- = u3s_dit_y[(inp_w >>  0) & 0x1f];
    *buf_y-- = u3s_dit_y[(inp_w >>  5) & 0x1f];
    *buf_y-- = u3s_dit_y[(inp_w >> 10) & 0x1f];
    *buf_y-- = u3s_dit_y[(inp_w >> 15) & 0x1f];
    *buf_y-- = u3s_dit_y[(inp_w >> 20) & 0x1f];
    *buf_y-- = '.';
  }

  inp_w = 0;
  u3r_chop(0, max_w, 25, 0, &inp_w, a);

  while ( inp_w ) {
    *buf_y-- = u3s_dit_y[inp_w & 0x1f];
    inp_w >>= 5;
  }

  *buf_y-- = 'v';
  *buf_y   = '0';
}

/* u3s_etch_uv(): atom to @uv.
*/
u3_atom
u3s_etch_uv(u3_atom a)
{
  if ( u3_blip == a ) {
    return c3_s3('0', 'v', '0');
  }

  u3i_slab sab_u;
  c3_w     max_w;
  size_t   len_i = _cs_etch_uv_size(a, &max_w);

  u3i_slab_bare(&sab_u, 3, len_i);
  sab_u.buf_w[sab_u.len_w - 1] = 0;

  _cs_etch_uv_bytes(a, max_w, sab_u.buf_y + len_i - 1);

  return u3i_slab_moot_bytes(&sab_u);
}

/* u3s_etch_uv_c(): atom to @uv, as a malloc'd c string.
*/
size_t
u3s_etch_uv_c(u3_atom a, c3_c** out_c)
{
  if ( u3_blip == a ) {
    *out_c = strdup("0v0");
    return 3;
  }

  c3_y*  buf_y;
  c3_w   max_w;
  size_t len_i = _cs_etch_uv_size(a, &max_w);

  buf_y = c3_malloc(1 + len_i);
  buf_y[len_i] = 0;
  _cs_etch_uv_bytes(a, max_w, buf_y + len_i - 1);

  *out_c = (c3_c*)buf_y;
  return len_i;
}

/* _cs_etch_uw_size(): output length in @uw (and aligned bits).
*/
static inline size_t
_cs_etch_uw_size(u3_atom a, c3_w* out_w)
{
  c3_w met_w = u3r_met(0, a);
  c3_w sep_w = _divc_nz(met_w, 30) - 1;  //  number of separators
  c3_w max_w = sep_w * 30;
  c3_w end_w = 0;
  u3r_chop(0, max_w, 30, 0, &end_w, a);

  // XX: 64 what do
  c3_w bit_w = c3_bits_word(end_w);
  c3_w las_w = _divc_nz(bit_w, 6);       //  digits before separator

  *out_w = max_w;
  return 2 + las_w + (sep_w * 6);
}

/* _cs_etch_uw_bytes(): atom to @uw impl.
*/
static void
_cs_etch_uw_bytes(u3_atom a, c3_w max_w, c3_y* buf_y)
{
  c3_w   i_w;
  c3_w inp_w;

  for ( i_w = 0; i_w < max_w; i_w += 30 ) {
    inp_w = 0;
    u3r_chop(0, i_w, 30, 0, &inp_w, a);

    *buf_y-- = u3s_dit_y[(inp_w >>  0) & 0x3f];
    *buf_y-- = u3s_dit_y[(inp_w >>  6) & 0x3f];
    *buf_y-- = u3s_dit_y[(inp_w >> 12) & 0x3f];
    *buf_y-- = u3s_dit_y[(inp_w >> 18) & 0x3f];
    *buf_y-- = u3s_dit_y[(inp_w >> 24) & 0x3f];
    *buf_y-- = '.';
  }

  inp_w = 0;
  u3r_chop(0, max_w, 30, 0, &inp_w, a);

  while ( inp_w ) {
    *buf_y-- = u3s_dit_y[inp_w & 0x3f];
    inp_w >>= 6;
  }

  *buf_y-- = 'w';
  *buf_y   = '0';
}

/* u3s_etch_uw(): atom to @uw.
*/
u3_atom
u3s_etch_uw(u3_atom a)
{
  if ( u3_blip == a ) {
    return c3_s3('0', 'w', '0');
  }

  u3i_slab sab_u;
  c3_w     max_w;
  size_t   len_i = _cs_etch_uw_size(a, &max_w);

  u3i_slab_bare(&sab_u, 3, len_i);
  sab_u.buf_w[sab_u.len_w - 1] = 0;

  _cs_etch_uw_bytes(a, max_w, sab_u.buf_y + len_i - 1);

  return u3i_slab_moot_bytes(&sab_u);
}

/* u3s_etch_uw_c(): atom to @uw, as a malloc'd c string.
*/
size_t
u3s_etch_uw_c(u3_atom a, c3_c** out_c)
{
  if ( u3_blip == a ) {
    *out_c = strdup("0w0");
    return 3;
  }

  c3_y*  buf_y;
  c3_w   max_w;
  size_t len_i = _cs_etch_uw_size(a, &max_w);

  buf_y = c3_malloc(1 + len_i);
  buf_y[len_i] = 0;
  _cs_etch_uw_bytes(a, max_w, buf_y + len_i - 1);

  *out_c = (c3_c*)buf_y;
  return len_i;
}

#undef _divc_nz

#define DIGIT(a) ( ((a) >= '0') && ((a) <= '9') )
#define BLOCK(a) (  ('.' == (a)[0]) \
                 && DIGIT(a[1])     \
                 && DIGIT(a[2])     \
                 && DIGIT(a[3])     )

/* u3s_sift_ud_bytes: parse @ud
*/
u3_weak
u3s_sift_ud_bytes(c3_w len_w, c3_y* byt_y)
{
  c3_y num_y = len_w % 4;  //  leading digits length
  c3_s val_s = 0;          //  leading digits value

  //  +ape:ag: just 0
  //
  if ( !len_w )        return u3_none;
  if ( '0' == *byt_y ) return ( 1 == len_w ) ? (u3_noun)0 : u3_none;

  //  +ted:ab: leading nonzero (checked above), plus up to 2 digits
  //
#define NEXT()  do {                          \
    if ( !DIGIT(*byt_y) ) return u3_none;     \
    val_s *= 10;                              \
    val_s += *byt_y++ - '0';                  \
  } while (0)

  switch ( num_y ) {
    case 3: NEXT(); [[fallthrough]];
    case 2: NEXT(); [[fallthrough]];
    case 1: NEXT(); break;
    case 0: return u3_none;
  }

#undef NEXT

  len_w -= num_y;

  //  +tid:ab: dot-prefixed 3-digit blocks
  //
  //    avoid gmp allocation if possible
  //      - 19 decimal digits fit in 64 bits
  //      - 18 digits is 24 bytes with separators
  //
  if (  ((1 == num_y) && (24 >= len_w))
     || (20 >= len_w) )
  {
    c3_d val_d = val_s;

    while ( len_w ) {
      if ( !BLOCK(byt_y) ) return u3_none;

      byt_y++;

      val_d *= 10;
      val_d += *byt_y++ - '0';
      val_d *= 10;
      val_d += *byt_y++ - '0';
      val_d *= 10;
      val_d += *byt_y++ - '0';

      len_w -= 4;
    }

    return u3i_chub(val_d);
  }

  {
    //  avoid gmp realloc if possible
    //
    mpz_t a_mp;
    {
      c3_d bit_d = (c3_d)(len_w / sizeof(c3_w)) * 10;
      mpz_init2(a_mp, (c3_w)c3_min(bit_d, c3_w_max));
      mpz_set_ui(a_mp, val_s);
    }

    while ( len_w ) {
      if ( !BLOCK(byt_y) ) {
        mpz_clear(a_mp);
        return u3_none;
      }

      byt_y++;

      val_s  = *byt_y++ - '0';
      val_s *= 10;
      val_s += *byt_y++ - '0';
      val_s *= 10;
      val_s += *byt_y++ - '0';

      mpz_mul_ui(a_mp, a_mp, 1000);
      mpz_add_ui(a_mp, a_mp, val_s);

      len_w -= 4;
    }

    return u3i_mp(a_mp);
  }
}

#undef BLOCK
#undef DIGIT

/* u3s_sift_ud: parse @ud.
*/
u3_weak
u3s_sift_ud(u3_atom a)
{
  c3_w  len_w = u3r_met(3, a);
  c3_y* byt_y;

  // XX assumes little-endian
  //
  if ( c3y == u3a_is_cat(a) ) {
     byt_y = (c3_y*)&a;
   }
   else {
    u3a_atom* vat_u = u3a_to_ptr(a);
    byt_y = (c3_y*)vat_u->buf_w;
  }

  return u3s_sift_ud_bytes(len_w, byt_y);
}

/* u3s_mat(): +mat, the length-encoding of [a]: [p q], [q] of [p] bits,
**            written as the jam writes its atoms (ur_bsw_mat_bytes()),
**            into a slab sized for it, as u3s_jam()'s is.
*/
u3_noun
u3s_mat(u3_atom a)
{
  c3_w met_w;
  c3_g c_g;
  c3_d bit_d;

  if ( 0 == a ) {
    return u3nc(1, 1);
  }

  met_w = u3r_met(0, a);
  c_g   = c3_bits_word(met_w);
  bit_d = (2 * (c3_d)c_g) + met_w;

  //  an encoding of 64 bits or less, in a chub: a one at [c], the low
  //  (c - 1) bits of the length, then [a]
  //
  if ( c3_likely(bit_d <= 64) ) {
    c3_d len_d = met_w & (((c3_d)1 << (c_g - 1)) - 1);
    c3_d q_d   = ((c3_d)1 << c_g)
               | (len_d << (c_g + 1))
               | (u3r_chub(0, a) << (2 * c_g));

    return u3nc((u3_atom)bit_d, u3i_chub(q_d));
  }
  else {
    c3_d        dat_d = a;
    const c3_y* byt_y = ( c3y == u3a_is_cat(a) )
                        ? (const c3_y*)&dat_d
                        : (const c3_y*)((u3a_atom*)u3a_to_ptr(a))->buf_w;
    c3_d        fil_d;
    u3i_slab    sab_u;
    ur_sink_t   sik_u = {0};
    ur_bsw_t    bsw_u;

    //  the bytes of the encoding, and the room the writer wants past
    //  its cursor, as u3s_jam() sizes its slab: it never asks for more
    //
    u3i_slab_bare(&sab_u, 3, (bit_d >> 3) + 1 + ur_sink_min);

    sik_u.start = sik_u.cursor = sab_u.buf_y;
    sik_u.end   = sik_u.start + ((c3_z)sab_u.len_w * u3a_word_bytes);
    sik_u.pour  = _cs_jam_slab_full;
    sik_u.fd    = -1;

    ur_bsw_open(&bsw_u, &sik_u);
    ur_bsw_mat_bytes(&bsw_u, met_w, byt_y);
    ur_bsw_shut(&bsw_u);

    fil_d = (c3_d)(sik_u.cursor - sik_u.start);

    //  trim the slab to the words written, zeroing the rest of the last
    //
    {
      c3_w wor_w = (c3_w)((fil_d + (u3a_word_bytes - 1)) / u3a_word_bytes);

      memset(sab_u.buf_y + fil_d, 0,
             ((c3_z)wor_w * u3a_word_bytes) - (c3_z)fil_d);
      sab_u.len_w = wor_w;
    }

    return u3nc(u3i_chub(bit_d), u3i_slab_mint(&sab_u));
  }
}

/* _cs_rub_slice(): [wid_d] bits of [b] (of [met_w]) at [off_d], as +cut.
*/
static u3_atom
_cs_rub_slice(u3_atom b, c3_w met_w, c3_d off_d, c3_d wid_d)
{
  if ( off_d >= met_w ) {
    return 0;
  }
  else {
    c3_w     wid_w = (c3_w)c3_min(wid_d, (c3_d)met_w - off_d);
    u3i_slab sab_u;

    //  zeroed: under this line, u3r_chop() ors into its destination (it
    //  stores, and u3i_slab_bare() zeros the last word, since #1277:
    //  then this can be bare)
    //
    u3i_slab_init(&sab_u, 0, wid_w);
    u3r_chop(0, (c3_w)off_d, wid_w, 0, sab_u.buf_w, b);
    return u3i_slab_mint(&sab_u);
  }
}

/* _cs_rub_wide(): +rub of a length of more than 64 bits (a malformed
**                 input), in atoms: the zeros from [a_w] counted by word,
**                 to the one below the end of [b].
*/
static u3_noun
_cs_rub_wide(c3_w a_w, u3_atom b)
{
  c3_w        tmp_w;
  const c3_w* buf_w = ( c3y == u3a_is_cat(b) )
                      ? (tmp_w = b, &tmp_w)
                      : ((u3a_atom*)u3a_to_ptr(b))->buf_w;
  c3_w        idx_w = a_w >> u3a_word_bits_log;
  c3_w        wor_w = buf_w[idx_w] >> (a_w & (u3a_word_bits - 1));
  c3_w        c_w;

  if ( wor_w ) {
    c_w = c3_tz_w(wor_w);
  }
  else {
    c_w = u3a_word_bits - (a_w & (u3a_word_bits - 1));

    while ( !(wor_w = buf_w[++idx_w]) ) {
      c_w += u3a_word_bits;
    }
    c_w += c3_tz_w(wor_w);
  }

  {
    u3_atom d = u3i_chub((c3_d)a_w + c_w + 1);
    u3_atom l = u3i_word(c_w - 1);
    u3_atom e = u3ka_add(u3qc_bex(l), u3qc_cut(0, d, l, b));
    u3_atom p = u3ka_add(u3i_chub(2 * (c3_d)c_w), u3k(e));
    u3_atom f = u3ka_add(d, l);
    u3_atom q = u3qc_cut(0, f, e, b);

    u3z(e);
    u3z(f);
    return u3nc(p, q);
  }
}

/* u3s_rub(): +rub, length-decode [b] from bit [a]: [p q], [p] the bits
**            read and [q] the value. The length is read as cue reads its
**            atoms' (ur_bsr_rub_len()).
*/
u3_noun
u3s_rub(u3_atom a, u3_atom b)
{
  c3_w met_w = u3r_met(0, b);
  c3_w a_w;

  //  only zeros from [a]: the formula counts past (met 0 b) and crashes
  //
  if ( (c3n == u3r_safe_word(a, &a_w)) || (a_w >= met_w) ) {
    return u3m_bail(c3__exit);
  }
  else {
    c3_d         dat_d = b;
    const c3_y*  byt_y = ( c3y == u3a_is_cat(b) )
                         ? (const c3_y*)&dat_d
                         : (const c3_y*)((u3a_atom*)u3a_to_ptr(b))->buf_w;
    ur_bsr_t     bsr_u;
    ur_cue_res_e res_e;
    c3_d         e_d, p_d;

    if ( ur_cue_good != ur_bsr_init(&bsr_u, u3r_met(3, b), byt_y) ) {
      return u3m_bail(c3__fail);
    }
    ur_bsr_skip_any(&bsr_u, a_w);
    res_e = ur_bsr_rub_len(&bsr_u, &e_d);

    if ( c3_likely(ur_cue_good == res_e) ) {
      //  the prefix's bits, then the value's
      //
      c3_d pre_d = bsr_u.bits - a_w;

      if ( c3_likely(!__builtin_add_overflow(pre_d, e_d, &p_d)) ) {
        return u3nc(u3i_chub(p_d), _cs_rub_slice(b, met_w, bsr_u.bits, e_d));
      }
    }
    //  only zeros to the end
    //
    else if ( ur_cue_gone == res_e ) {
      return u3m_bail(c3__exit);
    }

    //  a length of more than 64 bits, or a total past a chub
    //
    return _cs_rub_wide(a_w, b);
  }
}
