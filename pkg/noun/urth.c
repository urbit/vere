/// @file

#include "urth.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>

#include "allocate.h"
#include "hashtable.h"
#include "imprison.h"
#include "jets.h"
#include "manage.h"
#include "options.h"
#include "retrieve.h"
#include "serial.h"
#include "ur/ur.h"
#include "vortex.h"

/* BEGIN helper functions for u3u_melt
   -------------------------------------------------------------------
*/
/* _cj_warm_tap(): tap war_p to rel
*/
static void
_cj_warm_tap(u3_noun kev, void* wit)
{
  u3_noun* rel = wit;
  *rel = u3nc(u3k(kev), *rel);
}

static inline u3_weak
_cu_melt_get(u3p(u3h_root) set_p, u3_noun som)
{
  u3_post hav_p = u3h_git(set_p, som);

  if ( u3_none == hav_p ) {
    return u3_none;
  }

  //  restore tag bits from [som]
  //
  return (hav_p >> u3a_vits) | (som & 0xc0000000);
}

static inline void
_cu_melt_put(u3p(u3h_root) set_p, u3_noun som)
{
  //  strip tag bits from [som] to skip refcounts
  //
  u3_post hav_p = u3a_to_off(som);
  u3h_put(set_p, som, hav_p);
}

static void
_cu_melt_noun(u3p(u3h_root) set_p, u3_noun* mos)
{
  u3_noun som = *mos;
  u3_weak hav;

  //  skip direct atoms
  //
  if ( c3y == u3a_is_cat(som) ) {
    return;
  }

  //  [som] equals [hav], and [hav] is canonical
  //
  if ( u3_none != (hav = _cu_melt_get(set_p, som)) ) {
    if ( hav != som ) {
      u3z(som);
      *mos = u3k(hav);
    }
    return;
  }

  //  traverse subtrees
  //
  if ( c3y == u3a_is_cell(som) ) {
    u3a_cell *cel_u = u3a_to_ptr(som);
    _cu_melt_noun(set_p, &cel_u->hed);
    _cu_melt_noun(set_p, &cel_u->tel);
  }

  //  [som] is canonical
  //
  _cu_melt_put(set_p, som);
}

/* u3u_melt(): globally deduplicate memory and pack in-place.
*/
c3_w
u3u_melt(void)
{
  c3_w pre_w = u3a_open(u3R);

  // Verify that we're on the main road.
  //
  u3_assert( &(u3H->rod_u) == u3R );

  // Store a cons list of the cold jet registrations in `cod`
  //
  u3_noun cod = u3_nul;
  u3h_walk_with(u3R->jed.cod_p, _cj_warm_tap, &cod);

  u3m_reclaim();     // refresh the byte-code interpreter.

  u3h_free(u3R->cax.per_p);
  u3R->cax.per_p = u3h_new_cache(u3C.per_w);

  u3h_free(u3R->cax.for_p);
  u3R->cax.for_p = u3h_new_cache(u3C.per_w);

  u3h_free(u3R->jed.cod_p);
  u3R->jed.cod_p = u3h_new();

  {
    u3p(u3h_root) set_p = u3h_new(); // temp hashtable

    _cu_melt_noun(set_p, &cod);      // melt the jets
    _cu_melt_noun(set_p, &u3A->roc); // melt the kernel

    u3h_free(set_p);  // release the temp hashtable
  }

  // re-initialize the jets
  //
  u3j_boot(c3y);

  // Put the jet registrations back. Loop over cod putting them back into the cold jet
  // dashboard. Then re-run the garbage collector.
  //
  {
    u3_noun codc = cod;

    while(u3_nul != cod) {
      u3_noun kev = u3h(cod);
      u3h_put(u3R->jed.cod_p, u3h(kev), u3k(u3t(kev)));
      cod = u3t(cod);
    }

    u3z(codc);
  }

  // remove free space
  //
  u3j_ream();
  u3m_pack();

  return (u3a_open(u3R) - pre_w);
}

