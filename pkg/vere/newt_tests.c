/// @file

#include "noun.h"
#include "vere.h"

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

/* the cap: messages a frame can't carry
*/
typedef struct _cap_test {
  c3_w    bal_w;                        //  bails
  ssize_t err_i;                        //  last bail's code
} _cap_test;

static void
_cap_test_bail(void* ptr_v, ssize_t err_i, const c3_c* err_c)
{
  _cap_test* tes_u = ptr_v;
  tes_u->bal_w++;
  tes_u->err_i = err_i;
}

/* _cap_read(): read exactly [len_w] bytes from [fid_i].
*/
static void
_cap_read(uv_file fid_i, c3_y* buf_y, c3_w len_w)
{
  c3_w has_w = 0;

  while ( has_w < len_w ) {
    uv_fs_t  req_u;
    uv_buf_t buf_u = uv_buf_init((c3_c*)buf_y + has_w, len_w - has_w);
    ssize_t  red_i = uv_fs_read(0, &req_u, fid_i, &buf_u, 1, -1, 0);

    uv_fs_req_cleanup(&req_u);

    if ( 0 >= red_i ) {
      fprintf(stderr, "newt cap: read failed (%ld)\n", (long)red_i);
      exit(1);
    }
    has_w += red_i;
  }
}

static void
_test_newt_cap(void)
{
  //  the cap is the frame's: four bytes of length
  //
  u3_newt_max_set(0);

  if (  (c3y != u3_newt_fits(0xffffffffULL))
     || (c3n != u3_newt_fits(0x100000000ULL))
     || (0xffffffffULL != u3_newt_max()) )
  {
    fprintf(stderr, "newt cap: default cap wrong\n");
    exit(1);
  }

  u3_newt_max_set(100);

  if (  (c3y != u3_newt_fits(100))
     || (c3n != u3_newt_fits(101)) )
  {
    fprintf(stderr, "newt cap: lowered cap wrong\n");
    exit(1);
  }

  //  a goof: [%exit ~[leaf]]
  //
  {
    u3_noun gof = u3_newt_goof("test", 101);
    u3_noun mot, tan, tac;

    if (  (c3n == u3r_cell(gof, &mot, &tan))
       || (c3__exit != mot)
       || (c3n == u3r_cell(tan, &tac, 0))
       || (u3_nul != u3t(tan))
       || (c3__leaf != u3h(tac)) )
    {
      fprintf(stderr, "newt cap: goof malformed\n");
      exit(1);
    }

    u3z(gof);
  }

  //  a message past the cap is refused and the stream bails, without
  //  writing anything: the next frame is read whole
  //
  {
    uv_loop_t  lup_u;
    uv_file    fid_i[2];
    u3_mojo    moj_u;
    _cap_test  tes_u = {0};
    c3_y       red_y[105];
    c3_y*      byt_y;

    uv_loop_init(&lup_u);

    if ( uv_pipe(fid_i, 0, 0) ) {
      fprintf(stderr, "newt cap: pipe failed\n");
      exit(1);
    }

    memset(&moj_u, 0, sizeof(moj_u));
    uv_pipe_init(&lup_u, &moj_u.pyp_u, 0);
    uv_pipe_open(&moj_u.pyp_u, fid_i[1]);
    moj_u.ptr_v = &tes_u;
    moj_u.bal_f = _cap_test_bail;

    if (  (c3n != u3_newt_send(&moj_u, 101, c3_calloc(101)))
       || (1 != tes_u.bal_w)
       || (UV_E2BIG != tes_u.err_i) )
    {
      fprintf(stderr, "newt cap: lowered cap not enforced\n");
      exit(1);
    }

    //  past four bytes of length: the buffer is never read
    //
    u3_newt_max_set(0);

    if (  (c3n != u3_newt_send(&moj_u, 0x100000000ULL, c3_calloc(1)))
       || (2 != tes_u.bal_w)
       || (UV_E2BIG != tes_u.err_i) )
    {
      fprintf(stderr, "newt cap: frame cap not enforced\n");
      exit(1);
    }

    byt_y = c3_malloc(100);
    memset(byt_y, 0xab, 100);

    if ( c3y != u3_newt_send(&moj_u, 100, byt_y) ) {
      fprintf(stderr, "newt cap: send failed\n");
      exit(1);
    }

    uv_run(&lup_u, UV_RUN_DEFAULT);
    _cap_read(fid_i[0], red_y, sizeof(red_y));

    if (  (0 != red_y[0]) || (100 != red_y[1]) || (0 != red_y[2])
       || (0 != red_y[3]) || (0 != red_y[4])
       || (0xab != red_y[5]) || (0xab != red_y[104])
       || (2 != tes_u.bal_w) )
    {
      fprintf(stderr, "newt cap: stream wrong after a refusal\n");
      exit(1);
    }

    uv_close((uv_handle_t*)&moj_u.pyp_u, 0);
    uv_run(&lup_u, UV_RUN_DEFAULT);

    //  a write refused at once (the read end isn't writable) fails and
    //  bails the stream, the buffer freed once
    //
    {
      u3_mojo   rid_u;
      _cap_test sat_u = {0};

      memset(&rid_u, 0, sizeof(rid_u));
      uv_pipe_init(&lup_u, &rid_u.pyp_u, 0);
      uv_pipe_open(&rid_u.pyp_u, fid_i[0]);
      rid_u.ptr_v = &sat_u;
      rid_u.bal_f = _cap_test_bail;

      if (  (c3n != u3_newt_send(&rid_u, 100, c3_calloc(100)))
         || (1 != sat_u.bal_w) )
      {
        fprintf(stderr, "newt cap: refused write not reported\n");
        exit(1);
      }

      uv_close((uv_handle_t*)&rid_u.pyp_u, 0);
      uv_run(&lup_u, UV_RUN_DEFAULT);
    }

    uv_loop_close(&lup_u);
  }
}

