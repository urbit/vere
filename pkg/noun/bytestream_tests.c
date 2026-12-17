/// @file

#include "noun.h"

//  include the jet source directly so we can drive the static
//  arm implementations without standing up full cores
//
#include "jets/e/bytestream.c"

/* _setup(): prepare for tests.
*/
static void
_setup(void)
{
  u3m_init(1 << 20);
  u3m_pave(c3y);
}

/* _test_skip_line_oob(): H1 (SECURITY-AUDIT) — OOB read in bytestream:skip-line.
**
**  `pos_w` comes straight from the attacker-supplied `pos` with no bound vs
**  `len_w`. When `pos >= len_w` the `while (pos_w < len_w)` loop never runs
**  and the unconditional `*(sea_y + pos_w)` at the no-newline check reads
**  far past the buffer (~4 GB with pos = 0xFFFFFFFF). The fix must guard
**  `pos_w >= len_w` before dereferencing.
*/
static c3_i
_test_skip_line_oob(void)
{
  c3_y    dat_y[4] = { 'a', 'b', 'c', 'd' };
  u3_atom dat      = u3i_bytes(sizeof(dat_y), dat_y);
  u3_noun octs     = u3nc(u3i_word(sizeof(dat_y)), dat);

  //  position far past the end of the 4-byte buffer
  //
  u3_atom pos = u3i_word(0xFFFFFFFF);

  u3_noun res = _qe_bytestream_skip_line(pos, octs);

  if ( u3_none == res ) {
    fprintf(stderr, "skip-line: unexpected u3_none\r\n");
    u3z(pos);
    u3z(octs);
    return 1;
  }

  u3z(res);
  u3z(pos);
  u3z(octs);
  return 0;
}

/* _test_skip_line_end(): H1 secondary — one-past-the-end read at buffer end.
**
**  Even with a valid `pos`, when no newline is present the loop exits at
**  `pos_w == len_w` and the no-newline check reads `sea_y[len_w]`, one byte
**  past the metered length. Must not dereference past the buffer.
*/
static c3_i
_test_skip_line_end(void)
{
  c3_y    dat_y[3] = { 'x', 'y', 'z' };  // no '\n'
  u3_atom dat      = u3i_bytes(sizeof(dat_y), dat_y);
  u3_noun octs     = u3nc(u3i_word(sizeof(dat_y)), dat);
  u3_atom pos      = u3i_word(0);

  u3_noun res = _qe_bytestream_skip_line(pos, octs);

  if ( u3_none == res ) {
    fprintf(stderr, "skip-line end: unexpected u3_none\r\n");
    u3z(pos);
    u3z(octs);
    return 1;
  }

  u3z(res);
  u3z(pos);
  u3z(octs);
  return 0;
}

/* _test_indirect_p_octs(): indirect p_octs (>= 2^31 on 32-bit) must use
**   the unpacked c3_w length, and cat_octs must not wrap 32-bit sums.
*/
static c3_i
_test_indirect_p_octs(void)
{
  u3_atom len  = u3i_word(0x80000000U);
  u3_noun octs = u3nc(u3k(len), 0);
  c3_i    ret  = 0;

  //  skip-line with no newline should position at p_octs_w (0x80000000),
  //  not at the tagged indirect pointer value of p_octs.
  //
  {
    u3_noun res = _qe_bytestream_skip_line(0, octs);

    if ( (u3_none == res) || (c3n == u3r_sing(u3h(res), len)) ) {
      fprintf(stderr, "skip-line indirect p_octs: length mismatch\r\n");
      ret = 1;
    }
    if ( u3_none != res ) u3z(res);
  }

  //  find-byte / seek-byte at pos == p_octs_w (0x80000000) must not match
  //  a leading zero past the end of the stream.
  //
  {
    u3_noun fnd = _qe_bytestream_find_byte(0, len, octs);
    u3_noun sek = _qe_bytestream_seek_byte(0, len, octs);

    if ( u3_nul != fnd ) {
      fprintf(stderr, "find-byte indirect p_octs (at end): false match\r\n");
      ret = 1;
    }
    if ( (u3_none == sek) || (u3_nul != u3h(sek)) ) {
      fprintf(stderr, "seek-byte indirect p_octs (at end): false match\r\n");
      ret = 1;
    }
    if ( u3_none != fnd ) u3z(fnd);
    if ( u3_none != sek ) u3z(sek);
  }

  //  find-byte / seek-byte below p_octs_w (0x88000000 < 0x90000000) must
  //  find the leading zero.
  //
  {
    u3_atom big = u3i_word(0x90000000U);
    u3_atom pos = u3i_word(0x88000000U);
    u3_noun bct = u3nc(big, 0);
    u3_noun fnd = _qe_bytestream_find_byte(0, pos, bct);
    u3_noun sek = _qe_bytestream_seek_byte(0, pos, bct);

    if ( (u3_none == fnd) || (u3_nul == fnd) || (c3n == u3r_sing(u3t(fnd), pos)) ) {
      fprintf(stderr, "find-byte indirect p_octs (in range): missed zero\r\n");
      ret = 1;
    }
    if ( (u3_none == sek) || (u3_nul == u3h(sek)) || (c3n == u3r_sing(u3t(u3h(sek)), pos)) ) {
      fprintf(stderr, "seek-byte indirect p_octs (in range): missed zero\r\n");
      ret = 1;
    }
    if ( u3_none != fnd ) u3z(fnd);
    if ( u3_none != sek ) u3z(sek);
    u3z(pos);
    u3z(bct);
  }

  //  cat-octs of two 0x80000000-byte zero streams must produce 0x100000000,
  //  not wrap 32-bit addition to 0.
  //
  {
    u3_atom exp = u3i_chub(0x100000000ULL);
    u3_noun res = _qe_bytestream_cat_octs(octs, octs);

    if ( (u3_none == res) || (c3n == u3r_sing(u3h(res), exp)) || (0 != u3t(res)) ) {
      fprintf(stderr, "cat-octs: 32-bit length sum wrapped\r\n");
      ret = 1;
    }
    if ( u3_none != res ) u3z(res);
    u3z(exp);
  }

  u3z(octs);
  u3z(len);
  return ret;
}

