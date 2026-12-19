/// @file

#ifndef U3_VERE_BLOB_BAO_H
#define U3_VERE_BLOB_BAO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define U3_BAO_VU_SIZE 65536u

int  u3_bao_pread_all(int fd, void* buf, size_t len, uint64_t off);
int  u3_bao_write_all(int fd, const void* buf, size_t len);

void u3_bao_vu_cv(const uint8_t* data, size_t len, uint64_t vu_idx,
                  bool is_root, uint8_t out_cv[32]);

void u3_bao_build_tree(const uint8_t* leaf_cvs, size_t n_units,
                       uint8_t* out_pairs, uint8_t out_root[32]);

bool u3_bao_verify_cvs(int bao_fd, const uint8_t* bao_mem,
                       size_t bao_mem_len, size_t n_units,
                       const uint8_t root[32], size_t vu0, size_t vu1,
                       uint8_t* out_cvs);

#endif
