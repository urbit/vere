/// @file

#include "vere.h"
#include "ivory.h"

#include "noun.h"
#include "ur/ur.h"
#include "ship.h"
#include "io/ames/stun.h"
#include "mesa/mesa.h"
#include "mesa/bitset.h"
#include <allocate.h>
#include <error.h>
#include <imprison.h>
#include <inttypes.h>
#include <jets/q.h>
#include <manage.h>
#include <c3/motes.h>
#include <retrieve.h>
#include <stdio.h>
#include <string.h>
#include <types.h>
#include <stdlib.h>
#include "lss.h"
#include "arena.h"

static c3_o dop_o = c3n;

static c3_y are_y[524288];


// #define MESA_DEBUG     c3y
#define RED_TEXT    "\033[0;31m"
#define DEF_TEXT    "\033[0m"
#define REORDER_THRESH  5

#define DIRECT_ROUTE_TIMEOUT_MICROS 5000000
#define DIRECT_ROUTE_RETRY_MICROS   1000000
#define PIT_EXPIRE_MICROS           20000000

#define JUMBO_CACHE_MAX_SIZE 200000000 // 200 mb

//  a jumbo frame is 2^jum_y bits (--jumbo-bloq): MESA_JUMBO_FRAGS
//  fragments of a kilobyte. a message is asked for, and given to arvo,
//  as one frame, so it's as long as a frame can be
//
#define MESA_JUMBO_BOQ    ((c3_y)u3_Host.ops_u.jum_y)
#define MESA_JUMBO_FRAGS  (1ULL << (u3_Host.ops_u.jum_y - 13))

#define PEEK_QUEUE_MAX       40
#define POKE_QUEUE_MAX       30

// logging and debug symbols
#define MESA_SYM_DESC(SYM) MESA_DESC_ ## SYM
#define MESA_SYM_FIELD(SYM) MESA_FIELD_ ## SYM
#ifdef MESA_DEBUG
  #define MESA_LOG(SAM_U, SYM, ...) { SAM_U->sat_u.MESA_SYM_FIELD(SYM)++; u3l_log("mesa: (%u) %s", __LINE__, MESA_SYM_DESC(SYM)); }
#else
  #define MESA_LOG(SAM_U, SYM, ...) { SAM_U->sat_u.MESA_SYM_FIELD(SYM)++; }
#endif

typedef struct _u3_mesa_stat {
  c3_h dop_h;  // dropped for other reasons
  c3_h ser_h;  // dropped for serialisation
  c3_h aut_h;  // droppped for auth
  c3_h apa_h;  // dropped bc no interest
  c3_h inv_h;  // non-fatal invariant violation
  c3_h dup_h;  // duplicates
} u3_mesa_stat;

#define MESA_DESC_STRANGE "dropped strange packet"
#define MESA_FIELD_STRANGE dop_h

#define MESA_DESC_SERIAL "dropped packet (serialisation)"
#define MESA_FIELD_SERIAL ser_h

#define MESA_DESC_AUTH "dropped packet (authentication)"
#define MESA_FIELD_AUTH aut_h

#define MESA_DESC_INVARIANT "invariant violation"
#define MESA_FIELD_INVARIANT inv_h

#define MESA_DESC_APATHY "dropped packet (no interest)"
#define MESA_FIELD_APATHY apa_h

#define MESA_DESC_DUPE "dropped packet (duplicate)"
#define MESA_FIELD_DUPE dup_h

// routing table sentinels
#define MESA_CZAR         1  // pending dns lookup
#define MESA_ROUT         2  // have route
//
// hop enum

#define _mesa_met3_h(a_h) ((c3_bits_half(a_h) + 0x7) >> 3)

struct _u3_mesa_pact;

typedef struct _u3_pact_stat {
  c3_d  sen_d; // last sent
  c3_y  tie_y; // tries
  c3_y  sip_y; // skips
} u3_pact_stat;

struct _u3_mesa;

typedef struct _u3_gage {
  c3_h     rtt_h;  // rtt
  c3_h     rto_h;  // rto
  c3_h     rtv_h;  // rttvar
  c3_h     wnd_h;  // cwnd
  c3_h     wnf_h;  // cwnd fraction
  c3_h     sst_h;  // ssthresh
  //
} u3_gage;

struct _u3_mesa;

typedef struct _u3_mesa_pict {
  uv_udp_send_t      snd_u;
  struct _u3_mesa*   sam_u;
  u3_mesa_pact       pac_u;
} u3_mesa_pict;

typedef struct _u3_lane_state {
  c3_d  sen_d;  //  last sent date
  c3_d  her_d;  //  last heard date
  c3_h  rtt_h;  //  round-trip time
  c3_h  rtv_h;  //  round-trip time variance
} u3_lane_state;

/* _u3_mesa: next generation networking
 */

typedef struct _u3_pit_addr u3_pit_addr;

typedef struct sockaddr_in sockaddr_in;

typedef struct _u3_pit_addr {
  sockaddr_in sdr_u;
  u3_pit_addr* nex_p;
} u3_pit_addr;

typedef struct _u3_pit_entry {
  u3_pit_addr* adr_u;
  c3_d         tim_d;
  arena        are_u;
} u3_pit_entry;

typedef struct _u3_shap {
  c3_d hed_d;
  c3_d tel_d;
} u3_shap;


static u3_shap u3_ship_to_shap( u3_ship ship )
{
  return (u3_shap){ship[0], ship[1]};
}

static void u3_shap_to_ship( u3_ship ship, u3_shap shap )
{
  ship[0] = shap.hed_d;
  ship[1] = shap.tel_d;
}

static void u3_free_pit( u3_pit_entry* pit_u )
{
  arena_free(&pit_u->are_u);
}

static void u3_free_str( u3_str key )
{
  c3_free(key.str_c);
}

static uint64_t u3_hash_str( u3_str key )
{
  c3_d hash = 0xcbf29ce484222325ull;
  for (c3_h i = 0; i < key.len_h; i++) {
    hash = ( (unsigned char)*(key.str_c)++ ^ hash ) * 0x100000001b3ull;
  }
  return hash;
}

static uint64_t u3_cmpr_str( u3_str key1, u3_str key2 )
{
  return key1.len_h == key2.len_h && memcmp( key1.str_c, key2.str_c, key1.len_h ) == 0;
}

static uint64_t u3_cmpr_shap( u3_shap ship1, u3_shap ship2 )
{
  return ship1.hed_d == ship2.hed_d && ship1.tel_d == ship2.tel_d;
}

static uint64_t u3_hash_shap(u3_shap ship)
{
  uint64_t combined = ship.hed_d ^ (ship.tel_d * 0x9e3779b97f4a7c15ull);
  combined ^= combined >> 23;
  combined *= 0x2127599bf4325c37ull;
  combined ^= combined >> 47;
  return combined;
}

typedef struct _u3_pend_req u3_pend_req;

#define NAME req_map
#define KEY_TY u3_str
#define HASH_FN u3_hash_str
#define CMPR_FN u3_cmpr_str
#define VAL_TY u3_pend_req*
#include "verstable.h"

#define NAME pit_map
#define KEY_TY u3_str
#define HASH_FN u3_hash_str
#define CMPR_FN u3_cmpr_str
#define VAL_TY u3_pit_entry*
#define VAL_DTOR_FN u3_free_pit
#include "verstable.h"

#define NAME gag_map
#define KEY_TY u3_shap
#define HASH_FN u3_hash_shap
#define CMPR_FN u3_cmpr_shap
#define VAL_TY u3_gage*
#include "verstable.h"

typedef enum _u3_mesa_ctag {
  CTAG_WAIT = 1,
  CTAG_BLOCK = 2,
} u3_mesa_ctag;


typedef struct _u3_scry_handle {
  void* vod_p;
  arena are_u;
} u3_scry_handle;

//  jumbo frame cache value
//
typedef struct _u3_mesa_line {
  u3_mesa_name nam_u;  //  full name for data, ready to serialize
  u3_auth_data aut_u;  //  message authenticator
  c3_d         tob_d;  //  number of bytes in whole message
  c3_d         dat_d;  //  bytes of fragment data in this frame
  u3f_hand     han_u;  //  its file, open while it's read from
  u3_atom      pac;    //  the frame (ours): its data is read from it,
  c3_d         off_d;  //    from here (1024 bytes per fragment), and
                       //    never copied: it may be a far atom
  c3_d         len_d;  //  bytes allocated for what follows
  c3_y*        tip_y;  //  initial Merkle spine, nullable
  c3_y*        haz_y;  //  hash pairs    (64 bytes per fragment), or
  c3_i         haz_i;  //    the open file they're in, if there are
  c3_c*        haz_c;  //    too many to hold: its path (ours)
  arena        are_u;
} u3_mesa_line;

/* _mesa_line_read(): [len_h] bytes of a frame's data from [cur_d].
*/
static void
_mesa_line_read(u3_mesa_line* lin_u, c3_d cur_d, c3_h len_h, c3_y* buf_y)
{
  if ( u3r_is_far(lin_u->pac) ) {
    u3a_far* far_u = u3a_far_of((u3a_atom*)u3a_to_ptr(lin_u->pac));

    if ( c3n == u3f_read_with(&lin_u->han_u, far_u->spa_u,
                              (c3_w)far_u->num_d,
                              lin_u->off_d + cur_d, len_h, buf_y) )
    {
      u3l_log("mesa: jumbo frame read failed");
      memset(buf_y, 0, len_h);
    }
  }
  else {
    u3r_bytes((c3_w)(lin_u->off_d + cur_d), len_h, buf_y, lin_u->pac);
  }
}


static void u3_free_line( u3_mesa_line* lin_u )
{
  // CTAG_WAIT, CTAG_BLOCK
  if ( lin_u > (u3_mesa_line*)2 ) {
    u3f_hand_done(&lin_u->han_u);
    u3z(lin_u->pac);

    if ( lin_u->haz_c ) {
      close(lin_u->haz_i);
      c3_unlink(lin_u->haz_c);
      c3_free(lin_u->haz_c);
    }
    arena_free(&lin_u->are_u);
  }
}

#define NAME jum_map
#define KEY_TY u3_str
#define KEY_DTOR_FN u3_free_str
#define VAL_DTOR_FN u3_free_line
#define HASH_FN u3_hash_str
#define CMPR_FN u3_cmpr_str
#define VAL_TY u3_mesa_line*
#include "verstable.h"

typedef struct _u3_peer u3_peer;

#define NAME per_map
#define KEY_TY u3_shap
#define HASH_FN u3_hash_shap
#define CMPR_FN u3_cmpr_shap
#define VAL_TY u3_peer*
#include "verstable.h"

typedef struct _u3_mesa {
  u3_auto            car_u;
  u3_pier*           pir_u;
  union {
    uv_udp_t         wax_u;
    uv_handle_t      had_u;
  };
  u3_mesa_stat       sat_u;       //  statistics
  c3_m               sev_m;       //  XX: ??
  c3_o               for_o;       //  is forwarding
  per_map            per_u;       //  (map ship u3_peer)
  c3_d               jum_d;       //  bytes in jumbo cache
  jum_map            jum_u;       //  jumbo cache
  c3_o               bar_o;       //  ask for frames alone, until told no
  gag_map            gag_u;       //  lane cache
  pit_map            pit_u;       //  (map path [our=? las=(set lane)])
  req_map            req_u;       //  (map [rift path] u3_pend_req)
  c3_c*              dns_c;       //  turf (urb.otrg)
  c3_d               tim_d;       //  XX: remove
  arena              are_u;       //  per packet arena
  arena              par_u;       //  permanent arena
  uv_timer_t         tim_u;       //  pit clear timer
} u3_mesa;

typedef struct _u3_peer {
  u3_mesa*       sam_u;  //  backpointer
  u3_ship        her_u;  //  who is this peer
  c3_o           ful_o;  //  has this been initialized?
  sockaddr_in    dan_u;  //  direct lane (nullable)
  u3_lane_state  dir_u;  //  direct lane state
  c3_y           imp_y;  //  galaxy @p
  u3_lane_state  ind_u;  //  indirect lane state
} u3_peer;

//  a message long enough to be a far atom (see noun/far.h) is received
//  into a file, not into memory: its fragments are written where they
//  go as they arrive, after room for the head of the jumbo frame that
//  arvo is given, so that the frame is the file, and is never copied.
//
#define MESA_FILE_HEAD  4096

typedef struct _u3_pend_req {
  c3_c*                  pax_c; // the file's path, or 0 for memory ([dat_y])
  c3_i                   fid_i; // the file, while it's open
  u3_peer*               per_u; // backpointer
  c3_d                   nex_d; // number of the next fragment to be sent
  c3_d                   tof_d; // total number of expected fragments
  c3_d                   tob_d; // total number of expected bytes
  u3_auth_data           aut_u; // message authenticator
  uv_timer_t             tim_u; // timehandler
  c3_y*                  dat_y; // ((mop @ud *) lte)
  c3_d                   hav_d; // how many fragments we've received
  c3_d                   lef_d; // lowest fragment number currently in flight/pending
  c3_d                   out_d; // outstanding fragments in flight
  c3_d                   old_d; // frag num of oldest packet sent
  c3_d                   ack_d; // highest acked fragment number
  u3_gage*               gag_u; // congestion control
  lss_pair*              mis_u; // misordered packets
  lss_verifier*          los_u; // Lockstep verifier
  u3_mesa_pict*          pic_u; // preallocated request packet
  u3_pact_stat*          wat_u; // ((mop @ud packet-state) lte)
  u3_bitset              was_u; // ((mop @ud ?) lte)
  //  stats TODO: use
  c3_d                   beg_d; // date when request began
  c3_o                   ver_o; // authenticator verified, buffers allocated
  arena                  are_u; // request state, allocated on first page
  arena                  bod_u; // message-sized buffers, allocated once verified
} u3_pend_req;

/*
 *  typedef u3_mesa_req u3_noun
 *  [tot=@ waiting=(set @ud) missing=(set @ud) nex=@ud dat=(map @ud @)]
 */

typedef struct _u3_cace_enty {
  u3_mesa_ctag      typ_y;
  union {
    // u03_mesa_cace_wait  wat_u;
    // u3_mesa_cace_item  res_u;
  };
} u3_cace_enty;

// Sent request
//   because of lifecycles a u3_mesa_pact may have several libuv
//   callbacks associated with it, so we can't those as callback
//   instead just alloc new buffer and stick here
typedef struct _u3_seal {
  uv_udp_send_t    snd_u;  // udp send request
  u3_mesa*         sam_u;
  c3_h             len_h;
  c3_y*            buf_y;
  arena            are_u;
} u3_seal;

typedef struct _u3_mesa_cb_data {
  u3_mesa*     sam_u;
  u3_mesa_name nam_u;
  sockaddr_in  lan_u;
  c3_o         bar_o;  //  asked for the frame alone (%bare)
} u3_mesa_cb_data;

static c3_d
get_millis() {
	struct timeval tp;

	gettimeofday(&tp, NULL);
	return ((c3_d)tp.tv_sec * 1000ull) + ((c3_d)tp.tv_usec / 1000ull);
	// Convert the seconds to milliseconds by multiplying by 1000
	// Convert the microseconds to milliseconds by dividing by 1000
}

static void
_log_buf(c3_y* buf_y, c3_h len_h)
{
  for( c3_h i_h = 0; i_h < len_h; i_h++ ) {
    fprintf(stderr, "%02x", buf_y[i_h]);
  }
  fprintf(stderr, "\r\n");
}

static void
_log_gage(u3_gage* gag_u)
{
  u3l_log("gauge at %p", gag_u);
  u3l_log("rtt: %f", ((double)gag_u->rtt_h / 1000));
  u3l_log("rto: %f", ((double)gag_u->rto_h / 1000));
  u3l_log("rttvar: %f", ((double)gag_u->rtv_h / 1000));
  u3l_log("cwnd: %u", gag_u->wnd_h);
  u3l_log("cwnd fraction: %f", gag_u->wnf_h / (float)gag_u->wnd_h );
  u3l_log("ssthresh: %u", gag_u->sst_h);
  //u3l_log("algorithm: %s", gag_u->alg_c);
}

static void
_log_lane(u3_lane* lan_u)
{
  u3l_log("mesa: lane (%s,%u)", u3r_string(u3dc("scot", c3__if, u3i_half(lan_u->pip_h))), lan_u->por_s);
}

