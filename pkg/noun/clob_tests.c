/// @file
///
/// tests for clobs: atoms whose bytes stay in a file (clob.h).

#include "noun.h"

#include "clob.h"
#include "events.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef U3A_CLOB

int
main(int argc, char* argv[])
{
  (void)argc; (void)argv;
  fprintf(stderr, "test clob: not supported by this build\r\n");
  return 0;
}

#else

#define _MEG  ((c3_d)1 << 20)

/* _tmpdir(): mkdtemp wrapper, aborts on failure. caller frees.
*/
static c3_c*
_tmpdir(void)
{
  char  tmpl[] = "/tmp/clob-test-XXXXXX";
  c3_c* dir_c  = mkdtemp(tmpl);

  u3_assert( dir_c );
  return strdup(dir_c);
}

static c3_i
_rmtree_one(const char* pax_c, const struct stat* sat_u,
            int typ_i, struct FTW* ftw_u)
{
  (void)sat_u; (void)typ_i; (void)ftw_u;
  remove(pax_c);
  return 0;
}

static void
_rmtree(c3_c* dir_c)
{
  nftw(dir_c, _rmtree_one, 64, FTW_DEPTH | FTW_PHYS);
}

/* _count(): number of entries in the directory at [dir_c].
*/
static c3_w
_count(const c3_c* dir_c)
{
  DIR*           dir_u = opendir(dir_c);
  struct dirent* den_u;
  c3_w           num_w = 0;

  u3_assert( dir_u );

  while ( (den_u = readdir(dir_u)) ) {
    if ( strcmp(den_u->d_name, ".") && strcmp(den_u->d_name, "..") ) {
      num_w++;
    }
  }

  closedir(dir_u);
  return num_w;
}

/* _fill(): [len_d] bytes, a pattern keyed by [sed_y] with no zero byte
**          at its end.
*/
static c3_y*
_fill(c3_d len_d, c3_y sed_y)
{
  c3_y* byt_y = c3_malloc(len_d);

  for ( c3_d i_d = 0; i_d < len_d; i_d++ ) {
    byt_y[i_d] = (c3_y)((i_d * 31) + (i_d >> 9) + sed_y);
  }

  byt_y[len_d - 1] |= 1;
  return byt_y;
}

/* _spit(): write [len_d] bytes of [byt_y] to a new file at [pax_c].
*/
static void
_spit(const c3_c* pax_c, c3_d len_d, const c3_y* byt_y)
{
  c3_i fid_i = open(pax_c, O_WRONLY | O_CREAT | O_TRUNC, 0644);

  u3_assert( fid_i >= 0 );
  u3_assert( (ssize_t)len_d == write(fid_i, byt_y, len_d) );
  close(fid_i);
}

/* _same(): [a] is the atom of [len_d] bytes of [byt_y].
*/
static c3_i
_same(u3_atom a, c3_d len_d, const c3_y* byt_y)
{
  c3_y* out_y;
  c3_i  ret_i;

  while ( len_d && !byt_y[len_d - 1] ) {
    len_d--;
  }

  if ( len_d != (c3_d)u3r_met(3, a) ) {
    fprintf(stderr, "  length: %" PRIu64 " not %" PRIu64 "\r\n",
                    (c3_d)u3r_met(3, a), len_d);
    return 0;
  }

  out_y = c3_malloc(len_d + 1);
  u3r_bytes(0, len_d, out_y, a);
  ret_i = !memcmp(out_y, byt_y, len_d);
  c3_free(out_y);

  return ret_i;
}

static struct {
  c3_c* pir_c;    //  pier
  c3_c* tmp_c;    //  its loose clobs
  c3_c* src_c;    //  a file to stage
} _T;

/* _stage(): a clob over a copy of [len_d] bytes of [byt_y].
*/
static u3_weak
_stage(c3_d len_d, const c3_y* byt_y)
{
  c3_d got_d;
  u3_weak a;

  _spit(_T.src_c, len_d, byt_y);
  a = u3a_clob_file(_T.src_c, &got_d);
  u3_assert( (u3_none == a) || (got_d == len_d) );
  return a;
}

