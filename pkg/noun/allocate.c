/// @file

#include "c3/defs.h"
#include "allocate.h"

#include "crib.h"
#include "events.h"
#include "hashtable.h"
#include "log.h"
#include "manage.h"
#include "options.h"
#include "retrieve.h"
#include "trace.h"
#include "vortex.h"

#include "palloc.c"

u3_road* u3a_Road;
u3a_mark u3a_Mark;

//  home-road hashcons membership (see u3m_sole_home())
//
c3_w* u3a_Sole_w;
u3a_gack u3a_Gack;
u3a_hunk_dose u3a_Hunk[u3a_crag_no];

#ifdef U3_MEMORY_DEBUG
c3_w u3_Code;
#endif

c3_w u3a_to_pug(c3_w off);
c3_w u3a_to_pom(c3_w off);

void
u3a_tell(u3_post cap_p);
void
u3a_drop(const u3a_pile* pil_u);
void*
u3a_peek(const u3a_pile* pil_u);
void*
u3a_pop(const u3a_pile* pil_u);
void*
u3a_push(const u3a_pile* pil_u);
c3_o
u3a_pile_done(const u3a_pile* pil_u);

void*
u3a_into_fn(u3_post som_p)
{
  return u3a_into(som_p);
}

u3_post
u3a_outa_fn(void* som_v)
{
  return u3a_outa(som_v);
}

u3_post
u3a_to_off_fn(u3_noun som)
{
  return u3a_to_off(som);
}

u3a_noun*
u3a_to_ptr_fn(u3_noun som)
{
  return u3a_to_ptr(som);
}

u3_noun
u3a_head(u3_noun som)
{
  return u3h(som);
}

u3_noun
u3a_tail(u3_noun som)
{
  return u3t(som);
}

void
u3a_post_info(u3_post som_p)
{
  _post_status(som_p);
}

void
u3a_init_once(void)
{
  _init_once();
}

void
u3a_init_heap(void)
{
  _init_heap();
}

void
u3a_drop_heap(u3_post cap_p, u3_post ear_p)
{
#ifdef ASAN_ENABLED
  if ( cap_p > ear_p ) {  // in north, drop inner south
    _drop(ear_p, cap_p - ear_p);
  }
  else {                  // in south, drop inner north
    _drop(cap_p, ear_p - cap_p);
  }
#else
  (void)cap_p;
  (void)ear_p;
#endif
}

static void _ca_far_tally_reset(c3_t);

void
u3a_mark_init(void)
{
  c3_w bit_w = (u3R->hep.len_w + (u3a_word_bits-1)) >> u3a_word_bits_log;

  _ca_far_tally_reset(1);

  u3a_Mark.bit_w = c3_calloc(sizeof(c3_w) * bit_w);
  u3a_Mark.siz_w = u3R->hep.siz_w * 2;
  u3a_Mark.len_w = u3R->hep.len_w;
  u3a_Mark.buf_w = c3_calloc(sizeof(c3_w) * u3a_Mark.siz_w);

  memset(u3a_Mark.wee_w, 0, sizeof(c3_w) * u3a_crag_no);
}

void
u3a_mark_done(void)
{
  c3_free(u3a_Mark.bit_w);
  c3_free(u3a_Mark.buf_w);
  memset(&u3a_Mark, 0, sizeof(u3a_Mark));
}

void*
u3a_mark_alloc(c3_w len_w) // words
{
  void* ptr_v;

  if ( len_w > (u3a_Mark.siz_w - u3a_Mark.len_w) ) {
    u3a_Mark.siz_w += c3_max(u3a_Mark.len_w, len_w);
    u3a_Mark.buf_w  = c3_realloc(u3a_Mark.buf_w, sizeof(c3_w) * u3a_Mark.siz_w);
  }

  ptr_v = &(u3a_Mark.buf_w[u3a_Mark.len_w]);
  u3a_Mark.len_w += len_w;

  return ptr_v;
}

void
u3a_pack_init(void)
{
  u3_assert( !u3a_Gack.siz_w );
  c3_w bit_w = (u3R->hep.len_w + (u3a_word_bits-1)) >> u3a_word_bits_log;
  u3a_Gack.bit_w = c3_calloc(sizeof(c3_w) * bit_w);
  u3a_Gack.pap_w = c3_calloc(sizeof(c3_w) * bit_w);
  u3a_Gack.pum_w = c3_calloc(sizeof(c3_w) * bit_w);

  u3a_Gack.siz_w = u3R->hep.siz_w * 2;
  u3a_Gack.len_w = u3R->hep.len_w;
  u3a_Gack.buf_w = c3_calloc(sizeof(c3_w) * u3a_Gack.siz_w);
}

void*
u3a_pack_alloc(c3_w len_w) // words
{
  void* ptr_v;

  if ( len_w > (u3a_Gack.siz_w - u3a_Gack.len_w) ) {
    u3a_Gack.siz_w += c3_max(u3a_Gack.len_w, len_w);
    u3a_Gack.buf_w  = c3_realloc(u3a_Gack.buf_w, sizeof(c3_w) * u3a_Gack.siz_w);
  }

  ptr_v = &(u3a_Gack.buf_w[u3a_Gack.len_w]);
  u3a_Gack.len_w += len_w;

  return ptr_v;
}

void
u3a_pack_done(void)
{
  c3_free(u3a_Gack.pap_w);
  c3_free(u3a_Gack.pum_w);
  c3_free(u3a_Gack.buf_w);
  memset(&u3a_Gack, 0, sizeof(u3a_Gack));
}

/* _ca_reclaim_half(): reclaim from memoization cache.
*/
static void
_ca_reclaim_half(void)
{
  //  XX u3l_log avoid here, as it can
  //  cause problems when handling errors

  if ( (0 == u3R->cax.har_p) ||
       (0 == u3to(u3h_root, u3R->cax.har_p)->use_w) )
  {
    fprintf(stderr, "allocate: reclaim: memo cache: empty\r\n");
    u3m_bail(c3__meme);
  }

#if 1
  // XX should this be PRIc3_ws or PRIc3_w?
  fprintf(stderr, "allocate: reclaim: half of %"PRIc3_w" entries\r\n",
          u3to(u3h_root, u3R->cax.har_p)->use_w);

  u3h_trim_to(u3R->cax.har_p, u3to(u3h_root, u3R->cax.har_p)->use_w / 2);
#else
  /*  brutal and guaranteed effective
  */
  u3h_free(u3R->cax.har_p);
  u3R->cax.har_p = u3h_new();
#endif
}

/* sand zones.
**
**   a noun is senior to a road when it lies outside the road's memory,
**   and a senior noun is not counted, not freed and not edited in
**   place, by every path of the runtime.  an inner road can therefore
**   allocate without counting, by allocating outside [rut, hat): when a
**   road is made, the first u3C.san_w megabytes of its heap are set
**   aside as its sand zone, and its rut and hat start past them.  cells
**   and small blocks are taken from the zone by moving a pointer
**   (san_p); they are senior to the road that made them from the moment
**   they exist, and nothing in the zone is freed before the road ends,
**   when the product is copied out as it always is.
**
**   blocks of u3a_sand_big words or more are not sand: large atoms are
**   worth editing and resizing in place, and worth freeing.  they go to
**   the counted heap, past the zone, which gets its page directory and
**   its cell cache when the first of them is allocated, as on any inner
**   road (_extend_heap()).  the cache is empty while the zone has room
**   (_init_cells()), so cells go on coming from the zone.  a counted
**   block that a cell of the zone refers to is not freed before the
**   road ends, since the cell never lets go of it, so the words of such
**   blocks allocated while the zone has room are added up (big_w), and
**   past the size of the zone the zone is declared full.  when the zone
**   is full, everything is counted, as on a road without one.  a road
**   that allocates less than the zone never counts a cell; one that
**   allocates more keeps at most twice the zone beyond what it kept
**   before.
**
**   what is senior by its address is still the road's own to write
**   where that is safe: u3a_wed() unifies nouns of a road's sand, since
**   nothing there is counted or freed, and u3m_dedup() writes its cells.
**
**   the home road has no zone: its nouns outlive the event.  nor has
**   any road under u3o_debug_ram: the leak check marks through counted
**   nouns and sweeps the counted heap.
*/

/* _ca_counted(): [som_p] is in the counted heap of u3R.
*/
static inline c3_t
_ca_counted(u3_post som_p)
{
  return ( c3y == u3a_is_north(u3R) )
       ? ((som_p >= u3R->rut_p) && (som_p < u3R->hat_p))
       : ((som_p >= u3R->hat_p) && (som_p < u3R->rut_p));
}

/* _ca_slot_on(): [sot] is a slot in [rod_u]'s heap, or in its sand: a
**   sand slot owns a count too. the offset stays wide, so a slot off
**   the loom is never on a road.
*/
static inline c3_t
_ca_slot_on(u3a_road* rod_u, u3_noun* sot)
{
  c3_d    off_d = (c3_d)u3a_outa(sot);
  u3_post rut_p = ( rod_u->how.fag_w & u3a_flag_zone )
                ? rod_u->bas_p
                : rod_u->rut_p;

  return ( c3y == u3a_is_north(rod_u) )
         ? ((off_d >= rut_p) && (off_d < rod_u->hat_p))
         : ((off_d >= rod_u->hat_p) && (off_d < rut_p));
}

/* _ca_normal_or_sand(): [som_p] is either counted or sand part of u3R
*/
static inline c3_t
_ca_normal_or_sand(u3_post som_p)
{
  return _ca_slot_on(u3R, u3a_into(som_p));
}

/* u3a_sand_open(): set aside the sand zone of u3R, a road just leapt to
**                  (never the home road), before anything is allocated
**                  on it.
*/
void
u3a_sand_open(void)
{
  u3a_road* rod_u = u3R;

  if ( !u3C.san_w || (u3C.wag_h & u3o_debug_ram) ) {
    return;
  }

  //  Deeply nested roads run out of memory much faster with sand zones
  //
  {
    c3_w dep_w = 0;
    for ( u3a_road* r_u = rod_u;
          r_u->par_p && dep_w <= 10;
          r_u = u3to(u3a_road, r_u->par_p) )
    {
      dep_w++;
    }
    if ( dep_w > 10 ) {
      u3e_Meter.sno_d[0]++;
      return;
    }
  }

  u3_assert( rod_u->par_p && (rod_u->hat_p == rod_u->rut_p) );

  {
    c3_w fre_w = u3a_full(rod_u);
    c3_d san_d = (c3_d)u3C.san_w << (20 - u3a_word_bytes_shift);
    c3_w san_w = (c3_w)c3_min(san_d, (c3_d)(fre_w / 2));

    san_w &= ~(((c3_w)1 << u3a_page) - 1);

    if ( !san_w ) {
      u3e_Meter.sno_d[1]++;
      return;
    }

    u3e_Meter.sop_d++;
    rod_u->bas_p = rod_u->san_p = rod_u->rut_p;

    //  the zone is read by the heap's direction, which is set here: the
    //  rest of the heap (its page directory, the cell cache) is made by
    //  the road's first counted allocation (_extend_heap())
    //
    if ( c3y == u3a_is_north(rod_u) ) {
      rod_u->rut_p += san_w;
      rod_u->hep.dir_ws = 1;
      rod_u->hep.off_ws = 0;
    }
    else {
      rod_u->rut_p -= san_w;
      rod_u->hep.dir_ws = -1;
      rod_u->hep.off_ws = -1;
    }
    rod_u->hat_p = rod_u->rut_p;
    rod_u->how.fag_w |= u3a_flag_sand;
  }
}

/* _ca_sand_fill(): mark the sand zone of [rod_u] full, [why_w] (see
**   u3e_meter's sfl_d) saying why.
*/
static void
_ca_sand_fill(u3a_road* rod_u, c3_w why_w)
{
  rod_u->how.fag_w = (rod_u->how.fag_w & ~u3a_flag_sand) | u3a_flag_froz;
  u3e_Meter.sfl_d[why_w]++;
}

/* _ca_bump(): [len_w] words of the sand zone of u3R; or 0, with the
**             zone marked full, if it has no room for them.
*/
static void*
_ca_bump(c3_w len_w)
{
  u3a_road* rod_u = u3R;
  u3_post   pot_p;

  len_w = (len_w + u3a_minimum - 1) & ~(u3a_minimum - 1);

  if ( rod_u->hep.dir_ws > 0 ) {
    pot_p = rod_u->san_p;

    if ( len_w > (rod_u->rut_p - pot_p) ) {
      _ca_sand_fill(rod_u, 0);
      return 0;
    }
    rod_u->san_p = pot_p + len_w;
  }
  else {
    if ( len_w > (rod_u->san_p - rod_u->rut_p) ) {
      _ca_sand_fill(rod_u, 0);
      return 0;
    }
    pot_p = rod_u->san_p - len_w;
    rod_u->san_p = pot_p;
  }

  return u3a_into(pot_p);
}

/* u3a_walloc(): allocate storage words on hat heap.
*/
void*
u3a_walloc(c3_w len_w)
{
  if ( c3_unlikely(u3R->how.fag_w & u3a_flag_zone) ) {
    u3a_road* rod_u = u3R;

    if ( rod_u->how.fag_w & u3a_flag_sand ) {
      if ( len_w < u3a_sand_big ) {
        void* ptr_v = _ca_bump(len_w);

        if ( ptr_v ) {
          return ptr_v;
        }
      }
      //  a counted block beside a zone with room: see above
      //
      else {
        c3_w san_w = ( rod_u->hep.dir_ws > 0 )
                   ? (rod_u->rut_p - rod_u->bas_p)
                   : (rod_u->bas_p - rod_u->rut_p);

        rod_u->big_w += len_w;

        if ( rod_u->big_w > san_w ) {
          _ca_sand_fill(rod_u, 1);
        }
      }
    }
  }
  return u3a_into(_imalloc(len_w));
}

/* u3a_wealloc(): realloc in words.
*/
void*
u3a_wealloc(void* lag_v, c3_w old_w, c3_w len_w)
{
  if ( !lag_v ) {
    return u3a_walloc(len_w);
  }

  //  sand is not freed: copy out of it
  //
  if (  c3_unlikely(u3R->how.fag_w & u3a_flag_zone)
     && !_ca_counted(u3a_outa(lag_v)) )
  {
    void* new_v = u3a_walloc(len_w);

    memcpy(new_v, lag_v, (c3_z)c3_min(old_w, len_w) << u3a_word_bytes_shift);
    return new_v;
  }

  return u3a_into(_irealloc(u3a_outa(lag_v), len_w));
}

/* u3a_pile_prep_raw(): initialize stack control, unchecked.
*/
void
u3a_pile_prep_raw(u3a_pile* pil_u, c3_w len_w, c3_w alg_w)
{
  //  frame size, in words
  //
  c3_w wor_w = (len_w + sizeof(c3_w) - 1) / sizeof(c3_w);
  c3_w wal_w = alg_w / sizeof(c3_w);
  c3_o nor_o = u3a_is_north(u3R);

  pil_u->mov_ws = (c3y == nor_o) ? -wor_w :  wor_w;
  pil_u->off_ws = (c3y == nor_o) ?      0 : -wor_w;
  pil_u->beg_p  = u3R->cap_p;

  align_dir dir_u = pil_u->mov_ws > 0 ? C3_ALGHI : C3_ALGLO;
  pil_u->top_p = u3R->cap_p = c3_align_w(u3R->cap_p, wal_w, dir_u);

#ifdef U3_MEMORY_DEBUG
  pil_u->rod_u  = u3R;
#endif
}

/* u3a_wfree(): free storage.
*/
void
u3a_wfree(void* tox_v)
{
  if ( tox_v ) {
    //  sand is not freed
    //
    if (  c3_unlikely(u3R->how.fag_w & u3a_flag_zone)
       && !_ca_counted(u3a_outa(tox_v)) )
    {
      return;
    }
    _ifree(u3a_outa(tox_v));
  }
}

/* u3a_wtrim(): trim storage. produces the allocation, which may
                have moved.

   an allocation of whole pages is cut as u3a_wealloc() would cut it:
   it gives back the pages past [len_w], or moves into a chunk if one
   holds [len_w]. a smaller one keeps what it has.

   tox_v - the allocation
   old_w - old length
   len_w - new length
*/
void*
u3a_wtrim(void* tox_v, c3_w old_w, c3_w len_w)
{
  (void)old_w;

  //  sand is not freed, and is never whole pages
  //
  if (  c3_unlikely(u3R->how.fag_w & u3a_flag_zone)
     && !_ca_counted(u3a_outa(tox_v)) )
  {
    return tox_v;
  }

  return u3a_into(_itrim(u3a_outa(tox_v), len_w));
}

/* u3a_calloc(): allocate and zero-initialize array
*/
void*
u3a_calloc(c3_z num_z, c3_z len_z)
{
  c3_z   byt_z = num_z * len_z;
  c3_w *out_w;

  if ( num_z != (byt_z / len_z) ) return (u3m_bail(c3__fail), (void*)0);

  out_w = u3a_malloc(byt_z);
  memset(out_w, 0, byt_z);

  return out_w;
}

