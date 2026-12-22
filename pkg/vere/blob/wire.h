/// @file

#ifndef U3_VERE_BLOB_WIRE_H
#define U3_VERE_BLOB_WIRE_H

#include "blob.h"
#include "uv.h"

#define U3_BWIRE_COOKIE             0x67e00300u
#define U3_BWIRE_VER                1u
#define U3_BWIRE_CHUNK_SIZE         1024u
#define U3_BWIRE_CHUNKS_PER_VU      64u
#define U3_BWIRE_MAX_PKT            1280u

#define U3_BWIRE_DEFAULT_RX_WIN_VUS 32u
#define U3_BWIRE_DEFAULT_IDLE_MS    30000u
#define U3_BWIRE_DEFAULT_MAX_TX     32u
#define U3_BWIRE_DEFAULT_MAX_RX     16u
#define U3_BWIRE_DEFAULT_MAX_GRANTS 1024u
#define U3_BWIRE_DEFAULT_TICK_MS    2u
#define U3_BWIRE_DEFAULT_MAX_PULL   (64ULL << 30)

typedef struct _u3_bwire u3_bwire;

typedef enum {
  U3_BWIRE_AUTH_AZIMUTH = 1,
  U3_BWIRE_AUTH_TICKET  = 2,
} u3_bwire_auth_e;

typedef enum {
  U3_BWIRE_ST_PENDING    = 0,
  U3_BWIRE_ST_HANDSHAKE  = 1,
  U3_BWIRE_ST_ACTIVE     = 2,
  U3_BWIRE_ST_COMMITTING = 3,
  U3_BWIRE_ST_DONE       = 4,
  U3_BWIRE_ST_FAILED     = 5,
  U3_BWIRE_ST_CANCELLED  = 6,
} u3_bwire_state_e;

typedef enum {
  U3_BWIRE_OK            = 0,
  U3_BWIRE_ERR_TIMEOUT   = 1,
  U3_BWIRE_ERR_TOO_LARGE = 2,
  U3_BWIRE_ERR_CANCELLED = 3,
  U3_BWIRE_ERR_REVOKED   = 4,
  U3_BWIRE_ERR_CORRUPT   = 5,
  U3_BWIRE_ERR_IO        = 6,
  U3_BWIRE_ERR_LIMIT     = 7,
  U3_BWIRE_ERR_PKI       = 8,
  U3_BWIRE_ERR_PROTO     = 9,
  U3_BWIRE_ERR_NOT_FOUND = 10,
} u3_bwire_err_e;

typedef struct {
  c3_d               ship[2];
  c3_h               life;
  c3_h               rift;
  c3_y               cry_pub[32];
  struct sockaddr_in addr;
  c3_t               has_key;
  c3_t               has_addr;
} u3_bwire_peer_info;

typedef void (*u3_bwire_resolve_cb)(void* req_v,
                                    c3_o ok_o,
                                    const u3_bwire_peer_info* inf_u);

typedef struct {
  void* ctx_v;
  void   (*send_udp)(void* ctx_v,
                     const struct sockaddr_in* dst_u,
                     const c3_y* buf_y,
                     size_t len_i);
  size_t (*udp_queue_bytes)(void* ctx_v);
  void   (*resolve_peer)(void* ctx_v,
                         const c3_d ship[2],
                         c3_o need_key_o,
                         c3_o need_addr_o,
                         u3_bwire_resolve_cb cb_f,
                         void* req_v);
  void   (*refresh_keys)(void* ctx_v);
  void   (*on_pull_done)(void* ctx_v,
                         c3_d xfer_id,
                         u3_bwire_err_e err_e,
                         const c3_y rot_y[32],
                         c3_d len_d);
} u3_bwire_ops;

typedef struct {
  c3_d          our_ship[2];
  c3_h          our_life;
  c3_h          our_rift;
  c3_y          our_cry_sek[32];
  c3_t          has_our_key;
  c3_h          rx_window_vus;
  c3_h          idle_timeout_ms;
  c3_h          max_tx_sessions;
  c3_h          max_rx_sessions;
  c3_h          max_grants;
  c3_h          tick_ms;
  c3_d          max_pull_bytes;
} u3_bwire_cfg;

typedef struct {
  c3_y grant_id[16];
  c3_y ticket[32];
  c3_y rot_y[32];
  c3_d len_d;
  c3_d expires_ms;
} u3_bwire_grant_out;

typedef struct {
  c3_d               peer_ship[2];
  c3_h               peer_life;
  c3_h               peer_rift;
  c3_t               has_peer_rift;
  struct sockaddr_in addr;
  c3_t               has_addr;
  u3_bwire_auth_e    auth_mode;
  c3_y               grant_id[16];
  c3_y               ticket[32];
  c3_y               rot_y[32];
  c3_d               len_d;
} u3_bwire_pull_req;

typedef struct {
  c3_d             id;
  c3_t             is_rx;
  u3_bwire_state_e state;
  u3_bwire_err_e   err;
  c3_d             peer_ship[2];
  c3_y             rot_y[32];
  c3_d             len_d;
  c3_h             vus_done;
  c3_h             vus_total;
  c3_d             bytes_sent;
  c3_d             bytes_recv;
  c3_d             retransmits;
  c3_d             srtt_us;
  c3_d             min_rtt_us;
  c3_d             cwnd_pkts;
  c3_d             btl_bw_bytes_s;
} u3_bwire_xfer_info;

