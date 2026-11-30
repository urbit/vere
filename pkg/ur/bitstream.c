/// @file

#include "bitstream.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "defs.h"

//  the reader and the writer move bits through 64-bit words
//  loaded from and stored to the stream as they are in memory
//
#if !defined(__BYTE_ORDER__) || (__BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__)
#  error "ur: the bitstream needs a little-endian host"
#endif

/*
**  the low [len] bits; [len] < 64
*/
#define _mask(len)    ( (1ULL << (len)) - 1 )

/*
**  the low [len] bits; [len] <= 64
*/
#define _mask64(len)  ( (64 <= (len)) ? ~0ULL : _mask(len) )

/*
**  a 64-bit word at any address (the host is little-endian, as
**  everywhere in this file)
*/
typedef uint64_t __attribute__((aligned(1), may_alias)) _word_t;

/*
**  copy [len] bytes from [src] to [dst], [off] (1 to 7) bits further
**  along: the low [off] bits of the first byte out are those of [acc]
**  (which has no others set). returns the bits left over, the high
**  [off] of the last byte in.
**
**    each word out is made of two words in and nothing else: the
**    loop carries nothing from one word to the next, and compilers
**    vectorize it. [dst] and [src] must not overlap.
*/
static inline uint64_t
_shift_bytes(uint8_t       *dst,
             const uint8_t *src,
             uint64_t       len,
             uint8_t        off,
             uint64_t       acc)
{
  uint64_t i = 0, n = len >> 3;

  if ( n ) {
    const _word_t *wor = (const _word_t*)src;
    _word_t       *out = (_word_t*)dst;
    uint8_t       rest = 64 - off;

    out[0] = acc | (wor[0] << off);

    for ( i = 1; i < n; i++ ) {
      out[i] = (wor[i] << off) | (wor[i - 1] >> rest);
    }

    acc = wor[n - 1] >> rest;
    i   = n << 3;
  }

  for ( ; i < len; i++ ) {
    acc   |= (uint64_t)src[i] << off;
    dst[i] = (uint8_t)acc;
    acc  >>= 8;
  }

  return acc;
}

/*
**  the reader looks ahead in a 64-bit word: [buf] holds the next
**  [cnt] bits of the stream, least-significant first. bits of [buf]
**  above [cnt] are either zero or the bits that follow in the stream
**  (they are loaded again), so [buf] can be scanned as it is.
**
**  the bits in [buf] come from the bytes before [cursor]. those are
**  bytes of the input unless the font has already said where the
**  input ends ([lim] is set), so any [cnt] bits can be tested
**  against [lim] without drawing first.
*/

static inline ur_font_t*
_bsr_font(ur_bsr_t *bsr)
{
  return bsr->font ? bsr->font : &bsr->mem;
}

/*
**  move the font's window along, from its end: at least a byte at [cursor].
*/
static __attribute__((noinline)) void
_bsr_draw(ur_bsr_t *bsr)
{
  ur_font_t *font = _bsr_font(bsr);

  font->cursor = bsr->cursor;
  font->draw(font);
  bsr->cursor  = font->cursor;
  bsr->end     = font->end;

  if ( font->done ) {
    bsr->lim = ( font->size > bsr->from )
             ? (font->size - bsr->from) << 3
             : 0;
  }
}

/*
**  look ahead, where the window holds fewer than 8 bytes: a byte at
**  a time, across as many windows as it takes.
*/
static __attribute__((noinline)) void
_bsr_fill_slow(ur_bsr_t *bsr)
{
  while ( bsr->cnt < 56 ) {
    if ( bsr->cursor == bsr->end ) {
      _bsr_draw(bsr);
    }

    bsr->buf |= (uint64_t)*bsr->cursor++ << bsr->cnt;
    bsr->cnt += 8;
  }
}

/*
**  look ahead: [cnt] is at least 56 afterwards.
*/
static inline void
_bsr_fill(ur_bsr_t *bsr)
{
  uint64_t x;

  if ( (bsr->end - bsr->cursor) < 8 ) {
    _bsr_fill_slow(bsr);
    return;
  }

  memcpy(&x, bsr->cursor, 8);

  bsr->buf    |= x << bsr->cnt;
  bsr->cursor += (63 - bsr->cnt) >> 3;
  bsr->cnt    |= 56;
}

