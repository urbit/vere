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
**  the implementation is relatively inefficient and could
**  lose a few copies, mallocs, etc.
**
**  PROTOTYPE: a stream that opts in (u3_newt_mojo_file() on the
**  sender, u3_newt_moat_file() on the receiver; the king<->serf pipes
**  only) sends a message at or above a threshold as a file instead.
**  the sender writes the +jam to [spool]/[name]-[seq] and announces it
**  with a 17-byte frame: tag 0x1, 64 bits of little-endian byte count,
**  64 bits of little-endian sequence number. the receiver maps the
**  file read-only, unlinks it, hands the mapping to the callback, and
**  unmaps it when the callback has taken the message. nothing is
**  synced: the spool is not durable state, and is cleared at start.
*/

#include "vere.h"

#include "noun.h"

#ifndef U3_OS_windows
#  include <sys/mman.h>
#  include <dirent.h>
#  define NEWT_FILE
#endif

/* the size at which an opted-in stream sends a message as a file.
**
**   U3_NEWT_FILE in the environment sets it (0 disables), so one
**   binary can be measured both ways. read once.
*/
#define NEWT_FILE_MIN  (1ULL << 20)

static c3_d _newt_fil_d = NEWT_FILE_MIN;
static c3_o _newt_fil_o = c3n;          //  yes once set or read

/* _newt_file_min(): the threshold; 0 if disabled.
*/
static c3_d
_newt_file_min(void)
{
  if ( c3n == _newt_fil_o ) {
    c3_c* fil_c = getenv("U3_NEWT_FILE");

    if ( fil_c ) {
      _newt_fil_d = strtoull(fil_c, 0, 10);
    }
    _newt_fil_o = c3y;
  }

  return _newt_fil_d;
}

/* u3_newt_file_set(): set the size at which an opted-in stream
**                     sends a file (tests); 0 disables.
*/
void
u3_newt_file_set(c3_d fil_d)
{
  _newt_fil_d = fil_d;
  _newt_fil_o = c3y;
}

/* u3_newt_spool(): path of the spool directory in a pier, or 0.
**                  [new_o]: create it, and remove what is in it.
**
**   the king passes c3y before it spawns the serf; the serf passes c3n
**   and so opts in exactly when the king did.
*/
c3_c*
u3_newt_spool(const c3_c* pax_c, c3_o new_o)
{
#ifndef NEWT_FILE
  return 0;
#else
  c3_z        len_z = strlen(pax_c) + sizeof("/.urb/ipc");
  c3_c*       dir_c = c3_malloc(len_z);
  struct stat buf_u;

  snprintf(dir_c, len_z, "%s/.urb/ipc", pax_c);

  if ( c3y == new_o ) {
    DIR* dir_u;

    if ( (0 != c3_mkdir(dir_c, 0700)) && (EEXIST != errno) ) {
      fprintf(stderr, "newt: spool %s: %s\r\n", dir_c, strerror(errno));
      c3_free(dir_c);
      return 0;
    }

    if ( (dir_u = c3_opendir(dir_c)) ) {
      struct dirent* ent_u;

      while ( (ent_u = readdir(dir_u)) ) {
        if ( '.' != ent_u->d_name[0] ) {
          c3_z  nam_z = len_z + 1 + strlen(ent_u->d_name);
          c3_c* nam_c = c3_malloc(nam_z);

          snprintf(nam_c, nam_z, "%s/%s", dir_c, ent_u->d_name);
          c3_unlink(nam_c);
          c3_free(nam_c);
        }
      }
      closedir(dir_u);
    }
  }

  if ( (0 != stat(dir_c, &buf_u)) || !S_ISDIR(buf_u.st_mode) ) {
    c3_free(dir_c);
    return 0;
  }

  return dir_c;
#endif
}

/* _newt_file_name(): the prefix of a stream's spool files.
*/
static c3_c*
_newt_file_name(const c3_c* dir_c, const c3_c* nam_c)
{
  c3_z  len_z = strlen(dir_c) + 1 + strlen(nam_c) + 1;
  c3_c* fil_c = c3_malloc(len_z);

  snprintf(fil_c, len_z, "%s/%s", dir_c, nam_c);
  return fil_c;
}

