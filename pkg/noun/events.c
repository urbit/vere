//! @file events.c
//!
//! incremental, orthogonal, paginated loom snapshots
//!
//! ### components
//!
//!   - page: 16KB chunk of the loom.
//!   - image (u3e_image, image.bin): low contiguous loom pages,
//!     (in practice, the home road heap). indexed from low to high:
//!     in-order on disk. in a file-backed mapping by default.
//!   - patch memory (memory.bin): new or changed pages since the last snapshot
//!   - patch control (u3e_control control.bin): patch metadata, watermarks,
//!     and indices/checksums for pages in patch memory.
//!
//! ### initialization (u3e_live())
//!
//!   - with the loom already mapped, all pages are marked dirty in a bitmap.
//!   - if snapshot is missing or partial, empty segments are created.
//!   - if a patch is present, it's applied (crash recovery).
//!   - snapshot segments are mapped or copied onto the loom;
//!     all included pages are marked clean and protected (read-only).
//!
//! #### page faults (u3e_fault())
//!
//!   - stores into protected pages generate faults (currently SIGSEGV,
//!     handled outside this module).
//!   - faults are handled by dirtying the page and switching protections to
//!     read/write.
//!   - a guard page is initially placed in the approximate middle of the free
//!     space between the heap and stack at the time of the first page fault.
//!     when a fault is detected in the guard page, the guard page is recentered
//!     in the free space of the current road. if the guard page cannot be
//!     recentered, then memory exhaustion has occurred.
//!
//! ### updates (u3e_save())
//!
//!   - all updates to a snapshot are made through a patch.
//!   - high/low watermarks are established,
//!     and dirty pages below the low mark are added to the patch.
//!     - modifications have been caught by the fault handler.
//!     - newly-used pages are automatically included (preemptively dirtied).
//!     - unused, innermost pages are reclaimed (segments are truncated to the
//!       high/low watermarks; the last page in each is always adjacent to the
//!       contiguous free space).
//!   - patch pages are written to memory.bin, metadata to control.bin.
//!   - the patch is applied to the snapshot segments, in-place.
//!   - segments are fsync'd; patch files are deleted.
//!   - memory protections (and file-backed mappings) are re-established.
//!
//! ### invariants
//!
//!  definitions:
//!    - a clean page is PROT_READ and 0 in the bitmap
//!    - a dirty page is (PROT_READ|PROT_WRITE) and 1 in the bitmap
//!    - the guard page is PROT_NONE and 1 in the bitmap
//!
//!  assumptions:
//!    - all memory access patterns are outside-in, a page at a time
//!      - ad-hoc exceptions are supported by calling u3e_ward()
//!
//!  - there is a single guard page, between the segments
//!  - dirty pages only become clean by being:
//!    - loaded from a snapshot during initialization
//!    - present in a snapshot after save
//!  - clean pages only become dirty by being:
//!    - modified (and caught by the fault handler)
//!    - orphaned due to segment truncation (explicitly dirtied)
//!  - at points of quiescence (initialization, after save)
//!    - all pages of the image are clean
//!    - all other pages are dirty
//!
//! ### limitations
//!
//!   - loom page size is fixed (16 KB), and must be a multiple of the
//!     system page size.
//!   - update atomicity is crucial:
//!     - patch application must either completely succeed or
//!       leave on-disk segments (memory image) intact.
//!     - unapplied patches can be discarded (triggering event replay),
//!       but once patch application begins it must succeed.
//!     - may require integration into the overall signal-handling regime.
//!   - any errors are handled with assertions; error messages are poor;
//!     failed/partial writes are not retried, except a fresh image's.
//!
//! ### enhancements
//!
//!   - use platform specific page fault mechanism (mach rpc, userfaultfd, &c).
//!   - parallelism (conflicts with demand paging)
//!

#include "events.h"

#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <stddef.h>

#include "hashtable.h"
#include "log.h"
#include "manage.h"
#include "murmur3.h"
#include "nock.h"
#include "options.h"
#include "retrieve.h"
#include "vortex.h"

#include <sys/time.h>
#include <time.h>

#ifndef U3_OS_windows
#include <stdlib.h>
#include <sys/uio.h>
#include <unistd.h>
#endif

#ifdef U3_OS_osx
#include <pthread.h>
#include <signal.h>
#endif

#ifdef U3_OS_windows
#include "wloom.h"
#include <psapi.h>
#endif

#ifdef U3_OS_osx
#include <sys/param.h>
#include <mach/mach.h>
#endif

/* _ce_len:       byte length of pages
** _ce_len_words: word length of pages
** _ce_page:      byte length of a single page
** _ce_ptr:       void pointer to a page
*/
#define _ce_len(i)        ((size_t)(i) << (u3a_page + u3a_word_bytes_shift))
#define _ce_len_words(i)  ((size_t)(i) << u3a_page)
#define _ce_page          _ce_len(1)
#define _ce_ptr(i)        ((void *)((c3_c*)u3_Loom + _ce_len(i)))

/* _ce_patch_bat: most pages in one read or write of a patch. it bounds
**                the buffers below and the i/o vector, and keeps a
**                transfer far under the most the host takes in one call.
*/
#define _ce_patch_bat     256

/* _ce_fresh_part: a save writes a fresh image, not a patch, when at
**                 least one page in [_ce_fresh_part] of the image it
**                 leaves is dirty. at one in two the paths write the
**                 same bytes: a patch writes a dirty page twice, a
**                 fresh image every page once. a lower threshold can
**                 be faster on a fast disk, and writes more on any.
*/
#define _ce_fresh_part    2

/// Snapshotting system.
u3e_pool u3e_Pool;

/// Measurement (jb/measure-base). See events.h.
///
///   every first write to a clean page faults (one fault per page per
///   snapshot interval). the fault handler records the current phase
///   and, from palloc's page directory, which part of an allocation the
///   faulting store hit. at each snapshot, the patch pages are tallied
///   by those attributes. separately, after each task, dirty pages are
///   hashed to find every page the task changed (not just first writes),
///   for the per-event overlap measurement.
///
///   all state is off-loom; the fault-handler path only does stores into
///   preallocated arrays.
///
volatile c3_y u3e_Phase;
u3e_meter     u3e_Meter;
u3e_toil      u3e_Toil;

static c3_h _ce_muk_page(void* ptr_v);

/* page kinds, by where the first store landed
*/
enum {
  _ce_kin_other = 0,  //  outside the home heap directory's range
  _ce_kin_dir   = 1,  //  the home heap's page directory
  _ce_kin_crag  = 2,  //  in-page chunk metadata (u3a_crag)
  _ce_kin_w0    = 3,  //  word 0 of a chunk (refcount, for nouns)
  _ce_kin_w1    = 4,  //  word 1 of a chunk (mug, for nouns)
  _ce_kin_body  = 5,  //  any later word of a chunk
  _ce_kin_large = 6,  //  page of a multi-page allocation
  _ce_kin_free  = 7,  //  free page
  _ce_kin_max   = 8
};

static const c3_c* _ce_pha_names[u3e_pha_max] = {
  "none", "cue", "poke", "peek", "road",
  "take-pro", "take-jet", "take-byc", "take-per", "take-for", "take-dup",
  "ford-drop",
  "reap-jet", "reap-byc", "reap-per", "reap-for", "reap-dup",
  "roc-lose", "roc-misc", "mug-roc", "feck", "etch", "jam", "io-free",
  "post", "save", "task", "pack",
  "rec-wish", "rec-han", "rec-byc", "rec-memo", "rec-dup",
  "trim-per", "trim-for",
  "mend",
  "take-pek", "jam-pek", "free-pek"
};

static const c3_c* _ce_kin_names[_ce_kin_max] = {
  "other", "dir", "crag", "w0", "w1", "body", "large", "free"
};

static const c3_c* _ce_tab_names[8] = {
  "war", "cod", "han", "bas", "byc", "per", "for", "dup"
};

#define _CE_MEAS_LOGS 16

static struct {
  c3_t   on_t;                  //  measuring (NB: not c3_o; c3y is 0)
  c3_t   has_t;                 //  per-event hashing enabled
  FILE*  fil_u;                 //  log file
  c3_w   pag_w;                 //  pages tracked (u3P.pag_w at init)
  c3_y*  pha_y;                 //  [pag] phase at first fault
  c3_y*  kin_y;                 //  [pag] kind at first fault
  c3_y*  log_y;                 //  [pag] chunk size log2 at first fault
  c3_y*  fla_y;                 //  [pag] 1: faulted this interval
                                //        2: faulted this task
                                //        4: hash valid
  c3_h*  has_h;                 //  [pag] page hash at last task end
  c3_w*  tem_w;                 //  [pag] scratch: pages changed by a task
  c3_d   tal_d[u3e_pha_max][_ce_kin_max][_CE_MEAS_LOGS];
  c3_d   uns_d;                 //  patch pages with no fault this interval
  c3_d   tak_d;                 //  tasks this interval
  c3_d   wok_d[u3e_wok_max][2]; //  [kind] tasks, microseconds this interval
  c3_d   lon_d;                 //  longest event this interval, microseconds
  c3_d   pek_d;                 //  longest peek this interval, microseconds
  c3_d   sen_d;                 //  when the last message was seen
  c3_d   end_d;                 //  when the last task or save ended
  c3_d   run_d;                 //  when this run of work began
  c3_t   bak_t;                 //  the last message followed work at once
  c3_d   wai_d[5];              //  this interval: peeks that followed work
                                //  at once, the sum and the most of the
                                //  bound on their wait; events that did;
                                //  the longest run of work
  c3_d   hol_d[4];              //  effects this interval: events released,
                                //  microseconds held, the longest hold,
                                //  times any were released
  c3_d   com_d[5];              //  log commits this interval: commits,
                                //  events, bytes, microseconds writing,
                                //  the longest write
  c3_d   bat_d[8];              //  commits by events in the batch: 1, 2,
                                //  3-4, 5-8, 9-16, 17-32, 33-64, more
  c3_d   las_d;                 //  the last event computed, microseconds
  c3_d   van_d[27][3];          //  [vane a-z, other] events this interval,
                                //  their microseconds, the longest
  c3_d   vat_d[27];             //  [vane] the longest's card tag
  c3_d   cru_d[8][3];           //  [cause] first failures this interval,
                                //  their microseconds, those recovered
  c3_d   flt_d[2][2];           //  page faults (minor, major) so far, at
                                //  the last save's end and this save's start
  c3_d   map_d[5];              //  the last save's mapping: shared (1)
                                //  or private, kept (1) or mapped whole,
                                //  pages copied out of the shared
                                //  mapping since the save before, runs
                                //  and pages mapped again
  c3_y*  alf_y;                 //  [pag] page records and allocation:
                                //        1: dirtied by a free's page
                                //           record this interval
                                //        2: then allocated into
                                //        4: first written by a chunk
                                //           allocation this interval
} _ce_meas;

/* _ce_meas_us(): wall-clock microseconds.
*/
static c3_d
_ce_meas_us(void)
{
  struct timeval tim_u;

  gettimeofday(&tim_u, 0);
  return ((c3_d)tim_u.tv_sec * 1000000) + (c3_d)tim_u.tv_usec;
}

/* _CE_MEAS_BACK: a message seen within this many microseconds of the
**                last task's end counts as having followed it at once.
*/
#define _CE_MEAS_BACK  2000

/* _ce_meas_gap(): [now_d] less [was_d], or 0 if a count fell.
**
**   on macos, getrusage()'s minor faults are the task's faults less
**   its page-ins, and one fault can page in a cluster. so the count
**   falls when page-ins outrun faults, as they do during a save.
*/
static c3_d
_ce_meas_gap(c3_d now_d, c3_d was_d)
{
  return ( now_d > was_d ) ? (now_d - was_d) : 0;
}

/* _ce_cru_names: causes of an event's first failure (u3e_measure_crud()).
*/
static const c3_c* _ce_cru_names[8] = {
  "exit", "meme", "alrm", "intr", "over", "oops", "evil", "other"
};

/* _ce_meas_load(): the host's 1-minute load average, times 100.
*/
static c3_d
_ce_meas_load(void)
{
#ifndef U3_OS_windows
  double lod_f;

  if ( 1 == getloadavg(&lod_f, 1) ) {
    return (c3_d)(lod_f * 100.0);
  }
#endif
  return 0;
}

/* _ce_meas_cpus(): processors online on the host, or 0.
*/
static c3_w
_ce_meas_cpus(void)
{
#ifdef U3_OS_windows
  SYSTEM_INFO inf_u;

  GetSystemInfo(&inf_u);
  return (c3_w)inf_u.dwNumberOfProcessors;
#else
  long num_i = sysconf(_SC_NPROCESSORS_ONLN);

  return ( num_i > 0 ) ? (c3_w)num_i : 0;
#endif
}

/* _ce_meas_faults(): the process's page faults so far: minor (no I/O)
**                    and major (read from disk). zeros on windows.
*/
static void
_ce_meas_faults(c3_d* flt_d)
{
  flt_d[0] = flt_d[1] = 0;

#ifndef U3_OS_windows
  {
    struct rusage rus_u;

    if ( !getrusage(RUSAGE_SELF, &rus_u) ) {
      flt_d[0] = (c3_d)rus_u.ru_minflt;
      flt_d[1] = (c3_d)rus_u.ru_majflt;
    }
  }
#endif
}

/* _ce_meas_peak(): the most this process has had resident, in bytes;
**                  0 where the system doesn't say.
*/
static c3_d
_ce_meas_peak(void)
{
#if defined(U3_OS_windows)
  PROCESS_MEMORY_COUNTERS mem_u;

  if ( K32GetProcessMemoryInfo(GetCurrentProcess(), &mem_u, sizeof(mem_u)) ) {
    return (c3_d)mem_u.PeakWorkingSetSize;
  }
  return 0;
#else
  struct rusage rus_u;

  if ( getrusage(RUSAGE_SELF, &rus_u) ) {
    return 0;
  }
#  if defined(U3_OS_osx)
  return (c3_d)rus_u.ru_maxrss;
#  else
  return (c3_d)rus_u.ru_maxrss << 10;
#  endif
#endif
}

/* _ce_meas_readable(): yes if loom word [som_p] can be read safely.
*/
static inline c3_t
_ce_meas_readable(u3_post som_p)
{
  c3_w pag_w = som_p >> u3a_page;
  return (som_p < u3C.wor_i) && (pag_w < u3P.pag_w) && (pag_w != u3P.gar_w);
}

/* _ce_meas_kind(): classify a store into home-road page [pag_w].
**                  reads only; called from the fault handler.
*/
static c3_y
_ce_meas_kind(c3_w pag_w, u3_post off_p, c3_y* log_y)
{
  u3a_road* rod_u = &(u3H->rod_u);
  c3_w      off_w = rod_u->rut_p >> u3a_page;
  u3_post   dir_p = rod_u->hep.pag_p;

  *log_y = 0;

  if ( dir_p && (off_p >= dir_p) && (off_p < (dir_p + rod_u->hep.siz_w)) ) {
    return _ce_kin_dir;
  }

  if ( !dir_p || (pag_w < off_w) || ((pag_w - off_w) >= rod_u->hep.len_w) ) {
    return _ce_kin_other;
  }

  //  NB: we are in the fault handler. never read the guard page or
  //  outside the loom, or we fault again and die.
  //
  if ( !_ce_meas_readable(dir_p + (pag_w - off_w)) ) {
    return _ce_kin_other;
  }

  {
    u3_post cag_p = (u3to(u3_post, dir_p))[pag_w - off_w];

    if ( u3a_free_pg == cag_p ) return _ce_kin_free;
    if ( (u3a_head_pg == cag_p) || (u3a_rest_pg == cag_p) ) {
      return _ce_kin_large;
    }

    if (  !_ce_meas_readable(cag_p)
       || !_ce_meas_readable(cag_p + c3_wiseof(u3a_crag) - 1) )
    {
      return _ce_kin_other;
    }

    {
      u3a_crag* pag_u = u3to(u3a_crag, cag_p);
      c3_s      log_s = pag_u->log_s;
      c3_w      wof_w = off_p & ((((c3_w)1) << u3a_page) - 1);
      c3_w      chu_w = wof_w >> log_s;
      c3_w      wic_w = wof_w & ((((c3_w)1) << log_s) - 1);

      if ( (log_s < u3a_min_log) || (log_s >= u3a_page) ) {
        return _ce_kin_other;  //  not a chunk page after all
      }

      *log_y = (c3_y)log_s;

      if ( chu_w < u3a_Hunk[log_s - u3a_min_log].hun_s ) {
        return _ce_kin_crag;
      }

      return ( 0 == wic_w ) ? _ce_kin_w0
           : ( 1 == wic_w ) ? _ce_kin_w1
           : _ce_kin_body;
    }
  }
}

/* _ce_meas_fault(): record a first write to [pag_w]. fault-handler safe.
*/
static inline void
_ce_meas_fault(c3_w pag_w, u3_post off_p)
{
  if ( !_ce_meas.on_t || (pag_w >= _ce_meas.pag_w) ) {
    return;
  }

  c3_y log_y = 0;
  c3_y kin_y = ( u3e_pha_pack == u3e_Phase )
             ? _ce_kin_other  //  page metadata is in flux
             : _ce_meas_kind(pag_w, off_p, &log_y);

  _ce_meas.pha_y[pag_w] = u3e_Phase;
  _ce_meas.kin_y[pag_w] = kin_y;
  _ce_meas.log_y[pag_w] = log_y;
  _ce_meas.fla_y[pag_w] |= 3;
}

/* _ce_meas_page(): tally a page going into a patch.
*/
static inline void
_ce_meas_page(c3_w pag_w)
{
  if ( !_ce_meas.on_t || (pag_w >= _ce_meas.pag_w) ) {
    return;
  }

  if ( _ce_meas.fla_y[pag_w] & 1 ) {
    c3_y pha_y = _ce_meas.pha_y[pag_w];
    c3_y kin_y = _ce_meas.kin_y[pag_w];
    c3_y log_y = _ce_meas.log_y[pag_w];

    if ( pha_y >= u3e_pha_max )     pha_y = u3e_pha_none;
    if ( log_y >= _CE_MEAS_LOGS )   log_y = 0;

    _ce_meas.tal_d[pha_y][kin_y][log_y]++;
  }
  else {
    _ce_meas.uns_d++;
  }
}

/* _ce_meas_map_wyt(): entries in a hoon map, read-only.
*/
static c3_d
_ce_meas_map_wyt(u3_noun a)
{
  if ( u3_nul == a ) {
    return 0;
  }
  else {
    u3_noun l = u3h(u3t(a)), r = u3t(u3t(a));
    return 1 + _ce_meas_map_wyt(l) + _ce_meas_map_wyt(r);
  }
}

/* _ce_meas_mem(): this process's memory, in bytes: resident, resident
**                 and anonymous, resident and file-backed, and swapped
**                 (compressed, on macOS); 0 where the system doesn't say.
*/
static void
_ce_meas_mem(c3_d* res_d, c3_d* ano_d, c3_d* fil_d, c3_d* swp_d)
{
  *res_d = *ano_d = *fil_d = *swp_d = 0;

#if defined(U3_OS_linux)
  {
    FILE* fil_u = fopen("/proc/self/status", "r");
    c3_c  lin_c[256];
    unsigned long long kib;

    if ( !fil_u ) {
      return;
    }

    while ( fgets(lin_c, sizeof(lin_c), fil_u) ) {
      if ( 1 == sscanf(lin_c, "VmRSS: %llu", &kib) ) {
        *res_d = (c3_d)kib << 10;
      }
      else if ( 1 == sscanf(lin_c, "RssAnon: %llu", &kib) ) {
        *ano_d = (c3_d)kib << 10;
      }
      else if ( 1 == sscanf(lin_c, "RssFile: %llu", &kib) ) {
        *fil_d = (c3_d)kib << 10;
      }
      else if ( 1 == sscanf(lin_c, "VmSwap: %llu", &kib) ) {
        *swp_d = (c3_d)kib << 10;
      }
    }

    fclose(fil_u);
  }
#elif defined(U3_OS_osx)
  {
    task_vm_info_data_t    inf_u;
    mach_msg_type_number_t cot_u = TASK_VM_INFO_COUNT;

    if ( KERN_SUCCESS == task_info(mach_task_self(), TASK_VM_INFO,
                                   (task_info_t)&inf_u, &cot_u) )
    {
      *res_d = (c3_d)inf_u.resident_size;
      *ano_d = (c3_d)inf_u.internal;
      *fil_d = (c3_d)inf_u.external;
      *swp_d = (c3_d)inf_u.compressed;
    }
  }
#elif defined(U3_OS_windows)
  {
    PROCESS_MEMORY_COUNTERS_EX mem_u;

    if ( K32GetProcessMemoryInfo(GetCurrentProcess(),
                                 (PROCESS_MEMORY_COUNTERS*)&mem_u,
                                 sizeof(mem_u)) )
    {
      *res_d = (c3_d)mem_u.WorkingSetSize;
      *ano_d = (c3_d)mem_u.PrivateUsage;
    }
  }
#endif
}

