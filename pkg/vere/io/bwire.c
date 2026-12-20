/// @file

#include "vere.h"
#include "blob.h"
#include "blob/wire.h"
#include "noun.h"
#include "openssl/crypto.h"

#include <string.h>

typedef struct _u3_bwire_brg u3_bwire_brg;

typedef struct _u3_bwire_res {
  u3_bwire_brg*         brg_u;
  u3_bwire_peer_info    inf_u;
  u3_bwire_resolve_cb   cb_f;
  void*                 req_v;
  c3_o                  nky_o;
  c3_o                  nad_o;
  c3_o                  don_o;
  struct _u3_bwire_res* pre_u;
  struct _u3_bwire_res* nex_u;
} u3_bwire_res;

struct _u3_bwire_brg {
  u3_pier*      pir_u;
  c3_o          liv_o;
  c3_w          ref_w;
  u3_bwire_res* res_u;
};

typedef struct _u3_bwire_snd {
  uv_udp_send_t req_u;
  c3_y          buf_y[];
} u3_bwire_snd;

static void
_bwire_brg_unref(u3_bwire_brg* brg_u)
{
  if ( !brg_u ) return;
  if ( 0 == --brg_u->ref_w ) {
    c3_free(brg_u);
  }
}

static void
_bwire_res_unlink(u3_bwire_res* res_u)
{
  u3_bwire_brg* brg_u = res_u->brg_u;
  if ( res_u->pre_u ) {
    res_u->pre_u->nex_u = res_u->nex_u;
  }
  else if ( brg_u->res_u == res_u ) {
    brg_u->res_u = res_u->nex_u;
  }
  if ( res_u->nex_u ) {
    res_u->nex_u->pre_u = res_u->pre_u;
  }
  res_u->pre_u = NULL;
  res_u->nex_u = NULL;
}

static void
_bwire_udp_send_cb(uv_udp_send_t* req_u, c3_i sas_i)
{
  (void)sas_i;
  c3_free(req_u->data);
}

/* _bwire_send_udp(): send one blob wire datagram over the shared Ames socket.
*/
static void
_bwire_send_udp(void* ctx_v, const struct sockaddr_in* dst_u,
                const c3_y* buf_y, size_t len_i)
{
  u3_bwire_brg* brg_u = (u3_bwire_brg*)ctx_v;
  if ( !brg_u || (c3n == brg_u->liv_o) || !dst_u || !buf_y || (0 == len_i) ) {
    return;
  }

  struct sockaddr_in add_u = *dst_u;
  add_u.sin_family = AF_INET;
  if ( 0 == add_u.sin_port ) {
    return;
  }
  if ( c3n == u3_Host.ops_u.net ) {
    if ( htonl(INADDR_LOOPBACK) != add_u.sin_addr.s_addr ) {
      return;
    }
  }
  else if ( (0 == add_u.sin_addr.s_addr) ||
            (0xffffffffu == add_u.sin_addr.s_addr) )
  {
    return;
  }

  uv_buf_t try_u = uv_buf_init((c3_c*)buf_y, (unsigned int)len_i);
  c3_i     ret_i = uv_udp_try_send(&u3_Host.wax_u, &try_u, 1,
                                   (const struct sockaddr*)&add_u);
  if ( ret_i >= 0 ) {
    return;
  }
  if ( UV_EAGAIN != ret_i ) {
    return;
  }

  u3_bwire_snd* snd_u = c3_malloc(sizeof(*snd_u) + len_i);
  memcpy(snd_u->buf_y, buf_y, len_i);
  snd_u->req_u.data = snd_u;

  uv_buf_t buf_u = uv_buf_init((c3_c*)snd_u->buf_y, (unsigned int)len_i);
  if ( 0 != uv_udp_send(&snd_u->req_u, &u3_Host.wax_u, &buf_u, 1,
                        (const struct sockaddr*)&add_u, _bwire_udp_send_cb) )
  {
    c3_free(snd_u);
  }
}

static size_t
_bwire_udp_queue_bytes(void* ctx_v)
{
  (void)ctx_v;
  return u3_Host.wax_u.send_queue_size;
}

