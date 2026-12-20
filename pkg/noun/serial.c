/// @file

#include "serial.h"

#include <errno.h>
#include <fcntl.h>

#include "allocate.h"
#include "crib.h"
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

/* _cs_jam_xeno_atom(): encode in/direct atom in bitstream.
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

typedef struct _jam_xeno_s {
  u3p(u3h_root) har_p;
  ur_bsw_t      rit_u;
} _jam_xeno_t;

/* _cs_jam_bsw_back(): encode in/direct backref in bitstream.
*/
static inline void
_cs_jam_bsw_back(ur_bsw_t* rit_u, c3_w met_w, u3_atom a)
{
  c3_d bak_d = ( c3y == u3a_is_cat(a) )
             ? (c3_d)a
             : u3r_chub(0, a);

  //  XX need a ur_bsw_back32()
  //
  ur_bsw_back64(rit_u, (c3_y)met_w, bak_d);
}

/* _cs_jam_xeno_atom(): encode atom or backref in bitstream.
*/
static void
_cs_jam_xeno_atom(u3_atom a, void* ptr_v)
{
  _jam_xeno_t* jam_u = ptr_v;
  ur_bsw_t*    rit_u = &(jam_u->rit_u);
  u3_weak        bak = u3h_git(jam_u->har_p, a);
  c3_w         met_w = u3r_met(0, a);

  if ( u3_none == bak ) {
    u3h_put(jam_u->har_p, a, _cs_coin_chub(rit_u->bits));
    _cs_jam_bsw_atom(rit_u, met_w, a);
  }
  else {
    c3_w bak_w = u3r_met(0, bak);

    if ( met_w <= bak_w ) {
      _cs_jam_bsw_atom(rit_u, met_w, a);
    }
    else {
      _cs_jam_bsw_back(rit_u, bak_w, bak);
    }
  }
}

/* _cs_jam_xeno_cell(): encode cell or backref in bitstream.
*/
static c3_o
_cs_jam_xeno_cell(u3_noun a, void* ptr_v)
{
  _jam_xeno_t* jam_u = ptr_v;
  ur_bsw_t*    rit_u = &(jam_u->rit_u);
  u3_weak        bak = u3h_git(jam_u->har_p, a);

  if ( u3_none == bak ) {
    u3h_put(jam_u->har_p, a, _cs_coin_chub(rit_u->bits));
    ur_bsw_cell(rit_u);
    return c3y;
  }
  else {
    _cs_jam_bsw_back(rit_u, u3r_met(0, bak), bak);
    return c3n;
  }
}

/*  backreferences, for u3s_jam_xeno() and u3s_ram_xeno().
**
**    a table maps each noun met to its position in the output:
**    open-addressed with linear probing, at most half full, in an array
**    off the loom (c3_calloc) made for each call. it takes no
**    references: what it holds, and the walk's stack of tails, are held
**    only by the noun being jammed. the tails are in the scratch yard
**    (crib.h).
**
**    by value, for u3s_jam_xeno(): keyed by mug and compared with
**    u3r_sing(), as +jam's table is, so the bytes are +jam's. the jam
**    runs on a road of its own, where every noun it compares is senior:
**    the equal ones u3r_sing() unifies lose their old values only when
**    that road exits (u3a_wed()). on the road that called it, a
**    unification could free a noun the table or the stack still holds.
**    the jam still stores the mugs it computes, and the slots it
**    unifies, in the noun.
**
**    by pointer, for u3s_ram_xeno(): keyed by address, so nouns equal
**    in value but apart in memory are each written out, and the bytes
**    depend on the noun's layout. nothing on the loom is read but the
**    noun, or written.
**
**    a bail or a signal that unwinds either one leaks the table, as it
**    does the output; the trap that catches it gives the tails back.
*/
typedef struct {
  u3_noun key;      //  noun
  c3_h    has_h;    //  its mug, or its address's hash
  c3_d    bit_d;    //  its position plus one; 0 if the slot is empty
} _cs_jam_slot;

typedef struct {
  _cs_jam_slot*  tab_u;  //  table
  c3_w           cap_w;  //  slots, a power of two
  c3_w           len_w;  //  slots filled
  c3_t           val_t;  //  keyed by value
  ur_bsw_t       rit_u;  //  output
  c3_d           thr_d;  //  thin-log externalization threshold (0 = off)
  u3s_blob_put_f put_f;  //  thin-log blob sink
  void*          ctx_v;  //  thin-log context
  u3s_blob_ref*  ref_u;  //  collected blob refs
  c3_w           ref_w;  //  number of collected blob refs
  c3_w           rcp_w;  //  capacity of ref_u
  c3_t           err_t;  //  non-zero on blob sink failure
} _cs_jam_back;

#define _CS_JAM_SLOTS  (1 << 10)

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

/* _cs_jam_find(): [a]'s slot, or the empty slot where it would go.
*/
static inline _cs_jam_slot*
_cs_jam_find(_cs_jam_back* jam_u, u3_noun a, c3_h has_h)
{
  c3_w msk_w = jam_u->cap_w - 1;
  c3_w idx_w = has_h & msk_w;

  while ( 1 ) {
    _cs_jam_slot* sot_u = &jam_u->tab_u[idx_w];

    if (  !sot_u->bit_d
       || (a == sot_u->key)
       || (  jam_u->val_t
          && (has_h == sot_u->has_h)
          && (c3y == u3r_sing(a, sot_u->key)) ) )
    {
      return sot_u;
    }
    idx_w = (idx_w + 1) & msk_w;
  }
}

