/// @file

#ifndef U3_MANAGE_H
#define U3_MANAGE_H

// #include "v1/manage.h"
// #include "v2/manage.h"

#include "c3/c3.h"
#include "types.h"
#include "version.h"
#include "rsignal.h"
#include "crib.h"

extern c3_h u3m_Ford_fresh_road_depth_h;

    /** System management.
    **/
      /* u3m_boot(): start the u3 system. return next event, starting from 1.
      */
        c3_d
        u3m_boot(c3_c* dir_c, size_t len_i);

      /* u3m_pier(): make a pier.
      */
        c3_c*
        u3m_pier(c3_c* dir_c);

      /* u3m_boot_lite(): start without checkpointing.
      */
        c3_d
        u3m_boot_lite(size_t len_i);

      /* u3m_stop(): graceful shutdown cleanup. */
        void
        u3m_stop(void);

      /* u3m_bail(): bail out.  Does not return.
      **
      **  Bail motes:
      **
      **    %exit               ::  semantic failure
      **    %evil               ::  bad crypto
      **    %intr               ::  interrupt
      **    %fail               ::  execution failure
      **    %foul               ::  assert failure
      **    %need               ::  network block
      **    %meme               ::  out of memory
      **    %time               ::  timed out
      **    %oops               ::  assertion failure
      */
        c3_i
        //u3m_bail(c3_m how_m) __attribute__((noreturn));
        u3m_bail(u3_noun how_m) __attribute__((noreturn));

      /* u3m_fault(): handle a memory event with libsigsegv protocol.
      */
        c3_i
        u3m_fault(void* adr_v, c3_i ser_i);

      /* u3m_foul(): dirty all pages and disable tracking.
      */
        void
        u3m_foul(void);

      /* u3m_backup(): copy snapshot to .urb/bhk (if it doesn't exist yet).
      */
        c3_o
        u3m_backup(c3_o);

      /* u3m_save(): update the checkpoint.
      */
        void
        u3m_save(void);

      /* u3m_toss(): discard ephemeral memory.
      */
        void
        u3m_toss(void);

      /* u3m_ward(): tend the guardpage.
      */
        void
        u3m_ward(void);

      /* u3m_init(): start the environment.
      */
        void
        u3m_init(size_t len_i);

      /* u3m_pave(): instantiate or activate image.
      */
        void
        u3m_pave(c3_o nuu_o);

      /* u3m_signal(): treat a nock-level exception as a signal interrupt.
      */
        void
        u3m_signal(c3_m sig_m);

      /* u3m_file(): load file, as atom, or bail.
      */
        u3_noun
        u3m_file(c3_c* pas_c);

      /* u3m_error(): bail out with %exit, ct_pushing error.
      */
        c3_i
        u3m_error(c3_c* str_c);

      /* u3m_road_min: the fewest pages a new road can have (roads are
      **               page-aligned). a leap into less bails %meme on
      **               the road it leaves: the new road wouldn't have
      **               room for its heap, cell cache and first tables.
      */
#       define u3m_road_min  16

      /* u3m_hate(): new, integrated leap mechanism (enter). until the
      **             caller sets a trap on the new road, a bail there
      **             goes back to the road that entered it, and bails
      **             again there (see u3m_bail()).
      */
        void
        u3m_hate(c3_w pad_w);

      /* u3m_love(): return product from leap.
      */
        u3_noun
        u3m_love(u3_noun pro);

        c3_w
        u3m_road_depth(void);

      /* u3m_soft(): system soft wrapper.  unifies unix and nock errors.
      **
      **  Produces [%$ result] or [%error (list tank)].
      */
        u3_noun
        u3m_soft(c3_w mil_w, u3_funk fun_f, u3_noun arg);

      /* u3m_soft_with(): u3m_soft(), running [hom_f] (if any) on success,
      **                  back on the home road before anything is taken.
      */
        u3_noun
        u3m_soft_with(c3_w      mil_w,
                      u3_funk   fun_f,
                      u3_noun   arg,
                      void    (*hom_f)(void));

      /* u3m_soft_cax(): descend into virtualization context, with cache.
      */
        u3_noun
        u3m_soft_cax(u3_funq fun_f, u3_noun aga, u3_noun agb);

      /* u3m_soft_slam: top-level call.
      */
        u3_noun
        u3m_soft_slam(u3_noun gat, u3_noun sam);

      /* u3m_soft_nock: top-level nock.
      */
        u3_noun
        u3m_soft_nock(u3_noun bus, u3_noun fol);

      /* u3m_soft_sure(): top-level call assumed correct.
      */
        u3_noun
        u3m_soft_sure(u3_funk fun_f, u3_noun arg);

      /* u3m_soft_run(): descend into virtualization context.
      */
        u3_noun
        u3m_soft_run(u3_noun gul,
                     u3_funq fun_f,
                     u3_noun aga,
                     u3_noun agb);

      /* u3m_soft_esc(): namespace lookup to (unit ,*).
      */
        u3_noun
        u3m_soft_esc(u3_noun ref, u3_noun sam);


      /* u3m_quac: memory report.
      */
        typedef struct _u3m_quac {
          c3_c* nam_c;
          c3_w  siz_w;
          struct _u3m_quac** qua_u;
        } u3m_quac;

      /* u3m_mark(): mark all nouns in the road.
      */
        u3m_quac**
        u3m_mark();

      /* u3m_vgrab_check(): if u3o_check_corrupt is set, garbage-collect
      **                    the world plus extra roots counting references,
      **                    so the sweep frees leaks and repairs counts
      **                    (as u3o_debug_ram does), quietly; then clear
      **                    it.
      */
        void
        u3m_vgrab_check(u3_noun* som, c3_z len_z);