/* _test_mint(): a staged file is an atom like any other.
*/
static c3_i
_test_mint(void)
{
  c3_d    len_d = (3 * _MEG) + 5;
  c3_y*   byt_y = _fill(len_d, 7);
  u3_weak   cob = _stage(len_d, byt_y);
  u3_atom   ref = u3i_bytes(len_d, byt_y);
  c3_i    ret_i = 1;

  if ( (u3_none == cob) || !u3a_clob_of(cob) ) {
    fprintf(stderr, "mint: no clob\r\n");
    return 0;
  }

  if ( 1 != _count(_T.tmp_c) ) {
    fprintf(stderr, "mint: %" PRIc3_w " loose files\r\n", _count(_T.tmp_c));
    ret_i = 0;
  }

  if ( !_same(cob, len_d, byt_y) ) {
    fprintf(stderr, "mint: bytes differ\r\n");
    ret_i = 0;
  }

  //  the source can change; the clob is a copy
  //
  {
    c3_y* oth_y = _fill(len_d, 99);
    _spit(_T.src_c, len_d, oth_y);
    c3_free(oth_y);

    if ( !_same(cob, len_d, byt_y) ) {
      fprintf(stderr, "mint: clob follows its source\r\n");
      ret_i = 0;
    }
  }

  if ( u3r_mug(cob) != u3r_mug(ref) ) {
    fprintf(stderr, "mint: mug differs\r\n");
    ret_i = 0;
  }

  if ( c3n == u3r_sing(cob, ref) ) {
    fprintf(stderr, "mint: not equal to the plain atom\r\n");
    ret_i = 0;
  }

  if ( u3r_met(0, cob) != u3r_met(0, ref) ) {
    fprintf(stderr, "mint: met differs\r\n");
    ret_i = 0;
  }

  //  +jam-shax streams it: the hash of the jam, without the jam
  //
  {
    u3_noun pag = u3nt(c3__mime, u3k(cob), u3i_string("page"));
    u3_noun rag = u3nt(c3__mime, u3k(ref), u3i_string("page"));
    u3_atom jam = u3qe_jam(rag);
    u3_atom exp = u3qe_shax(jam);
    u3_atom got = u3qe_jam_shax(pag);

    if ( c3n == u3r_sing(exp, got) ) {
      fprintf(stderr, "mint: jam-shax differs\r\n");
      ret_i = 0;
    }
    u3z(pag); u3z(rag); u3z(jam); u3z(exp); u3z(got);
  }

  //  jets read it in place
  //
  {
    u3_atom lef = u3qc_cut(3, 1000, 5000, cob);
    u3_atom rit = u3qc_cut(3, 1000, 5000, ref);

    if ( c3n == u3r_sing(lef, rit) ) {
      fprintf(stderr, "mint: cut differs\r\n");
      ret_i = 0;
    }
    u3z(lef); u3z(rit);
  }

  //  it's counted like any atom, and its file goes with it
  //
  u3k(cob);
  u3z(cob);

  if ( 1 != _count(_T.tmp_c) ) {
    fprintf(stderr, "mint: file gone while held\r\n");
    ret_i = 0;
  }

  u3z(cob);

  if ( 0 != _count(_T.tmp_c) ) {
    fprintf(stderr, "mint: file outlives its atom\r\n");
    ret_i = 0;
  }

  //  its pages are ordinary again
  //
  {
    u3_atom agn = u3i_bytes(len_d, byt_y);

    if ( c3n == u3r_sing(agn, ref) ) {
      fprintf(stderr, "mint: pages unusable after free\r\n");
      ret_i = 0;
    }
    u3z(agn);
  }

  u3z(ref);
  c3_free(byt_y);
  return ret_i;
}

/* _test_norm(): an atom has no high zeros, whatever the file has.
*/
static c3_i
_test_norm(void)
{
  c3_d  len_d = 2 * _MEG;
  c3_y* byt_y = c3_calloc(len_d);
  c3_i  ret_i = 1;

  //  all zeros: 0, and no file kept
  //
  {
    u3_weak cob = _stage(len_d, byt_y);

    if ( 0 != cob ) {
      fprintf(stderr, "norm: zeros are not 0\r\n");
      ret_i = 0;
    }
    if ( 0 != _count(_T.tmp_c) ) {
      fprintf(stderr, "norm: file kept for 0\r\n");
      ret_i = 0;
    }
  }

  //  one small value and zeros: direct, and no file kept
  //
  {
    u3_weak cob;

    byt_y[0] = 42;
    cob = _stage(len_d, byt_y);

    if ( 42 != cob ) {
      fprintf(stderr, "norm: not direct\r\n");
      ret_i = 0;
    }
    if ( 0 != _count(_T.tmp_c) ) {
      fprintf(stderr, "norm: file kept for a direct atom\r\n");
      ret_i = 0;
    }
  }

  //  a megabyte of data, then a megabyte of zeros
  //
  {
    u3_weak cob;
    u3_atom ref;

    for ( c3_d i_d = 0; i_d < _MEG; i_d++ ) {
      byt_y[i_d] = (c3_y)(i_d | 1);
    }

    cob = _stage(len_d, byt_y);
    ref = u3i_bytes(len_d, byt_y);

    if (  (u3_none == cob)
       || !u3a_clob_of(cob)
       || (c3n == u3r_sing(cob, ref))
       || (u3r_mug(cob) != u3r_mug(ref))
       || (_MEG != (c3_d)u3r_met(3, cob)) )
    {
      fprintf(stderr, "norm: trailing zeros kept\r\n");
      ret_i = 0;
    }

    u3z(cob); u3z(ref);
  }

  c3_free(byt_y);
  return ret_i;
}

/* _slurp(): the [len_d] bytes of the file at [pax_c], or null.
*/
static c3_y*
_slurp(const c3_c* pax_c, c3_d len_d)
{
  struct stat buf_u;
  c3_i        fid_i = open(pax_c, O_RDONLY);
  c3_y*       byt_y;

  if ( fid_i < 0 ) {
    return 0;
  }

  if ( fstat(fid_i, &buf_u) || ((c3_d)buf_u.st_size != len_d) ) {
    close(fid_i);
    return 0;
  }

  byt_y = c3_malloc(len_d);
  u3_assert( (ssize_t)len_d == read(fid_i, byt_y, len_d) );
  close(fid_i);
  return byt_y;
}

