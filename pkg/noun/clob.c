/// @file
///
/// the clob store: the files behind clobs, and their names. see clob.h.

#include "clob.h"

#include "allocate.h"
#include "imprison.h"
#include "log.h"
#include "manage.h"
#include "options.h"
#include "retrieve.h"

/* u3a_hole_etch(): see clob.h.
*/
void
u3a_hole_etch(const u3a_hole* hol_u, c3_y* byt_y)
{
  c3_etch_chub(byt_y,      hol_u->bit_d);
  c3_etch_chub(byt_y + 8,  hol_u->ide_d);
  c3_etch_chub(byt_y + 16, hol_u->len_d);
  c3_etch_half(byt_y + 24, hol_u->mug_h);
}

/* u3a_hole_sift(): see clob.h.
*/
void
u3a_hole_sift(u3a_hole* hol_u, const c3_y* byt_y)
{
  c3_y* buf_y = (c3_y*)byt_y;

  hol_u->bit_d = c3_sift_chub(buf_y);
  hol_u->ide_d = c3_sift_chub(buf_y + 8);
  hol_u->len_d = c3_sift_chub(buf_y + 16);
  hol_u->mug_h = c3_sift_half(buf_y + 24);
}

#ifndef U3A_CLOB

void    u3a_clob_init(const c3_c* pir_c, c3_o kep_o) { (void)pir_c; (void)kep_o; }
c3_o    u3a_clob_live(void) { return c3n; }
void    u3a_clob_wipe(void) { }
void    u3a_clob_hold(void) { }
c3_w    u3a_clob_cover(void) { return 0; }
void    u3a_clob_fall(u3a_clob* cob_u) { (void)cob_u; }
c3_i    u3a_clob_open(const u3a_clob* cob_u) { (void)cob_u; return -1; }
u3_weak u3a_clob_file(const c3_c* pax_c, c3_d* len_d) { (void)pax_c; (void)len_d; return u3_none; }
u3_weak u3a_clob_take(const u3a_hole* hol_u) { (void)hol_u; return u3_none; }
void    u3a_clob_warm(u3_atom a) { (void)a; }
u3_weak u3a_clob_bytes(const c3_y* byt_y, c3_d len_d) { (void)byt_y; (void)len_d; return u3_none; }
u3_weak u3a_clob_lift(const c3_y* byt_y, c3_d len_d, c3_h mug_h) { (void)byt_y; (void)len_d; (void)mug_h; return u3_none; }
c3_o    u3a_clob_send(u3_atom a, const c3_c* pax_c) { (void)a; (void)pax_c; return c3n; }
u3_weak u3a_clob_load(const u3a_hole* hol_u) { (void)hol_u; return u3_none; }

void
u3a_clob_home(const c3_c* epo_c, void (*pro_f)(void*), void* ptr_v)
{
  (void)epo_c; (void)pro_f; (void)ptr_v;
}

c3_o
u3a_clob_gift(u3_atom a, u3a_hole* hol_u)
{
  (void)a; (void)hol_u;
  return c3n;
}

c3_o
u3a_clob_pin(u3_atom a, u3a_hole* hol_u, c3_i** fid_i, c3_w* num_w)
{
  (void)a; (void)hol_u; (void)fid_i; (void)num_w;
  return c3n;
}

c3_o
u3a_clob_roll(const c3_c* epo_c, c3_w* num_w)
{
  (void)epo_c;
  *num_w = 0;
  return c3y;
}

#else /* ifndef U3A_CLOB */

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <sys/mman.h>

#if defined(U3_OS_osx)
#  include <sys/attr.h>
#  include <sys/clonefile.h>
#elif defined(U3_OS_linux)
#  include <sys/ioctl.h>
#  include <linux/fs.h>
#endif

/* _clob_u: the store of this process.
*/
static struct {
  c3_c*  tmp_c;                         //  loose files, or null: not live
  c3_c*  hom_c;                         //  pinned files, or null: none yet
  c3_d   seq_d;                         //  next pinned id
  c3_h   tok_h;                         //  loose ids made here
  c3_o   kep_o;                         //  we keep snapshots
  void (*pro_f)(void*);                 //  before the first pin in [hom_c]
  void*  pro_v;                         //
} _clob_u;

#define _CLOB_PATH  8192

/* _clob_tmp(): path of the loose file [tok_d].
*/
static void
_clob_tmp(c3_c pax_c[_CLOB_PATH], c3_d tok_d)
{
  snprintf(pax_c, _CLOB_PATH, "%s/%016" PRIx64, _clob_u.tmp_c, tok_d);
}

/* _clob_hom(): path of the pinned file [seq_d] in [dir_c].
*/
static void
_clob_hom(c3_c pax_c[_CLOB_PATH], const c3_c* dir_c, c3_d seq_d)
{
  snprintf(pax_c, _CLOB_PATH, "%s/clob.%" PRIu64, dir_c, seq_d);
}

