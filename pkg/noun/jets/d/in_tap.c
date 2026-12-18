/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

static u3_noun
_tap_in(u3_noun a,
        u3_noun b)
{
  if ( u3_nul == a ) {
    return b;
  }
  else {
    u3_noun n_a, l_a, r_a;
    u3x_trel(a, &n_a, &l_a, &r_a);

    return _tap_in(r_a,
                   u3nc(u3k(n_a),
                   _tap_in(l_a, b)));
  }
}

u3_noun
u3qdi_tap(u3_noun a)
{
  return _tap_in(a, u3_nul);
}

u3_noun
u3wdi_tap(u3_noun cor)
{
  u3_noun a;

  //  the trap's accumulator, ~ as the arm makes it: punt on another
  //
  if ( u3_nul != u3x_at(u3x_sam, cor) ) {
    return u3_none;
  }
  u3x_mean(cor, {u3x_con_sam, &a});
  return u3qdi_tap(a);
}

u3_noun
u3kdi_tap(u3_noun a)
{
  u3_noun b = u3qdi_tap(a);
  u3z(a);
  return b;
}
