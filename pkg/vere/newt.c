/// @file

/*
**  implements noun blob messages with trivial framing.
**
**  framing is 5 bytes long. first byte is a version tag; a
**  character that should never otherwise appear in a message
**  intended for urbit. right now we use 0x0. next 32 bits are
**  little-endian byte count. after that is the indicated number
**  of bytes, which are the +jam of a noun.
**
**  a message too long for 32 bits has the tag 0x1 and a 64-bit
**  count: 9 bytes of framing. nothing shorter is sent that way,
**  so a peer that never sees 4GB sees no difference.
**
**  a long message is received into a file, not into memory, and
**  read through a mapping (see _newt_spool_d).
**
**  the implementation is relatively inefficient and could
**  lose a few copies, mallocs, etc.
*/

#include "vere.h"

#include "noun.h"
#include "ur/ur.h"

/* _newt_mess_head(): await next msg header.
*/
static void
_newt_mess_head(u3_mess* mes_u)
{
  mes_u->sat_e = u3_mess_head;
  mes_u->hed_u.has_y = 0;
}

/* the length at which a message is received into a file.
**
**   U3_NEWT_SPOOL in the environment sets it (tests). read once; 0
**   until then.
*/
static c3_d _newt_spool_d;
static c3_d _newt_spool_n;

static c3_d
_newt_spool(void)
{
  if ( !_newt_spool_d ) {
    c3_c* pol_c = getenv("U3_NEWT_SPOOL");
    c3_d  pol_d = pol_c ? strtoull(pol_c, 0, 10) : 0;

    _newt_spool_d = pol_d ? pol_d : (1ULL << 26);
  }
  return _newt_spool_d;
}

/* _newt_tmp(): where a file goes with no pier to put it in, as in a
**   test: the system's temporary folder.
*/
static const c3_c*
_newt_tmp(void)
{
#ifdef U3_OS_windows
  const c3_c* dir_c = getenv("TEMP");

  if ( !dir_c ) dir_c = getenv("TMP");
  return dir_c ? dir_c : ".";
#else
  return "/tmp";
#endif
}

/* u3_newt_spool_set(): set the length at which a message is received
**   into a file (tests); 0 reads it again.
*/
void
u3_newt_spool_set(c3_d pol_d)
{
  _newt_spool_d = pol_d;
}

/* u3_newt_meat_free(): dispose a message.
*/
void
u3_newt_meat_free(u3_meat* met_u)
{
  if ( -1 != met_u->fid_i ) {
    if ( met_u->hun_y ) {
      munmap(met_u->hun_y, met_u->len_d);
    }
    close(met_u->fid_i);
    c3_unlink(met_u->pax_c);
    c3_free(met_u->pax_c);
  }
  c3_free(met_u);
}

/* _newt_meat_new(): a message of [len_d] bytes to receive: in memory,
**   or in a file if it's long (or if memory can't be had).
*/
static u3_meat*
_newt_meat_new(c3_d len_d)
{
  u3_meat* met_u;

  if ( len_d >= _newt_spool() ) {
    const c3_c* dir_c = u3_Host.dir_c ? u3_Host.dir_c : getenv("TMPDIR");
    size_t      siz_i;

    if ( !dir_c ) dir_c = _newt_tmp();

    met_u = c3_calloc(sizeof(*met_u));
    siz_i = strlen(dir_c) + 64;
    met_u->pax_c = c3_malloc(siz_i);
    snprintf(met_u->pax_c, siz_i, "%s/%snewt-%d-%" PRIu64,
             dir_c, u3_Host.dir_c ? ".urb/" : "",
             (c3_i)getpid(), ++_newt_spool_n);

    met_u->fid_i = c3_open(met_u->pax_c, O_RDWR | O_CREAT | O_TRUNC, 0600);

    if ( -1 == met_u->fid_i ) {
      fprintf(stderr, "newt: spool %s: %s\r\n",
                      met_u->pax_c, strerror(errno));
      c3_free(met_u->pax_c);
      c3_free(met_u);
      return 0;
    }
  }
  else {
    met_u = c3_malloc(len_d + sizeof(*met_u));
    met_u->fid_i = -1;
    met_u->pax_c = 0;
    met_u->hun_y = met_u->byt_y;
  }

  met_u->nex_u = 0;
  met_u->len_d = len_d;
  return met_u;
}

