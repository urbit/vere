/*  cue's backreferences, by rank.
**
**    NB: static functions, for serial.c only.
**
**    a backreference names the bit position at which a noun began.
**    every token of the input has a slot, in the order the tokens
**    begin, and a slot holds its noun once the noun is whole. the
**    positions are a bitmap: a page is 512 bits of the input, with a
**    bit set where a token begins, and the slot of a position is its
**    page's first slot plus the bits set before it in the page.
**    nothing is hashed, so a lookup costs the same wherever the
**    positions fall, and the input can't choose what it costs.
**
**    pages are made as tokens arrive, so in order. the page of a
**    position is at its number, up to the first page that no token
**    begins in (an atom longer than a page covers some). from there on
**    it is found by a trie over its number, less the number of the
**    first page after that gap: six bits a tier, ten tiers at most,
**    a node being the bitmap of its children and the index of the
**    first (a poptrie: Asai and Ohara,
**    https://doi.org/10.1145/2785956.2787474). children are made in
**    order too, so a node's are next to each other in the tier below.
**
**    a slot holds its noun without a reference of its own: a whole
**    noun is held by the result, or by a frame of the cue that waits
**    for its tail.
**
**    a cue that can read its input twice, and is long enough to be
**    worth it (u3s_Cue_two, serial.c), first ([map_d]) marks what
**    the backreferences name, and then keeps only the tokens that
**    begin in what is marked: a bit of the map for each 16 bits of
**    input. a large jam refers back to few of its tokens (a twentieth
**    of a rock's, or of a pill's), and a token that isn't kept has
**    no slot (it is written to slot 0, which nothing reads). the
**    kept tokens' positions are in order: their low 16 bits, and for
**    each block of 2^16 bits of input the first kept token at or
**    after it. a lookup is a search of its block, of at most 32,768
**    positions (a token is two bits at least). the map and the
**    directory are in the yards under the slots and the positions,
**    which grow as the slots and pages do.
**
**    a small input's tables are the ones in the struct. past that:
**
**      - the slots are in the scratch yard and the pages in the
**        result yard (see crib.h), where each grows in place: both are
**        made in order and only grow at the end. the larger table goes
**        in the larger yard: where the input is dense with tokens the
**        slots are, a noun for each token (up to 16 bytes for each byte
**        of input at 32 bits, 32 at 64), against at most 1.5 bytes of
**        pages (96 bytes for each 512 bits that a token begins in). the
**        cue is a scope of each yard, on any road. past a yard's
**        ceiling, a cue on an inner road is a %meme; at home, where
**        nothing unwinds, the table moves off the loom.
**      - the tiers, small and made only past a gap, double: on the
**        road's heap on an inner road, where a bail leaves them to the
**        road; off the loom at home ([ext_t]), where the heap is the
**        image.
*/

#ifndef U3_CUE_RANK_H
#define U3_CUE_RANK_H

#include "c3/c3.h"
#include "allocate.h"
#include "manage.h"
#include "crib.h"

#define _CS_RANK_NONE   c3_w_max
#define _CS_RANK_TIERS  10
#define _CS_RANK_GRAN   4       //  log2 of the bits of input a map bit covers
#define _CS_RANK_BLOK   16      //  log2 of the bits of input a block covers

/* _cs_rank_page: the tokens that begin in 512 bits of the input.
*/
typedef struct {
  c3_d num_d;     //  page number: a position over 512
  c3_d bit_d[8];  //  the positions at which a token begins
  c3_w bas_w;     //  the slot of the first
  c3_s bef_s[8];  //  tokens of the page before each word
} _cs_rank_page;

/* _cs_rank_node: a node of the trie.
*/
typedef struct {
  c3_d bit_d;     //  the children there are, of 64
  c3_w bas_w;     //  the first: a node of the tier below, or a page
} _cs_rank_node;

/* _cs_rank_tier: the nodes at one height, in order.
*/
typedef struct {
  _cs_rank_node* nod_u;
  c3_w           len_w;
  c3_w           cap_w;
} _cs_rank_tier;

