/// @file

#include "jets/q.h"
#include "jets/u.h"
#include "jets/w.h"

#include "noun.h"
#include "urcrypt.h"

  /* _ed_deco(): c3y if [pub_y] decodes as a point. +slar (and +shar,
  **             through it) takes (need (deco pub)) and exits if it
  **             doesn't; urcrypt takes its y as it is.
  */
  static c3_o
  _ed_deco(const c3_y pub_y[32])
  {
    c3_y tmp_y[32];

    memcpy(tmp_y, pub_y, 32);
    return ( 0 == urcrypt_ed_point_neg(tmp_y) ) ? c3y : c3n;
  }

  static u3_atom
  _cqee_shar(u3_atom pub, u3_atom sed)
  {
    c3_y pub_y[32], sed_y[32];

    if ( 0 != u3r_bytes_fit(32, pub_y, pub) ) {
      return u3m_bail(c3__exit);
    }
    else if ( 0 != u3r_bytes_fit(32, sed_y, sed) ) {
      // hoon calls luck, which crashes
      return u3m_bail(c3__exit);
    }
    else if ( c3n == _ed_deco(pub_y) ) {
      return u3m_bail(c3__exit);
    }
    else {
      c3_y shr_y[32];
      urcrypt_ed_shar(pub_y, sed_y, shr_y);
      return u3i_bytes(32, shr_y);
    }
  }

  u3_noun
  u3wee_shar(u3_noun cor)
  {
    u3_noun pub, sed;

    pub = u3h(u3h(u3t(cor)));
    sed = u3t(u3h(u3t(cor)));

    if ( (c3n == u3ud(pub)) ||
         (c3n == u3ud(sed)) )
    {
      return u3m_bail(c3__exit);
    } else {
      return _cqee_shar(pub, sed);
    }
  }

/* u3uee_shar(): array driver of u3wee_shar.
*/
u3_noun
u3uee_shar(u3_noun* arg)
{
  if (  (c3n == u3ud(arg[0]))
     || (c3n == u3ud(arg[1])) )
  {
    return u3m_bail(c3__exit);
  }
  return _cqee_shar(arg[0], arg[1]);
}

  static u3_atom
  _cqee_slar(u3_atom pub, u3_atom sek)
  {
    c3_y pub_y[32], sek_y[64];

    if ( 0 != u3r_bytes_fit(32, pub_y, pub) ) {
      return u3m_bail(c3__exit);
    }
    else if ( 0 != u3r_bytes_fit(64, sek_y, sek) ) {
      return u3m_bail(c3__exit);
    }
    else if ( c3n == _ed_deco(pub_y) ) {
      return u3m_bail(c3__exit);
    }
    else {
      c3_y shr_y[32];
      urcrypt_ed_slar(pub_y, sek_y, shr_y);
      return u3i_bytes(32, shr_y);
    }
  }

  u3_noun
  u3wee_slar(u3_noun cor)
  {
    u3_noun pub, sek;

    pub = u3h(u3h(u3t(cor)));
    sek = u3t(u3h(u3t(cor)));

    if ( (c3n == u3ud(pub)) ||
         (c3n == u3ud(sek)) )
    {
      return u3m_bail(c3__exit);
    } else {
      return _cqee_slar(pub, sek);
    }
  }

/* u3uee_slar(): array driver of u3wee_slar.
*/
u3_noun
u3uee_slar(u3_noun* arg)
{
  if (  (c3n == u3ud(arg[0]))
     || (c3n == u3ud(arg[1])) )
  {
    return u3m_bail(c3__exit);
  }
  return _cqee_slar(arg[0], arg[1]);
}
