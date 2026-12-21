/// @file

#include "noun.h"
#include "events.h"

#include <errno.h>
#include <signal.h>
#include <string.h>
#ifndef U3_OS_windows
#include <sys/wait.h>
#endif

/* _setup(): prepare for tests.
*/
static void
_setup(void)
{
  u3m_boot_lite(1 << 24);
}

static u3_noun
_nock_fol(u3_noun fol)
{
  return u3n_nock_on(u3_nul, fol);
}

static c3_i
_test_nock_meme(void)
{
  //  (jam !=(=(~ =|(i=@ |-(?:(=(i ^~((bex 32))) ~ [i $(i +(i))]))))))
  //
  const c3_y buf_y[] = {
    0xe1, 0x16, 0x1b,  0x4, 0x1b, 0xe1, 0x20, 0x58, 0x1c, 0x76, 0x4d, 0x96, 0xd8,
    0x31, 0x60,  0x0,  0x0,  0x0,  0x0, 0xd8,  0x8, 0x37, 0xce,  0xd, 0x92, 0x21,
    0x83, 0x68, 0x61, 0x87, 0x39, 0xce, 0x4d,  0xe, 0x92, 0x21, 0x87, 0x19,  0x8
  };
  u3_noun fol = u3s_cue_bytes(sizeof(buf_y), buf_y);
  u3_noun gon;
  c3_h    i_w;
  c3_i  ret_i = 1;

  for ( i_w = 0; i_w < 3; i_w++ ) {
    gon = u3m_soft(0, _nock_fol, u3k(fol));

    if ( c3n == u3r_p(gon, c3__meme, 0) ) {
      u3m_p("nock meme unexpected mote", u3h(gon));
      ret_i = 0;
      u3z(gon);
      break;
    }

    u3z(gon);
  }

  u3z(fol);

  return ret_i;
}

/* _ward_fol(): a recursion without end that isn't in tail position, so
**              that each level leaves a frame on the road's stack, for
**              a subject [formula count]:
**
**                0: +(next), by nock 9 on a new core [formula +(count)]
**                1: +(next), by nock 9 on the same core
**                2: +(next), by nock 2 on a new subject
**                3: +(next), by nock 2 on the same subject
**
**   the ones that make nothing push nothing between two frames.
*/
static u3_noun
_ward_fol(c3_w kin_w)
{
  u3_noun nex = ( kin_w & 1 )
              ? u3nc(0, 1)
              : u3nc(u3nc(0, 2), u3nt(4, 0, 3));

  return ( kin_w & 2 )
       ? u3nc(4, u3nt(2, nex, u3nc(0, 2)))
       : u3nc(4, u3nt(9, 2, nex));
}

/* _ward_run(): u3m_soft() test fn: with [pad kin] as [arg], runs
**              _ward_fol(kin) under [pad] words of stack.
*/
static u3_noun
_ward_run(u3_noun arg)
{
  u3_noun  fol = _ward_fol(u3t(arg));
  u3a_pile pil_u;

  if ( u3h(arg) ) {
    u3a_pile_prep_raw(&pil_u, u3h(arg) * sizeof(c3_w), sizeof(c3_w));
    u3a_push(&pil_u);
  }

  return u3n_nock_on(u3nc(u3k(fol), 0), fol);
}

/* _ward_deep(): u3m_soft() test fn: _ward_run(), a road down.
*/
static u3_noun
_ward_down(u3_noun aga, u3_noun agb)
{
  return _ward_run(aga);
}

static u3_noun
_ward_deep(u3_noun arg)
{
  return u3m_soft_run(u3_nul, _ward_down, arg, u3_nul);
}

/* _test_ward(): a stack that runs into the guard page, with its frames
**               at every offset to the page.
**
**   the fault handler judges a hit on the guard page by the road's cap.
**   the interpreter writes a frame under a cap that it has just moved:
**   if the road still holds the old one, and that write is the first to
**   touch the page, and the old cap is on the page before, the hit is
**   taken for a bogus one, which is fatal.
**
**   for that the frame must reach past what the level has pushed, and
**   the edge of the page must fall within it. so: recursions that push
**   little or nothing between frames, each from [_ward_pad] offsets
**   (more words than a level takes), on the road of the event and on
**   one within it, which grows the other way.
*/
#define _ward_pad  16

static c3_i
_test_ward(void)
{
  c3_i ret_i = 1;
  c3_w pad_w, kin_w;

  for ( kin_w = 0; kin_w < 8; kin_w++ ) {
    for ( pad_w = 0; pad_w < _ward_pad; pad_w++ ) {
      u3_noun arg = u3nc(pad_w, kin_w & 3);
      u3_noun gon = u3m_soft(0, (kin_w & 4) ? _ward_deep : _ward_run, arg);

      if ( c3n == u3r_p(gon, c3__meme, 0) ) {
        u3m_p("ward: unexpected mote", u3h(gon));
        ret_i = 0;
      }
      u3z(gon);
    }
  }

  return ret_i;
}

/* _step_run(): u3m_soft() test fn: moves the hat past the guard page
**              in one allocation that nothing writes, then pushes the
**              stack down to a word written in that allocation, past
**              the guard. (with no guard page: half the free space.)
**
**   produces [%ward ~] if the guard wasn't between the watermarks to
**   begin with, and [%step ?] if the push got there: whether the word
**   it went to had been overwritten.
*/
static u3_noun
_step_run(u3_noun arg)
{
  const c3_w   pag_w = (c3_w)1 << u3a_page;
  const c3_w   sen_w = 0x5a5a5a5a;
  const c3_t   nor_t = (c3y == u3a_is_north(u3R));
  u3_post      sen_p;
  c3_w         len_w, num_w, i_w;
  u3a_pile     pil_u;

#ifdef U3_GUARD_PAGE
  const c3_w   gar_w = u3P.gar_w;
  u3_post      low_p, hig_p;

  u3m_water(&low_p, &hig_p);

  if (  ((low_p >> u3a_page) >= gar_w)
     || ((hig_p >> u3a_page) <= gar_w) )
  {
    return u3nc(c3_s4('w','a','r','d'), u3_nul);
  }

  //  as many words as reach from the hat across the guard page, and
  //  two pages more
  //
  len_w  = ( nor_t )
         ? ((gar_w + 1) << u3a_page) - u3R->hat_p
         : u3R->hat_p - (gar_w << u3a_page);
  len_w += 2 * pag_w;
#else
  len_w  = u3a_open(u3R) / 2;
#endif

  u3a_walloc(len_w);

  //  a word in the allocation's outermost page, beyond the guard
  //
  sen_p = ( nor_t )
        ? u3R->hat_p - (pag_w / 2)
        : u3R->hat_p + (pag_w / 2);
  *u3to(c3_w, sen_p) = sen_w;

  //  push words from the cap until the last one is written there
  //
  num_w = ( nor_t )
        ? u3R->cap_p - sen_p
        : (sen_p - u3R->cap_p) + 1;

  u3a_pile_prep(&pil_u, sizeof(c3_w), sizeof(c3_w));

  for ( i_w = 0; i_w < num_w; i_w++ ) {
    *(c3_w*)u3a_push(&pil_u) = i_w;
  }

  return u3nc(c3__step, __(sen_w != *u3to(c3_w, sen_p)));
}

/* _step_deep(): u3m_soft() test fn: _step_run(), a road down.
*/
static u3_noun
_step_down(u3_noun aga, u3_noun agb)
{
  return _step_run(aga);
}

static u3_noun
_step_deep(u3_noun arg)
{
  return u3m_soft_run(u3_nul, _step_down, arg, u3_nul);
}

