/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

u3_noun
u3qc_rsh(u3_atom a,
         u3_atom b,
         u3_atom c)
{
  {
    c3_g a_g;
    c3_w dif_w, len_w, b_w;

    u3r_bloq_fit(a, &a_g, &dif_w);
    b_w   = u3r_step_fit(b, dif_w);
    len_w = u3r_met(a_g, c);

    //  .len_w fits a word (or u3r_met() bailed): a step that doesn't
    //  (saturated) shifts all of .c out
    //
    if ( b_w >= len_w ) {
      return 0;
    }
    else {
      u3i_slab sab_u;
      u3i_slab_bare(&sab_u, a_g, (len_w - b_w));

      u3r_chop(a_g, b_w, (len_w - b_w), 0, sab_u.buf_w, c);

      return u3i_slab_mint(&sab_u);
    }
  }
}

u3_noun
u3wc_rsh(u3_noun cor)
{
  u3_atom bloq, step;
  u3_noun a, b;
  u3x_mean(cor, {u3x_sam_2, &a},
                {u3x_sam_3, &b});
  u3x_bite(a, &bloq, &step);

  return u3qc_rsh(bloq, step, u3x_atom(b));
}

u3_noun
u3kc_rsh(u3_noun a,
         u3_noun b,
         u3_noun c)
{
  u3_noun d = u3qc_rsh(a, b, c);

  u3z(a); u3z(b); u3z(c);
  return d;
}
