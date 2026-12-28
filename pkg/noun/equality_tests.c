/// @file

#include "noun.h"
#include "crib.h"
#include "events.h"
#include "soletab.h"

#include <time.h>

/* _setup(): prepare for tests.
*/
static void
_setup(void)
{
  u3m_boot_lite(1 << 24);
}

/* _GRAB_EXACT(): a grab of this road that counts references, with the
**   given roots, finds no leak and no count to repair; else fail [cas_c].
*/
#define _GRAB_EXACT(cas_c, ...)                                         \
  do {                                                                  \
    c3_h wag_h = u3C.wag_h;                                             \
                                                                        \
    u3C.wag_h |= u3o_debug_ram;                                         \
    u3m_grab(__VA_ARGS__);                                              \
    u3C.wag_h = wag_h;                                                  \
    if ( u3a_sweep_leaked() ) {                                         \
      fprintf(stderr, "test: %s: leaked %" PRIc3_w " words\r\n",        \
              cas_c, u3a_sweep_leaked());                               \
      ret_i = 0;                                                        \
    }                                                                   \
  } while (0)

static c3_i
_test_unify_home(void)
{
  c3_i ret_i = 1;

  u3_noun  a = u3nt(0, 0, 0);
  u3_noun  b = u3nt(0, 0, 0);
  c3_w kep_w;

  if ( u3t(a) > u3t(b) ) {
    u3_noun t = a;
    a = b;
    b = t;
  }
  kep_w = u3t(a);

  (void)u3r_sing(a, b);

  if ( u3t(a) != u3t(b) ) {
    fprintf(stderr, "test: unify home: failed\r\n");
    ret_i = 0;
  }
  else if ( kep_w != u3t(b) ) {
    fprintf(stderr, "test: unify home: deeper failed\r\n");
    ret_i = 0;
  }

  u3z(a); u3z(b);

  return ret_i;
}

static c3_i
_test_unify_inner(void)
{
  c3_i   ret_i = 1;
  c3_w   kep_w;
  u3_noun a, b;

  a = u3nt(0, 0, 0);
  kep_w = u3t(a);

  u3m_hate(0);

  b = u3nt(0, 0, 0);

  (void)u3r_sing(a, b);

  if ( u3t(a) != u3t(b) ) {
    fprintf(stderr, "test: unify inner 1: failed\r\n");
    ret_i = 0;
  }
  else if ( kep_w != u3t(b) ) {
    fprintf(stderr, "test: unify inner 1: deeper failed\r\n");
    ret_i = 0;
  }

  b = u3m_love(0);

  u3z(a); u3z(b);

  //  --------

  b = u3nt(0, 0, 0);
  kep_w = u3t(b);

  u3m_hate(0);

  a = u3nt(0, 0, 0);

  u3m_hate(0);

  (void)u3r_sing(a, b);

  if ( u3t(a) != u3t(b) ) {
    fprintf(stderr, "test: unify inner 2: failed\r\n");
    ret_i = 0;
  }
  else if ( kep_w != u3t(a) ) {
    fprintf(stderr, "test: unify inner 2: deeper failed\r\n");
    ret_i = 0;
  }

  a = u3m_love(u3m_love(0));

  u3z(a); u3z(b);

  return ret_i;
}

/* _test_unify_senior(): equal cells on an inner road, compared from the
**                       road below it, are unified there with exact
**                       counts: the kept tail is gained, and the other
**                       lost when the senior road is current again.
*/
static c3_i
_test_unify_senior(void)
{
  c3_i    ret_i = 1;
  u3_noun a, b;

  u3m_hate(0);

  a = u3nt(0, 0, 0);
  b = u3nt(0, 0, 0);

  u3m_hate(0);
  (void)u3r_sing(a, b);
  u3m_love(0);

  if ( u3t(a) != u3t(b) ) {
    fprintf(stderr, "test: unify senior: not unified\r\n");
    ret_i = 0;
  }
  else if ( 2 != u3a_use(u3t(a)) ) {
    fprintf(stderr, "test: unify senior: count %" PRIc3_w ", not 2\r\n",
            u3a_use(u3t(a)));
    ret_i = 0;
  }

  _GRAB_EXACT("unify senior", a, b);

  u3z(a); u3z(b);
  u3m_love(0);

  return ret_i;
}

/* _test_unify_senior_deep(): equal cells on an inner road, compared two
**                            roads below it: the entry rises a road at
**                            the first exit, with the middle road's list
**                            marked by a grab there, and the other cell
**                            is lost when its own road is current again.
*/
static c3_i
_test_unify_senior_deep(void)
{
  c3_i    ret_i = 1;
  c3_d    cop_d = u3e_Meter.wlc_d;
  u3_noun a, b;

  u3m_hate(0);

  a = u3nt(0, 0, 0);
  b = u3nt(0, 0, 0);

  u3m_hate(0);
  u3m_hate(0);
  (void)u3r_sing(a, b);
  u3m_love(0);

  if ( (cop_d + 1) != u3e_Meter.wlc_d ) {
    fprintf(stderr, "test: unify senior deep: %" PRIu64 " copied up, not 1\r\n",
            u3e_Meter.wlc_d - cop_d);
    ret_i = 0;
  }

  //  a grab of the middle road finds its list
  //
  _GRAB_EXACT("unify senior deep: middle road", u3_none);
  u3m_love(0);

  if ( u3t(a) != u3t(b) ) {
    fprintf(stderr, "test: unify senior deep: not unified\r\n");
    ret_i = 0;
  }
  else if ( 2 != u3a_use(u3t(a)) ) {
    fprintf(stderr, "test: unify senior deep: count %" PRIc3_w ", not 2\r\n",
            u3a_use(u3t(a)));
    ret_i = 0;
  }

  _GRAB_EXACT("unify senior deep", a, b);

  u3z(a); u3z(b);
  u3m_love(0);

  return ret_i;
}

/* _test_unify_senior_slot(): cells on an inner road holding equal home
**                            nouns, compared from the road below it, get
**                            one slot pointed at the other home noun,
**                            uncounted: the home counts don't change.
*/
static c3_i
_test_unify_senior_slot(void)
{
  c3_i    ret_i = 1;
  u3_noun h = u3nc(1, 2), j = u3nc(1, 2);
  c3_w    hus_w = u3a_use(h), jus_w = u3a_use(j);
  u3_noun a, b;

  u3m_hate(0);

  a = u3nc(u3k(h), 0);
  b = u3nc(u3k(j), 0);

  u3m_hate(0);
  (void)u3r_sing(a, b);
  u3m_love(0);

  if ( u3h(a) != u3h(b) ) {
    fprintf(stderr, "test: unify senior slot: not unified\r\n");
    ret_i = 0;
  }
  if ( (u3a_use(h) != hus_w) || (u3a_use(j) != jus_w) ) {
    fprintf(stderr, "test: unify senior slot: home counts changed\r\n");
    ret_i = 0;
  }

  u3z(a); u3z(b);
  u3m_love(0);

  u3z(h); u3z(j);
  return ret_i;
}

/* _test_unify_senior_full(): debugging memory, with no room on this road
**                            for a lose-list chunk, equal cells on the road
**                            above are left as they are, with exact counts,
**                            not written uncounted from another road.
*/
static c3_i
_test_unify_senior_full(void)
{
  c3_i    ret_i = 1;
  c3_h    wag_h = u3C.wag_h;
  u3_noun a, b;

  u3m_hate(0);

  a = u3nt(0, 0, 0);
  b = u3nt(0, 0, 0);

  //  fill this road until a new chunk wouldn't leave 8 pages free; the
  //  heap goes with the road
  //
  u3m_hate(0);
  while ( u3a_open(u3R) > ((c3_w)6 << u3a_page) ) {
    (void)u3a_walloc((c3_w)1 << u3a_page);
  }
  u3C.wag_h |= u3o_debug_ram;
  (void)u3r_sing(a, b);
  u3C.wag_h = wag_h;
  u3m_love(0);

  if ( u3t(a) == u3t(b) ) {
    fprintf(stderr, "test: unify senior full: unified without room\r\n");
    ret_i = 0;
  }
  else if ( (1 != u3a_use(u3t(a))) || (1 != u3a_use(u3t(b))) ) {
    fprintf(stderr, "test: unify senior full: counts %" PRIc3_w " %" PRIc3_w ", not 1\r\n",
            u3a_use(u3t(a)), u3a_use(u3t(b)));
    ret_i = 0;
  }
  _GRAB_EXACT("unify senior full", a, b);

  u3z(a); u3z(b);
  u3m_love(0);

  return ret_i;
}

/* _test_lose_full(): past the home lose list's ceiling, a home slot is
**                    still written and its old value leaked, for the grab
**                    u3o_check_corrupt asks for; debugging memory, the
**                    write is refused instead.
*/
static c3_i
_test_lose_full(void)
{
  c3_i    ret_i = 1;
  c3_w    num_w = 20, i_w, uni_w = 0;
  u3_noun hol = u3_nul;

  //  [x 0] and [y 0], with x and y equal home cells, held in [hol]
  //
  for ( i_w = 0; i_w < num_w; i_w++ ) {
    hol = u3nc(u3nc(u3nc(u3nc(i_w, 2), 0), u3nc(u3nc(i_w, 2), 0)), hol);
  }

  u3C.wag_h &= ~u3o_check_corrupt;
  u3a_lose_size(16, 16);
  u3m_hate(0);
  {
    u3_noun lis = hol;
    while ( u3_nul != lis ) {
      (void)u3r_sing(u3h(u3h(lis)), u3t(u3h(lis)));
      lis = u3t(lis);
    }
  }
  u3m_love(0);

  {
    u3_noun lis = hol;
    while ( u3_nul != lis ) {
      if ( u3h(u3h(u3h(lis))) == u3h(u3t(u3h(lis))) ) uni_w++;
      lis = u3t(lis);
    }
  }

  if ( u3a_dbg_ram() ) {
    if ( (16 != uni_w) || (u3C.wag_h & u3o_check_corrupt) ) {
      fprintf(stderr, "test: lose full: debugging, %" PRIc3_w " unified\r\n", uni_w);
      ret_i = 0;
    }
  }
  else if ( (num_w != uni_w) || !(u3C.wag_h & u3o_check_corrupt) ) {
    fprintf(stderr, "test: lose full: %" PRIc3_w " unified, check %d\r\n",
            uni_w, !!(u3C.wag_h & u3o_check_corrupt));
    ret_i = 0;
  }
  else {
    c3_h wag_h = u3C.wag_h;

    //  the repair grab doesn't crash on the leak it's for
    //
    u3C.wag_h |= u3o_leak_crash;
    u3m_grab_check(hol);
    if ( !u3a_sweep_leaked() ) {
      fprintf(stderr, "test: lose full: the grab found no leak\r\n");
      ret_i = 0;
    }
    u3m_grab(hol);
    if ( u3a_sweep_leaked() ) {
      fprintf(stderr, "test: lose full: still leaking after the grab\r\n");
      ret_i = 0;
    }
    u3C.wag_h = wag_h & ~u3o_check_corrupt;
  }

  u3a_lose_size(1U << 14, 1U << 23);
  u3z(hol);
  return ret_i;
}

