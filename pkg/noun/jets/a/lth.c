/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

u3_noun
u3qa_lth(u3_atom a, u3_atom b)
{
  return __( -1 == u3r_comp(a, b) );
}

/* u3qa_lth_noun(): +lth of nouns, as far as its formula goes before it
**                  decrements: no for the same noun, yes for an [a] of
**                  0, no for a [b] of 0; else none (for a cell, which it
**                  would decrement forever). The zeros are tested first,
**                  as they're cheap: an [a] of 0 is [b] only if [b] is 0,
**                  and a [b] of 0 isn't a nonzero [a].
*/
u3_weak
u3qa_lth_noun(u3_noun a, u3_noun b)
{
  if ( 0 == a ) {
    return ( 0 == b ) ? c3n : c3y;
  }
  if ( 0 == b ) {
    return c3n;
  }
  return ( c3y == u3r_sing(a, b) ) ? c3n : u3_none;
}

u3_noun
u3wa_lth(u3_noun cor)
{
  u3_noun a, b;

  a = u3h(u3h(u3t(cor)));
  b = u3t(u3h(u3t(cor)));

  //  the formula compares [a] and [b] as nouns, then takes an [a] of 0,
  //  then a [b] of 0, before it decrements either
  //
  if (  (c3n == u3ud(b))
     || (c3n == u3ud(a)) )
  {
    u3_weak pro = u3qa_lth_noun(a, b);

    return ( u3_none == pro ) ? u3m_bail(c3__fail) : pro;
  }
  else {
    return u3qa_lth(a, b);
  }
}
