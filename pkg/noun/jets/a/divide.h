/// @file
///
/// +div, +mod and +dvr's shared division.

#ifndef U3_JETS_A_DIVIDE_H
#define U3_JETS_A_DIVIDE_H

#include "noun.h"
#include "limbs.h"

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
    //  limbs for [a], [b], the quotient and the remainder, in one buffer;
    //  [b]'s top word is not 0, so neither is its top limb
    //
    mp_size_t  a_lim_i = _cqa_limbs_size(a_len_w);
    mp_size_t  b_lim_i = _cqa_limbs_size(b_len_w);
    mp_size_t  q_lim_i = (a_lim_i - b_lim_i) + 1;
    _cqa_limbs scr_u;
    mp_limb_t* a_lim_l = _cqa_limbs_get(&scr_u, (c3_d)a_lim_i + b_lim_i
                                               + q_lim_i + b_lim_i);
    mp_limb_t* b_lim_l = a_lim_l + a_lim_i;
    mp_limb_t* q_lim_l = b_lim_l + b_lim_i;
    mp_limb_t* r_lim_l = q_lim_l + q_lim_i;

    _cqa_limbs_load(a_lim_l, a_buf_w, a_len_w);
    _cqa_limbs_load(b_lim_l, b_buf_w, b_len_w);

    mpn_tdiv_qr(q_lim_l, r_lim_l, 0, a_lim_l, a_lim_i, b_lim_l, b_lim_i);

    //  the quotient fits in [a_len_w - b_len_w + 1] words, the remainder
    //  in [b_len_w]: any above are zero
    //
    if ( q ) *q = _cqa_limbs_mint(q_lim_l, (c3_d)(a_len_w - b_len_w) + 1);
    if ( r ) *r = _cqa_limbs_mint(r_lim_l, b_len_w);

    _cqa_limbs_put(&scr_u);
  }
#endif
}

#endif /* ifndef U3_JETS_A_DIVIDE_H */