/* _newt_mess_tail(): await msg body.
*/
static c3_o
_newt_mess_tail(u3_mess* mes_u, c3_d len_d)
{
  u3_meat* met_u = _newt_meat_new(len_d);

  if ( !met_u ) {
    return c3n;
  }

  mes_u->sat_e = u3_mess_tail;
  mes_u->tal_u.has_d = 0;
  mes_u->tal_u.met_u = met_u;
  return c3y;
}

/* _newt_meat_plan(): enqueue complete msg.
*/
static void
_newt_meat_plan(u3_moat* mot_u, u3_meat* met_u)
{
  if ( mot_u->ent_u ) {
    mot_u->ent_u->nex_u = met_u;
    mot_u->ent_u = met_u;
  }
  else {
    mot_u->ent_u = mot_u->ext_u = met_u;
  }
}

static void
_newt_meat_next_cb(uv_timer_t* tim_u);

/* _newt_meat_poke(): deliver completed msg.
*/
static void
_newt_meat_poke(u3_moat* mot_u)
{
  u3_meat* met_u = mot_u->ext_u;

  if ( met_u ) {
    uv_timer_start(&mot_u->tim_u, _newt_meat_next_cb, 0, 0);

    if ( c3y == mot_u->pok_f(mot_u->ptr_v, met_u->len_d, met_u->hun_y) ) {
      mot_u->ext_u = met_u->nex_u;

      if ( !mot_u->ext_u ) {
        mot_u->ent_u = 0;
      }

      u3_newt_meat_free(met_u);
    }
  }
}

/* _newt_meat_next_cb(): handle next msg after timer.
*/
static void
_newt_meat_next_cb(uv_timer_t* tim_u)
{
  u3_moat* mot_u = tim_u->data;
  _newt_meat_poke(mot_u);
}

/* u3_newt_decode(): decode a (partial) length-prefixed byte buffer
*/
c3_o
u3_newt_decode(u3_moat* mot_u, c3_y* buf_y, c3_d len_d)
{
  u3_mess* mes_u = &mot_u->mes_u;

  while ( len_d ) {
    switch( mes_u->sat_e ) {

      //  read up to 5 bytes as needed
      //
      case u3_mess_head: {
        c3_y* hed_y = mes_u->hed_u.hed_y;
        c3_y  has_y = mes_u->hed_u.has_y;
        //  the tag, first, says how long the header is
        //
        c3_y  tag_y = has_y ? hed_y[0] : buf_y[0];
        c3_y  hed_w = ( 0x1 == tag_y ) ? 9 : 5;
        c3_y  ned_y = hed_w - has_y;
        c3_y  cop_y = c3_min(ned_y, len_d);

        memcpy(hed_y + has_y, buf_y, cop_y);
        buf_y += cop_y;
        len_d -= cop_y;
        ned_y -= cop_y;

        //  moar bytes needed, yield
        //
        if ( ned_y ) {
          mes_u->hed_u.has_y = (has_y + cop_y);
        }
        //  length known, allocate message
        //
        else {
          c3_d met_d = (((c3_d)hed_y[1]) <<  0)
                     | (((c3_d)hed_y[2]) <<  8)
                     | (((c3_d)hed_y[3]) << 16)
                     | (((c3_d)hed_y[4]) << 24);

          if ( 0x1 == hed_y[0] ) {
            met_d |= (((c3_d)hed_y[5]) << 32)
                  |  (((c3_d)hed_y[6]) << 40)
                  |  (((c3_d)hed_y[7]) << 48)
                  |  (((c3_d)hed_y[8]) << 56);
          }

          //  check for version tag and nonzero length
          //
          if ( (0x1 < hed_y[0]) || !met_d ) {
            return c3n;
          }

          //  await body
          //
          if ( c3n == _newt_mess_tail(mes_u, met_d) ) {
            return c3n;
          }
        }
      } break;

      case u3_mess_tail: {
        u3_meat* met_u = mes_u->tal_u.met_u;
        c3_d     has_d = mes_u->tal_u.has_d;
        c3_d     ned_d = met_u->len_d - has_d;
        c3_d     cop_d = c3_min(ned_d, len_d);

        if ( -1 == met_u->fid_i ) {
          memcpy(met_u->hun_y + has_d, buf_y, cop_d);
        }
        else {
          c3_d wit_d = 0;

          while ( wit_d < cop_d ) {
            ssize_t ret_i = pwrite(met_u->fid_i, buf_y + wit_d,
                                   cop_d - wit_d, has_d + wit_d);

            if ( ret_i < 0 ) {
              if ( EINTR == errno ) continue;
              fprintf(stderr, "newt: spool %s: %s\r\n",
                              met_u->pax_c, strerror(errno));
              return c3n;
            }
            wit_d += (c3_d)ret_i;
          }

          //  whole: read through a mapping from here on
          //
          if ( cop_d == ned_d ) {
            void* map_v = mmap(0, met_u->len_d, PROT_READ, MAP_SHARED,
                               met_u->fid_i, 0);

            if ( MAP_FAILED == map_v ) {
              fprintf(stderr, "newt: spool map %s: %s\r\n",
                              met_u->pax_c, strerror(errno));
              return c3n;
            }
            met_u->hun_y = map_v;
          }
        }
        buf_y += cop_d;
        len_d -= cop_d;
        ned_d -= cop_d;

        //  moar bytes needed, yield
        //
        if ( ned_d ) {
          mes_u->tal_u.has_d = (has_d + cop_d);
        }
        //  message completed, enqueue and await next header
        //
        else {
          _newt_meat_plan(mot_u, met_u);
          _newt_mess_head(mes_u);
        }
      } break;
    }
  }
  return c3y;
}

