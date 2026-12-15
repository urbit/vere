/// @file

#include "noun.h"
#include "vere.h"

#include <sys/stat.h>

/* _setup(): prepare for tests.
*/
static void
_setup(void)
{
  u3m_boot_lite(1 << 24);
}

/* _test_safe():
*/
static c3_i
_test_safe()
{
  c3_i ret_i = 1;

  if ( !u3_unix_cane("/") ||
       !u3_unix_cane("~.") ||
       !u3_unix_cane("a") ||
       !u3_unix_cane("a/b") ||
       !u3_unix_cane("a/b/c/defg/h/ijklmnop") )
  {
    fprintf(stderr, "_safe fail 1\n");
    ret_i = 0;
  }

  if ( u3_unix_cane("") ||
       u3_unix_cane(".") ||
       u3_unix_cane("..") ||
       u3_unix_cane("/.") ||
       u3_unix_cane("a/b/c//") ||
       u3_unix_cane("a/b/.") ||
       u3_unix_cane("/././../.") ||
       u3_unix_cane("/../etc") )
  {
    fprintf(stderr, "_safe fail 2\r\n");
    ret_i = 0;
  }

  if ( !u3_unix_cane(".a") ||
       !u3_unix_cane("/.a.b.c/..c") )
  {
    fprintf(stderr, "_safe fail 3\r\n");
    ret_i = 0;
  }

  return ret_i;
}

//  mkdtemp and /tmp, which mingw lacks
//
#if defined(__unix__) || (defined(__APPLE__) && defined(__MACH__))
/* _test_save_jam_one(): u3_unix_save_jam() of [som] writes u3s_jam()'s
**   bytes to .../.urb/put/[pax_c].
*/
static c3_i
_test_save_jam_one(const c3_c* dir_c, c3_c* pax_c, u3_noun som)
{
  c3_i     ret_i = 1;
  c3_c     ful_c[256];
  u3i_slab sab_u;
  c3_d     bit_d = u3s_jam(&sab_u, som);
  c3_d     len_d = (bit_d + 7) >> 3;
  c3_y*    byt_y = c3_malloc(len_d + 1);
  FILE*    fil_u;
  size_t   red_i;

  u3_unix_save_jam(pax_c, som);

  snprintf(ful_c, sizeof(ful_c), "%s/.urb/put/%s", dir_c, pax_c);
  if ( !(fil_u = fopen(ful_c, "rb")) ) {
    fprintf(stderr, "save jam %s: not written\r\n", pax_c);
    ret_i = 0;
  }
  else {
    red_i = fread(byt_y, 1, len_d + 1, fil_u);
    fclose(fil_u);
    unlink(ful_c);

    if ( (red_i != len_d) || memcmp(byt_y, sab_u.buf_y, len_d) ) {
      fprintf(stderr, "save jam %s: %zu bytes against %" PRIu64 "\r\n",
                      pax_c, red_i, len_d);
      ret_i = 0;
    }
  }

  c3_free(byt_y);
  u3i_slab_free(&sab_u);
  return ret_i;
}

/* _test_save_jam(): u3_unix_save_jam(), smaller and larger than its
**   buffer.
*/
static c3_i
_test_save_jam(void)
{
  c3_c  dir_c[] = "/tmp/vere-unix-test-XXXXXX";
  c3_c  put_c[sizeof(dir_c) + 16];
  c3_c* old_c = u3_Host.dir_c;
  c3_i  ret_i = 1;

  if ( !mkdtemp(dir_c) ) {
    fprintf(stderr, "save jam: mkdtemp: %s\r\n", strerror(errno));
    return 0;
  }
  u3_Host.dir_c = dir_c;

  {
    u3_noun som = u3nt(1, 2, u3i_string("hello"));
    ret_i &= _test_save_jam_one(dir_c, "small.jam", som);
    u3z(som);
  }

  //  about 1 MB of jam, through a buffer of 64 KB
  //
  {
    u3_noun som = u3_nul;
    c3_w    i_w;

    for ( i_w = 0; i_w < 100000; i_w++ ) {
      som = u3nc(u3nc(i_w + 1, 0x12345678), som);
    }
    ret_i &= _test_save_jam_one(dir_c, "a/b/large.jam", som);
    u3z(som);
  }

  snprintf(put_c, sizeof(put_c), "%s/.urb/put/a/b", dir_c);
  rmdir(put_c);
  snprintf(put_c, sizeof(put_c), "%s/.urb/put/a", dir_c);
  rmdir(put_c);
  snprintf(put_c, sizeof(put_c), "%s/.urb/put", dir_c);
  rmdir(put_c);
  snprintf(put_c, sizeof(put_c), "%s/.urb", dir_c);
  rmdir(put_c);
  rmdir(dir_c);

  u3_Host.dir_c = old_c;
  return ret_i;
}
#else
static c3_i
_test_save_jam(void)
{
  return 1;
}
#endif

/* main(): run all test cases.
*/
int
main(int argc, char* argv[])
{
  _setup();

  if ( !_test_safe() ) {
    fprintf(stderr, "test unix: failed\r\n");
    exit(1);
  }

  if ( !_test_save_jam() ) {
    fprintf(stderr, "test unix: save jam failed\r\n");
    exit(1);
  }

  fprintf(stderr, "test unix: ok\r\n");
  return 0;
}
