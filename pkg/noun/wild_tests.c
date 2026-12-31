/// @file
#include "noun.h"
#include "jets/w.h"

static c3_d add_d, luck_d, slar_d;
static c3_t punt_t;

static u3_noun
_count_add(u3_noun cor)
{
  if ( punt_t ) return u3_none;
  add_d++;
  return u3wa_add(cor);
}

static u3_noun
_count_luck(u3_noun cor)
{
  u3_noun pro = u3wee_luck(cor);
  if ( u3_none != pro ) luck_d++;
  return pro;
}

static u3_noun
_count_slar(u3_noun cor)
{
  u3_noun pro = u3wee_slar(cor);
  if ( u3_none != pro ) slar_d++;
  return pro;
}

//  Use the real drivers. Count dispatch independently of the product.
//
static void
_count_jets(void)
{
  for ( c3_l i = 1; i < u3D.len_l; i++ ) {
    u3j_harm* arm_u = u3D.ray_u[i].arm_u;
    if ( arm_u && arm_u->fun_f == u3wa_add ) arm_u->fun_f = _count_add;
    if ( arm_u && arm_u->fun_f == u3wee_luck ) arm_u->fun_f = _count_luck;
    if ( arm_u && arm_u->fun_f == u3wee_slar ) arm_u->fun_f = _count_slar;
  }
}

static u3_noun
_hint(u3_noun clu, u3_noun fol)
{
  return u3nt(11, u3nt(c3__wild, 1, clu), fol);
}

//  Deliberately distinguish interpreted [0 12] from native addition.
//
static u3_noun
_gate(u3_noun a, u3_noun ctx)
{
  return u3nt(u3nc(0, 12), u3nc(a, 22), ctx);
}

static u3_noun
_clue(u3_noun ctx)
{
  u3_noun pax = u3nq(c3__add, c3__one, u3i_string("k.135"), 0);
  return u3nc(u3nt(pax, u3nt(0, 1, 0), _gate(0, ctx)), 0);
}

//  Enter the very same bytecode program via Nock 2 in every scope.
//
static u3_noun
_call(void)
{
  return u3nt(2, u3nc(0, 1), u3nc(1, u3nq(9, 2, 0, 1)));
}

static void
_repeat(u3_noun bus, u3_noun fol)
{
  for ( c3_w i = 0; i < 100; i++ ) {
    u3_noun pro = u3m_soft_nock(u3k(bus), u3k(fol));
    u3_assert(42 == pro);
    u3_assert(u3_nul == u3R->wil);
  }
  fprintf(stderr, "wild: entries=%" PRIu64 " builds=%" PRIu64
                  " add=%" PRIu64 "\r\n", u3D.wil_d, u3D.bld_d, add_d);
  u3_assert(100 == u3D.wil_d && 1 == u3D.bld_d && 100 == add_d);
  u3_assert(u3_nul == u3j_stay());

  //  Discard all warm state while retaining the bytecode.
  //
  u3j_ream();
  u3_assert(42 == u3m_soft_nock(u3k(bus), u3k(fol)));
  u3_assert(2 == u3D.bld_d && 101 == add_d);
  u3m_reclaim();
  u3_assert(42 == u3m_soft_nock(bus, fol));
  u3_assert(3 == u3D.bld_d && 102 == add_d);
  u3_assert(u3_nul == u3j_stay());
}

static u3_noun
_nock(u3_noun fol)
{
  return u3n_nock_on(0, fol);
}

