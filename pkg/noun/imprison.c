/// @file

#include "imprison.h"

#include "jets/k.h"
#include "jets/q.h"
#include "manage.h"
#include "retrieve.h"
#include "trace.h"
#include "xtract.h"

#if defined(__x86_64__)
#include <immintrin.h>
#endif

#ifdef __IMMINTRIN_H
  #ifdef VERE64
    #define _addcarry_w _addcarry_u64
    #define _addcarry_w_ptr(p)  ((unsigned long long*)(p))
  #else
    #define _addcarry_w _addcarry_u32
    #define _addcarry_w_ptr(p)  ((unsigned int*)(p))
  #endif
#else
  #ifdef VERE64
    static inline c3_b
    _addcarry_w(c3_b car_b, c3_w a_w, c3_w b_w, c3_w* restrict c_w)
    {
      c3_q sum = (c3_q)car_b + (c3_q)a_w + (c3_q)b_w;
      *c_w = (c3_w)sum;
      return (c3_b)(sum >> 64);
    }
  #else
    static inline c3_b
    _addcarry_w(c3_b car_b, c3_w a_w, c3_w b_w, c3_w* restrict c_w)
    {
      c3_d sum_d = (c3_d)car_b + (c3_d)a_w + (c3_d)b_w;
      *c_w = (c3_w)sum_d;
      return (c3_b)(sum_d >> 32);
    }
  #endif
  #define _addcarry_w_ptr(p)  (p)
#endif

/* _ci_slab_size(): calculate slab bloq-size, checking for overflow.
*/
static c3_w
_ci_slab_size(c3_g met_g, c3_d len_d)
{
  c3_d bit_d = len_d << met_g;
  //  round up without adding to .bit_d, which can be within a word of 2^64
  //
  c3_d wor_d = (bit_d >> u3a_word_bits_log)
             + !!(bit_d & (u3a_word_bits - 1));

  //  leave room for the atom header: _ci_slab_init() and u3i_slab_grow()
  //  add it to the word count, and must not wrap to a small allocation
  //
  if (  (wor_d > (c3_d)(c3_w_max - c3_wiseof(u3a_atom)))
     || (len_d != (bit_d >> met_g)) )
  {
    return (c3_w)u3m_bail(c3__fail);
  }
  return (c3_w)wor_d;
}

/* _ci_slab_far(): initialize slab with [len_w] zero words of a file.
*/
static void
_ci_slab_far(u3i_slab* sab_u, c3_w len_w)
{
  if ( c3n == u3f_slab_open(&sab_u->_._far_u,
                            (c3_d)len_w * u3a_word_bytes) )
  {
    u3m_bail(c3__meme);
  }

  sab_u->_._vat_u = 0;
  sab_u->buf_y    = sab_u->_._far_u.buf_y;
  sab_u->len_w    = len_w;
}

/* _ci_slab_init(): initialize slab with heap allocation.
**              NB: callers must ensure [len_w] >0
*/
static void
_ci_slab_init(u3i_slab* sab_u, c3_w len_w)
{
  c3_w*     nov_w;
  u3a_atom* vat_u;

  sab_u->_._far_u.wok_u = 0;

  if ( c3_unlikely(_(u3a_far_fits((c3_d)len_w * u3a_word_bytes))) ) {
    _ci_slab_far(sab_u, len_w);
    return;
  }

  nov_w = u3a_walloc(len_w + c3_wiseof(u3a_atom));
  vat_u = (void *)nov_w;

  vat_u->use_w = 1;
  vat_u->mug_w = 0;
  vat_u->len_w = len_w;

#ifdef U3_MEMORY_DEBUG
  u3_assert( len_w );
#endif

  sab_u->_._vat_u = vat_u;
  sab_u->buf_w    = vat_u->buf_w;
  sab_u->len_w    = len_w;
}

/* _ci_slab_grow(): update slab with heap reallocation.
*/
static void
_ci_slab_grow(u3i_slab* sab_u, c3_w len_w)
{
  c3_w*     old_w = (void*)sab_u->_._vat_u;
  c3_w      pre_w = sab_u->_._vat_u->len_w;
  c3_w*     nov_w = u3a_wealloc(old_w, pre_w + c3_wiseof(u3a_atom),
                                       len_w + c3_wiseof(u3a_atom));
  u3a_atom* vat_u = (void *)nov_w;

  vat_u->len_w = len_w;

  sab_u->_._vat_u = vat_u;
  sab_u->buf_w    = vat_u->buf_w;
  sab_u->len_w    = len_w;
}

