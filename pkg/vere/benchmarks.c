/// @file

#include "noun.h"
#include "jets/q.h"
#include "ur/ur.h"
#include "vere.h"

#include <time.h>

/* _setup(): prepare for tests.
*/
static void
_setup(void)
{
  u3m_boot_lite(1 << 25);
}

/* _bench_ns(): monotonic timestamp in nanoseconds.
*/
static c3_d
_bench_ns(void)
{
  struct timespec tim_u;
  clock_gettime(CLOCK_MONOTONIC, &tim_u);
  return ((c3_d)tim_u.tv_sec * 1000000000ULL) + (c3_d)tim_u.tv_nsec;
}

/* _bench_print(): print elapsed time under a label.
*/
static void
_bench_print(const c3_c* lab_c, c3_d ned_d)
{
  fprintf(stderr, "  %-18s %8.2f ms\r\n", lab_c, (double)ned_d / 1e6);
}

/* _ames_writ_ex(): |hi packet from fake ~zod to fake ~nec
*/
static u3_noun
_ames_writ_ex(void)
{
  c3_y  bod_y[63] = {
    0x30, 0x90, 0x2d,  0x0,  0x0,  0x0,  0x1,  0x0,  0x9, 0xc0, 0xd0,
     0x0,  0x4, 0x40, 0x30, 0xf4,  0xa, 0x3d, 0x45, 0x86, 0x66, 0x2c,
     0x2, 0x38, 0xf8, 0x72, 0xa3,  0x9, 0xf6,  0x6, 0xf3,  0x0, 0xbe,
    0x67, 0x61, 0x49, 0x50,  0x4, 0x3c, 0x13, 0xb2, 0x96, 0x42, 0x1b,
    0x62, 0xac, 0x97, 0xff, 0x24, 0xeb, 0x69, 0x1b, 0xb2, 0x60, 0x72,
     0xa, 0x53, 0xdf, 0xe8, 0x8a, 0x9c, 0x6f, 0xb3
  };
  u3_noun lan = u3nc(0, 1);
  u3_noun cad = u3nt(c3__send, lan, u3i_bytes(sizeof(bod_y), bod_y));
  u3_noun wir = u3nt(c3__newt, 0x1234, u3_nul);
  u3_noun ovo = u3nc(u3nc(u3_blip, wir), cad);
  u3_noun wen;

  {
    struct timeval tim_u;
    gettimeofday(&tim_u, 0);
    wen = u3m_time_in_tv(&tim_u);
  }

  return u3nt(c3__work, 0, u3nc(wen, ovo));
}

static void
_jam_bench(void)
{
  c3_d ber_d;
  c3_w i_w, max_w = 10000;
  u3_noun wit = _ames_writ_ex();

  fprintf(stderr, "\r\njam microbenchmark:\r\n");

  {
    ber_d = _bench_ns();

    {
      u3i_slab sab_u;

      for ( i_w = 0; i_w < max_w; i_w++ ) {
        u3s_jam(&sab_u, wit);
        u3i_slab_free(&sab_u);
      }
    }

    _bench_print("jam og:", _bench_ns() - ber_d);
  }

  {
    ber_d = _bench_ns();

    {
      c3_d  len_d;
      c3_y* byt_y;

      for ( i_w = 0; i_w < max_w; i_w++ ) {
        u3s_jam_xeno(wit, &len_d, &byt_y);
        c3_free(byt_y);
      }
    }

    _bench_print("jam xeno:", _bench_ns() - ber_d);
  }

  {
    ber_d = _bench_ns();

    {
      c3_d  len_d;
      c3_y* byt_y;

      for ( i_w = 0; i_w < max_w; i_w++ ) {
        u3s_ram_xeno(wit, &len_d, &byt_y);
        c3_free(byt_y);
      }
    }

    _bench_print("ram xeno:", _bench_ns() - ber_d);
  }

  while ( 1 ) {
    ur_root_t* rot_u = ur_root_init();
    c3_d       len_d;
    c3_y*      byt_y;
    ur_nref      ref;

    u3s_jam_xeno(wit, &len_d, &byt_y);
    if ( ur_cue_good != ur_cue(rot_u, len_d, byt_y, &ref) ) {
      fprintf(stderr, " jam bench: cue failed wtf\r\n");
      break;
    }

    c3_free(byt_y);

    {
      ber_d = _bench_ns();

      for ( i_w = 0; i_w < max_w; i_w++ ) {
        ur_jam(rot_u, ref, &len_d, &byt_y);
        c3_free(byt_y);
      }

      _bench_print("jam cons:", _bench_ns() - ber_d);
    }

    {
      ber_d = _bench_ns();

      {
        ur_jam_t *jam_u = ur_jam_init(rot_u);
        c3_d      len_d;
        c3_y*     byt_y;

        for ( i_w = 0; i_w < max_w; i_w++ ) {
          ur_jam_with(jam_u, ref, &len_d, &byt_y);
          c3_free(byt_y);
        }

        ur_jam_done(jam_u);
      }

      _bench_print("jam cons with:", _bench_ns() - ber_d);
    }

    ur_root_free(rot_u);
    break;
  }

  u3z(wit);
}