#       define u3m_grab_check(...) ({                         \
          u3_noun _args[] = { __VA_ARGS__ };                  \
          u3m_vgrab_check(_args, sizeof(_args) / sizeof(u3_noun)); \
        })

      /* u3m_grab(): garbage-collect the world, plus extra roots.
      */
        void
        u3m_vgrab(u3_noun* som, c3_z len_z);

#       define u3m_grab(...) ({                               \
          u3_noun _args[] = {__VA_ARGS__};                    \
          u3m_vgrab(_args, sizeof(_args) / sizeof(u3_noun));  \
          })

      /* u3m_water(): produce high and low watermarks.  Asserts u3R == u3H.
      */
        void
        u3m_water(u3_post* low_p, u3_post* hig_p);

      /* u3m_pretty(): dumb prettyprint to string.  RETAIN.
      */
        c3_c*
        u3m_pretty(u3_noun som);

      /* u3m_pretty_road(): dumb prettyprint to string. Road allocation
      */
        c3_c*
        u3m_pretty_road(u3_noun som);

      /* u3m_pretty_path(): prettyprint a path to string.  RETAIN.
      */
        c3_c*
        u3m_pretty_path(u3_noun som);

      /* u3m_p(): dumb print with caption.  RETAIN.
      */
        void
        u3m_p(const c3_c* cap_c, u3_noun som);

      /* u3m_tape(): dump a tape to stdout.
      */
        void
        u3m_tape(u3_noun tep);

      /* u3m_wall(): dump a wall to stdout.
      */
        void
        u3m_wall(u3_noun wol);

      /* u3m_reclaim: clear persistent caches to reclaim memory.
      */
        void
        u3m_reclaim(void);

      /* u3m_reclaim_due(): clear home-road caches that have outgrown
      **                    their bounds.
      */
        void
        u3m_reclaim_due(void);

      /* u3m_pack: compact (defragment) memory, returns u3a_open delta.
      */
        c3_w
        u3m_pack(void);
        
      /* u3m_sole_try(): canonicalize the noun against the home-road set,
      **                 on any road (on inner roads, junior cells only).
      */
        u3_noun
        u3m_sole_try(u3_noun som);

      /* u3m_sole_visit_size(): restart u3m_sole_try()'s visited set at
      **                        2^log_y entries, growing up to 2^max_y (0
      **                        for the usual ceiling) (tests). home road
      **                        only.
      */
        void
        u3m_sole_visit_size(c3_y log_y, c3_y max_y);

      /* u3m_Ream_tel_t: u3m_sole_ream() measures what it frees.
      */
        extern c3_t u3m_Ream_tel_t;

      /* u3m_Ream_fre_ds: bytes the last measured rebuild freed, by root in
      **                  the order walked: memo, ford, bytecode keys, warm,
      **                  bash, hot, cold. a duplicate is freed from the
      **                  later of the roots that hold it.
      */
#       define u3m_ream_roots  7
        extern c3_ds u3m_Ream_fre_ds[u3m_ream_roots];

      /* u3m_crib_report(): log every crib's fills and drops at its
      **                    ceiling since the last call. between events.
      */
        void
        u3m_crib_report(void);

      /* u3m_map_lazy: mmap() flag for a private mapping that is only
      **   address space until it's touched.
      **
      **   linux charges a writable private mapping against its commit
      **   limit when it's made, and in the default (heuristic) overcommit
      **   mode refuses one larger than RAM plus swap outright -- whatever
      **   it would actually come to use. MAP_NORESERVE opts the mapping
      **   out of that, so a loom costs what is touched, not what is
      **   addressable. the flag stays with the mapping across mprotect(),
      **   but not across a mmap(MAP_FIXED) over it: every anonymous
      **   remapping of loom pages must pass it again.
      **
      **   it changes nothing under vm.overcommit_memory=2, where linux
      **   ignores it, or on macOS, which never reserves. it is absent on
      **   some BSDs, and on windows, where the loom is reserved by
      **   u3_wnd_loom_init() instead.
      */