/* u3a_malloc(): aligned storage measured in bytes.

   Internally pads allocations to 16-byte alignment independent of DWORD
   alignment ensured for word sized allocations.

*/
void*
u3a_malloc(c3_z len_z)
{
  c3_z wor_z = (len_z + u3a_word_bytes - 1) >> u3a_word_bytes_shift;
#ifndef VERE64
  if ( wor_z > UINT32_MAX ) return (u3m_bail(c3__fail), (void*)0);
#endif
  return u3a_walloc((c3_w)wor_z);
}

/* u3a_realloc(): aligned realloc in bytes.
*/
void*
u3a_realloc(void* lag_v, c3_z old_z, c3_z len_z)
{
  if ( !lag_v ) {
    (void)old_z;
    return u3a_malloc(len_z);
  }

  c3_z wol_z = (old_z + u3a_word_bytes - 1) >> u3a_word_bytes_shift;
  c3_z wen_z = (len_z + u3a_word_bytes - 1) >> u3a_word_bytes_shift;

#ifndef VERE64
  if ( (wol_z > UINT32_MAX) || (wen_z > UINT32_MAX) ) {
    return (u3m_bail(c3__fail), (void*)0);
  }
#endif

  return u3a_wealloc(lag_v, (c3_w)wol_z, (c3_w)wen_z);
}

/* u3a_free(): free for aligned malloc.
*/
void
u3a_free(void* tox_v)
{
  u3a_wfree((c3_w*)tox_v);
}

/* u3a_cell_spare(): see allocate.h. each slot is cleared as its cell
**   is handed over, so a second call (a bail's rebail) finds nothing.
**   a cache with no room left for one has cells enough already.
*/
void
u3a_cell_spare(void)
{
  u3_post* cel_p;
  u3_post* mer_p;
  c3_w     i_w;

  if ( !u3R->cel.cel_p ) {
    return;
  }

  cel_p = u3to(u3_post, u3R->cel.cel_p);
  mer_p = cel_p + u3a_cell_cap;

  for ( i_w = 0; i_w < u3a_cell_spare_no; i_w++ ) {
    if ( mer_p[i_w] && (u3R->cel.hav_w < u3a_cell_cap) ) {
      cel_p[u3R->cel.hav_w++] = mer_p[i_w];
    }
    mer_p[i_w] = 0;
  }
}

/* u3a_celloc_cold(): allocate a cell, out of line.
*/
c3_w*
u3a_celloc_cold(void)
{
  u3a_cell *cel_u;
  u3_post  *cel_p;

  if ( u3R->how.fag_w & u3a_flag_zone ) {
    if (  (u3R->how.fag_w & u3a_flag_sand)
       && (cel_u = _ca_bump(c3_wiseof(*cel_u))) )
    {
      return (c3_w*)cel_u;
    }
  }

  if ( u3R->cel.cel_p ) {
    cel_p = u3to(u3_post, u3R->cel.cel_p);

    if ( !u3R->cel.hav_w ) {
      _rake_chunks(c3_wiseof(*cel_u), u3a_cell_cap,
                   (u3R->cel.bat_w++ & 1), &u3R->cel.hav_w, cel_p);
    }

    cel_u = u3to(u3a_cell, cel_p[--u3R->cel.hav_w]);
  }
  else {
    cel_u = u3a_walloc(c3_wiseof(*cel_u));
  }

#ifdef U3_CPU_DEBUG
  u3R->pro.cel_d++;
#endif

  return (c3_w*)cel_u;
}


/* u3a_cfree(): free a cell.
*/
void
u3a_cfree(c3_w* cel_w)
{
  u3_post *cel_p;

  if ( u3R->cel.cel_p ) {
    if ( u3R->cel.hav_w < u3a_cell_cap ) {
      cel_p = u3to(u3_post, u3R->cel.cel_p);
      cel_p[u3R->cel.hav_w++] = u3a_outa(cel_w);
      return;
    }
  }

  u3a_wfree(cel_w);
}

/* _ca_cfree(): free a cell of [rod_u], the current road: onto its cell
**              cache in line, the rest out of line.
*/
static inline __attribute__((always_inline)) void
_ca_cfree(u3a_road* rod_u, u3a_cell* cel_u)
{
  c3_w hav_w = rod_u->cel.hav_w;

  if ( c3_likely(rod_u->cel.cel_p && (hav_w < u3a_cell_cap)) ) {
    u3to(u3_post, rod_u->cel.cel_p)[hav_w] = u3a_outa(cel_u);
    rod_u->cel.hav_w = hav_w + 1;
  }
  else {
    u3a_cfree((c3_w*)cel_u);
  }
}

/* _me_wash_north(): clean up mug slots after copy.
*/
static void _me_wash_north(u3_noun dog);
static void
_me_wash_north_in(u3_noun som)
{
  if ( _(u3a_is_cat(som)) ) return;
  if ( !_(u3a_north_is_junior(u3R, som)) ) return;

  _me_wash_north(som);
}
static void
_me_wash_north(u3_noun dog)
{
  u3_assert(c3y == u3a_is_dog(dog));
  // u3_assert(c3y == u3a_north_is_junior(u3R, dog));
  {
    u3a_noun* dog_u = u3a_to_ptr(dog);

    if ( dog_u->mug_w == 0 ) return;

    dog_u->mug_w = 0;    //  power wash

    if ( _(u3a_is_pom(dog)) ) {
      u3a_cell* god_u = (u3a_cell *)(void *)dog_u;

      _me_wash_north_in(god_u->hed);
      _me_wash_north_in(god_u->tel);
    }
  }
}

/* _me_wash_south(): clean up mug slots after copy.
*/
static void _me_wash_south(u3_noun dog);
static void
_me_wash_south_in(u3_noun som)
{
  if ( _(u3a_is_cat(som)) ) return;
  if ( !_(u3a_south_is_junior(u3R, som)) ) return;

  _me_wash_south(som);
}
static void
_me_wash_south(u3_noun dog)
{
  u3_assert(c3y == u3a_is_dog(dog));
  // u3_assert(c3y == u3a_south_is_junior(u3R, dog));
  {
    u3a_noun* dog_u = u3a_to_ptr(dog);

    if ( dog_u->mug_w == 0 ) return;

    dog_u->mug_w = 0;    //  power wash

    if ( _(u3a_is_pom(dog)) ) {
      u3a_cell* god_u = (u3a_cell *)(void *)dog_u;

      _me_wash_south_in(god_u->hed);
      _me_wash_south_in(god_u->tel);
    }
  }
}

/* u3a_wash(): wash all lazy mugs.  RETAIN.
*/
void
u3a_wash(u3_noun som)
{
  if ( _(u3a_is_cat(som)) ) {
    return;
  }
  if ( _(u3a_is_north(u3R)) ) {
    if ( _(u3a_north_is_junior(u3R, som)) ) {
      _me_wash_north(som);
    }
  }
  else {
    if ( _(u3a_south_is_junior(u3R, som)) ) {
      _me_wash_south(som);
    }
  }
}

/* deferred gains (u3a_defer_open(), u3a_defer_close()).
**
**   between taking an event's product onto the home road and releasing
**   the old arvo state, most references gained on home nouns are lost
**   again: the new state shares most of its structure with the old. the
**   counts net to zero, but each write dirties a snapshot page.
**
**   while open, home-road gains are counted off-loom instead of written,
**   and a home-road lose of a noun with a pending gain cancels one. a
**   noun's true count is its box's count plus its pending count, so a
**   box is freed only when both run out. closing writes what's left.
**
**   the table holds at most u3a_Defer_max_w nouns. past that, gains on
**   nouns not already in it are written as usual: a product that shares
**   little with the old state saves little, and shouldn't cost much.
**   each noun stays in one mode for the whole window, so mixing is safe.
**
**   a lose only consults the table if its noun's page has a pending
**   gain (one off-loom bit per loom page): releasing a state that shares
**   little with the new one frees mostly on other pages.
*/
#define NAME    _ca_pend
#define KEY_TY  u3_noun
#define VAL_TY  c3_w
#define HASH_FN vt_hash_integer
#define CMPR_FN vt_cmpr_integer
#include "verstable.h"

c3_w u3a_Defer_max_w = 1U << 23;

static struct {
  c3_t     ope_t;  //  open
  c3_t     ini_t;  //  table initialized
  _ca_pend pen_u;  //  noun -> pending gains
  c3_w*    bit_w;  //  pages with a pending gain (bitmap)
  c3_w*    pag_w;  //  those pages, to clear at close
  c3_w     num_w;  //    count
  c3_w     cap_w;  //    capacity
  c3_w     pek_w;  //  most nouns pending in this window
  c3_w     ned_w;  //  recent windows' need, decaying
} _ca_defer_u;

/* _ca_defer_page(): [dog]'s loom page.
*/
static inline c3_w
_ca_defer_page(u3_noun dog)
{
  return u3a_to_off(dog) >> u3a_page;
}

/* _ca_defer_seen(): yes if [dog]'s page may have a pending gain.
*/
static inline c3_t
_ca_defer_seen(u3_noun dog)
{
  c3_w pag_w = _ca_defer_page(dog);
  return !!(_ca_defer_u.bit_w[pag_w >> 5] & ((c3_w)1 << (pag_w & 31)));
}

/* _ca_defer_mark(): note a pending gain on [dog]'s page.
*/
static void
_ca_defer_mark(u3_noun dog)
{
  c3_w  pag_w = _ca_defer_page(dog);
  c3_w* bit_w = &(_ca_defer_u.bit_w[pag_w >> 5]);
  c3_w  msk_w = (c3_w)1 << (pag_w & 31);

  if ( !(*bit_w & msk_w) ) {
    *bit_w |= msk_w;

    if ( _ca_defer_u.num_w == _ca_defer_u.cap_w ) {
      _ca_defer_u.cap_w = c3_max(1024, 2 * _ca_defer_u.cap_w);
      _ca_defer_u.pag_w = c3_realloc(_ca_defer_u.pag_w,
                                     sizeof(c3_w) * _ca_defer_u.cap_w);
    }

    _ca_defer_u.pag_w[_ca_defer_u.num_w++] = pag_w;
  }
}

/* _ca_defer_on(): yes if gains and loses on [u3R] are deferred.
*/
static inline c3_t
_ca_defer_on(void)
{
  return _ca_defer_u.ope_t && (&(u3H->rod_u) == u3R);
}

/* _ca_defer_gain(): count a gain on [dog], if there's room.
*/
static c3_t
_ca_defer_gain(u3_noun dog)
{
  _ca_pend_itr itr_u = _ca_pend_get(&_ca_defer_u.pen_u, dog);

  if ( !_ca_pend_is_end(itr_u) ) {
    itr_u.data->val++;
    u3e_Meter.dfg_d++;
    if ( c3n == u3a_is_cell(dog) ) u3e_Meter.dfa_d++;
    return 1;
  }

  if ( _ca_pend_size(&_ca_defer_u.pen_u) >= u3a_Defer_max_w ) {
    u3e_Meter.dfs_d++;
    return 0;
  }

  itr_u = _ca_pend_insert(&_ca_defer_u.pen_u, dog, 1);

  if ( _ca_pend_is_end(itr_u) ) {
    u3m_bail(c3__meme);
  }

  _ca_defer_mark(dog);

  u3e_Meter.dfg_d++;
  u3e_Meter.dfn_d++;
  if ( c3n == u3a_is_cell(dog) ) u3e_Meter.dfa_d++;
  {
    c3_w siz_w = (c3_w)_ca_pend_size(&_ca_defer_u.pen_u);

    if ( siz_w > _ca_defer_u.pek_w ) {
      _ca_defer_u.pek_w = siz_w;
    }
    if ( siz_w > u3e_Meter.dfx_d ) {
      u3e_Meter.dfx_d = siz_w;
    }
  }
  return 1;
}

/* _ca_defer_lose(): cancel a pending gain on [dog], if any.
*/
static c3_t
_ca_defer_lose(u3_noun dog)
{
  _ca_pend_itr itr_u = _ca_pend_get(&_ca_defer_u.pen_u, dog);

  if ( _ca_pend_is_end(itr_u) ) {
    return 0;
  }

  if ( !--itr_u.data->val ) {
    _ca_pend_erase_itr(&_ca_defer_u.pen_u, itr_u);
  }

  u3e_Meter.dfc_d++;
  if ( c3n == u3a_is_cell(dog) ) u3e_Meter.dfb_d++;
  return 1;
}

/* _ca_defer_gain_cold(): while open, defer a gain on [dog] if we can.
**
**   gains and loses are the hottest paths in the runtime; keep the
**   deferral checks out of line, behind a single flag test.
*/
static __attribute__((noinline, cold)) c3_t
_ca_defer_gain_cold(u3_noun dog)
{
  if ( !_ca_defer_on() ) {
    return 0;
  }

  if ( 0 == ((u3a_noun*)u3a_to_ptr(dog))->use_w ) {
    u3m_bail(c3__foul);
  }

  return _ca_defer_gain(dog);
}

/* _ca_defer_lose_cold(): while open, cancel a pending gain on [dog].
*/
static __attribute__((noinline, cold)) c3_t
_ca_defer_lose_cold(u3_noun dog)
{
  return _ca_defer_on() && _ca_defer_seen(dog) && _ca_defer_lose(dog);
}

/* u3a_defer_open(): defer home-road refcount gains (see above).
**
**   pass to u3m_soft_with(), which runs it only on success, back on the
**   home road before anything is taken; a failed event's trace is then
**   rendered with the window shut.
*/
void
u3a_defer_open(void)
{
  //  U3_DEFER_OFF=1 in the environment leaves every window shut, so
  //  gains are written as they happen: for comparing a live ship with
  //  and without deferral (its measurement log then has no windows)
  //
  static c3_ws off_ws = -1;

  u3_assert( !_ca_defer_u.ope_t );
  u3_assert( &(u3H->rod_u) == u3R );

  if ( off_ws < 0 ) {
    c3_c* env_c = getenv("U3_DEFER_OFF");
    off_ws = ( env_c && ('1' == *env_c) ) ? 1 : 0;
  }

  if ( off_ws ) {
    return;
  }

  if ( !_ca_defer_u.ini_t ) {
    c3_w pag_w = (c3_w)(u3C.wor_i >> u3a_page);

    _ca_pend_init(&_ca_defer_u.pen_u);
    _ca_defer_u.bit_w = c3_calloc(sizeof(c3_w) * ((pag_w + 31) >> 5));
    _ca_defer_u.ini_t = 1;
  }

  _ca_defer_u.ope_t = 1;
  u3e_Meter.dfw_d++;
}

/* u3a_defer_close(): write the gains still pending, stop deferring.
*/
void
u3a_defer_close(void)
{
  _ca_pend_itr itr_u;

  if ( !_ca_defer_u.ope_t ) {
    return;
  }

  _ca_defer_u.ope_t = 0;

  for ( itr_u = _ca_pend_first(&_ca_defer_u.pen_u);
        !_ca_pend_is_end(itr_u);
        itr_u = _ca_pend_next(itr_u) )
  {
    u3a_noun* box_u = u3a_to_ptr(itr_u.data->key);
    c3_w      val_w = itr_u.data->val;

    if ( (u3a_direct_max - box_u->use_w) < val_w ) {
      u3l_log("fail in u3a_defer_close");
      u3m_bail(c3__fail);
    }

    box_u->use_w += val_w;
    u3e_Meter.dfr_d += val_w;
    u3e_Meter.dfe_d++;
  }

  _ca_pend_clear(&_ca_defer_u.pen_u);

  while ( _ca_defer_u.num_w ) {
    c3_w pag_w = _ca_defer_u.pag_w[--_ca_defer_u.num_w];
    _ca_defer_u.bit_w[pag_w >> 5] &= ~((c3_w)1 << (pag_w & 31));
  }

  //  clearing keeps capacity, and iterating and clearing cost the whole
  //  bucket array, so give back what a large window grew. but keep
  //  room for recent windows' need, which decays slowly after a large
  //  one: shrinking to fit after every window regrows the table in the
  //  next
  //
  {
    c3_w ned_w = _ca_defer_u.ned_w - (_ca_defer_u.ned_w >> 3);
    c3_d buc_d = _ca_pend_bucket_count(&_ca_defer_u.pen_u);

    ned_w = c3_max(ned_w, _ca_defer_u.pek_w);
    _ca_defer_u.ned_w = ned_w;
    _ca_defer_u.pek_w = 0;

    //  a table of [ned_w] keys needs about 2 * ned_w buckets
    //
    if ( (buc_d > 4096) && (buc_d > ((c3_d)ned_w << 3)) ) {
      (void)_ca_pend_shrink(&_ca_defer_u.pen_u);
      (void)_ca_pend_reserve(&_ca_defer_u.pen_u, ned_w);
      u3e_Meter.dfk_d++;
    }
  }
}

