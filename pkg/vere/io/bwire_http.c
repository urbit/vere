/// @file

#include "io/bwire_http.h"
#include "blob.h"
#include "blob/bao.h"
#include "blob/wire.h"
#include "noun.h"
#include "openssl/crypto.h"
#include "pdjson.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define _BWIRE_GRANT_TIMEOUT_MS 30000u
#define _BWIRE_STREAM_CHUNK     (256u * 1024u)
#define _BWIRE_MAX_STREAMS      32u

static c3_w _bstream_active_g = 0;

typedef enum {
  _BWIRE_JF_STR = 1,
  _BWIRE_JF_U64 = 2,
} _bwire_jkind_e;

typedef struct {
  const c3_c*    nam_c;
  _bwire_jkind_e knd_e;
  c3_o           sen_o;
  c3_c*          str_c;
  size_t         cap_i;
  c3_d*          num_d;
} _bwire_jfield_t;

static c3_o
_bwire_parse_u64(const c3_c* str_c, size_t len_i, c3_d* out_d)
{
  if ( 0 == len_i ) return c3n;
  c3_d val_d = 0;
  for ( size_t i = 0; i < len_i; i++ ) {
    if ( (str_c[i] < '0') || (str_c[i] > '9') ) return c3n;
    c3_d dig_d = (c3_d)(str_c[i] - '0');
    if ( val_d > (UINT64_MAX - dig_d) / 10ULL ) return c3n;
    val_d = val_d * 10ULL + dig_d;
  }
  *out_d = val_d;
  return c3y;
}

/* _bwire_parse_json_obj(): strictly parse a top-level RFC 8259 JSON object
**   into [fds_u], rejecting syntax errors, duplicate keys, control/NUL bytes,
**   wrong types, and trailing tokens.
*/
static c3_o
_bwire_parse_json_obj(const c3_c* doc_c, size_t len_i,
                      _bwire_jfield_t* fds_u, size_t cnt_i)
{
  if ( !doc_c || (0 == len_i) || (NULL != memchr(doc_c, '\0', len_i)) ) {
    return c3n;
  }

  json_stream js_u;
  json_open_buffer(&js_u, doc_c, len_i);
  json_set_streaming(&js_u, false);

  if ( JSON_OBJECT != json_next(&js_u) ) goto fail;

  for ( ;; ) {
    enum json_type kty_e = json_next(&js_u);
    if ( JSON_OBJECT_END == kty_e ) break;
    if ( JSON_STRING != kty_e ) goto fail;

    size_t      kln_i = 0;
    const c3_c* key_c = json_get_string(&js_u, &kln_i);
    if ( (0 == kln_i) || (strlen(key_c) != kln_i - 1u) ) goto fail;

    _bwire_jfield_t* fld_u = NULL;
    for ( size_t i = 0; i < cnt_i; i++ ) {
      if ( 0 == strcmp(key_c, fds_u[i].nam_c) ) {
        fld_u = &fds_u[i];
        break;
      }
    }

    if ( !fld_u ) {
      enum json_type skp_e = json_skip(&js_u);
      if ( (JSON_ERROR == skp_e) || (JSON_DONE == skp_e) ) goto fail;
      continue;
    }
    if ( c3y == fld_u->sen_o ) goto fail;

    enum json_type vty_e = json_next(&js_u);
    size_t         vln_i = 0;
    const c3_c*    val_c = NULL;
    if ( _BWIRE_JF_STR == fld_u->knd_e ) {
      if ( JSON_STRING != vty_e ) goto fail;
      val_c = json_get_string(&js_u, &vln_i);
      if ( (0 == vln_i) || (strlen(val_c) != vln_i - 1u) ||
           (vln_i > fld_u->cap_i) )
      {
        goto fail;
      }
      for ( size_t i = 0; i + 1u < vln_i; i++ ) {
        if ( (c3_y)val_c[i] < 0x20u ) goto fail;
      }
      memcpy(fld_u->str_c, val_c, vln_i);
    }
    else {
      if ( JSON_NUMBER != vty_e ) goto fail;
      val_c = json_get_string(&js_u, &vln_i);
      if ( (vln_i <= 1u) ||
           (c3n == _bwire_parse_u64(val_c, vln_i - 1u, fld_u->num_d)) )
      {
        goto fail;
      }
    }
    fld_u->sen_o = c3y;
  }

  if ( (JSON_DONE != json_next(&js_u)) ||
       (NULL != json_get_error(&js_u)) ||
       (json_get_position(&js_u) != len_i) )
  {
    goto fail;
  }

  json_close(&js_u);
  return c3y;

fail:
  json_close(&js_u);
  return c3n;
}

static c3_o
_bwire_parse_ship(const c3_c* str_c, c3_d out_d[2])
{
  size_t len_i = strlen(str_c);
  //  valid @p strings range from ~zod (4 chars) to 128-bit comet (57 chars)
  //
  if ( (len_i < 4u) || (len_i > 57u) || ('~' != str_c[0]) ) return c3n;
  for ( size_t i = 1u; i < len_i; i++ ) {
    c3_c c = str_c[i];
    if ( !(((c >= 'a') && (c <= 'z')) || ('-' == c)) ) return c3n;
  }

  u3_noun res = u3dc("slaw", c3__p, u3i_string(str_c));
  if ( (u3_nul == res) || (c3n == u3du(res)) ||
       (c3n == u3ud(u3t(res))) || (u3r_met(3, u3t(res)) > 16u) )
  {
    u3z(res);
    return c3n;
  }
  out_d[0] = 0;
  out_d[1] = 0;
  u3r_chubs(0, 2, out_d, u3t(res));
  u3z(res);
  return c3y;
}

static c3_o
_bwire_parse_addr(const c3_c* str_c, struct sockaddr_in* out_u)
{
  const c3_c* col_c = strchr(str_c, ':');
  if ( !col_c || (col_c == str_c) ) return c3n;
  c3_c   ip_c[64];
  size_t ip_i = (size_t)(col_c - str_c);
  if ( ip_i >= sizeof(ip_c) ) return c3n;
  memcpy(ip_c, str_c, ip_i);
  ip_c[ip_i] = '\0';

  c3_d por_d = 0;
  if ( (c3n == _bwire_parse_u64(col_c + 1, strlen(col_c + 1), &por_d)) ||
       (0 == por_d) || (por_d > 65535ULL) )
  {
    return c3n;
  }
  return (0 == uv_ip4_addr(ip_c, (c3_i)por_d, out_u)) ? c3y : c3n;
}

static inline u3_bwire*
_bwire_live(u3_pier* pir_u)
{
  return (pir_u && (u3K.pir_u == pir_u) &&
          (u3_psat_work == pir_u->sat_e) &&
          pir_u->bwi_u)
         ? pir_u->bwi_u : NULL;
}

static inline c3_o
_bwire_method(h2o_req_t* rec_u, const c3_c* met_c, size_t len_i)
{
  return h2o_memis(rec_u->method.base, rec_u->method.len, met_c, len_i)
         ? c3y : c3n;
}

