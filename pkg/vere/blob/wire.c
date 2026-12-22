/// @file

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "blob/wire.h"
#include "blob/bao.h"

#include "urcrypt.h"
#include "openssl/crypto.h"
#include "openssl/evp.h"
#include "openssl/rand.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef U3_OS_windows
#include <io.h>
#include <windows.h>
#endif

#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
#ifndef O_BINARY
#define O_BINARY 0
#endif

#define _BWIRE_TAG_LEN           16u
#define _BWIRE_OPEN_AAD_LEN      112u
#define _BWIRE_OPEN_BODY_LEN     128u
#define _BWIRE_OPEN_PKT_LEN      (_BWIRE_OPEN_AAD_LEN + _BWIRE_OPEN_BODY_LEN + _BWIRE_TAG_LEN)
#define _BWIRE_ACK_AAD_LEN       48u
#define _BWIRE_ACK_BODY_LEN      56u
#define _BWIRE_ACK_PKT_LEN       (_BWIRE_ACK_AAD_LEN + _BWIRE_ACK_BODY_LEN + _BWIRE_TAG_LEN)
#define _BWIRE_CREDIT_AAD_LEN    24u
#define _BWIRE_CREDIT_HDR_LEN    24u
#define _BWIRE_CREDIT_MAX_ENT    64u
#define _BWIRE_PROOF_AAD_LEN     32u
#define _BWIRE_DATA_AAD_LEN      32u
#define _BWIRE_DATA_PKT_LEN      (_BWIRE_DATA_AAD_LEN + U3_BWIRE_CHUNK_SIZE + _BWIRE_TAG_LEN)
#define _BWIRE_CTRL_AAD_LEN      24u
#define _BWIRE_CTRL_PKT_LEN      (_BWIRE_CTRL_AAD_LEN + 4u + _BWIRE_TAG_LEN)
#define _BWIRE_MIN_PACE_BPS      32768ULL

#define _BWIRE_PKT_OPEN          1u
#define _BWIRE_PKT_OPEN_ACK      2u
#define _BWIRE_PKT_CREDIT        3u
#define _BWIRE_PKT_PROOF         4u
#define _BWIRE_PKT_DATA          5u
#define _BWIRE_PKT_CANCEL        6u
#define _BWIRE_PKT_DONE          7u

#define _BWIRE_DIR_R2S           0u
#define _BWIRE_DIR_S2R           1u

#define _BWIRE_TX_CACHE_SLOTS    4u
#define _BWIRE_MAX_WIN_VUS       (_BWIRE_TX_CACHE_SLOTS * U3_BAO_BATCH_VUS)
#define _BWIRE_TX_HIST_SIZE      4096u
#define _BWIRE_TX_HIST_MASK      (_BWIRE_TX_HIST_SIZE - 1u)
#define _BWIRE_RX_BATCH_CACHE    16u
#define _BWIRE_MAX_BURST_PKTS    32u
#define _BWIRE_TICK_PKT_BUDGET   128u
#define _BWIRE_SEEN_SIDS_MAX     64u
#define _BWIRE_UDP_Q_CAP         (64u * 1024u)
#define _BWIRE_OPEN_MAX_TRY      6u
#define _BWIRE_PKI_CACHE_MAX     64u
#define _BWIRE_PKI_TTL_US        (300ULL * 1000000ULL)
#define _BWIRE_KEY_REFRESH_US    (10ULL * 1000000ULL)
#define _BWIRE_PENDING_RES_MAX   16u
#define _BWIRE_MAX_WORKERS       2u
#define _BWIRE_REPLAY_WORDS      128u
#define _BWIRE_REPLAY_WIN        4096u
#define _BWIRE_BBR_BW_WIN        10u
#define _BWIRE_BBR_MIN_RTT_US    (10ULL * 1000000ULL)
#define _BWIRE_BBR_PROBE_US      (200ULL * 1000ULL)
#define _BWIRE_ACK_EVERY_PKTS    16u
#define _BWIRE_ACK_DELAY_US      (20ULL * 1000ULL)
#define _BWIRE_COMMIT_KEEP_US    (500ULL * 1000ULL)
#define _BWIRE_KEEP_DONE_MAX     32u
#define _BWIRE_MAX_WAITERS       32u
#define _BWIRE_MAX_BLOB_BYTES    ((uint64_t)UINT32_MAX * (uint64_t)U3_BAO_VU_SIZE)

static inline bool
_bwire_vu_count(uint64_t len_d, uint32_t* out_nu)
{
  uint64_t nu = len_d ? (((len_d - 1ULL) / U3_BAO_VU_SIZE) + 1ULL) : 1ULL;
  if ( (nu > (uint64_t)UINT32_MAX) || (nu > ((uint64_t)SIZE_MAX / 32ULL)) ) {
    return false;
  }
  *out_nu = (uint32_t)nu;
  return true;
}

static inline uint64_t
_now_us(void)
{
  return uv_hrtime() / 1000ULL;
}

static inline uint16_t
_rd16(const uint8_t* p)
{
  return c3_sift_short((c3_y*)p);
}

static inline uint32_t
_rd32(const uint8_t* p)
{
  return c3_sift_half((c3_y*)p);
}

static inline uint64_t
_rd64(const uint8_t* p)
{
  return c3_sift_chub((c3_y*)p);
}

static inline bool
_ship_eq(const c3_d a[2], const c3_d b[2])
{
  return (a[0] == b[0]) && (a[1] == b[1]);
}

static inline uint32_t
_vu_len(uint64_t total_len, uint32_t vu_idx)
{
  uint64_t off = (uint64_t)vu_idx * U3_BAO_VU_SIZE;
  if ( off >= total_len ) return 0;
  uint64_t rem = total_len - off;
  return (rem > U3_BAO_VU_SIZE) ? U3_BAO_VU_SIZE : (uint32_t)rem;
}

static inline uint32_t
_vu_chunks(uint64_t total_len, uint32_t vu_idx)
{
  uint32_t vlen = _vu_len(total_len, vu_idx);
  if ( 0 == vlen ) return 1u;
  return (vlen + U3_BWIRE_CHUNK_SIZE - 1u) / U3_BWIRE_CHUNK_SIZE;
}

static inline uint64_t
_vu_full_mask(uint64_t total_len, uint32_t vu_idx)
{
  uint32_t nc = _vu_chunks(total_len, vu_idx);
  return (nc >= 64u) ? UINT64_MAX : ((1ULL << nc) - 1ULL);
}

static inline uint32_t
_chunk_len(uint64_t total_len, uint32_t vu_idx, uint32_t cidx)
{
  uint32_t vlen = _vu_len(total_len, vu_idx);
  uint32_t coff = cidx * U3_BWIRE_CHUNK_SIZE;
  if ( coff >= vlen ) return 0;
  uint32_t rem = vlen - coff;
  return (rem > U3_BWIRE_CHUNK_SIZE) ? U3_BWIRE_CHUNK_SIZE : rem;
}

/* _b3_kdf(): derive [out_len] bytes using standard BLAKE3 derive_key mode.
*/
static void
_b3_kdf(const char* dom_c, const uint8_t* in_y, size_t in_len,
        uint8_t* out_y, size_t out_len)
{
  uint8_t iv[32];
  for ( size_t i = 0; i < 8u; i++ ) {
    c3_etch_half(iv + i * 4u, u3_bao_b3_iv[i]);
  }
  uint8_t dkey[32];
  urcrypt_blake3_hash(strlen(dom_c), (uint8_t*)dom_c, iv, 32, 32, dkey);
  urcrypt_blake3_hash(in_len, (uint8_t*)in_y, dkey, 64, out_len, out_y);
  OPENSSL_cleanse(dkey, sizeof(dkey));
}

/* _x25519_keygen(): generate an ephemeral X25519 keypair.
*/
static bool
_x25519_keygen(uint8_t sec[32], uint8_t pub[32])
{
  if ( 1 != RAND_bytes(sec, 32) ) return false;

  EVP_PKEY* pkey = EVP_PKEY_new_raw_private_key(EVP_PKEY_X25519, NULL, sec, 32);
  if ( !pkey ) return false;

  size_t plen = 32;
  bool   ok   = (1 == EVP_PKEY_get_raw_public_key(pkey, pub, &plen)) && (32 == plen);
  EVP_PKEY_free(pkey);
  return ok;
}

/* _x25519_dh(): compute X25519 shared secret and reject all-zero outputs.
*/
static bool
_x25519_dh(const uint8_t sec[32], const uint8_t pub[32], uint8_t out[32])
{
  EVP_PKEY*     sk  = EVP_PKEY_new_raw_private_key(EVP_PKEY_X25519, NULL, sec, 32);
  EVP_PKEY*     pk  = EVP_PKEY_new_raw_public_key(EVP_PKEY_X25519, NULL, pub, 32);
  EVP_PKEY_CTX* ctx = NULL;
  bool          ok  = false;

  if ( sk && pk ) {
    ctx = EVP_PKEY_CTX_new(sk, NULL);
    if ( ctx &&
         (1 == EVP_PKEY_derive_init(ctx)) &&
         (1 == EVP_PKEY_derive_set_peer(ctx, pk)) )
    {
      size_t olen = 32;
      if ( (1 == EVP_PKEY_derive(ctx, out, &olen)) && (32 == olen) ) {
        uint8_t acc = 0;
        for ( size_t i = 0; i < 32; i++ ) acc |= out[i];
        ok = (0 != acc);
      }
    }
  }

  if ( ctx ) EVP_PKEY_CTX_free(ctx);
  if ( pk )  EVP_PKEY_free(pk);
  if ( sk )  EVP_PKEY_free(sk);
  return ok;
}

/* _ed_dh(): validate peer Ed25519 point, compute ECDH shared secret, reject zero.
*/
static bool
_ed_dh(const uint8_t pub[32], const uint8_t sek[32], uint8_t out[32])
{
  uint8_t tmp[32];
  memcpy(tmp, pub, 32);
  if ( 0 != urcrypt_ed_point_neg(tmp) ) return false;

  urcrypt_ed_shar(pub, sek, out);
  uint8_t acc = 0;
  for ( size_t i = 0; i < 32; i++ ) acc |= out[i];
  return 0 != acc;
}

/* _aead_crypt(): encrypt (seal) or decrypt+verify (open) ChaCha20-Poly1305.
*/
static bool
_aead_crypt(EVP_CIPHER_CTX* ctx, bool enc, const uint8_t key[32],
            uint32_t dir, uint64_t pkt_no,
            const uint8_t* aad, size_t aad_len,
            const uint8_t* in, size_t len,
            uint8_t* out, uint8_t tag[16])
{
  if ( aad_len > 128 ) return false;

  uint8_t nonce[12];
  c3_etch_half(nonce,     dir);
  c3_etch_chub(nonce + 4, pkt_no);

  int     aad_outl = 0, outl = 0, finl = 0;
  uint8_t dummy[16];
  if ( 1 != EVP_CIPHER_CTX_reset(ctx) ) return false;
  if ( 1 != EVP_CipherInit_ex(ctx, EVP_chacha20_poly1305(), NULL, NULL, NULL,
                              enc ? 1 : 0) )
  {
    return false;
  }
  if ( 1 != EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_SET_IVLEN, 12, NULL) ) return false;
  if ( 1 != EVP_CipherInit_ex(ctx, NULL, NULL, key, nonce, enc ? 1 : 0) ) return false;
  if ( aad_len > 0 ) {
    if ( 1 != EVP_CipherUpdate(ctx, NULL, &aad_outl, aad, (int)aad_len) ) return false;
  }
  if ( len > 0 ) {
    if ( 1 != EVP_CipherUpdate(ctx, out, &outl, in, (int)len) ) return false;
  }
  if ( !enc ) {
    if ( 1 != EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_SET_TAG, 16, tag) ) return false;
  }
  uint8_t* fin_out = (len > 0) ? (out + outl) : dummy;
  if ( 1 != EVP_CipherFinal_ex(ctx, fin_out, &finl) ) return false;
  if ( enc ) {
    if ( 1 != EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_GET_TAG, 16, tag) ) return false;
  }
  return true;
}

static inline bool
_aead_seal(EVP_CIPHER_CTX* ctx, const uint8_t key[32],
           uint32_t dir, uint64_t pkt_no,
           const uint8_t* aad, size_t aad_len,
           const uint8_t* pt, size_t pt_len,
           uint8_t* ct, uint8_t tag[16])
{
  return _aead_crypt(ctx, true, key, dir, pkt_no, aad, aad_len, pt, pt_len, ct, tag);
}

static inline bool
_aead_open(EVP_CIPHER_CTX* ctx, const uint8_t key[32],
           uint32_t dir, uint64_t pkt_no,
           const uint8_t* aad, size_t aad_len,
           const uint8_t* ct, size_t ct_len,
           const uint8_t tag[16], uint8_t* pt)
{
  uint8_t tag_mut[16];
  memcpy(tag_mut, tag, 16);
  return _aead_crypt(ctx, false, key, dir, pkt_no, aad, aad_len, ct, ct_len, pt, tag_mut);
}

/* _derive_init_key(): derive PULL_OPEN AEAD key from ticket and header AAD.
**   Omitting ss_static lets the sender authenticate PULL_OPEN before running
**   any Jael PKI scry or ECDH. Static Azimuth identity is bound in session keys.
*/
static void
_derive_init_key(const uint8_t ticket[32],
                 const uint8_t open_aad[_BWIRE_OPEN_AAD_LEN],
                 uint8_t out_key[32])
{
  uint8_t buf[32 + _BWIRE_OPEN_AAD_LEN];
  memcpy(buf,      ticket,   32);
  memcpy(buf + 32, open_aad, _BWIRE_OPEN_AAD_LEN);
  _b3_kdf("ubt-v1-init", buf, sizeof(buf), out_key, 32);
  OPENSSL_cleanse(buf, sizeof(buf));
}

/* _derive_session_keys(): derive directional S2R and R2S AEAD session keys.
*/
static void
_derive_session_keys(const uint8_t ss_ephem[32], const uint8_t ss_static[32],
                     const uint8_t ticket[32], uint64_t session_id,
                     const uint8_t e_b_pub[32], const uint8_t e_a_pub[32],
                     uint8_t out_s2r[32], uint8_t out_r2s[32])
{
  uint8_t buf[32 + 32 + 32 + 8 + 32 + 32];
  memcpy(buf,       ss_ephem,  32);
  memcpy(buf + 32,  ss_static, 32);
  memcpy(buf + 64,  ticket,    32);
  c3_etch_chub(buf + 96, session_id);
  memcpy(buf + 104, e_b_pub,   32);
  memcpy(buf + 136, e_a_pub,   32);

  uint8_t km[64];
  _b3_kdf("ubt-v1-sess", buf, sizeof(buf), km, 64);
  memcpy(out_s2r, km,      32);
  memcpy(out_r2s, km + 32, 32);
  OPENSSL_cleanse(buf, sizeof(buf));
  OPENSSL_cleanse(km, sizeof(km));
}

/* _replay_t: 4096-packet RFC 6479 sliding anti-replay window.
*/
typedef struct {
  uint64_t max_pkt;
  uint64_t words[_BWIRE_REPLAY_WORDS];
} _replay_t;

static bool
_replay_check(const _replay_t* r, uint64_t pkt_no)
{
  if ( 0 == pkt_no ) return false;
  if ( pkt_no > r->max_pkt ) return true;
  uint64_t diff = r->max_pkt - pkt_no;
  if ( diff >= _BWIRE_REPLAY_WIN ) return false;
  uint32_t widx = (uint32_t)((pkt_no >> 6) & (_BWIRE_REPLAY_WORDS - 1u));
  return 0 == ((r->words[widx] >> (pkt_no & 63u)) & 1ULL);
}

static void
_replay_commit(_replay_t* r, uint64_t pkt_no)
{
  if ( 0 == pkt_no ) return;
  if ( pkt_no > r->max_pkt ) {
    uint64_t old_blk = r->max_pkt >> 6;
    uint64_t new_blk = pkt_no >> 6;
    uint64_t bdiff   = new_blk - old_blk;
    if ( bdiff >= _BWIRE_REPLAY_WORDS ) {
      memset(r->words, 0, sizeof(r->words));
    }
    else {
      for ( uint64_t i = 1; i <= bdiff; i++ ) {
        r->words[(old_blk + i) & (_BWIRE_REPLAY_WORDS - 1u)] = 0;
      }
    }
    r->words[new_blk & (_BWIRE_REPLAY_WORDS - 1u)] |= (1ULL << (pkt_no & 63u));
    r->max_pkt = pkt_no;
  }
  else {
    uint64_t diff = r->max_pkt - pkt_no;
    if ( diff < _BWIRE_REPLAY_WIN ) {
      uint32_t widx = (uint32_t)((pkt_no >> 6) & (_BWIRE_REPLAY_WORDS - 1u));
      r->words[widx] |= (1ULL << (pkt_no & 63u));
    }
  }
}

/* _cc_t: paced BBR-lite congestion controller with per-round loss cap.
*/
typedef enum {
  _BBR_STARTUP   = 0,
  _BBR_DRAIN     = 1,
  _BBR_PROBE_BW  = 2,
  _BBR_PROBE_RTT = 3,
} _bbr_phase_e;

typedef struct {
  bool          has_rtt;
  uint64_t      srtt_us;
  uint64_t      rttvar_us;
  uint64_t      min_rtt_us;
  uint64_t      min_rtt_stamp_us;
  uint64_t      probe_rtt_min_us;
  uint64_t      probe_rtt_done_us;
  uint64_t      rto_us;
  uint64_t      recovery_pkt;
  _bbr_phase_e  bbr_phase;
  uint64_t      bw_hist[_BWIRE_BBR_BW_WIN];
  uint32_t      bw_head;
  uint64_t      btl_bw_bytes_s;
  uint64_t      round_count;
  uint64_t      round_next_pkt;
  uint32_t      round_acked;
  uint32_t      round_lost;
  uint32_t      inflight_hi;
  uint32_t      clean_rounds;
  uint64_t      full_bw_bps;
  uint32_t      full_bw_cnt;
  uint32_t      cycle_idx;
  uint64_t      cycle_stamp_us;
  double        tokens_bytes;
  uint64_t      last_pace_us;
} _cc_t;

static const double _BBR_CYCLE_GAINS[8] = {
  1.25, 0.75, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0
};

/* _cc_init(): initialize congestion controller state.
*/
static void
_cc_init(_cc_t* cc, uint64_t now_us)
{
  memset(cc, 0, sizeof(*cc));
  cc->srtt_us          = 50000ULL;
  cc->rttvar_us        = 25000ULL;
  cc->min_rtt_us       = 50000ULL;
  cc->min_rtt_stamp_us = now_us;
  cc->probe_rtt_min_us = UINT64_MAX;
  cc->rto_us           = 200000ULL;
  cc->bbr_phase        = _BBR_STARTUP;
  cc->btl_bw_bytes_s   = 10ULL * 1000ULL * 1000ULL;
  cc->tokens_bytes     = 32.0 * (double)U3_BWIRE_CHUNK_SIZE;
  cc->last_pace_us     = now_us;
}

static uint64_t
_cc_max_bw(const _cc_t* cc)
{
  uint64_t best = _BWIRE_MIN_PACE_BPS;
  for ( uint32_t i = 0; i < _BWIRE_BBR_BW_WIN; i++ ) {
    if ( cc->bw_hist[i] > best ) best = cc->bw_hist[i];
  }
  return best;
}

/* _cc_update_rtt(): update SRTT, RTTVAR, min_rtt, and RTO.
*/
static void
_cc_update_rtt(_cc_t* cc, uint64_t rtt_us, uint64_t now_us)
{
  if ( rtt_us < 200ULL ) rtt_us = 200ULL;

  if ( !cc->has_rtt ) {
    cc->has_rtt          = true;
    cc->srtt_us          = rtt_us;
    cc->rttvar_us        = rtt_us / 2ULL;
    cc->min_rtt_us       = rtt_us;
    cc->min_rtt_stamp_us = now_us;
  }
  else {
    uint64_t diff = (rtt_us > cc->srtt_us)
                    ? (rtt_us - cc->srtt_us) : (cc->srtt_us - rtt_us);
    cc->rttvar_us = (3ULL * cc->rttvar_us + diff) / 4ULL;
    cc->srtt_us   = (7ULL * cc->srtt_us + rtt_us) / 8ULL;

    if ( _BBR_PROBE_RTT == cc->bbr_phase ) {
      if ( rtt_us < cc->probe_rtt_min_us ) {
        cc->probe_rtt_min_us = rtt_us;
      }
    }
    if ( rtt_us <= cc->min_rtt_us ) {
      cc->min_rtt_us       = rtt_us;
      cc->min_rtt_stamp_us = now_us;
    }
  }

  uint64_t rto = cc->srtt_us + 4ULL * cc->rttvar_us + 50000ULL;
  if ( rto < cc->srtt_us * 3ULL ) rto = cc->srtt_us * 3ULL;
  if ( rto < 200000ULL )          rto = 200000ULL;
  if ( rto > 4000000ULL )         rto = 4000000ULL;
  cc->rto_us = rto;
}

