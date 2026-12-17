/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"


  u3_noun
  u3qc_rap(u3_atom a,
           u3_noun b)
  {
    if ( !_(u3a_is_cat(a)) || (a >= 64) ) {
      return u3m_bail(c3__fail);
    }
    else {
      c3_g       a_g = a;
      c3_w     tot_w = 0;
      u3i_slab sab_u;

      //  whole bytes, some of them a far atom's: nothing of its is
      //  copied. a list that isn't well-formed is left to fail below
      //
      if ( a >= 3 ) {
        u3_noun cab = b;
        c3_t    far_t = 0;

        while ( (c3y == u3du(cab)) && (c3y == u3ud(u3h(cab))) ) {
          far_t = far_t || u3r_is_far(u3h(cab));
          cab   = u3t(cab);
        }

        if ( far_t && (0 == cab) ) {
          u3i_bond bon_u;

          u3i_bond_init(&bon_u);

          for ( cab = b; 0 != cab; cab = u3t(cab) ) {
            u3i_bond_atom(&bon_u, u3h(cab), 0,
                          u3r_met_d(a_g, u3h(cab)) << (a_g - 3));
          }
          return u3i_bond_mint(&bon_u);
        }
      }

      if ( a >= u3a_word_bits ) {
        return u3m_bail(c3__fail);
      }

      /* Measure and validate the slab required.
      */
      {
        u3_noun cab = b;

        while ( 1 ) {
          u3_noun h_cab;
          c3_w    len_w;

          if ( 0 == cab ) {
            break;
          }
          else if ( c3n == u3du(cab) ) {
            return u3m_bail(c3__exit);
          }
          else if ( c3n == u3ud(h_cab = u3h(cab)) ) {
            return u3m_bail(c3__exit);
          }
          else if ( (tot_w + (len_w = u3r_met(a_g, h_cab))) < tot_w ) {
            return u3m_bail(c3__fail);
          }
          tot_w += len_w;
          cab = u3t(cab);
        }

        if ( 0 == tot_w ) {
          return 0;
        }

        u3i_slab_bare(&sab_u, a_g, tot_w);
      }

      /* Chop the list atoms in.
      */
      {
        u3_noun cab = b;
        c3_w  pos_w = 0;

        while ( 0 != cab ) {
          u3_noun h_cab = u3h(cab);
          c3_w    len_w = u3r_met(a_g, h_cab);

          u3r_chop(a_g, 0, len_w, pos_w, sab_u.buf_w, h_cab);
          pos_w += len_w;
          cab = u3t(cab);
        }
      }

      return u3i_slab_mint(&sab_u);
    }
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

