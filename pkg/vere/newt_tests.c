/// @file

#include "noun.h"
#include "vere.h"
#include "ur/ur.h"

/* _setup(): prepare for tests.
*/
static void
_setup(void)
{
  u3m_init(1 << 20);
  u3m_pave(c3y);
}

/* _newt_encode(): synchronous serialization into a single buffer, for test purposes
*/
static c3_y*
_newt_encode(u3_atom mat, c3_d* len_d)
{
  c3_w  met_w = u3r_met(3, mat);
  c3_y* buf_y;

  //  validate that message size fits in 32-bit wire format
  //
  if ( 0xffffffff < met_w ) {
    fprintf(stderr, "newt: message too large for wire format\n");
    u3z(mat);
    return 0;
  }

  *len_d = 5 + met_w;
  buf_y  = c3_malloc(*len_d);

  //  write header (only 32 bits for length, matching wire format)
  //
  buf_y[0] = 0x0;
  buf_y[1] = ( met_w        & 0xff);
  buf_y[2] = ((met_w >>  8) & 0xff);
  buf_y[3] = ((met_w >> 16) & 0xff);
  buf_y[4] = ((met_w >> 24) & 0xff);

  u3r_bytes(0, met_w, buf_y + 5, mat);
  u3z(mat);

  return buf_y;
}

static c3_d
_moat_length(u3_moat* mot_u)
{
  u3_meat* met_u = mot_u->ext_u;
  c3_d     len_d = 0;

  while ( met_u ) {
    met_u = met_u->nex_u;
    len_d++;
  }

  return len_d;
}

/* _test_newt_smol(): various scenarios with small messages
*/
static void
_test_newt_smol(void)
{
  //  =(2 (jam 0))
  //
  u3_atom     a = u3ke_jam(0);
  u3_moat mot_u;
  c3_d    len_d;
  c3_y*   buf_y;

  memset(&mot_u, 0, sizeof(u3_moat));

  //  one message one buffer
  //
  {
    mot_u.ent_u = mot_u.ext_u = 0;

    buf_y = _newt_encode(u3k(a), &len_d);
    u3_newt_decode(&mot_u, buf_y, len_d);

    if ( 1 != _moat_length(&mot_u) ) {
      fprintf(stderr, "newt smol fail (a)\n");
      exit(1);
    }
  }

  //  two messages one buffer
  //
  {
    mot_u.ent_u = mot_u.ext_u = 0;

    buf_y = _newt_encode(u3k(a), &len_d);

    buf_y = c3_realloc(buf_y, 2 * len_d);
    memcpy(buf_y + len_d, buf_y, len_d);
    len_d = 2 * len_d;

    u3_newt_decode(&mot_u, buf_y, len_d);

    if ( 2 != _moat_length(&mot_u) ) {
      fprintf(stderr, "newt smol fail (b)\n");
      exit(1);
    }
  }

  //  one message two buffers
  //
  {
    c3_y* end_y;

    mot_u.ent_u = mot_u.ext_u = 0;

    buf_y = _newt_encode(u3k(a), &len_d);

    end_y = c3_malloc(1);
    end_y[0] = buf_y[len_d - 1];

    u3_newt_decode(&mot_u, buf_y, len_d - 1);

    if ( 0 != _moat_length(&mot_u) ) {
      fprintf(stderr, "newt smol fail (c)\n");
      exit(1);
    }

    u3_newt_decode(&mot_u, end_y, 1);

    if ( 1 != _moat_length(&mot_u) ) {
      fprintf(stderr, "newt smol fail (d)\n");
      exit(1);
    }
  }

  //  two messages two buffers (overlapping length)
  //
  {
    c3_y* haf_y;
    c3_d  haf_d, dub_d;

    mot_u.ent_u = mot_u.ext_u = 0;

    buf_y = _newt_encode(u3k(a), &len_d);

    dub_d = 2 * len_d;
    haf_d = len_d / 2;

    //  buf_y is all of message one, half of message two (not a full length)
    //
    buf_y = c3_realloc(buf_y, dub_d - haf_d);
    memcpy(buf_y + len_d, buf_y, len_d - haf_d);

    //  haf_y is the second half of message two
    //
    haf_y = c3_malloc(haf_d);
    memcpy(haf_y, buf_y + (len_d - haf_d), haf_d);

    u3_newt_decode(&mot_u, buf_y, dub_d - haf_d);

    if ( 1 != _moat_length(&mot_u) ) {
      fprintf(stderr, "newt smol fail (e)\n");
      exit(1);
    }

    u3_newt_decode(&mot_u, haf_y, haf_d);

    if ( 2 != _moat_length(&mot_u) ) {
      fprintf(stderr, "newt smol fail (f)\n");
      exit(1);
    }
  }

  u3z(a);
}

