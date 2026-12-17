/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

u3_noun
u3qc_swp(u3_atom a,
         u3_atom b)
{
  c3_g a_g;
  c3_w dif_w;

  u3r_bloq_fit(a, &a_g, &dif_w);

  //  a bloq wider than a word: blocks of [blk_w] words. an atom within
  //  one block (any atom, past a saturated block) is itself
  //
  if ( dif_w ) {
    c3_w     blk_w = u3r_step_fit(1, dif_w);
    c3_w     len_w = u3r_met_fit(a_g, dif_w, b);
    c3_w     num_w;
    u3i_slab sab_u;

    if ( len_w <= blk_w ) {
      return u3k(b);
    }
    num_w = len_w >> dif_w;

    u3i_slab_bare(&sab_u, a_g, len_w);

    for ( c3_w i_w = 0; i_w < num_w; i_w++ ) {
      u3r_chop(a_g, i_w * blk_w, blk_w, (num_w - i_w - 1) * blk_w,
               sab_u.buf_w, b);
    }

    return u3i_slab_mint(&sab_u);
  }

  c3_w len_w = u3r_met(a_g, b);
  u3i_slab sab_u;
  u3i_slab_bare(&sab_u, a_g, len_w);

  for (c3_w i = 0; i < len_w; i++) {
    u3r_chop(a_g, i, 1, len_w - i - 1, sab_u.buf_w, b);
  }
         
  return u3i_slab_mint(&sab_u);
}

u3_noun
u3wc_swp(u3_noun cor)
{
  u3_noun a, b;
  u3x_mean(cor, {u3x_sam_2, &a}, {u3x_sam_3, &b});

  //  the formula's +rip and +rep read the bite only for a nonzero atom
  //
  if ( 0 == b ) {
    return 0;
  }

  if (  (c3n == u3ud(a))
     || (c3n == u3ud(b)) )
  {
    return u3m_bail(c3__exit);
  }

  return u3qc_swp(a, b);
 }

u3_noun
u3kc_swp(u3_atom a,
         u3_atom b)
{
  u3_noun pro = u3qc_swp(a, b);
  u3z(a); u3z(b);
  return pro;
}