/*
**  look ahead at least [len] (up to 56) bits.
*/
static inline void
_bsr_need(ur_bsr_t *bsr, uint8_t len)
{
  if ( bsr->cnt < len ) {
    _bsr_fill(bsr);
  }
}

/*
**  consume [len] (up to [cnt]) bits.
*/
static inline void
_bsr_drop(ur_bsr_t *bsr, uint8_t len)
{
  bsr->buf  >>= len;
  bsr->cnt   -= len;
  bsr->bits  += len;
}

/*
**  read [len] (up to 56, and [cnt]) bits.
*/
static inline uint64_t
_bsr_take(ur_bsr_t *bsr, uint8_t len)
{
  uint64_t val = bsr->buf & _mask(len);
  _bsr_drop(bsr, len);
  return val;
}

ur_cue_res_e
ur_bsr_init(ur_bsr_t *bsr, uint64_t len, const uint8_t *bytes)
{
  //  check for overflow
  //
  if ( len > (UINT64_MAX >> 3) ) {
    return ur_cue_meme;
  }

  memset(bsr, 0, offsetof(ur_bsr_t, mem));
  ur_font_mem(&bsr->mem, len, bytes);

  bsr->cursor = bsr->mem.cursor;
  bsr->end    = bsr->mem.end;
  bsr->lim    = len << 3;

  return ur_cue_good;
}

void
ur_bsr_open(ur_bsr_t *bsr, ur_font_t *font)
{
  memset(bsr, 0, sizeof(*bsr));

  bsr->font   = font;
  bsr->cursor = font->cursor;
  bsr->end    = font->end;
  bsr->from   = ur_font_tell(font);
  bsr->lim    = !font->done            ? UINT64_MAX
              : (font->size > bsr->from) ? (font->size - bsr->from) << 3
              : 0;
}

ur_bool_t
ur_bsr_sane(ur_bsr_t *bsr)
{
  ur_font_t *font = _bsr_font(bsr);
  ur_bool_t   ret = (64 > bsr->cnt) && (bsr->cursor <= bsr->end);

  //  within the input, the lookahead ends where [cursor] is
  //
  if ( (bsr->bits + bsr->cnt) <= bsr->lim ) {
    uint64_t pos = font->base + (uint64_t)(bsr->cursor - font->start);

    ret = ret && ( (bsr->bits + bsr->cnt) == ((pos - bsr->from) << 3) );
  }

  return ret;
}

ur_cue_res_e
ur_bsr_bit(ur_bsr_t *bsr, uint8_t *out)
{
  _bsr_need(bsr, 1);

  if ( bsr->bits >= bsr->lim ) {
    return ur_cue_gone;
  }

  *out = (uint8_t)_bsr_take(bsr, 1);
  return ur_cue_good;
}

uint8_t
ur_bsr_bit_any(ur_bsr_t *bsr)
{
  _bsr_need(bsr, 1);
  return (uint8_t)_bsr_take(bsr, 1);
}

uint8_t
ur_bsr8_any(ur_bsr_t *bsr, uint8_t len)
{
  len = ur_min(8, len);

  _bsr_need(bsr, len);
  return (uint8_t)_bsr_take(bsr, len);
}

uint32_t
ur_bsr32_any(ur_bsr_t *bsr, uint8_t len)
{
  len = ur_min(32, len);

  _bsr_need(bsr, len);
  return (uint32_t)_bsr_take(bsr, len);
}

static inline uint64_t
_bsr64_any(ur_bsr_t *bsr, uint8_t len)
{
  if ( 56 >= len ) {
    _bsr_need(bsr, len);
    return _bsr_take(bsr, len);
  }
  else {
    uint64_t low;

    _bsr_need(bsr, 32);
    low = _bsr_take(bsr, 32);

    _bsr_fill(bsr);
    return low | (_bsr_take(bsr, len - 32) << 32);
  }
}

uint64_t
ur_bsr64_any(ur_bsr_t *bsr, uint8_t len)
{
  len = ur_min(64, len);

  return _bsr64_any(bsr, len);
}