static void _log_peer(u3_peer* per_u)
{
  if ( per_u == NULL ) {
    u3l_log("NULL peer");
    return;
  }
  u3l_log("dir");
  u3l_log("galaxy: %s", u3r_string(u3dc("scot", 'p', per_u->imp_y)));
}

static void
_log_pend_req(u3_pend_req* req_u)
{
  if( req_u == NULL ) {
    u3l_log("pending request was NULL");
    return;
  }
  u3l_log("have: %"PRIu64, req_u->hav_d);
  u3l_log("next: %"PRIu64, req_u->nex_d);
  u3l_log("total: %" PRIu64, req_u->tof_d);
  u3l_log("gage: %c", req_u->gag_u == NULL ? 'n' : 'y');
}

static void
_log_mesa_data(u3_mesa_data dat_u)
{
  u3l_log("total bytes: %" PRIu64, dat_u.tob_d);
  u3l_log("frag len: %u", dat_u.len_h);
}

/* _mesa_lop(): find beginning of page containing fra_d
*/
static inline c3_d
_mesa_lop(c3_d fra_d)
{
  return fra_d & ~(MESA_JUMBO_FRAGS - 1);
}

static c3_d
_get_now_micros()
{
  struct timeval tim_u;
  gettimeofday(&tim_u, NULL);
	return ((c3_d)tim_u.tv_sec * 1000ull * 1000ull) + (c3_d)tim_u.tv_usec;
}

static c3_d
_abs_dif(c3_d ayy_d, c3_d bee_d)
{
  return ayy_d > bee_d ? ayy_d - bee_d : bee_d - ayy_d;
}

static c3_d
_clamp_rto(c3_d rto_d) {
  return c3_min(c3_max(rto_d, 200 * 1000), 25000 * 1000); // ~s25 max backoff
}

static inline c3_o
_mesa_is_lane_zero(sockaddr_in lan_u)
{
  return __((lan_u.sin_addr.s_addr == 0) && (lan_u.sin_port == 0));
}

static c3_o
_mesa_is_direct_mode(u3_peer* per_u)
{
  c3_d now_d = _get_now_micros();
  return __(per_u->dir_u.her_d + DIRECT_ROUTE_TIMEOUT_MICROS > now_d);
}

/*  _mesa_encode_path(): produce buf_y as a parsed path
*/
static u3_noun
_mesa_encode_path(c3_h len_h, c3_y* buf_y)
{
  u3_noun  pro;
  u3_noun* lit = &pro;

  {
    u3_noun*   hed;
    u3_noun*   tel;
    c3_y*    fub_y = buf_y;
    c3_y     car_y;
    c3_h     tem_h;
    u3i_slab sab_u;

    while ( len_h-- ) {
      car_y = *buf_y++;
      if ( len_h == 0 ) {
        buf_y++;
        car_y = 47;
      }

      if ( 47 == car_y ) {
        tem_h = buf_y - fub_y - 1;
        u3i_slab_bare(&sab_u, 3, tem_h);
        sab_u.buf_w[sab_u.len_w - 1] = 0;
        memcpy(sab_u.buf_y, fub_y, tem_h);

        *lit  = u3i_defcons(&hed, &tel);
        *hed  = u3i_slab_moot(&sab_u);
        lit   = tel;
        fub_y = buf_y;
      }
    }
  }

  *lit = u3_nul;

  return pro;
}

static void
_mesa_copy_auth_data(u3_auth_data* des_u, u3_auth_data* src_u)
{
  des_u->typ_e = src_u->typ_e;
  switch ( des_u->typ_e ) {
    case AUTH_HMAC: {
      memcpy(des_u->mac_y, src_u->mac_y, 16);
    } break;
    case AUTH_SIGN: {
      memcpy(des_u->sig_y, src_u->sig_y, 64);
    } break;
    case AUTH_PAIR: {
      memcpy(des_u->has_y, src_u->has_y, 64);
    } break;
    case AUTH_NONE: {
    } break;
    default: u3_assert(!"unreachable");
  }
}

static void
_mesa_copy_name(u3_mesa_name* des_u, u3_mesa_name* src_u, arena* are_u)
{
  memcpy(des_u, src_u, sizeof(u3_mesa_name));
  u3_ship_copy(des_u->her_u, src_u->her_u);
  des_u->str_u.str_c = new(are_u, c3_c, src_u->str_u.len_h);
  memcpy(des_u->str_u.str_c, src_u->str_u.str_c, src_u->str_u.len_h);
  des_u->pat_c = des_u->str_u.str_c + (src_u->pat_c - src_u->str_u.str_c);
}

static u3_mesa_name*
_mesa_copy_name_alloc(u3_mesa_name* src_u, arena* are_u)
{
  u3_mesa_name* des_u = new(are_u, u3_mesa_name, 1);
  _mesa_copy_name(des_u, src_u, are_u);
  return des_u;
}

static u3_atom
_dire_etch_ud(c3_d num_d)
{
  c3_y  hun_y[26];
  c3_y* buf_y = u3s_etch_ud_smol(num_d, hun_y);
  c3_h  dif_h = (c3_p)buf_y - (c3_p)hun_y;
  return u3i_bytes(26 - dif_h, buf_y); // XX known-non-null
}

/* _mesa_request_key(): produce key for request hashtable sam_u->req_p from nam_u
*/
u3_noun
_mesa_request_key(u3_mesa_name* nam_u)
{
  u3_noun pax = _mesa_encode_path(nam_u->pat_s, (c3_y*)nam_u->pat_c);
  u3_noun res = u3nc(u3i_half(nam_u->rif_h), pax);
  return res;
}

static void
_init_gage(u3_gage* gag_u)  //  microseconds
{
  gag_u->rto_h = 200 * 1000;
  gag_u->rtt_h = 1000 * 1000;  // ~s1
  gag_u->rtv_h = 1000 * 1000;  // ~s1
  gag_u->wnd_h = 1;
  gag_u->sst_h = 10000;
}

/* u3_mesa_encode_lane(): serialize lane to noun
*/
static u3_noun
u3_mesa_encode_lane(sockaddr_in lan_u) {
  // [%if ip=@ port=@]
  c3_h pip_h = ntohl(lan_u.sin_addr.s_addr);
  c3_s por_s = ntohs(lan_u.sin_port);
  return u3nt(c3__if, u3i_half(pip_h), por_s);
}

static u3_peer*
_mesa_get_peer(u3_mesa* sam_u, u3_ship her)
{
  per_map_itr itr_u = vt_get(&sam_u->per_u, u3_ship_to_shap(her));
  if ( vt_is_end(itr_u) ) {
    return NULL;
  }
  return itr_u.data->val;
}

static void
_mesa_put_peer(u3_mesa* sam_u, u3_ship her_u, u3_peer* per_u)
{
  u3_shap him_u = u3_ship_to_shap(her_u);
  per_map_itr itr_u = vt_get(&sam_u->per_u, him_u);

  if ( vt_is_end(itr_u) ) {
    itr_u = vt_insert(&sam_u->per_u, him_u, per_u);

    if ( vt_is_end(itr_u) ) {
      fprintf(stderr, "mesa: cannot allocate memory for peer, dying");
      u3_king_bail();
    }
  } else {
    memcpy(itr_u.data->val, per_u, sizeof(u3_peer));
  }
}

/* _mesa_get_request(): produce pending request state for nam_u
 *
 *   produces a NULL pointer if no pending request exists
*/
static u3_pend_req*
_mesa_get_request(u3_mesa* sam_u, u3_mesa_name* nam_u) {
  u3_str key_u = {nam_u->pat_c, nam_u->pat_s};
  req_map_itr itr_u = vt_get(&sam_u->req_u, key_u);
  if ( vt_is_end(itr_u) ) {
    return NULL;
  }
  return itr_u.data->val;
}

static void
_mesa_del_request_cb(uv_handle_t* han_u) {
  u3_pend_req* req_u = han_u->data;

  if ( req_u->pax_c ) {
    if ( -1 != req_u->fid_i ) {
      close(req_u->fid_i);
    }
    c3_unlink(req_u->pax_c);
    c3_free(req_u->pax_c);
  }

  //  .req_u itself lives in .are_u: free it last
  //
  arena_free(&req_u->bod_u);
  c3_free(req_u->mis_u);
  arena_free(&req_u->are_u);
}

static void
_mesa_del_request(u3_mesa* sam_u, u3_mesa_name* nam_u) {
  u3_str key_u = {nam_u->pat_c, nam_u->pat_s};
  req_map_itr itr_u = vt_get(&sam_u->req_u, key_u);

  if ( vt_is_end(itr_u) ) {
    return;
  }

  u3_pend_req* req_u = itr_u.data->val;
  vt_erase(&sam_u->req_u, key_u);
  if ( (u3_pend_req*)CTAG_WAIT != req_u ) {
    uv_timer_stop(&req_u->tim_u);
    req_u->tim_u.data = req_u;
    uv_close((uv_handle_t*)&req_u->tim_u, _mesa_del_request_cb);
  }
}

/* _mesa_put_request(): save new pending request state for nam_u
*/
static void
_mesa_put_request(u3_mesa* sam_u, u3_mesa_name* nam_u, u3_pend_req* req_u) {
  u3_str key_u = {nam_u->pat_c, nam_u->pat_s};
  req_map_itr itr_u = vt_insert(&sam_u->req_u, key_u, req_u);

  if ( vt_is_end(itr_u) ) {
    fprintf(stderr, "mesa: cannot allocate memory for request, dying");
    u3_king_bail();
  }
}

/* _ames_czar_port(): udp port for galaxy.
  XX copied from io/ames.c
*/
static c3_s
_ames_czar_port(c3_y imp_y)
{
  if ( c3n == u3_Host.ops_u.net ) {
    return 31337 + imp_y;
  }
  else {
    return 13337 + imp_y;
  }
}

static sockaddr_in
_mesa_get_direct_lane(u3_mesa* sam_u, u3_ship her_u)
{
  sockaddr_in adr_u = {0};
  adr_u.sin_family = AF_INET;

  if ( c3__czar == u3_ship_rank(her_u) ) {
    c3_s por_s = _ames_czar_port(her_u[0]);
    adr_u.sin_addr.s_addr = htonl(u3_Host.imp_u[her_u[0]]);
    adr_u.sin_port = htons(por_s);
    return adr_u;
  }

  per_map_itr itr_u = vt_get(&sam_u->per_u, u3_ship_to_shap(her_u));
  if ( vt_is_end(itr_u) ) {
    return adr_u;
  }

  adr_u = itr_u.data->val->dan_u;


  return adr_u;
}

static c3_o
_mesa_lanes_equal(sockaddr_in lan_u, sockaddr_in lon_u)
{
  return __((lan_u.sin_addr.s_addr == lon_u.sin_addr.s_addr) && (lan_u.sin_port == lon_u.sin_port));
}

static sockaddr_in
_mesa_get_czar_lane(u3_mesa* sam_u, c3_y imp_y)
{
  c3_s por_s = _ames_czar_port(imp_y);
  sockaddr_in adr_u = {0};
  adr_u.sin_family = AF_INET;
  adr_u.sin_addr.s_addr = htonl(u3_Host.imp_u[imp_y]);
  adr_u.sin_port = htons(por_s);
  return adr_u;
}

/* _mesa_get_lane(): get lane
*/
static u3_gage*
_mesa_get_gage(u3_mesa* sam_u, u3_ship her_u) {
  gag_map_itr itr_u = vt_get(&sam_u->gag_u, u3_ship_to_shap(her_u));
  if ( vt_is_end(itr_u) ) {
    return NULL;
  }
  return itr_u.data->val;
}

/* _mesa_put_gage(): put gage state in state
 *
*/
static void
_mesa_put_gage(u3_mesa* sam_u, u3_ship her_u, u3_gage* gag_u)
{
  gag_map_itr itr_u = vt_insert(&sam_u->gag_u, u3_ship_to_shap(her_u), gag_u);
  if ( vt_is_end(itr_u) ) {
    fprintf(stderr, "mesa: cannot allocate memory for gage, dying");
    u3_king_bail();
  }
}
// congestion control update
static void _mesa_handle_ack(u3_gage* gag_u, u3_pact_stat* pat_u)
{
  c3_d now_d = _get_now_micros();
  c3_d rtt_d = now_d < pat_u->sen_d ? 0 : now_d - pat_u->sen_d;

  c3_d err_d = _abs_dif(rtt_d, gag_u->rtt_h);

  gag_u->rto_h = _clamp_rto(gag_u->rtt_h + (4*gag_u->rtv_h));

  if ( gag_u->wnd_h < gag_u->sst_h ) {
    gag_u->wnd_h++;
  } else if ( gag_u->wnd_h <= ++gag_u->wnf_h ) {
    gag_u->wnd_h++;
    gag_u->wnf_h = 0;
  }

  if (pat_u->tie_y == 1) {
    gag_u->rtt_h = (rtt_d + (gag_u->rtt_h * 7)) >> 3;
    gag_u->rtv_h = (err_d + (gag_u->rtv_h * 7)) >> 3;
  }
}

static inline c3_d
_mesa_req_get_remaining(u3_pend_req* req_u)
{
  return req_u->tof_d - req_u->hav_d;
}

static c3_d
_safe_sub(c3_d a, c3_d b) {
  return a < b ? 0 : a - b;
}

/*
 * _mesa_req_get_cwnd(): produce packets to send
 *
 * saves next fragment number and preallocated pact into the passed pointers.
 * Will not do so if returning 0
*/
static c3_d
_mesa_req_get_cwnd(u3_pend_req* req_u)
{
  c3_h rem_h = _mesa_req_get_remaining(req_u);
  c3_d ava_d = _safe_sub((c3_d)req_u->gag_u->wnd_h, req_u->out_d);
  return c3_min(rem_h, ava_d);
}

/* _mesa_req_pact_resent(): mark packet as resent
**
*/
static void
_mesa_req_pact_resent(u3_pend_req* req_u, u3_mesa_name* nam_u, c3_d now_d)
{
  req_u->wat_u[nam_u->fra_d].sen_d = now_d;
  if (req_u->wat_u[nam_u->fra_d].tie_y < 255) {
    req_u->wat_u[nam_u->fra_d].tie_y++;
  }
}

/* _mesa_req_pact_sent(): mark packet as sent
**   after 1-RT first packet is handled in _mesa_req_pact_init()
*/
static void
_mesa_req_pact_sent(u3_pend_req* req_u, c3_d fra_d, c3_d now_d)
{
  if( req_u->nex_d == fra_d ) {
    req_u->nex_d++;
    req_u->out_d++;
  }
  // TODO: optional assertions?
  req_u->wat_u[fra_d].sen_d = now_d;
  req_u->wat_u[fra_d].sip_y = 0;
  req_u->wat_u[fra_d].tie_y = 1;
}

/* _ames_alloc(): libuv buffer allocator.
*/
static void
_mesa_alloc(uv_handle_t* had_u, size_t len_i, uv_buf_t* buf)
{
  u3_mesa* sam_u = (u3_mesa*)had_u->data;
  sam_u->are_u.beg = (char*)are_y;
  c3_c* ptr_v = new(&sam_u->are_u, c3_c, 400000);
  buf->base = ptr_v;
  buf->len = 400000;
}

/* u3_mesa_decode_lane(): deserialize noun to lane; 0.0.0.0:0 if invalid
*/
static sockaddr_in
u3_mesa_decode_lane(u3_atom lan) {
  sockaddr_in adr_u = {0};
  c3_d lan_d;

  if ( c3n == u3r_safe_chub(lan, &lan_d) || (lan_d >> 48) != 0 ) {
    u3z(lan);
    return adr_u;
  }

  u3z(lan);
  //  convert incoming localhost to outgoing localhost
  //

  adr_u.sin_addr.s_addr = ( u3_Host.ops_u.net == c3y ) ?
                          htonl((c3_h)lan_d) : htonl(0x7f000001);
  adr_u.sin_port = htons((c3_s)(lan_d >> 32));

  return adr_u;
}

//  END plagariasm zone
//
//
//
//
//
//
static void _mesa_free_seal(u3_seal* sel_u)
{
  c3_free(sel_u->buf_y);
  c3_free(sel_u);
}

static void
_mesa_send_cb(uv_udp_send_t* req_u, c3_i sas_i)
{
  u3_seal* sel_u = (u3_seal*)req_u;
  u3_mesa* sam_u = sel_u->sam_u;

  if ( sas_i ) {
    u3l_log("mesa: send fail_async: %s", uv_strerror(sas_i));
  }
  _mesa_free_seal(sel_u);
}

