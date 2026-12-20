/// @file

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "blob.h"
#include "blob/bao.h"
#include "uv.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
#ifndef O_BINARY
#define O_BINARY 0
#endif

#ifdef U3_OS_windows
#include <windows.h>
#else
#include <sys/statvfs.h>
#endif

//  ponytail: fixed 1 GiB floor, checked every 64 MiB of upload. make it a
//  flag if some host needs another value.
#define _BLOB_FREE_FLOOR   (1024ULL * 1024ULL * 1024ULL)
#define _BLOB_FLOOR_STEP   (64ULL * 1024ULL * 1024ULL)
#define _BLOB_CAS_MAX_HEAL (16ULL * 1024ULL * 1024ULL * 1024ULL)
#define _BLOB_VU_POOL      4

struct _u3_blob {
  c3_d       flo_d;                 //  free bytes an upload must leave
  c3_c       role_c[16];
  c3_c       cas_c[576];
  c3_c       bao_c[576];
  c3_c       tmp_c[576];
  uv_mutex_t vu_mu;
  c3_y*      vu_pool[_BLOB_VU_POOL];
  c3_h       vu_n;
  c3_h       refs;
  c3_d       seq;
};

struct _u3_blob_wtr {
  u3_blob* lob_u;
  int      fd;
  char     tmp_c[768];
  uint8_t  vu_buf[U3_BAO_VU_SIZE];
  size_t   vu_fill;
  uint64_t vu_idx;
  uint64_t total_len;
  uint64_t chk_d;                   //  bytes at which to check free space again
  uint8_t* cvs_buf;
  size_t   cvs_cap;
  size_t   cvs_cnt;
  bool     failed;
};

static c3_y*
_vu_buf_take(u3_blob* lob_u)
{
  c3_y* buf_y = NULL;
  uv_mutex_lock(&lob_u->vu_mu);
  if ( lob_u->vu_n > 0 ) {
    buf_y = lob_u->vu_pool[--lob_u->vu_n];
  }
  uv_mutex_unlock(&lob_u->vu_mu);
  return buf_y ? buf_y : c3_malloc(U3_BAO_VU_SIZE);
}

static void
_vu_buf_drop(u3_blob* lob_u, c3_y* buf_y)
{
  if ( !buf_y ) return;
  uv_mutex_lock(&lob_u->vu_mu);
  if ( lob_u->vu_n < _BLOB_VU_POOL ) {
    lob_u->vu_pool[lob_u->vu_n++] = buf_y;
    buf_y = NULL;
  }
  uv_mutex_unlock(&lob_u->vu_mu);
  c3_free(buf_y);
}

static int
_blob_rename(const char* src, const char* dst)
{
#ifdef U3_OS_windows
  return MoveFileExA(src, dst,
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)
         ? 0 : -1;
#else
  return rename(src, dst);
#endif
}

static inline int
_hex_val(int c)
{
  if ( (c >= '0') && (c <= '9') ) return c - '0';
  if ( (c >= 'a') && (c <= 'f') ) return c - 'a' + 10;
  if ( (c >= 'A') && (c <= 'F') ) return c - 'A' + 10;
  return -1;
}

static inline bool
_is_hex2(const char* s)
{
  return (2 == strlen(s)) &&
         (_hex_val((unsigned char)s[0]) >= 0) &&
         (_hex_val((unsigned char)s[1]) >= 0);
}

static int _fsync_parent(const char* path);

/* _mkdir_p(): mkdir -p. fsyncs the parent of each directory it creates,
**   so an entry renamed in later cannot vanish with its directory.
*/
static int
_mkdir_p(const char* path)
{
  char   tmp[1024];
  size_t n = strlen(path);
  if ( n >= sizeof(tmp) ) return -ENAMETOOLONG;
  memcpy(tmp, path, n + 1);

  size_t start = 1;
  if ( (n >= 2) &&
       (('/' == tmp[0]) || ('\\' == tmp[0])) &&
       (('/' == tmp[1]) || ('\\' == tmp[1])) )
  {
    size_t j = 2;
    while ( (j < n) && ('/' != tmp[j]) && ('\\' != tmp[j]) ) j++;
    if ( j < n ) j++;
    while ( (j < n) && ('/' != tmp[j]) && ('\\' != tmp[j]) ) j++;
    start = (j < n) ? (j + 1) : n;
  }
  else if ( (n >= 3) && (':' == tmp[1]) &&
            (('/' == tmp[2]) || ('\\' == tmp[2])) )
  {
    start = 3;
  }
  else if ( (n >= 2) && (':' == tmp[1]) ) {
    start = 2;
  }

  for ( size_t i = start; i <= n; i++ ) {
    if ( (i == n) || ('/' == tmp[i]) || ('\\' == tmp[i]) ) {
      if ( (i > start) && (('/' == tmp[i - 1]) || ('\\' == tmp[i - 1])) ) {
        continue;
      }
      if ( (i == n) && (i > 0) &&
           (('/' == tmp[i - 1]) || ('\\' == tmp[i - 1])) )
      {
        continue;
      }
      char saved = tmp[i];
      tmp[i] = '\0';
      if ( 0 == mkdir(tmp, 0755) ) {
        int rc = _fsync_parent(tmp);
        if ( rc ) return rc;
      }
      else if ( EEXIST != errno ) {
        return -errno;
      }
      tmp[i] = saved;
    }
  }
  return 0;
}