/* _newt_read_cb(): stream input callback.
*/
static void
_newt_read_cb(uv_stream_t*    str_u,
              ssize_t         len_i,
              const uv_buf_t* buf_u)
{
  u3_moat* mot_u = (void *)str_u;

  if ( 0 > len_i ) {
    c3_free(buf_u->base);
    uv_read_stop((uv_stream_t*)&mot_u->pyp_u);

    if ( UV_EOF != len_i ) {
      fprintf(stderr, "newt: read failed %s\r\n", uv_strerror(len_i));
    }

    mot_u->bal_f(mot_u->ptr_v, len_i, uv_strerror(len_i));
  }
  //  EAGAIN/EWOULDBLOCK
  //
  else if ( 0 == len_i ) {
    c3_free(buf_u->base);
  }
  else {
    if ( c3n == u3_newt_decode(mot_u, (c3_y*)buf_u->base, (c3_d)len_i) ) {
      mot_u->bal_f(mot_u->ptr_v, -1, "newt-decode");
    }

    c3_free(buf_u->base);
    _newt_meat_poke(mot_u);
  }
}

/* _newt_alloc(): libuv-style allocator.
*/
static void
_newt_alloc(uv_handle_t* had_u,
            size_t len_i,
            uv_buf_t* buf_u)
{
  //  XX pick an appropriate size
  //
  void* ptr_v = c3_malloc(len_i);

  *buf_u = uv_buf_init(ptr_v, len_i);
}

/* u3_newt_read(): start stream reading.
*/
void
u3_newt_read(u3_moat* mot_u)
{
  //  zero-initialize completed msg queue
  //
  mot_u->ent_u = mot_u->ext_u = 0;

  //  store pointer for libuv handle callback
  //
  mot_u->pyp_u.data = mot_u;
  mot_u->tim_u.data = mot_u;

  //  await next msg header
  //
  _newt_mess_head(&mot_u->mes_u);

  {
    c3_i sas_i;

    if ( 0 != (sas_i = uv_read_start((uv_stream_t*)&mot_u->pyp_u,
                                     _newt_alloc,
                                     _newt_read_cb)) )
    {
      fprintf(stderr, "newt: read failed %s\r\n", uv_strerror(sas_i));
      mot_u->bal_f(mot_u->ptr_v, sas_i, uv_strerror(sas_i));
    }
  }
}

/* _moat_stop_cb(): finalize stop/close input stream..
*/
static void
_moat_stop_cb(uv_handle_t* han_u)
{
  u3_moat* mot_u = han_u->data;
  mot_u->bal_f(mot_u->ptr_v, -1, "");
}