/* _jam_mold(): a noun to jam, of shape [kin_w] and size [siz_w]:
**
**     0: the ames event
**     1: a list of small atoms, all distinct
**     2: a list of 256-bit atoms, all distinct
**     3: a list of small cells, most of them equal to another by value,
**        none by reference
**     4: a balanced tree of distinct atoms
**     5: a list of zeros
*/
static u3_noun
_jam_mold(c3_w kin_w, c3_w siz_w)
{
  u3_noun som = u3_nul;
  c3_w    i_w;

  switch ( kin_w ) {
    default: u3_assert(0);

    case 0: return _ames_writ_ex();

    case 1: {
      for ( i_w = 0; i_w < siz_w; i_w++ ) {
        som = u3nc((i_w * 7919) + 1, som);
      }
    } break;

    case 2: {
      c3_d rng_d = 0x9e3779b97f4a7c15ULL;
      c3_y byt_y[32];
      c3_w j_w;

      for ( i_w = 0; i_w < siz_w; i_w++ ) {
        for ( j_w = 0; j_w < sizeof(byt_y); j_w++ ) {
          rng_d ^= rng_d << 13;
          rng_d ^= rng_d >> 7;
          rng_d ^= rng_d << 17;
          byt_y[j_w] = (c3_y)rng_d;
        }
        byt_y[sizeof(byt_y) - 1] |= 0x80;
        som = u3nc(u3i_bytes(sizeof(byt_y), byt_y), som);
      }
    } break;

    case 3: {
      for ( i_w = 0; i_w < siz_w; i_w++ ) {
        som = u3nc(u3nt(i_w % 16, i_w % 7, 0), som);
      }
    } break;

    case 4: {
      u3_noun* lev = c3_malloc(siz_w * sizeof(*lev));

      for ( i_w = 0; i_w < siz_w; i_w++ ) {
        lev[i_w] = (i_w * 104729) + 5;
      }

      while ( siz_w > 1 ) {
        for ( i_w = 0; i_w < (siz_w / 2); i_w++ ) {
          lev[i_w] = u3nc(lev[2 * i_w], lev[(2 * i_w) + 1]);
        }
        if ( siz_w & 1 ) {
          lev[i_w++] = lev[siz_w - 1];
        }
        siz_w = i_w;
      }

      som = lev[0];
      c3_free(lev);
    } break;

    case 5: {
      for ( i_w = 0; i_w < siz_w; i_w++ ) {
        som = u3nc(0, som);
      }
    } break;
  }

  return som;
}