/* _test_made(): the mug a staged file is given, clobs made of bytes,
**               and a clob written out as a file.
*/
static c3_i
_test_made(void)
{
  static const c3_d len_d[] = {
    9, 4096, 65535, 65536, 65537,
    _MEG - 1, _MEG, _MEG + 1, _MEG + 2, _MEG + 3, (2 * _MEG) + 7
  };
  c3_i ret_i = 1;

  //  the mug read from the file is the mug of the atom
  //
  for ( c3_w i_w = 0; i_w < (sizeof(len_d) / sizeof(len_d[0])); i_w++ ) {
    for ( c3_w pad_w = 0; pad_w < 2; pad_w++ ) {
      c3_d    all_d = len_d[i_w] + (pad_w ? 70000 : 0);
      c3_y*   byt_y = c3_calloc(all_d);
      c3_y*   pat_y = _fill(len_d[i_w], (c3_y)(i_w + 3));
      u3_weak cob;
      u3_atom ref;

      memcpy(byt_y, pat_y, len_d[i_w]);
      c3_free(pat_y);

      cob = _stage(all_d, byt_y);
      ref = u3i_bytes(all_d, byt_y);

      if (  (u3_none == cob)
         || !u3a_clob_of(cob)
         || !((u3a_atom*)u3a_to_ptr(cob))->mug_w
         || (((u3a_atom*)u3a_to_ptr(cob))->mug_w != u3r_mug(ref)) )
      {
        fprintf(stderr, "made: mug of %" PRIu64 " bytes (+%" PRIu64 " zeros)\r\n",
                        len_d[i_w], all_d - len_d[i_w]);
        ret_i = 0;
      }

      if ( u3_none != cob ) {
        u3z(cob);
      }
      u3z(ref);
      c3_free(byt_y);
    }
  }

  //  a clob of bytes, and out to a file again
  //
  {
    c3_d    siz_d = (3 * _MEG) + 11;
    c3_y*   byt_y = _fill(siz_d, 21);
    u3_weak   cob = u3a_clob_bytes(byt_y, siz_d);
    u3_atom   ref = u3i_bytes(siz_d, byt_y);
    c3_c    out_c[2048];
    c3_c    lnk_c[2048];

    snprintf(out_c, sizeof(out_c), "%s/out.bin", _T.pir_c);
    snprintf(lnk_c, sizeof(lnk_c), "%s/lnk.bin", _T.pir_c);

    if (  (u3_none == cob)
       || !u3a_clob_of(cob)
       || (1 != _count(_T.tmp_c))
       || !_same(cob, siz_d, byt_y)
       || (c3n == u3r_sing(cob, ref))
       || (u3r_mug(cob) != u3r_mug(ref)) )
    {
      fprintf(stderr, "made: clob of bytes\r\n");
      ret_i = 0;
    }
    else {
      struct stat buf_u;
      c3_y*       got_y;

      //  a new file
      //
      if (  (c3n == u3a_clob_send(cob, out_c))
         || !(got_y = _slurp(out_c, siz_d)) )
      {
        fprintf(stderr, "made: send\r\n");
        ret_i = 0;
      }
      else {
        if ( memcmp(got_y, byt_y, siz_d) ) {
          fprintf(stderr, "made: sent bytes differ\r\n");
          ret_i = 0;
        }
        c3_free(got_y);
      }

      //  over a file that's there, whose mode it keeps
      //
      {
        c3_y* oth_y = _fill(100, 5);

        _spit(out_c, 100, oth_y);
        c3_free(oth_y);
        u3_assert( 0 == chmod(out_c, 0640) );
      }

      if (  (c3n == u3a_clob_send(cob, out_c))
         || !(got_y = _slurp(out_c, siz_d)) )
      {
        fprintf(stderr, "made: send over a file\r\n");
        ret_i = 0;
      }
      else {
        if (  memcmp(got_y, byt_y, siz_d)
           || stat(out_c, &buf_u)
           || (0640 != (buf_u.st_mode & 0777)) )
        {
          fprintf(stderr, "made: sent over a file wrongly\r\n");
          ret_i = 0;
        }
        c3_free(got_y);
      }

      //  the file sent is its own: writing it leaves the clob alone
      //
      {
        c3_y* oth_y = _fill(siz_d, 77);

        _spit(out_c, siz_d, oth_y);
        c3_free(oth_y);

        if ( !_same(cob, siz_d, byt_y) ) {
          fprintf(stderr, "made: clob follows the file sent\r\n");
          ret_i = 0;
        }
      }

      //  not through a link, nor over a second name: the caller writes
      //
      u3_assert( 0 == symlink(out_c, lnk_c) );

      if ( c3y == u3a_clob_send(cob, lnk_c) ) {
        fprintf(stderr, "made: sent through a symlink\r\n");
        ret_i = 0;
      }

      u3_assert( 0 == unlink(lnk_c) );
      u3_assert( 0 == link(out_c, lnk_c) );

      if ( c3y == u3a_clob_send(cob, out_c) ) {
        fprintf(stderr, "made: sent over a linked file\r\n");
        ret_i = 0;
      }

      unlink(lnk_c);
      unlink(out_c);

      //  nothing of ours is left but the clob's own file
      //
      if ( 1 != _count(_T.tmp_c) ) {
        fprintf(stderr, "made: %" PRIc3_w " loose files after send\r\n",
                        _count(_T.tmp_c));
        ret_i = 0;
      }
    }

    //  an ordinary atom is not sent
    //
    if ( c3y == u3a_clob_send(ref, out_c) ) {
      fprintf(stderr, "made: sent a plain atom\r\n");
      ret_i = 0;
    }

    if ( u3_none != cob ) {
      u3z(cob);
    }
    u3z(ref);
    c3_free(byt_y);
  }

  if ( 0 != _count(_T.tmp_c) ) {
    fprintf(stderr, "made: files left\r\n");
    ret_i = 0;
  }

  return ret_i;
}

