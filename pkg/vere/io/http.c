/// @file

#include "vere.h"

#include "h2o.h"
#include "noun.h"
#include "openssl/err.h"
#include "openssl/ssl.h"
#include "version.h"

//  general flow after registering request handlers:
//
//    _http_*_accept handlers receive the request as h2o_req_t.
//    if not _http_rec_sane, respond and return early.
//    _http_req_prepare to retrieve u3_hcon and create u3_hreq.
//    if that was lazy, figure out the appropriate _http_*_register to call
//    proceed with specific request handling logic
//

/** Global variables.
**/
typedef struct _u3_h2o_serv {
  h2o_globalconf_t fig_u;             //  h2o global config
  h2o_context_t    ctx_u;             //  h2o ctx
  h2o_accept_ctx_t cep_u;             //  h2o accept ctx
  h2o_hostconf_t*  hos_u;             //  h2o host config
  h2o_handler_t*   han_u;             //  h2o request handler
} u3_h2o_serv;

/* u3_rsat: http request state.
*/
  typedef enum {
    u3_rsat_init = 0,                   //  initialized
    u3_rsat_plan = 1,                   //  planned
    u3_rsat_peek = 2,                   //  peek planned
    u3_rsat_ripe = 3,                   //  responding
  } u3_rsat;

/* u3_hreq: incoming http request.
*/
  typedef struct _u3_hreq {
    h2o_req_t*       rec_u;             //  h2o request
    c3_w             seq_l;             //  sequence within connection
    u3_rsat          sat_e;             //  request state
    u3_weak          hed;               //  nounified headers w/ host
    u3_weak          con;               //  request context (sec, host, target)
    uv_timer_t*      tim_u;             //  timeout
    void*            gen_u;             //  response generator
    struct _u3_preq* peq_u;             //  scry-backed (rsat_peek only)
    struct _u3_hcon* hon_u;             //  connection backlink
    struct _u3_hreq* nex_u;             //  next in connection's list
    struct _u3_hreq* pre_u;             //  prev in connection's list
  } u3_hreq;

  /* u3_preq: scry-backed http request.
  */
    typedef struct _u3_preq {
      struct _u3_hreq* req_u;           //  originating request (nullable)
      struct _u3_httd* htd_u;           //  device backpointer
      u3_noun          pax;             //  partial scry path
      c3_o             lat_o;           //  was scry with local auth
      c3_o             las_o;           //  was scry at now
    } u3_preq;

/* u3_hcon: incoming http connection.
*/
  typedef struct _u3_hcon {
    uv_tcp_t         wax_u;             //  client stream handler
    h2o_conn_t*      con_u;             //  h2o connection
    h2o_socket_t*    sok_u;             //  h2o connection socket
    c3_w             ipf_w;             //  client ipv4
    c3_w             coq_l;             //  connection number
    c3_w             seq_l;             //  next request number
    struct _u3_http* htp_u;             //  server backlink
    struct _u3_hreq* req_u;             //  request list
    struct _u3_hcon* nex_u;             //  next in server's list
    struct _u3_hcon* pre_u;             //  prev in server's list
  } u3_hcon;

/* u3_http: http server.
*/
  typedef struct _u3_http {
    uv_tcp_t         wax_u;             //  server stream handler
    void*            h2o_u;             //  libh2o configuration
    c3_w             sev_l;             //  server number
    c3_w             coq_l;             //  next connection number
    c3_s             por_s;             //  running port
    c3_o             dis;               //  manually-configured port
    c3_o             sec;               //  logically secure
    c3_o             lop;               //  loopback-only
    c3_o             liv;               //  c3n == shutdown
    struct _u3_hcon* hon_u;             //  connection list
    struct _u3_http* nex_u;             //  next in list
    struct _u3_httd* htd_u;             //  device backpointer
  } u3_http;

  typedef struct _u3_cert {
    u3_noun          tuf;               //  domain (as turf, %$ == *)
    uv_buf_t         key_u;             //  PEM RSA private key
    uv_buf_t         cer_u;             //  PEM certificate chain
    SSL_CTX*         ctx_u;             //  domain-specific SSL context
    struct _u3_cert* nex_u;
  } u3_cert;

/* u3_form: http config from %eyre
*/
  typedef struct _u3_form {
    c3_o             old;               //  true for old eyres, degraded
    u3_noun          dom;               //  known root domains (set turf)
    c3_o             rip;               //  risk/ip mode enabled
    c3_o             log;               //  keep access log
    c3_o             red;               //  redirect to HTTPS
    struct _u3_cert* cer_u;             //  available certs
  } u3_form;

/* u3_hfig: general http configuration
*/
  typedef struct _u3_hfig {
    u3_form*         for_u;             //  config from %eyre
    c3_c*            key_c;             //  auth token key
    c3_w             key_w;             //  auth token key length
    u3_noun          ses;               //  sessions (map @uv [identity @da])
    u3_noun          bem;               //  embedder desks (set desk)
    struct _u3_hreq* seq_u;             //  open slog requests
    struct _u3_hreq* siq_u;             //  open spin requests
    uv_timer_t*      sit_u;             //  stream heartbeat
    uv_timer_t*      sin_u;             //  spinner stream timer
  } u3_hfig;

/* u3_httd: general http device
*/
typedef struct _u3_httd {
  u3_auto            car_u;             //  driver
  c3_w               sev_l;             //  instance number
  u3_hfig            fig_u;             //  http configuration
  u3_http*           htp_u;             //  http servers
  SSL_CTX*           tls_u;             //  server SSL_CTX*
  u3p(u3h_root)      sax_p;             //  url->scry cache
  u3p(u3h_root)      nax_p;             //  scry->noun cache
  u3t_spin*          stk_u;             //  spin stack
} u3_httd;

static u3_weak _http_req_to_httq(u3_hreq* req_u);
static u3_hreq* _http_req_prepare(h2o_req_t* rec_u, u3_hreq* (*new_f)(u3_hcon*, h2o_req_t*));
static void _http_req_register_cleanup(u3_hreq* req_u, void (*done_f)(void*));
static void _http_serv_free(u3_http* htp_u);
static void _http_serv_start_all(u3_httd* htd_u);
static void _http_form_free(u3_httd* htd_u);
static void _http_start_respond(u3_hreq* req_u,
                    u3_noun status,
                    u3_noun headers,
                    u3_noun data,
                    u3_noun complete);
static void _http_spin_timer_cb(uv_timer_t* tim_u);

static const c3_i TCP_BACKLOG = 16;
static const c3_w HEARTBEAT_TIMEOUT = 20 * 1000;
static const c3_w SPIN_TIMER = 100; // XX make this a command line arguement
static const c3_w SPIN_READ_TRIES = 16; // seqlock snapshot attempts per tick

/* _http_close_cb(): uv_close_cb that just free's handle
*/
static void
_http_close_cb(uv_handle_t* han_u)
{
  c3_free(han_u);
}

/* _http_vec_to_meth(): convert h2o_iovec_t to meth
*/
static u3_weak
_http_vec_to_meth(h2o_iovec_t vec_u)
{
  return h2o_memis(vec_u.base, vec_u.len, H2O_STRLIT("GET")) ? u3i_string("GET") :
         h2o_memis(vec_u.base, vec_u.len, H2O_STRLIT("PUT")) ? u3i_string("PUT")  :
         h2o_memis(vec_u.base, vec_u.len, H2O_STRLIT("POST")) ? u3i_string("POST") :
         h2o_memis(vec_u.base, vec_u.len, H2O_STRLIT("HEAD")) ? u3i_string("HEAD") :
         h2o_memis(vec_u.base, vec_u.len, H2O_STRLIT("CONNECT")) ? u3i_string("CONNECT") :
         h2o_memis(vec_u.base, vec_u.len, H2O_STRLIT("DELETE")) ? u3i_string("DELETE") :
         h2o_memis(vec_u.base, vec_u.len, H2O_STRLIT("OPTIONS")) ? u3i_string("OPTIONS") :
         h2o_memis(vec_u.base, vec_u.len, H2O_STRLIT("TRACE")) ? u3i_string("TRACE") :
         // TODO ??
         // ( 0 == strncmp(vec_u.base, "PATCH",   vec_u.len) ) ? c3__patc :
         u3_none;
}

/* _http_vec_to_atom(): convert h2o_iovec_t to atom (cord)
*/
static u3_noun
_http_vec_to_atom(h2o_iovec_t vec_u)
{
  return u3i_bytes(vec_u.len, (const c3_y*)vec_u.base);
}

/* _http_vec_to_octs(): convert h2o_iovec_t to (unit octs)
*/
static u3_noun
_http_vec_to_octs(h2o_iovec_t vec_u)
{
  if ( 0 == vec_u.len ) {
    return u3_nul;
  }

  // XX correct size_t -> atom?
  return u3nt(u3_nul, u3i_chubs(1, (const c3_d*)&vec_u.len),
                      _http_vec_to_atom(vec_u));
}

/* _cttp_bods_free(): free body structure.
*/
static void
_cttp_bods_free(u3_hbod* bod_u)
{
  while ( bod_u ) {
    u3_hbod* nex_u = bod_u->nex_u;

    c3_free(bod_u);
    bod_u = nex_u;
  }
}

/* _cttp_bod_from_octs(): translate octet-stream noun into body.
*/
static u3_hbod*
_cttp_bod_from_octs(u3_noun oct)
{
  c3_w len_w;

  if ( !_(u3a_is_cat(u3h(oct))) ) {     //  2GB max
    u3m_bail(c3__fail); return 0;
  }
  len_w = u3h(oct);

  {
    u3_hbod* bod_u = c3_malloc(1 + len_w + sizeof(*bod_u));
    bod_u->hun_y[len_w] = 0;
    bod_u->len_w = len_w;
    u3r_bytes(0, len_w, bod_u->hun_y, u3t(oct));

    bod_u->nex_u = 0;

    u3z(oct);
    return bod_u;
  }
}

/* _cttp_bods_to_vec(): translate body buffers to array of h2o_iovec_t
*/
static h2o_iovec_t*
_cttp_bods_to_vec(u3_hbod* bod_u, c3_w* tot_w)
{
  h2o_iovec_t* vec_u;
  c3_w len_w;

  {
    u3_hbod* bid_u = bod_u;
    len_w = 0;

    while( bid_u ) {
      len_w++;
      bid_u = bid_u->nex_u;
    }
  }

  vec_u = c3_malloc(sizeof(h2o_iovec_t) * len_w);
  len_w = 0;

  while( bod_u ) {
    vec_u[len_w] = h2o_iovec_init(bod_u->hun_y, bod_u->len_w);
    len_w++;
    bod_u = bod_u->nex_u;
  }

  *tot_w = len_w;

  return vec_u;
}

/* _http_heds_free(): free header linked list
*/
static void
_http_heds_free(u3_hhed* hed_u)
{
  while ( hed_u ) {
    u3_hhed* nex_u = hed_u->nex_u;

    c3_free(hed_u->nam_c);
    c3_free(hed_u->val_c);
    c3_free(hed_u);
    hed_u = nex_u;
  }
}

/* _http_hed_new(): create u3_hhed from nam/val cords
*/
static u3_hhed*
_http_hed_new(u3_atom nam, u3_atom val)
{
  c3_w     nam_w = u3r_met(3, nam);
  c3_w     val_w = u3r_met(3, val);
  u3_hhed* hed_u = c3_malloc(sizeof(*hed_u));

  hed_u->nam_c = c3_malloc(1 + nam_w);
  hed_u->val_c = c3_malloc(1 + val_w);
  hed_u->nam_c[nam_w] = 0;
  hed_u->val_c[val_w] = 0;
  hed_u->nex_u = 0;
  hed_u->nam_w = nam_w;
  hed_u->val_w = val_w;

  u3r_bytes(0, nam_w, (c3_y*)hed_u->nam_c, nam);
  u3r_bytes(0, val_w, (c3_y*)hed_u->val_c, val);

  return hed_u;
}

/* _http_req_headers(): get or construct request headers as nouns
*/
static u3_noun  //REVIEW  should always `u3k` when returning?
_http_req_headers(u3_hreq* req_u)
{
  if ( u3_none != req_u->hed ) return req_u->hed;

  h2o_header_t* hed_u = req_u->rec_u->headers.entries;
  c3_d          hed_d = req_u->rec_u->headers.size;
  c3_d dex_d  = hed_d;
  h2o_header_t deh_u;

  req_u->hed = u3_nul;
  while ( 0 < dex_d ) {
    deh_u = hed_u[--dex_d];
    req_u->hed = u3nc(u3nc(_http_vec_to_atom(*deh_u.name),
                           _http_vec_to_atom(deh_u.value)), req_u->hed);
  }
  req_u->hed = u3nc(u3nc(u3i_string("host"),
                         _http_vec_to_atom(req_u->rec_u->authority)), req_u->hed);
  return req_u->hed;
}

/* _http_req_context(): get or construct request context as nouns
*
*     writes the result into req_u->con.
*     returns c3y if the request's target was recognized,
*     returns c3n if the request's target is unknown.
*/
static c3_o
_http_req_context(u3_hreq* req_u)
{
  if ( u3_none != req_u->con ) return c3y;
  u3_form* for_u = req_u->hon_u->htp_u->htd_u->fig_u.for_u;

  u3_noun con = u3do("request-context:eyre-util", u3nq(
    u3nc(u3k(for_u->dom), u3k(for_u->rip)),
    u3k(req_u->hon_u->htp_u->sec),
    u3nc(c3__ipv4, u3i_words(1, &req_u->hon_u->ipf_w)),
    u3k(_http_req_headers(req_u))
  ));

  if ( u3_nul == con ) {
    return c3n;
  } else {
    req_u->con = u3k(u3t(con));
    //  if the request will go to old eyre, pretend it came over an insecure
    //  connection always. this avoids narrow defensive behavior which old
    //  eyre doesn't expect or deliver on. (in particular, this avoids looking
    //  at __Host- prefixed cookies, which old eyre never used.)
    //
    if ( c3y == for_u->old ) {
      req_u->con = u3i_edit(req_u->con, 2, c3n);
    }
    u3z(con);
    return c3y;
  }
}

/* _http_heds_from_noun(): convert (list (pair @t @t)) to u3_hhed
*/
static u3_hhed*
_http_heds_from_noun(u3_noun hed)
{
  u3_noun deh = hed;
  u3_noun i_hed;

  u3_hhed* hed_u = 0;

  while ( u3_nul != hed ) {
    i_hed = u3h(hed);
    u3_hhed* nex_u = _http_hed_new(u3h(i_hed), u3t(i_hed));
    nex_u->nex_u = hed_u;

    hed_u = nex_u;
    hed = u3t(hed);
  }

  u3z(deh);
  return hed_u;
}

/* _http_req_to_auth_request(): construct $auth-request:eyre-util
*/
static u3_noun
_http_req_to_auth_request(u3_hreq* req_u,
                          u3_noun pathowner)  //TODO  u3_weak ?
{
  h2o_req_t* rec_u = req_u->rec_u;
  u3_noun met = _http_vec_to_meth(rec_u->method);  //  assumed safe at this point
  u3_noun hed = u3k(_http_req_headers(req_u));

  return u3nq(u3k(req_u->con), pathowner, met, hed);
}

static u3_noun  //  $auth-res tag
_http_req_new_auth(u3_hreq* req_u, u3_noun pathowner, u3_noun* identity)
{
  u3_noun tag;
  u3_hfig fig_u = req_u->hon_u->htp_u->htd_u->fig_u;

  u3_weak req = _http_req_to_auth_request(req_u, pathowner);
  if ( u3_none == req ) {
    return u3i_string("reject");
  }

  {
    u3_noun our = u3i_chubs(2, req_u->hon_u->htp_u->htd_u->car_u.pir_u->who_d);

    struct timeval tim_tv;
    gettimeofday(&tim_tv, 0);
    u3_noun now = u3m_time_in_tv(&tim_tv);

    u3_noun dom = u3k(fig_u.for_u->dom);
    u3_noun ses = u3k(fig_u.ses);
    u3_noun bem = u3k(fig_u.bem);

    //TODO  could %have non-local identity!
    u3_noun res = u3do( "extract-easy:auth:eyre-util",
                        u3nq(our, now, dom, u3nt(bem, req, ses)) );
    tag = u3k(u3h(u3t(res)));

    //  if caller cares to know the scope, and we %have auth,
    //  write it into their noun
    //
    if ( 0 != identity && c3y == u3r_sing_c("have", tag) ) {
      *identity = u3k(u3t(u3t(u3t(res))));  //  identity.res
    }

    u3z(res);
  }

  return tag;
}