/* u3_bwire_is_pkt(): c3y if [buf_y] matches the blob wire framing header.
*/
static inline c3_o
u3_bwire_is_pkt(const c3_y* buf_y, size_t len_i)
{
  if ( !buf_y || (len_i < 16) ) return c3n;
  if ( (U3_BWIRE_VER != buf_y[0]) || (buf_y[1] < 1u) || (buf_y[1] > 7u) ||
       (0u != buf_y[2]) )
  {
    return c3n;
  }
  c3_h mag_h = (c3_h)buf_y[4]
             | ((c3_h)buf_y[5] << 8)
             | ((c3_h)buf_y[6] << 16)
             | ((c3_h)buf_y[7] << 24);
  return __(U3_BWIRE_COOKIE == mag_h);
}

/* u3_bwire_open(): start an asynchronous blob wire endpoint.
**   retains a reference to [lob_u] until async close completes.
**   returns NULL on invalid arguments or crypto initialization failure.
*/
u3_bwire*
u3_bwire_open(uv_loop_t*          lup_u,
              u3_blob*            lob_u,
              const u3_bwire_cfg* cfg_u,
              const u3_bwire_ops* ops_u);

/* u3_bwire_ctx(): return the caller context pointer passed in [ops_u].
*/
void*
u3_bwire_ctx(u3_bwire* bw_u);

/* u3_bwire_set_keys(): update local Azimuth encryption key, life, and rift.
*/
void
u3_bwire_set_keys(u3_bwire*  bw_u,
                  c3_h       life,
                  c3_h       rift,
                  const c3_y cry_sek[32]);

/* u3_bwire_close(): stop timers, cancel transfers, and release [bw_u] once
**   all worker jobs finish.
*/
void
u3_bwire_close(u3_bwire* bw_u);

/* u3_bwire_grant(): mint a bounded capability grant for local blob [rot_y].
**   returns c3y on success, c3n with [out_err] set on failure.
*/
c3_o
u3_bwire_grant(u3_bwire*           bw_u,
               const c3_y          rot_y[32],
               const c3_d          peer_ship[2],
               c3_h                peer_rift,
               c3_h                ttl_sec,
               u3_bwire_grant_out* out_u,
               u3_bwire_err_e*     out_err);

/* u3_bwire_revoke(): revoke grant [grant_id] and halt active sender sessions.
**   returns c3y if found and revoked, c3n if unknown.
*/
c3_o
u3_bwire_revoke(u3_bwire* bw_u, const c3_y grant_id[16]);

/* u3_bwire_pull(): start an asynchronous pull and return transfer id (0 on error).
*/
c3_d
u3_bwire_pull(u3_bwire*                bw_u,
              const u3_bwire_pull_req* req_u,
              u3_bwire_err_e*          out_err);

/* u3_bwire_cancel(): cancel transfer [xfer_id] immediately.
**   returns c3y if active and cancelled, c3n otherwise.
*/
c3_o
u3_bwire_cancel(u3_bwire* bw_u, c3_d xfer_id);

/* u3_bwire_get_xfer(): snapshot status of transfer [xfer_id].
**   returns c3y if found, c3n otherwise.
*/
c3_o
u3_bwire_get_xfer(u3_bwire* bw_u, c3_d xfer_id, u3_bwire_xfer_info* out_u);

/* u3_bwire_list_xfers(): copy up to [max_i] transfer snapshots into [out_u].
*/
size_t
u3_bwire_list_xfers(u3_bwire* bw_u, u3_bwire_xfer_info* out_u, size_t max_i);

typedef void (*u3_bwire_stream_wake_cb)(void* ctx_v);

/* u3_bwire_rx_avail(): inspect Bao-verified contiguous bytes for RX [xfer_id].
**   if [dup_fd] is non-NULL and an active staging fd is open, sets [*dup_fd]
**   to a dup()'d descriptor owned by the caller (or -1 otherwise).
*/
c3_o
u3_bwire_rx_avail(u3_bwire*         bw_u,
                  c3_d              xfer_id,
                  c3_d*             avail_d,
                  c3_d*             total_d,
                  c3_y              rot_y[32],
                  u3_bwire_state_e* st_e,
                  c3_i*             dup_fd);

/* u3_bwire_watch_rx(): register one-shot wake callback on RX progress/finish.
*/
void
u3_bwire_watch_rx(u3_bwire*               bw_u,
                  c3_d                    xfer_id,
                  u3_bwire_stream_wake_cb cb_f,
                  void*                   ctx_v);

/* u3_bwire_unwatch_rx(): remove any pending wake callback for [ctx_v].
*/
void
u3_bwire_unwatch_rx(u3_bwire* bw_u, c3_d xfer_id, void* ctx_v);

/* u3_bwire_on_udp(): feed one received UDP datagram into [bw_u].
*/
void
u3_bwire_on_udp(u3_bwire*                 bw_u,
                const struct sockaddr_in* src_u,
                const c3_y*               buf_y,
                size_t                    len_i);

/* u3_bwire_state_str(): human-readable state label.
*/
const c3_c*
u3_bwire_state_str(u3_bwire_state_e st_e);

/* u3_bwire_err_str(): human-readable error label.
*/
const c3_c*
u3_bwire_err_str(u3_bwire_err_e err_e);

#endif
