/// @file

#include "ur.h"

#include <assert.h>
#include <inttypes.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
**  initialize helper for bitstream-writer tests.
*/
static void
_bsw_reinit(ur_bsw_t *bsw, uint64_t prev, uint64_t size)
{
  free(bsw->mem.start);
  ur_bsw_init(bsw, prev, size);
}

/*
**  start a bitstream-writer test at a bit offset.
*/
static void
_bsw_seek(ur_bsw_t *bsw, uint8_t off)
{
  while ( off-- ) {
    ur_bsw_bit(bsw, 0);
  }
}

/*
**  whole bytes written by a (memory) bitstream-writer.
*/
static uint64_t
_bsw_fill(ur_bsw_t *bsw)
{
  return (uint64_t)(bsw->cursor - bsw->mem.start);
}

/*
**  a byte written by a (memory) bitstream-writer, or the pending bits.
*/
static uint8_t
_bsw_peek(ur_bsw_t *bsw, uint64_t idx)
{
  uint64_t fill = _bsw_fill(bsw);

  return ( idx < fill )  ? bsw->mem.start[idx]
       : ( idx == fill ) ? (uint8_t)bsw->acc
       : 0;
}

/*
**  check bitstream-writer test invariants.
*/
static int
_bsw_bit_check(const char* cap, ur_bsw_t *bsw, uint8_t byt, uint8_t off)
{
  int ret = 1;

  if ( !ur_bsw_sane(bsw) ) {
    fprintf(stderr, "%s: insane off=%u fill=%" PRIu64 " bits=%" PRIu64 "\r\n",
                    cap, bsw->off, _bsw_fill(bsw), bsw->bits);
    ret = 0;
  }

  if ( byt != _bsw_peek(bsw, 0) ) {
    fprintf(stderr, "%s: bytes fail (%u, %u)\r\n", cap, byt, _bsw_peek(bsw, 0));
    ret = 0;
  }

  if ( off != bsw->off ) {
    fprintf(stderr, "%s: offset fail (%u, %u)\r\n", cap, off, bsw->off);
    ret = 0;
  }

  return ret;
}

/*
**  test 8 sequential writes of a set bit.
*/
static int
_test_bsw_bit_ones(void)
{
  int      ret = 1;
  ur_bsw_t bsw = {0};
  _bsw_reinit(&bsw, 1, 1);

  ret &= _bsw_bit_check("bsw ones init", &bsw, 0x0, 0);

  ur_bsw_bit(&bsw, 1);
  ret &= _bsw_bit_check("bsw ones a", &bsw, 0x1, 1);

  ur_bsw_bit(&bsw, 1);
  ret &= _bsw_bit_check("bsw ones b", &bsw, 0x3, 2);

  ur_bsw_bit(&bsw, 1);
  ret &= _bsw_bit_check("bsw ones c", &bsw, 0x7, 3);

  ur_bsw_bit(&bsw, 1);
  ret &= _bsw_bit_check("bsw ones d", &bsw, 0xf, 4);

  ur_bsw_bit(&bsw, 1);
  ret &= _bsw_bit_check("bsw ones e", &bsw, 0x1f, 5);

  ur_bsw_bit(&bsw, 1);
  ret &= _bsw_bit_check("bsw ones f", &bsw, 0x3f, 6);

  ur_bsw_bit(&bsw, 1);
  ret &= _bsw_bit_check("bsw ones g", &bsw, 0x7f, 7);

  ur_bsw_bit(&bsw, 1);
  ret &= _bsw_bit_check("bsw ones h", &bsw, 0xff, 0);

  free(bsw.mem.start);

  return ret;
}

/*
**  test 8 sequential writes of 1 null bit.
*/
static int
_test_bsw_bit_zeros(void)
{
  int      ret = 1;
  ur_bsw_t bsw = {0};
  _bsw_reinit(&bsw, 1, 1);

  ret &= _bsw_bit_check("bsw zeros init", &bsw, 0x0, 0);

  ur_bsw_bit(&bsw, 0);
  ret &= _bsw_bit_check("bsw zeros a", &bsw, 0x0, 1);

  ur_bsw_bit(&bsw, 0);
  ret &= _bsw_bit_check("bsw zeros b", &bsw, 0x0, 2);

  ur_bsw_bit(&bsw, 0);
  ret &= _bsw_bit_check("bsw zeros c", &bsw, 0x0, 3);

  ur_bsw_bit(&bsw, 0);
  ret &= _bsw_bit_check("bsw zeros d", &bsw, 0x0, 4);

  ur_bsw_bit(&bsw, 0);
  ret &= _bsw_bit_check("bsw zeros e", &bsw, 0x0, 5);

  ur_bsw_bit(&bsw, 0);
  ret &= _bsw_bit_check("bsw zeros f", &bsw, 0x0, 6);

  ur_bsw_bit(&bsw, 0);
  ret &= _bsw_bit_check("bsw zeros g", &bsw, 0x0, 7);

  ur_bsw_bit(&bsw, 0);
  ret &= _bsw_bit_check("bsw zeros h", &bsw, 0x0, 0);

  free(bsw.mem.start);

  return ret;
}

/*
**  test 8 sequential writes of alternating bits.
*/
static int
_test_bsw_bit_alt(void)
{
  int      ret = 1;
  ur_bsw_t bsw = {0};
  _bsw_reinit(&bsw, 1, 1);

  ret &= _bsw_bit_check("bsw alt init", &bsw, 0x0, 0);

  ur_bsw_bit(&bsw, 0);
  ret &= _bsw_bit_check("bsw alt a", &bsw, 0x0, 1);

  ur_bsw_bit(&bsw, 1);
  ret &= _bsw_bit_check("bsw alt b", &bsw, 0x2, 2);

  ur_bsw_bit(&bsw, 0);
  ret &= _bsw_bit_check("bsw alt c", &bsw, 0x2, 3);

  ur_bsw_bit(&bsw, 1);
  ret &= _bsw_bit_check("bsw alt d", &bsw, 0xa, 4);

  ur_bsw_bit(&bsw, 0);
  ret &= _bsw_bit_check("bsw alt e", &bsw, 0xa, 5);

  ur_bsw_bit(&bsw, 1);
  ret &= _bsw_bit_check("bsw alt f", &bsw, 0x2a, 6);

  ur_bsw_bit(&bsw, 0);
  ret &= _bsw_bit_check("bsw alt g", &bsw, 0x2a, 7);

  ur_bsw_bit(&bsw, 1);
  ret &= _bsw_bit_check("bsw alt h", &bsw, 0xaa, 0);

  free(bsw.mem.start);

  return ret;
}

static int
_test_bsw_bit(void)
{
  return _test_bsw_bit_ones()
       & _test_bsw_bit_zeros()
       & _test_bsw_bit_alt();
}

/*
**  subsequents bitstream-writer tests assume the correctnesss of
**  ur_bsw_bit(), and compare the output of a bit-at-a-time
**  "golden master" with that of the relevant, higher-level operation.
**
**    XX the "golden" master implementations shouldn't be in bitstream module,
**    as we don't intend to run them, but it's kind of weird implement them
**    in the test itself.
**
*/
static int
_bsw_cmp_check(const char* cap, uint8_t val, uint8_t off, uint8_t len, ur_bsw_t *a, ur_bsw_t *b)
{
  int ret = 1;

  if ( !ur_bsw_sane(a) ) {
    fprintf(stderr, "%s: val 0x%02x off %u, len %u: a insane off=%u fill=%" PRIu64 " bits=%" PRIu64 "\r\n",
                    cap, val, off, len, a->off, _bsw_fill(a), a->bits);
    ret = 0;
  }
  if ( !ur_bsw_sane(b) ) {
    fprintf(stderr, "%s: val 0x%02x off %u len %u: b insane off=%u fill=%" PRIu64 " bits=%" PRIu64 "\r\n",
                    cap, val, off, len, b->off, _bsw_fill(b), b->bits);
    ret = 0;
  }

  if ( a->off != b->off ) {
    fprintf(stderr, "%s: val 0x%02x off %u len %u: offset fail (%u, %u)\r\n",
                    cap, val, off, len, a->off, b->off);
    ret = 0;
  }

  if ( _bsw_fill(a) != _bsw_fill(b) ) {
    fprintf(stderr, "%s: val 0x%02x off %u len %u: fill fail (%" PRIu64 ", %" PRIu64 ")\r\n",
                    cap, val, off, len, _bsw_fill(a), _bsw_fill(b));
    ret = 0;
  }

  {
    uint64_t k, len_byt = _bsw_fill(a) + !!a->off;
    int    dif = 0;

    for ( k = 0; k < len_byt; k++ ) {
      dif |= _bsw_peek(a, k) ^ _bsw_peek(b, k);
    }

    if ( dif ) {
      fprintf(stderr, "%s: val 0x%02x off %u, len %u not equal off=%u fill=%" PRIu64 "\r\n",
                      cap, val, off, len, b->off, _bsw_fill(b));
      fprintf(stderr, "  a: { ");
      for ( k = 0; k < len_byt; k++ ) {
        fprintf(stderr, "%02x, ", _bsw_peek(a, k));
      }
      fprintf(stderr, "}\r\n");
      fprintf(stderr, "  b: { ");
      for ( k = 0; k < len_byt; k++ ) {
        fprintf(stderr, "%02x, ", _bsw_peek(b, k));
      }
      fprintf(stderr, "}\r\n");
      ret = 0;
    }
  }

  return ret;
}

/*
**  ur_bsw8 golden master
*/
static void
_bsw8_slow(ur_bsw_t *bsw, uint8_t len, uint8_t byt)
{
  len = ur_min(8, len);

  while ( len ) {
    ur_bsw_bit(bsw, byt);
    byt >>= 1;
    len--;
  }
}

/*
**  at varying offsets, write varying numbers of bits via
**  ur_bsw8 and master, comparing the result each time.
*/
static int
_test_bsw8_loop(const char* cap, uint8_t val)
{
  int    ret = 1;
  ur_bsw_t a = {0};
  ur_bsw_t b = {0};
  uint8_t i, j;

  for ( i = 0; i < 8; i++) {
    for ( j = 0; j <= 8; j++ ) {
      _bsw_reinit(&a, 1, 1);
      _bsw_reinit(&b, 1, 1);
      _bsw_seek(&a, i);
      _bsw_seek(&b, i);

      _bsw8_slow(&a, j, val);
      ur_bsw8(&b, j, val);

      ret &= _bsw_cmp_check(cap, val, i, j, &a, &b);
    }
  }

  free(a.mem.start);
  free(b.mem.start);

  return ret;
}

static int
_test_bsw8(void)
{
  return _test_bsw8_loop("bsw bits ones", 0xff)
       & _test_bsw8_loop("bsw bits zeros", 0x0)
       & _test_bsw8_loop("bsw bits alt 1", 0xaa)
       & _test_bsw8_loop("bsw bits alt 2", 0x55);
}

/*
**  ur_bsw32 golden master
*/
static void
_bsw32_slow(ur_bsw_t *bsw, uint8_t len, uint32_t val)
{
  len = ur_min(32, len);

  while ( len ) {
    ur_bsw_bit(bsw, val & 0xff);
    val >>= 1;
    len--;
  }
}

/*
**  at varying offsets, write varying numbers of bits via
**  ur_bsw32 and master, comparing the result each time.
*/
static int
_test_bsw32_loop(const char* cap, uint32_t val)
{
  int    ret = 1;
  ur_bsw_t a = {0};
  ur_bsw_t b = {0};
  uint8_t i, j;

  for ( i = 0; i < 8; i++) {
    for ( j = 0; j <= 32; j++ ) {
      _bsw_reinit(&a, 1, 1);
      _bsw_reinit(&b, 1, 1);
      _bsw_seek(&a, i);
      _bsw_seek(&b, i);

      _bsw32_slow(&a, j, val);
      ur_bsw32(&b, j, val);

      ret &= _bsw_cmp_check(cap, val, i, j, &a, &b);
    }
  }

  free(a.mem.start);
  free(b.mem.start);

  return ret;
}

static int
_test_bsw32(void)
{
  return _test_bsw32_loop("bsw 32 ones", 0xffffffff)
       & _test_bsw32_loop("bsw 32 zeros", 0x0)
       & _test_bsw32_loop("bsw 32 alt 1", 0xaaaaaaaa)
       & _test_bsw32_loop("bsw 32 alt 2", 0x55555555);
}

/*
**  ur_bsw64 golden master
*/
static void
_bsw64_slow(ur_bsw_t *bsw, uint8_t len, uint64_t val)
{
  len = ur_min(64, len);

  while ( len ) {
    ur_bsw_bit(bsw, val & 0xff);
    val >>= 1;
    len--;
  }
}

/*
**  at varying offsets, write varying numbers of bits via
**  ur_bsw64 and master, comparing the result each time.
*/
static int
_test_bsw64_loop(const char* cap, uint64_t val)
{
  int    ret = 1;
  ur_bsw_t a = {0};
  ur_bsw_t b = {0};
  uint8_t i, j;

  for ( i = 0; i < 8; i++) {
    for ( j = 0; j <= 64; j++ ) {
      _bsw_reinit(&a, 1, 1);
      _bsw_reinit(&b, 1, 1);
      _bsw_seek(&a, i);
      _bsw_seek(&b, i);

      _bsw64_slow(&a, j, val);
      ur_bsw64(&b, j, val);

      ret &= _bsw_cmp_check(cap, val, i, j, &a, &b);
    }
  }

  free(a.mem.start);
  free(b.mem.start);

  return ret;
}

