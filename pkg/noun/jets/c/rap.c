/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"


  u3_noun
  u3qc_rap(u3_atom a,
           u3_noun b)
  {
    c3_g     a_g;
    c3_w     dif_w, pos_w = 0, end_w = 0;
    u3i_slab sab_u;
    u3_noun  cab;

    u3r_bloq_fit(a, &a_g, &dif_w);

    /* Measure and validate: each item in whole bloqs of [a], at the sum
    ** of those before it (saturated). The product ends with the last
    ** nonzero item.
    */
    for ( cab = b; 0 != cab; cab = u3t(cab) ) {
      u3_noun h_cab;
      c3_w    len_w;

      if ( c3n == u3du(cab) ) {
        return u3m_bail(c3__exit);
      }
      else if ( c3n == u3ud(h_cab = u3h(cab)) ) {
        return u3m_bail(c3__exit);
      }

      if ( 0 != h_cab ) {
        //  an item past any atom's length: the formula runs out of
        //  memory
        //
        if ( u3r_step_max == pos_w ) {
          return u3m_bail(c3__fail);
        }
        len_w = u3r_met(a_g, h_cab);
        if ( (pos_w + len_w) < pos_w ) {
          return u3m_bail(c3__fail);
        }
        end_w = pos_w + len_w;
        len_w = u3r_met_fit(a_g, dif_w, h_cab);
        pos_w = ( (pos_w + len_w) < pos_w ) ? u3r_step_max : (pos_w + len_w);
      }
    }

    if ( 0 == end_w ) {
      return 0;
    }

    u3i_slab_bare(&sab_u, a_g, end_w);

    /* Chop the list atoms in, each in whole bloqs of [a] (to the
    ** product's end): past an atom's data, a chop writes zeros, so the
    ** items cover the slab.
    */
    pos_w = 0;

    for ( cab = b; (0 != cab) && (pos_w < end_w); cab = u3t(cab) ) {
      u3_noun h_cab = u3h(cab);

      if ( 0 != h_cab ) {
        c3_w wid_w = c3_min(u3r_met_fit(a_g, dif_w, h_cab), end_w - pos_w);

        u3r_chop(a_g, 0, wid_w, pos_w, sab_u.buf_w, h_cab);
        pos_w += wid_w;
      }
    }

    return u3i_slab_mint(&sab_u);
  }
  u3_noun
  u3wc_rap(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    //  the formula reads the bloq only to place an item
    //
    if ( u3_nul == b ) {
      return 0;
    }

    if ( (c3n == u3ud(a)) )
    {
      return u3m_bail(c3__exit);
    } else {
      u3_noun pro;

      pro = u3qc_rap(a, b);
      return pro;
    }
  }

