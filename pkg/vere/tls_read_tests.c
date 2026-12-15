/* Exercise the read callback H2O actually registers with libuv. */
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>
#include <uv.h>
#define H2O_USE_LIBUV 1
#include <h2o/socket.h>

#define CHECK(expr) do {                                      \
  if ( !(expr) ) {                                            \
    fprintf(stderr, "tls-read-test: failed: %s\n", #expr);    \
    return 1;                                                 \
  }                                                           \
} while (0)

static int handshake_result;

static void
on_handshake(h2o_socket_t* sock, const char* err)
{
  (void)sock;
  handshake_result = err ? -1 : 1;
}

static void
on_close(uv_handle_t* handle)
{
  (void)handle;
}

int
main(void)
{
  int pair[2];
  uv_loop_t loop;
  uv_pipe_t pipe;
  uv_stream_t* stream = (uv_stream_t*)&pipe;
  SSL_CTX* ctx = SSL_CTX_new(TLS_server_method());

  CHECK(ctx);
  CHECK(0 == socketpair(AF_UNIX, SOCK_STREAM, 0, pair));
  CHECK(0 == uv_loop_init(&loop));
  CHECK(0 == uv_pipe_init(&loop, &pipe, 0));
  CHECK(0 == uv_pipe_open(&pipe, pair[0]));

  /* Wait for a ClientHello. Zero bytes means the peer is still live. */
  h2o_socket_t* sock = h2o_uv_socket_create(stream, on_close);
  h2o_socket_ssl_handshake(sock, ctx, NULL, on_handshake);
  for ( int i = 0; i < 2; i++ ) {
    uv_buf_t buf;
    CHECK(stream->alloc_cb && stream->read_cb);
    stream->alloc_cb((uv_handle_t*)stream, 4096, &buf);
    stream->read_cb(stream, 0, &buf);
    CHECK(0 == handshake_result);
    CHECK(h2o_socket_is_reading(sock));
    CHECK(uv_is_active((uv_handle_t*)stream));
  }

  /* A real EOF must still fail the handshake. */
  CHECK(0 == close(pair[1]));
  uv_run(&loop, UV_RUN_ONCE);
  CHECK(-1 == handshake_result);
  h2o_socket_close(sock);
  uv_run(&loop, UV_RUN_DEFAULT);
  CHECK(0 == uv_loop_close(&loop));
  SSL_CTX_free(ctx);
  return 0;
}
