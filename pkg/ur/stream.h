/// @file

#ifndef UR_STREAM_H
#define UR_STREAM_H

#include <inttypes.h>
#include <stddef.h>

/*
**  buffer-centric byte streams: a stream is a window of memory
**  ([start], [end]) and a [cursor] in it, which the consumer reads
**  or writes directly, and one function that moves the window along.
**  the function is the whole backend; it can replace itself, which is
**  how the end of input and errors are handled without a branch in
**  the consumer.
**
**  a caller can write its own backend: set the window and the
**  function, keep its state behind [ptr], and end or fail the stream
**  with ur_font_end() or ur_sink_fail().
**
**    see https://fgiesen.wordpress.com/2011/11/21/buffer-centric-io/
*/

/*
**  a font is a stream to read from.
**
**    [draw] is called when the window is empty ([cursor] is [end]).
**    when it returns, at least one byte is readable at [cursor].
**    past the end of the input the bytes are zeros, without end.
**
**    [size] is the length of the input in bytes, valid once [done]
**    is set. that is at the latest when the first zero is served.
**
**    [error] is zero or an errno. it is sticky: once set, the input
**    has ended. check it when the read is finished.
**
**    [seek], if set, starts the input again from an offset (see
**    ur_font_seek()). a backend that can't leaves it unset.
**
**    the window never points into the font, so a font can be moved.
**    a copy of a memory font reads the same bytes on its own. a copy
**    of a descriptor font shares the descriptor and the buffer: it is
**    good only until either of the two draws or seeks.
*/
typedef struct ur_font_s ur_font_t;

typedef void (*ur_draw_f)(ur_font_t*);
typedef int  (*ur_seek_f)(ur_font_t*, uint64_t off);

struct ur_font_s {
  const uint8_t  *start;
  const uint8_t    *end;
  const uint8_t *cursor;
  uint64_t         base;      //  offset of [start] in the input
  uint64_t         size;      //  length of the input, once [done]
  int              done;
  int             error;
  ur_draw_f        draw;
  ur_seek_f        seek;      //  or null
  void             *ptr;      //  the backend's own state
  int                fd;      //  descriptor backend
  uint64_t          org;      //  descriptor backend: its offset at 0
  uint8_t          *buf;      //  descriptor backend: caller's buffer
  size_t            cap;      //  descriptor backend: its size
};

/*
**  read from memory: [len] bytes at [byt], which must outlive the font.
*/
void
ur_font_mem(ur_font_t *font, uint64_t len, const uint8_t *byt);

/*
**  read from a blocking descriptor, through [buf] ([cap] not zero).
**  reads until the descriptor reports its end.
**
**    the font can seek if the descriptor is a regular file: its
**    input starts at the descriptor's offset when the font is made.
*/
void
ur_font_fd(ur_font_t *font, int fd, uint8_t *buf, size_t cap);

/*
**  read [len] bytes from a blocking descriptor, as ur_font_fd():
**  the font knows where its input ends from the start ([done] and
**  [size] are set), as a memory font does, and reads no further.
**
**    if the descriptor ends first, [error] is EIO and [size]
**    is what was read.
*/
void
ur_font_fd_len(ur_font_t *font, int fd, uint8_t *buf, size_t cap,
               uint64_t len);

/*
**  for a backend's [draw]: the input ends at [end], and the window
**  is empty. serves zeros from here on; sets [done] and [size], and
**  replaces [draw]. if an error ended the input, set [error] first.
*/
void
ur_font_end(ur_font_t *font);

/*
**  start the input again, [off] bytes in (no further than its end, if
**  that is known), as if the bytes before had been read: memory fonts
**  can, and descriptor fonts on a regular file. returns 0, or an
**  errno: ESPIPE if the font can't seek, or the [error] of a font
**  that has failed. a seek that fails fails the font.
*/
int
ur_font_seek(ur_font_t *font, uint64_t off);

/*
**  the offset of [cursor] in the input.
*/
static inline uint64_t
ur_font_tell(const ur_font_t *font)
{
  return font->base + (uint64_t)(font->cursor - font->start);
}

/*
**  a sink is a stream to write to.
**
**    [pour] is called when the window has less room than the consumer
**    wants; [want] says how many bytes it would like to write. when it
**    returns, at least [ur_sink_min] bytes are writable at [cursor],
**    more if the sink can provide them (up to [want]).
**
**    [sync], if set, is called by ur_sink_sync() to write out or
**    account for the bytes before [cursor]. it leaves the window
**    writable, as [pour] does.
**
**    [error] is zero or an errno. it is sticky: once set, the sink
**    discards everything written to it. check it when the write is
**    finished.
**
**    the window never points into the sink, so a sink can be moved.
**    a sink owns what it writes to: don't use a copy beside it.
*/
#define ur_sink_min  64

typedef struct ur_sink_s ur_sink_t;

typedef void (*ur_pour_f)(ur_sink_t*, uint64_t want);
typedef void (*ur_sync_f)(ur_sink_t*);

struct ur_sink_s {
  uint8_t  *start;
  uint8_t    *end;
  uint8_t *cursor;
  uint64_t   base;            //  bytes written before [start]
  int       error;
  ur_pour_f  pour;
  ur_sync_f  sync;            //  or null
  void       *ptr;            //  the backend's own state
  int          fd;            //  descriptor backend
  uint64_t    max;            //  memory backend: ceiling, or zero
};

/*
**  write to memory: a buffer of [size] bytes to start with, grown
**  by half its size or to fit. not zeroed. aborts if out of memory.
*/
void
ur_sink_mem(ur_sink_t *sink, uint64_t size);

/*
**  write to memory, as ur_sink_mem(), but no more than [max] bytes
**  (not zero). a sink that is written past its ceiling fails with
**  EFBIG and cuts its buffer down to [ur_sink_min] bytes, to discard
**  into: it never holds more than [max] and [ur_sink_min] bytes.
**
**    NB: the last bytes can pass the ceiling without a [pour].
**    ur_sink_sync() and ur_sink_mem_done() check for that.
*/
void
ur_sink_mem_max(ur_sink_t *sink, uint64_t size, uint64_t max);

/*
**  finish a memory sink: produce its buffer (to be freed by the
**  caller), trimmed to the [len] bytes written.
**
**    if the sink has failed its buffer is freed: [byt] is null
**    and [len] zero.
*/
void
ur_sink_mem_done(ur_sink_t *sink, uint64_t *len, uint8_t **byt);

/*
**  write to a blocking descriptor, through [buf] ([cap] >= ur_sink_min).
*/
void
ur_sink_fd(ur_sink_t *sink, int fd, uint8_t *buf, size_t cap);

/*
**  for a backend's [pour] or [sync]: the sink has failed with [err]
**  (an errno, not zero). sets [error], unless one is set already, and
**  replaces both functions: everything written from here on is
**  discarded, into the window as it stands ([start] to [end], at
**  least [ur_sink_min] bytes), over and over. the bytes before
**  [cursor] are the backend's to keep or drop first: a backend that
**  keeps what is in its window sets another one before it calls
**  this. ur_sink_tell() means nothing afterwards.
*/
void
ur_sink_fail(ur_sink_t *sink, int err);

/*
**  write out whatever the sink holds, with its [sync] if it has one
**  (a memory sink holds everything). returns [error].
*/
int
ur_sink_sync(ur_sink_t *sink);

/*
**  bytes written to the sink so far.
*/
static inline uint64_t
ur_sink_tell(const ur_sink_t *sink)
{
  return sink->base + (uint64_t)(sink->cursor - sink->start);
}

#endif /* ifndef UR_STREAM_H */
