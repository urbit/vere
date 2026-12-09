/// @file

#include "noun.h"
#include "crib.h"
#include "events.h"
#include "ur/ur.h"

#include <time.h>

/* _setup(): prepare for tests.
*/
static void
_setup(void)
{
  u3m_boot_lite(1 << 27);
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

/* _test_share(): [a] with its equal subnouns at one address. RETAIN.
*/
static u3_noun
_test_share(u3p(u3h_root) har_p, u3_noun a)
{
  u3_weak pro = u3h_git(har_p, a);

  if ( u3_none != pro ) {
    return u3k(pro);
  }

  pro = ( c3y == u3a_is_atom(a) )
      ? u3k(a)
      : u3nc(_test_share(har_p, u3h(a)), _test_share(har_p, u3t(a)));

  u3h_put(har_p, a, u3k(pro));
  return pro;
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

  //  u3s_ram_xeno() tells nouns apart by pointer: the noun as built
  //  cues back, and with its equal parts shared, it's +jam's bytes.
  //  (first: _test_share() unifies the noun's equal parts)
  //
  {
    u3_weak out;

    u3s_ram_xeno(ref, &out_d, &out_y);
    out = u3s_cue_xeno(out_d, out_y);

    if ( (u3_none == out) || (c3n == u3r_sing(ref, out)) ) {
      fprintf(stderr, "\033[31mram xeno %s: cue fail\033[0m\r\n", cap_c);
      ret_i = 0;
    }

    u3z(out);
    free(out_y);
  }

  {
    u3p(u3h_root) har_p = u3h_new();
    u3_noun         sar = _test_share(har_p, ref);

    u3h_free(har_p);
    u3s_ram_xeno(sar, &out_d, &out_y);

    if ( (out_d != len_w) || (0 != memcmp(out_y, byt_y, len_w)) ) {
      fprintf(stderr, "\033[31mram xeno %s fail\033[0m\r\n", cap_c);
      _byte_print(out_d, out_y, len_w, byt_y);
      ret_i = 0;
    }

    free(out_y);
    u3z(sar);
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
  c3_y         buf_y[64];
  ur_font_t    fon_u;
  u3_weak        out;
  c3_i         fid_i;

  if ( !fil_u ) {
    fprintf(stderr, "cue %s: tmpfile failed; skipping\r\n", cap_c);
    return 1;
  }

  fid_i = fileno(fil_u);

  if ( (ssize_t)len_w != pwrite(fid_i, byt_y, len_w, 0) ) {
    fprintf(stderr, "\033[31mcue %s fail 5\033[0m\r\n", cap_c);
    ret_i = 0;
  }

  ur_font_fd_len(&fon_u, fid_i, buf_y, sizeof(buf_y), len_w);

  if ( u3_none == (out = u3s_cue_xeno_font(&fon_u)) ) {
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
  //  the cue fails, and the font says why
  //
  if ( len_w > 1 ) {
    if (  (0 != lseek(fid_i, 0, SEEK_SET))
       || (0 != ftruncate(fid_i, len_w - 1)) )
    {
      fprintf(stderr, "\033[31mcue %s fail 9\033[0m\r\n", cap_c);
      ret_i = 0;
    }

    ur_font_fd_len(&fon_u, fid_i, buf_y, sizeof(buf_y), len_w);

    if (  (u3_none != (out = u3s_cue_xeno_font(&fon_u)))
       || (EIO != fon_u.error) )
    {
      fprintf(stderr, "\033[31mcue %s fail 8\033[0m\r\n", cap_c);
      ret_i = 0;

      if ( u3_none != out ) {
        u3z(out);
      }
    }
  }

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
  c3_i ret_i = 1;
  c3_w   i_w;

  for ( i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
    u3_weak out;

    if ( u3_none != (out = u3s_cue_xeno(cas_u[i_w].len_w, cas_u[i_w].byt_y)) ) {
      fprintf(stderr, "cue xeno fail %u: a noun\r\n", (unsigned)i_w);
      u3z(out);
      ret_i = 0;
    }
  }

  return ret_i;
}

/* _rank_atom(): an atom of [bit_w] bits, unlike any other of its size
**               that has another [tag_w].
*/
static u3_atom
_rank_atom(c3_w bit_w, c3_w tag_w)
{
  c3_w  byt_w = (bit_w + 7) >> 3;
  c3_y* byt_y = c3_malloc(byt_w);
  c3_w    i_w;
  u3_atom pro;

  for ( i_w = 0; i_w < byt_w; i_w++ ) {
    byt_y[i_w] = (c3_y)((i_w * 31) + tag_w + (tag_w >> 8));
  }
  byt_y[byt_w - 1] = (c3_y)(1 << ((bit_w - 1) & 7));

  pro = u3i_bytes(byt_w, byt_y);
  c3_free(byt_y);
  return pro;
}

/* _rank_jam(): the bytes of [ref]'s jam.
*/
static c3_y*
_rank_jam(u3_noun ref, c3_w* byt_w)
{
  u3_atom jam = u3qe_jam(ref);
  c3_y* byt_y;

  *byt_w = u3r_met(3, jam);
  byt_y  = c3_malloc(*byt_w);
  u3r_bytes(0, *byt_w, byt_y, jam);
  u3z(jam);
  return byt_y;
}

/* _test_cue_rank(): references back across the pages that no token
**                   begins in: one gap, many, and gaps wide enough to
**                   need two and three tiers above the pages
**                   (see cue_rank.h); and one handle over all of them.
*/
static c3_i
_test_cue_rank(void)
{
  //  atoms that cover 1, 2, 70 and 5,078 pages of 512 bits
  //
  static const c3_w bit_w[] = { 700, 1200, 36000, 2600000 };
  c3_i   ret_i = 1;
  c3_w   num_w = sizeof(bit_w) / sizeof(bit_w[0]);
  c3_w   i_w, wid_w, den_w, man_w;
  c3_y  *wid_y, *den_y, *man_y;
  u3_noun wid, den, man;

  //  wide: for each atom [x a x y a y], x and y cells of their own,
  //  so every reference is to a noun that began beside a gap; and
  //  the first cell again at the end, from before every gap
  //
  {
    u3_noun fir = u3nc(7, 8);

    wid = u3k(fir);
    for ( i_w = 0; i_w < num_w; i_w++ ) {
      u3_noun x = u3nc(i_w, 1000 + i_w);
      u3_noun y = u3nc(2000 + i_w, i_w);
      u3_atom a = _rank_atom(bit_w[i_w], i_w);

      wid = u3nc(u3k(x), u3nc(u3k(a), u3nc(x,
            u3nc(u3k(y), u3nc(a, u3nc(y, wid))))));
    }
    wid = u3nc(fir, wid);
  }

  //  many: 3,000 gaps of a page or two, a reference across each
  //
  man = u3_nul;
  for ( i_w = 0; i_w < 3000; i_w++ ) {
    u3_noun x = u3nc(i_w, 5000 + i_w);

    man = u3nc(u3k(x), u3nc(_rank_atom(1100 + (i_w % 500), i_w), u3nc(x, man)));
  }

  //  dense: no gap
  //
  den = u3_nul;
  for ( i_w = 0; i_w < 300; i_w++ ) {
    u3_noun x = u3nc(i_w, 9000 + i_w);

    den = u3nc(u3k(x), u3nc(x, den));
  }

  wid_y = _rank_jam(wid, &wid_w);
  man_y = _rank_jam(man, &man_w);
  den_y = _rank_jam(den, &den_w);

  ret_i &= _test_cue_spec("rank wide", wid, wid_w, wid_y);
  ret_i &= _test_cue_spec("rank many", man, man_w, man_y);
  ret_i &= _test_cue_spec("rank dense", den, den_w, den_y);

  //  in turn: the yards are put back after a cue with gaps, and
  //  after one that failed
  //
  {
    const struct { const c3_c* cap_c; u3_noun ref; c3_w len_w; c3_y* byt_y; }
      cas_u[] = {
        { "wide",  wid, wid_w, wid_y }, { "dense", den, den_w, den_y },
        { "many",  man, man_w, man_y }, { "cut",   u3_none, man_w / 2, man_y },
        { "wide",  wid, wid_w, wid_y }, { "many",  man, man_w, man_y },
        { "dense", den, den_w, den_y },
      };

    for ( i_w = 0; i_w < (sizeof(cas_u) / sizeof(cas_u[0])); i_w++ ) {
      u3_weak out = u3s_cue_xeno(cas_u[i_w].len_w, cas_u[i_w].byt_y);

      if ( u3_none == cas_u[i_w].ref ) {
        if ( u3_none != out ) {
          fprintf(stderr, "cue rank in turn %u (%s): a noun\r\n",
                          (unsigned)i_w, cas_u[i_w].cap_c);
          ret_i = 0;
        }
      }
      else if (  (u3_none == out)
              || (c3n == u3r_sing(cas_u[i_w].ref, out)) )
      {
        fprintf(stderr, "cue rank in turn %u (%s): not the noun\r\n",
                        (unsigned)i_w, cas_u[i_w].cap_c);
        ret_i = 0;
      }

      if ( u3a_Yard_res.use_i || u3a_Yard_wok.use_i ) {
        fprintf(stderr, "cue rank in turn %u (%s): yards in use\r\n",
                        (unsigned)i_w, cas_u[i_w].cap_c);
        ret_i = 0;
      }

      if ( u3_none != out ) {
        u3z(out);
      }
    }
  }

  c3_free(wid_y); c3_free(man_y); c3_free(den_y);
  u3z(wid); u3z(man); u3z(den);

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

/* _test_jam_deep(): a noun [n_w] cells deep, by its heads. its values
**   are distinct, and the walk keeps a tail for each. freeing it recurses
**   once a cell (u3a_lose()), and windows gives the tests a small stack:
**   keep [n_w] to a few dozen.
*/
static u3_noun
_test_jam_deep(c3_w n_w)
{
  u3_noun a = 0;
  c3_w  i_w;

  for ( i_w = 0; i_w < n_w; i_w++ ) {
    a = u3nc(a, i_w);
  }
  return a;
}

/* _test_jam_list(): a list of [n_w] distinct atoms: deep by its tails,
**   which nothing recurses on.
*/
static u3_noun
_test_jam_list(c3_w n_w)
{
  u3_noun a = u3_nul;

  while ( n_w-- ) {
    a = u3nc(n_w, a);
  }
  return a;
}

/* _test_jam_dag(): [x_n x_n] for x_0 = [1 2], [n_w] deep: 2^n_w leaves.
*/
static u3_noun
_test_jam_dag(c3_w n_w)
{
  u3_noun x = u3nc(1, 2);

  while ( n_w-- ) {
    x = u3nc(u3k(x), x);
  }
  return x;
}

/* _test_xeno_same(): u3s_jam_xeno() of [a] gives u3s_jam()'s bytes, and
**   leaves the yards as they were.
*/
static c3_i
_test_xeno_same(const c3_c* cap_c, u3_noun a)
{
  c3_d     out_d;
  c3_y*    out_y;
  c3_i     ret_i = 1;
  u3i_slab sab_u;
  c3_d     bit_d;

  u3s_jam_xeno(a, &out_d, &out_y);
  bit_d = u3s_jam(&sab_u, a);

  if ( (out_d != ((bit_d + 7) >> 3)) || memcmp(out_y, sab_u.buf_y, out_d) ) {
    fprintf(stderr, "\033[31mjam xeno %s: %" PRIu64 " bytes against %"
                    PRIu64 "\033[0m\r\n",
            cap_c, out_d, (bit_d + 7) >> 3);
    ret_i = 0;
  }
  if ( u3a_Yard_res.use_i || u3a_Yard_wok.use_i ) {
    fprintf(stderr, "\033[31mjam xeno %s: yards in use\033[0m\r\n", cap_c);
    ret_i = 0;
  }

  free(out_y);
  u3i_slab_free(&sab_u);
  return ret_i;
}

/* _test_jam_apart(): [x y w v] for x and y equal, and built apart, with
**   cell children; w equal to their heads, and v to their tails, also
**   apart.
*/
static u3_noun
_test_jam_apart(c3_t swp_t)
{
  u3_noun x = u3nc(u3nc(1, u3i_string("abcdefghijklmnopqrstuvwxyz")),
                   u3nc(3, 4));
  u3_noun y = u3nc(u3nc(1, u3i_string("abcdefghijklmnopqrstuvwxyz")),
                   u3nc(3, 4));
  u3_noun w = u3nc(1, u3i_string("abcdefghijklmnopqrstuvwxyz"));
  u3_noun v = u3nc(3, 4);

  return ( swp_t ) ? u3nq(y, x, w, v) : u3nq(x, y, w, v);
}

//  _test_jam_junior(): u3s_jam_xeno() of nouns built apart on an inner
//  road: there they're the caller's own, junior to the jam's road
//
static u3_noun
_test_jam_junior(u3_noun arg)
{
  c3_i ret_i = 1;

  {
    u3_noun a = _test_jam_apart(0);
    ret_i &= _test_xeno_same("junior apart", a);
    u3z(a);
  }
  {
    u3_noun a = _test_jam_apart(1);
    ret_i &= _test_xeno_same("junior apart, swapped", a);
    u3z(a);
  }

  u3z(arg);
  return ret_i ? c3y : c3n;
}

/* _test_jam_road(): u3s_jam_xeno() numbers the noun: equal nouns built
**   apart are written once and left apart, and every jam gives u3s_jam()'s
**   bytes.
*/
static c3_i
_test_jam_road(void)
{
  c3_i ret_i = 1;

  //  whichever copy comes first, nothing is unified
  //
  {
    c3_t swp_t;

    for ( swp_t = 0; swp_t < 2; swp_t++ ) {
      u3_noun a     = _test_jam_apart(swp_t);
      u3_noun x     = u3h(a);
      u3_noun y     = u3h(u3t(a));
      c3_d    put_d = u3e_Meter.wlp_d[0];

      ret_i &= _test_xeno_same(swp_t ? "apart, swapped" : "apart", a);

      if (  (put_d != u3e_Meter.wlp_d[0])
         || (x != u3h(a)) || (y != u3h(u3t(a)))
         || (u3h(x) == u3h(y)) || (u3t(x) == u3t(y)) )
      {
        fprintf(stderr, "\033[31mjam xeno apart: unified\033[0m\r\n");
        ret_i = 0;
      }
      u3z(a);
    }
  }

  //  two DAGs of 2^64 leaves, built apart: the numbering is linear in
  //  the cells, or it would never finish
  //
  {
    u3_noun a = u3nc(_test_jam_dag(64), _test_jam_dag(64));
    ret_i &= _test_xeno_same("two dags", a);
    u3z(a);
  }

  //  a table that grows, and a deep stack in the scratch yard
  //
  {
    u3_noun a = u3nt(_test_jam_list(5000), _test_jam_deep(64),
                     _test_jam_dag(48));
    ret_i &= _test_xeno_same("large", a);
    u3z(a);
  }

  //  from an inner road, on nouns of that road
  //
  {
    u3_noun pro = u3m_soft(0, _test_jam_junior, u3_nul);

    if ( (0 != u3h(pro)) || (c3y != u3t(pro)) ) {
      fprintf(stderr, "\033[31mjam xeno: from an inner road\033[0m\r\n");
      ret_i = 0;
    }
    u3z(pro);
  }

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

/* _test_ram_same(): u3s_ram_xeno() of [a] gives [ref_d] bytes at
**   [ref_y].
*/
static c3_i
_test_ram_same(const c3_c* cap_c, u3_noun a, c3_d ref_d, const c3_y* ref_y)
{
  c3_d  out_d;
  c3_y* out_y;
  c3_i  ret_i = 1;

  u3s_ram_xeno(a, &out_d, &out_y);

  if ( (out_d != ref_d) || memcmp(out_y, ref_y, out_d) ) {
    fprintf(stderr, "\033[31mram xeno %s: %" PRIu64 " bytes against %"
                    PRIu64 "\033[0m\r\n", cap_c, out_d, ref_d);
    ret_i = 0;
  }
  if ( u3a_Yard_res.use_i || u3a_Yard_wok.use_i ) {
    fprintf(stderr, "\033[31mram xeno %s: yards in use\033[0m\r\n", cap_c);
    ret_i = 0;
  }

  free(out_y);
  return ret_i;
}

//  _test_ram_road(): u3s_ram_xeno() on an inner road
//
static c3_d  _test_ram_d;
static c3_y* _test_ram_y;

static u3_noun
_test_ram_road(u3_noun a)
{
  u3s_ram_xeno(a, &_test_ram_d, &_test_ram_y);
  u3z(a);
  return u3_nul;
}

/* _test_ram_roads(): u3s_ram_xeno() gives the same bytes on the home
**   road, on an inner one, and inside a user of the yards, whose ends
**   it leaves where they were.
*/
static c3_i
_test_ram_roads(void)
{
  c3_i  ret_i = 1;
  c3_d  ref_d;
  c3_y* ref_y;

  //  a table that grows several times; [dag] is 2^48 cells as a tree
  //
  {
    u3_noun a = u3nc(_test_jam_list(2000), _test_jam_dag(48));

    u3s_ram_xeno(a, &ref_d, &ref_y);

    if ( ref_d > (16 << 10) ) {
      fprintf(stderr, "test ram: %" PRIu64 " bytes\r\n", ref_d);
      ret_i = 0;
    }
    ret_i &= _test_ram_same("again", a, ref_d, ref_y);

    //  on an inner road: its stack in the scratch yard there too
    //
    {
      u3_noun pro = u3m_soft(0, _test_ram_road, u3k(a));

      if (  (u3_blip != u3h(pro))
         || (_test_ram_d != ref_d)
         || memcmp(_test_ram_y, ref_y, ref_d) )
      {
        fprintf(stderr, "\033[31mram xeno inner road: %" PRIu64
                        " bytes against %" PRIu64 "\033[0m\r\n",
                _test_ram_d, ref_d);
        ret_i = 0;
      }
      if ( u3a_Yard_res.use_i || u3a_Yard_wok.use_i ) {
        fprintf(stderr, "\033[31mram xeno inner road: yards in use\033[0m\r\n");
        ret_i = 0;
      }

      u3z(pro);
      free(_test_ram_y);
    }

    free(ref_y);
    u3z(a);
  }

  //  inside an enclosing user that left both ends unaligned: the same
  //  bytes from both jams (the by-value one leaps from here), the ends
  //  back where they were, and the user's bytes as they were
  //
  {
    c3_d     out_d, jam_d;
    c3_y*    out_y;
    c3_y*    jam_y;
    c3_y*    wok_y;
    c3_y*    res_y;
    u3i_slab sab_u;
    c3_d     bit_d;
    u3_noun  a = u3nc(_test_jam_deep(64), _test_jam_list(1000));

    u3s_ram_xeno(a, &ref_d, &ref_y);
    wok_y = u3a_yard_take(&u3a_Yard_wok, 1, 1);
    res_y = u3a_yard_take(&u3a_Yard_res, 3, 1);
    *wok_y = 0xa5;
    memset(res_y, 0x5a, 3);

    u3s_ram_xeno(a, &out_d, &out_y);
    u3s_jam_xeno(a, &jam_d, &jam_y);
    bit_d = u3s_jam(&sab_u, a);

    if (  (out_d != ref_d) || memcmp(out_y, ref_y, out_d)
       || (jam_d != ((bit_d + 7) >> 3))
       || memcmp(jam_y, sab_u.buf_y, jam_d)
       || (1 != u3a_Yard_wok.use_i) || (3 != u3a_Yard_res.use_i)
       || (0xa5 != *wok_y) || (0x5a != res_y[0]) || (0x5a != res_y[2]) )
    {
      fprintf(stderr, "\033[31mxeno nested: ram %" PRIu64 " bytes against %"
                      PRIu64 ", jam %" PRIu64 ", ends at %zu and %zu\033[0m\r\n",
              out_d, ref_d, jam_d, u3a_Yard_wok.use_i, u3a_Yard_res.use_i);
      ret_i = 0;
    }

    u3a_yard_back(&u3a_Yard_wok, 0);
    u3a_yard_back(&u3a_Yard_res, 0);
    u3i_slab_free(&sab_u);
    free(out_y);
    free(jam_y);
    free(ref_y);
    u3z(a);
  }

  return ret_i;
}

/* _test_sink_pair(): both jams of [a] into one memory sink, after
**   [pre_w] bytes (no more than its first window) that are not theirs:
**   the bytes and lengths of u3s_jam_xeno() and u3s_ram_xeno(), each
**   from the sink's cursor, and the bytes before them as they were.
*/
static c3_i
_test_sink_pair(const c3_c* cap_c, u3_noun a, c3_w pre_w)
{
  c3_i      ret_i = 1;
  c3_d      jam_d, ram_d, out_d, bit_d, bat_d, bot_d, but_d;
  c3_y*     jam_y;
  c3_y*     ram_y;
  c3_y*     out_y;
  ur_sink_t sik_u;

  bit_d = u3s_jam_xeno(a, &jam_d, &jam_y);
  bat_d = u3s_ram_xeno(a, &ram_d, &ram_y);

  ur_sink_mem(&sik_u, ur_sink_min);
  memset(sik_u.cursor, 0xa5, pre_w);
  sik_u.cursor += pre_w;

  bot_d = u3s_jam_xeno_sink(a, &sik_u);

  if ( (pre_w + jam_d) != ur_sink_tell(&sik_u) ) {
    fprintf(stderr, "\033[31msink %s: after %" PRIc3_w ": jam at %" PRIu64
                    "\033[0m\r\n", cap_c, pre_w, ur_sink_tell(&sik_u));
    ret_i = 0;
  }

  but_d = u3s_ram_xeno_sink(a, &sik_u);

  if ( ur_sink_sync(&sik_u) ) {
    fprintf(stderr, "\033[31msink %s: error\033[0m\r\n", cap_c);
    ret_i = 0;
  }

  ur_sink_mem_done(&sik_u, &out_d, &out_y);

  if (  (bot_d != bit_d) || (but_d != bat_d)
     || (out_d != (pre_w + jam_d + ram_d))
     || memcmp(out_y + pre_w, jam_y, jam_d)
     || memcmp(out_y + pre_w + jam_d, ram_y, ram_d) )
  {
    fprintf(stderr, "\033[31msink %s: after %" PRIc3_w ": %" PRIu64
                    " bytes against %" PRIu64 " and %" PRIu64 "\033[0m\r\n",
            cap_c, pre_w, out_d, jam_d, ram_d);
    ret_i = 0;
  }
  else {
    c3_w i_w;

    for ( i_w = 0; i_w < pre_w; i_w++ ) {
      if ( 0xa5 != out_y[i_w] ) {
        fprintf(stderr, "\033[31msink %s: byte %" PRIc3_w " of %" PRIc3_w
                        " before the jam\033[0m\r\n", cap_c, i_w, pre_w);
        ret_i = 0;
        break;
      }
    }
  }

  if ( u3a_Yard_res.use_i || u3a_Yard_wok.use_i ) {
    fprintf(stderr, "\033[31msink %s: yards in use\033[0m\r\n", cap_c);
    ret_i = 0;
  }

  free(out_y);
  free(ram_y);
  free(jam_y);
  return ret_i;
}

/* _test_sink_over(): both jams of [a] into a sink that fails part way
**   (a ceiling of half the jam): each runs to its end and returns its
**   length, and the sink says why it holds nothing.
*/
static c3_i
_test_sink_over(const c3_c* cap_c, u3_noun a)
{
  c3_i      ret_i = 1;
  c3_d      jam_d, ram_d, out_d, bit_d, bat_d, bot_d;
  c3_y*     jam_y;
  c3_y*     ram_y;
  c3_y*     out_y;
  ur_sink_t sik_u;

  bit_d = u3s_jam_xeno(a, &jam_d, &jam_y);
  bat_d = u3s_ram_xeno(a, &ram_d, &ram_y);

  ur_sink_mem_max(&sik_u, ur_sink_min, jam_d >> 1);
  bot_d = u3s_jam_xeno_sink(a, &sik_u);

  if ( (bot_d != bit_d) || (EFBIG != ur_sink_sync(&sik_u)) ) {
    fprintf(stderr, "\033[31msink %s: jam over: %" PRIu64 " bits against %"
                    PRIu64 ", error %d\033[0m\r\n",
            cap_c, bot_d, bit_d, sik_u.error);
    ret_i = 0;
  }

  //  into the failed sink, and into a new one
  //
  bot_d = u3s_ram_xeno_sink(a, &sik_u);
  ur_sink_mem_done(&sik_u, &out_d, &out_y);

  if ( (bot_d != bat_d) || out_d || out_y ) {
    fprintf(stderr, "\033[31msink %s: ram failed: %" PRIu64 " bits against %"
                    PRIu64 "\033[0m\r\n", cap_c, bot_d, bat_d);
    ret_i = 0;
  }

  ur_sink_mem_max(&sik_u, ur_sink_min, ram_d >> 1);
  bot_d = u3s_ram_xeno_sink(a, &sik_u);

  if ( (bot_d != bat_d) || (EFBIG != ur_sink_sync(&sik_u)) ) {
    fprintf(stderr, "\033[31msink %s: ram over: %" PRIu64 " bits against %"
                    PRIu64 ", error %d\033[0m\r\n",
            cap_c, bot_d, bat_d, sik_u.error);
    ret_i = 0;
  }

  ur_sink_mem_done(&sik_u, &out_d, &out_y);

  if ( u3a_Yard_res.use_i || u3a_Yard_wok.use_i ) {
    fprintf(stderr, "\033[31msink %s: over: yards in use\033[0m\r\n", cap_c);
    ret_i = 0;
  }

  free(ram_y);
  free(jam_y);
  return ret_i;
}

#if defined(__unix__) || (defined(__APPLE__) && defined(__MACH__))

/* _test_sink_file(): both jams of [a] to a file, through a descriptor
**   sink with the smallest window, after bytes that are not theirs.
*/
static c3_i
_test_sink_file(const c3_c* cap_c, u3_noun a)
{
  c3_i      ret_i = 1;
  FILE*     fil_u = tmpfile();
  c3_d      jam_d, ram_d, bit_d, bat_d, bot_d, but_d;
  c3_y*     jam_y;
  c3_y*     ram_y;
  c3_y*     out_y;
  c3_y      buf_y[ur_sink_min];
  ur_sink_t sik_u;
  c3_i      fid_i;

  if ( !fil_u ) {
    fprintf(stderr, "sink %s: tmpfile failed; skipping\r\n", cap_c);
    return 1;
  }

  fid_i = fileno(fil_u);
  bit_d = u3s_jam_xeno(a, &jam_d, &jam_y);
  bat_d = u3s_ram_xeno(a, &ram_d, &ram_y);
  out_y = c3_malloc(3 + jam_d + ram_d);

  ur_sink_fd(&sik_u, fid_i, buf_y, sizeof(buf_y));
  memset(sik_u.cursor, 0xa5, 3);
  sik_u.cursor += 3;

  bot_d = u3s_jam_xeno_sink(a, &sik_u);
  but_d = u3s_ram_xeno_sink(a, &sik_u);

  if (  ur_sink_sync(&sik_u)
     || (bot_d != bit_d) || (but_d != bat_d)
     || ((3 + jam_d + ram_d) != ur_sink_tell(&sik_u))
     || ((ssize_t)(3 + jam_d + ram_d)
         != pread(fid_i, out_y, 3 + jam_d + ram_d, 0))
     || (0xa5 != out_y[0]) || (0xa5 != out_y[2])
     || memcmp(out_y + 3, jam_y, jam_d)
     || memcmp(out_y + 3 + jam_d, ram_y, ram_d) )
  {
    fprintf(stderr, "\033[31msink %s: file: %" PRIu64 " bytes against %"
                    PRIu64 " and %" PRIu64 ", error %d\033[0m\r\n",
            cap_c, ur_sink_tell(&sik_u), jam_d, ram_d, sik_u.error);
    ret_i = 0;
  }

  fclose(fil_u);
  free(out_y);
  free(ram_y);
  free(jam_y);
  return ret_i;
}

#else

static c3_i
_test_sink_file(const c3_c* cap_c, u3_noun a)
{
  return 1;
}

#endif

//  _test_sink_road(): both jams into a sink from an inner road
//
static ur_sink_t* _test_sink_u;
static c3_d       _test_sink_d[2];

static u3_noun
_test_sink_road(u3_noun a)
{
  _test_sink_d[0] = u3s_jam_xeno_sink(a, _test_sink_u);
  _test_sink_d[1] = u3s_ram_xeno_sink(a, _test_sink_u);
  u3z(a);
  return u3_nul;
}

/* _test_jam_sink(): u3s_jam_xeno_sink() and u3s_ram_xeno_sink() write
**   what u3s_jam_xeno() and u3s_ram_xeno() produce, wherever the
**   sink's cursor is and however its window moves, and whether or not
**   the sink fails.
*/
static c3_i
_test_jam_sink(void)
{
  c3_i ret_i = 1;
  //  an atom alone, one that fills the window, a table that grows
  //  with backreferences past the first window, and equal nouns
  //  built apart
  //
  u3_noun nun[5] = {
    0,
    u3i_string("abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz"
               "abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz"),
    u3nc(_test_jam_list(2000), _test_jam_dag(48)),
    u3nc(_test_jam_deep(64), _test_jam_list(1000)),
    u3nc(_test_jam_apart(0), _test_jam_list(300))
  };
  const c3_c* cap_c[5] = { "zero", "atom", "list dag", "deep list", "apart" };
  //  nothing before the jam; an odd byte; a window with less room
  //  than a write wants; a window with none
  //
  c3_w pre_w[5] = { 0, 1, ur_sink_min - 8, ur_sink_min - 1, ur_sink_min };
  c3_w i_w, j_w;

  for ( i_w = 0; i_w < 5; i_w++ ) {
    for ( j_w = 0; j_w < 5; j_w++ ) {
      ret_i &= _test_sink_pair(cap_c[i_w], nun[i_w], pre_w[j_w]);
    }

    ret_i &= _test_sink_file(cap_c[i_w], nun[i_w]);
  }

  //  a ceiling under the jam
  //
  for ( i_w = 2; i_w < 5; i_w++ ) {
    ret_i &= _test_sink_over(cap_c[i_w], nun[i_w]);
  }

  //  from an inner road, into a sink made outside it
  //
  {
    ur_sink_t sik_u;
    c3_d      jam_d, ram_d, out_d, bit_d, bat_d;
    c3_y*     jam_y;
    c3_y*     ram_y;
    c3_y*     out_y;
    u3_noun     pro;

    bit_d = u3s_jam_xeno(nun[2], &jam_d, &jam_y);
    bat_d = u3s_ram_xeno(nun[2], &ram_d, &ram_y);

    ur_sink_mem(&sik_u, ur_sink_min);
    _test_sink_u = &sik_u;
    pro = u3m_soft(0, _test_sink_road, u3k(nun[2]));
    ur_sink_mem_done(&sik_u, &out_d, &out_y);

    if (  (u3_blip != u3h(pro))
       || (_test_sink_d[0] != bit_d) || (_test_sink_d[1] != bat_d)
       || (out_d != (jam_d + ram_d))
       || memcmp(out_y, jam_y, jam_d)
       || memcmp(out_y + jam_d, ram_y, ram_d) )
    {
      fprintf(stderr, "\033[31msink inner road: %" PRIu64 " bytes against %"
                      PRIu64 " and %" PRIu64 "\033[0m\r\n",
              out_d, jam_d, ram_d);
      ret_i = 0;
    }
    if ( u3a_Yard_res.use_i || u3a_Yard_wok.use_i ) {
      fprintf(stderr, "\033[31msink inner road: yards in use\033[0m\r\n");
      ret_i = 0;
    }

    u3z(pro);
    free(out_y);
    free(ram_y);
    free(jam_y);
  }

  for ( i_w = 0; i_w < 5; i_w++ ) {
    u3z(nun[i_w]);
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

static c3_d _rng_d;

static c3_d
_rng(void)
{
  _rng_d ^= _rng_d << 13;
  _rng_d ^= _rng_d >> 7;
  _rng_d ^= _rng_d << 17;
  return _rng_d;
}

/* _test_noun(): a noun of depth up to [dep_w]: atoms of every width
**   about the word boundaries, long atoms, and subtrees shared both by
**   reference and by value.
*/
static u3_noun
_test_noun(c3_w dep_w)
{
  static const c3_w wid_w[12] = { 0, 1, 7, 8, 30, 31, 32, 33, 62, 63, 64, 65 };
  c3_w pic_w = _rng() % 16;

  if ( !dep_w || (4 > pic_w) ) {
    c3_w bit_w = ( 0 == pic_w ) ? (200 + (_rng() % 3000))
                                : wid_w[_rng() % 12];
    c3_y byt_y[512] = {0};
    c3_w   i_w;

    if ( !bit_w ) {
      return 0;
    }
    //  few distinct values, so atoms repeat
    //
    for ( i_w = 0; i_w < ((bit_w + 7) >> 3); i_w++ ) {
      byt_y[i_w] = (c3_y)(0x5a + (bit_w * 7) + i_w + (_rng() % 2));
    }
    byt_y[(bit_w - 1) >> 3] &= (c3_y)((1 << (((bit_w - 1) & 7) + 1)) - 1);
    byt_y[(bit_w - 1) >> 3] |= (c3_y)(1 << ((bit_w - 1) & 7));
    return u3i_bytes((bit_w + 7) >> 3, byt_y);
  }
  else {
    u3_noun hed = _test_noun(dep_w - 1);

    switch ( pic_w ) {
      //  shared by reference
      //
      case 4: case 5: {
        return u3nc(u3k(hed), hed);
      }
      //  shared by value: a second copy
      //
      case 6: case 7: {
        c3_d    old_d = _rng_d;
        u3_noun   mid = _test_noun(dep_w - 1);
        u3_noun   tel;

        _rng_d = old_d;
        tel    = _test_noun(dep_w - 1);
        return u3nt(mid, hed, tel);
      }
      default: {
        return u3nc(hed, _test_noun(dep_w - 1));
      }
    }
  }
}

/* _test_jam_same(): u3s_jam() and u3s_jam_xeno() agree on [som],
**   and it comes back from a cue.
*/
static c3_i
_test_jam_same(const c3_c* cap_c, c3_w i_w, u3_noun som)
{
  c3_i     ret_i = 1;
  u3i_slab sab_u;
  c3_d     jam_d = u3s_jam(&sab_u, som);
  c3_d     len_d, bit_d;
  c3_y*    byt_y;

  bit_d = u3s_jam_xeno(som, &len_d, &byt_y);

  if (  (bit_d != jam_d)
     || (len_d != ((jam_d + 7) >> 3))
     || memcmp(byt_y, sab_u.buf_y, len_d) )
  {
    fprintf(stderr, "\033[31mjam %s %u: jam and xeno differ\033[0m\r\n",
                    cap_c, (unsigned)i_w);
    ret_i = 0;
  }
  else {
    u3_noun pro = u3s_cue_bytes(len_d, sab_u.buf_y);

    if ( c3n == u3r_sing(pro, som) ) {
      fprintf(stderr, "\033[31mjam %s %u: cue differs\033[0m\r\n",
                      cap_c, (unsigned)i_w);
      ret_i = 0;
    }
    u3z(pro);
  }

  c3_free(byt_y);
  u3i_slab_free(&sab_u);
  return ret_i;
}

/* _test_jam_senior(): [arg] is senior to the road this runs on.
*/
static u3_noun
_test_jam_senior(u3_noun arg)
{
  return _test_jam_same("senior", 0, arg) ? c3y : c3n;
}

/* _test_jam_numbs(): the two-pass jam against the one-pass.
*/
static c3_i
_test_jam_numbs(void)
{
  c3_i ret_i = 1;
  c3_w  i_w;

  _rng_d = 0x9e3779b97f4a7c15ULL;

  for ( i_w = 0; i_w < 2000; i_w++ ) {
    u3_noun som = _test_noun(1 + (i_w % 12));

    //  on its own road
    //
    ret_i &= _test_jam_same("own", i_w, som);

    //  from a road above it: every cell can be reached again
    //
    if ( 0 == (i_w % 8) ) {
      u3_noun pro = u3m_soft(0, _test_jam_senior, u3k(som));

      if ( (u3_blip != u3h(pro)) || (c3y != u3t(pro)) ) {
        fprintf(stderr, "\033[31mjam senior %u fail\033[0m\r\n", (unsigned)i_w);
        ret_i = 0;
      }
      u3z(pro);
    }

    //  with gains deferred: no count is exact
    //
    if ( 0 == (i_w % 8) ) {
      u3a_defer_open();
      ret_i &= _test_jam_same("deferred", i_w, som);
      u3a_defer_close();
    }

    u3z(som);
  }

  return ret_i;
}

/* _test_jam_long(): a list of 200.000 zeros. its tails' mugs collide,
**   which made a jam that compares nouns quadratic.
*/
static c3_i
_test_jam_long(void)
{
  c3_i     ret_i = 1;
  u3_noun    som = u3_nul;
  u3i_slab sab_u;
  c3_d     bit_d;
  c3_w     i_w;

  for ( i_w = 0; i_w < 200000; i_w++ ) {
    som = u3nc(0, som);
  }

  bit_d = u3s_jam(&sab_u, som);

  //  [0 [0 ...]]: a cell and a zero each, and the last zero
  //
  if ( bit_d != ((4 * 200000) + 2) ) {
    fprintf(stderr, "\033[31mjam long: %u bits\033[0m\r\n", (unsigned)bit_d);
    ret_i = 0;
  }
  else {
    u3_noun pro = u3s_cue_bytes((bit_d + 7) >> 3, sab_u.buf_y);

    if ( c3n == u3r_sing(pro, som) ) {
      fprintf(stderr, "\033[31mjam long: cue differs\033[0m\r\n");
      ret_i = 0;
    }
    u3z(pro);
  }

  u3i_slab_free(&sab_u);
  u3z(som);
  return ret_i;
}

/* _test_jam_wide(): 100.000 atoms, none twice: the numbers grow in the
**   scratch yard, and their slots through whole pages.
*/
static c3_i
_test_jam_wide(void)
{
  u3_noun som = u3_nul;
  c3_w    i_w;
  c3_i  ret_i;

  for ( i_w = 0; i_w < 100000; i_w++ ) {
    som = u3nc(( i_w & 1 ) ? u3i_chub(0xfeedface00000000ULL + i_w)
                           : (1000 + i_w),
               som);
  }

  ret_i = _test_jam_same("wide", 0, som);

  if ( u3a_Yard_wok.use_i ) {
    fprintf(stderr, "\033[31mjam wide: yard not put back\033[0m\r\n");
    ret_i = 0;
  }

  u3z(som);
  return ret_i;
}

/* _test_jam_time(): the least of three timings of a jam of [som], in ns.
*/
static c3_d
_test_jam_time(u3_noun som)
{
  c3_d  bes_d = c3_d_max;
  c3_w    i_w;

  for ( i_w = 0; i_w < 3; i_w++ ) {
    struct timespec tim_u;
    u3i_slab        sab_u;
    c3_d            ber_d;

    clock_gettime(CLOCK_MONOTONIC, &tim_u);
    ber_d = ((c3_d)tim_u.tv_sec * 1000000000ULL) + (c3_d)tim_u.tv_nsec;

    u3s_jam(&sab_u, som);

    clock_gettime(CLOCK_MONOTONIC, &tim_u);
    ber_d = ((c3_d)tim_u.tv_sec * 1000000000ULL) + (c3_d)tim_u.tv_nsec - ber_d;

    u3i_slab_free(&sab_u);
    bes_d = c3_min(bes_d, ber_d);
  }

  return bes_d;
}

/* _test_jam_slow(): is the jam of [bad] out of proportion to the jam of
**   [con], a noun of its shape? both tests below were over 50 times
**   slower before the hashes were keyed; 20 times is the line.
*/
static c3_i
_test_jam_slow(const c3_c* cap_c, u3_noun bad, u3_noun con)
{
  c3_d con_d = _test_jam_time(con);
  c3_d bad_d = _test_jam_time(bad);

  if ( bad_d > (20 * con_d) + 1000000 ) {
    fprintf(stderr, "\033[31mjam %s: %" PRIu64 " us, against %" PRIu64 "\033[0m\r\n",
                    cap_c, bad_d / 1000, con_d / 1000);
    return 1;
  }
  return 0;
}

static c3_h _test_rotl(c3_h x_h, c3_w r_w) { return (x_h << r_w) | (x_h >> (32 - r_w)); }
static c3_h _test_rotr(c3_h x_h, c3_w r_w) { return (x_h >> r_w) | (x_h << (32 - r_w)); }

/* _test_inv(): the inverse of an odd number, mod 2^32.
*/
static c3_h
_test_inv(c3_h a_h)
{
  c3_h x_h = a_h;
  c3_w i_w;

  for ( i_w = 0; i_w < 6; i_w++ ) {
    x_h *= 2 - (a_h * x_h);
  }
  return x_h;
}

/* _test_jam_mug_atom(): a 12-byte atom that starts with [fir_h]. its
**   second block is solved to bring murmur3 to one state for any
**   [fir_h], so every such atom has one mug; or, for [sam_t] 0, isn't.
*/
static u3_atom
_test_jam_mug_atom(c3_h fir_h, c3_t sam_t)
{
  const c3_h c1_h = 0xcc9e2d51, c2_h = 0x1b873593;
  c3_h has_h = 0xcafebabe, k_h = fir_h, x_h, sec_h;
  c3_y byt_y[12];
  c3_w   i_w;

  k_h   *= c1_h; k_h = _test_rotl(k_h, 15); k_h *= c2_h;
  has_h ^= k_h;  has_h = _test_rotl(has_h, 13); has_h = (has_h * 5) + 0xe6546b64;

  x_h   = _test_rotr((0x1234567 - 0xe6546b64) * _test_inv(5), 13) ^ has_h;
  sec_h = _test_rotr(x_h * _test_inv(c2_h), 15) * _test_inv(c1_h);

  if ( !sam_t ) {
    sec_h = fir_h * 0x9e3779b9;
  }

  for ( i_w = 0; i_w < 4; i_w++ ) {
    byt_y[i_w]     = fir_h >> (8 * i_w);
    byt_y[4 + i_w] = sec_h >> (8 * i_w);
    byt_y[8 + i_w] = 0x81;
  }
  return u3i_bytes(12, byt_y);
}

/* _test_jam_mugs(): 32.000 indirect atoms with one mug. a mug can be
**   chosen, so the jam can't keep atoms by their mugs alone.
*/
static c3_i
_test_jam_mugs(void)
{
  c3_i    ret_i = 1;
  u3_noun bad = u3_nul, con = u3_nul;
  c3_h    fir_h = 12345;
  c3_l    mug_l = 0;
  c3_w    i_w, dif_w = 0;

  for ( i_w = 0; i_w < 32000; i_w++ ) {
    u3_atom a = _test_jam_mug_atom(fir_h, 1);
    u3_atom b = _test_jam_mug_atom(fir_h, 0);

    if ( !i_w ) {
      mug_l = u3r_mug(a);
    }
    else if ( u3r_mug(a) != mug_l ) {
      fprintf(stderr, "\033[31mjam mugs: not one mug\033[0m\r\n");
      ret_i = 0;
    }
    dif_w += ( u3r_mug(b) != mug_l );

    bad   = u3nc(a, bad);
    con   = u3nc(b, con);
    fir_h = (fir_h * 1664525) + 1013904223;
  }

  if ( dif_w < 31000 ) {
    fprintf(stderr, "\033[31mjam mugs: the other list shares mugs\033[0m\r\n");
    ret_i = 0;
  }

  if ( ret_i && _test_jam_slow("mugs", bad, con) ) {
    ret_i = 0;
  }

  //  the one pass is quadratic here: compare through a cue
  //
  if ( ret_i ) {
    u3i_slab sab_u;
    c3_d     bit_d = u3s_jam(&sab_u, bad);
    u3_noun    pro = u3s_cue_bytes((bit_d + 7) >> 3, sab_u.buf_y);

    //  u3r_sing() on atoms with one mug compares their words
    //
    if ( c3n == u3r_sing(pro, bad) ) {
      fprintf(stderr, "\033[31mjam mugs: cue differs\033[0m\r\n");
      ret_i = 0;
    }
    u3z(pro);
    u3i_slab_free(&sab_u);
  }

  u3z(bad); u3z(con);
  return ret_i;
}

/* _test_jam_pairs(): [atoms pairs], 16.000 direct atoms and 16.000
**   cells of two of them. an atom's number is its place in the list, so
**   the pairs can be picked by the hash of their two numbers: here,
**   the ones that an unkeyed hash put in the first 64 of the slots.
**   under a key these are pairs like any others; what it tests is that
**   the hash is no longer that one.
*/
static c3_h
_test_jam_pair_mix(c3_d x_d)
{
  x_d ^= x_d >> 33;
  x_d *= 0xff51afd7ed558ccdULL;
  x_d ^= x_d >> 33;
  return (c3_h)x_d;
}

static c3_i
_test_jam_pairs(void)
{
  const c3_w siz_w = 16000, sot_w = 65536;
  u3_noun*     ato = c3_malloc(sizeof(u3_noun) * (siz_w + 1));
  u3_noun      lis = u3_nul, bap = u3_nul, cop = u3_nul;
  u3_noun      bad, con;
  c3_w         i_w, j_w, got_w = 0;
  c3_i       ret_i = 1;

  for ( i_w = siz_w; i_w >= 1; i_w-- ) {
    ato[i_w] = 1000 + i_w;
    lis = u3nc(ato[i_w], lis);
  }

  for ( i_w = 1; (i_w <= siz_w) && (got_w < siz_w); i_w++ ) {
    for ( j_w = 1; (j_w <= siz_w) && (got_w < siz_w); j_w++ ) {
      if ( (_test_jam_pair_mix(((c3_d)i_w << 32) ^ j_w) & (sot_w - 1)) < 64 ) {
        bap = u3nc(u3nc(ato[i_w], ato[j_w]), bap);
        got_w++;
      }
    }
  }

  for ( i_w = 1; i_w <= siz_w; i_w++ ) {
    cop = u3nc(u3nc(ato[i_w], ato[1 + (((c3_d)i_w * 7919) % siz_w)]), cop);
  }

  c3_free(ato);
  bad = u3nc(u3k(lis), bap);
  con = u3nc(lis, cop);

  if ( got_w < siz_w ) {
    fprintf(stderr, "\033[31mjam pairs: too few\033[0m\r\n");
    ret_i = 0;
  }

  if ( ret_i && _test_jam_slow("pairs", bad, con) ) {
    ret_i = 0;
  }

  ret_i &= _test_jam_same("pairs", 0, bad);

  u3z(bad); u3z(con);
  return ret_i;
}

/* _test_jam_fill(): jam [arg] for its length.
*/
static u3_noun
_test_jam_fill(u3_noun arg)
{
  u3i_slab sab_u;
  c3_d     bit_d = u3s_jam(&sab_u, arg);

  u3i_slab_free(&sab_u);
  u3z(arg);
  return u3i_chub(bit_d);
}

/* _test_jam_ceiling(): more numbers than the scratch yard has room
**   for: on an inner road a %meme, with the yard's end put back; at
**   home, off the loom; and the same noun jams once there's room. the
**   numbers use the yard to its end.
*/
static c3_i
_test_jam_ceiling(void)
{
  c3_i    ret_i = 1;
  u3_noun som = u3_nul;
  u3_noun pro;
  c3_w    i_w;

  for ( i_w = 0; i_w < 5000; i_w++ ) {
    som = u3nc(1000 + i_w, som);
  }

  //  room for a few thousand numbers
  //
  u3m_yard_size(4096 * 3 * sizeof(c3_d), 0);

  pro = u3m_soft(0, _test_jam_fill, u3k(som));

  if ( c3__meme != u3h(pro) ) {
    fprintf(stderr, "\033[31mjam ceiling: no %%meme\033[0m\r\n");
    ret_i = 0;
  }
  if ( u3a_Yard_wok.use_i ) {
    fprintf(stderr, "\033[31mjam ceiling: yard not put back\033[0m\r\n");
    ret_i = 0;
  }
  u3z(pro);

  //  a noun under it
  //
  {
    u3_noun sam = u3_nul;

    for ( i_w = 0; i_w < 1000; i_w++ ) {
      sam = u3nc(1000 + i_w, sam);
    }
    ret_i &= _test_jam_same("under the ceiling", 0, sam);
    u3z(sam);
  }

  //  a yard between two doublings of the numbers, at either width:
  //  they grow into what is left of it
  //
  {
    u3_noun sam = u3_nul;

    for ( i_w = 0; i_w < 2300; i_w++ ) {
      sam = u3nc(1000 + i_w, sam);
    }

    u3m_yard_size(5120 * 3 * sizeof(c3_d), 0);

    pro = u3m_soft(0, _test_jam_senior, u3k(sam));

    if ( (u3_blip != u3h(pro)) || (c3y != u3t(pro)) ) {
      fprintf(stderr, "\033[31mjam ceiling: not in what is left\033[0m\r\n");
      ret_i = 0;
    }
    u3z(pro);

    if ( u3a_Yard_wok.use_i ) {
      fprintf(stderr, "\033[31mjam ceiling: yard in use\033[0m\r\n");
      ret_i = 0;
    }
    u3z(sam);
  }

  //  at home, past the ceiling: the numbers move off the loom (a %meme
  //  there would end the process), and the yard is put back
  //
  u3m_yard_size(4096 * 3 * sizeof(c3_d), 0);

  ret_i &= _test_jam_same("over the ceiling, at home", 0, som);

  if ( u3a_Yard_wok.use_i ) {
    fprintf(stderr, "\033[31mjam ceiling: home yard in use\033[0m\r\n");
    ret_i = 0;
  }

  u3m_yard_size(0, 0);

  ret_i &= _test_jam_same("ceiling lifted", 0, som);

  u3z(som);
  return ret_i;
}

/* _test_cue_soft(): cue [arg], a jam, on this road.
*/
static u3_noun
_test_cue_soft(u3_noun arg)
{
  return u3s_cue_atom(arg);
}

/* _test_cue_yard(): a cue's slots and pages past the yards: a %meme
**   on an inner road with both yards' ends put back, and off the loom
**   at home; and within them, on an inner road.
*/
static c3_i
_test_cue_yard(void)
{
  c3_i    ret_i = 1;
  u3_noun som = u3_nul;
  u3_atom jam;
  u3_noun pro;
  c3_w    i_w;

  //  10,000 cells, each followed by a reference to one half as far
  //  in, so the lookups reach every part of the slots and pages:
  //  50,000 slots, and a page every few cells
  //
  {
    u3_noun* cel = c3_malloc(10000 * sizeof(u3_noun));

    for ( i_w = 0; i_w < 10000; i_w++ ) {
      cel[i_w] = u3nc(1000 + i_w, 7);
    }
    for ( i_w = 10000; i_w--; ) {
      som = u3nc(u3k(cel[i_w]), u3nc(u3k(cel[i_w / 2]), som));
    }
    for ( i_w = 0; i_w < 10000; i_w++ ) {
      u3z(cel[i_w]);
    }
    c3_free(cel);
  }
  jam = u3qe_jam(som);

  //  a page of each yard: room for neither table
  //
  u3m_yard_size(16384, 16384);

  pro = u3m_soft(0, _test_cue_soft, u3k(jam));

  if ( c3__meme != u3h(pro) ) {
    fprintf(stderr, "\033[31mcue yard: no %%meme\033[0m\r\n");
    ret_i = 0;
  }
  if ( u3a_Yard_res.use_i || u3a_Yard_wok.use_i ) {
    fprintf(stderr, "\033[31mcue yard: yards not put back\033[0m\r\n");
    ret_i = 0;
  }
  u3z(pro);

  //  at home: off the loom past the yards
  //
  pro = u3s_cue_atom(jam);

  if ( c3n == u3r_sing(pro, som) ) {
    fprintf(stderr, "\033[31mcue yard: home differs\033[0m\r\n");
    ret_i = 0;
  }
  if ( u3a_Yard_res.use_i || u3a_Yard_wok.use_i ) {
    fprintf(stderr, "\033[31mcue yard: home yards in use\033[0m\r\n");
    ret_i = 0;
  }
  u3z(pro);

  //  the slots are in the scratch yard: a list of 30,000 distinct
  //  pairs of small atoms, four tokens each and no backreferences
  //  (120,000 slots), cued with a result yard that has room for its
  //  pages twice over and not for its slots
  //
  {
    u3_noun pas = u3_nul;
    u3_noun paj;
    c3_w    bit_w;
    c3_z    pag_z;

    for ( i_w = 0; i_w < 30000; i_w++ ) {
      pas = u3nc(u3nc(i_w & 0xff, i_w >> 8), pas);
    }
    u3m_yard_size(0, 0);
    paj   = u3qe_jam(pas);
    bit_w = u3r_met(0, paj);
    pag_z = (c3_z)96 * 2 * ((bit_w / 512) + 2);

    if ( pag_z >= ((c3_z)120000 * sizeof(u3_noun)) ) {
      fprintf(stderr, "\033[31mcue yard: no room between\033[0m\r\n");
      ret_i = 0;
    }

    u3m_yard_size(0, pag_z);

    pro = u3m_soft(0, _test_cue_soft, u3k(paj));

    if ( (u3_blip != u3h(pro)) || (c3n == u3r_sing(u3t(pro), pas)) ) {
      fprintf(stderr, "\033[31mcue yard: slots not in scratch\033[0m\r\n");
      ret_i = 0;
    }
    if ( u3a_Yard_res.use_i || u3a_Yard_wok.use_i ) {
      fprintf(stderr, "\033[31mcue yard: yards in use\033[0m\r\n");
      ret_i = 0;
    }
    u3z(pro);
    u3z(paj);
    u3z(pas);
  }

  u3m_yard_size(0, 0);

  //  within the yards, on an inner road
  //
  pro = u3m_soft(0, _test_cue_soft, u3k(jam));

  if ( (u3_blip != u3h(pro)) || (c3n == u3r_sing(u3t(pro), som)) ) {
    fprintf(stderr, "\033[31mcue yard: inner differs\033[0m\r\n");
    ret_i = 0;
  }
  u3z(pro);

  u3z(jam);
  u3z(som);
  return ret_i;
}

/* _cue_twice_one(): cue [byt_y] once and twice: the same noun, or the
**                   same failure.
*/
static c3_i
_cue_twice_one(const c3_c* cap_c, c3_w i_w, c3_w len_w, const c3_y* byt_y)
{
  c3_d    two_d = u3s_Cue_two;
  c3_i    ret_i = 1;
  u3_weak one, two;
  u3_noun pon, pow;

  u3s_Cue_two = c3_d_max;
  one = u3s_cue_xeno(len_w, byt_y);
  pon = u3m_soft(0, u3s_cue_atom, u3i_bytes(len_w, byt_y));
  u3s_Cue_two = 0;
  two = u3s_cue_xeno(len_w, byt_y);
  pow = u3m_soft(0, u3s_cue_atom, u3i_bytes(len_w, byt_y));
  u3s_Cue_two = two_d;

  if (  ((u3_none == one) != (u3_none == two))
     || ((u3_none != one) && (c3n == u3r_sing(one, two))) )
  {
    fprintf(stderr, "\033[31mcue twice %s %u: xeno differs\033[0m\r\n",
                    cap_c, (unsigned)i_w);
    ret_i = 0;
  }

  if ( (u3h(pon) != u3h(pow)) || (c3n == u3r_sing(u3t(pon), u3t(pow))) ) {
    fprintf(stderr, "\033[31mcue twice %s %u: bytes differ\033[0m\r\n",
                    cap_c, (unsigned)i_w);
    ret_i = 0;
  }

  if ( u3a_Yard_res.use_i || u3a_Yard_wok.use_i ) {
    fprintf(stderr, "\033[31mcue twice %s %u: yards in use\033[0m\r\n",
                    cap_c, (unsigned)i_w);
    ret_i = 0;
  }

  if ( u3_none != one ) u3z(one);
  if ( u3_none != two ) u3z(two);
  u3z(pon);
  u3z(pow);

  return ret_i;
}

/* _test_cue_twice(): every cue test again, every input read twice; a
**                    jam with references, each bit flipped and cut at
**                    each byte, read once and twice; and a pipe, which
**                    is read once.
*/
static c3_i
_test_cue_twice(void)
{
  c3_d    two_d = u3s_Cue_two;
  c3_i    ret_i = 1;
  u3_noun som   = u3_nul;
  c3_y*   byt_y;
  c3_w    len_w, i_w;

  u3s_Cue_two = 0;

  ret_i &= _test_jam_roundtrip();
  ret_i &= _test_cue_widths();
  ret_i &= _test_cue_short();
  ret_i &= _test_cue_xeno_fail();
  ret_i &= _test_cue_rank();
  ret_i &= _test_cue_yard();

  u3s_Cue_two = two_d;

  //  cells, each followed by a reference to one a third as far in,
  //  an atom of 40 bits, and a reference to the atom
  //
  {
    u3_noun cel[100];

    for ( i_w = 0; i_w < 100; i_w++ ) {
      cel[i_w] = u3nc(i_w, u3i_chub(0xfedcba9876ULL + i_w));
    }
    for ( i_w = 100; i_w--; ) {
      som = u3nc(u3k(cel[i_w]), u3nc(u3k(cel[i_w / 3]), som));
    }
    for ( i_w = 0; i_w < 100; i_w++ ) {
      u3z(cel[i_w]);
    }
  }

  byt_y = _rank_jam(som, &len_w);

  ret_i &= _cue_twice_one("whole", 0, len_w, byt_y);

  for ( i_w = 0; i_w < (len_w << 3); i_w++ ) {
    byt_y[i_w >> 3] ^= (c3_y)(1 << (i_w & 7));
    ret_i &= _cue_twice_one("flip", i_w, len_w, byt_y);
    byt_y[i_w >> 3] ^= (c3_y)(1 << (i_w & 7));
  }

  for ( i_w = 1; i_w < len_w; i_w++ ) {
    ret_i &= _cue_twice_one("cut", i_w, i_w, byt_y);
  }

#if defined(__unix__) || (defined(__APPLE__) && defined(__MACH__))
  //  a pipe can't start again: one pass
  //
  if ( len_w <= 4096 ) {
    c3_i      pip_i[2];
    c3_y      buf_y[64];
    ur_font_t fon_u;
    u3_weak     out;

    u3s_Cue_two = 0;

    if (  (0 != pipe(pip_i))
       || ((ssize_t)len_w != write(pip_i[1], byt_y, len_w)) )
    {
      fprintf(stderr, "\033[31mcue twice: pipe failed\033[0m\r\n");
      ret_i = 0;
    }
    else {
      close(pip_i[1]);
      ur_font_fd(&fon_u, pip_i[0], buf_y, sizeof(buf_y));

      out = u3s_cue_xeno_font(&fon_u);

      if ( (u3_none == out) || (c3n == u3r_sing(out, som)) || fon_u.error ) {
        fprintf(stderr, "\033[31mcue twice: pipe differs\033[0m\r\n");
        ret_i = 0;
      }
      if ( u3_none != out ) {
        u3z(out);
      }
      close(pip_i[0]);
    }

    u3s_Cue_two = two_d;
  }
  else {
    fprintf(stderr, "\033[31mcue twice: too long for a pipe\033[0m\r\n");
    ret_i = 0;
  }
#endif

  c3_free(byt_y);
  u3z(som);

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

  if ( !_test_jam_numbs() ) {
    fprintf(stderr, "test jam numbers: failed\r\n");
    exit(1);
  }

  if ( !_test_jam_long() ) {
    fprintf(stderr, "test jam long: failed\r\n");
    exit(1);
  }

  if ( !_test_jam_wide() ) {
    fprintf(stderr, "test jam wide: failed\r\n");
    exit(1);
  }

  if ( !_test_jam_mugs() ) {
    fprintf(stderr, "test jam mugs: failed\r\n");
    exit(1);
  }

  if ( !_test_jam_pairs() ) {
    fprintf(stderr, "test jam pairs: failed\r\n");
    exit(1);
  }

  if ( !_test_jam_ceiling() ) {
    fprintf(stderr, "test jam ceiling: failed\r\n");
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

  if ( !_test_cue_yard() ) {
    fprintf(stderr, "test cue yard: failed\r\n");
    exit(1);
  }

  if ( !_test_cue_rank() ) {
    fprintf(stderr, "test cue rank: failed\r\n");
    exit(1);
  }

  if ( !_test_cue_twice() ) {
    fprintf(stderr, "test cue twice: failed\r\n");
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

  if ( !_test_jam_road() ) {
    fprintf(stderr, "test jam: road failed\r\n");
    exit(1);
  }

  if ( !_test_ram_roads() ) {
    fprintf(stderr, "test ram: yards failed\r\n");
    exit(1);
  }

  if ( !_test_jam_sink() ) {
    fprintf(stderr, "test jam: sink failed\r\n");
    exit(1);
  }

  //  GC, failing on a leak
  //
  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();

  fprintf(stderr, "test jam: ok\r\n");
  return 0;
}
