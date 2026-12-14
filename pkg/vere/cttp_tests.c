/// @file
/// Exercise the outgoing HTTP driver with a local HTTPS fixture. The only
/// substitutes are the Arvo wire label and the queue receiving the result.
#include "vere.h"
#include "noun.h"

static u3_ovum* _test_receive(u3_auto* car_u, u3_ovum* egg_u);

#undef u3dc
#define u3dc(txt_c, a, b) u3_nul
#define u3_auto_plan _test_receive
#define u3_cttp_io_init _test_client_init
#include "./io/cttp.c"
#undef u3_cttp_io_init
#undef u3_auto_plan

static c3_w num_w, got_w, bad_w;
static c3_d beg_d[1024];
static const c3_c* crt_c;

static void
_test_trust(void* sto_v)
{
  X509_LOOKUP* lup_u = X509_STORE_add_lookup(sto_v, X509_LOOKUP_file());
  if ( !lup_u || 1 != X509_LOOKUP_load_file(lup_u, crt_c, X509_FILETYPE_PEM) ) {
    fprintf(stderr, "cttp-test: cannot load fixture certificate\n");
    exit(1);
  }
}

static u3_ovum*
_test_receive(u3_auto* car_u, u3_ovum* egg_u)
{
  u3_noun tag, num, dat, typ, hed, bod, fin;
  u3x_trel(egg_u->cad, &tag, &num, &dat);
  u3x_qual(dat, &typ, &hed, &bod, &fin);
  c3_w cod_w = u3h(hed);
  if ( (num > num_w) || !beg_d[num] || (c3y != fin) ||
       (c3n == u3r_sing_c("receive", tag)) || (c3n == u3r_sing_c("start", typ)) ) {
    fprintf(stderr, "cttp-test: invalid or duplicate result\n");
    exit(1);
  }
  if ( 200 == cod_w ) {
    c3_c exp_c[96];
    c3_w len_w = snprintf(exp_c, sizeof(exp_c), "data: %" PRIc3_w "\n\ndata: [DONE]\n\n", num);
    if ( u3_nul == bod || len_w != u3h(u3t(bod)) ||
         c3n == u3r_sing_c(exp_c, u3t(u3t(bod))) ) {
      fprintf(stderr, "cttp-test: mismatched response body\n");
      bad_w++;
    }
  }
  fprintf(stdout, "result %" PRIc3_w " %" PRIc3_w " %" PRIc3_d "\n",
          num, cod_w, (uv_hrtime() - beg_d[num]) / 1000);
  beg_d[num] = 0;
  got_w++;
  u3_ovum_free(egg_u);
  return 0;
}

static void
_test_request(u3_cttp* ctp_u, c3_s por_s, c3_t clo_t)
{
  u3_creq* req_u = c3_calloc(sizeof(*req_u));
  req_u->num_l = ++num_w;
  req_u->sec = c3y;
  req_u->hot_c = strdup("localhost");
  req_u->por_s = por_s;
  req_u->por_c = _cttp_creq_port(por_s);
  req_u->met_c = strdup("POST");
  req_u->url_c = strdup("/fixture");
  u3_noun hed = u3nc(u3i_string("Content-Type"), u3i_string("application/json"));
  u3_noun hes = u3nc(hed, u3_nul);
  if ( clo_t ) {
    hes = u3nc(u3nc(u3i_string("Connection"), u3i_string("close")), hes);
  }
  req_u->hed_u = _cttp_heds_from_noun(hes);
  c3_c buf_c[24576];
  int len_i = snprintf(buf_c, sizeof(buf_c), "{\"id\":%" PRIc3_w "}", num_w);
  memset(buf_c + len_i, ' ', sizeof(buf_c) - len_i);
  req_u->bod_u = _cttp_bod_new(sizeof(buf_c), buf_c);
  _cttp_creq_link(ctp_u, req_u);
  beg_d[num_w] = uv_hrtime();
  _cttp_creq_start(req_u);
}

static void
_test_wake(uv_timer_t* tim_u)
{
  uv_timer_stop(tim_u);
}

static void
_test_wait(c3_w mil_w)
{
  uv_timer_t tim_u;
  uv_timer_init(u3L, &tim_u);
  uv_timer_start(&tim_u, _test_wake, mil_w, 0);
  while ( uv_is_active((uv_handle_t*)&tim_u) ) {
    uv_run(u3L, UV_RUN_ONCE);
  }
  uv_close((uv_handle_t*)&tim_u, 0);
  uv_run(u3L, UV_RUN_NOWAIT);
}

//  No server is required for the default test-bins suite.
//
#define CHECK(x) do {                                         \
    if ( !(x) ) {                                             \
      fprintf(stderr, "cttp-test: line %d: %s\n", __LINE__, #x); \
      return 1;                                               \
    }                                                         \
  } while (0)