static void _mesa_send_buf(u3_mesa* sam_u, sockaddr_in add_u, c3_y* buf_y, c3_h len_h)
{

  add_u.sin_addr.s_addr = ( u3_Host.ops_u.net == c3y ) ? add_u.sin_addr.s_addr  : htonl(0x7f000001);
  add_u.sin_family = AF_INET;

  if ( ( u3_Host.ops_u.net == c3y ) && (add_u.sin_addr.s_addr == 0 || add_u.sin_addr.s_addr == 0xffffffff) ) {
    c3_free(buf_y);
    return;
  }

  u3_seal* sel_u = c3_calloc(sizeof(*sel_u));
  sel_u->buf_y = buf_y;
  sel_u->len_h = len_h;
  sel_u->sam_u = sam_u;



#ifdef MESA_DEBUG
  c3_c* sip_c = inet_ntoa(add_u.sin_addr);
  u3l_log("mesa: sending packet to %s:%u", sip_c, ntohs(add_u.sin_port));
#endif

  uv_buf_t buf_u = uv_buf_init((c3_c*)buf_y, len_h);

  c3_i     sas_i = uv_udp_send(&sel_u->snd_u,
                               &u3_Host.wax_u,
                               &buf_u, 1,
                               (const struct sockaddr*)&add_u,
                               _mesa_send_cb);

  if ( sas_i ) {
    u3l_log("ames: send fail_sync: %s", uv_strerror(sas_i));
    _mesa_free_seal(sel_u);
  }
}

static void _mesa_send(u3_mesa_pict* pic_u, sockaddr_in lan_u)
{
  u3_mesa* sam_u = pic_u->sam_u;
  c3_y  *buf_y  = c3_calloc(PACT_SIZE);
  c3_h len_h = mesa_etch_pact_to_buf(buf_y, PACT_SIZE, &pic_u->pac_u);
  _mesa_send_buf(sam_u, lan_u, buf_y, len_h);
}

/* u3_mesa_lane: a lane kept for resends, without a noun: a galaxy is
**               resolved at each send (its address may arrive late).
*/
typedef struct _u3_mesa_lane {
  c3_o                  gal_o;  //  galaxy
  c3_w                  gal_w;  //    its number
  sockaddr_in           sdr_u;  //  otherwise, the address
  struct _u3_mesa_lane* nex_p;
} u3_mesa_lane;

typedef struct _u3_mesa_request_data {
  u3_mesa*      sam_u;
  u3_ship       her_u;
  u3_mesa_name* nam_u;
  c3_y*         buf_y;
  c3_h          len_h;
  u3_mesa_lane* lan_u;  //  lanes, in the resend's arena
} u3_mesa_request_data;

typedef struct _u3_mesa_resend_data {
  arena                are_u;
  uv_timer_t           tim_u;
  u3_mesa_request_data dat_u;
  c3_y                 ret_y;  //  number of remaining retries
  c3_h                 gap_h;  //  milliseconds to the next
} u3_mesa_resend_data;

//  a request that isn't answered is sent again after a second, and then
//  after twice as long each time: nine times, over about four minutes.
//  the peer may be making what was asked for, and a long message takes
//  long to make
//
#define MESA_RESEND_TRIES  9
#define MESA_RESEND_FIRST  1000
#define MESA_RESEND_MOST   64000


static void
_mesa_free_cb(uv_handle_t *han_u)
{
  u3_mesa_resend_data* res_u = han_u->data;
  arena_free(&res_u->are_u);
}

static void
_mesa_free_resend_data(u3_mesa_resend_data* res_u)
{
  uv_timer_stop(&res_u->tim_u);
  res_u->tim_u.data = res_u;
  uv_close((uv_handle_t*)&res_u->tim_u, _mesa_free_cb);
}

static void
_mesa_send_bufs(u3_mesa* sam_u,
                u3_peer* per_u,
                c3_y* buf_y,
                c3_h len_h,
                u3_pit_addr* las_u);

static void
_mesa_send_modal(u3_peer* per_u, uv_buf_t buf_u, u3_pit_addr* las_u)
{
  u3_mesa* sam_u = per_u->sam_u;
  c3_d now_d = _get_now_micros();

  c3_h len_h = buf_u.len;
  c3_y* sen_y = c3_calloc(len_h);
  memcpy(sen_y, buf_u.base, len_h);

  u3_ship gal_u = {0};
  gal_u[0] = per_u->imp_y;
  c3_o our_o = u3_ships_equal(gal_u, sam_u->pir_u->who_d);

  if ( ( c3y == _mesa_is_direct_mode(per_u) ) ||
       // if we are the sponsor of the ship, don't send to ourselves
       (our_o == c3y) )  {
    // u3l_log("mesa: direct");
    _mesa_send_buf(sam_u, per_u->dan_u, sen_y, len_h);
    per_u->dir_u.sen_d = now_d;
  }
  else if ( las_u != NULL ) {
    _mesa_send_bufs(sam_u, per_u, sen_y, len_h, las_u);
  } else {
    #ifdef MESA_DEBUG
      /* c3_c* gal_c = u3_ship_to_string(gal_u); */
      // u3l_log("mesa: sending to %s", gal_c);
      /* c3_free(gal_c); */
    #endif
    //
    sockaddr_in imp_u = _mesa_get_czar_lane(sam_u, per_u->imp_y);
    _mesa_send_buf(sam_u, imp_u, sen_y, len_h);
    per_u->ind_u.sen_d = now_d;

    if ( c3n == _mesa_is_lane_zero(per_u->dan_u) ) {
      c3_y* san_y = c3_calloc(len_h);
      memcpy(san_y, buf_u.base, len_h);
      _mesa_send_buf(sam_u, per_u->dan_u, san_y, len_h);
      per_u->dir_u.sen_d = now_d;
    }
  }
}


/* _mesa_peek_etch(): the request's peek for fragment [fra_d], into
**   [buf_y] (PACT_SIZE bytes): made when it's sent, as sending copies
**   it, and never kept.
*/
static uv_buf_t
_mesa_peek_etch(u3_pend_req* req_u, c3_d fra_d, c3_y* buf_y)
{
  u3_mesa_pact* pac_u = &req_u->pic_u->pac_u;

  pac_u->pek_u.nam_u.fra_d = fra_d;
  return uv_buf_init((c3_c*)buf_y,
                     mesa_etch_pact_to_buf(buf_y, PACT_SIZE, pac_u));
}

static void
_try_resend(u3_pend_req* req_u, c3_d nex_d)
{
  c3_o los_o = c3n;
  c3_d now_d = _get_now_micros();
  u3_mesa_pact *pac_u = &req_u->pic_u->pac_u;
  for ( c3_d i_d = req_u->lef_d; i_d < nex_d; i_d++ ) {
    //  TODO: make fast recovery different from slow
    //  TODO: track skip count but not dupes, since dupes are meaningless
    if ( (c3n == bitset_has(&req_u->was_u, i_d)) &&
        (now_d - req_u->wat_u[i_d].sen_d > req_u->gag_u->rto_h) ) {
      los_o = c3y;
      c3_y     buf_y[PACT_SIZE];
      uv_buf_t buf_u = _mesa_peek_etch(req_u, i_d, buf_y);
      _mesa_send_modal(req_u->per_u, buf_u, NULL);
      _mesa_req_pact_resent(req_u, &pac_u->pek_u.nam_u, now_d);
    }
  }

  if ( c3y == los_o ) {
    req_u->gag_u->sst_h = c3_max(1, req_u->gag_u->wnd_h / 2);
    req_u->gag_u->wnd_h = req_u->gag_u->sst_h;
    req_u->gag_u->rto_h = _clamp_rto(req_u->gag_u->rto_h * 2);
  }
}

static void
_mesa_packet_timeout(uv_timer_t* tim_u);

//  TODO rename to indicate it sets a timer
static void
_update_resend_timer(u3_pend_req *req_u)
{
  // scan in flight packets, find oldest
  c3_w idx_d = req_u->lef_d;
  req_u->tim_u.data = req_u;
  c3_d next_expiry = req_u->gag_u->rto_h;
  uv_timer_start(&req_u->tim_u, _mesa_packet_timeout, next_expiry / 1000, 0);
}

/* _mesa_packet_timeout(): callback for packet timeout
*/
static void
_mesa_packet_timeout(uv_timer_t* tim_u) {
  u3_pend_req* req_u = (u3_pend_req*)tim_u->data;
  _try_resend(req_u, req_u->nex_d);
  _update_resend_timer(req_u);
}

static c3_o
_mesa_burn_misorder_queue(u3_pend_req* req_u, c3_y boq_y, c3_h ack_h)
{
  c3_d num_d;
  c3_d max_d = req_u->tof_d;
  c3_o res_o = c3y;
  for ( num_d = 0; (num_d + ack_h) < max_d; num_d++ ) {
    c3_h siz_h = (1 << (boq_y - 3));  // XX
    c3_y  buf_y[1024];
    c3_y* fra_y = req_u->dat_y + (siz_h * (ack_h + num_d));

    //  from the file, if that's where the message is
    //
    if ( req_u->pax_c ) {
      memset(buf_y, 0, sizeof(buf_y));
      (void)pread(req_u->fid_i, buf_y, sizeof(buf_y),
                  MESA_FILE_HEAD + ((c3_d)siz_h * (ack_h + num_d)));
      fra_y = buf_y;
    }
    //  the last leaf holds the remainder, or a whole leaf when the
    //  message is an exact multiple of the leaf size
    //
    c3_h len_h = 1024;
    if ( ((num_d + ack_h) == (max_d - 1)) && (req_u->tob_d % 1024) ) {
      len_h = req_u->tob_d % 1024;
    }
    lss_pair* pur_u =  &req_u->mis_u[ack_h + num_d];
    lss_pair* par_u = (0 == memcmp(pur_u, &(lss_pair){0}, sizeof(lss_pair))) ? NULL : &req_u->mis_u[ack_h + num_d];
    if ( c3n == bitset_has(&req_u->was_u, (num_d + ack_h)) ) {
      break;
    }
    if ( c3y != lss_verifier_ingest(req_u->los_u, fra_y, len_h, par_u) ) {
      res_o = c3n;
      u3l_log("fail to burn %" PRIu64 " %" PRIu64, num_d + ack_h, req_u->tof_d);
      break;
    }
  }

  // ratchet forward
  num_d++; // account for the in-ordered packet processed in _mesa_req_pact_done
  req_u->lef_d += num_d;
  req_u->hav_d += num_d;

  return res_o;
}

static void
_init_lane_state(u3_lane_state* sat_u);

/* _mesa_req_pact_done(): mark packet as done
*/
static void
_mesa_req_pact_done(u3_pend_req*  req_u,
                    u3_mesa_name* nam_u,
                    u3_mesa_data* dat_u,
                    c3_y          hop_y,
                    sockaddr_in   lan_u)
{
  u3_mesa* sam_u = req_u->per_u->sam_u; //  needed for the MESA_LOG macro

  // received past the end of the message
  if ( mesa_num_leaves(dat_u->tob_d) <= nam_u->fra_d ) {
    u3l_log("strange tob_d %"PRIu64" fra_d %"PRIu64" req_u %"PRIu64,
            dat_u->tob_d, nam_u->fra_d, req_u->hav_d);
    MESA_LOG(sam_u, STRANGE);
    //  XX: is this sufficient to drop whole request
    return;
  }

  //  SECURITY (C2): req_u->dat_y was allocated once, sized by the *first*
  //  page's tob_d assuming boq 13 (1024-byte fragments). Requests are keyed
  //  only on the path, so every later fragment maps to the same req_u while
  //  carrying its own attacker-controlled tob_d/boq_y/fra_d/len_w. Validate
  //  this fragment against the established request before the memcpy, or an
  //  attacker writes len_w bytes at an arbitrary offset (wild heap write).
  //  Done before the duplicate check so an out-of-range fra_d never indexes
  //  the bitset / per-fragment arrays. The boq/fra checks short-circuit so
  //  the final term sees boq 13 (off_d = 1024 * fra_d, fra_d < tof_d).
  //
  if (  (dat_u->tob_d != req_u->tob_d)   //  must match the message we sized for
     || (13 != nam_u->boq_y)             //  buffer assumes boq 13 (1024-byte leaves)
     || (nam_u->fra_d >= req_u->tof_d)   //  fragment index within the message
     || (dat_u->len_h > (req_u->tob_d - ((c3_d)1024 * nam_u->fra_d))) ) //  fits in buffer
  {
    MESA_LOG(sam_u, STRANGE);
    return;
  }

  c3_w siz_w = (1 << (nam_u->boq_y - 3));

  // received duplicate
  if ( c3y == bitset_has(&req_u->was_u, nam_u->fra_d) ) {
    return;
  }

  lss_pair* par_u = NULL;
  lss_pair  pur_u;

  if ( !req_u->pax_c ) {
    memcpy(req_u->dat_y + (siz_w * nam_u->fra_d), dat_u->fra_y, dat_u->len_h);
  }
  else if ( dat_u->len_h != pwrite(req_u->fid_i, dat_u->fra_y, dat_u->len_h,
                                   MESA_FILE_HEAD
                                   + ((c3_d)siz_w * nam_u->fra_d)) )
  {
    u3l_log("mesa: %s: %s", req_u->pax_c, strerror(errno));
    _mesa_del_request(sam_u, nam_u);
    return;
  }

  if ( dat_u->aut_u.typ_e == AUTH_PAIR ) {
    par_u = &pur_u;
    memcpy((*par_u)[0], dat_u->aut_u.has_y[0], sizeof(lss_hash));
    memcpy((*par_u)[1], dat_u->aut_u.has_y[1], sizeof(lss_hash));
  }

  if ( req_u->los_u->counter != nam_u->fra_d ) {
    // insert into misordered queue: its pair is kept until it's
    // verified, and only then (the pairs are zeros, in pages that
    // aren't there until they're written)
    //
    if ( par_u ) {
      memcpy(&req_u->mis_u[nam_u->fra_d], par_u, sizeof(lss_pair));
    }
    req_u->out_d--;
    bitset_put(&req_u->was_u, nam_u->fra_d);

    _mesa_handle_ack(req_u->gag_u, &req_u->wat_u[nam_u->fra_d]);
    return;
  }
  else if ( c3y != lss_verifier_ingest(req_u->los_u, dat_u->fra_y, dat_u->len_h, par_u) ) {
    u3l_log("auth fail frag %"PRIu64, nam_u->fra_d);
    u3l_log("nit_o %u", nam_u->nit_o);
    _mesa_del_request(sam_u, nam_u);
    MESA_LOG(sam_u, AUTH);
    return;
  }
  else if ( c3y != _mesa_burn_misorder_queue(req_u, nam_u->boq_y, req_u->los_u->counter) ) {
    MESA_LOG(sam_u, AUTH)
    _mesa_del_request(sam_u, nam_u);
    return;
  }
  if ( nam_u->fra_d > req_u->ack_d ) {
    req_u->ack_d = nam_u->fra_d;
  }

  req_u->out_d--;
  bitset_put(&req_u->was_u, nam_u->fra_d);

  #ifdef MESA_DEBUG
    // u3l_log("fragment %llu counter %u hav_d %llu nex_d %llu ack_d %llu lef_d %llu old_d %llu", nam_u->fra_d, req_u->los_u->counter, req_u->hav_d, req_u->nex_d, req_u->ack_d, req_u->lef_d, req_u->old_d);
  #endif

  u3_lane_state* sat_u;
  if ( 0 == hop_y && (c3n == _mesa_lanes_equal(lan_u, req_u->per_u->dan_u)) ) {
    req_u->per_u->dan_u = lan_u;
    sat_u = &req_u->per_u->dir_u;
    _init_lane_state(sat_u);
  }
  else {
    sat_u = &req_u->per_u->ind_u;
  }
  sat_u->her_d = _get_now_micros();

  // handle gauge update
  _mesa_handle_ack(req_u->gag_u, &req_u->wat_u[nam_u->fra_d]);

  //  XX FIXME?
  /* _try_resend(req_u, nam_u->fra_d); */
  _update_resend_timer(req_u);
}

