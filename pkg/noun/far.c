/// @file

#include "far.h"

#include "blake3.h"
#include "error.h"
#include "manage.h"
#include "murmur3.h"
#include "retrieve.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>

#if defined(U3_OS_osx)
#  include <sys/clonefile.h>
#elif defined(U3_OS_linux)
#  include <sys/ioctl.h>
#  ifndef FICLONE
#    define FICLONE  _IOW(0x94, 9, int)
#  endif
#endif

#ifndef O_CLOEXEC
#  define O_CLOEXEC  0
#endif

/* _far_wind: bytes read or written at a time. on the stack, so that
**   what unwinds a loop leaves nothing allocated.
*/
#define _far_wind  (1 << 16)

/* _far_shed: mapped bytes past which the maps' pages are let go.
*/
#define _far_shed  (1ULL << 28)

/* _far_murk: a murmur3 (x86, 32-bit) hash of bytes in order.
*/
typedef struct {
  c3_h has_h;                         //  state
  c3_h tal_h;                         //  bytes short of a block
  c3_h num_h;                         //  how many
  c3_d len_d;                         //  bytes in all
} _far_murk;

/* u3f_work: a pour, a slab, or a read under way: what it holds, for
**   whatever ends it.
*/
struct _u3f_work {
  struct _u3f_work* nex_u;
  c3_d              ser_d;            //  serial number
  c3_i              fid_i;            //  descriptor, or -1
  c3_c*             pax_c;            //  temporary's path, or 0
  c3_c*             bak_c;            //  where it goes back to, or 0
  c3_y*             map_y;            //  mapping, or 0
  c3_d              map_d;            //  its length
  c3_o              bad_o;            //  a write failed
  c3_d              len_d;            //  bytes hashed and written
  c3_d              zer_d;            //  zero bytes held back after them
  blake3_hasher     has_u;
  _far_murk         mur_u;
};

/* _far_temp: a named temporary.
*/
typedef struct _far_temp {
  struct _far_temp* nex_u;
  c3_y              rut_y[u3f_root_len];
} _far_temp;

/* _far_maps: a file, mapped.
*/
typedef struct _far_maps {
  struct _far_maps* nex_u;
  c3_y              rut_y[u3f_root_len];
  c3_y*             map_y;
  c3_d              len_d;
} _far_maps;

/* _far_flat: spans, and the file made of their bytes.
*/
typedef struct _far_flat {
  struct _far_flat* nex_u;
  u3f_span          one_u;
  c3_w              num_w;
  u3f_span          spa_u[0];
} _far_flat;

c3_d u3f_Min_d = 0;

static c3_c*             _far_tmp_c;  //  temporaries
static c3_c*             _far_dir_c;  //  kept files
static struct _u3f_work* _far_wok_u;  //  under way, newest first
static c3_d              _far_ser_d;  //  last serial number
static _far_temp*        _far_tem_u;  //  named temporaries
static _far_temp*        _far_owe_u;  //  kept, not yet synced
static u3f_debt*         _far_bad_u;  //  debts that weren't paid
static _far_maps*        _far_map_u;  //  maps
static c3_d              _far_map_d;  //  bytes mapped
static c3_d              _far_she_d;  //  of them, mapped at the last shed
static _far_flat*        _far_fla_u;  //  spans made contiguous
static c3_d              _far_num_d;  //  unnamed temporaries made

/* u3f_name(): [rut_y] in hex: 65 bytes at [nam_c].
*/
void
u3f_name(const c3_y* rut_y, c3_c* nam_c)
{
  static const c3_c hex_c[] = "0123456789abcdef";
  c3_w i_w;

  for ( i_w = 0; i_w < u3f_root_len; i_w++ ) {
    nam_c[2 * i_w]       = hex_c[rut_y[i_w] >> 4];
    nam_c[(2 * i_w) + 1] = hex_c[rut_y[i_w] & 0xf];
  }
  nam_c[2 * u3f_root_len] = 0;
}

/* _far_path(): the path of [rut_y] in [dir_c]. caller frees.
*/
static c3_c*
_far_path(const c3_c* dir_c, const c3_y* rut_y)
{
  c3_c   nam_c[(2 * u3f_root_len) + 1];
  size_t len_i = strlen(dir_c) + sizeof(nam_c) + 1;
  c3_c*  pax_c = c3_malloc(len_i);

  u3f_name(rut_y, nam_c);
  snprintf(pax_c, len_i, "%s/%s", dir_c, nam_c);
  return pax_c;
}

/* _far_zero(): c3y if [spa_u] is zeros, of no file.
*/
static inline c3_o
_far_zero(const u3f_span* spa_u)
{
  static const c3_y zer_y[u3f_root_len];

  return __( 0 == memcmp(spa_u->rut_y, zer_y, u3f_root_len) );
}

/* _far_tail(): how many of the [len_d] bytes at [byt_y] are zeros at
**   the end.
*/
static c3_d
_far_tail(const c3_y* byt_y, c3_d len_d)
{
  c3_d end_d = len_d;

  while ( (end_d >= 8) ) {
    c3_d wor_d;

    memcpy(&wor_d, byt_y + end_d - 8, 8);
    if ( wor_d ) break;
    end_d -= 8;
  }
  while ( end_d && !byt_y[end_d - 1] ) {
    end_d--;
  }
  return len_d - end_d;
}

/** murmur3, in order.
**/

#define _far_rotl(x, r)  (((x) << (r)) | ((x) >> (32 - (r))))

static inline c3_h
_far_murk_mix(c3_h has_h, c3_h blo_h)
{
  blo_h *= 0xcc9e2d51;
  blo_h  = _far_rotl(blo_h, 15);
  blo_h *= 0x1b873593;

  has_h ^= blo_h;
  has_h  = _far_rotl(has_h, 13);
  return (has_h * 5) + 0xe6546b64;
}

static void
_far_murk_init(_far_murk* mur_u, c3_h syd_h)
{
  mur_u->has_h = syd_h;
  mur_u->tal_h = 0;
  mur_u->num_h = 0;
  mur_u->len_d = 0;
}

static void
_far_murk_add(_far_murk* mur_u, const c3_y* byt_y, c3_d len_d)
{
  c3_h has_h = mur_u->has_h;

  mur_u->len_d += len_d;

  //  finish a block left short
  //
  while ( mur_u->num_h && len_d ) {
    mur_u->tal_h |= ((c3_h)*byt_y++) << (8 * mur_u->num_h);
    len_d--;

    if ( 4 == ++mur_u->num_h ) {
      has_h = _far_murk_mix(has_h, mur_u->tal_h);
      mur_u->tal_h = 0;
      mur_u->num_h = 0;
    }
  }

  while ( len_d >= 4 ) {
    c3_h blo_h =  (c3_h)byt_y[0]
               | ((c3_h)byt_y[1] << 8)
               | ((c3_h)byt_y[2] << 16)
               | ((c3_h)byt_y[3] << 24);

    has_h   = _far_murk_mix(has_h, blo_h);
    byt_y  += 4;
    len_d  -= 4;
  }

  while ( len_d ) {
    mur_u->tal_h |= ((c3_h)*byt_y++) << (8 * mur_u->num_h);
    mur_u->num_h++;
    len_d--;
  }

  mur_u->has_h = has_h;
}

static void
_far_murk_zero(_far_murk* mur_u, c3_d len_d)
{
  static const c3_y zer_y[4096];

  while ( len_d ) {
    c3_d now_d = c3_min(len_d, sizeof(zer_y));

    _far_murk_add(mur_u, zer_y, now_d);
    len_d -= now_d;
  }
}

/* _far_murk_done(): the mug, or 0 if this seed makes none.
*/
static c3_m
_far_murk_done(const _far_murk* mur_u)
{
  c3_h has_h = mur_u->has_h;

  if ( mur_u->num_h ) {
    c3_h blo_h = mur_u->tal_h;

    blo_h *= 0xcc9e2d51;
    blo_h  = _far_rotl(blo_h, 15);
    blo_h *= 0x1b873593;
    has_h ^= blo_h;
  }

  has_h ^= (c3_h)mur_u->len_d;
  has_h ^= has_h >> 16;
  has_h *= 0x85ebca6b;
  has_h ^= has_h >> 13;
  has_h *= 0xc2b2ae35;
  has_h ^= has_h >> 16;

  return (has_h >> 31) ^ (has_h & 0x7fffffff);
}

/** The list of what's under way.
**/

/* _far_work_new(): list a work that holds nothing yet.
*/
static struct _u3f_work*
_far_work_new(void)
{
  struct _u3f_work* wok_u;

  u3m_hold();
  wok_u = c3_calloc(sizeof(*wok_u));
  wok_u->fid_i = -1;
  wok_u->bad_o = c3n;
  wok_u->ser_d = ++_far_ser_d;
  wok_u->nex_u = _far_wok_u;
  _far_wok_u   = wok_u;
  u3m_hold_done();

  return wok_u;
}

/* _far_work_end(): let go of what [wok_u] holds, the temporary too if
**   [del_o], and unlist it.
*/
static void
_far_work_end(struct _u3f_work* wok_u, c3_o del_o)
{
  struct _u3f_work** per_u;

  u3m_hold();

  for ( per_u = &_far_wok_u; *per_u; per_u = &(*per_u)->nex_u ) {
    if ( *per_u == wok_u ) {
      *per_u = wok_u->nex_u;
      break;
    }
  }

  if ( wok_u->map_y ) {
    munmap(wok_u->map_y, wok_u->map_d);
  }
  if ( -1 != wok_u->fid_i ) {
    close(wok_u->fid_i);
  }
  if ( wok_u->pax_c ) {
    //  a file that was taken (see u3f_take()) and isn't the store's
    //  after all is its owner's again
    //
    if (  (c3y == del_o)
       && (  !wok_u->bak_c
          || (0 != c3_rename(wok_u->pax_c, wok_u->bak_c)) ) )
    {
      if ( wok_u->bak_c ) {
        fprintf(stderr, "far: give back %s: %s\r\n",
                        wok_u->bak_c, strerror(errno));
      }
      c3_unlink(wok_u->pax_c);
    }
    c3_free(wok_u->pax_c);
  }
  c3_free(wok_u->bak_c);
  c3_free(wok_u);

  u3m_hold_done();
}