/* _ce_meter_zero(): reset the meters for a new interval. the cribs'
**   capacities and ceilings are states, and stay.
*/
static void
_ce_meter_zero(void)
{
  c3_d cap_d[7], max_d[7];
  c3_w i_w;

  for ( i_w = 0; i_w < 7; i_w++ ) {
    cap_d[i_w] = u3e_Meter.cib_u[i_w].cap_d;
    max_d[i_w] = u3e_Meter.cib_u[i_w].max_d;
  }
  memset(&u3e_Meter, 0, sizeof(u3e_Meter));

  for ( i_w = 0; i_w < 7; i_w++ ) {
    u3e_Meter.cib_u[i_w].cap_d = cap_d[i_w];
    u3e_Meter.cib_u[i_w].top_d = cap_d[i_w];
    u3e_Meter.cib_u[i_w].max_d = max_d[i_w];
  }
}

/* _ce_meas_save(): report and reset per-interval measurements. the line
**   formats are listed in measure-report.py; keep it in step.
*/
static void
_ce_meas_save(c3_w pgs_w, c3_w sip_w, c3_d bef_d)
{
  FILE* fil_u = _ce_meas.fil_u;
  c3_w  i_w, j_w, k_w;

  if ( !_ce_meas.on_t ) {
    return;
  }

  //  S: the event, the time, the patch's pages, free pages skipped,
  //  tasks, and the image's pages after this save
  //
  fprintf(fil_u, "S %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                 " %" PRIu64 "\n",
                 (c3_d)u3A->eve_d, (c3_d)time(0),
                 (c3_d)pgs_w, (c3_d)sip_w, _ce_meas.tak_d,
                 (c3_d)u3P.img_u.pgs_w);

  //  J: events computed, failed events and peeks: count and
  //  microseconds of each; the longest event; and how long this save
  //  took, up to here (the serf does no work meanwhile)
  //
  fprintf(fil_u, "J %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64,
                 _ce_meas.wok_d[u3e_wok_poke][0], _ce_meas.wok_d[u3e_wok_poke][1],
                 _ce_meas.wok_d[u3e_wok_fail][0], _ce_meas.wok_d[u3e_wok_fail][1],
                 _ce_meas.wok_d[u3e_wok_peek][0], _ce_meas.wok_d[u3e_wok_peek][1],
                 _ce_meas.lon_d, _ce_meas_us() - bef_d);

  //  ...and page faults, minor then major: between the last save and
  //  this one (a save that maps the whole image again drops every page,
  //  so everything the ship uses is faulted back in), then during this
  //  save
  //
  {
    c3_d now_d[2];

    _ce_meas_faults(now_d);
    fprintf(fil_u, " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
                   _ce_meas_gap(_ce_meas.flt_d[1][0], _ce_meas.flt_d[0][0]),
                   _ce_meas_gap(_ce_meas.flt_d[1][1], _ce_meas.flt_d[0][1]),
                   _ce_meas_gap(now_d[0], _ce_meas.flt_d[1][0]),
                   _ce_meas_gap(now_d[1], _ce_meas.flt_d[1][1]));
    _ce_meas.flt_d[0][0] = now_d[0];
    _ce_meas.flt_d[0][1] = now_d[1];
  }

  //  w: tasks that waited. a message seen within _CE_MEAS_BACK of the
  //  last task's end (or a save's) was most likely queued behind it,
  //  and a run is tasks so joined. peeks that followed work at once,
  //  and the sum and the most of the bound on their wait (from the
  //  run's start to when the peek was seen); events that followed work
  //  at once; the longest run; the longest peek; and the host's
  //  1-minute load average, times 100 (0 on windows), and its
  //  processors online
  //
  fprintf(fil_u, "w %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
                 _ce_meas.wai_d[0], _ce_meas.wai_d[1], _ce_meas.wai_d[2],
                 _ce_meas.wai_d[3], _ce_meas.wai_d[4], _ce_meas.pek_d,
                 _ce_meas_load(), (c3_d)_ce_meas_cpus());

  //  c: effects held for the log. an event's effects go to the king
  //  only once the event is committed, and the serf sees a commit only
  //  between tasks. events whose effects were released, the
  //  microseconds between computing each and releasing its effects,
  //  the longest such, and the times any were released (so events per
  //  release is the size of a batch)
  //
  fprintf(fil_u, "c %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
                 _ce_meas.hol_d[0], _ce_meas.hol_d[1],
                 _ce_meas.hol_d[2], _ce_meas.hol_d[3]);

  //  l: commits to the event log. how many, the events and the bytes
  //  of their entries, the microseconds in the write (on the disk
  //  thread: the transaction and its syncs) and the longest such; then
  //  the commits by the number of events in the batch: 1, 2, 3-4, 5-8,
  //  9-16, 17-32, 33-64 and more
  //
  fprintf(fil_u, "l %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                 " %" PRIu64,
                 _ce_meas.com_d[0], _ce_meas.com_d[1], _ce_meas.com_d[2],
                 _ce_meas.com_d[3], _ce_meas.com_d[4]);
  for ( i_w = 0; i_w < 8; i_w++ ) {
    fprintf(fil_u, " %" PRIu64, _ce_meas.bat_d[i_w]);
  }
  fprintf(fil_u, "\n");

  //  v: events computed, by the vane their wire names (- for none,
  //  as on a %crud): how many, their microseconds, the longest, and
  //  the longest's card tag
  //
  for ( i_w = 0; i_w < 27; i_w++ ) {
    if ( _ce_meas.van_d[i_w][0] ) {
      c3_c tag_c[9];

      for ( j_w = 0; j_w < 8; j_w++ ) {
        c3_y byt_y = (c3_y)(_ce_meas.vat_d[i_w] >> (8 * j_w));

        if ( !byt_y ) {
          break;
        }
        tag_c[j_w] = (  ((byt_y >= 'a') && (byt_y <= 'z'))
                     || ((byt_y >= '0') && (byt_y <= '9'))
                     || ('-' == byt_y) ) ? (c3_c)byt_y : '?';
      }
      if ( !j_w ) {
        tag_c[j_w++] = '-';
      }
      tag_c[j_w] = 0;

      fprintf(fil_u, "v %c %" PRIu64 " %" PRIu64 " %" PRIu64 " %s\n",
                     ( 26 == i_w ) ? '-' : (c3_c)('a' + i_w),
                     _ce_meas.van_d[i_w][0], _ce_meas.van_d[i_w][1],
                     _ce_meas.van_d[i_w][2], tag_c);
    }
  }

  //  x: events whose first attempt failed, by cause: how many, the
  //  microseconds the failed attempts took, and how many were then
  //  recovered (the %crud computed, and was logged in the event's
  //  place). the J line counts a recovered event as computed, and
  //  as failed only one that left nothing in the log
  //
  for ( i_w = 0; i_w < 8; i_w++ ) {
    if ( _ce_meas.cru_d[i_w][0] ) {
      fprintf(fil_u, "x %s %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
                     _ce_cru_names[i_w], _ce_meas.cru_d[i_w][0],
                     _ce_meas.cru_d[i_w][1], _ce_meas.cru_d[i_w][2]);
    }
  }

  //  the save is work too: a message that came in during it waited
  //
  _ce_meas.end_d = _ce_meas_us();

  //  Q 0 (a Q line whose first field is 0 is not a sample): the G and
  //  Y lines by kind. gains deferred on atoms and of those cancelled;
  //  alignment's references to atoms and of those at the same
  //  position; home nouns the effects reference and of those atoms
  //
  fprintf(fil_u, "Q 0 %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                 " %" PRIu64 " %" PRIu64 "\n",
                 u3e_Meter.dfa_d, u3e_Meter.dfb_d,
                 u3e_Meter.ala_d, u3e_Meter.alp_d,
                 u3e_Meter.fec_d, u3e_Meter.fea_d);

  for ( i_w = 0; i_w < u3e_pha_max; i_w++ ) {
    for ( j_w = 0; j_w < _ce_kin_max; j_w++ ) {
      for ( k_w = 0; k_w < _CE_MEAS_LOGS; k_w++ ) {
        c3_d num_d = _ce_meas.tal_d[i_w][j_w][k_w];
        if ( num_d ) {
          fprintf(fil_u, "F %s %s %" PRIu64 " %" PRIu64 "\n",
                         _ce_pha_names[i_w], _ce_kin_names[j_w],
                         (c3_d)k_w, num_d);
        }
      }
    }
  }
  fprintf(fil_u, "U %" PRIu64 "\n", _ce_meas.uns_d);

  for ( i_w = 0; i_w < 8; i_w++ ) {
    fprintf(fil_u, "R %s %" PRIu64 " %" PRIu64 " %" PRIu64
                      " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
                   _ce_tab_names[i_w],
                   u3e_Meter.tab_u[i_w].exi_d[1],
                   u3e_Meter.tab_u[i_w].nul_d[1],
                   u3e_Meter.tab_u[i_w].ent_d[1],
                   u3e_Meter.tab_u[i_w].exi_d[0],
                   u3e_Meter.tab_u[i_w].nul_d[0],
                   u3e_Meter.tab_u[i_w].ent_d[0]);
  }

  //  home-road page records and allocation: what dirty-first allocation
  //  and page records off data pages would save
  //
  fprintf(fil_u, "A %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
                 u3e_Meter.fre_cln_d, u3e_Meter.alc_cln_d,
                 u3e_Meter.alc_alt_d, u3e_Meter.alc_reu_d);
  memset(_ce_meas.alf_y, 0, _ce_meas.pag_w);

  //  this process's memory now: resident, anonymous, file-backed, swapped
  //
  {
    c3_d res_d, ano_d, fil_d, swp_d;

    _ce_meas_mem(&res_d, &ano_d, &fil_d, &swp_d);
    fprintf(fil_u, "M %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
                   res_d, ano_d, fil_d, swp_d);
  }

  //  home-road table sizes at this snapshot, and reclaims since the last
  //
  {
    u3a_road* rod_u = &u3H->rod_u;
    fprintf(fil_u, "T %" PRIc3_w " %" PRIc3_w " %" PRIc3_w " %" PRIc3_w
                   " %" PRIc3_w " %" PRIc3_w " %" PRIc3_w " %" PRIc3_w
                   " %" PRIc3_w " %" PRIu64 "\n",
                   u3h_wyt(rod_u->jed.war_p), u3h_wyt(rod_u->jed.cod_p),
                   u3h_wyt(rod_u->jed.han_p), u3h_wyt(rod_u->jed.bas_p),
                   u3h_wyt(rod_u->byc.har_p), u3h_wyt(rod_u->cax.per_p),
                   u3h_wyt(rod_u->cax.for_p), u3h_wyt(rod_u->dup_p),
                   u3h_wyt(rod_u->cax.har_p), _ce_meas_map_wyt(u3A->yot));
    //  C: u3m_reclaim() calls and what they cleared; two retired
    //  fields (older logs: the dedup prune); then bytecode cap clears
    //  and the programs they cleared, which u3m_reclaim() doesn't see
    //
    fprintf(fil_u, "C %" PRIu64 " %" PRIu64 " %" PRIu64
                   " 0 0 %" PRIu64 " %" PRIu64 "\n",
                   u3e_Meter.rec_d, u3e_Meter.rcb_d, u3e_Meter.rch_d,
                   u3e_Meter.rcc_d, u3e_Meter.rcp_d);

    //  bytecode programs: the home table now (count, bytes, formulas only
    //  their key holds), programs looked up from it, and compiles and
    //  additions to it this interval
    //
    {
      c3_d num_d, byt_d, ded_d, use_d;

      u3n_meas(&num_d, &byt_d, &ded_d, &use_d);
      fprintf(fil_u, "P %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                     " %" PRIu64 " %" PRIu64 "\n",
                     num_d, byt_d, ded_d, use_d,
                     u3e_Meter.bcc_d, u3e_Meter.bca_d);
    }

    //  home-road hashcons set: size and memory now; additions,
    //  removals and rebuilds this interval; cells per root at the
    //  last rebuild
    //
    {
      c3_d vat_d, cel_d, byt_d;
      c3_w i_w;

      u3m_sole_stat(&vat_d, &cel_d, &byt_d);
      fprintf(fil_u, "H %" PRIu64 " %" PRIu64 " %" PRIu64
                     " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64,
                     vat_d, cel_d, byt_d,
                     u3e_Meter.hca_d, u3e_Meter.hcd_d,
                     u3e_Meter.hcr_d, u3e_Meter.hcm_d);
      for ( i_w = 0; i_w < 7; i_w++ ) {
        fprintf(fil_u, " %" PRIu64, u3e_Meter.hcc_d[i_w]);
      }
      fputc('\n', fil_u);
    }

    //  home-road hashcons traffic: probes by path and hits by the
    //  member's origin this interval; cell buckets now, and pages an
    //  on-loom table would have written; faults in the last rebuild
    //
    {
      c3_d buc_d, pag_d, tab_d[6];

      u3m_sole_meas(&buc_d, &pag_d);
      u3m_sole_tab_meas(tab_d);
      fprintf(fil_u, "D %" PRIu64 " %" PRIu64 " %" PRIu64
                     " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                     " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64,
                     u3e_Meter.hcp_d[0], u3e_Meter.hcp_d[1], u3e_Meter.hcp_d[2],
                     u3e_Meter.hch_d[0], u3e_Meter.hch_d[1],
                     u3e_Meter.hch_d[2], u3e_Meter.hch_d[3],
                     buc_d, pag_d, u3e_Meter.hcf_d[0], u3e_Meter.hcf_d[1]);

      //  the set's tables: lookup steps, members compared, resizes
      //  between events and at the limit, time resizing (us), the
      //  largest distance
      //
      for ( c3_w i_w = 0; i_w < 6; i_w++ ) {
        fprintf(fil_u, " %" PRIu64, tab_d[i_w]);
      }
      fputc('\n', fil_u);
    }

    //  deferred gains across the state swap
    //
    fprintf(fil_u, "G %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                   " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                   " %" PRIu64 "\n",
                   u3e_Meter.dfw_d, u3e_Meter.dfg_d, u3e_Meter.dfn_d,
                   u3e_Meter.dfx_d, u3e_Meter.dfc_d, u3e_Meter.dfs_d,
                   u3e_Meter.dfr_d, u3e_Meter.dfe_d, u3e_Meter.dfk_d);

    //  the grab u3o_check_corrupt asks for: times asked, by cause;
    //  grabs run, their time, and the words they freed as leaks
    //
    fprintf(fil_u, "V %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                   " %" PRIu64 " %" PRIu64 "\n",
                   u3e_Meter.ccs_d[0], u3e_Meter.ccs_d[1], u3e_Meter.ccs_d[2],
                   u3e_Meter.ccg_d, u3e_Meter.ccm_d, u3e_Meter.ccl_d);

    //  alignment of the new arvo states with the old
    //
    fprintf(fil_u, "Y %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
                   u3e_Meter.aln_all_d, u3e_Meter.aln_pos_d,
                   u3e_Meter.aln_exc_d);

    //  unification: senior merges, give-ups, slot writes (outside home
    //  memory, in it), home writes refused
    //
    fprintf(fil_u, "W %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                   " %" PRIu64 "\n",
                   u3e_Meter.wvm_d, u3e_Meter.wsg_d,
                   u3e_Meter.wsw_d[0], u3e_Meter.wsw_d[1],
                   u3e_Meter.wsk_d);

    //  the lose lists, home then inner
    //
    fprintf(fil_u, "X %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                   " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                   " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
                   u3e_Meter.wlp_d[0], u3e_Meter.wlf_d[0], u3e_Meter.wll_d[0],
                   u3e_Meter.wlm_d[0], u3e_Meter.wlx_d[0],
                   u3e_Meter.wlp_d[1], u3e_Meter.wlf_d[1], u3e_Meter.wll_d[1],
                   u3e_Meter.wlm_d[1], u3e_Meter.wlx_d[1], u3e_Meter.wlc_d);

    //  canonicalizing on inner roads (u3m_sole_try())
    //
    fprintf(fil_u, "I %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                   " %" PRIu64 " %" PRIu64 "\n",
                   u3e_Meter.eic_d[0], u3e_Meter.eic_d[1],
                   u3e_Meter.eij_d, u3e_Meter.eiv_d,
                   u3e_Meter.eih_d[0], u3e_Meter.eih_d[1]);

    //  exits to home: the canonicalizing take, time; then the pass
    //  after the takes: exits with one, its time in all and the most
    //  at one exit, and slots repointed and words freed by the take
    //  that noted the noun
    //
    fprintf(fil_u, "Z %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                   " %" PRIu64 " %" PRIu64 " %" PRIu64
                   " %" PRIu64 " %" PRIu64 " %" PRIu64,
                   u3e_Meter.ctk_d, u3e_Meter.ctf_d, u3e_Meter.ctr_d,
                   u3e_Meter.cus_d[0], u3e_Meter.cus_d[1],
                   u3e_Meter.cam_d[0], u3e_Meter.cam_d[1],
                   u3e_Meter.cmn_d, u3e_Meter.cmu_d[0], u3e_Meter.cmu_d[1]);
    for ( i_w = 0; i_w < 4; i_w++ ) {
      fprintf(fil_u, " %" PRIu64, u3e_Meter.cms_d[i_w]);
    }
    for ( i_w = 0; i_w < 4; i_w++ ) {
      fprintf(fil_u, " %" PRIu64, u3e_Meter.cmw_d[i_w]);
    }
    fputc('\n', fil_u);

    //  cribs, the yards' users and the yards, one line each
    //
    u3m_yard_meas();
    {
      static const c3_c* nam_c[7] = { "visited-set", "lose-list", "notes",
                                      "home-marks", "walk-frames",
                                      "yard-scratch", "yard-result" };

      for ( i_w = 0; i_w < 7; i_w++ ) {
        if ( u3e_Meter.cib_u[i_w].max_d ) {
          fprintf(fil_u, "N %s %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                         " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                         " %" PRIu64 "\n",
                         nam_c[i_w],
                         u3e_Meter.cib_u[i_w].cap_d, u3e_Meter.cib_u[i_w].top_d,
                         u3e_Meter.cib_u[i_w].max_d, u3e_Meter.cib_u[i_w].pek_d,
                         u3e_Meter.cib_u[i_w].gro_d, u3e_Meter.cib_u[i_w].shr_d,
                         u3e_Meter.cib_u[i_w].clg_d, u3e_Meter.cib_u[i_w].cdp_d,
                         u3e_Meter.cib_u[i_w].ovf_d);
        }
      }
    }

    //  z: sand zones. zones opened; roads with none, too deep and too
    //  little room; zones filled, by a sand allocation with no room and
    //  by counted blocks beside the zone outgrowing it; exits from a
    //  road with a zone, by its use (under 1/8, under 1/2, with room,
    //  filled); and at those exits, the zones' words, the words in use,
    //  and the most in use at one whose zone had room
    //
    fprintf(fil_u, "z %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                   " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                   " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
                   u3e_Meter.sop_d, u3e_Meter.sno_d[0], u3e_Meter.sno_d[1],
                   u3e_Meter.sfl_d[0], u3e_Meter.sfl_d[1],
                   u3e_Meter.sxe_d[0], u3e_Meter.sxe_d[1],
                   u3e_Meter.sxe_d[2], u3e_Meter.sxe_d[3],
                   u3e_Meter.sxz_d, u3e_Meter.sxu_d, u3e_Meter.sxm_d);
  }
  //  m: the loom's mapping at this save: the image mapped shared (1,
  //  macOS) or privately (0), the mapping kept but for the pages
  //  the patch wrote (1) or the whole image mapped again (0), pages
  //  copied out of the shared mapping since the last save, and the
  //  runs and pages mapped again when kept
  //
  fprintf(fil_u, "m %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64
                 " %" PRIu64 "\n",
                 _ce_meas.map_d[0], _ce_meas.map_d[1], _ce_meas.map_d[2],
                 _ce_meas.map_d[3], _ce_meas.map_d[4]);
  memset(_ce_meas.map_d, 0, sizeof(_ce_meas.map_d));

  fflush(fil_u);

  memset(_ce_meas.tal_d, 0, sizeof(_ce_meas.tal_d));
  _ce_meter_zero();
  _ce_meas.uns_d = 0;
  _ce_meas.tak_d = 0;
  memset(_ce_meas.wok_d, 0, sizeof(_ce_meas.wok_d));
  memset(_ce_meas.wai_d, 0, sizeof(_ce_meas.wai_d));
  memset(_ce_meas.cru_d, 0, sizeof(_ce_meas.cru_d));
  memset(_ce_meas.hol_d, 0, sizeof(_ce_meas.hol_d));
  memset(_ce_meas.com_d, 0, sizeof(_ce_meas.com_d));
  memset(_ce_meas.bat_d, 0, sizeof(_ce_meas.bat_d));
  memset(_ce_meas.van_d, 0, sizeof(_ce_meas.van_d));
  memset(_ce_meas.vat_d, 0, sizeof(_ce_meas.vat_d));
  _ce_meas.lon_d = 0;
  _ce_meas.pek_d = 0;

  for ( i_w = 0; i_w < _ce_meas.pag_w; i_w++ ) {
    _ce_meas.fla_y[i_w] &= ~(c3_y)3;
  }
}

