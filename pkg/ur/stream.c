/// @file

#include "stream.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const uint8_t _zeros[64];

/*
**  past the end of the input: zeros, without end.
*/
static void
_font_draw_zeros(ur_font_t *font)
{
  font->base  += (uint64_t)(font->cursor - font->start);
  font->start  = font->cursor = _zeros;
  font->end    = _zeros + sizeof(_zeros);
}

/*
**  in [tail]: the unread bytes there are at least the minimum
**  until the cursor is well into its zeros.
*/
static void
_font_draw_tail(ur_font_t *font)
{
  if ( (font->end - font->cursor) < ur_font_min ) {
    font->draw = _font_draw_zeros;
    _font_draw_zeros(font);
  }
}

/*
**  the input ends at [end]: move the unread bytes
**  (fewer than the minimum) into [tail], followed by zeros.
*/
void
ur_font_end(ur_font_t *font)
{
  size_t len = (size_t)(font->end - font->cursor);

  assert( len < ur_font_min );

  font->base += (uint64_t)(font->cursor - font->start);
  font->size  = font->base + len;
  font->done  = 1;

  //  NB: [cursor] may already point into [tail]
  //
  memmove(font->tail, font->cursor, len);
  memset(font->tail + len, 0, sizeof(font->tail) - len);

  font->start = font->cursor = font->tail;
  font->end   = font->tail + sizeof(font->tail);
  font->draw  = _font_draw_tail;
}

static void
_font_draw_mem(ur_font_t *font)
{
  if ( (font->end - font->cursor) < ur_font_min ) {
    ur_font_end(font);
  }
}

void
ur_font_mem(ur_font_t *font, uint64_t len, const uint8_t *byt)
{
  memset(font, 0, sizeof(*font));

  font->start = font->cursor = byt;
  font->end   = byt + len;
  font->size  = len;
  font->done  = 1;
  font->draw  = _font_draw_mem;
  font->fd    = -1;
}

static void
_font_draw_fd(ur_font_t *font)
{
  size_t len = (size_t)(font->end - font->cursor);

  if ( len >= ur_font_min ) {
    return;
  }

  font->base += (uint64_t)(font->cursor - font->start);
  memmove(font->buf, font->cursor, len);
  font->start = font->cursor = font->buf;
  font->end   = font->buf + len;

  while ( len < ur_font_min ) {
    size_t  max = font->cap - len;
    ssize_t ret;

    //  [done] already: the length was given, read no further
    //
    if ( font->done ) {
      uint64_t lef = font->size - (font->base + len);

      if ( !lef ) {
        ur_font_end(font);
        return;
      }
      else if ( lef < max ) {
        max = (size_t)lef;
      }
    }

    ret = read(font->fd, font->buf + len, max);

    if ( ret > 0 ) {
      len       += (size_t)ret;
      font->end += ret;
    }
    else if ( (ret < 0) && (EINTR == errno) ) {
      continue;
    }
    else {
      if ( ret < 0 ) {
        font->error = errno;
      }
      else if ( font->done ) {
        font->error = EIO;
      }
      ur_font_end(font);
      return;
    }
  }
}

void
ur_font_fd(ur_font_t *font, int fd, uint8_t *buf, size_t cap)
{
  assert( cap >= 64 );

  memset(font, 0, sizeof(*font));

  font->start = font->cursor = font->end = buf;
  font->draw  = _font_draw_fd;
  font->fd    = fd;
  font->buf   = buf;
  font->cap   = cap;
}

void
ur_font_fd_len(ur_font_t *font, int fd, uint8_t *buf, size_t cap,
               uint64_t len)
{
  ur_font_fd(font, fd, buf, cap);

  font->size = len;
  font->done = 1;
}

/*
**  after an error: discard.
*/
static void
_sink_pour_junk(ur_sink_t *sink, uint64_t want)
{
  (void)want;
  sink->cursor = sink->start;
}

void
ur_sink_fail(ur_sink_t *sink, int err)
{
  assert( err );

  if ( !sink->error ) {
    sink->error = err;
  }

  sink->start = sink->cursor = sink->junk;
  sink->end   = sink->junk + sizeof(sink->junk);
  sink->pour  = _sink_pour_junk;
  sink->sync  = 0;
}

