#ifndef U3_ALLOCATE_H
#define U3_ALLOCATE_H

#include "error.h"
#include "manage.h"
#include "options.h"
#include "rsignal.h"
#include "c3/c3.h"
#include <stddef.h>

  /**  Constants.
  **/
    /* u3a_bits: number of bits in word-addressed pointer.  29 == 2GB.
    */
#     define u3a_bits    U3_OS_LoomBits /* 30 */

    /* u3a_vits: number of virtual bits in a noun reference gained via shifting
    */
#     define u3a_vits_h   2
#     define u3a_vits_d   0
#ifndef VERE64
#     define u3a_vits   u3a_vits_h
#else
#     define u3a_vits   u3a_vits_d
#endif

#     define u3a_word_bytes  (sizeof(c3_w))

#     define u3a_half_bits  32
#     define u3a_half_bits_log 5
#     define u3a_half_bytes_shift  (u3a_half_bits_log - 3)
#     define u3a_indirect_mask_h  0x3fffffff
#     define u3a_direct_max_h  0x7fffffff
#     define u3a_indirect_flag_h  0x80000000
#     define u3a_cell_flag_h  0xc0000000

#     define u3a_chub_bits  64
#     define u3a_chub_bits_log 6
#     define u3a_chub_bytes_shift  (u3a_chub_bits_log - 3)
#     define u3a_indirect_mask_d  0x3fffffffffffffffULL
#     define u3a_direct_max_d  0x7fffffffffffffffULL
#     define u3a_indirect_flag_d  0x8000000000000000ULL
#     define u3a_cell_flag_d  0xc000000000000000ULL

#ifndef VERE64
#     define u3a_word_bits  u3a_half_bits
#     define u3a_word_bytes_shift  u3a_half_bytes_shift
#     define u3a_word_bits_log u3a_half_bits_log
#     define u3a_indirect_mask  u3a_indirect_mask_h
#     define u3a_direct_max  u3a_direct_max_h
#     define u3a_indirect_flag  u3a_indirect_flag_h
#     define u3a_cell_flag  u3a_cell_flag_h
#     define u3a_word_words 1
#else
#     define u3a_word_bits  u3a_chub_bits
#     define u3a_word_bytes_shift  u3a_chub_bytes_shift
#     define u3a_word_bits_log u3a_chub_bits_log
#     define u3a_indirect_mask  u3a_indirect_mask_d
#     define u3a_direct_max  u3a_direct_max_d
#     define u3a_indirect_flag  u3a_indirect_flag_d
#     define u3a_cell_flag  u3a_cell_flag_d
#     define u3a_word_words 2
#endif

    /* u3a_walign: references into the loom are guaranteed to be word-aligned to:
    */
#     define u3a_walign_h  ((c3_h)1 << u3a_vits_h)
#     define u3a_walign_d  ((c3_d)1 << u3a_vits_d)
#ifndef VERE64
#     define u3a_walign  u3a_walign_h
#else
#     define u3a_walign  u3a_walign_d
#endif

     /* u3a_bits_max: max loom bex
     */
#     define u3a_bits_max_h ((c3_h)8 * sizeof(c3_h) + u3a_vits_h)
#     define u3a_bits_max_d ((c3_d)8 * sizeof(c3_d) + u3a_vits_d)
#ifndef VERE64
#     define u3a_bits_max  u3a_bits_max_h
#else
#     define u3a_bits_max  u3a_bits_max_d
#endif

    /* u3a_page: number of bits in word-addressed page.  12 == 16K page
    */
#     define u3a_page_h    12ULL
#     define u3a_page_d    11ULL
#     define u3a_page      U3_NATIVE(u3a_page)

    /* u3a_cell_spare_no: cells an inner road's cell cache sets aside for
    **                    u3m_bail(), in the last slots of its page: the
    **                    two of the largest ball, [3 mote trace]. the
    **                    road makes nothing else before it is left.
    ** u3a_cell_cap: the cells the cache holds besides.
    */
#     define u3a_cell_spare_no  2
#     define u3a_cell_cap       ((((c3_w)1) << u3a_page) - u3a_cell_spare_no)

    /* u3a_heap_init_no: the most pages an inner road's heap and cell
    **                   cache take when they're made (_extend_heap()):
    **                   the page directory, the cache, a page of cells,
    **                   and the pages of what describes them.
    */
#     define u3a_heap_init_no  6

    /* u3a_pages: maximum number of pages in memory.
    */
#     define u3a_pages   (1ULL << (u3a_bits + u3a_vits - u3a_page) )

    /* u3a_words: maximum number of words in memory.
    */
#     define u3a_words   ( 1ULL << (u3a_bits + u3a_vits))

    /* u3a_bytes: maximum number of bytes in memory.
    */
#     define u3a_bytes   ((sizeof(c3_w) * u3a_words))

    /* u3a_cells: number of representable cells.
    */
#     define u3a_cells   (( u3a_words / u3a_minimum ))

    /* u3a_maximum: maximum loom object size (largest possible atom).
    */
#     define u3a_maximum (u3a_words - c3_wiseof(u3a_atom))

    /* u3a_minimum: minimum loom object size.
    */
#ifndef VERE64
#     define u3a_minimum  (c3_w)4  //  actual size of a cell
#else
#     define u3a_minimum  (c3_w)2  //  half the size of a cell
#endif
//#     define u3a_minimum ((c3_w)c3_wiseof(u3a_cell))

    /* u3a_min_log: log2(u3a_minimum)
    */
#     define u3a_min_log_h  (c3_w)2
#     define u3a_min_log_d  (c3_w)1
#     define u3a_min_log    U3_NATIVE(u3a_min_log)

// XX: add static asserts for u3a_minimum, u3a_min_log, and u3a_cell (probably u3a_atom too?)

    /* u3a_crag_no: number of hunk (small allocation) sizes.
    */
#     define u3a_crag_no_h  (u3a_page_h - u3a_min_log_h)
#     define u3a_crag_no_d  (u3a_page_d - u3a_min_log_d)
#     define u3a_crag_no    U3_NATIVE(u3a_crag_no)

    /* page table constants
    */
#     define u3a_free_pg  (u3p(u3a_crag))0
#     define u3a_head_pg  (u3p(u3a_crag))1
#     define u3a_rest_pg  (u3p(u3a_crag))2

  /**  Structures.
  **/
      typedef struct {
        c3_w use_w;
        c3_w buf_w[0];
      } u3a_rate;
    /* u3a_noun: shared atom/cell prefix.
    */
      typedef struct {
        c3_w use_w;
        c3_w mug_w;
      } u3a_noun;

    /* Bit-pinned format declarations.  Both 32-bit and 64-bit loom layouts
    ** are declared unconditionally; native u3a_atom / u3a_cell / u3a_road
    ** typedef-alias the matching bitness.
    */