/* u3_newt_moat_stop(); newt stop/close input stream.
*/
void
u3_newt_moat_stop(u3_moat* mot_u, u3_moor_bail bal_f)
{
  mot_u->pyp_u.data = mot_u;

  if ( bal_f ) {
    mot_u->bal_f = bal_f;
  }

  uv_close((uv_handle_t*)&mot_u->pyp_u, _moat_stop_cb);
  uv_close((uv_handle_t*)&mot_u->tim_u, 0);

  //  dispose in-process message
  //
  if ( u3_mess_tail == mot_u->mes_u.sat_e ) {
    u3_newt_meat_free(mot_u->mes_u.tal_u.met_u);
    _newt_mess_head(&mot_u->mes_u);
  }

  //  dispose pending messages
  {
    u3_meat* met_u = mot_u->ext_u;
    u3_meat* nex_u;

    while ( met_u ) {
      nex_u = met_u->nex_u;
      u3_newt_meat_free(met_u);
      met_u = nex_u;
    }

    mot_u->ent_u = mot_u->ext_u = 0;
  }
}

/* u3_newt_moat_info(): status info as $mass.
*/
u3_noun
u3_newt_moat_info(u3_moat* mot_u)
{
  u3_meat*  met_u = mot_u->ext_u;
  c3_h      len_w = 0;

  while ( met_u ) {
    len_w++;
    met_u = met_u->nex_u;
  }
  return u3_pier_mass(
    c3__moat,
    u3i_list(u3_pier_mase("pending-inbound", u3i_half(len_w))));
}

/* u3_newt_moat_slog(); print status info.
*/
void
u3_newt_moat_slog(u3_moat* mot_u)
{
  u3_meat* met_u = mot_u->ext_u;
  c3_h     len_w = 0;

    while ( met_u ) {
      len_w++;
      met_u = met_u->nex_u;
    }

  if ( len_w ) {
    u3l_log("    newt: %u inbound ipc messages pending", len_w);
  }
}

/* n_req: write request for newt
*/
typedef struct _n_req {
  uv_write_t wri_u;
  u3_mojo*   moj_u;
  c3_y*      buf_y;         //  message, on its last piece only (else 0)
  c3_y       hed_y[9];
} n_req;

/* the most bytes handed to the stream in one write.
**
**   one write of 2GB or more fails outright on macos (EINVAL), and
**   is cut short on linux, so a larger message goes out in pieces.
**   u3_newt_cut_set() lowers it, to test that without a 2GB message.
*/
#define NEWT_CUT  (1ULL << 30)

static c3_d _newt_cut_d = NEWT_CUT;

/* u3_newt_cut_set(): lower the size of a written piece (tests); 0 resets.
*/
void
u3_newt_cut_set(c3_d cut_d)
{
  _newt_cut_d = ( cut_d && (cut_d < NEWT_CUT) ) ? cut_d : NEWT_CUT;
}

/* _newt_write_cb(): generic write callback.
*/
static void
_newt_write_cb(uv_write_t* wri_u, c3_i sas_i)
{
  n_req*   req_u = (n_req*)wri_u;
  u3_mojo* moj_u = req_u->moj_u;

  c3_free(req_u->buf_y);
  c3_free(req_u);

  if ( 0 != sas_i ) {
    if ( UV_ECANCELED == sas_i
         || uv_is_closing((uv_handle_t*)&moj_u->pyp_u))
      {
        fprintf(stderr, "newt: write canceled\r\n");
      }
    else {
      fprintf(stderr, "newt: write failed %s\r\n", uv_strerror(sas_i));
      moj_u->bal_f(moj_u->ptr_v, sas_i, uv_strerror(sas_i));
    }
  }
}

/* n_fil: a message sent from a file, a piece at a time: each piece is
**   read and written when the one before it has gone, so the message is
**   never held whole.
*/
typedef struct _n_fil {
  uv_write_t wri_u;
  u3_mojo*   moj_u;
  c3_i       fid_i;         //  the file
  c3_c*      pax_c;         //  its path, to delete
  c3_d       len_d;         //  the message's length
  c3_d       off_d;         //  bytes handed to the stream
  c3_y*      buf_y;         //  the piece under way
  c3_y       hed_y[9];
  struct _n_fil*  nex_u;    //  the next under way, on any stream
  struct _n_wait* ext_u;    //  messages for this stream, waiting their
  struct _n_wait* ent_u;    //    turn after this one
  void     (*don_f)(void*); //  called when it has all gone out, or 0
  void*      don_v;
} n_fil;