#       ifdef MAP_NORESERVE
#         define u3m_map_lazy  MAP_NORESERVE
#       else
#         define u3m_map_lazy  0
#       endif

      /* u3m_yard_size(): reserve the runtime's yards (see crib.h):
      **                  [wok_i] bytes of scratch and [res_i] for results
      **                  (0 for the usual: a quarter of the loom, and an
      **                  eighth). from u3m_init(); again from tests, on
      **                  the home road, with both yards empty.
      */
        void
        u3m_yard_size(size_t wok_i, size_t res_i);

      /* u3m_yard_meas(): measurement: read the yards' meters into
      **                  u3e_Meter, before it's reported.
      */
        void
        u3m_yard_meas(void);

      /* u3m_sole_visit_cap(): the visited set's capacity (tests).
      */
        c3_d
        u3m_sole_visit_cap(void);

      /* u3m_sole_home(): u3m_sole_try() on the home road; inner roads
      **                  leave the noun to the exit home.
      */
        u3_noun
        u3m_sole_home(u3_noun som);

      /* u3m_sole_find_cell(): the member equal to a cell of mug [mug_h]
      **                       and canonical children [hed] [tel], or
      **                       none (not retained).
      */
        u3_weak
        u3m_sole_find_cell(c3_h mug_h, u3_noun hed, u3_noun tel);

      /* u3m_sole_find_atom(): the member equal to junior atom [jun], or
      **                       none (not retained).
      */
        u3_weak
        u3m_sole_find_atom(u3_atom jun);

      /* u3m_sole_add(): make [new], equal to no member, a member; 0 if
      **                 it stays out: past the set's reach (128 GiB of
      **                 home heap at 64 bits), or one too many with the
      **                 same mug (255 fit).
      */
        c3_t
        u3m_sole_add(u3_noun new);

      /* u3m_sole_note(): the exit home's take produced [som], which
      **                  holds a noun that isn't a member (see
      **                  u3m_sole_mend()). past the notes' ceiling it's
      **                  left as it is.
      */
        void
        u3m_sole_note(u3_noun som);

      /* u3m_sole_note_size(): the notes' ceiling is [max_w] entries (0
      **                       for the usual one) (tests). home road only.
      */
        void
        u3m_sole_note_size(c3_w max_w);

      /* u3m_sole_mend(): canonicalize in place every noun noted by the
      **                  takes of an exit home. the product has been
      **                  taken: junior memory holds no home noun that
      **                  isn't counted.
      */
        void
        u3m_sole_mend(void);

      /* u3m_sole_ream(): rebuild the home-road hashcons set from
      **                  persistent tables.
      */
        void
        u3m_sole_ream(void);

      /* u3m_Pave_f: called partway through building a new road's tables
      **             (tests).
      */
        extern void (*u3m_Pave_f)(void);

      /* u3m_Love_f: called as an exit to home starts its takes (tests).
      */
        extern void (*u3m_Love_f)(void);

      /* u3m_hold(), u3m_hold_done(): hold off async signals (alarm,
      **   interrupt, term) for work that must finish together, such as a
      **   write to home memory and its count, or an operation on the
      **   off-loom home-road hashcons set. a signal that arrives meanwhile
      **   is raised by u3m_hold_done(), as its handler would have; a held
      **   term is never replaced. the sampler skips while signals are
      **   held, since it runs on the home road and may change the set. a
      **   stack overflow can't be held: code between the two must stay
      **   shallow, and if one lands there, the process aborts, since
      **   the work is left half done. nor may it bail; if it does anyway,
      **   u3m_bail() ends the hold, and raises a held signal in the
      **   bail's place. both are always inlined, so neither
      **   adds a call to the code between.
      */
        extern volatile c3_w u3m_Hold_w;
        extern volatile c3_m u3m_Held_m;

        void
        u3m_hold_raise(void);

        static inline __attribute__((always_inline)) void
        u3m_hold(void)
        {
          u3m_Hold_w++;
          __atomic_signal_fence(__ATOMIC_SEQ_CST);
        }

        static inline __attribute__((always_inline)) void
        u3m_hold_done(void)
        {
          __atomic_signal_fence(__ATOMIC_SEQ_CST);
          if ( (0 == --u3m_Hold_w) && u3m_Held_m ) {
            u3m_hold_raise();
          }
        }

      /* u3m_sole_tend(): between events, resize the home-road set's
      **                  tables if their load has left its range.
      */
        void
        u3m_sole_tend(void);

      /* u3m_sole_tab_meas(): the compact table's meters (6) since the
      **                      last call.
      */
        void
        u3m_sole_tab_meas(c3_d* met_d);

      /* u3m_sole_hint(): record the home-road hashcons set's size,
      **                  to size its next rebuild.
      */
        void
        u3m_sole_hint(void);

      /* u3m_sole_lose(): remove [som], about to be freed, from the
      **                  home-road hashcons set (see u3a_sole_has()).
      */
        void
        u3m_sole_lose(u3_noun som);

      /* u3m_sole_stat(): the home-road hashcons set's atoms, cells,
      **                  and estimated process memory in bytes.
      */
        void
        u3m_sole_stat(c3_d* vat_d, c3_d* cel_d, c3_d* byt_d);

      /* u3m_sole_meas(): the home-road cell table's buckets, and the
      **                  pages an on-loom copy would have written since
      **                  the last call (0 unless measuring).
      */
        void
        u3m_sole_meas(c3_d* buc_d, c3_d* pag_d);

    /*  Urbit time: 128 bits, leap-free.
    **
    **  High 64 bits: 0x8000.000c.cea3.5380 + Unix time at leap 25 (Jul 2012)
    **  Low 64 bits: 1/2^64 of a second.
    **
    **  Seconds per Gregorian 400-block: 12.622.780.800
    **  400-blocks from 0 to 0AD: 730.692.561
    **  Years from 0 to 0AD: 292.277.024.400
    **  Seconds from 0 to 0AD: 9.223.372.029.693.628.800
    **  Seconds between 0A and Unix epoch: 62.167.219.200
    **  Seconds before Unix epoch: 9.223.372.091.860.848.000
    **  The same, in C hex notation: 0x8000000cce9e0d80ULL
    **
    **  XX: needs to be adjusted to implement Google leap-smear time.
    */
      /* u3m_time_sec_in(): urbit seconds from unix time.
      **
      ** Adjust (externally) for future leap secs!
      */
        c3_d
        u3m_time_sec_in(c3_w unx_w);

      /* u3m_time_sec_out(): unix time from urbit seconds.
      **
      ** Adjust (externally) for future leap secs!
      */
        c3_w
        u3m_time_sec_out(c3_d urs_d);

      /* u3m_time_fsc_in(): urbit fracto-seconds from unix microseconds.
      */
        c3_d
        u3m_time_fsc_in(c3_w usc_w);

      /* u3m_time_fsc_out: unix microseconds from urbit fracto-seconds.
      */
        c3_w
        u3m_time_fsc_out(c3_d ufc_d);

      /* u3m_time_in_tv(): urbit time from struct timeval.
      */
        u3_atom
        u3m_time_in_tv(struct timeval* tim_tv);

      /* u3m_time_out_tv(): struct timeval from urbit time.
      */
        void
        u3m_time_out_tv(struct timeval* tim_tv, u3_noun now);

      /* u3m_time_in_ts(): urbit time from struct timespec.
      */
        u3_atom
        u3m_time_in_ts(struct timespec* tim_ts);
        #if defined(U3_OS_linux) || defined(U3_OS_windows)
        /* u3m_time_t_in_ts(): urbit time from time_t.
        */
        u3_atom
        u3m_time_t_in_ts(time_t tim);
        #endif
        
      /* u3m_time_out_ts(): struct timespec from urbit time.
      */
        void
        u3m_time_out_ts(struct timespec* tim_ts, u3_noun now);

      /* u3m_time_out_it(): struct itimerval from urbit time gap.
      ** returns true if it_value is set to non-zero values, false otherwise
      */
        c3_t
        u3m_time_out_it(struct itimerval* tim_it, u3_noun gap);

      /* u3m_time_gap_ms(): (wen - now) in ms.
      */
        c3_d
        u3m_time_gap_ms(u3_noun now, u3_noun wen);

      /* u3m_timer_set(): push a new timer to the timer stack.
      ** gap is @dr, gap != 0
      */
        void
        u3m_timer_set(u3_atom gap);

      /* u3m_timer_pop(): pop a timer off the timer stack.
      ** timer stack must be non-empty
      */
        void
        u3m_timer_pop(void);

      /* u3m_time_gap_in_mil(): urbit time gap from milliseconds
      */
        u3_atom
        u3m_time_gap_in_mil(c3_w mil_w);

#endif /* ifndef U3_MANAGE_H */