static int
_test_bsw64(void)
{
  return _test_bsw64_loop("bsw 64 ones", 0xffffffffffffffffULL)
       & _test_bsw64_loop("bsw 64 zeros", 0x0ULL)
       & _test_bsw64_loop("bsw 64 alt 1", 0xaaaaaaaaaaaaaaaaULL)
       & _test_bsw64_loop("bsw 64 alt 2", 0x5555555555555555ULL);
}

/*
**  ur_bsw_bytes() golden master
*/
static void
_bsw_bytes_slow(ur_bsw_t *bsw, uint64_t len, uint8_t *byt)
{
  uint64_t i, len_byt = len >> 3;

  for ( i = 0; i < len_byt; i++ ) {
    _bsw8_slow(bsw, 8, byt[i]);
    len -= 8;
  }

  _bsw8_slow(bsw, len, byt[len_byt]);
}

/*
**  at varying offsets, write varying numbers of bits via
**  ur_bsw_bytes and master, comparing the result each time.
*/
static int
_test_bsw_bytes_loop(const char* cap, uint64_t len, uint8_t val)
{
  int    ret = 1;
  ur_bsw_t a = {0};
  ur_bsw_t b = {0};
  uint8_t i, j, *byt;
  uint64_t   len_bit = len << 3;

  byt = malloc(len);
  memset(byt, val, len);

  for ( i = 0; i < 8; i++) {
    for ( j = 0; j < len_bit; j++ ) {
      _bsw_reinit(&a, 1, 1);
      _bsw_reinit(&b, 1, 1);
      _bsw_seek(&a, i);
      _bsw_seek(&b, i);

      _bsw_bytes_slow(&a, j, byt);
      ur_bsw_bytes(&b, j, byt);

      ret &= _bsw_cmp_check(cap, val, i, j, &a, &b);
    }
  }

  free(byt);

  free(a.mem.start);
  free(b.mem.start);

  return ret;
}

static int
_test_bsw_bytes(void)
{
  return _test_bsw_bytes_loop("bsw bytes nought", 0, 0x0)
       & _test_bsw_bytes_loop("bsw bytes ones odd", 3, 0xff)
       & _test_bsw_bytes_loop("bsw bytes ones even", 4, 0xff)
       & _test_bsw_bytes_loop("bsw bytes zeros odd", 5, 0x0)
       & _test_bsw_bytes_loop("bsw bytes zeros even", 6, 0x0)
       & _test_bsw_bytes_loop("bsw bytes alt 1 odd", 7, 0xaa)
       & _test_bsw_bytes_loop("bsw bytes alt 1 even", 8, 0xaa)
       & _test_bsw_bytes_loop("bsw bytes alt 2 odd", 9, 0x55)
       & _test_bsw_bytes_loop("bsw bytes alt 2 even", 10, 0x55);
}

/*
**  ur_bsw_bex golden master
*/
static void
_bsw_bex_slow(ur_bsw_t *bsw, uint8_t n)
{
  while ( n >= 64 ) {
    _bsw64_slow(bsw, 64, 0);
    n -= 64;
  }

  _bsw64_slow(bsw, n + 1, 1ULL << n);
}

/*
**  at varying offsets, write varying numbers of bits via
**  ur_bsw_bex and master, comparing the result each time.
*/
static int
_test_bsw_bex()
{
  int    ret = 1;
  ur_bsw_t a = {0};
  ur_bsw_t b = {0};
  uint8_t  i;
  uint32_t j;

  for ( i = 0; i < 8; i++) {
    for ( j = 0; j < 256; j++ ) {
      _bsw_reinit(&a, 1, 1);
      _bsw_reinit(&b, 1, 1);
      _bsw_seek(&a, i);
      _bsw_seek(&b, i);

      _bsw_bex_slow(&a, j);
      ur_bsw_bex(&b, j);

      ret &= _bsw_cmp_check("bsw bex", j, i, j + 1, &a, &b);
    }
  }

  free(a.mem.start);
  free(b.mem.start);

  return ret;
}

static int
_test_bsw(void)
{
  return _test_bsw_bit()
       & _test_bsw8()
       & _test_bsw32()
       & _test_bsw64()
       & _test_bsw_bytes()
       & _test_bsw_bex();
}

/*
**  check bitstream-reader test invariants.
*/
/*
**  bits left in the input of a bitstream-reader.
*/
static uint64_t
_bsr_left(ur_bsr_t *bsr)
{
  return ( bsr->lim > bsr->bits ) ? bsr->lim - bsr->bits : 0;
}

/*
**  start a bitstream-reader test at a bit offset.
*/
static void
_bsr_at(ur_bsr_t *bsr, uint64_t len, const uint8_t *bytes, uint8_t off)
{
  ur_bsr_init(bsr, len, bytes);

  while ( off-- ) {
    ur_bsr_bit_any(bsr);
  }
}

static int
_bsr_bit_check(const char  *cap,
               ur_bsr_t    *bsr,
               uint8_t      off,
               uint64_t    bits,
               uint8_t      exp,
               uint8_t      val,
               ur_cue_res_e ser,
               ur_cue_res_e res)
{
  int ret = 1;

  if ( !ur_bsr_sane(bsr) ) {
    fprintf(stderr, "%s: insane off=%u left=%" PRIu64 " bits=%" PRIu64 "\r\n",
                    cap, (uint8_t)(bsr->bits & 7), _bsr_left(bsr), bsr->bits);
    ret = 0;
  }

  if ( ser != res ) {
    fprintf(stderr, "%s: res not equal (%s, %s) off=%u left=%" PRIu64 " byte=%02x bits=%" PRIu64 "\r\n",
                    cap, (ur_cue_good == ser) ? "good" : "gone",
                    (ur_cue_good == res) ? "good" : "gone",
                    (uint8_t)(bsr->bits & 7), _bsr_left(bsr), 0, bsr->bits);
    ret = 0;
  }

  if ( (ur_cue_good == res) && (exp != val) ) {
    fprintf(stderr, "%s: val not equal (%02x, %02x) off=%u left=%" PRIu64 " byte=%02x bits=%" PRIu64 "\r\n",
                    cap, exp, val, (uint8_t)(bsr->bits & 7), _bsr_left(bsr), 0, bsr->bits);
    ret = 0;
  }

  if ( bits != bsr->bits ) {
    fprintf(stderr, "%s: bits fail (%" PRIu64 ", %" PRIu64 ")\r\n", cap, bits, bsr->bits);
    ret = 0;
  }

  return ret;
}

/*
**  read a bit 8 times from a bitstream initialized to all ones,
**  checking invariants and result after each read.
*/
static int
_test_bsr_bit_ones(void)
{
  int          ret    = 1;
  uint8_t     ones[1] = { 0xff };
  ur_bsr_t     bsr;
  uint8_t      out;
  ur_cue_res_e res;

  ur_bsr_init(&bsr, sizeof(ones), ones);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 1", &bsr, 1, 1, ur_cue_good, res, 1, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 2", &bsr, 2, 2, ur_cue_good, res, 1, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 3", &bsr, 3, 3, ur_cue_good, res, 1, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 4", &bsr, 4, 4, ur_cue_good, res, 1, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 5", &bsr, 5, 5, ur_cue_good, res, 1, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 6", &bsr, 6, 6, ur_cue_good, res, 1, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 7", &bsr, 7, 7, ur_cue_good, res, 1, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 8", &bsr, 0, 8, ur_cue_good, res, 1, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 9", &bsr, 0, 8, ur_cue_gone, res, 0, 0);

  return ret;
}

/*
**  read a bit 8 times from a bitstream initialized to all zeros,
**  checking invariants and result after each read.
*/
static int
_test_bsr_bit_zeros(void)
{
  int          ret    = 1;
  uint8_t     ones[1] = { 0x0 };
  ur_bsr_t     bsr;
  uint8_t      out;
  ur_cue_res_e res;

  ur_bsr_init(&bsr, sizeof(ones), ones);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 1", &bsr, 1, 1, ur_cue_good, res, 0, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 2", &bsr, 2, 2, ur_cue_good, res, 0, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 3", &bsr, 3, 3, ur_cue_good, res, 0, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 4", &bsr, 4, 4, ur_cue_good, res, 0, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 5", &bsr, 5, 5, ur_cue_good, res, 0, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 6", &bsr, 6, 6, ur_cue_good, res, 0, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 7", &bsr, 7, 7, ur_cue_good, res, 0, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 8", &bsr, 0, 8, ur_cue_good, res, 0, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 9", &bsr, 0, 8, ur_cue_gone, res, 0, 0);

  return ret;
}

/*
**  read a bit 8 times from a bitstream initialized to alternating zeros and ones,
**  checking invariants and result after each read.
*/
static int
_test_bsr_bit_alt(void)
{
  int          ret    = 1;
  uint8_t     ones[1] = { 0xaa };
  ur_bsr_t     bsr;
  uint8_t      out;
  ur_cue_res_e res;

  ur_bsr_init(&bsr, sizeof(ones), ones);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 1", &bsr, 1, 1, ur_cue_good, res, 0, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 2", &bsr, 2, 2, ur_cue_good, res, 1, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 3", &bsr, 3, 3, ur_cue_good, res, 0, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 4", &bsr, 4, 4, ur_cue_good, res, 1, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 5", &bsr, 5, 5, ur_cue_good, res, 0, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 6", &bsr, 6, 6, ur_cue_good, res, 1, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 7", &bsr, 7, 7, ur_cue_good, res, 0, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 8", &bsr, 0, 8, ur_cue_good, res, 1, out);

  res  = ur_bsr_bit(&bsr, &out);
  ret &= _bsr_bit_check("bsr bit ones 9", &bsr, 0, 8, ur_cue_gone, res, 0, 0);

  return ret;
}

static int
_test_bsr_bit(void)
{
  return _test_bsr_bit_ones()
       & _test_bsr_bit_zeros()
       & _test_bsr_bit_alt();
}

/*
**  check bitstream-reader test invariants, after (maybe) reading
**  of the end of the stream.
*/
static int
_bsr_bit_any_check(const char* cap, ur_bsr_t *bsr, uint8_t off, uint64_t bits, uint8_t exp, uint8_t val)
{
  int ret = 1;

  if ( !ur_bsr_sane(bsr) ) {
    fprintf(stderr, "%s: insane off=%u left=%" PRIu64 " bits=%" PRIu64 "\r\n",
                    cap, (uint8_t)(bsr->bits & 7), _bsr_left(bsr), bsr->bits);
    ret = 0;
  }

  if ( exp != val ) {
    fprintf(stderr, "%s: not equal (%02x, %02x) off=%u left=%" PRIu64 " byte=%02x bits=%" PRIu64 "\r\n",
                    cap, exp, val, (uint8_t)(bsr->bits & 7), _bsr_left(bsr), 0, bsr->bits);
    ret = 0;
  }

  if ( bits != bsr->bits ) {
    fprintf(stderr, "%s: bits fail (%" PRIu64 ", %" PRIu64 ")\r\n", cap, bits, bsr->bits);
    ret = 0;
  }

  return ret;
}

/*
**  read a bit 17 times from a bitstream initialized to 8 ones,
**  checking invariants and result after each read.
*/
static int
_test_bsr_bit_any_ones(void)
{
  int      ret     = 1;
  uint8_t  ones[1] = { 0xff };
  ur_bsr_t bsr;
  uint8_t  out;

  ur_bsr_init(&bsr, sizeof(ones), ones);

  ret &= _bsr_bit_any_check("bsr bit-any ones init", &bsr, 0, 0, 0, 0);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones 1", &bsr, 1, 1, 1, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones 2", &bsr, 2, 2, 1, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones 3", &bsr, 3, 3, 1, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones 4", &bsr, 4, 4, 1, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones 5", &bsr, 5, 5, 1, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones 6", &bsr, 6, 6, 1, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones 7", &bsr, 7, 7, 1, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones 8", &bsr, 0, 8, 1, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones off 9", &bsr, 0, 9, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones off 10", &bsr, 0, 10, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones off 11", &bsr, 0, 11, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones off 12", &bsr, 0, 12, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones off 13", &bsr, 0, 13, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones off 14", &bsr, 0, 14, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones off 15", &bsr, 0, 15, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones off 16", &bsr, 0, 16, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any ones off 17", &bsr, 0, 17, 0, out);

  return ret;
}

/*
**  read a bit 17 times from a bitstream initialized to 8 zeros,
**  checking invariants and result after each read.
*/
static int
_test_bsr_bit_any_zeros(void)
{
  int      ret     = 1;
  uint8_t  ones[1] = { 0x0 };
  ur_bsr_t bsr;
  uint8_t  out;

  ur_bsr_init(&bsr, sizeof(ones), ones);

  ret &= _bsr_bit_any_check("bsr bit-any zeros init", &bsr, 0, 0, 0, 0);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros 1", &bsr, 1, 1, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros 2", &bsr, 2, 2, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros 3", &bsr, 3, 3, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros 4", &bsr, 4, 4, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros 5", &bsr, 5, 5, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros 6", &bsr, 6, 6, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros 7", &bsr, 7, 7, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros 8", &bsr, 0, 8, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros off 9", &bsr, 0, 9, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros off 10", &bsr, 0, 10, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros off 11", &bsr, 0, 11, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros off 12", &bsr, 0, 12, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros off 13", &bsr, 0, 13, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros off 14", &bsr, 0, 14, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros off 15", &bsr, 0, 15, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros off 16", &bsr, 0, 16, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any zeros off 17", &bsr, 0, 17, 0, out);

  return ret;
}

