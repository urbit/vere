/// @file

#include "vere.h"

#include "h2o.h"
#include "noun.h"
#include "openssl/ssl.h"

/* u3_csat: client connection state.
*/
  typedef enum {
    u3_csat_init = 0,                   //  initialized
    u3_csat_addr = 1,                   //  address resolution begun
    u3_csat_quit = 2,                   //  cancellation requested
    u3_csat_conn = 3,                   //  sync connect phase
    u3_csat_ripe = 4                    //  passed to libh2o
  } u3_csat;

//  Bound the number of kernel events and the size of progress reports.
//  Larger replies still finish normally with the remaining tail.
//
#define CTTP_STREAM_CARDS 64
#define CTTP_STREAM_BYTES (512 * 1024)

/* u3_cres: response to http client.
*/
  typedef struct _u3_cres {
    c3_w             sas_w;             //  status code
    u3_noun          hed;               //  headers
    u3_hbod*         bod_u;             //  exit of body queue
    u3_hbod*         dob_u;             //  entry of body queue
    uv_timer_t*      bat_u;             //  pending SSE progress
    c3_d             lst_d;             //  monotonic ms of last progress
    c3_w             cnt_w;             //  progress cards emitted
    c3_t             snf_t;             //  check a missing SSE media type
    c3_d             tot_d;             //  cumulative response length
  } u3_cres;

/* u3_creq: outgoing http request.
*/
  typedef struct _u3_creq {             //  client request
    c3_w               num_l;           //  request number
    h2o_http1client_t* cli_u;           //  h2o client
    u3_csat            sat_e;           //  connection state
    c3_o               sec;             //  yes == https
    c3_w               ipf_w;           //  IP
    c3_c*              ipf_c;           //  IP (string)
    c3_c*              hot_c;           //  host
    c3_s               por_s;           //  port
    c3_c*              por_c;           //  port (string)
    c3_c*              met_c;           //  method
    c3_c*              url_c;           //  url
    u3_hhed*           hed_u;           //  headers
    u3_hbod*           bod_u;           //  body
    u3_hbod*           rub_u;           //  exit of send queue
    u3_hbod*           bur_u;           //  entry of send queue
    h2o_iovec_t*       vec_u;           //  send-buffer array
    u3_cres*           res_u;           //  nascent response
    struct _u3_creq*   nex_u;           //  next in list
    struct _u3_creq*   pre_u;           //  previous in list
    struct _u3_cttp*   ctp_u;           //  cttp backpointer
  } u3_creq;

/* u3_cttp: http client.
*/
  typedef struct _u3_cttp {
    u3_auto          car_u;             //  driver
    c3_h             sev_l;             //  instance number
    u3_creq*         ceq_u;             //  request list
    uv_async_t       nop_u;             //  unused handle (async close)
    h2o_timeout_t    tim_u;             //  request timeout
    h2o_http1client_ctx_t               //
                     ctx_u;             //  h2o client ctx
    void*            tls_u;             //  client SSL_CTX*
    c3_c*            sse_c;             //  opt-in HTTPS event-stream host
  } u3_cttp;