/* _jam_time(): the least of five timings of [rep_w] jams of [som], in
**              nanoseconds: +jam, or if [xen_o] u3s_jam_xeno().
*/
static c3_d
_jam_time(u3_noun som, c3_w rep_w, c3_o xen_o)
{
  c3_d bes_d = c3_d_max;
  c3_d ber_d;
  c3_w i_w, j_w;

  for ( j_w = 0; j_w < 5; j_w++ ) {
    ber_d = _bench_ns();

    if ( c3y == xen_o ) {
      c3_d  len_d;
      c3_y* byt_y;

      for ( i_w = 0; i_w < rep_w; i_w++ ) {
        u3s_jam_xeno(som, &len_d, &byt_y);
        c3_free(byt_y);
      }
    }
    else {
      for ( i_w = 0; i_w < rep_w; i_w++ ) {
        u3z(u3qe_jam(som));
      }
    }

    ber_d = _bench_ns() - ber_d;
    bes_d = c3_min(bes_d, ber_d);
  }

  return bes_d;
}

/* _jam_own_work(): time +jam of a noun made on this road;
**                  arg=[kin siz rep].
*/
static u3_noun
_jam_own_work(u3_noun arg)
{
  u3_noun som = _jam_mold(u3h(arg), u3h(u3t(arg)));
  c3_d  tim_d = _jam_time(som, u3t(u3t(arg)), c3n);

  u3z(som);
  return u3i_chub(tim_d);
}

/* _jam_senior_work(): time +jam of a noun senior to this road;
**                     arg=[rep som].
*/
static u3_noun
_jam_senior_work(u3_noun arg)
{
  return u3i_chub(_jam_time(u3t(arg), u3h(arg), c3n));
}

/* _jam_soft(): the time a workload produced under u3m_soft().
*/
static c3_d
_jam_soft(u3_funk fun_f, u3_noun arg)
{
  u3_noun pro = u3m_soft(0, fun_f, arg);
  c3_d  tim_d = 0;

  if ( u3_blip != u3h(pro) ) {
    fprintf(stderr, "  jam bench: workload failed\r\n");
  }
  else {
    tim_d = u3r_chub(0, u3t(pro));
  }

  u3z(pro);
  return tim_d;
}

/* _jam_row(): time the jams of one shape, each on a noun of its own:
**             u3s_jam_xeno() makes the equal cells it finds one cell,
**             and a noun jammed after it is a smaller one.
*/
static void
_jam_row(const c3_c* lab_c, c3_w kin_w, c3_w siz_w, c3_w rep_w)
{
  c3_d  own_d, sen_d, def_d, xen_d;
  u3_noun som;

  own_d = _jam_soft(_jam_own_work, u3nt(kin_w, siz_w, rep_w));
  sen_d = _jam_soft(_jam_senior_work, u3nc(rep_w, _jam_mold(kin_w, siz_w)));

  som = _jam_mold(kin_w, siz_w);
  u3a_defer_open();
  def_d = _jam_time(som, rep_w, c3n);
  u3a_defer_close();
  u3z(som);

  som   = _jam_mold(kin_w, siz_w);
  xen_d = _jam_time(som, rep_w, c3y);
  u3z(som);

  fprintf(stderr, "  %-18s %9.1f  %9.1f  %9.1f  %9.1f\r\n", lab_c,
                  (double)own_d / rep_w / 1e3, (double)sen_d / rep_w / 1e3,
                  (double)def_d / rep_w / 1e3, (double)xen_d / rep_w / 1e3);
}

/* _jam_mold_bench(): +jam by the noun's shape and by where it is:
**
**     own:      on the road that made it, every cell with a count of
**               one: no cell's number is kept by address
**     senior:   made at home and jammed on an inner road: every cell's
**               number is kept by address
**     deferred: made and jammed at home with a window of deferred
**               gains open: as for a senior noun
**
**   and u3s_jam_xeno() of it at home, for reference.
*/
static void
_jam_mold_bench(void)
{
  fprintf(stderr, "\r\njam by shape (us per jam, least of five):\r\n");
  fprintf(stderr, "  %-18s %9s  %9s  %9s  %9s\r\n",
                  "", "own", "senior", "deferred", "xeno");

  _jam_row("ames event",        0,     0, 20000);
  _jam_row("2000 atoms",        1,  2000,   200);
  _jam_row("500 256-bit atoms", 2,   500,   400);
  _jam_row("2000 equal cells",  3,  2000,   200);
  _jam_row("tree, 16384 atoms", 4, 16384,    20);
  _jam_row("20000 zeros",       5, 20000,     5);
}