#     define  u3a_is_cat_h(som)   (((som) >> 31) ? c3n : c3y)
#     define  u3a_is_pug_h(som)   ((0b10 == ((som) >> 30)) ? c3y : c3n)
#     define  u3a_is_pom_h(som)   ((0b11 == ((som) >> 30)) ? c3y : c3n)
#     define  u3a_is_cell_h(som)  u3a_is_pom_h(som)
#     define  u3a_is_cat_d(som)   (((som) >> 63) ? c3n : c3y)
#     define  u3a_is_pug_d(som)   ((0x2ULL == ((som) >> 62)) ? c3y : c3n)
#     define  u3a_is_pom_d(som)   ((0x3ULL == ((som) >> 62)) ? c3y : c3n)
#     define  u3a_is_cell_d(som)  u3a_is_pom_d(som)

#     define  u3a_to_off_h(som)   (((som) & 0x3fffffffu) << u3a_vits_h)
#     define  u3a_to_ptr_h(som)   (u3a_into_h(u3a_to_off_h(som)))
#     define  u3a_to_pug_h(off)   (((off) >> u3a_vits_h) | 0x80000000u)
#     define  u3a_to_off_d(som)   ((som) & 0x3fffffffffffffffULL)
#     define  u3a_to_ptr_d(som)   (u3a_into_d(u3a_to_off_d(som)))

    /* u3a_{atom,cell}_{h,d}: 32- and 64-bit logical atom and cell
    ** layouts.  u3a_atom / u3a_cell typedef-alias matching bitness.
    */
#define U3A_ATOM_BODY(S) \
  U3_W(S) use_w;         \
  U3_W(S) mug_w;         \
  U3_W(S) len_w;         \
  U3_W(S) buf_w[0];

#define U3A_CELL_BODY(S) \
  U3_W(S) use_w;         \
  U3_W(S) mug_w;         \
  U3_N(S) hed;           \
  U3_N(S) tel;

      U3_DEFINE_PAIR(u3a_atom, U3A_ATOM_BODY);
      U3_DEFINE_PAIR(u3a_cell, U3A_CELL_BODY);

#     define  u3a_head_h(som)  (((u3a_cell_h *)u3a_to_ptr_h(som))->hed)
#     define  u3a_tail_h(som)  (((u3a_cell_h *)u3a_to_ptr_h(som))->tel)
#     define  u3a_head_d(som)  (((u3a_cell_d *)u3a_to_ptr_d(som))->hed)
#     define  u3a_tail_d(som)  (((u3a_cell_d *)u3a_to_ptr_d(som))->tel)

STATIC_ASSERT( (((c3_w)1) << u3a_min_log) == u3a_minimum,
               "log2 minimum allocation" );
STATIC_ASSERT( u3a_vits <= u3a_min_log,
               "virtual-bit alignment" );

    /* u3a_crag: hunk-page metadata
    */
      typedef struct _u3a_crag {
        u3p(struct _u3a_crag) nex_p;     //  next
        c3_w                  pag_w;     //  page index
        c3_s                  log_s;     //  size log2
        c3_s                  fre_s;     //  free chunks
        c3_h                  map_h[1];  //  free-chunk bitmap
      } u3a_crag;

    /* u3a_dell: page free-list entry
    */
      typedef struct _u3a_dell {
        u3p(struct _u3a_dell) nex_p;     //  next
        u3p(struct _u3a_dell) pre_p;     //  prev
        c3_w                  pag_w;     //  page index
        c3_w                  siz_w;     //  number of pages
      } u3a_dell;

    /* u3a_jets_{h,d}: 32- / 64-bit jet dashboard layouts.
    ** u3a_jets typedef-aliases the variant matching this build.
    */
#define U3A_JETS_BODY(S)                                     \
  U3_W(S) hot_p;          /*  hot state (home road only)  */ \
  U3_W(S) war_p;          /*  warm state                  */ \
  U3_W(S) cod_p;          /*  cold state                  */ \
  U3_W(S) han_p;          /*  hank cache                  */ \
  U3_W(S) bas_p;          /*  battery hashes              */

      U3_DEFINE_PAIR(u3a_jets, U3A_JETS_BODY);

    /* u3a_road_esc_{h,d}: setjmp escape state.  The 64-bit variant
    ** additionally carries a `why_w` slot adjacent to the jmp_buf.
    */
      typedef struct {
        union {
          jmp_buf buf;
          c3_h    buf_w[256];               /*  futureproofing  */
        };
      } u3a_road_esc_h;

      typedef struct {
        union {
          struct {
            jmp_buf buf;
            c3_d    why_w;
          };
          c3_d buf_w[256];                  /*  futureproofing  */
        };
      } u3a_road_esc_d;

    /* u3a_road_{h,d}: 32- and 64-bit contiguous allocation and
    ** execution context layouts.  u3a_road typedef-aliases the
    ** variant matching this build.
    */