/* _test_take_sole(): the exit to home's canonicalizing take. of the
**   nouns an inner road's cache holds, one equal to a member isn't
**   copied, a fresh one becomes a member, and a cell over both is added
**   too; the product, taken after, reaches all of them by pointer. a
**   noun in the product alone is copied, and isn't a member.
*/
static c3_i
_test_take_sole(void)
{
  c3_i    ret_i = 1;
  c3_d    ctf_d = u3e_Meter.ctf_d;
  u3_noun mem   = u3m_sole_try(u3nt(0x7a01, 0x7a02, 0x7a03));
  u3_noun key   = u3nc(0x7a00, 0x7a00);
  u3_noun pro, got;

  u3m_hate(0);
  {
    u3_noun a = u3nt(0x7a01, 0x7a02, 0x7a03);          //  equals [mem]
    u3_noun b = u3nc(0x7b01, u3nc(0x7b02, 0x7b03));    //  fresh
    u3_noun c = u3nc(u3k(a), u3k(b));
    u3_noun d = u3nc(0x7c01, 0x7c02);                  //  product only

    u3z_save(u3z_memo_keep, u3k(key), c);
    pro = u3nq(a, b, c, d);
  }
  pro = u3m_love(pro);
  got = u3z_find_up(key);

  if ( u3_none == got ) {
    fprintf(stderr, "test: take sole: the cache entry didn't come home\r\n");
    u3z(pro); u3z(mem); u3z(key);
    return 0;
  }

  if ( (u3h(got) != mem) || (ctf_d == u3e_Meter.ctf_d) ) {
    fprintf(stderr, "test: take sole: a noun equal to a member was copied\r\n");
    ret_i = 0;
  }
  if ( !u3a_sole_has(u3t(got)) || !u3a_sole_has(u3t(u3t(got))) ) {
    fprintf(stderr, "test: take sole: a fresh noun isn't a member\r\n");
    ret_i = 0;
  }
  if ( !u3a_sole_has(got) ) {
    fprintf(stderr, "test: take sole: the cell over them isn't a member\r\n");
    ret_i = 0;
  }
  {
    u3_noun a, b, c, d;

    u3x_qual(pro, &a, &b, &c, &d);
    if ( (a != mem) || (b != u3t(got)) || (c != got) ) {
      fprintf(stderr, "test: take sole: the product has its own copies\r\n");
      ret_i = 0;
    }
    if ( u3a_sole_has(d) || u3a_sole_has(pro) ) {
      fprintf(stderr, "test: take sole: a noun in the product alone is a member\r\n");
      ret_i = 0;
    }
  }

  //  an equal noun made at home finds the member the take added
  //
  {
    u3_noun r = u3m_sole_try(u3nc(0x7b01, u3nc(0x7b02, 0x7b03)));

    if ( r != u3t(got) ) {
      fprintf(stderr, "test: take sole: the member added isn't found\r\n");
      ret_i = 0;
    }
    u3z(r);
  }

  _GRAB_EXACT("take sole", pro, mem, key, got);

  u3h_free(u3R->cax.per_p);
  u3R->cax.per_p = u3h_new_cache(u3C.per_w);
  u3z(got); u3z(pro); u3z(mem); u3z(key);
  return ret_i;
}

/* _test_take_mend(): the exit to home leaves an older home noun that
**   isn't a member as it is during its takes, and canonicalizes what
**   the takes produced over one after them: its duplicates point at
**   members, it and the copy over it become members, and a taken noun
**   equal to a member stays, the one cell not shared.
*/
static c3_i
_test_take_mend(void)
{
  c3_i    ret_i = 1;
  c3_w    num_w = 20, i_w;
  c3_d    ctr_d = u3e_Meter.ctr_d;
  u3_noun mem = u3_nul, old = u3_nul, cop = u3_nul;
  u3_noun dup, sam, pro, got;

  //  [old] lists [i 2] for each i, not members; [mem] lists members
  //  equal to them, and isn't one itself
  //
  for ( i_w = num_w; i_w--; ) {
    mem = u3nc(u3m_sole_try(u3nc(i_w + 0x7d01, 2)), mem);
    old = u3nc(u3nc(i_w + 0x7d01, 2), old);
    cop = u3nc(u3nc(i_w + 0x7d01, 2), cop);
  }

  //  [sam] is a member, and [dup] an equal noun that isn't
  //
  sam = u3m_sole_try(u3nt(0x7e01, 0x7e02, 0x7e03));
  dup = u3nt(0x7e01, 0x7e02, 0x7e03);

  //  an inner road's cache holds a cell over [old], and [dup] itself;
  //  its product holds [old]
  //
  u3m_hate(0);
  pro = u3nc(u3k(old), 0x7d00);
  u3h_put(u3h_need(&u3R->cax.per_p, u3C.per_w), 50, u3k(pro));
  u3h_put(u3h_need(&u3R->cax.per_p, u3C.per_w), 51, u3k(dup));
  pro = u3m_love(pro);

  if ( 2 != (u3e_Meter.ctr_d - ctr_d) ) {
    fprintf(stderr, "test: take mend: %" PRIu64 " nouns noted, not 2\r\n",
            u3e_Meter.ctr_d - ctr_d);
    ret_i = 0;
  }

  got = u3h_get(u3R->cax.per_p, 50);

  if ( (u3_none == got) || (u3h(got) != old) ) {
    fprintf(stderr, "test: take mend: the older noun was replaced\r\n");
    ret_i = 0;
  }
  else {
    u3_noun lis = old, mis = mem;

    for ( i_w = 0; i_w < num_w; i_w++ ) {
      if ( u3h(lis) != u3h(mis) ) {
        fprintf(stderr, "test: take mend: element %" PRIc3_w " left\r\n", i_w);
        ret_i = 0;
      }
      lis = u3t(lis);
      mis = u3t(mis);
    }
    if ( !u3a_sole_has(old) || !u3a_sole_has(got) ) {
      fprintf(stderr, "test: take mend: the older noun or the copy over it "
                      "isn't a member\r\n");
      ret_i = 0;
    }
    if ( pro != got ) {
      fprintf(stderr, "test: take mend: the product has its own copy\r\n");
      ret_i = 0;
    }
  }
  u3z(got);

  //  a taken noun with an equal member is left where it is
  //
  got = u3h_get(u3R->cax.per_p, 51);

  if ( (got != dup) || u3a_sole_has(dup) ) {
    fprintf(stderr, "test: take mend: a noun equal to a member was %s\r\n",
            (got != dup) ? "replaced" : "made a member");
    ret_i = 0;
  }
  if ( u3t(dup) != u3t(sam) ) {
    fprintf(stderr, "test: take mend: its children weren't shared\r\n");
    ret_i = 0;
  }
  u3z(got);

  if ( u3C.wag_h & u3o_check_corrupt ) {
    fprintf(stderr, "test: take mend: asked for a grab\r\n");
    ret_i = 0;
  }

  //  what the pass replaced was freed, and nothing else
  //
  _GRAB_EXACT("take mend", mem, old, cop, sam, dup, pro);

  if ( c3n == u3r_sing(old, cop) ) {
    fprintf(stderr, "test: take mend: changed the value\r\n");
    ret_i = 0;
  }

  u3h_free(u3R->cax.per_p);
  u3R->cax.per_p = u3h_new_cache(u3C.per_w);
  u3z(mem); u3z(old); u3z(cop); u3z(sam); u3z(dup); u3z(pro);
  return ret_i;
}

/* _test_take_mend_full(): with the notes at their ceiling, a taken noun
**   that isn't noted stays as the take left it: nothing is lost but its
**   sharing, and the next exit's pass still runs.
*/
static c3_i
_test_take_mend_full(void)
{
  c3_i    ret_i = 1;
  c3_w    num_w = 20, max_w = 16, i_w, men_w = 0;
  c3_d    ctr_d = u3e_Meter.ctr_d;
  c3_d    ovf_d = u3e_Meter.cib_u[2].ovf_d;
  u3_noun mem = u3_nul, old = u3_nul;

  //  [old] lists [i 3] for each i, not members; [mem] lists members
  //  equal to them
  //
  for ( i_w = num_w; i_w--; ) {
    mem = u3nc(u3m_sole_try(u3nc(i_w + 0x7f01, 3)), mem);
    old = u3nc(u3nc(i_w + 0x7f01, 3), old);
  }

  //  an inner road's cache holds a cell over each element, one entry
  //  each: twenty nouns to note, with room for sixteen
  //
  u3m_sole_note_size(16);
  u3m_hate(0);
  {
    u3_noun lis = old;

    for ( i_w = 0; i_w < num_w; i_w++ ) {
      u3h_put(u3h_need(&u3R->cax.per_p, u3C.per_w), 100 + i_w, u3nc(u3k(u3h(lis)), 0x7f00));
      lis = u3t(lis);
    }
  }
  u3m_love(0);

  {
    u3_noun mis = mem;

    for ( i_w = 0; i_w < num_w; i_w++ ) {
      u3_weak got = u3h_get(u3R->cax.per_p, 100 + i_w);

      if ( u3_none == got ) {
        fprintf(stderr, "test: take mend full: entry %" PRIc3_w " didn't come home\r\n", i_w);
        ret_i = 0;
      }
      else {
        c3_t men_t = ( u3h(got) == u3h(mis) );

        if ( men_t != u3a_sole_has(got) ) {
          fprintf(stderr, "test: take mend full: entry %" PRIc3_w " is %s\r\n", i_w,
                  men_t ? "shared, not a member" : "a member over a noun that isn't");
          ret_i = 0;
        }
        men_w += men_t;
        u3z(got);
      }
      mis = u3t(mis);
    }
  }

  if (  (max_w != men_w)
     || (max_w != (u3e_Meter.ctr_d - ctr_d))
     || ((num_w - max_w) != (u3e_Meter.cib_u[2].ovf_d - ovf_d)) )
  {
    fprintf(stderr, "test: take mend full: %" PRIc3_w " canonicalized, %" PRIu64
                    " noted, %" PRIu64 " past the ceiling\r\n",
            men_w, u3e_Meter.ctr_d - ctr_d, u3e_Meter.cib_u[2].ovf_d - ovf_d);
    ret_i = 0;
  }
  if ( u3C.wag_h & u3o_check_corrupt ) {
    fprintf(stderr, "test: take mend full: asked for a grab\r\n");
    ret_i = 0;
  }

  _GRAB_EXACT("take mend full", mem, old);

  u3m_sole_note_size(0);
  u3h_free(u3R->cax.per_p);
  u3R->cax.per_p = u3h_new_cache(u3C.per_w);
  u3z(mem); u3z(old);
  return ret_i;
}

static c3_i
_test_unify_inner_home(void)
{
  c3_i ret_i = 1;

  u3_noun  a = u3nt(0, 0, 0);
  u3_noun  b = u3nt(0, 0, 0);

  u3m_hate(0);

  (void)u3r_sing(a, b);

  //  one home slot is pointed at the other's value, which gains it on
  //  the home road now, and the old value is lost at the exit
  //
  if ( u3t(a) != u3t(b) ) {
    fprintf(stderr, "test: unify inner-home: not unified\r\n");
    ret_i = 0;
  }
  else if ( 2 != u3a_use(u3t(a)) ) {
    fprintf(stderr, "test: unify inner-home: kept value not gained (%" PRIc3_w ")\r\n",
            u3a_use(u3t(a)));
    ret_i = 0;
  }

  u3m_love(0);

  if ( (u3t(a) != u3t(b)) || (2 != u3a_use(u3t(a))) ) {
    fprintf(stderr, "test: unify inner-home: wrong after the exit\r\n");
    ret_i = 0;
  }

  u3z(a); u3z(b);

  return ret_i;
}

/* _sand_cell(): [a b] in the sand zone of u3R, which has one; or
**               u3_none.
*/
static u3_noun
_sand_cell(u3_noun a, u3_noun b)
{
  c3_w    fag_w = u3R->how.fag_w;
  c3_w    hav_w = u3R->cel.hav_w;
  u3_noun cel;

  //  as a zone with room, and no cell cached
  //
  u3R->how.fag_w = (fag_w & ~u3a_flag_froz) | u3a_flag_sand;
  u3R->cel.hav_w = 0;
  cel = u3nc(a, b);
  u3R->cel.hav_w = hav_w;
  u3R->how.fag_w = fag_w;

  return u3a_in_sand(u3R, cel) ? cel : u3_none;
}

/* _heap_cell(): [a b] in the counted heap of u3R, which has a sand
**               zone; or u3_none.
*/
static u3_noun
_heap_cell(u3_noun a, u3_noun b)
{
  c3_w    fag_w = u3R->how.fag_w;
  u3_noun cel;

  //  as a full zone
  //
  u3R->how.fag_w = (fag_w & ~u3a_flag_sand) | u3a_flag_froz;
  cel = u3nc(a, b);
  u3R->how.fag_w = fag_w;

  return ( !u3a_in_sand(u3R, cel) && (c3n == u3a_is_senior(u3R, cel)) )
         ? cel : u3_none;
}

