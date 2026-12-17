/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

u3_noun
u3qc_lsh(u3_atom a,
         u3_atom b,
         u3_atom c)
{
  if ( !_(u3a_is_cat(a)) || (a >= 64) ) {
    return u3m_bail(c3__fail);
  }
  //  whole bytes before a far atom, or enough of them that the result
  //  is one: zeros, which are no file's, and the atom
  //
  else if (  (a >= 3) && (0 != c)
          && (  u3r_is_far(c)
             || ( !_(u3a_is_cat(b)) && _(u3ud(b)) )
             || ( _(u3a_is_cat(b))
               && _(u3a_far_fits((c3_d)b << (a - 3))) ) ) )
  {
    u3i_bond bon_u;
    c3_d     pad_d;

    if ( !u3r_bloq_bytes((c3_g)a, b, &pad_d) ) {
      return u3m_bail(c3__fail);
    }
    u3i_bond_init(&bon_u);
    u3i_bond_atom(&bon_u, 0, 0, pad_d);
    u3i_bond_atom(&bon_u, c, 0, u3r_met_d(3, c));
    return u3i_bond_mint(&bon_u);
  }
  else if ( !_(u3a_is_cat(b)) || (a >= u3a_word_bits) ) {
    return u3m_bail(c3__fail);
  }
  else {
    c3_g a_g   = a;
    c3_w b_w   = b;
    c3_w len_w = u3r_met(a_g, c);

    if ( 0 == len_w ) {
      return 0;
    }
    else if ( (b_w + len_w) < len_w ) {
      return u3m_bail(c3__exit);
    }
    else {
      u3i_slab sab_u;
      u3i_slab_bare(&sab_u, a_g, (b_w + len_w));

      //  zeros below [c]: a chop from 0 sets its span to zero
      //
      u3r_chop(a_g, 0, b_w, 0, sab_u.buf_w, 0);
      u3r_chop(a_g, 0, len_w, b_w, sab_u.buf_w, c);

      return u3i_slab_mint(&sab_u);
    }
  }
}

u3_noun
u3wc_lsh(u3_noun cor)
{
  u3_atom bloq, step;
  u3_noun a, b;
  u3x_mean(cor, {u3x_sam_2, &a},
                {u3x_sam_3, &b});
  u3x_bite(a, &bloq, &step);

  return u3qc_lsh(bloq, step, u3x_atom(b));
}

u3_noun
u3kc_lsh(u3_noun a,
         u3_noun b,
         u3_noun c)
{
  u3_noun d = u3qc_lsh(a, b, c);

  u3z(a); u3z(b); u3z(c);
  return d;
}