void
ur_bsr_bytes_any(ur_bsr_t *bsr, uint64_t len, uint8_t *out)
{
  //  a word or less: read it as one
  //
  if ( 64 >= len ) {
    uint64_t val = _bsr64_any(bsr, (uint8_t)len);

    memcpy(out, &val, ur_bloq_up3(len));
    return;
  }

  //  whole bytes from the lookahead: store all of it, and keep
  //  the whole bytes. what follows overwrites the others
  //
  if ( 8 <= bsr->cnt ) {
    uint64_t val = bsr->buf & _mask(bsr->cnt);
    uint8_t  byt = bsr->cnt >> 3;

    memcpy(out, &val, 8);
    _bsr_drop(bsr, byt << 3);

    out += byt;
    len -= byt << 3;
  }

  //  whole bytes from the font's window: [cnt] (less than 8) bits
  //  are carried in front of them
  //
  if ( 8 <= len ) {
    uint8_t  cnt = bsr->cnt;
    uint64_t buf = bsr->buf & _mask(cnt);
    uint64_t byt = len >> 3;

    len = ur_mask_3(len);

    while ( byt ) {
      uint64_t max = (uint64_t)(bsr->end - bsr->cursor);

      if ( !max ) {
        _bsr_draw(bsr);

        //  nothing but zeros from here on: [out] has them already
        //
        if ( bsr->bits >= bsr->lim ) {
          bsr->bits += byt << 3;
          break;
        }
        continue;
      }

      max = ur_min(max, byt);

      if ( !cnt ) {
        memcpy(out, bsr->cursor, max);
      }
      else {
        buf = _shift_bytes(out, bsr->cursor, max, cnt, buf);
      }

      bsr->cursor += max;
      bsr->bits   += max << 3;
      out         += max;
      byt         -= max;
    }

    bsr->buf = buf;
  }

  if ( len ) {
    _bsr_need(bsr, (uint8_t)len);
    *out = (uint8_t)_bsr_take(bsr, (uint8_t)len);
  }
}

void
ur_bsr_skip_any(ur_bsr_t *bsr, uint64_t len)
{
  if ( len <= bsr->cnt ) {
    _bsr_drop(bsr, (uint8_t)len);
  }
  else {
    uint64_t byt;

    len       -= bsr->cnt;
    bsr->bits += bsr->cnt;
    bsr->buf   = 0;
    bsr->cnt   = 0;

    byt = len >> 3;
    len = ur_mask_3(len);

    while ( byt ) {
      uint64_t max = (uint64_t)(bsr->end - bsr->cursor);

      if ( !max ) {
        _bsr_draw(bsr);

        if ( bsr->bits >= bsr->lim ) {
          bsr->bits += byt << 3;
          break;
        }
        continue;
      }

      max = ur_min(max, byt);

      bsr->cursor += max;
      bsr->bits   += max << 3;
      byt         -= max;
    }

    if ( len ) {
      _bsr_fill(bsr);
      _bsr_drop(bsr, (uint8_t)len);
    }
  }
}

ur_cue_res_e
ur_bsr_tag(ur_bsr_t *bsr, ur_cue_tag_e *out)
{
  _bsr_need(bsr, 2);

  if ( bsr->bits >= bsr->lim ) {
    return ur_cue_gone;
  }
  else if ( !(bsr->buf & 1) ) {
    _bsr_drop(bsr, 1);
    *out = ur_jam_atom;
  }
  //  the stream ends inside the tag
  //
  else if ( (bsr->lim - bsr->bits) < 2 ) {
    _bsr_drop(bsr, 1);
    return ur_cue_gone;
  }
  else {
    *out = ( bsr->buf & 2 ) ? ur_jam_back : ur_jam_cell;
    _bsr_drop(bsr, 2);
  }

  return ur_cue_good;
}