/* _clob_path(): path of the file of [cob_u]; no if it can't have one.
*/
static c3_o
_clob_path(c3_c pax_c[_CLOB_PATH], const u3a_clob* cob_u)
{
  if ( cob_u->fag_d & u3a_clob_fag_pin ) {
    if ( !_clob_u.hom_c ) {
      return c3n;
    }
    _clob_hom(pax_c, _clob_u.hom_c, cob_u->ide_d);
  }
  else {
    if ( !_clob_u.tmp_c ) {
      return c3n;
    }
    _clob_tmp(pax_c, cob_u->ide_d);
  }

  return c3y;
}

/* _clob_token(): a loose id no other process of this pier will make.
*/
static c3_d
_clob_token(void)
{
  return ((c3_d)(c3_h)getpid() << 32) | (c3_d)(_clob_u.tok_h++);
}

/* _clob_sync_dir(): sync the directory at [dir_c].
*/
static c3_o
_clob_sync_dir(const c3_c* dir_c)
{
  c3_i fid_i = c3_open(dir_c, O_RDONLY | O_CLOEXEC);
  c3_o ret_o;

  if ( fid_i < 0 ) {
    return c3n;
  }

  ret_o = __( -1 != c3_sync(fid_i) );
  close(fid_i);
  return ret_o;
}

/* _clob_copy_fd(): copy all of [src_i] to [dst_i], from the start of
**                  each. without sharing blocks where the system can do
**                  that from descriptors; _clob_copy() tries first.
*/
static c3_o
_clob_copy_fd(c3_i src_i, c3_i dst_i)
{
  static const size_t buf_i = (size_t)1 << 20;
  c3_y*  buf_y;
  c3_o   ret_o = c3y;

#if defined(U3_OS_linux)
  if ( 0 == ioctl(dst_i, FICLONE, src_i) ) {
    return c3y;
  }
#endif

  buf_y = c3_malloc(buf_i);

  while ( 1 ) {
    c3_zs red_zs = read(src_i, buf_y, buf_i);
    c3_zs off_zs = 0;

    if ( !red_zs ) {
      break;
    }
    else if ( red_zs < 0 ) {
      if ( EINTR == errno ) {
        continue;
      }
      ret_o = c3n;
      break;
    }

    while ( off_zs < red_zs ) {
      c3_zs rit_zs = write(dst_i, buf_y + off_zs, (size_t)(red_zs - off_zs));

      if ( rit_zs < 0 ) {
        if ( EINTR == errno ) {
          continue;
        }
        ret_o = c3n;
        break;
      }
      off_zs += rit_zs;
    }

    if ( c3n == ret_o ) {
      break;
    }
  }

  c3_free(buf_y);
  return ret_o;
}

/* _clob_copy(): make [dst_c], which must not exist, a private copy of
**               the file at [src_c]: a clone that shares its blocks
**               where the filesystem can, a copy of them where not.
*/
static c3_o
_clob_copy(const c3_c* src_c, const c3_c* dst_c)
{
  c3_i src_i, dst_i;
  c3_o ret_o;

#if defined(U3_OS_osx)
  if ( 0 == clonefile(src_c, dst_c, 0) ) {
    //  a clone takes the source's mode and flags with it. the copy is
    //  ours to read and to remove whatever the original allowed.
    //
    (void)chflags(dst_c, 0);
    (void)chmod(dst_c, 0600);
    return c3y;
  }
#endif

  if ( (src_i = c3_open(src_c, O_RDONLY | O_CLOEXEC)) < 0 ) {
    return c3n;
  }

  if ( (dst_i = c3_open(dst_c, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600)) < 0 ) {
    close(src_i);
    return c3n;
  }

  ret_o = _clob_copy_fd(src_i, dst_i);

  close(src_i);

  if ( close(dst_i) < 0 ) {
    ret_o = c3n;
  }

  if ( c3n == ret_o ) {
    c3_unlink(dst_c);
  }

  return ret_o;
}

/* _clob_write(): write all [len_d] bytes at [byt_y] to [fid_i].
*/
static c3_o
_clob_write(c3_i fid_i, const c3_y* byt_y, c3_d len_d)
{
  c3_d off_d = 0;

  while ( off_d < len_d ) {
    size_t ned_i  = (size_t)c3_min(len_d - off_d, (c3_d)1 << 30);
    c3_zs  rit_zs = write(fid_i, byt_y + off_d, ned_i);

    if ( rit_zs < 0 ) {
      if ( EINTR == errno ) {
        continue;
      }
      return c3n;
    }
    off_d += (c3_d)rit_zs;
  }

  return c3y;
}