static double
_cc_pacing_bps(const _cc_t* cc)
{
  double gain = 1.0;
  switch ( cc->bbr_phase ) {
    case _BBR_STARTUP:   gain = 2.77; break;
    case _BBR_DRAIN:     gain = 0.50; break;
    case _BBR_PROBE_BW:  gain = _BBR_CYCLE_GAINS[cc->cycle_idx & 7u]; break;
    case _BBR_PROBE_RTT: gain = 1.0;  break;
  }
  double bps = gain * (double)cc->btl_bw_bytes_s;
  if ( bps < (double)_BWIRE_MIN_PACE_BPS ) bps = (double)_BWIRE_MIN_PACE_BPS;
  return bps;
}

static uint32_t
_cc_cwnd_pkts(const _cc_t* cc)
{
  if ( _BBR_PROBE_RTT == cc->bbr_phase ) return 4u;
  double rtt_s = (double)(cc->min_rtt_us > 1000ULL ? cc->min_rtt_us : 1000ULL) / 1e6;
  double bdp   = ((double)cc->btl_bw_bytes_s * rtt_s) / (double)_BWIRE_DATA_PKT_LEN;
  double cwnd  = 2.0 * bdp;
  if ( cwnd < 32.0 )   cwnd = 32.0;
  if ( cwnd > 4096.0 ) cwnd = 4096.0;
  uint32_t c = (uint32_t)cwnd;
  if ( (cc->inflight_hi > 0) && (c > cc->inflight_hi) ) {
    c = cc->inflight_hi;
    if ( c < 8u ) c = 8u;
  }
  return c;
}

/* _cc_on_ack(): advance BBR state, bandwidth filter, and per-round loss cap.
*/
static void
_cc_on_ack(_cc_t* cc, uint64_t rtt_us, uint64_t bw_sample_bps,
           uint32_t newly_acked, uint32_t lost_pkts,
           uint64_t echo_pkt, uint64_t max_sent_pkt,
           uint32_t inflight_pkts, uint64_t now_us)
{
  cc->round_acked += newly_acked;
  cc->round_lost  += lost_pkts;

  if ( rtt_us > 0 ) {
    _cc_update_rtt(cc, rtt_us, now_us);
  }

  bool new_round = false;
  if ( (echo_pkt > 0) && (echo_pkt >= cc->round_next_pkt) ) {
    cc->round_count++;
    cc->round_next_pkt = max_sent_pkt + 1ULL;
    new_round = true;
  }

  if ( bw_sample_bps > 0 ) {
    if ( new_round || (bw_sample_bps > cc->bw_hist[cc->bw_head]) ) {
      if ( new_round ) {
        cc->bw_head = (cc->bw_head + 1u) % _BWIRE_BBR_BW_WIN;
      }
      cc->bw_hist[cc->bw_head] = bw_sample_bps;
    }
    cc->btl_bw_bytes_s = _cc_max_bw(cc);
  }

  if ( new_round ) {
    uint32_t rtot = cc->round_acked + cc->round_lost;
    if ( rtot >= 16u ) {
      if ( cc->round_lost * 50u > rtot ) {
        if ( _BBR_STARTUP == cc->bbr_phase ) {
          cc->bbr_phase = _BBR_DRAIN;
        }
        uint32_t ref_inf = (inflight_pkts > cc->round_acked)
                           ? inflight_pkts : cc->round_acked;
        uint32_t target  = (ref_inf * 85u) / 100u;
        if ( target < 8u ) target = 8u;
        if ( (0 == cc->inflight_hi) || (target < cc->inflight_hi) ) {
          cc->inflight_hi = target;
        }
        else {
          cc->inflight_hi = (cc->inflight_hi * 85u) / 100u;
          if ( cc->inflight_hi < 8u ) cc->inflight_hi = 8u;
        }
        cc->clean_rounds = 0;
      }
      else if ( cc->inflight_hi > 0 ) {
        if ( ++cc->clean_rounds >= 2u ) {
          cc->clean_rounds = 0;
          uint32_t step = cc->inflight_hi / 16u;
          if ( step < 2u ) step = 2u;
          cc->inflight_hi += step;
          if ( cc->inflight_hi > 4096u ) cc->inflight_hi = 0;
        }
      }
      cc->round_acked = 0;
      cc->round_lost  = 0;
    }
  }

  //  immediate backoff on heavy burst loss within one ACK batch
  //
  if ( (lost_pkts > 8u) && (lost_pkts * 4u > (lost_pkts + newly_acked)) ) {
    if ( echo_pkt > cc->recovery_pkt ) {
      cc->recovery_pkt   = max_sent_pkt;
      cc->btl_bw_bytes_s = (cc->btl_bw_bytes_s * 3ULL) / 4ULL;
      if ( cc->btl_bw_bytes_s < _BWIRE_MIN_PACE_BPS ) {
        cc->btl_bw_bytes_s = _BWIRE_MIN_PACE_BPS;
      }
      for ( uint32_t i = 0; i < _BWIRE_BBR_BW_WIN; i++ ) {
        if ( cc->bw_hist[i] > cc->btl_bw_bytes_s ) {
          cc->bw_hist[i] = cc->btl_bw_bytes_s;
        }
      }
    }
  }

  if ( (_BBR_STARTUP == cc->bbr_phase) && new_round ) {
    if ( cc->btl_bw_bytes_s >= (cc->full_bw_bps * 5ULL) / 4ULL ) {
      cc->full_bw_bps = cc->btl_bw_bytes_s;
      cc->full_bw_cnt = 0;
    }
    else if ( ++cc->full_bw_cnt >= 3u ) {
      cc->bbr_phase = _BBR_DRAIN;
    }
  }
  else if ( _BBR_DRAIN == cc->bbr_phase ) {
    double rtt_s = (double)(cc->min_rtt_us > 1000ULL ? cc->min_rtt_us : 1000ULL) / 1e6;
    double bdp_d = ((double)cc->btl_bw_bytes_s * rtt_s) / (double)_BWIRE_DATA_PKT_LEN;
    if ( bdp_d < 16.0 )   bdp_d = 16.0;
    if ( bdp_d > 4096.0 ) bdp_d = 4096.0;
    if ( inflight_pkts <= (uint32_t)bdp_d ) {
      cc->bbr_phase      = _BBR_PROBE_BW;
      cc->cycle_idx      = 0;
      cc->cycle_stamp_us = now_us;
    }
  }
  else if ( _BBR_PROBE_BW == cc->bbr_phase ) {
    uint64_t cyc_us = (cc->min_rtt_us > 5000ULL) ? cc->min_rtt_us : 5000ULL;
    if ( now_us - cc->cycle_stamp_us >= cyc_us ) {
      cc->cycle_idx      = (cc->cycle_idx + 1u) & 7u;
      cc->cycle_stamp_us = now_us;
    }
    if ( (now_us > cc->min_rtt_stamp_us) &&
         ((now_us - cc->min_rtt_stamp_us) > _BWIRE_BBR_MIN_RTT_US) )
    {
      uint64_t dur = (cc->min_rtt_us > _BWIRE_BBR_PROBE_US)
                     ? cc->min_rtt_us : _BWIRE_BBR_PROBE_US;
      cc->bbr_phase         = _BBR_PROBE_RTT;
      cc->probe_rtt_min_us  = UINT64_MAX;
      cc->probe_rtt_done_us = now_us + dur;
    }
  }
  else if ( _BBR_PROBE_RTT == cc->bbr_phase ) {
    if ( now_us >= cc->probe_rtt_done_us ) {
      if ( cc->probe_rtt_min_us < UINT64_MAX ) {
        cc->min_rtt_us = cc->probe_rtt_min_us;
      }
      cc->min_rtt_stamp_us = now_us;
      cc->bbr_phase        = _BBR_PROBE_BW;
      cc->cycle_idx        = 0;
      cc->cycle_stamp_us   = now_us;
    }
  }
}

/* _cc_on_timeout(): react to RTO expiry by backing off rate and inflight_hi.
*/
static void
_cc_on_timeout(_cc_t* cc, uint32_t lost_pkts)
{
  cc->round_lost += lost_pkts;
  cc->rto_us *= 2ULL;
  if ( cc->rto_us > 4000000ULL ) cc->rto_us = 4000000ULL;
  cc->btl_bw_bytes_s = (cc->btl_bw_bytes_s * 3ULL) / 4ULL;
  if ( cc->btl_bw_bytes_s < _BWIRE_MIN_PACE_BPS ) {
    cc->btl_bw_bytes_s = _BWIRE_MIN_PACE_BPS;
  }

  uint32_t cur = cc->inflight_hi ? cc->inflight_hi : _cc_cwnd_pkts(cc);
  uint32_t cap = (cur * 3u) / 4u;
  if ( cap < 8u ) cap = 8u;
  cc->inflight_hi  = cap;
  cc->clean_rounds = 0;
}

/* _grant_t and verstable O(1) grant table.
*/
typedef struct {
  uint8_t b[16];
} _gid_key_t;

typedef struct _grant_t {
  uint8_t  grant_id[16];
  uint8_t  ticket[32];
  uint8_t  rot_y[32];
  uint64_t len_d;
  bool     any_peer;
  c3_d     peer_ship[2];
  uint32_t peer_rift;
  uint64_t expires_us;
} _grant_t;

static void*
_bwire_vt_malloc(size_t siz_i)
{
  return c3_malloc(siz_i);
}

static void
_bwire_vt_free(void* ptr_v, size_t siz_i)
{
  (void)siz_i;
  c3_free(ptr_v);
}

static inline uint64_t
_gid_hash(_gid_key_t k)
{
  uint64_t v = _rd64(k.b) ^ _rd64(k.b + 8);
  v ^= v >> 33;
  v *= 0xff51afd7ed558ccdULL;
  return v ^ (v >> 33);
}

static inline bool
_gid_cmpr(_gid_key_t a, _gid_key_t b)
{
  return 0 == memcmp(a.b, b.b, 16);
}

static inline _gid_key_t
_make_gid_key(const uint8_t gid[16])
{
  _gid_key_t k;
  memcpy(k.b, gid, 16);
  return k;
}

#define NAME      _grant_ht
#define KEY_TY    _gid_key_t
#define VAL_TY    _grant_t*
#define HASH_FN   _gid_hash
#define CMPR_FN   _gid_cmpr
#define MALLOC_FN _bwire_vt_malloc
#define FREE_FN   _bwire_vt_free
#include "verstable.h"

typedef struct {
  c3_d     ship[2];
  uint32_t life;
  uint32_t rift;
  uint8_t  cry_pub[32];
  uint64_t cached_us;
  bool     valid;
} _pki_ent_t;

typedef enum {
  _TXB_EMPTY   = 0,
  _TXB_LOADING = 1,
  _TXB_READY   = 2,
} _txb_state_e;

typedef struct {
  _txb_state_e state;
  uint32_t     batch_idx;
  uint8_t*     data;
  uint8_t      leaves[U3_BAO_BATCH_VUS * 32];
  uint8_t      sibs[U3_BAO_MAX_SIBS * 32];
  uint8_t      leaf_cnt;
  uint8_t      sib_cnt;
  uint64_t     proof_pkt_no;
  uint64_t     proof_sent_us;
  bool         proof_acked;
  uint64_t     acked_mask[U3_BAO_BATCH_VUS];
  uint64_t     sent_mask[U3_BAO_BATCH_VUS];
  uint64_t     retx_mask[U3_BAO_BATCH_VUS];
  uint64_t     chunk_pkt[U3_BAO_BATCH_VUS][U3_BWIRE_CHUNKS_PER_VU];
  uint64_t     chunk_us[U3_BAO_BATCH_VUS][U3_BWIRE_CHUNKS_PER_VU];
} _tx_batch_t;

typedef struct {
  uint64_t pkt_no;
  uint64_t sent_us;
  uint64_t delivered_at_send;
} _tx_hist_t;

typedef struct _tx_sess_t {
  uint64_t           id;
  uint64_t           session_id;
  u3_bwire_state_e   state;
  u3_bwire_err_e     err;
  c3_d               peer_ship[2];
  struct sockaddr_in peer_addr;
  uint8_t            grant_id[16];
  uint8_t            peer_eb_pub[32];
  uint8_t            rot_y[32];
  uint64_t           len_d;
  uint32_t           n_units;
  uint8_t            key_s2r[32];
  uint8_t            key_r2s[32];
  uint8_t            open_ack_pkt[_BWIRE_ACK_PKT_LEN];
  _replay_t          r2s_replay;
  uint64_t           tx_pkt_no;
  uint32_t           peer_base_vu;
  uint32_t           peer_win_vus;
  uint32_t           inflight_pkts;
  uint64_t           bytes_sent;
  uint64_t           bytes_delivered;
  uint64_t           retransmits;
  uint64_t           max_acked_pkt;
  uint64_t           max_echo_pkt;
  bool               reorder_seen;
  uint64_t           last_rx_us;
  uint64_t           last_tick;
  bool               in_pump;
  bool               pump_again;
  bool               pending_free;
  _cc_t              cc;
  _tx_batch_t        batches[_BWIRE_TX_CACHE_SLOTS];
  uint8_t*           peer_ver_bm;
  _tx_hist_t*        hist;
  struct _tx_sess_t* next;
} _tx_sess_t;

typedef enum {
  _RXS_EMPTY     = 0,
  _RXS_RECEIVING = 1,
  _RXS_VERIFYING = 2,
} _rxs_state_e;

typedef struct {
  _rxs_state_e state;
  uint32_t     vu_idx;
  uint64_t     chunk_mask;
  uint8_t*     buf;
} _rx_slot_t;

typedef struct {
  bool     valid;
  uint32_t batch_idx;
  uint8_t  leaf_cnt;
  uint8_t  leaves[U3_BAO_BATCH_VUS * 32];
} _rx_batch_proof_t;

typedef struct {
  int  fd;
  int  refs;
  bool unlink_on_close;
  char path[768];
} _part_fd_t;

static _part_fd_t*
_part_fd_new(int fd, const char* path)
{
  _part_fd_t* pf = c3_calloc(sizeof(*pf));
  pf->fd   = fd;
  pf->refs = 1;
  if ( path ) {
    snprintf(pf->path, sizeof(pf->path), "%s", path);
  }
  return pf;
}

static void
_part_fd_ref(_part_fd_t* pf)
{
  __sync_fetch_and_add(&pf->refs, 1);
}

static void
_part_fd_unref(_part_fd_t* pf)
{
  if ( !pf ) return;
  if ( 1 == __sync_fetch_and_sub(&pf->refs, 1) ) {
    if ( pf->fd >= 0 ) close(pf->fd);
    if ( pf->unlink_on_close && pf->path[0] ) {
      unlink(pf->path);
    }
    c3_free(pf);
  }
}

typedef struct _rx_waiter_t {
  u3_bwire_stream_wake_cb cb_f;
  void*                   ctx_v;
  struct _rx_waiter_t*    next;
} _rx_waiter_t;

typedef struct _rx_sess_t {
  uint64_t           id;
  uint64_t           session_id;
  u3_bwire_state_e   state;
  u3_bwire_err_e     err;
  u3_bwire_auth_e    auth_mode;
  c3_d               peer_ship[2];
  uint32_t           peer_life;
  uint32_t           peer_rift;
  bool               has_peer_rift;
  uint8_t            peer_cry_pub[32];
  bool               has_peer_key;
  struct sockaddr_in peer_addr;
  bool               has_peer_addr;
  uint8_t            grant_id[16];
  uint8_t            ticket[32];
  uint8_t            rot_y[32];
  uint64_t           len_d;
  uint32_t           n_units;

  uint8_t            e_b_sec[32];
  uint8_t            e_b_pub[32];
  uint8_t            ss_static[32];
  uint8_t            key_init[32];
  uint8_t            key_s2r[32];
  uint8_t            key_r2s[32];
  _replay_t          s2r_replay;
  uint64_t           rx_pkt_no;
  uint64_t           open_sent_us;
  uint32_t           open_tries;

  uint32_t           win_vus;
  uint32_t           base_vu;
  uint32_t           vus_done;
  uint64_t           bytes_recv;
  uint64_t           last_rx_us;
  uint64_t           last_credit_us;
  uint32_t           pkts_since_credit;
  uint64_t           echo_pkt_no;
  uint64_t           echo_rx_us;

  _rx_slot_t*        slots;
  _rx_batch_proof_t  proofs[_BWIRE_RX_BATCH_CACHE];
  uint8_t*           ver_bm;
  uint8_t*           leaf_cvs;
  uint32_t           verifying_cnt;
  bool               commit_queued;
  bool               waiting_our_key;

  char               part_path[768];
  _part_fd_t*        part_fd;
  _rx_waiter_t*      waiters;
  uint32_t           waiter_cnt;
  struct _rx_sess_t* next;
} _rx_sess_t;

struct _u3_bwire {
  uv_loop_t*         lup_u;
  u3_blob*           lob_u;
  u3_bwire_cfg       cfg_u;
  u3_bwire_ops       ops_u;
  uv_timer_t         tim_u;
  bool               tim_open;
  bool               tim_running;
  bool               closing;
  bool               work_rr;
  uint32_t           pending_workers;
  uint32_t           pending_resolves;
  uint64_t           next_id;
  uint64_t           rr_tx_id;
  uint64_t           tick_seq;
  uint64_t           last_key_refresh_us;

  EVP_CIPHER_CTX*    enc_ctx;
  EVP_CIPHER_CTX*    dec_ctx;

  _grant_ht          grants;
  uint32_t           grant_cnt;
  _tx_sess_t*        tx_list;
  uint32_t           tx_cnt;
  _rx_sess_t*        rx_list;
  uint32_t           rx_cnt;
  _rx_waiter_t*      waking_waiters;
  uint32_t           waking_depth;

  _pki_ent_t         pki_cache[_BWIRE_PKI_CACHE_MAX];
  uint32_t           pki_head;

  u3_bwire_xfer_info done_ring[_BWIRE_KEEP_DONE_MAX];
  uint32_t           done_head;
  uint32_t           done_cnt;

  uint64_t           seen_sids[_BWIRE_SEEN_SIDS_MAX];
  uint32_t           seen_head;

  uint64_t           pump_ms;
  uint32_t           pump_pkts;
};

static void _maybe_free_bw(u3_bwire* bw);
static void _tick_cb(uv_timer_t* han_u);
static void _tx_pump(u3_bwire* bw, _tx_sess_t* tx, uint64_t now_us);
static void _tx_schedule_loads(u3_bwire* bw, _tx_sess_t* tx);
static void _bw_pump_workers(u3_bwire* bw);
static void _rx_begin_handshake(u3_bwire* bw, _rx_sess_t* rx);
static void _rx_send_open(u3_bwire* bw, _rx_sess_t* rx, uint64_t now_us);
static void _rx_send_credit(u3_bwire* bw, _rx_sess_t* rx, uint64_t now_us, bool zero_win);
static void _rx_finish(u3_bwire* bw, _rx_sess_t* rx, u3_bwire_state_e st, u3_bwire_err_e err);
static void _tx_finish(u3_bwire* bw, _tx_sess_t* tx, u3_bwire_state_e st, u3_bwire_err_e err);

/* _ensure_timer(): start the periodic timer only while sessions are active.
*/
static void
_ensure_timer(u3_bwire* bw)
{
  if ( bw->closing || !bw->tim_open || bw->tim_running ) return;
  if ( !bw->tx_list && !bw->rx_list ) return;
  uv_timer_start(&bw->tim_u, _tick_cb, bw->cfg_u.tick_ms, bw->cfg_u.tick_ms);
  bw->tim_running = true;
}

static void
_maybe_stop_timer(u3_bwire* bw)
{
  if ( bw->tim_running && !bw->tx_list && !bw->rx_list ) {
    uv_timer_stop(&bw->tim_u);
    bw->tim_running = false;
  }
}

static void
_record_done(u3_bwire* bw, const u3_bwire_xfer_info* inf)
{
  bw->done_ring[bw->done_head] = *inf;
  bw->done_head = (bw->done_head + 1u) % _BWIRE_KEEP_DONE_MAX;
  if ( bw->done_cnt < _BWIRE_KEEP_DONE_MAX ) bw->done_cnt++;
}

static void
_fill_tx_info(const _tx_sess_t* tx, u3_bwire_xfer_info* out)
{
  memset(out, 0, sizeof(*out));
  out->id             = tx->id;
  out->is_rx          = 0;
  out->state          = tx->state;
  out->err            = tx->err;
  out->peer_ship[0]   = tx->peer_ship[0];
  out->peer_ship[1]   = tx->peer_ship[1];
  memcpy(out->rot_y, tx->rot_y, 32);
  out->len_d          = tx->len_d;
  out->vus_done       = tx->peer_base_vu;
  out->vus_total      = tx->n_units;
  out->bytes_sent     = tx->bytes_sent;
  out->bytes_recv     = 0;
  out->retransmits    = tx->retransmits;
  out->srtt_us        = tx->cc.srtt_us;
  out->min_rtt_us     = tx->cc.min_rtt_us;
  out->cwnd_pkts      = _cc_cwnd_pkts(&tx->cc);
  out->btl_bw_bytes_s = tx->cc.btl_bw_bytes_s;
}