/* _ci_slab_fit(): set the slab's length to [len_w] words, with storage
**                for them. keeps the words it had, up to [len_w].
**
**   a slab is on its static word if it has no allocation, whatever
**   its length: one that was allocated stays so when it shrinks,
**   and its allocation (the atom's [len_w]) is its room to grow in.
*/
static void
_ci_slab_fit(u3i_slab* sab_u, c3_w len_w)
{
  u3a_atom* vat_u = sab_u->_._vat_u;

  //  a file: its mapping is its room to grow in
  //
  if ( sab_u->_._far_u.wok_u ) {
    if ( ((c3_d)len_w * u3a_word_bytes) > sab_u->_._far_u.len_d ) {
      if ( c3n == u3f_slab_grow(&sab_u->_._far_u,
                                (c3_d)len_w * u3a_word_bytes) )
      {
        u3m_bail(c3__meme);
      }
      sab_u->buf_y = sab_u->_._far_u.buf_y;
    }
    sab_u->len_w = len_w;
    return;
  }

  //  grown long enough to be far: move to a file
  //
  if (  c3_unlikely(_(u3a_far_fits((c3_d)len_w * u3a_word_bytes)))
     && (len_w > sab_u->len_w) )
  {
    c3_w  old_w = sab_u->len_w;
    c3_w  dat_w = sab_u->_._sat_w;
    c3_w* buf_w = vat_u ? sab_u->buf_w : &dat_w;

    _ci_slab_far(sab_u, len_w);
    memcpy(sab_u->buf_y, buf_w, (size_t)old_w * u3a_word_bytes);

    if ( vat_u ) {
      u3a_wfree(vat_u);
    }
    return;
  }

  if ( !vat_u ) {
    //  upgrade from static storage
    //
    if ( 1 < len_w ) {
      c3_w dat_w = sab_u->_._sat_w;

      _ci_slab_init(sab_u, len_w);
      sab_u->buf_w[0] = dat_w;
      return;
    }
  }
  //  reallocate
  //
  else if ( len_w > vat_u->len_w ) {
    _ci_slab_grow(sab_u, len_w);
    return;
  }

  //  XX actually shrink?
  //
  sab_u->len_w = len_w;
}

/* _ci_atom_mint(): finalize a heap-allocated atom at specified length.
*/
static u3_atom
_ci_atom_mint(u3a_atom* vat_u, c3_w len_w)
{
  c3_w* nov_w = (void*)vat_u;

  if ( 0 == len_w ) {
    u3a_wfree(nov_w);
    return (u3_atom)0;
  }
  else if ( 1 == len_w ) {
    c3_w dat_w = *vat_u->buf_w;

    if ( c3y == u3a_is_cat(dat_w) ) {
      u3a_wfree(nov_w);
      return (u3_atom)dat_w;
    }
  }

  //  try to strip a block off the end
  //
  {
    c3_w old_w = vat_u->len_w;

    if ( old_w > len_w ) {
      c3_y wiz_y = c3_wiseof(u3a_atom);
      nov_w = u3a_wtrim(nov_w, old_w + wiz_y, len_w + wiz_y);
      vat_u = (void*)nov_w;
    }
  }

  vat_u->len_w = len_w;

  return u3a_to_pug(u3a_outa(nov_w));
}

/* u3i_slab_init(): configure bloq-length slab, zero-initialize.
*/
void
u3i_slab_init(u3i_slab* sab_u, c3_g met_g, c3_d len_d)
{
  u3i_slab_bare(sab_u, met_g, len_d);

  //  a file's bytes are zeros until written
  //
  if ( !sab_u->_._far_u.wok_u ) {
    u3t_on(mal_o);
    memset(sab_u->buf_y, 0, (size_t)sab_u->len_w * u3a_word_bytes);
    u3t_off(mal_o);
  }
}

/* u3i_slab_bare(): configure bloq-length slab, uninitialized.
*/
void
u3i_slab_bare(u3i_slab* sab_u, c3_g met_g, c3_d len_d)
{
  u3t_on(mal_o);
  {
    c3_w wor_w = _ci_slab_size(met_g, len_d);

    //  if we only need one word, use the static storage in [sab_u]
    //
    if ( (0 == wor_w) || (1 == wor_w) ) {
      sab_u->_._vat_u = 0;
      sab_u->_._far_u.wok_u = 0;
      sab_u->buf_w    = &sab_u->_._sat_w;
      sab_u->len_w    = 1;
    }
    //  allocate an indirect atom
    //
    else {
      _ci_slab_init(sab_u, wor_w);
    }

#ifdef U3_MEMORY_DEBUG
    //  a writer that leaves a gap shows
    //
    memset(sab_u->buf_y, 0xa5, (size_t)sab_u->len_w * u3a_word_bytes);
#endif

    //  bits above the length asked for are zero; so is a slab of none
    //
    sab_u->buf_w[sab_u->len_w - 1] = 0;
  }
  u3t_off(mal_o);
}

