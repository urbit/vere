/// @file

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "vere.h"
#include "blob.h"
#include "blob/bao.h"
#include "blob/wire.h"
#include "urcrypt.h"
#include "openssl/evp.h"

#include <arpa/inet.h>
#include <dirent.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(cond) do { \
  if ( !(cond) ) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    exit(1); \
  } \
} while (0)

static void
_rm_rf(const char* p)
{
  struct stat sb;
  if ( 0 != lstat(p, &sb) ) return;
  if ( S_ISDIR(sb.st_mode) ) {
    DIR* d = opendir(p);
    if ( d ) {
      struct dirent* e;
      while ( (e = readdir(d)) != NULL ) {
        if ( !strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") ) continue;
        char sub[1024];
        snprintf(sub, sizeof(sub), "%s/%s", p, e->d_name);
        _rm_rf(sub);
      }
      closedir(d);
    }
    rmdir(p);
  }
  else {
    unlink(p);
  }
}

static uint64_t
_xorshift(uint64_t* s)
{
  uint64_t x = *s;
  x ^= x << 13;
  x ^= x >> 7;
  x ^= x << 17;
  *s = x;
  return x;
}

static int
_cmp_u64(const void* a, const void* b)
{
  uint64_t x = *(const uint64_t*)a;
  uint64_t y = *(const uint64_t*)b;
  return (x > y) - (x < y);
}

/* _test_kdf(): derive [olen] bytes via BLAKE3 derive_key mode.
*/
static void
_test_kdf(const char* dom, const uint8_t* in, size_t ilen,
          uint8_t* out, size_t olen)
{
  uint8_t iv[32];
  for ( size_t i = 0; i < 8u; i++ ) {
    c3_etch_half(iv + i * 4u, u3_bao_b3_iv[i]);
  }
  uint8_t dk[32];
  urcrypt_blake3_hash(strlen(dom), (uint8_t*)dom, iv, 32, 32, dk);
  urcrypt_blake3_hash(ilen, (uint8_t*)in, dk, 64, olen, out);
}

/* _test_seal(): seal a test wire packet with ChaCha20-Poly1305.
*/
static void
_test_seal(const uint8_t key[32], uint32_t dir, uint64_t pno,
           const uint8_t* aad, size_t alen,
           const uint8_t* pt, size_t plen,
           uint8_t* ct, uint8_t tag[16])
{
  uint8_t nonce[12];
  c3_etch_half(nonce,     dir);
  c3_etch_chub(nonce + 4, pno);

  EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
  CHECK(ctx != NULL);
  int     ao = 0, o1 = 0, o2 = 0;
  uint8_t dummy[16];
  CHECK(1 == EVP_EncryptInit_ex(ctx, EVP_chacha20_poly1305(), NULL, NULL, NULL));
  CHECK(1 == EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_SET_IVLEN, 12, NULL));
  CHECK(1 == EVP_EncryptInit_ex(ctx, NULL, NULL, key, nonce));
  CHECK(1 == EVP_EncryptUpdate(ctx, NULL, &ao, aad, (int)alen));
  if ( plen > 0 ) CHECK(1 == EVP_EncryptUpdate(ctx, ct, &o1, pt, (int)plen));
  CHECK(1 == EVP_EncryptFinal_ex(ctx, (plen > 0) ? (ct + o1) : dummy, &o2));
  CHECK(1 == EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_GET_TAG, 16, tag));
  EVP_CIPHER_CTX_free(ctx);
}

/* _test_framing_and_kdf(): check Ames/Fine demux disjointness and BLAKE3 KDF KAT.
*/
static void
_test_framing_and_kdf(void)
{
  //  official BLAKE3 derive_key vector for 0-byte input
  //
  uint8_t out[32], exp[32];
  CHECK(c3y == u3_blob_unhex(
    "2cc39783c223154fea8dfb7c1b1660f2ac2dcbd1c1de8277b0b0dd39b7e50d7d", exp));
  _test_kdf("BLAKE3 2019-12-27 16:29:52 test vectors context", NULL, 0, out, 32);
  CHECK(0 == memcmp(out, exp, 32));

  //  valid wire header matches for types 1..7 only
  //
  uint8_t pkt[32];
  memset(pkt, 0, sizeof(pkt));
  pkt[0] = U3_BWIRE_VER;
  c3_etch_half(pkt + 4, U3_BWIRE_COOKIE);
  for ( uint8_t ty = 1; ty <= 7; ty++ ) {
    pkt[1] = ty;
    CHECK(c3y == u3_bwire_is_pkt(pkt, sizeof(pkt)));
  }
  pkt[1] = 0;
  CHECK(c3n == u3_bwire_is_pkt(pkt, sizeof(pkt)));
  pkt[1] = 8;
  CHECK(c3n == u3_bwire_is_pkt(pkt, sizeof(pkt)));
  pkt[1] = 1;
  pkt[2] = 1;
  CHECK(c3n == u3_bwire_is_pkt(pkt, sizeof(pkt)));
  pkt[2] = 0;

  //  legacy Ames, Fine, and Mesa packets always have byte 0 bits 0-1 == 0
  //  and must never be misclassified even if bytes 4..7 equal U3_BWIRE_COOKIE
  //
  pkt[1] = 1;
  const uint8_t ames_b0[] = { 0x00, 0x04, 0x08, 0x10, 0x20, 0xfc };
  for ( size_t i = 0; i < sizeof(ames_b0); i++ ) {
    pkt[0] = ames_b0[i];
    CHECK(c3n == u3_bwire_is_pkt(pkt, sizeof(pkt)));
  }

  //  truncated packet must fail
  //
  pkt[0] = U3_BWIRE_VER;
  CHECK(c3n == u3_bwire_is_pkt(pkt, 15));

  printf("  [PASS] Framing demux disjointness and BLAKE3 derive_key KAT\n");
}

/* _udp_node_t: loopback UDP test node with async PKI directory.
*/
typedef struct _udp_node_t {
  uv_loop_t*          loop;
  uv_udp_t            sock;
  struct sockaddr_in  addr;
  u3_blob*            lob;
  u3_bwire*           bw;
  c3_d                ship[2];
  uint8_t             cry_seed[32];
  uint8_t             cry_pub[32];
  uint32_t            life;
  uint32_t            rift;

  struct _udp_node_t* peers[4];
  int                 npeers;

  bool                done;
  u3_bwire_err_e      done_err;
  uint8_t             done_rot[32];
  uint64_t            done_len;

  bool                drop_all_tx;
  bool                drop_all_rx;
  uint64_t            tx_pkts;
  uint64_t            rx_pkts;
  uint64_t            resolve_calls;
  c3_o                last_need_key;
  c3_o                last_need_addr;
  uint8_t             last_open_pkt[256];
  size_t              last_open_len;
} _udp_node_t;

typedef struct {
  uv_udp_send_t req;
  uint8_t*      buf;
} _udp_send_t;

static void
_udp_send_cb(uv_udp_send_t* req, int status)
{
  (void)status;
  _udp_send_t* s = (_udp_send_t*)req->data;
  c3_free(s->buf);
  c3_free(s);
}

static void
_node_send_udp(void* ctx_v, const struct sockaddr_in* dst_u,
               const c3_y* buf_y, size_t len_i)
{
  _udp_node_t* n = (_udp_node_t*)ctx_v;
  n->tx_pkts++;
  if ( (256 == len_i) && (1 == buf_y[1]) ) {
    memcpy(n->last_open_pkt, buf_y, 256);
    n->last_open_len = 256;
  }
  if ( n->drop_all_tx ) return;

  _udp_send_t* s = c3_malloc(sizeof(*s));
  s->buf      = c3_malloc(len_i);
  memcpy(s->buf, buf_y, len_i);
  s->req.data = s;

  uv_buf_t b = uv_buf_init((char*)s->buf, (unsigned int)len_i);
  if ( 0 != uv_udp_send(&s->req, &n->sock, &b, 1,
                        (const struct sockaddr*)dst_u, _udp_send_cb) )
  {
    c3_free(s->buf);
    c3_free(s);
  }
}

static size_t
_node_udp_q(void* ctx_v)
{
  _udp_node_t* n = (_udp_node_t*)ctx_v;
  return n->sock.send_queue_size;
}

typedef struct {
  uv_timer_t          tim;
  _udp_node_t*        node;
  c3_d                ship[2];
  u3_bwire_resolve_cb cb;
  void*               req_v;
} _async_res_t;

static void
_async_res_close_cb(uv_handle_t* h)
{
  c3_free(h->data);
}

static void
_async_res_cb(uv_timer_t* t)
{
  _async_res_t* r = (_async_res_t*)t->data;
  _udp_node_t*  n = r->node;

  u3_bwire_peer_info inf;
  memset(&inf, 0, sizeof(inf));
  inf.has_key  = 0;
  inf.has_addr = 0;
  c3_o ok = c3n;

  for ( int i = 0; i < n->npeers; i++ ) {
    _udp_node_t* p = n->peers[i];
    if ( (p->ship[0] == r->ship[0]) && (p->ship[1] == r->ship[1]) ) {
      inf.ship[0]  = p->ship[0];
      inf.ship[1]  = p->ship[1];
      inf.life     = p->life;
      inf.rift     = p->rift;
      memcpy(inf.cry_pub, p->cry_pub, 32);
      inf.addr     = p->addr;
      inf.has_key  = 1;
      inf.has_addr = 1;
      ok           = c3y;
      break;
    }
  }

  r->cb(r->req_v, ok, (c3y == ok) ? &inf : NULL);
  uv_close((uv_handle_t*)&r->tim, _async_res_close_cb);
}

static void
_node_resolve(void* ctx_v, const c3_d ship[2],
              c3_o need_key_o, c3_o need_addr_o,
              u3_bwire_resolve_cb cb_f, void* req_v)
{
  _udp_node_t* n = (_udp_node_t*)ctx_v;
  n->resolve_calls++;
  n->last_need_key  = need_key_o;
  n->last_need_addr = need_addr_o;

  _async_res_t* r = c3_calloc(sizeof(*r));
  r->node    = n;
  r->ship[0] = ship[0];
  r->ship[1] = ship[1];
  r->cb      = cb_f;
  r->req_v   = req_v;
  uv_timer_init(n->loop, &r->tim);
  r->tim.data = r;
  uv_timer_start(&r->tim, _async_res_cb, 1, 0);
}

static void
_node_pull_done(void* ctx_v, c3_d xfer_id, u3_bwire_err_e err_e,
                const c3_y rot_y[32], c3_d len_d)
{
  (void)xfer_id;
  _udp_node_t* n = (_udp_node_t*)ctx_v;
  n->done     = true;
  n->done_err = err_e;
  memcpy(n->done_rot, rot_y, 32);
  n->done_len = len_d;
}

static void
_udp_alloc_cb(uv_handle_t* h, size_t sug, uv_buf_t* buf)
{
  (void)h; (void)sug;
  buf->base = c3_malloc(2048);
  buf->len  = 2048;
}

static void
_udp_recv_cb(uv_udp_t* h, ssize_t nread, const uv_buf_t* buf,
             const struct sockaddr* addr, unsigned flags)
{
  (void)flags;
  _udp_node_t* n = (_udp_node_t*)h->data;
  if ( (nread > 0) && addr && (AF_INET == addr->sa_family) ) {
    n->rx_pkts++;
    if ( !n->drop_all_rx ) {
      u3_bwire_on_udp(n->bw, (const struct sockaddr_in*)addr,
                      (const c3_y*)buf->base, (size_t)nread);
    }
  }
  c3_free(buf->base);
}