//REVIEW  maybe most callsites want to respect %negotiate?
static c3_o
_http_req_easy_is_local_auth(u3_hreq* req_u, u3_noun pathowner)
{
  u3_noun identity = u3_none;
  u3_noun auth = _http_req_new_auth(req_u, pathowner, &identity);
  c3_o out = ( c3y == u3r_sing_c("have", auth)
            && c3y == u3r_sing_c("ours", u3h(u3h(identity))) )
        ? c3y
        : c3n;
  u3z(auth);
  u3z(identity);
  return out;
}

/* _http_req_find(): find http request in connection by sequence.
*/
static u3_hreq*
_http_req_find(u3_hcon* hon_u, c3_w seq_l)
{
  u3_hreq* req_u = hon_u->req_u;

  //  XX glories of linear search
  //
  while ( req_u ) {
    if ( seq_l == req_u->seq_l ) {
      return req_u;
    }
    req_u = req_u->nex_u;
  }
  return 0;
}

/* _http_req_link(): link http request to connection
*/
static void
_http_req_link(u3_hcon* hon_u, u3_hreq* req_u)
{
  req_u->hon_u = hon_u;
  req_u->seq_l = hon_u->seq_l++;
  req_u->nex_u = hon_u->req_u;

  if ( 0 != req_u->nex_u ) {
    req_u->nex_u->pre_u = req_u;
  }
  hon_u->req_u = req_u;
}

/* _http_req_unlink(): remove http request from connection
*/
static void
_http_req_unlink(u3_hreq* req_u)
{
  if ( 0 != req_u->pre_u ) {
    req_u->pre_u->nex_u = req_u->nex_u;

    if ( 0 != req_u->nex_u ) {
      req_u->nex_u->pre_u = req_u->pre_u;
    }
  }
  else {
    req_u->hon_u->req_u = req_u->nex_u;

    if ( 0 != req_u->nex_u ) {
      req_u->nex_u->pre_u = 0;
    }
  }
}

/* _http_spin_link(): store spin stack request in state
*/
static void
_http_spin_link(u3_hcon* hon_u, u3_hreq* req_u)
{
  u3_hfig* fig_u = &hon_u->htp_u->htd_u->fig_u;
  req_u->hon_u = hon_u;
  req_u->seq_l = hon_u->seq_l++;
  req_u->nex_u = fig_u->siq_u;

  if ( 0 != req_u->nex_u ) {
    req_u->nex_u->pre_u = req_u;
  } else {
    uv_timer_start(fig_u->sin_u, _http_spin_timer_cb, SPIN_TIMER, 0);
  }
  fig_u->siq_u = req_u;
}

/* _http_seq_link(): store slog stream request in state
*/
static void
_http_seq_link(u3_hcon* hon_u, u3_hreq* req_u)
{
  u3_hfig* fig_u = &hon_u->htp_u->htd_u->fig_u;
  req_u->hon_u = hon_u;
  req_u->seq_l = hon_u->seq_l++;
  req_u->nex_u = fig_u->seq_u;

  if ( 0 != req_u->nex_u ) {
    req_u->nex_u->pre_u = req_u;
  }
  fig_u->seq_u = req_u;
}

/* _http_spin_unlink(): remove spin stack request from state
*/
static void
_http_spin_unlink(u3_hreq* req_u)
{
  u3_hfig* fig_u = &req_u->hon_u->htp_u->htd_u->fig_u;
  if ( 0 != req_u->pre_u ) {
    req_u->pre_u->nex_u = req_u->nex_u;

    if ( 0 != req_u->nex_u ) {
      req_u->nex_u->pre_u = req_u->pre_u;
    }
  }
  else {
    fig_u->siq_u = req_u->nex_u;

    if ( 0 != req_u->nex_u ) {
      req_u->nex_u->pre_u = 0;
    }
    else if (req_u->tim_u != NULL) {
        uv_timer_stop(req_u->tim_u);
    }
  }
}

/* _http_seq_unlink(): remove slog stream request from state
*/
static void
_http_seq_unlink(u3_hreq* req_u)
{
  u3_hfig* fig_u = &req_u->hon_u->htp_u->htd_u->fig_u;
  if ( 0 != req_u->pre_u ) {
    req_u->pre_u->nex_u = req_u->nex_u;

    if ( 0 != req_u->nex_u ) {
      req_u->nex_u->pre_u = req_u->pre_u;
    }
  }
  else {
    fig_u->seq_u = req_u->nex_u;

    if ( 0 != req_u->nex_u ) {
      req_u->nex_u->pre_u = 0;
    }
  }
}

/* _http_req_to_duct(): translate srv/con/req to duct
*/
static u3_noun
_http_req_to_duct(u3_hreq* req_u)
{
  return u3nc(u3i_string("http-server"),
              u3nq(u3dc("scot", c3__uv, req_u->hon_u->htp_u->sev_l),
                   u3dc("scot", c3__ud, req_u->hon_u->coq_l),
                   u3dc("scot", c3__ud, req_u->seq_l),
                   u3_nul));
}

/* _http_req_kill(): kill http request in %eyre.
*/
static void
_http_req_kill(u3_hreq* req_u)
{
  u3_httd* htd_u = req_u->hon_u->htp_u->htd_u;
  u3_noun wir    = _http_req_to_duct(req_u);
  u3_noun cad    = u3nc(u3i_string("cancel-request"), u3_nul);

  u3_auto_plan(&htd_u->car_u, u3_ovum_init(0, c3__e, wir, cad));
}

typedef struct _u3_hgen {
  h2o_generator_t neg_u;             // response callbacks
  c3_o            red;               // ready to send
  enum {                             //
    u3_hgen_wait = 0,                //  more expected
    u3_hgen_done = 1,                //  complete
    u3_hgen_fail = 2                 //  failed
  } sat_e;
  u3_hbod*        bod_u;             // pending body
  u3_hbod*        nud_u;             // pending free
  u3_hhed*        hed_u;             // pending free
  u3_hreq*        req_u;             // originating request
} u3_hgen;

/* _http_req_close(): clean up & deallocate request
*/
static void
_http_req_close(u3_hreq* req_u)
{
  //  client canceled request before response
  //
  if ( u3_rsat_plan == req_u->sat_e ) {
    _http_req_kill(req_u);
  }

  if ( u3_rsat_peek == req_u->sat_e && req_u->peq_u ) {
    req_u->peq_u->req_u = 0;
  }


  if ( 0 != req_u->tim_u ) {
    uv_close((uv_handle_t*)req_u->tim_u, _http_close_cb);
    req_u->tim_u = 0;
  }

  u3z(req_u->hed);
  u3z(req_u->con);
}

/* _http_req_done(): request finished, deallocation callback
*/
static void
_http_req_done(void* ptr_v)
{
  u3_hreq* req_u = *(u3_hreq**)ptr_v;
  _http_req_close(req_u);
  _http_req_unlink(req_u);
}

/* _http_spin_done(): spin stackrequest finished, deallocation callback
*/
static void
_http_spin_done(void* ptr_v)
{
  u3_hreq* siq_u = *(u3_hreq**)ptr_v;
  _http_req_close(siq_u);
  _http_spin_unlink(siq_u);
}

/* _http_seq_done(): slog stream request finished, deallocation callback
*/
static void
_http_seq_done(void* ptr_v)
{
  u3_hreq* seq_u = *(u3_hreq**)ptr_v;
  _http_req_close(seq_u);
  _http_seq_unlink(seq_u);
}

static void
_http_req_register(u3_hreq* req_u)
{
  _http_req_link(req_u->hon_u, req_u);
  _http_req_register_cleanup(req_u, _http_req_done);
}

static void
_http_spin_register(u3_hreq* req_u)
{
  _http_spin_link(req_u->hon_u, req_u);
  _http_req_register_cleanup(req_u, _http_spin_done);
}

static void
_http_seq_register(u3_hreq* req_u)
{
  _http_seq_link(req_u->hon_u, req_u);
  _http_req_register_cleanup(req_u, _http_seq_done);
}

static void
_http_hgen_send(u3_hgen* gen_u);

/* _http_req_timer_cb(): request timeout callback
*/
static void
_http_req_timer_cb(uv_timer_t* tim_u)
{
  u3_hreq* req_u = tim_u->data;

  switch ( req_u->sat_e ) {
    case u3_rsat_init: u3_assert(0);

    case u3_rsat_plan: {
      _http_req_kill(req_u);
      req_u->sat_e = u3_rsat_ripe;

      c3_c* msg_c = "gateway timeout";
      h2o_send_error_generic(req_u->rec_u, 504, msg_c, msg_c, 0);
    } break;

    case u3_rsat_peek: {
      req_u->peq_u->req_u = 0;
      c3_c* msg_c = "gateway timeout";
      h2o_send_error_generic(req_u->rec_u, 504, msg_c, msg_c, 0);
    } break;

    case u3_rsat_ripe: {
      u3_hgen* gen_u = req_u->gen_u;

      //  inform %eyre if response was incomplete
      //
      if ( u3_hgen_wait == gen_u->sat_e ) {
        _http_req_kill(req_u);
      }

      gen_u->sat_e = u3_hgen_fail;

      if ( c3y == gen_u->red ) {
        _http_hgen_send(gen_u);
      }
    } break;
  }
}

/* _http_req_new_lazy(): _http_req_new but "lazy" in linking & registering cleanup
*
*    caller MUST call exactly one _http_*_register() with the u3_hreq*!
*
*/
static u3_hreq*
_http_req_new_lazy(u3_hcon* hon_u, h2o_req_t* rec_u)
{
  u3_hreq* req_u = h2o_mem_alloc_pool(&rec_u->pool, sizeof(*req_u));
  memset(req_u, 0, sizeof(*req_u));
  req_u->rec_u = rec_u;
  req_u->hon_u = hon_u;
  return req_u;
}

/* _http_req_new(): allocate standard vere http request
*/
static u3_hreq*
_http_req_new(u3_hcon* hon_u, h2o_req_t* rec_u)
{

  u3_hreq* req_u = _http_req_new_lazy(hon_u, rec_u);
  _http_req_register(req_u);
  return req_u;
}

static void
_http_cache_respond(u3_hreq* req_u, u3_noun nun);

static void
_http_scry_respond(u3_hreq* req_u, u3_noun nun);

typedef struct _byte_range {
  c3_z beg_z;
  c3_z end_z;
} byte_range;

/* _chunk_align(): align range to a nearby chunk
*/
static void
_chunk_align(byte_range* rng_u)
{
  c3_z siz_z = 4194304;  // 4MiB

  if ( SIZE_MAX != rng_u->beg_z ) {
    if ( rng_u->beg_z > rng_u->end_z ) {
      rng_u->beg_z = SIZE_MAX;
      rng_u->end_z = SIZE_MAX;
    }
    else {
      // XX an out-of-bounds request could be aligned to in-bounds
      // resulting in a 200 or 206 response instead of 416.
      // browsers should have the total length from content-range,
      // and send reasonable range requests.
      //
      rng_u->beg_z = (rng_u->beg_z / siz_z) * siz_z;
      rng_u->end_z = (rng_u->beg_z + siz_z) - 1;
    }
  }
  else if ( SIZE_MAX != rng_u->end_z ) {
    // round up to multiple of siz_z
    rng_u->end_z = siz_z * ((rng_u->end_z / siz_z) + 1);
  }
}

/* _parse_range(): get a range from '-' delimited text
*/
static byte_range
_parse_range(c3_c* txt_c, c3_w len_w)
{
  c3_c* hep_c = memchr(txt_c, '-', len_w);
  byte_range rng_u;
  rng_u.beg_z = SIZE_MAX;
  rng_u.end_z = SIZE_MAX;

  if ( hep_c ) {
    rng_u.beg_z = h2o_strtosize(txt_c, hep_c - txt_c);
    rng_u.end_z = h2o_strtosize(hep_c + 1, len_w - ((hep_c + 1) - txt_c));
    // strange -> [SIZE_MAX SIZE_MAX]
    if (  ((SIZE_MAX == rng_u.beg_z) && (hep_c != txt_c))
       || ((SIZE_MAX == rng_u.end_z) && (len_w - ((hep_c + 1) - txt_c) > 0))
       || ((SIZE_MAX != rng_u.beg_z) && (rng_u.beg_z > rng_u.end_z)) )
    {
      rng_u.beg_z = SIZE_MAX;
      rng_u.end_z = SIZE_MAX;
    }
  }
  return rng_u;
}

/* _get_range(): get a _byte_range from headers
*/
static c3_o
_get_range(h2o_headers_t req_headers, byte_range* rng_u)
{
  rng_u->beg_z = SIZE_MAX;
  rng_u->end_z = SIZE_MAX;

  c3_w inx_w = h2o_find_header(&req_headers, H2O_TOKEN_RANGE, -1);
  if ( c3_w_max == inx_w) {
    return c3n;
  }

  if (  (req_headers.entries[inx_w].value.len >= 6)
     && (0 == memcmp("bytes=", req_headers.entries[inx_w].value.base, 6)) )
  {
    byte_range tmp_u = _parse_range(req_headers.entries[inx_w].value.base + 6,
                                    req_headers.entries[inx_w].value.len - 6);
    rng_u->beg_z = tmp_u.beg_z;
    rng_u->end_z = tmp_u.end_z;
  }

  return c3y;
}

/* _http_scry_cb(): respond and maybe cache scry result
*/
static void
_http_scry_cb(void* vod_p, u3_noun nun)
{
  u3_preq* peq_u = vod_p;
  u3_httd* htd_u = peq_u->htd_u;
  u3_hreq* req_u = peq_u->req_u;

  if ( req_u ) {
    u3_assert(u3_rsat_peek == req_u->sat_e);
    req_u->peq_u = 0;
    _http_scry_respond(req_u, u3k(nun));
  }

  // cache only if peek was not at now, and nun isn't u3_nul
  if (  (c3n == peq_u->las_o)
     && (u3_nul != nun) )
  {
    //NOTE  provenance already in the pax, auth affects the gang in this
    //      binary way (local vs other), so this uniquely identifies the
    //      scry response
    //TODO  cache doesn't bust if permissions change...
    u3_noun key = u3nc(u3k(peq_u->lat_o), u3k(peq_u->pax));
    u3h_put(htd_u->nax_p, key, nun);
    u3z(key);
  }
  else {
    u3z(nun);
  }

  u3z(peq_u->pax);
  c3_free(peq_u);
}

/* _beam: ship desk case spur
*/
typedef struct _beam {
  u3_weak  who;
  u3_weak  des;
  u3_weak  cas;
  u3_weak  pur;
} beam;

/* _free_beam(): free a beam
*/
static void
_free_beam(beam* bem)
{
  u3z(bem->who);
  u3z(bem->des);
  u3z(bem->cas);
  u3z(bem->pur);
}