static void
_cue_bench(void)
{
  c3_d ber_d;
  c3_w i_w, max_w = 20000;
  u3_atom vat = u3ke_jam(_ames_writ_ex());

  fprintf(stderr, "\r\ncue microbenchmark:\r\n");

  {
    ber_d = _bench_ns();

    for ( i_w = 0; i_w < max_w; i_w++ ) {
      u3z(u3s_cue(vat));
    }

    _bench_print("cue og:", _bench_ns() - ber_d);
  }

  {
    ber_d = _bench_ns();

    for ( i_w = 0; i_w < max_w; i_w++ ) {
      u3z(u3s_cue_atom(vat));
    }

    _bench_print("cue atom:", _bench_ns() - ber_d);
  }

  {
    ber_d = _bench_ns();

    {
      c3_d  len_d = u3r_met(3, vat);
      // XX assumes little-endian
      //
      c3_y* byt_y = ( c3y == u3a_is_cat(vat) )
                  ? (c3_y*)&vat
                  : (c3_y*)((u3a_atom*)u3a_to_ptr(vat))->buf_w;

      for ( i_w = 0; i_w < max_w; i_w++ ) {
        u3z(u3s_cue_xeno(len_d, byt_y));
      }
    }

    _bench_print("cue xeno:", _bench_ns() - ber_d);
  }

  {
    ber_d = _bench_ns();

    {
      u3_cue_xeno* sil_u = u3s_cue_xeno_init();

      c3_d  len_d = u3r_met(3, vat);
      // XX assumes little-endian
      //
      c3_y* byt_y = ( c3y == u3a_is_cat(vat) )
                  ? (c3_y*)&vat
                  : (c3_y*)((u3a_atom*)u3a_to_ptr(vat))->buf_w;

      for ( i_w = 0; i_w < max_w; i_w++ ) {
        u3z(u3s_cue_xeno_with(sil_u, len_d, byt_y));
      }

      u3s_cue_xeno_done(sil_u);
    }

    _bench_print("cue xeno with:", _bench_ns() - ber_d);
  }

  {
    ber_d = _bench_ns();

    {
      c3_d  len_d = u3r_met(3, vat);
      // XX assumes little-endian
      //
      c3_y* byt_y = ( c3y == u3a_is_cat(vat) )
                  ? (c3_y*)&vat
                  : (c3_y*)((u3a_atom*)u3a_to_ptr(vat))->buf_w;

      for ( i_w = 0; i_w < max_w; i_w++ ) {
        ur_cue_test(len_d, byt_y);
      }
    }

    _bench_print("cue test:", _bench_ns() - ber_d);
  }

  {
    ber_d = _bench_ns();

    {
      ur_cue_test_t *t = ur_cue_test_init();

      c3_d  len_d = u3r_met(3, vat);
      // XX assumes little-endian
      //
      c3_y* byt_y = ( c3y == u3a_is_cat(vat) )
                  ? (c3_y*)&vat
                  : (c3_y*)((u3a_atom*)u3a_to_ptr(vat))->buf_w;

      for ( i_w = 0; i_w < max_w; i_w++ ) {
        ur_cue_test_with(t, len_d, byt_y);
      }

      ur_cue_test_done(t);
    }

    _bench_print("cue test with:", _bench_ns() - ber_d);
  }

  {
    ber_d = _bench_ns();

    {
      ur_root_t* rot_u = ur_root_init();
      ur_nref      ref;
      c3_d  len_d = u3r_met(3, vat);
      // XX assumes little-endian
      //
      c3_y* byt_y = ( c3y == u3a_is_cat(vat) )
                  ? (c3_y*)&vat
                  : (c3_y*)((u3a_atom*)u3a_to_ptr(vat))->buf_w;

      for ( i_w = 0; i_w < max_w; i_w++ ) {
        ur_cue(rot_u, len_d, byt_y, &ref);
      }

      ur_root_free(rot_u);
    }

    _bench_print("cue cons:", _bench_ns() - ber_d);
  }

  {
    ber_d = _bench_ns();

    {
      ur_root_t* rot_u;
      ur_nref      ref;
      c3_d  len_d = u3r_met(3, vat);
      // XX assumes little-endian
      //
      c3_y* byt_y = ( c3y == u3a_is_cat(vat) )
                  ? (c3_y*)&vat
                  : (c3_y*)((u3a_atom*)u3a_to_ptr(vat))->buf_w;

      for ( i_w = 0; i_w < max_w; i_w++ ) {
        rot_u = ur_root_init();
        ur_cue(rot_u, len_d, byt_y, &ref);
        ur_root_free(rot_u);
      }
    }

    _bench_print("cue re-cons:", _bench_ns() - ber_d);
  }

  u3z(vat);
}

