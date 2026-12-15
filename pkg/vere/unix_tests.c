/// @file

#include "noun.h"
#include "vere.h"

/* _setup(): prepare for tests.
*/
static void
_setup(void)
{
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

/* _test_save(): a far atom (see noun/far.h) is saved under .urb/put
**   from its files: what %sav does, and %sag with the atom's jam.
*/
static c3_i
_test_save(void)
{
#ifdef U3_OS_windows
  return 1;
#else
  c3_i        ret_i = 1;
  c3_c        dir_c[512];
  c3_c        pax_c[1024];
  c3_d        len_d = 300000;
  c3_y*       byt_y = c3_malloc(len_d);
  c3_y*       red_y = c3_malloc(len_d);
  const c3_c* top_c = getenv("TMPDIR");
  u3_atom     dat, jam;
  c3_d        i_d;

  snprintf(dir_c, sizeof(dir_c), "%s/unix-test-XXXXXX", top_c ? top_c : "/tmp");

  if ( !mkdtemp(dir_c) ) {
    fprintf(stderr, "_save: mkdtemp failed\r\n");
    return 0;
  }

  for ( i_d = 0; i_d < len_d; i_d++ ) {
    byt_y[i_d] = (c3_y)((i_d * 31) + 7) | 1;
  }

  u3m_init(1 << 24);
  u3m_pave(c3y);

  u3_Host.dir_c = dir_c;
  snprintf(pax_c, sizeof(pax_c), "%s/.urb/far/urth", dir_c);
  u3f_init(pax_c, c3y);
  snprintf(pax_c, sizeof(pax_c), "%s/.urb/log/0i0/far", dir_c);
  u3f_home(pax_c);
  u3f_Min_d = 4096;

  dat = u3i_bytes(len_d, byt_y);
  jam = u3qe_jam(dat);

  if ( !u3r_is_far(dat) || !u3r_is_far(jam) ) {
    fprintf(stderr, "_save: not far\r\n");
    ret_i = 0;
  }

  u3_unix_save("latom.bin", u3k(dat));
  u3_unix_save("latom.jam", u3k(jam));

  {
    struct stat buf_u;
    FILE*       fil_u;

    snprintf(pax_c, sizeof(pax_c), "%s/.urb/put/latom.bin", dir_c);
    fil_u = fopen(pax_c, "rb");

    if (  !fil_u
       || (len_d != fread(red_y, 1, len_d, fil_u))
       || (0 != memcmp(red_y, byt_y, len_d)) )
    {
      fprintf(stderr, "_save: %%sav: wrong bytes\r\n");
      ret_i = 0;
    }
    if ( fil_u ) fclose(fil_u);

    snprintf(pax_c, sizeof(pax_c), "%s/.urb/put/latom.jam", dir_c);

    if (  (0 != stat(pax_c, &buf_u))
       || ((c3_d)buf_u.st_size != u3r_met_d(3, jam)) )
    {
      fprintf(stderr, "_save: %%sag: wrong length\r\n");
      ret_i = 0;
    }
    else {
      u3_noun cue = u3ke_cue(u3m_file(pax_c));

      if ( c3n == u3r_sing(cue, dat) ) {
        fprintf(stderr, "_save: %%sag: wrong noun\r\n");
        ret_i = 0;
      }
      u3z(cue);
    }
  }

  u3z(dat); u3z(jam);
  u3f_tidy();
  u3f_Min_d = 0;
  c3_free(byt_y);
  c3_free(red_y);
  return ret_i;
#endif
}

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

  if ( !_test_save() ) {
    fprintf(stderr, "test unix: save failed\r\n");
    exit(1);
  }

  fprintf(stderr, "test unix: ok\r\n");
  return 0;
}