static sockaddr_in
_realise_lane(u3_noun lan) {
  sockaddr_in lan_u = {0};
  lan_u.sin_family = AF_INET;

  if ( c3y == u3a_is_cat(lan)  ) {
    // u3_assert( lan < 256 );
    if ( (c3n == u3_Host.ops_u.net) ) {
      lan_u.sin_addr.s_addr = htonl(0x7f000001);
      lan_u.sin_port = htons(_ames_czar_port(lan));
    } else {
      lan_u.sin_addr.s_addr = htonl(u3_Host.imp_u[lan]);
      lan_u.sin_port = htons(_ames_czar_port(lan));
    }
  } else {
    u3_noun tag, pip, por;
    u3x_trel(lan, &tag, &pip, &por);
    if ( tag == c3__if ) {
      lan_u.sin_addr.s_addr = htonl(u3r_half(0, pip));
      u3_assert( c3y == u3a_is_cat(por) && por <= 0xFFFF);
      lan_u.sin_port = htons(por);
    } else {
      u3l_log("mesa: inscrutable lane");
    }

  }
  u3z(lan);
  return lan_u;
}

static void
_mesa_send_bufs(u3_mesa* sam_u,
                u3_peer* per_u, // null for response packets
                c3_y* buf_y,
                c3_h len_h,
                u3_pit_addr* las_u)
{

  u3_pit_addr* t = las_u;
  while ( NULL != t ) {
    sockaddr_in lan_u = t->sdr_u;

    if ( !lan_u.sin_port ) {
      u3l_log("mesa: failed to realise lane");
    } else {
      c3_y* sen_y = c3_calloc(len_h);
      memcpy(sen_y, buf_y, len_h);
      _mesa_send_buf(sam_u, lan_u, sen_y, len_h);
      if ( per_u && (c3y == _mesa_lanes_equal(lan_u, per_u->dan_u)) ) {
        per_u->dir_u.sen_d = _get_now_micros();
      }
    }
    t = t->nex_p;
  }
}

static u3_pit_entry*
_mesa_get_pit(u3_mesa* sam_u, u3_mesa_name* nam_u)
{
  pit_map_itr itr_u = vt_get(&sam_u->pit_u, nam_u->str_u);
  if ( vt_is_end(itr_u) ) {
    return NULL;
  }
  return itr_u.data->val;
}

static void
_mesa_del_pit(u3_mesa* sam_u, u3_mesa_name* nam_u)
{
  vt_erase(&sam_u->pit_u, nam_u->str_u);
}

static void
_mesa_add_lane_to_pit(u3_mesa* sam_u, u3_mesa_name* nam_u, sockaddr_in lan_u)
{
  pit_map_itr itr_u = vt_get(&sam_u->pit_u, nam_u->str_u);

  c3_d now_d = _get_now_micros();

  if ( vt_is_end(itr_u) ) {
    arena are_u = arena_create(16384);
    u3_pit_entry* ent_u = new(&are_u, u3_pit_entry, 1);
    ent_u->are_u = are_u;
    ent_u->tim_d = now_d;
    u3_pit_addr* adr_u = new(&ent_u->are_u, u3_pit_addr, 1);
    adr_u->nex_p = 0;
    adr_u->sdr_u = lan_u;
    ent_u->adr_u = adr_u;

    c3_c* str_c = new(&ent_u->are_u, c3_c, nam_u->str_u.len_h);
    memcpy(str_c, nam_u->str_u.str_c, nam_u->str_u.len_h);
    u3_str str_u = {str_c, nam_u->str_u.len_h};

    itr_u = vt_insert(&sam_u->pit_u, str_u, ent_u);

    if ( vt_is_end(itr_u) ) {
      fprintf(stderr, "mesa: cannot allocate memory for pit, dying");
      u3_king_bail();
    }

  }
  else {
    u3_pit_entry* ent_u = itr_u.data->val;
    ent_u->tim_d = now_d;
    u3_pit_addr* old_u = ent_u->adr_u;
    while (old_u) {
      if ( c3y == _mesa_lanes_equal(lan_u, old_u->sdr_u) ) {
        return;
      }
      old_u = old_u->nex_p;
    }

    u3_pit_addr* adr_u = new(&ent_u->are_u, u3_pit_addr, 1);
    adr_u->sdr_u = lan_u;
    u3_pit_addr* tmp_u = ent_u->adr_u;
    adr_u->nex_p = tmp_u;
    ent_u->adr_u = adr_u;
  }
  return;
}

static u3_pit_addr*
_mesa_lanes_to_addrs(u3_noun las, arena* are_u) {
  u3_pit_addr* adr_u = NULL;
  u3_noun lan, t = las;
  while ( t != u3_nul ) {
    u3x_cell(t, &lan, &t);
    u3_pit_addr* new_u = new(are_u, u3_pit_addr, 1);
    new_u->sdr_u = _realise_lane(u3k(lan));
    new_u->nex_p = adr_u;
    adr_u = new_u;
  }
  return adr_u;
}

/* _mesa_lanes_keep(): keep lanes for resends, in reverse order, as
**                     _mesa_lanes_to_addrs() lists them.
*/
static u3_mesa_lane*
_mesa_lanes_keep(u3_noun las, arena* are_u) {
  u3_mesa_lane* lan_u = NULL;
  u3_noun lan, t = las;
  while ( t != u3_nul ) {
    u3x_cell(t, &lan, &t);
    u3_mesa_lane* new_u = new(are_u, u3_mesa_lane, 1);
    if ( c3y == u3a_is_cat(lan) ) {
      new_u->gal_o = c3y;
      new_u->gal_w = lan;
    }
    else {
      new_u->gal_o = c3n;
      new_u->sdr_u = _realise_lane(u3k(lan));
    }
    new_u->nex_p = lan_u;
    lan_u = new_u;
  }
  return lan_u;
}

/* _mesa_lanes_addrs(): addresses of kept lanes, in their order.
*/
static u3_pit_addr*
_mesa_lanes_addrs(u3_mesa_lane* lan_u, arena* are_u) {
  u3_pit_addr*  adr_u = NULL;
  u3_pit_addr** end_u = &adr_u;
  for ( ; lan_u; lan_u = lan_u->nex_p ) {
    u3_pit_addr* new_u = new(are_u, u3_pit_addr, 1);
    new_u->sdr_u = ( c3y == lan_u->gal_o )
                 ? _realise_lane(lan_u->gal_w)
                 : lan_u->sdr_u;
    new_u->nex_p = NULL;
    *end_u = new_u;
    end_u  = &new_u->nex_p;
  }
  return adr_u;
}

static void
_mesa_resend_timer_cb(uv_timer_t* tim_u)
{
  u3_mesa_resend_data* res_u = tim_u->data;
  u3_mesa_request_data* dat_u = &res_u->dat_u;
  res_u->ret_y--;

  u3_pend_req* pit_u = _mesa_get_request(dat_u->sam_u, dat_u->nam_u);
  if ( (u3_pend_req*)CTAG_WAIT != pit_u ) {
    #ifdef MESA_DEBUG
      // u3l_log("mesa: resend PIT entry gone %u", res_u->ret_y);
    #endif
    _mesa_free_resend_data(res_u);
    return;
  }
  else {
    #ifdef MESA_DEBUG
      u3l_log("mesa: resend %u", res_u->ret_y);
    #endif
  }

  arena scratch = res_u->are_u;
  u3_pit_addr* las_u = _mesa_lanes_addrs(dat_u->lan_u, &scratch);

  _mesa_send_bufs(dat_u->sam_u, NULL, dat_u->buf_y, dat_u->len_h, las_u);

  if ( res_u->ret_y ) {
    res_u->gap_h = c3_min(2 * res_u->gap_h, MESA_RESEND_MOST);
    uv_timer_start(&res_u->tim_u, _mesa_resend_timer_cb, res_u->gap_h, 0);
  }
  else {
    _mesa_del_request(res_u->dat_u.sam_u, res_u->dat_u.nam_u);
    _mesa_free_resend_data(res_u);
  }
}

static void
_mesa_hear(u3_mesa* sam_u,
           const struct sockaddr* adr_u,
           c3_h     len_h,
           c3_y*    hun_y);

static void
_mesa_ef_send(u3_mesa* sam_u, u3_noun las, u3_noun pac)
{
  c3_w len_w = u3r_met(3, pac);
  u3_assert( UINT32_MAX >= len_w );
  arena are_u = arena_create(len_w + 16384);
  c3_y* buf_y = new(&are_u, c3_y, len_w);
  u3r_bytes(0, len_w, buf_y, pac);

  u3_mesa_pact pac_u;
  memset(&pac_u, 0x11, sizeof(pac_u));
  c3_c* err_c = mesa_sift_pact_from_buf(&pac_u, buf_y, len_w);
  if ( err_c ) {
    u3l_log("mesa: ef_send: sift failed: %" PRIc3_w " %s", len_w, err_c);
    u3z(pac);
    u3z(las);
    arena_free(&are_u);
    return;
  }

  u3_pend_req* old_u = _mesa_get_request(sam_u, &pac_u.pek_u.nam_u);

  if (old_u) {
    u3z(pac);
    u3z(las);
    arena_free(&are_u);
    return;
  }

  if ( PACT_PAGE == pac_u.hed_u.typ_y ) {
    u3_pit_entry* pin_u = _mesa_get_pit(sam_u, &pac_u.pek_u.nam_u);

    if ( NULL == pin_u ) {
        arena_free(&are_u);
        u3z(pac);
        u3z(las);
      return;
    }

    _mesa_send_bufs(sam_u, NULL, buf_y, len_w, pin_u->adr_u);
    _mesa_del_pit(sam_u, &pac_u.pek_u.nam_u);
    arena_free(&are_u);
  }
  else {
    u3_mesa_resend_data* res_u = new(&are_u, u3_mesa_resend_data, 1);
    res_u->are_u = are_u;
    u3_mesa_name* nam_u = _mesa_copy_name_alloc(&pac_u.pek_u.nam_u, &res_u->are_u);
    u3_mesa_request_data* dat_u = &res_u->dat_u;
    {
      dat_u->sam_u = sam_u;
      u3_ship_copy(dat_u->her_u, nam_u->her_u);
      dat_u->nam_u = nam_u;
      dat_u->lan_u = _mesa_lanes_keep(las, &res_u->are_u);
      dat_u->buf_y = buf_y;
      dat_u->len_h = len_w;
    }
    {
      res_u->ret_y = MESA_RESEND_TRIES;
      res_u->gap_h = MESA_RESEND_FIRST;
      uv_timer_init(u3L, &res_u->tim_u);
    }
    _mesa_put_request(sam_u, nam_u, (u3_pend_req*)CTAG_WAIT);
    res_u->tim_u.data = res_u;

    u3_pit_addr* las_u = _mesa_lanes_to_addrs(las, &res_u->are_u);
    _mesa_send_bufs(sam_u, NULL, buf_y, len_w, las_u);
    uv_timer_start(&res_u->tim_u, _mesa_resend_timer_cb, res_u->gap_h, 0);
  }

  u3z(pac);
  u3z(las);
}

c3_o
_ames_kick_newt(void* sam_u, u3_noun tag, u3_noun dat);

u3_atom
u3_ames_encode_lane(u3_lane lan);

static void _meet_peer(u3_mesa* sam_u, u3_peer* per_u, u3_ship her_u);
static void _init_peer(u3_mesa* sam_u, u3_peer* per_u);

static c3_o _mesa_kick(u3_mesa* sam_u, u3_noun tag, u3_noun dat)
{
  c3_o ret_o;
  switch ( tag ) {
    default: {
      ret_o = c3n;
     } break;
    case c3__push: {
      u3_noun las, pac;
      if ( c3n == u3r_cell(dat, &las, &pac) ) {
        ret_o = c3n;
      } else {
        _mesa_ef_send(sam_u, u3k(las), u3k(pac));
        ret_o = c3y;
      }
    } break;
    case c3__send:
    case c3__turf:
    case c3__saxo: {
      #ifdef MESA_DEBUG
        c3_c* tag_c = u3r_string(tag);
        c3_free(tag_c);
      #endif
      ret_o = _ames_kick_newt(u3_Host.sam_u, u3k(tag), u3k(dat));
    } break;
    case c3__nail: {
      u3_ship who_u;
      u3_ship_of_noun(who_u, u3h(dat));
      u3_peer* per_u = _mesa_get_peer(sam_u, who_u);

      if ( NULL == per_u ) {
        per_u = new(&sam_u->par_u, u3_peer, 1);
        _init_peer(sam_u, per_u);
      }

      // XX the format of the lane %nail gives is (list (each @p address))
      //
      u3_noun las = u3t(dat);

      if ( las == u3_nul ) {
        per_u->dan_u = (sockaddr_in){0};
      }
      else {
        u3_noun lan = u3h(las);
        // we either have a direct route, and a galaxy, or just one lane
        if ( c3n == u3h(lan) ) {
          sockaddr_in lan_u = u3_mesa_decode_lane(u3k(u3t(lan)));
          per_u->dan_u = lan_u;
        } else {
          // delete direct lane if galaxy
          per_u->dan_u = (sockaddr_in){0};
        }
      }

      _meet_peer(sam_u, per_u, who_u);

      ret_o = _ames_kick_newt(u3_Host.sam_u, u3k(tag), u3k(dat));
    } break;
  }

  // technically losing tag is unnecessary as it always should
  // be a direct atom, but better to be strict
  u3z(dat); u3z(tag);
  return ret_o;
}

static c3_o _mesa_io_kick(u3_auto* car_u, u3_noun wir, u3_noun cad)
{
  u3_mesa* sam_u = (u3_mesa*)car_u;

  u3_noun tag, dat, i_wir;
  c3_o ret_o;
  if (  (c3n == u3r_cell(wir, &i_wir, 0))
     || (c3__ames != i_wir)
     || (c3n == u3r_cell(cad, &tag, &dat)) )
  {
    ret_o = c3n;
  }
  else {
    ret_o = _mesa_kick(sam_u, u3k(tag), u3k(dat));
  }

  u3z(wir); u3z(cad);
  return ret_o;
}

static u3_noun
_mesa_io_info(u3_auto* car_u)
{

  return u3_nul;
}

static void
_mesa_io_slog(u3_auto* car_u) {
  u3l_log("mesa is online");
}

static void
_mesa_exit_cb(uv_handle_t* han_u) {
  u3_mesa* sam_u = (u3_mesa*)han_u->data;
  arena_free(&sam_u->par_u);
}

static void
_mesa_io_exit(u3_auto* car_u)
{
  u3_mesa* sam_u = (u3_mesa*)car_u;
  uv_timer_stop(&sam_u->tim_u);
  sam_u->tim_u.data = sam_u;
  uv_udp_recv_stop(&u3_Host.wax_u);
  uv_close((uv_handle_t*)&sam_u->tim_u, _mesa_exit_cb);
  uv_close((uv_handle_t*)&u3_Host.wax_u, 0);
}

static void
_init_lane_state(u3_lane_state* sat_u)
{
  sat_u->sen_d = 0;
  sat_u->her_d = 0;
  sat_u->rtt_h = 1000000;
  sat_u->rtv_h = 1000000;
}

static void
_init_peer(u3_mesa* sam_u, u3_peer* per_u)
{
  per_u->sam_u = sam_u;
  per_u->ful_o = c3n;
  per_u->dan_u = (sockaddr_in){0};
  _init_lane_state(&per_u->dir_u);
  per_u->imp_y = 0;
  _init_lane_state(&per_u->ind_u);
}

static u3_noun
_name_to_jumbo_scry(u3_mesa_name* nam_u, c3_o bar_o)
{
  u3_noun rif = _dire_etch_ud(nam_u->rif_h);
  u3_noun boq = _dire_etch_ud(MESA_JUMBO_BOQ);
  u3_noun fag = _dire_etch_ud(0); // XX 1
  u3_noun pax = _mesa_encode_path(nam_u->pat_s, (c3_y*)nam_u->pat_c);

  //  XX only boq_y of MAX JUMBO allowed
  u3_noun wer = u3nt(c3__data, fag, pax);
  //  %bare: the frame without the tree of its hashes, which we make
  //
  u3_noun ser = _(bar_o) ? c3_s4('b','a','r','e') : c3__etch;
  u3_noun res = u3nc(c3__mess, u3nq(rif, c3__pact, boq, u3nc(ser, wer)));

  return res;
}


static c3_h
_name_to_jumbo_str(u3_mesa_name* nam_u, c3_y* buf_y)
{
  u3_mesa_name tmp_u = *nam_u;
  tmp_u.boq_y = MESA_JUMBO_BOQ;
  tmp_u.fra_d = 0;
  tmp_u.nit_o = c3n;

  u3_etcher ech_u;
  etcher_init(&ech_u, buf_y, PACT_SIZE);
  _mesa_etch_name(&ech_u, &tmp_u);
  return ech_u.len_h;
}