/* u3e_measure_effect(): at the end of a poke, on the event's road,
**                       count the home nouns its effects [fec]
**                       reference from cells on this road. the take
**                       gains these too, and u3e_measure_align() walks
**                       only the state. a noun in this road's sand
**                       zone reads as senior, but is on this road.
*/
void
u3e_measure_effect(u3_noun fec)
{
  u3_noun* sac_u;
  c3_w     len_w = 0, cap_w = 1024;

  if ( !_ce_meas.on_t ) return;

  //  effects are a tree far smaller than the state; cells on this
  //  road that are shared are walked again, which overcounts a little
  //
  sac_u = c3_malloc(cap_w * sizeof(*sac_u));
  sac_u[len_w++] = fec;

  while ( len_w ) {
    u3_noun n = sac_u[--len_w];

    if ( c3y == u3a_is_cat(n) ) continue;

    if (  (c3y == u3a_is_senior(u3R, n))
       && !u3a_in_sand(u3R, n) )
    {
      u3e_Meter.fec_d++;
      if ( c3n == u3a_is_cell(n) ) u3e_Meter.fea_d++;
      continue;
    }

    if ( c3n == u3a_is_cell(n) ) continue;

    if ( (len_w + 2) > cap_w ) {
      cap_w *= 2;
      sac_u = c3_realloc(sac_u, cap_w * sizeof(*sac_u));
    }
    sac_u[len_w++] = u3h(n);
    sac_u[len_w++] = u3t(n);
  }

  c3_free(sac_u);
}

/* u3e_measuring(): measurement is on.
*/
c3_t
u3e_measuring(void)
{
  return _ce_meas.on_t;
}

#define NAME    _ce_vis
#define KEY_TY  u3_noun
#define HASH_FN vt_hash_integer
#define CMPR_FN vt_cmpr_integer
#include "verstable.h"

typedef struct { u3_noun new, old; c3_t exc_t; } _ce_aln;

/* u3e_measure_align(): at the end of a poke, on the event's road (just
**                      below home), compare the new arvo state [new]
**                      with the old [old] by position.
**
**   for each reference from a cell on this road (which the take will
**   copy) to a home noun (which it will gain), count whether the old
**   state has the same noun at the same position, and whether every old
**   cell on the way there has a refcount of 1 (releasing the old state
**   frees them, so the gain would cancel by position alone). as states
**   diverge, deferring gains pays off less; alignment, observable
**   during the take, is a candidate predictor for bounding it.
*/
void
u3e_measure_align(u3_noun new, u3_noun old)
{
  _ce_vis  vis_u;
  _ce_aln* sac_u;
  c3_w     len_w = 0, cap_w = 1024;

  if ( !_ce_meas.on_t ) return;

  _ce_vis_init(&vis_u);
  sac_u = c3_malloc(cap_w * sizeof(*sac_u));
  sac_u[len_w++] = (_ce_aln){ new, old, 1 };

  while ( len_w ) {
    _ce_aln aln_u = sac_u[--len_w];
    u3_noun n = aln_u.new, o = aln_u.old;

    if ( c3y == u3a_is_cat(n) ) continue;

    //  a noun in this road's sand zone reads as senior, but is on
    //  this road: the take copies it
    //
    if (  (c3y == u3a_is_senior(u3R, n))
       && !u3a_in_sand(u3R, n) )
    {
      c3_t atm_t = ( c3n == u3a_is_cell(n) );

      u3e_Meter.aln_all_d++;
      if ( atm_t ) u3e_Meter.ala_d++;
      if ( n == o ) {
        u3e_Meter.aln_pos_d++;
        if ( atm_t ) u3e_Meter.alp_d++;
        if ( aln_u.exc_t ) u3e_Meter.aln_exc_d++;
      }
      continue;
    }

    if ( c3n == u3a_is_cell(n) ) continue;

    {
      _ce_vis_itr itr_u = _ce_vis_get(&vis_u, n);
      if ( !_ce_vis_is_end(itr_u) ) continue;
      _ce_vis_insert(&vis_u, n);
    }

    {
      u3_noun oh = u3_none, ot = u3_none;
      c3_t    exc_t = 0;

      if ( (u3_none != o) && (c3y == u3a_is_cell(o)) ) {
        oh = u3h(o); ot = u3t(o);
        exc_t = aln_u.exc_t
             && (c3y == u3a_is_senior(u3R, o))
             && (1 == u3a_use(o));
      }

      if ( (len_w + 2) > cap_w ) {
        cap_w *= 2;
        sac_u = c3_realloc(sac_u, cap_w * sizeof(*sac_u));
      }
      sac_u[len_w++] = (_ce_aln){ u3h(n), oh, exc_t };
      sac_u[len_w++] = (_ce_aln){ u3t(n), ot, exc_t };
    }
  }

  c3_free(sac_u);
  _ce_vis_cleanup(&vis_u);
}

/* _ce_meas_head(): write a log's header line.
*/
static void
_ce_meas_head(FILE*       fil_u,
              c3_w        pag_w,
              const c3_c* ver_c,
              const c3_c* who_c,
              const c3_c* mod_c,
              c3_d        sas_d,
              c3_d        sae_d,
              c3_d        sad_d,
              c3_d        sat_d)
{
  fprintf(fil_u, "# measure v1 time=%" PRIu64
                 " word_bits=%u page_bytes=%" PRIu64
                 " pages=%" PRIu64 " event=%" PRIu64
                 " mode=%s snap_secs=%" PRIu64 " snap_events=%" PRIu64
                 " snap_by=work snap_dirty_mb=%" PRIu64 " snap_tasks=%" PRIu64
                 " sand_mb=%" PRIu64
                 " ship=%s vere=%s os=%s arch=%s\n",
                 (c3_d)time(0), (unsigned)u3a_word_bits,
                 (c3_d)_ce_page, (c3_d)pag_w, (c3_d)u3A->eve_d,
                 mod_c, sas_d, sae_d, sad_d, sat_d, (c3_d)u3C.san_w,
                 who_c ? who_c : "unknown",
                 ver_c ? ver_c : "unknown",
#if   defined(U3_OS_linux)
                 "linux",
#elif defined(U3_OS_osx)
                 "macos",
#elif defined(U3_OS_windows)
                 "windows",
#elif defined(U3_OS_bsd)
                 "bsd",
#else
                 "unknown",
#endif
#if   defined(__aarch64__)
                 "aarch64"
#elif defined(__x86_64__)
                 "x86_64"
#else
                 "unknown"
#endif
                 );
}

/* u3e_measure_init(): start measuring if U3_MEASURE is set.
*/
void
u3e_measure_init(const c3_c* dir_c,
                 const c3_c* ver_c,
                 const c3_c* who_c,
                 const c3_c* mod_c,
                 c3_d        sas_d,
                 c3_d        sae_d,
                 c3_d        sad_d,
                 c3_d        sat_d)
{
  c3_c* env_c = getenv("U3_MEASURE");

  if ( !env_c || !*env_c || ('0' == *env_c) || _ce_meas.on_t ) {
    return;
  }

  {
    c3_w pag_w = u3P.pag_w;
    c3_c pax_c[2048];

    //  logs go in their own directory, to be easy to collect and remove
    //
    snprintf(pax_c, sizeof(pax_c), "%s/.urb/measure", dir_c);
    if ( c3_mkdir(pax_c, 0700) && (EEXIST != errno) ) {
      fprintf(stderr, "measure: mkdir %s: %s\r\n", pax_c, strerror(errno));
      return;
    }

    snprintf(pax_c, sizeof(pax_c), "%s/.urb/measure/measure-%" PRIu64 ".log",
                    dir_c, (c3_d)time(0));

    if ( !(_ce_meas.fil_u = fopen(pax_c, "w")) ) {
      fprintf(stderr, "measure: open %s: %s\r\n", pax_c, strerror(errno));
      return;
    }

    _ce_meas.pag_w = pag_w;
    _ce_meas.pha_y = c3_calloc(pag_w);
    _ce_meas.kin_y = c3_calloc(pag_w);
    _ce_meas.log_y = c3_calloc(pag_w);
    _ce_meas.fla_y = c3_calloc(pag_w);
    _ce_meas.alf_y = c3_calloc(pag_w);
    _ce_meas.has_h = c3_calloc(sizeof(c3_h) * pag_w);
    _ce_meas.tem_w = c3_calloc(sizeof(c3_w) * pag_w);

    //  per-task page hashing is costly (~100ms/task); opt in with
    //  U3_MEASURE_HASH=1
    //
    {
      c3_c* has_c = getenv("U3_MEASURE_HASH");
      _ce_meas.has_t = ( has_c && *has_c && ('0' != *has_c) );
    }

    _ce_meas_head(_ce_meas.fil_u, pag_w, ver_c, who_c, mod_c, sas_d, sae_d,
                  sad_d, sat_d);
    fflush(_ce_meas.fil_u);

    //  keep the startup rebuild of the hashcons set, which ran before
    //  measurement began, and the members jet registration added after
    //  it, for the first interval
    //
    {
      u3e_meter met_u = u3e_Meter;

      _ce_meter_zero();
      u3e_Meter.hcr_d = met_u.hcr_d;
      u3e_Meter.hcm_d = met_u.hcm_d;
      memcpy(u3e_Meter.hcc_d, met_u.hcc_d, sizeof(met_u.hcc_d));
      memcpy(u3e_Meter.hcf_d, met_u.hcf_d, sizeof(met_u.hcf_d));
      u3e_Meter.hca_d = met_u.hca_d;
    }
    _ce_meas.on_t = 1;
    u3e_Measuring = 1;

    fprintf(stderr, "measure: logging to %s\r\n", pax_c);
  }
}

/* u3e_measure_ms(): wall-clock milliseconds.
*/
c3_d
u3e_measure_ms(void)
{
  struct timeval tim_u;

  gettimeofday(&tim_u, 0);
  return ((c3_d)tim_u.tv_sec * 1000) + ((c3_d)tim_u.tv_usec / 1000);
}

/* u3e_measure_us(): wall-clock microseconds, for short steps.
*/
c3_d
u3e_measure_us(void)
{
  struct timeval tim_u;

  gettimeofday(&tim_u, 0);
  return ((c3_d)tim_u.tv_sec * 1000000) + (c3_d)tim_u.tv_usec;
}

/* u3e_measure_open(): begin a pack, meld or melt.
*/
c3_d
u3e_measure_open(void)
{
  memset(&u3e_Toil, 0, sizeof(u3e_Toil));
  return u3e_measure_ms();
}

/* _ce_meas_op(): write an O line: time, event, operation, why, melt
**                options, milliseconds taken, words freed (negative
**                if the operation shrank free space, as a melt can).
**                then fields by name: the image's pages; home heap
**                pages before and after; pages the next save will
**                write; milliseconds by step; and the most the process
**                has had resident, in bytes. call on the home road.
*/
static void
_ce_meas_op(FILE*       fil_u,
            const c3_c* op_c,
            const c3_c* why_c,
            c3_w        opt_w,
            c3_d        bef_d,
            c3_w        gan_w)
{
  c3_d now_d = u3e_measure_ms();

  fprintf(fil_u, "O %" PRIu64 " %" PRIu64 " %s %s %" PRIu64
                 " %" PRIu64 " %" PRIi64,
                 now_d / 1000, (c3_d)u3A->eve_d, op_c, why_c,
                 (c3_d)opt_w, now_d - bef_d, (c3_ds)(c3_ws)gan_w);
  fprintf(fil_u, " image=%" PRIu64 " before=%" PRIu64 " after=%" PRIu64
                 " dirty=%" PRIu64,
                 (c3_d)u3P.img_u.pgs_w, (c3_d)u3e_Toil.pre_w,
                 (c3_d)u3R->hep.len_w, (c3_d)u3e_dirty());
  fprintf(fil_u, " melt=%" PRIu64 " reclaim=%" PRIu64 " seek=%" PRIu64
                 " rewrite=%" PRIu64 " move=%" PRIu64 " ream=%" PRIu64
                 " emit=%" PRIu64 " peak=%" PRIu64 "\n",
                 u3e_Toil.mel_d / 1000, u3e_Toil.pak_d[0] / 1000,
                 u3e_Toil.pak_d[1] / 1000, u3e_Toil.pak_d[2] / 1000,
                 u3e_Toil.pak_d[3] / 1000, u3e_Toil.pak_d[4] / 1000,
                 u3e_Toil.pak_d[5] / 1000, _ce_meas_peak());
  fflush(fil_u);
}

/* u3e_measure_op(): if measuring, log a pack, meld or melt.
*/
void
u3e_measure_op(const c3_c* op_c,
               const c3_c* why_c,
               c3_w        opt_w,
               c3_d        bef_d,
               c3_w        gan_w)
{
  if ( _ce_meas.on_t ) {
    _ce_meas_op(_ce_meas.fil_u, op_c, why_c, opt_w, bef_d, gan_w);
  }
}

/* u3e_measure_dir(): the pier at [dir_c] keeps measurement logs.
*/
c3_t
u3e_measure_dir(const c3_c* dir_c)
{
  c3_c        pax_c[2048];
  struct stat buf_u;

  snprintf(pax_c, sizeof(pax_c), "%s/.urb/measure", dir_c);
  return ( !stat(pax_c, &buf_u) && S_ISDIR(buf_u.st_mode) );
}

/* u3e_measure_note(): log an offline operation in a log of its own.
*/
void
u3e_measure_note(const c3_c* dir_c,
                 const c3_c* ver_c,
                 const c3_c* who_c,
                 const c3_c* op_c,
                 c3_w        opt_w,
                 c3_d        bef_d,
                 c3_w        gan_w)
{
  c3_c  pax_c[2048];
  FILE* fil_u;

  if ( !u3e_measure_dir(dir_c) ) {
    return;
  }

  //  named for the operation, so as not to collide with a serf's log
  //  started in the same second
  //
  snprintf(pax_c, sizeof(pax_c), "%s/.urb/measure/measure-%" PRIu64 "-%s.log",
                  dir_c, (c3_d)time(0), op_c);

  if ( !(fil_u = fopen(pax_c, "w")) ) {
    fprintf(stderr, "measure: open %s: %s\r\n", pax_c, strerror(errno));
    return;
  }

  _ce_meas_head(fil_u, u3P.pag_w, ver_c, who_c, "offline", 0, 0, 0, 0);
  _ce_meas_op(fil_u, op_c, "offline", opt_w, bef_d, gan_w);
  fclose(fil_u);
}

/* u3e_dirty(): pages written since the last save, free pages included.
**              call on the home road.
*/
c3_w
u3e_dirty(void)
{
  u3_post low_p, hig_p;
  c3_w    max_w, blk_w, bit_w, i_w, num_w = 0;

  //  pages past the heap are marked dirty, but hold nothing
  //
  u3m_water(&low_p, &hig_p);
  max_w = (low_p + (_ce_len_words(1) - 1)) >> u3a_page;
  if ( max_w > u3P.pag_w ) max_w = u3P.pag_w;

  blk_w = max_w >> u3a_chub_bits_log;
  bit_w = max_w & (u3a_chub_bits - 1);

  for ( i_w = 0; i_w < blk_w; i_w++ ) {
    num_w += __builtin_popcountll(u3P.dit_d[i_w]);
  }

  if ( bit_w ) {
    num_w += __builtin_popcountll(u3P.dit_d[blk_w] & (((c3_d)1 << bit_w) - 1));
  }

  return num_w;
}

/* u3e_measure_work(): the task just run took [use_d] microseconds.
*/
void
u3e_measure_work(c3_w kin_w, c3_d use_d)
{
  if ( _ce_meas.on_t && (kin_w < u3e_wok_max) ) {
    _ce_meas.wok_d[kin_w][0]++;
    _ce_meas.wok_d[kin_w][1] += use_d;

    if ( (u3e_wok_poke == kin_w) && (use_d > _ce_meas.lon_d) ) {
      _ce_meas.lon_d = use_d;
    }
    if ( u3e_wok_poke == kin_w ) {
      _ce_meas.las_d = use_d;
    }
    if ( (u3e_wok_peek == kin_w) && (use_d > _ce_meas.pek_d) ) {
      _ce_meas.pek_d = use_d;
    }

    if ( _ce_meas.bak_t ) {
      if ( u3e_wok_peek == kin_w ) {
        c3_d bon_d = _ce_meas.sen_d - _ce_meas.run_d;

        _ce_meas.wai_d[0]++;
        _ce_meas.wai_d[1] += bon_d;
        if ( bon_d > _ce_meas.wai_d[2] ) {
          _ce_meas.wai_d[2] = bon_d;
        }
      }
      else {
        _ce_meas.wai_d[3]++;
      }
      _ce_meas.bak_t = 0;
    }
  }
}

/* u3e_measure_hold(): an event's effects were released.
*/
void
u3e_measure_hold(c3_d use_d, c3_o fir_o)
{
  if ( _ce_meas.on_t ) {
    _ce_meas.hol_d[0]++;
    _ce_meas.hol_d[1] += use_d;
    if ( use_d > _ce_meas.hol_d[2] ) {
      _ce_meas.hol_d[2] = use_d;
    }
    if ( c3y == fir_o ) {
      _ce_meas.hol_d[3]++;
    }
  }
}

/* u3e_measure_commit(): a batch was committed to the event log.
*/
void
u3e_measure_commit(c3_d len_d, c3_d byt_d, c3_d use_d)
{
  if ( _ce_meas.on_t && len_d ) {
    c3_w buc_w = 0;

    //  the bucket is the bit-width of [len_d - 1], at most 7
    //
    for ( c3_d rem_d = len_d - 1; rem_d && (buc_w < 7); rem_d >>= 1 ) {
      buc_w++;
    }

    _ce_meas.com_d[0]++;
    _ce_meas.com_d[1] += len_d;
    _ce_meas.com_d[2] += byt_d;
    _ce_meas.com_d[3] += use_d;
    if ( use_d > _ce_meas.com_d[4] ) {
      _ce_meas.com_d[4] = use_d;
    }
    _ce_meas.bat_d[buc_w]++;
  }
}

/* u3e_measure_vane(): the event just computed was [ovo].
*/
void
u3e_measure_vane(u3_noun ovo)
{
  if ( _ce_meas.on_t && (c3y == u3du(ovo)) ) {
    u3_noun wir = u3h(ovo);
    u3_noun cad = u3t(ovo);
    u3_noun van = ( c3y == u3du(wir) ) ? u3h(wir) : 0;
    u3_noun tag = ( c3y == u3du(cad) ) ? u3h(cad) : cad;
    c3_w  idx_w = ( (van >= 'a') && (van <= 'z') ) ? (c3_w)(van - 'a') : 26;

    _ce_meas.van_d[idx_w][0]++;
    _ce_meas.van_d[idx_w][1] += _ce_meas.las_d;

    if ( _ce_meas.las_d >= _ce_meas.van_d[idx_w][2] ) {
      _ce_meas.van_d[idx_w][2] = _ce_meas.las_d;
      _ce_meas.vat_d[idx_w]    = ( c3y == u3ud(tag) ) ? u3r_chub(0, tag) : 0;
    }
  }
}

/* u3e_measure_crud(): an event's first attempt failed with [mot].
*/
void
u3e_measure_crud(u3_noun mot, c3_d use_d, c3_o rec_o)
{
  if ( _ce_meas.on_t ) {
    c3_w kin_w;

    switch ( mot ) {
      case c3__exit: kin_w = 0; break;
      case c3__meme: kin_w = 1; break;
      case c3__alrm: kin_w = 2; break;
      case c3__intr: kin_w = 3; break;
      case c3__over: kin_w = 4; break;
      case c3__oops: kin_w = 5; break;
      case c3__evil: kin_w = 6; break;
      default:       kin_w = 7; break;
    }

    _ce_meas.cru_d[kin_w][0]++;
    _ce_meas.cru_d[kin_w][1] += use_d;
    if ( c3y == rec_o ) {
      _ce_meas.cru_d[kin_w][2]++;
    }
  }
}

/* u3e_measure_seen(): a message has come off the pipe.
*/
void
u3e_measure_seen(void)
{
  if ( _ce_meas.on_t ) {
    c3_d now_d = _ce_meas_us();

    _ce_meas.bak_t = _ce_meas.end_d
                  && (now_d >= _ce_meas.end_d)
                  && ((now_d - _ce_meas.end_d) < _CE_MEAS_BACK);

    if ( !_ce_meas.bak_t ) {
      _ce_meas.run_d = now_d;
    }
    _ce_meas.sen_d = now_d;
  }
}

