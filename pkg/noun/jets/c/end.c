/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

u3_noun
u3qc_end(u3_atom a,
         u3_atom b,
         u3_atom c)
{
  if ( !_(u3a_is_cat(a)) || (a >= 64) ) {
    return u3m_bail(c3__fail);
  }
  //  whole bytes of a far atom: a slice, with nothing copied
  //
  else if ( (a >= 3) && u3r_is_far(c) ) {
    c3_d len_d;

    u3r_bloq_bytes((c3_g)a, b, &len_d);
    return u3i_far_cut(c, 0, len_d);
  }
  else if ( a >= u3a_word_bits ) {
    return u3m_bail(c3__fail);
  }
  else {
    c3_g a_g   = a;
    c3_w len_w = u3r_met(a_g, c);
    c3_w b_w;

    //  .len_w fits a word (or u3r_met() bailed): a step that doesn't
    //  runs past the end of .c. a step that does need not be direct
    //
    if ( !_(u3r_safe_word(b, &b_w)) || (b_w >= len_w) ) {
      return u3k(c);
    }
    else if ( 0 == b_w ) {
      return 0;
    }
    else {
      u3i_slab sab_u;
      u3i_slab_bare(&sab_u, a_g, b_w);

      u3r_chop(a_g, 0, b_w, 0, sab_u.buf_w, c);

      return u3i_slab_mint(&sab_u);
    }
  }
}

u3_noun
u3wc_end(u3_noun cor)
{
  u3_atom bloq, step;
  u3_noun a, b;
  u3x_mean(cor, {u3x_sam_2, &a},
                {u3x_sam_3, &b});
  u3x_bite(a, &bloq, &step);

  return u3qc_end(bloq, step, u3x_atom(b));
}