static u3_mesa_line*
_mesa_get_jumbo_cache(u3_mesa* sam_u, u3_mesa_name* nam_u)
{
  c3_y buf_y[PACT_SIZE];
  c3_h len_h = _name_to_jumbo_str(nam_u, buf_y);
  u3_str str_u = {(c3_c*)buf_y, len_h};

  jum_map_itr itr_u = vt_get(&sam_u->jum_u, str_u);
  if ( vt_is_end(itr_u) ) {
    return NULL;
  }
  return itr_u.data->val;
}

static void
_mesa_put_jumbo_cache(u3_mesa* sam_u, u3_mesa_name* nam_u, u3_mesa_line* lin_u)
{
  c3_y* buf_y = c3_malloc(PACT_SIZE);

  c3_h len_h = _name_to_jumbo_str(nam_u, buf_y);
  u3_str str_u = {(c3_c*)buf_y, len_h};

  // CTAG_BLOCK, CTAG_WAIT
  if ( lin_u > (u3_mesa_line*)2 ) {
    if (sam_u->jum_d > JUMBO_CACHE_MAX_SIZE) {
      vt_cleanup(&sam_u->jum_u);
      sam_u->jum_d = 0;
    }

    //  what the cache holds in memory: a frame's data stays in its atom
    //
    sam_u->jum_d += lin_u->len_d;
  }

  jum_map_itr itr_u = vt_insert(&sam_u->jum_u, str_u, lin_u);

  if ( vt_is_end(itr_u) ) {
    fprintf(stderr, "mesa: cannot allocate memory for jumbo cache, dying");
    u3_king_bail();
  }
}

static void
_mesa_send_pact_single(u3_mesa*      sam_u,
                       sockaddr_in   adr_u,
                       u3_mesa_pact* pac_u)
{
  c3_y* buf_y = c3_calloc(PACT_SIZE);
  c3_h len_h = mesa_etch_pact_to_buf(buf_y, PACT_SIZE, pac_u);
  _mesa_send_buf(sam_u, adr_u, buf_y, len_h);
}

static void
_mesa_send_pact(u3_mesa*      sam_u,
                u3_pit_addr*  las_u,
                u3_peer*      per_u, // null for response packets
                u3_mesa_pact* pac_u)
{
  c3_y* buf_y = c3_calloc(PACT_SIZE);
  c3_h len_h = mesa_etch_pact_to_buf(buf_y, PACT_SIZE, pac_u);
  _mesa_send_bufs(sam_u, per_u, buf_y, len_h, las_u);
}

static void
_mesa_send_leaf(u3_mesa*      sam_u,
                u3_mesa_line* lin_u,
                u3_mesa_pact* pac_u, // scratchpad
                c3_d          fra_d,
                sockaddr_in   adr_u
                )
{
  u3_mesa_name* nam_u = &pac_u->pag_u.nam_u;
  u3_mesa_data* dat_u = &pac_u->pag_u.dat_u;

  nam_u->fra_d = fra_d;
  c3_d i_d = fra_d - (lin_u->nam_u.fra_d * MESA_JUMBO_FRAGS);
  c3_d cur_d = i_d * 1024;
  c3_y fra_y[1024];

  dat_u->len_h = c3_min(lin_u->dat_d - cur_d, 1024);
  dat_u->fra_y = fra_y;
  _mesa_line_read(lin_u, cur_d, dat_u->len_h, fra_y);

  lss_pair  pur_u = {0};
  lss_pair* pair  = &pur_u;

  if ( lin_u->haz_y ) {
    pair = ((lss_pair*)lin_u->haz_y) + i_d;
  }
  else if ( lin_u->haz_c ) {
    (void)pread(lin_u->haz_i, pur_u, sizeof(pur_u), (off_t)(i_d * sizeof(pur_u)));
  }

  if ( 0 == nam_u->fra_d ) {  // XX
    _mesa_copy_auth_data(&dat_u->aut_u, &lin_u->aut_u);
  } else if ( 0 == memcmp(pair, &(lss_pair){0}, sizeof(lss_pair)) ) {
    dat_u->aut_u.typ_e = AUTH_NONE;
  } else {
    dat_u->aut_u.typ_e = AUTH_PAIR;
    memcpy(dat_u->aut_u.has_y, pair, sizeof(lss_pair));
  }
#ifdef MESA_DEBUG
  // u3l_log(" sending leaf packet, fra_d: %"PRIu64, nam_u->fra_d);
#endif
  _mesa_send_pact_single(sam_u, adr_u, pac_u);
}

static void
_mesa_send_piece(u3_mesa* sam_u, u3_mesa_line* lin_u, u3_mesa_name* nam_u, c3_d fra_d, sockaddr_in adr_u) {
  u3_mesa_pact pac_u = {0};
  u3_mesa_head* hed_u = &pac_u.hed_u;
  {
    hed_u->nex_y = HOP_NONE;
    hed_u->pro_y = 1;
    hed_u->typ_y = PACT_PAGE;
    hed_u->hop_y = 0;
    //  mug_h varies by fragment
  }
  pac_u.pag_u.nam_u = *nam_u;

  u3_mesa_data* dat_u = &pac_u.pag_u.dat_u;
  {
    dat_u->tob_d = lin_u->tob_d;
    dat_u->aut_u = lin_u->aut_u;
    //  aut_u, len_w, and fra_y vary by fragment
  }

  c3_d mev_d = mesa_num_leaves(dat_u->tob_d);
  c3_h pro_h = lss_proof_size(mev_d);
  if ( 0 == nam_u->fra_d && c3y == nam_u->nit_o ) {
    if ( pro_h > 1 ) {
      dat_u->len_h = pro_h * sizeof(lss_hash);
      c3_y* pro_y = c3_malloc(dat_u->len_h);
      memcpy(pro_y, lin_u->tip_y, dat_u->len_h);
      dat_u->fra_y = pro_y;
      _mesa_send_pact_single(sam_u, adr_u, &pac_u);
      c3_free(pro_y);
    }

    //  single-fragment message; just send the one data fragment
    else if ( 0 == fra_d ) {
      _mesa_send_leaf(sam_u, lin_u, &pac_u, 0, adr_u);
    }
    else {
      u3l_log("mesa: weird fragment number %"PRIu64, fra_d);
    }

  } else {
    _mesa_send_leaf(sam_u, lin_u, &pac_u, fra_d, adr_u);
  }
}

/* _mesa_line_ready(): a line is whole: cache it under [nam_u], and
**   send its first fragment to whoever asked.
*/
static void
_mesa_line_ready(u3_mesa* sam_u, u3_mesa_name* nam_u, u3_mesa_line* lin_u)
{
  _mesa_put_jumbo_cache(sam_u, nam_u, lin_u);

  u3_pit_entry* ent_u = _mesa_get_pit(sam_u, nam_u);
  if ( NULL != ent_u ) {
    u3_pit_addr* adr_u = ent_u->adr_u;
    while (adr_u) {
      _mesa_send_piece(sam_u, lin_u, nam_u, 0, adr_u->sdr_u);
      adr_u = adr_u->nex_p;
    }
    _mesa_del_pit(sam_u, nam_u);
  }
}

/*  the tree of a frame's hashes, made here from its bytes (the kernel
**  sent the frame alone): on a thread of the pool, since every byte is
**  read. the proof is short; the pairs, one for each kilobyte, go to a
**  file through a window that follows the leaves, and are read from
**  it as fragments are sent.
*/
#define MESA_TREE_WIND  (1U << 15)        //  pairs in the window
#define MESA_TREE_READ  (1U << 20)        //  bytes read at once

typedef struct _u3_mesa_tree {
  uv_work_t     wok_u;
  u3_mesa*      sam_u;
  u3_mesa_name  nam_u;                    //  as asked for
  u3_mesa_line* lin_u;
  arena         are_u;
  struct {
    c3_i fid_i;                           //  or -1: zeros
    c3_d off_d;
    c3_d len_d;
  }             par_u[u3f_span_max + 2];  //  the frame's data
  c3_w          num_w;
  c3_d          lev_d;                    //  leaves
  lss_builder*  bil_u;
  lss_pair*     win_u;                    //  pairs from [bas_d]
  c3_d          bas_d;
  c3_o          ret_o;
} u3_mesa_tree;

/* _mesa_tree_write(): all of [len_d] bytes to the pairs' file.
*/
static void
_mesa_tree_write(u3_mesa_tree* tre_u, const void* byt_v, c3_d len_d, c3_d off_d)
{
  const c3_y* byt_y = byt_v;

  while ( len_d ) {
    ssize_t ret_i = pwrite(tre_u->lin_u->haz_i, byt_y, len_d, (off_t)off_d);

    if ( ret_i > 0 ) {
      byt_y += ret_i;
      off_d += ret_i;
      len_d -= ret_i;
    }
    else if ( EINTR != errno ) {
      tre_u->ret_o = c3n;
      return;
    }
  }
}

/* _mesa_tree_put(): the pair of leaf [i_h]. most come a little behind
**   the leaf being read, and in the window; the few of the tree's
**   upper nodes come far behind, and are written where they go.
*/
static void
_mesa_tree_put(void* ptr_v, c3_h i_h, lss_hash l, lss_hash r)
{
  u3_mesa_tree* tre_u = ptr_v;
  lss_pair      pur_u;

  if ( i_h < tre_u->bas_d ) {
    memcpy(pur_u[0], l, sizeof(lss_hash));
    memcpy(pur_u[1], r, sizeof(lss_hash));
    _mesa_tree_write(tre_u, pur_u, sizeof(pur_u), (c3_d)i_h * sizeof(pur_u));
    return;
  }

  while ( i_h >= (tre_u->bas_d + MESA_TREE_WIND) ) {
    c3_w haf_w = MESA_TREE_WIND / 2;

    _mesa_tree_write(tre_u, tre_u->win_u, haf_w * sizeof(lss_pair),
                     tre_u->bas_d * sizeof(lss_pair));
    memmove(tre_u->win_u, tre_u->win_u + haf_w, haf_w * sizeof(lss_pair));
    memset(tre_u->win_u + haf_w, 0, haf_w * sizeof(lss_pair));
    tre_u->bas_d += haf_w;
  }

  memcpy(tre_u->win_u[i_h - tre_u->bas_d][0], l, sizeof(lss_hash));
  memcpy(tre_u->win_u[i_h - tre_u->bas_d][1], r, sizeof(lss_hash));
}

/* _mesa_tree_work(): read the frame's data, and make its tree.
*/
static void
_mesa_tree_work(uv_work_t* wok_u)
{
  u3_mesa_tree* tre_u = wok_u->data;
  c3_y*         buf_y = c3_malloc(MESA_TREE_READ + 1024);
  c3_w          hav_w = 0;                //  bytes of a leaf not yet whole
  c3_w          i_w;

  for ( i_w = 0; (i_w < tre_u->num_w) && _(tre_u->ret_o); i_w++ ) {
    c3_d off_d = tre_u->par_u[i_w].off_d;
    c3_d len_d = tre_u->par_u[i_w].len_d;

    while ( len_d && _(tre_u->ret_o) ) {
      c3_w now_w = (c3_w)c3_min(len_d, (c3_d)MESA_TREE_READ);
      c3_w don_w = 0;

      if ( -1 == tre_u->par_u[i_w].fid_i ) {
        memset(buf_y + hav_w, 0, now_w);
      }
      else {
        c3_w red_w = 0;

        while ( red_w < now_w ) {
          ssize_t ret_i = pread(tre_u->par_u[i_w].fid_i, buf_y + hav_w + red_w,
                                now_w - red_w, (off_t)(off_d + red_w));

          if ( ret_i > 0 ) {
            red_w += ret_i;
          }
          else if ( (0 == ret_i) || (EINTR != errno) ) {
            tre_u->ret_o = c3n;
            break;
          }
        }
      }

      off_d += now_w;
      len_d -= now_w;
      hav_w += now_w;

      while ( (hav_w - don_w) >= 1024 ) {
        lss_builder_ingest(tre_u->bil_u, buf_y + don_w, 1024);
        don_w += 1024;
      }

      hav_w -= don_w;
      memmove(buf_y, buf_y + don_w, hav_w);
    }
  }

  if ( hav_w && _(tre_u->ret_o) ) {
    lss_builder_ingest(tre_u->bil_u, buf_y, hav_w);
  }

  if ( _(tre_u->ret_o) ) {
    c3_d end_d = c3_min(tre_u->lev_d - tre_u->bas_d, (c3_d)MESA_TREE_WIND);

    (void)lss_builder_finalize(tre_u->bil_u);
    _mesa_tree_write(tre_u, tre_u->win_u, end_d * sizeof(lss_pair),
                     tre_u->bas_d * sizeof(lss_pair));
  }

  c3_free(buf_y);
}

/* _mesa_tree_done(): the tree is made, or can't be.
*/
static void
_mesa_tree_done(uv_work_t* wok_u, c3_i sas_i)
{
  u3_mesa_tree* tre_u = wok_u->data;
  u3_mesa*      sam_u = tre_u->sam_u;
  u3_mesa_line* lin_u = tre_u->lin_u;
  c3_w          i_w;

  for ( i_w = 0; i_w < tre_u->num_w; i_w++ ) {
    if ( -1 != tre_u->par_u[i_w].fid_i ) {
      close(tre_u->par_u[i_w].fid_i);
    }
  }

  if ( sas_i || !_(tre_u->ret_o) ) {
    u3l_log("mesa: jumbo frame: its hashes can't be made");
    u3_free_line(lin_u);
    _mesa_put_jumbo_cache(sam_u, &tre_u->nam_u, (u3_mesa_line*)CTAG_BLOCK);
  }
  else {
    memcpy(lin_u->tip_y, tre_u->bil_u->proof,
           lss_proof_size(tre_u->lev_d) * sizeof(lss_hash));
    _mesa_line_ready(sam_u, &tre_u->nam_u, lin_u);
  }

  lss_builder_free(tre_u->bil_u);
  c3_free(tre_u->win_u);
  arena_free(&tre_u->are_u);
}

static void
_mesa_jumbo_peek(u3_mesa* sam_u, u3_mesa_name* nam_u, c3_o bar_o);