/* u3e_measure_event(): record pages changed by the task just completed.
*/
void
u3e_measure_event(c3_d eve_d, const c3_c* tag_c)
{
  if ( !_ce_meas.on_t ) {
    return;
  }

  _ce_meas.tak_d++;

  //  the task's end, and the run of work it ends so far (not in replay,
  //  where no message is seen)
  //
  if ( _ce_meas.sen_d ) {
    _ce_meas.end_d = _ce_meas_us();

    if (  (_ce_meas.end_d >= _ce_meas.run_d)
       && ((_ce_meas.end_d - _ce_meas.run_d) > _ce_meas.wai_d[4]) )
    {
      _ce_meas.wai_d[4] = _ce_meas.end_d - _ce_meas.run_d;
    }
  }

  //  Q: a sample of the interval so far, at each power of two tasks:
  //  tasks, events computed and their microseconds, microseconds of
  //  failed events and of peeks, dirty pages
  //
  if ( !(_ce_meas.tak_d & (_ce_meas.tak_d - 1)) ) {
    fprintf(_ce_meas.fil_u, "Q %" PRIu64 " %" PRIu64 " %" PRIu64
                            " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
                            _ce_meas.tak_d,
                            _ce_meas.wok_d[u3e_wok_poke][0],
                            _ce_meas.wok_d[u3e_wok_poke][1],
                            _ce_meas.wok_d[u3e_wok_fail][1],
                            _ce_meas.wok_d[u3e_wok_peek][1],
                            (c3_d)u3e_dirty());
  }

  if ( !_ce_meas.has_t ) {
    return;
  }

  {
    struct timeval b4_u, af_u, dif_u;
    u3_post low_p, hig_p;
    c3_w    nor_w, i_w, len_w = 0, fal_w = 0, dit_w = 0;

    gettimeofday(&b4_u, 0);

    u3m_water(&low_p, &hig_p);
    nor_w = (low_p + (_ce_len_words(1) - 1)) >> u3a_page;
    if ( nor_w > _ce_meas.pag_w ) nor_w = _ce_meas.pag_w;

    for ( i_w = 0; i_w < nor_w; i_w++ ) {
      c3_w blk_w = i_w >> u3a_chub_bits_log;
      c3_w bit_w = i_w & (u3a_chub_bits - 1);
      c3_y fla_y = _ce_meas.fla_y[i_w];

      if ( !(u3P.dit_d[blk_w] & ((c3_d)1 << bit_w)) ) {
        continue;
      }

      dit_w++;

      {
        c3_h has_h = _ce_muk_page(_ce_ptr(i_w));
        c3_t new_t = (fla_y & 2)                     //  first write this task
                  || !(fla_y & 4)                    //  never hashed
                  || (has_h != _ce_meas.has_h[i_w]); //  contents changed

        if ( fla_y & 2 ) fal_w++;

        _ce_meas.has_h[i_w] = has_h;
        _ce_meas.fla_y[i_w] = (fla_y & ~(c3_y)2) | 4;

        if ( new_t ) {
          _ce_meas.tem_w[len_w++] = i_w;
        }
      }
    }

    gettimeofday(&af_u, 0);
    timersub(&af_u, &b4_u, &dif_u);

    fprintf(_ce_meas.fil_u, "E %" PRIu64 " %s %" PRIu64 " %" PRIu64
                            " %" PRIu64 " %" PRIu64 ":",
                            eve_d, tag_c, (c3_d)len_w, (c3_d)fal_w, (c3_d)dit_w,
                            (c3_d)(dif_u.tv_sec * 1000000 + dif_u.tv_usec));
    for ( i_w = 0; i_w < len_w; i_w++ ) {
      fprintf(_ce_meas.fil_u, " %" PRIu64, (c3_d)_ce_meas.tem_w[i_w]);
    }
    fputc('\n', _ce_meas.fil_u);
  }
}

c3_t u3e_Measuring;

/* u3e_measure_dirty(): page [pag_w] is dirty since the last save, or new.
*/
c3_t
u3e_measure_dirty(c3_w pag_w)
{
  //  pages past the image are new: unprotected, and saved regardless
  //
  if ( pag_w >= u3P.img_u.pgs_w ) {
    return 1;
  }

  return 0 != (u3P.dit_d[pag_w >> u3a_chub_bits_log]
               & ((c3_d)1 << (pag_w & (u3a_chub_bits - 1))));
}

/* u3e_measure_free(): a free will write the page record on [pag_w].
*/
void
u3e_measure_free(c3_w pag_w)
{
  if ( (pag_w < _ce_meas.pag_w) && !u3e_measure_dirty(pag_w) ) {
    u3e_Meter.fre_cln_d++;
    _ce_meas.alf_y[pag_w] |= 1;
  }
}

/* u3e_measure_alloc(): a chunk allocation will write [pag_w];
**                      [alt_t] if a dirty page in its class has room.
*/
void
u3e_measure_alloc(c3_w pag_w, c3_t alt_t)
{
  if ( pag_w >= _ce_meas.pag_w ) {
    return;
  }
  //  count each clean page once per interval: allocations (e.g. for
  //  the cell pool) can be made before any of them is written
  //
  else if ( !u3e_measure_dirty(pag_w) ) {
    if ( !(_ce_meas.alf_y[pag_w] & 4) ) {
      _ce_meas.alf_y[pag_w] |= 4;
      u3e_Meter.alc_cln_d++;
      if ( alt_t ) u3e_Meter.alc_alt_d++;
    }
  }
  else if ( 1 == (_ce_meas.alf_y[pag_w] & (1|2)) ) {
    u3e_Meter.alc_reu_d++;
    _ce_meas.alf_y[pag_w] |= 2;
  }
}

static c3_h
_ce_muk_buf(c3_z len_z, void* ptr_v)
{
  c3_h haz_h;
  MurmurHash3_x86_32(ptr_v, len_z, 0xcafebabeU, &haz_h);
  return haz_h;
}

static c3_h
_ce_muk_page(void* ptr_v)
{
  return _ce_muk_buf(_ce_page, ptr_v);
}

#ifdef U3_OS_osx
/* shared loom pages (macOS): the loom maps the image MAP_SHARED through a
** read-only descriptor of the same file, not MAP_PRIVATE. on macOS, a
** write into a file keeps the page's old contents in the copy object of
** every live private mapping of it, whether the mapping holds its own
** copy of the page or not, until the mapping goes; patch apply writes
** into the image under the loom. a shared mapping keeps none.
**
** a shared page is copied to anonymous memory before it is made
** writable (_ce_loom_unshare()); a path that misses that fails at its
** mprotect (EACCES), since the descriptor is read-only.
**
** elsewhere the image is mapped privately: on linux a private mapping
** keeps no such copies (a page the process hasn't written is the page
** cache's, and shows the file's writes), and a shared one would only
** make each first write dearer (an mmap and two copies).
*/
static struct {
  c3_d* shr_d;                        //  loom page: mapped shared (a bit)
  c3_i  rof_i;                        //  the image, read-only, or -1
  c3_d  ino_d;                        //    its inode
  c3_d  dev_d;                        //    and device
  c3_w  unf_w;                        //  pages copied out, since the save
} _ce_shr = { .rof_i = -1 };

static inline c3_t
_ce_shr_has(c3_w pag_w)
{
  return _ce_shr.shr_d
      && (_ce_shr.shr_d[pag_w >> u3a_chub_bits_log]
          & ((c3_d)1 << (pag_w & (u3a_chub_bits-1))));
}

/* _ce_shr_mark(): loom pages [pag_w, pag_w + num_w) are ([on_t]) or are
**                 not mapped shared.
*/
static void
_ce_shr_mark(c3_w pag_w, c3_w num_w, c3_t on_t)
{
  c3_w i_w;

  if ( !_ce_shr.shr_d ) {
    return;
  }

  for ( i_w = pag_w; i_w < (pag_w + num_w); i_w++ ) {
    c3_d bit_d = (c3_d)1 << (i_w & (u3a_chub_bits-1));

    if ( on_t ) {
      _ce_shr.shr_d[i_w >> u3a_chub_bits_log] |= bit_d;
    }
    else {
      _ce_shr.shr_d[i_w >> u3a_chub_bits_log] &= ~bit_d;
    }
  }
}

/* _ce_image_rof(): the image open as [fid_i], opened again read-only,
**                  or -1 if that can't be done.
*/
static c3_i
_ce_image_rof(c3_i fid_i)
{
  struct stat buf_u, rob_u;
  c3_i        rof_i;

  if ( fstat(fid_i, &buf_u) ) {
    fprintf(stderr, "loom: image stat: %s\r\n", strerror(errno));
    return -1;
  }

  if (  (-1 != _ce_shr.rof_i)
     && (_ce_shr.ino_d == (c3_d)buf_u.st_ino)
     && (_ce_shr.dev_d == (c3_d)buf_u.st_dev) )
  {
    return _ce_shr.rof_i;
  }

  if ( -1 != _ce_shr.rof_i ) {
    close(_ce_shr.rof_i);
    _ce_shr.rof_i = -1;
  }

  {
    c3_c pax_c[MAXPATHLEN];

    if ( -1 == fcntl(fid_i, F_GETPATH, pax_c) ) {
      fprintf(stderr, "loom: image path: %s\r\n", strerror(errno));
      return -1;
    }

    if ( -1 == (rof_i = c3_open(pax_c, O_RDONLY)) ) {
      fprintf(stderr, "loom: image open read-only: %s\r\n", strerror(errno));
      return -1;
    }
  }

  if (  fstat(rof_i, &rob_u)
     || (rob_u.st_ino != buf_u.st_ino)
     || (rob_u.st_dev != buf_u.st_dev) )
  {
    fprintf(stderr, "loom: image open read-only: another file\r\n");
    close(rof_i);
    return -1;
  }

  _ce_shr.rof_i = rof_i;
  _ce_shr.ino_d = (c3_d)buf_u.st_ino;
  _ce_shr.dev_d = (c3_d)buf_u.st_dev;

  return rof_i;
}

/* _ce_image_mfd(): the descriptor to map the image open as [fid_i]
**                  from: its read-only twin, to map shared; or [fid_i],
**                  to map privately (no twin).
**
**   an image with no name (a dry run's new one, unlinked once open)
**   can't be opened again, and is mapped privately: nothing writes it,
**   so the mapping keeps no copies of its pages.
*/
static c3_i
_ce_image_mfd(c3_i fid_i)
{
  struct stat buf_u;
  c3_i        rof_i;

  if ( !_ce_shr.shr_d ) {
    return fid_i;
  }

  if ( !fstat(fid_i, &buf_u) && !buf_u.st_nlink ) {
    if ( -1 != _ce_shr.rof_i ) {
      close(_ce_shr.rof_i);
      _ce_shr.rof_i = -1;
    }

    return fid_i;
  }

  if ( -1 == (rof_i = _ce_image_rof(fid_i)) ) {
    fprintf(stderr, "loom: mapping the image privately\r\n");
    return fid_i;
  }

  return rof_i;
}

/* _ce_shr_init(): the shared-page map, once the loom's size is known.
*/
static void
_ce_shr_init(void)
{
  if ( !_ce_shr.shr_d ) {
    _ce_shr.shr_d = c3_calloc(sizeof(c3_d) * (u3P.pag_w / u3a_chub_bits));
  }
}

/* _ce_loom_unshare(): before loom page [pag_w] is made writable: if it is
**                     mapped shared from the image, put it in anonymous
**                     memory with what it holds, writable. 1: done; 0:
**                     not such a page; -1: failed. in a fault handler:
**                     no allocation.
*/
static c3_i
_ce_loom_unshare(c3_w pag_w)
{
  static c3_y con_y[_ce_page];

  if ( !_ce_shr_has(pag_w) ) {
    return 0;
  }

  //  readable first: it may be the guard page
  //
  if ( 0 != mprotect(_ce_ptr(pag_w), _ce_page, PROT_READ) ) {
    fprintf(stderr, "loom: unshare protect (%" PRIc3_w "): %s\r\n",
                    pag_w, strerror(errno));
    return -1;
  }

  memcpy(con_y, _ce_ptr(pag_w), _ce_page);

  if ( MAP_FAILED == mmap(_ce_ptr(pag_w),
                          _ce_page,
                          (PROT_READ | PROT_WRITE),
                          (MAP_ANON | MAP_FIXED | MAP_PRIVATE),
                          -1, 0) )
  {
    fprintf(stderr, "loom: unshare mmap (%" PRIc3_w "): %s\r\n",
                    pag_w, strerror(errno));
    return -1;
  }

  memcpy(_ce_ptr(pag_w), con_y, _ce_page);

  _ce_shr_mark(pag_w, 1, 0);
  _ce_shr.unf_w++;

  return 1;
}

/* _ce_loom_unshare_past(): loom pages [pgs_w, old_w), past an image
**                          shrunk to [pgs_w] pages, mapped anonymous where
**                          they were shared. the file no longer holds them
**                          (a read would fault), and what they held is
**                          not kept: a save maps fresh memory over them.
*/
static void
_ce_loom_unshare_past(c3_w pgs_w, c3_w old_w)
{
  c3_w i_w, j_w;

  for ( i_w = pgs_w; i_w < old_w; i_w = j_w ) {
    j_w = i_w + 1;

    if ( !_ce_shr_has(i_w) ) {
      continue;
    }

    while ( (j_w < old_w) && _ce_shr_has(j_w) ) {
      j_w++;
    }

    if ( MAP_FAILED == mmap(_ce_ptr(i_w),
                            _ce_len(j_w - i_w),
                            (PROT_READ | PROT_WRITE),
                            (MAP_ANON | MAP_FIXED | MAP_PRIVATE),
                            -1, 0) )
    {
      fprintf(stderr, "loom: unshare past (%" PRIc3_w " pages at %" PRIc3_w "): %s\r\n",
                      j_w - i_w, i_w, strerror(errno));
      u3_assert(0);
    }

    _ce_shr_mark(i_w, j_w - i_w, 0);
  }
}

/* _ce_loom_privatize(): every page mapped shared from the image mapped
**                       privately from it instead, so that the whole
**                       loom can be made writable (u3e_yolo()).
*/
static void
_ce_loom_privatize(void)
{
  c3_w i_w, j_w;

  if ( !_ce_shr.shr_d ) {
    return;
  }

  for ( i_w = 0; i_w < u3P.pag_w; i_w = j_w ) {
    j_w = i_w + 1;

    if ( !_ce_shr_has(i_w) ) {
      continue;
    }

    while ( (j_w < u3P.pag_w) && _ce_shr_has(j_w) ) {
      j_w++;
    }

    u3_assert( j_w <= u3P.img_u.pgs_w );

    if ( MAP_FAILED == mmap(_ce_ptr(i_w),
                            _ce_len(j_w - i_w),
                            PROT_READ,
                            (MAP_FIXED | MAP_PRIVATE),
                            u3P.img_u.fid_i, (off_t)_ce_len(i_w)) )
    {
      fprintf(stderr, "loom: privatize (%" PRIc3_w " pages at %" PRIc3_w "): %s\r\n",
                      j_w - i_w, i_w, strerror(errno));
      u3_assert(0);
    }

    _ce_shr_mark(i_w, j_w - i_w, 0);
  }
}
#elif !defined(U3_OS_windows)
/* the image is mapped privately: no page is shared.
*/
static inline void
_ce_shr_mark(c3_w pag_w, c3_w num_w, c3_t on_t)
{
}

static inline c3_i
_ce_image_mfd(c3_i fid_i)
{
  return fid_i;
}
#endif /* ifdef U3_OS_osx */

#ifndef U3_OS_windows

/* _ce_flaw_mmap(): remap non-guard page after fault.
*/
static inline c3_i
_ce_flaw_mmap(c3_w pag_w)
{
  // NB: must be static, since the stack is grown via page faults, and
  // we're already in a page fault handler.
  //
  static c3_y con_y[_ce_page];

  // save contents of page, to be restored after the mmap
  //
  memcpy(con_y, _ce_ptr(pag_w), _ce_page);

  // map the dirty page into the ephemeral file
  //
  if ( MAP_FAILED == mmap(_ce_ptr(pag_w),
                          _ce_page,
                          (PROT_READ | PROT_WRITE),
                          (MAP_FIXED | MAP_SHARED),
                          u3P.eph_i, _ce_len(pag_w)) )
  {
    fprintf(stderr, "loom: fault mmap failed (%"PRIc3_w"): %s\r\n",
                     pag_w, strerror(errno));
    return 1;
  }

  // restore contents of page
  //
  memcpy(_ce_ptr(pag_w), con_y, _ce_page);
  _ce_shr_mark(pag_w, 1, 0);

  return 0;
}
#endif /* ifndef U3_OS_windows */

/* _ce_flaw_mprotect(): protect page after fault.
*/
static inline c3_i
_ce_flaw_mprotect(c3_w pag_w)
{
#ifdef U3_OS_osx
  {
    c3_i ret_i = _ce_loom_unshare(pag_w);

    if ( ret_i ) {
      return ( 0 > ret_i ) ? 1 : 0;
    }
  }
#endif

  if ( 0 != mprotect(_ce_ptr(pag_w), _ce_page, (PROT_READ | PROT_WRITE)) ) {
    fprintf(stderr, "loom: fault mprotect (%"PRIc3_w"): %s\r\n",
                     pag_w, strerror(errno));
    return 1;
  }

  return 0;
}

#ifdef U3_GUARD_PAGE
/* _ce_ward_protect(): protect the guard page.
*/
static inline c3_i
_ce_ward_protect(void)
{
#ifdef U3_OS_windows
  //  the guard page must be committed to be protected, and to stay
  //  distinguishable from an ordinary first touch.
  //
  if ( c3n == u3_wnd_loom_commit(_ce_ptr(u3P.gar_w), _ce_page) ) {
    fprintf(stderr, "loom: failed to commit guard page (%"PRIc3_w")\r\n",
                    u3P.gar_w);
    return 1;
  }
#endif

  if ( 0 != mprotect(_ce_ptr(u3P.gar_w), _ce_page, PROT_NONE) ) {
    fprintf(stderr, "loom: failed to protect guard page (%"PRIc3_w"): %s\r\n",
                    u3P.gar_w, strerror(errno));
    return 1;
  }

  return 0;
}

/* _ce_ward_post(): set the guard page.
*/
static inline c3_i
_ce_ward_post(c3_w nop_w, c3_w sop_w)
{
  u3P.gar_w = nop_w + ((sop_w - nop_w) / 2);
  return _ce_ward_protect();
}

/* _ce_ward_clip(): hit the guard page.
*/
static inline u3e_flaw
_ce_ward_clip(c3_w nop_w, c3_w sop_w)
{
  c3_w old_w = u3P.gar_w;

  if ( !u3P.gar_w || ((nop_w < u3P.gar_w) && (sop_w > u3P.gar_w)) ) {
    fprintf(stderr, "loom: ward bogus (>%"PRIc3_w" %"PRIc3_w" %"PRIc3_w"<)\r\n",
                    nop_w, u3P.gar_w, sop_w);
    return u3e_flaw_sham;
  }

  if ( sop_w <= (nop_w + 1) ) {
    return u3e_flaw_meme;
  }

  if ( _ce_ward_post(nop_w, sop_w) ) {
    return u3e_flaw_base;
  }

  u3_assert( old_w != u3P.gar_w );

  return u3e_flaw_good;
}
#endif /* ifdef U3_GUARD_PAGE */

/* u3e_fault(): handle a memory fault.
*/
u3e_flaw
u3e_fault(u3_post low_p, u3_post hig_p, u3_post off_p)
{
  c3_w pag_w = off_p >> u3a_page;
  c3_w blk_w = pag_w >> u3a_chub_bits_log;
  c3_w bit_w = pag_w & (u3a_chub_bits-1);

#ifdef U3_GUARD_PAGE
  c3_w gar_w = u3P.gar_w;

  //  NB: a zero [gar_w] means unposted, not page zero. u3m_boot_lite()
  //  paves the loom before u3e_init(), so page zero can fault first.
  //
  if ( gar_w && (pag_w == gar_w) ) {
    u3e_flaw fal_e = _ce_ward_clip(low_p >> u3a_page, hig_p >> u3a_page);

    if ( u3e_flaw_good != fal_e ) {
      return fal_e;
    }

    if ( !(u3P.dit_d[blk_w] & ((c3_d)1 << bit_w)) ) {
      fprintf(stderr, "loom: strange guard (%"PRIc3_w")\r\n", pag_w);
      return u3e_flaw_sham;
    }

    if ( _ce_flaw_mprotect(pag_w) ) {
      return u3e_flaw_base;
    }

    return u3e_flaw_good;
  }
#endif

  //  NB: on windows, a first touch of a reserved page has already been
  //  resolved by u3m_fault(), which must do it before reading the road.
  //
  if ( u3P.dit_d[blk_w] & ((c3_d)1 << bit_w) ) {
    fprintf(stderr, "loom: strange page (%"PRIc3_w"): %"PRIxc3_w"\r\n", pag_w, off_p);
    return u3e_flaw_sham;
  }

  u3P.dit_d[blk_w] |= ((c3_d)1 << bit_w);

  _ce_meas_fault(pag_w, off_p);

#ifndef U3_OS_windows
  if ( u3P.eph_i ) {
    if ( _ce_flaw_mmap(pag_w) ) {
      return u3e_flaw_base;
    }
  }
  else
#endif
  if ( _ce_flaw_mprotect(pag_w) ) {
    return u3e_flaw_base;
  }

  return u3e_flaw_good;
}

typedef enum {
  _ce_img_good = 0,
  _ce_img_fail = 1,
  _ce_img_size = 2
} _ce_img_stat;

/* _ce_image_stat(): measure image.
*/
static _ce_img_stat
_ce_image_stat(u3e_image* img_u, c3_w* pgs_w)
{
  struct stat buf_u;

  if ( -1 == fstat(img_u->fid_i, &buf_u) ) {
    fprintf(stderr, "loom: image stat: %s\r\n", strerror(errno));
    u3_assert(0);
    return _ce_img_fail;
  }
  else {
    c3_z siz_z = buf_u.st_size;
    c3_z pgs_z = (siz_z + (_ce_page - 1)) >> (u3a_page + u3a_word_bytes_shift);

    if ( !siz_z ) {
      *pgs_w = 0;
      return _ce_img_good;
    }
    else if ( siz_z != _ce_len(pgs_z) ) {
      fprintf(stderr, "loom: image corrupt size %zu\r\n", siz_z);
      return _ce_img_size;
    }
    else if ( pgs_z > c3_w_max ) {
      fprintf(stderr, "loom: image overflow %zu\r\n", siz_z);
      return _ce_img_fail;
    }
    else {
      *pgs_w = (c3_w)pgs_z;
      return _ce_img_good;
    }
  }
}