static void
_fill_rx_info(const _rx_sess_t* rx, u3_bwire_xfer_info* out)
{
  memset(out, 0, sizeof(*out));
  out->id           = rx->id;
  out->is_rx        = 1;
  out->state        = rx->state;
  out->err          = rx->err;
  out->peer_ship[0] = rx->peer_ship[0];
  out->peer_ship[1] = rx->peer_ship[1];
  memcpy(out->rot_y, rx->rot_y, 32);
  out->len_d        = rx->len_d;
  out->vus_done     = rx->vus_done;
  out->vus_total    = rx->n_units;
  out->bytes_sent   = 0;
  out->bytes_recv   = rx->bytes_recv;
}

static void
_free_grant(_grant_t* g)
{
  if ( !g ) return;
  OPENSSL_cleanse(g->ticket, 32);
  c3_free(g);
}

static _grant_t*
_find_grant(u3_bwire* bw, const uint8_t grant_id[16])
{
  _grant_ht_itr itr = _grant_ht_get(&bw->grants, _make_gid_key(grant_id));
  if ( _grant_ht_is_end(itr) ) return NULL;
  return itr.data->val;
}

static void
_erase_grant(u3_bwire* bw, const uint8_t grant_id[16])
{
  _grant_ht_itr itr = _grant_ht_get(&bw->grants, _make_gid_key(grant_id));
  if ( _grant_ht_is_end(itr) ) return;
  _grant_t* g = itr.data->val;
  _grant_ht_erase_itr(&bw->grants, itr);
  if ( bw->grant_cnt > 0 ) bw->grant_cnt--;
  _free_grant(g);
}

static void
_purge_expired_grants(u3_bwire* bw, uint64_t now_us)
{
  _grant_ht_itr itr = _grant_ht_first(&bw->grants);
  while ( !_grant_ht_is_end(itr) ) {
    _grant_t* g = itr.data->val;
    if ( now_us >= g->expires_us ) {
      itr = _grant_ht_erase_itr(&bw->grants, itr);
      if ( bw->grant_cnt > 0 ) bw->grant_cnt--;
      _free_grant(g);
    }
    else {
      itr = _grant_ht_next(itr);
    }
  }
}

static _tx_sess_t*
_find_tx_by_sid(u3_bwire* bw, uint64_t sid)
{
  for ( _tx_sess_t* t = bw->tx_list; t; t = t->next ) {
    if ( t->session_id == sid ) return t;
  }
  return NULL;
}

static _tx_sess_t*
_find_tx_by_id(u3_bwire* bw, uint64_t id)
{
  for ( _tx_sess_t* t = bw->tx_list; t; t = t->next ) {
    if ( t->id == id ) return t;
  }
  return NULL;
}

static _rx_sess_t*
_find_rx_by_sid(u3_bwire* bw, uint64_t sid)
{
  for ( _rx_sess_t* r = bw->rx_list; r; r = r->next ) {
    if ( r->session_id == sid ) return r;
  }
  return NULL;
}

static _rx_sess_t*
_find_rx_by_id(u3_bwire* bw, uint64_t id)
{
  for ( _rx_sess_t* r = bw->rx_list; r; r = r->next ) {
    if ( r->id == id ) return r;
  }
  return NULL;
}

/* _pki_lookup(): fetch fresh cached PKI entry for [ship], expiring past TTL.
*/
static bool
_pki_lookup(u3_bwire* bw, const c3_d ship[2], uint64_t now_us,
            uint32_t* out_life, uint32_t* out_rift, uint8_t out_pub[32])
{
  for ( uint32_t i = 0; i < _BWIRE_PKI_CACHE_MAX; i++ ) {
    _pki_ent_t* e = &bw->pki_cache[i];
    if ( e->valid && _ship_eq(e->ship, ship) ) {
      if ( (now_us < e->cached_us) ||
           ((now_us - e->cached_us) >= _BWIRE_PKI_TTL_US) )
      {
        e->valid = false;
        return false;
      }
      if ( out_life ) *out_life = e->life;
      if ( out_rift ) *out_rift = e->rift;
      if ( out_pub )  memcpy(out_pub, e->cry_pub, 32);
      return true;
    }
  }
  return false;
}

static void
_pki_store(u3_bwire* bw, const c3_d ship[2], uint32_t life, uint32_t rift,
           const uint8_t pub[32], uint64_t now_us)
{
  for ( uint32_t i = 0; i < _BWIRE_PKI_CACHE_MAX; i++ ) {
    _pki_ent_t* e = &bw->pki_cache[i];
    if ( e->valid && _ship_eq(e->ship, ship) ) {
      e->life      = life;
      e->rift      = rift;
      e->cached_us = now_us;
      memcpy(e->cry_pub, pub, 32);
      return;
    }
  }
  _pki_ent_t* e = &bw->pki_cache[bw->pki_head];
  bw->pki_head  = (bw->pki_head + 1u) % _BWIRE_PKI_CACHE_MAX;
  e->valid      = true;
  e->ship[0]    = ship[0];
  e->ship[1]    = ship[1];
  e->life       = life;
  e->rift       = rift;
  e->cached_us  = now_us;
  memcpy(e->cry_pub, pub, 32);
}

static void
_maybe_refresh_our_keys(u3_bwire* bw, uint64_t now_us)
{
  if ( !bw->ops_u.refresh_keys ) return;
  if ( (0 != bw->last_key_refresh_us) &&
       (now_us >= bw->last_key_refresh_us) &&
       ((now_us - bw->last_key_refresh_us) < _BWIRE_KEY_REFRESH_US) )
  {
    return;
  }
  bw->last_key_refresh_us = now_us;
  bw->ops_u.refresh_keys(bw->ops_u.ctx_v);
}

static void
_send_pkt(u3_bwire* bw, const struct sockaddr_in* dst,
          const uint8_t* buf, size_t len)
{
  if ( bw->ops_u.send_udp ) {
    bw->ops_u.send_udp(bw->ops_u.ctx_v, dst, buf, len);
  }
}

static void
_put_hdr(uint8_t* buf, uint8_t type, uint8_t auth_mode, uint64_t sid)
{
  buf[0] = (uint8_t)U3_BWIRE_VER;
  buf[1] = type;
  buf[2] = 0u;
  buf[3] = auth_mode;
  c3_etch_half(buf + 4, U3_BWIRE_COOKIE);
  c3_etch_chub(buf + 8, sid);
}

static bool
_seal_and_send(u3_bwire* bw, const struct sockaddr_in* dst,
               const uint8_t key[32], uint32_t dir, uint64_t pkt_no,
               uint8_t* pkt, size_t aad_len, const uint8_t* pt, size_t pt_len)
{
  if ( !_aead_seal(bw->enc_ctx, key, dir, pkt_no, pkt, aad_len, pt, pt_len,
                   pkt + aad_len, pkt + aad_len + pt_len) )
  {
    return false;
  }
  struct sockaddr_in copy = *dst;
  _send_pkt(bw, &copy, pkt, aad_len + pt_len + _BWIRE_TAG_LEN);
  return true;
}

static void
_send_ctrl(u3_bwire* bw, const struct sockaddr_in* dst,
           uint8_t type, uint64_t sid, uint32_t dir, uint64_t pkt_no,
           const uint8_t key[32], uint32_t reason)
{
  uint8_t pkt[_BWIRE_CTRL_PKT_LEN];
  uint8_t pt[4];
  _put_hdr(pkt, type, 0, sid);
  c3_etch_chub(pkt + 16, pkt_no);
  c3_etch_half(pt, reason);
  (void)_seal_and_send(bw, dst, key, dir, pkt_no,
                       pkt, _BWIRE_CTRL_AAD_LEN, pt, 4);
}

/* _sanitize_wire_err(): map untrusted CANCEL reason codes through a whitelist.
*/
static u3_bwire_err_e
_sanitize_wire_err(uint32_t rsn)
{
  switch ( rsn ) {
    case U3_BWIRE_ERR_CANCELLED:
    case U3_BWIRE_ERR_REVOKED:
    case U3_BWIRE_ERR_IO:
    case U3_BWIRE_ERR_LIMIT:
    case U3_BWIRE_ERR_PROTO:
    case U3_BWIRE_ERR_TIMEOUT:
      return (u3_bwire_err_e)rsn;
    default:
      return U3_BWIRE_ERR_CANCELLED;
  }
}

/* _free_tx_sess(): release sender session memory and cleanse session keys.
*/
static void
_free_tx_sess(_tx_sess_t* tx)
{
  for ( uint32_t i = 0; i < _BWIRE_TX_CACHE_SLOTS; i++ ) {
    c3_free(tx->batches[i].data);
    tx->batches[i].data = NULL;
  }
  c3_free(tx->peer_ver_bm);
  tx->peer_ver_bm = NULL;
  c3_free(tx->hist);
  tx->hist = NULL;
  OPENSSL_cleanse(tx->key_s2r, 32);
  OPENSSL_cleanse(tx->key_r2s, 32);
  if ( tx->in_pump ) {
    tx->pending_free = true;
    return;
  }
  c3_free(tx);
}

static void
_tx_finish(u3_bwire* bw, _tx_sess_t* tx, u3_bwire_state_e st, u3_bwire_err_e err)
{
  tx->state = st;
  tx->err   = err;

  bw->seen_sids[bw->seen_head] = tx->session_id;
  bw->seen_head = (bw->seen_head + 1u) % _BWIRE_SEEN_SIDS_MAX;

  u3_bwire_xfer_info inf;
  _fill_tx_info(tx, &inf);
  _record_done(bw, &inf);

  _tx_sess_t** pp = &bw->tx_list;
  while ( *pp ) {
    if ( *pp == tx ) {
      *pp = tx->next;
      bw->tx_cnt--;
      break;
    }
    pp = &(*pp)->next;
  }
  _free_tx_sess(tx);
  _maybe_stop_timer(bw);
}

/* _bw_drain_waking(): pop and fire queued waiters one at a time so any
**   re-entrant u3_bwire_unwatch_rx() safely cancels sibling waiters before
**   they are invoked.
*/
static void
_bw_drain_waking(u3_bwire* bw)
{
  if ( bw->waking_depth > 0 ) return;
  bw->waking_depth++;
  while ( bw->waking_waiters ) {
    _rx_waiter_t*           cur  = bw->waking_waiters;
    bw->waking_waiters           = cur->next;
    u3_bwire_stream_wake_cb cb_f = cur->cb_f;
    void*                   ctx  = cur->ctx_v;
    c3_free(cur);
    if ( cb_f ) cb_f(ctx);
  }
  bw->waking_depth--;
}

static void
_rx_wake_waiters(u3_bwire* bw, _rx_sess_t* rx)
{
  if ( !rx || !rx->waiters ) return;
  _rx_waiter_t* tail = rx->waiters;
  while ( tail->next ) tail = tail->next;
  tail->next         = bw->waking_waiters;
  bw->waking_waiters = rx->waiters;
  rx->waiters        = NULL;
  rx->waiter_cnt     = 0;
  _bw_drain_waking(bw);
}

/* _free_rx_sess(): release receiver session memory, staging file, and keys.
*/
static void
_free_rx_sess(_rx_sess_t* rx)
{
  while ( rx->waiters ) {
    _rx_waiter_t* nxt = rx->waiters->next;
    c3_free(rx->waiters);
    rx->waiters = nxt;
  }
  if ( rx->part_fd ) {
    rx->part_fd->unlink_on_close = true;
    _part_fd_unref(rx->part_fd);
    rx->part_fd = NULL;
  }
  else if ( rx->part_path[0] ) {
    unlink(rx->part_path);
  }
  if ( rx->slots ) {
    for ( uint32_t i = 0; i < rx->win_vus; i++ ) {
      c3_free(rx->slots[i].buf);
    }
    c3_free(rx->slots);
  }
  c3_free(rx->ver_bm);
  c3_free(rx->leaf_cvs);
  OPENSSL_cleanse(rx->e_b_sec, 32);
  OPENSSL_cleanse(rx->ss_static, 32);
  OPENSSL_cleanse(rx->key_init, 32);
  OPENSSL_cleanse(rx->key_s2r, 32);
  OPENSSL_cleanse(rx->key_r2s, 32);
  c3_free(rx);
}

static void
_rx_finish(u3_bwire* bw, _rx_sess_t* rx, u3_bwire_state_e st, u3_bwire_err_e err)
{
  rx->state = st;
  rx->err   = err;

  u3_bwire_xfer_info inf;
  _fill_rx_info(rx, &inf);
  _record_done(bw, &inf);

  c3_d    id     = rx->id;
  uint8_t rot[32];
  memcpy(rot, rx->rot_y, 32);
  c3_d    len_d  = rx->len_d;
  bool    notify = !bw->closing;

  if ( rx->waiters ) {
    _rx_waiter_t* tail = rx->waiters;
    while ( tail->next ) tail = tail->next;
    tail->next         = bw->waking_waiters;
    bw->waking_waiters = rx->waiters;
    rx->waiters        = NULL;
    rx->waiter_cnt     = 0;
  }

  _rx_sess_t** pp = &bw->rx_list;
  while ( *pp ) {
    if ( *pp == rx ) {
      *pp = rx->next;
      bw->rx_cnt--;
      break;
    }
    pp = &(*pp)->next;
  }
  _free_rx_sess(rx);
  _maybe_stop_timer(bw);

  _bw_drain_waking(bw);

  if ( notify && bw->ops_u.on_pull_done ) {
    bw->ops_u.on_pull_done(bw->ops_u.ctx_v, id, err, rot, len_d);
  }
}

/* _tx_load_work_cb(): read and verify an 8-VU batch on a libuv worker thread.
*/
typedef struct {
  uv_work_t req;
  u3_bwire* bw;
  u3_blob*  lob_u;
  uint64_t  tx_id;
  uint32_t  slot_idx;
  uint32_t  batch_idx;
  uint8_t   rot_y[32];
  uint64_t  len_d;
  uint8_t*  data;
  size_t    data_len;
  uint8_t   leaves[U3_BAO_BATCH_VUS * 32];
  uint8_t   sibs[U3_BAO_MAX_SIBS * 32];
  uint8_t   leaf_cnt;
  uint8_t   sib_cnt;
  c3_o      ok;
} _tx_load_work_t;

static void
_tx_load_work_cb(uv_work_t* req)
{
  _tx_load_work_t* w = (_tx_load_work_t*)req->data;
  w->ok = u3_blob_read_vu_batch(w->lob_u, w->rot_y, w->len_d, w->batch_idx,
                                w->data, &w->data_len,
                                w->leaves, &w->leaf_cnt,
                                w->sibs, &w->sib_cnt);
}

static void
_tx_load_after_cb(uv_work_t* req, int status)
{
  _tx_load_work_t* w  = (_tx_load_work_t*)req->data;
  u3_bwire*        bw = w->bw;

  bw->pending_workers--;
  u3_blob_close(w->lob_u);

  if ( bw->closing ) {
    c3_free(w->data);
    c3_free(w);
    _maybe_free_bw(bw);
    return;
  }

  _tx_sess_t* tx = _find_tx_by_id(bw, w->tx_id);
  if ( !tx || (U3_BWIRE_ST_ACTIVE != tx->state) ) {
    c3_free(w->data);
    c3_free(w);
    _bw_pump_workers(bw);
    return;
  }

  _tx_batch_t* b = &tx->batches[w->slot_idx];
  if ( (0 != status) || (c3y != w->ok) ) {
    c3_free(w->data);
    c3_free(w);
    _send_ctrl(bw, &tx->peer_addr, _BWIRE_PKT_CANCEL, tx->session_id,
               _BWIRE_DIR_S2R, ++tx->tx_pkt_no, tx->key_s2r, U3_BWIRE_ERR_IO);
    _tx_finish(bw, tx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_IO);
    _bw_pump_workers(bw);
    return;
  }

  if ( (_TXB_LOADING != b->state) || (b->batch_idx != w->batch_idx) ) {
    c3_free(w->data);
    c3_free(w);
    _bw_pump_workers(bw);
    return;
  }

  c3_free(b->data);
  b->data          = w->data;
  b->leaf_cnt      = w->leaf_cnt;
  b->sib_cnt       = w->sib_cnt;
  memcpy(b->leaves, w->leaves, sizeof(b->leaves));
  memcpy(b->sibs,   w->sibs,   sizeof(b->sibs));
  b->proof_pkt_no  = 0;
  b->proof_sent_us = 0;
  b->proof_acked   = false;
  memset(b->acked_mask, 0, sizeof(b->acked_mask));
  memset(b->sent_mask,  0, sizeof(b->sent_mask));
  memset(b->retx_mask,  0, sizeof(b->retx_mask));
  memset(b->chunk_pkt,  0, sizeof(b->chunk_pkt));
  memset(b->chunk_us,   0, sizeof(b->chunk_us));
  for ( uint32_t j = 0; j < b->leaf_cnt; j++ ) {
    uint32_t vu_idx = b->batch_idx * U3_BAO_BATCH_VUS + j;
    if ( (vu_idx < tx->n_units) &&
         ((vu_idx < tx->peer_base_vu) ||
          (0 != ((tx->peer_ver_bm[vu_idx >> 3] >> (vu_idx & 7u)) & 1u))) )
    {
      b->acked_mask[j] = _vu_full_mask(tx->len_d, vu_idx);
    }
  }
  b->state = _TXB_READY;

  c3_free(w);

  _tx_pump(bw, tx, _now_us());
  _bw_pump_workers(bw);
}

/* _tx_schedule_loads(): queue async batch reads covering the receiver window.
*/
static void
_tx_schedule_loads(u3_bwire* bw, _tx_sess_t* tx)
{
  if ( U3_BWIRE_ST_ACTIVE != tx->state ) return;

  for ( uint32_t s = 0; s < _BWIRE_TX_CACHE_SLOTS; s++ ) {
    _tx_batch_t* b = &tx->batches[s];
    if ( (_TXB_READY == b->state) &&
         (((uint64_t)b->batch_idx * U3_BAO_BATCH_VUS + b->leaf_cnt) <= tx->peer_base_vu) )
    {
      //  retain b->data across slot reuse to avoid 512 KiB musl mmap churn
      //
      b->state = _TXB_EMPTY;
    }
  }

  if ( tx->peer_base_vu >= tx->n_units ) return;

  uint32_t max_vu = tx->peer_base_vu + tx->peer_win_vus;
  if ( max_vu > tx->n_units ) max_vu = tx->n_units;
  if ( max_vu <= tx->peer_base_vu ) return;

  uint32_t b_start = tx->peer_base_vu / U3_BAO_BATCH_VUS;
  uint32_t b_end   = (max_vu - 1u) / U3_BAO_BATCH_VUS;

  for ( uint32_t bi = b_start; bi <= b_end; bi++ ) {
    if ( bw->pending_workers >= _BWIRE_MAX_WORKERS ) break;

    bool present = false;
    int  empty   = -1;
    for ( uint32_t s = 0; s < _BWIRE_TX_CACHE_SLOTS; s++ ) {
      if ( (_TXB_EMPTY != tx->batches[s].state) && (tx->batches[s].batch_idx == bi) ) {
        present = true;
        break;
      }
      if ( (_TXB_EMPTY == tx->batches[s].state) && (empty < 0) ) {
        empty = (int)s;
      }
    }
    if ( present || (empty < 0) ) continue;

    _tx_batch_t* b = &tx->batches[empty];
    b->state     = _TXB_LOADING;
    b->batch_idx = bi;

    _tx_load_work_t* w = c3_calloc(sizeof(*w));
    w->req.data   = w;
    w->bw         = bw;
    w->lob_u      = bw->lob_u;
    u3_blob_ref(w->lob_u);
    w->tx_id      = tx->id;
    w->slot_idx   = (uint32_t)empty;
    w->batch_idx  = bi;
    memcpy(w->rot_y, tx->rot_y, 32);
    w->len_d      = tx->len_d;
    w->data       = b->data ? b->data
                            : c3_malloc(U3_BAO_BATCH_VUS * U3_BAO_VU_SIZE);
    b->data       = NULL;
    w->ok         = c3n;

    bw->pending_workers++;
    if ( 0 != uv_queue_work(bw->lup_u, &w->req, _tx_load_work_cb, _tx_load_after_cb) ) {
      bw->pending_workers--;
      b->data  = w->data;
      b->state = _TXB_EMPTY;
      u3_blob_close(w->lob_u);
      c3_free(w);
      return;
    }
  }
}

static void
_tx_record_hist(_tx_sess_t* tx, uint64_t pkt_no, uint64_t now_us)
{
  _tx_hist_t* h        = &tx->hist[pkt_no & _BWIRE_TX_HIST_MASK];
  h->pkt_no            = pkt_no;
  h->sent_us           = now_us;
  h->delivered_at_send = tx->bytes_delivered;
}

static bool
_tx_lookup_hist(const _tx_sess_t* tx, uint64_t pkt_no,
                uint64_t* out_sent_us, uint64_t* out_deliv)
{
  const _tx_hist_t* h = &tx->hist[pkt_no & _BWIRE_TX_HIST_MASK];
  if ( h->pkt_no != pkt_no ) return false;
  *out_sent_us = h->sent_us;
  *out_deliv   = h->delivered_at_send;
  return true;
}