/* _get_beam(): get a _beam from url
*/
static beam
_get_beam(u3_hreq* req_u, c3_c* txt_c, c3_w len_w, c3_o* las_o)
{
  beam bem = {u3_none, u3_none, u3_none, u3_none};

  //  get beak
  //
  for ( c3_h i_h = 0; i_h < 3; ++i_h ) {
    u3_weak* wer;
    if ( 0 == i_h ) {
      wer = &bem.who;
    }
    else if ( 1 == i_h ) {
      wer = &bem.des;
    }
    else {
      wer = &bem.cas;
    }

    // find '//'
    if (  (len_w >= 2)
       && ('/' == txt_c[0])
       && ('/' == txt_c[1]) )
    {
      *wer = u3_nul;
      txt_c++;
      len_w--;
    }
    // skip '/'
    else if ( (len_w > 0) && ('/' == txt_c[0]) ) {
      txt_c++;
      len_w--;
    }

    // '='
    if ( (len_w > 0) && ('=' == txt_c[0]) ) {
      if ( 0 == i_h ) {
        u3_http* htp_u = req_u->hon_u->htp_u;
        u3_httd* htd_u = htp_u->htd_u;
        *wer = u3dc("scot", 'p', u3i_chubs(2, htd_u->car_u.pir_u->who_d));
      }
      else if ( 1 == i_h ) {
        *wer = c3__base;
      }
      else {
        *las_o = c3y;
        // if you are seeing scries with the case %bad/6.578.530/6578530
        // then this placeholder value is used somewhere even though it
        // shouldn't be
        //
        *wer = c3__bad;
      }
      txt_c++;
      len_w--;
    }
    // slice cord
    else {
      c3_c* nex_c;
      c3_c* tis_c = memchr(txt_c, '=', len_w);
      c3_c* fas_c = memchr(txt_c, '/', len_w);

      if ( tis_c && fas_c ) {
        nex_c = c3_min(tis_c, fas_c);
      }
      else {
        nex_c = ( tis_c ) ? tis_c : fas_c;
      }

      if ( !nex_c ) {
        *wer = u3_none;
        return bem;
      }
      else {
        c3_w dif_w = (c3_p)(nex_c - txt_c);
        *wer = u3i_bytes(dif_w, (const c3_y*)txt_c);
        txt_c = nex_c;
        len_w = len_w - dif_w;
      }
    }
  }

  // get spur
  u3_noun tmp = u3dc("rush", u3i_bytes(len_w, (const c3_y*)txt_c), u3v_wish("stap"));
  bem.pur = ( u3_nul == tmp ) ? u3_none : u3k(u3t(tmp));
  u3z(tmp);

  return bem;
}

/* _http_redirect_domain(): 303 to //(desk.)host(/url)
*
*    root is [domain=turf port=(unit @ud)] and is RETAINED
*/
static void
_http_redirect_domain(h2o_req_t* rec_u, u3_noun root, u3_weak desk)
{
  u3_hreq*    req_u;
  h2o_iovec_t loc_u;
  u3_noun     hed;

  h2o_iovec_t host;
  {
    u3_noun hos = u3do("host-string:host-util:eyre-util", u3k(root));
    c3_w len_w = u3r_met(3, hos);

    host = h2o_iovec_init(
      h2o_mem_alloc_pool(&rec_u->pool, len_w),
      len_w
    );

    u3r_bytes(0, len_w, (c3_y*)host.base, hos);
    u3z(hos);
  }

  req_u = _http_req_prepare(rec_u, _http_req_new);
  req_u->sat_e = u3_rsat_plan;

  if ( u3_none == desk ) {
    loc_u = h2o_concat(&rec_u->pool,
                       h2o_iovec_init(H2O_STRLIT("//")),
                       host,
                       rec_u->input.path);
  }
  else {
    c3_w        des_w = u3r_met(3, desk);
    h2o_iovec_t des_u;

    des_u.base = h2o_mem_alloc_pool(&rec_u->pool, des_w);
    des_u.len  = des_w;
    u3r_bytes(0, des_w, (c3_y*)des_u.base, desk);

    loc_u = h2o_concat(&rec_u->pool,
                       h2o_iovec_init(H2O_STRLIT("//")),
                       des_u,
                       h2o_iovec_init(H2O_STRLIT(".")),
                       host,
                       rec_u->input.path);
  }

  hed = u3nl(
    u3nc(u3i_string("Location"),
         u3i_bytes(loc_u.len, (const c3_y*)loc_u.base)));

  _http_start_respond(req_u, 303, hed, u3_nul, c3y);
}

//TODO  can imagine implementing this in terms of _http_redirect_domain
//      at most call-sites...
static void
_http_jump_respond(h2o_req_t* rec_u)
{
  u3_hreq* req_u = _http_req_prepare(rec_u, _http_req_new);
  req_u->sat_e   = u3_rsat_plan;

  c3_c*      loc = c3_malloc(rec_u->input.path.len + 13);
  snprintf( loc, rec_u->input.path.len + 13, "%s%s",
            "/~/holm/jump", rec_u->input.path.base );

  u3_noun    hed = u3nl(u3nc(u3i_string("Location"),
                              u3i_string(loc)));
  _http_start_respond(req_u, 307, hed, u3_nul, c3y);

  c3_free(loc);
}

/* _http_peek_dispatch(): dispatch peek request. RETAINS gang, spur, bem
 * RETAINS req_u->peq_u and req_u->peq_u->pax if c3n is returned (no peek
 * was queued), TRANSFERS them if c3y was returned
*/
static c3_o
_http_peek_dispatch(u3_hreq* req_u, beam* bem_u, u3_noun gang, u3_noun spur)
{
  u3_http* htp_u = req_u->hon_u->htp_u;
  u3_httd* htd_u = htp_u->htd_u;

  if ( c3y == req_u->peq_u->las_o ) {
    c3_o pro_o;
    u3_noun our = u3dc("scot", 'p', u3i_chubs(2, htd_u->car_u.pir_u->who_d));
    if ( c3y == u3r_sing(our, bem_u->who) ) {
      pro_o = c3y;
      u3_pier_peek_last(htd_u->car_u.pir_u, u3k(gang), c3__ex,
        u3k(bem_u->des), u3k(spur), req_u->peq_u, _http_scry_cb);
    }
    else {
      pro_o = c3n;
      c3_c* msg_c = "bad request";
      h2o_send_error_generic(req_u->rec_u, 400, msg_c, msg_c, 0);
    }
    u3z(our);
    return pro_o;
  }
  else {
    c3_o pro_o;
    u3_noun bam = u3nq(u3k(bem_u->who),
      u3k(bem_u->des), u3k(bem_u->cas), u3k(spur));
    c3_o auth_o = u3du(gang);
    u3_noun key = u3nc(auth_o, u3k(bam));
    u3_weak nac = u3h_get(htd_u->nax_p, key);
    u3z(key);

    if (  (u3_none == nac)
       || ((u3_nul == gang) && (c3y == u3r_at(14, nac))) )
    {
      u3z(req_u->peq_u->pax);
      req_u->peq_u->pax = u3k(bam);
      pro_o = c3y;
      u3_pier_peek(htd_u->car_u.pir_u, u3k(gang), u3nt(0, c3__ex, u3k(bam)),
        req_u->peq_u, _http_scry_cb);
    }
    else {
      pro_o = c3n;
      _http_scry_respond(req_u, u3k(nac));
    }

    u3z(bam);
    u3z(nac);
    return pro_o;
  }
}

/* _http_req_dispatch(): dispatch http request. RETAINS `req`
*/
static void
_http_req_dispatch(u3_hreq* req_u)
{
  u3_assert(u3_rsat_init == req_u->sat_e);
  req_u->sat_e = u3_rsat_plan;

  {
    u3_http* htp_u = req_u->hon_u->htp_u;
    u3_httd* htd_u = htp_u->htd_u;

    c3_c* bas_c = req_u->rec_u->input.path.base;
    c3_w len_w = req_u->rec_u->input.path.len;

    // check if base url starts with '/_~_/'
    if (  (len_w < 6)
       || (0 != memcmp("/_~_/", bas_c, 5)) )
    {
      // no: inject to arvo
      u3_noun wir = _http_req_to_duct(req_u);
      u3_noun cad;
      u3_noun adr = u3nc(c3__ipv4, u3i_words(1, &req_u->hon_u->ipf_w));
      //  XX loopback automatically secure too?
      //
      u3_noun dat = u3nt(htp_u->sec, adr, _http_req_to_httq(req_u));

      cad = ( c3y == req_u->hon_u->htp_u->lop )
            ? u3nc(u3i_string("request-local"), dat)
            : u3nc(u3i_string("request"), dat);
      u3_auto_plan(&htd_u->car_u, u3_ovum_init(0, c3__e, wir, cad));
    }
    else {
      u3_noun auth, identity = u3_none;

      // '/_~_/' found
      bas_c = bas_c + 4;  //  retain '/' after /_~_
      len_w = len_w - 4;

      if ( c3n == _http_req_context(req_u) ) {
        c3_c* msg_c = "bad host";
        h2o_send_error_generic(req_u->rec_u, 421, msg_c, msg_c, 0);
        return;
      }

      c3_o las_o = c3n;
      beam bem = _get_beam(req_u, bas_c, len_w, &las_o);
      if (  (u3_none == bem.who)
         || (u3_none == bem.des)
         || (u3_none == bem.cas)
         || (u3_none == bem.pur) )
      {
        c3_c* msg_c = "bad request";
        h2o_send_error_generic(req_u->rec_u, 400, msg_c, msg_c, 0);
        _free_beam(&bem);
        return;
      }

      auth = _http_req_new_auth(req_u, u3_nul, &identity);

      if ( c3y == u3r_sing_c("negotiate", auth)
        || c3y == u3r_sing_c("miss", auth) ) {
        //REVIEW  this makes a fresh u3_hreq even though we already received one...
        //        (some other callsites might have this problem too)
        _http_jump_respond(req_u->rec_u);
        _free_beam(&bem);
        u3z(auth); u3z(identity);
        return;
      }
      else if ( c3y == u3r_sing_c("reject", auth)
             || c3y == u3r_sing_c("invalid", auth) )
      {
        _http_start_respond(req_u, 403, u3_nul, u3_nul, c3y);
        _free_beam(&bem);
        u3z(auth); u3z(identity);
        return;
      }

      req_u->peq_u    = c3_malloc(sizeof(*req_u->peq_u));

      req_u->peq_u->req_u = req_u;
      req_u->peq_u->htd_u = htd_u;
      req_u->peq_u->las_o = las_o;
      req_u->sat_e = u3_rsat_peek;
      req_u->peq_u->pax   = u3_nul;
      req_u->peq_u->lat_o = _( c3y == u3r_sing_c("have", auth)
                            && c3y == u3r_sing_c("ours", u3h(u3h(identity))) );

      u3_hfig* fig_u = &req_u->hon_u->htp_u->htd_u->fig_u;

      //NOTE  we proceed with request handling even in the %drop auth case,
      //      where we can't tell eyre about request provenance.
      //      in that scenario, permission checking falls exclusively on the
      //      gang, which will indicate it's for "public access".
      //      this is considered safe from a security/leakage perspective,
      //      as long as scry handlers throughout the system respect the gang.

      u3_noun gang = _( req_u->peq_u->lat_o )
                   ? u3nc(u3_nul, u3_nul)
                   : u3_nul;

      h2o_headers_t req_headers = req_u->rec_u->headers;
      byte_range rng_u;
      c3_o rng_o = _get_range(req_headers, &rng_u);

      // prepare spur for eyre range scry
      //
      u3_noun spur;
      if ( c3n == rng_o ) {
        // full range: '/range/0//foo'
        spur = u3nq(u3i_string("range"), c3_s1('0'), u3_blip, u3k(bem.pur));
      }
      else {
        _chunk_align(&rng_u);

        u3_atom beg = ( SIZE_MAX == rng_u.beg_z) ?
                      u3_blip : u3dc("scot", c3__ud, u3i_chub(rng_u.beg_z));
        u3_atom end = ( SIZE_MAX == rng_u.end_z) ?
                      u3_blip : u3dc("scot", c3__ud, u3i_chub(rng_u.end_z));

        spur = u3nq(u3i_string("range"), beg, end, u3k(bem.pur));
      }

      if ( c3y == u3r_sing_c("have", auth) ) {
        //  /desk/[provenance]/rest-of-spur
        u3_noun scope = u3t(identity);
        if ( u3_nul == scope ) {
          spur = u3nt(u3i_string("desk"), u3_nul, spur);
        } else {
          spur = u3nt(u3i_string("desk"), u3k(u3t(scope)), spur);
        }
      }

      if ( c3n == _http_peek_dispatch(req_u, &bem, gang, spur) ) {
        u3z(req_u->peq_u->pax);
        c3_free(req_u->peq_u);
        req_u->peq_u = NULL;
      }
      u3z(gang);
      u3z(spur);
      _free_beam(&bem);
      u3z(auth);
      u3z(identity);
    }
  }
}

/* _http_cache_respond(): respond with a simple-payload:http
*/
static void
_http_cache_respond(u3_hreq* req_u, u3_noun nun)
{
  h2o_req_t* rec_u = req_u->rec_u;
  u3_httd* htd_u = req_u->hon_u->htp_u->htd_u;

  if ( u3_nul == nun ) {
    //TODO  superfluous req_u
    u3_hreq* req_u = _http_req_prepare(rec_u, _http_req_new);
    //  httq not weak, we checked method above
    _http_req_dispatch(req_u);
  }
  else if ( u3_none == u3r_at(15, nun) ) {
    h2o_send_error_500(rec_u, "Internal Server Error", "scry failed", 0);
  }
  else {
    u3_noun target = u3t(u3t(req_u->con));
    u3_noun entry  = u3t(u3t(nun));

    //  if it looks like a new-style config, we can handle it normally,
    //  but we must take care to catch older ones.
    //  specifically, old=[auth=? %payload ^] vs new=[=desk auth=? %payload ^]
    //  is distinguishable by %payload vs flag in the second slot.
    //
    u3_noun desk, auth, response_header, data;
    if ( c3y == u3a_is_cat(u3r_at(6, entry)) ) {
      u3x_quil(entry, &desk, &auth, 0, &response_header, &data);
    } else {
      //  if the entry comes from old eyre, pretend it comes from base desk
      //
      desk = c3__base;
      u3x_qual(entry, &auth, 0, &response_header, &data);
    }
    u3_noun status, headers;
    u3x_cell(response_header, &status, &headers);

    //  if the request is in domain mode,
    //  but not on root for a base desk cache entry,
    //  or just doesn't match the entry's desk,
    //  try to redirect to the appropriate (sub)domain
    //
    u3_noun easy_desk = u3_nul;
    if ( c3n == u3r_sing_c("base", desk) ) {
      easy_desk = u3nc(u3_nul, u3k(desk));
    }
    if ( c3y == u3h(target)
      && c3n == u3r_sing(easy_desk, u3t(u3t(target))) )
    {
      if ( u3_nul == easy_desk ) {
        _http_redirect_domain(rec_u, u3h(u3t(target)), u3_none);
      } else {
        _http_redirect_domain(rec_u, u3h(u3t(target)), desk);
      }
    }
    else if ( c3n == auth ) {
      //  the cache entry doesn't require auth, always serve it
      //
      req_u->sat_e = u3_rsat_plan;
      _http_start_respond(req_u, u3k(status), u3k(headers), u3k(data), c3y);
    }
    else {
      u3_noun identity = u3_none;
      //REVIEW  pathowner=~ for base desk cache entries, is that what we want??
      u3_noun auth = _http_req_new_auth(req_u, u3k(easy_desk), &identity);

      //  if no auth provided _at all_: redirect to auth negotation.
      //  else if the provided auth is no good: serve 403.
      //  else, the provided auth is good: serve the cached response.
      //
      if ( c3y == u3r_sing_c("negotiate", auth)
        || c3y == u3r_sing_c("miss", auth) ) {
        _http_jump_respond(rec_u);
      }
      else if ( c3n == u3r_sing_c("have", auth)
             || c3n == u3r_sing_c("ours", u3h(u3h(identity))) )
      {
        h2o_send_error_403(rec_u, "Unauthorized", "unauthorized", 0);
      }
      else {
        req_u->sat_e = u3_rsat_plan;
        _http_start_respond(req_u, u3k(status), u3k(headers), u3k(data), c3y);
      }

      u3z(identity);
      u3z(auth);
    }
    u3z(easy_desk);
  }
  u3z(nun);
}