#ifndef U3_OS_windows
/* _ce_ephemeral_open(): open or create ephemeral file
*/
static c3_o
_ce_ephemeral_open(c3_i* eph_i)
{
  c3_i mod_i = O_RDWR | O_CREAT;
  c3_c ful_c[8193];

  if ( u3C.eph_c == 0 ) {
    snprintf(ful_c, 8192, "%s", u3P.dir_c);
    c3_mkdir(ful_c, 0700);

    snprintf(ful_c, 8192, "%s/.urb", u3P.dir_c);
    c3_mkdir(ful_c, 0700);

    snprintf(ful_c, 8192, "%s/.urb/chk", u3P.dir_c);
    c3_mkdir(ful_c, 0700);

    snprintf(ful_c, 8192, "%s/.urb/chk/limbo.bin", u3P.dir_c);
    u3C.eph_c = strdup(ful_c);
  }

  if ( -1 == (*eph_i = c3_open(u3C.eph_c, mod_i, 0666)) ) {
    fprintf(stderr, "loom: ephemeral c3_open %s: %s\r\n", u3C.eph_c,
            strerror(errno));
    return c3n;
  }

  if ( ftruncate(*eph_i, _ce_len(u3P.pag_w)) < 0 ) {
    fprintf(stderr, "loom: ephemeral ftruncate %s: %s\r\n", u3C.eph_c,
            strerror(errno));
    return c3n;
  }
  return c3y;
}
#endif /* ifndef U3_OS_windows */

/* _ce_image_open(): open image with the given open(2) mode.
*/
static _ce_img_stat
_ce_image_open(u3e_image* img_u, c3_c* ful_c, c3_i mod_i)
{
  c3_c pax_c[8192];
  snprintf(pax_c, 8192, "%s/%s.bin", ful_c, img_u->nam_c);
  if ( -1 == (img_u->fid_i = c3_open(pax_c, mod_i, 0666)) ) {
    fprintf(stderr, "loom: c3_open %s: %s\r\n", pax_c, strerror(errno));
    return _ce_img_fail;
  }

  return _ce_image_stat(img_u, &img_u->pgs_w);
}

c3_i
u3e_image_open_any(c3_c* nam_c, c3_c* dir_c, c3_z* len_z, c3_i mod_i)
{
  u3e_image img_u = { .nam_c = nam_c };

  switch ( _ce_image_open(&img_u, dir_c, mod_i) ) {
    case _ce_img_good: {
      *len_z = _ce_len(img_u.pgs_w);
      return img_u.fid_i;
    } break;

    case _ce_img_fail:
    case _ce_img_size: {
      *len_z = 0;
      return -1;
    } break;
  }
}

/* _ce_patch_write_control(): write control block file.
*/
static void
_ce_patch_write_control(u3_ce_patch* pat_u)
{
  c3_zs ret_zs;
  c3_z  len_z = sizeof(u3e_control) +
                (pat_u->con_u->pgs_w * sizeof(u3e_line));

  if ( len_z != (ret_zs = write(pat_u->ctl_i, pat_u->con_u, len_z)) ) {
    if ( 0 < ret_zs ) {
      fprintf(stderr, "loom: patch ctl partial write: %"PRIc3_zs"\r\n", ret_zs);
    }
    else {
      fprintf(stderr, "loom: patch ctl write: %s\r\n", strerror(errno));
    }
    u3_assert(0);
  }
}

/* _ce_patch_read_control(): read control block file.
*/
static c3_o
_ce_patch_read_control(u3_ce_patch* pat_u)
{
  c3_z len_z;

  u3_assert(0 == pat_u->con_u);
  {
    struct stat buf_u;

    if ( -1 == fstat(pat_u->ctl_i, &buf_u) ) {
      u3_assert(0);
      return c3n;
    }
    len_z = (c3_z) buf_u.st_size;
  }

  if (0 == len_z) {
    return c3n;
  }

  pat_u->con_u = c3_malloc(len_z);
  if ( (len_z != read(pat_u->ctl_i, pat_u->con_u, len_z)) ||
        (len_z != sizeof(u3e_control) +
                  (pat_u->con_u->pgs_w * sizeof(u3e_line))) )
  {
    c3_free(pat_u->con_u);
    pat_u->con_u = 0;
    return c3n;
  }
  return c3y;
}

/* _ce_patch_create(): create patch files.
*/
static void
_ce_patch_create(u3_ce_patch* pat_u)
{
  c3_c ful_c[8193];

  snprintf(ful_c, 8192, "%s", u3P.dir_c);
  c3_mkdir(ful_c, 0700);

  snprintf(ful_c, 8192, "%s/.urb", u3P.dir_c);
  c3_mkdir(ful_c, 0700);

  snprintf(ful_c, 8192, "%s/.urb/chk/control.bin", u3P.dir_c);
  if ( -1 == (pat_u->ctl_i = c3_open(ful_c, O_RDWR | O_CREAT | O_EXCL, 0600)) ) {
    fprintf(stderr, "loom: patch c3_open control.bin: %s\r\n", strerror(errno));
    u3_assert(0);
  }

  snprintf(ful_c, 8192, "%s/.urb/chk/memory.bin", u3P.dir_c);
  if ( -1 == (pat_u->mem_i = c3_open(ful_c, O_RDWR | O_CREAT | O_EXCL, 0600)) ) {
    fprintf(stderr, "loom: patch c3_open memory.bin: %s\r\n", strerror(errno));
    u3_assert(0);
  }
}

/* _ce_patch_delete(): delete a patch.
*/
static void
_ce_patch_delete(void)
{
  c3_c ful_c[8193];

  snprintf(ful_c, 8192, "%s/.urb/chk/control.bin", u3P.dir_c);
  if ( unlink(ful_c) ) {
    fprintf(stderr, "loom: failed to delete control.bin: %s\r\n",
                    strerror(errno));
  }

  snprintf(ful_c, 8192, "%s/.urb/chk/memory.bin", u3P.dir_c);
  if ( unlink(ful_c) ) {
    fprintf(stderr, "loom: failed to remove memory.bin: %s\r\n",
                    strerror(errno));
  }
}

/* _ce_patch_verify(): check patch data checksum, at boot.
*/
static c3_o
_ce_patch_verify(u3_ce_patch* pat_u)
{
  c3_w  pag_w;
  c3_h  has_h;
  c3_y* buf_y;
  c3_zs ret_zs;

  if ( U3P_VERLAT != pat_u->con_u->ver_h ) {
    fprintf(stderr, "loom: patch version mismatch: "
                    "have %"PRIc3_h", need %"PRIc3_h"\r\n",
                    pat_u->con_u->ver_h,
                    U3P_VERLAT);
    return c3n;
  }

  {
    c3_z  len_z = sizeof(u3e_control) + (pat_u->con_u->pgs_w * sizeof(u3e_line));
    c3_z  off_z = offsetof(u3e_control, tot_w);
    c3_y *ptr_y = (c3_y*)pat_u->con_u + off_z;
    c3_h  has_h = _ce_muk_buf(len_z - off_z, ptr_y);

    if ( has_h != pat_u->con_u->has_h ) {
      fprintf(stderr, "loom: patch meta checksum fail: "
                      "have=0x%"PRIxc3_h", need=0x%"PRIxc3_h"\r\n",
                      has_h, pat_u->con_u->has_h);
      return c3n;
    }
  }

  buf_y = c3_malloc(_ce_len(_ce_patch_bat));

  //  XX check for sorted page numbers?
  //
  //    read the patch a batch of pages at a time
  //
  for ( c3_z i_z = 0; i_z < pat_u->con_u->pgs_w; i_z += _ce_patch_bat ) {
    c3_z num_z = c3_min(_ce_patch_bat, pat_u->con_u->pgs_w - i_z);
    c3_z len_z = _ce_len(num_z);

    if ( (c3_zs)len_z !=
         (ret_zs = pread(pat_u->mem_i, buf_y, len_z, _ce_len(i_z))) )
    {
      if ( 0 < ret_zs ) {
        fprintf(stderr, "loom: patch partial read: %"PRIc3_zs"\r\n", ret_zs);
      }
      else {
        fprintf(stderr, "loom: patch read: fail %s\r\n", strerror(errno));
      }
      c3_free(buf_y);
      return c3n;
    }

    for ( c3_z j_z = 0; j_z < num_z; j_z++ ) {
      c3_h nas_h = _ce_muk_page(buf_y + _ce_len(j_z));

      pag_w = pat_u->con_u->mem_u[i_z + j_z].pag_w;
      has_h = pat_u->con_u->mem_u[i_z + j_z].has_h;

      if ( has_h != nas_h ) {
        fprintf(stderr, "loom: patch page (%"PRIc3_w") checksum fail: "
                        "have=0x%"PRIxc3_h", need=0x%"PRIxc3_h"\r\n",
                        pag_w, nas_h, has_h);
        c3_free(buf_y);
        return c3n;
      }
#if 0
      else {
        u3l_log("verify: patch %"PRIc3_w"/%"PRIc3_z", %"PRIxc3_h"\r\n",
                pag_w, i_z + j_z, has_h);
      }
#endif
    }
  }

  c3_free(buf_y);
  return c3y;
}

/* _ce_patch_free(): free a patch.
*/
static void
_ce_patch_free(u3_ce_patch* pat_u)
{
  c3_free(pat_u->con_u);
  close(pat_u->ctl_i);
  close(pat_u->mem_i);
  c3_free(pat_u);
}

/* _ce_patch_open(): open patch, if any.
*/
static u3_ce_patch*
_ce_patch_open(void)
{
  u3_ce_patch* pat_u;
  c3_c ful_c[8193];
  c3_i ctl_i, mem_i;

  snprintf(ful_c, 8192, "%s", u3P.dir_c);
  c3_mkdir(ful_c, 0700);

  snprintf(ful_c, 8192, "%s/.urb", u3P.dir_c);
  c3_mkdir(ful_c, 0700);

  snprintf(ful_c, 8192, "%s/.urb/chk/control.bin", u3P.dir_c);
  if ( -1 == (ctl_i = c3_open(ful_c, O_RDWR)) ) {
    //  no control file, no patch. but _ce_patch_delete() unlinks the
    //  control file first: a crash between its two unlinks (or a
    //  filesystem that only persisted the first) leaves the memory file
    //  behind. it's useless without its control file, and it would fail
    //  the exclusive create of the next patch, so remove it.
    //
    if ( ENOENT == errno ) {
      snprintf(ful_c, 8192, "%s/.urb/chk/memory.bin", u3P.dir_c);

      if ( !unlink(ful_c) ) {
        fprintf(stderr, "loom: removed orphaned memory.bin\r\n");
      }
      else if ( ENOENT != errno ) {
        fprintf(stderr, "loom: failed to remove orphaned memory.bin: %s\r\n",
                        strerror(errno));
      }
    }

    return 0;
  }

  snprintf(ful_c, 8192, "%s/.urb/chk/memory.bin", u3P.dir_c);
  if ( -1 == (mem_i = c3_open(ful_c, O_RDWR)) ) {
    close(ctl_i);

    _ce_patch_delete();
    return 0;
  }
  pat_u = c3_malloc(sizeof(u3_ce_patch));
  pat_u->ctl_i = ctl_i;
  pat_u->mem_i = mem_i;
  pat_u->con_u = 0;

  if ( c3n == _ce_patch_read_control(pat_u) ) {
    close(pat_u->ctl_i);
    close(pat_u->mem_i);
    c3_free(pat_u);

    _ce_patch_delete();
    return 0;
  }
  if ( c3n == _ce_patch_verify(pat_u) ) {
    _ce_patch_free(pat_u);
    _ce_patch_delete();
    return 0;
  }
  return pat_u;
}

/* _ce_patch_write_pages(): write [num_w] gathered pages of patch memory,
**                           the first of them patch page [pgc_w].
*/
static void
_ce_patch_write_pages(u3_ce_patch*  pat_u,
                      c3_w          pgc_w,
                      struct iovec* vec_u,
                      c3_w          num_w)
{
  c3_zs ret_zs;

  if ( (c3_zs)_ce_len(num_w) !=
       (ret_zs = pwritev(pat_u->mem_i, vec_u, num_w, _ce_len(pgc_w))) )
  {
    if ( 0 < ret_zs ) {
      fprintf(stderr, "loom: patch partial write: %"PRIc3_zs"\r\n", ret_zs);
    }
    else {
      fprintf(stderr, "loom: patch write: fail: %s\r\n", strerror(errno));
    }
    fprintf(stderr, "info: you probably have insufficient disk space");
    u3_assert(0);
  }
}

/* _ce_page_free(): yes iff [pag_w] is a free page of the home heap,
**                  which starts at page [off_w].
*/
static inline c3_t
_ce_page_free(c3_w pag_w, c3_w off_w)
{
  return (pag_w >= off_w)
      && (u3R->hep.len_w > (pag_w - off_w))
      && (u3a_free_pg == (u3to(u3_post, u3R->hep.pag_p))[pag_w - off_w]);
}

/* _ce_patch_count_page(): count a page, producing new counter.
*/
static c3_w
_ce_patch_count_page(c3_w pag_w,
                     c3_w off_w,
                     c3_w pgc_w)
{
  c3_w blk_w = (pag_w >> u3a_chub_bits_log);
  c3_w bit_w = (pag_w & (u3a_chub_bits-1));

  if (  (u3P.dit_d[blk_w] & ((c3_d)1 << bit_w))
     && (  (pag_w < off_w)
     || (u3R->hep.len_w <= (pag_w - off_w))
     || (u3a_free_pg != (u3to(u3_post, u3R->hep.pag_p))[pag_w - off_w]) ) )
  {
    pgc_w += 1;
  }

  return pgc_w;
}

/* _ce_patch_save_page(): save a page, producing new page counter.
**
**   patch page [n] waits in vec_u[n % _ce_patch_bat]; a full vector is
**   written here, and the caller writes what is left.
*/
static c3_w
_ce_patch_save_page(u3_ce_patch*  pat_u,
                    c3_w          pag_w,
                    c3_w          off_w,
                    c3_w          pgc_w,
                    struct iovec* vec_u)
{
  c3_w  blk_w = (pag_w >> u3a_chub_bits_log);
  c3_w  bit_w = (pag_w & (u3a_chub_bits-1));

  if ( u3P.dit_d[blk_w] & ((c3_d)1 << bit_w) ) {
    if (  (pag_w >= off_w)
       && (u3R->hep.len_w > (pag_w - off_w))
       && (u3a_free_pg == (u3to(u3_post, u3R->hep.pag_p))[pag_w - off_w]) )
    {
      // fprintf(stderr, "save: skip %"PRIc3_w"\r\n", pag_w);
      pat_u->sip_w++;
      return pgc_w;
    }

    c3_w* mem_w = _ce_ptr(pag_w);

    _ce_meas_page(pag_w);

    pat_u->con_u->mem_u[pgc_w].pag_w = pag_w;
    pat_u->con_u->mem_u[pgc_w].has_h = _ce_muk_page(mem_w);

#if 0
    fprintf(stderr, "loom: save page %"PRIc3_w" %"PRIxc3_h"\r\n",
                    pag_w, pat_u->con_u->mem_u[pgc_w].has_h);
#endif
    vec_u[pgc_w % _ce_patch_bat].iov_base = mem_w;
    vec_u[pgc_w % _ce_patch_bat].iov_len  = _ce_page;

    pgc_w += 1;

    if ( !(pgc_w % _ce_patch_bat) ) {
      _ce_patch_write_pages(pat_u, pgc_w - _ce_patch_bat,
                            vec_u, _ce_patch_bat);
    }
  }
  return pgc_w;
}

/* _ce_patch_count(): count the pages a patch of [max_w] pages holds:
**                     the dirty ones that are not free.
*/
static c3_w
_ce_patch_count(c3_w max_w)
{
  c3_w pgs_w = 0;
  c3_w off_w = u3R->rut_p >> u3a_page;
  c3_w i_w;

  for ( i_w = 0; i_w < max_w; i_w++ ) {
    pgs_w = _ce_patch_count_page(i_w, off_w, pgs_w);
  }

  return pgs_w;
}

/* _ce_patch_compose(): make and write current patch, of [pgs_w] pages.
*/
static u3_ce_patch*
_ce_patch_compose(c3_w max_w, c3_w pgs_w)
{
  c3_w off_w = u3R->rut_p >> u3a_page;

  if ( !pgs_w ) {
    return 0;
  }
  else {
    u3_ce_patch* pat_u = c3_malloc(sizeof(u3_ce_patch));
    struct iovec vec_u[_ce_patch_bat];
    c3_w i_w, pgc_w;
    c3_z len_z;

    pat_u->sip_w = 0;

    _ce_patch_create(pat_u);
    len_z = sizeof(u3e_control) + (pgs_w * sizeof(u3e_line));
    pat_u->con_u = c3_malloc(len_z);
    pat_u->con_u->ver_h = U3P_VERLAT;
    pgc_w = 0;

    for ( i_w = 0; i_w < max_w; i_w++ ) {
      pgc_w = _ce_patch_save_page(pat_u, i_w, off_w, pgc_w, vec_u);
    }

    u3_assert( pgc_w == pgs_w );

    if ( pgc_w % _ce_patch_bat ) {
      _ce_patch_write_pages(pat_u, pgc_w - (pgc_w % _ce_patch_bat),
                            vec_u, pgc_w % _ce_patch_bat);
    }

    pat_u->con_u->tot_w = max_w;
    pat_u->con_u->pgs_w = pgc_w;

    {
      c3_z  off_z = offsetof(u3e_control, tot_w);
      c3_y *ptr_y = (c3_y*)pat_u->con_u + off_z;

      pat_u->con_u->has_h = _ce_muk_buf(len_z - off_z, ptr_y);
    }

    _ce_patch_write_control(pat_u);
    return pat_u;
  }
}

/* _ce_patch_sync(): make sure patch is synced to disk.
*/
static void
_ce_patch_sync(u3_ce_patch* pat_u)
{
  if ( -1 == c3_sync(pat_u->ctl_i) ) {
    fprintf(stderr, "loom: control file sync failed: %s\r\n",
                    strerror(errno));
    u3_assert(!"loom: control sync");
  }

  if ( -1 == c3_sync(pat_u->mem_i) ) {
    fprintf(stderr, "loom: patch file sync failed: %s\r\n",
                    strerror(errno));
    u3_assert(!"loom: patch sync");
  }
}

/* _ce_image_sync(): make sure image is synced to disk.
*/
static c3_o
_ce_image_sync(u3e_image* img_u)
{
  if ( -1 == c3_sync(img_u->fid_i) ) {
    fprintf(stderr, "loom: image sync failed: %s\r\n", strerror(errno));
    return c3n;
  }

  return c3y;
}

/* _ce_image_resize(): resize image, truncating if it shrunk.
*/
static void
_ce_image_resize(u3e_image* img_u, c3_w pgs_w)
{
  c3_z  off_z = _ce_len(pgs_w);
  off_t off_i = (off_t)off_z;

  if ( img_u->pgs_w > pgs_w ) {
    if ( off_z != (size_t)off_i ) {
      fprintf(stderr, "loom: image truncate: "
                      "offset overflow (%" PRIc3_ds ") for page %"PRIc3_w"\r\n",
                      (c3_ds)off_i, pgs_w);
      u3_assert(0);
    }

#ifdef U3_OS_windows
    if ( u3_wnd_truncate(img_u->fid_i, (c3_d)off_z) ) {
      fprintf(stderr, "loom: image truncate to %zu failed\r\n", off_z);
      u3_assert(0);
    }
#else
    if ( ftruncate(img_u->fid_i, off_i) ) {
      fprintf(stderr, "loom: image truncate: %s\r\n", strerror(errno));
      u3_assert(0);
    }
#endif
  }

  img_u->pgs_w = pgs_w;
}