/* _cs_rank: the nouns of a cue, by the position each began at.
*/
typedef struct {
  _cs_rank_page* pag_u;                   //  pages, in order
  u3_noun*       sot;                     //  slots, in order
  c3_w           pal_w;                   //  pages
  c3_w           pac_w;                   //  room for pages
  c3_w           sol_w;                   //  slots
  c3_w           soc_w;                   //  room for slots
  c3_d           fir_d;                   //  first page after the first gap
  c3_w           den_w;                   //  pages before that gap
  c3_w           hei_w;                   //  tiers; 0 until there is a gap
  c3_w           tie_w;                   //  tiers that have had a table
  c3_t           ext_t;                   //  the tables are off the loom
  c3_t           iny_t[2];                //  slots, pages: in a yard now
  c3_z           end_z[2];                //  that yard's end under them
  _cs_rank_tier  tir_u[_CS_RANK_TIERS];
  _cs_rank_page  lop_u[2];
  u3_noun        los[32];
  //  two passes: positions in place of pages
  //
  c3_d*          map_d;                   //  what's referred to, or 0
  c3_w*          dir_w;                   //  blocks' first kept tokens
  c3_w           dil_w;                   //  blocks that have one so far
  c3_s*          low_s;                   //  kept positions, low bits:
                                          //  room for as many as slots
  c3_z           mae_z[2];                //  the yards' ends under both
  c3_s           lol_s[32];
} _cs_rank;

/* _cs_rank_init(): no nouns, in the struct's own tables.
*/
static void
_cs_rank_init(_cs_rank* ran_u, c3_t ext_t)
{
  ran_u->pag_u = ran_u->lop_u;
  ran_u->sot   = ran_u->los;
  ran_u->pal_w = 0;
  ran_u->pac_w = sizeof(ran_u->lop_u) / sizeof(ran_u->lop_u[0]);
  ran_u->sol_w = 0;
  ran_u->soc_w = sizeof(ran_u->los) / sizeof(ran_u->los[0]);
  ran_u->fir_d = 0;
  ran_u->den_w = 0;
  ran_u->hei_w = 0;
  ran_u->tie_w = 0;
  ran_u->ext_t = ext_t;
  ran_u->iny_t[0] = ran_u->iny_t[1] = 0;
  ran_u->map_d = 0;
}

/* _cs_rank_yard(): the yard of table [tab_w]: 0 slots, 1 pages.
*/
static inline u3a_yard*
_cs_rank_yard(c3_w tab_w)
{
  return tab_w ? &u3a_Yard_res : &u3a_Yard_wok;
}

/* _cs_rank_free(): free a table, unless it is one in the struct.
*/
static inline void
_cs_rank_free(_cs_rank* ran_u, void* tab_v, void* loc_v)
{
  if ( tab_v && (tab_v != loc_v) ) {
    if ( ran_u->ext_t ) {
      c3_free(tab_v);
    }
    else {
      u3a_free(tab_v);
    }
  }
}

/* _cs_rank_done(): free the tables.
*/
static void
_cs_rank_done(_cs_rank* ran_u)
{
  c3_w i_w;

  for ( i_w = 0; i_w < ran_u->tie_w; i_w++ ) {
    _cs_rank_free(ran_u, ran_u->tir_u[i_w].nod_u, 0);
  }
  if ( ran_u->iny_t[1] ) {
    u3a_yard_back(_cs_rank_yard(1), ran_u->end_z[1]);
    ran_u->iny_t[1] = 0;
  }
  else if ( ran_u->map_d ) {
    _cs_rank_free(ran_u, ran_u->low_s, ran_u->lol_s);
  }
  else {
    _cs_rank_free(ran_u, ran_u->pag_u, ran_u->lop_u);
  }
  if ( ran_u->iny_t[0] ) {
    u3a_yard_back(_cs_rank_yard(0), ran_u->end_z[0]);
    ran_u->iny_t[0] = 0;
  }
  else {
    _cs_rank_free(ran_u, ran_u->sot, ran_u->los);
  }
  if ( ran_u->map_d ) {
    u3a_yard_back(_cs_rank_yard(1), ran_u->mae_z[1]);
    u3a_yard_back(_cs_rank_yard(0), ran_u->mae_z[0]);
    ran_u->map_d = 0;
  }
}

