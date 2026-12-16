/// @file
/// Feed H2O's response callbacks and run libuv. Only the Arvo wire
/// label and the sink for the resulting events are replaced.
#include "vere.h"
#include "noun.h"

static u3_ovum* _receive(u3_auto*, u3_ovum*);
#undef u3dc
#define u3dc(txt_c, a, b) u3_nul
#define u3_auto_plan _receive
#define u3_cttp_io_init _test_init
#include "./io/cttp.c"
#undef u3_cttp_io_init
#undef u3_auto_plan

#define CHECK(x) do {                                                   \
    if ( !(x) ) {                                                       \
      fprintf(stderr, "cttp-stream-test: line %d: %s\n", __LINE__, #x); \
      exit(1);                                                          \
    }                                                                   \
  } while (0)

static u3_cttp ctp_u;
static h2o_socket_t soc_u;
static h2o_http1client_t cli_u;
static u3_ovum* out_u[CTTP_STREAM_CARDS + 1];
static c3_w len_w;

static u3_ovum*
_receive(u3_auto* car_u, u3_ovum* egg_u)
{
  CHECK(len_w <= CTTP_STREAM_CARDS);
  out_u[len_w++] = egg_u;
  return 0;
}

static u3_creq*
_head(c3_w cod_w, h2o_header_t* hed_u, size_t num_i)
{
  u3_creq* req_u = c3_calloc(sizeof(*req_u));
  req_u->num_l = 7;
  req_u->sec = c3y;
  req_u->hot_c = strdup("example.org");
  req_u->met_c = strdup("POST");
  _cttp_creq_link(&ctp_u, req_u);
  cli_u.data = req_u;
  CHECK(_cttp_creq_on_head(&cli_u, 0, 1, cod_w, h2o_iovec_init(NULL, 0),
                           hed_u, num_i, 0) == _cttp_creq_on_body);
  return req_u;
}

static void
_body(const char* buf_c, const char* err_c)
{
  size_t siz_i = strlen(buf_c);
  if ( siz_i ) {
    h2o_iovec_t vec_u = h2o_buffer_reserve(&soc_u.input, siz_i);
    memcpy(vec_u.base, buf_c, siz_i);
    soc_u.input->size += siz_i;
  }
  int ret_i = _cttp_creq_on_body(&cli_u, err_c);
  CHECK(ret_i == ((err_c && err_c != h2o_http1client_error_is_eos) ? -1 : 0));
}

static void
_expect(c3_w idx_w, const char* typ_c, c3_w cod_w,
        const char* buf_c, c3_o fin_o)
{
  u3_noun tag, num, dat, typ, hed, bod, fin;
  CHECK(idx_w < len_w);
  u3x_trel(out_u[idx_w]->cad, &tag, &num, &dat);
  CHECK(7 == num && c3y == u3r_sing_c("receive", tag));
  CHECK(c3y == u3r_sing_c(typ_c, u3h(dat)));
  if ( cod_w ) {
    u3x_qual(dat, &typ, &hed, &bod, &fin);
    CHECK(cod_w == u3h(hed));
  }
  else if ( !strcmp("cancel", typ_c) ) {
    CHECK(u3_nul == u3t(dat));
    return;
  }
  else {
    u3x_trel(dat, &typ, &bod, &fin);
  }
  CHECK(fin == fin_o);
  if ( !*buf_c ) {
    CHECK(bod == u3_nul);
  }
  else {
    CHECK(u3h(bod) == u3_nul && u3h(u3t(bod)) == strlen(buf_c));
    CHECK(c3y == u3r_sing_c(buf_c, u3t(u3t(bod))));
  }
}

static void
_drain(c3_w num_w)
{
  uv_run(u3L, UV_RUN_DEFAULT);
  CHECK(!ctp_u.ceq_u && num_w == len_w);
  while ( len_w ) {
    u3_ovum_free(out_u[--len_w]);
  }
}

