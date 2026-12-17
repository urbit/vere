 /// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

  u3_noun
  u3qe_mat(u3_atom a)
  {
    return u3s_mat(a);
  }

  u3_noun
  u3we_mat(u3_noun cor)
  {
    u3_noun a;

    if ( (u3_none == (a = u3r_at(u3x_sam, cor))) ) {
      return u3m_bail(c3__fail);
    }
    //  the arm takes an atom: its arithmetic doesn't return on a cell
    //
    else if ( c3n == u3ud(a) ) {
      return u3m_bail(c3__exit);
    } else {
      return u3qe_mat(a);
    }
  }