/* _cs_rank_twice(): two passes over [len_d] bits of input: the map
**                   and the directory, empty, in the yards. 0 if they
**                   don't fit there: one pass then.
*/
static c3_t
_cs_rank_twice(_cs_rank* ran_u, c3_d len_d)
{
  c3_d  maw_d = (len_d >> (_CS_RANK_GRAN + 6)) + 1;
  c3_d  dic_d = (len_d >> _CS_RANK_BLOK) + 1;
  c3_z  wok_z = u3a_yard_here(&u3a_Yard_wok);
  c3_z  res_z = u3a_yard_here(&u3a_Yard_res);
  void* map_v;
  void* dir_v;

  //  the directory counts kept tokens in a word, as the slots do
  //
  if (  (dic_d > c3_w_max)
     || (maw_d > (u3a_yard_room(&u3a_Yard_wok, alignof(c3_d)) / sizeof(c3_d)))
     || (dic_d > (u3a_yard_room(&u3a_Yard_res, alignof(c3_d)) / sizeof(c3_w))) )
  {
    return 0;
  }

  map_v = u3a_yard_take(&u3a_Yard_wok, maw_d * sizeof(c3_d), alignof(c3_d));
  dir_v = map_v
        ? u3a_yard_take(&u3a_Yard_res, dic_d * sizeof(c3_w), alignof(c3_d))
        : 0;

  if ( !dir_v ) {
    u3a_yard_back(&u3a_Yard_wok, wok_z);
    return 0;
  }

  memset(map_v, 0, maw_d * sizeof(c3_d));

  ran_u->map_d = map_v;
  ran_u->dir_w = dir_v;
  ran_u->dil_w = 0;
  ran_u->low_s = ran_u->lol_s;
  ran_u->mae_z[0] = wok_z;
  ran_u->mae_z[1] = res_z;

  //  slot 0 takes what isn't kept
  //
  ran_u->sol_w = 1;

  return 1;
}

/* _cs_rank_mark(): a backreference names [bit_d].
*/
static inline void
_cs_rank_mark(_cs_rank* ran_u, c3_d bit_d)
{
  bit_d >>= _CS_RANK_GRAN;
  ran_u->map_d[bit_d >> 6] |= (c3_d)1 << (bit_d & 63);
}

/* _cs_rank_yard_wide(): table [tab_w] in its yard, with room for
**                       [new_w] entries: in place if it is there, else
**                       a copy of the [len_w] in [old_v]. 0 if the
**                       yard has no room.
*/
static void*
_cs_rank_yard_wide(_cs_rank* ran_u,
                   c3_w      tab_w,
                   void*     old_v,
                   c3_w      len_w,
                   c3_w      cap_w,
                   c3_w      new_w,
                   c3_z      wid_z)
{
  u3a_yard* yar_u = _cs_rank_yard(tab_w);
  void*     new_v;

  if ( !ran_u->iny_t[tab_w] ) {
    c3_z end_z = u3a_yard_here(yar_u);

    new_v = u3a_yard_take(yar_u, (c3_z)new_w * wid_z, alignof(c3_d));

    if ( new_v ) {
      memcpy(new_v, old_v, (c3_z)len_w * wid_z);
      ran_u->iny_t[tab_w] = 1;
      ran_u->end_z[tab_w] = end_z;
    }
    return new_v;
  }

  new_v = u3a_yard_take(yar_u, (c3_z)(new_w - cap_w) * wid_z, alignof(c3_d));

  if ( !new_v ) {
    return 0;
  }

  //  nothing else grows in the yard while the cue does
  //
  u3_assert( new_v == ((c3_y*)old_v + ((c3_z)cap_w * wid_z)) );
  return old_v;
}

/* _cs_rank_wide(): table [old_v], [len_w] entries of [wid_z] bytes,
**                  with twice the room: 0 if that many can't be
**                  counted (off the loom; on it, a %meme).
*/
static void*
_cs_rank_wide(_cs_rank* ran_u,
              c3_w      tab_w,
              void*     old_v,
              void*     loc_v,
              c3_w      len_w,
              c3_w*     cap_w,
              c3_z      wid_z)
{
  c3_w  new_w = *cap_w ? (2 * *cap_w) : 4;
  void* new_v;

  if ( *cap_w > (c3_w_max / 2) ) {
    if ( !ran_u->ext_t ) {
      u3m_bail(c3__meme);
    }
    return 0;
  }

  //  slots and pages in their yards, until one has no room: then a
  //  %meme on an inner road, and off the loom at home
  //
  if ( tab_w < 2 ) {
    if ( ran_u->iny_t[tab_w] || (old_v == loc_v) ) {
      new_v = _cs_rank_yard_wide(ran_u, tab_w, old_v, len_w,
                                 *cap_w, new_w, wid_z);
      if ( new_v ) {
        *cap_w = new_w;
        return new_v;
      }
      if ( !ran_u->ext_t ) {
        u3m_bail(c3__meme);
        return 0;
      }
    }

    if ( ran_u->iny_t[tab_w] ) {
      new_v = c3_malloc((c3_z)new_w * wid_z);
      memcpy(new_v, old_v, (c3_z)len_w * wid_z);
      u3a_yard_back(_cs_rank_yard(tab_w), ran_u->end_z[tab_w]);
      ran_u->iny_t[tab_w] = 0;
      *cap_w = new_w;
      return new_v;
    }
  }

  new_v = ran_u->ext_t
        ? c3_malloc((c3_z)new_w * wid_z)
        : u3a_malloc((c3_z)new_w * wid_z);

  if ( len_w ) {
    memcpy(new_v, old_v, (c3_z)len_w * wid_z);
  }

  _cs_rank_free(ran_u, old_v, loc_v);
  *cap_w = new_w;

  return new_v;
}

