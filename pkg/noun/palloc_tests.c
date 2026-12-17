/// @file

#include "events.h"

struct heap {
  u3p(u3a_dell)  fre_p;               //  free list
  u3p(u3a_dell)  erf_p;               //  free list
  u3p(u3a_dell)  cac_p;               //  cached pgfree struct
  u3_post        rut_p;               //  bottom
  c3_ws          dir_ws;              //  1 || -1 (multiplicand for local offsets)
  c3_ws          off_ws;              //  0 || -1 (word-offset for hat && rut)
  c3_w           siz_w;               //  directory size
  c3_w           len_w;               //  directory entries
  u3p(u3a_crag*) pag_p;               //  directory
  u3p(u3a_crag)  wee_p[u3a_crag_no];  //  chunk lists
};

struct heap hep_u;

#define HEAP  (hep_u)
#define BASE  (hep_u.rut_p)

#include "./palloc.c"

/* _setup(): prepare for tests.
*/
static void
_setup(size_t len_i)
{
  u3m_init((size_t)1 << len_i);
  u3e_init();
  u3m_pave(c3y);
}

static void
_test_print_chunks(void)
{
  u3a_hunk_dose *hun_u;
  c3_g met_g;
  c3_w hun_w;

  for ( c3_g bit_g = 0; bit_g < u3a_crag_no; bit_g++ ) {
    hun_u = &(u3a_Hunk[bit_g]);
    met_g = (c3_g)c3_bits_word((c3_w)hun_u->siz_s - 1) - u3a_min_log;
    hun_w = 1U + ((hun_u->siz_s - 1) >> hun_u->log_s);

    fprintf(stderr, "chunks: %s pginfo: bit=%"PRIc3_s" log=%"PRIc3_s" len=%"PRIc3_s" tot=%"PRIc3_s", siz=%"PRIc3_s", chunks=%"PRIc3_w" met=%"PRIc3_s"\n",
                    ( hun_u->hun_s ? "inline" : "malloc" ), bit_g,
                    hun_u->log_s, hun_u->len_s, hun_u->tot_s, hun_u->siz_s, hun_w, met_g);
  }
}

static void
_test_print_pages(c3_w max_w)
{
  u3_post pot_p;
  c3_w i_w;

  hep_u.dir_ws = 1;
  hep_u.off_ws = 0;
  hep_u.rut_p  = 0x1000;

  for ( i_w = 0; i_w < max_w; i_w++ ) {
    pot_p = page_to_post(i_w);
    fprintf(stderr, "north at rut=0x%"PRIxc3_w" pag=%"PRIc3_w" == 0x%"PRIxc3_w" == pag=%"PRIc3_w"\n",
                    hep_u.rut_p, i_w, pot_p, post_to_page(pot_p));
  }


  hep_u.dir_ws = -1;
  hep_u.off_ws = -1;
  hep_u.rut_p += max_w << u3a_page;

  for ( i_w = 0; i_w < max_w; i_w++ ) {
    pot_p = page_to_post(i_w);
    fprintf(stderr, "south at rut=0x%"PRIxc3_w" pag=%"PRIc3_w" == 0x%"PRIxc3_w" == pag=%"PRIc3_w"\n",
                    hep_u.rut_p, i_w, pot_p, post_to_page(pot_p));
  }
}

/* _test_heap_fresh(): start the test heap over, empty, at the road's
**                     base. the heap that was there is dropped as a
**                     road's exit drops one: under ASan, u3a_drop_heap()
**                     unpoisons the pages it freed, which the new
**                     directory and allocations are written over.
*/
static void
_test_heap_fresh(void)
{
  u3a_drop_heap(u3R->rut_p, u3R->hat_p);

  memset(&(HEAP), 0x0, sizeof(HEAP));
  u3R->hat_p = u3R->rut_p;
  HEAP.rut_p = u3R->rut_p;
  _init_heap();
}