/* _test_newt_pieces(): a message longer than one write goes out in
**                       pieces, and arrives as one frame.
*/
static void
_test_newt_pieces(void)
{
  c3_w siz_w[] = { 0, 1, 6, 7, 8, 100, 1000 };

  u3_newt_max_set(0);
  u3_newt_cut_set(7);

  for ( c3_w i_w = 0; i_w < (sizeof(siz_w) / sizeof(*siz_w)); i_w++ ) {
    c3_w       len_w = siz_w[i_w];
    uv_loop_t  lup_u;
    uv_file    fid_i[2];
    u3_mojo    moj_u;
    _cap_test  tes_u = {0};
    c3_y*      red_y = c3_malloc(len_w + 5);
    c3_y*      byt_y = c3_malloc((len_w ? len_w : 1));

    for ( c3_w j_w = 0; j_w < len_w; j_w++ ) {
      byt_y[j_w] = (c3_y)(j_w * 31 + 1);
    }

    uv_loop_init(&lup_u);

    if ( uv_pipe(fid_i, 0, 0) ) {
      fprintf(stderr, "newt pieces: pipe failed\n");
      exit(1);
    }

    memset(&moj_u, 0, sizeof(moj_u));
    uv_pipe_init(&lup_u, &moj_u.pyp_u, 0);
    uv_pipe_open(&moj_u.pyp_u, fid_i[1]);
    moj_u.ptr_v = &tes_u;
    moj_u.bal_f = _cap_test_bail;

    if ( c3y != u3_newt_send(&moj_u, len_w, byt_y) ) {
      fprintf(stderr, "newt pieces: send failed (%u)\n", (unsigned)len_w);
      exit(1);
    }

    uv_run(&lup_u, UV_RUN_DEFAULT);
    _cap_read(fid_i[0], red_y, len_w + 5);

    if (  (0 != red_y[0])
       || (( len_w        & 0xff) != red_y[1])
       || (((len_w >>  8) & 0xff) != red_y[2])
       || (0 != red_y[3]) || (0 != red_y[4])
       || (0 != tes_u.bal_w) )
    {
      fprintf(stderr, "newt pieces: header wrong (%u)\n", (unsigned)len_w);
      exit(1);
    }

    for ( c3_w j_w = 0; j_w < len_w; j_w++ ) {
      if ( red_y[5 + j_w] != (c3_y)(j_w * 31 + 1) ) {
        fprintf(stderr, "newt pieces: byte %u of %u wrong\n",
                        (unsigned)j_w, (unsigned)len_w);
        exit(1);
      }
    }

    uv_close((uv_handle_t*)&moj_u.pyp_u, 0);
    uv_run(&lup_u, UV_RUN_DEFAULT);
    uv_loop_close(&lup_u);
    c3_free(red_y);
  }

  u3_newt_cut_set(0);
}