/* _cs_rank_tier_new(): tier [tir_w], the next one up, with no nodes.
*/
static inline void
_cs_rank_tier_new(_cs_rank* ran_u, c3_w tir_w)
{
  if ( tir_w == ran_u->tie_w ) {
    ran_u->tir_u[tir_w] = (_cs_rank_tier){ 0, 0, 0 };
    ran_u->tie_w++;
  }
  ran_u->tir_u[tir_w].len_w = 0;
}

/* _cs_rank_node_new(): another node in tier [tir_w].
*/
static c3_t
_cs_rank_node_new(_cs_rank* ran_u, c3_w tir_w, c3_d bit_d, c3_w bas_w)
{
  _cs_rank_tier* tir_u = &ran_u->tir_u[tir_w];

  if ( tir_u->len_w == tir_u->cap_w ) {
    void* new_v = _cs_rank_wide(ran_u, 2, tir_u->nod_u, 0, tir_u->len_w,
                                &tir_u->cap_w, sizeof(*tir_u->nod_u));
    if ( !new_v ) {
      return 0;
    }
    tir_u->nod_u = new_v;
  }

  tir_u->nod_u[tir_u->len_w++] = (_cs_rank_node){ bit_d, bas_w };
  return 1;
}

/* _cs_rank_gap(): page [num_d], the [pag_w]th, is not at its number.
**                 [pre_d] is the number of the page before it.
*/
static __attribute__((noinline)) c3_t
_cs_rank_gap(_cs_rank* ran_u, c3_d num_d, c3_d pre_d, c3_w pag_w)
{
  c3_d key_d, las_d;
  c3_w bas_w = pag_w;
  c3_w tir_w;

  //  the first gap: the trie is one node, of this page
  //
  if ( !ran_u->hei_w ) {
    ran_u->fir_d = num_d;
    ran_u->den_w = pag_w;
    ran_u->hei_w = 1;
    _cs_rank_tier_new(ran_u, 0);
    return _cs_rank_node_new(ran_u, 0, 1, pag_w);
  }

  key_d = num_d - ran_u->fir_d;
  las_d = pre_d - ran_u->fir_d;

  //  a number past what the tiers hold: a new root, of the old one
  //
  while (  (ran_u->hei_w < _CS_RANK_TIERS)
        && (key_d >> (6 * ran_u->hei_w)) )
  {
    c3_w top_w = ran_u->hei_w++;

    _cs_rank_tier_new(ran_u, top_w);

    if ( !_cs_rank_node_new(ran_u, top_w, 1, 0) ) {
      return 0;
    }
  }

  //  from the pages up: a new node in each tier, until the one where
  //  this page and the last have a node in common
  //
  for ( tir_w = 0; tir_w < ran_u->hei_w; tir_w++ ) {
    _cs_rank_tier* tir_u = &ran_u->tir_u[tir_w];
    c3_d           bit_d = (c3_d)1 << (key_d & 63);

    key_d >>= 6;
    las_d >>= 6;

    if ( key_d == las_d ) {
      tir_u->nod_u[tir_u->len_w - 1].bit_d |= bit_d;
      return 1;
    }
    else {
      c3_w new_w = tir_u->len_w;

      if ( !_cs_rank_node_new(ran_u, tir_w, bit_d, bas_w) ) {
        return 0;
      }
      bas_w = new_w;
    }
  }

  //  a position is 62 bits at most, so a page number is 53
  //
  return 0;
}

