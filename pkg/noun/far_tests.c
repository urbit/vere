/// @file

#include "noun.h"
#include "far.h"
#include "blake3.h"

#include <dirent.h>
#include <sys/stat.h>
#ifndef U3_OS_windows
#  include <sys/resource.h>
#endif

static c3_c tmp_c[1024];              //  temporaries
static c3_c hom_c[1024];              //  kept files
static c3_c hos_c[1024];              //  the host's files
static c3_w fal_w;                    //  failures

#define _check(cond)                                              \
  do {                                                            \
    if ( !(cond) ) {                                              \
      fprintf(stderr, "far_tests: %s:%d: failed: %s\r\n",         \
                      __func__, __LINE__, #cond);                 \
      fal_w++;                                                    \
    }                                                             \
  } while (0)

/* _fill(): [len_d] bytes that depend on [syd_d], ending in a nonzero.
*/
static c3_y*
_fill(c3_d len_d, c3_d syd_d)
{
  c3_y* byt_y = c3_malloc(len_d ? len_d : 1);
  c3_d  i_d;

  for ( i_d = 0; i_d < len_d; i_d++ ) {
    syd_d = (syd_d * 6364136223846793005ULL) + 1442695040888963407ULL;
    byt_y[i_d] = (c3_y)(syd_d >> 56);
  }
  if ( len_d ) {
    byt_y[len_d - 1] |= 1;
  }
  return byt_y;
}

/* _root(): the blake3 hash of [byt_y].
*/
static void
_root(const c3_y* byt_y, c3_d len_d, c3_y* rut_y)
{
  blake3_hasher has_u;

  blake3_hasher_init(&has_u);
  blake3_hasher_update(&has_u, byt_y, len_d);
  blake3_hasher_finalize(&has_u, rut_y, u3f_root_len);
}

/* _files(): how many files are in [dir_c].
*/
static c3_w
_files(const c3_c* dir_c)
{
  DIR*           dir_u = opendir(dir_c);
  struct dirent* ent_u;
  c3_w           num_w = 0;

  if ( !dir_u ) return 0;

  while ( (ent_u = readdir(dir_u)) ) {
    if ( '.' != ent_u->d_name[0] ) num_w++;
  }
  closedir(dir_u);
  return num_w;
}

/* _fds(): how many descriptors are open.
*/
static c3_w
_fds(void)
{
  c3_w num_w = 0;
  c3_i fid_i;

  for ( fid_i = 0; fid_i < 256; fid_i++ ) {
    struct stat buf_u;

    if ( 0 == fstat(fid_i, &buf_u) ) num_w++;
  }
  return num_w;
}

/* _pour(): [byt_y] as a file, added [cut_d] bytes at a time.
*/
static c3_o
_pour(const c3_y* byt_y, c3_d len_d, c3_d cut_d, u3f_span* spa_u, c3_m* mug_m)
{
  u3f_pour* por_u = u3f_pour_open();
  c3_d      off_d = 0;

  if ( !por_u ) return c3n;

  while ( off_d < len_d ) {
    c3_d now_d = c3_min(cut_d, len_d - off_d);

    if ( c3n == u3f_pour_add(por_u, byt_y + off_d, now_d) ) {
      u3f_pour_drop(por_u);
      return c3n;
    }
    off_d += now_d;
  }
  return u3f_pour_mint(por_u, spa_u, mug_m);
}

/* _cut(): how many spans a cut is, which doesn't fail.
*/
static c3_w
_cut(const u3f_span* spa_u,
     c3_w            num_w,
     c3_d            off_d,
     c3_d            len_d,
     u3f_span*       out_u)
{
  c3_w cut_w;

  _check( c3y == u3f_cut(spa_u, num_w, off_d, len_d, out_u, &cut_w) );
  return cut_w;
}

/* _path(): the path of the file [rut_y] in [dir_c], at [pax_c].
*/
static void
_path(const c3_c* dir_c, const c3_y* rut_y, c3_c* pax_c, size_t len_i)
{
  c3_c nam_c[65];

  u3f_name(rut_y, nam_c);
  snprintf(pax_c, len_i, "%s/%s", dir_c, nam_c);
}

/* _size(): the length of the file [pax_c], or -1.
*/
static c3_ds
_size(const c3_c* pax_c)
{
  struct stat buf_u;

  return ( 0 == stat(pax_c, &buf_u) ) ? (c3_ds)buf_u.st_size : -1;
}

/* _test_pour(): a pour names its file by its bytes, whatever the pieces.
*/
static void
_test_pour(void)
{
  static const c3_d len_d[] = { 1, 3, 4, 5, 4095, 4096, 65536, 65537, 300000 };
  static const c3_d cut_d[] = { 1, 3, 4, 7, 4096, 100000, 1 << 20 };
  c3_w i_w, j_w;

  for ( i_w = 0; i_w < (sizeof(len_d) / sizeof(*len_d)); i_w++ ) {
    c3_y* byt_y = _fill(len_d[i_w], i_w);
    c3_y  rut_y[u3f_root_len];

    _root(byt_y, len_d[i_w], rut_y);

    for ( j_w = 0; j_w < (sizeof(cut_d) / sizeof(*cut_d)); j_w++ ) {
      u3f_span spa_u;
      c3_m     mug_m;

      //  a byte at a time is slow for the long ones
      //
      if ( (cut_d[j_w] < 4) && (len_d[i_w] > 70000) ) continue;

      _check( c3y == _pour(byt_y, len_d[i_w], cut_d[j_w], &spa_u, &mug_m) );
      _check( spa_u.len_d == len_d[i_w] );
      _check( 0 == spa_u.off_d );
      _check( 0 == memcmp(rut_y, spa_u.rut_y, u3f_root_len) );
      _check( mug_m == u3r_mug_bytes(byt_y, len_d[i_w]) );

      {
        c3_y* red_y = c3_malloc(len_d[i_w] + 8);

        _check( c3y == u3f_read(&spa_u, 1, 0, len_d[i_w] + 8, red_y) );
        _check( 0 == memcmp(red_y, byt_y, len_d[i_w]) );
        _check( 0 == red_y[len_d[i_w]] );
        _check( 0 == red_y[len_d[i_w] + 7] );
        c3_free(red_y);
      }
    }
    c3_free(byt_y);
  }

  u3f_tidy();
  _check( 0 == _files(tmp_c) );
}

/* _test_zero(): zeros at the end aren't the atom's; zeros inside are.
*/
static void
_test_zero(void)
{
  c3_d  len_d = 200000;
  c3_y* byt_y = _fill(len_d, 7);
  c3_y  rut_y[u3f_root_len];
  c3_d  i_d;

  //  zeros across every boundary a piece may fall on
  //
  memset(byt_y + 1000, 0, 70000);
  memset(byt_y + 150000, 0, 50000);
  _root(byt_y, 150000, rut_y);

  for ( i_d = 1; i_d < 100000; i_d = (i_d * 7) + 3 ) {
    u3f_span spa_u;
    c3_m     mug_m;

    _check( c3y == _pour(byt_y, len_d, i_d, &spa_u, &mug_m) );
    _check( 150000 == spa_u.len_d );
    _check( 0 == memcmp(rut_y, spa_u.rut_y, u3f_root_len) );
    _check( mug_m == u3r_mug_bytes(byt_y, 150000) );
  }

  //  nothing but zeros: no file
  //
  {
    u3f_span spa_u;
    c3_m     mug_m;

    memset(byt_y, 0, len_d);
    _check( c3y == _pour(byt_y, len_d, 4096, &spa_u, &mug_m) );
    _check( 0 == spa_u.len_d );
  }

  //  the file on disk is the atom's bytes and no more
  //
  {
    u3f_span    spa_u;
    c3_m        mug_m;
    c3_c        nam_c[65];
    c3_c        pax_c[2048];
    struct stat buf_u;

    byt_y[10] = 1;
    _check( c3y == _pour(byt_y, len_d, 4096, &spa_u, &mug_m) );
    u3f_name(spa_u.rut_y, nam_c);
    snprintf(pax_c, sizeof(pax_c), "%s/%s", tmp_c, nam_c);
    _check( 0 == stat(pax_c, &buf_u) );
    _check( 11 == buf_u.st_size );
  }

  c3_free(byt_y);
  u3f_tidy();
  _check( 0 == _files(tmp_c) );
}

/* _test_slab(): a slab and a pour of the same bytes are one file.
*/
static void
_test_slab(void)
{
  c3_d     len_d = 500000;
  c3_y*    byt_y = _fill(len_d, 11);
  u3f_slab sab_u;
  u3f_span spa_u, spb_u;
  c3_m     mug_m, mub_m;

  _check( c3y == _pour(byt_y, len_d, 4096, &spa_u, &mug_m) );

  _check( c3y == u3f_slab_open(&sab_u, 1000) );
  _check( 1000 == sab_u.len_d );
  _check( 0 == sab_u.buf_y[0] );
  _check( 0 == sab_u.buf_y[999] );
  memcpy(sab_u.buf_y, byt_y, 1000);

  //  grown, with room to spare
  //
  _check( c3y == u3f_slab_grow(&sab_u, len_d + 100000) );
  _check( 0 == memcmp(sab_u.buf_y, byt_y, 1000) );
  _check( 0 == sab_u.buf_y[len_d + 99999] );
  memcpy(sab_u.buf_y + 1000, byt_y + 1000, len_d - 1000);

  _check( c3y == u3f_slab_mint(&sab_u, &spb_u, &mub_m) );
  _check( 0 == sab_u.buf_y );
  _check( spb_u.len_d == len_d );
  _check( mug_m == mub_m );
  _check( 0 == memcmp(&spa_u, &spb_u, sizeof(spa_u)) );
  _check( 1 == _files(tmp_c) );

  //  dropped: nothing left
  //
  _check( c3y == u3f_slab_open(&sab_u, 1 << 20) );
  sab_u.buf_y[5] = 5;
  u3f_slab_drop(&sab_u);
  _check( 1 == _files(tmp_c) );

  c3_free(byt_y);
  u3f_tidy();
  _check( 0 == _files(tmp_c) );
}

/* _test_keep(): what's kept outlasts tidy; what isn't doesn't.
*/
static void
_test_keep(void)
{
  c3_y*    byt_y = _fill(100000, 13);
  u3f_span spa_u, spb_u, spc_u;
  c3_m     mug_m;
  c3_y     red_y[16];

  _check( c3y == _pour(byt_y, 100000, 4096, &spa_u, &mug_m) );
  _check( c3y == _pour(byt_y,  50001, 4096, &spb_u, &mug_m) );
  _check( 2 == _files(tmp_c) );

  _check( c3y == u3f_keep(spa_u.rut_y) );
  _check( 1 == _files(tmp_c) );
  _check( 1 == _files(hom_c) );
  _check( c3y == u3f_sync() );
  _check( c3y == u3f_sync() );

  u3f_tidy();
  _check( 0 == _files(tmp_c) );
  _check( 1 == _files(hom_c) );

  _check( c3y == u3f_read(&spa_u, 1, 99990, 16, red_y) );
  _check( 0 == memcmp(red_y, byt_y + 99990, 10) );
  _check( c3n == u3f_read(&spb_u, 1, 0, 16, red_y) );

  //  made again: the file at home is the file
  //
  _check( c3y == _pour(byt_y, 100000, 999, &spc_u, &mug_m) );
  _check( 0 == memcmp(&spa_u, &spc_u, sizeof(spa_u)) );
  _check( 0 == _files(tmp_c) );
  _check( c3y == u3f_keep(spc_u.rut_y) );
  _check( 1 == _files(hom_c) );

  c3_free(byt_y);
  u3f_tidy();
}

/* _test_span(): cut and cat are the bytes they say.
*/
static void
_test_span(void)
{
  c3_d     len_d = 300000;
  c3_y*    byt_y = _fill(len_d, 17);
  c3_y*    red_y = c3_malloc(2 * len_d);
  c3_y*    exp_y = c3_calloc(2 * len_d);
  u3f_span spa_u;
  c3_m     mug_m;

  memset(byt_y + 100000, 0, 50000);
  _check( c3y == _pour(byt_y, len_d, 4096, &spa_u, &mug_m) );

  //  a cut in the middle
  //
  {
    u3f_span out_u[4];
    c3_w     num_w;

    _check( c3y == u3f_cut(&spa_u, 1, 5000, 20000, out_u, &num_w) );
    _check( 1 == num_w );
    _check( 5000 == out_u[0].off_d );
    _check( u3f_size(out_u, num_w) <= 20000 );
    _check( c3y == u3f_read(out_u, num_w, 0, 20000, red_y) );
    _check( 0 == memcmp(red_y, byt_y + 5000, 20000) );
    _check( u3f_mug(out_u, num_w)
            == u3r_mug_bytes(byt_y + 5000, u3f_size(out_u, num_w)) );
  }

  //  a cut that ends in the zeros: they're trimmed
  //
  {
    u3f_span out_u[4];
    c3_w     num_w;

    _check( c3y == u3f_cut(&spa_u, 1, 90000, 40000, out_u, &num_w) );
    _check( 1 == num_w );
    _check( u3f_size(out_u, num_w) <= 10000 );
    _check( u3f_size(out_u, num_w) > 9000 );
    _check( 0 != byt_y[90000 + u3f_size(out_u, num_w) - 1] );
  }

  //  a cut of nothing but zeros
  //
  {
    u3f_span out_u[4];
    c3_w     num_w = 1;

    _check( c3y == u3f_cut(&spa_u, 1, 100000, 50000, out_u, &num_w) );
    _check( 0 == num_w );
    num_w = 1;
    _check( c3y == u3f_cut(&spa_u, 1, len_d, 10, out_u, &num_w) );
    _check( 0 == num_w );
  }

  //  a cat: a piece, zeros, a piece
  //
  {
    u3f_span cat_u[8];
    c3_w     num_w = 0;
    const c3_y* fla_y;

    num_w += _cut(&spa_u, 1, 0, 1000, &cat_u[num_w]);
    memset(&cat_u[num_w], 0, sizeof(u3f_span));
    cat_u[num_w++].len_d = 1000 - cat_u[0].len_d + 7777;
    num_w += _cut(&spa_u, 1, 200000, 100000, &cat_u[num_w]);
    num_w  = u3f_cat(cat_u, num_w);

    _check( 3 == num_w );
    _check( (1000 + 7777 + 100000) == u3f_size(cat_u, num_w) );

    memcpy(exp_y, byt_y, 1000);
    memcpy(exp_y + 1000 + 7777, byt_y + 200000, 100000);

    _check( c3y == u3f_read(cat_u, num_w, 0, 110000, red_y) );
    _check( 0 == memcmp(red_y, exp_y, 110000) );
    _check( c3y == u3f_read(cat_u, num_w, 900, 9000, red_y) );
    _check( 0 == memcmp(red_y, exp_y + 900, 9000) );
    _check( u3f_mug(cat_u, num_w) == u3r_mug_bytes(exp_y, 108777) );

    //  flat: the same bytes, contiguous
    //
    fla_y = u3f_flat(cat_u, num_w);
    _check( 0 != fla_y );
    _check( fla_y && (0 == memcmp(fla_y, exp_y, 108777)) );

    //  the same bytes by other spans are the same atom
    //
    {
      u3f_span one_u;

      _check( c3y == _pour(exp_y, 108777, 5000, &one_u, &mug_m) );
      _check( c3y == u3f_sing(cat_u, num_w, &one_u, 1) );
      _check( c3y == u3f_sing(&one_u, 1, &one_u, 1) );
      _check( c3n == u3f_sing(&spa_u, 1, &one_u, 1) );

      exp_y[5] ^= 1;
      _check( c3y == _pour(exp_y, 108777, 5000, &one_u, &mug_m) );
      _check( c3n == u3f_sing(cat_u, num_w, &one_u, 1) );
    }
  }

  //  neighbors join
  //
  {
    u3f_span cat_u[4];
    c3_w     num_w = 0;

    num_w += _cut(&spa_u, 1, 0, 5000, &cat_u[num_w]);
    num_w += _cut(&spa_u, 1, 5000, 5000, &cat_u[num_w]);
    _check( 2 == num_w );
    _check( 1 == u3f_cat(cat_u, num_w) );
    _check( 10000 == cat_u[0].len_d );
  }

  //  too many spans: the small ones are poured together
  //
  {
    u3f_span cat_u[u3f_span_max + 16];
    c3_w     num_w = 0;
    c3_d     off_d = 0;
    c3_d     tot_d;
    c3_w     i_w;

    memset(exp_y, 0, 2 * len_d);

    for ( i_w = 0; i_w < (u3f_span_max + 16); i_w++ ) {
      c3_d src_d = (i_w * 6007) % 90000;
      c3_d pec_d = (i_w < 3) ? 80000 : 50 + i_w;
      c3_w got_w = _cut(&spa_u, 1, src_d, pec_d, &cat_u[num_w]);

      _check( 1 == got_w );
      memcpy(exp_y + off_d, byt_y + src_d, cat_u[num_w].len_d);
      off_d += cat_u[num_w].len_d;
      num_w += got_w;
    }
    tot_d = off_d;

    num_w = u3f_cat(cat_u, num_w);
    _check( num_w && (num_w <= u3f_span_max) );
    _check( tot_d == u3f_size(cat_u, num_w) );
    _check( c3y == u3f_read(cat_u, num_w, 0, tot_d, red_y) );
    _check( 0 == memcmp(red_y, exp_y, tot_d) );

    //  the large pieces weren't copied
    //
    _check( 0 == memcmp(cat_u[0].rut_y, spa_u.rut_y, u3f_root_len) );
  }

  c3_free(byt_y);
  c3_free(red_y);
  c3_free(exp_y);
  u3f_tidy();
  _check( 0 == _files(tmp_c) );
}

/* _test_host(): files of the host's, in and out.
*/
static void
_test_host(void)
{
  c3_d     len_d = 400000;
  c3_y*    byt_y = _fill(len_d, 19);
  c3_y*    red_y = c3_malloc(len_d + 4096);
  c3_c     pax_c[2048];
  c3_c     out_c[2048];
  u3f_span spa_u, spb_u;
  c3_m     mug_m, mub_m;
  FILE*    fil_u;

  //  a file that ends in zeros
  //
  memset(byt_y + len_d - 1000, 0, 1000);
  snprintf(pax_c, sizeof(pax_c), "%s/in.bin", hos_c);
  snprintf(out_c, sizeof(out_c), "%s/out.bin", hos_c);

  fil_u = fopen(pax_c, "wb");
  _check( fil_u && (len_d == fwrite(byt_y, 1, len_d, fil_u)) );
  if ( fil_u ) fclose(fil_u);

  _check( c3y == u3f_file(pax_c, &spa_u, &mug_m) );
  _check( c3y == _pour(byt_y, len_d, 4096, &spb_u, &mub_m) );
  _check( 0 == memcmp(&spa_u, &spb_u, sizeof(spa_u)) );
  _check( mug_m == mub_m );
  _check( spa_u.len_d < (len_d - 1000 + 1) );
  _check( 1 == _files(tmp_c) );

  //  out again, to the length the host had
  //
  _check( c3y == u3f_save(&spa_u, 1, len_d, out_c) );
  {
    struct stat buf_u;

    _check( 0 == stat(out_c, &buf_u) );
    _check( len_d == (c3_d)buf_u.st_size );

    fil_u = fopen(out_c, "rb");
    _check( fil_u && (len_d == fread(red_y, 1, len_d, fil_u)) );
    if ( fil_u ) fclose(fil_u);
    _check( 0 == memcmp(red_y, byt_y, len_d) );
  }

  //  a slice, over a file that's there
  //
  {
    u3f_span out_u[2];
    c3_w     num_w = _cut(&spa_u, 1, 1234, 50000, out_u);

    _check( c3y == u3f_save(out_u, num_w, 50000, out_c) );
    fil_u = fopen(out_c, "rb");
    _check( fil_u && (50000 == fread(red_y, 1, len_d, fil_u)) );
    if ( fil_u ) fclose(fil_u);
    _check( 0 == memcmp(red_y, byt_y + 1234, 50000) );
  }

  //  a file that isn't there
  //
  snprintf(pax_c, sizeof(pax_c), "%s/none.bin", hos_c);
  _check( c3n == u3f_file(pax_c, &spb_u, &mub_m) );

  c3_free(byt_y);
  c3_free(red_y);
  u3f_tidy();
  _check( 0 == _files(tmp_c) );
}

/* _test_link(): a file linked into another folder is still one file.
*/
static void
_test_link(void)
{
  c3_y*    byt_y = _fill(70000, 23);
  c3_c     new_c[2048];
  u3f_span spa_u;
  c3_m     mug_m;

  snprintf(new_c, sizeof(new_c), "%s/next", hos_c);
  c3_mkdir(new_c, 0700);

  _check( c3y == _pour(byt_y, 70000, 4096, &spa_u, &mug_m) );
  _check( c3y == u3f_keep(spa_u.rut_y) );
  _check( c3y == u3f_link(spa_u.rut_y, hom_c, new_c) );
  _check( c3y == u3f_link(spa_u.rut_y, hom_c, new_c) );
  _check( 1 == _files(new_c) );

#ifndef U3_OS_windows
  {
    c3_c        nam_c[65];
    c3_c        pax_c[4096];
    struct stat buf_u;

    u3f_name(spa_u.rut_y, nam_c);
    snprintf(pax_c, sizeof(pax_c), "%s/%s", new_c, nam_c);
    _check( 0 == stat(pax_c, &buf_u) );
    _check( 2 == buf_u.st_nlink );
    _check( 70000 == buf_u.st_size );
  }
#endif

  u3f_wipe(new_c);
  {
    struct stat buf_u;

    _check( 0 != stat(new_c, &buf_u) );
  }

  //  the file is still at home
  //
  {
    c3_y red_y[8];

    _check( c3y == u3f_read(&spa_u, 1, 0, 8, red_y) );
    _check( 0 == memcmp(red_y, byt_y, 8) );
  }

  c3_free(byt_y);
  u3f_tidy();
}

/* _test_back(): what's under way past a mark ends with it, and nothing
**   stays open.
*/
static void
_test_back(void)
{
  c3_w      fid_w = _fds();
  c3_w      fil_w = _files(tmp_c);
  c3_d      her_d = u3f_here();
  u3f_pour* por_u = u3f_pour_open();
  u3f_pour* pob_u;
  u3f_slab  sab_u;
  c3_y      byt_y[100] = { 1, 2, 3 };

  _check( 0 != por_u );
  _check( c3y == u3f_pour_add(por_u, byt_y, sizeof(byt_y)) );

  {
    c3_d  mid_d = u3f_here();

    pob_u = u3f_pour_open();
    _check( 0 != pob_u );
    _check( c3y == u3f_slab_open(&sab_u, 1 << 20) );
    sab_u.buf_y[0] = 9;
    _check( (fil_w + 3) == _files(tmp_c) );

    u3f_back(mid_d);
    _check( (fil_w + 1) == _files(tmp_c) );
    _check( (fid_w + 1) == _fds() );
  }

  //  the pour from before the mark is whole
  //
  _check( c3y == u3f_pour_add(por_u, byt_y, sizeof(byt_y)) );

  u3f_back(her_d);
  _check( fil_w == _files(tmp_c) );
  _check( fid_w == _fds() );

  //  maps hold no descriptor
  //
  {
    c3_y*    big_y = _fill(100000, 29);
    u3f_span spa_u;
    c3_m     mug_m;

    _check( c3y == _pour(big_y, 100000, 4096, &spa_u, &mug_m) );
    _check( fid_w == _fds() );
    {
      const c3_y* map_y = u3f_map(&spa_u);

      _check( map_y && (0 == memcmp(map_y, big_y, 100000)) );
      _check( map_y == u3f_map(&spa_u) );
    }
    _check( fid_w == _fds() );
    c3_free(big_y);
  }

  u3f_tidy();
  _check( fil_w == _files(tmp_c) );
}

/* _test_full(): with no descriptors to be had, everything says so and
**   leaves nothing behind.
*/
static void
_test_full(void)
{
#ifndef U3_OS_windows
  struct rlimit old_u, new_u;
  c3_y*         byt_y = _fill(100000, 31);
  c3_w          fid_w = _fds();
  u3f_span      spa_u, spb_u;
  u3f_slab      sab_u;
  c3_m          mug_m;
  c3_y          red_y[8];
  c3_i          gap_i[256];
  c3_w          gap_w = 0;

  _check( c3y == _pour(byt_y, 100000, 4096, &spa_u, &mug_m) );

  //  the limit is one past the highest descriptor open: any free one
  //  below it is taken first, or the next open would get it
  //
  {
    c3_i top_i = -1, fid_i;

    for ( fid_i = 0; fid_i < 256; fid_i++ ) {
      struct stat buf_u;

      if ( 0 == fstat(fid_i, &buf_u) ) top_i = fid_i;
    }

    while ( 1 ) {
      fid_i = open("/dev/null", O_RDONLY);
      _check( -1 != fid_i );

      if ( (-1 == fid_i) || (fid_i > top_i) ) {
        if ( -1 != fid_i ) close(fid_i);
        break;
      }
      gap_i[gap_w++] = fid_i;
    }

    fid_w = _fds();
    _check( 0 == getrlimit(RLIMIT_NOFILE, &old_u) );
    new_u = old_u;
    new_u.rlim_cur = (rlim_t)(top_i + 1);
    _check( 0 == setrlimit(RLIMIT_NOFILE, &new_u) );
  }

  fprintf(stderr, "far_tests: expect errors: no descriptors\r\n");

  _check( 0 == u3f_pour_open() );
  _check( c3n == u3f_slab_open(&sab_u, 1000) );
  _check( c3n == u3f_read(&spa_u, 1, 0, 8, red_y) );
  _check( 0 == u3f_map(&spa_u) );
  _check( 0 == u3f_mug(&spa_u, 1) );
  _check( c3n == _pour(byt_y, 100000, 4096, &spb_u, &mug_m) );

  _check( 0 == setrlimit(RLIMIT_NOFILE, &old_u) );

  _check( fid_w == _fds() );

  while ( gap_w ) {
    close(gap_i[--gap_w]);
  }

  _check( c3y == u3f_read(&spa_u, 1, 0, 8, red_y) );
  _check( 0 == memcmp(red_y, byt_y, 8) );
  _check( mug_m == u3f_mug(&spa_u, 1) );

  c3_free(byt_y);
  u3f_tidy();
  _check( 0 == _files(tmp_c) );
#endif
}

/* _test_torn(): a kept file that isn't whole, as a crash before its
**   sync leaves it: it's never read as zeros, and it's replaced when
**   its bytes are made again.
*/
static void
_test_torn(void)
{
  c3_y*    byt_y = _fill(90000, 37);
  c3_c     pax_c[4096];
  u3f_span spa_u, spb_u, out_u[2];
  c3_m     mug_m;
  c3_w     num_w;
  c3_y     red_y[16];

  _check( c3y == _pour(byt_y, 90000, 4096, &spa_u, &mug_m) );
  _check( c3y == u3f_keep(spa_u.rut_y) );
  _check( c3y == u3f_sync() );
  u3f_tidy();

  _path(hom_c, spa_u.rut_y, pax_c, sizeof(pax_c));
  _check( 90000 == _size(pax_c) );
  chmod(pax_c, 0600);
  _check( 0 == truncate(pax_c, 40000) );

  fprintf(stderr, "far_tests: expect errors: a file that ends early\r\n");

  //  what's there is read; what isn't is no bytes at all
  //
  _check( c3y == u3f_read(&spa_u, 1, 100, 16, red_y) );
  _check( 0 == memcmp(red_y, byt_y + 100, 16) );
  _check( c3n == u3f_read(&spa_u, 1, 39990, 16, red_y) );
  _check( c3n == u3f_read(&spa_u, 1, 80000, 16, red_y) );
  _check( c3n == u3f_have(&spa_u) );
  _check( 0 == u3f_mug(&spa_u, 1) );
  _check( 0 == u3f_map(&spa_u) );
  _check( c3n == u3f_cut(&spa_u, 1, 0, 90000, out_u, &num_w) );
  _check( 0 == num_w );

  //  made again, it's whole, at home, and owed a sync
  //
  _check( c3y == _pour(byt_y, 90000, 777, &spb_u, &mug_m) );
  _check( 0 == memcmp(&spa_u, &spb_u, sizeof(spa_u)) );
  _check( 90000 == _size(pax_c) );
  _check( 0 == _files(tmp_c) );
  _check( c3y == u3f_keep(spb_u.rut_y) );
  _check( c3y == u3f_sync() );
  _check( c3y == u3f_read(&spa_u, 1, 89990, 10, red_y) );
  _check( 0 == memcmp(red_y, byt_y + 89990, 10) );
  _check( mug_m == u3f_mug(&spa_u, 1) );

  //  likewise in an epoch's folder: a link to one that's whole takes
  //  the place of one that isn't
  //
  {
    c3_c new_c[2048];
    c3_c nex_c[4096];
    c3_i fid_i;

    snprintf(new_c, sizeof(new_c), "%s/torn", hos_c);
    c3_mkdir(new_c, 0700);
    _path(new_c, spa_u.rut_y, nex_c, sizeof(nex_c));

    fid_i = open(nex_c, O_WRONLY | O_CREAT, 0400);
    _check( -1 != fid_i );
    _check( 5 == write(fid_i, "short", 5) );
    close(fid_i);

    _check( c3y == u3f_link(spa_u.rut_y, hom_c, new_c) );
    _check( 90000 == _size(nex_c) );
    _check( 1 == _files(new_c) );
    u3f_wipe(new_c);
  }

  c3_free(byt_y);
  u3f_tidy();
}

/* _test_owed(): a sync that fails leaves what it was to sync owed.
*/
static void
_test_owed(void)
{
  c3_y*    byt_y = _fill(60000, 41);
  c3_c     pax_c[4096];
  u3f_span spa_u, spb_u;
  c3_m     mug_m;

  _check( c3y == _pour(byt_y, 60000, 4096, &spa_u, &mug_m) );
  _check( c3y == u3f_keep(spa_u.rut_y) );

  _path(hom_c, spa_u.rut_y, pax_c, sizeof(pax_c));
  chmod(pax_c, 0600);
  _check( 0 == unlink(pax_c) );

  fprintf(stderr, "far_tests: expect errors: a file to sync is gone\r\n");
  _check( c3n == u3f_sync() );
  _check( c3n == u3f_sync() );

  //  there again, it's synced, and nothing is owed
  //
  _check( c3y == _pour(byt_y, 60000, 4096, &spb_u, &mug_m) );
  _check( c3y == u3f_keep(spb_u.rut_y) );
  _check( c3y == u3f_sync() );
  _check( 0 == u3f_sync_plan() );

  c3_free(byt_y);
  u3f_tidy();
}

#ifndef U3_OS_windows
static c3_y*  gar_y;                  //  a guarded page
static size_t gar_i;

static void
_guard_fault(c3_i sig_i)
{
  (void)sig_i;
  mprotect(gar_y, gar_i, PROT_READ | PROT_WRITE);
}
#endif

/* _test_guard(): a read into pages that can't be written until a
**   handler has seen to them, as the loom's are.
*/
static void
_test_guard(void)
{
#ifndef U3_OS_windows
  c3_y*            byt_y = _fill(100000, 47);
  struct sigaction new_u, seg_u, bus_u;
  u3f_span         spa_u;
  c3_m             mug_m;

  gar_i = 1 << 17;
  gar_y = mmap(0, gar_i, PROT_READ, MAP_ANON | MAP_PRIVATE, -1, 0);
  _check( MAP_FAILED != (void*)gar_y );

  memset(&new_u, 0, sizeof(new_u));
  new_u.sa_handler = _guard_fault;
  sigaction(SIGSEGV, &new_u, &seg_u);
  sigaction(SIGBUS, &new_u, &bus_u);

  _check( c3y == _pour(byt_y, 100000, 4096, &spa_u, &mug_m) );
  _check( c3y == u3f_read(&spa_u, 1, 0, 100000, gar_y) );
  _check( 0 == memcmp(gar_y, byt_y, 100000) );

  sigaction(SIGSEGV, &seg_u, 0);
  sigaction(SIGBUS, &bus_u, 0);
  munmap(gar_y, gar_i);
  c3_free(byt_y);
  u3f_tidy();
#endif
}

/* _test_take(): a file that's taken is the store's, or is where it was.
*/
static void
_test_take(void)
{
  c3_y*    byt_y = _fill(80000, 53);
  c3_c     pax_c[2048];
  u3f_span spa_u;
  c3_m     mug_m;
  c3_y     red_y[16];
  FILE*    fil_u;

  snprintf(pax_c, sizeof(pax_c), "%s/take.bin", hos_c);

  //  taken
  //
  fil_u = fopen(pax_c, "wb");
  _check( fil_u && (80000 == fwrite(byt_y, 1, 80000, fil_u)) );
  if ( fil_u ) fclose(fil_u);

  _check( c3y == u3f_take(pax_c, &spa_u, &mug_m) );
  _check( -1 == _size(pax_c) );
  _check( 80000 == spa_u.len_d );
  _check( mug_m == u3r_mug_bytes(byt_y, 80000) );
  _check( c3y == u3f_read(&spa_u, 1, 79990, 10, red_y) );
  _check( 0 == memcmp(red_y, byt_y + 79990, 10) );

  //  taken again, when the store has its bytes: it's gone all the same
  //
  fil_u = fopen(pax_c, "wb");
  _check( fil_u && (80000 == fwrite(byt_y, 1, 80000, fil_u)) );
  if ( fil_u ) fclose(fil_u);

  _check( c3y == u3f_take(pax_c, &spa_u, &mug_m) );
  _check( -1 == _size(pax_c) );
  _check( 1 == _files(tmp_c) );

  //  one of nothing but zeros is no file, and is gone too
  //
  memset(red_y, 0, sizeof(red_y));
  fil_u = fopen(pax_c, "wb");
  _check( fil_u && (16 == fwrite(red_y, 1, 16, fil_u)) );
  if ( fil_u ) fclose(fil_u);

  {
    u3f_span spb_u;

    _check( c3y == u3f_take(pax_c, &spb_u, &mug_m) );
    _check( 0 == spb_u.len_d );
    _check( -1 == _size(pax_c) );
    _check( 1 == _files(tmp_c) );
  }

#ifndef U3_OS_windows
  //  with no descriptor to open it by, it can't be taken: it's where
  //  it was, and whole
  //
  {
    struct rlimit old_u, new_u;
    c3_i          gap_i[256];
    c3_w          gap_w = 0;
    c3_i          top_i = -1, fid_i;
    u3f_span      spb_u;

    byt_y[5] ^= 0xff;
    fil_u = fopen(pax_c, "wb");
    _check( fil_u && (80000 == fwrite(byt_y, 1, 80000, fil_u)) );
    if ( fil_u ) fclose(fil_u);

    for ( fid_i = 0; fid_i < 256; fid_i++ ) {
      struct stat buf_u;

      if ( 0 == fstat(fid_i, &buf_u) ) top_i = fid_i;
    }

    while ( 1 ) {
      fid_i = open("/dev/null", O_RDONLY);

      if ( (-1 == fid_i) || (fid_i > top_i) ) {
        if ( -1 != fid_i ) close(fid_i);
        break;
      }
      gap_i[gap_w++] = fid_i;
    }

    _check( 0 == getrlimit(RLIMIT_NOFILE, &old_u) );
    new_u = old_u;
    new_u.rlim_cur = (rlim_t)(top_i + 1);
    _check( 0 == setrlimit(RLIMIT_NOFILE, &new_u) );

    fprintf(stderr, "far_tests: expect an error: no descriptors\r\n");
    _check( c3n == u3f_take(pax_c, &spb_u, &mug_m) );

    _check( 0 == setrlimit(RLIMIT_NOFILE, &old_u) );

    while ( gap_w ) {
      close(gap_i[--gap_w]);
    }

    _check( 80000 == _size(pax_c) );
    _check( 1 == _files(tmp_c) );

    fil_u = fopen(pax_c, "rb");
    _check( fil_u && (16 == fread(red_y, 1, 16, fil_u)) );
    if ( fil_u ) fclose(fil_u);
    _check( 0 == memcmp(red_y, byt_y, 16) );

    unlink(pax_c);
  }
#endif

  c3_free(byt_y);
  u3f_tidy();
  _check( 0 == _files(tmp_c) );
}

/* main(): run all test cases.
*/
int
main(int argc, char* argv[])
{
  const c3_c* top_c = getenv("TMPDIR");
  c3_c        dir_c[512];

#ifdef U3_OS_windows
  if ( !top_c ) top_c = getenv("TEMP");

  snprintf(dir_c, sizeof(dir_c), "%s/far-test-%d",
           top_c ? top_c : ".", (c3_i)getpid());

  if ( 0 != c3_mkdir(dir_c, 0700) ) {
    fprintf(stderr, "far_tests: mkdir: %s\r\n", strerror(errno));
    return 1;
  }
#else
  snprintf(dir_c, sizeof(dir_c), "%s/far-test-XXXXXX", top_c ? top_c : "/tmp");

  if ( !mkdtemp(dir_c) ) {
    fprintf(stderr, "far_tests: mkdtemp: %s\r\n", strerror(errno));
    return 1;
  }
#endif

  snprintf(tmp_c, sizeof(tmp_c), "%s/tmp", dir_c);
  snprintf(hom_c, sizeof(hom_c), "%s/log/0i0/far", dir_c);
  snprintf(hos_c, sizeof(hos_c), "%s/host", dir_c);
  c3_mkdir(hos_c, 0700);

  u3f_init(tmp_c, c3y);
  u3f_home(hom_c);
  u3f_Min_d = u3f_min_default;

  fprintf(stderr, "far_tests: %s\r\n", "pour");
  _test_pour();
  fprintf(stderr, "far_tests: %s\r\n", "zero");
  _test_zero();
  fprintf(stderr, "far_tests: %s\r\n", "slab");
  _test_slab();
  fprintf(stderr, "far_tests: %s\r\n", "keep");
  _test_keep();
  fprintf(stderr, "far_tests: %s\r\n", "span");
  _test_span();
  fprintf(stderr, "far_tests: %s\r\n", "host");
  _test_host();
  fprintf(stderr, "far_tests: %s\r\n", "link");
  _test_link();
  fprintf(stderr, "far_tests: %s\r\n", "back");
  _test_back();
  fprintf(stderr, "far_tests: %s\r\n", "full");
  _test_full();
  fprintf(stderr, "far_tests: %s\r\n", "torn");
  _test_torn();
  fprintf(stderr, "far_tests: %s\r\n", "owed");
  _test_owed();
  fprintf(stderr, "far_tests: %s\r\n", "guard");
  _test_guard();
  fprintf(stderr, "far_tests: %s\r\n", "take");
  _test_take();

  //  clean up
  //
  {
    c3_c pax_c[2048];

    u3f_wipe(tmp_c);
    u3f_wipe(hom_c);
    snprintf(pax_c, sizeof(pax_c), "%s/in.bin", hos_c);
    unlink(pax_c);
    snprintf(pax_c, sizeof(pax_c), "%s/out.bin", hos_c);
    unlink(pax_c);
    rmdir(hos_c);
    snprintf(pax_c, sizeof(pax_c), "%s/log/0i0", dir_c);
    rmdir(pax_c);
    snprintf(pax_c, sizeof(pax_c), "%s/log", dir_c);
    rmdir(pax_c);
    rmdir(dir_c);
  }

  if ( fal_w ) {
    fprintf(stderr, "far_tests: %" PRIc3_w " failed\r\n", fal_w);
    return 1;
  }

  fprintf(stderr, "far_tests: ok\r\n");
  return 0;
}
