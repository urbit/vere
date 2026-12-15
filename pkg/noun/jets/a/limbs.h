/// @file
///
/// Atoms as GMP limbs at 32 bits, for the mpn calls of the atom jets.
///
/// At 32 bits an atom's words are half-limbs and are not 8-byte
/// aligned: an operand is copied into limbs, and a product out of them
/// into a bare slab. Small operands use storage in the scratch struct;
/// larger ones a buffer on the road, which a bail discards with it.

#ifndef U3_JETS_A_LIMBS_H
#define U3_JETS_A_LIMBS_H

#include "noun.h"

#ifndef VERE64

_Static_assert(2 * sizeof(c3_w) == sizeof(mp_limb_t),
               "a limb is two words");

/* _cqa_limbs: scratch limbs.
*/
typedef struct {
  mp_limb_t  loc_l[96];
  void*      mem_v;
} _cqa_limbs;

/* _cqa_limbs_get(): [lim_d] limbs of scratch.
*/
static inline mp_limb_t*
_cqa_limbs_get(_cqa_limbs* scr_u, c3_d lim_d)
{
  scr_u->mem_v = 0;

  if ( lim_d <= (sizeof(scr_u->loc_l) / sizeof(mp_limb_t)) ) {
    return scr_u->loc_l;
  }
  else {
    //  in words, with one to align to a limb
    //
    c3_d wor_d = (lim_d * 2) + 1;

    if ( (lim_d > (c3_w_max / 2)) || (wor_d > c3_w_max) ) {
      return (u3m_bail(c3__meme), (mp_limb_t*)0);
    }
    scr_u->mem_v = u3a_walloc((c3_w)wor_d);
    return c3_align(scr_u->mem_v, sizeof(mp_limb_t), C3_ALGHI);
  }
}

/* _cqa_limbs_put(): release scratch.
*/
static inline void
_cqa_limbs_put(_cqa_limbs* scr_u)
{
  if ( scr_u->mem_v ) {
    u3a_wfree(scr_u->mem_v);
    scr_u->mem_v = 0;
  }
}

/* _cqa_limbs_size(): limbs for [len_w] words.
*/
static inline mp_size_t
_cqa_limbs_size(c3_w len_w)
{
  return (mp_size_t)(((c3_d)len_w + 1) >> 1);
}

/* _cqa_limbs_load(): [len_w] words, not 0, into limbs at [lim_l].
*/
static inline void
_cqa_limbs_load(mp_limb_t* lim_l, const c3_w* buf_w, c3_w len_w)
{
  //  an odd length leaves a high half-limb to zero
  //
  lim_l[_cqa_limbs_size(len_w) - 1] = 0;
  memcpy(lim_l, buf_w, (size_t)len_w * sizeof(c3_w));
}

/* _cqa_limbs_mint(): an atom of the low [len_d] words of [lim_l]; any
**                    words above them must be zero.
*/
static inline u3_atom
_cqa_limbs_mint(const mp_limb_t* lim_l, c3_d len_d)
{
  u3i_slab sab_u;

  u3i_slab_bare(&sab_u, u3a_word_bits_log, len_d);
  memcpy(sab_u.buf_w, lim_l, (size_t)len_d * sizeof(c3_w));

  return u3i_slab_mint(&sab_u);
}

#endif /* ifndef VERE64 */

#endif /* ifndef U3_JETS_A_LIMBS_H */
