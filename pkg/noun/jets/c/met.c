/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"


  u3_noun
  u3qc_met(u3_atom a,
           u3_atom b)
  {
    if ( 0 == b ) {
      return 0;
    }
    else {
      c3_g a_g;
      c3_w dif_w, met_w;

      u3r_bloq_fit(a, &a_g, &dif_w);
      met_w = u3r_met(a_g, b);

      //  whole bloqs of [a]: a nonzero atom is one bloq of a bloq wider
      //  than it
      //
      if ( dif_w ) {
        if ( dif_w >= u3a_word_bits ) {
          met_w = 1;
        }
        else {
          c3_w low_w = met_w & (u3r_step_max >> (u3a_word_bits - dif_w));
          met_w = (met_w >> dif_w) + !!low_w;
        }
      }

      if ( !_(u3a_is_cat(met_w)) ) {
        return u3i_word(met_w);
      }
      else return met_w;
    }
  }
  u3_noun
  u3wc_met(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    if ( (c3n == u3ud(b)) ||
         (c3n == u3ud(a) && 0 != b) )
    {
      return u3m_bail(c3__exit);
    } else {
      return u3qc_met(a, b);
    }
  }