/* u3a_lose_ends(): see allocate.h.
*/
c3_t
u3a_lose_ends(u3_noun dog)
{
  u3a_noun* box_u = u3a_to_ptr(dog);

  if ( 1 != box_u->use_w ) {
    return 0;
  }
  return !(  _ca_defer_on()
          && _ca_defer_seen(dog)
          && !_ca_pend_is_end(_ca_pend_get(&_ca_defer_u.pen_u, dog)) );
}

/* _me_gain_use(): increment use count.
*/
static void
_me_gain_use(u3_noun dog)
{
  u3a_noun* box_u = u3a_to_ptr(dog);

  if ( c3_unlikely(_ca_defer_u.ope_t) && _ca_defer_gain_cold(dog) ) {
    return;
  }

  if ( u3a_direct_max == box_u->use_w ) {
    u3l_log("fail in _me_gain_use");
    u3m_bail(c3__fail);
  }
  else {
    if ( box_u->use_w == 0 ) {
      u3m_bail(c3__foul);
    }
    box_u->use_w += 1;

#ifdef U3_MEMORY_DEBUG
    //  enable to (maybe) help track down leaks
    //
    // if ( u3_Code && !box_u->cod_w ) { box_u->cod_w = u3_Code; }
#endif
  }
}

#undef VERBOSE_TAKE

/* u3a_Take_home_t: see allocate.h.
*/
c3_t u3a_Take_home_t;

/* u3a_Take_open_t: see allocate.h.
*/
c3_t u3a_Take_open_t;

/** Far atoms (see far.h): the files the home road names.
***
***  [far_p] of the home road is a table of how many spans of its far
***  atoms name each file: what an epoch's end takes on to the next
***  (see disk.c). a count is raised before the atom that's counted is
***  there, and lowered as it's freed, so what's cut short between the
***  two leaves a count too high, never too low: a file kept that might
***  have gone, never one gone that's named.
**/

/* _ca_far_rank: a file and its count. no file is all zeros (see
**   u3f_span), so that's an empty slot; a count of zero was one.
*/
typedef struct __attribute__((packed)) {
  c3_y rut_y[u3f_root_len];
  c3_d num_d;
} _ca_far_rank;

/* _ca_far_bank: the table: [cap_d] slots, a power of two, [use_d] of
**   them not empty, probed in order from a file's first bytes.
*/
typedef struct __attribute__((packed)) {
  c3_d         cap_d;
  c3_d         use_d;
  _ca_far_rank ran_u[0];
} _ca_far_bank;

#define _ca_far_bank_min  64

static inline c3_t
_ca_far_none(const c3_y* rut_y)
{
  static const c3_y zer_y[u3f_root_len];

  return 0 == memcmp(rut_y, zer_y, u3f_root_len);
}

/* _ca_far_seek(): the slot of [rut_y] in [ban_u], or the empty one
**   where it would go.
*/
static _ca_far_rank*
_ca_far_seek(_ca_far_bank* ban_u, const c3_y* rut_y)
{
  c3_d mas_d = ban_u->cap_d - 1;
  c3_d idx_d;

  memcpy(&idx_d, rut_y, sizeof(idx_d));

  while ( 1 ) {
    _ca_far_rank* ran_u = &ban_u->ran_u[idx_d & mas_d];

    if (  (0 == memcmp(ran_u->rut_y, rut_y, u3f_root_len))
       || _ca_far_none(ran_u->rut_y) )
    {
      return ran_u;
    }
    idx_d++;
  }
}

/* _ca_far_room(): the home road's table has empty slots for [num_w]
**   more files.
*/
static void
_ca_far_room(c3_w num_w)
{
  _ca_far_bank* old_u = u3R->far_p ? u3to(_ca_far_bank, u3R->far_p) : 0;

  if ( old_u && (((old_u->use_d + num_w) * 2) <= old_u->cap_d) ) {
    return;
  }

  {
    c3_d          liv_d = 0;
    c3_d          cap_d = _ca_far_bank_min;
    c3_d          i_d;
    _ca_far_bank* new_u;
    c3_w          siz_w;

    if ( old_u ) {
      for ( i_d = 0; i_d < old_u->cap_d; i_d++ ) {
        if ( old_u->ran_u[i_d].num_d ) liv_d++;
      }
    }

    while ( cap_d < ((liv_d + num_w) * 4) ) {
      cap_d *= 2;
    }

    siz_w = (c3_w)( (sizeof(*new_u) + (cap_d * sizeof(_ca_far_rank))
                     + sizeof(c3_w) - 1) / sizeof(c3_w) );
    new_u = u3a_walloc(siz_w);
    memset(new_u, 0, (size_t)siz_w * sizeof(c3_w));
    new_u->cap_d = cap_d;

    if ( old_u ) {
      for ( i_d = 0; i_d < old_u->cap_d; i_d++ ) {
        if ( old_u->ran_u[i_d].num_d ) {
          *_ca_far_seek(new_u, old_u->ran_u[i_d].rut_y) = old_u->ran_u[i_d];
          new_u->use_d++;
        }
      }
    }

    u3m_hold();
    u3R->far_p = u3of(_ca_far_bank, new_u);
    u3m_hold_done();

    if ( old_u ) {
      u3a_wfree(old_u);
    }
  }
}

/* _ca_far_gain(): the home road is to name the files of [spa_u]: they
**   are kept, and counted.
*/
static void
_ca_far_gain(const u3f_span* spa_u, c3_w num_w)
{
  c3_w i_w;

  _ca_far_room(num_w);

  for ( i_w = 0; i_w < num_w; i_w++ ) {
    if (  !_ca_far_none(spa_u[i_w].rut_y)
       && (c3n == u3f_keep(spa_u[i_w].rut_y)) )
    {
      u3m_bail(c3__fail);
    }
  }

  {
    _ca_far_bank* ban_u = u3to(_ca_far_bank, u3R->far_p);

    u3m_hold();
    for ( i_w = 0; i_w < num_w; i_w++ ) {
      if ( !_ca_far_none(spa_u[i_w].rut_y) ) {
        _ca_far_rank* ran_u = _ca_far_seek(ban_u, spa_u[i_w].rut_y);

        if ( _ca_far_none(ran_u->rut_y) ) {
          memcpy(ran_u->rut_y, spa_u[i_w].rut_y, u3f_root_len);
          ban_u->use_d++;
        }
        ran_u->num_d++;
      }
    }
    u3m_hold_done();
  }
}

/* _ca_far_lose(): the home road names the files of [spa_u] no more.
*/
static void
_ca_far_lose(const u3f_span* spa_u, c3_w num_w)
{
  c3_w i_w;

  if ( !u3R->far_p ) {
    return;
  }

  {
    _ca_far_bank* ban_u = u3to(_ca_far_bank, u3R->far_p);

    for ( i_w = 0; i_w < num_w; i_w++ ) {
      if ( !_ca_far_none(spa_u[i_w].rut_y) ) {
        _ca_far_rank* ran_u = _ca_far_seek(ban_u, spa_u[i_w].rut_y);

        if ( ran_u->num_d ) {
          ran_u->num_d--;
        }
      }
    }
  }
}

/*  the counts, checked: a mark of the home road tallies the files its
**  far atoms name, off the loom, and the sweep that follows compares
**  the table with the tally, reports a difference as it would a leak,
**  and sets the table right.
*/
static _ca_far_bank* _ca_far_tal_u;
static c3_t          _ca_far_tal_t;

static void
_ca_far_tally_reset(c3_t tal_t)
{
  c3_free(_ca_far_tal_u);
  _ca_far_tal_u = 0;
  _ca_far_tal_t = tal_t;
}

/* _ca_far_tally(): a marked far atom names its files.
*/
static void
_ca_far_tally(const u3a_atom* vat_u)
{
  const u3a_far* far_u = u3a_far_of(vat_u);
  c3_w           i_w;

  for ( i_w = 0; i_w < far_u->num_d; i_w++ ) {
    _ca_far_bank* tal_u = _ca_far_tal_u;
    _ca_far_rank* ran_u;

    if ( _ca_far_none(far_u->spa_u[i_w].rut_y) ) {
      continue;
    }

    if ( !tal_u || (((tal_u->use_d + 1) * 2) > tal_u->cap_d) ) {
      c3_d          cap_d = tal_u ? (tal_u->cap_d * 2) : _ca_far_bank_min;
      _ca_far_bank* new_u = c3_calloc(sizeof(*new_u)
                                      + (cap_d * sizeof(_ca_far_rank)));
      c3_d          i_d;

      new_u->cap_d = cap_d;

      if ( tal_u ) {
        for ( i_d = 0; i_d < tal_u->cap_d; i_d++ ) {
          if ( tal_u->ran_u[i_d].num_d ) {
            *_ca_far_seek(new_u, tal_u->ran_u[i_d].rut_y) = tal_u->ran_u[i_d];
            new_u->use_d++;
          }
        }
        c3_free(tal_u);
      }
      _ca_far_tal_u = tal_u = new_u;
    }

    ran_u = _ca_far_seek(tal_u, far_u->spa_u[i_w].rut_y);

    if ( _ca_far_none(ran_u->rut_y) ) {
      memcpy(ran_u->rut_y, far_u->spa_u[i_w].rut_y, u3f_root_len);
      tal_u->use_d++;
    }
    ran_u->num_d++;
  }
}

/* _ca_far_audit(): the home road's counts against the tally of its
**   mark. produces how many were wrong, and are now right.
*/
static c3_w
_ca_far_audit(void)
{
  _ca_far_bank* tal_u = _ca_far_tal_u;
  c3_w          bad_w = 0;
  c3_d          i_d;

  //  room for every file of the tally, so nothing below allocates
  //
  if ( tal_u ) {
    _ca_far_room((c3_w)tal_u->use_d);
  }

  if ( u3R->far_p ) {
    _ca_far_bank* ban_u = u3to(_ca_far_bank, u3R->far_p);

    for ( i_d = 0; i_d < ban_u->cap_d; i_d++ ) {
      _ca_far_rank* ran_u = &ban_u->ran_u[i_d];
      c3_d          num_d = 0;

      if ( _ca_far_none(ran_u->rut_y) ) {
        continue;
      }
      if ( tal_u ) {
        num_d = _ca_far_seek(tal_u, ran_u->rut_y)->num_d;
      }

      if ( num_d != ran_u->num_d ) {
        c3_c nam_c[(2 * u3f_root_len) + 1];

        u3f_name(ran_u->rut_y, nam_c);
        fprintf(stderr, "far: %s: counted %" PRIu64 ", found %" PRIu64 "\r\n",
                        nam_c, (c3_d)ran_u->num_d, num_d);
        ran_u->num_d = num_d;
        bad_w++;
      }
    }

    if ( tal_u ) {
      for ( i_d = 0; i_d < tal_u->cap_d; i_d++ ) {
        _ca_far_rank* ran_u = &tal_u->ran_u[i_d];

        if ( ran_u->num_d ) {
          _ca_far_rank* nar_u = _ca_far_seek(ban_u, ran_u->rut_y);

          if ( _ca_far_none(nar_u->rut_y) ) {
            c3_c nam_c[(2 * u3f_root_len) + 1];

            u3f_name(ran_u->rut_y, nam_c);
            fprintf(stderr, "far: %s: counted 0, found %" PRIu64 "\r\n",
                            nam_c, (c3_d)ran_u->num_d);
            *nar_u = *ran_u;
            ban_u->use_d++;
            bad_w++;
          }
        }
      }
    }
  }

  _ca_far_tally_reset(0);
  return bad_w;
}

/* u3a_far_each(): each file the home road names, and how many times.
*/
void
u3a_far_each(void (*fun_f)(const c3_y*, c3_d, void*), void* ptr_v)
{
  u3a_road* rod_u = &(u3H->rod_u);

  if ( rod_u->far_p ) {
    _ca_far_bank* ban_u = u3to(_ca_far_bank, rod_u->far_p);
    c3_d          i_d;

    for ( i_d = 0; i_d < ban_u->cap_d; i_d++ ) {
      if ( ban_u->ran_u[i_d].num_d ) {
        fun_f(ban_u->ran_u[i_d].rut_y, ban_u->ran_u[i_d].num_d, ptr_v);
      }
    }
  }
}

/* u3a_far_make(): a far atom, on u3R, of the [num_w] spans at [spa_u],
**   with the mug [mug_m] if it's known. the spans are an atom's: see
**   u3a_far.
*/
u3_atom
u3a_far_make(const u3f_span* spa_u, c3_w num_w, c3_m mug_m)
{
  c3_w      siz_w = u3a_far_size(num_w);
  u3a_atom* vat_u;
  u3a_far*  far_u;

  if ( &(u3H->rod_u) == u3R ) {
    _ca_far_gain(spa_u, num_w);
  }

  vat_u = u3a_walloc(siz_w + c3_wiseof(u3a_atom));
  vat_u->use_w = 1;
  vat_u->mug_w = mug_m;
  vat_u->len_w = siz_w | u3a_far_flag;

  memset(vat_u->buf_w, 0, (size_t)siz_w * sizeof(c3_w));

  far_u = u3a_far_of(vat_u);
  far_u->len_d = u3f_size(spa_u, num_w);
  far_u->num_d = num_w;
  memcpy(far_u->spa_u, spa_u, num_w * sizeof(*spa_u));

  return u3a_to_pug(u3a_outa(vat_u));
}

/* _ca_take_pour(): a loom atom that should be far, taken as one: its
**   bytes go to a file, not to u3R. u3_none if they can't.
*/
static u3_weak
_ca_take_pour(u3a_atom* old_u)
{
  u3f_pour* por_u = u3f_pour_open();
  u3f_span  spa_u;
  c3_m      mug_m;

  if ( !por_u ) {
    return u3_none;
  }

  if ( c3n == u3f_pour_add(por_u, (c3_y*)old_u->buf_w,
                           (c3_d)old_u->len_w * sizeof(c3_w)) )
  {
    u3f_pour_drop(por_u);
    return u3_none;
  }

  if ( c3n == u3f_pour_mint(por_u, &spa_u, &mug_m) ) {
    return u3_none;
  }
  return u3a_far_make(&spa_u, 1, mug_m);
}

/* _ca_take_atom(): reallocate an indirect atom off the stack.
*/
static inline u3_atom
_ca_take_atom(u3a_atom* old_u)
{
  const c3_w hol_w = u3a_atom_hold(old_u);
  c3_w*      new_w;
  u3a_atom*  new_u;
  u3_noun    new;

  if ( c3_unlikely(u3a_atom_far(old_u)) ) {
    if ( &(u3H->rod_u) == u3R ) {
      u3a_far* far_u = u3a_far_of(old_u);

      _ca_far_gain(far_u->spa_u, (c3_w)far_u->num_d);
    }
  }
  else if ( c3_unlikely(   (hol_w >= (4096 / sizeof(c3_w)))
                        && _(u3a_far_fits((c3_d)hol_w * sizeof(c3_w))) ) )
  {
    //  NB: not [far], a keyword of the windows headers
    //
    u3_weak pro = _ca_take_pour(old_u);

    if ( u3_none != pro ) {
      old_u->mug_w = pro;
      return pro;
    }
  }

  new_w = u3a_walloc(hol_w + c3_wiseof(u3a_atom));
  new_u = (u3a_atom*)(void *)new_w;
  new   = u3a_to_pug(u3a_outa(new_u));

  new_u->use_w = 1;

#ifdef VERBOSE_TAKE
  u3l_log("%s: atom %p to %p", ( c3y == u3a_is_north(u3R) )
                                   ? "north"
                                   : "south",
                                   old_u,
                                   new_u);
#endif

  new_u->mug_w = old_u->mug_w;
  new_u->len_w = old_u->len_w;
  memcpy(new_u->buf_w, old_u->buf_w, (size_t)hol_w * sizeof(c3_w));

  //  borrow mug slot to record new destination in [old_u]
  //
  old_u->mug_w = new;

  return new;
}

/* _ca_take_cell(): reallocate a cell off the stack.
*/
static inline u3_cell
_ca_take_cell(u3a_cell* old_u, u3_noun hed, u3_noun tel)
{
  c3_w*     new_w = u3a_celloc();
  u3a_cell* new_u = (u3a_cell*)(void *)new_w;
  u3_cell     new = u3a_to_pom(u3a_outa(new_u));

#ifdef VERBOSE_TAKE
  u3l_log("%s: cell %p to %p", ( c3y == u3a_is_north(u3R) )
                                   ? "north"
                                   : "south",
                                   old_u,
                                   new_u);
#endif

  new_u->use_w = 1;
  new_u->mug_w = old_u->mug_w;
  new_u->hed   = hed;
  new_u->tel   = tel;
  //  borrow mug slot to record new destination in [old_u]
  //
  old_u->mug_w = new;

  return new;
}

/* _ca_take: stack frame for recording cell travesal
**           (u3_none == hed) == head-frame
*/
typedef struct _ca_take
{
  u3_weak hed;  //  taken head
  u3_cell old;  //  old cell
} _ca_take;