/* _cs_jam_hole(): the empty slot for hash [has_h] in [tab_u]: for
**   rehashing, where every key is new.
*/
static inline _cs_jam_slot*
_cs_jam_hole(_cs_jam_slot* tab_u, c3_w cap_w, c3_h has_h)
{
  c3_w msk_w = cap_w - 1;
  c3_w idx_w = has_h & msk_w;

  while ( tab_u[idx_w].bit_d ) {
    idx_w = (idx_w + 1) & msk_w;
  }

  return &tab_u[idx_w];
}

/* _cs_jam_fill(): rehash [old_w] slots at [tab_u] into an empty table.
*/
static void
_cs_jam_fill(_cs_jam_slot* new_u, c3_w cap_w, _cs_jam_slot* tab_u, c3_w old_w)
{
  c3_w i_w;

  for ( i_w = 0; i_w < old_w; i_w++ ) {
    if ( tab_u[i_w].bit_d ) {
      *_cs_jam_hole(new_u, cap_w, tab_u[i_w].has_h) = tab_u[i_w];
    }
  }
}

/* _cs_jam_grow(): double the table.
*/
static void
_cs_jam_grow(_cs_jam_back* jam_u)
{
  c3_w          old_w = jam_u->cap_w;
  c3_w          cap_w = old_w << 1;
  _cs_jam_slot* new_u;

  //  unreachable: the heap runs out first
  //
  u3_assert( cap_w > old_w );

  new_u = c3_calloc((size_t)cap_w * sizeof(_cs_jam_slot));
  _cs_jam_fill(new_u, cap_w, jam_u->tab_u, old_w);
  c3_free(jam_u->tab_u);

  jam_u->tab_u = new_u;
  jam_u->cap_w = cap_w;
}

/* _cs_jam_look(): [a]'s position plus one, or 0 after entering it at
**   the output's end.
*/
static inline c3_d
_cs_jam_look(_cs_jam_back* jam_u, u3_noun a)
{
  c3_h          has_h = jam_u->val_t ? u3r_mug(a) : _cs_ram_hash(a);
  _cs_jam_slot* sot_u = _cs_jam_find(jam_u, a, has_h);

  if ( sot_u->bit_d ) {
    return sot_u->bit_d;
  }

  sot_u->key   = a;
  sot_u->has_h = has_h;
  sot_u->bit_d = jam_u->rit_u.bits + 1;

  if ( ++jam_u->len_w > (jam_u->cap_w >> 1) ) {
    _cs_jam_grow(jam_u);
  }

  return 0;
}

/* _cs_jam_thin_atom(): externalize indirect atom >= [thr_d] into blob ref table.
*/
static void
_cs_jam_thin_atom(_cs_jam_back* jam_u, u3_atom a, c3_d byt_d)
{
  u3a_atom* vat_u = u3a_to_ptr(a);
  c3_y      rot_y[32];

  if (  (jam_u->ref_w >= 0xFFFFFFu)
     || (c3n == jam_u->put_f(jam_u->ctx_v, (const c3_y*)vat_u->buf_w,
                             byt_d, rot_y)) )
  {
    jam_u->err_t = 1;
    return;
  }

  if ( jam_u->ref_w == jam_u->rcp_w ) {
    c3_w ncp_w = jam_u->rcp_w ? (jam_u->rcp_w << 1) : 8;
    jam_u->ref_u = c3_realloc(jam_u->ref_u,
                              (size_t)ncp_w * sizeof(u3s_blob_ref));
    jam_u->rcp_w = ncp_w;
  }

  c3_w idx_w = jam_u->ref_w++;
  memcpy(jam_u->ref_u[idx_w].rot_y, rot_y, 32);
  jam_u->ref_u[idx_w].len_d = byt_d;

  //  self-backref (bak_d == current bit pos) followed by slot index atom
  //
  {
    ur_bsw_t* rit_u = &(jam_u->rit_u);
    c3_d      cur_d = rit_u->bits;
    ur_bsw_back64(rit_u, (c3_y)c3_bits_chub(cur_d), cur_d);
    ur_bsw_atom64(rit_u, (c3_y)c3_bits_chub((c3_d)idx_w), (c3_d)idx_w);
  }
}