/* u3f_here(): mark the pours and slabs under way.
*/
c3_d
u3f_here(void)
{
  return _far_ser_d;
}

/* u3f_back(): end the pours and slabs begun since [her_d].
*/
void
u3f_back(c3_d her_d)
{
  while ( _far_wok_u && (_far_wok_u->ser_d > her_d) ) {
    _far_work_end(_far_wok_u, c3y);
  }
}

/** Files.
**/

/* _far_seek(): open the file [rut_y] to read: home, or a temporary.
**   signals are held by the caller.
*/
static c3_i
_far_seek(const c3_y* rut_y)
{
  c3_i fid_i = -1;

  if ( _far_dir_c ) {
    c3_c* pax_c = _far_path(_far_dir_c, rut_y);

    fid_i = c3_open(pax_c, O_RDONLY | O_CLOEXEC);
    c3_free(pax_c);
  }
  if ( (-1 == fid_i) && _far_tmp_c ) {
    c3_c* pax_c = _far_path(_far_tmp_c, rut_y);

    fid_i = c3_open(pax_c, O_RDONLY | O_CLOEXEC);
    c3_free(pax_c);
  }
  return fid_i;
}

/* _far_have(): c3y if the file [rut_y] is in [dir_c].
*/
static c3_o
_far_have(const c3_c* dir_c, const c3_y* rut_y)
{
  c3_c*       pax_c = _far_path(dir_c, rut_y);
  struct stat buf_u;
  c3_o        hav_o = __( 0 == stat(pax_c, &buf_u) );

  c3_free(pax_c);
  return hav_o;
}

/* _far_size(): c3y if [pax_c] is a file, of [len_d] bytes.
*/
static c3_o
_far_size(const c3_c* pax_c, c3_d* len_d)
{
  struct stat buf_u;

  if ( 0 != stat(pax_c, &buf_u) ) {
    return c3n;
  }
  *len_d = (c3_d)buf_u.st_size;
  return c3y;
}

/* _far_move(): the file [old_c] is [new_c], in place of any there.
*/
static c3_i
_far_move(const c3_c* old_c, const c3_c* new_c)
{
#ifdef U3_OS_windows
  //  windows renames no file onto one that's there, and removes none
  //  that's read-only
  //
  chmod(new_c, 0600);
  c3_unlink(new_c);
#endif
  return c3_rename(old_c, new_c);
}

/* _far_pread_some(): read some of [len_d] at [off_d]: as pread().
*/
static ssize_t
_far_pread_some(c3_i fid_i, c3_y* buf_y, c3_d len_d, c3_d off_d)
{
  ssize_t ret_i;

  //  no signal moves a thread that's in the kernel and gets it
  //  anywhere, on windows (see rsignal_post_longjmp()): one that
  //  comes now is raised when the call is back
  //
#ifndef U3_OS_windows
  u3m_hold();
  ret_i = pread(fid_i, buf_y, len_d, (off_t)off_d);
  u3m_hold_done();

  if ( (ret_i >= 0) || (EFAULT != errno) ) {
    return ret_i;
  }
#endif

  //  the kernel writes to no page of the loom that isn't there yet, or
  //  that's guarded until it's first written to: those are seen to by
  //  a handler of ours, which a fault in the kernel doesn't reach, and
  //  the read fails. so the bytes are read to the stack, and copied
  //  from it. on windows there's no telling why a read failed, and
  //  every one goes this way
  //
  {
    c3_y bon_y[_far_wind];
    c3_d now_d = c3_min(len_d, (c3_d)sizeof(bon_y));

    u3m_hold();
    ret_i = pread(fid_i, bon_y, now_d, (off_t)off_d);
    u3m_hold_done();

    if ( ret_i > 0 ) {
      memcpy(buf_y, bon_y, (size_t)ret_i);
    }
  }
  return ret_i;
}

/* _far_pread(): read all of [len_d] at [off_d]. a file that ends
**   before them is one that isn't whole: that's a failure, not zeros.
*/
static c3_o
_far_pread(c3_i fid_i, c3_y* buf_y, c3_d len_d, c3_d off_d)
{
  while ( len_d ) {
    ssize_t ret_i = _far_pread_some(fid_i, buf_y, len_d, off_d);

    if ( ret_i < 0 ) {
      if ( EINTR == errno ) continue;
      return c3n;
    }
    if ( 0 == ret_i ) {
      fprintf(stderr, "far: read: file ends at %" PRIu64 "\r\n", off_d);
      errno = EIO;
      return c3n;
    }
    buf_y += ret_i;
    off_d += (c3_d)ret_i;
    len_d -= (c3_d)ret_i;
  }
  return c3y;
}

/* _far_pwrite(): write all of [len_d] at [off_d].
*/
static c3_o
_far_pwrite(c3_i fid_i, const c3_y* buf_y, c3_d len_d, c3_d off_d)
{
  while ( len_d ) {
    ssize_t ret_i;

    //  held: see _far_pread()
    //
    u3m_hold();
    ret_i = pwrite(fid_i, buf_y, len_d, (off_t)off_d);
    u3m_hold_done();

    if ( ret_i < 0 ) {
      if ( EINTR == errno ) continue;
      return c3n;
    }
    buf_y += ret_i;
    off_d += (c3_d)ret_i;
    len_d -= (c3_d)ret_i;
  }
  return c3y;
}

/* _far_copy(): the bytes of [old_c] are the file [new_c], on disk:
**   written beside it, and renamed, so [new_c] is never part of them.
*/
static c3_o
_far_copy(const c3_c* old_c, const c3_c* new_c)
{
  c3_y   buf_y[_far_wind];
  size_t len_i = strlen(new_c) + 32;
  c3_c*  mid_c = c3_malloc(len_i);
  c3_d   off_d = 0;
  c3_o   ret_o = c3y;
  c3_i   old_i, mid_i;

  snprintf(mid_c, len_i, "%s.%d", new_c, (c3_i)getpid());

  u3m_hold();

  chmod(mid_c, 0600);
  c3_unlink(mid_c);
  old_i = c3_open(old_c, O_RDONLY | O_CLOEXEC);
  mid_i = c3_open(mid_c, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);

  if ( (-1 == old_i) || (-1 == mid_i) ) {
    ret_o = c3n;
  }

  while ( c3y == ret_o ) {
    ssize_t ret_i = pread(old_i, buf_y, sizeof(buf_y), (off_t)off_d);

    if ( ret_i < 0 ) {
      if ( EINTR == errno ) continue;
      ret_o = c3n;
    }
    else if ( 0 == ret_i ) {
      break;
    }
    else {
      ret_o  = _far_pwrite(mid_i, buf_y, (c3_d)ret_i, off_d);
      off_d += (c3_d)ret_i;
    }
  }

  if ( (c3y == ret_o) && (0 != c3_sync(mid_i)) ) {
    ret_o = c3n;
  }
  if ( -1 != old_i ) close(old_i);
  if ( -1 != mid_i ) close(mid_i);

  if ( c3y == ret_o ) {
    chmod(mid_c, 0400);

    if ( 0 != _far_move(mid_c, new_c) ) {
      ret_o = c3n;
    }
  }
  if ( c3n == ret_o ) {
    c3_i err_i = errno;

    chmod(mid_c, 0600);
    c3_unlink(mid_c);
    errno = err_i;
  }

  u3m_hold_done();
  c3_free(mid_c);
  return ret_o;
}

/* _far_temp_path(): a new path among the temporaries. caller frees.
*/
static c3_c*
_far_temp_path(void)
{
  size_t len_i = strlen(_far_tmp_c) + 48;
  c3_c*  pax_c = c3_malloc(len_i);

  snprintf(pax_c, len_i, "%s/w%d-%" PRIu64,
           _far_tmp_c, (c3_i)getpid(), ++_far_num_d);
  return pax_c;
}

/* _far_temp_add(): [rut_y] names a temporary.
*/
static void
_far_temp_add(_far_temp** lis_u, const c3_y* rut_y)
{
  _far_temp* tem_u;

  for ( tem_u = *lis_u; tem_u; tem_u = tem_u->nex_u ) {
    if ( 0 == memcmp(tem_u->rut_y, rut_y, u3f_root_len) ) {
      return;
    }
  }

  tem_u = c3_malloc(sizeof(*tem_u));
  memcpy(tem_u->rut_y, rut_y, u3f_root_len);
  tem_u->nex_u = *lis_u;
  *lis_u = tem_u;
}

/* _far_temp_del(): [rut_y] names one no more.
*/
static void
_far_temp_del(_far_temp** lis_u, const c3_y* rut_y)
{
  _far_temp** per_u;

  for ( per_u = lis_u; *per_u; per_u = &(*per_u)->nex_u ) {
    if ( 0 == memcmp((*per_u)->rut_y, rut_y, u3f_root_len) ) {
      _far_temp* tem_u = *per_u;

      *per_u = tem_u->nex_u;
      c3_free(tem_u);
      return;
    }
  }
}

