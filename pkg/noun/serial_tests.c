/// @file

#include "noun.h"
#include "ur/ur.h"

/* _setup(): prepare for tests.
*/
static void
_setup(void)
{
  u3m_boot_lite(1 << 24);
}

#ifndef U3_MEMORY_DEBUG
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

/* _test_meld_atoms(): atoms of one word and more come back from the
**                     off-loom arena whole, at either word size.
*/
static c3_i
_test_meld_atoms(void)
{
  static const c3_w len_w[] = { 4, 5, 8, 9, 12, 16, 17, 24, 40, 100 };
  c3_y   byt_y[100], out_y[100];
  c3_i   ret_i = 1;
  c3_w   i_w, num_w = sizeof(len_w) / sizeof(len_w[0]);
  u3_noun      roc = u3A->roc;
  u3_noun      lis;

  for ( i_w = 0; i_w < 100; i_w++ ) {
    byt_y[i_w] = (c3_y)(i_w + 1);
  }

  lis = u3_nul;
  for ( i_w = 0; i_w < num_w; i_w++ ) {
    lis = u3nc(u3i_bytes(len_w[i_w], byt_y), lis);
  }

  //  the walk starts from the kernel
  //
  u3A->roc = lis;
  u3u_meld();
  lis = u3A->roc;

  {
    u3_noun t = lis;

    for ( i_w = num_w; i_w--; t = u3t(t) ) {
      u3_atom a = u3h(t);

      memset(out_y, 0, sizeof(out_y));
      u3r_bytes(0, sizeof(out_y), out_y, a);

      if (  (len_w[i_w] != u3r_met(3, a))
         || (0 != memcmp(out_y, byt_y, len_w[i_w])) )
      {
        fprintf(stderr, "meld atoms: %u bytes came back as %u\r\n",
                        (unsigned)len_w[i_w], (unsigned)u3r_met(3, a));
        ret_i = 0;
      }
    }
  }

  u3z(lis);
  u3A->roc = roc;

  return ret_i;
}

#pragma GCC diagnostic pop
#endif

static void
_byte_print(c3_d        out_d,
            c3_y*       out_y,
            c3_w        len_w,
            const c3_y* byt_y)
{
  c3_d i_d;

  fprintf(stderr, "  actual: { ");
  for ( i_d = 0; i_d < out_d; i_d++ ) {
    fprintf(stderr, "0x%x, ", out_y[i_d]);
  }
  fprintf(stderr, "}\r\n");
  fprintf(stderr, "  expect: { ");
  for ( i_d = 0; i_d < len_w; i_d++ ) {
    fprintf(stderr, "0x%x, ", byt_y[i_d]);
  }
  fprintf(stderr, "}\r\n");
}

static c3_i
_test_jam_spec(const c3_c* cap_c,
               u3_noun       ref,
               c3_w        len_w,
               const c3_y* byt_y)
{
  c3_i  ret_i = 1;
  c3_d  out_d;
  c3_y* out_y;

  {
    u3s_jam_xeno(ref, &out_d, &out_y);

    if ( 0 != memcmp(out_y, byt_y, len_w) ) {
      fprintf(stderr, "\033[31mjam xeno %s fail\033[0m\r\n", cap_c);
      _byte_print(out_d, out_y, len_w, byt_y);
      ret_i = 0;
    }

    free(out_y);
  }

  {
    u3i_slab sab_u;
    c3_w     bit_w = u3s_jam_fib(&sab_u, ref);

    out_d = ((c3_d)bit_w + 0x7) >> 3;
    //  XX assumes little-endian
    //
    out_y = sab_u.buf_y;

    if ( 0 != memcmp(out_y, byt_y, len_w) ) {
      fprintf(stderr, "\033[31mjam fib %s fail\033[0m\r\n", cap_c);
      _byte_print(out_d, out_y, len_w, byt_y);
      ret_i = 0;
    }

    u3i_slab_free(&sab_u);
  }

  return ret_i;
}

#if defined(__unix__) || (defined(__APPLE__) && defined(__MACH__))
#include <unistd.h>