/* _ca_take_next_south: take next noun, pushing cells on stack.
*/
static inline u3_noun
_ca_take_next_north(u3a_pile* pil_u, u3_noun veb)
{
  while ( 1 ) {
    //  direct atoms and senior refs are not counted.
    //
    if (  (c3y == u3a_is_cat(veb))
       || (c3y == u3a_north_is_senior(u3R, veb)) )
    {
      return veb;
    }
    //  not junior; normal (heap) refs on our road are counted.
    //
    else if ( c3n == u3a_north_is_junior(u3R, veb) ) {
      _me_gain_use(veb); // bypass branches in u3k()
      return veb;
    }
    //  junior (stack) refs are copied.
    //
    else {
      u3a_noun* veb_u = u3a_to_ptr(veb);

      //  32-bit mug_w: already copied [veb] and [mug_w] is the new ref.
      //
      if ( veb_u->mug_w >> 31 ) {
        u3_noun nov = (u3_noun)veb_u->mug_w;

        //  normal, or in the sand of u3R
        //
        u3_assert( _ca_normal_or_sand(u3a_to_off(nov)) );

#ifdef VERBOSE_TAKE
        u3l_log("north: %p is already %p", veb_u, u3a_to_ptr(nov));
#endif

        _me_gain_use(nov); // bypass branches in u3k()
        return nov;
      }
      else if ( c3y == u3a_is_atom(veb) ) {
        return _ca_take_atom((u3a_atom*)veb_u);
      }
      else {
        u3a_cell* old_u = (u3a_cell*)veb_u;
        _ca_take* fam_u = u3a_push(pil_u);

        fam_u->hed = u3_none;
        fam_u->old = veb;

        veb = old_u->hed;
        continue;
      }
    }
  }
}

/* _ca_take_next_south: take next noun, pushing cells on stack.
*/
static inline u3_noun
_ca_take_next_south(u3a_pile* pil_u, u3_noun veb)
{
  while ( 1 ) {
    //  direct atoms and senior refs are not counted.
    //
    if (  (c3y == u3a_is_cat(veb))
       || (c3y == u3a_south_is_senior(u3R, veb)) )
    {
      return veb;
    }
    //  not junior; a normal pointer in our road -- refcounted
    //
    else if ( c3n == u3a_south_is_junior(u3R, veb) ) {
      _me_gain_use(veb); // bypass branches in u3k()
      return veb;
    }
    //  junior (stack) refs are copied.
    //
    else {
      u3a_noun* veb_u = u3a_to_ptr(veb);

      //  32-bit mug_w: already copied [veb] and [mug_w] is the new ref.
      //
      if ( veb_u->mug_w >> 31 ) {
        u3_noun nov = (u3_noun)veb_u->mug_w;

        u3_assert( _ca_normal_or_sand(u3a_to_off(nov)) );

#ifdef VERBOSE_TAKE
        u3l_log("south: %p is already %p", veb_u, u3a_to_ptr(nov));
#endif

        _me_gain_use(nov); // bypass branches in u3k()
        return nov;
      }
      else if ( c3y == u3a_is_atom(veb) ) {
        return _ca_take_atom((u3a_atom*)veb_u);
      }
      else {
        u3a_cell* old_u = (u3a_cell*)veb_u;
        _ca_take* fam_u = u3a_push(pil_u);

        fam_u->hed = u3_none;
        fam_u->old = veb;

        veb = old_u->hed;
        continue;
      }
    }
  }
}

/* _ca_take_north(): in a north road, gain, copying juniors (from stack).
*/
static u3_noun
_ca_take_north(u3_noun veb)
{
  u3_noun     pro;
  _ca_take* fam_u;
  u3a_pile  pil_u;
  u3a_pile_prep(&pil_u, sizeof(*fam_u), __alignof__(*fam_u));

  //  commence taking
  //
  pro = _ca_take_next_north(&pil_u, veb);

  //  process cell results
  //
  if ( c3n == u3a_pile_done(&pil_u) ) {
    fam_u = u3a_peek(&pil_u);

    do {
      //  head-frame: stash copy and continue into the tail
      //
      if ( u3_none == fam_u->hed ) {
        u3a_cell* old_u = u3a_to_ptr(fam_u->old);
        fam_u->hed = pro;
        pro        = _ca_take_next_north(&pil_u, old_u->tel);
        fam_u      = u3a_peek(&pil_u);
      }
      //  tail-frame: copy cell and pop the stack
      //
      else {
        u3a_cell* old_u = u3a_to_ptr(fam_u->old);
        pro   = _ca_take_cell(old_u, fam_u->hed, pro);
        fam_u = u3a_pop(&pil_u);
      }
    } while ( c3n == u3a_pile_done(&pil_u) );
  }

  return pro;
}
/* _ca_take_south(): in a south road, gain, copying juniors (from stack).
*/
static u3_noun
_ca_take_south(u3_noun veb)
{
  u3_noun     pro;
  _ca_take* fam_u;
  u3a_pile  pil_u;
  u3a_pile_prep(&pil_u, sizeof(*fam_u), __alignof__(*fam_u));

  //  commence taking
  //
  pro = _ca_take_next_south(&pil_u, veb);

  //  process cell results
  //
  if ( c3n == u3a_pile_done(&pil_u) ) {
    fam_u = u3a_peek(&pil_u);

    do {
      //  head-frame: stash copy and continue into the tail
      //
      if ( u3_none == fam_u->hed ) {
        u3a_cell* old_u = u3a_to_ptr(fam_u->old);
        fam_u->hed = pro;
        pro        = _ca_take_next_south(&pil_u, old_u->tel);
        fam_u      = u3a_peek(&pil_u);
      }
      //  tail-frame: copy cell and pop the stack
      //
      else {
        u3a_cell* old_u = u3a_to_ptr(fam_u->old);
        pro   = _ca_take_cell(old_u, fam_u->hed, pro);
        fam_u = u3a_pop(&pil_u);
      }
    } while ( c3n == u3a_pile_done(&pil_u) );
  }

  return pro;
}

/* the home-only canonicalizing take (u3a_Take_home_t): an exit to
**   home's cache takes. the home road is north and nothing is senior to it, so
**   a noun is a cat, a home noun, or junior.
**
**   results are owned (a fresh copy: the take holds its count) or
**   borrowed (an existing home noun, or a cat: no count held). a copy
**   adopts an owned child as it is and gains a borrowed one; the root
**   is gained if borrowed. a junior cell whose children are borrowed and
**   canonical is looked up by value before it's copied: a member found
**   costs nothing. an owned child rules out a member (no existing cell
**   holds it), so its parent is copied and added without a lookup. a
**   home noun that isn't a member is left as it is, and nothing over
**   it is added: a take that met one notes what it produced
**   (u3m_sole_note()), to be canonicalized in place once every take is
**   done (u3m_sole_mend()).
*/
typedef struct {
  u3_weak hed;    //  taken head, or none: head-frame
  u3_cell old;    //  junior cell
  c3_t    own_t;  //  [hed] is owned
} _ca_sole_frame;

static inline void
_ca_sole_adopt(u3_noun som, c3_t own_t)
{
  if ( !own_t && (c3n == u3a_is_cat(som)) ) {
    _me_gain_use(som);
  }
}

/* _ca_sole_odd_t: the take under way produced a noun that isn't a
**   member: a home noun left as it is, or a copy over one.
*/
static c3_t _ca_sole_odd_t;

/* _ca_sole_next(): take [veb], pushing junior cells.
*/
static inline u3_noun
_ca_sole_next(u3a_pile* pil_u, u3_noun veb, c3_t* own_t)
{
  while ( 1 ) {
    if ( c3y == u3a_is_cat(veb) ) {
      *own_t = 0;
      return veb;
    }
    else if ( c3n == u3a_north_is_junior(u3R, veb) ) {
      if ( !u3a_sole_has(veb) ) {
        _ca_sole_odd_t = 1;
      }
      *own_t = 0;
      return veb;
    }
    else {
      u3a_noun* veb_u = u3a_to_ptr(veb);

      if ( veb_u->mug_w >> 31 ) {
        //  an earlier take's copy: if it isn't a member, that take noted
        //  it, but whatever this one builds over it isn't one either
        //
        if ( !u3a_is_sole((u3_noun)veb_u->mug_w) ) {
          _ca_sole_odd_t = 1;
        }
        *own_t = 0;
        return (u3_noun)veb_u->mug_w;
      }
      else if ( c3y == u3a_is_atom(veb) ) {
        u3_weak can = u3m_sole_find_atom(veb);

        u3e_Meter.ctk_d++;
        if ( u3_none != can ) {
          u3e_Meter.ctf_d++;
          veb_u->mug_w = can;
          *own_t = 0;
          return can;
        }
        {
          u3_atom new = _ca_take_atom((u3a_atom*)veb_u);
          u3m_sole_add(new);
          *own_t = 1;
          return new;
        }
      }
      else {
        _ca_sole_frame* fam_u = u3a_push(pil_u);

        fam_u->hed = u3_none;
        fam_u->old = veb;
        veb = ((u3a_cell*)veb_u)->hed;
      }
    }
  }
}

/* _ca_sole_cell(): take junior cell [old_u] with taken children.
*/
static inline u3_noun
_ca_sole_cell(u3a_cell* old_u,
              u3_noun   hed,
              c3_t      hed_t,
              u3_noun   tel,
              c3_t      tel_t,
              c3_t*     own_t)
{
  c3_t can_t = u3a_is_sole(hed) && u3a_is_sole(tel);

  if ( can_t && !hed_t && !tel_t ) {
    u3_weak can;

    //  the junior's mug, if it's cached, else from the canonical children
    //  (a junior child's mug slot may hold a forwarding pointer)
    //
    if ( !old_u->mug_w ) {
      old_u->mug_w = u3r_mug_both(u3r_mug(hed), u3r_mug(tel));
    }
    can = u3m_sole_find_cell((c3_h)old_u->mug_w, hed, tel);

    u3e_Meter.ctk_d++;
    if ( u3_none != can ) {
      u3e_Meter.ctf_d++;
      old_u->mug_w = can;
      *own_t = 0;
      return can;
    }
  }

  {
    u3_cell new = _ca_take_cell(old_u, hed, tel);

    _ca_sole_adopt(hed, hed_t);
    _ca_sole_adopt(tel, tel_t);
    if ( can_t ) {
      u3m_sole_add(new);
    }
    *own_t = 1;
    return new;
  }
}

/* _ca_take_sole(): the home-only canonicalizing take (see above).
*/
static u3_noun
_ca_take_sole(u3_noun veb)
{
  u3_noun         pro;
  c3_t            own_t;
  _ca_sole_frame* fam_u;
  u3a_pile        pil_u;

  u3_assert( &(u3H->rod_u) == u3R );
  u3a_pile_prep(&pil_u, sizeof(*fam_u), __alignof__(*fam_u));
  _ca_sole_odd_t = 0;
  pro = _ca_sole_next(&pil_u, veb, &own_t);

  if ( c3n == u3a_pile_done(&pil_u) ) {
    fam_u = u3a_peek(&pil_u);

    do {
      if ( u3_none == fam_u->hed ) {
        u3a_cell* old_u = u3a_to_ptr(fam_u->old);
        fam_u->hed   = pro;
        fam_u->own_t = own_t;
        pro          = _ca_sole_next(&pil_u, old_u->tel, &own_t);
        fam_u        = u3a_peek(&pil_u);
      }
      else {
        u3a_cell* old_u = u3a_to_ptr(fam_u->old);
        pro   = _ca_sole_cell(old_u, fam_u->hed, fam_u->own_t, pro, own_t, &own_t);
        fam_u = u3a_pop(&pil_u);
      }
    } while ( c3n == u3a_pile_done(&pil_u) );
  }

  _ca_sole_adopt(pro, own_t);

  if ( _ca_sole_odd_t ) {
    _ca_sole_odd_t = 0;
    u3m_sole_note(pro);
  }
  return pro;
}

/* u3a_take(): gain, copying juniors.
*/
u3_noun
u3a_take(u3_noun veb)
{
  u3_noun pro;
  u3t_on(coy_o);

  u3_assert(u3_none != veb);

  pro = ( c3_unlikely(u3a_Take_home_t) )
        ? _ca_take_sole(veb)
        : ( c3y == u3a_is_north(u3R) )
        ? _ca_take_north(veb)
        : _ca_take_south(veb);

  u3t_off(coy_o);
  return pro;
}

/* u3a_left(): true of junior if preserved.
*/
c3_o
u3a_left(u3_noun som)
{
  if ( _(u3a_is_cat(som)) ||
       !_(u3a_is_junior(u3R, som)) )
  {
    return c3y;
  }
  else {
    u3a_noun* dog_u = u3a_to_ptr(som);

    return __(0 != (dog_u->mug_w >> 31));
  }
}

/* _me_gain_north(): gain on a north road.
*/
static u3_noun
_me_gain_north(u3_noun dog)
{
  if ( c3y == u3a_north_is_senior(u3R, dog) ) {
    /*  senior pointers are not refcounted
    */
    return dog;
  }
  else {
    /* junior nouns are disallowed
    */
    u3_assert(!_(u3a_north_is_junior(u3R, dog)));

    /* normal pointers are refcounted
    */
    _me_gain_use(dog);
    return dog;
  }
}

/* _me_gain_south(): gain on a south road.
*/
static u3_noun
_me_gain_south(u3_noun dog)
{
  if ( c3y == u3a_south_is_senior(u3R, dog) ) {
    /*  senior pointers are not refcounted
    */
    return dog;
  }
  else {
    /* junior nouns are disallowed
    */
    u3_assert(!_(u3a_south_is_junior(u3R, dog)));

    /* normal nouns are refcounted
    */
    _me_gain_use(dog);
    return dog;
  }
}

static void _me_free_north(u3_noun dog);
static void _me_free_south(u3_noun dog);

/* _me_part(): release [som], a part of a cell being freed on [rod_u]: in
**             line if that leaves it alive; if not, yes, and the caller
**             frees it.
*/
static inline __attribute__((always_inline)) c3_t
_me_part(u3a_road* rod_u, u3_noun som, const c3_t nor_t)
{
  if ( _(u3a_is_cat(som)) ) {
    return 0;
  }
  if ( c3n == ( nor_t ? u3a_north_is_normal(rod_u, som)
                      : u3a_south_is_normal(rod_u, som) ) )
  {
    return 0;
  }
  if ( c3_unlikely(_ca_defer_u.ope_t) ) {
    return 1;
  }
  {
    u3a_noun* box_u = u3a_to_ptr(som);
    c3_w      use_w = box_u->use_w;

    if ( use_w > 1 ) {
      box_u->use_w = use_w - 1;
      return 0;
    }
  }
  return 1;
}

/* _me_free_home(): lose [dog], an indirect noun, on u3R, whose direction
**                  is [nor_t]: the loop that frees, with the checks of
**                  the home road (deferred gains, the hash-cons set).
**                  It decrements the parts of a cell it frees in line,
**                  follows the part that dies, and calls itself only
**                  when both parts do.
*/
static inline __attribute__((always_inline)) void
_me_free_home(u3_noun dog, const c3_t nor_t)
{
  u3a_road* rod_u = u3R;

  while ( 1 ) {
    if ( c3n == ( nor_t ? u3a_north_is_normal(rod_u, dog)
                        : u3a_south_is_normal(rod_u, dog) ) )
    {
      return;
    }
    else {
      u3a_noun* box_u = u3a_to_ptr(dog);
      c3_w      use_w;

      if ( c3_unlikely(_ca_defer_u.ope_t) && _ca_defer_lose_cold(dog) ) {
        return;
      }

      use_w = box_u->use_w;

      if ( use_w > 1 ) {
        box_u->use_w = use_w - 1;
        return;
      }
      if ( c3_unlikely(0 == use_w) ) {
        u3m_bail(c3__foul);
      }

      //  during the takes of an exit home, junior memory can hold
      //  [dog] without counting it (see u3a_Take_open_t)
      //
      c3_dessert( !u3a_Take_open_t );

      if ( c3_unlikely(&(u3H->rod_u) == rod_u) && u3a_sole_has(dog) ) {
        u3m_sole_lose(dog);
      }

      if ( _(u3a_is_pom(dog)) ) {
        u3a_cell* dog_u = (void*)box_u;
        u3_noun   h_dog = dog_u->hed;
        u3_noun   t_dog = dog_u->tel;
        c3_t      hed_t, tel_t;

        _ca_cfree(rod_u, dog_u);

        hed_t = _me_part(rod_u, h_dog, nor_t);
        tel_t = _me_part(rod_u, t_dog, nor_t);

        if ( hed_t ) {
          if ( tel_t ) {
            if ( nor_t ) { _me_free_north(h_dog); }
            else         { _me_free_south(h_dog); }
            dog = t_dog;
          }
          else {
            dog = h_dog;
          }
        }
        else if ( tel_t ) {
          dog = t_dog;
        }
        else {
          return;
        }
      }
      else {
        if (  c3_unlikely(u3a_atom_far((u3a_atom*)(void*)box_u))
           && (&(u3H->rod_u) == rod_u) )
        {
          u3a_far* far_u = u3a_far_of((u3a_atom*)(void*)box_u);

          _ca_far_lose(far_u->spa_u, (c3_w)far_u->num_d);
        }
        u3a_wfree(box_u);
        return;
      }
    }
  }
}

