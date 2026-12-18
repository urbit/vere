/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"
#include "softfloat.h"

#define QUADNAN 0x7fff800000000000

  union quad {
    float128_t* q;
    c3_w* c;
  };

#ifdef VERE64
  static const c3_w n = 2;
#else
  static const c3_w n = 4;
#endif

  static inline c3_t
  _nan_test(float128_t* a)
  {
    return !f128M_eq(a, a);
  }

  static inline void
  _nan_unify(float128_t* a)
  {
    if ( _nan_test(a) )
    {
      *( (c3_d*)a)    = 0;
      *(((c3_d*)a)+1) = QUADNAN;
    }
  }

  /* _rounding_ok(): [a] is a rounding mode. on another atom a driver
  **                 punts: the formula exits where it consults the mode,
  **                 and returns where it doesn't (a zero, infinite or NaN
  **                 operand), which the driver can't tell beforehand.
  */
  static inline c3_t
  _rounding_ok(u3_atom a)
  {
    return (c3__n == a) || (c3__z == a) || (c3__u == a) || (c3__d == a);
  }

  static inline void
  _set_rounding(u3_atom a)
  {
    switch ( a )
    {
    default:
      u3m_bail(c3__fail);
      break;
    case c3__n:
      softfloat_roundingMode = softfloat_round_near_even;
      break;
    case c3__z:
      softfloat_roundingMode = softfloat_round_minMag;
      break;
    case c3__u:
      softfloat_roundingMode = softfloat_round_max;
      break;
    case c3__d:
      softfloat_roundingMode = softfloat_round_min;
      break;
    }
  }

/* add
*/
  u3_noun
  u3qeq_add(u3_atom a,
            u3_atom b,
            u3_atom r)
  {
    union quad c, d, e;
    _set_rounding(r);
    c.c = alloca(16);
    d.c = alloca(16);
    e.c = alloca(16);

    u3r_words(0, n, c.c, a);
    u3r_words(0, n, d.c, b);
    f128M_add(c.q, d.q, e.q);
    _nan_unify(e.q);

    u3_atom f = u3i_words(n, e.c);
    return f;
  }

  u3_noun
  u3weq_add(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    if ( c3n == u3ud(a) ||
         c3n == u3ud(b) )
    {
      return u3m_bail(c3__exit);
    }
    else {
      u3_noun r = u3x_at(30, cor);

      return ( _rounding_ok(r) ) ? u3qeq_add(a, b, r) : u3_none;
    }
  }

/* sub
*/
  u3_noun
  u3qeq_sub(u3_atom a,
            u3_atom b,
            u3_atom r)
  {
    union quad c, d, e;
    _set_rounding(r);
    c.c = alloca(16);
    d.c = alloca(16);
    e.c = alloca(16);

    u3r_words(0, n, c.c, a);
    u3r_words(0, n, d.c, b);
    f128M_sub(c.q, d.q, e.q);
    _nan_unify(e.q);

    u3_atom f = u3i_words(n, e.c);
    return f;
  }

  u3_noun
  u3weq_sub(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    if ( c3n == u3ud(a) ||
         c3n == u3ud(b) )
    {
      return u3m_bail(c3__exit);
    }
    else {
      u3_noun r = u3x_at(30, cor);

      return ( _rounding_ok(r) ) ? u3qeq_sub(a, b, r) : u3_none;
    }
  }

/* mul
*/
  u3_noun
  u3qeq_mul(u3_atom a,
            u3_atom b,
            u3_atom r)
  {
    union quad c, d, e;
    _set_rounding(r);
    c.c = alloca(16);
    d.c = alloca(16);
    e.c = alloca(16);

    u3r_words(0, n, c.c, a);
    u3r_words(0, n, d.c, b);
    f128M_mul(c.q, d.q, e.q);
    _nan_unify(e.q);

    u3_atom f = u3i_words(n, e.c);
    return f;
  }

  u3_noun
  u3weq_mul(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    if ( c3n == u3ud(a) ||
         c3n == u3ud(b) )
    {
      return u3m_bail(c3__exit);
    }
    else {
      u3_noun r = u3x_at(30, cor);

      return ( _rounding_ok(r) ) ? u3qeq_mul(a, b, r) : u3_none;
    }
  }

/* div
*/
  u3_noun
  u3qeq_div(u3_atom a,
            u3_atom b,
            u3_atom r)
  {
    union quad c, d, e;
    _set_rounding(r);
    c.c = alloca(16);
    d.c = alloca(16);
    e.c = alloca(16);

    u3r_words(0, n, c.c, a);
    u3r_words(0, n, d.c, b);
    f128M_div(c.q, d.q, e.q);
    _nan_unify(e.q);

    u3_atom f = u3i_words(n, e.c);
    return f;
  }

  u3_noun
  u3weq_div(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    if ( c3n == u3ud(a) ||
         c3n == u3ud(b) )
    {
      return u3m_bail(c3__exit);
    }
    else {
      u3_noun r = u3x_at(30, cor);

      return ( _rounding_ok(r) ) ? u3qeq_div(a, b, r) : u3_none;
    }
  }