//  A native jet can call a prepared gate with several different samples.
//  Match the whole gate each time, including the sample for exact sockets.
//
static void
_test_gate(void)
{
  u3_noun pax = u3nq(c3__add, c3__one, u3i_string("k.135"), 0);
  u3_noun clu = u3nc(u3nt(pax, 0, _gate(20, 7)), 0);
  u3j_site sit_u;
  u3R->wil = u3j_wild(clu);
  u3j_gate_prep(&sit_u, _gate(20, 7));
  c3_d mis_d = u3D.mis_d;
  u3_assert(42 == u3j_gate_slam(&sit_u, u3nc(20, 22)));
  u3_assert(21 == u3j_gate_slam(&sit_u, u3nc(21, 22)));
  u3_assert(42 == u3j_gate_slam(&sit_u, u3nc(20, 22)));
  u3_assert(mis_d + 1 == u3D.mis_d);
  u3j_gate_lose(&sit_u);

  //  A child inherits its parent's scope. Bailing in a different scope
  //  discards only the child's binding.
  //
  u3_assert(42 == u3m_soft_nock(_gate(20, 7), _call()));
  u3_noun err = u3m_soft(0, _nock, _hint(0, u3nc(0, 0)));
  u3_assert(c3__exit == u3h(err));
  u3z(err);
  u3_assert(42 == u3n_nock_on(_gate(20, 7), _call()));
  u3z(u3R->wil);
  u3R->wil = u3_nul;
  u3z(clu);
}

//  Exercise the same program across roads, batteries and bindings.
//  Interpretation returns the first argument instead of their sum.
//
static void
_test_site(void)
{
  u3_noun fol = _hint(_clue(7), _call());
  u3_noun alt = u3nt(u3nc(1, 19), u3nc(20, 22), 7);
  u3j_ream();
  c3_d mis_d = u3D.mis_d;
  for ( c3_w i = 0; i < 10; i++ ) {
    u3_assert(42 == u3m_soft_nock(_gate(20, 7), u3k(fol)));
    u3_assert(21 == u3m_soft_nock(_gate(21, 8), u3k(fol)));
  }
  u3_assert(mis_d + 1 == u3D.mis_d);
  u3_assert(19 == u3m_soft_nock(u3k(alt), u3k(fol)));
  u3_assert(19 == u3m_soft_nock(alt, u3k(fol)));
  u3_assert(mis_d + 2 == u3D.mis_d);
  u3_assert(43 == u3m_soft_nock(_gate(21, 7), u3k(fol)));
  //  A punt at a warm site runs bytecode without poisoning the cache.
  //
  punt_t = 1;
  u3_assert(21 == u3m_soft_nock(_gate(21, 7), u3k(fol)));
  punt_t = 0;
  u3_assert(43 == u3m_soft_nock(_gate(21, 7), u3k(fol)));
  u3_assert(mis_d + 3 == u3D.mis_d);

  //  Restoring bytecode must forget process-local generation numbers.
  //
  u3n_ream();
  u3_assert(42 == u3m_soft_nock(_gate(20, 7), u3k(fol)));
  u3_assert(mis_d + 4 == u3D.mis_d);
  u3j_ream();
  u3_assert(42 == u3m_soft_nock(_gate(20, 7), fol));
  u3_assert(mis_d + 5 == u3D.mis_d);

  //  An earlier exact socket must win even after a later broad match.
  //
  u3_noun pax = u3nq(c3__mul, c3__one, u3i_string("k.135"), 0);
  u3_noun clu = u3nc(u3nt(pax, 0, _gate(20, 7)), _clue(7));
  fol = _hint(clu, _call());
  u3_assert(43 == u3m_soft_nock(_gate(21, 7), u3k(fol)));
  u3_assert(440 == u3m_soft_nock(_gate(20, 7), fol));
}

