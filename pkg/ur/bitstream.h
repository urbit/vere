/// @file

#ifndef UR_BITSTREAM_H
#define UR_BITSTREAM_H

#include <inttypes.h>
#include <string.h>

#include "defs.h"
#include "stream.h"

/*
**  stateful bitstream reader on a font (a byte stream to read from,
**  see stream.h), maintaing a 64-bit bit-cursor, and supporting a
**  variety of read sizes and patterns.
**
**    [bits] is the bit-cursor. the reader looks ahead: [buf] holds
**    the next [cnt] bits, and [cursor] is the next byte to load.
**    [lim] is the length of the stream in bits, once the font knows it.
**
**    NB: ur_bsr*_any() functions behave as if the stream were infinite,
**    subject to the overall limit of the bit-cursor.
**
**    NB: a reader can be moved. a copy is as good as a copy
**    of its font (see stream.h).
**
*/
typedef struct ur_bsr_s {
  uint64_t         bits;
  uint64_t          lim;
  uint64_t          buf;
  uint8_t           cnt;
  const uint8_t *cursor;
  const uint8_t    *end;
  uint64_t         from;      //  offset in the font of the first bit
  ur_font_t       *font;      //  or null, for [mem]
  ur_font_t         mem;
} ur_bsr_t;

/*
**  generalized bitstream-reader/cue response enum
*/
typedef enum {
  ur_cue_good = 0,    //  successful read
  ur_cue_back = 1,    //  missing backreference
  ur_cue_gone = 2,    //  read off the end of the stream
  ur_cue_meme = 3     //  exceeded memory representation
} ur_cue_res_e;

/*
**  jam/cue type tag enumeration
*/
typedef enum {
  ur_jam_atom = 0,
  ur_jam_cell = 1,
  ur_jam_back = 2
} ur_cue_tag_e;

/*
**  stateful bitstream writer on a sink (a byte stream to write to,
**  see stream.h), maintaing a 64-bit bit-cursor, and supporting a
**  variety of write sizes and patterns.
**
**    [bits] is the bit-cursor. the low [off] bits of [acc] are
**    the bits written since the last whole byte.
**
**    NB: a writer can be moved, but not copied (see stream.h).
**
*/
typedef struct ur_bsw_s {
  uint64_t    bits;
  uint64_t     acc;
  uint8_t      off;
  uint8_t  *cursor;
  uint8_t     *end;
  uint64_t    from;           //  offset in the sink of the first bit
  ur_sink_t  *sink;           //  or null, for [mem]
  ur_sink_t    mem;
} ur_bsw_t;

/*
**  initialize bitstream-reader on [len] bytes of memory,
**  and check for 64-bit bit-cursor overflow.
*/
ur_cue_res_e
ur_bsr_init(ur_bsr_t *bsr, uint64_t len, const uint8_t *bytes);

/*
**  initialize bitstream-reader on a font, at its cursor.
**
**    the reader looks ahead: when it is done, the font's cursor
**    is at or past the last byte it read from.
*/
void
ur_bsr_open(ur_bsr_t *bsr, ur_font_t *font);

/*
**  validate bitstream-reader invariants.
*/
ur_bool_t
ur_bsr_sane(ur_bsr_t *bsr);

/*
**  read a bit, failing at EOS
*/
ur_cue_res_e
ur_bsr_bit(ur_bsr_t *bsr, uint8_t *out);

/*
**  read a bit
*/
uint8_t
ur_bsr_bit_any(ur_bsr_t *bsr);

/*
**  read N (up to 8) bits into a uint8.
*/
uint8_t
ur_bsr8_any(ur_bsr_t *bsr, uint8_t len);

/*
**  read N (up to 32) bits into a uint32.
*/
uint32_t
ur_bsr32_any(ur_bsr_t *bsr, uint8_t len);

/*
**  read N (up to 64) bits into a uint64.
*/
uint64_t
ur_bsr64_any(ur_bsr_t *bsr, uint8_t len);

/*
**  read N bits into a zero-initialized byte array.
*/
void
ur_bsr_bytes_any(ur_bsr_t *bsr, uint64_t len, uint8_t *out);

/*
**  advance the bitstream cursor as if we had read N bits.
*/
void
ur_bsr_skip_any(ur_bsr_t *bsr, uint64_t len);

/*
**  read a jam/cue type tag.
*/
ur_cue_res_e
ur_bsr_tag(ur_bsr_t *bsr, ur_cue_tag_e *out);

/*
**  read a binary exponent, producing the binary log.
**
**    read N (up to 255) zero bits followed by a 1, produce N.
*/
ur_cue_res_e
ur_bsr_log(ur_bsr_t *bsr, uint8_t *out);