/*
**  read a bit 17 times from a bitstream initialized to 8 bits of alternating,
**  ones and zeros, checking invariants and result after each read.
*/
static int
_test_bsr_bit_any_alt(void)
{
  int      ret     = 1;
  uint8_t  ones[1] = { 0xaa };
  ur_bsr_t bsr;
  uint8_t  out;

  ur_bsr_init(&bsr, sizeof(ones), ones);

  ret &= _bsr_bit_any_check("bsr bit-any alt init", &bsr, 0, 0, 0, 0);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt 1", &bsr, 1, 1, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt 2", &bsr, 2, 2, 1, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt 3", &bsr, 3, 3, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt 4", &bsr, 4, 4, 1, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt 5", &bsr, 5, 5, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt 6", &bsr, 6, 6, 1, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt 7", &bsr, 7, 7, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt 8", &bsr, 0, 8, 1, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt off 9", &bsr, 0, 9, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt off 10", &bsr, 0, 10, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt off 11", &bsr, 0, 11, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt off 12", &bsr, 0, 12, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt off 13", &bsr, 0, 13, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt off 14", &bsr, 0, 14, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt off 15", &bsr, 0, 15, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt off 16", &bsr, 0, 16, 0, out);

  out = ur_bsr_bit_any(&bsr);
  ret &= _bsr_bit_any_check("bsr bit-any alt off 17", &bsr, 0, 17, 0, out);

  return ret;
}

static int
_test_bsr_bit_any(void)
{
  return _test_bsr_bit_any_ones()
       & _test_bsr_bit_any_zeros()
       & _test_bsr_bit_any_alt();
}

/*
**  subsequents bitstream-reader tests assume the correctnesss of
**  ur_bsr_bit_any(), and compare the output of a bit-at-a-time
**  "golden master" with that of the relevant, higher-level operation.
**
**    XX the "golden" master implementations shouldn't be in bitstream module,
**    as we don't intend to run them, but it's kind of weird implement them
**    in the test itself.
**
*/
static int
_bsr_cmp_any_check(const char* cap, uint8_t off, uint8_t len, ur_bsr_t *a, ur_bsr_t *b)
{
  int ret = 1;

  if ( !ur_bsr_sane(a) ) {
    fprintf(stderr, "%s: off %u, len %u a insane off=%u left=%" PRIu64 " bits=%" PRIu64 "\r\n",
                    cap, off, len, (uint8_t)(a->bits & 7), _bsr_left(a), a->bits);
    ret = 0;
  }

  if ( !ur_bsr_sane(b) ) {
    fprintf(stderr, "%s: off %u, len %u a insane off=%u left=%" PRIu64 " bits=%" PRIu64 "\r\n",
                    cap, off, len, (uint8_t)(b->bits & 7), _bsr_left(b), b->bits);
    ret = 0;
  }

  if ( a->bits != b->bits ) {
    fprintf(stderr, "%s: off %u len %u: bits fail (%" PRIu64 ", %" PRIu64 ")\r\n",
                    cap, off, len, a->bits, b->bits);
    ret = 0;
  }

  return ret;
}

/*
**  ur_bsr8_any golden master
*/
static uint8_t
_bsr8_any_slow(ur_bsr_t *bsr, uint8_t len)
{
  uint8_t i, out = 0;

  len = ur_min(8, len);

  for ( i = 0; i < len; i++ ) {
    out ^= ur_bsr_bit_any(bsr) << i;
  }

  return out;
}

/*
**  from a bitstream-reader initialized with varying values/lengths/offsets,
**  read a varying numbers of bits via ur_bsr8_any and master, comparing
**  the results and respective states each time.
*/
static int
_test_bsr8_loop(const char *cap, uint8_t len, uint8_t val)
{
  int         ret = 1;
  uint8_t *bytes;
  ur_bsr_t a, b;
  uint8_t  c, d, i, j;

  bytes = malloc(len);
  memset(bytes, val, len);

  for ( i = 0; i < 8; i++) {
    for ( j = 0; j <= 8; j++ ) {
      _bsr_at(&a, len, bytes, i);
      _bsr_at(&b, len, bytes, i);

      c = _bsr8_any_slow(&a, j);
      d = ur_bsr8_any(&b, j);

      ret &= _bsr_cmp_any_check(cap, i, j, &a, &b);

      if ( c != d ) {
        fprintf(stderr, "%s: off %u, len %u not equal (%02x, %02x) off=%u left=%" PRIu64 " byte=%02x bits=%" PRIu64 "\r\n",
                        cap, i, j, c, d, (uint8_t)(b.bits & 7), _bsr_left(&b), 0, b.bits);
        ret = 0;
      }
    }
  }

  free(bytes);

  return ret;
}

static int
_test_bsr8(void)
{
  return _test_bsr8_loop("bsr8 ones 1", 1, 0xff)
       & _test_bsr8_loop("bsr8 ones 2", 2, 0xff)
       & _test_bsr8_loop("bsr8 zeros 1", 1, 0x0)
       & _test_bsr8_loop("bsr8 zeros 2", 2, 0x0)
       & _test_bsr8_loop("bsr8 alt-1 1", 1, 0xaa)
       & _test_bsr8_loop("bsr8 alt-1 2", 2, 0xaa)
       & _test_bsr8_loop("bsr8 alt-2 1", 1, 0x55)
       & _test_bsr8_loop("bsr8 alt-2 2", 2, 0x55);
}

/*
**  ur_bsr32_any golden master
*/
static uint32_t
_bsr32_any_slow(ur_bsr_t *bsr, uint8_t len)
{
  uint32_t out = 0;
  uint8_t    i;

  len = ur_min(32, len);

  for ( i = 0; i < len; i++ ) {
    out ^= (uint32_t)ur_bsr_bit_any(bsr) << i;
  }

  return out;
}

/*
**  from a bitstream-reader initialized with varying values/lengths/offsets,
**  read a varying numbers of bits via ur_bsr32_any and master, comparing
**  the results and respective states each time.
*/
static int
_test_bsr32_loop(const char *cap, uint8_t len, uint8_t val)
{
  int         ret = 1;
  uint8_t *bytes;
  ur_bsr_t a, b;
  uint32_t c, d;
  uint8_t  i, j;

  bytes = malloc(len);
  memset(bytes, val, len);

  for ( i = 0; i < 8; i++) {
    for ( j = 0; j <= 32; j++ ) {
      _bsr_at(&a, len, bytes, i);
      _bsr_at(&b, len, bytes, i);

      c = _bsr32_any_slow(&a, j);
      d = ur_bsr32_any(&b, j);

      ret &= _bsr_cmp_any_check(cap, i, j, &a, &b);

      if ( c != d ) {
        fprintf(stderr, "%s: off %u, len %u not equal (%08x, %08x) off=%u left=%" PRIu64 " byte=%02x bits=%" PRIu64 "\r\n",
                        cap, i, j, c, d, (uint8_t)(b.bits & 7), _bsr_left(&b), 0, b.bits);
        ret = 0;
      }
    }
  }

  free(bytes);

  return ret;
}

static int
_test_bsr32(void)
{
  return _test_bsr32_loop("bsr32 ones 1", 1, 0xff)
       & _test_bsr32_loop("bsr32 ones 2", 2, 0xff)
       & _test_bsr32_loop("bsr32 ones 3", 3, 0xff)
       & _test_bsr32_loop("bsr32 ones 4", 4, 0xff)
       & _test_bsr32_loop("bsr32 zeros 1", 1, 0x0)
       & _test_bsr32_loop("bsr32 zeros 2", 2, 0x0)
       & _test_bsr32_loop("bsr32 zeros 3", 3, 0x0)
       & _test_bsr32_loop("bsr32 zeros 4", 4, 0x0)
       & _test_bsr32_loop("bsr32 alt-1 1", 1, 0xaa)
       & _test_bsr32_loop("bsr32 alt-1 2", 2, 0xaa)
       & _test_bsr32_loop("bsr32 alt-1 3", 3, 0xaa)
       & _test_bsr32_loop("bsr32 alt-1 4", 4, 0xaa)
       & _test_bsr32_loop("bsr32 alt-2 1", 1, 0x55)
       & _test_bsr32_loop("bsr32 alt-2 2", 2, 0x55)
       & _test_bsr32_loop("bsr32 alt-2 3", 3, 0x55)
       & _test_bsr32_loop("bsr32 alt-2 4", 4, 0x55);
}

/*
**  ur_bsr64_any golden master
*/
static uint64_t
_bsr64_any_slow(ur_bsr_t *bsr, uint8_t len)
{
  uint64_t out = 0;
  uint8_t    i;

  len = ur_min(64, len);

  for ( i = 0; i < len; i++ ) {
    out ^= (uint64_t)ur_bsr_bit_any(bsr) << i;
  }

  return out;
}

/*
**  from a bitstream-reader initialized with varying values/lengths/offsets,
**  read a varying numbers of bits via ur_bsr64_any and master, comparing
**  the results and respective states each time.
*/
static int
_test_bsr64_loop(const char *cap, uint8_t len, uint8_t val)
{
  int         ret = 1;
  uint8_t *bytes;
  ur_bsr_t a, b;
  uint64_t c, d;
  uint8_t  i, j;

  bytes = malloc(len);
  memset(bytes, val, len);

  for ( i = 0; i < 8; i++) {
    for ( j = 0; j <= 64; j++ ) {
      _bsr_at(&a, len, bytes, i);
      _bsr_at(&b, len, bytes, i);

      c = _bsr64_any_slow(&a, j);
      d = ur_bsr64_any(&b, j);

      ret &= _bsr_cmp_any_check(cap, i, j, &a, &b);

      if ( c != d ) {
        fprintf(stderr, "%s: off %u, len %u not equal (%016" PRIx64", %016" PRIx64") off=%u left=%" PRIu64 " byte=%02x bits=%" PRIu64 "\r\n",
                        cap, i, j, c, d, (uint8_t)(b.bits & 7), _bsr_left(&b), 0, b.bits);
        ret = 0;
      }
    }
  }

  free(bytes);

  return ret;
}

static int
_test_bsr64(void)
{
  return _test_bsr64_loop("bsr64 ones 1", 1, 0xff)
       & _test_bsr64_loop("bsr64 ones 2", 2, 0xff)
       & _test_bsr64_loop("bsr64 ones 3", 3, 0xff)
       & _test_bsr64_loop("bsr64 ones 4", 4, 0xff)
       & _test_bsr64_loop("bsr64 ones 5", 5, 0xff)
       & _test_bsr64_loop("bsr64 ones 6", 6, 0xff)
       & _test_bsr64_loop("bsr64 ones 7", 7, 0xff)
       & _test_bsr64_loop("bsr64 ones 8", 8, 0xff)
       & _test_bsr64_loop("bsr64 zeros 1", 1, 0x0)
       & _test_bsr64_loop("bsr64 zeros 2", 2, 0x0)
       & _test_bsr64_loop("bsr64 zeros 3", 3, 0x0)
       & _test_bsr64_loop("bsr64 zeros 4", 4, 0x0)
       & _test_bsr64_loop("bsr64 zeros 5", 5, 0x0)
       & _test_bsr64_loop("bsr64 zeros 6", 6, 0x0)
       & _test_bsr64_loop("bsr64 zeros 7", 7, 0x0)
       & _test_bsr64_loop("bsr64 zeros 8", 8, 0x0)
       & _test_bsr64_loop("bsr64 alt-1 1", 1, 0xaa)
       & _test_bsr64_loop("bsr64 alt-1 2", 2, 0xaa)
       & _test_bsr64_loop("bsr64 alt-1 3", 3, 0xaa)
       & _test_bsr64_loop("bsr64 alt-1 4", 4, 0xaa)
       & _test_bsr64_loop("bsr64 alt-1 5", 5, 0xaa)
       & _test_bsr64_loop("bsr64 alt-1 6", 6, 0xaa)
       & _test_bsr64_loop("bsr64 alt-1 7", 7, 0xaa)
       & _test_bsr64_loop("bsr64 alt-1 8", 8, 0xaa)
       & _test_bsr64_loop("bsr64 alt-2 1", 1, 0x55)
       & _test_bsr64_loop("bsr64 alt-2 2", 2, 0x55)
       & _test_bsr64_loop("bsr64 alt-2 3", 3, 0x55)
       & _test_bsr64_loop("bsr64 alt-2 4", 4, 0x55)
       & _test_bsr64_loop("bsr64 alt-2 5", 5, 0x55)
       & _test_bsr64_loop("bsr64 alt-2 6", 6, 0x55)
       & _test_bsr64_loop("bsr64 alt-2 7", 7, 0x55)
       & _test_bsr64_loop("bsr64 alt-2 8", 8, 0x55);
}

/*
**  ur_bsr_bytes_any golden master
*/
static void
_bsr_bytes_any_slow(ur_bsr_t *bsr, uint64_t len, uint8_t *out)
{
  uint64_t i, len_byt = len >> 3, len_bit = ur_mask_3(len);

  for ( i = 0; i < len_byt; i++ ) {
    out[i] = _bsr8_any_slow(bsr, 8);
  }

  if ( len_bit ) {
    out[len_byt] = _bsr8_any_slow(bsr, len_bit);
  }
}