/* _test_newt_vast(): various scenarios with larger messages
*/
static void
_test_newt_vast(void)
{
  //  =(53 (met 3 (jam "abcdefghijklmnopqrstuvwxyz")))
  //
  u3_atom     a = u3ke_jam(u3i_tape("abcdefghijklmnopqrstuvwxyz"));
  u3_moat mot_u;
  c3_d    len_d;
  c3_y*   buf_y;

  memset(&mot_u, 0, sizeof(u3_moat));

  //  one message one buffer
  //
  {
    mot_u.ent_u = mot_u.ext_u = 0;

    buf_y = _newt_encode(u3k(a), &len_d);
    u3_newt_decode(&mot_u, buf_y, len_d);

    if ( 1 != _moat_length(&mot_u) ) {
      fprintf(stderr, "newt vast fail (a)\n");
      exit(1);
    }
  }

  //  two messages one buffer
  //
  {
    mot_u.ent_u = mot_u.ext_u = 0;

    buf_y = _newt_encode(u3k(a), &len_d);

    buf_y = c3_realloc(buf_y, 2 * len_d);
    memcpy(buf_y + len_d, buf_y, len_d);
    len_d = 2 * len_d;

    u3_newt_decode(&mot_u, buf_y, len_d);

    if ( 2 != _moat_length(&mot_u) ) {
      fprintf(stderr, "newt vast fail (b)\n");
      exit(1);
    }
  }

  //  one message many buffers
  //
  {
    mot_u.ent_u = mot_u.ext_u = 0;

    buf_y = _newt_encode(u3k(a), &len_d);

    {
      c3_y* cop_y = c3_malloc(len_d);
      c3_d  haf_d = len_d / 2;
      memcpy(cop_y, buf_y, len_d);

      u3_newt_decode(&mot_u, buf_y, haf_d);

      while ( haf_d < len_d ) {
        c3_y* end_y = c3_malloc(1);
        end_y[0] = cop_y[haf_d];

        if ( 0 != _moat_length(&mot_u) ) {
          fprintf(stderr, "newt vast fail (c) %" PRIc3_d "\n", haf_d);
          exit(1);
        }

        u3_newt_decode(&mot_u, end_y, 1);
        haf_d++;
      }

      c3_free(cop_y);
    }

    if ( 1 != _moat_length(&mot_u) ) {
      fprintf(stderr, "newt vast fail (d)\n");
      exit(1);
    }
  }

  //  two messages two buffers
  //
  {
    c3_y* haf_y;
    c3_d  haf_d, dub_d;

    mot_u.ent_u = mot_u.ext_u = 0;

    buf_y = _newt_encode(u3k(a), &len_d);

    dub_d = 2 * len_d;
    haf_d = len_d / 2;

    //  buf_y is all of message one, half of message two
    //
    buf_y = c3_realloc(buf_y, dub_d - haf_d);
    memcpy(buf_y + len_d, buf_y, len_d - haf_d);

    //  haf_y is the second half of message two
    //
    haf_y = c3_malloc(haf_d);
    memcpy(haf_y, buf_y + (len_d - haf_d), haf_d);

    u3_newt_decode(&mot_u, buf_y, dub_d - haf_d);

    if ( 1 !=  _moat_length(&mot_u) ) {
      fprintf(stderr, "newt vast fail (e)\n");
      exit(1);
    }

    u3_newt_decode(&mot_u, haf_y, haf_d);

    if ( 2 !=  _moat_length(&mot_u) ) {
      fprintf(stderr, "newt vast fail (f)\n");
      exit(1);
    }
  }

  //  two messages many buffers
  //
  {
    c3_d dub_d;

    mot_u.ent_u = mot_u.ext_u = 0;

    buf_y = _newt_encode(u3k(a), &len_d);

    dub_d = 2 * len_d;

    //  buf_y is two copies of message
    //
    buf_y = c3_realloc(buf_y, dub_d);
    memcpy(buf_y + len_d, buf_y, len_d);

    {
      c3_y* cop_y = c3_malloc(dub_d);
      c3_d  haf_d = len_d + 1;
      memcpy(cop_y, buf_y, dub_d);

      u3_newt_decode(&mot_u, buf_y, haf_d);

      while ( haf_d < dub_d ) {
        c3_y* end_y = c3_malloc(1);
        end_y[0] = cop_y[haf_d];

        if ( 1 !=  _moat_length(&mot_u) ) {
          fprintf(stderr, "newt vast fail (g) %" PRIc3_d "\n", haf_d);
          exit(1);
        }

        u3_newt_decode(&mot_u, end_y, 1);
        haf_d++;
      }

      c3_free(cop_y);
    }

    if ( 2 !=  _moat_length(&mot_u) ) {
      fprintf(stderr, "newt vast fail (h)\n");
      exit(1);
    }
  }

  u3z(a);
}