static c3_o
_bwire_czar_addr(c3_y imp_y, struct sockaddr_in* out_u)
{
  memset(out_u, 0, sizeof(*out_u));
  out_u->sin_family = AF_INET;
  c3_s por_s = (c3n == u3_Host.ops_u.net)
               ? (c3_s)(31337 + imp_y) : (c3_s)(13337 + imp_y);
  out_u->sin_port = htons(por_s);
  if ( c3n == u3_Host.ops_u.net ) {
    out_u->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return c3y;
  }
  if ( !u3_Host.imp_u ||
       (0 == u3_Host.imp_u[imp_y]) ||
       (UINT32_MAX == u3_Host.imp_u[imp_y]) )
  {
    return c3n;
  }
  out_u->sin_addr.s_addr = htonl(u3_Host.imp_u[imp_y]);
  return c3y;
}

/* _bwire_vile_cb(): parse Jael %vile feed and load latest suite B/C key.
*/
static void
_bwire_vile_cb(void* ptr_v, u3_noun nun)
{
  u3_bwire_brg* brg_u = (u3_bwire_brg*)ptr_v;

  if ( (c3y == brg_u->liv_o) && brg_u->pir_u && brg_u->pir_u->bwi_u ) {
    c3_o    lod_o = c3n;
    u3_weak res   = u3r_at(7, nun);
    if ( (u3_none != res) && (c3y == u3ud(res)) ) {
      u3_noun pro = u3m_soft(0, u3ke_cue, u3k(res));
      if ( u3_blip == u3h(pro) ) {
        u3_noun fed = u3t(pro);
        u3_noun ver, who, ryf, kyz;
        c3_h    ryf_h = 0;
        if ( (c3y == u3r_qual(fed, &ver, &who, &ryf, &kyz)) &&
             (c3y == u3du(ver)) && (2 == u3h(ver)) && (u3_nul == u3t(ver)) &&
             (c3y == u3r_safe_half(ryf, &ryf_h)) &&
             (c3y == u3du(kyz)) )
        {
          c3_o    fnd_o = c3n;
          c3_h    bst_h = 0;
          u3_noun bst   = u3_none;
          u3_noun cur   = kyz;

          while ( c3y == u3du(cur) ) {
            u3_noun lyf, rng;
            c3_h    lyf_h = 0;
            if ( (c3y == u3r_cell(u3h(cur), &lyf, &rng)) &&
                 (c3y == u3r_safe_half(lyf, &lyf_h)) &&
                 (c3y == u3ud(rng)) )
            {
              c3_y mag_y = (c3_y)u3r_byte(0, rng);
              c3_w met_w = u3r_met(3, rng);
              if ( (('B' == mag_y) || ('C' == mag_y)) &&
                   (met_w > 33u) &&
                   (('C' == mag_y) || (met_w <= 65u)) &&
                   ((c3n == fnd_o) || (lyf_h > bst_h)) )
              {
                fnd_o = c3y;
                bst_h = lyf_h;
                bst   = rng;
              }
            }
            cur = u3t(cur);
          }

          if ( c3y == fnd_o ) {
            c3_y sek_y[32];
            u3r_bytes(33, 32, sek_y, bst);
            u3_bwire_set_keys(brg_u->pir_u->bwi_u, bst_h, ryf_h, sek_y);
            OPENSSL_cleanse(sek_y, sizeof(sek_y));
            lod_o = c3y;
            if ( c3y == u3_Host.ops_u.veb ) {
              u3l_log("bwire: azimuth encryption key loaded (life=%u rift=%u)",
                      bst_h, ryf_h);
            }
          }
        }
      }
      u3z(pro);
    }
    if ( c3n == lod_o ) {
      u3l_log("bwire: azimuth %%vile key unavailable, ticket grants only");
    }
  }

  u3z(nun);
  _bwire_brg_unref(brg_u);
}

/* _bwire_refresh_keys(): asynchronously scry Jael %vile for local keys.
*/
static void
_bwire_refresh_keys(void* ctx_v)
{
  u3_bwire_brg* brg_u = (u3_bwire_brg*)ctx_v;
  if ( !brg_u || (c3n == brg_u->liv_o) || !brg_u->pir_u ) return;

  brg_u->ref_w++;
  u3_pier_peek_last(brg_u->pir_u, u3nc(u3_nul, u3_nul), c3__j,
                    u3i_string("vile"), u3_nul, brg_u, _bwire_vile_cb);
}