/* _file_test: state of the receiving end of _test_newt_file().
*/
typedef struct _file_test {
  c3_w  got_w;                          //  messages delivered
  c3_w  bad_w;                          //  messages that were wrong
  c3_w  bal_w;                          //  bails
  c3_d  len_d[3];                       //  lengths expected, in order
} _file_test;

static c3_y
_file_test_byte(c3_d len_d, c3_d i_d)
{
  return (c3_y)(i_d * 31 + len_d + 1);
}

static c3_y*
_file_test_mess(c3_d len_d)
{
  c3_y* byt_y = c3_malloc(len_d);

  for ( c3_d i_d = 0; i_d < len_d; i_d++ ) {
    byt_y[i_d] = _file_test_byte(len_d, i_d);
  }
  return byt_y;
}

static c3_o
_file_test_poke(void* ptr_v, c3_d len_d, c3_y* byt_y)
{
  _file_test* tes_u = ptr_v;

  if ( (3 <= tes_u->got_w) || (len_d != tes_u->len_d[tes_u->got_w]) ) {
    tes_u->bad_w++;
  }
  else {
    for ( c3_d i_d = 0; i_d < len_d; i_d++ ) {
      if ( byt_y[i_d] != _file_test_byte(len_d, i_d) ) {
        tes_u->bad_w++;
        break;
      }
    }
  }

  tes_u->got_w++;
  return c3y;
}

static void
_file_test_bail(void* ptr_v, ssize_t err_i, const c3_c* err_c)
{
  _file_test* tes_u = ptr_v;
  tes_u->bal_w++;
}