/*
**  read an atomic run-length (a la +rub).
**
**    read a binary log N, then read N (up to 64) bits,
**    produce (N-bits ^ (1 << N))
*/
ur_cue_res_e
ur_bsr_rub_len(ur_bsr_t *bsr, uint64_t *out);

/*
**  a jam/cue token: a type tag and, for an atom or a backreference,
**  its length in bits and (if that is at most 62) its value.
*/
typedef struct ur_cue_tok_s {
  ur_cue_tag_e tag;
  uint64_t     len;
  uint64_t     val;
} ur_cue_tok_t;

/*
**  a jam/cue token whole in the lookahead: [buf] holds the next [cnt]
**  bits of the stream, of which at least two are input.
**
**    1: the token is in [tok], and is [use] bits long.
**    2: its tag and length are, in [use] bits; its value (of at most
**       62 bits) is not all in the lookahead.
**    0: its tag or length is not all in the lookahead.
*/
static inline __attribute__((always_inline)) int
ur_bsr_look(uint64_t buf, uint8_t cnt, ur_cue_tok_t *tok, uint8_t *use)
{
  uint8_t  tag;
  uint64_t low;

  if ( !(buf & 1) ) {
    tok->tag = ur_jam_atom;
    tag      = 1;
  }
  else if ( !(buf & 2) ) {
    tok->tag = ur_jam_cell;
    *use     = 2;
    return 1;
  }
  else {
    tok->tag = ur_jam_back;
    tag      = 2;
  }

  low = buf >> tag;

  //  [nel] zeros and a 1, then [nel - 1] low bits of the length:
  //  all of it in the lookahead, so a length of under 2^31
  //
  if ( low & ((1ULL << (cnt - tag)) - 1) ) {
    uint8_t nel = (uint8_t)ur_tz64(low);

    if ( !nel ) {
      tok->len = 0;
      tok->val = 0;
      *use     = tag + 1;
      return 1;
    }
    else if ( (tag + (2 * nel)) <= cnt ) {
      uint64_t len = ((low >> (nel + 1)) & ((1ULL << (nel - 1)) - 1))
                   | (1ULL << (nel - 1));

      tag  += 2 * nel;
      low >>= 2 * nel;

      if ( 62 < len ) {
        tok->len = len;
        tok->val = 0;
        *use     = tag;
        return 1;
      }
      else if ( (tag + len) <= cnt ) {
        tok->len = len;
        tok->val = low & ((1ULL << len) - 1);
        *use     = tag + (uint8_t)len;
        return 1;
      }
      else {
        tok->len = len;
        *use     = tag;
        return 2;
      }
    }
  }

  return 0;
}

/*
**  ur_bsr_next(), for what it doesn't do in the caller: a token near
**  the end of the font's window or of the input, or one that the
**  lookahead doesn't hold whole.
*/
ur_cue_res_e
ur_bsr_next_cold(ur_bsr_t *bsr, ur_cue_tok_t *tok);

/*
**  read a jam/cue token, in one call: a type tag with ur_bsr_tag(),
**  then (unless it is a cell) a length with ur_bsr_rub_len(), then
**  (if the length is at most 62) a value with ur_bsr64_any(),
**  stopping with the result of the first that is not good.
**
**    a longer atom's bits are left to read; [val] is zero.
**
**    the usual case is decoded in the caller: a token whole in the
**    lookahead, once that is filled from eight bytes of the window.
**    the reader is stored to once, and is untouched if the token
**    is left to ur_bsr_next_cold().
*/
static inline __attribute__((always_inline)) ur_cue_res_e
ur_bsr_next(ur_bsr_t *bsr, ur_cue_tok_t *tok)
{
  uint64_t       buf = bsr->buf;
  uint64_t      bits = bsr->bits;
  const uint8_t *cur = bsr->cursor;
  uint8_t        cnt = bsr->cnt;
  uint8_t        use;

  if ( cnt < 56 ) {
    uint64_t x;

    if ( (bsr->end - cur) < 8 ) {
      return ur_bsr_next_cold(bsr, tok);
    }

    memcpy(&x, cur, 8);
    buf |= x << cnt;
    cur += (63 - cnt) >> 3;
    cnt |= 56;
  }

  if (  (bits >= bsr->lim)
     || ((bsr->lim - bits) < 2)
     || (1 != ur_bsr_look(buf, cnt, tok, &use)) )
  {
    return ur_bsr_next_cold(bsr, tok);
  }

  bsr->buf    = buf >> use;
  bsr->cnt    = cnt - use;
  bsr->bits   = bits + use;
  bsr->cursor = cur;

  return ur_cue_good;
}

/*
**  bits left in the stream: what a read can produce other than zeros.
**
**    NB: without bound if the font doesn't yet know where its input ends
**    (a memory font always knows).
*/
static inline uint64_t
ur_bsr_left(const ur_bsr_t *bsr)
{
  return ( bsr->lim > bsr->bits ) ? (bsr->lim - bsr->bits) : 0;
}