static void
_bwire_res_done(u3_bwire_res* res_u, c3_o ok_o)
{
  if ( c3n == res_u->don_o ) {
    res_u->don_o = c3y;
    _bwire_res_unlink(res_u);
    res_u->cb_f(res_u->req_v, ok_o, (c3y == ok_o) ? &res_u->inf_u : NULL);
  }
  _bwire_brg_unref(res_u->brg_u);
  c3_free(res_u);
}

/* _bwire_res_lane_cb(): extract direct IPv4 forward lane from Ames.
*/
static void
_bwire_res_lane_cb(void* ptr_v, u3_noun nun)
{
  u3_bwire_res* res_u = (u3_bwire_res*)ptr_v;
  if ( (c3y == res_u->brg_u->liv_o) && (c3n == res_u->don_o) ) {
    u3_weak las = u3r_at(7, nun);
    if ( (u3_none != las) && (u3_nul != las) ) {
      u3_noun cur = las;
      while ( c3y == u3du(cur) ) {
        u3_noun lan = u3h(cur);
        u3_noun tag, val;
        if ( (c3y == u3r_cell(lan, &tag, &val)) && (c3n == tag) ) {
          c3_d lan_d = 0;
          if ( (c3y == u3r_safe_chub(val, &lan_d)) && (0 == (lan_d >> 48)) ) {
            c3_h pip_h = (c3_h)lan_d;
            c3_s por_s = (c3_s)(lan_d >> 32);
            if ( 0 == pip_h ) pip_h = 0x7f000001u;
            if ( (0 != por_s) &&
                 (0xffffffffu != pip_h) &&
                 ((c3y == u3_Host.ops_u.net) || (0x7f000001u == pip_h)) )
            {
              memset(&res_u->inf_u.addr, 0, sizeof(res_u->inf_u.addr));
              res_u->inf_u.addr.sin_family      = AF_INET;
              res_u->inf_u.addr.sin_addr.s_addr = htonl(pip_h);
              res_u->inf_u.addr.sin_port        = htons(por_s);
              res_u->inf_u.has_addr             = 1;
              break;
            }
          }
        }
        cur = u3t(cur);
      }
    }
  }
  u3z(nun);
  c3_o sat_o = (c3y == res_u->nky_o)
               ? (res_u->inf_u.has_key ? c3y : c3n)
               : (res_u->inf_u.has_addr ? c3y : c3n);
  c3_o ok_o  = ((c3y == res_u->brg_u->liv_o) && (c3y == sat_o)) ? c3y : c3n;
  _bwire_res_done(res_u, ok_o);
}

static void
_bwire_res_start_addr(u3_bwire_res* res_u)
{
  if ( (0 == res_u->inf_u.ship[1]) && (res_u->inf_u.ship[0] < 256) ) {
    c3_o has_o = _bwire_czar_addr((c3_y)res_u->inf_u.ship[0],
                                  &res_u->inf_u.addr);
    res_u->inf_u.has_addr = (c3y == has_o) ? 1 : 0;
    c3_o ok_o = (c3y == res_u->nky_o)
                ? (res_u->inf_u.has_key ? c3y : c3n)
                : (res_u->inf_u.has_addr ? c3y : c3n);
    _bwire_res_done(res_u, ok_o);
    return;
  }

  u3_noun who = u3i_chubs(2, res_u->inf_u.ship);
  u3_noun pax = u3nq(u3i_string("peers"),
                     u3dc("scot", c3__p, who),
                     u3i_string("forward-lane"),
                     u3_nul);
  u3_pier_peek_last(res_u->brg_u->pir_u, u3nc(u3_nul, u3_nul), c3__ax, u3_nul,
                    pax, res_u, _bwire_res_lane_cb);
}