/* _SAND_WED(): compare [wa] and [wb], cells with equal tails, and fail
**   [cas_c] unless both tails are then [kep].
*/
#define _SAND_WED(cas_c, wa, wb, kep)                                   \
  do {                                                                  \
    u3_noun __wa = (wa), __wb = (wb), __kep = (kep);                    \
                                                                        \
    if (  (u3_none == __wa) || (u3_none == __wb)                        \
       || (u3_none == __kep) )                                          \
    {                                                                   \
      fprintf(stderr, "test: unify sand: %s: not set up\r\n", cas_c);   \
      ret_i = 0;                                                        \
    }                                                                   \
    else if ( c3n == u3r_sing(__wa, __wb) ) {                           \
      fprintf(stderr, "test: unify sand: %s: not equal\r\n", cas_c);    \
      ret_i = 0;                                                        \
    }                                                                   \
    else if ( (u3t(__wa) != __kep) || (u3t(__wb) != __kep) ) {          \
      fprintf(stderr, "test: unify sand: %s: wrong noun kept\r\n",      \
              cas_c);                                                   \
      ret_i = 0;                                                        \
    }                                                                   \
  } while (0)

/* _test_unify_sand(): equal nouns in the sand zones and counted heaps
**   of a road and its child, and at home, compared from each of the two
**   roads. a noun in a road's sand reads as senior to that road, so the
**   walk finds it on the road above: the noun kept is still the more
**   senior (sand before counted on one road), a slot is never pointed
**   at a noun junior to it, and no count at home changes.
*/
static c3_i
_test_unify_sand(void)
{
  c3_i    ret_i = 1;
  c3_w    san_w = u3C.san_w;
  c3_h    wag_h = u3C.wag_h;

  //  at home: a member of the set, and a cell that isn't one
  //
  u3_noun hm   = u3m_sole_try(u3nc(0x5a01, 0x5a02));
  u3_noun hn   = u3nc(0x5b01, 0x5b02);
  c3_w    hm_w = u3a_use(hm);
  c3_w    hn_w = u3a_use(hn);

  if ( !u3a_sole_has(hm) || u3a_sole_has(hn) ) {
    fprintf(stderr, "test: unify sand: home nouns not set up\r\n");
    u3z(hm); u3z(hn);
    return 0;
  }

  u3C.san_w  = 1;
  u3C.wag_h &= ~(c3_h)(u3o_debug_ram | u3o_leak_crash);

  u3m_hate(0);
  {
    if ( !(u3R->how.fag_w & u3a_flag_zone) ) {
      fprintf(stderr, "test: unify sand: no zone on the first road\r\n");
      ret_i = 0;
    }
    else {
      //  on the road itself
      //
      {
        u3_noun x = _sand_cell(0x6101, 0x6102);

        _SAND_WED("sand and counted, counted slots",
                  _heap_cell(0, x),
                  _heap_cell(0, _heap_cell(0x6101, 0x6102)), x);

        x = _sand_cell(0x6201, 0x6202);
        _SAND_WED("sand and counted, sand slots",
                  _sand_cell(0, _heap_cell(0x6201, 0x6202)),
                  _sand_cell(0, x), x);

        _SAND_WED("sand and a member",
                  _sand_cell(0, _sand_cell(0x5a01, 0x5a02)),
                  _heap_cell(0, hm), hm);

        _SAND_WED("sand and a home noun",
                  _heap_cell(0, hn),
                  _sand_cell(0, _sand_cell(0x5b01, 0x5b02)), hn);
      }

      //  from the road below: this road's sand reads as home's
      //
      {
        u3_noun ps1 = _sand_cell(0x6301, 0x6302);
        u3_noun ps2 = _sand_cell(0x6301, 0x6302);
        u3_noun ws1 = _sand_cell(0, ps1);
        u3_noun wc2 = _heap_cell(0, ps2);

        u3_noun ps3 = _sand_cell(0x6401, 0x6402);
        u3_noun wc3 = _heap_cell(0, _heap_cell(0x6401, 0x6402));
        u3_noun ws3 = _sand_cell(0, ps3);

        u3_noun ps4 = _sand_cell(0x6501, 0x6502);
        u3_noun ws4 = _sand_cell(0, _heap_cell(0x6501, 0x6502));
        u3_noun wc4 = _heap_cell(0, ps4);

        u3_noun wsm = _sand_cell(0, _sand_cell(0x5a01, 0x5a02));
        u3_noun wcm = _heap_cell(0, _sand_cell(0x5a01, 0x5a02));
        u3_noun wsn = _sand_cell(0, _sand_cell(0x5b01, 0x5b02));
        u3_noun wcn = _heap_cell(0, _sand_cell(0x5b01, 0x5b02));
        u3_noun whm = _heap_cell(0, hm);
        u3_noun whn = _sand_cell(0, hn);

        u3_noun ps5 = _sand_cell(0x6601, 0x6602);
        u3_noun pc6 = _heap_cell(0x6701, 0x6702);
        c3_w  pc6_w = ( u3_none == pc6 ) ? 0 : u3a_use(pc6);

        u3m_hate(0);

        if ( !(u3R->how.fag_w & u3a_flag_zone) ) {
          fprintf(stderr, "test: unify sand: no zone on the second road\r\n");
          ret_i = 0;
        }
        else {
          //  either may be kept
          //
          if (  (u3_none == ps1) || (u3_none == ps2)
             || (u3_none == ws1) || (u3_none == wc2) )
          {
            fprintf(stderr, "test: unify sand: senior sand: not set up\r\n");
            ret_i = 0;
          }
          else {
            (void)u3r_sing(ws1, wc2);
            _SAND_WED("senior sand and sand", ws1, wc2, u3t(ws1));

            if ( (ps1 != u3t(ws1)) && (ps2 != u3t(ws1)) ) {
              fprintf(stderr, "test: unify sand: senior sand: neither kept\r\n");
              ret_i = 0;
            }
          }
          _SAND_WED("senior sand and counted, counted slot", wc3, ws3, ps3);
          _SAND_WED("senior sand and counted, sand slot",    ws4, wc4, ps4);

          _SAND_WED("senior sand and a member, sand slot",    wsm, whm, hm);
          _SAND_WED("senior sand and a member, counted slot", whm, wcm, hm);
          _SAND_WED("senior sand and a home noun, sand slot", whn, wsn, hn);
          _SAND_WED("senior sand and a home noun, counted slot",
                    wcn, whn, hn);

          _SAND_WED("sand and senior sand",
                    _sand_cell(0, _sand_cell(0x6601, 0x6602)),
                    _heap_cell(0, ps5), ps5);
          _SAND_WED("sand and senior counted",
                    _heap_cell(0, pc6),
                    _sand_cell(0, _sand_cell(0x6701, 0x6702)), pc6);
          _SAND_WED("counted and senior sand",
                    _sand_cell(0, ps5),
                    _heap_cell(0, _heap_cell(0x6601, 0x6602)), ps5);
          _SAND_WED("sand and a member, below",
                    _sand_cell(0, _sand_cell(0x5a01, 0x5a02)),
                    _sand_cell(0, hm), hm);
          _SAND_WED("sand and a home noun, below",
                    _heap_cell(0, hn),
                    _sand_cell(0, _sand_cell(0x5b01, 0x5b02)), hn);

          if ( (u3_none != pc6) && (pc6_w != u3a_use(pc6)) ) {
            fprintf(stderr, "test: unify sand: a senior count changed\r\n");
            ret_i = 0;
          }
        }
        u3m_love(0);

        //  the slots written from below still hold what was kept
        //
        if (  (u3_none != ws3) && (u3_none != wc3) && (u3_none != ws4)
           && (u3_none != wc4)
           && (  (u3t(wc3) != ps3) || (u3t(ws4) != ps4)
              || (u3t(wsm) != hm)  || (u3t(wcn) != hn) ) )
        {
          fprintf(stderr, "test: unify sand: wrong after the exit\r\n");
          ret_i = 0;
        }
      }
    }
  }
  u3m_love(0);

  u3C.san_w = san_w;
  u3C.wag_h = wag_h;

  if ( (hm_w != u3a_use(hm)) || (hn_w != u3a_use(hn)) ) {
    fprintf(stderr, "test: unify sand: a home count changed\r\n");
    ret_i = 0;
  }
  if ( !u3a_sole_has(hm) || u3a_sole_has(hn) ) {
    fprintf(stderr, "test: unify sand: membership changed\r\n");
    ret_i = 0;
  }

  _GRAB_EXACT("unify sand", hm, hn);

  u3z(hm); u3z(hn);
  return ret_i;
}

/* _test_sole(): hash-consing keeps canonical cells, copies the rest.
**
**   NB: comparison unifies equal sub-cells, so the expectations use
**   [t], a cell only ever compared at the top level.
*/
static c3_i
_test_sole(void)
{
  c3_i    ret_i = 1;
  u3_noun t, b, c, d, s, e, r;

  //  a fresh noun is canonical as it stands
  //
  t = u3nc(2, 3);
  r = u3m_sole_try(u3k(t));
  if ( r != t ) {
    fprintf(stderr, "test: sole: fresh noun copied\r\n");
    ret_i = 0;
  }
  u3z(r);

  //  an equal noun canonicalizes to it
  //
  b = u3nc(2, 3);
  r = u3m_sole_try(u3k(b));
  if ( r != t ) {
    fprintf(stderr, "test: sole: equal noun not shared\r\n");
    ret_i = 0;
  }
  u3z(r);

  //  a cell with a non-canonical child is repointed in place
  //
  c = u3nc(u3nc(2, 3), 4);
  r = u3m_sole_try(u3k(c));
  if ( (r != c) || (u3h(c) != t) ) {
    fprintf(stderr, "test: sole: non-canonical child not repointed\r\n");
    ret_i = 0;
  }
  u3z(r);

  //  a cell whose children are canonical is kept
  //
  d = u3nc(u3k(t), 5);
  r = u3m_sole_try(u3k(d));
  if ( r != d ) {
    fprintf(stderr, "test: sole: canonical children copied\r\n");
    ret_i = 0;
  }
  u3z(r);

  //  an inner road keeps a senior noun, rather than copying it
  //
  s = u3nc(6, 7);
  u3m_hate(0);
  r = u3m_sole_try(u3k(s));
  if ( r != s ) {
    fprintf(stderr, "test: sole: senior noun copied\r\n");
    ret_i = 0;
  }
  u3z(r);
  u3m_love(0);

  //  an inner road leaves a senior cell with a non-canonical child as
  //  it is, rather than copying it
  //
  e = u3nc(u3nc(2, 3), 8);
  u3m_hate(0);
  r = u3m_sole_try(u3k(e));
  if ( (r != e) || (u3h(e) == t) ) {
    fprintf(stderr, "test: sole: senior cell copied or rewritten\r\n");
    ret_i = 0;
  }
  u3z(r);
  u3m_love(0);
  u3z(e);

  //  but canonicalizes a junior cell's children, as on the home road
  //
  u3m_hate(0);
  e = u3nc(u3nc(2, 3), 8);
  r = u3m_sole_try(u3k(e));
  if ( (r != e) || (u3h(e) != t) ) {
    fprintf(stderr, "test: sole: junior child not repointed\r\n");
    ret_i = 0;
  }
  u3z(r); u3z(e);
  u3m_love(0);
  e = 0;

  u3z(t); u3z(b); u3z(c); u3z(d); u3z(s); u3z(e);

  return ret_i;
}