/* _cs_jam_back_atom(): encode atom or backref.
*/
static inline void
_cs_jam_back_atom(_cs_jam_back* jam_u, u3_atom a)
{
  ur_bsw_t* rit_u = &(jam_u->rit_u);
  c3_d      bak_d = _cs_jam_look(jam_u, a);
  c3_w      bak_w;

  if ( jam_u->thr_d && (c3n == u3a_is_cat(a)) ) {
    c3_d byt_d = (c3_d)u3r_met(3, a);

    if ( byt_d >= jam_u->thr_d ) {
      if ( bak_d ) {
        bak_d--;
        bak_w = c3_bits_chub(bak_d);
        if ( (byt_d >= 9) || ((c3_d)u3r_met(0, a) > bak_w) ) {
          ur_bsw_back64(rit_u, (c3_y)bak_w, bak_d);
          return;
        }
      }
      _cs_jam_thin_atom(jam_u, a, byt_d);
      return;
    }
  }

  c3_w met_w = u3r_met(0, a);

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

/* _cs_jam_back_cell(): encode cell or backref; c3y if its head and tail
**   are to follow.
*/
static inline c3_o
_cs_jam_back_cell(_cs_jam_back* jam_u, u3_noun a)
{
  ur_bsw_t* rit_u = &(jam_u->rit_u);
  c3_d      bak_d = _cs_jam_look(jam_u, a);

  if ( !bak_d ) {
    ur_bsw_cell(rit_u);
    return c3y;
  }

  bak_d--;
  ur_bsw_back64(rit_u, (c3_y)c3_bits_chub(bak_d), bak_d);
  return c3n;
}

/* _cs_jam_walk(): encode [a], preorder, with the stack of tails in the
**   scratch yard: a word for each cell whose head is under way, so never
**   more than the yard reserves (a word per cell the loom can hold, see
**   u3m_yard_size()) unless an enclosing user holds the difference.
*/
static void
_cs_jam_walk(_cs_jam_back* jam_u, u3_noun a)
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
      _cs_jam_back_atom(jam_u, a);
      if ( jam_u->err_t ) {
        u3a_yard_back(yar_u, end_i);
        return;
      }
    }
    else if ( c3y == _cs_jam_back_cell(jam_u, a) ) {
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

/* u3s_jam_xeno(): jam with off-loom buffer (re-)allocation.
*/
c3_d
u3s_jam_xeno(u3_noun a, c3_d* len_d, c3_y** byt_y)
{
  return u3s_jam_xeno_thin(a, 0, 0, 0, len_d, byt_y);
}

/* u3s_ram_xeno(): jam by pointer, with off-loom buffer (re-)allocation.
*/
c3_d
u3s_ram_xeno(u3_noun a, c3_d* len_d, c3_y** byt_y)
{
  _cs_jam_back jam_u = {0};

  jam_u.cap_w = _CS_JAM_SLOTS;
  jam_u.tab_u = c3_calloc((size_t)jam_u.cap_w * sizeof(_cs_jam_slot));
  ur_bsw_init(&jam_u.rit_u, ur_fib11, ur_fib12);

  _cs_jam_walk(&jam_u, a);

  c3_free(jam_u.tab_u);

  return ur_bsw_done(&jam_u.rit_u, len_d, byt_y);
}

#define _CS_THIN_MAGIC 0xFFu
#define _CS_THIN_VER   1u
#define _CS_THIN_HDR   6u
#define _CS_THIN_REF   40u

/* u3s_jam_xeno_thin(): jam with optional externalization for atoms >= [thr_d].
*/
c3_d
u3s_jam_xeno_thin(u3_noun        a,
                  c3_d           thr_d,
                  u3s_blob_put_f put_f,
                  void*          ctx_v,
                  c3_d*          len_d,
                  c3_y**         byt_y)
{
  _cs_jam_back jam_u = {0};

  //  a road of its own, for what its comparisons unify (see above), and
  //  nothing else: the jam takes no memory from it. no trap: a bail
  //  goes on to the road that called it (u3m_bail())
  //
  u3m_hate(0);

  jam_u.val_t = 1;
  jam_u.cap_w = _CS_JAM_SLOTS;
  jam_u.tab_u = c3_calloc((size_t)jam_u.cap_w * sizeof(_cs_jam_slot));
  if ( thr_d && put_f ) {
    jam_u.thr_d = thr_d;
    jam_u.put_f = put_f;
    jam_u.ctx_v = ctx_v;
  }
  ur_bsw_init(&jam_u.rit_u, ur_fib11, ur_fib12);

  _cs_jam_walk(&jam_u, a);

  c3_free(jam_u.tab_u);
  u3m_love(u3_nul);

  c3_d  raw_len_d = 0;
  c3_y* raw_byt_y = 0;
  c3_d  bit_d     = ur_bsw_done(&jam_u.rit_u, &raw_len_d, &raw_byt_y);

  if ( jam_u.err_t ) {
    c3_free(raw_byt_y);
    c3_free(jam_u.ref_u);
    *len_d = 0;
    *byt_y = 0;
    return 0;
  }

  if ( 0 == jam_u.ref_w ) {
    c3_free(jam_u.ref_u);
    *len_d = raw_len_d;
    *byt_y = raw_byt_y;
    return bit_d;
  }

  //  wrap with thin header: [0xFF][ver][ref_w][refs...][jam]
  //
  {
    c3_d  hdr_d = (c3_d)_CS_THIN_HDR + (c3_d)jam_u.ref_w * _CS_THIN_REF;
    c3_d  tot_d = hdr_d + raw_len_d;
    c3_y* out_y = c3_malloc((size_t)tot_d);

    out_y[0] = _CS_THIN_MAGIC;
    out_y[1] = _CS_THIN_VER;
    c3_etch_half(out_y + 2, (c3_h)jam_u.ref_w);

    for ( c3_w i_w = 0; i_w < jam_u.ref_w; i_w++ ) {
      c3_y* dst_y = out_y + _CS_THIN_HDR + (size_t)i_w * _CS_THIN_REF;
      memcpy(dst_y, jam_u.ref_u[i_w].rot_y, 32);
      c3_etch_chub(dst_y + 32, jam_u.ref_u[i_w].len_d);
    }

    memcpy(out_y + hdr_d, raw_byt_y, (size_t)raw_len_d);
    c3_free(raw_byt_y);
    c3_free(jam_u.ref_u);

    *len_d = tot_d;
    *byt_y = out_y;
    return tot_d << 3;
  }
}

/* u3s_thin_extract_refs(): parse thin-record blob manifest without cueing.
*/
c3_w
u3s_thin_extract_refs(c3_d           len_d,
                      const c3_y*    byt_y,
                      u3s_blob_ref** out_u)
{
  if ( out_u ) {
    *out_u = 0;
  }

  if (  (c3n == u3s_is_thin(len_d, byt_y))
     || (len_d <= _CS_THIN_HDR)
     || (_CS_THIN_VER != byt_y[1]) )
  {
    return 0;
  }

  c3_w cnt_w = (c3_w)c3_sift_half((c3_y*)(byt_y + 2));
  c3_d max_d = (len_d - _CS_THIN_HDR - 1ULL) / _CS_THIN_REF;

  if ( (0 == cnt_w) || ((c3_d)cnt_w > max_d) ) {
    return 0;
  }

  u3s_blob_ref* arr_u = out_u
                      ? c3_malloc((size_t)cnt_w * sizeof(u3s_blob_ref))
                      : 0;

  for ( c3_w i_w = 0; i_w < cnt_w; i_w++ ) {
    const c3_y* src_y = byt_y + _CS_THIN_HDR + (size_t)i_w * _CS_THIN_REF;
    c3_d        rlen_d = c3_sift_chub((c3_y*)(src_y + 32));
    if ( 0 == rlen_d ) {
      c3_free(arr_u);
      return 0;
    }
    if ( arr_u ) {
      memcpy(arr_u[i_w].rot_y, src_y, 32);
      arr_u[i_w].len_d = rlen_d;
    }
  }

  if ( out_u ) {
    *out_u = arr_u;
  }

  return cnt_w;
}

/* _cs_jam_slab_pour(): make room in the slab under a sink.
*/
static void
_cs_jam_slab_pour(ur_sink_t* sik_u, c3_d wan_d)
{
  u3i_slab* sab_u = sik_u->ptr;
  c3_d      fil_d = (c3_d)(sik_u->cursor - sik_u->start);
  c3_d      siz_d = (c3_d)(sik_u->end - sik_u->start);
  c3_d      ned_d = fil_d + c3_max(wan_d, (c3_d)ur_sink_min);
  c3_d      nex_d = siz_d + (siz_d >> 1);
  //  the most bytes a slab holds: its length is a word of words, and
  //  the length in bits is 64 bits
  //
  c3_d      lim_d = c3_min(c3_d_max >> 3,
                           (c3_d)c3_w_max << u3a_word_bytes_shift);

  if ( nex_d < ned_d ) {
    nex_d = ned_d;
  }

  if ( (ned_d < fil_d) || (ned_d > lim_d) ) {
    u3m_bail(c3__fail);
    return;
  }
  else if ( (nex_d < siz_d) || (nex_d > lim_d) ) {
    nex_d = lim_d;
  }

  u3i_slab_grow_bare(sab_u, 3, nex_d);

  sik_u->start  = sab_u->buf_y;
  sik_u->cursor = sik_u->start + fil_d;
  sik_u->end    = sik_u->start + ((c3_z)sab_u->len_w * u3a_word_bytes);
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
  _jam_xeno_t jam_u = {0};
  ur_sink_t   sik_u = {0};
  c3_d        bit_d, fil_d;

  //  room for the writer's first step, so a small jam never grows
  //
  u3i_slab_bare(sab_u, 3, 2 * ur_sink_min);

  sik_u.start = sik_u.cursor = sab_u->buf_y;
  sik_u.end   = sik_u.start + ((c3_z)sab_u->len_w * u3a_word_bytes);
  sik_u.pour  = _cs_jam_slab_pour;
  sik_u.ptr   = sab_u;
  sik_u.fd    = -1;

  ur_bsw_open(&jam_u.rit_u, &sik_u);
  jam_u.har_p = u3h_new();

  u3a_walk_fore(a, &jam_u, _cs_jam_xeno_atom, _cs_jam_xeno_cell);

  u3h_free(jam_u.har_p);

  bit_d = ur_bsw_shut(&jam_u.rit_u);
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

/* _cs_cue: stack frame for tracking intermediate cell results
*/
typedef struct _cs_cue {
  u3_weak hed;  //  head of a cell or u3_none
  u3_atom wid;  //  bitwidth of [hed] or 0
  u3_atom cur;  //  bit-cursor position
} _cs_cue;

/* _cs_rub: rub, TRANSFER [cur], RETAIN [a]
*/
static inline u3_noun
_cs_rub(u3_atom cur, u3_atom a)
{
  u3_noun pro = u3qe_rub(cur, a);
  u3z(cur);
  return pro;
}

/* _cs_cue_next(): advance into [a], reading next value
**                 TRANSFER [cur], RETAIN [a]
*/
static inline u3_noun
_cs_cue_next(u3a_pile*     pil_u,
             u3p(u3h_root) har_p,
             u3_atom         cur,
             u3_atom           a,
             u3_atom*        wid)
{
  while ( 1 ) {
    //  read tag bit at cur
    //
    c3_y tag_y = u3qc_cut(0, cur, 1, a);

    //  low bit unset, (1 + cur) points to an atom
    //
    //    produce atom and the width we read
    //
    if ( 0 == tag_y ) {
      u3_noun bur = _cs_rub(u3i_vint(cur), a);
      u3_noun pro = u3k(u3t(bur));

      u3h_put(har_p, cur, u3k(pro));
      *wid = u3qa_inc(u3h(bur));

      u3z(bur);
      return pro;
    }
    else {
      //  read tag bit at (1 + cur)
      //
      {
        u3_noun x = u3qa_inc(cur);
        tag_y = u3qc_cut(0, x, 1, a);
        u3z(x);
      }

      //  next bit set, (2 + cur) points to a backref
      //
      //    produce referenced value and the width we read
      //
      if ( 1 == tag_y ) {
        u3_noun bur = _cs_rub(u3ka_add(2, cur), a);
        u3_noun pro = u3x_good(u3h_get(har_p, u3t(bur)));

        *wid = u3qa_add(2, u3h(bur));

        u3z(bur);
        return pro;
      }
      //  next bit unset, (2 + cur) points to the head of a cell
      //
      //    push a head-frame onto the road stack and read the head
      //
      else {
        _cs_cue* fam_u = u3a_push(pil_u);

        //  NB: fam_u->wid unused in head-frame
        //
        fam_u->hed = u3_none;
        fam_u->cur = cur;

        cur = u3qa_add(2, cur);
        continue;
      }
    }
  }
}

u3_noun
u3s_cue(u3_atom a)
{
  //  pro:   cue'd noun product
  //  wid:   bitwidth read to produce [pro]
  //  fam_u: stack frame
  //  har_p: backreference table
  //  pil_u: stack control structure
  //
  u3_noun         pro;
  u3_atom         wid;
  _cs_cue*      fam_u;
  u3p(u3h_root) har_p = u3h_new();
  u3a_pile      pil_u;

  //  initialize stack control
  //
  u3a_pile_prep(&pil_u, sizeof(*fam_u), __alignof__(*fam_u));

  //  commence cueing at bit-position 0
  //
  pro = _cs_cue_next(&pil_u, har_p, 0, a, &wid);

  //  process cell results
  //
  if ( c3n == u3a_pile_done(&pil_u) ) {
    fam_u = u3a_peek(&pil_u);

    do {
      //  head-frame: stash [pro] and [wid]; continue into the tail
      //
      if ( u3_none == fam_u->hed ) {
        //  NB: fam_u->wid unused in head-frame
        //
        fam_u->hed = pro;
        fam_u->wid = wid;

        //  continue reading at the bit-position after [pro]
        {
          u3_noun cur = u3ka_add(2, u3qa_add(wid, fam_u->cur));
          pro = _cs_cue_next(&pil_u, har_p, cur, a, &wid);
        }

        fam_u = u3a_peek(&pil_u);
      }
      //  tail-frame: cons cell, recalculate [wid], and pop the stack
      //
      else {
        pro   = u3nc(fam_u->hed, pro);
        u3h_put(har_p, fam_u->cur, u3k(pro));
        u3z(fam_u->cur);
        wid   = u3ka_add(2, u3ka_add(wid, fam_u->wid));
        fam_u = u3a_pop(&pil_u);
      }
    } while ( c3n == u3a_pile_done(&pil_u) );
  }

  u3z(wid);
  u3h_free(har_p);

  return pro;
}

/*
**  stack frame for recording head vs tail iteration
**
**    $?  [u3_none bits=@]
**    [hed=* bits=@]
*/
typedef struct _cue_frame_s {
  u3_weak ref;
  c3_d  bit_d;
} _cue_frame_t;

typedef struct {
  const u3s_blob_ref* ref_u;
  u3_weak*            cac_u;
  c3_w                ref_w;
  c3_d                cap_d;
  c3_d                tot_d;
  u3s_blob_get_f      get_f;
  void*               ctx_v;
} _cs_thin_cue_ctx;

/* _cs_cue_thin_blob(): inflate an externalized atom slot onto the loom.
*/
static ur_cue_res_e
_cs_cue_thin_blob(ur_bsr_t*         red_u,
                  ur_dictn_t*       dic_u,
                  _cs_thin_cue_ctx* ctx_u,
                  c3_d              bit_d,
                  u3_noun*          out)
{
  ur_root_t*   rot_u = 0;
  ur_cue_tok_t idx_u;
  ur_cue_res_e res_e;

  if (  (ur_cue_good != (res_e = ur_bsr_next(red_u, &idx_u)))
     || (ur_jam_atom != idx_u.tag)
     || (62 < idx_u.len)
     || (idx_u.val >= (c3_d)ctx_u->ref_w) )
  {
    return ur_cue_back;
  }

  c3_w idx_w = (c3_w)idx_u.val;
  if ( u3_none != ctx_u->cac_u[idx_w] ) {
    *out = u3k(ctx_u->cac_u[idx_w]);
    ur_dictn_put(rot_u, dic_u, bit_d, *out);
    return ur_cue_good;
  }

  //  ponytail: inflates externalized atoms onto the loom up to [cap_d] per atom
  //  and 2*[cap_d] per event. larger payloads use blot handles instead.
  //
  const u3s_blob_ref* ref_u = &ctx_u->ref_u[idx_w];
  c3_d max_d = c3_min(c3_d_max >> 3, (c3_d)c3_w_max);
  c3_d lim_d = (ctx_u->cap_d && (ctx_u->cap_d <= (c3_d_max >> 1)))
             ? (ctx_u->cap_d << 1)
             : c3_d_max;
  if (  (0 == ref_u->len_d)
     || (ref_u->len_d > max_d)
     || (ctx_u->cap_d && (ref_u->len_d > ctx_u->cap_d))
     || (ctx_u->cap_d && (ref_u->len_d > lim_d - ctx_u->tot_d)) )
  {
    return ur_cue_meme;
  }

  if ( c3n == ctx_u->get_f(ctx_u->ctx_v, ref_u->rot_y, ref_u->len_d, 0) ) {
    return ur_cue_back;
  }

  u3i_slab sab_u;
  u3i_slab_bare(&sab_u, 3, ref_u->len_d);

  if ( c3n == ctx_u->get_f(ctx_u->ctx_v, ref_u->rot_y,
                           ref_u->len_d, sab_u.buf_y) )
  {
    u3i_slab_free(&sab_u);
    return ur_cue_back;
  }

  u3_noun atm = u3i_slab_mint_bytes(&sab_u);
  if ( (c3_d)u3r_met(3, atm) != ref_u->len_d ) {
    u3z(atm);
    return ur_cue_back;
  }

  ctx_u->tot_d += ref_u->len_d;
  ctx_u->cac_u[idx_w] = u3k(atm);
  *out = atm;
  ur_dictn_put(rot_u, dic_u, bit_d, *out);
  return ur_cue_good;
}

/* _cs_cue_xeno_next(): read next value from bitstream, dictionary off-loom.
*/
static inline ur_cue_res_e
_cs_cue_xeno_next(u3a_pile*         pil_u,
                  ur_bsr_t*         red_u,
                  ur_dictn_t*       dic_u,
                  _cs_thin_cue_ctx* ctx_u,
                  u3_noun*          out)
{
  ur_root_t* rot_u = 0;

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
        _cue_frame_t* fam_u = u3a_push(pil_u);

        fam_u->ref   = u3_none;
        fam_u->bit_d = bit_d;
        continue;
      }

      case ur_jam_back: {
        //  XX: not 63?
        if ( 62 < tok_u.len ) {
          return ur_cue_meme;
        }
        //  in thin-log mode, a self-backref (val == bit_d) names a blob slot
        //
        if ( ctx_u && (tok_u.val == bit_d) ) {
          return _cs_cue_thin_blob(red_u, dic_u, ctx_u, bit_d, out);
        }
        else {
          c3_w bak_w;

          if ( !ur_dictn_get(rot_u, dic_u, tok_u.val, &bak_w) ) {
            return ur_cue_back;
          }

          *out = u3k((u3_noun)bak_w);
          return ur_cue_good;
        }
      }

      case ur_jam_atom: {
        //  the token carries values of up to 62 bits
        //
        if ( 62 >= tok_u.len ) {
          *out = ( (u3a_word_bits-1) >= tok_u.len )
               ? (u3_noun)tok_u.val
               : u3i_chub(tok_u.val);
        }
        else {
          c3_d     len_d = tok_u.len;
          c3_d     byt_d = (len_d + 0x7) >> 3;
          u3i_slab sab_u;

          if ( c3_w_max < byt_d) {
            return ur_cue_meme;
          }
          //  read no more than the stream has: the rest is zeros,
          //  which the atom would lose anyway
          //
          else {
            c3_d red_d = c3_min(len_d, ur_bsr_left(red_u));

            u3i_slab_init(&sab_u, 3, (red_d + 0x7) >> 3);
            ur_bsr_bytes_any(red_u, red_d, sab_u.buf_y);

            if ( red_d != len_d ) {
              ur_bsr_skip_any(red_u, len_d - red_d);
            }

            *out = u3i_slab_mint_bytes(&sab_u);
          }
        }

        ur_dictn_put(rot_u, dic_u, bit_d, *out);
        return ur_cue_good;
      }
    }
  }
}

