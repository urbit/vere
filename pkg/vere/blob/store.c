/// @file

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "blob.h"
#include "blob/bao.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>

#ifdef U3_OS_windows
#include <windows.h>
#endif

#define _BLOB_DEFAULT_THRESH (2ULL * 1024ULL * 1024ULL)
#define _BLOB_PACK_MAX       (256ULL * 1024ULL * 1024ULL)
#define _BLOB_REC_MAGIC      0x55423032u
#define _BLOB_CAS_MAX_HEAL   (16ULL * 1024ULL * 1024ULL * 1024ULL)
#define _BLOB_NUM_ROLES      3

typedef struct __attribute__((packed)) {
  uint32_t magic;
  uint32_t len;
  uint32_t bao_len;
  uint32_t hdr_crc;
  uint8_t  key[32];
} _rec_hdr_t;

typedef struct {
  uint8_t b[32];
} _blob_key_t;

typedef struct {
  uint64_t off;
  uint32_t len;
  uint32_t bao_len;
  uint32_t pack_id;
  uint8_t  role_tag;
} _blob_val_t;

static inline uint64_t
_blob_key_hash(_blob_key_t k)
{
  uint64_t v;
  memcpy(&v, k.b, 8);
  v ^= v >> 33;
  v *= 0xff51afd7ed558ccdULL;
  return v ^ (v >> 33);
}

static inline bool
_blob_key_cmpr(_blob_key_t a, _blob_key_t b)
{
  return 0 == memcmp(a.b, b.b, 32);
}

#define NAME    _blob_ht
#define KEY_TY  _blob_key_t
#define VAL_TY  _blob_val_t
#define HASH_FN _blob_key_hash
#define CMPR_FN _blob_key_cmpr
#include "verstable.h"

typedef struct {
  uint64_t scanned_pos;
  uint64_t file_sz;
  uint64_t ino;
  int64_t  mtime;
} _wm_val_t;

#define NAME    _pack_wm
#define KEY_TY  uint64_t
#define VAL_TY  _wm_val_t
#define HASH_FN vt_hash_integer
#define CMPR_FN vt_cmpr_integer
#include "verstable.h"

//  lock order: pack_mu before idx_rw. cas and bao reads take no locks.
//
struct _u3_blob {
  uint64_t thresh_d;
  uint8_t  role_tag;
  char     role_c[16];
  char     cas_c[576];
  char     bao_c[576];
  char     pack_c[576];
  char     tmp_c[576];

  pthread_mutex_t  pack_mu;
  uint32_t         act_pid;
  int              act_pfd;
  uint64_t         act_poff;

  pthread_rwlock_t idx_rw;
  _blob_ht         ht;
  _pack_wm         wm;

  uint32_t refs;
  uint64_t seq;
};

struct _u3_blob_wtr {
  u3_blob* lob_u;
  int      fd;
  char     tmp_c[768];
  uint8_t  vu_buf[U3_BAO_VU_SIZE];
  size_t   vu_fill;
  uint64_t vu_idx;
  uint64_t total_len;
  uint8_t* cvs_buf;
  size_t   cvs_cap;
  size_t   cvs_cnt;
  bool     failed;
};

static inline uint64_t
_wm_key(uint8_t rtag, uint32_t pid)
{
  return ((uint64_t)rtag << 32) | (uint64_t)pid;
}

static inline _blob_key_t
_make_key(const uint8_t rot[32])
{
  _blob_key_t k;
  memcpy(k.b, rot, 32);
  return k;
}

static uint32_t
_rec_hdr_crc(const _rec_hdr_t* h)
{
  uLong c = crc32(0L, Z_NULL, 0);
  c = crc32(c, (const Bytef*)h, 12);
  c = crc32(c, (const Bytef*)h->key, 32);
  return (uint32_t)c;
}

static void
_rec_hdr_init(_rec_hdr_t* h, uint32_t len, uint32_t bao_len, const uint8_t key[32])
{
  h->magic   = _BLOB_REC_MAGIC;
  h->len     = len;
  h->bao_len = bao_len;
  memcpy(h->key, key, 32);
  h->hdr_crc = _rec_hdr_crc(h);
}

static uint8_t
_role_to_tag(const char* r)
{
  return (r && (0 == strcmp(r, "king"))) ? 2 : 1;
}

static const char*
_tag_to_role(uint8_t t)
{
  return (2 == t) ? "king" : "mars";
}