/* n_wait: a message that waits for one sent from a file to finish, so
**   that it isn't written between its pieces: a noun, or bytes.
*/
typedef struct _n_wait {
  struct _n_wait* nex_u;
  u3_weak         nun;      //  the noun (ours), or u3_none
  c3_d            len_d;    //  else bytes
  c3_y*           byt_y;
} n_wait;

#define _newt_fil_d  (1ULL << 22)

static n_fil* _newt_fil_u;  //  messages being sent from files

/* _newt_fil_find(): the message being sent from a file on [moj_u].
*/
static n_fil*
_newt_fil_find(u3_mojo* moj_u)
{
  n_fil* fil_u;

  for ( fil_u = _newt_fil_u; fil_u; fil_u = fil_u->nex_u ) {
    if ( fil_u->moj_u == moj_u ) {
      break;
    }
  }
  return fil_u;
}

/* _newt_fil_wait(): a message waits behind [fil_u].
*/
static void
_newt_fil_wait(n_fil* fil_u, u3_weak nun, c3_d len_d, c3_y* byt_y)
{
  n_wait* wai_u = c3_calloc(sizeof(*wai_u));

  wai_u->nun   = nun;
  wai_u->len_d = len_d;
  wai_u->byt_y = byt_y;

  if ( fil_u->ent_u ) {
    fil_u->ent_u->nex_u = wai_u;
  }
  else {
    fil_u->ext_u = wai_u;
  }
  fil_u->ent_u = wai_u;
}

/* _newt_fil_free(): [fil_u] is over: if it went out whole ([don_t]),
**   what waited behind it is sent, in order; else it's dropped.
*/
static void
_newt_fil_free(n_fil* fil_u, c3_t don_t)
{
  u3_mojo* moj_u = fil_u->moj_u;
  n_wait*  wai_u = fil_u->ext_u;
  void   (*don_f)(void*) = fil_u->don_f;
  void*    don_v = fil_u->don_v;
  n_fil**  pre_u;

  for ( pre_u = &_newt_fil_u; *pre_u; pre_u = &(*pre_u)->nex_u ) {
    if ( *pre_u == fil_u ) {
      *pre_u = fil_u->nex_u;
      break;
    }
  }

  if ( -1 != fil_u->fid_i ) {
    close(fil_u->fid_i);
    c3_unlink(fil_u->pax_c);
  }
  c3_free(fil_u->pax_c);
  c3_free(fil_u->buf_y);
  c3_free(fil_u);

  while ( wai_u ) {
    n_wait* nex_u = wai_u->nex_u;

    if ( !don_t ) {
      if ( u3_none != wai_u->nun ) u3z(wai_u->nun);
      c3_free(wai_u->byt_y);
    }
    //  one that's sent from a file itself takes the rest to wait
    //
    else if ( u3_none != wai_u->nun ) {
      u3_newt_send_noun(moj_u, wai_u->nun);
    }
    else {
      u3_newt_send(moj_u, wai_u->len_d, wai_u->byt_y);
    }
    c3_free(wai_u);
    wai_u = nex_u;
  }

  if ( don_t && don_f ) {
    don_f(don_v);
  }
}

/* u3_newt_busy(): c3y if a message is going out from a file on [moj_u].
*/
c3_o
u3_newt_busy(u3_mojo* moj_u)
{
  return __( 0 != _newt_fil_find(moj_u) );
}

/* u3_newt_cue(): cue the message being delivered by [mot_u], [len_d]
**   bytes at [byt_y], with [sil_u]. one that was received into a file
**   is read from the file, a piece at a time, not through its mapping:
**   it's never in memory whole.
*/
u3_weak
u3_newt_cue(u3_moat* mot_u, u3_cue_xeno* sil_u, c3_d len_d, c3_y* byt_y)
{
  u3_meat* met_u = mot_u->ext_u;

  if ( met_u && (met_u->hun_y == byt_y) && (-1 != met_u->fid_i) ) {
    c3_w      buf_w = 1 << 20;
    c3_y*     buf_y = c3_malloc(buf_w);
    ur_font_t fon_u;
    u3_weak   pro;

    if ( 0 != lseek(met_u->fid_i, 0, SEEK_SET) ) {
      c3_free(buf_y);
      return u3_none;
    }

    ur_font_fd_len(&fon_u, met_u->fid_i, buf_y, buf_w, len_d);
    pro = u3s_cue_xeno_font(sil_u, &fon_u);
    c3_free(buf_y);
    return pro;
  }

  return u3s_cue_xeno_with(sil_u, len_d, byt_y);
}

