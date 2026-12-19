/// @file

#ifndef U3_VERE_BLOB_H
#define U3_VERE_BLOB_H

#include "c3/c3.h"
#include "noun.h"

#define U3_BLOB_THIN_INLINE  (256ULL * 1024ULL)

#ifdef VERE64
#define U3_BLOB_INFLATE_CAP  (256ULL * 1024ULL * 1024ULL)
#else
#define U3_BLOB_INFLATE_CAP  (64ULL * 1024ULL * 1024ULL)
#endif

typedef struct _u3_blob     u3_blob;
typedef struct _u3_blob_wtr u3_blob_wtr;

typedef struct {
  c3_d cas_live_d;
  c3_d cas_dead_d;
  c3_d cas_freed_d;
  c3_d pack_live_d;
  c3_d pack_dead_d;
  c3_d pack_rew_d;
  c3_d packs_del_d;
} u3_blob_gc_report;

/* u3_blob_open(): open content-addressed blob store for [role_c] ("mars" or "king").
*/
u3_blob*
u3_blob_open(const c3_c* dir_c, const c3_c* role_c, c3_d thresh_d);

/* u3_blob_ref(): retain a reference to [lob_u].
*/
void
u3_blob_ref(u3_blob* lob_u);

/* u3_blob_close(): release a reference to [lob_u] and close on zero.
*/
void
u3_blob_close(u3_blob* lob_u);

/* u3_blob_refresh(): scan new pack records appended by other processes.
*/
void
u3_blob_refresh(u3_blob* lob_u);

/* u3_blob_put_bytes(): store [len_d] bytes durably and write BLAKE3 root.
*/
c3_o
u3_blob_put_bytes(u3_blob*    lob_u,
                  const c3_y* byt_y,
                  c3_d        len_d,
                  c3_y        out_rot_y[32]);

/* u3_blob_wtr_open(): begin a streaming blob upload.
*/
u3_blob_wtr*
u3_blob_wtr_open(u3_blob* lob_u);

/* u3_blob_wtr_write(): append bytes to a streaming blob upload.
*/
c3_o
u3_blob_wtr_write(u3_blob_wtr* wtr_u,
                  const c3_y*  byt_y,
                  size_t       len_i);

/* u3_blob_wtr_done(): commit a streaming upload durably and return root and length.
*/
c3_o
u3_blob_wtr_done(u3_blob_wtr* wtr_u,
                 c3_y         out_rot_y[32],
                 c3_d*        out_len_d);

/* u3_blob_wtr_abort(): discard an incomplete streaming upload.
*/
void
u3_blob_wtr_abort(u3_blob_wtr* wtr_u);

/* u3_blob_has(): c3y if [rot_y] exists, writing length to [out_len_d].
*/
c3_o
u3_blob_has(u3_blob* lob_u, const c3_y rot_y[32], c3_d* out_len_d);

/* u3_blob_read_range(): read and Merkle-verify [len_d] bytes at [off_d].
*/
c3_o
u3_blob_read_range(u3_blob*   lob_u,
                   const c3_y rot_y[32],
                   c3_d       off_d,
                   c3_y*      dst_y,
                   c3_d       len_d);

/* u3_blob_gc_sweep(): offline mark-and-sweep across cas and all role packs.
*/
c3_o
u3_blob_gc_sweep(u3_blob*           lob_u,
                 const c3_y*        liv_y,
                 size_t             cnt_i,
                 c3_o               dry_o,
                 c3_d               grace_sec_d,
                 u3_blob_gc_report* out_rep_u);

/* u3_blob_hex(): format 32-byte root as 64 lowercase hex chars.
*/
void
u3_blob_hex(const c3_y rot_y[32], c3_c out_c[65]);

/* u3_blob_unhex(): parse 64 hex chars into 32-byte root.
*/
c3_o
u3_blob_unhex(const c3_c* hex_c, c3_y out_rot_y[32]);

/* u3_blob_parse_blot(): parse [%blob type len root] handle cell.
*/
c3_o
u3_blob_parse_blot(u3_noun non, c3_d* len_d, c3_y rot_y[32]);

/* u3_blob_thin_put_cb(): thin event-log put callback.
*/
c3_o
u3_blob_thin_put_cb(void* ctx_v, const c3_y* byt_y, c3_d len_d, c3_y rot_y[32]);

/* u3_blob_thin_get_cb(): thin event-log get callback.
*/
c3_o
u3_blob_thin_get_cb(void* ctx_v, const c3_y rot_y[32], c3_d len_d, c3_y* out_y);

#endif