/* u3i_slab_from(): configure bloq-length slab, initialize with [a].
*/
void
u3i_slab_from(u3i_slab* sab_u, u3_atom a, c3_g met_g, c3_d len_d)
{
  u3i_slab_bare(sab_u, met_g, len_d);

  //  copies [a], zero-initializes any additional space
  //
  u3r_words(0, sab_u->len_w, sab_u->buf_w, a);

  //  if necessary, mask off extra most-significant bits
  //  from most-significant word
  //
  if ( (u3a_word_bits_log > met_g) && (u3r_met(u3a_word_bits_log, a) >= sab_u->len_w) ) {
    //  NB: overflow already checked in _ci_slab_size()
    //
    c3_d bit_d = len_d << met_g;
    c3_w bit_w = bit_d & (u3a_word_bits-1);

    if ( bit_w ) {
      c3_w wor_w = bit_d >> u3a_word_bits_log;
      sab_u->buf_w[wor_w] &= ((c3_w)1 << bit_w) - 1;
    }
  }
}

/* u3i_slab_grow(): resize slab, zero-initializing new space.
*/
void
u3i_slab_grow(u3i_slab* sab_u, c3_g met_g, c3_d len_d)
{
  c3_w old_w = sab_u->len_w;

  u3t_on(mal_o);
  {
    c3_w wor_w = _ci_slab_size(met_g, len_d);
    c3_t far_t = ( 0 != sab_u->_._far_u.wok_u );
    c3_d map_d = sab_u->_._far_u.len_d;
    c3_w end_w;

    _ci_slab_fit(sab_u, wor_w);

    //  a file's new bytes are zeros already; those it had, and gave
    //  up, may not be
    //
    end_w = !sab_u->_._far_u.wok_u ? wor_w
          : !far_t                 ? old_w
          : (c3_w)c3_min((c3_d)wor_w, map_d / u3a_word_bytes);

    if ( end_w > old_w ) {
      c3_y*  buf_y = (void*)(sab_u->buf_w + old_w);
      c3_z   dif_z = end_w - old_w;
      memset(buf_y, 0, dif_z * u3a_word_bytes);
    }
  }
  u3t_off(mal_o);
}

/* u3i_slab_grow_bare(): resize slab, new space uninitialized.
*/
void
u3i_slab_grow_bare(u3i_slab* sab_u, c3_g met_g, c3_d len_d)
{
  c3_w old_w = sab_u->len_w;

  u3t_on(mal_o);
  {
    c3_w wor_w = _ci_slab_size(met_g, len_d);

    _ci_slab_fit(sab_u, wor_w);

    if ( wor_w > old_w ) {
#ifdef U3_MEMORY_DEBUG
      memset(sab_u->buf_w + old_w, 0xa5, (size_t)(wor_w - old_w) * u3a_word_bytes);
#endif

      //  bits above the length asked for are zero
      //
      sab_u->buf_w[wor_w - 1] = 0;
    }
  }
  u3t_off(mal_o);
}

/* u3i_slab_free(): dispose memory backing slab.
*/
void
u3i_slab_free(u3i_slab* sab_u)
{
  c3_w      len_w = sab_u->len_w;
  u3a_atom* vat_u = sab_u->_._vat_u;

  u3t_on(mal_o);

  if ( sab_u->_._far_u.wok_u ) {
    u3f_slab_drop(&sab_u->_._far_u);
  }
  else if ( !vat_u ) {
    u3_assert( 1 >= len_w );
  }
  else {
    c3_w* tav_w = (sab_u->buf_w - c3_wiseof(u3a_atom));
    u3_assert( tav_w == (c3_w*)vat_u );
    u3a_wfree(vat_u);
  }

  u3t_off(mal_o);
}

/* _ci_slab_mint_far(): produce atom from a slab that's a file.
*/
static u3_atom
_ci_slab_mint_far(u3i_slab* sab_u)
{
  u3f_span spa_u;
  c3_m     mug_m;

  sab_u->_._far_u.len_d = (c3_d)sab_u->len_w * u3a_word_bytes;

  if ( c3n == u3f_slab_mint(&sab_u->_._far_u, &spa_u, &mug_m) ) {
    return u3m_bail(c3__meme);
  }
  return u3i_far(&spa_u, 1, mug_m);
}

/* u3i_slab_mint(): produce atom from slab, trimming.
*/
u3_atom
u3i_slab_mint(u3i_slab* sab_u)
{
  c3_w      len_w = sab_u->len_w;
  u3a_atom* vat_u = sab_u->_._vat_u;
  u3_atom     pro;

  u3t_on(mal_o);

  if ( sab_u->_._far_u.wok_u ) {
    pro = _ci_slab_mint_far(sab_u);
  }
  else if ( !vat_u ) {
    c3_w dat_w = len_w ? *sab_u->buf_w : 0;

    u3_assert( 1 >= len_w );

    u3t_off(mal_o);
    pro = u3i_word(dat_w);
    u3t_on(mal_o);
  }
  else {
    c3_w* tav_w = (sab_u->buf_w - c3_wiseof(u3a_atom));
    u3_assert( tav_w == (c3_w*)vat_u );

    //  trim trailing zeros
    //
    while ( len_w && !(sab_u->buf_w[len_w - 1]) ) {
      len_w--;
    }

    pro = _ci_atom_mint(vat_u, len_w);
  }

  u3t_off(mal_o);

  return pro;
}