static int
_fsync_dir(const char* dir)
{
#ifdef U3_OS_windows
  (void)dir;
  return 0;
#else
  int fd = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if ( fd < 0 ) return -errno;
  int rc = (0 == c3_sync(fd)) ? 0 : -errno;
  close(fd);
  return rc;
#endif
}

/* _fsync_parent(): fsync the directory that holds [path].
*/
static int
_fsync_parent(const char* path)
{
  const char* sep = strrchr(path, '/');
  if ( !sep ) return _fsync_dir(".");

  char   par[1024];
  size_t len = (sep == path) ? 1 : (size_t)(sep - path);
  if ( len >= sizeof(par) ) return -ENAMETOOLONG;
  memcpy(par, path, len);
  par[len] = '\0';
  return _fsync_dir(par);
}

static void
_sub_paths(const char* root, const uint8_t rot[32],
           char* par, size_t par_n, char* full, size_t full_n)
{
  char hex[65];
  u3_blob_hex(rot, hex);
  if ( par )  snprintf(par,  par_n,  "%s/%.2s/%.2s",    root, hex, hex + 2);
  if ( full ) snprintf(full, full_n, "%s/%.2s/%.2s/%s", root, hex, hex + 2, hex);
}

static inline bool
_in_grace(time_t mtime, time_t now_t, uint64_t grace_sec)
{
  return grace_sec &&
         ((mtime > now_t) || ((uint64_t)(now_t - mtime) < grace_sec));
}

/* _bao_hash_mem(): compute BLAKE3 root and optional preorder pair array.
*/
static uint8_t*
_bao_hash_mem(const uint8_t* data, uint64_t len,
              uint8_t out_rot[32], size_t* out_pair_bytes)
{
  size_t   nu       = len ? (size_t)((len + U3_BAO_VU_SIZE - 1) / U3_BAO_VU_SIZE) : 1;
  uint8_t* leaf_cvs = c3_malloc(nu * 32);

  if ( 0 == len ) {
    u3_bao_vu_cv(NULL, 0, 0, true, leaf_cvs);
  }
  else {
    for ( size_t v = 0; v < nu; v++ ) {
      size_t off  = v * U3_BAO_VU_SIZE;
      size_t take = ((size_t)len - off > U3_BAO_VU_SIZE)
                    ? U3_BAO_VU_SIZE : ((size_t)len - off);
      u3_bao_vu_cv(data + off, take, v, (1 == nu), leaf_cvs + v * 32);
    }
  }

  size_t   pair_bytes = (nu > 1) ? ((nu - 1) * 64) : 0;
  uint8_t* pairs      = (out_pair_bytes && pair_bytes) ? c3_malloc(pair_bytes) : NULL;
  u3_bao_build_tree(leaf_cvs, nu, pairs, out_rot);
  c3_free(leaf_cvs);
  if ( out_pair_bytes ) *out_pair_bytes = pair_bytes;
  return pairs;
}

static bool
_write_bao_cache(u3_blob* lob_u, const uint8_t rot[32],
                 const uint8_t* pairs, size_t pair_bytes)
{
  if ( 0 == pair_bytes ) return true;

  char bp[768], par[768], tmp[768];
  _sub_paths(lob_u->bao_c, rot, par, sizeof(par), bp, sizeof(bp));
  if ( 0 != _mkdir_p(par) ) return false;

  uint64_t id = __sync_fetch_and_add(&lob_u->seq, 1);
  snprintf(tmp, sizeof(tmp), "%s/%s_bao_%" PRIu64 ".tmp",
           lob_u->tmp_c, lob_u->role_c, id);

  int fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_BINARY, 0644);
  if ( fd < 0 ) return false;
  int rc = u3_bao_write_all(fd, pairs, pair_bytes);
  close(fd);
  if ( (0 != rc) || (0 != _blob_rename(tmp, bp)) ) {
    unlink(tmp);
    return false;
  }
  return true;
}