/* _http_scry_respond(): respond with a simple-payload:http
*/
static void
_http_scry_respond(u3_hreq* req_u, u3_noun nun)
{
  h2o_req_t* rec_u = req_u->rec_u;
  u3_httd* htd_u = req_u->hon_u->htp_u->htd_u;

  if ( u3_nul == nun || u3_none == u3r_at(7, nun) ) {
    h2o_send_error_500(rec_u, "Internal Server Error", "scry failed", 0);
  }
  else {
    u3_noun auth, response_header, data;
    u3x_qual(u3t(u3t(nun)), &auth, 0, &response_header, &data);
    u3_noun status, headers;
    u3x_cell(response_header, &status, &headers);

    // check auth
    if ( (c3y == auth)
      && (c3n == _http_req_easy_is_local_auth(req_u, u3_nul)) )
    {
      h2o_send_error_403(rec_u, "Unauthorized", "unauthorized", 0);
    }
    else {
      u3_noun hed = u3nq(
        u3nc(u3i_string("content-disposition"),
             u3i_string("attachment")),  //TODO  set normal filename
        u3nc(u3i_string("x-content-type-options"),
             u3i_string("nosniff")),
        u3nc(u3i_string("content-security-policy"),
             u3i_string("sandbox")),
        u3k(headers)
      );

      req_u->sat_e = u3_rsat_plan;
      _http_start_respond(req_u, u3k(status), hed, u3k(data), c3y);
    }
  }
  u3z(nun);
}

/* _http_cache_scry_cb(): insert scry result into noun cache
*/
static void
_http_cache_scry_cb(void* vod_p, u3_noun nun)
{
  u3_preq* peq_u = vod_p;
  u3_httd* htd_u = peq_u->htd_u;
  u3_hreq* req_u = peq_u->req_u;

  if ( req_u ) {
    u3_assert(u3_rsat_peek == req_u->sat_e);
    req_u->peq_u = 0;
    _http_cache_respond(req_u, u3k(nun));
  }

  u3h_put(htd_u->nax_p, peq_u->pax, nun);
  u3z(peq_u->pax);
  c3_free(peq_u);
}

/* _http_req_cache(): attempt to serve http request from cache
*/
static c3_o
_http_req_cache(u3_hreq* req_u)
{
  u3_assert(u3_rsat_init == req_u->sat_e);

  h2o_iovec_t method = req_u->rec_u->method;
  if (0 != strncmp("GET", method.base, method.len)) {
    return c3n;
  }

  u3_httd* htd_u = req_u->hon_u->htp_u->htd_u;

  u3_noun url = u3dc("scot", 't', _http_vec_to_atom(req_u->rec_u->path));
  u3_weak sac = u3h_get(htd_u->sax_p, url);
  u3z(url);

  if ( u3_none == sac ) {
    return c3n;
  }

  if ( c3n == _http_req_context(req_u) ) {
    c3_c* msg_c = "bad host";
    h2o_send_error_generic(req_u->rec_u, 421, msg_c, msg_c, 0);
    u3z(sac);
    return c3y;
  }

  u3_weak nac = u3h_get(htd_u->nax_p, sac);
  if ( u3_none == nac ) {
    // noun not in cache; scry it
    req_u->peq_u        = c3_malloc(sizeof(*req_u->peq_u));
    req_u->peq_u->req_u = req_u;
    req_u->peq_u->htd_u = htd_u;
    req_u->peq_u->pax   = u3k(sac);

    req_u->sat_e = u3_rsat_peek;

    u3_noun gang = u3nc(u3_nul, u3_nul);
    u3_pier_peek_last(htd_u->car_u.pir_u, gang, c3__ex,
                      u3_nul, sac, req_u->peq_u, _http_cache_scry_cb);
    return c3y;
  }
  u3z(sac);
  _http_cache_respond(req_u, nac);
  return c3y;
}

/* _http_hgen_dispose(): dispose response generator and buffers
*/
static void
_http_hgen_dispose(void* ptr_v)
{
  u3_hgen* gen_u = (u3_hgen*)ptr_v;
  _http_heds_free(gen_u->hed_u);
  gen_u->hed_u = 0;
  _cttp_bods_free(gen_u->nud_u);
  gen_u->nud_u = 0;
  _cttp_bods_free(gen_u->bod_u);
  gen_u->bod_u = 0;
}

/* _http_hgen_send(): send (some/more of a) response.
*/
static void
_http_hgen_send(u3_hgen* gen_u)
{
  u3_hreq*     req_u = gen_u->req_u;
  h2o_req_t*   rec_u = req_u->rec_u;
  c3_w         len_w;
  h2o_iovec_t* vec_u = _cttp_bods_to_vec(gen_u->bod_u, &len_w);

  //  not ready again until _proceed
  //
  u3_assert( c3y == gen_u->red );
  gen_u->red = c3n;

  //  stash [bod_u] to free later
  //
  _cttp_bods_free(gen_u->nud_u);
  gen_u->nud_u = gen_u->bod_u;
  gen_u->bod_u = 0;

  switch ( gen_u->sat_e ) {
    case u3_hgen_wait: {
      h2o_send(rec_u, vec_u, len_w, H2O_SEND_STATE_IN_PROGRESS);
      uv_timer_start(req_u->tim_u, _http_req_timer_cb, 45 * 1000, 0);
    } break;

    case u3_hgen_done: {
      //  close connection if shutdown pending
      //
      u3_h2o_serv* h2o_u = req_u->hon_u->htp_u->h2o_u;

      if ( 0 != h2o_u->ctx_u.shutdown_requested ) {
        rec_u->http1_is_persistent = 0;
      }

      h2o_send(rec_u, vec_u, len_w, H2O_SEND_STATE_FINAL);
    } break;

    case u3_hgen_fail: {
      h2o_send(rec_u, vec_u, len_w, H2O_SEND_STATE_ERROR);
    } break;
  }

  c3_free(vec_u);
}

/* _http_hgen_stop(): h2o is closing an in-progress response.
*/
static void
_http_hgen_stop(h2o_generator_t* neg_u, h2o_req_t* rec_u)
{
  u3_hgen* gen_u = (u3_hgen*)neg_u;

  //  response not complete, enqueue cancel
  //
  if ( u3_hgen_wait == gen_u->sat_e ) {
    _http_req_kill(gen_u->req_u);
  }
}

/* _http_hgen_proceed(): h2o is ready for more response data.
*/
static void
_http_hgen_proceed(h2o_generator_t* neg_u, h2o_req_t* rec_u)
{
  u3_hgen* gen_u = (u3_hgen*)neg_u;
  u3_hreq* req_u = gen_u->req_u;

  // sanity check
  u3_assert( rec_u == req_u->rec_u );

  gen_u->red = c3y;

  if ( gen_u->bod_u || (u3_hgen_wait != gen_u->sat_e) ) {
    _http_hgen_send(gen_u);
  }
}

/* _http_start_respond(): write a [%http-response %start ...] to h2o_req_t->res
*/
static void
_http_start_respond(u3_hreq* req_u,
                    u3_noun status,
                    u3_noun headers,
                    u3_noun data,
                    u3_noun complete)
{
  if ( u3_rsat_plan != req_u->sat_e ) {
    u3l_log("http: %%start not sane");
    u3z(status); u3z(headers); u3z(data); u3z(complete);
    return;
  }

  req_u->sat_e = u3_rsat_ripe;

  uv_timer_stop(req_u->tim_u);

  h2o_req_t* rec_u = req_u->rec_u;

  rec_u->res.status = status;
  rec_u->res.reason = (status < 200) ? "weird" :
                      (status < 300) ? "ok" :
                      (status < 400) ? "moved" :
                      (status < 500) ? "missing" :
                      "hosed";

  h2o_iovec_t meth_u = req_u->rec_u->method;
  c3_o emp_t = ( status < 200 )
            || ( 204 == status )
            || ( 205 == status )
            || ( 304 == status )
            || ( 0 == strncmp("HEAD", meth_u.base, meth_u.len) );

  u3_hhed* hed_u = _http_heds_from_noun(u3k(headers));
  u3_hhed* deh_u = hed_u;

  c3_i has_len_i = 0;

  while ( 0 != hed_u ) {
    if ( 0x200 <= rec_u->version ) {
      h2o_strtolower(hed_u->nam_c, hed_u->nam_w);

      if ( 0 == strncmp(hed_u->nam_c, "connection", 10) ) {
        hed_u = hed_u->nex_u;
        continue;
      }
    }
    if ( 0 == strncmp(hed_u->nam_c, "content-length", 14) ) {
      has_len_i = 1;
    }
    else {
      h2o_add_header_by_str(&rec_u->pool, &rec_u->res.headers,
                            hed_u->nam_c, hed_u->nam_w, 1, 0,
                            hed_u->val_c, hed_u->val_w);
    }

    hed_u = hed_u->nex_u;
  }

  u3_hgen* gen_u = h2o_mem_alloc_shared(&rec_u->pool, sizeof(*gen_u),
                                        _http_hgen_dispose);
  gen_u->neg_u = (h2o_generator_t){ _http_hgen_proceed, _http_hgen_stop };
  gen_u->red   = c3y;
  gen_u->sat_e = ( c3y == complete || emp_t ) ? u3_hgen_done : u3_hgen_wait;

  gen_u->bod_u = ( u3_nul == data ) ? 0
               : ( emp_t )          ? 0
               : _cttp_bod_from_octs(u3k(u3t(data)));

  gen_u->nud_u = 0;
  gen_u->hed_u = deh_u;
  gen_u->req_u = req_u;

  //  if we don't explicitly set this field, h2o will send with
  //  transfer-encoding: chunked
  //
  if ( 1 == has_len_i ) {
    rec_u->res.content_length = ( 0 == gen_u->bod_u ) ?
                                0 : gen_u->bod_u->len_w;
  }

  req_u->gen_u = gen_u;

  h2o_start_response(rec_u, &gen_u->neg_u);

  _http_hgen_send(gen_u);

  u3z(status); u3z(headers); u3z(data); u3z(complete);
}

/* _http_continue_respond(): apply [%http-response %continue ...].
*/
static void
_http_continue_respond(u3_hreq* req_u,
                       u3_noun   data,
                       u3_noun complete)
{
  if ( u3_rsat_ripe != req_u->sat_e ) {
    u3l_log("http: %%continue before %%start");
    u3z(data); u3z(complete);
    return;
  }

  u3_hgen* gen_u = req_u->gen_u;

  if ( u3_hgen_done == gen_u->sat_e ) {
    u3z(data); u3z(complete);
    return;
  }

  uv_timer_stop(req_u->tim_u);

  gen_u->sat_e = ( c3y == complete ) ? u3_hgen_done : u3_hgen_wait;

  if ( u3_nul != data ) {
    u3_hbod* bod_u = _cttp_bod_from_octs(u3k(u3t(data)));

    if ( 0 == gen_u->bod_u ) {
      gen_u->bod_u = bod_u;
    }
    else {
      u3_hbod* pre_u = gen_u->bod_u;

      while ( 0 != pre_u->nex_u ) {
        pre_u = pre_u->nex_u;
      }

      pre_u->nex_u = bod_u;
    }
  }

  if ( c3y == gen_u->red ) {
    _http_hgen_send(gen_u);
  }

  u3z(data); u3z(complete);
}

/* _http_cancel_respond(): apply [%http-response %cancel ~].
*/
static void
_http_cancel_respond(u3_hreq* req_u)
{
  switch ( req_u->sat_e ) {
    case u3_rsat_init: u3_assert(0);
    case u3_rsat_peek: u3_assert(0);

    case u3_rsat_plan: {
      req_u->sat_e = u3_rsat_ripe; // XX confirm

      c3_c* msg_c = "hosed";
      h2o_send_error_generic(req_u->rec_u, 500, msg_c, msg_c, 0);
    } break;

    case u3_rsat_ripe: {
      u3_hgen* gen_u = req_u->gen_u;

      uv_timer_stop(req_u->tim_u);
      gen_u->sat_e = u3_hgen_fail;

      if ( c3y == gen_u->red ) {
        _http_hgen_send(gen_u);
      }
    }
  }
}

/* _http_req_to_httq(): convert h2o_req_t to httq
*/
static u3_weak
_http_req_to_httq(u3_hreq* req_u)
{
  h2o_req_t* rec_u = req_u->rec_u;
  //NOTE  method sanity/weakness assumed to have been checked earlier
  u3_noun med = _http_vec_to_meth(rec_u->method);

  u3_noun url = _http_vec_to_atom(rec_u->path);
  u3_noun hed = u3k(_http_req_headers(req_u));
  u3_noun bod = _http_vec_to_octs(rec_u->entity);

  return u3nq(med, url, hed, bod);
}

typedef struct _h2o_uv_sock {         //  see private st_h2o_uv_socket_t
  h2o_socket_t     sok_u;             //  socket
  uv_stream_t*     han_u;             //  client stream handler (u3_hcon)
} h2o_uv_sock;

/* _http_rec_sane(): if c3n, we reject the request early
*/
static c3_o
_http_rec_sane(h2o_req_t* rec_u)
{
  u3_weak met = _http_vec_to_meth(rec_u->method);

  if ( u3_none == met ) {
    if ( (u3C.wag_h & u3o_verbose) ) {
      u3l_log("strange %.*s request", (c3_i)rec_u->method.len,
              rec_u->method.base);
    }
    h2o_send_error_generic(rec_u, 400,
                           "bad request", "unsupported method", 0);
    return c3n;
  }
  u3z(met);
  return c3y;
}

/* _http_rec_sock(): u3 http connection from h2o request; hacky.
*/
static u3_hcon*
_http_rec_sock(h2o_req_t* rec_u)
{
  h2o_uv_sock* suv_u = (h2o_uv_sock*)rec_u->conn->
                         callbacks->get_socket(rec_u->conn);
  u3_hcon*     hon_u = (u3_hcon*)suv_u->han_u;

  //  sanity check
  //
  u3_assert( hon_u->sok_u == &suv_u->sok_u );

  return hon_u;
}

/* _http_req_prepare(): creates u3 req from h2o req and initializes its timer
*/
static u3_hreq*
_http_req_prepare(h2o_req_t* rec_u,
                  u3_hreq* (*new_f)(u3_hcon*, h2o_req_t*))
{
  u3_hcon* hon_u = _http_rec_sock(rec_u);
  u3_hreq* req_u = new_f(hon_u, rec_u);

  req_u->sat_e = u3_rsat_init;
  req_u->hed = u3_none;
  req_u->con = u3_none;

  req_u->tim_u = c3_malloc(sizeof(*req_u->tim_u));
  req_u->tim_u->data = req_u;
  uv_timer_init(u3L, req_u->tim_u);
  uv_timer_start(req_u->tim_u, _http_req_timer_cb, 600 * 1000, 0);

  return req_u;
}

static void
_http_req_register_cleanup(u3_hreq* req_u, void (*done_f)(void*))
{
  u3_hreq** slot = h2o_mem_alloc_shared(
    &req_u->rec_u->pool, sizeof(*slot), done_f);

  *slot = req_u;
}

