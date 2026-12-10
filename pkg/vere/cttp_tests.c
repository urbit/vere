/// @file

#include "./io/cttp.c"

/* _setup(): prepare for tests.
*/
static void
_setup(void)
{
  u3m_init(1 << 26);
  u3m_pave(c3y);
}

/* _bods(): split [len_d] bytes of [byt_y] into buffers of [siz_d].
*/
static u3_cres*
_bods(const c3_y* byt_y, c3_d len_d, c3_d siz_d)
{
  u3_cres* res_u = c3_calloc(sizeof(*res_u));

  while ( len_d ) {
    c3_d hun_d = c3_min(siz_d, len_d);

    _cttp_cres_fire_body(res_u, _cttp_bod_new(hun_d, (c3_c*)byt_y));
    byt_y += hun_d;
    len_d -= hun_d;
  }

  return res_u;
}

/* _test_octs_one(): a body in pieces is the atom of its bytes.
*/
static c3_i
_test_octs_one(const c3_y* byt_y, c3_d len_d, c3_d siz_d)
{
  u3_cres* res_u = _bods(byt_y, len_d, siz_d);
  u3_noun    oct = _cttp_bods_to_octs(res_u->bod_u, res_u->len_d);
  u3_noun    cos = u3i_bytes(len_d, byt_y);
  c3_i     ret_i = 1;

  if ( res_u->len_d != len_d ) {
    fprintf(stderr, "cttp: octs: queued %" PRIc3_d " of %" PRIc3_d "\r\n",
                    res_u->len_d, len_d);
    ret_i = 0;
  }

  if (  (c3n == u3du(oct))
     || (c3n == u3r_sing(u3h(oct), u3i_chub(len_d)))
     || (c3n == u3r_sing(u3t(oct), cos)) )
  {
    fprintf(stderr, "cttp: octs: wrong for %" PRIc3_d " bytes in pieces"
                    " of %" PRIc3_d "\r\n", len_d, siz_d);
    ret_i = 0;
  }

  //  the conversion freed the buffers
  //
  res_u->bod_u = res_u->dob_u = 0;

  u3z(oct); u3z(cos);
  _cttp_cres_free(res_u);

  return ret_i;
}

/* _test_octs(): bodies of many sizes, in pieces of many sizes.
*/
static c3_i
_test_octs(void)
{
  static const c3_d len_d[] = { 1, 3, 4, 7, 8, 9, 15, 16, 17, 255, 4096,
                                65537, 1000003 };
  static const c3_d siz_d[] = { 1, 5, 8, 4096, 65536, 2000000 };
  c3_y* byt_y = c3_malloc(1000003);
  c3_i  ret_i = 1;

  for ( c3_d i_d = 0; i_d < 1000003; i_d++ ) {
    byt_y[i_d] = (c3_y)(1 + (i_d % 251));
  }

  for ( c3_w i_w = 0; i_w < (sizeof(len_d) / sizeof(*len_d)); i_w++ ) {
    for ( c3_w j_w = 0; j_w < (sizeof(siz_d) / sizeof(*siz_d)); j_w++ ) {
      //  one-byte pieces of a megabyte are slow and prove nothing more
      //
      if ( (1 == siz_d[j_w]) && (65537 < len_d[i_w]) ) continue;

      ret_i &= _test_octs_one(byt_y, len_d[i_w], siz_d[j_w]);
    }
  }

  //  trailing zeros are in the length and not in the atom
  //
  memset(byt_y + 100, 0, 5000);
  ret_i &= _test_octs_one(byt_y, 5100, 7);
  ret_i &= _test_octs_one(byt_y, 104, 4096);

  memset(byt_y, 0, 4096);
  ret_i &= _test_octs_one(byt_y, 1, 1);
  ret_i &= _test_octs_one(byt_y, 4096, 100);

  c3_free(byt_y);
  return ret_i;
}