void
u3m_fall(void);
void
u3m_leap(c3_w pad_w);

static void
_test_palloc(void)
{
  c3_w *wor_w;
  u3_post pos_p, sop_p;
  struct heap tmp_u;

  _test_heap_fresh();

  pos_p = _imalloc(4);

  fprintf(stderr, "north: pos_p %"PRIxc3_w"\n", pos_p);

  wor_w = u3a_into(pos_p);

  wor_w[0] = 0;
  wor_w[1] = 1;
  wor_w[2] = 2;
  wor_w[3] = 3;

  sop_p = _imalloc(4);

  fprintf(stderr, "north: sop_p %"PRIxc3_w"\n", sop_p);

  _ifree(pos_p);
  _ifree(sop_p);

  fprintf(stderr, "palloc_tests: pre-leap: hat=0x%"PRIxc3_w" cap=0x%"PRIxc3_w"\n", u3R->hat_p, u3R->cap_p);

  memcpy(&tmp_u, &hep_u, sizeof(tmp_u));
  u3m_leap(((c3_w)1) << u3a_page);

  fprintf(stderr, "palloc_tests: post-leap: hat=0x%"PRIxc3_w" cap=0x%"PRIxc3_w"\n", u3R->hat_p, u3R->cap_p);

  _test_heap_fresh();

  pos_p = _imalloc(4);

  fprintf(stderr, "south: pos_p %"PRIxc3_w"\n", pos_p);

  wor_w = u3a_into(pos_p);

  wor_w[0] = 0;
  wor_w[1] = 1;
  wor_w[2] = 2;
  wor_w[3] = 3;

  sop_p = _imalloc(4);

  fprintf(stderr, "south: sop_p %"PRIxc3_w"\n", sop_p);

  _ifree(pos_p);
  _ifree(sop_p);

  fprintf(stderr, "palloc_tests: pre-fall: hat=0x%"PRIxc3_w" cap=0x%"PRIxc3_w"\n", u3R->hat_p, u3R->cap_p);

  u3m_fall();
  memcpy(&hep_u, &tmp_u, sizeof(tmp_u));

  fprintf(stderr, "palloc_tests: post-fall: hat=0x%"PRIxc3_w" cap=0x%"PRIxc3_w"\n", u3R->hat_p, u3R->cap_p);

  pos_p = _imalloc(4);

  fprintf(stderr, "north: pos_p %"PRIxc3_w"\n", pos_p);

  wor_w = u3a_into(pos_p);

  wor_w[0] = 0;
  wor_w[1] = 1;
  wor_w[2] = 2;
  wor_w[3] = 3;

  sop_p = _imalloc(4);

  fprintf(stderr, "north: sop_p %"PRIxc3_w"\n", sop_p);

  _ifree(pos_p);
  _ifree(sop_p);
}