/* _http_spin_accept(): handle incoming http request on spin stack endpoint
*/
static c3_i
_http_spin_accept(h2o_handler_t* han_u, h2o_req_t* rec_u)
{
  if ( c3n == _http_rec_sane(rec_u) ) {
    return 0;
  }
  u3_hreq* req_u = _http_req_prepare(rec_u, _http_req_new_lazy);
  u3_hcon* hon_u = req_u->hon_u;

  if ( c3n == _http_req_context(req_u) ) {
    _http_req_register(req_u);
    c3_c* msg_c = "bad host";
    h2o_send_error_generic(req_u->rec_u, 421, msg_c, msg_c, 0);
    return 0;
  }

  if ( NULL == hon_u->htp_u->htd_u->stk_u ) {
    _http_req_register(req_u);
    req_u->sat_e = u3_rsat_plan;
    _http_start_respond(req_u, 404, u3_nul, u3_nul, c3y);
    return 0;
  }

  u3_noun identity = u3_none;
  u3_noun auth = _http_req_new_auth(req_u, u3_nul, &identity);

  //  if the request does not have authentication, start negotiation for it
  //
  if ( c3y == u3r_sing_c("negotiate", auth)
    || c3y == u3r_sing_c("miss", auth) ) {
    _http_req_register(req_u);
    _http_jump_respond(rec_u);
    u3z(auth); u3z(identity);
    return 0;
  }

  //  if the request is not authenticated, reject it
  //
  if ( c3n == u3r_sing_c("have", auth)
    || c3n == u3r_sing_c("ours", u3h(u3h(identity))) ) {
    _http_req_register(req_u);
    req_u->sat_e = u3_rsat_plan;
    _http_start_respond(req_u, 403, u3_nul, u3_nul, c3y);
  }
  //  if it is authenticated, send slogstream/sse headers
  //
  else {
    _http_spin_register(req_u);
    u3_noun  hed   = u3nl(u3nc(u3i_string("Content-Type"),
                               u3i_string("text/event-stream")),
                          u3nc(u3i_string("Cache-Control"),
                               u3i_string("no-cache")),
                          u3nc(u3i_string("Connection"),
                               u3i_string("keep-alive")));

    req_u->sat_e = u3_rsat_plan;
    _http_start_respond(req_u, 200, hed, u3_nul, c3n);

    //TODO  auth token may expire at some point. if we want to close the
    //      slogstream when that happens, we need to store the token that
    //      was used alongside it...
  }
  u3z(auth); u3z(identity);
  return 0;
}

/* _http_seq_accept(): handle incoming http request on slogstream endpoint
*/
static c3_i
_http_seq_accept(h2o_handler_t* han_u, h2o_req_t* rec_u)
{
  if ( c3n == _http_rec_sane(rec_u) ) {
    return 0;
  }
  u3_hreq* req_u = _http_req_prepare(rec_u, _http_req_new_lazy);
  u3_hcon* hon_u = req_u->hon_u;
  //REVIEWxx  would be fun to gate this behind a userspace perm...

  if ( c3n == _http_req_context(req_u) ) {
    _http_req_register(req_u);
    c3_c* msg_c = "bad host";
    h2o_send_error_generic(req_u->rec_u, 421, msg_c, msg_c, 0);
    return 0;
  }

  u3_noun identity = u3_none;
  u3_noun auth = _http_req_new_auth(req_u, u3_nul, &identity);

  //  if the request does not have authentication, start negotiation for it
  //
  if ( c3y == u3r_sing_c("negotiate", auth)
    || c3y == u3r_sing_c("miss", auth) ) {
    u3m_p("slog accept jump", auth);
    _http_req_register(req_u);
    _http_jump_respond(rec_u);
    u3z(auth); u3z(identity);
    return 0;
  }

  //  if the request is not authenticated, reject it
  //
  if ( c3n == u3r_sing_c("have", auth)
    || c3n == u3r_sing_c("ours", u3h(u3h(identity))) ) {
    _http_req_register(req_u);
    req_u->sat_e = u3_rsat_plan;
    _http_start_respond(req_u, 403, u3_nul, u3_nul, c3y);
  }
  //  if it is authenticated, send slogstream/sse headers
  //
  else {
    _http_seq_register(req_u);
    u3_noun  hed   = u3nl(u3nc(u3i_string("Content-Type"),
                               u3i_string("text/event-stream")),
                          u3nc(u3i_string("Cache-Control"),
                               u3i_string("no-cache")),
                          u3nc(u3i_string("Connection"),
                               u3i_string("keep-alive")));

    req_u->sat_e = u3_rsat_plan;
    _http_start_respond(req_u, 200, hed, u3_nul, c3n);

    //TODO  auth token may expire at some point. if we want to close the
    //      slogstream when that happens, we need to store the token that
    //      was used alongside it...
  }

  u3z(auth); u3z(identity);
  return 0;
}

/* _http_sat_accept(): handle incoming http request on status endpoint
*/
static c3_i
_http_sat_accept(h2o_handler_t* han_u, h2o_req_t* rec_u)
{
  if ( c3n == _http_rec_sane(rec_u) ) {
    return 0;
  }
  c3_o bus_o;
  {
    u3_hcon* hon_u = _http_rec_sock(rec_u);
    u3_httd* htd_u = hon_u->htp_u->htd_u;
    u3_pier* pir_u = htd_u->car_u.pir_u;
    bus_o = pir_u->god_u->pin_o;
  }

  if ( c3y == bus_o ) {
    rec_u->res.status = 429;
    rec_u->res.reason = "busy";
  }
  else {
    rec_u->res.status = 204;
    rec_u->res.reason = "no content";
  }

  rec_u->res.content_length = 0;
  h2o_send_inline(rec_u, NULL, 0);

  return 0;
}

/* _http_rec_accept(); handle incoming http request from h2o.
*/
static c3_i
_http_rec_accept(h2o_handler_t* han_u, h2o_req_t* rec_u)
{
  if ( c3n == _http_rec_sane(rec_u) ) {
    return 0;
  }

  u3_hreq* req_u = _http_req_prepare(rec_u, _http_req_new);
  if ( c3n == _http_req_cache(req_u) ) {
    //NOTE  httq not weak, we checked the method above
    _http_req_dispatch(req_u);
  }

  return 0;
}

/* _http_conn_find(): find http connection in server by sequence.
*/
static u3_hcon*
_http_conn_find(u3_http *htp_u, c3_w coq_l)
{
  u3_hcon* hon_u = htp_u->hon_u;

  //  XX glories of linear search
  //
  while ( hon_u ) {
    if ( coq_l == hon_u->coq_l ) {
      return hon_u;
    }
    hon_u = hon_u->nex_u;
  }
  return 0;
}

/* _http_conn_link(): link http request to connection
*/
static void
_http_conn_link(u3_http* htp_u, u3_hcon* hon_u)
{
  hon_u->htp_u = htp_u;
  hon_u->coq_l = htp_u->coq_l++;
  hon_u->nex_u = htp_u->hon_u;

  if ( 0 != hon_u->nex_u ) {
    hon_u->nex_u->pre_u = hon_u;
  }
  htp_u->hon_u = hon_u;
}

/* _http_conn_unlink(): remove http request from connection
*/
static void
_http_conn_unlink(u3_hcon* hon_u)
{
  if ( 0 != hon_u->pre_u ) {
    hon_u->pre_u->nex_u = hon_u->nex_u;

    if ( 0 != hon_u->nex_u ) {
      hon_u->nex_u->pre_u = hon_u->pre_u;
    }
  }
  else {
    hon_u->htp_u->hon_u = hon_u->nex_u;

    if ( 0 != hon_u->nex_u ) {
      hon_u->nex_u->pre_u = 0;
    }
  }
}

/* _http_conn_free(): free http connection on close.
*/
static void
_http_conn_free(uv_handle_t* han_t)
{
  u3_hcon* hon_u = (u3_hcon*)han_t;
  u3_http* htp_u = hon_u->htp_u;
  u3_h2o_serv* h2o_u = htp_u->h2o_u;

  u3_assert( 0 == hon_u->req_u );

#if 0
  {
    c3_w len_w = 0;

    u3_hcon* noh_u = htp_u->hon_u;

    while ( 0 != noh_u ) {
      len_w++;
      noh_u = noh_u->nex_u;
    }

    u3l_log("http conn free %d of %u server %d", hon_u->coq_l, len_w, htp_u->sev_l);
  }
#endif

  _http_conn_unlink(hon_u);

#if 0
  {
    c3_w len_w = 0;

    u3_hcon* noh_u = htp_u->hon_u;

    while ( 0 != noh_u ) {
      len_w++;
      noh_u = noh_u->nex_u;
    }

    u3l_log("http conn free %u remaining", len_w);
  }
#endif

  if ( (0 == htp_u->hon_u) && (0 != h2o_u->ctx_u.shutdown_requested) ) {
#if 0
    u3l_log("http conn free %d free server %d", hon_u->coq_l, htp_u->sev_l);
#endif
    _http_serv_free(htp_u);
  }

  c3_free(hon_u);
}

/* _http_conn_new(): create and accept http connection.
*/
static u3_hcon*
_http_conn_new(u3_http* htp_u)
{
  u3_hcon* hon_u = c3_malloc(sizeof(*hon_u));
  hon_u->seq_l = 1;
  hon_u->ipf_w = 0;
  hon_u->req_u = 0;
  hon_u->sok_u = 0;
  hon_u->con_u = 0;
  hon_u->pre_u = 0;

  _http_conn_link(htp_u, hon_u);

#if 0
  u3l_log("http conn neww %d server %d", hon_u->coq_l, htp_u->sev_l);
#endif

  return hon_u;
}

/* _http_serv_find(): find http server by sequence.
*/
static u3_http*
_http_serv_find(u3_httd* htd_u, c3_w sev_l)
{
  u3_http* htp_u = htd_u->htp_u;

  //  XX glories of linear search
  //
  while ( htp_u ) {
    if ( sev_l == htp_u->sev_l ) {
      return htp_u;
    }
    htp_u = htp_u->nex_u;
  }
  return 0;
}

/* _http_serv_link(): link http server to global state.
*/
static void
_http_serv_link(u3_httd* htd_u, u3_http* htp_u)
{
  // XX link elsewhere initially, relink on start?

  if ( 0 != htd_u->htp_u ) {
    htp_u->sev_l = 1 + htd_u->htp_u->sev_l;
  }
  else {
    htp_u->sev_l = htd_u->sev_l;
  }

  htp_u->nex_u = htd_u->htp_u;
  htp_u->htd_u = htd_u;
  htd_u->htp_u = htp_u;
}

/* _http_serv_unlink(): remove http server from global state.
*/
static void
_http_serv_unlink(u3_http* htp_u)
{
  // XX link elsewhere initially, relink on start?
#if 0
  u3l_log("http serv unlink %d", htp_u->sev_l);
#endif
  u3_http* pre_u = htp_u->htd_u->htp_u;

  if ( pre_u == htp_u ) {
    htp_u->htd_u->htp_u = htp_u->nex_u;
  }
  else {
    //  XX glories of linear search
    //
    while ( pre_u ) {
      if ( pre_u->nex_u == htp_u ) {
        pre_u->nex_u = htp_u->nex_u;
        return;
      }
      else pre_u = pre_u->nex_u;
    }
  }
}

/* _http_h2o_context_dispose(): h2o_context_dispose, inlined and cleaned up.
*/
static void
_http_h2o_context_dispose(h2o_context_t* ctx)
{
  h2o_globalconf_t *config = ctx->globalconf;
  size_t i, j;

  for (i = 0; config->hosts[i] != NULL; ++i) {
    h2o_hostconf_t *hostconf = config->hosts[i];
    for (j = 0; j != hostconf->paths.size; ++j) {
      h2o_pathconf_t *pathconf = hostconf->paths.entries + j;
      h2o_context_dispose_pathconf_context(ctx, pathconf);
    }
    h2o_context_dispose_pathconf_context(ctx, &hostconf->fallback_path);
  }

  c3_free(ctx->_pathconfs_inited.entries);
  c3_free(ctx->_module_configs);

  h2o_timeout_dispose(ctx->loop, &ctx->zero_timeout);
  h2o_timeout_dispose(ctx->loop, &ctx->hundred_ms_timeout);
  h2o_timeout_dispose(ctx->loop, &ctx->handshake_timeout);
  h2o_timeout_dispose(ctx->loop, &ctx->http1.req_timeout);
  h2o_timeout_dispose(ctx->loop, &ctx->http2.idle_timeout);

  // NOTE: linked in http2/connection, never unlinked
  h2o_timeout_unlink(&ctx->http2._graceful_shutdown_timeout);

  h2o_timeout_dispose(ctx->loop, &ctx->http2.graceful_shutdown_timeout);
  h2o_timeout_dispose(ctx->loop, &ctx->proxy.io_timeout);
  h2o_timeout_dispose(ctx->loop, &ctx->one_sec_timeout);

  h2o_filecache_destroy(ctx->filecache);
  ctx->filecache = NULL;

  /* clear storage */
  for (i = 0; i != ctx->storage.size; ++i) {
    h2o_context_storage_item_t *item = ctx->storage.entries + i;
    if (item->dispose != NULL) {
        item->dispose(item->data);
    }
  }

  c3_free(ctx->storage.entries);

  h2o_multithread_unregister_receiver(ctx->queue, &ctx->receivers.hostinfo_getaddr);
  h2o_multithread_destroy_queue(ctx->queue);

  if (ctx->_timestamp_cache.value != NULL) {
    h2o_mem_release_shared(ctx->_timestamp_cache.value);
  }

  // NOTE: explicit uv_run removed
}

/* _http_serv_really_free(): free http server.
*/
static void
_http_serv_really_free(u3_http* htp_u)
{
  u3_assert( 0 == htp_u->hon_u );

  if ( 0 != htp_u->h2o_u ) {
    u3_h2o_serv* h2o_u = htp_u->h2o_u;

    if ( 0 != h2o_u->cep_u.ssl_ctx ) {
      SSL_CTX_free(h2o_u->cep_u.ssl_ctx);
    }

    h2o_config_dispose(&h2o_u->fig_u);

    // XX h2o_cleanup_thread if not restarting?

    c3_free(htp_u->h2o_u);
    htp_u->h2o_u = 0;
  }

  _http_serv_unlink(htp_u);
  c3_free(htp_u);
}

/* http_serv_free_cb(): timer callback for freeing http server.
*/
static void
http_serv_free_cb(uv_timer_t* tim_u)
{
  u3_http* htp_u = tim_u->data;

#if 0
  u3l_log("http serv free cb %d", htp_u->sev_l);
#endif

  _http_serv_really_free(htp_u);

  uv_close((uv_handle_t*)tim_u, _http_close_cb);
}

/* _http_serv_free(): begin to free http server.
*/
static void
_http_serv_free(u3_http* htp_u)
{
#if 0
  u3l_log("http serv free %d", htp_u->sev_l);
#endif

  u3_assert( 0 == htp_u->hon_u );

  if ( 0 == htp_u->h2o_u ) {
    _http_serv_really_free(htp_u);
  }
  else {
    u3_h2o_serv* h2o_u = htp_u->h2o_u;

    _http_h2o_context_dispose(&h2o_u->ctx_u);

    // NOTE: free deferred to allow timers to be closed
    // this is a heavy-handed workaround for the lack of
    // close callbacks in h2o_timer_t
    // it's unpredictable how many event-loop turns will
    // be required to finish closing the underlying uv_timer_t
    // and we can't free until that's done (or we have UB)
    // testing reveals 5s to be a long enough deferral
    uv_timer_t* tim_u = c3_malloc(sizeof(*tim_u));

    tim_u->data = htp_u;

    uv_timer_init(u3L, tim_u);
    uv_timer_start(tim_u, http_serv_free_cb, 5000, 0);
  }
}

/* _http_serv_close_cb(): http server uv_close callback.
*/
static void
_http_serv_close_cb(uv_handle_t* han_u)
{
  u3_http* htp_u = (u3_http*)han_u;
  u3_httd* htd_u = htp_u->htd_u;
  htp_u->liv = c3n;

  // otherwise freed by the last linked connection
  if ( 0 == htp_u->hon_u ) {
    _http_serv_free(htp_u);
  }

  // restart if all linked servers have been shutdown
  {
    htp_u = htd_u->htp_u;
    c3_o res = c3y;

    while ( 0 != htp_u ) {
      if ( c3y == htp_u->liv ) {
        res = c3n;
      }
      htp_u = htp_u->nex_u;
    }

    if ( (c3y == res) && (0 != htd_u->fig_u.for_u) ) {
      _http_serv_start_all(htd_u);
    }
  }
}