static bool
_publish_cas_file(u3_blob* lob_u, const char* tmp_p, const uint8_t rot[32],
                  uint64_t total_len, const uint8_t* pairs, size_t pair_bytes)
{
  char cas_p[768], par_p[768];
  _sub_paths(lob_u->cas_c, rot, par_p, sizeof(par_p), cas_p, sizeof(cas_p));
  if ( 0 != _mkdir_p(par_p) ) {
    unlink(tmp_p);
    return false;
  }

  //  publish via atomic rename so re-uploading or re-pulling verified bytes
  //  self-heals any same-size bit-rotted file in cas/. on windows, fall back
  //  to size check if MoveFileExA hits a concurrent reader sharing violation.
  //
  struct stat sb;
  if ( 0 != _blob_rename(tmp_p, cas_p) ) {
    if ( (0 == stat(cas_p, &sb)) && ((uint64_t)sb.st_size == total_len) ) {
      unlink(tmp_p);
    }
    else {
      unlink(tmp_p);
      return false;
    }
  }
  else if ( 0 != _fsync_dir(par_p) ) {
    return false;
  }
  (void)_write_bao_cache(lob_u, rot, pairs, pair_bytes);
  return true;
}

static bool
_heal_bao_from_cas(u3_blob* lob_u, int cas_fd, uint64_t total,
                   const uint8_t rot[32], size_t vu0, size_t vu1,
                   uint8_t* out_cvs)
{
  //  ponytail: heals missing or corrupt bao/ sidecars synchronously up to
  //  16 GiB. larger blobs need a streaming rebuild.
  //
  if ( total > _BLOB_CAS_MAX_HEAL ) return false;

  size_t   nu       = total ? (size_t)((total + U3_BAO_VU_SIZE - 1) / U3_BAO_VU_SIZE) : 1;
  uint8_t* leaf_cvs = c3_malloc(nu * 32);
  uint8_t* vu_buf   = c3_malloc(U3_BAO_VU_SIZE);
  bool     ok       = true;

  for ( size_t v = 0; v < nu; v++ ) {
    uint64_t voff = (uint64_t)v * U3_BAO_VU_SIZE;
    size_t   vlen = (total - voff > U3_BAO_VU_SIZE)
                    ? U3_BAO_VU_SIZE : (size_t)(total - voff);
    if ( 0 != u3_bao_pread_all(cas_fd, vu_buf, vlen, voff) ) {
      ok = false;
      break;
    }
    u3_bao_vu_cv(vu_buf, vlen, v, (1 == nu), leaf_cvs + v * 32);
  }
  c3_free(vu_buf);
  if ( !ok ) {
    c3_free(leaf_cvs);
    return false;
  }

  size_t   pair_bytes = (nu > 1) ? ((nu - 1) * 64) : 0;
  uint8_t* pairs      = pair_bytes ? c3_malloc(pair_bytes) : NULL;
  uint8_t  got_root[32];
  u3_bao_build_tree(leaf_cvs, nu, pairs, got_root);

  if ( 0 != memcmp(got_root, rot, 32) ) {
    c3_free(pairs);
    c3_free(leaf_cvs);
    return false;
  }
  if ( pairs ) {
    _write_bao_cache(lob_u, rot, pairs, pair_bytes);
    c3_free(pairs);
  }
  memcpy(out_cvs, leaf_cvs + vu0 * 32, (vu1 - vu0 + 1) * 32);
  c3_free(leaf_cvs);
  return true;
}