/* _test_cue_font(): cue from a file, through a descriptor font
**                   that knows its length and has a small window.
*/
static c3_i
_test_cue_font(const c3_c* cap_c,
               u3_noun       ref,
               c3_w        len_w,
               const c3_y* byt_y)
{
  c3_i         ret_i = 1;
  FILE*        fil_u = tmpfile();
  u3_cue_xeno* sil_u = u3s_cue_xeno_init();
  c3_y         buf_y[64];
  ur_font_t    fon_u;
  u3_weak        out;
  c3_i         fid_i;

  if ( !fil_u ) {
    fprintf(stderr, "cue %s: tmpfile failed; skipping\r\n", cap_c);
    u3s_cue_xeno_done(sil_u);
    return 1;
  }

  fid_i = fileno(fil_u);

  if ( (ssize_t)len_w != pwrite(fid_i, byt_y, len_w, 0) ) {
    fprintf(stderr, "\033[31mcue %s fail 5\033[0m\r\n", cap_c);
    ret_i = 0;
  }

  ur_font_fd_len(&fon_u, fid_i, buf_y, sizeof(buf_y), len_w);

  if ( u3_none == (out = u3s_cue_xeno_font(sil_u, &fon_u)) ) {
    fprintf(stderr, "\033[31mcue %s fail 6\033[0m\r\n", cap_c);
    ret_i = 0;
  }
  else if ( (c3n == u3r_sing(ref, out)) || fon_u.error ) {
    fprintf(stderr, "\033[31mcue %s fail 7\033[0m\r\n", cap_c);
    u3m_p("ref", ref);
    u3m_p("out", out);
    ret_i = 0;
  }

  if ( u3_none != out ) {
    u3z(out);
  }

  //  a file that ends before the font was told it would:
  //  the cue fails, and the font says why. the handle is used again
  //
  if ( len_w > 1 ) {
    if (  (0 != lseek(fid_i, 0, SEEK_SET))
       || (0 != ftruncate(fid_i, len_w - 1)) )
    {
      fprintf(stderr, "\033[31mcue %s fail 9\033[0m\r\n", cap_c);
      ret_i = 0;
    }

    ur_font_fd_len(&fon_u, fid_i, buf_y, sizeof(buf_y), len_w);

    if (  (u3_none != (out = u3s_cue_xeno_font(sil_u, &fon_u)))
       || (EIO != fon_u.error) )
    {
      fprintf(stderr, "\033[31mcue %s fail 8\033[0m\r\n", cap_c);
      ret_i = 0;

      if ( u3_none != out ) {
        u3z(out);
      }
    }
  }

  u3s_cue_xeno_done(sil_u);
  fclose(fil_u);

  return ret_i;
}
#else
static c3_i
_test_cue_font(const c3_c* cap_c,
               u3_noun       ref,
               c3_w        len_w,
               const c3_y* byt_y)
{
  return 1;
}
#endif

static c3_i
_test_cue_spec(const c3_c* cap_c,
               u3_noun       ref,
               c3_w        len_w,
               const c3_y* byt_y)
{
  c3_i ret_i = 1;

  {
    u3_noun pro = u3m_soft(0, u3s_cue_atom, u3i_bytes(len_w, byt_y));
    u3_noun tag, out;

    u3x_cell(pro, &tag, &out);

    if ( u3_blip != tag ) {
      fprintf(stderr, "\033[31mcue %s fail 1\033[0m\r\n", cap_c);
      ret_i = 0;
    }
    else if ( c3n == u3r_sing(ref, out) ) {
      fprintf(stderr, "\033[31mcue %s fail 2\033[0m\r\n", cap_c);
      u3m_p("ref", ref);
      u3m_p("out", out);
      ret_i = 0;
    }

    u3z(pro);
  }

  {
    u3_noun out;

    if ( u3_none == (out = u3s_cue_xeno(len_w, byt_y)) ) {
      fprintf(stderr, "\033[31mcue %s fail 3\033[0m\r\n", cap_c);
      ret_i = 0;
    }
    else if ( c3n == u3r_sing(ref, out) ) {
      fprintf(stderr, "\033[31mcue %s fail 4\033[0m\r\n", cap_c);
      u3m_p("ref", ref);
      u3m_p("out", out);
      ret_i = 0;
    }

    u3z(out);
  }

  ret_i &= _test_cue_font(cap_c, ref, len_w, byt_y);

  return ret_i;
}

/* _test_cue_short(): an atom that says it is longer than what is left
**                    of the stream is the atom of the bits that are there.
*/
static c3_i
_test_cue_short(void)
{
  //  an atom of 2^31 bits (more than the loom here holds),
  //  of which 24 follow
  //
  c3_y byt_y[12] = { 0x0, 0x0, 0x0, 0x0, 0x2, 0x0, 0x0, 0x0,
                     0xfe, 0xff, 0xff, 0x1 };

  return _test_cue_spec("short", 0xffffff, sizeof(byt_y), byt_y);
}