#define U3A_ROAD_BODY(S)                                                                         \
  U3_W(S) par_p;                                /*  parent road                               */ \
  U3_W(S) kid_p;                                /*  child road list                           */ \
  U3_W(S) nex_p;                                /*  sibling road                              */ \
                                                                                                 \
  U3_W(S) cap_p;                                /*  top of transient region                   */ \
  U3_W(S) hat_p;                                /*  top of durable region                     */ \
  U3_W(S) mat_p;                                /*  bottom of transient region                */ \
  U3_W(S) rut_p;                                /*  bottom of durable region                  */ \
  U3_W(S) ear_p;                                /*  original cap if kid is live               */ \
                                                                                                 \
  c3_h    off_h;                                /*  spin stack offset                         */ \
  c3_h    fow_h;                                /*  spin stack overflow count                 */ \
  U3_W(S) lop_p;                                /*  %loop hint set                            */ \
  U3_N(S) tim;                                  /*  list of absolute deadlines                */ \
  U3_N(S) dup_p;                                /*  deduplication set                         */ \
                                                                                                 \
  U3_W(S) hcz_w;                                /*  hashcons size hint (home road)            */ \
  U3_W(S) lol_p;                                /*  lose list (inner roads; allocate.c)       */ \
  U3_W(S) san_p;                                /*  next word of the sand zone (inner roads)  */ \
  U3_W(S) bas_p;                                /*  rut before the sand zone (inner roads)    */ \
  U3_W(S) big_w;                                /*  words counted beside sand (inner roads)   */ \
  U3_W(S) fut_w[22];                            /*  futureproof buffer                        */ \
                                                                                                 \
  U3_PASTE(u3a_road_esc, S) esc;                /*  escape buffer                             */ \
                                                                                                 \
  struct {                                      /*  miscellaneous config                      */ \
    U3_W(S) fag_w;                              /*  flag bits                                 */ \
  } how;                                                                                         \
                                                                                                 \
  /*  XX re/move  */                                                                             \
  struct {                                      /*  allocation pools                          */ \
    U3_W(S) fre_w;                              /*  number of free words                      */ \
    U3_W(S) max_w;                              /*  maximum allocated                         */ \
  } all;                                                                                         \
                                                                                                 \
  struct {                                      /*    heap allocator                          */ \
    U3_W(S)  fre_p;                             /*  free list entry                           */ \
    U3_W(S)  erf_p;                             /*  free list exit                            */ \
    U3_W(S)  cac_p;                             /*  cached pgfree struct                      */ \
    U3_WS(S) dir_ws;                            /*  1 || -1 (multiplicand for local offsets)  */ \
    U3_WS(S) off_ws;                            /*  0 || -1 (word-offset for hat && rut)      */ \
    U3_W(S)  siz_w;                             /*  directory size                            */ \
    U3_W(S)  len_w;                             /*  directory entries                         */ \
    U3_W(S)  pag_p;                             /*  directory                                 */ \
    U3_W(S)  wee_p[U3_PASTE_(u3a_crag_no, S)];  /*  chunk lists                               */ \
  } hep;                                                                                         \
                                                                                                 \
  struct {                                      /*    cell pool                               */ \
    U3_W(S) cel_p;                              /*  array of cells                            */ \
    U3_W(S) hav_w;                              /*  length                                    */ \
    U3_W(S) bat_w;                              /*  batch counter                             */ \
  } cel;                                                                                         \
                                                                                                 \
  U3_PASTE(u3a_jets, S) jed;                    /*  jet dashboard                             */ \
                                                                                                 \
  struct {                                      /*  bytecode state                            */ \
    U3_W(S) har_p;                              /*  formula->post of bytecode                 */ \
  } byc;                                                                                         \
                                                                                                 \
  struct {                                      /*  scry namespace                            */ \
    U3_N(S) gul;                                /*  (list $+(* (unit (unit)))) now            */ \
  } ski;                                                                                         \
                                                                                                 \
  struct {                                      /*  trace stack                               */ \
    U3_N(S) tax;                                /*  (list ,*)                                 */ \
    U3_N(S) mer;                                /*  emergency buffer to release               */ \
  } bug;                                                                                         \
                                                                                                 \
  struct {                                      /*  profile stack                             */ \
    c3_d    nox_d;                              /*  nock steps                                */ \
    c3_d    cel_d;                              /*  cell allocations                          */ \
    U3_N(S) don;                                /*  (list batt)                               */ \
    U3_N(S) trace;                              /*  (list trace)                              */ \
    U3_N(S) day;                                /*  doss, only in u3H (moveme)                */ \
  } pro;                                                                                         \
                                                                                                 \
  struct {                                      /*  memoization caches                        */ \
    U3_W(S) har_p;                              /*  transient                                 */ \
    U3_W(S) per_p;                              /*  persistent                                */ \
    U3_W(S) for_p;                              /*  ford                                      */ \
  } cax;                                                                                         \
                                                                                                 \
  struct {                                      /*  SKA state (version 6)                     */ \
    U3_N(S) cor;                                /*  SKA core                                  */ \
    U3_W(S) pax_p;                              /*  [path axis] -> jet drivers                */ \
    U3_W(S) dir_p;                              /*  SKA direct programs                       */ \
    U3_W(S) ent_p;                              /*  SKA entry point programs                  */ \
    U3_W(S) def_p;                              /*  Linking worklist                          */ \
    U3_W(S) tem_p;                              /*  battery -> (list [path sock]) registered  */ \
    U3_N(S) new;                                /*  registrations the SKA core hasn't seen    */ \
    U3_N(S) hir;                                /*  +nest jet: hits on reg not discharged     */ \
    U3_N(S) hig;                                /*  +nest jet: hits on gil not discharged     */ \
    U3_W(S) las_p;                              /*  last entry of formula and context         */ \
    /* road struct terminator: no data after it, no */\
    /* padding between the last real field and it   */\
    c3_y end_y[0];                                    \
  } ska;

      U3_DEFINE_PAIR(u3a_road, U3A_ROAD_BODY);
      typedef u3a_road u3_road;

      STATIC_ASSERT( _Alignof(c3_d) == _Alignof(u3a_road_d),
                     "64-bit road alignment" );
      STATIC_ASSERT( _Alignof(c3_d) == _Alignof(u3a_road_h),
                     "32-bit road alignment" );

    /* u3a_flag: flags for how.fag_w.
    */
      enum u3a_flag {
        u3a_flag_sand  = 1 << 1,              //  bump allocation: a sand zone with room
        u3a_flag_cash  = 1 << 2,              //  memo cache harvesting, flows forward
        u3a_flag_nest  = 1 << 3,              //  root +nest:ut call on the stack
        u3a_flag_froz  = 1 << 4,              //  a full sand zone
        u3a_flag_bare  = 1 << 5,              //  entered without a trap (see u3m_bail())
        u3a_flag_mink  = 1 << 6,              //  we are in +mink jet
        u3a_flag_ska1  = 1 << 7,              //  SKA core poke depth, low bit
        u3a_flag_ska2  = 1 << 8,              //  SKA core poke depth, high bit
      };

    /* u3a_flag_zone: the road has a sand zone, with room or full: memory
    **                of the road outside [rut, hat), senior by its address.
    */
#define u3a_flag_zone  (c3_w)(u3a_flag_sand | u3a_flag_froz)

    /* u3a_flag_ska: the two bits of the SKA core poke depth, a counter
    **   0..3 that flows forward: 0 outside the core, 1 in a poke of it, 2
    **   in a poke made from inside one (the core compiling its own code).
    */
#define u3a_flag_ska  (c3_w)(u3a_flag_ska1 | u3a_flag_ska2)
#define u3a_ska_depth(fag_w)    \
  (((fag_w) & u3a_flag_ska) >> c3_tz_w((c3_w)u3a_flag_ska1))

#define u3a_flag_fore (c3_w)(u3a_flag_cash | u3a_flag_ska)
#define u3a_flag_back (c3_w)0

    /* u3a_pile: stack control, abstracted over road direction.
    */
      typedef struct _u3a_pile {
        c3_ws    mov_ws;
        c3_ws    off_ws;
        u3_post   top_p;
        u3_post   beg_p;
#ifdef U3_MEMORY_DEBUG
        u3a_road* rod_u;
#endif
      } u3a_pile;

  /**  Macros.  Should be better commented.
  **/
    /* u3a_is_cat(): yes if noun [som] is direct atom.
    */