static void
_bwire_send_json(h2o_req_t* rec_u, c3_i sas_i, const c3_c* rsn_c,
                 const c3_c* bod_c, size_t len_i)
{
  rec_u->res.status         = sas_i;
  rec_u->res.reason         = rsn_c;
  rec_u->res.content_length = len_i;
  h2o_add_header(&rec_u->pool, &rec_u->res.headers,
                 H2O_TOKEN_CONTENT_TYPE, NULL,
                 H2O_STRLIT("application/json"));
  h2o_send_inline(rec_u, bod_c, len_i);
}

static c3_i
_bwire_fmt_xfer(const u3_bwire_xfer_info* inf_u, c3_c* out_c, size_t cap_i)
{
  c3_c rot_c[65];
  u3_blob_hex(inf_u->rot_y, rot_c);
  c3_i num_i = snprintf(
      out_c, cap_i,
      "{\"id\":%" PRIu64 ",\"dir\":\"%s\",\"state\":\"%s\",\"err\":\"%s\","
      "\"root\":\"%s\",\"len\":%" PRIu64 ",\"vus_done\":%u,\"vus_total\":%u,"
      "\"bytes_sent\":%" PRIu64 ",\"bytes_recv\":%" PRIu64 ","
      "\"retransmits\":%" PRIu64 ",\"srtt_us\":%" PRIu64 ","
      "\"cwnd_pkts\":%" PRIu64 "}",
      inf_u->id, inf_u->is_rx ? "rx" : "tx",
      u3_bwire_state_str(inf_u->state), u3_bwire_err_str(inf_u->err),
      rot_c, inf_u->len_d, inf_u->vus_done, inf_u->vus_total,
      inf_u->bytes_sent, inf_u->bytes_recv,
      inf_u->retransmits, inf_u->srtt_us, inf_u->cwnd_pkts);
  if ( num_i < 0 ) return 0;
  if ( (size_t)num_i >= cap_i ) return (cap_i > 0) ? (c3_i)(cap_i - 1u) : 0;
  return num_i;
}

/* _bwire_csrf_ok(): block cross-site form POSTs to cookie-auth wire routes.
*/
static c3_o
_bwire_csrf_ok(h2o_req_t* rec_u, c3_o jsn_o)
{
  ssize_t sfs_i = h2o_find_header_by_str(&rec_u->headers,
                                         "sec-fetch-site", 14, -1);
  if ( -1 != sfs_i ) {
    h2o_iovec_t val_u = rec_u->headers.entries[sfs_i].value;
    if ( h2o_lcstris(val_u.base, val_u.len, H2O_STRLIT("cross-site")) ) {
      h2o_send_error_403(rec_u, "Forbidden", "cross-site request rejected", 0);
      return c3n;
    }
  }
  if ( c3y == jsn_o ) {
    ssize_t ct_i = h2o_find_header(&rec_u->headers, H2O_TOKEN_CONTENT_TYPE, -1);
    c3_o    ct_o = c3n;
    if ( -1 != ct_i ) {
      h2o_iovec_t val_u = rec_u->headers.entries[ct_i].value;
      if ( (val_u.len >= 16u) &&
           h2o_lcstris(val_u.base, 16u, H2O_STRLIT("application/json")) &&
           ((16u == val_u.len) || (';' == val_u.base[16]) ||
            (' ' == val_u.base[16]) || ('\t' == val_u.base[16])) )
      {
        ct_o = c3y;
      }
    }
    if ( c3n == ct_o ) {
      h2o_send_error_generic(rec_u, 415, "Unsupported Media Type",
                             "expected Content-Type: application/json", 0);
      return c3n;
    }
  }
  return c3y;
}

static void
_bwire_finish_grant(h2o_req_t* rec_u, u3_bwire* bwi_u,
                    const c3_y rot_y[32], const c3_c hex_c[65],
                    c3_o per_o, const c3_d per_d[2],
                    c3_h ryf_h, c3_h ttl_h)
{
  u3_bwire_grant_out out_u;
  u3_bwire_err_e     err_e = U3_BWIRE_OK;
  if ( c3n == u3_bwire_grant(bwi_u, rot_y,
                             (c3y == per_o) ? per_d : NULL,
                             ryf_h, ttl_h, &out_u, &err_e) )
  {
    if ( U3_BWIRE_ERR_LIMIT == err_e ) {
      h2o_send_error_generic(rec_u, 429, "Too Many Requests",
                             "grant limit reached", 0);
    }
    else if ( U3_BWIRE_ERR_NOT_FOUND == err_e ) {
      h2o_send_error_404(rec_u, "Not Found", "blob not found", 0);
    }
    else {
      h2o_send_error_500(rec_u, "Internal Server Error", "grant failed", 0);
    }
    return;
  }

  c3_c gid_c[33], tik_c[65], bod_c[320];
  u3_blob_hex_bytes(out_u.grant_id, 16u, gid_c);
  u3_blob_hex_bytes(out_u.ticket,   32u, tik_c);
  c3_i bod_i = snprintf(
      bod_c, sizeof(bod_c),
      "{\"grant_id\":\"%s\",\"ticket\":\"%s\","
      "\"root\":\"%s\",\"len\":%" PRIu64 ","
      "\"expires_ms\":%" PRIu64 "}\n",
      gid_c, tik_c, hex_c, out_u.len_d, out_u.expires_ms);
  OPENSSL_cleanse(out_u.ticket, sizeof(out_u.ticket));
  OPENSSL_cleanse(tik_c, sizeof(tik_c));
  if ( (bod_i < 0) || ((size_t)bod_i >= sizeof(bod_c)) ) {
    h2o_send_error_500(rec_u, "Internal Server Error",
                       "response format error", 0);
  }
  else {
    _bwire_send_json(rec_u, 200, "OK", bod_c, (size_t)bod_i);
  }
  OPENSSL_cleanse(bod_c, sizeof(bod_c));
}

typedef struct _u3_bgrant_state u3_bgrant_state;
typedef struct _u3_bgrant_guard {
  u3_bgrant_state* sta_u;
} u3_bgrant_guard;

struct _u3_bgrant_state {
  h2o_req_t*       rec_u;
  u3_bgrant_guard* grd_u;
  u3_pier*         pir_u;
  c3_y             rot_y[32];
  c3_c             hex_c[65];
  c3_d             per_d[2];
  c3_h             ttl_h;
  c3_o             set_o;
  c3_o             tim_o;
  c3_o             tcl_o;
  c3_o             pek_o;
  uv_timer_t       tim_u;
};

static void
_bwire_bgrant_maybe_free(u3_bgrant_state* sta_u)
{
  if ( (c3n == sta_u->set_o) ||
       (c3y == sta_u->tim_o) ||
       (c3y == sta_u->pek_o) )
  {
    return;
  }
  c3_free(sta_u);
}