/* _test_newt_head_rift(): test header parsing split across buffers
*/
static void
_test_newt_head_rift(void)
{
  //  test message with known jammed size
  //
  u3_atom     a = u3ke_jam(u3i_tape("test"));
  u3_moat mot_u;
  c3_d    len_d;
  c3_y*   buf_y;

  memset(&mot_u, 0, sizeof(u3_moat));

  buf_y = _newt_encode(u3k(a), &len_d);

  //  test splitting header at each byte position (0-4)
  //
  for ( c3_y i_y = 1; i_y < 5; i_y++ ) {
    c3_y* haf_y;
    c3_d  haf_d = len_d - i_y;

    mot_u.ent_u = mot_u.ext_u = 0;
    memset(&mot_u.mes_u, 0, sizeof(u3_mess));

    haf_y = c3_malloc(i_y);
    memcpy(haf_y, buf_y + haf_d, i_y);

    //  decode first part (should not complete)
    //
    u3_newt_decode(&mot_u, buf_y, haf_d);

    if ( 0 != _moat_length(&mot_u) ) {
      fprintf(stderr, "newt header split fail (a) at byte %u\n", i_y);
      exit(1);
    }

    //  decode second part (should complete)
    //
    u3_newt_decode(&mot_u, haf_y, i_y);

    if ( 1 != _moat_length(&mot_u) ) {
      fprintf(stderr, "newt header split fail (b) at byte %u\n", i_y);
      exit(1);
    }
  }

  c3_free(buf_y);
  u3z(a);
}

/* _test_newt_zero_mess(): test rejection of zero-length message
*/
static void
_test_newt_zero_mess(void)
{
  u3_moat mot_u;
  c3_y    buf_y[5];

  memset(&mot_u, 0, sizeof(u3_moat));

  //  construct zero-length message header
  //
  buf_y[0] = 0x0;  // version
  buf_y[1] = 0x0;  // length = 0
  buf_y[2] = 0x0;
  buf_y[3] = 0x0;
  buf_y[4] = 0x0;

  //  should reject zero-length message
  //
  if ( c3n != u3_newt_decode(&mot_u, buf_y, 5) ) {
    fprintf(stderr, "newt zero message fail: should have rejected\n");
    exit(1);
  }
}

