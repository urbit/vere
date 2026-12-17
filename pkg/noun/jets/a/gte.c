/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

u3_noun
u3qa_gte(u3_atom a, u3_atom b)
{
  return __( -1 != u3r_comp(a, b) );
}

u3_noun
u3wa_gte(u3_noun cor)
{
  u3_noun a, b;

  a = u3h(u3h(u3t(cor)));
  b = u3t(u3h(u3t(cor)));

  if (  (c3n == u3ud(b))
     || (c3n == u3ud(a)) )
  {
    //  !(lth a b): +lth's early answers on a cell
    //
    {
      u3_weak lth = u3qa_lth_noun(a, b);

      if ( u3_none == lth ) {
        return u3m_bail(c3__fail);
      }
      return ( c3y == lth ) ? c3n : c3y;
    }
  }
  else {
    return u3qa_gte(a, b);
  }
}