/* _test_sole_set(): the off-loom home-road hashcons set.
*/
static c3_i
_test_sole_set(void)
{
  c3_i    ret_i = 1;
  u3_noun x, y, r, p, q, a, b, m, n;

  //  a freed member leaves the set
  //
  x = u3m_sole_try(u3nc(10, 11));
  y = u3nc(10, 11);
  u3z(x);
  r = u3m_sole_try(u3k(y));
  if ( r != y ) {
    fprintf(stderr, "test: sole set: freed member still found\r\n");
    ret_i = 0;
  }
  u3z(r); u3z(y);

  //  so do members freed in a cascade
  //
  x = u3m_sole_try(u3nc(u3nc(12, 13), 14));
  y = u3nc(u3nc(12, 13), 14);
  u3z(x);
  r = u3m_sole_try(u3k(y));
  if ( (r != y) || !u3a_sole_has(u3h(y)) ) {
    fprintf(stderr, "test: sole set: cascade-freed member still found\r\n");
    ret_i = 0;
  }
  u3z(r); u3z(y);

  //  pinned junior entries that are taken join the home set
  //
  u3m_hate(0);
  p = u3m_sole_pin(u3nc(u3nc(20, 21), 22));
  r = u3m_sole_pin(u3nc(30, 31));     //  not taken
  u3z(r);
  p = u3m_love(p);
  if ( !u3a_sole_has(p) || !u3a_sole_has(u3h(p)) ) {
    fprintf(stderr, "test: sole set: taken entry not a member\r\n");
    ret_i = 0;
  }
  q = u3nc(u3nc(20, 21), 22);
  r = u3m_sole_try(u3k(q));
  if ( r != p ) {
    fprintf(stderr, "test: sole set: taken entry not shared\r\n");
    ret_i = 0;
  }
  u3z(r); u3z(q);
  q = u3nc(30, 31);
  r = u3m_sole_try(u3k(q));
  if ( r != q ) {
    fprintf(stderr, "test: sole set: untaken entry kept\r\n");
    ret_i = 0;
  }
  u3z(r); u3z(q); u3z(p);

  //  home nouns listed in a junior set are left alone at exit: the set
  //  holds no references to them, so canonicalizing [x] in place would
  //  free [c], which it still lists (#1133). they're put directly,
  //  standing for a set that lists a home noun whose canonical equal
  //  [m] is a member by the time the road exits
  //
  m = u3m_sole_try(u3nc(23, 24));
  {
    u3_noun c = u3nc(23, 24);
    u3_noun x = u3nc(c, 25);

    u3m_hate(0);
    u3h_put(u3h_need(&u3R->dup_p, 0), x, x);
    u3h_put(u3R->dup_p, c, c);
    u3m_love(0);

    if ( (u3h(x) != c) || u3a_sole_has(x) ) {
      fprintf(stderr, "test: sole set: listed home noun rewritten\r\n");
      ret_i = 0;
    }
    u3z(x);
  }
  u3z(m);

  //  rebuilding keeps members reachable from persistent tables only
  //
  p = u3m_sole_try(u3nc(40, 41));
  m = u3m_sole_try(u3nc(42, 43));
  u3h_put(u3h_need(&u3R->cax.per_p, u3C.per_w), 44, u3k(p));
  u3m_sole_ream();
  if ( !u3a_sole_has(p) || u3a_sole_has(m) ) {
    fprintf(stderr, "test: sole set: ream kept the wrong members\r\n");
    ret_i = 0;
  }
  u3h_free(u3R->cax.per_p);
  u3R->cax.per_p = u3h_new_cache(u3C.per_w);
  u3z(p); u3z(m);

  //  unification on the home road keeps the member,
  //  whichever is allocated first
  //
  {
    c3_w i_w;

    for ( i_w = 0; i_w < 2; i_w++ ) {
      if ( i_w ) {
        n = u3nc(45, 46);
        m = u3m_sole_try(u3nc(45, 46));
      }
      else {
        m = u3m_sole_try(u3nc(45, 46));
        n = u3nc(45, 46);
      }

      a = u3nc(u3k(m), 1);
      b = u3nc(u3k(n), 1);
      (void)u3r_sing(a, b);
      if ( (u3h(a) != m) || (u3h(b) != m) ) {
        fprintf(stderr, "test: sole set: unified away from the member (%" PRIc3_w ")\r\n", i_w);
        ret_i = 0;
      }
      u3z(a); u3z(b); u3z(m); u3z(n);
    }
  }

  return ret_i;
}

/* _dag(): [x_n x_n] for x_0 = [1 2], n deep: 2^n leaves, n+1 cells.
*/
static u3_noun
_dag(c3_w dep_w)
{
  u3_noun x = u3nc(1, 2);
  for ( c3_w i_w = 0; i_w < dep_w; i_w++ ) {
    x = u3nc(u3k(x), x);
  }
  return x;
}

/* _dag_on(): [x_n x_n] for x_0 = [p q], n deep: 2^n leaves, n+1 cells.
*/
static u3_noun
_dag_on(c3_w dep_w, u3_noun p, u3_noun q)
{
  u3_noun x = u3nc(p, q);
  for ( c3_w i_w = 0; i_w < dep_w; i_w++ ) {
    x = u3nc(u3k(x), x);
  }
  return x;
}

/* _cpu_mark(), _us_since(): this process's CPU time, and microseconds
**   of it since [bef_u]. the tests below bound a walk that is linear in a
**   noun's cells (microseconds) and would take seconds if it followed
**   every path. CPU time, not elapsed time, so that a loaded machine
**   can't fail them; the bound leaves room for sanitizer builds.
*/
static void
_cpu_mark(struct timespec* bef_u)
{
  clock_gettime(CLOCK_PROCESS_CPUTIME_ID, bef_u);
}

static c3_d
_us_since(struct timespec* bef_u)
{
  struct timespec aft_u;

  _cpu_mark(&aft_u);
  return (c3_d)(aft_u.tv_sec - bef_u->tv_sec) * 1000000
       + (aft_u.tv_nsec - bef_u->tv_nsec) / 1000;
}

/* _test_sole_dag(): canonicalizing a shared noun on an inner road takes time
**                    in its distinct cells, not its leaves (2^26 of them:
**                    a walk of them takes seconds). junior cells are
**                    canonicalized, each once; senior cells that aren't
**                    members are left as they are.
*/
static c3_i
_test_sole_dag(void)
{
  c3_i ret_i = 1;

  //  a junior noun, with an equal member for the whole of it, or a part
  //
  for ( c3_w i_w = 0; i_w < 2; i_w++ ) {
    struct timespec bef_u;
    u3_noun can, fre, r;
    c3_d    mic_d;

    can = u3m_sole_try(_dag(i_w ? 13 : 26));

    _cpu_mark(&bef_u);
    u3m_hate(0);
    fre = _dag(26);
    r = u3m_sole_try(u3k(fre));
    if ( !i_w && (r != can) ) {
      fprintf(stderr, "test: sole dag: member not found\r\n");
      ret_i = 0;
    }
    if ( c3n == u3r_sing(r, fre) ) {
      fprintf(stderr, "test: sole dag: changed the value\r\n");
      ret_i = 0;
    }
    u3z(r); u3z(fre);
    u3m_love(0);

    if ( (mic_d = _us_since(&bef_u)) > 1000000 ) {
      fprintf(stderr, "test: sole dag: %" PRIu64 " us\r\n", mic_d);
      ret_i = 0;
    }
    u3z(can);
  }

  //  a junior noun with no equal member: the visited set keeps it
  //  linear, at full size and starting small
  //
  for ( c3_w i_w = 0; i_w < 2; i_w++ ) {
    struct timespec bef_u;
    u3_noun fre, r;
    c3_d    mic_d;

    if ( i_w ) u3m_sole_visit_size(4, 0);

    _cpu_mark(&bef_u);
    u3m_hate(0);
    fre = _dag_on(26, 9, 10);
    r = u3m_sole_try(u3k(fre));
    if ( r != fre ) {
      fprintf(stderr, "test: sole dag: fresh junior noun replaced\r\n");
      ret_i = 0;
    }
    u3z(r); u3z(fre);
    u3m_love(0);

    if ( (mic_d = _us_since(&bef_u)) > 1000000 ) {
      fprintf(stderr, "test: sole dag: unvisited %" PRIu64 " us\r\n", mic_d);
      ret_i = 0;
    }
  }
  u3m_sole_visit_size(14, 0);

  //  a home noun that isn't a member, or an intermediate road's, is left
  //  as it is, though an equal member exists: the exit to home
  //  canonicalizes what's promoted. likewise while debugging memory,
  //  where a sweep of the intermediate road finds no leaks
  //
  for ( c3_w i_w = 0; i_w < 3; i_w++ ) {
    c3_h    wag_h = u3C.wag_h;
    struct timespec bef_u;
    u3_noun can, fre, r;
    c3_d    mic_d;

    can = u3m_sole_try(_dag(26));
    if ( i_w ) u3m_hate(0);
    fre = _dag(26);

    if ( 2 == i_w ) u3C.wag_h |= u3o_debug_ram;
    _cpu_mark(&bef_u);
    u3m_hate(0);
    r = u3m_sole_try(u3k(fre));
    if ( (r != fre) || (u3h(fre) == u3h(can)) ) {
      fprintf(stderr, "test: sole dag: senior noun %u rewritten\r\n", (unsigned)i_w);
      ret_i = 0;
    }
    u3z(r);
    u3m_love(0);

    if ( (mic_d = _us_since(&bef_u)) > 1000000 ) {
      fprintf(stderr, "test: sole dag: senior %u %" PRIu64 " us\r\n", (unsigned)i_w, mic_d);
      ret_i = 0;
    }

    if ( 2 == i_w ) {
      u3C.wag_h |= u3o_leak_crash;
      u3m_grab(fre);
      u3C.wag_h = wag_h;
    }
    u3z(fre);
    if ( i_w ) u3m_love(0);
    u3z(can);
  }

  return ret_i;
}

/* _test_sole_refused(): a home noun the set refuses (here one with the
**   mug of 255 members, or fewer if their neighbors crowd them) keeps
**   every cell above it out, with no bit to end a later descent. over
**   one shared 200 levels deep, a walk that took every path (2^200 of
**   them) would never finish.
*/
static c3_i
_test_sole_refused(void)
{
# define _TR_RUN  300
# define _TR_MUG  0x2468ace
  c3_i    ret_i = 1;
  u3_noun mem[_TR_RUN];
  u3_noun bot = u3_none, dag, r;
  c3_w    i_w, len_w;

  for ( len_w = 0; len_w < _TR_RUN; len_w++ ) {
    u3_noun cel = u3nc(0x7e570000 + len_w, 0x7e57);

    ((u3a_noun*)u3a_to_ptr(cel))->mug_w = _TR_MUG;
    r = u3m_sole_try(u3k(cel));

    if ( r != cel ) {
      fprintf(stderr, "test: sole refused: a fresh cell was replaced\r\n");
      ret_i = 0;
    }
    u3z(r);

    if ( !u3a_is_sole(cel) ) {
      bot = cel;
      break;
    }
    mem[len_w] = cel;
  }

  if ( (u3_none == bot) || !len_w || (len_w > 255) ) {
    fprintf(stderr, "test: sole refused: %u members with one mug\r\n",
                    (unsigned)len_w);
    for ( i_w = 0; i_w < len_w; i_w++ ) u3z(mem[i_w]);
    return 0;
  }

  dag = u3k(bot);
  for ( i_w = 0; i_w < 200; i_w++ ) {
    dag = u3nc(u3k(dag), dag);
  }

  //  twice: nothing noted by the first walk outlives it
  //
  for ( i_w = 0; i_w < 2; i_w++ ) {
    r = u3m_sole_try(u3k(dag));

    if ( (r != dag) || u3a_is_sole(dag) || u3a_is_sole(bot) ) {
      fprintf(stderr, "test: sole refused: the noun over it is a member,"
                      " or was replaced\r\n");
      ret_i = 0;
    }
    u3z(r);
  }

  //  with room for it, the whole of it is canonicalized
  //
  u3z(mem[len_w - 1]);
  r = u3m_sole_try(u3k(dag));

  if ( (r != dag) || !u3a_is_sole(dag) || !u3a_is_sole(bot) ) {
    fprintf(stderr, "test: sole refused: not a member once there's room\r\n");
    ret_i = 0;
  }
  u3z(r);

  u3z(dag); u3z(bot);
  for ( i_w = 0; i_w < (len_w - 1); i_w++ ) u3z(mem[i_w]);
  return ret_i;
# undef _TR_RUN
# undef _TR_MUG
}

/* _walk_list(): a fresh list of [len_w] cells [bas_w+i 0x7a11], none
**   of them members.
*/
static u3_noun
_walk_list(c3_w len_w, c3_w bas_w)
{
  u3_noun lis = u3_nul;

  while ( len_w-- ) {
    lis = u3nc(u3nc(bas_w + len_w, 0x7a11), lis);
  }
  return lis;
}