/* u3m_soft_top(): manage.c's top-level wrapper, with a pad of our own:
**                 [0 product], [2 trace] for an exit, [3 mote trace].
*/
u3_noun
u3m_soft_top(c3_w    mil_w,
             c3_w    pad_w,
             u3_funk fun_f,
             u3_noun arg,
             void    (*hom_f)(void));

/* _cat_octs_soft(): cat-octs of [a b] (transferred), a punt as %punt.
*/
static u3_noun
_cat_octs_soft(u3_noun arg)
{
  u3_noun pro = _qe_bytestream_cat_octs(u3h(arg), u3t(arg));

  u3z(arg);
  return ( u3_none == pro ) ? c3_s4('p', 'u', 'n', 't') : pro;
}

/* _test_cat_octs_wide(): cat-octs of two streams a word long: the
**   length is their sum, past a word (at 64 bits too); with b's data
**   placed past a word, the jet bails %fail, rather than wrap the size
**   of the buffer it writes.
*/
static c3_i
_test_cat_octs_wide(void)
{
  u3_atom max = u3i_word(~(c3_w)0);
  c3_i    ret = 0;

  {
    u3_noun oct = u3nc(u3k(max), 0);
    u3_atom exp = u3qa_add(max, max);
    u3_noun res = _qe_bytestream_cat_octs(oct, oct);

    if ( (u3_none == res) || (c3n == u3r_sing(u3h(res), exp)) || (0 != u3t(res)) ) {
      fprintf(stderr, "cat-octs: two word-long lengths wrapped\r\n");
      ret = 1;
    }
    if ( u3_none != res ) u3z(res);
    u3z(exp);
    u3z(oct);
  }

  {
    u3_noun arg = u3nc(u3nc(u3k(max), 1), u3nc(2, 0x101));
    //  a small pad: this test's loom is a megabyte
    //
    u3_noun pro = u3m_soft_top(0, 1 << 10, _cat_octs_soft, arg, 0);

    if ( (3 != u3h(pro)) || (c3__fail != u3h(u3t(pro))) ) {
      fprintf(stderr, "cat-octs: data past a word: expected %%fail\r\n");
      u3m_p("got", pro);
      ret = 1;
    }
    u3z(pro);
  }

  u3z(max);
  return ret;
}

/* main(): run all test cases.
*/
int
main(int argc, char* argv[])
{
  _setup();

  c3_i ret_i = 0;

  ret_i |= _test_skip_line_oob();
  ret_i |= _test_skip_line_end();
  ret_i |= _test_indirect_p_octs();
  ret_i |= _test_cat_octs_wide();

  if ( ret_i ) {
    fprintf(stderr, "test bytestream: failed\r\n");
    exit(1);
  }

  u3C.wag_h |= u3o_leak_crash;
  u3m_grab(u3_none);

  fprintf(stderr, "test bytestream: ok\r\n");
  return 0;
}
