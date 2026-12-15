/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

static c3_d
_hew_in(c3_g     a_g,
        c3_d   pos_d,
        u3_atom  vat,
        u3_noun  sam,
        u3_noun* out)
{
  u3_noun h, t, *l, *r;

  while ( c3y == u3r_cell(sam, &h, &t) ) {
    *out  = u3i_defcons(&l, &r);
    pos_d = _hew_in(a_g, pos_d, vat, h, l);
    sam   = t;
    out   = r;
  }

  if ( !sam ) {
    *out = 0;
    return pos_d;
  }
  else {
    c3_d wid_d, new_d;

    if (  (c3n == u3r_safe_chub(sam, &wid_d))
       || ((new_d = pos_d + wid_d) < pos_d) )
    {
      return u3m_bail(c3__fail);
    }

    //  whole bytes of a far atom: a slice, with nothing copied
    //
    if (  u3r_is_far(vat)
       && (new_d <= ((c3_d_max >> 1) >> a_g))
       && !((pos_d << a_g) & 7)
       && !((wid_d << a_g) & 7) )
    {
      *out = u3i_far_cut(vat, (pos_d << a_g) >> 3, (wid_d << a_g) >> 3);
    }
    else if ( (pos_d > c3_w_max) || (wid_d > c3_w_max) ) {
      //  past the end of any atom that isn't far
      //
      if ( pos_d >= u3r_met_d(a_g, vat) ) {
        *out = 0;
      }
      else {
        return u3m_bail(c3__fail);
      }
    }
    else {
      u3i_slab sab_u;

      u3i_slab_init(&sab_u, a_g, wid_d);
      u3r_chop(a_g, (c3_w)pos_d, (c3_w)wid_d, 0, sab_u.buf_w, vat);

      *out = u3i_slab_mint(&sab_u);
    }
    return new_d;
  }
}

u3_noun
u3qc_hew(u3_atom boq,
         u3_atom sep,
         u3_atom vat,
         u3_noun sam)
{
  c3_d pos_d;

  if ( !_(u3a_is_cat(boq)) || (boq >= u3a_word_bits) ) {
    return u3m_bail(c3__fail);
  }

  if ( c3n == u3r_safe_chub(sep, &pos_d) ) {
    return u3m_bail(c3__fail);
  }

  u3_noun pro;
  pos_d = _hew_in((c3_g)boq, pos_d, vat, sam, &pro);
  return u3nt(pro, boq, u3i_chub(pos_d));
}

u3_noun
u3wc_hew(u3_noun cor)
{
  u3_atom boq, sep, vat;
  u3_noun sam;
  {
    u3_noun pay = u3t(cor);
    u3_noun con = u3t(pay);
    u3_noun gat = u3t(con);       // outer gate
    u3_noun cam = u3h(u3t(gat));  // outer sample
    u3_noun   d = u3h(con);

    boq = u3x_atom(u3h(d));
    sep = u3x_atom(u3t(d));
    vat = u3x_atom(u3t(cam));
    sam = u3h(pay);
  }

  return u3qc_hew(boq, sep, vat, sam);
}