/* u3_blob_open(): open content-addressed blob store for [role_c].
*/
u3_blob*
u3_blob_open(const c3_c* dir_c, const c3_c* role_c)
{
  if ( !dir_c || (strlen(dir_c) + 16 >= sizeof(((u3_blob*)0)->cas_c)) ) {
    return 0;
  }

  u3_blob* lob_u = c3_calloc(sizeof(*lob_u));
  lob_u->refs    = 1;
  lob_u->flo_d   = _BLOB_FREE_FLOOR;
  snprintf(lob_u->role_c, sizeof(lob_u->role_c), "%s",
           (role_c && (0 == strcmp(role_c, "king"))) ? "king" : "mars");

  snprintf(lob_u->cas_c, sizeof(lob_u->cas_c), "%s/cas", dir_c);
  snprintf(lob_u->bao_c, sizeof(lob_u->bao_c), "%s/bao", dir_c);
  snprintf(lob_u->tmp_c, sizeof(lob_u->tmp_c), "%s/tmp", dir_c);

  if ( _mkdir_p(lob_u->cas_c) || _mkdir_p(lob_u->bao_c) ||
       _mkdir_p(lob_u->tmp_c) )
  {
    c3_free(lob_u);
    return 0;
  }

  uv_mutex_init(&lob_u->vu_mu);

  //  sweep orphan staging files left by this role before crash
  //
  DIR* d = opendir(lob_u->tmp_c);
  if ( d ) {
    size_t         rlen = strlen(lob_u->role_c);
    struct dirent* de;
    char           p[1024];
    while ( NULL != (de = readdir(d)) ) {
      if ( (0 == strncmp(de->d_name, lob_u->role_c, rlen)) &&
           ('_' == de->d_name[rlen]) )
      {
        snprintf(p, sizeof(p), "%s/%s", lob_u->tmp_c, de->d_name);
        unlink(p);
      }
    }
    closedir(d);
  }
  return lob_u;
}

/* u3_blob_ref(): retain a reference to [lob_u].
*/
void
u3_blob_ref(u3_blob* lob_u)
{
  if ( lob_u ) __sync_fetch_and_add(&lob_u->refs, 1);
}

/* u3_blob_close(): release a reference to [lob_u] and close on zero.
*/
void
u3_blob_close(u3_blob* lob_u)
{
  if ( !lob_u || (1 != __sync_fetch_and_sub(&lob_u->refs, 1)) ) return;

  for ( c3_h i_h = 0; i_h < lob_u->vu_n; i_h++ ) {
    c3_free(lob_u->vu_pool[i_h]);
  }
  uv_mutex_destroy(&lob_u->vu_mu);
  c3_free(lob_u);
}

/* u3_blob_put_bytes(): store [len_d] bytes durably and write BLAKE3 root.
*/
c3_o
u3_blob_put_bytes(u3_blob* lob_u, const c3_y* byt_y, c3_d len_d,
                  c3_y out_rot_y[32])
{
  size_t   pair_bytes = 0;
  uint8_t  rot[32];
  uint8_t* pairs = _bao_hash_mem(byt_y, len_d, rot, &pair_bytes);
  memcpy(out_rot_y, rot, 32);

  char cas_p[768];
  _sub_paths(lob_u->cas_c, rot, NULL, 0, cas_p, sizeof(cas_p));
  struct stat sb;
  if ( (0 == stat(cas_p, &sb)) && ((uint64_t)sb.st_size == len_d) ) {
    c3_free(pairs);
    return c3y;
  }

  uint64_t id = __sync_fetch_and_add(&lob_u->seq, 1);
  char     tmp_p[768];
  snprintf(tmp_p, sizeof(tmp_p), "%s/%s_d_%" PRIu64 ".dat",
           lob_u->tmp_c, lob_u->role_c, id);

  int fd = open(tmp_p, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_BINARY, 0644);
  if ( fd < 0 ) {
    c3_free(pairs);
    return c3n;
  }

  int rc = u3_bao_write_all(fd, byt_y, (size_t)len_d);
  if ( (0 == rc) && (0 != c3_sync(fd)) ) rc = -errno;
  close(fd);
  if ( 0 != rc ) {
    unlink(tmp_p);
    c3_free(pairs);
    return c3n;
  }

  bool ok = _publish_cas_file(lob_u, tmp_p, rot, len_d, pairs, pair_bytes);
  c3_free(pairs);
  return ok ? c3y : c3n;
}

/* _blob_room(): c3y if the store's disk has more free bytes than the floor.
*/
static c3_o
_blob_room(u3_blob* lob_u)
{
#ifdef U3_OS_windows
  ULARGE_INTEGER avl_u;
  if ( !GetDiskFreeSpaceExA(lob_u->tmp_c, &avl_u, NULL, NULL) ) return c3y;
  return (avl_u.QuadPart > lob_u->flo_d) ? c3y : c3n;
#else
  struct statvfs svf_u;
  if ( 0 != statvfs(lob_u->tmp_c, &svf_u) ) return c3y;
  if ( 0 == svf_u.f_frsize ) return c3y;
  return ((uint64_t)svf_u.f_bavail > (lob_u->flo_d / (uint64_t)svf_u.f_frsize))
         ? c3y : c3n;
#endif
}