int
main(void)
{
  u3m_init(1 << 23);
  u3m_pave(c3y);
  u3L = uv_default_loop();
  cli_u.sock = &soc_u;
  h2o_buffer_init(&soc_u.input, &h2o_socket_buffer_prototype);

  h2o_iovec_t typ_u = h2o_iovec_init(H2O_STRLIT("content-type"));
  h2o_iovec_t enc_u = h2o_iovec_init(H2O_STRLIT("content-encoding"));
  h2o_header_t hed_u[] = {
    { .name = &typ_u, .value = h2o_iovec_init(H2O_STRLIT("Text/Event-Stream; charset=utf-8")) },
    { .name = &enc_u, .value = h2o_iovec_init(H2O_STRLIT("gzip")) },
    { .name = &typ_u, .value = h2o_iovec_init(H2O_STRLIT("application/json")) }
  };
  const char* eos_c = h2o_http1client_error_is_eos;

  //  Default and nonmatching responses stay buffered.
  //
  u3_creq* req_u = _head(200, hed_u, 1);
  CHECK(!req_u->res_u->bat_u);
  _body("a", 0);
  uv_run(u3L, UV_RUN_DEFAULT);
  CHECK(!len_w);
  _body("b", eos_c);
  _expect(0, "start", 200, "ab", c3y);
  _drain(1);
  ctp_u.sse_c = "other.example.org";
  req_u = _head(200, hed_u, 1);
  CHECK(!req_u->res_u->bat_u);
  ctp_u.sse_c = "example.org";
  req_u->sec = c3n;
  CHECK(!_cttp_stream(req_u, hed_u, 1));
  req_u->sec = c3y;
  strcpy(req_u->met_c, "GET");
  CHECK(!_cttp_stream(req_u, hed_u, 1));
  _cttp_creq_quit(req_u);
  _drain(0);
  CHECK(!_head(403, hed_u, 1)->res_u->bat_u);
  _cttp_creq_quit(ctp_u.ceq_u);
  CHECK(!_head(200, hed_u, 2)->res_u->bat_u);
  _cttp_creq_quit(ctp_u.ceq_u);
  CHECK(!_head(200, hed_u+2, 1)->res_u->bat_u);
  _cttp_creq_quit(ctp_u.ceq_u);
  hed_u[1] = hed_u[0];
  CHECK(!_head(200, hed_u, 2)->res_u->bat_u);
  _cttp_creq_quit(ctp_u.ceq_u);
  _drain(0);

  //  A timer fires before EOF. A queued tail is delivered just once.
  //
  _head(200, hed_u, 1);
  _body("data:", 0);
  _body(" 1\n\n", 0);
  CHECK(!len_w);
  uv_run(u3L, UV_RUN_DEFAULT);
  _expect(0, "start", 200, "data: 1\n\n", c3n);
  _body("data: 2\n\n", 0);
  uv_run(u3L, UV_RUN_DEFAULT);
  _expect(1, "continue", 0, "data: 2\n\n", c3n);
  _body("data: ", 0);
  _body("3\n\n", eos_c);
  _expect(2, "continue", 0, "data: 3\n\n", c3y);
  _drain(3);

  //  Without a media type, wait for event and data across reads.
  //
  _head(200, 0, 0);
  _body("eve", 0);
  _body("nt: delta\r\nda", 0);
  uv_run(u3L, UV_RUN_DEFAULT);
  CHECK(!len_w);
  _body("ta: first\r\n\r\n", 0);
  uv_run(u3L, UV_RUN_DEFAULT);
  _expect(0, "start", 200, "event: delta\r\ndata: first\r\n\r\n", c3n);
  _body("", eos_c);
  _expect(1, "continue", 0, "", c3y);
  _drain(2);
  _head(200, 0, 0);
  _body("event: text\nother: nope\n", 0);
  uv_run(u3L, UV_RUN_DEFAULT);
  CHECK(!len_w);
  _body("", eos_c);
  _expect(0, "start", 200, "event: text\nother: nope\n", c3y);
  _drain(1);

  //  Local cancellation is silent. A broken stream terminates with
  //  %cancel only if Iris already received a prefix.
  //
  req_u = _head(200, hed_u, 1);
  _body("pending", 0);
  _cttp_creq_quit(req_u);
  _drain(0);
  _head(200, hed_u, 1);
  _body("pending", 0);
  _body("", "fixture error");
  _expect(0, "start", 504, "", c3y);
  _drain(1);
  _head(200, hed_u, 1);
  _body("partial", 0);
  uv_run(u3L, UV_RUN_DEFAULT);
  _body("", "fixture error");
  _expect(0, "start", 200, "partial", c3n);
  _expect(1, "cancel", 0, "", c3y);
  _drain(2);

  //  Exercise both bounds without waiting ten seconds for timers.
  //
  req_u = _head(200, hed_u, 1);
  for ( c3_w i = 0; i < CTTP_STREAM_CARDS; ++i ) {
    _body("a", 0);
    uv_timer_t* tim_u = req_u->res_u->bat_u;
    CHECK(uv_is_active((uv_handle_t*)tim_u));
    uv_timer_stop(tim_u);
    _cttp_progress(tim_u);
  }
  _body("b", 0);
  uv_run(u3L, UV_RUN_DEFAULT);
  CHECK(CTTP_STREAM_CARDS == len_w);
  _body("c", eos_c);
  _expect(CTTP_STREAM_CARDS, "continue", 0, "bc", c3y);
  _drain(CTTP_STREAM_CARDS + 1);
  req_u = _head(200, hed_u, 1);
  req_u->res_u->tot_d = CTTP_STREAM_BYTES - 1;
  _body("x", 0);
  _body("y", 0);
  uv_run(u3L, UV_RUN_DEFAULT);
  CHECK(!len_w);
  _body("", eos_c);
  _expect(0, "start", 200, "xy", c3y);
  _drain(1);

  h2o_buffer_dispose(&soc_u.input);
  CHECK(!uv_loop_close(u3L));
  fprintf(stderr, "cttp-stream-test: passed\n");
  return 0;
}