static u3_noun
_cue_loop(u3_atom a)
{
  c3_w i_w, max_w = 20000;

  for ( i_w = 0; i_w < max_w; i_w++ ) {
    u3z(u3s_cue(a));
  }

  return u3_blip;
}

static u3_noun
_cue_atom_loop(u3_atom a)
{
  c3_w i_w, max_w = 20000;

  for ( i_w = 0; i_w < max_w; i_w++ ) {
    u3z(u3s_cue_atom(a));
  }

  return u3_blip;
}

static void
_cue_soft_bench(void)
{
  c3_d ber_d;
  u3_atom vat = u3ke_jam(_ames_writ_ex());

  fprintf(stderr, "\r\ncue virtual microbenchmark:\r\n");

  {
    ber_d = _bench_ns();

    u3z(u3m_soft(0, _cue_loop, u3k(vat)));

    _bench_print("cue virtual og:", _bench_ns() - ber_d);
  }

  {
    ber_d = _bench_ns();

    u3z(u3m_soft(0, _cue_atom_loop, u3k(vat)));

    _bench_print("cue virtual atom:", _bench_ns() - ber_d);
  }

  u3z(vat);
}

/* _alloc_cons_work(): build and discard lists; arg=[rep len].
*/
static u3_noun
_alloc_cons_work(u3_noun arg)
{
  c3_w rep_w = u3h(arg);
  c3_w len_w = u3t(arg);
  c3_w i_w;

  for ( i_w = 0; i_w < rep_w; i_w++ ) {
    u3z(u3qb_reap(len_w, u3_blip));
  }

  return u3_blip;
}

/* _alloc_keep_work(): gain and lose an indirect noun, which is senior
**                     to an inner road that runs this; arg=[rep noun].
*/
static u3_noun
_alloc_keep_work(u3_noun arg)
{
  c3_w    rep_w = u3h(arg);
  u3_noun non   = u3t(arg);
  c3_w    i_w;

  for ( i_w = 0; i_w < rep_w; i_w++ ) {
    u3z(u3k(non));
  }

  return u3_blip;
}

/* _alloc_mine_work(): gain and lose an indirect noun made on the
**                     road that runs this; arg=rep.
*/
static u3_noun
_alloc_mine_work(u3_noun arg)
{
  c3_w    rep_w = arg;
  u3_noun non   = u3i_string("a relatively unexceptional noun");
  c3_w    i_w;

  for ( i_w = 0; i_w < rep_w; i_w++ ) {
    u3z(u3k(non));
  }

  u3z(non);
  return u3_blip;
}