static void
_bwire_res_rift_cb(void* ptr_v, u3_noun nun)
{
  u3_bwire_res* res_u = (u3_bwire_res*)ptr_v;
  if ( (c3n == res_u->brg_u->liv_o) || (c3y == res_u->don_o) ) {
    u3z(nun);
    _bwire_res_done(res_u, c3n);
    return;
  }

  u3_weak res   = u3r_at(7, nun);
  c3_h    ryf_h = 0;
  c3_o    ok_o  = (u3_none != res) ? u3r_safe_half(res, &ryf_h) : c3n;
  u3z(nun);

  if ( c3n == ok_o ) {
    _bwire_res_done(res_u, c3n);
    return;
  }
  res_u->inf_u.rift = ryf_h;

  if ( c3n == res_u->nad_o ) {
    _bwire_res_done(res_u, res_u->inf_u.has_key ? c3y : c3n);
    return;
  }

  _bwire_res_start_addr(res_u);
}

static void
_bwire_res_deed_cb(void* ptr_v, u3_noun nun)
{
  u3_bwire_res* res_u = (u3_bwire_res*)ptr_v;
  if ( (c3n == res_u->brg_u->liv_o) || (c3y == res_u->don_o) ) {
    u3z(nun);
    _bwire_res_done(res_u, c3n);
    return;
  }

  u3_weak res = u3r_at(7, nun);
  u3_noun lyf, pas, sig;
  c3_h    lyf_h = 0;
  if ( (u3_none != res) &&
       (c3y == u3r_trel(res, &lyf, &pas, &sig)) &&
       (c3y == u3r_safe_half(lyf, &lyf_h)) &&
       (c3y == u3ud(pas)) )
  {
    c3_y mag_y = (c3_y)u3r_byte(0, pas);
    c3_w met_w = u3r_met(3, pas);
    if ( (('b' == mag_y) || ('c' == mag_y)) &&
         (met_w > 33u) &&
         (('c' == mag_y) || (met_w <= 65u)) )
    {
      res_u->inf_u.life    = lyf_h;
      res_u->inf_u.has_key = 1;
      u3r_bytes(33, 32, res_u->inf_u.cry_pub, pas);
    }
  }
  u3z(nun);

  if ( !res_u->inf_u.has_key ) {
    _bwire_res_done(res_u, c3n);
    return;
  }

  u3_noun who = u3i_chubs(2, res_u->inf_u.ship);
  u3_noun pax = u3nc(u3dc("scot", c3__p, who), u3_nul);
  u3_pier_peek_last(res_u->brg_u->pir_u, u3nc(u3_nul, u3_nul), c3__j,
                    u3i_string("rift"), pax, res_u, _bwire_res_rift_cb);
}

static void
_bwire_res_life_cb(void* ptr_v, u3_noun nun)
{
  u3_bwire_res* res_u = (u3_bwire_res*)ptr_v;
  if ( (c3n == res_u->brg_u->liv_o) || (c3y == res_u->don_o) ) {
    u3z(nun);
    _bwire_res_done(res_u, c3n);
    return;
  }

  u3_weak res   = u3r_at(7, nun);
  c3_h    lyf_h = 0;
  c3_o    ok_o  = (u3_none != res) ? u3r_safe_half(res, &lyf_h) : c3n;
  u3z(nun);

  if ( (c3n == ok_o) || (0 == lyf_h) ) {
    _bwire_res_done(res_u, c3n);
    return;
  }

  u3_noun who = u3i_chubs(2, res_u->inf_u.ship);
  u3_noun pax = u3nt(u3dc("scot", c3__p, who),
                     u3dc("scot", c3__ud, u3i_word(lyf_h)),
                     u3_nul);
  u3_pier_peek_last(res_u->brg_u->pir_u, u3nc(u3_nul, u3_nul), c3__j,
                    u3i_string("deed"), pax, res_u, _bwire_res_deed_cb);
}