static int
_test_policy(void)
{
  u3_cttp ctp_u = {0};
  u3_hbod bod_u = {0};
  u3_creq req_u = {0};
  u3_hhed hed_u = {0};

  req_u.ctp_u = &ctp_u;
  req_u.sec   = c3y;
  req_u.met_c = "POST";
  req_u.hot_c = "localhost";
  req_u.bod_u = &bod_u;
  CHECK(!_cttp_can_keep(&req_u));
  ctp_u.kep_c = "localhost";
  CHECK(_cttp_can_keep(&req_u));
  CHECK(443 == _cttp_tls_port(&req_u));
  req_u.por_s = 1443;
  CHECK(1443 == _cttp_tls_port(&req_u));
  req_u.hot_c = 0;
  CHECK(!_cttp_can_keep(&req_u));
  req_u.hot_c = "other.localhost";
  CHECK(!_cttp_can_keep(&req_u));
  req_u.hot_c = "localhost";
  req_u.sec = c3n;
  CHECK(!_cttp_can_keep(&req_u));
  req_u.sec = c3y;
  req_u.met_c = "GET";
  CHECK(!_cttp_can_keep(&req_u));
  req_u.met_c = "POST";
  req_u.bod_u = 0;
  CHECK(!_cttp_can_keep(&req_u));
  req_u.bod_u = &bod_u;
  req_u.hed_u = &hed_u;
  hed_u.nam_c = "Content-Type";
  hed_u.nam_w = strlen(hed_u.nam_c);
  CHECK(_cttp_can_keep(&req_u));
  c3_c* skip_c[] = {
    "coNNection", "UPGRADE", "proxy-connection", "Host", "Expect",
    "Content-Length", "transfer-encoding", 0
  };
  for ( c3_w i = 0; skip_c[i]; i++ ) {
    hed_u.nam_c = skip_c[i];
    hed_u.nam_w = strlen(hed_u.nam_c);
    CHECK(!_cttp_can_keep(&req_u));
  }
  CHECK(-1 == _cttp_elapsed(1000, 0));
  CHECK(42 == _cttp_elapsed(1000, 43000));
  return 0;
}

static int
_test_cancel(void)
{
  //  An outstanding resolver call owns the cancelled request until
  //  callback, even if the driver exits first. No socket is opened.
  //
  u3_cttp ctp_u = {0};
  u3_creq* req_u = c3_calloc(sizeof(*req_u));
  req_u->sat_e = u3_csat_addr;
  req_u->bod_u = _cttp_bod_new(2, "{}");
  _cttp_creq_link(&ctp_u, req_u);
  _cttp_creq_quit(req_u);
  CHECK(!ctp_u.ceq_u && !req_u->ctp_u && u3_csat_quit == req_u->sat_e);
  uv_getaddrinfo_t* adr_u = c3_calloc(sizeof(*adr_u));
  adr_u->data = req_u;
  _cttp_creq_resolve_cb(adr_u, UV_ECANCELED, 0);
  return 0;
}

int
main(int argc, char** argv)
{
  if ( 1 == argc ) {
    CHECK(!_test_policy());
    CHECK(!_test_cancel());
    fprintf(stderr, "cttp-test: passed\n");
    return 0;
  }
  if ( 7 != argc && 8 != argc ) {
    fprintf(stderr, "cttp-test <crt> <port> <count> <pause-ms> <parallel> <close-at> [cancel-at]\n");
    return 1;
  }
  crt_c = argv[1];
  c3_s por_s = atoi(argv[2]);
  c3_w tot_w = atoi(argv[3]);
  c3_w mil_w = atoi(argv[4]);
  c3_w wid_w = atoi(argv[5]);
  c3_w clo_w = atoi(argv[6]);
  c3_w can_w = (8 == argc) ? atoi(argv[7]) : 0;
  CHECK(tot_w && tot_w < 1024 && wid_w && por_s);
  CHECK(!can_w || (1 == wid_w && can_w <= tot_w));
  u3m_init(1 << 23);
  u3m_pave(c3y);
  u3L = uv_default_loop();
  u3K.ssl_x509_f = _test_trust;
  u3_cttp* ctp_u = (u3_cttp*)_test_client_init(0);
  while ( num_w < tot_w ) {
    for ( c3_w i_w = 0; i_w < wid_w && num_w < tot_w; i_w++ ) {
      _test_request(ctp_u, por_s, num_w + 1 == clo_w);
      if ( num_w == can_w ) {
        //  Wait for real response bytes before cancelling the partial body.
        //
        u3_creq* req_u;
        while ( (req_u = _cttp_creq_find(ctp_u, can_w)) &&
                (!req_u->res_u || !req_u->res_u->bod_u) ) {
          uv_run(u3L, UV_RUN_ONCE);
        }
        CHECK(req_u && req_u->hot_t);
        _cttp_creq_quit(req_u);
        CHECK(!ctp_u->sav_u && !ctp_u->ceq_u);
        beg_d[num_w] = 0;
        got_w++;
      }
    }
    while ( got_w < num_w ) uv_run(u3L, UV_RUN_ONCE);
    if ( mil_w && num_w < tot_w ) _test_wait(mil_w);
  }
  _cttp_io_exit(&ctp_u->car_u);
  uv_run(u3L, UV_RUN_DEFAULT);
  return (got_w != tot_w || bad_w || uv_loop_close(u3L));
}