/* _alloc_atom_work(): churn indirect atoms by repeated addition;
**                     arg=[rep bex].
*/
static u3_noun
_alloc_atom_work(u3_noun arg)
{
  c3_w    rep_w = u3h(arg);
  u3_noun big   = u3qc_bex(u3t(arg));
  u3_noun pro   = u3k(big);
  c3_w    i_w;

  for ( i_w = 0; i_w < rep_w; i_w++ ) {
    pro = u3ka_add(pro, u3k(big));
  }

  u3z(pro);
  u3z(big);
  return u3_blip;
}

/* _alloc_cue_work(): cue a jammed noun; arg=[rep vat].
*/
static u3_noun
_alloc_cue_work(u3_noun arg)
{
  c3_w    rep_w = u3h(arg);
  u3_atom vat   = u3t(arg);
  c3_w    i_w;

  for ( i_w = 0; i_w < rep_w; i_w++ ) {
    u3z(u3s_cue(vat));
  }

  return u3_blip;
}

/* _alloc_copy_work(): build a list to be copied out of the road; arg=len.
*/
static u3_noun
_alloc_copy_work(u3_noun arg)
{
  return u3qb_reap(arg, u3_blip);
}

/* _alloc_run(): time [rep_w] u3m_soft() invocations of [fun_f].
*/
static c3_d
_alloc_run(u3_funk fun_f, u3_noun arg, c3_w rep_w)
{
  c3_d ber_d, end_d;
  c3_w i_w;

  ber_d = _bench_ns();

  for ( i_w = 0; i_w < rep_w; i_w++ ) {
    u3_noun pro = u3m_soft(0, fun_f, u3k(arg));

    if ( u3_blip != u3h(pro) ) {
      fprintf(stderr, "  alloc bench: workload failed\r\n");
    }

    u3z(pro);
  }

  end_d = _bench_ns();
  u3z(arg);
  return end_d - ber_d;
}

/* _alloc_run_home(): time [rep_w] direct invocations of [fun_f]
**                    on the home road.  [fun_f] must not consume
**                    or return allocations.
*/
static c3_d
_alloc_run_home(u3_funk fun_f, u3_noun arg, c3_w rep_w)
{
  c3_d ber_d, end_d;
  c3_w i_w;

  ber_d = _bench_ns();

  for ( i_w = 0; i_w < rep_w; i_w++ ) {
    u3z(fun_f(arg));
  }

  end_d = _bench_ns();
  u3z(arg);
  return end_d - ber_d;
}

/* _alloc_row(): run a workload on an inner road and, if [hom_o], on
**               the home road, and print the home time's ratio to the
**               inner one.
*/
static void
_alloc_row(const c3_c* lab_c,
           u3_funk     fun_f,
           u3_noun     arg,
           c3_w        rep_w,
           c3_o        hom_o)
{
  c3_d inn_d = _alloc_run(fun_f, u3k(arg), rep_w);

  fprintf(stderr, "  %-12s %8.2f ms", lab_c, (double)inn_d / 1e6);

  if ( c3y == hom_o ) {
    c3_d hom_d = _alloc_run_home(fun_f, u3k(arg), rep_w);

    fprintf(stderr, "  %8.2f ms (%.2fx)",
                    (double)hom_d / 1e6, (double)hom_d / (double)inn_d);
  }
  else {
    fprintf(stderr, "  %11s", "-");
  }

  fprintf(stderr, "\r\n");
  u3z(arg);
}

/* _alloc_bench(): allocator workloads on an inner road, where each
**                 runs under u3m_soft(), with home-road timings for
**                 reference.
*/
static void
_alloc_bench(void)
{
  fprintf(stderr, "\r\nallocator microbenchmark "
                  "(ratios to the inner road):\r\n");
  fprintf(stderr, "  %-12s %11s  %11s\r\n", "", "inner", "home");

  _alloc_row("cons", _alloc_cons_work, u3nc(50, 10000), 10, c3y);

  _alloc_row("keep senior", _alloc_keep_work,
             u3nc(1000000, u3i_string("a relatively unexceptional noun")),
             10, c3y);

  _alloc_row("keep own", _alloc_mine_work, 1000000, 10, c3y);

  _alloc_row("atoms", _alloc_atom_work, u3nc(2000, 4096), 20, c3y);

  _alloc_row("cue", _alloc_cue_work,
             u3nc(2000, u3ke_jam(_ames_writ_ex())),
             10, c3y);

  //  no home-road run: the workload measures the copy out of the road
  //
  _alloc_row("copy out", _alloc_copy_work, 20000, 100, c3n);
}