/*
**  NB: the results at the limits are those of the byte-wise reader
**  this one replaced, which counted zeros up to 32 bytes on from
**  the byte it started in:
**
**    - a 1 after at most 255 zeros: good.
**    - the stream ends first: gone, at the end of the stream.
**    - otherwise: meme, 256 bits on. except that a byte-aligned run
**      of exactly 256 zeros that ends the stream is gone, not meme.
*/
ur_cue_res_e
ur_bsr_log(ur_bsr_t *bsr, uint8_t *out)
{
  uint8_t    off = ur_mask_3(bsr->bits);
  uint32_t zeros = 0;

  //  the usual case: a 1 in the lookahead. it is in the input,
  //  since there are only zeros past the end
  //
  {
    uint64_t low;

    _bsr_need(bsr, 56);
    low = bsr->buf & _mask(bsr->cnt);

    if ( low ) {
      uint8_t len = (uint8_t)ur_tz64(low);

      _bsr_drop(bsr, len + 1);
      *out = len;
      return ur_cue_good;
    }
  }

  while ( 256 > zeros ) {
    uint64_t max, low;
    uint8_t  len;

    _bsr_need(bsr, 56);

    if ( bsr->bits >= bsr->lim ) {
      return ur_cue_gone;
    }

    max = ur_min(bsr->lim - bsr->bits, 256 - zeros);
    max = ur_min(max, bsr->cnt);
    low = bsr->buf & _mask(bsr->cnt);
    len = low ? (uint8_t)ur_tz64(low) : 64;

    if ( len < max ) {
      _bsr_drop(bsr, len + 1);
      *out = (uint8_t)(zeros + len);
      return ur_cue_good;
    }

    _bsr_drop(bsr, (uint8_t)max);
    zeros += (uint32_t)max;
  }

  if ( !off ) {
    _bsr_need(bsr, 1);

    if ( bsr->bits >= bsr->lim ) {
      return ur_cue_gone;
    }
  }

  return ur_cue_meme;
}

ur_cue_res_e
ur_bsr_rub_len(ur_bsr_t *bsr, uint64_t *out)
{
  ur_cue_res_e res;
  uint8_t      len;

  if ( ur_cue_good != (res = ur_bsr_log(bsr, &len)) ) {
    return res;
  }
  else if ( 64 <= len ) {
    return ur_cue_meme;
  }

  switch ( len ) {
    case 0: {
      *out = 0;
    } break;

    case 1: {
      *out = 1;
    } break;

    default: {
      len--;
      *out = _bsr64_any(bsr, len) ^ (1ULL << len);
    } break;
  }

  return ur_cue_good;
}

ur_cue_res_e
ur_bsr_next(ur_bsr_t *bsr, ur_cue_tok_t *tok)
{
  ur_cue_res_e res;

  _bsr_need(bsr, 56);

  //  the usual case: the tag and the length are in the lookahead,
  //  well inside the input. nothing here can be gone or meme
  //
  if ( (bsr->bits + 56) <= bsr->lim ) {
    uint64_t buf = bsr->buf;
    uint8_t  use;

    if ( !(buf & 1) ) {
      tok->tag = ur_jam_atom;
      use      = 1;
    }
    else if ( !(buf & 2) ) {
      tok->tag = ur_jam_cell;
      _bsr_drop(bsr, 2);
      return ur_cue_good;
    }
    else {
      tok->tag = ur_jam_back;
      use      = 2;
    }

    buf >>= use;

    //  [nel] zeros and a 1, then [nel - 1] low bits of the length:
    //  all of it in the lookahead, so a length of under 2^27
    //
    if ( buf & _mask(bsr->cnt - use) ) {
      uint8_t nel = (uint8_t)ur_tz64(buf);

      if ( !nel ) {
        tok->len = 0;
        tok->val = 0;
        _bsr_drop(bsr, use + 1);
        return ur_cue_good;
      }
      else if ( (use + (2 * nel)) <= bsr->cnt ) {
        uint64_t len = ((buf >> (nel + 1)) & _mask(nel - 1))
                     | (1ULL << (nel - 1));

        use += 2 * nel;
        buf >>= 2 * nel;

        tok->len = len;

        if ( 62 < len ) {
          tok->val = 0;
          _bsr_drop(bsr, use);
        }
        else if ( (use + len) <= bsr->cnt ) {
          tok->val = buf & _mask(len);
          _bsr_drop(bsr, use + (uint8_t)len);
        }
        else {
          _bsr_drop(bsr, use);
          tok->val = _bsr64_any(bsr, (uint8_t)len);
        }

        return ur_cue_good;
      }
    }
  }

  //  the rest: step by step
  //
  if ( ur_cue_good != (res = ur_bsr_tag(bsr, &tok->tag)) ) {
    return res;
  }
  else if ( ur_jam_cell == tok->tag ) {
    return ur_cue_good;
  }
  else if ( ur_cue_good != (res = ur_bsr_rub_len(bsr, &tok->len)) ) {
    return res;
  }

  tok->val = ( 62 >= tok->len ) ? _bsr64_any(bsr, (uint8_t)tok->len) : 0;

  return ur_cue_good;
}