/* _clob_read(): read [len_i] bytes of [fid_i] at [off_d] into [buf_y].
*/
static c3_o
_clob_read(c3_i fid_i, c3_y* buf_y, size_t len_i, c3_d off_d)
{
  size_t got_i = 0;

  while ( got_i < len_i ) {
    c3_zs red_zs = pread(fid_i, buf_y + got_i, len_i - got_i,
                         (off_t)(off_d + got_i));

    if ( red_zs < 0 ) {
      if ( EINTR == errno ) {
        continue;
      }
      return c3n;
    }
    else if ( !red_zs ) {
      return c3n;
    }
    got_i += (size_t)red_zs;
  }

  return c3y;
}

#define _CLOB_BUF  ((size_t)1 << 20)

static inline c3_h
_clob_rotl(c3_h x_h, c3_y r_y)
{
  return (x_h << r_y) | (x_h >> (32 - r_y));
}

/* _clob_murmur(): MurmurHash3_x86_32 (Austin Appleby, public domain) of
**                 the first [len_h] bytes of [fid_i], seeded [syd_h],
**                 read through [buf_y] (_CLOB_BUF bytes).
*/
static c3_o
_clob_murmur(c3_i fid_i, c3_h len_h, c3_h syd_h, c3_y* buf_y, c3_h* out_h)
{
  c3_h has_h = syd_h;
  c3_h off_h = 0;

  while ( 1 ) {
    //  every read but the last is a whole number of blocks
    //
    size_t ned_i = (size_t)c3_min((c3_d)(len_h - off_h), (c3_d)_CLOB_BUF);
    size_t blk_i = ned_i >> 2;
    size_t i_i;

    if ( ned_i && (c3n == _clob_read(fid_i, buf_y, ned_i, off_h)) ) {
      return c3n;
    }

    for ( i_i = 0; i_i < blk_i; i_i++ ) {
      c3_h key_h;

      //  XX: assumes little-endian, as u3r_mug_bytes() does
      //
      memcpy(&key_h, buf_y + (i_i << 2), 4);

      key_h *= 0xcc9e2d51;
      key_h  = _clob_rotl(key_h, 15);
      key_h *= 0x1b873593;

      has_h ^= key_h;
      has_h  = _clob_rotl(has_h, 13);
      has_h  = (has_h * 5) + 0xe6546b64;
    }

    off_h += (c3_h)ned_i;

    if ( off_h == len_h ) {
      const c3_y* tal_y = buf_y + (blk_i << 2);
      c3_h        key_h = 0;

      c3_y        tal_i = (c3_y)(len_h & 3);

      if ( tal_i ) {
        key_h ^= ( tal_i > 2 ) ? ((c3_h)tal_y[2] << 16) : 0;
        key_h ^= ( tal_i > 1 ) ? ((c3_h)tal_y[1] << 8)  : 0;
        key_h ^= (c3_h)tal_y[0];
        key_h *= 0xcc9e2d51;
        key_h  = _clob_rotl(key_h, 15);
        key_h *= 0x1b873593;
        has_h ^= key_h;
      }
      break;
    }
  }

  has_h ^= len_h;
  has_h ^= has_h >> 16;
  has_h *= 0x85ebca6b;
  has_h ^= has_h >> 13;
  has_h *= 0xc2b2ae35;
  has_h ^= has_h >> 16;

  *out_h = has_h;
  return c3y;
}

/* _clob_mug_fd(): the mug of the atom whose bytes are the [len_d] of
**                 [fid_i], as u3r_mug() would have it, by reading the
**                 file: no page of it need be mapped. 0 if it can't be
**                 read.
**
**   a first pass over a fresh mapping takes a fault a page; reading is
**   several times quicker, and leaves the reader's memory as it was.
*/
static c3_m
_clob_mug_fd(c3_i fid_i, c3_d len_d)
{
  c3_y* buf_y = c3_malloc(_CLOB_BUF);
  c3_h  syd_h = 0xcafebabe;
  c3_m  mug_m = 0;
  c3_h  len_h;
  c3_w  i_w;

  //  an atom ends at its last byte that isn't zero
  //
  while ( len_d ) {
    size_t ned_i = (size_t)c3_min(len_d, (c3_d)(1 << 16));
    size_t i_i   = ned_i;

    if ( c3n == _clob_read(fid_i, buf_y, ned_i, len_d - ned_i) ) {
      goto done;
    }

    while ( i_i && !buf_y[i_i - 1] ) {
      i_i--;
    }

    len_d -= (ned_i - i_i);

    if ( i_i ) {
      break;
    }
  }

  //  u3r_mug_bytes() takes a 32-bit length; so must we, to agree with it
  //
  len_h = (c3_h)len_d;

  for ( i_w = 0; i_w < 8; i_w++ ) {
    c3_h haz_h;

    if ( c3n == _clob_murmur(fid_i, len_h, syd_h, buf_y, &haz_h) ) {
      goto done;
    }

    if ( (mug_m = (haz_h >> 31) ^ (haz_h & 0x7fffffff)) ) {
      goto done;
    }
    syd_h++;
  }

  mug_m = 0x7fff;

done:
  c3_free(buf_y);
  return mug_m;
}