static void
_bwire_bgrant_tim_close_cb(uv_handle_t* han_u)
{
  u3_bgrant_state* sta_u = (u3_bgrant_state*)han_u->data;
  sta_u->tim_o = c3n;
  _bwire_bgrant_maybe_free(sta_u);
}

static void
_bwire_bgrant_settle(u3_bgrant_state* sta_u)
{
  sta_u->set_o = c3y;
  if ( sta_u->grd_u ) {
    sta_u->grd_u->sta_u = NULL;
    sta_u->grd_u        = NULL;
  }
  sta_u->rec_u = NULL;
  if ( (c3y == sta_u->tim_o) && (c3n == sta_u->tcl_o) ) {
    sta_u->tcl_o = c3y;
    uv_timer_stop(&sta_u->tim_u);
    uv_close((uv_handle_t*)&sta_u->tim_u, _bwire_bgrant_tim_close_cb);
  }
  _bwire_bgrant_maybe_free(sta_u);
}

static void
_bwire_bgrant_guard_dispose(void* ptr_v)
{
  u3_bgrant_guard* grd_u = (u3_bgrant_guard*)ptr_v;
  if ( grd_u->sta_u ) {
    u3_bgrant_state* sta_u = grd_u->sta_u;
    grd_u->sta_u           = NULL;
    sta_u->grd_u           = NULL;
    _bwire_bgrant_settle(sta_u);
  }
}

static void
_bwire_bgrant_tim_cb(uv_timer_t* tim_u)
{
  u3_bgrant_state* sta_u = (u3_bgrant_state*)tim_u->data;
  if ( c3y == sta_u->set_o ) return;

  h2o_req_t* rec_u = sta_u->rec_u;
  _bwire_bgrant_settle(sta_u);
  if ( rec_u ) {
    h2o_send_error_generic(rec_u, 504, "Gateway Timeout",
                           "grant request timed out", 0);
  }
}

static void
_bwire_bgrant_rift_cb(void* ptr_v, u3_noun nun)
{
  u3_bgrant_state* sta_u = (u3_bgrant_state*)ptr_v;
  sta_u->pek_o           = c3n;

  if ( c3y == sta_u->set_o ) {
    u3z(nun);
    _bwire_bgrant_maybe_free(sta_u);
    return;
  }

  u3_weak    res   = u3r_at(7, nun);
  c3_h       ryf_h = 0;
  c3_o       ryf_o = ((u3_none != res) && (c3y == u3r_safe_half(res, &ryf_h)))
                     ? c3y : c3n;
  u3z(nun);

  h2o_req_t* rec_u = sta_u->rec_u;
  u3_bwire*  bwi_u = _bwire_live(sta_u->pir_u);
  c3_y       rot_y[32];
  c3_c       hex_c[65];
  c3_d       per_d[2] = { sta_u->per_d[0], sta_u->per_d[1] };
  c3_h       ttl_h    = sta_u->ttl_h;
  memcpy(rot_y, sta_u->rot_y, 32u);
  memcpy(hex_c, sta_u->hex_c, 65u);

  _bwire_bgrant_settle(sta_u);

  if ( !bwi_u ) {
    h2o_send_error_503(rec_u, "Service Unavailable",
                       "blob wire unavailable", 0);
    return;
  }
  if ( c3n == ryf_o ) {
    h2o_send_error_502(rec_u, "Bad Gateway", "peer rift unavailable", 0);
    return;
  }
  _bwire_finish_grant(rec_u, bwi_u, rot_y, hex_c, c3y, per_d, ryf_h, ttl_h);
}

/* u3_bwire_http_is_post_path(): yes iff [nor_u] is a blob-wire JSON POST route.
*/
c3_o
u3_bwire_http_is_post_path(h2o_iovec_t nor_u)
{
  if ( h2o_memis(nor_u.base, nor_u.len, H2O_STRLIT("/~_~/blob/grant")) ||
       h2o_memis(nor_u.base, nor_u.len, H2O_STRLIT("/~_~/blob/pull")) )
  {
    return c3y;
  }
  return c3n;
}

static void
_bwire_http_post_grant(u3_pier* pir_u, h2o_req_t* rec_u)
{
  u3_bwire* bwi_u = _bwire_live(pir_u);
  if ( !bwi_u ) {
    h2o_send_error_503(rec_u, "Service Unavailable",
                       "blob wire unavailable", 0);
    return;
  }
  if ( c3n == _bwire_csrf_ok(rec_u, c3y) ) return;

  const c3_c* doc_c = rec_u->entity.base ? rec_u->entity.base : "";
  size_t      len_i = rec_u->entity.len;
  if ( len_i > U3_BWIRE_HTTP_MAX_BODY ) {
    h2o_send_error_generic(rec_u, 413, "Payload Too Large",
                           "json body too large", 0);
    return;
  }

  c3_c hex_c[65]  = { 0 };
  c3_c per_c[128] = { 0 };
  c3_d ryf_d      = 0;
  c3_d ttl_d      = 3600;
  _bwire_jfield_t fds_u[4] = {
    { "root", _BWIRE_JF_STR, c3n, hex_c, sizeof(hex_c), NULL },
    { "peer", _BWIRE_JF_STR, c3n, per_c, sizeof(per_c), NULL },
    { "rift", _BWIRE_JF_U64, c3n, NULL,  0,             &ryf_d },
    { "ttl",  _BWIRE_JF_U64, c3n, NULL,  0,             &ttl_d },
  };
  if ( c3n == _bwire_parse_json_obj(doc_c, len_i, fds_u, 4u) ) {
    h2o_send_error_400(rec_u, "Bad Request", "invalid json grant body", 0);
    return;
  }

  c3_y rot_y[32];
  if ( (c3n == fds_u[0].sen_o) ||
       (64u != strlen(hex_c)) ||
       (c3n == u3_blob_unhex(hex_c, rot_y)) )
  {
    h2o_send_error_400(rec_u, "Bad Request", "missing or invalid root", 0);
    return;
  }

  c3_d per_d[2] = { 0, 0 };
  c3_o per_o    = c3n;
  if ( c3y == fds_u[1].sen_o ) {
    if ( c3n == _bwire_parse_ship(per_c, per_d) ) {
      h2o_send_error_400(rec_u, "Bad Request", "invalid peer @p", 0);
      return;
    }
    per_o = c3y;
  }
  if ( ((c3y == fds_u[2].sen_o) && (ryf_d > UINT32_MAX)) ||
       ((c3y == fds_u[3].sen_o) && (ttl_d > UINT32_MAX)) )
  {
    h2o_send_error_400(rec_u, "Bad Request", "invalid rift or ttl", 0);
    return;
  }
  if ( c3n == u3_blob_has(pir_u->lob_u, rot_y, NULL) ) {
    h2o_send_error_404(rec_u, "Not Found", "blob not found", 0);
    return;
  }
  if ( (c3n == per_o) || (c3y == fds_u[2].sen_o) ) {
    _bwire_finish_grant(rec_u, bwi_u, rot_y, hex_c,
                        per_o, per_d, (c3_h)ryf_d, (c3_h)ttl_d);
    return;
  }

  //  peer set with rift omitted: scry Jael %rift asynchronously under deadline
  //
  u3_bgrant_guard* grd_u = h2o_mem_alloc_shared(
      &rec_u->pool, sizeof(*grd_u), _bwire_bgrant_guard_dispose);
  u3_bgrant_state* sta_u = c3_calloc(sizeof(*sta_u));
  grd_u->sta_u    = sta_u;
  sta_u->rec_u    = rec_u;
  sta_u->grd_u    = grd_u;
  sta_u->pir_u    = pir_u;
  sta_u->ttl_h    = (c3_h)ttl_d;
  sta_u->set_o    = c3n;
  sta_u->tim_o    = c3y;
  sta_u->tcl_o    = c3n;
  sta_u->pek_o    = c3y;
  sta_u->per_d[0] = per_d[0];
  sta_u->per_d[1] = per_d[1];
  memcpy(sta_u->rot_y, rot_y, 32u);
  memcpy(sta_u->hex_c, hex_c, 65u);

  uv_timer_init(u3L, &sta_u->tim_u);
  sta_u->tim_u.data = sta_u;
  uv_timer_start(&sta_u->tim_u, _bwire_bgrant_tim_cb,
                 _BWIRE_GRANT_TIMEOUT_MS, 0);

  u3_noun pax = u3nc(u3dc("scot", c3__p, u3i_chubs(2, per_d)), u3_nul);
  u3_pier_peek_last(pir_u, u3nc(u3_nul, u3_nul), c3__j,
                    u3i_string("rift"), pax, sta_u, _bwire_bgrant_rift_cb);
}