#     define u3a_is_cat(som)    (((som) >> (u3a_word_bits - 1)) ? c3n : c3y)

    /* u3a_is_dog(): yes if noun [som] is indirect noun.
    */
#     define u3a_is_dog(som)    (((som) >> (u3a_word_bits - 1)) ? c3y : c3n)

    /* u3a_is_pug(): yes if noun [som] is indirect atom.
    */
#     define u3a_is_pug(som)    ((0b10 == ((som) >> (u3a_word_bits - 2))) ? c3y : c3n)

    /* u3a_is_pom(): yes if noun [som] is indirect cell.
    */
#     define u3a_is_pom(som)    ((0b11 == ((som) >> (u3a_word_bits - 2))) ? c3y : c3n)

    /* u3a_is_atom(): yes if noun [som] is direct atom or indirect atom.
    */
#     define u3a_is_atom(som)    c3o(u3a_is_cat(som), \
                                     u3a_is_pug(som))
#     define u3ud(som)           u3a_is_atom(som)

    /* u3a_is_cell: yes if noun [som] is cell.
    */
#     define u3a_is_cell(som)    u3a_is_pom(som)
#     define u3du(som)           u3a_is_cell(som)

    /* u3a_h(): get head of cell [som]. Bail if [som] is not cell.
    */
#     define u3a_h(som) \
        ( _(u3a_is_cell(som)) \
           ? ( ((u3a_cell *)u3a_to_ptr(som))->hed )\
           : u3m_bail(c3__exit) )
#     define u3h(som) u3a_h(som)

    /* u3a_t(): get tail of cell [som]. Bail if [som] is not cell.
    */
#     define u3a_t(som) \
        ( _(u3a_is_cell(som)) \
           ? ( ((u3a_cell *)u3a_to_ptr(som))->tel )\
           : u3m_bail(c3__exit) )
#     define u3t(som) u3a_t(som)

#     define  u3to(type, x) ((type *)u3a_into(x))
#     define  u3tn(type, x) ((x) ? (type*)u3a_into(x) : (void*)NULL)

#     define  u3of(type, x) (u3a_outa((type*)x))

    /* u3a_is_north(): yes if road [r] is north road.
    */
#     define  u3a_is_north(r)  __((r)->mat_p > (r)->rut_p)

    /* u3a_is_south(): yes if road [r] is south road.
    */
#     define  u3a_is_south(r)  !u3a_is_north((r))

    /* u3a_open(): words of contiguous free space in road [r]
    */
#     define  u3a_open(r)  ( (c3y == u3a_is_north(r)) \
                             ? (c3_w)((r)->cap_p - (r)->hat_p) \
                             : (c3_w)((r)->hat_p - (r)->cap_p) )

    /* u3a_full(): total words in road [r];
    ** u3a_full(r) == u3a_heap(r) + u3a_temp(r) + u3a_open(r)
    */
#     define  u3a_full(r)  ( (c3y == u3a_is_north(r)) \
                             ? (c3_w)((r)->mat_p - (r)->rut_p) \
                             : (c3_w)((r)->rut_p - (r)->mat_p) )

    /* u3a_heap(): words of heap in road [r]
    */
#     define  u3a_heap(r)  ( (c3y == u3a_is_north(r)) \
                             ? (c3_w)((r)->hat_p - (r)->rut_p) \
                             : (c3_w)((r)->rut_p - (r)->hat_p) )

    /* u3a_temp(): words of stack in road [r]
    */
#     define  u3a_temp(r)  ( (c3y == u3a_is_north(r)) \
                             ? (c3_w)((r)->mat_p - (r)->cap_p) \
                             : (c3_w)((r)->cap_p - (r)->mat_p) )

#     define  u3a_north_is_senior(r, dog) \
                __((u3a_to_off(dog) < (r)->rut_p) ||  \
                       (u3a_to_off(dog) >= (r)->mat_p))

#     define  u3a_north_is_junior(r, dog) \
                __((u3a_to_off(dog) >= (r)->cap_p) && \
                       (u3a_to_off(dog) < (r)->mat_p))

#     define  u3a_north_is_normal(r, dog) \
                c3a(!(u3a_north_is_senior(r, dog)),  \
                       !(u3a_north_is_junior(r, dog)))

#     define  u3a_south_is_senior(r, dog) \
                __((u3a_to_off(dog) < (r)->mat_p) || \
                       (u3a_to_off(dog) >= (r)->rut_p))

#     define  u3a_south_is_junior(r, dog) \
                __((u3a_to_off(dog) < (r)->cap_p) && \
                       (u3a_to_off(dog) >= (r)->mat_p))

#     define  u3a_south_is_normal(r, dog) \
                c3a(!(u3a_south_is_senior(r, dog)),  \
                       !(u3a_south_is_junior(r, dog)))

#     define  u3a_is_junior(r, som) \
                ( _(u3a_is_cat(som)) \
                      ?  c3n \
                      :  _(u3a_is_north(r)) \
                         ?  u3a_north_is_junior(r, som) \
                         :  u3a_south_is_junior(r, som) )

#     define  u3a_is_senior(r, som) \
                ( _(u3a_is_cat(som)) \
                      ?  c3y \
                      :  _(u3a_is_north(r)) \
                         ?  u3a_north_is_senior(r, som) \
                         :  u3a_south_is_senior(r, som) )

  /* u3a_is_mutable(): [som] may be edited in place on road [r]: an
  **                   indirect noun on [r] that we hold the only
  **                   reference to.  An atom edited in place must have
  **                   its mug cleared and its length kept normalized.
  **
  **   Never on the home road: the home-road hashcons set refers to its
  **   members without counting, so a member can look uniquely held, and
  **   editing it in place would change a value the set has filed. Nock
  **   rarely runs on the home road, so copying there costs nothing.
  **   (A junior road's set holds references, so a member of it has a
  **   count of at least two, and the rule below excludes it.)
  */
#     define  u3a_is_mutable(r, som) \
                ( _(u3a_is_cat(som)) \
                  ? c3n \
                  : !(r)->par_p \
                  ? c3n \
                  : _(u3a_is_senior(r, som)) \
                  ? c3n \
                  : _(u3a_is_junior(r, som)) \
                  ? c3n \
                  : (((u3a_rate*)u3a_to_ptr(som))->use_w == 1) \
                  ? c3y : c3n )

/* like _box_vaal but for rods. Again, probably want to prefix validation
   functions at the very least. Maybe they can be defined in their own header.

   ps. while arguably cooler to have this compile to

   do {(void(0));(void(0));} while(0)

   It may be nicer to just wrap an inline function in #ifdef C3DBG guards. You
   could even return the then validated road like

   u3a_road f() {
   u3a_road rod_u;
   ...
   return _rod_vaal(rod_u);
   }
*/
#     define _rod_vaal(rod_u)                                           \
             do {                                                       \
               c3_dessert(((uintptr_t)((u3a_road*)(rod_u))->hat_p       \
                           & u3a_walign-1) == 0);                     \
             } while(0)