/* _me_free_in(): the same on an inner road, which has no deferred gains
**                and no hash-cons set.  The bounds of the road's nouns
**                are read once: nothing lives between the hat and the
**                cap, so they are [rut, cap) on a north road and
**                [cap, rut) on a south one, and a noun is tested against
**                them with one comparison.
*/
static inline __attribute__((always_inline)) void
_me_free_in(u3_noun dog, const c3_t nor_t)
{
  u3a_road* rod_u = u3R;

  if ( c3_unlikely(&(u3H->rod_u) == rod_u) ) {
    _me_free_home(dog, nor_t);
    return;
  }

  {
    const u3_post low_p = nor_t ? rod_u->rut_p : rod_u->cap_p;
    const c3_w    len_w = nor_t ? (rod_u->cap_p - rod_u->rut_p)
                                : (rod_u->rut_p - rod_u->cap_p);

#   define _ME_OURS(som)  ( (c3_w)(u3a_to_off(som) - low_p) < len_w )

    while ( 1 ) {
      u3a_noun* box_u;
      c3_w      use_w;

      if ( !_ME_OURS(dog) ) {
        return;
      }

      box_u = u3a_to_ptr(dog);
      use_w = box_u->use_w;

      if ( use_w > 1 ) {
        box_u->use_w = use_w - 1;
        return;
      }
      if ( c3_unlikely(0 == use_w) ) {
        u3m_bail(c3__foul);
      }

      if ( _(u3a_is_pom(dog)) ) {
        u3a_cell* dog_u = (void*)box_u;
        u3_noun   h_dog = dog_u->hed;
        u3_noun   t_dog = dog_u->tel;
        c3_t      hed_t = 0, tel_t = 0;

        _ca_cfree(rod_u, dog_u);

        //  its parts: decremented here unless they die too
        //
        if ( !_(u3a_is_cat(h_dog)) && _ME_OURS(h_dog) ) {
          u3a_noun* hed_u = u3a_to_ptr(h_dog);
          c3_w      heu_w = hed_u->use_w;

          if ( heu_w > 1 ) { hed_u->use_w = heu_w - 1; }
          else             { hed_t = 1; }
        }
        if ( !_(u3a_is_cat(t_dog)) && _ME_OURS(t_dog) ) {
          u3a_noun* tel_u = u3a_to_ptr(t_dog);
          c3_w      teu_w = tel_u->use_w;

          if ( teu_w > 1 ) { tel_u->use_w = teu_w - 1; }
          else             { tel_t = 1; }
        }

        if ( hed_t ) {
          if ( tel_t ) {
            if ( nor_t ) { _me_free_north(h_dog); }
            else         { _me_free_south(h_dog); }
            dog = t_dog;
          }
          else {
            dog = h_dog;
          }
        }
        else if ( tel_t ) {
          dog = t_dog;
        }
        else {
          return;
        }
      }
      else {
        u3a_wfree(box_u);
        return;
      }
    }
#   undef _ME_OURS
  }
}

static void
_me_free_north(u3_noun dog)
{
  _me_free_in(dog, 1);
}

static void
_me_free_south(u3_noun dog)
{
  _me_free_in(dog, 0);
}

/* _ca_tail: a call that must be a jump, where the compiler can promise it.
*/
#if defined(__has_attribute) && __has_attribute(musttail)
#  define _ca_tail  __attribute__((musttail))
#else
#  define _ca_tail
#endif

/* _ca_gain_cold(): u3a_gain() with every check: the assertions, the
**                  deferred gains of the home road, a full count.
*/
static __attribute__((noinline)) u3_noun
_ca_gain_cold(u3_noun som)
{
  u3_assert(u3_none != som);

  if ( !_(u3a_is_cat(som)) ) {
    som = _(u3a_is_north(u3R))
              ? _me_gain_north(som)
              : _me_gain_south(som);
  }
  return som;
}

/* u3a_gain(): gain a reference count in normal space.
**
**   no frame on the paths that matter: a senior noun is left alone, a
**   count of this road is incremented; the rest is _ca_gain_cold().
*/
u3_noun
u3a_gain(u3_noun som)
{
  c3_dessert(u3_none != som);

  u3t_on(mal_o);

  if ( !_(u3a_is_cat(som)) ) {
    u3a_road* rod_u = u3R;
    c3_o      nor_o = u3a_is_north(rod_u);

    if ( c3n == ( _(nor_o) ? u3a_north_is_senior(rod_u, som)
                           : u3a_south_is_senior(rod_u, som) ) )
    {
      c3_o      jun_o = _(nor_o) ? u3a_north_is_junior(rod_u, som)
                                 : u3a_south_is_junior(rod_u, som);
      u3a_noun* box_u = u3a_to_ptr(som);
      c3_w      use_w = box_u->use_w;

      if ( c3_likely(  (c3n == jun_o)
                    && !_ca_defer_u.ope_t
                    && ((use_w - 1) < (u3a_direct_max - 1)) ) )
      {
        box_u->use_w = use_w + 1;
      }
      else {
        u3t_off(mal_o);
        _ca_tail return _ca_gain_cold(som);
      }
    }
  }

  u3t_off(mal_o);
  return som;
}

/* u3a_lose(): lose a reference count.
**
**   no frame unless something is freed: a noun that is not of this road
**   is left alone, a count above 1 is decremented.
*/
void
u3a_lose(u3_noun som)
{
  u3t_on(mal_o);

  if ( !_(u3a_is_cat(som)) ) {
    u3a_road* rod_u = u3R;

    if ( _(u3a_is_north(rod_u)) ) {
      if ( c3y == u3a_north_is_normal(rod_u, som) ) {
        u3a_noun* box_u = u3a_to_ptr(som);
        c3_w      use_w = box_u->use_w;

        if ( c3_likely(!_ca_defer_u.ope_t && (use_w > 1)) ) {
          box_u->use_w = use_w - 1;
        }
        else {
          _me_free_north(som);
        }
      }
    }
    else {
      if ( c3y == u3a_south_is_normal(rod_u, som) ) {
        u3a_noun* box_u = u3a_to_ptr(som);
        c3_w      use_w = box_u->use_w;

        if ( c3_likely(!_ca_defer_u.ope_t && (use_w > 1)) ) {
          box_u->use_w = use_w - 1;
        }
        else {
          _me_free_south(som);
        }
      }
    }
  }

  u3t_off(mal_o);
}

/* u3a_use(): reference count.
*/
c3_w
u3a_use(u3_noun som)
{
  if ( _(u3a_is_cat(som)) ) {
    return 1;
  }
  else {
    u3a_noun* box_u = u3a_to_ptr(som);

    return box_u->use_w;
  }
}

/* the lose lists: values that unification unpointed from slots that
**   counted them, each gained by the slot's new value if that needs a
**   count. a value is lost once the road it's on is current again,
**   after the takes of its child's exit (u3a_lose_drain()): nothing
**   junior holds it then except through what was taken, which gained it.
**
**   home values go on the home list: off the loom, allocated on the home
**   road, drained at the exit to home, and after a signal reset. an
**   entry is written, then published by bumping the length, so an
**   interrupt at worst leaks.
**
**   values on inner roads go on the current road's own list (lol_p): a
**   stack of chunks in its heap, each entry naming the road its value is
**   on, which is this road or an older one. at each exit, the entries
**   the exit itself made for the road exited to are lost, and the
**   child's list is walked: entries for the road exited to are lost,
**   those for the child dropped (an interrupted exit's leftovers: they go
**   with its heap), and the rest copied onto this road's list. so an
**   entry rises with the computation until its road is current again,
**   and a list goes with its road. an entry is cleared before its value
**   is lost, so nothing walks it twice; one that isn't put or copied for
**   want of room (short of loom, rather than bail) leaks onto a road
**   whose heap goes at its own exit.
*/
//  NB: the home list's starting size and ceiling are first guesses;
//  revisit them with readings from more ships.
//
#define _CA_LO_MIN  (1U << 14)   //  home entries, to start
#define _CA_LO_MAX  (1U << 23)   //  home entries, at most
#define _CA_LO_CHU  ((c3_w)1 << u3a_page)   //  inner chunk, words: a page
#define _CA_LO_OPEN ((c3_w)8 << u3a_page)   //  free words a new chunk leaves

#define _CA_LO_PER  ( ((_CA_LO_CHU * sizeof(c3_w)) - sizeof(u3a_lose_chunk)) \
                      / sizeof(u3a_lose_ent) )

static struct {    //  home values to lose, in a crib (0 until the first leap)
  u3a_crib cib_u;
  c3_w     len_w;  //  entries published
  c3_w     cap_w;  //  entries committed
  c3_w     min_w;  //  starting capacity
  c3_w     max_w;  //  ceiling
  c3_d     drp_d;  //  entries dropped at the ceiling, since the last report
} _ca_lo;

/* _ca_lo_home_grow(): commit room for entry [len_w] of the home list:
**   0 past the ceiling. allocates nothing (see crib.h).
*/
static c3_t
_ca_lo_home_grow(c3_w len_w)
{
  c3_w new_w;

  if ( len_w >= _ca_lo.max_w ) {
    _ca_lo.drp_d++;
    u3e_Meter.cib_u[1].ovf_d++;
    return 0;
  }
  new_w = c3_min(c3_max(_ca_lo.cap_w * 2, len_w + 1), _ca_lo.max_w);
  if ( !u3a_crib_grow(&_ca_lo.cib_u, (size_t)new_w * sizeof(u3_noun)) ) {
    return 0;
  }
  _ca_lo.cap_w = new_w;
  u3e_Meter.cib_u[1].gro_d++;
  u3e_Meter.cib_u[1].cap_d = new_w;
  if ( new_w > u3e_Meter.cib_u[1].top_d ) u3e_Meter.cib_u[1].top_d = new_w;
  return 1;
}

/* _ca_lo_drain_home(): lose the home values on the list, and give back
**   what it grew by: only a very large exit grows it, and that exit is
**   slow already.
*/
static void
_ca_lo_drain_home(void)
{
  c3_w     len_w = _ca_lo.len_w;
  u3_noun* lis_u;
  c3_w     i_w;

  if ( !len_w ) return;
  lis_u = (u3_noun*)_ca_lo.cib_u.buf_y;
  u3e_Meter.wll_d[0] += len_w;
  if ( len_w > u3e_Meter.wlm_d[0] ) u3e_Meter.wlm_d[0] = len_w;
  if ( len_w > u3e_Meter.cib_u[1].pek_d ) u3e_Meter.cib_u[1].pek_d = len_w;

  //  each value is taken off the list before it's lost, so that an
  //  interrupt can't lose it twice
  //
  for ( i_w = len_w; i_w > 0; i_w-- ) {
    u3_noun old = lis_u[i_w - 1];
    _ca_lo.len_w = i_w - 1;
    __atomic_signal_fence(__ATOMIC_SEQ_CST);
    u3z(old);
  }

  //  the capacity is lowered before the crib is shrunk (see crib.h)
  //
  if ( _ca_lo.cap_w > _ca_lo.min_w ) {
    _ca_lo.cap_w = _ca_lo.min_w;
    __atomic_signal_fence(__ATOMIC_SEQ_CST);
    u3a_crib_shrink(&_ca_lo.cib_u, (size_t)_ca_lo.cap_w * sizeof(u3_noun));
    u3e_Meter.cib_u[1].shr_d++;
    u3e_Meter.cib_u[1].cap_d = _ca_lo.cap_w;
  }
}

/* _ca_lo_room_inner(): an entry can go on this road's list now without
**   allocating, or with a chunk that leaves room to spare.
*/
static inline c3_t
_ca_lo_room_inner(void)
{
  if ( u3R->lol_p ) {
    u3a_lose_chunk* chu_u = u3to(u3a_lose_chunk, u3R->lol_p);
    if ( chu_u->len_w < _CA_LO_PER ) return 1;
  }
  return u3a_open(u3R) >= (_CA_LO_CHU + _CA_LO_OPEN);
}

/* _ca_lo_push(): put [val], a value on road [rod_p], on this road's
**   list. 0 if there's no room (see _ca_lo_room_inner()).
*/
static c3_t
_ca_lo_push(u3_post rod_p, u3_noun val)
{
  u3a_lose_chunk* chu_u = u3R->lol_p ? u3to(u3a_lose_chunk, u3R->lol_p) : 0;
  u3a_lose_ent*   ent_u;

  if ( !_ca_lo_room_inner() ) return 0;

  if ( !chu_u || (_CA_LO_PER == chu_u->len_w) ) {
    u3a_lose_chunk* new_u = u3a_walloc(_CA_LO_CHU);

    new_u->nex_p = u3R->lol_p;
    new_u->len_w = 0;
    __atomic_signal_fence(__ATOMIC_SEQ_CST);
    u3R->lol_p = u3a_outa(new_u);
    chu_u = new_u;
  }

  ent_u = &chu_u->ent_u[chu_u->len_w];
  ent_u->rod_p = rod_p;
  ent_u->val   = val;
  __atomic_signal_fence(__ATOMIC_SEQ_CST);
  chu_u->len_w++;
  return 1;
}

/* _ca_lo_lose(): clear [ent_u], then lose its value.
*/
static inline void
_ca_lo_lose(u3a_lose_ent* ent_u)
{
  u3_noun val = ent_u->val;

  ent_u->val = u3_none;
  __atomic_signal_fence(__ATOMIC_SEQ_CST);
  u3z(val);
}

/* _ca_lo_drain_inner(): lose the values on this inner road: those the
**   exit from [kid_p] put on this road's list, above entry [bot_w] of
**   chunk [bot_p], then those on the child's list [lol_p], copying the
**   child's other entries up.
*/
static void
_ca_lo_drain_inner(u3_post kid_p, u3_post lol_p, u3_post bot_p, c3_w bot_w)
{
  u3_post rod_p = u3of(u3a_road, u3R);
  c3_d    los_d = 0;
  c3_t    kep_t = 0;

  //  this road's entries since the exit began: entries for older roads
  //  stay
  //
  {
    u3_post chu_p = u3R->lol_p;

    while ( chu_p ) {
      u3a_lose_chunk* chu_u = u3to(u3a_lose_chunk, chu_p);
      c3_w            low_w = ( chu_p == bot_p ) ? bot_w : 0;

      for ( c3_w i_w = chu_u->len_w; i_w > low_w; i_w-- ) {
        u3a_lose_ent* ent_u = &chu_u->ent_u[i_w - 1];

        if ( u3_none == ent_u->val ) continue;
        if ( ent_u->rod_p == rod_p ) {
          _ca_lo_lose(ent_u);
          los_d++;
        }
        else kep_t = 1;
      }
      if ( chu_p == bot_p ) break;
      chu_p = chu_u->nex_p;
    }

    //  with nothing kept, back to where the exit began
    //
    if ( !kep_t && (u3R->lol_p != bot_p) ) {
      u3_post top_p = u3R->lol_p;

      u3R->lol_p = bot_p;
      __atomic_signal_fence(__ATOMIC_SEQ_CST);
      while ( top_p != bot_p ) {
        u3a_lose_chunk* chu_u = u3to(u3a_lose_chunk, top_p);
        top_p = chu_u->nex_p;
        u3a_wfree(chu_u);
      }
    }
    if ( !kep_t && bot_p ) {
      u3to(u3a_lose_chunk, bot_p)->len_w = bot_w;
    }
  }

  //  the child's list, still in its heap
  //
  {
    u3_post chu_p = lol_p;

    while ( chu_p ) {
      u3a_lose_chunk* chu_u = u3to(u3a_lose_chunk, chu_p);

      for ( c3_w i_w = chu_u->len_w; i_w > 0; i_w-- ) {
        u3a_lose_ent* ent_u = &chu_u->ent_u[i_w - 1];

        if ( u3_none == ent_u->val ) continue;
        if ( ent_u->rod_p == rod_p ) {
          _ca_lo_lose(ent_u);
          los_d++;
        }
        else if ( ent_u->rod_p == kid_p ) {
          u3e_Meter.wlx_d[1]++;
        }
        else if ( _ca_lo_push(ent_u->rod_p, ent_u->val) ) {
          u3e_Meter.wlc_d++;
        }
        else {
          u3e_Meter.wlf_d[1]++;
        }
      }
      chu_p = chu_u->nex_p;
    }
  }

  u3e_Meter.wll_d[1] += los_d;
  if ( los_d > u3e_Meter.wlm_d[1] ) u3e_Meter.wlm_d[1] = los_d;
}

/* u3a_lose_drain(): lose the values unification unpointed from slots on
**                   this road, after every take of the exit to it from
**                   road [kid_p], whose list is [lol_p]. this road's
**                   list stood at entry [bot_w] of chunk [bot_p] as the
**                   exit began. the home road uses none of them.
*/
void
u3a_lose_drain(u3_post kid_p, u3_post lol_p, u3_post bot_p, c3_w bot_w)
{
  if ( &(u3H->rod_u) == u3R ) {
    //  inner roads' lists go with them
    //
    _ca_lo_drain_home();
  }
  else {
    _ca_lo_drain_inner(kid_p, lol_p, bot_p, bot_w);
  }
}