/* _cu_rock_path(): format rock path.
*/
static c3_o
_cu_rock_path(c3_c* dir_c, c3_d eve_d, c3_c** out_c)
{
  c3_w  nam_w = 1 + snprintf(0, 0, "%s/.urb/roc/%" PRIu64 ".jam", dir_c, eve_d);
  c3_c* nam_c = c3_malloc(nam_w);
  c3_i ret_i;

  ret_i = snprintf(nam_c, nam_w, "%s/.urb/roc/%" PRIu64 ".jam", dir_c, eve_d);

  if ( ret_i < 0 ) {
    fprintf(stderr, "rock: path format failed (%s, %" PRIu64 "): %s\r\n",
                    dir_c, eve_d, strerror(errno));
    c3_free(nam_c);
    return c3n;
  }
  else if ( ret_i >= nam_w ) {
    fprintf(stderr, "rock: path format failed (%s, %" PRIu64 "): truncated\r\n",
                    dir_c, eve_d);
    c3_free(nam_c);
    return c3n;
  }

  *out_c = nam_c;
  return c3y;
}

/* _cu_rock_path_make(): format rock path, creating directory if necessary..
*/
static c3_o
_cu_rock_path_make(c3_c* dir_c, c3_d eve_d, c3_c** out_c)
{
  c3_w  nam_w = 1 + snprintf(0, 0, "%s/.urb/roc/%" PRIu64 ".jam", dir_c, eve_d);
  c3_c* nam_c = c3_malloc(nam_w);
  c3_i ret_i;

  //  create $pier/.urb/roc, if it doesn't exist
  //
  //    NB, $pier/.urb is guaranteed to already exist
  //
  {
    ret_i = snprintf(nam_c, nam_w, "%s/.urb/roc", dir_c);

    if ( ret_i < 0 ) {
      fprintf(stderr, "rock: path format failed (%s, %" PRIu64 "): %s\r\n",
                      dir_c, eve_d, strerror(errno));
      c3_free(nam_c);
      return c3n;
    }
    else if ( ret_i >= nam_w ) {
      fprintf(stderr, "rock: path format failed (%s, %" PRIu64 "): truncated\r\n",
                      dir_c, eve_d);
      c3_free(nam_c);
      return c3n;
    }

    if (  c3_mkdir(nam_c, 0700)
       && (EEXIST != errno) )
    {
      fprintf(stderr, "rock: directory create failed (%s, %" PRIu64 "): %s\r\n",
                      dir_c, eve_d, strerror(errno));
      c3_free(nam_c);
      return c3n;
    }
  }

  ret_i = snprintf(nam_c, nam_w, "%s/.urb/roc/%" PRIu64 ".jam", dir_c, eve_d);

  if ( ret_i < 0 ) {
    fprintf(stderr, "rock: path format failed (%s, %" PRIu64 "): %s\r\n",
                    dir_c, eve_d, strerror(errno));
    c3_free(nam_c);
    return c3n;
  }
  else if ( ret_i >= nam_w ) {
    fprintf(stderr, "rock: path format failed (%s, %" PRIu64 "): truncated\r\n",
                    dir_c, eve_d);
    c3_free(nam_c);
    return c3n;
  }

  *out_c = nam_c;
  return c3y;
}

