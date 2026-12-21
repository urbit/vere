/// @file

#include "jets/q.h"
#include "jets/u.h"
#include "jets/w.h"

#include "noun.h"


  static inline u3_noun
  _cut_bytes(c3_w off_w, c3_w len_w, u3_atom lub)
  {
    u3_atom off = u3i_word(off_w);
    u3_atom len = u3i_word(len_w);
    u3_noun pro = u3qc_cut(3, off, len, lub);

    u3z(off);
    u3z(len);
    return pro;
  }

  u3_noun
  u3qe_lune(u3_atom lub)
  {
    if (lub == 0) {
      return u3_nul;
    }

    {
      c3_w end_w  = u3r_met(3, lub) - 1;
      c3_w pos_w  = end_w;
      u3_noun lin = u3_nul;

      if (u3r_byte(pos_w, lub) != 10) {
        return u3m_error("noeol");
      }

      if (pos_w == 0) {
        return u3nc(u3_nul, lin);
      }

      while (--pos_w) {
        if (u3r_byte(pos_w, lub) == 10) {
          lin = u3nc(_cut_bytes(pos_w + 1, end_w - pos_w - 1, lub), lin);
          end_w = pos_w;
        }
      }

      if (u3r_byte(pos_w, lub) == 10) {
        return u3nc(u3_nul,
                    u3nc(_cut_bytes(pos_w + 1, end_w - pos_w - 1, lub), lin));
      }

      return u3nc(_cut_bytes(pos_w, end_w - pos_w, lub), lin);
    }
  }

  u3_noun
  u3we_lune(u3_noun cor)
  {
    u3_noun lub;

    if ( (u3_none == (lub = u3r_at(u3x_sam, cor))) ||
         (c3n == u3ud(lub)) )
    {
      return u3m_bail(c3__fail);
    } else {
      return u3qe_lune(lub);
    }
  }

/* u3ue_lune(): array driver of u3we_lune.
*/
u3_noun
u3ue_lune(u3_noun* arg)
{
  if ( c3n == u3ud(arg[0]) ) {
    return u3m_bail(c3__fail);
  }
  return u3qe_lune(arg[0]);
}