/* _http_serv_close(): close http server gracefully.
*/
static void
_http_serv_close(u3_http* htp_u)
{
  u3_h2o_serv* h2o_u = htp_u->h2o_u;
  h2o_context_request_shutdown(&h2o_u->ctx_u);

#if 0
  u3l_log("http serv close %d %p", htp_u->sev_l, &htp_u->wax_u);
#endif

  if ( 0 == uv_is_closing((uv_handle_t*)&htp_u->wax_u) ) {
    uv_close((uv_handle_t*)&htp_u->wax_u, _http_serv_close_cb);
  }
}

/* _http_serv_new(): create new http server.
*/
static u3_http*
_http_serv_new(u3_httd* htd_u, c3_s por_s, c3_o dis, c3_o sec, c3_o lop)
{
  u3_http* htp_u = c3_malloc(sizeof(*htp_u));

  htp_u->coq_l = 1;
  htp_u->por_s = por_s;
  htp_u->dis = dis;
  htp_u->sec = sec;
  htp_u->lop = lop;
  htp_u->liv = c3y;
  htp_u->h2o_u = 0;
  htp_u->hon_u = 0;
  htp_u->nex_u = 0;

  _http_serv_link(htd_u, htp_u);

  return htp_u;
}

/* _http_serv_accept(): accept new http connection.
*/
static void
_http_serv_accept(u3_http* htp_u)
{
  u3_hcon* hon_u = _http_conn_new(htp_u);

  uv_tcp_init(u3L, &hon_u->wax_u);

  c3_i sas_i;

  if ( 0 != (sas_i = uv_accept((uv_stream_t*)&htp_u->wax_u,
                               (uv_stream_t*)&hon_u->wax_u)) ) {
    if ( (u3C.wag_h & u3o_verbose) ) {
      u3l_log("http: accept: %s", uv_strerror(sas_i));
    }

    uv_close((uv_handle_t*)&hon_u->wax_u, _http_conn_free);
    return;
  }

  hon_u->sok_u = h2o_uv_socket_create((uv_stream_t*)&hon_u->wax_u,
                                      _http_conn_free);

  h2o_accept(&((u3_h2o_serv*)htp_u->h2o_u)->cep_u, hon_u->sok_u);

  // capture h2o connection (XX fragile)
  hon_u->con_u = (h2o_conn_t*)hon_u->sok_u->data;

  struct sockaddr_in adr_u;
  h2o_socket_getpeername(hon_u->sok_u, (struct sockaddr*)&adr_u);
  hon_u->ipf_w = ( adr_u.sin_family != AF_INET ) ?
                 0 : ntohl(adr_u.sin_addr.s_addr);
}

/* _http_serv_listen_cb(): uv_connection_cb for uv_listen
*/
static void
_http_serv_listen_cb(uv_stream_t* str_u, c3_i sas_i)
{
  u3_http* htp_u = (u3_http*)str_u;

  if ( 0 != sas_i ) {
    u3l_log("http: listen_cb: %s", uv_strerror(sas_i));
  }
  else {
    _http_serv_accept(htp_u);
  }
}

/* _http_serv_init_h2o(): initialize h2o ctx and handlers for server.
*/
static u3_h2o_serv*
_http_serv_init_h2o(SSL_CTX* tls_u, c3_o log, c3_o red)
{
  u3_h2o_serv* h2o_u = c3_calloc(sizeof(*h2o_u));

  h2o_config_init(&h2o_u->fig_u);
  h2o_u->fig_u.server_name = h2o_iovec_init(
                               H2O_STRLIT("urbit/vere-" URBIT_VERSION));

  //  set maximum request size to 512 MiB
  //
  h2o_u->fig_u.max_request_entity_size = 512 * 1024 * 1024;

  // XX default pending vhost/custom-domain design
  // XX revisit the effect of specifying the port
  h2o_u->hos_u = h2o_config_register_host(&h2o_u->fig_u,
                                          h2o_iovec_init(H2O_STRLIT("default")),
                                          65535);

  h2o_u->cep_u.ctx = (h2o_context_t*)&h2o_u->ctx_u;
  h2o_u->cep_u.hosts = h2o_u->fig_u.hosts;
  h2o_u->cep_u.ssl_ctx = tls_u;

  //  register compression filter first
  //
  {
    h2o_compress_args_t com_u;
    memset(&com_u, 0, sizeof(com_u));
    com_u.min_size = 128;
    com_u.gzip.quality = 6;
    com_u.brotli.quality = 5;
    h2o_compress_register(&h2o_u->hos_u->fallback_path, &com_u);
  }

  h2o_u->han_u = h2o_create_handler(&h2o_u->hos_u->fallback_path,
                                    sizeof(*h2o_u->han_u));
  if ( c3y == red ) {
    // XX h2o_redirect_register
    h2o_u->han_u->on_req = _http_rec_accept;
  }
  else {
    h2o_u->han_u->on_req = _http_rec_accept;
  }

  //  register runtime endpoints
  //
  {
    h2o_pathconf_t* pac_u;
    h2o_handler_t*  han_u;

    //  spin stream
    //
    pac_u = h2o_config_register_path(h2o_u->hos_u, "/~_~/spin", 0);
    han_u = h2o_create_handler(pac_u, sizeof(*han_u));
    han_u->on_req = _http_spin_accept;
    //  slog stream
    //
    pac_u = h2o_config_register_path(h2o_u->hos_u, "/~_~/slog", 0);
    han_u = h2o_create_handler(pac_u, sizeof(*han_u));
    han_u->on_req = _http_seq_accept;

    //  status (per spinner)
    //
    pac_u = h2o_config_register_path(h2o_u->hos_u, "/~_~/healthz", 0);
    han_u = h2o_create_handler(pac_u, sizeof(*han_u));
    han_u->on_req = _http_sat_accept;
  }

  if ( c3y == log ) {
    // XX move this to post serv_start and put the port in the name
#if 0
    u3_noun now;

    {
      struct timeval tim_u;
      gettimeofday(&tim_u, 0);
      now = u3m_time_in_tv(&tim_u);
    }
    c3_c* pax_c = u3_Host.dir_c;
    u3_noun now = u3dc("scot", c3__da, now);
    c3_c* now_c = u3r_string(now);
    c3_c* nam_c = ".access.log";
    c3_w len_w = 1 + strlen(pax_c) + 1 + strlen(now_c) + strlen(nam_c);

    c3_c* paf_c = c3_malloc(len_w);
    snprintf(paf_c, len_w, "%s/%s%s", pax_c, now_c, nam_c);

    h2o_access_log_filehandle_t* fil_u =
      h2o_access_log_open_handle(paf_c, 0, H2O_LOGCONF_ESCAPE_APACHE);

    h2o_access_log_register(&h2o_u->hos_u->fallback_path, fil_u);

    c3_free(paf_c);
    c3_free(now_c);
    u3z(now);
#endif
  }

  h2o_context_init(&h2o_u->ctx_u, u3L, &h2o_u->fig_u);

  return h2o_u;
}

/* _http_serv_start(): start http server.
*/
static void
_http_serv_start(u3_http* htp_u)
{
  u3_pier*            pir_u = htp_u->htd_u->car_u.pir_u;
  struct sockaddr_in  adr_u;

  memset(&adr_u, 0, sizeof(adr_u));
  adr_u.sin_family = AF_INET;
  adr_u.sin_addr.s_addr = ( c3y == htp_u->lop ) ?
                          htonl(INADDR_LOOPBACK) :
                          INADDR_ANY;

  if ( 0 != u3_Host.ops_u.bin_c && c3n == htp_u->lop ) {
    inet_pton(AF_INET, u3_Host.ops_u.bin_c, &adr_u.sin_addr);
  }

  uv_tcp_init(u3L, &htp_u->wax_u);

  /*  Try ascending ports.
  */
  while ( 1 ) {
    c3_i sas_i;

    adr_u.sin_port = htons(htp_u->por_s);

    if ( 0 != (sas_i = uv_tcp_bind(&htp_u->wax_u,
                                   (const struct sockaddr*)&adr_u, 0)) ||
         0 != (sas_i = uv_listen((uv_stream_t*)&htp_u->wax_u,
                                 TCP_BACKLOG, _http_serv_listen_cb)) ) {
      if ( UV_EADDRNOTAVAIL == sas_i ) {
        u3l_log("http: ip address not available");
        u3_king_bail();
      }
      if ( c3y == htp_u->dis ) {
        u3l_log("http: listen (%" PRIu16 "): %s", htp_u->por_s,
                uv_strerror(sas_i));
        u3_king_bail();
      }
      if ( (UV_EADDRINUSE == sas_i) || (UV_EACCES == sas_i) ) {
        if ( (c3y == htp_u->sec) && (443 == htp_u->por_s) ) {
          htp_u->por_s = 8443;
        }
        else if ( (c3n == htp_u->sec) && (80 == htp_u->por_s) ) {
          htp_u->por_s = 8080;
        }
        else {
          htp_u->por_s++;
          //  XX
          //
          if ( c3n == htp_u->lop ) {
            if ( c3y == htp_u->sec ) {
              pir_u->pes_s = htp_u->por_s;
            }
            else {
              pir_u->per_s = htp_u->por_s;
            }
          }
        }

        // Libuv defers uv_bind EADDRINUSE on windows to a per-handle
        // delayed_error struct field that gets returned in uv_listen.

        // This field never gets cleared, and regenerating the handle here
        // involves adding asynchronicity with uv_close, instead we muck
        // around with the handle internals to get what we want, see also
        // https://github.com/libuv/libuv/issues/5125.

        ((uv_tcp_t*)&htp_u->wax_u)->delayed_error = 0;

        continue;
      }

      u3l_log("http: listen: %s", uv_strerror(sas_i));

      _http_serv_free(htp_u);
      return;
    }

    u3l_log("http: %s live on %s://localhost:%d",
            (c3y == htp_u->lop) ? "loopback" : "web interface",
            (c3y == htp_u->sec) ? "https" : "http",
            htp_u->por_s);

    break;
  }
}

static uv_buf_t
_http_wain_to_buf(u3_noun wan)
{
  c3_w len_w = u3_mcut_path(0, 0, (c3_c)10, u3k(wan));
  c3_c* buf_c = c3_malloc(1 + len_w);

  u3_mcut_path(buf_c, 0, (c3_c)10, wan);
  buf_c[len_w] = 0;

  return uv_buf_init(buf_c, len_w);
}

static c3_o
_http_match_turf(const c3_c* sen_c, u3_noun tuf)
{
  u3_noun fut = u3kb_flop(u3k(tuf));  // (list @t)

  while (u3_nul != fut) {
    c3_s len_s = 0;
    while ( '.' != *(sen_c + len_s) &&
              0 != *(sen_c + len_s) )
    {
      len_s++;
    }

    u3_noun seg = u3i_bytes(len_s, (c3_y*)sen_c);
    sen_c = sen_c + len_s + 1;

    if (u3_nul == u3h(fut) || 0 == u3r_comp(u3h(fut), seg)) {
      fut = u3t(fut);
      continue;
    }
    else {
      return c3n;
    }
  }
  if ( 0 == *(sen_c-1) ) {
    return c3y;
  }
  return c3n;
}

static int
_http_sni_cb(SSL* ssl_u, int* ad, void* arg)
{
  u3_httd* htd_u = (u3_httd*)arg;
  u3_cert* cer_u = htd_u->fig_u.for_u->cer_u;

  const c3_c* sen_c = SSL_get_servername(ssl_u, TLSEXT_NAMETYPE_host_name);
  if ( 0 != sen_c ) {
    while ( 0 != cer_u ) {
      if ( c3y == _http_match_turf(sen_c, cer_u->tuf) ) {
        //  swap out context to use matching cert
        //
        SSL_set_SSL_CTX(ssl_u, cer_u->ctx_u);
        return SSL_TLSEXT_ERR_OK;
      }
      cer_u = cer_u->nex_u;
    }
  }

  //  retained default context
  //
  return SSL_TLSEXT_ERR_OK;
}

/* _http_init_tls: initialize OpenSSL context
*/
static SSL_CTX*
_http_init_tls(uv_buf_t key_u, uv_buf_t cer_u)
{
  // XX require 1.1.0 and use TLS_server_method()  //TODO  that compiles. just do it?
  SSL_CTX* tls_u = SSL_CTX_new(TLS_server_method());
  // XX use SSL_CTX_set_max_proto_version() and SSL_CTX_set_min_proto_version()
  SSL_CTX_set_options(tls_u, SSL_OP_NO_SSLv2 |
                             SSL_OP_NO_SSLv3 |
                             // SSL_OP_NO_TLSv1 | // XX test
                             SSL_OP_NO_COMPRESSION);

  SSL_CTX_set_default_verify_paths(tls_u);
  SSL_CTX_set_session_cache_mode(tls_u, SSL_SESS_CACHE_OFF);
  SSL_CTX_set_cipher_list(tls_u,
                          "ECDH+AESGCM:DH+AESGCM:ECDH+AES256:DH+AES256:"
                          "ECDH+AES128:DH+AES:ECDH+3DES:DH+3DES:RSA+AESGCM:"
                          "RSA+AES:RSA+3DES:!aNULL:!MD5:!DSS");

  // enable ALPN for HTTP 2 support
#if H2O_USE_ALPN
  {
    SSL_CTX_set_ecdh_auto(tls_u, 1);
    h2o_ssl_register_alpn_protocols(tls_u, h2o_http2_alpn_protocols);
  }
#endif

  {
    BIO* bio_u = BIO_new_mem_buf(key_u.base, key_u.len);
    EVP_PKEY* pky_u = PEM_read_bio_PrivateKey(bio_u, 0, 0, 0);
    c3_i sas_i = SSL_CTX_use_PrivateKey(tls_u, pky_u);

    EVP_PKEY_free(pky_u);
    BIO_free(bio_u);

    if( 0 == sas_i ) {
      u3l_log("http: load private key failed:");
      FILE* fil_u = u3_term_io_hija();
      ERR_print_errors_fp(fil_u);
      u3_term_io_loja(1, fil_u);

      SSL_CTX_free(tls_u);

      return 0;
    }
  }

  {
    BIO* bio_u = BIO_new_mem_buf(cer_u.base, cer_u.len);
    X509* xer_u = PEM_read_bio_X509_AUX(bio_u, 0, 0, 0);
    c3_i sas_i = SSL_CTX_use_certificate(tls_u, xer_u);

    X509_free(xer_u);

    if( 0 == sas_i ) {
      u3l_log("http: load certificate failed:");
      FILE* fil_u = u3_term_io_hija();
      ERR_print_errors_fp(fil_u);
      u3_term_io_loja(1,fil_u);

      BIO_free(bio_u);
      SSL_CTX_free(tls_u);

      return 0;
    }

    // get any additional CA certs, ignoring errors
    while ( 0 != (xer_u = PEM_read_bio_X509(bio_u, 0, 0, 0)) ) {
      // XX require 1.0.2 or newer and use SSL_CTX_add0_chain_cert
      SSL_CTX_add_extra_chain_cert(tls_u, xer_u);
    }

    BIO_free(bio_u);
  }

  return tls_u;
}

/* _http_init_bootstrap_tls: initialize default OpenSSL context
*/
static SSL_CTX*
_http_init_bootstrap_tls(u3_httd* htd_u, uv_buf_t key_u, uv_buf_t cer_u)
{
  SSL_CTX* ssl_ctx = _http_init_tls(key_u, cer_u);

  //  install the SNI callback on the default SSL_CTX
  //
  SSL_CTX_set_tlsext_servername_callback(ssl_ctx, _http_sni_cb);
  SSL_CTX_set_tlsext_servername_arg(ssl_ctx, (void*)htd_u);

  return ssl_ctx;
}