/* u3i_slab_moot(): produce atom from slab, no trimming.
*/
u3_atom
u3i_slab_moot(u3i_slab* sab_u)
{
  c3_w      len_w = sab_u->len_w;
  u3a_atom* vat_u = sab_u->_._vat_u;
  u3_atom     pro;

  u3t_on(mal_o);

  if ( sab_u->_._far_u.wok_u ) {
    pro = _ci_slab_mint_far(sab_u);
  }
  else if ( !vat_u ) {
    c3_w dat_w = len_w ? *sab_u->buf_w : 0;

    u3_assert( 1 >= len_w );

    u3t_off(mal_o);
    pro = u3i_word(dat_w);
    u3t_on(mal_o);
  }
  else {
    c3_w* tav_w = (sab_u->buf_w - c3_wiseof(u3a_atom));
    u3_assert( tav_w == (c3_w*)vat_u );

    pro = _ci_atom_mint(vat_u, len_w);
  }

  u3t_off(mal_o);

  return pro;
}

/* u3i_word(): construct u3_atom from c3_w.
*/
u3_atom
u3i_half(c3_h dat_h)
{
#ifdef VERE64
  return dat_h;
#else
  u3_atom pro;

  u3t_on(mal_o);

  if ( c3y == u3a_is_cat((c3_w)dat_h) ) {
    pro = (u3_atom)dat_h;
  }
  else {
    c3_w*     nov_w = u3a_walloc(1 + c3_wiseof(u3a_atom));
    u3a_atom* vat_u = (void *)nov_w;

    vat_u->use_w = 1;
    vat_u->mug_w = 0;
    vat_u->len_w = 1;
    vat_u->buf_w[0] = dat_h;

    pro = u3a_to_pug(u3a_outa(nov_w));
  }

  u3t_off(mal_o);

  return pro;
#endif
}

/* u3i_chub_atom(): u3i_chub() out of line.
*/
u3_atom
u3i_chub_atom(c3_d dat_d)
{
#ifndef VERE64
  if ( c3y == u3a_is_cat(dat_d) ) {
    return (u3_atom)dat_d;
  }
  else {
    c3_h dat_h[2] = {
      dat_d & 0xffffffffULL,
      dat_d >> 32
    };

    return u3i_halfs(2, dat_h);
  }
#else
  u3_atom pro;

  u3t_on(mal_o);

  if ( c3y == u3a_is_cat((c3_w)dat_d) ) {
    pro = (u3_atom)dat_d;
  }
  else {
    c3_w*     nov_w = u3a_walloc(1 + c3_wiseof(u3a_atom));
    u3a_atom* vat_u = (void *)nov_w;

    vat_u->use_w = 1;
    vat_u->mug_w = 0;
    vat_u->len_w = 1;
    vat_u->buf_w[0] = dat_d;

    pro = u3a_to_pug(u3a_outa(nov_w));
  }

  u3t_off(mal_o);

  return pro;
#endif
}

/* u3i_far(): the atom of the [num_w] spans at [spa_u]: far, or in the
**   loom if it's too short to be.
*/
u3_atom
u3i_far(u3f_span* spa_u, c3_w num_w, c3_m mug_m)
{
  c3_d len_d = u3f_size(spa_u, num_w);

  if ( !len_d ) {
    return 0;
  }
  if ( !(num_w = u3f_cat(spa_u, num_w)) ) {
    return u3m_bail(c3__meme);
  }

  if ( c3n == u3a_far_fits(len_d) ) {
    u3i_slab sab_u;
    c3_d     min_d = u3f_Min_d;

    //  the slab is in the loom whatever its length
    //
    u3f_Min_d = 0;
    u3i_slab_init(&sab_u, 3, len_d);
    u3f_Min_d = min_d;

    if ( c3n == u3f_read(spa_u, num_w, 0, len_d, sab_u.buf_y) ) {
      u3i_slab_free(&sab_u);
      return u3m_bail(c3__fail);
    }
    return u3i_slab_mint(&sab_u);
  }

  return u3a_far_make(spa_u, num_w, mug_m);
}

/* _ci_far_of(): where [a]'s bytes are, if it's a far atom.
*/
static inline u3a_far*
_ci_far_of(u3_atom a)
{
  if ( c3y == u3a_is_pug(a) ) {
    u3a_atom* vat_u = u3a_to_ptr(a);

    if ( u3a_atom_far(vat_u) ) {
      return u3a_far_of(vat_u);
    }
  }
  return 0;
}