static void
_bwire_http_post_pull(u3_pier* pir_u, h2o_req_t* rec_u)
{
  u3_bwire* bwi_u = _bwire_live(pir_u);
  if ( !bwi_u ) {
    h2o_send_error_503(rec_u, "Service Unavailable",
                       "blob wire unavailable", 0);
    return;
  }
  if ( c3n == _bwire_csrf_ok(rec_u, c3y) ) return;

  const c3_c* doc_c = rec_u->entity.base ? rec_u->entity.base : "";
  size_t      len_i = rec_u->entity.len;
  if ( len_i > U3_BWIRE_HTTP_MAX_BODY ) {
    h2o_send_error_generic(rec_u, 413, "Payload Too Large",
                           "json body too large", 0);
    return;
  }

  c3_c per_c[128] = { 0 };
  c3_c hex_c[65]  = { 0 };
  c3_c gid_c[33]  = { 0 };
  c3_c tik_c[65]  = { 0 };
  c3_c adr_c[96]  = { 0 };
  c3_c aut_c[32]  = { 0 };
  c3_d siz_d      = 0;
  c3_d lyf_d      = 0;
  c3_d ryf_d      = 0;
  _bwire_jfield_t fds_u[9] = {
    { "peer",     _BWIRE_JF_STR, c3n, per_c, sizeof(per_c), NULL },
    { "root",     _BWIRE_JF_STR, c3n, hex_c, sizeof(hex_c), NULL },
    { "grant_id", _BWIRE_JF_STR, c3n, gid_c, sizeof(gid_c), NULL },
    { "ticket",   _BWIRE_JF_STR, c3n, tik_c, sizeof(tik_c), NULL },
    { "len",      _BWIRE_JF_U64, c3n, NULL,  0,             &siz_d },
    { "life",     _BWIRE_JF_U64, c3n, NULL,  0,             &lyf_d },
    { "rift",     _BWIRE_JF_U64, c3n, NULL,  0,             &ryf_d },
    { "addr",     _BWIRE_JF_STR, c3n, adr_c, sizeof(adr_c), NULL },
    { "auth",     _BWIRE_JF_STR, c3n, aut_c, sizeof(aut_c), NULL },
  };
  u3_bwire_pull_req req_u;
  memset(&req_u, 0, sizeof(req_u));
  req_u.auth_mode = U3_BWIRE_AUTH_AZIMUTH;

  const c3_c* bad_c = NULL;
  if ( c3n == _bwire_parse_json_obj(doc_c, len_i, fds_u, 9u) ) {
    bad_c = "invalid json pull body";
  }
  else if ( (c3n == fds_u[0].sen_o) ||
            (c3n == _bwire_parse_ship(per_c, req_u.peer_ship)) ||
            (c3n == fds_u[1].sen_o) || (64u != strlen(hex_c)) ||
            (c3n == u3_blob_unhex(hex_c, req_u.rot_y)) ||
            (c3n == fds_u[2].sen_o) || (32u != strlen(gid_c)) ||
            (c3n == u3_blob_unhex_bytes(gid_c, req_u.grant_id, 16u)) ||
            (c3n == fds_u[3].sen_o) || (64u != strlen(tik_c)) ||
            (c3n == u3_blob_unhex_bytes(tik_c, req_u.ticket, 32u)) ||
            (c3n == fds_u[4].sen_o) )
  {
    bad_c = "missing or invalid pull fields";
  }
  else if ( (c3y == fds_u[5].sen_o) && (lyf_d > UINT32_MAX) ) {
    bad_c = "invalid life";
  }
  else if ( (c3y == fds_u[6].sen_o) && (ryf_d > UINT32_MAX) ) {
    bad_c = "invalid rift";
  }
  else if ( (c3y == fds_u[7].sen_o) &&
            (('\0' == adr_c[0]) ||
             (c3n == _bwire_parse_addr(adr_c, &req_u.addr))) )
  {
    bad_c = "invalid addr ip:port";
  }
  else if ( c3y == fds_u[8].sen_o ) {
    if ( 0 == strcmp(aut_c, "ticket") ) {
      req_u.auth_mode = U3_BWIRE_AUTH_TICKET;
    }
    else if ( 0 != strcmp(aut_c, "azimuth") ) {
      bad_c = "invalid auth mode";
    }
  }
  OPENSSL_cleanse(tik_c, sizeof(tik_c));

  if ( bad_c ) {
    OPENSSL_cleanse(req_u.ticket, sizeof(req_u.ticket));
    h2o_send_error_400(rec_u, "Bad Request", bad_c, 0);
    return;
  }

  req_u.len_d = siz_d;
  if ( c3y == fds_u[5].sen_o ) req_u.peer_life = (c3_h)lyf_d;
  if ( c3y == fds_u[6].sen_o ) {
    req_u.peer_rift     = (c3_h)ryf_d;
    req_u.has_peer_rift = 1;
  }
  if ( c3y == fds_u[7].sen_o ) req_u.has_addr = 1;

  u3_bwire_err_e err_e = U3_BWIRE_OK;
  c3_d           id_d  = u3_bwire_pull(bwi_u, &req_u, &err_e);
  OPENSSL_cleanse(req_u.ticket, sizeof(req_u.ticket));

  c3_c        bod_c[96];
  c3_i        bod_i = 0;
  c3_i        cod_i = 202;
  const c3_c* rsn_c = "Accepted";
  if ( 0 == id_d ) {
    bod_i = snprintf(bod_c, sizeof(bod_c),
                     "{\"err\":\"%s\"}\n", u3_bwire_err_str(err_e));
    cod_i = 400;
    rsn_c = "Bad Request";
    if ( U3_BWIRE_ERR_TOO_LARGE == err_e ) {
      cod_i = 413;
      rsn_c = "Payload Too Large";
    }
    else if ( U3_BWIRE_ERR_LIMIT == err_e ) {
      cod_i = 429;
      rsn_c = "Too Many Requests";
    }
    else if ( U3_BWIRE_ERR_IO == err_e ) {
      cod_i = 500;
      rsn_c = "Internal Server Error";
    }
  }
  else {
    bod_i = snprintf(bod_c, sizeof(bod_c),
                     "{\"id\":%" PRIu64 ",\"state\":\"pending\"}\n", id_d);
  }
  if ( (bod_i < 0) || ((size_t)bod_i >= sizeof(bod_c)) ) {
    h2o_send_error_500(rec_u, "Internal Server Error",
                       "response format error", 0);
    return;
  }
  _bwire_send_json(rec_u, cod_i, rsn_c, bod_c, (size_t)bod_i);
}