struct _u3_cue_xeno {
  ur_dictn_t dic_u;
};

/* _cs_cue_xeno(): cue on-loom from an open reader,
**                 with off-loom dictionary in handle.
*/
static u3_weak
_cs_cue_xeno_with(u3_cue_xeno* sil_u, ur_bsr_t* red_u, _cs_thin_cue_ctx* ctx_u)
{
  ur_dictn_t*  dic_u = &sil_u->dic_u;
  u3a_pile      pil_u;
  _cue_frame_t* fam_u;
  ur_cue_res_e  res_e;
  u3_noun         ref;

  //  initialize stack control
  //
  u3a_pile_prep(&pil_u, sizeof(*fam_u), __alignof__(*fam_u));

  //  advance into stream
  //
  res_e = _cs_cue_xeno_next(&pil_u, red_u, dic_u, ctx_u, &ref);

  //  process cell results
  //
  if (  (c3n == u3a_pile_done(&pil_u))
     && (ur_cue_good == res_e) )
  {
    fam_u = u3a_peek(&pil_u);

    do {
      //  f is a head-frame; stash result and read the tail from the stream
      //
      if ( u3_none == fam_u->ref ) {
        fam_u->ref = ref;
        res_e = _cs_cue_xeno_next(&pil_u, red_u, dic_u, ctx_u, &ref);
        fam_u = u3a_peek(&pil_u);
      }
      //  f is a tail-frame; pop the stack and continue
      //
      else {
        ur_root_t* rot_u = 0;

        ref   = u3nc(fam_u->ref, ref);
        ur_dictn_put(rot_u, dic_u, fam_u->bit_d, ref);
        fam_u = u3a_pop(&pil_u);
      }
    }
    while (  (c3n == u3a_pile_done(&pil_u))
          && (ur_cue_good == res_e) );
  }

  if ( ur_cue_good == res_e ) {
    return ref;
  }
  //  on failure, unwind the stack and dispose of intermediate nouns
  //
  //    NB: the first read can fail with frames pushed,
  //    so the top is looked up here
  //
  while ( c3n == u3a_pile_done(&pil_u) ) {
    fam_u = u3a_peek(&pil_u);

    if ( u3_none != fam_u->ref ) {
      u3z(fam_u->ref);
    }

    u3a_drop(&pil_u);
  }

  return u3_none;
}

