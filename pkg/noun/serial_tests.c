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
    c3_d     bit_d = u3s_jam(&sab_u, ref);

    out_d = (bit_d + 0x7) >> 3;
    //  XX assumes little-endian
    //
    out_y = sab_u.buf_y;

    if ( 0 != memcmp(out_y, byt_y, len_w) ) {
      fprintf(stderr, "\033[31mjam %s fail\033[0m\r\n", cap_c);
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

/* _test_slab_grow(): a slab keeps its allocation when it shrinks, to
**                    any length, and can then grow, be minted or freed.
*/
static c3_i
_test_slab_grow(void)
{
  c3_i     ret_i = 1;
  u3i_slab sab_u;
  c3_w       i_w;

#define _SLAB_FILL(len)                                 \
  u3i_slab_init(&sab_u, u3a_word_bits_log, (len));      \
  for ( i_w = 0; i_w < (len); i_w++ ) {                 \
    sab_u.buf_w[i_w] = 7 + i_w;                         \
  }

  //  an allocated slab, shrunk to one word and to none
  //
  {
    _SLAB_FILL(8);
    u3i_slab_grow(&sab_u, u3a_word_bits_log, 1);

    if ( 7 != u3i_slab_mint(&sab_u) ) {
      fprintf(stderr, "slab: shrink to 1, mint\r\n");
      ret_i = 0;
    }

    _SLAB_FILL(8);
    u3i_slab_grow(&sab_u, u3a_word_bits_log, 1);

    if ( 7 != u3i_slab_moot(&sab_u) ) {
      fprintf(stderr, "slab: shrink to 1, moot\r\n");
      ret_i = 0;
    }

    _SLAB_FILL(8);
    u3i_slab_grow(&sab_u, u3a_word_bits_log, 1);
    u3i_slab_free(&sab_u);

    _SLAB_FILL(8);
    u3i_slab_grow(&sab_u, u3a_word_bits_log, 0);

    if ( 0 != u3i_slab_mint(&sab_u) ) {
      fprintf(stderr, "slab: shrink to 0, mint\r\n");
      ret_i = 0;
    }

    _SLAB_FILL(8);
    u3i_slab_grow(&sab_u, u3a_word_bits_log, 0);
    u3i_slab_free(&sab_u);
  }

  //  shrunk, then grown: in its allocation, and past it.
  //  what was cut off comes back as zeros
  //
  {
    c3_w len_w[4] = { 0, 1, 2, 5 };
    c3_w   j_w, k_w;

    for ( j_w = 0; j_w < 4; j_w++ ) {
      for ( k_w = 6; k_w <= 24; k_w += 18 ) {
        _SLAB_FILL(8);
        u3i_slab_grow(&sab_u, u3a_word_bits_log, len_w[j_w]);
        u3i_slab_grow(&sab_u, u3a_word_bits_log, k_w);

        if ( k_w != sab_u.len_w ) {
          fprintf(stderr, "slab: regrow: length\r\n");
          ret_i = 0;
        }

        for ( i_w = 0; i_w < k_w; i_w++ ) {
          if ( sab_u.buf_w[i_w] != ((i_w < len_w[j_w]) ? (7 + i_w) : 0) ) {
            fprintf(stderr, "slab: regrow %" PRIc3_w " to %" PRIc3_w
                            ": word %" PRIc3_w "\r\n",
                            len_w[j_w], k_w, i_w);
            ret_i = 0;
            break;
          }
        }

        u3i_slab_free(&sab_u);
      }
    }
  }

  //  a slab on its static word: shrunk to none, and grown from there
  //
  {
    _SLAB_FILL(1);
    u3i_slab_grow(&sab_u, u3a_word_bits_log, 0);

    if ( 0 != u3i_slab_mint(&sab_u) ) {
      fprintf(stderr, "slab: static to 0, mint\r\n");
      ret_i = 0;
    }

    _SLAB_FILL(1);
    u3i_slab_grow(&sab_u, u3a_word_bits_log, 0);
    u3i_slab_free(&sab_u);

    _SLAB_FILL(1);
    u3i_slab_grow(&sab_u, u3a_word_bits_log, 0);
    u3i_slab_grow(&sab_u, u3a_word_bits_log, 3);

    if ( sab_u.buf_w[0] || sab_u.buf_w[1] || sab_u.buf_w[2] ) {
      fprintf(stderr, "slab: static to 0 to 3\r\n");
      ret_i = 0;
    }

    u3i_slab_free(&sab_u);

    _SLAB_FILL(1);
    u3i_slab_grow(&sab_u, u3a_word_bits_log, 3);

    if ( (7 != sab_u.buf_w[0]) || sab_u.buf_w[1] || sab_u.buf_w[2] ) {
      fprintf(stderr, "slab: static to 3\r\n");
      ret_i = 0;
    }

    u3i_slab_free(&sab_u);
  }

  //  grown bare: the words it had are kept, on its static word, in
  //  its allocation and past it
  //
  {
    c3_w len_w[3] = { 1, 8, 8 };
    c3_w cut_w[3] = { 1, 3, 8 };
    c3_w   j_w;

    for ( j_w = 0; j_w < 3; j_w++ ) {
      _SLAB_FILL(len_w[j_w]);
      u3i_slab_grow_bare(&sab_u, u3a_word_bits_log, cut_w[j_w]);
      u3i_slab_grow_bare(&sab_u, u3a_word_bits_log, 6);
      u3i_slab_grow_bare(&sab_u, u3a_word_bits_log, 40);

      if ( 40 != sab_u.len_w ) {
        fprintf(stderr, "slab: grow bare: length\r\n");
        ret_i = 0;
      }

      for ( i_w = 0; i_w < c3_min(cut_w[j_w], 6); i_w++ ) {
        if ( sab_u.buf_w[i_w] != (7 + i_w) ) {
          fprintf(stderr, "slab: grow bare %" PRIc3_w ": word %" PRIc3_w "\r\n",
                          j_w, i_w);
          ret_i = 0;
          break;
        }
      }

      //  all of it can be written
      //
      memset(sab_u.buf_w, 0xff, (c3_z)sab_u.len_w * u3a_word_bytes);
      u3i_slab_free(&sab_u);
    }
  }

#undef _SLAB_FILL

  return ret_i;
}

/* _test_slab_trim_road(): on this road, a slab of pages minted short
**                         gives back the pages past its atom; all of
**                         them, if a chunk holds the atom.
*/
static c3_i
_test_slab_trim_road(const c3_c* cap_c)
{
  c3_i  ret_i = 1;
  c3_w  pag_w = (c3_w)1 << u3a_page;
  //  words kept: over a page, and under half of one
  //
  c3_w  kep_w[2] = { pag_w + 3, 5 };
  c3_w  pgs_w[2] = { 2, 0 };
  c3_w    i_w, j_w;

  for ( i_w = 0; i_w < 2; i_w++ ) {
    u3i_slab sab_u;
    u3_atom    vat;
    c3_w*    vat_w;
    c3_w*    old_w;
    c3_w*    new_w;

    u3i_slab_init(&sab_u, u3a_word_bits_log, 64 * pag_w);
    old_w = (c3_w*)sab_u._._vat_u;

    for ( j_w = 0; j_w < kep_w[i_w]; j_w++ ) {
      sab_u.buf_w[j_w] = 7 + j_w;
    }

    vat   = u3i_slab_mint(&sab_u);
    vat_w = (c3_w*)u3a_to_ptr(vat);

    //  the next 32 pages fit in what was given back
    //
    new_w = u3a_walloc(32 * pag_w);

    if ( (vat_w == old_w) != !!pgs_w[i_w] ) {
      fprintf(stderr, "slab trim: %s: %" PRIc3_w ": the atom %s\r\n",
                      cap_c, kep_w[i_w], pgs_w[i_w] ? "moved" : "kept a page");
      ret_i = 0;
    }

    if (  (new_w < old_w)
       || ((new_w - old_w) >= (64 * (c3_z)pag_w)) )
    {
      fprintf(stderr, "slab trim: %s: %" PRIc3_w ": nothing given back\r\n",
                      cap_c, kep_w[i_w]);
      ret_i = 0;
    }
    else if ( (c3_z)(new_w - old_w) < (pgs_w[i_w] * (c3_z)pag_w) ) {
      fprintf(stderr, "slab trim: %s: %" PRIc3_w ": the atom's pages given back\r\n",
                      cap_c, kep_w[i_w]);
      ret_i = 0;
    }

    memset(new_w, 0xff, 32 * (c3_z)pag_w * sizeof(c3_w));

    if ( kep_w[i_w] != u3r_met(u3a_word_bits_log, vat) ) {
      fprintf(stderr, "slab trim: %s: length\r\n", cap_c);
      ret_i = 0;
    }

    for ( j_w = 0; j_w < kep_w[i_w]; j_w++ ) {
      if ( (7 + j_w) != u3r_word(j_w, vat) ) {
        fprintf(stderr, "slab trim: %s: word %" PRIc3_w "\r\n", cap_c, j_w);
        ret_i = 0;
        break;
      }
    }

    u3a_wfree(new_w);
    u3z(vat);
  }

  return ret_i;
}

/* _test_slab_trim_sand(): on this road, a slab that is sand, minted
**                         short, is left where it is.
*/
static c3_i
_test_slab_trim_sand(void)
{
  c3_i     ret_i = 1;
  u3i_slab sab_u;
  u3_atom    vat;
  c3_w       i_w;

  u3i_slab_init(&sab_u, u3a_word_bits_log, u3a_sand_big / 2);

  for ( i_w = 0; i_w < 3; i_w++ ) {
    sab_u.buf_w[i_w] = 7 + i_w;
  }

  if ( !u3a_in_sand(u3R, u3a_to_pug(u3a_outa(sab_u._._vat_u))) ) {
    fprintf(stderr, "slab trim: sand: the slab is not sand\r\n");
    ret_i = 0;
  }

  vat = u3i_slab_mint(&sab_u);

  if (  (3 != u3r_met(u3a_word_bits_log, vat))
     || (7 != u3r_word(0, vat))
     || (9 != u3r_word(2, vat)) )
  {
    fprintf(stderr, "slab trim: sand: words\r\n");
    ret_i = 0;
  }

  u3z(vat);

  //  a jam's slab has room past its bytes
  //
  {
    u3_noun som = u3nc(u3i_string("a jam of sand"), 0x7fffffff);
    u3_atom jam;

    u3s_jam(&sab_u, som);
    jam = u3i_slab_mint(&sab_u);

    {
      u3_noun pro = u3s_cue_atom(jam);

      if ( c3n == u3r_sing(pro, som) ) {
        fprintf(stderr, "slab trim: sand: jam\r\n");
        ret_i = 0;
      }
      u3z(pro);
    }

    u3z(jam);
    u3z(som);
  }

  return ret_i;
}

/* _test_slab_trim(): on the home road and an inner one, and on an
**                    inner one with a sand zone.
*/
static c3_i
_test_slab_trim(void)
{
  c3_w san_w = u3C.san_w;
  c3_h wag_h = u3C.wag_h;
  c3_i ret_i = _test_slab_trim_road("home");

  u3m_hate(0);
  ret_i &= _test_slab_trim_road("inner");
  u3m_love(0);

  u3C.san_w  = 64;
  u3C.wag_h &= ~(c3_h)(u3o_debug_ram | u3o_leak_crash);

  u3m_hate(0);
  ret_i &= _test_slab_trim_road("inner, with sand");
  ret_i &= _test_slab_trim_sand();
  u3m_love(0);

  u3C.san_w = san_w;
  u3C.wag_h = wag_h;

  return ret_i;
}

/* main(): run all test cases.
*/
int
main(int argc, char* argv[])
{
  _setup();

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

  if ( !_test_slab_grow() ) {
    fprintf(stderr, "test slab grow: failed\r\n");
    exit(1);
  }

  if ( !_test_slab_trim() ) {
    fprintf(stderr, "test slab trim: failed\r\n");
    exit(1);
  }

  //  GC, failing on a leak
  //
  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();

  fprintf(stderr, "test jam: ok\r\n");
  return 0;
}