/* u3i_far_cut(): [len_d] bytes at [off_d] of the far atom [a].
*/
u3_atom
u3i_far_cut(u3_atom a, c3_d off_d, c3_d len_d)
{
  u3a_far* far_u = _ci_far_of(a);
  u3f_span spa_u[u3f_span_max];
  c3_w     num_w;

  u3_assert( far_u );

  if ( !len_d || (off_d >= far_u->len_d) ) {
    return 0;
  }

  len_d = c3_min(len_d, far_u->len_d - off_d);
  num_w = u3f_cut(far_u->spa_u, (c3_w)far_u->num_d, off_d, len_d, spa_u);

  return u3i_far(spa_u, num_w, 0);
}

/* u3i_bond_init(): begin.
*/
void
u3i_bond_init(u3i_bond* bon_u)
{
  memset(bon_u, 0, sizeof(*bon_u));
}

/* _ci_bond_room(): room for [num_w] more spans.
*/
static void
_ci_bond_room(u3i_bond* bon_u, c3_w num_w)
{
  if ( (bon_u->num_w + num_w) > bon_u->cap_w ) {
    c3_w      cap_w = c3_max(2 * bon_u->cap_w, bon_u->num_w + num_w + 16);
    u3f_span* spa_u = u3a_malloc(cap_w * sizeof(*spa_u));

    if ( bon_u->spa_u ) {
      memcpy(spa_u, bon_u->spa_u, bon_u->num_w * sizeof(*spa_u));
      u3a_free(bon_u->spa_u);
    }
    bon_u->spa_u = spa_u;
    bon_u->cap_w = cap_w;
  }
}

/* _ci_bond_zero(): next, [len_d] zeros.
*/
static void
_ci_bond_zero(u3i_bond* bon_u, c3_d len_d)
{
  if ( len_d ) {
    _ci_bond_room(bon_u, 1);
    memset(&bon_u->spa_u[bon_u->num_w], 0, sizeof(u3f_span));
    bon_u->spa_u[bon_u->num_w++].len_d = len_d;
  }
}

/* _ci_bond_flush(): the pending bytes of loom atoms are a piece.
*/
static void
_ci_bond_flush(u3i_bond* bon_u)
{
  if ( bon_u->por_u ) {
    u3f_pour* por_u = bon_u->por_u;
    c3_d      por_d = bon_u->por_d;
    u3f_span  spa_u;
    c3_m      mug_m;

    bon_u->por_u = 0;
    bon_u->por_d = 0;

    if ( c3n == u3f_pour_mint(por_u, &spa_u, &mug_m) ) {
      u3m_bail(c3__meme);
    }

    //  the file doesn't end in zeros; the piece may
    //
    if ( spa_u.len_d ) {
      _ci_bond_room(bon_u, 1);
      bon_u->spa_u[bon_u->num_w++] = spa_u;
    }
    _ci_bond_zero(bon_u, por_d - spa_u.len_d);
  }
}

/* u3i_bond_atom(): next, [len_d] bytes at [off_d] of [a].
*/
void
u3i_bond_atom(u3i_bond* bon_u, u3_atom a, c3_d off_d, c3_d len_d)
{
  u3a_far* far_u = _ci_far_of(a);

  if ( !len_d ) {
    return;
  }

  if ( far_u ) {
    c3_d hav_d = 0;

    _ci_bond_flush(bon_u);

    if ( off_d < far_u->len_d ) {
      c3_w num_w;

      _ci_bond_room(bon_u, (c3_w)far_u->num_d);
      num_w = u3f_cut(far_u->spa_u, (c3_w)far_u->num_d, off_d,
                      c3_min(len_d, far_u->len_d - off_d),
                      &bon_u->spa_u[bon_u->num_w]);
      hav_d = u3f_size(&bon_u->spa_u[bon_u->num_w], num_w);
      bon_u->num_w += num_w;
    }
    _ci_bond_zero(bon_u, len_d - hav_d);
  }
  else {
    c3_d met_d = u3r_met_d(3, a);
    c3_d hav_d = ( off_d < met_d ) ? c3_min(len_d, met_d - off_d) : 0;
    c3_y buf_y[1 << 14];

    if ( !bon_u->por_u && !(bon_u->por_u = u3f_pour_open()) ) {
      u3m_bail(c3__meme);
    }

    bon_u->por_d += len_d;

    while ( hav_d ) {
      c3_d now_d = c3_min(hav_d, sizeof(buf_y));

      u3r_bytes((c3_w)off_d, (c3_w)now_d, buf_y, a);

      if ( c3n == u3f_pour_add(bon_u->por_u, buf_y, now_d) ) {
        u3m_bail(c3__meme);
      }
      off_d += now_d;
      hav_d -= now_d;
      len_d -= now_d;
    }

    //  zeros past the atom's end
    //
    if ( len_d ) {
      u3f_span zer_u;

      memset(&zer_u, 0, sizeof(zer_u));
      zer_u.len_d = len_d;

      if ( c3n == u3f_pour_span(bon_u->por_u, &zer_u) ) {
        u3m_bail(c3__meme);
      }
    }
  }
}