/* _test_max(): the limit follows the frame cap and the build.
*/
static c3_i
_test_max(void)
{
  c3_i ret_i = 1;
  c3_d max_d = _cttp_body_max();

#ifdef VERE64
  if ( (0xffffffffULL - _CTTP_ROOM) != max_d ) {
    fprintf(stderr, "cttp: max: 64-bit limit is %" PRIc3_d "\r\n", max_d);
    ret_i = 0;
  }
#else
  //  the largest atom u3r_met(0, ...) will measure
  //
  if ( 0x1ffffff8ULL != max_d ) {
    fprintf(stderr, "cttp: max: 32-bit limit is %" PRIc3_d "\r\n", max_d);
    ret_i = 0;
  }
#endif

  if (  (c3n == _cttp_body_fits(0, max_d))
     || (c3n == _cttp_body_fits(max_d, 0))
     || (c3n == _cttp_body_fits(max_d - 1, 1))
     || (c3y == _cttp_body_fits(0, max_d + 1))
     || (c3y == _cttp_body_fits(max_d, 1))
     || (c3y == _cttp_body_fits(max_d + 1, 0))
     || (c3y == _cttp_body_fits(1, c3_d_max))
     || (c3y == _cttp_body_fits(c3_d_max, c3_d_max)) )
  {
    fprintf(stderr, "cttp: max: edges wrong\r\n");
    ret_i = 0;
  }

  //  a lower frame cap lowers the limit
  //
  u3_newt_max_set(3ULL << 20);

  if (  ((2ULL << 20) != _cttp_body_max())
     || (c3n == _cttp_body_fits(1ULL << 20, 1ULL << 20))
     || (c3y == _cttp_body_fits(1ULL << 20, (1ULL << 20) + 1)) )
  {
    fprintf(stderr, "cttp: max: lowered cap wrong\r\n");
    ret_i = 0;
  }

  u3_newt_max_set(1000);

  if (  (0 != _cttp_body_max())
     || (c3n == _cttp_body_fits(0, 0))
     || (c3y == _cttp_body_fits(0, 1)) )
  {
    fprintf(stderr, "cttp: max: tiny cap wrong\r\n");
    ret_i = 0;
  }

  u3_newt_max_set(0);

  return ret_i;
}

/* _big(): an atom of [len_d] bytes.
*/
static u3_atom
_big(c3_d len_d)
{
  u3i_slab sab_u;

  u3i_slab_bare(&sab_u, 3, len_d);
  memset(sab_u.buf_y, 0xff, len_d);
  return u3i_slab_moot(&sab_u);
}

/* _most(): the most bytes that fit, to a page, of at most [len_d].
*/
static c3_d
_most(c3_d len_d)
{
  while ( len_d && (c3n == _cttp_loom_fits(len_d)) ) {
    len_d -= c3_min(len_d, 4096);
  }
  return len_d;
}

/* _test_loom(): what fits is allocated without a bail (a bail here
**               kills the test, as it would the king), and what the
**               loom can't hold doesn't fit.
*/
static c3_i
_test_loom(void)
{
  c3_i ret_i = 1;
  c3_d ful_d = (c3_d)u3a_full(u3R) * u3a_word_bytes;

  if (  (c3y == _cttp_loom_fits(ful_d))
     || (c3y == _cttp_loom_fits(0xffffffffULL))
     || (c3n == _cttp_loom_fits(0))
     || (c3n == _cttp_loom_fits(100)) )
  {
    fprintf(stderr, "cttp: loom: edges wrong\r\n");
    ret_i = 0;
  }

  //  open space: the most that fits is most of the loom, and allocates
  //
  {
    c3_d    len_d = _most(ful_d);
    u3_atom   big;

    if ( len_d < ((ful_d / 8) * 7) ) {
      fprintf(stderr, "cttp: loom: only %" PRIc3_d " of %" PRIc3_d
                      " fit\r\n", len_d, ful_d);
      ret_i = 0;
    }

    big = _big(len_d);

    if ( c3y == _cttp_loom_fits(len_d / 8) ) {
      fprintf(stderr, "cttp: loom: fits in a full loom\r\n");
      ret_i = 0;
    }

    u3z(big);

    if ( c3n == _cttp_loom_fits(len_d / 2) ) {
      fprintf(stderr, "cttp: loom: doesn't fit in an emptied loom\r\n");
      ret_i = 0;
    }
  }

  //  free pages: with the open space used up, an atom fits where one
  //  of its size was freed, and nothing larger does
  //
  {
    c3_d    len_d = ful_d / 3;
    u3_atom   one = _big(len_d);
    u3_atom   two = _big(1 << 16);
    u3_atom   tre = _big(_most(ful_d));

    if ( c3y == _cttp_loom_fits(len_d) ) {
      fprintf(stderr, "cttp: loom: fits with no room\r\n");
      ret_i = 0;
    }

    u3z(one);

    if (  (c3n == _cttp_loom_fits(len_d))
       || (c3y == _cttp_loom_fits(len_d + (1 << 16))) )
    {
      fprintf(stderr, "cttp: loom: free pages wrong\r\n");
      ret_i = 0;
    }
    else {
      one = _big(len_d);
      u3z(one);
    }

    u3z(two); u3z(tre);
  }

  return ret_i;
}

/* main(): run all test cases.
*/
int
main(int argc, char* argv[])
{
  c3_i ret_i = 1;

  _setup();

  ret_i &= _test_max();
  ret_i &= _test_octs();
  ret_i &= _test_loom();

  if ( !ret_i ) {
    fprintf(stderr, "test cttp: failed\r\n");
    return 1;
  }

  fprintf(stderr, "test cttp: ok\r\n");
  return 0;
}