/* _cs_rank_page_new(): another page, [num_d].
*/
static __attribute__((noinline)) c3_t
_cs_rank_page_new(_cs_rank* ran_u, c3_d num_d)
{
  c3_w pag_w;

  if ( ran_u->pal_w == ran_u->pac_w ) {
    void* new_v = _cs_rank_wide(ran_u, 1, ran_u->pag_u, ran_u->lop_u,
                                ran_u->pal_w, &ran_u->pac_w,
                                sizeof(*ran_u->pag_u));
    if ( !new_v ) {
      return 0;
    }
    ran_u->pag_u = new_v;
  }

  pag_w = ran_u->pal_w++;
  ran_u->pag_u[pag_w] = (_cs_rank_page){ .num_d = num_d,
                                         .bas_w = ran_u->sol_w };

  if ( num_d != pag_w ) {
    return _cs_rank_gap(ran_u, num_d,
                        pag_w ? ran_u->pag_u[pag_w - 1].num_d : 0,
                        pag_w);
  }
  return 1;
}

/* _cs_rank_slot_new(): room for more slots.
*/
static __attribute__((noinline)) c3_t
_cs_rank_slot_new(_cs_rank* ran_u)
{
  void* new_v = _cs_rank_wide(ran_u, 0, ran_u->sot, ran_u->los,
                              ran_u->sol_w, &ran_u->soc_w,
                              sizeof(*ran_u->sot));
  if ( !new_v ) {
    return 0;
  }
  ran_u->sot = new_v;
  return 1;
}

/* _cs_rank_kept_new(): room for more kept tokens: positions, then
**                      slots. the two start with the same room and
**                      double together.
*/
static __attribute__((noinline)) c3_t
_cs_rank_kept_new(_cs_rank* ran_u)
{
  c3_w  cap_w = ran_u->soc_w;
  void* new_v = _cs_rank_wide(ran_u, 1, ran_u->low_s, ran_u->lol_s,
                              ran_u->sol_w, &cap_w,
                              sizeof(*ran_u->low_s));

  _Static_assert(  (sizeof(ran_u->lol_s) / sizeof(ran_u->lol_s[0]))
                == (sizeof(ran_u->los) / sizeof(ran_u->los[0])),
                 "cue: kept positions and slots start with the same room");

  if ( !new_v ) {
    return 0;
  }
  ran_u->low_s = new_v;

  return _cs_rank_slot_new(ran_u);
}

/* _cs_rank_keep(): _cs_rank_open() on two passes: slot 0 if the token
**                  isn't kept.
*/
static inline __attribute__((always_inline)) c3_w
_cs_rank_keep(_cs_rank* ran_u, c3_d bit_d)
{
  c3_d gra_d = bit_d >> _CS_RANK_GRAN;
  c3_w blk_w = (c3_w)(bit_d >> _CS_RANK_BLOK);
  c3_w sot_w;

  if ( !((ran_u->map_d[gra_d >> 6] >> (gra_d & 63)) & 1) ) {
    return 0;
  }

  if (  (ran_u->sol_w == ran_u->soc_w)
     && !_cs_rank_kept_new(ran_u) )
  {
    return _CS_RANK_NONE;
  }

  while ( ran_u->dil_w <= blk_w ) {
    ran_u->dir_w[ran_u->dil_w++] = ran_u->sol_w;
  }

  sot_w = ran_u->sol_w++;
  ran_u->low_s[sot_w] = (c3_s)bit_d;
  ran_u->sot[sot_w]   = u3_none;

  return sot_w;
}

/* _cs_rank_open(): a token begins at [bit_d], after every other so
**                  far: its slot, holding no noun yet, or
**                  _CS_RANK_NONE if there is no room off the loom.
*/
static inline __attribute__((always_inline)) c3_w
_cs_rank_open(_cs_rank* ran_u, c3_d bit_d)
{
  c3_d           num_d = bit_d >> 9;
  c3_w           wor_w = (bit_d >> 6) & 7;
  _cs_rank_page* pag_u;
  c3_w           sot_w;

  if ( ran_u->map_d ) {
    return _cs_rank_keep(ran_u, bit_d);
  }

  if (  !ran_u->pal_w
     || (ran_u->pag_u[ran_u->pal_w - 1].num_d != num_d) )
  {
    if ( !_cs_rank_page_new(ran_u, num_d) ) {
      return _CS_RANK_NONE;
    }
  }

  if (  (ran_u->sol_w == ran_u->soc_w)
     && !_cs_rank_slot_new(ran_u) )
  {
    return _CS_RANK_NONE;
  }

  pag_u = &ran_u->pag_u[ran_u->pal_w - 1];
  sot_w = ran_u->sol_w++;

  if ( !pag_u->bit_d[wor_w] ) {
    pag_u->bef_s[wor_w] = (c3_s)(sot_w - pag_u->bas_w);
  }
  pag_u->bit_d[wor_w] |= (c3_d)1 << (bit_d & 63);

  //  a cell that isn't whole can't be referred to
  //
  ran_u->sot[sot_w] = u3_none;

  return sot_w;
}