/* _test_realloc(): a reallocation is where a new allocation of its
**                  length would be: a page allocation that still fills
**                  more than half a page stays, and gives back the whole
**                  pages past it; one that a chunk would hold moves into
**                  a chunk, and gives back every page.
*/
static void
_test_realloc(void)
{
  c3_w    pag_w = (c3_w)1 << u3a_page;
  u3_post pos_p, new_p, nex_p;
  c3_w*   wor_w;
  c3_w    i_w;
  //  from 8 pages: [words asked for, pages kept; 0: a chunk]
  //
  c3_w    cas_w[9][2] = {
    { (8 * pag_w),     8 },   //  the same
    { (8 * pag_w) - 1, 8 },   //  shorter, in the last page
    { (7 * pag_w) + 1, 8 },
    { (7 * pag_w),     7 },   //  a page shorter
    { (2 * pag_w) + 5, 3 },
    { (pag_w / 2) + 1, 1 },   //  the least that is a page
    { (pag_w / 2),     0 },   //  the most that is a chunk
    { 5,               0 },
    { 0,               0 }
  };

  _test_heap_fresh();

  for ( i_w = 0; i_w < 9; i_w++ ) {
    c3_w len_w = cas_w[i_w][0];
    c3_w kep_w = cas_w[i_w][1];

    pos_p = _imalloc(8 * pag_w);
    wor_w = u3a_into(pos_p);
    wor_w[0] = 0xcafe;
    wor_w[3] = 0xbeef;

    new_p = _irealloc(pos_p, len_w);
    wor_w = u3a_into(new_p);

    if ( len_w && ((0xcafe != wor_w[0]) || (0xbeef != wor_w[3])) ) {
      fprintf(stderr, "palloc: realloc %"PRIc3_w": words\r\n", len_w);
      exit(1);
    }

    if ( kep_w ) {
      if ( new_p != pos_p ) {
        fprintf(stderr, "palloc: realloc %"PRIc3_w": moved\r\n", len_w);
        exit(1);
      }

      if ( kep_w != _pages_size(post_to_page(new_p)) ) {
        fprintf(stderr, "palloc: realloc %"PRIc3_w": %"PRIc3_w" pages\r\n",
                        len_w, _pages_size(post_to_page(new_p)));
        exit(1);
      }

      //  grown again inside its pages: where it is
      //
      nex_p = _irealloc(new_p, kep_w * pag_w);

      if ( nex_p != new_p ) {
        fprintf(stderr, "palloc: realloc %"PRIc3_w": moved to grow\r\n", len_w);
        exit(1);
      }

      _ifree(nex_p);
    }
    else {
      u3p(u3a_crag) *dir_u = u3to(u3p(u3a_crag), HEAP.pag_p);

      if (  (new_p == pos_p)
         || (u3a_rest_pg >= dir_u[post_to_page(new_p)]) )
      {
        fprintf(stderr, "palloc: realloc %"PRIc3_w": not in a chunk\r\n", len_w);
        exit(1);
      }

      //  all 8 pages came back: the next 8 are the same ones
      //
      nex_p = _imalloc(8 * pag_w);

      if ( nex_p != pos_p ) {
        fprintf(stderr, "palloc: realloc %"PRIc3_w": pages kept\r\n", len_w);
        exit(1);
      }

      _ifree(nex_p);
      _ifree(new_p);
    }
  }

  //  one page, likewise
  //
  {
    pos_p = _imalloc(pag_w);
    new_p = _irealloc(pos_p, (pag_w / 2) + 1);

    if ( new_p != pos_p ) {
      fprintf(stderr, "palloc: realloc: one page moved\r\n");
      exit(1);
    }

    new_p = _irealloc(pos_p, 5);

    if ( new_p == pos_p ) {
      fprintf(stderr, "palloc: realloc: one page to a chunk\r\n");
      exit(1);
    }

    _ifree(new_p);
  }
}

/* _test_jump_check(): class [bit_g]'s list holds exactly its chunk pages
**                     with a free chunk; returns out-of-order links.
*/
static c3_w
_test_jump_check(c3_g bit_g)
{
  u3p(u3a_crag) *dir_u = u3to(u3p(u3a_crag), HEAP.pag_p);
  c3_y*  see_y = c3_calloc(HEAP.len_w);
  c3_w   lis_w = 0, liv_w = 0, inv_w = 0, pag_w;
  u3_post bit_p = HEAP.wee_p[bit_g];
  u3a_crag* pre_u = 0;

  while ( bit_p ) {
    u3a_crag* bit_u = u3to(u3a_crag, bit_p);

    if (  (bit_u->pag_w >= HEAP.len_w)
       || (dir_u[bit_u->pag_w] != bit_p)
       || ((bit_g + u3a_min_log) != bit_u->log_s)
       || !bit_u->fre_s
       || see_y[bit_u->pag_w] )
    {
      fprintf(stderr, "palloc: jump: bad list entry, page %"PRIc3_w"\r\n",
                      bit_u->pag_w);
      exit(1);
    }

    see_y[bit_u->pag_w] = 1;
    lis_w++;
    if ( pre_u && (pre_u->pag_w > bit_u->pag_w) ) inv_w++;
    pre_u = bit_u;
    bit_p = bit_u->nex_p;
  }

  for ( pag_w = 0; pag_w < HEAP.len_w; pag_w++ ) {
    u3_post dir_p = dir_u[pag_w];

    if ( dir_p > u3a_rest_pg ) {
      u3a_crag* pag_u = u3to(u3a_crag, dir_p);

      if ( ((bit_g + u3a_min_log) == pag_u->log_s) && pag_u->fre_s ) {
        liv_w++;
      }
    }
  }

  if ( lis_w != liv_w ) {
    fprintf(stderr, "palloc: jump: %"PRIc3_w" listed, %"PRIc3_w" with room\r\n",
                    lis_w, liv_w);
    exit(1);
  }

  c3_free(see_y);
  return inv_w;
}

