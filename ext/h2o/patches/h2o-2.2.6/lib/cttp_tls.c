/* The pinned binding treats every non-positive TLS read as an I/O
 * error. libuv uses zero for EAGAIN, even between two parts of a
 * single response. The encrypted input buffer belongs to H2O.
 * Leave the reader armed and forward EOF and all errors unchanged. */
#include <uv.h>
static int cttp_read_start(uv_stream_t *, uv_alloc_cb, uv_read_cb);
#define uv_read_start cttp_read_start
#include "common/socket.c"
#undef uv_read_start

static void cttp_read_ssl(uv_stream_t *stream, ssize_t nread, const uv_buf_t *buf)
{
    if (nread != 0)
        on_read_ssl(stream, nread, buf);
}

static int cttp_read_start(uv_stream_t *stream, uv_alloc_cb alloc, uv_read_cb read_cb)
{
    return uv_read_start(stream, alloc, read_cb == on_read_ssl ? cttp_read_ssl : read_cb);
}