/* _test_cue_xeno_fail(): a jam that fails with cells open is no noun,
**                        from the first read on.
*/
static c3_i
_test_cue_xeno_fail(void)
{
  //  a cell and the end; five cells and the end; two cells and an
  //  atom's length cut off; a cell whose head refers to the cell;
  //  a cell of 0 and a reference to the cell
  //
  static const struct {
    c3_w len_w;
    c3_y byt_y[2];
  } cas_u[] = {
    { 1, { 0x01 } },
    { 2, { 0x55, 0x01 } },
    { 1, { 0x05 } },
    { 1, { 0x1d } },
    { 1, { 0x79 } },
  };
  u3_cue_xeno* sil_u = u3s_cue_xeno_init();
  c3_i         ret_i = 1;
  c3_w           i_w;

  for ( i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    u3_weak out;

    if ( u3_none != (out = u3s_cue_xeno(cas_u[i_w].len_w, cas_u[i_w].byt_y)) ) {
      fprintf(stderr, "cue xeno fail %u: a noun\r\n", (unsigned)i_w);
      u3z(out);
      ret_i = 0;
    }

    if ( u3_none != (out = u3s_cue_xeno_with(sil_u, cas_u[i_w].len_w,
                                                    cas_u[i_w].byt_y)) )
    {
      fprintf(stderr, "cue xeno fail %u: a noun (handle)\r\n", (unsigned)i_w);
      u3z(out);
      ret_i = 0;
    }
  }

  u3s_cue_xeno_done(sil_u);

  return ret_i;
}

/* _test_cue_widths(): atoms of every width up to a few words,
**                     through both cues.
*/
static c3_i
_test_cue_widths(void)
{
  c3_i ret_i = 1;
  c3_w len_w;

  for ( len_w = 1; len_w <= 200; len_w++ ) {
    //  [2^(len-1) (2^len - 1) len]
    //
    u3_atom   a = u3qc_bex(len_w - 1);
    u3_atom   c = u3qc_bex(len_w);
    u3_atom   b = u3qa_dec(c);
    u3_noun ref = u3nt(a, b, len_w);
    u3_atom jam = u3qe_jam(ref);
    c3_w  byt_w = u3r_met(3, jam);
    c3_y* byt_y = c3_malloc(byt_w);
    c3_c  cap_c[32];

    u3r_bytes(0, byt_w, byt_y, jam);
    snprintf(cap_c, sizeof(cap_c), "width %u", (unsigned)len_w);

    ret_i &= _test_cue_spec(cap_c, ref, byt_w, byt_y);

    c3_free(byt_y);
    u3z(jam);
    u3z(ref);
    u3z(c);
  }

  return ret_i;
}