/* _test_jump(): random allocations and frees on the home road keep the
**               chunk-page lists exact, with stale hints dropped.
*/
static void
_test_jump(void)
{
  const c3_w num_w = 1U << 17;
  u3_post*   pos_p = c3_calloc(sizeof(u3_post) * num_w);
  c3_d       ran_d = 0x9e3779b97f4a7c15ULL;
  c3_w       rnd_w, i_w, j_w, inv_w = 0;

  _test_heap_fresh();
  _jump_reset();

#define _RAND() ( ran_d ^= ran_d << 13, ran_d ^= ran_d >> 7, \
                  ran_d ^= ran_d << 17, (c3_w)ran_d )

  for ( rnd_w = 0; rnd_w < 8; rnd_w++ ) {
    //  fill empty slots: mostly the smallest classes, some larger,
    //  some multi-page, so emptied pages get reused differently
    //
    for ( i_w = 0; i_w < num_w; i_w++ ) {
      if ( !pos_p[i_w] ) {
        c3_w r_w   = _RAND() & 255;
        c3_w len_w = ( r_w < 200 ) ? u3a_minimum
                   : ( r_w < 250 ) ? (c3_w)1 << (u3a_min_log + 1 + (r_w & 3))
                   : ((c3_w)1 << u3a_page) + (r_w & 7);
        pos_p[i_w] = _imalloc(len_w);
      }
    }

    //  free a random half, so pages go non-full and empty in random order
    //
    for ( j_w = 0; j_w < (num_w >> 1); j_w++ ) {
      i_w = _RAND() & (num_w - 1);
      if ( pos_p[i_w] ) {
        _ifree(pos_p[i_w]);
        pos_p[i_w] = 0;
      }
    }

    for ( c3_g bit_g = 0; bit_g < u3a_crag_no; bit_g++ ) {
      inv_w += _test_jump_check(bit_g);
    }
  }

#undef _RAND

  for ( i_w = 0; i_w < num_w; i_w++ ) {
    if ( pos_p[i_w] ) _ifree(pos_p[i_w]);
  }

  //  NB: free page runs' records are chunks, so lists needn't be empty
  //
  for ( c3_g bit_g = 0; bit_g < u3a_crag_no; bit_g++ ) {
    (void)_test_jump_check(bit_g);
  }

  fprintf(stderr, "palloc: jump: %"PRIc3_w" out-of-order links\r\n", inv_w);
  c3_free(pos_p);
}