/* _ce_patch_apply(): apply patch to images.
*/
static void
_ce_patch_apply(u3_ce_patch* pat_u)
{
  c3_y* buf_y = c3_malloc(_ce_len(_ce_patch_bat));
  c3_zs ret_zs;
  c3_w     i_w;

  //  resize images
  //
  _ce_image_resize(&u3P.img_u, pat_u->con_u->tot_w);

  //  seek to begining of patch
  //
  if ( -1 == lseek(pat_u->mem_i, 0, SEEK_SET) ) {
    fprintf(stderr, "loom: patch apply seek: %s\r\n", strerror(errno));
    u3_assert(0);
  }

  c3_i fid_i = u3P.img_u.fid_i;

  //  write patch pages into the appropriate image: read the patch a
  //  batch of pages at a time, and write each run of consecutive pages
  //  in a batch with one call
  //
  for ( i_w = 0; i_w < pat_u->con_u->pgs_w; i_w += _ce_patch_bat ) {
    u3e_line* lin_u = pat_u->con_u->mem_u + i_w;
    c3_w      num_w = c3_min(_ce_patch_bat, pat_u->con_u->pgs_w - i_w);
    c3_z      len_z = _ce_len(num_w);
    c3_w  j_w, k_w;

    if ( (c3_zs)len_z != (ret_zs = read(pat_u->mem_i, buf_y, len_z)) ) {
      if ( 0 < ret_zs ) {
        fprintf(stderr, "loom: patch apply partial read: %"PRIc3_zs"\r\n",
                        ret_zs);
      }
      else {
        fprintf(stderr, "loom: patch apply read: %s\r\n", strerror(errno));
      }
      u3_assert(0);
    }

    for ( j_w = 0; j_w < num_w; j_w = k_w ) {
      c3_w pag_w = lin_u[j_w].pag_w;

      k_w = j_w + 1;

      while ( (k_w < num_w) && (lin_u[k_w].pag_w == (pag_w + (k_w - j_w))) ) {
        k_w++;
      }

      len_z = _ce_len(k_w - j_w);

      if ( (c3_zs)len_z !=
           (ret_zs = pwrite(fid_i, buf_y + _ce_len(j_w), len_z, _ce_len(pag_w))) )
      {
        if ( 0 < ret_zs ) {
          fprintf(stderr, "loom: patch apply partial write: %"PRIc3_zs"\r\n",
                          ret_zs);
        }
        else {
          fprintf(stderr, "loom: patch apply write: %s\r\n", strerror(errno));
        }
        fprintf(stderr, "info: you probably have insufficient disk space");
        u3_assert(0);
      }
#if 0
      u3l_log("apply: %"PRIc3_w"..%"PRIc3_w, pag_w, pag_w + (k_w - j_w) - 1);
#endif
    }
  }

  c3_free(buf_y);
}

/* u3e_pwrite_all(): write [len_z] bytes from [buf_v] to [fid_i] at
**                   offset [off_d], all of them or fail.
**
**   a short write is retried for the rest, and an interrupted one again:
**   if nothing more can be written, the next call says why. returns 0
**   on success, else what failed: errno's text, or "no progress" for a
**   write that took nothing.
*/
const c3_c*
u3e_pwrite_all(c3_i fid_i, const void* buf_v, c3_z len_z, c3_d off_d)
{
  const c3_y* buf_y = buf_v;

  while ( len_z ) {
    c3_zs ret_zs = pwrite(fid_i, buf_y, len_z, (off_t)off_d);

    if ( 0 < ret_zs ) {
      buf_y += ret_zs;
      off_d += ret_zs;
      len_z -= ret_zs;
    }
    else if ( ret_zs && (EINTR == errno) ) {
      continue;
    }
    else {
      return ret_zs ? strerror(errno) : "no progress";
    }
  }

  return 0;
}

/* _ce_fresh_fail(): report a fresh image that could not be written
**                   ([err_c] is why), and remove what there is of it.
*/
static c3_o
_ce_fresh_fail(const c3_c* cap_c,
               const c3_c* err_c,
               c3_i        fid_i,
               const c3_c* new_c)
{
  fprintf(stderr, "loom: fresh image %s: %s; discarded\r\n",
                  cap_c, err_c);

  if ( -1 != fid_i ) {
    close(fid_i);
  }

  if ( c3_unlink(new_c) && (ENOENT != errno) ) {
    fprintf(stderr, "loom: failed to delete %s: %s\r\n",
                    new_c, strerror(errno));
  }

  return c3n;
}

/* _ce_fresh_paths(): the image's directory, its name and its new file's.
*/
static void
_ce_fresh_paths(c3_c dir_c[8193], c3_c old_c[8193 + 16], c3_c new_c[8193 + 16])
{
  snprintf(dir_c, 8193, "%s/.urb/chk", u3P.dir_c);
  snprintf(old_c, 8193 + 16, "%s/%s.bin", dir_c, u3P.img_u.nam_c);
  snprintf(new_c, 8193 + 16, "%s/%s.bin.new", dir_c, u3P.img_u.nam_c);
}

/* _ce_fresh_write(): write the first [tot_w] pages of the loom to the
**                    new file [new_c], and sync it. produces the file,
**                    open; or -1: it could not be written or synced, it
**                    is gone, and the image is as it was.
**
**   free pages are not written. where the filesystem makes a hole of an
**   unwritten range they are holes, and elsewhere (ntfs, unless the file
**   is marked sparse) zeros; a patch leaves what the image had. their
**   contents are never read.
*/
static c3_i
_ce_fresh_write(c3_w tot_w, const c3_c* new_c)
{
  c3_w  off_w = u3R->rut_p >> u3a_page;
  c3_w  i_w, j_w;
  c3_i  fid_i;

  if ( -1 == (fid_i = c3_open(new_c, O_RDWR | O_CREAT | O_TRUNC, 0666)) ) {
    _ce_fresh_fail("open", strerror(errno), fid_i, new_c);
    return -1;
  }

#ifdef U3_OS_windows
  if ( u3_wnd_truncate(fid_i, (c3_d)_ce_len(tot_w)) ) {
    _ce_fresh_fail("truncate", "failed", fid_i, new_c);
    return -1;
  }
#else
  if ( ftruncate(fid_i, (off_t)_ce_len(tot_w)) ) {
    _ce_fresh_fail("truncate", strerror(errno), fid_i, new_c);
    return -1;
  }
#endif

  //  write each run of pages that are not free, a batch at most per call
  //
  for ( i_w = 0; i_w < tot_w; i_w = j_w ) {
    const c3_c* err_c;
    c3_z        len_z;

    if ( _ce_page_free(i_w, off_w) ) {
      j_w = i_w + 1;
      continue;
    }

    for ( j_w = i_w + 1;
          (j_w < tot_w) && ((j_w - i_w) < _ce_patch_bat)
                        && !_ce_page_free(j_w, off_w);
          j_w++ )
    {}

    len_z = _ce_len(j_w - i_w);

    if ( (err_c = u3e_pwrite_all(fid_i, _ce_ptr(i_w), len_z, _ce_len(i_w))) ) {
      _ce_fresh_fail("write", err_c, fid_i, new_c);
      return -1;
    }
  }

  if ( -1 == c3_sync(fid_i) ) {
    _ce_fresh_fail("sync", strerror(errno), fid_i, new_c);
    return -1;
  }

  return fid_i;
}

#ifndef U3_OS_windows
/* _ce_fresh_commit(): put the new file [new_c] of [tot_w] pages, whole,
**                     synced and open as [fid_i], in the image's place.
**
**   c3n: it could not be renamed. it is gone, and the image is as it
**   was. after the rename nothing is recoverable here: the image is the
**   new one, and a directory that can't be synced is fatal, as an image
**   that can't be synced is after a patch.
*/
static c3_o
_ce_fresh_commit(c3_i        fid_i,
                 c3_w        tot_w,
                 const c3_c* dir_c,
                 const c3_c* old_c,
                 const c3_c* new_c)
{
  c3_i dir_i;

  if ( c3_rename(new_c, old_c) ) {
    return _ce_fresh_fail("rename", strerror(errno), fid_i, new_c);
  }

  //  the image is the new file from here on
  //
  if ( -1 == (dir_i = c3_open(dir_c, O_RDONLY)) ) {
    fprintf(stderr, "loom: fresh image: open %s: %s\r\n",
                    dir_c, strerror(errno));
    u3_assert(!"loom: image directory open");
  }

  if ( -1 == c3_sync(dir_i) ) {
    fprintf(stderr, "loom: fresh image: sync %s: %s\r\n",
                    dir_c, strerror(errno));
    u3_assert(!"loom: image directory sync");
  }

  close(dir_i);
  close(u3P.img_u.fid_i);

  u3P.img_u.fid_i = fid_i;
  u3P.img_u.pgs_w = tot_w;

  return c3y;
}

/* _ce_image_fresh(): write the first [tot_w] pages of the loom to a new
**                    file, and put it in the image's place.
**
**   c3n: the new file could not be written, synced or renamed. it is
**   gone, the image is as it was, and the caller saves with a patch.
**   see _ce_fresh_commit() for what follows the rename.
*/
static c3_o
_ce_image_fresh(c3_w tot_w)
{
  c3_c  dir_c[8193];
  c3_c  old_c[8193 + 16];
  c3_c  new_c[8193 + 16];
  c3_i  fid_i;

  _ce_fresh_paths(dir_c, old_c, new_c);

  if ( -1 == (fid_i = _ce_fresh_write(tot_w, new_c)) ) {
    return c3n;
  }

  return _ce_fresh_commit(fid_i, tot_w, dir_c, old_c, new_c);
}
#else /* ifndef U3_OS_windows */
/* _ce_fresh_tries, _ce_fresh_wait: how often the new image is moved into
**   place before the save gives up, and the milliseconds between tries.
**   another process (a scanner, an indexer) may hold either file open
**   for a moment, and the move fails while it does.
*/
#define _ce_fresh_tries   50
#define _ce_fresh_wait    100

/* _ce_fresh_move(): [new_c], whole and synced, takes the name [old_c],
**                   durably. c3n: it could not, and GetLastError() says
**                   why.
**
**   there is no directory to sync: MOVEFILE_WRITE_THROUGH returns when
**   the move is on disk.
*/
static c3_o
_ce_fresh_move(const c3_c* new_c, const c3_c* old_c)
{
  return MoveFileExA(new_c, old_c,
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)
         ? c3y : c3n;
}

/* _ce_fresh_swap(): the new file [new_c], open as [fid_i], whole and
**                   synced, takes the image's place.
**
**   windows won't replace a file that is mapped or open, so the view
**   and both handles go first. the view takes the loom with it
**   (u3_wnd_loom_unmapf()): from there on the state is in the new file
**   alone, a patch can no longer be composed, and a move that fails is
**   fatal. the old image is whole and still has its name, so the next
**   boot loads it, removes the new file and replays.
*/
static void
_ce_fresh_swap(c3_i fid_i, c3_w tot_w, const c3_c* new_c, const c3_c* old_c)
{
  c3_w  try_w;
  DWORD err_u = 0;

  close(fid_i);

  if ( !(u3C.wag_h & u3o_no_demand) ) {
    u3_assert( c3y == u3_wnd_loom_unmapf() );
  }

  if ( -1 != u3P.img_u.fid_i ) {
    close(u3P.img_u.fid_i);
    u3P.img_u.fid_i = -1;
  }

  for ( try_w = 0; try_w < _ce_fresh_tries; try_w++ ) {
    if ( c3y == _ce_fresh_move(new_c, old_c) ) {
      break;
    }

    err_u = GetLastError();
    Sleep(_ce_fresh_wait);
  }

  if ( _ce_fresh_tries == try_w ) {
    fprintf(stderr, "loom: fresh image: move %s: error %lu\r\n",
                    new_c, (unsigned long)err_u);
    u3_assert(!"loom: image move");
  }

  if ( -1 == (u3P.img_u.fid_i = c3_open(old_c, O_RDWR, 0666)) ) {
    fprintf(stderr, "loom: image reopen %s: %s\r\n", old_c, strerror(errno));
    u3_assert(0);
  }

  u3P.img_u.pgs_w = tot_w;
}
#endif /* ifndef U3_OS_windows */

/* _ce_fresh_tally(): count the dirty pages of the first [tot_w], as a
**                    patch would have: [sip_w] gets the free ones, the
**                    rest go to the measurement.
*/
static void
_ce_fresh_tally(c3_w tot_w, c3_w* sip_w)
{
  c3_w off_w = u3R->rut_p >> u3a_page;
  c3_w i_w;

  *sip_w = 0;

  for ( i_w = 0; i_w < tot_w; i_w++ ) {
    c3_w blk_w = (i_w >> u3a_chub_bits_log);
    c3_w bit_w = (i_w & (u3a_chub_bits-1));

    if ( u3P.dit_d[blk_w] & ((c3_d)1 << bit_w) ) {
      if ( _ce_page_free(i_w, off_w) ) {
        *sip_w += 1;
      }
      else {
        _ce_meas_page(i_w);
      }
    }
  }
}

#ifndef U3_OS_windows
static void _ce_loom_mapf(c3_i fid_i, c3_w pgs_w, c3_w old_w);
static void _ce_loom_protect(c3_w pgs_w, c3_w old_w);
#ifdef U3_SNAPSHOT_VALIDATION
static c3_o _ce_loom_track_sane(void);
static c3_o _ce_loom_fine(void);
#endif

/* u3e_pack_open(): open a new image for a pack to write; -1 if it
**                  can't be.
*/
c3_i
u3e_pack_open(void)
{
  c3_c dir_c[8193];
  c3_c old_c[8193 + 16];
  c3_c new_c[8193 + 16];
  c3_i fid_i;

  //  a dry run's new image is only this process's: unlinked once open
  //  (one left by a crash before the unlink is overwritten: the pier is
  //  locked to one process)
  //
  if ( u3C.wag_h & u3o_dryrun ) {
    snprintf(new_c, sizeof(new_c), "%s/.urb/chk/%s.bin.dry",
                    u3P.dir_c, u3P.img_u.nam_c);

    if ( -1 == (fid_i = c3_open(new_c, O_RDWR | O_CREAT | O_TRUNC, 0600)) ) {
      fprintf(stderr, "loom: pack: open %s: %s\r\n", new_c, strerror(errno));
    }
    else if ( c3_unlink(new_c) ) {
      fprintf(stderr, "loom: pack: unlink %s: %s\r\n", new_c, strerror(errno));
      close(fid_i);
      fid_i = -1;
    }

    return fid_i;
  }

  _ce_fresh_paths(dir_c, old_c, new_c);

  if ( -1 == (fid_i = c3_open(new_c, O_RDWR | O_CREAT | O_TRUNC, 0666)) ) {
    fprintf(stderr, "loom: pack: open %s: %s\r\n", new_c, strerror(errno));
  }

  return fid_i;
}

/* _ce_pread_all(): read [len_z] bytes at [off_d], retrying a short read.
**                  0, or why not.
*/
static const c3_c*
_ce_pread_all(c3_i fid_i, void* buf_v, c3_z len_z, c3_d off_d)
{
  c3_y* buf_y = buf_v;

  while ( len_z ) {
    c3_zs ret_zs = pread(fid_i, buf_y, len_z, (off_t)off_d);

    if ( 0 < ret_zs ) {
      buf_y += ret_zs;
      off_d += ret_zs;
      len_z -= ret_zs;
    }
    else if ( ret_zs && (EINTR == errno) ) {
      continue;
    }
    else {
      return ret_zs ? strerror(errno) : "end of file";
    }
  }

  return 0;
}

/* _ce_loom_fill(): read the first [pgs_w] pages of [fid_i] into a loom
**                  that isn't mapped from its image, of [old_w] pages,
**                  and protect them as a save does.
**
**   a read that fails is fatal: the image is already the new one, and
**   the loom holds part of it (as a failed mapping is fatal).
*/
static void
_ce_loom_fill(c3_i fid_i, c3_w pgs_w, c3_w old_w)
{
  c3_w top_w = c3_max(pgs_w, old_w);
  c3_w i_w;

  if (  top_w
     && (0 != mprotect(_ce_ptr(0), _ce_len(top_w), (PROT_READ | PROT_WRITE))) )
  {
    fprintf(stderr, "loom: fill: unprotect (%"PRIc3_w" pages): %s\r\n",
                    top_w, strerror(errno));
    u3_assert(0);
  }

  for ( i_w = 0; i_w < pgs_w; i_w += _ce_patch_bat ) {
    c3_w        num_w = c3_min((c3_w)_ce_patch_bat, pgs_w - i_w);
    const c3_c* err_c = _ce_pread_all(fid_i, _ce_ptr(i_w),
                                      _ce_len(num_w), _ce_len(i_w));

    if ( err_c ) {
      fprintf(stderr, "loom: fill: read (%"PRIc3_w" pages at %"PRIc3_w"): %s\r\n",
                      num_w, i_w, err_c);
      u3_assert(0);
    }
  }

  _ce_loom_protect(pgs_w, old_w);
}

/* u3e_pack_commit(): sync the new image of [tot_w] pages a pack wrote to
**                    [fid_i], put it in the image's place, and map it
**                    over the loom. with no pages, or if it can't be
**                    synced or renamed, c3n: it is gone, and the image
**                    and the loom are as they were.
*/
c3_o
u3e_pack_commit(c3_i fid_i, c3_w tot_w)
{
  c3_c dir_c[8193];
  c3_c old_c[8193 + 16];
  c3_c new_c[8193 + 16];
  c3_w old_w = u3P.img_u.pgs_w;

  _ce_fresh_paths(dir_c, old_c, new_c);

  //  a dry run's image was never linked: nothing to sync or rename, and
  //  it replaces the image in this process only
  //
  if ( u3C.wag_h & u3o_dryrun ) {
    if ( !tot_w ) {
      fprintf(stderr, "loom: fresh image write: the pack failed; discarded\r\n");
      close(fid_i);
      return c3n;
    }

    close(u3P.img_u.fid_i);
    u3P.img_u.fid_i = fid_i;
    u3P.img_u.pgs_w = tot_w;
  }
  else {
    if ( !tot_w ) {
      return _ce_fresh_fail("write", "the pack failed", fid_i, new_c);
    }

    if ( -1 == c3_sync(fid_i) ) {
      return _ce_fresh_fail("sync", strerror(errno), fid_i, new_c);
    }

    if ( c3n == _ce_fresh_commit(fid_i, tot_w, dir_c, old_c, new_c) ) {
      return c3n;
    }
  }

  if ( u3C.wag_h & u3o_no_demand ) {
    _ce_loom_fill(fid_i, tot_w, old_w);
  }
  else {
    _ce_loom_mapf(fid_i, tot_w, old_w);
  }

#ifdef U3_SNAPSHOT_VALIDATION
  u3_assert( c3y == _ce_loom_track_sane() );
  u3_assert( c3y == _ce_loom_fine() );
#endif

  return c3y;
}
#endif /* ifndef U3_OS_windows */

/* _ce_loom_track_sane(): quiescent page state invariants.
*/
static c3_o
_ce_loom_track_sane(void)
{
  c3_w blk_w, bit_w, max_w, i_w = 0;
  c3_o san_o = c3y;

  max_w = u3P.img_u.pgs_w;

  for ( ; i_w < max_w; i_w++ ) {
    blk_w = i_w >> u3a_chub_bits_log;
    bit_w = i_w & (u3a_chub_bits-1);

    if ( u3P.dit_d[blk_w] & ((c3_d)1 << bit_w) ) {
      fprintf(stderr, "loom: insane image %"PRIc3_w"\r\n", i_w);
      san_o = c3n;
    }
  }

  max_w = u3P.pag_w;

  for ( ; i_w < max_w; i_w++ ) {
    blk_w = i_w >> u3a_chub_bits_log;
    bit_w = i_w & (u3a_chub_bits-1);

    if ( !(u3P.dit_d[blk_w] & ((c3_d)1 << bit_w)) ) {
      fprintf(stderr, "loom: insane open %"PRIc3_w"\r\n", i_w);
      san_o = c3n;
    }
  }

  return san_o;
}

/* _ce_loom_track(): [pgs_w] clean, followed by [dif_w] dirty.
*/
static void
_ce_loom_track(c3_w pgs_w, c3_w dif_w)
{
  c3_w blk_w, bit_w, i_w = 0, max_w = pgs_w;

  for ( ; i_w < max_w; i_w++ ) {
    blk_w = i_w >> u3a_chub_bits_log;
    bit_w = i_w & (u3a_chub_bits-1);
    u3P.dit_d[blk_w] &= ~((c3_d)1 << bit_w);
  }

  max_w += dif_w;

  for ( ; i_w < max_w; i_w++ ) {
    blk_w = i_w >> u3a_chub_bits_log;
    bit_w = i_w & (u3a_chub_bits-1);
    u3P.dit_d[blk_w] |= ((c3_d)1 << bit_w);
  }
}

/* _ce_loom_protect(): protect/track pages from the bottom of memory.
*/
static void
_ce_loom_protect(c3_w pgs_w, c3_w old_w)
{
  c3_w dif_w = 0;

  if ( pgs_w ) {
    if ( 0 != mprotect(_ce_ptr(0), _ce_len(pgs_w), PROT_READ) ) {
      fprintf(stderr, "loom: pure (%"PRIc3_w" pages): %s\r\n",
                      pgs_w, strerror(errno));
      u3_assert(0);
    }
  }

  if ( old_w > pgs_w ) {
    dif_w = old_w - pgs_w;

#ifdef U3_OS_osx
    _ce_loom_unshare_past(pgs_w, old_w);
#endif

    if ( 0 != mprotect(_ce_ptr(pgs_w),
                       _ce_len(dif_w),
                       (PROT_READ | PROT_WRITE)) )
    {
      fprintf(stderr, "loom: foul (%"PRIc3_w" pages, %"PRIc3_w" old): %s\r\n",
                      pgs_w, old_w, strerror(errno));
      u3_assert(0);
    }

#ifdef U3_GUARD_PAGE
    //  protect guard page if clobbered
    //
    //    NB: < pgs_w is precluded by assertion in u3e_save()
    //
    if ( u3P.gar_w < old_w ) {
      fprintf(stderr, "loom: guard on reprotect\r\n");
      u3_assert( !_ce_ward_protect() );
    }
#endif
  }

  _ce_loom_track(pgs_w, dif_w);
}