/* u3a_lose_mark(): mark this road's lose list, for a grab.
*/
c3_w
u3a_lose_mark(void)
{
  c3_w    siz_w = 0;
  u3_post chu_p = u3R->lol_p;

  while ( chu_p ) {
    u3a_lose_chunk* chu_u = u3to(u3a_lose_chunk, chu_p);

    siz_w += u3a_mark_ptr(chu_u);
    for ( c3_w i_w = 0; i_w < chu_u->len_w; i_w++ ) {
      if ( u3_none != chu_u->ent_u[i_w].val ) {
        siz_w += u3a_mark_noun(chu_u->ent_u[i_w].val);
      }
    }
    chu_p = chu_u->nex_p;
  }
  return siz_w;
}

/* _ca_lo_home_at(): the next home entry, or 0 if the list is full.
*/
static inline __attribute__((always_inline)) u3_noun*
_ca_lo_home_at(void)
{
  c3_w len_w = _ca_lo.len_w;

  if ( (len_w >= _ca_lo.cap_w) && !_ca_lo_home_grow(len_w) ) {
    return 0;
  }
  return (u3_noun*)_ca_lo.cib_u.buf_y + len_w;
}

/* _ca_lo_home_put(): put [old] at [lis_u], from _ca_lo_home_at(); if 0,
**   leak it: the next grab, which counts references, frees it. calls
**   nothing, so it can run with async signals held (u3m_hold()).
*/
static inline __attribute__((always_inline)) void
_ca_lo_home_put(u3_noun* lis_u, u3_noun old)
{
  if ( lis_u ) {
    //  the entry is written before the length publishes it. no interrupt
    //  can unwind between the two today: every caller either holds
    //  signals or runs on the home road during an exit, outside the
    //  inner signal regime. the fence (no instruction) keeps the order
    //  should that change: unwound in between, an entry would leak, and
    //  not be lost twice
    //
    *lis_u = old;
    __atomic_signal_fence(__ATOMIC_SEQ_CST);
    _ca_lo.len_w++;
    u3e_Meter.wlp_d[0]++;
  }
  else {
    u3C.wag_h |= u3o_check_corrupt;
    u3e_Meter.ccs_d[2]++;
    u3e_Meter.wlf_d[0]++;
  }
}

/* _ca_lo_room(): there's room on the list for a value on [rod_u]. under
**   memory debugging, a unification is refused without it.
*/
static inline c3_t
_ca_lo_room(u3a_road* rod_u)
{
  return ( &(u3H->rod_u) == rod_u )
         ? (0 != _ca_lo_home_at())
         : _ca_lo_room_inner();
}

/* _ca_lo_put(): lose [old], a value on road [rod_u], once [rod_u] is
**   current again after its child's exit. without room it's leaked: an
**   inner road's heap goes at its exit, and a home leak asks for a grab.
*/
static void
_ca_lo_put(u3a_road* rod_u, u3_noun old)
{
  if ( &(u3H->rod_u) == rod_u ) {
    _ca_lo_home_put(_ca_lo_home_at(), old);
  }
  else if ( _ca_lo_push(u3of(u3a_road, rod_u), old) ) {
    u3e_Meter.wlp_d[1]++;
  }
  else {
    u3e_Meter.wlf_d[1]++;
  }
}

/* u3a_lose_later(): see allocate.h.
*/
void
u3a_lose_later(u3_noun som)
{
  if (  c3_unlikely(u3a_Take_home_t)
     && (c3n == u3a_is_cat(som))
     && (&(u3H->rod_u) == u3R)
     && (c3n == u3a_is_junior(u3R, som)) )
  {
    _ca_lo_home_put(_ca_lo_home_at(), som);
    return;
  }
  u3z(som);
}

/* u3a_lose_size(): restart the home lose list at [min_w] entries, at most
**                  [max_w] (tests). home road only, the list empty.
*/
void
u3a_lose_size(c3_w min_w, c3_w max_w)
{
  max_w = c3_max(max_w, min_w);
  u3a_crib_init(&_ca_lo.cib_u, (size_t)min_w * sizeof(u3_noun),
                                     (size_t)max_w * sizeof(u3_noun));
  _ca_lo.len_w = 0;
  _ca_lo.cap_w = _ca_lo.min_w = min_w;
  _ca_lo.max_w = max_w;
  _ca_lo.drp_d = 0;
  u3e_Meter.cib_u[1].cap_d = u3e_Meter.cib_u[1].top_d = min_w;
  u3e_Meter.cib_u[1].max_d = max_w;
}

/* u3a_lose_leap(): a new excursion, or a signal's reset of the home
**                  road: make the home lose list if there's none, and
**                  lose what an interrupted exit left on it. (inner
**                  roads' lists went with them.) home road only.
*/
void
u3a_lose_leap(void)
{
  if ( !_ca_lo.cib_u.buf_y ) {
    u3a_lose_size(_CA_LO_MIN, _CA_LO_MAX);
  }
  if ( _ca_lo.len_w ) {
    u3e_Meter.wlx_d[0] += _ca_lo.len_w;
    _ca_lo_drain_home();
  }
}

/* u3a_lose_report(): log the home lose list's drops at its ceiling. home
**                    road only, between events.
*/
void
u3a_lose_report(void)
{
  if ( _ca_lo.drp_d ) {
    u3l_log("crib: lose list reached its ceiling of %" PRIc3_w " entries;"
            " %" PRIu64 " dropped since the last report",
            _ca_lo.max_w, _ca_lo.drp_d);
    _ca_lo.drp_d = 0;
  }
}

/* _ca_slot_kid(): [sot] is on our stack (child road), under promotion.
*/
static inline c3_t
_ca_slot_kid(u3_noun* sot)
{
  c3_d off_d = (c3_d)u3a_outa(sot);

  return u3R->kid_p
         && ( (c3y == u3a_is_north(u3R))
            ? ((off_d >= u3R->cap_p) && (off_d < u3R->mat_p))
            : ((off_d >= u3R->mat_p) && (off_d < u3R->cap_p)));
}

/* _ca_wed_keep(): of equal nouns [a] and [b] on [rod_u], keep [a]: on the
**   home road a member, else the deeper address. a total order, so a
**   slot only ever moves toward the same value.
*/
static inline c3_t
_ca_wed_keep(u3a_road* rod_u, u3_noun a, u3_noun b)
{
  if ( &(u3H->rod_u) == rod_u ) {
    c3_t amb_t = u3a_sole_has(a), bmb_t = u3a_sole_has(b);

    if ( amb_t != bmb_t ) return amb_t;
  }
  return (a < b) == (c3y == u3a_is_north(rod_u));
}

/* _ca_wed_home(): from an inner road, point [sot], a slot in home memory,
**   at [kep] (also at home), gaining [kep]. [*sot] goes on the home
**   lose list, to be lost after the exit's takes; past the list's ceiling
**   it's leaked, for the next grab. the slot is left if [kep]'s count
**   is saturated, or under memory debugging if the list is out of room.
*/
static void
_ca_wed_home(u3_noun* sot, u3_noun kep)
{
  u3_noun*  lis_u = _ca_lo_home_at();
  u3a_noun* box_u = u3a_to_ptr(kep);
  u3_noun   old   = *sot;

  //  [kep] is in home memory: it has a count to gain, and the slot
  //  gets no junior pointer. a noun in an inner road's sand zone reads
  //  as home's to u3a_wed(), but is never kept over a home noun (see
  //  _ca_wed_keep(): it's no member, and lies past the home heap)
  //
  c3_dessert( _ca_slot_on(&(u3H->rod_u), (u3_noun*)u3a_to_ptr(kep)) );

  if ( !lis_u && u3a_dbg_ram() ) {
    u3e_Meter.wsk_d++;
    return;
  }

  //  as _me_gain_use(): a home noun's count can't be 0 while it's held;
  //  at the limit, leave the slot as it is. gains from an inner road
  //  are never deferred (see u3a_defer_open())
  //
  if ( 0 == box_u->use_w ) {
    u3m_bail(c3__foul);
  }
  if ( u3a_direct_max == box_u->use_w ) {
    u3e_Meter.wsk_d++;
    return;
  }

  //  the gain, store, and the list entry finish together: async
  //  signals are held, and nothing until u3m_hold_done() may bail
  //  or touch the stack. no calls here -- this list put is always_inline
  //
  u3m_hold();
  box_u->use_w += 1;
  *sot = kep;
  _ca_lo_home_put(lis_u, old);
  u3m_hold_done();
  u3e_Meter.wsw_d[1]++;
}

/* _ca_wed_stow(): store [kep] to [sot], which holds [old] of [rod_u];
**   [kep] is more senior or preferred (also on [rod_u] if [sam_t]).
**   [rod_u] is home only if [u3R] is. [sot] is in some road's heap, or
**   is u3R's (see u3r_sing_wed()). [met_t]: measurement counts the
**   merge, if on a senior road.
*/
static void
_ca_wed_stow(u3_noun*    sot,
             u3_noun     kep,
             u3a_road* rod_u,
             c3_t      sam_t,
             c3_t      met_t)
{
  u3_noun old = *sot;
  c3_t  our_t = (u3R == rod_u);

  //  [sot] owns [old], can lose (on u3R, not promoting)
  //
  if ( our_t && !u3R->kid_p ) {
    if ( sam_t ) _me_gain_use(kep);
    *sot = kep;
    u3z(old);
    return;
  }

  //  [sot] owns [old], can't lose (on u3R, promoting; or inner [rod_u])
  //  defer lose if possible (or leak if no one's watching)
  //
  if ( (our_t && !_ca_slot_kid(sot)) || _ca_slot_on(rod_u, sot) ) {
    if ( u3a_dbg_ram() && !_ca_lo_room(rod_u) ) return;
    if ( sam_t ) _me_gain_use(kep);
    *sot = kep;
    _ca_lo_put(rod_u, old);
  }
  //  [sot] borrows [old]
  //
  else {
    *sot = kep;
  }

  if ( !our_t && met_t ) {
    u3e_Meter.wvm_d++;
  }
}

/* u3a_wed(): unify the equal nouns in slots [a] and [b], in one walk
**   from u3R to home. on the first road holding either noun, keep
**   the more senior (or preferable per _ca_wed_keep()), overwriting
**   the other slot. references are updated per the relationship of the
**   slot to its old and new nouns and to u3R. requisite gains are always
**   eager, losses are eager if the noun is on u3R, deferred during
**   promotion or on other roads. unification always succeeds unless
**   a) both nouns are junior to u3R, b) the relevant deferred lose-list
**   is full and the reference cannot be leaked (under memory debugging),
**   or c) a home refcount is saturated.
**
**   Note on sand zones: u3a_wed walk misatributes a noun in a sand zone of a
**   road to that road's parent. That's fine: the slot that holds it is never in
**   the parent's heap, so from walk's POV it is borrowed and not counted, which
**   is true for nouns in sand zone. _ca_wed_keep never prefers that noun to a
**   noun that is actually in the parent's road, since the parent's noun either
**   has a deeper address or it is in the off-loom hashcons set.
*/
void
u3a_wed(u3_noun *restrict a, u3_noun *restrict b)
{
  //  XX assume( *a != *b )
  u3a_road *rod_u = u3R;
  u3a_road *kid_u = 0;
  c3_t      our_t = 1;

  if ( rod_u->kid_p ) {
    c3_t aju_t = ( c3y == u3a_is_junior(rod_u, *a) );
    c3_t bju_t = ( c3y == u3a_is_junior(rod_u, *b) );

    //  promoting: if only one of [*a] or [*b] is on the child,
    //  keep the other (nothing to do if both are).
    //
    if ( aju_t || bju_t ) {
      if ( aju_t != bju_t ) {
        if ( aju_t ) *a = *b; else *b = *a;
      }
      return;
    }
  }

  do {
    c3_t aon_t = ( c3n == u3a_is_senior(rod_u, *a) );
    c3_t bon_t = ( c3n == u3a_is_senior(rod_u, *b) );

    if ( aon_t || bon_t ) {
      c3_t   kep_t = ( aon_t != bon_t )            //  keep [*a] if it's
                   ? bon_t                         //    senior
                   : _ca_wed_keep(rod_u, *a, *b);  //    preferred
      u3_noun* sot = kep_t ?  b :  a;
      u3_noun  kep = kep_t ? *a : *b;

      //  measurement: a noun in the sand of [kid_u], the road walked
      //  before [rod_u], reads as on [rod_u]. a merge with one is a
      //  merge on [kid_u]: not counted if that's u3R, and a merge on
      //  a senior inner road if not, even when [rod_u] is home
      //
      c3_t san_t = !our_t
                && (  u3a_in_sand(kid_u, *a)
                   || u3a_in_sand(kid_u, *b) );
      c3_t met_t = !san_t || (u3R != kid_u);

      //  [*a] and [*b] are both at home and we are not
      //
      if ( !our_t && (&(u3H->rod_u) == rod_u) ) {
        if      ( !san_t ) u3e_Meter.wsg_d++;
        else if (  met_t ) u3e_Meter.wvm_d++;

        if ( _ca_slot_on(rod_u, sot) ) {  //  [sot] owns [*sot], defer
          _ca_wed_home(sot, kep);
        }
        else {                            //  [sot] borrows
          *sot = kep;
          if ( !san_t ) u3e_Meter.wsw_d[0]++;
        }
        return;
      }

      _ca_wed_stow(sot, kep, rod_u, kep_t ? aon_t : bon_t, met_t);
      return;
    }

    kid_u = rod_u;
    our_t = 0;
  }
  while ( (rod_u = u3tn(u3a_road, rod_u->par_p)) );

  u3_assert(!"unreachable");
}

/* u3a_luse(): check refcount sanity.
*/
void
u3a_luse(u3_noun som)
{
  if ( 0 == u3a_use(som) ) {
    fprintf(stderr, "loom: insane %"PRIc3_ws" 0x%"PRIxc3_w"\r\n", som, som);
    abort();
  }
  if ( _(u3du(som)) ) {
    u3a_luse(u3h(som));
    u3a_luse(u3t(som));
  }
}

/* u3a_mark_ptr(): mark a pointer for gc.  Produce size if first mark.
*/
c3_w
u3a_mark_ptr(void* ptr_v)
{
  //  XX restore loom-bounds check
  u3_post som_p = u3a_outa(ptr_v);
  c3_w    siz_w = !(u3C.wag_h & u3o_debug_ram)
                ? _mark_post(som_p)
                : _count_post(som_p, 0);

  return siz_w;
}

/* u3a_relocate_post(): replace post with relocation pointer (unchecked).
*/
void
u3a_relocate_post(u3_post *som_p)
{
  *som_p = _pack_relocate(*som_p);
}

/* u3a_mark_relocate_post(): replace post with relocation pointer (checked).
*/
u3_post
u3a_mark_relocate_post(u3_post som_p, c3_t *fir_t)
{
  return _pack_relocate_mark(som_p, fir_t);
}

/* u3a_relocate_noun(): replace noun with relocation reference, recursively.
*/
void
u3a_relocate_noun(u3_noun *som)
{
  u3_post   old_p, new_p;
  u3_noun     old;
  u3a_cell* cel_u;
  c3_t      fir_t;

  while ( 1 ) {
    old = *som;

    if ( c3y == u3a_is_cat(old) ) return;

    old_p = u3a_to_off(old);

    if ( c3n == u3a_is_cell(old) ) {
      new_p = _pack_relocate(old_p);
      *som = u3a_to_pug(new_p);
      return;
    }

    new_p = _pack_relocate_mark(old_p, &fir_t);
    *som  = u3a_to_pom(new_p);

    if ( !fir_t ) return;

    cel_u = u3to(u3a_cell, old_p);
    u3a_relocate_noun(&(cel_u->hed));
    som   = &(cel_u->tel);
  }
}

/* u3a_mark_mptr(): mark a malloc-allocated ptr for gc.
*/
c3_w
u3a_mark_mptr(void* ptr_v)
{
  return u3a_mark_ptr(ptr_v);
}

/* u3a_marked(): [som] was marked (by u3a_mark_noun() since
**               u3a_mark_init()), without marking it.
*/
c3_t
u3a_marked(u3_noun som)
{
  if ( c3y == u3a_is_cat(som) ) {
    return 1;
  }
  else {
    return _mark_test(u3a_outa(u3a_to_ptr(som)));
  }
}

/* u3a_mark_rptr(): mark a refcounted, word-aligned ptr for gc.
*/
c3_w
u3a_mark_rptr(void* ptr_v)
{
  u3_post som_p = u3a_outa(ptr_v);
  c3_w    siz_w = !(u3C.wag_h & u3o_debug_ram)
                ? _mark_post(som_p)
                : _count_post(som_p, 1);

  return siz_w;
}