/* _test_wire(): a message carries a clob as a link, not as bytes.
*/
static c3_i
_test_wire(void)
{
  c3_d         len_d = (2 * _MEG) + 123;
  c3_y*        byt_y = _fill(len_d, 3);
  u3_weak        cob = _stage(len_d, byt_y);
  u3_noun        msg = u3nq(c3__poke, u3k(cob), u3i_string("between"), cob);
  u3_cue_xeno* sil_u = u3s_cue_xeno_init();
  c3_d         out_d;
  c3_y*        out_y;
  u3_weak        got;
  c3_i         ret_i = 1;

  u3_assert( (u3_none != cob) && u3a_clob_of(cob) );

  u3s_jam_wire(msg, &out_d, &out_y);

  //  twice in the noun, once on the wire: a hole and a backreference
  //
  if ( out_d > 256 ) {
    fprintf(stderr, "wire: %" PRIu64 " bytes for a clob\r\n", out_d);
    ret_i = 0;
  }

  if ( 1 != c3_sift_half(out_y + (out_d - 4)) ) {
    fprintf(stderr, "wire: %u holes\r\n", c3_sift_half(out_y + (out_d - 4)));
    ret_i = 0;
  }

  if ( 2 != _count(_T.tmp_c) ) {
    fprintf(stderr, "wire: no link for the receiver\r\n");
    ret_i = 0;
  }

  got = u3s_cue_wire(sil_u, out_d, out_y);

  if ( u3_none == got ) {
    fprintf(stderr, "wire: cue failed\r\n");
    ret_i = 0;
  }
  else {
    u3_noun one = u3h(u3t(got));
    u3_noun two = u3t(u3t(u3t(got)));

    if ( !u3a_clob_of(one) || (one != two) || (one == cob) ) {
      fprintf(stderr, "wire: receiver didn't adopt one clob of its own\r\n");
      ret_i = 0;
    }
    if ( !_same(one, len_d, byt_y) ) {
      fprintf(stderr, "wire: bytes differ\r\n");
      ret_i = 0;
    }

    //  each side owns its name
    //
    u3z(msg);

    if ( (1 != _count(_T.tmp_c)) || !_same(one, len_d, byt_y) ) {
      fprintf(stderr, "wire: receiver's clob died with the sender's\r\n");
      ret_i = 0;
    }

    //  and it's the noun that was sent
    //
    //    NB: equality unifies what it finds equal, and may free [one]
    //
    {
      u3_atom ref = u3i_bytes(len_d, byt_y);
      u3_noun exp = u3nq(c3__poke, u3k(ref), u3i_string("between"), ref);

      if ( c3n == u3r_sing(exp, got) ) {
        fprintf(stderr, "wire: noun differs\r\n");
        ret_i = 0;
      }
      u3z(exp);
    }

    u3z(got);
  }

  if ( 0 != _count(_T.tmp_c) ) {
    fprintf(stderr, "wire: %" PRIc3_w " files left\r\n", _count(_T.tmp_c));
    ret_i = 0;
  }

  //  a message that can't be read lets go of what was linked for it
  //
  {
    u3_weak oth = _stage(len_d, byt_y);
    u3_noun bad = u3nc(u3k(oth), oth);

    c3_free(out_y);
    u3s_jam_wire(bad, &out_d, &out_y);
    u3_assert( 2 == _count(_T.tmp_c) );

    //  corrupt the jam: its first byte, the cell tag
    //
    out_y[0] = 0xff;
    got = u3s_cue_wire(sil_u, out_d, out_y);

    if ( u3_none != got ) {
      //  whatever it parsed as, it isn't our noun; drop it
      u3z(got);
    }

    u3z(bad);

    if ( 0 != _count(_T.tmp_c) ) {
      fprintf(stderr, "wire: bad message leaks %" PRIc3_w " files\r\n",
                      _count(_T.tmp_c));
      ret_i = 0;
    }
  }

  //  a message without clobs is its jam and four bytes
  //
  {
    u3_noun pla = u3nt(1, 2, u3i_string("three"));
    c3_d  jam_d;
    c3_y* jam_y;

    c3_free(out_y);
    u3s_jam_wire(pla, &out_d, &out_y);
    u3s_jam_xeno(pla, &jam_d, &jam_y);

    if ( (out_d != (jam_d + 4)) || memcmp(out_y, jam_y, jam_d) ) {
      fprintf(stderr, "wire: plain message isn't its jam\r\n");
      ret_i = 0;
    }

    got = u3s_cue_wire(sil_u, out_d, out_y);

    if ( (u3_none == got) || (c3n == u3r_sing(pla, got)) ) {
      fprintf(stderr, "wire: plain message differs\r\n");
      ret_i = 0;
    }

    u3z(got); u3z(pla);
    c3_free(jam_y);
  }

  c3_free(out_y);
  c3_free(byt_y);
  u3s_cue_xeno_done(sil_u);
  return ret_i;
}

/* _lift_make(): on an inner road, the atom of [len] bytes of a pattern.
*/
static u3_noun
_lift_make(u3_noun len)
{
  c3_d    len_d = u3r_chub(0, len);
  c3_y*   byt_y = _fill(len_d, 9);
  u3_atom   pro = u3i_bytes(len_d, byt_y);

  u3_assert( &(u3H->rod_u) != u3R );
  u3_assert( !u3a_clob_of(pro) );

  c3_free(byt_y);
  return pro;
}