#ifndef U3_OS_windows
/* _ce_loom_mapf_ephemeral(): map entire loom into ephemeral file
*/
static void
_ce_loom_mapf_ephemeral(void)
{
  if ( MAP_FAILED == mmap(_ce_ptr(0),
                          _ce_len(u3P.pag_w),
                          (PROT_READ | PROT_WRITE),
                          (MAP_FIXED | MAP_SHARED),
                          u3P.eph_i, 0) )
  {
    fprintf(stderr, "loom: initial ephemeral mmap failed (%"PRIc3_w" pages): %s\r\n",
                    u3P.pag_w, strerror(errno));
    u3_assert(0);
  }

  _ce_shr_mark(0, u3P.pag_w, 0);
}
#endif /* ifndef U3_OS_windows */

/* _ce_loom_blit_pages(): read [pgs_w] pages of [fid_i] from [off_w].
*/
static void
_ce_loom_blit_pages(c3_i fid_i, c3_w off_w, c3_w pgs_w)
{
  c3_zs ret_zs;
  c3_w  i_w;

  if ( !pgs_w ) {
    return;
  }

#ifdef U3_OS_windows
  //  pread(2) writes these pages from kernel mode, which the fault handler
  //  cannot rescue, so they must be committed up front.
  //
  if ( c3n == u3_wnd_loom_commit(_ce_ptr(off_w), _ce_len(pgs_w)) ) {
    fprintf(stderr, "loom: blit commit (%"PRIc3_w" pages at %"PRIc3_w")\r\n",
                    pgs_w, off_w);
    u3_assert(0);
  }
#endif

  for ( i_w = off_w; i_w < (off_w + pgs_w); i_w++ ) {
    if ( _ce_page != (ret_zs = pread(fid_i, _ce_ptr(i_w),
                                     _ce_page, _ce_len(i_w))) )
    {
      if ( 0 < ret_zs ) {
        fprintf(stderr, "loom: blit partial read: %"PRIc3_zs"\r\n", ret_zs);
      }
      else {
        fprintf(stderr, "loom: blit read %s\r\n", strerror(errno));
      }
      u3_assert(0);
    }
  }
}

/* _ce_loom_unmapf(): drop the file-backed image mapping, if any.
**
**   NB: windows refuses to truncate a mapped file, and does not guarantee
**   coherence between a mapped view and writes through the file handle.
**   the image mapping must therefore be dropped before a patch is applied.
**   a no-op everywhere else, where mmap(MAP_FIXED) simply replaces it.
*/
static void
_ce_loom_unmapf(void)
{
#ifdef U3_OS_windows
  if ( !(u3C.wag_h & u3o_no_demand) ) {
    c3_c pax_c[8192];

    u3_assert( c3y == u3_wnd_loom_unmapf() );

    //  windows keeps a file's section attached to the handle that created
    //  it, so dropping the view is not enough to allow a truncate: the
    //  descriptor has to be cycled as well.
    //
    snprintf(pax_c, 8192, "%s/.urb/chk/%s.bin", u3P.dir_c, u3P.img_u.nam_c);

    if ( -1 != u3P.img_u.fid_i ) {
      close(u3P.img_u.fid_i);
    }

    if ( -1 == (u3P.img_u.fid_i = c3_open(pax_c, O_RDWR, 0666)) ) {
      fprintf(stderr, "loom: image reopen %s: %s\r\n", pax_c, strerror(errno));
      u3_assert(0);
    }
  }
#endif
}

#ifdef U3_OS_windows
/* _ce_loom_mapf(): map [pgs_w] of [fid_i] into the bottom of memory.
**
**   windows can only map at the allocation granularity (64KB), which is
**   coarser than a loom page (16KB), so the granularity-floored prefix of
**   the image is mapped and the ragged tail (at most 3 pages) is blitted.
**
**   NB: remapping resets all protections above the image, so the whole
**   volatile region is re-dirtied and the guard page re-posted. this is
**   the quiescent invariant anyway: image clean, everything else dirty.
*/
static void
_ce_loom_mapf(c3_i fid_i, c3_w pgs_w, c3_w old_w)
{
  c3_w gan_w = (c3_w)(u3_wnd_loom_gran() >> (u3a_page + u3a_word_bytes_shift));
  c3_w map_w = pgs_w & ~(gan_w - 1);
  c3_w tal_w = pgs_w - map_w;

  u3_assert( c3y == u3_wnd_loom_mapf(fid_i, _ce_len(map_w)) );

  if ( tal_w ) {
    _ce_loom_blit_pages(fid_i, map_w, tal_w);

    if ( 0 != mprotect(_ce_ptr(map_w), _ce_len(tal_w), PROT_READ) ) {
      fprintf(stderr, "loom: tail pure (%"PRIc3_w" pages at %"PRIc3_w"): %s\r\n",
                      tal_w, map_w, strerror(errno));
      u3_assert(0);
    }
  }

#ifdef U3_GUARD_PAGE
  //  NB: not yet posted on the first mapping, from u3e_live()
  //
  if ( u3P.gar_w ) {
    u3_assert( !_ce_ward_protect() );
  }
#endif

  _ce_loom_track(pgs_w, u3P.pag_w - pgs_w);
}
#else
/* _ce_kep: the last save, if it kept the loom's mapping: the runs of
**          pages mapped again, and their pages.
*/
static struct {
  c3_w run_w;
  c3_w rem_w;
} _ce_kep;

/* _ce_loom_mapf_past(): loom pages [pgs_w, old_w), past an image a
**                       save shrank to [pgs_w] pages: anonymous, or the
**                       ephemeral file, writable. the count of them.
*/
static c3_w
_ce_loom_mapf_past(c3_w pgs_w, c3_w old_w)
{
  c3_w dif_w;

  //  past the image: anonymous, or the ephemeral file
  //
  _ce_shr_mark(pgs_w, u3P.pag_w - pgs_w, 0);

  if ( old_w <= pgs_w ) {
    return 0;
  }

  dif_w = old_w - pgs_w;

  if ( u3C.wag_h & u3o_swap ) {
    if ( MAP_FAILED == mmap(_ce_ptr(pgs_w),
                            _ce_len(dif_w),
                            (PROT_READ | PROT_WRITE),
                            (MAP_FIXED | MAP_SHARED),
                            u3P.eph_i, _ce_len(pgs_w)) )
    {
      fprintf(stderr, "loom: ephemeral mmap failed (%"PRIc3_w" pages, %"PRIc3_w" old): %s\r\n",
                      pgs_w, old_w, strerror(errno));
      u3_assert(0);
    }
  }
  else {
    if ( MAP_FAILED == mmap(_ce_ptr(pgs_w),
                            _ce_len(dif_w),
                            (PROT_READ | PROT_WRITE),
                            (MAP_ANON | MAP_FIXED | MAP_PRIVATE),
                            -1, 0) )
    {
      fprintf(stderr, "loom: anonymous mmap failed (%"PRIc3_w" pages, %"PRIc3_w" old): %s\r\n",
                      pgs_w, old_w, strerror(errno));
      u3_assert(0);
    }
  }

#ifdef U3_GUARD_PAGE
  //  protect guard page if clobbered
  //
  //    NB: < pgs_w is precluded by assertion in u3e_save()
  //
  if ( u3P.gar_w < old_w ) {
    fprintf(stderr, "loom: guard on remap\r\n");
    u3_assert( !_ce_ward_protect() );
  }
#endif

  return dif_w;
}

/* _ce_loom_mapf(): map [pgs_w] of [fid_i] into the bottom of memory
**                        (and ephemeralize [old_w - pgs_w] after if needed).
*/
static void
_ce_loom_mapf(c3_i fid_i, c3_w pgs_w, c3_w old_w)
{
  c3_w dif_w;

  if ( pgs_w ) {
    c3_i mfd_i = _ce_image_mfd(fid_i);
    c3_t shr_t = (mfd_i != fid_i);

    if ( MAP_FAILED == mmap(_ce_ptr(0),
                            _ce_len(pgs_w),
                            PROT_READ,
                            (MAP_FIXED | (shr_t ? MAP_SHARED : MAP_PRIVATE)),
                            mfd_i, 0) )
    {
      fprintf(stderr, "loom: file-backed mmap failed (%"PRIc3_w" pages): %s\r\n",
                      pgs_w, strerror(errno));
      u3_assert(0);
    }

    _ce_shr_mark(0, pgs_w, shr_t);
  }

  dif_w = _ce_loom_mapf_past(pgs_w, old_w);

  _ce_loom_track(pgs_w, dif_w);
}

/* _ce_loom_mapf_dirty(): after a patch of [fid_i]'s first [pgs_w]
**                        pages is applied: map the dirty ones among them
**                        from the image again, read-only, and leave the
**                        rest of the mapping as it is (then as
**                        _ce_loom_mapf() past the image).
**
**   a clean page of the image is mapped from it already, read-only, and
**   the patch didn't write it. a dirty one is anonymous memory (copied
**   out of a shared mapping, or a private mapping's own copy, or past
**   the image before this save), the ephemeral file's, or, after
**   u3e_yolo(), a private mapping's page: each now matches the image
**   but for free pages, which a patch skips, and is mapped from it as a
**   save that maps the whole image would. so the loom keeps its
**   resident pages, and a save no longer drops them all for the ship to
**   fault back.
**
**   the image must be the file the loom maps: after a fresh image (a
**   new file), _ce_loom_mapf().
*/
static void
_ce_loom_mapf_dirty(c3_i fid_i, c3_w pgs_w, c3_w old_w)
{
  c3_i mfd_i = _ce_image_mfd(fid_i);
  c3_t shr_t = (mfd_i != fid_i);
  c3_w i_w, j_w, dif_w;

  _ce_kep.run_w = 0;
  _ce_kep.rem_w = 0;

  for ( i_w = 0; i_w < pgs_w; i_w = j_w ) {
    c3_w blk_w = i_w >> u3a_chub_bits_log;
    c3_w bit_w = i_w & (u3a_chub_bits-1);

    //  a whole word of clean pages at once
    //
    if ( !bit_w && !u3P.dit_d[blk_w] ) {
      j_w = i_w + u3a_chub_bits;
      continue;
    }

    j_w = i_w + 1;

    if ( !(u3P.dit_d[blk_w] & ((c3_d)1 << bit_w)) ) {
      continue;
    }

    while (  (j_w < pgs_w)
          && (u3P.dit_d[j_w >> u3a_chub_bits_log]
              & ((c3_d)1 << (j_w & (u3a_chub_bits-1)))) )
    {
      j_w++;
    }

    if ( MAP_FAILED == mmap(_ce_ptr(i_w),
                            _ce_len(j_w - i_w),
                            PROT_READ,
                            (MAP_FIXED | (shr_t ? MAP_SHARED : MAP_PRIVATE)),
                            mfd_i, (off_t)_ce_len(i_w)) )
    {
      fprintf(stderr, "loom: file-backed mmap failed (%" PRIc3_w
                      " pages at %" PRIc3_w "): %s\r\n",
                      j_w - i_w, i_w, strerror(errno));
      u3_assert(0);
    }

    _ce_shr_mark(i_w, j_w - i_w, shr_t);
    _ce_kep.run_w++;
    _ce_kep.rem_w += j_w - i_w;
  }

  dif_w = _ce_loom_mapf_past(pgs_w, old_w);

  _ce_loom_track(pgs_w, dif_w);
}
#endif /* ifdef U3_OS_windows */

/* _ce_loom_blit(): apply pages, in order, from the bottom of memory.
*/
static void
_ce_loom_blit(c3_i fid_i, c3_w pgs_w)
{
  _ce_loom_blit_pages(fid_i, 0, pgs_w);
  _ce_loom_protect(pgs_w, 0);
}

#ifdef U3_SNAPSHOT_VALIDATION
/* _ce_page_fine(): compare page in memory and on disk.
*/
static c3_o
_ce_page_fine(u3e_image* img_u, c3_w pag_w, c3_z off_z)
{
  c3_zs ret_zs;
  c3_y  buf_y[_ce_page];

  if ( _ce_page !=
       (ret_zs = pread(img_u->fid_i, buf_y, _ce_page, off_z)) )
  {
    if ( 0 < ret_zs ) {
      fprintf(stderr, "loom: image fine partial read: %"PRIc3_zs"\r\n", ret_zs);
    }
    else {
      fprintf(stderr, "loom: image fine read: %s\r\n", strerror(errno));
    }
    u3_assert(0);
  }

  {
    c3_h mas_h = _ce_muk_page(_ce_ptr(pag_w));
    c3_h fas_h = _ce_muk_page(buf_y);

    if ( mas_h != fas_h ) {
      fprintf(stderr, "loom: image checksum mismatch: "
                      "page %" PRIc3_w ", mem_h %" PRIxc3_h ", fil_h %" PRIxc3_h "\r\n",
                      pag_w, mas_h, fas_h);
      return c3n;
    }
  }

  return c3y;
}

/* _ce_loom_fine(): compare clean pages in memory and on disk.
*/
static c3_o
_ce_loom_fine(void)
{
  c3_w off_w = u3R->rut_p >> u3a_page;
  c3_w blk_w, bit_w, pag_w, i_w;
  c3_o fin_o = c3y;

  for ( i_w = 0; i_w < u3P.img_u.pgs_w; i_w++ ) {
    pag_w = i_w;
    blk_w = pag_w >> u3a_chub_bits_log;
    bit_w = pag_w & (u3a_chub_bits-1);

    if ( !(u3P.dit_d[blk_w] & ((c3_d)1 << bit_w))
       && (  (pag_w < off_w)
          || (u3R->hep.len_w <= (pag_w - off_w))
          || (u3a_free_pg != (u3to(u3_post, u3R->hep.pag_p))[pag_w - off_w]) ) )
    {
      fin_o = c3a(fin_o, _ce_page_fine(&u3P.img_u, pag_w, _ce_len(pag_w)));
    }
  }

  return fin_o;
}
#endif

/* _ce_image_copy(): copy all of [fom_u] to [tou_u]
*/
static c3_o
_ce_image_copy(u3e_image* fom_u, u3e_image* tou_u)
{
  c3_zs ret_zs;
  c3_w  i_w;

  //  resize images
  //
  _ce_image_resize(tou_u, fom_u->pgs_w);

  //  seek to begining of patch and images
  //
  if (  (-1 == lseek(fom_u->fid_i, 0, SEEK_SET))
     || (-1 == lseek(tou_u->fid_i, 0, SEEK_SET)) )
  {
    fprintf(stderr, "loom: image copy seek: %s\r\n", strerror(errno));
    return c3n;
  }

  //  copy pages into destination image
  //
  for ( i_w = 0; i_w < fom_u->pgs_w; i_w++ ) {
    c3_y buf_y[_ce_page];
    c3_w off_w = i_w;

    if ( _ce_page != (ret_zs = read(fom_u->fid_i, buf_y, _ce_page)) ) {
      if ( 0 < ret_zs ) {
        fprintf(stderr, "loom: image copy partial read: %"PRIc3_zs"\r\n",
                        ret_zs);
      }
      else {
        fprintf(stderr, "loom: image copy read: %s\r\n",
                        strerror(errno));
      }
      return c3n;
    }
    else {
      if ( -1 == lseek(tou_u->fid_i, _ce_len(off_w), SEEK_SET) ) {
        fprintf(stderr, "loom: image copy seek: %s\r\n", strerror(errno));
        return c3n;
      }
      if ( _ce_page != (ret_zs = write(tou_u->fid_i, buf_y, _ce_page)) ) {
        if ( 0 < ret_zs ) {
          fprintf(stderr, "loom: image copy partial write: %"PRIc3_zs"\r\n",
                          ret_zs);
        }
        else {
          fprintf(stderr, "loom: image copy write: %s\r\n", strerror(errno));
        }
        fprintf(stderr, "info: you probably have insufficient disk space");
        return c3n;
      }
    }
  }

  return c3y;
}

/* u3e_backup(): copy snapshot from [pux_c] to [pax_c],
 * overwriting optionally. note that image files must
 * be named "image".
*/
c3_o
u3e_backup(c3_c* pux_c, c3_c* pax_c, c3_o ovw_o)
{
  //  source image file from [pux_c]
  u3e_image nux_u = { .nam_c = "image", .pgs_w = 0 };

  //  destination image file to [pax_c]
  u3e_image nax_u = { .nam_c = "image", .pgs_w = 0 };

  c3_i mod_i = O_RDWR | O_CREAT;

  if ( !pux_c || !pax_c ) {
    fprintf(stderr, "loom: image backup: bad path\r\n");
    return c3n;
  }

  if ( (c3n == ovw_o) && c3_mkdir(pax_c, 0700) ) {
    if ( EEXIST != errno ) {
      fprintf(stderr, "loom: image backup: %s\r\n", strerror(errno));
    }
    return c3n;
  }

  //  open source image files if they exist
  //
  c3_c nux_c[8193];
  snprintf(nux_c, 8192, "%s/%s.bin", pux_c, nux_u.nam_c);
  if (  (0 != access(nux_c, F_OK))
     || (_ce_img_good != _ce_image_open(&nux_u, pux_c, O_RDWR | O_CREAT)) )
  {
    fprintf(stderr, "loom: couldn't open image at %s\r\n", pux_c);
    return c3n;
  }

  //  open destination image files
  c3_c nax_c[8193];
  snprintf(nax_c, 8192, "%s/%s.bin", pax_c, nax_u.nam_c);
  if ( -1 == (nax_u.fid_i = c3_open(nax_c, mod_i, 0666)) ) {
    fprintf(stderr, "loom: c3_open %s: %s\r\n", nax_c, strerror(errno));
    return c3n;
  }

  if (  (c3n == _ce_image_copy(&nux_u, &nax_u))
     || (c3n == _ce_image_sync(&nax_u)) )
  {
    c3_unlink(nax_c);
    fprintf(stderr, "loom: image backup failed\r\n");
    return c3n;
  }

  close(nax_u.fid_i);
  fprintf(stderr, "loom: image backup complete\r\n");
  return c3y;
}

/* _ce_save_patch(): save [pgs_w] dirty pages of the first [max_w] with
**                   a patch: write it, sync it, apply it to the image
**                   and sync that. [sip_w] gets the count of
**                   dirty free pages, which are skipped.
*/
static void
_ce_save_patch(c3_w max_w, c3_w pgs_w, c3_w* sip_w)
{
  u3_ce_patch* pat_u = _ce_patch_compose(max_w, pgs_w);

  if ( u3C.wag_h & u3o_verbose ) {
    fprintf(stderr, "sync: skipped %" PRIc3_w " free", pat_u->sip_w);
    u3a_print_memory(stderr, " pages", pat_u->sip_w << u3a_page);
  }

  //  attempt to avoid propagating anything insane to disk
  //
  u3a_loom_sane();

  if ( u3C.wag_h & u3o_verbose ) {
    u3a_print_memory(stderr, "sync: save", pat_u->con_u->pgs_w << u3a_page);
  }

  //  the patch is not read back here: that read comes from the page
  //  cache, not the disk. boot checks a patch it finds
  //  (_ce_patch_open()), which is what tells a whole patch from one
  //  that a crash cut short.
  //
  _ce_patch_sync(pat_u);

#ifdef U3_SNAPSHOT_VALIDATION
  //  check that clean pages are correct
  //
  u3_assert( c3y == _ce_loom_fine() );
#endif

  //  the image cannot be resized or rewritten while mapped
  //
  _ce_loom_unmapf();

  _ce_patch_apply(pat_u);

  u3_assert( c3y == _ce_image_sync(&u3P.img_u) );

  *sip_w = pat_u->sip_w;

  _ce_patch_free(pat_u);
  _ce_patch_delete();
}

/* _ce_save_fresh(): save the first [max_w] pages, [pgs_w] of them dirty,
**                   as a fresh image. c3n: nothing was saved, and the
**                   image is as it was.
**
**   windows: the image can't be replaced while it is mapped or open,
**   and dropping the view drops the loom. so the dirty pages are
**   counted while the loom is there, and once the new file is whole
**   and synced there is no way back to a patch: see _ce_fresh_swap().
*/
static c3_o
_ce_save_fresh(c3_w max_w, c3_w pgs_w, c3_w* sip_w)
{
  //  attempt to avoid propagating anything insane to disk
  //
  u3a_loom_sane();

#ifdef U3_SNAPSHOT_VALIDATION
  //  check that clean pages are correct
  //
  u3_assert( c3y == _ce_loom_fine() );
#endif

#ifdef U3_OS_windows
  {
    c3_c dir_c[8193];
    c3_c old_c[8193 + 16];
    c3_c new_c[8193 + 16];
    c3_i fid_i;

    _ce_fresh_paths(dir_c, old_c, new_c);

    if ( -1 == (fid_i = _ce_fresh_write(max_w, new_c)) ) {
      return c3n;
    }

    _ce_fresh_tally(max_w, sip_w);
    _ce_fresh_swap(fid_i, max_w, new_c, old_c);
  }
#else
  if ( c3n == _ce_image_fresh(max_w) ) {
    return c3n;
  }

  _ce_fresh_tally(max_w, sip_w);
#endif

  if ( u3C.wag_h & u3o_verbose ) {
    fprintf(stderr, "sync: skipped %" PRIc3_w " free", *sip_w);
    u3a_print_memory(stderr, " pages", *sip_w << u3a_page);
    u3a_print_memory(stderr, "sync: save (fresh image)", pgs_w << u3a_page);
  }

  return c3y;
}

