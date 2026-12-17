/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

u3_noun
u3qa_lte(u3_atom a, u3_atom b)
{
  return __( 1 != u3r_comp(a, b) );
}

u3_noun
u3wa_lte(u3_noun cor)
{
  u3_noun a, b;

  a = u3h(u3h(u3t(cor)));
  b = u3t(u3h(u3t(cor)));

  if (  (c3n == u3ud(b))
     || (c3n == u3ud(a)) )
  {
    //  |(=(a b) (lth a b)): +lth's early answers on a cell
    //
    {
      u3_weak lth;

      if ( c3y == u3r_sing(a, b) ) {
        return c3y;
      }
      lth = u3qa_lth_noun(a, b);
      return ( u3_none == lth ) ? u3m_bail(c3__fail) : lth;
    }
  }
  else {
    return u3qa_lte(a, b);
  }
}

u3_noun
u3ka_lte(u3_noun a, u3_noun b)
{
  u3_noun c = u3qa_lte(a, b);
  u3z(a); u3z(b);
  return c;
}
