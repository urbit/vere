/// @file

#include "jets/q.h"
#include "jets/u.h"
#include "jets/w.h"

#include "noun.h"
#include "jets/a/divide.h"


  u3_noun
  u3qc_dvr(u3_atom a,
           u3_atom b)
  {
    if ( 0 == b ) {
      return u3m_error("divide-by-zero");
    }
    else {
      u3_atom q, r;

      _cqa_divide(a, b, &q, &r);
      return u3nc(q, r);
    }
  }

  u3_noun
  u3wc_dvr(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    if ( (c3n == u3ud(a)) ||
         (c3n == u3ud(b)) )
    {
      return u3m_bail(c3__fail);
    } else {
      return u3qc_dvr(a, b);
    }
  }


u3_noun
u3uc_dvr(u3_noun* arg)
{
  if ( (c3n == u3ud(arg[0])) ||
       (c3n == u3ud(arg[1])) )
  {
    return u3m_bail(c3__fail);
  } else {
    return u3qc_dvr(arg[0], arg[1]);
  }
}
