/// @file

#include "manage.h"
#include "crib.h"

#include <ctype.h>
#ifndef U3_OS_windows
#include <dlfcn.h>
#endif
#include <errno.h>
#include <signal.h>
#if defined(U3_OS_osx)
#include <execinfo.h>
#endif
#include <fcntl.h>
#include <sys/stat.h>
#if defined(U3_OS_linux)
#define UNW_LOCAL_ONLY
#include <libunwind.h>
#endif

#include "allocate.h"
#include "backtrace.h"
#include "events.h"
#include "hashtable.h"
#include "imprison.h"
#include "jets.h"
#include "jets/k.h"
#include "jets/q.h"
#include "log.h"
#include "nock.h"
#include "options.h"
#include "retrieve.h"
#include "serial.h"
#include "trace.h"
#include "urcrypt.h"
#include "vortex.h"
#include "whereami.h"
#include "xtract.h"

//  XX stack-overflow recovery should be gated by -a
//
#undef NO_OVERFLOW

    /* u3m_trap(): trap nock exceptions within the road; produces yes on
    ** entry, no on escape, setting (why) to the bail ball.
    **
    **   MUST be used as the entire controlling expression of an `if`, and
    **   (why) must be an automatic of the enclosing frame. setjmp cannot
    **   be wrapped in a function: the jmp_buf dies with the frame that
    **   filled it.
    **
    **   Under VERE64 a 64-bit ball does not fit in longjmp's int return,
    **   so u3m_escape() stashes it in u3R->esc.why_w and longjmps with a
    **   literal 1. The ball is latched here, in the controlling expression,
    **   since esc.why_w lives on the road and is clobbered by the next bail.
    **
    **   The road has a trap from here on, so it's no longer marked as
    **   entered without one (u3a_flag_bare, see u3m_bail()).
    */
#ifndef VERE64
#     define u3m_trap(why)                                    \
        ( u3R->how.fag_w &= ~u3a_flag_bare,                   \
          0 == ((why) = (u3_noun)_setjmp(u3R->esc.buf)) )
#else
#     define u3m_trap(why)                                    \
        ( u3R->how.fag_w &= ~u3a_flag_bare,                   \
          _setjmp(u3R->esc.buf) ? ((why) = u3R->esc.why_w, 0) : 1 )
#endif

    /* u3m_escape(): raise (how) to the enclosing u3m_trap().  Does not
    ** return.
    **
    **   A statement, not an expression: on windows _longjmp expands to a
    **   brace-enclosed block, so it cannot be an operand of a comma.
    */
#ifndef VERE64
#     define u3m_escape(how) \
        do { _longjmp(u3R->esc.buf, (how)); } while ( 0 )
#else
#     define u3m_escape(how) \
        do { u3R->esc.why_w = (how); _longjmp(u3R->esc.buf, 1); } while ( 0 )
#endif

      /* u3m_signal(): treat a nock-level exception as a signal interrupt.
      */
        void
        u3m_signal(c3_m sig_m);

      /* u3m_dump(): dump the current road to stderr.
      */
        void
        u3m_dump(void);

      /* u3m_fall(): return to parent road.
      */
        void
        u3m_fall(void);

      /* u3m_leap(): in u3R, create a new road within the existing one.
      */
        void
        u3m_leap(c3_w pad_w);

      /* u3m_golf(): record cap length for u3m_flog().
      */
        c3_w
        u3m_golf(void);

      /* u3m_flog(): pop the cap.
      **
      **    A common sequence for inner allocation is:
      **
      **    c3_w gof_w = u3m_golf();
      **    u3m_leap();
      **    //  allocate some inner stuff...
      **    u3m_fall();
      **    //  inner stuff is still valid, but on cap
      **    u3m_flog(gof_w);
      **
      ** u3m_flog(0) simply clears the cap.
      */
        void
        u3m_flog(c3_w gof_w);

      /* u3m_soft_top(): top-level safety wrapper; on success, [hom_f]
      **                 (if any) runs on return to the home road, before
      **                 the product is taken (see u3m_soft_with()).
      */
        u3_noun
        u3m_soft_top(c3_w    mil_w,                     //  timer ms
                     c3_w    pad_w,                     //  base memory pad
                     u3_funk fun_f,
                     u3_noun   arg,
                     void    (*hom_f)(void));


//  u3m_signal uses restricted functionality signals for compatibility reasons:
//  some platforms may not provide true POSIX asynchronous signals and their
//  compat layer will then implement this restricted functionality subset.
//  u3m_signal never needs to interrupt I/O operations, its signal handlers
//  do not manipulate signals, do not modify shared state, and always either
//  return or longjmp.
//
static rsignal_jmpbuf u3_Signal;

/* who set u3_Signal, and whether it may be jumped to: only while the
** frame that set it is live. outside them nothing has set it, or the
** frame that did is gone, and a jump to it restores whatever it holds.
**
**   the process-wide counterpart of u3a_flag_bare: that flag says
**   whether a road's bails have somewhere to go (its esc.buf, see
**   u3m_bail()), this whether signals do. it is not kept on the road:
**   a signal's trap is one for every road, and its state is read by
**   the fault handler when the loom may be half-written.
*/
void u3m_stacktrace(void);

typedef enum {
  _cm_trap_none = 0,  //  not set
  _cm_trap_top  = 1,  //  u3m_soft_top(): an event, or the like
  _cm_trap_home = 2   //  u3m_home_trap(): home-road work outside an event
} _cm_trap_kind;

static _cm_trap_kind _cm_trap_e;

#ifdef VERE64
#include <stdatomic.h>
static _Atomic c3_w u3_Sighow;
#endif

#ifndef U3_OS_windows
#include "sigsegv.h"

#ifndef SIGSTKSZ
# define SIGSTKSZ 16384
#endif
#ifndef NO_OVERFLOW
static uint8_t Sigstk[SIGSTKSZ];
#endif
#endif

#ifdef U3_OS_windows
#include "veh_handler.h"
#include "wloom.h"
#endif

static c3_h u3m_Ford_fresh_road_depth_h = 0;

static void _cm_vis_leap(void);
static void _cm_sole_reset(void);

#if 0
/* _cm_punt(): crudely print trace.
*/
static void
_cm_punt(u3_noun tax)
{
  u3_noun xat;

  for ( xat = tax; xat; xat = u3t(xat) ) {
    u3m_p("&", u3h(xat));
  }
}
#endif

/* _cm_emergency(): write emergency text to stderr, never failing.
*/
static void
_cm_emergency(c3_c* cap_c, c3_m sig_m)
{
  write(2, "\r\n", 2);
  write(2, cap_c, strlen(cap_c));

  if ( sig_m ) {
    write(2, ": ", 2);
    write(2, &sig_m, 4);
  }

  write(2, "\r\n", 2);
}

static void _cm_overflow(void *arg1, void *arg2, void *arg3)
{
  (void)(arg1);
  (void)(arg2);
  (void)(arg3);
  u3m_signal(c3__over);
}

/* async signals held (see u3m_hold()).
*/
volatile c3_w u3m_Hold_w;
volatile c3_m u3m_Held_m;

/* u3m_hold_raise(): raise the signal held while signals were held.
*/
void
u3m_hold_raise(void)
{
  c3_m sig_m = u3m_Held_m;

  u3m_Held_m = 0;
  u3m_signal(sig_m);
}

/* _cm_signal_handle(): handle a signal in general.
*/
static void
_cm_signal_handle(c3_m sig_m)
{
  //  held: raised by u3m_hold_done(). a term replaces anything else held
  //
  if ( u3m_Hold_w && (c3__over != sig_m) ) {
    if ( !u3m_Held_m || (c3__term == sig_m) ) {
      u3m_Held_m = sig_m;
    }
    return;
  }

  //  an overflow can't be held, and code that holds signals mustn't
  //  overflow. if one does anyway, the work it cut short stays half
  //  done: a road without its tables, a call site with a new program
  //  and an old battery, the home-road set mid-insert. no grab repairs
  //  those, and unwinding would carry them on, perhaps into a snapshot.
  //  so the process ends here, to restart from the last one
  //
  if ( u3m_Hold_w ) {
    _cm_emergency("fatal: stack overflow with signals held", 0);
    abort();
  }

#ifndef U3_OS_windows
  if ( c3__over == sig_m ) {
#ifndef NO_OVERFLOW
    sigsegv_leave_handler(_cm_overflow, NULL, NULL, NULL);
#endif
  } else
#endif
  {
    u3m_signal(sig_m);
  }
}

#ifndef NO_OVERFLOW
static void
#ifndef U3_OS_windows
_cm_signal_handle_over(int emergency, stackoverflow_context_t scp)
#else 
_cm_signal_handle_over(int x)
#endif
{
  _cm_signal_handle(c3__over);
}
#endif

static void
_cm_signal_handle_term(int x)
{
  //  Ignore if we are using base memory from work memory, very rare.
  //
  if ( (0 != u3H->rod_u.kid_p) && (&(u3H->rod_u) == u3R) ) {
    _cm_emergency("ignored", c3__term);
  }
  else {
    _cm_signal_handle(c3__term);
  }
}

static void
_cm_signal_handle_intr(int x)
{
  //  Interrupt: stop work.  Ignore if not working, or (rarely) using base.
  //
  if ( &(u3H->rod_u) == u3R ) {
    _cm_emergency("ignored", c3__intr);
  }
  else {
    _cm_signal_handle(c3__intr);
  }
}

static void
_cm_signal_handle_alrm(int x)
{
  _cm_signal_handle(c3__alrm);
}

/* _cm_yards: both yards' ends (see crib.h), as recorded wherever a
**   longjmp is caught: what was taken past them belonged to what the
**   jump unwound.
*/
typedef struct {
  size_t wok_i;
  size_t res_i;
} _cm_yards;

static inline _cm_yards
_cm_yards_here(void)
{
  return (_cm_yards){ u3a_yard_here(&u3a_Yard_wok),
                      u3a_yard_here(&u3a_Yard_res) };
}

static inline void
_cm_yards_back(_cm_yards end_u)
{
  u3a_yard_back(&u3a_Yard_wok, end_u.wok_i);
  u3a_yard_back(&u3a_Yard_res, end_u.res_i);
}

//  the ends at u3m_soft_top(), for a signal's recovery
//
static _cm_yards _cm_yards_top;

//  a bail is making its ball (see u3m_bail() and _cm_signal_recover())
//
static c3_t _cm_bail_bal_t;

/* _cm_signal_reset(): reset top road after signal longjmp.
*/
static void
_cm_signal_reset(void)
{
  u3R = &u3H->rod_u;
  u3R->cap_p = u3R->mat_p;
  u3R->ear_p = 0;
  u3R->kid_p = 0;
  u3m_Hold_w = 0;
  u3m_Held_m = 0;

  //  a failure in the takes of an exit home leaves them marked as under
  //  way
  //
  u3a_Take_home_t = 0;
  u3a_Take_open_t = 0;

  //  the yards' ends go back where u3m_soft_top() found them (see
  //  crib.h)
  //
  _cm_yards_back(_cm_yards_top);

  //  likewise a walk of the home road's hashcons set
  //
  _cm_sole_reset();

  //  a failure in the takes of an exit home (%meme, with no room for the
  //  product) comes after the exit's hook opened the window of deferred
  //  gains: the gains still pending are written, as they would have been
  //  without it. taken nouns can hold them, some already in the parent's
  //  programs (see u3n_reap())
  //
  u3a_defer_close();

  //  the values unification unpointed from home slots, if a signal cut
  //  the exit short: its product is dropped, and junior memory with it
  //
  u3a_lose_leap();

  //  a signal can interrupt u3m_love() before it drops a junior heap,
  //  leaving it poisoned for the next road: unpoison all free memory
  //  (ASan only)
  //
  u3a_drop_heap(u3R->mat_p, u3R->hat_p);
}

#if 0
/* _cm_stack_recover(): recover stack trace, with lacunae.
*/
static u3_noun
_cm_stack_recover(u3a_road* rod_u)
{
  c3_w len_w;

  len_w = 0;
  {
    u3_noun tax = rod_u->bug.tax;

    while ( tax ) {
      len_w++;
      tax = u3t(tax);
    }

    if ( len_w < 4096 ) {
      return u3a_take(rod_u->bug.tax);
    }
    else {
      u3_noun beg, fin;
      c3_w i_w;

      tax = rod_u->bug.tax;
      beg = u3_nul;
      for ( i_w = 0; i_w < 2048; i_w++ ) {
        beg = u3nc(u3a_take(u3h(tax)), beg);
        tax = u3t(tax);
      }
      beg = u3kb_flop(beg);

      for ( i_w = 0; i_w < (len_w - 4096); i_w++ ) {
        tax = u3t(tax);
      }
      fin = u3nc(u3nc(c3__lose, c3__over), u3a_take(tax));

      return u3kb_weld(beg, fin);
    }
  }
}
#endif

/* _cm_stack_unwind(): unwind to the top level, preserving all frames.
*/
static u3_noun
_cm_stack_unwind(void)
{
  u3_noun tax;

  while ( u3R != &(u3H->rod_u) ) {
    u3_noun yat = u3m_love(u3R->bug.tax);

    u3R->bug.tax = u3kb_weld(yat, u3R->bug.tax);
  }
  tax = u3R->bug.tax;

  u3R->bug.tax = 0;
  return tax;
}