/*
  u3e_save(): save current changes.

  If we are in dry-run mode, do nothing.

  Count the dirty pages; if there are none, we're done.

  If at least one page in `_ce_fresh_part` is dirty, write the whole
  loom below [low_p] to a new file, sync it, rename it over the image
  and sync the directory (`_ce_save_fresh`). A crash leaves the old
  image or the new one, never a mix. (On windows the image's view and
  handles go before the new file is moved into place, and the loom
  with them: see `_ce_fresh_swap`.)

  Otherwise, or if the new file can't be written (`_ce_save_patch`):

  - Write all dirty pages to a patch, and sync the patch files to disk.
  - Write the patch data into the image file (This is idempotent.).
  - Sync the image file.
  - Delete the patchfile and free it.

  Then reset the pages' dirty bits and protection flags. After a patch
  the loom keeps its mapping, and only the pages the patch wrote are
  mapped from the image again (`_ce_loom_mapf_dirty`), so the pages the
  ship uses stay resident; after a fresh image (a new file), or on
  windows, the whole image is mapped again.

  Once we've written the dirty pages to disk, we *could* handle the rest
  of the checkpointing process in a separate thread, but we'd need to
  wait until that finishes before we try to make another snapshot.
*/
void
u3e_save(u3_post low_p, u3_post hig_p)
{
  c3_w old_w = u3P.img_u.pgs_w;
  c3_w sav_w, sip_w;
  c3_d bef_d;
  c3_t kep_t = 0;

  if ( u3C.wag_h & u3o_dryrun ) {
    return;
  }

  bef_d = _ce_meas.on_t ? _ce_meas_us() : 0;

  if ( _ce_meas.on_t ) {
    _ce_meas_faults(_ce_meas.flt_d[1]);
  }

  //  XX discard hig_p and friends
  {
    c3_w nop_w = (low_p >> u3a_page);
    c3_w nor_w = (low_p + (_ce_len_words(1) - 1)) >> u3a_page;
    c3_w sop_w = hig_p >> u3a_page;

    u3_assert( (u3P.gar_w > nop_w) && (u3P.gar_w < sop_w) );

    if ( !(sav_w = _ce_patch_count(nor_w)) ) {
      return;
    }

    //  when much of the image is dirty, write all of it to a new file
    //  and rename that into place: no patch to write, read back and
    //  apply. if that fails before the rename, the image is untouched,
    //  and a patch saves instead.
    //
    if (  (((c3_d)sav_w * _ce_fresh_part) < nor_w)
       || (c3n == _ce_save_fresh(nor_w, sav_w, &sip_w)) )
    {
      _ce_save_patch(nor_w, sav_w, &sip_w);

      //  the loom maps the same file: keep the mapping, but for the
      //  pages the patch wrote (windows drops the view to apply it)
      //
#ifndef U3_OS_windows
      kep_t = !(u3C.wag_h & u3o_no_demand);
#endif
    }
  }

#ifndef U3_OS_windows
  //  before the dirty bits are reset (and checked, below)
  //
  _ce_kep.run_w = 0;
  _ce_kep.rem_w = 0;

  if ( kep_t ) {
    _ce_loom_mapf_dirty(u3P.img_u.fid_i, u3P.img_u.pgs_w, old_w);
  }
#endif

#ifdef U3_SNAPSHOT_VALIDATION
  {
    c3_w pgs_w;
    u3_assert( _ce_img_good == _ce_image_stat(&u3P.img_u, &pgs_w) );
    u3_assert( pgs_w == u3P.img_u.pgs_w );
  }

  //  check that all pages in the image are clean and *fine*,
  //  all others are dirty
  //
  //    since total finery requires total cleanliness,
  //    pages of the image are protected twice.
  //
  _ce_loom_protect(u3P.img_u.pgs_w, old_w);

  u3_assert( c3y == _ce_loom_track_sane() );
  u3_assert( c3y == _ce_loom_fine() );
#endif

  if ( u3C.wag_h & u3o_no_demand ) {
#ifndef U3_SNAPSHOT_VALIDATION
    _ce_loom_protect(u3P.img_u.pgs_w, old_w);
#endif
  }
  else if ( !kep_t ) {
    _ce_loom_mapf(u3P.img_u.fid_i, u3P.img_u.pgs_w, old_w);
  }

#ifndef U3_OS_windows
  if ( _ce_meas.on_t ) {
#ifdef U3_OS_osx
    _ce_meas.map_d[0] = ( -1 != _ce_shr.rof_i );
    _ce_meas.map_d[2] = _ce_shr.unf_w;
#endif
    _ce_meas.map_d[1] = kep_t;
    _ce_meas.map_d[3] = _ce_kep.run_w;
    _ce_meas.map_d[4] = _ce_kep.rem_w;
  }
#endif

  _ce_meas_save(sav_w, sip_w, bef_d);

#ifdef U3_OS_osx
  if ( u3C.wag_h & u3o_verbose ) {
    fprintf(stderr, "sync: %" PRIc3_w " shared pages copied out\r\n",
                    _ce_shr.unf_w);
  }
  _ce_shr.unf_w = 0;
#endif

#ifndef U3_OS_windows
  if ( u3C.wag_h & u3o_verbose ) {
    if ( kep_t ) {
      fprintf(stderr, "sync: mapping kept, %" PRIc3_w " pages mapped"
                      " again in %" PRIc3_w " runs\r\n",
                      _ce_kep.rem_w, _ce_kep.run_w);
    }
  }
#endif

  u3e_toss(low_p, hig_p);
}

/* _ce_toss_pages(): discard ephemeral pages.
*/
static void
_ce_toss_pages(c3_w nor_w, c3_w sou_w)
{
  c3_w  pgs_w = u3P.pag_w - (nor_w + sou_w);
  void* ptr_v = _ce_ptr(nor_w);

  #ifdef U3_OS_windows
  //  NB: decommits, returning commit charge; see wloom.h.
  //
  u3_wnd_loom_toss(ptr_v, _ce_len(pgs_w));
  #else
  if ( -1 == madvise(ptr_v, _ce_len(pgs_w), MADV_DONTNEED) ) {
      fprintf(stderr, "loom: madv_dontneed failed (%"PRIc3_w" pages at %"PRIc3_w"): %s\r\n",
                      pgs_w, nor_w, strerror(errno));
  }
  #endif
}

/* u3e_toss(): discard ephemeral pages.
*/
void
u3e_toss(u3_post low_p, u3_post hig_p)
{
  c3_w nor_w = (low_p + (_ce_len_words(1) - 1)) >> u3a_page;
  c3_w sou_w = u3P.pag_w - (hig_p >> u3a_page);

  _ce_toss_pages(nor_w, sou_w);
}

#ifdef U3_OS_osx
/* _ce_ahead: the image read-ahead's thread.
*/
static struct {
  c3_i fid_i;                           //  a dup() of the image
  c3_d len_d;                           //  bytes to read
  c3_d beg_d;                           //  start, u3e_measure_ms()
} _ce_ahead_u;

/* _ce_image_ahead_main(): read the image's bytes in order, and drop them.
*/
static void*
_ce_image_ahead_main(void* arg_v)
{
  c3_z  win_z = (c3_z)8 << 20;
  c3_y* buf_y = malloc(win_z);
  c3_d  off_d = 0;
  c3_i  err_i = 0;

  if ( !buf_y ) {
    err_i = ENOMEM;
  }
  else {
    while ( off_d < _ce_ahead_u.len_d ) {
      c3_z    red_z = (c3_z)c3_min((c3_d)win_z, _ce_ahead_u.len_d - off_d);
      ssize_t ret_i = pread(_ce_ahead_u.fid_i, buf_y, red_z, (off_t)off_d);

      if ( 0 > ret_i ) {
        if ( EINTR == errno ) continue;
        err_i = errno;
        break;
      }
      else if ( 0 == ret_i ) {
        break;
      }

      off_d += (c3_d)ret_i;
    }

    free(buf_y);
  }

  close(_ce_ahead_u.fid_i);

  if ( err_i ) {
    fprintf(stderr, "boot: read-ahead stopped after %" PRIu64 " MB: %s\r\n",
                    off_d >> 20, strerror(err_i));
  }
  else {
    fprintf(stderr, "boot: read ahead %" PRIu64 " MB in %" PRIu64 " ms\r\n",
                    off_d >> 20, u3e_measure_ms() - _ce_ahead_u.beg_d);
  }

  return 0;
}
#endif

/* _ce_image_ahead(): read the image into the page cache ahead of the
**   loom's faults on its mapping, for an offline operation that reads
**   every live page (u3o_read_ahead).
**
**   on macOS, the advisory calls read synchronously (madvise(MADV_WILLNEED)
**   on the mapping) or take most of the read's time on the caller's thread
**   (fcntl(F_RDADVISE)), so a detached thread pread()s the file through a
**   descriptor of its own. it touches no loom memory, and blocks every
**   signal, whose handlers belong to the main thread. elsewhere on POSIX,
**   posix_fadvise() starts the reads and returns. on Windows, nothing.
**
**   the read-ahead is a hint: a failure is logged, and the operation
**   pages the image in through its faults, as it would without it.
*/
static void
_ce_image_ahead(void)
{
#if defined(U3_OS_osx)
  sigset_t  all_u, old_u;
  pthread_t thr_u;
  c3_i      ret_i;

  _ce_ahead_u.len_d = (c3_d)_ce_len(u3P.img_u.pgs_w);
  _ce_ahead_u.beg_d = u3e_measure_ms();

  if ( -1 == (_ce_ahead_u.fid_i = dup(u3P.img_u.fid_i)) ) {
    fprintf(stderr, "boot: read-ahead: dup: %s\r\n", strerror(errno));
    return;
  }

  sigfillset(&all_u);

  if ( (ret_i = pthread_sigmask(SIG_SETMASK, &all_u, &old_u)) ) {
    fprintf(stderr, "boot: read-ahead: mask: %s\r\n", strerror(ret_i));
    close(_ce_ahead_u.fid_i);
    return;
  }

  ret_i = pthread_create(&thr_u, 0, _ce_image_ahead_main, 0);

  {
    c3_i rez_i = pthread_sigmask(SIG_SETMASK, &old_u, 0);
    //  restoring the mask we read cannot fail
    //
    u3_assert( !rez_i );
  }

  if ( ret_i ) {
    fprintf(stderr, "boot: read-ahead: thread: %s\r\n", strerror(ret_i));
    close(_ce_ahead_u.fid_i);
    return;
  }

  pthread_detach(thr_u);
#elif !defined(U3_OS_windows)
  c3_i ret_i = posix_fadvise(u3P.img_u.fid_i, 0,
                             (off_t)_ce_len(u3P.img_u.pgs_w),
                             POSIX_FADV_WILLNEED);
  if ( ret_i ) {
    fprintf(stderr, "boot: read-ahead: advise: %s\r\n", strerror(ret_i));
  }
#endif
}

/* u3e_live(): start the checkpointing system.
*/
c3_o
u3e_live(c3_o nuu_o, c3_c* dir_c)
{
  //  require that our page size is a multiple of the system page size.
  //
  {
    size_t sys_i = sysconf(_SC_PAGESIZE);

    if ( _ce_page % sys_i ) {
      fprintf(stderr, "loom: incompatible system page size (%zuKB)\r\n",
                      sys_i >> 10);
      exit(1);
    }
  }

#ifdef U3_OS_windows
  //  mappings are placed at the allocation granularity, not the page size,
  //  and the image mapping is floored to it. that floor is only expressible
  //  if the granularity is a whole number of loom pages. in practice this
  //  is always 64KB against a 16KB page.
  //
  if ( !(u3C.wag_h & u3o_no_demand) ) {
    size_t gan_i = u3_wnd_loom_gran();

    if ( gan_i % _ce_page ) {
      fprintf(stderr, "loom: incompatible allocation granularity (%zuKB), "
                      "use --no-demand\r\n", gan_i >> 10);
      exit(1);
    }
  }
#endif

  u3P.dir_c = dir_c;
  u3P.eph_i = 0;
  u3P.img_u.nam_c = "image";
  u3P.pag_w = u3C.wor_i >> u3a_page;
  u3P.dit_d = calloc(u3P.pag_w / u3a_chub_bits, sizeof(c3_d));
#ifdef U3_OS_osx
  _ce_shr_init();
#endif

  //  XX review dryrun requirements, enable or remove
  //
#if 0
  if ( u3C.wag_h & u3o_dryrun ) {
    return c3y;
  } else
#endif
  {
    //  Open the ephemeral space file.
    //
    if ( u3C.wag_h & u3o_swap ) {
#ifdef U3_OS_windows
      //  the ephemeral file is remapped a page at a time, which windows
      //  cannot do: mappings are placed at the 64KB allocation granularity,
      //  and a loom page is 16KB.
      //
      fprintf(stderr, "boot: --swap is not supported on windows\r\n");
      exit(1);
#else
      if ( c3n == _ce_ephemeral_open(&u3P.eph_i) ) {
        fprintf(stderr, "boot: failed to load ephemeral file\r\n");
        exit(1);
      }
#endif
    }

    //  Open image files.
    //
    c3_c chk_c[8193];
    snprintf(chk_c, 8193, "%s/.urb/chk", u3P.dir_c);

    //  a fresh image that a save did not finish (it is renamed over
    //  the image when it is whole and synced) is not the image
    //
    {
      c3_c new_c[8193 + 16];

      snprintf(new_c, sizeof(new_c), "%s/%s.bin.new", chk_c, u3P.img_u.nam_c);

#ifdef U3_OS_windows
      //  the move that replaces the image is not known to be atomic
      //  across a crash. if the image has no file and the new one is
      //  there, the move had begun, so the new file was whole and
      //  synced (_ce_fresh_swap()): finish the move. it is the only
      //  copy of that state, so it is not removed if that fails.
      //
      {
        c3_c old_c[8193 + 16];

        snprintf(old_c, sizeof(old_c), "%s/%s.bin", chk_c, u3P.img_u.nam_c);

        if ( (0 != access(old_c, F_OK)) && (0 == access(new_c, F_OK)) ) {
          if ( c3n == _ce_fresh_move(new_c, old_c) ) {
            fprintf(stderr, "boot: no image, and %s can't take its place:"
                            " error %lu\r\n",
                            new_c, (unsigned long)GetLastError());
            exit(1);
          }
          fprintf(stderr, "boot: finished the save of a fresh image\r\n");
        }
      }
#endif

      if ( !c3_unlink(new_c) ) {
        fprintf(stderr, "boot: removed unfinished image %s\r\n", new_c);
      }
      else if ( ENOENT != errno ) {
        fprintf(stderr, "boot: failed to delete %s: %s\r\n",
                        new_c, strerror(errno));
      }
    }

    _ce_img_stat sat_e = _ce_image_open(&u3P.img_u, chk_c, O_RDWR | O_CREAT);

    if ( _ce_img_fail == sat_e ) {
      fprintf(stderr, "boot: image failed\r\n");
      exit(1);
    }
    else {
      u3_ce_patch* pat_u;

      /* Load any patch files; apply them to images.
      */
      if ( 0 != (pat_u = _ce_patch_open()) ) {
        _ce_patch_apply(pat_u);
        u3_assert( c3y == _ce_image_sync(&u3P.img_u) );
        _ce_patch_free(pat_u);
        _ce_patch_delete();
      }
      else if ( _ce_img_size == sat_e ) {
        fprintf(stderr, "boot: image failed (size)\r\n");
        exit(1);
      }

      //  detect snapshots from a larger loom
      //
      if ( (u3P.img_u.pgs_w + 1) >= u3P.pag_w ) {  // XX?
        fprintf(stderr, "boot: snapshot too big for loom\r\n");
        exit(1);
      }

      //  mark all pages dirty (pages in the snapshot will be marked clean)
      //
      u3e_foul();

      /* Write image files to memory; reinstate protection.
      */
      {
#ifndef U3_OS_windows
        if ( u3C.wag_h & u3o_swap ) {
          _ce_loom_mapf_ephemeral();
        }
#endif

        //  NB: an incoming [nuu_o] means the caller is about to pave a
        //  fresh road, so whatever the image holds is about to be
        //  discarded. loading it is wasted work -- and under demand
        //  paging, expensively so: every page the caller then writes
        //  takes a copy-on-write fault and a page-in, against a snapshot
        //  nobody will read.
        //
        //    the descriptor and [pgs_w] are still wanted. u3e_save()
        //    resizes the image from there, and any pending patch has
        //    already been applied above, for crash recovery.
        //
        //    every page stays dirty from u3e_foul(), which is correct:
        //    nothing in the loom matches the image.
        //
        if ( c3y == nuu_o ) {
          u3a_print_memory(stderr, "live: discarded",
                           _ce_len_words(u3P.img_u.pgs_w));
        }
        else if ( u3C.wag_h & u3o_no_demand ) {
          _ce_loom_blit(u3P.img_u.fid_i, u3P.img_u.pgs_w);
          u3l_log("boot: protected loom");
        }
        else {
          _ce_loom_mapf(u3P.img_u.fid_i, u3P.img_u.pgs_w, 0);

          if ( u3C.wag_h & u3o_read_ahead ) {
            _ce_image_ahead();
          }

          u3l_log("boot: protected loom");
        }
      }

      /* If the images were empty, we are logically booting.
      */
      if ( !u3P.img_u.pgs_w ) {
        u3l_log("live: logical boot");
        nuu_o = c3y;
      }
      else if ( u3C.wag_h & u3o_no_demand ) {
        u3a_print_memory(stderr, "live: loaded", _ce_len_words(u3P.img_u.pgs_w));
      }
      else {
        u3a_print_memory(stderr, "live: mapped", _ce_len_words(u3P.img_u.pgs_w));
      }

#ifdef U3_GUARD_PAGE
      u3_assert( !_ce_ward_post(u3P.img_u.pgs_w, u3P.pag_w) );
#endif
    }
  }

  return nuu_o;
}

/* u3e_stop(): gracefully stop the persistence system.
*/
void
u3e_stop(void)
{
  if ( u3P.eph_i ) {
    _ce_toss_pages(u3P.img_u.pgs_w, u3P.pag_w);
    close(u3P.eph_i);
    unlink(u3C.eph_c);
  }

#ifdef U3_OS_osx
  if ( -1 != _ce_shr.rof_i ) {
    close(_ce_shr.rof_i);
    _ce_shr.rof_i = -1;
  }
  c3_free(_ce_shr.shr_d);
  _ce_shr.shr_d = 0;
#endif

  close(u3P.img_u.fid_i);
  c3_free(u3P.dit_d);
}

/* u3e_yolo(): disable dirty page tracking, read/write whole loom.
*/
c3_o
u3e_yolo(void)
{
  //  NB: u3e_save() will reinstate protection flags
  //
#ifdef U3_OS_osx
  _ce_loom_privatize();
#endif
#ifdef U3_OS_windows
  //  a placeholder loom is more than one mapping, and may hold reserved
  //  pages; VirtualProtect can neither span mappings nor touch reserved
  //  pages.
  //
  if ( c3y == u3_wnd_loom_live() ) {
    if ( c3n == u3_wnd_loom_yolo() ) {
      return c3n;
    }
  }
  else
#endif
  if ( 0 != mprotect(_ce_ptr(0),
                     _ce_len(u3P.pag_w),
                     (PROT_READ | PROT_WRITE)) )
  {
    //  XX confirm recoverable errors
    //
    fprintf(stderr, "loom: yolo: %s\r\n", strerror(errno));
    return c3n;
  }

#ifdef U3_GUARD_PAGE
  u3_assert( !_ce_ward_protect() );
#endif

  return c3y;
}

/* u3e_foul(): dirty all the pages of the loom.
*/
void
u3e_foul(void)
{
  memset((void*)u3P.dit_d, 0xff, sizeof(c3_d) * u3P.pag_w / u3a_chub_bits);
}

/* u3e_init(): initialize guard page tracking, dirty loom
*/
void
u3e_init(void)
{
  u3P.pag_w = u3C.wor_i >> u3a_page;
  u3P.dit_d = calloc(u3P.pag_w / u3a_chub_bits, sizeof(c3_d));
#ifdef U3_OS_osx
  _ce_shr_init();
#endif

  u3P.img_u.fid_i = -1;

  u3e_foul();

#ifdef U3_GUARD_PAGE
  u3_assert( !_ce_ward_post(0, u3P.pag_w) );
#endif
}

/* u3e_ward(): reposition guard page if needed.
*/
void
u3e_ward(u3_post low_p, u3_post hig_p)
{
#ifdef U3_GUARD_PAGE
  c3_w nop_w = low_p >> u3a_page;
  c3_w sop_w = hig_p >> u3a_page;
  c3_w pag_w = u3P.gar_w;

  //  an unposted guard stays so: u3m_boot_lite() paves, and allocates,
  //  before u3e_init(), and a loom paved bare (u3m_init(), u3m_pave(),
  //  as some tests do) has no guard and no dirty bitmap at all
  //
  if ( !pag_w ) {
    return;
  }

  if ( !((pag_w > nop_w) && (pag_w < sop_w)) ) {
    u3_assert( !_ce_ward_post(nop_w, sop_w) );
    u3_assert( !_ce_flaw_mprotect(pag_w) );
    u3_assert( u3P.dit_d[pag_w >> u3a_chub_bits_log] & ((c3_d)1 << (pag_w & (u3a_chub_bits-1))) );
  }
#endif
}