/* _far_name_it(): the finished temporary of [wok_u] takes the name
**   [rut_y], unless a file of its length has it, and [wok_u] ends.
**
**   a file at home of that name and another length is what a crash
**   left of one that was kept and not yet synced (see u3f_keep()):
**   nothing durable names it, and this one takes its place.
*/
static c3_o
_far_name_it(struct _u3f_work* wok_u, const c3_y* rut_y)
{
  c3_c* hom_c = _far_dir_c ? _far_path(_far_dir_c, rut_y) : 0;
  c3_c* tmp_c = _far_path(_far_tmp_c, rut_y);
  c3_o  hom_o = c3n;                  //  it goes home
  c3_o  ret_o = c3y;
  c3_d  new_d, old_d;

  u3m_hold();

  //  windows renames and removes no file that's open
  //
  if ( -1 != wok_u->fid_i ) {
    close(wok_u->fid_i);
    wok_u->fid_i = -1;
  }

  if ( c3n == _far_size(wok_u->pax_c, &new_d) ) {
    fprintf(stderr, "far: name %s: %s\r\n", wok_u->pax_c, strerror(errno));
    ret_o = c3n;
  }
  else {
    c3_o hav_o = c3n;                 //  the store has these bytes

    if ( hom_c && (c3y == _far_size(hom_c, &old_d)) ) {
      hav_o = __( old_d == new_d );
      hom_o = __( old_d != new_d );
    }
    else if ( (c3y == _far_size(tmp_c, &old_d)) && (old_d == new_d) ) {
      hav_o = c3y;
    }

    if ( c3y == hav_o ) {
      //  and the file they were in isn't to go back to where it came
      //  from (see u3f_take())
      //
      c3_free(wok_u->bak_c);
      wok_u->bak_c = 0;
      c3_unlink(wok_u->pax_c);
    }
    else {
      const c3_c* pax_c = _(hom_o) ? hom_c : tmp_c;

      chmod(wok_u->pax_c, 0400);

      if ( 0 != _far_move(wok_u->pax_c, pax_c) ) {
        fprintf(stderr, "far: name %s: %s\r\n", pax_c, strerror(errno));
        ret_o = c3n;
      }
      else if ( c3y == hom_o ) {
        fprintf(stderr, "far: %s was %" PRIu64 " bytes of %" PRIu64
                        ": replaced\r\n", hom_c, old_d, new_d);
        _far_temp_add(&_far_owe_u, rut_y);
      }
      else {
        _far_temp_add(&_far_tem_u, rut_y);
      }
    }
  }

  c3_free(hom_c);
  c3_free(tmp_c);

  //  a failure gives the file up
  //
  _far_work_end(wok_u, (c3y == ret_o) ? c3n : c3y);
  u3m_hold_done();

  return ret_o;
}

/** Lifecycle.
**/

/* _far_mkdir(): make the folder [dir_c], and those above it.
*/
static void
_far_mkdir(const c3_c* dir_c)
{
  c3_c* pax_c = strdup(dir_c);
  c3_c* sep_c;

  for ( sep_c = pax_c + 1; (sep_c = strchr(sep_c, '/')); sep_c++ ) {
    *sep_c = 0;
    c3_mkdir(pax_c, 0700);
    *sep_c = '/';
  }

  if ( (0 != c3_mkdir(pax_c, 0700)) && (EEXIST != errno) ) {
    fprintf(stderr, "far: mkdir %s: %s\r\n", pax_c, strerror(errno));
    u3_assert(0);
  }
  c3_free(pax_c);
}

/* _far_empty(): delete the files in [dir_c].
*/
static void
_far_empty(const c3_c* dir_c)
{
  DIR*           dir_u = c3_opendir(dir_c);
  struct dirent* ent_u;

  if ( !dir_u ) {
    return;
  }

  while ( (ent_u = readdir(dir_u)) ) {
    if (  (0 != strcmp(ent_u->d_name, "."))
       && (0 != strcmp(ent_u->d_name, "..")) )
    {
      size_t len_i = strlen(dir_c) + strlen(ent_u->d_name) + 2;
      c3_c*  pax_c = c3_malloc(len_i);

      snprintf(pax_c, len_i, "%s/%s", dir_c, ent_u->d_name);
      chmod(pax_c, 0600);
      c3_unlink(pax_c);
      c3_free(pax_c);
    }
  }
  closedir(dir_u);
}

/* u3f_init(): temporaries go in [tmp_c], made if need be, and emptied
**   if [wyp_o].
*/
void
u3f_init(const c3_c* tmp_c, c3_o wyp_o)
{
  c3_free(_far_tmp_c);
  _far_tmp_c = strdup(tmp_c);
  _far_mkdir(_far_tmp_c);

  if ( c3y == wyp_o ) {
    _far_empty(_far_tmp_c);
  }
}

/* u3f_home(): kept files are in [dir_c], made if need be.
*/
void
u3f_home(const c3_c* dir_c)
{
  c3_free(_far_dir_c);
  _far_dir_c = strdup(dir_c);
  _far_mkdir(_far_dir_c);
}

/* u3f_live(): c3y if there's a store.
*/
c3_o
u3f_live(void)
{
  return __( (0 != _far_tmp_c) && (0 != u3f_Min_d) );
}

/* u3f_wipe(): delete the folder [dir_c] and the files in it.
*/
void
u3f_wipe(const c3_c* dir_c)
{
  _far_empty(dir_c);
  c3_rmdir(dir_c);
}

/* u3f_tidy(): release every map, and delete the temporaries made since
**   the last call that weren't kept.
*/
void
u3f_tidy(void)
{
  u3m_hold();

  while ( _far_map_u ) {
    _far_maps* map_u = _far_map_u;

    _far_map_u = map_u->nex_u;
    munmap(map_u->map_y, map_u->len_d);
    c3_free(map_u);
  }
  _far_map_d = 0;
  _far_she_d = 0;

  while ( _far_fla_u ) {
    _far_flat* fla_u = _far_fla_u;

    _far_fla_u = fla_u->nex_u;
    c3_free(fla_u);
  }

  while ( _far_tem_u ) {
    _far_temp* tem_u = _far_tem_u;
    c3_c*      pax_c = _far_path(_far_tmp_c, tem_u->rut_y);

    _far_tem_u = tem_u->nex_u;
    chmod(pax_c, 0600);
    c3_unlink(pax_c);
    c3_free(pax_c);
    c3_free(tem_u);
  }

  u3m_hold_done();
}

/** Writing.
**/