/* u3_newt_mojo_file(): send large messages as files [dir_c]/[nam_c]-N.
*/
void
u3_newt_mojo_file(u3_mojo* moj_u, const c3_c* dir_c, const c3_c* nam_c)
{
#ifdef NEWT_FILE
  c3_free(moj_u->fil_c);
  moj_u->fil_c = _newt_file_name(dir_c, nam_c);
  moj_u->seq_d = 0;
#endif
}

/* u3_newt_moat_file(): accept messages sent as files [dir_c]/[nam_c]-N.
*/
void
u3_newt_moat_file(u3_moat* mot_u, const c3_c* dir_c, const c3_c* nam_c)
{
#ifdef NEWT_FILE
  c3_free(mot_u->fil_c);
  mot_u->fil_c = _newt_file_name(dir_c, nam_c);
#endif
}

/* _newt_file_path(): the path of spool file [seq_d]. caller frees.
*/
static c3_c*
_newt_file_path(const c3_c* fil_c, c3_d seq_d)
{
  c3_z  len_z = strlen(fil_c) + 1 + 20 + 1;
  c3_c* pax_c = c3_malloc(len_z);

  snprintf(pax_c, len_z, "%s-%" PRIu64, fil_c, (uint64_t)seq_d);
  return pax_c;
}

/* _newt_meat_free(): dispose a message.
*/
static void
_newt_meat_free(u3_meat* met_u)
{
#ifdef NEWT_FILE
  if ( c3y == met_u->map_o ) {
    munmap(met_u->byt_y, met_u->len_d);
  }
#endif
  c3_free(met_u);
}

/* _newt_meat_file(): map spool file [seq_d] of [len_d] bytes as a
**                    complete message, and unlink it; 0 on failure.
*/
static u3_meat*
_newt_meat_file(u3_moat* mot_u, c3_d len_d, c3_d seq_d)
{
#ifndef NEWT_FILE
  return 0;
#else
  c3_c*       pax_c = _newt_file_path(mot_u->fil_c, seq_d);
  c3_i        fid_i = c3_open(pax_c, O_RDONLY, 0);
  struct stat buf_u;
  void*       map_v = MAP_FAILED;
  u3_meat*    met_u = 0;

  if ( 0 > fid_i ) {
    fprintf(stderr, "newt: open %s: %s\r\n", pax_c, strerror(errno));
  }
  else if ( 0 != fstat(fid_i, &buf_u) ) {
    fprintf(stderr, "newt: stat %s: %s\r\n", pax_c, strerror(errno));
  }
  else if ( (c3_d)buf_u.st_size != len_d ) {
    fprintf(stderr, "newt: %s: %" PRIu64 " bytes, not the %" PRIu64
                    " announced\r\n", pax_c,
                    (uint64_t)buf_u.st_size, (uint64_t)len_d);
  }
  else if ( MAP_FAILED == (map_v = mmap(0, len_d, PROT_READ, MAP_PRIVATE,
                                        fid_i, 0)) )
  {
    fprintf(stderr, "newt: map %s: %s\r\n", pax_c, strerror(errno));
  }
  else {
    met_u = c3_malloc(sizeof(*met_u));
    met_u->nex_u = 0;
    met_u->len_d = len_d;
    met_u->byt_y = map_v;
    met_u->map_o = c3y;
  }

  if ( 0 <= fid_i ) {
    close(fid_i);

    //  the mapping keeps the file's pages until it is unmapped;
    //  a file that could not be used is no use to anyone
    //
    c3_unlink(pax_c);
  }

  c3_free(pax_c);
  return met_u;
#endif
}

/* _newt_mess_head(): await next msg header.
*/
static void
_newt_mess_head(u3_mess* mes_u)
{
  mes_u->sat_e = u3_mess_head;
  mes_u->hed_u.has_y = 0;
}