static void
_newt_fil_cb(uv_write_t* wri_u, c3_i sas_i);

/* _newt_fil_next(): write the next piece, with the header before the
**   first.
*/
static void
_newt_fil_next(n_fil* fil_u)
{
  u3_mojo* moj_u = fil_u->moj_u;
  c3_d     cut_d = c3_min(fil_u->len_d - fil_u->off_d, _newt_fil_d);
  c3_d     got_d = 0;
  uv_buf_t buf_u[2];
  c3_h     num_h = 0;
  c3_i     sas_i;

  while ( got_d < cut_d ) {
    ssize_t ret_i = pread(fil_u->fid_i, fil_u->buf_y + got_d, cut_d - got_d,
                          fil_u->off_d + got_d);

    if ( ret_i <= 0 ) {
      if ( (ret_i < 0) && (EINTR == errno) ) continue;
      fprintf(stderr, "newt: read %s failed\r\n", fil_u->pax_c);
      _newt_fil_free(fil_u, 0);
      moj_u->bal_f(moj_u->ptr_v, UV_EIO, "message file read failed");
      return;
    }
    got_d += (c3_d)ret_i;
  }

  if ( !fil_u->off_d ) {
    c3_t wyd_t = ( fil_u->len_d > 0xffffffffULL );
    c3_w i_w;

    fil_u->hed_y[0] = wyd_t ? 0x1 : 0x0;

    for ( i_w = 0; i_w < 8; i_w++ ) {
      fil_u->hed_y[1 + i_w] = (fil_u->len_d >> (8 * i_w)) & 0xff;
    }
    buf_u[num_h++] = uv_buf_init((c3_c*)fil_u->hed_y, wyd_t ? 9 : 5);
  }

  buf_u[num_h++] = uv_buf_init((c3_c*)fil_u->buf_y, cut_d);
  fil_u->off_d  += cut_d;

  if ( 0 != (sas_i = uv_write(&fil_u->wri_u, (uv_stream_t*)&moj_u->pyp_u,
                              buf_u, num_h, _newt_fil_cb)) )
  {
    fprintf(stderr, "newt: write failed %s\r\n", uv_strerror(sas_i));
    _newt_fil_free(fil_u, 0);
    moj_u->bal_f(moj_u->ptr_v, sas_i, uv_strerror(sas_i));
  }
}

static void
_newt_fil_cb(uv_write_t* wri_u, c3_i sas_i)
{
  n_fil*   fil_u = (n_fil*)wri_u;
  u3_mojo* moj_u = fil_u->moj_u;

  if ( 0 != sas_i ) {
    _newt_fil_free(fil_u, 0);

    if (  (UV_ECANCELED == sas_i)
       || uv_is_closing((uv_handle_t*)&moj_u->pyp_u) )
    {
      fprintf(stderr, "newt: write canceled\r\n");
    }
    else {
      fprintf(stderr, "newt: write failed %s\r\n", uv_strerror(sas_i));
      moj_u->bal_f(moj_u->ptr_v, sas_i, uv_strerror(sas_i));
    }
  }
  else if ( fil_u->off_d < fil_u->len_d ) {
    _newt_fil_next(fil_u);
  }
  else {
    _newt_fil_free(fil_u, 1);
  }
}

/* u3_newt_send_noun(): jam [nun] by pointer and write it to the stream;
**   yes if queued. a long jam goes by way of a file, a piece at a time,
**   and is never held whole. TRANSFER [nun].
**   a message for a stream that has one going out from a file waits
**   for it to finish.
*/
c3_o
u3_newt_send_noun(u3_mojo* moj_u, u3_noun nun)
{
  return u3_newt_send_noun_with(moj_u, nun, 0, 0);
}