/* _cu_rock_save(): jam [roc] into the rock file.
**
**    the jam is written as it is made, under a temporary name:
**    the rock has its name only once it is whole, and on disk.
*/
static c3_o
_cu_rock_save(c3_c* dir_c, c3_d eve_d, u3_noun roc)
{
  c3_c* nam_c;
  c3_c* tmp_c;
  c3_i  fid_i;

  //  open the temporary file, creating the containing directory if necessary
  //
  {
    c3_w len_w;

    if ( c3n == _cu_rock_path_make(dir_c, eve_d, &nam_c) ) {
      return c3n;
    }

    len_w = strlen(nam_c);
    tmp_c = c3_malloc(len_w + 5);
    memcpy(tmp_c, nam_c, len_w);
    memcpy(tmp_c + len_w, ".tmp", 5);

    if ( -1 == (fid_i = c3_open(tmp_c, O_RDWR | O_CREAT | O_TRUNC, 0644)) ) {
      fprintf(stderr, "rock: c3_open failed (%s, %" PRIu64 "): %s\r\n",
                      dir_c, eve_d, strerror(errno));
      c3_free(tmp_c);
      c3_free(nam_c);
      return c3n;
    }
  }

  //  jam into [fid_i], and sync it
  //
  //    NB: a failed sink discards the rest of the jam;
  //    its error is the first one
  //
  {
    c3_w       len_w = 1 << 20;
    c3_y*      buf_y = c3_malloc(len_w);
    c3_c*      wat_c = "write";
    ur_sink_t sin_u;
    c3_i      err_i;

    ur_sink_fd(&sin_u, fid_i, buf_y, len_w);
    u3s_jam_xeno_sink(roc, &sin_u);
    err_i = ur_sink_sync(&sin_u);

    c3_free(buf_y);

    if ( !err_i && (-1 == c3_sync(fid_i)) ) {
      err_i = errno;
      wat_c = "sync";
    }

    if ( (-1 == close(fid_i)) && !err_i ) {
      err_i = errno;
      wat_c = "close";
    }

    if ( err_i ) {
      fprintf(stderr, "rock: %s failed (%s, %" PRIu64 "): %s\r\n",
                      wat_c, dir_c, eve_d, strerror(err_i));
      c3_unlink(tmp_c);
      c3_free(tmp_c);
      c3_free(nam_c);
      return c3n;
    }
  }

  //  give the rock its name
  //
  //    NB: where a rename won't replace a file, remove the old rock first
  //
  if (  c3_rename(tmp_c, nam_c)
     && (  (EEXIST != errno)
        || c3_unlink(nam_c)
        || c3_rename(tmp_c, nam_c) ) )
  {
    fprintf(stderr, "rock: rename failed (%s, %" PRIu64 "): %s\r\n",
                    dir_c, eve_d, strerror(errno));
    c3_unlink(tmp_c);
    c3_free(tmp_c);
    c3_free(nam_c);
    return c3n;
  }

  c3_free(tmp_c);

  //  sync the directory, for the name
  //
  //    NB: if this fails the rock is whole and has its name,
  //    but the name may not outlast a crash; the rock is left
  //
#ifndef U3_OS_windows
  {
    c3_c* sep_c = strrchr(nam_c, '/');
    c3_i  roc_i;
    c3_i  err_i = 0;

    *sep_c = 0;

    if ( -1 == (roc_i = c3_open(nam_c, O_RDONLY)) ) {
      err_i = errno;
    }
    else {
      if ( -1 == c3_sync(roc_i) ) {
        err_i = errno;
      }
      close(roc_i);
    }

    if ( err_i ) {
      fprintf(stderr, "rock: directory sync failed (%s, %" PRIu64 "): %s\r\n",
                      dir_c, eve_d, strerror(err_i));
      c3_free(nam_c);
      return c3n;
    }
  }
#endif

  c3_free(nam_c);

  return c3y;
}

/* u3u_cram(): write a rock of the persistent state to disk.
**
**    the rock is +jam of [%arvo kernel %hashboard cold-jets], made by
**    value from the loom as it is: nothing is reallocated, and
**    nothing on the loom changes but mugs and the rock's own cells,
**    which are freed.
*/
c3_o
u3u_cram(c3_c* dir_c, c3_d eve_d)
{
  u3_noun cod = u3_nul;
  u3_noun roc;
  c3_o  ret_o;

  u3_assert( &(u3H->rod_u) == u3R );

  //  cold jet state, as a list
  //
  u3h_walk_with(u3R->jed.cod_p, _cj_warm_tap, &cod);

  roc = u3nt(c3__arvo, u3k(u3A->roc),
             u3nc(u3i_string("hashboard"), cod));

  ret_o = _cu_rock_save(dir_c, eve_d, roc);

  u3z(roc);

  return ret_o;
}

