/// @file

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "blob.h"
#include "blob/bao.h"
#include "noun.h"
#include "vere.h"

extern void urcrypt_blake3_hash(size_t   message_length,
                                uint8_t* message,
                                uint8_t  key[32],
                                uint8_t  flags,
                                size_t   out_length,
                                uint8_t* out);

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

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

static void
_rm_rf(const char* dir)
{
  char cmd[512];
  snprintf(cmd, sizeof(cmd), "rm -rf '%s'", dir);
  int r = system(cmd);
  (void)r;
}

static void
_flip_file_bit(const char* path, off_t off, c3_y mask)
{
  chmod(path, 0644);
  int fd = open(path, O_RDWR);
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
    CHECK(NULL == u3_blob_open(huge, "mars", 0));
  }

  char dir[512];
  snprintf(dir, sizeof(dir), "%s/t1", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars", 256 * 1024);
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

  //  cross-role interop: king writes, mars reads via refresh
  //
  {
    u3_blob* king_u = u3_blob_open(dir, "king", 256 * 1024);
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
  u3_blob* lob_u = u3_blob_open(dir, "mars", 256 * 1024);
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

  //  packed blob corruption must fail read
  //
  size_t plen = 150000;
  c3_y*  pbuf = c3_malloc(plen);
  _fill_pat(pbuf, plen, 0x7777, 0);
  c3_y prot[32];
  CHECK(c3y == u3_blob_put_bytes(lob_u, pbuf, plen, prot));
  CHECK(c3y == u3_blob_read_range(lob_u, prot, 70000, out, 4096));
  CHECK(0 == memcmp(out, pbuf + 70000, 4096));

  char pp[768];
  snprintf(pp, sizeof(pp), "%s/pack/pack_mars_000001.pack", dir);
  CHECK(0 == stat(pp, &sb));
  _flip_file_bit(pp, sb.st_size - 10, 0x04);
  CHECK(c3n == u3_blob_read_range(lob_u, prot, plen - 1024, out, 1024));

  c3_free(fbuf);
  c3_free(pbuf);
  u3_blob_close(lob_u);
  printf("  [PASS] Bao Merkle tamper/truncate/delete auto-heal and payload corruption\n");
}

/* _test_crash_torn_pack_and_tmp_sweep(): test torn pack tail and tmp/ sweep.
*/
static void
_test_crash_torn_pack_and_tmp_sweep(const char* root)
{
  char dir[512];
  snprintf(dir, sizeof(dir), "%s/t_crash", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars", 256 * 1024);
  CHECK(lob_u);

  c3_y  roots[20][32];
  c3_y* buf = c3_malloc(32768);
  for ( int i = 0; i < 20; i++ ) {
    _fill_pat(buf, 32768, 0x400 + i, 0);
    CHECK(c3y == u3_blob_put_bytes(lob_u, buf, 32768, roots[i]));
  }
  u3_blob_close(lob_u);

  //  append torn tail to pack and leave orphan staging file in tmp/
  //
  char pp[768], orph[768];
  snprintf(pp, sizeof(pp), "%s/pack/pack_mars_000001.pack", dir);
  snprintf(orph, sizeof(orph), "%s/tmp/mars_orphan_999.dat", dir);

  int pfd = open(pp, O_WRONLY | O_APPEND);
  CHECK(pfd >= 0);
  c3_y garbage[37];
  memset(garbage, 0xAB, sizeof(garbage));
  CHECK(37 == write(pfd, garbage, sizeof(garbage)));
  close(pfd);

  int ofd = open(orph, O_WRONLY | O_CREAT | O_EXCL, 0644);
  CHECK(ofd >= 0);
  CHECK(4 == write(ofd, "dead", 4));
  close(ofd);

  lob_u = u3_blob_open(dir, "mars", 256 * 1024);
  CHECK(lob_u);
  struct stat sb;
  CHECK(0 != stat(orph, &sb));

  c3_y* rbuf = c3_malloc(32768);
  for ( int i = 0; i < 20; i++ ) {
    _fill_pat(buf, 32768, 0x400 + i, 0);
    CHECK(c3y == u3_blob_read_range(lob_u, roots[i], 0, rbuf, 32768));
    CHECK(0 == memcmp(buf, rbuf, 32768));
  }

  c3_free(buf);
  c3_free(rbuf);
  u3_blob_close(lob_u);
  printf("  [PASS] Torn-tail pack recovery and boot tmp/ orphan sweep\n");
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
  u3_blob* lob_u = u3_blob_open(dir, "mars", 256 * 1024);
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
    CHECK(rep.cas_dead_d + rep.pack_dead_d >= 2);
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

/* _test_gc_and_rollback(): test dry-run, grace, clock skew, rollback, 0-byte.
*/
static void
_test_gc_and_rollback(const char* root)
{
  char dir[512], pdir[600];
  snprintf(dir, sizeof(dir), "%s/t_gcex", root);
  snprintf(pdir, sizeof(pdir), "%s/pack", dir);

  u3_blob* mars_u = u3_blob_open(dir, "mars", 64 * 1024);
  u3_blob* king_u = u3_blob_open(dir, "king", 64 * 1024);
  CHECK(mars_u && king_u);

  c3_y* big = c3_malloc(80 * 1024);
  c3_y* sml = c3_malloc(16 * 1024);
  c3_y* chk = c3_malloc(80 * 1024);

  c3_y m_cas[2][32], k_cas[2][32], m_pak[4][32], k_pak[4][32];
  for ( int i = 0; i < 2; i++ ) {
    _fill_pat(big, 80 * 1024, 0x10 + i, 0);
    CHECK(c3y == u3_blob_put_bytes(mars_u, big, 80 * 1024, m_cas[i]));
    _fill_pat(big, 80 * 1024, 0x20 + i, 0);
    CHECK(c3y == u3_blob_put_bytes(king_u, big, 80 * 1024, k_cas[i]));
  }
  for ( int i = 0; i < 4; i++ ) {
    _fill_pat(sml, 16 * 1024, 0x30 + i, 0);
    CHECK(c3y == u3_blob_put_bytes(mars_u, sml, 16 * 1024, m_pak[i]));
    _fill_pat(sml, 16 * 1024, 0x40 + i, 0);
    CHECK(c3y == u3_blob_put_bytes(king_u, sml, 16 * 1024, k_pak[i]));
  }
  u3_blob_close(king_u);
  u3_blob_refresh(mars_u);

  c3_y live[4][32];
  memcpy(live[0], m_cas[0], 32);
  memcpy(live[1], k_cas[0], 32);
  memcpy(live[2], m_pak[0], 32);
  memcpy(live[3], k_pak[0], 32);

  //  dry-run reports counts and deletes nothing
  //
  u3_blob_gc_report rep = {0};
  CHECK(c3y == u3_blob_gc_sweep(mars_u, (const c3_y*)live, 4, c3y, 0, &rep));
  CHECK(rep.cas_live_d == 2 && rep.cas_dead_d == 2);
  CHECK(rep.pack_live_d == 2 && rep.pack_dead_d == 6);
  CHECK(rep.packs_del_d == 0);
  CHECK(c3y == u3_blob_has(mars_u, m_cas[1], NULL));
  CHECK(c3y == u3_blob_has(mars_u, k_pak[3], NULL));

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
    CHECK(rep.cas_dead_d == 0 && rep.pack_dead_d == 0);
    CHECK(c3y == u3_blob_has(mars_u, m_cas[1], NULL));
  }

  //  read-only pack/ triggers compaction write failure and rollback
  //
  CHECK(0 == chmod(pdir, 0555));
  memset(&rep, 0, sizeof(rep));
  c3_o fail_o = u3_blob_gc_sweep(mars_u, (const c3_y*)live, 4, c3n, 0, &rep);
  CHECK(0 == chmod(pdir, 0755));
  CHECK(c3n == fail_o);
  CHECK(rep.packs_del_d == 0 && rep.pack_rew_d == 0);
  _fill_pat(sml, 16 * 1024, 0x30, 0);
  CHECK(c3y == u3_blob_read_range(mars_u, m_pak[0], 0, chk, 16 * 1024) &&
        0 == memcmp(sml, chk, 16 * 1024));
  _fill_pat(sml, 16 * 1024, 0x40, 0);
  CHECK(c3y == u3_blob_read_range(mars_u, k_pak[0], 0, chk, 16 * 1024) &&
        0 == memcmp(sml, chk, 16 * 1024));

  //  full multi-role sweep compacts both mars and king packs
  //
  memset(&rep, 0, sizeof(rep));
  CHECK(c3y == u3_blob_gc_sweep(mars_u, (const c3_y*)live, 4, c3n, 0, &rep));
  CHECK(rep.pack_live_d == 2 && rep.pack_dead_d == 6 && rep.packs_del_d >= 2);
  u3_blob_close(mars_u);

  mars_u = u3_blob_open(dir, "mars", 64 * 1024);
  CHECK(mars_u);
  for ( int i = 0; i < 4; i++ ) CHECK(c3y == u3_blob_has(mars_u, live[i], NULL));
  CHECK(c3n == u3_blob_has(mars_u, m_cas[1], NULL));
  CHECK(c3n == u3_blob_has(mars_u, k_cas[1], NULL));
  for ( int i = 1; i < 4; i++ ) {
    CHECK(c3n == u3_blob_has(mars_u, m_pak[i], NULL));
    CHECK(c3n == u3_blob_has(mars_u, k_pak[i], NULL));
  }
  _fill_pat(big, 80 * 1024, 0x10, 0);
  CHECK(c3y == u3_blob_read_range(mars_u, m_cas[0], 0, chk, 80 * 1024) &&
        0 == memcmp(big, chk, 80 * 1024));
  _fill_pat(sml, 16 * 1024, 0x40, 0);
  CHECK(c3y == u3_blob_read_range(mars_u, k_pak[0], 0, chk, 16 * 1024) &&
        0 == memcmp(sml, chk, 16 * 1024));

  c3_free(big); c3_free(sml); c3_free(chk);
  u3_blob_close(mars_u);

  //  live 0-byte packed blob survives compaction and peer retries stale pack
  //
  {
    char dir0[512];
    snprintf(dir0, sizeof(dir0), "%s/t_zero_cmp", root);
    u3_blob* m = u3_blob_open(dir0, "mars", 64 * 1024);
    u3_blob* k = u3_blob_open(dir0, "king", 64 * 1024);
    CHECK(m && k);
    c3_y* d1 = c3_malloc(20000);
    _fill_pat(d1, 20000, 0xdead, 0);
    c3_y r0[32], r1[32], tmp[16];
    CHECK(c3y == u3_blob_put_bytes(m, d1, 20000, r1));
    CHECK(c3y == u3_blob_put_bytes(m, NULL, 0, r0));
    CHECK(c3y == u3_blob_has(k, r0, NULL));
    u3_blob_gc_report r_zero = {0};
    CHECK(c3y == u3_blob_gc_sweep(m, r0, 1, c3n, 0, &r_zero));
    CHECK(r_zero.pack_live_d == 1 && r_zero.pack_dead_d == 1 && r_zero.packs_del_d == 1);
    c3_d zl = 99;
    CHECK(c3y == u3_blob_has(m, r0, &zl) && zl == 0);
    CHECK(c3y == u3_blob_read_range(m, r0, 0, tmp, 0));
    CHECK(c3y == u3_blob_read_range(k, r0, 0, tmp, 0));

    c3_y r1b[32];
    CHECK(c3y == u3_blob_put_bytes(k, d1, 20000, r1b));
    CHECK(0 == memcmp(r1, r1b, 32));
    CHECK(c3y == u3_blob_has(m, r1b, NULL));
    c3_free(d1);
    u3_blob_close(k);
    u3_blob_close(m);
  }
  printf("  [PASS] GC dry-run, grace/skew, rollback, 0-byte compaction, cross-role retry\n");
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
  u3_blob* lob_u = u3_blob_open(dir, "mars", 8 * 1024);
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
      fprintf(stderr, "FAIL dag fuzz seed=0x%llx iter=%d: NULL b_thin\n",
              (unsigned long long)seed, i);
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
      fprintf(stderr, "FAIL dag fuzz seed=0x%llx iter=%d has_big=%d\n",
              (unsigned long long)seed, i, has_big);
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
  u3_blob* lob_u = u3_blob_open(dir, "mars", 64 * 1024);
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

static void*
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
  return NULL;
}

/* _test_concurrent_rw(): concurrent multi-thread puts and verified reads.
*/
static void
_test_concurrent_rw(const char* root)
{
  char dir[512];
  snprintf(dir, sizeof(dir), "%s/t3", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars", 32 * 1024);
  CHECK(lob_u);

  volatile int errs = 0;
  _rw_ctx_t    wctx[4];
  pthread_t    wth[4];

  for ( int i = 0; i < 4; i++ ) {
    wctx[i] = (_rw_ctx_t){ .lob_u = lob_u, .tid = i, .errs = &errs };
    pthread_create(&wth[i], NULL, _rw_worker, &wctx[i]);
  }
  for ( int i = 0; i < 4; i++ ) pthread_join(wth[i], NULL);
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
  u3_blob* lob_u = u3_blob_open(dir, "mars", 0);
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

/* _test_etch_thin_only_in_v3_epochs(): an epoch older than U3E_VER3 must
**   stay readable by the runtimes that wrote it, so etch writes it inline.
*/
static void
_test_etch_thin_only_in_v3_epochs(const char* root)
{
  char dir[512];
  snprintf(dir, sizeof(dir), "%s/epv", root);
  u3_blob* lob_u = u3_blob_open(dir, "mars", 0);
  CHECK(lob_u);

  u3_disk log_u;
  memset(&log_u, 0, sizeof(log_u));
  log_u.lob_u = lob_u;

  size_t sz = 512 * 1024;
  c3_y*  p  = c3_malloc(sz);
  _fill_pat(p, sz, 0xe9, 0);
  p[sz - 1] = 0x33;
  u3_noun eve = u3nc(u3i_string("into"), u3i_bytes((c3_w)sz, p));
  c3_free(p);

  c3_h  epv_h[2] = { U3E_VER2, U3E_VER3 };
  c3_o  thn_o[2] = { c3n, c3y };
  for ( c3_w i_w = 0; i_w < 2; i_w++ ) {
    log_u.epv_h = epv_h[i_w];

    c3_y*  dat_y = 0;
    size_t len_i = u3_disk_etch(&log_u, eve, 0, &dat_y);
    CHECK(thn_o[i_w] == u3s_is_thin(len_i - 4, dat_y + 4));

    c3_h    mug_h = 0;
    u3_noun job   = u3_none;
    CHECK(c3y == u3_disk_sift(&log_u, len_i, dat_y, &mug_h, &job));
    CHECK(c3y == u3r_sing(eve, job));
    u3z(job);
    c3_free(dat_y);
  }

  u3z(eve);
  u3_blob_close(lob_u);
  printf("  [PASS] Etch writes thin records only into v3 epochs\n");
}

/* _test_put_fails_when_dir_fsync_fails(): a put the log will depend on must
**   not report success unless every directory entry it made is fsynced.
**   a mode-0300 directory can be written into but not opened for fsync,
**   so it stands in for a directory whose fsync fails.
*/
static void
_test_put_fails_when_dir_fsync_fails(const char* root)
{
  //  root ignores the mode bits this relies on
  //
  if ( 0 == geteuid() ) {
    printf("  [SKIP] Puts fail when a directory they changed cannot be fsynced (root)\n");
    return;
  }

  char dir[512], hex[65], p1[768], p2[768];
  c3_y rot[32];

  //  (a) new cas/xx/yy: its parent cas/xx must be fsynced
  //
  {
    snprintf(dir, sizeof(dir), "%s/fs_a", root);
    u3_blob* lob_u = u3_blob_open(dir, "mars", 0);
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
    u3_blob* lob_u = u3_blob_open(dir, "mars", 0);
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

  //  (c) new pack file: pack/ must be fsynced
  //
  {
    snprintf(dir, sizeof(dir), "%s/fs_c", root);
    u3_blob* lob_u = u3_blob_open(dir, "mars", 0);
    CHECK(lob_u);

    c3_y small[4096];
    _fill_pat(small, sizeof(small), 0xc3, 0);

    snprintf(p1, sizeof(p1), "%s/pack", dir);
    CHECK(0 == chmod(p1, 0300));
    CHECK(c3n == u3_blob_put_bytes(lob_u, small, sizeof(small), rot));
    chmod(p1, 0755);

    u3_blob_close(lob_u);
  }

  printf("  [PASS] Puts fail when a directory they changed cannot be fsynced\n");
}

int
main(void)
{
  u3m_boot_lite(1ULL << 30);

  char root[256];
  snprintf(root, sizeof(root), "/tmp/vere-blob-test-%d", (int)getpid());
  _rm_rf(root);
  mkdir(root, 0755);

  printf("blob-test: running blob store and thin-log suite...\n");
  _test_blake3_bao_and_stream(root);
  _test_bao_tamper_and_bitrot(root);
  _test_crash_torn_pack_and_tmp_sweep(root);
  _test_thin_log_and_fuzz(root);
  _test_disk_replays_atom_above_inflate_cap(root);
  _test_etch_thin_only_in_v3_epochs(root);
  _test_put_fails_when_dir_fsync_fails(root);
  _test_range_parser_edge_cases();
  _test_gc_and_rollback(root);
  _test_seeded_noun_dag_differential_fuzz(root);
  _test_thin_log_mutation_fuzz_and_leak(root);
  _test_concurrent_rw(root);

  _rm_rf(root);
  u3m_stop();
  printf("blob-test: ALL PASSED\n");
  return 0;
}
