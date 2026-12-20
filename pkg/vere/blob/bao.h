/// @file

#ifndef U3_VERE_BLOB_BAO_H
#define U3_VERE_BLOB_BAO_H

#include "c3/c3.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define U3_BAO_VU_SIZE 65536u

/* u3_bao_pread_all(): read exact [len_i] bytes at [off_d].
**   returns 0 on success, or negative -errno / -EIO on short read or error.
*/
c3_i
u3_bao_pread_all(c3_i fd_i, void* buf_v, size_t len_i, c3_d off_d);

/* u3_bao_pwrite_all(): write exact [len_i] bytes at [off_d], retrying EINTR.
**   returns 0 on success, or negative -errno / -EIO on failure.
*/
c3_i
u3_bao_pwrite_all(c3_i fd_i, const void* buf_v, size_t len_i, c3_d off_d);

/* u3_bao_write_all(): write exact [len_i] bytes sequentially, retrying EINTR.
**   returns 0 on success, or negative -errno / -EIO on failure.
*/
c3_i
u3_bao_write_all(c3_i fd_i, const void* buf_v, size_t len_i);

/* u3_bao_vu_cv(): compute 32-byte BLAKE3 chaining value for 64 KiB VU [vu_d].
*/
void
u3_bao_vu_cv(const c3_y* dat_y, size_t len_i, c3_d vu_d,
             bool rot_t, c3_y out_y[32]);

/* u3_bao_build_tree(): build Bao parent pairs [par_y] and root [rot_y] from leaves.
*/
void
u3_bao_build_tree(const c3_y* lef_y, size_t num_i,
                  c3_y* par_y, c3_y rot_y[32]);

/* u3_bao_verify_cvs(): verify leaf CVs [vu0_i..vu1_i] against [rot_y].
**   returns true on valid proof, false on mismatch or read error.
*/
bool
u3_bao_verify_cvs(c3_i bfd_i, const c3_y* mem_y,
                  size_t mem_i, size_t num_i,
                  const c3_y rot_y[32], size_t vu0_i, size_t vu1_i,
                  c3_y* out_y);

#endif