/* _test_dir_full(): a run that ends at the directory's last entry is
**                   counted and freed without reading past it.
*/
static void
_test_dir_full(void)
{
  c3_w           pag_w = (c3_w)1 << u3a_page;
  u3_post        run_p;
  u3p(u3a_crag) *dir_u;
  c3_w          *pas_w, sav_w, siz_w;

  _test_heap_fresh();

  //  page 0 is the directory, page 1 the chunks of the free-entry
  //  cache: the rest of the directory's entries, in one run
  //
  run_p = _imalloc((pag_w - 2) << u3a_page);
  dir_u = u3to(u3p(u3a_crag), HEAP.pag_p);

  if ( HEAP.len_w != HEAP.siz_w ) {
    fprintf(stderr, "palloc: dir full: %"PRIc3_w" pages, %"PRIc3_w" entries\r\n",
                    HEAP.len_w, HEAP.siz_w);
    exit(1);
  }

  //  the word past the directory reads as a page of a run
  //
  pas_w  = (c3_w*)&(dir_u[HEAP.siz_w]);
  sav_w  = *pas_w;
  *pas_w = u3a_rest_pg;

  siz_w = _pages_size(post_to_page(run_p));

  if ( (pag_w - 2) != siz_w ) {
    fprintf(stderr, "palloc: dir full: run of %"PRIc3_w" pages, size %"PRIc3_w"\r\n",
                    pag_w - 2, siz_w);
    exit(1);
  }

  _ifree(run_p);

  if ( (u3a_rest_pg != *pas_w) || (2 != HEAP.len_w) ) {
    fprintf(stderr, "palloc: dir full: freed past the directory (%"PRIc3_w" pages left)\r\n",
                    HEAP.len_w);
    exit(1);
  }

  *pas_w = sav_w;
}

/* _test_north_zero(): once the directory has moved, its old page (0)
**                     is allocated again.
*/
static void
_test_north_zero(void)
{
  c3_w    pag_w = (c3_w)1 << u3a_page;
  u3_post one_p;

  _test_heap_fresh();

  (void)_imalloc((pag_w - 1) << u3a_page);    //  moves the directory

  if ( u3a_free_pg != (u3to(u3p(u3a_crag), HEAP.pag_p))[0] ) {
    fprintf(stderr, "palloc: north zero: page 0 not free\r\n");
    exit(1);
  }

  one_p = _imalloc(pag_w);

  if ( 0 != post_to_page(one_p) ) {
    fprintf(stderr, "palloc: north zero: page %"PRIc3_w", not 0\r\n",
                    post_to_page(one_p));
    exit(1);
  }
}

/* _test_south_zero(): on a south road a run's head is its highest page,
**                     and a run that holds page 0 ends there: it is
**                     counted and freed without reading the directory
**                     below page 0.
**
**   the word below the directory is planted as a page of a run: where
**   a walk past page 0 reads at 64 bits; at 32 it reads far outside
**   the loom.
*/
static void
_test_south_zero(void)
{
  c3_w           pag_w = (c3_w)1 << u3a_page;
  u3_post        one_p, big_p, two_p;
  u3p(u3a_crag) *dir_u;
  c3_w          *bel_w, sav_w, siz_w;

  u3m_leap(pag_w);
  _test_heap_fresh();

  if ( 1 == HEAP.dir_ws ) {
    fprintf(stderr, "palloc: south zero: road is north\r\n");
    exit(1);
  }

  //  the cached entry's chunk goes back, and its page: the directory,
  //  page 0, is the heap
  //
  _ifree(HEAP.cac_p);
  HEAP.cac_p = 0;
  u3_assert( 1 == HEAP.len_w );

  one_p = _imalloc(pag_w);                       //  page 1
  big_p = _imalloc((pag_w - 1) << u3a_page);     //  moves the directory
  dir_u = u3to(u3p(u3a_crag), HEAP.pag_p);

  if ( (u3a_free_pg != dir_u[0]) || (1 != post_to_page(one_p)) ) {
    fprintf(stderr, "palloc: south zero: page 0 not free\r\n");
    exit(1);
  }

  _ifree(one_p);                                 //  pages 0 and 1, free
  two_p = _imalloc(pag_w << 1);

  if ( (1 != post_to_page(two_p)) || (u3a_rest_pg != dir_u[0]) ) {
    fprintf(stderr, "palloc: south zero: pages from %"PRIc3_w", not 1 and 0\r\n",
                    post_to_page(two_p));
    exit(1);
  }

  bel_w  = (c3_w*)dir_u - 1;
  ASAN_UNPOISON_MEMORY_REGION(bel_w, sizeof(c3_w));
  sav_w  = *bel_w;
  *bel_w = u3a_rest_pg;

  siz_w = _pages_size(1);

  if ( 2 != siz_w ) {
    fprintf(stderr, "palloc: south zero: size %"PRIc3_w"\r\n", siz_w);
    exit(1);
  }

  _ifree(two_p);

  if (  (u3a_rest_pg != *bel_w)
     || (u3a_free_pg != dir_u[0])
     || (u3a_free_pg != dir_u[1]) )
  {
    fprintf(stderr, "palloc: south zero: freed below page 0\r\n");
    exit(1);
  }

  *bel_w = sav_w;
  _ifree(big_p);

  //  drop the heap, as the road's exit would
  //
  u3a_drop_heap(u3R->rut_p, u3R->hat_p);
  u3m_fall();
}