static void
_node_init(_udp_node_t* n, uv_loop_t* loop, const char* dir,
           uint64_t ship_lo, uint8_t seed_byte, uint32_t idle_ms)
{
  memset(n, 0, sizeof(*n));
  n->loop    = loop;
  n->ship[0] = ship_lo;
  n->life    = 1;
  n->rift    = 0;
  memset(n->cry_seed, seed_byte, 32);
  uint8_t exp_sec[64];
  urcrypt_ed_luck(n->cry_seed, n->cry_pub, exp_sec);

  n->lob = u3_blob_open(dir, "king");
  CHECK(n->lob);

  CHECK(0 == uv_udp_init(loop, &n->sock));
  n->sock.data = n;

  struct sockaddr_in bind_addr;
  memset(&bind_addr, 0, sizeof(bind_addr));
  bind_addr.sin_family      = AF_INET;
  bind_addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  bind_addr.sin_port        = 0;
  CHECK(0 == uv_udp_bind(&n->sock, (const struct sockaddr*)&bind_addr, 0));

  int slen = sizeof(n->addr);
  CHECK(0 == uv_udp_getsockname(&n->sock, (struct sockaddr*)&n->addr, &slen));
  int buf_sz = 2 * 1024 * 1024;
  uv_send_buffer_size((uv_handle_t*)&n->sock, &buf_sz);
  uv_recv_buffer_size((uv_handle_t*)&n->sock, &buf_sz);
  CHECK(0 == uv_udp_recv_start(&n->sock, _udp_alloc_cb, _udp_recv_cb));

  u3_bwire_cfg cfg;
  memset(&cfg, 0, sizeof(cfg));
  cfg.our_ship[0]     = n->ship[0];
  cfg.our_ship[1]     = n->ship[1];
  cfg.our_life        = n->life;
  cfg.our_rift        = n->rift;
  memcpy(cfg.our_cry_sek, n->cry_seed, 32);
  cfg.has_our_key     = 1;
  cfg.rx_window_vus   = 32;
  cfg.idle_timeout_ms = idle_ms;
  cfg.tick_ms         = 2;

  u3_bwire_ops ops;
  memset(&ops, 0, sizeof(ops));
  ops.ctx_v           = n;
  ops.send_udp        = _node_send_udp;
  ops.udp_queue_bytes = _node_udp_q;
  ops.resolve_peer    = _node_resolve;
  ops.on_pull_done    = _node_pull_done;

  n->bw = u3_bwire_open(loop, n->lob, &cfg, &ops);
  CHECK(n->bw);
  CHECK(n == u3_bwire_ctx(n->bw));
}

static void
_node_close(_udp_node_t* n)
{
  u3_bwire_close(n->bw);
  uv_udp_recv_stop(&n->sock);
  uv_close((uv_handle_t*)&n->sock, NULL);
  u3_blob_close(n->lob);
}

typedef struct {
  bool fired;
  bool closed;
} _wait_tim_t;

static void
_wait_tim_cb(uv_timer_t* t)
{
  ((_wait_tim_t*)t->data)->fired = true;
}

static void
_wait_close_cb(uv_handle_t* h)
{
  ((_wait_tim_t*)h->data)->closed = true;
}

static void
_run_until(uv_loop_t* loop, volatile bool* flag, uint64_t timeout_ms)
{
  _wait_tim_t w = { false, false };
  uv_timer_t  t;
  uv_timer_init(loop, &t);
  t.data = &w;
  uv_timer_start(&t, _wait_tim_cb, timeout_ms, 0);
  while ( !(*flag) ) {
    uv_run(loop, UV_RUN_ONCE);
    if ( w.fired && !(*flag) ) {
      fprintf(stderr, "FAIL: _run_until timed out after %" PRIu64 " ms\n", timeout_ms);
      exit(1);
    }
  }
  uv_timer_stop(&t);
  uv_close((uv_handle_t*)&t, _wait_close_cb);
  while ( !w.closed ) {
    uv_run(loop, UV_RUN_ONCE);
  }
}

static void
_run_ms(uv_loop_t* loop, uint64_t ms)
{
  _wait_tim_t w = { false, false };
  uv_timer_t  t;
  uv_timer_init(loop, &t);
  t.data = &w;
  uv_timer_start(&t, _wait_tim_cb, ms, 0);
  while ( !w.fired ) {
    uv_run(loop, UV_RUN_ONCE);
  }
  uv_timer_stop(&t);
  uv_close((uv_handle_t*)&t, _wait_close_cb);
  while ( !w.closed ) {
    uv_run(loop, UV_RUN_ONCE);
  }
}

/* _test_udp_e2e_sizes(): real UDP transfers across 8 edge sizes plus local hit.
*/
static void
_test_udp_e2e_sizes(const char* root)
{
  uv_loop_t loop;
  uv_loop_init(&loop);

  char d_a[512], d_b[512];
  snprintf(d_a, sizeof(d_a), "%s/e2e-a", root);
  snprintf(d_b, sizeof(d_b), "%s/e2e-b", root);

  _udp_node_t a, b;
  _node_init(&a, &loop, d_a, 0, 0x11, 10000);
  _node_init(&b, &loop, d_b, 1, 0x22, 10000);
  a.peers[a.npeers++] = &b;
  b.peers[b.npeers++] = &a;

  const size_t sizes[] = {
    0, 1, 1024, 65536, 65537, 524288, 2 * 1024 * 1024, 8 * 1024 * 1024 + 73
  };
  const size_t ns = sizeof(sizes) / sizeof(sizes[0]);

  for ( size_t i = 0; i < ns; i++ ) {
    size_t   len = sizes[i];
    uint8_t* dat = len ? c3_malloc(len) : NULL;
    for ( size_t k = 0; k < len; k++ ) {
      dat[k] = (uint8_t)((k * 73u + i * 29u + 7u) & 0xffu);
    }

    uint8_t rot[32];
    CHECK(c3y == u3_blob_put_bytes(a.lob, dat, len, rot));

    bool use_azimuth = (0 == (i & 1u));
    u3_bwire_grant_out g;
    u3_bwire_err_e     gerr = U3_BWIRE_OK;
    CHECK(c3y == u3_bwire_grant(a.bw, rot,
                                use_azimuth ? b.ship : NULL,
                                b.rift, 600, &g, &gerr));
    CHECK(U3_BWIRE_OK == gerr);

    u3_bwire_pull_req req;
    memset(&req, 0, sizeof(req));
    req.peer_ship[0] = a.ship[0];
    req.peer_ship[1] = a.ship[1];
    req.peer_life    = a.life;
    req.peer_rift    = a.rift;
    req.auth_mode    = use_azimuth ? U3_BWIRE_AUTH_AZIMUTH : U3_BWIRE_AUTH_TICKET;
    req.has_addr     = use_azimuth ? 0 : 1;
    req.addr         = a.addr;
    memcpy(req.grant_id, g.grant_id, 16);
    memcpy(req.ticket,   g.ticket,   32);
    memcpy(req.rot_y,    rot,        32);
    req.len_d        = len;

    b.done = false;
    u3_bwire_err_e err = U3_BWIRE_OK;
    c3_d tid = u3_bwire_pull(b.bw, &req, &err);
    CHECK((0 != tid) && (U3_BWIRE_OK == err));

    _run_until(&loop, &b.done, 15000);
    CHECK(U3_BWIRE_OK == b.done_err);
    CHECK(b.done_len == len);
    CHECK(0 == memcmp(b.done_rot, rot, 32));

    c3_d got_len = 0;
    CHECK(c3y == u3_blob_has(b.lob, rot, &got_len));
    CHECK(got_len == len);

    if ( len > 0 ) {
      uint8_t* rbuf = c3_malloc(len);
      CHECK(c3y == u3_blob_read_range(b.lob, rot, 0, rbuf, len));
      CHECK(0 == memcmp(rbuf, dat, len));
      c3_free(rbuf);
    }

    //  local hit on the last blob must complete with 0 packets sent
    //
    if ( i + 1 == ns ) {
      uint64_t tx_before = a.tx_pkts;
      b.done = false;
      tid = u3_bwire_pull(b.bw, &req, &err);
      CHECK((0 != tid) && (U3_BWIRE_OK == err));
      _run_until(&loop, &b.done, 5000);
      CHECK(U3_BWIRE_OK == b.done_err);
      CHECK(a.tx_pkts == tx_before);
    }

    c3_free(dat);
  }

  //  verify an idle endpoint keeps the libuv loop completely quiescent
  //
  {
    uv_loop_t iloop;
    uv_loop_init(&iloop);
    u3_bwire_cfg icfg;
    memset(&icfg, 0, sizeof(icfg));
    icfg.has_our_key = 0;
    u3_bwire_ops iops;
    memset(&iops, 0, sizeof(iops));
    u3_bwire* ibw = u3_bwire_open(&iloop, a.lob, &icfg, &iops);
    CHECK(ibw != NULL);
    CHECK(0 == uv_loop_alive(&iloop));
    u3_bwire_close(ibw);
    uv_run(&iloop, UV_RUN_DEFAULT);
    uv_loop_close(&iloop);
  }

  _node_close(&a);
  _node_close(&b);
  uv_run(&loop, UV_RUN_DEFAULT);
  uv_loop_close(&loop);
  printf("  [PASS] Real UDP E2E (Azimuth PKI + wildcard Ticket, %zu sizes 0 B..8 MiB, 0-pkt local hit)\n", ns);
}