/* _bwire_mime_safe(): allow only non-scriptable media types on ship origin.
*/
static c3_o
_bwire_mime_safe(const c3_c* typ_c)
{
  if ( (0 == strncmp(typ_c, "video/", 6u)) &&
       ('\0' != typ_c[6]) && (NULL == strchr(typ_c + 6, '/')) )
  {
    return c3y;
  }
  if ( (0 == strncmp(typ_c, "audio/", 6u)) &&
       ('\0' != typ_c[6]) && (NULL == strchr(typ_c + 6, '/')) )
  {
    return c3y;
  }
  if ( (0 == strcmp(typ_c, "image/png")) ||
       (0 == strcmp(typ_c, "image/jpeg")) ||
       (0 == strcmp(typ_c, "image/webp")) ||
       (0 == strcmp(typ_c, "image/gif")) ||
       (0 == strcmp(typ_c, "application/octet-stream")) )
  {
    return c3y;
  }
  return c3n;
}

/* _bwire_stream_query_mime(): parse optional ?type=<mime> safely.
*/
static void
_bwire_stream_query_mime(h2o_req_t* rec_u, c3_c* out_c, size_t cap_i)
{
  snprintf(out_c, cap_i, "application/octet-stream");
  if ( (SIZE_MAX == rec_u->query_at) ||
       (rec_u->query_at >= rec_u->path.len) )
  {
    return;
  }
  const c3_c* q   = rec_u->path.base + rec_u->query_at + 1u;
  const c3_c* end = rec_u->path.base + rec_u->path.len;
  while ( q < end ) {
    const c3_c* amp = memchr(q, '&', (size_t)(end - q));
    const c3_c* seg = amp ? amp : end;
    if ( ((size_t)(seg - q) > 5u) && (0 == memcmp(q, "type=", 5u)) ) {
      const c3_c* val = q + 5u;
      size_t      vln = (size_t)(seg - val);
      size_t      oi  = 0;
      size_t      i   = 0;
      c3_o        ok  = c3y;
      for ( ; (i < vln) && (oi + 1u < cap_i); i++ ) {
        c3_c ch = val[i];
        if ( ('%' == ch) && (i + 2u < vln) &&
             ('2' == val[i + 1u]) && (('F' == val[i + 2u]) || ('f' == val[i + 2u])) )
        {
          ch = '/';
          i += 2u;
        }
        if ( ((ch >= 'a') && (ch <= 'z')) ||
             ((ch >= '0') && (ch <= '9')) ||
             ('/' == ch) || ('-' == ch) || ('.' == ch) || ('+' == ch) )
        {
          out_c[oi++] = ch;
        }
        else if ( (ch >= 'A') && (ch <= 'Z') ) {
          out_c[oi++] = (c3_c)(ch - 'A' + 'a');
        }
        else {
          ok = c3n;
          break;
        }
      }
      if ( (c3y == ok) && (i == vln) && (oi >= 3u) ) {
        out_c[oi] = '\0';
        if ( c3y == _bwire_mime_safe(out_c) ) return;
      }
      snprintf(out_c, cap_i, "application/octet-stream");
      return;
    }
    q = amp ? (amp + 1u) : end;
  }
}

typedef struct _u3_bstream_state {
  h2o_req_t* rec_u;
  u3_pier*   pir_u;
  u3_blob*   lob_u;
  c3_d       xfer_id;
  c3_y       rot_y[32];
  c3_i       fd_i;
  c3_d       cur_d;
  c3_d       rem_d;
  c3_y*      buf_y;
  size_t     cap_i;
  size_t     got_i;
  c3_o       use_cas_o;
  c3_o       done_o;
  c3_o       ok_o;
  c3_o       busy_o;
  c3_o       waiting_o;
  c3_o       dead_o;
  uv_work_t  wrk_u;
} u3_bstream_state;

typedef struct _u3_bstream_gen {
  h2o_generator_t   neg_u;
  u3_bstream_state* sta_u;
} u3_bstream_gen;

/* _bstream_state_free(): release progressive stream fd, blob ref, and buffer.
*/
static void
_bstream_state_free(u3_bstream_state* sta_u)
{
  if ( !sta_u ) return;
  if ( _bstream_active_g > 0 ) _bstream_active_g--;
  if ( sta_u->fd_i >= 0 ) {
    close(sta_u->fd_i);
    sta_u->fd_i = -1;
  }
  if ( sta_u->lob_u ) {
    u3_blob_close(sta_u->lob_u);
    sta_u->lob_u = NULL;
  }
  c3_free(sta_u->buf_y);
  c3_free(sta_u);
}

static void _bstream_try_step(u3_bstream_state* sta_u);

/* _bstream_wake_cb(): resume parked stream when RX progress or finish arrives.
*/
static void
_bstream_wake_cb(void* ctx_v)
{
  u3_bstream_state* sta_u = (u3_bstream_state*)ctx_v;
  sta_u->waiting_o = c3n;
  if ( c3y == sta_u->dead_o ) return;
  _bstream_try_step(sta_u);
}

/* _bstream_work_cb(): read verified bytes off the libuv event loop.
*/
static void
_bstream_work_cb(uv_work_t* wrk_u)
{
  u3_bstream_state* sta_u = (u3_bstream_state*)wrk_u->data;
  if ( c3y == sta_u->use_cas_o ) {
    sta_u->ok_o = u3_blob_read_range(sta_u->lob_u, sta_u->rot_y,
                                     sta_u->cur_d, sta_u->buf_y,
                                     (c3_d)sta_u->got_i);
  }
  else {
    sta_u->ok_o = (0 == u3_bao_pread_all(sta_u->fd_i, sta_u->buf_y,
                                         sta_u->got_i, sta_u->cur_d))
                  ? c3y : c3n;
  }
}

