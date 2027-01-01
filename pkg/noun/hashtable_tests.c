/// @file

#include "noun.h"
#define TEST_SIZE 100000

// defined in noun/hashtable.c
c3_h _ch_skip_slot(c3_h mug_h, c3_h lef_h);

/* _setup(): prepare for tests.
*/
static void
_setup(void)
{
  u3m_init(1 << 28);
  u3m_pave(c3y);
}

/* _test_put_del(): 
*/
static c3_i
_test_put_del()
{
  u3p(u3h_root) har_p = u3h_new();
  c3_i ret_i = 1;

  c3_w i_w;
  for ( i_w = 0; i_w < TEST_SIZE; i_w++ ) {
    u3_noun key = u3i_word(i_w);
    u3_noun val = u3nc(u3_nul, u3k(key));
    u3h_put(har_p, key, val);
    u3z(key);
  }
  // fprintf(stderr, "inserted\r\n");

  for ( i_w = 0; i_w < TEST_SIZE; i_w++ ) {
    u3_noun key = u3i_word(i_w);
    u3_weak val = u3h_get(har_p, key);
    if ( val == u3_none ) {
      fprintf(stderr, "failed insert\r\n");
      ret_i = 0;
    }
    u3z(key);
    u3z(val);
  }
  // fprintf(stderr, "presence\r\n");
  c3_w del_w[4] = {30, 82, 4921, 535};

  for ( i_w = 0; i_w < 4; i_w++ ) {
    u3_noun key = u3i_word(del_w[i_w]);
    u3h_del(har_p, key);
    u3z(key);
  }
  // fprintf(stderr, "deleted\r\n");

  for ( i_w = 0; i_w < 4; i_w++ ) {
    u3_noun key = u3i_word(del_w[i_w]);
    u3_weak val = u3h_get(har_p, key);
    if ( u3_none != val ) {
      fprintf(stderr, "failed delete\r\n");
      ret_i = 0;
      break;
    }
  }
  // fprintf(stderr, "presence two\r\n");
  u3h_free(har_p);
  // fprintf(stderr, "freed\r\n");

  return ret_i;
}

/* _test_bit_manipulation():
*/
static c3_i
_test_bit_manipulation()
{
  c3_i ret_i = 1;

  if ( sizeof(u3_noun) != sizeof(u3h_slot) ) {
    fprintf(stderr, "bit manipulation: wrong size\r\n");
    ret_i = 0;
  }

  u3h_slot a = 0;

  if (u3h_slot_is_null(a) != c3y) {
    fprintf(stderr, "bit manipulation: nullity\r\n");
    ret_i = 0;
  }

  a = u3h_noun_be_warm(a);
  if (u3h_slot_is_warm(a) != c3y) {
    fprintf(stderr, "bit manipulation: warmth\r\n");
    ret_i = 0;
  }

  if (u3h_slot_is_null(a) != c3n) {
    fprintf(stderr, "bit manipulation: nullity 2\r\n");
    ret_i = 0;
  }

  a = u3h_noun_be_cold(a);
  if (u3h_slot_is_warm(a) != c3n) {
    fprintf(stderr, "bit manipulation: coldness\r\n");
    ret_i = 0;
  }

  return ret_i;
}

/* _test_no_cache(): test a hashtable without caching.
*/
static c3_i
_test_no_cache(void)
{
  c3_i ret_i = 1;
  c3_w max_w = 1000;
  c3_w   i_w;

  u3p(u3h_root) har_p = u3h_new();

  for ( i_w = 0; i_w < max_w; i_w++ ) {
    u3h_put(har_p, i_w, i_w + max_w);
  }

  for ( i_w = 0; i_w < max_w; i_w++ ) {
    if ( (i_w + max_w) != u3h_get(har_p, i_w) ) {
      fprintf(stderr, "bit test_no_cache: get failed\r\n");
      ret_i = 0;
    }
  }

  u3h_free(har_p);
  return ret_i;
}

/* _test_skip_slot():
*/
static c3_i
_test_skip_slot(void)
{
  c3_i ret_i = 1;

  //  root table
  {
    c3_h mug_h = 0x17 << 25;
    c3_h res_h = _ch_skip_slot(mug_h, 25);

    if ( (0x18 << 25) != res_h ) {
      fprintf(stderr, "bit skip_slot (a): failed\r\n");
      ret_i = 0;
    }
  }

  {
    c3_h mug_h = 63 << 25; //  6 bits, all ones
    c3_h res_h = _ch_skip_slot(mug_h, 25);

    if ( 0 != res_h ) {
      fprintf(stderr, "bit skip_slot (b): failed\r\n");
      ret_i = 0;
    }
  }

  //  child nodes
  {
    c3_h mug_h = 17 << 20;
    c3_h res_h = _ch_skip_slot(mug_h, 20);

    if ( (18 << 20) != res_h ) {
      fprintf(stderr, "bit skip_slot (c): failed\r\n");
      ret_i = 0;
    }
  }

  {
    c3_h mug_h = 31 << 20; //  5 bits, all ones
    c3_h res_h = _ch_skip_slot(mug_h, 20);
    u3_assert((1 << 25) == res_h);

    if ( (1 << 25) != res_h ) {
      fprintf(stderr, "bit skip_slot (d): failed\r\n");
      ret_i = 0;
    }
  }

  return ret_i;
}

