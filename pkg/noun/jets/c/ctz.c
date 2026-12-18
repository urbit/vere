/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

u3_atom
u3qc_ctz(u3_atom a)
{
  c3_w        wor_w, i_w = 0, len_w;
  const c3_w* buf_w;

  if ( 0 == a ) {
    return 0;
  }

  //  in place: a nonzero atom has a nonzero word
  //
  buf_w = u3r_word_buffer(&a, &len_w);

  do {
    wor_w = buf_w[i_w++];
  }
  while ( !wor_w );

  {
    c3_d bit_d = i_w - 1;
    bit_d *= u3a_word_bits;
    bit_d += c3_tz_w(wor_w);
    return u3i_chub(bit_d);
  }
}

u3_noun
u3wc_ctz(u3_noun cor)
{
  return u3qc_ctz(u3x_atom(u3h(u3t(cor))));
}
