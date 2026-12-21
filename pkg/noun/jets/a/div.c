/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/u.h"
#include "jets/w.h"

#include "noun.h"
#include "jets/a/divide.h"

u3_noun
u3qa_div(u3_atom a,
         u3_atom b)
{
  if ( 0 == b ) {
    return u3m_error("divide-by-zero");
  }
  else {
    u3_atom q;

    _cqa_divide(a, b, &q, 0);
    return q;
  }
}

u3_noun
u3wa_div(u3_noun cor)
{
  u3_noun a, b;

  a = u3h(u3h(u3t(cor)));
  b = u3t(u3h(u3t(cor)));

  if ( (c3n == u3ud(a)) ||
       (c3n == u3ud(b)) )
  {
    return u3m_bail(c3__fail);
  }
  else {
    return u3qa_div(a, b);
  }
}

u3_noun
u3ka_div(u3_noun a,
         u3_noun b)
{
  u3_noun c = u3qa_div(a, b);
  u3z(a); u3z(b);
  return c;
}

u3_noun
u3ua_div(u3_noun* arg)
{
  if (  (c3n == u3ud(arg[1]))
     || (c3n == u3ud(arg[0])) )
  {
    return u3m_bail(c3__fail);
  }
  else {
    return u3qa_div(arg[0], arg[1]);
  }
}