/* u3i_bond_free(): give the pieces up.
*/
void
u3i_bond_free(u3i_bond* bon_u)
{
  if ( bon_u->por_u ) {
    u3f_pour_drop(bon_u->por_u);
  }
  if ( bon_u->spa_u ) {
    u3a_free(bon_u->spa_u);
  }
  memset(bon_u, 0, sizeof(*bon_u));
}

/* u3i_bond_mint(): the atom of the pieces; ends [bon_u].
*/
u3_atom
u3i_bond_mint(u3i_bond* bon_u)
{
  u3_atom pro;
  c3_w    num_w;

  _ci_bond_flush(bon_u);

  if ( !bon_u->num_w ) {
    u3i_bond_free(bon_u);
    return 0;
  }

  if ( !(num_w = u3f_cat(bon_u->spa_u, bon_u->num_w)) ) {
    u3i_bond_free(bon_u);
    return u3m_bail(c3__meme);
  }

  //  an atom doesn't end in zeros
  //
  {
    u3f_span spa_u[u3f_span_max];
    c3_d     len_d = u3f_size(bon_u->spa_u, num_w);

    num_w = u3f_cut(bon_u->spa_u, num_w, 0, len_d, spa_u);
    u3i_bond_free(bon_u);
    pro = u3i_far(spa_u, num_w, 0);
  }
  return pro;
}

/* u3i_pour(): the atom of a pour, which it ends.
*/
u3_atom
u3i_pour(u3f_pour* por_u)
{
  u3f_span spa_u;
  c3_m     mug_m;

  if ( c3n == u3f_pour_mint(por_u, &spa_u, &mug_m) ) {
    return u3m_bail(c3__meme);
  }
  if ( !spa_u.len_d ) {
    return 0;
  }
  return u3i_far(&spa_u, 1, mug_m);
}

/* u3i_bytes(): Copy [a] bytes from [b] to an LSB first atom.
*/
u3_atom
u3i_bytes(c3_w        a_w,
          const c3_y* b_y)
{
  //  strip trailing zeroes.
  //
  while ( a_w && !b_y[a_w - 1] ) {
    a_w--;
  }

  if ( !a_w ) {
    return (u3_atom)0;
  }
  else if ( c3_unlikely(_(u3a_far_fits(a_w))) ) {
    u3f_pour* por_u = u3f_pour_open();

    if ( !por_u || (c3n == u3f_pour_add(por_u, b_y, a_w)) ) {
      if ( por_u ) u3f_pour_drop(por_u);
      return u3m_bail(c3__meme);
    }
    return u3i_pour(por_u);
  }
  else {
    u3i_slab sab_u;

    u3i_slab_bare(&sab_u, 3, a_w);

    u3t_on(mal_o);
    {
      //  zero-initialize last word
      //
      sab_u.buf_w[sab_u.len_w - 1] = 0;
      memcpy(sab_u.buf_y, b_y, a_w);
    }
    u3t_off(mal_o);

    return u3i_slab_moot_bytes(&sab_u);
  }
}

/* u3i_words(): Copy [a] words from [b] into an atom.
*/
u3_atom
u3i_halfs(c3_w        a_w,
          const c3_h* b_h)
{
  //  strip trailing zeroes.
  //
  while ( a_w && !b_h[a_w - 1] ) {
    a_w--;
  }

  if ( !a_w ) {
    return (u3_atom)0;
  }
  else if ( 1 == a_w ) {
    return u3i_half(b_h[0]);
  }
  else {
    u3i_slab sab_u;
    u3i_slab_bare(&sab_u, 5, a_w);

    u3t_on(mal_o);
    memcpy(sab_u.buf_w, b_h, (size_t)4 * a_w);
    u3t_off(mal_o);

    return u3i_slab_moot(&sab_u);
  }
}

/* u3i_chubs(): Copy [a] chubs from [b] into an atom.
*/
u3_atom
u3i_chubs(c3_w        a_w,
          const c3_d* b_d)
{
  //  strip trailing zeroes.
  //
  while ( a_w && !b_d[a_w - 1] ) {
    a_w--;
  }

  if ( !a_w ) {
    return (u3_atom)0;
  }
  else if ( 1 == a_w ) {
    return u3i_chub(b_d[0]);
  }
  else {
    u3i_slab sab_u;
    u3i_slab_bare(&sab_u, 6, a_w);

    u3t_on(mal_o);
#ifndef VERE64
// XX: why exactly different?
    {
      c3_h* buf_h = (c3_h*)sab_u.buf_w;
      c3_h    i_h;
      c3_d    i_d;

      for ( i_h = 0; i_h < a_w; i_h++ ) {
        i_d = b_d[i_h];
        *buf_h++ = i_d & 0xffffffffULL;
        *buf_h++ = i_d >> 32;
      }
    }
#else
    memcpy(sab_u.buf_w, b_d, (size_t)8 * a_w);
#endif
    u3t_off(mal_o);

    return u3i_slab_mint(&sab_u);
  }
}