/* _test_security_and_grants(): peer scoping, downgrade, scry flood, rollback,
**   replay, expiry, active TTL survival, revoke, and blackhole timeout.
*/
static void
_test_security_and_grants(const char* root)
{
  uv_loop_t loop;
  uv_loop_init(&loop);

  char d_a[512], d_b[512], d_c[512];
  snprintf(d_a, sizeof(d_a), "%s/sec-a", root);
  snprintf(d_b, sizeof(d_b), "%s/sec-b", root);
  snprintf(d_c, sizeof(d_c), "%s/sec-c", root);

  //  a is ~bud (2), b is ~zod (0), c is ~nec (1)
  //
  _udp_node_t a, b, c;
  _node_init(&a, &loop, d_a, 2, 0x41, 600);
  _node_init(&b, &loop, d_b, 0, 0x42, 600);
  _node_init(&c, &loop, d_c, 1, 0x43, 600);
  a.peers[a.npeers++] = &b;
  a.peers[a.npeers++] = &c;
  b.peers[b.npeers++] = &a;
  c.peers[c.npeers++] = &a;

  size_t   len = 4 * 1024 * 1024;
  uint8_t* dat = c3_malloc(len);
  for ( size_t i = 0; i < len; i++ ) dat[i] = (uint8_t)(i ^ 0xa5u);

  uint8_t rot[32];
  CHECK(c3y == u3_blob_put_bytes(a.lob, dat, len, rot));

  //  grant scoped specifically to ~zod (ship 0)
  //
  u3_bwire_grant_out g;
  CHECK(c3y == u3_bwire_grant(a.bw, rot, b.ship, b.rift, 600, &g, NULL));

  //  1. peer-scoped grant must reject AUTH_TICKET downgrade even from ~zod
  //
  {
    uint64_t tx0 = a.tx_pkts;
    u3_bwire_pull_req req;
    memset(&req, 0, sizeof(req));
    req.peer_ship[0] = a.ship[0];
    req.peer_life    = a.life;
    req.peer_rift    = a.rift;
    req.auth_mode    = U3_BWIRE_AUTH_TICKET;
    req.has_addr     = 1;
    req.addr         = a.addr;
    memcpy(req.grant_id, g.grant_id, 16);
    memcpy(req.ticket,   g.ticket,   32);
    memcpy(req.rot_y,    rot,        32);
    req.len_d        = len;
    c3_d tid = u3_bwire_pull(b.bw, &req, NULL);
    CHECK(0 != tid);
    _run_ms(&loop, 40);
    CHECK(a.tx_pkts == tx0);
    CHECK(c3y == u3_bwire_cancel(b.bw, tid));
  }

  //  2. wrong peer (~nec) attempting ~zod-scoped grant gets 0 packets and 0 scries
  //
  {
    uint64_t tx0  = a.tx_pkts;
    uint64_t res0 = a.resolve_calls;
    u3_bwire_pull_req req;
    memset(&req, 0, sizeof(req));
    req.peer_ship[0] = a.ship[0];
    req.peer_life    = a.life;
    req.peer_rift    = a.rift;
    req.auth_mode    = U3_BWIRE_AUTH_AZIMUTH;
    req.has_addr     = 1;
    req.addr         = a.addr;
    memcpy(req.grant_id, g.grant_id, 16);
    memcpy(req.ticket,   g.ticket,   32);
    memcpy(req.rot_y,    rot,        32);
    req.len_d        = len;
    c3_d tid = u3_bwire_pull(c.bw, &req, NULL);
    CHECK(0 != tid);
    _run_ms(&loop, 40);
    CHECK(a.tx_pkts == tx0);
    CHECK(a.resolve_calls == res0);
    CHECK(c3y == u3_bwire_cancel(c.bw, tid));
  }

  //  3. forged ticket on AUTH_AZIMUTH triggers 0 response packets and 0 PKI scries
  //
  {
    uint64_t tx0  = a.tx_pkts;
    uint64_t res0 = a.resolve_calls;
    u3_bwire_pull_req req;
    memset(&req, 0, sizeof(req));
    req.peer_ship[0] = a.ship[0];
    req.peer_life    = a.life;
    req.peer_rift    = a.rift;
    req.auth_mode    = U3_BWIRE_AUTH_AZIMUTH;
    req.has_addr     = 1;
    req.addr         = a.addr;
    memcpy(req.grant_id, g.grant_id, 16);
    memcpy(req.ticket,   g.ticket,   32);
    req.ticket[0]   ^= 0xff;
    memcpy(req.rot_y,    rot,        32);
    req.len_d        = len;
    c3_d tid = u3_bwire_pull(b.bw, &req, NULL);
    CHECK(0 != tid);
    _run_ms(&loop, 40);
    CHECK(a.tx_pkts == tx0);
    CHECK(a.resolve_calls == res0);
    CHECK(c3y == u3_bwire_cancel(b.bw, tid));
  }

  //  4. old-life rollback: peer directory has b.life == 2, b sends life == 1
  //
  {
    uint64_t tx0 = a.tx_pkts;
    b.life = 2;
    u3_bwire_pull_req req;
    memset(&req, 0, sizeof(req));
    req.peer_ship[0] = a.ship[0];
    req.peer_life    = a.life;
    req.peer_rift    = a.rift;
    req.auth_mode    = U3_BWIRE_AUTH_AZIMUTH;
    req.has_addr     = 1;
    req.addr         = a.addr;
    memcpy(req.grant_id, g.grant_id, 16);
    memcpy(req.ticket,   g.ticket,   32);
    memcpy(req.rot_y,    rot,        32);
    req.len_d        = len;
    c3_d tid = u3_bwire_pull(b.bw, &req, NULL);
    CHECK(0 != tid);
    _run_ms(&loop, 40);
    CHECK(a.tx_pkts == tx0);
    CHECK(c3y == u3_bwire_cancel(b.bw, tid));
    b.life = 1;
  }

  //  5. mid-transfer grant revocation aborts active transfer cleanly
  //
  {
    u3_bwire_pull_req req;
    memset(&req, 0, sizeof(req));
    req.peer_ship[0] = a.ship[0];
    req.peer_life    = a.life;
    req.peer_rift    = a.rift;
    req.auth_mode    = U3_BWIRE_AUTH_AZIMUTH;
    req.has_addr     = 1;
    req.addr         = a.addr;
    memcpy(req.grant_id, g.grant_id, 16);
    memcpy(req.ticket,   g.ticket,   32);
    memcpy(req.rot_y,    rot,        32);
    req.len_d        = len;

    b.done = false;
    c3_d tid = u3_bwire_pull(b.bw, &req, NULL);
    CHECK(0 != tid);

    //  poll until active (no stack timer UAF or fixed-ms startup race)
    //
    uint64_t w0 = uv_hrtime();
    while ( !b.done ) {
      uv_run(&loop, UV_RUN_ONCE);
      u3_bwire_xfer_info xi;
      if ( (c3y == u3_bwire_get_xfer(b.bw, tid, &xi)) &&
           (U3_BWIRE_ST_ACTIVE == xi.state) )
      {
        break;
      }
      CHECK((uv_hrtime() - w0) < 3000000000ULL);
    }
    CHECK(!b.done);
    CHECK(c3y == u3_bwire_revoke(a.bw, g.grant_id));

    _run_until(&loop, &b.done, 5000);
    CHECK(U3_BWIRE_ERR_REVOKED == b.done_err);
    CHECK(c3n == u3_blob_has(b.lob, rot, NULL));
  }

  //  6. expired grant rejects new PULL_OPEN, and blackholed peer times out
  //
  {
    u3_bwire_grant_out gs;
    CHECK(c3y == u3_bwire_grant(a.bw, rot, NULL, 0, 1, &gs, NULL));
    _run_ms(&loop, 1100);

    uint64_t tx0 = a.tx_pkts;
    u3_bwire_pull_req req;
    memset(&req, 0, sizeof(req));
    req.peer_ship[0] = a.ship[0];
    req.auth_mode    = U3_BWIRE_AUTH_TICKET;
    req.has_addr     = 1;
    req.addr         = a.addr;
    memcpy(req.grant_id, gs.grant_id, 16);
    memcpy(req.ticket,   gs.ticket,   32);
    memcpy(req.rot_y,    rot,         32);
    req.len_d        = len;
    c3_d tid = u3_bwire_pull(b.bw, &req, NULL);
    CHECK(0 != tid);
    _run_ms(&loop, 40);
    CHECK(a.tx_pkts == tx0);
    CHECK(c3y == u3_bwire_cancel(b.bw, tid));

    //  blackholed peer times out cleanly
    //
    CHECK(c3y == u3_bwire_grant(a.bw, rot, NULL, 0, 60, &gs, NULL));
    memcpy(req.grant_id, gs.grant_id, 16);
    memcpy(req.ticket,   gs.ticket,   32);
    a.drop_all_tx = true;
    b.done = false;
    tid = u3_bwire_pull(b.bw, &req, NULL);
    CHECK(0 != tid);
    _run_until(&loop, &b.done, 6000);
    CHECK(U3_BWIRE_ERR_TIMEOUT == b.done_err);
    a.drop_all_tx = false;
  }

  //  7. replay of a completed PULL_OPEN sends 0 packets
  //
  {
    uint8_t small[1024];
    memset(small, 0x33, sizeof(small));
    uint8_t srot[32];
    CHECK(c3y == u3_blob_put_bytes(a.lob, small, sizeof(small), srot));

    u3_bwire_grant_out sg;
    CHECK(c3y == u3_bwire_grant(a.bw, srot, b.ship, b.rift, 600, &sg, NULL));

    u3_bwire_pull_req req;
    memset(&req, 0, sizeof(req));
    req.peer_ship[0] = a.ship[0];
    req.peer_life    = a.life;
    req.peer_rift    = a.rift;
    req.auth_mode    = U3_BWIRE_AUTH_AZIMUTH;
    req.has_addr     = 1;
    req.addr         = a.addr;
    memcpy(req.grant_id, sg.grant_id, 16);
    memcpy(req.ticket,   sg.ticket,   32);
    memcpy(req.rot_y,    srot,        32);
    req.len_d        = sizeof(small);

    b.done          = false;
    b.last_open_len = 0;
    CHECK(0 != u3_bwire_pull(b.bw, &req, NULL));
    _run_until(&loop, &b.done, 5000);
    CHECK(U3_BWIRE_OK == b.done_err);
    CHECK(256 == b.last_open_len);

    _run_ms(&loop, 20);
    uint64_t tx0 = a.tx_pkts;
    u3_bwire_on_udp(a.bw, &b.addr, b.last_open_pkt, 256);
    _run_ms(&loop, 20);
    CHECK(a.tx_pkts == tx0);
  }

  //  8. active transfer survives grant TTL expiry once opened
  //
  {
    uv_loop_t tloop;
    uv_loop_init(&tloop);
    char ta[512], tb[512];
    snprintf(ta, sizeof(ta), "%s/ttl-a", root);
    snprintf(tb, sizeof(tb), "%s/ttl-b", root);
    _udp_node_t na, nb;
    _node_init(&na, &tloop, ta, 30, 0x71, 6000);
    _node_init(&nb, &tloop, tb, 31, 0x72, 6000);

    size_t   mlen = 2 * 1024 * 1024;
    uint8_t* mdat = c3_malloc(mlen);
    for ( size_t i = 0; i < mlen; i++ ) mdat[i] = (uint8_t)(i * 11u + 3u);
    uint8_t mrot[32];
    CHECK(c3y == u3_blob_put_bytes(na.lob, mdat, mlen, mrot));

    u3_bwire_grant_out mg;
    CHECK(c3y == u3_bwire_grant(na.bw, mrot, NULL, 0, 1, &mg, NULL));

    u3_bwire_pull_req req;
    memset(&req, 0, sizeof(req));
    req.peer_ship[0] = na.ship[0];
    req.auth_mode    = U3_BWIRE_AUTH_TICKET;
    req.has_addr     = 1;
    req.addr         = na.addr;
    memcpy(req.grant_id, mg.grant_id, 16);
    memcpy(req.ticket,   mg.ticket,   32);
    memcpy(req.rot_y,    mrot,        32);
    req.len_d        = mlen;

    nb.done = false;
    c3_d mtid = u3_bwire_pull(nb.bw, &req, NULL);
    CHECK(0 != mtid);

    //  wait until active, then pause TX past the 1 s grant TTL before resuming
    //
    uint64_t w0 = uv_hrtime();
    while ( !nb.done ) {
      uv_run(&tloop, UV_RUN_ONCE);
      u3_bwire_xfer_info xi;
      if ( (c3y == u3_bwire_get_xfer(nb.bw, mtid, &xi)) &&
           (U3_BWIRE_ST_ACTIVE == xi.state) )
      {
        break;
      }
      CHECK((uv_hrtime() - w0) < 3000000000ULL);
    }
    CHECK(!nb.done);
    na.drop_all_tx = true;
    _run_ms(&tloop, 1150);
    na.drop_all_tx = false;
    _run_until(&tloop, &nb.done, 10000);
    CHECK(U3_BWIRE_OK == nb.done_err);

    //  9. revoke AFTER grant TTL expiry still halts active TX session
    //
    {
      size_t   rlen = 4 * 1024 * 1024;
      uint8_t* rdat = c3_malloc(rlen);
      for ( size_t i = 0; i < rlen; i++ ) rdat[i] = (uint8_t)(i * 19u + 7u);
      uint8_t rrot[32];
      CHECK(c3y == u3_blob_put_bytes(na.lob, rdat, rlen, rrot));

      u3_bwire_grant_out rg;
      CHECK(c3y == u3_bwire_grant(na.bw, rrot, NULL, 0, 1, &rg, NULL));

      u3_bwire_pull_req rreq;
      memset(&rreq, 0, sizeof(rreq));
      rreq.peer_ship[0] = na.ship[0];
      rreq.auth_mode    = U3_BWIRE_AUTH_TICKET;
      rreq.has_addr     = 1;
      rreq.addr         = na.addr;
      memcpy(rreq.grant_id, rg.grant_id, 16);
      memcpy(rreq.ticket,   rg.ticket,   32);
      memcpy(rreq.rot_y,    rrot,        32);
      rreq.len_d        = rlen;

      nb.done = false;
      c3_d rtid = u3_bwire_pull(nb.bw, &rreq, NULL);
      CHECK(0 != rtid);

      uint64_t rw0 = uv_hrtime();
      while ( !nb.done ) {
        uv_run(&tloop, UV_RUN_ONCE);
        u3_bwire_xfer_info xi;
        if ( (c3y == u3_bwire_get_xfer(nb.bw, rtid, &xi)) &&
             (U3_BWIRE_ST_ACTIVE == xi.state) )
        {
          break;
        }
        CHECK((uv_hrtime() - rw0) < 3000000000ULL);
      }
      CHECK(!nb.done);
      na.drop_all_tx = true;
      _run_ms(&tloop, 1150);
      na.drop_all_tx = false;
      //  force grant expiry purge via an expired grant lookup, then revoke
      //
      CHECK(256 == nb.last_open_len);
      u3_bwire_on_udp(na.bw, &nb.addr, nb.last_open_pkt, 256);
      CHECK(c3y == u3_bwire_revoke(na.bw, rg.grant_id));
      _run_until(&tloop, &nb.done, 5000);
      CHECK(U3_BWIRE_ERR_REVOKED == nb.done_err);
      c3_free(rdat);
    }

    c3_free(mdat);
    _node_close(&na);
    _node_close(&nb);
    uv_run(&tloop, UV_RUN_DEFAULT);
    uv_loop_close(&tloop);
  }

  c3_free(dat);
  _node_close(&a);
  _node_close(&b);
  _node_close(&c);
  uv_run(&loop, UV_RUN_DEFAULT);
  uv_loop_close(&loop);
  printf("  [PASS] Security: peer-scope downgrade, ~zod, 0-scry forged ticket, rollback, revoke, replay, timeout\n");
}