/* _clob_warm(): all of the clob [a] is about to be read.
*/
static void
_clob_warm(u3_atom a)
{
  u3a_clob* cob_u = u3a_clob_of(a);

  if ( cob_u ) {
    u3a_atom* vat_u = u3a_to_ptr(a);

    (void)madvise((void*)vat_u->buf_w, (size_t)cob_u->len_d, MADV_WILLNEED);
  }
}

/* _clob_mint(): the clob over the file at [pax_c], which must be
**               [*len_d] bytes (or any length, if 0, and then [*len_d]
**               is set). the file is let go if no clob comes of it.
*/
static u3_weak
_clob_mint(const c3_c* pax_c, c3_d fag_d, c3_d ide_d, c3_d* len_d, c3_h mug_h)
{
  u3a_clob    dat_u = { .mag_d = u3a_clob_mag, .fag_d = fag_d, .ide_d = ide_d };
  struct stat buf_u;
  c3_i        fid_i = c3_open(pax_c, O_RDONLY | O_CLOEXEC);
  u3_weak     pro;

  if (  (fid_i < 0)
     || (fstat(fid_i, &buf_u) < 0)
     || !S_ISREG(buf_u.st_mode)
     || (buf_u.st_size <= 0)
     || (*len_d && (*len_d != (c3_d)buf_u.st_size)) )
  {
    if ( fid_i >= 0 ) {
      close(fid_i);
    }
    u3a_clob_fall(&dat_u);
    return u3_none;
  }

  dat_u.len_d = *len_d = (c3_d)buf_u.st_size;

  pro = u3a_clob_mint(fid_i, &dat_u, mug_h);
  close(fid_i);
  return pro;
}

/* _clob_bytes(): the bytes of the loose file [tok_d], which must be
**                [len_d] long, as an ordinary atom. the file is let go.
*/
static u3_weak
_clob_bytes(c3_d tok_d, c3_d len_d)
{
  c3_c        pax_c[_CLOB_PATH];
  struct stat buf_u;
  c3_i        fid_i;
  u3_weak     pro = u3_none;

  _clob_tmp(pax_c, tok_d);

  if ( (fid_i = c3_open(pax_c, O_RDONLY | O_CLOEXEC)) >= 0 ) {
    if (  (0 == fstat(fid_i, &buf_u))
       && S_ISREG(buf_u.st_mode)
       && (len_d == (c3_d)buf_u.st_size) )
    {
      u3i_slab sab_u;
      c3_d     off_d = 0;

      u3i_slab_init(&sab_u, 3, len_d);

      while ( off_d < len_d ) {
        size_t ned_i = (size_t)c3_min(len_d - off_d, (c3_d)1 << 26);

        if ( c3n == _clob_read(fid_i, sab_u.buf_y + off_d, ned_i, off_d) ) {
          break;
        }
        off_d += ned_i;
      }

      if ( off_d == len_d ) {
        pro = u3i_slab_mint(&sab_u);
      }
      else {
        u3i_slab_free(&sab_u);
      }
    }
    close(fid_i);
  }

  if ( c3_unlink(pax_c) && (ENOENT != errno) ) {
    u3l_log("clob: unlink %s: %s", pax_c, strerror(errno));
  }

  return pro;
}

/* u3a_clob_init(): see clob.h.
*/
void
u3a_clob_init(const c3_c* pir_c, c3_o kep_o)
{
  c3_c pax_c[_CLOB_PATH];

  if ( _clob_u.tmp_c ) {
    return;
  }

  _clob_u.kep_o = kep_o;

  snprintf(pax_c, _CLOB_PATH, "%s/.urb/clob", pir_c);

  if ( c3_mkdir(pax_c, 0700) && (EEXIST != errno) ) {
    u3l_log("clob: mkdir %s: %s", pax_c, strerror(errno));
    return;
  }

  _clob_u.tmp_c = strdup(pax_c);
}

/* u3a_clob_live(): see clob.h.
*/
c3_o
u3a_clob_live(void)
{
  return __( 0 != _clob_u.tmp_c );
}

