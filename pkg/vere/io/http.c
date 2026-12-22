/// @file

#include "vere.h"
#include "blob.h"
#include "io/bwire_http.h"

#include "h2o.h"
#include "noun.h"
#include "openssl/err.h"
#include "openssl/ssl.h"
#include "version.h"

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
      c3_o             las_o;           //  was scry at now
      c3_o             aut_o;           //  scried as authenticated
      struct _u3_preq* pre_u;           //  prev in device's list
      struct _u3_preq* nex_u;           //  next in device's list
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

/* u3_form: http config from %eyre
*/
  typedef struct _u3_form {
    c3_o             pro;               //  proxy
    c3_o             log;               //  keep access log
    c3_o             red;               //  redirect to HTTPS
    uv_buf_t         key_u;             //  PEM RSA private key
    uv_buf_t         cer_u;             //  PEM certificate chain
  } u3_form;

/* u3_hfig: general http configuration
*/
  typedef struct _u3_hfig {
    u3_form*         for_u;             //  config from %eyre
    c3_c*            key_c;             //  auth token key
    u3_noun          ses;               //  valid session tokens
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
  u3_preq*           peq_u;             //  scry-backed requests in flight
} u3_httd;

static u3_weak _http_rec_to_httq(h2o_req_t* rec_u);
static u3_hreq* _http_req_prepare(h2o_req_t* rec_u, u3_hreq* (*new_f)(u3_hcon*, h2o_req_t*));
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
  return ( 0 == strncmp(vec_u.base, "GET",     vec_u.len) ) ? u3i_string("GET") :
         ( 0 == strncmp(vec_u.base, "PUT",     vec_u.len) ) ? u3i_string("PUT")  :
         ( 0 == strncmp(vec_u.base, "POST",    vec_u.len) ) ? u3i_string("POST") :
         ( 0 == strncmp(vec_u.base, "HEAD",    vec_u.len) ) ? u3i_string("HEAD") :
         ( 0 == strncmp(vec_u.base, "CONNECT", vec_u.len) ) ? u3i_string("CONNECT") :
         ( 0 == strncmp(vec_u.base, "DELETE",  vec_u.len) ) ? u3i_string("DELETE") :
         ( 0 == strncmp(vec_u.base, "OPTIONS", vec_u.len) ) ? u3i_string("OPTIONS") :
         ( 0 == strncmp(vec_u.base, "TRACE",   vec_u.len) ) ? u3i_string("TRACE") :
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

  //  reject what is not [p=@ q=@] (a blot puts a cell in q), and indirect
  //  lengths (> 2 GiB on 32-bit), instead of asserting in king
  //
  if (  (c3n == u3a_is_cell(oct))
     || (c3n == u3a_is_atom(u3t(oct)))
     || (c3n == u3a_is_cat(u3h(oct))) )
  {
    u3l_log("http: malformed or oversized octs body rejected");
    u3z(oct);
    return 0;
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

/* _http_heds_to_noun(): convert h2o_header_t to (list (pair @t @t))
*/
static u3_noun
_http_heds_to_noun(h2o_header_t* hed_u, c3_d hed_d)
{
  u3_noun hed = u3_nul;
  c3_d dex_d  = hed_d;

  h2o_header_t deh_u;

  while ( 0 < dex_d ) {
    deh_u = hed_u[--dex_d];
    hed = u3nc(u3nc(_http_vec_to_atom(*deh_u.name),
                    _http_vec_to_atom(deh_u.value)), hed);
  }

  return hed;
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

/* _http_heds_dispose(): pool dispose callback for a header list.
*/
static void
_http_heds_dispose(void* ptr_v)
{
  _http_heds_free(*(u3_hhed**)ptr_v);
}

/* _http_heds_keep(): free [hed_u] when [rec_u] is disposed. h2o keeps
**   pointers into header values until it has written the response.
*/
static void
_http_heds_keep(h2o_req_t* rec_u, u3_hhed* hed_u)
{
  if ( hed_u ) {
    u3_hhed** hed_p = h2o_mem_alloc_shared(&rec_u->pool, sizeof(*hed_p),
                                           _http_heds_dispose);
    *hed_p = hed_u;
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

/* _http_req_is_auth(): returns c3y if rec_u contains a valid auth cookie
*/
static c3_o
_http_req_is_auth(u3_hfig* fig_u, h2o_req_t* rec_u)
{
  if ( !fig_u->key_c ) {
    return c3n;
  }

  c3_c*   key_c = fig_u->key_c;
  size_t  kln_i = strlen(key_c);
  ssize_t hin_i = -1;

  //  scan all cookie headers because HTTP/2 clients split cookies across
  //  multiple header fields
  //
  while ( -1 != (hin_i = h2o_find_header(&rec_u->headers,
                                         H2O_TOKEN_COOKIE, hin_i)) )
  {
    h2o_iovec_t coo_u = rec_u->headers.entries[hin_i].value;
    size_t      pos_i = 0;

    while ( pos_i < coo_u.len ) {
      while ( (pos_i < coo_u.len) &&
              ((' ' == coo_u.base[pos_i]) || ('\t' == coo_u.base[pos_i]) ||
               (';' == coo_u.base[pos_i])) )
      {
        pos_i++;
      }
      size_t seg_i = pos_i;
      while ( (pos_i < coo_u.len) && (';' != coo_u.base[pos_i]) ) {
        pos_i++;
      }
      size_t sln_i = pos_i - seg_i;
      if ( (sln_i > kln_i) &&
           ('=' == coo_u.base[seg_i + kln_i]) &&
           (0 == memcmp(coo_u.base + seg_i, key_c, kln_i)) )
      {
        const c3_c* val_c = coo_u.base + seg_i + kln_i + 1u;
        size_t      vln_i = sln_i - (kln_i + 1u);
        while ( (vln_i > 0) &&
                ((' ' == val_c[vln_i - 1u]) || ('\t' == val_c[vln_i - 1u])) )
        {
          vln_i--;
        }
        if ( vln_i <= 128u ) {
          u3_noun aut = u3kdi_has(u3k(fig_u->ses),
                                  u3i_bytes((c3_w)vln_i, (const c3_y*)val_c));
          u3_assert(c3y == aut || c3n == aut);
          if ( c3y == aut ) {
            return c3y;
          }
        }
      }
    }
  }

  return c3n;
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
}

/* _http_req_done(): request finished, deallocation callback
*/
static void
_http_req_done(void* ptr_v)
{
  u3_hreq* req_u = (u3_hreq*)ptr_v;
  _http_req_close(req_u);
  _http_req_unlink(req_u);
}

/* _http_spin_done(): spin stackrequest finished, deallocation callback
*/
static void
_http_spin_done(void* ptr_v)
{
  u3_hreq* siq_u = (u3_hreq*)ptr_v;
  _http_req_close(siq_u);
  _http_spin_unlink(siq_u);
}

/* _http_seq_done(): slog stream request finished, deallocation callback
*/
static void
_http_seq_done(void* ptr_v)
{
  u3_hreq* seq_u = (u3_hreq*)ptr_v;
  _http_req_close(seq_u);
  _http_seq_unlink(seq_u);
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

      if ( !gen_u ) break;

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

/* _http_req_new(): receive standard http request.
*/
static u3_hreq*
_http_req_new(u3_hcon* hon_u, h2o_req_t* rec_u)
{
  u3_hreq* req_u = h2o_mem_alloc_shared(&rec_u->pool, sizeof(*req_u),
                                        _http_req_done);
  memset(req_u, 0, sizeof(*req_u));
  req_u->rec_u = rec_u;
  req_u->sat_e = u3_rsat_init;

  _http_req_link(hon_u, req_u);

  return req_u;
}

/* _http_spin_new(): receive spin stack http request.
*/
static u3_hreq*
_http_spin_new(u3_hcon* hon_u, h2o_req_t* rec_u)
{
  // XX change to be for spin
  u3_hreq* req_u = h2o_mem_alloc_shared(&rec_u->pool, sizeof(*req_u),
                                        _http_spin_done);
  memset(req_u, 0, sizeof(*req_u));
  req_u->rec_u = rec_u;
  req_u->sat_e = u3_rsat_plan;

  _http_spin_link(hon_u, req_u);

  return req_u;
}

/* _http_seq_new(): receive slog stream http request.
*/
static u3_hreq*
_http_seq_new(u3_hcon* hon_u, h2o_req_t* rec_u)
{
  u3_hreq* req_u = h2o_mem_alloc_shared(&rec_u->pool, sizeof(*req_u),
                                        _http_seq_done);
  memset(req_u, 0, sizeof(*req_u));
  req_u->rec_u = rec_u;
  req_u->sat_e = u3_rsat_plan;

  _http_seq_link(hon_u, req_u);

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

/* _http_preq_new(): scry-backed request, listed on its device so that
**                   its path is marked while its scry is in flight.
*/
static u3_preq*
_http_preq_new(u3_httd* htd_u, u3_hreq* req_u, u3_noun pax)
{
  u3_preq* peq_u = c3_calloc(sizeof(*peq_u));

  peq_u->req_u = req_u;
  peq_u->htd_u = htd_u;
  peq_u->pax   = pax;
  peq_u->las_o = c3n;
  peq_u->aut_o = c3n;

  peq_u->nex_u = htd_u->peq_u;
  if ( htd_u->peq_u ) {
    htd_u->peq_u->pre_u = peq_u;
  }
  htd_u->peq_u = peq_u;

  return peq_u;
}

/* _http_preq_free(): unlist and free a scry-backed request.
*/
static void
_http_preq_free(u3_preq* peq_u)
{
  u3_httd* htd_u = peq_u->htd_u;

  if ( peq_u->pre_u ) {
    peq_u->pre_u->nex_u = peq_u->nex_u;
  }
  else {
    htd_u->peq_u = peq_u->nex_u;
  }

  if ( peq_u->nex_u ) {
    peq_u->nex_u->pre_u = peq_u->pre_u;
  }

  u3z(peq_u->pax);
  c3_free(peq_u);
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
    u3_noun key = u3nc(peq_u->aut_o, u3k(peq_u->pax));
    u3h_put(htd_u->nax_p, key, nun);
    u3z(key);
  }
  else {
    u3z(nun);
  }

  _http_preq_free(peq_u);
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
_http_req_dispatch(u3_hreq* req_u, u3_noun req)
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
      u3_noun dat = u3nt(htp_u->sec, adr, u3k(req));

      cad = ( c3y == req_u->hon_u->htp_u->lop )
            ? u3nc(u3i_string("request-local"), dat)
            : u3nc(u3i_string("request"), dat);
      u3_auto_plan(&htd_u->car_u, u3_ovum_init(0, c3__e, wir, cad));
    }
    else {
      // '/_~_/' found
      bas_c = bas_c + 4;  //  retain '/' after /_~_
      len_w = len_w - 4;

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

      u3_hfig* fig_u = &req_u->hon_u->htp_u->htd_u->fig_u;
      h2o_req_t* rec_u = req_u->rec_u;

      req_u->peq_u = _http_preq_new(htd_u, req_u, u3_nul);
      req_u->peq_u->las_o = las_o;
      req_u->peq_u->aut_o = _http_req_is_auth(fig_u, rec_u);
      req_u->sat_e = u3_rsat_peek;

      u3_noun gang = ( _(req_u->peq_u->aut_o) )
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

      if ( c3n == _http_peek_dispatch(req_u, &bem, gang, spur) ) {
        _http_preq_free(req_u->peq_u);
        req_u->peq_u = NULL;
      }
      u3z(gang);
      u3z(spur);
      _free_beam(&bem);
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
    u3_weak req = _http_rec_to_httq(rec_u);
    if ( u3_none == req ) {
      if ( (u3C.wag_h & u3o_verbose) ) {
        u3l_log("strange %.*s request", (c3_i)rec_u->method.len,
                rec_u->method.base);
      }
      c3_c* msg_c = "bad request";
      h2o_send_error_generic(rec_u, 400, msg_c, msg_c, 0);
    }
    else {
      u3_hreq* req_u = _http_req_prepare(rec_u, _http_req_new);
      _http_req_dispatch(req_u, req);
    }
    //  can be u3_none
    //
    u3z(req);
  }
  else if ( u3_none == u3r_at(7, nun) ) {
    h2o_send_error_500(rec_u, "Internal Server Error", "scry failed", 0);
  }
  else {
    u3_noun auth, response_header, data;
    u3x_qual(u3t(u3t(nun)), &auth, 0, &response_header, &data);
    u3_noun status, headers;
    u3x_cell(response_header, &status, &headers);

    // check auth
    if ( (c3y == auth)
      && (c3n == _http_req_is_auth(&htd_u->fig_u, rec_u)) )
    {
      h2o_send_error_403(rec_u, "Unauthorized", "unauthorized", 0);
    }
    else {
      req_u->sat_e = u3_rsat_plan;
      _http_start_respond(req_u, u3k(status), u3k(headers), u3k(data), c3y);
    }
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

  if ( u3_nul == nun ) {
    u3_weak req = _http_rec_to_httq(rec_u);
    if ( u3_none == req ) {
      if ( (u3C.wag_h & u3o_verbose) ) {
        u3l_log("strange %.*s request", (c3_i)rec_u->method.len,
                rec_u->method.base);
      }
      c3_c* msg_c = "bad request";
      h2o_send_error_generic(rec_u, 400, msg_c, msg_c, 0);
    }
    else {
      u3z(req);
      h2o_send_error_500(rec_u, "Internal Server Error", "scry failed", 0);
    }
  }
  else if ( u3_none == u3r_at(7, nun) ) {
    h2o_send_error_500(rec_u, "Internal Server Error", "scry failed", 0);
  }
  else {
    u3_noun auth, response_header, data;
    u3x_qual(u3t(u3t(nun)), &auth, 0, &response_header, &data);
    u3_noun status, headers;
    u3x_cell(response_header, &status, &headers);

    // check auth
    if ( (c3y == auth)
      && (c3n == _http_req_is_auth(&htd_u->fig_u, rec_u)) )
    {
      h2o_send_error_403(rec_u, "Unauthorized", "unauthorized", 0);
    }
    else {
      req_u->sat_e = u3_rsat_plan;
      _http_start_respond(req_u, u3k(status), u3k(headers), u3k(data), c3y);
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
  _http_preq_free(peq_u);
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

  u3_weak nac = u3h_get(htd_u->nax_p, sac);
  if ( u3_none == nac ) {
    // noun not in cache; scry it
    req_u->peq_u = _http_preq_new(htd_u, req_u, u3k(sac));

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

static const size_t BLOB_HTTP_CHUNK = 256u * 1024u;

typedef struct _u3_bgen_state {
  h2o_req_t*  rec_u;
  u3_blob*    lob_u;
  c3_y        rot_y[32];
  c3_d        cur_d;
  c3_d        rem_d;
  c3_y*       buf_y;
  size_t      cap_i;
  size_t      got_i;
  c3_o        ok_o;
  c3_o        busy_o;
  c3_o        dead_o;
  uv_work_t   wrk_u;
} u3_bgen_state;

typedef struct _u3_bgen {
  h2o_generator_t neg_u;
  u3_bgen_state*  sta_u;
  u3_hhed*        hed_u;
} u3_bgen;

static void
_http_bgen_state_free(u3_bgen_state* sta_u)
{
  u3_blob_close(sta_u->lob_u);
  c3_free(sta_u->buf_y);
  c3_free(sta_u);
}

static void
_http_bgen_work_cb(uv_work_t* wrk_u)
{
  u3_bgen_state* sta_u = (u3_bgen_state*)wrk_u->data;
  sta_u->ok_o = u3_blob_read_range(sta_u->lob_u, sta_u->rot_y,
                                   sta_u->cur_d, sta_u->buf_y,
                                   sta_u->got_i);
}

static void
_http_bgen_after_cb(uv_work_t* wrk_u, c3_i sas_i)
{
  u3_bgen_state* sta_u = (u3_bgen_state*)wrk_u->data;
  sta_u->busy_o = c3n;

  if ( c3y == sta_u->dead_o ) {
    _http_bgen_state_free(sta_u);
    return;
  }
  if ( (0 != sas_i) || (c3n == sta_u->ok_o) ) {
    h2o_send(sta_u->rec_u, NULL, 0, H2O_SEND_STATE_ERROR);
    return;
  }

  sta_u->cur_d += sta_u->got_i;
  sta_u->rem_d -= sta_u->got_i;

  h2o_iovec_t vec_u = h2o_iovec_init(sta_u->buf_y, sta_u->got_i);
  h2o_send_state_t end_e = (0 == sta_u->rem_d) ? H2O_SEND_STATE_FINAL
                                               : H2O_SEND_STATE_IN_PROGRESS;
  h2o_send(sta_u->rec_u, &vec_u, 1, end_e);
}

static void
_http_bgen_proceed(h2o_generator_t* neg_u, h2o_req_t* rec_u)
{
  u3_bgen*       gen_u = (u3_bgen*)neg_u;
  u3_bgen_state* sta_u = gen_u->sta_u;
  (void)rec_u;
  if ( !sta_u || (c3y == sta_u->dead_o) || (c3y == sta_u->busy_o) ) {
    return;
  }
  if ( 0 == sta_u->rem_d ) {
    h2o_send(sta_u->rec_u, NULL, 0, H2O_SEND_STATE_FINAL);
    return;
  }
  sta_u->busy_o = c3y;
  sta_u->got_i  = (sta_u->rem_d < sta_u->cap_i) ? (size_t)sta_u->rem_d : sta_u->cap_i;
  sta_u->ok_o   = c3n;
  sta_u->wrk_u.data = sta_u;

  //  ponytail: runs chunk reads on the default 4-thread libuv pool.
  //  increase UV_THREADPOOL_SIZE or add a dedicated pool if blob downloads
  //  starve other libuv work.
  //
  if ( 0 != uv_queue_work(u3L, &sta_u->wrk_u, _http_bgen_work_cb, _http_bgen_after_cb) ) {
    sta_u->busy_o = c3n;
    h2o_send(sta_u->rec_u, NULL, 0, H2O_SEND_STATE_ERROR);
  }
}

static void
_http_bgen_stop(h2o_generator_t* neg_u, h2o_req_t* rec_u)
{
  u3_bgen* gen_u = (u3_bgen*)neg_u;
  (void)rec_u;
  if ( gen_u->sta_u ) {
    u3_bgen_state* sta_u = gen_u->sta_u;
    gen_u->sta_u = NULL;
    sta_u->dead_o = c3y;
    sta_u->rec_u  = NULL;
    if ( c3n == sta_u->busy_o ) {
      _http_bgen_state_free(sta_u);
    }
  }
}

static void
_http_bgen_dispose(void* ptr_v)
{
  u3_bgen* gen_u = (u3_bgen*)ptr_v;
  _http_bgen_stop(&gen_u->neg_u, NULL);
  if ( gen_u->hed_u ) {
    _http_heds_free(gen_u->hed_u);
    gen_u->hed_u = NULL;
  }
}

static c3_i
_http_parse_u64_dec(const c3_c* p, const c3_c* e, c3_d* out_d)
{
  if ( p >= e ) return 0;
  c3_d v   = 0;
  c3_t ovf = 0;

  for ( ; p < e; p++ ) {
    if ( (*p < '0') || (*p > '9') ) return 0;
    c3_d dig = (c3_d)(*p - '0');
    if ( v > (c3_d_max - dig) / 10ULL ) ovf = 1;
    else v = v * 10ULL + dig;
  }
  if ( ovf ) return -1;
  *out_d = v;
  return 1;
}

/* u3_http_parse_range(): parse single HTTP Range header into [sta_d, end_d].
*/
c3_i
u3_http_parse_range(const c3_c* val_c, size_t len_i, c3_d tot_d,
                    c3_d* sta_d, c3_d* end_d)
{
  //  ponytail: single byte-range only. multi-range requests fall back to
  //  a 200 full body per RFC 9110. add multipart/byteranges if needed.
  //
  if ( !val_c || (len_i < 7) || (0 != memcmp(val_c, "bytes=", 6)) ) return 0;
  const c3_c* p    = val_c + 6;
  const c3_c* e    = val_c + len_i;
  const c3_c* dash = memchr(p, '-', (size_t)(e - p));
  if ( !dash || memchr(p, ',', (size_t)(e - p)) ) return 0;

  if ( dash == p ) {
    c3_d suf = 0;
    c3_i rc  = _http_parse_u64_dec(dash + 1, e, &suf);
    if ( 0 == rc ) return 0;
    if ( (rc < 0) || (0 == suf) || (0 == tot_d) ) return -1;
    *sta_d = (suf >= tot_d) ? 0ULL : (tot_d - suf);
    *end_d = tot_d - 1ULL;
    return 1;
  }

  c3_d s   = 0;
  c3_i rcs = _http_parse_u64_dec(p, dash, &s);
  if ( 0 == rcs ) return 0;

  c3_d en = tot_d ? (tot_d - 1ULL) : 0ULL;
  if ( dash + 1 < e ) {
    c3_i rce = _http_parse_u64_dec(dash + 1, e, &en);
    if ( 0 == rce ) return 0;
    if ( rce < 0 ) return -1;
  }
  if ( (rcs < 0) || (0 == tot_d) || (s >= tot_d) ) return -1;
  if ( (dash + 1 < e) && (en < s) ) return -1;
  if ( en >= tot_d ) en = tot_d - 1ULL;
  *sta_d = s;
  *end_d = en;
  return 1;
}

/* _http_blob_stream_start(): start verified streaming response for a blob.
*/
static void
_http_blob_stream_start(h2o_req_t*  rec_u,
                        u3_blob*    lob_u,
                        const c3_y  rot_y[32],
                        c3_d        tot_d,
                        const c3_c* ctyp_c,
                        u3_hhed*    hed_u,
                        c3_o        imm_o)
{
  c3_c hex_c[65];
  u3_blob_hex(rot_y, hex_c);

  c3_c etag_c[68];
  snprintf(etag_c, sizeof(etag_c), "\"%s\"", hex_c);
  size_t etag_len = strlen(etag_c);
  c3_o   is_ok    = ((0 == rec_u->res.status) || (200 == rec_u->res.status))
                    ? c3y : c3n;
  c3_o   is_get   = h2o_memis(rec_u->method.base, rec_u->method.len,
                              H2O_STRLIT("GET")) ? c3y : c3n;
  c3_o   is_head  = h2o_memis(rec_u->method.base, rec_u->method.len,
                              H2O_STRLIT("HEAD")) ? c3y : c3n;

  //  ponytail: matches a single strong ETag or '*' on If-None-Match. add
  //  comma-list and weak ETag parsing if proxies need them.
  //
  if ( (c3y == is_ok) && ((c3y == is_get) || (c3y == is_head)) ) {
    ssize_t inm_i = h2o_find_header(&rec_u->headers, H2O_TOKEN_IF_NONE_MATCH, -1);
    if ( inm_i != -1 ) {
      h2o_iovec_t iv = rec_u->headers.entries[inm_i].value;
      if ( h2o_memis(iv.base, iv.len, etag_c, etag_len) ||
           h2o_memis(iv.base, iv.len, H2O_STRLIT("*")) )
      {
        _http_heds_keep(rec_u, hed_u);
        rec_u->res.status         = 304;
        rec_u->res.reason         = "Not Modified";
        rec_u->res.content_length = SIZE_MAX;
        if ( -1 == h2o_find_header(&rec_u->res.headers, H2O_TOKEN_ETAG, -1) ) {
          h2o_add_header(&rec_u->pool, &rec_u->res.headers, H2O_TOKEN_ETAG, NULL,
                         h2o_strdup(&rec_u->pool, etag_c, etag_len).base, etag_len);
        }
        if ( -1 == h2o_find_header(&rec_u->res.headers, H2O_TOKEN_ACCEPT_RANGES, -1) ) {
          h2o_add_header(&rec_u->pool, &rec_u->res.headers,
                         H2O_TOKEN_ACCEPT_RANGES, NULL, H2O_STRLIT("bytes"));
        }
        h2o_send_inline(rec_u, "", 0);
        return;
      }
    }
  }

  c3_d sta_d = 0;
  c3_d end_d = tot_d ? (tot_d - 1ULL) : 0ULL;
  c3_i rng_i = 0;
  if ( (c3y == is_ok) && (c3y == is_get) ) {
    ssize_t hin_i = h2o_find_header(&rec_u->headers, H2O_TOKEN_RANGE, -1);
    if ( hin_i != -1 ) {
      h2o_iovec_t val = rec_u->headers.entries[hin_i].value;
      rng_i = u3_http_parse_range(val.base, val.len, tot_d, &sta_d, &end_d);
    }
  }

  if ( rng_i < 0 ) {
    rec_u->res.headers.size = 0;
    _http_heds_free(hed_u);
    c3_c cr_c[64];
    c3_i cr_i = snprintf(cr_c, sizeof(cr_c), "bytes */%" PRIu64, tot_d);
    rec_u->res.status = 416;
    rec_u->res.reason = "Range Not Satisfiable";
    rec_u->res.content_length = 0;
    h2o_add_header(&rec_u->pool, &rec_u->res.headers,
                   H2O_TOKEN_CONTENT_RANGE, NULL,
                   h2o_strdup(&rec_u->pool, cr_c, (size_t)cr_i).base,
                   (size_t)cr_i);
    h2o_send_inline(rec_u, "", 0);
    return;
  }

  c3_d len_d = tot_d ? (end_d - sta_d + 1ULL) : 0ULL;

  rec_u->compress_hint = H2O_COMPRESS_HINT_DISABLE;
  if ( 1 == rng_i ) {
    rec_u->res.status = 206;
    rec_u->res.reason = "Partial Content";
  }
  else if ( 0 == rec_u->res.status ) {
    rec_u->res.status = 200;
    rec_u->res.reason = "OK";
  }
  rec_u->res.content_length = (len_d < (c3_d)SIZE_MAX)
                              ? (size_t)len_d : SIZE_MAX;

  if ( ctyp_c ) {
    size_t ct_len = strlen(ctyp_c);
    h2o_add_header(&rec_u->pool, &rec_u->res.headers,
                   H2O_TOKEN_CONTENT_TYPE, NULL,
                   h2o_strdup(&rec_u->pool, ctyp_c, ct_len).base, ct_len);
    //  the store serves anything the owner uploaded, from the ship's origin
    //
    h2o_add_header_by_str(&rec_u->pool, &rec_u->res.headers,
                          H2O_STRLIT("x-content-type-options"), 0, NULL,
                          H2O_STRLIT("nosniff"));
  }
  if ( -1 == h2o_find_header(&rec_u->res.headers, H2O_TOKEN_ACCEPT_RANGES, -1) ) {
    h2o_add_header(&rec_u->pool, &rec_u->res.headers,
                   H2O_TOKEN_ACCEPT_RANGES, NULL, H2O_STRLIT("bytes"));
  }
  if ( -1 == h2o_find_header(&rec_u->res.headers, H2O_TOKEN_ETAG, -1) ) {
    h2o_add_header(&rec_u->pool, &rec_u->res.headers, H2O_TOKEN_ETAG, NULL,
                   h2o_strdup(&rec_u->pool, etag_c, etag_len).base, etag_len);
  }
  if ( (c3y == imm_o) &&
       (-1 == h2o_find_header(&rec_u->res.headers, H2O_TOKEN_CACHE_CONTROL, -1)) )
  {
    h2o_add_header(&rec_u->pool, &rec_u->res.headers,
                   H2O_TOKEN_CACHE_CONTROL, NULL,
                   H2O_STRLIT("private, max-age=31536000, immutable"));
  }
  if ( 1 == rng_i ) {
    c3_c cr_c[96];
    c3_i cr_i = snprintf(cr_c, sizeof(cr_c),
                         "bytes %" PRIu64 "-%" PRIu64 "/%" PRIu64,
                         sta_d, end_d, tot_d);
    h2o_add_header(&rec_u->pool, &rec_u->res.headers,
                   H2O_TOKEN_CONTENT_RANGE, NULL,
                   h2o_strdup(&rec_u->pool, cr_c, (size_t)cr_i).base,
                   (size_t)cr_i);
  }

  if ( (c3y == is_head) || (0 == len_d) ) {
    _http_heds_keep(rec_u, hed_u);
    h2o_send_inline(rec_u, "", 0);
    return;
  }

  u3_bgen* gen_u = h2o_mem_alloc_shared(&rec_u->pool, sizeof(*gen_u),
                                        _http_bgen_dispose);
  gen_u->neg_u = (h2o_generator_t){ _http_bgen_proceed, _http_bgen_stop };
  gen_u->hed_u = hed_u;

  u3_bgen_state* sta_u = c3_calloc(sizeof(*sta_u));
  u3_blob_ref(lob_u);
  sta_u->rec_u = rec_u;
  sta_u->lob_u = lob_u;
  memcpy(sta_u->rot_y, rot_y, 32);
  sta_u->cur_d  = sta_d;
  sta_u->rem_d  = len_d;
  sta_u->cap_i  = (len_d < BLOB_HTTP_CHUNK) ? (size_t)len_d : BLOB_HTTP_CHUNK;
  sta_u->buf_y  = c3_malloc(sta_u->cap_i);
  sta_u->busy_o = c3n;
  sta_u->dead_o = c3n;
  gen_u->sta_u  = sta_u;

  h2o_start_response(rec_u, &gen_u->neg_u);
  _http_bgen_proceed(&gen_u->neg_u, rec_u);
}

/* _http_blob_lookup_start(): verify blob exists and start streaming response.
*/
static void
_http_blob_lookup_start(h2o_req_t* rec_u, u3_blob* lob_u,
                        const c3_y rot_y[32], c3_o chk_o, c3_d exp_d,
                        const c3_c* typ_c, u3_hhed* hed_u, c3_o imm_o)
{
  c3_d tot_d = 0;
  if ( (c3n == u3_blob_has(lob_u, rot_y, &tot_d)) ||
       ((c3y == chk_o) && (tot_d != exp_d)) )
  {
    _http_heds_free(hed_u);
    h2o_send_error_404(rec_u, "Not Found", "blob not found", 0);
    return;
  }
  _http_blob_stream_start(rec_u, lob_u, rot_y, tot_d, typ_c, hed_u, imm_o);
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
    c3_c* ori_c = NULL;
    if ( 0x200 > rec_u->version ) {
      ori_c = h2o_strdup(&rec_u->pool, hed_u->nam_c, hed_u->nam_w).base;
    }
    h2o_strtolower(hed_u->nam_c, hed_u->nam_w);

    if ( (0x200 <= rec_u->version) &&
         (10 == hed_u->nam_w) &&
         (0 == memcmp(hed_u->nam_c, "connection", 10)) )
    {
      hed_u = hed_u->nex_u;
      continue;
    }
    if ( (14 == hed_u->nam_w) &&
         (0 == memcmp(hed_u->nam_c, "content-length", 14)) )
    {
      has_len_i = 1;
    }
    else {
      h2o_add_header_by_str(&rec_u->pool, &rec_u->res.headers,
                            hed_u->nam_c, hed_u->nam_w, 1, ori_c,
                            hed_u->val_c, hed_u->val_w);
    }

    hed_u = hed_u->nex_u;
  }

  //  stream tagged [%blob type len root] responses directly from king store
  //
  {
    c3_o can_blot = __( (c3y == complete) && (status >= 200) &&
                        (204 != status) && (205 != status) &&
                        (304 != status) );
    if ( (u3_nul != data) && (c3y == can_blot) ) {
      u3_blob* lob_u  = req_u->hon_u->htp_u->htd_u->car_u.pir_u->lob_u;
      c3_d     blen_d = 0;
      c3_y     brot_y[32];
      if ( lob_u && (c3y == u3_blob_parse_blot(u3t(data), &blen_d, brot_y)) ) {
        _http_blob_lookup_start(rec_u, lob_u, brot_y, c3y, blen_d,
                                NULL, deh_u, c3n);
        u3z(status); u3z(headers); u3z(data); u3z(complete);
        return;
      }
    }
  }

  u3_hbod* bod_u = 0;

  if ( (u3_nul != data) && !emp_t ) {
    if ( !(bod_u = _cttp_bod_from_octs(u3k(u3t(data)))) ) {
      _http_heds_free(deh_u);  //  error_generic drops the arvo headers
      h2o_send_error_500(rec_u, "Internal Server Error", "bad body", 0);
      u3z(status); u3z(headers); u3z(data); u3z(complete);
      return;
    }
  }

  u3_hgen* gen_u = h2o_mem_alloc_shared(&rec_u->pool, sizeof(*gen_u),
                                        _http_hgen_dispose);
  gen_u->neg_u = (h2o_generator_t){ _http_hgen_proceed, _http_hgen_stop };
  gen_u->red   = c3y;
  gen_u->sat_e = ( c3y == complete || emp_t ) ? u3_hgen_done : u3_hgen_wait;
  gen_u->bod_u = bod_u;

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

  //  only a response still waiting for more can take more (not done, not failed)
  //
  if ( !gen_u || (u3_hgen_wait != gen_u->sat_e) ) {
    u3z(data); u3z(complete);
    return;
  }

  uv_timer_stop(req_u->tim_u);

  gen_u->sat_e = ( c3y == complete ) ? u3_hgen_done : u3_hgen_wait;

  if ( u3_nul != data ) {
    u3_hbod* bod_u = _cttp_bod_from_octs(u3k(u3t(data)));

    //  a body king can't send fails the response, as a timeout does
    //
    if ( !bod_u ) {
      if ( u3_hgen_wait == gen_u->sat_e ) {
        _http_req_kill(req_u);
      }
      gen_u->sat_e = u3_hgen_fail;
    }
    else if ( 0 == gen_u->bod_u ) {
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
      if ( !gen_u ) break;
      gen_u->sat_e = u3_hgen_fail;

      if ( c3y == gen_u->red ) {
        _http_hgen_send(gen_u);
      }
    }
  }
}

/* _http_rec_to_httq(): convert h2o_req_t to httq
*/
static u3_weak
_http_rec_to_httq(h2o_req_t* rec_u)
{
  u3_noun med = _http_vec_to_meth(rec_u->method);

  if ( u3_none == med ) {
    return u3_none;
  }

  u3_noun url = _http_vec_to_atom(rec_u->path);
  u3_noun hed = _http_heds_to_noun(rec_u->headers.entries,
                                   rec_u->headers.size);

  // restore host header
  hed = u3nc(u3nc(u3i_string("host"),
                  _http_vec_to_atom(rec_u->authority)),
             hed);

  u3_noun bod = _http_vec_to_octs(rec_u->entity);

  return u3nq(med, url, hed, bod);
}

typedef struct _h2o_uv_sock {         //  see private st_h2o_uv_socket_t
  h2o_socket_t     sok_u;             //  socket
  uv_stream_t*     han_u;             //  client stream handler (u3_hcon)
} h2o_uv_sock;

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
  u3_hreq* seq_u = new_f(hon_u, rec_u);

  seq_u->tim_u = c3_malloc(sizeof(*seq_u->tim_u));
  seq_u->tim_u->data = seq_u;
  uv_timer_init(u3L, seq_u->tim_u);
  uv_timer_start(seq_u->tim_u, _http_req_timer_cb, 600 * 1000, 0);

  return seq_u;
}

/* _http_spin_accept(): handle incoming http request on spin stack endpoint
*/
static c3_i
_http_spin_accept(h2o_handler_t* han_u, h2o_req_t* rec_u)
{
  u3_hcon* hon_u = _http_rec_sock(rec_u);
  
  if ( NULL == hon_u->htp_u->htd_u->stk_u ) {
    u3_hreq* req_u = _http_req_prepare(rec_u, _http_req_new);
    req_u->sat_e = u3_rsat_plan;
    _http_start_respond(req_u, 404, u3_nul, u3_nul, c3y);
    return 0;
  }

  c3_o     aut_o = _http_req_is_auth(&hon_u->htp_u->htd_u->fig_u, rec_u);

  //  if the request is not authenticated, reject it
  //
  if ( c3n == aut_o ) {
    u3_hreq* req_u = _http_req_prepare(rec_u, _http_req_new);
    req_u->sat_e = u3_rsat_plan;
    _http_start_respond(req_u, 403, u3_nul, u3_nul, c3y);
  }
  //  if it is authenticated, send slogstream/sse headers
  //
  else {
    u3_hreq* req_u = _http_req_prepare(rec_u, _http_spin_new);
    u3_noun  hed   = u3nl(u3nc(u3i_string("Content-Type"),
                               u3i_string("text/event-stream")),
                          u3nc(u3i_string("Cache-Control"),
                               u3i_string("no-cache")),
                          u3nc(u3i_string("Connection"),
                               u3i_string("keep-alive")));

    _http_start_respond(req_u, 200, hed, u3_nul, c3n);

    //TODO  auth token may expire at some point. if we want to close the
    //      slogstream when that happens, we need to store the token that
    //      was used alongside it...
  }
  return 0;
}

/* _http_seq_accept(): handle incoming http request on slogstream endpoint
*/
static c3_i
_http_seq_accept(h2o_handler_t* han_u, h2o_req_t* rec_u)
{
  u3_hcon* hon_u = _http_rec_sock(rec_u);
  c3_o     aut_o = _http_req_is_auth(&hon_u->htp_u->htd_u->fig_u, rec_u);

  //  if the request is not authenticated, reject it
  //
  if ( c3n == aut_o ) {
    u3_hreq* req_u = _http_req_prepare(rec_u, _http_req_new);
    req_u->sat_e = u3_rsat_plan;
    _http_start_respond(req_u, 403, u3_nul, u3_nul, c3y);
  }
  //  if it is authenticated, send slogstream/sse headers
  //
  else {
    u3_hreq* req_u = _http_req_prepare(rec_u, _http_seq_new);
    u3_noun  hed   = u3nl(u3nc(u3i_string("Content-Type"),
                               u3i_string("text/event-stream")),
                          u3nc(u3i_string("Cache-Control"),
                               u3i_string("no-cache")),
                          u3nc(u3i_string("Connection"),
                               u3i_string("keep-alive")));

    _http_start_respond(req_u, 200, hed, u3_nul, c3n);

    //TODO  auth token may expire at some point. if we want to close the
    //      slogstream when that happens, we need to store the token that
    //      was used alongside it...
  }

  return 0;
}

static void
_http_blob_send_json(h2o_req_t* rec_u, const c3_y rot_y[32], c3_d len_d)
{
  c3_c hex_c[65], body_c[160];
  u3_blob_hex(rot_y, hex_c);
  c3_i bod_i = snprintf(body_c, sizeof(body_c),
                        "{\"root\":\"%s\",\"len\":%" PRIu64 "}\n",
                        hex_c, len_d);
  if ( (bod_i < 0) || ((size_t)bod_i >= sizeof(body_c)) ) {
    h2o_send_error_500(rec_u, "Internal Server Error",
                       "response format error", 0);
    return;
  }
  rec_u->res.status         = 200;
  rec_u->res.reason         = "OK";
  rec_u->res.content_length = (size_t)bod_i;
  h2o_add_header(&rec_u->pool, &rec_u->res.headers,
                 H2O_TOKEN_CONTENT_TYPE, NULL,
                 H2O_STRLIT("application/json"));
  h2o_send_inline(rec_u, body_c, (size_t)bod_i);
}

static c3_i
_http_blob_sink_data(void* ctx_v, const void* buf_v, size_t len_i)
{
  //  ponytail: hashes and writes upload chunks on the libuv loop thread.
  //  move writes to a worker queue if large uploads stall other requests.
  //
  return (c3y == u3_blob_wtr_write((u3_blob_wtr*)ctx_v, (const c3_y*)buf_v, len_i))
         ? 0 : -1;
}

static void
_http_blob_sink_abort(void* ctx_v)
{
  u3_blob_wtr_abort((u3_blob_wtr*)ctx_v);
}

static c3_o
_http_is_blob_upload_path(h2o_iovec_t p)
{
  if ( (p.len < 9) || (0 != memcmp(p.base, "/~_~/blob", 9)) ) return c3n;
  if ( (p.len == 9) || (p.base[9] == '?') ) return c3y;
  if ( (p.len == 10) && (p.base[9] == '/') ) return c3y;
  return c3n;
}

/* _http_blob_body_start(): attach streaming body sink for auth PUT /~_~/blob.
*/
static c3_i
_http_blob_body_start(h2o_req_t* rec_u, h2o_body_sink_t* sink_u)
{
  size_t      q_i   = 0;
  size_t*     idx_p = NULL;
  h2o_iovec_t nor_u = h2o_url_normalize_path(&rec_u->pool,
                                             rec_u->input.path.base,
                                             rec_u->input.path.len,
                                             &q_i, &idx_p);

  if ( (nor_u.len < 9) ||
       (0 != memcmp(nor_u.base, "/~_~/blob", 9)) ||
       ((nor_u.len > 9) && (nor_u.base[9] != '/')) )
  {
    return 0;
  }

  //  reject every unauthenticated body-carrying request before h2o buffers it
  //
  u3_httd* htd_u = (u3_httd*)rec_u->conn->ctx->globalconf->on_req_body_ctx;
  if ( !htd_u || (c3n == _http_req_is_auth(&htd_u->fig_u, rec_u)) ) {
    return -403;
  }

  //  allow authenticated POST on /~_~/blob/{grant,pull} with a tight
  //  pre-buffering body limit enforced by h2o. reject any other POST
  //  under /~_~/blob before buffering.
  //
  if ( h2o_memis(rec_u->input.method.base, rec_u->input.method.len,
                 H2O_STRLIT("POST")) )
  {
    if ( c3y == u3_bwire_http_is_post_path(nor_u) ) {
      sink_u->max_entity_size = U3_BWIRE_HTTP_MAX_BODY;
      return 0;
    }
    return -405;
  }

  //  reject body-carrying GET/HEAD/DELETE and other non-PUT methods
  //  before buffering.
  //
  if ( h2o_memis(rec_u->input.method.base, rec_u->input.method.len, H2O_STRLIT("GET")) ||
       h2o_memis(rec_u->input.method.base, rec_u->input.method.len, H2O_STRLIT("HEAD")) ||
       h2o_memis(rec_u->input.method.base, rec_u->input.method.len, H2O_STRLIT("DELETE")) )
  {
    return -400;
  }
  if ( !h2o_memis(rec_u->input.method.base, rec_u->input.method.len, H2O_STRLIT("PUT")) ) {
    return -405;
  }
  if ( (c3n == _http_is_blob_upload_path(rec_u->input.path)) ||
       (c3n == _http_is_blob_upload_path(nor_u)) )
  {
    return -400;
  }
  u3_blob* lob_u = htd_u->car_u.pir_u ? htd_u->car_u.pir_u->lob_u : NULL;
  if ( !lob_u ) {
    return -500;
  }

  u3_blob_wtr* wtr_u = u3_blob_wtr_open(lob_u);
  if ( !wtr_u ) {
    return -500;
  }
  sink_u->ctx      = wtr_u;
  sink_u->on_data  = _http_blob_sink_data;
  sink_u->on_abort = _http_blob_sink_abort;
  return 1;
}

typedef struct _u3_bput_state u3_bput_state;
typedef struct _u3_bput_guard {
  u3_bput_state* sta_u;
} u3_bput_guard;

struct _u3_bput_state {
  h2o_req_t*     rec_u;
  u3_bput_guard* grd_u;
  u3_blob_wtr*   wtr_u;
  c3_y           rot_y[32];
  c3_d           len_d;
  c3_o           ok_o;
  c3_o           dead_o;
  uv_work_t      wrk_u;
};

static void
_http_bput_guard_dispose(void* ptr_v)
{
  u3_bput_guard* grd_u = (u3_bput_guard*)ptr_v;
  if ( grd_u->sta_u ) {
    grd_u->sta_u->dead_o = c3y;
    grd_u->sta_u->rec_u  = NULL;
    grd_u->sta_u->grd_u  = NULL;
    grd_u->sta_u         = NULL;
  }
}

static void
_http_bput_work_cb(uv_work_t* wrk_u)
{
  u3_bput_state* sta_u = (u3_bput_state*)wrk_u->data;
  sta_u->ok_o  = u3_blob_wtr_done(sta_u->wtr_u, sta_u->rot_y, &sta_u->len_d);
  sta_u->wtr_u = NULL;
}

static void
_http_bput_after_cb(uv_work_t* wrk_u, c3_i sas_i)
{
  u3_bput_state* sta_u = (u3_bput_state*)wrk_u->data;
  if ( c3y == sta_u->dead_o ) {
    c3_free(sta_u);
    return;
  }
  if ( sta_u->grd_u ) {
    sta_u->grd_u->sta_u = NULL;
  }
  h2o_req_t* rec_u = sta_u->rec_u;
  c3_y       rot_y[32];
  c3_d       len_d = sta_u->len_d;
  c3_o       ok_o  = ((0 == sas_i) && (c3y == sta_u->ok_o)) ? c3y : c3n;
  memcpy(rot_y, sta_u->rot_y, 32);
  c3_free(sta_u);

  if ( c3n == ok_o ) {
    h2o_send_error_500(rec_u, "Internal Server Error", "blob commit failed", 0);
    return;
  }
  _http_blob_send_json(rec_u, rot_y, len_d);
}

typedef struct _u3_bdel_state u3_bdel_state;
typedef struct _u3_bdel_guard {
  u3_bdel_state* sta_u;
} u3_bdel_guard;

struct _u3_bdel_state {
  h2o_req_t*     rec_u;
  u3_bdel_guard* grd_u;
  u3_blob*       lob_u;
  c3_y           rot_y[32];
  u3_blob_del_e  del_e;
  c3_o           dead_o;
  uv_work_t      wrk_u;
};

static void
_http_bdel_guard_dispose(void* ptr_v)
{
  u3_bdel_guard* grd_u = (u3_bdel_guard*)ptr_v;
  if ( grd_u->sta_u ) {
    grd_u->sta_u->dead_o = c3y;
    grd_u->sta_u->rec_u  = NULL;
    grd_u->sta_u->grd_u  = NULL;
    grd_u->sta_u         = NULL;
  }
}

static void
_http_bdel_work_cb(uv_work_t* wrk_u)
{
  u3_bdel_state* sta_u = (u3_bdel_state*)wrk_u->data;
  sta_u->del_e = u3_blob_delete(sta_u->lob_u, sta_u->rot_y);
}

static void
_http_bdel_after_cb(uv_work_t* wrk_u, int sas_i)
{
  u3_bdel_state* sta_u = (u3_bdel_state*)wrk_u->data;
  if ( sta_u->grd_u ) {
    sta_u->grd_u->sta_u = NULL;
    sta_u->grd_u        = NULL;
  }
  u3_blob_close(sta_u->lob_u);

  if ( (c3y == sta_u->dead_o) || !sta_u->rec_u ) {
    c3_free(sta_u);
    return;
  }

  h2o_req_t*    rec_u = sta_u->rec_u;
  u3_blob_del_e del_e = (0 == sas_i) ? sta_u->del_e : U3_BLOB_DEL_IO;
  c3_free(sta_u);

  if ( U3_BLOB_DEL_PINNED == del_e ) {
    h2o_send_error_generic(rec_u, 409, "Conflict",
                           "blob pinned by event log", 0);
    return;
  }
  if ( U3_BLOB_DEL_NOT_FOUND == del_e ) {
    h2o_send_error_404(rec_u, "Not Found", "blob not found", 0);
    return;
  }
  if ( U3_BLOB_DEL_OK != del_e ) {
    h2o_send_error_500(rec_u, "Internal Server Error",
                       "blob delete failed", 0);
    return;
  }
  static const c3_c ok_c[] = "{\"deleted\":true}\n";
  rec_u->res.status         = 200;
  rec_u->res.reason         = "OK";
  rec_u->res.content_length = sizeof(ok_c) - 1u;
  h2o_add_header(&rec_u->pool, &rec_u->res.headers,
                 H2O_TOKEN_CONTENT_TYPE, NULL, H2O_STRLIT("application/json"));
  h2o_send_inline(rec_u, ok_c, sizeof(ok_c) - 1u);
}

/* _http_blob_accept(): handle incoming streaming blob requests on /~_~/blob.
*/
static c3_i
_http_blob_accept(h2o_handler_t* han_u, h2o_req_t* rec_u)
{
  (void)han_u;
  u3_hcon* hon_u = _http_rec_sock(rec_u);
  u3_httd* htd_u = hon_u->htp_u->htd_u;
  u3_pier* pir_u = htd_u->car_u.pir_u;
  u3_blob* lob_u = pir_u ? pir_u->lob_u : NULL;

  if ( c3n == _http_req_is_auth(&htd_u->fig_u, rec_u) ) {
    h2o_send_error_403(rec_u, "Forbidden", "unauthorized", 0);
    return 0;
  }
  if ( !lob_u ) {
    h2o_send_error_500(rec_u, "Internal Server Error", "blob store unavailable", 0);
    return 0;
  }

  if ( c3y == u3_bwire_http_accept(pir_u, rec_u) ) {
    return 0;
  }

  if ( h2o_memis(rec_u->method.base, rec_u->method.len, H2O_STRLIT("PUT")) ) {
    if ( (c3n == _http_is_blob_upload_path(rec_u->input.path)) ||
         (c3n == _http_is_blob_upload_path(rec_u->path_normalized)) )
    {
      if ( rec_u->body_sink.ctx != NULL ) {
        u3_blob_wtr_abort((u3_blob_wtr*)rec_u->body_sink.ctx);
        rec_u->body_sink.ctx      = NULL;
        rec_u->body_sink.on_data  = NULL;
        rec_u->body_sink.on_abort = NULL;
      }
      h2o_send_error_400(rec_u, "Bad Request", "expected PUT /~_~/blob", 0);
      return 0;
    }
    if ( rec_u->body_sink.ctx != NULL ) {
      u3_blob_wtr* wtr_u = (u3_blob_wtr*)rec_u->body_sink.ctx;
      rec_u->body_sink.ctx      = NULL;
      rec_u->body_sink.on_data  = NULL;
      rec_u->body_sink.on_abort = NULL;

      u3_bput_guard* grd_u = h2o_mem_alloc_shared(&rec_u->pool, sizeof(*grd_u),
                                                  _http_bput_guard_dispose);
      u3_bput_state* sta_u = c3_calloc(sizeof(*sta_u));
      grd_u->sta_u      = sta_u;
      sta_u->rec_u      = rec_u;
      sta_u->grd_u      = grd_u;
      sta_u->wtr_u      = wtr_u;
      sta_u->dead_o     = c3n;
      sta_u->ok_o       = c3n;
      sta_u->wrk_u.data = sta_u;

      if ( 0 != uv_queue_work(u3L, &sta_u->wrk_u, _http_bput_work_cb, _http_bput_after_cb) ) {
        grd_u->sta_u = NULL;
        u3_blob_wtr_abort(wtr_u);
        c3_free(sta_u);
        h2o_send_error_500(rec_u, "Internal Server Error", "worker queue failed", 0);
      }
      return 0;
    }

    //  ponytail: empty or unstreamed PUT syncs inline on the loop thread.
    //
    c3_y rot_y[32];
    if ( c3n == u3_blob_put_bytes(lob_u, (const c3_y*)rec_u->entity.base,
                                  rec_u->entity.len, rot_y) )
    {
      h2o_send_error_500(rec_u, "Internal Server Error", "blob store failed", 0);
      return 0;
    }
    _http_blob_send_json(rec_u, rot_y, (c3_d)rec_u->entity.len);
    return 0;
  }

  if ( h2o_memis(rec_u->method.base, rec_u->method.len, H2O_STRLIT("GET")) ||
       h2o_memis(rec_u->method.base, rec_u->method.len, H2O_STRLIT("HEAD")) )
  {
    h2o_iovec_t pn = rec_u->path_normalized;
    if ( (pn.len != 10 + 64) || (0 != memcmp(pn.base, "/~_~/blob/", 10)) ) {
      h2o_send_error_400(rec_u, "Bad Request", "expected /~_~/blob/<64-hex-blake3>", 0);
      return 0;
    }
    c3_c hex_c[65];
    memcpy(hex_c, pn.base + 10, 64);
    hex_c[64] = '\0';
    c3_y rot_y[32];
    if ( c3n == u3_blob_unhex(hex_c, rot_y) ) {
      h2o_send_error_400(rec_u, "Bad Request", "invalid blake3 hex root", 0);
      return 0;
    }
    _http_blob_lookup_start(rec_u, lob_u, rot_y, c3n, 0,
                            "application/octet-stream", NULL, c3y);
    return 0;
  }

  if ( h2o_memis(rec_u->method.base, rec_u->method.len, H2O_STRLIT("DELETE")) ) {
    ssize_t sfs_i = h2o_find_header_by_str(&rec_u->headers,
                                           H2O_STRLIT("sec-fetch-site"), -1);
    if ( (sfs_i != -1) &&
         h2o_lcstris(rec_u->headers.entries[sfs_i].value.base,
                     rec_u->headers.entries[sfs_i].value.len,
                     H2O_STRLIT("cross-site")) )
    {
      h2o_send_error_403(rec_u, "Forbidden", "cross-site request blocked", 0);
      return 0;
    }
    h2o_iovec_t pn = rec_u->path_normalized;
    if ( (pn.len != 10 + 64) || (0 != memcmp(pn.base, "/~_~/blob/", 10)) ) {
      h2o_send_error_400(rec_u, "Bad Request",
                         "expected DELETE /~_~/blob/<64-hex-blake3>", 0);
      return 0;
    }
    c3_c hex_c[65];
    memcpy(hex_c, pn.base + 10, 64);
    hex_c[64] = '\0';
    c3_y rot_y[32];
    if ( c3n == u3_blob_unhex(hex_c, rot_y) ) {
      h2o_send_error_400(rec_u, "Bad Request", "invalid blake3 hex root", 0);
      return 0;
    }

    u3_bdel_guard* grd_u = h2o_mem_alloc_shared(&rec_u->pool, sizeof(*grd_u),
                                                _http_bdel_guard_dispose);
    u3_bdel_state* sta_u = c3_calloc(sizeof(*sta_u));
    u3_blob_ref(lob_u);
    grd_u->sta_u      = sta_u;
    sta_u->rec_u      = rec_u;
    sta_u->grd_u      = grd_u;
    sta_u->lob_u      = lob_u;
    memcpy(sta_u->rot_y, rot_y, 32);
    sta_u->del_e      = U3_BLOB_DEL_IO;
    sta_u->dead_o     = c3n;
    sta_u->wrk_u.data = sta_u;

    if ( 0 != uv_queue_work(u3L, &sta_u->wrk_u, _http_bdel_work_cb,
                            _http_bdel_after_cb) )
    {
      grd_u->sta_u = NULL;
      u3_blob_close(lob_u);
      c3_free(sta_u);
      h2o_send_error_500(rec_u, "Internal Server Error",
                         "worker queue failed", 0);
    }
    return 0;
  }

  h2o_send_error_generic(rec_u, 405, "Method Not Allowed", "method not allowed", 0);
  return 0;
}

/* _http_sat_accept(): handle incoming http request on status endpoint
*/
static c3_i
_http_sat_accept(h2o_handler_t* han_u, h2o_req_t* rec_u)
{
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
  u3_weak req = _http_rec_to_httq(rec_u);

  if ( u3_none == req ) {
    if ( (u3C.wag_h & u3o_verbose) ) {
      u3l_log("strange %.*s request", (c3_i)rec_u->method.len,
              rec_u->method.base);
    }
    c3_c* msg_c = "bad request";
    h2o_send_error_generic(rec_u, 400, msg_c, msg_c, 0);
  }
  else {
    u3_hreq* req_u = _http_req_prepare(rec_u, _http_req_new);
    if ( c3n == _http_req_cache(req_u) ) {
      _http_req_dispatch(req_u, req);
    }
  }

  //  can be u3_none
  //
  u3z(req);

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

  uv_close((uv_handle_t*)&htp_u->wax_u, _http_serv_close_cb);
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
_http_serv_init_h2o(u3_httd* htd_u, SSL_CTX* tls_u, c3_o log, c3_o red)
{
  u3_h2o_serv* h2o_u = c3_calloc(sizeof(*h2o_u));

  h2o_config_init(&h2o_u->fig_u);
  h2o_u->fig_u.server_name = h2o_iovec_init(
                               H2O_STRLIT("urbit/vere-" URBIT_VERSION));

  //  set maximum request size to 512 MiB
  //
  h2o_u->fig_u.max_request_entity_size = 512 * 1024 * 1024;
  h2o_u->fig_u.on_req_body_start = _http_blob_body_start;
  h2o_u->fig_u.on_req_body_ctx   = htd_u;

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

    //  streaming content-addressed blob endpoint
    //
    pac_u = h2o_config_register_path(h2o_u->hos_u, "/~_~/blob", 0);
    han_u = h2o_create_handler(pac_u, sizeof(*han_u));
    han_u->on_req = _http_blob_accept;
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

/* _http_init_tls: initialize OpenSSL context
*/
static SSL_CTX*
_http_init_tls(uv_buf_t key_u, uv_buf_t cer_u)
{
  // XX require 1.1.0 and use TLS_server_method()
  SSL_CTX* tls_u = SSL_CTX_new(SSLv23_server_method());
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

  u3_assert( 0 != for_u );

  // if the SSL_CTX existed, it'll be freed with the servers
  htd_u->tls_u = 0;

  //  HTTPS server.
  if ( (0 != for_u->key_u.base) && (0 != for_u->cer_u.base) ) {
    htd_u->tls_u = _http_init_tls(for_u->key_u, for_u->cer_u);

    // Note: if tls_u is used for additional servers,
    // its reference count must be incremented with SSL_CTX_up_ref

    if ( 0 != htd_u->tls_u ) {
      if ( 0 == pir_u->pes_s ) {
        por_s = ( c3y == for_u->pro ) ? 8443 : 443;
        dis = c3n;
      }
      else {
        por_s = pir_u->pes_s;
        dis = c3y;
      }
      htp_u = _http_serv_new(htd_u, por_s, dis, c3y, c3n);
      htp_u->h2o_u = _http_serv_init_h2o(htd_u, htd_u->tls_u, for_u->log, for_u->red);

      _http_serv_start(htp_u);
      sec = u3nc(u3_nul, htp_u->por_s);
    }
  }

  //  HTTP server.
  {
    if ( 0 == pir_u->per_s ) {
      por_s = ( c3y == for_u->pro ) ? 8080 : 80;
      dis = c3n;
    }
    else {
      por_s = pir_u->per_s;
      dis = c3y;
    }
    htp_u = _http_serv_new(htd_u, por_s, dis, c3n, c3n);
    htp_u->h2o_u = _http_serv_init_h2o(htd_u, 0, for_u->log, for_u->red);

    _http_serv_start(htp_u);
    non = htp_u->por_s;
  }

  //  Loopback server.
  {
    por_s = 12321;
    htp_u = _http_serv_new(htd_u, por_s, c3n, c3n, c3y);
    htp_u->h2o_u = _http_serv_init_h2o(htd_u, 0, for_u->log, for_u->red);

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
  _http_form_free(htd_u);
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

  if ( 0 != for_u->key_u.base ) {
    c3_free(for_u->key_u.base);
  }

  if ( 0 != for_u->cer_u.base ) {
    c3_free(for_u->cer_u.base);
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
  htd_u->fig_u.ses = u3_nul;
  c3_free(htd_u->fig_u.key_c);
}

/* u3_http_ef_form(): apply configuration, restart servers.
*/
void
u3_http_ef_form(u3_httd* htd_u, u3_noun fig)
{
  u3_noun sec, pro, log, red;

  if ( (c3n == u3r_qual(fig, &sec, &pro, &log, &red) ) ||
       // confirm sec is a valid (unit ^)
       !( u3_nul == sec || ( c3y == u3du(sec) &&
                             c3y == u3du(u3t(sec)) &&
                             u3_nul == u3h(sec) ) ) ||
       // confirm valid flags ("loobeans")
       !( c3y == pro || c3n == pro ) ||
       !( c3y == log || c3n == log ) ||
       !( c3y == red || c3n == red ) ) {
    u3l_log("http: form: invalid card");
    u3z(fig);
    return;
  }

  u3_form* for_u = c3_malloc(sizeof(*for_u));
  for_u->pro = (c3_o)pro;
  for_u->log = (c3_o)log;
  for_u->red = (c3_o)red;

  if ( u3_nul != sec ) {
    u3_noun key = u3h(u3t(sec));
    u3_noun cer = u3t(u3t(sec));

    for_u->key_u = _http_wain_to_buf(u3k(key));
    for_u->cer_u = _http_wain_to_buf(u3k(cer));
  }
  else {
    for_u->key_u = uv_buf_init(0, 0);
    for_u->cer_u = uv_buf_init(0, 0);
  }

  u3z(fig);
  _http_form_free(htd_u);

  htd_u->fig_u.for_u = for_u;

  _http_serv_restart(htd_u);

  htd_u->car_u.liv_o = c3y;
}

/* u3_http_ef_form(): store set of auth tokens
*/
void
u3_http_ef_auth(u3_httd* htd_u, u3_noun fig)
{
  u3z(htd_u->fig_u.ses);
  htd_u->fig_u.ses = fig;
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

static u3m_quac**
_http_io_mark(u3_auto* car_u, c3_w *out_w)
{
  u3m_quac** all_u = c3_malloc(5 * sizeof(*all_u));
  u3_httd*   htd_u = (u3_httd*)car_u;

  all_u[0] = c3_malloc(sizeof(**all_u));
  all_u[0]->nam_c = strdup("session tokens");
  all_u[0]->siz_w = 4 * u3a_mark_noun(htd_u->fig_u.ses);
  all_u[0]->qua_u = 0;


  all_u[1] = c3_malloc(sizeof(**all_u));
  all_u[1]->nam_c = strdup("url->scry cache");
  all_u[1]->siz_w = 4 * u3h_mark_tot(htd_u->sax_p);
  all_u[1]->qua_u = 0;

  all_u[2] = c3_malloc(sizeof(**all_u));
  all_u[2]->nam_c = strdup("scry->noun cache");
  all_u[2]->siz_w = 4 * u3h_mark_tot(htd_u->nax_p);
  all_u[2]->qua_u = 0;

  all_u[3] = c3_malloc(sizeof(**all_u));
  all_u[3]->nam_c = strdup("scries in flight");
  all_u[3]->siz_w = 0;
  all_u[3]->qua_u = 0;

  for ( u3_preq* peq_u = htd_u->peq_u; peq_u; peq_u = peq_u->nex_u ) {
    all_u[3]->siz_w += 4 * u3a_mark_noun(peq_u->pax);
  }

  all_u[4] = 0;

  *out_w = all_u[0]->siz_w + all_u[1]->siz_w + all_u[2]->siz_w
         + all_u[3]->siz_w;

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
    u3_noun key = u3dt("cat", 3,
      u3i_string("urbauth-"),
      u3dc("scot", 'p', u3i_chubs(2, pir_u->who_d)));
    htd_u->fig_u.ses = u3_nul;
    htd_u->fig_u.key_c = u3r_string(key);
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