static void
_test_legacy(void)
{
  u3_noun rut = u3nc(u3nc(1, 99), 135);
  u3_noun one = u3nc(u3nc(1, 98), u3k(rut));
  u3_noun gat = _gate(20, u3k(one));
  u3_noun reg = u3nt(u3nc('k', 135), u3nc(1, 0), 0);
  u3_noun fas = u3nt(11, u3nt(c3__fast, 1, u3k(reg)), u3nc(1, u3k(rut)));

  //  A %fast in the scope must not write even an unrelated registration.
  //
  u3z(u3m_soft_nock(0, _hint(0, fas)));
  u3_assert(u3_nul == u3j_stay());

  //  Populate a legacy site. Hide it in an empty scope, then use it again.
  //
  u3C.wag_h |= u3o_hashless;
  u3j_mine(reg, rut);
  u3j_mine(u3nt(c3__one, u3nc(0, 3), 0), one);
  u3j_mine(u3nt(c3__add, u3nc(0, 7), 0), u3k(gat));
  if ( U3_WILD_ONLY ) {
    u3j_load(u3nc(u3nc(u3k(u3h(gat)), 0), 0));
    u3_assert(20 == u3n_nock_on(gat, _call()));
    u3_assert(0 == u3R->jed.cod_p);
    return;
  }
  u3_assert(42 == u3n_nock_on(u3k(gat), _call()));
  u3_assert(20 == u3n_nock_on(u3k(gat), _hint(0, _call())));
  u3_assert(42 == u3n_nock_on(gat, _call()));
}

static void
_test_scopes(void)
{
  _repeat(_gate(20, 7), _hint(_clue(7), _call()));

  //  A newly allocated equal clue at a different hint site also hits.
  //
  u3_noun alt = _hint(_clue(7), u3nq(9, 2, 0, 1));
  u3_assert(43 == u3n_nock_on(_gate(21, 7), alt));
  u3_assert(3 == u3D.bld_d);
  u3_assert(21 == u3n_nock_on(_gate(21, 8), _hint(_clue(7), _call())));
  u3_assert(21 == u3n_nock_on(_gate(21, 7), _call()));

  //  An empty inner scope must hide the outer one, then restore it.
  //
  u3_noun pair = u3nc(_hint(0, _call()), _call());
  u3_noun got = u3n_nock_on(_gate(20, 7), _hint(_clue(7), pair));
  u3_assert(c3y == u3r_p(got, 20, NULL) && 42 == u3t(got));
  u3z(got);

  //  A computed clue is evaluated but cannot authorize a jet.
  //
  u3_noun dyn = u3nc(c3__wild, u3nc(0, 1));
  u3_assert(20 == u3n_nock_on(_gate(20, 7), u3nt(11, dyn, _call())));
  dyn = u3nc(c3__wild, u3nc(0, 0));
  got = u3m_soft(0, _nock, u3nt(11, dyn, u3nc(1, 42)));
  u3_assert(c3__exit == u3h(got));
  u3z(got);

  u3_noun bad = _clue(7);
  u3_noun pax = u3h(u3h(bad));
  u3_noun ent = u3nt(u3k(pax), u3nt(0, 1, u3nc(0, 0)), _gate(0, 7));
  u3_assert(20 == u3n_nock_on(_gate(20, 7), _hint(u3nc(ent, 0), _call())));
  u3_assert(20 == u3n_nock_on(_gate(20, 7), _hint(u3nc(u3k(u3h(bad)), 1), _call())));
  ent = u3nt(u3k(pax), u3nc(1, 1), _gate(0, 7));
  u3_assert(20 == u3n_nock_on(_gate(20, 7), _hint(u3nc(ent, 0), _call())));
  u3z(bad);

  //  Two distinct clues forced into the same slot. Keep the outer
  //  index alive even when the inner one replaces its cache entry.
  //
  u3_noun one = _clue(7), two;
  for ( c3_w i = 8; ; i++ ) {
    two = _clue(i);
    if ( (u3r_mug(one) % 64) == (u3r_mug(two) % 64) ) break;
    u3z(two);
  }
  pair = u3nc(_hint(two, _call()), _call());
  got = u3n_nock_on(_gate(20, 7), _hint(one, pair));
  u3_assert(20 == u3h(got) && 42 == u3t(got));
  u3z(got);

  //  A bail skips the after-hint instruction, but leaves no binding.
  //
  got = u3m_soft(0, _nock, _hint(_clue(7), u3nc(0, 0)));
  u3_assert(0 != u3h(got));
  u3z(got);
  u3_assert(20 == u3m_soft_nock(_gate(20, 7), _call()));
  u3_assert(u3_nul == u3j_stay());
}

