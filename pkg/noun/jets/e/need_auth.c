/// @file

#include "noun.h"
#include "jets/w.h"

// Like +need, but authentication failure aborts without trace/crud handling.
u3_noun
u3we_need_auth(u3_noun cor)
{
  u3_noun a = u3x_at(u3x_sam, cor);
  if ( u3_nul == a ) {
    return u3m_bail(c3__evil);
  }
  return u3k(u3t(a));
}
