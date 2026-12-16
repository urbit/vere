/// @file

#ifndef U3_OPTIONS_H
#define U3_OPTIONS_H

#include "c3/c3.h"
#include "types.h"

  /** Constants.
  **/
    /* u3o_sand_default: megabytes of the sand zone of an inner road
    **   unless configured.
    */
#     ifdef VERE64
#       define u3o_sand_default  8
#     else
#       define u3o_sand_default  4
#     endif

  /** Data structures.
  **/
    /* u3o_config: process / system configuration.
    */
      typedef struct _u3o_config {
        u3_noun who;                          //  single identity
        c3_c*   dir_c;                        //  execution directory (pier)
        c3_c*   eph_c;                        //  ephemeral file
        c3_h    wag_h;                        //  flags (both ways)
        size_t  wor_i;                        //  loom word-length (<= u3a_words)
        c3_w    tos_w;                        //  loom toss skip-length
        c3_w    hap_w;                        //  transient memoization cache size
        c3_w    per_w;                        //  persistent memoization cache size
        c3_w    san_w;                        //  sand zone of an inner road, in MB; 0: none
        void (*stderr_log_f)(c3_c*);          //  errors from c code
        void (*slog_f)(u3_noun);              //  function pointer for slog
        void (*slog_text_f)(c3_h,             //  slog a caption (or none)
                            u3_weak,          //    and C text, or 0: built
                            const c3_c*);     //    as a tank for slog_f
        void (*sign_hold_f)(void);            //  suspend system signal regime
        void (*sign_move_f)(void);            //  restore system signal regime
      } u3o_config;

    /* u3o_flag: process/system flags.
    **
    **  _debug flags are set outside u3 and heard inside it.
    **  _check flags are set inside u3 and heard outside it.
    */
      enum u3o_flag {                         //  execution flags
        u3o_debug_ram     = 1 <<  0,          //  debug: gc
        u3o_debug_cpu     = 1 <<  1,          //  debug: profile
        u3o_check_corrupt = 1 <<  2,          //  check: gc memory
        u3o_check_fatal   = 1 <<  3,          //  check: unrecoverable
        u3o_verbose       = 1 <<  4,          //  be remarkably wordy
        u3o_dryrun        = 1 <<  5,          //  don't touch checkpoint
        u3o_quiet         = 1 <<  6,          //  disable ~&
        u3o_hashless      = 1 <<  7,          //  disable hashboard
        u3o_trace         = 1 <<  8,          //  enables trace dumping
        u3o_no_demand     = 1 <<  9,          //  disables demand paging
        u3o_auto_meld     = 1 << 10,          //  enables meld under pressure
        u3o_soft_mugs     = 1 << 11,          //  continue replay on mismatch
        u3o_swap          = 1 << 12,          //  enables ephemeral file
        u3o_toss          = 1 << 13,          //  reclaim often
        u3o_leak_crash    = 1 << 14,          //  crash if leak when gc (unless check_corrupt)
        u3o_yolo          = 1 << 15,          //  no brakes!
        u3o_no_migrate    = 1 << 16,          //  replay without disk migration
        u3o_read_ahead    = 1 << 17,          //  read the image ahead (offline)
      };

  /** Globals.
  **/
    /* u3_Config / u3C: global memory control.
    */
      extern u3o_config u3o_Config;
#     define u3C u3o_Config

#endif /* ifndef U3_OPTIONS_H */