static void
_mesa_page_scry_jumbo_cb(void* vod_p, u3_noun res)
{
  u3_scry_handle* han_u = (u3_scry_handle*)vod_p;
  u3_mesa_cb_data* dat_u = (u3_mesa_cb_data*)han_u->vod_p;
  u3_mesa* sam_u = dat_u->sam_u;
  u3_mesa_name* nam_u = &dat_u->nam_u;

  u3_weak pag = u3r_at(7, res);

  if ( u3_none == pag ) {
    //  no frame alone: a kernel that doesn't know to send one, or a
    //  message longer than a frame. ask as ever
    //
    if ( c3y == dat_u->bar_o ) {
      _mesa_jumbo_peek(sam_u, nam_u, c3n);
      u3z(res);
      arena_free(&han_u->are_u);
      return;
    }

    // TODO: mark as dead
    u3_mesa_line* lin_u = _mesa_get_jumbo_cache(sam_u, nam_u);
    u3z(res);
    if ( NULL == lin_u ) {
      arena_free(&han_u->are_u);
      return;
    }
    lin_u = (u3_mesa_line*)CTAG_BLOCK;
    _mesa_put_jumbo_cache(sam_u, nam_u, lin_u);
    arena_free(&han_u->are_u);
    return;
  }

  //  the frame alone, or with the pairs of its fragments and its proof
  //
  u3_noun pac, pas = u3_none, pof = u3_none;
  c3_t    bar_t = (c3y == u3a_is_atom(pag));

  if ( bar_t ) {
    pac = pag;
  }
  else {
    //  this kernel answers only as ever: don't ask it twice each time
    //
    if ( c3y == dat_u->bar_o ) {
      u3l_log("mesa: jumbo frame misshapen");
      u3z(res);
      arena_free(&han_u->are_u);
      return;
    }
    sam_u->bar_o = c3n;
  }

  if (  (!bar_t && (c3n == u3r_trel(pag, &pac, &pas, &pof)))
     || (c3n == u3a_is_pug(pac)) )
  {
    u3l_log("mesa: jumbo frame misshapen");
    u3z(res);
    arena_free(&han_u->are_u);
    return;
  }

  u3_mesa_line* lin_u;
  {
    //  the frame's head is read; its data, a whole message, stays in
    //  the atom
    //
    c3_y  hed_y[8192];
    c3_d  jum_d = u3r_met_d(3, pac);
    c3_h  hed_h = (c3_h)c3_min(jum_d, (c3_d)sizeof(hed_y));
    c3_d  dat_d, off_d;

    u3r_bytes(0, hed_h, hed_y, pac);

    u3_mesa_pact jum_u;
    c3_c* err_c = mesa_sift_jumbo(&jum_u, hed_y, hed_h, &dat_d, &off_d);

    //  the atom ends where its data does, less any zeros there
    //
    if ( !err_c && (jum_d > (off_d + dat_d)) ) {
      err_c = "trailing bytes";
    }
    if ( err_c ) {
      u3l_log("mesa: jumbo frame parse failure: %s", err_c);
      arena_free(&han_u->are_u);
      u3z(res);
      return;
    }
    u3_mesa_data* dat_u = &jum_u.pag_u.dat_u;

    c3_d mev_d = mesa_num_leaves(dat_u->tob_d); // leaves in message
    c3_d tip_d = // bytes in Merkle spine
      (mev_d > 1 && jum_u.pag_u.nam_u.fra_d == 0)?
      (c3_d)lss_proof_size(mev_d) * sizeof(lss_hash):
      0;
    c3_d lev_d = mesa_num_leaves(dat_d); // number of leaves in this frame
    //  the pairs are held, unless we make them for a frame in files
    //
    c3_t fil_t = bar_t && (lev_d > 1) && u3r_is_far(pac);
    c3_d haz_d = fil_t ? 0 : lev_d * sizeof(lss_pair); // bytes in hash pairs
    c3_d len_d = tip_d + haz_d;

    //  a frame alone is a whole message
    //
    if ( bar_t && ((lev_d != mev_d) || (lev_d > c3_h_max)) ) {
      u3l_log("mesa: jumbo frame: not a whole message");
      arena_free(&han_u->are_u);
      u3z(res);
      return;
    }

    arena are_u = arena_create(sizeof(u3_mesa_line) + len_d + 2048);

    if ( !are_u.dat ) {
      u3l_log("mesa: jumbo frame: no memory for %" PRIu64 " leaves", lev_d);
      arena_free(&han_u->are_u);
      u3z(res);
      return;
    }

    lin_u = new(&are_u, u3_mesa_line, 1);
    lin_u->are_u = are_u;
    _mesa_copy_name(&lin_u->nam_u, &jum_u.pek_u.nam_u, &lin_u->are_u);
    lin_u->aut_u = dat_u->aut_u;
    lin_u->tob_d = dat_u->tob_d;
    lin_u->dat_d = dat_d;
    lin_u->pac   = u3k(pac);
    u3f_hand_init(&lin_u->han_u);
    lin_u->off_d = off_d;
    lin_u->len_d = len_d;
    lin_u->tip_y = new(&lin_u->are_u, c3_y, len_d ? len_d : 1);
    lin_u->haz_y = fil_t ? 0 : lin_u->tip_y + tip_d;
    lin_u->haz_i = -1;
    lin_u->haz_c = 0;

    memset(lin_u->tip_y, 0, len_d);

    if ( !bar_t ) {
      c3_y* haz_y = lin_u->haz_y;
      c3_y* end_y = haz_y + haz_d;

      while ( (pas != u3_nul) && (haz_y < end_y) ) {
        u3r_bytes(0, 64, haz_y, u3h(pas));
        haz_y += 64;
        pas = u3t(pas);
      }

      u3r_bytes(0, (c3_w)tip_d, lin_u->tip_y, pof);
    }
    else if ( lev_d <= 1 ) {
      //  one leaf: no tree
    }
    else if ( !fil_t ) {
      //  a frame in the loom is short: its tree is made here, and held
      //
      lss_builder* bil_u = c3_calloc(sizeof(*bil_u));
      c3_y*        buf_y = c3_malloc(dat_d);
      c3_d         cur_d;

      u3r_bytes((c3_w)off_d, (c3_w)dat_d, buf_y, pac);
      lss_builder_init(bil_u, (c3_h)lev_d);

      for ( cur_d = 0; cur_d < dat_d; cur_d += 1024 ) {
        lss_builder_ingest(bil_u, buf_y + cur_d,
                           (c3_h)c3_min(dat_d - cur_d, 1024));
      }

      memcpy(lin_u->tip_y, lss_builder_finalize(bil_u), tip_d);
      memcpy(lin_u->haz_y, bil_u->pairs, haz_d);
      lss_builder_free(bil_u);
      c3_free(buf_y);
    }
    else {
      //  a frame in files: its tree is made on the pool, and its pairs
      //  go to a file of their own
      //
      static c3_d   num_d;
      arena         tar_u = arena_create(sizeof(u3_mesa_tree) + 2048);
      u3_mesa_tree* tre_u = new(&tar_u, u3_mesa_tree, 1);
      u3a_far*      far_u = u3a_far_of((u3a_atom*)u3a_to_ptr(pac));
      size_t        len_i = strlen(u3_Host.dir_c) + 64;
      c3_d          skp_d = off_d;
      c3_d          lef_d = dat_d;
      c3_w          i_w;

      memset(tre_u, 0, sizeof(*tre_u));
      tre_u->are_u = tar_u;
      tre_u->sam_u = sam_u;
      tre_u->lin_u = lin_u;
      tre_u->lev_d = lev_d;
      tre_u->ret_o = c3y;
      _mesa_copy_name(&tre_u->nam_u, nam_u, &tre_u->are_u);

      lin_u->haz_c = c3_malloc(len_i);
      snprintf(lin_u->haz_c, len_i, "%s/.urb/far/urth/mesa-haz-%d-%" PRIu64,
               u3_Host.dir_c, (c3_i)getpid(), ++num_d);
      lin_u->haz_i = c3_open(lin_u->haz_c, O_RDWR | O_CREAT | O_TRUNC, 0600);

      if (  (-1 == lin_u->haz_i)
         || (0 != ftruncate(lin_u->haz_i, (off_t)(lev_d * sizeof(lss_pair)))) )
      {
        u3l_log("mesa: %s: %s", lin_u->haz_c, strerror(errno));
        if ( -1 == lin_u->haz_i ) {
          c3_free(lin_u->haz_c);
          lin_u->haz_c = 0;
        }
        u3_free_line(lin_u);
        arena_free(&tre_u->are_u);
        arena_free(&han_u->are_u);
        u3z(res);
        return;
      }

      //  the data's bytes, by file: and zeros, where the atom ends
      //  before the frame does
      //
      for ( i_w = 0; (i_w < far_u->num_d) && lef_d; i_w++ ) {
        const u3f_span* spa_u = &far_u->spa_u[i_w];
        c3_d            now_d;

        if ( skp_d >= spa_u->len_d ) {
          skp_d -= spa_u->len_d;
          continue;
        }

        now_d = c3_min(lef_d, spa_u->len_d - skp_d);

        {
          static const c3_y zer_y[32] = {0};
          c3_t zer_t = (0 == memcmp(spa_u->rut_y, zer_y, 32));

          tre_u->par_u[tre_u->num_w].fid_i = zer_t ? -1 : u3f_open(spa_u->rut_y);
          tre_u->par_u[tre_u->num_w].off_d = spa_u->off_d + skp_d;
          tre_u->par_u[tre_u->num_w].len_d = now_d;

          if ( !zer_t && (-1 == tre_u->par_u[tre_u->num_w].fid_i) ) {
            tre_u->ret_o = c3n;
          }
          tre_u->num_w++;
        }

        lef_d -= now_d;
        skp_d  = 0;
      }

      if ( lef_d ) {
        tre_u->par_u[tre_u->num_w].fid_i = -1;
        tre_u->par_u[tre_u->num_w].off_d = 0;
        tre_u->par_u[tre_u->num_w].len_d = lef_d;
        tre_u->num_w++;
      }

      tre_u->bil_u = c3_calloc(sizeof(*tre_u->bil_u));
      tre_u->win_u = c3_calloc(MESA_TREE_WIND * sizeof(lss_pair));
      lss_builder_init_with(tre_u->bil_u, (c3_h)lev_d, _mesa_tree_put, tre_u);

      tre_u->wok_u.data = tre_u;
      uv_queue_work(u3L, &tre_u->wok_u, _mesa_tree_work, _mesa_tree_done);

      u3z(res);
      arena_free(&han_u->are_u);
      return;
    }
  }

  _mesa_line_ready(sam_u, nam_u, lin_u);

  u3z(res);
  arena_free(&han_u->are_u);
  return;
}

/* _mesa_jumbo_peek(): ask the kernel for the jumbo frame of [nam_u]:
**   alone ([bar_o]), or with the pairs of its fragments and its proof.
*/
static void
_mesa_jumbo_peek(u3_mesa* sam_u, u3_mesa_name* nam_u, c3_o bar_o)
{
  u3_pier* pir_u = sam_u->car_u.pir_u;
  u3_noun  sky   = _name_to_jumbo_scry(nam_u, bar_o);
  u3_noun  our   = u3i_chubs(2, pir_u->who_d);
  u3_noun  bem   = u3nc(u3nt(our, u3_nul, u3nc(c3__ud, 1)), sky);

  arena are_u = arena_create(sizeof(u3_mesa_cb_data) + 1024);
  u3_scry_handle* han_u = new(&are_u, u3_scry_handle, 1);
  han_u->are_u = are_u;
  u3_mesa_cb_data* dat_u = new(&han_u->are_u, u3_mesa_cb_data, 1);
  han_u->vod_p = dat_u;
  dat_u->sam_u = sam_u;
  dat_u->bar_o = bar_o;
  _mesa_copy_name(&dat_u->nam_u, nam_u, &han_u->are_u);

  u3_pier_peek(pir_u, u3_nul, u3nq(1, c3__beam, c3__ax, bem), han_u, _mesa_page_scry_jumbo_cb);
}

static void
_mesa_hear_bail(u3_ovum* egg_u, u3_noun lud)
{
  u3l_log("mesa: hear bail");
  c3_w len_w = u3qb_lent(lud);
  u3l_log("len_w: %" PRIc3_w, len_w);
  if( len_w == 2 ) {
    u3_pier_punt_goof("hear", u3k(u3h(lud)));
    u3_pier_punt_goof("crud", u3k(u3h(u3t(lud))));
  }
  u3_ovum_free(egg_u);
  u3z(lud);
}

static void
_saxo_cb(void* vod_p, u3_noun nun)
{
  u3_peer* per_u = vod_p;
  u3_weak sax    = u3r_at(7, nun);

  if ( sax != u3_none ) {
    u3_noun her = u3h(sax);
    u3_ship her_u;
    u3_ship_of_noun(her_u, her);
    u3_peer* new_u = _mesa_get_peer(per_u->sam_u, her_u);
    if ( new_u != NULL ) {
      per_u = new_u;
    } else {
      _mesa_put_peer(per_u->sam_u, her_u, per_u);
    }
    u3_mesa* sam_u = per_u->sam_u;
    u3_noun gal = u3do("rear", u3k(sax));
    u3_assert( c3y == u3a_is_cat(gal) && gal < 256 );
    // both atoms guaranteed to be cats, bc we don't call unless forwarding
    per_u->ful_o = c3y;
    per_u->imp_y = gal;
  }

  u3z(nun);
}

static void
_forward_lanes_cb(void* vod_p, u3_noun nun)
{
  u3_peer* per_u = vod_p;
  u3_mesa* sam_u = per_u->sam_u;

  u3_weak las    = u3r_at(7, nun);

  if ( las != u3_none ) {
    u3_peer* new_u = _mesa_get_peer(per_u->sam_u, per_u->her_u);
    if ( new_u != NULL ) {
      per_u = new_u;
    }
    u3_noun gal = u3h(las);
    u3_assert( c3y == u3a_is_cat(gal) && gal < 256 );
    // both atoms guaranteed to be cats, bc we don't call unless forwarding
    per_u->ful_o = c3y;
    per_u->imp_y = gal;
    u3_noun sal = u3t(las);
    u3_noun lan;
    while ( sal != u3_nul ) {
      u3x_cell(sal, &lan, &sal);

      if ( c3n == u3a_is_cat(lan) ) {
        // there should be only one lane that is not a direct atom
        //
        sockaddr_in lan_u = _realise_lane(u3k(lan));
        per_u->dan_u = lan_u;
      }
    }
    _mesa_put_peer(per_u->sam_u, per_u->her_u, per_u);
  }

  u3z(nun);

}

static void
_meet_peer(u3_mesa* sam_u, u3_peer* per_u, u3_ship her_u)
{
  u3_noun her = u3_ship_to_noun(her_u);
  u3_noun gan = u3nc(u3_nul, u3_nul);

  per_u->her_u[0] = her_u[0];
  per_u->her_u[1] = her_u[1];

  u3_noun pax = u3nc(u3dc("scot", c3__p, her), u3_nul);
  u3_pier_peek_last(sam_u->pir_u, gan, c3__j, c3__saxo, pax, per_u, _saxo_cb);

}

static void
_get_peer_lanes(u3_mesa* sam_u, u3_peer* per_u)
{
  u3_noun her = u3_ship_to_noun(per_u->her_u);
  u3_noun gan = u3nc(u3_nul, u3_nul);
  u3_noun pax = u3nq(u3i_string("chums"),
                  u3dc("scot", 'p', her),
                  u3i_string("lanes"),
                  u3_nul);
  u3_pier_peek_last(sam_u->pir_u, gan, c3__ax, u3_nul, pax, per_u, _forward_lanes_cb);
}

static void
_hear_peer(u3_mesa* sam_u, u3_peer* per_u, sockaddr_in lan_u, c3_o dir_o)
{
  if ( c3y == dir_o ) {
    per_u->dan_u = lan_u;
    per_u->dir_u.her_d = _get_now_micros();
  } else {
    per_u->ind_u.her_d = _get_now_micros();
  }
}

static void
_mesa_request_next_fragments(u3_mesa* sam_u,
                             u3_pend_req* req_u,
                             sockaddr_in lan_u)
{

  lan_u.sin_addr.s_addr = ( u3_Host.ops_u.net == c3y ) ? lan_u.sin_addr.s_addr : htonl(0x7f000001);

  c3_d win_d = _mesa_req_get_cwnd(req_u);
  u3_mesa_pict* nex_u = req_u->pic_u;
  c3_d nex_d = req_u->nex_d;
  c3_d now_d = _get_now_micros();
  for ( c3_d i = 0; i < win_d; i++ ) {
    c3_d fra_d = nex_d + i;
    if ( fra_d >= req_u->tof_d ) {
      break;
    }
    c3_y     buf_y[PACT_SIZE];
    uv_buf_t buf_u = _mesa_peek_etch(req_u, fra_d, buf_y);
    _mesa_req_pact_sent(req_u, fra_d, now_d);

    _mesa_send_modal(req_u->per_u, buf_u, NULL);
  }
}

/* _mesa_req_pact_alloc(): allocate the message-sized buffers of a request,
**   once its authenticator has been verified.
*/
static c3_o
_mesa_req_pact_alloc(u3_pend_req* req_u)
{
  if ( c3y == req_u->ver_o ) {
    return c3y;
  }

  //  what's kept for each fragment, and the message itself unless it
  //  goes to a file
  //
  {
    static c3_d num_d;
    c3_t fil_t = (c3y == u3f_live()) && _(u3a_far_fits(req_u->tob_d));
    c3_d siz_d = (sizeof(u3_pact_stat) * (req_u->tof_d + 2))
               + (req_u->tof_d >> 3)
               + 8192;

    if ( fil_t ) {
      size_t len_i = strlen(u3_Host.dir_c) + 64;

      req_u->pax_c = c3_malloc(len_i);
      snprintf(req_u->pax_c, len_i, "%s/.urb/far/urth/mesa-%d-%" PRIu64,
               u3_Host.dir_c, (c3_i)getpid(), ++num_d);
      req_u->fid_i = c3_open(req_u->pax_c, O_RDWR | O_CREAT | O_TRUNC, 0600);

      if ( -1 == req_u->fid_i ) {
        u3l_log("mesa: %s: %s", req_u->pax_c, strerror(errno));
        c3_free(req_u->pax_c);
        req_u->pax_c = 0;
        return c3n;
      }
    }
    else {
      siz_d += req_u->tob_d;
    }

    req_u->bod_u = arena_create(siz_d);

    if ( !req_u->bod_u.dat ) {
      return c3n;
    }

    req_u->dat_y = fil_t ? 0 : new(&req_u->bod_u, c3_y, req_u->tob_d);
  }

  //  the pairs of fragments that came out of order: zeros, in pages
  //  that aren't there until one is written
  //
  req_u->mis_u = calloc(req_u->tof_d + 1, sizeof(lss_pair));

  if ( !req_u->mis_u ) {
    return c3n;
  }
  req_u->wat_u = new(&req_u->bod_u, u3_pact_stat, req_u->tof_d + 2);
  bitset_init(&req_u->was_u, req_u->tof_d, &req_u->bod_u);

  req_u->ver_o = c3y;
  return c3y;
}

