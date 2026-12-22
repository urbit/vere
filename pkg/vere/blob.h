/// @file

#ifndef U3_VERE_BLOB_H
#define U3_VERE_BLOB_H

#include "blob/bao.h"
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
} u3_blob_gc_report;

/* u3_blob_open(): open content-addressed blob store for [role_c] ("mars" or "king").
*/
u3_blob*
u3_blob_open(const c3_c* dir_c, const c3_c* role_c);

/* u3_blob_ref(): retain a reference to [lob_u].
*/
void
u3_blob_ref(u3_blob* lob_u);

/* u3_blob_close(): release a reference to [lob_u] and close on zero.
*/
void
u3_blob_close(u3_blob* lob_u);

/* u3_blob_put_bytes(): store [len_d] bytes durably and write BLAKE3 root.
*/
c3_o
u3_blob_put_bytes(u3_blob*    lob_u,
                  const c3_y* byt_y,
                  c3_d        len_d,
                  c3_y        out_rot_y[32]);

/* u3_blob_set_floor(): set the free bytes an upload must leave on disk.
*/
void
u3_blob_set_floor(u3_blob* lob_u, c3_d flo_d);

/* u3_blob_has_room(): c3y if free disk space exceeds the configured floor.
*/
c3_o
u3_blob_has_room(u3_blob* lob_u);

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

typedef enum {
  U3_BLOB_DEL_OK        = 0,
  U3_BLOB_DEL_NOT_FOUND = 1,
  U3_BLOB_DEL_PINNED    = 2,
  U3_BLOB_DEL_IO        = 3,
} u3_blob_del_e;

/* u3_blob_delete(): unlink [rot_y] from cas/ and bao/ unless log-pinned.
**   refuses deletion with U3_BLOB_DEL_PINNED if the store's pin/ index has
**   not been seeded from existing v3 epochs.
*/
u3_blob_del_e
u3_blob_delete(u3_blob* lob_u, const c3_y rot_y[32]);

/* u3_blob_pin_log(): durably mark [rot_y] as pinned by a thin-log record.
*/
c3_o
u3_blob_pin_log(u3_blob* lob_u, const c3_y rot_y[32]);

/* u3_blob_pins_seeded(): c3y if pin/ covers all pre-existing v3 epochs.
*/
c3_o
u3_blob_pins_seeded(u3_blob* lob_u);

/* u3_blob_mark_pins_seeded(): durably write the pin/.seeded sentinel.
*/
c3_o
u3_blob_mark_pins_seeded(u3_blob* lob_u);

/* u3_blob_read_range(): read and Merkle-verify [len_d] bytes at [off_d].
*/
c3_o
u3_blob_read_range(u3_blob*   lob_u,
                   const c3_y rot_y[32],
                   c3_d       off_d,
                   c3_y*      dst_y,
                   c3_d       len_d);

/* u3_blob_read_vu_batch(): read and verify aligned 8-VU batch and Bao proof.
*/
c3_o
u3_blob_read_vu_batch(u3_blob*   lob_u,
                      const c3_y rot_y[32],
                      c3_d       tot_d,
                      c3_h       bat_h,
                      c3_y*      dat_y,
                      size_t*    len_i,
                      c3_y       lef_y[U3_BAO_BATCH_VUS * 32],
                      c3_y*      lcn_y,
                      c3_y       sib_y[U3_BAO_MAX_SIBS * 32],
                      c3_y*      scn_y);

/* u3_blob_part_path(): format temp staging path inside blob tmp directory.
**   returns c3n if [cap_i] is too small.
*/
c3_o
u3_blob_part_path(u3_blob* lob_u, c3_d id_d, c3_c* out_c, size_t cap_i);

/* u3_blob_commit_verified(): commit a VU-verified staging file durably.
**
**   trust boundary: callers must have already verified every VU written into
**   [par_c] against [lef_y]. verifies the tree root of [lef_y] == [rot_y]
**   and fstat(par_c) == [len_d], then publishes [par_c] into cas/ without
**   re-hashing payload bytes. leaves [par_c] intact on validation or
**   pre-rename failure.
*/
c3_o
u3_blob_commit_verified(u3_blob*    lob_u,
                        const c3_c* par_c,
                        const c3_y  rot_y[32],
                        c3_d        len_d,
                        const c3_y* lef_y,
                        size_t      num_i);

/* U3_BLOB_GC_GRACE: blobs newer than this survive gc unreferenced, so an
**   upload outlives the gap before the poke that stores its handle.
*/
#define U3_BLOB_GC_GRACE  (24ULL * 60ULL * 60ULL)

/* u3_blob_gc_sweep(): offline mark-and-sweep across cas/, bao/, and pin/.
**
**   a blob is live if a surviving event-log record references it, or if
**   its handle [%blob type len root] appears as that exact noun in the
**   kernel state. apps must keep the handle itself: a root kept alone,
**   as text, or inside a jammed atom does not keep its blob.
*/
c3_o
u3_blob_gc_sweep(u3_blob*           lob_u,
                 const c3_y*        liv_y,
                 size_t             cnt_i,
                 c3_o               dry_o,
                 c3_d               grace_sec_d,
                 u3_blob_gc_report* out_rep_u);

/* u3_blob_hex_bytes(): format [len_i] bytes as [2 * len_i] lowercase hex chars.
*/
void
u3_blob_hex_bytes(const c3_y* bin_y, size_t len_i, c3_c* out_c);

/* u3_blob_unhex_bytes(): parse [2 * len_i] hex chars into [len_i] bytes.
*/
c3_o
u3_blob_unhex_bytes(const c3_c* hex_c, c3_y* out_y, size_t len_i);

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