/* _test_lift(): a large atom that isn't a clob becomes one where it
**               arrives: on the home road, and in another process.
*/
static c3_i
_test_lift(void)
{
  c3_i ret_i = 1;

  //  computed on an inner road, and taken home
  //
  {
    c3_d    big_d = (2 * _MEG) + 77;
    c3_d    sma_d = _MEG - 1;
    c3_y*   big_y = _fill(big_d, 9);
    c3_y*   sma_y = _fill(sma_d, 9);
    u3_noun   big = u3m_soft(0, _lift_make, u3i_chub(big_d));
    u3_noun   sma = u3m_soft(0, _lift_make, u3i_chub(sma_d));

    if (  (c3n == u3du(big)) || (0 != u3h(big))
       || !u3a_clob_of(u3t(big))
       || !_same(u3t(big), big_d, big_y) )
    {
      fprintf(stderr, "lift: large atom didn't come home a clob\r\n");
      ret_i = 0;
    }
    else {
      u3_atom ref = u3i_bytes(big_d, big_y);

      if (  (u3r_mug(ref) != u3r_mug(u3t(big)))
         || (c3n == u3r_sing(ref, u3t(big))) )
      {
        fprintf(stderr, "lift: clob differs from its atom\r\n");
        ret_i = 0;
      }
      u3z(ref);
    }

    if (  (c3n == u3du(sma)) || (0 != u3h(sma))
       || u3a_clob_of(u3t(sma))
       || !_same(u3t(sma), sma_d, sma_y) )
    {
      fprintf(stderr, "lift: small atom came home wrong\r\n");
      ret_i = 0;
    }

    if ( 1 != _count(_T.tmp_c) ) {
      fprintf(stderr, "lift: %" PRIc3_w " files for one clob\r\n",
                      _count(_T.tmp_c));
      ret_i = 0;
    }

    u3z(big); u3z(sma);
    c3_free(big_y); c3_free(sma_y);

    if ( 0 != _count(_T.tmp_c) ) {
      fprintf(stderr, "lift: file outlives its clob\r\n");
      ret_i = 0;
    }
  }

  //  an ordinary atom, sent to another process
  //
  {
    c3_d         len_d = (2 * _MEG) + 5;
    c3_y*        byt_y = _fill(len_d, 4);
    u3_atom        big = u3i_bytes(len_d, byt_y);
    u3_atom        sma = u3i_bytes(_MEG - 1, byt_y);
    u3_noun        msg = u3nt(u3k(big), sma, big);
    u3_cue_xeno* sil_u = u3s_cue_xeno_init();
    c3_d         out_d;
    c3_y*        out_y;
    u3_weak        got;

    u3_assert( !u3a_clob_of(big) && !u3a_clob_of(sma) );

    u3s_jam_wire(msg, &out_d, &out_y);

    //  the large atom is left out once; the small one is written
    //
    if (  (out_d < _MEG) || (out_d > (_MEG + 256))
       || (1 != c3_sift_half(out_y + (out_d - 4)))
       || (1 != _count(_T.tmp_c)) )
    {
      fprintf(stderr, "lift: wire: %" PRIu64 " bytes, %u holes, %" PRIc3_w
                      " files\r\n", out_d,
                      c3_sift_half(out_y + (out_d - 4)), _count(_T.tmp_c));
      ret_i = 0;
    }

    got = u3s_cue_wire(sil_u, out_d, out_y);

    if ( u3_none == got ) {
      fprintf(stderr, "lift: wire: cue failed\r\n");
      ret_i = 0;
    }
    else {
      if (  !u3a_clob_of(u3h(got))
         || (u3h(got) != u3t(u3t(got)))
         || u3a_clob_of(u3h(u3t(got)))
         || !_same(u3h(got), len_d, byt_y)
         || (c3n == u3r_sing(msg, got)) )
      {
        fprintf(stderr, "lift: wire: receiver's noun is wrong\r\n");
        ret_i = 0;
      }
      u3z(got);
    }

    u3z(msg);
    c3_free(out_y);
    c3_free(byt_y);
    u3s_cue_xeno_done(sil_u);

    if ( 0 != _count(_T.tmp_c) ) {
      fprintf(stderr, "lift: wire: %" PRIc3_w " files left\r\n",
                      _count(_T.tmp_c));
      ret_i = 0;
    }
  }

  return ret_i;
}

/* _test_pack(): a clob survives |pack, wherever it lands.
*/
static c3_i
_test_pack(void)
{
  c3_d      len_d = (5 * _MEG) + 77;
  c3_y*     byt_y = _fill(len_d, 11);
  c3_y*     fil_y = _fill(4 * _MEG, 1);
  c3_i      ret_i = 1;

  //  a hole below the clob, of a size that makes its new place overlap
  //  its old one; and something live above it, to be moved over it
  //
  u3_atom     low = u3i_bytes(4 * _MEG, fil_y);
  u3_weak     cob = _stage(len_d, byt_y);
  u3_atom     hig = u3i_bytes(4 * _MEG, fil_y);
  u3_post   old_p;

  u3_assert( (u3_none != cob) && u3a_clob_of(cob) );

  old_p = u3a_to_off(cob);

  u3z(low);

  //  |pack moves what the roots reach
  //
  u3A->roc = u3nc(cob, hig);

  u3m_pack();

  cob = u3h(u3A->roc);
  hig = u3t(u3A->roc);

  if ( u3a_to_off(cob) >= old_p ) {
    fprintf(stderr, "pack: clob didn't move\r\n");
    ret_i = 0;
  }

  if ( !u3a_clob_of(cob) ) {
    fprintf(stderr, "pack: not a clob after\r\n");
    ret_i = 0;
  }
  else if (  (u3a_clob_mag != u3a_clob_of(cob)->mag_d)
          || (len_d != u3a_clob_of(cob)->len_d) )
  {
    fprintf(stderr, "pack: head page lost\r\n");
    ret_i = 0;
  }

  if ( !_same(cob, len_d, byt_y) ) {
    fprintf(stderr, "pack: clob bytes differ\r\n");
    ret_i = 0;
  }

  if ( !_same(hig, 4 * _MEG, fil_y) ) {
    fprintf(stderr, "pack: neighbor bytes differ\r\n");
    ret_i = 0;
  }

  //  the pages it left are ordinary: fill the heap back in over them
  //
  {
    u3_atom agn = u3i_bytes(4 * _MEG, fil_y);
    u3_atom mor = u3i_bytes(len_d, byt_y);

    if ( !_same(agn, 4 * _MEG, fil_y) || !_same(mor, len_d, byt_y) ) {
      fprintf(stderr, "pack: vacated pages unusable\r\n");
      ret_i = 0;
    }
    if ( !_same(cob, len_d, byt_y) ) {
      fprintf(stderr, "pack: clob clobbered\r\n");
      ret_i = 0;
    }
    u3z(agn); u3z(mor);
  }

  //  a second pack with nothing to move
  //
  u3m_pack();
  cob = u3h(u3A->roc);

  if ( !u3a_clob_of(cob) || !_same(cob, len_d, byt_y) ) {
    fprintf(stderr, "pack: clob lost in a pack that moves nothing\r\n");
    ret_i = 0;
  }

  u3z(u3A->roc);
  u3A->roc = 0;

  if ( 0 != _count(_T.tmp_c) ) {
    fprintf(stderr, "pack: file outlives its atom\r\n");
    ret_i = 0;
  }

  c3_free(byt_y);
  c3_free(fil_y);
  return ret_i;
}