typedef struct _u3a_mark {
  c3_w    wee_w[u3a_crag_no];
  c3_w*   bit_w;
  //  XX factor out?
  c3_w    siz_w;
  c3_w    len_w;
  c3_w*   buf_w;
} u3a_mark;

typedef struct _u3a_gack {
  c3_w *bit_w;  //  mark bits
  c3_w *pap_w;  //  global page bitmap
  c3_w *pum_w;  //  global cumulative sums
  //  XX factor out?
  c3_w  siz_w;
  c3_w  len_w;
  c3_w *buf_w;
} u3a_gack;

typedef struct {
  c3_s log_s;     //  size log2
  c3_s len_s;     //  1U << log_s
  c3_s tot_s;     //  total chunks
  c3_s map_s;     //  bitmap size
  c3_s siz_s;     //  wiseof(crag) - 1 + map_s
  c3_s hun_s;     //  chunks reserved
  c3_s ful_s;     //  tot_s - hun_s
} u3a_hunk_dose;

      extern u3a_gack u3a_Gack;

      extern u3a_mark u3a_Mark;

      extern u3a_hunk_dose u3a_Hunk[u3a_crag_no];

  /**  Globals.
  **/
      /// Current road (thread-local).
      extern u3_road* u3a_Road;
#       define u3R  u3a_Road

      static_assert(
        offsetof(u3a_road, ska.end_y) == offsetof(u3a_road, ska.las_p)
                                       + sizeof(u3R->ska.las_p),
      "no padding between the last real field of u3_road and end marker");

    /* u3_Code: memory code.
    */
#ifdef U3_MEMORY_DEBUG
      extern c3_w u3_Code;
#endif

#ifdef VERE64
#   define u3_Loom_d   ((c3_d *)(void *)U3_OS_LoomBase)
#   define u3_Loom_h   ((c3_h *)((c3_c *)U3_OS_LoomBase + ((c3_z)8 << u3a_bits_max_h)))
#   define u3_Loom      u3_Loom_d
#else
#   define u3_Loom_h   ((c3_h *)(void *)U3_OS_LoomBase)
#   define u3_Loom_d   ((c3_d *)((c3_c *)U3_OS_LoomBase + ((c3_z)8 << u3a_bits_max_h)))
#   define u3_Loom      u3_Loom_h
#endif

  /* u3a_{32,64}_into(): convert loom offset [x] into generic pointer.
   */
#   define u3a_into_h(x)  ((void *)(u3_Loom_h + (x)))
#   define u3a_into_d(x)  ((void *)(u3_Loom_d + (x)))

  /* u3a_{32,64}_outa(): convert pointer [p] into word offset into loom.
   */
#   define u3a_outa_h(p)  ((c3_h *)(void *)(p) - u3_Loom_h)
#   define u3a_outa_d(p)  ((c3_d *)(void *)(p) - u3_Loom_d)

  /* u3a_into(): convert loom offset [x] into generic pointer.
   */
#ifdef VERE64
#   define u3a_into(x)  u3a_into_d(x)
#   define u3a_outa(p)  u3a_outa_d(p)
#else
#   define u3a_into(x)  u3a_into_h(x)
#   define u3a_outa(p)  u3a_outa_h(p)
#endif

  /* u3a_to_off(): mask off bits 30 and 31 from noun [som].
   */
#   define u3a_to_off(som)  (((som) & u3a_indirect_mask) << u3a_vits)

  /* u3a_to_ptr(): convert noun [som] into generic pointer into loom.
   */
#   define u3a_to_ptr(som)  (u3a_into(u3a_to_off(som)))

  /* u3a_to_wtr(): convert noun [som] into word pointer into loom.
   */
#   define u3a_to_wtr(som)  ((c3_w *)u3a_to_ptr(som))

  /**  Inline functions.
  **/
  /* u3a_to_pug(): set indirect atom flag bit of [off].
   */
  inline c3_w u3a_to_pug(c3_w off) {
    c3_dessert((off & u3a_walign-1) == 0);
    return (off >> u3a_vits) | u3a_indirect_flag;
  }

  /* u3a_to_pom(): set indirect cell flag bits of [off].
   */
  inline c3_w u3a_to_pom(c3_w off) {
    c3_dessert((off & u3a_walign-1) == 0);
    return (off >> u3a_vits) | u3a_cell_flag;
  }

  /* u3a_Sole_w: home-road hashcons membership (off-loom), one bit per
  **             cell-sized step of loom (u3a_sole_log), or 0. see
  **             u3m_sole_home().
  */
    extern c3_w* u3a_Sole_w;

  /* u3a_sole_has(): indirect [som] is a member of the home-road
  **                 hashcons set.
  */
    /* u3a_sole_log: log2 of the bitmap's step, in words: a cell's size,
    **               the smallest noun box at either width (boxes are
    **               powers of two, naturally aligned).
    */
#     define u3a_sole_log  2