static void
_mesa_veri_scry_cb(void* vod_p, u3_noun nun)
{
  u3_mesa_cb_data* ver_u = vod_p;
  u3_pend_req* req_u = _mesa_get_request(ver_u->sam_u, &ver_u->nam_u);
  if ( !req_u ) {
    u3z(nun);
    return;
  }
  else if ( c3y == nun ) {  // XX
    //  only now is the claimed message size trusted enough to allocate for
    //
    if ( c3n == _mesa_req_pact_alloc(req_u) ) {
      u3l_log("mesa: no memory for %" PRIu64 " byte message", req_u->tob_d);
      _mesa_del_request(ver_u->sam_u, &ver_u->nam_u);
    }
    else {
      _mesa_request_next_fragments(ver_u->sam_u, req_u, ver_u->lan_u);
    }
  }
  else if ( c3n == nun ) {
    u3l_log("mesa: packet auth failed verification");
    // TODO: wipe request state? (If this was an imposter,
    // we don't want to punish the real peer.)
  }
  else {
    u3l_log("mesa: %%veri returned strange value");
  }
  c3_free(ver_u);
  u3z(nun);
}

static void
_mesa_req_pact_init(u3_mesa* sam_u, u3_mesa_pict* pic_u, sockaddr_in lan_u, u3_peer* per_u)
{
  sam_u->tim_d = _get_now_micros();
  u3_mesa_pact* pac_u = &pic_u->pac_u;
  u3_mesa_name* nam_u = &pac_u->pag_u.nam_u;
  u3_mesa_data* dat_u = &pac_u->pag_u.dat_u;

  u3_gage* gag_u = _mesa_get_gage(sam_u, nam_u->her_u);
  if ( gag_u == NULL ) {
    gag_u = new(&sam_u->par_u, u3_gage, 1);
    _init_gage(gag_u);
    _mesa_put_gage(sam_u, nam_u->her_u, gag_u);
    u3_assert( gag_u != NULL );
  }

  c3_d tof_d = mesa_num_leaves(dat_u->tob_d);
  c3_d pof_d = lss_proof_size(tof_d);
  c3_d pairs_d = c3_bits_chub(pof_d);

  if ( dat_u->len_h != pof_d*sizeof(lss_hash) ) {
    return; // TODO: handle like other auth failures
  }

  //  the fragment count must fit the bitset and the lss verifier, and the
  //  buffer size must not overflow: drop the page, don't assert on it
  //
  if (  (tof_d > UINT32_MAX)
     || (dat_u->tob_d > (c3_d)(PTRDIFF_MAX / 5)) )
  {
    MESA_LOG(sam_u, STRANGE);
    return;
  }

  //  nothing here is authenticated yet: the page's root is verified by
  //  the %veri scry below. until then, allocate only what that takes
  //  (the name, the proof, the verifier), which is logarithmic in the
  //  claimed size. the message-sized buffers wait for the verdict, in
  //  _mesa_req_pact_alloc()
  //
  arena are_u;
  {
    ptrdiff_t siz_i = sizeof(u3_pend_req)
                    + sizeof(u3_mesa_pict)
                    + sizeof(u3_mesa_name) + nam_u->str_u.len_h
                    + (sizeof(lss_hash) * pof_d)
                    + sizeof(lss_verifier)
                    + (sizeof(lss_pair) * (c3_bits_half((c3_h)tof_d) + 1))
                    + 4096;  //  alignment and slack
    are_u = arena_create(siz_i);
  }

  if ( !are_u.dat ) {
    return;
  }

  u3_pend_req* req_u = new(&are_u, u3_pend_req, 1);
  req_u->are_u = are_u;
  req_u->bod_u = (arena){0};
  req_u->fid_i = -1;
  req_u->pax_c = 0;
  req_u->ver_o = c3n;
  req_u->pic_u = new(&req_u->are_u, u3_mesa_pict, 1);
  req_u->pic_u->sam_u = sam_u;
  req_u->pic_u->pac_u.hed_u.typ_y = PACT_PEEK;
  req_u->pic_u->pac_u.hed_u.pro_y = MESA_VER;
  req_u->pic_u->pac_u.pek_u.nam_u = *(_mesa_copy_name_alloc(nam_u, &req_u->are_u));
  req_u->pic_u->pac_u.pek_u.nam_u.aut_o = c3n;
  req_u->pic_u->pac_u.pek_u.nam_u.nit_o = c3n;
  req_u->aut_u = dat_u->aut_u;

  uv_timer_init(u3L, &req_u->tim_u);

  u3_assert( pac_u->pag_u.nam_u.boq_y == 13 );

  req_u->gag_u = gag_u;
  req_u->tob_d = dat_u->tob_d;
  req_u->out_d = 0;
  req_u->tof_d = mesa_num_leaves(dat_u->tob_d); // NOTE: only correct for bloq 13!
  assert( req_u->tof_d != 1 ); // these should be injected directly by _mesa_hear_page
  req_u->dat_y = 0;
  req_u->mis_u = 0;
  req_u->wat_u = 0;
  req_u->was_u = (u3_bitset){0};

  // TODO: handle restart
  // u3_assert( nam_u->fra_w == 0 );

  req_u->nex_d = 0;
  req_u->hav_d = 0;
  req_u->lef_d = 0;
  req_u->old_d = 0;
  req_u->ack_d = 0;

  lss_hash* pof_u = new(&req_u->are_u, lss_hash, pof_d);
  for ( int i = 0; i < pof_d; i++ ) {
    memcpy(pof_u[i], dat_u->fra_y + (i * sizeof(lss_hash)), sizeof(lss_hash));
  }
  lss_hash root;
  lss_root(root, pof_u, pof_d);
  req_u->los_u = new(&req_u->are_u, lss_verifier, 1);
  lss_verifier_init(req_u->los_u, 0, req_u->tof_d, pof_u, &req_u->are_u);

  req_u->per_u = per_u;

  _mesa_put_request(sam_u, &req_u->pic_u->pac_u.pek_u.nam_u, req_u);
  _update_resend_timer(req_u);

  // scry to verify auth
  u3_noun typ, aut;
  switch ( dat_u->aut_u.typ_e ) {
  case AUTH_SIGN:
    typ = c3__sign;
    aut = u3dc("scot", c3__uv, u3i_bytes(64, dat_u->aut_u.sig_y));
    break;
  case AUTH_HMAC:
    typ = c3__hmac;
    aut = u3dc("scot", c3__uv, u3i_bytes(16, dat_u->aut_u.mac_y));
    break;
  default:
    return; // TODO: handle like other auth failures
  }
  u3_noun her = u3dc("scot", c3__p, u3_ship_to_noun(nam_u->her_u));
  u3_noun rut = u3dc("scot", c3__uv, u3i_bytes(32, root));
  u3_noun pax = _mesa_encode_path(nam_u->pat_s, (c3_y*)nam_u->pat_c);
  u3_noun sky = u3i_list(typ, her, aut, rut, pax);
  u3_mesa_cb_data* ver_u = c3_malloc(sizeof(u3_mesa_cb_data));
  ver_u->sam_u = sam_u;
  ver_u->nam_u = req_u->pic_u->pac_u.pek_u.nam_u;
  ver_u->lan_u = lan_u;
  u3_pier_peek_last(sam_u->pir_u, u3_nul, c3__a, c3__veri, sky, ver_u, _mesa_veri_scry_cb);
}

typedef struct _u3_mesa_lane_cb_data {
  u3_lane       lan_u;
  u3_peer*      per_u;
} u3_mesa_lane_cb_data;

static void
_mesa_page_bail_cb(u3_ovum* egg_u, u3_ovum_news new_e)
{
  u3l_log("mesa: arvo page event failed");
}

static void
_mesa_add_hop(c3_y hop_y, u3_mesa_head* hed_u, u3_mesa_page_pact* pag_u, sockaddr_in lan_u)
{
  c3_h pip_h = ntohl(lan_u.sin_addr.s_addr);
  c3_s por_s = ntohs(lan_u.sin_port);
  c3_etch_half(pag_u->sot_u, pip_h);
  c3_etch_short(pag_u->sot_u + 4, por_s);
  hed_u->nex_y = HOP_SHORT;
}

static void
_mesa_forward_request(u3_mesa* sam_u, u3_mesa_pict* pic_u, sockaddr_in lan_u)
{
  u3_mesa_pact* pac_u = &pic_u->pac_u;
  u3_peer* per_u = _mesa_get_peer(sam_u, pac_u->pek_u.nam_u.her_u);
  if ( !per_u ) {
    #ifdef MESA_DEBUG
      c3_c* mes = u3_ship_to_string(pac_u->pek_u.nam_u.her_u);
      u3l_log("mesa: alien forward for %s; meeting ship", mes);
      c3_free(mes);
    #endif
    per_u = new(&sam_u->par_u, u3_peer, 1);
    _init_peer(sam_u, per_u);
    per_u->her_u[0] = pac_u->pek_u.nam_u.her_u[0];
    per_u->her_u[1] = pac_u->pek_u.nam_u.her_u[1];

    _get_peer_lanes(sam_u, per_u); // forward-lanes
    _mesa_put_peer(sam_u, per_u->her_u, per_u);

    return;
  }
  if ( c3y == sam_u->for_o
       && c3y == per_u->ful_o
       && sam_u->pir_u->who_d[0] == per_u->imp_y ) {
    sockaddr_in lin_u = _mesa_get_direct_lane(sam_u, pac_u->pek_u.nam_u.her_u);
    if ( _mesa_is_lane_zero(lin_u) == c3y) {
      c3_c* shp_c = u3_ship_to_string(pac_u->pek_u.nam_u.her_u);
      u3l_log("zero lane for %s", shp_c);
      c3_free(shp_c);
      return;
    }
    inc_hopcount(&pac_u->hed_u);
    #ifdef MESA_DEBUG
      u3l_log("mesa: forward_request()");
      // _log_lane(&lan_u);
    #endif

    #ifdef MESA_DEBUG
      c3_c* sip_c = inet_ntoa(lin_u.sin_addr);
      u3l_log("mesa: sending packet to %s:%u", sip_c, ntohs(lin_u.sin_port));
    #endif

    _mesa_add_lane_to_pit(sam_u, &pac_u->pek_u.nam_u, lan_u);
    _mesa_send(pic_u, lin_u);
  }
}

static void
_mesa_hear_page(u3_mesa_pict* pic_u, sockaddr_in lan_u)
{
  #ifdef MESA_DEBUG
    u3l_log("mesa: hear_page()");
    // log_pact(&pic_u->pac_u);
    u3_assert( PACT_PAGE == pic_u->pac_u.hed_u.typ_y );
  #endif

  u3_mesa* sam_u = pic_u->sam_u;
  u3_mesa_pact* pac_u = &pic_u->pac_u;
  u3_mesa_name* nam_u = &pac_u->pag_u.nam_u;

  c3_o our_o = u3_ships_equal(nam_u->her_u, sam_u->pir_u->who_d);

  u3_peer* per_u = _mesa_get_peer(sam_u, nam_u->her_u);
  if ( NULL == per_u ) {
    per_u = new(&sam_u->par_u, u3_peer, 1);
    _init_peer(sam_u, per_u);
    _meet_peer(sam_u, per_u, nam_u->her_u);
  }

  c3_o dir_o = __(pac_u->hed_u.hop_y == 0);
  _hear_peer(sam_u, per_u, lan_u, dir_o);

  _mesa_put_peer(sam_u, nam_u->her_u, per_u);

  u3_pit_entry* pin_u = _mesa_get_pit(sam_u, nam_u);

  if ( NULL != pin_u ) {
    #ifdef MESA_DEBUG
      u3l_log(" forwarding page");
    #endif

    inc_hopcount(&pac_u->hed_u);
    c3_etch_half(pac_u->pag_u.sot_u, ntohl(lan_u.sin_addr.s_addr));
    c3_etch_short(pac_u->pag_u.sot_u + 4, ntohs(lan_u.sin_port));

    //  stick next hop in packet

    _mesa_add_hop(pac_u->hed_u.hop_y, &pac_u->hed_u, &pac_u->pag_u, lan_u);

    _mesa_send_pact(sam_u, pin_u->adr_u, NULL, pac_u);
    _mesa_del_pit(sam_u, nam_u);
  }

  //  mesa_num_leaves assumes boq 13 (1024-byte leaves); reject other block
  //  sizes before computing the leaf count
  //
  if ( 13 != nam_u->boq_y ) {
    MESA_LOG(sam_u, STRANGE);
    return;
  }

  c3_d lev_d = mesa_num_leaves(pac_u->pag_u.dat_u.tob_d);
  u3_pend_req* req_u = _mesa_get_request(sam_u, nam_u);
  if ( !req_u ) {
    return;
  }
  if ( (u3_pend_req*)CTAG_WAIT == req_u ) {
    if (0 != nam_u->fra_d) {
      return;
    }
    // process incoming response to ourselves
    // a message with fewer than two fragments (including the degenerate
    // tob_d == 0 case) has no multi-fragment state to build, so inject it
    // directly into Arvo rather than spinning up a request
    c3_d lev_d = mesa_num_leaves(pac_u->pag_u.dat_u.tob_d);
    if ( lev_d < 2 ) {
      u3_noun cad;
      {
        u3_noun lan = u3_mesa_encode_lane(lan_u);

        //  XX should just preserve input buffer
        u3i_slab sab_u;
        u3i_slab_init(&sab_u, 3, PACT_SIZE);
        mesa_etch_pact_to_buf(sab_u.buf_y, PACT_SIZE, pac_u);
        cad = u3nt(c3__heer, lan, u3i_slab_mint(&sab_u));
      }

      u3_noun wir = u3nc(c3__ames, u3_nul);

      u3_ovum* ovo = u3_ovum_init(0, c3__ames, wir, cad);
      ovo = u3_auto_plan(&sam_u->car_u, ovo);

      // early deletion, to avoid injecting retries,
      //    (in case of failure, the retry timer will add it again to the PIT)
      //
      _mesa_del_request(sam_u, nam_u);
      u3_auto_peer(ovo, 0, 0, _mesa_page_bail_cb);
      return;
    }


    c3_d now_d = _get_now_micros();
    _mesa_req_pact_init(sam_u, pic_u, lan_u, per_u);
    return;
  }

  if ( c3y == nam_u->nit_o ) {
    /* u3l_log("dupe init"); */
    return;
  }

  //  no fragment was requested before the authenticator is verified, and
  //  there are no buffers to put one in
  //
  if ( c3n == req_u->ver_o ) {
    return;
  }

  sockaddr_in lon_u = {0};
  if ( HOP_SHORT == pac_u->hed_u.nex_y ) {
    lon_u.sin_family = AF_INET;
    lon_u.sin_addr.s_addr = htonl(c3_sift_half(pac_u->pag_u.sot_u));
    lon_u.sin_port = htons(c3_sift_short(pac_u->pag_u.sot_u + 4));
  }
  else {
    lon_u = lan_u;
  }
  _mesa_req_pact_done(req_u,
                      nam_u,
                      &pac_u->pag_u.dat_u,
                      pac_u->hed_u.hop_y,
                      lon_u);
  //  TODO: check return value before continuing?

  c3_y boq_y = MESA_JUMBO_BOQ;
  // c3_o done_with_jumbo_frame = __(0 == req_u->hav_d % boq_y);
  c3_o done_with_jumbo_frame = __(req_u->hav_d == req_u->tof_d); // TODO: fix for non-message-sized jumbo frames
  if ( c3y == done_with_jumbo_frame ) {
    u3_noun cad;

    {
      // construct jumbo frame
      u3_noun lan = u3_mesa_encode_lane(lan_u);
      u3_noun pac;
      {
        pac_u->pag_u.nam_u.boq_y = boq_y;
        pac_u->pag_u.dat_u.tob_d = req_u->tob_d;
        pac_u->pag_u.nam_u.fra_d = (req_u->hav_d >> boq_y);
        pac_u->pag_u.dat_u.aut_u = req_u->aut_u;

        if ( !req_u->pax_c ) {
          pac_u->pag_u.dat_u.len_h = req_u->tob_d;
          pac_u->pag_u.dat_u.fra_y = req_u->dat_y;

          c3_y* buf_y = c3_calloc(mesa_size_pact(pac_u));
          c3_h res_h = mesa_etch_pact_to_buf(buf_y, mesa_size_pact(pac_u), pac_u);
          pac = u3i_bytes(res_h, buf_y);
          c3_free(buf_y);
        }
        //  the frame's head goes before the message in its file, which
        //  the store takes whole: the frame is the file from the head on
        //
        else {
          c3_y     hed_y[MESA_FILE_HEAD];
          c3_h     hed_h;
          u3f_span spa_u, cut_u[2];
          c3_m     mug_m;
          c3_w     num_w;

          pac_u->pag_u.dat_u.len_h = 0;
          pac_u->pag_u.dat_u.fra_y = 0;

          //  etched twice: once to have what the mug in the head covers,
          //  with the message, and then with the mug
          //
          hed_h = mesa_etch_jumbo(hed_y, sizeof(hed_y), pac_u, req_u->tob_d, 0);
          mug_m = u3f_mug_fd(hed_y + 8, hed_h - 8, req_u->fid_i,
                             MESA_FILE_HEAD, req_u->tob_d);
          hed_h = mesa_etch_jumbo(hed_y, sizeof(hed_y), pac_u, req_u->tob_d,
                                  mug_m);

          if (  (hed_h != pwrite(req_u->fid_i, hed_y, hed_h,
                                 MESA_FILE_HEAD - hed_h))
             || (0 != close(req_u->fid_i)) )
          {
            u3l_log("mesa: %s: %s", req_u->pax_c, strerror(errno));
            req_u->fid_i = -1;
            _mesa_del_request(sam_u, &pac_u->pag_u.nam_u);
            return;
          }
          req_u->fid_i = -1;

          if ( c3n == u3f_take(req_u->pax_c, &spa_u, &mug_m) ) {
            _mesa_del_request(sam_u, &pac_u->pag_u.nam_u);
            return;
          }

          num_w = u3f_cut(&spa_u, 1, MESA_FILE_HEAD - hed_h,
                          hed_h + req_u->tob_d, cut_u);
          pac   = u3i_far(cut_u, num_w, 0);
        }
      }
      cad = u3nt(c3__heer, lan, pac);
    }


    _mesa_del_request(sam_u, &pac_u->pag_u.nam_u);

    u3_auto_plan(&sam_u->car_u,
                 u3_ovum_init(0, c3__ames, u3nc(c3__ames, u3_nul), cad));
  } else if ( req_u->hav_d < lev_d ) {
    _mesa_request_next_fragments(sam_u, req_u, lan_u);
  }
}