/* u3_blob_set_floor(): set the free bytes an upload must leave on disk.
*/
void
u3_blob_set_floor(u3_blob* lob_u, c3_d flo_d)
{
  lob_u->flo_d = flo_d;
}

/* u3_blob_has_room(): c3y if free disk space exceeds the configured floor.
*/
c3_o
u3_blob_has_room(u3_blob* lob_u)
{
  return lob_u ? _blob_room(lob_u) : c3n;
}

/* u3_blob_wtr_open(): begin a streaming blob upload.
*/
u3_blob_wtr*
u3_blob_wtr_open(u3_blob* lob_u)
{
  if ( c3n == _blob_room(lob_u) ) {
    fprintf(stderr, "blob: upload refused, free space is below the floor\r\n");
    return 0;
  }

  u3_blob_wtr* w = c3_calloc(sizeof(*w));
  u3_blob_ref(lob_u);
  w->lob_u = lob_u;

  uint64_t id = __sync_fetch_and_add(&lob_u->seq, 1);
  snprintf(w->tmp_c, sizeof(w->tmp_c), "%s/%s_s_%" PRIu64 ".dat",
           lob_u->tmp_c, lob_u->role_c, id);

  w->fd = open(w->tmp_c, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_BINARY, 0644);
  if ( w->fd < 0 ) {
    u3_blob_close(lob_u);
    c3_free(w);
    return 0;
  }
  w->chk_d   = _BLOB_FLOOR_STEP;
  w->cvs_cap = 256;
  w->cvs_buf = c3_malloc(w->cvs_cap * 32);
  return w;
}

static c3_o
_wtr_flush_vu(u3_blob_wtr* w, bool is_final)
{
  if ( (0 == w->vu_fill) && (!is_final || (w->vu_idx > 0)) ) return c3y;
  if ( (w->vu_fill > 0) &&
       (0 != u3_bao_write_all(w->fd, w->vu_buf, w->vu_fill)) )
  {
    w->failed = true;
    return c3n;
  }
  if ( w->cvs_cnt == w->cvs_cap ) {
    w->cvs_cap <<= 1;
    w->cvs_buf = c3_realloc(w->cvs_buf, w->cvs_cap * 32);
  }

  bool single_root = (0 == w->vu_idx) && is_final;
  u3_bao_vu_cv(w->vu_buf, w->vu_fill, w->vu_idx, single_root,
               w->cvs_buf + w->cvs_cnt * 32);

  w->cvs_cnt++;
  w->total_len += w->vu_fill;
  w->vu_idx++;
  w->vu_fill = 0;
  return c3y;
}

/* u3_blob_wtr_write(): append bytes to a streaming blob upload.
*/
c3_o
u3_blob_wtr_write(u3_blob_wtr* w, const c3_y* byt_y, size_t len_i)
{
  if ( !w || w->failed ) return c3n;

  if ( (w->total_len + w->vu_fill) >= w->chk_d ) {
    if ( c3n == _blob_room(w->lob_u) ) {
      fprintf(stderr, "blob: upload stopped, free space is below the floor\r\n");
      w->failed = true;
      return c3n;
    }
    w->chk_d += _BLOB_FLOOR_STEP;
  }

  for ( size_t off = 0; off < len_i; ) {
    if ( (U3_BAO_VU_SIZE == w->vu_fill) && (c3n == _wtr_flush_vu(w, false)) ) {
      return c3n;
    }
    size_t room = U3_BAO_VU_SIZE - w->vu_fill;
    size_t take = (len_i - off > room) ? room : (len_i - off);
    memcpy(w->vu_buf + w->vu_fill, byt_y + off, take);
    w->vu_fill += take;
    off += take;
  }
  return c3y;
}

/* u3_blob_wtr_done(): commit a streaming upload durably and return root and length.
*/
c3_o
u3_blob_wtr_done(u3_blob_wtr* w, c3_y out_rot_y[32], c3_d* out_len_d)
{
  if ( !w ) return c3n;
  u3_blob* lob_u = w->lob_u;

  if ( w->failed || (c3n == _wtr_flush_vu(w, true)) ) {
    u3_blob_wtr_abort(w);
    return c3n;
  }

  if ( 0 != c3_sync(w->fd) ) {
    u3_blob_wtr_abort(w);
    return c3n;
  }
  close(w->fd);
  w->fd = -1;

  uint64_t total_len  = w->total_len;
  size_t   nu         = w->cvs_cnt;
  size_t   pair_bytes = (nu > 1) ? ((nu - 1) * 64) : 0;
  uint8_t* pairs      = pair_bytes ? c3_malloc(pair_bytes) : NULL;
  uint8_t  rot[32];
  u3_bao_build_tree(w->cvs_buf, nu, pairs, rot);
  c3_free(w->cvs_buf);

  bool ok = _publish_cas_file(lob_u, w->tmp_c, rot, total_len, pairs, pair_bytes);
  c3_free(pairs);
  c3_free(w);
  u3_blob_close(lob_u);
  if ( !ok ) return c3n;

  memcpy(out_rot_y, rot, 32);
  if ( out_len_d ) *out_len_d = total_len;
  return c3y;
}