/*
**  initialize bitstream-writer on a memory buffer of [size] bytes,
**  which grows as needed. finish with ur_bsw_done().
**
**    [prev] is unused (it was the previous size, for fibonacci growth).
*/
void
ur_bsw_init(ur_bsw_t *bsw, uint64_t prev, uint64_t size);

/*
**  initialize bitstream-writer on a sink, at its cursor.
**  finish with ur_bsw_shut().
*/
void
ur_bsw_open(ur_bsw_t *bsw, ur_sink_t *sink);

/*
**  make room for [step] more bytes, if the sink can.
*/
void
ur_bsw_grow(ur_bsw_t *bsw, uint64_t step);

/*
**  validate bitstream-writer invariants.
*/
ur_bool_t
ur_bsw_sane(ur_bsw_t *bsw);

/*
**  return bit-length, produce byte-buffer (to be freed by the caller).
**
**    for a writer from ur_bsw_init().
*/
uint64_t
ur_bsw_done(ur_bsw_t *bsw, uint64_t *len, uint8_t **byt);

/*
**  return bit-length; write the last partial byte and leave
**  the sink's cursor after it. the sink is not synced.
**
**    for a writer from ur_bsw_open().
*/
uint64_t
ur_bsw_shut(ur_bsw_t *bsw);

/*
**  write a bit
*/
void
ur_bsw_bit(ur_bsw_t *bsw, uint8_t bit);

/*
**  write N (up to 8) bits of a uint8.
*/
void
ur_bsw8(ur_bsw_t *bsw, uint8_t len, uint8_t byt);

/*
**  write N (up to 32) bits of a uint32.
*/
void
ur_bsw32(ur_bsw_t *bsw, uint8_t len, uint32_t val);

/*
**  write N (up to 64) bits of a uint64.
*/
void
ur_bsw64(ur_bsw_t *bsw, uint8_t len, uint64_t val);

/*
**  write N bits of a byte array.
**
**    NB: [byt] must contain at least N bits.
*/
void
ur_bsw_bytes(ur_bsw_t *bsw, uint64_t len, const uint8_t *byt);

/*
**  write a binary exponent (N zero bits, followed by a 1).
*/
void
ur_bsw_bex(ur_bsw_t *bsw, uint8_t n);

/*
**  write N (up to 64) run-length prefixed bits (a la +mat).
*/
void
ur_bsw_mat64(ur_bsw_t *bsw, uint8_t len, uint64_t val);

/*
**  write N run-length prefixed bits (a la +mat).
**
**    NB: [byt] must contain at least N bits.
*/
void
ur_bsw_mat_bytes(ur_bsw_t *bsw, uint64_t len, const uint8_t *byt);

/*
**  write a backref tag (1, 1) and N (up to 64) run-length prefixed bits.
*/
void
ur_bsw_back64(ur_bsw_t *bsw, uint8_t len, uint64_t val);

/*
**  write an atom tag (0) and N (up to 64) run-length prefixed bits.
*/
void
ur_bsw_atom64(ur_bsw_t *bsw, uint8_t len, uint64_t val);

/*
**  write an atom tag (0) and N run-length prefixed bits.
**
**    NB: [byt] must contain at least N bits.
*/
void
ur_bsw_atom_bytes(ur_bsw_t *bsw, uint64_t len, const uint8_t *byt);

/*
**  write an atom tag (0) and the run-length prefix of [len], which is
**  not zero, then [bits] bits of [byt]: for what a reader that knows
**  how will take as something other than an atom of [len] bits.
*/
void
ur_bsw_atom_far(ur_bsw_t *bsw, uint64_t len, uint64_t bits, const uint8_t *byt);

/*
**  write a backref tag (1, 1) and N (up to 32) run-length prefixed bits.
*/
void
ur_bsw_back32(ur_bsw_t *bsw, uint8_t len, uint32_t val);

/*
**  write an atom tag (0) and N (up to 32) run-length prefixed bits.
*/
void
ur_bsw_atom32(ur_bsw_t *bsw, uint8_t len, uint32_t val);

/*
**  write an atom tag (0) and N run-length prefixed bits
**  from an array of words, least-significant first.
**
**    NB: [wor] must contain at least N bits.
*/
void
ur_bsw_atom_words32(ur_bsw_t *bsw, uint64_t len, const uint32_t *wor);

void
ur_bsw_atom_words64(ur_bsw_t *bsw, uint64_t len, const uint64_t *wor);

/*
**  write a cell tag (1, 0)
*/
void
ur_bsw_cell(ur_bsw_t *bsw);

#ifndef VERE64
#define ur_bsrn_any ur_bsr32_any
#define ur_bswn     ur_bsw32
#else

#define ur_bsrn_any ur_bsr64_any
#define ur_bswn     ur_bsw64
#endif

#endif