/* u3a_clob_wipe(): see clob.h.
*/
void
u3a_clob_wipe(void)
{
  DIR*           dir_u;
  struct dirent* den_u;

  if ( !_clob_u.tmp_c || !(dir_u = c3_opendir(_clob_u.tmp_c)) ) {
    return;
  }

  while ( (den_u = readdir(dir_u)) ) {
    c3_c pax_c[_CLOB_PATH];

    if ( !strcmp(den_u->d_name, ".") || !strcmp(den_u->d_name, "..") ) {
      continue;
    }

    snprintf(pax_c, _CLOB_PATH, "%s/%s", _clob_u.tmp_c, den_u->d_name);

    if ( c3_unlink(pax_c) ) {
      u3l_log("clob: unlink %s: %s", pax_c, strerror(errno));
    }
  }

  closedir(dir_u);
}

/* u3a_clob_home(): see clob.h.
*/
void
u3a_clob_home(const c3_c* epo_c, void (*pro_f)(void*), void* ptr_v)
{
  DIR*           dir_u;
  struct dirent* den_u;

  c3_free(_clob_u.hom_c);
  _clob_u.hom_c = strdup(epo_c);
  _clob_u.pro_f = pro_f;
  _clob_u.pro_v = ptr_v;

  if ( !_clob_u.seq_d ) {
    _clob_u.seq_d = 1;
  }

  //  ids are never reused: start past every file that's here
  //
  if ( !(dir_u = c3_opendir(epo_c)) ) {
    return;
  }

  while ( (den_u = readdir(dir_u)) ) {
    c3_d seq_d;
    c3_i car_i;

    if (  (1 == sscanf(den_u->d_name, "clob.%" SCNu64 "%n", &seq_d, &car_i))
       && ('\0' == den_u->d_name[car_i])
       && (seq_d >= _clob_u.seq_d) )
    {
      _clob_u.seq_d = seq_d + 1;
    }
  }

  closedir(dir_u);
}

/* u3a_clob_open(): see clob.h.
*/
c3_i
u3a_clob_open(const u3a_clob* cob_u)
{
  c3_c pax_c[_CLOB_PATH];

  if ( c3n == _clob_path(pax_c, cob_u) ) {
    return -1;
  }

  return c3_open(pax_c, O_RDONLY | O_CLOEXEC);
}

/* u3a_clob_fall(): see clob.h.
*/
void
u3a_clob_fall(u3a_clob* cob_u)
{
  c3_c pax_c[_CLOB_PATH];

  //  a pinned file belongs to its epoch
  //
  if (  !(cob_u->fag_d & u3a_clob_fag_pin)
     && (c3y == _clob_path(pax_c, cob_u))
     && c3_unlink(pax_c)
     && (ENOENT != errno) )
  {
    u3l_log("clob: unlink %s: %s", pax_c, strerror(errno));
  }
}

/* u3a_clob_file(): see clob.h.
*/
u3_weak
u3a_clob_file(const c3_c* pax_c, c3_d* len_d)
{
  c3_c dst_c[_CLOB_PATH];
  c3_d tok_d;

  if ( !_clob_u.tmp_c ) {
    return u3_none;
  }

  tok_d = _clob_token();
  _clob_tmp(dst_c, tok_d);

  if ( c3n == _clob_copy(pax_c, dst_c) ) {
    return u3_none;
  }

  //  whoever takes a file from the mount wants to know if it changed:
  //  hash it now, while that's a read
  //
  {
    struct stat buf_u;
    c3_i        fid_i = c3_open(dst_c, O_RDONLY | O_CLOEXEC);
    c3_m        mug_m = 0;

    if ( (fid_i >= 0) && (0 == fstat(fid_i, &buf_u)) && (buf_u.st_size > 0) ) {
      mug_m = _clob_mug_fd(fid_i, (c3_d)buf_u.st_size);
    }

    if ( fid_i >= 0 ) {
      close(fid_i);
    }

    *len_d = 0;
    return _clob_mint(dst_c, 0, tok_d, len_d, mug_m);
  }
}

/* _clob_spill(): write the [len_d] bytes at [byt_y] to a new loose
**                file, and name it in [tok_d].
*/
static c3_o
_clob_spill(const c3_y* byt_y, c3_d len_d, c3_d* tok_d)
{
  c3_c dst_c[_CLOB_PATH];
  c3_i fid_i;
  c3_o ret_o;

  if ( !_clob_u.tmp_c || !len_d ) {
    return c3n;
  }

  *tok_d = _clob_token();
  _clob_tmp(dst_c, *tok_d);

  if ( (fid_i = c3_open(dst_c, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600)) < 0 ) {
    return c3n;
  }

  ret_o = _clob_write(fid_i, byt_y, len_d);

  if ( close(fid_i) < 0 ) {
    ret_o = c3n;
  }

  if ( c3n == ret_o ) {
    c3_unlink(dst_c);
  }

  return ret_o;
}