STATIC_ASSERT( (((c3_w)1) << u3a_sole_log) == c3_wiseof(u3a_cell),
               "sole bitmap step is a cell" );

    static inline c3_t
    u3a_sole_has(u3_noun som)
    {
      if ( !u3a_Sole_w ) {
        return 0;
      }
      else {
        c3_w idx_w = u3a_to_off(som) >> u3a_sole_log;
        return 1 & (u3a_Sole_w[idx_w / u3a_word_bits]
                    >> (idx_w % u3a_word_bits));
      }
    }

  /* u3a_is_sole(): [som] is canonical: a cat, or a member of the
  **                home-road hashcons set.
  */
    static inline c3_t
    u3a_is_sole(u3_noun som)
    {
      return ( c3y == u3a_is_cat(som) ) || u3a_sole_has(som);
    }

  /* u3a_dbg_ram(): debugging memory, where a leak fails the checks: a
  **                unification whose old value can't go on a lose list
  **                is refused, not leaked.
  */
    static inline c3_t
    u3a_dbg_ram(void)
    {
#ifdef U3_MEMORY_DEBUG
      return 1;
#else
      return !!(u3C.wag_h & u3o_debug_ram);
#endif
    }

    /**  road stack.
    **/
        /* u3a_tell(): set the road's cap with a store that is kept.
        **
        **   the fault handler reads [cap_p] to judge a hit on the guard
        **   page, so a grown cap must be in the road before anything is
        **   written under it. the compiler may drop an ordinary store
        **   that another follows with no aliasing access between, and
        **   a write to a stack frame is no such access.
        **
        **   a cap that shrinks needs no telling: a stale one only
        **   overstates the stack.
        */
          inline void
          u3a_tell(u3_post cap_p)
          {
            *(volatile __typeof__(u3R->cap_p)*)&u3R->cap_p = cap_p;
          }

        /* u3a_drop(): drop a road stack frame per [pil_u].
        */
          inline void
          u3a_drop(const u3a_pile* pil_u)
          {
            u3R->cap_p -= pil_u->mov_ws;
          }

        /* u3a_peek(): examine the top of the road stack.
        */
          inline void*
          u3a_peek(const u3a_pile* pil_u)
          {
            return u3to(void, (u3R->cap_p + pil_u->off_ws));
          }

        /* u3a_pop(): drop a road stack frame, peek at the new top.
        */
          inline void*
          u3a_pop(const u3a_pile* pil_u)
          {
            u3a_drop(pil_u);
            return u3a_peek(pil_u);
          }

        /* u3a_push(): push a frame onto the road stack, per [pil_u].
        */
          inline void*
          u3a_push(const u3a_pile* pil_u)
          {
            u3a_tell(u3R->cap_p + pil_u->mov_ws);

#ifndef U3_GUARD_PAGE
            //  !off means we're on a north road
            //
            if ( !pil_u->off_ws ) {
              if( !(u3R->cap_p > u3R->hat_p) ) {
                u3m_bail(c3__meme);
              }
# ifdef U3_MEMORY_DEBUG
              u3_assert( pil_u->top_p >= u3R->cap_p );
# endif
            }
            else {
              if( !(u3R->cap_p < u3R->hat_p) ) {
                u3m_bail(c3__meme);
              }
# ifdef U3_MEMORY_DEBUG
              u3_assert( pil_u->top_p <= u3R->cap_p );
# endif
            }
#endif /* ifndef U3_GUARD_PAGE */

#ifdef U3_MEMORY_DEBUG
            u3_assert( pil_u->rod_u == u3R );
#endif

            return u3a_peek(pil_u);
          }

        /* u3a_pile_done(): assert valid upon completion.
        */
          inline c3_o
          u3a_pile_done(const u3a_pile* pil_u)
          {
            if (pil_u->top_p != u3R->cap_p) return c3n;
            u3R->cap_p = pil_u->beg_p;
            return c3y;
          }

  /**  Functions.
  **/

void
u3a_init_once(void);
void
u3a_init_heap(void);
void
u3a_drop_heap(u3_post cap_p, u3_post ear_p);
void
u3a_mark_init(void);
void*
u3a_mark_alloc(c3_w len_w);
void
u3a_mark_done(void);

void
u3a_pack_init(void);
void*
u3a_pack_alloc(c3_w len_w);
void
u3a_pack_done(void);

void*
u3a_into_fn(u3_post);
u3_post
u3a_outa_fn(void*);
u3_post
u3a_to_off_fn(u3_noun);
u3a_noun*
u3a_to_ptr_fn(u3_noun);
u3_noun
u3a_head(u3_noun);
u3_noun
u3a_tail(u3_noun);
void
u3a_post_info(u3_post);

    /**  Allocation.
    **/
      /* Word-aligned allocation.
      */
        /* u3a_walloc(): allocate storage measured in words.
        */
          void*
          u3a_walloc(c3_w len_w);

        /* u3a_cell_spare(): on an inner road, put the cells its cell
        **                   cache set aside (u3a_cell_spare_no of them,
        **                   when the cache was made) where the next
        **                   allocations find them. u3m_bail() calls it,
        **                   so that building the error ball can't run
        **                   out of memory in turn. a road with no cache
        **                   has allocated nothing outside its sand zone,
        **                   and has all the room of its counted heap.
        */
          void
          u3a_cell_spare(void);

        /* u3a_sand_big: a block of this many words or more is not sand:
        **               it is counted, freed and resized in place.
        */
#         define u3a_sand_big  128

        /* u3a_sand_open(): set aside the sand zone of u3R, a road just
        **                  leapt to, before anything is allocated on it.
        */
          void
          u3a_sand_open(void);

        /* u3a_here(): [som_p] is in the heap of [rod_u], with its sand.
        */
          c3_t
          u3a_here(u3a_road* rod_u, u3_post som_p);

        /* u3a_in_sand(): indirect [som] is in the sand zone of [rod_u]:
        **                memory of that road which every seniority test
        **                takes for senior.
        */
          static inline c3_t
          u3a_in_sand(u3a_road* rod_u, u3_noun som)
          {
            if ( !(rod_u->how.fag_w & u3a_flag_zone) ) {
              return 0;
            }
            else {
              u3_post off_p = u3a_to_off(som);

              return ( c3y == u3a_is_north(rod_u) )
                   ? ((off_p >= rod_u->bas_p) && (off_p < rod_u->rut_p))
                   : ((off_p >= rod_u->rut_p) && (off_p < rod_u->bas_p));
            }
          }

        /* u3a_celloc_cold(): allocate a cell, out of line: the home road,
        **                    an empty cell cache, the counting builds.
        */
          c3_w*
          u3a_celloc_cold(void);

        /* u3a_celloc_try(): a cell from the cell cache of an inner road,
        **                   or 0.  In line: four loads and a store.
        */
          static inline c3_w*
          u3a_celloc_try(void)
          {
#if !defined(U3NC_STAT) && !defined(U3_CPU_DEBUG)
            u3a_road* rod_u = u3R;
            c3_w      hav_w = rod_u->cel.hav_w;

            //  the home road has no cache, and so never has any
            //
            if ( c3_likely(hav_w) ) {
              rod_u->cel.hav_w = --hav_w;
              return (c3_w*)u3a_into(u3to(u3_post, rod_u->cel.cel_p)[hav_w]);
            }
            //  a sand zone with room: the cell is its next four words,
            //  which lie outside [rut, hat) and so are senior from birth
            //
            else if ( rod_u->how.fag_w & u3a_flag_sand ) {
              if ( rod_u->hep.dir_ws > 0 ) {
                u3_post pot_p = rod_u->san_p;
                u3_post new_p = pot_p + c3_wiseof(u3a_cell);

                if ( c3_likely(new_p <= rod_u->rut_p) ) {
                  rod_u->san_p = new_p;
                  return (c3_w*)u3a_into(pot_p);
                }
              }
              else {
                u3_post new_p = rod_u->san_p - c3_wiseof(u3a_cell);

                if ( c3_likely(new_p >= rod_u->rut_p) ) {
                  rod_u->san_p = new_p;
                  return (c3_w*)u3a_into(new_p);
                }
              }
            }
#endif
            return 0;
          }

        /* u3a_celloc(): allocate a cell.
        */
          static inline c3_w*
          u3a_celloc(void)
          {
            c3_w* cel_w = u3a_celloc_try();

            return c3_likely(cel_w) ? cel_w : u3a_celloc_cold();
          }