static u3_weak
_cs_cue_xeno(u3_cue_xeno* sil_u, ur_bsr_t* red_u)
{
  return _cs_cue_xeno_with(sil_u, red_u, 0);
}

/* _cs_cue_xeno_bytes(): cue on-loom from bytes,
**                       with off-loom dictionary in handle.
*/
static u3_weak
_cs_cue_xeno_bytes(u3_cue_xeno* sil_u,
                   c3_d         len_d,
                   const c3_y*  byt_y)
{
  ur_bsr_t red_u;

  //  init bitstream-reader
  //
  if ( ur_cue_good != ur_bsr_init(&red_u, len_d, byt_y) ) {
    return u3_none;
  }
  //  bit-cursor (and backreferences) must fit in 62-bit direct atoms
  //
  //  XX: not 63?
  else if ( 0x7ffffffffffffffULL < len_d ) {
    return u3_none;
  }

  return _cs_cue_xeno(sil_u, &red_u);
}

/* u3s_cue_xeno_init_with(): initialize a cue_xeno handle as specified.
*/
u3_cue_xeno*
u3s_cue_xeno_init_with(c3_d pre_d, c3_d siz_d)
{
  u3_cue_xeno* sil_u;

  sil_u = c3_calloc(sizeof(*sil_u));
  ur_dictn_grow((ur_root_t*)0, &sil_u->dic_u, pre_d, siz_d);

  return sil_u;
}

