/// @file

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "blob.h"
#include "blob/bao.h"
#include "noun.h"
#include "vere.h"
#ifndef U3_OS_windows
#include <signal.h>
#include <sys/mman.h>
#endif

extern void urcrypt_blake3_hash(size_t   message_length,
                                uint8_t* message,
                                uint8_t  key[32],
                                uint8_t  flags,
                                size_t   out_length,
                                uint8_t* out);

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
#ifndef O_BINARY
#define O_BINARY 0
#endif

#define CHECK(expr) do { \
  if ( !(expr) ) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
    exit(1); \
  } \
} while ( 0 )

static const uint8_t _B3_IV_BYTES[32] = {
  0x67, 0xe6, 0x09, 0x6a, 0x85, 0xae, 0x67, 0xbb,
  0x72, 0xf3, 0x6e, 0x3c, 0x3a, 0xf5, 0x4f, 0xa5,
  0x7f, 0x52, 0x0e, 0x51, 0x8c, 0x68, 0x05, 0x9b,
  0xab, 0xd9, 0x83, 0x1f, 0x19, 0xcd, 0xe0, 0x5b
};

static void
_ref_blake3(const c3_y* buf, size_t len, c3_y out[32])
{
  uint8_t iv[32];
  memcpy(iv, _B3_IV_BYTES, 32);
  urcrypt_blake3_hash(len, (uint8_t*)buf, iv, 0, 32, out);
}

static void
_fill_pat(c3_y* buf, size_t len, uint64_t seed, uint64_t off)
{
  size_t pos = 0;
  while ( pos < len ) {
    uint64_t w = (off + pos) >> 3;
    uint64_t z = (seed ^ (w * 0x9e3779b97f4a7c15ULL)) + 0x9e3779b97f4a7c15ULL;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    z = z ^ (z >> 31);
    size_t sub  = (off + pos) & 7u;
    size_t take = 8u - sub;
    if ( take > len - pos ) take = len - pos;
    memcpy(buf + pos, ((const c3_y*)&z) + sub, take);
    pos += take;
  }
}

/* _rm_rf(): remove [pax_c] and everything under it, following no links.
**   windows won't remove a read-only file, so each is made writable first.
*/
static void
_rm_rf(const char* pax_c)
{
  DIR*           dir_u;
  struct dirent* ent_u;
  char           sub_c[2048];

#ifndef U3_OS_windows
  struct stat buf_u;
  if ( (0 == lstat(pax_c, &buf_u)) && S_ISLNK(buf_u.st_mode) ) {
    remove(pax_c);
    return;
  }
#endif

  if ( !(dir_u = opendir(pax_c)) ) {
    chmod(pax_c, 0644);
    remove(pax_c);
    return;
  }

  while ( (ent_u = readdir(dir_u)) ) {
    if ( strcmp(ent_u->d_name, ".") && strcmp(ent_u->d_name, "..") ) {
      snprintf(sub_c, sizeof(sub_c), "%s/%s", pax_c, ent_u->d_name);
      _rm_rf(sub_c);
    }
  }

  closedir(dir_u);
  rmdir(pax_c);
}

/* _mode_holds(): c3y if mode bits can keep this process out of a
**   directory. root ignores them, and chmod() on windows cannot.
*/
static c3_o
_mode_holds(void)
{
#ifdef U3_OS_windows
  return c3n;
#else
  return ( 0 != geteuid() ) ? c3y : c3n;
#endif
}

static void
_flip_file_bit(const char* path, off_t off, c3_y mask)
{
  chmod(path, 0644);
  int fd = open(path, O_RDWR | O_BINARY);
  CHECK(fd >= 0);
  c3_y b = 0;
  CHECK(1 == pread(fd, &b, 1, off));
  b ^= mask;
  CHECK(1 == pwrite(fd, &b, 1, off));
  close(fd);
}