/* _bstream_after_cb(): emit one read chunk to h2o or terminate on error.
*/
static void
_bstream_after_cb(uv_work_t* wrk_u, int sas_i)
{
  u3_bstream_state* sta_u = (u3_bstream_state*)wrk_u->data;
  sta_u->busy_o = c3n;

  if ( c3y == sta_u->dead_o ) {
    _bstream_state_free(sta_u);
    return;
  }
  if ( (0 != sas_i) || (c3n == sta_u->ok_o) ) {
    h2o_send(sta_u->rec_u, NULL, 0, H2O_SEND_STATE_ERROR);
    return;
  }

  sta_u->cur_d += sta_u->got_i;
  sta_u->rem_d -= sta_u->got_i;

  h2o_iovec_t      vec_u = h2o_iovec_init(sta_u->buf_y, sta_u->got_i);
  h2o_send_state_t end_e = (0 == sta_u->rem_d) ? H2O_SEND_STATE_FINAL
                                               : H2O_SEND_STATE_IN_PROGRESS;
  h2o_send(sta_u->rec_u, &vec_u, 1, end_e);
}

/* _bstream_try_step(): advance progressive stream or park on RX watcher.
*/
static void
_bstream_try_step(u3_bstream_state* sta_u)
{
  if ( !sta_u || (c3y == sta_u->dead_o) || (c3y == sta_u->busy_o) ||
       (c3y == sta_u->waiting_o) )
  {
    return;
  }

  u3_bwire*        bwi_u   = NULL;
  c3_d             avail_d = 0;
  c3_d             tot_d   = 0;
  u3_bwire_state_e st_e    = U3_BWIRE_ST_DONE;

  if ( c3n == sta_u->done_o ) {
    bwi_u = _bwire_live(sta_u->pir_u);
    st_e  = U3_BWIRE_ST_CANCELLED;
    c3_o has_o = bwi_u
                 ? u3_bwire_rx_avail(
                       bwi_u, sta_u->xfer_id, &avail_d, &tot_d,
                       NULL, &st_e,
                       (sta_u->fd_i < 0) ? &sta_u->fd_i : NULL)
                 : c3n;

    if ( (c3n == has_o) || (U3_BWIRE_ST_FAILED == st_e) ||
         (U3_BWIRE_ST_CANCELLED == st_e) )
    {
      h2o_send(sta_u->rec_u, NULL, 0, H2O_SEND_STATE_ERROR);
      return;
    }
    if ( U3_BWIRE_ST_DONE == st_e ) {
      sta_u->done_o = c3y;
    }
  }

  if ( 0 == sta_u->rem_d ) {
    if ( c3y == sta_u->done_o ) {
      h2o_send(sta_u->rec_u, NULL, 0, H2O_SEND_STATE_FINAL);
    }
    else {
      sta_u->waiting_o = c3y;
      u3_bwire_watch_rx(bwi_u, sta_u->xfer_id, _bstream_wake_cb, sta_u);
    }
    return;
  }

  size_t want_i = 0;
  if ( c3y == sta_u->done_o ) {
    want_i = (sta_u->rem_d < sta_u->cap_i)
             ? (size_t)sta_u->rem_d : sta_u->cap_i;
    sta_u->use_cas_o = (sta_u->fd_i >= 0) ? c3n : c3y;
  }
  else if ( (sta_u->fd_i >= 0) && (sta_u->cur_d < avail_d) ) {
    c3_d ready_d = avail_d - sta_u->cur_d;
    c3_d lim_d   = (ready_d < sta_u->rem_d) ? ready_d : sta_u->rem_d;
    want_i = (lim_d < sta_u->cap_i) ? (size_t)lim_d : sta_u->cap_i;
    sta_u->use_cas_o = c3n;
  }
  else {
    sta_u->waiting_o = c3y;
    u3_bwire_watch_rx(bwi_u, sta_u->xfer_id, _bstream_wake_cb, sta_u);
    return;
  }

  if ( !sta_u->buf_y ) {
    sta_u->buf_y = c3_malloc(sta_u->cap_i);
  }
  sta_u->busy_o     = c3y;
  sta_u->got_i      = want_i;
  sta_u->ok_o       = c3n;
  sta_u->wrk_u.data = sta_u;
  if ( 0 != uv_queue_work(u3L, &sta_u->wrk_u, _bstream_work_cb,
                          _bstream_after_cb) )
  {
    sta_u->busy_o = c3n;
    h2o_send(sta_u->rec_u, NULL, 0, H2O_SEND_STATE_ERROR);
  }
}

/* _bstream_proceed(): h2o generator proceed callback.
*/
static void
_bstream_proceed(h2o_generator_t* neg_u, h2o_req_t* rec_u)
{
  u3_bstream_gen* gen_u = (u3_bstream_gen*)neg_u;
  (void)rec_u;
  _bstream_try_step(gen_u->sta_u);
}

/* _bstream_stop(): detach generator on client disconnect or response end.
*/
static void
_bstream_stop(h2o_generator_t* neg_u, h2o_req_t* rec_u)
{
  u3_bstream_gen* gen_u = (u3_bstream_gen*)neg_u;
  (void)rec_u;
  if ( gen_u->sta_u ) {
    u3_bstream_state* sta_u = gen_u->sta_u;
    gen_u->sta_u = NULL;
    if ( c3y == sta_u->waiting_o ) {
      u3_bwire* bwi_u = _bwire_live(sta_u->pir_u);
      if ( bwi_u ) {
        u3_bwire_unwatch_rx(bwi_u, sta_u->xfer_id, sta_u);
      }
      sta_u->waiting_o = c3n;
    }
    sta_u->dead_o = c3y;
    sta_u->rec_u  = NULL;
    if ( c3n == sta_u->busy_o ) {
      _bstream_state_free(sta_u);
    }
  }
}

/* _bstream_dispose(): h2o pool destructor for generator.
*/
static void
_bstream_dispose(void* ptr_v)
{
  u3_bstream_gen* gen_u = (u3_bstream_gen*)ptr_v;
  _bstream_stop(&gen_u->neg_u, NULL);
}