/* _test_newt_sick_vers(): test rejection of invalid version byte
*/
static void
_test_newt_sick_vers(void)
{
  u3_moat mot_u;
  c3_y    buf_y[5];

  memset(&mot_u, 0, sizeof(u3_moat));

  //  construct message with invalid version
  //
  buf_y[0] = 0x1;  // invalid version (should be 0x0)
  buf_y[1] = 0x1;  // length = 1
  buf_y[2] = 0x0;
  buf_y[3] = 0x0;
  buf_y[4] = 0x0;

  //  should reject invalid version
  //
  if ( c3n != u3_newt_decode(&mot_u, buf_y, 5) ) {
    fprintf(stderr, "newt invalid version fail: should have rejected\n");
    exit(1);
  }
}

/* _test_newt_vast_size(): test handling of large 32-bit message sizes
*/
static void
_test_newt_vast_size(void)
{
  u3_moat mot_u;
  c3_y    buf_y[10];

  memset(&mot_u, 0, sizeof(u3_moat));

  //  construct header for large message (e.g., 16MB)
  //  note: we only test header parsing, not actual allocation
  //
  c3_h len_h = 0x01000000;  // 16MB

  buf_y[0] = 0x0;
  buf_y[1] = ( len_h        & 0xff);
  buf_y[2] = ((len_h >>  8) & 0xff);
  buf_y[3] = ((len_h >> 16) & 0xff);
  buf_y[4] = ((len_h >> 24) & 0xff);

  //  add a few body bytes
  //
  buf_y[5] = 0xaa;
  buf_y[6] = 0xbb;
  buf_y[7] = 0xcc;
  buf_y[8] = 0xdd;
  buf_y[9] = 0xee;

  //  should accept header and start accumulating body
  //
  if ( c3n == u3_newt_decode(&mot_u, buf_y, 10) ) {
    fprintf(stderr, "newt large length fail: should have accepted\n");
    exit(1);
  }

  //  verify we're in tail state waiting for more data
  //
  if ( u3_mess_tail != mot_u.mes_u.sat_e ) {
    fprintf(stderr, "newt large length fail: wrong state\n");
    exit(1);
  }

  //  verify partial length matches
  //
  if ( 5 != mot_u.mes_u.tal_u.has_d ) {
    fprintf(stderr, "newt large length fail: wrong partial length\n");
    exit(1);
  }

  //  cleanup
  //
  if ( mot_u.mes_u.tal_u.met_u ) {
    c3_free(mot_u.mes_u.tal_u.met_u);
  }
}

/* _test_newt_size_edge(): test maximum valid 32-bit message length
*/
static void
_test_newt_size_edge(void)
{
  u3_moat mot_u;
  c3_y    buf_y[6];

  memset(&mot_u, 0, sizeof(u3_moat));

  //  construct header for maximum 32-bit message (0xffffffff bytes)
  //
  buf_y[0] = 0x0;
  buf_y[1] = 0xff;
  buf_y[2] = 0xff;
  buf_y[3] = 0xff;
  buf_y[4] = 0xff;
  buf_y[5] = 0xaa;  // one body byte

  //  should accept maximum size
  //
  if ( c3n == u3_newt_decode(&mot_u, buf_y, 6) ) {
    fprintf(stderr, "newt length boundary fail: should have accepted\n");
    exit(1);
  }

  //  verify we're in tail state
  //
  if ( u3_mess_tail != mot_u.mes_u.sat_e ) {
    fprintf(stderr, "newt length boundary fail: wrong state\n");
    exit(1);
  }

  //  verify expected length
  //
  if ( 0xffffffff != mot_u.mes_u.tal_u.met_u->len_d ) {
    fprintf(stderr, "newt length boundary fail: wrong length\n");
    exit(1);
  }

  //  cleanup
  //
  if ( mot_u.mes_u.tal_u.met_u ) {
    c3_free(mot_u.mes_u.tal_u.met_u);
  }
}