/* _test_blake3_bao_and_stream(): test Bao Merkle roots, streaming, and roles.
*/
static void
_test_blake3_bao_and_stream(const char* root)
{
  //  guard: 0-unit tree build and overly-long path open must fail safely
  //
  {
    uint8_t dummy[32] = {0};
    u3_bao_build_tree(NULL, 0, NULL, dummy);

    char huge[700];
    memset(huge, 'a', sizeof(huge) - 1);
    huge[sizeof(huge) - 1] = '\0';
    CHECK(NULL == u3_blob_open(huge, "mars"));
  }

  char dir[512];
  snprintf(dir, sizeof(dir), "%s/t1", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars");
  CHECK(lob_u);

  const size_t sizes[] = {
    0, 1, 63, 64, 1023, 1024, 1025, 7 * 1024, 11 * 1024 + 55, 65535, 65536, 65537,
    2 * 65536 + 7 * 1024, 2 * 65536 + 1, 3 * 65536, 5 * 65536 + 7, 7 * 65536,
    9 * 65536 + 13, 17 * 65536, 33 * 65536 + 5, 65 * 65536 + 19
  };

  for ( size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++ ) {
    size_t len = sizes[i];
    c3_y*  buf = c3_malloc(len ? len : 1);
    _fill_pat(buf, len, 0x100 + i, 0);

    c3_y ref[32], got[32];
    _ref_blake3(buf, len, ref);
    CHECK(c3y == u3_blob_put_bytes(lob_u, buf, len, got));
    CHECK(0 == memcmp(ref, got, 32));

    c3_d stored_len = 0;
    CHECK(c3y == u3_blob_has(lob_u, got, &stored_len));
    CHECK(stored_len == len);

    c3_y* rbuf = c3_malloc(len ? len : 1);
    CHECK(c3y == u3_blob_read_range(lob_u, got, 0, rbuf, len));
    if ( len ) CHECK(0 == memcmp(buf, rbuf, len));

    if ( len > 100 ) {
      size_t step = (len > 65536) ? 65536 : (len / 2);
      for ( size_t off = 0; off < len; off += step ) {
        size_t o2 = (off + 17 < len) ? (off + 17) : off;
        size_t rl = (len - o2 > 4096) ? 4096 : (len - o2);
        CHECK(c3y == u3_blob_read_range(lob_u, got, o2, rbuf, rl));
        CHECK(0 == memcmp(buf + o2, rbuf, rl));
      }
    }

    u3_blob_wtr* wtr_u = u3_blob_wtr_open(lob_u);
    CHECK(wtr_u);
    size_t pos = 0;
    while ( pos < len ) {
      size_t step = (pos % 3 == 0) ? 4099 : ((pos % 3 == 1) ? 70001 : 17);
      if ( step > len - pos ) step = len - pos;
      CHECK(c3y == u3_blob_wtr_write(wtr_u, buf + pos, step));
      pos += step;
    }
    c3_y srot[32];
    c3_d slen = 0;
    CHECK(c3y == u3_blob_wtr_done(wtr_u, srot, &slen));
    CHECK(slen == len);
    CHECK(0 == memcmp(ref, srot, 32));

    c3_free(buf);
    c3_free(rbuf);
  }

  //  2 MiB all-zero file preserves exact length
  //
  {
    size_t zlen = 2 * 1024 * 1024;
    c3_y*  zbuf = c3_calloc(zlen);
    c3_y   zrot[32], zref[32];
    _ref_blake3(zbuf, zlen, zref);
    CHECK(c3y == u3_blob_put_bytes(lob_u, zbuf, zlen, zrot));
    CHECK(0 == memcmp(zrot, zref, 32));
    c3_d gl = 0;
    CHECK(c3y == u3_blob_has(lob_u, zrot, &gl) && gl == zlen);
    c3_free(zbuf);
  }

  //  <= 64 KiB blobs write no bao/ sidecar
  //
  {
    c3_y sml[1024], srot[32];
    _fill_pat(sml, sizeof(sml), 0x3333, 0);
    CHECK(c3y == u3_blob_put_bytes(lob_u, sml, sizeof(sml), srot));
    char hex[65], bao_p[768];
    u3_blob_hex(srot, hex);
    snprintf(bao_p, sizeof(bao_p), "%s/bao/%.2s/%.2s/%s", dir, hex, hex + 2, hex);
    struct stat bsb;
    CHECK(0 != stat(bao_p, &bsb));
  }

  //  cross-role interop: king writes, mars reads immediately via cas/
  //
  {
    u3_blob* king_u = u3_blob_open(dir, "king");
    CHECK(king_u);
    c3_y* small = c3_malloc(80000);
    c3_y* big   = c3_malloc(400000);
    _fill_pat(small, 80000, 0xaaaa, 0);
    _fill_pat(big, 400000, 0xbbbb, 0);
    c3_y r1[32], r2[32];
    CHECK(c3y == u3_blob_put_bytes(king_u, small, 80000, r1));
    CHECK(c3y == u3_blob_put_bytes(king_u, big, 400000, r2));

    c3_y* chk1 = c3_malloc(80000);
    c3_y* chk2 = c3_malloc(400000);
    CHECK(c3y == u3_blob_read_range(lob_u, r1, 0, chk1, 80000));
    CHECK(0 == memcmp(small, chk1, 80000));
    CHECK(c3y == u3_blob_read_range(lob_u, r2, 0, chk2, 400000));
    CHECK(0 == memcmp(big, chk2, 400000));
    c3_free(small); c3_free(big); c3_free(chk1); c3_free(chk2);
    u3_blob_close(king_u);
  }

  u3_blob_close(lob_u);
  printf("  [PASS] BLAKE3 Bao Merkle, streaming, all-zero, cross-role\n");
}

/* _test_bao_tamper_and_bitrot(): test bao/ auto-heal and payload corruption.
*/
static void
_test_bao_tamper_and_bitrot(const char* root)
{
  char dir[512];
  snprintf(dir, sizeof(dir), "%s/t_bao", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars");
  CHECK(lob_u);

  //  non-power-of-2 tree: 8 VUs, 7 pairs = 448 B bao sidecar
  //
  size_t flen = 7 * 65536 + 123;
  c3_y*  fbuf = c3_malloc(flen);
  _fill_pat(fbuf, flen, 0x9999, 0);
  c3_y frot[32];
  CHECK(c3y == u3_blob_put_bytes(lob_u, fbuf, flen, frot));

  char hex[65], cas_p[768], bao_p[768];
  u3_blob_hex(frot, hex);
  snprintf(cas_p, sizeof(cas_p), "%s/cas/%.2s/%.2s/%s", dir, hex, hex + 2, hex);
  snprintf(bao_p, sizeof(bao_p), "%s/bao/%.2s/%.2s/%s", dir, hex, hex + 2, hex);

  c3_y out[4096];
  struct stat sb;

  //  corrupt root pair in bao/ and verify auto-heal from cas/
  //
  _flip_file_bit(bao_p, 0, 0x01);
  CHECK(c3y == u3_blob_read_range(lob_u, frot, 3 * 65536 + 50, out, 4096));
  CHECK(0 == memcmp(out, fbuf + 3 * 65536 + 50, 4096));

  //  corrupt internal pair in bao/ and verify auto-heal
  //
  _flip_file_bit(bao_p, 200, 0x80);
  CHECK(c3y == u3_blob_read_range(lob_u, frot, 6 * 65536, out, 4096));
  CHECK(0 == memcmp(out, fbuf + 6 * 65536, 4096));

  //  truncate bao/ and verify auto-heal restores 448 B
  //
  CHECK(0 == truncate(bao_p, 17));
  CHECK(c3y == u3_blob_read_range(lob_u, frot, 100000, out, 4096));
  CHECK(0 == memcmp(out, fbuf + 100000, 4096));
  CHECK((0 == stat(bao_p, &sb)) && (sb.st_size == 7 * 64));

  //  delete bao/ and verify auto-heal recreates the sidecar
  //
  CHECK(0 == unlink(bao_p));
  CHECK(c3y == u3_blob_read_range(lob_u, frot, 200000, out, 4096));
  CHECK(0 == memcmp(out, fbuf + 200000, 4096));
  CHECK((0 == stat(bao_p, &sb)) && (sb.st_size == 7 * 64));

  //  corrupt cas/ payload and verify read fails
  //
  _flip_file_bit(cas_p, 100000, 0x01);
  CHECK(c3n == u3_blob_read_range(lob_u, frot, 98304, out, 4096));

  //  corrupt both bao/ and cas/ and verify read fails
  //
  _flip_file_bit(bao_p, 0, 0xFF);
  CHECK(c3n == u3_blob_read_range(lob_u, frot, 0, out, 4096));

  c3_free(fbuf);
  u3_blob_close(lob_u);
  printf("  [PASS] Bao Merkle tamper/truncate/delete auto-heal and payload corruption\n");
}

/* _test_boot_tmp_orphan_sweep(): test boot orphan tmp/ cleanup per role.
*/
static void
_test_boot_tmp_orphan_sweep(const char* root)
{
  char dir[512];
  snprintf(dir, sizeof(dir), "%s/t_crash", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars");
  CHECK(lob_u);

  c3_y  roots[20][32];
  c3_y* buf = c3_malloc(32768);
  for ( int i = 0; i < 20; i++ ) {
    _fill_pat(buf, 32768, 0x400 + i, 0);
    CHECK(c3y == u3_blob_put_bytes(lob_u, buf, 32768, roots[i]));
  }
  u3_blob_close(lob_u);

  //  leave orphan staging files in tmp/: mars boot must remove mars_ only
  //
  char orph_m[768], orph_k[768];
  snprintf(orph_m, sizeof(orph_m), "%s/tmp/mars_orphan_999.dat", dir);
  snprintf(orph_k, sizeof(orph_k), "%s/tmp/king_live_999.dat", dir);

  int ofd = open(orph_m, O_WRONLY | O_CREAT | O_EXCL | O_BINARY, 0644);
  CHECK(ofd >= 0);
  CHECK(4 == write(ofd, "dead", 4));
  close(ofd);
  ofd = open(orph_k, O_WRONLY | O_CREAT | O_EXCL | O_BINARY, 0644);
  CHECK(ofd >= 0);
  CHECK(4 == write(ofd, "live", 4));
  close(ofd);

  lob_u = u3_blob_open(dir, "mars");
  CHECK(lob_u);
  struct stat sb;
  CHECK(0 != stat(orph_m, &sb));
  CHECK(0 == stat(orph_k, &sb));

  c3_y* rbuf = c3_malloc(32768);
  for ( int i = 0; i < 20; i++ ) {
    _fill_pat(buf, 32768, 0x400 + i, 0);
    CHECK(c3y == u3_blob_read_range(lob_u, roots[i], 0, rbuf, 32768));
    CHECK(0 == memcmp(buf, rbuf, 32768));
  }

  c3_free(buf);
  c3_free(rbuf);
  u3_blob_close(lob_u);
  printf("  [PASS] Boot tmp/ orphan sweep isolated by role\n");
}

static c3_o
_fail_put_cb(void* ctx_v, const c3_y* byt_y, c3_d len_d, c3_y rot_y[32])
{
  (void)ctx_v; (void)byt_y; (void)len_d; (void)rot_y;
  return c3n;
}

/* _test_thin_log_and_fuzz(): test thin-log jam/cue, caps, and blot parsing.
*/
static void
_test_thin_log_and_fuzz(const char* root)
{
  char dir[512];
  snprintf(dir, sizeof(dir), "%s/t2", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars");
  CHECK(lob_u);

  //  small event (< 256 KiB) matches standard jam byte-for-byte
  //
  {
    u3_noun smol = u3nt(u3i_string("hello"), u3i_chub(123456), u3i_string("world"));
    c3_d  l_std = 0, l_thin = 0;
    c3_y *b_std = 0, *b_thin = 0;
    u3s_jam_xeno(smol, &l_std, &b_std);
    u3s_jam_xeno_thin(smol, U3_BLOB_THIN_INLINE, u3_blob_thin_put_cb, lob_u, &l_thin, &b_thin);
    CHECK(l_std == l_thin);
    CHECK(0 == memcmp(b_std, b_thin, (size_t)l_std));
    CHECK(0 == u3s_thin_extract_refs(l_thin, b_thin, NULL));

    u3_weak cued = u3s_cue_xeno_thin(l_thin, b_thin, U3_BLOB_INFLATE_CAP,
                                     u3_blob_thin_get_cb, lob_u);
    CHECK(u3_none != cued);
    CHECK(c3y == u3r_sing(smol, cued));
    u3z(smol); u3z(cued);
    c3_free(b_std); c3_free(b_thin);
  }

  //  large event with duplicate atom, exact cap, fallback, and missing blob
  //
  {
    size_t sz1 = 1024 * 1024;
    size_t sz2 = 2 * 1024 * 1024 + 77;
    c3_y*  p1  = c3_malloc(sz1);
    c3_y*  p2  = c3_malloc(sz2);
    _fill_pat(p1, sz1, 0x1111, 0);
    _fill_pat(p2, sz2, 0x2222, 0);
    p1[sz1 - 1] = 0x7f;
    p2[sz2 - 1] = 0x55;

    u3_atom a1 = u3i_bytes((c3_w)sz1, p1);
    u3_atom a2 = u3i_bytes((c3_w)sz2, p2);
    u3_noun eve = u3nq(u3i_string("http-put"), u3k(a1), u3k(a2), u3k(a1));
    c3_h    mug_orig = u3r_mug(eve);

    c3_d  l_thin = 0;
    c3_y* b_thin = 0;
    u3s_jam_xeno_thin(eve, U3_BLOB_THIN_INLINE, u3_blob_thin_put_cb, lob_u, &l_thin, &b_thin);
    CHECK(b_thin != 0 && (c3y == u3s_is_thin(l_thin, b_thin)) && l_thin < 256);

    u3s_blob_ref* refs = 0;
    c3_w cnt = u3s_thin_extract_refs(l_thin, b_thin, &refs);
    CHECK(cnt == 2 && refs[0].len_d == sz1 && refs[1].len_d == sz2);

    CHECK(u3_none == u3s_cue_xeno(l_thin, b_thin));

    u3_weak cued = u3s_cue_xeno_thin(l_thin, b_thin, U3_BLOB_INFLATE_CAP,
                                     u3_blob_thin_get_cb, lob_u);
    CHECK(u3_none != cued && c3y == u3r_sing(eve, cued) && mug_orig == u3r_mug(cued));
    u3_weak cued_exact = u3s_cue_xeno_thin(l_thin, b_thin, sz2, u3_blob_thin_get_cb, lob_u);
    CHECK(u3_none != cued_exact && c3y == u3r_sing(eve, cued_exact));
    u3z(cued_exact);

    CHECK(u3_none == u3s_cue_xeno_thin(l_thin, b_thin, sz2 - 1, u3_blob_thin_get_cb, lob_u));
    CHECK(c3n == u3_blob_thin_get_cb(NULL, refs[0].rot_y, refs[0].len_d, p1));
    CHECK(c3n == u3_blob_thin_get_cb(lob_u, refs[0].rot_y, refs[0].len_d - 1, p1));

    {
      c3_d  l0 = 0, ln = 0, lf = 99;
      c3_y *b0 = 0, *bn = 0, *bf = (c3_y*)1;
      CHECK(0 != u3s_jam_xeno_thin(a1, 0, u3_blob_thin_put_cb, lob_u, &l0, &b0));
      CHECK(b0 && (c3n == u3s_is_thin(l0, b0)));
      CHECK(0 != u3s_jam_xeno_thin(a1, U3_BLOB_THIN_INLINE, NULL, lob_u, &ln, &bn));
      CHECK(bn && (c3n == u3s_is_thin(ln, bn)) && l0 == ln && 0 == memcmp(b0, bn, (size_t)l0));
      CHECK(0 == u3s_jam_xeno_thin(a1, U3_BLOB_THIN_INLINE, _fail_put_cb, lob_u, &lf, &bf));
      CHECK(lf == 0 && bf == NULL);
      c3_free(b0); c3_free(bn);
    }

    u3_blob_gc_report rep = {0};
    CHECK(c3y == u3_blob_gc_sweep(lob_u, NULL, 0, c3n, 0, &rep));
    CHECK(rep.cas_dead_d >= 2);
    CHECK(u3_none == u3s_cue_xeno_thin(l_thin, b_thin, U3_BLOB_INFLATE_CAP,
                                       u3_blob_thin_get_cb, lob_u));

    c3_free(refs); c3_free(b_thin); c3_free(p1); c3_free(p2);
    u3z(a1); u3z(a2); u3z(eve); u3z(cued);
  }

  //  cumulative per-event inflation cap (2 * cap_d)
  //
  {
    size_t sz = 300 * 1024;
    c3_y* b1 = c3_malloc(sz); _fill_pat(b1, sz, 0x71, 0); b1[sz - 1] = 0x11;
    c3_y* b2 = c3_malloc(sz); _fill_pat(b2, sz, 0x72, 0); b2[sz - 1] = 0x22;
    c3_y* b3 = c3_malloc(sz); _fill_pat(b3, sz, 0x73, 0); b3[sz - 1] = 0x33;
    u3_noun e3 = u3nt(u3i_bytes((c3_w)sz, b1), u3i_bytes((c3_w)sz, b2), u3i_bytes((c3_w)sz, b3));
    c3_d lt = 0; c3_y* bt = 0;
    u3s_jam_xeno_thin(e3, U3_BLOB_THIN_INLINE, u3_blob_thin_put_cb, lob_u, &lt, &bt);
    CHECK(bt && (c3y == u3s_is_thin(lt, bt)));

    u3_noun e2 = u3nc(u3i_bytes((c3_w)sz, b1), u3i_bytes((c3_w)sz, b2));
    c3_d lt2 = 0; c3_y* bt2 = 0;
    u3s_jam_xeno_thin(e2, U3_BLOB_THIN_INLINE, u3_blob_thin_put_cb, lob_u, &lt2, &bt2);
    CHECK(bt2 && (c3y == u3s_is_thin(lt2, bt2)));
    u3_weak ok2 = u3s_cue_xeno_thin(lt2, bt2, sz, u3_blob_thin_get_cb, lob_u);
    CHECK(u3_none != ok2 && c3y == u3r_sing(e2, ok2));
    u3z(ok2); u3z(e2); c3_free(bt2);

    u3_weak ok = u3s_cue_xeno_thin(lt, bt, 450 * 1024, u3_blob_thin_get_cb, lob_u);
    CHECK(u3_none != ok && c3y == u3r_sing(e3, ok));
    CHECK(u3_none == u3s_cue_xeno_thin(lt, bt, 400 * 1024, u3_blob_thin_get_cb, lob_u));
    u3z(ok); u3z(e3); c3_free(bt); c3_free(b1); c3_free(b2); c3_free(b3);
  }

  //  bare large atom at bit 0
  //
  {
    size_t sz = 300 * 1024;
    c3_y*  p  = c3_malloc(sz);
    _fill_pat(p, sz, 0x3333, 0);
    p[sz - 1] = 0x42;
    u3_atom a = u3i_bytes((c3_w)sz, p);
    c3_d  lt = 0; c3_y* bt = 0;
    u3s_jam_xeno_thin(a, U3_BLOB_THIN_INLINE, u3_blob_thin_put_cb, lob_u, &lt, &bt);
    CHECK(bt && (c3y == u3s_is_thin(lt, bt)) && lt < 128);
    u3_weak c = u3s_cue_xeno_thin(lt, bt, U3_BLOB_INFLATE_CAP, u3_blob_thin_get_cb, lob_u);
    CHECK(u3_none != c && c3y == u3r_sing(a, c));
    u3z(a); u3z(c); c3_free(bt); c3_free(p);
  }

  //  malformed thin-log headers, non-canonical trailing zeros, and OOB slot
  //
  {
    const c3_y f1[] = { 0xFF };
    CHECK(u3_none == u3s_cue_xeno_thin(sizeof(f1), f1, U3_BLOB_INFLATE_CAP, u3_blob_thin_get_cb, lob_u));
    const c3_y f1b[6] = { 0xFF, 0x01, 0x01, 0x00, 0x00, 0x00 };
    CHECK(0 == u3s_thin_extract_refs(sizeof(f1b), f1b, NULL));
    CHECK(u3_none == u3s_cue_xeno_thin(sizeof(f1b), f1b, U3_BLOB_INFLATE_CAP, u3_blob_thin_get_cb, lob_u));
    const c3_y f2[] = { 0xFF, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00 };
    CHECK(u3_none == u3s_cue_xeno_thin(sizeof(f2), f2, U3_BLOB_INFLATE_CAP, u3_blob_thin_get_cb, lob_u));
    const c3_y f3[] = { 0xFF, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00 };
    CHECK(0 == u3s_thin_extract_refs(sizeof(f3), f3, NULL));
    CHECK(u3_none == u3s_cue_xeno_thin(sizeof(f3), f3, U3_BLOB_INFLATE_CAP, u3_blob_thin_get_cb, lob_u));
    const c3_y f4[] = { 0xFF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00 };
    CHECK(0 == u3s_thin_extract_refs(sizeof(f4), f4, NULL));
    CHECK(u3_none == u3s_cue_xeno_thin(sizeof(f4), f4, U3_BLOB_INFLATE_CAP, u3_blob_thin_get_cb, lob_u));

    c3_y f5[46] = { 0xFF, 0x01, 0x01 };
    f5[38] = 0x10;
    CHECK(0 == u3s_thin_extract_refs(sizeof(f5), f5, NULL));
    CHECK(u3_none == u3s_cue_xeno_thin(sizeof(f5), f5, U3_BLOB_INFLATE_CAP, u3_blob_thin_get_cb, lob_u));

    c3_y f6[48] = { 0xFF, 0x01, 0x01 };
    CHECK(0 == u3s_thin_extract_refs(sizeof(f6), f6, NULL));
    CHECK(u3_none == u3s_cue_xeno_thin(sizeof(f6), f6, U3_BLOB_INFLATE_CAP, u3_blob_thin_get_cb, lob_u));

    c3_y zbuf[1024];
    memset(zbuf, 0x42, sizeof(zbuf));
    zbuf[1023] = 0x00;
    c3_y zrot[32];
    CHECK(c3y == u3_blob_put_bytes(lob_u, zbuf, 1024, zrot));
    c3_y f7[48] = { 0xFF, 0x01, 0x01 };
    memcpy(f7 + 6, zrot, 32);
    f7[39] = 0x04;
    f7[46] = 0x07;
    CHECK(u3_none == u3s_cue_xeno_thin(sizeof(f7), f7, U3_BLOB_INFLATE_CAP, u3_blob_thin_get_cb, lob_u));

    {
      c3_y gbuf[1024], gbuf2[1024];
      memset(gbuf, 0x55, sizeof(gbuf));
      memset(gbuf2, 0x66, sizeof(gbuf2));
      u3_noun pair2 = u3nc(u3i_bytes(1024, gbuf), u3i_bytes(1024, gbuf2));
      c3_d l2 = 0; c3_y* b2 = 0;
      u3s_jam_xeno_thin(pair2, 512, u3_blob_thin_put_cb, lob_u, &l2, &b2);
      CHECK(b2 && b2[0] == 0xFFu && b2[2] == 2);

      //  truncate ref table to 1 entry so jam payload references slot 1 == ref_w
      //
      c3_d  lbad = 6 + 40 + (l2 - (6 + 80));
      c3_y* bbad = c3_malloc((size_t)lbad);
      memcpy(bbad, b2, 6 + 40);
      bbad[2] = 1;
      memcpy(bbad + 6 + 40, b2 + 6 + 80, (size_t)(l2 - (6 + 80)));
      CHECK(u3_none == u3s_cue_xeno_thin(lbad, bbad, U3_BLOB_INFLATE_CAP, u3_blob_thin_get_cb, lob_u));
      c3_free(bbad); c3_free(b2); u3z(pair2);
    }
  }

  //  tagged blot handle [%blob type len root] parsing and rejections
  //
  {
    c3_y rot[32], rot_out[32];
    _fill_pat(rot, 32, 0x5555, 0);
    rot[31] = 0x00;
    u3_noun mime_t = u3nt(u3i_string("video"), u3i_string("mp4"), u3_nul);
    u3_noun blot   = u3nq(c3__blob, mime_t, u3i_chub(5000000000ULL), u3i_bytes(32, rot));
    c3_d    len_out = 0;
    CHECK(c3y == u3_blob_parse_blot(blot, &len_out, rot_out));
    CHECK(len_out == 5000000000ULL && 0 == memcmp(rot, rot_out, 32));

    rot[31] = 0xFF;
    u3_noun blot32 = u3nq(c3__blob, u3_nul, 0, u3i_bytes(32, rot));
    CHECK(c3y == u3_blob_parse_blot(blot32, &len_out, rot_out) &&
          len_out == 0 && 0 == memcmp(rot, rot_out, 32));

    u3_noun fake_octs = u3nc(100, 12345);
    u3_noun bad_tag   = u3nq(u3i_string("bloa"), u3_nul, 10, 0);
    u3_noun bad_3tup  = u3nt(c3__blob, u3_nul, 10);
    u3_noun bad_cellr = u3nq(c3__blob, u3_nul, 10, u3nc(1, 2));
    c3_y big33[33]; memset(big33, 0x77, 33);
    u3_noun bad_root33 = u3nq(c3__blob, u3_nul, 10, u3i_bytes(33, big33));
    c3_y big9[9]; memset(big9, 0x11, 9);
    u3_noun bad_len65 = u3nq(c3__blob, u3_nul, u3i_bytes(9, big9), 0);
    CHECK(c3n == u3_blob_parse_blot(fake_octs, NULL, NULL));
    CHECK(c3n == u3_blob_parse_blot(bad_tag, NULL, NULL));
    CHECK(c3n == u3_blob_parse_blot(bad_3tup, NULL, NULL));
    CHECK(c3n == u3_blob_parse_blot(bad_cellr, NULL, NULL));
    CHECK(c3n == u3_blob_parse_blot(bad_root33, NULL, NULL));
    CHECK(c3n == u3_blob_parse_blot(bad_len65, NULL, NULL));
    u3z(blot); u3z(blot32); u3z(fake_octs); u3z(bad_tag);
    u3z(bad_3tup); u3z(bad_cellr); u3z(bad_root33); u3z(bad_len65);
  }

  u3_blob_close(lob_u);
  printf("  [PASS] Thin-log jam/cue, inflation caps, malformed headers, and blot handles\n");
}

/* _test_range_parser_edge_cases(): test HTTP Range header parsing and overflow.
*/
static void
_test_range_parser_edge_cases(void)
{
  c3_d s = 0, e = 0;
  CHECK(-1 == u3_http_parse_range("bytes=0-0", 9, 0, &s, &e));
  CHECK(-1 == u3_http_parse_range("bytes=-1", 8, 0, &s, &e));
  CHECK( 1 == u3_http_parse_range("bytes=0-0", 9, 1, &s, &e) && s == 0 && e == 0);
  CHECK( 1 == u3_http_parse_range("bytes=0-", 8, 1, &s, &e)  && s == 0 && e == 0);
  CHECK( 1 == u3_http_parse_range("bytes=-1", 8, 1, &s, &e)  && s == 0 && e == 0);
  CHECK(-1 == u3_http_parse_range("bytes=1-1", 9, 1, &s, &e));
  CHECK( 1 == u3_http_parse_range("bytes=0-4095", 12, 100000, &s, &e) && s == 0 && e == 4095);
  CHECK( 1 == u3_http_parse_range("bytes=99000-100000", 18, 100000, &s, &e) && s == 99000 && e == 99999);
  CHECK( 1 == u3_http_parse_range("bytes=99000-200000", 18, 100000, &s, &e) && s == 99000 && e == 99999);
  CHECK( 1 == u3_http_parse_range("bytes=-500", 10, 100000, &s, &e) && s == 99500 && e == 99999);
  CHECK( 1 == u3_http_parse_range("bytes=-9999999", 14, 1000, &s, &e) && s == 0 && e == 999);
  CHECK(-1 == u3_http_parse_range("bytes=99999999999999999999-", 27, 1000, &s, &e));
  CHECK(-1 == u3_http_parse_range("bytes=0-18446744073709551616", 28, 1000, &s, &e));
  CHECK(-1 == u3_http_parse_range("bytes=-18446744073709551616", 27, 1000, &s, &e));
  CHECK(-1 == u3_http_parse_range("bytes=-0", 8, 1000, &s, &e));
  CHECK(-1 == u3_http_parse_range("bytes=50-20", 11, 1000, &s, &e));
  CHECK( 0 == u3_http_parse_range("bytes=-", 7, 1000, &s, &e));
  CHECK( 0 == u3_http_parse_range("bytes=0-1,2-3", 13, 1000, &s, &e));
  CHECK( 0 == u3_http_parse_range("items=0-5", 9, 1000, &s, &e));
  CHECK( 0 == u3_http_parse_range("bytes=", 6, 1000, &s, &e));
  CHECK( 0 == u3_http_parse_range("bytes=abc-def", 13, 1000, &s, &e));
  printf("  [PASS] HTTP Range parser edge cases and uint64 overflow protection\n");
}

#ifndef U3_OS_windows
static uint8_t*             g_prot_base   = NULL;
static size_t               g_prot_len    = 0;
static size_t               g_prot_pg     = 4096;
static volatile sig_atomic_t g_prot_faults = 0;

static void
_prot_segv_handler(int sig_i, siginfo_t* inf_u, void* uct_v)
{
  (void)sig_i;
  (void)uct_v;
  uintptr_t addr = (uintptr_t)inf_u->si_addr;
  uintptr_t base = (uintptr_t)g_prot_base;
  if ( g_prot_base && (addr >= base) && (addr < base + g_prot_len) ) {
    uintptr_t page = addr & ~(uintptr_t)(g_prot_pg - 1);
    if ( 0 == mprotect((void*)page, g_prot_pg, PROT_READ | PROT_WRITE) ) {
      g_prot_faults++;
      return;
    }
  }
  _exit(139);
}

/* _test_read_range_into_protected_pages(): verify pread never touches dst_y.
*/
static void
_test_read_range_into_protected_pages(const char* root)
{
  char dir[512];
  snprintf(dir, sizeof(dir), "%s/prot_loom", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars");
  CHECK(lob_u != NULL);

  const size_t sz  = 256 * 1024;
  uint8_t*     src = c3_malloc(sz);
  for ( size_t i = 0; i < sz; i++ ) {
    src[i] = (uint8_t)((i * 73 + 19) & 0xff);
  }
  c3_y rot[32];
  CHECK(c3y == u3_blob_put_bytes(lob_u, src, sz, rot));

  long pg = sysconf(_SC_PAGESIZE);
  g_prot_pg = (pg > 0) ? (size_t)pg : 4096;

  void* map = mmap(NULL, sz, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  CHECK(MAP_FAILED != map);
  CHECK(0 == mprotect(map, sz, PROT_READ));

  g_prot_base   = (uint8_t*)map;
  g_prot_len    = sz;
  g_prot_faults = 0;

  struct sigaction sa_u, old_segv;
#ifdef SIGBUS
  struct sigaction old_bus;
#endif
  memset(&sa_u, 0, sizeof(sa_u));
  sa_u.sa_sigaction = _prot_segv_handler;
  sa_u.sa_flags     = SA_SIGINFO;
  CHECK(0 == sigaction(SIGSEGV, &sa_u, &old_segv));
#ifdef SIGBUS
  CHECK(0 == sigaction(SIGBUS, &sa_u, &old_bus));
#endif

  //  aligned full-VU read into write-protected pages mimicking a live loom.
  //  pread into [map] would fail with EFAULT instead of firing SIGSEGV/SIGBUS.
  //
  c3_o ok_o = u3_blob_read_range(lob_u, rot, 0, (c3_y*)map, sz);

#ifdef SIGBUS
  CHECK(0 == sigaction(SIGBUS, &old_bus, NULL));
#endif
  CHECK(0 == sigaction(SIGSEGV, &old_segv, NULL));
  g_prot_base = NULL;
  g_prot_len  = 0;

  CHECK(c3y == ok_o);
  CHECK(g_prot_faults > 0);
  CHECK(0 == memcmp(map, src, sz));
  CHECK(0 == munmap(map, sz));

  //  also verify a corrupted VU does not overwrite [dst_y] before failing
  //
  c3_c hex[65];
  u3_blob_hex(rot, hex);
  char cas_p[768];
  snprintf(cas_p, sizeof(cas_p), "%s/cas/%.2s/%.2s/%s", dir, hex, hex + 2, hex);
  int fd = open(cas_p, O_RDWR);
  CHECK(fd >= 0);
  uint8_t flip = src[0] ^ 0xff;
  CHECK(1 == pwrite(fd, &flip, 1, 0));
  close(fd);

  uint8_t* dst = c3_malloc(sz);
  memset(dst, 0xCC, sz);
  CHECK(c3n == u3_blob_read_range(lob_u, rot, 0, dst, sz));
  CHECK(0xCC == dst[0]);
  CHECK(0xCC == dst[U3_BAO_VU_SIZE - 1]);

  c3_free(dst);
  c3_free(src);
  u3_blob_close(lob_u);
  printf("  [PASS] Protected-page read_range (loom EFAULT guard, %d faults)\n",
         (int)g_prot_faults);
}
#endif

/* _test_gc_and_grace(): test dry-run, grace, clock skew, and 0-byte live blob.
*/
static void
_test_gc_and_grace(const char* root)
{
  char dir[512];
  snprintf(dir, sizeof(dir), "%s/t_gcex", root);

  u3_blob* mars_u = u3_blob_open(dir, "mars");
  u3_blob* king_u = u3_blob_open(dir, "king");
  CHECK(mars_u && king_u);

  c3_y* big = c3_malloc(80 * 1024);
  c3_y* sml = c3_malloc(16 * 1024);
  c3_y* chk = c3_malloc(80 * 1024);

  c3_y m_cas[2][32], k_cas[2][32], m_sml[2][32], k_sml[2][32];
  for ( int i = 0; i < 2; i++ ) {
    _fill_pat(big, 80 * 1024, 0x10 + i, 0);
    CHECK(c3y == u3_blob_put_bytes(mars_u, big, 80 * 1024, m_cas[i]));
    _fill_pat(big, 80 * 1024, 0x20 + i, 0);
    CHECK(c3y == u3_blob_put_bytes(king_u, big, 80 * 1024, k_cas[i]));
    _fill_pat(sml, 16 * 1024, 0x30 + i, 0);
    CHECK(c3y == u3_blob_put_bytes(mars_u, sml, 16 * 1024, m_sml[i]));
    _fill_pat(sml, 16 * 1024, 0x40 + i, 0);
    CHECK(c3y == u3_blob_put_bytes(king_u, sml, 16 * 1024, k_sml[i]));
  }
  u3_blob_close(king_u);

  c3_y live[4][32];
  memcpy(live[0], m_cas[0], 32);
  memcpy(live[1], k_cas[0], 32);
  memcpy(live[2], m_sml[0], 32);
  memcpy(live[3], k_sml[0], 32);

  //  dry-run reports counts and deletes nothing
  //
  u3_blob_gc_report rep = {0};
  CHECK(c3y == u3_blob_gc_sweep(mars_u, (const c3_y*)live, 4, c3y, 0, &rep));
  CHECK(rep.cas_live_d == 4 && rep.cas_dead_d == 4);
  CHECK(c3y == u3_blob_has(mars_u, m_cas[1], NULL));
  CHECK(c3y == u3_blob_has(mars_u, k_sml[1], NULL));

  //  grace protects fresh and future-mtime (clock-skew) blobs
  //
  {
    char hex[65], cas_p[768];
    u3_blob_hex(m_cas[1], hex);
    snprintf(cas_p, sizeof(cas_p), "%s/cas/%.2s/%.2s/%s", dir, hex, hex + 2, hex);
    struct timeval tv[2] = { { time(NULL) + 3600, 0 }, { time(NULL) + 3600, 0 } };
    CHECK(0 == utimes(cas_p, tv));
    memset(&rep, 0, sizeof(rep));
    CHECK(c3y == u3_blob_gc_sweep(mars_u, (const c3_y*)live, 4, c3n, 60, &rep));
    CHECK(rep.cas_dead_d == 0);
    CHECK(c3y == u3_blob_has(mars_u, m_cas[1], NULL));
  }

  //  full sweep deletes unreferenced blobs and keeps live ones
  //
  memset(&rep, 0, sizeof(rep));
  CHECK(c3y == u3_blob_gc_sweep(mars_u, (const c3_y*)live, 4, c3n, 0, &rep));
  CHECK(rep.cas_live_d == 4 && rep.cas_dead_d == 4);
  for ( int i = 0; i < 4; i++ ) CHECK(c3y == u3_blob_has(mars_u, live[i], NULL));
  CHECK(c3n == u3_blob_has(mars_u, m_cas[1], NULL));
  CHECK(c3n == u3_blob_has(mars_u, k_cas[1], NULL));
  CHECK(c3n == u3_blob_has(mars_u, m_sml[1], NULL));
  CHECK(c3n == u3_blob_has(mars_u, k_sml[1], NULL));

  _fill_pat(big, 80 * 1024, 0x10, 0);
  CHECK(c3y == u3_blob_read_range(mars_u, m_cas[0], 0, chk, 80 * 1024) &&
        0 == memcmp(big, chk, 80 * 1024));
  _fill_pat(sml, 16 * 1024, 0x40, 0);
  CHECK(c3y == u3_blob_read_range(mars_u, k_sml[0], 0, chk, 16 * 1024) &&
        0 == memcmp(sml, chk, 16 * 1024));

  //  live 0-byte blob survives gc
  //
  {
    c3_y r0[32], tmp[16];
    CHECK(c3y == u3_blob_put_bytes(mars_u, NULL, 0, r0));
    u3_blob_gc_report r_zero = {0};
    CHECK(c3y == u3_blob_gc_sweep(mars_u, r0, 1, c3n, 0, &r_zero));
    c3_d zl = 99;
    CHECK(c3y == u3_blob_has(mars_u, r0, &zl) && zl == 0);
    CHECK(c3y == u3_blob_read_range(mars_u, r0, 0, tmp, 0));
  }

  c3_free(big); c3_free(sml); c3_free(chk);
  u3_blob_close(mars_u);
  printf("  [PASS] GC dry-run, grace/skew, 0-byte survival, and multi-role sweep\n");
}

static uint64_t
_xorshift(uint64_t* s)
{
  uint64_t x = *s;
  x ^= x << 13; x ^= x >> 7; x ^= x << 17;
  *s = x;
  return x;
}

static u3_noun
_gen_fuzz_noun(uint64_t* rng, int depth, u3_atom* pool, int pool_n, int* has_big)
{
  uint64_t r = _xorshift(rng);
  if ( depth <= 0 || (r % 5 == 0) ) {
    switch ( r % 6 ) {
      case 0: return (u3_noun)(r & 0xFFFFu);
      case 1: return u3i_chub(r);
      case 2:
        *has_big = 1;
        return u3k(pool[r % (uint64_t)pool_n]);
      case 3: {
        size_t sz = 4094 + (size_t)((r >> 8) % 5);
        if ( sz >= 4096 ) *has_big = 1;
        c3_y* b = c3_malloc(sz);
        _fill_pat(b, sz, r, 0);
        b[sz - 1] = (c3_y)(1 + (r & 0x7Eu));
        u3_atom a = u3i_bytes((c3_w)sz, b);
        c3_free(b);
        return a;
      }
      default: {
        size_t sz = 1 + (size_t)((r >> 12) % 64);
        c3_y* b = c3_malloc(sz);
        _fill_pat(b, sz, r, 0);
        u3_atom a = u3i_bytes((c3_w)sz, b);
        c3_free(b);
        return a;
      }
    }
  }
  u3_noun h = _gen_fuzz_noun(rng, depth - 1, pool, pool_n, has_big);
  u3_noun t = (r % 7 == 0) ? u3k(h) : _gen_fuzz_noun(rng, depth - 1, pool, pool_n, has_big);
  return u3nc(h, t);
}

/* _test_seeded_noun_dag_differential_fuzz(): random DAG thin-log roundtrip.
*/
static void
_test_seeded_noun_dag_differential_fuzz(const char* root)
{
  int      deep = (getenv("BLOB_TEST_FUZZ") != NULL);
  uint64_t seed = 0x20261219cafeULL;
  if ( getenv("FUZZ_SEED") ) seed = strtoull(getenv("FUZZ_SEED"), NULL, 0);
  uint64_t rng = seed;

  char dir[512];
  snprintf(dir, sizeof(dir), "%s/t_dag_fuzz", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars");
  CHECK(lob_u);

  const c3_d   THR = 4096;
  u3_atom      pool[6];
  const size_t psz[6] = { 4096, 4097, 8192, 12345, 70000, 131073 };
  for ( int i = 0; i < 6; i++ ) {
    c3_y* b = c3_malloc(psz[i]);
    _fill_pat(b, psz[i], 0x7700 + i, 0);
    b[psz[i] - 1] = (c3_y)(0x10 + i);
    pool[i] = u3i_bytes((c3_w)psz[i], b);
    c3_free(b);
  }

  int  n_dags      = deep ? 800 : 80;
  c3_w open_before = u3a_open(u3R);
  for ( int i = 0; i < n_dags; i++ ) {
    int     has_big  = 0;
    u3_noun n        = _gen_fuzz_noun(&rng, 4, pool, 6, &has_big);
    c3_h    orig_mug = u3r_mug(n);

    c3_d  l_std = 0, l_thin = 0;
    c3_y *b_std = 0, *b_thin = 0;
    u3s_jam_xeno(n, &l_std, &b_std);
    u3s_jam_xeno_thin(n, THR, u3_blob_thin_put_cb, lob_u, &l_thin, &b_thin);
    if ( !b_thin ) {
      fprintf(stderr, "FAIL dag fuzz seed=0x%" PRIx64 " iter=%d: NULL b_thin\n",
              seed, i);
      exit(1);
    }
    if ( !has_big ) {
      CHECK(l_std == l_thin && 0 == memcmp(b_std, b_thin, (size_t)l_std));
      CHECK(0 == u3s_thin_extract_refs(l_thin, b_thin, NULL));
    }
    else {
      CHECK(c3y == u3s_is_thin(l_thin, b_thin));
      CHECK(u3_none == u3s_cue_xeno(l_thin, b_thin));
      u3s_blob_ref* refs = 0;
      c3_w rc = u3s_thin_extract_refs(l_thin, b_thin, &refs);
      CHECK(rc >= 1);
      c3_free(refs);
    }

    u3_weak cued = u3s_cue_xeno_thin(l_thin, b_thin, 4 * 1024 * 1024,
                                     u3_blob_thin_get_cb, lob_u);
    if ( (u3_none == cued) || (c3n == u3r_sing(n, cued)) || (orig_mug != u3r_mug(cued)) ) {
      fprintf(stderr, "FAIL dag fuzz seed=0x%" PRIx64 " iter=%d has_big=%d\n",
              seed, i, has_big);
      exit(1);
    }
    u3z(cued);
    u3z(n);
    c3_free(b_std);
    c3_free(b_thin);
  }
  c3_w open_after = u3a_open(u3R);
  CHECK(open_after == open_before);
  for ( int i = 0; i < 6; i++ ) u3z(pool[i]);

  u3_blob_close(lob_u);
  printf("  [PASS] Seeded noun DAG differential thin-log fuzz (%d DAGs, 0 leaks)\n",
         n_dags);
}

/* _test_thin_log_mutation_fuzz_and_leak(): bit-flip thin-log records for leaks.
*/
static void
_test_thin_log_mutation_fuzz_and_leak(const char* root)
{
  char dir[512];
  snprintf(dir, sizeof(dir), "%s/t_fuzz", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars");
  CHECK(lob_u);

  size_t sz = 300 * 1024;
  c3_y*  p  = c3_malloc(sz);
  _fill_pat(p, sz, 0xfeedface, 0);
  p[sz - 1] = 0x5a;
  u3_atom a = u3i_bytes((c3_w)sz, p);
  u3_noun eve = u3nt(u3i_string("fuzz"), u3k(a), u3k(a));
  c3_d  lt = 0; c3_y* bt = 0;
  u3s_jam_xeno_thin(eve, U3_BLOB_THIN_INLINE, u3_blob_thin_put_cb, lob_u, &lt, &bt);
  CHECK(bt && lt > 46 && (c3y == u3s_is_thin(lt, bt)));
  u3z(a); u3z(eve); c3_free(p);

  int      n_iters     = (getenv("BLOB_TEST_FUZZ") != NULL) ? 100000 : 25000;
  c3_w     open_before = u3a_open(u3R);
  uint64_t rng         = 0x123456789abcdef0ULL;
  c3_y*    mut         = c3_malloc((size_t)lt + 64);

  for ( int iter = 0; iter < n_iters; iter++ ) {
    rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
    size_t mlen = (iter % 5 == 0) ? (size_t)(rng % (lt + 1)) : (size_t)lt;
    memcpy(mut, bt, mlen);
    int flips = 1 + (int)(rng & 3u);
    for ( int f = 0; f < flips && mlen > 0; f++ ) {
      rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
      size_t pos = (size_t)(rng % mlen);
      if ( (iter % 7 != 0) && (pos < 2) ) pos = (mlen > 2) ? (2 + (pos % (mlen - 2))) : pos;
      mut[pos] ^= (c3_y)(1u << (rng & 7u));
    }
    u3s_blob_ref* refs = 0;
    (void)u3s_thin_extract_refs(mlen, mut, &refs);
    c3_free(refs);

    u3_weak res = u3s_cue_xeno_thin(mlen, mut, 512 * 1024, u3_blob_thin_get_cb, lob_u);
    if ( u3_none != res ) {
      u3z(res);
    }
  }
  c3_w open_after = u3a_open(u3R);
  CHECK(open_before == open_after);

  c3_free(mut);
  c3_free(bt);
  u3_blob_close(lob_u);
  printf("  [PASS] %d-iter mutated thin-log fuzzing (0 crashes, 0 leaks)\n", n_iters);
}

typedef struct {
  u3_blob*      lob_u;
  int           tid;
  volatile int* errs;
} _rw_ctx_t;

static void
_rw_worker(void* arg)
{
  _rw_ctx_t* rc   = arg;
  c3_y*      buf  = c3_malloc(65536);
  c3_y*      rbuf = c3_malloc(65536);

  for ( int i = 0; i < 120; i++ ) {
    uint64_t seed = (i % 2 == 0) ? (uint64_t)(i % 16)
                                 : (uint64_t)(5000 + rc->tid * 1000 + i);
    size_t   len  = (i % 4 == 0) ? 65536 : 16384;
    _fill_pat(buf, len, seed, 0);
    c3_y rot[32];
    if ( c3n == u3_blob_put_bytes(rc->lob_u, buf, len, rot) ) {
      __sync_fetch_and_add(rc->errs, 1);
      continue;
    }
    if ( (c3n == u3_blob_read_range(rc->lob_u, rot, 0, rbuf, len)) ||
         (0 != memcmp(buf, rbuf, len)) )
    {
      __sync_fetch_and_add(rc->errs, 1);
    }
  }
  c3_free(buf);
  c3_free(rbuf);
}

/* _test_concurrent_rw(): concurrent multi-thread puts and verified reads.
*/
static void
_test_concurrent_rw(const char* root)
{
  char dir[512];
  snprintf(dir, sizeof(dir), "%s/t3", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars");
  CHECK(lob_u);

  volatile int errs = 0;
  _rw_ctx_t    wctx[4];
  uv_thread_t  wth[4];

  for ( int i = 0; i < 4; i++ ) {
    wctx[i] = (_rw_ctx_t){ .lob_u = lob_u, .tid = i, .errs = &errs };
    CHECK(0 == uv_thread_create(&wth[i], _rw_worker, &wctx[i]));
  }
  for ( int i = 0; i < 4; i++ ) CHECK(0 == uv_thread_join(&wth[i]));
  CHECK(0 == errs);

  u3_blob_close(lob_u);
  printf("  [PASS] Concurrent multi-thread puts and verified reads (4T, 0 errors)\n");
}

/* _test_disk_replays_atom_above_inflate_cap(): an event etch accepts, sift
**   must read back. the log is trusted local data, and a refusal here means
**   a pier that cannot replay.
*/
static void
_test_disk_replays_atom_above_inflate_cap(const char* root)
{
  char dir[512];
  snprintf(dir, sizeof(dir), "%s/cap", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars");
  CHECK(lob_u);

  u3_disk log_u;
  memset(&log_u, 0, sizeof(log_u));
  log_u.lob_u = lob_u;
  log_u.epv_h = U3E_VER3;

  size_t sz = (size_t)U3_BLOB_INFLATE_CAP + 4096;
  c3_y*  p  = c3_malloc(sz);
  _fill_pat(p, sz, 0xcafe, 0);
  p[sz - 1] = 0x5a;

  u3_noun eve = u3nc(u3i_string("into"), u3i_bytes((c3_w)sz, p));
  c3_free(p);

  c3_y*  dat_y = 0;
  size_t len_i = u3_disk_etch(&log_u, eve, 0, &dat_y);
  CHECK(c3y == u3s_is_thin(len_i - 4, dat_y + 4));

  c3_h    mug_h = 0;
  u3_noun job   = u3_none;
  CHECK(c3y == u3_disk_sift(&log_u, len_i, dat_y, &mug_h, &job));
  CHECK(c3y == u3r_sing(eve, job));

  u3z(job);
  u3z(eve);
  c3_free(dat_y);
  u3_blob_close(lob_u);
  printf("  [PASS] Disk etch/sift replays an atom above U3_BLOB_INFLATE_CAP\n");
}

/* _epoc_file(): write [ver_c] as the epoch version of [epo_c].
*/
static void
_epoc_file(const char* epo_c, const char* ver_c)
{
  char  pat_c[768];
  FILE* fil_f;

  mkdir(epo_c, 0755);
  snprintf(pat_c, sizeof(pat_c), "%s/epoc.txt", epo_c);
  CHECK(fil_f = fopen(pat_c, "w"));
  CHECK(0 < fprintf(fil_f, "%s", ver_c));
  CHECK(0 == fclose(fil_f));
}

/* _epoc_is(): c3y if the epoch version of [epo_c] reads [ver_c].
*/
static c3_o
_epoc_is(const char* epo_c, const char* ver_c)
{
  char   pat_c[768];
  char   buf_c[16] = {0};
  FILE*  fil_f;
  size_t red_i;

  snprintf(pat_c, sizeof(pat_c), "%s/epoc.txt", epo_c);
  if ( !(fil_f = fopen(pat_c, "r")) ) {
    return c3n;
  }
  red_i = fread(buf_c, 1, sizeof(buf_c) - 1, fil_f);
  fclose(fil_f);
  return ( (strlen(ver_c) == red_i) && !memcmp(buf_c, ver_c, red_i) )
         ? c3y : c3n;
}

/* _etch_check(): etch [eve], check the record's form, read it back.
*/
static void
_etch_check(u3_disk* log_u, u3_noun eve, c3_o thn_o)
{
  c3_y*   dat_y = 0;
  size_t  len_i = u3_disk_etch(log_u, eve, 0, &dat_y);
  c3_h    mug_h = 0;
  u3_noun job   = u3_none;

  CHECK(thn_o == u3s_is_thin(len_i - 4, dat_y + 4));
  CHECK(c3y == u3_disk_sift(log_u, len_i, dat_y, &mug_h, &job));
  CHECK(c3y == u3r_sing(eve, job));
  u3z(job);
  c3_free(dat_y);
}

/* _test_etch_upgrades_epoch_on_first_thin(): a new epoch is v2, so the
**   runtimes before thin records can still load it. the first thin record
**   declares the epoch v3 on disk before it is written, while a v1 epoch,
**   --no-migrate, or a failed declaration keeps the record inline.
*/
static void
_test_etch_upgrades_epoch_on_first_thin(const char* root)
{
  char dir[512], com[512], ep7[640], tmp[700];
  snprintf(dir, sizeof(dir), "%s/epv", root);
  snprintf(com, sizeof(com), "%s/epv-log", root);
  snprintf(ep7, sizeof(ep7), "%s/0i7", com);
  mkdir(com, 0755);
  _epoc_file(ep7, "2");

  u3_blob* lob_u = u3_blob_open(dir, "mars");
  CHECK(lob_u);

  u3_dire com_u;
  memset(&com_u, 0, sizeof(com_u));
  com_u.pax_c = com;

  u3_disk log_u;
  memset(&log_u, 0, sizeof(log_u));
  log_u.lob_u = lob_u;
  log_u.com_u = &com_u;
  log_u.epo_d = 7;
  log_u.epv_h = U3E_VER2;

  size_t sz = 512 * 1024;
  c3_y*  p  = c3_malloc(sz);
  _fill_pat(p, sz, 0xe9, 0);
  p[sz - 1] = 0x33;
  u3_noun big = u3nc(u3i_string("into"), u3i_bytes((c3_w)sz, p));
  u3_noun sml = u3nc(u3i_string("into"), u3i_bytes(4096, p));
  c3_free(p);

  //  small events leave a v2 epoch alone
  //
  _etch_check(&log_u, sml, c3n);
  CHECK(U3E_VER2 == log_u.epv_h);
  CHECK(c3y == _epoc_is(ep7, "2"));

  //  a v1 epoch is never declared v3
  //
  log_u.epv_h = U3E_VER1;
  _etch_check(&log_u, big, c3n);
  CHECK(U3E_VER1 == log_u.epv_h);
  CHECK(c3y == _epoc_is(ep7, "2"));

  //  --no-migrate keeps a v2 epoch inline even for a large atom
  //
  log_u.epv_h = U3E_VER2;
  u3C.wag_h |= u3o_no_migrate;
  _etch_check(&log_u, big, c3n);
  CHECK(U3E_VER2 == log_u.epv_h);
  CHECK(c3y == _epoc_is(ep7, "2"));
  u3C.wag_h &= ~u3o_no_migrate;

  //  the first thin record declares v3, the rest find it declared
  //
  _etch_check(&log_u, big, c3y);
  CHECK(U3E_VER3 == log_u.epv_h);
  CHECK(c3y == _epoc_is(ep7, "3"));
  snprintf(tmp, sizeof(tmp), "%s/epoc.tmp", ep7);
  CHECK(0 != access(tmp, F_OK));
  _etch_check(&log_u, big, c3y);
  _etch_check(&log_u, sml, c3n);
  CHECK(c3y == _epoc_is(ep7, "3"));

  //  an epoch that cannot be declared v3 takes the event inline
  //
  if ( c3y == _mode_holds() ) {
    char ep8[640];
    snprintf(ep8, sizeof(ep8), "%s/0i8", com);
    _epoc_file(ep8, "2");
    CHECK(0 == chmod(ep8, 0500));
    log_u.epo_d = 8;
    log_u.epv_h = U3E_VER2;
    _etch_check(&log_u, big, c3n);
    CHECK(U3E_VER2 == log_u.epv_h);
    CHECK(c3y == _epoc_is(ep8, "2"));
    CHECK(0 == chmod(ep8, 0755));
  }

  u3z(big);
  u3z(sml);
  u3_blob_close(lob_u);
  printf("  [PASS] Etch declares a v2 epoch v3 before its first thin record\n");
}

/* _test_etch_inline_when_put_fails(): a blob store that cannot take a put
**   (full disk, EIO) must not kill mars. etch writes the event inline.
*/
static void
_test_etch_inline_when_put_fails(const char* root)
{
  if ( c3n == _mode_holds() ) {
    printf("  [SKIP] Etch writes inline when the blob store cannot take a put (no mode bits)\n");
    return;
  }

  char dir[512], tmpd[768];
  snprintf(dir, sizeof(dir), "%s/putfail", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars");
  CHECK(lob_u);
  snprintf(tmpd, sizeof(tmpd), "%s/tmp", dir);
  CHECK(0 == chmod(tmpd, 0500));

  u3_disk log_u;
  memset(&log_u, 0, sizeof(log_u));
  log_u.lob_u = lob_u;
  log_u.epv_h = U3E_VER3;

  size_t sz = 512 * 1024;
  c3_y*  p  = c3_malloc(sz);
  _fill_pat(p, sz, 0xf1, 0);
  p[sz - 1] = 0x44;
  u3_noun eve = u3nc(u3i_string("into"), u3i_bytes((c3_w)sz, p));
  c3_free(p);

  c3_y*  dat_y = 0;
  size_t len_i = u3_disk_etch(&log_u, eve, 0, &dat_y);
  CHECK(c3n == u3s_is_thin(len_i - 4, dat_y + 4));

  c3_h    mug_h = 0;
  u3_noun job   = u3_none;
  CHECK(c3y == u3_disk_sift(&log_u, len_i, dat_y, &mug_h, &job));
  CHECK(c3y == u3r_sing(eve, job));

  chmod(tmpd, 0755);
  u3z(job);
  u3z(eve);
  c3_free(dat_y);
  u3_blob_close(lob_u);
  printf("  [PASS] Etch writes inline when the blob store cannot take a put\n");
}

/* _test_upload_stops_at_free_space_floor(): an upload must not take the
**   disk below the floor, or lmdb cannot commit and the ship halts.
*/
static void
_test_upload_stops_at_free_space_floor(const char* root)
{
  char dir[512];
  snprintf(dir, sizeof(dir), "%s/floor", root);
  u3_blob* lob_u = u3_blob_open(dir, "king");
  CHECK(lob_u);

  c3_d hug_d = UINT64_MAX >> 1;  //  above any real free space
  c3_y buf[1 << 20];
  _fill_pat(buf, sizeof(buf), 0xd0, 0);

  //  refused at open
  //
  u3_blob_set_floor(lob_u, hug_d);
  CHECK(0 == u3_blob_wtr_open(lob_u));

  //  refused mid-stream, by the time 64 MiB more has been written
  //
  u3_blob_set_floor(lob_u, 0);
  u3_blob_wtr* wtr_u = u3_blob_wtr_open(lob_u);
  CHECK(wtr_u);
  CHECK(c3y == u3_blob_wtr_write(wtr_u, buf, sizeof(buf)));
  u3_blob_set_floor(lob_u, hug_d);

  c3_o ok_o = c3y;
  for ( c3_w i_w = 0; (c3y == ok_o) && (i_w < 64); i_w++ ) {
    ok_o = u3_blob_wtr_write(wtr_u, buf, sizeof(buf));
  }
  CHECK(c3n == ok_o);

  u3_blob_wtr_abort(wtr_u);
  u3_blob_close(lob_u);
  printf("  [PASS] Uploads stop at the free-space floor\n");
}

/* _test_put_fails_when_dir_fsync_fails(): a put the log will depend on must
**   not report success unless every directory entry it made is fsynced.
**   a mode-0300 directory can be written into but not opened for fsync,
**   so it stands in for a directory whose fsync fails.
*/
static void
_test_put_fails_when_dir_fsync_fails(const char* root)
{
  if ( c3n == _mode_holds() ) {
    printf("  [SKIP] Puts fail when a directory they changed cannot be fsynced (no mode bits)\n");
    return;
  }

  char dir[512], hex[65], p1[768], p2[768];
  c3_y rot[32];

  //  (a) new cas/xx/yy: its parent cas/xx must be fsynced
  //
  {
    snprintf(dir, sizeof(dir), "%s/fs_a", root);
    u3_blob* lob_u = u3_blob_open(dir, "mars");
    CHECK(lob_u);

    size_t sz  = 3 * 1024 * 1024;
    c3_y*  buf = c3_malloc(sz);
    _fill_pat(buf, sz, 0xa1, 0);
    _ref_blake3(buf, sz, rot);
    u3_blob_hex(rot, hex);

    snprintf(p1, sizeof(p1), "%s/cas/%.2s", dir, hex);
    CHECK(0 == mkdir(p1, 0300));
    CHECK(c3n == u3_blob_put_bytes(lob_u, buf, sz, rot));
    chmod(p1, 0755);

    c3_free(buf);
    u3_blob_close(lob_u);
  }

  //  (b) existing cas/xx/yy: the leaf must be fsynced after the rename
  //
  {
    snprintf(dir, sizeof(dir), "%s/fs_b", root);
    u3_blob* lob_u = u3_blob_open(dir, "mars");
    CHECK(lob_u);

    size_t sz  = 3 * 1024 * 1024;
    c3_y*  buf = c3_malloc(sz);
    _fill_pat(buf, sz, 0xb2, 0);
    _ref_blake3(buf, sz, rot);
    u3_blob_hex(rot, hex);

    snprintf(p1, sizeof(p1), "%s/cas/%.2s", dir, hex);
    snprintf(p2, sizeof(p2), "%s/cas/%.2s/%.2s", dir, hex, hex + 2);
    CHECK(0 == mkdir(p1, 0755));
    CHECK(0 == mkdir(p2, 0300));
    CHECK(c3n == u3_blob_put_bytes(lob_u, buf, sz, rot));
    chmod(p2, 0755);

    c3_free(buf);
    u3_blob_close(lob_u);
  }

  printf("  [PASS] Puts fail when a directory they changed cannot be fsynced\n");
}

/* _test_thin_probe_before_slab(): corrupt manifest len_d must return u3_none
**   via probe without allocating a giant slab or bailing on the home road.
*/
static void
_test_thin_probe_before_slab(const char* root)
{
  char dir[512];
  snprintf(dir, sizeof(dir), "%s/probe", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars");
  CHECK(lob_u);

  size_t sz = 512 * 1024;
  c3_y*  p  = c3_malloc(sz);
  _fill_pat(p, sz, 0x9999, 0);
  p[sz - 1] = 0x77;
  u3_noun eve = u3nc(u3i_string("probe"), u3i_bytes((c3_w)sz, p));
  c3_free(p);

  c3_d  lt = 0;
  c3_y* bt = 0;
  CHECK(0 != u3s_jam_xeno_thin(eve, 256 * 1024, u3_blob_thin_put_cb, lob_u,
                               &lt, &bt));
  CHECK(lt > 46);

  //  corrupt manifest ref[0].len_d to 1 GiB (larger than the test loom) and
  //  cue with cap_d == 0 (replay mode). must fail cleanly with u3_none.
  //
  c3_y* mut = c3_malloc((size_t)lt);
  memcpy(mut, bt, (size_t)lt);
  c3_d huge_d = 1ULL << 30;
  c3_etch_chub(mut + 6 + 32, huge_d);
  CHECK(u3_none == u3s_cue_xeno_thin(lt, mut, 0, u3_blob_thin_get_cb, lob_u));

  //  verify NULL-out probe directly on u3_blob_thin_get_cb
  //
  u3s_blob_ref* refs = 0;
  c3_w cnt = u3s_thin_extract_refs(lt, bt, &refs);
  CHECK(1 == cnt);
  CHECK(c3y == u3_blob_thin_get_cb(lob_u, refs[0].rot_y, refs[0].len_d, NULL));
  CHECK(c3n == u3_blob_thin_get_cb(lob_u, refs[0].rot_y, huge_d, NULL));

  //  verify u3_bao_pwrite_all roundtrip
  //
  char pf[768];
  snprintf(pf, sizeof(pf), "%s/tmp/pwrite_test.dat", dir);
  int fd = open(pf, O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC | O_BINARY, 0644);
  CHECK(fd >= 0);
  c3_y wbuf[128], rbuf[128];
  _fill_pat(wbuf, sizeof(wbuf), 0x42, 0);
  CHECK(0 == u3_bao_pwrite_all(fd, wbuf, sizeof(wbuf), 64));
  CHECK(0 == u3_bao_pread_all(fd, rbuf, sizeof(rbuf), 64));
  CHECK(0 == memcmp(wbuf, rbuf, sizeof(wbuf)));
  close(fd);
  unlink(pf);

  c3_free(refs);
  c3_free(mut);
  c3_free(bt);
  u3z(eve);
  u3_blob_close(lob_u);
  printf("  [PASS] Thin cue probes blob before slab alloc + pwrite_all\n");
}

/* _test_gc_traversal_and_orphan_bao(): verify .. cannot escape cas/ and
**   orphan bao/ sidecars without a cas/ payload are swept by gc.
*/
static void
_test_gc_traversal_and_orphan_bao(const char* root)
{
  char dir[512], out1[768], out2[768];
  snprintf(dir, sizeof(dir), "%s/gchyg", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars");
  CHECK(lob_u);

  const char* h64 =
      "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
  snprintf(out1, sizeof(out1), "%s/%s", dir, h64);
  snprintf(out2, sizeof(out2), "%s/%s", root, h64);
  int fd = open(out1, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_BINARY, 0644);
  CHECK(fd >= 0);
  CHECK(4 == write(fd, "keep", 4));
  close(fd);
  fd = open(out2, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_BINARY, 0644);
  CHECK(fd >= 0);
  CHECK(4 == write(fd, "keep", 4));
  close(fd);

  //  store a 2-VU blob so bao/ sidecar exists, then unlink only cas/ to leave
  //  an orphan bao/ sidecar for gc to reap
  //
  size_t sz  = 2 * 65536;
  c3_y*  dat = c3_malloc(sz);
  c3_y   rot[32];
  _fill_pat(dat, sz, 0x71, 0);
  CHECK(c3y == u3_blob_put_bytes(lob_u, dat, sz, rot));
  c3_free(dat);

  char hex[65], cas_p[768], bao_p[768];
  u3_blob_hex(rot, hex);
  snprintf(cas_p, sizeof(cas_p), "%s/cas/%.2s/%.2s/%s", dir, hex, hex + 2, hex);
  snprintf(bao_p, sizeof(bao_p), "%s/bao/%.2s/%.2s/%s", dir, hex, hex + 2, hex);
  struct stat sb;
  CHECK(0 == stat(bao_p, &sb));
  CHECK(0 == unlink(cas_p));

  u3_blob_gc_report rep;
  CHECK(c3y == u3_blob_gc_sweep(lob_u, NULL, 0, c3n, 0, &rep));
  CHECK(0 == stat(out1, &sb));
  CHECK(0 == stat(out2, &sb));
  CHECK(0 != stat(bao_p, &sb));

  unlink(out2);
  u3_blob_close(lob_u);
  printf("  [PASS] GC .. traversal guard and orphan bao/ sidecar sweep\n");
}

/* _test_bao_batch_proofs_and_verified_commit(): 8-VU batch proofs and commit.
*/
static void
_test_bao_batch_proofs_and_verified_commit(const char* root)
{
  char dir_src[512], dir_dst[512];
  snprintf(dir_src, sizeof(dir_src), "%s/batch-src", root);
  snprintf(dir_dst, sizeof(dir_dst), "%s/batch-dst", root);

  u3_blob* src_u = u3_blob_open(dir_src, "king");
  u3_blob* dst_u = u3_blob_open(dir_dst, "king");
  CHECK(src_u && dst_u);

  const size_t sizes[] = {
    0, 1, 1024, 65536, 65537, 524288, 524289,
    13 * 65536, 25 * 65536 + 1, 2 * 1024 * 1024, 41 * 65536 + 73
  };
  const size_t nsizes = sizeof(sizes) / sizeof(sizes[0]);

  uint8_t* batch_buf = c3_malloc(U3_BAO_BATCH_VUS * U3_BAO_VU_SIZE);

  for ( size_t si = 0; si < nsizes; si++ ) {
    size_t   len = sizes[si];
    uint8_t* dat = len ? c3_malloc(len) : NULL;
    for ( size_t i = 0; i < len; i++ ) {
      dat[i] = (uint8_t)((i * 131u + si * 17u + 3u) & 0xffu);
    }

    uint8_t rot[32];
    CHECK(c3y == u3_blob_put_bytes(src_u, dat, len, rot));

    size_t   nu        = len ? ((len + U3_BAO_VU_SIZE - 1) / U3_BAO_VU_SIZE) : 1;
    size_t   n_batches = (nu + U3_BAO_BATCH_VUS - 1) / U3_BAO_BATCH_VUS;
    uint8_t* all_cvs   = c3_calloc(nu * 32);

    char part_c[768];
    CHECK(c3n == u3_blob_part_path(dst_u, 100 + si, part_c, 4));
    CHECK(c3y == u3_blob_part_path(dst_u, 100 + si, part_c, sizeof(part_c)));
    int pfd = open(part_c, O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    CHECK(pfd >= 0);

    //  pull batches in reverse order to exercise out-of-order pwrite staging
    //
    for ( size_t bi = n_batches; bi-- > 0; ) {
      size_t  b    = bi;
      size_t  dlen = 0;
      uint8_t leaves[U3_BAO_BATCH_VUS * 32];
      uint8_t sibs[U3_BAO_MAX_SIBS * 32];
      uint8_t lcnt = 0, scnt = 0;

      CHECK(c3y == u3_blob_read_vu_batch(src_u, rot, len, (c3_h)b,
                                         batch_buf, &dlen,
                                         leaves, &lcnt, sibs, &scnt));
      CHECK(u3_bao_verify_batch_proof(nu, rot, b, leaves, lcnt, sibs, scnt));

      //  corrupt leaf, sibling, root, or counts must fail verification
      //
      leaves[0] ^= 0x01;
      CHECK(!u3_bao_verify_batch_proof(nu, rot, b, leaves, lcnt, sibs, scnt));
      leaves[0] ^= 0x01;
      if ( scnt > 0 ) {
        sibs[(size_t)(scnt - 1) * 32] ^= 0x80;
        CHECK(!u3_bao_verify_batch_proof(nu, rot, b, leaves, lcnt, sibs, scnt));
        sibs[(size_t)(scnt - 1) * 32] ^= 0x80;
        CHECK(!u3_bao_verify_batch_proof(nu, rot, b, leaves, lcnt, sibs, scnt - 1));
      }
      CHECK(!u3_bao_verify_batch_proof(nu, rot, b, leaves, lcnt + 1, sibs, scnt));
      CHECK(!u3_bao_verify_batch_proof(nu, NULL, b, leaves, lcnt, sibs, scnt));

      size_t vu0 = b * U3_BAO_BATCH_VUS;
      for ( size_t j = 0; j < lcnt; j++ ) {
        size_t  v    = vu0 + j;
        size_t  voff = j * U3_BAO_VU_SIZE;
        size_t  vlen = (dlen > voff)
                       ? c3_min(dlen - voff, (size_t)U3_BAO_VU_SIZE)
                       : 0;
        uint8_t cv[32];
        u3_bao_vu_cv(vlen ? (batch_buf + voff) : NULL, vlen, v, (1 == nu), cv);
        CHECK(0 == memcmp(cv, leaves + j * 32, 32));
        memcpy(all_cvs + v * 32, cv, 32);

        if ( vlen > 0 ) {
          CHECK(0 == u3_bao_pwrite_all(pfd, batch_buf + voff, vlen,
                                       (c3_d)v * U3_BAO_VU_SIZE));
        }
      }
    }
    close(pfd);

    //  tampered leaf CV must fail commit without deleting the staging file
    //
    all_cvs[0] ^= 0x40;
    CHECK(c3n == u3_blob_commit_verified(dst_u, part_c, rot, len, all_cvs, nu));
    CHECK(0 == access(part_c, F_OK));
    all_cvs[0] ^= 0x40;

    //  overflow and invalid-arg commit checks must fail cleanly
    //
    CHECK(c3n == u3_blob_commit_verified(dst_u, part_c, NULL, len, all_cvs, nu));
    CHECK(c3n == u3_blob_commit_verified(dst_u, part_c, rot, UINT64_MAX, all_cvs, 0));
    CHECK(c3n == u3_blob_commit_verified(dst_u, part_c, rot, UINT64_MAX, all_cvs, 1));
    CHECK(c3n == u3_blob_commit_verified(dst_u, "/nonexistent/blob.part",
                                         rot, len, all_cvs, nu));

    CHECK(c3n == u3_blob_has(dst_u, rot, NULL));
    CHECK(c3y == u3_blob_commit_verified(dst_u, part_c, rot, len, all_cvs, nu));

    //  delete bao/ sidecar on multi-VU blob and verify read_vu_batch heals it
    //
    if ( len > U3_BAO_VU_SIZE ) {
      char hex[65], bao_c[768];
      u3_blob_hex(rot, hex);
      snprintf(bao_c, sizeof(bao_c), "%s/bao/%.2s/%.2s/%s",
               dir_dst, hex, hex + 2, hex);
      unlink(bao_c);
      size_t  dlen = 0;
      uint8_t leaves[U3_BAO_BATCH_VUS * 32];
      uint8_t sibs[U3_BAO_MAX_SIBS * 32];
      uint8_t lcnt = 0, scnt = 0;
      CHECK(c3y == u3_blob_read_vu_batch(dst_u, rot, len, 0,
                                         batch_buf, &dlen,
                                         leaves, &lcnt, sibs, &scnt));
      CHECK(u3_bao_verify_batch_proof(nu, rot, 0, leaves, lcnt, sibs, scnt));
    }

    c3_d got_len = 999999;
    CHECK(c3y == u3_blob_has(dst_u, rot, &got_len));
    CHECK(got_len == len);

    if ( len > 0 ) {
      uint8_t* rbuf = c3_malloc(len);
      CHECK(c3y == u3_blob_read_range(dst_u, rot, 0, rbuf, len));
      CHECK(0 == memcmp(rbuf, dat, len));
      c3_free(rbuf);
    }

    c3_free(all_cvs);
    c3_free(dat);
  }

  //  variable-length hex roundtrip and malformed rejection
  //
  {
    const c3_y bin16[16] = {
      0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
      0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff
    };
    c3_c hex16[33];
    c3_y out16[16];
    u3_blob_hex_bytes(bin16, 16, hex16);
    CHECK(0 == strcmp(hex16, "00112233445566778899aabbccddeeff"));
    CHECK(c3y == u3_blob_unhex_bytes(hex16, out16, 16));
    CHECK(0 == memcmp(out16, bin16, 16));
    CHECK(c3n == u3_blob_unhex_bytes("0011", out16, 16));
    CHECK(c3n == u3_blob_unhex_bytes("00112233445566778899aabbccddeefg", out16, 16));
  }

  c3_free(batch_buf);
  u3_blob_close(src_u);
  u3_blob_close(dst_u);
  printf("  [PASS] Aligned 8-VU Bao batch proofs and direct verified commit (%zu sizes)\n",
         nsizes);
}

static void
_test_delete_and_log_pin(const char* root)
{
  char dir[512];
  snprintf(dir, sizeof(dir), "%s/del-pin", root);
  u3_blob* lob_u = u3_blob_open(dir, "king");
  CHECK(lob_u);

  //  1. unpinned PUT blob deletes cleanly, second delete is NOT_FOUND
  //
  size_t   la  = 200u * 1024u;
  uint8_t* ba  = c3_malloc(la);
  _fill_pat(ba, la, 0x1234, 0);
  c3_y rot_a[32];
  CHECK(c3y == u3_blob_put_bytes(lob_u, ba, la, rot_a));
  CHECK(c3y == u3_blob_has(lob_u, rot_a, NULL));
  CHECK(U3_BLOB_DEL_OK == u3_blob_delete(lob_u, rot_a));
  CHECK(c3n == u3_blob_has(lob_u, rot_a, NULL));
  CHECK(U3_BLOB_DEL_NOT_FOUND == u3_blob_delete(lob_u, rot_a));
  c3_free(ba);

  //  2. thin event-log blob is pinned: DELETE returns PINNED and keeps bytes
  //
  size_t   lb  = 300u * 1024u;
  uint8_t* bb  = c3_malloc(lb);
  uint8_t* out = c3_malloc(lb);
  _fill_pat(bb, lb, 0x5678, 7);
  c3_y rot_b[32];
  CHECK(c3y == u3_blob_thin_put_cb(lob_u, bb, lb, rot_b));
  CHECK(U3_BLOB_DEL_PINNED == u3_blob_delete(lob_u, rot_b));
  CHECK(c3y == u3_blob_has(lob_u, rot_b, NULL));
  CHECK(c3y == u3_blob_read_range(lob_u, rot_b, 0, out, lb));
  CHECK(0 == memcmp(bb, out, lb));

  //  3. deduped blob upgraded to log-pinned on subsequent thin_put_cb
  //
  size_t   lc = 180u * 1024u;
  uint8_t* bc = c3_malloc(lc);
  _fill_pat(bc, lc, 0x9abc, 3);
  c3_y rot_c[32], rot_c2[32];
  CHECK(c3y == u3_blob_put_bytes(lob_u, bc, lc, rot_c));
  CHECK(c3y == u3_blob_thin_put_cb(lob_u, bc, lc, rot_c2));
  CHECK(0 == memcmp(rot_c, rot_c2, 32));
  CHECK(U3_BLOB_DEL_PINNED == u3_blob_delete(lob_u, rot_c));

  //  4. offline GC with empty live set reaps cas/, bao/, and pin/ markers
  //
  u3_blob_gc_report rep = {0};
  CHECK(c3y == u3_blob_gc_sweep(lob_u, NULL, 0, c3n, 0, &rep));
  CHECK(2 == rep.cas_dead_d);
  CHECK(U3_BLOB_DEL_NOT_FOUND == u3_blob_delete(lob_u, rot_b));
  CHECK(U3_BLOB_DEL_NOT_FOUND == u3_blob_delete(lob_u, rot_c));

  //  5. re-putting rot_b via ordinary PUT is unpinned and deletable again
  //
  CHECK(c3y == u3_blob_put_bytes(lob_u, bb, lb, rot_b));
  CHECK(U3_BLOB_DEL_OK == u3_blob_delete(lob_u, rot_b));

  //  6. unseeded legacy store (missing pin/.seeded) refuses DELETE with PINNED
  //
  CHECK(c3y == u3_blob_put_bytes(lob_u, bb, lb, rot_b));
  char sed_p[640];
  snprintf(sed_p, sizeof(sed_p), "%s/pin/.seeded", dir);
  CHECK(0 == unlink(sed_p));
  CHECK(c3n == u3_blob_pins_seeded(lob_u));
  CHECK(U3_BLOB_DEL_PINNED == u3_blob_delete(lob_u, rot_b));
  CHECK(c3y == u3_blob_mark_pins_seeded(lob_u));
  CHECK(U3_BLOB_DEL_OK == u3_blob_delete(lob_u, rot_b));

  c3_free(bc);
  c3_free(out);
  c3_free(bb);
  u3_blob_close(lob_u);
  printf("  [PASS] Replay-safe u3_blob_delete with thin-log pin/ guard and GC reap\n");
}

int
main(void)
{
  u3m_boot_lite(1ULL << 30);

  char   tmp_c[256];
  size_t tmp_i = sizeof(tmp_c);
  char   root[384];
  CHECK(0 == uv_os_tmpdir(tmp_c, &tmp_i));
  snprintf(root, sizeof(root), "%s/vere-blob-test-%d",
           tmp_c, (int)uv_os_getpid());
  _rm_rf(root);
  CHECK(0 == mkdir(root, 0755));

  printf("blob-test: running blob store and thin-log suite...\n");
  _test_blake3_bao_and_stream(root);
  _test_bao_tamper_and_bitrot(root);
  _test_boot_tmp_orphan_sweep(root);
  _test_thin_log_and_fuzz(root);
  _test_disk_replays_atom_above_inflate_cap(root);
  _test_etch_upgrades_epoch_on_first_thin(root);
  _test_etch_inline_when_put_fails(root);
  _test_upload_stops_at_free_space_floor(root);
  _test_put_fails_when_dir_fsync_fails(root);
  _test_thin_probe_before_slab(root);
  _test_gc_traversal_and_orphan_bao(root);
  _test_range_parser_edge_cases();
#ifndef U3_OS_windows
  _test_read_range_into_protected_pages(root);
#endif
  _test_gc_and_grace(root);
  _test_seeded_noun_dag_differential_fuzz(root);
  _test_thin_log_mutation_fuzz_and_leak(root);
  _test_concurrent_rw(root);
  _test_bao_batch_proofs_and_verified_commit(root);
  _test_delete_and_log_pin(root);

  _rm_rf(root);
  u3m_stop();
  printf("blob-test: ALL PASSED\n");
  return 0;
}