/* _test_sweep_dell(): a free-list entry that a sweep allocates (when it
**                     frees a leaked run) is not then swept as a leak.
*/
static void
_test_sweep_dell(void)
{
  c3_w     pag_w = (c3_w)1 << u3a_page;
  c3_w     max_w = pag_w + 1;
  u3_post* hun_p = c3_calloc(sizeof(u3_post) * max_w);
  c3_w     hav_w = 0, len_w, siz_w, i_w;
  u3_post  keb_p, kec_p;

  _test_heap_fresh();

  //  pages 2 and 4 leak, 3 and 5 are kept: two runs to free, apart
  //
  (void)_imalloc(pag_w);
  keb_p = _imalloc(pag_w);
  (void)_imalloc(pag_w);
  kec_p = _imalloc(pag_w);

  //  fill page 1 with kept chunks of a free-list entry's size, and
  //  start a new page (6) with one: the only page of that class with
  //  room, past the leaks
  //
  do {
    u3_assert( hav_w < max_w );
    hun_p[hav_w] = _imalloc(c3_wiseof(u3a_dell));
  } while ( 1 == post_to_page(hun_p[hav_w++]) );

  if ( 6 != post_to_page(hun_p[hav_w - 1]) ) {
    fprintf(stderr, "palloc: sweep dell: new chunk page %"PRIc3_w"\r\n",
                    post_to_page(hun_p[hav_w - 1]));
    exit(1);
  }

  //  and page 7 leaks, at the heap's end
  //
  (void)_imalloc(pag_w);

  //  mark what is kept: the heap's own (the directory, the cached
  //  entry; no free list) and the kept pages and chunks
  //
  len_w = u3R->hep.len_w;
  siz_w = u3R->hep.siz_w;
  u3R->hep.len_w = HEAP.len_w;
  u3R->hep.siz_w = HEAP.siz_w;

  u3a_mark_init();
  _mark_post(HEAP.pag_p);
  _mark_post(HEAP.cac_p);
  _mark_post(keb_p);
  _mark_post(kec_p);

  for ( i_w = 0; i_w < hav_w; i_w++ ) {
    _mark_post(hun_p[i_w]);
  }

  _sweep_qui_t = 1;
  (void)_sweep_directory();
  _sweep_qui_t = 0;

  u3R->hep.len_w = len_w;
  u3R->hep.siz_w = siz_w;

  //  every free-list entry is an allocated chunk
  //
  {
    u3p(u3a_crag) *dir_u = u3to(u3p(u3a_crag), HEAP.pag_p);
    u3_post        fre_p = HEAP.fre_p;
    c3_w           num_w = 0;

    while ( fre_p ) {
      u3_post   dir_p = dir_u[post_to_page(fre_p)];
      u3a_crag* pag_u;
      c3_w      pos_w;

      if ( dir_p <= u3a_rest_pg ) {
        fprintf(stderr, "palloc: sweep dell: entry 0x%"PRIxc3_w" not in a chunk page\r\n",
                        fre_p);
        exit(1);
      }

      pag_u = u3to(u3a_crag, dir_p);
      pos_w = (fre_p & (pag_w - 1)) >> pag_u->log_s;

      if ( pag_u->map_h[pos_w >> 5] & ((c3_h)1 << (pos_w & 31)) ) {
        fprintf(stderr, "palloc: sweep dell: entry 0x%"PRIxc3_w" is a free chunk\r\n",
                        fre_p);
        exit(1);
      }

      num_w++;
      fre_p = u3to(u3a_dell, fre_p)->nex_p;
    }

    if ( 2 != num_w ) {
      fprintf(stderr, "palloc: sweep dell: %"PRIc3_w" entries\r\n", num_w);
      exit(1);
    }
  }

  //  the list holds the directory's free pages, and the heap ends at
  //  the last kept page
  //
  {
    u3p(u3a_crag) *dir_u = u3to(u3p(u3a_crag), HEAP.pag_p);
    u3a_dell*      fre_u = u3tn(u3a_dell, HEAP.fre_p);
    c3_w           lis_w = 0, fre_w = 0;

    while ( fre_u ) {
      lis_w += fre_u->siz_w;
      fre_u  = u3tn(u3a_dell, fre_u->nex_p);
    }

    for ( i_w = 0; i_w < HEAP.len_w; i_w++ ) {
      fre_w += ( u3a_free_pg == dir_u[i_w] );
    }

    if ( (lis_w != fre_w) || (7 != HEAP.len_w) ) {
      fprintf(stderr, "palloc: sweep dell: %"PRIc3_w" pages listed, %"PRIc3_w" free, %"PRIc3_w" in the heap\r\n",
                      lis_w, fre_w, HEAP.len_w);
      exit(1);
    }
  }

  c3_free(hun_p);
}

