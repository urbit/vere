/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

/* u3qc_swp(): +swp, [b]'s blocks of [a] in reverse order: +rev of all of
**             them, as many as (met a b).
*/
u3_noun
u3qc_swp(u3_atom a,
         u3_atom b)
{
  if ( 0 == b ) {
    return 0;
  }
  else {
    u3_atom met = u3qc_met(a, b);
    u3_atom pro = u3qc_rev(a, met, b);

    u3z(met);
    return pro;
  }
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