static void
_edit_bench_impl(c3_w max_w)
{
  u3_assert( max_w && (c3y == u3a_is_cat((c3_w)max_w)) );

  c3_w* axe_w = c3_calloc(((max_w + (u3a_word_bits - 1)) >> u3a_word_bits_log) * sizeof(c3_w));
  c3_w  bit_w;
  u3_noun lit = u3qb_reap(max_w, 1);
  u3_noun axe;

  axe_w[0] = bit_w = 2;

  do {
    axe = u3i_words((bit_w + (u3a_word_bits - 1)) >> u3a_word_bits_log, axe_w);
    lit = u3i_edit(lit, axe, 2);
    u3z(axe);

    axe_w[bit_w >> u3a_word_bits_log] |= (c3_w)1 << (bit_w & (u3a_word_bits - 1));
    bit_w++;
  }
  while ( bit_w <= max_w );

  u3z(lit);
  c3_free(axe_w);
}

static void
_edit_bench(void)
{
  c3_d ber_d;

  fprintf(stderr, "\r\nopcode 10 microbenchmark:\r\n");

  {
    ber_d = _bench_ns();

    _edit_bench_impl(1000);

    _bench_print("opcode 10 1k list:", _bench_ns() - ber_d);
  }

  {
    ber_d = _bench_ns();

    _edit_bench_impl(10000);

    _bench_print("opcode 10 10k list:", _bench_ns() - ber_d);
  }
}

/* main(): run all benchmarks
*/
/* _hop_run(): enter and leave a road [num_w] times, making and freeing
**   [cel_w] cells on each; ns a hop.
*/
static double
_hop_run(c3_w num_w, c3_w cel_w)
{
  c3_d ber_d = _bench_ns();
  c3_w i_w, j_w;

  for ( i_w = 0; i_w < num_w; i_w++ ) {
    u3_noun som = u3_nul;

    u3m_hate(0);
    for ( j_w = 0; j_w < cel_w; j_w++ ) som = u3nc(j_w, som);
    u3z(som);
    u3m_love(u3_nul);
  }
  return (double)(_bench_ns() - ber_d) / (double)num_w;
}

/* _hop_row(): a road's entry and exit with [cel_w] cells made on it,
**   from home and from an inner road.
*/
static void
_hop_row(const c3_c* lab_c, c3_w cel_w)
{
  c3_w   num_w = 200000;
  double hom_f = _hop_run(num_w, cel_w);
  double inn_f;

  u3m_hate(0);
  inn_f = _hop_run(num_w, cel_w);
  u3m_love(u3_nul);

  fprintf(stderr, "  %-12s %8.1f ns  %8.1f ns\r\n", lab_c, inn_f, hom_f);
}

/* _hop_bench(): the cost of a road: its entry and exit, unused and with
**   cells made on it.
*/
static void
_hop_bench(void)
{
  fprintf(stderr, "\r\nroad entry and exit:\r\n");
  fprintf(stderr, "  %-12s %11s  %11s\r\n", "", "inner", "home");

  _hop_row("unused", 0);
  _hop_row("1 cell", 1);
  _hop_row("16 cells", 16);
  _hop_row("256 cells", 256);
}

int
main(int argc, char* argv[])
{
  _setup();

  _jam_bench();
  _jam_mold_bench();
  _cue_bench();
  _cue_soft_bench();
  _alloc_bench();
  _hop_bench();
  _edit_bench();

  //  GC
  //
  u3m_grab();

  return 0;
}