/* u3u_open_read(): open the file at [pat_c] for reading, and measure it.
**
**    produces the descriptor, or -1.
*/
c3_i
u3u_open_read(c3_c* cap_c, c3_c* pat_c, c3_d* out_d)
{
  c3_i fid_i;

  //  open file
  //
  if ( -1 == (fid_i = c3_open(pat_c, O_RDONLY, 0644)) ) {
    fprintf(stderr, "%s: c3_open failed (%s): %s\r\n",
                    cap_c, pat_c, strerror(errno));
    return -1;
  }

  //  measure file
  //
  {
    struct stat buf_b;

    if ( -1 == fstat(fid_i, &buf_b) ) {
      fprintf(stderr, "%s: stat failed (%s): %s\r\n",
                      cap_c, pat_c, strerror(errno));
      close(fid_i);
      return -1;
    }

    *out_d = buf_b.st_size;
  }

  return fid_i;
}

/* u3u_uncram(): restore persistent state from a rock.
*/
c3_o
u3u_uncram(c3_c* dir_c, c3_d eve_d)
{
  c3_c* nam_c;
  c3_d  len_d;
  c3_i  fid_i;

  //  open rock file
  //
  if ( c3n == _cu_rock_path(dir_c, eve_d, &nam_c) ) {
    fprintf(stderr, "uncram: failed to make rock path (%s, %" PRIu64 ")\r\n",
                    dir_c, eve_d);
    return c3n;
  }
  else if ( -1 == (fid_i = u3u_open_read("rock", nam_c, &len_d)) ) {
    c3_free(nam_c);
    return c3n;
  }

  //  bypassing page tracking as an optimization
  //
  //    NB: u3m_foul() will mark all as dirty, and
  //    u3e_save() will reinstate protection flags
  //
  u3m_foul();

  //  reinitialize loom
  //
  //    NB: hot jet state is not yet re-established
  //
  u3m_pave(c3y);

  //  cue rock, restore persistent state
  //
  //    XX errors are fatal, barring a full "u3m_reboot"-type operation.
  //
  {
    c3_w         buf_w = 1 << 20;
    c3_y*        buf_y = c3_malloc(buf_w);
    ur_font_t    fon_u;
    u3_weak        ref;
    u3_noun   roc, doc, tag, cod;

    //  read the rock as it is cued, through [buf_y]
    //
    ur_font_fd_len(&fon_u, fid_i, buf_y, buf_w, len_d);
    ref = u3s_cue_xeno_font(&fon_u);

    c3_free(buf_y);
    close(fid_i);

    if ( u3_none == ref ) {
      if ( fon_u.error ) {
        fprintf(stderr, "uncram: failed to read rock: %s\r\n",
                        strerror(fon_u.error));
      }
      else {
        fprintf(stderr, "uncram: failed to cue rock\r\n");
      }
      c3_free(nam_c);
      return c3n;
    }
    else if (  c3n == u3r_pq(ref, c3__arvo, &roc, &doc)
            || (c3n == u3r_cell(doc, &tag, &cod))
            || (c3n == u3r_sing_c("hashboard", tag)) )
   {
      fprintf(stderr, "uncram: failed: invalid rock format\r\n");
      u3z(ref);
      c3_free(nam_c);
      return c3n;
    }

    u3A->roc = u3k(roc);
    u3j_load(u3k(cod));

    u3z(ref);
  }

  //  allocate new hot jet state; re-establish warm
  //
  u3j_boot(c3y);
  u3j_ream();

  //  restore event number
  //
  u3A->eve_d = eve_d;

  //  leave rocks on disk
  //
  // if ( 0 != c3_unlink(nam_c) ) {
  //   fprintf(stderr, "uncram: failed to delete rock (%s, %" PRIu64 "): %s\r\n",
  //                   dir_c, eve_d, strerror(errno));
  //   c3_free(nam_c);
  //   return c3n;
  // }

  c3_free(nam_c);

  return c3y;
}