/* u3a_clob_bytes(): see clob.h.
*/
u3_weak
u3a_clob_bytes(const c3_y* byt_y, c3_d len_d)
{
  c3_c dst_c[_CLOB_PATH];
  c3_d tok_d;

  if ( c3n == _clob_spill(byt_y, len_d, &tok_d) ) {
    return u3_none;
  }

  _clob_tmp(dst_c, tok_d);
  return _clob_mint(dst_c, 0, tok_d, &len_d, 0);
}

/* u3a_clob_lift(): see clob.h.
*/
u3_weak
u3a_clob_lift(const c3_y* byt_y, c3_d len_d, c3_h mug_h)
{
  c3_c    dst_c[_CLOB_PATH];
  c3_d    tok_d;
  u3_weak pro;

  if ( len_d < u3a_clob_min ) {
    return u3_none;
  }

  //  a snapshot may come to name what we make, and a file with nowhere
  //  to be pinned can't be named by one (as in u3a_clob_take())
  //
  if ( (c3y == _clob_u.kep_o) && !_clob_u.hom_c ) {
    return u3_none;
  }

  if ( c3n == _clob_spill(byt_y, len_d, &tok_d) ) {
    return u3_none;
  }

  _clob_tmp(dst_c, tok_d);
  pro = _clob_mint(dst_c, 0, tok_d, &len_d, mug_h);

  //  the caller wants a clob or nothing
  //
  if ( (u3_none != pro) && !u3a_clob_of(pro) ) {
    u3z(pro);
    return u3_none;
  }

  return pro;
}

/* u3a_clob_send(): see clob.h.
*/
c3_o
u3a_clob_send(u3_atom a, const c3_c* pax_c)
{
  u3a_clob*   cob_u = u3a_clob_of(a);
  struct stat buf_u;
  c3_c        src_c[_CLOB_PATH];
  c3_c        dst_c[_CLOB_PATH];
  mode_t      mod_u = 0644;

  if (  !cob_u
     || !_clob_u.tmp_c
     || (c3n == _clob_path(src_c, cob_u)) )
  {
    return c3n;
  }

  //  we replace the name, so it must be a plain file's only one
  //
  if ( 0 == lstat(pax_c, &buf_u) ) {
    if ( !S_ISREG(buf_u.st_mode) || (1 != buf_u.st_nlink) ) {
      return c3n;
    }
    mod_u = buf_u.st_mode & 0777;
  }
  else if ( ENOENT != errno ) {
    return c3n;
  }

  _clob_tmp(dst_c, _clob_token());

  if ( c3n == _clob_copy(src_c, dst_c) ) {
    return c3n;
  }

  if ( chmod(dst_c, mod_u) || c3_rename(dst_c, pax_c) ) {
    c3_unlink(dst_c);
    return c3n;
  }

  return c3y;
}

/* u3a_clob_gift(): see clob.h.
*/
c3_o
u3a_clob_gift(u3_atom a, u3a_hole* hol_u)
{
  u3a_clob* cob_u = u3a_clob_of(a);
  c3_c      src_c[_CLOB_PATH];
  c3_c      dst_c[_CLOB_PATH];
  c3_d      tok_d;

  //  a large atom that isn't a clob is written to a file of its own for
  //  the receiver, who maps it: one copy, where a pipe and a cue make
  //  several. below u3a_clob_min the bytes are cheaper sent.
  //
  if ( !cob_u ) {
    u3a_atom* vat_u;
    c3_d      len_d;

    if (  !_clob_u.tmp_c
       || (c3y == u3a_is_cat(a))
       || ((len_d = u3r_met(3, a)) < u3a_clob_min) )
    {
      return c3n;
    }

    //  XX assumes little-endian
    //
    vat_u = u3a_to_ptr(a);

    if ( c3n == _clob_spill((c3_y*)vat_u->buf_w, len_d, &tok_d) ) {
      return c3n;
    }

    hol_u->ide_d = tok_d;
    hol_u->len_d = len_d;
    hol_u->mug_h = vat_u->mug_w;
    return c3y;
  }

  if (  !_clob_u.tmp_c
     || (c3n == _clob_path(src_c, cob_u)) )
  {
    return c3n;
  }

  tok_d = _clob_token();
  _clob_tmp(dst_c, tok_d);

  if ( c3_link(src_c, dst_c) ) {
    return c3n;
  }

  hol_u->ide_d = tok_d;
  hol_u->len_d = cob_u->len_d;
  hol_u->mug_h = ((u3a_atom*)u3a_to_ptr(a))->mug_w;
  return c3y;
}