static c3_i
_test_jam_roundtrip(void)
{
  c3_i ret_i = 1;

#     define TEST_CASE(a, b)                                        \
        const c3_c* cap_c = a;                                      \
        u3_noun       ref = b;                                      \
        ret_i &= _test_jam_spec(cap_c, ref, sizeof(res_y), res_y);  \
        ret_i &= _test_cue_spec(cap_c, ref, sizeof(res_y), res_y);  \
        u3z(ref);

//  {
//    c3_y res_y[1] = { 0x2 };
//    TEST_CASE("0", 0);
//  }
//
//  {
//    c3_y res_y[1] = { 0xc };
//    TEST_CASE("1", 1);
//  }
//
//  {
//    c3_y res_y[1] = { 0x48 };
//    TEST_CASE("2", 2);
//  }
//
//  {
//    c3_y res_y[6] = { 0xc0, 0x37, 0xb, 0x9b, 0xa3, 0x3 };
//    TEST_CASE("%fast", c3__fast);
//  }
//
//  {
//    c3_y res_y[6] = { 0xc0, 0x37, 0xab, 0x63, 0x63, 0x3 };
//    TEST_CASE("%full", c3__full);
//  }
//
//  {
//    c3_y res_y[1] = { 0x29 };
//    TEST_CASE("[0 0]", u3nc(0, 0));
//  }
//
//  {
//    c3_y res_y[2] = { 0x31, 0x3 };
//    TEST_CASE("[1 1]", u3nc(1, 1));
//  }
//
//  {
//    c3_y res_y[2] = { 0x31, 0x12 };
//    TEST_CASE("[1 2]", u3nc(1, 2));
//  }
//
//  {
//    c3_y res_y[2] = { 0x21, 0xd1 };
//    TEST_CASE("[2 3]", u3nc(2, 3));
//  }
//
//  {
//    c3_y res_y[11] = { 0x1, 0xdf, 0x2c, 0x6c, 0x8e, 0xe, 0x7c, 0xb3, 0x3a, 0x36, 0x36 };
//    TEST_CASE("[%fast %full]", u3nc(c3__fast, c3__full));
//  }
//
//  {
//    c3_y res_y[2] = { 0x71, 0xcc };
//    TEST_CASE("[1 1 1]", u3nc(1, u3nc(1, 1)));
//  }
//
//  {
//    c3_y res_y[3] = { 0x71, 0x48, 0x34 };
//    TEST_CASE("[1 2 3]", u3nt(1, 2, 3));
//  }

  {
    c3_y res_y[12] = { 0x1, 0xdf, 0x2c, 0x6c, 0x8e, 0x1e, 0xf0, 0xcd, 0xea, 0xd8, 0xd8, 0x93 };
    TEST_CASE("[%fast %full %fast]", u3nc(c3__fast, u3nc(c3__full, c3__fast)));
  }

  {
    c3_y res_y[3] = { 0xc5, 0x48, 0x34 };
    TEST_CASE("[[1 2] 3]", u3nc(u3nc(1, 2), 3));
  }

  {
    c3_y res_y[5] = { 0xc5, 0xc8, 0x26, 0x27, 0x1 };
    TEST_CASE("[[1 2] [1 2] 1 2]", u3nt(u3nc(1, 2), u3nc(1, 2), u3nc(1, 2)));
  }

  {
    c3_y res_y[6] = { 0xa5, 0x35, 0x19, 0xf3, 0x18, 0x5 };
    TEST_CASE("[[0 0] [[0 0] 1 1] 1 1]", u3nc(u3nc(0, 0), u3nc(u3nc(u3nc(0, 0), u3nc(1, 1)), u3nc(1, 1))));
  }

  {
    c3_y res_y[14] = { 0x15, 0x17, 0xb2, 0xd0, 0x85, 0x59, 0xb8, 0x61, 0x87, 0x5f, 0x10, 0x54, 0x55, 0x5 };
    TEST_CASE("deep", u3nc(u3nc(u3nc(1, u3nc(u3nc(2, u3nc(u3nc(3, u3nc(u3nc(4, u3nc(u3nt(5, 6, u3nc(7, u3nc(u3nc(8, 0), 0))), 0)), 0)), 0)), 0)), 0), 0));
  }

  {
    c3_y inp_y[33] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
    c3_y res_y[35] = { 0, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8 };
    TEST_CASE("wide", u3i_bytes(sizeof(inp_y), inp_y));
  }

  {
    c3_y inp_y[16] = { 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0xc, 0xa8, 0xab, 0x60, 0xef, 0x2d, 0xd, 0x0, 0x0, 0x80 };
    c3_y res_y[19] = { 0x0, 0x2, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x18, 0x50, 0x57, 0xc1, 0xde, 0x5b, 0x1a, 0x0, 0x0, 0x0, 0x1 };
    TEST_CASE("date", u3i_bytes(sizeof(inp_y), inp_y));
  }

  {
    u3_noun a = u3i_string("abcdefjhijklmnopqrstuvwxyz");
    c3_y res_y[32] = {
       0x1, 0xf8,  0xc, 0x13, 0x1b, 0x23, 0x2b, 0x33, 0x53, 0x43, 0x4b,
      0x53, 0x5b, 0x63, 0x6b, 0x73, 0x7b, 0x83, 0x8b, 0x93, 0x9b, 0xa3,
      0xab, 0xb3, 0xbb, 0xc3, 0xcb, 0xd3, 0x87,  0xc, 0x3d,  0x9
    };
    TEST_CASE("alpha", u3nq(u3k(a), 2, 3, a));
  }

  return ret_i;
}

/* main(): run all test cases.
*/
int
main(int argc, char* argv[])
{
  _setup();

#ifndef U3_MEMORY_DEBUG
  if ( !_test_meld_atoms() ) {
    fprintf(stderr, "test meld atoms: failed\r\n");
    exit(1);
  }
#endif

  if ( !_test_jam_roundtrip() ) {
    fprintf(stderr, "test jam: failed\r\n");
    exit(1);
  }

  if ( !_test_cue_widths() ) {
    fprintf(stderr, "test cue widths: failed\r\n");
    exit(1);
  }

  if ( !_test_cue_short() ) {
    fprintf(stderr, "test cue short: failed\r\n");
    exit(1);
  }

  if ( !_test_cue_xeno_fail() ) {
    fprintf(stderr, "test cue xeno fail: failed\r\n");
    exit(1);
  }

  //  GC, failing on a leak
  //
  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();

  fprintf(stderr, "test jam: ok\r\n");
  return 0;
}
