/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"


  u3_noun
  u3qb_slag(u3_atom a, u3_noun b)
  {
    if ( u3_nul == b ) {
      return u3_nul;
    }
    else if ( !_(u3a_is_cat(a)) ) {
      //  a count past any list's length: null, if it ends in null (the
      //  formula takes the tail of any other atom, as u3t() exits)
      //
      for ( u3_noun t = b; u3_nul != t; t = u3t(t) ) {}

      return u3_nul;
    }
    else {
      c3_w len_w = a;

      while ( len_w ) {
        //  the arm stops at null, and crashes on any other atom, as
        //  u3t() does
        //
        if ( u3_nul == b ) {
          return u3_nul;
        }
        b = u3t(b);
        len_w--;
      }
      return u3k(b);
    }
  }
  u3_noun
  u3wb_slag(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    if ( (c3n == u3ud(a) && u3_nul != b) )
    {
      return u3m_bail(c3__exit);
    } else {
      return u3qb_slag(a, b);
    }
  }