/* u3a_clob_take(): see clob.h.
*/
u3_weak
u3a_clob_take(const u3a_hole* hol_u)
{
  c3_c    pax_c[_CLOB_PATH];
  u3_weak pro;

  if ( !_clob_u.tmp_c || !hol_u->len_d ) {
    return u3_none;
  }

  //  a snapshot may come to name what we take, and a file with nowhere
  //  to be pinned can't be named by one
  //
  if ( (c3y == _clob_u.kep_o) && !_clob_u.hom_c ) {
    return _clob_bytes(hol_u->ide_d, hol_u->len_d);
  }

  _clob_tmp(pax_c, hol_u->ide_d);

  {
    c3_d len_d = hol_u->len_d;
    pro = _clob_mint(pax_c, 0, hol_u->ide_d, &len_d, hol_u->mug_h);
  }

  //  the sender had a clob, so we must: anything else is a lie
  //
  if ( (u3_none != pro) && !u3a_clob_of(pro) ) {
    u3z(pro);
    return u3_none;
  }

  return pro;
}

/* u3a_clob_warm(): see clob.h.
*/
void
u3a_clob_warm(u3_atom a)
{
  _clob_warm(a);
}

/* _clob_pin(): move the loose file of [cob_u] into the epoch.
*/
static c3_o
_clob_pin(u3a_clob* cob_u)
{
  c3_c src_c[_CLOB_PATH];
  c3_c dst_c[_CLOB_PATH];
  c3_d seq_d;

  if ( !_clob_u.hom_c || !_clob_u.tmp_c ) {
    return c3n;
  }

  //  the epoch learns that it holds clobs before it holds one
  //
  if ( _clob_u.pro_f ) {
    void (*pro_f)(void*) = _clob_u.pro_f;

    _clob_u.pro_f = 0;
    pro_f(_clob_u.pro_v);
  }

  seq_d = _clob_u.seq_d;

  _clob_tmp(src_c, cob_u->ide_d);
  _clob_hom(dst_c, _clob_u.hom_c, seq_d);

  if ( c3_rename(src_c, dst_c) ) {
    //  the epoch is on another filesystem: a copy there, and the loose
    //  file let go. the mapping keeps the old file until the image is
    //  next mapped over it (u3a_clob_cover()); the bytes are the same.
    //
    if (  (EXDEV != errno)
       || (c3n == _clob_copy(src_c, dst_c)) )
    {
      u3l_log("clob: pin %s: %s", dst_c, strerror(errno));
      return c3n;
    }

    if ( c3_unlink(src_c) && (ENOENT != errno) ) {
      u3l_log("clob: unlink %s: %s", src_c, strerror(errno));
    }
  }

  _clob_u.seq_d = seq_d + 1;

  cob_u->ide_d  = seq_d;
  cob_u->fag_d |= u3a_clob_fag_pin;
  cob_u->fag_d &= ~u3a_clob_fag_syn;
  return c3y;
}

/* u3a_clob_pin(): see clob.h.
*/
c3_o
u3a_clob_pin(u3_atom a, u3a_hole* hol_u, c3_i** fid_i, c3_w* num_w)
{
  u3a_clob* cob_u = u3a_clob_of(a);

  if ( !cob_u ) {
    return c3n;
  }

  if (  !(cob_u->fag_d & u3a_clob_fag_pin)
     && (c3n == _clob_pin(cob_u)) )
  {
    return c3n;
  }

  if ( !(cob_u->fag_d & u3a_clob_fag_syn) ) {
    c3_i fil_i = u3a_clob_open(cob_u);

    //  we hold the file mapped and just named it: this can't fail but
    //  for want of descriptors. the caller writes the bytes instead;
    //  the file stays pinned, to be synced before the next snapshot
    //
    if ( fil_i < 0 ) {
      u3l_log("clob: open %" PRIu64 ": %s", cob_u->ide_d, strerror(errno));
      return c3n;
    }

    *fid_i = c3_realloc(*fid_i, (*num_w + 1) * sizeof(c3_i));
    (*fid_i)[(*num_w)++] = fil_i;
  }

  hol_u->ide_d = cob_u->ide_d;
  hol_u->len_d = cob_u->len_d;
  hol_u->mug_h = ((u3a_atom*)u3a_to_ptr(a))->mug_w;
  return c3y;
}

/* u3a_clob_load(): see clob.h.
*/
u3_weak
u3a_clob_load(const u3a_hole* hol_u)
{
  c3_c    pax_c[_CLOB_PATH];
  u3_weak pro;

  if ( !_clob_u.hom_c || !hol_u->len_d ) {
    return u3_none;
  }

  _clob_hom(pax_c, _clob_u.hom_c, hol_u->ide_d);

  {
    c3_d len_d = hol_u->len_d;
    pro = _clob_mint(pax_c, u3a_clob_fag_pin | u3a_clob_fag_syn,
                     hol_u->ide_d, &len_d, hol_u->mug_h);
  }

  if ( (u3_none != pro) && !u3a_clob_of(pro) ) {
    u3z(pro);
    return u3_none;
  }

  return pro;
}