/* _test_byzantine_and_ctrl(): valid-AEAD tampered PROOF, tampered DATA, and
**   untrusted CANCEL reason sanitization.
*/
typedef struct {
  u3_bwire*          bw_b;
  struct sockaddr_in addr_a;
  uint8_t            ticket[32];
  uint8_t            rot[32];
  uint64_t           blen;
  uint8_t            key_s2r[32];
  uint64_t           sid;
  int                mode;
  bool               done;
  u3_bwire_err_e     err;
} _evil_t;

static void
_evil_send(void* ctx_v, const struct sockaddr_in* dst,
           const c3_y* buf, size_t len)
{
  (void)dst;
  _evil_t* ev = (_evil_t*)ctx_v;
  if ( len < 16 ) return;
  uint8_t type = buf[1];
  if ( 1 == type ) {
    ev->sid = c3_sift_chub((c3_y*)(buf + 8));
    const uint8_t* eb_pub = buf + 80;
    uint8_t ea_sec[32], ea_pub[32], ss_eph[32], ss_sta[32];
    memset(ea_sec, 0x99, 32);
    memset(ss_sta, 0, 32);

    EVP_PKEY* sk = EVP_PKEY_new_raw_private_key(EVP_PKEY_X25519, NULL, ea_sec, 32);
    EVP_PKEY* pk = EVP_PKEY_new_raw_public_key(EVP_PKEY_X25519, NULL, eb_pub, 32);
    size_t plen = 32, olen = 32;
    CHECK(1 == EVP_PKEY_get_raw_public_key(sk, ea_pub, &plen));
    EVP_PKEY_CTX* dctx = EVP_PKEY_CTX_new(sk, NULL);
    CHECK(1 == EVP_PKEY_derive_init(dctx));
    CHECK(1 == EVP_PKEY_derive_set_peer(dctx, pk));
    CHECK(1 == EVP_PKEY_derive(dctx, ss_eph, &olen));
    EVP_PKEY_CTX_free(dctx);
    EVP_PKEY_free(pk);
    EVP_PKEY_free(sk);

    uint8_t kbuf[168], km[64];
    memcpy(kbuf, ss_eph, 32);
    memcpy(kbuf + 32, ss_sta, 32);
    memcpy(kbuf + 64, ev->ticket, 32);
    c3_etch_chub(kbuf + 96, ev->sid);
    memcpy(kbuf + 104, eb_pub, 32);
    memcpy(kbuf + 136, ea_pub, 32);
    _test_kdf("ubt-v1-sess", kbuf, sizeof(kbuf), km, 64);
    memcpy(ev->key_s2r, km, 32);

    uint8_t ack[120], pt[56];
    memset(ack, 0, sizeof(ack));
    memset(pt,  0, sizeof(pt));
    ack[0] = U3_BWIRE_VER;
    ack[1] = 2;
    c3_etch_half(ack + 4, U3_BWIRE_COOKIE);
    c3_etch_chub(ack + 8, ev->sid);
    memcpy(ack + 16, ea_pub, 32);
    c3_etch_chub(pt,      ev->blen);
    c3_etch_half(pt + 8,  1);
    c3_etch_half(pt + 12, U3_BAO_VU_SIZE);
    memcpy(pt + 16, ev->rot, 32);
    pt[48] = 1;
    _test_seal(ev->key_s2r, 1, 0, ack, 48, pt, 56, ack + 48, ack + 104);
    u3_bwire_on_udp(ev->bw_b, &ev->addr_a, ack, sizeof(ack));
  }
  else if ( 3 == type ) {
    if ( 0 == ev->mode ) {
      //  valid-AEAD tampered PROOF
      //
      uint8_t pkt[32 + 32 + 16], pt[32];
      memset(pkt, 0, sizeof(pkt));
      pkt[0] = U3_BWIRE_VER;
      pkt[1] = 4;
      c3_etch_half(pkt + 4, U3_BWIRE_COOKIE);
      c3_etch_chub(pkt + 8, ev->sid);
      c3_etch_chub(pkt + 16, 1);
      c3_etch_half(pkt + 24, 0);
      pkt[28] = 1;
      pkt[29] = 0;
      memcpy(pt, ev->rot, 32);
      pt[0] ^= 0x01;
      _test_seal(ev->key_s2r, 1, 1, pkt, 32, pt, 32, pkt + 32, pkt + 64);
      u3_bwire_on_udp(ev->bw_b, &ev->addr_a, pkt, sizeof(pkt));
    }
    else if ( 1 == ev->mode ) {
      //  valid PROOF followed by valid-AEAD tampered DATA
      //
      uint8_t ppkt[32 + 32 + 16];
      memset(ppkt, 0, sizeof(ppkt));
      ppkt[0] = U3_BWIRE_VER;
      ppkt[1] = 4;
      c3_etch_half(ppkt + 4, U3_BWIRE_COOKIE);
      c3_etch_chub(ppkt + 8, ev->sid);
      c3_etch_chub(ppkt + 16, 1);
      c3_etch_half(ppkt + 24, 0);
      ppkt[28] = 1;
      ppkt[29] = 0;
      _test_seal(ev->key_s2r, 1, 1, ppkt, 32, ev->rot, 32, ppkt + 32, ppkt + 64);
      u3_bwire_on_udp(ev->bw_b, &ev->addr_a, ppkt, sizeof(ppkt));

      uint8_t dpkt[32 + 512 + 16], bad_dat[512];
      memset(dpkt, 0, sizeof(dpkt));
      memset(bad_dat, 0xee, sizeof(bad_dat));
      dpkt[0] = U3_BWIRE_VER;
      dpkt[1] = 5;
      c3_etch_half(dpkt + 4, U3_BWIRE_COOKIE);
      c3_etch_chub(dpkt + 8, ev->sid);
      c3_etch_chub(dpkt + 16, 2);
      c3_etch_half(dpkt + 24, 0);
      dpkt[28] = 0;
      c3_etch_short(dpkt + 30, 512);
      _test_seal(ev->key_s2r, 1, 2, dpkt, 32, bad_dat, 512,
                 dpkt + 32, dpkt + 32 + 512);
      u3_bwire_on_udp(ev->bw_b, &ev->addr_a, dpkt, sizeof(dpkt));
    }
    else if ( 2 == ev->mode ) {
      //  valid-AEAD CANCEL forging reason U3_BWIRE_ERR_CORRUPT must be sanitized
      //
      uint8_t cpkt[24 + 4 + 16], pt[4];
      memset(cpkt, 0, sizeof(cpkt));
      cpkt[0] = U3_BWIRE_VER;
      cpkt[1] = 6;
      c3_etch_half(cpkt + 4, U3_BWIRE_COOKIE);
      c3_etch_chub(cpkt + 8, ev->sid);
      c3_etch_chub(cpkt + 16, 1);
      c3_etch_half(pt, U3_BWIRE_ERR_CORRUPT);
      _test_seal(ev->key_s2r, 1, 1, cpkt, 24, pt, 4, cpkt + 24, cpkt + 28);
      u3_bwire_on_udp(ev->bw_b, &ev->addr_a, cpkt, sizeof(cpkt));
    }
    else {
      //  valid PROOF, out-of-range cidx=5 (0B) on 512B VU must be ignored,
      //  then genuine cidx=0 chunk completes the transfer cleanly
      //
      uint8_t ppkt[32 + 32 + 16];
      memset(ppkt, 0, sizeof(ppkt));
      ppkt[0] = U3_BWIRE_VER;
      ppkt[1] = 4;
      c3_etch_half(ppkt + 4, U3_BWIRE_COOKIE);
      c3_etch_chub(ppkt + 8, ev->sid);
      c3_etch_chub(ppkt + 16, 1);
      c3_etch_half(ppkt + 24, 0);
      ppkt[28] = 1;
      ppkt[29] = 0;
      _test_seal(ev->key_s2r, 1, 1, ppkt, 32, ev->rot, 32, ppkt + 32, ppkt + 64);
      u3_bwire_on_udp(ev->bw_b, &ev->addr_a, ppkt, sizeof(ppkt));

      uint8_t bad_c[32 + 16];
      memset(bad_c, 0, sizeof(bad_c));
      bad_c[0] = U3_BWIRE_VER;
      bad_c[1] = 5;
      c3_etch_half(bad_c + 4, U3_BWIRE_COOKIE);
      c3_etch_chub(bad_c + 8, ev->sid);
      c3_etch_chub(bad_c + 16, 2);
      c3_etch_half(bad_c + 24, 0);
      bad_c[28] = 5;
      c3_etch_short(bad_c + 30, 0);
      _test_seal(ev->key_s2r, 1, 2, bad_c, 32, NULL, 0, NULL, bad_c + 32);
      u3_bwire_on_udp(ev->bw_b, &ev->addr_a, bad_c, sizeof(bad_c));

      uint8_t dpkt[32 + 512 + 16], good_dat[512];
      memset(dpkt, 0, sizeof(dpkt));
      memset(good_dat, 0x42, sizeof(good_dat));
      dpkt[0] = U3_BWIRE_VER;
      dpkt[1] = 5;
      c3_etch_half(dpkt + 4, U3_BWIRE_COOKIE);
      c3_etch_chub(dpkt + 8, ev->sid);
      c3_etch_chub(dpkt + 16, 3);
      c3_etch_half(dpkt + 24, 0);
      dpkt[28] = 0;
      c3_etch_short(dpkt + 30, 512);
      _test_seal(ev->key_s2r, 1, 3, dpkt, 32, good_dat, 512,
                 dpkt + 32, dpkt + 32 + 512);
      u3_bwire_on_udp(ev->bw_b, &ev->addr_a, dpkt, sizeof(dpkt));
    }
  }
}

static void
_evil_done(void* ctx_v, c3_d id, u3_bwire_err_e err,
           const c3_y rot[32], c3_d len)
{
  (void)id; (void)rot; (void)len;
  _evil_t* ev = (_evil_t*)ctx_v;
  ev->done = true;
  ev->err  = err;
}