/* u3a_mark_noun(): mark a noun for gc.  Produce size.
*/
c3_w
u3a_mark_noun(u3_noun som)
{
  c3_w siz_w = 0;

  while ( 1 ) {
    if ( _(u3a_is_senior(u3R, som)) ) {
      return siz_w;
    }
    else {
      c3_w* dog_w = u3a_to_ptr(som);
      c3_w  new_w = u3a_mark_rptr(dog_w);

      //  size of 0 means "already marked"; skip children
      //
      if ( !new_w ) {
        return siz_w;
      }
      else {
        siz_w += new_w;
        if ( _(u3du(som)) ) {
          siz_w += u3a_mark_noun(u3h(som));
          som = u3t(som);
        }
        else {
          if (  c3_unlikely(u3a_atom_far((u3a_atom*)(void*)dog_w))
             && _ca_far_tal_t
             && (&(u3H->rod_u) == u3R) )
          {
            _ca_far_tally((u3a_atom*)(void*)dog_w);
          }
          return siz_w;
        }
      }
    }
  }
}

/* u3a_count_noun(): count size of pointer.
*/
c3_w
u3a_count_ptr(void* ptr_v)
{
#if 0
  if ( _(u3a_is_north(u3R)) ) {
    if ( !((ptr_v >= u3a_into(u3R->rut_p)) &&
           (ptr_v < u3a_into(u3R->hat_p))) )
    {
      return 0;
    }
  }
  else {
    if ( !((ptr_v >= u3a_into(u3R->hat_p)) &&
           (ptr_v < u3a_into(u3R->rut_p))) )
    {
      return 0;
    }
  }
  {
    u3a_box* box_u  = u3a_botox(ptr_v);
    c3_w     siz_w;

    c3_ws use_ws = (c3_ws)box_u->use_w;

    if ( use_ws == 0 ) {
      fprintf(stderr, "%p is bogus\r\n", ptr_v);
      siz_w = 0;
    }
    else {
      u3_assert(use_ws != 0);

      if ( use_ws < 0 ) {
        siz_w = 0;
      }
      else {
        use_ws = -use_ws;
        siz_w = box_u->siz_w;
      }
      box_u->use_w = (c3_w)use_ws;
    }
    return siz_w;
  }
#endif
  return 0;
}

/* u3a_count_noun(): count size of noun.
*/
c3_w
u3a_count_noun(u3_noun som)
{
  c3_w siz_w = 0;

  while ( 1 ) {
    if ( _(u3a_is_senior(u3R, som)) ) {
      return siz_w;
    }
    else {
      c3_w* dog_w = u3a_to_ptr(som);
      c3_w  new_w = u3a_count_ptr(dog_w);

      if ( 0 == new_w ) {
        return siz_w;
      }
      else {
        siz_w += new_w;
        if ( _(u3du(som)) ) {
          siz_w += u3a_count_noun(u3h(som));
          som = u3t(som);
        }
        else return siz_w;
      }
    }
  }
}

/* u3a_discount_ptr(): clean up after counting a pointer.
*/
c3_w
u3a_discount_ptr(void* ptr_v)
{
#if 0
  if ( _(u3a_is_north(u3R)) ) {
    if ( !((ptr_v >= u3a_into(u3R->rut_p)) &&
           (ptr_v < u3a_into(u3R->hat_p))) )
    {
      return 0;
    }
  }
  else {
    if ( !((ptr_v >= u3a_into(u3R->hat_p)) &&
           (ptr_v < u3a_into(u3R->rut_p))) )
    {
      return 0;
    }
  }
  u3a_box* box_u  = u3a_botox(ptr_v);
  c3_w     siz_w;

  c3_ws use_ws = (c3_ws)box_u->use_w;

  if ( use_ws == 0 ) {
    fprintf(stderr, "%p is bogus\r\n", ptr_v);
    siz_w = 0;
  }
  else {
    u3_assert(use_ws != 0);

    if ( use_ws < 0 ) {
      use_ws = -use_ws;
      siz_w = box_u->siz_w;
    }
    else {
      siz_w = 0;
    }
    box_u->use_w = (c3_w)use_ws;
  }

  return siz_w;
#endif
  return 0;
}

/* u3a_discount_noun(): clean up after counting a noun.
*/
c3_w
u3a_discount_noun(u3_noun som)
{
  c3_w siz_w = 0;

  while ( 1 ) {
    if ( _(u3a_is_senior(u3R, som)) ) {
      return siz_w;
    }
    else {
      c3_w* dog_w = u3a_to_ptr(som);
      c3_w  new_w = u3a_discount_ptr(dog_w);

      if ( 0 == new_w ) {
        return siz_w;
      }
      else {
        siz_w += new_w;
        if ( _(u3du(som)) ) {
          siz_w += u3a_discount_noun(u3h(som));
          som = u3t(som);
        }
        else return siz_w;
      }
    }
  }
}

/* u3a_print_time: print microsecond time.
*/
void
u3a_print_time(c3_c* str_c, c3_c* cap_c, c3_d mic_d)
{
  u3_assert( 0 != str_c );

  c3_w sec_w = (mic_d / 1000000);
  c3_w mec_w = (mic_d % 1000000) / 1000;
  c3_w mic_w = (mic_d % 1000);

  if ( sec_w ) {
    sprintf(str_c, "%s s/%"PRIc3_w".%03"PRIc3_w".%03"PRIc3_w"", cap_c, sec_w, mec_w, mic_w);
  }
  else if ( mec_w ) {
    sprintf(str_c, "%s ms/%"PRIc3_w".%03"PRIc3_w"", cap_c, mec_w, mic_w);
  }
  else {
    sprintf(str_c, "%s \xc2\xb5s/%"PRIc3_w"", cap_c, mic_w);
  }
}

/* u3a_print_memory: print memory amount to file descriptor.
*/
void
u3a_print_memory(FILE* fil_u, c3_c* cap_c, c3_w wor_w)
{
  u3_assert( 0 != fil_u );

  c3_z byt_z = ((c3_z)wor_w * sizeof(c3_w));
  c3_z gib_z = (byt_z / 1000000000);
  c3_z mib_z = (byt_z % 1000000000) / 1000000;
  c3_z kib_z = (byt_z % 1000000) / 1000;
  c3_z bib_z = (byt_z % 1000);

  if ( byt_z ) {
    if ( gib_z ) {
      fprintf(fil_u, "%s: GB/%" PRIc3_z ".%03" PRIc3_z ".%03" PRIc3_z ".%03" PRIc3_z "\r\n",
              cap_c, gib_z, mib_z, kib_z, bib_z);
    }
    else if ( mib_z ) {
      fprintf(fil_u, "%s: MB/%" PRIc3_z ".%03" PRIc3_z ".%03" PRIc3_z "\r\n",
              cap_c, mib_z, kib_z, bib_z);
    }
    else if ( kib_z ) {
      fprintf(fil_u, "%s: KB/%" PRIc3_z ".%03" PRIc3_z "\r\n",
              cap_c, kib_z, bib_z);
    }
    else if ( bib_z ) {
      fprintf(fil_u, "%s: B/%" PRIc3_z "\r\n",
              cap_c, bib_z);
    }
  }
}

/* u3a_print_memory_str: print memory amount to string.
*/
void
u3a_print_memory_str(c3_c* str_c, c3_c* cap_c, c3_w wor_w)
{
  u3_assert( 0 != str_c );

  c3_z byt_z = ((c3_z)wor_w * sizeof(c3_w));
  c3_z gib_z = (byt_z / 1000000000);
  c3_z mib_z = (byt_z % 1000000000) / 1000000;
  c3_z kib_z = (byt_z % 1000000) / 1000;
  c3_z bib_z = (byt_z % 1000);

  if ( byt_z ) {
    if ( gib_z ) {
      sprintf(str_c, "%s: GB/%" PRIc3_z ".%03" PRIc3_z ".%03" PRIc3_z ".%03" PRIc3_z "\r\n",
              cap_c, gib_z, mib_z, kib_z, bib_z);
    }
    else if ( mib_z ) {
      sprintf(str_c, "%s: MB/%" PRIc3_z ".%03" PRIc3_z ".%03" PRIc3_z "\r\n",
              cap_c, mib_z, kib_z, bib_z);
    }
    else if ( kib_z ) {
      sprintf(str_c, "%s: KB/%" PRIc3_z ".%03" PRIc3_z "\r\n",
              cap_c, kib_z, bib_z);
    }
    else if ( bib_z ) {
      sprintf(str_c, "%s: B/%" PRIc3_z "\r\n",
              cap_c, bib_z);
    }
  }
}

/* u3a_maid(): maybe print memory.
*/
c3_w
u3a_maid(FILE* fil_u, c3_c* cap_c, c3_w wor_w)
{
  if ( 0 != fil_u ) {
    u3a_print_memory(fil_u, cap_c, wor_w);
  }
  return wor_w;
}

/* _ca_print_memory(): un-captioned u3a_print_memory().
*/
static void
_ca_print_memory(FILE* fil_u, c3_w byt_w)
{
  c3_w gib_w = (byt_w / 1000000000);
  c3_w mib_w = (byt_w % 1000000000) / 1000000;
  c3_w kib_w = (byt_w % 1000000) / 1000;
  c3_w bib_w = (byt_w % 1000);

  if ( gib_w ) {
    fprintf(fil_u, "GB/%"PRIc3_w".%03"PRIc3_w".%03"PRIc3_w".%03"PRIc3_w"\r\n",
            gib_w, mib_w, kib_w, bib_w);
  }
  else if ( mib_w ) {
    fprintf(fil_u, "MB/%"PRIc3_w".%03"PRIc3_w".%03"PRIc3_w"\r\n", mib_w, kib_w, bib_w);
  }
  else if ( kib_w ) {
    fprintf(fil_u, "KB/%"PRIc3_w".%03"PRIc3_w"\r\n", kib_w, bib_w);
  }
  else {
    fprintf(fil_u, "B/%"PRIc3_w"\r\n", bib_w);
  }
}

/* u3a_quac_free: free quac memory.
*/
void
u3a_quac_free(u3m_quac* qua_u)
{
  c3_w i_w = 0;

  if ( qua_u->qua_u ) {
    while ( qua_u->qua_u[i_w] != NULL ) {
      u3a_quac_free(qua_u->qua_u[i_w]);
      i_w++;
    }
  }
  c3_free(qua_u->nam_c);
  c3_free(qua_u->qua_u);
  c3_free(qua_u);
}

static c3_w
_ca_prof_mark(u3_noun som)
{
  if ( c3y == u3a_is_senior(u3R, som) ) {
    return 0;
  }

  //  marking memory-profile entries under u3o_debug_ram
  //  requires special care to avoid over-incrementing the refcount,
  //  as the entries in the profile are not true roots:
  //  they either belong to arvo or the profile itself.
  //  we measure them here, but account for them elsewhere (subsequently)
  //  from a refcounting standpoint
  //
  u3_post som_p = u3a_to_off(som);
  c3_w    siz_w = !(u3C.wag_h & u3o_debug_ram)
                ? _mark_post(som_p)
                : _count_post(som_p, 2);

  if ( !siz_w ) {
    return 0;
  }

  if ( c3y == u3a_is_cell(som) ) {
    siz_w += u3a_mark_noun(u3h(som));
    siz_w += u3a_mark_noun(u3t(som));
  }

  return siz_w;
}

/* u3a_prof(): mark/measure/print memory profile. RETAIN.
*/
u3m_quac*
u3a_prof(FILE* fil_u, u3_noun mas)
{
  u3m_quac* pro_u = c3_calloc(sizeof(*pro_u));
  u3_noun h_mas, t_mas;

  if ( c3n == u3r_cell(mas, &h_mas, &t_mas) ) {
    fprintf(fil_u, "mistyped mass\r\n");
    c3_free(pro_u);
    return NULL;
  }
  else if ( c3y == u3du(h_mas) ) {
    fprintf(fil_u, "mistyped mass head\r\n");
    {
      c3_c* lab_c = u3m_pretty(h_mas);
      fprintf(fil_u, "h_mas: %s", lab_c);
      c3_free(lab_c);
    }
    c3_free(pro_u);
    return NULL;
  }
  else {

    u3_noun it_mas, tt_mas;

    if ( c3n == u3r_cell(t_mas, &it_mas, &tt_mas) ) {
      fprintf(fil_u, "mistyped mass tail\r\n");
      c3_free(pro_u);
      return NULL;
    }
    else if ( c3y == it_mas ) {
      c3_w siz_w = _ca_prof_mark(tt_mas);
      pro_u->nam_c = u3r_string(h_mas);
      pro_u->siz_w = siz_w*sizeof(c3_w);
      pro_u->qua_u = NULL;
      return pro_u;

    }
    else if ( c3n == it_mas ) {
      pro_u->qua_u = c3_malloc(sizeof(pro_u->qua_u));
      c3_w i_w = 0;
      c3_t bad_t = 0;
      while ( c3y == u3du(tt_mas) ) {
        u3m_quac* new_u = u3a_prof(fil_u, u3h(tt_mas));
        if ( NULL == new_u ) {
          bad_t = 1;
        } else {
          pro_u->qua_u = c3_realloc(pro_u->qua_u, (i_w + 2) * sizeof(pro_u->qua_u));
          pro_u->siz_w += new_u->siz_w;
          pro_u->qua_u[i_w] = new_u;
        }
        tt_mas = u3t(tt_mas);
        i_w++;
      }
      pro_u->qua_u[i_w] = NULL;

      if ( bad_t ) {
        i_w = 0;
        while ( pro_u->qua_u[i_w] != NULL ) {
          u3a_quac_free(pro_u->qua_u[i_w]);
          i_w++;
        }
        c3_free(pro_u->qua_u);
        c3_free(pro_u);
        return NULL;
      } else {
        pro_u->nam_c = u3r_string(h_mas);
        return pro_u;
      }
    }
    else {
      fprintf(fil_u, "mistyped (strange) mass tail\r\n");
      c3_free(pro_u);
      return NULL;
    }
  }
}


/* u3a_print_quac: print a memory report.
*/

void
u3a_print_quac(FILE* fil_u, c3_h den_h, u3m_quac* mas_u)
{
  u3_assert( 0 != fil_u );

  if ( mas_u->siz_w ) {
    fprintf(fil_u, "%*s%s: ", den_h, "", mas_u->nam_c);

    if ( mas_u->qua_u == NULL ) {
      _ca_print_memory(fil_u, mas_u->siz_w);
    } else {
      fprintf(fil_u, "\r\n");
      c3_w i_w = 0;
      while ( mas_u->qua_u[i_w] != NULL ) {
        u3a_print_quac(fil_u, den_h+2, mas_u->qua_u[i_w]);
        i_w++;
      }
      fprintf(fil_u, "%*s--", den_h, "");
      _ca_print_memory(fil_u, mas_u->siz_w);
    }
  }
}