/* u3_newt_send_noun_with(): the same; if the message goes by way of a
**   file, [don_f] is called with [don_v] once all of it has gone out.
*/
c3_o
u3_newt_send_noun_with(u3_mojo* moj_u,
                       u3_noun  nun,
                       void   (*don_f)(void*),
                       void*    don_v)
{
  {
    n_fil* fil_u = _newt_fil_find(moj_u);

    if ( fil_u ) {
      _newt_fil_wait(fil_u, nun, 0, 0);
      return c3y;
    }
  }

  if ( c3n == u3s_long(nun, _newt_spool(), 1 << 16) ) {
    c3_y* byt_y;
    c3_d  len_d;

    u3s_ram_xeno(nun, &len_d, &byt_y);
    u3z(nun);
    return u3_newt_send(moj_u, len_d, byt_y);
  }

  {
    const c3_c* dir_c = u3_Host.dir_c ? u3_Host.dir_c : getenv("TMPDIR");
    n_fil*      fil_u = c3_calloc(sizeof(*fil_u));
    size_t      siz_i;
    c3_o        ret_o;

    if ( !dir_c ) dir_c = _newt_tmp();

    siz_i = strlen(dir_c) + 64;
    fil_u->moj_u = moj_u;
    fil_u->pax_c = c3_malloc(siz_i);
    snprintf(fil_u->pax_c, siz_i, "%s/%snewt-%d-%" PRIu64,
             dir_c, u3_Host.dir_c ? ".urb/" : "",
             (c3_i)getpid(), ++_newt_spool_n);
    fil_u->fid_i = c3_open(fil_u->pax_c, O_RDWR | O_CREAT | O_TRUNC, 0600);
    fil_u->buf_y = c3_malloc(_newt_fil_d);

    ret_o = ( -1 == fil_u->fid_i )
            ? c3n
            : u3s_ram_xeno_fd(nun, fil_u->fid_i, &fil_u->len_d);
    u3z(nun);

    if (  (c3n == ret_o)
       || (c3n == u3_newt_fits(fil_u->len_d))
       || uv_is_closing((uv_handle_t*)&moj_u->pyp_u) )
    {
      fprintf(stderr, "newt: message could not be sent from %s\r\n",
                      fil_u->pax_c);
      _newt_fil_free(fil_u, 0);
      moj_u->bal_f(moj_u->ptr_v, UV_EIO, "message could not be sent");
      return c3n;
    }

    fil_u->don_f = don_f;
    fil_u->don_v = don_v;
    fil_u->nex_u = _newt_fil_u;
    _newt_fil_u  = fil_u;

    _newt_fil_next(fil_u);
    return c3y;
  }
}

/* _mojo_stop_cb(): finalize stop/close output stream..
*/
static void
_mojo_stop_cb(uv_handle_t* han_u)
{
  u3_mojo* moj_u = han_u->data;
  moj_u->bal_f(moj_u->ptr_v, -1, "");
}

/* u3_newt_mojo_stop(); newt stop/close output stream.
*/
void
u3_newt_mojo_stop(u3_mojo* moj_u, u3_moor_bail bal_f)
{
  moj_u->pyp_u.data = moj_u;

  if ( bal_f ) {
    moj_u->bal_f = bal_f;
  }

  uv_close((uv_handle_t*)&moj_u->pyp_u, _mojo_stop_cb);
}

/* the largest message a frame carries: its length is eight bytes, and
** a jam's length in bits is 64 bits.
**
**   U3_NEWT_MAX in the environment lowers it, to test what happens
**   past it without a 4 GB message. read once; 0 until then.
*/
#define _newt_top  (1ULL << 60)

static c3_d _newt_max_d;

/* u3_newt_max(): the largest message a frame carries.
*/
c3_d
u3_newt_max(void)
{
  if ( !_newt_max_d ) {
    c3_c* max_c = getenv("U3_NEWT_MAX");
    c3_d  max_d = max_c ? strtoull(max_c, 0, 10) : 0;

    _newt_max_d = ( max_d && (max_d < _newt_top) )
                  ? max_d
                  : _newt_top;
  }

  return _newt_max_d;
}

/* u3_newt_max_set(): lower the cap (tests); 0 reads it again.
*/
void
u3_newt_max_set(c3_d max_d)
{
  _newt_max_d = c3_min(max_d, _newt_top);
}

/* u3_newt_fits(): yes if a frame can carry [len_d] bytes.
*/
c3_o
u3_newt_fits(c3_d len_d)
{
  return __( len_d <= u3_newt_max() );
}