/*
**  the writer accumulates bits in a 64-bit word: the low [off]
**  (less than 8) bits of [acc] are pending. a write ORs its bits
**  in above them, stores all 8 bytes of the word at [cursor], and
**  advances by the whole bytes among them; the store after it
**  overwrites the rest. so nothing depends on the buffer's contents.
**
**  bitstream-writer operations follow a pattern of an unsafe (inline)
**  implementation, unsafe wrt to room in the sink's window, wrapped
**  in a public function that makes room.
**
**  higher-level operations made up of multiple discrete writes make
**  room once for all involved writes: [_bsw_room] bytes cover any of
**  them, the trailing bytes of the last store included. writes of
**  byte arrays make room as they go.
*/
#define _bsw_room  48

static inline ur_sink_t*
_bsw_sink(ur_bsw_t *bsw)
{
  return bsw->sink ? bsw->sink : &bsw->mem;
}

/*
**  move the sink's window along: room for at least ur_sink_min bytes,
**  and for [want] if the sink can.
*/
static __attribute__((noinline)) void
_bsw_pour(ur_bsw_t *bsw, uint64_t want)
{
  ur_sink_t *sink = _bsw_sink(bsw);

  sink->cursor = bsw->cursor;
  sink->pour(sink, want);
  bsw->cursor  = sink->cursor;
  bsw->end     = sink->end;
}

static inline void
_bsw_need(ur_bsw_t *bsw)
{
  if ( (bsw->end - bsw->cursor) < _bsw_room ) {
    _bsw_pour(bsw, _bsw_room);
  }
}

/*
**  write [len] (up to 56) bits; [val] has no others set.
*/
static inline void
_bsw_put(ur_bsw_t *bsw, uint8_t len, uint64_t val)
{
  uint64_t acc = bsw->acc | (val << bsw->off);
  uint8_t  off = bsw->off + len;
  uint8_t  byt = off >> 3;

  memcpy(bsw->cursor, &acc, 8);

  bsw->cursor += byt;
  bsw->acc     = acc >> (byt << 3);
  bsw->off     = ur_mask_3(off);
  bsw->bits   += len;
}

/*
**  write [len] (up to 64) bits; [val] has no others set.
*/
static inline void
_bsw_put64(ur_bsw_t *bsw, uint8_t len, uint64_t val)
{
  if ( 56 >= len ) {
    _bsw_put(bsw, len, val);
  }
  else {
    _bsw_put(bsw, 32, val & 0xffffffffULL);
    _bsw_put(bsw, len - 32, val >> 32);
  }
}

void
ur_bsw_init(ur_bsw_t *bsw, uint64_t prev, uint64_t size)
{
  (void)prev;

  memset(bsw, 0, offsetof(ur_bsw_t, mem));
  ur_sink_mem(&bsw->mem, size);

  bsw->cursor = bsw->mem.cursor;
  bsw->end    = bsw->mem.end;
}

void
ur_bsw_open(ur_bsw_t *bsw, ur_sink_t *sink)
{
  memset(bsw, 0, sizeof(*bsw));

  bsw->sink   = sink;
  bsw->cursor = sink->cursor;
  bsw->end    = sink->end;
  bsw->from   = ur_sink_tell(sink);
}

void
ur_bsw_grow(ur_bsw_t *bsw, uint64_t step)
{
  if ( (uint64_t)(bsw->end - bsw->cursor) < step ) {
    _bsw_pour(bsw, step);
  }
}

ur_bool_t
ur_bsw_sane(ur_bsw_t *bsw)
{
  ur_sink_t *sink = _bsw_sink(bsw);
  ur_bool_t   ret = (8 > bsw->off)
                 && !(bsw->acc >> bsw->off)
                 && (bsw->cursor <= bsw->end);

  if ( !sink->error ) {
    uint64_t pos = sink->base + (uint64_t)(bsw->cursor - sink->start);

    ret = ret && ( bsw->bits == (((pos - bsw->from) << 3) + bsw->off) );
  }

  return ret;
}