/* _test_pin_bound(): the pins' walk at the exit home has frames for 64
**   cells. a list of 1.000 pinned on an inner road comes home equal, left
**   as it was taken from the 65th cell up, with every cell above that out
**   of the set and the 63 heads the walk had a frame for members. nothing
**   leaks, and with room the whole list becomes a member.
*/
static c3_i
_test_pin_bound(void)
{
  c3_i    ret_i = 1;
  c3_w    len_w = 1000, dep_w = 64, i_w, men_w, hed_w;
  c3_d    ovf_d;
  u3_noun lis, ref, t;

  for ( i_w = 0; i_w < 2; i_w++ ) {
    c3_t rom_t = !i_w;   //  bounded first, then with room

    if ( rom_t ) {
      u3m_yard_size(dep_w * sizeof(u3_noun), 0);
    }
    ovf_d = u3e_Meter.cib_u[4].ovf_d;

    u3m_hate(0);
    lis = u3m_sole_pin(_walk_list(len_w, 0x7d000000 + (i_w << 16)));
    lis = u3m_love(lis);

    ref = _walk_list(len_w, 0x7d000000 + (i_w << 16));
    if ( c3n == u3r_sing(ref, lis) ) {
      fprintf(stderr, "test: pin bound: not equal\r\n");
      ret_i = 0;
    }
    u3z(ref);

    for ( men_w = 0, hed_w = 0, t = lis; u3_nul != t; t = u3t(t) ) {
      men_w += u3a_is_sole(t);
      hed_w += u3a_is_sole(u3h(t));
    }

    if ( rom_t ) {
      if (  men_w || ((dep_w - 1) != hed_w)
         || (ovf_d == u3e_Meter.cib_u[4].ovf_d) )
      {
        fprintf(stderr, "test: pin bound: %" PRIc3_w " list cells and %"
                        PRIc3_w " heads are members, the bound met %" PRIu64
                        " times\r\n",
                men_w, hed_w, u3e_Meter.cib_u[4].ovf_d - ovf_d);
        ret_i = 0;
      }
      u3m_crib_report();
      _GRAB_EXACT("pin bound", lis);
      u3m_yard_size(0, 0);
    }
    else {
      if ( (len_w != men_w) || (len_w != hed_w) ) {
        fprintf(stderr, "test: pin bound: with room, %" PRIc3_w " of %"
                        PRIc3_w " cells are members\r\n", men_w, len_w);
        ret_i = 0;
      }
      _GRAB_EXACT("pin bound: with room", lis);
    }
    u3z(lis);
  }
  return ret_i;
}

/* _test_walk_bound(): the home road's walk has frames for 64 cells. a
**   list of 1.000 is left as it is from the 65th cell up, every cell
**   above that stays out of the set, and the 63 heads the walk had a
**   frame for are members. nothing leaks, and with room the whole list is
**   canonicalized, and an equal one shares it.
*/
static c3_i
_test_walk_bound(void)
{
  c3_i    ret_i = 1;
  c3_w    len_w = 1000, dep_w = 64, i_w, men_w = 0, hed_w = 0;
  c3_d    ovf_d = u3e_Meter.cib_u[4].ovf_d;
  u3_noun lis   = _walk_list(len_w, 0x7b000000);
  u3_noun r, t;

  u3m_yard_size(dep_w * sizeof(u3_noun), 0);

  //  twice: the second walk meets the same bound
  //
  for ( i_w = 0; i_w < 2; i_w++ ) {
    r = u3m_sole_try(u3k(lis));

    if ( r != lis ) {
      fprintf(stderr, "test: walk bound: replaced\r\n");
      ret_i = 0;
    }
    u3z(r);
  }

  for ( t = lis; u3_nul != t; t = u3t(t) ) {
    men_w += u3a_is_sole(t);
    hed_w += u3a_is_sole(u3h(t));
  }

  if ( men_w || ((dep_w - 1) != hed_w) || (ovf_d == u3e_Meter.cib_u[4].ovf_d) ) {
    fprintf(stderr, "test: walk bound: %" PRIc3_w " list cells and %" PRIc3_w
                    " heads are members, the bound met %" PRIu64 " times\r\n",
            men_w, hed_w, u3e_Meter.cib_u[4].ovf_d - ovf_d);
    ret_i = 0;
  }
  u3m_crib_report();

  _GRAB_EXACT("walk bound", lis);

  u3m_yard_size(0, 0);
  r = u3m_sole_try(u3k(lis));

  for ( men_w = 0, t = lis; u3_nul != t; t = u3t(t) ) {
    men_w += u3a_is_sole(t);
  }
  if ( (r != lis) || (len_w != men_w) ) {
    fprintf(stderr, "test: walk bound: with room, %" PRIc3_w " of %" PRIc3_w
                    " cells are members\r\n", men_w, len_w);
    ret_i = 0;
  }
  u3z(r);

  r = u3m_sole_try(_walk_list(len_w, 0x7b000000));
  if ( r != lis ) {
    fprintf(stderr, "test: walk bound: an equal list isn't shared\r\n");
    ret_i = 0;
  }
  u3z(r);

  _GRAB_EXACT("walk bound: with room", lis);
  u3z(lis);
  return ret_i;
}

/* _test_walk_scope(): a walk runs inside another user of its yards,
**   whose bytes (taken at odd lengths) and ends it leaves alone.
*/
static c3_i
_test_walk_scope(void)
{
  c3_i      ret_i = 1;
  u3a_yard* wok_u = &u3a_Yard_wok;
  u3a_yard* res_u = &u3a_Yard_res;
  size_t    wok_i = wok_u->use_i, res_i = res_u->use_i;
  c3_y*     wok_y = u3a_yard_take(wok_u, 1001, 1);
  c3_y*     res_y = u3a_yard_take(res_u, 333, 1);
  size_t    wom_i = wok_u->use_i, rem_i = res_u->use_i, i_i;
  u3_noun   lis   = _walk_list(500, 0x7c000000);
  u3_noun   r;

  if ( !wok_y || !res_y ) {
    fprintf(stderr, "test: walk scope: no room\r\n");
    return 0;
  }
  memset(wok_y, 0xa5, 1001);
  memset(res_y, 0x5a, 333);

  //  a walk with marks, too (see _test_sole_refused())
  //
  r = u3m_sole_try(u3k(lis));
  if ( (r != lis) || !u3a_is_sole(lis) ) {
    fprintf(stderr, "test: walk scope: not canonicalized\r\n");
    ret_i = 0;
  }
  u3z(r);

  if ( !_test_sole_refused() ) {
    fprintf(stderr, "test: walk scope: sole refused\r\n");
    ret_i = 0;
  }

  if ( (wom_i != wok_u->use_i) || (rem_i != res_u->use_i) ) {
    fprintf(stderr, "test: walk scope: an end moved\r\n");
    ret_i = 0;
  }
  for ( i_i = 0; i_i < 1001; i_i++ ) {
    if ( 0xa5 != wok_y[i_i] ) { ret_i = 0; }
  }
  for ( i_i = 0; i_i < 333; i_i++ ) {
    if ( 0x5a != res_y[i_i] ) { ret_i = 0; }
  }
  if ( !ret_i ) {
    fprintf(stderr, "test: walk scope: the enclosing user's memory changed\r\n");
  }

  wok_u->use_i = wok_i;
  res_u->use_i = res_i;
  u3z(lis);
  return ret_i;
}

/* _yard_user(): take from both yards on whatever road this is, and
**   write there. what [how] says next: 0, put the ends back and return;
**   1, bail with them out; 2, be interrupted with them out; 3, with
**   them out, run a computation that fails the same way under a trap
**   of its own, find the ends back where they were here, then return.
*/
static u3_noun
_yard_user(u3_noun how, u3_noun dep)
{
  size_t wok_i = u3a_yard_here(&u3a_Yard_wok);
  size_t res_i = u3a_yard_here(&u3a_Yard_res);
  c3_y*  wok_y = u3a_yard_take(&u3a_Yard_wok, 4096 + 7, 1);
  c3_y*  res_y = u3a_yard_take(&u3a_Yard_res, 4096 + 5, 1);
  size_t wom_i = u3a_yard_here(&u3a_Yard_wok);
  size_t rem_i = u3a_yard_here(&u3a_Yard_res);
  c3_o   ret_o = c3y;

  if ( !wok_y || !res_y ) {
    return c3n;
  }
  memset(wok_y, 0x11 * (c3_y)(dep + 1), 4096 + 7);
  memset(res_y, 0x11 * (c3_y)(dep + 1), 4096 + 5);

  switch ( how ) {
    case 1: return u3m_bail(c3__exit);
    case 2: u3m_signal(c3__intr); return c3n;

    case 3: {
      u3_noun pro = u3m_soft_run(u3_nul, _yard_user, 1, dep + 1);
      size_t  i_i;

      if (  (wom_i != u3a_yard_here(&u3a_Yard_wok))
         || (rem_i != u3a_yard_here(&u3a_Yard_res)) )
      {
        ret_o = c3n;
      }
      for ( i_i = 0; i_i < (4096 + 7); i_i++ ) {
        if ( wok_y[i_i] != (c3_y)(0x11 * (dep + 1)) ) { ret_o = c3n; }
      }
      for ( i_i = 0; i_i < (4096 + 5); i_i++ ) {
        if ( res_y[i_i] != (c3_y)(0x11 * (dep + 1)) ) { ret_o = c3n; }
      }
      if ( 2 != u3h(pro) ) {
        ret_o = c3n;
      }
      u3z(pro);
    } break;

    default: break;
  }

  u3a_yard_back(&u3a_Yard_wok, wok_i);
  u3a_yard_back(&u3a_Yard_res, res_i);
  return ret_o;
}

static u3_noun
_yard_user_top(u3_noun how)
{
  return _yard_user(how, 1);
}

/* _test_yard_roads(): the yards on inner roads, under a user on the
**   home road that holds some of each: a leap leaves its memory alone,
**   and a failure of any kind puts both ends back where the trap that
**   catches it found them.
*/
static c3_i
_test_yard_roads(void)
{
  static const c3_c* cas_c[4] = { "returns", "bails", "interrupted",
                                  "bails under a trap" };
  c3_i      ret_i = 1;
  u3a_yard* wok_u = &u3a_Yard_wok;
  u3a_yard* res_u = &u3a_Yard_res;
  size_t    wok_i = wok_u->use_i, res_i = res_u->use_i;
  c3_y*     wok_y = u3a_yard_take(wok_u, 1001, 1);
  c3_y*     res_y = u3a_yard_take(res_u, 333, 1);
  size_t    wom_i = wok_u->use_i, rem_i = res_u->use_i, i_i;
  c3_w      how_w;

  if ( !wok_y || !res_y ) {
    fprintf(stderr, "test: yard roads: no room\r\n");
    return 0;
  }
  memset(wok_y, 0xa5, 1001);
  memset(res_y, 0x5a, 333);

  for ( how_w = 0; how_w < 4; how_w++ ) {
    u3_noun pro = u3m_soft(0, _yard_user_top, how_w);
    c3_m    wan_w = (1 == how_w) ? c3__exit : (2 == how_w) ? c3__intr : 0;

    if ( (wan_w != u3h(pro)) || (!wan_w && (c3y != u3t(pro))) ) {
      fprintf(stderr, "test: yard roads: %s: wrong result\r\n", cas_c[how_w]);
      ret_i = 0;
    }
    u3z(pro);

    if ( (wom_i != wok_u->use_i) || (rem_i != res_u->use_i) ) {
      fprintf(stderr, "test: yard roads: %s: ends at %zu and %zu, not %zu"
                      " and %zu\r\n",
              cas_c[how_w], wok_u->use_i, res_u->use_i, wom_i, rem_i);
      wok_u->use_i = wom_i;
      res_u->use_i = rem_i;
      ret_i = 0;
    }
    for ( i_i = 0; i_i < 1001; i_i++ ) {
      if ( 0xa5 != wok_y[i_i] ) { ret_i = 0; }
    }
    for ( i_i = 0; i_i < 333; i_i++ ) {
      if ( 0x5a != res_y[i_i] ) { ret_i = 0; }
    }
  }
  if ( !ret_i ) {
    fprintf(stderr, "test: yard roads: failed\r\n");
  }

  u3a_yard_back(wok_u, wok_i);
  u3a_yard_back(res_u, res_i);
  return ret_i;
}

/* _sing_dag(): compare two equal nouns of [dep_w] levels, built apart,
**   in the current setting. with 2^dep_w paths, a comparison that
**   re-compared every path would never finish.
*/
static c3_i
_sing_dag(const c3_c* cas_c, u3_noun a, u3_noun b)
{
  if ( c3y != u3r_sing(a, b) ) {
    fprintf(stderr, "test: sing dag: %s: not equal\r\n", cas_c);
    return 0;
  }
  return 1;
}