/* _far_work_file(): a listed work with a new temporary, open to write.
*/
static struct _u3f_work*
_far_work_file(void)
{
  struct _u3f_work* wok_u;

  if ( !_far_tmp_c ) {
    return 0;
  }

  wok_u = _far_work_new();

  u3m_hold();
  wok_u->pax_c = _far_temp_path();
  wok_u->fid_i = c3_open(wok_u->pax_c,
                         O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
  u3m_hold_done();

  if ( -1 == wok_u->fid_i ) {
    fprintf(stderr, "far: open %s: %s\r\n", wok_u->pax_c, strerror(errno));
    _far_work_end(wok_u, c3n);
    return 0;
  }
  return wok_u;
}

/* u3f_pour_open(): begin a file. 0 if it can't be.
*/
u3f_pour*
u3f_pour_open(void)
{
  struct _u3f_work* wok_u = _far_work_file();

  if ( wok_u ) {
    blake3_hasher_init(&wok_u->has_u);
    _far_murk_init(&wok_u->mur_u, 0xcafebabe);
  }
  return wok_u;
}

/* _far_pour_zero(): the zeros held back are bytes of the file after all.
*/
static void
_far_pour_zero(u3f_pour* por_u)
{
  static const c3_y zer_y[4096];
  c3_d              zer_d = por_u->zer_d;

  _far_murk_zero(&por_u->mur_u, zer_d);

  //  never written: the file has a hole there
  //
  por_u->len_d += zer_d;
  por_u->zer_d  = 0;

  while ( zer_d ) {
    c3_d now_d = c3_min(zer_d, sizeof(zer_y));

    blake3_hasher_update(&por_u->has_u, zer_y, now_d);
    zer_d -= now_d;
  }
}

/* u3f_pour_add(): the next [len_d] bytes.
*/
c3_o
u3f_pour_add(u3f_pour* por_u, const c3_y* byt_y, c3_d len_d)
{
  c3_d zer_d = _far_tail(byt_y, len_d);
  c3_d dat_d = len_d - zer_d;

  if ( c3n == por_u->bad_o ) {
    if ( dat_d ) {
      if ( por_u->zer_d ) {
        _far_pour_zero(por_u);
      }

      if ( c3n == _far_pwrite(por_u->fid_i, byt_y, dat_d, por_u->len_d) ) {
        fprintf(stderr, "far: write: %s\r\n", strerror(errno));
        por_u->bad_o = c3y;
        return c3n;
      }

      blake3_hasher_update(&por_u->has_u, byt_y, dat_d);
      _far_murk_add(&por_u->mur_u, byt_y, dat_d);
      por_u->len_d += dat_d;
    }
    por_u->zer_d += zer_d;
  }
  return _(por_u->bad_o) ? c3n : c3y;
}

/* _far_span_scan(): the bytes of [num_w] spans, in order, to [fun_f];
**   c3n ends it.
*/
static c3_o
_far_span_scan(const u3f_span* spa_u,
               c3_w            num_w,
               c3_o          (*fun_f)(void*, const c3_y*, c3_d),
               void*           ptr_v)
{
  c3_y buf_y[_far_wind];
  c3_w i_w;

  for ( i_w = 0; i_w < num_w; i_w++ ) {
    c3_d off_d = spa_u[i_w].off_d;
    c3_d len_d = spa_u[i_w].len_d;

    if ( c3y == _far_zero(&spa_u[i_w]) ) {
      memset(buf_y, 0, c3_min(len_d, sizeof(buf_y)));

      while ( len_d ) {
        c3_d now_d = c3_min(len_d, sizeof(buf_y));

        if ( c3n == fun_f(ptr_v, buf_y, now_d) ) return c3n;
        len_d -= now_d;
      }
    }
    else {
      struct _u3f_work* wok_u = _far_work_new();
      c3_o              ret_o = c3y;

      u3m_hold();
      wok_u->fid_i = _far_seek(spa_u[i_w].rut_y);
      u3m_hold_done();

      if ( -1 == wok_u->fid_i ) {
        fprintf(stderr, "far: scan: %s\r\n", strerror(errno));
        ret_o = c3n;
      }

      while ( len_d && (c3y == ret_o) ) {
        c3_d now_d = c3_min(len_d, sizeof(buf_y));

        if (  (c3n == _far_pread(wok_u->fid_i, buf_y, now_d, off_d))
           || (c3n == fun_f(ptr_v, buf_y, now_d)) )
        {
          ret_o = c3n;
        }
        off_d += now_d;
        len_d -= now_d;
      }

      _far_work_end(wok_u, c3n);

      if ( c3n == ret_o ) return c3n;
    }
  }
  return c3y;
}

/* u3f_scan(): the bytes of [num_w] spans, in order, to [fun_f]; c3n
**   from it, or from a read, ends the scan and is produced.
*/
c3_o
u3f_scan(const u3f_span* spa_u,
         c3_w            num_w,
         c3_o          (*fun_f)(void*, const c3_y*, c3_d),
         void*           ptr_v)
{
  return _far_span_scan(spa_u, num_w, fun_f, ptr_v);
}

static c3_o
_far_pour_scan(void* ptr_v, const c3_y* byt_y, c3_d len_d)
{
  return u3f_pour_add(ptr_v, byt_y, len_d);
}

/* u3f_pour_span(): the bytes of [spa_u] are next.
*/
c3_o
u3f_pour_span(u3f_pour* por_u, const u3f_span* spa_u)
{
  if ( c3y == _far_zero(spa_u) ) {
    por_u->zer_d += spa_u->len_d;
    return _(por_u->bad_o) ? c3n : c3y;
  }
  return _far_span_scan(spa_u, 1, _far_pour_scan, por_u);
}

/* _far_mug_file(): the mug of the first [len_d] bytes of [fid_i], from
**   the seed [syd_h] on.
*/
static c3_m
_far_mug_file(c3_i fid_i, c3_d len_d, c3_h syd_h)
{
  c3_y buf_y[_far_wind];
  c3_h end_h = 0xcafebabe + 8;

  for ( ; syd_h != end_h; syd_h++ ) {
    _far_murk mur_u;
    c3_d      off_d = 0;
    c3_m      mug_m;

    _far_murk_init(&mur_u, syd_h);

    while ( off_d < len_d ) {
      c3_d now_d = c3_min(len_d - off_d, sizeof(buf_y));

      if ( c3n == _far_pread(fid_i, buf_y, now_d, off_d) ) {
        return 0;
      }
      _far_murk_add(&mur_u, buf_y, now_d);
      off_d += now_d;
    }

    if ( (mug_m = _far_murk_done(&mur_u)) ) {
      return mug_m;
    }
  }
  return 0x7fff;
}

/* u3f_pour_mint(): end the file.
*/
c3_o
u3f_pour_mint(u3f_pour* por_u, u3f_span* spa_u, c3_m* mug_m)
{
  if ( c3y == por_u->bad_o ) {
    _far_work_end(por_u, c3y);
    return c3n;
  }

  memset(spa_u, 0, sizeof(*spa_u));
  spa_u->len_d = por_u->len_d;

  if ( !por_u->len_d ) {
    *mug_m = 0;
    c3_free(por_u->bak_c);
    por_u->bak_c = 0;
    _far_work_end(por_u, c3y);
    return c3y;
  }

  blake3_hasher_finalize(&por_u->has_u, spa_u->rut_y, u3f_root_len);

  if ( !(*mug_m = _far_murk_done(&por_u->mur_u)) ) {
    *mug_m = _far_mug_file(por_u->fid_i, por_u->len_d, 0xcafebabe + 1);
  }

  //  a hole at the end, of zeros that were bytes after all, isn't there
  //  until the file is that long
  //
  {
    c3_i ret_i;

    u3m_hold();
    ret_i = ftruncate(por_u->fid_i, (off_t)por_u->len_d);
    u3m_hold_done();

    if ( 0 != ret_i ) {
      fprintf(stderr, "far: truncate: %s\r\n", strerror(errno));
      _far_work_end(por_u, c3y);
      return c3n;
    }
  }

  return _far_name_it(por_u, spa_u->rut_y);
}

/* u3f_pour_drop(): give the file up.
*/
void
u3f_pour_drop(u3f_pour* por_u)
{
  _far_work_end(por_u, c3y);
}

/* _far_slab_map(): map [len_d] bytes of the slab's file, which is made
**   that long.
*/
static c3_o
_far_slab_map(u3f_slab* sab_u, c3_d len_d)
{
  struct _u3f_work* wok_u = sab_u->wok_u;
  c3_o              ret_o = c3y;
  c3_i              fid_i;

  u3m_hold();

  if ( wok_u->map_y ) {
    munmap(wok_u->map_y, wok_u->map_d);
    wok_u->map_y = 0;
    wok_u->map_d = 0;
  }

  fid_i = c3_open(wok_u->pax_c, O_RDWR | O_CLOEXEC);

  if (  (-1 == fid_i)
     || (0 != ftruncate(fid_i, (off_t)len_d)) )
  {
    fprintf(stderr, "far: slab %s: %s\r\n", wok_u->pax_c, strerror(errno));
    ret_o = c3n;
  }
  else {
    void* map_v = mmap(0, len_d, PROT_READ | PROT_WRITE, MAP_SHARED, fid_i, 0);

    if ( MAP_FAILED == map_v ) {
      fprintf(stderr, "far: slab map: %s\r\n", strerror(errno));
      ret_o = c3n;
    }
    else {
      wok_u->map_y = map_v;
      wok_u->map_d = len_d;
    }
  }

  if ( -1 != fid_i ) {
    close(fid_i);
  }

  sab_u->buf_y = wok_u->map_y;
  sab_u->len_d = wok_u->map_d;

  u3m_hold_done();
  return ret_o;
}

/* u3f_slab_open(): [len_d] zero bytes to write on.
*/
c3_o
u3f_slab_open(u3f_slab* sab_u, c3_d len_d)
{

  struct _u3f_work* wok_u = _far_work_file();

  sab_u->buf_y = 0;
  sab_u->len_d = 0;
  sab_u->wok_u = wok_u;

  if ( !wok_u ) {
    return c3n;
  }

  //  the mapping keeps the file; the descriptor isn't held
  //
  u3m_hold();
  close(wok_u->fid_i);
  wok_u->fid_i = -1;
  u3m_hold_done();

  if ( c3n == _far_slab_map(sab_u, len_d) ) {
    u3f_slab_drop(sab_u);
    return c3n;
  }
  return c3y;
}

/* u3f_slab_grow(): make it [len_d] bytes; [buf_y] may move.
*/
c3_o
u3f_slab_grow(u3f_slab* sab_u, c3_d len_d)
{
  return _far_slab_map(sab_u, len_d);
}

/* u3f_slab_mint(): as u3f_pour_mint().
*/
c3_o
u3f_slab_mint(u3f_slab* sab_u, u3f_span* spa_u, c3_m* mug_m)
{
  struct _u3f_work* wok_u = sab_u->wok_u;
  c3_d              len_d = sab_u->len_d;
  c3_o              ret_o;

  len_d -= _far_tail(sab_u->buf_y, len_d);

  memset(spa_u, 0, sizeof(*spa_u));
  spa_u->len_d = len_d;
  *mug_m = 0;

  if ( !len_d ) {
    u3f_slab_drop(sab_u);
    return c3y;
  }

  //  hashed a stretch at a time, letting each stretch's pages go: they
  //  are the file's, and needn't stay in memory
  //
  {
    blake3_hasher has_u;
    _far_murk     mur_u;
    c3_d          off_d = 0;

    blake3_hasher_init(&has_u);
    _far_murk_init(&mur_u, 0xcafebabe);

    while ( off_d < len_d ) {
      c3_d now_d = c3_min(len_d - off_d, 1ULL << 26);

      blake3_hasher_update(&has_u, sab_u->buf_y + off_d, now_d);
      _far_murk_add(&mur_u, sab_u->buf_y + off_d, now_d);
#if defined(MADV_DONTNEED) && !defined(U3_OS_windows)
      if ( !(off_d & 0xffff) ) {
        madvise(sab_u->buf_y + off_d, now_d, MADV_DONTNEED);
      }
#endif
      off_d += now_d;
    }

    blake3_hasher_finalize(&has_u, spa_u->rut_y, u3f_root_len);

    if ( !(*mug_m = _far_murk_done(&mur_u)) ) {
      *mug_m = u3r_mug_bytes(sab_u->buf_y, len_d);
    }
  }

  u3m_hold();
  munmap(wok_u->map_y, wok_u->map_d);
  wok_u->map_y = 0;
  wok_u->map_d = 0;

  if ( 0 != truncate(wok_u->pax_c, (off_t)len_d) ) {
    fprintf(stderr, "far: truncate: %s\r\n", strerror(errno));
    _far_work_end(wok_u, c3y);
    ret_o = c3n;
  }
  else {
    ret_o = _far_name_it(wok_u, spa_u->rut_y);
  }
  u3m_hold_done();

  sab_u->buf_y = 0;
  sab_u->len_d = 0;
  sab_u->wok_u = 0;
  return ret_o;
}

/* u3f_slab_drop(): give the file up.
*/
void
u3f_slab_drop(u3f_slab* sab_u)
{
  if ( sab_u->wok_u ) {
    _far_work_end(sab_u->wok_u, c3y);
  }
  sab_u->buf_y = 0;
  sab_u->len_d = 0;
  sab_u->wok_u = 0;
}

/* _far_clone(): make [new_c] a clone of [old_c], if the filesystem can.
*/
static c3_o
_far_clone(const c3_c* old_c, const c3_c* new_c)
{
#if defined(U3_OS_osx)
  return __( 0 == clonefile(old_c, new_c, 0) );
#elif defined(U3_OS_linux)
  c3_i old_i = c3_open(old_c, O_RDONLY | O_CLOEXEC);
  c3_i new_i;
  c3_o ret_o = c3n;

  if ( -1 == old_i ) {
    return c3n;
  }

  new_i = c3_open(new_c, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);

  if ( -1 != new_i ) {
    ret_o = __( 0 == ioctl(new_i, FICLONE, old_i) );
    close(new_i);

    if ( c3n == ret_o ) {
      c3_unlink(new_c);
    }
  }
  close(old_i);
  return ret_o;
#else
  (void)old_c; (void)new_c;
  return c3n;
#endif
}

/* _far_work_hash(): [wok_u] holds a whole file, open: name it by its
**   bytes, less its trailing zeros, which aren't an atom's.
*/
static c3_o
_far_work_hash(struct _u3f_work* wok_u, u3f_span* spa_u, c3_m* mug_m)
{
  c3_y buf_y[_far_wind];
  c3_i fid_i = wok_u->fid_i;
  {
    struct stat buf_u;
    c3_d        off_d = 0;
    c3_d        len_d, zer_d = 0;

    c3_i        ret_i;

    u3m_hold();
    ret_i = fstat(fid_i, &buf_u);
    u3m_hold_done();

    if ( 0 != ret_i ) {
      _far_work_end(wok_u, c3y);
      return c3n;
    }
    len_d = (c3_d)buf_u.st_size;

    blake3_hasher_init(&wok_u->has_u);
    _far_murk_init(&wok_u->mur_u, 0xcafebabe);

    while ( off_d < len_d ) {
      c3_d now_d = c3_min(len_d - off_d, sizeof(buf_y));
      c3_d tal_d, dat_d;

      if ( c3n == _far_pread(fid_i, buf_y, now_d, off_d) ) {
        _far_work_end(wok_u, c3y);
        return c3n;
      }

      tal_d = _far_tail(buf_y, now_d);
      dat_d = now_d - tal_d;

      if ( dat_d ) {
        wok_u->zer_d = zer_d;
        _far_pour_zero(wok_u);
        zer_d = 0;

        blake3_hasher_update(&wok_u->has_u, buf_y, dat_d);
        _far_murk_add(&wok_u->mur_u, buf_y, dat_d);
        wok_u->len_d += dat_d;
      }
      zer_d += tal_d;
      off_d += now_d;
    }
  }

  return u3f_pour_mint(wok_u, spa_u, mug_m);
}

/* u3f_file(): a file of the host's, as a file of the store.
*/
c3_o
u3f_file(const c3_c* pax_c, u3f_span* spa_u, c3_m* mug_m)
{
  c3_y              buf_y[_far_wind];
  struct _u3f_work* wok_u;
  c3_o              clo_o;

  if ( !_far_tmp_c ) {
    return c3n;
  }

  wok_u = _far_work_new();

  //  a clone is the file as it was when cloned, whatever is written to
  //  it while it's read here
  //
  u3m_hold();
  wok_u->pax_c = _far_temp_path();
  clo_o = _far_clone(pax_c, wok_u->pax_c);

  if ( c3y == clo_o ) {
    chmod(wok_u->pax_c, 0600);
    wok_u->fid_i = c3_open(wok_u->pax_c, O_RDWR | O_CLOEXEC);
  }
  u3m_hold_done();

  if ( c3n == clo_o ) {
    u3f_pour* por_u;
    c3_o      ret_o = c3y;
    c3_d      off_d = 0;

    _far_work_end(wok_u, c3n);

    if ( !(por_u = u3f_pour_open()) ) {
      return c3n;
    }

    wok_u = _far_work_new();
    u3m_hold();
    wok_u->fid_i = c3_open(pax_c, O_RDONLY | O_CLOEXEC);
    u3m_hold_done();

    if ( -1 == wok_u->fid_i ) {
      ret_o = c3n;
    }

    while ( c3y == ret_o ) {
      ssize_t ret_i = pread(wok_u->fid_i, buf_y, sizeof(buf_y), (off_t)off_d);

      if ( ret_i < 0 ) {
        if ( EINTR == errno ) continue;
        ret_o = c3n;
      }
      else if ( 0 == ret_i ) {
        break;
      }
      else {
        ret_o  = u3f_pour_add(por_u, buf_y, (c3_d)ret_i);
        off_d += (c3_d)ret_i;
      }
    }

    _far_work_end(wok_u, c3n);

    if ( c3n == ret_o ) {
      u3f_pour_drop(por_u);
      return c3n;
    }
    return u3f_pour_mint(por_u, spa_u, mug_m);
  }

  if ( -1 == wok_u->fid_i ) {
    _far_work_end(wok_u, c3y);
    return c3n;
  }

  return _far_work_hash(wok_u, spa_u, mug_m);
}

/* u3f_take(): the host's file [pax_c], which must be on the store's
**   filesystem, becomes a file of the store: moved, not copied.
*/
c3_o
u3f_take(const c3_c* pax_c, u3f_span* spa_u, c3_m* mug_m)
{
  struct _u3f_work* wok_u;

  if ( !_far_tmp_c ) {
    return c3n;
  }

  wok_u = _far_work_new();

  u3m_hold();
  wok_u->pax_c = _far_temp_path();

  //  from here until it has its name, whatever gives the file up, a
  //  failure or what unwinds a computation (see u3f_back()), moves it
  //  back to [pax_c]
  //
  if ( 0 == c3_rename(pax_c, wok_u->pax_c) ) {
    wok_u->bak_c = strdup(pax_c);
    chmod(wok_u->pax_c, 0600);
    wok_u->fid_i = c3_open(wok_u->pax_c, O_RDWR | O_CLOEXEC);
  }
  u3m_hold_done();

  if ( -1 == wok_u->fid_i ) {
    fprintf(stderr, "far: take %s: %s\r\n", pax_c, strerror(errno));
    _far_work_end(wok_u, wok_u->bak_c ? c3y : c3n);
    return c3n;
  }
  return _far_work_hash(wok_u, spa_u, mug_m);
}

/* u3f_keep(): the file [rut_y] is to outlast u3f_tidy().
*/
c3_o
u3f_keep(const c3_y* rut_y)
{
  c3_o ret_o = c3y;

  u3m_hold();

  if ( !_far_dir_c ) {
    //  no home: the temporary is the file
    //
    _far_temp_del(&_far_tem_u, rut_y);
  }
  else {
    c3_c* tmp_c = _far_path(_far_tmp_c, rut_y);
    c3_c* pax_c = _far_path(_far_dir_c, rut_y);
    c3_d  tmp_d, hom_d;
    c3_o  tmp_o = _far_size(tmp_c, &tmp_d);
    c3_o  hom_o = _far_size(pax_c, &hom_d);

    if ( (c3y == hom_o) && ((c3n == tmp_o) || (tmp_d == hom_d)) ) {
      //  it's home already
      //
      //  XX windows: a temporary that's mapped stays until u3f_tidy()
      //
      if ( (c3y == tmp_o) && (0 == c3_unlink(tmp_c)) ) {
        _far_temp_del(&_far_tem_u, rut_y);
      }
    }
    else {
      //  what's home is of another length: see _far_name_it()
      //
      if ( c3y == hom_o ) {
        chmod(pax_c, 0600);
        c3_unlink(pax_c);
      }

      if ( 0 == c3_rename(tmp_c, pax_c) ) {
        _far_temp_del(&_far_tem_u, rut_y);
        _far_temp_add(&_far_owe_u, rut_y);
      }
      //  windows renames no file that's mapped, and no filesystem one
      //  that's on another: it gets a second name, or a copy, and the
      //  temporary stays until u3f_tidy()
      //
      //  XX a copy this long holds signals this long
      //
      else if (  (0 == c3_link(tmp_c, pax_c))
              || (c3y == _far_clone(tmp_c, pax_c))
              || (c3y == _far_copy(tmp_c, pax_c)) )
      {
        _far_temp_add(&_far_owe_u, rut_y);
      }
      else {
        fprintf(stderr, "far: keep %s: %s\r\n", pax_c, strerror(errno));
        ret_o = c3n;
      }
    }
    c3_free(pax_c);
    c3_free(tmp_c);
  }

  u3m_hold_done();
  return ret_o;
}

/* _far_sync_dir(): the folder [dir_c]'s entries are on disk.
*/
static c3_o
_far_sync_dir(const c3_c* dir_c)
{
#ifdef U3_OS_windows
  (void)dir_c;
  return c3y;
#else
  c3_i fid_i = c3_open(dir_c, O_RDONLY | O_CLOEXEC);
  c3_o ret_o;

  if ( -1 == fid_i ) {
    return c3n;
  }
  ret_o = __( 0 == c3_sync(fid_i) );
  close(fid_i);
  return ret_o;
#endif
}

/* u3f_have(): c3y if the bytes of [spa_u] are there to read.
*/
c3_o
u3f_have(const u3f_span* spa_u)
{
  struct stat buf_u;
  c3_o        hav_o = c3n;
  c3_i        fid_i;

  if ( c3y == _far_zero(spa_u) ) {
    return c3y;
  }

  u3m_hold();
  fid_i = _far_seek(spa_u->rut_y);

  if ( -1 != fid_i ) {
    hav_o = __(  (0 == fstat(fid_i, &buf_u))
              && ((spa_u->off_d + spa_u->len_d) <= (c3_d)buf_u.st_size) );
    close(fid_i);
  }
  u3m_hold_done();

  return hav_o;
}

/* u3f_sync_plan(): what was kept since the last call, and what
**   earlier calls' debts left unpaid, as a debt to pay with
**   u3f_sync_work(); 0 if there's nothing.
*/
u3f_debt*
u3f_sync_plan(void)
{
  u3f_debt*  bad_u = __atomic_exchange_n(&_far_bad_u, 0, __ATOMIC_SEQ_CST);
  u3f_debt*  det_u;
  _far_temp* tem_u;
  c3_w       num_w = 0;

  if ( !_far_owe_u ) {
    return bad_u;
  }

  u3m_hold();

  for ( tem_u = _far_owe_u; tem_u; tem_u = tem_u->nex_u ) {
    num_w++;
  }

  det_u = c3_malloc(sizeof(*det_u) + (num_w * sizeof(c3_c*)));
  det_u->nex_u = bad_u;
  det_u->dir_c = strdup(_far_dir_c);
  det_u->num_w = 0;

  while ( _far_owe_u ) {
    tem_u = _far_owe_u;
    det_u->pax_c[det_u->num_w++] = _far_path(_far_dir_c, tem_u->rut_y);
    _far_owe_u = tem_u->nex_u;
    c3_free(tem_u);
  }

  u3m_hold_done();
  return det_u;
}

/* _far_sync_debt(): the files of the one debt [det_u], and their
**   folder's entries, are on disk.
*/
static c3_o
_far_sync_debt(const u3f_debt* det_u)
{
  c3_o ret_o = c3y;
  c3_w i_w;

  for ( i_w = 0; i_w < det_u->num_w; i_w++ ) {
#ifdef U3_OS_windows
    //  windows flushes only what's open to write, and opens no
    //  read-only file that way
    //
    c3_i fid_i;

    chmod(det_u->pax_c[i_w], 0600);
    fid_i = c3_open(det_u->pax_c[i_w], O_RDWR | O_CLOEXEC);
    chmod(det_u->pax_c[i_w], 0400);
#else
    c3_i fid_i = c3_open(det_u->pax_c[i_w], O_RDONLY | O_CLOEXEC);
#endif

    if ( (-1 == fid_i) || (0 != c3_sync(fid_i)) ) {
      fprintf(stderr, "far: sync %s: %s\r\n",
                      det_u->pax_c[i_w], strerror(errno));
      ret_o = c3n;
    }
    if ( -1 != fid_i ) {
      close(fid_i);
    }
  }

  if ( c3n == _far_sync_dir(det_u->dir_c) ) {
    fprintf(stderr, "far: sync %s: %s\r\n", det_u->dir_c, strerror(errno));
    ret_o = c3n;
  }
  return ret_o;
}

/* u3f_sync_work(): the files of [det_u], and their folder's entries,
**   are on disk. on any thread. [det_u] is no longer the caller's: if
**   any of it failed, all of it is owed still, and the next
**   u3f_sync_plan() has it.
*/
c3_o
u3f_sync_work(u3f_debt* det_u)
{
  u3f_debt* one_u;
  u3f_debt* las_u = det_u;
  c3_o      ret_o = c3y;

  for ( one_u = det_u; one_u; one_u = one_u->nex_u ) {
    if ( c3n == _far_sync_debt(one_u) ) {
      ret_o = c3n;
    }
    las_u = one_u;
  }

  if ( c3n == ret_o ) {
    u3f_debt* old_u = __atomic_load_n(&_far_bad_u, __ATOMIC_SEQ_CST);

    do {
      las_u->nex_u = old_u;
    }
    while ( !__atomic_compare_exchange_n(&_far_bad_u, &old_u, det_u, 0,
                                         __ATOMIC_SEQ_CST,
                                         __ATOMIC_SEQ_CST) );
    return c3n;
  }

  while ( det_u ) {
    c3_w i_w;

    one_u = det_u;
    det_u = one_u->nex_u;

    for ( i_w = 0; i_w < one_u->num_w; i_w++ ) {
      c3_free(one_u->pax_c[i_w]);
    }
    c3_free(one_u->dir_c);
    c3_free(one_u);
  }
  return c3y;
}

/* u3f_sync(): what was kept since the last call is on disk.
*/
c3_o
u3f_sync(void)
{
  u3f_debt* det_u = u3f_sync_plan();

  return det_u ? u3f_sync_work(det_u) : c3y;
}

/** Reading.
**/

/* u3f_size(): bytes in [num_w] spans.
*/
c3_d
u3f_size(const u3f_span* spa_u, c3_w num_w)
{
  c3_d len_d = 0;
  c3_w i_w;

  for ( i_w = 0; i_w < num_w; i_w++ ) {
    len_d += spa_u[i_w].len_d;
  }
  return len_d;
}

/* u3f_open(): the file named [rut_y], open to read: the caller's to
**   close. -1 if it can't be.
*/
c3_i
u3f_open(const c3_y* rut_y)
{
  c3_i fid_i;

  u3m_hold();
  fid_i = _far_seek(rut_y);
  u3m_hold_done();

  return fid_i;
}

/* u3f_hand_init(), u3f_hand_done(): a file kept open between reads.
*/
void
u3f_hand_init(u3f_hand* han_u)
{
  memset(han_u, 0, sizeof(*han_u));
  han_u->fid_i = -1;
}

void
u3f_hand_done(u3f_hand* han_u)
{
  if ( -1 != han_u->fid_i ) {
    close(han_u->fid_i);
    han_u->fid_i = -1;
  }
}

/* _far_hand_seek(): the file named [rut_y], open in [han_u].
*/
static c3_i
_far_hand_seek(u3f_hand* han_u, const c3_y* rut_y)
{
  if (  (-1 == han_u->fid_i)
     || (0 != memcmp(han_u->rut_y, rut_y, sizeof(han_u->rut_y))) )
  {
    u3f_hand_done(han_u);
    han_u->fid_i = _far_seek(rut_y);
    memcpy(han_u->rut_y, rut_y, sizeof(han_u->rut_y));
  }
  return han_u->fid_i;
}

/* u3f_read(): [len_d] bytes at [off_d] of the spans, into [buf_y].
*/
c3_o
u3f_read(const u3f_span* spa_u,
         c3_w            num_w,
         c3_d            off_d,
         c3_d            len_d,
         c3_y*           buf_y)
{
  return u3f_read_with(0, spa_u, num_w, off_d, len_d, buf_y);
}

/* u3f_read_with(): as u3f_read(), with the file last read from kept
**   open in [han_u], if it's given.
*/
c3_o
u3f_read_with(u3f_hand*       han_u,
              const u3f_span* spa_u,
              c3_w            num_w,
              c3_d            off_d,
              c3_d            len_d,
              c3_y*           buf_y)
{
  c3_w i_w;

  for ( i_w = 0; (i_w < num_w) && len_d; i_w++ ) {
    c3_d spa_d = spa_u[i_w].len_d;

    if ( off_d >= spa_d ) {
      off_d -= spa_d;
      continue;
    }

    {
      c3_d now_d = c3_min(len_d, spa_d - off_d);

      if ( c3y == _far_zero(&spa_u[i_w]) ) {
        memset(buf_y, 0, now_d);
      }
      else {
        c3_i fid_i;
        c3_o ret_o;

        //  XX a read this long holds signals this long
        //
        u3m_hold();
        fid_i = han_u ? _far_hand_seek(han_u, spa_u[i_w].rut_y)
                      : _far_seek(spa_u[i_w].rut_y);
        ret_o = ( -1 == fid_i )
                ? c3n
                : _far_pread(fid_i, buf_y, now_d, spa_u[i_w].off_d + off_d);
        if ( -1 == fid_i ) {
          c3_c* pax_c = _far_path(_far_tmp_c ? _far_tmp_c : "", spa_u[i_w].rut_y);

          fprintf(stderr, "far: read %s: %s\r\n",
                          strrchr(pax_c, '/') + 1, strerror(errno));
          c3_free(pax_c);
        }
        if ( !han_u && (-1 != fid_i) ) {
          close(fid_i);
        }
        u3m_hold_done();

        if ( c3n == ret_o ) {
          if ( -1 != fid_i ) {
            fprintf(stderr, "far: read: %s\r\n", strerror(errno));
          }
          return c3n;
        }
      }

      buf_y += now_d;
      len_d -= now_d;
      off_d  = 0;
    }
  }

  if ( len_d ) {
    memset(buf_y, 0, len_d);
  }
  return c3y;
}

/* u3f_shed(): let the maps' pages go: they come back from their files
**   when next read.
*/
void
u3f_shed(void)
{
#if defined(MADV_DONTNEED) && !defined(U3_OS_windows)
  _far_maps* map_u;

  for ( map_u = _far_map_u; map_u; map_u = map_u->nex_u ) {
    madvise(map_u->map_y, map_u->len_d, MADV_DONTNEED);
  }
#endif
  _far_she_d = _far_map_d;
}

/* _far_maps_shed(): let the maps' pages go, each time the budget has
**   been mapped again.
*/
static void
_far_maps_shed(void)
{
  if ( (_far_map_d - _far_she_d) > _far_shed ) {
    u3f_shed();
  }
}

/* _far_map_file(): the file [rut_y], mapped read-only until u3f_tidy().
*/
static _far_maps*
_far_map_file(const c3_y* rut_y)
{
  _far_maps* map_u;

  for ( map_u = _far_map_u; map_u; map_u = map_u->nex_u ) {
    if ( 0 == memcmp(map_u->rut_y, rut_y, u3f_root_len) ) {
      return map_u;
    }
  }

  {
    struct stat buf_u;
    void*       map_v = MAP_FAILED;
    c3_i        fid_i;

    _far_maps_shed();

    u3m_hold();

    fid_i = _far_seek(rut_y);

    if ( (-1 != fid_i) && (0 == fstat(fid_i, &buf_u)) && buf_u.st_size ) {
      map_v = mmap(0, (size_t)buf_u.st_size, PROT_READ, MAP_SHARED, fid_i, 0);
    }
    if ( -1 != fid_i ) {
      close(fid_i);
    }

    if ( MAP_FAILED != map_v ) {
      map_u = c3_malloc(sizeof(*map_u));
      memcpy(map_u->rut_y, rut_y, u3f_root_len);
      map_u->map_y = map_v;
      map_u->len_d = (c3_d)buf_u.st_size;
      map_u->nex_u = _far_map_u;
      _far_map_u   = map_u;
      _far_map_d  += map_u->len_d;
    }

    u3m_hold_done();
  }

  return map_u;
}

/* u3f_map(): the bytes of [spa_u], mapped read-only until u3f_tidy().
*/
const c3_y*
u3f_map(const u3f_span* spa_u)
{
  _far_maps* map_u = _far_map_file(spa_u->rut_y);

  if ( !map_u || ((spa_u->off_d + spa_u->len_d) > map_u->len_d) ) {
    return 0;
  }
  return map_u->map_y + spa_u->off_d;
}

/* u3f_flat(): the bytes of [num_w] spans, contiguous, until u3f_tidy().
*/
const c3_y*
u3f_flat(const u3f_span* spa_u, c3_w num_w)
{
  _far_flat* fla_u;
  u3f_pour*  por_u;
  u3f_span   one_u;
  c3_m       mug_m;
  c3_w       i_w;

  //  in place, if the words there are the atom's: they start on one,
  //  and end on one or with the file, past which a mapping is zeros
  //
  if (  (1 == num_w)
     && (c3n == _far_zero(spa_u))
     && !(spa_u->off_d & 7) )
  {
    _far_maps* map_u = _far_map_file(spa_u->rut_y);
    c3_d       end_d = spa_u->off_d + spa_u->len_d;

    if ( !map_u || (end_d > map_u->len_d) ) {
      return 0;
    }
    if ( (end_d == map_u->len_d) || !(end_d & 7) ) {
      return map_u->map_y + spa_u->off_d;
    }
  }

  for ( fla_u = _far_fla_u; fla_u; fla_u = fla_u->nex_u ) {
    if (  (fla_u->num_w == num_w)
       && (0 == memcmp(fla_u->spa_u, spa_u, num_w * sizeof(*spa_u))) )
    {
      return u3f_map(&fla_u->one_u);
    }
  }

  if ( !(por_u = u3f_pour_open()) ) {
    return 0;
  }

  for ( i_w = 0; i_w < num_w; i_w++ ) {
    if ( c3n == u3f_pour_span(por_u, &spa_u[i_w]) ) {
      u3f_pour_drop(por_u);
      return 0;
    }
  }

  if ( c3n == u3f_pour_mint(por_u, &one_u, &mug_m) ) {
    return 0;
  }

  u3m_hold();
  fla_u = c3_malloc(sizeof(*fla_u) + (num_w * sizeof(*spa_u)));
  fla_u->one_u = one_u;
  fla_u->num_w = num_w;
  memcpy(fla_u->spa_u, spa_u, num_w * sizeof(*spa_u));
  fla_u->nex_u = _far_fla_u;
  _far_fla_u   = fla_u;
  u3m_hold_done();

  return u3f_map(&one_u);
}

static c3_o
_far_save_scan(void* ptr_v, const c3_y* byt_y, c3_d len_d)
{
  struct _u3f_work* wok_u = ptr_v;

  //  zeros stay holes
  //
  if ( _far_tail(byt_y, len_d) != len_d ) {
    if ( c3n == _far_pwrite(wok_u->fid_i, byt_y, len_d, wok_u->len_d) ) {
      return c3n;
    }
  }
  wok_u->len_d += len_d;
  return c3y;
}

/* u3f_save(): write the spans' bytes, then zeros to [len_d], as the
**   host's file [pax_c].
*/
c3_o
u3f_save(const u3f_span* spa_u,
         c3_w            num_w,
         c3_d            len_d,
         const c3_c*     pax_c)
{
  struct _u3f_work* wok_u = _far_work_new();
  size_t            len_i = strlen(pax_c) + 32;
  c3_o              ret_o = c3n;
  c3_o              clo_o = c3n;

  u3m_hold();
  wok_u->pax_c = c3_malloc(len_i);
  snprintf(wok_u->pax_c, len_i, "%s.%d.far", pax_c, (c3_i)getpid());
  c3_unlink(wok_u->pax_c);

  //  a whole file can be cloned
  //
  if (  (1 == num_w)
     && (c3n == _far_zero(spa_u))
     && (0 == spa_u->off_d) )
  {
    c3_c* src_c = _far_dir_c ? _far_path(_far_dir_c, spa_u->rut_y) : 0;

    if ( !src_c || (c3n == _far_have(_far_dir_c, spa_u->rut_y)) ) {
      c3_free(src_c);
      src_c = _far_path(_far_tmp_c, spa_u->rut_y);
    }

    {
      struct stat buf_u;

      if (  (0 == stat(src_c, &buf_u))
         && ((c3_d)buf_u.st_size == spa_u->len_d) )
      {
        clo_o = _far_clone(src_c, wok_u->pax_c);
      }
    }
    c3_free(src_c);
  }

  if ( c3y == clo_o ) {
    chmod(wok_u->pax_c, 0644);
    wok_u->fid_i = c3_open(wok_u->pax_c, O_RDWR | O_CLOEXEC);
  }
  else {
    wok_u->fid_i = c3_open(wok_u->pax_c,
                           O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
  }
  u3m_hold_done();

  if ( -1 != wok_u->fid_i ) {
    ret_o = c3y;

    if ( c3n == clo_o ) {
      ret_o = _far_span_scan(spa_u, num_w, _far_save_scan, wok_u);
    }

    if ( c3y == ret_o ) {
      u3m_hold();
      if ( 0 != ftruncate(wok_u->fid_i, (off_t)len_d) ) {
        ret_o = c3n;
      }
      u3m_hold_done();
    }
  }

  u3m_hold();
  //  windows renames no file that's open, nor onto one that's there
  //
  if ( -1 != wok_u->fid_i ) {
    close(wok_u->fid_i);
    wok_u->fid_i = -1;
  }
#ifdef U3_OS_windows
  if ( c3y == ret_o ) {
    chmod(pax_c, 0600);
    c3_unlink(pax_c);
  }
#endif
  if ( (c3y == ret_o) && (0 != c3_rename(wok_u->pax_c, pax_c)) ) {
    ret_o = c3n;
  }
  if ( c3n == ret_o ) {
    fprintf(stderr, "far: save %s: %s\r\n", pax_c, strerror(errno));
  }
  _far_work_end(wok_u, (c3y == ret_o) ? c3n : c3y);
  u3m_hold_done();

  return ret_o;
}

static c3_o
_far_mug_scan(void* ptr_v, const c3_y* byt_y, c3_d len_d)
{
  _far_murk_add(ptr_v, byt_y, len_d);
  return c3y;
}

/* u3f_mug(): the mug of the spans' bytes; 0 if they can't be read.
*/
c3_m
u3f_mug(const u3f_span* spa_u, c3_w num_w)
{
  c3_h syd_h = 0xcafebabe;
  c3_w i_w;

  for ( i_w = 0; i_w < 8; i_w++, syd_h++ ) {
    _far_murk mur_u;
    c3_m      mug_m;

    _far_murk_init(&mur_u, syd_h);

    if ( c3n == _far_span_scan(spa_u, num_w, _far_mug_scan, &mur_u) ) {
      return 0;
    }
    if ( (mug_m = _far_murk_done(&mur_u)) ) {
      return mug_m;
    }
  }
  return 0x7fff;
}

/* u3f_mug_path(): the mug of the atom that the host's file [pax_c]
**   is; 0 if it can't be read.
*/
c3_m
u3f_mug_path(const c3_c* pax_c)
{
  struct _u3f_work* wok_u = _far_work_new();
  c3_y              buf_y[4096];
  struct stat       buf_u;
  c3_i              sat_i;
  c3_m              mug_m = 0;

  u3m_hold();
  wok_u->fid_i = c3_open(pax_c, O_RDONLY | O_CLOEXEC);
  sat_i = ( -1 != wok_u->fid_i ) ? fstat(wok_u->fid_i, &buf_u) : -1;
  u3m_hold_done();

  if ( 0 == sat_i ) {
    c3_d len_d = (c3_d)buf_u.st_size;
    c3_o ret_o = c3y;

    //  an atom doesn't end in zeros
    //
    while ( len_d ) {
      c3_d now_d = c3_min(len_d, sizeof(buf_y));
      c3_d zer_d;

      if ( c3n == _far_pread(wok_u->fid_i, buf_y, now_d, len_d - now_d) ) {
        ret_o = c3n;
        break;
      }

      zer_d  = _far_tail(buf_y, now_d);
      len_d -= zer_d;

      if ( zer_d < now_d ) break;
    }

    if ( c3y == ret_o ) {
      mug_m = _far_mug_file(wok_u->fid_i, len_d, 0xcafebabe);
    }
  }

  _far_work_end(wok_u, c3n);
  return mug_m;
}

/* u3f_mug_fd(): the mug of the atom that is [pre_d] bytes at [pre_y]
**   and then [len_d] bytes at [off_d] of the open file [fid_i]; 0 if
**   they can't be read.
*/
c3_m
u3f_mug_fd(const c3_y* pre_y, c3_d pre_d, c3_i fid_i, c3_d off_d, c3_d len_d)
{
  c3_y buf_y[_far_wind];
  c3_h syd_h = 0xcafebabe;
  c3_w i_w;

  //  an atom doesn't end in zeros
  //
  while ( len_d ) {
    c3_d now_d = c3_min(len_d, (c3_d)4096);
    c3_d zer_d;

    if ( c3n == _far_pread(fid_i, buf_y, now_d, off_d + len_d - now_d) ) {
      return 0;
    }
    zer_d  = _far_tail(buf_y, now_d);
    len_d -= zer_d;

    if ( zer_d < now_d ) break;
  }
  if ( !len_d ) {
    pre_d -= _far_tail(pre_y, pre_d);
  }

  for ( i_w = 0; i_w < 8; i_w++, syd_h++ ) {
    _far_murk mur_u;
    c3_d      red_d = 0;
    c3_m      mug_m;

    _far_murk_init(&mur_u, syd_h);
    _far_murk_add(&mur_u, pre_y, pre_d);

    while ( red_d < len_d ) {
      c3_d now_d = c3_min(len_d - red_d, sizeof(buf_y));

      if ( c3n == _far_pread(fid_i, buf_y, now_d, off_d + red_d) ) {
        return 0;
      }
      _far_murk_add(&mur_u, buf_y, now_d);
      red_d += now_d;
    }

    if ( (mug_m = _far_murk_done(&mur_u)) ) {
      return mug_m;
    }
  }
  return 0x7fff;
}

/* u3f_sing(): c3y if the two are the same bytes.
*/
c3_o
u3f_sing(const u3f_span* spa_u, c3_w num_w,
         const u3f_span* spb_u, c3_w nub_w)
{
  c3_d len_d = u3f_size(spa_u, num_w);

  if ( len_d != u3f_size(spb_u, nub_w) ) {
    return c3n;
  }
  if (  (num_w == nub_w)
     && (0 == memcmp(spa_u, spb_u, num_w * sizeof(*spa_u))) )
  {
    return c3y;
  }

  {
    c3_y buf_y[_far_wind / 2];
    c3_y bub_y[_far_wind / 2];
    c3_d off_d = 0;

    while ( off_d < len_d ) {
      c3_d now_d = c3_min(len_d - off_d, sizeof(buf_y));

      if (  (c3n == u3f_read(spa_u, num_w, off_d, now_d, buf_y))
         || (c3n == u3f_read(spb_u, nub_w, off_d, now_d, bub_y))
         || (0 != memcmp(buf_y, bub_y, now_d)) )
      {
        return c3n;
      }
      off_d += now_d;
    }
  }
  return c3y;
}

/** Spans.
**/

/* u3f_cut(): [len_d] bytes at [off_d] of the spans, trailing zeros
**   off: [*cut_w] spans at [out_u]. c3n if their end couldn't be read.
*/
c3_o
u3f_cut(const u3f_span* spa_u,
        c3_w            num_w,
        c3_d            off_d,
        c3_d            len_d,
        u3f_span*       out_u,
        c3_w*           cut_w)
{
  c3_w out_w = 0;
  c3_w i_w;

  *cut_w = 0;

  for ( i_w = 0; (i_w < num_w) && len_d; i_w++ ) {
    c3_d spa_d = spa_u[i_w].len_d;

    if ( off_d >= spa_d ) {
      off_d -= spa_d;
      continue;
    }

    out_u[out_w] = spa_u[i_w];
    out_u[out_w].len_d = c3_min(len_d, spa_d - off_d);

    if ( c3n == _far_zero(&spa_u[i_w]) ) {
      out_u[out_w].off_d += off_d;
    }

    len_d -= out_u[out_w].len_d;
    off_d  = 0;
    out_w++;
  }

  //  an atom doesn't end in zeros
  //
  while ( out_w ) {
    u3f_span* las_u = &out_u[out_w - 1];

    if ( c3y == _far_zero(las_u) ) {
      out_w--;
      continue;
    }

    {
      c3_y buf_y[4096];
      c3_d now_d = c3_min(las_u->len_d, sizeof(buf_y));
      c3_d zer_d;

      if ( c3n == u3f_read(las_u, 1, las_u->len_d - now_d, now_d, buf_y) ) {
        return c3n;
      }

      zer_d = _far_tail(buf_y, now_d);
      las_u->len_d -= zer_d;

      if ( !las_u->len_d ) {
        out_w--;
      }
      else if ( zer_d < now_d ) {
        break;
      }
    }
  }

  *cut_w = out_w;
  return c3y;
}

/* u3f_cat(): the spans at [spa_u] as at most u3f_span_max.
*/
c3_w
u3f_cat(u3f_span* spa_u, c3_w num_w)
{
  c3_w out_w = 0;
  c3_w i_w;

  //  join neighbors
  //
  for ( i_w = 0; i_w < num_w; i_w++ ) {
    if ( !spa_u[i_w].len_d ) {
      continue;
    }

    if ( out_w ) {
      u3f_span* las_u = &spa_u[out_w - 1];

      if (  (0 == memcmp(las_u->rut_y, spa_u[i_w].rut_y, u3f_root_len))
         && (  (c3y == _far_zero(las_u))
            || ((las_u->off_d + las_u->len_d) == spa_u[i_w].off_d) ) )
      {
        las_u->len_d += spa_u[i_w].len_d;
        continue;
      }
    }
    spa_u[out_w++] = spa_u[i_w];
  }

  //  pour the smallest run together
  //
  if ( out_w > u3f_span_max ) {
    //  a run long enough that what replaces it, a file and the zeros
    //  it ended in, leaves no more than the most
    //
    c3_w      run_w = 2 + (out_w - u3f_span_max);
    c3_w      bes_w = 0;
    c3_d      bes_d = ~0ULL;
    u3f_pour* por_u;
    u3f_span  one_u;
    c3_m      mug_m;

    for ( i_w = 0; (i_w + run_w) <= out_w; i_w++ ) {
      c3_d len_d = u3f_size(&spa_u[i_w], run_w);

      if ( len_d < bes_d ) {
        bes_d = len_d;
        bes_w = i_w;
      }
    }

    if ( !(por_u = u3f_pour_open()) ) {
      return 0;
    }

    for ( i_w = 0; i_w < run_w; i_w++ ) {
      if ( c3n == u3f_pour_span(por_u, &spa_u[bes_w + i_w]) ) {
        u3f_pour_drop(por_u);
        return 0;
      }
    }

    //  the run's own trailing zeros are bytes of the whole: they're
    //  kept, as a span of zeros after the file
    //
    {
      c3_d zer_d = por_u->zer_d;
      c3_w new_w = 0;

      if ( c3n == u3f_pour_mint(por_u, &one_u, &mug_m) ) {
        return 0;
      }

      if ( one_u.len_d ) {
        spa_u[bes_w + new_w++] = one_u;
      }
      if ( zer_d ) {
        memset(&spa_u[bes_w + new_w], 0, sizeof(*spa_u));
        spa_u[bes_w + new_w++].len_d = zer_d;
      }

      memmove(&spa_u[bes_w + new_w],
              &spa_u[bes_w + run_w],
              (out_w - (bes_w + run_w)) * sizeof(*spa_u));
      out_w -= (run_w - new_w);
    }
  }

  return out_w;
}

/** Epochs.
**/

/* u3f_link_all(): every file of [old_c] is also in [new_c].
*/
c3_o
u3f_link_all(const c3_c* old_c, const c3_c* new_c)
{
  DIR*           dir_u = c3_opendir(old_c);
  struct dirent* ent_u;
  c3_o           ret_o = c3y;

  if ( !dir_u ) {
    return c3y;
  }

  while ( (ent_u = readdir(dir_u)) ) {
    c3_y rut_y[u3f_root_len];
    c3_w i_w;

    if ( (2 * u3f_root_len) != strlen(ent_u->d_name) ) {
      continue;
    }

    for ( i_w = 0; i_w < u3f_root_len; i_w++ ) {
      c3_h byt_h;

      if ( 1 != sscanf(ent_u->d_name + (2 * i_w), "%2x", &byt_h) ) {
        break;
      }
      rut_y[i_w] = (c3_y)byt_h;
    }

    if (  (u3f_root_len == i_w)
       && (c3n == u3f_link(rut_y, old_c, new_c)) )
    {
      ret_o = c3n;
    }
  }

  closedir(dir_u);
  return ret_o;
}

/* u3f_link(): the file [rut_y] of [old_c] is also in [new_c].
*/
c3_o
u3f_link(const c3_y* rut_y, const c3_c* old_c, const c3_c* new_c)
{
  c3_c* old_pax_c = _far_path(old_c, rut_y);
  c3_c* new_pax_c = _far_path(new_c, rut_y);
  c3_o  ret_o     = c3y;

  if ( 0 != c3_link(old_pax_c, new_pax_c) ) {
    c3_o hav_o = __( EEXIST == errno );
    c3_d old_d, new_d;

    //  one that's there, and as long, is it. one that isn't as long is
    //  what a crash left of a copy, or of the file (see
    //  _far_name_it()), and goes
    //
    if (  (c3n == hav_o)
       || (c3n == _far_size(old_pax_c, &old_d))
       || (c3n == _far_size(new_pax_c, &new_d))
       || (old_d != new_d) )
    {
      if ( c3y == hav_o ) {
        chmod(new_pax_c, 0600);
        c3_unlink(new_pax_c);
      }

      if (  (0 != c3_link(old_pax_c, new_pax_c))
         && (c3n == _far_copy(old_pax_c, new_pax_c)) )
      {
        fprintf(stderr, "far: link %s: %s\r\n", new_pax_c, strerror(errno));
        ret_o = c3n;
      }
    }
  }

  c3_free(old_pax_c);
  c3_free(new_pax_c);
  return ret_o;
}