u3_atom
u3i_words(c3_w        a_w,
          const c3_w* b_w) {
  return
#ifndef VERE64
    u3i_halfs(a_w, b_w);
#else
    u3i_chubs(a_w, b_w);
#endif
}

/* u3i_mp(): Copy the GMP integer [a] into an atom, and clear it.
*/
u3_atom
u3i_mp(mpz_t a_mp)
{
  size_t   siz_i = mpz_sizeinbase(a_mp, 2);
  u3i_slab sab_u;
  u3i_slab_init(&sab_u, 0, siz_i);

  mpz_export(sab_u.buf_w, 0, -1, sizeof(c3_w), 0, 0, a_mp);
  mpz_clear(a_mp);

  //  per the mpz_export() docs:
  //
  //    > If op is non-zero then the most significant word produced
  //    >  will be non-zero.
  //
  return u3i_slab_moot(&sab_u);
}

/* u3i_vint(): increment [a].
*/
u3_atom
u3i_vint_imp(u3_noun a)
{
  u3_assert(u3_none != a);

  if ( c3_unlikely(_(u3a_is_cat(a))) ) {
    return ( c3_unlikely(a == u3a_direct_max) ) ? u3i_word(a + 1) : (a + 1);
  }
  else if ( c3_unlikely(_(u3a_is_cell(a))) ) {
    return u3m_bail(c3__exit);
  }
  else {
    u3i_slab sab_u;
    u3i_slab_init(&sab_u, 0, u3r_met(0, a) + 1);

    u3r_peek        pug_v;
    const u3r_peek* pug_u = u3r_look(&pug_v, u3a_to_ptr(a));

    c3_w i_w = 0;
    c3_b car_b = 1;
    const c3_w *a_buf_w = pug_u->buf_w;
    c3_w *b_buf_w = sab_u.buf_w;

    for (; i_w < pug_u->len_w && car_b; i_w++) {
      car_b = _addcarry_w(car_b, a_buf_w[i_w], 0, _addcarry_w_ptr(&b_buf_w[i_w]));
    }

    if (car_b) {
      b_buf_w[pug_u->len_w] = 1;
    }
    else {
      memcpy(&b_buf_w[i_w], &a_buf_w[i_w], (pug_u->len_w - i_w) * sizeof(c3_w));
    }

    u3z(a);
    return u3i_slab_mint(&sab_u);
  }
}

/* _ci_defcons_cold(): out of line, for when the cell cache of the road
**   has no cell to give (u3a_celloc_try()).
*/
static __attribute__((noinline)) u3_cell
_ci_defcons_cold(u3_noun** hed, u3_noun** tel)
{
  c3_w*     nov_w = u3a_celloc_cold();
  u3a_cell* nov_u = (void *)nov_w;

  nov_u->use_w = 1;
  nov_u->mug_w = 0;

#ifdef U3_MEMORY_DEBUG
  nov_u->hed = u3_none;
  nov_u->tel = u3_none;
#endif

  *hed = &nov_u->hed;
  *tel = &nov_u->tel;

  return u3a_to_pom(u3a_outa(nov_w));
}

/* u3i_cell_cold(): u3i_cell() out of line: the home road, an empty
**                  cell cache, the profiling build.
*/
u3_noun
u3i_cell_cold(u3_noun a, u3_noun b)
{
  u3_noun pro;

  u3t_on(mal_o);
  {
    c3_w*     nov_w = u3a_celloc_cold();
    u3a_cell* nov_u = (void *)nov_w;

    nov_u->use_w = 1;
    nov_u->mug_w = 0;
    nov_u->hed = a;
    nov_u->tel = b;

    pro = u3a_to_pom(u3a_outa(nov_w));
  }
  u3t_off(mal_o);

  return pro;
}

/* u3i_defcons(): allocate cell for deferred construction.
**            NB: [hed] and [tel] pointers MUST be filled.
*/
u3_cell
u3i_defcons(u3_noun** hed, u3_noun** tel)
{
  u3_noun pro;

  u3t_on(mal_o);
  {
    u3a_cell* nov_u = (void *)u3a_celloc_try();

    if ( c3_unlikely(!nov_u) ) {
      pro = _ci_defcons_cold(hed, tel);
    }
    else {
      nov_u->use_w = 1;
      nov_u->mug_w = 0;

#ifdef U3_MEMORY_DEBUG
      nov_u->hed = u3_none;
      nov_u->tel = u3_none;
#endif

      *hed = &nov_u->hed;
      *tel = &nov_u->tel;

      pro = u3a_to_pom(u3a_outa(nov_u));
    }
  }
  u3t_off(mal_o);

  return pro;
}