#ifdef U3NC_STAT
        /* u3a_Cel_d: cells allocated (-Dska-stat).
        */
          extern c3_d u3a_Cel_d;
#endif

        /* u3a_wfree(): free storage.
        */
          void
          u3a_wfree(void* lag_v);

        /* u3a_wtrim(): trim storage. produces it, where it is now.
        */
          void*
          u3a_wtrim(void* tox_v, c3_w old_w, c3_w len_w);

        /* u3a_wealloc(): word realloc.
        */
          void*
          u3a_wealloc(void* lag_v, c3_w old_w, c3_w len_w);

        /* u3a_pile_prep(): initialize stack control, for frames of
        **                  [len_w] bytes, a constant.
        **
        **   the stack has no check against the hat: it relies on the
        **   guard page, which a push can step over only by leaving a
        **   page of it unwritten. so each frame pushed must write at
        **   least one word, and be at most half a page: then what goes
        **   unwritten between two writes (the tail of one frame, the
        **   head of the next, the alignment) is less than a page. the
        **   bound is checked here when compiling: a pile with larger
        **   frames needs a push that keeps the guard ahead of the cap,
        **   as _extend_heap() does for the hat.
        */
#         define u3a_pile_frame_max  ((((c3_w)1 << u3a_page) * u3a_word_bytes) / 2)
#         define u3a_pile_prep(pil_u, len_w, alg_w)                      \
            ({ _Static_assert((len_w) <= u3a_pile_frame_max,             \
                              "u3a_pile_prep: frame over half a page");  \
               u3a_pile_prep_raw((pil_u), (len_w), (alg_w)); })

        /* u3a_pile_prep_raw(): initialize stack control, unchecked: for a
        **                      frame size known only when running, which
        **                      the caller keeps within u3a_pile_frame_max.
        */
          void
          u3a_pile_prep_raw(u3a_pile* pil_u, c3_w len_w, c3_w alg_w);

      /* C-style aligned allocation - *not* compatible with above.
      */
        /* u3a_malloc(): aligned storage measured in bytes.
        */
          void*
          u3a_malloc(c3_z len_z);

        /* u3a_calloc(): aligned storage measured in bytes.
        */
          void*
          u3a_calloc(c3_z num_z, c3_z len_z);

        /* u3a_realloc(): aligned realloc in bytes.
        */
          void*
          u3a_realloc(void* lag_v, c3_z old_z, c3_z len_z);

        /* u3a_free(): free for aligned malloc.
        */
          void
          u3a_free(void* tox_v);

      /* Reference and arena control.
      */
        /* u3a_gain(): gain a reference count in normal space.
        */
          u3_weak
          u3a_gain(u3_weak som);
#         define u3k(som) ({                                                    \
            u3_noun __som = som;                                                \
            ( c3y == u3a_is_cat(__som) ) ? __som : u3a_gain(__som);             \
          })

        /* u3a_Take_home_t: an exit to home is taking its caches: takes
        **                  canonicalize into the home-road hashcons set
        **                  (_ca_take_sole()), and loses of home nouns go
        **                  to the home lose list (u3a_lose_later()). set
        **                  only on the home road.
        */
          extern c3_t u3a_Take_home_t;

        /* u3a_Take_open_t: the takes of an exit to home are under way,
        **                  the product's included: junior memory holds
        **                  home nouns without counting them, so nothing
        **                  on the home road is freed until they're done
        **                  (asserted under -Dc3dbg, in the lose).
        */
          extern c3_t u3a_Take_open_t;

        /* u3a_lose_later(): lose [som]; during the takes of an exit
        **                   home, at the drain instead. with the home
        **                   lose list full, [som] is leaked, for the
        **                   next grab to free (u3o_check_corrupt).
        */
          void
          u3a_lose_later(u3_noun som);

        /* u3a_take(): gain, copying juniors.
        */
          u3_noun
          u3a_take(u3_noun som);

        /* u3a_left(): true of junior if preserved.
        */
          c3_o
          u3a_left(u3_noun som);

        /* u3a_lose(): lose a reference.
        */
          void
          u3a_lose(u3_weak som);