/* u3_blob_wtr_abort(): discard an incomplete streaming upload.
*/
void
u3_blob_wtr_abort(u3_blob_wtr* w)
{
  if ( !w ) return;
  u3_blob* lob_u = w->lob_u;
  if ( w->fd >= 0 ) close(w->fd);
  unlink(w->tmp_c);
  c3_free(w->cvs_buf);
  c3_free(w);
  u3_blob_close(lob_u);
}

/* u3_blob_has(): c3y if [rot_y] exists, writing length to [out_len_d].
*/
c3_o
u3_blob_has(u3_blob* lob_u, const c3_y rot_y[32], c3_d* out_len_d)
{
  char cas_p[768];
  _sub_paths(lob_u->cas_c, rot_y, NULL, 0, cas_p, sizeof(cas_p));
  struct stat sb;
  if ( 0 == stat(cas_p, &sb) ) {
    if ( out_len_d ) *out_len_d = (c3_d)sb.st_size;
    return c3y;
  }
  return c3n;
}

/* u3_blob_read_range(): read and Merkle-verify [len_d] bytes at [off_d].
*/
c3_o
u3_blob_read_range(u3_blob* lob_u, const c3_y rot_y[32],
                   c3_d off_d, c3_y* dst_y, c3_d len_d)
{
  int      fd     = -1;
  uint8_t* cvs    = NULL;
  uint8_t* vu_buf = NULL;
  c3_o     ok     = c3n;

  char cas_p[768];
  _sub_paths(lob_u->cas_c, rot_y, NULL, 0, cas_p, sizeof(cas_p));
  fd = open(cas_p, O_RDONLY | O_CLOEXEC | O_BINARY);
  if ( fd < 0 ) goto out;

  struct stat sb;
  if ( 0 != fstat(fd, &sb) ) goto out;
  uint64_t total = (uint64_t)sb.st_size;

  if ( (off_d > total) || (len_d > total - off_d) ) goto out;
  if ( 0 == len_d ) { ok = c3y; goto out; }

  size_t nu       = total ? (size_t)((total + U3_BAO_VU_SIZE - 1) / U3_BAO_VU_SIZE) : 1;
  size_t vu0      = (size_t)(off_d / U3_BAO_VU_SIZE);
  size_t vu1      = (size_t)((off_d + len_d - 1) / U3_BAO_VU_SIZE);
  bool   have_cvs = false;
  cvs = c3_malloc((vu1 - vu0 + 1) * 32);

  if ( 1 == nu ) {
    memcpy(cvs, rot_y, 32);
    have_cvs = true;
  }
  else {
    char bao_p[768];
    _sub_paths(lob_u->bao_c, rot_y, NULL, 0, bao_p, sizeof(bao_p));
    int bfd = open(bao_p, O_RDONLY | O_CLOEXEC | O_BINARY);
    if ( bfd >= 0 ) {
      struct stat bsb;
      if ( (0 == fstat(bfd, &bsb)) &&
           ((uint64_t)bsb.st_size == (uint64_t)(nu - 1) * 64ULL) )
      {
        have_cvs = u3_bao_verify_cvs(bfd, NULL, 0, nu, rot_y, vu0, vu1, cvs);
      }
      close(bfd);
    }
    if ( !have_cvs ) {
      have_cvs = _heal_bao_from_cas(lob_u, fd, total, rot_y, vu0, vu1, cvs);
    }
  }

  if ( !have_cvs ) goto out;

  //  always pread into a heap bounce buffer, verify, then memcpy to [dst_y].
  //  [dst_y] may point into a protected loom slab where pread returns EFAULT
  //  instead of invoking the loom page-fault handler.
  //
  vu_buf = _vu_buf_take(lob_u);

  size_t copied = 0;
  for ( size_t v = vu0; v <= vu1; v++ ) {
    uint64_t voff   = (uint64_t)v * U3_BAO_VU_SIZE;
    size_t   vlen   = (size_t)c3_min(total - voff, (uint64_t)U3_BAO_VU_SIZE);
    uint64_t cstart = (off_d > voff) ? (off_d - voff) : 0;
    size_t   ctake  = c3_min(vlen - (size_t)cstart, (size_t)len_d - copied);

    if ( 0 != u3_bao_pread_all(fd, vu_buf, vlen, voff) ) goto out;

    uint8_t got[32];
    u3_bao_vu_cv(vu_buf, vlen, v, (1 == nu), got);
    if ( 0 != memcmp(got, cvs + (v - vu0) * 32, 32) ) goto out;

    memcpy(dst_y + copied, vu_buf + cstart, ctake);
    copied += ctake;
  }
  ok = c3y;

out:
  _vu_buf_drop(lob_u, vu_buf);
  c3_free(cvs);
  if ( fd >= 0 ) close(fd);
  return ok;
}