/* _cm_signal_recover(): recover from a deep signal, after longjmp.  Free arg.
*/
static u3_noun
_cm_signal_recover(c3_m sig_m, u3_noun arg)
{
  u3_noun tax;

  //  Unlikely to be set, but it can be made to happen.
  //
  tax = u3H->rod_u.bug.tax;
  u3H->rod_u.bug.tax = 0;

  if ( NULL != u3t_Spin ) {
    u3t_Spin->off_h = u3H->rod_u.off_h;
    u3t_Spin->fow_h = u3H->rod_u.fow_h;
  }

  if ( &(u3H->rod_u) == u3R ) {
    //  A top-level crash - rather odd.  We should GC.
    //
    _cm_emergency("recover: top", sig_m);
    u3C.wag_h |= u3o_check_corrupt;
    u3e_Meter.ccs_d[0]++;

    //  Reset the top road - the problem could be a fat cap.
    //
    _cm_signal_reset();

    if ( (c3__meme == sig_m) && (u3a_open(u3R) <= 256) ) {
      // Out of memory at the top level.  Error becomes c3__full,
      // and we release the emergency buffer.  To continue work,
      // we need to readjust the image, eg, migrate to 64 bit.
      //
      u3z(u3R->bug.mer);
      u3R->bug.mer = 0;
      sig_m = c3__full;
    }
    return u3nt(3, sig_m, tax);
  }
  else {
    u3_noun pro;

    //  A signal was generated while we were within Nock.
    //
    _cm_emergency("recover: dig", sig_m);

#if 0
    //  Descend to the innermost trace, collecting stack.
    //
    {
      u3a_road* rod_u;

      u3R = &(u3H->rod_u);
      rod_u = u3R;

      while ( rod_u->kid_p ) {
#if 0
        u3l_log("collecting %"PRIc3_w" frames",
              u3kb_lent((u3to(u3_road, rod_u->kid_p)->bug.tax));
#endif
        tax = u3kb_weld(_cm_stack_recover(u3to(u3_road, rod_u->kid_p)), tax);
        rod_u = u3to(u3_road, rod_u->kid_p);
      }
    }
#else
    //  the signal may have cut a bail short while it made its ball
    //  (see u3m_bail()). that bail is over: one from the exits below,
    //  whose takes can run out of room, is not a bail from within it
    //
    _cm_bail_bal_t = 0;

    tax = _cm_stack_unwind();
#endif
    pro = u3nt(3, sig_m, tax);
    _cm_signal_reset();

    u3z(arg);
    return pro;
  }
}

/* _cm_signal_deep(): start deep processing; set timer for [mil_w] or 0.
*/
static void
_cm_signal_deep(void)
{
  //  disable outer system signal handling
  //
  if ( 0 != u3C.sign_hold_f ) {
    u3C.sign_hold_f();
  }

#ifndef NO_OVERFLOW
#ifndef U3_OS_windows
  if ( 0 != stackoverflow_install_handler(_cm_signal_handle_over, Sigstk, SIGSTKSZ)) {
    u3l_log("unable to install stack overflow handler");
    abort();
  }
#else
  //  windows has no alternate signal stack, so the handler needs room
  //  reserved on the stack it will be called on. see veh_handler.c.
  //
  u3_windows_stack_guard();
  rsignal_install_handler(SIGSTK, _cm_signal_handle_over);
#endif
#endif
  rsignal_install_handler(SIGINT, _cm_signal_handle_intr);
  rsignal_install_handler(SIGTERM, _cm_signal_handle_term);
  rsignal_install_handler(SIGVTALRM, _cm_signal_handle_alrm);

  // Provide a little emergency memory, for use in case things
  // go utterly haywire.
  //
  if ( 0 == u3H->rod_u.bug.mer ) {
    u3H->rod_u.bug.mer = u3i_tape("emergency buffer");
  }

  u3t_boot();
}

/* _cm_signal_done():
*/
static void
_cm_signal_done(void)
{
  //  no signal raised from another thread unwinds this one from here
  //  (windows: a timer callback already running would, after the
  //  handlers below are gone)
  //
  rsignal_disarm();

  rsignal_deinstall_handler(SIGINT);
  rsignal_deinstall_handler(SIGTERM);
  rsignal_deinstall_handler(SIGVTALRM);

#ifndef NO_OVERFLOW
#ifndef U3_OS_windows
  stackoverflow_deinstall_handler();
#else
  rsignal_deinstall_handler(SIGSTK);
#endif
#endif
  {
    struct itimerval itm_u;

    timerclear(&itm_u.it_interval);
    timerclear(&itm_u.it_value);

    if ( rsignal_setitimer(ITIMER_VIRTUAL, &itm_u, 0) ) {
      u3l_log("loom: clear timer failed %s", strerror(errno));
    }
  }

  //  restore outer system signal handling
  //
  if ( 0 != u3C.sign_move_f ) {
    u3C.sign_move_f();
  }

  u3t_boff();
}

/* u3m_signal(): treat a nock-level exception as a signal interrupt.
*/
void
u3m_signal(c3_m sig_m)
{
  //  with no trap set there is nowhere to go: a fault on the guard page
  //  (the home road out of memory outside an event) comes here
  //
  if ( _cm_trap_none == _cm_trap_e ) {
    c3_c str_c[5];

    str_c[0] = ((sig_m >>  0) & 0xff);
    str_c[1] = ((sig_m >>  8) & 0xff);
    str_c[2] = ((sig_m >> 16) & 0xff);
    str_c[3] = ((sig_m >> 24) & 0xff);
    str_c[4] = 0;

    fprintf(stderr, "\r\nloom: %s outside an event, with no trap set\r\n",
                    str_c);
    u3m_stacktrace();
    abort();
  }

  rsignal_longjmp(u3_Signal, sig_m);
}

/* u3m_file(): load file, as atom, or bail.
*/
u3_noun
u3m_file(c3_c* pas_c)
{
  struct stat buf_b;
  c3_i        fid_i = c3_open(pas_c, O_RDONLY, 0644);
  c3_w        fln_w, red_w;
  c3_y*       pad_y;

  if ( (fid_i < 0) || (fstat(fid_i, &buf_b) < 0) ) {
    u3l_log("%s: %s", pas_c, strerror(errno));
    return u3m_bail(c3__fail);
  }
  fln_w = buf_b.st_size;
  pad_y = c3_malloc(buf_b.st_size);

  red_w = read(fid_i, pad_y, fln_w);
  close(fid_i);

  if ( fln_w != red_w ) {
    c3_free(pad_y);
    return u3m_bail(c3__fail);
  }
  else {
    u3_noun pad = u3i_bytes(fln_w, (c3_y *)pad_y);
    c3_free(pad_y);

    return pad;
  }
}

/* u3m_mark(): mark all nouns in the road.
*/
u3m_quac**
u3m_mark(void)
{
  u3m_quac** qua_u = c3_malloc(sizeof(*qua_u) * 5);
  qua_u[0] = u3v_mark();
  qua_u[1] = u3j_mark();
  qua_u[2] = u3n_mark();
  qua_u[3] = u3a_mark_road();  // NB: must be the last thing marked
  qua_u[4] = NULL;

  return qua_u;
}

/* u3m_Pave_f: called as a new road is set up: on home, partway
**             through building its tables (tests).
*/
void (*u3m_Pave_f)(void);

/* u3m_Love_f: called as an exit to home starts its takes (tests).
*/
void (*u3m_Love_f)(void);

/* _pave_parts(): build the home road's heap and tables. an inner
**   road's parts are made when they're first used: its heap and cell
**   cache (with the cells a bail needs, see u3a_cell_spare()) by its
**   first allocation outside its sand zone, each table by its first
**   put. until then a root is 0, which reads as an empty table
**   (u3h_need()). the zone, if the road has one, is already open
**   (u3a_sand_open()), and its flags are kept.
*/
static void
_pave_parts(void)
{
  if ( &(u3H->rod_u) != u3R ) {
    if ( c3_unlikely(0 != u3m_Pave_f) ) u3m_Pave_f();
    u3R->tim       = u3_nul;
    u3R->how.fag_w &= u3a_flag_zone;
    return;
  }

  u3a_init_heap();

  u3R->cax.har_p = u3h_new_cache(u3C.hap_w);  //  transient
  u3R->cax.per_p = u3h_new_cache(u3C.per_w);  //  persistent
  u3R->cax.for_p = u3h_new_cache(u3C.per_w);  //  ford
  u3R->jed.war_p = u3h_new();
  u3R->jed.cod_p = u3h_new();
  u3R->jed.han_p = u3h_new();
  u3R->jed.bas_p = u3h_new();
  if ( c3_unlikely(0 != u3m_Pave_f) ) u3m_Pave_f();
  u3R->byc.har_p = u3h_new();
  u3R->lop_p     = u3h_new();
  u3R->tim       = u3_nul;
  u3R->dup_p     = u3h_new();
  u3R->how.fag_w &= u3a_flag_zone;
}

static c3_d
_pave_params(void)
{
  //  pam_d bits:
  //  { word-size[1], virtual-bits[2], page-size[3], bytecode[5], ... }
  //
  //    word-size: 0==32, 1==64
  //    page-size: relative binary-log in bytes
  //
  //
  return 0
         ^ ((8 == sizeof(c3_w)) ? 1 : 0)
         ^ (u3a_vits << 1)
         ^ ((u3a_page + 2 - 12) << 3)
         ^ (U3N_VERLAT << 6);
}

static void _cm_sole_clear(void);

/* _pave_home(): initialize pristine home road.
*/
static void
_pave_home(void)
{
  u3_post top_p = u3C.wor_i - u3a_walign;
  u3_post bot_p = ((c3_w)1) << u3a_page;

  //  the home-road set's members go with the old road (cram paves a
  //  new one in a running process, then allocates on it)
  //
  _cm_sole_clear();

  u3H = u3to(u3v_home, 0);
  memset(u3H, 0, (c3_z)bot_p * sizeof(c3_w));
  u3H->ver_d = U3V_VERLAT;
  u3H->pam_d = _pave_params();

  u3R = &u3H->rod_u;

  u3R->rut_p = u3R->hat_p = bot_p;
  u3R->mat_p = u3R->cap_p = top_p;

  _pave_parts();
}

STATIC_ASSERT( (c3_wiseof(u3v_home) <= (((c3_w)1) << u3a_page)),
               "home road size" );
STATIC_ASSERT( ((c3_wiseof(u3v_home) * sizeof(c3_w)) == sizeof(u3v_home)),
               "home road alignment" );

STATIC_ASSERT( U3N_VERLAT < (1U << 5), "5-bit bytecode version" );

//  a sand zone takes at most half of a new road, and what is left must
//  hold the heap and cell cache with a page of cells (see u3m_bail())
//
STATIC_ASSERT( ((u3m_road_min / 2) > u3a_heap_init_no),
               "a road's room for its first heap" );

/* _find_home(): in restored image, point to home road.
*/
static void
_find_home(void)
{
  c3_d ver_d = *((c3_d*)u3_Loom);

  if ( ver_d != U3V_VERLAT ) {
    fprintf(stderr, "loom: checkpoint version mismatch: "
                    "have %" PRIu64 ", need %" PRIu64 "\r\n",
                    ver_d, U3V_VERLAT);
    abort();
  }

  c3_d pam_d = *((c3_d*)u3_Loom + 1);

  c3_d wit_d = (sizeof(c3_w) == 8) ? 1 : 0;
  if ( (pam_d & 1) != wit_d ) {
    fprintf(stderr, "word-size mismatch: %s snapshot in %s binary\r\n",
                    (pam_d & 1) ? "64-bit" : "32-bit",
                    wit_d       ? "64-bit" : "32-bit");
    abort();
  }
  if ( ((pam_d >> 1) & 3) != u3a_vits ) {
    fprintf(stderr, "virtual-bits mismatch: %" PRIc3_w " in snapshot; %u in binary\r\n",
                    (c3_w)((pam_d >> 1) & 3), u3a_vits);
    abort();
  }
  if ( (12 + ((pam_d >> 3) & 7)) != (u3a_page + 2) ) {
    fprintf(stderr, "page-size mismatch: %" PRIc3_w " in snapshot; %" PRIc3_w " in binary\r\n",
                    ((c3_w)1) << (12 + ((pam_d >> 3) & 7)), (c3_w)u3a_page + 2);
    abort();
  }

  //  NB: the home road is always north
  //
  {
    u3_post top_p = u3C.wor_i - u3a_walign;

    u3H = u3to(u3v_home, 0);
    u3R = &u3H->rod_u;

    //  this looks risky, but there are no legitimate scenarios
    //  where it's wrong
    //
    u3R->mat_p = u3R->cap_p = top_p;
  }

  for (c3_w i_w = 0; i_w < c3_array_len(u3R->fut_w); i_w++) {
    u3_assert(!u3R->fut_w[i_w] && "loom: downgrade detected");
  }

  {
    //  Check if we downgraded to a version before e.g. cax.for_p was added:
    //  bytes between the end of the u3v_home struct and the bottom of the heap
    //  should normally be set to 0.
    c3_y* byt_y = (c3_y*)u3_Loom;
    c3_w off_w = offsetof(u3v_home, rod_u.cax.end_y);
    c3_w byte_bot_w = (((c3_w)1) << u3a_page) * sizeof(c3_w);
    c3_t acc_y = 0;
    for (c3_w i_w = off_w; i_w < byte_bot_w; i_w++) {
      acc_y |= byt_y[i_w];
    }
    u3_assert(!acc_y && "loom: downgrade detected");
  }

  //  check for obvious corruption
  //
  {
    c3_w    nor_w;
    u3_post low_p, hig_p;
    u3m_water(&low_p, &hig_p);

    nor_w = (low_p + ((1 << u3a_page) - 1)) >> u3a_page;

    if ( nor_w > u3P.img_u.pgs_w ) {
      fprintf(stderr, "loom: corrupt size (%"PRIc3_w", %"PRIc3_w")\r\n",
                      nor_w, u3P.img_u.pgs_w);
      u3_assert(!"loom: corrupt size");
    }

    //  the north segment is in-order on disk; it being oversized
    //  doesn't necessarily indicate corruption.
    //
    if ( nor_w < u3P.img_u.pgs_w ) {
      fprintf(stderr, "loom: strange size north (%"PRIc3_w", %"PRIc3_w")\r\n",
                      nor_w, u3P.img_u.pgs_w);
    }

    //  XX move me
    //
    u3a_ream();
  }

  /* As a further guard against any sneaky loom corruption */
  u3a_loom_sane();

  _rod_vaal(u3R);

  if ( ((pam_d >> 6) & 31) != U3N_VERLAT ) {
    fprintf(stderr, "loom: discarding stale bytecode programs\r\n");
    u3j_ream();
    u3n_ream();
    u3n_reclaim();
    u3j_reclaim();
    u3H->pam_d = _pave_params();
  }

  //  properly initialize things from zero-initialize future proof buffer
  //
  //  cax.for_p is an odd-one-out here: it was not carved out from the future-
  //  proof buffer but instead it was added as a last element of the `cax` sub-
  //  struct of the road struct. Since
  //    1) the loom is zero-initialized,
  //    2) the road is the final member of the u3v_home struct,
  //    3) `cax` is the last element of the road struct,
  //    4) `for_p` is the last element of `cax`,
  //    5) and adding `for_p` did not change the alignment of either the road
  //       struct or the `cax` struct,
  //  the layout and the position of the road struct did not change, and a
  //  simple null check was sufficient for the migration.
  //  
  //  The reasoning above is sound as long as we assume no downgrades, which
  //  would not be detected by any methods present at the moment of cax.for_p
  //  addition.
  //
  if ( !u3R->lop_p )     u3R->lop_p = u3h_new();
  if ( !u3R->cax.for_p ) u3R->cax.for_p = u3h_new_cache(u3C.per_w);
  if ( !u3R->dup_p )     u3R->dup_p = u3h_new();
}

/* u3m_pave(): instantiate or activate image.
*/
void
u3m_pave(c3_o nuu_o)
{
  if ( c3y == nuu_o ) {
    _pave_home();
  }
  else {
    _find_home();
  }
}

#if 0
/* u3m_clear(): clear all allocated data in road.
*/
void
u3m_clear(void)
{
  u3h_free(u3R->cax.har_p);
  u3j_free();
  u3n_free();
}

void
u3m_dump(void)
{
  c3_w hat_w;
  c3_w fre_w = 0;
  c3_w i_w;

  hat_w = _(u3a_is_north(u3R)) ? u3R->hat_w - u3R->rut_w
                                : u3R->rut_w - u3R->hat_w;

  for ( i_w = 0; i_w < u3_cc_fbox_no; i_w++ ) {
    u3a_fbox* fre_u = u3R->all.fre_u[i_w];

    while ( fre_u ) {
      fre_w += fre_u->box_u.siz_w;
      fre_u = fre_u->nex_u;
    }
  }
  u3l_log("dump: hat_w %"PRIxc3_w", fre_w %"PRIxc3_w", allocated %"PRIxc3_w,
          hat_w, fre_w, (hat_w - fre_w));

  if ( 0 != (hat_w - fre_w) ) {
    c3_w* box_w = _(u3a_is_north(u3R)) ? u3R->rut_w : u3R->hat_w;
    c3_w  mem_w = 0;

    while ( box_w < (_(u3a_is_north(u3R)) ? u3R->hat_w : u3R->rut_w) ) {
      u3a_box* box_u = (void *)box_w;

      if ( 0 != box_u->use_w ) {
#ifdef U3_MEMORY_DEBUG
        // u3l_log("live %"PRIc3_w" words, code %"PRIxc3_w, box_u->siz_w, box_u->cod_w);
#endif
        mem_w += box_u->siz_w;
      }
      box_w += box_u->siz_w;
    }

    u3l_log("second count: %"PRIxc3_w, mem_w);
  }
}
#endif

struct bt_cb_data {
  c3_y  count;
  c3_y  fail;
  c3_c* pn_c;
};

static void
err_cb(void* data, const char* msg, int errnum)
{
  struct bt_cb_data* bdata = (struct bt_cb_data *)data;
  bdata->count++;

  if ( bdata->count <= 1 ) {
    /* u3l_log("Backtrace error %"PRIc3_w": %s", errnum, msg); */
    bdata->fail = 1;
  }
}

static int
bt_cb(void* data,
      uintptr_t pc,
      const char* filename,
      int lineno,
      const char* function)
{
  #ifndef U3_OS_windows
  struct bt_cb_data* bdata = (struct bt_cb_data *)data;
  bdata->count++;

  Dl_info info = {};
  c3_c*   fname_c = {0};

  if ( dladdr((void *)pc, &info) ) {
    for ( c3_w i_w = 0; info.dli_fname[i_w] != 0; i_w++ )
      if ( info.dli_fname[i_w] == '/' ) {
        fname_c = (c3_c*)&info.dli_fname[i_w + 1];
      }
  }

  if ( bdata->count <= 100 ) {
    c3_c* loc[128];
    if (filename != 0) {
      snprintf((c3_c*)loc, 128, "%s:%d", filename, lineno);
    }
    else {
      snprintf((c3_c*)loc, 128, "%s", fname_c != 0 ? fname_c : "-");
    }

    c3_c* fn_c;
    if (function != 0 || bdata->pn_c != 0) {
      fn_c = (c3_c*)(function != 0 ? function : bdata->pn_c);
    }
    else {
      fn_c = (c3_c*)(info.dli_sname != 0 ? info.dli_sname : "-");
    }

    fprintf(stderr, "%-3d %-35s %s\r\n", bdata->count - 1, fn_c, (c3_c *)loc);

    bdata->pn_c = 0;
    return 0;
  }
  else {
    bdata->pn_c = 0;
    return 1;
  }
  #endif
  return 0;
}

/* _self_path(): get binary self-path.
 */
static c3_y
_self_path(c3_c *pat_c)
{
  c3_i len_i = 0;
  c3_i pat_i;

  if ( 0 < (len_i = wai_getExecutablePath(NULL, 0, &pat_i)) ) {
    wai_getExecutablePath(pat_c, len_i, &pat_i);
    pat_c[len_i] = 0;
    return 0;
  }

  return 1;
}

void
u3m_stacktrace()
{
#ifndef U3_OS_windows
  void* bt_state;
  struct bt_cb_data data = { 0, 0, 0 };
  c3_c* self_path_c[4096] = {0};

#if defined(U3_OS_osx)
  fprintf(stderr, "Stacktrace:\r\n");

  if ( _self_path((c3_c*)self_path_c) == 0 ) {
    bt_state = backtrace_create_state((const c3_c*)self_path_c, 0, err_cb, 0);
    backtrace_full(bt_state, 0, bt_cb, err_cb, &data);
    if (data.fail == 0) {
      fprintf(stderr, "\r\n");
    }
  }
  else {
    data.fail = 1;
  }

  if ( data.fail == 1 ) {
    void*  array[100];
    c3_c** strings;
    size_t size = backtrace(array, 100);

    strings = backtrace_symbols(array, size);

    if ( strings[0] == NULL ) {
      fprintf(stderr, "Backtrace failed\r\n");
    }
    else {
      for ( c3_i i = 0; i < size; i++ ) {
        fprintf(stderr, "%s\r\n", strings[i]);
      }
      fprintf(stderr, "\r\n");
    }

    free(strings);
  }
#elif defined(U3_OS_linux)
  /* TODO: Fix unwind not getting past signal trampoline on linux aarch64
   */
  fprintf(stderr, "Stacktrace:\r\n");

  if ( _self_path((c3_c*)self_path_c) == 0 ) {
    bt_state = backtrace_create_state((const c3_c*)self_path_c, 0, err_cb, 0);

    unw_context_t context;
    unw_cursor_t cursor;
    unw_getcontext(&context);
    unw_init_local(&cursor, &context);
    unw_word_t pc, sp;

    c3_c* pn_c[1024] = {0};
    c3_w  offp_w = 0;

    do {
      unw_get_reg(&cursor, UNW_REG_IP, &pc);
      unw_get_reg(&cursor, UNW_REG_SP, &sp);
      if ( 0 == unw_get_proc_name(&cursor, (c3_c*)pn_c, 1024, (unw_word_t *)&offp_w) )
        data.pn_c = (c3_c*)pn_c;
      backtrace_pcinfo(bt_state, pc - 1, bt_cb, err_cb, &data);
    } while (unw_step(&cursor) > 0);

    if ( (data.count > 0) ) {
      fprintf(stderr, "\r\n");
    }
  }
  else {
    data.fail = 1;
    fprintf(stderr, "Backtrace failed\r\n");
  }
#endif
#endif
}

/* _cm_bail_bare(): a bail on a road entered by u3m_hate() alone, with
**   no u3m_trap() to escape to: bring the ball [how] back to the road
**   that entered it, as a trap's failure path does (u3m_love()), and bail
**   there, its trace after this road's, as u3m_soft_run() rebails. on
**   home, that ends the process, as a bail on home always has; under a
**   trap, the trap gets it. does not return.
*/
static void
_cm_bail_bare(u3_noun how)
{
  u3_noun yod = u3m_love(how);
  u3_noun pro;

  switch ( u3h(yod) ) {
    case 2: {
      pro = u3nc(2, u3kb_weld(u3k(u3t(yod)), u3k(u3R->bug.tax)));
    } break;

    case 3: {
      pro = u3nt(3, u3k(u3h(u3t(yod))),
                    u3kb_weld(u3k(u3t(u3t(yod))), u3k(u3R->bug.tax)));
    } break;

    default: {
      pro = yod;
      yod = u3_nul;
    } break;
  }

  u3z(yod);
  u3m_bail(pro);
}

/* u3m_bail(): bail out.  Does not return.
**
**  Bail motes:
**
**    %evil               ::  erroneous cryptography
**    %exit               ::  semantic failure
**    %oops               ::  assertion failure
**    %intr               ::  interrupt
**    %fail               ::  computability failure
**    %over               ::  stack overflow (a kind of %fail)
**    %meme               ::  out of memory
**
**  These are equivalents of the full exception noun, the error ball:
**
**    $%  [%0 success]
**        [%1 paths]
**        [%2 trace]
**        [%3 code trace]
**    ==
**
**  XX several of these abort() calls should be gated by -a
*/
c3_i
u3m_bail(u3_noun how)
{
  //  printf some metadata
  //
  switch ( how ) {
    case c3__evil:
    case c3__exit: break;

    default: {
      if ( _(u3ud(how)) ) {
        c3_c str_c[5];

        str_c[0] = ((how >>  0) & 0xff);
        str_c[1] = ((how >>  8) & 0xff);
        str_c[2] = ((how >> 16) & 0xff);
        str_c[3] = ((how >> 24) & 0xff);
        str_c[4] = 0;
        fprintf(stderr, "\r\nbail: %s\r\n", str_c);
      }
      else if ( 1 != u3h(how) ) {
        u3_assert(_(u3ud(u3h(how))));
        fprintf(stderr, "\r\nbail: %"PRIc3_w"\r\n", u3h(how));
      }
    }
  }

  if ( &(u3H->rod_u) == u3R ) {
    //  under u3m_home_trap(), the trap's caller gives up the loom:
    //  there is nothing for the bail to keep intact
    //
    if ( (_cm_trap_home == _cm_trap_e) && _(u3a_is_cat(how)) ) {
      u3m_signal(how);
    }

    //  XX set exit code
    //
    fprintf(stderr, "home: bailing out\r\n\r\n");
    u3m_stacktrace();
    abort();
  }

  //  intercept fatal errors
  //
  switch ( how ) {
    case c3__foul:
    case c3__oops: {
      //  XX set exit code
      //
      fprintf(stderr, "bailing out\r\n\r\n");
      u3m_stacktrace();
      abort();
    }
  }

  if ( &(u3H->rod_u) == u3R ) {
    //  For top-level errors, which shouldn't happen often, we have no
    //  choice but to use the signal process; and we require the flat
    //  form of how.
    //
    //    XX JB: these seem unrecoverable, at least wrt memory management,
    //    so they've been disabled above for now
    //
    u3_assert(_(u3a_is_cat(how)));
    u3m_signal(how);
  }

  //  a bail with async signals held skips the u3m_hold_done() that
  //  would end the hold: end it here, or they'd stay held. a signal
  //  that arrived meanwhile takes the bail's place, since it would
  //  have unwound this road anyway. (no held section should bail)
  //
  if ( u3m_Hold_w ) {
    u3m_Hold_w = 0;

    if ( u3m_Held_m ) {
      u3m_hold_raise();
    }
  }

  //  the ball's two cells must not fail to be made: a bail from here
  //  would come back here, with the same lack, until the C stack ran
  //  out. so:
  //
  //  - the road's stack is given back. nothing returns to its frames:
  //    every u3m_trap() is set on an empty stack, and a road with no
  //    trap is left (_cm_bail_bare()).
  //  - a road with a cell cache has the cells it set aside
  //    (u3a_cell_spare()).
  //  - a road with none has no heap (_extend_heap() makes both or
  //    neither), so beyond its sand zone it has all its room, which
  //    is enough to make them (u3m_road_min, below).
  //
  //  should one fail all the same, that is a bug, and it stops here.
  //
  //  a signal that arrives while the ball is being made unwinds past
  //  the clear below: _cm_signal_recover() clears the flag for it.
  //
  u3_assert( !_cm_bail_bal_t );
  _cm_bail_bal_t = 1;

  u3R->cap_p = u3R->mat_p;

  //  release the emergency buffer (home) or the cell cache's spare
  //  cells (an inner road), ensuring space for the ball's cells
  //
  u3z(u3R->bug.mer);
  u3R->bug.mer = 0;
  u3a_cell_spare();

  /* Reconstruct a correct error ball.
  */
  if ( _(u3ud(how)) ) {
    switch ( how ) {
      case c3__exit: {
        how = u3nc(2, u3R->bug.tax);
      } break;

      default: {
        how = u3nt(3, how, u3R->bug.tax);
      } break;
    }
  }

  _cm_bail_bal_t = 0;

  // Reset the spin stack pointer
  if ( NULL != u3t_Spin ) {
    u3t_Spin->off_h = u3R->off_h;
    u3t_Spin->fow_h = u3R->fow_h;
  }

  //  a road entered without a trap has no escape buffer: the ball goes
  //  back to the road that entered it, and bails there
  //
  if ( u3R->how.fag_w & u3a_flag_bare ) {
    _cm_bail_bare(how);
  }

  u3m_escape(how);
}

int c3_cooked(void) { return u3m_bail(c3__oops); }

/* u3m_error(): bail out with %exit, ct_pushing error.
*/
c3_i
u3m_error(c3_c* str_c)
{
  u3t_mean(u3i_string(str_c));
  return u3m_bail(c3__exit);
}

/* u3m_leap(): in u3R, create a new road within the existing one.
*/
void
u3m_leap(c3_w pad_w)
{
  u3_road* rod_u;

  _rod_vaal(u3R);

  if ( &(u3H->rod_u) == u3R ) {
    u3a_lose_leap();
    _cm_vis_leap();
  }

  //  push a new road struct onto the stack
  //
  {
    u3a_pile pil_u;
    c3_p     ptr_p;
    u3a_pile_prep(&pil_u, sizeof(u3a_road), 16);
    ptr_p = (c3_p)u3a_push(&pil_u);

    rod_u = (void*)ptr_p;
    memset(rod_u, 0, sizeof(u3a_road));
  }

  /* Allocate a region on the cap.
  */
  {
    u3p(c3_w) bot_p, top_p;            /* S: bot_p = new mat. N: bot_p = new rut  */

    if ( c3y == u3a_is_north(u3R) ) {
      //  pad and page-align the hat
      //
      bot_p  = u3R->hat_p + pad_w;
      bot_p +=   ((c3_w)1 << u3a_page) - 1;
      bot_p &= ~(((c3_w)1 << u3a_page) - 1);
      top_p  = u3R->cap_p;
      top_p &= ~(((c3_w)1 << u3a_page) - 1);

      if (  (bot_p >= top_p)
         || (((top_p - bot_p) >> u3a_page) < u3m_road_min) )
      {
        u3m_bail(c3__meme);
      }

      u3e_ward(bot_p - 1, top_p);
      rod_u->mat_p = rod_u->cap_p = bot_p;
      rod_u->rut_p = rod_u->hat_p = top_p;

      //  in a south road, the heap is high and the stack is low
      //
      //    the heap starts at the end of the memory segment;
      //    the stack starts at the base memory pointer [mem_w],
      //    and ends after the space for the road structure [siz_w]
      //
      //    00~~~|M|+++|C|######|H|---|R|~~~FFF
      //         ^---u3R which _pave_road returns
      //
      //    XX obsolete?

      _rod_vaal(rod_u);
#if 0
      fprintf(stderr, "NPAR.hat_p: 0x%"PRIxc3_w" %p, SKID.hat_p: 0x%"PRIxc3_w" %p\r\n",
              u3R->hat_p, u3a_into(u3R->hat_p),
              rod_u->hat_p, u3a_into(rod_u->hat_p));
#endif
    }
    else {
      bot_p  = u3R->cap_p;
      bot_p +=   ((c3_w)1 << u3a_page) - 1;
      bot_p &= ~(((c3_w)1 << u3a_page) - 1);
      top_p  = u3R->hat_p - pad_w;
      top_p &= ~(((c3_w)1 << u3a_page) - 1);

      if (  (u3R->hat_p < pad_w) || (bot_p >= top_p)
         || (((top_p - bot_p) >> u3a_page) < u3m_road_min) )
      {
        u3m_bail(c3__meme);
      }

      u3e_ward(bot_p - 1, top_p);
      rod_u->rut_p = rod_u->hat_p = bot_p;
      rod_u->mat_p = rod_u->cap_p = top_p;

      //  in a north road, the heap is low and the stack is high
      //
      //    the heap starts at the base memory pointer [mem_w];
      //    the stack starts at the end of the memory segment,
      //    minus space for the road structure [siz_w]
      //
      //    00~~~|R|---|H|######|C|+++|M|~~~FF
      //                                ^--u3R which _pave_road returns (u3H for home road)
      //
      //    XX obsolete?

      _rod_vaal(rod_u);

#if 0
      fprintf(stderr, "SPAR.hat_p: 0x%"PRIxc3_w" %p, NKID.hat_p: 0x%"PRIxc3_w" %p\r\n",
              u3R->hat_p, u3a_into(u3R->hat_p),
              rod_u->hat_p, u3a_into(rod_u->hat_p));

#endif
    }
  }

  //  the new road is attached and made current in one step: a signal
  //  that recovers (u3m_love() on every live road) must not find a
  //  parent whose child isn't the current road. nor can a bail land
  //  here: the new road's escape isn't set
  //
  u3m_hold();

  /* Attach the new road to its parents.
  */
  {
    u3_assert(0 == u3R->kid_p);
    rod_u->par_p = u3of(u3_road, u3R);
    u3R->kid_p = u3of(u3_road, rod_u);
  }

  // Stash slow stack pointer
  if ( NULL != u3t_Spin ) {
    u3R->off_h = u3t_Spin->off_h;
    u3R->fow_h = u3t_Spin->fow_h;
  }

  /* Set up the new road.
  */
  {
    u3R = rod_u;
    u3a_sand_open();
    _pave_parts();
  }
  u3m_hold_done();
#ifdef U3_MEMORY_DEBUG
  rod_u->all.fre_w = 0;
#endif

  _rod_vaal(u3R);
}

void
_print_diff(c3_c* cap_c, c3_w a, c3_w b)
{
  c3_w diff = a<b ? b-a : a-b;
  u3a_print_memory(stderr, cap_c, diff);
}

/* u3m_fall(): in u3R, return an inner road to its parent.
*/
void
u3m_fall(void)
{
  u3_assert(0 != u3R->par_p);

#if 0
  /*  If you're printing a lot of these you need to change
   *  u3a_print_memory from fprintf to u3l_log
  */
  fprintf(stderr, "fall: from %s %p, to %s %p (cap 0x%"PRIxc3_w", was 0x%"PRIxc3_w")\r\n",
          _(u3a_is_north(u3R)) ? "north" : "south",
          (void*)u3R,
          _(u3a_is_north(u3to(u3_road, u3R->par_p))) ? "north" : "south",
          u3to(void, u3R->par_p),
          u3R->hat_p,
          u3R->rut_p);
  _print_diff("unused free", u3R->hat_p, u3R->cap_p);
  _print_diff("freeing", u3R->rut_p, u3R->hat_p);
  _print_diff("stack", u3R->cap_p, u3R->mat_p);
  static c3_w wat_w = 500000000;
  if (u3to(u3_road, u3R->par_p) == &u3H->rod_u) {
    wat_w = 500000000;
  }
  else {
    wat_w = c3_min(wat_w,
                   u3R->hat_p < u3R->cap_p ?
                     u3R->cap_p - u3R->hat_p :
                     u3R->hat_p - u3R->cap_p);
  }
  u3a_print_memory(stderr, "low water mark", wat_w);

#endif

  u3to(u3_road, u3R->par_p)->pro.nox_d += u3R->pro.nox_d;
  u3to(u3_road, u3R->par_p)->pro.cel_d += u3R->pro.cel_d;

  //  measurement: the sand zone's use as its road ends
  //
  if ( u3R->how.fag_w & u3a_flag_zone ) {
    c3_t nor_t = ( c3y == u3a_is_north(u3R) );
    c3_w zon_w = nor_t ? (u3R->rut_p - u3R->bas_p) : (u3R->bas_p - u3R->rut_p);
    c3_w use_w = nor_t ? (u3R->san_p - u3R->bas_p) : (u3R->bas_p - u3R->san_p);
    c3_w buc_w = ( u3R->how.fag_w & u3a_flag_froz ) ? 3
               : ( use_w < (zon_w >> 3) )           ? 0
               : ( use_w < (zon_w >> 1) )           ? 1
               :                                      2;

    u3e_Meter.sxe_d[buc_w]++;
    u3e_Meter.sxz_d += zon_w;
    u3e_Meter.sxu_d += use_w;

    if ( 3 != buc_w ) {
      u3e_Meter.sxm_d = c3_max(u3e_Meter.sxm_d, (c3_d)use_w);
    }
  }

  /* The new cap is the old hat - it's as simple as that.
  */
  u3to(u3_road, u3R->par_p)->cap_p = u3R->hat_p;

  /* And, we're back home.
  */
  u3R = u3to(u3_road, u3R->par_p);
  u3R->kid_p = 0;

  // restore slow stack pointer
  if ( NULL != u3t_Spin ) {
    u3t_Spin->off_h = u3R->off_h;
    u3t_Spin->fow_h = u3R->fow_h;
  }
}

/* u3m_hate(): new, integrated leap mechanism (enter).
*/
void
u3m_hate(c3_w pad_w)
{
  u3_assert(0 == u3R->ear_p);

  u3R->ear_p = u3R->cap_p;

  c3_w fag_w = u3R->how.fag_w;
  u3m_leap(pad_w);

  //  no trap yet: a bail goes back to the road that entered this one,
  //  until u3m_trap() sets one (see u3m_bail()). set before anything
  //  is allocated here, the emergency buffer included
  //
  u3R->how.fag_w |= u3a_flag_bare;

  //  inherit forward-flowing flags
  //
  u3R->how.fag_w |= (fag_w & u3a_flag_cash);

}

//  RETAINS `now`.
//
static void
_m_renew_timer(u3_atom now)
{
  u3_atom min = u3_nul;
  u3a_road* rod_u = u3R;
  c3_t no_timers_t = true;
  while ( 1 ) {
    for (u3_noun l = rod_u->tim; l; l = u3t(l)) {
      no_timers_t = false;
      u3_atom fut = u3h(l);
      if ( _(u3qa_gth(fut, now)) ) {
        min = ( u3_nul == min ) ? u3k(fut) : u3ka_min(min, u3k(fut));
      }
      else {
        //  we are waiting for the signal to come, do nothing
        //
        u3z(min);
        return;
      }
    }
    if ( !rod_u->par_p ) break;
    rod_u = u3to(u3_road, rod_u->par_p);
  }

  if ( no_timers_t ) {
    //  no timers: `min` is still u3_nul.
    //  disarm the timer
    //
    struct itimerval itm_u;
    timerclear(&itm_u.it_interval);
    timerclear(&itm_u.it_value);
    if ( rsignal_setitimer(ITIMER_VIRTUAL, &itm_u, 0) ) {
      u3l_log("loom: clear timer failed %s", strerror(errno));
    }
    return;
  }

  if ( u3_nul == min ) {
    //  strange case: `now` is later or equal to all our deadlines. do nothing
    //
    return;
  }

  u3_atom gap = u3ka_sub(min, u3k(now));
  
  struct itimerval itm_u;
  timerclear(&itm_u.it_interval);
  c3_t is_set_t = u3m_time_out_it(&itm_u, gap);
  if ( !is_set_t ) {
    //  the gap is too small to resolve in itimerval, emulate firing SIGALRM
    // immediately
    //
    u3m_signal(c3__alrm);
  }
  if ( rsignal_setitimer(ITIMER_VIRTUAL, &itm_u, 0) ) {
    u3l_log("loom: set timer failed %s", strerror(errno));
  }
}

static void
_m_renew_now(void)
{
  struct timeval tim_u;
  gettimeofday(&tim_u, 0);
  u3_atom now = u3m_time_in_tv(&tim_u);
  _m_renew_timer(now);
  u3z(now);
}

/* u3m_timer_set(): push a new timer to the timer stack.
** gap is @dr, gap != 0
*/
void
u3m_timer_set(u3_atom gap)
{
  if ( !u3R->par_p ) {
    //  noop on the home road since we have no jump buffer
    //
    u3z(gap);
    return;
  }
  struct timeval tim_u;
  gettimeofday(&tim_u, 0);
  u3_atom now = u3m_time_in_tv(&tim_u);
  u3_atom fut = u3ka_add(u3k(now), gap);
  u3R->tim = u3nc(fut, u3R->tim);
  _m_renew_timer(now);
  u3z(now);
}

/* u3m_timer_pop(): pop a timer off the timer stack.
** timer stack must be non-empty
*/
void
u3m_timer_pop(void)
{
  if ( !u3R->par_p ) {
    //  noop on the home road since we have no jump buffer
    //
    return;
  }
  c3_dessert( c3y == u3du(u3R->tim) );
  u3_noun t = u3k(u3t(u3R->tim));
  u3z(u3R->tim), u3R->tim = t;
  _m_renew_now();
}

c3_w
u3m_road_depth(void)
{
  c3_w dep_w = 0;
  for (u3a_road* r_u = u3R; r_u->par_p; r_u = u3to(u3a_road, r_u->par_p)) {
    dep_w++;
  }
  return dep_w;
}

static void _cm_sole_pins(u3p(u3h_root) dup_p);

/* _cm_love_time(): measurement: add the time since [*us_d] to step [i_w]
**                  of an exit to home, and restart it.
*/
static void
_cm_love_time(c3_d* us_d, c3_w i_w)
{
  c3_d now_d = u3e_measure_us();

  u3e_Meter.cus_d[i_w] += now_d - *us_d;
  *us_d = now_d;
}

/* _cm_love(): return product from leap, running [hom_f] (if any) once
**             back on the parent road, before anything is taken.
*/
static u3_noun
_cm_love(u3_noun pro, void (*hom_f)(void))
{
  //  save cache pointers from current road
  //
  u3p(u3a_road) kid_p = u3of(u3a_road, u3R);
  u3p(u3h_root) byc_p = u3R->byc.har_p;
  u3a_jets      jed_u = u3R->jed;
  u3p(u3h_root) per_p = u3R->cax.per_p;
  u3p(u3h_root) for_p = u3R->cax.for_p;
  u3p(u3h_root) dup_p = u3R->dup_p;
  u3_post       lol_p = u3R->lol_p;
  u3_post       bot_p;
  c3_w          bot_w;
  c3_y          pha_y = u3e_Phase;

  //  measurement: a peek's product apart from an event's
  //
  c3_y          pro_y = ( u3e_pha_peek == pha_y ) ? u3e_pha_take_pek
                                                  : u3e_pha_take_pro;

  //  measurement: junior table sizes at exit (jb/measure-base)
  //
  c3_w          wyt_w[8] = {
    u3h_wyt(jed_u.war_p), u3h_wyt(jed_u.cod_p),
    u3h_wyt(jed_u.han_p), u3h_wyt(jed_u.bas_p),
    u3h_wyt(byc_p), u3h_wyt(per_p), u3h_wyt(for_p), u3h_wyt(dup_p)
  };

  //  an empty junior table is left behind with its road: nothing to
  //  take, nothing to merge, and nothing to free
  //
  if ( !wyt_w[0] ) jed_u.war_p = 0;
  if ( !wyt_w[1] ) jed_u.cod_p = 0;
  if ( !wyt_w[2] ) jed_u.han_p = 0;
  if ( !wyt_w[3] ) jed_u.bas_p = 0;
  if ( !wyt_w[5] ) per_p = 0;
  if ( !wyt_w[6] ) for_p = 0;
  if ( !wyt_w[7] ) dup_p = 0;

  //  are there any timers on the road?
  //
  c3_o tim_o = u3du(u3R->tim);

  //  measurement: time in each step of an exit to home, and members
  //  added by it (the set's size, then adds, as it begins)
  //
  c3_d us_d = 0;
  c3_d mem_d = 0, add_d = 0;

  //  fallback to parent road (child heap on parent's stack)
  //
  u3e_Phase = u3e_pha_road;
  u3m_fall();

  //  where our lose list stands, before the takes add to it
  //
  bot_p = u3R->lol_p;
  bot_w = bot_p ? u3to(u3a_lose_chunk, bot_p)->len_w : 0;

  c3_t hom_t = ( &(u3H->rod_u) == u3R );

  {
    c3_w i_w;

    for ( i_w = 0; i_w < 8; i_w++ ) {
      u3e_Meter.tab_u[i_w].exi_d[0]++;
      u3e_Meter.tab_u[i_w].ent_d[0] += wyt_w[i_w];
      if ( !wyt_w[i_w] ) u3e_Meter.tab_u[i_w].nul_d[0]++;

      if ( hom_t ) {
        u3e_Meter.tab_u[i_w].exi_d[1]++;
        u3e_Meter.tab_u[i_w].ent_d[1] += wyt_w[i_w];
        if ( !wyt_w[i_w] ) u3e_Meter.tab_u[i_w].nul_d[1]++;
      }
    }
  }

  if ( _(tim_o) ) _m_renew_now();

  // restore slow stack pointer
  if ( NULL != u3t_Spin ) {
    u3t_Spin->off_h = u3R->off_h;
    u3t_Spin->fow_h = u3R->fow_h;
  }

  if ( hom_f ) {
    hom_f();
  }

  //  copy product and caches off our stack
  //
  //    at an exit to home, the caches are taken first, canonicalizing
  //    into the home set, since inner roads leave them as they are.
  //    the product is taken after, plainly, and finds the members the
  //    caches made through forwarding pointers.
  //
  if ( !hom_t ) {
    u3e_Phase = pro_y;
    pro   = u3a_take(pro);
  }
  else {
    if ( c3_unlikely(0 != u3m_Love_f) ) u3m_Love_f();
    if ( u3e_Measuring ) {
      us_d  = u3e_measure_us();
      add_d = u3e_Meter.hca_d;
      {
        c3_d vat_d, cel_d, byt_d;
        u3m_sole_stat(&vat_d, &cel_d, &byt_d);
        mem_d = vat_d + cel_d;
      }
    }
    u3a_Take_home_t = 1;
    u3a_Take_open_t = 1;
  }

  u3e_Phase = u3e_pha_take_jet;
  jed_u = u3j_take(jed_u);

  //  merge bytecode straight from junior memory, writing only changes
  //
  //    [kid_p] marks the junior road live again meanwhile, so that
  //    unifying equality (in key lookups) leaves parent nouns alone.
  //
  u3e_Phase = u3e_pha_take_byc;
  u3R->kid_p = kid_p;
  u3n_reap(byc_p);
  u3R->kid_p = 0;

  u3e_Phase = u3e_pha_take_per;
  if ( per_p ) per_p = u3h_take(per_p);
  u3e_Phase = u3e_pha_take_for;
  if ( for_p ) for_p = u3h_take(for_p);

  if ( hom_t ) {
    u3a_Take_home_t = 0;
    u3e_Phase = pro_y;
    pro   = u3a_take(pro);
    u3a_Take_open_t = 0;

    //  the cache takes left older home nouns that aren't members as
    //  they were, and nothing over one was added. the product is home,
    //  so junior memory no longer holds a home noun uncounted: what the
    //  takes noted is canonicalized in place, losing what that replaces
    //  as any walk of the home road does
    //
    u3e_Phase = u3e_pha_mend;
    u3m_sole_mend();
  }
  u3e_Phase = u3e_pha_take_dup;

  //  into the home road, junior hashcons entries that were taken join
  //  the off-loom set, and the rest die with the road; otherwise, the
  //  junior set is merged into ours
  //
  if ( hom_t ) {
    _cm_sole_pins(dup_p);
    dup_p = 0;
    if ( u3e_Measuring ) {
      _cm_love_time(&us_d, 0);
      if ( (u3e_Meter.hca_d - add_d) > u3e_Meter.cam_d[0] ) {
        u3e_Meter.cam_d[0] = u3e_Meter.hca_d - add_d;
        u3e_Meter.cam_d[1] = mem_d;
      }
    }

    //  the values unification unpointed from home slots, and those the
    //  bytecode merge replaced: every take is done, so the taken nouns
    //  that hold them have gained them
    //
    u3a_lose_drain(kid_p, lol_p, bot_p, bot_w);
    if ( u3e_Measuring ) _cm_love_time(&us_d, 1);
  }
  else {
    if ( dup_p ) dup_p = u3h_take(dup_p);

    //  the values senior unification unpointed from slots on this road,
    //  and the child's entries for older roads copied up
    //
    u3a_lose_drain(kid_p, lol_p, bot_p, bot_w);
  }

  //  pop the stack
  //
  u3e_Phase = u3e_pha_road;
  u3a_drop_heap(u3R->cap_p, u3R->ear_p);
  u3R->cap_p = u3R->ear_p;
  u3R->ear_p = 0;

  //  free stale ford caches
  //  NB: apparently this needs to be done after u3h_take, otherwise double
  //  frees are possible, resulting in bail: foul
  //
  {
    c3_w dep_w = u3m_road_depth();
    if ( dep_w < u3m_Ford_fresh_road_depth_h ) {
      u3e_Phase = u3e_pha_ford_drop;
      u3h_free(u3R->cax.for_p);
      u3R->cax.for_p = u3h_new_cache(u3C.per_w);
      u3m_Ford_fresh_road_depth_h = dep_w;
    }
  }

  //  integrate junior caches
  //
  u3e_Phase = u3e_pha_reap_jet;
  u3j_reap(jed_u);
  u3e_Phase = u3e_pha_reap_per;
  if ( per_p ) u3z_reap(u3z_memo_keep, per_p);
  u3e_Phase = u3e_pha_reap_for;
  if ( for_p ) u3z_reap(u3z_memo_ford, for_p);
  u3e_Phase = u3e_pha_reap_dup;
  if ( dup_p ) {
    u3h_uni(u3h_need(&u3R->dup_p, 0), dup_p);
    u3h_free(dup_p);
  }

  u3e_Phase = pha_y;
  return pro;
}

/* u3m_love(): return product from leap.
*/
u3_noun
u3m_love(u3_noun pro)
{
  return _cm_love(pro, 0);
}

/* u3m_golf(): record cap_p length for u3m_flog().
*/
c3_w
u3m_golf(void)
{
  if ( c3y == u3a_is_north(u3R) ) {
    return u3R->mat_p - u3R->cap_p;
  }
  else {
    return u3R->cap_p - u3R->mat_p;
  }
}

/* u3m_flog(): reset cap_p.
*/
void
u3m_flog(c3_w gof_w)
{
  //  Enable memsets in case of memory corruption.
  //
  if ( c3y == u3a_is_north(u3R) ) {
    u3_post bot_p = (u3R->mat_p - gof_w);
    // c3_w  len_w = (bot_w - u3R->cap_w);

    // memset(u3R->cap_w, 0, 4 * len_w);
    u3R->cap_p = bot_p;
  }
  else {
    u3_post bot_p = u3R->mat_p + gof_w;
    // c3_w  len_w = (u3R->cap_w - bot_w);

    // memset(bot_w, 0, 4 * len_w);   //
    u3R->cap_p = bot_p;
  }
}

/* u3m_water(): produce watermarks.
*/
void
u3m_water(u3_post* low_p, u3_post* hig_p)
{
  //  allow the segfault handler to fire before the road is set
  //
  //    while not explicitly possible in the codebase,
  //    compiler optimizations can reorder stores
  //
  if ( !u3R ) {
    *low_p = 0;
    *hig_p = u3C.wor_i - 1;
  }
  //  in a north road, hat points to the end of the heap + 1 word,
  //  while cap points to the top of the stack
  //
  else if ( c3y == u3a_is_north(u3R) ) {
    *low_p = u3R->hat_p - 1;
    *hig_p = u3R->cap_p;
  }
  //  in a south road, hat points to the end of the heap,
  //  while cap points to the top of the stack + 1 word
  //
  else {
    *low_p = u3R->cap_p - 1;
    *hig_p = u3R->hat_p;
  }
}

/* u3m_soft_top(): top-level safety wrapper.
*/
u3_noun
u3m_soft_top(c3_w    mil_w,                     //  timer ms
             c3_w    pad_w,                     //  base memory pad
             u3_funk fun_f,
             u3_noun   arg,
             void    (*hom_f)(void))
{
  u3_noun   pro;
  c3_m      sig_m = 0;
  u3_noun   why = 0;
  _cm_yards yar_u = _cm_yards_here();

  /* Enter internal signal regime.
   */
  _cm_signal_deep();

  u3_assert(u3R == &u3H->rod_u);
  u3m_Ford_fresh_road_depth_h = 0;
  _cm_yards_top = yar_u;

  if ( 0 != (sig_m = rsignal_setjmp(u3_Signal)) ) {
    //  reinitialize trace state
    //
    u3t_init();

#ifdef U3_OS_windows
    //  a caught stack overflow consumed the thread's guard page. restore
    //  it now that the longjmp has unwound the stack, or the next
    //  overflow has nothing to trip and kills the process outright.
    //
    if ( c3__over == sig_m ) {
      u3_windows_stack_recover();
    }
#endif

    //  return to blank state
    //
    _cm_signal_done();

    //  recover memory state from the top down
    //
    //    NB: a signal during the recovery comes back here, as it
    //    always has: the trap is held until this frame returns
    //
    pro = _cm_signal_recover(sig_m, arg);
    _cm_trap_e = _cm_trap_none;
    return pro;
  }

  _cm_trap_e = _cm_trap_top;

  //  the jump buffer is set: signals may unwind to it, until
  //  _cm_signal_done()
  //
  rsignal_arm();

  /* Record the cap, and leap.
  */
  u3m_hate(pad_w);

  if ( mil_w ) {
    u3m_timer_set(u3m_time_gap_in_mil(mil_w));
  }

  /* Trap for ordinary nock exceptions.
  */
  if ( u3m_trap(why) ) {
    pro = fun_f(arg);

    /* Make sure the inner routine did not create garbage.
    */
    if ( u3C.wag_h & u3o_debug_ram ) {
#ifdef U3_CPU_DEBUG
      if ( u3R->all.max_w > 1000000 ) {
        u3a_print_memory(stderr, "execute: top", u3R->all.max_w);
      }
#endif
      u3m_grab(pro);
    }

    /* Revert to external signal regime.
    */
    _cm_signal_done();

    /* Produce success, on the old road.
    */
    pro = u3nc(0, _cm_love(pro, hom_f));
  }
  else {
    /* Revert to external signal regime.
    */
    _cm_signal_done();

    //  what the failed computation took from the yards goes back
    //
    _cm_yards_back(yar_u);

    /* Overload the error result.
    */
    pro = u3m_love(why);
  }

  /* Free the argument.
  */
  u3z(arg);

  _cm_trap_e = _cm_trap_none;

  /* Return the product.
  */
  return pro;
}

/* u3m_home_trap(): run [fun_f] on the home road, outside an event, with
**                  u3m_signal()'s jump buffer set. produce 0, or the mote
**                  of the signal that cut it short: a fault on the guard
**                  page, or a bail (on the home road, a bail under this
**                  trap signals instead of aborting).
**
**   unlike u3m_soft_top(), no handlers are installed: interrupts, the
**   timer and stack overflow are handled as outside an event. after a
**   signal the loom is in no defined state, half-written: the caller
**   gives it up (and exits).
*/
c3_m
u3m_home_trap(void (*fun_f)(void*), void* ptr_v)
{
  c3_m sig_m;

  u3_assert( &(u3H->rod_u) == u3R );
  u3_assert( _cm_trap_none == _cm_trap_e );

  if ( 0 != (sig_m = rsignal_setjmp(u3_Signal)) ) {
    _cm_trap_e = _cm_trap_none;
    return sig_m;
  }

  _cm_trap_e = _cm_trap_home;
  fun_f(ptr_v);
  _cm_trap_e = _cm_trap_none;

  return 0;
}

/* u3m_soft_sure(): top-level call assumed correct.
*/
u3_noun
u3m_soft_sure(u3_funk fun_f, u3_noun arg)
{
  u3_noun pro, pru = u3m_soft_top(0, (1 << 18), fun_f, arg, 0);

  u3_assert( 0 == u3h(pru) );
  pro = u3k(u3t(pru));
  u3z(pru);

  return pro;
}

/* u3m_soft_slam: top-level call.
*/
u3_noun _cm_slam(u3_noun arg) { return u3n_slam_on(u3h(arg), u3t(arg)); }
u3_noun
u3m_soft_slam(u3_noun gat, u3_noun sam)
{
  return u3m_soft_sure(_cm_slam, u3nc(gat, sam));
}

/* u3m_soft_nock: top-level nock.
*/
u3_noun _cm_nock(u3_noun arg) { return u3n_nock_on(u3h(arg), u3t(arg)); }
u3_noun
u3m_soft_nock(u3_noun bus, u3_noun fol)
{
  return u3m_soft_sure(_cm_nock, u3nc(bus, fol));
}

static void
_hamt_map(u3_noun kev, void* cax_p)
{
  u3_noun* old = cax_p;
  u3_noun key, val, new;
  u3x_cell(kev, &key, &val);
  new = u3qdb_put(*old, u3t(key), val);
  u3z(*old);
  *old = new;
}

/* u3m_soft_cax(): descend into virtualization context, with cache.
*/
u3_noun
u3m_soft_cax(u3_funq fun_f,
             u3_noun aga,
             u3_noun agb)
{
  u3_noun   pro;
  u3_noun   cax = u3_nul;
  u3_noun   why = 0;
  _cm_yards yar_u = _cm_yards_here();

  /* Record the cap, and leap.
  */
  u3m_hate(1 << 18);

  u3R->how.fag_w |= u3a_flag_cash;

  /* Configure the new road.
  */
  {
    u3R->ski.gul = u3_nul;
    u3R->pro.don = u3to(u3_road, u3R->par_p)->pro.don;
    u3R->pro.trace = u3to(u3_road, u3R->par_p)->pro.trace;
    u3R->bug.tax = 0;
  }
  u3t_on(coy_o);

  /* Trap for exceptions.
  */
  if ( u3m_trap(why) ) {
    u3t_off(coy_o);
    pro = fun_f(aga, agb);

#ifdef U3_CPU_DEBUG
    if ( u3R->all.max_w > 1000000 ) {
      u3a_print_memory(stderr, "execute: run", u3R->all.max_w);
    }
#endif

    /* Today you can't run -g without memory debug, but you should be
     * able to.
    */
#ifdef U3_MEMORY_DEBUG
    if ( u3C.wag_h & u3o_debug_ram ) {
      u3m_grab(pro);
    }
#endif

    /* Produce success, on the old road.
    */
    u3h_walk_with(u3R->cax.per_p, _hamt_map, &cax);
    pro = u3nc(u3nc(0, pro), cax);
    pro = u3m_love(pro);
  }
  else {
    u3t_init();

    //  what the failed computation took from the yards goes back
    //
    _cm_yards_back(yar_u);

    /* Produce - or fall again.
    */
    {
      u3_assert(_(u3du(why)));
      switch ( u3h(why) ) {
        default: u3_assert(0); return 0;

        case 1: {                             //  blocking request
          pro = u3nc(u3nc(2, u3m_love(u3R->bug.tax)), u3_nul);
        } break;

        case 2: {                             //  true exit
          pro = u3nc(u3m_love(why), u3_nul);
        } break;

        case 3: {                             //  failure; rebail w/trace
          u3_noun yod = u3m_love(u3t(why));

          u3m_bail
            (u3nt(3,
                  u3a_take(u3h(yod)),
                  u3kb_weld(u3t(yod), u3k(u3R->bug.tax))));
        } break;
      }
    }
  }
  /* Release the arguments.
  */
  {
    u3z(aga);
    u3z(agb);
  }

  /* Return the product.
  */
  return pro;
}

/* u3m_soft_run(): descend into virtualization context.
*/
u3_noun
u3m_soft_run(u3_noun gul,
             u3_funq fun_f,
             u3_noun aga,
             u3_noun agb)
{
  u3_noun   pro;
  u3_noun   why = 0;
  _cm_yards yar_u = _cm_yards_here();

  c3_t cash_t = !!(u3R->how.fag_w & u3a_flag_cash);

  /* Record the cap, and leap.
  */
  u3m_hate(1 << 18);

  /* Configure the new road.
  */

  {
    if ( (u3_nul == gul) || (u3R->how.fag_w & u3a_flag_cash) ) {
      u3R->ski.gul = u3_nul;
    }
    else {
      u3R->ski.gul = u3nc(gul, u3to(u3_road, u3R->par_p)->ski.gul);
    }
    u3R->pro.don = u3to(u3_road, u3R->par_p)->pro.don;
    u3R->pro.trace = u3to(u3_road, u3R->par_p)->pro.trace;
    u3R->bug.tax = 0;
    u3R->how.fag_w |= ( cash_t ) ? u3a_flag_cash : 0;
  }
  u3t_on(coy_o);

  /* Trap for exceptions.
  */
  if ( u3m_trap(why) ) {
    u3t_off(coy_o);
    pro = fun_f(aga, agb);

#ifdef U3_CPU_DEBUG
    if ( u3R->all.max_w > 1000000 ) {
      u3a_print_memory(stderr, "execute: run", u3R->all.max_w);
    }
#endif

    /* Today you can't run -g without memory debug, but you should be
     * able to.
    */
#ifdef U3_MEMORY_DEBUG
    if ( u3C.wag_h & u3o_debug_ram ) {
      u3m_grab(pro);
    }
#endif

    /* Produce success, on the old road.
    */
    pro = u3nc(0, u3m_love(pro));
  }
  else {
    u3t_init();

    //  what the failed computation took from the yards goes back
    //
    _cm_yards_back(yar_u);

    /* Produce - or fall again.
    */
    {
      u3_assert(_(u3du(why)));
      switch ( u3h(why) ) {
        default: u3_assert(0); return 0;

        case 0: {                             //  unusual: bail with success.
          pro = u3m_love(why);
        } break;

        case 1: {                             //  blocking request
          pro = u3m_love(why);
        } break;

        case 2: {                             //  true exit
          pro = u3m_love(why);
        } break;

        case 3: {                             //  failure; rebail w/trace
          u3_noun yod = u3m_love(u3t(why));

          u3m_bail
            (u3nt(3,
                  u3a_take(u3h(yod)),
                  u3kb_weld(u3t(yod), u3k(u3R->bug.tax))));
        } break;

        case 4: {                             //  meta-bail
          u3m_bail(u3m_love(u3t(why)));
        } break;
      }
    }
  }

  /* Release the arguments.
  */
  {
    u3z(gul);
    u3z(aga);
    u3z(agb);
  }

  /* Return the product.
  */
  return pro;
}

/* u3m_soft_esc(): namespace lookup.  Produces direct result.
*/
u3_noun
u3m_soft_esc(u3_noun ref, u3_noun sam)
{
  u3_noun   gul, pro;
  u3_noun   why = 0;
  _cm_yards yar_u = _cm_yards_here();

  /* Assert preconditions.
  */
  {
    gul = u3h(u3R->ski.gul);
  }

  /* Record the cap, and leap.
  */
  u3m_hate(1 << 18);

  /* Configure the new road.
  */
  {
    u3R->ski.gul = u3t(u3to(u3_road, u3R->par_p)->ski.gul);
    u3R->pro.don = u3to(u3_road, u3R->par_p)->pro.don;
    u3R->pro.trace = u3to(u3_road, u3R->par_p)->pro.trace;
    u3R->bug.tax = 0;
  }

  /* Trap for exceptions.
  */
  if ( u3m_trap(why) ) {
    pro = u3n_slam_on(gul, u3nc(ref, sam));

    /* Fall back to the old road, leaving temporary memory intact.
    */
    pro = u3m_love(pro);
  }
  else {
    u3t_init();

    //  what the failed computation took from the yards goes back
    //
    _cm_yards_back(yar_u);

    /* Push the error back up to the calling context - not the run we
    ** are in, but the caller of the run, matching pure nock semantics.
    */
    u3m_bail(u3nc(4, u3m_love(why)));
  }

  /* Release the sample.  Note that we used it above, but in a junior
  ** road, so its refcount is intact.
  */
  u3z(ref);
  u3z(sam);

  /* Return the product.
  */
  return pro;
}

void
u3m_mark_mute(void)
{
  u3m_quac** arr_u = u3m_mark();
  for (c3_w i_w = 0; arr_u[i_w]; i_w++) {
    u3a_quac_free(arr_u[i_w]);
  }
  c3_free(arr_u);
}

/* _cm_vgrab(): garbage-collect the world, plus extra roots; [qui_t] to
**              log no totals of leaks and repairs.
*/
static void
_cm_vgrab(u3_noun* som, c3_z len_z, c3_t qui_t)
{
  // u3h_free(u3R->cax.har_p);
  // u3R->cax.har_p = u3h_new();

  u3a_mark_init();
  for (c3_z i_z = 0; i_z < len_z; i_z++) {
    u3a_mark_noun(som[i_z]);
  }

  u3m_mark_mute();
  if ( qui_t ) {
    u3a_sweep_quiet();
  }
  else {
    u3a_sweep();
  }
}

/* u3m_vgrab_check(): if u3o_check_corrupt is set, garbage-collect the
**                    world plus extra roots counting references, then
**                    clear it.
*/
void
u3m_vgrab_check(u3_noun* som, c3_z len_z)
{
  if ( u3C.wag_h & u3o_check_corrupt ) {
    c3_h wag_h = u3C.wag_h;
    c3_d  ms_d = u3e_measure_ms();

    //  counting references, the sweep rewrites each box's count, so it
    //  repairs counts left too high as well as freeing leaks. both are
    //  expected after the interruptions that ask for this grab, so it
    //  logs neither (but see u3a_sweep_leaked())
    //
    u3C.wag_h |= u3o_debug_ram;
    _cm_vgrab(som, len_z, 1);
    u3C.wag_h = wag_h & ~u3o_check_corrupt;

    u3e_Meter.ccg_d++;
    u3e_Meter.ccm_d += u3e_measure_ms() - ms_d;
    u3e_Meter.ccl_d += u3a_sweep_leaked();
  }
}

/* u3m_vgrab(): garbage-collect the world, plus extra roots.
*/
void
u3m_vgrab(u3_noun* som, c3_z len_z)
{
  _cm_vgrab(som, len_z, 0);
}

/* u3m_soft(): top-level wrapper.
**
** Produces [0 product] or [%error (list tank)], top last.
*/
u3_noun
u3m_soft(c3_w    mil_w,
         u3_funk fun_f,
         u3_noun   arg)
{
  return u3m_soft_with(mil_w, fun_f, arg, 0);
}

/* u3m_soft_with(): u3m_soft(), running [hom_f] (if any) on success, back
**                  on the home road, after the event's road falls and
**                  before its product and caches are taken.
*/
u3_noun
u3m_soft_with(c3_w    mil_w,
              u3_funk fun_f,
              u3_noun   arg,
              void    (*hom_f)(void))
{
  u3_noun why;

  why = u3m_soft_top(mil_w, (1 << 20), fun_f, arg, hom_f);   // 4M pad

  if ( 0 == u3h(why) ) {
    return why;
  }
  else {
    u3_noun tax, cod, pro;

    switch ( u3h(why) ) {
      case 2: {
        cod = c3__exit;
        tax = u3t(why);
      } break;

      case 3: {
        cod = u3h(u3t(why));
        tax = u3t(u3t(why));
      } break;

      //  don't use .^ at the top level!
      //
      default: {
        u3m_p("invalid mot", u3h(why));
        u3_assert(0);
      }
    }

    //  don't call +mook if we have no kernel
    //
    //    This is required to soft the boot sequence.
    //
    if ( 0 == u3A->roc ) {
      while ( u3_nul != tax ) {
        u3_noun dat, mot, val;
        u3x_cell(tax, &dat, &tax);

        if ( c3y == u3r_cell(dat, &mot, &val) ) {
          if ( c3__spot == mot ) {
            u3m_p("tax", val);
          }
          else if (  (c3__mean == mot)
                  && (c3y == u3a_is_atom(val)) )
          {
            u3m_p("men", val);
          }
          else {
            u3m_p("mot", mot);
          }
        }
      }

      pro = u3nc(u3k(cod), u3_nul);
    }
    //  %evil leaves no trace
    //
    else if ( c3__evil == cod ) {
      pro = u3nc(u3k(cod), u3_nul);
    }
    //  render the trace in an inner road: +mook is assumed correct
    //
    else {
      u3_noun mok = u3m_soft_slam(u3v_wish("mook"), u3nc(2, u3k(tax)));
      pro = u3nc(u3k(cod), u3k(u3t(mok)));
      u3z(mok);
    }

    u3z(why);
    return pro;
  }
}

/* _cm_is_tas(): yes iff som (RETAIN) is @tas.
*/
static c3_o
_cm_is_tas(u3_atom som, c3_w len_w)
{
  c3_w i_w;

  for ( i_w = 0; i_w < len_w; i_w++ ) {
    c3_c c_c = u3r_byte(i_w, som);

    if ( islower(c_c) ||
        (isdigit(c_c) && (0 != i_w) && ((len_w - 1) != i_w))
        || '-' == c_c )
    {
      continue;
    }
    return c3n;
  }
  return c3y;
}

/* _cm_is_ta(): yes iff som (RETAIN) is @ta.
*/
static c3_o
_cm_is_ta(u3_noun som, c3_w len_w)
{
  c3_w i_w;

  for ( i_w = 0; i_w < len_w; i_w++ ) {
    c3_c c_c = u3r_byte(i_w, som);

    if ( (c_c < 32) || (c_c > 127) ) {
      return c3n;
    }
  }
  return c3y;
}

/* _cm_hex(): hex byte.
*/
c3_y _cm_hex(c3_y c_y)
{
  if ( c_y < 10 )
    return '0' + c_y;
  else return 'a' + (c_y - 10);
}

/* _cm_in_pretty: measure/cut prettyprint.
*/
static c3_w
_cm_in_pretty(u3_noun som, c3_o sel_o, c3_c* str_c)
{
  if ( _(u3du(som)) ) {
    c3_w sel_w, one_w, two_w;

    sel_w = 0;
    if ( _(sel_o) ) {
      if ( str_c ) { *(str_c++) = '['; }
      sel_w += 1;
    }

    one_w = _cm_in_pretty(u3h(som), c3y, str_c);
    if ( str_c ) {
      str_c += one_w;
      *(str_c++) = ' ';
    }
    two_w = _cm_in_pretty(u3t(som), c3n, str_c);
    if ( str_c ) { str_c += two_w; }

    if ( _(sel_o) ) {
      if ( str_c ) { *(str_c++) = ']'; }
      sel_w += 1;
    }
    return one_w + two_w + 1 + sel_w;
  }
  else {
    if ( som < 65536 ) {
      c3_c buf_c[6];
      c3_w len_w;

      snprintf(buf_c, 6, "%"PRIc3_w"", som);
      len_w = strlen(buf_c);

      if ( str_c ) { strcpy(str_c, buf_c); str_c += len_w; }
      return len_w;
    }
    else {
      c3_w len_w = u3r_met(3, som);

      if ( _(_cm_is_tas(som, len_w)) ) {
        if ( str_c ) {
          *(str_c++) = '%';
          u3r_bytes(0, len_w, (c3_y *)str_c, som);
          str_c += len_w;
        }
        return len_w + 1;
      }
      else if ( _(_cm_is_ta(som, len_w)) ) {
        if ( str_c ) {
          *(str_c++) = '\'';
          u3r_bytes(0, len_w, (c3_y *)str_c, som);
          str_c += len_w;
          *(str_c++) = '\'';
        }
        return len_w + 2;
      }
      else {
        c3_c *buf_c = c3_malloc(2 + (2 * len_w) + 1);
        c3_w i_w = 0;
        c3_w a_w = 0;

        buf_c[a_w++] = '0';
        buf_c[a_w++] = 'x';

        for ( i_w = 0; i_w < len_w; i_w++ ) {
          c3_y c_y = u3r_byte(len_w - (i_w + 1), som);

          if ( (i_w == 0) && (c_y <= 0xf) ) {
            buf_c[a_w++] = _cm_hex(c_y);
          } else {
            buf_c[a_w++] = _cm_hex(c_y >> 4);
            buf_c[a_w++] = _cm_hex(c_y & 0xf);
          }
        }
        buf_c[a_w] = 0;
        len_w = a_w;

        if ( str_c ) { strcpy(str_c, buf_c); str_c += len_w; }

        c3_free(buf_c);
        return len_w;
      }
    }
  }
}

/* u3m_pretty(): dumb prettyprint to string.
*/
c3_c*
u3m_pretty(u3_noun som)
{
  c3_w len_w = _cm_in_pretty(som, c3y, 0);
  c3_c* pre_c = c3_malloc(len_w + 1);

  _cm_in_pretty(som, c3y, pre_c);
  pre_c[len_w] = 0;
  return pre_c;
}

/* u3m_pretty_road(): dumb prettyprint to string. Road allocation
*/
c3_c*
u3m_pretty_road(u3_noun som)
{
  c3_w len_w = _cm_in_pretty(som, c3y, 0);
  c3_c* pre_c = u3a_malloc(len_w + 1);

  _cm_in_pretty(som, c3y, pre_c);
  pre_c[len_w] = 0;
  return pre_c;
}

/*  _cm_in_pretty_path: measure/cut prettyprint.
 *
 *  Modeled after _cm_in_pretty(), the backend to u3m_p(), but with the
 *  assumption that we're always displaying a path.
 */
static c3_w
_cm_in_pretty_path(u3_noun som, c3_c* str_c)
{
  if ( _(u3du(som)) ) {
    c3_w sel_w, one_w, two_w;
    if ( str_c ) {
      *(str_c++) = '/';
    }
    sel_w = 1;

    one_w = _cm_in_pretty_path(u3h(som), str_c);
    if ( str_c ) {
      str_c += one_w;
    }

    two_w = _cm_in_pretty_path(u3t(som), str_c);
    if ( str_c ) {
      str_c += two_w;
    }

    return sel_w + one_w + two_w;
  }
  else {
    c3_w len_w = u3r_met(3, som);
    if ( str_c && len_w ) {
      u3r_bytes(0, len_w, (c3_y *)str_c, som);
      str_c += len_w;
    }
    return len_w;
  }
}

/* u3m_pretty_path(): prettyprint a path to string.
*/
c3_c*
u3m_pretty_path(u3_noun som)
{
  c3_w len_w = _cm_in_pretty_path(som, NULL);
  c3_c* pre_c = c3_malloc(len_w + 1);

  _cm_in_pretty_path(som, pre_c);
  pre_c[len_w] = 0;
  return pre_c;
}

/* u3m_p(): dumb print with caption.
*/
void
u3m_p(const c3_c* cap_c, u3_noun som)
{
  c3_c* pre_c = u3m_pretty(som);

  u3l_log("%s: %s", cap_c, pre_c);
  c3_free(pre_c);
}

/* u3m_tape(): dump a tape to stdout.
*/
void
u3m_tape(u3_noun tep)
{
  u3_noun tap = tep;

  while ( u3_nul != tap ) {
    c3_c car_c;

    if ( u3h(tap) >= 127 ) {
      car_c = '?';
    } else car_c = u3h(tap);

    putc(car_c, stdout);
    tap = u3t(tap);
  }
  u3z(tep);
}

/* u3m_wall(): dump a wall to stdout.
*/
void
u3m_wall(u3_noun wol)
{
  u3_noun wal = wol;

  while ( u3_nul != wal ) {
    u3m_tape(u3k(u3h(wal)));

    putc(13, stdout);
    putc(10, stdout);

    wal = u3t(wal);
  }
  u3z(wol);
}

/* _cm_limits(): set up global modes and limits.
*/
static void
_cm_limits(void)
{
#ifndef U3_OS_windows
  struct rlimit rlm;

  //  Moar stack.
  //
  {
    u3_assert( 0 == getrlimit(RLIMIT_STACK, &rlm) );

    rlm.rlim_cur = c3_min(rlm.rlim_max, (65536 << 10));

    if ( 0 != setrlimit(RLIMIT_STACK, &rlm) ) {
      u3l_log("boot: stack size: %s", strerror(errno));
      exit(1);
    }
  }

  //  Moar filez.
  //
  {
    getrlimit(RLIMIT_NOFILE, &rlm);

  #ifdef U3_OS_osx
    rlm.rlim_cur = c3_min(OPEN_MAX, rlm.rlim_max);
  #else
    rlm.rlim_cur = rlm.rlim_max;
  #endif

    //  no exit, not a critical limit
    //
    if ( 0 != setrlimit(RLIMIT_NOFILE, &rlm) ) {
      u3l_log("boot: open file limit: %s", strerror(errno));
    }
  }

  // Moar core.
  //
# ifndef ASAN_ENABLED
  {
    getrlimit(RLIMIT_CORE, &rlm);
    rlm.rlim_cur = RLIM_INFINITY;

    //  no exit, not a critical limit
    //
    if ( 0 != setrlimit(RLIMIT_CORE, &rlm) ) {
      u3l_log("boot: core limit: %s", strerror(errno));
    }
  }
# endif
#endif
}

/* u3m_fault(): handle a memory event with libsigsegv protocol.
 */
c3_i
u3m_fault(void* adr_v, c3_i ser_i)
{
  c3_w*   adr_w = (c3_w*)adr_v;
  u3_post low_p, hig_p;

  //  let the stack overflow handler run.
  //
  if ( 0 == ser_i ) {
    return 0;
  }
  //  this could be avoided by registering the loom bounds in libsigsegv
  //
  if ( (adr_w < u3_Loom) || (adr_w >= (u3_Loom + u3C.wor_i)) ) {
    fprintf(stderr, "loom: external fault: %p (%p : %p)\r\n\r\n",
            (void *)adr_w, (void *)u3_Loom, (void *)(u3_Loom + u3C.wor_i));
    u3m_stacktrace();
    u3_assert(0);
    return 0;
  }

#ifdef U3_OS_windows
  //  a sparse loom faults on the first touch of a page. resolve that
  //  before u3m_water(), which reads the road -- the road lives in the
  //  loom and may itself be untouched -- and before u3e_fault(), which
  //  cannot tell a first touch of page 0 from a guard page that has yet
  //  to be posted.
  //
  //  NB: the bounds check above comes first, so a fault outside the live
  //  loom is fatal (including one in a stale loom held for a migration),
  //  which sits at its own base. this is safe only because
  //  u3_wnd_loom_hold() commits the whole image extent up front; what
  //  stays reserved is the gap above it, which nothing reads. a read into
  //  that gap aborts rather than committing. moving this block ahead of
  //  the bounds check would make it self-healing again.
  //
  {
    size_t pag_i = (size_t)1 << (u3a_page + u3a_word_bytes_shift);
    void*  pag_v = (void *)((uintptr_t)adr_w & ~(uintptr_t)(pag_i - 1));

    if ( c3y == u3_wnd_loom_fault(pag_v, pag_i) ) {
      return 1;
    }
  }
#endif

  u3m_water(&low_p, &hig_p);

  switch ( u3e_fault(low_p, hig_p, u3a_outa(adr_w)) ) {
    //  page tracking invariants violated, fatal
    //
    case u3e_flaw_sham: {
      u3_assert(0);
      return 0;
    }

    //  virtual memory failure (protections)
    //
    //    XX s/b recoverable, need to u3m_signal() a new mote
    //
    case u3e_flaw_base: {
      u3_assert(0);
      return 0;
    }

    //  loom limits exceeded, recoverable
    //
    case u3e_flaw_meme: {
      u3m_signal(c3__meme); // doesn't return
      return 1;
    }

    case u3e_flaw_good: return 1;
  }

  u3_assert(!"unpossible");
}

/* u3m_foul(): dirty all pages and disable tracking.
*/
void
u3m_foul(void)
{
  if ( c3n == u3e_yolo() ) {
    return;
  }

  u3e_foul();
}

/* u3m_save(): update the checkpoint.
*/
void
u3m_save(void)
{
  u3_post low_p, hig_p;
  u3m_water(&low_p, &hig_p);

  u3a_wait();

  u3_assert(u3R == &u3H->rod_u);

  //  remember the hashcons set's size, to size its rebuild
  //
  u3m_sole_hint();

  {
    c3_y pha_y = u3e_Phase;
    u3e_Phase = u3e_pha_save;
    u3e_save(low_p, hig_p);
    u3a_dash();
    u3e_Phase = pha_y;
  }
}

/* u3m_toss(): discard ephemeral memory.
*/
void
u3m_toss(void)
{
  u3_post low_p, hig_p;
  u3m_water(&low_p, &hig_p);

  if (  ((low_p + u3C.tos_w) < u3C.wor_i)
     && (hig_p > u3C.tos_w) )
  {
    low_p += u3C.tos_w;
    hig_p -= u3C.tos_w;

    if ( low_p < hig_p ) {
      u3e_toss(low_p, hig_p);
    }
  }
}

/* u3m_ward(): tend the guardpage.
*/
void
u3m_ward(void)
{
  u3_post low_p, hig_p;
  u3m_water(&low_p, &hig_p);

#if 1  // XX redundant
  {
    c3_w low_w, hig_w;

    if ( c3y == u3a_is_north(u3R) ) {
      low_w = u3R->hat_p;
      hig_w = u3R->cap_p;
    }
    else {
      low_w = u3R->cap_p;
      hig_w = u3R->hat_p;
    }

    if (  (low_w > (u3P.gar_w << u3a_page))
       || (hig_w < (u3P.gar_w << u3a_page)) )
    {
      u3_assert(  ((low_p >> u3a_page) >= u3P.gar_w)
               || ((hig_p >> u3a_page) <= u3P.gar_w) );
    }
  }
#endif

  u3e_ward(low_p, hig_p);
}

/* _cm_signals(): set up interrupts, etc.
*/
static void
_cm_signals(void)
{
#ifndef U3_OS_windows
  if ( 0 != sigsegv_install_handler(u3m_fault) ) {
    u3l_log("boot: sigsegv install failed");
    exit(1);
  }

# if defined(U3_OS_PROF)
  //  Block SIGPROF, so that if/when we reactivate it on the
  //  main thread for profiling, we won't get hits in parallel
  //  on other threads.
  if ( u3C.wag_h & u3o_debug_cpu ) {
    sigset_t set;

    sigemptyset(&set);
    sigaddset(&set, SIGPROF);

    if ( 0 != pthread_sigmask(SIG_BLOCK, &set, NULL) ) {
      u3l_log("boot: thread mask SIGPROF: %s", strerror(errno));
      exit(1);
    }
  }
#endif
#else
  if (0 == AddVectoredExceptionHandler(1, _windows_exception_filter)) {
    u3l_log("boot: vectored exception handler install failed");
    exit(1);
  }
#endif
}

extern void u3je_secp_init(void);

/* _cm_crypto(): initialize openssl and crypto jets.
*/
static void
_cm_crypto(void)
{
  u3je_secp_init();
}

/* _cm_free2(): gmp-shaped free.
*/
static void
_cm_free2(void* tox_v, size_t siz_i)
{
  u3a_free(tox_v);
}

/* u3m_init(): start the environment.
*/
void
u3m_init(size_t len_i)
{
  _cm_limits();
  _cm_signals();
  _cm_crypto();

  u3a_init_once();

  //  make sure GMP uses our malloc.
  //
  mp_set_memory_functions(u3a_malloc, u3a_realloc, _cm_free2);

  //  make sure that [len_i] is a fully-addressible non-zero power of two.
  //
  if (  !len_i
     || (len_i & (len_i - 1))
     || (len_i < (1 << (u3a_page + u3a_word_bytes_shift)))
     || (len_i > u3a_bytes) )
  {
    u3l_log("loom: bad size: %zu", len_i);
    exit(1);
  }

  // map at fixed address.
  //
  {
    void* map_v;

#ifdef U3_OS_windows
    //  the loom is reserved as a placeholder, which makes it sparse (pages
    //  cost commit charge only once touched) and lets the image be mapped
    //  over its bottom for demand paging. if --no-demand is on, degrade to
    //  blitting and charging the whole loom to commit up front
    //
    if ( c3n == u3_wnd_loom_init((void *)u3_Loom, len_i) ) {
      if ( !(u3C.wag_h & u3o_no_demand) ) {
        u3l_log("loom: demand paging disabled");
        u3C.wag_h |= u3o_no_demand;
      }

      map_v = mmap((void *)u3_Loom,
                   len_i,
                   (PROT_READ | PROT_WRITE),
                   (MAP_ANON | MAP_FIXED | MAP_PRIVATE),
                   -1, 0);
    }
    else {
      map_v = (void *)u3_Loom;
    }
#else
    map_v = mmap((void *)u3_Loom,
                 len_i,
                 (PROT_READ | PROT_WRITE),
                 (MAP_ANON | MAP_FIXED | MAP_PRIVATE),
                 -1, 0);
#endif

    if ( -1 == (c3_ps)map_v ) {
      map_v = mmap((void *)0,
                   len_i,
                   (PROT_READ | PROT_WRITE),
                   (MAP_ANON | MAP_PRIVATE),
                   -1, 0);

      u3l_log("boot: mapping %zuMB failed", len_i >> 20);
#ifdef U3_OS_windows
      //  windows does not overcommit; the loom is charged in full up front
      //
      u3l_log("the whole loom must fit in RAM plus the paging file:"
              " boot with a smaller --loom, or grow the paging file");
#else
      u3l_log("see https://docs.urbit.org/user-manual/running/cloud-hosting"
              " for adding swap space");
#endif
      if ( -1 != (c3_ps)map_v ) {
        u3l_log("if porting to a new platform, try U3_OS_LoomBase %p",
                map_v);
      }
      exit(1);
    }

    u3C.wor_i = len_i >> u3a_word_bytes_shift;
    u3l_log("loom: mapped %zuMB", len_i >> 20);
  }

  //  the yards are sized from the loom
  //
  u3m_yard_size(0, 0);
}

extern void u3je_secp_stop(void);

/* u3m_stop(): graceful shutdown cleanup.
*/
void
u3m_stop(void)
{
  u3t_sstack_exit();

  u3e_stop();
  u3je_secp_stop();
}

/* u3m_pier(): make a pier.
*/
c3_c*
u3m_pier(c3_c* dir_c)
{
  c3_c ful_c[8193];

  u3C.dir_c = dir_c;

  snprintf(ful_c, 8192, "%s", dir_c);
  if ( c3_mkdir(ful_c, 0700) ) {
    if ( EEXIST != errno ) {
      fprintf(stderr, "loom: pier create: %s\r\n", strerror(errno));
      exit(1);
    }
  }

  snprintf(ful_c, 8192, "%s/.urb", dir_c);
  if ( c3_mkdir(ful_c, 0700) ) {
    if ( EEXIST != errno ) {
      fprintf(stderr, "loom: .urb create: %s\r\n", strerror(errno));
      exit(1);
    }
  }

  snprintf(ful_c, 8192, "%s/.urb/chk", dir_c);
  if ( c3_mkdir(ful_c, 0700) ) {
    if ( EEXIST != errno ) {
      fprintf(stderr, "loom: .urb/chk create: %s\r\n", strerror(errno));
      exit(1);
    }
  }

  return strdup(dir_c);
}

/* u3m_boot(): start the u3 system. return next event, starting from 1.
*/
c3_d
u3m_boot(c3_c* dir_c, size_t len_i)
{
  c3_o nuu_o;

  u3C.dir_c = dir_c;

  /* Activate the loom.
  */
  u3m_init(len_i);

  /* Activate the storage system.
  */
  nuu_o = u3e_live(c3n, u3m_pier(dir_c));

  /* Activate tracing.
  */
  u3C.slog_f = 0;
  u3C.slog_text_f = 0;
  u3C.sign_hold_f = 0;
  u3C.sign_move_f = 0;
  u3t_init();

  /* Construct or activate the allocator.
  */
  u3m_pave(nuu_o);

  /* GC immediately if requested
  */
  if ( (c3n == nuu_o) && (u3C.wag_h & u3o_check_corrupt) ) {
    u3l_log("boot: gc requested");
    u3m_grab_check(u3_none);
    if ( u3a_sweep_leaked() ) {
      u3a_print_memory(stderr, "boot: gc: leaked", u3a_sweep_leaked());
    }
    u3l_log("boot: gc complete");
  }

  /* Rebuild the home-road hashcons set.
  */
  if ( c3n == nuu_o ) {
    u3m_sole_ream();
  }

  /* Initialize the jet system.
  */
  {
    c3_w len_w = u3j_boot(nuu_o);
    u3l_log("boot: installed %"PRIc3_w" jets", len_w);
  }

  /* Reactivate jets on old kernel.
  */
  if ( c3n == nuu_o ) {
    u3j_ream();
    u3n_ream();
    return u3A->eve_d;
  }
  else {
  /* Basic initialization.
  */
    memset(u3A, 0, sizeof(*u3A));
    return 0;
  }
}

/* u3m_boot_lite(): start without checkpointing.
*/
c3_d
u3m_boot_lite(size_t len_i)
{
  /* Activate the loom.
  */
  u3m_init(len_i);

  /* Activate tracing.
  */
  u3C.slog_f = 0;
  u3C.slog_text_f = 0;
  u3C.sign_hold_f = 0;
  u3C.sign_move_f = 0;
  u3t_init();

  /* Construct or activate the allocator.
  */
  u3m_pave(c3y);

  /* Place the guard page.
  */
  u3e_init();

  /* Initialize the jet system.
  */
  u3j_boot(c3y);

  /* Basic initialization.
  */
  memset(u3A, 0, sizeof(*u3A));
  return 0;
}

/* u3m_reclaim: clear persistent caches to reclaim memory.
*/
void
u3m_reclaim(void)
{
  c3_y pha_y = u3e_Phase;

  u3e_Meter.rec_d++;
  u3e_Meter.rcb_d += u3h_wyt(u3R->byc.har_p);
  u3e_Meter.rch_d += u3h_wyt(u3R->jed.han_p);

  u3e_Phase = u3e_pha_rec_wish;
  u3v_reclaim();
  u3e_Phase = u3e_pha_rec_han;
  u3j_reclaim();
  u3e_Phase = u3e_pha_rec_byc;
  u3n_reclaim();
  u3a_reclaim();   //  tags its own phases
  u3e_Phase = pha_y;
}

/* _cm_pack_rewrite(): trace through arena, rewriting pointers.
*/
static void
_cm_pack_rewrite(void)
{
  //  XX fix u3a_rewrite* to support south roads
  //
  u3_assert( &(u3H->rod_u) == u3R );

  //  NB: these implementations must be kept in sync with u3m_reclaim();
  //  anything not reclaimed must be rewritable
  //
  u3v_rewrite_compact();
  u3j_rewrite_compact();
  u3n_rewrite_compact();
  u3a_rewrite_compact();
}

/* _cm_pack_step(): add the time since [now_d] to a pack step's.
*/
static void
_cm_pack_step(c3_w i_w, c3_d* now_d)
{
  c3_d nex_d = u3e_measure_us();

  u3e_Toil.pak_d[i_w] += nex_d - *now_d;
  *now_d = nex_d;
}

/* u3m_pack: compact (defragment) memory, returns u3a_open delta.
*/
c3_w
u3m_pack(void)
{
  c3_w pre_w = u3a_open(u3R);
  c3_y pha_y = u3e_Phase;
  c3_d now_d = u3e_measure_us();

  u3e_Phase = u3e_pha_pack;

  if ( !u3e_Toil.pre_w ) {
    u3e_Toil.pre_w = u3R->hep.len_w;
  }

  //  reclaim first, to free space, and discard anything we can't/don't rewrite
  //
  u3m_reclaim();
  _cm_pack_step(0, &now_d);

  //  sweep the heap, finding and saving new locations
  //
  u3a_pack_seek(u3R);
  _cm_pack_step(1, &now_d);

  //  trace roots, rewriting inner pointers
  //
  _cm_pack_rewrite();
  _cm_pack_step(2, &now_d);

  //  sweep the heap, relocating objects to their new locations
  //
  u3a_pack_move(u3R);
  _cm_pack_step(3, &now_d);

  //  the home-road hashcons set refers to old locations
  //
  u3m_sole_ream();
  _cm_pack_step(4, &now_d);

  u3e_Phase = pha_y;
  return (u3a_open(u3R) - pre_w);
}

/* Time functions */

/* u3m_time_sec_in(): urbit seconds from unix time.
**
** Adjust for future leap secs!
*/
c3_d
u3m_time_sec_in(c3_w unx_w)
{
  return 0x8000000cce9e0d80ULL + (c3_d)unx_w;
}

/* u3m_time_sec_out(): unix time from urbit seconds.
**
** Adjust for future leap secs!
*/
c3_w
u3m_time_sec_out(c3_d urs_d)
{
  c3_d adj_d = (urs_d - 0x8000000cce9e0d80ULL);

#ifndef VERE64
  if ( adj_d > c3_h_max ) {
    fprintf(stderr, "agh! it's 2106! and no one's fixed this shite!\r\n");
    exit(1);
  }
#endif
  return (c3_w)adj_d;
}

/* u3m_time_fsc_in(): urbit fracto-seconds from unix microseconds.
*/
c3_d
u3m_time_fsc_in(c3_w usc_w)
{
  c3_d usc_d = usc_w;

  return ((usc_d * 65536ULL) / 1000000ULL) << 48ULL;
}

/* u3m_time_fsc_out: unix microseconds from urbit fracto-seconds.
*/
c3_w
u3m_time_fsc_out(c3_d ufc_d)
{
  return (c3_w) (((ufc_d >> 48ULL) * 1000000ULL) / 65536ULL);
}

/* u3m_time_msc_out: unix microseconds from urbit fracto-seconds.
*/
c3_w
u3m_time_msc_out(c3_d ufc_d)
{
  return (c3_w) (((ufc_d >> 48ULL) * 1000ULL) / 65536ULL);
}

/* u3m_time_in_tv(): urbit time from struct timeval.
*/
u3_atom
u3m_time_in_tv(struct timeval* tim_tv)
{
  c3_w unx_w = tim_tv->tv_sec;   //  XX truncation in 2106 A.D.
  c3_w usc_w = tim_tv->tv_usec;
  c3_d cub_d[2];

  cub_d[0] = u3m_time_fsc_in(usc_w);
  cub_d[1] = u3m_time_sec_in(unx_w);

  return u3i_chubs(2, cub_d);
}

/* u3m_time_out_tv(): struct timeval from urbit time.
*/
void
u3m_time_out_tv(struct timeval* tim_tv, u3_noun now)
{
  c3_d ufc_d = u3r_chub(0, now);
  c3_d urs_d = u3r_chub(1, now);

  tim_tv->tv_sec = u3m_time_sec_out(urs_d);
  tim_tv->tv_usec = u3m_time_fsc_out(ufc_d);

  u3z(now);
}

/* u3m_time_in_ts(): urbit time from struct timespec.
*/
u3_atom
u3m_time_in_ts(struct timespec* tim_ts)
{
  struct timeval tim_tv;

  tim_tv.tv_sec = tim_ts->tv_sec;
  tim_tv.tv_usec = (tim_ts->tv_nsec / 1000);

  return u3m_time_in_tv(&tim_tv);
}

#if defined(U3_OS_linux) || defined(U3_OS_windows)
/* u3m_time_t_in_ts(): urbit time from time_t.
*/
u3_atom
u3m_time_t_in_ts(time_t tim)
{
  struct timeval tim_tv;

  tim_tv.tv_sec = tim;
  tim_tv.tv_usec = 0;

  return u3m_time_in_tv(&tim_tv);
}
#endif /* defined(U3_OS_linux) */

/* u3m_time_out_ts(): struct timespec from urbit time.
*/
void
u3m_time_out_ts(struct timespec* tim_ts, u3_noun now)
{
  struct timeval tim_tv;

  u3m_time_out_tv(&tim_tv, now);

  tim_ts->tv_sec = tim_tv.tv_sec;
  tim_ts->tv_nsec = (tim_tv.tv_usec * 1000);
}

/* u3m_time_out_it(): struct itimerval from urbit time gap.
** returns true if it_value is set to non-zero values, false otherwise
*/
c3_t
u3m_time_out_it(struct itimerval* tim_it, u3_noun gap)
{
  struct timeval tim_tv;
  c3_d ufc_d = u3r_chub(0, gap);
  c3_d urs_d = u3r_chub(1, gap);
  tim_it->it_value.tv_sec  = urs_d;
  tim_it->it_value.tv_usec = u3m_time_fsc_out(ufc_d);
  u3z(gap);
  return tim_it->it_value.tv_sec || tim_it->it_value.tv_usec;
}

/* u3m_time_gap_ms(): (wen - now) in ms.
*/
c3_d
u3m_time_gap_ms(u3_noun now, u3_noun wen)
{
  if ( c3n == u3ka_gth(u3k(wen), u3k(now)) ) {
    u3z(wen); u3z(now);
    return 0ULL;
  }
  else {
    u3_noun dif   = u3ka_sub(wen, now);
    c3_d    fsc_d = u3r_chub(0, dif);
    c3_d    sec_d = u3r_chub(1, dif);

    u3z(dif);
    return (sec_d * 1000ULL) + u3m_time_msc_out(fsc_d);
  }
}

/* u3m_time_gap_double(): (wen - now) in libev resolution.
*/
double
u3m_time_gap_double(u3_noun now, u3_noun wen)
{
  mpz_t now_mp, wen_mp, dif_mp;
  double sec_g = (((double)(1ULL << 32ULL)) * ((double)(1ULL << 32ULL)));
  double gap_g, dif_g;

  u3r_mp(now_mp, now);
  u3r_mp(wen_mp, wen);
  mpz_init(dif_mp);
  mpz_sub(dif_mp, wen_mp, now_mp);

  u3z(now);
  u3z(wen);

  dif_g = mpz_get_d(dif_mp) / sec_g;
  gap_g = (dif_g > 0.0) ? dif_g : 0.0;
  mpz_clear(dif_mp); mpz_clear(wen_mp); mpz_clear(now_mp);

  return gap_g;
}

/* u3m_time_gap_in_mil(): urbit time gap from milliseconds
*/
u3_atom
u3m_time_gap_in_mil(c3_w mil_w)
{
  c3_d sec_d = mil_w / 1000;
  c3_d usc_d = 1000 * (mil_w % 1000);
  c3_d cub_d[2];

  cub_d[0] = u3m_time_fsc_in(usc_d);
  cub_d[1] = sec_d;
  return u3i_chubs(2, cub_d);
}

/*  Hash-consing.
**
**    Each inner road keeps an on-loom set (u3R->dup_p, a u3h table that
**    holds references), discarded with the road. The home road keeps
**    an off-loom set that holds no references: membership is marked in
**    an off-loom bitmap (u3a_Sole_w), and a member is removed when it
**    is freed (u3m_sole_lose(), from u3a_lose()). It is rebuilt from
**    persistent tables at startup, after compaction, and after a sweep
**    that freed leaks.
**
**    Members are canonical, and the children of a member cell are
**    members, so a cell is looked up by its mug and child pointers once
**    its children are canonical (see canon.h). Canonicalizing therefore
**    works bottom-up.
*/
#include "canon.h"
#include "soletab.h"

static struct {
  c3_t         ini_t;  //  initialized
  c3_w         len_w;  //  bitmap length, in words
  _cs_tab      vat_u;  //  member atoms
  _cs_tab      cel_u;  //  member cells
  //  measurement (U3_MEASURE) only
  //
  c3_t         reb_t;     //  rebuilding
  c3_y         pat_y;     //  probing path: 0 none, then as hcp_d[]
  c3_y         cls_y;     //  origin of members added now, as hch_d[]
  c3_w*        cls_w[2];  //  origin of each member, two bits, or 0
  c3_h*        pag_h;     //  table pages written this interval, or 0
} _cm_sole_u;

//  table pages tracked: the cell table's lines, as an on-loom copy
//  would lay them out, in 16KB pages
//
#define _CM_SOLE_PAGES  (1 << 20)

/* _cm_sole_idx(): bitmap index of indirect [som].
*/
static inline c3_w
_cm_sole_idx(u3_noun som)
{
  return u3a_to_off(som) >> u3a_sole_log;
}

static inline void
_cm_sole_set(u3_noun som)
{
  c3_w idx_w = _cm_sole_idx(som);
  u3a_Sole_w[idx_w / u3a_word_bits] |= ((c3_w)1 << (idx_w % u3a_word_bits));
}

static inline void
_cm_sole_clr(u3_noun som)
{
  c3_w idx_w = _cm_sole_idx(som);
  u3a_Sole_w[idx_w / u3a_word_bits] &= ~((c3_w)1 << (idx_w % u3a_word_bits));
}

/* _cm_sole_meas_on(): measuring (U3_MEASURE, as u3e_measure_init()).
*/
static c3_t
_cm_sole_meas_on(void)
{
  c3_c* env_c = getenv("U3_MEASURE");
  return env_c && *env_c && ('0' != *env_c);
}

/* _cm_sole_meas_cls(): record the origin of new member [som].
*/
static inline void
_cm_sole_meas_cls(u3_noun som)
{
  if ( _cm_sole_u.cls_w[0] ) {
    c3_w idx_w = _cm_sole_idx(som);
    c3_w wor_w = idx_w / u3a_word_bits;
    c3_w bit_w = (c3_w)1 << (idx_w % u3a_word_bits);
    c3_w i_w;

    for ( i_w = 0; i_w < 2; i_w++ ) {
      if ( (_cm_sole_u.cls_y >> i_w) & 1 ) {
        _cm_sole_u.cls_w[i_w][wor_w] |= bit_w;
      }
      else {
        _cm_sole_u.cls_w[i_w][wor_w] &= ~bit_w;
      }
    }
  }
}

/* _cm_sole_meas_hit(): count a probe for [som] that found [can].
*/
static inline void
_cm_sole_meas_hit(u3_noun som, u3_noun can)
{
  if ( _cm_sole_u.pat_y ) {
    u3e_Meter.hcp_d[_cm_sole_u.pat_y - 1]++;

    if ( (u3_none != can) && (can != som) ) {
      c3_y cls_y = 0;

      if ( _cm_sole_u.cls_w[0] ) {
        c3_w idx_w = _cm_sole_idx(can);
        c3_w wor_w = idx_w / u3a_word_bits;
        c3_w sif_w = idx_w % u3a_word_bits;

        cls_y = (1 & (_cm_sole_u.cls_w[0][wor_w] >> sif_w))
              | ((1 & (_cm_sole_u.cls_w[1][wor_w] >> sif_w)) << 1);
      }
      u3e_Meter.hch_d[cls_y]++;
    }
  }
}

/* _cm_sole_meas_off(): note a write to the cell table at byte [off_d].
*/
static inline void
_cm_sole_meas_off(c3_d off_d)
{
  if ( _cm_sole_u.pag_h && !_cm_sole_u.reb_t ) {
    c3_d pag_d = off_d >> 14;

    if ( pag_d < _CM_SOLE_PAGES ) {
      _cm_sole_u.pag_h[pag_d >> 5] |= (c3_h)1 << (pag_d & 31);
    }
  }
}

/* _cm_sole_meas_line(): note a write to cell bucket [buc_d].
*/
static inline void
_cm_sole_meas_line(c3_d buc_d)
{
  if ( ~0ULL != buc_d ) {
    _cm_sole_meas_off((buc_d / _CS_PER) * sizeof(_cs_line));
  }
}

/* comparisons: by value against [*ptr_v].
*/
static c3_t
_cm_cs_atom_eq(u3_noun key, void* ptr_v)
{
  return _canon_cmp_atoms(key, *(u3_noun*)ptr_v);
}

static c3_t
_cm_cs_cell_eq(u3_noun key, void* ptr_v)
{
  return _canon_cmp_cells(key, *(u3_noun*)ptr_v);
}

/* _cm_sole_init(): allocate the home-road set.
*/
static void
_cm_sole_init(void)
{
  if ( !_cm_sole_u.ini_t ) {
    c3_w bit_w = (c3_w)(u3C.wor_i >> u3a_sole_log);

    _cm_sole_u.len_w = (bit_w + u3a_word_bits - 1) / u3a_word_bits;
    u3a_Sole_w      = c3_calloc(sizeof(c3_w) * _cm_sole_u.len_w);

    _cs_init(&_cm_sole_u.vat_u, 0);
    _cs_init(&_cm_sole_u.cel_u, 1);

    if ( _cm_sole_meas_on() ) {
      _cm_sole_u.cls_w[0] = c3_calloc(sizeof(c3_w) * _cm_sole_u.len_w);
      _cm_sole_u.cls_w[1] = c3_calloc(sizeof(c3_w) * _cm_sole_u.len_w);
      _cm_sole_u.pag_h    = c3_calloc(_CM_SOLE_PAGES / 8);
    }

    _cm_sole_u.ini_t = 1;
  }
}

/* _cm_sole_clear(): empty the home-road set.
**
**   NB: members may be stale (moved or freed); their bits are cleared
**   by address, without dereferencing them.
*/
static void
_cm_sole_clear(void)
{
  if ( _cm_sole_u.ini_t ) {
    _cs_clear(&_cm_sole_u.vat_u, _cm_sole_clr);
    _cs_clear(&_cm_sole_u.cel_u, _cm_sole_clr);
  }
}

/* _cm_sole_get(): member of the home-road set equal to [som], or none.
**
**   [som] is indirect. a cell matches only if its children are
**   canonical. computes (and caches) the mug of [som].
*/
static u3_weak
_cm_sole_get(u3_noun som)
{
  u3_weak pro = u3_none;

  if ( _cm_sole_u.ini_t ) {
    //  the mug first: computing one can bail, and nothing may with
    //  signals held
    //
    c3_h mug_h = u3r_mug(som);

    u3m_hold();
    pro = ( c3y == u3a_is_atom(som) )
          ? _cs_get(&_cm_sole_u.vat_u, mug_h, _cm_cs_atom_eq, &som)
          : _cs_get(&_cm_sole_u.cel_u, mug_h, _cm_cs_cell_eq, &som);
    u3m_hold_done();
  }

  _cm_sole_meas_hit(som, pro);

  return pro;
}

/* _cm_sole_put(): insert home-road [som] into the home-road set,
**                 producing the member equal to it (not retained).
**
**   [som] is indirect, and if a cell, its children are canonical.
*/
static u3_noun
_cm_sole_put(u3_noun som)
{
  u3_noun can;

  _cm_sole_init();

  //  past the keys' reach, a noun can't be a member: find an equal one,
  //  or leave it as it is
  //
  if ( c3_unlikely(!_cs_reaches(som)) ) {
    u3_weak pro = _cm_sole_get(som);
    return ( u3_none == pro ) ? som : pro;
  }

  {
    c3_h mug_h = u3r_mug(som);   //  before the hold, as _cm_sole_get()
    c3_d pos_d;

    u3m_hold();

    if ( c3y == u3a_is_atom(som) ) {
      can = _cs_put(&_cm_sole_u.vat_u, som, mug_h, _cm_cs_atom_eq, &pos_d);
    }
    else {
      can = _cs_put(&_cm_sole_u.cel_u, som, mug_h, _cm_cs_cell_eq, &pos_d);
      _cm_sole_meas_line(pos_d);
    }

    //  the membership bit changes with the table, within the hold: a
    //  member without its bit would be freed without leaving the table
    //
    if ( can == som ) {
      _cm_sole_set(som);
    }
  }

  u3m_hold_done();

  //  no equal member, and no room among the members that share its mug
  //  (see _cs_fits()): it stays as it is, out of the set
  //
  if ( c3_unlikely(u3_none == can) ) {
    return som;
  }

  _cm_sole_meas_hit(som, can);

  if ( can == som ) {
    _cm_sole_meas_cls(som);
    u3e_Meter.hca_d++;
  }

  return can;
}

/* lookup by value: a cell of mug [mug_h] and children [hed] [tel].
*/
typedef struct {
  c3_w    mug_w;
  u3_noun hed;
  u3_noun tel;
} _cm_sole_probe;

static c3_t
_cm_cs_probe(u3_noun key, void* ptr_v)
{
  _cm_sole_probe* pro_u = ptr_v;
  u3a_cell*       key_u = u3a_to_ptr(key);

  return (key_u->mug_w == pro_u->mug_w)
      && (key_u->hed   == pro_u->hed)
      && (key_u->tel   == pro_u->tel);
}

/* u3m_sole_find_cell(): see manage.h.
*/
u3_weak
u3m_sole_find_cell(c3_h mug_h, u3_noun hed, u3_noun tel)
{
  _cm_sole_probe pro_u = { mug_h, hed, tel };
  c3_y           pat_y = _cm_sole_u.pat_y;
  u3_weak        can;

  if ( !_cm_sole_u.ini_t ) return u3_none;

  u3m_hold();
  can = _cs_get(&_cm_sole_u.cel_u, mug_h, _cm_cs_probe, &pro_u);
  u3m_hold_done();

  //  measurement: the take's own lookups are path 1
  //
  _cm_sole_u.pat_y = 1;
  _cm_sole_meas_hit(u3_none, can);
  _cm_sole_u.pat_y = pat_y;
  return can;
}

/* u3m_sole_find_atom(): see manage.h.
*/
u3_weak
u3m_sole_find_atom(u3_atom jun)
{
  c3_y    pat_y = _cm_sole_u.pat_y;
  u3_weak can;

  //  measurement: the take's own lookups are path 1
  //
  _cm_sole_u.pat_y = 1;
  can = _cm_sole_get(jun);
  _cm_sole_u.pat_y = pat_y;
  return can;
}

/* u3m_sole_add(): see manage.h.
*/
c3_t
u3m_sole_add(u3_noun new)
{
  _cm_sole_init();
  if ( c3_unlikely(!_cs_reaches(new)) ) {
    return 0;
  }

  //  cache the mug before the hold, as _cm_sole_get()
  //
  (void)u3r_mug(new);
  u3m_hold();

  {
    c3_t cel_t = ( c3n == u3a_is_atom(new) );
    c3_d pos_d = _cs_add(cel_t ? &_cm_sole_u.cel_u : &_cm_sole_u.vat_u, new);

    //  the membership bit, within the hold (see _cm_sole_put())
    //
    if ( c3_likely(~0ULL != pos_d) ) {
      _cm_sole_set(new);
    }
    u3m_hold_done();

    //  no room among the members that share its mug (see _cs_fits())
    //
    if ( c3_unlikely(~0ULL == pos_d) ) {
      return 0;
    }
    if ( cel_t ) _cm_sole_meas_line(pos_d);
  }

  _cm_sole_meas_cls(new);
  u3e_Meter.hca_d++;
  return 1;
}

/* u3m_sole_lose(): remove [som], about to be freed, from the home-road
**                  set. [som] has its membership bit set.
*/
void
u3m_sole_lose(u3_noun som)
{
  u3m_hold();
  _cm_sole_clr(som);

  {
    c3_d i_d = _cs_erase(( c3y == u3a_is_atom(som) ) ? &_cm_sole_u.vat_u
                                                     : &_cm_sole_u.cel_u, som);
    if ( ~0ULL != i_d ) {
      if ( c3n == u3a_is_atom(som) ) _cm_sole_meas_line(i_d);
      u3e_Meter.hcd_d++;
    }
  }

  u3m_hold_done();
}

/* u3m_sole_stat(): the home-road set's atoms, cells, and process
**                  memory in bytes (both tables, and the membership
**                  bitmap).
*/
void
u3m_sole_stat(c3_d* vat_d, c3_d* cel_d, c3_d* byt_d)
{
  if ( !_cm_sole_u.ini_t ) {
    *vat_d = *cel_d = *byt_d = 0;
    return;
  }

  *vat_d = _cm_sole_u.vat_u.len_d;
  *cel_d = _cm_sole_u.cel_u.len_d;

  *byt_d = _cs_bytes(&_cm_sole_u.vat_u) + _cs_bytes(&_cm_sole_u.cel_u)
         + (c3_d)_cm_sole_u.len_w * sizeof(c3_w);
}

/* u3m_sole_meas(): the home-road cell table's buckets, and the pages
**                  an on-loom copy of it would have written since the
**                  last call (by home bucket; 0 unless measuring).
*/
void
u3m_sole_meas(c3_d* buc_d, c3_d* pag_d)
{
  *buc_d = 0;
  *pag_d = 0;

  if ( _cm_sole_u.ini_t ) {
    *buc_d = _cm_sole_u.cel_u.cap_d;

    if ( _cm_sole_u.pag_h ) {
      c3_w i_w;

      for ( i_w = 0; i_w < (_CM_SOLE_PAGES >> 5); i_w++ ) {
        *pag_d += (c3_d)__builtin_popcount(_cm_sole_u.pag_h[i_w]);
      }
      memset(_cm_sole_u.pag_h, 0, _CM_SOLE_PAGES / 8);
    }
  }
}

/* u3m_sole_hint(): record the home-road set's size in the home road,
**                  to size its next rebuild.
*/
void
u3m_sole_hint(void)
{
  if ( _cm_sole_u.ini_t ) {
    u3H->rod_u.hcz_w = (c3_w)_cm_sole_u.cel_u.len_d;
  }
}

/* u3m_sole_tend(): between events, resize the home-road set's tables
**                  if their load has left its range.
*/
void
u3m_sole_tend(void)
{
  if ( _cm_sole_u.ini_t ) {
    _cs_tend(&_cm_sole_u.vat_u);
    _cs_tend(&_cm_sole_u.cel_u);
  }
}

/* u3m_sole_tab_meas(): the tables' meters since the last call: lookup
**   steps, members compared, resizes between events and at the limit,
**   time resizing (us), and the largest distance.
*/
void
u3m_sole_tab_meas(c3_d* met_d)
{
  met_d[0] = _cs_met.ste_d;
  met_d[1] = _cs_met.der_d;
  met_d[2] = _cs_met.gro_d[0];
  met_d[3] = _cs_met.gro_d[1];
  met_d[4] = _cs_met.gus_d;
  met_d[5] = _cs_met.dmx_d;
  memset(&_cs_met, 0, sizeof(_cs_met));
}

/* working memory for the home road's walk (_cm_sole_canon()), in the
**   runtime's two yards (see crib.h), each an eighth of the loom,
**   reserved whole and committed as it's used.
**
**   the scratch yard holds the walk's stack of cell frames. a frame is
**   one word, a quarter of a cell, so it walks a list half the loom
**   long. past that the walk goes no deeper: a cell it has no frame for is left as
**   it is, like one the table refused, and so is every cell over it.
**   sharing is missed below that depth, until the noun is walked with
**   more room.
**
**   the result yard holds the exit home's notes (_cm_note), and above
**   them the list of the walk's marks (below). the notes don't grow
**   while a walk runs. a walk that marks more than the yard has room to
**   list keeps marking in the bitmap, and its marks are dropped by
**   zeroing it.
**
**   a walk is a scope of both yards (_cm_walk_open(), _cm_walk_shut()):
**   it leaves their ends as it found them, so it can run inside another
**   of their users. its state (_cm_walk) is its caller's, passed down:
**   one walk doesn't run inside another.
*/
/* _cm_frame: a cell the walk is in (a home cell, or for the pins at the
**   exit home a junior one). while its head is walked, the cell itself;
**   once its tail is, the cell with its cell bit clear (every frame is a
**   cell, so the bit is free to say which).
*/
typedef u3_noun _cm_frame;

#define _CM_FRAME_TEL  ((u3_noun)1 << (u3a_word_bits - 2))

typedef struct {
  size_t wok_i;   //  the scratch yard's end as the walk began
  size_t res_i;   //  the result yard's
  c3_w*  lis_w;   //  its marks' indices, in the result yard
  c3_w   num_w;   //    how many are listed
  c3_t   ovf_t;   //  marks past the list: the bitmap is zeroed as the
                  //  walk ends
  //  measurement
  //
  size_t bot_i;   //  the scratch yard's end under the first frame
  size_t pek_i;   //  the scratch yard's peak as the walk began
} _cm_walk;

//  cells left for want of a frame, since the last report
//
static c3_d _cm_wak_ovf_d;

static void _cm_walk_open(_cm_walk* wal_u);
static void _cm_walk_shut(_cm_walk* wal_u);

/* _cm_walk_push(): a new top frame, or 0 at the walk's bound.
*/
static inline _cm_frame*
_cm_walk_push(void)
{
  _cm_frame* fam_u = u3a_yard_take(&u3a_Yard_wok, sizeof(*fam_u),
                                   __alignof__(_cm_frame));

  if ( c3_unlikely(!fam_u) ) {
    _cm_wak_ovf_d++;
    u3e_Meter.cib_u[4].ovf_d++;
  }
  return fam_u;
}

/* _cm_walk_peek(): the top frame.
*/
static inline _cm_frame*
_cm_walk_peek(void)
{
  return (_cm_frame*)(void*)(  u3a_Yard_wok.buf_y + u3a_Yard_wok.use_i
                             - sizeof(_cm_frame));
}

/* _cm_note: nouns the takes of the exit home under way produced that
**   hold a noun that isn't a member (u3m_sole_note()), for the pass
**   after them (u3m_sole_mend()).
**
**   each is held by what its take filled in, or by the home lose list
**   if a later take of the same exit replaced it: nothing on the home
**   road is freed until the drain, so the list holds no counts.
**
**   the list is in the result yard, from where its end was at the
**   exit's first note, with a ceiling of its own. past it a noun isn't
**   noted, and stays as the take left it: sharing is missed, until a
**   later exit or the next rebuild finds it.
*/
#define _CM_NOTE_MAX  ((c3_w)1 << 22)   //  entries, at most

static struct {
  c3_w     max_w;     //  ceiling, entries
  c3_d     ovf_d;     //  nouns not noted, since the last report
  u3_noun* lot;       //  the exit's notes, in the result yard
  c3_w     len_w;     //    how many
  size_t   end_i;     //    the yard's end before the first
  //  measurement (U3_MEASURE) only
  //
  c3_w     end_w[4];  //  the notes' length after each take's last: jet
                      //  state, bytecode, persistent memo, ford memo
  c3_t     tal_t;     //  the pass is under way, and tallied
  c3_w     cls_w;     //    for the take that noted its noun, as end_w[]
} _cm_note = { .max_w = _CM_NOTE_MAX };

/* _cm_yard_peak(): crib meter [idx_w] has held [num_i] entries.
*/
static inline void
_cm_yard_peak(c3_w idx_w, size_t num_i)
{
  if ( num_i > u3e_Meter.cib_u[idx_w].pek_d ) {
    u3e_Meter.cib_u[idx_w].pek_d = num_i;
  }
}

/* _cm_yard_meas(): measurement: read [yar_u]'s meters into crib
**   [idx_w]'s, in bytes, and zero them.
*/
static void
_cm_yard_meas(u3a_yard* yar_u, c3_w idx_w)
{
  c3_d cap_d = yar_u->com_i;
  c3_d top_d = c3_max(cap_d, (c3_d)yar_u->pek_i);

  _cm_yard_peak(idx_w, yar_u->pek_i);
  yar_u->pek_i = yar_u->use_i;

  u3e_Meter.cib_u[idx_w].gro_d += yar_u->gro_w;
  u3e_Meter.cib_u[idx_w].shr_d += yar_u->shr_w;
  yar_u->gro_w = yar_u->shr_w = 0;

  //  NB: a burst is given back as its user ends, so the largest
  //  capacity is no less than the peak
  //
  u3e_Meter.cib_u[idx_w].cap_d = cap_d;
  if ( top_d > u3e_Meter.cib_u[idx_w].top_d ) {
    u3e_Meter.cib_u[idx_w].top_d = top_d;
  }
}

/* u3m_yard_meas(): see manage.h.
*/
void
u3m_yard_meas(void)
{
  _cm_yard_meas(&u3a_Yard_wok, 5);
  _cm_yard_meas(&u3a_Yard_res, 6);
}

/* _cm_sole_reset(): an event failed, perhaps within a walk: none is
**   under way (see _cm_signal_reset()).
*/
static void
_cm_sole_reset(void)
{
  _cm_sole_u.pat_y = 0;

  //  the notes go with the yards' memory. a walk cut short leaves its
  //  marks in the bitmap, and the next walk zeroes it (see
  //  _cm_walk_open())
  //
  _cm_note.lot   = 0;
  _cm_note.len_w = 0;
  _cm_note.tal_t = 0;
  memset(_cm_note.end_w, 0, sizeof(_cm_note.end_w));
}

/* visited marks (below), for the home road's walk.
*/
static c3_t _cm_vis_home_has(u3_noun som);
static void _cm_vis_home_put(_cm_walk* wal_u, u3_noun som);

/* _cm_mend_tally(): measurement: the pass after the takes is about to
**   repoint a slot that holds [old].
**
**   [old] has an equal member, so if it's a cell its children are
**   members that the other holds too: only [old] itself can be freed.
**   chunks round up, so the words are a little under what's freed.
*/
static __attribute__((noinline, cold)) void
_cm_mend_tally(u3_noun old)
{
  u3e_Meter.cms_d[_cm_note.cls_w]++;

  if ( (c3n == u3a_is_cat(old)) && u3a_lose_ends(old) ) {
    u3e_Meter.cmw_d[_cm_note.cls_w] +=
      ( c3y == u3a_is_cell(old) )
      ? c3_wiseof(u3a_cell)
      : c3_wiseof(u3a_atom) + ((u3a_atom*)u3a_to_ptr(old))->len_w;
  }
}

/* _cm_sole_xchange(): point [*som] at [can], if it doesn't already.
*/
static inline void
_cm_sole_xchange(u3_noun can, u3_noun* som)
{
  u3_noun old = *som;

  if ( old != can ) {
    if ( c3_unlikely(_cm_note.tal_t) ) _cm_mend_tally(old);
    *som = u3k(can);
    u3z(old);
  }
}

/* _cm_sole_canon(): canonicalize home-road [som] into the home-road set,
**                   rewriting cells in place, producing the canonical
**                   [som] (not retained).
**
**   as in melt, nothing is written (not even reference counts) unless
**   a child is replaced, so canonical nouns are walked without writes.
**
**   a member is walked once, since its bit ends the descent. a cell that
**   ends the walk out of the set (refused by the table, or over a child
**   that was) has no bit, so it's marked as visited, and a shared one
**   is walked once too.
**
**   a cell past the depth the walk has frames for is left as it is,
**   and isn't marked: a shallower path to it may have room (see
**   _cm_frame).
**
**   the caller brackets the walk [wal_u] with _cm_walk_open() and
**   _cm_walk_shut().
*/
static u3_noun
_cm_sole_canon(_cm_walk* wal_u, u3_noun som)
{
  size_t  bot_i = u3a_Yard_wok.use_i;
  u3_noun pro;

  while ( 1 ) {
    //  descend
    //
    while ( 1 ) {
      if ( u3a_is_sole(som) ) {
        pro = som;
        break;
      }
      else if ( c3y == u3a_is_atom(som) ) {
        pro = _cm_sole_put(som);
        break;
      }
      //  a cell this walk already left out of the set
      //
      else if ( _cm_vis_home_has(som) ) {
        pro = som;
        break;
      }
      //  NB: no lookup on the way down: the children aren't members
      //  yet, and a duplicate is found by _cm_sole_put() on the way up
      //
      else {
        _cm_frame* fam_u = _cm_walk_push();

        if ( c3_unlikely(!fam_u) ) {
          pro = som;
          break;
        }
        *fam_u = som;
        som    = u3h(som);
      }
    }

    //  ascend
    //
    while ( u3a_Yard_wok.use_i > bot_i ) {
      _cm_frame* fam_u = _cm_walk_peek();
      u3_noun    cel   = *fam_u | _CM_FRAME_TEL;
      u3a_cell*  cel_u = u3a_to_ptr(cel);

      if ( *fam_u & _CM_FRAME_TEL ) {
        _cm_sole_xchange(pro, &cel_u->hed);
        *fam_u = cel ^ _CM_FRAME_TEL;
        som    = cel_u->tel;
        break;
      }
      else {
        _cm_sole_xchange(pro, &cel_u->tel);

        //  a child the table refused, or the walk left, stays out: a
        //  member needs canonical children
        //
        pro = ( u3a_is_sole(cel_u->hed) && u3a_is_sole(cel_u->tel) )
              ? _cm_sole_put(cel)
              : cel;

        if ( c3_unlikely((pro == cel) && !u3a_is_sole(pro)) ) {
          _cm_vis_home_put(wal_u, pro);
        }
        u3a_yard_give(&u3a_Yard_wok, sizeof(*fam_u));
      }
    }

    if ( u3a_Yard_wok.use_i == bot_i ) {
      return pro;
    }
  }
}

/* _cm_sole_canon_home(): _cm_sole_canon() on home noun [som], on the
**   home road, counting its probes as path [pat_y]. its canonical
**   equal, not retained.
**
**   nothing interrupts it: the home road computes outside the inner
**   signal regime (see u3m_soft_top()), but for the profiling sampler,
**   which is on only under u3o_debug_cpu.
*/
static u3_noun
_cm_sole_canon_home(u3_noun som, c3_y pat_y)
{
  _cm_walk wal_u;
  c3_y     pre_y = _cm_sole_u.pat_y;
  u3_noun  pro;

  _cm_sole_u.pat_y = pat_y;
  _cm_walk_open(&wal_u);
  pro = _cm_sole_canon(&wal_u, som);
  _cm_walk_shut(&wal_u);
  _cm_sole_u.pat_y = pre_y;

  return pro;
}

/* u3m_sole_note_size(): see manage.h.
*/
void
u3m_sole_note_size(c3_w max_w)
{
  _cm_note.max_w = max_w ? max_w : _CM_NOTE_MAX;
  _cm_note.ovf_d = 0;
  u3e_Meter.cib_u[2].max_d = _cm_note.max_w;
}

/* u3m_sole_note(): see manage.h.
*/
void
u3m_sole_note(u3_noun som)
{
  size_t   end_i = u3a_yard_here(&u3a_Yard_res);
  u3_noun* lot   = 0;

  if ( c3y == u3a_is_cat(som) ) return;

  if ( _cm_note.len_w < _cm_note.max_w ) {
    lot = u3a_yard_take(&u3a_Yard_res, sizeof(*lot), __alignof__(u3_noun));
  }
  if ( !lot ) {
    _cm_note.ovf_d++;
    u3e_Meter.cib_u[2].ovf_d++;
    return;
  }

  //  the notes are together: whatever else used the yard since the
  //  last one put its end back
  //
  if ( !_cm_note.len_w ) {
    _cm_note.lot   = lot;
    _cm_note.end_i = end_i;
  }
  c3_dessert( lot == (_cm_note.lot + _cm_note.len_w) );

  *lot = som;
  _cm_note.len_w++;
  u3e_Meter.ctr_d++;

  //  measurement: the takes run in the order of [end_w], so each one's
  //  notes are together. a note from anywhere else (a test) counts
  //  with the first or the last
  //
  {
    c3_y pha_y = u3e_Phase;
    c3_w cls_w = ( pha_y <= u3e_pha_take_jet ) ? 0
               : ( pha_y >= u3e_pha_take_for ) ? 3
               : (c3_w)(pha_y - u3e_pha_take_jet);

    _cm_note.end_w[cls_w] = _cm_note.len_w;
  }
}

/* u3m_sole_mend(): see manage.h.
**
**   a noted noun's children are canonicalized in place, and it becomes
**   a member unless an equal one exists: then it stays where it's
**   referred to, the one cell not shared. the walk stops at members and
**   at cells it has marked, so it covers the copies made over a noun
**   that wasn't a member, and that noun.
*/
void
u3m_sole_mend(void)
{
  u3_noun* som   = _cm_note.lot;
  size_t   len_i = _cm_note.len_w;
  size_t   i_i;
  c3_d     bef_d = 0;

  u3_assert( &(u3H->rod_u) == u3R );
  u3_assert( !u3a_Take_open_t );

  if ( !len_i ) return;

  if ( u3e_Measuring ) {
    bef_d = u3e_measure_us();
    _cm_note.tal_t = 1;
    _cm_note.cls_w = 0;
  }

  //  each walk lists its marks after the notes
  //
  for ( i_i = 0; i_i < len_i; i_i++ ) {
    while ( (_cm_note.cls_w < 3) && (i_i >= _cm_note.end_w[_cm_note.cls_w]) ) {
      _cm_note.cls_w++;
    }
    _cm_sole_canon_home(som[i_i], 2);
  }

  if ( _cm_note.tal_t ) {
    c3_d dif_d = u3e_measure_us() - bef_d;

    _cm_note.tal_t = 0;
    u3e_Meter.cmn_d++;
    u3e_Meter.cmu_d[0] += dif_d;
    if ( dif_d > u3e_Meter.cmu_d[1] ) {
      u3e_Meter.cmu_d[1] = dif_d;
    }
  }
  memset(_cm_note.end_w, 0, sizeof(_cm_note.end_w));
  _cm_note.lot   = 0;
  _cm_note.len_w = 0;
  u3a_yard_back(&u3a_Yard_res, _cm_note.end_i);
  _cm_yard_peak(2, len_i);
}

/* _cm_sole_canon_ptr(): canonicalize [*som] in place, on the home road,
**   in walk [wal_u].
*/
static void
_cm_sole_canon_ptr(_cm_walk* wal_u, u3_noun* som)
{
  _cm_sole_xchange(_cm_sole_canon(wal_u, *som), som);
}

/* _cm_sole_ream_kev(): u3h_walk callback, canonicalizing key and value
**   in the walk at [ptr_v].
*/
static void
_cm_sole_ream_kev(u3_noun kev, void* ptr_v)
{
  u3a_cell* kev_u = u3a_to_ptr(kev);

  _cm_sole_canon_ptr(ptr_v, &kev_u->hed);
  _cm_sole_canon_ptr(ptr_v, &kev_u->tel);
}

/* _cm_sole_ream_key(): u3h_walk callback, canonicalizing the key alone
**   in the walk at [ptr_v].
*/
static void
_cm_sole_ream_key(u3_noun kev, void* ptr_v)
{
  u3a_cell* kev_u = u3a_to_ptr(kev);

  _cm_sole_canon_ptr(ptr_v, &kev_u->hed);
}

c3_t  u3m_Ream_tel_t;
c3_ds u3m_Ream_fre_ds[u3m_ream_roots];

/* u3m_sole_ream(): rebuild the home-road set from persistent tables,
**                  canonicalizing them in place.
**
**   on a ship whose tables are already canonical, this writes nothing.
*/
void
u3m_sole_ream(void)
{
  _cm_walk       wal_u;
  struct timeval bef_u, aft_u;
#ifndef U3_OS_windows
  struct rusage  ruf_u, rug_u;
#endif

  u3_assert( &(u3H->rod_u) == u3R );

  gettimeofday(&bef_u, 0);
#ifndef U3_OS_windows
  getrusage(RUSAGE_SELF, &ruf_u);
#endif

  _cm_sole_init();
  _cm_sole_clear();

  //  the set's keys cover 128 GiB of home heap at 64 bits (all of a
  //  32-bit loom), and nouns past that stay out of the set: warn, once,
  //  when the heap's top is three quarters of the way there. the home
  //  road is north, so its heap is low
  //
  {
    static c3_t war_t;
    c3_d        top_d = (c3_d)u3R->hat_p;

    if ( !war_t && ((top_d * 4) >= (_cs_reach() * 3)) ) {
      war_t = 1;
      u3l_log("hashcons: warning: the home heap reaches %" PRIu64 " MiB, "
              "near the %" PRIu64 " MiB its set can hold; nouns past that "
              "won't be shared",
              (top_d * sizeof(c3_w)) >> 20, (_cs_reach() * sizeof(c3_w)) >> 20);
    }
  }

  //  size the table for the set's last saved size, to avoid rehashing
  //  as it regrows (a cleared table keeps its capacity)
  //
  if ( u3R->hcz_w ) {
    _cs_reserve(&_cm_sole_u.cel_u, u3R->hcz_w);
  }

  //  tables never canonicalized off the loom have no saved size (it was
  //  futureproof padding, which must be zero), whether or not the old
  //  on-loom set is empty: say that the persistent tables are being
  //  canonicalized (once)
  //
  if ( !u3R->hcz_w && u3h_wyt(u3R->jed.cod_p) ) {
    u3l_log("hashcons: canonicalizing persistent tables");
  }

  //  the home-road set used to be on the loom: release it
  //
  if ( u3h_wyt(u3R->dup_p) ) {
    u3h_free(u3R->dup_p);
    u3R->dup_p = u3h_new();
  }

  _cm_walk_open(&wal_u);

  //  measurement: cells contributed by each root, in walk order; the
  //  rebuild's inserts don't count as additions. cold state is walked
  //  last, so that its count, and the origin recorded for hits, cover
  //  the members only it reaches
  //
  {
    u3p(u3h_root) roo_p[u3m_ream_roots] = {
      u3R->cax.per_p, u3R->cax.for_p, u3R->byc.har_p,
      u3R->jed.war_p, u3R->jed.bas_p, u3R->jed.hot_p, u3R->jed.cod_p
    };
    c3_y cls_y[u3m_ream_roots] = { 1, 1, 1, 2, 2, 2, 3 };
    c3_d add_d = u3e_Meter.hca_d;
    c3_d pre_d = 0;
    c3_w i_w;
    c3_w idl_w = u3m_Ream_tel_t ? u3a_idle(u3R) : 0;

    c3_y pat_y = _cm_sole_u.pat_y;

    _cm_sole_u.reb_t = 1;
    _cs_bul_t = !u3R->hcz_w;  //  no saved size: fill in bulk
    _cm_sole_u.pat_y = 0;

    for ( i_w = 0; i_w < u3m_ream_roots; i_w++ ) {
      _cm_sole_u.cls_y = cls_y[i_w];
      u3h_walk_with(roo_p[i_w],
                    ( 2 == i_w ) ? _cm_sole_ream_key : _cm_sole_ream_kev,
                    &wal_u);
      u3e_Meter.hcc_d[i_w] = _cm_sole_u.cel_u.len_d - pre_d;
      pre_d = _cm_sole_u.cel_u.len_d;

      if ( u3m_Ream_tel_t ) {
        c3_w now_w = u3a_idle(u3R);

        u3m_Ream_fre_ds[i_w] = ((c3_ds)now_w - (c3_ds)idl_w)
                               * (c3_ds)sizeof(c3_w);
        idl_w = now_w;
      }
    }

    _cm_sole_u.cls_y = 0;
    _cm_sole_u.reb_t = 0;

    //  filled in bulk: settle to the target load
    //
    if ( _cs_bul_t ) {
      _cs_bul_t = 0;
      _cs_tend(&_cm_sole_u.vat_u);
      _cs_tend(&_cm_sole_u.cel_u);
    }
    _cm_sole_u.pat_y = pat_y;
    u3e_Meter.hca_d = add_d;
  }

  _cm_walk_shut(&wal_u);

  gettimeofday(&aft_u, 0);
#ifndef U3_OS_windows
  getrusage(RUSAGE_SELF, &rug_u);

  u3e_Meter.hcf_d[0] = (c3_d)(rug_u.ru_majflt - ruf_u.ru_majflt);
  u3e_Meter.hcf_d[1] = (c3_d)(rug_u.ru_minflt - ruf_u.ru_minflt);
#endif

  {
    c3_d mil_d = (c3_d)(((aft_u.tv_sec - bef_u.tv_sec) * 1000000
                         + (aft_u.tv_usec - bef_u.tv_usec)) / 1000);

    u3e_Meter.hcr_d++;
    u3e_Meter.hcm_d += mil_d;

    if ( u3C.wag_h & u3o_verbose ) {
      u3l_log("hashcons: %zu atoms, %zu cells in %" PRIu64 "ms",
              (size_t)_cm_sole_u.vat_u.len_d,
              (size_t)_cm_sole_u.cel_u.len_d,
              mil_d);
    }
  }
}

/* _cm_sole_pin_noun(): from u3m_love(), after every take and before the
**                      junior heap is dropped: canonicalize the home-road
**                      copy of junior [jun] into the home-road set, in
**                      walk [wal_u], producing it (not retained), or none.
**
**   taken copies are rewritten to point at canonical children, and
**   older home-road nouns are canonicalized in place. the junior
**   original's forwarding pointer is redirected to the result, so that
**   shared subtrees are visited once.
**
**   a frame is the junior cell: its copy is found through its forwarding
**   pointer, which is redirected only as the cell is done, and the
**   copy's head is pointed at its canonical equal once the head is done.
**   a junior cell past the walk's frames is left as it was taken, and so
**   is every copy over it.
*/
static u3_weak
_cm_sole_pin_noun(_cm_walk* wal_u, u3_noun jun)
{
  size_t  bot_i = u3a_yard_here(&u3a_Yard_wok);
  u3_weak pro;

  while ( 1 ) {
    //  descend
    //
    while ( 1 ) {
      if ( c3y == u3a_is_cat(jun) ) {
        pro = jun;
        break;
      }
      else if ( c3n == u3a_is_junior(u3R, jun) ) {
        c3_y pat_y = _cm_sole_u.pat_y;

        _cm_sole_u.pat_y = 2;
        pro = _cm_sole_canon(wal_u, jun);
        _cm_sole_u.pat_y = pat_y;
        break;
      }
      else {
        u3a_noun* jun_u = u3a_to_ptr(jun);
        u3_noun   nov;

        //  not taken
        //
        if ( !(jun_u->mug_w >> 31) ) {
          pro = u3_none;
          break;
        }

        nov = (u3_noun)jun_u->mug_w;

        if ( u3a_sole_has(nov) ) {
          pro = nov;
          break;
        }
        else if ( c3y == u3a_is_atom(nov) ) {
          pro = _cm_sole_put(nov);
          jun_u->mug_w = pro;
          break;
        }
        else {
          _cm_frame* fam_u = _cm_walk_push();

          if ( c3_unlikely(!fam_u) ) {
            pro = nov;
            break;
          }
          *fam_u = jun;
          jun    = u3h(jun);
        }
      }
    }

    //  ascend
    //
    while ( u3a_yard_here(&u3a_Yard_wok) > bot_i ) {
      _cm_frame* fam_u = _cm_walk_peek();
      u3_noun    cel   = *fam_u | _CM_FRAME_TEL;
      u3a_noun*  jun_u = u3a_to_ptr(cel);
      u3_noun    nov   = (u3_noun)jun_u->mug_w;
      u3a_cell*  nov_u = u3a_to_ptr(nov);

      //  point the fresh copy at canonical children
      //
      if ( *fam_u & _CM_FRAME_TEL ) {
        if ( u3_none != pro ) _cm_sole_xchange(pro, &nov_u->hed);
        *fam_u = cel ^ _CM_FRAME_TEL;
        jun    = u3t(cel);
        break;
      }
      else {
        if ( u3_none != pro ) _cm_sole_xchange(pro, &nov_u->tel);

        pro = ( u3a_is_sole(nov_u->hed) && u3a_is_sole(nov_u->tel) )
              ? _cm_sole_put(nov)
              : nov;
        jun_u->mug_w = pro;
        u3a_yard_give(&u3a_Yard_wok, sizeof(*fam_u));
      }
    }

    if ( u3a_yard_here(&u3a_Yard_wok) == bot_i ) {
      return pro;
    }
  }
}

/* _cm_sole_pins_kev(): u3h_walk callback over a junior set.
**
**   a junior set can list home nouns, but it can't hold references to
**   them, and rewriting one in place can free another that it lists
**   before the walk reaches it. so they're skipped: those held by a
**   taken copy are canonicalized through it, and the rest wait for a
**   later u3m_sole_home() on the home road, or the next ream.
*/
static void
_cm_sole_pins_kev(u3_noun kev, void* ptr_v)
{
  u3_noun som = u3h(kev);

  if ( (c3n == u3a_is_cat(som)) && (c3n == u3a_is_junior(u3R, som)) ) {
    return;
  }

  (void)_cm_sole_pin_noun(ptr_v, som);
}

/* _cm_sole_pins(): integrate junior set [dup_p] into the home-road set.
*/
static void
_cm_sole_pins(u3p(u3h_root) dup_p)
{
  if ( u3h_wyt(dup_p) ) {
    _cm_walk wal_u;
    c3_y     pat_y = _cm_sole_u.pat_y;

    _cm_sole_u.pat_y = 1;
    _cm_walk_open(&wal_u);
    u3h_walk_with(dup_p, _cm_sole_pins_kev, &wal_u);
    _cm_walk_shut(&wal_u);
    _cm_sole_u.pat_y = pat_y;
  }
}

/* _cm_sole_swap(): point [*som] at its canonical equal [can] (transferred).
*/
static inline void
_cm_sole_swap(u3_noun* som, u3_noun can)
{
  if ( *som == can ) {
    u3z(can);
  }
  else {
    u3_noun old = *som;
    *som = can;
    u3z(old);
  }
}

/* visited marks: cells a walk has finished and left as they are, so
**   that a shared one is walked once, not once per path. a member needs
**   none: its bit ends a descent.
**
**   a mark is a bit, at the cell's place in a bitmap shaped like the
**   membership one (u3a_Sole_w), and the cell's index on a list, from
**   which the marks are cleared. there are two of each, which share
**   nothing.
**
**   the home road's walk (_cm_sole_canon()) marks the home cells it
**   leaves out of the set, for one walk: the home road allocates
**   between walks. its list is in the result yard (u3a_Yard_res): a walk
**   that marks more than the yard can list keeps marking, and its marks
**   are dropped by zeroing the bitmap, so it stays linear whatever it
**   meets (a heap past the set's reach, where no cell can be a member).
**
**   the inner walk (u3m_sole_try()) marks junior cells, for one
**   excursion from the home road. an interrupt can unwind it at any
**   instruction, so its list is in a crib, which grows without
**   allocating (see crib.h), up to a ceiling. a mark can outlive its
**   cell, when a road exits and another reuses its memory: the cell
**   found there is left as it is, which only misses sharing.
*/
#define _CM_VIS_LOG  14   //  inner entries, log2, to start
#define _CM_VIS_MAX  25   //  ... at most (NB: a first guess, to revisit)

static struct {
  c3_t     ini_t;   //  bitmaps allocated
  c3_w*    mar_w;   //  home marks
  c3_t     mar_t;   //    some are set: a walk is under way, or one was
                    //    cut short, or its marks went past their list
  c3_w     mal_w;   //  each bitmap's length, words
  c3_w*    jar_w;   //  junior marks
  u3a_crib cib_u;   //  junior list: indices marked
  c3_t     cib_t;   //    crib reserved
  c3_d     len_d;   //    entries
  c3_y     log_y;   //    capacity, log2
  c3_y     min_y;   //    starting capacity, log2
  c3_y     max_y;   //    ceiling, log2
  c3_d     pek_d;   //    most entries between clears since the last shrink
  c3_d     ovf_d;   //    times full, since the last report
  c3_t     ful_t;   //    full: the inner walk leaves what it hasn't
                    //    visited as it is, unshared, until the next
                    //    clear. without a mark for each cell, a walk of
                    //    shared structure isn't linear
} _cm_vis;

/* _cm_vis_init(): allocate the bitmaps. home road only.
*/
static void
_cm_vis_init(void)
{
  if ( !_cm_vis.ini_t ) {
    c3_w bit_w = (c3_w)(u3C.wor_i >> u3a_sole_log);
    c3_w len_w = (bit_w + u3a_word_bits - 1) / u3a_word_bits;

    _cm_vis.mar_w = c3_calloc(sizeof(c3_w) * len_w);
    _cm_vis.jar_w = c3_calloc(sizeof(c3_w) * len_w);
    _cm_vis.mal_w = len_w;
    _cm_vis.ini_t = 1;
  }
}

static inline c3_t
_cm_vis_bit(c3_w* map_w, c3_w idx_w)
{
  return 1 & (map_w[idx_w / u3a_word_bits] >> (idx_w % u3a_word_bits));
}

static inline void
_cm_vis_bit_set(c3_w* map_w, c3_w idx_w)
{
  map_w[idx_w / u3a_word_bits] |= ((c3_w)1 << (idx_w % u3a_word_bits));
}

static inline void
_cm_vis_bit_clr(c3_w* map_w, c3_w idx_w)
{
  map_w[idx_w / u3a_word_bits] &= ~((c3_w)1 << (idx_w % u3a_word_bits));
}

/* u3m_yard_size(): see manage.h.
*/
void
u3m_yard_size(size_t wok_i, size_t res_i)
{
  //  scratch: a word for every cell the loom can hold, so a walk that
  //  keeps one for each cell of a noun (a jam's tails, serial.c) has
  //  room for any noun. results: half that
  //
  size_t wom_i = (u3C.wor_i / 4) * sizeof(c3_w);
  size_t rem_i = (u3C.wor_i / 8) * sizeof(c3_w);

  u3_assert( !u3a_Yard_wok.use_i && !u3a_Yard_res.use_i );

  u3a_yard_init(&u3a_Yard_wok, wok_i ? wok_i : wom_i);
  u3a_yard_init(&u3a_Yard_res, res_i ? res_i : rem_i);
  _cm_wak_ovf_d = 0;
  u3e_Meter.cib_u[2].max_d = _cm_note.max_w;
  u3e_Meter.cib_u[3].max_d = u3a_Yard_res.max_i / sizeof(c3_w);
  u3e_Meter.cib_u[4].max_d = u3a_Yard_wok.max_i / sizeof(_cm_frame);
  u3e_Meter.cib_u[5].cap_d = u3e_Meter.cib_u[5].top_d = 0;
  u3e_Meter.cib_u[6].cap_d = u3e_Meter.cib_u[6].top_d = 0;
  u3e_Meter.cib_u[5].max_d = u3a_Yard_wok.max_i;
  u3e_Meter.cib_u[6].max_d = u3a_Yard_res.max_i;
}

/* _cm_walk_zero(): drop every home mark, by zeroing the bitmap.
*/
static void
_cm_walk_zero(void)
{
  memset(_cm_vis.mar_w, 0, sizeof(c3_w) * _cm_vis.mal_w);
  _cm_vis.mar_t = 0;
  u3e_Meter.cib_u[3].cdp_d++;
}

/* _cm_walk_open(): walk [wal_u] of the home road starts, with no marks
**   of its own, and the yards' ends aligned for it.
*/
static void
_cm_walk_open(_cm_walk* wal_u)
{
  _cm_vis_init();

  //  an earlier walk was cut short
  //
  if ( _cm_vis.mar_t ) {
    _cm_walk_zero();
  }

  wal_u->wok_i = u3a_yard_here(&u3a_Yard_wok);
  wal_u->res_i = u3a_yard_here(&u3a_Yard_res);
  wal_u->lis_w = 0;
  wal_u->num_w = 0;
  wal_u->ovf_t = 0;

  //  frames are popped by size: the walk's stack starts where one fits.
  //  NB: if there's no room to align the yard's end, there's none for a
  //  frame either
  //
  (void)u3a_yard_take(&u3a_Yard_wok, 0, __alignof__(_cm_frame));

  //  measurement: the yard's peak is this walk's until it ends
  //
  wal_u->bot_i = u3a_yard_here(&u3a_Yard_wok);
  wal_u->pek_i = u3a_Yard_wok.pek_i;
  u3a_Yard_wok.pek_i = wal_u->bot_i;
}

/* _cm_walk_shut(): walk [wal_u] is over: drop its marks, and put the
**   yards' ends back.
*/
static void
_cm_walk_shut(_cm_walk* wal_u)
{
  //  marks past their list are in the bitmap alone
  //
  if ( wal_u->ovf_t ) {
    _cm_walk_zero();
  }
  else if ( wal_u->num_w ) {
    c3_w i_w;

    _cm_yard_peak(3, wal_u->num_w);

    for ( i_w = 0; i_w < wal_u->num_w; i_w++ ) {
      _cm_vis_bit_clr(_cm_vis.mar_w, wal_u->lis_w[i_w]);
    }
    _cm_vis.mar_t = 0;
    u3e_Meter.cib_u[3].clg_d++;
  }

  //  measurement: the walk's deepest stack, in frames
  //
  _cm_yard_peak(4, (u3a_Yard_wok.pek_i - wal_u->bot_i) / sizeof(_cm_frame));
  u3a_Yard_wok.pek_i = c3_max(u3a_Yard_wok.pek_i, wal_u->pek_i);

  u3a_yard_back(&u3a_Yard_wok, wal_u->wok_i);
  u3a_yard_back(&u3a_Yard_res, wal_u->res_i);
}

/* _cm_vis_home_has(): the home road's walk marked [som]. most walks
**   mark nothing, and don't look.
*/
static c3_t
_cm_vis_home_has(u3_noun som)
{
  return _cm_vis.mar_t && _cm_vis_bit(_cm_vis.mar_w, _cm_sole_idx(som));
}

/* _cm_vis_home_put(): walk [wal_u] of the home road marks [som], a cell
**   it leaves out of the set. with no room to list it, the walk's list
**   is given up.
*/
static void
_cm_vis_home_put(_cm_walk* wal_u, u3_noun som)
{
  c3_w idx_w = _cm_sole_idx(som);

  if ( !wal_u->ovf_t ) {
    c3_w* lot_w = u3a_yard_take(&u3a_Yard_res, sizeof(*lot_w),
                                __alignof__(c3_w));

    if ( lot_w ) {
      if ( !wal_u->num_w ) {
        wal_u->lis_w = lot_w;
      }
      wal_u->num_w++;
      *lot_w = idx_w;
    }
    else {
      u3a_yard_back(&u3a_Yard_res, wal_u->res_i);
      wal_u->num_w = 0;
      wal_u->ovf_t = 1;
      u3e_Meter.cib_u[3].ovf_d++;
    }
  }
  _cm_vis_bit_set(_cm_vis.mar_w, idx_w);
  _cm_vis.mar_t = 1;
}

/* _cm_vis_clear(): drop the inner walk's marks.
*/
static void
_cm_vis_clear(void)
{
  _cm_vis.ful_t = 0;

  if ( _cm_vis.len_d ) {
    c3_w* lis_w = (c3_w*)_cm_vis.cib_u.buf_y;

    for ( c3_d i_d = 0; i_d < _cm_vis.len_d; i_d++ ) {
      _cm_vis_bit_clr(_cm_vis.jar_w, lis_w[i_d]);
    }
    if ( _cm_vis.len_d > _cm_vis.pek_d ) _cm_vis.pek_d = _cm_vis.len_d;
    _cm_vis.len_d = 0;
    u3e_Meter.cib_u[0].clg_d++;
  }
}

/* u3m_sole_visit_size(): restart the inner walk's list at 2^[log_y]
**                        entries (at least 16), growing up to 2^[max_y]
**                        (0 for the usual ceiling) (tests). home road
**                        only.
*/
void
u3m_sole_visit_size(c3_y log_y, c3_y max_y)
{
  log_y = c3_max(log_y, 4);
  max_y = c3_max(max_y ? max_y : _CM_VIS_MAX, log_y);

  _cm_vis_init();
  _cm_vis_clear();
  u3a_crib_init(&_cm_vis.cib_u, ((size_t)1 << log_y) * sizeof(c3_w),
                                ((size_t)1 << max_y) * sizeof(c3_w));
  _cm_vis.ovf_d = 0;
  _cm_vis.min_y = _cm_vis.log_y = log_y;
  _cm_vis.max_y = max_y;
  _cm_vis.pek_d = 0;
  u3e_Meter.cib_u[0].cap_d = u3e_Meter.cib_u[0].top_d = (c3_d)1 << log_y;
  u3e_Meter.cib_u[0].max_d = (c3_d)1 << max_y;
  _cm_vis.cib_t = 1;
}

/* u3m_sole_visit_cap(): the inner walk's list's capacity (tests).
*/
c3_d
u3m_sole_visit_cap(void)
{
  return (c3_d)1 << _cm_vis.log_y;
}

/* u3m_crib_report(): log every crib's fills and drops at its ceiling
**                    since the last call. home road only, between events
**                    (logging may allocate).
*/
void
u3m_crib_report(void)
{
  if ( _cm_vis.cib_t && _cm_vis.ovf_d ) {
    u3l_log("crib: visited set filled its ceiling of %" PRIu64 " entries"
            " %" PRIu64 " times since the last report; nouns went unshared",
            (c3_d)1 << _cm_vis.max_y, _cm_vis.ovf_d);
    _cm_vis.ovf_d = 0;
  }
  if ( _cm_note.ovf_d ) {
    u3l_log("crib: the exit home's notes filled their ceiling of %" PRIu64
            " entries; %" PRIu64 " nouns since the last report went unshared",
            (c3_d)_cm_note.max_w, _cm_note.ovf_d);
    _cm_note.ovf_d = 0;
  }
  if ( _cm_wak_ovf_d ) {
    u3l_log("crib: the home road's walk reached its depth of %" PRIu64
            " cells %" PRIu64 " times since the last report; nouns went"
            " unshared",
            (c3_d)(u3a_Yard_wok.max_i / sizeof(_cm_frame)), _cm_wak_ovf_d);
    _cm_wak_ovf_d = 0;
  }
  u3a_lose_report();
}

/* _cm_vis_leap(): a new excursion from the home road: no marks, and
**   memory given back if the list's capacity is well above recent use.
**   home road only.
*/
static void
_cm_vis_leap(void)
{
  c3_d cap_d;

  if ( !_cm_vis.cib_t ) {
    u3m_sole_visit_size(_CM_VIS_LOG, 0);
  }
  _cm_vis_clear();
  cap_d = (c3_d)1 << _cm_vis.log_y;

  //  shrink once recent use is an eighth of the capacity; the peak
  //  decays by half at each call, so a burst is given back after a few
  //
  if ( (_cm_vis.log_y > _cm_vis.min_y) && ((_cm_vis.pek_d * 8) < cap_d) ) {
    c3_y new_y = _cm_vis.min_y;

    while ( (new_y < _cm_vis.log_y) && (((c3_d)1 << new_y) < (_cm_vis.pek_d * 4)) ) {
      new_y++;
    }
    //  the capacity is lowered before the crib is shrunk: an interrupt
    //  between the two must not leave room here that the crib doesn't
    //  have (see crib.h)
    //
    _cm_vis.log_y = new_y;
    __atomic_signal_fence(__ATOMIC_SEQ_CST);
    u3a_crib_shrink(&_cm_vis.cib_u, ((size_t)1 << new_y) * sizeof(c3_w));
    _cm_vis.pek_d = 0;
    u3e_Meter.cib_u[0].shr_d++;
    u3e_Meter.cib_u[0].cap_d = (c3_d)1 << new_y;
  }
  else {
    _cm_vis.pek_d /= 2;
  }
}

/* _cm_vis_has(): the inner walk marked junior cell [som] this
**   excursion.
*/
static inline c3_t
_cm_vis_has(u3_noun som)
{
  return _cm_vis_bit(_cm_vis.jar_w, _cm_sole_idx(som));
}

/* _cm_vis_put(): the inner walk marks junior cell [som], growing the
**   list if need be. at its ceiling, the list is full.
**
**   an interrupt can unwind this anywhere: the index is on the list,
**   and counted, before the bit is set, so no mark is left that a clear
**   won't find.
*/
static void
_cm_vis_put(u3_noun som)
{
  c3_w idx_w = _cm_sole_idx(som);

  if ( c3_unlikely(_cm_vis.ful_t) ) return;

  if ( _cm_vis.len_d == ((c3_d)1 << _cm_vis.log_y) ) {
    if (  (_cm_vis.log_y >= _cm_vis.max_y)
       || !u3a_crib_grow(&_cm_vis.cib_u,
                         ((size_t)2 << _cm_vis.log_y) * sizeof(c3_w)) )
    {
      _cm_vis.ful_t = 1;
      _cm_vis.ovf_d++;
      u3e_Meter.cib_u[0].ovf_d++;
      return;
    }
    _cm_vis.log_y++;
    u3e_Meter.cib_u[0].gro_d++;
    u3e_Meter.cib_u[0].cap_d = (c3_d)1 << _cm_vis.log_y;
    if ( u3e_Meter.cib_u[0].cap_d > u3e_Meter.cib_u[0].top_d ) {
      u3e_Meter.cib_u[0].top_d = u3e_Meter.cib_u[0].cap_d;
    }
  }

  ((c3_w*)_cm_vis.cib_u.buf_y)[_cm_vis.len_d] = idx_w;
  __atomic_signal_fence(__ATOMIC_SEQ_CST);
  _cm_vis.len_d++;
  __atomic_signal_fence(__ATOMIC_SEQ_CST);
  _cm_vis_bit_set(_cm_vis.jar_w, idx_w);

  if ( _cm_vis.len_d > u3e_Meter.cib_u[0].pek_d ) {
    u3e_Meter.cib_u[0].pek_d = _cm_vis.len_d;
  }
}

/* _cm_sole_found(): on an inner road, [som], an atom or a cell with
**   canonical children, and [can], the result of looking it up: the
**   member, or else [som], noted as visited if [vis_t]. TRANSFER, result
**   PRODUCED.
*/
static inline u3_noun
_cm_sole_found(u3_noun som, u3_weak can, c3_t vis_t)
{
  u3e_Meter.eih_d[0]++;

  if ( u3_none == can ) {
    if ( vis_t ) _cm_vis_put(som);
    return som;
  }
  if ( can != som ) {
    u3e_Meter.eih_d[1]++;
    u3k(can);
    u3z(som);
  }
  return can;
}

typedef struct {
  c3_t    new_t;  //  [som] is the canonical head
  u3_noun cel;    //  original cell (retained)
  u3_noun som;    //  tail to visit, then canonical head
} _cm_sole_frame;

/* _cm_sole_next(): on an inner road, canonicalize [som], pushing junior
**   cells whose children aren't canonical yet. each cell is looked up at
**   most once: on the way down if its children are already canonical,
**   else on the way up. TRANSFER, result PRODUCED.
*/
static u3_noun
_cm_sole_next(u3a_pile* pil_u, u3_noun som)
{
  while (1) {
    c3_t jun_t;

    if ( u3a_is_sole(som) ) return som;

    if ( c3y == u3a_is_atom(som) ) {
      return _cm_sole_found(som, _cm_sole_get(som), 0);
    }

    jun_t = ( c3n == u3a_is_senior(u3R, som) ) || u3a_in_sand(u3R, som);

    //  a junior cell already canonicalized
    //
    if ( jun_t && _cm_vis_has(som) ) {
      u3e_Meter.eiv_d++;
      return som;
    }

    //  a cell whose children are canonical: its one lookup
    //
    if ( u3a_is_sole(u3h(som)) && u3a_is_sole(u3t(som)) ) {
      return _cm_sole_found(som, _cm_sole_get(som), jun_t);
    }

    //  a senior cell that isn't a member is left as it is: the exit to
    //  home canonicalizes it in place, if a promoted entry holds it
    //
    if ( !jun_t ) {
      return som;
    }

    //  the visited set is full: a junior cell not yet walked is left as
    //  it is too, until the next leap from home. the exit to home
    //  canonicalizes it, if a promoted entry holds it
    //
    if ( c3_unlikely(_cm_vis.ful_t) ) {
      return som;
    }

    u3e_Meter.eij_d++;
    _cm_sole_frame* fam_u = u3a_push(pil_u);
    fam_u->new_t = false;
    fam_u->cel = som;
    fam_u->som = u3k(u3t(som));
    som = u3k(u3h(som));
  }
}

/* u3m_sole_try(): canonicalize [som] against the home-road set, on any
**                 road. on the home road, canonicalize it into the set,
**                 in place (_cm_sole_canon()). on an inner road, point
**                 its junior cells at equal members, and leave senior
**                 cells that aren't members as they are. TRANSFER, result
**                 PRODUCED.
*/
u3_noun
u3m_sole_try(u3_noun som)
{
  u3a_pile        pil_u;
  _cm_sole_frame* fam_u;
  c3_y            pat_y = _cm_sole_u.pat_y;
  u3_noun         new;

  if ( &(u3H->rod_u) == u3R ) {
    u3e_Meter.eic_d[0]++;
    new = _cm_sole_canon_home(som, 3);

    if ( new != som ) {
      u3k(new);
      u3z(som);
    }
    return new;
  }

  u3e_Meter.eic_d[1]++;
  _cm_sole_u.pat_y = 3;
  u3a_pile_prep(&pil_u, sizeof(*fam_u), _Alignof(*fam_u));
  new = _cm_sole_next(&pil_u, som);

  if ( c3n == u3a_pile_done(&pil_u) ) {
    fam_u = u3a_peek(&pil_u);
    do {
      if ( !fam_u->new_t ) {
        som = fam_u->som;
        fam_u->som = new;
        fam_u->new_t = true;
        new = _cm_sole_next(&pil_u, som);
        fam_u = u3a_peek(&pil_u);
      }
      else {
        u3_noun   hed   = fam_u->som;
        u3_noun   cel   = fam_u->cel;
        u3a_cell* cel_u = u3a_to_ptr(cel);

        //  the cell is on this road (senior cells aren't walked): point
        //  its children at their canonical equals, as unifying equality
        //  does
        //
        _cm_sole_swap(&cel_u->hed, hed);
        _cm_sole_swap(&cel_u->tel, new);
        new = cel;

        //  with canonical children, an equal member of the home-road
        //  set (if any) can now be found. a child may be a senior cell
        //  left as it is, and then nothing can be
        //
        if ( u3a_is_sole(cel_u->hed) && u3a_is_sole(cel_u->tel) ) {
          new = _cm_sole_found(new, _cm_sole_get(new), 1);
        }
        else {
          _cm_vis_put(new);
        }

        fam_u = u3a_pop(&pil_u);
      }
    } while ( c3n == u3a_pile_done(&pil_u) );
  }
  _cm_sole_u.pat_y = pat_y;

  return new;
}

/* u3m_sole_pin(): u3m_sole_try(), and on an inner road, put the result
**                 in the road's set (dup_p), which goes up with each exit
**                 and is canonicalized into the home-road set at the exit
**                 home. TRANSFER, result PRODUCED.
*/
u3_noun
u3m_sole_pin(u3_noun som)
{
  u3_noun pro = u3m_sole_try(som);

  if (  (&(u3H->rod_u) != u3R)
     && (c3n == u3a_is_cat(pro)) && !u3a_sole_has(pro)
     && (c3n == u3a_is_senior(u3R, pro)) )
  {
    u3h_put(u3h_need(&u3R->dup_p, 0), pro, u3k(pro));
  }
  return pro;
}

/* u3m_sole_home(): u3m_sole_try() on the home road. inner roads leave
**                  the noun as it is: if it's promoted into a persistent
**                  cache, the exit to home canonicalizes it as it's
**                  taken. TRANSFER, result PRODUCED.
*/
u3_noun
u3m_sole_home(u3_noun som)
{
  if ( &(u3H->rod_u) != u3R ) {
    return som;
  }
  return u3m_sole_try(som);
}

/* bounds for u3m_reclaim_due()
*/
#define _CM_BYC_MAX  (1U << 16)  //  bytecode programs (about 1 KB each)

/* u3m_reclaim_due(): clear home-road caches that have outgrown their
**                    bounds. cheap enough to call after every event.
*/
void
u3m_reclaim_due(void)
{
  c3_w wyt_w = u3h_wyt(u3R->byc.har_p);

  u3_assert( &(u3H->rod_u) == u3R );

  //  bytecode programs can't be freed individually (call sites point
  //  between them), so the table is cleared whole once it reaches its
  //  cap. hanks hold call sites, and must go with it.
  //
  if ( _CM_BYC_MAX <= u3h_wyt(u3R->byc.har_p) ) {
    u3j_reclaim();
    u3n_reclaim();
    u3e_Meter.rcc_d++;
    u3e_Meter.rcp_d += wyt_w;
  }
}