/* u3s_cue_xeno_init(): initialize a cue_xeno handle.
*/
u3_cue_xeno*
u3s_cue_xeno_init(void)
{
  return u3s_cue_xeno_init_with(ur_fib10, ur_fib11);
}

/* u3s_cue_xeno_init(): cue on-loom, with off-loom dictionary in handle.
*/
u3_weak
u3s_cue_xeno_with(u3_cue_xeno* sil_u,
                  c3_d         len_d,
                  const c3_y*  byt_y)
{
  u3_weak som;

  u3_assert( &(u3H->rod_u) == u3R );

  som = _cs_cue_xeno_bytes(sil_u, len_d, byt_y);
  ur_dictn_wipe(&sil_u->dic_u);
  return som;
}

/* u3s_cue_xeno_font(): cue on-loom from a font,
**                      with off-loom dictionary in handle.
*/
u3_weak
u3s_cue_xeno_font(u3_cue_xeno* sil_u, ur_font_t* fon_u)
{
  ur_bsr_t red_u;
  u3_weak    som;

  u3_assert( &(u3H->rod_u) == u3R );

  ur_bsr_open(&red_u, fon_u);

  //  bit-cursor (and backreferences) must fit in 62-bit direct atoms,
  //  which can be said in advance only of a font that knows its length
  //
  if ( fon_u->done && ((0x7ffffffffffffffULL << 3) < ur_bsr_left(&red_u)) ) {
    return u3_none;
  }

  som = _cs_cue_xeno(sil_u, &red_u);
  ur_dictn_wipe(&sil_u->dic_u);

  //  a font that failed has served zeros for what it could not read,
  //  and the unchecked reads (an atom's bytes) took them
  //
  if ( fon_u->error && (u3_none != som) ) {
    u3z(som);
    som = u3_none;
  }

  return som;
}