static int
_cmp_root32(const void* a, const void* b)
{
  return memcmp(a, b, 32);
}

typedef void (*_shard_cb)(const char* path, const uint8_t rot[32], void* ctx);

static void
_walk_shards(const char* root_c, _shard_cb cb, void* ctx)
{
  DIR* d1 = opendir(root_c);
  if ( !d1 ) return;

  struct dirent *e1, *e2, *e3;
  while ( NULL != (e1 = readdir(d1)) ) {
    if ( !_is_hex2(e1->d_name) ) continue;
    char p1[700];
    snprintf(p1, sizeof(p1), "%s/%.2s", root_c, e1->d_name);
    DIR* d2 = opendir(p1);
    if ( !d2 ) continue;

    while ( NULL != (e2 = readdir(d2)) ) {
      if ( !_is_hex2(e2->d_name) ) continue;
      char p2[720];
      snprintf(p2, sizeof(p2), "%s/%.2s", p1, e2->d_name);
      DIR* d3 = opendir(p2);
      if ( !d3 ) continue;

      while ( NULL != (e3 = readdir(d3)) ) {
        uint8_t rot[32];
        if ( c3n == u3_blob_unhex(e3->d_name, rot) ) continue;
        char full[800];
        snprintf(full, sizeof(full), "%s/%.64s", p2, e3->d_name);
        cb(full, rot, ctx);
      }
      closedir(d3);
    }
    closedir(d2);
  }
  closedir(d1);
}

typedef struct {
  u3_blob*           lob_u;
  const uint8_t*     sorted;
  size_t             cnt_i;
  bool               dry;
  time_t             now_t;
  uint64_t           grace_sec;
  u3_blob_gc_report* rep;
} _gc_ctx;

static void
_gc_cas_cb(const char* cas_p, const uint8_t rot[32], void* ctx_v)
{
  _gc_ctx*    g = ctx_v;
  struct stat sb;
  if ( 0 != stat(cas_p, &sb) ) return;

  bool keep = (g->sorted && bsearch(rot, g->sorted, g->cnt_i, 32, _cmp_root32)) ||
              _in_grace(sb.st_mtime, g->now_t, g->grace_sec);
  if ( keep ) {
    g->rep->cas_live_d++;
    return;
  }

  if ( !g->dry ) {
    char bao_p[960];
    _sub_paths(g->lob_u->bao_c, rot, NULL, 0, bao_p, sizeof(bao_p));
    if ( 0 != unlink(cas_p) ) return;
    unlink(bao_p);
  }
  g->rep->cas_dead_d++;
  g->rep->cas_freed_d += (uint64_t)sb.st_size;
}

static void
_gc_bao_cb(const char* bao_p, const uint8_t rot[32], void* ctx_v)
{
  _gc_ctx* g = ctx_v;
  char     cas_p[960];
  _sub_paths(g->lob_u->cas_c, rot, NULL, 0, cas_p, sizeof(cas_p));
  struct stat sb;
  if ( 0 == stat(cas_p, &sb) ) return;
  if ( (0 == stat(bao_p, &sb)) &&
       !_in_grace(sb.st_mtime, g->now_t, g->grace_sec) )
  {
    unlink(bao_p);
  }
}