/* weir tests: frames through a pipe, read by u3_newt_weir_read()
*/
typedef struct {
  u3_weir      wir_u;
  u3_cue_xeno* sil_u;
  c3_h         got_h;                       //  frames served
  c3_h         nay_h;                       //  frames to decline first
  c3_h         bal_h;                       //  bails
  ssize_t      err_i;                       //  the last one's
  u3_noun      las;                         //  last noun served
  c3_o         raw_o;                       //  leave the font unread
} _weir_test;

typedef struct {
  c3_i         fid_i;
  c3_y*        buf_y;
  c3_d         len_d;
  c3_d         cut_d;                       //  bytes per write, or 0
  c3_o         end_o;                       //  close when written
} _weir_feed;

static c3_o
_weir_test_poke(void* ptr_v, ur_font_t* fon_u)
{
  _weir_test* tes_u = ptr_v;

  if ( tes_u->nay_h ) {
    tes_u->nay_h--;
    u3_newt_weir_wake(&tes_u->wir_u);
    return c3n;
  }

  u3z(tes_u->las);
  tes_u->las = u3_none;

  if ( c3n == tes_u->raw_o ) {
    tes_u->las = u3s_cue_xeno_font(tes_u->sil_u, fon_u);
  }

  tes_u->got_h++;
  return c3y;
}

static void
_weir_test_bail(void* ptr_v, ssize_t err_i, const c3_c* err_c)
{
  _weir_test* tes_u = ptr_v;

  tes_u->bal_h++;
  tes_u->err_i = err_i;
  uv_close((uv_handle_t*)&tes_u->wir_u.pyp_u, 0);
  uv_close((uv_handle_t*)&tes_u->wir_u.tim_u, 0);
}

static void
_weir_feed_run(void* ptr_v)
{
  _weir_feed* fed_u = ptr_v;
  c3_d        off_d = 0;

  while ( off_d < fed_u->len_d ) {
    c3_d     cut_d = fed_u->len_d - off_d;
    uv_buf_t buf_u;
    uv_fs_t  req_u;
    c3_i     ret_i;

    if ( fed_u->cut_d && (cut_d > fed_u->cut_d) ) {
      cut_d = fed_u->cut_d;
    }

    buf_u = uv_buf_init((c3_c*)fed_u->buf_y + off_d, cut_d);
    ret_i = uv_fs_write(0, &req_u, fed_u->fid_i, &buf_u, 1, -1, 0);
    uv_fs_req_cleanup(&req_u);

    if ( ret_i <= 0 ) {
      fprintf(stderr, "weir feed: write failed\n");
      exit(1);
    }

    off_d += (c3_d)ret_i;

    //  let the reader see the cut
    //
    if ( fed_u->cut_d ) {
      uv_sleep(1);
    }
  }

  if ( c3y == fed_u->end_o ) {
    uv_fs_t req_u;
    uv_fs_close(0, &req_u, fed_u->fid_i, 0);
    uv_fs_req_cleanup(&req_u);
  }
}