/* _tx_send_proof(): encrypt and send an 8-VU Bao batch proof packet.
*/
static void
_tx_send_proof(u3_bwire* bw, _tx_sess_t* tx, _tx_batch_t* b, uint64_t now_us)
{
  size_t  hash_bytes = ((size_t)b->leaf_cnt + (size_t)b->sib_cnt) * 32u;
  uint8_t pt[U3_BWIRE_MAX_PKT];
  uint8_t pkt[U3_BWIRE_MAX_PKT];

  if ( (_BWIRE_PROOF_AAD_LEN + hash_bytes + _BWIRE_TAG_LEN) > sizeof(pkt) ) return;

  uint64_t pno = ++tx->tx_pkt_no;
  _put_hdr(pkt, _BWIRE_PKT_PROOF, 0, tx->session_id);
  c3_etch_chub(pkt + 16, pno);
  c3_etch_half(pkt + 24, b->batch_idx);
  pkt[28] = b->leaf_cnt;
  pkt[29] = b->sib_cnt;
  pkt[30] = 0;
  pkt[31] = 0;

  memcpy(pt, b->leaves, (size_t)b->leaf_cnt * 32u);
  if ( b->sib_cnt > 0 ) {
    memcpy(pt + (size_t)b->leaf_cnt * 32u, b->sibs, (size_t)b->sib_cnt * 32u);
  }

  if ( !_aead_seal(bw->enc_ctx, tx->key_s2r, _BWIRE_DIR_S2R, pno,
                   pkt, _BWIRE_PROOF_AAD_LEN, pt, hash_bytes,
                   pkt + _BWIRE_PROOF_AAD_LEN,
                   pkt + _BWIRE_PROOF_AAD_LEN + hash_bytes) )
  {
    return;
  }

  size_t plen      = _BWIRE_PROOF_AAD_LEN + hash_bytes + _BWIRE_TAG_LEN;
  b->proof_pkt_no  = pno;
  b->proof_sent_us = now_us;
  tx->bytes_sent  += plen;
  _tx_record_hist(tx, pno, now_us);
  struct sockaddr_in dst = tx->peer_addr;
  _send_pkt(bw, &dst, pkt, plen);
}

/* _tx_send_chunk(): encrypt and send one 1 KiB chunk inside a VU.
*/
static void
_tx_send_chunk(u3_bwire* bw, _tx_sess_t* tx, _tx_batch_t* b,
               uint32_t j, uint32_t c, uint64_t now_us)
{
  uint32_t vu_idx = b->batch_idx * U3_BAO_BATCH_VUS + j;
  uint32_t clen   = _chunk_len(tx->len_d, vu_idx, c);
  uint8_t  pkt[U3_BWIRE_MAX_PKT];

  uint64_t pno = ++tx->tx_pkt_no;
  _put_hdr(pkt, _BWIRE_PKT_DATA, 0, tx->session_id);
  c3_etch_chub(pkt + 16, pno);
  c3_etch_half(pkt + 24, vu_idx);
  pkt[28] = (uint8_t)c;
  pkt[29] = 0u;
  c3_etch_short(pkt + 30, (uint16_t)clen);

  const uint8_t* src = (clen > 0)
                       ? (b->data + (size_t)j * U3_BAO_VU_SIZE + (size_t)c * U3_BWIRE_CHUNK_SIZE)
                       : NULL;

  if ( !_aead_seal(bw->enc_ctx, tx->key_s2r, _BWIRE_DIR_S2R, pno,
                   pkt, _BWIRE_DATA_AAD_LEN, src, clen,
                   pkt + _BWIRE_DATA_AAD_LEN,
                   pkt + _BWIRE_DATA_AAD_LEN + clen) )
  {
    return;
  }

  size_t plen = _BWIRE_DATA_AAD_LEN + clen + _BWIRE_TAG_LEN;
  if ( b->chunk_pkt[j][c] > 0 ) {
    tx->retransmits++;
    b->retx_mask[j] |= (1ULL << c);
  }
  b->sent_mask[j]    |= (1ULL << c);
  b->chunk_pkt[j][c]  = pno;
  b->chunk_us[j][c]   = now_us;
  tx->inflight_pkts++;
  tx->bytes_sent     += plen;
  _tx_record_hist(tx, pno, now_us);
  struct sockaddr_in dst = tx->peer_addr;
  _send_pkt(bw, &dst, pkt, plen);
}

/* _tx_pump(): send paced PROOF and DATA packets within cwnd and socket budget.
*/
static void
_tx_pump(u3_bwire* bw, _tx_sess_t* tx, uint64_t now_us)
{
  if ( tx->in_pump ) {
    tx->pump_again = true;
    return;
  }
  if ( U3_BWIRE_ST_ACTIVE != tx->state ) return;

  tx->in_pump = true;

  do {
    tx->pump_again = false;
    if ( U3_BWIRE_ST_ACTIVE != tx->state ) break;

    //  respect shared UDP socket backpressure so Ames packets stay responsive
    //
    if ( bw->ops_u.udp_queue_bytes &&
         (bw->ops_u.udp_queue_bytes(bw->ops_u.ctx_v) >= _BWIRE_UDP_Q_CAP) )
    {
      break;
    }

    uint64_t cur_ms = uv_now(bw->lup_u);
    if ( cur_ms != bw->pump_ms ) {
      bw->pump_ms   = cur_ms;
      bw->pump_pkts = 0;
    }
    if ( bw->pump_pkts >= _BWIRE_TICK_PKT_BUDGET ) {
      bw->rr_tx_id = tx->id;
      break;
    }

    _tx_schedule_loads(bw, tx);

    //  refill pacing token bucket
    //
    {
      uint64_t dt_us = (now_us > tx->cc.last_pace_us)
                       ? (now_us - tx->cc.last_pace_us) : 0;
      tx->cc.last_pace_us = now_us;
      double add = (_cc_pacing_bps(&tx->cc) * (double)dt_us) / 1e6;
      tx->cc.tokens_bytes += add;
      double cap = (double)_BWIRE_MAX_BURST_PKTS * (double)_BWIRE_DATA_PKT_LEN;
      if ( tx->cc.tokens_bytes > cap ) tx->cc.tokens_bytes = cap;
    }

    uint32_t cwnd   = _cc_cwnd_pkts(&tx->cc);
    uint32_t max_vu = tx->peer_base_vu + tx->peer_win_vus;
    if ( max_vu > tx->n_units ) max_vu = tx->n_units;
    if ( max_vu <= tx->peer_base_vu ) break;

    uint32_t burst = 0;
    bool     stop  = false;

    //  walk cached READY batches in ascending batch_idx order
    //
    uint32_t order[_BWIRE_TX_CACHE_SLOTS];
    uint32_t nready = 0;
    for ( uint32_t s = 0; s < _BWIRE_TX_CACHE_SLOTS; s++ ) {
      if ( _TXB_READY == tx->batches[s].state ) order[nready++] = s;
    }
    for ( uint32_t i = 1; i < nready; i++ ) {
      uint32_t k = order[i];
      uint32_t j = i;
      while ( (j > 0) &&
              (tx->batches[order[j - 1]].batch_idx > tx->batches[k].batch_idx) )
      {
        order[j] = order[j - 1];
        j--;
      }
      order[j] = k;
    }

    for ( uint32_t oi = 0;
          !stop && (oi < nready) && (burst < _BWIRE_MAX_BURST_PKTS) &&
          (bw->pump_pkts < _BWIRE_TICK_PKT_BUDGET);
          oi++ )
    {
      _tx_batch_t* b         = &tx->batches[order[oi]];
      uint32_t     want_bidx = b->batch_idx;

      if ( ((uint64_t)want_bidx * U3_BAO_BATCH_VUS) >= max_vu ) {
        continue;
      }

      if ( !b->proof_acked && (0 == b->proof_pkt_no) ) {
        if ( tx->cc.tokens_bytes < 512.0 ) { stop = true; break; }
        tx->cc.tokens_bytes -= 512.0;
        bw->pump_pkts++;
        burst++;
        _tx_send_proof(bw, tx, b, now_us);
        if ( tx->pending_free || (U3_BWIRE_ST_ACTIVE != tx->state) ) {
          stop = true;
          break;
        }
        if ( (_TXB_READY != b->state) || (b->batch_idx != want_bidx) ) {
          continue;
        }
      }

      for ( uint32_t j = 0;
            !stop && (j < b->leaf_cnt) && (burst < _BWIRE_MAX_BURST_PKTS) &&
            (bw->pump_pkts < _BWIRE_TICK_PKT_BUDGET);
            j++ )
      {
        uint32_t vu_idx = want_bidx * U3_BAO_BATCH_VUS + j;
        if ( vu_idx < tx->peer_base_vu ) continue;
        if ( vu_idx >= max_vu ) break;

        uint64_t fmask = _vu_full_mask(tx->len_d, vu_idx);
        uint64_t todo  = fmask & ~(b->acked_mask[j] | b->sent_mask[j]);

        while ( todo && (burst < _BWIRE_MAX_BURST_PKTS) &&
                (bw->pump_pkts < _BWIRE_TICK_PKT_BUDGET) )
        {
          if ( tx->inflight_pkts >= cwnd ) { stop = true; break; }
          if ( tx->cc.tokens_bytes < (double)_BWIRE_DATA_PKT_LEN ) {
            stop = true;
            break;
          }
          uint32_t c = (uint32_t)c3_tz_d(todo);
          todo &= ~(1ULL << c);
          tx->cc.tokens_bytes -= (double)_BWIRE_DATA_PKT_LEN;
          bw->pump_pkts++;
          burst++;
          _tx_send_chunk(bw, tx, b, j, c, now_us);
          if ( tx->pending_free || (U3_BWIRE_ST_ACTIVE != tx->state) ) {
            stop = true;
            break;
          }
          if ( (_TXB_READY != b->state) || (b->batch_idx != want_bidx) ) {
            break;
          }
        }
        if ( !stop &&
             ((_TXB_READY != b->state) || (b->batch_idx != want_bidx)) )
        {
          break;
        }
      }
    }

    if ( !tx->pending_free && (bw->pump_pkts >= _BWIRE_TICK_PKT_BUDGET) ) {
      bw->rr_tx_id = tx->id;
      break;
    }
    now_us = _now_us();
  } while ( !tx->pending_free && tx->pump_again &&
            (U3_BWIRE_ST_ACTIVE == tx->state) &&
            (bw->pump_pkts < _BWIRE_TICK_PKT_BUDGET) );

  tx->in_pump = false;
  if ( tx->pending_free ) {
    c3_free(tx);
  }
}

/* _rx_ver_work_cb(): verify VU BLAKE3 leaf CV and write VU to staging file.
*/
typedef struct {
  uv_work_t   req;
  u3_bwire*   bw;
  u3_blob*    lob_u;
  uint64_t    rx_id;
  uint32_t    slot_idx;
  uint32_t    vu_idx;
  uint32_t    vu_len;
  uint32_t    n_units;
  uint8_t     exp_cv[32];
  uint8_t     got_cv[32];
  uint8_t*    buf;
  _part_fd_t* part_fd;
  bool        corrupt;
  bool        io_err;
} _rx_ver_work_t;

static void
_rx_ver_work_cb(uv_work_t* req)
{
  _rx_ver_work_t* w = (_rx_ver_work_t*)req->data;
  u3_bao_vu_cv(w->vu_len ? w->buf : NULL, w->vu_len, w->vu_idx,
               (1u == w->n_units), w->got_cv);
  if ( 0 != CRYPTO_memcmp(w->got_cv, w->exp_cv, 32) ) {
    w->corrupt = true;
    return;
  }
  if ( w->vu_len > 0 ) {
    if ( (0 == (w->vu_idx & 63u)) && (c3n == u3_blob_has_room(w->lob_u)) ) {
      w->io_err = true;
      return;
    }
    if ( 0 != u3_bao_pwrite_all(w->part_fd->fd, w->buf, w->vu_len,
                                (uint64_t)w->vu_idx * U3_BAO_VU_SIZE) )
    {
      w->io_err = true;
    }
  }
}

/* _rx_commit_work_cb(): durably commit a fully verified staging file.
*/
typedef struct {
  uv_work_t req;
  u3_bwire* bw;
  u3_blob*  lob_u;
  uint64_t  rx_id;
  char      part_path[768];
  uint8_t   rot_y[32];
  uint64_t  len_d;
  uint32_t  n_units;
  uint8_t*  leaf_cvs;
  c3_o      ok;
} _rx_commit_work_t;

static void
_rx_commit_work_cb(uv_work_t* req)
{
  _rx_commit_work_t* w = (_rx_commit_work_t*)req->data;
  w->ok = u3_blob_commit_verified(w->lob_u, w->part_path, w->rot_y,
                                  w->len_d, w->leaf_cvs, w->n_units);
}

static void
_rx_commit_after_cb(uv_work_t* req, int status)
{
  _rx_commit_work_t* w  = (_rx_commit_work_t*)req->data;
  u3_bwire*          bw = w->bw;
  c3_o               ok = (0 == status) ? w->ok : c3n;

  bw->pending_workers--;
  u3_blob_close(w->lob_u);
  c3_free(w->leaf_cvs);

  //  worker owns w->part_path exclusively during COMMITTING, unlink on fail
  //
  if ( (c3y != ok) && w->part_path[0] ) {
    unlink(w->part_path);
  }

  if ( bw->closing ) {
    c3_free(w);
    _maybe_free_bw(bw);
    return;
  }

  _rx_sess_t* rx = _find_rx_by_id(bw, w->rx_id);
  c3_free(w);

  if ( rx ) {
    if ( c3y == ok ) {
      //  send two DONE control packets with distinct packet numbers so a
      //  single drop does not leave the sender waiting for idle timeout
      //
      _send_ctrl(bw, &rx->peer_addr, _BWIRE_PKT_DONE, rx->session_id,
                 _BWIRE_DIR_R2S, ++rx->rx_pkt_no, rx->key_r2s, U3_BWIRE_OK);
      _send_ctrl(bw, &rx->peer_addr, _BWIRE_PKT_DONE, rx->session_id,
                 _BWIRE_DIR_R2S, ++rx->rx_pkt_no, rx->key_r2s, U3_BWIRE_OK);
      _rx_finish(bw, rx, U3_BWIRE_ST_DONE, U3_BWIRE_OK);
    }
    else {
      _send_ctrl(bw, &rx->peer_addr, _BWIRE_PKT_CANCEL, rx->session_id,
                 _BWIRE_DIR_R2S, ++rx->rx_pkt_no, rx->key_r2s, U3_BWIRE_ERR_IO);
      _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_IO);
    }
  }
  _bw_pump_workers(bw);
}

static void
_rx_maybe_commit(u3_bwire* bw, _rx_sess_t* rx)
{
  if ( rx->commit_queued || (rx->verifying_cnt > 0) ) return;
  if ( rx->vus_done < rx->n_units ) return;

  rx->commit_queued  = true;
  rx->state          = U3_BWIRE_ST_COMMITTING;
  rx->last_credit_us = _now_us();

  if ( rx->part_fd ) {
    _part_fd_unref(rx->part_fd);
    rx->part_fd = NULL;
  }

  _rx_commit_work_t* w = c3_calloc(sizeof(*w));
  w->req.data = w;
  w->bw       = bw;
  w->lob_u    = bw->lob_u;
  u3_blob_ref(w->lob_u);
  w->rx_id    = rx->id;
  snprintf(w->part_path, sizeof(w->part_path), "%s", rx->part_path);
  rx->part_path[0] = '\0';
  memcpy(w->rot_y, rx->rot_y, 32);
  w->len_d    = rx->len_d;
  w->n_units  = rx->n_units;
  w->leaf_cvs = rx->leaf_cvs;
  rx->leaf_cvs = NULL;
  w->ok       = c3n;

  bw->pending_workers++;
  if ( 0 != uv_queue_work(bw->lup_u, &w->req, _rx_commit_work_cb, _rx_commit_after_cb) ) {
    bw->pending_workers--;
    if ( w->part_path[0] ) unlink(w->part_path);
    u3_blob_close(w->lob_u);
    c3_free(w->leaf_cvs);
    c3_free(w);
    _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_IO);
  }
}

static bool
_rx_bm_has(const _rx_sess_t* rx, uint32_t vu_idx)
{
  return 0 != ((rx->ver_bm[vu_idx >> 3] >> (vu_idx & 7u)) & 1u);
}

static void
_rx_bm_set(_rx_sess_t* rx, uint32_t vu_idx)
{
  rx->ver_bm[vu_idx >> 3] |= (uint8_t)(1u << (vu_idx & 7u));
}

static _rx_batch_proof_t*
_rx_find_proof(_rx_sess_t* rx, uint32_t batch_idx)
{
  for ( uint32_t i = 0; i < _BWIRE_RX_BATCH_CACHE; i++ ) {
    if ( rx->proofs[i].valid && (rx->proofs[i].batch_idx == batch_idx) ) {
      return &rx->proofs[i];
    }
  }
  return NULL;
}

static void
_rx_ver_after_cb(uv_work_t* req, int status)
{
  _rx_ver_work_t* w  = (_rx_ver_work_t*)req->data;
  u3_bwire*       bw = w->bw;

  bw->pending_workers--;
  _part_fd_unref(w->part_fd);
  u3_blob_close(w->lob_u);

  if ( bw->closing ) {
    c3_free(w->buf);
    c3_free(w);
    _maybe_free_bw(bw);
    return;
  }

  _rx_sess_t* rx = _find_rx_by_id(bw, w->rx_id);
  if ( !rx ) {
    c3_free(w->buf);
    c3_free(w);
    _bw_pump_workers(bw);
    return;
  }

  if ( rx->verifying_cnt > 0 ) rx->verifying_cnt--;

  _rx_slot_t* sl = &rx->slots[w->slot_idx];
  sl->buf        = w->buf;
  sl->state      = _RXS_EMPTY;
  sl->chunk_mask = 0;

  bool     corrupt = w->corrupt;
  bool     io_err  = w->io_err || (0 != status);
  uint32_t vu_idx  = w->vu_idx;
  uint8_t  got_cv[32];
  memcpy(got_cv, w->got_cv, 32);
  c3_free(w);

  if ( U3_BWIRE_ST_ACTIVE != rx->state ) {
    _bw_pump_workers(bw);
    return;
  }

  if ( corrupt ) {
    _send_ctrl(bw, &rx->peer_addr, _BWIRE_PKT_CANCEL, rx->session_id,
               _BWIRE_DIR_R2S, ++rx->rx_pkt_no, rx->key_r2s, U3_BWIRE_ERR_CORRUPT);
    _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_CORRUPT);
    _bw_pump_workers(bw);
    return;
  }
  if ( io_err ) {
    _send_ctrl(bw, &rx->peer_addr, _BWIRE_PKT_CANCEL, rx->session_id,
               _BWIRE_DIR_R2S, ++rx->rx_pkt_no, rx->key_r2s, U3_BWIRE_ERR_IO);
    _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_IO);
    _bw_pump_workers(bw);
    return;
  }

  if ( !_rx_bm_has(rx, vu_idx) ) {
    _rx_bm_set(rx, vu_idx);
    memcpy(rx->leaf_cvs + (size_t)vu_idx * 32u, got_cv, 32);
    rx->vus_done++;
  }

  uint64_t rx_id    = rx->id;
  uint32_t old_base = rx->base_vu;
  while ( (rx->base_vu < rx->n_units) && _rx_bm_has(rx, rx->base_vu) ) {
    rx->base_vu++;
  }

  if ( rx->vus_done == rx->n_units ) {
    _rx_maybe_commit(bw, rx);
  }
  else if ( rx->base_vu > old_base ) {
    _rx_send_credit(bw, rx, _now_us(), false);
  }

  if ( rx->base_vu > old_base ) {
    _rx_sess_t* cur = _find_rx_by_id(bw, rx_id);
    if ( cur ) _rx_wake_waiters(bw, cur);
  }
  _bw_pump_workers(bw);
}

static void
_rx_try_dispatch_ver(u3_bwire* bw, _rx_sess_t* rx, uint32_t slot_idx)
{
  if ( bw->pending_workers >= _BWIRE_MAX_WORKERS ) return;

  _rx_slot_t* sl = &rx->slots[slot_idx];
  if ( _RXS_RECEIVING != sl->state ) return;

  uint64_t fmask = _vu_full_mask(rx->len_d, sl->vu_idx);
  if ( sl->chunk_mask != fmask ) return;

  uint32_t           bidx = sl->vu_idx / U3_BAO_BATCH_VUS;
  uint32_t           j    = sl->vu_idx % U3_BAO_BATCH_VUS;
  _rx_batch_proof_t* pr   = _rx_find_proof(rx, bidx);
  if ( !pr || (j >= pr->leaf_cnt) ) return;

  sl->state = _RXS_VERIFYING;

  _rx_ver_work_t* w = c3_calloc(sizeof(*w));
  w->req.data = w;
  w->bw       = bw;
  w->lob_u    = bw->lob_u;
  u3_blob_ref(w->lob_u);
  w->rx_id    = rx->id;
  w->slot_idx = slot_idx;
  w->vu_idx   = sl->vu_idx;
  w->vu_len   = _vu_len(rx->len_d, sl->vu_idx);
  w->n_units  = rx->n_units;
  memcpy(w->exp_cv, pr->leaves + (size_t)j * 32u, 32);
  w->buf      = sl->buf;
  sl->buf     = NULL;
  w->part_fd  = rx->part_fd;
  _part_fd_ref(w->part_fd);

  rx->verifying_cnt++;
  bw->pending_workers++;
  if ( 0 != uv_queue_work(bw->lup_u, &w->req, _rx_ver_work_cb, _rx_ver_after_cb) ) {
    rx->verifying_cnt--;
    bw->pending_workers--;
    _part_fd_unref(w->part_fd);
    sl->buf   = w->buf;
    sl->state = _RXS_RECEIVING;
    u3_blob_close(w->lob_u);
    c3_free(w);
  }
}