/* u3s_cue_xeno_init(): dispose cue_xeno handle.
*/
void
u3s_cue_xeno_done(u3_cue_xeno* sil_u)
{
  ur_dict_free((ur_dict_t*)&sil_u->dic_u);
  c3_free(sil_u);
}

/* u3s_cue_xeno(): cue on-loom, with off-loom dictionary.
*/
u3_weak
u3s_cue_xeno(c3_d        len_d,
             const c3_y* byt_y)
{
  u3_cue_xeno* sil_u;
  u3_weak        som;

  u3_assert( &(u3H->rod_u) == u3R );

  sil_u = u3s_cue_xeno_init();
  som   = _cs_cue_xeno_bytes(sil_u, len_d, byt_y);
  u3s_cue_xeno_done(sil_u);
  return som;
}

/* u3s_cue_xeno_thin(): cue standard or thin-jam bytes onto the loom.
*/
u3_weak
u3s_cue_xeno_thin(c3_d           len_d,
                  const c3_y*    byt_y,
                  c3_d           cap_d,
                  u3s_blob_get_f get_f,
                  void*          ctx_v)
{
  if ( c3n == u3s_is_thin(len_d, byt_y) ) {
    return u3s_cue_xeno(len_d, byt_y);
  }

  if ( !get_f || (len_d <= _CS_THIN_HDR) || (_CS_THIN_VER != byt_y[1]) ) {
    return u3_none;
  }

  u3_assert( &(u3H->rod_u) == u3R );

  u3s_blob_ref* ref_u = 0;
  c3_w          ref_w = u3s_thin_extract_refs(len_d, byt_y, &ref_u);

  if ( 0 == ref_w ) {
    return u3_none;
  }

  c3_d        hdr_d = (c3_d)_CS_THIN_HDR + (c3_d)ref_w * _CS_THIN_REF;
  c3_d        jam_d = len_d - hdr_d;
  const c3_y* jam_y = byt_y + hdr_d;
  ur_bsr_t    red_u;

  if (  (ur_cue_good != ur_bsr_init(&red_u, jam_d, jam_y))
     || (0x7ffffffffffffffULL < jam_d) )
  {
    c3_free(ref_u);
    return u3_none;
  }

  u3_weak* cac_u = c3_malloc((size_t)ref_w * sizeof(u3_weak));
  for ( c3_w i_w = 0; i_w < ref_w; i_w++ ) {
    cac_u[i_w] = u3_none;
  }

  _cs_thin_cue_ctx ctx_u = {
    .ref_u = ref_u,
    .cac_u = cac_u,
    .ref_w = ref_w,
    .cap_d = cap_d,
    .tot_d = 0,
    .get_f = get_f,
    .ctx_v = ctx_v
  };

  u3_cue_xeno* sil_u = u3s_cue_xeno_init();
  u3_weak      som   = _cs_cue_xeno_with(sil_u, &red_u, &ctx_u);

  u3s_cue_xeno_done(sil_u);
  for ( c3_w i_w = 0; i_w < ref_w; i_w++ ) {
    if ( u3_none != cac_u[i_w] ) {
      u3z(cac_u[i_w]);
    }
  }
  c3_free(cac_u);
  c3_free(ref_u);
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

/* _cs_cue_get(): u3h_get wrapper handling allocation and refcounts.
*/
static inline u3_weak
_cs_cue_get(u3p(u3h_root) har_p, c3_d key_d)
{
  u3_atom key = _cs_coin_chub(key_d);
  u3_weak pro = u3h_get(har_p, key);
  u3z(key);
  return pro;
}

/* _cs_cue_put(): u3h_put wrapper handling allocation and refcounts.
*/
static inline u3_noun
_cs_cue_put(u3p(u3h_root) har_p, c3_d key_d, u3_noun val)
{
  u3_atom key = _cs_coin_chub(key_d);
  u3h_put(har_p, key, u3k(val));
  u3z(key);
  return val;
}

/* _cs_cue_bytes_next(): read next value from bitstream.
*/
static inline u3_noun
_cs_cue_bytes_next(u3a_pile*     pil_u,
                   u3p(u3h_root) har_p,
                   ur_bsr_t*     red_u)
{
  while ( 1 ) {
    c3_d         bit_d = red_u->bits;
    ur_cue_tok_t tok_u;

    _cs_cue_need(ur_bsr_next(red_u, &tok_u));

    switch ( tok_u.tag ) {
      default: u3_assert(0);

      case ur_jam_cell: {
        _cue_frame_t* fam_u = u3a_push(pil_u);

        fam_u->ref   = u3_none;
        fam_u->bit_d = bit_d;
        continue;
      }

      case ur_jam_back: {
        //  XX: not 63?
        if ( 62 < tok_u.len ) {
          return u3m_bail(c3__meme);
        }
        else {
          u3_weak bak = _cs_cue_get(har_p, tok_u.val);
          return u3x_good(bak);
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

          u3i_slab_init(&sab_u, 0, red_d);
          ur_bsr_bytes_any(red_u, red_d, sab_u.buf_y);

          if ( red_d != len_d ) {
            ur_bsr_skip_any(red_u, len_d - red_d);
          }

          vat = u3i_slab_mint_bytes(&sab_u);
        }

        return _cs_cue_put(har_p, bit_d, vat);
      }
    }
  }
}

/* u3s_cue_bytes(): cue bytes onto the loom.
*/
u3_noun
u3s_cue_bytes(c3_d len_d, const c3_y* byt_y)
{
  ur_bsr_t      red_u;
  u3a_pile      pil_u;
  _cue_frame_t* fam_u;
  u3p(u3h_root) har_p;
  u3_noun         ref;

  //  initialize stack control
  //
  u3a_pile_prep(&pil_u, sizeof(*fam_u), __alignof__(*fam_u));

  //  initialize a hash table for dereferencing backrefs
  //
  har_p = u3h_new();

  //  init bitstream-reader
  //
  _cs_cue_need(ur_bsr_init(&red_u, len_d, byt_y));

  //  bit-cursor (and backreferences) must fit in 62-bit direct atoms
  //  XX: not 63?
  if ( 0x7ffffffffffffffULL < len_d ) {
    return u3m_bail(c3__meme);
  }

  //  advance into stream
  //
  ref = _cs_cue_bytes_next(&pil_u, har_p, &red_u);

  //  process cell results
  //
  if ( c3n == u3a_pile_done(&pil_u) ) {
    fam_u = u3a_peek(&pil_u);

    do {
      //  f is a head-frame; stash result and read the tail from the stream
      //
      if ( u3_none == fam_u->ref ) {
        fam_u->ref = ref;
        ref        = _cs_cue_bytes_next(&pil_u, har_p, &red_u);
        fam_u      = u3a_peek(&pil_u);
      }
      //  f is a tail-frame; pop the stack and continue
      //
      else {
        ref   = u3nc(fam_u->ref, ref);
        _cs_cue_put(har_p, fam_u->bit_d, ref);
        fam_u = u3a_pop(&pil_u);
      }
    }
    while ( c3n == u3a_pile_done(&pil_u) );
  }

  u3h_free(har_p);

  return ref;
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