/* _weir_run(): feed [len_d] bytes at [buf_y] through a pipe to a weir.
*/
static void
_weir_run(_weir_test* tes_u, c3_y* buf_y, c3_d len_d, c3_d cut_d, c3_h nay_h)
{
  uv_loop_t   lup_u;
  uv_file     fid_i[2];
  uv_thread_t thr_u;
  _weir_feed  fed_u = { .buf_y = buf_y, .len_d = len_d,
                        .cut_d = cut_d, .end_o = c3y };
  c3_o        raw_o = tes_u->raw_o;

  memset(tes_u, 0, sizeof(*tes_u));
  tes_u->raw_o = raw_o;
  tes_u->nay_h = nay_h;
  tes_u->las   = u3_none;
  tes_u->sil_u = u3s_cue_xeno_init();

  uv_loop_init(&lup_u);

  if ( uv_pipe(fid_i, 0, 0) ) {
    fprintf(stderr, "weir: pipe failed\n");
    exit(1);
  }

  fed_u.fid_i = fid_i[1];

  uv_pipe_init(&lup_u, &tes_u->wir_u.pyp_u, 0);
  uv_pipe_open(&tes_u->wir_u.pyp_u, fid_i[0]);

  tes_u->wir_u.ptr_v = tes_u;
  tes_u->wir_u.pok_f = _weir_test_poke;
  tes_u->wir_u.bal_f = _weir_test_bail;

  uv_thread_create(&thr_u, _weir_feed_run, &fed_u);
  u3_newt_weir_read(&tes_u->wir_u);

  //  ends with the bail at the end of the stream
  //
  uv_run(&lup_u, UV_RUN_DEFAULT);
  uv_thread_join(&thr_u);
  uv_loop_close(&lup_u);

  c3_free(tes_u->wir_u.buf_y);
  u3s_cue_xeno_done(tes_u->sil_u);
}

/* _weir_frame(): append a frame holding [mat] to [buf_y].
*/
static c3_y*
_weir_frame(c3_y* buf_y, c3_d* len_d, u3_atom mat)
{
  c3_d  fam_d;
  c3_y* fam_y = _newt_encode(mat, &fam_d);

  buf_y = c3_realloc(buf_y, *len_d + fam_d);
  memcpy(buf_y + *len_d, fam_y, fam_d);
  *len_d += fam_d;
  c3_free(fam_y);
  return buf_y;
}

static void
_weir_want(_weir_test* tes_u, const c3_c* cap_c,
           c3_h got_h, ssize_t err_i, u3_weak las)
{
  if (  (got_h != tes_u->got_h)
     || (1     != tes_u->bal_h)
     || (err_i != tes_u->err_i)
     || (  (u3_none != las)
        && (  (u3_none == tes_u->las)
           || (c3n == u3r_sing(las, tes_u->las)) ) ) )
  {
    fprintf(stderr, "newt weir fail (%s): %u frames, %u bails, error %ld\n",
                    cap_c, tes_u->got_h, tes_u->bal_h, (long)tes_u->err_i);
    exit(1);
  }

  u3z(tes_u->las);
  u3z(las);
}