/* _bw_pump_workers(): rescan ready RX verify and TX load jobs under cap.
*/
static void
_bw_pump_workers(u3_bwire* bw)
{
  if ( bw->closing || (bw->pending_workers >= _BWIRE_MAX_WORKERS) ) return;

  bool rx_first = !bw->work_rr;
  bw->work_rr = !bw->work_rr;

  for ( int pass = 0; pass < 2; pass++ ) {
    if ( bw->pending_workers >= _BWIRE_MAX_WORKERS ) break;
    if ( (0 == pass) ? rx_first : !rx_first ) {
      for ( _rx_sess_t* rx = bw->rx_list;
            rx && (bw->pending_workers < _BWIRE_MAX_WORKERS);
            rx = rx->next )
      {
        if ( (U3_BWIRE_ST_ACTIVE != rx->state) || !rx->slots ) continue;
        for ( uint32_t s = 0;
              (s < rx->win_vus) && (bw->pending_workers < _BWIRE_MAX_WORKERS);
              s++ )
        {
          if ( _RXS_RECEIVING == rx->slots[s].state ) {
            _rx_try_dispatch_ver(bw, rx, s);
          }
        }
      }
    }
    else {
      for ( _tx_sess_t* tx = bw->tx_list;
            tx && (bw->pending_workers < _BWIRE_MAX_WORKERS);
            tx = tx->next )
      {
        if ( U3_BWIRE_ST_ACTIVE == tx->state ) {
          _tx_schedule_loads(bw, tx);
        }
      }
    }
  }
}

/* _rx_send_open(): build, seal, and transmit a 256-byte PULL_OPEN packet.
*/
static void
_rx_send_open(u3_bwire* bw, _rx_sess_t* rx, uint64_t now_us)
{
  uint8_t pkt[_BWIRE_OPEN_PKT_LEN];
  memset(pkt, 0, sizeof(pkt));

  _put_hdr(pkt, _BWIRE_PKT_OPEN, (uint8_t)rx->auth_mode, rx->session_id);
  c3_etch_chub(pkt + 16, bw->cfg_u.our_ship[0]);
  c3_etch_chub(pkt + 24, bw->cfg_u.our_ship[1]);
  c3_etch_chub(pkt + 32, rx->peer_ship[0]);
  c3_etch_chub(pkt + 40, rx->peer_ship[1]);
  c3_etch_half(pkt + 48, bw->cfg_u.our_life);
  c3_etch_half(pkt + 52, bw->cfg_u.our_rift);
  c3_etch_half(pkt + 56, rx->peer_life);
  c3_etch_half(pkt + 60, rx->peer_rift);
  memcpy(pkt + 64, rx->grant_id, 16);
  memcpy(pkt + 80, rx->e_b_pub,  32);

  _derive_init_key(rx->ticket, pkt, rx->key_init);

  uint8_t body[_BWIRE_OPEN_BODY_LEN];
  memset(body, 0, sizeof(body));
  memcpy(body, rx->ticket, 32);
  c3_etch_half(body + 32, rx->base_vu);
  c3_etch_short(body + 36, (uint16_t)rx->win_vus);
  c3_etch_short(body + 38, 0u);

  if ( !_aead_seal(bw->enc_ctx, rx->key_init, _BWIRE_DIR_R2S, 0,
                   pkt, _BWIRE_OPEN_AAD_LEN,
                   body, _BWIRE_OPEN_BODY_LEN,
                   pkt + _BWIRE_OPEN_AAD_LEN,
                   pkt + _BWIRE_OPEN_AAD_LEN + _BWIRE_OPEN_BODY_LEN) )
  {
    return;
  }

  rx->open_sent_us = now_us;
  rx->open_tries++;
  struct sockaddr_in dst = rx->peer_addr;
  _send_pkt(bw, &dst, pkt, sizeof(pkt));
}

/* _rx_send_credit(): transmit authenticated CREDIT and per-VU SACK bitmaps.
*/
static void
_rx_send_credit(u3_bwire* bw, _rx_sess_t* rx, uint64_t now_us, bool zero_win)
{
  if ( (U3_BWIRE_ST_ACTIVE != rx->state) &&
       (U3_BWIRE_ST_COMMITTING != rx->state) )
  {
    return;
  }

  uint8_t pt[_BWIRE_CREDIT_HDR_LEN + _BWIRE_CREDIT_MAX_ENT * 12u];
  uint8_t pkt[_BWIRE_CREDIT_AAD_LEN + sizeof(pt) + _BWIRE_TAG_LEN];

  uint32_t base_batch = rx->base_vu / U3_BAO_BATCH_VUS;
  uint32_t proof_mask = 0;
  for ( uint32_t i = 0; i < 32u; i++ ) {
    if ( _rx_find_proof(rx, base_batch + i) ) {
      proof_mask |= (1u << i);
    }
  }

  uint16_t nent = 0;
  uint8_t* ep   = pt + _BWIRE_CREDIT_HDR_LEN;

  if ( !zero_win ) {
    uint32_t max_vu = rx->base_vu + rx->win_vus;
    if ( max_vu > rx->n_units ) max_vu = rx->n_units;

    for ( uint32_t v = rx->base_vu; (v < max_vu) && (nent < _BWIRE_CREDIT_MAX_ENT); v++ ) {
      uint64_t mask = 0;
      if ( _rx_bm_has(rx, v) ) {
        mask = UINT64_MAX;
      }
      else {
        for ( uint32_t s = 0; s < rx->win_vus; s++ ) {
          if ( (_RXS_EMPTY != rx->slots[s].state) && (rx->slots[s].vu_idx == v) ) {
            mask = (_RXS_VERIFYING == rx->slots[s].state)
                   ? _vu_full_mask(rx->len_d, v) : rx->slots[s].chunk_mask;
            break;
          }
        }
      }
      if ( 0 != mask ) {
        c3_etch_half(ep,     v);
        c3_etch_chub(ep + 4, mask);
        ep += 12;
        nent++;
      }
    }
  }

  uint32_t delay_us = (rx->echo_rx_us > 0 && now_us >= rx->echo_rx_us)
                      ? (uint32_t)c3_min(now_us - rx->echo_rx_us, 0xffffffffULL)
                      : 0u;

  c3_etch_half(pt + 0,  rx->base_vu);
  c3_etch_short(pt + 4, zero_win ? 0u : (uint16_t)rx->win_vus);
  c3_etch_short(pt + 6, nent);
  c3_etch_chub(pt + 8,  rx->echo_pkt_no);
  c3_etch_half(pt + 16, delay_us);
  c3_etch_half(pt + 20, proof_mask);

  size_t   pt_len = _BWIRE_CREDIT_HDR_LEN + (size_t)nent * 12u;
  uint64_t pno    = ++rx->rx_pkt_no;

  _put_hdr(pkt, _BWIRE_PKT_CREDIT, 0, rx->session_id);
  c3_etch_chub(pkt + 16, pno);

  rx->last_credit_us    = now_us;
  rx->pkts_since_credit = 0;
  (void)_seal_and_send(bw, &rx->peer_addr, rx->key_r2s, _BWIRE_DIR_R2S, pno,
                       pkt, _BWIRE_CREDIT_AAD_LEN, pt, pt_len);
}

static bool
_tx_grant_allows(const _grant_t* g, uint8_t auth_mode,
                 const c3_d src_ship[2], uint32_t src_rift, uint64_t now_us)
{
  if ( !g || (now_us >= g->expires_us) ) return false;
  if ( g->any_peer ) return true;
  return (U3_BWIRE_AUTH_AZIMUTH == auth_mode) &&
         _ship_eq(g->peer_ship, src_ship) &&
         (g->peer_rift == src_rift);
}

/* _tx_reject_or_resend_sid(): reject invalid/replayed [sid] or resend OPEN_ACK
**   on duplicate PULL_OPEN during HANDSHAKE without mutating peer_addr.
*/
static bool
_tx_reject_or_resend_sid(u3_bwire* bw, const struct sockaddr_in* src_u,
                         uint64_t sid, const uint8_t gid[16],
                         const uint8_t eb[32])
{
  if ( 0 == sid ) return true;
  for ( uint32_t i = 0; i < _BWIRE_SEEN_SIDS_MAX; i++ ) {
    if ( (0 != bw->seen_sids[i]) && (bw->seen_sids[i] == sid) ) return true;
  }
  _tx_sess_t* existing = _find_tx_by_sid(bw, sid);
  if ( !existing ) return false;
  if ( (U3_BWIRE_ST_HANDSHAKE == existing->state) &&
       (0 == CRYPTO_memcmp(existing->grant_id, gid, 16)) &&
       (0 == CRYPTO_memcmp(existing->peer_eb_pub, eb, 32)) )
  {
    existing->bytes_sent += _BWIRE_ACK_PKT_LEN;
    struct sockaddr_in dst = *src_u;
    uint8_t ack_copy[_BWIRE_ACK_PKT_LEN];
    memcpy(ack_copy, existing->open_ack_pkt, _BWIRE_ACK_PKT_LEN);
    _send_pkt(bw, &dst, ack_copy, _BWIRE_ACK_PKT_LEN);
  }
  return true;
}

/* _finish_pull_open(): complete sender-side session setup after auth and PKI.
*/
static void
_finish_pull_open(u3_bwire* bw, const struct sockaddr_in* src_u,
                  const uint8_t pkt[_BWIRE_OPEN_PKT_LEN],
                  uint16_t win_vus, _grant_t* g,
                  const uint8_t peer_pub[32], bool has_peer_pub,
                  uint64_t now_us)
{
  uint8_t        auth_mode = pkt[3];
  uint64_t       sid       = _rd64(pkt + 8);
  c3_d           src_ship[2] = { _rd64(pkt + 16), _rd64(pkt + 24) };
  uint32_t       src_rift  = _rd32(pkt + 52);
  const uint8_t* gid       = pkt + 64;
  const uint8_t* eb        = pkt + 80;

  if ( !_tx_grant_allows(g, auth_mode, src_ship, src_rift, now_us) ) return;
  if ( _tx_reject_or_resend_sid(bw, src_u, sid, gid, eb) ) return;

  if ( bw->tx_cnt >= bw->cfg_u.max_tx_sessions ) return;

  uint8_t ss_static[32];
  memset(ss_static, 0, 32);
  if ( U3_BWIRE_AUTH_AZIMUTH == auth_mode ) {
    if ( !has_peer_pub || !bw->cfg_u.has_our_key ) return;
    if ( !_ed_dh(peer_pub, bw->cfg_u.our_cry_sek, ss_static) ) {
      OPENSSL_cleanse(ss_static, 32);
      return;
    }
  }
  else if ( U3_BWIRE_AUTH_TICKET != auth_mode ) {
    return;
  }

  if ( 0 == win_vus ) win_vus = 1u;
  if ( win_vus > _BWIRE_MAX_WIN_VUS ) win_vus = _BWIRE_MAX_WIN_VUS;

  uint32_t nu = 0;
  if ( !_bwire_vu_count(g->len_d, &nu) ) {
    OPENSSL_cleanse(ss_static, 32);
    return;
  }

  uint8_t ea_sec[32], ea_pub[32], ss_ephem[32];
  if ( !_x25519_keygen(ea_sec, ea_pub) || !_x25519_dh(ea_sec, eb, ss_ephem) ) {
    OPENSSL_cleanse(ss_static, 32);
    OPENSSL_cleanse(ea_sec, 32);
    return;
  }

  _tx_sess_t* tx = c3_calloc(sizeof(*tx));
  tx->id           = ++bw->next_id;
  tx->session_id   = sid;
  tx->state        = U3_BWIRE_ST_HANDSHAKE;
  tx->peer_ship[0] = src_ship[0];
  tx->peer_ship[1] = src_ship[1];
  tx->peer_addr    = *src_u;
  memcpy(tx->grant_id,    g->grant_id, 16);
  memcpy(tx->peer_eb_pub, eb,          32);
  memcpy(tx->rot_y,       g->rot_y,    32);
  tx->len_d        = g->len_d;
  tx->n_units      = nu;
  tx->peer_ver_bm  = c3_calloc(((size_t)nu + 7u) / 8u);
  tx->hist         = c3_calloc(_BWIRE_TX_HIST_SIZE * sizeof(_tx_hist_t));
  tx->peer_base_vu = 0;
  tx->peer_win_vus = win_vus;
  tx->last_rx_us   = now_us;

  _derive_session_keys(ss_ephem, ss_static, g->ticket, sid, eb, ea_pub,
                       tx->key_s2r, tx->key_r2s);
  _cc_init(&tx->cc, now_us);

  OPENSSL_cleanse(ss_static, 32);
  OPENSSL_cleanse(ss_ephem, 32);
  OPENSSL_cleanse(ea_sec, 32);

  tx->next    = bw->tx_list;
  bw->tx_list = tx;
  bw->tx_cnt++;
  _ensure_timer(bw);

  //  send OPEN_ACK (120 B < 256 B PULL_OPEN) and wait for authenticated CREDIT
  //
  uint8_t ack[_BWIRE_ACK_PKT_LEN];
  uint8_t ack_pt[_BWIRE_ACK_BODY_LEN];
  memset(ack_pt, 0, sizeof(ack_pt));

  _put_hdr(ack, _BWIRE_PKT_OPEN_ACK, 0, sid);
  memcpy(ack + 16, ea_pub, 32);

  c3_etch_chub(ack_pt + 0,  tx->len_d);
  c3_etch_half(ack_pt + 8,  tx->n_units);
  c3_etch_half(ack_pt + 12, U3_BAO_VU_SIZE);
  memcpy(ack_pt + 16, tx->rot_y, 32);
  c3_etch_short(ack_pt + 48, (uint16_t)win_vus);

  if ( _aead_seal(bw->enc_ctx, tx->key_s2r, _BWIRE_DIR_S2R, 0,
                  ack, _BWIRE_ACK_AAD_LEN, ack_pt, _BWIRE_ACK_BODY_LEN,
                  ack + _BWIRE_ACK_AAD_LEN,
                  ack + _BWIRE_ACK_AAD_LEN + _BWIRE_ACK_BODY_LEN) )
  {
    memcpy(tx->open_ack_pkt, ack, sizeof(ack));
    tx->bytes_sent += sizeof(ack);
    struct sockaddr_in dst = tx->peer_addr;
    _send_pkt(bw, &dst, ack, sizeof(ack));
  }
}

typedef struct {
  u3_bwire*          bw;
  struct sockaddr_in src;
  uint16_t           win_vus;
  uint8_t            pkt[_BWIRE_OPEN_PKT_LEN];
} _tx_open_res_t;

static void
_tx_open_resolve_cb(void* req_v, c3_o ok_o, const u3_bwire_peer_info* inf_u)
{
  _tx_open_res_t* r  = (_tx_open_res_t*)req_v;
  u3_bwire*       bw = r->bw;

  if ( bw->pending_resolves > 0 ) bw->pending_resolves--;

  if ( !bw->closing && (c3y == ok_o) && inf_u && inf_u->has_key ) {
    uint64_t now_us   = _now_us();
    _pki_store(bw, inf_u->ship, inf_u->life, inf_u->rift, inf_u->cry_pub, now_us);
    uint32_t src_life = _rd32(r->pkt + 48);
    uint32_t src_rift = _rd32(r->pkt + 52);
    if ( (inf_u->life == src_life) && (inf_u->rift == src_rift) ) {
      _grant_t* g = _find_grant(bw, r->pkt + 64);
      if ( g ) {
        _finish_pull_open(bw, &r->src, r->pkt, r->win_vus, g,
                          inf_u->cry_pub, true, now_us);
      }
    }
  }

  c3_free(r);
  if ( bw->closing ) _maybe_free_bw(bw);
}

/* _on_pull_open(): authenticate PULL_OPEN before running any PKI or ECDH.
*/
static void
_on_pull_open(u3_bwire* bw, const struct sockaddr_in* src_u,
              const uint8_t* buf, size_t len, uint64_t now_us)
{
  if ( _BWIRE_OPEN_PKT_LEN != len ) return;

  c3_d dst_ship[2];
  dst_ship[0] = _rd64(buf + 32);
  dst_ship[1] = _rd64(buf + 40);
  if ( !_ship_eq(dst_ship, bw->cfg_u.our_ship) ) return;

  uint8_t auth_mode = buf[3];
  if ( (U3_BWIRE_AUTH_AZIMUTH != auth_mode) &&
       (U3_BWIRE_AUTH_TICKET != auth_mode) )
  {
    return;
  }

  const uint8_t* gid = buf + 64;
  _grant_t* g = _find_grant(bw, gid);
  if ( !g ) return;
  if ( now_us >= g->expires_us ) {
    _erase_grant(bw, gid);
    return;
  }

  c3_d     src_ship[2] = { _rd64(buf + 16), _rd64(buf + 24) };
  uint32_t src_life    = _rd32(buf + 48);
  uint32_t src_rift    = _rd32(buf + 52);
  uint32_t dst_life    = _rd32(buf + 56);
  uint32_t dst_rift    = _rd32(buf + 60);

  if ( !_tx_grant_allows(g, auth_mode, src_ship, src_rift, now_us) ) return;

  //  verify PULL_OPEN AEAD and ticket before any PKI lookup, Mars scry, or DH
  //
  uint8_t k_init[32];
  uint8_t body[_BWIRE_OPEN_BODY_LEN];
  _derive_init_key(g->ticket, buf, k_init);
  bool open_ok = _aead_open(bw->dec_ctx, k_init, _BWIRE_DIR_R2S, 0,
                            buf, _BWIRE_OPEN_AAD_LEN,
                            buf + _BWIRE_OPEN_AAD_LEN, _BWIRE_OPEN_BODY_LEN,
                            buf + _BWIRE_OPEN_AAD_LEN + _BWIRE_OPEN_BODY_LEN, body);
  OPENSSL_cleanse(k_init, 32);
  if ( !open_ok || (0 != CRYPTO_memcmp(body, g->ticket, 32)) ) {
    OPENSSL_cleanse(body, sizeof(body));
    return;
  }

  uint16_t win_vus = _rd16(body + 36);
  OPENSSL_cleanse(body, sizeof(body));

  if ( _tx_reject_or_resend_sid(bw, src_u, _rd64(buf + 8), gid, buf + 80) ) {
    return;
  }

  if ( U3_BWIRE_AUTH_TICKET == auth_mode ) {
    _finish_pull_open(bw, src_u, buf, win_vus, g, NULL, false, now_us);
    return;
  }

  //  trigger rate-limited local %vile refresh if keys are missing or rotated
  //
  if ( !bw->cfg_u.has_our_key ||
       ((0 != dst_life) && (dst_life != bw->cfg_u.our_life)) ||
       (dst_rift != bw->cfg_u.our_rift) )
  {
    _maybe_refresh_our_keys(bw, now_us);
    return;
  }

  uint32_t c_life = 0, c_rift = 0;
  uint8_t  pub[32];
  if ( _pki_lookup(bw, src_ship, now_us, &c_life, &c_rift, pub) &&
       (c_life == src_life) && (c_rift == src_rift) )
  {
    _finish_pull_open(bw, src_u, buf, win_vus, g, pub, true, now_us);
    return;
  }

  if ( !bw->ops_u.resolve_peer || (bw->pending_resolves >= _BWIRE_PENDING_RES_MAX) ) {
    return;
  }

  _tx_open_res_t* r = c3_calloc(sizeof(*r));
  r->bw      = bw;
  r->src     = *src_u;
  r->win_vus = win_vus;
  memcpy(r->pkt, buf, _BWIRE_OPEN_PKT_LEN);
  bw->pending_resolves++;
  bw->ops_u.resolve_peer(bw->ops_u.ctx_v, src_ship, c3y, c3n,
                         _tx_open_resolve_cb, r);
}

