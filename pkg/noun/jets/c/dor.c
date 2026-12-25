/// @file

#include "jets/q.h"
#include "jets/u.h"
#include "jets/w.h"

#include "noun.h"


  /* _cqc_dor_atom(): +dor's atom order, by value.
  */
  static c3_i
  _cqc_dor_atom(u3_atom a, u3_atom b)
  {
    return u3r_comp(a, b);
  }

  /* u3qc_dor(): +dor. decided at the first unequal pair in a head-first
  **   walk of both nouns, as u3qc_aor(); atoms by value.
  */
  u3_noun
  u3qc_dor(u3_noun a,
           u3_noun b)
  {
    return __( 0 >= u3r_rift(a, b, _cqc_dor_atom) );
  }

  u3_noun
  u3wc_dor(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));
    return u3qc_dor(a, b);
  }

/* u3uc_dor(): array driver of u3wc_dor.
*/
u3_noun
u3uc_dor(u3_noun* arg)
{
  return u3qc_dor(arg[0], arg[1]);
}