/* u3a_mark_road(): mark ad-hoc persistent road structures.
*/
u3m_quac*
u3a_mark_road()
{
  u3m_quac** qua_u = c3_malloc(sizeof(*qua_u) * 19);

  qua_u[0] = c3_calloc(sizeof(*qua_u[0]));
  qua_u[0]->nam_c = strdup("namespace");
  qua_u[0]->siz_w = u3a_mark_noun(u3R->ski.gul) * sizeof(c3_w);

  qua_u[1] = c3_calloc(sizeof(*qua_u[1]));
  qua_u[1]->nam_c = strdup("trace stack");
  qua_u[1]->siz_w = u3a_mark_noun(u3R->bug.tax) * sizeof(c3_w);

  qua_u[2] = c3_calloc(sizeof(*qua_u[2]));
  qua_u[2]->nam_c = strdup("trace buffer");
  qua_u[2]->siz_w = u3a_mark_noun(u3R->bug.mer) * sizeof(c3_w);

  qua_u[3] = c3_calloc(sizeof(*qua_u[3]));
  qua_u[3]->nam_c = strdup("profile batteries");
  qua_u[3]->siz_w = u3a_mark_noun(u3R->pro.don) * sizeof(c3_w);

  qua_u[4] = c3_calloc(sizeof(*qua_u[4]));
  qua_u[4]->nam_c = strdup("profile doss");
  qua_u[4]->siz_w = u3a_mark_noun(u3R->pro.day) * sizeof(c3_w);

  qua_u[5] = c3_calloc(sizeof(*qua_u[5]));
  qua_u[5]->nam_c = strdup("new profile trace");
  qua_u[5]->siz_w = u3a_mark_noun(u3R->pro.trace) * sizeof(c3_w);

  qua_u[6] = c3_calloc(sizeof(*qua_u[6]));
  qua_u[6]->nam_c = strdup("transient memoization cache");
  qua_u[6]->siz_w = u3h_mark_tot(u3R->cax.har_p) * sizeof(c3_w);

  qua_u[7] = c3_calloc(sizeof(*qua_u[7]));
  qua_u[7]->nam_c = strdup("persistent memoization cache");
  {
    u3h_mass mas_u = {0};
    u3h_mark(u3R->cax.per_p, &mas_u);

    u3m_quac** mua_u = c3_malloc(sizeof(*mua_u) * 5);

    mua_u[0] = c3_calloc(sizeof(*mua_u[0]));
    mua_u[0]->nam_c = strdup("keys");
    mua_u[0]->siz_w = mas_u.key_w * sizeof(c3_w);

    mua_u[1] = c3_calloc(sizeof(*mua_u[1]));
    mua_u[1]->nam_c = strdup("vals");
    mua_u[1]->siz_w = mas_u.val_w * sizeof(c3_w);

    mua_u[2] = c3_calloc(sizeof(*mua_u[2]));
    mua_u[2]->nam_c = strdup("pairs");
    mua_u[2]->siz_w = mas_u.kev_w * sizeof(c3_w);

    mua_u[3] = c3_calloc(sizeof(*mua_u[3]));
    mua_u[3]->nam_c = strdup("nodes");
    mua_u[3]->siz_w = mas_u.nod_w * sizeof(c3_w);

    mua_u[4] = NULL;

    qua_u[7]->qua_u = mua_u;
    qua_u[7]->siz_w = (mas_u.key_w + mas_u.val_w + mas_u.kev_w + mas_u.nod_w) * sizeof(c3_w);
  }

  qua_u[8] = c3_calloc(sizeof(*qua_u[8]));
  qua_u[8]->nam_c = strdup("page directory");
  qua_u[8]->siz_w = ( u3R->hep.pag_p )
                  ? u3a_mark_ptr(u3a_into(u3R->hep.pag_p)) * sizeof(c3_w)
                  : 0;

  qua_u[9] = c3_calloc(sizeof(*qua_u[9]));
  qua_u[9]->nam_c = strdup("cell pool");

  {
    u3_post *cel_p;
    c3_w     cel_w = 0;

    if ( u3R->cel.cel_p ) {
      cel_p  = u3to(u3_post, u3R->cel.cel_p);
      cel_w += u3a_mark_ptr(cel_p);

      for ( c3_w i_w = 0; i_w < u3R->cel.hav_w; i_w++ ) {
        cel_w += u3a_mark_ptr(u3a_into(cel_p[i_w]));
      }

      //  and the cells set aside for a bail (u3a_cell_spare())
      //
      for ( c3_w i_w = 0; i_w < u3a_cell_spare_no; i_w++ ) {
        if ( cel_p[u3a_cell_cap + i_w] ) {
          cel_w += u3a_mark_ptr(u3a_into(cel_p[u3a_cell_cap + i_w]));
        }
      }
    }

    qua_u[9]->siz_w = cel_w * sizeof(c3_w);
  }

  qua_u[10] = c3_calloc(sizeof(*qua_u[10]));
  qua_u[10]->nam_c = strdup("free list");

  {
    u3a_dell *fre_u = u3tn(u3a_dell, u3R->hep.fre_p);
    c3_w      fre_w = 0;

    while ( fre_u ) {
      fre_w += u3a_mark_ptr(fre_u);
      fre_u  = u3tn(u3a_dell, fre_u->nex_p);
    }

    if ( u3R->hep.cac_p ) {
      fre_w += u3a_mark_ptr(u3a_into(u3R->hep.cac_p));
    }

    qua_u[10]->siz_w = fre_w * sizeof(c3_w);
  }

  //  sized below, once everything is marked
  //
  qua_u[11] = c3_calloc(sizeof(*qua_u[11]));
  qua_u[11]->nam_c = strdup("metadata");

  qua_u[12] = c3_calloc(sizeof(*qua_u[12]));
  qua_u[12]->nam_c = strdup("loop hint set");
  {
    u3h_mass mas_u = {0};
    u3h_mark(u3R->lop_p, &mas_u);

    u3m_quac** mua_u = c3_malloc(sizeof(*mua_u) * 5);

    mua_u[0] = c3_calloc(sizeof(*mua_u[0]));
    mua_u[0]->nam_c = strdup("keys");
    mua_u[0]->siz_w = mas_u.key_w * sizeof(c3_w);

    mua_u[1] = c3_calloc(sizeof(*mua_u[1]));
    mua_u[1]->nam_c = strdup("vals");
    mua_u[1]->siz_w = mas_u.val_w * sizeof(c3_w);

    mua_u[2] = c3_calloc(sizeof(*mua_u[2]));
    mua_u[2]->nam_c = strdup("pairs");
    mua_u[2]->siz_w = mas_u.kev_w * sizeof(c3_w);

    mua_u[3] = c3_calloc(sizeof(*mua_u[3]));
    mua_u[3]->nam_c = strdup("nodes");
    mua_u[3]->siz_w = mas_u.nod_w * sizeof(c3_w);

    mua_u[4] = NULL;

    qua_u[12]->qua_u = mua_u;
    qua_u[12]->siz_w = (mas_u.key_w + mas_u.val_w + mas_u.kev_w + mas_u.nod_w) * sizeof(c3_w);
  }
  
  qua_u[13] = c3_calloc(sizeof(*qua_u[13]));
  qua_u[13]->nam_c = strdup("timer stack");
  qua_u[13]->siz_w = u3a_mark_noun(u3R->tim) * sizeof(c3_w);
  
  qua_u[14] = c3_calloc(sizeof(*qua_u[14]));
  qua_u[14]->nam_c = strdup("ford memoization cache");
  {
    u3h_mass mas_u = {0};
    u3h_mark(u3R->cax.for_p, &mas_u);

    u3m_quac** mua_u = c3_malloc(sizeof(*mua_u) * 5);

    mua_u[0] = c3_calloc(sizeof(*mua_u[0]));
    mua_u[0]->nam_c = strdup("keys");
    mua_u[0]->siz_w = mas_u.key_w * sizeof(c3_w);

    mua_u[1] = c3_calloc(sizeof(*mua_u[1]));
    mua_u[1]->nam_c = strdup("vals");
    mua_u[1]->siz_w = mas_u.val_w * sizeof(c3_w);

    mua_u[2] = c3_calloc(sizeof(*mua_u[2]));
    mua_u[2]->nam_c = strdup("pairs");
    mua_u[2]->siz_w = mas_u.kev_w * sizeof(c3_w);

    mua_u[3] = c3_calloc(sizeof(*mua_u[3]));
    mua_u[3]->nam_c = strdup("nodes");
    mua_u[3]->siz_w = mas_u.nod_w * sizeof(c3_w);

    mua_u[4] = NULL;

    qua_u[14]->qua_u = mua_u;
    qua_u[14]->siz_w = (mas_u.key_w + mas_u.val_w + mas_u.kev_w + mas_u.nod_w) * sizeof(c3_w);
  }

  qua_u[15] = c3_calloc(sizeof(*qua_u[15]));
  qua_u[15]->nam_c = strdup("hashconsing table");
  {
    u3h_mass mas_u = {0};
    u3h_mark(u3R->dup_p, &mas_u);

    u3m_quac** mua_u = c3_malloc(sizeof(*mua_u) * 5);

    mua_u[0] = c3_calloc(sizeof(*mua_u[0]));
    mua_u[0]->nam_c = strdup("keys");
    mua_u[0]->siz_w = mas_u.key_w * sizeof(c3_w);

    mua_u[1] = c3_calloc(sizeof(*mua_u[1]));
    mua_u[1]->nam_c = strdup("vals");
    mua_u[1]->siz_w = mas_u.val_w * sizeof(c3_w);

    mua_u[2] = c3_calloc(sizeof(*mua_u[2]));
    mua_u[2]->nam_c = strdup("pairs");
    mua_u[2]->siz_w = mas_u.kev_w * sizeof(c3_w);

    mua_u[3] = c3_calloc(sizeof(*mua_u[3]));
    mua_u[3]->nam_c = strdup("nodes");
    mua_u[3]->siz_w = mas_u.nod_w * sizeof(c3_w);

    mua_u[4] = NULL;

    qua_u[15]->qua_u = mua_u;
    qua_u[15]->siz_w = (mas_u.key_w + mas_u.val_w + mas_u.kev_w + mas_u.nod_w) * sizeof(c3_w);
  }

  qua_u[16] = c3_calloc(sizeof(*qua_u[16]));
  qua_u[16]->nam_c = strdup("lose list");
  qua_u[16]->siz_w = u3a_lose_mark() * sizeof(c3_w);

  qua_u[17] = c3_calloc(sizeof(*qua_u[17]));
  qua_u[17]->nam_c = strdup("far files");
  qua_u[17]->siz_w = u3R->far_p
                   ? u3a_mark_ptr(u3a_into(u3R->far_p)) * sizeof(c3_w)
                   : 0;

  qua_u[18] = NULL;

  //  marking a chunk can mark its page's metadata, so add it up last
  //
  {
    c3_w wee_w = 0;

    for ( c3_w i_w = 0; i_w < u3a_crag_no; i_w++ ) {
      wee_w += u3a_Mark.wee_w[i_w];
    }

    qua_u[11]->siz_w = wee_w * sizeof(c3_w);
  }

  c3_w sum_w = 0;
  for (c3_w i_w = 0; qua_u[i_w]; i_w++) {
    sum_w += qua_u[i_w]->siz_w;
  }

  u3m_quac* tot_u = c3_malloc(sizeof(*tot_u));
  tot_u->nam_c = strdup("total road stuff");
  tot_u->siz_w = sum_w;
  tot_u->qua_u = qua_u;

  return tot_u;
}

/* u3a_reclaim(): clear ad-hoc persistent caches to reclaim memory.
*/
void
u3a_reclaim(void)
{
  //  clear the memoization cache
  //
  u3e_Phase = u3e_pha_rec_memo;
  u3h_free(u3R->cax.har_p);
  u3R->cax.har_p = u3h_new();
}

/* u3a_rewrite_compact(): rewrite pointers in ad-hoc persistent road structures.
*/
void
u3a_rewrite_compact(void)
{
  //  XX relocate cel_p
  u3a_relocate_noun(&(u3R->ski.gul));
  u3a_relocate_noun(&(u3R->bug.tax));
  u3a_relocate_noun(&(u3R->bug.mer));
  u3a_relocate_noun(&(u3R->pro.don));
  u3a_relocate_noun(&(u3R->pro.day));
  u3a_relocate_noun(&(u3R->pro.trace));
  u3a_relocate_noun(&(u3R->tim));
  u3h_relocate(&(u3R->cax.har_p));
  u3h_relocate(&(u3R->cax.per_p));
  u3h_relocate(&(u3R->cax.for_p));
  u3h_relocate(&(u3R->lop_p));
  u3h_relocate(&(u3R->dup_p));

  if ( u3R->far_p ) {
    c3_t fir_t;

    u3R->far_p = u3a_mark_relocate_post(u3R->far_p, &fir_t);
  }
}

/* u3a_idle(): measure free-lists in [rod_u]
*/
c3_w
u3a_idle(u3a_road* rod_u)
{
  //  XX ignores argument
  c3_w pag_w = _idle_pages();
  if ( (u3C.wag_h & u3o_verbose) && pag_w ) {
    fprintf(stderr, "loom: idle %"PRIc3_w" complete pages\r\n", pag_w);
  }
  return (pag_w << u3a_page) + _idle_words();
}

void
u3a_ream(void)
{
  _poison_pages();
  _poison_words();

  //  XX enable behind flag
  // _sane_dell();
}

void
u3a_wait(void)
{
  _unpoison_words();
}

void
u3a_dash(void)
{
  _poison_words();
}

/* u3a_sweep(): sweep a fully marked road.
*/
c3_w
u3a_sweep(void)
{
  c3_w siz_w = !(u3C.wag_h & u3o_debug_ram)
               ? _sweep_directory()
               : _sweep_counts();

  //  leaked nouns are freed without u3a_lose(), so the home-road
  //  hashcons set may refer to them
  //
  if ( _sweep_leq_w && (&(u3H->rod_u) == u3R) ) {
    u3m_sole_ream();
  }

  //  a far file miscounted is a leak, or worse
  //
  if ( _ca_far_tal_t && (&(u3H->rod_u) == u3R) ) {
    _sweep_leq_w += _ca_far_audit();
  }

  return siz_w;
}

/* u3a_sweep_quiet(): u3a_sweep(), without logging the words it frees as
**                    leaks or whose counts it repairs (still logged per
**                    box with u3o_verbose).
*/
c3_w
u3a_sweep_quiet(void)
{
  c3_w siz_w;

  _sweep_qui_t = 1;
  siz_w = u3a_sweep();
  _sweep_qui_t = 0;
  return siz_w;
}

/* u3a_sweep_leaked(): words the last sweep found leaked, and freed.
*/
c3_w
u3a_sweep_leaked(void)
{
  return _sweep_leq_w;
}

/* u3a_pack_seek(): sweep the heap, modifying boxes to record new addresses.
*/
void
u3a_pack_seek(u3a_road* rod_u)
{
  u3a_pack_init();

  //  XX clear cell pool on inner roads?

  //  XX use road argument
  _pack_seek();
  _pack_relocate_heap();
}

/* u3a_pack_move(): sweep the heap, moving boxes to new addresses.
*/
void
u3a_pack_move(u3a_road* rod_u)
{
  //  XX use road argument
  _pack_move();

  u3a_pack_done();

  u3_post old_p = u3R->hat_p;

  //  XX move me?
  //
  u3R->hat_p = u3R->rut_p + (u3R->hep.dir_ws * (c3_ws)(u3R->hep.len_w << u3a_page));

  u3a_drop_heap(old_p, u3R->hat_p);
}

#if 0
/* _ca_detect(): in u3a_detect().
*/
static c3_d
_ca_detect(u3p(u3h_root) har_p, u3_noun fum, u3_noun som, c3_d axe_d)
{
  while ( 1 ) {
    if ( som == fum ) {
      return axe_d;
    }
    else if ( !_(u3du(fum)) || (u3_none != u3h_get(har_p, fum)) ) {
      return 0;
    }
    else {
      c3_d eax_d;

      u3h_put(har_p, fum, 0);

      if ( 0 != (eax_d = _ca_detect(har_p, u3h(fum), som, 2ULL * axe_d)) ) {
        return c3y;
      }
      else {
        fum = u3t(fum);
        axe_d = (2ULL * axe_d) + 1;
      }
    }
  }
}

/* u3a_detect(): for debugging, check if (som) is referenced from (fum).
**
** (som) and (fum) are both RETAINED.
*/
c3_d
u3a_detect(u3_noun fum, u3_noun som)
{
  u3p(u3h_root) har_p = u3h_new();
  c3_o          ret_o;

  ret_o = _ca_detect(har_p, fum, som, 1);
  u3h_free(har_p);

  return ret_o;
}
#endif

#ifdef U3_MEMORY_DEBUG
/* u3a_lush(): leak push.
*/
c3_w
u3a_lush(c3_w lab_w)
{
  c3_w cod_w = u3_Code;

  u3_Code = lab_w;
  return cod_w;
}

/* u3a_lop(): leak pop.
*/
void
u3a_lop(c3_w lab_w)
{
  u3_Code = lab_w;
}
#else
/* u3a_lush(): leak push.
*/
c3_w
u3a_lush(c3_w lab_w)
{
  return 0;
}

/* u3a_lop(): leak pop.
*/
void
u3a_lop(c3_w lab_w)
{
}
#endif

/* u3a_walk_fore(): preorder traversal, visits ever limb of a noun.
**
**   cells are visited *before* their heads and tails
**   and can shortcircuit traversal by returning [c3n]
*/
void
u3a_walk_fore(u3_noun    a,
              void*      ptr_v,
              void     (*pat_f)(u3_atom, void*),
              c3_o     (*cel_f)(u3_noun, void*))
{
  u3_noun*   top;
  u3a_pile pil_u;

  //  initialize stack control; push argument
  //
  u3a_pile_prep(&pil_u, sizeof(u3_noun), alignof(u3_noun));
  top  = u3a_push(&pil_u);
  *top = a;

  while ( c3n == u3a_pile_done(&pil_u) ) {
    //  visit an atom, then pop the stack
    //
    if ( c3y == u3a_is_atom(a) ) {
      pat_f(a, ptr_v);
      top = u3a_pop(&pil_u);
    }
    //  vist a cell, if c3n, pop the stack
    //
    else if ( c3n == cel_f(a, ptr_v) ) {
      top = u3a_pop(&pil_u);
    }
    //  otherwise, push the tail and continue into the head
    //
    else {
      *top = u3t(a);
      top  = u3a_push(&pil_u);
      *top = u3h(a);
    }

    a = *top;
  }
}

/* u3a_string(): `a` as an on-loom c-string.
*/
c3_c*
u3a_string(u3_atom a)
{
  c3_w  met_w = u3r_met(3, a);
  c3_c* str_c = u3a_malloc(met_w + 1);

  u3r_bytes(0, met_w, (c3_y*)str_c, a);
  str_c[met_w] = 0;
  return str_c;
}

/* u3a_loom_sane(): sanity checks the state of the loom for obvious corruption
 */
void
u3a_loom_sane(void)
{
}
