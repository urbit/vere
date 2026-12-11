/// @file
///
/// +dis, +con and +mix's shared word loop.

#ifndef U3_JETS_C_BITWISE_H
#define U3_JETS_C_BITWISE_H

#include "noun.h"

typedef enum {
  _cqc_bit_and,  //  +dis
  _cqc_bit_ior,  //  +con
  _cqc_bit_xor   //  +mix
} _cqc_bit_op;

/* _cqc_bitwise(): [a] and [b] word by word, borrowed; the product is new.
**
**   Each operand's words are read in place, and each word of the product
**   written once, into a bare slab. Two direct atoms make a direct one.
*/
static inline u3_atom
_cqc_bitwise(u3_atom a, u3_atom b, _cqc_bit_op op_e)
{
  const c3_w* a_buf_w;
  const c3_w* b_buf_w;
  c3_w        a_len_w, b_len_w;
  u3i_slab    sab_u;

  if ( _(u3a_is_cat(a)) && _(u3a_is_cat(b)) ) {
    switch ( op_e ) {
      case _cqc_bit_and: return a & b;
      case _cqc_bit_ior: return a | b;
      default:           return a ^ b;
    }
  }

  //  a direct atom is one word, 0 included
  //
  a_buf_w = u3r_word_buffer(&a, &a_len_w);
  b_buf_w = u3r_word_buffer(&b, &b_len_w);

  //  [a] the longer
  //
  if ( a_len_w < b_len_w ) {
    const c3_w* t_buf_w = a_buf_w;
    c3_w        t_len_w = a_len_w;
    a_buf_w = b_buf_w;  a_len_w = b_len_w;
    b_buf_w = t_buf_w;  b_len_w = t_len_w;
  }

  if ( _cqc_bit_and == op_e ) {
    u3i_slab_bare(&sab_u, u3a_word_bits_log, b_len_w);

    for ( c3_w i_w = 0; i_w < b_len_w; i_w++ ) {
      sab_u.buf_w[i_w] = a_buf_w[i_w] & b_buf_w[i_w];
    }
  }
  else {
    u3i_slab_bare(&sab_u, u3a_word_bits_log, a_len_w);

    if ( _cqc_bit_ior == op_e ) {
      for ( c3_w i_w = 0; i_w < b_len_w; i_w++ ) {
        sab_u.buf_w[i_w] = a_buf_w[i_w] | b_buf_w[i_w];
      }
    }
    else {
      for ( c3_w i_w = 0; i_w < b_len_w; i_w++ ) {
        sab_u.buf_w[i_w] = a_buf_w[i_w] ^ b_buf_w[i_w];
      }
    }

    memcpy(sab_u.buf_w + b_len_w,
           a_buf_w + b_len_w,
           (size_t)(a_len_w - b_len_w) * sizeof(c3_w));
  }

  return u3i_slab_mint(&sab_u);
}

#endif /* ifndef U3_JETS_C_BITWISE_H */