/* _test_cache_trimming(): ensure a caching hashtable removes stale items.
*/
static c3_i
_test_cache_trimming(void)
{
  c3_i ret_i = 1;
  c3_w max_w = 2000000; // big number
  //c3_w max_w = 348000; // caused a leak before
  c3_w i_w, fil_w = max_w / 10;

  u3p(u3h_root) har_p = u3h_new_cache(fil_w);
  u3h_root*     har_u = u3to(u3h_root, har_p);

  for ( i_w = 0; i_w < max_w; i_w++ ) {
    u3_noun cel = u3nc(i_w, i_w);
    u3h_put(har_p, cel, cel);
  }

  {
    // last thing we put in is still there
    c3_w  las_w = max_w - 1;
    u3_noun key = u3nc(las_w, las_w);
    u3_noun val = u3h_get(har_p, key);
    u3z(key);

    if ( las_w != u3t(val) ) {
      fprintf(stderr, "cache_trimming (a): fail\r\n");
      ret_i = 0;
    }

    if ( fil_w != har_u->use_w ) {
      fprintf(stderr, "cache_trimming (b): fail %"PRIc3_w" != %"PRIc3_w"\r\n",
              fil_w, har_u->use_w );
      ret_i = 0;
    }

    u3z(val);
  }

  u3h_free(har_p);
  return ret_i;
}

/* _test_cache_replace_value():
*/
static c3_i
_test_cache_replace_value(void)
{
  c3_i ret_i = 1;
  c3_w max_w = 100;
  c3_w   i_w;

  u3p(u3h_root) har_p = u3h_new_cache(max_w);
  u3h_root*     har_u = u3to(u3h_root, har_p);

  for ( i_w = 0; i_w < max_w; i_w++ ) {
    u3h_put(har_p, i_w, i_w + max_w);
  }

  for ( i_w = 0; i_w < max_w; i_w++ ) {
    u3h_put(har_p, i_w, i_w + max_w + 1);
  }

  if ( (2 * max_w) != u3h_get(har_p, max_w - 1) ) {
    fprintf(stderr, "cache_replace (a): fail\r\n");
    ret_i = 0;
  }
  if ( max_w != har_u->use_w ) {
    fprintf(stderr, "cache_replace (b): fail\r\n");
    fprintf(stderr, "cache_replace (b): fail %"PRIc3_w" %"PRIc3_w"\r\n",
            max_w, har_u->use_w );
    ret_i = 0;
  }

  u3h_free(har_p);
  return ret_i;
}

//  The first trim cools all three entries and evicts 8, whose mug
//  sorts first. A hit on the next candidate should spare it on the
//  second trim, even when it lives in a child node or bucket.
//
static c3_i
_test_warm_hit(u3_noun hit, u3_noun other)
{
  u3p(u3h_root) har_p = u3h_new_cache(3);
  c3_i ret_i = 1;

  u3h_put(har_p, 8, 0);
  u3h_put(har_p, hit, 1);
  u3h_put(har_p, other, 2);
  u3h_trim_to(har_p, 2);

  if ( (u3_none != u3h_git(har_p, 8)) || (1 != u3h_git(har_p, hit)) ) {
    ret_i = 0;
  }
  u3h_trim_to(har_p, 1);
  if ( (1 != u3h_git(har_p, hit)) || (u3_none != u3h_git(har_p, other)) ) {
    fprintf(stderr, "cache: hit on %" PRIc3_w " did not prevent eviction\r\n", hit);
    ret_i = 0;
  }

  u3h_free(har_p);
  return ret_i;
}

static c3_i
_test_hashtable(void)
{
  c3_i ret_i = 1;

  ret_i &= _test_bit_manipulation();
  ret_i &= _test_no_cache();
  ret_i &= _test_skip_slot();
  ret_i &= _test_cache_trimming();
  ret_i &= _test_warm_hit(5, 1);           //  distinct root slots
  ret_i &= _test_warm_hit(1, 2);           //  shared root slot
  ret_i &= _test_warm_hit(28731, 188973);  //  same mug (163400342)
  ret_i &= _test_cache_replace_value();
  ret_i &= _test_put_del();

  return ret_i;
}

/* main(): run all test cases.
*/
int
main(int argc, char* argv[])
{
  _setup();

  if ( !_test_hashtable() ) {
    fprintf(stderr, "test_hashtable: failed\r\n");
    exit(1);
  }

  //  GC, failing on a leak
  //
  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();

  fprintf(stderr, "test_hashtable: ok\r\n");

  return 0;
}