/* u3_newt_goof(): a goof for a message too large to send ([len_d]
**                 0 if not known).
*/
u3_noun
u3_newt_goof(const c3_c* wat_c, c3_d len_d)
{
  c3_c txt_c[128];

  if ( len_d ) {
    snprintf(txt_c, sizeof(txt_c),
             "%s too large to send: %" PRIc3_d " bytes, past the cap of %"
             PRIc3_d, wat_c, len_d, u3_newt_max());
  }
  else {
    snprintf(txt_c, sizeof(txt_c),
             "%s too large to send: past the cap of %" PRIc3_d,
             wat_c, u3_newt_max());
  }

  return u3nc(c3__exit, u3nc(u3nc(c3__leaf, u3i_tape(txt_c)), u3_nul));
}

/* u3_newt_send(): write buffer to stream, yes if queued.
**
**   a message past the cap can't be framed: it is refused and the
**   stream bails, where the length used to be truncated and the
**   stream lost its framing. a caller that can fail more gently
**   checks u3_newt_fits() first.
*/
c3_o
u3_newt_send(u3_mojo* moj_u, c3_d len_d, c3_y* byt_y)
{
  n_req* req_u;

  //  a closing stream will never deliver this.
  //
  if ( uv_is_closing((uv_handle_t*)&moj_u->pyp_u) ) {
    c3_free(byt_y);
    return c3n;
  }

  //  behind a message going out from a file, wait
  //
  {
    n_fil* fil_u = _newt_fil_find(moj_u);

    if ( fil_u ) {
      _newt_fil_wait(fil_u, u3_none, len_d, byt_y);
      return c3y;
    }
  }

  if ( c3n == u3_newt_fits(len_d) ) {
    c3_free(byt_y);
    fprintf(stderr, "newt: message too large to send: %" PRIc3_d
                    " bytes, past the cap of %" PRIc3_d "\r\n",
                    len_d, u3_newt_max());
    moj_u->bal_f(moj_u->ptr_v, UV_E2BIG, "message too large to send");
    return c3n;
  }

  //  write the header with the first piece, and each further piece in a
  //  write of its own. the stream sends them in order. the message is
  //  freed by the callback of the last piece queued: on a failure, later
  //  pieces are canceled, and theirs still runs
  //
  {
    n_req* las_u = 0;
    c3_d   off_d = 0;

    do {
      c3_d     cut_d = c3_min(len_d - off_d, _newt_cut_d);
      uv_buf_t buf_u[2];
      c3_h     num_h = 0;
      c3_i     sas_i;

      req_u = c3_malloc(sizeof(*req_u));
      req_u->moj_u = moj_u;
      req_u->buf_y = 0;

      if ( !las_u ) {
        c3_t wyd_t = ( len_d > 0xffffffffULL );

        req_u->hed_y[0] = wyd_t ? 0x1 : 0x0;
        req_u->hed_y[1] = ( len_d        & 0xff);
        req_u->hed_y[2] = ((len_d >>  8) & 0xff);
        req_u->hed_y[3] = ((len_d >> 16) & 0xff);
        req_u->hed_y[4] = ((len_d >> 24) & 0xff);
        req_u->hed_y[5] = ((len_d >> 32) & 0xff);
        req_u->hed_y[6] = ((len_d >> 40) & 0xff);
        req_u->hed_y[7] = ((len_d >> 48) & 0xff);
        req_u->hed_y[8] = ((len_d >> 56) & 0xff);

        buf_u[num_h++] = uv_buf_init((c3_c*)req_u->hed_y, wyd_t ? 9 : 5);
      }

      buf_u[num_h++] = uv_buf_init((c3_c*)byt_y + off_d, cut_d);

      if ( 0 != (sas_i = uv_write(&req_u->wri_u,
                                  (uv_stream_t*)&moj_u->pyp_u,
                                  buf_u, num_h,
                                  _newt_write_cb)) )
      {
        c3_free(req_u);

        //  pieces already queued still point into the message
        //
        if ( las_u ) {
          las_u->buf_y = byt_y;
        }
        else {
          c3_free(byt_y);
        }

        fprintf(stderr, "newt: write failed %s\r\n", uv_strerror(sas_i));
        moj_u->bal_f(moj_u->ptr_v, sas_i, uv_strerror(sas_i));
        return c3n;
      }

      las_u  = req_u;
      off_d += cut_d;
    }
    while ( off_d < len_d );

    las_u->buf_y = byt_y;
  }

  return c3y;
}