/* _bwire_http_get_stream(): serve GET/HEAD /~_~/blob/pull/<id>/stream.
*/
static void
_bwire_http_get_stream(u3_pier* pir_u, u3_bwire* bwi_u,
                       h2o_req_t* rec_u, c3_d id_d, c3_o head_o)
{
  if ( (c3n == head_o) && (_bstream_active_g >= _BWIRE_MAX_STREAMS) ) {
    h2o_send_error_generic(rec_u, 429, "Too Many Requests",
                           "too many active blob streams", 0);
    return;
  }

  c3_d             avail_d = 0;
  c3_d             tot_d   = 0;
  c3_y             rot_y[32];
  u3_bwire_state_e st_e    = U3_BWIRE_ST_PENDING;
  c3_i             fd_i    = -1;

  if ( c3n == u3_bwire_rx_avail(bwi_u, id_d, &avail_d, &tot_d,
                                rot_y, &st_e, (c3y == head_o) ? NULL : &fd_i) )
  {
    h2o_send_error_404(rec_u, "Not Found", "transfer not found", 0);
    return;
  }
  if ( (U3_BWIRE_ST_FAILED == st_e) || (U3_BWIRE_ST_CANCELLED == st_e) ) {
    if ( fd_i >= 0 ) close(fd_i);
    h2o_send_error_404(rec_u, "Not Found", "transfer not available", 0);
    return;
  }
  if ( (U3_BWIRE_ST_DONE == st_e) && (fd_i < 0) &&
       (c3n == u3_blob_has(pir_u->lob_u, rot_y, NULL)) )
  {
    h2o_send_error_404(rec_u, "Not Found", "blob no longer in store", 0);
    return;
  }

  c3_d sta_d = 0;
  c3_d end_d = tot_d ? (tot_d - 1ULL) : 0ULL;
  c3_i rng_i = 0;
  if ( c3n == head_o ) {
    ssize_t hin_i = h2o_find_header(&rec_u->headers, H2O_TOKEN_RANGE, -1);
    if ( hin_i != -1 ) {
      h2o_iovec_t val = rec_u->headers.entries[hin_i].value;
      rng_i = u3_http_parse_range(val.base, val.len, tot_d, &sta_d, &end_d);
    }
  }
  if ( rng_i < 0 ) {
    if ( fd_i >= 0 ) close(fd_i);
    c3_c cr_c[64];
    c3_i cr_i = snprintf(cr_c, sizeof(cr_c), "bytes */%" PRIu64, tot_d);
    rec_u->res.status         = 416;
    rec_u->res.reason         = "Range Not Satisfiable";
    rec_u->res.content_length = 0;
    h2o_add_header(&rec_u->pool, &rec_u->res.headers,
                   H2O_TOKEN_CONTENT_RANGE, NULL,
                   h2o_strdup(&rec_u->pool, cr_c, (size_t)cr_i).base,
                   (size_t)cr_i);
    h2o_send_inline(rec_u, "", 0);
    return;
  }

  c3_d len_d = tot_d ? (end_d - sta_d + 1ULL) : 0ULL;
  c3_c ctyp_c[64];
  _bwire_stream_query_mime(rec_u, ctyp_c, sizeof(ctyp_c));

  c3_c hex_c[65];
  c3_c etag_c[68];
  u3_blob_hex(rot_y, hex_c);
  snprintf(etag_c, sizeof(etag_c), "\"%s\"", hex_c);

  rec_u->compress_hint = H2O_COMPRESS_HINT_DISABLE;
  if ( 1 == rng_i ) {
    rec_u->res.status = 206;
    rec_u->res.reason = "Partial Content";
  }
  else {
    rec_u->res.status = 200;
    rec_u->res.reason = "OK";
  }
  rec_u->res.content_length = (len_d < (c3_d)SIZE_MAX)
                              ? (size_t)len_d : SIZE_MAX;

  size_t ct_len = strlen(ctyp_c);
  h2o_add_header(&rec_u->pool, &rec_u->res.headers, H2O_TOKEN_CONTENT_TYPE,
                 NULL, h2o_strdup(&rec_u->pool, ctyp_c, ct_len).base, ct_len);
  h2o_add_header_by_str(&rec_u->pool, &rec_u->res.headers,
                        H2O_STRLIT("x-content-type-options"), 0, NULL,
                        H2O_STRLIT("nosniff"));
  h2o_add_header(&rec_u->pool, &rec_u->res.headers, H2O_TOKEN_CACHE_CONTROL,
                 NULL, H2O_STRLIT("private, no-store"));
  h2o_add_header(&rec_u->pool, &rec_u->res.headers, H2O_TOKEN_ACCEPT_RANGES,
                 NULL, H2O_STRLIT("bytes"));
  size_t et_len = strlen(etag_c);
  h2o_add_header(&rec_u->pool, &rec_u->res.headers, H2O_TOKEN_ETAG, NULL,
                 h2o_strdup(&rec_u->pool, etag_c, et_len).base, et_len);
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

  if ( (c3y == head_o) || ((0 == len_d) && (U3_BWIRE_ST_DONE == st_e)) ) {
    if ( fd_i >= 0 ) close(fd_i);
    h2o_send_inline(rec_u, "", 0);
    return;
  }

  u3_bstream_gen* gen_u = h2o_mem_alloc_shared(&rec_u->pool, sizeof(*gen_u),
                                               _bstream_dispose);
  gen_u->neg_u = (h2o_generator_t){ _bstream_proceed, _bstream_stop };

  u3_bstream_state* sta_u = c3_calloc(sizeof(*sta_u));
  u3_blob_ref(pir_u->lob_u);
  _bstream_active_g++;
  sta_u->rec_u     = rec_u;
  sta_u->pir_u     = pir_u;
  sta_u->lob_u     = pir_u->lob_u;
  sta_u->xfer_id   = id_d;
  memcpy(sta_u->rot_y, rot_y, 32);
  sta_u->fd_i      = fd_i;
  sta_u->cur_d     = sta_d;
  sta_u->rem_d     = len_d;
  sta_u->cap_i     = (len_d < _BWIRE_STREAM_CHUNK)
                     ? (size_t)len_d : _BWIRE_STREAM_CHUNK;
  sta_u->buf_y     = NULL;
  sta_u->use_cas_o = c3n;
  sta_u->done_o    = (U3_BWIRE_ST_DONE == st_e) ? c3y : c3n;
  sta_u->busy_o    = c3n;
  sta_u->waiting_o = c3n;
  sta_u->dead_o    = c3n;
  gen_u->sta_u     = sta_u;

  h2o_start_response(rec_u, &gen_u->neg_u);
  _bstream_try_step(sta_u);
}