/* _on_open_ack(): verify OPEN_ACK, finalize session keys, and send first CREDIT.
*/
static void
_on_open_ack(u3_bwire* bw, const struct sockaddr_in* src_u,
             const uint8_t* buf, size_t len, uint64_t now_us)
{
  if ( _BWIRE_ACK_PKT_LEN != len ) return;
  uint64_t    sid = _rd64(buf + 8);
  _rx_sess_t* rx  = _find_rx_by_sid(bw, sid);
  if ( !rx || (U3_BWIRE_ST_HANDSHAKE != rx->state) ) return;

  const uint8_t* ea_pub = buf + 16;
  uint8_t        ss_ephem[32];
  if ( !_x25519_dh(rx->e_b_sec, ea_pub, ss_ephem) ) return;

  uint8_t k_s2r[32], k_r2s[32];
  _derive_session_keys(ss_ephem, rx->ss_static, rx->ticket, sid,
                       rx->e_b_pub, ea_pub, k_s2r, k_r2s);
  OPENSSL_cleanse(ss_ephem, 32);

  uint8_t pt[_BWIRE_ACK_BODY_LEN];
  if ( !_aead_open(bw->dec_ctx, k_s2r, _BWIRE_DIR_S2R, 0,
                   buf, _BWIRE_ACK_AAD_LEN,
                   buf + _BWIRE_ACK_AAD_LEN, _BWIRE_ACK_BODY_LEN,
                   buf + _BWIRE_ACK_AAD_LEN + _BWIRE_ACK_BODY_LEN, pt) )
  {
    OPENSSL_cleanse(k_s2r, 32);
    OPENSSL_cleanse(k_r2s, 32);
    return;
  }

  uint64_t blen    = _rd64(pt + 0);
  uint32_t n_units = _rd32(pt + 8);
  uint32_t vu_sz   = _rd32(pt + 12);

  if ( (blen != rx->len_d) ||
       (n_units != rx->n_units) ||
       (U3_BAO_VU_SIZE != vu_sz) ||
       (0 != CRYPTO_memcmp(pt + 16, rx->rot_y, 32)) )
  {
    OPENSSL_cleanse(k_s2r, 32);
    OPENSSL_cleanse(k_r2s, 32);
    _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_PROTO);
    return;
  }

  memcpy(rx->key_s2r, k_s2r, 32);
  memcpy(rx->key_r2s, k_r2s, 32);
  OPENSSL_cleanse(k_s2r, 32);
  OPENSSL_cleanse(k_r2s, 32);
  OPENSSL_cleanse(rx->e_b_sec, 32);

  rx->slots      = c3_calloc((size_t)rx->win_vus * sizeof(_rx_slot_t));
  rx->ver_bm     = c3_calloc(((size_t)rx->n_units + 7u) / 8u);
  rx->leaf_cvs   = c3_calloc((size_t)rx->n_units * 32u);
  rx->peer_addr  = *src_u;
  rx->state      = U3_BWIRE_ST_ACTIVE;
  rx->last_rx_us = now_us;

  _rx_send_credit(bw, rx, now_us, false);
}

static void
_tx_ack_fresh(_tx_sess_t* tx, _tx_batch_t* b, uint32_t j, uint64_t fresh,
              uint32_t* newly_acked)
{
  *newly_acked += (uint32_t)c3_pc_d(fresh);
  uint32_t ic   = (uint32_t)c3_pc_d(fresh & b->sent_mask[j]);
  tx->inflight_pkts = (tx->inflight_pkts > ic) ? (tx->inflight_pkts - ic) : 0;
  b->acked_mask[j] |= fresh;
  b->sent_mask[j]  &= ~fresh;
}

static void
_rx_note_pkt(_rx_sess_t* rx, const struct sockaddr_in* src_u,
             uint64_t pno, size_t len, uint64_t now_us)
{
  _replay_commit(&rx->s2r_replay, pno);
  rx->last_rx_us  = now_us;
  rx->bytes_recv += len;
  if ( pno > rx->echo_pkt_no ) {
    rx->peer_addr   = *src_u;
    rx->echo_pkt_no = pno;
    rx->echo_rx_us  = now_us;
  }
}

/* _on_credit(): process receiver SACK bitmaps, RTT/BW samples, and RACK loss.
*/
static void
_on_credit(u3_bwire* bw, const struct sockaddr_in* src_u,
           const uint8_t* buf, size_t len, uint64_t now_us)
{
  if ( len < (_BWIRE_CREDIT_AAD_LEN + _BWIRE_CREDIT_HDR_LEN + _BWIRE_TAG_LEN) ) return;
  if ( len > U3_BWIRE_MAX_PKT ) return;

  uint64_t    sid = _rd64(buf + 8);
  _tx_sess_t* tx  = _find_tx_by_sid(bw, sid);
  if ( !tx ) return;
  if ( (U3_BWIRE_ST_HANDSHAKE != tx->state) && (U3_BWIRE_ST_ACTIVE != tx->state) ) {
    return;
  }

  uint64_t pno = _rd64(buf + 16);
  if ( !_replay_check(&tx->r2s_replay, pno) ) return;

  size_t  ct_len = len - _BWIRE_CREDIT_AAD_LEN - _BWIRE_TAG_LEN;
  uint8_t pt[U3_BWIRE_MAX_PKT];
  if ( !_aead_open(bw->dec_ctx, tx->key_r2s, _BWIRE_DIR_R2S, pno,
                   buf, _BWIRE_CREDIT_AAD_LEN,
                   buf + _BWIRE_CREDIT_AAD_LEN, ct_len,
                   buf + _BWIRE_CREDIT_AAD_LEN + ct_len, pt) )
  {
    return;
  }

  uint32_t base_vu    = _rd32(pt + 0);
  uint16_t win_vus    = _rd16(pt + 4);
  uint16_t nent       = _rd16(pt + 6);
  uint64_t echo_pkt   = _rd64(pt + 8);
  uint32_t echo_delay = _rd32(pt + 16);
  uint32_t proof_mask = _rd32(pt + 20);

  if ( (nent > _BWIRE_CREDIT_MAX_ENT) ||
       (ct_len != (_BWIRE_CREDIT_HDR_LEN + (size_t)nent * 12u)) )
  {
    return;
  }

  _replay_commit(&tx->r2s_replay, pno);

  if ( pno == tx->r2s_replay.max_pkt ) {
    tx->peer_addr    = *src_u;
    tx->peer_win_vus = (win_vus > _BWIRE_MAX_WIN_VUS) ? _BWIRE_MAX_WIN_VUS : win_vus;
  }
  tx->last_rx_us = now_us;
  if ( U3_BWIRE_ST_HANDSHAKE == tx->state ) {
    tx->state = U3_BWIRE_ST_ACTIVE;
  }

  if ( base_vu > tx->peer_base_vu ) {
    tx->peer_base_vu = (base_vu > tx->n_units) ? tx->n_units : base_vu;
  }

  uint32_t newly_acked = 0;
  //  proof_mask bits are relative to this packet's base_vu, not peer_base_vu
  //
  uint32_t base_batch  = base_vu / U3_BAO_BATCH_VUS;

  for ( uint32_t s = 0; s < _BWIRE_TX_CACHE_SLOTS; s++ ) {
    _tx_batch_t* b = &tx->batches[s];
    if ( _TXB_READY != b->state ) continue;

    if ( (b->batch_idx >= base_batch) && ((b->batch_idx - base_batch) < 32u) ) {
      if ( (proof_mask >> (b->batch_idx - base_batch)) & 1u ) {
        b->proof_acked = true;
      }
    }

    for ( uint32_t j = 0; j < b->leaf_cnt; j++ ) {
      uint32_t vu_idx = b->batch_idx * U3_BAO_BATCH_VUS + j;
      if ( vu_idx < tx->peer_base_vu ) {
        uint64_t fmask = _vu_full_mask(tx->len_d, vu_idx);
        uint64_t fresh = fmask & ~b->acked_mask[j];
        if ( fresh ) _tx_ack_fresh(tx, b, j, fresh, &newly_acked);
      }
    }
  }

  const uint8_t* ep = pt + _BWIRE_CREDIT_HDR_LEN;
  for ( uint16_t i = 0; i < nent; i++, ep += 12 ) {
    uint32_t v    = _rd32(ep);
    uint64_t mask = _rd64(ep + 4);
    if ( v >= tx->n_units ) continue;
    uint64_t fmask = _vu_full_mask(tx->len_d, v);
    if ( (mask & fmask) == fmask ) {
      tx->peer_ver_bm[v >> 3] |= (uint8_t)(1u << (v & 7u));
    }
    uint32_t bi = v / U3_BAO_BATCH_VUS;
    uint32_t j  = v % U3_BAO_BATCH_VUS;

    for ( uint32_t s = 0; s < _BWIRE_TX_CACHE_SLOTS; s++ ) {
      _tx_batch_t* b = &tx->batches[s];
      if ( (_TXB_READY != b->state) || (b->batch_idx != bi) || (j >= b->leaf_cnt) ) {
        continue;
      }
      uint64_t fresh = (mask & fmask) & ~b->acked_mask[j];
      if ( fresh ) {
        uint64_t tmp = fresh;
        while ( tmp ) {
          uint32_t c = (uint32_t)c3_tz_d(tmp);
          tmp &= ~(1ULL << c);
          uint64_t cpkt = b->chunk_pkt[j][c];
          if ( cpkt > 0 ) {
            bool is_retx = 0 != ((b->retx_mask[j] >> c) & 1ULL);
            if ( !is_retx && (cpkt < tx->max_acked_pkt) ) {
              tx->reorder_seen = true;
            }
            else if ( is_retx && tx->cc.has_rtt &&
                      (now_us > b->chunk_us[j][c]) &&
                      ((now_us - b->chunk_us[j][c]) < (tx->cc.min_rtt_us / 2ULL)) )
            {
              tx->reorder_seen = true;
            }
            if ( cpkt > tx->max_acked_pkt ) {
              tx->max_acked_pkt = cpkt;
            }
          }
        }
        _tx_ack_fresh(tx, b, j, fresh, &newly_acked);
      }
    }
  }

  tx->bytes_delivered += (uint64_t)newly_acked * (uint64_t)_BWIRE_DATA_PKT_LEN;

  //  RTT and BBR delivery-rate sample only on fresh monotonic echo_pkt
  //
  uint64_t valid_echo = (echo_pkt <= tx->tx_pkt_no) ? echo_pkt : 0ULL;
  bool     fresh_echo = (pno == tx->r2s_replay.max_pkt) &&
                        (valid_echo > tx->max_echo_pkt);
  if ( fresh_echo ) {
    tx->max_echo_pkt = valid_echo;
  }

  uint64_t rtt_sample = 0;
  uint64_t bw_sample  = 0;
  uint64_t sent_us = 0, deliv_at = 0;
  if ( fresh_echo &&
       _tx_lookup_hist(tx, valid_echo, &sent_us, &deliv_at) &&
       (now_us > sent_us) )
  {
    uint64_t raw_rtt = now_us - sent_us;
    if ( raw_rtt > (uint64_t)echo_delay ) {
      rtt_sample = raw_rtt - (uint64_t)echo_delay;
    }
    uint64_t dbytes = (tx->bytes_delivered > deliv_at) ? (tx->bytes_delivered - deliv_at) : 0;
    uint64_t bw_dt  = (raw_rtt > 200ULL) ? raw_rtt : 200ULL;
    if ( dbytes > 0 ) {
      bw_sample = (dbytes <= (UINT64_MAX / 1000000ULL))
                  ? ((dbytes * 1000000ULL) / bw_dt)
                  : ((dbytes / bw_dt) * 1000000ULL);
    }
  }

  //  SACK fast loss detection with RACK reorder tolerance
  //
  uint64_t reord_thresh = tx->reorder_seen
                          ? (tx->cc.srtt_us + c3_min(tx->cc.srtt_us / 2ULL, 25000ULL))
                          : (tx->cc.has_rtt
                             ? c3_min(tx->cc.min_rtt_us / 4ULL, 25000ULL)
                             : 5000ULL);
  uint32_t lost_pkts = 0;
  for ( uint32_t s = 0; s < _BWIRE_TX_CACHE_SLOTS; s++ ) {
    _tx_batch_t* b = &tx->batches[s];
    if ( _TXB_READY != b->state ) continue;

    if ( !b->proof_acked && (b->proof_pkt_no > 0) ) {
      uint64_t age = (now_us > b->proof_sent_us) ? (now_us - b->proof_sent_us) : 0;
      if ( ((valid_echo >= b->proof_pkt_no + 3ULL) && (age >= reord_thresh)) ||
           (age >= tx->cc.rto_us) )
      {
        b->proof_pkt_no = 0;
        lost_pkts++;
      }
    }

    for ( uint32_t j = 0; j < b->leaf_cnt; j++ ) {
      uint64_t infl = b->sent_mask[j] & ~b->acked_mask[j];
      while ( infl ) {
        uint32_t c = (uint32_t)c3_tz_d(infl);
        infl &= ~(1ULL << c);
        uint64_t cpkt = b->chunk_pkt[j][c];
        uint64_t cus  = b->chunk_us[j][c];
        uint64_t age  = (now_us > cus) ? (now_us - cus) : 0;
        if ( ((valid_echo >= cpkt + 3ULL) && (cpkt > 0) && (age >= reord_thresh)) ||
             (age >= tx->cc.rto_us) )
        {
          b->sent_mask[j] &= ~(1ULL << c);
          if ( tx->inflight_pkts > 0 ) tx->inflight_pkts--;
          lost_pkts++;
        }
      }
    }
  }

  _cc_on_ack(&tx->cc, rtt_sample, bw_sample, newly_acked, lost_pkts,
             fresh_echo ? valid_echo : 0ULL, tx->tx_pkt_no,
             tx->inflight_pkts, now_us);

  _tx_pump(bw, tx, now_us);
}

/* _on_proof(): authenticate and verify an 8-VU Bao batch proof against root.
*/
static void
_on_proof(u3_bwire* bw, const struct sockaddr_in* src_u,
          const uint8_t* buf, size_t len, uint64_t now_us)
{
  if ( len < (_BWIRE_PROOF_AAD_LEN + 32u + _BWIRE_TAG_LEN) ) return;
  if ( len > U3_BWIRE_MAX_PKT ) return;

  uint64_t    sid = _rd64(buf + 8);
  _rx_sess_t* rx  = _find_rx_by_sid(bw, sid);
  if ( !rx || (U3_BWIRE_ST_ACTIVE != rx->state) ) return;

  uint64_t pno = _rd64(buf + 16);
  if ( !_replay_check(&rx->s2r_replay, pno) ) return;

  uint32_t bidx = _rd32(buf + 24);
  uint8_t  lcnt = buf[28];
  uint8_t  scnt = buf[29];
  if ( (0 == lcnt) || (lcnt > U3_BAO_BATCH_VUS) || (scnt > U3_BAO_MAX_SIBS) ) return;

  size_t hash_bytes = ((size_t)lcnt + (size_t)scnt) * 32u;
  if ( len != (_BWIRE_PROOF_AAD_LEN + hash_bytes + _BWIRE_TAG_LEN) ) return;

  uint8_t pt[U3_BWIRE_MAX_PKT];
  if ( !_aead_open(bw->dec_ctx, rx->key_s2r, _BWIRE_DIR_S2R, pno,
                   buf, _BWIRE_PROOF_AAD_LEN,
                   buf + _BWIRE_PROOF_AAD_LEN, hash_bytes,
                   buf + _BWIRE_PROOF_AAD_LEN + hash_bytes, pt) )
  {
    return;
  }

  _rx_note_pkt(rx, src_u, pno, len, now_us);

  if ( !u3_bao_verify_batch_proof(rx->n_units, rx->rot_y, bidx,
                                  pt, lcnt, pt + (size_t)lcnt * 32u, scnt) )
  {
    _send_ctrl(bw, &rx->peer_addr, _BWIRE_PKT_CANCEL, rx->session_id,
               _BWIRE_DIR_R2S, ++rx->rx_pkt_no, rx->key_r2s, U3_BWIRE_ERR_CORRUPT);
    _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_CORRUPT);
    return;
  }

  uint32_t min_bidx = rx->base_vu / U3_BAO_BATCH_VUS;
  uint32_t max_bidx = (rx->base_vu + rx->win_vus + U3_BAO_BATCH_VUS) / U3_BAO_BATCH_VUS;
  if ( (bidx < min_bidx) || (bidx > max_bidx) ) return;

  _rx_batch_proof_t* pr = _rx_find_proof(rx, bidx);
  if ( !pr ) {
    pr = &rx->proofs[bidx % _BWIRE_RX_BATCH_CACHE];
    pr->valid     = true;
    pr->batch_idx = bidx;
    pr->leaf_cnt  = lcnt;
    memcpy(pr->leaves, pt, (size_t)lcnt * 32u);
  }

  for ( uint32_t s = 0; s < rx->win_vus; s++ ) {
    if ( (_RXS_RECEIVING == rx->slots[s].state) &&
         ((rx->slots[s].vu_idx / U3_BAO_BATCH_VUS) == bidx) )
    {
      _rx_try_dispatch_ver(bw, rx, s);
    }
  }
}

/* _on_data(): authenticate a 1 KiB chunk, reassemble VU, and trigger verify.
*/
static void
_on_data(u3_bwire* bw, const struct sockaddr_in* src_u,
         const uint8_t* buf, size_t len, uint64_t now_us)
{
  if ( len < (_BWIRE_DATA_AAD_LEN + _BWIRE_TAG_LEN) ) return;
  if ( len > U3_BWIRE_MAX_PKT ) return;

  uint64_t    sid = _rd64(buf + 8);
  _rx_sess_t* rx  = _find_rx_by_sid(bw, sid);
  if ( !rx || (U3_BWIRE_ST_ACTIVE != rx->state) ) return;

  uint64_t pno = _rd64(buf + 16);
  if ( !_replay_check(&rx->s2r_replay, pno) ) return;

  uint32_t vu_idx = _rd32(buf + 24);
  uint8_t  cidx   = buf[28];
  uint16_t clen   = _rd16(buf + 30);

  if ( (vu_idx >= rx->n_units) ||
       (cidx >= _vu_chunks(rx->len_d, vu_idx)) ||
       (clen > U3_BWIRE_CHUNK_SIZE) ||
       (len != (_BWIRE_DATA_AAD_LEN + (size_t)clen + _BWIRE_TAG_LEN)) )
  {
    return;
  }

  uint32_t exp_clen = _chunk_len(rx->len_d, vu_idx, cidx);
  if ( clen != exp_clen ) return;

  uint8_t pt[U3_BWIRE_CHUNK_SIZE];
  if ( !_aead_open(bw->dec_ctx, rx->key_s2r, _BWIRE_DIR_S2R, pno,
                   buf, _BWIRE_DATA_AAD_LEN,
                   buf + _BWIRE_DATA_AAD_LEN, clen,
                   buf + _BWIRE_DATA_AAD_LEN + clen, pt) )
  {
    return;
  }

  _rx_note_pkt(rx, src_u, pno, len, now_us);

  if ( (vu_idx >= rx->base_vu) &&
       (vu_idx < rx->base_vu + rx->win_vus) &&
       !_rx_bm_has(rx, vu_idx) )
  {
    int slot = -1;
    int free_slot = -1;
    for ( uint32_t s = 0; s < rx->win_vus; s++ ) {
      if ( (_RXS_EMPTY != rx->slots[s].state) && (rx->slots[s].vu_idx == vu_idx) ) {
        slot = (int)s;
        break;
      }
      if ( (_RXS_EMPTY == rx->slots[s].state) && (free_slot < 0) ) {
        free_slot = (int)s;
      }
    }

    if ( (slot < 0) && (free_slot >= 0) ) {
      slot = free_slot;
      _rx_slot_t* sl = &rx->slots[slot];
      if ( !sl->buf ) sl->buf = c3_malloc(U3_BAO_VU_SIZE);
      sl->state      = _RXS_RECEIVING;
      sl->vu_idx     = vu_idx;
      sl->chunk_mask = 0;
    }

    if ( (slot >= 0) && (_RXS_RECEIVING == rx->slots[slot].state) ) {
      _rx_slot_t* sl = &rx->slots[slot];
      if ( clen > 0 ) {
        memcpy(sl->buf + (size_t)cidx * U3_BWIRE_CHUNK_SIZE, pt, clen);
      }
      sl->chunk_mask |= (1ULL << cidx);
      _rx_try_dispatch_ver(bw, rx, (uint32_t)slot);
    }
  }

  if ( ++rx->pkts_since_credit >= _BWIRE_ACK_EVERY_PKTS ) {
    _rx_send_credit(bw, rx, now_us, false);
  }
}