#ifdef VERE64
static void
_test_palloc_d(void)
{
  c3_w *wor_w;
  u3_post pos_p, sop_p;
  struct heap tmp_u;
  c3_w siz_w = (1ULL << 33) - ((1ULL << 33) / (1ULL << 10));  // just under 64GiB in words

  _test_heap_fresh();

  pos_p = _imalloc(siz_w);

  fprintf(stderr, "north: pos_p %"PRIxc3_w" (large)\n", pos_p);

  wor_w = u3a_into(pos_p);

  wor_w[0] = 0xdeadbeef;
  wor_w[1] = 0xcafebabe;
  wor_w[siz_w-2] = 0xfeedface;
  wor_w[siz_w-1] = 0xbaadf00d;

  sop_p = _imalloc(siz_w);

  fprintf(stderr, "north: sop_p %"PRIxc3_w" (large)\n", sop_p);

  _ifree(pos_p);
  _ifree(sop_p);

  fprintf(stderr, "palloc_tests_d: pre-leap: hat=0x%"PRIxc3_w" cap=0x%"PRIxc3_w"\n", u3R->hat_p, u3R->cap_p);

  memcpy(&tmp_u, &hep_u, sizeof(tmp_u));
  u3m_leap(((c3_w)1) << u3a_page);

  fprintf(stderr, "palloc_tests_d: post-leap: hat=0x%"PRIxc3_w" cap=0x%"PRIxc3_w"\n", u3R->hat_p, u3R->cap_p);

  _test_heap_fresh();

  pos_p = _imalloc(siz_w);

  fprintf(stderr, "south: pos_p %"PRIxc3_w" (large)\n", pos_p);

  wor_w = u3a_into(pos_p);

  wor_w[0] = 0xdeadbeef;
  wor_w[1] = 0xcafebabe;
  wor_w[siz_w-2] = 0xfeedface;
  wor_w[siz_w-1] = 0xbaadf00d;

  sop_p = _imalloc(siz_w);

  _ifree(pos_p);
  _ifree(sop_p);

  fprintf(stderr, "palloc_tests_d: pre-fall: hat=0x%"PRIxc3_w" cap=0x%"PRIxc3_w"\n", u3R->hat_p, u3R->cap_p);

  u3m_fall();
  memcpy(&hep_u, &tmp_u, sizeof(tmp_u));

  fprintf(stderr, "palloc_tests_d: post-fall: hat=0x%"PRIxc3_w" cap=0x%"PRIxc3_w"\n", u3R->hat_p, u3R->cap_p);

  pos_p = _imalloc(siz_w);

  fprintf(stderr, "north: pos_p %"PRIxc3_w" (large)\n", pos_p);

  wor_w = u3a_into(pos_p);

  // Initialize first few and last few words
  wor_w[0] = 0xdeadbeef;
  wor_w[1] = 0xcafebabe;
  wor_w[siz_w-2] = 0xfeedface;
  wor_w[siz_w-1] = 0xbaadf00d;

  sop_p = _imalloc(siz_w);

  fprintf(stderr, "north: sop_p %"PRIxc3_w" (large)\n", sop_p);

  _ifree(pos_p);
  _ifree(sop_p);
}
#endif