uint64_t
ur_bsw_shut(ur_bsw_t *bsw)
{
  ur_sink_t *sink = _bsw_sink(bsw);
  uint64_t   bits = bsw->bits;

  if ( bsw->off ) {
    _bsw_need(bsw);
    *bsw->cursor++ = (uint8_t)bsw->acc;
  }

  sink->cursor = bsw->cursor;

  memset(bsw, 0, offsetof(ur_bsw_t, mem));

  return bits;
}

uint64_t
ur_bsw_done(ur_bsw_t *bsw, uint64_t *len, uint8_t **byt)
{
  uint64_t bits;

  assert( !bsw->sink );

  bits = ur_bsw_shut(bsw);
  ur_sink_mem_done(&bsw->mem, len, byt);

  return bits;
}

void
ur_bsw_bit(ur_bsw_t *bsw, uint8_t bit)
{
  _bsw_need(bsw);
  _bsw_put(bsw, 1, bit & 1);
}

void
ur_bsw8(ur_bsw_t *bsw, uint8_t len, uint8_t byt)
{
  len = ur_min(8, len);

  _bsw_need(bsw);
  _bsw_put(bsw, len, byt & _mask(len));
}

void
ur_bsw32(ur_bsw_t *bsw, uint8_t len, uint32_t val)
{
  len = ur_min(32, len);

  _bsw_need(bsw);
  _bsw_put(bsw, len, val & _mask(len));
}

void
ur_bsw64(ur_bsw_t *bsw, uint8_t len, uint64_t val)
{
  len = ur_min(64, len);

  _bsw_need(bsw);
  _bsw_put64(bsw, len, val & _mask64(len));
}

/*
**  write [len] bits of a byte array, making room as needed.
*/
static inline void
_bsw_bytes(ur_bsw_t *bsw, uint64_t len, const uint8_t *src)
{
  uint64_t byt = len >> 3;
  uint8_t  bit = ur_mask_3(len);
  uint8_t  off = bsw->off;

  while ( byt ) {
    uint64_t max = (uint64_t)(bsw->end - bsw->cursor);

    if ( max < _bsw_room ) {
      _bsw_pour(bsw, byt + _bsw_room);
      continue;
    }

    max = ur_min(max - 8, byt);

    if ( !off ) {
      memcpy(bsw->cursor, src, max);
    }
    else {
      bsw->acc = _shift_bytes(bsw->cursor, src, max, off, bsw->acc);
    }

    bsw->cursor += max;
    bsw->bits   += max << 3;
    src         += max;
    byt         -= max;
  }

  if ( bit ) {
    _bsw_need(bsw);
    _bsw_put(bsw, bit, *src & _mask(bit));
  }
}

void
ur_bsw_bytes(ur_bsw_t *bsw, uint64_t len, const uint8_t *byt)
{
  _bsw_bytes(bsw, len, byt);
}

/*
**  write [n] (up to 255) zeros and a 1.
*/
static inline void
_bsw_bex_unsafe(ur_bsw_t *bsw, uint8_t n)
{
  while ( 56 <= n ) {
    _bsw_put(bsw, 56, 0);
    n -= 56;
  }

  _bsw_put(bsw, n + 1, 1ULL << n);
}

void
ur_bsw_bex(ur_bsw_t *bsw, uint8_t n)
{
  _bsw_need(bsw);
  _bsw_bex_unsafe(bsw, n);
}