/* _test_grab(): the mark and sweep know a clob by its atom.
*/
static c3_i
_test_grab(void)
{
  c3_d    len_d = (2 * _MEG) + 9;
  c3_y*   byt_y = _fill(len_d, 5);
  u3_weak   cob = _stage(len_d, byt_y);
  c3_i    ret_i = 1;

  u3_assert( (u3_none != cob) && u3a_clob_of(cob) );

  //  reached from a root: kept, and not a leak
  //
  u3C.wag_h |= u3o_leak_crash;
  u3m_grab(cob);

  if ( !u3a_clob_of(cob) || !_same(cob, len_d, byt_y) ) {
    fprintf(stderr, "grab: live clob swept\r\n");
    ret_i = 0;
  }

  //  counting references
  //
  u3C.wag_h |= u3o_debug_ram;
  u3m_grab(cob);
  u3C.wag_h &= ~u3o_debug_ram;

  if ( !u3a_clob_of(cob) || !_same(cob, len_d, byt_y) || (1 != u3a_use(cob)) ) {
    fprintf(stderr, "grab: live clob miscounted\r\n");
    ret_i = 0;
  }

  //  not reached: swept as a leak, and its file with it
  //
  u3C.wag_h &= ~u3o_leak_crash;
  u3m_grab();

  if ( 0 != _count(_T.tmp_c) ) {
    fprintf(stderr, "grab: leaked clob keeps its file\r\n");
    ret_i = 0;
  }

  c3_free(byt_y);
  return ret_i;
}

static c3_w _pro_w;

static void
_promote(void* ptr_v)
{
  (void)ptr_v;
  _pro_w++;
}

/* _hole_put(), _hole_get(): leave clobs out of a jam as the log does.
*/
static c3_o
_hole_put(void* ptr_v, u3_atom a, u3a_hole* hol_u)
{
  struct { c3_i* fid_i; c3_w num_w; }* fid_u = ptr_v;

  return u3a_clob_pin(a, hol_u, &fid_u->fid_i, &fid_u->num_w);
}

static u3_weak
_hole_get(void* ptr_v, const u3a_hole* hol_u)
{
  (void)ptr_v;
  return u3a_clob_load(hol_u);
}

/* _save_one(): in a process of its own: boot a pier, pin a clob as the
**              log would, hold another only in state, and save.
*/
static void
_save_one(c3_c* pir_c, c3_c* epo_c, c3_d len_d, c3_h wag_h)
{
  c3_c  src_c[2048];
  c3_y* one_y = _fill(len_d, 21);
  c3_y* two_y = _fill(len_d, 22);
  u3_weak one, two;
  c3_d  got_d;

  u3C.wag_h |= wag_h;

  u3m_boot(pir_c, (size_t)1 << 28);
  u3a_clob_init(pir_c, c3y);
  u3a_clob_home(epo_c, _promote, 0);

  snprintf(src_c, sizeof(src_c), "%s/src.bin", pir_c);

  _spit(src_c, len_d, one_y);
  one = u3a_clob_file(src_c, &got_d);
  _spit(src_c, len_d, two_y);
  two = u3a_clob_file(src_c, &got_d);

  u3_assert( (u3_none != one) && u3a_clob_of(one) );
  u3_assert( (u3_none != two) && u3a_clob_of(two) );

  //  the log names [one]: a jam with a hole, the file pinned and to sync
  //
  {
    struct { c3_i* fid_i; c3_w num_w; } fid_u = {0};
    u3a_hole* hol_u;
    c3_w      num_w;
    c3_d      jam_d;
    c3_y*     jam_y;
    c3_c      pax_c[2048];
    c3_i      fid_i;

    u3s_jam_hole(one, _hole_put, &fid_u, &jam_d, &jam_y, &hol_u, &num_w);

    u3_assert( 1 == num_w );
    u3_assert( 1 == _pro_w );
    u3_assert( 1 == fid_u.num_w );
    u3_assert( jam_d < 16 );
    u3_assert( u3a_clob_of(one)->fag_d & u3a_clob_fag_pin );

    for ( c3_w i_w = 0; i_w < fid_u.num_w; i_w++ ) {
      u3_assert( -1 != c3_sync(fid_u.fid_i[i_w]) );
      close(fid_u.fid_i[i_w]);
    }
    c3_free(fid_u.fid_i);

    //  the parent replays this
    //
    snprintf(pax_c, sizeof(pax_c), "%s/jam.bin", pir_c);
    _spit(pax_c, jam_d, jam_y);

    {
      c3_y hol_y[u3a_hole_size];
      u3a_hole_etch(&hol_u[0], hol_y);
      snprintf(pax_c, sizeof(pax_c), "%s/hole.bin", pir_c);
      _spit(pax_c, u3a_hole_size, hol_y);
    }

    (void)fid_i;
    c3_free(jam_y);
    c3_free(hol_u);
  }

  //  [two] is still loose; the snapshot pins it
  //
  u3_assert( !(u3a_clob_of(two)->fag_d & u3a_clob_fag_pin) );

  u3A->roc   = u3nc(one, two);
  u3A->eve_d = 1;

  u3m_save();

  u3_assert( 1 == _pro_w );
  u3_assert( u3a_clob_of(two)->fag_d & u3a_clob_fag_pin );
  u3_assert( u3a_clob_of(one)->fag_d & u3a_clob_fag_syn );
  u3_assert( u3a_clob_of(two)->fag_d & u3a_clob_fag_syn );

  //  mapped again after the save
  //
  u3_assert( _same(u3h(u3A->roc), len_d, one_y) );
  u3_assert( _same(u3t(u3A->roc), len_d, two_y) );

  //  a second save, with nothing new to pin, changes nothing
  //
  u3A->eve_d = 2;
  u3m_save();
  u3_assert( _same(u3h(u3A->roc), len_d, one_y) );
  u3_assert( _same(u3t(u3A->roc), len_d, two_y) );

  //  no clean shutdown: the snapshot is all that's left
  //
  _exit(0);
}