/* main(): run all test cases.
*/
/* _test_edge(): the heap's last page, in the directory's last slot, is
**   a run of one page: the word past the directory is nobody's, and
**   says nothing of it.
*/
static void
_test_edge(void)
{
  u3p(u3a_crag) *dir_u;
  u3_post        las_p = 0;
  c3_w           len_w;

  memset(&(HEAP), 0x0, sizeof(HEAP));
  u3R->hat_p = u3R->rut_p;
  HEAP.rut_p = u3R->rut_p;
  _init_heap();
  _jump_reset();

  while ( HEAP.len_w < HEAP.siz_w ) {
    las_p = _alloc_pages(1);
  }

  //  in a page of the heap, or past it: the mark of a run's next page
  //
  dir_u = u3to(u3p(u3a_crag), HEAP.pag_p);
  dir_u[HEAP.siz_w] = u3a_rest_pg;
  len_w = HEAP.len_w;

  _ifree(las_p);

  if ( (len_w - 1) != HEAP.len_w ) {
    fprintf(stderr, "palloc edge: freed the last of %"PRIc3_w" pages, "
                    "heap is %"PRIc3_w"\r\n", len_w, HEAP.len_w);
    exit(1);
  }

  //  and comes back where it was
  //
  if ( las_p != _alloc_pages(1) ) {
    fprintf(stderr, "palloc edge: the last page went elsewhere\r\n");
    exit(1);
  }
}

int
main(int argc, char* argv[])
{
#ifdef VERE64
  _setup(40);  //  1TiB
#else
  _setup(32);  //  4GiB
#endif

  _test_print_chunks();
  _test_print_pages(10);
  fprintf(stderr, "\n");

  _test_edge();
  fprintf(stderr, "palloc edge okeedokee\n\n");

  _test_jump();
  fprintf(stderr, "palloc jump okeedokee\n\n");

  _test_palloc();
  fprintf(stderr, "palloc okeedokee\n\n");

  _test_realloc();
  fprintf(stderr, "palloc realloc okeedokee\n\n");

  _test_dir_full();
  fprintf(stderr, "palloc dir full okeedokee\n\n");

  _test_sweep_dell();
  fprintf(stderr, "palloc sweep dell okeedokee\n\n");

  _test_north_zero();
  fprintf(stderr, "palloc north zero okeedokee\n\n");

  _test_south_zero();
  fprintf(stderr, "palloc south zero okeedokee\n\n");

#ifdef VERE64
  _test_palloc_d();
  fprintf(stderr, "palloc_d okeedokee\n");
#endif

  return 0;
}