static void
_poke_on(u3_noun now, u3_noun wire, u3_noun card)
{
  u3_noun eff;
  if ( c3n == u3v_poke_sure(0, u3nt(now, wire, card), &eff) ) {
    u3m_p("poke failed", eff);
    exit(1);
  }
  u3z(eff);
  u3a_defer_close();
  u3A->eve_d++;
  u3_assert(0 == u3R->jed.cod_p && u3_nul == u3R->wil);
}

static void
_poke(u3_noun card)
{
  _poke_on(0, 0, card);
}

//  Fake boot exercises Zuse drivers absent from the outer ..part clue.
//  Check dispatch directly so a slow interpreted success fails this test.
//
static void
_fake_boot(void)
{
  struct timeval tim_u = { .tv_sec = 1735689600 };
  c3_d pre_luck_d = luck_d, pre_slar_d = slar_d;
  _poke_on(u3m_time_in_tv(&tim_u), u3nq(c3__d, c3__term, '1', 0),
           u3nt(c3__boot, c3n, u3nc(c3__fake, 0)));
  fprintf(stderr, "fake boot: luck=%" PRIu64 " slar=%" PRIu64 "\r\n",
          luck_d - pre_luck_d, slar_d - pre_slar_d);
  u3_assert(luck_d > pre_luck_d && slar_d > pre_slar_d);
}

//  Load the kernel files through the larval +poke and force metamorphosis.
//
static void
_settle(const c3_c* sys_c)
{
  const c3_c* names[] = {
    "hoon", "arvo", "lull", "zuse", "ames", "behn", "clay", "dill",
    "eyre", "gall", "iris", "jael", "khan", "lick"
  };
  u3_noun fil = u3_nul;
  for ( size_t i = 0; i < sizeof(names) / sizeof(*names); i++ ) {
    c3_c buf_c[4096];
    int len = snprintf(buf_c, sizeof(buf_c), "%s/%s%s.hoon", sys_c,
                       i < 4 ? "" : "vane/", names[i]);
    u3_assert(len > 0 && (size_t)len < sizeof(buf_c));
    u3_noun pax = u3nc(u3i_string(names[i]), 0);
    if ( i >= 4 ) pax = u3nc(c3__vane, pax);
    pax = u3nc(c3__sys, pax);
    fil = u3nc(u3nt(pax, c3__hoon, u3m_file(buf_c)), fil);
    if ( i == 1 ) {
      _poke(u3nc(c3__what, fil));
      fprintf(stderr, "arvo: source loaded\r\n");
      fil = 0;
    }
  }
  fprintf(stderr, "arvo: loading kernel and vanes\r\n");
  _poke(u3nc(c3__what, fil));
  _poke(u3nc(c3__whom, 0));
  u3_noun kel = u3nq(u3nc(c3__zuse, 408), u3nc(c3__lull, 320),
                     u3nc(c3__arvo, 234), u3nc(u3nc(c3__hoon, 135), 0));
  _poke(u3nt(c3__wyrd, u3nc(c3__vere, 0), kel));
  u3_assert(234 == u3x_at(12, u3A->roc));
  u3_noun ver = u3v_wish("[hoon-version arvo lull zuse]");
  u3_noun old = u3nq(135, 234, 320, 408);
  u3_assert(c3y == u3r_sing(ver, old));
  u3z(ver);
  u3z(old);
  c3_d pre_d = u3D.wil_d;
  u3_assert(u3_nul == u3v_peek(u3nt(0, c3y, 0)));
  u3_assert(u3D.wil_d > pre_d);
}