/* u3_blob_gc_sweep(): offline mark-and-sweep across cas/ and orphan bao/.
*/
c3_o
u3_blob_gc_sweep(u3_blob*           lob_u,
                 const c3_y*        liv_y,
                 size_t             cnt_i,
                 c3_o               dry_o,
                 c3_d               grace_sec_d,
                 u3_blob_gc_report* out_rep_u)
{
  //  ponytail: offline stop-the-world GC with no live leases. add
  //  lease-based online GC if offline pauses grow too long.
  //
  u3_blob_gc_report rep   = {0};
  bool              dry   = (c3y == dry_o);
  time_t            now_t = time(NULL);

  uint8_t* sorted = NULL;
  if ( cnt_i > 0 ) {
    sorted = c3_malloc(cnt_i * 32);
    memcpy(sorted, liv_y, cnt_i * 32);
    qsort(sorted, cnt_i, 32, _cmp_root32);
    size_t uniq_i = 0;
    for ( size_t i = 0; i < cnt_i; i++ ) {
      if ( (0 == uniq_i) ||
           (0 != memcmp(sorted + (uniq_i - 1u) * 32u, sorted + i * 32u, 32u)) )
      {
        if ( uniq_i != i ) {
          memcpy(sorted + uniq_i * 32u, sorted + i * 32u, 32u);
        }
        uniq_i++;
      }
    }
    cnt_i = uniq_i;
  }

  _gc_ctx g = {
    .lob_u     = lob_u,
    .sorted    = sorted,
    .cnt_i     = cnt_i,
    .dry       = dry,
    .now_t     = now_t,
    .grace_sec = grace_sec_d,
    .rep       = &rep
  };
  _walk_shards(lob_u->cas_c, _gc_cas_cb, &g);
  if ( !dry ) {
    _walk_shards(lob_u->bao_c, _gc_bao_cb, &g);
  }

  c3_free(sorted);
  if ( out_rep_u ) *out_rep_u = rep;
  return c3y;
}

/* u3_blob_hex(): format 32-byte root as 64 lowercase hex chars.
*/
void
u3_blob_hex(const c3_y rot_y[32], c3_c out_c[65])
{
  static const char hx[] = "0123456789abcdef";
  for ( int i = 0; i < 32; i++ ) {
    out_c[i * 2]     = hx[rot_y[i] >> 4];
    out_c[i * 2 + 1] = hx[rot_y[i] & 15];
  }
  out_c[64] = '\0';
}

/* u3_blob_unhex(): parse 64 hex chars into 32-byte root.
*/
c3_o
u3_blob_unhex(const c3_c* hex_c, c3_y out_rot_y[32])
{
  if ( !hex_c || (64 != strlen(hex_c)) ) return c3n;
  for ( int i = 0; i < 32; i++ ) {
    int hi = _hex_val((unsigned char)hex_c[i * 2]);
    int lo = _hex_val((unsigned char)hex_c[i * 2 + 1]);
    if ( (hi < 0) || (lo < 0) ) return c3n;
    out_rot_y[i] = (c3_y)((hi << 4) | lo);
  }
  return c3y;
}

/* u3_blob_parse_blot(): parse [%blob type len root] handle cell.
*/
c3_o
u3_blob_parse_blot(u3_noun non, c3_d* len_d, c3_y rot_y[32])
{
  u3_noun t, l, r;
  c3_d    ld = 0;

  if (  (c3n == u3r_pqr(non, c3__blob, &t, &l, &r))
     || (c3n == u3a_is_atom(r))
     || (c3n == u3r_safe_chub(l, &ld))
     || (u3r_met(3, r) > 32) )
  {
    return c3n;
  }
  if ( len_d ) *len_d = ld;
  if ( rot_y ) {
    memset(rot_y, 0, 32);
    u3r_bytes(0, 32, rot_y, r);
  }
  return c3y;
}

/* u3_blob_thin_put_cb(): thin event-log put callback.
*/
c3_o
u3_blob_thin_put_cb(void* ctx_v, const c3_y* byt_y, c3_d len_d, c3_y rot_y[32])
{
  return ctx_v ? u3_blob_put_bytes((u3_blob*)ctx_v, byt_y, len_d, rot_y) : c3n;
}

/* u3_blob_thin_get_cb(): thin event-log get callback.
*/
c3_o
u3_blob_thin_get_cb(void* ctx_v, const c3_y rot_y[32], c3_d len_d, c3_y* out_y)
{
  u3_blob* lob_u    = ctx_v;
  c3_d     stored_d = 0;

  if ( !lob_u || (c3n == u3_blob_has(lob_u, rot_y, &stored_d)) ||
       (stored_d != len_d) )
  {
    return c3n;
  }
  if ( !out_y ) return c3y;
  return u3_blob_read_range(lob_u, rot_y, 0, out_y, len_d);
}
