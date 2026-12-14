/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

  /* _cqc_aor_atom(): +aor's atom order: low byte first, and past the
  **   end an atom has only zero bytes, so of two atoms equal through the
  **   shorter's length, the shorter comes first. 0 only for equal atoms.
  */
  static c3_i
  _cqc_aor_atom(u3_atom a, u3_atom b)
  {
    c3_w len_a_w = u3r_met(3, a);
    c3_w len_b_w = u3r_met(3, b);
    c3_y *buf_a_y, *buf_b_y;
    c3_y cut_a_y, cut_b_y;
    if ( c3y == u3a_is_cat(a) ) {
      buf_a_y = (c3_y*)&a;
    }
    else {
      u3a_atom* a_u = u3a_to_ptr(a);
      buf_a_y = (c3_y*)(a_u->buf_w);
    }
    if ( c3y == u3a_is_cat(b) ) {
      buf_b_y = (c3_y*)&b;
    }
    else {
      u3a_atom* b_u = u3a_to_ptr(b);
      buf_b_y = (c3_y*)(b_u->buf_w);
    }
    c3_w len_min_w = c3_min(len_a_w, len_b_w);
    for (c3_w i_w = 0; i_w < len_min_w; i_w++) {
      cut_a_y = buf_a_y[i_w];
      cut_b_y = buf_b_y[i_w];
      if ( cut_a_y != cut_b_y ) return ( cut_a_y < cut_b_y ) ? -1 : 1;
    }
    return ( len_a_w < len_b_w ) ? -1 : ( len_a_w > len_b_w ) ? 1 : 0;
  }

  /* u3qc_aor(): +aor. at two unequal cells the arm goes on with the
  **   tails if the heads are equal, else with the heads, so the order is
  **   decided at the first unequal pair in a head-first walk of both,
  **   which u3r_rift() finds in one walk, comparing each pair of atoms
  **   once.
  */
  u3_noun
  u3qc_aor(u3_noun a,
           u3_noun b)
  {
    return __( 0 >= u3r_rift(a, b, _cqc_aor_atom) );
  }

  u3_noun
  u3wc_aor(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));
    return u3qc_aor(a, b);
  }