static void
_test_byzantine_and_ctrl(const char* root)
{
  for ( int mode = 0; mode < 4; mode++ ) {
    uv_loop_t loop;
    uv_loop_init(&loop);
    char db[512];
    snprintf(db, sizeof(db), "%s/byz-%d", root, mode);
    u3_blob* lb = u3_blob_open(db, "king");
    CHECK(lb);

    uint8_t real_dat[512];
    memset(real_dat, 0x42, sizeof(real_dat));
    uint8_t rot[32];
    u3_bao_vu_cv(real_dat, sizeof(real_dat), 0, true, rot);

    _evil_t ev;
    memset(&ev, 0, sizeof(ev));
    ev.addr_a.sin_family = AF_INET;
    ev.addr_a.sin_port   = htons(31337);
    memset(ev.ticket, 0xaa, 32);
    memcpy(ev.rot, rot, 32);
    ev.blen = sizeof(real_dat);
    ev.mode = mode;

    u3_bwire_cfg cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.our_ship[0]     = 1;
    cfg.has_our_key     = 0;
    cfg.idle_timeout_ms = 5000;
    cfg.tick_ms         = 2;

    u3_bwire_ops ops = {
      .ctx_v        = &ev,
      .send_udp     = _evil_send,
      .on_pull_done = _evil_done,
    };
    ev.bw_b = u3_bwire_open(&loop, lb, &cfg, &ops);

    u3_bwire_pull_req req;
    memset(&req, 0, sizeof(req));
    req.auth_mode = U3_BWIRE_AUTH_TICKET;
    req.has_addr  = 1;
    req.addr      = ev.addr_a;
    memset(req.grant_id, 0xbb, 16);
    memcpy(req.ticket, ev.ticket, 32);
    memcpy(req.rot_y,  rot,       32);
    req.len_d = sizeof(real_dat);

    CHECK(0 != u3_bwire_pull(ev.bw_b, &req, NULL));
    _run_until(&loop, &ev.done, 5000);

    if ( mode < 2 ) {
      CHECK(U3_BWIRE_ERR_CORRUPT == ev.err);
      CHECK(c3n == u3_blob_has(lb, rot, NULL));
    }
    else if ( 2 == mode ) {
      CHECK(U3_BWIRE_ERR_CANCELLED == ev.err);
      CHECK(c3n == u3_blob_has(lb, rot, NULL));
    }
    else {
      CHECK(U3_BWIRE_OK == ev.err);
      CHECK(c3y == u3_blob_has(lb, rot, NULL));
    }

    u3_bwire_close(ev.bw_b);
    uv_run(&loop, UV_RUN_DEFAULT);
    uv_loop_close(&loop);
    u3_blob_close(lb);
  }
  printf("  [PASS] Byzantine sender (tampered PROOF/DATA, out-of-range cidx, sanitized CANCEL)\n");
}

/* _test_sender_nat_rebind(): verify receiver follows sender NAT port change.
*/
typedef struct {
  u3_bwire*          bw_a;
  u3_bwire*          bw_b;
  struct sockaddr_in addr_a1;
  struct sockaddr_in addr_a2;
  struct sockaddr_in addr_b;
  uint64_t           a_pkts;
  bool               rebound;
  bool               b_used_new_port;
  bool               done;
  u3_bwire_err_e     err;
} _nat_t;

static void
_nat_send_a(void* ctx_v, const struct sockaddr_in* dst,
            const c3_y* buf, size_t len)
{
  (void)dst;
  _nat_t* nt = (_nat_t*)ctx_v;
  nt->a_pkts++;
  if ( nt->a_pkts >= 200 ) nt->rebound = true;
  const struct sockaddr_in* src = nt->rebound ? &nt->addr_a2 : &nt->addr_a1;
  u3_bwire_on_udp(nt->bw_b, src, buf, len);
}

static void
_nat_send_b(void* ctx_v, const struct sockaddr_in* dst,
            const c3_y* buf, size_t len)
{
  _nat_t* nt = (_nat_t*)ctx_v;
  if ( nt->rebound ) {
    //  drop packets still sent to the old pre-rebind port
    //
    if ( dst->sin_port != nt->addr_a2.sin_port ) return;
    nt->b_used_new_port = true;
  }
  u3_bwire_on_udp(nt->bw_a, &nt->addr_b, buf, len);
}

static void
_nat_done(void* ctx_v, c3_d id, u3_bwire_err_e err,
          const c3_y rot[32], c3_d len)
{
  (void)id; (void)rot; (void)len;
  _nat_t* nt = (_nat_t*)ctx_v;
  nt->done = true;
  nt->err  = err;
}

static void
_test_sender_nat_rebind(const char* root)
{
  uv_loop_t loop;
  uv_loop_init(&loop);

  char da[512], db[512];
  snprintf(da, sizeof(da), "%s/nat-a", root);
  snprintf(db, sizeof(db), "%s/nat-b", root);
  u3_blob* la = u3_blob_open(da, "king");
  u3_blob* lb = u3_blob_open(db, "king");
  CHECK(la && lb);

  size_t   len = 2 * 1024 * 1024;
  uint8_t* dat = c3_malloc(len);
  for ( size_t i = 0; i < len; i++ ) dat[i] = (uint8_t)(i * 13u + 9u);
  uint8_t rot[32];
  CHECK(c3y == u3_blob_put_bytes(la, dat, len, rot));

  _nat_t nt;
  memset(&nt, 0, sizeof(nt));
  nt.addr_a1.sin_family = AF_INET; nt.addr_a1.sin_port = htons(40001);
  nt.addr_a2.sin_family = AF_INET; nt.addr_a2.sin_port = htons(40002);
  nt.addr_b.sin_family  = AF_INET; nt.addr_b.sin_port  = htons(40003);

  u3_bwire_cfg cfg;
  memset(&cfg, 0, sizeof(cfg));
  cfg.has_our_key     = 0;
  cfg.rx_window_vus   = 32;
  cfg.idle_timeout_ms = 5000;
  cfg.tick_ms         = 2;

  u3_bwire_ops oa = { .ctx_v = &nt, .send_udp = _nat_send_a };
  u3_bwire_ops ob = { .ctx_v = &nt, .send_udp = _nat_send_b, .on_pull_done = _nat_done };

  cfg.our_ship[0] = 0;
  nt.bw_a = u3_bwire_open(&loop, la, &cfg, &oa);
  cfg.our_ship[0] = 1;
  nt.bw_b = u3_bwire_open(&loop, lb, &cfg, &ob);

  u3_bwire_grant_out g;
  CHECK(c3y == u3_bwire_grant(nt.bw_a, rot, NULL, 0, 600, &g, NULL));

  u3_bwire_pull_req req;
  memset(&req, 0, sizeof(req));
  req.auth_mode = U3_BWIRE_AUTH_TICKET;
  req.has_addr  = 1;
  req.addr      = nt.addr_a1;
  memcpy(req.grant_id, g.grant_id, 16);
  memcpy(req.ticket,   g.ticket,   32);
  memcpy(req.rot_y,    rot,        32);
  req.len_d = len;

  CHECK(0 != u3_bwire_pull(nt.bw_b, &req, NULL));
  _run_until(&loop, &nt.done, 15000);
  CHECK(U3_BWIRE_OK == nt.err);
  CHECK(nt.rebound && nt.b_used_new_port);

  u3_bwire_close(nt.bw_a);
  u3_bwire_close(nt.bw_b);
  uv_run(&loop, UV_RUN_DEFAULT);
  uv_loop_close(&loop);
  u3_blob_close(la);
  u3_blob_close(lb);
  c3_free(dat);
  printf("  [PASS] Sender-side NAT port rebind mid-transfer\n");
}

/* _test_droptail_ames_coexistence(): shared shallow drop-tail bottleneck with
**   a concurrent low-rate Ames probe stream.
*/
typedef struct _dt_pkt_t {
  struct _dt_pkt_t* next;
  uint64_t          deliver_us;
  uint64_t          sent_us;
  bool              is_probe;
  bool              to_b;
  size_t            len;
  uint8_t           buf[U3_BWIRE_MAX_PKT];
} _dt_pkt_t;

typedef struct {
  uv_loop_t*         loop;
  uv_timer_t         tim;
  uv_timer_t         probe_tim;
  u3_bwire*          bw_a;
  u3_bwire*          bw_b;
  struct sockaddr_in addr_a;
  struct sockaddr_in addr_b;
  uint64_t           one_way_us;
  uint64_t           bw_cap_bps;
  uint32_t           q_cap_pkts;
  uint32_t           q_depth;
  uint64_t           link_free_us;
  _dt_pkt_t*         q_head;
  _dt_pkt_t*         q_tail;
  uint64_t           probe_sent;
  uint64_t           probe_recv;
  uint64_t           probe_lat_max_us;
  bool               done;
  u3_bwire_err_e     err;
} _dt_sim_t;

typedef struct {
  _dt_sim_t* sim;
  bool       from_a;
} _dt_ep_t;

static void
_dt_enq(_dt_sim_t* sim, bool to_b, bool is_probe,
        const uint8_t* buf, size_t len)
{
  uint64_t now = uv_hrtime() / 1000ULL;
  if ( to_b ) {
    if ( sim->q_depth >= sim->q_cap_pkts ) {
      return;
    }
    if ( sim->link_free_us < now ) sim->link_free_us = now;
    uint64_t ser = ((uint64_t)len * 1000000ULL) / sim->bw_cap_bps;
    sim->link_free_us += ser;
    sim->q_depth++;
  }

  _dt_pkt_t* p = c3_malloc(sizeof(*p));
  p->next       = NULL;
  p->sent_us    = now;
  p->deliver_us = (to_b ? sim->link_free_us : now) + sim->one_way_us;
  p->is_probe   = is_probe;
  p->to_b       = to_b;
  p->len        = len;
  if ( buf && (len > 0) ) memcpy(p->buf, buf, len);

  if ( !sim->q_head || (p->deliver_us < sim->q_head->deliver_us) ) {
    p->next     = sim->q_head;
    sim->q_head = p;
    if ( !sim->q_tail ) sim->q_tail = p;
  }
  else {
    _dt_pkt_t* cur = sim->q_head;
    while ( cur->next && (cur->next->deliver_us <= p->deliver_us) ) cur = cur->next;
    p->next   = cur->next;
    cur->next = p;
    if ( !p->next ) sim->q_tail = p;
  }
}

static void
_dt_send(void* ctx_v, const struct sockaddr_in* dst,
         const c3_y* buf, size_t len)
{
  (void)dst;
  _dt_ep_t* ep = (_dt_ep_t*)ctx_v;
  _dt_enq(ep->sim, ep->from_a, false, buf, len);
}

static void
_dt_probe_cb(uv_timer_t* t)
{
  _dt_sim_t* sim = (_dt_sim_t*)t->data;
  sim->probe_sent++;
  _dt_enq(sim, true, true, NULL, 128);
}

static void
_dt_tick_cb(uv_timer_t* t)
{
  _dt_sim_t* sim = (_dt_sim_t*)t->data;
  uint64_t   now = uv_hrtime() / 1000ULL;
  while ( sim->q_head && (sim->q_head->deliver_us <= now) ) {
    _dt_pkt_t* p = sim->q_head;
    sim->q_head  = p->next;
    if ( !sim->q_head ) sim->q_tail = NULL;
    if ( p->to_b && (sim->q_depth > 0) ) sim->q_depth--;

    if ( p->is_probe ) {
      sim->probe_recv++;
      uint64_t lat = (now > p->sent_us) ? (now - p->sent_us) : 0;
      if ( lat > sim->probe_lat_max_us ) sim->probe_lat_max_us = lat;
    }
    else if ( p->to_b ) {
      u3_bwire_on_udp(sim->bw_b, &sim->addr_a, p->buf, p->len);
    }
    else {
      u3_bwire_on_udp(sim->bw_a, &sim->addr_b, p->buf, p->len);
    }
    c3_free(p);
  }
}

static void
_dt_done(void* ctx_v, c3_d id, u3_bwire_err_e err,
         const c3_y rot[32], c3_d len)
{
  (void)id; (void)rot; (void)len;
  _dt_ep_t* ep = (_dt_ep_t*)ctx_v;
  ep->sim->done = true;
  ep->sim->err  = err;
}