/* u3_bwire_http_accept(): handle owner-auth blob-wire routes under /~_~/blob/.
*/
c3_o
u3_bwire_http_accept(u3_pier* pir_u, h2o_req_t* rec_u)
{
  h2o_iovec_t pn_u  = rec_u->path_normalized;
  u3_bwire*   bwi_u = _bwire_live(pir_u);

  //  POST /~_~/blob/grant or /~_~/blob/pull
  //
  if ( c3y == u3_bwire_http_is_post_path(pn_u) ) {
    if ( c3n == _bwire_method(rec_u, H2O_STRLIT("POST")) ) {
      h2o_send_error_generic(rec_u, 405, "Method Not Allowed",
                             "expected POST", 0);
      return c3y;
    }
    if ( h2o_memis(pn_u.base, pn_u.len, H2O_STRLIT("/~_~/blob/grant")) ) {
      _bwire_http_post_grant(pir_u, rec_u);
    }
    else {
      _bwire_http_post_pull(pir_u, rec_u);
    }
    return c3y;
  }

  //  DELETE /~_~/blob/grant/<32-hex>
  //
  {
    static const c3_c grp_c[] = "/~_~/blob/grant/";
    const size_t      grp_i   = sizeof(grp_c) - 1u;
    if ( (pn_u.len >= grp_i) && (0 == memcmp(pn_u.base, grp_c, grp_i)) ) {
      if ( c3n == _bwire_method(rec_u, H2O_STRLIT("DELETE")) ) {
        h2o_send_error_generic(rec_u, 405, "Method Not Allowed",
                               "expected DELETE", 0);
        return c3y;
      }
      if ( !bwi_u ) {
        h2o_send_error_503(rec_u, "Service Unavailable",
                           "blob wire unavailable", 0);
        return c3y;
      }
      if ( c3n == _bwire_csrf_ok(rec_u, c3n) ) return c3y;

      c3_c gid_c[33];
      c3_y gid_y[16];
      if ( pn_u.len != grp_i + 32u ) {
        h2o_send_error_400(rec_u, "Bad Request", "invalid grant_id hex", 0);
        return c3y;
      }
      memcpy(gid_c, pn_u.base + grp_i, 32u);
      gid_c[32] = '\0';
      if ( c3n == u3_blob_unhex_bytes(gid_c, gid_y, 16u) ) {
        h2o_send_error_400(rec_u, "Bad Request", "invalid grant_id hex", 0);
        return c3y;
      }
      if ( c3n == u3_bwire_revoke(bwi_u, gid_y) ) {
        h2o_send_error_404(rec_u, "Not Found", "grant not found", 0);
        return c3y;
      }
      _bwire_send_json(rec_u, 200, "OK", H2O_STRLIT("{\"revoked\":true}\n"));
      return c3y;
    }
  }

  //  GET/HEAD /~_~/blob/pull/<id>/stream, or GET/DELETE /~_~/blob/pull/<id>
  //
  {
    static const c3_c plp_c[] = "/~_~/blob/pull/";
    const size_t      plp_i   = sizeof(plp_c) - 1u;
    if ( (pn_u.len >= plp_i) && (0 == memcmp(pn_u.base, plp_c, plp_i)) ) {
      static const c3_c suf_c[] = "/stream";
      const size_t      suf_i   = sizeof(suf_c) - 1u;
      c3_o              str_o   = ( (pn_u.len > plp_i + suf_i) &&
                                    (0 == memcmp(pn_u.base + pn_u.len - suf_i,
                                                 suf_c, suf_i)) )
                                  ? c3y : c3n;
      if ( c3y == str_o ) {
        c3_o get_o  = _bwire_method(rec_u, H2O_STRLIT("GET"));
        c3_o head_o = _bwire_method(rec_u, H2O_STRLIT("HEAD"));
        if ( (c3n == get_o) && (c3n == head_o) ) {
          h2o_send_error_generic(rec_u, 405, "Method Not Allowed",
                                 "expected GET or HEAD", 0);
          return c3y;
        }
        if ( !bwi_u ) {
          h2o_send_error_503(rec_u, "Service Unavailable",
                             "blob wire unavailable", 0);
          return c3y;
        }
        c3_d id_d = 0;
        if ( (c3n == _bwire_parse_u64(pn_u.base + plp_i,
                                      pn_u.len - plp_i - suf_i, &id_d)) ||
             (0 == id_d) )
        {
          h2o_send_error_400(rec_u, "Bad Request", "invalid transfer id", 0);
          return c3y;
        }
        _bwire_http_get_stream(pir_u, bwi_u, rec_u, id_d, head_o);
        return c3y;
      }

      c3_o get_o = _bwire_method(rec_u, H2O_STRLIT("GET"));
      c3_o del_o = _bwire_method(rec_u, H2O_STRLIT("DELETE"));
      if ( (c3n == get_o) && (c3n == del_o) ) {
        h2o_send_error_generic(rec_u, 405, "Method Not Allowed",
                               "expected GET or DELETE", 0);
        return c3y;
      }
      if ( !bwi_u ) {
        h2o_send_error_503(rec_u, "Service Unavailable",
                           "blob wire unavailable", 0);
        return c3y;
      }
      c3_d id_d = 0;
      if ( (c3n == _bwire_parse_u64(pn_u.base + plp_i,
                                    pn_u.len - plp_i, &id_d)) ||
           (0 == id_d) )
      {
        h2o_send_error_400(rec_u, "Bad Request", "invalid transfer id", 0);
        return c3y;
      }
      if ( c3y == get_o ) {
        u3_bwire_xfer_info inf_u;
        if ( c3n == u3_bwire_get_xfer(bwi_u, id_d, &inf_u) ) {
          h2o_send_error_404(rec_u, "Not Found", "transfer not found", 0);
          return c3y;
        }
        c3_c bod_c[512];
        c3_i bod_i = _bwire_fmt_xfer(&inf_u, bod_c, sizeof(bod_c) - 2u);
        bod_c[bod_i++] = '\n';
        _bwire_send_json(rec_u, 200, "OK", bod_c, (size_t)bod_i);
        return c3y;
      }
      if ( c3n == _bwire_csrf_ok(rec_u, c3n) ) return c3y;
      if ( c3n == u3_bwire_cancel(bwi_u, id_d) ) {
        h2o_send_error_404(rec_u, "Not Found", "transfer not active", 0);
        return c3y;
      }
      _bwire_send_json(rec_u, 200, "OK", H2O_STRLIT("{\"cancelled\":true}\n"));
      return c3y;
    }
  }

  //  GET /~_~/blob/transfers
  //
  if ( h2o_memis(pn_u.base, pn_u.len, H2O_STRLIT("/~_~/blob/transfers")) ) {
    if ( c3n == _bwire_method(rec_u, H2O_STRLIT("GET")) ) {
      h2o_send_error_generic(rec_u, 405, "Method Not Allowed",
                             "expected GET", 0);
      return c3y;
    }
    if ( !bwi_u ) {
      h2o_send_error_503(rec_u, "Service Unavailable",
                         "blob wire unavailable", 0);
      return c3y;
    }
    u3_bwire_xfer_info lis_u[64];
    size_t             num_i = u3_bwire_list_xfers(
                                   bwi_u, lis_u,
                                   sizeof(lis_u) / sizeof(lis_u[0]));
    size_t             cap_i = 64u + num_i * 512u;
    c3_c*              buf_c = c3_malloc(cap_i);
    size_t             pos_i = 0;
    buf_c[pos_i++] = '[';
    for ( size_t idx_i = 0; idx_i < num_i; idx_i++ ) {
      if ( idx_i > 0 ) buf_c[pos_i++] = ',';
      c3_i wrt_i = _bwire_fmt_xfer(&lis_u[idx_i], buf_c + pos_i,
                                   cap_i - pos_i - 4u);
      if ( wrt_i > 0 ) pos_i += (size_t)wrt_i;
    }
    buf_c[pos_i++] = ']';
    buf_c[pos_i++] = '\n';
    _bwire_send_json(rec_u, 200, "OK", buf_c, pos_i);
    c3_free(buf_c);
    return c3y;
  }

  return c3n;
}
