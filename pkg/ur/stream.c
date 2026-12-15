/// @file

#include "stream.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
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
**  the input ends at [end], and all of it has been read.
*/
void
ur_font_end(ur_font_t *font)
{
  assert( font->cursor == font->end );

  font->size = font->base + (uint64_t)(font->cursor - font->start);
  font->done = 1;
  font->draw = _font_draw_zeros;

  _font_draw_zeros(font);
}

static void
_font_draw_mem(ur_font_t *font)
{
  ur_font_end(font);
}

/*
**  memory: the bytes are at [ptr].
*/
static int
_font_seek_mem(ur_font_t *font, uint64_t off)
{
  const uint8_t *byt = font->ptr;

  font->start  = byt;
  font->end    = byt + font->size;
  font->cursor = byt + off;
  font->base   = 0;
  font->draw   = _font_draw_mem;

  return 0;
}

void
ur_font_mem(ur_font_t *font, uint64_t len, const uint8_t *byt)
{
  font->start  = byt;
  font->end    = byt + len;
  font->cursor = byt;
  font->base   = 0;
  font->size   = len;
  font->done   = 1;
  font->error  = 0;
  font->draw   = _font_draw_mem;
  font->seek   = _font_seek_mem;
  font->ptr    = (void*)byt;
  font->fd     = -1;
  font->org    = 0;
  font->buf    = 0;
  font->cap    = 0;
}

static void
_font_draw_fd(ur_font_t *font)
{
  assert( font->cursor == font->end );

  while ( 1 ) {
    size_t  max = font->cap;
    ssize_t ret;

    //  [done] already: the length was given, read no further
    //
    if ( font->done ) {
      uint64_t lef = font->size - ur_font_tell(font);

      if ( !lef ) {
        ur_font_end(font);
        return;
      }
      else if ( lef < max ) {
        max = (size_t)lef;
      }
    }

    ret = read(font->fd, font->buf, max);

    if ( ret > 0 ) {
      font->base  += (uint64_t)(font->cursor - font->start);
      font->start  = font->cursor = font->buf;
      font->end    = font->buf + ret;
      return;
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

/*
**  a descriptor on a regular file: the window is emptied, and the
**  next draw reads from [off].
*/
static int
_font_seek_fd(ur_font_t *font, uint64_t off)
{
  uint64_t pos = font->org + off;
  off_t    ofs = (off_t)pos;

  if ( (pos < off) || (ofs < 0) || ((uint64_t)ofs != pos) ) {
    return EINVAL;
  }

  if ( -1 == lseek(font->fd, ofs, SEEK_SET) ) {
    return errno;
  }

  font->start = font->cursor = font->end = font->buf;
  font->base  = off;
  font->draw  = _font_draw_fd;

  return 0;
}

void
ur_font_fd(ur_font_t *font, int fd, uint8_t *buf, size_t cap)
{
  struct stat buf_u;
  off_t       org;

  assert( cap );

  memset(font, 0, sizeof(*font));

  font->start = font->cursor = font->end = buf;
  font->draw  = _font_draw_fd;
  font->fd    = fd;
  font->buf   = buf;
  font->cap   = cap;

  //  only a regular file reads the same bytes again
  //
  if (  (0 == fstat(fd, &buf_u))
     && S_ISREG(buf_u.st_mode)
     && (0 <= (org = lseek(fd, 0, SEEK_CUR))) )
  {
    font->org  = (uint64_t)org;
    font->seek = _font_seek_fd;
  }
}

void
ur_font_fd_len(ur_font_t *font, int fd, uint8_t *buf, size_t cap,
               uint64_t len)
{
  ur_font_fd(font, fd, buf, cap);

  font->size = len;
  font->done = 1;
}

int
ur_font_seek(ur_font_t *font, uint64_t off)
{
  int err;

  if ( font->error ) {
    return font->error;
  }
  else if ( !font->seek ) {
    return ESPIPE;
  }
  else if ( font->done && (off > font->size) ) {
    return EINVAL;
  }
  else if ( (err = font->seek(font, off)) ) {
    //  the input has ended: zeros from here on
    //
    font->error  = err;
    font->cursor = font->end;
    ur_font_end(font);
  }

  return err;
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

  assert( (sink->end - sink->start) >= ur_sink_min );

  if ( !sink->error ) {
    sink->error = err;
  }

  sink->cursor = sink->start;
  sink->pour   = _sink_pour_junk;
  sink->sync   = 0;
}

/*
**  past the ceiling: fail, and keep only enough of the buffer
**  to discard into.
*/
static int
_sink_mem_over(ur_sink_t *sink)
{
  if (  sink->max
     && ((uint64_t)(sink->cursor - sink->start) > sink->max) )
  {
    uint8_t *byt = realloc(sink->start, ur_sink_min);

    //  if it can't be cut down, its start will do
    //
    if ( byt ) {
      sink->start = byt;
    }

    sink->end = sink->start + ur_sink_min;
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
    free(sink->start);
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