static void
_test_droptail_ames_coexistence(const char* root)
{
  uv_loop_t loop;
  uv_loop_init(&loop);

  char da[512], db[512];
  snprintf(da, sizeof(da), "%s/dt-a", root);
  snprintf(db, sizeof(db), "%s/dt-b", root);
  u3_blob* la = u3_blob_open(da, "king");
  u3_blob* lb = u3_blob_open(db, "king");
  CHECK(la && lb);

  size_t   len = 2 * 1024 * 1024;
  uint8_t* dat = c3_malloc(len);
  for ( size_t i = 0; i < len; i++ ) dat[i] = (uint8_t)(i * 29u + 3u);
  uint8_t rot[32];
  CHECK(c3y == u3_blob_put_bytes(la, dat, len, rot));

  _dt_sim_t sim;
  memset(&sim, 0, sizeof(sim));
  sim.loop       = &loop;
  sim.one_way_us = 20000ULL;
  sim.bw_cap_bps = (20ULL * 1000000ULL) / 8ULL;
  sim.q_cap_pkts = 48u;
  sim.addr_a.sin_family = AF_INET; sim.addr_a.sin_port = htons(11001);
  sim.addr_b.sin_family = AF_INET; sim.addr_b.sin_port = htons(11002);

  _dt_ep_t ea = { .sim = &sim, .from_a = true };
  _dt_ep_t eb = { .sim = &sim, .from_a = false };

  u3_bwire_cfg cfg;
  memset(&cfg, 0, sizeof(cfg));
  cfg.has_our_key     = 0;
  cfg.rx_window_vus   = 32;
  cfg.idle_timeout_ms = 15000;
  cfg.tick_ms         = 1;

  u3_bwire_ops oa = { .ctx_v = &ea, .send_udp = _dt_send };
  u3_bwire_ops ob = { .ctx_v = &eb, .send_udp = _dt_send, .on_pull_done = _dt_done };

  cfg.our_ship[0] = 0;
  sim.bw_a = u3_bwire_open(&loop, la, &cfg, &oa);
  cfg.our_ship[0] = 1;
  sim.bw_b = u3_bwire_open(&loop, lb, &cfg, &ob);

  uv_timer_init(&loop, &sim.tim);
  sim.tim.data = &sim;
  uv_timer_start(&sim.tim, _dt_tick_cb, 1, 1);

  uv_timer_init(&loop, &sim.probe_tim);
  sim.probe_tim.data = &sim;
  uv_timer_start(&sim.probe_tim, _dt_probe_cb, 25, 25);

  u3_bwire_grant_out g;
  CHECK(c3y == u3_bwire_grant(sim.bw_a, rot, NULL, 0, 600, &g, NULL));

  u3_bwire_pull_req req;
  memset(&req, 0, sizeof(req));
  req.auth_mode = U3_BWIRE_AUTH_TICKET;
  req.has_addr  = 1;
  req.addr      = sim.addr_a;
  memcpy(req.grant_id, g.grant_id, 16);
  memcpy(req.ticket,   g.ticket,   32);
  memcpy(req.rot_y,    rot,        32);
  req.len_d = len;

  CHECK(0 != u3_bwire_pull(sim.bw_b, &req, NULL));
  _run_until(&loop, &sim.done, 25000);
  CHECK(U3_BWIRE_OK == sim.err);

  uv_timer_stop(&sim.probe_tim);
  uv_close((uv_handle_t*)&sim.probe_tim, NULL);
  uv_timer_stop(&sim.tim);
  uv_close((uv_handle_t*)&sim.tim, NULL);
  while ( sim.q_head ) {
    _dt_pkt_t* p = sim.q_head;
    sim.q_head   = p->next;
    c3_free(p);
  }
  u3_bwire_close(sim.bw_a);
  u3_bwire_close(sim.bw_b);
  uv_run(&loop, UV_RUN_DEFAULT);
  uv_loop_close(&loop);
  u3_blob_close(la);
  u3_blob_close(lb);
  c3_free(dat);

  //  at least 75% of Ames probes must traverse the shared 48-pkt bottleneck
  //
  CHECK(sim.probe_sent >= 10);
  CHECK(sim.probe_recv * 4 >= sim.probe_sent * 3);
  printf("  [PASS] Drop-tail 20Mbps/48-pkt bottleneck + Ames probes (%" PRIu64 "/%" PRIu64 " delivered, max_lat=%" PRIu64 "ms)\n",
         sim.probe_recv, sim.probe_sent, (uint64_t)(sim.probe_lat_max_us / 1000ULL));
}

/* _test_async_responsiveness(): transfer plus 5 stalled pulls on one loop.
*/
typedef struct {
  uv_timer_t tim;
  uint64_t   last_us;
  uint64_t   deltas[2000];
  size_t     ndeltas;
} _jitter_t;

static void
_jitter_cb(uv_timer_t* t)
{
  _jitter_t* j   = (_jitter_t*)t->data;
  uint64_t   now = uv_hrtime() / 1000ULL;
  if ( (j->last_us > 0) && (j->ndeltas < 2000) ) {
    uint64_t d = (now > j->last_us) ? (now - j->last_us) : 0;
    j->deltas[j->ndeltas++] = (d > 5000ULL) ? (d - 5000ULL) : 0;
  }
  j->last_us = now;
}

static void
_test_async_responsiveness(const char* root, bool strict_bench)
{
  uv_loop_t loop;
  uv_loop_init(&loop);

  char d_a[512], d_b[512];
  snprintf(d_a, sizeof(d_a), "%s/async-a", root);
  snprintf(d_b, sizeof(d_b), "%s/async-b", root);

  _udp_node_t a, b;
  _node_init(&a, &loop, d_a, 20, 0x51, 10000);
  _node_init(&b, &loop, d_b, 21, 0x52, 10000);
  a.peers[a.npeers++] = &b;
  b.peers[b.npeers++] = &a;

  size_t   len = strict_bench ? (32 * 1024 * 1024) : (8 * 1024 * 1024);
  uint8_t* dat = c3_malloc(len);
  for ( size_t i = 0; i < len; i++ ) dat[i] = (uint8_t)((i * 37u) & 0xffu);

  uint8_t rot[32];
  CHECK(c3y == u3_blob_put_bytes(a.lob, dat, len, rot));

  u3_bwire_grant_out g;
  CHECK(c3y == u3_bwire_grant(a.bw, rot, NULL, 0, 600, &g, NULL));

  struct sockaddr_in dead_addr = a.addr;
  dead_addr.sin_port = htons(1);
  c3_d dead_ids[5];
  for ( int i = 0; i < 5; i++ ) {
    u3_bwire_pull_req dr;
    memset(&dr, 0, sizeof(dr));
    dr.peer_ship[0] = 99 + (uint64_t)i;
    dr.auth_mode    = U3_BWIRE_AUTH_TICKET;
    dr.has_addr     = 1;
    dr.addr         = dead_addr;
    memcpy(dr.grant_id, g.grant_id, 16);
    memcpy(dr.ticket,   g.ticket,   32);
    memcpy(dr.rot_y,    rot,        32);
    dr.len_d        = len;
    dead_ids[i]     = u3_bwire_pull(b.bw, &dr, NULL);
    CHECK(0 != dead_ids[i]);
  }

  _jitter_t jit;
  memset(&jit, 0, sizeof(jit));
  uv_timer_init(&loop, &jit.tim);
  jit.tim.data = &jit;
  uv_timer_start(&jit.tim, _jitter_cb, 5, 5);

  u3_bwire_pull_req req;
  memset(&req, 0, sizeof(req));
  req.peer_ship[0] = a.ship[0];
  req.peer_life    = a.life;
  req.peer_rift    = a.rift;
  req.auth_mode    = U3_BWIRE_AUTH_AZIMUTH;
  req.has_addr     = 1;
  req.addr         = a.addr;
  memcpy(req.grant_id, g.grant_id, 16);
  memcpy(req.ticket,   g.ticket,   32);
  memcpy(req.rot_y,    rot,        32);
  req.len_d        = len;

  b.done = false;
  uint64_t t0 = uv_hrtime();
  c3_d tid = u3_bwire_pull(b.bw, &req, NULL);
  CHECK(0 != tid);

  _run_until(&loop, &b.done, 30000);
  uint64_t dt_us = (uv_hrtime() - t0) / 1000ULL;

  uv_timer_stop(&jit.tim);
  uv_close((uv_handle_t*)&jit.tim, NULL);
  CHECK(U3_BWIRE_OK == b.done_err);

  for ( int i = 0; i < 5; i++ ) {
    u3_bwire_cancel(b.bw, dead_ids[i]);
  }

  uint64_t p50 = 0, p99 = 0, pmax = 0;
  if ( jit.ndeltas > 0 ) {
    qsort(jit.deltas, jit.ndeltas, sizeof(uint64_t), _cmp_u64);
    p50  = jit.deltas[jit.ndeltas / 2];
    p99  = jit.deltas[(jit.ndeltas * 99) / 100];
    pmax = jit.deltas[jit.ndeltas - 1];
  }
  double mbps = ((double)len / (1024.0 * 1024.0)) / ((double)dt_us / 1e6);
  printf("  [PASS] Async %zu MiB + 5 stalled peers: %.1f MiB/s (%.2f s), jitter p50=%" PRIu64 "us p99=%" PRIu64 "us max=%" PRIu64 "us\n",
         len >> 20, mbps, (double)dt_us / 1e6, p50, p99, pmax);
  if ( strict_bench ) {
    CHECK(p99 < 15000ULL);
  }

  c3_free(dat);
  _node_close(&a);
  _node_close(&b);
  uv_run(&loop, UV_RUN_DEFAULT);
  uv_loop_close(&loop);
}

/* _test_wan_cc_benchmark(): simulated WAN latency, loss, and reordering.
*/
typedef struct _sim_pkt_t {
  struct _sim_pkt_t* next;
  uint64_t           deliver_us;
  bool               to_b;
  size_t             len;
  uint8_t            buf[U3_BWIRE_MAX_PKT];
} _sim_pkt_t;

typedef struct {
  uv_loop_t*         loop;
  uv_timer_t         tim;
  u3_bwire*          bw_a;
  u3_bwire*          bw_b;
  struct sockaddr_in addr_a;
  struct sockaddr_in addr_b;
  uint64_t           one_way_us;
  uint32_t           loss_ppm;
  uint32_t           reorder_ppm;
  uint64_t           bw_cap_bps;
  uint64_t           link_free_us;
  uint64_t           rng;
  _sim_pkt_t*        q_head;
  _sim_pkt_t*        q_tail;
  uint64_t           sent_pkts;
  uint64_t           dropped_pkts;
  bool               done;
  u3_bwire_err_e     done_err;
} _wan_sim_t;

typedef struct {
  _wan_sim_t* sim;
  bool        from_a;
} _wan_ep_t;

static void
_wan_send(void* ctx_v, const struct sockaddr_in* dst_u,
          const c3_y* buf_y, size_t len_i)
{
  (void)dst_u;
  _wan_ep_t*  ep  = (_wan_ep_t*)ctx_v;
  _wan_sim_t* sim = ep->sim;

  sim->sent_pkts++;
  if ( (sim->loss_ppm > 0) &&
       ((_xorshift(&sim->rng) % 1000000ULL) < sim->loss_ppm) )
  {
    sim->dropped_pkts++;
    return;
  }

  uint64_t now = uv_hrtime() / 1000ULL;
  uint64_t ser = 0;
  if ( sim->bw_cap_bps > 0 ) {
    ser = ((uint64_t)len_i * 1000000ULL) / sim->bw_cap_bps;
    if ( sim->link_free_us < now ) sim->link_free_us = now;
    sim->link_free_us += ser;
  }
  uint64_t base = (sim->bw_cap_bps > 0) ? sim->link_free_us : now;
  uint64_t jit  = 0;
  if ( (sim->reorder_ppm > 0) &&
       ((_xorshift(&sim->rng) % 1000000ULL) < sim->reorder_ppm) )
  {
    jit = 5000ULL + (_xorshift(&sim->rng) % 15000ULL);
  }

  _sim_pkt_t* p = c3_malloc(sizeof(*p));
  p->next       = NULL;
  p->deliver_us = base + sim->one_way_us + jit;
  p->to_b       = ep->from_a;
  p->len        = len_i;
  memcpy(p->buf, buf_y, len_i);

  if ( !sim->q_head || (p->deliver_us < sim->q_head->deliver_us) ) {
    p->next     = sim->q_head;
    sim->q_head = p;
    if ( !sim->q_tail ) sim->q_tail = p;
  }
  else {
    _sim_pkt_t* cur = sim->q_head;
    while ( cur->next && (cur->next->deliver_us <= p->deliver_us) ) {
      cur = cur->next;
    }
    p->next   = cur->next;
    cur->next = p;
    if ( !p->next ) sim->q_tail = p;
  }
}