/* sqt
*/
  u3_noun
  u3qeq_sqt(u3_atom a,
            u3_atom r)
  {
    union quad c, d;
    _set_rounding(r);
    c.c = alloca(16);
    d.c = alloca(16);

    u3r_words(0, n, c.c, a);
    f128M_sqrt(c.q, d.q);
    _nan_unify(d.q);

    u3_atom e = u3i_words(n, d.c);
    return e;
  }

  u3_noun
  u3weq_sqt(u3_noun cor)
  {
    u3_weak a;

    if ( u3_none == (a = u3r_at(u3x_sam, cor)) ||
         c3n == u3ud(a) )
    {
      return u3m_bail(c3__exit);
    }
    else {
      u3_noun r = u3x_at(30, cor);

      return ( _rounding_ok(r) ) ? u3qeq_sqt(a, r) : u3_none;
    }
  }

/* fma
*/
  u3_noun
  u3qeq_fma(u3_atom a,
            u3_atom b,
            u3_atom c,
            u3_atom r)
  {
    union quad d, e, f, g;
    _set_rounding(r);
    d.c = alloca(16);
    e.c = alloca(16);
    f.c = alloca(16);
    g.c = alloca(16);

    u3r_words(0, n, d.c, a);
    u3r_words(0, n, e.c, b);
    u3r_words(0, n, f.c, c);
    f128M_mulAdd(d.q, e.q, f.q, g.q);
    _nan_unify(g.q);

    u3_atom h = u3i_words(n, g.c);
    return h;
  }

  u3_noun
  u3weq_fma(u3_noun cor)
  {
    u3_noun a, b, c;

    a = u3h(u3h(u3t(cor)));
    b = u3h(u3t(u3h(u3t(cor))));
    c = u3t(u3t(u3h(u3t(cor))));

    if ( c3n == u3ud(a) ||
         c3n == u3ud(b) ||
         c3n == u3ud(c) )
    {
      return u3m_bail(c3__exit);
    }
    else {
      u3_noun r = u3x_at(30, cor);

      return ( _rounding_ok(r) ) ? u3qeq_fma(a, b, c, r) : u3_none;
    }
  }

/* lth
*/
  u3_noun
  u3qeq_lth(u3_atom a,
            u3_atom b)
  {
    union quad c, d;
    c.c = alloca(16);
    d.c = alloca(16);

    u3r_words(0, n, c.c, a);
    u3r_words(0, n, d.c, b);
    c3_o e = __(f128M_lt(c.q, d.q));

    return e;
  }

  u3_noun
  u3weq_lth(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    if ( c3n == u3ud(a) ||
         c3n == u3ud(b) )
    {
      return u3m_bail(c3__exit);
    }
    else {
      return u3qeq_lth(a, b);
    }
  }

/* lte
*/
  u3_noun
  u3qeq_lte(u3_atom a,
            u3_atom b)
  {
    union quad c, d;
    c.c = alloca(16);
    d.c = alloca(16);

    u3r_words(0, n, c.c, a);
    u3r_words(0, n, d.c, b);
    c3_o e = __(f128M_le(c.q, d.q));

    return e;
  }

  u3_noun
  u3weq_lte(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    if ( c3n == u3ud(a) ||
         c3n == u3ud(b) )
    {
      return u3m_bail(c3__exit);
    }
    else {
      return u3qeq_lte(a, b);
    }
  }

/* equ
*/
  u3_noun
  u3qeq_equ(u3_atom a,
            u3_atom b)
  {
    union quad c, d;
    c.c = alloca(16);
    d.c = alloca(16);

    u3r_words(0, n, c.c, a);
    u3r_words(0, n, d.c, b);
    c3_o e = __(f128M_eq(c.q, d.q));

    return e;
  }

  u3_noun
  u3weq_equ(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    if ( c3n == u3ud(a) ||
         c3n == u3ud(b) )
    {
      return u3m_bail(c3__exit);
    }
    else {
      return u3qeq_equ(a, b);
    }
  }

/* gte
*/
  u3_noun
  u3qeq_gte(u3_atom a,
            u3_atom b)
  {
    union quad c, d;
    c.c = alloca(16);
    d.c = alloca(16);

    u3r_words(0, n, c.c, a);
    u3r_words(0, n, d.c, b);
    c3_o e = __(f128M_le(d.q, c.q));

    return e;
  }

  u3_noun
  u3weq_gte(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    if ( c3n == u3ud(a) ||
         c3n == u3ud(b) )
    {
      return u3m_bail(c3__exit);
    }
    else {
      return u3qeq_gte(a, b);
    }
  }

/* gth
*/
  u3_noun
  u3qeq_gth(u3_atom a,
            u3_atom b)
  {
    union quad c, d;
    c.c = alloca(16);
    d.c = alloca(16);

    u3r_words(0, n, c.c, a);
    u3r_words(0, n, d.c, b);
    c3_o e = __(f128M_lt(d.q, c.q));

    return e;
  }

  u3_noun
  u3weq_gth(u3_noun cor)
  {
    u3_noun a, b;

    a = u3h(u3h(u3t(cor)));
    b = u3t(u3h(u3t(cor)));

    if ( c3n == u3ud(a) ||
         c3n == u3ud(b) )
    {
      return u3m_bail(c3__exit);
    }
    else {
      return u3qeq_gth(a, b);
    }
  }