/* _test_newt_file(): an opted-in stream sends a message at or above the
**                    threshold as a file, and a smaller one in a frame.
*/
static void
_test_newt_file(void)
{
#ifndef U3_OS_windows
  c3_c  dir_c[1024];
  c3_c  pax_c[1100];
  c3_c* tmp_c = getenv("TMPDIR");

  snprintf(dir_c, sizeof(dir_c), "%s/newt-file-XXXXXX",
           (tmp_c && *tmp_c) ? tmp_c : "/tmp");

  if ( !mkdtemp(dir_c) ) {
    fprintf(stderr, "newt file: mkdtemp failed\n");
    exit(1);
  }

  u3_newt_file_set(64);

  //  on the wire: a small message is a plain frame, a large one is
  //  announced by a 17-byte frame once its file is complete
  //
  {
    uv_loop_t   lup_u;
    uv_file     fid_i[2];
    u3_mojo     moj_u;
    _cap_test   tes_u = {0};
    c3_y        red_y[5 + 63 + 17 + 17];
    struct stat buf_u;

    uv_loop_init(&lup_u);

    if ( uv_pipe(fid_i, 0, 0) ) {
      fprintf(stderr, "newt file: pipe failed\n");
      exit(1);
    }

    memset(&moj_u, 0, sizeof(moj_u));
    uv_pipe_init(&lup_u, &moj_u.pyp_u, 0);
    uv_pipe_open(&moj_u.pyp_u, fid_i[1]);
    moj_u.ptr_v = &tes_u;
    moj_u.bal_f = _cap_test_bail;
    u3_newt_mojo_file(&moj_u, dir_c, "king");

    if (  (c3y != u3_newt_send(&moj_u, 63, _file_test_mess(63)))
       || (c3y != u3_newt_send(&moj_u, 64, _file_test_mess(64)))
       || (c3y != u3_newt_send(&moj_u, 1000, _file_test_mess(1000))) )
    {
      fprintf(stderr, "newt file: send failed\n");
      exit(1);
    }

    //  the files are whole before the loop has written a byte
    //
    snprintf(pax_c, sizeof(pax_c), "%s/king-0", dir_c);
    if ( (0 != stat(pax_c, &buf_u)) || (64 != buf_u.st_size) ) {
      fprintf(stderr, "newt file: king-0 missing or short\n");
      exit(1);
    }
    snprintf(pax_c, sizeof(pax_c), "%s/king-1", dir_c);
    if ( (0 != stat(pax_c, &buf_u)) || (1000 != buf_u.st_size) ) {
      fprintf(stderr, "newt file: king-1 missing or short\n");
      exit(1);
    }

    uv_run(&lup_u, UV_RUN_DEFAULT);
    _cap_read(fid_i[0], red_y, sizeof(red_y));

    //  plain frame
    //
    if (  (0 != red_y[0]) || (63 != red_y[1])
       || (0 != red_y[2]) || (0 != red_y[3]) || (0 != red_y[4]) )
    {
      fprintf(stderr, "newt file: small message not a plain frame\n");
      exit(1);
    }
    for ( c3_w i_w = 0; i_w < 63; i_w++ ) {
      if ( red_y[5 + i_w] != _file_test_byte(63, i_w) ) {
        fprintf(stderr, "newt file: small message byte %u wrong\n",
                        (unsigned)i_w);
        exit(1);
      }
    }

    //  file frames: tag, length, sequence number
    //
    {
      c3_y* fam_y = red_y + 5 + 63;
      c3_y  one_y[17] = { 0x1, 64, 0, 0, 0, 0, 0, 0, 0,
                               0,  0, 0, 0, 0, 0, 0, 0 };
      c3_y  two_y[17] = { 0x1, 0xe8, 0x3, 0, 0, 0, 0, 0, 0,
                               1,    0,   0, 0, 0, 0, 0, 0 };

      if (  (0 != memcmp(fam_y, one_y, 17))
         || (0 != memcmp(fam_y + 17, two_y, 17))
         || (0 != tes_u.bal_w) )
      {
        fprintf(stderr, "newt file: file frame wrong\n");
        exit(1);
      }
    }

    //  the file holds the message
    //
    {
      c3_y  fil_y[1000];
      c3_i  fil_i = c3_open(pax_c, O_RDONLY, 0);

      if ( 0 > fil_i ) {
        fprintf(stderr, "newt file: open failed\n");
        exit(1);
      }
      _cap_read(fil_i, fil_y, 1000);
      close(fil_i);

      for ( c3_w i_w = 0; i_w < 1000; i_w++ ) {
        if ( fil_y[i_w] != _file_test_byte(1000, i_w) ) {
          fprintf(stderr, "newt file: file byte %u wrong\n", (unsigned)i_w);
          exit(1);
        }
      }
    }

    c3_unlink(pax_c);
    snprintf(pax_c, sizeof(pax_c), "%s/king-0", dir_c);
    c3_unlink(pax_c);

    uv_close((uv_handle_t*)&moj_u.pyp_u, 0);
    uv_run(&lup_u, UV_RUN_DEFAULT);
    uv_loop_close(&lup_u);
    close(fid_i[0]);
    c3_free(moj_u.fil_c);
  }

  //  end to end: opted-in mojo to opted-in moat through a pipe
  //
  {
    uv_loop_t   lup_u;
    uv_file     fid_i[2];
    u3_mojo     moj_u;
    u3_moat     mot_u;
    _file_test  tes_u = { .len_d = { 1000, 10, 64 } };
    struct stat buf_u;

    uv_loop_init(&lup_u);

    if ( uv_pipe(fid_i, 0, 0) ) {
      fprintf(stderr, "newt file: pipe failed\n");
      exit(1);
    }

    memset(&moj_u, 0, sizeof(moj_u));
    uv_pipe_init(&lup_u, &moj_u.pyp_u, 0);
    uv_pipe_open(&moj_u.pyp_u, fid_i[1]);
    moj_u.ptr_v = &tes_u;
    moj_u.bal_f = _file_test_bail;
    u3_newt_mojo_file(&moj_u, dir_c, "serf");

    memset(&mot_u, 0, sizeof(mot_u));
    uv_timer_init(&lup_u, &mot_u.tim_u);
    uv_pipe_init(&lup_u, &mot_u.pyp_u, 0);
    uv_pipe_open(&mot_u.pyp_u, fid_i[0]);
    mot_u.ptr_v = &tes_u;
    mot_u.pok_f = _file_test_poke;
    mot_u.bal_f = _file_test_bail;
    u3_newt_moat_file(&mot_u, dir_c, "serf");
    u3_newt_read(&mot_u);

    if (  (c3y != u3_newt_send(&moj_u, 1000, _file_test_mess(1000)))
       || (c3y != u3_newt_send(&moj_u, 10, _file_test_mess(10)))
       || (c3y != u3_newt_send(&moj_u, 64, _file_test_mess(64))) )
    {
      fprintf(stderr, "newt file: send failed\n");
      exit(1);
    }

    while ( (3 > tes_u.got_w) && !tes_u.bal_w ) {
      uv_run(&lup_u, UV_RUN_ONCE);
    }

    if ( (3 != tes_u.got_w) || tes_u.bad_w || tes_u.bal_w ) {
      fprintf(stderr, "newt file: delivery wrong (got %u, bad %u, bail %u)\n",
                      (unsigned)tes_u.got_w, (unsigned)tes_u.bad_w,
                      (unsigned)tes_u.bal_w);
      exit(1);
    }

    //  both files were sent, and are gone
    //
    if ( 2 != moj_u.seq_d ) {
      fprintf(stderr, "newt file: %u files sent, not 2\n",
                      (unsigned)moj_u.seq_d);
      exit(1);
    }
    for ( c3_w i_w = 0; i_w < 2; i_w++ ) {
      snprintf(pax_c, sizeof(pax_c), "%s/serf-%u", dir_c, (unsigned)i_w);
      if ( (0 == stat(pax_c, &buf_u)) || (ENOENT != errno) ) {
        fprintf(stderr, "newt file: %s still there\n", pax_c);
        exit(1);
      }
    }

    //  a frame that names a file that is not there fails the decode
    //
    {
      c3_y hed_y[17] = { 0x1, 64, 0, 0, 0, 0, 0, 0, 0,
                              9,  0, 0, 0, 0, 0, 0, 0 };

      fprintf(stderr, "newt file: expect an open failure:\n");
      if ( c3n != u3_newt_decode(&mot_u, hed_y, 17) ) {
        fprintf(stderr, "newt file: missing file accepted\n");
        exit(1);
      }
    }

    uv_read_stop((uv_stream_t*)&mot_u.pyp_u);
    uv_close((uv_handle_t*)&mot_u.pyp_u, 0);
    uv_close((uv_handle_t*)&mot_u.tim_u, 0);
    uv_close((uv_handle_t*)&moj_u.pyp_u, 0);
    uv_run(&lup_u, UV_RUN_DEFAULT);
    uv_loop_close(&lup_u);
    c3_free(moj_u.fil_c);
    c3_free(mot_u.fil_c);
  }

  //  a stream that has not opted in refuses the file frame
  //
  {
    u3_moat mot_u;
    c3_y    hed_y[17] = { 0x1, 64, 0, 0, 0, 0, 0, 0, 0,
                               0,  0, 0, 0, 0, 0, 0, 0 };

    memset(&mot_u, 0, sizeof(mot_u));

    if ( c3n != u3_newt_decode(&mot_u, hed_y, 17) ) {
      fprintf(stderr, "newt file: file frame accepted without opt-in\n");
      exit(1);
    }
  }

  //  the spool of a pier: made on request, and cleared of stale files
  //
  {
    c3_c* spo_c;
    c3_i  fil_i;

    snprintf(pax_c, sizeof(pax_c), "%s/.urb", dir_c);
    c3_mkdir(pax_c, 0700);

    if (  u3_newt_spool(dir_c, c3n)
       || !(spo_c = u3_newt_spool(dir_c, c3y)) )
    {
      fprintf(stderr, "newt file: spool not made on request only\n");
      exit(1);
    }

    snprintf(pax_c, sizeof(pax_c), "%s/king-7", spo_c);
    fil_i = c3_open(pax_c, O_WRONLY | O_CREAT, 0600);
    close(fil_i);
    c3_free(spo_c);

    if ( !(spo_c = u3_newt_spool(dir_c, c3n)) || (0 != access(pax_c, F_OK)) ) {
      fprintf(stderr, "newt file: spool cleared unasked\n");
      exit(1);
    }
    c3_free(spo_c);

    if ( !(spo_c = u3_newt_spool(dir_c, c3y)) || (0 == access(pax_c, F_OK)) ) {
      fprintf(stderr, "newt file: stale file not cleared\n");
      exit(1);
    }

    //  rmdir fails on a directory that is not empty
    //
    if ( 0 != c3_rmdir(spo_c) ) {
      fprintf(stderr, "newt file: spool not empty\n");
      exit(1);
    }
    c3_free(spo_c);

    snprintf(pax_c, sizeof(pax_c), "%s/.urb", dir_c);
    c3_rmdir(pax_c);
  }

  if ( 0 != c3_rmdir(dir_c) ) {
    fprintf(stderr, "newt file: files left in %s\n", dir_c);
    exit(1);
  }

  u3_newt_file_set(1ULL << 20);
#endif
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
  _test_newt_cap();
  _test_newt_pieces();
  _test_newt_file();

  //  GC, failing on a leak
  //
  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();

  fprintf(stderr, "test_newt: ok\n");

  return 0;
}