/* _save_peek(): in a process of its own: boot the pier as a command
**               that only reads does, the store told the epoch and
**               nothing else. the clobs are there; nothing is written.
*/
static void
_save_peek(c3_c* pir_c, c3_c* epo_c, c3_d len_d, c3_h wag_h)
{
  c3_y* one_y = _fill(len_d, 21);
  c3_y* two_y = _fill(len_d, 22);

  u3C.wag_h |= wag_h;

  u3a_clob_home(epo_c, 0, 0);
  u3m_boot(pir_c, (size_t)1 << 28);

  u3_assert( c3n == u3a_clob_live() );
  u3_assert( 2 == u3A->eve_d );
  u3_assert( u3a_clob_of(u3h(u3A->roc)) && u3a_clob_of(u3t(u3A->roc)) );
  u3_assert( _same(u3h(u3A->roc), len_d, one_y) );
  u3_assert( _same(u3t(u3A->roc), len_d, two_y) );

  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();

  _exit(0);
}

/* _save_two(): in a process of its own: boot the pier again.
*/
static void
_save_two(c3_c* pir_c, c3_c* epo_c, c3_d len_d, c3_h wag_h)
{
  c3_y* one_y = _fill(len_d, 21);
  c3_y* two_y = _fill(len_d, 22);
  u3_noun one, two;

  u3C.wag_h |= wag_h;

  u3a_clob_init(pir_c, c3y);
  u3a_clob_wipe();
  u3a_clob_home(epo_c, 0, 0);
  u3m_boot(pir_c, (size_t)1 << 28);

  u3_assert( 2 == u3A->eve_d );
  u3_assert( c3y == u3du(u3A->roc) );

  one = u3h(u3A->roc);
  two = u3t(u3A->roc);

  u3_assert( u3a_clob_of(one) && u3a_clob_of(two) );
  u3_assert( _same(one, len_d, one_y) );
  u3_assert( _same(two, len_d, two_y) );

  {
    u3_atom ref = u3i_bytes(len_d, one_y);
    u3_assert( u3r_mug(ref) == u3r_mug(one) );
    u3_assert( c3y == u3r_sing(ref, one) );
    u3z(ref);
  }

  //  replay the logged jam: the hole loads the pinned file
  //
  {
    c3_c         pax_c[2048];
    c3_y         jam_y[16];
    c3_y         hol_y[u3a_hole_size];
    u3a_hole     hol_u;
    ssize_t      jam_i;
    c3_i         fid_i;
    u3_cue_xeno* sil_u = u3s_cue_xeno_init();
    u3_weak        got;

    snprintf(pax_c, sizeof(pax_c), "%s/jam.bin", pir_c);
    fid_i = open(pax_c, O_RDONLY);
    u3_assert( fid_i >= 0 );
    jam_i = read(fid_i, jam_y, sizeof(jam_y));
    u3_assert( jam_i > 0 );
    close(fid_i);

    snprintf(pax_c, sizeof(pax_c), "%s/hole.bin", pir_c);
    fid_i = open(pax_c, O_RDONLY);
    u3_assert( fid_i >= 0 );
    u3_assert( u3a_hole_size == read(fid_i, hol_y, u3a_hole_size) );
    close(fid_i);

    u3a_hole_sift(&hol_u, hol_y);

    got = u3s_cue_hole(sil_u, (c3_d)jam_i, jam_y, &hol_u, 1, _hole_get, 0);

    u3_assert( u3_none != got );
    u3_assert( u3a_clob_of(got) && (got != one) );
    u3_assert( c3y == u3r_sing(got, one) );
    u3_assert( u3a_clob_of(got)->fag_d & u3a_clob_fag_pin );

    //  a hole the jam never reaches is an error
    //
    {
      u3a_hole two_u[2] = { hol_u, hol_u };
      two_u[1].bit_d = 1ULL << 40;

      u3_assert( u3_none == u3s_cue_hole(sil_u, (c3_d)jam_i, jam_y,
                                         two_u, 2, _hole_get, 0) );
    }

    //  so is a file of the wrong length
    //
    {
      u3a_hole bad_u = hol_u;
      bad_u.len_d -= 1;

      u3_assert( u3_none == u3s_cue_hole(sil_u, (c3_d)jam_i, jam_y,
                                         &bad_u, 1, _hole_get, 0) );
    }

    u3z(got);
    u3s_cue_xeno_done(sil_u);
  }

  //  freed, a pinned clob keeps its file: the epoch may name it
  //
  u3z(u3A->roc);
  u3A->roc   = 0;
  u3A->eve_d = 3;
  u3m_save();

  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();

  _exit(0);
}

