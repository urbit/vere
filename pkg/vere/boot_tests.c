/// @file

#include "ivory.h"
#include "noun.h"
#include "ur/ur.h"
#include "vere.h"

/* _setup(): prepare for tests.
*/
static void
_setup(void)
{
  c3_d          len_d = u3_Ivory_pill_len;
  c3_y*         byt_y = u3_Ivory_pill;
  u3_cue_xeno*  sil_u;
  u3_weak       pil;

  u3C.wag_h |= u3o_hashless;
  u3m_boot_lite(1 << 27);
  sil_u = u3s_cue_xeno_init_with(ur_fib27, ur_fib28);
  if ( u3_none == (pil = u3s_cue_xeno_with(sil_u, len_d, byt_y)) ) {
    printf("*** fail _setup 1\n");
    exit(1);
  }
  u3s_cue_xeno_done(sil_u);
  if ( c3n == u3v_boot_lite(pil) ) {
    printf("*** fail _setup 2\n");
    exit(1);
  }
}

/* _test_lily(): test small noun parsing.
*/
static void
_test_lily()
{
  c3_l lit_l;

  //  1: value too large should fail
  {
    c3_w big_w[] = {(c3_w)0, (c3_w)0, (c3_w)1};
    u3_noun big = u3i_words(3, big_w);
    u3_noun cod = u3dc("scot", c3__uv, big);

    if ( c3y == u3v_lily(c3__uv, cod, &lit_l) ) {
      printf("*** fail _test_lily-1\n");
      exit(1);
    }
  }

  //  2a: maximum direct atom value should succeed
  {
    u3_noun cod = u3dc("scot", c3__ud, u3a_direct_max);
    if ( (c3n == u3v_lily(c3__ud, cod, &lit_l)) ||
         (u3a_direct_max != lit_l) ) {
      printf("*** fail _test_lily-2a\n");
      exit(1);
    }
  }

  //  2b: value with indirect flag set should fail: "strange lily"
  {
    u3_noun cod = u3dc("scot", c3__ux, u3i_word(u3a_indirect_flag));
    if ( c3y == u3v_lily(c3__ux, cod, &lit_l) ) {
      printf("*** fail _test_lily-2b\n");
      exit(1);
    }
  }

  //  3: small values should work
  {
    u3_noun cod = u3dc("scot", c3__ud, 42);
    if ( (c3n == u3v_lily(c3__ud, cod, &lit_l)) ||
         (42 != lit_l) ) {
      printf("*** fail _test_lily-3\n");
      exit(1);
    }
  }

  //  4: zero should work
  {
    u3_noun cod = u3dc("scot", c3__ud, 0);
    if ( (c3n == u3v_lily(c3__ud, cod, &lit_l)) ||
         (0 != lit_l) ) {
      printf("*** fail _test_lily-4\n");
      exit(1);
    }
  }
}

/* _test_etch_one(): the log's entry for [eve]: the mug's four bytes,
**   low first, then u3s_jam_xeno()'s, and u3_disk_sift() reads it back.
**   neither looks at the log, so there is none.
*/
static void
_test_etch_one(const c3_c* cap_c, u3_noun eve, c3_h mug_h)
{
  c3_d    jam_d;
  c3_y*   jam_y;
  c3_y*   dat_y;
  size_t  len_i;
  c3_h    out_h;
  u3_noun   job;

  u3s_jam_xeno(eve, &jam_d, &jam_y);
  len_i = u3_disk_etch(0, eve, mug_h, &dat_y);

  if (  (len_i != (4 + jam_d))
     || (dat_y[0] != (mug_h & 0xff))
     || (dat_y[1] != ((mug_h >> 8) & 0xff))
     || (dat_y[2] != ((mug_h >> 16) & 0xff))
     || (dat_y[3] != ((mug_h >> 24) & 0xff))
     || memcmp(dat_y + 4, jam_y, jam_d) )
  {
    printf("*** fail _test_etch %s: bytes\n", cap_c);
    exit(1);
  }

  if (  (c3n == u3_disk_sift(0, len_i, dat_y, &out_h, &job))
     || (out_h != mug_h)
     || (c3n == u3r_sing(eve, job)) )
  {
    printf("*** fail _test_etch %s: sift\n", cap_c);
    exit(1);
  }

  u3z(job);
  c3_free(dat_y);
  c3_free(jam_y);
  u3z(eve);
}

/* _test_etch(): log entries: small, and past the buffer's first size,
**   with backreferences.
*/
static void
_test_etch()
{
  u3_noun lis = u3_nul;
  c3_w    i_w;

  for ( i_w = 0; i_w < 3000; i_w++ ) {
    lis = u3nc(u3nc(i_w, u3i_string("abcdefghijklmnopqrstuvwxyz")), lis);
  }

  _test_etch_one("zero", 0, 0);
  _test_etch_one("cell", u3nc(1, 2), 0x7fffffff);
  _test_etch_one("list", u3nc(u3k(lis), lis), 0x12345678);
}

/* main(): run all test cases.
*/
int
main(int argc, char* argv[])
{
  _setup();

  _test_lily();
  _test_etch();

  fprintf(stderr, "test boot: ok\n");
  return 0;
}