/* _on_ctrl(): handle authenticated CANCEL and DONE control packets.
*/
static void
_on_ctrl(u3_bwire* bw, uint8_t type, const uint8_t* buf, size_t len)
{
  if ( _BWIRE_CTRL_PKT_LEN != len ) return;
  uint64_t sid = _rd64(buf + 8);
  uint64_t pno = _rd64(buf + 16);

  _tx_sess_t* tx = _find_tx_by_sid(bw, sid);
  if ( tx && _replay_check(&tx->r2s_replay, pno) ) {
    uint8_t pt[4];
    if ( _aead_open(bw->dec_ctx, tx->key_r2s, _BWIRE_DIR_R2S, pno,
                    buf, _BWIRE_CTRL_AAD_LEN,
                    buf + _BWIRE_CTRL_AAD_LEN, 4,
                    buf + _BWIRE_CTRL_AAD_LEN + 4, pt) )
    {
      _replay_commit(&tx->r2s_replay, pno);
      uint32_t rsn = _rd32(pt);
      if ( _BWIRE_PKT_DONE == type ) {
        tx->peer_base_vu = tx->n_units;
        _tx_finish(bw, tx, U3_BWIRE_ST_DONE, U3_BWIRE_OK);
      }
      else {
        _tx_finish(bw, tx, U3_BWIRE_ST_CANCELLED, _sanitize_wire_err(rsn));
      }
      return;
    }
  }

  _rx_sess_t* rx = _find_rx_by_sid(bw, sid);
  if ( rx && (U3_BWIRE_ST_ACTIVE == rx->state) &&
       _replay_check(&rx->s2r_replay, pno) )
  {
    uint8_t pt[4];
    if ( _aead_open(bw->dec_ctx, rx->key_s2r, _BWIRE_DIR_S2R, pno,
                    buf, _BWIRE_CTRL_AAD_LEN,
                    buf + _BWIRE_CTRL_AAD_LEN, 4,
                    buf + _BWIRE_CTRL_AAD_LEN + 4, pt) )
    {
      _replay_commit(&rx->s2r_replay, pno);
      uint32_t rsn = _rd32(pt);
      _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, _sanitize_wire_err(rsn));
    }
  }
}

/* _tick_cb(): drive pacing, RTO rescans, delayed CREDIT, and idle timeouts.
*/
static void
_tick_cb(uv_timer_t* han_u)
{
  u3_bwire* bw = (u3_bwire*)han_u->data;
  if ( bw->closing ) return;

  uint64_t now_us  = _now_us();
  uint64_t idle_us = (uint64_t)bw->cfg_u.idle_timeout_ms * 1000ULL;

  //  round-robin sender pass stamped by tick_seq so re-entrant _tx_finish or
  //  u3_bwire_close during _tx_pump cannot invalidate list pointers
  //
  uint64_t tick_seq = ++bw->tick_seq;
  uint64_t start_id = 0;
  if ( bw->rr_tx_id && bw->tx_list ) {
    for ( _tx_sess_t* t = bw->tx_list; t; t = t->next ) {
      if ( t->id == bw->rr_tx_id ) {
        start_id = t->next ? t->next->id : bw->tx_list->id;
        break;
      }
    }
  }

  for ( int pass = 0; pass < 2; pass++ ) {
    for ( ;; ) {
      if ( bw->closing ) return;
      _tx_sess_t* tx = bw->tx_list;
      if ( (0 == pass) && (0 != start_id) ) {
        while ( tx && (tx->id != start_id) ) tx = tx->next;
        if ( !tx ) break;
      }
      while ( tx && (tx->last_tick == tick_seq) ) tx = tx->next;
      if ( !tx ) break;
      tx->last_tick = tick_seq;

      if ( (now_us > tx->last_rx_us) && ((now_us - tx->last_rx_us) >= idle_us) ) {
        _tx_finish(bw, tx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_TIMEOUT);
        continue;
      }

      if ( U3_BWIRE_ST_ACTIVE == tx->state ) {
        uint32_t timed_out = 0;
        for ( uint32_t s = 0; s < _BWIRE_TX_CACHE_SLOTS; s++ ) {
          _tx_batch_t* b = &tx->batches[s];
          if ( _TXB_READY != b->state ) continue;

          if ( !b->proof_acked && (b->proof_pkt_no > 0) &&
               (now_us > b->proof_sent_us) &&
               ((now_us - b->proof_sent_us) >= tx->cc.rto_us) )
          {
            b->proof_pkt_no = 0;
            timed_out++;
          }
          for ( uint32_t j = 0; j < b->leaf_cnt; j++ ) {
            uint64_t infl = b->sent_mask[j] & ~b->acked_mask[j];
            while ( infl ) {
              uint32_t c = (uint32_t)c3_tz_d(infl);
              infl &= ~(1ULL << c);
              if ( (now_us > b->chunk_us[j][c]) &&
                   ((now_us - b->chunk_us[j][c]) >= tx->cc.rto_us) )
              {
                b->sent_mask[j] &= ~(1ULL << c);
                if ( tx->inflight_pkts > 0 ) tx->inflight_pkts--;
                timed_out++;
              }
            }
          }
        }
        if ( timed_out > 0 ) {
          _cc_on_timeout(&tx->cc, timed_out);
        }
        _tx_pump(bw, tx, now_us);
      }
    }
    if ( 0 == start_id ) break;
  }

  //  drive receiver sessions (handshake retries, delayed CREDIT, commit keepalive).
  //  restart traversal after any _rx_finish because on_pull_done may cancel or close.
  //
  for ( ;; ) {
    if ( bw->closing ) return;
    bool restarted = false;
    _rx_sess_t* rx = bw->rx_list;
    while ( rx ) {
      _rx_sess_t* next = rx->next;
      if ( U3_BWIRE_ST_HANDSHAKE == rx->state ) {
        if ( (now_us > rx->last_rx_us) && ((now_us - rx->last_rx_us) >= idle_us) ) {
          _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_TIMEOUT);
          restarted = true;
          break;
        }
        if ( now_us > rx->open_sent_us ) {
          uint32_t sh = (rx->open_tries > 0u) ? (rx->open_tries - 1u) : 0u;
          if ( sh > 4u ) sh = 4u;
          uint64_t backoff = 250000ULL << sh;
          if ( (now_us - rx->open_sent_us) >= backoff ) {
            if ( rx->open_tries >= _BWIRE_OPEN_MAX_TRY ) {
              _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_TIMEOUT);
              restarted = true;
              break;
            }
            if ( U3_BWIRE_AUTH_AZIMUTH == rx->auth_mode ) {
              _maybe_refresh_our_keys(bw, now_us);
            }
            _rx_send_open(bw, rx, now_us);
          }
        }
      }
      else if ( U3_BWIRE_ST_ACTIVE == rx->state ) {
        if ( (now_us > rx->last_rx_us) && ((now_us - rx->last_rx_us) >= idle_us) ) {
          _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_TIMEOUT);
          restarted = true;
          break;
        }
        if ( (now_us > rx->last_credit_us) &&
             ((now_us - rx->last_credit_us) >= _BWIRE_ACK_DELAY_US) )
        {
          _rx_send_credit(bw, rx, now_us, false);
        }
      }
      else if ( U3_BWIRE_ST_COMMITTING == rx->state ) {
        if ( (now_us > rx->last_credit_us) &&
             ((now_us - rx->last_credit_us) >= _BWIRE_COMMIT_KEEP_US) )
        {
          _rx_send_credit(bw, rx, now_us, true);
        }
      }
      else if ( U3_BWIRE_ST_PENDING == rx->state ) {
        if ( (now_us > rx->last_rx_us) && ((now_us - rx->last_rx_us) >= idle_us) ) {
          _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_TIMEOUT);
          restarted = true;
          break;
        }
      }
      rx = next;
    }
    if ( !restarted ) break;
  }

  _maybe_stop_timer(bw);
}

/* _rx_begin_handshake(): compute static Azimuth ECDH and send PULL_OPEN.
*/
typedef struct {
  u3_bwire* bw;
  uint64_t  rx_id;
} _rx_res_req_t;

static void
_rx_begin_handshake(u3_bwire* bw, _rx_sess_t* rx)
{
  if ( U3_BWIRE_AUTH_AZIMUTH == rx->auth_mode ) {
    if ( !rx->has_peer_key ) {
      _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_PKI);
      return;
    }
    if ( !bw->cfg_u.has_our_key ) {
      if ( bw->ops_u.refresh_keys ) {
        rx->waiting_our_key = true;
        _maybe_refresh_our_keys(bw, _now_us());
        return;
      }
      _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_PKI);
      return;
    }
    if ( !_ed_dh(rx->peer_cry_pub, bw->cfg_u.our_cry_sek, rx->ss_static) ) {
      OPENSSL_cleanse(rx->ss_static, 32);
      _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_PKI);
      return;
    }
  }
  else {
    memset(rx->ss_static, 0, 32);
  }

  if ( !rx->has_peer_addr ) {
    _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_PKI);
    return;
  }

  rx->waiting_our_key = false;
  rx->state           = U3_BWIRE_ST_HANDSHAKE;
  _rx_send_open(bw, rx, _now_us());
}

static void
_rx_resolve_cb(void* req_v, c3_o ok_o, const u3_bwire_peer_info* inf_u)
{
  _rx_res_req_t* r  = (_rx_res_req_t*)req_v;
  u3_bwire*      bw = r->bw;
  uint64_t       id = r->rx_id;
  c3_free(r);

  if ( bw->pending_resolves > 0 ) bw->pending_resolves--;
  if ( bw->closing ) {
    _maybe_free_bw(bw);
    return;
  }

  _rx_sess_t* rx = _find_rx_by_id(bw, id);
  if ( !rx || (U3_BWIRE_ST_PENDING != rx->state) ) return;

  if ( (c3y != ok_o) || !inf_u ) {
    _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_PKI);
    return;
  }

  if ( inf_u->has_key ) {
    if ( ((0 != rx->peer_life) && (inf_u->life != rx->peer_life)) ||
         (rx->has_peer_rift && (inf_u->rift != rx->peer_rift)) )
    {
      _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_PKI);
      return;
    }
    memcpy(rx->peer_cry_pub, inf_u->cry_pub, 32);
    rx->peer_life    = inf_u->life;
    rx->peer_rift    = inf_u->rift;
    rx->has_peer_key = true;
    _pki_store(bw, inf_u->ship, inf_u->life, inf_u->rift, inf_u->cry_pub, _now_us());
  }
  if ( !rx->has_peer_addr && inf_u->has_addr ) {
    rx->peer_addr     = inf_u->addr;
    rx->has_peer_addr = true;
  }

  _rx_begin_handshake(bw, rx);
}

static void
_rx_proceed_resolve(u3_bwire* bw, _rx_sess_t* rx)
{
  bool need_key  = (U3_BWIRE_AUTH_AZIMUTH == rx->auth_mode);
  bool need_addr = !rx->has_peer_addr;

  if ( need_key && !bw->cfg_u.has_our_key ) {
    _maybe_refresh_our_keys(bw, _now_us());
  }

  if ( need_key ) {
    uint32_t c_life = 0, c_rift = 0;
    uint8_t  pub[32];
    if ( _pki_lookup(bw, rx->peer_ship, _now_us(), &c_life, &c_rift, pub) &&
         ((0 == rx->peer_life) || (c_life == rx->peer_life)) &&
         (!rx->has_peer_rift || (c_rift == rx->peer_rift)) )
    {
      memcpy(rx->peer_cry_pub, pub, 32);
      rx->peer_life    = c_life;
      rx->peer_rift    = c_rift;
      rx->has_peer_key = true;
      need_key         = false;
    }
  }

  if ( need_key || need_addr ) {
    if ( !bw->ops_u.resolve_peer ) {
      _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_PKI);
      return;
    }
    _rx_res_req_t* r = c3_calloc(sizeof(*r));
    r->bw    = bw;
    r->rx_id = rx->id;
    bw->pending_resolves++;
    bw->ops_u.resolve_peer(bw->ops_u.ctx_v, rx->peer_ship,
                           __(need_key), __(need_addr),
                           _rx_resolve_cb, r);
    return;
  }

  _rx_begin_handshake(bw, rx);
}

/* _rx_prep_work_cb(): check local store and open staging file off-loop.
*/
typedef struct {
  uv_work_t req;
  u3_bwire* bw;
  u3_blob*  lob_u;
  uint64_t  rx_id;
  uint8_t   rot_y[32];
  uint64_t  len_d;
  char      part_path[768];
  bool      local_hit;
  int       raw_fd;
} _rx_prep_work_t;

static void
_rx_prep_work_cb(uv_work_t* req)
{
  _rx_prep_work_t* w = (_rx_prep_work_t*)req->data;
  c3_d have_len = 0;
  if ( (c3y == u3_blob_has(w->lob_u, w->rot_y, &have_len)) &&
       (have_len == w->len_d) )
  {
    w->local_hit = true;
    w->raw_fd    = -1;
    return;
  }
  if ( c3n == u3_blob_has_room(w->lob_u) ) {
    w->raw_fd = -1;
    return;
  }
#ifdef U3_OS_windows
  HANDLE h = CreateFileA(w->part_path,
                         GENERIC_READ | GENERIC_WRITE,
                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if ( INVALID_HANDLE_VALUE == h ) {
    w->raw_fd = -1;
  }
  else {
    w->raw_fd = _open_osfhandle((intptr_t)h, _O_RDWR | _O_BINARY);
    if ( w->raw_fd < 0 ) CloseHandle(h);
  }
#else
  w->raw_fd = open(w->part_path,
                   O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC | O_BINARY, 0600);
#endif
}

static void
_rx_prep_after_cb(uv_work_t* req, int status)
{
  _rx_prep_work_t* w  = (_rx_prep_work_t*)req->data;
  u3_bwire*        bw = w->bw;

  bw->pending_workers--;
  u3_blob_close(w->lob_u);

  _rx_sess_t* rx = bw->closing ? NULL : _find_rx_by_id(bw, w->rx_id);
  if ( !rx || (U3_BWIRE_ST_PENDING != rx->state) ) {
    if ( w->raw_fd >= 0 ) {
      close(w->raw_fd);
      unlink(w->part_path);
    }
    c3_free(w);
    if ( bw->closing ) _maybe_free_bw(bw);
    else _bw_pump_workers(bw);
    return;
  }

  bool local_hit = (0 == status) && w->local_hit;
  int  raw_fd    = (0 == status) ? w->raw_fd : -1;
  char part_path[768];
  snprintf(part_path, sizeof(part_path), "%s", w->part_path);
  if ( (0 != status) && (w->raw_fd >= 0) ) {
    close(w->raw_fd);
    unlink(w->part_path);
  }
  c3_free(w);

  if ( local_hit ) {
    rx->vus_done = rx->n_units;
    _rx_finish(bw, rx, U3_BWIRE_ST_DONE, U3_BWIRE_OK);
    _bw_pump_workers(bw);
    return;
  }

  if ( raw_fd < 0 ) {
    _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_IO);
    _bw_pump_workers(bw);
    return;
  }

  //  slot/bitmap/leaf-CV buffers stay unallocated until OPEN_ACK succeeds
  //
  uint64_t rx_id = rx->id;
  snprintf(rx->part_path, sizeof(rx->part_path), "%s", part_path);
  rx->part_fd = _part_fd_new(raw_fd, rx->part_path);
  _rx_proceed_resolve(bw, rx);
  rx = _find_rx_by_id(bw, rx_id);
  if ( rx ) _rx_wake_waiters(bw, rx);
  _bw_pump_workers(bw);
}

/* _maybe_free_bw(): free endpoint once timers, workers, and resolves finish.
*/
static void
_maybe_free_bw(u3_bwire* bw)
{
  if ( !bw->closing ) return;
  if ( bw->tim_open || (bw->pending_workers > 0) || (bw->pending_resolves > 0) ) {
    return;
  }
  while ( bw->waking_waiters ) {
    _rx_waiter_t* nxt = bw->waking_waiters->next;
    c3_free(bw->waking_waiters);
    bw->waking_waiters = nxt;
  }
  _grant_ht_cleanup(&bw->grants);
  if ( bw->enc_ctx ) EVP_CIPHER_CTX_free(bw->enc_ctx);
  if ( bw->dec_ctx ) EVP_CIPHER_CTX_free(bw->dec_ctx);
  if ( bw->lob_u )   u3_blob_close(bw->lob_u);
  OPENSSL_cleanse(bw->cfg_u.our_cry_sek, 32);
  c3_free(bw);
}

static void
_tim_close_cb(uv_handle_t* han_u)
{
  u3_bwire* bw = (u3_bwire*)han_u->data;
  bw->tim_open    = false;
  bw->tim_running = false;
  _maybe_free_bw(bw);
}

/* u3_bwire_open(): start an asynchronous blob wire endpoint.
*/
u3_bwire*
u3_bwire_open(uv_loop_t*          lup_u,
              u3_blob*            lob_u,
              const u3_bwire_cfg* cfg_u,
              const u3_bwire_ops* ops_u)
{
  if ( !lup_u || !lob_u || !cfg_u || !ops_u ) return NULL;

  u3_bwire* bw = c3_calloc(sizeof(*bw));
  bw->lup_u   = lup_u;
  bw->lob_u   = lob_u;
  u3_blob_ref(lob_u);
  bw->cfg_u   = *cfg_u;
  bw->ops_u   = *ops_u;

  if ( 0 == bw->cfg_u.rx_window_vus )   bw->cfg_u.rx_window_vus   = U3_BWIRE_DEFAULT_RX_WIN_VUS;
  if ( bw->cfg_u.rx_window_vus > _BWIRE_MAX_WIN_VUS ) {
    bw->cfg_u.rx_window_vus = _BWIRE_MAX_WIN_VUS;
  }
  if ( 0 == bw->cfg_u.idle_timeout_ms ) bw->cfg_u.idle_timeout_ms = U3_BWIRE_DEFAULT_IDLE_MS;
  if ( 0 == bw->cfg_u.max_tx_sessions ) bw->cfg_u.max_tx_sessions = U3_BWIRE_DEFAULT_MAX_TX;
  if ( 0 == bw->cfg_u.max_rx_sessions ) bw->cfg_u.max_rx_sessions = U3_BWIRE_DEFAULT_MAX_RX;
  if ( 0 == bw->cfg_u.max_grants )      bw->cfg_u.max_grants      = U3_BWIRE_DEFAULT_MAX_GRANTS;
  if ( 0 == bw->cfg_u.tick_ms )         bw->cfg_u.tick_ms         = U3_BWIRE_DEFAULT_TICK_MS;
  if ( 0 == bw->cfg_u.max_pull_bytes )  bw->cfg_u.max_pull_bytes  = U3_BWIRE_DEFAULT_MAX_PULL;
  if ( bw->cfg_u.max_pull_bytes > _BWIRE_MAX_BLOB_BYTES ) {
    bw->cfg_u.max_pull_bytes = _BWIRE_MAX_BLOB_BYTES;
  }

  bw->enc_ctx = EVP_CIPHER_CTX_new();
  bw->dec_ctx = EVP_CIPHER_CTX_new();
  if ( !bw->enc_ctx || !bw->dec_ctx ) {
    if ( bw->enc_ctx ) EVP_CIPHER_CTX_free(bw->enc_ctx);
    if ( bw->dec_ctx ) EVP_CIPHER_CTX_free(bw->dec_ctx);
    u3_blob_close(lob_u);
    c3_free(bw);
    return NULL;
  }

  _grant_ht_init(&bw->grants);

  //  initialize timer handle without starting it so idle endpoints burn 0 CPU
  //
  uv_timer_init(lup_u, &bw->tim_u);
  bw->tim_u.data  = bw;
  bw->tim_open    = true;
  bw->tim_running = false;
  return bw;
}

/* u3_bwire_ctx(): return the caller context pointer passed in [ops_u].
*/
void*
u3_bwire_ctx(u3_bwire* bw)
{
  return bw ? bw->ops_u.ctx_v : NULL;
}

/* u3_bwire_set_keys(): update local Azimuth encryption key, life, and rift.
*/
void
u3_bwire_set_keys(u3_bwire*  bw,
                  c3_h       life,
                  c3_h       rift,
                  const c3_y cry_sek[32])
{
  if ( !bw || bw->closing || !cry_sek ) return;
  bw->cfg_u.our_life    = life;
  bw->cfg_u.our_rift    = rift;
  memcpy(bw->cfg_u.our_cry_sek, cry_sek, 32);
  bw->cfg_u.has_our_key = 1;

  for ( ;; ) {
    if ( bw->closing ) return;
    bool restarted = false;
    for ( _rx_sess_t* rx = bw->rx_list; rx; rx = rx->next ) {
      if ( (U3_BWIRE_ST_PENDING == rx->state) && rx->waiting_our_key ) {
        rx->waiting_our_key = false;
        _rx_begin_handshake(bw, rx);
        restarted = true;
        break;
      }
      if ( (U3_BWIRE_ST_HANDSHAKE == rx->state) &&
           (U3_BWIRE_AUTH_AZIMUTH == rx->auth_mode) &&
           rx->has_peer_key )
      {
        if ( !_ed_dh(rx->peer_cry_pub, bw->cfg_u.our_cry_sek, rx->ss_static) ) {
          OPENSSL_cleanse(rx->ss_static, 32);
          _rx_finish(bw, rx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_PKI);
          restarted = true;
          break;
        }
      }
    }
    if ( !restarted ) break;
  }
}

/* u3_bwire_close(): stop timers, cancel transfers, and release [bw].
*/
void
u3_bwire_close(u3_bwire* bw)
{
  if ( !bw || bw->closing ) return;
  bw->closing = true;
  OPENSSL_cleanse(bw->cfg_u.our_cry_sek, 32);
  bw->cfg_u.has_our_key = 0;

  while ( bw->tx_list ) {
    _tx_finish(bw, bw->tx_list, U3_BWIRE_ST_CANCELLED, U3_BWIRE_ERR_CANCELLED);
  }
  while ( bw->rx_list ) {
    _rx_finish(bw, bw->rx_list, U3_BWIRE_ST_CANCELLED, U3_BWIRE_ERR_CANCELLED);
  }
  for ( _grant_ht_itr itr = _grant_ht_first(&bw->grants);
        !_grant_ht_is_end(itr);
        itr = _grant_ht_next(itr) )
  {
    _free_grant(itr.data->val);
  }
  _grant_ht_clear(&bw->grants);
  bw->grant_cnt = 0;

  if ( bw->tim_open ) {
    if ( bw->tim_running ) {
      uv_timer_stop(&bw->tim_u);
      bw->tim_running = false;
    }
    uv_close((uv_handle_t*)&bw->tim_u, _tim_close_cb);
  }
  _maybe_free_bw(bw);
}