/*
**  from a bitstream-reader initialized with varying values/lengths/offsets,
**  read a varying numbers of bits via ur_bsr_bytes_any and master, comparing
**  the results and respective states each time.
*/
static int
_test_bsr_bytes_any_loop(const char *cap, uint8_t len, uint8_t val)
{
  int        ret = 1;
  uint64_t   max = (len << 3) + 7;
  ur_bsr_t  a, b;
  uint8_t *bytes, *c, *d;
  uint8_t   i, j, k;

  c     = malloc(1 + len);
  d     = malloc(1 + len);
  bytes = malloc(len);
  memset(bytes, val, len);

  for ( i = 0; i < 8; i++) {
    for ( j = 1; j <= max; j++ ) {
      _bsr_at(&a, len, bytes, i);
      _bsr_at(&b, len, bytes, i);
      memset(c, 0x0, len);
      memset(d, 0x0, len);

      _bsr_bytes_any_slow(&a, j, c);
      ur_bsr_bytes_any(&b, j, d);

      ret &= _bsr_cmp_any_check(cap, i, j, &a, &b);

      if ( memcmp(c, d, len) ) {
        fprintf(stderr, "%s: off %u, len %u not equal off=%u left=%" PRIu64 " bits=%" PRIu64 "\r\n",
                        cap, i, j, (uint8_t)(b.bits & 7), _bsr_left(&b), b.bits);
        fprintf(stderr, "  a: { ");
        for ( k = 0; k < len; k++ ) {
          fprintf(stderr, "%02x, ", c[k]);
        }
        fprintf(stderr, "}\r\n");
        fprintf(stderr, "  b: { ");
        for ( k = 0; k < len; k++ ) {
          fprintf(stderr, "%02x, ", d[k]);
        }
        fprintf(stderr, "}\r\n");
        ret = 0;
      }
    }
  }

  free(bytes);
  free(d);
  free(c);

  return ret;
}

static int
_test_bsr_bytes_any(void)
{
  return _test_bsr_bytes_any_loop("bsr bytes nought", 0, 0x0)
       & _test_bsr_bytes_any_loop("bsr bytes ones odd", 3, 0xff)
       & _test_bsr_bytes_any_loop("bsr bytes ones even", 4, 0xff)
       & _test_bsr_bytes_any_loop("bsr bytes zeros odd", 5, 0x0)
       & _test_bsr_bytes_any_loop("bsr bytes zeros even", 6, 0x0)
       & _test_bsr_bytes_any_loop("bsr bytes alt 1 odd", 7, 0xaa)
       & _test_bsr_bytes_any_loop("bsr bytes alt 1 even", 8, 0xaa)
       & _test_bsr_bytes_any_loop("bsr bytes alt 2 odd", 9, 0x55)
       & _test_bsr_bytes_any_loop("bsr bytes alt 2 even", 10, 0x55);
}

/*
**  from a bitstream-reader initialized with varying values/lengths/offsets,
**  skip a varying numbers of bits via ur_bsr_skip_any and read the same via
**  ur_bsr_bytes_any master, comparing the respective states each time.
*/
static int
_test_bsr_skip_any_loop(const char *cap, uint8_t len, uint8_t val)
{
  int        ret = 1;
  uint64_t   max = (len << 3) + 7;
  ur_bsr_t  a, b;
  uint8_t *bytes, *c;
  uint8_t   i, j;

  c     = malloc(1 + len);
  bytes = malloc(len);
  memset(bytes, val, len);

  for ( i = 0; i < 8; i++) {
    for ( j = 1; j <= max; j++ ) {
      _bsr_at(&a, len, bytes, i);
      _bsr_at(&b, len, bytes, i);
      memset(c, 0x0, len);

      _bsr_bytes_any_slow(&a, j, c);
      ur_bsr_skip_any(&b, j);

      ret &= _bsr_cmp_any_check(cap, i, j, &a, &b);
    }
  }

  free(bytes);
  free(c);

  return ret;
}

static int
_test_bsr_skip_any(void)
{
  return _test_bsr_skip_any_loop("bsr skip nought", 0, 0x0)
       & _test_bsr_skip_any_loop("bsr skip ones odd", 3, 0xff)
       & _test_bsr_skip_any_loop("bsr skip ones even", 4, 0xff)
       & _test_bsr_skip_any_loop("bsr skip zeros odd", 5, 0x0)
       & _test_bsr_skip_any_loop("bsr skip zeros even", 6, 0x0)
       & _test_bsr_skip_any_loop("bsr skip alt 1 odd", 7, 0xaa)
       & _test_bsr_skip_any_loop("bsr skip alt 1 even", 8, 0xaa)
       & _test_bsr_skip_any_loop("bsr skip alt 2 odd", 9, 0x55)
       & _test_bsr_skip_any_loop("bsr skip alt 2 even", 10, 0x55);
}

/*
**  compare the result and state of two reads (that were not permitted
**  to read past the end of the stream).
*/
static int
_bsr_cmp_check(const char* cap,
               uint8_t     off,
               uint8_t     len,
               ur_bsr_t     *a,
               ur_bsr_t     *b,
               uint8_t       c,
               uint8_t       d,
               ur_cue_res_e  e,
               ur_cue_res_e  f)
{
  int ret = 1;

  if ( !ur_bsr_sane(a) ) {
    fprintf(stderr, "%s: off %u, len %u a insane off=%u left=%" PRIu64 " bits=%" PRIu64 "\r\n",
                    cap, off, len, (uint8_t)(a->bits & 7), _bsr_left(a), a->bits);
    ret = 0;
  }

  if ( !ur_bsr_sane(b) ) {
    fprintf(stderr, "%s: off %u, len %u a insane off=%u left=%" PRIu64 " bits=%" PRIu64 "\r\n",
                    cap, off, len, (uint8_t)(b->bits & 7), _bsr_left(b), b->bits);
    ret = 0;
  }

  if ( e != f ) {
    fprintf(stderr, "%s: off %u, len %u ret not equal (%s, %s) off=%u left=%" PRIu64 " bits=%" PRIu64 "\r\n",
                    cap, off, len,
                    (ur_cue_good == e) ? "good" : "gone",
                    (ur_cue_good == f) ? "good" : "gone",
                    (uint8_t)(b->bits & 7), _bsr_left(b), b->bits);
    ret = 0;
  }

  if ( (ur_cue_good == e) && (c != d) ) {
    fprintf(stderr, "%s: off %u, len %u val not equal (%02x, %02x) off=%u left=%" PRIu64 " bits=%" PRIu64 "\r\n",
                    cap, off, len, c, d, (uint8_t)(b->bits & 7), _bsr_left(b), b->bits);
    ret = 0;
  }

  if ( a->bits != b->bits ) {
    fprintf(stderr, "%s: off %u len %u: bits fail (%" PRIu64 ", %" PRIu64 ")\r\n",
                    cap, off, len, a->bits, b->bits);
    ret = 0;
  }


  return ret;
}

/*
**  ur_bsr_log golden master
*/
static ur_cue_res_e
_bsr_log_slow(ur_bsr_t *bsr, uint8_t *out)
{
  ur_cue_res_e res;
  uint8_t   bit, i = 0;

  do {
    if ( ur_cue_good != (res = ur_bsr_bit(bsr, &bit)) ) {
      return res;
    }
    else if ( bit ) {
      *out = i;
      return ur_cue_good;
    }
  }
  while ( ++i );

  return ur_cue_meme;
}

/*
**  from a bitstream-reader initialized with varying values/lengths/offsets,
**  read a varying numbers of bits via ur_bsr_log and master, comparing
**  the results and respective states each time.
*/
static int
_test_bsr_log_loop(const char *cap, uint8_t len, uint8_t val)
{
  int          ret = 1;
  ur_bsr_t    a, b;
  uint8_t    *bytes, c, d;
  uint8_t     i, j;
  ur_cue_res_e   e, f;

  bytes = malloc(len);

  for ( i = 0; i < 8; i++) {
    for ( j = 0; j < len; j++ ) {
      memset(bytes, 0x0, j);
      memset(bytes + j, val, len - j);

      _bsr_at(&a, len, bytes, i);
      _bsr_at(&b, len, bytes, i);

      e = _bsr_log_slow(&a, &c);
      f = ur_bsr_log(&b, &d);

      ret &= _bsr_cmp_check(cap, i, j, &a, &b, c, d, e, f);
    }
  }

  free(bytes);

  return ret;
}

static int
_test_bsr_log(void)
{
  int ret = _test_bsr_log_loop("bsr log nought", 0, 0x0)
          & _test_bsr_log_loop("bsr log ones odd", 3, 0xff)
          & _test_bsr_log_loop("bsr log ones even", 4, 0xff)
          & _test_bsr_log_loop("bsr log ones big", 50, 0xff)
          & _test_bsr_log_loop("bsr log zeros odd", 5, 0x0)
          & _test_bsr_log_loop("bsr log zeros even", 6, 0x0)
          & _test_bsr_log_loop("bsr log zeros big", 50, 0x0);

  {
    uint8_t i, j = 5;
    char  cap[1024];

    for ( i = 0; i < 8; i++ ) {
      snprintf(cap, 1000, "bsr log 1<<%u odd", i);
      ret &= _test_bsr_log_loop((const char*)cap, j++, 0x1 << i);

      snprintf(cap, 1000, "bsr log 1<<%u even", i);
      ret &= _test_bsr_log_loop((const char*)cap, j++, 0x1 << i);

      snprintf(cap, 1000, "bsr log 1<<%u big", i);
      ret &= _test_bsr_log_loop((const char*)cap, 50, 0x1 << i);
    }
  }

  return ret;
}

/*
**  L1 (SECURITY-AUDIT): ur_bsr_log over-reads one byte past the buffer.
**
**  In the zero-skip loop `byt = b[++skip]` runs *before* the `skip == left`
**  bounds test, so when skip reaches `left` it reads b[left] (one past the
**  end). With an all-zero buffer of length `left`, the loop scans forward
**  until it falls off the end.
**
**  A 1-byte over-read won't fault on an ordinary heap buffer, so we place the
**  buffer flush against the end of a mapped page followed by a PROT_NONE
**  guard page: the read of b[left] then lands in the guard page and faults
**  deterministically. The fix must return ur_cue_gone without dereferencing
**  b[left]. (POSIX only; skipped elsewhere.)
*/
#if defined(__unix__) || (defined(__APPLE__) && defined(__MACH__))
#include <sys/mman.h>
#include <unistd.h>