/* _test_sing_dag(): comparisons of equal DAGs with 2^200 paths finish, in
**                   every place unification can merge or write a slot: a
**                   comparison that re-compared every path never would.
*/
static c3_i
_test_sing_dag(void)
{
  c3_i    ret_i = 1;
  u3_noun a, b;

  //  home road: unification merges what it compares
  //
  a = _dag(200); b = _dag(200);
  ret_i &= _sing_dag("home", a, b);
  u3z(a); u3z(b);

  //  inner road, two home nouns: a home slot is written
  //
  a = _dag(200); b = _dag(200);
  u3m_hate(0);
  ret_i &= _sing_dag("inner, home", a, b);
  u3m_love(0);
  u3z(a); u3z(b);

  //  inner road, one junior: unification
  //
  a = _dag(200);
  u3m_hate(0);
  b = _dag(200);
  ret_i &= _sing_dag("inner, junior", a, b);
  u3m_love(0);
  u3z(a);

  //  inner road, a junior DAG over a home one, against an equal home
  //  copy: junior slots and home slots are written
  //
  a = _dag(200); b = _dag(220);
  u3m_hate(0);
  {
    u3_noun j = u3k(a);
    for ( c3_w i_w = 0; i_w < 20; i_w++ ) {
      j = u3nc(u3k(j), j);
    }
    ret_i &= _sing_dag("inner, junior over home", j, b);
    u3z(j);
  }
  u3m_love(0);
  u3z(a); u3z(b);

  //  a nested road, both on the road above: unification there
  //
  u3m_hate(0);
  a = _dag(200); b = _dag(200);
  u3m_hate(0);
  ret_i &= _sing_dag("nested", a, b);
  u3m_love(0);
  u3m_love(0);

  //  as while promoting a junior road ([kid_p] set): this road unifies
  //  too, losing old values at the end of the exit (here, by hand)
  //
  a = _dag(200); b = _dag(200);
  u3R->kid_p = u3of(u3a_road, u3R);
  ret_i &= _sing_dag("promotion", a, b);
  u3R->kid_p = 0;
  u3a_lose_drain(0, 0, 0, 0);
  if ( u3h(a) != u3h(b) ) {
    fprintf(stderr, "test: sing dag: promotion: not unified\r\n");
    ret_i = 0;
  }
  u3z(a); u3z(b);

  return ret_i;
}

/* _test_sole_lazy(): u3m_sole_home() canonicalizes on the home road, and
**                    leaves inner roads' nouns to the exit home.
*/
static c3_i
_test_sole_lazy(void)
{
  c3_i    ret_i = 1;
  u3_noun can = u3m_sole_home(u3nt(7, 8, 9));
  u3_noun som;

  if ( !u3a_sole_has(can) ) {
    fprintf(stderr, "test: sole lazy: home not canonical\r\n");
    ret_i = 0;
  }

  u3m_hate(0);
  som = u3nt(7, 8, 9);
  {
    u3_noun pro = u3m_sole_home(u3k(som));

    if ( pro != som ) {
      fprintf(stderr, "test: sole lazy: inner road canonicalized\r\n");
      ret_i = 0;
    }
    u3z(pro);
  }
  {
    u3_noun pro = u3m_sole_try(u3k(som));

    if ( pro != can ) {
      fprintf(stderr, "test: sole lazy: try missed the member\r\n");
      ret_i = 0;
    }
    u3z(pro);
  }
  u3z(som);
  u3m_love(0);

  u3z(can);
  return ret_i;
}

/* _gap_on(): x_{k+1} = [x_k [w_k x_k]] over [x] (transferred), w_k a
**   fresh list of [len_w] atoms: each shared x_k is met again only after
**   w_k's cells, so a visited set that forgot entries would lose it.
*/
static u3_noun
_gap_on(u3_noun x, c3_w dep_w, c3_w len_w)
{
  for ( c3_w i_w = 0; i_w < dep_w; i_w++ ) {
    u3_noun w = 0;
    for ( c3_w j_w = 0; j_w < len_w; j_w++ ) {
      w = u3nc(100 + (i_w * len_w) + j_w, w);
    }
    x = u3nc(u3k(x), u3nc(w, x));
  }
  return x;
}

static u3_noun
_gap(c3_w dep_w, c3_w len_w)
{
  return _gap_on(u3nc(1, 2), dep_w, len_w);
}

/* _crib_list(): a fresh list of [len_w] distinct cells, [ [bas_w+i] ...].
*/
static u3_noun
_crib_list(c3_w len_w, c3_w bas_w)
{
  u3_noun lis = u3_nul;

  for ( c3_w i_w = 0; i_w < len_w; i_w++ ) {
    lis = u3nc(bas_w + i_w, lis);
  }
  return lis;
}

/* _test_crib(): a crib grows to its ceiling, and gives memory back;
**              the visited set grows from 16 entries rather than
**              filling below its ceiling, and shrinks back; full at its
**              ceiling, the walk stops, which is reported; and it's
**              cleared between excursions.
*/
static c3_i
_test_crib(void)
{
  c3_i ret_i = 1;

  //  a yard takes up to its reservation and no further, gives back to
  //  a saved end keeping what it committed, and back at its start gives
  //  back what it committed past its floor
  //
  {
    u3a_yard yar_u = {0};
    size_t   max_i = 1 << 22, sav_i;
    c3_y*    one_y;
    c3_y*    two_y;

    u3a_yard_init(&yar_u, max_i);
    one_y = u3a_yard_take(&yar_u, 24, 1);
    sav_i = yar_u.use_i;
    two_y = u3a_yard_take(&yar_u, max_i - 24, 1);

    if (  !one_y || (two_y != (one_y + 24)) || u3a_yard_take(&yar_u, 1, 1)
       || (max_i != yar_u.use_i) || (max_i != yar_u.com_i) )
    {
      fprintf(stderr, "test: crib: yard: take\r\n");
      ret_i = 0;
    }
    else {
      memset(one_y, 0x11, 24);
      memset(two_y, 0x22, max_i - 24);
    }

    u3a_yard_back(&yar_u, sav_i);
    if ( (yar_u.com_i != max_i) || yar_u.shr_w || (0x11 != one_y[23]) ) {
      fprintf(stderr, "test: crib: yard: back to a saved end\r\n");
      ret_i = 0;
    }
    u3a_yard_give(&yar_u, sav_i);
    if ( yar_u.use_i || (yar_u.com_i != max_i) ) {
      fprintf(stderr, "test: crib: yard: give\r\n");
      ret_i = 0;
    }
    u3a_yard_back(&yar_u, 0);
    if ( (yar_u.com_i != yar_u.min_i) || (1 != yar_u.shr_w) ) {
      fprintf(stderr, "test: crib: yard: back to the start (%zu committed)\r\n",
              yar_u.com_i);
      ret_i = 0;
    }
    if ( u3a_yard_take(&yar_u, 24, 1) != one_y ) {
      fprintf(stderr, "test: crib: yard: take after the drop\r\n");
      ret_i = 0;
    }
    if (  (u3a_yard_take(&yar_u, max_i - 24, 1) != two_y)
       || u3a_yard_take(&yar_u, 8, 1) )
    {
      fprintf(stderr, "test: crib: yard: take again\r\n");
      ret_i = 0;
    }
    else {
      memset(two_y, 0x33, max_i - 24);
    }
    u3a_yard_init(&yar_u, 100);
    if (  (96 != yar_u.max_i) || !u3a_yard_take(&yar_u, 96, 1)
       || u3a_yard_take(&yar_u, 1, 1) )
    {
      fprintf(stderr, "test: crib: yard: small\r\n");
      ret_i = 0;
    }

    //  aligned takes: the end moves up to the alignment first, takes of
    //  one size and alignment are contiguous, a zero-length take aligns
    //  the end alone, and a take that doesn't fit takes nothing, pad
    //  included
    //
    {
      c3_y *odd_y, *one_y, *two_y, *nul_y;
      size_t end_i;

      u3a_yard_init(&yar_u, 64);
      odd_y = u3a_yard_take(&yar_u, 3, 1);
      one_y = u3a_yard_take(&yar_u, 8, 8);
      two_y = u3a_yard_take(&yar_u, 8, 8);

      if (  !odd_y || (one_y != (odd_y + 8)) || (two_y != (one_y + 8))
         || (24 != u3a_yard_here(&yar_u)) )
      {
        fprintf(stderr, "test: crib: yard: aligned takes\r\n");
        ret_i = 0;
      }

      (void)u3a_yard_take(&yar_u, 1, 1);
      nul_y = u3a_yard_take(&yar_u, 0, 16);
      if ( (nul_y != (odd_y + 32)) || (32 != u3a_yard_here(&yar_u)) ) {
        fprintf(stderr, "test: crib: yard: zero-length take\r\n");
        ret_i = 0;
      }

      (void)u3a_yard_take(&yar_u, 25, 1);
      end_i = u3a_yard_here(&yar_u);
      if (  u3a_yard_take(&yar_u, 8, 8) || (end_i != u3a_yard_here(&yar_u))
         || !u3a_yard_take(&yar_u, 7, 1) )
      {
        fprintf(stderr, "test: crib: yard: aligned take at the end\r\n");
        ret_i = 0;
      }

      u3a_yard_back(&yar_u, 3);
      if ( u3a_yard_take(&yar_u, 1, 1) != (odd_y + 3) ) {
        fprintf(stderr, "test: crib: yard: back\r\n");
        ret_i = 0;
      }
    }
  }

  //  the region
  //
  {
    u3a_crib cib_u = {0};
    size_t   max_i = 1 << 20;
    c3_w     bad_w = 0;

    u3a_crib_init(&cib_u, 4096, max_i);
    memset(cib_u.buf_y, 0xff, 4096);
    if ( !u3a_crib_grow(&cib_u, max_i) || u3a_crib_grow(&cib_u, max_i + 1)
       || (max_i != cib_u.len_i) )
    {
      fprintf(stderr, "test: crib: grow\r\n");
      ret_i = 0;
    }
    for ( size_t i_i = 4096; i_i < max_i; i_i++ ) {
      if ( cib_u.buf_y[i_i] ) bad_w++;
    }
    memset(cib_u.buf_y, 0xff, max_i);
    u3a_crib_shrink(&cib_u, 4096 + 7);
    if ( (4096 + 7) != cib_u.len_i ) bad_w++;
    u3_assert( u3a_crib_grow(&cib_u, max_i) );
    for ( size_t i_i = 0; i_i < max_i; i_i++ ) {
      if ( (i_i < 4096 + 7) != !!cib_u.buf_y[i_i] ) bad_w++;
    }
    if ( bad_w ) {
      fprintf(stderr, "test: crib: %u bytes wrong\r\n", (unsigned)bad_w);
      ret_i = 0;
    }
    //  NB: the test's reservation (1 MiB of address space) is kept
  }

  //  the visited set grows from 16 entries, so a walk that meets each
  //  shared cell again only after many others stays linear; then it
  //  shrinks back over a few quiet excursions
  //
  {
    struct timespec bef_u;
    c3_d mic_d, vcp_d;

    u3m_sole_visit_size(4, 0);
    _cpu_mark(&bef_u);
    u3m_hate(0);
    u3z(u3m_sole_try(_gap(40, 64)));
    u3m_love(0);
    if ( (mic_d = _us_since(&bef_u)) > 1000000 ) {
      fprintf(stderr, "test: crib: gap %" PRIu64 " us\r\n", mic_d);
      ret_i = 0;
    }
    if ( (vcp_d = u3m_sole_visit_cap()) <= 16 ) {
      fprintf(stderr, "test: crib: visited set didn't grow (%" PRIu64 ")\r\n",
              vcp_d);
      ret_i = 0;
    }
    for ( c3_w i_w = 0; i_w < 16; i_w++ ) {
      u3m_hate(0);
      u3m_love(0);
    }
    if ( 16 != u3m_sole_visit_cap() ) {
      fprintf(stderr, "test: crib: visited set didn't shrink (%" PRIu64 ")\r\n",
              u3m_sole_visit_cap());
      ret_i = 0;
    }
  }

  //  the visited set at a ceiling of 64 entries: try still leaves a
  //  fresh junior noun as it is, and the fill is counted, once, and
  //  reported
  //
  {
    u3_noun fre, r;

    u3m_sole_visit_size(4, 6);
    u3e_Meter.cib_u[0].ovf_d = 0;
    u3m_hate(0);
    fre = _crib_list(1000, 1U << 20);
    r   = u3m_sole_try(u3k(fre));
    if ( r != fre ) {
      fprintf(stderr, "test: crib: full: fresh noun replaced\r\n");
      ret_i = 0;
    }
    u3z(r); u3z(fre);
    u3m_love(0);

    if ( (64 != u3e_Meter.cib_u[0].cap_d) || (1 != u3e_Meter.cib_u[0].ovf_d) ) {
      fprintf(stderr, "test: crib: full: counted %" PRIu64 " times\r\n",
                      u3e_Meter.cib_u[0].ovf_d);
      ret_i = 0;
    }
    u3m_crib_report();
  }

  //  full, the walk stops: a shared noun whose parts are met again only
  //  after more cells than the set holds (2^200 paths) is left as it is,
  //  as is a copy of a member for the rest of the excursion. the next
  //  excursion shares again
  //
  {
    u3_noun can = u3m_sole_try(_crib_list(8, 1U << 22));
    u3_noun fre, r;

    u3e_Meter.cib_u[0].ovf_d = 0;
    u3m_hate(0);
    fre = _gap(200, 100);
    r   = u3m_sole_try(u3k(fre));
    if ( r != fre ) {
      fprintf(stderr, "test: crib: full: shared noun replaced\r\n");
      ret_i = 0;
    }
    u3z(r); u3z(fre);

    fre = _crib_list(8, 1U << 22);
    r   = u3m_sole_try(u3k(fre));
    if ( r != fre ) {
      fprintf(stderr, "test: crib: full: shared while full\r\n");
      ret_i = 0;
    }
    u3z(r); u3z(fre);
    u3m_love(0);

    if ( 1 != u3e_Meter.cib_u[0].ovf_d ) {
      fprintf(stderr, "test: crib: full: shared noun didn't fill the set\r\n");
      ret_i = 0;
    }

    u3m_hate(0);
    r = u3m_sole_try(_crib_list(8, 1U << 22));
    if ( r != can ) {
      fprintf(stderr, "test: crib: full: not shared on the next excursion\r\n");
      ret_i = 0;
    }
    u3z(r);
    u3m_love(0);
    u3z(can);
    u3m_crib_report();
  }

  //  clearing: an excursion fills the set with a junior list's cells; the
  //  next builds a junior copy of a member list, likely at the same
  //  addresses, and try must find the member. a short list in a set at
  //  full size is cleared through the set's log; a long one, in a set
  //  that grew, by zeroing it
  //
  for ( c3_w i_w = 0; i_w < 2; i_w++ ) {
    c3_w    len_w = i_w ? 5000 : 100;
    u3_noun hom   = u3m_sole_home(_crib_list(len_w, 0));
    u3_noun jun, r;

    u3m_sole_visit_size(i_w ? 4 : 14, 0);
    u3m_hate(0);
    u3z(u3m_sole_try(_crib_list(len_w, 1U << 20)));
    u3m_love(0);

    u3m_hate(0);
    jun = _crib_list(len_w, 0);
    r   = u3m_sole_try(jun);
    if ( r != hom ) {
      fprintf(stderr, "test: crib: clear (%u cells): member not found\r\n",
              (unsigned)len_w);
      ret_i = 0;
    }
    u3z(r);
    u3m_love(0);
    u3z(hom);
  }

  u3m_sole_visit_size(14, 0);
  return ret_i;
}