/* u3_bwire_grant(): mint a bounded capability grant for local blob [rot_y].
*/
c3_o
u3_bwire_grant(u3_bwire*           bw,
               const c3_y          rot_y[32],
               const c3_d          peer_ship[2],
               c3_h                peer_rift,
               c3_h                ttl_sec,
               u3_bwire_grant_out* out_u,
               u3_bwire_err_e*     out_err)
{
  if ( out_err ) *out_err = U3_BWIRE_OK;
  if ( !bw || bw->closing || !rot_y || !out_u ) {
    if ( out_err ) *out_err = U3_BWIRE_ERR_PROTO;
    return c3n;
  }

  uint64_t now_us = _now_us();
  if ( bw->grant_cnt >= bw->cfg_u.max_grants ) {
    _purge_expired_grants(bw, now_us);
  }
  if ( bw->grant_cnt >= bw->cfg_u.max_grants ) {
    if ( out_err ) *out_err = U3_BWIRE_ERR_LIMIT;
    return c3n;
  }

  c3_d len_d = 0;
  if ( c3n == u3_blob_has(bw->lob_u, rot_y, &len_d) ) {
    if ( out_err ) *out_err = U3_BWIRE_ERR_NOT_FOUND;
    return c3n;
  }
  uint32_t nu_chk = 0;
  if ( !_bwire_vu_count(len_d, &nu_chk) ) {
    if ( out_err ) *out_err = U3_BWIRE_ERR_TOO_LARGE;
    return c3n;
  }

  if ( 0 == ttl_sec ) ttl_sec = 3600u;

  _grant_t* g = c3_calloc(sizeof(*g));
  if ( (1 != RAND_bytes(g->grant_id, 16)) || (1 != RAND_bytes(g->ticket, 32)) ) {
    c3_free(g);
    if ( out_err ) *out_err = U3_BWIRE_ERR_IO;
    return c3n;
  }

  memcpy(g->rot_y, rot_y, 32);
  g->len_d = len_d;
  if ( peer_ship ) {
    g->any_peer     = false;
    g->peer_ship[0] = peer_ship[0];
    g->peer_ship[1] = peer_ship[1];
  }
  else {
    g->any_peer = true;
  }
  g->peer_rift  = peer_rift;
  g->expires_us = now_us + (uint64_t)ttl_sec * 1000000ULL;

  _grant_ht_itr itr = _grant_ht_insert(&bw->grants, _make_gid_key(g->grant_id), g);
  if ( _grant_ht_is_end(itr) ) {
    _free_grant(g);
    if ( out_err ) *out_err = U3_BWIRE_ERR_IO;
    return c3n;
  }
  bw->grant_cnt++;

  uv_timeval64_t tv;
  uint64_t wall_ms = (0 == uv_gettimeofday(&tv))
                     ? ((uint64_t)tv.tv_sec * 1000ULL + (uint64_t)(tv.tv_usec / 1000))
                     : (now_us / 1000ULL);

  memcpy(out_u->grant_id, g->grant_id, 16);
  memcpy(out_u->ticket,   g->ticket,   32);
  memcpy(out_u->rot_y,    g->rot_y,    32);
  out_u->len_d      = g->len_d;
  out_u->expires_ms = wall_ms + (uint64_t)ttl_sec * 1000ULL;
  return c3y;
}

/* u3_bwire_revoke(): revoke grant [grant_id] and halt active sender sessions.
*/
c3_o
u3_bwire_revoke(u3_bwire* bw, const c3_y grant_id[16])
{
  if ( !bw || !grant_id ) return c3n;

  bool hit = false;
  if ( _find_grant(bw, grant_id) ) {
    _erase_grant(bw, grant_id);
    hit = true;
  }

  _tx_sess_t* tx = bw->tx_list;
  while ( tx ) {
    _tx_sess_t* next = tx->next;
    if ( 0 == CRYPTO_memcmp(tx->grant_id, grant_id, 16) ) {
      _send_ctrl(bw, &tx->peer_addr, _BWIRE_PKT_CANCEL, tx->session_id,
                 _BWIRE_DIR_S2R, ++tx->tx_pkt_no, tx->key_s2r, U3_BWIRE_ERR_REVOKED);
      _tx_finish(bw, tx, U3_BWIRE_ST_FAILED, U3_BWIRE_ERR_REVOKED);
      hit = true;
    }
    tx = next;
  }
  return hit ? c3y : c3n;
}

/* u3_bwire_pull(): start an asynchronous pull and return transfer id.
*/
c3_d
u3_bwire_pull(u3_bwire*                bw,
              const u3_bwire_pull_req* req_u,
              u3_bwire_err_e*          out_err)
{
  if ( out_err ) *out_err = U3_BWIRE_OK;
  if ( !bw || bw->closing || !req_u ) {
    if ( out_err ) *out_err = U3_BWIRE_ERR_PROTO;
    return 0;
  }
  if ( req_u->len_d > bw->cfg_u.max_pull_bytes ) {
    if ( out_err ) *out_err = U3_BWIRE_ERR_TOO_LARGE;
    return 0;
  }
  if ( bw->rx_cnt >= bw->cfg_u.max_rx_sessions ) {
    if ( out_err ) *out_err = U3_BWIRE_ERR_LIMIT;
    return 0;
  }
  if ( (U3_BWIRE_AUTH_AZIMUTH != req_u->auth_mode) &&
       (U3_BWIRE_AUTH_TICKET != req_u->auth_mode) )
  {
    if ( out_err ) *out_err = U3_BWIRE_ERR_PROTO;
    return 0;
  }

  uint32_t nu = 0;
  if ( !_bwire_vu_count(req_u->len_d, &nu) ) {
    if ( out_err ) *out_err = U3_BWIRE_ERR_TOO_LARGE;
    return 0;
  }

  _rx_sess_t* rx = c3_calloc(sizeof(*rx));
  rx->part_fd = NULL;
  rx->id      = ++bw->next_id;
  if ( (1 != RAND_bytes((uint8_t*)&rx->session_id, 8)) ||
       !_x25519_keygen(rx->e_b_sec, rx->e_b_pub) )
  {
    c3_free(rx);
    if ( out_err ) *out_err = U3_BWIRE_ERR_IO;
    return 0;
  }
  if ( 0 == rx->session_id ) rx->session_id = 1;

  rx->state         = U3_BWIRE_ST_PENDING;
  rx->auth_mode     = req_u->auth_mode;
  rx->peer_ship[0]  = req_u->peer_ship[0];
  rx->peer_ship[1]  = req_u->peer_ship[1];
  rx->peer_life     = req_u->peer_life;
  rx->peer_rift     = req_u->peer_rift;
  rx->has_peer_rift = (0 != req_u->has_peer_rift) || (0 != req_u->peer_rift);
  if ( req_u->has_addr ) {
    rx->peer_addr     = req_u->addr;
    rx->has_peer_addr = true;
  }
  memcpy(rx->grant_id, req_u->grant_id, 16);
  memcpy(rx->ticket,   req_u->ticket,   32);
  memcpy(rx->rot_y,    req_u->rot_y,    32);
  rx->len_d      = req_u->len_d;
  rx->n_units    = nu;
  rx->win_vus    = bw->cfg_u.rx_window_vus;
  if ( rx->win_vus > nu ) rx->win_vus = nu;
  rx->last_rx_us = _now_us();

  //  check local blob hit and open staging file off the event-loop thread
  //
  _rx_prep_work_t* w = c3_calloc(sizeof(*w));
  if ( c3n == u3_blob_part_path(bw->lob_u, rx->id,
                                w->part_path, sizeof(w->part_path)) )
  {
    c3_free(w);
    _free_rx_sess(rx);
    if ( out_err ) *out_err = U3_BWIRE_ERR_IO;
    return 0;
  }
  w->req.data = w;
  w->bw       = bw;
  w->lob_u    = bw->lob_u;
  u3_blob_ref(w->lob_u);
  w->rx_id    = rx->id;
  memcpy(w->rot_y, rx->rot_y, 32);
  w->len_d    = rx->len_d;
  w->raw_fd   = -1;

  rx->next    = bw->rx_list;
  bw->rx_list = rx;
  bw->rx_cnt++;
  _ensure_timer(bw);

  c3_d rx_id = rx->id;
  bw->pending_workers++;
  if ( 0 != uv_queue_work(bw->lup_u, &w->req, _rx_prep_work_cb, _rx_prep_after_cb) ) {
    bw->pending_workers--;
    u3_blob_close(w->lob_u);
    c3_free(w);
    _rx_sess_t** pp = &bw->rx_list;
    while ( *pp ) {
      if ( *pp == rx ) {
        *pp = rx->next;
        bw->rx_cnt--;
        break;
      }
      pp = &(*pp)->next;
    }
    _free_rx_sess(rx);
    _maybe_stop_timer(bw);
    if ( out_err ) *out_err = U3_BWIRE_ERR_IO;
    return 0;
  }

  return rx_id;
}

/* u3_bwire_cancel(): cancel transfer [xfer_id] immediately.
*/
c3_o
u3_bwire_cancel(u3_bwire* bw, c3_d xfer_id)
{
  if ( !bw || bw->closing || (0 == xfer_id) ) return c3n;

  _rx_sess_t* rx = _find_rx_by_id(bw, xfer_id);
  if ( rx ) {
    if ( U3_BWIRE_ST_ACTIVE == rx->state ) {
      _send_ctrl(bw, &rx->peer_addr, _BWIRE_PKT_CANCEL, rx->session_id,
                 _BWIRE_DIR_R2S, ++rx->rx_pkt_no, rx->key_r2s, U3_BWIRE_ERR_CANCELLED);
    }
    _rx_finish(bw, rx, U3_BWIRE_ST_CANCELLED, U3_BWIRE_ERR_CANCELLED);
    return c3y;
  }

  _tx_sess_t* tx = _find_tx_by_id(bw, xfer_id);
  if ( tx ) {
    if ( U3_BWIRE_ST_ACTIVE == tx->state ) {
      _send_ctrl(bw, &tx->peer_addr, _BWIRE_PKT_CANCEL, tx->session_id,
                 _BWIRE_DIR_S2R, ++tx->tx_pkt_no, tx->key_s2r, U3_BWIRE_ERR_CANCELLED);
    }
    _tx_finish(bw, tx, U3_BWIRE_ST_CANCELLED, U3_BWIRE_ERR_CANCELLED);
    return c3y;
  }
  return c3n;
}

/* u3_bwire_get_xfer(): snapshot status of transfer [xfer_id].
*/
c3_o
u3_bwire_get_xfer(u3_bwire* bw, c3_d xfer_id, u3_bwire_xfer_info* out_u)
{
  if ( !bw || !out_u || (0 == xfer_id) ) return c3n;

  _rx_sess_t* rx = _find_rx_by_id(bw, xfer_id);
  if ( rx ) {
    _fill_rx_info(rx, out_u);
    return c3y;
  }
  _tx_sess_t* tx = _find_tx_by_id(bw, xfer_id);
  if ( tx ) {
    _fill_tx_info(tx, out_u);
    return c3y;
  }
  for ( uint32_t i = 0; i < bw->done_cnt; i++ ) {
    uint32_t idx = (bw->done_head + _BWIRE_KEEP_DONE_MAX - 1u - i) % _BWIRE_KEEP_DONE_MAX;
    if ( bw->done_ring[idx].id == xfer_id ) {
      *out_u = bw->done_ring[idx];
      return c3y;
    }
  }
  return c3n;
}

/* u3_bwire_list_xfers(): copy up to [max_i] transfer snapshots into [out_u].
*/
size_t
u3_bwire_list_xfers(u3_bwire* bw, u3_bwire_xfer_info* out_u, size_t max_i)
{
  if ( !bw || !out_u || (0 == max_i) ) return 0;

  size_t n = 0;
  for ( _rx_sess_t* rx = bw->rx_list; rx && (n < max_i); rx = rx->next ) {
    _fill_rx_info(rx, &out_u[n++]);
  }
  for ( _tx_sess_t* tx = bw->tx_list; tx && (n < max_i); tx = tx->next ) {
    _fill_tx_info(tx, &out_u[n++]);
  }
  for ( uint32_t i = 0; (i < bw->done_cnt) && (n < max_i); i++ ) {
    uint32_t idx = (bw->done_head + _BWIRE_KEEP_DONE_MAX - 1u - i) % _BWIRE_KEEP_DONE_MAX;
    out_u[n++] = bw->done_ring[idx];
  }
  return n;
}

/* u3_bwire_rx_avail(): inspect verified byte frontier for RX [xfer_id] and
**   optionally return a non-inheritable dup'd staging fd for progressive reads.
*/
c3_o
u3_bwire_rx_avail(u3_bwire*         bw,
                  c3_d              xfer_id,
                  c3_d*             avail_d,
                  c3_d*             total_d,
                  c3_y              rot_y[32],
                  u3_bwire_state_e* st_e,
                  c3_i*             dup_fd)
{
  if ( dup_fd ) *dup_fd = -1;
  if ( !bw || bw->closing || (0 == xfer_id) ) return c3n;

  _rx_sess_t* rx = _find_rx_by_id(bw, xfer_id);
  if ( rx ) {
    c3_d v_d = (c3_d)rx->base_vu * (c3_d)U3_BAO_VU_SIZE;
    if ( (v_d > rx->len_d) ||
         (U3_BWIRE_ST_COMMITTING == rx->state) ||
         (U3_BWIRE_ST_DONE == rx->state) )
    {
      v_d = rx->len_d;
    }
    if ( avail_d ) *avail_d = v_d;
    if ( total_d ) *total_d = rx->len_d;
    if ( rot_y )   memcpy(rot_y, rx->rot_y, 32);
    if ( st_e )    *st_e = rx->state;
    if ( dup_fd && rx->part_fd && (rx->part_fd->fd >= 0) ) {
#ifdef U3_OS_windows
      HANDLE src_h = (HANDLE)_get_osfhandle(rx->part_fd->fd);
      HANDLE dst_h = INVALID_HANDLE_VALUE;
      if ( (INVALID_HANDLE_VALUE != src_h) &&
           DuplicateHandle(GetCurrentProcess(), src_h,
                           GetCurrentProcess(), &dst_h,
                           0, FALSE, DUPLICATE_SAME_ACCESS) )
      {
        int nfd = _open_osfhandle((intptr_t)dst_h, _O_RDONLY | _O_BINARY);
        if ( nfd < 0 ) CloseHandle(dst_h);
        *dup_fd = nfd;
      }
#elif defined(F_DUPFD_CLOEXEC)
      *dup_fd = fcntl(rx->part_fd->fd, F_DUPFD_CLOEXEC, 0);
#else
      int nfd = dup(rx->part_fd->fd);
      if ( nfd >= 0 ) {
        (void)fcntl(nfd, F_SETFD, FD_CLOEXEC);
      }
      *dup_fd = nfd;
#endif
    }
    return c3y;
  }

  u3_bwire_xfer_info inf;
  if ( (c3y == u3_bwire_get_xfer(bw, xfer_id, &inf)) && inf.is_rx ) {
    if ( avail_d ) *avail_d = (U3_BWIRE_ST_DONE == inf.state) ? inf.len_d : 0;
    if ( total_d ) *total_d = inf.len_d;
    if ( rot_y )   memcpy(rot_y, inf.rot_y, 32);
    if ( st_e )    *st_e = inf.state;
    return c3y;
  }

  return c3n;
}

/* u3_bwire_watch_rx(): register a bounded one-shot wake callback on [xfer_id].
*/
void
u3_bwire_watch_rx(u3_bwire*               bw,
                  c3_d                    xfer_id,
                  u3_bwire_stream_wake_cb cb_f,
                  void*                   ctx_v)
{
  if ( !bw || bw->closing || !cb_f || (0 == xfer_id) ) return;
  _rx_sess_t* rx = _find_rx_by_id(bw, xfer_id);
  if ( !rx ) return;
  for ( _rx_waiter_t* w = rx->waiters; w; w = w->next ) {
    if ( w->ctx_v == ctx_v ) {
      w->cb_f = cb_f;
      return;
    }
  }
  if ( rx->waiter_cnt >= _BWIRE_MAX_WAITERS ) return;
  _rx_waiter_t* w = c3_calloc(sizeof(*w));
  w->cb_f     = cb_f;
  w->ctx_v    = ctx_v;
  w->next     = rx->waiters;
  rx->waiters = w;
  rx->waiter_cnt++;
}

/* u3_bwire_unwatch_rx(): cancel any pending or mid-wake callback for [ctx_v].
*/
void
u3_bwire_unwatch_rx(u3_bwire* bw, c3_d xfer_id, void* ctx_v)
{
  if ( !bw || (0 == xfer_id) ) return;
  _rx_sess_t* rx = _find_rx_by_id(bw, xfer_id);
  if ( rx ) {
    _rx_waiter_t** pp = &rx->waiters;
    while ( *pp ) {
      if ( (*pp)->ctx_v == ctx_v ) {
        _rx_waiter_t* dead = *pp;
        *pp = dead->next;
        if ( rx->waiter_cnt > 0 ) rx->waiter_cnt--;
        c3_free(dead);
        break;
      }
      pp = &(*pp)->next;
    }
  }
  _rx_waiter_t** wp = &bw->waking_waiters;
  while ( *wp ) {
    if ( (*wp)->ctx_v == ctx_v ) {
      _rx_waiter_t* dead = *wp;
      *wp = dead->next;
      c3_free(dead);
      break;
    }
    wp = &(*wp)->next;
  }
}

/* u3_bwire_on_udp(): feed one received UDP datagram into [bw].
*/
void
u3_bwire_on_udp(u3_bwire*                 bw,
                const struct sockaddr_in* src_u,
                const c3_y*               buf_y,
                size_t                    len_i)
{
  if ( !bw || bw->closing || !src_u || !buf_y ) return;
  if ( c3n == u3_bwire_is_pkt(buf_y, len_i) ) return;
  if ( len_i > U3_BWIRE_MAX_PKT ) return;

  uint8_t  type   = buf_y[1];
  uint64_t now_us = _now_us();

  switch ( type ) {
    case _BWIRE_PKT_OPEN:     _on_pull_open(bw, src_u, buf_y, len_i, now_us); break;
    case _BWIRE_PKT_OPEN_ACK: _on_open_ack(bw, src_u, buf_y, len_i, now_us);  break;
    case _BWIRE_PKT_CREDIT:   _on_credit(bw, src_u, buf_y, len_i, now_us);    break;
    case _BWIRE_PKT_PROOF:    _on_proof(bw, src_u, buf_y, len_i, now_us);     break;
    case _BWIRE_PKT_DATA:     _on_data(bw, src_u, buf_y, len_i, now_us);      break;
    case _BWIRE_PKT_CANCEL:
    case _BWIRE_PKT_DONE:     _on_ctrl(bw, type, buf_y, len_i);               break;
    default:                  break;
  }
}

/* u3_bwire_state_str(): human-readable state label.
*/
const c3_c*
u3_bwire_state_str(u3_bwire_state_e st_e)
{
  switch ( st_e ) {
    case U3_BWIRE_ST_PENDING:    return "pending";
    case U3_BWIRE_ST_HANDSHAKE:  return "handshake";
    case U3_BWIRE_ST_ACTIVE:     return "active";
    case U3_BWIRE_ST_COMMITTING: return "committing";
    case U3_BWIRE_ST_DONE:       return "done";
    case U3_BWIRE_ST_FAILED:     return "failed";
    case U3_BWIRE_ST_CANCELLED:  return "cancelled";
    default:                     return "unknown";
  }
}

/* u3_bwire_err_str(): human-readable error label.
*/
const c3_c*
u3_bwire_err_str(u3_bwire_err_e err_e)
{
  switch ( err_e ) {
    case U3_BWIRE_OK:            return "ok";
    case U3_BWIRE_ERR_TIMEOUT:   return "timeout";
    case U3_BWIRE_ERR_TOO_LARGE: return "too_large";
    case U3_BWIRE_ERR_CANCELLED: return "cancelled";
    case U3_BWIRE_ERR_REVOKED:   return "revoked";
    case U3_BWIRE_ERR_CORRUPT:   return "corrupt";
    case U3_BWIRE_ERR_IO:        return "io";
    case U3_BWIRE_ERR_LIMIT:     return "limit";
    case U3_BWIRE_ERR_PKI:       return "pki";
    case U3_BWIRE_ERR_PROTO:     return "proto";
    case U3_BWIRE_ERR_NOT_FOUND: return "not_found";
    default:                     return "unknown";
  }
}