/* _newt_mess_tail(): await msg body.
*/
static void
_newt_mess_tail(u3_mess* mes_u, c3_d len_d)
{
  u3_meat* met_u = c3_malloc(len_d + sizeof(*met_u));
  met_u->nex_u   = 0;
  met_u->len_d   = len_d;
  met_u->byt_y   = met_u->hun_y;
  met_u->map_o   = c3n;

  mes_u->sat_e = u3_mess_tail;
  mes_u->tal_u.has_d = 0;
  mes_u->tal_u.met_u = met_u;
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

    if ( c3y == mot_u->pok_f(mot_u->ptr_v, met_u->len_d, met_u->byt_y) ) {
      mot_u->ext_u = met_u->nex_u;

      if ( !mot_u->ext_u ) {
        mot_u->ent_u = 0;
      }

      _newt_meat_free(met_u);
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

      //  read the tag, then up to the 5 or 17 bytes its header has
      //
      case u3_mess_head: {
        c3_y* hed_y = mes_u->hed_u.hed_y;
        c3_y  has_y = mes_u->hed_u.has_y;
        c3_o  fil_o = __(  has_y
                        && (0x1 == hed_y[0])
                        && (0 != mot_u->fil_c) );
        c3_y  ned_y = ( !has_y ? 1 : (c3y == fil_o) ? 17 : 5 ) - has_y;
        c3_y  cop_y = c3_min(ned_y, len_d);

        memcpy(hed_y + has_y, buf_y, cop_y);
        buf_y += cop_y;
        len_d -= cop_y;
        ned_y -= cop_y;

        //  moar bytes needed, yield
        //
        if ( ned_y || !has_y ) {
          mes_u->hed_u.has_y = (has_y + cop_y);
        }
        //  a message in a file: map it, enqueue and await next header
        //
        else if ( c3y == fil_o ) {
          c3_d     met_d = 0, seq_d = 0;
          u3_meat* met_u;

          for ( c3_w i_w = 0; i_w < 8; i_w++ ) {
            met_d |= ((c3_d)hed_y[1 + i_w]) << (8 * i_w);
            seq_d |= ((c3_d)hed_y[9 + i_w]) << (8 * i_w);
          }

          if (  !met_d
             || !(met_u = _newt_meat_file(mot_u, met_d, seq_d)) )
          {
            return c3n;
          }

          _newt_meat_plan(mot_u, met_u);
          _newt_mess_head(mes_u);
        }
        //  length known, allocate message
        //
        else {
          c3_d met_d = (((c3_d)hed_y[1]) <<  0)
                     | (((c3_d)hed_y[2]) <<  8)
                     | (((c3_d)hed_y[3]) << 16)
                     | (((c3_d)hed_y[4]) << 24);

          //  check for version tag and nonzero length
          //
          if ( 0x0 != hed_y[0] || !met_d ) {
            return c3n;
          }

          //  await body
          //
          _newt_mess_tail(mes_u, met_d);
        }
      } break;

      case u3_mess_tail: {
        u3_meat* met_u = mes_u->tal_u.met_u;
        c3_d     has_d = mes_u->tal_u.has_d;
        c3_d     ned_d = met_u->len_d - has_d;
        c3_d     cop_d = c3_min(ned_d, len_d);

        memcpy(met_u->byt_y + has_d, buf_y, cop_d);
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
      mot_u->bal_f(mot_u->ptr_v, len_i, uv_strerror(len_i));
    }
    else if ( !mot_u->fag_w ) {
      mot_u->bal_f(mot_u->ptr_v, len_i, uv_strerror(len_i));
    }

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
    c3_free(mot_u->mes_u.tal_u.met_u);
    _newt_mess_head(&mot_u->mes_u);
  }

  //  dispose pending messages
  {
    u3_meat* met_u = mot_u->ext_u;
    u3_meat* nex_u;

    while ( met_u ) {
      nex_u = met_u->nex_u;
      _newt_meat_free(met_u);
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
  c3_y       hed_y[17];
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

/* the largest message a frame carries: its length is four bytes.
**
**   U3_NEWT_MAX in the environment lowers it, to test what happens
**   past it without a 4 GB message. read once; 0 until then.
*/
static c3_d _newt_max_d;

/* u3_newt_max(): the largest message a frame carries.
*/
c3_d
u3_newt_max(void)
{
  if ( !_newt_max_d ) {
    c3_c* max_c = getenv("U3_NEWT_MAX");
    c3_d  max_d = max_c ? strtoull(max_c, 0, 10) : 0;

    _newt_max_d = ( max_d && (max_d < 0xffffffffULL) )
                  ? max_d
                  : 0xffffffffULL;
  }

  return _newt_max_d;
}

/* u3_newt_max_set(): lower the cap (tests); 0 reads it again.
*/
void
u3_newt_max_set(c3_d max_d)
{
  _newt_max_d = c3_min(max_d, 0xffffffffULL);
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

/* _newt_send_file(): write a message to the next spool file, then
**                    announce it on the stream. yes if queued.
**
**   the file is complete before the frame is queued, so the receiver
**   never sees a partial one. the write blocks the caller.
*/
static c3_o
_newt_send_file(u3_mojo* moj_u, c3_d len_d, c3_y* byt_y)
{
  c3_d   seq_d = moj_u->seq_d++;
  c3_c*  pax_c = _newt_file_path(moj_u->fil_c, seq_d);
  c3_i   fid_i = c3_open(pax_c, O_WRONLY | O_CREAT | O_TRUNC, 0600);
  c3_i   sas_i = 0;
  n_req* req_u;

  if ( 0 > fid_i ) {
    sas_i = uv_translate_sys_error(errno);
  }
  else {
    c3_d off_d = 0;

    while ( off_d < len_d ) {
      //  one write of 2GB or more fails on macos
      //
      c3_d    cut_d = c3_min(len_d - off_d, 1ULL << 30);
      ssize_t ret_i = write(fid_i, byt_y + off_d, cut_d);

      if ( 0 > ret_i ) {
        if ( EINTR == errno ) {
          continue;
        }
        sas_i = uv_translate_sys_error(errno);
        break;
      }
      off_d += ret_i;
    }

    if ( (0 != close(fid_i)) && !sas_i ) {
      sas_i = uv_translate_sys_error(errno);
    }
  }

  c3_free(byt_y);

  if ( !sas_i ) {
    req_u = c3_malloc(sizeof(*req_u));
    req_u->moj_u = moj_u;
    req_u->buf_y = 0;
    req_u->hed_y[0] = 0x1;

    for ( c3_w i_w = 0; i_w < 8; i_w++ ) {
      req_u->hed_y[1 + i_w] = (len_d >> (8 * i_w)) & 0xff;
      req_u->hed_y[9 + i_w] = (seq_d >> (8 * i_w)) & 0xff;
    }

    {
      uv_buf_t buf_u = uv_buf_init((c3_c*)req_u->hed_y, 17);

      if ( 0 != (sas_i = uv_write(&req_u->wri_u,
                                  (uv_stream_t*)&moj_u->pyp_u,
                                  &buf_u, 1,
                                  _newt_write_cb)) )
      {
        c3_free(req_u);
      }
    }
  }

  if ( sas_i ) {
    if ( 0 <= fid_i ) {
      c3_unlink(pax_c);
    }
    fprintf(stderr, "newt: file %s: write failed %s\r\n",
                    pax_c, uv_strerror(sas_i));
    c3_free(pax_c);
    moj_u->bal_f(moj_u->ptr_v, sas_i, uv_strerror(sas_i));
    return c3n;
  }

  c3_free(pax_c);
  return c3y;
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

  if ( c3n == u3_newt_fits(len_d) ) {
    c3_free(byt_y);
    fprintf(stderr, "newt: message too large to send: %" PRIc3_d
                    " bytes, past the cap of %" PRIc3_d "\r\n",
                    len_d, u3_newt_max());
    moj_u->bal_f(moj_u->ptr_v, UV_E2BIG, "message too large to send");
    return c3n;
  }

  //  an opted-in stream sends a large message as a file
  //
  if (  moj_u->fil_c
     && _newt_file_min()
     && (len_d >= _newt_file_min()) )
  {
    return _newt_send_file(moj_u, len_d, byt_y);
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
        req_u->hed_y[0] = 0x0;
        req_u->hed_y[1] = ( len_d        & 0xff);
        req_u->hed_y[2] = ((len_d >>  8) & 0xff);
        req_u->hed_y[3] = ((len_d >> 16) & 0xff);
        req_u->hed_y[4] = ((len_d >> 24) & 0xff);

        buf_u[num_h++] = uv_buf_init((c3_c*)req_u->hed_y,
                                     5);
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