/*
**  write the [tag_len] (up to 2) bits of [tag], then [len] (up to 64)
**  run-length prefixed bits (a la +mat); [val] has no others set.
*/
static inline void
_bsw_mat64_unsafe(ur_bsw_t *bsw,
                  uint8_t  tag_len,
                  uint64_t     tag,
                  uint8_t      len,
                  uint64_t     val)
{
  if ( 0 == len ) {
    _bsw_put(bsw, tag_len + 1, tag | (1ULL << tag_len));
  }
  else {
    //  the prefix: [nel] zeros and a 1, then [len] without its high bit
    //
    uint8_t      nel = ur_met0_64((uint64_t)len);
    uint64_t     pre = (1ULL << nel)
                     | ((uint64_t)(len & _mask(nel - 1)) << (nel + 1));
    uint8_t  pre_len = tag_len + (2 * nel);

    pre = tag | (pre << tag_len);

    if ( 56 >= (pre_len + len) ) {
      _bsw_put(bsw, pre_len + len, pre | (val << pre_len));
    }
    else {
      _bsw_put(bsw, pre_len, pre);
      _bsw_put64(bsw, len, val);
    }
  }
}

void
ur_bsw_mat64(ur_bsw_t *bsw, uint8_t len, uint64_t val)
{
  len = ur_min(64, len);

  _bsw_need(bsw);
  _bsw_mat64_unsafe(bsw, 0, 0, len, val & _mask64(len));
}

/*
**  write the [tag_len] (up to 2) bits of [tag], then [len]
**  run-length prefixed bits of a byte array (a la +mat).
*/
static inline void
_bsw_mat_bytes(ur_bsw_t  *bsw,
               uint8_t tag_len,
               uint64_t    tag,
               uint64_t    len,
               const uint8_t *byt)
{
  _bsw_need(bsw);

  if ( 0 == len ) {
    _bsw_put(bsw, tag_len + 1, tag | (1ULL << tag_len));
  }
  else {
    uint8_t     nel = ur_met0_64(len);
    uint8_t pre_len = tag_len + (2 * nel);

    //  the tag and the prefix in one write, if they fit
    //
    if ( 56 >= pre_len ) {
      uint64_t pre = (1ULL << nel) | ((len & _mask(nel - 1)) << (nel + 1));

      _bsw_put(bsw, pre_len, tag | (pre << tag_len));
    }
    else {
      _bsw_put(bsw, tag_len, tag);
      _bsw_bex_unsafe(bsw, nel);
      _bsw_put64(bsw, nel - 1, len & _mask(nel - 1));
    }

    _bsw_bytes(bsw, len, byt);
  }
}

void
ur_bsw_mat_bytes(ur_bsw_t *bsw, uint64_t len, const uint8_t *byt)
{
  _bsw_mat_bytes(bsw, 0, 0, len, byt);
}

void
ur_bsw_back64(ur_bsw_t *bsw, uint8_t len, uint64_t val)
{
  len = ur_min(64, len);

  _bsw_need(bsw);
  _bsw_mat64_unsafe(bsw, 2, 3, len, val & _mask64(len));
}

void
ur_bsw_back32(ur_bsw_t *bsw, uint8_t len, uint32_t val)
{
  len = ur_min(32, len);

  _bsw_need(bsw);
  _bsw_mat64_unsafe(bsw, 2, 3, len, val & _mask(len));
}

void
ur_bsw_atom64(ur_bsw_t *bsw, uint8_t len, uint64_t val)
{
  len = ur_min(64, len);

  _bsw_need(bsw);
  _bsw_mat64_unsafe(bsw, 1, 0, len, val & _mask64(len));
}

void
ur_bsw_atom32(ur_bsw_t *bsw, uint8_t len, uint32_t val)
{
  len = ur_min(32, len);

  _bsw_need(bsw);
  _bsw_mat64_unsafe(bsw, 1, 0, len, val & _mask(len));
}

void
ur_bsw_atom_bytes(ur_bsw_t *bsw, uint64_t len, const uint8_t *byt)
{
  _bsw_mat_bytes(bsw, 1, 0, len, byt);
}

//  NB: words in memory are bytes in order on a little-endian host
//
void
ur_bsw_atom_words32(ur_bsw_t *bsw, uint64_t len, const uint32_t *wor)
{
  _bsw_mat_bytes(bsw, 1, 0, len, (const uint8_t*)wor);
}

void
ur_bsw_atom_words64(ur_bsw_t *bsw, uint64_t len, const uint64_t *wor)
{
  _bsw_mat_bytes(bsw, 1, 0, len, (const uint8_t*)wor);
}

void
ur_bsw_cell(ur_bsw_t *bsw)
{
  _bsw_need(bsw);
  _bsw_put(bsw, 2, 1);
}