/* _test_step(): a stack that runs into a heap grown past the guard page.
**
**   the heap grows by whole pages, which it doesn't write: one
**   allocation can carry the hat past the guard page without touching
**   it. a stack that then grows past the hat must still hit a guard and
**   bail, not write into the heap. on both road directions. (a build
**   with no guard page checks each push against the hat instead.)
*/
static c3_i
_test_step(void)
{
  c3_i ret_i = 1;
  c3_w kin_w;

  for ( kin_w = 0; kin_w < 2; kin_w++ ) {
    u3_noun gon = u3m_soft(0, kin_w ? _step_deep : _step_run, u3_nul);

    if ( c3n == u3r_p(gon, c3__meme, 0) ) {
      fprintf(stderr, "step (%s road): ", kin_w ? "inner" : "event");
      u3m_p("unexpected", gon);
      ret_i = 0;
    }
    u3z(gon);
  }

  return ret_i;
}

static c3_i
_test_meme(void)
{
  c3_i ret_i = 1;

  if ( !_test_nock_meme() ) {
    fprintf(stderr, "test nock meme: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_ward() ) {
    fprintf(stderr, "test ward: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_step() ) {
    fprintf(stderr, "test step: failed\r\n");
    ret_i = 0;
  }

  return ret_i;
}

/* _soft_cax_bail(): bail from inside a virtualization-with-cache frame.
*/
static u3_noun
_soft_cax_bail(u3_noun aga, u3_noun agb)
{
  u3z(aga);
  u3z(agb);
  return u3m_bail(c3__exit);
}

/* _test_soft_cax(): u3m_soft_cax catches a bail rather than asserting.
**
**   Regression test for a bitness bug: u3m_soft_cax was the only one of
**   the four _setjmp(u3R->esc.buf) trap sites without the VERE64 split.
**   Under VERE64, u3m_bail stores the ball in u3R->esc.why_w and longjmps
**   with a literal 1, since a 64-bit noun does not fit in longjmp's int
**   return.  Reading the setjmp value as the bail therefore produced 1,
**   and the catch arm's u3_assert(_(u3du(why))) failed on an atom.
**
**   Reachable in production through jets/e/mice.c, so any bail under
**   mock-with-cache aborted a 64-bit runtime.
*/
static c3_i
_test_soft_cax(void)
{
  //  a true exit produces [[2 tax] ~]
  //
  u3_noun pro = u3m_soft_cax(_soft_cax_bail, 0, 0);
  c3_i  ret_i = 1;

  if (  (c3n == u3du(pro))
     || (c3n == u3du(u3h(pro)))
     || (2 != u3h(u3h(pro))) )
  {
    u3m_p("test soft_cax: unexpected product", pro);
    ret_i = 0;
  }

  u3z(pro);
  return ret_i;
}

/* _road_made(): the parts of the current road that have been made: bit
**   0 its heap, bit 1 its cell cache, bits 2 and up its ten tables.
*/
static c3_w
_road_made(void)
{
  c3_w tab_w[12] = {
    u3R->hep.siz_w,    u3R->cel.cel_p,
    u3R->cax.har_p,    u3R->cax.per_p,    u3R->cax.for_p,
    u3R->jed.war_p,    u3R->jed.cod_p,    u3R->jed.han_p,
    u3R->jed.bas_p,    u3R->byc.har_p,    u3R->lop_p,
    u3R->dup_p
  };
  c3_w mad_w = 0, i_w;

  for ( i_w = 0; i_w < 12; i_w++ ) {
    if ( tab_w[i_w] ) mad_w |= ((c3_w)1 << i_w);
  }
  return mad_w;
}

/* _test_road_lazy(): an inner road is entered with nothing made. its
**   first allocation makes its heap and its cell cache, with the spare
**   cells a bail hands over; reading a table makes nothing, and a put
**   makes that table alone, a memo cache with its bound.
*/
static c3_i
_test_road_lazy(void)
{
  c3_i ret_i = 1;

  u3m_hate(0);

  if ( _road_made() || u3R->bug.mer || (u3R->hat_p != u3R->rut_p) ) {
    fprintf(stderr, "road lazy: made at entry: %" PRIxc3_w "\r\n", _road_made());
    ret_i = 0;
  }

  //  reads make nothing
  //
  if (  (u3_none != u3h_get(u3R->jed.cod_p, 5))
     || (u3_none != u3z_find(u3z_memo_keep, 7))
     || (0 != u3h_wyt(u3R->byc.har_p))
     || _road_made() )
  {
    fprintf(stderr, "road lazy: made by a read: %" PRIxc3_w "\r\n", _road_made());
    ret_i = 0;
  }

  //  the first allocation: the heap and the cell cache
  //
  {
    u3_noun  som = u3nc(1, 2);
    u3_post* mer_p;
    c3_w     hav_w, i_w;

    if ( 0x3 != _road_made() ) {
      fprintf(stderr, "road lazy: after a cell: %" PRIxc3_w "\r\n", _road_made());
      ret_i = 0;
    }
    u3z(som);

    mer_p = u3to(u3_post, u3R->cel.cel_p) + u3a_cell_cap;
    for ( i_w = 0; i_w < u3a_cell_spare_no; i_w++ ) {
      if ( !mer_p[i_w] ) {
        fprintf(stderr, "road lazy: spare cell %" PRIc3_w " missing\r\n", i_w);
        ret_i = 0;
      }
    }

    //  handed over once, as a bail does
    //
    hav_w = u3R->cel.hav_w;
    u3a_cell_spare();
    if ( (hav_w + u3a_cell_spare_no) != u3R->cel.hav_w ) {
      fprintf(stderr, "road lazy: spare cells not handed over\r\n");
      ret_i = 0;
    }
    u3a_cell_spare();
    if ( (hav_w + u3a_cell_spare_no) != u3R->cel.hav_w ) {
      fprintf(stderr, "road lazy: spare cells handed over twice\r\n");
      ret_i = 0;
    }
  }

  //  a put: that table alone, bounded
  //
  u3z_save(u3z_memo_keep, 7, 8);

  if (  (0xb != _road_made())
     || (u3C.per_w != u3to(u3h_root, u3R->cax.per_p)->max_w)
     || (8 != u3z_find(u3z_memo_keep, 7)) )
  {
    fprintf(stderr, "road lazy: after a memo save: %" PRIxc3_w "\r\n", _road_made());
    ret_i = 0;
  }

  u3m_love(u3_nul);

  if ( 8 != u3z_find(u3z_memo_keep, 7) ) {
    fprintf(stderr, "road lazy: memo not promoted\r\n");
    ret_i = 0;
  }

  return ret_i;
}

/* _trap_soft_fail(): u3m_soft() test fn, fails.
*/
static u3_noun
_trap_soft_fail(u3_noun arg)
{
  return u3m_bail(c3__exit);
}

/* _trap_done(): u3m_home_trap() test fn: returns.
*/
static void
_trap_done(void* ptr_v)
{
  *(c3_o*)ptr_v = c3y;
}

/* _trap_bail(): u3m_home_trap() test fn: bails with [*ptr_v], on the
**               home road.
*/
static void
_trap_bail(void* ptr_v)
{
  u3m_bail(*(c3_m*)ptr_v);
}

/* _trap_signal(): u3m_home_trap() test fn: signals [*ptr_v].
*/
static void
_trap_signal(void* ptr_v)
{
  u3m_signal(*(c3_m*)ptr_v);
}

/* _trap_fill(): u3m_home_trap() test fn: conses on the home road until
**               the loom runs out, as a migration into a small loom does.
*/
static void
_trap_fill(void* ptr_v)
{
  u3_noun lis = u3_nul;

  (void)ptr_v;

  while ( 1 ) {
    lis = u3nc(u3_nul, lis);
  }
}

/* _trap_huge(): u3m_home_trap() test fn: one allocation larger than the
**               loom, which the heap refuses before touching the guard.
*/
static void
_trap_huge(void* ptr_v)
{
  (void)ptr_v;
  u3a_walloc(u3C.wor_i);
}

#ifndef U3_OS_windows
/* _trap_child(): run [fun_f] under u3m_home_trap() in a child; produce
**                its wait status. [exp_m] is the mote expected: the
**                child exits 0 if it got it, 1 if not.
*/
static c3_i
_trap_child(void (*fun_f)(void*), c3_m exp_m)
{
  pid_t pid_i = fork();
  c3_i  sat_i;

  if ( pid_i < 0 ) {
    fprintf(stderr, "home trap: fork: %s\r\n", strerror(errno));
    exit(1);
  }

  if ( 0 == pid_i ) {
    c3_m sig_m = u3m_home_trap(fun_f, 0);
    _exit( (exp_m == sig_m) ? 0 : 1 );
  }

  if ( pid_i != waitpid(pid_i, &sat_i, 0) ) {
    fprintf(stderr, "home trap: waitpid: %s\r\n", strerror(errno));
    exit(1);
  }

  return sat_i;
}

/* _trap_none_child(): u3m_signal() with no trap set, in a child.
*/
static c3_i
_trap_none_child(void)
{
  pid_t pid_i = fork();
  c3_i  sat_i;

  if ( pid_i < 0 ) {
    fprintf(stderr, "home trap: fork: %s\r\n", strerror(errno));
    exit(1);
  }

  if ( 0 == pid_i ) {
    fprintf(stderr, "home trap: expected below: an abort, with no trap set\r\n");
    u3m_signal(c3__meme);
    _exit(1);
  }

  if ( pid_i != waitpid(pid_i, &sat_i, 0) ) {
    fprintf(stderr, "home trap: waitpid: %s\r\n", strerror(errno));
    exit(1);
  }

  return sat_i;
}
#endif

/* _test_home_trap(): u3m_home_trap() catches what ends home-road work
**                    outside an event, and u3m_signal() with no trap
**                    set aborts instead of jumping.
*/
static c3_i
_test_home_trap(void)
{
  c3_i ret_i = 1;
  c3_m sig_m, how_m;
  c3_o don_o = c3n;

  //  a return produces 0
  //
  if ( (0 != (sig_m = u3m_home_trap(_trap_done, &don_o))) || (c3y != don_o) ) {
    fprintf(stderr, "home trap: return: %"PRIc3_w"\r\n", (c3_w)sig_m);
    ret_i = 0;
  }

  //  a bail on the home road comes back as its mote, instead of
  //  aborting; and a signal as its own
  //
  how_m = c3__exit;

  if ( c3__exit != (sig_m = u3m_home_trap(_trap_bail, &how_m)) ) {
    fprintf(stderr, "home trap: bail: %"PRIc3_w"\r\n", (c3_w)sig_m);
    ret_i = 0;
  }

  how_m = c3__intr;

  if ( c3__intr != (sig_m = u3m_home_trap(_trap_signal, &how_m)) ) {
    fprintf(stderr, "home trap: signal: %"PRIc3_w"\r\n", (c3_w)sig_m);
    ret_i = 0;
  }

  //  the trap is let go: an event's trap still works after it
  //
  {
    u3_noun gon = u3m_soft(0, _trap_soft_fail, u3_nul);

    if ( c3n == u3r_p(gon, c3__exit, 0) ) {
      fprintf(stderr, "home trap: soft after\r\n");
      ret_i = 0;
    }

    u3z(gon);
  }

#ifndef U3_OS_windows
  //  running out of loom, by the guard page or by the heap's own
  //  check, leaves the loom unusable: in a child
  //
  {
    c3_i sat_i = _trap_child(_trap_fill, c3__meme);

    if ( !WIFEXITED(sat_i) || WEXITSTATUS(sat_i) ) {
      fprintf(stderr, "home trap: fill: %d\r\n", sat_i);
      ret_i = 0;
    }

    sat_i = _trap_child(_trap_huge, c3__meme);

    if ( !WIFEXITED(sat_i) || WEXITSTATUS(sat_i) ) {
      fprintf(stderr, "home trap: huge: %d\r\n", sat_i);
      ret_i = 0;
    }

    sat_i = _trap_none_child();

    if ( !WIFSIGNALED(sat_i) || (SIGABRT != WTERMSIG(sat_i)) ) {
      fprintf(stderr, "home trap: no trap: %d\r\n", sat_i);
      ret_i = 0;
    }
  }
#endif

  return ret_i;
}

/* main(): run all test cases.
*/
/* _defer_pair(): u3m_soft() test fn, produces [arg arg].
*/
static u3_noun
_defer_pair(u3_noun arg)
{
  return u3nc(u3k(arg), u3k(arg));
}

/* _defer_fail(): u3m_soft() test fn, fails.
*/
static u3_noun
_defer_fail(u3_noun arg)
{
  return u3m_bail(c3__exit);
}

/* _defer_hom: the home noun that _defer_open_fail() gains.
*/
static u3_noun _defer_hom;

/* _defer_open_fail(): u3m_soft_with() hook: opens the window, gains
**                     [_defer_hom] as a take does, then fails as a take
**                     out of memory on the home road does.
*/
static void
_defer_open_fail(void)
{
  u3a_defer_open();
  u3k(_defer_hom);
  u3m_signal(c3__meme);
}

/* _test_defer(): deferred gains across a successful exit into home.
**
**   each armed step must leave [hom]'s count where an unarmed control
**   leaves it, without writing it while the window is open.
*/
static c3_i
_test_defer(void)
{
  c3_i    ret_i = 1;
  u3_noun hom   = u3nc(u3i_string("deferred"), u3i_string("gains"));
  u3_noun arg, gon;
  c3_w    bas_w, tak_w, rel_w;

  //  control: take product [hom hom], release arg; then release product
  //
  arg   = u3k(hom);
  bas_w = u3a_use(hom);
  gon   = u3m_soft(0, _defer_pair, arg);
  tak_w = u3a_use(hom);
  u3z(gon);
  rel_w = u3a_use(hom);

  if ( tak_w <= bas_w ) {
    fprintf(stderr, "defer: control gained nothing\r\n");
    ret_i = 0;
  }

  //  armed, product kept: nothing written until close, then the same
  //
  arg = u3k(hom);
  gon = u3m_soft_with(0, _defer_pair, arg, u3a_defer_open);

  if ( bas_w != u3a_use(hom) ) {
    fprintf(stderr, "defer: written while open: have %"PRIc3_w", need %"PRIc3_w"\r\n",
                    u3a_use(hom), bas_w);
    ret_i = 0;
  }

  u3a_defer_close();

  if ( tak_w != u3a_use(hom) ) {
    fprintf(stderr, "defer: close: have %"PRIc3_w", need %"PRIc3_w"\r\n",
                    u3a_use(hom), tak_w);
    ret_i = 0;
  }

  u3z(gon);

  //  armed, product released before close: the gains cancel
  //
  arg = u3k(hom);
  gon = u3m_soft_with(0, _defer_pair, arg, u3a_defer_open);
  u3z(gon);
  u3a_defer_close();

  if ( rel_w != u3a_use(hom) ) {
    fprintf(stderr, "defer: cancel: have %"PRIc3_w", need %"PRIc3_w"\r\n",
                    u3a_use(hom), rel_w);
    ret_i = 0;
  }

  //  past the cap, gains on new nouns are written as usual, and the
  //  result is the same: [hom] fills the table, so the product's other
  //  noun (a fresh indirect atom, not in it) spills. NB: it must be
  //  longer than a direct atom on either word size, or it has no count
  //
  {
    c3_w    max_w = u3a_Defer_max_w;
    u3_noun gun;

    arg = u3k(hom);
    u3a_Defer_max_w = 1;
    gon = u3m_soft_with(0, _defer_pair, arg, u3a_defer_open);

    if ( bas_w != u3a_use(hom) ) {
      fprintf(stderr, "defer: cap: hom written while open\r\n");
      ret_i = 0;
    }

    gun = u3m_soft(0, _defer_pair, u3i_string("spilled past the cap"));

    if ( 2 != u3a_use(u3h(u3t(gun))) ) {
      fprintf(stderr, "defer: cap: spill not written: %"PRIc3_w"\r\n",
                      u3a_use(u3h(u3t(gun))));
      ret_i = 0;
    }

    u3a_defer_close();
    u3a_Defer_max_w = max_w;

    if ( tak_w != u3a_use(hom) ) {
      fprintf(stderr, "defer: cap: have %"PRIc3_w", need %"PRIc3_w"\r\n",
                      u3a_use(hom), tak_w);
      ret_i = 0;
    }

    u3z(gun);
    u3z(gon);
  }

  //  a cancelled lose doesn't free: with our own reference released
  //  while the product's gains are pending, [hom] lives on in it
  //
  arg = u3k(hom);
  gon = u3m_soft_with(0, _defer_pair, arg, u3a_defer_open);
  u3z(hom);
  u3a_defer_close();

  if ( c3n == u3r_sing_c("deferred", u3h(u3h(u3t(gon)))) ) {
    fprintf(stderr, "defer: product damaged\r\n");
    ret_i = 0;
  }

  hom = u3k(u3h(u3t(gon)));
  u3z(gon);

  //  a failed event never opens the window: the hook runs only on
  //  success, and the trace is rendered with the window shut
  //
  bas_w = u3a_use(hom);
  gon = u3m_soft_with(0, _defer_fail, u3k(hom), u3a_defer_open);
  u3z(gon);

  if ( bas_w != u3a_use(hom) ) {
    fprintf(stderr, "defer: failure: have %"PRIc3_w", need %"PRIc3_w"\r\n",
                    u3a_use(hom), bas_w);
    ret_i = 0;
  }

  arg = u3k(hom);

  if ( (bas_w + 1) != u3a_use(hom) ) {
    fprintf(stderr, "defer: window open after failure\r\n");
    ret_i = 0;
  }

  u3z(arg);

  //  a failure past the hook, in the takes, finds the window open, with
  //  a gain pending: the signal's reset writes the gain and shuts the
  //  window, and the next event opens it again
  //
  _defer_hom = hom;
  gon = u3m_soft_with(0, _defer_pair, u3_nul, _defer_open_fail);

  if ( 0 == u3h(gon) ) {
    fprintf(stderr, "defer: no failure past the hook\r\n");
    ret_i = 0;
  }

  u3z(gon);

  if ( (bas_w + 1) != u3a_use(hom) ) {
    fprintf(stderr, "defer: pending gain not written after a failure past "
                    "the hook: have %"PRIc3_w", need %"PRIc3_w"\r\n",
                    u3a_use(hom), bas_w + 1);
    ret_i = 0;
  }

  arg = u3k(hom);

  if ( (bas_w + 2) != u3a_use(hom) ) {
    fprintf(stderr, "defer: window open after a failure past the hook\r\n");
    ret_i = 0;
  }

  u3z(arg);
  u3z(hom);   //  the hook's gain

  gon = u3m_soft_with(0, _defer_pair, u3_nul, u3a_defer_open);
  u3z(gon);
  u3a_defer_close();
  u3a_defer_close();
  u3z(hom);
  return ret_i;
}

/* _test_edit_road(): u3i_edit() copies on the home road, edits a
**                    uniquely held cell in place on a junior road, and
**                    copies a cell of the sand zone of a junior road,
**                    which is senior to it.
*/
static c3_i
_test_edit_road(void)
{
  c3_i ret_i = 1;

  //  home road: copied, so a hashcons member can't change under the set
  //
  {
    u3_noun q   = u3nt(1, 2, 3);
    u3_noun pro = u3i_edit(q, 2, 99);

    if ( (pro == q) || (99 != u3h(pro)) || (2 != u3h(u3t(pro))) ) {
      fprintf(stderr, "edit: home road edited in place\r\n");
      ret_i = 0;
    }
    u3z(pro);
  }

  //  junior road without a sand zone: edited in place
  //
  {
    c3_w    san_w = u3C.san_w;
    u3_noun q, pro;
    c3_t    our_t;

    u3C.san_w = 0;
    u3m_hate(0);

    q     = u3nt(1, 2, 3);
    pro   = u3i_edit(q, 2, 99);
    our_t = (pro == q) && (99 == u3h(pro)) && (2 == u3h(u3t(pro)));
    u3z(pro);

    u3m_love(0);
    u3C.san_w = san_w;

    if ( !our_t ) {
      fprintf(stderr, "edit: junior road not edited in place\r\n");
      ret_i = 0;
    }
  }

  //  junior road with a sand zone: the cell is senior to the road, so
  //  the edit copies it, as it copies a cell of the home road
  //
  {
    c3_w    san_w = u3C.san_w;
    u3_noun q, pro;
    c3_t    our_t;

    u3C.san_w = 64;
    u3m_hate(0);

    q     = u3nt(1, 2, 3);
    pro   = u3i_edit(u3k(q), 2, 99);
    our_t = (pro != q) && (99 == u3h(pro)) && (2 == u3h(u3t(pro)))
         && (1 == u3h(q)) && (c3y == u3a_is_senior(u3R, q));
    u3z(pro); u3z(q);

    u3m_love(0);
    u3C.san_w = san_w;

    if ( !our_t ) {
      fprintf(stderr, "edit: sand of a junior road edited in place\r\n");
      ret_i = 0;
    }
  }

  return ret_i;
}

/* _sand_work(): on an inner road, whether its allocations are where
**               they should be: with a sand zone (the tail of [arg]) a
**               cell and a small atom are in the zone and senior to the
**               road, and an atom of u3a_sand_big words or more is
**               counted; without one everything is counted.  The
**               counted atom brings the road's heap and its cell cache:
**               with a zone the cache is empty but for the cells a bail
**               needs, and the next cell is in the zone still.  In either
**               case the home road has no zone.  If the head of [arg] is
**               yes, the same again on a road within this one.
*/
static u3_noun _sand_work(u3_noun arg);

static u3_noun
_sand_inner(u3_noun top, u3_noun zon)
{
  u3_noun arg = u3nc(top, zon);
  u3_noun pro = _sand_work(arg);

  u3z(arg);
  return pro;
}

static u3_noun
_sand_work(u3_noun arg)
{
  c3_t    zon_t = ( c3y == u3t(arg) );
  u3_noun cel   = u3nc(1, 2);
  u3_noun sma   = u3qc_bex(100);
  u3_noun big   = u3qc_bex(u3a_word_bits * (u3a_sand_big + 8));
  c3_t    ok_t  = 1;

  ok_t = ok_t && ( !!(u3R->how.fag_w & u3a_flag_sand) == zon_t );
  ok_t = ok_t && ( (c3y == u3a_is_senior(u3R, cel)) == zon_t );
  ok_t = ok_t && ( (c3y == u3a_is_senior(u3R, sma)) == zon_t );
  ok_t = ok_t && ( u3a_in_sand(u3R, cel) == zon_t );
  ok_t = ok_t && ( u3a_in_sand(u3R, sma) == zon_t );
  ok_t = ok_t && ( c3n == u3a_is_senior(u3R, big) );
  ok_t = ok_t && !u3a_in_sand(u3R, big);
  ok_t = ok_t && ( 1 == u3a_use(big) );
  ok_t = ok_t && !(u3H->rod_u.how.fag_w & u3a_flag_zone);

  if ( zon_t ) {
    u3_noun  nex   = u3nc(3, 4);
    u3_post* mer_p = u3to(u3_post, u3R->cel.cel_p) + u3a_cell_cap;

    ok_t = ok_t && u3R->cel.cel_p && !u3R->cel.hav_w;
    ok_t = ok_t && (u3R->how.fag_w & u3a_flag_sand);
    ok_t = ok_t && u3a_in_sand(u3R, nex);

    for ( c3_w i_w = 0; ok_t && (i_w < u3a_cell_spare_no); i_w++ ) {
      ok_t = ok_t && mer_p[i_w];
    }
    u3z(nex);
  }

  //  a road within this one
  //
  if ( c3y == u3h(arg) ) {
    u3_noun pro = u3m_soft_run(u3_nul, _sand_inner, c3n, u3t(arg));

    ok_t = ok_t && ( 0 == u3h(pro) ) && ( c3y == u3t(pro) );
    u3z(pro);
    ok_t = ok_t && ( !!(u3R->how.fag_w & u3a_flag_zone) == zon_t );
  }

  u3z(big); u3z(sma); u3z(cel);
  return ok_t ? c3y : c3n;
}

/* _sand_run(): _sand_work() on a road of its own and on one within it.
*/
static c3_t
_sand_run(const c3_c* cap_c, c3_t zon_t)
{
  u3_noun pro  = u3m_soft(0, _sand_work, u3nc(c3y, zon_t ? c3y : c3n));
  c3_t    ok_t = ( 0 == u3h(pro) ) && ( c3y == u3t(pro) );

  u3z(pro);
  if ( !ok_t ) {
    fprintf(stderr, "sand: %s: failed\r\n", cap_c);
  }
  return ok_t;
}

/* _test_sand(): sand zones: on inner roads when a size is set and the
**               leak check is off, and never on the home road.
*/
static c3_i
_test_sand(void)
{
  c3_w    san_w = u3C.san_w;
  c3_h    wag_h = u3C.wag_h;
  u3_noun cel   = u3nc(1, 2);
  c3_i    ret_i = 1;

  if (  (&(u3H->rod_u) != u3R)
     || (u3R->how.fag_w & u3a_flag_zone)
     || (c3y == u3a_is_senior(u3R, cel))
     || u3a_in_sand(u3R, cel)
     || (1 != u3a_use(cel)) )
  {
    fprintf(stderr, "sand: a zone on the home road\r\n");
    ret_i = 0;
  }
  u3z(cel);

  u3C.san_w  = 64;
  u3C.wag_h &= ~(c3_h)(u3o_debug_ram | u3o_leak_crash);
  ret_i = _sand_run("a zone on inner roads", 1) && ret_i;

  u3C.wag_h |= u3o_debug_ram;
  ret_i = _sand_run("none under the leak check", 0) && ret_i;

  u3C.wag_h &= ~(c3_h)u3o_debug_ram;
  u3C.san_w  = 0;
  ret_i = _sand_run("none with a size of 0", 0) && ret_i;

  u3C.san_w = san_w;
  u3C.wag_h = wag_h;

  if ( u3H->rod_u.how.fag_w & u3a_flag_zone ) {
    fprintf(stderr, "sand: a zone on the home road afterwards\r\n");
    ret_i = 0;
  }
  return ret_i;
}

/* _reap_fill(): u3m_soft() test fn: leaves half of the road's free
**               memory filled, as roads leave what they have used: with
**               the bytes of a hashtable slot that points nowhere.
*/
static u3_noun
_reap_fill(u3_noun arg)
{
  c3_w  len_w = u3a_open(u3R) / 2;
  c3_w* buf_w = u3a_walloc(len_w);

  memset(buf_w, 0x6b, (size_t)len_w * sizeof(c3_w));
  u3a_wfree(buf_w);
  return arg;
}

/* _reap_fol(): the formula that produces [aga] by running [1 aga] on 0,
**              with the pair of them, [0 1 aga], as a constant.
*/
static u3_noun
_reap_fol(u3_noun aga)
{
  return u3nt(7, u3nc(1, u3nt(0, 1, aga)), u3nq(2, u3nc(0, 2), 0, 3));
}

/* _reap_part(): u3m_soft_run() test fn: makes and runs _reap_fol(aga).
**
**   The key of a program is [0 formula], deduplicated: the key of
**   [1 aga] is the constant, a part of the key of the formula around it.
*/
static u3_noun
_reap_part(u3_noun aga, u3_noun agb)
{
  return u3n_nock_on(u3_nul, _reap_fol(aga));
}

/* _reap_deep(): u3m_soft_run() test fn: _reap_part(agb), [aga] roads down.
*/
static u3_noun
_reap_deep(u3_noun aga, u3_noun agb)
{
  u3_noun gon = ( 0 == aga )
              ? u3m_soft_run(u3_nul, _reap_part, agb, u3_nul)
              : u3m_soft_run(u3_nul, _reap_deep, aga - 1, agb);
  u3_noun pro = u3k(u3t(gon));

  u3z(gon);
  return pro;
}

/* _reap_top(): u3m_soft() test fn: _reap_part(arg), three roads down.
*/
static u3_noun
_reap_top(u3_noun arg)
{
  return _reap_deep(2, arg);
}

/* _test_reap(): a junior program whose key has left before it is reaped.
**
**   u3n_reap() takes the keys and the literals of the programs that the
**   parent road lacks, in the order of the walk. A key met later can be
**   a part of what was taken: its mug slot then holds the address of its
**   copy, and looked up as it is, it reads the parent's table past its
**   end. The memory there is free memory, filled here beforehand.
*/
static c3_i
_test_reap(void)
{
  c3_i    ret_i = 1;
  u3_atom aga;
  u3_noun gon;

  //  the least atom for which the walk (in the order of the mugs) meets
  //  the key of the formula before the key of its part
  //
  for ( aga = 0; ; aga++ ) {
    u3_noun fol = _reap_fol(aga);
    u3_noun key = u3nc(u3_nul, fol);
    c3_o    fit = __( u3r_mug(key) < u3r_mug(u3t(u3h(u3t(fol)))) );

    u3z(key);
    if ( c3y == fit ) {
      break;
    }
  }

  u3z(u3m_soft(0, _reap_fill, u3_nul));
  gon = u3m_soft(0, _reap_top, aga);

  if ( (0 != u3h(gon)) || (aga != u3t(gon)) ) {
    u3m_p("reap: unexpected product", gon);
    ret_i = 0;
  }

  u3z(gon);
  return ret_i;
}

/* _part_run(): u3m_soft_run() test fn: runs formula [aga].
*/
static u3_noun
_part_run(u3_noun aga, u3_noun agb)
{
  return u3n_nock_on(u3_nul, u3k(aga));
}

/* _part_top(): u3m_soft() test fn: makes a formula on this road, runs it
**              a road down, and produces it with its product.
**
**   The road below finds home's program for an equal formula. Its key
**   keeps this road's formula, since senior unification is off for the
**   run (as it is under memory debugging).
*/
static u3_noun
_part_top(u3_noun arg)
{
  u3_noun fol = u3nt(1, 77, 88);
  u3_noun gon;

  u3C.wag_h |= u3o_debug_ram;
  gon = u3m_soft_run(u3_nul, _part_run, u3k(fol), u3_nul);
  u3C.wag_h &= ~u3o_debug_ram;

  return u3nc(fol, gon);
}

/* _test_reap_part(): a junior program whose key hasn't left, but whose
**                    formula has, with the product.
**
**   Home has a program for an equal formula, and the junior one must be
**   merged into it: looked up by its key, whose formula holds the address
**   of its copy where its mug was, it must still be found.
**
**   Home's program is asked of u3n_find(), not read from the road: this
**   file doesn't see the road's layout as the library does on 64-bit
**   windows, where the system's jmp_buf, which the library replaces,
**   aligns the fields that follow it differently.
*/
static c3_i
_test_reap_part(void)
{
  c3_i    ret_i = 1;
  u3_noun fol   = u3nt(1, 77, 88);
  u3_noun gon;
  u3p(u3n_prog) one_p, two_p;

  gon = u3m_soft(0, _nock_fol, u3k(fol));
  u3z(gon);
  one_p = u3n_find(u3_nul, fol);

  gon = u3m_soft(0, _part_top, u3_nul);

  if ( (0 != u3h(gon)) || (c3n == u3r_sing(fol, u3h(u3t(gon)))) ) {
    u3m_p("reap part: unexpected product", gon);
    ret_i = 0;
  }
  u3z(gon);
  two_p = u3n_find(u3_nul, fol);

  if ( one_p != two_p ) {
    fprintf(stderr, "reap part: home's program was replaced, not merged\r\n");
    ret_i = 0;
  }

  u3z(fol);
  return ret_i;
}

/* _take_big(): u3m_soft() test fn: saves in the persistent memo cache
**              a list that the home road has no room to copy: it fills
**              most of this road, and the take needs a frame for each
**              cell besides.
*/
static u3_noun
_take_big(u3_noun arg)
{
  c3_w    len_w = (u3a_open(u3R) / (8 * c3_wiseof(u3a_cell))) * 7;
  u3_noun lis   = u3_nul;
  c3_w    i_w;

  for ( i_w = 0; i_w < len_w; i_w++ ) {
    lis = u3nc(i_w & 0xffff, lis);
  }

  u3z_save(u3z_memo_keep, u3nc(c3__test, u3k(arg)), lis);
  u3z(lis);
  return arg;
}

/* u3m_soft_top(): manage.c's top-level wrapper, for its [pad_w].
*/
u3_noun
u3m_soft_top(c3_w    mil_w,
             c3_w    pad_w,
             u3_funk fun_f,
             u3_noun   arg,
             void    (*hom_f)(void));

/* _wide_bail(): u3m_soft_top() test fn: on a road with a heap, ask for
**   more than the road has. _wide_love() (u3m_Love_f) reads the road's
**   hat as its exit starts.
*/
static u3a_road* _wide_rod_u;
static u3_post   _wide_was_p;
static u3_post   _wide_now_p;

static void
_wide_love(void)
{
  _wide_now_p = _wide_rod_u->hat_p;
}

static u3_noun
_wide_bail(u3_noun arg)
{
  u3_noun cel = u3nc(1, 2);

  _wide_rod_u = u3R;
  _wide_was_p = u3R->hat_p;

  (void)u3a_walloc(u3a_open(u3R) + (((c3_w)1) << u3a_page));
  return cel;
}

/* _test_wide_bail(): an allocation that doesn't fit leaves the hat
**   where it was.
*/
static c3_i
_test_wide_bail(void)
{
  c3_w    san_w = u3C.san_w;
  c3_i    ret_i = 1;
  u3_noun gon;

  u3C.san_w  = 0;
  u3m_Love_f = _wide_love;
  gon = u3m_soft_top(0, (1 << 18), _wide_bail, 0, 0);
  u3m_Love_f = 0;
  u3C.san_w  = san_w;

  if (  (3 != u3h(gon)) || (c3__meme != u3h(u3t(gon)))
     || !_wide_was_p || (_wide_was_p != _wide_now_p) )
  {
    fprintf(stderr, "wide bail: hat %" PRIxc3_w " then %" PRIxc3_w "\r\n",
                    _wide_was_p, _wide_now_p);
    ret_i = 0;
  }
  u3z(gon);
  return ret_i;
}

/* _dir_bail(): u3m_soft_top() test fn: on a road with a heap and a few
**   pages of room, ask for an allocation whose page directory alone
**   doesn't fit. _wide_love() reads the road's hat as its exit starts.
*/
static u3_noun
_dir_bail(u3_noun arg)
{
  u3_noun cel = u3nc(1, 2);
  c3_w    roo_w;

  //  all but a hundred pages, in one allocation the directory has room
  //  for (the loom is too small to need a bigger one)
  //
  roo_w = u3a_open(u3R) >> u3a_page;
  u3_assert( roo_w > 200 );
  (void)u3a_walloc((roo_w - 100) << u3a_page);

  _wide_rod_u = u3R;
  _wide_was_p = u3R->hat_p;

  //  a directory for this many pages is a hundred and two pages
  //
  (void)u3a_walloc(((c3_w)102 << u3a_page) << u3a_page);
  return cel;
}

/* _test_dir_bail(): an allocation whose directory doesn't fit leaves the
**   hat where it was.
*/
static c3_i
_test_dir_bail(void)
{
  c3_w    san_w = u3C.san_w;
  c3_i    ret_i = 1;
  u3_noun gon;

  _wide_was_p = _wide_now_p = 0;

  u3C.san_w  = 0;
  u3m_Love_f = _wide_love;
  gon = u3m_soft_top(0, (1 << 18), _dir_bail, 0, 0);
  u3m_Love_f = 0;
  u3C.san_w  = san_w;

  if (  (3 != u3h(gon)) || (c3__meme != u3h(u3t(gon)))
     || !_wide_was_p || (_wide_was_p != _wide_now_p) )
  {
    fprintf(stderr, "dir bail: hat %" PRIxc3_w " then %" PRIxc3_w "\r\n",
                    _wide_was_p, _wide_now_p);
    ret_i = 0;
  }
  u3z(gon);
  return ret_i;
}

/* _huge_bail(): u3m_soft_top() test fn: ask for the most words there
**   are, and for the most less a page.
*/
static u3_noun
_huge_bail(u3_noun arg)
{
  c3_w len_w = ( arg ) ? ((c3_w)0 - ((c3_w)1 << u3a_page) + 2) : ((c3_w)0 - 1);
  c3_w* ptr_w = u3a_walloc(len_w);

  return u3nc(u3a_outa(ptr_w), 0);
}

/* _test_huge_bail(): a request for more words than there are pages to
**   number bails %meme; it isn't rounded to a few pages.
*/
static c3_i
_test_huge_bail(void)
{
  c3_w    san_w = u3C.san_w;
  c3_i    ret_i = 1;
  u3_noun gon;

  u3C.san_w = 0;

  for ( c3_w i_w = 0; i_w < 2; i_w++ ) {
    gon = u3m_soft_top(0, (1 << 18), _huge_bail, i_w, 0);

    if ( (3 != u3h(gon)) || (c3__meme != u3h(u3t(gon))) ) {
      fprintf(stderr, "huge bail %" PRIc3_w ": no %%meme (%" PRIc3_w ")\r\n",
                      i_w, (c3_w)u3h(gon));
      ret_i = 0;
    }
    u3z(gon);
  }

  u3C.san_w = san_w;
  return ret_i;
}

/* _test_take_fail(): an exit home that fails in its cache takes.
**
**   the takes canonicalize under u3a_Take_home_t, which the signal's
**   reset clears: left set, the next take on an inner road asserts.
**
**   the event runs with a small pad: with u3m_soft()'s, half of a 64-bit
**   loom this size, the home road has room for all the event can make.
*/
static c3_i
_test_take_fail(void)
{
  c3_i    ret_i = 1;
  u3_noun gon   = u3m_soft_top(0, (1 << 16), _take_big, u3_nul, 0);

  if ( 0 == u3h(gon) ) {
    fprintf(stderr, "take fail: no failure in the takes\r\n");
    ret_i = 0;
  }

  u3z(gon);

  if ( u3a_Take_home_t || u3a_Take_open_t ) {
    fprintf(stderr, "take fail: the takes are marked under way after the failure\r\n");
    return 0;
  }

  //  the next event's inner roads exit as they did
  //
  gon = u3m_soft(0, _reap_top, 7);

  if ( (0 != u3h(gon)) || (7 != u3t(gon)) ) {
    u3m_p("take fail: unexpected product", gon);
    ret_i = 0;
  }

  u3z(gon);
  return ret_i;
}

/* _bare_bail(): under the trap of the u3m_soft_top() that runs it, enter
**   [dep] roads by u3m_hate() alone, put a cell on each, and bail [how]
**   on the last. [arg] is [dep how].
*/
static u3_noun
_bare_bail(u3_noun arg)
{
  c3_w dep_w = u3r_word(0, u3h(arg));
  c3_m how_m = u3t(arg);

  u3z(arg);

  while ( dep_w-- ) {
    u3m_hate(0);
    (void)u3nc(1, 2);
  }

  u3m_bail(how_m);
  return u3_none;
}

/* _test_bare_bail(): a bail on a road entered without a trap goes back
**   to the road that entered it, and bails again there, one road at a
**   time up to the trap: the trap gets the ball the bail made, and the
**   roads it unwinds give back what they held.
*/
static c3_i
_test_bare_bail(void)
{
  c3_i ret_i = 1;
  c3_w dep_w;

  for ( dep_w = 1; dep_w <= 3; dep_w++ ) {
    u3_noun gon = u3m_soft_top(0, (1 << 18), _bare_bail,
                               u3nc(dep_w, c3__exit), 0);

    if ( (2 != u3h(gon)) || (&(u3H->rod_u) != u3R) ) {
      fprintf(stderr, "bare bail: exit at %d deep\r\n", (c3_i)dep_w);
      ret_i = 0;
    }
    u3z(gon);

    gon = u3m_soft_top(0, (1 << 18), _bare_bail, u3nc(dep_w, c3__meme), 0);

    if (  (3 != u3h(gon)) || (c3__meme != u3h(u3t(gon)))
       || (&(u3H->rod_u) != u3R) )
    {
      fprintf(stderr, "bare bail: meme at %d deep\r\n", (c3_i)dep_w);
      ret_i = 0;
    }
    u3z(gon);
  }

  return ret_i;
}

/* _tight_bail(): u3m_soft_top() test fn: a bail on a road that has no
**   heap, no room left in its sand zone if it has one, and its stack
**   half a page from its hat. [arg] is the mote: %exit bails outright,
**   %meme by making a cell there is no room for.
*/
static c3_t _tight_zon_t;

static u3_noun
_tight_bail(u3_noun arg)
{
  c3_w gap_w = ((c3_w)1) << (u3a_page - 1);

  if ( u3R->hep.siz_w || u3R->cel.cel_p ) {
    return c3n;
  }

  _tight_zon_t = !!(u3R->how.fag_w & u3a_flag_sand);

  if ( _tight_zon_t ) {
    u3R->san_p = u3R->rut_p;
  }

  u3R->cap_p = ( c3y == u3a_is_north(u3R) )
             ? (u3R->hat_p + gap_w)
             : (u3R->hat_p - gap_w);

  if ( c3__exit == arg ) {
    return u3m_bail(c3__exit);
  }
  return u3nc(1, 2);
}

/* _test_tight_bail(): the ball of a bail is made where nothing else
**   can be: the road's stack is given back first, and a road with no
**   heap has room for one then. The mote is the bail's own: an %exit
**   stays an %exit.
*/
static c3_i
_test_tight_bail(void)
{
  c3_w san_w = u3C.san_w;
  c3_h wag_h = u3C.wag_h;
  c3_i ret_i = 1;
  c3_w i_w;

  u3C.wag_h &= ~(c3_h)(u3o_debug_ram | u3o_leak_crash);

  for ( i_w = 0; i_w < 2; i_w++ ) {
    c3_t    zon_t = !i_w;
    u3_noun gon;

    u3C.san_w = zon_t ? 64 : 0;

    gon = u3m_soft_top(0, (1 << 18), _tight_bail, c3__exit, 0);

    if (  (2 != u3h(gon)) || (zon_t != _tight_zon_t)
       || (&(u3H->rod_u) != u3R) )
    {
      fprintf(stderr, "tight bail: exit, zone %d\r\n", (c3_i)zon_t);
      ret_i = 0;
    }
    u3z(gon);

    gon = u3m_soft_top(0, (1 << 18), _tight_bail, c3__meme, 0);

    if (  (3 != u3h(gon)) || (c3__meme != u3h(u3t(gon)))
       || (zon_t != _tight_zon_t) || (&(u3H->rod_u) != u3R) )
    {
      fprintf(stderr, "tight bail: meme, zone %d\r\n", (c3_i)zon_t);
      ret_i = 0;
    }
    u3z(gon);
  }

  u3C.san_w = san_w;
  u3C.wag_h = wag_h;
  return ret_i;
}

/* _full_bail(): u3m_soft_top() test fn: cells until the road has no
**   room for another.
*/
static c3_t _full_zon_t;

static u3_noun
_full_bail(u3_noun arg)
{
  u3_noun lis = u3_nul;

  _full_zon_t = !!(u3R->how.fag_w & u3a_flag_sand);

  while ( 1 ) {
    lis = u3nc(arg, lis);
  }
  return lis;
}

/* _test_full_bail(): a road filled with cells bails %meme, and the bail
**   makes its ball: without a sand zone, with a small one (filled, and
**   then the counted heap past it), and with one of half the road.
*/
static c3_i
_test_full_bail(void)
{
  static const c3_w zon_w[3] = { 0, 1, 64 };
  c3_w san_w = u3C.san_w;
  c3_h wag_h = u3C.wag_h;
  c3_i ret_i = 1;
  c3_w i_w;

  u3C.wag_h &= ~(c3_h)(u3o_debug_ram | u3o_leak_crash);

  for ( i_w = 0; i_w < 3; i_w++ ) {
    u3_noun gon;

    u3C.san_w = zon_w[i_w];

    gon = u3m_soft_top(0, (1 << 18), _full_bail, 0, 0);

    if (  (3 != u3h(gon)) || (c3__meme != u3h(u3t(gon)))
       || (!!zon_w[i_w] != _full_zon_t) || (&(u3H->rod_u) != u3R) )
    {
      fprintf(stderr, "full bail: zone of %d MB\r\n", (c3_i)zon_w[i_w]);
      ret_i = 0;
    }
    u3z(gon);
  }

  u3C.san_w = san_w;
  u3C.wag_h = wag_h;
  return ret_i;
}

/* _unwind_deep(): u3m_soft_run() test fn, two roads below the event's:
**   saves in the persistent memo cache what its parent has no room to
**   take, then is interrupted. [aga] is c3y for a list, whose take
**   faults on the guard page, c3n for one atom, whose take fails the
**   heap's check and bails.
*/
static u3_noun
_unwind_deep(u3_noun aga, u3_noun agb)
{
  u3t_mean(u3i_string("deep"));

  if ( c3y == aga ) {
    u3z(_take_big(u3_nul));
  }
  else {
    //  one atom of 3/4 of this road's room, in words: its parent
    //  can't hold it
    //
    u3i_slab sab_u;
    c3_w     len_w = (u3a_open(u3R) / 4) * 3;
    u3_noun  big;

    u3i_slab_init(&sab_u, u3a_word_bits_log, len_w);
    sab_u.buf_w[len_w - 1] = 1;
    big = u3i_slab_mint(&sab_u);
    u3z_save(u3z_memo_keep, u3nc(c3__test, 0), big);
    u3z(big);
  }

  u3m_signal(c3__intr);
  return u3_nul;
}

/* _unwind_mid(): u3m_soft_run() test fn: _unwind_deep(), a road down.
*/
static u3_noun
_unwind_mid(u3_noun aga, u3_noun agb)
{
  u3t_mean(u3i_string("mid"));
  return u3m_soft_run(u3_nul, _unwind_deep, aga, u3_nul);
}

/* _unwind_top(): u3m_soft_top() test fn: _unwind_mid(), a road down.
*/
static u3_noun
_unwind_top(u3_noun arg)
{
  u3t_mean(u3i_string("top"));
  return u3m_soft_run(u3_nul, _unwind_mid, arg, u3_nul);
}

/* _unwind_has(): whether trace [tax] has [%mean roc], for cord [roc_c].
*/
static c3_t
_unwind_has(u3_noun tax, const c3_c* roc_c)
{
  u3_noun mon = u3nc(c3__mean, u3i_string(roc_c));
  c3_t    has_t = 0;

  while ( !has_t && (u3_nul != tax) ) {
    has_t = _(u3r_sing(mon, u3h(tax)));
    tax   = u3t(tax);
  }

  u3z(mon);
  return has_t;
}

/* _test_unwind_bail_one(): a signal two roads below the event's, whose
**   unwind runs out of room taking the innermost road's memo cache into
**   its parent, by a bail ([lis] c3n) or on the guard page (c3y).
**
**   the bail used to escape to the parent's trap, set by a u3m_soft_run()
**   frame that the signal's jump had discarded. now both come back to the
**   recovery, which goes on from the road that ran out: the event fails
**   with %meme, and the innermost road's trace, which that exit had
**   taken and not yet handed on, is lost with it.
*/
static c3_i
_test_unwind_bail_one(u3_noun lis)
{
  const c3_c* cas_c = ( c3y == lis ) ? "guard" : "bail";
  c3_i        ret_i = 1;
  c3_d        ver_d = *((c3_d*)u3_Loom);
  c3_d        pam_d = *((c3_d*)u3_Loom + 1);
  u3_noun     gon   = u3m_soft_top(0, (1 << 18), _unwind_top, lis, 0);

  if (  (3 != u3h(gon))
     || (c3__meme != u3h(u3t(gon))) )
  {
    u3m_p("unwind bail: unexpected result", u3h(gon));
    fprintf(stderr, "unwind bail (%s): not a %%meme\r\n", cas_c);
    ret_i = 0;
  }
  else {
    u3_noun tax = u3t(u3t(gon));

    if (  !_unwind_has(tax, "top")
       || !_unwind_has(tax, "mid")
       ||  _unwind_has(tax, "deep") )
    {
      fprintf(stderr, "unwind bail (%s): trace top %d mid %d deep %d\r\n",
                      cas_c,
                      _unwind_has(tax, "top"),
                      _unwind_has(tax, "mid"),
                      _unwind_has(tax, "deep"));
      ret_i = 0;
    }
  }
  u3z(gon);

  if ( u3m_Hold_w || u3m_Held_m ) {
    fprintf(stderr, "unwind bail (%s): signals held after\r\n", cas_c);
    ret_i = 0;
  }
  if ( u3a_Take_home_t || u3a_Take_open_t ) {
    fprintf(stderr, "unwind bail (%s): takes marked under way after\r\n", cas_c);
    ret_i = 0;
  }
  if (  (ver_d != *((c3_d*)u3_Loom))
     || (pam_d != *((c3_d*)u3_Loom + 1)) )
  {
    fprintf(stderr, "unwind bail (%s): loom header changed\r\n", cas_c);
    ret_i = 0;
  }

  //  the next event's inner roads exit as they did
  //
  gon = u3m_soft(0, _reap_top, 7);

  if ( (0 != u3h(gon)) || (7 != u3t(gon)) ) {
    u3m_p("unwind bail: next event", gon);
    ret_i = 0;
  }

  u3z(gon);
  return ret_i;
}

/* _test_unwind_bail(): both ways of running out in a signal's unwind.
*/
static c3_i
_test_unwind_bail(void)
{
  return _test_unwind_bail_one(c3n)
       & _test_unwind_bail_one(c3y);
}

int
main(int argc, char* argv[])
{
  _setup();

  if ( !_test_meme() ) {
    fprintf(stderr, "test meme: failed\r\n");
    exit(1);
  }

  if ( !_test_home_trap() ) {
    fprintf(stderr, "test home trap: failed\r\n");
    exit(1);
  }
  fprintf(stderr, "test home trap: ok\r\n");

  if ( !_test_road_lazy() ) {
    fprintf(stderr, "test road lazy: failed\r\n");
    exit(1);
  }

  if ( !_test_soft_cax() ) {
    fprintf(stderr, "test soft_cax: failed\r\n");
    exit(1);
  }
  fprintf(stderr, "test soft_cax: ok\r\n");

  if ( !_test_defer() ) {
    fprintf(stderr, "test defer: failed\r\n");
    exit(1);
  }
  fprintf(stderr, "test defer: ok\r\n");

  //  a failure at the top level asks for a grab (u3o_check_corrupt),
  //  and until it runs a leak is expected, and not a crash: run it
  //  here, so that the check at the end holds for the tests after
  //
  u3m_vgrab_check(0, 0);

  if ( !_test_reap() ) {
    fprintf(stderr, "test reap: failed\r\n");
    exit(1);
  }
  fprintf(stderr, "test reap: ok\r\n");

  if ( !_test_reap_part() ) {
    fprintf(stderr, "test reap part: failed\r\n");
    exit(1);
  }
  fprintf(stderr, "test reap part: ok\r\n");

  if ( !_test_take_fail() ) {
    fprintf(stderr, "test take fail: failed\r\n");
    exit(1);
  }

  //  the failed exit left part of what it took on the home road, and
  //  asked for the grab that frees it
  //
  if ( !(u3C.wag_h & u3o_check_corrupt) ) {
    fprintf(stderr, "test take fail: no grab asked for\r\n");
    exit(1);
  }
  u3m_vgrab_check(0, 0);

  if ( !u3a_sweep_leaked() ) {
    fprintf(stderr, "test take fail: nothing left by the failed takes\r\n");
    exit(1);
  }
  fprintf(stderr, "test take fail: ok\r\n");

  if ( !_test_edit_road() ) {
    fprintf(stderr, "test edit road: failed\r\n");
    exit(1);
  }
  fprintf(stderr, "test edit road: ok\r\n");

  if ( !_test_bare_bail() ) {
    fprintf(stderr, "test bare bail: failed\r\n");
    exit(1);
  }
  fprintf(stderr, "test bare bail: ok\r\n");

  if ( !_test_tight_bail() ) {
    fprintf(stderr, "test tight bail: failed\r\n");
    exit(1);
  }
  fprintf(stderr, "test tight bail: ok\r\n");

  if ( !_test_full_bail() ) {
    fprintf(stderr, "test full bail: failed\r\n");
    exit(1);
  }
  fprintf(stderr, "test full bail: ok\r\n");

  if ( !_test_sand() ) {
    fprintf(stderr, "test sand: failed\r\n");
    exit(1);
  }
  fprintf(stderr, "test sand: ok\r\n");

  if ( !_test_wide_bail() ) {
    fprintf(stderr, "test wide bail: failed\r\n");
    exit(1);
  }
  fprintf(stderr, "test wide bail: ok\r\n");

  if ( !_test_unwind_bail() ) {
    fprintf(stderr, "test unwind bail: failed\r\n");
    exit(1);
  }
  fprintf(stderr, "test unwind bail: ok\r\n");

  if ( !_test_dir_bail() ) {
    fprintf(stderr, "test dir bail: failed\r\n");
    exit(1);
  }
  fprintf(stderr, "test dir bail: ok\r\n");

  if ( !_test_huge_bail() ) {
    fprintf(stderr, "test huge bail: failed\r\n");
    exit(1);
  }
  fprintf(stderr, "test huge bail: ok\r\n");

  //  GC, failing on a leak
  //
  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();

  fprintf(stderr, "test meme: ok\r\n");
  return 0;
}
