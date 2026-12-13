/// @file

#include "jets/q.h"
#include "jets/u.h"
#include "jets/w.h"

#include "noun.h"
#include "urcrypt.h"

  /* _scap_bytes(): [pub] plus the base point times [sca] with its top bit
  **                 cleared, as +scap: c3n if [pub] isn't a point (the
  **                 formula's (need (deco pub)) exits).
  */
  static c3_o
  _scap_bytes(c3_y pub_y[32], const c3_y sca_y[32])
  {
    c3_y n_y[32], nab_y[32];

    memcpy(n_y, sca_y, 32);
    n_y[31] &= 0x7f;

    if (  (0 != urcrypt_ed_scalarmult_base(n_y, nab_y))
       || (0 != urcrypt_ed_point_add(pub_y, nab_y, pub_y)) )
    {
      return c3n;
    }
    return c3y;
  }

  static u3_atom
  _cqee_scad(u3_atom pub, u3_atom sek, u3_atom sca)
  {
    c3_y pub_y[32];
    c3_y sek_y[64];
    c3_y sca_y[32];

    if ( 0 != u3r_bytes_fit(32, pub_y, pub) ) {
      // hoon explicitly crashes on mis-size
      return u3m_bail(c3__exit);
    }
    if ( 0 != u3r_bytes_fit(64, sek_y, sek) ) {
      // hoon explicitly crashes on mis-size
      return u3m_bail(c3__exit);
    }
    if ( 0 != u3r_bytes_fit(32, sca_y, sca) ) {
      // hoon explicitly crashes on mis-size
      return u3m_bail(c3__exit);
    }
    //  +scad is [(scap pub sca) (scas sek sca)]: the public key is
    //  pub's sum, not derived from the private key's
    //
    else if ( c3n == _scap_bytes(pub_y, sca_y) ) {
      return u3m_bail(c3__exit);
    }
    else {
      urcrypt_ed_add_scalar_private(sek_y, sca_y);
      return u3nc(u3i_bytes(32, pub_y), u3i_bytes(64, sek_y));
    }
  }

  u3_noun
  u3wee_scad(u3_noun cor)
  {
    u3_noun pub, sek, sca;
    pub = u3h(u3h(u3t(cor)));
    sek = u3h(u3t(u3h(u3t(cor))));
    sca = u3t(u3t(u3h(u3t(cor))));

    if ( (c3n == u3ud(pub)) ||
         (c3n == u3ud(sek)) ||
         (c3n == u3ud(sca)) ) {
      return u3m_bail(c3__exit);
    }
    else {
      return _cqee_scad(pub, sek, sca);
    }
  }

/* u3uee_scad(): array driver of u3wee_scad.
*/
u3_noun
u3uee_scad(u3_noun* arg)
{
  if (  (c3n == u3ud(arg[0]))
     || (c3n == u3ud(arg[1]))
     || (c3n == u3ud(arg[2])) )
  {
    return u3m_bail(c3__exit);
  }
  return _cqee_scad(arg[0], arg[1], arg[2]);
}

  static u3_atom
  _cqee_scas(u3_atom sek, u3_atom sca)
  {
    c3_y sek_y[64];
    c3_y sca_y[32];

    if ( 0 != u3r_bytes_fit(64, sek_y, sek) ) {
      // hoon explicitly crashes on mis-size
      return u3m_bail(c3__exit);
    }
    if ( 0 != u3r_bytes_fit(32, sca_y, sca) ) {
      // hoon explicitly crashes on mis-size
      return u3m_bail(c3__exit);
    }
    else {
      urcrypt_ed_add_scalar_private(sek_y, sca_y);
      return u3i_bytes(64, sek_y);
    }
  }

  u3_noun
  u3wee_scas(u3_noun cor)
  {
    u3_noun sek, sca;
    sek = u3h(u3h(u3t(cor)));
    sca = u3t(u3h(u3t(cor)));

    if ( (c3n == u3ud(sek)) ||
         (c3n == u3ud(sca)) ) {
      return u3m_bail(c3__exit);
    }
    else {
      return _cqee_scas(sek, sca);
    }
  }

/* u3uee_scas(): array driver of u3wee_scas.
*/
u3_noun
u3uee_scas(u3_noun* arg)
{
  if (  (c3n == u3ud(arg[0]))
     || (c3n == u3ud(arg[1])) )
  {
    return u3m_bail(c3__exit);
  }
  return _cqee_scas(arg[0], arg[1]);
}

  static u3_atom
  _cqee_scap(u3_atom pub, u3_atom sca)
  {
    c3_y pub_y[32];
    c3_y sca_y[32];

    if ( 0 != u3r_bytes_fit(32, pub_y, pub) ) {
      // hoon explicitly crashes on mis-size
      return u3m_bail(c3__exit);
    }
    if ( 0 != u3r_bytes_fit(32, sca_y, sca) ) {
      // hoon explicitly crashes on mis-size
      return u3m_bail(c3__exit);
    }
    else if ( c3n == _scap_bytes(pub_y, sca_y) ) {
      return u3m_bail(c3__exit);
    }
    else {
      return u3i_bytes(32, pub_y);
    }
  }

  u3_noun
  u3wee_scap(u3_noun cor)
  {
    u3_noun pub, sca;
    pub = u3h(u3h(u3t(cor)));
    sca = u3t(u3h(u3t(cor)));

    if ( (c3n == u3ud(pub)) ||
         (c3n == u3ud(sca)) ) {
      return u3m_bail(c3__exit);
    }
    else {
      return _cqee_scap(pub, sca);
    }
  }

/* u3uee_scap(): array driver of u3wee_scap.
*/
u3_noun
u3uee_scap(u3_noun* arg)
{
  if (  (c3n == u3ud(arg[0]))
     || (c3n == u3ud(arg[1])) )
  {
    return u3m_bail(c3__exit);
  }
  return _cqee_scap(arg[0], arg[1]);
}