/* u3i_trel(): Produce the triple `[a b c]`.
*/
u3_noun
u3i_trel(u3_noun a, u3_noun b, u3_noun c)
{
  return u3i_cell(a, u3i_cell(b, c));
}

/* u3i_qual(): Produce the cell `[a b c d]`.
*/
u3_noun
u3i_qual(u3_noun a, u3_noun b, u3_noun c, u3_noun d)
{
  return u3i_cell(a, u3i_trel(b, c, d));
}

/* u3i_string(): Produce an LSB-first atom from the C string [a].
*/
u3_atom
u3i_string(const c3_c* a_c)
{
  return u3i_bytes(strlen(a_c), (c3_y *)a_c);
}

/* u3i_tape(): from a C string, to a list of bytes.
*/
u3_noun
u3i_tape(const c3_c* txt_c)
{
  if ( !*txt_c ) {
    return u3_nul;
  } else return u3i_cell(*txt_c, u3i_tape(txt_c + 1));
}

/* u3i_list(): build a list
*/
u3_noun
u3i_vlist(u3_noun* som, c3_z len_z)
{
  u3_noun lit = u3_nul;

  while ( len_z-- ) {
    lit = u3nc(som[len_z], lit);
  }

  return lit;
}

/* u3i_edit():
**
**   Mutate `big` at axis `axe` with new value `som`.
**   `axe` is RETAINED.
*/
u3_noun
u3i_edit(u3_noun big, u3_noun axe, u3_noun som)
{
  u3_noun  pro;
  u3_noun* out = &pro;

  switch ( axe ) {
    case 0: return u3m_bail(c3__exit);
    case 1: break;

    default: {
      c3_w        dep_w = u3r_met(0, u3x_atom(axe)) - 2;
      const c3_w* axe_w = ( c3y == u3a_is_cat(axe) )
                        ? &axe
                        : (const c3_w*)(const void*)
                          u3r_bytes_peek(u3a_to_ptr(axe));

      do {
        u3a_cell*  big_u = u3a_to_ptr(big);
        u3_noun*     old = (u3_noun*)&(big_u->hed);
        const c3_y bit_y =
          1 & ( axe_w[dep_w >> u3a_word_bits_log] >> 
                (dep_w & (u3a_word_bits - 1)) );

        if ( c3n == u3a_is_cell(big) ) {
          return u3m_bail(c3__exit);
        }
        else if ( c3y == u3a_is_mutable(u3R, big) ) {
          *out = big;
          out  = &(old[bit_y]);
          big  = *out;
          big_u->mug_w = 0;
        }
        else  {
          u3_noun  luz = big;
          u3_noun* new[2];

          *out = u3i_defcons(&new[0], &new[1]);
          out  = new[bit_y];
          big  = u3k(old[bit_y]);
          *(new[!bit_y]) = u3k(old[!bit_y]);

          u3z(luz);
        }
      }
      while ( dep_w-- );
    }
  }

  u3z(big);
  *out = som;
  return pro;
}

/* u3i_molt():
**
**   Mutate `som` with a list of axis, noun pairs.
**   Axes must be cats (31 bit).
*/

  static c3_w
  _molt_cut(c3_w       len_w,
            u3i_molt_pair* pms_m)
  {
    c3_w i_w, cut_t, cut_w;

    cut_t = 0;
    cut_w = 0;
    for ( i_w = 0; i_w < len_w; i_w++ ) {
      c3_w axe_w = pms_m[i_w].axe_w;

      if ( (cut_t == 0) && (3 == u3x_cap(axe_w)) ) {
        cut_t = 1;
        cut_w = i_w;
      }
      pms_m[i_w].axe_w = u3x_mas(axe_w);
    }
    return cut_t ? cut_w : i_w;
  }

  static u3_noun                    //  transfer
  _molt_apply(u3_noun    som,       //  retain
              c3_w       len_w,
              u3i_molt_pair* pms_m)     //  transfer
  {
    if ( len_w == 0 ) {
      return u3k(som);
    }
    else if ( (len_w == 1) && (1 == pms_m[0].axe_w) ) {
      return pms_m[0].som;
    }
    else {
      c3_w cut_w = _molt_cut(len_w, pms_m);

      if ( c3n == u3a_is_cell(som) ) {
        return u3m_bail(c3__exit);
      }
      else {
        return u3i_cell
           (_molt_apply(u3a_h(som), cut_w, pms_m),
            _molt_apply(u3a_t(som), (len_w - cut_w), (pms_m + cut_w)));
      }
    }
  }

u3_noun
u3i_vmolt(u3_noun som, u3i_molt_pair pairs[], c3_z len_z)
{
  u3_assert(len_z < c3_w_max);
  u3_noun pro = _molt_apply(som, (c3_w)len_z, pairs);
  u3z(som);
  return pro;
}
