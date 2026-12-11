/// @file
///
/// +div, +mod and +dvr's shared division.

#ifndef U3_JETS_A_DIVIDE_H
#define U3_JETS_A_DIVIDE_H

#include "noun.h"

#ifdef VERE64
_Static_assert(sizeof(mp_limb_t) == sizeof(c3_w),
               "an atom's words are GMP limbs");
#endif

/* _cqa_divide(): [a] by [b], not 0: the quotient into [*q], the remainder
**                into [*r], each if asked for (non-null). Products are
**                new; [a] and [b] are borrowed.
**
**   Neither operand is copied: the quotient and the remainder are
**   computed into bare slabs, from the operands' words in place.
*/
static inline void
_cqa_divide(u3_atom a, u3_atom b, u3_atom* q, u3_atom* r)
{
  const c3_w* a_buf_w;
  const c3_w* b_buf_w;
  c3_w        a_len_w, b_len_w;

  if ( _(u3a_is_cat(a)) && _(u3a_is_cat(b)) ) {
    if ( q ) *q = a / b;
    if ( r ) *r = a % b;
    return;
  }

  //  a direct atom is one word, 0 included
  //
  a_buf_w = u3r_word_buffer(&a, &a_len_w);
  b_buf_w = u3r_word_buffer(&b, &b_len_w);

  //  [a] under [b]: no quotient, all remainder
  //
  {
    c3_o les_o = __(a_len_w < b_len_w);

    if ( a_len_w == b_len_w ) {
      c3_w i_w = a_len_w;

      while ( i_w && (a_buf_w[i_w - 1] == b_buf_w[i_w - 1]) ) {
        i_w--;
      }
      les_o = __(i_w && (a_buf_w[i_w - 1] < b_buf_w[i_w - 1]));
    }

    if ( _(les_o) ) {
      if ( q ) *q = 0;
      if ( r ) *r = u3k(a);
      return;
    }
  }

  //  a one-word divisor
  //
  if ( 1 == b_len_w ) {
    c3_w d_w = b_buf_w[0];
    c3_w rem_w;

#ifdef VERE64
    if ( q ) {
      u3i_slab sab_u;
      u3i_slab_bare(&sab_u, u3a_word_bits_log, a_len_w);
      rem_w = mpn_divrem_1((mp_limb_t*)sab_u.buf_w, 0,
                           (const mp_limb_t*)a_buf_w, a_len_w, d_w);
      *q = u3i_slab_mint(&sab_u);
    }
    else {
      rem_w = mpn_mod_1((const mp_limb_t*)a_buf_w, a_len_w, d_w);
    }
#else
    c3_d rem_d = 0;

    if ( q ) {
      u3i_slab sab_u;
      u3i_slab_bare(&sab_u, u3a_word_bits_log, a_len_w);

      for ( c3_w i_w = a_len_w; i_w > 0; i_w-- ) {
        c3_d cur_d = (rem_d << u3a_word_bits) | a_buf_w[i_w - 1];
        sab_u.buf_w[i_w - 1] = (c3_w)(cur_d / d_w);
        rem_d = cur_d % d_w;
      }
      *q = u3i_slab_mint(&sab_u);
    }
    else {
      for ( c3_w i_w = a_len_w; i_w > 0; i_w-- ) {
        rem_d = ((rem_d << u3a_word_bits) | a_buf_w[i_w - 1]) % d_w;
      }
    }

    rem_w = (c3_w)rem_d;
#endif

    if ( r ) *r = u3i_word(rem_w);
    return;
  }

  //  a longer divisor
  //
#ifdef VERE64
  {
    u3i_slab quo_u, rem_u;

    u3i_slab_bare(&quo_u, u3a_word_bits_log, (c3_d)(a_len_w - b_len_w) + 1);
    u3i_slab_bare(&rem_u, u3a_word_bits_log, b_len_w);

    mpn_tdiv_qr((mp_limb_t*)quo_u.buf_w, (mp_limb_t*)rem_u.buf_w, 0,
                (const mp_limb_t*)a_buf_w, a_len_w,
                (const mp_limb_t*)b_buf_w, b_len_w);

    if ( q ) *q = u3i_slab_mint(&quo_u); else u3i_slab_free(&quo_u);
    if ( r ) *r = u3i_slab_mint(&rem_u); else u3i_slab_free(&rem_u);
  }
#else
  {
    mpz_t a_mp, b_mp;

    u3r_mp(a_mp, a);
    u3r_mp(b_mp, b);

    //  into the operands' own mpz, as needed
    //
    if ( q && r ) {
      mpz_tdiv_qr(a_mp, b_mp, a_mp, b_mp);
      *q = u3i_mp(a_mp);
      *r = u3i_mp(b_mp);
    }
    else if ( q ) {
      mpz_tdiv_q(a_mp, a_mp, b_mp);
      mpz_clear(b_mp);
      *q = u3i_mp(a_mp);
    }
    else {
      mpz_tdiv_r(a_mp, a_mp, b_mp);
      mpz_clear(b_mp);
      *r = u3i_mp(a_mp);
    }
  }
#endif
}

#endif /* ifndef U3_JETS_A_DIVIDE_H */