static void
_wan_tick(uv_timer_t* t)
{
  _wan_sim_t* sim = (_wan_sim_t*)t->data;
  uint64_t    now = uv_hrtime() / 1000ULL;
  while ( sim->q_head && (sim->q_head->deliver_us <= now) ) {
    _sim_pkt_t* p = sim->q_head;
    sim->q_head   = p->next;
    if ( !sim->q_head ) sim->q_tail = NULL;
    if ( p->to_b ) {
      u3_bwire_on_udp(sim->bw_b, &sim->addr_a, p->buf, p->len);
    }
    else {
      u3_bwire_on_udp(sim->bw_a, &sim->addr_b, p->buf, p->len);
    }
    c3_free(p);
  }
}

static void
_wan_done(void* ctx_v, c3_d xfer_id, u3_bwire_err_e err_e,
          const c3_y rot_y[32], c3_d len_d)
{
  (void)xfer_id; (void)rot_y; (void)len_d;
  _wan_ep_t* ep     = (_wan_ep_t*)ctx_v;
  ep->sim->done     = true;
  ep->sim->done_err = err_e;
}

static void
_run_wan_case(const char* root, const char* label,
              size_t len, uint64_t rtt_ms, uint32_t loss_ppm,
              uint32_t reorder_ppm, uint64_t bw_mbps)
{
  uv_loop_t loop;
  uv_loop_init(&loop);

  char d_a[512], d_b[512];
  snprintf(d_a, sizeof(d_a), "%s/wan-a", root);
  snprintf(d_b, sizeof(d_b), "%s/wan-b", root);
  _rm_rf(d_a);
  _rm_rf(d_b);

  u3_blob* lob_a = u3_blob_open(d_a, "king");
  u3_blob* lob_b = u3_blob_open(d_b, "king");
  CHECK(lob_a && lob_b);

  uint8_t* dat = c3_malloc(len);
  for ( size_t i = 0; i < len; i++ ) dat[i] = (uint8_t)(i * 23u + 11u);
  uint8_t rot[32];
  CHECK(c3y == u3_blob_put_bytes(lob_a, dat, len, rot));

  _wan_sim_t sim;
  memset(&sim, 0, sizeof(sim));
  sim.loop        = &loop;
  sim.one_way_us  = (rtt_ms * 1000ULL) / 2ULL;
  sim.loss_ppm    = loss_ppm;
  sim.reorder_ppm = reorder_ppm;
  sim.bw_cap_bps  = (bw_mbps * 1000000ULL) / 8ULL;
  sim.rng         = 0x9e3779b97f4a7c15ULL;
  sim.addr_a.sin_family = AF_INET;
  sim.addr_a.sin_port   = htons(10001);
  sim.addr_b.sin_family = AF_INET;
  sim.addr_b.sin_port   = htons(10002);

  _wan_ep_t ep_a = { .sim = &sim, .from_a = true };
  _wan_ep_t ep_b = { .sim = &sim, .from_a = false };

  u3_bwire_cfg cfg;
  memset(&cfg, 0, sizeof(cfg));
  cfg.has_our_key     = 0;
  cfg.rx_window_vus   = 32;
  cfg.idle_timeout_ms = 20000;
  cfg.tick_ms         = 1;

  u3_bwire_ops ops_a = { .ctx_v = &ep_a, .send_udp = _wan_send };
  u3_bwire_ops ops_b = { .ctx_v = &ep_b, .send_udp = _wan_send, .on_pull_done = _wan_done };

  cfg.our_ship[0] = 0;
  sim.bw_a = u3_bwire_open(&loop, lob_a, &cfg, &ops_a);
  cfg.our_ship[0] = 1;
  sim.bw_b = u3_bwire_open(&loop, lob_b, &cfg, &ops_b);

  uv_timer_init(&loop, &sim.tim);
  sim.tim.data = &sim;
  uv_timer_start(&sim.tim, _wan_tick, 1, 1);

  u3_bwire_grant_out g;
  CHECK(c3y == u3_bwire_grant(sim.bw_a, rot, NULL, 0, 600, &g, NULL));

  u3_bwire_pull_req req;
  memset(&req, 0, sizeof(req));
  req.auth_mode = U3_BWIRE_AUTH_TICKET;
  req.has_addr  = 1;
  req.addr      = sim.addr_a;
  memcpy(req.grant_id, g.grant_id, 16);
  memcpy(req.ticket,   g.ticket,   32);
  memcpy(req.rot_y,    rot,        32);
  req.len_d = len;

  uint64_t t0 = uv_hrtime();
  c3_d rx_tid = u3_bwire_pull(sim.bw_b, &req, NULL);
  CHECK(0 != rx_tid);
  _run_until(&loop, &sim.done, 45000);
  uint64_t dt_us = (uv_hrtime() - t0) / 1000ULL;
  if ( U3_BWIRE_OK != sim.done_err ) {
    u3_bwire_xfer_info xi[8];
    size_t n_a = u3_bwire_list_xfers(sim.bw_a, xi, 8);
    fprintf(stderr, "WAN FAIL '%s': err=%s dt=%.2fs sent=%" PRIu64 " drop=%" PRIu64 " (tx_n=%zu)\n",
            label, u3_bwire_err_str(sim.done_err), (double)dt_us / 1e6,
            sim.sent_pkts, sim.dropped_pkts, n_a);
    for ( size_t k = 0; k < n_a; k++ ) {
      fprintf(stderr, "  tx[%zu]: st=%s err=%s vus=%u/%u sent=%" PRIu64 " retx=%" PRIu64 " cwnd=%" PRIu64 " bw=%" PRIu64 " srtt=%" PRIu64 "\n",
              k, u3_bwire_state_str(xi[k].state), u3_bwire_err_str(xi[k].err),
              xi[k].vus_done, xi[k].vus_total, xi[k].bytes_sent,
              xi[k].retransmits, xi[k].cwnd_pkts, xi[k].btl_bw_bytes_s, xi[k].srtt_us);
    }
    u3_bwire_xfer_info ri;
    if ( c3y == u3_bwire_get_xfer(sim.bw_b, rx_tid, &ri) ) {
      fprintf(stderr, "  rx: st=%s err=%s vus=%u/%u recv=%" PRIu64 "\n",
              u3_bwire_state_str(ri.state), u3_bwire_err_str(ri.err),
              ri.vus_done, ri.vus_total, ri.bytes_recv);
    }
  }
  CHECK(U3_BWIRE_OK == sim.done_err);

  u3_bwire_xfer_info tx_inf[4];
  size_t nt = u3_bwire_list_xfers(sim.bw_a, tx_inf, 4);
  uint64_t retx = (nt > 0) ? tx_inf[0].retransmits : 0;
  if ( (nt > 0) && (rtt_ms >= 40) ) {
    CHECK(tx_inf[0].srtt_us >= (rtt_ms * 750ULL));
  }

  double mb_s = ((double)len / (1024.0 * 1024.0)) / ((double)dt_us / 1e6);
  printf("  [PASS] WAN %-22s | %5.2f s | %6.2f MiB/s | pkts=%" PRIu64 " drop=%" PRIu64 " retx=%" PRIu64 "\n",
         label, (double)dt_us / 1e6, mb_s, sim.sent_pkts, sim.dropped_pkts, retx);
  fflush(stdout);

  uv_timer_stop(&sim.tim);
  uv_close((uv_handle_t*)&sim.tim, NULL);
  while ( sim.q_head ) {
    _sim_pkt_t* p = sim.q_head;
    sim.q_head    = p->next;
    c3_free(p);
  }
  u3_bwire_close(sim.bw_a);
  u3_bwire_close(sim.bw_b);
  uv_run(&loop, UV_RUN_DEFAULT);
  uv_loop_close(&loop);

  u3_blob_close(lob_a);
  u3_blob_close(lob_b);
  c3_free(dat);
}

static void
_test_wan_cc_benchmark(const char* root, bool full_bench)
{
  size_t len = full_bench ? (4 * 1024 * 1024) : (1 * 1024 * 1024);
  _run_wan_case(root, "40ms 2%loss 5%reord", len, 40, 20000, 50000, 200);
  if ( !full_bench ) {
    _run_wan_case(root, "100ms 0%loss 200Mbps", 2 * 1024 * 1024, 100, 0, 0, 200);
  }

  if ( full_bench ) {
    _run_wan_case(root, "100ms 1%loss 2%reord", 4 * 1024 * 1024, 100, 10000, 20000, 200);
    _run_wan_case(root, "0ms 0%loss 1Gbps", 16 * 1024 * 1024, 0, 0, 0, 1000);
    _run_wan_case(root, "40ms 0%loss 200Mbps", 8 * 1024 * 1024, 40, 0, 0, 200);
    _run_wan_case(root, "40ms 1%loss 200Mbps", 4 * 1024 * 1024, 40, 10000, 0, 200);
  }
}