static void
_test_arvo(u3_noun pil, const c3_c* sys_c)
{
  u3_assert(U3_WILD_ONLY);
  //  The fixture wraps boot ovums in %ivory for use with eval -J.
  //
  u3_assert(c3y == u3r_sing_c("ivory", u3h(pil)));
  u3_assert(u3_none == u3v_boot(u3k(u3t(pil))));
  u3z(pil);
  u3_assert(0 == u3R->jed.cod_p);
  //  Check the version-specific hook axes against the loaded kernel.
  //
  u3_noun vi = u3v_wish("=>  vi  [!=(mure) !=(mute)]");
  u3_assert(4 == u3x_at(10, vi) && 23 == u3x_at(14, vi));
  u3z(vi);
  _poke(u3nc(c3__wack, 1));
  c3_d bld_d = u3D.bld_d;
  u3_assert(2 == bld_d);
  if ( sys_c ) {
    _settle(sys_c);
    //  All ten vanes share one additional ..zuse index.
    u3_assert(bld_d + 1 == u3D.bld_d);
    bld_d = u3D.bld_d;
    _fake_boot();
    u3_assert(bld_d == u3D.bld_d);
  }
  for ( c3_w i = 0; i < 3; i++ ) {
    c3_d pre_d = add_d;
    u3_noun res = u3m_soft(0, u3v_wish_w, u3i_string("(add 20 22)"));
    u3_assert(0 == u3h(res) && 42 == u3t(res));
    u3z(res);
    u3_assert(add_d > pre_d && bld_d == u3D.bld_d);
  }
  u3_noun gat = u3v_wish_gate("add");
  c3_d pre_d = add_d;
  u3_assert(42 == u3m_soft_slam(gat, u3nc(20, 22)));
  u3_assert(add_d == pre_d + 1 && bld_d == u3D.bld_d);
  u3_assert(0 == u3R->jed.cod_p && u3_nul == u3j_stay());
  fprintf(stderr, "arvo: entries=%" PRIu64 " builds=%" PRIu64
                  " add=%" PRIu64 "\r\n", u3D.wil_d, u3D.bld_d, add_d);
}

//  A rock retains the kernel and no derived index. Re-enter on fresh
//  roads after restoring and check the first call pays for both.
//
static void
_test_rock(c3_c* dir_c)
{
  c3_d eve_d = u3A->eve_d;
  c3_w mug_w = u3r_mug(u3A->roc);
  u3_assert(c3y == u3u_cram(dir_c, eve_d));
  u3_assert(c3y == u3u_uncram(dir_c, eve_d));
  u3_assert(mug_w == u3r_mug(u3A->roc) && 0 == u3R->jed.cod_p);
  c3_d pre_d = u3D.bld_d;
  for ( c3_w i = 0; i < 2; i++ ) {
    c3_d ago_d = add_d;
    u3_noun res = u3m_soft(0, u3v_wish_w, u3i_string("(add 20 22)"));
    u3_assert(0 == u3h(res) && 42 == u3t(res));
    u3z(res);
    u3_assert(add_d > ago_d && pre_d + 1 == u3D.bld_d);
  }
  fprintf(stderr, "rock: two wishes, one rebuild\r\n");
}

int
main(int argc, char** argv)
{
  c3_t arv_t = argc >= 2 && !strcmp("--arvo", argv[1]);
  u3m_boot_lite(arv_t ? (1u << 31) : (1 << 26));
  _count_jets();
  if ( argc > 1 ) {
    static c3_y buf_y[1 << 22];
    size_t len_i = fread(buf_y, 1, sizeof(buf_y), stdin);
    u3_assert(len_i && feof(stdin));
    u3_noun arg = u3s_cue_bytes(len_i, buf_y);
    if ( arv_t ) {
      _test_arvo(arg, argv[2]);
      if ( 4 == argc ) _test_rock(argv[3]);
    }
    else {
      u3_assert(!strcmp("--jam", argv[1]));
      u3_noun bus = u3h(arg), fol = u3t(arg);
      _repeat(u3k(bus), u3k(fol));
      //  Interpret the very same body under an empty scope as a control.
      //
      u3_assert(42 == u3m_soft_nock(u3k(bus), _hint(0, u3k(u3t(u3t(fol))))));
      u3_assert(102 == add_d && u3_nul == u3j_stay());
      u3z(arg);
    }
  }
  else {
    _test_scopes();
    _test_gate();
    _test_site();
    _test_legacy();
  }

  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();
  fprintf(stderr, "wild: ok\r\n");
  return 0;
}