// XX deduplicate with _http_vec_to_atom
/* _cttp_vec_to_atom(): convert h2o_iovec_t to atom (cord)
*/
static u3_noun
_cttp_vec_to_atom(h2o_iovec_t vec_u)
{
  return u3i_bytes(vec_u.len, (const c3_y*)vec_u.base);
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

/* _cttp_bod_new(): create a data buffer
*/
static u3_hbod*
_cttp_bod_new(c3_w len_w, c3_c* hun_c)
{
  u3_hbod* bod_u = c3_malloc(1 + len_w + sizeof(*bod_u));
  bod_u->hun_y[len_w] = 0;
  bod_u->len_w = len_w;
  memcpy(bod_u->hun_y, (const c3_y*)hun_c, len_w);

  bod_u->nex_u = 0;
  return bod_u;
}

/* _cttp_bod_from_hed(): create a data buffer from a header
*/
static u3_hbod*
_cttp_bod_from_hed(u3_hhed* hed_u)
{
  c3_w len_w     = hed_u->nam_w + 2 + hed_u->val_w + 2;
  u3_hbod* bod_u = c3_malloc(1 + len_w + sizeof(*bod_u));
  bod_u->hun_y[len_w] = 0;

  memcpy(bod_u->hun_y, hed_u->nam_c, hed_u->nam_w);
  memcpy(bod_u->hun_y + hed_u->nam_w, ": ", 2);
  memcpy(bod_u->hun_y + hed_u->nam_w + 2, hed_u->val_c, hed_u->val_w);
  memcpy(bod_u->hun_y + hed_u->nam_w + 2 + hed_u->val_w, "\r\n", 2);

  bod_u->len_w = len_w;
  bod_u->nex_u = 0;

  return bod_u;
}

/* _cttp_bods_to_octs: translate body buffer into octet-stream noun.
*/
static u3_noun
_cttp_bods_to_octs(u3_hbod* bod_u)
{
  c3_w    len_w;
  c3_y*   buf_y;
  u3_noun cos;

  {
    u3_hbod* bid_u = bod_u;

    //  sum in 64 bits and reject totals past the 2 GB cat limit; a 32-bit
    //  len_w would wrap and undersize the malloc below
    //
    c3_d tot_d = 0;
    while ( bid_u ) {
      tot_d += bid_u->len_w;
      bid_u = bid_u->nex_u;
    }
    if ( tot_d > 0x7fffffffULL ) {
      return u3m_bail(c3__fail);
    }
    len_w = (c3_w)tot_d;
  }
  buf_y = c3_malloc(1 + len_w);
  buf_y[len_w] = 0;

  {
    c3_y* ptr_y = buf_y;

    while ( bod_u ) {
      memcpy(ptr_y, bod_u->hun_y, bod_u->len_w);
      ptr_y += bod_u->len_w;
      bod_u = bod_u->nex_u;
    }
  }
  cos = u3i_bytes(len_w, buf_y);
  c3_free(buf_y);
  return u3nc(len_w, cos);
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

  if ( 0 == len_w ) {
    *tot_w = len_w;
    return 0;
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

// XX deduplicate with _http_heds_free
/* _cttp_heds_free(): free header linked list
*/
static void
_cttp_heds_free(u3_hhed* hed_u)
{
  while ( hed_u ) {
    u3_hhed* nex_u = hed_u->nex_u;

    c3_free(hed_u->nam_c);
    c3_free(hed_u->val_c);
    c3_free(hed_u);
    hed_u = nex_u;
  }
}

// XX deduplicate with _http_hed_new
/* _cttp_hed_new(): create u3_hhed from nam/val cords
*/
static u3_hhed*
_cttp_hed_new(u3_atom nam, u3_atom val)
{
  c3_w     nam_w = u3r_met(3, nam);  //
  c3_w     val_w = u3r_met(3, val);  //  XX: potential truncations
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

// XX deduplicate with _http_heds_from_noun
/* _cttp_heds_from_noun(): convert (list (pair @t @t)) to u3_hhed
*/
static u3_hhed*
_cttp_heds_from_noun(u3_noun hed)
{
  u3_noun deh = hed;
  u3_noun i_hed;

  u3_hhed* hed_u = 0;

  while ( u3_nul != hed ) {
    i_hed = u3h(hed);
    u3_hhed* nex_u = _cttp_hed_new(u3h(i_hed), u3t(i_hed));
    nex_u->nex_u = hed_u;

    hed_u = nex_u;
    hed = u3t(hed);
  }

  u3z(deh);
  return hed_u;
}

// XX deduplicate with _http_heds_to_noun
/* _cttp_heds_to_noun(): convert h2o_header_t to (list (pair @t @t))
*/
static u3_noun
_cttp_heds_to_noun(h2o_header_t* hed_u, c3_d hed_d)
{
  u3_noun hed = u3_nul;
  c3_d dex_d  = hed_d;

  h2o_header_t deh_u;

  while ( 0 < dex_d ) {
    deh_u = hed_u[--dex_d];
    hed = u3nc(u3nc(_cttp_vec_to_atom(*deh_u.name),
                    _cttp_vec_to_atom(deh_u.value)), hed);
  }

  return hed;
}

static void
_cttp_batch_close(uv_handle_t* han_u)
{
  c3_free(han_u);
}

/* _cttp_cres_free(): free a u3_cres.
*/
static void
_cttp_cres_free(u3_cres* res_u)
{
  if ( res_u->bat_u ) {
    uv_close((uv_handle_t*)res_u->bat_u, _cttp_batch_close);
  }
  u3z(res_u->hed);
  _cttp_bods_free(res_u->bod_u);
  c3_free(res_u);
}

/* _cttp_cres_new(): create a response
*/
static void
_cttp_cres_new(u3_creq* ceq_u, c3_w sas_w)
{
  ceq_u->res_u = c3_calloc(sizeof(*ceq_u->res_u));
  ceq_u->res_u->sas_w = sas_w;
}

/* _cttp_cres_fire_body(): attach response body buffer
*/
static void
_cttp_cres_fire_body(u3_cres* res_u, u3_hbod* bod_u)
{
  u3_assert(!bod_u->nex_u);

  if ( !(res_u->bod_u) ) {
    res_u->bod_u = res_u->dob_u = bod_u;
  }
  else {
    res_u->dob_u->nex_u = bod_u;
    res_u->dob_u = bod_u;
  }
}

/* _cttp_mcut_pork(): measure/cut path/extension.
*/
static c3_w
_cttp_mcut_pork(c3_c* buf_c, c3_w len_w, u3_noun pok)
{
  u3_noun h_pok = u3h(pok);
  u3_noun t_pok = u3t(pok);

  len_w = u3_mcut_path(buf_c, len_w, '/', u3k(t_pok));
  if ( u3_nul != h_pok ) {
    len_w = u3_mcut_char(buf_c, len_w, '.');
    len_w = u3_mcut_cord(buf_c, len_w, u3k(u3t(h_pok)));
  }
  u3z(pok);
  return len_w;
}

/* _cttp_mcut_quay(): measure/cut query.
*/
static c3_w
_cttp_mcut_quay(c3_c* buf_c, c3_w len_w, u3_noun quy)
{
  u3_noun yuq = quy;
  c3_o  fir_o = c3y;

  while ( u3_nul != quy ) {
    if ( c3y == fir_o ) {
      len_w = u3_mcut_char(buf_c, len_w, '?');
      fir_o = c3n;
    }
    else {
      len_w = u3_mcut_char(buf_c, len_w, '&');
    }

    {
      u3_noun i_quy, t_quy;
      u3_noun pi_quy, qi_quy;
      u3x_cell(quy, &i_quy, &t_quy);
      u3x_cell(i_quy, &pi_quy, &qi_quy);

      len_w = u3_mcut_cord(buf_c, len_w, u3k(pi_quy));
      len_w = u3_mcut_char(buf_c, len_w, '=');
      len_w = u3_mcut_cord(buf_c, len_w, u3k(qi_quy));

      quy = t_quy;
    }
  }

  u3z(yuq);
  return len_w;
}

/* _cttp_mcut_url(): measure/cut purl, producing relative URL.
*/
static c3_w
_cttp_mcut_url(c3_c* buf_c, c3_w len_w, u3_noun pul)
{
  u3_noun q_pul = u3h(u3t(pul));
  u3_noun r_pul = u3t(u3t(pul));

  len_w = u3_mcut_char(buf_c, len_w, '/');
  len_w = _cttp_mcut_pork(buf_c, len_w, u3k(q_pul));

  if ( u3_nul != r_pul ) {
    len_w = _cttp_mcut_quay(buf_c, len_w, u3k(r_pul));
  }
  u3z(pul);
  return len_w;
}

/* _cttp_creq_port(): stringify port
*/
static c3_c*
_cttp_creq_port(c3_s por_s)
{
  c3_c* por_c = c3_malloc(8);
  snprintf(por_c, 7, "%d", 0xffff & por_s);
  return por_c;
}

/* _cttp_creq_url(): construct url from noun.
*/
static c3_c*
_cttp_creq_url(u3_noun pul)
{
  c3_w  len_w = _cttp_mcut_url(0, 0, u3k(pul));
  c3_c* url_c = c3_malloc(1 + len_w);

  _cttp_mcut_url(url_c, 0, pul);
  url_c[len_w] = 0;

  return url_c;
}

/* _cttp_creq_host(): construct host from noun.
*/
static c3_c*
_cttp_creq_host(u3_noun hot)
{
  c3_w  len_w = u3_mcut_host(0, 0, u3k(hot));
  c3_c* hot_c = c3_malloc(1 + len_w);

  u3_mcut_host(hot_c, 0, hot);
  hot_c[len_w] = 0;

  return hot_c;
}

/* _cttp_creq_ip(): stringify ip
*/
static c3_c*
_cttp_creq_ip(c3_w ipf_w)
{
  c3_c* ipf_c = c3_malloc(17);
  snprintf(ipf_c, 16, "%"PRIc3_w".%"PRIc3_w".%"PRIc3_w".%"PRIc3_w,
                                     (ipf_w >> 24),
                                     ((ipf_w >> 16) & 255),
                                     ((ipf_w >> 8) & 255),
                                     (ipf_w & 255));
  return ipf_c;
}

/* _cttp_creq_find(): find a request by number in the client
*/
static u3_creq*
_cttp_creq_find(u3_cttp* ctp_u, c3_w num_l)
{
  u3_creq* ceq_u = ctp_u->ceq_u;

  //  XX glories of linear search
  //
  while ( ceq_u ) {
    if ( num_l == ceq_u->num_l ) {
      return ceq_u;
    }
    ceq_u = ceq_u->nex_u;
  }
  return 0;
}

/* _cttp_creq_link(): link request to client
*/
static void
_cttp_creq_link(u3_cttp* ctp_u, u3_creq* ceq_u)
{
  ceq_u->nex_u = ctp_u->ceq_u;

  if ( 0 != ceq_u->nex_u ) {
    ceq_u->nex_u->pre_u = ceq_u;
  }

  ceq_u->ctp_u = ctp_u;
  ctp_u->ceq_u = ceq_u;
}

/* _cttp_creq_unlink(): unlink request from client
*/
static void
_cttp_creq_unlink(u3_creq* ceq_u)
{
  u3_cttp* ctp_u = ceq_u->ctp_u;

  if ( ceq_u->pre_u ) {
    ceq_u->pre_u->nex_u = ceq_u->nex_u;

    if ( 0 != ceq_u->nex_u ) {
      ceq_u->nex_u->pre_u = ceq_u->pre_u;
    }
  }
  else {
    ctp_u->ceq_u = ceq_u->nex_u;

    if ( 0 != ceq_u->nex_u ) {
      ceq_u->nex_u->pre_u = 0;
    }
  }
}

/* _cttp_creq_free(): free a u3_creq.
*/
static void
_cttp_creq_free(u3_creq* ceq_u)
{
  _cttp_creq_unlink(ceq_u);

  _cttp_heds_free(ceq_u->hed_u);
  // Note: ceq_u->bod_u is covered here
  _cttp_bods_free(ceq_u->rub_u);

  if ( ceq_u->res_u ) {
    _cttp_cres_free(ceq_u->res_u);
  }

  c3_free(ceq_u->hot_c);
  c3_free(ceq_u->ipf_c);
  c3_free(ceq_u->por_c);
  c3_free(ceq_u->met_c);
  c3_free(ceq_u->url_c);
  c3_free(ceq_u->vec_u);
  c3_free(ceq_u);
}

/* _cttp_creq_new(): create a u3_creq from an +http-request
 *
 *   If we were rewriting all of this from scratch, this isn't how we'd do it.
 *
 *   We start with the (?? - JB)
 */
static u3_creq*
_cttp_creq_new(u3_cttp* ctp_u, c3_w num_l, u3_noun hes)
{
  u3_creq* ceq_u = c3_calloc(sizeof(*ceq_u));

  u3_noun method, url, headers, body;
  if (c3n == u3r_qual(hes, &method, &url, &headers, &body)) {
    u3z(hes);
    return 0;
  }

  //  parse the url out of the new style url passed to us.
  //
  u3_noun unit_pul = u3do("de-purl:html", u3k(url));

  if ( u3_nul == unit_pul ) {
    c3_c* url_c = u3r_string(url);
    u3l_log("cttp: unable to parse url:\n    %s", url_c);
    c3_free(url_c);
    u3z(hes);
    return 0;
  }

  u3_noun pul = u3t(unit_pul);

  u3_noun hat = u3h(pul);      // +hart
  u3_noun sec = u3h(hat);
  u3_noun por = u3h(u3t(hat));
  u3_noun hot = u3t(u3t(hat)); // +host

  ceq_u->sat_e = u3_csat_init;
  ceq_u->num_l = num_l;
  ceq_u->sec   = sec;

  if ( c3y == u3h(hot) ) {
    ceq_u->hot_c = _cttp_creq_host(u3k(u3t(hot)));
  } else {
    ceq_u->ipf_w = u3r_half(0, u3t(hot));
    ceq_u->ipf_c = _cttp_creq_ip(ceq_u->ipf_w);
  }

  if ( u3_nul != por ) {
    ceq_u->por_s = u3t(por);
    ceq_u->por_c = _cttp_creq_port(ceq_u->por_s);
  }

  //  XX this should be checked against a whitelist
  //
  u3_assert( c3y == u3ud(method) );
  ceq_u->met_c = u3r_string(method);
  ceq_u->url_c = _cttp_creq_url(u3k(pul));

  ceq_u->hed_u = _cttp_heds_from_noun(u3k(headers));

  if ( u3_nul != body ) {
    ceq_u->bod_u = _cttp_bod_from_octs(u3k(u3t(body)));
  }

  _cttp_creq_link(ctp_u, ceq_u);

  u3z(unit_pul);
  u3z(hes);

  return ceq_u;
}

/* _cttp_creq_fire_body(): attach body to request buffers.
*/
static void
_cttp_creq_fire_body(u3_creq* ceq_u, u3_hbod *rub_u)
{
  u3_assert(!rub_u->nex_u);

  if ( !(ceq_u->rub_u) ) {
    ceq_u->rub_u = ceq_u->bur_u = rub_u;
  }
  else {
    ceq_u->bur_u->nex_u = rub_u;
    ceq_u->bur_u = rub_u;
  }
}

/* _cttp_creq_fire_str(): attach string to request buffers.
*/
static void
_cttp_creq_fire_str(u3_creq* ceq_u, c3_c* str_c)
{
  _cttp_creq_fire_body(ceq_u, _cttp_bod_new(strlen(str_c), str_c));
  c3_free(str_c);
}

/* _cttp_creq_fire_heds(): attach output headers.
*/
static void
_cttp_creq_fire_heds(u3_creq* ceq_u, u3_hhed* hed_u)
{
  while ( hed_u ) {
    _cttp_creq_fire_body(ceq_u, _cttp_bod_from_hed(hed_u));
    hed_u = hed_u->nex_u;
  }
}

/* _cttp_creq_fire(): load request data for into buffers.
*/
static void
_cttp_creq_fire(u3_creq* ceq_u)
{
  {
    c3_w  len_w = strlen(ceq_u->met_c) + 1 + strlen(ceq_u->url_c) + 12;
    c3_c* lin_c = c3_malloc(len_w);

    len_w = snprintf(lin_c, len_w, "%s %s HTTP/1.1\r\n",
                                   ceq_u->met_c,
                                   ceq_u->url_c);
    _cttp_creq_fire_str(ceq_u, lin_c);
  }

  {
    c3_c* hot_c = ceq_u->hot_c ? ceq_u->hot_c : ceq_u->ipf_c;
    c3_c* hos_c;
    c3_w  len_w;

    if ( ceq_u->por_c ) {
      len_w = 6 + strlen(hot_c) + 1 + strlen(ceq_u->por_c) + 3;
      hos_c = c3_malloc(len_w);
      len_w = snprintf(hos_c, len_w, "Host: %s:%s\r\n", hot_c, ceq_u->por_c);
    }
    else {
      len_w = 6 + strlen(hot_c) + 3;
      hos_c = c3_malloc(len_w);
      len_w = snprintf(hos_c, len_w, "Host: %s\r\n", hot_c);
    }

    _cttp_creq_fire_body(ceq_u, _cttp_bod_new(len_w, hos_c));
    c3_free(hos_c);
  }

  _cttp_creq_fire_heds(ceq_u, ceq_u->hed_u);

  if ( !ceq_u->bod_u ) {
    _cttp_creq_fire_body(ceq_u, _cttp_bod_new(2, "\r\n"));
  }
  else {
    c3_c len_c[41];
    c3_w len_w = snprintf(len_c, 40, "Content-Length: %" PRIc3_w "\r\n\r\n",
                                     ceq_u->bod_u->len_w);

    _cttp_creq_fire_body(ceq_u, _cttp_bod_new(len_w, len_c));
    _cttp_creq_fire_body(ceq_u, ceq_u->bod_u);
  }
}

/* _cttp_creq_quit(): cancel a u3_creq
*/
static void
_cttp_creq_quit(u3_creq* ceq_u)
{
  if ( u3_csat_addr == ceq_u->sat_e ) {
    ceq_u->sat_e = u3_csat_quit;
    return;  // wait to be called again on address resolution
  }

  if ( ceq_u->cli_u ) {
    h2o_http1client_cancel(ceq_u->cli_u);
  }

  _cttp_creq_free(ceq_u);
}

static void
_cttp_http_client_receive(u3_creq* ceq_u, u3_noun evt)
{
  u3_cttp* ctp_u = ceq_u->ctp_u;

  u3_noun wir = u3nt(u3i_string("http-client"),
                     u3dc("scot", c3__uv, ctp_u->sev_l),
                     u3_nul);
  u3_noun cad = u3nt(u3i_string("receive"), ceq_u->num_l, evt);

  u3_auto_plan(&ctp_u->car_u, u3_ovum_init(0, c3__i, wir, cad));
}

/* _cttp_creq_fail(): dispatch error response
*/
static void
_cttp_creq_fail(u3_creq* ceq_u, const c3_c* err_c)
{
  // XX anything other than a 504?
  c3_w cod_w = 504;

  u3l_log("http: fail (%"PRIc3_w", %"PRIc3_w"): %s", ceq_u->num_l, cod_w, err_c);

  //  Once Iris has the headers, only a cancellation can end a broken
  //  stream. Never commit the prefix or send a second %start.
  //
  u3_noun evt = (ceq_u->res_u && ceq_u->res_u->cnt_w)
              ? u3nc(u3i_string("cancel"), u3_nul)
              : u3nq(u3i_string("start"), u3nc(cod_w, u3_nul), u3_nul, c3y);
  _cttp_http_client_receive(ceq_u, evt);
  _cttp_creq_free(ceq_u);
}

/* Send each byte once. Iris assembles the terminal response from all
** the earlier parts plus any bytes received with the final callback.
*/
static void
_cttp_dispatch(u3_creq* ceq_u, c3_o fin)
{
  u3_cres* res_u = ceq_u->res_u;
  u3_noun bod = !res_u->bod_u ? u3_nul
                : u3nc(u3_nul, _cttp_bods_to_octs(res_u->bod_u));
  u3_noun evt;
  _cttp_bods_free(res_u->bod_u);
  res_u->bod_u = res_u->dob_u = 0;
  if ( !res_u->cnt_w ) {
    evt = u3nq(u3i_string("start"), u3nc(res_u->sas_w, res_u->hed), bod, fin);
    res_u->hed = u3_nul;
  }
  else {
    evt = u3nt(u3i_string("continue"), bod, fin);
  }
  if ( c3n == fin ) {
    res_u->lst_d = uv_now(u3L);
    res_u->cnt_w++;
  }
  _cttp_http_client_receive(ceq_u, evt);
}

static void
_cttp_creq_respond(u3_creq* ceq_u)
{
  _cttp_dispatch(ceq_u, c3y);
  _cttp_creq_free(ceq_u);
}

static void
_cttp_progress(uv_timer_t* bat_u)
{
  u3_creq* ceq_u = bat_u->data;
  if ( ceq_u->res_u->bod_u && (ceq_u->res_u->tot_d <= CTTP_STREAM_BYTES) ) {
    _cttp_dispatch(ceq_u, c3n);
  }
}

/* Only stream an uncompressed SSE response from the configured origin. */
static c3_t
_cttp_stream(u3_creq* ceq_u, h2o_header_t* hed_u, size_t len_i)
{
  const c3_c* sse_c = ceq_u->ctp_u->sse_c;
  if ( !sse_c || !ceq_u->hot_c || (c3y != ceq_u->sec)
    || strcmp(sse_c, ceq_u->hot_c) || strcmp("POST", ceq_u->met_c) ) {
    return 0;
  }
  c3_t match_t = 0;
  for ( size_t i = 0; i < len_i; i++ ) {
    h2o_iovec_t nam_u = *hed_u[i].name;
    h2o_iovec_t val_u = hed_u[i].value;
    if ( h2o_lcstris(nam_u.base, nam_u.len, H2O_STRLIT("content-encoding"))
      && !h2o_lcstris(val_u.base, val_u.len, H2O_STRLIT("identity")) ) {
      return 0;
    }
    if ( h2o_lcstris(nam_u.base, nam_u.len, H2O_STRLIT("content-type")) ) {
      const char* sep_c = memchr(val_u.base, ';', val_u.len);
      size_t n = sep_c ? (size_t)(sep_c - val_u.base) : val_u.len;
      while ( n && ((' ' == val_u.base[n-1]) || ('\t' == val_u.base[n-1])) ) {
        n--;
      }
      if ( match_t || !h2o_lcstris(val_u.base, n, H2O_STRLIT("text/event-stream")) ) {
        return 0;
      }
      match_t = 1;
    }
  }
  //  Some event-stream servers omit Content-Type. Require the event
  //  and data field pair below before emitting any bytes in that case.
  //  Never infer a stream in the presence of a conflicting header.
  //
  ceq_u->res_u->snf_t = !match_t;
  return 1;
}

static c3_t
_cttp_event_prefix(u3_cres* res_u)
{
  if ( !res_u->snf_t ) {
    return 1;
  }
  c3_c buf_c[160];
  c3_w len_w = 0;
  for ( u3_hbod* h = res_u->bod_u; h && len_w < sizeof(buf_c); h = h->nex_u ) {
    c3_w n = c3_min(h->len_w, sizeof(buf_c) - len_w);
    memcpy(buf_c + len_w, h->hun_y, n);
    len_w += n;
  }
  if ( (len_w < 13) || memcmp(buf_c, "event:", 6) ) {
    return 0;
  }
  for ( c3_w i = 6; i + 6 <= len_w; i++ ) {
    if ( '\n' == buf_c[i] ) {
      if ( memcmp(buf_c + i + 1, "data:", 5) ) {
        return 0;
      }
      res_u->snf_t = 0;
      return 1;
    }
  }
  return 0;
}

// XX research: may be called with closed client?
/* _cttp_creq_on_body(): cb invoked by h2o upon receiving a response body
*/
static c3_i
_cttp_creq_on_body(h2o_http1client_t* cli_u, const c3_c* err_c)
{
  u3_creq* ceq_u = (u3_creq *)cli_u->data;

  if ( 0 != err_c && h2o_http1client_error_is_eos != err_c ) {
    _cttp_creq_fail(ceq_u, err_c);
    return -1;
  }

  h2o_buffer_t* buf_u = cli_u->sock->input;

  if ( buf_u->size ) {
    //  Apply the octs length limit to the complete response, even
    //  after freeing and dispatching earlier body segments.
    //
    if ( buf_u->size > 0x7fffffffULL - ceq_u->res_u->tot_d ) {
      _cttp_creq_fail(ceq_u, "response body too large");
      return -1;
    }
    ceq_u->res_u->tot_d += buf_u->size;
    _cttp_cres_fire_body(ceq_u->res_u,
                         _cttp_bod_new(buf_u->size, buf_u->bytes));
    h2o_buffer_consume(&cli_u->sock->input, buf_u->size);
  }

  if ( h2o_http1client_error_is_eos == err_c ) {
    _cttp_creq_respond(ceq_u);
  }
  else {
    //  Batch packets on a one-shot timer. Cap the number of progress
    //  events and let Iris receive the remaining tail at completion.
    //
    u3_cres* res_u = ceq_u->res_u;
    if ( res_u->bat_u && res_u->bod_u && (res_u->cnt_w < CTTP_STREAM_CARDS)
      && (res_u->tot_d <= CTTP_STREAM_BYTES)
      && _cttp_event_prefix(res_u)
      && !uv_is_active((uv_handle_t*)res_u->bat_u) ) {
      //  Collect a burst for one loop turn after a quiet period.
      //  A new packet must never postpone an already queued flush.
      //
      c3_d gap_d = uv_now(u3L) - res_u->lst_d;
      c3_d min_d = (res_u->cnt_w < 10) ? 75 : 150;
      c3_d delay_d = (res_u->cnt_w && gap_d < min_d) ? min_d - gap_d : 1;
      uv_timer_start(res_u->bat_u, _cttp_progress, delay_d, 0);
    }
  }

  return 0;
}

/* _cttp_creq_on_head(): cb invoked by h2o upon receiving response headers
*/
static h2o_http1client_body_cb
_cttp_creq_on_head(h2o_http1client_t* cli_u, const c3_c* err_c, c3_i ver_i,
                   c3_i sas_i, h2o_iovec_t sas_u, h2o_header_t* hed_u,
                   size_t hed_t, c3_i len_i)
{
  u3_creq* ceq_u = (u3_creq *)cli_u->data;

  if ( 0 != err_c && h2o_http1client_error_is_eos != err_c ) {
    _cttp_creq_fail(ceq_u, err_c);
    return 0;
  }

  _cttp_cres_new(ceq_u, (c3_w)sas_i);
  ceq_u->res_u->hed = _cttp_heds_to_noun(hed_u, hed_t);

  if ( h2o_http1client_error_is_eos == err_c ) {
    _cttp_creq_respond(ceq_u);
    return 0;
  }

  if ( (200 == sas_i) && _cttp_stream(ceq_u, hed_u, hed_t) ) {
    uv_timer_t* bat_u = c3_malloc(sizeof(*bat_u));
    if ( 0 == uv_timer_init(u3L, bat_u) ) {
      bat_u->data = ceq_u;
      ceq_u->res_u->bat_u = bat_u;
    }
    else {
      c3_free(bat_u);
    }
  }
  return _cttp_creq_on_body;
}

/* _cttp_creq_on_connect(): cb invoked by h2o upon successful connection
*/
static h2o_http1client_head_cb
_cttp_creq_on_connect(h2o_http1client_t* cli_u, const c3_c* err_c,
                      h2o_iovec_t** vec_u, size_t* vec_i, c3_i* hed_i)
{
  u3_creq* ceq_u = (u3_creq *)cli_u->data;

  if ( 0 != err_c ) {
    //  if synchronously connecting, caller will cleanup
    //
    if ( u3_csat_conn == ceq_u->sat_e ) {
      ceq_u->sat_e = u3_csat_quit;
    }
    else {
      u3_assert( u3_csat_ripe == ceq_u->sat_e );
      _cttp_creq_fail(ceq_u, err_c);
    }
    return 0;
  }

  //  serialize request (populate rub_u)
  //
  _cttp_creq_fire(ceq_u);

  {
    c3_w len_w;
    ceq_u->vec_u = _cttp_bods_to_vec(ceq_u->rub_u, &len_w);

    *vec_i = len_w;
    *vec_u = ceq_u->vec_u;
    *hed_i = (0 == strcmp(ceq_u->met_c, "HEAD"));
  }

  return _cttp_creq_on_head;
}

/* _cttp_creq_connect(): establish connection
*/
static void
_cttp_creq_connect(u3_creq* ceq_u)
{
  u3_assert( u3_csat_conn == ceq_u->sat_e );
  u3_assert( ceq_u->ipf_c );

  //  connect by ip/port, avoiding synchronous getaddrinfo()
  //
  {
    h2o_iovec_t ipf_u = h2o_iovec_init(ceq_u->ipf_c, strlen(ceq_u->ipf_c));
    c3_t        tls_t = ( c3y == ceq_u->sec );
    c3_s        por_s = ( ceq_u->por_s )
                        ? ceq_u->por_s
                        : ( tls_t ) ? 443 : 80;

    h2o_http1client_connect(&ceq_u->cli_u, ceq_u, &ceq_u->ctp_u->ctx_u,
                            ipf_u, por_s, tls_t, _cttp_creq_on_connect);
  }

  //  connect() failed, cb invoked synchronously
  //
  if ( u3_csat_conn != ceq_u->sat_e ) {
    u3_assert( u3_csat_quit == ceq_u->sat_e );
    //  only one such failure case
    //
    _cttp_creq_fail(ceq_u, "socket create error");
  }
  else {
    ceq_u->sat_e = u3_csat_ripe;

    //  fixup hostname for TLS handshake
    //
    //    must be synchronous, after successfull connect() call
    //
    if ( ceq_u->hot_c && (c3y == ceq_u->sec) ) {
      u3_assert( ceq_u->cli_u );
      c3_free(ceq_u->cli_u->ssl.server_name);
      ceq_u->cli_u->ssl.server_name = strdup(ceq_u->hot_c);
    }
  }
}

/* _cttp_creq_resolve_cb(): cb upon IP address resolution
*/
static void
_cttp_creq_resolve_cb(uv_getaddrinfo_t* adr_u,
                      c3_i              sas_i,
                      struct addrinfo*  aif_u)
{
  u3_creq* ceq_u = adr_u->data;

  if ( u3_csat_quit == ceq_u->sat_e ) {
    _cttp_creq_quit(ceq_u);;
  }
  else if ( 0 != sas_i ) {
    _cttp_creq_fail(ceq_u, uv_strerror(sas_i));
  }
  else {
    // XX traverse struct a la _ames_czar_cb
    ceq_u->ipf_w = ntohl(((struct sockaddr_in *)aif_u->ai_addr)->sin_addr.s_addr);
    ceq_u->ipf_c = _cttp_creq_ip(ceq_u->ipf_w);

    ceq_u->sat_e = u3_csat_conn;
    _cttp_creq_connect(ceq_u);
  }

  c3_free(adr_u);
  uv_freeaddrinfo(aif_u);
}

/* _cttp_creq_resolve(): resolve hostname to IP address
*/
static void
_cttp_creq_resolve(u3_creq* ceq_u)
{
  u3_assert(u3_csat_addr == ceq_u->sat_e);
  u3_assert(ceq_u->hot_c);

  uv_getaddrinfo_t* adr_u = c3_malloc(sizeof(*adr_u));
  adr_u->data = ceq_u;

  struct addrinfo hin_u;
  memset(&hin_u, 0, sizeof(struct addrinfo));

  hin_u.ai_family = PF_INET;
  hin_u.ai_socktype = SOCK_STREAM;
  hin_u.ai_protocol = IPPROTO_TCP;

  // XX is this necessary?
  c3_c* por_c = ceq_u->por_c ? ceq_u->por_c :
                ( c3y == ceq_u->sec ) ? "443" : "80";

  c3_i sas_i;

  if ( 0 != (sas_i = uv_getaddrinfo(u3L, adr_u, _cttp_creq_resolve_cb,
                                         ceq_u->hot_c, por_c, &hin_u)) ) {
    _cttp_creq_fail(ceq_u, uv_strerror(sas_i));
  }
}

/* _cttp_creq_start(): start a request
*/
static void
_cttp_creq_start(u3_creq* ceq_u)
{
  if ( ceq_u->ipf_c ) {
    ceq_u->sat_e = u3_csat_conn;
    _cttp_creq_connect(ceq_u);
  } else {
    ceq_u->sat_e = u3_csat_addr;
    _cttp_creq_resolve(ceq_u);
  }
}

/* _cttp_init_tls: initialize OpenSSL context
*/
static SSL_CTX*
_cttp_init_tls(void)
{
  // XX require 1.1.0 and use TLS_client_method()
  SSL_CTX* tls_u = SSL_CTX_new(SSLv23_client_method());
  // XX use SSL_CTX_set_max_proto_version() and SSL_CTX_set_min_proto_version()
  SSL_CTX_set_options(tls_u, SSL_OP_NO_SSLv2 |
                             SSL_OP_NO_SSLv3 |
                             // SSL_OP_NO_TLSv1 | // XX test
                             SSL_OP_NO_COMPRESSION);

  u3K.ssl_x509_f(SSL_CTX_get_cert_store(tls_u));
  SSL_CTX_set_verify(tls_u, SSL_VERIFY_PEER, 0);
  SSL_CTX_set_session_cache_mode(tls_u, SSL_SESS_CACHE_OFF);
  SSL_CTX_set_cipher_list(tls_u,
                          "ECDH+AESGCM:DH+AESGCM:ECDH+AES256:DH+AES256:"
                          "ECDH+AES128:DH+AES:ECDH+3DES:DH+3DES:RSA+AESGCM:"
                          "RSA+AES:RSA+3DES:!aNULL:!MD5:!DSS");

  return tls_u;
}

/* _cttp_ef_http_client(): send an %http-client (outgoing request) to cttp.
*/
static c3_o
_cttp_ef_http_client(u3_cttp* ctp_u, u3_noun tag, u3_noun dat)
{
  u3_creq* ceq_u;
  c3_o     ret_o;

  if ( c3y == u3r_sing_c("request", tag) ) {
    u3_noun num, req;
    c3_w  num_l;

    if (  (c3n == u3r_cell(dat, &num, &req))
       || (c3n == u3r_safe_word(num, &num_l)) )
    {
      u3l_log("cttp: strange request");
      ret_o = c3n;
    }
    else if ( (ceq_u = _cttp_creq_new(ctp_u, num_l, u3k(req))) ) {
      _cttp_creq_start(ceq_u);
      ret_o = c3y;
    }
    else {
      ret_o = c3n;
    }
  }
  else if ( c3y == u3r_sing_c("cancel-request", tag) ) {
    c3_w num_l;

    if ( c3n == u3r_safe_word(dat, &num_l) ) {
      u3l_log("cttp: strange cancel-request");
      ret_o = c3n;
    }
    else if ( (ceq_u =_cttp_creq_find(ctp_u, num_l)) ) {
      _cttp_creq_quit(ceq_u);
      ret_o = c3y;
    }
    else {
      //  accepted whether or not request exists
      //
      ret_o = c3y;
    }
  }
  else {
    u3l_log("cttp: strange effect (unknown type)");
    ret_o = c3n;
  }

  u3z(tag); u3z(dat);
  return ret_o;
}

/* _cttp_io_talk(): notify that we're live.
*/
static void
_cttp_io_talk(u3_auto* car_u)
{
  u3_cttp* ctp_u = (u3_cttp*)car_u;

  //  XX remove u3A->sen
  //
  u3_noun wir = u3nt(u3i_string("http-client"),
                     u3dc("scot", c3__uv, ctp_u->sev_l),
                     u3_nul);
  u3_noun cad = u3nc(c3__born, u3_nul);

  u3_auto_plan(car_u, u3_ovum_init(0, c3__i, wir, cad));
}

/* _cttp_io_kick(): apply effects
*/
static c3_o
_cttp_io_kick(u3_auto* car_u, u3_noun wir, u3_noun cad)
{
  u3_cttp* ctp_u = (u3_cttp*)car_u;

  u3_noun tag, dat, i_wir;
  c3_o ret_o;

  if (  (c3n == u3r_cell(wir, &i_wir, 0))
     || (c3n == u3r_cell(cad, &tag, &dat))
     || (c3n == u3r_sing_c("http-client", i_wir)) )
  {
    ret_o = c3n;
  }
  else {
    ret_o = _cttp_ef_http_client(ctp_u, u3k(tag), u3k(dat));
  }

  u3z(wir); u3z(cad);
  return ret_o;
}

/* _cttp_io_exit_cb(): free cttp.
*/
static void
_cttp_io_exit_cb(uv_handle_t* han_u)
{
  u3_cttp* ctp_u = han_u->data;

  c3_free(ctp_u->sse_c);
  SSL_CTX_free(ctp_u->tls_u);
  c3_free(ctp_u);
}

/* _cttp_io_exit(): shut down cttp.
*/
static void
_cttp_io_exit(u3_auto* car_u)
{
  u3_cttp* ctp_u = (u3_cttp*)car_u;

  //  close unused handle to free [ctp_u] after h2o is done
  //
  uv_close((uv_handle_t*)&ctp_u->nop_u, _cttp_io_exit_cb);

  //  cancel requests
  //
  {
    u3_creq* ceq_u = ctp_u->ceq_u;

    while ( ceq_u ) {
      u3_creq* nex_u = ceq_u->nex_u;
      _cttp_creq_quit(ceq_u);
      ceq_u = nex_u;
    }
  }

  h2o_timeout_dispose(u3L, &ctp_u->tim_u);
}

/* _cttp_io_mark(): mark the headers of responses in progress.
**
**   The response owns the headers until the first %start transfers
**   them to the event queue (see _cttp_dispatch()).
*/
static u3m_quac**
_cttp_io_mark(u3_auto* car_u, c3_w *out_w)
{
  u3m_quac** all_u = c3_malloc(2 * sizeof(*all_u));
  u3_cttp*   ctp_u = (u3_cttp*)car_u;
  u3_creq*   ceq_u;
  c3_w       siz_w = 0;

  for ( ceq_u = ctp_u->ceq_u; ceq_u; ceq_u = ceq_u->nex_u ) {
    if ( ceq_u->res_u ) {
      siz_w += u3a_mark_noun(ceq_u->res_u->hed);
    }
  }

  all_u[0] = c3_malloc(sizeof(**all_u));
  all_u[0]->nam_c = strdup("response headers");
  all_u[0]->siz_w = siz_w * sizeof(c3_w);
  all_u[0]->qua_u = 0;

  all_u[1] = 0;

  *out_w = all_u[0]->siz_w;

  return all_u;
}

/* u3_cttp_io_init(): initialize http client I/O.
*/
u3_auto*
u3_cttp_io_init(u3_pier* pir_u)
{
  u3_cttp* ctp_u = c3_calloc(sizeof(*ctp_u));

  //  Streaming changes the HTTP event sequence. Keep it opt-in.
  //
  const c3_c* sse_c = getenv("U3_CTTP_STREAM_HOST");
  if ( sse_c && *sse_c ) {
    ctp_u->sse_c = strdup(sse_c);
  }

  //  link to event loop
  //
  ctp_u->ctx_u.loop = u3L;

  //  unused handle for async close
  //
  uv_async_init(u3L, &ctp_u->nop_u, 0);
  ctp_u->nop_u.data = ctp_u;

  //  link to initialized request timeout
  //
  h2o_timeout_init(u3L, &ctp_u->tim_u, 300 * 1000);
  ctp_u->ctx_u.io_timeout = &ctp_u->tim_u;

  //  link to initialized tls ctx
  //
  ctp_u->tls_u = _cttp_init_tls();
  ctp_u->ctx_u.ssl_ctx = ctp_u->tls_u;

  u3_auto* car_u = &ctp_u->car_u;
  car_u->nam_m = c3__cttp;

  //  XX set in done_cb for %born
  //
  car_u->liv_o = c3y;
  car_u->io.talk_f = _cttp_io_talk;
  car_u->io.kick_f = _cttp_io_kick;
  car_u->io.mark_f = _cttp_io_mark;
  car_u->io.exit_f = _cttp_io_exit;
  //  XX retry up to N?
  //
  // car_u->ev.bail_f = ...;

  {
    u3_noun now;
    struct timeval tim_u;
    gettimeofday(&tim_u, 0);

    now = u3m_time_in_tv(&tim_u);
    ctp_u->sev_l = u3r_mug(now);
    u3z(now);
  }

  return car_u;
}