/*
**  past the ceiling: drop the buffer and fail.
*/
static int
_sink_mem_over(ur_sink_t *sink)
{
  if (  sink->max
     && ((uint64_t)(sink->cursor - sink->start) > sink->max) )
  {
    free(sink->start);
    ur_sink_fail(sink, EFBIG);
    return 1;
  }

  return 0;
}

static void
_sink_sync_mem(ur_sink_t *sink)
{
  (void)_sink_mem_over(sink);
}

static void
_sink_pour_mem(ur_sink_t *sink, uint64_t want)
{
  uint64_t fill = (uint64_t)(sink->cursor - sink->start);
  uint64_t size = (uint64_t)(sink->end - sink->start);
  uint64_t need = fill + ((want < ur_sink_min) ? ur_sink_min : want);

  if ( _sink_mem_over(sink) ) {
    return;
  }

  if ( need > size ) {
    uint64_t next = size + (size >> 1);
    uint8_t *byt;

    if ( next < need ) {
      next = need;
    }

    //  never more than the ceiling and the minimum window: [fill] is
    //  at most [max], so the window keeps its minimum
    //
    if ( sink->max && ((next - ur_sink_min) > sink->max) ) {
      next = sink->max + ur_sink_min;
    }

    if ( !(byt = realloc(sink->start, next)) ) {
      fprintf(stderr,
              "ur: stream-write allocation failed, out of memory\r\n");
      abort();
    }

    sink->start  = byt;
    sink->cursor = byt + fill;
    sink->end    = byt + next;
  }
}

void
ur_sink_mem(ur_sink_t *sink, uint64_t size)
{
  uint8_t *byt;

  if ( size < ur_sink_min ) {
    size = ur_sink_min;
  }

  if ( !(byt = malloc(size)) ) {
    fprintf(stderr,
            "ur: stream-init allocation failed, out of memory\r\n");
    abort();
  }

  memset(sink, 0, sizeof(*sink));

  sink->start = sink->cursor = byt;
  sink->end   = byt + size;
  sink->pour  = _sink_pour_mem;
  sink->fd    = -1;
}

void
ur_sink_mem_max(ur_sink_t *sink, uint64_t size, uint64_t max)
{
  assert( max && (max <= (UINT64_MAX - ur_sink_min)) );

  if ( (size > max) && ((size - max) > ur_sink_min) ) {
    size = max + ur_sink_min;
  }

  ur_sink_mem(sink, size);

  sink->max  = max;
  sink->sync = _sink_sync_mem;
}

void
ur_sink_mem_done(ur_sink_t *sink, uint64_t *len, uint8_t **byt)
{
  uint64_t fill;
  uint8_t  *out;

  if ( sink->error || _sink_mem_over(sink) ) {
    *len = 0;
    *byt = 0;
    memset(sink, 0, sizeof(*sink));
    return;
  }

  assert( _sink_pour_mem == sink->pour );

  fill = (uint64_t)(sink->cursor - sink->start);
  out  = sink->start;

  //  give back what was never written
  //
  if ( fill && (fill < (uint64_t)(sink->end - sink->start)) ) {
    uint8_t *cut = realloc(out, fill);

    if ( cut ) {
      out = cut;
    }
  }

  *len = fill;
  *byt = out;

  memset(sink, 0, sizeof(*sink));
}

static void
_sink_pour_fd(ur_sink_t *sink, uint64_t want)
{
  const uint8_t *byt = sink->start;
  size_t         len = (size_t)(sink->cursor - sink->start);

  (void)want;

  while ( len ) {
    ssize_t ret = write(sink->fd, byt, len);

    if ( ret >= 0 ) {
      byt        += ret;
      len        -= (size_t)ret;
      sink->base += (uint64_t)ret;
    }
    else if ( EINTR != errno ) {
      ur_sink_fail(sink, errno);
      return;
    }
  }

  sink->cursor = sink->start;
}

static void
_sink_sync_fd(ur_sink_t *sink)
{
  _sink_pour_fd(sink, 0);
}

void
ur_sink_fd(ur_sink_t *sink, int fd, uint8_t *buf, size_t cap)
{
  assert( cap >= ur_sink_min );

  memset(sink, 0, sizeof(*sink));

  sink->start = sink->cursor = buf;
  sink->end   = buf + cap;
  sink->pour  = _sink_pour_fd;
  sink->sync  = _sink_sync_fd;
  sink->fd    = fd;
}

int
ur_sink_sync(ur_sink_t *sink)
{
  if ( sink->sync ) {
    sink->sync(sink);
  }

  return sink->error;
}