/* _test_save(): clobs across a snapshot and a restart, with the loom
**               kept as [wag_h] says: mapped from the image on demand,
**               read from it whole (u3o_no_demand), or with its dirty
**               pages in a file (u3o_swap).
*/
static c3_i
_test_save(c3_h wag_h)
{
  c3_c* pir_c = _tmpdir();
  c3_c  epo_c[2048];
  c3_c  img_c[2048];
  c3_c  tmp_c[2048];
  c3_d  len_d = (6 * _MEG) + 1;
  c3_i  ret_i = 1;
  c3_i  sas_i;
  pid_t pid_i;

  snprintf(epo_c, sizeof(epo_c), "%s/epoch", pir_c);
  snprintf(img_c, sizeof(img_c), "%s/.urb/chk/image.bin", pir_c);
  snprintf(tmp_c, sizeof(tmp_c), "%s/.urb/clob", pir_c);
  u3_assert( 0 == mkdir(epo_c, 0700) );

  if ( !(pid_i = fork()) ) {
    _save_one(pir_c, epo_c, len_d, wag_h);
  }

  u3_assert( pid_i == waitpid(pid_i, &sas_i, 0) );

  if ( !WIFEXITED(sas_i) || WEXITSTATUS(sas_i) ) {
    fprintf(stderr, "save: first boot failed\r\n");
    ret_i = 0;
  }
  else {
    struct stat buf_u;

    //  both files are in the epoch, none loose, and the image holds
    //  neither: it spans the twelve megabytes of clob, and stores none
    //
    if ( 2 != _count(epo_c) ) {
      fprintf(stderr, "save: %" PRIc3_w " files in the epoch\r\n", _count(epo_c));
      ret_i = 0;
    }
    if ( 0 != _count(tmp_c) ) {
      fprintf(stderr, "save: %" PRIc3_w " loose files\r\n", _count(tmp_c));
      ret_i = 0;
    }
    if (  stat(img_c, &buf_u)
       || ((c3_d)buf_u.st_size < (2 * len_d))
       || ((((c3_d)buf_u.st_blocks * 512) + (2 * len_d) - (2 * _MEG))
           > (c3_d)buf_u.st_size) )
    {
      fprintf(stderr, "save: image of %" PRIu64 " bytes holds %" PRIu64 "\r\n",
                      (c3_d)buf_u.st_size, (c3_d)buf_u.st_blocks * 512);
      ret_i = 0;
    }

    if ( !(pid_i = fork()) ) {
      _save_peek(pir_c, epo_c, len_d, wag_h);
    }

    u3_assert( pid_i == waitpid(pid_i, &sas_i, 0) );

    if ( !WIFEXITED(sas_i) || WEXITSTATUS(sas_i) ) {
      fprintf(stderr, "save: read-only boot failed\r\n");
      ret_i = 0;
    }

    if ( !(pid_i = fork()) ) {
      _save_two(pir_c, epo_c, len_d, wag_h);
    }

    u3_assert( pid_i == waitpid(pid_i, &sas_i, 0) );

    if ( !WIFEXITED(sas_i) || WEXITSTATUS(sas_i) ) {
      fprintf(stderr, "save: second boot failed\r\n");
      ret_i = 0;
    }
    else if ( 2 != _count(epo_c) ) {
      fprintf(stderr, "save: a pinned file was removed\r\n");
      ret_i = 0;
    }
  }

  _rmtree(pir_c);
  c3_free(pir_c);
  return ret_i;
}

/* main(): run all test cases.
*/
int
main(int argc, char* argv[])
{
  (void)argc; (void)argv;

  //  first, and in processes of its own: it boots a pier
  //
  if ( !_test_save(0) ) {
    fprintf(stderr, "test clob save: failed\r\n");
    exit(1);
  }

  if ( !_test_save(u3o_no_demand) ) {
    fprintf(stderr, "test clob save (no demand paging): failed\r\n");
    exit(1);
  }

  if ( !_test_save(u3o_swap) ) {
    fprintf(stderr, "test clob save (swap): failed\r\n");
    exit(1);
  }

  u3m_boot_lite((size_t)1 << 28);

  {
    c3_c pax_c[2048];

    _T.pir_c = _tmpdir();

    snprintf(pax_c, sizeof(pax_c), "%s/.urb", _T.pir_c);
    u3_assert( 0 == mkdir(pax_c, 0700) );
    snprintf(pax_c, sizeof(pax_c), "%s/.urb/clob", _T.pir_c);
    _T.tmp_c = strdup(pax_c);
    snprintf(pax_c, sizeof(pax_c), "%s/src.bin", _T.pir_c);
    _T.src_c = strdup(pax_c);

    u3a_clob_init(_T.pir_c, c3n);
    u3_assert( c3y == u3a_clob_live() );
  }

  if ( !_test_mint() ) {
    fprintf(stderr, "test clob mint: failed\r\n");
    exit(1);
  }

  if ( !_test_norm() ) {
    fprintf(stderr, "test clob norm: failed\r\n");
    exit(1);
  }

  if ( !_test_made() ) {
    fprintf(stderr, "test clob made: failed\r\n");
    exit(1);
  }

  if ( !_test_wire() ) {
    fprintf(stderr, "test clob wire: failed\r\n");
    exit(1);
  }

  if ( !_test_lift() ) {
    fprintf(stderr, "test clob lift: failed\r\n");
    exit(1);
  }

  if ( !_test_pack() ) {
    fprintf(stderr, "test clob pack: failed\r\n");
    exit(1);
  }

  if ( !_test_grab() ) {
    fprintf(stderr, "test clob grab: failed\r\n");
    exit(1);
  }

  //  GC, failing on a leak
  //
  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();

  if ( 0 != _count(_T.tmp_c) ) {
    fprintf(stderr, "test clob: files left behind\r\n");
    exit(1);
  }

  _rmtree(_T.pir_c);

  fprintf(stderr, "test clob: ok\r\n");
  return 0;
}

#endif /* ifndef U3A_CLOB */