/* _bwire_resolve_peer(): asynchronously scry Jael life/deed/rift when
**   [need_key_o] is c3y and direct Ames forward-lane when [need_addr_o] is c3y.
*/
static void
_bwire_resolve_peer(void* ctx_v, const c3_d ship[2],
                    c3_o need_key_o, c3_o need_addr_o,
                    u3_bwire_resolve_cb cb_f, void* req_v)
{
  u3_bwire_brg* brg_u = (u3_bwire_brg*)ctx_v;
  if ( !brg_u || (c3n == brg_u->liv_o) || !brg_u->pir_u ) {
    cb_f(req_v, c3n, NULL);
    return;
  }

  u3_bwire_res* res_u = c3_calloc(sizeof(*res_u));
  res_u->brg_u          = brg_u;
  brg_u->ref_w++;
  res_u->inf_u.ship[0]  = ship[0];
  res_u->inf_u.ship[1]  = ship[1];
  res_u->inf_u.has_key  = 0;
  res_u->inf_u.has_addr = 0;
  res_u->cb_f           = cb_f;
  res_u->req_v          = req_v;
  res_u->nky_o          = need_key_o;
  res_u->nad_o          = need_addr_o;
  res_u->don_o          = c3n;

  res_u->nex_u = brg_u->res_u;
  if ( brg_u->res_u ) brg_u->res_u->pre_u = res_u;
  brg_u->res_u = res_u;

  if ( c3n == need_key_o ) {
    if ( c3y == need_addr_o ) {
      _bwire_res_start_addr(res_u);
    }
    else {
      _bwire_res_done(res_u, c3y);
    }
    return;
  }

  u3_noun who = u3i_chubs(2, ship);
  u3_noun pax = u3nc(u3dc("scot", c3__p, who), u3_nul);
  u3_pier_peek_last(brg_u->pir_u, u3nc(u3_nul, u3_nul), c3__j,
                    u3i_string("life"), pax, res_u, _bwire_res_life_cb);
}

/* u3_bwire_pier_start(): start the opt-in async blob wire endpoint for [pir_u].
*/
void
u3_bwire_pier_start(u3_pier* pir_u)
{
  if ( !pir_u || !pir_u->lob_u || pir_u->bwi_u ) return;
  if ( c3n == u3_Host.ops_u.bwi_o ) return;

  u3_bwire_brg* brg_u = c3_calloc(sizeof(*brg_u));
  brg_u->pir_u = pir_u;
  brg_u->liv_o = c3y;
  brg_u->ref_w = 1;

  u3_bwire_cfg cfg_u;
  memset(&cfg_u, 0, sizeof(cfg_u));
  cfg_u.our_ship[0] = pir_u->who_d[0];
  cfg_u.our_ship[1] = pir_u->who_d[1];
  cfg_u.has_our_key = 0;

  u3_bwire_ops ops_u;
  memset(&ops_u, 0, sizeof(ops_u));
  ops_u.ctx_v           = brg_u;
  ops_u.send_udp        = _bwire_send_udp;
  ops_u.udp_queue_bytes = _bwire_udp_queue_bytes;
  ops_u.resolve_peer    = _bwire_resolve_peer;
  ops_u.refresh_keys    = _bwire_refresh_keys;

  pir_u->bwi_u = u3_bwire_open(u3L, pir_u->lob_u, &cfg_u, &ops_u);
  if ( !pir_u->bwi_u ) {
    c3_free(brg_u);
    return;
  }

  _bwire_refresh_keys(brg_u);
}

/* u3_bwire_pier_stop(): drain pending resolves and tear down [pir_u->bwi_u].
*/
void
u3_bwire_pier_stop(u3_pier* pir_u)
{
  if ( !pir_u || !pir_u->bwi_u ) return;

  u3_bwire*     bwi_u = pir_u->bwi_u;
  u3_bwire_brg* brg_u = (u3_bwire_brg*)u3_bwire_ctx(bwi_u);
  pir_u->bwi_u        = 0;

  if ( brg_u ) {
    brg_u->liv_o = c3n;
    brg_u->pir_u = NULL;
  }

  //  mark endpoint closing before draining pending resolves so resolve
  //  callbacks take the teardown branch instead of reporting ERR_PKI
  //
  u3_bwire_close(bwi_u);

  if ( brg_u ) {
    while ( brg_u->res_u ) {
      u3_bwire_res* res_u = brg_u->res_u;
      _bwire_res_unlink(res_u);
      res_u->don_o = c3y;
      res_u->cb_f(res_u->req_v, c3n, NULL);
    }
    _bwire_brg_unref(brg_u);
  }
}