/* _cs_rank_dig(): the page whose number is [key_d] past the first
**                 gap, or _CS_RANK_NONE.
*/
static c3_w
_cs_rank_dig(const _cs_rank* ran_u, c3_d key_d)
{
  c3_w i_w = 0;
  c3_w hei_w;

  for ( hei_w = ran_u->hei_w; hei_w; hei_w-- ) {
    const _cs_rank_node* nod_u = &ran_u->tir_u[hei_w - 1].nod_u[i_w];
    c3_d                 bit_d = (c3_d)1 << ((key_d >> (6 * (hei_w - 1))) & 63);

    if ( !(nod_u->bit_d & bit_d) ) {
      return _CS_RANK_NONE;
    }
    i_w = nod_u->bas_w + (c3_w)c3_pc_d(nod_u->bit_d & (bit_d - 1));
  }

  return i_w;
}

/* _cs_rank_kept_at(): _cs_rank_at() on two passes.
*/
static u3_weak
_cs_rank_kept_at(const _cs_rank* ran_u, c3_d bit_d)
{
  c3_d blk_d = bit_d >> _CS_RANK_BLOK;
  c3_s key_s = (c3_s)bit_d;
  c3_w lo_w, hi_w, end_w;

  if ( blk_d >= ran_u->dil_w ) {
    return u3_none;
  }

  lo_w  = ran_u->dir_w[blk_d];
  end_w = ( (blk_d + 1) < ran_u->dil_w ) ? ran_u->dir_w[blk_d + 1]
                                          : ran_u->sol_w;
  hi_w  = end_w;

  while ( lo_w < hi_w ) {
    c3_w mid_w = lo_w + ((hi_w - lo_w) >> 1);

    if ( ran_u->low_s[mid_w] < key_s ) {
      lo_w = mid_w + 1;
    }
    else {
      hi_w = mid_w;
    }
  }

  if ( (lo_w < end_w) && (ran_u->low_s[lo_w] == key_s) ) {
    return ran_u->sot[lo_w];
  }

  return u3_none;
}

/* _cs_rank_at(): the noun that began at [bit_d], RETAINED, or u3_none
**                if no token began there, or a cell that isn't whole.
*/
static inline u3_weak
_cs_rank_at(const _cs_rank* ran_u, c3_d bit_d)
{
  c3_d                 num_d = bit_d >> 9;
  c3_w                 wor_w = (bit_d >> 6) & 7;
  c3_d                 mas_d = (c3_d)1 << (bit_d & 63);
  const _cs_rank_page* pag_u;
  c3_w                 pag_w;

  if ( ran_u->map_d ) {
    return _cs_rank_kept_at(ran_u, bit_d);
  }

  if ( !ran_u->hei_w || (num_d < ran_u->den_w) ) {
    if ( num_d >= ran_u->pal_w ) {
      return u3_none;
    }
    pag_w = (c3_w)num_d;
  }
  else {
    if (  (num_d < ran_u->fir_d)
       || (num_d > ran_u->pag_u[ran_u->pal_w - 1].num_d) )
    {
      return u3_none;
    }
    pag_w = _cs_rank_dig(ran_u, num_d - ran_u->fir_d);

    if ( _CS_RANK_NONE == pag_w ) {
      return u3_none;
    }
  }

  pag_u = &ran_u->pag_u[pag_w];

  if ( !(pag_u->bit_d[wor_w] & mas_d) ) {
    return u3_none;
  }

  return ran_u->sot[  pag_u->bas_w + pag_u->bef_s[wor_w]
                    + (c3_w)c3_pc_d(pag_u->bit_d[wor_w] & (mas_d - 1)) ];
}

#endif /* ifndef U3_CUE_RANK_H */