static int
_test_bsr_log_oob(void)
{
  long     pag_i = sysconf(_SC_PAGESIZE);
  size_t   pag_z = (pag_i > 0) ? (size_t)pag_i : 4096;
  uint64_t len   = 4;

  //  two pages; make the second inaccessible
  //
  uint8_t* map = (uint8_t*)mmap(NULL, 2 * pag_z, PROT_READ | PROT_WRITE,
                                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if ( MAP_FAILED == map ) {
    fprintf(stderr, "bsr log oob: mmap failed; skipping\r\n");
    return 1;
  }
  if ( 0 != mprotect(map + pag_z, pag_z, PROT_NONE) ) {
    fprintf(stderr, "bsr log oob: mprotect failed; skipping\r\n");
    munmap(map, 2 * pag_z);
    return 1;
  }

  //  buffer's last byte is the last byte of the first page;
  //  b[len] therefore lands in the guard page
  //
  uint8_t* byt = map + pag_z - len;
  memset(byt, 0, len);  // all-zero: log loop never finds a set bit, scans off end

  ur_bsr_t     bsr;
  ur_bsr_init(&bsr, len, byt);

  uint8_t      out = 0;
  ur_cue_res_e res = ur_bsr_log(&bsr, &out);

  munmap(map, 2 * pag_z);

  if ( ur_cue_gone != res ) {
    fprintf(stderr, "\033[31mbsr log oob: expected ur_cue_gone\033[0m\r\n");
    return 0;
  }

  return 1;
}
#else
static int
_test_bsr_log_oob(void)
{
  return 1;  // guard-page technique is POSIX-only
}
#endif

/*
**  ur_bsr_tag golden master
*/
static ur_cue_res_e
_bsr_tag_slow(ur_bsr_t *bsr, ur_cue_tag_e *out)
{
  ur_cue_res_e res;
  uint8_t      bit;

  if ( ur_cue_good != (res = ur_bsr_bit(bsr, &bit)) ) {
    return res;
  }
  else if ( 0 == bit ) {
    *out = ur_jam_atom;
    return ur_cue_good;
  }
  else if ( ur_cue_good != (res = ur_bsr_bit(bsr, &bit)) ) {
    return res;
  }

  *out = ( 0 == bit ) ? ur_jam_cell : ur_jam_back;
  return ur_cue_good;
}

/*
**  from a bitstream-reader initialized with varying values/lengths/offsets,
**  read a jam type tag via ur_bsr_tag and master, comparing the results and
**  respective states each time.
*/
static int
_test_bsr_tag_loop(const char *cap, uint8_t len, uint8_t val)
{
  int           ret = 1;
  ur_bsr_t     a, b;
  uint8_t    *bytes;
  ur_cue_tag_e c, d;
  uint8_t      i, j;
  ur_cue_res_e    e, f;

  bytes = malloc(len);

  for ( i = 0; i < 8; i++) {
    for ( j = 0; j < len; j++ ) {
      memset(bytes, 0x0, j);
      memset(bytes + j, val, len - j);

      _bsr_at(&a, len, bytes, i);
      _bsr_at(&b, len, bytes, i);

      e = _bsr_tag_slow(&a, &c);
      f = ur_bsr_tag(&b, &d);

      ret &= _bsr_cmp_check(cap, i, j, &a, &b, c, d, e, f);
    }
  }

  free(bytes);

  return ret;
}

static int
_test_bsr_tag(void)
{
  return _test_bsr_tag_loop("bsr tag nought", 0, 0x0)
       & _test_bsr_tag_loop("bsr tag ones 1", 1, 0xff)
       & _test_bsr_tag_loop("bsr tag ones 2", 2, 0xff)
       & _test_bsr_tag_loop("bsr tag zeros 1", 1, 0x0)
       & _test_bsr_tag_loop("bsr tag zeros 2", 2, 0x0)
       & _test_bsr_tag_loop("bsr tag alt-1 1", 1, 0xaa)
       & _test_bsr_tag_loop("bsr tag alt-1 2", 2, 0xaa)
       & _test_bsr_tag_loop("bsr tag alt-2 1", 1, 0x55)
       & _test_bsr_tag_loop("bsr tag alt-2 2", 2, 0x55);
}

static int
_test_bsr(void)
{
  return _test_bsr_bit()
       & _test_bsr_bit_any()
       & _test_bsr_bytes_any()
       & _test_bsr_skip_any()
       & _test_bsr8()
       & _test_bsr32()
       & _test_bsr64()
       & _test_bsr_log()
       & _test_bsr_log_oob()
       & _test_bsr_tag();
}

static int
_test_jam_spec(const char    *cap,
               ur_root_t       *r,
               ur_nref        ref,
               size_t         len,
               const uint8_t *res)
{
  uint64_t   i, out_len;
  uint8_t *out;
  int      ret;

  ur_jam(r, ref, &out_len, &out);

  if ( 0 != memcmp(out, res, len) ) {
    fprintf(stderr, "\033[31mjam %s fail\033[0m\r\n", cap);

    fprintf(stderr, "  actual: { ");
    for ( i = 0; i < out_len; i++ ) {
      fprintf(stderr, "0x%x, ", out[i]);
    }
    fprintf(stderr, "}\r\n");
    fprintf(stderr, "  expect: { ");
    for ( i = 0; i < len; i++ ) {
      fprintf(stderr, "0x%x, ", res[i]);
    }
    fprintf(stderr, "}\r\n");

    ret = 0;
  }
  else {
    ret = 1;
  }

  //  the same bytes into a sink, not at its start
  //
  {
    ur_sink_t sink;
    uint64_t  bits, sin_len;
    uint8_t  *sin;

    ur_sink_mem(&sink, 1);
    *sink.cursor++ = 0xff;
    bits = ur_jam_sink(r, ref, &sink);

    if ( ur_sink_sync(&sink) ) {
      fprintf(stderr, "\033[31mjam %s sink fail\033[0m\r\n", cap);
      ret = 0;
    }

    ur_sink_mem_done(&sink, &sin_len, &sin);

    if (  (sin_len != (1 + out_len))
       || (((bits + 7) >> 3) != out_len)
       || (0xff != sin[0])
       || (0 != memcmp(sin + 1, out, out_len)) )
    {
      fprintf(stderr, "\033[31mjam %s sink bytes fail\033[0m\r\n", cap);
      ret = 0;
    }

    free(sin);
  }

  free(out);

  return ret;
}

static int
_test_cue_spec(const char    *cap,
               ur_root_t*       r,
               ur_nref        ref,
               size_t         len,
               const uint8_t *res)
{
  int     ret = 1;
  ur_nref out;

  if ( !ur_cue_test(len, res) ) {
    fprintf(stderr, "\033[31mcue %s fail 1\033[0m\r\n", cap);
    ret = 0;
  }

  if ( ur_cue_good != ur_cue(r, len, res, &out) ) {
    fprintf(stderr, "\033[31mcue %s fail 2\033[0m\r\n", cap);
    ret = 0;
  }
  else if ( ref != out ) {
    fprintf(stderr, "\033[31mcue %s fail 3 ref=%" PRIu64 " out=%" PRIu64 " \033[0m\r\n", cap, ref, out);
    ret = 0;
  }

  return ret;
}

/*
**  test jam/cue correctness and roundtrips across a variety of inputs
*/
static int
_test_jam_cue(void)
{
  ur_root_t *r = ur_root_init();
  int      ret = 1;

#     define NC(a, b)     ur_cons(r, a, b)
#     define NT(a, b, c)  NC(a, NC(b, c))

#     define FAST         0x74736166
#     define FULL         0x6c6c7566

#     define TEST_CASE(a, b)                                   \
        const char* cap = a;                                   \
        ur_nref     ref = b;                                   \
        ret &= _test_jam_spec(cap, r, ref, sizeof(res), res);  \
        ret &= _test_cue_spec(cap, r, ref, sizeof(res), res);  \

  {
    uint8_t res[1] = { 0x2 };
    TEST_CASE("0", 0);
  }

  {
    uint8_t res[1] = { 0xc };
    TEST_CASE("1", 1);
  }

  {
    uint8_t res[1] = { 0x48 };
    TEST_CASE("2", 2);
  }

  {
    uint8_t res[6] = { 0xc0, 0x37, 0xb, 0x9b, 0xa3, 0x3 };
    TEST_CASE("%fast", FAST);
  }

  {
    uint8_t res[6] = { 0xc0, 0x37, 0xab, 0x63, 0x63, 0x3 };
    TEST_CASE("%full", FULL);
  }

  {
    uint8_t res[1] = { 0x29 };
    TEST_CASE("[0 0]", NC(0, 0));
  }

  {
    uint8_t res[2] = { 0x31, 0x3 };
    TEST_CASE("[1 1]", NC(1, 1));
  }

  {
    uint8_t res[2] = { 0x21, 0xd1 };
    TEST_CASE("[2 3]", NC(2, 3));
  }

  {
    uint8_t res[11] = { 0x1, 0xdf, 0x2c, 0x6c, 0x8e, 0xe, 0x7c, 0xb3, 0x3a, 0x36, 0x36 };
    TEST_CASE("[%fast %full]", NC(FAST, FULL));
  }

  {
    uint8_t res[2] = {  0x71, 0xcc };
    TEST_CASE("[1 1 1]", NC(1, NC(1, 1)));
  }

  {
    uint8_t res[12] = { 0x1, 0xdf, 0x2c, 0x6c, 0x8e, 0x1e, 0xf0, 0xcd, 0xea, 0xd8, 0xd8, 0x93 };
    TEST_CASE("[%fast %full %fast]", NC(FAST, NC(FULL, FAST)));
  }

  {
    uint8_t res[6] = { 0xa5, 0x35, 0x19, 0xf3, 0x18, 0x5 };
    TEST_CASE("[[0 0] [[0 0] 1 1] 1 1]", NC(NC(0, 0), NC(NC(NC(0, 0), NC(1, 1)), NC(1, 1))));
  }

  {
    uint8_t res[14] = { 0x15, 0x17, 0xb2, 0xd0, 0x85, 0x59, 0xb8, 0x61, 0x87, 0x5f, 0x10, 0x54, 0x55, 0x5 };
    TEST_CASE("deep", NC(NC(NC(1, NC(NC(2, NC(NC(3, NC(NC(4, NC(NT(5, 6, NC(7, NC(NC(8, 0), 0))), 0)), 0)), 0)), 0)), 0), 0));
  }

  {
    uint8_t inp[33] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
    uint8_t res[35] = { 0, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8 };
    TEST_CASE("wide", ur_coin_bytes(r, sizeof(inp), inp));
  }

  {
    uint8_t inp[16] = { 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0xc, 0xa8, 0xab, 0x60, 0xef, 0x2d, 0xd, 0x0, 0x0, 0x80 };
    uint8_t res[19] = { 0x0, 0x2, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x18, 0x50, 0x57, 0xc1, 0xde, 0x5b, 0x1a, 0x0, 0x0, 0x0, 0x1 };
    TEST_CASE("date", ur_coin_bytes(r, sizeof(inp), inp));
  }

  ur_root_free(r);

  return ret;
}

/*
**  a fixed pseudo-random sequence, for the stream tests.
*/
static uint64_t _rng_s;

static uint64_t
_rng(void)
{
  _rng_s ^= _rng_s << 13;
  _rng_s ^= _rng_s >> 7;
  _rng_s ^= _rng_s << 17;
  return _rng_s;
}

/*
**  write a sequence of every kind of write, set by [seed].
*/
static void
_stream_write(ur_bsw_t *bsw, uint64_t seed, const uint8_t *src)
{
  uint32_t i;

  _rng_s = seed;

  for ( i = 0; i < 2000; i++ ) {
    uint8_t  len = _rng() % 70;
    uint64_t val = _rng() >> (_rng() % 64);
    uint64_t lon = ( _rng() % 8 ) ? _rng() % 100 : _rng() % 3000;

    switch ( _rng() % 12 ) {
      case 0:  ur_bsw_bit(bsw, (uint8_t)val);           break;
      case 1:  ur_bsw8(bsw, len, (uint8_t)val);         break;
      case 2:  ur_bsw32(bsw, len, (uint32_t)val);       break;
      case 3:  ur_bsw64(bsw, len, val);                 break;
      case 4:  ur_bsw_mat64(bsw, len, val);             break;
      case 5:  ur_bsw_back64(bsw, len, val);            break;
      case 6:  ur_bsw_atom64(bsw, len, val);            break;
      case 7:  ur_bsw_bytes(bsw, lon, src);             break;
      case 8:  ur_bsw_mat_bytes(bsw, lon, src);         break;
      case 9:  ur_bsw_atom_bytes(bsw, lon, src);        break;
      case 10: ur_bsw_bex(bsw, (uint8_t)val);           break;
      case 11: ur_bsw_cell(bsw);                        break;
    }
  }
}

/*
**  the 32-bit and word-array writes produce the bytes of
**  their 64-bit and byte-array forms.
*/
static int
_test_bsw_forms(void)
{
  int       ret = 1;
  ur_bsw_t    a = {0}, b = {0};
  uint64_t  wor[4] = { 0x0123456789abcdefULL, 0xfedcba9876543210ULL,
                       0x5555aaaa5555aaaaULL, 0x1ULL };
  uint64_t len_a, len_b;
  uint8_t *byt_a, *byt_b;
  uint8_t  i;

  ur_bsw_init(&a, 0, 1);
  ur_bsw_init(&b, 0, 1);

  for ( i = 0; i < 40; i++ ) {
    uint32_t val = 0xdeadbeef >> (i & 31);

    ur_bsw_atom64(&a, ur_min(32, i), val);
    ur_bsw_atom32(&b, i, val);
    ur_bsw_back64(&a, ur_min(32, i), val);
    ur_bsw_back32(&b, i, val);

    ur_bsw_atom_bytes(&a, 6 * i, (uint8_t*)wor);
    ur_bsw_atom_words32(&b, 6 * i, (uint32_t*)wor);
    ur_bsw_atom_bytes(&a, 5 * i, (uint8_t*)wor);
    ur_bsw_atom_words64(&b, 5 * i, wor);
  }

  ur_bsw_done(&a, &len_a, &byt_a);
  ur_bsw_done(&b, &len_b, &byt_b);

  if ( (len_a != len_b) || memcmp(byt_a, byt_b, len_a) ) {
    fprintf(stderr, "bsw forms: not equal\r\n");
    ret = 0;
  }

  free(byt_a);
  free(byt_b);

  return ret;
}

/*
**  ur_bsr_next golden master
*/
static ur_cue_res_e
_bsr_next_slow(ur_bsr_t *bsr, ur_cue_tok_t *tok)
{
  ur_cue_res_e res;

  if ( ur_cue_good != (res = ur_bsr_tag(bsr, &tok->tag)) ) {
    return res;
  }
  else if ( ur_jam_cell == tok->tag ) {
    return ur_cue_good;
  }
  else if ( ur_cue_good != (res = ur_bsr_rub_len(bsr, &tok->len)) ) {
    return res;
  }

  tok->val = ( 62 >= tok->len ) ? ur_bsr64_any(bsr, (uint8_t)tok->len) : 0;
  return ur_cue_good;
}

/*
**  read tokens to the end of [len] bytes via ur_bsr_next and master,
**  comparing the results and the cursors each time.
*/
static int
_test_bsr_next_bytes(const char *cap, uint64_t len, const uint8_t *byt)
{
  ur_bsr_t       a, b;
  ur_cue_tok_t   c, d;
  ur_cue_res_e   e, f;

  ur_bsr_init(&a, len, byt);
  ur_bsr_init(&b, len, byt);

  do {
    memset(&c, 0, sizeof(c));
    memset(&d, 0, sizeof(d));

    e = _bsr_next_slow(&a, &c);
    f = ur_bsr_next(&b, &d);

    if (  (e != f)
       || (a.bits != b.bits)
       || !ur_bsr_sane(&b)
       || (  (ur_cue_good == e)
          && (  (c.tag != d.tag)
             || (  (ur_jam_cell != c.tag)
                && ((c.len != d.len) || (c.val != d.val)) ))) )
    {
      fprintf(stderr, "%s: fail at bits=%" PRIu64 " (%" PRIu64 ") res=%u (%u)\r\n",
                      cap, a.bits, b.bits, e, f);
      return 0;
    }

    //  step over a long atom
    //
    if ( (ur_cue_good == e) && (ur_jam_cell != c.tag) && (62 < c.len) ) {
      ur_bsr_skip_any(&a, c.len % 300);
      ur_bsr_skip_any(&b, c.len % 300);
    }
  }
  while ( (ur_cue_gone != e) && (a.bits < ((len + 40) << 3)) );

  return 1;
}

static int
_test_bsr_next(void)
{
  int       ret = 1;
  uint8_t   src[400], pat[48];
  uint64_t  len;
  uint8_t  *byt;
  ur_bsw_t  bsw;
  uint32_t  i, j, k;

  //  streams of every kind of write
  //
  for ( i = 0; i < sizeof(src); i++ ) {
    src[i] = (uint8_t)(i * 151);
  }

  for ( i = 1; i < 20; i++ ) {
    ur_bsw_init(&bsw, 0, 1);
    _stream_write(&bsw, 0x9e3779b97f4a7c15ULL * i, src);
    ur_bsw_done(&bsw, &len, &byt);

    ret &= _test_bsr_next_bytes("bsr next stream", len, byt);

    //  and cut short
    //
    for ( j = 0; j < 80; j++ ) {
      ret &= _test_bsr_next_bytes("bsr next short", j, byt);
    }

    free(byt);
  }

  //  runs of zeros of every length, at every offset, to and past the limits
  //
  {
    uint8_t  run[48] = {0};
    uint8_t  val[4]  = { 0x1, 0x3, 0x80, 0xff };

    for ( i = 0; i < 4; i++ ) {
      for ( j = 0; j <= 40; j++ ) {
        for ( k = 0; k < 8; k++ ) {
          memset(pat, 0xaa, sizeof(pat));
          memset(pat, 0xff >> (8 - k), 1);
          memset(pat + 1, 0, j);
          pat[1 + j] = val[i];

          ret &= _test_bsr_next_bytes("bsr next zeros", sizeof(pat), pat);
          ret &= _test_bsr_next_bytes("bsr next zeros short", j + 2, pat);
        }
      }
    }

    for ( j = 0; j <= sizeof(run); j++ ) {
      ret &= _test_bsr_next_bytes("bsr next run", j, run);
    }
  }

  return ret;
}

/*
**  an atom that says it is longer than what is left of the stream
**  is the atom of the bits that are there.
*/
static int
_test_cue_short(void)
{
  int        ret = 1;
  ur_root_t   *r = ur_root_init();
  //  an atom of 2^31 bits, of which 24 follow
  //
  uint8_t    inp[12] = { 0x0, 0x0, 0x0, 0x0, 0x2, 0x0, 0x0, 0x0,
                         0xfe, 0xff, 0xff, 0x1 };
  ur_nref    ref;
  uint64_t   len;

  if ( ur_cue_good != ur_cue(r, sizeof(inp), inp, &ref) ) {
    fprintf(stderr, "cue short: cue fail\r\n");
    ret = 0;
  }
  else if ( 24 != (len = ur_met(r, 0, ref)) ) {
    fprintf(stderr, "cue short: atom fail (%" PRIu64 ")\r\n", len);
    ret = 0;
  }

  if ( !ur_cue_test(sizeof(inp), inp) ) {
    fprintf(stderr, "cue short: test fail\r\n");
    ret = 0;
  }

  ur_root_free(r);

  return ret;
}

/*
**  reads that run far past the end of the stream: zeros, and gone.
*/
static int
_test_bsr_past(void)
{
  int          ret = 1;
  uint8_t     byt[3] = { 0xff, 0xff, 0xff };
  uint8_t     out[64];
  uint8_t     zer[40] = {0};
  uint8_t      bit, len;
  ur_cue_tag_e tag;
  ur_bsr_t     bsr;

  //  skip far past the end
  //
  ur_bsr_init(&bsr, sizeof(byt), byt);
  ur_bsr_skip_any(&bsr, 4);
  ur_bsr_skip_any(&bsr, 1ULL << 40);

  if (  (((1ULL << 40) + 4) != bsr.bits)
     || (ur_cue_gone != ur_bsr_bit(&bsr, &bit))
     || (ur_cue_gone != ur_bsr_tag(&bsr, &tag))
     || (ur_cue_gone != ur_bsr_log(&bsr, &len))
     || (0 != ur_bsr64_any(&bsr, 64))
     || (((1ULL << 40) + 68) != bsr.bits) )
  {
    fprintf(stderr, "bsr past: skip fail\r\n");
    ret = 0;
  }

  //  read bytes far past the end: the bits there are, and nothing else
  //
  ur_bsr_init(&bsr, sizeof(byt), byt);
  ur_bsr_skip_any(&bsr, 3);
  memset(out, 0, sizeof(out));
  ur_bsr_bytes_any(&bsr, 500, out);

  if (  (503 != bsr.bits)
     || (0xff != out[0]) || (0xff != out[1]) || (0x1f != out[2])
     || memcmp(out + 3, zer, 37)
     || (ur_cue_gone != ur_bsr_bit(&bsr, &bit))
     || (0 != ur_bsr_bit_any(&bsr)) )
  {
    fprintf(stderr, "bsr past: bytes fail\r\n");
    ret = 0;
  }

  //  a run of zeros to the end of the stream is gone, at the end
  //
  ur_bsr_init(&bsr, 32, zer);

  if (  (ur_cue_gone != ur_bsr_log(&bsr, &len))
     || (256 != bsr.bits) )
  {
    fprintf(stderr, "bsr past: log gone fail\r\n");
    ret = 0;
  }

  //  and too long a run is meme, 256 bits on
  //
  ur_bsr_init(&bsr, 33, zer);

  if (  (ur_cue_meme != ur_bsr_log(&bsr, &len))
     || (256 != bsr.bits) )
  {
    fprintf(stderr, "bsr past: log meme fail\r\n");
    ret = 0;
  }

  return ret;
}

#if defined(__unix__) || (defined(__APPLE__) && defined(__MACH__))
#include <errno.h>

/*
**  read the stream that _stream_write() writes with every kind of read,
**  from memory and from a descriptor at once, comparing as we go.
*/
static int
_stream_read(ur_bsr_t *a, ur_bsr_t *b, uint64_t seed)
{
  uint8_t  out_a[512], out_b[512];
  uint32_t i;

  _rng_s = seed;

  for ( i = 0; i < 4000; i++ ) {
    uint8_t      len = _rng() % 70;
    uint64_t     lon = _rng() % 3000;
    uint64_t  va = 0, vb = 0;
    ur_cue_res_e  ra = ur_cue_good, rb = ur_cue_good;

    switch ( _rng() % 10 ) {
      case 0: {
        uint8_t x = 0, y = 0;
        ra = ur_bsr_bit(a, &x);  rb = ur_bsr_bit(b, &y);
        va = x;  vb = y;
      } break;

      case 1: va = ur_bsr_bit_any(a);    vb = ur_bsr_bit_any(b);    break;
      case 2: va = ur_bsr8_any(a, len);  vb = ur_bsr8_any(b, len);  break;
      case 3: va = ur_bsr32_any(a, len); vb = ur_bsr32_any(b, len); break;
      case 4: va = ur_bsr64_any(a, len); vb = ur_bsr64_any(b, len); break;

      case 5: {
        memset(out_a, 0, sizeof(out_a));
        memset(out_b, 0, sizeof(out_b));
        ur_bsr_bytes_any(a, lon, out_a);
        ur_bsr_bytes_any(b, lon, out_b);
        va = vb = !!memcmp(out_a, out_b, sizeof(out_a));
        vb = 0;
      } break;

      case 6: ur_bsr_skip_any(a, lon % 200);  ur_bsr_skip_any(b, lon % 200);  break;

      case 7: {
        ur_cue_tag_e x = ur_jam_atom, y = ur_jam_atom;
        ra = ur_bsr_tag(a, &x);  rb = ur_bsr_tag(b, &y);
        va = x;  vb = y;
      } break;

      case 8: {
        uint8_t x = 0, y = 0;
        ra = ur_bsr_log(a, &x);  rb = ur_bsr_log(b, &y);
        va = x;  vb = y;
      } break;

      case 9: {
        ra = ur_bsr_rub_len(a, &va);  rb = ur_bsr_rub_len(b, &vb);
      } break;
    }

    if (  (ra != rb)
       || ((ur_cue_good == ra) && (va != vb))
       || (a->bits != b->bits)
       || !ur_bsr_sane(a)
       || !ur_bsr_sane(b) )
    {
      fprintf(stderr, "stream read: fail at %u, bits=%" PRIu64 "\r\n", i, a->bits);
      return 0;
    }
  }

  return 1;
}

/*
**  write through a descriptor sink with a small buffer, and read back
**  through a descriptor font with one: the bytes and the reads are
**  those of the memory streams.
*/
static int
_test_stream_fd(void)
{
  int        ret = 1;
  FILE    *fil_u = tmpfile();
  int         fd;
  uint8_t    src[400], buf[96];
  uint64_t   len, i;
  uint8_t   *byt, *chk;
  ur_bsw_t   bsw;
  ur_bsr_t     a, b;
  ur_sink_t sink;
  ur_font_t font;

  if ( !fil_u ) {
    fprintf(stderr, "stream fd: tmpfile failed; skipping\r\n");
    return 1;
  }

  fd = fileno(fil_u);

  for ( i = 0; i < sizeof(src); i++ ) {
    src[i] = (uint8_t)(i * 151);
  }

  ur_bsw_init(&bsw, 0, 1);
  _stream_write(&bsw, 0x9e3779b97f4a7c15ULL, src);
  ur_bsw_done(&bsw, &len, &byt);

  ur_sink_fd(&sink, fd, buf, ur_sink_min);
  ur_bsw_open(&bsw, &sink);
  _stream_write(&bsw, 0x9e3779b97f4a7c15ULL, src);
  ur_bsw_shut(&bsw);

  if ( ur_sink_sync(&sink) || (len != ur_sink_tell(&sink)) ) {
    fprintf(stderr, "stream fd: write fail (%d)\r\n", sink.error);
    ret = 0;
  }

  chk = malloc(len + 1);

  if (  ((ssize_t)len != pread(fd, chk, len + 1, 0))
     || memcmp(byt, chk, len) )
  {
    fprintf(stderr, "stream fd: bytes not equal\r\n");
    ret = 0;
  }

  if ( 0 != lseek(fd, 0, SEEK_SET) ) {
    fprintf(stderr, "stream fd: seek fail\r\n");
    ret = 0;
  }

  ur_bsr_init(&a, len, byt);
  ur_font_fd(&font, fd, buf, 64);
  ur_bsr_open(&b, &font);

  ret &= _stream_read(&a, &b, 0x2545f4914f6cdd1dULL);

  //  read to the end, and past it
  //
  ur_bsr_skip_any(&a, len << 3);
  ur_bsr_skip_any(&b, len << 3);

  {
    uint8_t x, y;

    if (  (ur_cue_gone != ur_bsr_bit(&a, &x))
       || (ur_cue_gone != ur_bsr_bit(&b, &y))
       || (0 != ur_bsr64_any(&b, 64))
       || font.error
       || !font.done
       || (len != font.size) )
    {
      fprintf(stderr, "stream fd: end fail\r\n");
      ret = 0;
    }
  }

  free(byt);
  free(chk);
  fclose(fil_u);

  return ret;
}

/*
**  a descriptor font that is told its length: the reader knows where
**  the stream ends from the start, the font reads no further, and a
**  descriptor that ends first is an error.
*/
static int
_test_stream_fd_len(void)
{
  int        ret = 1;
  FILE    *fil_u = tmpfile();
  int         fd;
  uint8_t    src[400], buf[96];
  uint64_t   len, i;
  uint8_t   *byt;
  ur_bsw_t   bsw;

  if ( !fil_u ) {
    fprintf(stderr, "stream fd len: tmpfile failed; skipping\r\n");
    return 1;
  }

  fd = fileno(fil_u);

  for ( i = 0; i < sizeof(src); i++ ) {
    src[i] = (uint8_t)(i * 151);
  }

  ur_bsw_init(&bsw, 0, 1);
  _stream_write(&bsw, 0x9e3779b97f4a7c15ULL, src);
  ur_bsw_done(&bsw, &len, &byt);

  if ( (ssize_t)len != pwrite(fd, byt, len, 0) ) {
    fprintf(stderr, "stream fd len: write fail\r\n");
    ret = 0;
  }

  //  the whole file, 100 bytes less, and 100 bytes more than it has
  //
  for ( i = 0; i < 3; i++ ) {
    uint64_t   say = (0 == i) ? len : (1 == i) ? (len - 100) : (len + 100);
    uint64_t   has = (say < len) ? say : len;
    uint8_t    bit;
    ur_bsr_t     a, b;
    ur_font_t font;

    if ( 0 != lseek(fd, 0, SEEK_SET) ) {
      fprintf(stderr, "stream fd len: seek fail\r\n");
      ret = 0;
    }

    ur_bsr_init(&a, has, byt);
    ur_font_fd_len(&font, fd, buf, 64, say);
    ur_bsr_open(&b, &font);

    if ( (say << 3) != ur_bsr_left(&b) ) {
      fprintf(stderr, "stream fd len: length not known at %" PRIu64 "\r\n", say);
      ret = 0;
    }

    //  the reads are those of the memory stream while both have input
    //
    if ( say >= len ) {
      ret &= _stream_read(&a, &b, 0x2545f4914f6cdd1dULL);
    }

    ur_bsr_skip_any(&a, has << 3);
    ur_bsr_skip_any(&b, has << 3);

    if (  (ur_cue_gone != ur_bsr_bit(&b, &bit))
       || (0 != ur_bsr64_any(&b, 64))
       || (0 != ur_bsr_left(&b))
       || !font.done
       || (has != font.size)
       || (((say > len) ? EIO : 0) != font.error) )
    {
      fprintf(stderr, "stream fd len: end fail at %" PRIu64 " (%d)\r\n",
                      say, font.error);
      ret = 0;
    }

    //  no further: the descriptor is where the font was told to stop
    //
    if ( (off_t)has != lseek(fd, 0, SEEK_CUR) ) {
      fprintf(stderr, "stream fd len: read past %" PRIu64 "\r\n", say);
      ret = 0;
    }
  }

  free(byt);
  fclose(fil_u);

  return ret;
}

/*
**  errors are sticky: a failed sink discards, a failed font has ended.
*/
static int
_test_stream_err(void)
{
  int        ret = 1;
  uint8_t    src[400] = {0}, buf[96];
  uint8_t    bit;
  ur_bsw_t   bsw;
  ur_bsr_t   bsr;
  ur_sink_t sink;
  ur_font_t font;

  ur_sink_fd(&sink, -1, buf, sizeof(buf));
  ur_bsw_open(&bsw, &sink);
  _stream_write(&bsw, 0x9e3779b97f4a7c15ULL, src);

  if ( !ur_bsw_sane(&bsw) ) {
    fprintf(stderr, "stream err: bsw insane\r\n");
    ret = 0;
  }

  ur_bsw_shut(&bsw);

  if ( (EBADF != sink.error) || (EBADF != ur_sink_sync(&sink)) ) {
    fprintf(stderr, "stream err: sink fail (%d)\r\n", sink.error);
    ret = 0;
  }

  ur_font_fd(&font, -1, buf, sizeof(buf));
  ur_bsr_open(&bsr, &font);

  if (  (ur_cue_gone != ur_bsr_bit(&bsr, &bit))
     || (0 != ur_bsr64_any(&bsr, 64))
     || (EBADF != font.error)
     || !font.done
     || (0 != font.size) )
  {
    fprintf(stderr, "stream err: font fail (%d)\r\n", font.error);
    ret = 0;
  }

  return ret;
}

/*
**  a caller's own backend: a sink that fills a list of small chunks,
**  up to a ceiling, and a font that reads one back. state is behind
**  [ptr].
*/
#define OWN_CHK  100
#define OWN_MAX  4096

typedef struct {
  uint8_t  *chk[OWN_MAX];
  uint32_t  len[OWN_MAX];
  uint32_t  num;                        //  chunks, the open one included
  uint32_t  max;                        //  ceiling
  uint32_t  syn;                        //  calls to [sync]
  uint32_t  idx;                        //  font: next chunk
  uint8_t   bin[ur_sink_min];           //  sink: discarded writes
} _own_t;

static void
_own_sync(ur_sink_t *sink)
{
  _own_t  *own = sink->ptr;
  uint32_t len = (uint32_t)(sink->cursor - sink->start);

  own->syn++;
  own->len[own->num - 1] += len;
  sink->base  += len;
  sink->start  = sink->cursor;
}

static void
_own_pour(ur_sink_t *sink, uint64_t want)
{
  _own_t *own = sink->ptr;

  (void)want;

  if ( own->num ) {
    uint32_t len = (uint32_t)(sink->cursor - sink->start);

    own->len[own->num - 1] += len;
    sink->base += len;
  }

  //  the chunks are kept: discard into something else
  //
  if ( own->num == own->max ) {
    sink->start = sink->cursor = own->bin;
    sink->end   = own->bin + sizeof(own->bin);
    ur_sink_fail(sink, ENOSPC);
    return;
  }

  own->chk[own->num] = malloc(OWN_CHK);
  own->len[own->num] = 0;

  sink->start = sink->cursor = own->chk[own->num];
  sink->end   = sink->start + OWN_CHK;
  own->num++;
}

static void
_own_sink(ur_sink_t *sink, _own_t *own, uint32_t max)
{
  memset(own, 0, sizeof(*own));
  memset(sink, 0, sizeof(*sink));

  own->max   = max;
  sink->pour = _own_pour;
  sink->sync = _own_sync;
  sink->ptr  = own;
  sink->pour(sink, 0);
}

static void
_own_draw(ur_font_t *font)
{
  _own_t *own = font->ptr;

  //  the next chunk that has bytes is the window, as it lies
  //
  while ( own->idx < own->num ) {
    uint32_t idx = own->idx++;

    if ( own->len[idx] ) {
      font->base  += (uint64_t)(font->cursor - font->start);
      font->start  = font->cursor = own->chk[idx];
      font->end    = font->start + own->len[idx];
      return;
    }
  }

  ur_font_end(font);
}

static void
_own_free(_own_t *own)
{
  uint32_t i;

  for ( i = 0; i < own->num; i++ ) {
    free(own->chk[i]);
  }
}

static int
_test_stream_own(void)
{
  static _own_t own;
  int        ret = 1;
  uint8_t    src[400];
  uint64_t   len, i, tot = 0;
  uint8_t   *byt;
  ur_bsw_t   bsw;
  ur_bsr_t     a, b;
  ur_sink_t sink;
  ur_font_t font;

  for ( i = 0; i < sizeof(src); i++ ) {
    src[i] = (uint8_t)(i * 151);
  }

  ur_bsw_init(&bsw, 0, 1);
  _stream_write(&bsw, 0x9e3779b97f4a7c15ULL, src);
  ur_bsw_done(&bsw, &len, &byt);

  //  the bytes in the chunks are those of the memory stream
  //
  _own_sink(&sink, &own, OWN_MAX);
  ur_bsw_open(&bsw, &sink);
  _stream_write(&bsw, 0x9e3779b97f4a7c15ULL, src);

  if ( !ur_bsw_sane(&bsw) ) {
    fprintf(stderr, "stream own: bsw insane\r\n");
    ret = 0;
  }

  ur_bsw_shut(&bsw);

  if (  ur_sink_sync(&sink)
     || (1 != own.syn)
     || (len != ur_sink_tell(&sink)) )
  {
    fprintf(stderr, "stream own: write fail (%d)\r\n", sink.error);
    ret = 0;
  }

  for ( i = 0; i < own.num; i++ ) {
    if (  (tot + own.len[i] > len)
       || memcmp(byt + tot, own.chk[i], own.len[i]) )
    {
      fprintf(stderr, "stream own: bytes not equal in chunk %" PRIu64 "\r\n", i);
      ret = 0;
      break;
    }
    tot += own.len[i];
  }

  if ( (tot != len) || (own.num < 2) ) {
    fprintf(stderr, "stream own: length not equal\r\n");
    ret = 0;
  }

  //  and read back as the memory stream reads
  //
  memset(&font, 0, sizeof(font));
  font.start = font.cursor = font.end = own.chk[0];
  font.draw  = _own_draw;
  font.ptr   = &own;

  ur_bsr_init(&a, len, byt);
  ur_bsr_open(&b, &font);

  ret &= _stream_read(&a, &b, 0x2545f4914f6cdd1dULL);

  ur_bsr_skip_any(&a, len << 3);
  ur_bsr_skip_any(&b, len << 3);

  {
    uint8_t x, y;

    if (  (ur_cue_gone != ur_bsr_bit(&a, &x))
       || (ur_cue_gone != ur_bsr_bit(&b, &y))
       || (0 != ur_bsr64_any(&b, 64))
       || font.error
       || !font.done
       || (len != font.size) )
    {
      fprintf(stderr, "stream own: end fail\r\n");
      ret = 0;
    }
  }

  _own_free(&own);

  //  at its ceiling the sink fails, once, and discards the rest:
  //  no more chunks, no more syncs, and the bytes kept are a prefix
  //
  _own_sink(&sink, &own, 3);
  ur_bsw_open(&bsw, &sink);
  _stream_write(&bsw, 0x9e3779b97f4a7c15ULL, src);

  if ( !ur_bsw_sane(&bsw) ) {
    fprintf(stderr, "stream own: bsw insane at ceiling\r\n");
    ret = 0;
  }

  ur_bsw_shut(&bsw);
  ur_sink_fail(&sink, EIO);

  if (  (ENOSPC != ur_sink_sync(&sink))
     || (ENOSPC != sink.error)
     || (0 != own.syn)
     || (3 != own.num) )
  {
    fprintf(stderr, "stream own: ceiling fail (%d)\r\n", sink.error);
    ret = 0;
  }

  for ( i = 0, tot = 0; i < own.num; i++ ) {
    if ( memcmp(byt + tot, own.chk[i], own.len[i]) ) {
      fprintf(stderr, "stream own: prefix not equal in chunk %" PRIu64 "\r\n", i);
      ret = 0;
      break;
    }
    tot += own.len[i];
  }

  _own_free(&own);
  free(byt);

  return ret;
}

/*
**  a reader and its font are plain values: a reader that is moved
**  between reads, its old place scribbled over, reads what one left
**  alone does, to the end and past it; a copy of a memory reader goes
**  on reading the same bytes by itself. through a descriptor font
**  with a buffer of one byte or of seven, every look ahead crosses
**  windows.
*/
static int
_test_stream_move(void)
{
  int        ret = 1;
  FILE    *fil_u = tmpfile();
  int         fd = fil_u ? fileno(fil_u) : -1;
  uint8_t    src[400], buf[7];
  uint64_t   len, i, x = 0x9e3779b97f4a7c15ULL;
  uint8_t   *byt;
  ur_bsw_t   bsw;
  ur_bsr_t     a, pos[2], cop;
  ur_font_t  fon[2];
  uint32_t  mode, cur;

  for ( i = 0; i < sizeof(src); i++ ) {
    src[i] = (uint8_t)(i * 151);
  }

  ur_bsw_init(&bsw, 0, 1);
  _stream_write(&bsw, 0x9e3779b97f4a7c15ULL, src);
  ur_bsw_done(&bsw, &len, &byt);

  if ( !fil_u || ((ssize_t)len != write(fd, byt, len)) ) {
    fprintf(stderr, "stream move: tmpfile failed; skipping\r\n");
    free(byt);
    return 1;
  }

  //  modes: a memory reader; a reader on a descriptor font, whose
  //  buffer is one byte, then seven. the font moves with its reader
  //
  for ( mode = 0; mode < 3; mode++ ) {
    int cop_t = 0;

    ur_bsr_init(&a, len, byt);
    cur = 0;

    if ( !mode ) {
      ur_bsr_init(&pos[0], len, byt);
    }
    else {
      if ( 0 != lseek(fd, 0, SEEK_SET) ) {
        fprintf(stderr, "stream move: seek fail\r\n");
        ret = 0;
        break;
      }
      ur_font_fd(&fon[0], fd, buf, (1 == mode) ? 1 : sizeof(buf));
      ur_bsr_open(&pos[0], &fon[0]);
    }

    while ( a.bits < ((len << 3) + 300) ) {
      uint8_t  wid;
      uint64_t va, vb;

      x ^= x << 13; x ^= x >> 7; x ^= x << 17;
      wid = (uint8_t)(x % 65);

      va = ur_bsr64_any(&a, wid);
      vb = ur_bsr64_any(&pos[cur], wid);

      if ( (va != vb) || (a.bits != pos[cur].bits) || !ur_bsr_sane(&pos[cur]) ) {
        fprintf(stderr, "stream move: mode %u fail at bits=%" PRIu64 "\r\n",
                        mode, a.bits);
        ret = 0;
        break;
      }

      if ( cop_t ) {
        if ( (va != ur_bsr64_any(&cop, wid)) || !ur_bsr_sane(&cop) ) {
          fprintf(stderr, "stream move: copy fail at bits=%" PRIu64 "\r\n",
                          a.bits);
          ret = 0;
          break;
        }
      }
      //  a copy, taken a third of the way in
      //
      else if ( !mode && (a.bits > ((len << 3) / 3)) ) {
        cop   = pos[cur];
        cop_t = 1;
      }

      //  move the reader (and its font), and scribble where it was
      //
      if ( !(x & 3) ) {
        pos[!cur] = pos[cur];
        memset(&pos[cur], 0xff, sizeof(pos[cur]));

        if ( mode ) {
          fon[!cur] = fon[cur];
          memset(&fon[cur], 0xff, sizeof(fon[cur]));
          pos[!cur].font = &fon[!cur];
        }
        cur = !cur;
      }
    }

    if ( !mode && !cop_t ) {
      fprintf(stderr, "stream move: no copy taken\r\n");
      ret = 0;
    }

    if ( mode && (fon[cur].error || !fon[cur].done || (len != fon[cur].size)) ) {
      fprintf(stderr, "stream move: mode %u end fail\r\n", mode);
      ret = 0;
    }
  }

  fclose(fil_u);
  free(byt);

  return ret;
}

/*
**  a sink and its writer can be moved, failed or not: a memory sink
**  moved between writes holds the bytes of one left alone; a sink
**  that has failed and is then moved discards into its own buffer,
**  and writes nothing where it used to be.
*/
static int
_test_stream_move_sink(void)
{
  int        ret = 1;
  uint8_t    src[400], buf[ur_sink_min];
  uint64_t   len, out, i;
  uint8_t   *byt, *chk;
  ur_bsw_t   bsw, pos[2];
  ur_sink_t  sin[2];
  uint32_t   cur = 0;

  for ( i = 0; i < sizeof(src); i++ ) {
    src[i] = (uint8_t)(i * 151);
  }

  ur_bsw_init(&bsw, 0, 1);
  _stream_write(&bsw, 0x9e3779b97f4a7c15ULL, src);
  _stream_write(&bsw, 0x2545f4914f6cdd1dULL, src);
  ur_bsw_done(&bsw, &len, &byt);

  //  a writer on its own memory sink, moved halfway
  //
  ur_bsw_init(&pos[0], 0, 1);
  _stream_write(&pos[0], 0x9e3779b97f4a7c15ULL, src);

  pos[1] = pos[0];
  memset(&pos[0], 0xff, sizeof(pos[0]));

  _stream_write(&pos[1], 0x2545f4914f6cdd1dULL, src);

  if ( !ur_bsw_sane(&pos[1]) ) {
    fprintf(stderr, "stream move sink: bsw insane\r\n");
    ret = 0;
  }

  ur_bsw_done(&pos[1], &out, &chk);

  if ( (out != len) || memcmp(byt, chk, len) ) {
    fprintf(stderr, "stream move sink: bytes not equal\r\n");
    ret = 0;
  }

  free(chk);
  free(byt);

  //  a descriptor sink that fails at its first write, and a memory
  //  sink that passes its ceiling: each moved after the failure
  //
  for ( i = 0; i < 2; i++ ) {
    if ( !i ) {
      ur_sink_fd(&sin[cur], -1, buf, sizeof(buf));
    }
    else {
      ur_sink_mem_max(&sin[cur], 1, 100);
    }

    ur_bsw_open(&pos[cur], &sin[cur]);
    _stream_write(&pos[cur], 0x9e3779b97f4a7c15ULL, src);

    if ( !sin[cur].error ) {
      ur_bsw_shut(&pos[cur]);
      (void)ur_sink_sync(&sin[cur]);
      ur_bsw_open(&pos[cur], &sin[cur]);
    }

    if ( (i ? EFBIG : EBADF) != sin[cur].error ) {
      fprintf(stderr, "stream move sink: %" PRIu64 ": no failure (%d)\r\n",
                      i, sin[cur].error);
      ret = 0;
    }

    sin[!cur] = sin[cur];
    pos[!cur] = pos[cur];
    memset(&sin[cur], 0xff, sizeof(sin[cur]));
    memset(&pos[cur], 0xff, sizeof(pos[cur]));
    pos[!cur].sink = &sin[!cur];

    _stream_write(&pos[!cur], 0x2545f4914f6cdd1dULL, src);
    ur_bsw_shut(&pos[!cur]);

    {
      const uint8_t *old = (const uint8_t*)&sin[cur];
      size_t           j;

      for ( j = 0; j < sizeof(sin[cur]); j++ ) {
        if ( 0xff != old[j] ) {
          fprintf(stderr, "stream move sink: %" PRIu64 ": wrote to its old place\r\n", i);
          ret = 0;
          break;
        }
      }
    }

    if ( (i ? EFBIG : EBADF) != ur_sink_sync(&sin[!cur]) ) {
      fprintf(stderr, "stream move sink: %" PRIu64 ": error lost\r\n", i);
      ret = 0;
    }

    if ( i ) {
      ur_sink_mem_done(&sin[!cur], &out, &chk);

      if ( out || chk ) {
        fprintf(stderr, "stream move sink: a buffer from a failed sink\r\n");
        ret = 0;
      }
    }

    cur = !cur;
  }

  return ret;
}

/*
**  a memory sink with a ceiling: it holds a stream of exactly that
**  many bytes, and fails on one byte more without keeping a buffer.
*/
static int
_test_stream_max(void)
{
  int        ret = 1;
  uint8_t    src[400];
  uint64_t   len, i, cel[3];
  uint8_t   *byt;
  ur_bsw_t   bsw;

  for ( i = 0; i < sizeof(src); i++ ) {
    src[i] = (uint8_t)(i * 151);
  }

  ur_bsw_init(&bsw, 0, 1);
  _stream_write(&bsw, 0x9e3779b97f4a7c15ULL, src);
  ur_bsw_done(&bsw, &len, &byt);

  cel[0] = len;
  cel[1] = len - 1;
  cel[2] = 100;

  for ( i = 0; i < 6; i++ ) {
    uint64_t   max = cel[i >> 1];
    int        big = (max < len);
    uint64_t   out;
    uint8_t   *chk;
    int        err;
    ur_sink_t sink;

    //  a first buffer that is small, or far over the ceiling
    //
    ur_sink_mem_max(&sink, (i & 1) ? (len << 2) : 1, max);

    if ( (uint64_t)(sink.end - sink.start) > (max + ur_sink_min) ) {
      fprintf(stderr, "stream max: first buffer over the ceiling\r\n");
      ret = 0;
    }

    ur_bsw_open(&bsw, &sink);
    _stream_write(&bsw, 0x9e3779b97f4a7c15ULL, src);

    if ( !ur_bsw_sane(&bsw) ) {
      fprintf(stderr, "stream max: bsw insane\r\n");
      ret = 0;
    }

    ur_bsw_shut(&bsw);

    //  the last bytes can pass the ceiling without a pour:
    //  with and without a sync before the end
    //
    err = (i & 1) ? ur_sink_sync(&sink) : (big ? EFBIG : 0);
    ur_sink_mem_done(&sink, &out, &chk);

    if ( big ) {
      if ( (EFBIG != err) || out || chk ) {
        fprintf(stderr, "stream max: no failure at %" PRIu64 "\r\n", max);
        ret = 0;
      }
    }
    else if ( err || (out != len) || !chk || memcmp(byt, chk, len) ) {
      fprintf(stderr, "stream max: failure at %" PRIu64 "\r\n", max);
      ret = 0;
    }

    free(chk);
  }

  free(byt);

  return ret;
}

/*
**  a reader started again reads as a new one: on memory, and on a
**  regular file at an offset, once it has read past the end; a pipe
**  can't seek, and a font that has failed won't.
*/
static int
_test_stream_seek(void)
{
  int        ret = 1;
  FILE    *fil_u = tmpfile();
  int         fd, pip[2];
  uint8_t    src[400], buf[96], pre[7] = { 1, 2, 3, 4, 5, 6, 7 };
  uint64_t   len, i;
  uint8_t   *byt;
  ur_bsw_t   bsw;
  ur_bsr_t     a, b;
  ur_font_t font;

  if ( !fil_u ) {
    fprintf(stderr, "stream seek: tmpfile failed; skipping\r\n");
    return 1;
  }

  fd = fileno(fil_u);

  for ( i = 0; i < sizeof(src); i++ ) {
    src[i] = (uint8_t)(i * 151);
  }

  ur_bsw_init(&bsw, 0, 1);
  _stream_write(&bsw, 0x9e3779b97f4a7c15ULL, src);
  ur_bsw_done(&bsw, &len, &byt);

  //  memory, twice over
  //
  ur_bsr_init(&b, len, byt);

  for ( i = 0; i < 2; i++ ) {
    ur_bsr_skip_any(&b, (len << 3) + 100);

    if ( ur_bsr_restart(&b) || b.bits || !ur_bsr_sane(&b) ) {
      fprintf(stderr, "stream seek: memory restart fail\r\n");
      ret = 0;
    }

    ur_bsr_init(&a, len, byt);
    ret &= _stream_read(&a, &b, 0x2545f4914f6cdd1dULL);
  }

  //  a file, after [pre]: with and without a length
  //
  if (  ((ssize_t)sizeof(pre) != pwrite(fd, pre, sizeof(pre), 0))
     || ((ssize_t)len != pwrite(fd, byt, len, sizeof(pre))) )
  {
    fprintf(stderr, "stream seek: write fail\r\n");
    ret = 0;
  }

  for ( i = 0; i < 2; i++ ) {
    if ( (off_t)sizeof(pre) != lseek(fd, sizeof(pre), SEEK_SET) ) {
      fprintf(stderr, "stream seek: seek fail\r\n");
      ret = 0;
    }

    if ( i ) {
      ur_font_fd_len(&font, fd, buf, 64, len);
    }
    else {
      ur_font_fd(&font, fd, buf, 64);
    }
    ur_bsr_open(&b, &font);
    ur_bsr_skip_any(&b, (len << 3) + 100);

    if (  ur_bsr_restart(&b) || b.bits || !ur_bsr_sane(&b)
       || font.error || (len != font.size) )
    {
      fprintf(stderr, "stream seek: file restart fail (%d)\r\n", font.error);
      ret = 0;
    }

    ur_bsr_init(&a, len, byt);
    ret &= _stream_read(&a, &b, 0x2545f4914f6cdd1dULL);

    if ( EINVAL != ur_font_seek(&font, len + 1) || font.error ) {
      fprintf(stderr, "stream seek: past the end\r\n");
      ret = 0;
    }
  }

  //  a pipe: can't, and is none the worse for it
  //
  if ( 0 == pipe(pip) ) {
    ur_font_fd(&font, pip[0], buf, 64);
    ur_bsr_open(&b, &font);

    if ( (ESPIPE != ur_bsr_restart(&b)) || font.error ) {
      fprintf(stderr, "stream seek: pipe\r\n");
      ret = 0;
    }

    close(pip[0]);
    close(pip[1]);
  }

  //  failed: the error
  //
  ur_font_mem(&font, len, byt);
  font.error = EIO;

  if ( EIO != ur_font_seek(&font, 0) ) {
    fprintf(stderr, "stream seek: failed font\r\n");
    ret = 0;
  }

  free(byt);
  fclose(fil_u);

  return ret;
}
#else
static int
_test_stream_seek(void)
{
  return 1;
}

static int
_test_stream_fd(void)
{
  return 1;
}

static int
_test_stream_fd_len(void)
{
  return 1;
}

static int
_test_stream_err(void)
{
  return 1;
}

static int
_test_stream_own(void)
{
  return 1;
}

static int
_test_stream_move(void)
{
  return 1;
}

static int
_test_stream_move_sink(void)
{
  return 1;
}

static int
_test_stream_max(void)
{
  return 1;
}
#endif

static int
_test_stream(void)
{
  return _test_bsw_forms()
       & _test_bsr_past()
       & _test_bsr_next()
       & _test_cue_short()
       & _test_stream_fd()
       & _test_stream_fd_len()
       & _test_stream_seek()
       & _test_stream_err()
       & _test_stream_own()
       & _test_stream_move()
       & _test_stream_move_sink()
       & _test_stream_max();
}

/* _test_coin_bytes(): ur_coin_bytes() of up to eight bytes, against
**   ur_coin64() of their value: high bits set in every byte, all ones,
**   small bytes, and (the last pattern at len 1) zero, which leaves no
**   bytes once trailing zeros are stripped.
*/
static int
_test_coin_bytes(void)
{
  uint8_t  pat[4][9] = {
    { 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x00 },
    { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00 },
    { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x00 },
    { 0x00, 0x80, 0x00, 0x80, 0x00, 0x80, 0x00, 0x3f, 0x00 },
  };
  ur_root_t *r = ur_root_init();
  int        ret = 1;
  uint64_t   i, len;

  for ( i = 0; i < 4; i++ ) {
    //  len 9 has a trailing zero byte, which is stripped
    //
    for ( len = 1; len <= 9; len++ ) {
      uint64_t val = 0, j;
      ur_nref  hav, wan;

      for ( j = 0; j < len && j < 8; j++ ) {
        val |= (uint64_t)pat[i][j] << (8 * j);
      }

      hav = ur_coin_bytes(r, len, pat[i]);
      wan = ur_coin64(r, val);

      if ( hav != wan ) {
        fprintf(stderr, "coin bytes: pattern %" PRIu64 " len %" PRIu64
                        ": have 0x%" PRIx64 ", want 0x%" PRIx64 "\r\n",
                        i, len, hav, wan);
        ret = 0;
      }
    }
  }

  ur_root_free(r);
  return ret;
}

static int
_test_ur(void)
{
  int ret = 1;

  if ( !_test_bsw() ) {
    fprintf(stderr, "ur test bsw failed\r\n");
    ret = 0;
  }

  if ( !_test_bsr() ) {
    fprintf(stderr, "ur test bsr failed\r\n");
    ret = 0;
  }

  if ( !_test_stream() ) {
    fprintf(stderr, "ur test stream failed\r\n");
    ret = 0;
  }

  if ( !_test_jam_cue() ) {
    fprintf(stderr, "ur test jam/cue failed\r\n");
    ret = 0;
  }

  if ( !_test_coin_bytes() ) {
    fprintf(stderr, "ur test coin bytes failed\r\n");
    ret = 0;
  }

  return ret;
}

int
main(int argc, char* argv[])
{
  if ( !_test_ur() ) {
    fprintf(stderr, "ur test failed\r\n");
    return 1;
  }

  fprintf(stderr, "ur ok\n");
  return 0;
}