/* _clob_hold_cb(): pin and sync one clob.
*/
static void
_clob_hold_cb(void* ptr_v, u3a_clob* cob_u, u3_atom a)
{
  c3_t* dir_t = ptr_v;

  (void)a;

  if (  !(cob_u->fag_d & u3a_clob_fag_pin)
     && (c3n == _clob_pin(cob_u)) )
  {
    //  a snapshot that named a loose file would lose it at the next boot
    //
    fprintf(stderr, "clob: unable to keep %016" PRIx64 "\r\n", cob_u->ide_d);
    u3_assert(!"clob: hold");
  }

  if ( !(cob_u->fag_d & u3a_clob_fag_syn) ) {
    c3_i fid_i = u3a_clob_open(cob_u);

    if ( (fid_i < 0) || (-1 == c3_sync(fid_i)) ) {
      fprintf(stderr, "clob: sync %" PRIu64 ": %s\r\n",
                      cob_u->ide_d, strerror(errno));
      u3_assert(!"clob: hold");
    }

    close(fid_i);
    cob_u->fag_d |= u3a_clob_fag_syn;
    *dir_t = 1;
  }
}

/* u3a_clob_hold(): see clob.h.
*/
void
u3a_clob_hold(void)
{
  c3_t dir_t = 0;

  u3a_clob_walk(_clob_hold_cb, &dir_t);

  if ( dir_t && (c3n == _clob_sync_dir(_clob_u.hom_c)) ) {
    fprintf(stderr, "clob: sync %s: %s\r\n", _clob_u.hom_c, strerror(errno));
    u3_assert(!"clob: hold");
  }
}

/* _clob_cover_cb(): map one clob's file under it.
*/
static void
_clob_cover_cb(void* ptr_v, u3a_clob* cob_u, u3_atom a)
{
  c3_w*       num_w = ptr_v;
  struct stat buf_u;
  c3_i        fid_i = u3a_clob_open(cob_u);

  (void)a;

  if (  (u3a_clob_mag != cob_u->mag_d)
     || (fid_i < 0)
     || (fstat(fid_i, &buf_u) < 0)
     || (cob_u->len_d != (c3_d)buf_u.st_size)
     || (c3n == u3a_clob_veil(cob_u, fid_i)) )
  {
    fprintf(stderr, "clob: file %s%" PRIu64 " (%" PRIu64 " bytes)"
                    " is missing or changed\r\n",
                    (cob_u->fag_d & u3a_clob_fag_pin) ? "clob." : "loose ",
                    cob_u->ide_d, cob_u->len_d);
    u3_assert(!"clob: cover");
  }

  close(fid_i);
  (*num_w)++;
}

/* u3a_clob_cover(): see clob.h.
*/
c3_w
u3a_clob_cover(void)
{
  c3_w num_w = 0;

  u3a_clob_walk(_clob_cover_cb, &num_w);
  return num_w;
}

typedef struct {
  const c3_c* epo_c;
  c3_w        num_w;
  c3_o        ret_o;
} _clob_roll;

/* _clob_roll_cb(): give the new epoch a name for one pinned clob.
*/
static void
_clob_roll_cb(void* ptr_v, u3a_clob* cob_u, u3_atom a)
{
  _clob_roll* rol_u = ptr_v;
  c3_c        src_c[_CLOB_PATH];
  c3_c        dst_c[_CLOB_PATH];

  (void)a;

  if ( !(cob_u->fag_d & u3a_clob_fag_pin) || (c3n == rol_u->ret_o) ) {
    return;
  }

  if ( c3n == _clob_path(src_c, cob_u) ) {
    rol_u->ret_o = c3n;
    return;
  }

  _clob_hom(dst_c, rol_u->epo_c, cob_u->ide_d);

  //  a link where the filesystem has them, a copy where it doesn't
  //
  if (  c3_link(src_c, dst_c)
     && (EEXIST != errno)
     && (c3n == _clob_copy(src_c, dst_c)) )
  {
    fprintf(stderr, "clob: roll %s: %s\r\n", dst_c, strerror(errno));
    rol_u->ret_o = c3n;
    return;
  }

  rol_u->num_w++;
}

/* u3a_clob_roll(): see clob.h.
*/
c3_o
u3a_clob_roll(const c3_c* epo_c, c3_w* num_w)
{
  _clob_roll rol_u = { .epo_c = epo_c, .num_w = 0, .ret_o = c3y };

  u3a_clob_walk(_clob_roll_cb, &rol_u);

  if (  (c3y == rol_u.ret_o)
     && rol_u.num_w
     && (c3n == _clob_sync_dir(epo_c)) )
  {
    fprintf(stderr, "clob: sync %s: %s\r\n", epo_c, strerror(errno));
    rol_u.ret_o = c3n;
  }

  *num_w = rol_u.num_w;
  return rol_u.ret_o;
}

#endif /* ifndef U3A_CLOB */
