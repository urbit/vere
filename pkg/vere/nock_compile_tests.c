/// @file

#include "noun.h"
#include "steel.h"
#include "ur/ur.h"
#include "vere.h"

#include "ivory.h"
#include "direct.h"
#include "mars.h"
#include "nock-compile.h"
#include "jets/w.h"

#include <sys/time.h>
#if defined(U3NC_STAT) && defined(__x86_64__)
#  include <x86intrin.h>
#  define _tsc()  ((c3_d)__rdtsc())
#else
#  define _tsc()  ((c3_d)0)
#endif

static c3_d    _time(void);
static u3_weak _run(const c3_c* nam_c, u3_funk fun_f, u3_noun bus, u3_noun fol);
static u3_noun _nock_nc(u3_noun bus_fol);

/* _slurp(): the contents of a file, NUL-terminated, or 0 with a message.
*/
static c3_c*
_slurp(const c3_c* pax_c, size_t* len_i)
{
  FILE* fil_u = fopen(pax_c, "rb");
  c3_c* buf_c;
  long  len_l;

  if ( !fil_u ) {
    fprintf(stderr, "can't open %s\r\n", pax_c);
    return 0;
  }
  fseek(fil_u, 0, SEEK_END);
  len_l = ftell(fil_u);
  fseek(fil_u, 0, SEEK_SET);
  buf_c = c3_calloc(len_l + 1);
  if ( (size_t)len_l != fread(buf_c, 1, len_l, fil_u) ) {
    fprintf(stderr, "short read of %s\r\n", pax_c);
    return 0;
  }
  fclose(fil_u);
  if ( len_i ) *len_i = len_l;
  return buf_c;
}

/* _slog(): render a slog, as the king would.
*/
static c3_d _slog_d[2];   //  slogs printed, and their cycles

static void
_slog(u3_noun hod)
{
  c3_d beg_d = _tsc();

  u3_pier_tank(0, u3h(hod), u3k(u3t(hod)));
  u3z(hod);
  _slog_d[0]++;
  _slog_d[1] += _tsc() - beg_d;
}

/* _steel(): bring the SKA core up to the steel pill: this binary's, or
**           the one in the file U3NC_STEEL.
*/
static void
_steel(void)
{
  if ( getenv("U3NC_STEEL") ) {
    size_t len_i;
    c3_c*  buf_c = _slurp(getenv("U3NC_STEEL"), &len_i);

    if ( !buf_c ) exit(1);
    u3d_boot(u3i_bytes(len_i, (c3_y*)buf_c));
    c3_free(buf_c);
  }
  else {
    u3_mars_steel();
  }
}

/* _setup(): boot the kernel from the ivory pill in the u3n interpreter,
**           which registers its cores, and boot the SKA core from the
**           steel pill, which gets the registrations.
*/
static void
_setup(void)
{
  u3_cue_xeno* sil_u;
  u3_weak      pil;

  //  U3NC_TAIL: which calls are made tail calls where the IR has none
  //  (u3nc_Tail): 0 for none of them
  //
  if ( getenv("U3NC_TAIL") ) {
    u3nc_Tail = atoi(getenv("U3NC_TAIL"));
  }

  //  U3NC_JIT: compiled nock gets native code (a build with -Dska-jit):
  //  the programs that start U3NC_HOT times within U3NC_WIN microseconds
  //  (1: all of them, from the first run)
  //
#ifdef U3NC_JIT
  u3nc_Jit = getenv("U3NC_JIT") && atoi(getenv("U3NC_JIT"));
  if ( getenv("U3NC_HOT") ) {
    u3nc_Hot = atoi(getenv("U3NC_HOT"));
  }
  if ( getenv("U3NC_WIN") ) {
    u3nc_Win = atoi(getenv("U3NC_WIN"));
  }
  //  U3NC_EMIT: native code for every program when it first starts, or
  //  with 2 for the programs that start often, as U3NC_JIT
  //
  u3nc_Emit = 2;
  if ( getenv("U3NC_EMIT") && atoi(getenv("U3NC_EMIT")) ) {
    u3nc_Emit = ( 2 == atoi(getenv("U3NC_EMIT")) ) ? 2 : 1;
    u3nc_Jit  = 1;
  }
#  ifdef U3NC_SWEEP
  if ( u3nc_Jit ) {
    fprintf(stderr, "U3NC_JIT, U3NC_EMIT: no native code in a build that "
                    "sweeps\r\n");
    u3nc_Jit = 0;
  }
#  endif
#endif

  u3C.wag_h |= u3o_hashless;
  u3C.hap_w  = 1000000; //  memo cache sizes, as in the runtime
  u3C.per_w  = 50000;

  //  U3NC_HAP: the transient memo cache's cap instead, for benchmarks
  //
  if ( getenv("U3NC_HAP") ) {
    u3C.hap_w = atoi(getenv("U3NC_HAP"));
  }

  //  the sand zone of an inner road, as in the runtime; U3NC_SAND: its
  //  size in megabytes instead, 0 for none
  //
  u3C.san_w = u3o_sand_default;
  if ( getenv("U3NC_SAND") ) {
    u3C.san_w = atoi(getenv("U3NC_SAND"));
  }

  //  U3NC_LOOM: loom size in bits, for machines that can't map 16GB
  //
  //  U3NC_PIER: the loom is backed by that pier: restored from its image
  //  if it has one, and saved to it after a probe (U3NC_PROBE): a
  //  restart, for the tests of what must not survive one
  //
  {
    c3_c* lom_c = getenv("U3NC_LOOM");
    c3_z  len_z = 1ULL << (lom_c ? atoi(lom_c) : 34);

    if ( getenv("U3NC_PIER") ) {
      u3m_boot(getenv("U3NC_PIER"), len_z);
    }
    else {
      u3m_boot_lite(len_z);
    }
  }

  //  slogs rendered to stderr, which the build shows, without color codes;
  //  after the boot, which clears the handler
  //
  u3C.slog_f = _slog;
  u3_Host.ops_u.dem = c3y;
  u3_Host.ops_u.tem = c3y;

  //  a restored image has its kernel
  //
  if ( u3A->roc ) {
    fprintf(stderr, "setup: image restored, %" PRIc3_w " direct programs\r\n",
            u3h_wyt(u3H->rod_u.ska.dir_p));
    _steel();
    if ( getenv("U3NC_ALL") && !getenv("U3NC_BENCH") ) {
      u3C.wag_h |= u3o_debug_ram | u3o_leak_crash;
    }
    return;
  }

  //  U3NC_IVORY: the kernel from the ivory pill in that file instead of
  //  this binary's
  //
  sil_u = u3s_cue_xeno_init_with(ur_fib27, ur_fib28);
  if ( getenv("U3NC_IVORY") ) {
    size_t len_i;
    c3_c*  buf_c = _slurp(getenv("U3NC_IVORY"), &len_i);

    if ( !buf_c ) exit(1);
    pil = u3s_cue_xeno_with(sil_u, len_i, (c3_y*)buf_c);
    c3_free(buf_c);
  }
  else {
    pil = u3s_cue_xeno_with(sil_u, u3_Ivory_pill_len, u3_Ivory_pill);
  }
  if ( u3_none == pil ) {
    printf("*** fail _setup 1\n");
    exit(1);
  }
  u3s_cue_xeno_done(sil_u);

  if ( c3n == u3v_boot_lite(u3k(pil)) ) {
    printf("*** fail _setup 3\n");
    exit(1);
  }

  _steel();
  u3z(pil);

  //  a run of compiled nock that fails fails here: run once more in u3n
  //  (u3nc_Redo), it would pass for one that went through
  //
  u3nc_Redo = 0;

  //  check reference counts after every run: u3m_soft_top() marks and
  //  sweeps the inner road, recounting references, and a leak or a short
  //  count aborts.  With U3NC_ALL only, the run of every test; off for
  //  benchmarking: the sweep is timed with the run.
  //
  if ( getenv("U3NC_ALL") && !getenv("U3NC_BENCH") ) {
    u3C.wag_h |= u3o_debug_ram | u3o_leak_crash;
  }
}

/* _prof_moth(): the samples of a +moan.
*/
static c3_d
_prof_moth(u3_noun mon)
{
  c3_d tot_d = 0;
  c3_w i_w;

  for ( i_w = 0; i_w < 6; i_w++ ) {
    tot_d += u3r_chub(0, u3h(mon));
    mon = u3t(mon);
  }
  return tot_d + u3r_chub(0, mon);
}

/* _prof_term(): a is a printable term of 2 to 40 bytes.
*/
static c3_t
_prof_term(u3_atom a)
{
  c3_w met_w = u3r_met(3, a);
  c3_y buf_y[40];
  c3_w i_w;
  c3_t let_t = 0;

  if ( (met_w < 2) || (met_w > 40) ) return 0;
  u3r_bytes(0, met_w, buf_y, a);
  for ( i_w = 0; i_w < met_w; i_w++ ) {
    c3_y c_y = buf_y[i_w];
    if ( (c_y >= 'a') && (c_y <= 'z') ) { let_t = 1; continue; }
    if ( ((c_y >= '0') && (c_y <= '9')) || ('-' == c_y) || ('.' == c_y) ) continue;
    return 0;
  }
  return let_t;
}

/* _prof_names(): the terms in a label, depth first within a budget: a
**                label is a path of names, or for cores the SKA
**                registered, a location (the names nested root last) or
**                a battery (the names of the hints in it).
*/
static void
_prof_names(u3_noun lab, c3_c* buf_c, c3_w* b_w, c3_w* bud_w, c3_w* num_w)
{
  while ( (*bud_w > 0) && (*num_w < 10) && (*b_w < 200) ) {
    (*bud_w)--;
    if ( c3y == u3ud(lab) ) {
      if ( _prof_term(lab) ) {
        c3_w met_w = u3r_met(3, lab);
        buf_c[(*b_w)++] = '/';
        u3r_bytes(0, met_w, (c3_y*)buf_c + *b_w, lab);
        *b_w += met_w;
        (*num_w)++;
      }
      return;
    }
    _prof_names(u3h(lab), buf_c, b_w, bud_w, num_w);
    lab = u3t(lab);
  }
}

typedef struct {
  u3_noun pax;
  c3_d    inc_d;
  c3_d    sef_d;
} _prof_row;

static c3_i
_prof_cmp(const void* a, const void* b)
{
  const _prof_row* x = a;
  const _prof_row* y = b;
  return ( x->inc_d < y->inc_d ) ? 1 : ( x->inc_d > y->inc_d ) ? -1 : 0;
}

/* _prof_dump(): print the profile (+doss) by label: the samples a label
**               was on the stack for, and those it was the innermost.
**               In C: +pi-tell crashes on this profile.
*/
static void
_prof_dump(c3_w top_w)
{
  u3_noun day = u3R->pro.day;
  u3_noun mon, hit, cut, lis, i;
  c3_d    tot_d;
  c3_w    len_w = 0, n_w = 0;
  _prof_row* row_u;

  if ( !day ) {
    fprintf(stderr, "prof: no samples\r\n");
    return;
  }
  u3x_trel(day, &mon, &hit, &cut);
  tot_d = _prof_moth(mon);
  lis   = u3qdb_tap(cut);
  for ( i = lis; u3_nul != i; i = u3t(i) ) len_w++;
  row_u = c3_malloc(sizeof(*row_u) * (len_w + 1));

  for ( i = lis; u3_nul != i; i = u3t(i) ) {
    u3_noun pax = u3h(u3h(i)), hum = u3t(u3h(i));
    u3_noun out = u3qdb_tap(u3h(u3t(hum))), j;
    c3_d    inc_d = _prof_moth(u3h(hum)), cal_d = 0;

    for ( j = out; u3_nul != j; j = u3t(j) ) {
      cal_d += u3r_chub(0, u3t(u3h(j)));
    }
    u3z(out);
    row_u[n_w].pax   = pax;
    row_u[n_w].inc_d = inc_d;
    row_u[n_w].sef_d = ( inc_d > cal_d ) ? inc_d - cal_d : 0;
    n_w++;
  }
  qsort(row_u, n_w, sizeof(*row_u), _prof_cmp);

  fprintf(stderr, "prof: %" PRIu64 " samples (10 ms), %" PRIc3_w " labels; "
                  "on stack %%, innermost %%, label\r\n", tot_d, n_w);
  for ( c3_w k_w = 0; (k_w < n_w) && (k_w < top_w); k_w++ ) {
    c3_c   buf_c[256];
    c3_w   b_w = 0;

    {
      c3_w bud_w = 4000, num_w = 0;
      _prof_names(row_u[k_w].pax, buf_c, &b_w, &bud_w, &num_w);
    }
    buf_c[b_w] = 0;
    if ( (k_w < 4) && getenv("U3NC_PROF_RAW") ) {
      u3m_p("prof label", row_u[k_w].pax);
    }
    fprintf(stderr, "prof %5.1f %5.1f  %s\r\n",
                    tot_d ? 100.0 * row_u[k_w].inc_d / tot_d : 0.0,
                    tot_d ? 100.0 * row_u[k_w].sef_d / tot_d : 0.0, buf_c);
  }
  c3_free(row_u);
  u3z(lis);
}

/* _time(): wall clock, in microseconds.
*/
static c3_d
_time(void)
{
  struct timeval tim_u;
  gettimeofday(&tim_u, 0);
  return ((c3_d)tim_u.tv_sec * 1000000) + tim_u.tv_usec;
}

/* _nock_n(): .*(bus fol) with u3n interpreter
*/
static u3_noun
_nock_n(u3_noun bus_fol)
{
  u3_noun bus, fol;
  u3x_cell(bus_fol, &bus, &fol);
  u3k(bus); u3k(fol); u3z(bus_fol);
  return u3n_nock_on(bus, fol);
}

/* _nock_nc(): .*(bus fol) with u3nc interpreter
*/
static u3_noun
_nock_nc(u3_noun bus_fol)
{
  u3_noun bus, fol;
  u3x_cell(bus_fol, &bus, &fol);
  u3k(bus); u3k(fol); u3z(bus_fol);
  return u3nc_nock_on(bus, fol);
}

#ifdef U3NC_STAT
/* _run_jet_d: the jet hits of the last run of the compiled interpreter,
**             which, in a second run, are the program's own: a first
**             one compiles, and the SKA core hits jets of its own.
*/
static c3_d _run_jet_d;
#endif

/* _run_us_d: the time of the last _run(), in microseconds.
*/
static c3_d _run_us_d;

/* _run(): run fun_f on [bus fol] softly, timing it.  RETAINS.
**         Produces the product, or u3_none after printing the trace.
*/
static u3_weak
_run(const c3_c* nam_c, u3_funk fun_f, u3_noun bus, u3_noun fol)
{
#ifdef U3NC_STAT
  u3nc_stat sav_u = u3nc_Stat;
#endif
#ifdef U3NC_STAT
  c3_d    cel_d = u3a_Cel_d;
  c3_d    ops_d[256];
  u3nc_gain gan_u = u3nc_Gain;

  memcpy(ops_d, u3nc_Ops_d, sizeof(ops_d));
#endif
  u3nc_stat low_u = u3nc_Stat;
  c3_d    beg_d = _time();
  c3_d    tsb_d = _tsc();
  u3_noun gon   = u3m_soft(0, fun_f, u3nc(u3k(bus), u3k(fol)));
  c3_d    tse_d = _tsc();
  c3_d    end_d = _time();
  u3_noun pro;

  (void)tsb_d; (void)tse_d;

  if ( 0 != u3h(gon) ) {
    u3_pier_punt_goof(nam_c, gon);
    return u3_none;
  }

  fprintf(stderr, "%s: %" PRIu64 " us\r\n", nam_c, end_d - beg_d);
  _run_us_d = end_d - beg_d;

  //  what the run lowered to native code
  //
  if ( u3nc_Stat.low_d != low_u.low_d ) {
    fprintf(stderr, "  lowered %" PRIu64 " programs, %" PRIu64 " bytes of "
                    "bytecode to %" PRIu64 " of native code, in %" PRIu64
                    " us\r\n",
            u3nc_Stat.low_d - low_u.low_d, u3nc_Stat.lob_d - low_u.lob_d,
            u3nc_Stat.lon_d - low_u.lon_d,
            (u3nc_Stat.lot_d - low_u.lot_d) / 1000);
  }
#ifdef U3NC_STAT
  //  the cells the run allocated, in either interpreter
  //
  fprintf(stderr, "  alloc %" PRIu64 " cells, %.1f Mc\r\n",
          u3a_Cel_d - cel_d, (tse_d - tsb_d) / 1e6);
#endif

  //  the runtime counters of this run of the compiled interpreter
  //
#ifdef U3NC_STAT
  if ( _nock_nc == fun_f ) {
#define D(f)  (u3nc_Stat.f - sav_u.f)
    _run_jet_d = D(jet_d);
    fprintf(stderr, "  stat con %" PRIu64
                    " dek %" PRIu64 " deb %" PRIu64
                    " dro %" PRIu64 " drt %" PRIu64
                    " kal %" PRIu64 " gan %" PRIu64 " bor %" PRIu64
                    " bok %" PRIu64 " bot %" PRIu64
                    " dbi %" PRIu64 " ali %" PRIu64 " alx %" PRIu64
                    " dir %" PRIu64 " sub %" PRIu64 " jet %" PRIu64 "\r\n",
            D(con_d),
            D(dek_d), D(deb_d), D(dro_d), D(drt_d),
            D(kal_d), D(gan_d), D(bor_d), D(bok_d), D(bot_d),
            D(dbi_d), D(ali_d), D(alx_d),
            D(dir_d), D(sub_d), D(jet_d));
    //  where the time of the run went, in TSC cycles (Mc: millions):
    //  indirect calls finding their programs, memoized calls making
    //  keys, looking them up and saving products
    //
    fprintf(stderr, "  time run %.1f Mc ent %" PRIu64 " (%" PRIu64 " by nouns)"
                    " nok %" PRIu64
                    " in %.1f Mc (%.0f c each), %" PRIu64 " entries scanned;"
                    " memo %" PRIu64 " (%" PRIu64 " hits) in %.1f Mc,"
                    " %" PRIu64 " saves in %.1f Mc; jets %" PRIu64
                    " in %.1f Mc\r\n",
            (tse_d - tsb_d) / 1e6, D(ent_d), D(idm_d), D(nok_d), D(nok_c) / 1e6,
            D(nok_d) ? (double)D(nok_c) / D(nok_d) : 0.0, D(mat_d),
            D(mem_d), D(meh_d), D(mem_c) / 1e6, D(mes_d), D(mes_c) / 1e6,
            D(jet_d), D(jet_c) / 1e6);
    fprintf(stderr, "  nok %" PRIu64 ": %" PRIu64 " from a program of the"
                    " current road; %" PRIu64 " of a formula on the home road,"
                    " %" PRIu64 " with the context there too\r\n",
            D(nok_d), D(nkc_d), D(nkf_d), D(nkb_d));
    fprintf(stderr, "  match %" PRIu64 " sock nodes walked, %" PRIu64
                    " known subtrees compared (not the same noun) in %.1f Mc\r\n",
            D(hug_d), D(hus_d), D(hus_c) / 1e6);
#undef D

    //  U3NC_OPS: the ops the run executed, by opcode, and its gains of
    //  references (a build with -DU3NC_GAINS)
    //
    if ( getenv("U3NC_OPS") ) {
      c3_d all_d = 0;

      fprintf(stderr, "  ops");
      for ( c3_w i_w = 0; i_w < 256; i_w++ ) {
        c3_d num_d = u3nc_Ops_d[i_w] - ops_d[i_w];

        if ( num_d ) {
          all_d += num_d;
          fprintf(stderr, " %s=%" PRIu64, u3nc_op_name(i_w), num_d);
        }
      }
      fprintf(stderr, " ALL=%" PRIu64 "\r\n", all_d);

#define G(f, i)  (u3nc_Gain.f[i] - gan_u.f[i])
#define H(f, k, i)  (u3nc_Gain.f[k][i] - gan_u.f[k][i])
      if ( u3nc_Gain.gan_d[0] != gan_u.gan_d[0] ) {
        static const c3_c* nam_c[3] = { "all", "indirect", "counted" };

        for ( c3_w i_w = 0; i_w < 3; i_w++ ) {
          fprintf(stderr, "  gains %s: %" PRIu64 "; of a slot %" PRIu64
                          ", repeated %" PRIu64 ", untested %" PRIu64
                          ", and no call %" PRIu64 "; of a part of a slot %"
                          PRIu64 ", repeated %" PRIu64 ", untested %" PRIu64
                          ", and no call %" PRIu64 "; of a noun gained"
                          " before %" PRIu64 "\r\n",
                  nam_c[i_w], G(gan_d, i_w),
                  H(slo_d, 0, i_w), H(rep_d, 0, i_w), H(rno_d, 0, i_w),
                  H(rnc_d, 0, i_w),
                  H(slo_d, 1, i_w), H(rep_d, 1, i_w), H(rno_d, 1, i_w),
                  H(rnc_d, 1, i_w), G(nou_d, i_w));
        }
        fprintf(stderr, "  gains: %" PRIu64 " records lost, %" PRIu64
                        " tests of counts, %" PRIu64 " runs of blocks\r\n",
                u3nc_Gain.evi_d - gan_u.evi_d, u3nc_Gain.see_d - gan_u.see_d,
                u3nc_Gain.blk_d - gan_u.blk_d);
      }
#undef H
#undef G
    }
  }
#endif

  pro = u3k(u3t(gon));
  u3z(gon);
  return pro;
}

/* _lose(): release a product, or nothing.
*/
static void
_lose(u3_weak pro)
{
  if ( u3_none != pro ) {
    u3z(pro);
  }
}

/* _nano(): monotonic clock, in nanoseconds.
*/
static c3_d
_nano(void)
{
  struct timespec tim_u;
  clock_gettime(CLOCK_MONOTONIC, &tim_u);
  return ((c3_d)tim_u.tv_sec * 1000000000ULL) + tim_u.tv_nsec;
}

/* _loop_n(), _loop_nc(): .*(bus fol) rep times in one road, the products
**                        dropped (U3NC_SWEEP_INNER).
*/
static u3_noun
_loop_n(u3_noun arg)
{
  u3_noun bus = u3h(arg), fol = u3h(u3t(arg));
  c3_d    rep_d = u3r_chub(0, u3t(u3t(arg)));

  while ( rep_d-- ) {
    u3z(u3n_nock_on(u3k(bus), u3k(fol)));
  }
  u3z(arg);
  return 0;
}

static u3_noun
_loop_nc(u3_noun arg)
{
  u3_noun bus = u3h(arg), fol = u3h(u3t(arg));
  c3_d    rep_d = u3r_chub(0, u3t(u3t(arg)));

  while ( rep_d-- ) {
    u3z(u3nc_nock_on(u3k(bus), u3k(fol)));
  }
  u3z(arg);
  return 0;
}

/* _sweep_round(): nanoseconds per run of fun_f on [bus fol], over itr_d
**                 runs: each in a road of its own as an event would be, or,
**                 with inr_t, all in one road.  0 if a run failed.
*/
static double
_sweep_round(u3_funk fun_f, u3_noun bus, u3_noun fol, c3_d itr_d, c3_t inr_t)
{
  c3_d beg_d = _nano();

  if ( inr_t ) {
    u3_noun gon = u3m_soft(0, (_nock_n == fun_f) ? _loop_n : _loop_nc,
                           u3nt(u3k(bus), u3k(fol), u3i_chub(itr_d)));
    c3_t    bad_t = ( 0 != u3h(gon) );

    u3z(gon);
    if ( bad_t ) return 0.0;
  }
  else {
    for ( c3_d i_d = 0; i_d < itr_d; i_d++ ) {
      u3_noun gon = u3m_soft(0, fun_f, u3nc(u3k(bus), u3k(fol)));
      c3_t    bad_t = ( 0 != u3h(gon) );

      u3z(gon);
      if ( bad_t ) return 0.0;
    }
  }
  return (double)(_nano() - beg_d) / (double)itr_d;
}

/* _sweep(): steady state of both interpreters on [bus fol], which have
**           run it already: each loops for U3NC_SWEEP_MS milliseconds
**           (default 20) per round, U3NC_SWEEP_ROUNDS rounds (default 7)
**           alternating, and the minimum of the rounds is reported in
**           nanoseconds per run, on one line starting with "sweep" and
**           tab-separated: name, u3n ns, u3nc ns, u3nc/u3n, first run of
**           u3n and of u3nc in us, runs per round of each.
**           U3NC_SWEEP_INNER: all the runs of a round in one road.
**           U3NC_SWEEP_ONLY=n|nc: loop one interpreter only, for a profile.
*/
static void
_sweep(const c3_c* nam_c, u3_noun bus, u3_noun fol, c3_d fin_d, c3_d fic_d)
{
  c3_c*   mil_c = getenv("U3NC_SWEEP_MS");
  c3_c*   rou_c = getenv("U3NC_SWEEP_ROUNDS");
  c3_t    inr_t = !!getenv("U3NC_SWEEP_INNER");
  double  goal  = 1e6 * (mil_c ? atof(mil_c) : 20.0);
  c3_w    rou_w = rou_c ? atoi(rou_c) : 7;
  u3_funk fun_f[2] = { _nock_n, _nock_nc };
  c3_d    itr_d[2];
  double  min_f[2] = { 0.0, 0.0 };
  c3_c*   onl_c = getenv("U3NC_SWEEP_ONLY");
  c3_t    run_t[2] = { !onl_c || !strcmp(onl_c, "n"),
                       !onl_c || !!strcmp(onl_c, "n") };

  //  calibration: double the runs until a round takes a quarter of the
  //  goal, then scale
  //
  for ( c3_w k_w = 0; k_w < 2; k_w++ ) {
    c3_d   n_d = 1;
    double one;

    if ( !run_t[k_w] ) { itr_d[k_w] = 0; continue; }

    while ( 1 ) {
      one = _sweep_round(fun_f[k_w], bus, fol, n_d, inr_t);
      if ( (0.0 == one) || ((one * n_d) >= (goal / 4)) ) break;
      n_d *= 2;
    }
    if ( 0.0 == one ) {
      fprintf(stderr, "sweep\t%s\tfailed\r\n", nam_c);
      return;
    }
    itr_d[k_w] = c3_max(1, (c3_d)(goal / one));
  }

  for ( c3_w r_w = 0; r_w < rou_w; r_w++ ) {
    for ( c3_w k_w = 0; k_w < 2; k_w++ ) {
      double one;

      if ( !run_t[k_w] ) continue;
      one = _sweep_round(fun_f[k_w], bus, fol, itr_d[k_w], inr_t);

      if ( (0 == r_w) || (one < min_f[k_w]) ) {
        min_f[k_w] = one;
      }
    }
  }

  fprintf(stderr, "sweep\t%s\t%.1f\t%.1f\t%.3f\t%" PRIu64 "\t%" PRIu64
                  "\t%" PRIu64 "\t%" PRIu64 "\r\n",
          nam_c, min_f[0], min_f[1], min_f[1] / min_f[0],
          fin_d, fic_d, itr_d[0], itr_d[1]);
}

/* _test(): compare u3n and u3nc on [bus fol].  TRANSFERS.
**
**   U3NC_ONLY=n|nc: run only that interpreter (u3nc for any other
**   value), and don't compare: to profile one of them alone.
**   U3NC_REPS=k: k warm runs instead of one,
**   the last compared: to drown the compilation in a profile.
*/
static c3_i
_test(const c3_c* nam_c, u3_noun bus, u3_noun fol, c3_t jet_t)
{
  c3_c*   onl_c = getenv("U3NC_ONLY");
  c3_c*   rep_c = getenv("U3NC_REPS");
  c3_t    n_t   = !onl_c || !strcmp(onl_c, "n");
  c3_t    nc_t  = !onl_c || strcmp(onl_c, "n");
  c3_w    rep_w = ( rep_c && (atoi(rep_c) > 0) ) ? atoi(rep_c) : 1;
  u3_weak a = u3_none, b = u3_none;
  c3_i    ret_i = 1;
  c3_d    fin_d = 0, fic_d = 0;

  if ( n_t ) {
    _lose(_run("u3n  first ", _nock_n, bus, fol));
    fin_d = _run_us_d;
  }
  if ( nc_t ) {
    //  U3NC_PROF: vere's sampling profiler over the compiling run, the
    //  samples by the labels of the registered cores they ran in
    //
    c3_t pof_t = !!getenv("U3NC_PROF");

    if ( pof_t ) {
      u3C.wag_h |= u3o_debug_cpu;
      u3t_boot();
    }
    _lose(_run("u3nc first ", _nock_nc, bus, fol));
    fic_d = _run_us_d;
    if ( pof_t ) {
      u3t_boff();
      u3C.wag_h &= ~u3o_debug_cpu;
      _prof_dump(atoi(getenv("U3NC_PROF")) > 1 ? atoi(getenv("U3NC_PROF")) : 60);
    }
    fprintf(stderr, "  slogs: %" PRIu64 " printed in %.3f s\r\n",
                    _slog_d[0], _slog_d[1] / 1.99e9);
  }

  //  U3NC_WAIT=t: the warm runs start at the time t, in seconds of the
  //  epoch, so that processes compared side by side run them together,
  //  whatever their first runs took
  //
  if ( getenv("U3NC_WAIT") ) {
    struct timespec now_u, til_u = { atol(getenv("U3NC_WAIT")), 0 };

    clock_gettime(CLOCK_REALTIME, &now_u);
    fprintf(stderr, "wait: %ld s\r\n", (long)(til_u.tv_sec - now_u.tv_sec));
    if ( til_u.tv_sec > now_u.tv_sec ) {
#ifdef TIMER_ABSTIME
      clock_nanosleep(CLOCK_REALTIME, TIMER_ABSTIME, &til_u, 0);
#else
      //  no sleep until a time: for the time that is left
      //
      struct timespec del_u = { til_u.tv_sec - now_u.tv_sec - 1,
                                1000000000L - now_u.tv_nsec };

      nanosleep(&del_u, 0);
#endif
    }
  }

  while ( rep_w-- ) {
    _lose(a); _lose(b);
    a = n_t  ? _run("u3n  second", _nock_n, bus, fol) : u3_none;
    b = nc_t ? _run("u3nc second", _nock_nc, bus, fol) : u3_none;
  }

  if ( (n_t && (u3_none == a)) || (nc_t && (u3_none == b)) ) {
    fprintf(stderr, "test %s: crashed\r\n", nam_c);
    ret_i = 0;
  }
  else if ( !n_t || !nc_t ) {
    fprintf(stderr, "test %s: ran (%s only, not compared)\r\n",
                    nam_c, n_t ? "u3n" : "u3nc");
  }
  else if ( c3n == u3r_sing(a, b) ) {
    fprintf(stderr, "test %s: mismatch\r\n", nam_c);
    u3m_p("u3n ", a);
    u3m_p("u3nc", b);
    ret_i = 0;
  }
  else {
    fprintf(stderr, "test %s: ok\r\n", nam_c);

    //  U3NC_SWEEP: the steady state of both, measured in loops
    //
    if ( getenv("U3NC_SWEEP") ) {
      _sweep(nam_c, bus, fol, fin_d, fic_d);
    }
  }

  _lose(a); _lose(b);
  u3z(bus); u3z(fol);
  return ret_i;
}

/* _gate(): a gate from hoon source, built on the kernel core, with its
**          sample set.  TRANSFERS.
*/
static u3_noun
_gate(const c3_c* src_c, u3_noun sam)
{
  u3_noun gat = u3v_wish(src_c);
  u3_noun cor = u3nc(u3k(u3h(gat)), u3nc(sam, u3k(u3t(u3t(gat)))));
  u3z(gat);
  return cor;
}

/* _gate_soft(): _gate(), or u3_none after printing the trace if the
**               source doesn't compile.  TRANSFERS.
*/
static u3_weak
_gate_soft(const c3_c* src_c, u3_noun sam)
{
  u3_noun gon = u3m_soft(0, u3v_wish_w, u3i_string(src_c));
  u3_noun cor;

  if ( 0 != u3h(gon) ) {
    u3_pier_punt_goof("probe: bad source", gon);
    u3z(sam);
    return u3_none;
  }
  cor = u3nc(u3k(u3h(u3t(gon))), u3nc(sam, u3k(u3t(u3t(u3t(gon))))));
  u3z(gon);
  return cor;
}

/* _test_ackermann(): ackermann 3 8, with dec from the standard library.
*/
static c3_i
_test_ackermann(void)
{
  u3_noun cor = _gate("|=  [m=@ n=@]\n"
                      "^-  @\n"
                      "?:  =(0 m)  +(n)\n"
                      "?:  =(0 n)  $(m (dec m), n 1)\n"
                      "$(m (dec m), n $(n (dec n)))\n",
                      u3nc(3, 8));

  return _test("ackermann", cor, u3nq(9, 2, 0, 1), 1);
}

static c3_i
_test_iter_dec(void)
{
  u3_noun list = u3_nul;
  for (c3_w i_w = 0; i_w < 10000; i_w++) list = u3nc(1, list);

  u3_noun cor = _gate("|=  l=(list @)\n"
                      "^-  (list @)\n"
                      "?~  l  ~\n"
                      "[(dec i.l) $(l t.l)]\n",
                      list);

  return _test("iterate dec", cor, u3nq(9, 2, 0, 1), 1);
}

static c3_i
_test_iter_vint(void)
{
  u3_noun list = u3_nul;
  for (c3_w i_w = 0; i_w < 10000; i_w++) list = u3nc(1, list);

  u3_noun cor = _gate("|=  l=(list @)\n"
                      "^-  (list @)\n"
                      "?~  l  ~\n"
                      "[+(i.l) $(l t.l)]\n",
                      list);

  return _test("iterate vint", cor, u3nq(9, 2, 0, 1), 1);
}