/* _test_visit_samp(): the profiling sampler runs nock on the home road
**   in the middle of an inner road's computation. a walk of the home
**   road there has marks of its own: the inner walk's aren't cleared,
**   and are still found.
*/
static c3_i
_test_visit_samp(void)
{
  c3_i    ret_i = 1;
  u3_noun hom   = u3nc(0x7d01, 0x7d02);
  u3_noun jun, r;
  c3_d    clr_d, eiv_d;

  u3m_hate(0);
  jun = _crib_list(8, 1U << 23);
  r   = u3m_sole_try(u3k(jun));
  u3z(r);

  clr_d = u3e_Meter.cib_u[0].clg_d + u3e_Meter.cib_u[0].cdp_d;
  {
    u3a_road* rod_u = u3R;

    //  the home road is this road's parent. it isn't named as
    //  &(u3H->rod_u): this file doesn't see the road's alignment as
    //  the library does on 64-bit windows (the system's jmp_buf), so
    //  it would place the road 8 bytes off within u3H
    //
    u3R = u3to(u3a_road, u3R->par_p);
    r   = u3m_sole_try(hom);
    u3R = rod_u;
  }

  if ( (r != hom) || !u3a_sole_has(hom) ) {
    fprintf(stderr, "test: visit samp: the home noun isn't a member\r\n");
    ret_i = 0;
  }
  if ( clr_d != (u3e_Meter.cib_u[0].clg_d + u3e_Meter.cib_u[0].cdp_d) ) {
    fprintf(stderr, "test: visit samp: the home walk cleared the inner marks\r\n");
    ret_i = 0;
  }

  eiv_d = u3e_Meter.eiv_d;
  r     = u3m_sole_try(u3k(jun));
  if ( (r != jun) || (eiv_d == u3e_Meter.eiv_d) ) {
    fprintf(stderr, "test: visit samp: the inner walk's mark is gone\r\n");
    ret_i = 0;
  }
  u3z(r); u3z(jun);
  u3m_love(0);

  u3z(hom);
  return ret_i;
}

/* _ts_same(): the compact table's member is [*ptr_v].
*/
static c3_t
_ts_same(u3_noun key, void* ptr_v)
{
  return key == *(u3_noun*)ptr_v;
}

/* _ts_check(): every bucket's distance is from its member's home, in
**              Robin Hood order, and the count is right.
*/
static c3_i
_ts_check(_cs_tab* tab_u)
{
  c3_d len_d = 0;

  for ( c3_d i_d = 0; i_d < tab_u->cap_d; i_d++ ) {
    c3_h key_h = _cs_key(tab_u, i_d);

    if ( key_h ) {
      u3_noun som   = _cs_noun(tab_u, key_h);
      c3_d    hom_d = _cs_home(tab_u, u3r_mug(som));
      c3_d    dis_d = ( i_d >= hom_d ) ? i_d - hom_d : i_d + tab_u->cap_d - hom_d;

      if ( dis_d != *_cs_dis(tab_u, i_d) ) {
        fprintf(stderr, "test: soletab: bucket %" PRIu64 " distance %u, not %" PRIu64 "\r\n",
                i_d, (unsigned)*_cs_dis(tab_u, i_d), dis_d);
        return 0;
      }
      len_d++;
    }
  }
  if ( len_d != tab_u->len_d ) {
    fprintf(stderr, "test: soletab: %" PRIu64 " members, counted %" PRIu64 "\r\n",
            tab_u->len_d, len_d);
    return 0;
  }
  return 1;
}

/* _test_soletab(): the compact table against a reference: random adds,
**                  erases and lookups, growing at the limit and between
**                  "events", then shrinking.
*/
static c3_i
_test_soletab(void)
{
  c3_i    ret_i = 1;
  c3_w    num_w = 6000, i_w, k_w;
  u3_noun cel[6000];
  c3_t    has_t[6000] = {0};
  c3_d    len_d = 0;
  _cs_tab tab_u;

  //  keys round-trip, for cells and atoms
  //
  {
    u3_noun c = u3nc(1, 2);
    c3_d    big_d[2] = { 0x123456789abcdefULL, 0xfedcba987654321ULL };
    u3_noun a = u3i_chubs(2, big_d);

    _cs_tab vat_u = { .cel_t = 0 }, cet_u = { .cel_t = 1 };
    if (  (c != _cs_noun(&cet_u, _cs_slot(c)))
       || (a != _cs_noun(&vat_u, _cs_slot(a))) )
    {
      fprintf(stderr, "test: soletab: keys don't round-trip\r\n");
      ret_i = 0;
    }
    u3z(c); u3z(a);
  }

#ifdef VERE64
  //  a home noun past the keys' reach (128 GiB of home heap) has no key,
  //  and isn't added
  //
  {
    u3_noun yon = u3a_to_pom((c3_w)(_CS_KEY_MAX * _CS_UNIT));
    u3_noun ner = u3a_to_pom((c3_w)((_CS_KEY_MAX - 1) * _CS_UNIT));

    if ( _cs_reaches(yon) || !_cs_reaches(ner) || u3m_sole_add(yon) ) {
      fprintf(stderr, "test: soletab: reach\r\n");
      ret_i = 0;
    }
  }
#endif

  for ( i_w = 0; i_w < num_w; i_w++ ) {
    cel[i_w] = u3nc(i_w + 1, 7);
    (void)u3r_mug(cel[i_w]);
  }

  _cs_init(&tab_u, 1);
  srand(1);

  for ( k_w = 0; ret_i && (k_w < 300000); k_w++ ) {
    i_w = (c3_w)rand() % num_w;

    switch ( rand() % 3 ) {
      case 0: {
        if ( !has_t[i_w] ) {
          if ( k_w & 1 ) {
            _cs_add(&tab_u, cel[i_w]);
          }
          else {
            c3_d pos_d;
            if (  (cel[i_w] != _cs_put(&tab_u, cel[i_w], u3r_mug(cel[i_w]), _ts_same, &pos_d))
               || (~0ULL == pos_d) )
            {
              fprintf(stderr, "test: soletab: put of %u wrong\r\n", (unsigned)i_w);
              ret_i = 0;
            }
          }
          has_t[i_w] = 1;
          len_d++;
        }
        else {
          c3_d pos_d;
          if (  (cel[i_w] != _cs_put(&tab_u, cel[i_w], u3r_mug(cel[i_w]), _ts_same, &pos_d))
             || (~0ULL != pos_d) )
          {
            fprintf(stderr, "test: soletab: put of present %u wrong\r\n", (unsigned)i_w);
            ret_i = 0;
          }
        }
      } break;

      case 1: {
        c3_d pos_d = _cs_erase(&tab_u, cel[i_w]);

        if ( has_t[i_w] != (~0ULL != pos_d) ) {
          fprintf(stderr, "test: soletab: erase of %u wrong\r\n", (unsigned)i_w);
          ret_i = 0;
        }
        if ( has_t[i_w] ) len_d--;
        has_t[i_w] = 0;
      } break;

      default: {
        u3_weak got = _cs_get(&tab_u, u3r_mug(cel[i_w]), _ts_same, &cel[i_w]);

        if ( has_t[i_w] != (u3_none != got) ) {
          fprintf(stderr, "test: soletab: lookup of %u wrong\r\n", (unsigned)i_w);
          ret_i = 0;
        }
      } break;
    }

    if ( len_d != tab_u.len_d ) {
      fprintf(stderr, "test: soletab: length %" PRIu64 ", not %" PRIu64 "\r\n",
              tab_u.len_d, len_d);
      ret_i = 0;
    }

    //  an "event" boundary now and then
    //
    if ( 0 == (k_w % 5000) ) {
      _cs_tend(&tab_u);
      ret_i &= _ts_check(&tab_u);
    }
  }

  //  erase most, then shrink between events
  //
  {
    c3_d lin_d;

    for ( i_w = 0; i_w < num_w; i_w++ ) {
      if ( has_t[i_w] && (i_w % 16) ) {
        _cs_erase(&tab_u, cel[i_w]);
        has_t[i_w] = 0;
      }
    }
    lin_d = tab_u.lin_d;
    _cs_tend(&tab_u);
    if ( tab_u.lin_d >= lin_d ) {
      fprintf(stderr, "test: soletab: didn't shrink (%" PRIu64 " lines)\r\n", lin_d);
      ret_i = 0;
    }
    ret_i &= _ts_check(&tab_u);
    for ( i_w = 0; i_w < num_w; i_w++ ) {
      u3_weak got = _cs_get(&tab_u, u3r_mug(cel[i_w]), _ts_same, &cel[i_w]);
      if ( has_t[i_w] != (u3_none != got) ) {
        fprintf(stderr, "test: soletab: after shrinking, %u wrong\r\n", (unsigned)i_w);
        ret_i = 0;
        break;
      }
    }
  }

  if ( !_cs_met.gro_d[0] || !_cs_met.gro_d[1] ) {
    fprintf(stderr, "test: soletab: resizes %" PRIu64 " between, %" PRIu64 " at the limit\r\n",
            _cs_met.gro_d[0], _cs_met.gro_d[1]);
    ret_i = 0;
  }

  c3_free(tab_u.lin_u);
  for ( i_w = 0; i_w < num_w; i_w++ ) u3z(cel[i_w]);
  return ret_i;
}

