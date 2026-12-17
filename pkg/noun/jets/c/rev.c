/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"


  u3_noun
  u3qc_rev(u3_atom boz,
           u3_atom len,
           u3_atom dat)
  {
    //  as the formula composes them: each launders [boz], and the shift
    //  can't underflow, as [dat] is cut to [len] blocks
    //
    u3_atom cut = u3qc_end(boz, len, dat);
    u3_atom met = u3qc_met(boz, cut);
    u3_atom sif = u3qa_sub(len, met);
    u3_atom swp = u3kc_swp(u3k(boz), cut);
    u3_atom pro = u3qc_lsh(boz, sif, swp);

    u3z(met);
    u3z(sif);
    u3z(swp);
    return pro;
  }

  u3_noun
  u3wc_rev(u3_noun cor)
  {
    u3_noun boz, len, dat;

    boz = u3h(u3h(u3t(cor)));
    len = u3h(u3t(u3h(u3t(cor))));
    dat = u3t(u3t(u3h(u3t(cor))));

    if ( (c3n == u3ud(boz)) ||
         (c3n == u3ud(len)) ||
         (c3n == u3ud(dat)) )
    {
      return u3m_bail(c3__exit);
    } else {
      return u3qc_rev(boz, len, dat);
    }
  }

  u3_noun
  u3kc_rev(u3_atom boz,
           u3_atom len,
           u3_atom dat)
  {
    u3_noun res = u3qc_rev(boz, len, dat);
    u3z(boz); u3z(len); u3z(dat);
    return res;
  }
