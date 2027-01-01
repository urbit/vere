/// @file

#include "jets/q.h"
#include "jets/u.h"
#include "jets/w.h"

#include "noun.h"
#include "jets/a/limbs.h"


  /* u3qc_sqt(): [a]'s integer square root and remainder, through
  **             mpn_sqrtrem(): on [a]'s words in place at 64 bits, on
  **             a copy of them as limbs at 32.
  */
  u3_noun
  u3qc_sqt(u3_atom a)
  {
    const c3_w* buf_w;
    c3_w        len_w;

    if ( 0 == a ) {
      return u3nc(0, 0);
    }

    buf_w = u3r_word_buffer(&a, &len_w);

    //  the root fits in half of [a]'s words, rounded up; the remainder,
    //  at most twice the root, in [a]'s
    //
    c3_w     s_len_w = (c3_w)(((c3_d)len_w + 1) >> 1);
    u3_atom  s, r;

#ifdef VERE64
    {
      u3i_slab  s_u, r_u;
      mp_size_t r_lim_i;

      u3i_slab_bare(&s_u, u3a_word_bits_log, s_len_w);
      u3i_slab_bare(&r_u, u3a_word_bits_log, len_w);

      r_lim_i = mpn_sqrtrem((mp_limb_t*)s_u.buf_w, (mp_limb_t*)r_u.buf_w,
                            (const mp_limb_t*)buf_w, len_w);

      //  only the remainder's [r_lim_i] limbs are written
      //
      memset(r_u.buf_w + r_lim_i, 0,
             (size_t)(len_w - r_lim_i) * sizeof(c3_w));

      s = u3i_slab_mint(&s_u);
      r = u3i_slab_mint(&r_u);
    }
#else
    {
      //  limbs for [a], the root and the remainder, in one buffer
      //
      mp_size_t  a_lim_i = _cqa_limbs_size(len_w);
      mp_size_t  s_lim_i = (a_lim_i + 1) >> 1;
      mp_size_t  r_lim_i;
      _cqa_limbs scr_u;
      mp_limb_t* a_lim_l = _cqa_limbs_get(&scr_u, (c3_d)a_lim_i + s_lim_i
                                                 + a_lim_i);
      mp_limb_t* s_lim_l = a_lim_l + a_lim_i;
      mp_limb_t* q_lim_l = s_lim_l + s_lim_i;

      _cqa_limbs_load(a_lim_l, buf_w, len_w);

      r_lim_i = mpn_sqrtrem(s_lim_l, q_lim_l, a_lim_l, a_lim_i);

      //  only the remainder's [r_lim_i] limbs are written
      //
      memset(q_lim_l + r_lim_i, 0,
             (size_t)(a_lim_i - r_lim_i) * sizeof(mp_limb_t));

      s = _cqa_limbs_mint(s_lim_l, s_len_w);
      r = _cqa_limbs_mint(q_lim_l, len_w);

      _cqa_limbs_put(&scr_u);
    }
#endif

    return u3nc(s, r);
  }
  u3_noun
  u3wc_sqt(u3_noun cor)
  {
    u3_noun a;

    if ( (u3_none == (a = u3r_at(u3x_sam, cor))) ||
         (c3n == u3ud(a)) )
    {
      return u3m_bail(c3__exit);
    } else {
      return u3qc_sqt(a);
    }
  }

/* u3uc_sqt(): array driver of u3wc_sqt.
*/
u3_noun
u3uc_sqt(u3_noun* arg)
{
  if ( c3n == u3ud(arg[0]) ) {
    return u3m_bail(c3__exit);
  }
  return u3qc_sqt(arg[0]);
}