static int
_blob_rename(const char* src, const char* dst)
{
#ifdef U3_OS_windows
  return MoveFileExA(src, dst, MOVEFILE_REPLACE_EXISTING) ? 0 : -1;
#else
  return rename(src, dst);
#endif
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

  size_t start = ((n >= 2) && (':' == tmp[1])) ? 3 : 1;
  for ( size_t i = start; i <= n; i++ ) {
    if ( (i == n) || ('/' == tmp[i]) || ('\\' == tmp[i]) ) {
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

static void
_pack_path(u3_blob* lob_u, uint8_t rtag, uint32_t pid, char* out, size_t n)
{
  snprintf(out, n, "%s/pack_%s_%06u.pack",
           lob_u->pack_c, _tag_to_role(rtag), pid);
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

/* _scan_pack_tail_locked(): index valid records in [pfd] from [pos].
*/
static uint64_t
_scan_pack_tail_locked(u3_blob* lob_u, int pfd, uint64_t pack_sz, uint64_t pos,
                       uint8_t rtag, uint32_t pid)
{
  while ( pos + sizeof(_rec_hdr_t) <= pack_sz ) {
    _rec_hdr_t rh;
    if ( 0 != u3_bao_pread_all(pfd, &rh, sizeof(rh), pos) ) break;
    if ( (_BLOB_REC_MAGIC != rh.magic) || (_rec_hdr_crc(&rh) != rh.hdr_crc) ) break;
    uint64_t next = pos + sizeof(rh) + (uint64_t)rh.bao_len + (uint64_t)rh.len;
    if ( next > pack_sz ) break;

    _blob_val_t v = {
      .off      = pos + sizeof(rh) + (uint64_t)rh.bao_len,
      .len      = rh.len,
      .bao_len  = rh.bao_len,
      .pack_id  = pid,
      .role_tag = rtag
    };
    _blob_ht_insert(&lob_u->ht, _make_key(rh.key), v);
    pos = next;
  }
  return pos;
}

/* _scan_all_packs_locked(): scan packs not yet covered by [lob_u->wm].
*/
static void
_scan_all_packs_locked(u3_blob* lob_u)
{
  //  ponytail: scans .pack headers without .idx sidecars and skips unchanged
  //  packs via [wm]. add a persistent index if cold boot scans grow slow.
  //
  DIR* pd = opendir(lob_u->pack_c);
  if ( !pd ) return;

  struct dirent* de;
  while ( NULL != (de = readdir(pd)) ) {
    char     rbuf[16];
    unsigned pid = 0;
    if ( 2 != sscanf(de->d_name, "pack_%15[^_]_%u.pack", rbuf, &pid) ) continue;
    if ( (0 != strcmp(rbuf, "mars")) && (0 != strcmp(rbuf, "king")) ) continue;
    uint8_t rtag = _role_to_tag(rbuf);

    char pp[768];
    _pack_path(lob_u, rtag, pid, pp, sizeof(pp));
    struct stat psb;
    if ( 0 != stat(pp, &psb) ) continue;

    uint64_t     pack_sz = (uint64_t)psb.st_size;
    uint64_t     ino     = (uint64_t)psb.st_ino;
    int64_t      mtime   = (int64_t)psb.st_mtime;
    uint64_t     wkey    = _wm_key(rtag, pid);
    _pack_wm_itr witr    = _pack_wm_get(&lob_u->wm, wkey);
    if ( !_pack_wm_is_end(witr) &&
         (witr.data->val.file_sz == pack_sz) &&
         (witr.data->val.ino == ino) &&
         (witr.data->val.mtime == mtime) )
    {
      continue;
    }

    int pfd = open(pp, O_RDONLY | O_CLOEXEC);
    if ( pfd < 0 ) continue;
    if ( 0 != fstat(pfd, &psb) ) { close(pfd); continue; }
    pack_sz = (uint64_t)psb.st_size;
    ino     = (uint64_t)psb.st_ino;
    mtime   = (int64_t)psb.st_mtime;

    uint64_t start_pos = 0;
    if ( !_pack_wm_is_end(witr) &&
         (witr.data->val.ino == ino) &&
         (pack_sz >= witr.data->val.file_sz) )
    {
      start_pos = witr.data->val.scanned_pos;
    }

    uint64_t end_pos = _scan_pack_tail_locked(lob_u, pfd, pack_sz, start_pos,
                                              rtag, pid);
    close(pfd);

    _wm_val_t wv = {
      .scanned_pos = end_pos,
      .file_sz     = pack_sz,
      .ino         = ino,
      .mtime       = mtime
    };
    _pack_wm_insert(&lob_u->wm, wkey, wv);
  }
  closedir(pd);
}

/* _rebuild_index(): discard cached pack index and rescan pack/.
*/
static void
_rebuild_index(u3_blob* lob_u)
{
  pthread_rwlock_wrlock(&lob_u->idx_rw);
  _blob_ht_clear(&lob_u->ht);
  _pack_wm_clear(&lob_u->wm);
  _scan_all_packs_locked(lob_u);
  pthread_rwlock_unlock(&lob_u->idx_rw);
}

/* _rotate_pack_locked(): sync current active pack and open next sequence id.
*/
static int
_rotate_pack_locked(u3_blob* lob_u)
{
  uint32_t next_pid = lob_u->act_pid + 1;
  char     pp[768];
  _pack_path(lob_u, lob_u->role_tag, next_pid, pp, sizeof(pp));
  int fd = open(pp, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
  if ( fd < 0 ) return -errno;

  //  the new pack's directory entry must be durable before any record in
  //  it is acknowledged
  //
  int rc = _fsync_dir(lob_u->pack_c);
  if ( rc ) {
    close(fd);
    unlink(pp);
    return rc;
  }

  if ( lob_u->act_pfd >= 0 ) {
    (void)c3_sync(lob_u->act_pfd);
    close(lob_u->act_pfd);
  }
  lob_u->act_pid  = next_pid;
  lob_u->act_pfd  = fd;
  lob_u->act_poff = 0;
  return 0;
}

static void
_write_bao_cache(u3_blob* lob_u, const uint8_t rot[32],
                 const uint8_t* pairs, size_t pair_bytes)
{
  if ( 0 == pair_bytes ) return;

  char bp[768], par[768], tmp[768];
  _sub_paths(lob_u->bao_c, rot, par, sizeof(par), bp, sizeof(bp));
  if ( 0 != _mkdir_p(par) ) return;

  uint64_t id = __sync_fetch_and_add(&lob_u->seq, 1);
  snprintf(tmp, sizeof(tmp), "%s/%s_bao_%" PRIu64 ".tmp",
           lob_u->tmp_c, lob_u->role_c, id);

  int fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
  if ( fd < 0 ) return;
  int rc = u3_bao_write_all(fd, pairs, pair_bytes);
  close(fd);
  if ( (0 != rc) || (0 != _blob_rename(tmp, bp)) ) unlink(tmp);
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

  struct stat sb;
  if ( (0 == stat(cas_p, &sb)) && ((uint64_t)sb.st_size == total_len) ) {
    unlink(tmp_p);
  }
  else {
    if ( 0 != _blob_rename(tmp_p, cas_p) ) {
      unlink(tmp_p);
      return false;
    }
    if ( 0 != _fsync_dir(par_p) ) {
      return false;
    }
  }
  _write_bao_cache(lob_u, rot, pairs, pair_bytes);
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
u3_blob_open(const c3_c* dir_c, const c3_c* role_c, c3_d thresh_d)
{
  if ( !dir_c || (strlen(dir_c) + 16 >= sizeof(((u3_blob*)0)->cas_c)) ) {
    return 0;
  }

  u3_blob* lob_u = c3_calloc(sizeof(*lob_u));
  lob_u->refs     = 1;
  lob_u->thresh_d = thresh_d ? thresh_d : _BLOB_DEFAULT_THRESH;
  if ( lob_u->thresh_d > _BLOB_PACK_MAX - (1ULL << 20) ) {
    lob_u->thresh_d = _BLOB_PACK_MAX - (1ULL << 20);
  }
  lob_u->role_tag = _role_to_tag(role_c);
  snprintf(lob_u->role_c, sizeof(lob_u->role_c), "%s",
           _tag_to_role(lob_u->role_tag));
  lob_u->act_pfd = -1;

  snprintf(lob_u->cas_c,  sizeof(lob_u->cas_c),  "%s/cas",  dir_c);
  snprintf(lob_u->bao_c,  sizeof(lob_u->bao_c),  "%s/bao",  dir_c);
  snprintf(lob_u->pack_c, sizeof(lob_u->pack_c), "%s/pack", dir_c);
  snprintf(lob_u->tmp_c,  sizeof(lob_u->tmp_c),  "%s/tmp",  dir_c);

  if ( _mkdir_p(lob_u->cas_c) || _mkdir_p(lob_u->bao_c) ||
       _mkdir_p(lob_u->pack_c) || _mkdir_p(lob_u->tmp_c) )
  {
    c3_free(lob_u);
    return 0;
  }

  pthread_mutex_init(&lob_u->pack_mu, NULL);
  pthread_rwlock_init(&lob_u->idx_rw, NULL);
  _blob_ht_init(&lob_u->ht);
  _pack_wm_init(&lob_u->wm);

  char ppat[64];
  snprintf(ppat, sizeof(ppat), "pack_%s_%%u.pack", lob_u->role_c);
  DIR* d = opendir(lob_u->pack_c);
  if ( d ) {
    struct dirent* de;
    while ( NULL != (de = readdir(d)) ) {
      unsigned id = 0;
      if ( (1 == sscanf(de->d_name, ppat, &id)) && (id > lob_u->act_pid) ) {
        lob_u->act_pid = id;
      }
    }
    closedir(d);
  }

  //  sweep orphan staging files left by this role before crash
  //
  d = opendir(lob_u->tmp_c);
  if ( d ) {
    size_t rlen = strlen(lob_u->role_c);
    struct dirent* de;
    char p[1024];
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

  pthread_rwlock_wrlock(&lob_u->idx_rw);
  _scan_all_packs_locked(lob_u);
  pthread_rwlock_unlock(&lob_u->idx_rw);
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

  pthread_mutex_lock(&lob_u->pack_mu);
  if ( lob_u->act_pfd >= 0 ) {
    (void)c3_sync(lob_u->act_pfd);
    close(lob_u->act_pfd);
  }
  pthread_mutex_unlock(&lob_u->pack_mu);

  _blob_ht_cleanup(&lob_u->ht);
  _pack_wm_cleanup(&lob_u->wm);
  pthread_mutex_destroy(&lob_u->pack_mu);
  pthread_rwlock_destroy(&lob_u->idx_rw);
  c3_free(lob_u);
}

/* u3_blob_refresh(): scan new pack records appended by other processes.
*/
void
u3_blob_refresh(u3_blob* lob_u)
{
  pthread_rwlock_wrlock(&lob_u->idx_rw);
  _scan_all_packs_locked(lob_u);
  pthread_rwlock_unlock(&lob_u->idx_rw);
}

static c3_o
_put_cas(u3_blob* lob_u, const uint8_t* byt_y, uint64_t len_d,
         const uint8_t rot[32], const uint8_t* pairs, size_t pair_bytes)
{
  char cas_p[768];
  _sub_paths(lob_u->cas_c, rot, NULL, 0, cas_p, sizeof(cas_p));
  struct stat sb;
  if ( (0 == stat(cas_p, &sb)) && ((uint64_t)sb.st_size == len_d) ) {
    return c3y;
  }

  uint64_t id = __sync_fetch_and_add(&lob_u->seq, 1);
  char tmp_p[768];
  snprintf(tmp_p, sizeof(tmp_p), "%s/%s_d_%" PRIu64 ".dat",
           lob_u->tmp_c, lob_u->role_c, id);

  int fd = open(tmp_p, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
  if ( fd < 0 ) return c3n;

  int rc = u3_bao_write_all(fd, byt_y, (size_t)len_d);
  if ( (0 == rc) && (0 != c3_sync(fd)) ) rc = -errno;
  close(fd);
  if ( 0 != rc ) {
    unlink(tmp_p);
    return c3n;
  }
  return _publish_cas_file(lob_u, tmp_p, rot, len_d, pairs, pair_bytes)
         ? c3y : c3n;
}

static c3_o
_put_pack(u3_blob* lob_u, const uint8_t* byt_y, uint64_t len_d,
          const uint8_t rot[32], const uint8_t* pairs, size_t pair_bytes)
{
  pthread_mutex_lock(&lob_u->pack_mu);

  pthread_rwlock_rdlock(&lob_u->idx_rw);
  _blob_ht_itr itr   = _blob_ht_get(&lob_u->ht, _make_key(rot));
  bool         found = !_blob_ht_is_end(itr) && (itr.data->val.len == (uint32_t)len_d);
  _blob_val_t  ex    = found ? itr.data->val : (_blob_val_t){0};
  pthread_rwlock_unlock(&lob_u->idx_rw);

  if ( found && (ex.role_tag != lob_u->role_tag) ) {
    char pp[768];
    _pack_path(lob_u, ex.role_tag, ex.pack_id, pp, sizeof(pp));
    struct stat psb;
    if ( 0 != stat(pp, &psb) ) found = false;
  }
  if ( found ) {
    pthread_mutex_unlock(&lob_u->pack_mu);
    return c3y;
  }

  uint64_t rec_sz = sizeof(_rec_hdr_t) + pair_bytes + len_d;
  if ( (lob_u->act_pfd < 0) || (lob_u->act_poff + rec_sz > _BLOB_PACK_MAX) ) {
    if ( 0 != _rotate_pack_locked(lob_u) ) {
      pthread_mutex_unlock(&lob_u->pack_mu);
      return c3n;
    }
  }

  _rec_hdr_t rh;
  _rec_hdr_init(&rh, (uint32_t)len_d, (uint32_t)pair_bytes, rot);

  uint64_t start_off = lob_u->act_poff;
  uint64_t pay_off   = start_off + sizeof(rh) + pair_bytes;
  int      rc        = u3_bao_write_all(lob_u->act_pfd, &rh, sizeof(rh));
  if ( (0 == rc) && pair_bytes ) {
    rc = u3_bao_write_all(lob_u->act_pfd, pairs, pair_bytes);
  }
  if ( (0 == rc) && len_d ) {
    rc = u3_bao_write_all(lob_u->act_pfd, byt_y, (size_t)len_d);
  }
  if ( (0 == rc) && (0 != c3_sync(lob_u->act_pfd)) ) {
    rc = -errno;
  }

  if ( 0 != rc ) {
    (void)ftruncate(lob_u->act_pfd, (off_t)start_off);
    (void)lseek(lob_u->act_pfd, (off_t)start_off, SEEK_SET);
    pthread_mutex_unlock(&lob_u->pack_mu);
    return c3n;
  }

  lob_u->act_poff += rec_sz;
  _blob_val_t v = {
    .off      = pay_off,
    .len      = (uint32_t)len_d,
    .bao_len  = (uint32_t)pair_bytes,
    .pack_id  = lob_u->act_pid,
    .role_tag = lob_u->role_tag
  };
  struct stat psb;
  bool        have_st = (0 == fstat(lob_u->act_pfd, &psb));
  _wm_val_t   wv      = {
    .scanned_pos = lob_u->act_poff,
    .file_sz     = lob_u->act_poff,
    .ino         = have_st ? (uint64_t)psb.st_ino : 0,
    .mtime       = have_st ? (int64_t)psb.st_mtime : 0
  };

  pthread_rwlock_wrlock(&lob_u->idx_rw);
  _blob_ht_insert(&lob_u->ht, _make_key(rot), v);
  if ( have_st ) {
    _pack_wm_insert(&lob_u->wm, _wm_key(lob_u->role_tag, lob_u->act_pid), wv);
  }
  pthread_rwlock_unlock(&lob_u->idx_rw);

  pthread_mutex_unlock(&lob_u->pack_mu);
  return c3y;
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

  c3_o ok = (len_d >= lob_u->thresh_d)
            ? _put_cas(lob_u, byt_y, len_d, rot, pairs, pair_bytes)
            : _put_pack(lob_u, byt_y, len_d, rot, pairs, pair_bytes);
  c3_free(pairs);
  return ok;
}

/* u3_blob_wtr_open(): begin a streaming blob upload.
*/
u3_blob_wtr*
u3_blob_wtr_open(u3_blob* lob_u)
{
  u3_blob_wtr* w = c3_calloc(sizeof(*w));
  u3_blob_ref(lob_u);
  w->lob_u = lob_u;

  uint64_t id = __sync_fetch_and_add(&lob_u->seq, 1);
  snprintf(w->tmp_c, sizeof(w->tmp_c), "%s/%s_s_%" PRIu64 ".dat",
           lob_u->tmp_c, lob_u->role_c, id);

  w->fd = open(w->tmp_c, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
  if ( w->fd < 0 ) {
    u3_blob_close(lob_u);
    c3_free(w);
    return 0;
  }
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

  for ( size_t off = 0; off < len_i; ) {
    size_t room = U3_BAO_VU_SIZE - w->vu_fill;
    size_t take = (len_i - off > room) ? room : (len_i - off);
    memcpy(w->vu_buf + w->vu_fill, byt_y + off, take);
    w->vu_fill += take;
    off += take;
    if ( (U3_BAO_VU_SIZE == w->vu_fill) && (c3n == _wtr_flush_vu(w, false)) ) {
      return c3n;
    }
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

  uint64_t total_len = w->total_len;

  //  ponytail: streams below [thresh_d] spill to tmp/ before copying into
  //  pack/ to avoid a 2 MiB buffer per upload. buffer in memory if small
  //  streaming puts become a bottleneck.
  //
  if ( total_len < lob_u->thresh_d ) {
    close(w->fd);
    w->fd = -1;

    uint8_t* tmp = c3_malloc(total_len ? (size_t)total_len : 1);
    int      rfd = open(w->tmp_c, O_RDONLY | O_CLOEXEC);
    c3_o     ok  = c3n;
    if ( rfd >= 0 ) {
      if ( (0 == total_len) ||
           (0 == u3_bao_pread_all(rfd, tmp, (size_t)total_len, 0)) )
      {
        ok = u3_blob_put_bytes(lob_u, tmp, total_len, out_rot_y);
      }
      close(rfd);
    }
    c3_free(tmp);
    unlink(w->tmp_c);
    c3_free(w->cvs_buf);
    c3_free(w);
    u3_blob_close(lob_u);
    if ( (c3y == ok) && out_len_d ) *out_len_d = total_len;
    return ok;
  }

  if ( 0 != c3_sync(w->fd) ) {
    u3_blob_wtr_abort(w);
    return c3n;
  }
  close(w->fd);
  w->fd = -1;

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

static bool
_pack_lookup_open(u3_blob* lob_u, const uint8_t rot[32],
                  _blob_val_t* out_v, int* out_fd)
{
  //  ponytail: opens and closes the pack fd per read with no fd cache. add
  //  an fd cache if concurrent packed reads stall on open and close.
  //
  pthread_rwlock_rdlock(&lob_u->idx_rw);
  _blob_ht_itr itr = _blob_ht_get(&lob_u->ht, _make_key(rot));
  bool found = !_blob_ht_is_end(itr);
  if ( found ) {
    *out_v = itr.data->val;
    char pp[768];
    _pack_path(lob_u, out_v->role_tag, out_v->pack_id, pp, sizeof(pp));
    *out_fd = open(pp, O_RDONLY | O_CLOEXEC);
  }
  pthread_rwlock_unlock(&lob_u->idx_rw);
  return found;
}

/* u3_blob_has(): c3y if [rot_y] exists, writing length to [out_len_d].
*/
c3_o
u3_blob_has(u3_blob* lob_u, const c3_y rot_y[32], c3_d* out_len_d)
{
  pthread_rwlock_rdlock(&lob_u->idx_rw);
  _blob_ht_itr itr = _blob_ht_get(&lob_u->ht, _make_key(rot_y));
  if ( !_blob_ht_is_end(itr) ) {
    if ( out_len_d ) *out_len_d = itr.data->val.len;
    pthread_rwlock_unlock(&lob_u->idx_rw);
    return c3y;
  }
  pthread_rwlock_unlock(&lob_u->idx_rw);

  char cas_p[768];
  _sub_paths(lob_u->cas_c, rot_y, NULL, 0, cas_p, sizeof(cas_p));
  struct stat sb;
  if ( 0 == stat(cas_p, &sb) ) {
    if ( out_len_d ) *out_len_d = (c3_d)sb.st_size;
    return c3y;
  }

  u3_blob_refresh(lob_u);
  pthread_rwlock_rdlock(&lob_u->idx_rw);
  itr = _blob_ht_get(&lob_u->ht, _make_key(rot_y));
  if ( !_blob_ht_is_end(itr) ) {
    if ( out_len_d ) *out_len_d = itr.data->val.len;
    pthread_rwlock_unlock(&lob_u->idx_rw);
    return c3y;
  }
  pthread_rwlock_unlock(&lob_u->idx_rw);
  return c3n;
}

/* u3_blob_read_range(): read and Merkle-verify [len_d] bytes at [off_d].
*/
c3_o
u3_blob_read_range(u3_blob* lob_u, const c3_y rot_y[32],
                   c3_d off_d, c3_y* dst_y, c3_d len_d)
{
  int         fd       = -1;
  _blob_val_t e        = {0};
  uint64_t    base_off = 0, total = 0;
  uint8_t*    cvs      = NULL;
  uint8_t*    vu_buf   = NULL;
  c3_o        ok       = c3n;

  bool is_pack = _pack_lookup_open(lob_u, rot_y, &e, &fd);
  if ( is_pack ) {
    if ( fd < 0 ) {
      //  pack may have been compacted by another role. rebuild once and retry.
      //
      _rebuild_index(lob_u);
      is_pack = _pack_lookup_open(lob_u, rot_y, &e, &fd);
      if ( !is_pack || (fd < 0) ) goto out;
    }
    base_off = e.off;
    total    = e.len;
  }
  else {
    char cas_p[768];
    _sub_paths(lob_u->cas_c, rot_y, NULL, 0, cas_p, sizeof(cas_p));
    fd = open(cas_p, O_RDONLY | O_CLOEXEC);
    if ( fd < 0 ) {
      u3_blob_refresh(lob_u);
      is_pack = _pack_lookup_open(lob_u, rot_y, &e, &fd);
      if ( !is_pack || (fd < 0) ) goto out;
      base_off = e.off;
      total    = e.len;
    }
    else {
      struct stat sb;
      if ( 0 != fstat(fd, &sb) ) goto out;
      total = (uint64_t)sb.st_size;
    }
  }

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
  else if ( is_pack ) {
    size_t exp_bao = (nu - 1) * 64;
    if ( (e.bao_len == exp_bao) && (e.off >= exp_bao) ) {
      uint8_t* pmem = c3_malloc(exp_bao);
      if ( 0 == u3_bao_pread_all(fd, pmem, exp_bao, e.off - exp_bao) ) {
        have_cvs = u3_bao_verify_cvs(-1, pmem, exp_bao, nu, rot_y, vu0, vu1, cvs);
      }
      c3_free(pmem);
    }
    if ( !have_cvs ) {
      //  inline bao is missing or corrupt. verify full packed payload against root.
      //
      uint8_t* full = c3_malloc((size_t)total);
      uint8_t  chk[32];
      if ( 0 == u3_bao_pread_all(fd, full, (size_t)total, base_off) ) {
        (void)_bao_hash_mem(full, total, chk, NULL);
        if ( 0 == memcmp(chk, rot_y, 32) ) {
          memcpy(dst_y, full + off_d, (size_t)len_d);
          ok = c3y;
        }
      }
      c3_free(full);
      goto out;
    }
  }
  else {
    char bao_p[768];
    _sub_paths(lob_u->bao_c, rot_y, NULL, 0, bao_p, sizeof(bao_p));
    int bfd = open(bao_p, O_RDONLY | O_CLOEXEC);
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

  vu_buf = c3_malloc(U3_BAO_VU_SIZE);
  size_t copied = 0;
  for ( size_t v = vu0; v <= vu1; v++ ) {
    uint64_t voff = (uint64_t)v * U3_BAO_VU_SIZE;
    size_t   vlen = (total - voff > U3_BAO_VU_SIZE)
                    ? U3_BAO_VU_SIZE : (size_t)(total - voff);
    if ( 0 != u3_bao_pread_all(fd, vu_buf, vlen, base_off + voff) ) goto out;

    uint8_t got[32];
    u3_bao_vu_cv(vu_buf, vlen, v, (1 == nu), got);
    if ( 0 != memcmp(got, cvs + (v - vu0) * 32, 32) ) goto out;

    uint64_t cstart = (off_d > voff) ? (off_d - voff) : 0;
    size_t   ctake  = vlen - (size_t)cstart;
    if ( ctake > (size_t)len_d - copied ) ctake = (size_t)len_d - copied;
    memcpy(dst_y + copied, vu_buf + cstart, ctake);
    copied += ctake;
  }
  ok = c3y;

out:
  c3_free(vu_buf);
  c3_free(cvs);
  if ( fd >= 0 ) close(fd);
  return ok;
}

static int
_cmp_root32(const void* a, const void* b)
{
  return memcmp(a, b, 32);
}

static inline bool
_pack_needs_compact(uint64_t live, uint64_t total)
{
  //  ponytail: compacts a pack once dead bytes exceed 25%. lower this ratio
  //  if pack churn leaves too much slack.
  //
  return (total > 0) && (live * 4 < total * 3);
}

static void
_gc_sweep_cas(u3_blob* lob_u, const uint8_t* sorted, size_t cnt_i,
              bool dry, time_t now_t, uint64_t grace_sec,
              u3_blob_gc_report* rep)
{
  DIR* d1 = opendir(lob_u->cas_c);
  if ( !d1 ) return;

  struct dirent *e1, *e2, *e3;
  while ( NULL != (e1 = readdir(d1)) ) {
    if ( 2 != strlen(e1->d_name) ) continue;
    char p1[700];
    snprintf(p1, sizeof(p1), "%s/%.2s", lob_u->cas_c, e1->d_name);
    DIR* d2 = opendir(p1);
    if ( !d2 ) continue;

    while ( NULL != (e2 = readdir(d2)) ) {
      if ( 2 != strlen(e2->d_name) ) continue;
      char p2[720];
      snprintf(p2, sizeof(p2), "%s/%.2s", p1, e2->d_name);
      DIR* d3 = opendir(p2);
      if ( !d3 ) continue;

      while ( NULL != (e3 = readdir(d3)) ) {
        uint8_t rot[32];
        if ( c3n == u3_blob_unhex(e3->d_name, rot) ) continue;
        char cas_p[800];
        snprintf(cas_p, sizeof(cas_p), "%s/%.64s", p2, e3->d_name);
        struct stat sb;
        if ( 0 != stat(cas_p, &sb) ) continue;

        bool keep = (sorted && bsearch(rot, sorted, cnt_i, 32, _cmp_root32)) ||
                    _in_grace(sb.st_mtime, now_t, grace_sec);
        if ( keep ) {
          rep->cas_live_d++;
          continue;
        }

        if ( !dry ) {
          char bao_p[960];
          _sub_paths(lob_u->bao_c, rot, NULL, 0, bao_p, sizeof(bao_p));
          if ( 0 != unlink(cas_p) ) continue;
          unlink(bao_p);
        }
        rep->cas_dead_d++;
        rep->cas_freed_d += (uint64_t)sb.st_size;
      }
      closedir(d3);
    }
    closedir(d2);
  }
  closedir(d1);
}

static bool
_gc_compact_packs_locked(u3_blob* lob_u, const uint8_t* sorted, size_t cnt_i,
                         bool dry, time_t now_t, uint64_t grace_sec,
                         u3_blob_gc_report* rep)
{
  uint32_t max_pid[_BLOB_NUM_ROLES] = {0};
  max_pid[lob_u->role_tag] = lob_u->act_pid;

  for ( _blob_ht_itr itr = _blob_ht_first(&lob_u->ht);
        !_blob_ht_is_end(itr);
        itr = _blob_ht_next(itr) )
  {
    _blob_val_t* e = &itr.data->val;
    if ( (e->role_tag < _BLOB_NUM_ROLES) && (e->pack_id > max_pid[e->role_tag]) ) {
      max_pid[e->role_tag] = e->pack_id;
    }
  }

  uint64_t* p_live[_BLOB_NUM_ROLES]  = {0};
  uint64_t* p_total[_BLOB_NUM_ROLES] = {0};
  uint8_t*  p_grace[_BLOB_NUM_ROLES] = {0};

  for ( int r = 1; r < _BLOB_NUM_ROLES; r++ ) {
    p_live[r]  = c3_calloc((max_pid[r] + 2) * sizeof(uint64_t));
    p_total[r] = c3_calloc((max_pid[r] + 2) * sizeof(uint64_t));
    p_grace[r] = c3_calloc((max_pid[r] + 2) * sizeof(uint8_t));
    if ( grace_sec ) {
      for ( uint32_t p = 1; p <= max_pid[r]; p++ ) {
        char pp[768];
        _pack_path(lob_u, (uint8_t)r, p, pp, sizeof(pp));
        struct stat sb;
        if ( (0 == stat(pp, &sb)) && _in_grace(sb.st_mtime, now_t, grace_sec) ) {
          p_grace[r][p] = 1;
        }
      }
    }
  }

  //  pass 1: classify live and dead entries without mutating [ht]
  //
  _blob_key_t* dead_keys = NULL;
  size_t       dead_len  = 0, dead_cap = 0;

  for ( _blob_ht_itr itr = _blob_ht_first(&lob_u->ht);
        !_blob_ht_is_end(itr);
        itr = _blob_ht_next(itr) )
  {
    _blob_val_t* e = &itr.data->val;
    if ( (e->role_tag >= _BLOB_NUM_ROLES) || (e->pack_id > max_pid[e->role_tag]) ) {
      continue;
    }
    uint64_t rwt = sizeof(_rec_hdr_t) + (uint64_t)e->bao_len + (uint64_t)e->len;
    p_total[e->role_tag][e->pack_id] += rwt;

    bool keep = p_grace[e->role_tag][e->pack_id] ||
                (sorted && bsearch(itr.data->key.b, sorted, cnt_i, 32, _cmp_root32));
    if ( keep ) {
      p_live[e->role_tag][e->pack_id] += rwt;
      rep->pack_live_d++;
    }
    else {
      rep->pack_dead_d++;
      if ( dead_len == dead_cap ) {
        dead_cap  = dead_cap ? (dead_cap << 1) : 64;
        dead_keys = c3_realloc(dead_keys, dead_cap * sizeof(_blob_key_t));
      }
      dead_keys[dead_len++] = itr.data->key;
    }
  }

  bool need_cmp = false, need_reloc = false, dead_act = false;
  for ( int r = 1; r < _BLOB_NUM_ROLES; r++ ) {
    for ( uint32_t p = 1; p <= max_pid[r]; p++ ) {
      if ( _pack_needs_compact(p_live[r][p], p_total[r][p]) ) {
        need_cmp = true;
        if ( p_live[r][p] > 0 ) need_reloc = true;
        if ( (lob_u->act_pfd >= 0) &&
             (r == (int)lob_u->role_tag) &&
             (p == lob_u->act_pid) )
        {
          dead_act = true;
        }
      }
    }
  }

  typedef struct { _blob_key_t key; uint32_t pid; uint64_t off; } _reloc_t;
  _reloc_t* relocs        = NULL;
  size_t    rel_len       = 0, rel_cap = 0;
  uint32_t  first_new_pid = 0;
  bool      cmp_ok        = true;

  if ( need_cmp && !dry ) {
    if ( need_reloc || dead_act ) {
      if ( 0 != _rotate_pack_locked(lob_u) ) {
        cmp_ok = false;
      }
      else {
        first_new_pid = lob_u->act_pid;
      }
    }

    if ( cmp_ok && need_reloc ) {
      size_t   copy_cap = (size_t)lob_u->thresh_d + 4096u;
      uint8_t* copy_buf = c3_malloc(copy_cap);

      for ( _blob_ht_itr itr = _blob_ht_first(&lob_u->ht);
            !_blob_ht_is_end(itr) && cmp_ok;
            itr = _blob_ht_next(itr) )
      {
        _blob_val_t* e = &itr.data->val;
        if ( (e->role_tag >= _BLOB_NUM_ROLES) || (e->pack_id > max_pid[e->role_tag]) ) {
          continue;
        }
        if ( !_pack_needs_compact(p_live[e->role_tag][e->pack_id],
                                  p_total[e->role_tag][e->pack_id]) )
        {
          continue;
        }
        bool keep = p_grace[e->role_tag][e->pack_id] ||
                    (sorted && bsearch(itr.data->key.b, sorted, cnt_i, 32, _cmp_root32));
        if ( !keep ) continue;

        size_t total_copy = (size_t)e->bao_len + (size_t)e->len;
        if ( total_copy > copy_cap ) {
          copy_cap = total_copy;
          copy_buf = c3_realloc(copy_buf, copy_cap);
        }

        char sp[768];
        _pack_path(lob_u, e->role_tag, e->pack_id, sp, sizeof(sp));
        int sfd = open(sp, O_RDONLY | O_CLOEXEC);
        if ( sfd < 0 ) { cmp_ok = false; break; }
        int rc = u3_bao_pread_all(sfd, copy_buf, total_copy, e->off - e->bao_len);
        close(sfd);
        if ( 0 != rc ) { cmp_ok = false; break; }

        if ( lob_u->act_poff + sizeof(_rec_hdr_t) + total_copy > _BLOB_PACK_MAX ) {
          if ( (0 != c3_sync(lob_u->act_pfd)) ||
               (0 != _rotate_pack_locked(lob_u)) )
          {
            cmp_ok = false;
            break;
          }
        }

        _rec_hdr_t rh;
        _rec_hdr_init(&rh, e->len, e->bao_len, itr.data->key.b);
        uint64_t new_off = lob_u->act_poff + sizeof(rh) + e->bao_len;
        if ( u3_bao_write_all(lob_u->act_pfd, &rh, sizeof(rh)) ||
             u3_bao_write_all(lob_u->act_pfd, copy_buf, total_copy) )
        {
          cmp_ok = false;
          break;
        }
        lob_u->act_poff += sizeof(rh) + total_copy;

        if ( rel_len == rel_cap ) {
          rel_cap = rel_cap ? (rel_cap << 1) : 64;
          relocs  = c3_realloc(relocs, rel_cap * sizeof(_reloc_t));
        }
        relocs[rel_len++] = (_reloc_t){
          .key = itr.data->key,
          .pid = lob_u->act_pid,
          .off = new_off
        };
        rep->pack_rew_d += e->len;
      }

      if ( cmp_ok && (0 != c3_sync(lob_u->act_pfd)) ) {
        cmp_ok = false;
      }
      c3_free(copy_buf);
    }

    //  roll back all newly created compaction packs on any write/sync failure
    //
    if ( !cmp_ok ) {
      if ( lob_u->act_pfd >= 0 ) {
        close(lob_u->act_pfd);
        lob_u->act_pfd  = -1;
        lob_u->act_poff = 0;
      }
      if ( first_new_pid > 0 ) {
        for ( uint32_t pid = first_new_pid; pid <= lob_u->act_pid; pid++ ) {
          char pp[768];
          _pack_path(lob_u, lob_u->role_tag, pid, pp, sizeof(pp));
          unlink(pp);
        }
      }
      rep->pack_rew_d = 0;
    }
    else {
      //  pass 2: commit relocations and erase dead entries after durable sync
      //
      for ( size_t k = 0; k < rel_len; k++ ) {
        _blob_ht_itr ritr = _blob_ht_get(&lob_u->ht, relocs[k].key);
        if ( !_blob_ht_is_end(ritr) ) {
          ritr.data->val.role_tag = lob_u->role_tag;
          ritr.data->val.pack_id  = relocs[k].pid;
          ritr.data->val.off      = relocs[k].off;
        }
      }
    }
  }

  if ( !dry && cmp_ok ) {
    for ( size_t k = 0; k < dead_len; k++ ) {
      _blob_ht_erase(&lob_u->ht, dead_keys[k]);
    }
    if ( need_cmp ) {
      for ( int r = 1; r < _BLOB_NUM_ROLES; r++ ) {
        for ( uint32_t p = 1; p <= max_pid[r]; p++ ) {
          if ( _pack_needs_compact(p_live[r][p], p_total[r][p]) ) {
            char pp[768];
            _pack_path(lob_u, (uint8_t)r, p, pp, sizeof(pp));
            unlink(pp);
            rep->packs_del_d++;
          }
        }
      }
    }
    _pack_wm_clear(&lob_u->wm);
  }

  c3_free(relocs);
  c3_free(dead_keys);
  for ( int r = 1; r < _BLOB_NUM_ROLES; r++ ) {
    c3_free(p_live[r]);
    c3_free(p_total[r]);
    c3_free(p_grace[r]);
  }
  return cmp_ok;
}

/* u3_blob_gc_sweep(): offline mark-and-sweep across cas and all role packs.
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
  //  lease-based online GC if offline compaction pauses grow too long.
  //
  u3_blob_gc_report rep   = {0};
  bool              dry   = (c3y == dry_o);
  time_t            now_t = time(NULL);

  uint8_t* sorted = NULL;
  if ( cnt_i > 0 ) {
    sorted = c3_malloc(cnt_i * 32);
    memcpy(sorted, liv_y, cnt_i * 32);
    qsort(sorted, cnt_i, 32, _cmp_root32);
  }

  _gc_sweep_cas(lob_u, sorted, cnt_i, dry, now_t, grace_sec_d, &rep);

  pthread_mutex_lock(&lob_u->pack_mu);
  pthread_rwlock_wrlock(&lob_u->idx_rw);
  bool cmp_ok = _gc_compact_packs_locked(lob_u, sorted, cnt_i, dry, now_t,
                                         grace_sec_d, &rep);
  pthread_rwlock_unlock(&lob_u->idx_rw);
  pthread_mutex_unlock(&lob_u->pack_mu);

  c3_free(sorted);
  if ( out_rep_u ) *out_rep_u = rep;
  return cmp_ok ? c3y : c3n;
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

static inline int
_hex_val(int c)
{
  if ( (c >= '0') && (c <= '9') ) return c - '0';
  if ( (c >= 'a') && (c <= 'f') ) return c - 'a' + 10;
  if ( (c >= 'A') && (c <= 'F') ) return c - 'A' + 10;
  return -1;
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
  return u3_blob_read_range(lob_u, rot_y, 0, out_y, len_d);
}