/* _http_write_ports_file(): update .http.ports
*/
static void
_http_write_ports_file(u3_httd* htd_u, c3_c *pax_c)
{
  c3_c* nam_c = ".http.ports";
  c3_w len_w = 1 + strlen(pax_c) + 1 + strlen(nam_c);

  c3_c* paf_c = c3_malloc(len_w);
  snprintf(paf_c, len_w, "%s/%s", pax_c, nam_c);

  c3_i por_i = c3_open(paf_c, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  c3_free(paf_c);

  u3_http* htp_u = htd_u->htp_u;
  u3_pier* pir_u = htd_u->car_u.pir_u;

  c3_c temp[32];
  while ( 0 != htp_u ) {
    if ( 0 < htp_u->por_s ) {
      u3_write_fd(por_i, temp, snprintf(temp, 32, "%u %s %s\n", htp_u->por_s,
                     (c3y == htp_u->sec) ? "secure" : "insecure",
                     (c3y == htp_u->lop) ? "loopback" : "public"));
    }

    htp_u = htp_u->nex_u;
  }

  c3_sync(por_i);
  close(por_i);
}

/* _http_release_ports_file(): remove .http.ports
*/
static void
_http_release_ports_file(c3_c *pax_c)
{
  c3_c* nam_c = ".http.ports";
  c3_w len_w = 1 + strlen(pax_c) + 1 + strlen(nam_c);
  c3_c* paf_c = c3_malloc(len_w);
  c3_i  wit_i;

  wit_i = snprintf(paf_c, len_w, "%s/%s", pax_c, nam_c);
  u3_assert(wit_i > 0);
  u3_assert(len_w == (c3_w)wit_i + 1);

  c3_unlink(paf_c);
  c3_free(paf_c);
}

static u3_hreq*
_http_search_req(u3_httd* htd_u,
                 c3_w     sev_l,
                 c3_w     coq_l,
                 c3_w     seq_l)
{
  u3_http* htp_u;
  u3_hcon* hon_u;
  u3_hreq* req_u;
  c3_w bug_w = u3C.wag_h & u3o_verbose;

  if ( !(htp_u = _http_serv_find(htd_u, sev_l)) ) {
    if ( bug_w ) {
      u3l_log("http: server not found: %"PRIxc3_w, sev_l);
    }
    return 0;
  }
  else if ( !(hon_u = _http_conn_find(htp_u, coq_l)) ) {
    if ( bug_w ) {
      u3l_log("http: connection not found: %"PRIxc3_w"/%"PRIc3_w, sev_l, coq_l);
    }
    return 0;
  }
  else if ( !(req_u = _http_req_find(hon_u, seq_l)) ) {
    if ( bug_w ) {
      u3l_log("http: request not found: %"PRIxc3_w"/%"PRIc3_w"/%"PRIc3_w,
              sev_l, coq_l, seq_l);
    }
    return 0;
  }

  return req_u;
}

/* _http_serv_start_all(): initialize and start servers based on saved config.
*/
static void
_http_serv_start_all(u3_httd* htd_u)
{
  u3_http*  htp_u;
  u3_pier*  pir_u = htd_u->car_u.pir_u;
  c3_s      por_s;
  u3_noun   sec = u3_nul;
  u3_weak   non = u3_none;
  u3_noun   dis;
  u3_form*  for_u = htd_u->fig_u.for_u;
  u3_cert*  cer_u = for_u->cer_u;

  u3_assert( 0 != for_u );

  // if the SSL_CTX existed, it'll be freed with the servers
  htd_u->tls_u = 0;

  //  HTTPS server.
  if ( 0 != cer_u ) {
    //  use lowest priority / "most general" cert for bootstrap tls
    //
    while ( 0 != cer_u->nex_u ) {
      cer_u = cer_u->nex_u;
    }
    htd_u->tls_u = _http_init_bootstrap_tls(htd_u, cer_u->key_u, cer_u->cer_u);

    // Note: if tls_u is used for additional servers,
    // its reference count must be incremented with SSL_CTX_up_ref

    if ( 0 != htd_u->tls_u ) {
      if ( 0 == pir_u->pes_s ) {
        por_s = 443;
        dis = c3n;
      }
      else {
        por_s = pir_u->pes_s;
        dis = c3y;
      }
      htp_u = _http_serv_new(htd_u, por_s, dis, c3y, c3n);
      htp_u->h2o_u = _http_serv_init_h2o(htd_u->tls_u, for_u->log, for_u->red);

      _http_serv_start(htp_u);
      sec = u3nc(u3_nul, htp_u->por_s);
    }
  }

  //  HTTP server.
  {
    if ( 0 == pir_u->per_s ) {
      por_s = 80;
      dis = c3n;
    }
    else {
      por_s = pir_u->per_s;
      dis = c3y;
    }
    htp_u = _http_serv_new(htd_u, por_s, dis, c3n, c3n);
    htp_u->h2o_u = _http_serv_init_h2o(0, for_u->log, for_u->red);

    _http_serv_start(htp_u);
    non = htp_u->por_s;
  }

  //  Loopback server.
  {
    por_s = 12321;
    htp_u = _http_serv_new(htd_u, por_s, c3n, c3n, c3y);
    htp_u->h2o_u = _http_serv_init_h2o(0, for_u->log, for_u->red);

    _http_serv_start(htp_u);
  }

  //  send listening ports to %eyre
  {
    u3_assert( u3_none != non );

    //  XX remove [sen]
    //
    u3_noun wir = u3nt(u3i_string("http-server"),
                       u3dc("scot", c3__uv, htd_u->sev_l),
                       u3_nul);
    u3_noun cad = u3nt(c3__live, non, sec);

    u3_auto_plan(&htd_u->car_u, u3_ovum_init(0, c3__e, wir, cad));
  }

  _http_write_ports_file(htd_u, u3_Host.dir_c);
}

/* _http_serv_restart(): gracefully shutdown, then start servers.
*/
static void
_http_serv_restart(u3_httd* htd_u)
{
  u3_http* htp_u = htd_u->htp_u;

  if ( 0 == htp_u ) {
    _http_serv_start_all(htd_u);
  }
  else {
    u3l_log("http: restarting servers to apply configuration");

    while ( 0 != htp_u ) {
      if ( c3y == htp_u->liv ) {
        //NOTE  last one that closes ends up calling _http_serv_start_all
        _http_serv_close(htp_u);
      }
      htp_u = htp_u->nex_u;
    }

    _http_release_ports_file(u3_Host.dir_c);
  }
}

/* _http_form_free(): free and unlink saved config.
*/
static void
_http_form_free(u3_httd* htd_u)
{
  u3_form* for_u = htd_u->fig_u.for_u;

  if ( 0 == for_u ) {
    return;
  }

  u3z(for_u->dom);
  while ( 0 != for_u->cer_u ) {
    u3_cert* old_u = for_u->cer_u;
    for_u->cer_u = old_u->nex_u;

    u3z(old_u->tuf);
    c3_free(old_u->key_u.base);
    c3_free(old_u->cer_u.base);
    SSL_CTX_free(old_u->ctx_u);
    c3_free(old_u);
  }

  c3_free(for_u);
  htd_u->fig_u.for_u = 0;
}

/* _http_auth_free(): free stored auth token state
*/
static void
_http_auth_free(u3_httd* htd_u)
{
  u3z(htd_u->fig_u.ses);
  u3z(htd_u->fig_u.bem);
  htd_u->fig_u.ses = u3_nul;
  htd_u->fig_u.bem = u3_nul;
  c3_free(htd_u->fig_u.key_c);
}

/* u3_http_ef_form(): apply $vere-config, restart servers.
*/
void
u3_http_ef_form(u3_httd* htd_u, u3_noun fig)
{
  u3_noun dom, sec, rip, log, red;
  c3_o old = c3n;

  //  if we receive an old-style $http-config,
  //  upgrade it to the new shape
  //
  if ( u3_nul == u3h(fig) || c3y == u3du(u3h(fig)) ) {
    u3l_log("http: form: legacy");
    old = c3y;
    u3_noun pro;
    if (c3n == u3r_qual(fig, &sec, &pro, &log, &red)) {
      u3l_log("http: form: invalid card");
      u3z(fig);
      return;
    }
    if ( c3y == u3du(sec) ) {
      //NOTE  fake catch-all turf, /$, for wildcard
      //TODO  test!
      sec = u3nc(u3nc(u3nc(u3_blip, u3_nul), u3k(u3t(sec))), u3_nul);
    }
    //  temporarily explicitly enable all domains & ip mode access, even though
    //  the latter is unsafe. once eyre gets upgraded, it will replace this
    //  config with its own, which has ip mode off by default.
    //  this ensures the ship's vere-handled endpoints remain reasonably
    //  accessible even when its eyre is behind its vere.
    //
    dom = u3nt(u3_nul, u3_nul, u3_nul);  //  empty path entry triggers fallback
    u3_noun newfig = u3nq(1, dom, sec, u3nt(c3y, u3k(log), u3k(red)));
    u3z(fig);
    fig = newfig;
  }

  if ( (c3_w)1 != u3h(fig) ) {
    u3l_log("http: form: unrecognized");
    u3z(fig);
    return;
  }

  if ( (c3n == u3r_quil(u3t(fig), &dom, &sec, &rip, &log, &red) ) ||
       // confirm sec is (list [* ^])
       !( //  empty
          u3_nul == sec
          //  non-empty list (new style)
       || ( c3y == u3du(sec) &&
            c3y == u3du(u3h(sec)) &&
            c3y == u3du(u3t(u3h(sec))) )
       ) ||
       //  confirm valid flags ("loobeans")
       !( c3y == rip || c3n == rip ) ||
       !( c3y == log || c3n == log ) ||
       !( c3y == red || c3n == red ) ) {
    u3l_log("http: form: invalid card");
    u3z(fig);
    return;
  }

  u3_form* for_u = c3_malloc(sizeof(*for_u));
  for_u->old = old;
  for_u->dom = u3k(dom);
  for_u->rip = (c3_o)rip;
  for_u->log = (c3_o)log;
  for_u->red = (c3_o)red;
  for_u->cer_u = 0;

  if ( u3_nul != sec ) {
    u3_noun rev = u3kb_flop(u3k(sec));
    u3_noun cur = rev;
    while ( u3_nul != cur ) {
      u3_cert* cer_u = c3_malloc(sizeof(*cer_u));

      u3_noun nod = u3h(cur);
      u3_noun key = u3h(u3t(nod));
      u3_noun cer = u3t(u3t(nod));

      cer_u->tuf   = u3k(u3h(nod));
      cer_u->key_u = _http_wain_to_buf(u3k(key));
      cer_u->cer_u = _http_wain_to_buf(u3k(cer));
      cer_u->ctx_u = _http_init_tls(cer_u->key_u, cer_u->cer_u);
      cer_u->nex_u = 0;

      if (0 == for_u->cer_u) {
        for_u->cer_u = cer_u;
      }
      else {
        cer_u->nex_u = for_u->cer_u;
        for_u->cer_u = cer_u;
      }

      cur = u3t(cur);
    }
    u3z(rev);
  }
  else {
    for_u->cer_u = 0;
  }

  u3z(fig);
  _http_form_free(htd_u);

  htd_u->fig_u.for_u = for_u;

  //TODO  only strictly needed if certs changed
  _http_serv_restart(htd_u);

  htd_u->car_u.liv_o = c3y;
}

/* u3_http_ef_form(): store set of auth tokens
*/
void
u3_http_ef_auth(u3_httd* htd_u, u3_noun ses)
{
  u3z(htd_u->fig_u.ses);

  //  handle scenario where we're receiving a (set @t) from old eyre
  //  by upgrading that into a (map @uv [[[%ours ~] ~] ~2222.2.2])
  //
  if ( u3_nul != ses && c3y == u3ud(u3h(ses)) )
  {
    htd_u->fig_u.ses = u3_nul;
    u3_noun sel = u3kdi_tap(ses);
    u3_noun les = sel;
    u3_noun map = u3_nul;
    u3_noun val = u3nc( u3nc(u3nc(u3i_string("ours"), u3_nul), u3_nul),
                        u3dc("slav", c3__da, u3i_string("~2222.2.2")) );
    while ( u3_nul != sel ) {
      u3_noun key = u3dc("slav", c3__uv, u3k(u3h(sel)));
      map = u3kdb_put(map, key, u3k(val));
      sel = u3t(sel);
    }
    htd_u->fig_u.ses = map;
    u3z(val);
    u3z(les);
  } else {
    htd_u->fig_u.ses = ses;
  }
}

/* _http_io_talk(): start http I/O.
*/
static void
_http_io_talk(u3_auto* car_u)
{
  u3_httd* htd_u = (u3_httd*)car_u;

  //  XX remove [sen]
  //
  u3_noun wir = u3nt(u3i_string("http-server"),
                     u3dc("scot", c3__uv, htd_u->sev_l),
                     u3_nul);
  u3_noun cad = u3nc(c3__born, u3_nul);

  u3_auto_plan(car_u, u3_ovum_init(0, c3__e, wir, cad));

  //Setup spin stack
  htd_u->stk_u = u3t_sstack_open(htd_u->car_u.pir_u->who_d);

  if ( NULL == htd_u->stk_u ) {
    u3l_log("http.c: failed to open spin stack");
  }

  //  XX set liv_o on done/swap?
  //
}

/* _http_ef_http_server(): dispatch an %http-server effect from %light.
*/
void
_http_ef_http_server(u3_httd* htd_u,
                     c3_w     sev_l,
                     c3_w     coq_l,
                     c3_w     seq_l,
                     u3_noun    tag,
                     u3_noun    dat)
{
  u3_hreq* req_u;

  //  sets server configuration
  //
  if ( c3y == u3r_sing_c("set-config", tag) ) {
    u3_http_ef_form(htd_u, u3k(dat));
  }
  else if ( c3y == u3r_sing_c("sessions", tag) ) {
    u3_http_ef_auth(htd_u, u3k(dat));
  }
  else if ( c3y == u3r_sing_c("embedders", tag) ) {
    u3z(htd_u->fig_u.bem);
    htd_u->fig_u.bem = u3k(dat);
  }
  //  handles a cache notification
  //
  else if ( c3y == u3r_sing_c("grow", tag) ) {
    // cache paths are /cache/(scot %ud aeon)/(scot %t url)
    u3_noun pax = u3k(dat);
    u3_noun url = u3h(u3t(u3t(pax)));
    u3h_put(htd_u->sax_p, url, pax);
  }
  //  responds to an open request
  //
  else if ( 0 != (req_u = _http_search_req(htd_u, sev_l, coq_l, seq_l)) ) {
    if ( c3y == u3r_sing_c("response", tag) ) {
      u3_noun response = dat;

      if ( c3y == u3r_sing_c("start", u3h(response)) ) {
        //  Separate the %start message into its components.
        //
        u3_noun response_header, data, complete;
        u3_noun status, headers;
        u3x_trel(u3t(response), &response_header, &data, &complete);
        u3x_cell(response_header, &status, &headers);

        _http_start_respond(req_u, u3k(status), u3k(headers), u3k(data),
                            u3k(complete));
      }
      else if ( c3y == u3r_sing_c("continue", u3h(response)) ) {
        //  Separate the %continue message into its components.
        //
        u3_noun data, complete;
        u3x_cell(u3t(response), &data, &complete);

        _http_continue_respond(req_u, u3k(data), u3k(complete));
      }
      else if (c3y == u3r_sing_c("cancel", u3h(response))) {
        _http_cancel_respond(req_u);
      }
      else {
        u3l_log("http: strange response");
      }
    }
    else {
      u3l_log("http: strange response");
    }
  }

  u3z(tag);
  u3z(dat);
}

/* _http_stream_slog(): emit slog to open connections
*/
static void
_http_stream_slog(void* vop_p, c3_w pri_w, u3_noun tan)
{
  u3_httd* htd_u = (u3_httd*)vop_p;
  u3_hreq* seq_u = htd_u->fig_u.seq_u;

  //  only do the work if there are open slog streams
  //
  if ( 0 != seq_u ) {
    u3_weak data = u3_none;

    if ( c3y == u3a_is_atom(tan) ) {
      u3_noun lin = u3i_list(u3i_string("data:"),
                             u3k(tan),
                             c3_s2('\n', '\n'));
      u3_atom txt = u3qc_rap(3, lin);
      data = u3nt(u3_nul, u3r_met(3, txt), txt);
      u3z(lin);
    }
    else {
      u3_weak wol = u3_none;

      //  if we have no arvo kernel and can't evaluate nock,
      //  only send %leaf tanks
      //
      if ( 0 == u3A->roc ) {
        if ( c3__leaf == u3h(tan) ) {
          wol = u3nc(u3k(u3t(tan)), u3_nul);
        }
      }
      else {
        c3_h col_h = u3_term_get_blew(0).col_h;
        wol = u3dc("wash", u3nc(0, col_h), u3k(tan));
      }

      if ( u3_none != wol ) {
        u3_noun low = wol;
        u3_noun paz = u3_nul;
        while ( u3_nul != low ) {
          u3_noun lin = u3i_list(u3i_string("data:"),
                                 u3qc_rap(3, u3h(low)),
                                 c3_s2('\n', '\n'));
          paz = u3kb_weld(paz, lin);
          low = u3t(low);
        }
        u3_atom txt = u3qc_rap(3, paz);
        data = u3nt(u3_nul, u3r_met(3, txt), txt);
        u3z(paz);
      }

      u3z(wol);
    }

    if ( u3_none != data ) {
      while ( 0 != seq_u ) {
        _http_continue_respond(seq_u, u3k(data), c3n);
        seq_u = seq_u->nex_u;
      }
    }

    u3z(data);
  }

  u3z(tan);
}

/* _http_spin_timer_cb(): send heartbeat to slog streams and restart timer
*/
static void
_http_spin_timer_cb(uv_timer_t* tim_u)
{
  u3_httd* htd_u = tim_u->data;
  u3_hreq* siq_u = htd_u->fig_u.siq_u;

  if ( 0 != siq_u ) {
    u3t_spin* stk_u = htd_u->stk_u;

    if ( NULL != stk_u ) {
      c3_y loc_y[sizeof(stk_u->dat_y)];  //  private snapshot of the used region
      c3_w off_w = 0;
      c3_o red_o = c3n;
      c3_w try_w, s1_w, s2_w;

      //  seqlock read: the serf writes this shared memory concurrently. copy
      //  the used region under a consistency check (seq_h unchanged and even
      //  across the copy) so a push/pop mid-read can't tear or crash us; build
      //  the response from the private copy only. retry on conflict, but bail
      //  after a bounded number of attempts (serf churning or wedged) and just
      //  skip this frame -- the client keeps the previous "spinning on".
      //
      for ( try_w = 0; try_w < SPIN_READ_TRIES; try_w++ ) {
        s1_w = __atomic_load_n(&stk_u->seq_h, __ATOMIC_ACQUIRE);

        if ( s1_w & 1 ) {
          continue;                            //  serf mid-write
        }

        off_w = stk_u->off_h;

        if ( off_w > sizeof(stk_u->dat_y) ) {
          continue;                            //  torn/garbage offset
        }

        memcpy(loc_y, stk_u->dat_y, off_w);

        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        s2_w = __atomic_load_n(&stk_u->seq_h, __ATOMIC_RELAXED);

        if ( s1_w == s2_w ) {
          red_o = c3y;                         //  consistent snapshot
          break;
        }
      }

      if ( (c3y == red_o) && (sizeof(c3_h) < off_w) ) {
        //  output buffer can't exceed stack buffer + "data:" and 2 newlines
        //
        c3_c dat_c[] = "data:";
        c3_y buf_y[sizeof(stk_u->dat_y) + sizeof(dat_c) - 1 + 2];
        c3_w pos_w = off_w;
        c3_w out_w = 0;

        strcpy((c3_c*)buf_y, dat_c);
        out_w += sizeof(dat_c) - 1;

        while ( pos_w > sizeof(c3_h) ) {
          c3_h len_h;
          pos_w -= sizeof(c3_h);
          memcpy(&len_h, &loc_y[pos_w], sizeof(c3_h));

          //  malformed frame in the snapshot: stop rather than walk OOB
          //
          if ( len_h > pos_w ) break;
          pos_w -= len_h;

          buf_y[out_w++] = '/';
          memcpy(buf_y + out_w, &loc_y[pos_w], len_h);
          out_w += len_h;
        }
        buf_y[out_w++] = '\n';
        buf_y[out_w++] = '\n';

        {
          u3_atom txt = u3i_bytes(out_w, buf_y);
          u3_noun dat = u3nt(u3_nul, u3r_met(3, txt), txt);

          while ( 0 != siq_u ) {
            _http_continue_respond(siq_u, u3k(dat), c3n);
            siq_u = siq_u->nex_u;
          }
          u3z(dat);
        }
      }
    }

    uv_timer_start(htd_u->fig_u.sin_u, _http_spin_timer_cb,
                   SPIN_TIMER, 0);
  }
}


/* _http_seq_heartbeat_cb(): send heartbeat to slog streams and restart timer
*/
static void
_http_seq_heartbeat_cb(uv_timer_t* tim_u)
{
  u3_httd* htd_u = tim_u->data;
  u3_hreq* seq_u = htd_u->fig_u.seq_u;
  u3_hreq* siq_u = htd_u->fig_u.siq_u;

  // slog endpoints
  if ( 0 != seq_u ) {
    u3_noun dat = u3nt(u3_nul, 1, c3_s1('\n'));
    while ( 0 != seq_u ) {
      _http_continue_respond(seq_u, u3k(dat), c3n);
      seq_u = seq_u->nex_u;
    }
    u3z(dat);
  }

  // spin endpoints
  if ( 0 != siq_u ) {
    u3_noun dat = u3nt(u3_nul, 1, c3_s1('\n'));
    while ( 0 != siq_u ) {
      _http_continue_respond(siq_u, u3k(dat), c3n);
      siq_u = siq_u->nex_u;
    }
    u3z(dat);
  }

  uv_timer_start(htd_u->fig_u.sit_u, _http_seq_heartbeat_cb,
                 HEARTBEAT_TIMEOUT, 0);
}

/* _http_io_kick(): apply effects.
*/
static c3_o
_http_io_kick(u3_auto* car_u, u3_noun wir, u3_noun cad)
{
  u3_httd* htd_u = (u3_httd*)car_u;

  u3_noun tag, dat, i_wir, t_wir;

  if (  (c3n == u3r_cell(wir, &i_wir, &t_wir))
     || (c3n == u3r_cell(cad, &tag, &dat))
     || (c3n == u3r_sing_c("http-server", i_wir)) )
  {
    u3z(wir); u3z(cad);
    return c3n;
  }

  //  XX this needs to be rewritten, it defers (c3n) in cases it should not
  //
  {
    u3_noun pud = t_wir;
    u3_noun p_pud, t_pud, tt_pud, q_pud, r_pud, s_pud;
    c3_l    sev_l, coq_l, seq_l;


    if ( (c3n == u3r_cell(pud, &p_pud, &t_pud)) ||
         (c3n == u3v_lily(c3__uv, u3k(p_pud), &sev_l)) )
    {
      u3z(wir); u3z(cad);
      return c3n;
    }

    if ( u3_nul == t_pud ) {
      coq_l = seq_l = 0;
    }
    else {
      if ( (c3n == u3r_cell(t_pud, &q_pud, &tt_pud)) ||
           (c3n == u3v_lily(c3__ud, u3k(q_pud), &coq_l)) )
      {
        u3z(wir); u3z(cad);
        return c3n;
      }

      if ( u3_nul == tt_pud ) {
        seq_l = 0;
      } else {
        if ( (c3n == u3r_cell(tt_pud, &r_pud, &s_pud)) ||
             (u3_nul != s_pud) ||
             (c3n == u3v_lily(c3__ud, u3k(r_pud), &seq_l)) )
        {
          u3z(wir); u3z(cad);
          return c3n;
        }
      }
    }

    _http_ef_http_server(htd_u, sev_l, coq_l, seq_l, u3k(tag), u3k(dat));
    u3z(wir); u3z(cad);
    return c3y;
  }
}

static c3_w
_http_io_mark_requests(u3_hreq* req_u)
{
  c3_w siz_w = 0;
  for ( ; req_u; req_u = req_u->nex_u ) {
    if ( u3_none != req_u->hed ) {
      siz_w += u3a_mark_noun(req_u->hed);
    }
    if ( u3_none != req_u->con ) {
      siz_w += u3a_mark_noun(req_u->con);
    }
  }
  return siz_w;
}

static u3m_quac**
_http_io_mark(u3_auto* car_u, c3_w *out_w)
{
  u3m_quac** all_u = c3_malloc(6 * sizeof(*all_u));
  u3_httd*   htd_u = (u3_httd*)car_u;

  all_u[0] = c3_malloc(sizeof(**all_u));
  all_u[0]->nam_c = strdup("session tokens");
  all_u[0]->siz_w = 4 * u3a_mark_noun(htd_u->fig_u.ses);
  all_u[0]->qua_u = 0;

  all_u[1] = c3_malloc(sizeof(**all_u));
  all_u[1]->nam_c = strdup("embedder desks");
  all_u[1]->siz_w = 4 * u3a_mark_noun(htd_u->fig_u.bem);
  all_u[1]->qua_u = 0;

  //TODO  mark fig_u.for_u->dom, fig_u.for_u->cer_u ?

  all_u[2] = c3_malloc(sizeof(**all_u));
  all_u[2]->nam_c = strdup("url->scry cache");
  all_u[2]->siz_w = 4 * u3h_mark_tot(htd_u->sax_p);
  all_u[2]->qua_u = 0;

  all_u[3] = c3_malloc(sizeof(**all_u));
  all_u[3]->nam_c = strdup("scry->noun cache");
  all_u[3]->siz_w = 4 * u3h_mark_tot(htd_u->nax_p);
  all_u[3]->qua_u = 0;

  c3_w req_w = _http_io_mark_requests(htd_u->fig_u.seq_u)
             + _http_io_mark_requests(htd_u->fig_u.siq_u);

  for ( u3_http* htp_u = htd_u->htp_u;
        htp_u;
        htp_u = htp_u->nex_u )
  {
    for ( u3_hcon* hon_u = htp_u->hon_u;
          hon_u;
          hon_u = hon_u->nex_u )
    {
      req_w += _http_io_mark_requests(hon_u->req_u);
    }
  }

  all_u[4] = c3_malloc(sizeof(**all_u));
  all_u[4]->nam_c = strdup("request nouns");
  all_u[4]->siz_w = 4 * req_w;
  all_u[4]->qua_u = 0;

  all_u[5] = 0;

  *out_w = 0;
  for ( c3_w i_w = 0; all_u[i_w]; ++i_w ) {
    *out_w += all_u[i_w]->siz_w;
  }

  return all_u;
}

/* _http_io_exit(): shut down http.
*/
static void
_http_io_exit(u3_auto* car_u)
{
  u3_httd* htd_u = (u3_httd*)car_u;

  u3h_free(htd_u->sax_p);
  u3h_free(htd_u->nax_p);

  u3t_sstack_close(htd_u->stk_u);
  htd_u->stk_u = NULL;

  //  dispose of configuration to avoid restarts
  //
  _http_form_free(htd_u);
  _http_auth_free(htd_u);

  //  close all servers
  //
  //  XX broken
  //
  // for ( u3_http* htp_u = htd_u->htp_u; htp_u; htp_u = htp_u->nex_u ) {
  //   _http_serv_close(htp_u);
  // }

  {
    u3_atom lin = u3i_string("data:urbit shutting down\n\n");
    u3_noun dat = u3nt(u3_nul, u3r_met(3, lin), lin);
    u3_hreq* seq_u = htd_u->fig_u.seq_u;
    while ( 0 != seq_u ) {
      _http_continue_respond(seq_u, u3k(dat), c3y);
      seq_u = seq_u->nex_u;
    }
    u3z(dat);
  }


  _http_release_ports_file(u3_Host.dir_c);
}

/* _http_io_info(): produce status info.
*/
static u3_noun
_http_io_info(u3_auto* car_u)
{
  u3_httd*  htd_u = (u3_httd*)car_u;
  u3_http*  htp_u = htd_u->htp_u;
  c3_w      sec_w = 0;
  u3_hreq*  seq_u = htd_u->fig_u.seq_u;
  u3_noun   res;

  //  XX review: metrics
  //
  while ( 0 != seq_u ) {
    sec_w++;
    seq_u = seq_u->nex_u;
  }
  res = u3i_list(
    u3_pier_mase("instance", htd_u->sev_l),
    u3_pier_mase("open-slogstreams", u3i_word(sec_w)));

  while ( 0 != htp_u ) {
    res = u3nc(
      u3_pier_mass(
        u3dc("scot", c3__uv, htp_u->sev_l),
        u3i_list(
          u3_pier_mase("secure",      htp_u->sec),
          u3_pier_mase("loopback",    htp_u->lop),
          u3_pier_mase("live",        htp_u->liv),
          u3_pier_mase("port",        htp_u->por_s),
          u3_pier_mase("connections", htp_u->coq_l))),
      res);
    htp_u = htp_u->nex_u;
  }
  return u3kb_flop(res);
}

/* _http_io_slog(): print status info.
*/
static void
_http_io_slog(u3_auto* car_u)
{
  u3_httd* htd_u = (u3_httd*)car_u;
  c3_y sec_y = 0;
  u3_hreq* seq_u = htd_u->fig_u.seq_u;
  while ( 0 != seq_u ) {
    sec_y++;
    seq_u = seq_u->nex_u;
  }
  u3l_log("      open slogstreams: %d", sec_y);
}

/* u3_http_io_init(): initialize http I/O.
*/
u3_auto*
u3_http_io_init(u3_pier* pir_u)
{
  u3_httd* htd_u = c3_calloc(sizeof(*htd_u));
  htd_u->sax_p = u3h_new();
  htd_u->nax_p = u3h_new_cache(512);

  {
    //NOTE  __Host- prefix should be skipped on insecure connections
    u3_noun key = u3dt("cat", 3,
      u3i_string("__Host-urbauth-"),
      u3dc("scot", 'p', u3i_chubs(2, pir_u->who_d)));
    htd_u->fig_u.ses = u3_nul;
    htd_u->fig_u.key_c = u3r_string(key);
    htd_u->fig_u.key_w = strlen(htd_u->fig_u.key_c);
    u3z(key);
  }

  u3_auto* car_u = &htd_u->car_u;
  car_u->nam_m = c3__http;
  car_u->liv_o = c3n;
  car_u->io.talk_f = _http_io_talk;
  car_u->io.info_f = _http_io_info;
  car_u->io.slog_f = _http_io_slog;
  car_u->io.kick_f = _http_io_kick;
  car_u->io.mark_f = _http_io_mark;
  car_u->io.exit_f = _http_io_exit;

  pir_u->sop_p = htd_u;
  pir_u->sog_f = _http_stream_slog;

  uv_timer_t* sit_u = c3_malloc(sizeof(*sit_u));
  sit_u->data = htd_u;
  uv_timer_init(u3L, sit_u);
  uv_timer_start(sit_u, _http_seq_heartbeat_cb, HEARTBEAT_TIMEOUT, 0);
  htd_u->fig_u.sit_u = sit_u;

  uv_timer_t* sin_u = c3_malloc(sizeof(*sin_u));
  sin_u->data = htd_u;
  uv_timer_init(u3L, sin_u);
  htd_u->fig_u.sin_u = sin_u;

  {
    u3_noun now;
    struct timeval tim_u;
    gettimeofday(&tim_u, 0);

    now = u3m_time_in_tv(&tim_u);
    htd_u->sev_l = u3r_mug(now);
    u3z(now);
  }

  //  XX retry up to N?
  //
  // car_u->ev.bail_f = ...;

  return car_u;
}