#         define u3z(som) ({                                                    \
            u3_noun __som = som;                                                \
            ( c3y == u3a_is_cat(__som) ) ? (void)0 : u3a_lose(__som);           \
          })

        /* u3a_lose_free(): lose an indirect noun: u3a_lose() for a caller
        **                  that has found the count at 1 and the noun on
        **                  u3R, straight to the loop that frees.
        */
          void
          u3a_lose_free(u3_weak som);

        /* u3a_wash(): wash all lazy mugs in subtree.  RETAIN.
        */
          void
          u3a_wash(u3_noun som);

        /* u3a_use(): reference count.
        */
          c3_w
          u3a_use(u3_noun som);

        /* u3a_wed(): unify the equal nouns in slots [a] and [b]: merge
        **            them on this road or a senior one below home, else,
        **            on an inner road, point one slot at the other's
        **            value.
        */
          void
          u3a_wed(u3_noun *restrict a, u3_noun *restrict b);

        /* u3a_lose_ent, u3a_lose_chunk: an inner road's lose list
        **                   (lol_p): a stack of chunks in its heap.
        */
          typedef struct {
            u3_post rod_p;                      //  the road the value is on
            u3_noun val;                        //  u3_none once lost
          } u3a_lose_ent;

          typedef struct {
            u3_post      nex_p;                 //  older chunk
            c3_w         len_w;                 //  entries published
            u3a_lose_ent ent_u[];
          } u3a_lose_chunk;

        /* u3a_lose_drain(): lose the values unification unpointed from
        **                   slots on this road, and copy the other
        **                   entries of the child's list [lol_p] up. after
        **                   every take of the exit from road [kid_p];
        **                   this road's list stood at entry [bot_w] of
        **                   chunk [bot_p] as the exit began, after
        **                   u3m_fall(). (all unused on the home road.)
        */
          void
          u3a_lose_drain(u3_post kid_p,
                         u3_post lol_p,
                         u3_post bot_p,
                         c3_w    bot_w);

        /* u3a_lose_mark(): mark this road's lose list, for a grab.
        */
          c3_w
          u3a_lose_mark(void);

        /* u3a_lose_leap(): a new excursion from the home road, or a
        **                  signal's reset of it: lose what an interrupted
        **                  exit left on the home lose list. home road only.
        */
          void
          u3a_lose_leap(void);

        /* u3a_lose_size(): restart the home lose list at [min_w] entries,
        **                  at most [max_w] (tests). home road only, empty.
        */
          void
          u3a_lose_size(c3_w min_w, c3_w max_w);

        /* u3a_lose_report(): log the home lose list's drops at its ceiling.
        **                    between events.
        */
          void
          u3a_lose_report(void);

        /* u3a_Defer_max_w: most nouns with deferred gains at once.
        */
          extern c3_w u3a_Defer_max_w;

        /* u3a_defer_open(): defer home-road refcount gains, cancelling
        **                   them against loses, until u3a_defer_close().
        **                   a hook for u3m_soft_with().
        */
          void
          u3a_defer_open(void);

        /* u3a_defer_close(): write the gains still pending, stop deferring.
        */
          void
          u3a_defer_close(void);

        /* u3a_lose_ends(): yes if losing [dog], an indirect noun of
        **                  the home road, on the home road now would
        **                  free it: its count is 1, and no gain on it
        **                  is deferred. for measurement.
        */
          c3_t
          u3a_lose_ends(u3_noun dog);

        /* u3a_luse(): check refcount sanity.
        */
          void
          u3a_luse(u3_noun som);

        /* u3a_mark_ptr(): mark a pointer for gc.  Produce size.
        */
          c3_w
          u3a_mark_ptr(void* ptr_v);

        /* u3a_mark_mptr(): mark a u3_malloc-allocated ptr for gc.
        */
          c3_w
          u3a_mark_mptr(void* ptr_v);

        /* u3a_mark_rptr(): mark a refcounted, word-aligned ptr for gc.
        */
          c3_w
          u3a_mark_rptr(void* ptr_v);

        /* u3a_marked(): [som] was marked, without marking it.
        */
          c3_t
          u3a_marked(u3_noun som);

        /* u3a_mark_noun(): mark a noun for gc.  Produce size.
        */
          c3_w
          u3a_mark_noun(u3_noun som);

        /* u3a_mark_road(): mark ad-hoc persistent road structures.
        */
          u3m_quac*
          u3a_mark_road();

        /* u3a_reclaim(): clear ad-hoc persistent caches to reclaim memory.
        */
          void
          u3a_reclaim(void);

        /* u3a_relocate_post(): replace post with relocation pointer (unchecked).
        */
          void
          u3a_relocate_post(u3_post *som_p);

        /* u3a_mark_relocate_post(): replace post with relocation pointer (checked).
        */
          u3_post
          u3a_mark_relocate_post(u3_post som_p, c3_t *fir_t);

        /* u3a_relocate_noun(): replace noun with relocation reference, recursively.
        */
          void
          u3a_relocate_noun(u3_noun *som);

        /* u3a_rewrite_compact(): rewrite pointers in ad-hoc persistent road structures.
        */
          void
          u3a_rewrite_compact(void);

        /* u3a_count_noun(): count size of noun.
        */
          c3_w
          u3a_count_noun(u3_noun som);

        /* u3a_discount_noun(): clean up after counting a noun.
        */
          c3_w
          u3a_discount_noun(u3_noun som);

        /* u3a_count_ptr(): count a pointer for gc.  Produce size.  */
          c3_w
          u3a_count_ptr(void* ptr_v);

        /* u3a_discount_ptr(): discount a pointer for gc.  Produce size.  */
          c3_w
          u3a_discount_ptr(void* ptr_v);

        /* u3a_idle(): measure free-lists in [rod_u]
        */
          c3_w
          u3a_idle(u3a_road* rod_u);

        /* u3a_ream(): ream free-lists.
        */
          void
          u3a_ream(void);

void
u3a_wait(void);

void
u3a_dash(void);

        /* u3a_sweep(): sweep a fully marked road.
        */
          c3_w
          u3a_sweep(void);

        /* u3a_sweep_quiet(): u3a_sweep(), without logging the words it
        **                    frees as leaks or whose counts it repairs.
        */
          c3_w
          u3a_sweep_quiet(void);

        /* u3a_sweep_leaked(): words the last sweep found leaked, and freed.
        */
          c3_w
          u3a_sweep_leaked(void);

        /* u3a_pack_seek(): sweep the heap, modifying boxes to record new addresses.
        */
          void
          u3a_pack_seek(u3a_road* rod_u);

        /* u3a_pack_move(): sweep the heap, moving boxes to new addresses.
        */
          void
          u3a_pack_move(u3a_road* rod_u);

        /* u3a_sane(): check allocator sanity.
        */
          void
          u3a_sane(void);

        /* u3a_lush(): leak push.
        */
          c3_w
          u3a_lush(c3_w lab_w);

        /* u3a_lop(): leak pop.
        */
          void
          u3a_lop(c3_w lab_w);

        /* u3a_print_time: print microsecond time.
        */
          void
          u3a_print_time(c3_c* str_c, c3_c* cap_c, c3_d mic_d);

        /* u3a_print_quac: print a quac memory report.
        */
          void
          u3a_print_quac(FILE* fil_u, c3_h den_h, u3m_quac* mas_u);

        /* u3a_print_memory(): print memory amount to file descriptor.
        */
          void
          u3a_print_memory(FILE* fil_u, c3_c* cap_c, c3_w wor_w);

        /* u3a_print_memory(): print memory amount to string.
        */
          void
          u3a_print_memory_str(c3_c* str_c, c3_c* cap_c, c3_w wor_w);

        /* u3a_prof(): mark/measure/print memory profile. RETAIN.
        */
          u3m_quac*
          u3a_prof(FILE* fil_u, u3_noun mas);

        /* u3a_maid(): maybe print memory.
        */
          c3_w
          u3a_maid(FILE* fil_u, c3_c* cap_c, c3_w wor_w);

        /* u3a_quac_free(): free quac memory.
        */
          void
          u3a_quac_free(u3m_quac* qua_u);

        /* u3a_uncap_print_memory(): un-captioned print memory amount.
        */
          void
          u3a_uncap_print_memory(FILE* fil_u, c3_w byt_w);

        /* u3a_deadbeef(): write 0xdeadbeef from hat to cap.
        */
          void
          u3a_deadbeef(void);

        /* u3a_walk_fore(): preorder traversal, visits ever limb of a noun.
        **
        **   cells are visited *before* their heads and tails
        **   and can shortcircuit traversal by returning [c3n]
        */
          void
          u3a_walk_fore(u3_noun    a,
                        void*      ptr_v,
                        void     (*pat_f)(u3_atom, void*),
                        c3_o     (*cel_f)(u3_noun, void*));

        /* u3a_string(): `a` as an on-loom c-string.
        */
          c3_c*
          u3a_string(u3_atom a);

        /* u3a_loom_sane(): sanity checks the state of the loom for obvious corruption
        */
          void
          u3a_loom_sane(void);

#endif /* ifndef U3_ALLOCATE_H */
