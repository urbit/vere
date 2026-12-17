/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"


  u3_noun
  u3qc_can(u3_atom a,
           u3_noun b)
  {
    c3_g     a_g;
    c3_w     dif_w, pos_w = 0, end_w = 0;
    u3i_slab sab_u;
    u3_noun  cab;

    u3r_bloq_fit(a, &a_g, &dif_w);

    /* Measure and validate: each item at the sum of the steps before
    ** it (saturated), its data cut to its step. The product ends with
    ** the last item that has data: past that, the formula shifts zeros.
    */
    for ( cab = b; 0 != cab; cab = u3t(cab) ) {
      u3_noun i_cab, pi_cab, qi_cab;
      c3_w    p_w, len_w;

      if ( c3n == u3du(cab) ) return u3m_bail(c3__fail);
      i_cab = u3h(cab);
      if ( c3n == u3du(i_cab) ) return u3m_bail(c3__fail);
      pi_cab = u3h(i_cab);
      qi_cab = u3t(i_cab);
      if ( c3n == u3ud(pi_cab) ) return u3m_bail(c3__fail);
      if ( c3n == u3ud(qi_cab) ) return u3m_bail(c3__fail);

      p_w   = u3r_step_fit(pi_cab, dif_w);
      len_w = c3_min(u3r_met(a_g, qi_cab), p_w);

      if ( len_w ) {
        //  data past any atom's length: the formula runs out of memory
        //
        if ( (u3r_step_max == pos_w) || ((pos_w + len_w) < pos_w) ) {
          return u3m_bail(c3__fail);
        }
        end_w = pos_w + len_w;
      }
      pos_w = ( (pos_w + p_w) < pos_w ) ? u3r_step_max : (pos_w + p_w);
    }

    if ( 0 == end_w ) {
      return 0;
    }

    u3i_slab_bare(&sab_u, a_g, end_w);

    /* Chop the list atoms in, each its whole step (to the product's
    ** end): past an atom's data, a chop writes zeros, so the steps
    ** cover the slab.
    */
    pos_w = 0;

    for ( cab = b; (0 != cab) && (pos_w < end_w); cab = u3t(cab) ) {
      u3_noun i_cab = u3h(cab);
      c3_w    p_w   = u3r_step_fit(u3h(i_cab), dif_w);
      c3_w    wid_w = c3_min(p_w, end_w - pos_w);

      u3r_chop(a_g, 0, wid_w, pos_w, sab_u.buf_w, u3t(i_cab));
      pos_w += wid_w;
    }

    return u3i_slab_mint(&sab_u);
  }
  u3_noun
  u3wc_can(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    //  the formula reads the bloq only to place an item
    //
    if ( 0 == b ) {
      return 0;
    }

    if ( (c3n == u3ud(a)) )
    {
      return u3m_bail(c3__fail);
    } else {
      return u3qc_can(a, b);
    }
  }