/* _test_newt_weir(): frames read through a pipe
*/
static void
_test_newt_weir(void)
{
  _weir_test tes_u = { .raw_o = c3n };
  u3_noun     smol = u3nt(1, 2, 3);
  u3_noun     vast;
  c3_d       cut_d[] = { 0, 1, 3, 5, 7, 4096, 65536, 65541, 100000 };

  //  bytes past the buffer, that don't compress into backreferences
  //
  {
    c3_h  len_h = 150000;
    c3_y* byt_y = c3_malloc(len_h);
    c3_h  i_h, sed_h = 0x2545f491;

    for ( i_h = 0; i_h < len_h; i_h++ ) {
      sed_h ^= sed_h << 13; sed_h ^= sed_h >> 17; sed_h ^= sed_h << 5;
      byt_y[i_h] = (c3_y)sed_h;
    }
    vast = u3nc(u3i_bytes(len_h, byt_y), u3k(smol));
    c3_free(byt_y);
  }

  for ( c3_h i_h = 0; i_h < (sizeof(cut_d) / sizeof(*cut_d)); i_h++ ) {
    c3_c cap_c[64];

    //  small frames, however the pipe cuts them; some declined first
    //
    {
      c3_y* buf_y = 0;
      c3_d  len_d = 0;

      for ( c3_h j_h = 0; j_h < 40; j_h++ ) {
        buf_y = _weir_frame(buf_y, &len_d, u3ke_jam(u3nc(j_h, u3k(smol))));
      }
      buf_y = _weir_frame(buf_y, &len_d, u3ke_jam(u3k(smol)));

      {
        _weir_run(&tes_u, buf_y, len_d, cut_d[i_h], 3);
        snprintf(cap_c, sizeof(cap_c), "smol, cut %" PRIu64, cut_d[i_h]);
        _weir_want(&tes_u, cap_c, 41, UV_EOF, u3k(smol));
      }
      c3_free(buf_y);
    }

    //  a small frame, a frame past the buffer, a small one
    //
    if ( !cut_d[i_h] || (cut_d[i_h] >= 4096) ) {
      c3_y* buf_y = 0;
      c3_d  len_d = 0;

      buf_y = _weir_frame(buf_y, &len_d, u3ke_jam(u3k(smol)));
      buf_y = _weir_frame(buf_y, &len_d, u3ke_jam(u3k(vast)));

      //  the stream ends with the large frame
      //
      _weir_run(&tes_u, buf_y, len_d, cut_d[i_h], 1);
      snprintf(cap_c, sizeof(cap_c), "vast, cut %" PRIu64, cut_d[i_h]);
      _weir_want(&tes_u, cap_c, 2, UV_EOF, u3k(vast));

      buf_y = _weir_frame(buf_y, &len_d, u3ke_jam(u3k(smol)));

      _weir_run(&tes_u, buf_y, len_d, cut_d[i_h], 0);
      snprintf(cap_c, sizeof(cap_c), "vast smol, cut %" PRIu64, cut_d[i_h]);
      _weir_want(&tes_u, cap_c, 3, UV_EOF, u3k(smol));

      //  a consumer that reads none of it leaves the stream in step
      //
      tes_u.raw_o = c3y;
      _weir_run(&tes_u, buf_y, len_d, cut_d[i_h], 0);
      snprintf(cap_c, sizeof(cap_c), "unread, cut %" PRIu64, cut_d[i_h]);
      _weir_want(&tes_u, cap_c, 3, UV_EOF, u3_none);
      tes_u.raw_o = c3n;

      //  the stream ends inside the large frame: served, and then
      //  reported as the end; its noun is refused
      //
      _weir_run(&tes_u, buf_y, len_d - 70000, cut_d[i_h], 0);
      snprintf(cap_c, sizeof(cap_c), "torn, cut %" PRIu64, cut_d[i_h]);

      if ( u3_none != tes_u.las ) {
        fprintf(stderr, "newt weir fail (%s): torn frame cued\n", cap_c);
        exit(1);
      }
      _weir_want(&tes_u, cap_c, 2, UV_EOF, u3_none);

      c3_free(buf_y);
    }
  }

  //  a bad version byte, and a zero length, after a good frame
  //
  for ( c3_h i_h = 0; i_h < 2; i_h++ ) {
    c3_y* buf_y = 0;
    c3_d  len_d = 0, bad_d;

    buf_y = _weir_frame(buf_y, &len_d, u3ke_jam(u3k(smol)));
    bad_d = len_d;
    buf_y = _weir_frame(buf_y, &len_d, u3ke_jam(u3k(smol)));

    if ( i_h ) {
      buf_y[bad_d] = 1;
    }
    else {
      memset(buf_y + bad_d + 1, 0, 4);
    }

    _weir_run(&tes_u, buf_y, len_d, 0, 0);
    _weir_want(&tes_u, i_h ? "sick vers" : "zero mess", 1, -1, u3k(smol));
    c3_free(buf_y);
  }

  u3z(smol);
  u3z(vast);
}

/* main(): run all test cases.
*/
int
main(int argc, char* argv[])
{
  _setup();

  _test_newt_smol();
  _test_newt_vast();
  _test_newt_head_rift();
  _test_newt_zero_mess();
  _test_newt_sick_vers();
  _test_newt_vast_size();
  _test_newt_size_edge();
  _test_newt_weir();

  //  GC, failing on a leak
  //
  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();

  fprintf(stderr, "test_newt: ok\n");

  return 0;
}