static c3_i
_test_iter_add(void)
{
  u3_noun list = u3_nul;
  for (c3_w i_w = 0; i_w < 10000; i_w++) list = u3nc(i_w, list);

  u3_noun cor = _gate("|=  l=(list @)\n"
                      "^-  (list @)\n"
                      "?~  l  ~\n"
                      "[(add i.l 1) $(l t.l)]\n",
                      list);

  return _test("iterate add", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_scot_tail(): a jet that punts (+scot on %p), in tail position: JSP,
**                    then the unary program of the callee.
*/
static c3_i
_test_scot_tail(void)
{
  u3_noun cor = _gate("|=  n=@\n"
                      "^-  @t\n"
                      "(scot %p n)\n",
                      123456789);

  return _test("scot tail", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_scot(): a jet that hits (+scot on %ud) and one that punts (%p),
**               not in tail position: CAP.
*/
static c3_i
_test_scot(void)
{
  u3_noun cor = _gate("|=  n=@\n"
                      "^-  [@t @t]\n"
                      "[(scot %ud n) (scot %p n)]\n",
                      123456789);

  return _test("scot", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_scot_loop(): a loop of punting +scot calls (%p, planets), long
**                    enough to profile: U3NC_SCOT_N iterations, default
**                    100000 under U3NC_BENCH and 1000 otherwise.  The
**                    product sums the lengths of the cords.
*/
static c3_i
_test_scot_loop(void)
{
  c3_c*   len_c = getenv("U3NC_SCOT_N");
  c3_w    len_w = len_c ? atoi(len_c) : ( getenv("U3NC_BENCH") ? 100000 : 1000 );
  u3_noun cor   = _gate("|=  n=@\n"
                        "^-  @\n"
                        "=/  i  0\n"
                        "=/  acc  0\n"
                        "|-\n"
                        "?:  =(i n)  acc\n"
                        "$(i +(i), acc (add acc (met 3 (scot %p (add i 123.456.789)))))\n",
                        u3i_word(len_w));

  return _test("scot loop", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_memo_toss(): transient memoization (~+), keyed by the parts of
**                    the subject the callee uses: CAM.
*/
static c3_i
_test_memo_toss(void)
{
  u3_noun cor = _gate("|=  n=@\n"
                      "^-  @\n"
                      "~+\n"
                      "?:  =(0 n)  0\n"
                      "+($(n (dec n)))\n",
                      1000);

  return _test("memo toss", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_memo_keep(): persistent memoization (%memo./path), keyed by the
**                    whole subject: CSM.  The cache is shared with u3n, so
**                    u3nc runs first on a fresh sample to miss it, and
**                    then u3n is checked against what u3nc saved.
*/
static c3_i
_test_memo_keep(void)
{
  const c3_c* src_c = "|=  n=@\n"
                      "^-  @\n"
                      "~>  %memo./ska\n"
                      "?:  =(0 n)  0\n"
                      "+($(n (dec n)))\n";
  u3_noun fol = u3nq(9, 2, 0, 1);
  u3_noun cor = _gate(src_c, 1000);
  u3_weak pro = _run("u3nc fresh ", _nock_nc, cor, fol);

  if ( u3_none == pro ) {
    u3z(cor); u3z(fol);
    return 0;
  }

  u3z(pro);
  u3z(fol);
  return _test("memo keep", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_memo_jet(): persistent memoization of a formula that is also a
**                   jetted arm: CSM still gets the whole subject, not the
**                   first of the registers of the jet's need.
*/
static c3_i
_test_memo_jet(void)
{
  u3_noun gat = u3v_wish("dec");
  u3_noun cor = u3nt(u3k(u3h(gat)), 1001, u3k(u3t(u3t(gat))));
  u3_noun hin = u3nt(11,
                     u3nt(c3__memo, 1, u3nc(c3__ska, u3_nul)),
                     u3k(u3h(gat)));
  u3_noun fol = u3nq(2, u3nc(0, 1), 1, hin);
  u3_weak pro = _run("u3nc fresh ", _nock_nc, cor, fol);

  u3z(gat);

  if ( u3_none == pro ) {
    fprintf(stderr, "test memo jet: crashed\r\n");
    u3z(cor); u3z(fol);
    return 0;
  }

  u3z(pro);
  return _test("memo jet", cor, fol, 1);
}

/* _test_memo_mono(): persistent memoization right in a function compiled as
**                    one of its whole subject: CSM there too.
*/
static c3_i
_test_memo_mono(void)
{
  u3_noun fol = u3nt(11,
                     u3nt(c3__memo, 1, u3nc(c3__ska, u3_nul)),
                     u3nt(4, 0, 2));
  u3_noun bus = u3nc(1001, 7);
  u3_weak pro = _run("u3nc fresh ", _nock_nc, bus, fol);

  if ( u3_none == pro ) {
    fprintf(stderr, "test memo mono: crashed\r\n");
    u3z(bus); u3z(fol);
    return 0;
  }

  u3z(pro);
  return _test("memo mono", bus, fol, 1);
}

/* _test_dies(): a value live into one arm of a branch only: dropped at
**               the start of the other arm.  m is an indirect atom, so
**               the drop (and every consume of x) moves a real reference.
*/
static c3_i
_test_dies(void)
{
  u3_noun cor = _gate("|=  [n=@ m=@]\n"
                      "^-  @\n"
                      "=/  x  (add n m)\n"
                      "?:  =(0 (mod n 2))  x\n"
                      "$(n (dec n))\n",
                      u3nc(7, u3i_string("an atom long enough to be indirect")));

  return _test("dies", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_twice(): a register read twice by one op, consumed by one read:
**                [t t] in CON, (add b b) in ADD, and c twice among the
**                arguments of a tail call.
*/
static c3_i
_test_twice(void)
{
  u3_noun cor = _gate("|=  [a=@ b=@ c=@]\n"
                      "^-  *\n"
                      "=/  t=*  0\n"
                      "|-  ^-  *\n"
                      "?:  =(0 a)  [t (add b b) c]\n"
                      "$(a (dec a), b c, c c, t [t t])\n",
                      u3nt(10, 3, 5));

  return _test("twice", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_twice_call(): a register twice among the arguments of a call of
**                     another program, and of a tail call of one, consumed
**                     by the first of the two: the second reads the slot
**                     the first has emptied, if they are moved one by one.
**                     A cell, so that the second gains a real reference.
*/
static c3_i
_test_twice_call(void)
{
  u3_noun cor = _gate("=>  |%\n"
                      "    ++  f\n"
                      "      |=  [a=* b=* n=@]\n"
                      "      ^-  *\n"
                      "      ?:  =(0 n)  [a b]\n"
                      "      $(n (dec n))\n"
                      "    --\n"
                      "|=  x=*\n"
                      "^-  *\n"
                      "=/  p  (f x x 3)\n"
                      "(f p p 2)\n",
                      u3nc(u3i_string("an indirect atom in a cell"), 7));

  return _test("twice, call", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_cycle(): the arguments of a self call in each other's parameter
**                slots, a rotation of three: the moves that put them in
**                place need a slot to step aside into, and the program
**                has none to spare, so it gets one more.  Indirect atoms,
**                so that every move carries a real reference.
*/
static c3_i
_test_cycle(void)
{
  u3_noun cor = _gate("|=  [a=@ b=@ c=@ n=@]\n"
                      "^-  [@ @ @]\n"
                      "?:  =(0 n)  [a b c]\n"
                      "$(a b, b c, c a, n (dec n))\n",
                      u3nq(u3i_string("the first of three indirect atoms"),
                           u3i_string("the second of three indirect atoms"),
                           u3i_string("the third of three indirect atoms"),
                           7));

  return _test("cycle", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_swap(): two arguments of a self call in each other's slots, and
**               a temporary above the parameters that is dead by the
**               call: the one that steps aside takes its slot.  The other
**               arm of the branch passes every argument in place.
*/
static c3_i
_test_swap(void)
{
  u3_noun cor = _gate("|=  [a=@ b=@ n=@]\n"
                      "^-  [@ @]\n"
                      "?:  =(0 n)  [a b]\n"
                      "=/  m  (dec n)\n"
                      "?:  =(0 (mod m 2))  $(a a, b b, n m)\n"
                      "$(a b, b a, n m)\n",
                      u3nt(u3i_string("the first of two indirect atoms"),
                           u3i_string("the second of two indirect atoms"),
                           7));

  return _test("swap", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_partial(): a register that dies on one edge into a block that
**                   another edge reaches with it consumed already: y is
**                   indirect and read only by the second test of the ?&,
**                   so where the first test fails it dies on the edge to
**                   the no arm, and where the second test runs it is
**                   consumed before the same arm.  Both happen in the loop.
*/
static c3_i
_test_partial(void)
{
  u3_noun cor = _gate("|=  [b=@ n=@]\n"
                      "^-  @\n"
                      "=/  acc  0\n"
                      "|-  ^-  @\n"
                      "?:  =(0 n)  acc\n"
                      "=/  y  (add b n)\n"
                      "=.  acc\n"
                      "  ?:  ?&(=(0 (mod n 2)) =(0 (mod y 3)))\n"
                      "    (add acc 1)\n"
                      "  (add acc 2)\n"
                      "$(n (dec n))\n",
                      u3nc(u3i_string("an atom long enough to be indirect, yes"), 9));

  return _test("partial", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_equal(): branches on the equality of two registers, indirect
**                atoms in a loop.  The first, a test of a ?| whose other
**                test the yes block shares, has one source read past it
**                only by that other test, on the no side: the EQQ
**                consumes it on the fall-through.  The last, in tail
**                position, has each source read past it in one arm only:
**                the EQQ consumes one on each edge.
*/
static c3_i
_test_equal(void)
{
  u3_noun cor = _gate("|=  [a=@ n=@]\n"
                      "^-  @\n"
                      "=/  acc  0\n"
                      "|-  ^-  @\n"
                      "?:  =(0 n)  acc\n"
                      "=/  v  (add n a)\n"
                      "=/  w  (add a 2)\n"
                      "=.  acc\n"
                      "  ?:  ?|(=(v w) =(0 (mod v 2)))\n"
                      "    (add acc 1)\n"
                      "  (add acc w)\n"
                      "=/  y  (add a n)\n"
                      "=/  z  (add a 3)\n"
                      "?:  =(y z)\n"
                      "  $(n (dec n), acc (add acc y))\n"
                      "$(n (dec n), acc (add acc z))\n",
                      u3nc(u3i_string("an atom long enough to be indirect, yes"), 5));

  return _test("equal", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_fork(): a ?: in value position whose arms are autoconses of
**               indirect atoms, taken apart past it.  The IR materializes
**               the loobean and tests it again in every block that reads
**               the product, each arm fulfilling the reads its own way;
**               a register defined in one arm and read past the join is
**               left undefined (kil) on the other path, and its drop
**               there must find nothing to release.
*/
static c3_i
_test_fork(void)
{
  u3_noun cor = _gate("|=  [a=@ n=@]\n"
                      "^-  @\n"
                      "=/  acc  0\n"
                      "|-  ^-  @\n"
                      "?:  =(0 n)  acc\n"
                      "=/  y  (add a n)\n"
                      "=/  p  ?:(=(y (add a 3)) [(add y 1) 1] [2 (add y 2)])\n"
                      "?:  =(0 (mod n 2))\n"
                      "  $(n (dec n), acc (add acc -.p))\n"
                      "$(n (dec n), acc (add acc +.p))\n",
                      u3nc(u3i_string("an atom long enough to be indirect, yes"), 5));

  return _test("fork", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_unused(): the product of a call that is never used (but may
**                 crash, so the call stays): dropped right after it.
*/
static c3_i
_test_unused(void)
{
  u3_noun cor = _gate("|=  n=@\n"
                      "^-  @\n"
                      "=/  x  (dec n)\n"
                      "=/  y  (scot %ud n)\n"
                      "+(n)\n",
                      5);

  return _test("unused", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_bignum(): an indirect atom accumulated in a loop, consumed at
**                 each step by the jet call that replaces it.
*/
static c3_i
_test_bignum(void)
{
  u3_noun cor = _gate("|=  n=@\n"
                      "^-  @\n"
                      "=/  acc=@  1\n"
                      "|-  ^-  @\n"
                      "?:  =(0 n)  acc\n"
                      "$(n (dec n), acc (mul acc 3))\n",
                      200);

  return _test("bignum", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_rebuild(): a core edited and rebuilt each iteration, with its
**                  parts deconstructed and consed back.
*/
static c3_i
_test_rebuild(void)
{
  u3_noun cor = _gate("|=  [n=@ acc=[p=@ q=@ r=(list @)]]\n"
                      "^-  [p=@ q=@ r=(list @)]\n"
                      "?:  =(0 n)  acc\n"
                      "$(n (dec n), acc acc(q +(q.acc), r [p.acc r.acc]))\n",
                      u3nc(50, u3nt(1, 2, u3_nul)));

  return _test("rebuild", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_owned(): a list built and transformed within one computation, so
**                 that its cells are uniquely owned when deconstructed:
**                 a tail-recursive map that conses as it takes apart, and
**                 a non-tail one that conses after the recursive call.
*/
static c3_i
_test_owned(void)
{
  u3_noun cor = _gate("|=  n=@\n"
                      "^-  [(list @) (list @)]\n"
                      "=/  l=(list @)  ~\n"
                      "=.  l  |-  ^-  (list @)\n"
                      "       ?:  =(0 n)  l\n"
                      "       $(n (dec n), l [n l])\n"
                      "=/  m=(list @)  ~\n"
                      "=.  m  |-  ^-  (list @)\n"
                      "       ?:  =(0 n)  m\n"
                      "       $(n (dec n), m [n m])\n"
                      ":-  =/  acc=(list @)  ~\n"
                      "    |-  ^-  (list @)\n"
                      "    ?~  l  acc\n"
                      "    $(l t.l, acc [+(i.l) acc])\n"
                      "|-  ^-  (list @)\n"
                      "?~  m  ~\n"
                      "[+(i.m) $(m t.m)]\n",
                      10000);

  return _test("owned", cor, u3nq(9, 2, 0, 1), 1);
}

/* _test_sew_one(): run src on sam through both interpreters, and, with the
**                  runtime counters, check that u3nc edited an atom in
**                  place mut_d times (over its two runs).
*/
static c3_i
_test_sew_one(const c3_c* nam_c, const c3_c* src_c, u3_noun sam, c3_d mut_d)
{
  c3_i ret_i;
#ifdef U3NC_STAT
  c3_d old_d = u3nc_Stat.mut_d;
#endif

  ret_i = _test(nam_c, _gate(src_c, sam), u3nq(9, 2, 0, 1), 1);

#ifdef U3NC_STAT
  if ( (u3nc_Stat.mut_d - old_d) != mut_d ) {
    fprintf(stderr, "test %s: %" PRIu64 " edits in place, expected %" PRIu64
                    "\r\n", nam_c, u3nc_Stat.mut_d - old_d, mut_d);
    ret_i = 0;
  }
#else
  (void)mut_d;
#endif

  return ret_i;
}

/* _test_sew(): +sew through its transferring driver (CAX/JMX).  A buffer
**              filled byte by byte, consumed at each call, so the driver
**              edits it in place; the same with the buffer borrowed (live
**              after the call), and with a second reference to it (the
**              previous buffer kept), where it must copy; and the edge
**              cases of the edit in place: a write reaching past the
**              buffer's words, writes that clear its top word down to a
**              shorter atom, a direct one and zero, bit and word bloqs,
**              spans across word boundaries, a value wider than its span,
**              an empty span, and a tail call.  The oracles are +rep and
**              +cut, and the copying driver that u3n runs.  The atoms of
**              the edge cases have u3a_sand_big words or more: a smaller
**              one may be sand, which is senior and so never edited.
*/
static c3_i
_test_sew(void)
{
  c3_i ret_i = 1;

  ret_i = _test_sew_one("sew fill",
                        "|=  n=@\n"
                        "=/  buf=@  (bex (mul 8 n))\n"
                        "=/  i=@  0\n"
                        "=/  out=@\n"
                        "  |-  ^-  @\n"
                        "  ?:  =(i n)  buf\n"
                        "  $(i +(i), buf (sew 3 [i 1 (end 3 i)] buf))\n"
                        "?>  =(out (add (bex (mul 8 n)) (rep 3 (gulf 0 (dec n)))))\n"
                        "out\n",
                        4096, 2 * 4096) && ret_i;

  ret_i = _test_sew_one("sew borrowed",
                        "|=  n=@\n"
                        "=/  buf=@  (bex (mul 8 n))\n"
                        "=/  i=@  0\n"
                        "=/  acc=@  0\n"
                        "|-  ^-  @\n"
                        "?:  =(i n)  ?>(=(0 acc) buf)\n"
                        "=/  x=@  (sew 3 [i 1 (end 3 i)] buf)\n"
                        "$(i +(i), acc (mix acc (cut 3 [i 1] x)))\n",
                        4096, 0) && ret_i;

  ret_i = _test_sew_one("sew shared",
                        "|=  n=@\n"
                        "=/  buf=@  (bex (mul 8 n))\n"
                        "=/  old=@  0\n"
                        "=/  i=@  0\n"
                        "|-  ^-  [@ @]\n"
                        "?:  =(i n)\n"
                        "  ?>  =(buf (add (bex (mul 8 n)) (rep 3 (gulf 0 (dec n)))))\n"
                        "  ?>  =(old (add (bex (mul 8 n)) (rep 3 (gulf 0 (sub n 2)))))\n"
                        "  [old buf]\n"
                        "$(i +(i), old buf, buf (sew 3 [i 1 (end 3 i)] buf))\n",
                        4096, 0) && ret_i;

  ret_i = _test_sew_one("sew edges",
                        "|=  n=@\n"
                        "=/  w=@  (mul 64 n)\n"
                        "=/  b=@  (div w 8)\n"
                        ":*  (sew 3 [b 1 0xff] (bex w))\n"
                        "    (sew 3 [(add b 4) 1 0xff] (bex w))\n"
                        "    (sew 3 [b 1 0] (bex w))\n"
                        "    (sew 3 [b 1 0] (add (bex w) 5))\n"
                        "    (sew 3 [b 1 0] (add (bex w) (bex 40)))\n"
                        "    (sew 0 [31 2 0b11] (bex w))\n"
                        "    (sew 5 [1 1 0xdead.beef] (bex w))\n"
                        "    (sew 3 [1 1 0x1234] (bex w))\n"
                        "    (sew 3 [0 8 (bex (add w 6))] (bex w))\n"
                        "    (sew 3 [0 0 0xff] (bex w))\n"
                        "    (sew 4 [(sub (div w 16) 2) 3 (dec (bex 48))] (bex w))\n"
                        "    (sew 3 [(dec b) 2 0xffff] (bex w))\n"
                        "    (sew 3 [0 +(b) (dec (bex (add w 8)))] (bex w))\n"
                        "    =/  e=@  (bex w)\n"
                        "    [(sew 3 [b 1 0xff] e) e]\n"
                        "==\n",
                        u3a_sand_big, 2 * 11) && ret_i;

  ret_i = _test_sew_one("sew tail",
                        "|=  n=@\n"
                        "(sew 3 [(mul 8 n) 1 0xff] (bex (mul 64 n)))\n",
                        u3a_sand_big, 2 * 1) && ret_i;

  return ret_i;
}

/* _fast_n(): the gate cor kicked through u3n's jet dashboard: ~ if
**            u3j_kick() finds no jet, else its product and that of the
**            %fun hook on the gate.  For u3m_soft().
*/
static u3_noun
_fast_n(u3_noun cor_fol)
{
  u3_noun cor, fol, kic;

  u3x_cell(cor_fol, &cor, &fol);
  u3k(cor); u3z(cor_fol);

  if ( u3_none == (kic = u3j_kick(u3k(cor), 2)) ) {
    u3z(cor);
    return u3_nul;
  }

  return u3nc(kic, u3j_hook(cor, "fun"));
}

/* _test_fast(): a %fast hint run only by u3nc: a gate labeled as the
**               kernel's dec, built over its layer, with a hook on its
**               arm.  The analysis registers it, and u3n jets and hooks
**               it through the registration %ir carries back.
*/
static c3_i
_test_fast(void)
{
  u3_noun cor = _gate("|=  *\n"
                      "=>  ..add\n"
                      "~%  %dec  +>\n"
                      "  ==\n"
                      "    %fun  $\n"
                      "  ==\n"
                      "|=  a=@\n"
                      "(sub a 1)\n",
                      0);
  u3_noun fol = u3nq(9, 2, 0, 1);
  u3_weak gat = _run("u3nc fast  ", _nock_nc, cor, fol);
  u3_noun dec, pro;
  c3_i    ret_i = 1;

  u3z(cor); u3z(fol);

  if ( u3_none == gat ) {
    fprintf(stderr, "test fast: crashed\r\n");
    return 0;
  }

  //  with a sample, as u3n meets it
  //
  dec = u3nt(u3k(u3h(gat)), 42, u3k(u3t(u3t(gat))));
  u3z(gat);
  pro = _run("u3n  fast  ", _fast_n, dec, u3_nul);

  if ( u3_none == pro ) {
    fprintf(stderr, "test fast: crashed\r\n");
    ret_i = 0;
  }
  else if ( u3_nul == pro ) {
    fprintf(stderr, "test fast: not jetted by u3n\r\n");
    ret_i = 0;
  }
  else {
    u3_noun exp = u3nc(41, 41);

    if ( c3n == u3r_sing(pro, exp) ) {
      fprintf(stderr, "test fast: mismatch\r\n");
      u3m_p("u3n ", pro);
      ret_i = 0;
    }
    else {
      fprintf(stderr, "test fast: ok\r\n");
    }
    u3z(exp);
    u3z(pro);
  }

  u3z(dec);
  return ret_i;
}

/* _flags: flags to set on the arms of the cores with a name.
*/
typedef struct {
  const c3_c* nam_c;
  c3_o        liv;
  c3_o        ice;
} _flags;

/* _flags_cb(): u3h_walk callback over the rings: set the flags in ptr_v.
*/
static void
_flags_cb(u3_noun kev, void* ptr_v)
{
  const _flags*   fla_u = ptr_v;
  u3j_harm*       ham_u;
  const u3u_harm* arm_u;

  if (  (c3y == u3r_sing_c(fla_u->nam_c, u3h(u3h(u3h(kev)))))
     && (c3y == u3j_ring(u3h(kev), &ham_u, &arm_u)) )
  {
    ham_u->liv = fla_u->liv;
    ham_u->ice = fla_u->ice;
  }
}

/* _set_flags(): set the flags and feed the core the drivers there are now.
*/
static void
_set_flags(const c3_c* nam_c, c3_o liv, c3_o ice)
{
  _flags fla_u = { nam_c, liv, ice };

  u3h_walk_with(u3H->rod_u.ska.pax_p, _flags_cb, &fla_u);
  u3d_hot();
}

/* _off_cb(): u3h_walk callback over the rings: turn off (liv) every arm
**            under a core whose name is in ptr_v, a comma-separated string
**            with a leading and a trailing comma.
*/
static c3_w _off_w;

static void
_off_cb(u3_noun kev, void* ptr_v)
{
  const c3_c*     off_c = ptr_v;
  u3_noun         pax   = u3h(u3h(kev));
  u3j_harm*       ham_u;
  const u3u_harm* arm_u;

  for ( ; u3_nul != pax; pax = u3t(pax) ) {
    c3_c* nam_c = u3r_string(u3h(pax));
    c3_c  key_c[64];
    c3_t  hit_t;

    snprintf(key_c, sizeof(key_c), ",%s,", nam_c);
    hit_t = !!strstr(off_c, key_c);
    c3_free(nam_c);

    if ( hit_t && (c3y == u3j_ring(u3h(kev), &ham_u, &arm_u)) ) {
      ham_u->liv = c3n;
      _off_w++;
      return;
    }
  }
}

/* _test_flags(): the flags of a jet arm hold for the compiled calls
**                through its ring: +scot off, its calls run its program;
**                +scot not perfect, its driver is tested against nock,
**                and its punt (on %p) leaves the subject to the caller.
*/
static c3_i
_test_flags(void)
{
  c3_i ret_i = 1;

  _set_flags("scot", c3n, c3y);
  ret_i = _test_scot() && ret_i;

  _set_flags("scot", c3y, c3n);
  ret_i = _test_scot() && ret_i;

  _set_flags("scot", c3y, c3y);

  fprintf(stderr, "test flags: %s\r\n", ret_i ? "ok" : "failed");
  return ret_i;
}

/* _check(): report a condition.
*/
static c3_i
_check(const c3_c* nam_c, c3_t cnd_t)
{
  fprintf(stderr, "test %s: %s\r\n", nam_c, cnd_t ? "ok" : "failed");
  return cnd_t;
}

/* _ends(): how .*(bus fol) ends in u3n and then twice in compiled nock,
**          the two given as Hoon: 1 if the three return the same noun, 2
**          if the three exit, 0 otherwise.
*/
static c3_w
_ends(const c3_c* bus_c, const c3_c* fol_c)
{
  u3_noun bus   = u3v_wish(bus_c);
  u3_noun fol   = u3v_wish(fol_c);
  u3_noun one   = u3m_soft(0, _nock_n,  u3nc(u3k(bus), u3k(fol)));
  u3_noun two   = u3m_soft(0, _nock_nc, u3nc(u3k(bus), u3k(fol)));
  u3_noun tri   = u3m_soft(0, _nock_nc, u3nc(bus, fol));
  c3_w    end_w = 0;

  if (  (0 == u3h(one)) && (c3y == u3r_sing(one, two))
     && (c3y == u3r_sing(one, tri)) )
  {
    end_w = 1;
  }
  else if (  (c3__exit == u3h(one)) && (c3__exit == u3h(two))
          && (c3__exit == u3h(tri)) )
  {
    end_w = 2;
  }
  u3z(one); u3z(two); u3z(tri);
  return end_w;
}

/* _test_fast_odd(): a %fast hint on a core that the SKA core does not
**                   register.  u3n registers a core whose battery is an
**                   atom and vere feeds the registration to the SKA core
**                   before the next compilation: the core skips it, where
**                   it crashed, and the compilation failed with it.  The
**                   parent is a core of the kernel whose driver has
**                   drivers under it.
*/
static c3_i
_test_fast_odd(void)
{
  static const struct {
    const c3_c* nam_c;
    const c3_c* bus_c;
    const c3_c* fol_c;
  } cas_u[] = {
    { "fast, the battery an atom, under a core",
      "[0 ..lsh]", "[11 [%fast 1 %odd-a [0 3] 0] [1 0] 0 3]" },
    { "fast, the battery an atom, a root",
      "0", "[11 [%fast 1 %odd-b [1 0] 0] [1 8] 1 5]" },
    { "fast, under a root with an atom for a battery",
      "0",
      "[11 [%fast 1 %odd-c [0 3] 0] [1 1 21] "
      "11 [%fast 1 %odd-d [1 0] 0] [1 9] 1 5]" },
    { "fast, under a core with an atom for a battery",
      "[0 ..lsh]",
      "[11 [%fast 1 %odd-e [0 3] 0] [1 1 22] "
      "11 [%fast 1 %odd-f [0 3] 0] [1 11] 0 3]" },
    { "fast, the battery an atom, and a call after it",
      "[lsh ..lsh]",
      "[8 [11 [%fast 1 %odd-g [0 3] 0] [1 13] 0 3] "
      "9 2 10 [6 [1 3] 1 4] 0 6]" }
  };
  c3_i ret_i = 1;
  c3_w i_w;

  for ( i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    ret_i = _check(cas_u[i_w].nam_c,
                   1 == _ends(cas_u[i_w].bus_c, cas_u[i_w].fol_c))
         && ret_i;
  }
  return ret_i;
}

/* _test_fast_lie(): a %fast hint that gives a battery the name of
**   another gate.  The battery of +mul around the kernel, declared %lth
**   (or %gth) with the parent at axis 3, is a core that u3n registers
**   and that no +mul gate is: a gate has its parent at axis 7.  The
**   library keeps both paths of the battery, and +ev runs the jet of
**   the path at which the core it has is registered, the one of +mul;
**   it ran the first of the paths, and folded (mul 5 4) to (lth 5 4).
**
**   Then the gate itself is declared %lth, with its true parent: u3n
**   knows the core already and keeps it, the library has it at two
**   paths, and +ev does not choose between their jets.  (With a name
**   that the registry holds before +mul, as %add, compiled nock still
**   takes that name's driver for the call at run time, by +cole-match,
**   with or without +ev: not fixed, and not tested here.)
**
**   The forged core itself gives no product when its arm is run.  u3n
**   runs the jet of the name it was given, which fails on a sample that
**   is no pair of atoms; compiled nock runs the Hoon of the battery,
**   which exits.
**
**   The declarations stay in the registry for the rest of the process:
**   this test runs last.
*/
static c3_i
_test_fast_lie(void)
{
  static const struct {
    const c3_c* nam_c;
    const c3_c* bus_c;
    const c3_c* fol_c;
    const c3_c* pro_c;        //  the product, or 0: none
  } cas_u[] = {
    { "fast lie, +mul before it",
      "0", "[9 2 10 [6 [1 3 4]] 1 mul]", "12" },
    { "fast lie, the battery of +mul declared %lth",
      "mul", "[7 [11 [%fast 1 %lth [0 3] 0] [0 2] 0 7] 0 3]", "+>:mul" },
    { "fast lie, +mul compiled before it",
      "0", "[9 2 10 [6 [1 3 4]] 1 mul]", "12" },
    { "fast lie, +mul compiled after it",
      "0", "[9 2 10 [6 [1 5 4]] 1 mul]", "20" },
    { "fast lie, the battery of +mul declared %gth",
      "mul", "[7 [11 [%fast 1 %gth [0 3] 0] [0 2] 0 7] 0 3]", "+>:mul" },
    { "fast lie, +mul after %gth",
      "0", "[9 2 10 [6 [1 7 4]] 1 mul]", "28" },
    { "fast lie, the forged core run",
      "mul", "[9 2 11 [%fast 1 %lth [0 3] 0] [0 2] 0 7]", 0 },
    { "fast lie, the gate of +mul declared %lth",
      "mul", "[7 [11 [%fast 1 %lth [0 7] 0] 0 1] 0 3]", "+:mul" },
    { "fast lie, +mul at two paths",
      "0", "[9 2 10 [6 [1 9 4]] 1 mul]", "36" },
    { "fast lie, declared and called at once",
      "mul", "[9 2 10 [6 [1 11 4]] 11 [%fast 1 %lth [0 7] 0] 0 1]", "44" }
  };
  c3_i ret_i = 1;
  c3_w i_w;

  for ( i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    u3_noun bus = u3v_wish(cas_u[i_w].bus_c);
    u3_noun fol = u3v_wish(cas_u[i_w].fol_c);
    u3_noun one = u3m_soft(0, _nock_n,  u3nc(u3k(bus), u3k(fol)));
    u3_noun two = u3m_soft(0, _nock_nc, u3nc(u3k(bus), u3k(fol)));
    u3_noun tri = u3m_soft(0, _nock_nc, u3nc(bus, fol));
    c3_t    cnd_t;

    if ( cas_u[i_w].pro_c ) {
      u3_noun pro = u3v_wish(cas_u[i_w].pro_c);

      cnd_t = (0 == u3h(one)) && (c3y == u3r_sing(pro, u3t(one)))
           && (c3y == u3r_sing(one, two)) && (c3y == u3r_sing(one, tri));
      u3z(pro);
    }
    else {
      cnd_t = (0 != u3h(one)) && (c3__exit == u3h(two))
           && (c3__exit == u3h(tri));
    }
    ret_i = _check(cas_u[i_w].nam_c, cnd_t) && ret_i;
    u3z(one); u3z(two); u3z(tri);
  }
  return ret_i;
}

/* _test_atom_fol(): an atom where a formula goes exits in compiled nock
**                   as it does in u3n, at the entry and in a call of a
**                   formula that the run made: the SKA core, which takes
**                   a cell alone, is not poked for it.
**
**                   A run that exits keeps its programs.  The function
**                   of [9 2 0 1], the formula of every slam, on a core
**                   whose battery is an atom sought a formula at axis 2
**                   and requires nothing of its subject.  Its entry
**                   keeps the atom that was there (_test_ent_seek()),
**                   so it is not the entry of a gate, nor of a core
**                   with another atom there.
*/
static c3_i
_test_atom_fol(void)
{
  static const struct {
    const c3_c* nam_c;
    const c3_c* bus_c;
    const c3_c* fol_c;
    c3_i        end_i;        //  1: returns, 2: exits (_ends())
  } cas_u[] = {
    { "atom formula, at the entry",        "0",       "0", 2 },
    { "atom formula, at the entry, on a cell", "[1 2]", "7", 2 },
    { "atom formula, by 2",                "[0 0]",   "[2 [0 1] 0 2]", 2 },
    { "a formula where the atom was, by 2",
      "[[1 42] 0]", "[2 [0 1] 0 2]", 1 },
    { "atom formula, by 2, a constant",    "0",       "[2 [1 0] 1 0]", 2 },
    { "atom formula, by 2, computed",
      "5", "[2 [0 1] 6 [5 [0 1] 1 5] [1 0] 1 1 9]", 2 },
    { "atom formula, the arm of a gate",
      "[0 lsh]", "[8 [0 3] 9 2 10 [6 [1 3] 1 4] 10 [2 1 0] 0 2]", 2 },
    { "atom formula, by 9",                "[0 0]",   "[9 2 0 1]", 2 },
    { "atom formula, by 9, another atom",  "[5 0]",   "[9 2 0 1]", 2 },
    { "atom formula, on the branch not taken",
      "[0 1]", "[6 [0 3] [9 2 0 1] 1 7]", 1 },
    { "atom formula, on the branch taken",
      "[0 0]", "[6 [0 3] [9 2 0 1] 1 7]", 2 },
    { "a formula where the atom was, on the branch taken",
      "[[1 42] 0]", "[6 [0 3] [9 2 0 1] 1 7]", 1 },
    { "atom formula, from the sample of a gate",
      "[[2 [0 1] 0 6] 7 0]", "[9 2 0 1]", 2 },
    { "a formula where the atom was, from the sample",
      "[[2 [0 1] 0 6] [1 9] 0]", "[9 2 0 1]", 1 }
  };
  c3_i ret_i = 1;
  c3_w i_w;

  for ( i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    ret_i = _check(cas_u[i_w].nam_c,
                   cas_u[i_w].end_i == _ends(cas_u[i_w].bus_c,
                                             cas_u[i_w].fol_c))
         && ret_i;
  }

  //  the entry that the exit of [9 2 0 1] on [0 0] left is that subject's
  //  and no gate's; a gate slammed after it gets an entry of its own,
  //  which is not another gate's either
  //
  {
    u3_noun fol = u3nq(9, 2, 0, 1);
    u3_noun bus = u3nc(0, 0);
    u3_noun gat = _gate("|=(a=@ (add a 40.041))", 1);
    u3_noun tag = _gate("|=(a=@ (add a 40.042))", 1);

    ret_i = _check("atom formula, its entry is kept",
                   c3y == u3nc_entered(bus, fol))
         && ret_i;
    ret_i = _check("atom formula, its entry is no gate's",
                   c3n == u3nc_entered(gat, fol))
         && ret_i;
    ret_i = _test("a gate after an atom formula", u3k(gat), u3k(fol), 1)
         && ret_i;
    ret_i = _check("a gate after an atom formula, its entry",
                   c3y == u3nc_entered(gat, fol))
         && ret_i;
    ret_i = _check("a gate after an atom formula, no other gate's",
                   c3n == u3nc_entered(tag, fol))
         && ret_i;
    u3z(fol); u3z(bus); u3z(gat); u3z(tag);
  }
  return ret_i;
}

/* _test_ent_seek(): an entry is taken for a subject that knows no more
**   than the subject it was compiled for at the places where its
**   function sought a formula and made an indirect call (the second
**   condition of the library's +git): the others get the function the
**   library gives them.
**
**   The gate calls the gate in a unit of its sample.  Slammed with ~ its
**   function sought the battery of the gate under an atom and requires
**   nothing there.  A sample with a gate is not that entry's: its entry
**   requires the battery and calls it directly, and is not the entry of
**   a sample with another gate.  ~ keeps the first entry.
*/
static c3_i
_test_ent_seek(void)
{
  static const c3_c* sam_c[] = {
    "~", "[~ |=(a=@ +(a))]", "[~ |=(a=@ (add a 2))]"
  };
  static const c3_c* nam_c[] = {
    "entry by what was sought, ~",
    "entry by what was sought, a gate",
    "entry by what was sought, another gate"
  };
  u3_noun fol = u3nq(9, 2, 0, 1);
  u3_noun gat[3];
  c3_i    ret_i = 1;
  c3_w    i_w, j_w;

  for ( i_w = 0; i_w < 3; i_w++ ) {
    gat[i_w] = _gate("|=(f=(unit $-(@ @)) ?~(f 40.043 (u.f 5)))",
                     u3v_wish(sam_c[i_w]));
  }

  for ( i_w = 0; i_w < 3; i_w++ ) {
    ret_i = _test(nam_c[i_w], u3k(gat[i_w]), u3k(fol), 1) && ret_i;

    //  the samples slammed so far have entries, the others none
    //
    for ( j_w = 0; j_w < 3; j_w++ ) {
      ret_i = _check(( j_w <= i_w )
                     ? "entry by what was sought, kept"
                     : "entry by what was sought, not another sample's",
                     (( j_w <= i_w ) ? c3y : c3n)
                     == u3nc_entered(gat[j_w], fol))
           && ret_i;
    }
  }

  for ( i_w = 0; i_w < 3; i_w++ ) {
    u3z(gat[i_w]);
  }
  u3z(fol);
  return ret_i;
}

/* _rows_u: the jet arms left without a row of u3u_Harm, by the head of
**          the path of their core: compiled code runs their Hoon.  kel_w:
**          in the trees of that kelvin and older ones only.
*/
static const struct {
  const c3_c* pax_c;
  c3_w        kel_w;
} _rows_u[] = {
  //  the arms that call a gate of their sample
  //
  { "/levy/" }, { "/lien/" }, { "/murn/" }, { "/reel/" }, { "/roll/" },
  { "/skid/" }, { "/skim/" }, { "/skip/" }, { "/spin/" }, { "/turn/" },
  { "/all/by/" }, { "/any/by/" }, { "/jab/by/" }, { "/rep/by/" },
  { "/run/by/" }, { "/urn/by/" }, { "/rep/in/" }, { "/run/in/" },
  { "/fun/bend/" }, { "/fun/cold/" }, { "/fun/comp/" }, { "/fun/cook/" },
  { "/fun/glue/" }, { "/fun/here/" }, { "/fun/stag/" }, { "/fun/stew/" },
  { "/fun/stir/" }, { "/pfix/" }, { "/plug/" }, { "/pose/" }, { "/sfix/" },
  //  drivers of older kernels alone
  //
  { "/loot/pen/", 136 },
  { "/muk/", 137 },
  {}
};

/* _rows_cb(): u3h_walk callback over the rings: count in ptr_v, and name,
**             an arm with no row that _rows_u doesn't list.
*/
static void
_rows_cb(u3_noun kev, void* ptr_v)
{
  c3_w*   num_w = ptr_v;
  u3_noun jax, inx, arg;

  u3x_trel(u3t(kev), &jax, &inx, &arg);

  if ( !arg ) {
    c3_c* pax_c = u3m_pretty_path_road(u3h(u3h(kev)));
    c3_c* kel_c = strrchr(pax_c, '/');
    c3_w  kel_w = ( kel_c && ('k' == kel_c[1]) ) ? atoi(kel_c + 2) : 0;
    c3_w  i_w;

    for ( i_w = 0; _rows_u[i_w].pax_c; i_w++ ) {
      if (  !strncmp(_rows_u[i_w].pax_c, pax_c, strlen(_rows_u[i_w].pax_c))
         && (kel_w >= _rows_u[i_w].kel_w) )
      {
        break;
      }
    }
    if ( !_rows_u[i_w].pax_c ) {
      fprintf(stderr, "rows: %s has a jet and no row in u3u_Harm\r\n", pax_c);
      (*num_w)++;
    }
    u3a_free(pax_c);
  }
}

/* _test_rows(): every registered jet arm has a row in u3u_Harm, by which
**               alone compiled code reaches its driver (u3j_ring()), or
**               is one of _rows_u.
*/
static c3_i
_test_rows(void)
{
  c3_w num_w = 0;

  u3h_walk_with(u3H->rod_u.ska.pax_p, _rows_cb, &num_w);
  return _check("rows: a jet arm has a row, or is left to its Hoon", !num_w);
}

/* _test_memo_cap(): the toss cache of a road in a poke of the SKA core
**                   has the cap of zave.c: 16 million entries, or what
**                   fits half of the road's free space at 256 bytes an
**                   entry, and not under the common cap, which is the
**                   cap of any other road.
*/
static c3_i
_test_memo_cap(void)
{
  c3_w fag_w = u3R->how.fag_w;
  c3_w hap_w = u3C.hap_w;
  c3_w cap_w[3];
  c3_d fit_d[3];
  c3_w i_w;

  //  another road; a road in a poke; and that with a common cap over
  //  16 million
  //
  for ( i_w = 0; i_w < 3; i_w++ ) {
    if ( i_w ) {
      u3R->how.fag_w |= u3a_flag_ska1;
    }
    u3C.hap_w = ( 2 == i_w ) ? 1000000000 : 1000000;
    u3m_hate(1 << 18);
    fit_d[i_w] = ((c3_d)u3a_open(u3R) * sizeof(c3_w)) / 512;
    u3z_save(u3z_memo_toss, u3nc(c3__test, i_w), 0);
    cap_w[i_w] = u3to(u3h_root, u3R->cax.har_p)->max_w;
    u3m_love(u3_nul);
    u3R->how.fag_w = fag_w;
    u3C.hap_w      = hap_w;
  }

  return _check("memo cap, a road outside a poke", 1000000 == cap_w[0])
      &  _check("memo cap, a road in a poke",
                cap_w[1] == c3_max((c3_d)1000000,
                                   c3_min((c3_d)16000000, fit_d[1])))
      &  _check("memo cap, the common cap is the larger",
                1000000000 == cap_w[2]);
}

/* _test_seen(): a part of a subject that nests under a part of a sock is
**               remembered for the stay in the road (nc_seen), on the home
**               road too, where the two parts of the sock are held with
**               it; u3nc_road() ends the stay and gives all three back,
**               and so does a leap.  In another road a sock of that road
**               is not remembered.
*/
static c3_w
_use(u3_noun som)
{
  return ((u3a_noun*)u3a_to_ptr(som))->use_w;
}

static c3_i
_test_seen(void)
{
  u3_noun cape  = u3nc(c3y, c3n);
  u3_noun data  = u3nc(7, 0);
  u3_noun sub   = u3nc(7, 8);
  u3_noun oth   = u3nc(7, 9);
  c3_i    ret_i = 1;

  u3_assert( &(u3H->rod_u) == u3R );
  u3nc_road();

  ret_i = _check("seen, nothing yet", !u3nc_seen(cape, data, sub)) && ret_i;

  u3nc_see(cape, data, sub);
  ret_i = _check("seen, home road",
                 u3nc_seen(cape, data, sub) && !u3nc_seen(cape, data, oth))
       && ret_i;
  ret_i = _check("seen, home road holds",
                 (2 == _use(cape)) && (2 == _use(data)) && (2 == _use(sub)))
       && ret_i;

  u3nc_see(cape, data, sub);
  ret_i = _check("seen, home road, again",
                 u3nc_seen(cape, data, sub)
                 && (2 == _use(cape)) && (2 == _use(data)) && (2 == _use(sub)))
       && ret_i;

  u3nc_road();
  ret_i = _check("seen, stay over",
                 !u3nc_seen(cape, data, sub)
                 && (1 == _use(cape)) && (1 == _use(data)) && (1 == _use(sub)))
       && ret_i;

  u3nc_see(cape, data, sub);
  u3m_hate(1 << 18);
  {
    u3_noun cap = u3nc(c3y, c3n);
    u3_noun dat = u3nc(7, 0);
    u3_noun bus = u3nc(7, 8);

    ret_i = _check("seen, leap ends the stay",
                   !u3nc_seen(cape, data, sub)
                   && (1 == _use(cape)) && (1 == _use(data))
                   && (1 == _use(sub)))
         && ret_i;

    u3nc_see(cape, data, bus);
    ret_i = _check("seen, inner road", u3nc_seen(cape, data, bus))
         && ret_i;

    u3nc_see(cap, dat, bus);
    ret_i = _check("seen, inner road, its own sock",
                   !u3nc_seen(cap, dat, bus))
         && ret_i;

    u3z(cap); u3z(dat); u3z(bus);
  }
  u3m_love(u3_nul);

  ret_i = _check("seen, fall ends the stay",
                 !u3nc_seen(cape, data, sub)
                 && (1 == _use(cape)) && (1 == _use(data)) && (1 == _use(sub)))
       && ret_i;

  //  the home road frees a sock in a stay: the entry keeps it, so no
  //  other noun comes to its address
  //
  u3nc_see(cape, data, sub);
  u3z(cape); u3z(data);
  {
    u3_noun cap = u3nc(c3y, c3n);
    u3_noun dat = u3nc(7, 0);

    ret_i = _check("seen, sock freed in the stay",
                   (cap != cape) && (dat != data)
                   && (1 == _use(cape)) && (1 == _use(data))
                   && !u3nc_seen(cap, dat, sub))
         && ret_i;
    u3z(cap); u3z(dat);
  }
  u3nc_road();

  u3z(sub); u3z(oth);
  return ret_i;
}

/* _has_entry(): is there an entry program for [bus fol]?  RETAINS.
*/
static c3_t
_has_entry(u3_noun bus, u3_noun fol)
{
  return c3y == u3nc_entered(bus, fol);
}

/* _links: a walk over the programs of the road, first collecting them, then
**         counting the links to programs that aren't among them.
*/
typedef struct {
  u3p(u3h_root) pog_p;
  c3_t          chk_t;
  c3_w          bad_w;
} _links;

static void
_links_prog(_links* lin_u, u3_noun pog)
{
  u3nc_prog* pog_u = u3to(u3nc_prog, pog << u3a_vits);

  if ( !lin_u->chk_t ) {
    u3h_put(lin_u->pog_p, pog, u3_nul);
    return;
  }

  for ( c3_h i_h = 0; i_h < pog_u->dir_u.len_h; i_h++ ) {
    u3p(u3nc_prog) gop_p = pog_u->dir_u.dat_u[i_h].pog_p;

    if ( gop_p && (u3_none == u3h_git(lin_u->pog_p, gop_p >> u3a_vits)) ) {
      lin_u->bad_w++;
    }
  }
}

static void
_links_dir_cb(u3_noun kev, void* ptr_v)
{
  _links_prog(ptr_v, u3t(kev));
}

static void
_links_ent_cb(u3_noun kev, void* ptr_v)
{
  for ( u3_noun lis = u3t(kev); u3_nul != lis; lis = u3t(lis) ) {
    u3_noun pog = u3t(u3t(u3h(lis)));

    //  [sock fol program], or [sock fol program sot] (_nc_ent_pog())
    //
    _links_prog(ptr_v, ( c3y == u3du(pog) ) ? u3h(pog) : pog);
  }
}

/* _links_ok(): no program is linked to a program that is gone.
*/
static c3_t
_links_ok(void)
{
  _links lin_u = { u3h_new(), 0, 0 };

  u3h_walk_with(u3R->ska.dir_p, _links_dir_cb, &lin_u);
  u3h_walk_with(u3R->ska.ent_p, _links_ent_cb, &lin_u);
  lin_u.chk_t = 1;
  u3h_walk_with(u3R->ska.dir_p, _links_dir_cb, &lin_u);
  u3h_walk_with(u3R->ska.ent_p, _links_ent_cb, &lin_u);

  u3h_free(lin_u.pog_p);
  return !lin_u.bad_w;
}

/* _test_hot(): turn off and on the jets of the cores named nam_c: with each
**              change the programs of a function that calls them go, and
**              those of one that doesn't stay; no program is left linked to
**              a dropped one; what is compiled again agrees with u3n.  No
**              change changes nothing.  src_c: source of a gate calling
**              them, on sample sam.
*/
static c3_i
_test_hot(const c3_c* nam_c, const c3_c* src_c, u3_noun sam)
{
  u3_noun fol = u3nq(9, 2, 0, 1);
  u3_noun cor = _gate(src_c, sam);
  u3_noun oth = _gate("|=  n=@\n^-  @\n+(n)\n", 5);
  c3_i    ret_i = 1;

  for ( c3_w i_w = 0; i_w < 2; i_w++ ) {
    c3_w wyt_w;

    u3z(_run("hot, caller", _nock_nc, cor, fol));
    u3z(_run("hot, other ", _nock_nc, oth, fol));
    wyt_w = u3h_wyt(u3R->ska.dir_p);

    _set_flags(nam_c, ( 0 == i_w ) ? c3n : c3y, c3y);
    fprintf(stderr, "test hot: %" PRIc3_w " of %" PRIc3_w " direct programs "
                    "left\r\n", (c3_w)u3h_wyt(u3R->ska.dir_p), wyt_w);

    ret_i = _check("hot: caller dropped", !_has_entry(cor, fol)) && ret_i;
    ret_i = _check("hot: other kept", _has_entry(oth, fol)) && ret_i;
    ret_i = _check("hot: links", _links_ok()) && ret_i;
    ret_i = _test("hot", u3k(cor), u3k(fol), 1) && ret_i;
  }

  //  once the registrations made meanwhile are settled
  //
  u3d_hot();

  //  the core is compared as a noun: the library's outer core puts the
  //  inner one back at every poke, so a poke that changes nothing produces
  //  an equal core in new cells
  //
  {
    u3_noun old   = u3k(u3R->ska.cor);
    c3_w    wyt_w = u3h_wyt(u3R->ska.dir_p);

    u3d_hot();
    ret_i = _check("hot: no change", (c3y == u3r_sing(old, u3R->ska.cor))
                                  && (wyt_w == u3h_wyt(u3R->ska.dir_p))
                                  && _has_entry(cor, fol)) && ret_i;
    u3z(old);
  }

  u3z(cor); u3z(oth); u3z(fol);
  return ret_i;
}

/* _rings: a walk over the programs of the road, counting the call sites of
**         a formula that go through a ring.
*/
typedef struct {
  u3_noun fol;
  c3_w    num_w;
} _rings;

static void
_rings_prog(_rings* rin_u, u3_noun pog)
{
  u3nc_prog* pog_u = u3to(u3nc_prog, pog << u3a_vits);

  for ( c3_h i_h = 0; i_h < pog_u->dir_u.len_h; i_h++ ) {
    u3nc_dire* dir_u = &(pog_u->dir_u.dat_u[i_h]);

    if (  (u3_nul != dir_u->ring)
       && (c3y == u3r_sing(rin_u->fol, u3t(dir_u->bell))) )
    {
      rin_u->num_w++;
    }
  }
}

static void
_rings_dir_cb(u3_noun kev, void* ptr_v)
{
  _rings_prog(ptr_v, u3t(kev));
}

static void
_rings_ent_cb(u3_noun kev, void* ptr_v)
{
  for ( u3_noun lis = u3t(kev); u3_nul != lis; lis = u3t(lis) ) {
    u3_noun pog = u3t(u3t(u3h(lis)));

    _rings_prog(ptr_v, ( c3y == u3du(pog) ) ? u3h(pog) : pog);
  }
}

static c3_w
_rings_of(u3_noun fol)
{
  _rings rin_u = { fol, 0 };

  u3h_walk_with(u3R->ska.dir_p, _rings_dir_cb, &rin_u);
  u3h_walk_with(u3R->ska.ent_p, _rings_ent_cb, &rin_u);

  return rin_u.num_w;
}

/* _sand_work(): on an inner road, whether its allocations are where
**               they should be: with a sand zone (the tail of [arg]) a cell
**               and a small atom are in the zone and senior to the
**               road, and an atom of u3a_sand_big words or more is
**               counted; without one everything is counted.  In either
**               case the home road has no zone.  If the head of [arg] is
**               yes, the same again on a road within this one.
*/
static u3_noun _sand_work(u3_noun arg);

/* _sand_inner(): _sand_work() for u3m_soft_run().
*/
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
_sand_run(c3_t zon_t)
{
  u3_noun pro  = u3m_soft(0, _sand_work,
                          u3nc(c3y, zon_t ? c3y : c3n));
  c3_t    ok_t = ( 0 == u3h(pro) ) && ( c3y == u3t(pro) );

  u3z(pro);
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

  ret_i = _check("sand: none on the home road",
                 (&(u3H->rod_u) == u3R)
                 && !(u3R->how.fag_w & u3a_flag_zone)
                 && (c3n == u3a_is_senior(u3R, cel))
                 && !u3a_in_sand(u3R, cel)
                 && (1 == u3a_use(cel))) && ret_i;
  u3z(cel);

  //  as configured: a zone unless the leak check is on or the size is 0
  //
  ret_i = _check("sand: inner roads as configured",
                 _sand_run(san_w && !(wag_h & u3o_debug_ram))) && ret_i;

  u3C.san_w  = u3o_sand_default;
  u3C.wag_h &= ~(c3_h)(u3o_debug_ram | u3o_leak_crash);
  ret_i = _check("sand: a zone on inner roads", _sand_run(1)) && ret_i;

  u3C.wag_h |= u3o_debug_ram;
  ret_i = _check("sand: none under the leak check", _sand_run(0)) && ret_i;

  u3C.wag_h &= ~(c3_h)u3o_debug_ram;
  u3C.san_w  = 0;
  ret_i = _check("sand: none with a size of 0", _sand_run(0)) && ret_i;

  u3C.san_w = san_w;
  u3C.wag_h = wag_h;

  ret_i = _check("sand: none on the home road after",
                 !(u3H->rod_u.how.fag_w & u3a_flag_zone)) && ret_i;
  return ret_i;
}

/* _test_alias(): fetches that gain nothing (_nc_alias()): a part taken
**                from a cell and read after something that would have
**                freed it, had the cell alone held it.  The nouns are made
**                by jets inside the run, and each case runs once without a
**                sand zone, so that they are counted nouns of the road it
**                runs on, which unifying equality releases and frees, and
**                once with the zone as it is set.  An equal copy is made
**                before the owner, which is then the one that loses its
**                parts.  After the equality a list is made that takes the
**                cells it freed, and only then is the part read: in the
**                cases with a copy made first, with a call, with a jet and
**                with a part of the other operand, a part that crossed
**                the equality uncounted comes back as another noun.
*/
static c3_i
_test_alias(void)
{
  static const struct {
    const c3_c* nam_c;
    const c3_c* src_c;
  } cas_u[] = {
    //  the owner is compared with an equal copy, directly: the copy made
    //  after it, and before it
    //
    { "alias, equality",
      "|=  n=@\n"
      "^-  *\n"
      "=/  a  (gulf 1 n)\n"
      "=/  b  (gulf 1 n)\n"
      "?~  a  0\n"
      "=/  p  t.a\n"
      "?.  =(a b)  [1 a]\n"
      "=/  c  (gulf 100 300)\n"
      "?~  p  [2 a c]\n"
      "[i.p a c]\n" },
    { "alias, equality, copy first",
      "|=  n=@\n"
      "^-  *\n"
      "=/  b  (gulf 1 n)\n"
      "=/  a  (gulf 1 n)\n"
      "?~  a  0\n"
      "=/  p  t.a\n"
      "?.  =(a b)  [1 a]\n"
      "=/  c  (gulf 100 300)\n"
      "?~  p  [2 a c]\n"
      "[i.p a c]\n" },
    //  by a gate that is called
    //
    { "alias, equality in a call",
      "|=  n=@\n"
      "^-  *\n"
      "=/  eq  |=  [k=@ x=* y=*]\n"
      "        ^-  ?\n"
      "        ?:  =(0 k)  =(x y)\n"
      "        $(k (dec k))\n"
      "=/  b  (gulf 1 n)\n"
      "=/  a  (gulf 1 n)\n"
      "?~  a  0\n"
      "=/  p  t.a\n"
      "?.  (eq 2 a b)  [1 a]\n"
      "=/  c  (gulf 100 300)\n"
      "?~  p  [2 a c]\n"
      "[i.p a c]\n" },
    //  by a jet that compares: a member of a set, a key of a map
    //
    { "alias, equality in +has:in",
      "|=  n=@\n"
      "^-  *\n"
      "=/  b  (gulf 1 n)\n"
      "=/  s  (~(put in *(set (list @))) b)\n"
      "=/  a  (gulf 1 n)\n"
      "?~  a  0\n"
      "=/  p  t.a\n"
      "?.  (~(has in s) a)  [1 a]\n"
      "=/  c  (gulf 100 300)\n"
      "?~  p  [2 a c]\n"
      "[i.p a c]\n" },
    { "alias, equality in +get:by",
      "|=  n=@\n"
      "^-  *\n"
      "=/  m  (~(put by *(map (list @) @)) (gulf 1 n) 7)\n"
      "=/  a  (gulf 1 n)\n"
      "?~  a  0\n"
      "=/  p  t.a\n"
      "=/  g  (~(get by m) a)\n"
      "=/  c  (gulf 100 300)\n"
      "?~  p  [2 a c g]\n"
      "[i.p a c g]\n" },
    //  two parts compared with each other, and read after
    //
    { "alias, operands",
      "|=  n=@\n"
      "^-  *\n"
      "=/  a  (turn (gulf 1 2) |=(k=@ (gulf 1 n)))\n"
      "?~  a  0\n"
      "?~  t.a  0\n"
      "=/  p  i.a\n"
      "=/  q  i.t.a\n"
      "?.  =(p q)  [1 a]\n"
      "?~  p  [2 a]\n"
      "?~  q  [3 a]\n"
      "[i.p t.q a]\n" },
    //  a part of an operand that lives on, taken before the equality
    //  that replaces the parts of one operand by those of the other: of
    //  the first operand, and of the second
    //
    { "alias, part of an operand",
      "|=  n=@\n"
      "^-  *\n"
      "=/  a  (turn (gulf 1 2) |=(k=@ (gulf 1 n)))\n"
      "?~  a  0\n"
      "?~  t.a  0\n"
      "=/  p  i.a\n"
      "?~  p  0\n"
      "=/  pt  t.p\n"
      "?.  =(p i.t.a)  [1 p a]\n"
      "=/  c  (gulf 100 300)\n"
      "?~  pt  [2 p c]\n"
      "[i.pt p c]\n" },
    { "alias, part of the other operand",
      "|=  n=@\n"
      "^-  *\n"
      "=/  a  (turn (gulf 1 2) |=(k=@ (gulf 1 n)))\n"
      "?~  a  0\n"
      "?~  t.a  0\n"
      "=/  q  i.t.a\n"
      "?~  q  0\n"
      "=/  qt  t.q\n"
      "?.  =(i.a q)  [1 q a]\n"
      "=/  c  (gulf 100 300)\n"
      "?~  qt  [2 q c]\n"
      "[i.qt q c]\n" },
    //  an alias across a branch: the owner dies on one edge, and the
    //  alias is returned, consed, or dropped on the others
    //
    { "alias, branch",
      "|=  n=@\n"
      "^-  *\n"
      "=/  a  (gulf 1 n)\n"
      "?~  a  0\n"
      "=/  p  t.a\n"
      "?:  =(0 (mod n 2))\n"
      "  p\n"
      "[p a]\n" },
    { "alias, branches in a loop",
      "|=  n=@\n"
      "^-  *\n"
      "=/  a  (turn (gulf 1 n) |=(k=@ [[k +(k)] (gulf 1 k)]))\n"
      "=/  acc=(list *)  ~\n"
      "|-  ^-  (list *)\n"
      "?~  a  acc\n"
      "=/  p  -.i.a\n"
      "?:  =(-.p 2)\n"
      "  $(a t.a, acc [1 acc])\n"
      "?:  =(+.p 4)\n"
      "  $(a t.a, acc [i.a acc])\n"
      "?:  =(-.p 5)\n"
      "  $(a t.a, acc [+.i.a acc])\n"
      "$(a t.a, acc [p acc])\n" },
    { "alias, owner dies on an edge",
      "|=  n=@\n"
      "^-  *\n"
      "=/  a  (turn (gulf 1 n) |=(k=@ [[k +(k)] (gulf 1 k)]))\n"
      "=/  acc=(list *)  ~\n"
      "|-  ^-  (list *)\n"
      "?~  a  acc\n"
      "=/  p  -.i.a\n"
      "=/  q  +.i.a\n"
      "?:  =(0 (mod -.p 3))\n"
      "  $(a t.a, acc [p acc])\n"
      "?:  =(1 (mod -.p 3))\n"
      "  $(a t.a, acc [q i.a acc])\n"
      "?~  q  $(a t.a)\n"
      "$(a t.a, acc [i.q +.p acc])\n" },
    //  aliases of parts of aliases, tested and added up
    //
    { "alias, chains",
      "|=  n=@\n"
      "^-  @\n"
      "=/  l  (turn (gulf 1 n) |=(a=@ [[a +(a)] [a a] a]))\n"
      "=/  acc  0\n"
      "|-  ^-  @\n"
      "?~  l  acc\n"
      "?:  =(-<.i.l 3)  $(l t.l, acc (add acc ->.i.l))\n"
      "?:  =(+>.i.l 4)  $(l t.l, acc (add acc +<-.i.l))\n"
      "$(l t.l, acc +(acc))\n" },
    //  cells taken apart and consed again, beside aliases
    //
    { "alias, cons again",
      "|=  n=@\n"
      "^-  *\n"
      "=/  l  (gulf 1 n)\n"
      "=/  m  (turn l |=(a=@ [a +(a) (add a 2)]))\n"
      ":+  |-  ^-  (list *)\n"
      "    ?~  m  ~\n"
      "    [[+>.i.m +<.i.m -.i.m] $(m t.m)]\n"
      "  =|  out=(list @)\n"
      "  |-  ^-  (list @)\n"
      "  ?~  l  out\n"
      "  $(l t.l, out [i.l out])\n"
      "=/  k  (turn (gulf 1 n) |=(a=@ [a a]))\n"
      "|-  ^-  (list *)\n"
      "?~  k  ~\n"
      "?:  =(-.i.k 3)  [i.k $(k t.k)]\n"
      "[[+.i.k -.i.k] $(k t.k)]\n" },
    //  indirect atoms: a part that is one, compared, added to and kept
    //
    { "alias, indirect atoms",
      "|=  n=@\n"
      "^-  *\n"
      "=/  l  (turn (gulf 1 n) |=(a=@ [(bex (add 70 a)) (bex (add 71 a))]))\n"
      "=/  acc=@  0\n"
      "=/  out=(list @)  ~\n"
      "|-  ^-  *\n"
      "?~  l  [acc out]\n"
      "?:  =(-.i.l +.i.l)  $(l t.l)\n"
      "?:  =(0 (mod n 2))\n"
      "  $(l t.l, acc (add acc -.i.l), out [+.i.l out])\n"
      "$(l t.l, acc +(acc), out [-.i.l out])\n" },
  };
  c3_w san_w = u3C.san_w;
  c3_i ret_i = 1;
  c3_w i_w, k_w;

  for ( i_w = 0; ret_i && (i_w < (sizeof(cas_u) / sizeof(cas_u[0]))); i_w++ ) {
    for ( k_w = 0; ret_i && (k_w < 2); k_w++ ) {
      u3_noun cor = _gate(cas_u[i_w].src_c, 6 + k_w);

      u3C.san_w = k_w ? san_w : 0;
      ret_i = _test(cas_u[i_w].nam_c, cor, u3nq(9, 2, 0, 1), 1);
    }
  }

  u3C.san_w = san_w;
  return ret_i;
}

/* _part_work(): on an inner road with a sand zone, two cells of the zone
**               that hold counted nouns of the road: one made around an
**               atom of u3a_sand_big words, and one filled with a cell
**               after the zone ran out.  Each is the subject of a formula
**               that gives it up for the part and produces the part, and
**               of one that tests the part and releases it.  We hold the
**               cells too, so a run may not change the count of the part:
**               0, or a bit for each run that did or gave something else
**               (bits 0 and 1, the atom produced and released; 2 and 3,
**               the cell); 16, the nouns are not where they should be.  A
**               first run of each formula is not looked at: it compiles,
**               and the stay in the road remembers parts of the subject
**               (nc_seen).  If [arg] is yes, all of it on a road within
**               this one, whose heap and zone grow the other way.
*/
static u3_noun _part_work(u3_noun arg);

static u3_noun
_part_inner(u3_noun aga, u3_noun agb)
{
  return _part_work(c3n);
}

static u3_noun
_part_work(u3_noun arg)
{
  u3_noun  big, one, two, cel;
  u3_noun* hed;
  u3_noun* tel;
  c3_w     bad_w = 0;
  c3_w     i_w, j_w, k_w;

  if ( c3y == arg ) {
    u3_noun pro = u3m_soft_run(u3_nul, _part_inner, 0, 0);

    bad_w = ( 0 == u3h(pro) ) ? u3t(pro) : 16;
    u3z(pro);
    return bad_w;
  }

  big = u3qc_bex(u3a_word_bits * (u3a_sand_big + 8));
  one = u3nc(big, 0);
  two = u3i_defcons(&hed, &tel);

  *hed = *tel = 0;
  do {
    cel = u3nc(0, 0);
  }
  while ( u3a_in_sand(u3R, cel) );
  *tel = cel;

  if (  !u3a_in_sand(u3R, one) || !u3a_in_sand(u3R, two)
     || (1 != u3a_use(big)) || (1 != u3a_use(cel)) )
  {
    return 16;
  }

  for ( i_w = 0; i_w < 2; i_w++ ) {
    u3_noun sub = i_w ? two : one;
    u3_noun par = i_w ? cel : big;

    for ( j_w = 0; j_w < 2; j_w++ ) {
      u3_noun fol = j_w ? u3nq(6, u3nt(3, 0, 2 + i_w), u3nc(1, 0), u3nc(1, 1))
                        : u3nc(0, 2 + i_w);
      u3_noun pro;
      c3_w    use_w;

      //  a reference of ours for each run, never given back: a part
      //  that is released once too often is still there to be counted
      //
      for ( k_w = 0; k_w < 2; k_w++ ) {
        u3k(par);
        use_w = u3a_use(par);
        pro   = u3nc_nock_on(u3k(sub), u3k(fol));

        if ( k_w ) {
          bad_w |= ( pro != (j_w ? (i_w ? 0 : 1) : par) ) << (2 * i_w + j_w);
        }
        u3z(pro);
      }
      bad_w |= ( use_w != u3a_use(par) ) << (2 * i_w + j_w);
      u3z(fol);
    }
  }

  //  the road ends here, with all that is on it
  //
  return bad_w;
}

/* _test_part(): a fetch that gives up a cell of the sand zone counts the
**               part by where the part is (_part_work()): in the bytecode
**               and, where there is any, in machine code.
*/
static c3_i
_test_part(void)
{
  c3_w san_w = u3C.san_w;
  c3_h wag_h = u3C.wag_h;
  c3_i ret_i = 1;
  c3_w i_w, k_w;

  u3C.san_w  = 1;
  u3C.wag_h &= ~(c3_h)(u3o_debug_ram | u3o_leak_crash);

  for ( i_w = 0; i_w < 2; i_w++ ) {
#if defined(U3NC_JIT) && !defined(U3NC_SWEEP)
    c3_t jit_t = u3nc_Jit, emi_t = u3nc_Emit;

    u3nc_Jit  = i_w;
    u3nc_Emit = 1;
#else
    if ( i_w ) {
      break;
    }
#endif
    for ( k_w = 0; k_w < 2; k_w++ ) {
      static const c3_c* nam_c[2][2] = {
        { "part of a sand cell, bytecode",
          "part of a sand cell, bytecode, a road within" },
        { "part of a sand cell, machine code",
          "part of a sand cell, machine code, a road within" }
      };
      u3_noun pro = u3m_soft(0, _part_work, k_w ? c3y : c3n);

      ret_i = _check(nam_c[i_w][k_w],
                     (0 == u3h(pro)) && (0 == u3t(pro))) && ret_i;
      u3z(pro);
    }
#if defined(U3NC_JIT) && !defined(U3NC_SWEEP)
    u3nc_Jit  = jit_t;
    u3nc_Emit = emi_t;
#endif
  }

  u3C.san_w = san_w;
  u3C.wag_h = wag_h;
  return ret_i;
}

#ifdef U3NC_JIT
/* _test_life(): the arena of machine functions (the emitter) is not grown
**               by computations that bail, each on programs of its own,
**               nor by programs that are compiled, run and dropped: what
**               is in use, where its top is, and the records of native
**               code are the same after the last as after the middle one.
*/
static c3_i
_test_life(void)
{
  u3_noun fol = u3nq(9, 2, 0, 1);
  c3_d    use_d[2], top_d[2], sid_d[2], pek_d, evi_d;
  c3_t    sel_t = u3nc_Self;
  c3_h    hot_h = u3nc_Hot;
  c3_i    ret_i = 1;
  c3_t    all_t = 1;
  c3_w    i_w;

  if ( !u3nc_Jit ) {
    u3z(fol);
    return 1;
  }

  //  every program lowered when it starts; and the SKA core in u3n, lest
  //  its own programs, compiled as it goes, be lowered and dropped too
  //
  u3nc_Hot  = 1;
  u3nc_Self = 0;

  for ( i_w = 0; i_w < 40; i_w++ ) {
    c3_c    src_c[256];
    u3_noun gat, gon;

    snprintf(src_c, sizeof(src_c),
             "|=  a=@\n=/  b=@  %u\n|-  ^-  @\n?:  =(0 a)  !!\n"
             "$(a (dec a), b (add b %u))\n",
             (c3_h)(100 + i_w), (c3_h)(7 + i_w));
    gat = _gate(src_c, 20);
    gon = u3m_soft(0, _nock_nc, u3nc(gat, u3k(fol)));
    all_t = all_t && (0 != u3h(gon));
    u3z(gon);

    if ( 19 == i_w ) {
      u3nc_emit_usage(&use_d[0], &top_d[0], &pek_d, &evi_d, &sid_d[0]);
    }
  }
  u3nc_emit_usage(&use_d[1], &top_d[1], &pek_d, &evi_d, &sid_d[1]);

  fprintf(stderr, "life: 40 bails: arena in use %" PRIu64 " then %" PRIu64
                  ", top %" PRIu64 " then %" PRIu64 ", peak %" PRIu64
                  ", records %" PRIu64 " then %" PRIu64 "\r\n",
          use_d[0], use_d[1], top_d[0], top_d[1], pek_d, sid_d[0], sid_d[1]);
  ret_i = _check("life: every one bailed", all_t) && ret_i;
  ret_i = _check("life: bails don't grow the arena",
                 (use_d[0] == use_d[1]) && (top_d[0] == top_d[1])
                 && (sid_d[0] == sid_d[1])) && ret_i;

  all_t = 1;
  for ( i_w = 0; i_w < 20; i_w++ ) {
    u3_noun gat = _gate("|=  a=@\n^-  @\n"
                        "=/  f  |=(b=@ (mul b +(b)))\n"
                        "(roll (turn (gulf 1 a) f) add)\n", 30 + i_w);
    u3_noun one = u3m_soft(0, _nock_nc, u3nc(u3k(gat), u3k(fol)));
    u3_noun two = u3m_soft(0, _nock_nc, u3nc(u3k(gat), u3k(fol)));
    u3_noun ref = u3m_soft(0, _nock_n,  u3nc(gat, u3k(fol)));

    all_t = all_t && (0 == u3h(ref)) && (c3y == u3r_sing(one, ref))
                  && (c3y == u3r_sing(two, ref));
    u3z(one); u3z(two); u3z(ref);

    if ( 0 == i_w ) {
      u3nc_emit_usage(&use_d[0], &top_d[0], &pek_d, &evi_d, &sid_d[0]);
    }
    u3nc_reclaim();
    u3nc_emit_usage(&use_d[1], &top_d[1], &pek_d, &evi_d, &sid_d[1]);
    all_t = all_t && !use_d[1] && !top_d[1] && !sid_d[1];
  }

  fprintf(stderr, "life: 20 times compiled, run and dropped: arena in use "
                  "%" PRIu64 " before a drop, %" PRIu64 " after, top %"
                  PRIu64 ", records %" PRIu64 "\r\n",
          use_d[0], use_d[1], top_d[1], sid_d[1]);
  ret_i = _check("life: dropped programs leave nothing in the arena",
                 all_t && use_d[0]) && ret_i;

  //  a full arena: the same computation with room for a third of its
  //  code: what doesn't fit runs as bytecode, the arena is emptied when
  //  no machine function is running, and the products are the same
  //
  {
    u3_noun gat = _gate("|=  n=@\n^-  @t\n(scot %ud n)\n", 123456);
    u3_noun ref = u3m_soft(0, _nock_n, u3nc(u3k(gat), u3k(fol)));
    c3_d    was_d, evi_d[2];
    u3_noun one;

    u3z(u3m_soft(0, _nock_nc, u3nc(u3k(gat), u3k(fol))));
    u3z(u3m_soft(0, _nock_nc, u3nc(u3k(gat), u3k(fol))));
    u3nc_emit_usage(&was_d, &top_d[0], &pek_d, &evi_d[0], &sid_d[0]);
    u3nc_reclaim();

    u3nc_emit_limit(was_d / 3);
    all_t = (0 == u3h(ref));
    for ( i_w = 0; i_w < 4; i_w++ ) {
      one   = u3m_soft(0, _nock_nc, u3nc(u3k(gat), u3k(fol)));
      all_t = all_t && (c3y == u3r_sing(one, ref));
      u3z(one);
    }
    u3nc_emit_usage(&use_d[1], &top_d[1], &pek_d, &evi_d[1], &sid_d[1]);
    u3nc_emit_limit(0);
    u3nc_reclaim();

    fprintf(stderr, "life: room for %" PRIu64 " of %" PRIu64 " bytes of "
                    "code: %" PRIu64 " in use, %" PRIu64 " evictions\r\n",
            was_d / 3, was_d, use_d[1], evi_d[1] - evi_d[0]);
    ret_i = _check("life: a full arena: same products", all_t) && ret_i;
    ret_i = _check("life: a full arena: evicted, and within its room",
                   (evi_d[1] > evi_d[0]) && (top_d[1] <= (was_d / 3)))
            && ret_i;
    u3z(gat); u3z(ref);
  }

  //  a change of the arena abandoned half made, as a signal that came
  //  in the middle of one would leave it: nothing in the arena is
  //  trusted, the code is evicted before any of it runs, and the
  //  programs are lowered again; and the same with the programs dropped
  //  in between, whose pieces are then not freed one by one, and are
  //  gone all the same
  //
  {
    c3_d evi_d[2], was_d = 0;
    c3_t sam_t = 1;

    for ( i_w = 0; i_w < 2; i_w++ ) {
      u3_noun gat = _gate("|=  a=@\n^-  @\n"
                          "=/  f  |=(b=@ (mul b +(b)))\n"
                          "(roll (turn (gulf 1 a) f) add)\n", 60 + i_w);
      u3_noun ref = u3m_soft(0, _nock_n,  u3nc(u3k(gat), u3k(fol)));
      u3_noun one, two;

      u3z(u3m_soft(0, _nock_nc, u3nc(u3k(gat), u3k(fol))));
      one = u3m_soft(0, _nock_nc, u3nc(u3k(gat), u3k(fol)));
      u3nc_emit_usage(&use_d[0], &top_d[0], &pek_d, &evi_d[0], &sid_d[0]);

      u3nc_emit_break();
      if ( i_w ) {
        u3nc_reclaim();
      }
      two = u3m_soft(0, _nock_nc, u3nc(gat, u3k(fol)));
      u3nc_emit_usage(&use_d[1], &top_d[1], &pek_d, &evi_d[1], &sid_d[1]);

      //  the programs stayed: their code is there again; they were
      //  dropped: the new ones were lowered where they were compiled,
      //  and nothing is left of that or of the pieces before
      //
      sam_t = sam_t && (0 == u3h(ref)) && (c3y == u3r_sing(one, ref))
                    && (c3y == u3r_sing(two, ref))
                    && (evi_d[1] == (evi_d[0] + 1)) && use_d[0]
                    && (use_d[1] == (i_w ? 0 : use_d[0]))
                    && (top_d[1] == use_d[1]);
      was_d = use_d[0];
      u3z(ref); u3z(one); u3z(two);
      u3nc_reclaim();
    }
    u3nc_emit_usage(&use_d[1], &top_d[1], &pek_d, &evi_d[1], &sid_d[1]);
    fprintf(stderr, "life: a change abandoned, twice: evicted once each "
                    "time, %" PRIu64 " bytes of code in use before, %"
                    PRIu64 " at the end\r\n", was_d, use_d[1]);
    ret_i = _check("life: an abandoned change: evicted, same products, "
                   "nothing left over", sam_t && !use_d[1] && !top_d[1])
            && ret_i;
  }

  u3nc_Hot  = hot_h;
  u3nc_Self = sel_t;
  u3z(fol);
  return ret_i;
}
#endif

#ifdef U3NC_JIT
/* _gone_run(): a computation in u3n and twice in u3nc: whether the
**              three agree.  A parse, of many programs, or a small one.
*/
static c3_t
_gone_run(c3_t big_t, c3_w sam_w)
{
  u3_noun fol = u3nq(9, 2, 0, 1);
  u3_noun gat = big_t
              ? _gate("|=  a=@t\n^-  hoon\n(ream a)\n",
                      u3v_wish("'=+  a=1  ?:  =(a 2)  [a a]  (add a 3)'"))
              : _gate("|=  a=@\n^-  @\n"
                      "=/  f  |=(b=@ (mul b +(b)))\n"
                      "(roll (turn (gulf 1 a) f) add)\n", sam_w);
  u3_noun ref = u3m_soft(0, _nock_n,  u3nc(u3k(gat), u3k(fol)));
  u3_noun one = u3m_soft(0, _nock_nc, u3nc(u3k(gat), u3k(fol)));
  u3_noun two = u3m_soft(0, _nock_nc, u3nc(gat, fol));
  c3_t    sam_t = (0 == u3h(ref)) && (c3y == u3r_sing(one, ref))
                                  && (c3y == u3r_sing(two, ref));

  u3z(ref); u3z(one); u3z(two);
  return sam_t;
}

/* _test_gone(): the events that take every program at once, or make the
**               records of native code stale, leave no machine code and
**               no record (the emitter), and what runs next runs, as
**               machine code again: the records wiped under programs
**               that stay, as when an image is restored, with a parse
**               to run on them (0); the loom compacted (1); the loom
**               melded (2): those from fro_w and below til_w.  No noun
**               is held across them: they move.
*/
static c3_i
_test_gone(c3_w fro_w, c3_w til_w)
{
  static const c3_c* nam_c[3] = { "wiped", "packed", "melded" };
  c3_t  sel_t = u3nc_Self;
  c3_h  hot_h = u3nc_Hot;
  c3_i  ret_i = 1;
  c3_w  i_w;

  if ( !u3nc_Jit ) {
    return 1;
  }
  u3nc_Hot  = 1;
  u3nc_Self = 0;

  for ( i_w = fro_w; i_w < til_w; i_w++ ) {
    c3_d use_d[3], top_d[3], sid_d[3], pek_d, evi_d;
    c3_c lab_c[64];
    c3_t sam_t = _gone_run(0 == i_w, 40 + i_w);

    u3nc_emit_usage(&use_d[0], &top_d[0], &pek_d, &evi_d, &sid_d[0]);
    switch ( i_w ) {
      case 0: u3nc_wipe();              break;
      case 1: (void)u3m_pack();         break;
      case 2: (void)u3_meld_all(0, 0);  break;
    }
    u3nc_emit_usage(&use_d[1], &top_d[1], &pek_d, &evi_d, &sid_d[1]);
    sam_t = _gone_run(0 == i_w, 40 + i_w) && sam_t;
    u3nc_emit_usage(&use_d[2], &top_d[2], &pek_d, &evi_d, &sid_d[2]);

    fprintf(stderr, "gone: %s: arena in use %" PRIu64 " (records %" PRIu64
                    "), then %" PRIu64 " (top %" PRIu64 ", records %" PRIu64
                    "), then %" PRIu64 " (records %" PRIu64 ")\r\n",
            nam_c[i_w], use_d[0], sid_d[0], use_d[1], top_d[1], sid_d[1],
            use_d[2], sid_d[2]);
    snprintf(lab_c, sizeof(lab_c), "gone, %s: no code is left", nam_c[i_w]);
    ret_i = _check(lab_c, use_d[0] && !use_d[1] && !top_d[1] && !sid_d[1])
            && ret_i;
    snprintf(lab_c, sizeof(lab_c), "gone, %s: same products, as machine "
                                   "code again", nam_c[i_w]);
    ret_i = _check(lab_c, sam_t && use_d[2] && sid_d[2]) && ret_i;
  }

  u3nc_Hot  = hot_h;
  u3nc_Self = sel_t;
  return ret_i;
}
#endif

#ifdef U3NC_JIT
/* _scry_n(), _scry_nc(): .*(bus fol) under a namespace that answers
**                        every request with 42, in u3n and in u3nc: the
**                        toon of the run.
*/
static u3_noun
_scry_n(u3_noun bus_fol)
{
  u3_noun bus, fol;

  u3x_cell(bus_fol, &bus, &fol);
  u3k(bus); u3k(fol); u3z(bus_fol);
  return u3m_soft_run(u3v_wish("|=(* [~ ~ 42])"), u3n_nock_on, bus, fol);
}

static u3_noun
_scry_nc(u3_noun bus_fol)
{
  u3_noun bus, fol;

  u3x_cell(bus_fol, &bus, &fol);
  u3k(bus); u3k(fol); u3z(bus_fol);
  return u3m_soft_run(u3v_wish("|=(* [~ ~ 42])"), u3nc_nock_on, bus, fol);
}

/* _test_fams(): every op family the emitter lowers, run as machine code
**               and checked against u3n: gates chosen to reach them all,
**               the rare ones too, with the code counting what it runs.
*/
static c3_i
_test_fams(void)
{
  static const struct {
    const c3_c* nam_c;
    const c3_c* src_c;
    const c3_c* sam_c;
  } cas_u[] = {
    { "fams, ackermann",
      "|=  s=@\n=/  m=@  2\n=/  n=@  s\n|-  ^-  @\n?:  =(0 m)  +(n)\n"
      "?:  =(0 n)  $(m (dec m), n 1)\n$(m (dec m), n $(n (dec n)))\n",
      "3" },
    { "fams, fork",
      "|=  [a=@ n=@]\n^-  @\n=/  acc  0\n|-  ^-  @\n?:  =(0 n)  acc\n"
      "=/  y  (add a n)\n"
      "=/  p  ?:(=(y (add a 3)) [(add y 1) 1] [2 (add y 2)])\n"
      "?:  =(0 (mod n 2))\n  $(n (dec n), acc (add acc -.p))\n"
      "$(n (dec n), acc (add acc +.p))\n",
      "['an atom long enough to be indirect, yes' 5]" },
    { "fams, mean",
      "|=  a=@\n=/  foo\n  |=  b=@\n  ~>  %mean.|.(leaf+(scow %ud b))\n"
      "  (dec b)\n~>  %ska\n(foo a)\n",
      "5" },
    { "fams, mule",
      "|=  a=@\n[(mule |.((dec a))) (mole |.((dec a)))]\n",
      "5" },
    { "fams, mule, crash",
      "|=  a=@\n[(mule |.((dec a))) (mole |.((dec a)))]\n",
      "0" },
    { "fams, memo",
      "|=  n=@\n^-  @\n~>  %memo./fams\n?:  =(0 n)  0\n+($(n (dec n)))\n",
      "50" },
    { "fams, memo call",
      "|=  n=@\n^-  @\n=/  f  |=(a=@ ?:((lth a 2) a (add a (dec a))))\n"
      "|-  ^-  @\n?:  =(0 n)  0\n(add ~+((f n)) $(n (dec n)))\n",
      "20" },
    { "fams, sew",
      "|=  n=@\n=/  buf=@  (bex (mul 8 n))\n=/  old=@  0\n=/  i=@  0\n"
      "|-  ^-  [@ @]\n?:  =(i n)  [old buf]\n"
      "$(i +(i), old buf, buf (sew 3 [i 1 (end 3 i)] buf))\n",
      "64" },
    { "fams, sew tail",
      "|=  n=@\n(sew 3 [8 1 0xff] (bex (mul 64 n)))\n",
      "1" },
    { "fams, hew",
      "|=([a=bite c=@ b=[@ @ @]] ((hew a c) b))",
      "[[3 0] 0x1234.5678 [1 2 1]]" },
    //  not the gate of _test_jets(), whose program a perfect +rig may
    //  have got already
    //
    { "fams, rig",
      "|=([b=bloq a=bite] (rig a b))",
      "[0 [3 2]]" },
    { "fams, nock",
      "|=  [a=@ f=*]\n^-  *\n=/  n=@  3\n=/  acc=*  a\n|-  ^-  *\n"
      "?:  =(0 n)  acc\n$(n (dec n), acc .*(acc f))\n",
      "[5 [4 0 1]]" },
    { "fams, bout",
      "|=  a=@\n^-  @\n~>  %bout\n(add a 1)\n",
      "5" },
    { "fams, slog",
      "|=  a=@\n^-  @\n~>  %slog.[0 leaf+\"fams\"]\n(add a 1)\n",
      "5" },
    { "fams, lose",
      "|=  a=@\n^-  @\n~>  %lose.a\n(add a 1)\n",
      "5" },
    { "fams, spot",
      "!:\n|=  a=@\n^-  @\n?:  =(a 1.000)  !!\n(add a 1)\n",
      "5" },
    { "fams, pair",
      "|=  n=@\n^-  @\n=<  -\n|-  ^-  [@ @]\n?:  =(0 n)  [0 1]\n"
      "=/  r  $(n (dec n))\n[+.r (add -.r +.r)]\n",
      "30" },
    { "fams, list",
      "|=  l=(list @)\n^-  (list @)\n?~  l  ~\n[(add i.l 1) $(l t.l)]\n",
      "(gulf 1 100)" },
    { "fams, scot",
      "|=  n=@\n^-  @t\n(scot %p n)\n",
      "123.456.789" },
    { "fams, scow",
      "|=  n=@\n^-  tape\n=/  i=@  0\n=/  out=tape  ~\n|-  ^-  tape\n"
      "?:  =(i 20)  out\n$(i +(i), out (weld (scow %ud (add n i)) out))\n",
      "123.456" },
    { "fams, turn",
      "|=  a=@\n^-  @\n=/  f  |=(b=@ (mul b +(b)))\n"
      "(roll (turn (gulf 1 a) f) add)\n",
      "40" },
    { "fams, big",
      "|=  a=@\n^-  [@ ? ?]\n=/  b  (add a 0xffff.ffff.ffff.ffff.ffff)\n"
      "[b =(b 0x1.0000.0000.0000.0000.0004) =(a 5)]\n",
      "5" },
    //  at the edges of the words of both looms: 31, 32 and 63 bits
    //
    { "fams, words",
      "|=  a=@\n^-  [@ @ @ ? ? ? @ @ @]\n"
      "=/  b  (add a 0x7fff.fffb)\n=/  c  (add a 0xffff.fffb)\n"
      "=/  d  (add a 0x7fff.ffff.ffff.fffb)\n"
      ":*  b  c  d\n    =(b 0x8000.0000)  =(c 0x1.0000.0000)\n"
      "    =(d 0x8000.0000.0000.0000)\n    (dec b)  (dec c)  (dec d)\n==\n",
      "5" },
    { "fams, words, loop",
      "|=  n=@\n^-  [@ @ @ @]\n"
      "=/  f\n  |=  a=@\n  =/  i=@  0\n  |-  ^-  @\n"
      "  ?:  =(i 8)\n"
      "    ?:  =(a 0x8000.0004)  1\n"
      "    ?:  =(a 0x1.0000.0004)  2\n"
      "    ?:  =(a 0x8000.0000.0000.0004)  3\n    a\n"
      "  $(i +(i), a +(a))\n"
      "[(f (sub 0x8000.0000 n)) (f (sub 0x1.0000.0000 n)) "
      "(f (sub 0x8000.0000.0000.0000 n)) (f n)]\n",
      "4" },
    { "fams, equal",
      "|=  [a=* b=* c=@]\n^-  @\n?:  =(a b)  ?:(=(c 7) 1 2)\n"
      "?^  a  ?:(=(-.a c) 3 4)\n5\n",
      "[[1 2 3] [1 2 3] 7]" },
    { "fams, cords",
      "|=  a=@t\n^-  @\n?+  a  0\n  %foo  1\n  %bar  2\n  %baz  3\n"
      "  %quux  4\n  %a-rather-long-cord  5\n  %another-rather-long-one  6\n"
      "  %xyzzy  7\n  %plugh  8\n==\n",
      "%another-rather-long-one" },
    { "fams, loobean",
      "|=  [a=@ b=@]\n^-  @\n=/  c=?  (gth a b)\n=/  d=?  (lth a 100)\n"
      "?:  &(c d)  (sub a b)\n?:  |(c d)  (add a b)\n0\n",
      "[7 3]" },
    { "fams, ream",
      "|=  a=@t\n^-  hoon\n(ream a)\n",
      "'=+  a=1  ?:  =(a 2)  [a a]  (add a 3)'" },
    { "fams, same arms",
      "|=  s=@\n^-  @\n=/  a=?  (lth s 1.000)\n?:(a s s)\n",
      "104" },
    { "fams, same arms, loop",
      "|=  s=@\n^-  @\n=/  i=@  0\n=/  acc=@  0\n|-  ^-  @\n"
      "?:  =(i 50)  acc\n=/  a=?  (lth i s)\n"
      "$(i +(i), acc (add acc ?:(a i i)))\n",
      "25" },
    { "fams, constant trap",
      "|=  s=@\n^-  @\n~_  leaf+\"fams\"\n(dec s)\n",
      "104" },
    { "fams, constant trap, loop",
      "|=  s=@\n^-  @\n=/  i=@  0\n=/  acc=@  0\n|-  ^-  @\n"
      "?:  =(i 50)  acc\n"
      "$(i +(i), acc (add acc ~_(leaf+\"fams\" (dec (add s i)))))\n",
      "104" },
    { "fams, hew, loop",
      "|=  [a=bite c=@ b=[@ @ @]]\n^-  *\n=/  i=@  0\n=/  acc=*  ~\n"
      "|-  ^-  *\n?:  =(i 20)  acc\n"
      "$(i +(i), acc [((hew a (add c i)) b) acc])\n",
      "[[3 0] 0x1234.5678 [1 2 1]]" },
    { "fams, rig, loop",
      "|=  [a=bite b=bloq]\n^-  @\n=/  i=@  0\n=/  acc=@  0\n|-  ^-  @\n"
      "?:  =(i 20)  acc\n$(i +(i), acc (add acc (rig a b)))\n",
      "[[3 2] 0]" },
    { "fams, sew tail, loop",
      "|=  n=@\n^-  @\n"
      "=/  f  |=(m=@ (sew 3 [8 1 0xff] (bex (mul 64 m))))\n"
      "=/  i=@  1\n=/  acc=@  0\n|-  ^-  @\n?:  =(i n)  acc\n"
      "$(i +(i), acc (mix acc (f i)))\n",
      "30" },
    { "fams, scot tail, loop",
      "|=  n=@\n^-  @\n=/  f  |=(m=@ ^-(@t (scot %p m)))\n"
      "=/  i=@  1\n=/  acc=@  0\n|-  ^-  @\n?:  =(i n)  acc\n"
      "$(i +(i), acc (mix acc (f (add 1.000.000 i))))\n",
      "30" },
    { "fams, bout, loop",
      "|=  a=@\n^-  @\n=/  i=@  0\n|-  ^-  @\n?:  =(i 3)  a\n"
      "$(i +(i), a ~>(%bout (add a i)))\n",
      "5" },
    //  the calls made tail calls: a cell linked, a trace kept, the
    //  indirect call; and a chain that leaves its first function
    //
    { "fams, loop under !:",
      "!:\n|=  n=@\n=/  a=@  0\n|-  ^-  @\n?:  =(0 n)  a\n"
      "$(n (dec n), a (add a n))\n",
      "50" },
    { "fams, nock in tail position",
      "|=  [a=@ f=*]\n^-  *\n?:  =(a 0)  a\n.*(a f)\n",
      "[5 [4 0 1]]" },
    { "fams, links of two functions",
      "|=  n=@\n^-  (list @)\n"
      "=<  (even n)\n"
      "|%\n"
      "++  even  |=(a=@ ^-((list @) ?:(=(0 a) ~ [a (odd (dec a))])))\n"
      "++  odd   |=(a=@ ^-((list @) ?:(=(0 a) ~ [(mul 2 a) (even (dec a))])))\n"
      "--\n",
      "40" },
    { "fams, switch",
      "|=  a=$%([%a p=@] [%b p=@] [%c p=@] [%d p=@] [%e p=@] [%f p=@]"
      " [%g p=@] [%h p=@])\n^-  @\n?-  a\n  [%a *]  1\n  [%b *]  2\n"
      "  [%c *]  3\n  [%d *]  4\n  [%e *]  (add 5 p.a)\n  [%f *]  6\n"
      "  [%g *]  7\n  [%h *]  8\n==\n",
      "[%e 5]" },
  };
  static const c3_c* fam_c[] = {
    "IMM", "IML", "MOV", "INC", "CON", "HED", "TAL",
    "CEL", "LOB", "EQU", "HSP", "HSE", "HDP", "HDE", "HTP", "HLP",
    "HMP", "HCP", "SPY", "NOK", "CAL", "CAF", "CAX", "CAP", "CAM", "CSM",
    "CLQ", "EQQ", "EQI", "EQL", "BRN", "BRZ", "HOP", "JMP", "JMF", "JMX",
    "JSP", "DON", "DRO", "CAC", "JMC", "LTI", "RTL", "RTS", "DOX", "HTE",
    "BOM", "HEA", "TAA", "LNK", "TRK", "JNK",
    //  made only where empty slots are zero
    //
#ifdef U3NC_ZERO
    "FGT"
#endif
  };
  u3_noun fol   = u3nq(9, 2, 0, 1);
  c3_h    hot_h = u3nc_Hot;
  c3_i    ret_i = 1;
  c3_w    i_w, mis_w = 0;

  if ( !u3nc_Jit ) {
    u3z(fol);
    return 1;
  }
  u3nc_Hot = 1;
  u3nc_emit_count(1);

  //  +rig not perfect: its calls are checked ones (CAC, JMC)
  //
  _set_flags("rig", c3y, c3n);

  for ( i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    ret_i = _test(cas_u[i_w].nam_c,
                  _gate(cas_u[i_w].src_c, u3v_wish(cas_u[i_w].sam_c)),
                  u3k(fol), 1) && ret_i;
  }

  //  .^ under a namespace
  //
  {
    u3_noun gat = _gate("|=  a=@\n^-  @\n=/  i=@  0\n|-  ^-  @\n"
                        "?:  =(i 50)  a\n"
                        "$(i +(i), a (add a .^(@ %x /fams)))\n", 5);
    u3_weak one = _run("u3n  scry  ", _scry_n, gat, fol);
    u3_weak two = _run("u3nc scry  ", _scry_nc, gat, fol);
    u3_weak tri = _run("u3nc scry  ", _scry_nc, gat, fol);

    ret_i = _check("fams, scry",
                   (u3_none != one) && (u3_none != two) && (u3_none != tri)
                   && (0 == u3h(one)) && (c3y == u3r_sing(one, two))
                   && (c3y == u3r_sing(one, tri))) && ret_i;
    _lose(one); _lose(two); _lose(tri);
    u3z(gat);
  }

  //  a formula that no analysis knows, because the namespace gives a
  //  part of it: its call stays an indirect one, in the middle of the
  //  gate (NOK) and in tail position (JNK)
  //
  {
    static const c3_c* src_c[2] = {
      "|=  a=@\n^-  *\n"
      "=/  f=*  [(sub .^(@ %x /fams) 38) 0 1]\n"
      "[.*(a f) a]\n",
      "|=  a=@\n^-  *\n"
      "=/  f=*  [(sub .^(@ %x /fams) 38) 0 1]\n"
      ".*(a f)\n"
    };

    for ( i_w = 0; i_w < 2; i_w++ ) {
      u3_noun gat = _gate(src_c[i_w], 5);
      u3_weak one = _run("u3n  nock  ", _scry_n, gat, fol);
      u3_weak two = _run("u3nc nock  ", _scry_nc, gat, fol);
      u3_weak tri = _run("u3nc nock  ", _scry_nc, gat, fol);
      u3_noun pro = ( 0 == i_w ) ? u3nt(0, 6, 5) : u3nc(0, 6);

      ret_i = _check(( 0 == i_w )
                     ? "fams, nock of a formula from the namespace"
                     : "fams, the same in tail position",
                     (u3_none != one) && (u3_none != two) && (u3_none != tri)
                     && (c3y == u3r_sing(pro, one))
                     && (c3y == u3r_sing(one, two))
                     && (c3y == u3r_sing(one, tri))) && ret_i;
      _lose(one); _lose(two); _lose(tri);
      u3z(pro); u3z(gat);
    }
  }

  //  a persistent memo, which u3n and u3nc share: u3nc first, on a
  //  sample neither has seen, so that it misses at every level
  //
  {
    u3_noun gat = _gate("|=  n=@\n^-  @\n~>  %memo./fams-keep\n"
                        "?:  =(0 n)  0\n+($(n (dec n)))\n", 300);

    _lose(_run("u3nc fresh ", _nock_nc, gat, fol));
    ret_i = _test("fams, memo, fresh", gat, u3k(fol), 1) && ret_i;
  }

  //  a crash, which u3n and u3nc must both report as one
  //
  {
    u3_noun gat = _gate("|=  a=@\n^-  @\n?:  =(a 5)  !!\n(add a 1)\n", 5);
    u3_noun one = u3m_soft(0, _nock_n,  u3nc(u3k(gat), u3k(fol)));
    u3_noun two = u3m_soft(0, _nock_nc, u3nc(u3k(gat), u3k(fol)));
    u3_noun tri = u3m_soft(0, _nock_nc, u3nc(gat, u3k(fol)));

    ret_i = _check("fams, crash",
                   (c3__exit == u3h(one)) && (c3__exit == u3h(two))
                   && (c3__exit == u3h(tri))) && ret_i;
    u3z(one); u3z(two); u3z(tri);
  }

  fprintf(stderr, "fams:");
  for ( i_w = 0; i_w < (sizeof(fam_c) / sizeof(fam_c[0])); i_w++ ) {
    c3_d ran_d = u3nc_emit_ran(fam_c[i_w]);

    fprintf(stderr, " %s %" PRIu64, fam_c[i_w], ran_d);
    if ( !ran_d ) {
      mis_w++;
    }
  }
  fprintf(stderr, "\r\n");
  ret_i = _check("fams: every family the emitter lowers ran as machine code",
                 0 == mis_w) && ret_i;

  _set_flags("rig", c3y, c3y);
  u3nc_emit_count(0);
  u3nc_Hot = hot_h;
  u3z(fol);
  return ret_i;
}

/* _test_home(): machine code (the emitter) with the home road as the
**               running road: programs compiled, lowered and run there,
**               where the road's own nouns are the persistent ones,
**               checked against u3n on the same road, and then the home
**               road's reference counts by a GC.
*/
static c3_i
_test_home(void)
{
  static const struct {
    const c3_c* nam_c;
    const c3_c* src_c;
    const c3_c* sam_c;
  } cas_u[] = {
    { "home, ackermann",
      "|=  s=@\n=/  m=@  2\n=/  n=@  s\n|-  ^-  @\n?:  =(0 m)  +(n)\n"
      "?:  =(0 n)  $(m (dec m), n 1)\n$(m (dec m), n $(n (dec n)))\n",
      "5" },
    { "home, list",
      "|=  l=(list @)\n^-  (list @)\n?~  l  ~\n[(add i.l 1) $(l t.l)]\n",
      "(gulf 1 200)" },
    { "home, pair",
      "|=  n=@\n^-  @\n=<  -\n|-  ^-  [@ @]\n?:  =(0 n)  [0 1]\n"
      "=/  r  $(n (dec n))\n[+.r (add -.r +.r)]\n",
      "60" },
    { "home, turn",
      "|=  a=@\n^-  @\n=/  f  |=(b=@ (mul b +(b)))\n"
      "(roll (turn (gulf 1 a) f) add)\n",
      "50" },
    { "home, scow",
      "|=  n=@\n^-  tape\n=/  i=@  0\n=/  out=tape  ~\n|-  ^-  tape\n"
      "?:  =(i 20)  out\n$(i +(i), out (weld (scow %ud (add n i)) out))\n",
      "123.456" },
    { "home, big",
      "|=  a=@\n^-  [@ ? ?]\n=/  b  (add a 0xffff.ffff.ffff.ffff.ffff)\n"
      "[b =(b 0x1.0000.0000.0000.0000.0004) =(a 5)]\n",
      "5" },
    { "home, words",
      "|=  a=@\n^-  [@ @ @ ? ? ? @ @ @]\n"
      "=/  b  (add a 0x7fff.fffb)\n=/  c  (add a 0xffff.fffb)\n"
      "=/  d  (add a 0x7fff.ffff.ffff.fffb)\n"
      ":*  b  c  d\n    =(b 0x8000.0000)  =(c 0x1.0000.0000)\n"
      "    =(d 0x8000.0000.0000.0000)\n    (dec b)  (dec c)  (dec d)\n==\n",
      "5" },
    { "home, ream",
      "|=  a=@t\n^-  hoon\n(ream a)\n",
      "'=+  a=1  ?:  =(a 2)  [a a]  (add a 3)'" },
  };
  u3_noun fol   = u3nq(9, 2, 0, 1);
  c3_h    hot_h = u3nc_Hot;
  c3_i    ret_i = 1;
  c3_d    ran_d;
  c3_w    i_w;

  if ( !u3nc_Jit ) {
    u3z(fol);
    return 1;
  }
  u3_assert( u3R == &(u3H->rod_u) );
  u3nc_Hot = 1;
  u3nc_emit_count(1);

  for ( i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    u3_noun cor = _gate(cas_u[i_w].src_c, u3v_wish(cas_u[i_w].sam_c));
    u3_noun one = u3n_nock_on(u3k(cor), u3k(fol));
    u3_noun two = u3nc_nock_on(u3k(cor), u3k(fol));
    u3_noun tri = u3nc_nock_on(cor, u3k(fol));

    ret_i = _check(cas_u[i_w].nam_c, (c3y == u3r_sing(one, two))
                                  && (c3y == u3r_sing(one, tri))) && ret_i;
    u3z(one); u3z(two); u3z(tri);
  }

  ran_d = u3nc_emit_ran("DON") + u3nc_emit_ran("DOX");
  fprintf(stderr, "home: %" PRIu64 " returns of machine code on the home "
                  "road, %" PRIu64 " cells made\r\n",
          ran_d, u3nc_emit_ran("CON"));
  ret_i = _check("home: machine code ran there", 0 != ran_d) && ret_i;

  u3nc_emit_count(0);
  u3nc_Hot = hot_h;

  //  the counts of the home road, which machine code has gained and
  //  released on directly
  //
  u3m_grab(fol, u3_none);
  ret_i = _check("home: the home road's counts are right", 1) && ret_i;

  u3z(fol);
  return ret_i;
}

/* _poke_guard(): write into the guard of the stack of the code, from C,
**                far from the stack pointer.
*/
static u3_noun
_poke_guard(u3_noun arg)
{
  c3_d           tri_d;
  volatile c3_y* adr_y = u3nc_emit_guard(&tri_d);

  u3z(arg);
  *adr_y = 1;
  return 0;
}

/* _over(): whether the product of a u3m_soft() is the signal of a stack
**          overflow.  TRANSFERS.
*/
static c3_t
_over(u3_noun gon)
{
  c3_t ove_t = (c3y == u3du(gon)) && (c3__over == u3h(gon));

  u3z(gon);
  return ove_t;
}

/* _wine(): whether the tests run under Wine, which ends a process whose
**          stack overflows before any handler of it runs.
*/
static c3_t
_wine(void)
{
#ifdef U3_OS_windows
  HMODULE mod_u = GetModuleHandleA("ntdll.dll");

  return mod_u && (0 != GetProcAddress(mod_u, "wine_get_version"));
#else
  return 0;
#endif
}

/* _test_deep(): the stack of the code out of room (the emitter): a
**               recursion without end, in machine code and with a jet at
**               every level, and a write into the guard from C, are the
**               signal of a stack overflow each, the pages are given
**               back, and what runs next runs.  Where the code runs on
**               the stack of its thread, there is no guard of its own
**               to write into and no pages to give back.
*/
static c3_i
_test_deep(void)
{
  u3_noun fol = u3nq(9, 2, 0, 1);
  c3_h    hot_h = u3nc_Hot;
  c3_d    tri_d[2];
  c3_t    own_t;
  c3_i    ret_i = 1;

  if ( !u3nc_Jit ) {
    u3z(fol);
    return 1;
  }
  if ( _wine() ) {
    fprintf(stderr, "deep: not under wine\r\n");
    u3z(fol);
    return 1;
  }
  own_t    = (0 != u3nc_emit_guard(&tri_d[0]));
  u3nc_Hot = 1;

  ret_i = _check("deep: a recursion without end is a stack overflow",
                 _over(u3m_soft(0, _nock_nc,
                         u3nc(_gate("|=  s=@\n=/  n=@  s\n|-  ^-  @\n"
                                    "+($(n +(n)))\n", 1), u3k(fol)))))
          && ret_i;
  (void)u3nc_emit_guard(&tri_d[0]);
  ret_i = _test("deep, after", _gate("|=  s=@\n=/  n=@  s\n|-  ^-  @\n"
                                     "?:  =(0 n)  0\n+($(n (dec n)))\n",
                                     100000),
                u3k(fol), 1) && ret_i;
  (void)u3nc_emit_guard(&tri_d[1]);
  if ( own_t ) {
    ret_i = _check("deep: the pages of the stack were given back",
                   tri_d[1] > tri_d[0]) && ret_i;
  }

  ret_i = _check("deep: the same with a jet at every level",
                 _over(u3m_soft(0, _nock_nc,
                         u3nc(_gate("|=  s=@\n=/  n=@  s\n|-  ^-  @\n"
                                    "+($(n (mul 1 +(n))))\n", 1),
                              u3k(fol))))) && ret_i;
  if ( own_t ) {
    ret_i = _check("deep: a write into the guard from C is one too",
                   _over(u3m_soft(0, _poke_guard, 0))) && ret_i;
  }
  ret_i = _test("deep, last", _gate("|=  s=@\n=/  n=@  s\n|-  ^-  @\n"
                                    "?:  =(0 n)  0\n+($(n (dec n)))\n",
                                    200000),
                u3k(fol), 1) && ret_i;

  u3nc_Hot = hot_h;
  u3z(fol);
  return ret_i;
}

/* _lost_home(): out as a signal goes, on the home road.  For
**               u3m_soft_with(), which runs it before the takes: as a
**               failure in the takes does, it abandons the road of the
**               computation with the programs compiled on it.
*/
static void
_lost_home(void)
{
  u3m_signal(c3__intr);
}

/* _test_lost(): a road abandoned with its programs, which are neither
**               freed nor taken: what native code kept of them, their
**               records and their code, is freed when the computation
**               has failed, and the same programs are compiled and run
**               after.
*/
static c3_i
_test_lost(void)
{
  static const c3_c* src_c = "|=  n=@\n^-  @\n"
                             "=/  f  |=(a=@ ^-(@ (add (mul a 3) 7)))\n"
                             "=/  g  |=(a=@ ^-(@ (f (f a))))\n"
                             "(add (g n) (f +(n)))\n";
  u3_noun fol = u3nq(9, 2, 0, 1);
  c3_h    hot_h = u3nc_Hot, wag_h = u3C.wag_h;
  c3_d    use_d[2], sid_d[2], top_d, pek_d, evi_d[2], str_d = 0;
  c3_t    int_t = 1;
  c3_i    ret_i = 1;
  c3_w    i_w;

  if ( !u3nc_Jit ) {
    u3z(fol);
    return 1;
  }
  u3nc_Hot = 1;

  //  what the gate calls is compiled on the home road first
  //
  ret_i = _test("lost, before",
                _gate("|=  n=@\n^-  @\n(add (mul n 3) 7)\n", 5),
                u3k(fol), 1) && ret_i;
  ret_i = _check("lost: every record is of a program of the home road",
                 0 == u3nc_emit_stray()) && ret_i;
  for ( i_w = 0; i_w < 4; i_w++ ) {
    u3_noun gon;

    u3nc_emit_usage(&use_d[0], &top_d, &pek_d, &evi_d[0], &sid_d[0]);
    gon = u3m_soft_with(0, _nock_nc, u3nc(_gate(src_c, 5 + i_w), u3k(fol)),
                        _lost_home);
    u3nc_emit_usage(&use_d[1], &top_d, &pek_d, &evi_d[1], &sid_d[1]);

    int_t  = int_t && (c3y == u3du(gon)) && (c3__intr == u3h(gon));
    str_d += u3nc_emit_stray();
    u3z(gon);
  }
  u3C.wag_h = wag_h;

  fprintf(stderr, "lost: the last run: records %" PRIu64 ", then %" PRIu64
                  "; arena in use %" PRIu64 ", then %" PRIu64 "\r\n",
          sid_d[0], sid_d[1], use_d[0], use_d[1]);
  ret_i = _check("lost: the runs were interrupted on the home road", int_t)
          && ret_i;
  ret_i = _check("lost: no record of the abandoned programs is left",
                 0 == str_d) && ret_i;
  ret_i = _check("lost: nor their code",
                 (sid_d[1] == sid_d[0])
                 && ((use_d[1] == use_d[0]) || (evi_d[1] != evi_d[0])))
          && ret_i;
  ret_i = _test("lost, after", _gate(src_c, 5), u3k(fol), 1) && ret_i;

  u3nc_Hot = hot_h;
  u3z(fol);
  return ret_i;
}
#endif

/* _test_rung(): a core registered after a function calling it was analyzed.
**               Until the next u3d_hot() the function has no ring, so what
**               calls it compiles the same as before, even newly; then its
**               callers are dropped, and compile through the ring.
*/
static c3_i
_test_rung(void)
{
  u3_noun fol = u3nq(9, 2, 0, 1);
  u3_noun cor = _gate("|=  n=@\n"
                      "=/  g  =>(..add |=(a=@ (sub +(a) 2)))\n"
                      "(g n)\n", 5);
  u3_noun nex = _gate("|=  n=@\n"
                      "=/  g  =>(..add |=(a=@ (sub +(a) 2)))\n"
                      "+((g n))\n", 5);
  u3_noun oth = _gate("|=  n=@\n^-  @\n(mul n n)\n", 5);
  u3_noun reg = _gate("|=  *\n"
                      "=>  ..add\n"
                      "~%  %dec  +>  ~\n"
                      "|=  a=@\n"
                      "(sub +(a) 2)\n", 0);
  u3_noun gat, bat;
  c3_i    ret_i = 1;

  u3z(_run("rung, caller", _nock_nc, cor, fol));
  u3z(_run("rung, other ", _nock_nc, oth, fol));

  //  u3n registers the core; the compilation of the next function feeds
  //  the registration to the SKA core
  //
  gat = _run("rung, hint  ", _nock_n, reg, fol);
  bat = u3k(u3h(gat));
  u3z(gat);
  ret_i = _check("rung: no ring yet", 0 == _rings_of(bat)) && ret_i;

  u3z(_run("rung, newer ", _nock_nc, nex, fol));
  ret_i = _check("rung: the same after the registration",
                 _has_entry(cor, fol) && (0 == _rings_of(bat))) && ret_i;

  u3d_hot();
  ret_i = _check("rung: callers dropped", !_has_entry(cor, fol)
                                       && !_has_entry(nex, fol)) && ret_i;
  ret_i = _check("rung: other kept", _has_entry(oth, fol)) && ret_i;
  ret_i = _check("rung: links", _links_ok()) && ret_i;

  ret_i = _test("rung, ring", u3k(cor), u3k(fol), 1) && ret_i;
  ret_i = _check("rung: through the ring", 0 < _rings_of(bat)) && ret_i;
  ret_i = _test("rung, ring, newer", u3k(nex), u3k(fol), 1) && ret_i;

  u3z(cor); u3z(nex); u3z(oth); u3z(reg); u3z(fol); u3z(bat);
  return ret_i;
}

/* _peek_99(): the formula of a +peek arm that answers /ver with version 99,
**             and any other path as the arm pek does, or with ~ if pek is
**             u3_none.  It makes a gate over the core it is run on, whose
**             battery tests the sample against /ver.  TRANSFERS pek.
*/
static u3_noun
_peek_99(u3_weak pek)
{
  u3_noun res = (u3_none == pek)
              ? u3nc(1, u3_nul)
              : u3nt(9, 2, u3nt(10, u3nc(6, u3nc(0, 6)),
                                    u3nt(7, u3nc(0, 7), pek)));
  u3_noun bat = u3nq(6,
                     u3nt(5, u3nc(1, u3nc(c3__ver, u3_nul)), u3nc(0, 6)),
                     u3nc(1, u3nt(u3_nul, c3__ud, 99)),
                     res);

  return u3nt(u3nc(1, bat), u3nc(1, 0), u3nc(0, 1));
}

/* _test_boot(): u3d_boot() over an installed core.  With the pill's version
**               the core and the programs stay, and a run of a function
**               compiled before doesn't poke the core.  With another version
**               the core is the pill's +load of the installed one's state,
**               which its +peek gives at /state: the pill's arms, the state
**               of the installed one, no programs.  If the installed one
**               gives no state, the core is the pill's as it is.
*/
static c3_i
_test_boot(void)
{
  u3_noun fol = u3nq(9, 2, 0, 1);
  u3_noun cor = _gate("|=  n=@\n^-  @\n+(n)\n", 5);
  u3_noun old, lon, pek;
  c3_w    wyt_w;
  c3_i    ret_i = 1;

  u3z(_run("boot, first", _nock_nc, cor, fol));

  //  the core up to date first: the tests before may have left it cores
  //  that u3n registered and it has not been told of, which the boot
  //  would tell it of
  //
  u3d_hot();

  //  the core is compared as a noun: the boot ends with a %jets poke, and
  //  the library's outer core puts the inner one back at every poke, so a
  //  poke that changes nothing produces an equal core in new cells
  //
  old   = u3k(u3R->ska.cor);
  wyt_w = u3h_wyt(u3R->ska.dir_p);

  {
    c3_d beg_d = _time();

    _steel();
    fprintf(stderr, "boot, same version: %" PRIu64 " us\r\n", _time() - beg_d);
  }

  ret_i = _check("boot, same version: core",
                 c3y == u3r_sing(old, u3R->ska.cor)) && ret_i;
  ret_i = _check("boot, same version: programs",
                 (wyt_w == u3h_wyt(u3R->ska.dir_p))
                 && _has_entry(cor, fol)) && ret_i;
  u3z(old);

  //  a run of a program that is installed pokes nothing: the very same core
  //
  old = u3R->ska.cor;
  u3z(_run("boot, again", _nock_nc, cor, fol));
  ret_i = _check("boot, same version: no poke", old == u3R->ska.cor) && ret_i;

  //  an installed core whose +peek, at axis 22, gives another version and
  //  is the core's own for any other path; the outer core's payload is
  //  [helpers inner-core], so the state [%0 long-ska jets-hot cache] is at
  //  axis 62, long-ska at 250
  //
  ret_i = _check("boot: the state's tag", 0 == u3r_at(124, u3R->ska.cor))
       && ret_i;
  lon = u3k(u3x_at(250, u3R->ska.cor));
  pek = u3k(u3x_at(22, u3R->ska.cor));
  u3R->ska.cor = u3i_edit(u3R->ska.cor, 22, _peek_99(u3k(pek)));

  _steel();
  ret_i = _check("boot, other version: arms",
                 c3y == u3r_sing(pek, u3x_at(22, u3R->ska.cor))) && ret_i;
  ret_i = _check("boot, other version: state",
                 c3y == u3r_sing(lon, u3x_at(250, u3R->ska.cor))) && ret_i;
  ret_i = _check("boot, other version: programs",
                 (0 == u3h_wyt(u3R->ska.dir_p))
                 && !_has_entry(cor, fol)) && ret_i;

  u3z(lon);

  ret_i = _test("boot, loaded", u3k(cor), u3k(fol), 1) && ret_i;

  //  an installed core of another version that gives no state: the pill's
  //  core as it is, told of the registrations anew
  //
  u3R->ska.cor = u3i_edit(u3R->ska.cor, 22, _peek_99(u3_none));

  _steel();
  ret_i = _check("boot, no state: arms",
                 c3y == u3r_sing(pek, u3x_at(22, u3R->ska.cor))) && ret_i;
  ret_i = _check("boot, no state: programs",
                 (0 == u3h_wyt(u3R->ska.dir_p))
                 && !_has_entry(cor, fol)) && ret_i;
  u3z(pek);

  ret_i = _test("boot, no state", u3k(cor), u3k(fol), 1) && ret_i;

  //  the empty pill, (jam 0): no core, the installed one dropped with its
  //  programs, and u3n runs; the binary's pill installs one again
  //
  u3d_boot(2);
  ret_i = _check("boot, empty pill: no core",
                 (u3_nul == u3R->ska.cor) && (c3n == u3nc_able())
                 && (0 == u3h_wyt(u3R->ska.dir_p))
                 && (u3_nul == u3R->ska.new)) && ret_i;
  ret_i = _test("boot, empty pill", u3k(cor), u3k(fol), 1) && ret_i;
  ret_i = _check("boot, empty pill: still no core",
                 (u3_nul == u3R->ska.cor) && (u3_nul == u3R->ska.new))
       && ret_i;

  _steel();
  ret_i = _check("boot, after the empty pill: core",
                 u3_nul != u3R->ska.cor) && ret_i;
  ret_i = _test("boot, after the empty pill", cor, fol, 1) && ret_i;

  return ret_i;
}

/* _test_redo(): a computation whose compilation fails is run once more in
**               u3n, and its formula with its battery is declined: the
**               next time it runs in u3n, without a poke of the core, and
**               its key is on the loom.  First the compilation of the
**               entry fails, then that of a callee on its first call, the
**               entry compiled before: the entry is declined with it.  The
**               compilation fails by a core whose +poke, at axis 23, makes
**               a gate that crashes.
*/
static c3_i
_test_redo(void)
{
  static const c3_c* src_c[2] = {
    "|=  n=@\n^-  @\n(add 40 n)\n",
    "|=  n=@\n=/  f  |=(a=@ ^-(@ (add 40 a)))\n(f n)\n"
  };
  u3_noun fol = u3nq(9, 2, 0, 1);
  c3_i    ret_i = 1;

  for ( c3_w i_w = 0; i_w < 2; i_w++ ) {
    u3_noun cor = _gate(src_c[i_w], 2);
    u3_noun key = u3nt(c3_s4('s','k','i','p'), u3k(fol), u3k(u3h(cor)));
    u3_noun old;
    u3_weak pro;

    if ( i_w ) {
      u3nc_scan(u3k(cor), u3k(fol));
    }

    old          = u3k(u3R->ska.cor);
    u3R->ska.cor = u3i_edit(u3R->ska.cor, 23,
                            u3nc(1, u3nt(u3nc(0, 0), 0, 0)));
    u3nc_Redo    = 1;
    pro          = _run(i_w ? "redo, failing callee" : "redo, failing entry ",
                        _nock_nc, cor, fol);
    u3nc_Redo    = 0;
    u3z(u3R->ska.cor);
    u3R->ska.cor = old;

    ret_i = _check("redo: once more in u3n", 42 == pro) && ret_i;
    _lose(pro);

    pro   = _run("redo, declined      ", _nock_nc, cor, fol);
    ret_i = _check("redo: declined",
                   (42 == pro) && (!!i_w == _has_entry(cor, fol))
                   && (old == u3R->ska.cor)
                   && (u3_none != u3h_git(u3R->ska.ent_p, key))) && ret_i;
    _lose(pro);

    u3z(key); u3z(cor);
  }

  u3z(fol);
  return ret_i;
}

/* _meme_once(): out of memory the first time, 42 after.  For u3m_soft().
*/
static c3_t _meme_t;

static u3_noun
_meme_once(u3_noun arg)
{
  if ( !_meme_t ) {
    _meme_t = 1;
    return u3m_bail(c3__meme);
  }
  return 42;
}

/* _test_drop(): a computation out of memory: the core goes with all it
**               has analyzed and every program, and the computation runs
**               once more; a core installed anew, as mars does after the
**               event, compiles again.
*/
static c3_i
_test_drop(void)
{
  u3_noun fol = u3nq(9, 2, 0, 1);
  u3_noun cor = _gate("|=  n=@\n^-  @\n+(n)\n", 5);
  u3_noun gon;
  c3_i    ret_i = 1;

  u3z(_run("drop, first", _nock_nc, cor, fol));

  u3nc_Redo = 1;
  gon       = u3m_soft(0, _meme_once, 0);
  u3nc_Redo = 0;

  ret_i = _check("drop: once more", (0 == u3h(gon)) && (42 == u3t(gon)))
       && ret_i;
  ret_i = _check("drop: no core, no programs",
                 (u3_nul == u3R->ska.cor) && u3d_Gone
                 && (0 == u3h_wyt(u3R->ska.dir_p))
                 && !_has_entry(cor, fol)) && ret_i;
  u3z(gon);

  u3d_Gone = 0;
  _steel();
  ret_i = _test("drop, a new core", cor, fol, 1) && ret_i;

  return ret_i;
}

/* _crash(): the raw trace of [bus fol] crashing under fun_f, or u3_none
**           if it doesn't crash.  RETAINS.
*/
static u3_weak
_crash(u3_funq fun_f, u3_noun bus, u3_noun fol)
{
  u3_noun gon = u3m_soft_run(u3_nul, fun_f, u3k(bus), u3k(fol));
  u3_weak tax = u3_none;

  if ( 2 == u3h(gon) ) {
    tax = u3k(u3t(gon));
  }

  u3z(gon);
  return tax;
}

/* _has_tag(): does a frame of tax carry tag?  RETAINS.
*/
static c3_t
_has_tag(u3_noun tax, u3_noun tag)
{
  for ( ; u3_nul != tax; tax = u3t(tax) ) {
    if ( tag == u3h(u3h(tax)) ) {
      return 1;
    }
  }

  return 0;
}

/* _mean_both(): crash [bus fol] under u3n and u3nc and render both traces,
**               and the u3n one through +mook too; whether the u3nc trace
**               has a frame tagged tag, if tag is set.  For u3m_soft().
**               Produces [[ren rec mok has] tac], tac the raw u3nc trace,
**               or ~ if a run didn't crash.
*/
static u3_noun
_mean_both(u3_noun arg)
{
  u3_noun tag, bus, fol, ren, rec, mok, pro;
  u3_weak tan, tac;

  u3x_trel(arg, &tag, &bus, &fol);

  tan = _crash(u3n_nock_on, bus, fol);
  tac = _crash(u3nc_nock_on, bus, fol);

  if ( (u3_none == tan) || (u3_none == tac) ) {
    if ( u3_none != tan ) u3z(tan);
    if ( u3_none != tac ) u3z(tac);
    u3z(arg);
    return u3_nul;
  }

  ren = u3t_mook(u3k(tan));
  rec = u3t_mook(u3k(tac));
  mok = u3dc("mook", 2, u3k(tan));
  pro = u3nc(u3nq(ren, rec, u3k(u3t(mok)), __(!tag || _has_tag(tac, tag))),
             tac);

  u3z(mok);
  u3z(tan);
  u3z(arg);
  return pro;
}

/* _test_crash(): [bus fol] crashes: the rendered traces of u3n and u3nc
**                agree, and the renderer agrees with +mook on the u3n
**                trace; tag: the frame the u3nc trace must have, or 0.
**                TRANSFERS.
*/
static c3_i
_test_crash(const c3_c* nam_c, u3_noun bus, u3_noun fol, u3_noun tag)
{
  u3_noun gon = u3m_soft(0, _mean_both, u3nt(tag, bus, fol));
  u3_noun ren, rec, mok, has;
  c3_i    ret_i = 1;

  if ( 0 != u3h(gon) ) {
    u3_pier_punt_goof(nam_c, gon);
    fprintf(stderr, "test %s: failed\r\n", nam_c);
    return 0;
  }

  if ( u3_nul == u3t(gon) ) {
    fprintf(stderr, "test %s: no crash\r\n", nam_c);
    u3z(gon);
    return 0;
  }

  u3x_qual(u3h(u3t(gon)), &ren, &rec, &mok, &has);

  if ( c3n == u3r_sing(ren, rec) ) {
    fprintf(stderr, "test %s: u3n and u3nc traces differ\r\n", nam_c);
    u3_pier_punt(0, u3k(ren));
    u3_pier_punt(0, u3k(rec));
    ret_i = 0;
  }
  else if ( c3n == u3r_sing(ren, mok) ) {
    fprintf(stderr, "test %s: renderer and +mook differ\r\n", nam_c);
    u3_pier_punt(0, u3k(ren));
    u3_pier_punt(0, u3k(mok));
    ret_i = 0;
  }
  else if ( c3n == has ) {
    u3_noun tac = u3t(u3t(gon));

    fprintf(stderr, "test %s: u3nc pushed no %%%s frame\r\n", nam_c,
            ( c3__meaf == tag ) ? "meaf"
            : ( c3__meac == tag ) ? "meac" : "mean");
    for ( ; u3_nul != tac; tac = u3t(tac) ) {
      u3m_p("frame tag", u3h(u3h(tac)));
    }
    ret_i = 0;
  }
  else {
    fprintf(stderr, "test %s: ok\r\n", nam_c);
    u3_pier_punt(2, u3k(ren));
  }

  u3z(gon);
  return ret_i;
}

/* _test_mean(): %mean traps: a trap with a known battery is pushed as
**               its arm and the parts of the trap the arm takes (%meaf),
**               the known product of a pure arm as a constant (%meac),
**               an unknown trap as itself.  Each gate on a sample that
**               runs through, and on 0, where +dec crashes; the arm of
**               one crashes too (####); one is deep enough to skip
**               frames; one is %spot-hinted.  The ~| case, a deferred
**               +sell, runs only with U3NC_SLOW set: the analysis of the
**               printer takes 25 s.
**
**               Last, a trap that takes the head of a sample which is
**               known to be a cell only by its type: on a cell the arm
**               and that head are pushed (%meaf); on an atom the trap is
**               pushed whole (%mean), and the one epilogue of the hint
**               ends either frame.  Both ways run through and crash.
*/
static c3_i
_test_mean(void)
{
  static const struct {
    const c3_c* nam_c;
    const c3_c* src_c;
    c3_w        sam_w;
    u3_noun     tag;
  } cas_u[] = {
    { "deferred",
      "|=  a=@\n~>  %mean.|.(leaf+(scow %ud a))\n(dec a)\n",
      5, c3__meaf },
    { "constant cons",
      "|=  a=@\n~_  leaf+\"foo\"\n(dec a)\n",
      5, c3__meac },
    { "constant atom",
      "|=  a=@\n~_  %foo\n(dec a)\n",
      5, c3__meac },
    { "unknown",
      "|=  a=@\n~>  %mean.?:(=(a 5) |.(leaf+\"a\") |.(leaf+\"b\"))\n(dec a)\n",
      5, 0 },
    { "arm crash",
      "|=  a=@\n~>  %mean.|.(leaf+(scow %ud (dec a)))\n(dec a)\n",
      5, c3__meaf },
    { "spotted",
      "!:\n|=  a=@\n~>  %mean.|.(leaf+(scow %ud a))\n(dec a)\n",
      5, c3__meaf },
    { "deep",
      "|=  a=@\n|-  ^-  @\n~>  %mean.|.(leaf+(scow %ud a))\n"
      "?:  =(a 0)  !!\n$(a (dec a))\n",
      1100, c3__meaf },
    { "vase",
      "|=  a=@\n~|  [%foo a]\n(dec a)\n",
      5, c3__meaf },
  };
  c3_i ret_i = 1;
  c3_w i_w;

  for ( i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    u3_noun fol;
    c3_c    nam_c[64];

    if ( !strcmp(cas_u[i_w].nam_c, "vase") && !getenv("U3NC_SLOW") ) {
      continue;
    }

    fol = u3nq(9, 2, 0, 1);

    //  the deep one runs through on no sample: it always crashes
    //
    if ( 1100 != cas_u[i_w].sam_w ) {
      snprintf(nam_c, sizeof(nam_c), "mean %s", cas_u[i_w].nam_c);
      ret_i = _test(nam_c, _gate(cas_u[i_w].src_c, cas_u[i_w].sam_w),
                    u3k(fol), 1)
           && ret_i;
    }

    snprintf(nam_c, sizeof(nam_c), "mean %s, crash", cas_u[i_w].nam_c);
    ret_i = _test_crash(nam_c, _gate(cas_u[i_w].src_c,
                                     ( 1100 == cas_u[i_w].sam_w ) ? 1100 : 0),
                        fol, cas_u[i_w].tag)
         && ret_i;
  }

  {
    static const c3_c* src_c =
      "|=  a=*\n%+  slum\n  |=  b=^\n  ~_  leaf+<-.b>\n"
      "  ?:  =(b 5)  7\n  ?:  =(b 6)  !!\n"
      "  ?>  ?=(@ -.b)\n  (dec -.b)\na\n";
    u3_noun fol = u3nq(9, 2, 0, 1);

    ret_i = _test("mean whole trap", _gate(src_c, 5), u3k(fol), 1) && ret_i;
    ret_i = _test_crash("mean whole trap, crash", _gate(src_c, 6), u3k(fol),
                        c3__mean)
         && ret_i;
    ret_i = _test("mean whole trap, a cell", _gate(src_c, u3nc(3, 5)),
                  u3k(fol), 1)
         && ret_i;
    ret_i = _test_crash("mean whole trap, a cell, crash",
                        _gate(src_c, u3nc(0, 5)), fol, c3__meaf)
         && ret_i;
  }

  return ret_i;
}

/* _test_fold(): a call that the analysis folds (+ev of the SKA lib) after
**               walking an axis of the callee's subject is a constant
**               only where the subject has the axis.  The formula runs
**               on [a 7], where its inner call folds to 5, then on the
**               atom a, where Nock crashes on the axis: both crash.
*/
static c3_i
_test_fold(void)
{
  u3_noun cor = _gate("|=  a=@\n"
                      "^-  *\n"
                      "=/  fol\n"
                      "  [6 [3 0 1] [4 0 2] [2 [0 1] [1 [7 [0 2] 1 5]]]]\n"
                      "=/  b  .*([a 7] fol)\n"
                      "=/  c  .*(a fol)\n"
                      "[b c]\n",
                      u3i_string("an atom long enough to be indirect"));

  return _test_crash("fold, walked axis", cor, u3nq(9, 2, 0, 1), 0);
}

/* _test_fold_jet(): the arm of a jet that +ev calls is the jet's, never
**                   its Nock, which returns on samples the jet bails
**                   on: that of +add gives b for 0 and any b, that of
**                   +mul 0 without a look at b, and the jets fail on a
**                   cell.  The call of +add is the formula of a try, on
**                   a sample that is known; that of +mul is inside a
**                   run, on a sample that the run may not read.  And a
**                   run does not step through +mink or +mock, whose Hoon
**                   interprets a formula given as data, the battery of
**                   +add with it, where their jets run it with the jets
**                   on: the calls of +mink, +mock and +monk.  Both
**                   interpreters fail.
*/
static c3_i
_test_fold_jet(void)
{
  static const struct {
    const c3_c* nam_c;
    const c3_c* src_c;
  } cas_u[] = {
    { "fold, jet stricter than its arm",
      "|=  txt=@t\n"
      "^-  *\n"
      ".*(0 [9 2 10 [6 1 0 1 2] 1 add])\n" },
    { "fold, jet stricter than its arm, in a run",
      "|=  txt=@t\n"
      "^-  *\n"
      "=/  f  |=(b=* .*([mul b] [9 2 10 [6 [1 0] 0 3] 0 2]))\n"
      "(f [txt txt])\n" },
    { "fold, jet stricter than its arm, in +mink",
      "|=  txt=@t\n"
      "^-  *\n"
      "(mink [0 [9 2 10 [6 1 0 1 2] 1 add]] |=(^ ~))\n" },
    { "fold, jet stricter than its arm, in +mock",
      "|=  txt=@t\n"
      "^-  *\n"
      "(mock [0 [9 2 10 [6 1 0 1 2] 1 add]] |=(^ ~))\n" },
    { "fold, jet stricter than its arm, in +monk",
      "|=  txt=@t\n"
      "^-  *\n"
      "(monk [0 [9 2 10 [6 1 0 1 2] 1 add]] |=(^ ~))\n" },
  };
  u3_noun fol   = u3nq(9, 2, 0, 1);
  c3_i    ret_i = 1;

  for ( c3_w i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    u3_noun cor = _gate(cas_u[i_w].src_c, u3i_string("abc"));
    u3_weak a   = _run("u3n ", _nock_n, cor, fol);
    u3_weak b   = _run("u3nc", _nock_nc, cor, fol);

    if ( (u3_none != a) || (u3_none != b) ) {
      fprintf(stderr, "test %s: %s returned\r\n", cas_u[i_w].nam_c,
              ( u3_none != a ) ? "u3n" : "u3nc");
      ret_i = 0;
    }
    else {
      fprintf(stderr, "test %s: ok\r\n", cas_u[i_w].nam_c);
    }
    _lose(a); _lose(b);
    u3z(cor);
  }

  u3z(fol);
  return ret_i;
}

/* _test_fold_safe(): what a run of +ev leaves alone.  A jet is called
**                    only on a sample its arm takes, with a product that
**                    is not large (+ev-safe): here the call is in a
**                    branch that no run takes, the analysis walks it, and
**                    the jet would bail on a cell for an atom, a list
**                    with no end, a step of 0, 2^40 bits.  And a call is
**                    not folded past a hint vere acts on: the slog is
**                    printed by both.  A jet runs by its driver for a
**                    core that only the analysis has registered so far
**                    (+dvr, by the %fast in +div's Hoon, which a fold ran):
**                    its Hoon in u3n, without fuel, does not finish.  And
**                    a value that shares its parts is walked under fuel:
**                    the loop puts its core twice at axis 15 of itself, 40
**                    times, a noun of 2^40 cells as a tree, which the run
**                    would read whole to call +mug on it.  And a run
**                    does not step through +mink, whose Hoon takes a
**                    hint in the formula it is given for data: the
**                    formula slogs and then crashes inside the hint, in
**                    +mink, +mock, +mule, +mole and a +soft gate, and
**                    the slog is printed by both.  And the analysis
**                    ends where a fold makes the formula of a call
**                    that makes the next such formula: each is
**                    [2 [0 1] 2 [1 n g] 1 g] for the next n, in a
**                    branch that no run takes, and +ev stops trying
**                    calls +ev-deep finders down.  The first run of the
**                    compiled code is compared, the one that holds the
**                    analysis.
*/
static c3_i
_test_fold_safe(void)
{
#define FOLD_BAD(gat, sam)                                              \
  "|=  txt=@t\n"                                                        \
  "^-  *\n"                                                             \
  "=/  bad  [8 [1 " gat "] [9 2 10 [6 1 " sam "] 0 2]]\n"                \
  ".*(txt [6 [3 0 1] [2 [1 0] [1 bad]] [1 7]])\n"

  static const struct {
    const c3_c* nam_c;
    const c3_c* src_c;
  } cas_u[] = {
    { "fold, jet, typed",
      "|=  txt=@t\n"
      "=/  f  |=(a=@ (mul 2 (add a 1)))\n"
      "=/  a=*  [1 2]\n"
      "?:  &(=(txt 'abd') ?=(@ a))\n"
      "  (f a)\n"
      "7\n" },
    { "fold, jet, atoms", FOLD_BAD("add", "[[1 2] 2.000]") },
    { "fold, jet, list",  FOLD_BAD("flop", "[1 2 3]") },
    { "fold, jet, bloq",  FOLD_BAD("rip", "[[3 0] 5]") },
    { "fold, jet, size",  FOLD_BAD("bex", "1.099.511.627.776") },
    { "fold, hint",
      "|=  txt=@t\n"
      "^-  *\n"
      ".*([txt 7] [11 [%slog [1 0 [%leaf \"fold\"]]] [7 [0 2] 1 5]])\n" },
    { "fold, jet, registered in the run",
      "|=  txt=@t\n"
      "^-  *\n"
      "=/  x  (div 0 1)\n"
      "`@`(scot %ud 10.000.000.000.000.000)\n" },
    { "fold, shared value",
      "|=  txt=@t\n"
      "^-  *\n"
      "%-  mug\n"
      ".*  txt\n"
      ":+  9  2\n"
      ":*  [1 6 [5 [0 6] 0 14] [0 15] 9 2 10 [6 4 0 6] 10 [15 [0 1] 0 1] 0 1]\n"
      "    [1 3]  [1 43]  [1 0]  [0 1]\n"
      "==\n" },
    { "fold, slog in +mink",
      "|=  txt=@t\n"
      "^-  *\n"
      "(mink [0 [11 [%slog 1 0 'in mink'] 0 0]] |=(^ ~))\n" },
    { "fold, slog in +mock",
      "|=  txt=@t\n"
      "^-  *\n"
      "(mock [0 [11 [%slog 1 0 'in mock'] 0 0]] |=(^ ~))\n" },
    { "fold, slog in +mule",
      "|=  txt=@t\n"
      "^-  *\n"
      "(mule |.(~>(%slog.[0 'in mule'] !!)))\n" },
    { "fold, slog in +mole",
      "|=  txt=@t\n"
      "^-  *\n"
      "(mole |.(~>(%slog.[0 'in mole'] !!)))\n" },
    { "fold, slog in +soft",
      "|=  txt=@t\n"
      "^-  *\n"
      "((soft |=(a=* ~>(%slog.[0 'in soft'] ?>(?=(@ a) a)))) [1 2])\n" },
    { "fold, formula of the next formula",
      "|=  txt=@t\n"
      "^-  *\n"
      "=/  g  [[1 2] [[1 0] 1 1] [1 2] [[1 1] [4 0 2] 0 3] [1 1] 0 3]\n"
      ".*(txt [6 [3 0 1] [2 [0 1] 2 [1 0 g] 1 g] [1 7]])\n" },
  };
#undef FOLD_BAD
  u3_noun fol   = u3nq(9, 2, 0, 1);
  c3_i    ret_i = 1;

  for ( c3_w i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    u3_noun cor   = _gate(cas_u[i_w].src_c, u3i_string("abc"));
    c3_d    was_d = _slog_d[0], n_d, nc_d;
    u3_weak a, b;

    a    = _run("u3n ", _nock_n, cor, fol);
    n_d  = _slog_d[0] - was_d;
    b    = _run("u3nc", _nock_nc, cor, fol);
    nc_d = _slog_d[0] - was_d - n_d;

    if ( (u3_none == a) || (u3_none == b) ) {
      fprintf(stderr, "test %s: crashed\r\n", cas_u[i_w].nam_c);
      ret_i = 0;
    }
    else if ( c3n == u3r_sing(a, b) ) {
      fprintf(stderr, "test %s: mismatch\r\n", cas_u[i_w].nam_c);
      u3m_p("u3n ", a);
      u3m_p("u3nc", b);
      ret_i = 0;
    }
    else if ( n_d != nc_d ) {
      fprintf(stderr, "test %s: u3n printed %" PRIu64 " slogs, u3nc %" PRIu64
                      "\r\n", cas_u[i_w].nam_c, n_d, nc_d);
      ret_i = 0;
    }
    else {
      fprintf(stderr, "test %s: ok\r\n", cas_u[i_w].nam_c);
    }
    _lose(a); _lose(b);
    u3z(cor);
  }

  u3z(fol);
  return ret_i;
}

/* _test_ends(): formulas whose analysis must end.  Each is compiled as a
**               poke compiles it, on the subject 0 known whole; run as
**               nock each returns at once.  Under the test of the finders
**               alone the analysis of either made functions without end:
**               in the first a function dropped by +cull is made again and
**               becomes the finder of its own finder, in the second one
**               function finds a new one at each of its runs.
*/
static c3_i
_test_ends(void)
{
  static const struct {
    const c3_c* nam_c;
    const c3_c* src_c;
  } cas_u[] = {
    { "analysis, a dropped function made again",
      "[8 [7 [[1 6 [0 62] [7 [2 [0 1] 0 223] 0 0] 6 [0 62] [7 [2 [0 14] 0 28] 0 0] 6 [0 62] [7 "
      "[2 [0 1] 0 30] 0 0] 6 [0 62] [8 [7 [2 [0 1] 0 12] 2 [0 1] 0 2] 6 [0 126] [7 [[2 [0 1] 0 "
      "58] 0 1] 7 [[2 [0 1] 0 2] 0 1] 0 30] 6 [0 126] [7 [7 [2 [0 1] 0 118] 2 [0 1] 0 2] 0 0] 6 "
      "[0 126] [7 [[2 [0 1] 0 58] 0 1] 7 [[2 [0 1] 0 2] 0 1] 7 [7 [0 7] 7 [2 [0 1] 0 238] 2 [0 "
      "1] 0 2] 0 0] 7 [[2 [0 1] 0 58] 0 1] 7 [[2 [0 1] 0 2] 0 1] 7 [7 [0 7] 7 [2 [0 1] 0 478] 2 "
      "[0 1] 0 2] 0 0] 1 0 0] [1 [1 [1 0] 0] [1 1 0] [1 [1 0] 0] [1 [1 0] 0] [1 [1 0] 0] 1 0] "
      "[1 [2 [0 3] 0 6] [1 0] 0] [1 0 0] [4 0 1] 1 [[1 [1 0] 0] [1 1 0] [1 [1 0] 0] [1 [1 0] 0] "
      "[1 [1 0] 0] 1 0] [[[0 2] [0 510] [0 14] [1 0 0] [0 62] 0 63] [1 1 0] [1 [1 0] 0] [1 [1 "
      "0] 0] [1 [1 0] 0] 1 1] [[[0 2] [0 1.022] [0 14] [1 0 0] [0 62] 0 63] [0 2] [[0 6] [0 "
      "4.094] [0 30] [0 2] [0 126] 0 127] [[0 6] [0 510] [0 30] [1 0 0] [0 126] 0 127] [1 [1 0] "
      "0] 1 2] [[[0 2] [0 510] [0 14] [1 0 0] [0 62] 0 63] [1 1 0] [1 [1 0] 0] [1 [1 0] 0] [1 "
      "[1 0] 0] 1 3] [[[0 2] [0 4.094] [0 14] [1 0 0] [0 62] 0 63] [1 1 0] [1 [1 0] 0] [1 [1 0] "
      "0] [1 [1 0] 0] 1 4] [[[0 2] [0 510] [0 14] [1 0 0] [0 62] 0 63] [0 2] [1 [1 0] 0] [[0 6] "
      "[0 4.094] [0 30] [1 0 0] [0 126] 0 127] [[0 6] [0 16.382] [[1 2 [0 3] 0 6] 0 30] [1 0 0] "
      "[0 126] 0 127] 1 5] [[[0 2] [0 16.382] [0 14] [1 0 0] [0 62] 0 63] [1 1 0] [1 [1 0] 0] [1 "
      "[1 0] 0] [1 [1 0] 0] 1 11] [[[0 2] [0 32.766] [0 14] [1 0 0] [0 62] 0 63] [0 2] [[0 6] [0 "
      "131.070] [0 30] [0 2] [0 126] 0 127] [[0 6] [0 16.382] [0 30] [1 0 0] [0 126] 0 127] [1 [1 "
      "0] 0] 1 12] [[[0 2] [0 16.382] [0 14] [1 0 0] [0 62] 0 63] [1 1 0] [1 [1 0] 0] [1 [1 0] "
      "0] [1 [1 0] 0] 1 13] [[[0 2] [0 65.535] [0 14] [1 0 0] [0 62] 0 63] [1 1 0] [1 [1 0] 0] "
      "[1 [1 0] 0] [1 [1 0] 0] 1 14] [[0 2] [0 16.382] [0 14] [1 0 0] [0 62] 0 63] [0 2] [1 [1 "
      "0] 0] [[0 6] [0 131.070] [0 30] [1 0 0] [0 126] 0 127] [[0 6] [0 510] [[1 2 [0 3] 0 6] 0 "
      "30] [1 0 0] [0 126] 0 127] 1 15] 2 [0 1] 0 2] 7 [0 3] 7 [[1 6 [0 62] [7 [2 [0 1] 0 223] "
      "0 0] 6 [0 62] [7 [2 [0 14] 0 28] 0 0] 6 [0 62] [7 [2 [0 1] 0 30] 0 0] 6 [0 62] [8 [7 [2 "
      "[0 1] 0 12] 2 [0 1] 0 2] 6 [0 126] [7 [[2 [0 1] 0 58] 0 1] 7 [[2 [0 1] 0 2] 0 1] 0 30] 6 "
      "[0 126] [7 [7 [2 [0 1] 0 118] 2 [0 1] 0 2] 0 0] 6 [0 126] [7 [[2 [0 1] 0 58] 0 1] 7 [[2 "
      "[0 1] 0 2] 0 1] 7 [7 [0 7] 7 [2 [0 1] 0 238] 2 [0 1] 0 2] 0 0] 7 [[2 [0 1] 0 58] 0 1] 7 "
      "[[2 [0 1] 0 2] 0 1] 7 [7 [0 7] 7 [2 [0 1] 0 478] 2 [0 1] 0 2] 0 0] 1 0 0] [1 [[0 2] [0 "
      "510] [0 14] [1 0 0] [0 62] 0 63] [1 1 0] [1 [1 0] 0] [1 [1 0] 0] [1 [1 0] 0] 1 1] [1 [2 "
      "[0 3] 0 6] [2 [0 3] 0 6] [1 0] 0] [1 0 0] [4 0 1] 1 [[1 [1 0] 0] [1 1 0] [1 [1 0] 0] [1 "
      "[1 0] 0] [1 [1 0] 0] 1 0] [[[0 2] [0 510] [0 14] [1 0 0] [0 62] 0 63] [1 1 0] [1 [1 0] "
      "0] [1 [1 0] 0] [1 [1 0] 0] 1 1] [[[0 2] [0 1.022] [0 14] [1 0 0] [0 62] 0 63] [0 2] [[0 "
      "6] [0 4.094] [0 30] [0 2] [0 126] 0 127] [[0 6] [0 510] [0 30] [1 0 0] [0 126] 0 127] [1 "
      "[1 0] 0] 1 2] [[[0 2] [0 510] [0 14] [1 0 0] [0 62] 0 63] [1 1 0] [1 [1 0] 0] [1 [1 0] "
      "0] [1 [1 0] 0] 1 3] [[[0 2] [0 4.094] [0 14] [1 0 0] [0 62] 0 63] [1 1 0] [1 [1 0] 0] [1 "
      "[1 0] 0] [1 [1 0] 0] 1 4] [[[0 2] [0 510] [0 14] [1 0 0] [0 62] 0 63] [0 2] [1 [1 0] 0] "
      "[[0 6] [0 4.094] [0 30] [1 0 0] [0 126] 0 127] [[0 6] [0 16.382] [[1 2 [0 3] 0 6] 0 30] [1 "
      "0 0] [0 126] 0 127] 1 5] [[[0 2] [0 16.382] [0 14] [1 0 0] [0 62] 0 63] [1 1 0] [1 [1 0] "
      "0] [1 [1 0] 0] [1 [1 0] 0] 1 11] [[[0 2] [0 32.766] [0 14] [1 0 0] [0 62] 0 63] [0 2] [[0 "
      "6] [0 131.070] [0 30] [0 2] [0 126] 0 127] [[0 6] [0 16.382] [0 30] [1 0 0] [0 126] 0 127] "
      "[1 [1 0] 0] 1 12] [[[0 2] [0 16.382] [0 14] [1 0 0] [0 62] 0 63] [1 1 0] [1 [1 0] 0] [1 "
      "[1 0] 0] [1 [1 0] 0] 1 13] [[[0 2] [0 65.535] [0 14] [1 0 0] [0 62] 0 63] [1 1 0] [1 [1 "
      "0] 0] [1 [1 0] 0] [1 [1 0] 0] 1 14] [[0 2] [0 16.382] [0 14] [1 0 0] [0 62] 0 63] [0 2] "
      "[1 [1 0] 0] [[0 6] [0 131.070] [0 30] [1 0 0] [0 126] 0 127] [[0 6] [0 510] [[1 2 [0 3] 0 "
      "6] 0 30] [1 0 0] [0 126] 0 127] 1 15] 2 [0 1] 0 2]" },
    { "analysis, one function finds others without end",
      "[6 [1 0] [1 7] 7 [[1 7 [[2 [0 1] 0 12] 0 1] [1 99] 2 [[0 6] [0 29] 0 15] 0 6] [1 6 [0 "
      "31] [7 [2 [[0 2] [0 31] 1 0] 0 2] 0 0] 8 [2 [[0 2] [0 31] 1 7] 0 2] 6 [0 63] [7 [2 [[0 "
      "6] [[1 99] 0 2] 1 0] 0 6] 0 0] 6 [0 63] [7 [2 [0 1] 0 30] 0 0] 1 5 5] [1 6 [0 63] [7 [2 "
      "[[0 6] [0 2] 1 0] 0 6] 0 0] 6 [0 63] [7 [[2 [0 1] 0 62] 0 1] 0 14] 1 6 6] [1 6 [0 63] [7 "
      "[2 [0 3] 0 14] 0 0] 2 [0 1] 0 30] 4 0 1] 2 [0 1] 0 6]" },
  };
  c3_i ret_i = 1;

  for ( c3_w i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    u3_noun fol = u3v_wish(cas_u[i_w].src_c);
    u3_weak a, b;

    a = _run("u3n ", _nock_n, 0, fol);
    b = _run("u3nc", _nock_nc, 0, fol);

    if ( (u3_none == a) || (u3_none == b) ) {
      fprintf(stderr, "test %s: crashed\r\n", cas_u[i_w].nam_c);
      ret_i = 0;
    }
    else if ( c3n == u3r_sing(a, b) ) {
      fprintf(stderr, "test %s: mismatch\r\n", cas_u[i_w].nam_c);
      u3m_p("u3n ", a);
      u3m_p("u3nc", b);
      ret_i = 0;
    }
    else {
      fprintf(stderr, "test %s: ok\r\n", cas_u[i_w].nam_c);
    }
    _lose(a); _lose(b);
    u3z(fol);
  }

  return ret_i;
}

/* _test_leap(): forks whose branches both take a part of their product
**               from one place of the subject, and what follows reads that
**               part under a hint or a fork; and what follows a hinted
**               expression crashing on a part of its product, which is no
**               crash inside the hint.  Products on samples that run
**               through, the traces of u3n and u3nc on samples that crash,
**               and no crash on a sample whose missing part is never read.
**               Fetches are untyped (.*) so that a sample of any shape
**               reaches them.  Every gate runs once more under !:.
*/
static c3_i
_test_leap(void)
{
  static const struct {
    const c3_c* nam_c;
    const c3_c* src_c;
    const c3_c* sam_c[6];   //  samples, hoon
    c3_t        bad_t[6];   //  whether the sample crashes
  } cas_u[] = {
    { "tail",
      "|=  sam=*\n"
      "=/  new=*\n  ?:  =(0 .*(sam [0 2]))\n    [1 .*(sam [0 3])]\n  sam\n"
      "~|  %after\n[.*(new [0 2]) .*(new [0 14])]\n",
      { "[0 5 6 7]", "[3 5 6 7]", "[0 5 6]", "[3 5]", "7", 0 },
      { 0, 0, 1, 1, 1, 0 } },
    { "chain",
      "|=  sam=*\n=/  old=*  sam\n"
      "=.  old  ?:(=(0 .*(old [0 2])) [1 .*(old [0 3])] old)\n"
      "=.  old  ?:(=(1 .*(old [0 2])) [2 .*(old [0 3])] old)\n"
      "=.  old  ?:(=(2 .*(old [0 2])) [3 .*(old [0 3])] old)\n"
      "~|  %end\n[.*(old [0 2]) .*(old [0 6]) .*(old [0 7])]\n",
      { "[0 5 6]", "[1 5 6]", "[9 5 6]", "[0 5]", "[2 5]", "5" },
      { 0, 0, 0, 1, 1, 1 } },
    { "chain, no hints",
      "|=  sam=*\n=/  old=*  sam\n"
      "=.  old  ?:(=(0 .*(old [0 2])) [1 .*(old [0 3])] old)\n"
      "=.  old  ?:(=(1 .*(old [0 2])) [2 .*(old [0 3])] old)\n"
      "=.  old  ?:(=(2 .*(old [0 2])) [3 .*(old [0 3])] old)\n"
      "?:  =(3 .*(old [0 2]))  [.*(old [0 6]) .*(old [0 7])]\n0\n",
      { "[0 5 6]", "[1 5 6]", "[9 5 6]", "[0 5]", "[9 5]", "5" },
      { 0, 0, 0, 1, 0, 1 } },
    { "whole",
      "|=  sam=*\n"
      "=/  new=*  ?:(=(0 .*(sam [0 2])) [1 .*(sam [0 3])] sam)\n"
      "~|  %after\n[new .*(new [0 6])]\n",
      { "[0 5 6]", "[4 5 6]", "[0 5]", "[4 5]", 0, 0 },
      { 0, 0, 1, 1, 0, 0 } },
    { "moved",
      "|=  sam=*\n"
      "=/  new=*  ?:(=(0 .*(sam [0 2])) [1 .*(sam [0 6])] sam)\n"
      "~|  %after\n.*(new [0 6])\n",
      { "[0 [5 6] 7]", "[4 [5 6] 7]", "[0 5 7]", "[4 5]", 0, 0 },
      { 0, 0, 1, 1, 0, 0 } },
    { "bang",
      "|=  sam=*\n"
      "=/  new=*  ?:(=(0 .*(sam [0 2])) !! sam)\n"
      "~|  %after\n.*(new [0 6])\n",
      { "[1 5 6]", "[0 5 6]", "[1 5]", 0, 0, 0 },
      { 0, 1, 1, 0, 0, 0 } },
    { "edit",
      "|=  sam=[t=@ a=* b=*]\n"
      "=/  new  ?:(=(0 t.sam) sam(t 1) sam)\n"
      "~|  %x\n[t.new .*(a.new [0 3]) b.new]\n",
      { "[0 [5 6] 7]", "[2 [5 6] 7]", "[0 5 7]", "[2 5 7]", 0, 0 },
      { 0, 0, 1, 1, 0, 0 } },
    { "let",
      "|=  sam=*\n"
      "=/  new=*\n  ?:  =(0 .*(sam [0 2]))\n    =/  x=@  (add 1 1)\n"
      "    [x .*(sam [0 3])]\n  sam\n"
      "~|  %after\n.*(new [0 7])\n",
      { "[0 5 6]", "[3 5 6]", "[0 5]", "[3 5]", 0, 0 },
      { 0, 0, 1, 1, 0, 0 } },
    { "under",
      "|=  sam=*\n"
      "=/  new=*  ?:(=(0 .*(sam [0 2])) [1 .*(sam [0 3])] sam)\n"
      "?:  =(1 .*(new [0 2]))\n  ~|  %inner\n  .*(new [0 7])\n0\n",
      { "[0 5 6]", "[3 5]", "[3 5 6]", "[0 5]", "[1 5]", "3" },
      { 0, 0, 0, 1, 1, 1 } },
    { "spot product",
      "!:\n|=  sam=*\n.*(sam [0 6])\n",
      { "5", 0, 0, 0, 0, 0 },
      { 1, 0, 0, 0, 0, 0 } },
    { "mean product",
      "|=  sam=*\n=/  x=*  ~|(%making sam)\n.*(x [0 6])\n",
      { "5", 0, 0, 0, 0, 0 },
      { 1, 0, 0, 0, 0, 0 } },
    { "mean call product",
      "|=  sam=@\n=/  x=*  ~|(%making (cue sam))\n.*(x [0 6])\n",
      { "(jam 5)", 0, 0, 0, 0, 0 },
      { 1, 0, 0, 0, 0, 0 } },
    { "mean cons",
      "|=  sam=*\n=/  x=*  ~|(%making [sam sam])\n.*(x [0 6])\n",
      { "[5 6]", "5", 0, 0, 0, 0 },
      { 0, 1, 0, 0, 0, 0 } },
    { "mean fork",
      "|=  sam=*\n=/  x=*  ~|(%making ?:(=(0 sam) [1 2] sam))\n"
      ".*(x [0 2])\n",
      { "0", "[7 8]", "5", 0, 0, 0 },
      { 0, 0, 1, 0, 0, 0 } },
    { "mean in mean",
      "|=  sam=*\n~|  %outer\n=/  x=*  ~|(%inner sam)\n.*(x [0 2])\n",
      { "[7 8]", "5", 0, 0, 0, 0 },
      { 0, 1, 0, 0, 0, 0 } },
    { "mean inside",
      "|=  sam=*\n=/  x=*  ~|(%making .*(sam [0 6]))\nx\n",
      { "[5 6 7]", "5", 0, 0, 0, 0 },
      { 0, 1, 0, 0, 0, 0 } },
    { "mean callee",
      "|=  sam=*\n=/  f  |=(a=* ~|(%in a))\n.*((f sam) [0 2])\n",
      { "[7 8]", "5", 0, 0, 0, 0 },
      { 0, 1, 0, 0, 0, 0 } },
    { "spot call product",
      "!:\n|=  sam=@\n=/  x=*  (cue sam)\n.*(x [0 6])\n",
      { "(jam 5)", 0, 0, 0, 0, 0 },
      { 1, 0, 0, 0, 0, 0 } },
  };
  c3_i ret_i = 1;
  c3_w i_w, j_w, k_w;

  for ( i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    //  once as it is, once under !: if it isn't already
    //
    for ( k_w = 0; k_w < 2; k_w++ ) {
      c3_c src_c[1024];

      if ( k_w && !strncmp(cas_u[i_w].src_c, "!:", 2) ) {
        continue;
      }
      snprintf(src_c, sizeof(src_c), "%s%s", k_w ? "!:\n" : "",
               cas_u[i_w].src_c);

      for ( j_w = 0; (j_w < 6) && cas_u[i_w].sam_c[j_w]; j_w++ ) {
        u3_noun cor = _gate(src_c, u3v_wish(cas_u[i_w].sam_c[j_w]));
        u3_noun fol = u3nq(9, 2, 0, 1);
        c3_c    nam_c[96];

        snprintf(nam_c, sizeof(nam_c), "leap %s%s, %s%s", cas_u[i_w].nam_c,
                 k_w ? ", spots" : "", cas_u[i_w].sam_c[j_w],
                 cas_u[i_w].bad_t[j_w] ? ", crash" : "");
        ret_i = ( cas_u[i_w].bad_t[j_w]
                  ? _test_crash(nam_c, cor, fol, 0)
                  : _test(nam_c, cor, fol, 1) )
             && ret_i;
      }
    }
  }

  return ret_i;
}

/* _test_switch(): a switch of six cases, which the library turns into a
**                 binary search: over the head of a tagged union, over a
**                 union of atoms, on an untyped noun with a default, and
**                 a chain of plain compares of one register with a default
**                 and a repeated target; on samples of the first case, of
**                 a middle one and of the last, and for the untyped ones
**                 on what takes the default: another atom, a cell, an
**                 indirect atom, 0.
*/
static c3_i
_test_switch(void)
{
  static const struct {
    const c3_c* nam_c;
    const c3_c* src_c;
    const c3_c* sam_c[7];   //  samples, hoon
  } cas_u[] = {
    { "head",
      "|=  x=$%([%a p=@] [%b p=@] [%c p=@] [%d p=@] [%e p=@] [%f p=@])\n"
      "?-  -.x\n  %a  1\n  %b  2\n  %c  3\n  %d  4\n  %e  5\n  %f  6\n"
      "==\n",
      { "[%a 7]", "[%c 7]", "[%f 7]", 0, 0, 0, 0 } },
    { "atoms",
      "|=  x=?(%a %b %c %d %e %f)\n"
      "?-  x\n  %a  1\n  %b  2\n  %c  3\n  %d  4\n  %e  5\n  %f  6\n"
      "==\n",
      { "%a", "%d", "%f", 0, 0, 0, 0 } },
    { "noun",
      "|=  x=*\n"
      "?+  x  0\n  [%a *]  1\n  [%b *]  2\n  [%c *]  3\n  [%d *]  4\n"
      "  [%e *]  5\n  [%f *]  6\n==\n",
      { "[%a 7]", "[%f 7]", "[%z 7]", "5", "[[1 2] 3]", 0, 0 } },
    { "plain",
      "|=  x=*\n"
      "?+  x  0\n  %a  1\n  %b  2\n  %c  1\n  %d  4\n  %e  5\n  %f  6\n"
      "==\n",
      { "%a", "%c", "%f", "%z", "[1 2]", "0x1.0000.0000.0000.0000", "0" } },
  };
  c3_i ret_i = 1;
  c3_w i_w, j_w;

  for ( i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    for ( j_w = 0; (j_w < 7) && cas_u[i_w].sam_c[j_w]; j_w++ ) {
      c3_c nam_c[64];

      snprintf(nam_c, sizeof(nam_c), "switch %s, %s", cas_u[i_w].nam_c,
               cas_u[i_w].sam_c[j_w]);
      ret_i = _test(nam_c, _gate(cas_u[i_w].src_c,
                                 u3v_wish(cas_u[i_w].sam_c[j_w])),
                    u3nq(9, 2, 0, 1), 1)
           && ret_i;
    }
  }

  return ret_i;
}

/* _test_entry(): an arm is entered with the parts of its subject that it
**                reads, also the ones it reads under a hint that keeps a
**                trace frame, or past one, or past a call that may
**                crash.  A caller that has to take a noun apart for them
**                tries: a noun that is not a cell goes whole to the
**                subject version of the arm, which crashes where u3n
**                does, with its frames, or does not.  The arms recur,
**                so they are not inlined; the second part of the sample
**                is jammed, so the caller knows no shape of it.  Products
**                on samples that run through, the traces of u3n and u3nc
**                on samples that crash.  A trap's arm reads its
**                parts only when the trace is rendered: one pushed on
**                a branch takes nothing apart with a crash.  Nor does a
**                branch that makes an argument, before the code that
**                runs after it.  The last cases take the fallback and
**                come back from it: the part that is tried is read by a
**                trap's arm only, so the subject version returns where
**                the noun is an atom, a pair that the argument version
**                returns in parts, to the middle of the caller, to a
**                tail call and with spots on; with another head in the
**                sample it reads the part after all and crashes late.
*/
static c3_i
_test_entry(void)
{
  static const struct {
    const c3_c* nam_c;
    const c3_c* src_c;
    const c3_c* sam_c[5];   //  samples, hoon
    c3_t        bad_t[5];   //  whether the sample crashes
  } cas_u[] = {
    { "read under a hint",
      "=>  |%\n"
      "    ++  g\n"
      "      |=  [x=* s=*]\n"
      "      ^-  *\n"
      "      ~|  %in-g\n"
      "      =/  h  .*(s [0 2])\n"
      "      ?:  =(0 x)  h\n"
      "      $(x .*(x [0 3]))\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "(g -.p (cue +.p))\n",
      { "[0 (jam [7 8])]", "[[1 0] (jam [7 8])]", "[0 (jam 5)]", "[[1 0] (jam 5)]", 0 },
      { 0, 0, 1, 1, 0 } },
    { "hint in the callee",
      "=>  |%\n"
      "    ++  f\n"
      "      |=  [x=* s=*]\n"
      "      ^-  *\n"
      "      ?:  =(0 x)  .*(s [0 2])\n"
      "      (g x s)\n"
      "    ++  g\n"
      "      |=  [x=* s=*]\n"
      "      ^-  *\n"
      "      ~|  %in-g\n"
      "      (f .*(x [0 3]) s)\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "(f -.p (cue +.p))\n",
      { "[0 (jam [7 8])]", "[[1 0] (jam [7 8])]", "[0 (jam 5)]", "[[1 0] (jam 5)]", "[5 (jam [7 8])]" },
      { 0, 0, 1, 1, 1 } },
    { "hint around the call",
      "=>  |%\n"
      "    ++  f\n"
      "      |=  [x=* s=*]\n"
      "      ^-  *\n"
      "      ?:  =(0 x)  .*(s [0 2])\n"
      "      ~|  %rec\n"
      "      (f .*(x [0 3]) s)\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "(f -.p (cue +.p))\n",
      { "[[1 0] (jam [7 8])]", "[0 (jam 5)]", "[[1 0] (jam 5)]", "[[1 1 0] (jam 5)]", 0 },
      { 0, 1, 1, 1, 0 } },
    { "read under a hint on one branch",
      "=>  |%\n"
      "    ++  f\n"
      "      |=  [x=* s=*]\n"
      "      ^-  *\n"
      "      ?:  =(0 x)  ~|(%leaf .*(s [0 2]))\n"
      "      (f .*(x [0 3]) s)\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "(f -.p (cue +.p))\n",
      { "[[1 0] (jam [7 8])]", "[0 (jam 5)]", "[[1 0] (jam 5)]", 0, 0 },
      { 0, 1, 1, 0, 0 } },
    { "read past a hint",
      "=>  |%\n"
      "    ++  h\n"
      "      |=  [x=* s=*]\n"
      "      ^-  *\n"
      "      =/  y  ~|(%step .*(x [0 3]))\n"
      "      =/  k  |-(?:(=(0 y) 0 $(y 0)))\n"
      "      [k .*(s [0 2])]\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "(h -.p (cue +.p))\n",
      { "[[1 0] (jam [7 8])]", "[5 (jam 5)]", "[[1 0] (jam 5)]", "[5 (jam [7 8])]", 0 },
      { 0, 1, 1, 1, 0 } },
    { "hint before the call",
      "=>  |%\n"
      "    ++  f\n"
      "      |=  [x=* s=*]\n"
      "      ^-  *\n"
      "      ?:  =(0 x)  .*(s [0 2])\n"
      "      =/  y  ~|(%step .*(x [0 3]))\n"
      "      (f y s)\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "(f -.p (cue +.p))\n",
      { "[[1 0] (jam [7 8])]", "[5 (jam 5)]", "[[1 0] (jam 5)]", 0, 0 },
      { 0, 1, 1, 0, 0 } },
    { "read past a call",
      "=>  |%\n"
      "    ++  k\n"
      "      |=  x=*\n"
      "      ^-  *\n"
      "      ~|  %in-k\n"
      "      =/  y  .*(x [0 3])\n"
      "      ?:  =(0 y)  y\n"
      "      $(x y)\n"
      "    ++  h\n"
      "      |=  [x=* s=*]\n"
      "      ^-  *\n"
      "      [(k x) .*(s [0 2])]\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "(h -.p (cue +.p))\n",
      { "[[1 0] (jam [7 8])]", "[5 (jam 5)]", "[[1 0] (jam 5)]", 0, 0 },
      { 0, 1, 1, 0, 0 } },
    { "parts of a trap",
      "=>  |%\n"
      "    ++  f\n"
      "      |=  [x=* s=*]\n"
      "      ^-  *\n"
      "      ~|  .*(s [0 2])\n"
      "      ?:  =(0 x)  7\n"
      "      $(x .*(x [0 3]))\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "(f -.p (cue +.p))\n",
      { "[0 (jam 5)]", "[[1 0] (jam 5)]", "[[1 0] (jam [7 8])]", "[5 (jam 5)]", "[5 (jam [7 8])]" },
      { 0, 0, 0, 1, 1 } },
    { "no hints",
      "=>  |%\n"
      "    ++  f\n"
      "      |=  [x=* s=*]\n"
      "      ^-  *\n"
      "      ?:  =(0 x)  .*(s [0 2])\n"
      "      (f .*(x [0 3]) s)\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "~|  %outer\n"
      "(f -.p (cue +.p))\n",
      { "[[1 0] (jam [7 8])]", "[0 (jam 5)]", "[[1 0] (jam 5)]", "[5 (jam 5)]", "[[1 5] (jam [7 8])]" },
      { 0, 1, 1, 1, 1 } },
    { "field of a loop",
      "=>  |%\n"
      "    ++  miss\n"
      "      |=  [a=* b=*]\n"
      "      ^-  *\n"
      "      (dext a b)\n"
      "    ++  dext\n"
      "      |=  [sut=* tal=*]\n"
      "      ^-  *\n"
      "      ?@  sut  .*(tal [0 7])\n"
      "      =/  yed=*  +.sut\n"
      "      |-  ^-  *\n"
      "      ?@  yed  .*(tal [0 7])\n"
      "      =.  tal  [.*(tal [0 2]) .*(tal [0 6]) ^$(sut -.yed)]\n"
      "      $(yed +.yed)\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "~|  %outer\n"
      "(miss -.p (cue +.p))\n",
      { "[0 (jam [3 4 5])]", "[[1 [2 3] 4] (jam [3 4 5])]", "[[1 2] (jam 5)]", "[0 (jam [3 4])]", "[[1 2] (jam [3 4])]" },
      { 0, 0, 1, 1, 1 } },
    { "field of a loop, spots",
      "!:\n"
      "=>  |%\n"
      "    ++  miss\n"
      "      |=  [a=* b=*]\n"
      "      ^-  *\n"
      "      (dext a b)\n"
      "    ++  dext\n"
      "      |=  [sut=* tal=*]\n"
      "      ^-  *\n"
      "      ?@  sut  .*(tal [0 7])\n"
      "      =/  yed=*  +.sut\n"
      "      |-  ^-  *\n"
      "      ?@  yed  .*(tal [0 7])\n"
      "      =.  tal  [.*(tal [0 2]) .*(tal [0 6]) ^$(sut -.yed)]\n"
      "      $(yed +.yed)\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "(miss -.p (cue +.p))\n",
      { "[0 (jam [3 4 5])]", "[[1 [2 3] 4] (jam [3 4 5])]", "[[1 2] (jam 5)]", "[0 (jam [3 4])]", "[[1 2] (jam [3 4])]" },
      { 0, 0, 1, 1, 1 } },
    { "parts of a trap on a branch",
      "=>  |%\n"
      "    ++  f\n"
      "      |=  [x=* s=*]\n"
      "      ^-  *\n"
      "      ?:  =(0 x)  7\n"
      "      ~|  .*(s [0 2])\n"
      "      ?:  =(1 x)  8\n"
      "      $(x .*(x [0 3]))\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "(f -.p (cue +.p))\n",
      { "[1 (jam 5)]", "[[1 0] (jam 5)]", "[[1 1] (jam [7 8])]", "[5 (jam 5)]", "[5 (jam [7 8])]" },
      { 0, 0, 0, 1, 1 } },
    { "argument made by a conditional",
      "=>  |%\n"
      "    ++  g\n"
      "      |=  [x=* s=*]\n"
      "      ^-  *\n"
      "      ~|  %in-g\n"
      "      =/  h  .*(s [0 2])\n"
      "      ?:  =(0 x)  h\n"
      "      $(x .*(x [0 3]))\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "=/  c  (cue +.p)\n"
      "(g -.p ?:(=(0 -.p) c [7 .*(c [0 3])]))\n",
      { "[[1 0] (jam [5 6])]", "[0 (jam [7 8])]", "[0 (jam 5)]", "[[1 0] (jam 5)]", 0 },
      { 0, 0, 1, 1, 0 } },
    { "hint past a conditional argument",
      "=>  |%\n"
      "    ++  g\n"
      "      |=  [s=* x=*]\n"
      "      ^-  *\n"
      "      =/  h  .*(s [0 2])\n"
      "      ?:  =(0 x)  h\n"
      "      $(x .*(x [0 3]))\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "=/  c  (cue +.p)\n"
      "(g ?:(=(0 -.p) c [7 8]) ~|(%arg .*(c [0 3])))\n",
      { "[0 (jam [5 0])]", "[1 (jam [5 1 0])]", "[0 (jam 5)]", "[1 (jam 5)]", 0 },
      { 0, 0, 1, 1, 0 } },
    { "fallback that returns, a pair",
      "=>  |%\n"
      "    ++  g\n"
      "      |=  [x=* s=*]\n"
      "      ^-  [* *]\n"
      "      ~|  .*(s [0 2])\n"
      "      ?:  =(0 x)  [7 x]\n"
      "      ?:  =(1 x)  [.*(s [0 2]) x]\n"
      "      $(x .*(x [0 3]))\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "=/  r  (g -.p (cue +.p))\n"
      "[+.r -.r 9]\n",
      { "[0 (jam 5)]", "[[2 0] (jam 5)]", "[0 (jam [3 4])]", "[1 (jam [3 4])]", "[1 (jam 5)]" },
      { 0, 0, 0, 0, 1 } },
    { "fallback that returns, its product taken apart",
      "=>  |%\n"
      "    ++  g\n"
      "      |=  [x=* s=*]\n"
      "      ^-  [* *]\n"
      "      ~|  .*(s [0 2])\n"
      "      ?:  =(0 .*(x [0 2]))  [x 7]\n"
      "      $(x .*(x [0 3]))\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "=/  r  (g -.p (cue +.p))\n"
      "[.*(-.r [0 3]) +.r]\n",
      { "[[0 5] (jam 9)]", "[[1 0 6] (jam 9)]", "[[0 5] (jam [3 4])]", "[5 (jam 9)]", "[[1 5] (jam [3 4])]" },
      { 0, 0, 0, 1, 1 } },
    { "fallback that returns, a tail call",
      "=>  |%\n"
      "    ++  g\n"
      "      |=  [x=* s=*]\n"
      "      ^-  [* *]\n"
      "      ~|  .*(s [0 2])\n"
      "      ?:  =(0 x)  [7 x]\n"
      "      ?:  =(1 x)  [.*(s [0 2]) x]\n"
      "      $(x .*(x [0 3]))\n"
      "    ++  k\n"
      "      |=  [x=* s=*]\n"
      "      ^-  [* *]\n"
      "      ?:  =(7 x)  [1 2]\n"
      "      ?:  =(8 x)  $(x 7)\n"
      "      (g x s)\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "=/  r  (k -.p (cue +.p))\n"
      "[+.r -.r]\n",
      { "[0 (jam 5)]", "[7 (jam 5)]", "[8 (jam 5)]", "[1 (jam [3 4])]", "[1 (jam 5)]" },
      { 0, 0, 0, 0, 1 } },
    { "fallback that returns, spots",
      "!:\n"
      "=>  |%\n"
      "    ++  g\n"
      "      |=  [x=* s=*]\n"
      "      ^-  [* *]\n"
      "      ~|  .*(s [0 2])\n"
      "      ?:  =(0 x)  [7 x]\n"
      "      ?:  =(1 x)  [.*(s [0 2]) x]\n"
      "      $(x .*(x [0 3]))\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "=/  r  (g -.p (cue +.p))\n"
      "[+.r -.r 9]\n",
      { "[0 (jam 5)]", "[[2 0] (jam 5)]", "[0 (jam [3 4])]", "[1 (jam [3 4])]", "[1 (jam 5)]" },
      { 0, 0, 0, 0, 1 } },
    { "read on one branch only",
      "=>  |%\n"
      "    ++  g\n"
      "      |=  [x=* s=*]\n"
      "      ^-  [* *]\n"
      "      ?:  =(0 x)  [7 x]\n"
      "      ?:  =(1 x)  [~|(%leaf .*(s [0 2])) x]\n"
      "      $(x .*(x [0 3]))\n"
      "    --\n"
      "|=  n=*\n"
      "=/  p  ;;([* @] n)\n"
      "=/  r  (g -.p (cue +.p))\n"
      "[+.r -.r 9]\n",
      { "[0 (jam 5)]", "[[2 0] (jam 5)]", "[1 (jam [3 4])]", "[1 (jam 5)]", 0 },
      { 0, 0, 0, 1, 0 } },
  };
  c3_i ret_i = 1;
  c3_w i_w, j_w;

  for ( i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    for ( j_w = 0; (j_w < 5) && cas_u[i_w].sam_c[j_w]; j_w++ ) {
      u3_noun cor = _gate(cas_u[i_w].src_c, u3v_wish(cas_u[i_w].sam_c[j_w]));
      u3_noun fol = u3nq(9, 2, 0, 1);
      c3_c    nam_c[96];

      snprintf(nam_c, sizeof(nam_c), "entry %s, %s%s", cas_u[i_w].nam_c,
               cas_u[i_w].sam_c[j_w], cas_u[i_w].bad_t[j_w] ? ", crash" : "");
      ret_i = ( cas_u[i_w].bad_t[j_w]
                ? _test_crash(nam_c, cor, fol, 0)
                : _test(nam_c, cor, fol, 1) )
           && ret_i;
    }
  }

  return ret_i;
}

/* _trace_tag(): the tag of a frame of a raw trace, a deferred or constant
**               %mean of compiled nock as %mean.
*/
static u3_noun
_trace_tag(u3_noun fam)
{
  u3_noun tag = u3h(fam);

  return ( (c3__meaf == tag) || (c3__meac == tag) ) ? c3__mean : tag;
}

/* _trace_both(): crash [bus fol] under u3n and u3nc and compare the raw
**                traces frame by frame: as many frames, each with the
**                tag of its peer, a %mean rendering to the same tank and
**                any other frame the same noun; and the two rendered
**                whole.  For u3m_soft().  Produces ~ if a run didn't
**                crash, else [ok frames-u3n frames-u3nc first-difference].
*/
static u3_noun
_trace_both(u3_noun arg)
{
  u3_noun bus, fol, i, j, pro;
  u3_weak tan, tac;
  c3_d    lan_d = 0, lac_d = 0, dif_d = 0;
  c3_o    ok_o  = c3y;

  u3x_cell(arg, &bus, &fol);

  tan = _crash(u3n_nock_on, bus, fol);
  tac = _crash(u3nc_nock_on, bus, fol);

  if ( (u3_none == tan) || (u3_none == tac) ) {
    if ( u3_none != tan ) u3z(tan);
    if ( u3_none != tac ) u3z(tac);
    u3z(arg);
    return u3_nul;
  }

  for ( i = tan; u3_nul != i; i = u3t(i) ) lan_d++;
  for ( j = tac; u3_nul != j; j = u3t(j) ) lac_d++;

  if ( lan_d != lac_d ) {
    ok_o = c3n;
  }

  for ( i = tan, j = tac;
        (c3y == ok_o) && (u3_nul != i);
        i = u3t(i), j = u3t(j), dif_d++ )
  {
    u3_noun a = u3h(i), b = u3h(j);

    if ( _trace_tag(a) != _trace_tag(b) ) {
      ok_o = c3n;
    }
    else if ( c3__mean != _trace_tag(a) ) {
      ok_o = u3r_sing(a, b);
    }
    else {
      u3_noun ren = u3t_mook(u3nc(u3k(a), u3_nul));
      u3_noun rec = u3t_mook(u3nc(u3k(b), u3_nul));

      ok_o = u3r_sing(ren, rec);
      u3z(ren); u3z(rec);
    }
    if ( c3n == ok_o ) {
      break;
    }
  }

  if ( c3y == ok_o ) {
    u3_noun ren = u3t_mook(u3k(tan));
    u3_noun rec = u3t_mook(u3k(tac));

    ok_o = u3r_sing(ren, rec);
    u3z(ren); u3z(rec);
  }

  pro = u3nq(ok_o, u3i_chub(lan_d), u3i_chub(lac_d), u3i_chub(dif_d));
  u3z(tan); u3z(tac);
  u3z(arg);
  return pro;
}

/* _test_trace(): [bus fol] crashes, and the trace of compiled nock is
**                that of u3n, frame for frame (_trace_both()).  TRANSFERS.
*/
static c3_i
_test_trace(const c3_c* nam_c, u3_noun bus, u3_noun fol)
{
  u3_noun gon = u3m_soft(0, _trace_both, u3nc(bus, fol));
  c3_i    ret_i = 0;

  if ( 0 != u3h(gon) ) {
    u3_pier_punt_goof(nam_c, gon);
    fprintf(stderr, "test %s: failed\r\n", nam_c);
    return 0;
  }

  if ( u3_nul == u3t(gon) ) {
    fprintf(stderr, "test %s: no crash\r\n", nam_c);
  }
  else {
    u3_noun ok, lan, lac, dif;

    u3x_qual(u3t(gon), &ok, &lan, &lac, &dif);
    if ( c3y == ok ) {
      fprintf(stderr, "test %s: ok (%" PRIu64 " frames)\r\n", nam_c,
              u3r_chub(0, lan));
      ret_i = 1;
    }
    else {
      fprintf(stderr, "test %s: traces differ: u3n %" PRIu64 " frames, u3nc %"
                      PRIu64 ", first difference at %" PRIu64 "\r\n", nam_c,
              u3r_chub(0, lan), u3r_chub(0, lac), u3r_chub(0, dif));
    }
  }

  u3z(gon);
  return ret_i;
}

/* _tax_kept(): run [bus fol] compiled with a frame on the trace stack:
**              whether the trace stack is the same noun after.  For
**              u3m_soft().
*/
static u3_noun
_tax_kept(u3_noun arg)
{
  u3_noun bus, fol, tax, pro;
  c3_o    ok_o;

  u3x_cell(arg, &bus, &fol);
  u3t_push(u3nc(c3__lose, u3i_string("the frame before")));
  tax = u3R->bug.tax;

  pro  = u3nc_nock_on(u3k(bus), u3k(fol));
  ok_o = __(tax == u3R->bug.tax);

  u3t_drop();
  u3z(pro);
  u3z(arg);
  return ok_o;
}

/* _test_kept(): [bus fol] runs through compiled, and leaves the trace
**               stack as it found it.  TRANSFERS.
*/
static c3_i
_test_kept(const c3_c* nam_c, u3_noun bus, u3_noun fol)
{
  u3_noun gon   = u3m_soft(0, _tax_kept, u3nc(bus, fol));
  c3_i    ret_i = (0 == u3h(gon)) && (c3y == u3t(gon));

  if ( 0 != u3h(gon) ) {
    u3_pier_punt_goof(nam_c, gon);
  }
  else {
    u3z(gon);
  }
  fprintf(stderr, "test %s: %s\r\n", nam_c, ret_i ? "ok" : "failed");
  return ret_i;
}

/* _test_tail(): the calls made tail calls (_nc_tails() in nock-compile.c):
**               those whose product is only consed, as a tail, as a head,
**               under two conses, in a mutual recursion, in a tree,
**               through another function, a jet and a memoized call, with
**               a half made after the call (left alone), a million deep;
**               those inside trace hints, in code compiled with !:, a
**               million deep; both at once; the indirect call in tail
**               position, of a gate picked at run time so that the
**               analysis cannot know it.  Each against u3n; then the
**               trace of a crash inside a chain of them against u3n's,
**               frame for frame: deep in a loop, in a mutual recursion,
**               through a memoized call, through a jet that runs nock
**               (+mule, +mock, whose products are the traces), with traps
**               pushed as their arms; and the trace stack after a run
**               that returns.
*/
static c3_i
_test_tail(void)
{
#define _tail_list                                                              \
  "=/  l=(list @)\n"                                                            \
  "  =|  l=(list @)\n"                                                          \
  "  |-  ^-  (list @)\n"                                                        \
  "  ?:  =(0 n)  l\n"                                                           \
  "  $(n (dec n), l [n l])\n"
#define _tail_evod                                                              \
  "=<  (even n)\n"                                                              \
  "|%\n"                                                                        \
  "++  even  |=(a=@ ^-(* ?:(=(0 a) ~ [%e (odd (dec a))])))\n"                   \
  "++  odd   |=(a=@ ^-(* ?:(=(0 a) ~ [%o a (even (dec a))])))\n"                \
  "--\n"
#define _tail_evod_dies                                                         \
  "=<  (even n)\n"                                                              \
  "|%\n"                                                                        \
  "++  even  |=(a=@ ^-(* ?:(=(0 a) !! (odd (dec a)))))\n"                       \
  "++  odd   |=(a=@ ^-(* ?:(=(0 a) !! [%o a (even (dec a))])))\n"               \
  "--\n"
  static const struct {
    const c3_c* nam_c;
    const c3_c* src_c;
    c3_w        sam_w;
    c3_y        how_y;    //  0: against u3n; 1: the trace of its crash;
                          //  2: 0, and the trace stack kept
  } cas_u[] = {
    { "cons",
      "|=  n=@\n" _tail_list
      "|-  ^-  (list @)\n?~  l  ~\n[+(i.l) $(l t.l)]\n",
      1000, 0 },
    { "cons, a million",
      "|=  n=@\n" _tail_list
      "=/  m=(list @)\n  |-  ^-  (list @)\n  ?~  l  ~\n  [+(i.l) $(l t.l)]\n"
      "(lent m)\n",
      1000000, 0 },
    { "cons, shared",
      "|=  n=@\n" _tail_list
      "=/  f  |=(l=(list @) ^-((list @) ?~(l ~ [+(i.l) $(l t.l)])))\n"
      "[(f l) (f l) l]\n",
      1000, 0 },
    { "cons, end",
      "|=  n=@\n" _tail_list
      "|-  ^-  *\n?~  l  n\n[+(i.l) $(l t.l)]\n",
      1000, 0 },
    { "cons, head",
      "|=  n=@\n" _tail_list
      "|-  ^-  *\n?~  l  ~\n[$(l t.l) i.l]\n",
      1000, 0 },
    { "cons, two",
      "|=  n=@\n" _tail_list
      "|-  ^-  *\n?~  l  ~\n[i.l +(i.l) $(l t.l)]\n",
      1000, 0 },
    { "cons, two, head",
      "|=  n=@\n" _tail_list
      "|-  ^-  *\n?~  l  ~\n[[i.l $(l t.l)] i.l]\n",
      1000, 0 },
    { "cons, three",
      "|=  n=@\n" _tail_list
      "|-  ^-  *\n?~  l  ~\n[i.l [$(l t.l) 7] 8]\n",
      1000, 0 },
    { "cons, late half",
      "|=  n=@\n" _tail_list
      "|-  ^-  *\n?~  l  ~\n[$(l t.l) [i.l 7]]\n",
      1000, 0 },
    { "cons, mutual",
      "|=  n=@\n" _tail_evod,
      1001, 0 },
    { "cons, tree",
      "|=  n=@\n" _tail_list
      "=/  t=*  [l [l 3] l]\n"
      "|-  ^-  *\n?@  t  +(t)\n[$(t -.t) $(t +.t)]\n",
      300, 0 },
    { "cons, other function and jet",
      "|=  n=@\n" _tail_list
      "=/  g  |=(a=(list @) ^-((list @) (weld a a)))\n"
      "=/  f  |=(a=(list @) ^-((list @) [0 1 (g a)]))\n"
      "(f l)\n",
      1000, 0 },
    { "cons, memoized",
      "|=  n=@\n" _tail_list
      "=/  g  |=(a=(list @) ^-((list @) ?~(a ~ [+(i.a) $(a t.a)])))\n"
      "=/  f  |=(a=(list @) ^-((list @) [0 (g a)]))\n"
      "=/  h  |=(a=(list @) ^-((list @) ?~(a ~ [i.a ~+($(a t.a))])))\n"
      "[~+((f l)) ~+((f l)) ~+((g l)) (h (scag 50 l))]\n",
      1000, 0 },
    { "nok",
      "|=  n=@\n"
      "=/  step\n"
      "  |=  [fs=(list *) n=@]\n"
      "  ^-  *\n"
      "  ?:  =(0 n)  [7 fs]\n"
      "  =/  f  (snag (mod n 2) fs)\n"
      "  .*([f fs (dec n)] [9 2 10 [6 0 3] 0 2])\n"
      "(step ~[step step] n)\n",
      1000, 0 },
    { "nok, a million",
      "|=  n=@\n"
      "=/  step\n"
      "  |=  [fs=(list *) n=@]\n"
      "  ^-  *\n"
      "  ?:  =(0 n)  7\n"
      "  =/  f  (snag (mod n 2) fs)\n"
      "  .*([f fs (dec n)] [9 2 10 [6 0 3] 0 2])\n"
      "(step ~[step step] n)\n",
      1000000, 0 },
    { "nok, the same noun twice",
      "|=  n=@\n"
      "=/  go  |=(a=* ^-(* .*(a a)))\n"
      "(go (snag (mod n 2) `(list *)`~[[1 n 42] [1 n 43]]))\n",
      5, 0 },
    { "hint",
      "!:\n|=  n=@\n=/  a=@  0\n|-  ^-  @\n?:  =(0 n)  a\n"
      "$(n (dec n), a (add a n))\n",
      1000, 2 },
    { "hint, a million",
      "!:\n|=  n=@\n=/  a=@  0\n|-  ^-  @\n?:  =(0 n)  a\n"
      "$(n (dec n), a (add a n))\n",
      1000000, 2 },
    { "hint, cons",
      "!:\n|=  n=@\n" _tail_list
      "|-  ^-  (list @)\n?~  l  ~\n[+(i.l) $(l t.l)]\n",
      1000, 2 },
    { "hint, cons, a million",
      "!:\n|=  n=@\n" _tail_list
      "=/  m=(list @)\n  |-  ^-  (list @)\n  ?~  l  ~\n  [+(i.l) $(l t.l)]\n"
      "(lent m)\n",
      1000000, 2 },
    { "hint, cons, late half",
      "!:\n|=  n=@\n" _tail_list
      "|-  ^-  *\n?~  l  ~\n[$(l t.l) [i.l 7]]\n",
      1000, 2 },
    { "hint, mutual",
      "!:\n|=  n=@\n" _tail_evod,
      1001, 2 },
    { "hint, memoized",
      "!:\n|=  n=@\n"
      "=/  f  |=(a=@ ^-(@ ?:(=(0 a) 7 $(a (dec a)))))\n"
      "[~+((f n)) ~+((f n))]\n",
      1000, 2 },
    { "hint, traps",
      "|=  n=@\n|-  ^-  @\n~>  %mean.|.(leaf+(scow %ud n))\n~_  leaf+\"foo\"\n"
      "?:  =(n 0)  7\n$(n (dec n))\n",
      1000, 2 },
    { "hint, +mule",
      "!:\n|=  n=@\n"
      "=/  f  |=(a=@ ^-(@ ?:(=(0 a) 7 $(a (dec a)))))\n"
      "=/  g  |=(a=@ ^-(@ ?:(=(0 a) !! $(a (dec a)))))\n"
      "=/  r=(list *)  ~\n"
      "|-  ^-  (list *)\n"
      "?:  =(0 n)  r\n"
      "$(n (dec n), r [(mule |.((f 9))) (mule |.((g 9))) r])\n",
      20, 2 },
    { "trace, loop",
      "!:\n|=  n=@\n|-  ^-  @\n?:  =(0 n)  !!\n$(n (dec n))\n",
      100, 1 },
    { "trace, loop, 3.000",
      "!:\n|=  n=@\n|-  ^-  @\n?:  =(0 n)  !!\n$(n (dec n))\n",
      3000, 1 },
    { "trace, cons",
      "!:\n|=  n=@\n" _tail_list
      "|-  ^-  (list @)\n?~  l  !!\n[+(i.l) $(l t.l)]\n",
      300, 1 },
    { "trace, mutual",
      "!:\n|=  n=@\n" _tail_evod_dies,
      301, 1 },
    { "trace, memoized",
      "!:\n|=  n=@\n"
      "=/  f  |=(a=@ ^-(@ ?:(=(0 a) !! $(a (dec a)))))\n"
      "=/  g  |=(a=@ ^-(@ ?:(=(0 a) 7 $(a (dec a)))))\n"
      "[~+((g n)) ~+((g n)) ~+((f n))]\n",
      300, 1 },
    { "trace, traps",
      "|=  n=@\n|-  ^-  @\n~>  %mean.|.(leaf+(scow %ud n))\n~_  leaf+\"foo\"\n"
      "?:  =(n 0)  !!\n$(n (dec n))\n",
      300, 1 },
    { "trace, traps, spots",
      "!:\n|=  n=@\n|-  ^-  @\n~>  %mean.|.(leaf+(scow %ud n))\n"
      "?:  =(n 0)  !!\n$(n (dec n))\n",
      300, 1 },
    { "trace, after +mule",
      "!:\n|=  n=@\n"
      "=/  f  |=(a=@ ^-(@ ?:(=(0 a) 7 $(a (dec a)))))\n"
      "=/  g  |=(a=@ ^-(@ ?:(=(0 a) !! $(a (dec a)))))\n"
      "|-  ^-  @\n"
      "?:  =(0 n)  (g 5)\n"
      "=/  r  [(mule |.((f 9))) (mule |.((g 9)))]\n"
      "$(n (dec n))\n",
      20, 1 },
  };
#undef _tail_list
#undef _tail_evod
#undef _tail_evod_dies
  c3_i ret_i = 1;
  c3_w i_w;

  for ( i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    u3_noun fol = u3nq(9, 2, 0, 1);
    c3_c    nam_c[64];

    snprintf(nam_c, sizeof(nam_c), "tail %s", cas_u[i_w].nam_c);

    if ( 1 == cas_u[i_w].how_y ) {
      ret_i = _test_trace(nam_c, _gate(cas_u[i_w].src_c, cas_u[i_w].sam_w), fol)
           && ret_i;
      continue;
    }

    ret_i = _test(nam_c, _gate(cas_u[i_w].src_c, cas_u[i_w].sam_w), u3k(fol), 1)
         && ret_i;

    if ( 2 == cas_u[i_w].how_y ) {
      snprintf(nam_c, sizeof(nam_c), "tail %s: trace stack", cas_u[i_w].nam_c);
      ret_i = _test_kept(nam_c, _gate(cas_u[i_w].src_c, cas_u[i_w].sam_w),
                         u3k(fol))
           && ret_i;
    }
    u3z(fol);
  }

  //  a call under twenty spots, one for each =/ before it: more hints
  //  open than a nibble counts
  //
  {
    c3_c    src_c[2048], *out_c = src_c;
    u3_noun fol = u3nq(9, 2, 0, 1);

    out_c += sprintf(out_c, "!:\n|=  n=@\n|-  ^-  @\n?:  =(0 n)  %s\n"
                            "=/  a0  n\n", "7");
    for ( i_w = 1; i_w < 20; i_w++ ) {
      out_c += sprintf(out_c, "=/  a%u  a%u\n", (unsigned)i_w,
                       (unsigned)(i_w - 1));
    }
    sprintf(out_c, "$(n (dec a19))\n");

    ret_i = _test("tail hint, twenty", _gate(src_c, 300), u3k(fol), 1)
         && ret_i;
    ret_i = _test_kept("tail hint, twenty: trace stack", _gate(src_c, 300),
                       u3k(fol))
         && ret_i;

    //  the same crashing: !! for the 7
    //
    {
      c3_c* sev_c = strstr(src_c, "  7\n");
      memmove(sev_c + 4, sev_c + 3, strlen(sev_c + 3) + 1);
      memcpy(sev_c, "  !!", 4);
    }
    ret_i = _test_trace("tail trace, twenty", _gate(src_c, 100), fol) && ret_i;
  }

  return ret_i;
}


/* _test_ska(): the %ska hint runs its formula compiled, from u3n: the
**              raw trace of a crash inside it carries a deferred %mean
**              frame, which only compiled nock pushes.  (The trap sits
**              in a called gate: the analysis defers a %mean trap of a
**              callee, not one of the entry function itself.)  Not
**              inside the +mink jet, whose raw trace goes to Hoon's
**              +mook: there the frame is a plain %mean.  +mock renders
**              the same crash in C, like u3t_mook on +mink's trace;
**              +mule and +mole run their traps through hooks.  A hint
**              in an arm of a door, as a vane has it: from its second
**              event on the entry is found by the formula, a literal of
**              u3n's program, and the battery.
*/
static c3_i
_test_ska(void)
{
  const c3_c* src_c = "|=  a=@\n"
                      "=/  foo\n"
                      "  |=  b=@\n"
                      "  ~>  %mean.|.(leaf+(scow %ud b))\n"
                      "  (dec b)\n"
                      "~>  %ska\n"
                      "(foo a)\n";
  const c3_c* gat_c = "|=  a=@\n"
                      "=/  g\n"
                      "  |=  b=@\n"
                      "  ~>  %ska\n"
                      "  ~>  %mean.|.(leaf+(scow %ud b))\n"
                      "  (dec b)\n";
  const c3_c* kin_c = "(mink [g(+< a) 9 2 0 1] ~)\n";
  const c3_c* kok_c = "(mock [g(+< a) 9 2 0 1] ~)\n";
  const c3_c* vir_c = "|=  a=@\n"
                      "[(mule |.((dec a))) (mole |.((dec a)))]\n";
  const c3_c* dor_c = "|=  a=@\n"
                      "=/  cor\n"
                      "  |_  s=@\n"
                      "  ++  arm\n"
                      "    ~>  %ska\n"
                      "    (add s 2)\n"
                      "  --\n"
                      "[~(arm cor a) ~(arm cor +(a))]\n";
  u3_noun fol = u3nq(9, 2, 0, 1);
  c3_c    mik_c[256], mok_c[256];
  u3_noun cor, kin, kok;
  u3_weak tax;
  c3_i    ret_i;

  snprintf(mik_c, sizeof(mik_c), "%s%s", gat_c, kin_c);
  snprintf(mok_c, sizeof(mok_c), "%s%s", gat_c, kok_c);

  ret_i = _test("ska hint", _gate(src_c, 5), u3k(fol), 1);

  cor   = _gate(src_c, 0);
  tax   = _crash(u3n_nock_on, cor, fol);
  ret_i = (u3_none != tax) && _has_tag(tax, c3__meaf) && ret_i;
  fprintf(stderr, "test ska hint, deferred frame: %s\r\n",
          ( (u3_none != tax) && _has_tag(tax, c3__meaf) ) ? "ok" : "failed");
  if ( u3_none != tax ) u3z(tax);
  u3z(cor);

  ret_i = _test("ska mink", _gate(mik_c, 5), u3k(fol), 1) && ret_i;
  ret_i = _test("ska mock", _gate(mok_c, 5), u3k(fol), 1) && ret_i;
  ret_i = _test("ska mink, crash", _gate(mik_c, 0), u3k(fol), 1) && ret_i;
  ret_i = _test("ska mock, crash", _gate(mok_c, 0), u3k(fol), 1) && ret_i;

  //  +mink's raw trace has a plain %mean frame and no deferred one, and
  //  renders to what +mock produced
  //
  cor = _gate(mik_c, 0);
  kin = _run("u3n  mink  ", _nock_n, cor, fol);
  u3z(cor);
  cor = _gate(mok_c, 0);
  kok = _run("u3n  mock  ", _nock_n, cor, fol);
  u3z(cor);

  if ( (u3_none == kin) || (u3_none == kok) ) {
    ret_i = 0;
  }
  else {
    u3_noun tan = u3t_mook(u3k(u3t(kin)));
    c3_i    ok_i = (2 == u3h(kin))
                && _has_tag(u3t(kin), c3__mean)
                && !_has_tag(u3t(kin), c3__meaf)
                && (c3y == u3r_sing(tan, u3t(kok)));

    fprintf(stderr, "test ska mink, flag: %s\r\n", ok_i ? "ok" : "failed");
    ret_i = ok_i && ret_i;
    u3z(tan);
  }
  if ( u3_none != kin ) u3z(kin);
  if ( u3_none != kok ) u3z(kok);

  ret_i = _test("ska mule mole", _gate(vir_c, 5), u3k(fol), 1) && ret_i;
  ret_i = _test("ska mule mole, crash", _gate(vir_c, 0), u3k(fol), 1)
       && ret_i;

  ret_i = _test("ska door", _gate(dor_c, 5), u3k(fol), 1) && ret_i;
  ret_i = _test("ska door, again", _gate(dor_c, 7), u3k(fol), 1) && ret_i;

  u3z(fol);
  return ret_i;
}

/* _test_bare(): a formula under %bare runs in u3n: the formula given to
**               u3nc_nock_on(), and one inside analyzed code, which the
**               library makes an indirect call of.  The raw trace of a
**               crash tells where a callee ran: its %mean trap is a
**               deferred frame in compiled nock and a plain one in u3n;
**               under %bare it is plain, and deferred again under a %ska
**               hint inside the %bare.  +mink with its jet off runs
**               compiled, and runs a dynamic hint for its effect under
**               %bare, by a formula made anew every time.
*/
static c3_i
_test_bare(void)
{
  static const struct {
    const c3_c* nam_c;
    const c3_c* src_c;
    c3_t        def_t;      //  whether the frame is deferred
  } cas_u[] = {
    { "bare, none",   "(foo a)\n", 1 },
    { "bare, callee", "~>  %bare\n(foo a)\n", 0 },
    { "bare, inside", "(add 0 ~>(%bare (foo a)))\n", 0 },
    { "bare, ska",    "~>  %bare\n~>  %ska\n(foo a)\n", 1 },
  };
  const c3_c* foo_c = "|=  a=@\n"
                      "=/  foo\n"
                      "  |=  b=@\n"
                      "  ~>  %mean.|.(leaf+(scow %ud b))\n"
                      "  (dec b)\n";
  const c3_c* min_c = "|=  n=@\n"
                      ":*  (mink [n [11 [%slog 1 0 'x'] 1 42]] |=(^ ~))\n"
                      "    (mink [n [11 [%foo 0 1] 4 0 1]] |=(^ ~))\n"
                      "    (mink [n [11 %foo 4 0 1]] |=(^ ~))\n"
                      "    (mink [n [11 [%mean 1 %oops] 0 0]] |=(^ ~))\n"
                      "    (mink [[n 1] [11 [%memo 0 3] 4 0 2]] |=(^ ~))\n"
                      "==\n";
  u3_noun fol = u3nq(9, 2, 0, 1);
  c3_i    ret_i;
  c3_w    i_w;

  ret_i = _test("bare, top", 42,
                u3nt(11, c3_s4('b','a','r','e'), u3nt(4, 0, 1)), 0);

  for ( i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    c3_c    src_c[256], nam_c[64];
    u3_noun cor;
    u3_weak tax;
    c3_t    ok_t;

    snprintf(src_c, sizeof(src_c), "%s%s", foo_c, cas_u[i_w].src_c);
    ret_i = _test(cas_u[i_w].nam_c, _gate(src_c, 5), u3k(fol), 1) && ret_i;

    cor  = _gate(src_c, 0);
    tax  = _crash(u3nc_nock_on, cor, fol);
    ok_t = (u3_none != tax)
        && ( cas_u[i_w].def_t
             ? _has_tag(tax, c3__meaf)
             : (_has_tag(tax, c3__mean) && !_has_tag(tax, c3__meaf)) );
    snprintf(nam_c, sizeof(nam_c), "%s, %s frame", cas_u[i_w].nam_c,
             cas_u[i_w].def_t ? "deferred" : "plain");
    ret_i = _check(nam_c, ok_t) && ret_i;
    if ( u3_none != tax ) u3z(tax);
    u3z(cor);
  }

  _set_flags("mink", c3n, c3y);
  ret_i = _test("bare, mink in nock", _gate(min_c, 5), fol, 1) && ret_i;
  _set_flags("mink", c3y, c3y);

  return ret_i;
}

/* _jets_pick(): is the case nam_c picked by U3NC_JETS: all of them
**               unless it is a comma-separated list of names.
*/
static c3_t
_jets_pick(const c3_c* nam_c)
{
  c3_c*  lis_c = getenv("U3NC_JETS");
  size_t len_i = strlen(nam_c);
  c3_c*  hit_c;

  if ( !lis_c || !strcmp(lis_c, "1") ) {
    return 1;
  }

  for ( hit_c = lis_c; (hit_c = strstr(hit_c, nam_c)); hit_c++ ) {
    if (  ((hit_c == lis_c) || (',' == hit_c[-1]))
       && ((',' == hit_c[len_i]) || ('\0' == hit_c[len_i])) )
    {
      return 1;
    }
  }

  return 0;
}

/* _test_jets(): one call of every array-driven and punting arm, from a
**               gate on the kernel whose sample carries the arguments,
**               so the compiler can't fold the call: both interpreters
**               agree, and, built with -Dska-stat, the compiled call
**               hit a driver.
**
**               With len_w, for the timings: each gate called on every
**               item of a list of len_w copies of its sample, by a loop
**               shaped like _test_iter_vint()'s, so that the entry into
**               the program is paid once, not per call.  A first case,
**               (vint), increments through the same gate call: the cost
**               of the traversal, to take out of the others.
*/
static c3_i
_test_jets(c3_w len_w)
{
  static const struct {
    const c3_c* nam_c;
    const c3_c* src_c;
    const c3_c* sam_c;
  } cas_u[] = {
    { "(vint)", "|=(a=@ +(a))", "1" },
    { "add", "|=([a=@ b=@] (add a b))", "[3 4]" },
    { "find", "|=([a=(list @) b=(list @)] (find a b))", "[~[3 4] ~[1 2 3 4 5]]" },
    { "flop", "|=(a=(list @) (flop a))", "~[1 2 3]" },
    { "lent", "|=(a=(list @) (lent a))", "~[1 2 3]" },
    { "need", "|=(a=(unit @) (need a))", "[~ 42]" },
    { "scag", "|=([a=@ b=(list @)] (scag a b))", "[2 ~[1 2 3 4]]" },
    { "slag", "|=([a=@ b=(list @)] (slag a b))", "[2 ~[1 2 3 4]]" },
    { "zing", "|=(a=(list (list @)) (zing a))", "~[~[1 2] ~[3] ~[4 5]]" },
    { "sort", "|=(a=(list @) (sort a lth))", "~[3 1 2 5 4]" },
    { "sort unknown", "|=([i=@ a=(list @)] (sort a (snag i `(list $-([@ @] ?))`~[gth lth])))", "[1 ~[3 1 2 5 4]]" },
    { "sort punt", "|=(a=(list @) (sort a |=([b=@ c=@] (lth c b))))", "~[3 1 2 5 4]" },
    { "welp", "|=([a=(list @) b=(list @)] (welp a b))", "[~[1 2] ~[3 4]]" },
    { "cap", "|=(a=@ (cap a))", "6" },
    { "peg", "|=([a=@ b=@] (peg a b))", "[6 5]" },
    { "mas", "|=(a=@ (mas a))", "6" },
    { "can", "|=([a=bloq b=(list [p=step q=@])] (can a b))", "[3 ~[[1 1] [2 515]]]" },
    { "aor", "|=([a=* b=*] (aor a b))", "[[1 2] [1 3]]" },
    { "dor", "|=([a=* b=*] (dor a b))", "[[1 2] [1 3]]" },
    { "gor", "|=([a=* b=*] (gor a b))", "[[1 2] 3]" },
    { "mor", "|=([a=* b=*] (mor a b))", "[[1 2] 3]" },
    { "pow", "|=([a=@ b=@] (pow a b))", "[3 5]" },
    { "rep", "|=([a=bite b=(list @)] (rep a b))", "[[3 2] ~[1 2 3]]" },
    { "rev", "|=([a=bloq b=@ c=@] (rev a b c))", "[3 4 999]" },
    { "sew", "|=([a=bloq [b=step c=step d=@] e=@] (sew a [b c d] e))", "[3 [1 2 0xabcd] 0x1234.5678.9abc]" },
    { "swp", "|=([a=bloq b=@] (swp a b))", "[3 999]" },
    { "sqt", "|=(a=@ (sqt a))", "99" },
    { "xeb", "|=(a=@ (xeb a))", "99" },
    { "ind", "|=(a=@tas (ind:po a))", "%zod" },
    { "ins", "|=(a=@tas (ins:po a))", "%doz" },
    { "raw", "|=([a=@ b=@] (~(raw og a) b))", "[7 32]" },
    { "apt:by", "|=(m=(map @ @) ~(apt by m))", "(my ~[[1 2] [3 4] [5 6]])" },
    { "del:by", "|=([m=(map @ @) k=@] (~(del by m) k))", "[(my ~[[1 2] [3 4] [5 6]]) 3]" },
    { "dif:by", "|=([m=(map @ @) n=(map @ @)] (~(dif by m) n))", "[(my ~[[1 2] [3 4] [5 6]]) (my ~[[3 4] [7 8]])]" },
    { "gas:by", "|=([m=(map @ @) l=(list [@ @])] (~(gas by m) l))", "[(my ~[[1 2] [3 4]]) ~[[5 6] [7 8]]]" },
    { "get:by", "|=([m=(map @ @) k=@] (~(get by m) k))", "[(my ~[[1 2] [3 4] [5 6]]) 3]" },
    { "has:by", "|=([m=(map @ @) k=@] (~(has by m) k))", "[(my ~[[1 2] [3 4] [5 6]]) 3]" },
    { "int:by", "|=([m=(map @ @) n=(map @ @)] (~(int by m) n))", "[(my ~[[1 2] [3 4] [5 6]]) (my ~[[3 4] [7 8]])]" },
    { "key:by", "|=(m=(map @ @) ~(key by m))", "(my ~[[1 2] [3 4] [5 6]])" },
    { "put:by", "|=([m=(map @ @) k=@ v=@] (~(put by m) k v))", "[(my ~[[1 2] [3 4] [5 6]]) 7 8]" },
    { "tap:by", "|=(m=(map @ @) ~(tap by m))", "(my ~[[1 2] [3 4] [5 6]])" },
    { "uni:by", "|=([m=(map @ @) n=(map @ @)] (~(uni by m) n))", "[(my ~[[1 2] [3 4] [5 6]]) (my ~[[3 4] [7 8]])]" },
    { "wyt:by", "|=(m=(map @ @) ~(wyt by m))", "(my ~[[1 2] [3 4] [5 6]])" },
    { "apt:in", "|=(s=(set @) ~(apt in s))", "(sy ~[1 3 5 7])" },
    { "bif:in", "|=([s=(set @) k=@] (~(bif in s) k))", "[(sy ~[1 3 5 7]) 4]" },
    { "del:in", "|=([s=(set @) k=@] (~(del in s) k))", "[(sy ~[1 3 5 7]) 3]" },
    { "dif:in", "|=([s=(set @) t=(set @)] (~(dif in s) t))", "[(sy ~[1 3 5 7]) (sy ~[3 4 5])]" },
    { "gas:in", "|=([s=(set @) l=(list @)] (~(gas in s) l))", "[(sy ~[1 3]) ~[5 7 9]]" },
    { "has:in", "|=([s=(set @) k=@] (~(has in s) k))", "[(sy ~[1 3 5 7]) 5]" },
    { "int:in", "|=([s=(set @) t=(set @)] (~(int in s) t))", "[(sy ~[1 3 5 7]) (sy ~[3 4 5])]" },
    { "put:in", "|=([s=(set @) k=@] (~(put in s) k))", "[(sy ~[1 3 5 7]) 4]" },
    { "tap:in", "|=(s=(set @) ~(tap in s))", "(sy ~[1 3 5 7])" },
    { "uni:in", "|=([s=(set @) t=(set @)] (~(uni in s) t))", "[(sy ~[1 3 5 7]) (sy ~[3 4 5])]" },
    { "wyt:in", "|=(s=(set @) ~(wyt in s))", "(sy ~[1 3 5 7])" },
    { "cue", "|=(a=@ (cue a))", "(jam [1 2 3])" },
    { "mat", "|=(a=@ (mat a))", "1.000" },
    { "rub", "|=([a=@ b=@] (rub a b))", "[0 q:(mat 1.000)]" },
    { "leer", "|=(a=@t (to-wain:format a))", "(rap 3 'foo' 10 'bar' 10 'baz' ~)" },
    { "loss", "|=([a=(list @) b=(list @)] (loss:differ a b))", "[~[1 2 3 4 5] ~[2 4 6]]" },
    { "lune", "|=(a=@t (lune:unix:userlib a))", "(rap 3 'foo' 10 'bar' 10 ~)" },
    { "drg:cofl", "|=(a=[e=@s a=@u] (drg:+:fl a))", "[--3 5]" },
    { "lug:cofl", "|=([t=?(%fl %ce %sm %lg %ne %na %nt) a=[e=@s a=@u] s=?] (lug:+:fl t a s))", "[%ne [--0 (add (bex 120) 1)] &]" },
    { "add:rd", "|=([a=@rd b=@rd] (add:rd a b))", "[.~1.5 .~2.25]" },
    { "sub:rd", "|=([a=@rd b=@rd] (sub:rd a b))", "[.~1.5 .~2.25]" },
    { "mul:rd", "|=([a=@rd b=@rd] (mul:rd a b))", "[.~1.5 .~2.25]" },
    { "div:rd %u", "|=([a=@rd b=@rd] (~(div rd %u) a b))", "[.~1 .~3]" },
    { "sqt:rd", "|=(a=@rd (sqt:rd a))", ".~2" },
    { "fma:rd", "|=([a=@rd b=@rd c=@rd] (fma:rd a b c))", "[.~1.5 .~2 .~0.25]" },
    { "lth:rd", "|=([a=@rd b=@rd] (lth:rd a b))", "[.~1.5 .~2.25]" },
    { "lte:rd", "|=([a=@rd b=@rd] (lte:rd a b))", "[.~1.5 .~2.25]" },
    { "equ:rd", "|=([a=@rd b=@rd] (equ:rd a b))", "[.~1.5 .~2.25]" },
    { "gte:rd", "|=([a=@rd b=@rd] (gte:rd a b))", "[.~1.5 .~2.25]" },
    { "gth:rd", "|=([a=@rd b=@rd] (gth:rd a b))", "[.~1.5 .~2.25]" },
    { "add:rs", "|=([a=@rs b=@rs] (add:rs a b))", "[.1.5 .2.25]" },
    { "sub:rs", "|=([a=@rs b=@rs] (sub:rs a b))", "[.1.5 .2.25]" },
    { "mul:rs", "|=([a=@rs b=@rs] (mul:rs a b))", "[.1.5 .2.25]" },
    { "div:rs %u", "|=([a=@rs b=@rs] (~(div rs %u) a b))", "[.1 .3]" },
    { "sqt:rs", "|=(a=@rs (sqt:rs a))", ".2" },
    { "fma:rs", "|=([a=@rs b=@rs c=@rs] (fma:rs a b c))", "[.1.5 .2 .0.25]" },
    { "lth:rs", "|=([a=@rs b=@rs] (lth:rs a b))", "[.1.5 .2.25]" },
    { "lte:rs", "|=([a=@rs b=@rs] (lte:rs a b))", "[.1.5 .2.25]" },
    { "equ:rs", "|=([a=@rs b=@rs] (equ:rs a b))", "[.1.5 .2.25]" },
    { "gte:rs", "|=([a=@rs b=@rs] (gte:rs a b))", "[.1.5 .2.25]" },
    { "gth:rs", "|=([a=@rs b=@rs] (gth:rs a b))", "[.1.5 .2.25]" },
    { "add:rq", "|=([a=@rq b=@rq] (add:rq a b))", "[.~~~1.5 .~~~2.25]" },
    { "sub:rq", "|=([a=@rq b=@rq] (sub:rq a b))", "[.~~~1.5 .~~~2.25]" },
    { "mul:rq", "|=([a=@rq b=@rq] (mul:rq a b))", "[.~~~1.5 .~~~2.25]" },
    { "div:rq %u", "|=([a=@rq b=@rq] (~(div rq %u) a b))", "[.~~~1 .~~~3]" },
    { "sqt:rq", "|=(a=@rq (sqt:rq a))", ".~~~2" },
    { "fma:rq", "|=([a=@rq b=@rq c=@rq] (fma:rq a b c))", "[.~~~1.5 .~~~2 .~~~0.25]" },
    { "lth:rq", "|=([a=@rq b=@rq] (lth:rq a b))", "[.~~~1.5 .~~~2.25]" },
    { "lte:rq", "|=([a=@rq b=@rq] (lte:rq a b))", "[.~~~1.5 .~~~2.25]" },
    { "equ:rq", "|=([a=@rq b=@rq] (equ:rq a b))", "[.~~~1.5 .~~~2.25]" },
    { "gte:rq", "|=([a=@rq b=@rq] (gte:rq a b))", "[.~~~1.5 .~~~2.25]" },
    { "gth:rq", "|=([a=@rq b=@rq] (gth:rq a b))", "[.~~~1.5 .~~~2.25]" },
    { "add:rh", "|=([a=@rh b=@rh] (add:rh a b))", "[.~~1.5 .~~2.25]" },
    { "sub:rh", "|=([a=@rh b=@rh] (sub:rh a b))", "[.~~1.5 .~~2.25]" },
    { "mul:rh", "|=([a=@rh b=@rh] (mul:rh a b))", "[.~~1.5 .~~2.25]" },
    { "div:rh %u", "|=([a=@rh b=@rh] (~(div rh %u) a b))", "[.~~1 .~~3]" },
    { "sqt:rh", "|=(a=@rh (sqt:rh a))", ".~~2" },
    { "fma:rh", "|=([a=@rh b=@rh c=@rh] (fma:rh a b c))", "[.~~1.5 .~~2 .~~0.25]" },
    { "lth:rh", "|=([a=@rh b=@rh] (lth:rh a b))", "[.~~1.5 .~~2.25]" },
    { "lte:rh", "|=([a=@rh b=@rh] (lte:rh a b))", "[.~~1.5 .~~2.25]" },
    { "equ:rh", "|=([a=@rh b=@rh] (equ:rh a b))", "[.~~1.5 .~~2.25]" },
    { "gte:rh", "|=([a=@rh b=@rh] (gte:rh a b))", "[.~~1.5 .~~2.25]" },
    { "gth:rh", "|=([a=@rh b=@rh] (gth:rh a b))", "[.~~1.5 .~~2.25]" },
    { "just fun", "|=([daf=char tub=nail] ((just daf) tub))", "['a' [1 1] \"abc\"]" },
    { "mask fun", "|=([bud=(list char) tub=nail] ((mask bud) tub))", "[\"xyz\" [1 1] \"yes\"]" },
    { "shim fun", "|=([les=@ mos=@ tub=nail] ((shim les mos) tub))", "['a' 'z' [1 1] \"hello\"]" },
    { "easy fun", "|=([huf=* tub=nail] ((easy huf) tub))", "[%foo [1 1] \"bar\"]" },
    { "slaw", "|=(a=@ta (slaw %ud a))", "'123'" },
    { "scow", "|=(a=@ (scow %ud a))", "123" },
    { "cell", "|=([a=type b=type] (cell a b))", "[-:!>(1) -:!>(~)]" },
    { "comb", "|=([a=nock b=nock] (comb a b))", "[[0 2] [2 [0 3] [0 4]]]" },
    { "cons", "|=([a=nock b=nock] (cons a b))", "[[1 2] [1 3]]" },
    { "core", "|=([a=type b=coil] (core a b))", "=/(t -:!>(|=(a=@ a)) ?>(?=([%core *] t) +.t))" },
    { "face", "|=([a=term b=type] (face a b))", "[%foo -:!>(1)]" },
    { "fitz", "|=([a=@ta b=@ta] (fitz a b))", "[%ud %u]" },
    { "fork", "|=(a=(list type) (fork a))", "~[-:!>(1) -:!>(~) -:!>(1)]" },
    { "look", "|=([a=term b=(map term hoon)] (look:..ride a b))", "[%bar (~(gas by *(map term hoon)) ~[[%foo [%bust %null]] [%bar [%bust %noun]]])]" },
    { "loot", "|=([a=term b=(map term tome)] (loot a b))", "[%qux (~(gas by *(map term tome)) ~[[%foo (~(gas by *tome) [%bar [%bust %null]]~)] [%baz (~(gas by *tome) [%qux [%bust %noun]]~)]])]" },
    { "en:base16:mimes:html", "|=(a=octs (en:base16:mimes:html a))", "[4 0xdead.beef]" },
    { "de:base16:mimes:html", "|=(a=cord (de:base16:mimes:html a))", "'deadbeef'" },
    { "en:ecba:aes", "|=([k=@H b=@H] (~(en ecba:aes:crypto k) b))", "[0x1234.5678 0xabcd]" },
    { "de:ecba:aes", "|=([k=@H b=@H] (~(de ecba:aes:crypto k) b))", "[0x1234.5678 0xabcd]" },
    { "en:ecbb:aes", "|=([k=@I b=@H] (~(en ecbb:aes:crypto k) b))", "[0x1234.5678 0xabcd]" },
    { "de:ecbb:aes", "|=([k=@I b=@H] (~(de ecbb:aes:crypto k) b))", "[0x1234.5678 0xabcd]" },
    { "en:ecbc:aes", "|=([k=@I b=@H] (~(en ecbc:aes:crypto k) b))", "[0x1234.5678 0xabcd]" },
    { "de:ecbc:aes", "|=([k=@I b=@H] (~(de ecbc:aes:crypto k) b))", "[0x1234.5678 0xabcd]" },
    { "en:cbca:aes", "|=([k=@H p=@H t=@] (~(en cbca:aes:crypto k p) t))", "[0x1234.5678 0x9abc 'hello world']" },
    { "de:cbca:aes", "|=([k=@H p=@H t=@] (~(de cbca:aes:crypto k p) t))", "[0x1234.5678 0x9abc 0xdead.beef]" },
    { "en:cbcb:aes", "|=([k=@I p=@H t=@] (~(en cbcb:aes:crypto k p) t))", "[0x1234.5678 0x9abc 'hello world']" },
    { "de:cbcb:aes", "|=([k=@I p=@H t=@] (~(de cbcb:aes:crypto k p) t))", "[0x1234.5678 0x9abc 0xdead.beef]" },
    { "en:cbcc:aes", "|=([k=@I p=@H t=@] (~(en cbcc:aes:crypto k p) t))", "[0x1234.5678 0x9abc 'hello world']" },
    { "de:cbcc:aes", "|=([k=@I p=@H t=@] (~(de cbcc:aes:crypto k p) t))", "[0x1234.5678 0x9abc 0xdead.beef]" },
    { "puck:ed", "|=(s=@I (puck:ed:crypto s))", "(shax 'seed')" },
    { "sign:ed", "|=([m=@ s=@] (sign:ed:crypto m s))", "['hello' (shax 'seed')]" },
    { "sign-octs:ed", "|=([m=octs s=@] (sign-octs:ed:crypto m s))", "[[5 'hello'] (shax 'seed')]" },
    { "veri:ed", "|=([m=@ s=@] (veri:ed:crypto (sign:ed:crypto m s) m (puck:ed:crypto s)))", "['hello' (shax 'seed')]" },
    { "veri-octs:ed", "|=([m=octs s=@] (veri-octs:ed:crypto (sign-octs:ed:crypto m s) m (puck:ed:crypto s)))", "[[5 'hello'] (shax 'seed')]" },
    { "shar:ed", "|=([a=@ b=@] (shar:ed:crypto (puck:ed:crypto a) b))", "[(shax 'foo') (shax 'bar')]" },
    { "point-add:ed", "|=([a=@ b=@] (point-add:ed:crypto (puck:ed:crypto a) (puck:ed:crypto b)))", "[(shax 'foo') (shax 'bar')]" },
    { "scalarmult:ed", "|=([a=@ b=@] (scalarmult:ed:crypto a (puck:ed:crypto b)))", "[(shax 'foo') (shax 'bar')]" },
    { "scalarmult-base:ed", "|=(a=@ (scalarmult-base:ed:crypto a))", "(shax 'foo')" },
    { "add-scalarmult-scalarmult-base:ed", "|=([a=@ p=@ b=@] (add-scalarmult-scalarmult-base:ed:crypto a (puck:ed:crypto p) b))", "[(shax 'foo') (shax 'bar') (shax 'baz')]" },
    { "add-double-scalarmult:ed", "|=([a=@ p=@ b=@ q=@] (add-double-scalarmult:ed:crypto a (puck:ed:crypto p) b (puck:ed:crypto q)))", "[(shax 'foo') (shax 'bar') (shax 'baz') (shax 'qux')]" },
    { "hmac:hmac", "|=([k=@ m=@] (hmac:hmac:crypto [sha-256l:sha 64 32] [(met 3 k) k] [(met 3 m) m]))", "['key' 'hello world']" },
    { "hmac-sha1l:hmac", "|=([k=byts m=byts] (hmac-sha1l:hmac:crypto k m))", "[[3 'key'] [11 'hello world']]" },
    { "hmac-sha256l:hmac", "|=([k=byts m=byts] (hmac-sha256l:hmac:crypto k m))", "[[3 'key'] [11 'hello world']]" },
    { "hmac-sha512l:hmac", "|=([k=byts m=byts] (hmac-sha512l:hmac:crypto k m))", "[[3 'key'] [11 'hello world']]" },
    { "hmac-sha1l:hmac long key", "|=([k=byts m=byts] (hmac-sha1l:hmac:crypto k m))", "[[100 (fil 3 100 'k')] [0 0]]" },
    { "hmac-sha256l:hmac long key", "|=([k=byts m=byts] (hmac-sha256l:hmac:crypto k m))", "[[100 (fil 3 100 'k')] [0 0]]" },
    { "hmac-sha512l:hmac long key", "|=([k=byts m=byts] (hmac-sha512l:hmac:crypto k m))", "[[200 (fil 3 200 'k')] [5 'hello']]" },
    { "hmac-sha1:hmac", "|=([k=@ m=@] (hmac-sha1:hmac:crypto k m))", "['key' 'hello world']" },
    { "hmac-sha256:hmac", "|=([k=@ m=@] (hmac-sha256:hmac:crypto k m))", "['key' 'hello world']" },
    { "hmac-sha512:hmac", "|=([k=@ m=@] (hmac-sha512:hmac:crypto k m))", "['key' 'hello world']" },
    { "hmac-sha1t:hmac", "|=([k=@t m=@t] (hmac-sha1t:hmac:crypto k m))", "['key' 'hello world']" },
    { "hmac-sha256t:hmac", "|=([k=@t m=@t] (hmac-sha256t:hmac:crypto k m))", "['key' 'hello world']" },
    { "hmac-sha512t:hmac", "|=([k=@t m=@t] (hmac-sha512t:hmac:crypto k m))", "['key' 'hello world']" },
    { "pbk:scr", "|=([p=@ s=@ c=@ d=@] (pbk:scr:crypto p s c d))", "['password' 'salt' 2 32]" },
    { "pbl:scr", "|=([p=@ pl=@ s=@ sl=@ c=@ d=@] (pbl:scr:crypto p pl s sl c d))", "['password' 8 'salt' 4 2 32]" },
    { "verify:schnorr:secp256k1", "|=([pk=@I m=@I sig=@J] (verify:schnorr:secp256k1:secp:crypto pk m sig))", "[0xf930.8a01.9258.c310.4934.4f85.f89d.5229.b531.c845.836f.99b0.8601.f113.bce0.36f9 0 0xe907.831f.8084.8d10.69a5.371b.4024.1036.4bdf.1c5f.8307.b008.4c55.f1ce.2dca.8215.25f6.6a4a.85ea.8b71.e482.a74f.382d.2ce5.ebee.e8fd.b217.2f47.7df4.900d.3105.36c0]" },
    { "keccak-224:keccak", "|=(a=octs (keccak-224:keccak:crypto a))", "[5 'hello']" },
    { "keccak-256:keccak", "|=(a=octs (keccak-256:keccak:crypto a))", "[5 'hello']" },
    { "keccak-384:keccak", "|=(a=octs (keccak-384:keccak:crypto a))", "[5 'hello']" },
    { "keccak-512:keccak", "|=(a=octs (keccak-512:keccak:crypto a))", "[5 'hello']" },
    { "ripemd-160:ripemd", "|=(a=byts (ripemd-160:ripemd:crypto a))", "[5 'hello']" },
    { "sha-1l:sha", "|=(a=byts (sha-1l:sha a))", "[5 'hello']" },
    { "shax", "|=(a=@ (shax a))", "'hello world'" },
    { "shay", "|=([l=@ d=@] (shay l d))", "[11 'hello world']" },
    { "shas", "|=([s=@ r=@] (shas s r))", "['salt' 'hello world']" },
    { "shal", "|=([l=@ d=@] (shal l d))", "[11 'hello world']" },
    { "luck:ed", "|=(s=@I (luck:ed:crypto s))", "(shax 'seed')" },
    { "point-neg:ed", "|=(a=@ (point-neg:ed:crypto (puck:ed:crypto a)))", "(shax 'foo')" },
    { "recs:ed", "|=(a=@ (recs:ed:crypto a))", "(shax 'foo')" },
    { "scad:ed", "|=([s=@ c=@] =/(k (luck:ed:crypto s) (scad:ed:crypto pub.k sek.k c)))", "[(shax 'seed') (shax 'foo')]" },
    { "scas:ed", "|=([s=@ c=@] (scas:ed:crypto sek:(luck:ed:crypto s) c))", "[(shax 'seed') (shax 'foo')]" },
    { "scap:ed", "|=([s=@ c=@] (scap:ed:crypto (puck:ed:crypto s) c))", "[(shax 'seed') (shax 'foo')]" },
    { "sign-raw:ed", "|=([m=@ s=@] (sign-raw:ed:crypto m (luck:ed:crypto s)))", "['hello' (shax 'seed')]" },
    { "sign-octs-raw:ed", "|=([m=octs s=@] (sign-octs-raw:ed:crypto m (luck:ed:crypto s)))", "[[5 'hello'] (shax 'seed')]" },
    { "slar:ed", "|=([a=@ b=@] (slar:ed:crypto (puck:ed:crypto a) sek:(luck:ed:crypto b)))", "[(shax 'foo') (shax 'bar')]" },
    { "smac:ed", "|=([a=@ b=@ c=@] (smac:ed:crypto a b c))", "[(shax 'foo') (shax 'bar') (shax 'baz')]" },
    { "hash:blake3", "|=([out=@ud msg=octs] (blake3:blake:crypto out msg))", "[32 5 'hello']" },
    { "chunk-output:blake3", "|=([c=@ m=octs] (chunk-output:blake3:blake:crypto c m))", "[0 5 'hello']" },
    { "crc32", "|=(a=octs (crc32:crc:checksum a))", "[5 'hello']" },
    { "crypt:chacha", "|=(a=[rounds=@ud key=@uxI nonce=@uxG counter=@udG msg=octs] (crypt:chacha:crypto a))", "[20 0x1 0x2 0 [5 'hello']]" },
    { "xchacha:chacha", "|=(a=[rounds=@ud key=@uxI nonce=@ux] (xchacha:chacha:crypto a))", "[20 0x1 0x2]" },
    { "de:json", "|=(a=cord (de:json:html a))", "'{\"a\": [1, true, null, \"x\"]}'" },
    { "en:json", "|=(a=json (en:json:html a))", "[%a ~[[%n '1'] [%b &] ~ [%s 'x'] [%o (malt ['k' %s 'v']~)]]]" },
    { "mate", "|=([a=(unit @) b=(unit @)] (mate a b))", "[[~ 7] [~ 7]]" },
    { "clz", "|=([a=bite b=@] (clz a b))", "[[3 2] 5]" },
    { "ctz", "|=(a=@ (ctz a))", "48" },
    { "ham", "|=(a=@ (ham a))", "0xf.f00f" },
    { "hew", "|=([a=bite c=@ b=[@ @ @]] ((hew a c) b))", "[[3 0] 0x1234.5678 [1 2 1]]" },
    { "rig", "|=([a=bite b=bloq] (rig a b))", "[[3 2] 0]" },
    { "bif:by", "|=([a=(map @ @) b=@] (~(bif by a) b))", "[(my ~[[1 10] [2 20] [3 30]]) 2]" },
    { "fax:plot", "|=(p=plot (fax:plot p))", "[3 ~[0x11 0x22 0x33]]" },
    { "met:plot", "|=(p=plot (met:plot p))", "[3 ~[0x11 0x22 0x33]]" },
    { "nest:ut", "|=([a=type b=type] (~(nest ut a) & b))", "[-:!>(1) -:!>(2)]" },
    { "mint:ut", "|=([a=type b=hoon] (~(mint ut a) %noun b))", "[-:!>(.) (ream '(add 2 2)')]" },
  };
  u3_noun fol   = u3nq(9, 2, 0, 1);
  c3_i    ret_i = 1;
  c3_w    i_w;

  //  the (vint) case is only a baseline for the loops
  //
  for ( i_w = len_w ? 0 : 1; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    u3_noun gat, sam, cor;
    c3_c    nam_c[64];

    //  U3NC_JETS=a,b: those cases only, and the baseline
    //
    if ( i_w && !_jets_pick(cas_u[i_w].nam_c) ) {
      continue;
    }

    sam = u3m_soft(0, u3v_wish_w, u3i_string(cas_u[i_w].sam_c));

    if ( !len_w ) {
      gat = u3m_soft(0, u3v_wish_w, u3i_string(cas_u[i_w].src_c));
    }
    else {
      //  the gate, by a face in the context of the loop, is a known call
      //
      c3_c* src_c = c3_malloc(strlen(cas_u[i_w].src_c) + 128);

      sprintf(src_c, "=/  f  %s\n"
                     "|=  l=(list _+<.f)\n"
                     "^-  (list)\n"
                     "?~  l  ~\n"
                     "[(f i.l) $(l t.l)]\n", cas_u[i_w].src_c);
      gat = u3m_soft(0, u3v_wish_w, u3i_string(src_c));
      c3_free(src_c);

      //  the list of samples, the same noun len_w times
      //
      if ( 0 == u3h(sam) ) {
        u3_noun lis = u3_nul;
        c3_w    j_w;

        for ( j_w = 0; j_w < len_w; j_w++ ) {
          lis = u3nc(u3k(u3t(sam)), lis);
        }
        u3z(sam);
        sam = u3nc(0, lis);
      }
    }

    snprintf(nam_c, sizeof(nam_c), "jet %s", cas_u[i_w].nam_c);

    //  a source that doesn't compile fails its case, not the run
    //
    if ( (0 != u3h(gat)) || (0 != u3h(sam)) ) {
      if ( 0 != u3h(gat) ) {
        u3_pier_punt_goof(nam_c, gat);
        u3z(sam);
      }
      else {
        u3_pier_punt_goof(nam_c, sam);
        u3z(gat);
      }
      fprintf(stderr, "test %s: bad source\r\n", nam_c);
      ret_i = 0;
      continue;
    }

    cor = u3nc(u3k(u3h(u3t(gat))),
               u3nc(u3k(u3t(sam)), u3k(u3t(u3t(u3t(gat))))));
    u3z(gat); u3z(sam);

    ret_i = _test(nam_c, u3k(cor), u3k(fol), 1) && ret_i;

    //  the entry lookup alone, on the home road: among the programs of
    //  every test run before this one, all entered with [9 2 0 1]
    //
    {
      c3_w rep_w;
      c3_d beg_d = _time();

      for ( rep_w = 0; rep_w < 1000; rep_w++ ) {
        (void)u3nc_entered(cor, fol);
      }
      fprintf(stderr, "entry lookup: %.2f us\r\n",
              (double)(_time() - beg_d) / 1000.0);
    }
    u3z(cor);

    //  a small arm with a known battery is inlined rather than called,
    //  so no driver runs for it: a note, not a failure.  Counted over the
    //  last run, a second one: in the first, the SKA core compiling the
    //  program hits jets of its own, which would hide a miss
    //
#ifdef U3NC_STAT
    if ( !_run_jet_d && i_w ) {
      fprintf(stderr, "test %s: no jet hit\r\n", nam_c);
    }
#endif
  }

  u3z(fol);
  return ret_i;
}

/* _jets_len(): the length of the lists _test_jets() loops on:
**              U3NC_JETS_N, else 1000 under U3NC_BENCH, else none.
*/
static c3_w
_jets_len(void)
{
  c3_c* len_c = getenv("U3NC_JETS_N");
  return len_c ? (c3_w)atoi(len_c) : ( getenv("U3NC_BENCH") ? 1000 : 0 );
}

/* _urth(): the calls that urth makes of the kernel, a gate by its name
**          (u3v_do()), on the home road, where urth makes them: one call
**          timed apart (the wish, and the first run of what is compiled),
**          then rep_w calls.
**
**   U3NC_URTH_CLEAR=K: u3nc_road() after every K calls, as a cleanup
**   between the handlings of urth's IO would be.  U3NC_URTH_SOFT: the
**   rep_w calls in a road of their own each, for comparison.
*/
typedef u3_noun (*_urth_f)(void);

static const c3_c* _urth_pap_c =
  ";~(pfix fas (most fas (cook crip (star ;~(less fas prn)))))";
static u3_noun  _urth_pax;
static u3_noun  _urth_tan;
static u3_noun  _urth_sat;
static _urth_f  _urth_cur_f;

static u3_noun
_urth_stab(void)
{
  return u3do("stab",
              u3i_string("/~zod/base/~2026.12.29..10.00.00/app/landscape/hoon"));
}
static u3_noun
_urth_spat(void)
{
  return u3do("spat", u3k(_urth_pax));
}
static u3_noun
_urth_rush_stap(void)
{
  return u3dc("rush", u3i_string("/apps/landscape/assets/index-9f2c1a.js"),
              u3v_wish("stap"));
}
static u3_noun
_urth_rush_fine(void)
{
  return u3dc("rush", u3i_string("/~zod/1/2/c/x/~2026.12.29/base/sys/kelvin"),
              u3v_wish(_urth_pap_c));
}
static u3_noun
_urth_wash(void)
{
  return u3dc("wash", u3nc(0, 80), u3k(_urth_tan));
}
static u3_noun
_urth_clan(void)
{
  return u3do("clan:title", 0x12345678);
}
static u3_noun
_urth_taft(void)
{
  return u3do("taft", u3i_string("a line of text that the terminal takes"));
}
static u3_noun
_urth_sane(void)
{
  return u3n_slam_on(u3k(_urth_sat), u3i_string("landscape-hoon"));
}
static u3_noun
_urth_purl(void)
{
  return u3do("de-purl:html",
              u3i_string("https://example.com:8443/a/b/c.json?x=1&y=2"));
}
static u3_noun
_urth_scot(void)
{
  return u3dc("scot", 'p', 0x12345678);
}
static u3_noun
_urth_in(u3_noun a)
{
  return _urth_cur_f();
}

static int
_urth(c3_w rep_w)
{
  static const struct { const c3_c* nam_c; _urth_f fun_f; } cas_u[] = {
    { "stab",      _urth_stab },
    { "spat",      _urth_spat },
    { "rush-stap", _urth_rush_stap },
    { "rush-fine", _urth_rush_fine },
    { "wash",      _urth_wash },
    { "clan",      _urth_clan },
    { "taft",      _urth_taft },
    { "sane",      _urth_sane },
    { "de-purl",   _urth_purl },
    { "scot",      _urth_scot },
  };
  c3_w cle_w = getenv("U3NC_URTH_CLEAR") ? atoi(getenv("U3NC_URTH_CLEAR")) : 0;
  c3_t sof_t = !!getenv("U3NC_URTH_SOFT");
  c3_w cal_w = 0;
  c3_d all_d = 0;

  if ( &(u3H->rod_u) != u3R ) {
    fprintf(stderr, "urth: not on the home road\r\n");
    return 1;
  }
  _urth_pax = _urth_stab();
  _urth_tan = u3v_wish("`tank`[%rose [\" \" \"[\" \"]\"] leaf+\"alpha\" "
                       "leaf+\"beta\" [%palm [\".\" \"\" \"\" \"\"] "
                       "leaf+\"gamma\" leaf+\"delta\" leaf+\"epsilon\" ~] "
                       "leaf+\"a longer leaf of text, as a trace line is\" ~]");
  _urth_sat = u3do("sane", c3__ta);

  for ( c3_w i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    c3_d    ent_d = u3nc_Stat.ent_d, com_d = u3nc_Stat.com_d;
    c3_d    mat_d = u3nc_Stat.mat_d, hug_d = u3nc_Stat.hug_d;
    c3_d    beg_d = _time(), fir_d, tot_d;
    u3_noun pro   = cas_u[i_w].fun_f();
    c3_h    mug_h = u3r_mug(pro);

    fir_d = _time() - beg_d;
    u3z(pro);
    _urth_cur_f = cas_u[i_w].fun_f;
    {
      c3_d en2_d = u3nc_Stat.ent_d, ma2_d = u3nc_Stat.mat_d;
      c3_d hu2_d = u3nc_Stat.hug_d;
      u3nc_stat sta_u = u3nc_Stat;

      beg_d = _time();
      for ( c3_w j_w = 0; j_w < rep_w; j_w++ ) {
        if ( sof_t ) {
          u3_noun gon = u3m_soft(0, _urth_in, 0);

          if ( (0 != u3h(gon)) || (mug_h != u3r_mug(u3t(gon))) ) {
            fprintf(stderr, "urth: %s: another product\r\n", cas_u[i_w].nam_c);
            return 1;
          }
          u3z(gon);
        }
        else {
          pro = cas_u[i_w].fun_f();
          if ( mug_h != u3r_mug(pro) ) {
            fprintf(stderr, "urth: %s: another product\r\n", cas_u[i_w].nam_c);
            return 1;
          }
          u3z(pro);
        }
        if ( cle_w && (0 == (++cal_w % cle_w)) ) {
          u3nc_road();
        }
      }
      tot_d  = _time() - beg_d;
      all_d += tot_d;
      fprintf(stderr, "urth: %-9s first %8" PRIu64 " us (%" PRIu64
                      " compiled), then %8.2f us a call; a call: %.1f lookups, "
                      "%.1f entries scanned, %.0f sock nodes; product %x\r\n",
              cas_u[i_w].nam_c, fir_d, u3nc_Stat.com_d - com_d,
              (double)tot_d / rep_w,
              (double)(u3nc_Stat.ent_d - en2_d) / rep_w,
              (double)(u3nc_Stat.mat_d - ma2_d) / rep_w,
              (double)(u3nc_Stat.hug_d - hu2_d) / rep_w, mug_h);
      (void)ent_d; (void)mat_d; (void)hug_d;
      //  U3NC_URTH_HELD: the words of the home road that only the caches
      //  hold after these calls: what a cleanup here gives back
      //
      if ( getenv("U3NC_URTH_HELD") ) {
        c3_w use_w = u3a_heap(u3R) - u3a_idle(u3R);

        u3nc_road();
        fprintf(stderr, "urth:   held by the caches: %" PRIc3_w " words\r\n",
                use_w - (u3a_heap(u3R) - u3a_idle(u3R)));
      }
      if ( getenv("U3NC_URTH_STAT") ) {
        fprintf(stderr, "urth:   a call: %.2f compiled, %.1f direct calls, "
                        "%.1f by subject, %.1f jets, %.1f indirect, "
                        "%.1f by nouns (idem)\r\n",
                (double)(u3nc_Stat.com_d - sta_u.com_d) / rep_w,
                (double)(u3nc_Stat.dir_d - sta_u.dir_d) / rep_w,
                (double)(u3nc_Stat.sub_d - sta_u.sub_d) / rep_w,
                (double)(u3nc_Stat.jet_d - sta_u.jet_d) / rep_w,
                (double)(u3nc_Stat.nok_d - sta_u.nok_d) / rep_w,
                (double)(u3nc_Stat.idm_d - sta_u.idm_d) / rep_w);
      }
    }
  }
  fprintf(stderr, "urth: all: %.2f us for one call of each\r\n",
          (double)all_d / rep_w);

  //  U3NC_URTH_GRAB: count the references of the home road, with what the
  //  caches hold of it still held
  //
  if ( getenv("U3NC_URTH_GRAB") ) {
    if ( !getenv("U3NC_URTH_LEAK") ) {
      u3z(_urth_pax); u3z(_urth_tan); u3z(_urth_sat);
    }
    u3C.wag_h |= u3o_debug_ram;
    fprintf(stderr, "urth: grab\r\n");
    u3m_grab(u3_none);
    fprintf(stderr, "urth: grab done\r\n");
  }
  return 0;
}

/* _stat_sum(): the sizes of everything compiled, for comparing
**              encodings, and the time spent building it (-Dska-stat).
*/
static void
_stat_sum(void)
{
#ifdef U3NC_STAT
  //  U3NC_OPS: the ops of every program compiled, by opcode
  //
  if ( getenv("U3NC_OPS") ) {
    u3nc_census();
  }
  fprintf(stderr, "stat: %" PRIu64 " programs, %" PRIu64 " bytes, "
                  "%" PRIu64 " literals, %" PRIu64 " IML, %" PRIu64 " IMM "
                  "(%" PRIu64 " of 0, %" PRIu64 " of 1, %" PRIu64 " wide slot), "
                  "%" PRIu64 " KIL, %" PRIu64 " DRO in %" PRIu64 " bytes, "
                  "%" PRIu64 " edge blocks, %" PRIu64 " us building\r\n",
          u3nc_Stat.com_d, u3nc_Stat.byc_d, u3nc_Stat.lit_d, u3nc_Stat.iml_d,
          u3nc_Stat.imm_d, u3nc_Stat.imz_d, u3nc_Stat.imo_d, u3nc_Stat.imw_d,
          u3nc_Stat.kil_d, u3nc_Stat.dre_d, u3nc_Stat.drb_d,
          u3nc_Stat.edb_d, u3nc_Stat.bld_d);
#endif
}

/* main(): run all test cases.
*/
int
main(int argc, char* argv[])
{
  //  the build step runs the test; with U3NC_BUILD_ONLY it only builds
  //
  //  the quick tests, while the code changes:
  //    zig build nock-compile-test -Doptimize=ReleaseFast -Dno-lto
  //  all of them, the slow ones too, and the reference counts checked
  //  after every run, once it is done:
  //    U3NC_ALL=1 zig build nock-compile-test
  //
  if ( getenv("U3NC_BUILD_ONLY") ) {
    return 0;
  }

  _setup();

  //  U3NC_URTH=N: the calls of urth, N times each (_urth())
  //
  if ( getenv("U3NC_URTH") ) {
    return _urth(atoi(getenv("U3NC_URTH")));
  }

  //  U3NC_IVORY_GEN: write an ivory pill to that file, as +ivory of
  //  lib/pill.hoon does on a ship, from the sources in the directory
  //  U3NC_IVORY_SRC: hoon, arvo, lull, zuse, and the libraries ethereum,
  //  azimuth and vere (.hoon).  In u3n, and nothing else
  //
  if ( getenv("U3NC_IVORY_GEN") ) {
    static const c3_c* nam_c[] = { "hoon", "arvo", "lull", "zuse",
                                   "ethereum", "azimuth", "vere" };
    u3_noun sam = u3_nul, cor, fol;
    u3_weak pro;

    for ( c3_w i_w = 7; i_w-- > 0; ) {
      c3_c   pax_c[4096];
      size_t len_i;
      c3_c*  buf_c;

      snprintf(pax_c, sizeof(pax_c), "%s/%s.hoon",
               getenv("U3NC_IVORY_SRC"), nam_c[i_w]);
      if ( !(buf_c = _slurp(pax_c, &len_i)) ) return 1;
      sam = ( 6 == i_w ) ? u3i_bytes(len_i, (c3_y*)buf_c)
                         : u3nc(u3i_bytes(len_i, (c3_y*)buf_c), sam);
      c3_free(buf_c);
    }
    cor = _gate(
      "|=  [hon=@t arv=@t lul=@t zus=@t eth=@t azi=@t vir=@t]\n"
      "^-  [%ivory p=(list)]\n"
      "=/  mist\n"
      "  |=  [bon=path txt=@]\n"
      "  ^-  hoon\n"
      "  =+  vas=vast\n"
      "  ~|  bon\n"
      "  %+  scan  (trip txt)\n"
      "  %-  full\n"
      "  =;  fud\n"
      "    (ifix [;~(plug gay fud) gay] tall:vas(wer bon))\n"
      "  %-  star\n"
      "  ;~  pose  vul\n"
      "    %+  ifix  [fas (just `@`10)]\n"
      "    (star ;~(less (just `@`10) next))\n"
      "  ==\n"
      "=/  swel\n"
      "  |=  [tap=(trap vase) gen=hoon]\n"
      "  ^-  (trap vase)\n"
      "  =/  gun  (~(mint ut p:$:tap) %noun gen)\n"
      "  =>  [tap=tap gun=gun]\n"
      "  |.  ~+\n"
      "  =/  pro  q:$:tap\n"
      "  [[%cell p.gun p:$:tap] [.*(pro q.gun) pro]]\n"
      "=/  ver\n"
      "  =/  sub  *(trap vase)\n"
      "  =.  sub  (swat sub (rain /sys/hoon/hoon hon))\n"
      "  =.  sub  (swat sub (rain /sys/arvo/hoon arv))\n"
      "  =.  sub  (swat sub (rain /sys/lull/hoon lul))\n"
      "  =.  sub  (swat sub (rain /sys/zuse/hoon zus))\n"
      "  =.  sub  (swel sub [%ktts %ethereum (mist /lib/ethereum/hoon eth)])\n"
      "  =.  sub  (swel sub [%ktts %azimuth (mist /lib/azimuth/hoon azi)])\n"
      "  (swat sub (mist /lib/vere/hoon vir))\n"
      "=/  nok  !.\n"
      "  =>  *[ver=(trap vase) ~]\n"
      "  !=  q:$:ver\n"
      "[%ivory nok ver ~]\n",
      sam);
    fol = u3nq(9, 2, 0, 1);
    pro = _run("ivory: build", _nock_n, cor, fol);
    u3z(cor); u3z(fol);
    if ( u3_none == pro ) return 1;
    {
      u3_noun jam   = u3qe_jam(pro);
      c3_w    len_w = u3r_met(3, jam);
      c3_y*   buf_y = c3_malloc(len_w);
      FILE*   fil_u = fopen(getenv("U3NC_IVORY_GEN"), "wb");

      u3r_bytes(0, len_w, buf_y, jam);
      if ( !fil_u || (len_w != fwrite(buf_y, 1, len_w, fil_u)) ) {
        fprintf(stderr, "ivory: can't write %s\r\n", getenv("U3NC_IVORY_GEN"));
        return 1;
      }
      fclose(fil_u);
      fprintf(stderr, "ivory: %" PRIc3_w " bytes\r\n", len_w);
    }
    return 0;
  }

  //  U3NC_STEEL_GEN: write a steel pill to that file, as the generator
  //  desk/gen/steel-pill.hoon of the SKA repository does on a ship: the
  //  core's own hoon.hoon (U3NC_STEEL_SYS) built from nothing, the
  //  library (U3NC_STEEL_LIB) on it.  In u3n, and nothing else
  //
  //  U3NC_STEEL_BUG: the library keeps the spots of its source, for
  //  debugging the core; a core with them compiles three times slower
  //
  if ( getenv("U3NC_STEEL_GEN") ) {
    size_t  sys_i, lib_i;
    c3_c*   sys_c = _slurp(getenv("U3NC_STEEL_SYS"), &sys_i);
    c3_c*   lib_c = _slurp(getenv("U3NC_STEEL_LIB"), &lib_i);
    u3_noun cor, fol;
    u3_weak pro;

    if ( !sys_c || !lib_c ) return 1;
    cor = _gate(
      "|=  [sys=@t lib=@t bug=?]\n"
      "^-  [%steel p=(list)]\n"
      "=/  mist\n"
      "  |=  [bon=path txt=@]\n"
      "  ^-  hoon\n"
      "  =+  vas=vast\n"
      "  ~|  bon\n"
      "  %+  scan  (trip txt)\n"
      "  %-  full\n"
      "  =/  skip-ford\n"
      "    %-  star\n"
      "    ;~  pose  vul\n"
      "      %+  ifix  [fas (just `@`10)]\n"
      "      (star ;~(less (just `@`10) next))\n"
      "    ==\n"
      "  %+  ifix  [;~(plug gay skip-ford) gay]\n"
      "  (stag %tssg (most gap tall:vas(wer bon, bug bug)))\n"
      "=/  trap\n"
      "  =/  sub  *(trap vase)\n"
      "  =.  sub  (swat sub (rain /sys/hoon/hoon sys))\n"
      "  (swat sub (mist /lib/nock-compilation/hoon lib))\n"
      "=/  nok  !.\n"
      "  =>  [=_trap ~]  !=\n"
      "  q:$:trap\n"
      "[%steel nok trap ~]\n",
      u3nt(u3i_bytes(sys_i, (c3_y*)sys_c), u3i_bytes(lib_i, (c3_y*)lib_c),
           getenv("U3NC_STEEL_BUG") ? c3y : c3n));
    fol = u3nq(9, 2, 0, 1);
    pro = _run("steel: build", _nock_n, cor, fol);
    u3z(cor); u3z(fol);
    if ( u3_none == pro ) return 1;
    {
      u3_noun jam   = u3qe_jam(pro);
      c3_w    len_w = u3r_met(3, jam);
      c3_y*   buf_y = c3_malloc(len_w);
      FILE*   fil_u = fopen(getenv("U3NC_STEEL_GEN"), "wb");

      u3r_bytes(0, len_w, buf_y, jam);
      if ( !fil_u || (len_w != fwrite(buf_y, 1, len_w, fil_u)) ) {
        fprintf(stderr, "steel: can't write %s\r\n", getenv("U3NC_STEEL_GEN"));
        return 1;
      }
      fclose(fil_u);
      fprintf(stderr, "steel: %" PRIc3_w " bytes\r\n", len_w);
    }
    return 0;
  }

  //  U3NC_PROBE: the source of a gate on the kernel, run on the sample
  //  U3NC_PROBE_SAM (default 5) by both interpreters, and nothing else
  //
  //  U3NC_PROBE_OFF: cores whose jets to turn off first, comma-separated
  //
  if ( getenv("U3NC_PROBE") ) {
    c3_c*   sam_c = getenv("U3NC_PROBE_SAM");

    //  as the quick tests do, unless U3NC_ALL: else the stats would count
    //  the SKA core compiling itself
    //
    if ( !getenv("U3NC_ALL") ) {
      u3nc_Self = 0;
    }
    c3_c*   off_c = getenv("U3NC_PROBE_OFF");
    c3_c*   src_c = getenv("U3NC_PROBE");
    u3_noun sam   = sam_c ? atoi(sam_c) : 5;

    //  U3NC_PROBE=@file: the gate's source is that file's contents;
    //  U3NC_PROBE_FILE: the sample is that file's contents, as an atom
    //
    if ( '@' == src_c[0] ) {
      if ( !(src_c = _slurp(src_c + 1, 0)) ) return 1;
    }
    if ( getenv("U3NC_PROBE_FILE") ) {
      size_t len_i;
      c3_c*  buf_c = _slurp(getenv("U3NC_PROBE_FILE"), &len_i);

      if ( !buf_c ) return 1;
      sam = u3i_bytes(len_i, (c3_y*)buf_c);
      c3_free(buf_c);
    }

    //  U3NC_PROBE_SAMX: the sample is the product of that hoon, on the
    //  kernel (=@file: of that file's contents), computed here in u3n and
    //  not timed; `sam` in it is the sample so far (the number or the file)
    //
    if ( getenv("U3NC_PROBE_SAMX") ) {
      const c3_c* exp_c = getenv("U3NC_PROBE_SAMX");
      c3_c*       gat_c;
      u3_noun     gat, fol;
      u3_weak     pro;

      if ( '@' == exp_c[0] ) {
        if ( !(exp_c = _slurp(exp_c + 1, 0)) ) return 1;
      }
      gat_c = c3_malloc(strlen(exp_c) + 32);
      sprintf(gat_c, "|=  sam=@\n%s\n", exp_c);
      gat = _gate_soft(gat_c, sam);
      c3_free(gat_c);
      if ( u3_none == gat ) return 1;
      fol = u3nq(9, 2, 0, 1);
      pro = _run("probe sample", _nock_n, gat, fol);
      u3z(gat); u3z(fol);
      if ( u3_none == pro ) return 1;
      sam = pro;
    }

    u3_weak cor   = _gate_soft(src_c, sam);

    if ( u3_none == cor ) return 1;

    if ( off_c ) {
      c3_c* key_c = c3_malloc(strlen(off_c) + 3);
      snprintf(key_c, strlen(off_c) + 3, ",%s,", off_c);
      u3h_walk_with(u3H->rod_u.ska.pax_p, _off_cb, key_c);
      u3d_hot();
      c3_free(key_c);
      fprintf(stderr, "probe: %" PRIc3_w " arms off\r\n", _off_w);
    }

    //  U3NC_PROBE_FILL=n: first run n other gates compiled, each an entry
    //  program of the formula the probe is entered with: what the entry
    //  lookup costs among many
    //
    if ( getenv("U3NC_PROBE_FILL") ) {
      c3_w    fil_w = atoi(getenv("U3NC_PROBE_FILL"));
      u3_noun fol   = u3nq(9, 2, 0, 1);

      for ( c3_w i_w = 0; i_w < fil_w; i_w++ ) {
        c3_c    gat_c[64];
        u3_noun gat, gon;

        snprintf(gat_c, sizeof(gat_c),
                 "|=(a=@ (add (mul a %" PRIc3_w ") %" PRIc3_w "))",
                 1 + (i_w / 1000), i_w % 1000);
        gat = _gate(gat_c, 1);
        gon = u3m_soft(0, _nock_nc, u3nc(gat, u3k(fol)));
        u3z(gon);
      }
      u3z(fol);
      fprintf(stderr, "probe: %" PRIc3_w " gates compiled first\r\n", fil_w);
    }

    c3_i ret_i = _test(getenv("U3NC_PROBE_NAME") ? getenv("U3NC_PROBE_NAME")
                                                 : "probe",
                       cor, u3nq(9, 2, 0, 1), 1);

    //  U3NC_PIER: the image, with the programs the probe compiled, saved
    //  for the next process
    //
    if ( getenv("U3NC_PIER") ) {
      u3m_save();
      fprintf(stderr, "pier: saved, %" PRIc3_w " direct programs\r\n",
              u3h_wyt(u3H->rod_u.ska.dir_p));
    }

    //  U3NC_REGS: the argument counts of the programs compiled
    //
    if ( getenv("U3NC_REGS") ) {
      u3nc_regs();
    }

    //  U3NC_HOT=n: the n programs that made the most cells, and
    //  U3NC_HOT_DUMP=k of them in full (-Dska-stat)
    //
#ifdef U3NC_STAT
    if ( getenv("U3NC_HOT") ) {
      u3nc_hot(atoi(getenv("U3NC_HOT")),
               getenv("U3NC_HOT_DUMP") ? atoi(getenv("U3NC_HOT_DUMP")) : 0);
    }
#endif

    _stat_sum();
    return ret_i ? 0 : 1;
  }

  //  U3NC_MINT: a hoon file, parsed in u3n untimed as a list of hoons
  //  (like ford and the steel pill generator), then
  //  (~(mint ut -:!>(..ride)) %noun gen) in both interpreters, and nothing
  //  else
  //
  if ( getenv("U3NC_MINT") ) {
    FILE*   fil_u = fopen(getenv("U3NC_MINT"), "rb");
    c3_y*   buf_y;
    long    len_l;
    u3_noun txt, gen, cor;

    if ( !fil_u ) {
      fprintf(stderr, "mint: can't open %s\r\n", getenv("U3NC_MINT"));
      return 1;
    }
    fseek(fil_u, 0, SEEK_END);
    len_l = ftell(fil_u);
    fseek(fil_u, 0, SEEK_SET);
    buf_y = c3_malloc(len_l);
    if ( (size_t)len_l != fread(buf_y, 1, len_l, fil_u) ) {
      fprintf(stderr, "mint: short read\r\n");
      return 1;
    }
    fclose(fil_u);
    txt = u3i_bytes(len_l, buf_y);
    c3_free(buf_y);

    {
      //  U3NC_MINT_REAM: one hoon, as +ream parses it (hoon.hoon)
      //
      u3_noun gat = getenv("U3NC_MINT_REAM")
        ? u3v_wish("ream")
        : u3v_wish("|=  txt=@t\n"
                   "%+  scan  (trip txt)\n"
                   "%-  full\n"
                   "(ifix [gay gay] (stag %tssg (most gap tall:vast)))\n");
      u3_noun rem = u3nc(u3k(u3h(gat)), u3nc(txt, u3k(u3t(u3t(gat)))));
      u3_noun fol = u3nq(9, 2, 0, 1);
      u3_weak pro = _run("mint: parse", _nock_n, rem, fol);

      u3z(gat); u3z(rem); u3z(fol);
      if ( u3_none == pro ) {
        return 1;
      }
      gen = pro;
    }
    //  U3NC_MINT_SUT=noun: against %noun, as hoon.hoon is compiled
    //
    cor = ( getenv("U3NC_MINT_SUT") && !strcmp(getenv("U3NC_MINT_SUT"), "noun") )
        ? _gate("|=  gen=hoon\n"
                "(~(mint ut %noun) %noun gen)\n", gen)
        : _gate("=/  sut  -:!>(..ride)\n"
                "|=  gen=hoon\n"
                "(~(mint ut sut) %noun gen)\n", gen);
    {
      c3_i    ret_i = _test("mint", u3k(cor), u3nq(9, 2, 0, 1), 1);
      u3_noun fol   = u3nq(9, 2, 0, 1);

      //  U3NC_MINT_REPS: that many more compiled runs, for the steady
      //  state (a second run may still compile entries)
      //
      for ( c3_w i_w = 0;
            i_w < (getenv("U3NC_MINT_REPS") ? (c3_w)atoi(getenv("U3NC_MINT_REPS")) : 0);
            i_w++ )
      {
        u3z(_run("u3nc again ", _nock_nc, cor, fol));
      }
      u3z(fol);
      u3z(cor);
      return ret_i ? 0 : 1;
    }
  }

#ifdef U3NC_JIT
  //  U3NC_LIFE: the tests of the stack and of the arena of machine
  //  functions, and nothing else
  //
  if ( getenv("U3NC_LIFE") ) {
    return (  _test_deep() && _test_lost() && _test_gone(0, 1)
           && _test_life() && _test_gone(1, 3) ) ? 0 : 1;
  }
  //  U3NC_FAMS: the test of every op family, and nothing else
  //
  if ( getenv("U3NC_FAMS") ) {
    if ( !getenv("U3NC_ALL") ) {
      u3nc_Self = 0;
    }
    return (_test_fams() && _test_home()) ? 0 : 1;
  }
#endif

  //  U3NC_BOOT: the tests of u3d_boot() and u3d_hot(), and nothing else
  //
  if ( getenv("U3NC_BOOT") ) {
    return (  _test_hot("scot", "|=  n=@\n^-  @t\n(scot %ud n)\n", 5)
           && _test_rung()
           && _test_boot() )
           ? 0 : 1;
  }

  //  the quick tests run the SKA core in u3n: compiling its own code, on
  //  its first poke, would be most of their time
  //
  if ( !getenv("U3NC_ALL") ) {
    u3nc_Self = 0;
  }

  //  U3NC_TAILS: the tests of the calls made tail calls, and nothing else
  //
  if ( getenv("U3NC_TAILS") ) {
    return _test_tail() ? 0 : 1;
  }

  //  U3NC_JETS: the tests of the jets, and nothing else; =1 all of
  //  them, else a comma-separated list of their names
  //
  if ( getenv("U3NC_JETS") ) {
    c3_i ret_i = _test_jets(_jets_len());
    _stat_sum();
    return ret_i ? 0 : 1;
  }

  if ( !_test("inc", 42, u3nt(4, 0, 1), 0) ) {
    exit(1);
  }

  if ( !_test_ackermann() ) {
    exit(1);
  }

  if ( !_test_iter_dec() ) {
    exit(1);
  }

  if ( !_test_iter_vint() ) {
    exit(1);
  }

  if ( !_test_iter_add() ) {
    exit(1);
  }

  if ( !_test_scot_tail() ) {
    exit(1);
  }

  if ( !_test_scot() ) {
    exit(1);
  }

  if ( !_test_scot_loop() ) {
    exit(1);
  }

  if ( !_test_memo_toss() ) {
    exit(1);
  }

  if ( !_test_memo_keep() ) {
    exit(1);
  }

  if ( !_test_memo_jet() ) {
    exit(1);
  }

  if ( !_test_memo_mono() ) {
    exit(1);
  }

  if ( !_test_dies() ) {
    exit(1);
  }

  if ( !_test_twice() ) {
    exit(1);
  }

  if ( !_test_twice_call() ) {
    exit(1);
  }

  if ( !_test_cycle() ) {
    exit(1);
  }

  if ( !_test_swap() ) {
    exit(1);
  }

  if ( !_test_partial() ) {
    exit(1);
  }

  if ( !_test_equal() ) {
    exit(1);
  }

  if ( !_test_fork() ) {
    exit(1);
  }

  if ( !_test_unused() ) {
    exit(1);
  }

  if ( !_test_bignum() ) {
    exit(1);
  }

  if ( !_test_rebuild() ) {
    exit(1);
  }

  if ( !_test_owned() ) {
    exit(1);
  }

  if ( !_test_sew() ) {
    exit(1);
  }

  if ( !_test_fast() ) {
    exit(1);
  }

  if ( !_test_fast_odd() ) {
    exit(1);
  }

  if ( !_test_atom_fol() ) {
    exit(1);
  }

  if ( !_test_ent_seek() ) {
    exit(1);
  }

  if ( !_test_flags() ) {
    exit(1);
  }

  if ( !_test_mean() ) {
    exit(1);
  }

  if ( !_test_fold() ) {
    exit(1);
  }

  if ( !_test_fold_jet() ) {
    exit(1);
  }

  if ( !_test_fold_safe() ) {
    exit(1);
  }
  if ( !_test_ends() ) {
    exit(1);
  }

  if ( !_test_leap() ) {
    exit(1);
  }

  if ( !_test_seen() ) {
    exit(1);
  }

  if ( !_test_switch() ) {
    exit(1);
  }

  if ( !_test_entry() ) {
    exit(1);
  }

  if ( !_test_ska() ) {
    exit(1);
  }

  if ( !_test_bare() ) {
    exit(1);
  }

  if ( !_test_hot("scot", "|=  n=@\n^-  @t\n(scot %ud n)\n", 5) ) {
    exit(1);
  }

  if ( !_test_rung() ) {
    exit(1);
  }

  if ( !_test_redo() ) {
    exit(1);
  }

  if ( !_test_drop() ) {
    exit(1);
  }

  if ( !_test_sand() ) {
    exit(1);
  }

  if ( !_test_rows() ) {
    exit(1);
  }

  if ( !_test_memo_cap() ) {
    exit(1);
  }

  if ( !_test_alias() ) {
    exit(1);
  }

  if ( !_test_part() ) {
    exit(1);
  }

  if ( !_test_tail() ) {
    exit(1);
  }

  //  the slow tests, U3NC_ALL: each boot of the core recompiles it, and
  //  every jet compiles a caller of its own
  //
  if ( getenv("U3NC_ALL") ) {
    if ( !_test_boot() ) {
      exit(1);
    }

    if ( !_test_jets(_jets_len()) ) {
      exit(1);
    }
  }

#ifdef U3NC_JIT
  if ( !_test_fams() ) {
    exit(1);
  }

  if ( !_test_home() ) {
    exit(1);
  }

  if ( !_test_deep() ) {
    exit(1);
  }

  if ( !_test_lost() ) {
    exit(1);
  }

  //  last: they drop every program
  //
  if ( !_test_gone(0, 1) ) {
    exit(1);
  }

  if ( !_test_life() ) {
    exit(1);
  }

  if ( !_test_gone(1, 3) ) {
    exit(1);
  }
#endif

  if ( !_test_fast_lie() ) {
    exit(1);
  }

  //  GC
  //
  u3m_grab(u3_none);

  _stat_sum();

  fprintf(stderr, "test nock compile: ok%s\r\n",
          getenv("U3NC_ALL") ? "" : " (quick: U3NC_ALL=1 for all of them)");
  return 0;
}
