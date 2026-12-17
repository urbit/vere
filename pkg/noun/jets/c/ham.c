/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

u3_atom
u3qc_ham(u3_atom a)
{
  c3_w        len_w;
  const c3_w* buf_w = u3r_word_buffer(&a, &len_w);
  c3_d        pop_d = 0;

  //  in place: a direct atom is one word, 0 included
  //
  for ( c3_w i_w = 0; i_w < len_w; i_w++ ) {
    pop_d += c3_pc_w(buf_w[i_w]);
  }

  return u3i_chub(pop_d);
}

u3_noun
u3wc_ham(u3_noun cor)
{
  return u3qc_ham(u3x_atom(u3h(u3t(cor))));
}