static void
_mesa_hear_peek(u3_mesa_pict* pic_u, sockaddr_in lan_u)
{
  #ifdef MESA_DEBUG
    u3l_log("mesa: hear_peek()");
    u3_assert( PACT_PEEK == pic_u->pac_u.hed_u.typ_y );
  #endif

  u3_mesa_pact* pac_u = &pic_u->pac_u;
  u3_mesa* sam_u = pic_u->sam_u;
  c3_o our_o = u3_ships_equal(pac_u->pek_u.nam_u.her_u, sam_u->pir_u->who_d);

  if ( c3n == our_o ) {
    _mesa_forward_request(sam_u, pic_u, lan_u);
    return;
  }

  c3_d  fra_d = pac_u->pek_u.nam_u.fra_d;
  c3_d  bat_d = _mesa_lop(fra_d);

  pac_u->pek_u.nam_u.fra_d = bat_d;

  // if we have the page, send it
  u3_mesa_line* lin_u = _mesa_get_jumbo_cache(sam_u, &pac_u->pek_u.nam_u);

  if ( ( (u3_mesa_line*)CTAG_WAIT == lin_u )) {
    return;
  }

  if ( ( NULL != lin_u && (u3_mesa_line*)CTAG_BLOCK != lin_u)) {

    c3_d i_d   = fra_d - (lin_u->nam_u.fra_d * MESA_JUMBO_FRAGS);
    c3_d lev_d = mesa_num_leaves(lin_u->dat_d);
    if ( i_d >= lev_d ) {
      MESA_LOG(sam_u, STRANGE);
      return;
    }

    _mesa_send_piece(sam_u, lin_u, &pac_u->pek_u.nam_u, fra_d, lan_u);
    return;
  }

  u3_pier* pir_u = sam_u->car_u.pir_u;

  if ( PEEK_QUEUE_MAX <= pir_u->pec_u.dep_w ) {
    // XX log drop
    return;
  }

  // record interest
  _mesa_add_lane_to_pit(sam_u, &pac_u->pek_u.nam_u, lan_u);

  // otherwise, if blocked or NULL scry
  lin_u = (u3_mesa_line*)CTAG_WAIT;

  _mesa_put_jumbo_cache(sam_u, &pac_u->pek_u.nam_u, lin_u);
  _mesa_jumbo_peek(sam_u, &pac_u->pek_u.nam_u, sam_u->bar_o);
}

static void
_mesa_poke_bail_cb(u3_ovum* egg_u, u3_noun lud)
{
  // XX failure stuff here
  u3l_log("mesa: poke failure");
  u3z(lud);
}

static void
_mesa_hear_poke(u3_mesa_pict* pic_u, sockaddr_in lan_u)
{
  u3_mesa_pact* pac_u = &pic_u->pac_u;
  u3_mesa* sam_u = pic_u->sam_u;

  #ifdef MESA_DEBUG
    u3l_log("mesa: hear_poke()");
    u3_assert( PACT_POKE == pac_u->hed_u.typ_y );
  #endif

  c3_o our_o = u3_ships_equal(pac_u->pek_u.nam_u.her_u, sam_u->pir_u->who_d);

  if ( c3n == our_o ) {
    _mesa_forward_request(sam_u, pic_u, lan_u);
    return;
  }

  if ( POKE_QUEUE_MAX <= sam_u->car_u.dep_h ) {
    // XX log drop
    return;
  }

  //  TODO check if lane already in pit, drop dupes
  _mesa_add_lane_to_pit(sam_u, &pac_u->pek_u.nam_u, lan_u);

  //  XX if this lane management stuff is necessary
  // it should be deferred to after successful event processing
  u3_peer* per_u = _mesa_get_peer(sam_u, pac_u->pok_u.pay_u.her_u);
  if ( NULL == per_u ) {
    per_u = new(&sam_u->par_u, u3_peer, 1);
    _init_peer(sam_u, per_u);
    _meet_peer(sam_u, per_u, pac_u->pok_u.pay_u.her_u);
  }

  c3_o dir_o = __(pac_u->hed_u.hop_y == 0);
  if ( pac_u->hed_u.hop_y == 0 ) {
    _hear_peer(sam_u, per_u, lan_u, dir_o);
  }
  //  XX _meet_peer, in the _saxo_cb, is already putting the peer in her_p
  //
  _mesa_put_peer(sam_u, pac_u->pok_u.pay_u.her_u, per_u);

  u3_pend_req* req_u = _mesa_get_request(sam_u, &pac_u->pok_u.pay_u);
  if ( req_u != NULL) {
    return;
  }

  u3_ovum_peer nes_f;
  u3_ovum_bail bal_f;
  void*        ptr_v;

  u3_noun wir = u3nc(c3__ames, u3_nul);
  u3_noun cad;
  {
    u3_noun    lan = u3_mesa_encode_lane(lan_u);
    u3i_slab sab_u;
    u3i_slab_init(&sab_u, 3, PACT_SIZE);

    //  XX should just preserve input buffer
    mesa_etch_pact_to_buf(sab_u.buf_y, PACT_SIZE, pac_u);
    cad = u3nt(c3__heer, lan, u3i_slab_mint(&sab_u));
  }

  u3_ovum* ovo = u3_ovum_init(0, c3__ames, wir, cad);
           ovo = u3_auto_plan(&sam_u->car_u, ovo);

  //  XX check request state for *payload* (in-progress duplicate)
  assert(pac_u->pok_u.dat_u.tob_d);

  u3_auto_peer(ovo, 0, 0, _mesa_poke_bail_cb);
}

void
_ames_hear(void*    sam_u,
           const struct sockaddr* adr_u,
           c3_h     len_h,
           c3_y*    hun_y);

static void
_mesa_hear(u3_mesa* sam_u,
           const struct sockaddr* adr_u,
           c3_h     len_h,
           c3_y*    hun_y)
{
  if ( c3n == mesa_is_new_pact(hun_y, len_h) ) {
    c3_y* han_y = c3_malloc(len_h);
    memcpy(han_y, hun_y, len_h);
    _ames_hear(u3_Host.sam_u, adr_u, len_h, han_y);
    return;
  }

  if ( len_h > PACT_SIZE ) {
    u3l_log("mesa: packet too large");
    return;
  }

  u3_mesa_pict* pic_u = new(&sam_u->are_u, u3_mesa_pict, 1);
  pic_u->sam_u = sam_u;
  c3_c* err_c = mesa_sift_pact_from_buf(&pic_u->pac_u, hun_y, len_h);
  if ( err_c ) {
    u3l_log("mesa: hear: sift failed: %s", err_c);
    return;
  }

  sockaddr_in sdr_u = *((sockaddr_in*)adr_u);

  switch ( pic_u->pac_u.hed_u.typ_y ) {
    case PACT_PEEK: {
      if ( MESA_NAME_MAX < mesa_size_name(&pic_u->pac_u.pek_u.nam_u) ) {
        u3l_log("mesa: hear peek with oversized name");
        return;
      }
      _mesa_hear_peek(pic_u, sdr_u);
    } break;
    case PACT_PAGE: {
      _mesa_hear_page(pic_u, sdr_u);
    } break;
    default: {
      _mesa_hear_poke(pic_u, sdr_u);
    } break;
  }
}

static void _mesa_recv_cb(uv_udp_t*        wax_u,
              ssize_t          nrd_i,
              const uv_buf_t * buf_u,
              const struct sockaddr* adr_u,
              unsigned         flg_i)
{
  u3_mesa* sam_u = (u3_mesa*)wax_u->data;
  if ( 0 > nrd_i ) {
    if ( u3C.wag_h & u3o_verbose ) {
      u3l_log("mesa: recv: fail: %s", uv_strerror(nrd_i));
    }
  }
  else if ( 0 == nrd_i ) {
  }
  else if ( flg_i & UV_UDP_PARTIAL ) {
    if ( u3C.wag_h & u3o_verbose ) {
      u3l_log("mesa: recv: fail: message truncated");
    }
  }
  else {
    //  NB: [nrd_i] will never exceed max datagram length from the alloc cb
    //
    u3_assert( UINT32_MAX >= (c3_d)nrd_i );
    _mesa_hear(wax_u->data, adr_u, (c3_h)nrd_i, (c3_y*)buf_u->base);
  }
}

static void
_mesa_io_talk(u3_auto* car_u)
{
  u3_mesa* sam_u = (u3_mesa*)car_u;
  sam_u->dns_c = "urbit.org"; // TODO: receive turf
  {
    //  XX remove [sev_m]
    //
    u3_noun wir = u3nc(c3__ames, u3_nul);
    u3_noun cad = u3nc(c3__born, u3_nul);

    u3_auto_plan(car_u, u3_ovum_init(0, c3__a, wir, cad));
  }
  u3_noun    who = u3i_chubs(2, sam_u->pir_u->who_d);
  u3_noun    rac = u3do("clan:title", u3k(who));
  c3_s     por_s = sam_u->pir_u->por_s;
  c3_i     ret_i;
  if ( c3__czar == rac ) {
    c3_y num_y = (c3_y)sam_u->pir_u->who_d[0];
    c3_s zar_s = _ames_czar_port(num_y);

    if ( 0 == por_s ) {
      por_s = zar_s;
    }
    else if ( por_s != zar_s ) {
      u3l_log("ames: czar: overriding port %d with -p %d", zar_s, por_s);
      u3l_log("ames: czar: WARNING: %d required for discoverability", zar_s);
    }
  }


  //  Bind and stuff.
  {
    struct sockaddr_in add_u;
    c3_i               add_i = sizeof(add_u);

    memset(&add_u, 0, sizeof(add_u));
    add_u.sin_family = AF_INET;
    add_u.sin_addr.s_addr = _(u3_Host.ops_u.net) ?
                              htonl(INADDR_ANY) :
                              htonl(INADDR_LOOPBACK);
    add_u.sin_port = htons(por_s);

    if ( (ret_i = uv_udp_bind(&u3_Host.wax_u,
                              (const struct sockaddr*)&add_u, 0)) != 0 )
    {
      u3l_log("mesa: bind: %s", uv_strerror(ret_i));

      //  XX revise
      //
      u3_pier_bail(u3_king_stub());
    }

    uv_udp_getsockname(&u3_Host.wax_u, (struct sockaddr *)&add_u, &add_i);
    u3_assert(add_u.sin_port);

    sam_u->pir_u->por_s = ntohs(add_u.sin_port);
  }
  if ( c3y == u3_Host.ops_u.net ) {
    u3l_log("mesa: live on %d", sam_u->pir_u->por_s);
  }
  else {
    u3l_log("mesa: live on %d (localhost only)", sam_u->pir_u->por_s);
  }

  u3_Host.wax_u.data = sam_u;
  uv_udp_recv_start(&u3_Host.wax_u, _mesa_alloc, _mesa_recv_cb);

  c3_i rec_i = 2 * 1024 * 1024;
  uv_recv_buffer_size((uv_handle_t*)&u3_Host.wax_u, &rec_i);

  uv_send_buffer_size((uv_handle_t*)&u3_Host.wax_u, &rec_i);

  sam_u->car_u.liv_o = c3y;
  u3z(rac); u3z(who);
}

static void _mesa_clear_pit(uv_timer_t *tim_u)
{
  u3_mesa* sam_u = (u3_mesa*)tim_u->data;
  pit_map_itr itr_u = vt_first( &sam_u->pit_u );

  c3_d now_d = _get_now_micros();

  while (!vt_is_end(itr_u)) {
    u3_pit_entry* pit_u = itr_u.data->val;
    if ( (now_d - pit_u->tim_d) > PIT_EXPIRE_MICROS) {
      itr_u = vt_erase_itr(&sam_u->pit_u, itr_u);
    } else {
      itr_u = vt_next(itr_u);
    }
  }
}

/* _mesa_io_init(): initialize ames I/O.
*/
u3_auto*
u3_mesa_io_init(u3_pier* pir_u)
{
  arena par_u     = arena_create(67108864);
  u3_mesa* sam_u  = new(&par_u, u3_mesa, 1);
  sam_u->par_u    = par_u;
  sam_u->pir_u    = pir_u;

  arena are_u;
  are_u.dat = (char*)are_y;
  are_u.beg = (char*)are_y;
  are_u.end = (char*)(are_y + 524288);
  sam_u->are_u = are_u;

  sam_u->jum_d = 0;
  sam_u->bar_o = c3y;

  uv_timer_init(u3L, &sam_u->tim_u);

  // clear pit every 30 seconds
  sam_u->tim_u.data = sam_u;
  uv_timer_start(&sam_u->tim_u, _mesa_clear_pit, 30000, 30000);

  vt_init(&sam_u->pit_u);
  vt_init(&sam_u->per_u);
  vt_init(&sam_u->gag_u);
  vt_init(&sam_u->jum_u);
  vt_init(&sam_u->req_u);

  //  Disable networking for fake ships
  //
  if ( c3y == sam_u->pir_u->fak_o ) {
    u3_Host.ops_u.net = c3n;
  }

  sam_u->for_o = c3n;
  {
    u3_noun her = u3i_chubs(2, pir_u->who_d);
    if ( c3y == u3a_is_cat(her) && her < 256 ) {
      u3l_log("mesa: forwarding enabled");
      sam_u->for_o = c3y;
    }
    u3z(her);
  }


  u3_auto* car_u = &sam_u->car_u;
  memset(car_u, 0, sizeof(*car_u));
  car_u->nam_m = c3__ames;
  car_u->liv_o = c3y;
  car_u->io.talk_f = _mesa_io_talk;
  car_u->io.info_f = _mesa_io_info;
  car_u->io.slog_f = _mesa_io_slog;
  car_u->io.kick_f = _mesa_io_kick;
  car_u->io.exit_f = _mesa_io_exit;

  return car_u;
}