static void
_test_review_regressions(const char* root)
{
  uv_loop_t loop;
  uv_loop_init(&loop);

  //  1. Mars-written < 2 MiB packed blob must be grantable by King
  //
  {
    char d_s[512], d_r[512];
    snprintf(d_s, sizeof(d_s), "%s/reg-mars-king", root);
    snprintf(d_r, sizeof(d_r), "%s/reg-rx", root);

    _udp_node_t king, rx;
    _node_init(&king, &loop, d_s, 10, 0x81, 5000);
    _node_init(&rx,   &loop, d_r, 11, 0x82, 5000);
    king.peers[king.npeers++] = &rx;
    rx.peers[rx.npeers++]     = &king;

    //  separate mars handle writes a < 2 MiB blob after king opened
    //
    u3_blob* mars_lob = u3_blob_open(d_s, "mars");
    CHECK(mars_lob);
    uint8_t mdat[128 * 1024];
    for ( size_t i = 0; i < sizeof(mdat); i++ ) mdat[i] = (uint8_t)(i * 7u);
    uint8_t mrot[32];
    CHECK(c3y == u3_blob_put_bytes(mars_lob, mdat, sizeof(mdat), mrot));
    u3_blob_close(mars_lob);

    u3_bwire_grant_out g;
    CHECK(c3y == u3_bwire_grant(king.bw, mrot, rx.ship, rx.rift, 600, &g, NULL));

    u3_bwire_pull_req req;
    memset(&req, 0, sizeof(req));
    req.peer_ship[0]  = king.ship[0];
    req.peer_life     = king.life;
    req.peer_rift     = king.rift;
    req.has_peer_rift = 1;
    req.auth_mode     = U3_BWIRE_AUTH_AZIMUTH;
    req.has_addr      = 1;
    req.addr          = king.addr;
    memcpy(req.grant_id, g.grant_id, 16);
    memcpy(req.ticket,   g.ticket,   32);
    memcpy(req.rot_y,    mrot,       32);
    req.len_d         = sizeof(mdat);

    rx.done = false;
    CHECK(0 != u3_bwire_pull(rx.bw, &req, NULL));
    _run_until(&loop, &rx.done, 5000);
    CHECK(U3_BWIRE_OK == rx.done_err);
    CHECK(c3n == king.last_need_addr);
    CHECK(c3n == rx.last_need_addr);

    //  2. pinned peer_rift=0 must reject a peer whose resolved rift is 1
    //
    king.rift = 1;
    u3_bwire_set_keys(king.bw, king.life, king.rift, king.cry_seed);
    uint8_t mdat2[4096];
    memset(mdat2, 0x5c, sizeof(mdat2));
    uint8_t mrot2[32];
    CHECK(c3y == u3_blob_put_bytes(king.lob, mdat2, sizeof(mdat2), mrot2));
    CHECK(c3y == u3_bwire_grant(king.bw, mrot2, rx.ship, rx.rift, 600, &g, NULL));

    //  fresh receiver without cached PKI pins peer_rift = 0
    //
    char d_r2[512];
    snprintf(d_r2, sizeof(d_r2), "%s/reg-rx2", root);
    _udp_node_t rx2;
    _node_init(&rx2, &loop, d_r2, 12, 0x83, 5000);
    rx2.peers[rx2.npeers++] = &king;

    memset(&req, 0, sizeof(req));
    req.peer_ship[0]  = king.ship[0];
    req.peer_life     = king.life;
    req.peer_rift     = 0;
    req.has_peer_rift = 1;
    req.auth_mode     = U3_BWIRE_AUTH_AZIMUTH;
    req.has_addr      = 1;
    req.addr          = king.addr;
    memcpy(req.grant_id, g.grant_id, 16);
    memcpy(req.ticket,   g.ticket,   32);
    memcpy(req.rot_y,    mrot2,      32);
    req.len_d         = sizeof(mdat2);

    rx2.done = false;
    CHECK(0 != u3_bwire_pull(rx2.bw, &req, NULL));
    _run_until(&loop, &rx2.done, 5000);
    CHECK(U3_BWIRE_ERR_PKI == rx2.done_err);

    //  3. sid == 0 PULL_OPEN with valid AEAD tag must be rejected
    //
    {
      CHECK(256 == rx.last_open_len);
      u3_bwire_grant_out g3;
      CHECK(c3y == u3_bwire_grant(king.bw, mrot2, NULL, 0, 600, &g3, NULL));

      uint8_t bad_open[256];
      memcpy(bad_open, rx.last_open_pkt, 256);
      bad_open[2] = 0;
      bad_open[3] = U3_BWIRE_AUTH_TICKET;
      memset(bad_open + 8, 0, 8);
      memcpy(bad_open + 64, g3.grant_id, 16);

      uint8_t kbuf[32 + 112], k_init[32];
      memcpy(kbuf,      g3.ticket, 32);
      memcpy(kbuf + 32, bad_open,  112);
      _test_kdf("ubt-v1-init", kbuf, sizeof(kbuf), k_init, 32);

      uint8_t body[128];
      memset(body, 0, sizeof(body));
      memcpy(body, g3.ticket, 32);
      c3_etch_short(body + 36, 16);
      _test_seal(k_init, 0, 0, bad_open, 112, body, 128,
                 bad_open + 112, bad_open + 240);

      uint64_t tx0 = king.tx_pkts;
      u3_bwire_on_udp(king.bw, &rx.addr, bad_open, 256);
      _run_ms(&loop, 15);
      CHECK(king.tx_pkts == tx0);
    }

    //  4. invalid non-point Ed25519 peer pubkey must be rejected by _ed_dh
    //
    {
      char d_r3[512];
      snprintf(d_r3, sizeof(d_r3), "%s/reg-rx3", root);
      _udp_node_t rx3;
      _node_init(&rx3, &loop, d_r3, 13, 0x84, 5000);

      uint8_t bad_pub[32];
      memset(bad_pub, 0, sizeof(bad_pub));
      for ( uint8_t y = 2; y < 255; y++ ) {
        bad_pub[0] = y;
        uint8_t tmp[32];
        memcpy(tmp, bad_pub, 32);
        if ( 0 != urcrypt_ed_point_neg(tmp) ) break;
      }
      uint8_t saved_pub[32];
      memcpy(saved_pub, king.cry_pub, 32);
      memcpy(king.cry_pub, bad_pub, 32);
      rx3.peers[rx3.npeers++] = &king;

      memset(&req, 0, sizeof(req));
      req.peer_ship[0]  = king.ship[0];
      req.peer_life     = king.life;
      req.peer_rift     = king.rift;
      req.has_peer_rift = 1;
      req.auth_mode     = U3_BWIRE_AUTH_AZIMUTH;
      req.has_addr      = 1;
      req.addr          = king.addr;
      memcpy(req.grant_id, g.grant_id, 16);
      memcpy(req.ticket,   g.ticket,   32);
      memcpy(req.rot_y,    mrot2,      32);
      req.len_d         = sizeof(mdat2);

      rx3.done = false;
      CHECK(0 != u3_bwire_pull(rx3.bw, &req, NULL));
      _run_until(&loop, &rx3.done, 5000);
      CHECK(U3_BWIRE_ERR_PKI == rx3.done_err);
      memcpy(king.cry_pub, saved_pub, 32);
      _node_close(&rx3);
    }

    _node_close(&rx2);
    _node_close(&king);
    _node_close(&rx);
    uv_run(&loop, UV_RUN_DEFAULT);
  }

  uv_loop_close(&loop);
  printf("  [PASS] Review regressions (Mars->King grant, rift=0 pin, sid=0, bad Ed25519 point)\n");
}

typedef struct {
  u3_bwire*        bw;
  c3_d             xfer_id;
  c3_i             fd;
  c3_d             got;
  c3_d             total;
  uint8_t*         buf;
  uint32_t         wakes;
  u3_bwire_state_e last_st;
  bool             done;
} _stream_probe_t;

static void
_stream_probe_wake(void* ctx_v)
{
  _stream_probe_t* p = (_stream_probe_t*)ctx_v;
  p->wakes++;

  c3_d             avail = 0;
  c3_d             tot   = 0;
  u3_bwire_state_e st    = U3_BWIRE_ST_CANCELLED;
  c3_o             ok    = u3_bwire_rx_avail(p->bw, p->xfer_id, &avail, &tot,
                                             NULL, &st, (p->fd < 0) ? &p->fd : NULL);
  p->last_st = st;
  if ( c3n == ok ) {
    p->done = true;
    return;
  }

  if ( (p->fd >= 0) && (avail > p->got) ) {
    size_t n = (size_t)(avail - p->got);
    CHECK(0 == u3_bao_pread_all(p->fd, p->buf + p->got, n, p->got));
    p->got += n;
  }

  if ( (U3_BWIRE_ST_DONE == st) ||
       (U3_BWIRE_ST_FAILED == st) ||
       (U3_BWIRE_ST_CANCELLED == st) )
  {
    p->done = true;
    return;
  }
  u3_bwire_watch_rx(p->bw, p->xfer_id, _stream_probe_wake, p);
}

typedef struct {
  u3_bwire* bw;
  c3_d      id;
  bool*     sibling_ctx;
  bool      ran;
} _reent_t;

static void
_reent_sib_cb(void* v)
{
  bool* flag = (bool*)v;
  *flag = true;
}

static void
_reent_killer_cb(void* v)
{
  _reent_t* r = (_reent_t*)v;
  r->ran = true;
  u3_bwire_unwatch_rx(r->bw, r->id, r->sibling_ctx);
  c3_free(r->sibling_ctx);
  r->sibling_ctx = NULL;
  (void)u3_bwire_cancel(r->bw, r->id);
}

static void
_test_rx_progressive_stream(const char* root)
{
  uv_loop_t loop;
  CHECK(0 == uv_loop_init(&loop));

  char d_tx[512], d_rx[512];
  snprintf(d_tx, sizeof(d_tx), "%s/str-tx", root);
  snprintf(d_rx, sizeof(d_rx), "%s/str-rx", root);

  _udp_node_t tx, rx;
  _node_init(&tx, &loop, d_tx, 0, 0x31, 10000);
  _node_init(&rx, &loop, d_rx, 1, 0x32, 10000);
  tx.peers[tx.npeers++] = &rx;
  rx.peers[rx.npeers++] = &tx;

  size_t   sz   = 2u * 1024u * 1024u;
  uint8_t* orig = c3_malloc(sz);
  for ( size_t k = 0; k < sz; k++ ) {
    orig[k] = (uint8_t)((k * 131u + 17u) & 0xffu);
  }
  c3_y rot[32];
  CHECK(c3y == u3_blob_put_bytes(tx.lob, orig, sz, rot));

  u3_bwire_grant_out g;
  CHECK(c3y == u3_bwire_grant(tx.bw, rot, NULL, 0, 3600, &g, NULL));

  u3_bwire_pull_req req;
  memset(&req, 0, sizeof(req));
  req.peer_ship[0] = tx.ship[0];
  req.peer_ship[1] = tx.ship[1];
  req.auth_mode    = U3_BWIRE_AUTH_TICKET;
  req.has_addr     = 1;
  req.addr         = tx.addr;
  memcpy(req.grant_id, g.grant_id, 16);
  memcpy(req.ticket,   g.ticket,   32);
  memcpy(req.rot_y,    rot,        32);
  req.len_d        = sz;

  c3_d id = u3_bwire_pull(rx.bw, &req, NULL);
  CHECK(0 != id);

  _stream_probe_t probe;
  memset(&probe, 0, sizeof(probe));
  probe.bw      = rx.bw;
  probe.xfer_id = id;
  probe.fd      = -1;
  probe.total   = sz;
  probe.buf     = c3_calloc(sz);
  u3_bwire_watch_rx(rx.bw, id, _stream_probe_wake, &probe);

  _run_until(&loop, &probe.done, 10000);
  _run_until(&loop, &rx.done, 10000);
  CHECK(U3_BWIRE_OK == rx.done_err);
  CHECK(probe.wakes >= 2);
  CHECK(probe.fd >= 0);
  CHECK(probe.got == sz);
  CHECK(0 == memcmp(probe.buf, orig, sz));
  close(probe.fd);

  //  post-DONE rx_avail reports DONE with full len and no dup_fd; TX id fails
  //
  c3_d             av = 0, to = 0;
  c3_i             df = 99;
  u3_bwire_state_e st = U3_BWIRE_ST_PENDING;
  CHECK(c3y == u3_bwire_rx_avail(rx.bw, id, &av, &to, NULL, &st, &df));
  CHECK((U3_BWIRE_ST_DONE == st) && (av == sz) && (to == sz) && (-1 == df));
  CHECK(c3n == u3_bwire_rx_avail(tx.bw, 1, &av, &to, NULL, &st, &df));

  //  cancel wakes pending watcher cleanly with CANCELLED
  //
  CHECK(U3_BLOB_DEL_OK == u3_blob_delete(rx.lob, rot));
  c3_d id2 = u3_bwire_pull(rx.bw, &req, NULL);
  CHECK(0 != id2);
  _stream_probe_t p2;
  memset(&p2, 0, sizeof(p2));
  p2.bw      = rx.bw;
  p2.xfer_id = id2;
  p2.fd      = -1;
  p2.buf     = probe.buf;
  u3_bwire_watch_rx(rx.bw, id2, _stream_probe_wake, &p2);
  CHECK(c3y == u3_bwire_cancel(rx.bw, id2));
  CHECK(p2.done && (U3_BWIRE_ST_CANCELLED == p2.last_st));
  if ( p2.fd >= 0 ) close(p2.fd);

  //  multi-waiter sibling teardown + re-entrant cancel during wake:
  //  watcher B unwatches and frees sibling A mid-wake; A must never be called
  //
  {
    c3_d id3 = u3_bwire_pull(rx.bw, &req, NULL);
    CHECK(0 != id3);
    bool* sib_flag = c3_calloc(sizeof(bool));
    _reent_t rk = { .bw = rx.bw, .id = id3, .sibling_ctx = sib_flag, .ran = false };
    //  register sibling A first, then killer B (LIFO head so B fires first)
    u3_bwire_watch_rx(rx.bw, id3, _reent_sib_cb, sib_flag);
    u3_bwire_watch_rx(rx.bw, id3, _reent_killer_cb, &rk);
    _run_until(&loop, &rk.ran, 5000);
    CHECK(rk.ran);
    CHECK(NULL == rk.sibling_ctx);
  }

  c3_free(probe.buf);
  c3_free(orig);
  _node_close(&tx);
  _node_close(&rx);
  uv_run(&loop, UV_RUN_DEFAULT);
  uv_loop_close(&loop);
  printf("  [PASS] Progressive RX stream (dup fd + Bao wakeups + cancel, %u wakes)\n",
         probe.wakes);
}

int
main(void)
{
  bool full_bench = (NULL != getenv("BWIRE_BENCH"));

  char tmpl[] = "/tmp/vere-bwire-test-XXXXXX";
  char* root  = mkdtemp(tmpl);
  CHECK(root != NULL);

  printf("bwire-test: running async blob wire protocol suite...\n");
  _test_framing_and_kdf();
  _test_udp_e2e_sizes(root);
  _test_security_and_grants(root);
  _test_review_regressions(root);
  _test_rx_progressive_stream(root);
  _test_byzantine_and_ctrl(root);
  _test_sender_nat_rebind(root);
  _test_droptail_ames_coexistence(root);
  _test_async_responsiveness(root, full_bench);
  _test_wan_cc_benchmark(root, full_bench);

  _rm_rf(root);
  printf("bwire-test: ALL PASSED\n");
  return 0;
}
