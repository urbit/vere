/// @file

#include "noun.h"
#include "jets/q.h"
#include "jets/w.h"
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
    c3_w     num_w = u3f_cut(&spa_u, 1, 5000, 20000, out_u);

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
    c3_w     num_w = u3f_cut(&spa_u, 1, 90000, 40000, out_u);

    _check( 1 == num_w );
    _check( u3f_size(out_u, num_w) <= 10000 );
    _check( u3f_size(out_u, num_w) > 9000 );
    _check( 0 != byt_y[90000 + u3f_size(out_u, num_w) - 1] );
  }

  //  a cut of nothing but zeros
  //
  {
    u3f_span out_u[4];

    _check( 0 == u3f_cut(&spa_u, 1, 100000, 50000, out_u) );
    _check( 0 == u3f_cut(&spa_u, 1, len_d, 10, out_u) );
  }

  //  a cat: a piece, zeros, a piece
  //
  {
    u3f_span cat_u[8];
    c3_w     num_w = 0;
    const c3_y* fla_y;

    num_w += u3f_cut(&spa_u, 1, 0, 1000, &cat_u[num_w]);
    memset(&cat_u[num_w], 0, sizeof(u3f_span));
    cat_u[num_w++].len_d = 1000 - cat_u[0].len_d + 7777;
    num_w += u3f_cut(&spa_u, 1, 200000, 100000, &cat_u[num_w]);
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

    num_w += u3f_cut(&spa_u, 1, 0, 5000, &cat_u[num_w]);
    num_w += u3f_cut(&spa_u, 1, 5000, 5000, &cat_u[num_w]);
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
      c3_w got_w = u3f_cut(&spa_u, 1, src_d, pec_d, &cat_u[num_w]);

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
    c3_w     num_w = u3f_cut(&spa_u, 1, 1234, 50000, out_u);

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

static void
_tally(const c3_y* rut_y, c3_d num_d, void* ptr_v)
{
  *(c3_d*)ptr_v += num_d;
}

/* _named(): how many times the home road names a file.
*/
static c3_d
_named(void)
{
  c3_d num_d = 0;

  u3a_far_each(_tally, &num_d);
  return num_d;
}

/* _far(): c3y if [a] is a far atom.
*/
static c3_o
_far(u3_noun a)
{
  return __(  (c3y == u3a_is_pug(a))
           && u3a_atom_far((u3a_atom*)u3a_to_ptr(a)) );
}

/* _jet(): the product of a jet, as of a core with the sample [sam].
*/
static u3_noun
_jet(u3_noun (*fun_f)(u3_noun), u3_noun sam)
{
  u3_noun cor = u3nt(0, sam, 0);
  u3_noun pro = fun_f(cor);

  u3z(cor);
  return pro;
}

/* _test_atom(): a far atom is the atom of its bytes.
*/
static void
_test_atom(void)
{
  c3_d    len_d = 100000;
  c3_y*   byt_y = _fill(len_d, 37);
  c3_y*   red_y = c3_malloc(len_d);
  c3_w    hom_w = _files(hom_c);
  u3_atom a, b;

  u3f_Min_d = 4096;

  a = u3i_bytes(len_d, byt_y);
  _check( c3y == _far(a) );
  _check( 1 == _named() );
  _check( (hom_w + 1) == _files(hom_c) );
  _check( 0 == _files(tmp_c) );

  //  in the loom, by turning far atoms off
  //
  u3f_Min_d = 0;
  b = u3i_bytes(len_d, byt_y);
  u3f_Min_d = 4096;
  _check( c3n == _far(b) );

  _check( len_d == u3r_met(3, a) );
  _check( u3r_met(0, a) == u3r_met(0, b) );
  _check( u3r_met(5, a) == u3r_met(5, b) );
  _check( u3r_met_d(0, a) == u3r_met_d(0, b) );
  _check( u3r_met_d(6, a) == u3r_met_d(6, b) );
  _check( u3r_mug(a) == u3r_mug(b) );
  _check( u3r_mug(a) == u3r_mug_bytes(byt_y, len_d) );
  _check( c3y == u3r_sing(a, b) );
  _check( c3y == u3r_sing(b, a) );

  _check( byt_y[0] == u3r_byte(0, a) );
  _check( byt_y[77777] == u3r_byte(77777, a) );
  _check( 0 == u3r_byte(len_d, a) );
  _check( u3r_word(5, a) == u3r_word(5, b) );
  _check( u3r_chub(1000, a) == u3r_chub(1000, b) );
  _check( u3r_bit(12345, a) == u3r_bit(12345, b) );

  u3r_bytes(500, 60000, red_y, a);
  _check( 0 == memcmp(red_y, byt_y + 500, 60000) );
  u3r_bytes(99990, 100, red_y, a);
  _check( 0 == memcmp(red_y, byt_y + 99990, 10) );
  _check( 0 == red_y[10] );

  //  not equal to what differs by a byte, or by a length
  //
  {
    u3_atom c;

    u3f_Min_d = 0;
    byt_y[50000] ^= 1;
    c = u3i_bytes(len_d, byt_y);
    byt_y[50000] ^= 1;
    _check( c3n == u3r_sing(a, c) );
    u3z(c);

    c = u3i_bytes(len_d - 1, byt_y);
    _check( c3n == u3r_sing(a, c) );
    _check( c3n == u3r_sing(c, a) );
    u3z(c);
    u3f_Min_d = 4096;
  }

  //  the jets read it as they would any atom
  //
  {
    u3_atom c = u3qc_cut(3, 100, 50000, a);
    u3_atom d = u3qc_cut(3, 100, 50000, b);
    u3_atom e = u3qc_cut(0, 12345, 99, a);
    u3_atom f = u3qc_cut(0, 12345, 99, b);

    _check( c3y == u3r_sing(c, d) );
    _check( c3y == u3r_sing(e, f) );
    _check( c3n == _far(e) );
    u3z(c); u3z(d); u3z(e); u3z(f);
  }

  //  hashed a piece at a time, the hash is the same
  //
  {
    u3_atom c = _jet(u3we_shax, u3k(a));
    u3_atom d = _jet(u3we_shax, u3k(b));
    u3_atom e = _jet(u3we_shay, u3nc(u3i_chub(len_d + 100), u3k(a)));
    u3_atom f = _jet(u3we_shay, u3nc(u3i_chub(len_d + 100), u3k(b)));
    u3_atom g = _jet(u3we_shal, u3nc(u3i_chub(len_d - 9), u3k(a)));
    u3_atom h = _jet(u3we_shal, u3nc(u3i_chub(len_d - 9), u3k(b)));

    _check( c3y == u3r_sing(c, d) );
    _check( c3y == u3r_sing(e, f) );
    _check( c3y == u3r_sing(g, h) );
    _check( c3n == u3r_sing(c, e) );
    u3z(c); u3z(d); u3z(e); u3z(f); u3z(g); u3z(h);
  }

  //  ciphered a piece at a time, the cipher is the same
  //
  {
    u3_noun key = u3i_string("a key of thirty-two bytes, or so");
    u3_noun sam = u3nc(8, u3nq(u3k(key), 0x1234567, 5,
                               u3nc(u3i_chub(len_d + 77), u3k(a))));
    u3_noun sab = u3nc(8, u3nq(u3k(key), 0x1234567, 5,
                               u3nc(u3i_chub(len_d + 77), u3k(b))));
    u3_noun c   = _jet(u3we_chacha_crypt, sam);
    u3_noun d;

    u3f_Min_d = 0;
    d = _jet(u3we_chacha_crypt, sab);
    u3f_Min_d = 4096;

    _check( c3y == _far(u3t(c)) );
    _check( c3n == _far(u3t(d)) );
    _check( c3y == u3r_sing(c, d) );
    u3z(c); u3z(d); u3z(key);
  }

  //  a plot of whole bytes with a far atom in it is the plot of its
  //  loom twin, and holds no file of its own for the atom's bytes; and
  //  the fields hewn from one are the twin's
  //
  {
    u3_noun hed = u3nt(u3nc('s', 0), 0,
                       u3nt(u3nc(2, 1), u3nc(2, 2), u3nt(u3nc(4, 9), 0, 0)));
    u3_noun pla = u3nq(u3k(hed), u3nc(4, 0x1234),
                       u3nc(u3i_chub(len_d + 3), u3k(a)),
                       u3nt(0xffee, u3k(a), 0));
    u3_noun plb = u3nq(hed, u3nc(4, 0x1234),
                       u3nc(u3i_chub(len_d + 3), u3k(b)),
                       u3nt(0xffee, u3k(b), 0));
    u3_noun sam = u3nq(5, 1000, u3i_chub(len_d - 2000), u3nc(7, 0));
    u3_noun c   = u3qg_plot_fax(3, pla);
    u3_noun e   = u3qc_hew(3, 1, a, sam);
    u3_noun d, f;

    u3f_Min_d = 0;
    d = u3qg_plot_fax(3, plb);
    f = u3qc_hew(3, 1, b, sam);
    u3f_Min_d = 4096;

    _check( c3y == _far(u3h(c)) );
    _check( c3y == u3r_sing(c, d) );
    _check( c3y == u3r_sing(e, f) );
    _check( c3y == _far(u3h(u3t(u3t(u3h(e))))) );
    u3z(c); u3z(d); u3z(e); u3z(f); u3z(sam);

    //  plots in a row, one of them of bits; and fields in bits
    //
    {
      u3_noun bit = u3nc(0, u3nt(u3nc(4, 9), u3nc(13, 0x123), 0));
      u3_noun paa = u3nc(u3nc(u3nc(3, pla), u3k(bit)),
                         u3nc(3, u3nt(u3nc(2, 0x99), u3k(a), 0)));
      u3_noun pab = u3nc(u3nc(u3nc(3, plb), bit),
                         u3nc(3, u3nt(u3nc(2, 0x99), u3k(b), 0)));

      sam = u3nq(40, 8000, u3i_chub((len_d - 2000) * 8), u3nc(56, 0));
      c   = u3qg_plot_fax(u3h(paa), u3t(paa));
      e   = u3qc_hew(0, 8, a, sam);

      u3f_Min_d = 0;
      d = u3qg_plot_fax(u3h(pab), u3t(pab));
      f = u3qc_hew(0, 8, b, sam);
      u3f_Min_d = 4096;

      _check( c3y == _far(u3h(c)) );
      _check( c3y == u3r_sing(c, d) );
      _check( c3y == u3r_sing(e, f) );
      _check( c3y == _far(u3h(u3t(u3t(u3h(e))))) );
      u3z(c); u3z(d); u3z(e); u3z(f); u3z(paa); u3z(pab); u3z(sam);
    }
  }

  //  the blake3 tree of a far message is its loom twin's, and its
  //  root is the message's hash, read by window or not
  //
  {
    c3_d    wid_d = len_d + 77;
    u3_noun c     = _jet(u3we_lss_build, u3nc(u3i_chub(wid_d), u3k(a)));
    u3_noun d, e, f, cor;

    //  the hash's key is blake3's first chaining value
    //
    {
      static const c3_y iv_y[32] = {
        0x67, 0xe6, 0x09, 0x6a, 0x85, 0xae, 0x67, 0xbb,
        0x72, 0xf3, 0x6e, 0x3c, 0x3a, 0xf5, 0x4f, 0xa5,
        0x7f, 0x52, 0x0e, 0x51, 0x8c, 0x68, 0x05, 0x9b,
        0xab, 0xd9, 0x83, 0x1f, 0x19, 0xcd, 0xe0, 0x5b
      };
      u3_noun iv = u3i_bytes(32, iv_y);

      //  [bat [out msg] bat [cv flags] ctx]
      //
      cor = u3nt(0, u3nc(32, u3nc(u3i_chub(wid_d), u3k(a))),
                 u3nt(0, u3nc(u3k(iv), 0), 0));
      e   = u3we_blake3_hash(cor);
      u3z(cor);

      cor = u3nt(0, u3nc(32, u3nc(u3i_chub(wid_d), u3k(b))),
                 u3nt(0, u3nc(iv, 0), 0));
      u3f_Min_d = 0;
      f = u3we_blake3_hash(cor);
      d = _jet(u3we_lss_build, u3nc(u3i_chub(wid_d), u3k(b)));
      u3f_Min_d = 4096;
      u3z(cor);
    }

    _check( c3y == u3r_sing(c, d) );
    _check( c3y == u3r_sing(e, f) );
    _check( c3y == u3r_sing(e, u3h(c)) );
    _check( ((wid_d + 1023) >> 10) == u3qb_lent(u3t(u3t(c))) );

    //  +spine is the root and proof of +build
    //
    {
      u3_noun g = _jet(u3we_lss_spine, u3nc(u3i_chub(wid_d), u3k(a)));

      _check( c3y == u3r_sing(u3h(g), u3h(c)) );
      _check( c3y == u3r_sing(u3t(g), u3h(u3t(c))) );
      u3z(g);
    }
    u3z(c); u3z(d); u3z(e); u3z(f);
  }

  //  the hash of a jam is the hash of the jam, which is never made
  //
  {
    u3_noun non = u3nt(u3k(a), 7, u3k(a));
    u3_atom jam = u3qe_jam(non);
    u3_atom c   = _jet(u3we_shax, jam);
    u3_atom d   = _jet(u3we_jam_shax, non);

    _check( c3y == u3r_sing(c, d) );
    u3z(c); u3z(d);
  }

  //  jam is the jam of the bytes, and cue gives them back far
  //
  {
    u3_atom jam = u3qe_jam(a);
    u3_atom jab = u3qe_jam(b);
    u3_noun cue = u3qe_cue(jam);

    _check( c3y == u3r_sing(jam, jab) );
    _check( c3y == u3r_sing(cue, a) );
    _check( c3y == _far(cue) );
    u3z(jam); u3z(jab); u3z(cue);
  }

  //  made on an inner road: a temporary, until it's taken home
  //
  {
    c3_w    fil_w = _files(hom_c);
    c3_d    nam_d = _named();
    u3_atom c;

    byt_y[1] ^= 0xff;

    u3m_hate(0);
    c = u3i_bytes(len_d, byt_y);
    _check( c3y == _far(c) );
    _check( nam_d == _named() );
    _check( fil_w == _files(hom_c) );
    _check( 1 == _files(tmp_c) );
    c = u3m_love(c);

    _check( c3y == _far(c) );
    _check( (nam_d + 1) == _named() );
    _check( (fil_w + 1) == _files(hom_c) );
    _check( 0 == _files(tmp_c) );
    _check( u3r_mug(c) == u3r_mug_bytes(byt_y, len_d) );

    u3f_tidy();
    u3r_bytes(0, len_d, red_y, c);
    _check( 0 == memcmp(red_y, byt_y, len_d) );
    u3z(c);
    _check( nam_d == _named() );

    //  made there and not taken: gone when the event is
    //
    byt_y[2] ^= 0xff;

    u3m_hate(0);
    c = u3i_bytes(len_d, byt_y);
    u3z(c);
    u3m_love(0);
    _check( 1 == _files(tmp_c) );
    u3f_tidy();
    _check( 0 == _files(tmp_c) );
    _check( (fil_w + 1) == _files(hom_c) );
  }

  //  a loom atom long enough to be far is one once it's taken
  //
  {
    c3_d    nam_d = _named();
    u3_atom c;

    byt_y[3] ^= 0xff;

    u3m_hate(0);
    u3f_Min_d = 0;
    c = u3i_bytes(len_d, byt_y);
    u3f_Min_d = 4096;
    _check( c3n == _far(c) );
    c = u3m_love(c);

    _check( c3y == _far(c) );
    _check( (nam_d + 1) == _named() );
    _check( u3r_mug(c) == u3r_mug_bytes(byt_y, len_d) );
    u3z(c);
  }

  u3z(a); u3z(b);
  _check( 0 == _named() );

  u3f_tidy();
  _check( 0 == _files(tmp_c) );

  c3_free(byt_y);
  c3_free(red_y);
}

/* _test_name(): between the king, mars and the event log, a far atom
**   is its name.
*/
static void
_test_name(void)
{
  c3_d         len_d = 300000;
  c3_y*        byt_y = _fill(len_d, 41);
  u3_cue_xeno* sil_u = u3s_cue_xeno_init();
  u3_atom      a, b;
  u3_noun      som;
  c3_w         i_w;

  u3f_Min_d = 4096;

  a   = u3i_bytes(len_d, byt_y);
  b   = u3qc_cut(3, 1000, 200000, a);
  som = u3nq(u3k(a), 12345, u3i_string("small"), u3nc(u3k(a), u3k(b)));

  _check( c3y == _far(a) );
  _check( c3y == _far(b) );

  for ( i_w = 0; i_w < 2; i_w++ ) {
    c3_d  siz_d;
    c3_y* out_y;

    if ( i_w ) u3s_ram_xeno_far(som, &siz_d, &out_y);
    else       u3s_jam_xeno_far(som, &siz_d, &out_y);

    //  names, not bytes
    //
    _check( siz_d < 1024 );

    //  not understood unless expected
    //
    u3s_cue_xeno_far(sil_u, 0);
    _check( u3_none == u3s_cue_xeno_with(sil_u, siz_d, out_y) );

    u3s_cue_xeno_far(sil_u, 1);
    {
      u3_weak pro = u3s_cue_xeno_with(sil_u, siz_d, out_y);

      _check( u3_none != pro );

      if ( u3_none != pro ) {
        _check( c3y == u3r_sing(pro, som) );
        _check( c3y == _far(u3h(pro)) );
        _check( u3r_mug(u3h(pro)) == u3r_mug_bytes(byt_y, len_d) );
        u3z(pro);
      }
    }

    //  cut short, it's no noun
    //
    _check( u3_none == u3s_cue_xeno_with(sil_u, siz_d - 40, out_y) );

    c3_free(out_y);
  }

  //  the ordinary jam is still the bytes
  //
  {
    c3_d  siz_d;
    c3_y* out_y;

    u3s_jam_xeno(som, &siz_d, &out_y);
    _check( siz_d > len_d );

    u3s_cue_xeno_far(sil_u, 0);
    {
      u3_weak pro = u3s_cue_xeno_with(sil_u, siz_d, out_y);

      _check( (u3_none != pro) && (c3y == u3r_sing(pro, som)) );
      if ( u3_none != pro ) u3z(pro);
    }
    c3_free(out_y);
  }

  //  a name whose file is gone is no noun
  //
  {
    c3_d     siz_d;
    c3_y*    out_y;
    u3a_far* far_u = u3a_far_of((u3a_atom*)u3a_to_ptr(a));
    c3_c     nam_c[65];
    c3_c     pax_c[2048];
    c3_c     hid_c[2048];

    u3s_ram_xeno_far(a, &siz_d, &out_y);

    u3f_tidy();
    u3f_name(far_u->spa_u[0].rut_y, nam_c);
    snprintf(pax_c, sizeof(pax_c), "%s/%s", hom_c, nam_c);
    snprintf(hid_c, sizeof(hid_c), "%s/hid", hos_c);
    _check( 0 == rename(pax_c, hid_c) );

    u3s_cue_xeno_far(sil_u, 1);
    _check( u3_none == u3s_cue_xeno_with(sil_u, siz_d, out_y) );

    _check( 0 == rename(hid_c, pax_c) );
    {
      u3_weak pro = u3s_cue_xeno_with(sil_u, siz_d, out_y);

      _check( (u3_none != pro) && (c3y == u3r_sing(pro, a)) );
      if ( u3_none != pro ) u3z(pro);
    }
    c3_free(out_y);
  }

  u3s_cue_xeno_done(sil_u);
  u3z(som); u3z(a); u3z(b);
  _check( 0 == _named() );

  u3f_tidy();
  c3_free(byt_y);
}

/* _same(): check that a jet made of a far atom what it makes of the
**   same atom in the loom. both are lost.
*/
#define _same(fat, lom)                                           \
  do {                                                            \
    u3_noun _f = (fat);                                           \
    u3_noun _l = (lom);                                           \
    _check( c3y == u3r_sing(_f, _l) );                            \
    _check( u3r_mug(_f) == u3r_mug(_l) );                         \
    u3z(_f); u3z(_l);                                             \
  } while (0)

/* _test_edit(): the jets that take an atom apart and put atoms
**   together make the same atoms of far ones, and copy nothing.
*/
static void
_test_edit(void)
{
  c3_d    len_d = 200000;
  c3_y*   byt_y = _fill(len_d, 47);
  c3_w    hom_w, tmp_w;
  u3_atom a, b, c, d, sma;

  //  zeros inside, and where slices will end
  //
  memset(byt_y + 50000, 0, 30000);
  memset(byt_y + 150000, 0, 100);

  u3f_Min_d = 4096;
  a = u3i_bytes(len_d, byt_y);
  c = u3i_bytes(70001, byt_y + 3);
  u3f_Min_d = 0;
  b = u3i_bytes(len_d, byt_y);
  d = u3i_bytes(70001, byt_y + 3);
  u3f_Min_d = 4096;
  sma = u3i_string("some bytes in the loom");

  _check( (c3y == _far(a)) && (c3y == _far(c)) );
  _check( (c3n == _far(b)) && (c3n == _far(d)) );

  hom_w = _files(hom_c);
  tmp_w = _files(tmp_c);

  //  slices: far, and of no new file
  //
  {
    u3_atom e = u3qc_cut(3, 1000, 100000, a);
    u3_atom f = u3qc_rsh(3, 12345, a);
    u3_atom g = u3qc_end(5, 30000, a);

    _check( (c3y == _far(e)) && (c3y == _far(f)) && (c3y == _far(g)) );
    _check( hom_w == _files(hom_c) );
    _check( tmp_w == _files(tmp_c) );
    u3z(e); u3z(f); u3z(g);
  }

  _same( u3qc_cut(3, 1000, 100000, a), u3qc_cut(3, 1000, 100000, b) );
  _same( u3qc_cut(3, 40000, 30000, a), u3qc_cut(3, 40000, 30000, b) );
  _same( u3qc_cut(3, 60000, 10000, a), u3qc_cut(3, 60000, 10000, b) );
  _same( u3qc_cut(5, 100, 20000, a),   u3qc_cut(5, 100, 20000, b) );
  _same( u3qc_cut(6, 7, 999999, a),    u3qc_cut(6, 7, 999999, b) );
  _same( u3qc_cut(3, 0, len_d, a),     u3qc_cut(3, 0, len_d, b) );
  _same( u3qc_cut(3, len_d, 5, a),     u3qc_cut(3, len_d, 5, b) );
  _same( u3qc_cut(3, 199990, 50, a),   u3qc_cut(3, 199990, 50, b) );
  _same( u3qc_cut(3, 10, 3, a),        u3qc_cut(3, 10, 3, b) );
  _same( u3qc_end(3, 150050, a),       u3qc_end(3, 150050, b) );
  _same( u3qc_end(4, 9999999, a),      u3qc_end(4, 9999999, b) );
  _same( u3qc_end(3, 0, a),            u3qc_end(3, 0, b) );
  _same( u3qc_rsh(3, 12345, a),        u3qc_rsh(3, 12345, b) );
  _same( u3qc_rsh(5, 40000, a),        u3qc_rsh(5, 40000, b) );
  _same( u3qc_rsh(3, len_d, a),        u3qc_rsh(3, len_d, b) );

  //  a slice of a slice
  //
  {
    u3_atom e = u3qc_cut(3, 1000, 150000, a);
    u3_atom f = u3qc_cut(3, 1000, 150000, b);

    _check( c3y == _far(e) );
    _same( u3qc_cut(3, 500, 100000, e), u3qc_cut(3, 500, 100000, f) );
    _same( u3qc_rsh(4, 30000, e),       u3qc_rsh(4, 30000, f) );
    u3z(e); u3z(f);
  }

  //  joins: a far atom's bytes aren't copied
  //
  _same( u3qc_lsh(3, 777, a),  u3qc_lsh(3, 777, b) );
  _same( u3qc_lsh(6, 1000, a), u3qc_lsh(6, 1000, b) );
  //  shifted far enough to be far
  //
  {
    u3_atom e = u3qc_lsh(3, 100000, sma);
    u3_atom f;

    _check( c3y == _far(e) );
    u3f_Min_d = 0;
    f = u3qc_lsh(3, 100000, sma);
    u3f_Min_d = 4096;
    _check( c3n == _far(f) );
    _same( e, f );
  }
  _same( u3qc_cat(3, a, c),    u3qc_cat(3, b, d) );
  _same( u3qc_cat(3, sma, a),  u3qc_cat(3, sma, b) );
  _same( u3qc_cat(3, a, sma),  u3qc_cat(3, b, sma) );
  _same( u3qc_cat(5, a, c),    u3qc_cat(5, b, d) );
  _same( u3qc_cat(3, a, 0),    u3qc_cat(3, b, 0) );
  _same( u3qc_cat(3, 0, a),    u3qc_cat(3, 0, b) );

  {
    u3_noun lis = u3nq(u3nc(1000, u3k(a)),
                       u3nc(50, u3k(sma)),
                       u3nc(300000, u3k(c)),
                       u3nt(u3nc(7, 0), u3nc(60000, u3k(a)), u3_nul));
    u3_noun lit = u3nq(u3nc(1000, u3k(b)),
                       u3nc(50, u3k(sma)),
                       u3nc(300000, u3k(d)),
                       u3nt(u3nc(7, 0), u3nc(60000, u3k(b)), u3_nul));

    _same( u3qc_can(3, lis), u3qc_can(3, lit) );
    _same( u3qc_can(4, lis), u3qc_can(4, lit) );
    u3z(lis); u3z(lit);
  }

  {
    u3_noun lis = u3nq(u3k(a), u3k(sma), u3k(c), u3nc(u3k(a), u3_nul));
    u3_noun lit = u3nq(u3k(b), u3k(sma), u3k(d), u3nc(u3k(b), u3_nul));

    _same( u3qc_rap(3, lis), u3qc_rap(3, lit) );
    _same( u3qc_rap(5, lis), u3qc_rap(5, lit) );
    u3z(lis); u3z(lit);
  }

  //  sewn: into a far atom, and a far atom in
  //
  _same( u3qc_sew(3, 100, 22, sma, a),     u3qc_sew(3, 100, 22, sma, b) );
  _same( u3qc_sew(3, 100, 5, sma, a),      u3qc_sew(3, 100, 5, sma, b) );
  _same( u3qc_sew(3, 199995, 22, sma, a),  u3qc_sew(3, 199995, 22, sma, b) );
  _same( u3qc_sew(3, 250000, 22, sma, a),  u3qc_sew(3, 250000, 22, sma, b) );
  _same( u3qc_sew(3, 1000, 70001, c, a),   u3qc_sew(3, 1000, 70001, d, b) );
  _same( u3qc_sew(4, 1000, 80000, c, a),   u3qc_sew(4, 1000, 80000, d, b) );
  _same( u3qc_sew(3, 5, 70001, c, sma),    u3qc_sew(3, 5, 70001, d, sma) );

  //  many pieces: still one atom
  //
  {
    u3_atom e = u3k(a);
    u3_atom f = u3k(b);
    c3_w    i_w;

    for ( i_w = 0; i_w < 100; i_w++ ) {
      u3_atom g = u3qc_sew(3, 1000 + (i_w * 1500), 22, sma, e);
      u3_atom h = u3qc_sew(3, 1000 + (i_w * 1500), 22, sma, f);

      u3z(e); u3z(f);
      e = g; f = h;
    }
    _check( c3y == _far(e) );
    _same( e, f );
  }

  u3z(a); u3z(b); u3z(c); u3z(d); u3z(sma);
  _check( 0 == _named() );

  u3f_tidy();
  _check( 0 == _files(tmp_c) );
  c3_free(byt_y);
}

static c3_y _intr_y[300000];

/* _intr_fun(): make, slice, join, read and jam far atoms, until cut
**   short.
*/
static u3_noun
_intr_fun(u3_noun arg)
{
  c3_w i_w = 0;

  while ( 1 ) {
    u3_atom a, b, c, d, e;

    _intr_y[i_w++ % sizeof(_intr_y)] ^= 0x5a;
    _intr_y[sizeof(_intr_y) - 1] |= 1;

    a = u3i_bytes(sizeof(_intr_y), _intr_y);
    b = u3qc_cut(3, 100, 200000, a);
    c = u3qc_cat(3, b, a);
    d = u3qc_cut(0, 5, 1000000, c);
    e = u3qe_jam(d);

    (void)u3r_mug(c);
    (void)u3r_byte(123456, c);

    u3z(a); u3z(b); u3z(c); u3z(d); u3z(e);
  }
  return u3_nul;
}

/* _test_intr(): cut short anywhere, a computation leaves no descriptor
**   open, no temporary, and no count changed.
*/
static void
_test_intr(void)
{
  c3_w fid_w = _fds();
  c3_w hom_w = _files(hom_c);
  c3_d nam_d = _named();
  c3_w i_w;

  u3f_Min_d = 4096;
  memset(_intr_y, 0x33, sizeof(_intr_y));
#ifdef U3_OS_windows
  _putenv_s("U3_BAIL_TRACE", "1");  //  XX temporary
#endif

  for ( i_w = 0; i_w < 40; i_w++ ) {
    u3_noun pro = u3m_soft(1 + (i_w * 3), _intr_fun, u3_nul);

    _check( c3__alrm == u3h(pro) );
    u3z(pro);

    _check( fid_w == _fds() );
    _check( 0 == _files(tmp_c) );
    _check( hom_w == _files(hom_c) );
    _check( nam_d == _named() );
  }

  u3m_grab(u3_none);
  _check( 0 == u3a_sweep_leaked() );
}

/* _test_audit(): a count that's wrong is found by the collector, and
**   set right.
*/
static void
_test_audit(void)
{
  c3_y*   byt_y = _fill(50000, 43);
  u3_atom a, b;

  u3f_Min_d = 4096;

  a = u3i_bytes(50000, byt_y);
  byt_y[7] ^= 0xff;
  b = u3i_bytes(50000, byt_y);
  _check( 2 == _named() );

  //  right: nothing to say
  //
  u3m_grab(a, b, u3_none);
  _check( 0 == u3a_sweep_leaked() );
  _check( 2 == _named() );

  //  [b] is leaked: the sweep frees it, and its file's count is wrong
  //  until the audit
  //
  fprintf(stderr, "far_tests: expect a leak, and a miscount\r\n");
  u3m_grab(a, u3_none);
  _check( 0 != u3a_sweep_leaked() );
  _check( 1 == _named() );

  u3m_grab(a, u3_none);
  _check( 0 == u3a_sweep_leaked() );

  u3z(a);
  _check( 0 == _named() );
  c3_free(byt_y);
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

  //  with a loom
  //
  u3m_init(1 << 24);
  u3m_pave(c3y);

  fprintf(stderr, "far_tests: %s\r\n", "atom");
  _test_atom();
  fprintf(stderr, "far_tests: %s\r\n", "name");
  _test_name();
  fprintf(stderr, "far_tests: %s\r\n", "edit");
  _test_edit();
  fprintf(stderr, "far_tests: %s\r\n", "intr");
  _test_intr();
  fprintf(stderr, "far_tests: %s\r\n", "audit");
  _test_audit();

  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();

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
