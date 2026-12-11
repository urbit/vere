/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

#ifndef VERE64
/* _mul_word(): [a] times the direct atom [d_w], neither 0, a word at a
**              time into a bare slab: no copies, one allocation.
*/
static u3_atom
_mul_word(u3_atom a, c3_w d_w)
{
  u3a_atom*   a_u   = u3a_to_ptr(a);
  const c3_w* a_buf_w = a_u->buf_w;
  c3_w        a_len_w = a_u->len_w;
  c3_d        car_d = 0;
  u3i_slab    sab_u;

  u3i_slab_bare(&sab_u, u3a_word_bits_log, (c3_d)a_len_w + 1);

  for ( c3_w i_w = 0; i_w < a_len_w; i_w++ ) {
    c3_d pro_d = ((c3_d)a_buf_w[i_w] * d_w) + car_d;

    sab_u.buf_w[i_w] = (c3_w)pro_d;
    car_d = pro_d >> u3a_word_bits;
  }

  sab_u.buf_w[a_len_w] = (c3_w)car_d;

  return u3i_slab_mint(&sab_u);
}
#endif

#ifdef VERE64
_Static_assert(sizeof(mp_limb_t) == sizeof(c3_w),
               "an atom's words are GMP limbs");

/* _mul_mpn(): [a] times [b], neither 0, through mpn into a bare slab:
**             the atoms' words are read in place as limbs.
*/
static u3_atom
_mul_mpn(u3_atom a, u3_atom b)
{
  const c3_w* a_buf_w;
  const c3_w* b_buf_w;
  c3_w        a_len_w, b_len_w;
  u3i_slab    sab_u;

  a_buf_w = u3r_word_buffer(&a, &a_len_w);
  b_buf_w = u3r_word_buffer(&b, &b_len_w);

  //  mpn_mul() takes the longer operand first
  //
  if ( a_len_w < b_len_w ) {
    const c3_w* t_buf_w = a_buf_w;
    c3_w        t_len_w = a_len_w;
    a_buf_w = b_buf_w;  a_len_w = b_len_w;
    b_buf_w = t_buf_w;  b_len_w = t_len_w;
  }

  u3i_slab_bare(&sab_u, u3a_word_bits_log, (c3_d)a_len_w + b_len_w);

  if ( 1 == b_len_w ) {
    sab_u.buf_w[a_len_w] = mpn_mul_1((mp_limb_t*)sab_u.buf_w,
                                     (const mp_limb_t*)a_buf_w,
                                     a_len_w,
                                     b_buf_w[0]);
  }
  else {
    mpn_mul((mp_limb_t*)sab_u.buf_w,
            (const mp_limb_t*)a_buf_w, a_len_w,
            (const mp_limb_t*)b_buf_w, b_len_w);
  }

  return u3i_slab_mint(&sab_u);
}
#endif

u3_noun
u3qa_mul(u3_atom a,
         u3_atom b)
{
#ifndef VERE64
  if ( _(u3a_is_cat(a)) && _(u3a_is_cat(b)) ) {
#else
  c3_g bit_g = c3_bits_chub(a) + c3_bits_chub(b);
  if (bit_g <= 64) {
#endif
    c3_d c = ((c3_d) a) * ((c3_d) b);
#ifdef VERE64
    bit_g = bit_g - c3_bits_chub(c);
    if (1 < bit_g) goto gmp_mul;
#endif
    return u3i_chub(c);
  }
  else if ( (0 == a) || (0 == b) ) {
    return 0;
  }
  else {
#ifdef VERE64
    gmp_mul:
    return _mul_mpn(a, b);
#else
    //  one operand direct: a word at a time
    //
    if ( _(u3a_is_cat(b)) ) {
      return _mul_word(a, b);
    }
    else if ( _(u3a_is_cat(a)) ) {
      return _mul_word(b, a);
    }

    mpz_t a_mp, b_mp;

    u3r_mp(a_mp, a);
    u3r_mp(b_mp, b);

    mpz_mul(a_mp, a_mp, b_mp);
    mpz_clear(b_mp);

    return u3i_mp(a_mp);
#endif
  }
}

u3_noun
u3wa_mul(u3_noun cor)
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
    return u3qa_mul(a, b);
  }
}

u3_noun
u3ka_mul(u3_noun a,
         u3_noun b)
{
  u3_noun c = u3qa_mul(a, b);

  u3z(a); u3z(b);
  return c;
}