/* _ts_forge(): a fresh cell whose cached mug is [mug_h].
*/
static u3_noun
_ts_forge(c3_w i_w, c3_h mug_h)
{
  u3_noun cel = u3nc(i_w + 1, 9);

  ((u3a_noun*)u3a_to_ptr(cel))->mug_w = mug_h;
  return cel;
}

/* _ts_all(): cells [cel] are members of [tab_u], which checks out.
*/
static c3_i
_ts_all(_cs_tab* tab_u, u3_noun* cel, c3_w len_w)
{
  for ( c3_w i_w = 0; i_w < len_w; i_w++ ) {
    if ( cel[i_w] != _cs_get(tab_u, u3r_mug(cel[i_w]), _ts_same, &cel[i_w]) ) {
      return 0;
    }
  }
  return _ts_check(tab_u);
}

/* _test_soletab_mug(): members that share a mug, or have neighboring
**   ones, crowd one run of buckets. the 256th with one mug is refused,
**   not placed past the largest distance; and a rebuild too small to
**   hold a run keeps every member, at a larger size.
*/
static c3_i
_test_soletab_mug(void)
{
# define _TS_ONE  300
# define _TS_RUN  (_CS_DIS_MAX + 1)
# define _TS_TWO  100
  c3_i    ret_i = 1;
  u3_noun cel[_TS_ONE];
  _cs_tab tab_u;
  c3_w    i_w;

  //  one mug: 255 fit, at distances 0 to 254
  //
  _cs_init(&tab_u, 1);
  for ( i_w = 0; i_w < _TS_ONE; i_w++ ) {
    c3_t add_t;

    cel[i_w] = _ts_forge(i_w, 0x1234567);

    if ( i_w & 1 ) {
      add_t = ( ~0ULL != _cs_add(&tab_u, cel[i_w]) );
    }
    else {
      c3_d pos_d;
      add_t = ( cel[i_w] == _cs_put(&tab_u, cel[i_w], 0x1234567, _ts_same, &pos_d) );
    }
    if ( add_t != (i_w < _TS_RUN) ) {
      fprintf(stderr, "test: soletab: mug: member %u %s\r\n", (unsigned)i_w,
              add_t ? "added past the limit" : "refused");
      ret_i = 0;
    }
  }
  if ( (_TS_RUN != tab_u.len_d) || !_ts_all(&tab_u, cel, _TS_RUN) ) {
    fprintf(stderr, "test: soletab: mug: the run is wrong\r\n");
    ret_i = 0;
  }
  if ( u3_none != _cs_get(&tab_u, 0x1234567, _ts_same, &cel[_TS_RUN]) ) {
    fprintf(stderr, "test: soletab: mug: a refused noun is a member\r\n");
    ret_i = 0;
  }

  //  with one gone, another fits; and the run survives a rebuild
  //
  _cs_erase(&tab_u, cel[7]);
  if ( ~0ULL == _cs_add(&tab_u, cel[_TS_RUN]) ) {
    fprintf(stderr, "test: soletab: mug: no room after an erase\r\n");
    ret_i = 0;
  }
  {
    u3_noun out = cel[7];
    cel[7]       = cel[_TS_RUN];
    cel[_TS_RUN] = out;
  }
  _cs_resize(&tab_u, 4 * _CS_LIN_MIN);
  if ( (_TS_RUN != tab_u.len_d) || !_ts_all(&tab_u, cel, _TS_RUN) ) {
    fprintf(stderr, "test: soletab: mug: the run didn't survive a rebuild\r\n");
    ret_i = 0;
  }
  c3_free(tab_u.lin_u);

  //  two mugs whose home buckets are over a run apart in a large table,
  //  and under 100 apart in the smallest: 255 members of one and 100 of
  //  the other fit in the first, and can't in the second
  //
  {
    u3_noun two[_TS_TWO];
    c3_h    mua_h = 1, mub_h;
    c3_d    lin_d;

    _cs_init(&tab_u, 1);
    _cs_resize(&tab_u, 8 * _CS_LIN_MIN);

    while ( _cs_home(&tab_u, mua_h) > (tab_u.cap_d / 2) ) mua_h++;
    for ( mub_h = mua_h + 1; ; mub_h++ ) {
      c3_d hom_d = _cs_home(&tab_u, mub_h), bas_d = _cs_home(&tab_u, mua_h);
      if ( (hom_d >= (bas_d + 260)) && (hom_d <= (bas_d + 700)) ) break;
    }

    for ( i_w = 0; i_w < _TS_RUN; i_w++ ) {
      ((u3a_noun*)u3a_to_ptr(cel[i_w]))->mug_w = mua_h;
      if ( ~0ULL == _cs_add(&tab_u, cel[i_w]) ) ret_i = 0;
    }
    for ( i_w = 0; i_w < _TS_TWO; i_w++ ) {
      two[i_w] = _ts_forge(1000 + i_w, mub_h);
      if ( ~0ULL == _cs_add(&tab_u, two[i_w]) ) ret_i = 0;
    }
    if ( !ret_i ) {
      fprintf(stderr, "test: soletab: mug: two runs don't fit when apart\r\n");
    }

    _cs_resize(&tab_u, _CS_LIN_MIN);
    lin_d = tab_u.lin_d;

    if (  (lin_d <= _CS_LIN_MIN) || (lin_d != tab_u.flo_d)
       || ((_TS_RUN + _TS_TWO) != tab_u.len_d)
       || !_ts_all(&tab_u, cel, _TS_RUN) || !_ts_all(&tab_u, two, _TS_TWO) )
    {
      fprintf(stderr, "test: soletab: mug: a rebuild too small lost members,"
                      " or stayed small (%" PRIu64 " lines)\r\n", lin_d);
      ret_i = 0;
    }

    //  between events, it doesn't shrink below what worked
    //
    _cs_tend(&tab_u);
    if ( lin_d != tab_u.lin_d ) {
      fprintf(stderr, "test: soletab: mug: shrank below its floor\r\n");
      ret_i = 0;
    }

    c3_free(tab_u.lin_u);
    for ( i_w = 0; i_w < _TS_TWO; i_w++ ) u3z(two[i_w]);
  }

  for ( i_w = 0; i_w < _TS_ONE; i_w++ ) u3z(cel[i_w]);
  return ret_i;
# undef _TS_ONE
# undef _TS_RUN
# undef _TS_TWO
}

/* _memcmp_sign(): -1, 0 or 1.
*/
static c3_i
_memcmp_sign(c3_i x_i)
{
  return ( x_i < 0 ) ? -1 : ( x_i > 0 ) ? 1 : 0;
}

/* _test_memcmp(): c3_memcmp(), by sign: every length to 80 at every
**   alignment, equal and with one difference at each position, both ways
**   round, and bytes on either side of 0x80 (a signed compare would get
**   those wrong). the expected sign is the differing bytes', not the C
**   library's memcmp(), which on musl is c3_memcmp().
*/
static c3_i
_test_memcmp(void)
{
  c3_y lef_y[96], rit_y[96];
  c3_h len_h, off_h, pos_h, i_h;
  c3_i ret_i = 1;

  for ( len_h = 0; len_h <= 80; len_h++ ) {
    for ( off_h = 0; off_h < 8; off_h++ ) {
      c3_y* l_y = lef_y + off_h;
      c3_y* r_y = rit_y + (7 - off_h);

      for ( i_h = 0; i_h < len_h; i_h++ ) {
        l_y[i_h] = r_y[i_h] = (c3_y)(0x7b + 37 * i_h);
      }

      if ( 0 != c3_memcmp(l_y, r_y, len_h) ) {
        fprintf(stderr, "memcmp: equal, len %u off %u: unequal\r\n",
                        len_h, off_h);
        ret_i = 0;
      }

      for ( pos_h = 0; pos_h < len_h; pos_h++ ) {
        c3_y old_y = r_y[pos_h];
        c3_y alt_y[2] = { (c3_y)(l_y[pos_h] ^ 0x80), (c3_y)(l_y[pos_h] + 1) };

        for ( i_h = 0; i_h < 2; i_h++ ) {
          r_y[pos_h] = alt_y[i_h];

          c3_i wan_i = _memcmp_sign((c3_i)l_y[pos_h] - (c3_i)r_y[pos_h]);

          if (  (wan_i != _memcmp_sign(c3_memcmp(l_y, r_y, len_h)))
             || (-wan_i != _memcmp_sign(c3_memcmp(r_y, l_y, len_h))) )
          {
            fprintf(stderr, "memcmp: len %u off %u pos %u: wrong sign\r\n",
                            len_h, off_h, pos_h);
            ret_i = 0;
          }
        }

        r_y[pos_h] = old_y;
      }
    }
  }

  return ret_i;
}

static c3_i
_test_equality(void)
{
  c3_i ret_i = 1;

  if ( !_test_sole_set() ) {
    fprintf(stderr, "test: equality: sole set: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_sole_lazy() ) {
    fprintf(stderr, "test: equality: sole lazy: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_soletab() ) {
    fprintf(stderr, "test: equality: soletab: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_soletab_mug() ) {
    fprintf(stderr, "test: equality: soletab mug: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_visit_samp() ) {
    fprintf(stderr, "test: equality: visit samp: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_crib() ) {
    fprintf(stderr, "test: equality: crib: failed\r\n");
    ret_i = 0;
  }


  if ( !_test_sing_dag() ) {
    fprintf(stderr, "test: equality: sing dag: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_sole_dag() ) {
    fprintf(stderr, "test: equality: sole dag: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_sole_refused() ) {
    fprintf(stderr, "test: equality: sole refused: failed\r\n");
    ret_i = 0;
  }

  //  again with room to list 16 of the walk's 201 marks: the rest are
  //  kept in the bitmap alone, and the walk is still linear
  //
  {
    c3_d cdp_d = u3e_Meter.cib_u[3].cdp_d;

    u3m_yard_size(0, 16 * sizeof(c3_w));
    if ( !_test_sole_refused() || (cdp_d == u3e_Meter.cib_u[3].cdp_d) ) {
      fprintf(stderr, "test: equality: sole refused, marks past their list: failed\r\n");
      ret_i = 0;
    }
    u3m_yard_size(0, 0);
  }

  if ( !_test_walk_bound() ) {
    fprintf(stderr, "test: equality: walk bound: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_pin_bound() ) {
    fprintf(stderr, "test: equality: pin bound: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_walk_scope() ) {
    fprintf(stderr, "test: equality: walk scope: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_yard_roads() ) {
    fprintf(stderr, "test: equality: yard roads: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_take_sole() ) {
    fprintf(stderr, "test: equality: take sole: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_sole() ) {
    fprintf(stderr, "test: equality: sole: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_unify_home() ) {
    fprintf(stderr, "test: equality: unify home: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_unify_inner() ) {
    fprintf(stderr, "test: equality: unify inner: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_unify_senior() ) {
    fprintf(stderr, "test: equality: unify senior: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_unify_senior_deep() ) {
    fprintf(stderr, "test: equality: unify senior deep: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_unify_senior_slot() ) {
    fprintf(stderr, "test: equality: unify senior slot: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_unify_senior_full() ) {
    fprintf(stderr, "test: equality: unify senior full: failed\r\n");
    ret_i = 0;
  }
  if ( !_test_lose_full() ) {
    fprintf(stderr, "test: equality: lose full: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_memcmp() ) {
    fprintf(stderr, "test: equality: memcmp: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_take_mend() ) {
    fprintf(stderr, "test: equality: take mend: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_take_mend_full() ) {
    fprintf(stderr, "test: equality: take mend full: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_unify_inner_home() ) {
    fprintf(stderr, "test: equality: unify inner-home: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_unify_sand() ) {
    fprintf(stderr, "test: equality: unify sand: failed\r\n");
    ret_i = 0;
  }

  return ret_i;
}

/* main(): run all test cases.
*/
int
main(int argc, char* argv[])
{
  _setup();

  if ( !_test_equality() ) {
    fprintf(stderr, "test equality: failed\r\n");
    exit(1);
  }

  //  GC, failing on a leak
  //
  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();

  fprintf(stderr, "test equality: ok\r\n");
  return 0;
}
