/// @file

#include "jets/q.h"
#include "jets/u.h"
#include "jets/w.h"

#include "noun.h"
#include "murmur3.h"

/* _muk(): murmur3 of the first [len_h] bytes of [key], which is taken
**         to have zeros past its end.
*/
static u3_noun
_muk(u3_atom sed, c3_h len_h, u3_atom key)
{
  c3_h  key_h = u3r_met(3, key);
  c3_h  sed_h = u3r_half(0, sed);
  c3_o  loc_o = c3n;
  c3_y* key_y = 0;
  c3_h  out_h;

  //  if we're hashing more bytes than we have, allocate and copy
  //  to ensure trailing null bytes
  //
  if ( len_h > key_h ) {
    loc_o = c3y;
    key_y = u3a_calloc(sizeof(c3_y), len_h);
    u3r_bytes(0, len_h, key_y, key);
  }
  else if ( len_h > 0 ) {
    //  XX assumes little-endian
    //
    key_y = ( c3y == u3a_is_cat(key) )
            ? (c3_y*)&key
            : (c3_y*)((u3a_atom*)u3a_to_ptr(key))->buf_w;
  }

  MurmurHash3_x86_32(key_y, len_h, sed_h, &out_h);

  if ( c3y == loc_o ) {
    u3a_free(key_y);
  }

  return u3i_halfs(1, &out_h);
}

/* u3qc_muk(): +muk, from kelvin 136: the arm cuts its blocks and its
**             tail out of the key, so any length will do, longer than
**             the key or shorter.
**
**   XX: murmur3 only 32 bit lengths...
*/
u3_noun
u3qc_muk(u3_atom sed,
         u3_atom len,
         u3_atom key)
{
  if ( len > u3a_direct_max_h ) {
    return u3m_bail(c3__fail);
  }
  else {
    return _muk(sed, (c3_h)len, key);
  }
}

/* u3qc_muk_137(): +muk, to kelvin 137: the arm pads the key to [len]
**                 bytes by subtracting its length, and indexes the
**                 key's own 32-bit blocks. so it crashes on a key
**                 longer than [len], and on a [len] that reaches a
**                 block or more past the key.
*/
u3_noun
u3qc_muk_137(u3_atom sed,
             u3_atom len,
             u3_atom key)
{
  if ( len > u3a_direct_max_h ) {
    return u3m_bail(c3__fail);
  }
  else {
    c3_h len_h = (c3_h)len;

    if (  (u3r_met(3, key) > len_h)
       || ((len_h >> 2) > u3r_met(5, key)) )
    {
      return u3m_bail(c3__exit);
    }
    return _muk(sed, len_h, key);
  }
}

/* _muk_sam(): the sample of either.
*/
static void
_muk_sam(u3_noun cor, u3_noun* sed, u3_noun* len, u3_noun* key)
{
  u3x_mean(cor, {u3x_sam_2, sed},
                {u3x_sam_6, len},
                {u3x_sam_7, key});

  if (  (c3n == u3ud(*sed))
     || (c3n == u3ud(*len))
     || (c3n == u3ud(*key)) )
  {
    u3m_bail(c3__exit);
  }
}

u3_noun
u3wc_muk(u3_noun cor)
{
  u3_noun sed, len, key;

  _muk_sam(cor, &sed, &len, &key);
  return u3qc_muk(sed, len, key);
}

u3_noun
u3wc_muk_137(u3_noun cor)
{
  u3_noun sed, len, key;

  _muk_sam(cor, &sed, &len, &key);
  return u3qc_muk_137(sed, len, key);
}

/* u3uc_muk(): array driver of u3wc_muk.
*/
u3_noun
u3uc_muk(u3_noun* arg)
{
  if (  (c3n == u3ud(arg[0]))
     || (c3n == u3ud(arg[1]))
     || (c3n == u3ud(arg[2])) )
  {
    return u3m_bail(c3__exit);
  }
  return u3qc_muk(arg[0], arg[1], arg[2]);
}
