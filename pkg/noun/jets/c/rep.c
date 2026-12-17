/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

/* _rep_low(): an item's low word.
*/
static inline c3_w
_rep_low(u3_atom i)
{
  c3_w len_w;

  return u3r_word_buffer(&i, &len_w)[0];
}

/* _rep_words(): items of [wid_g] bits (a word or less), each its low
**               [wid_g] bits, through one accumulator: each word of the
**               product written once. The product ends with the last item
**               with bits under the mask.
*/
static u3_atom
_rep_words(c3_g wid_g, u3_noun c)
{
  c3_w     mas_w = ( wid_g >= u3a_word_bits )
                   ? ~(c3_w)0
                   : (((c3_w)1 << wid_g) - 1);
  c3_w     num_w = 0, i_w;
  c3_d     bit_d;
  u3_noun  t;
  c3_w     acc_w = 0;
  c3_g     use_g = 0;
  c3_w*    cur_w;
  u3i_slab sab_u;

  //  check the list (a cell item exits, as does a list ending in an
  //  atom other than null), and find its last item with bits under the
  //  mask: the product ends with its step
  //
  for ( i_w = 0, t = c; u3_nul != t; i_w++, t = u3t(t) ) {
    u3_noun i_t = u3h(t);

    if ( c3n == u3a_is_atom(i_t) ) {
      return u3m_bail(c3__exit);
    }
    if ( _rep_low(i_t) & mas_w ) {
      num_w = i_w + 1;
    }
  }

  if ( 0 == num_w ) {
    return 0;
  }

  bit_d = (c3_d)num_w * wid_g;
  u3i_slab_bare(&sab_u, 0, bit_d);
  cur_w = sab_u.buf_w;

  for ( ; num_w; num_w--, c = u3t(c) ) {
    c3_w val_w = _rep_low(u3h(c)) & mas_w;

    acc_w |= val_w << use_g;

    if ( (c3_w)use_g + wid_g < u3a_word_bits ) {
      use_g += wid_g;
    }
    else {
      //  the word is full: what didn't fit starts the next
      //
      *cur_w++ = acc_w;
      acc_w    = ( use_g ) ? (val_w >> (u3a_word_bits - use_g)) : 0;
      use_g    = (c3_g)(use_g + wid_g - u3a_word_bits);
    }
  }

  if ( use_g ) {
    *cur_w = acc_w;
  }

  return u3i_slab_mint(&sab_u);
}

/* _rep_bytes(): items of [ste_d] bytes, the product [end_d] bytes: each
**               item's low bytes, then zeros to the end of its step.
*/
static u3_atom
_rep_bytes(c3_d ste_d, c3_d end_d, u3_noun c)
{
  u3i_slab sab_u;
  c3_y*    buf_y;
  c3_d     pos_d = 0;

  u3i_slab_bare(&sab_u, 3, end_d);
  buf_y = sab_u.buf_y;

  for ( ; pos_d < end_d; c = u3t(c) ) {
    u3_atom     i_c   = u3h(c);
    c3_d        wid_d = c3_min(ste_d, end_d - pos_d);
    c3_d        cnt_d = c3_min((c3_d)u3r_met(3, i_c), wid_d);
    c3_w        len_w;
    const c3_y* dat_y = (const c3_y*)u3r_word_buffer(&i_c, &len_w);

    memcpy(buf_y + pos_d, dat_y, cnt_d);
    memset(buf_y + pos_d + cnt_d, 0, wid_d - cnt_d);
    pos_d += wid_d;
  }

  return u3i_slab_mint(&sab_u);
}

/* _rep_chops(): items of [b_w] blocks of [a_g], the product [end_w]
**               blocks: each item its whole step (to the product's end),
**               zeros past its data.
*/
static u3_atom
_rep_chops(c3_g a_g, c3_w b_w, c3_w end_w, u3_noun c)
{
  u3i_slab sab_u;
  c3_w     pos_w = 0;

  u3i_slab_bare(&sab_u, a_g, end_w);

  for ( ; pos_w < end_w; c = u3t(c) ) {
    c3_w wid_w = c3_min(b_w, end_w - pos_w);

    u3r_chop(a_g, 0, wid_w, pos_w, sab_u.buf_w, u3h(c));
    pos_w += wid_w;
  }

  return u3i_slab_mint(&sab_u);
}

/* u3qc_rep(): +rep, the items of [c], each cut to [b] blocks of [a], one
**             after another:
**
**   (add $(i +(i), b t.b) (lsh [bloq (mul step i)] (end [bloq step] i.b)))
**
**   The product ends with the last nonzero item: past it, the formula
**   adds zeros.
*/
u3_noun
u3qc_rep(u3_atom a,
         u3_atom b,
         u3_noun c)
{
  c3_g    a_g;
  c3_w    dif_w, b_w, end_w = 0, i_w;
  u3_noun t;

  u3r_bloq_fit(a, &a_g, &dif_w);
  b_w = u3r_step_fit(b, dif_w);

  //  nothing of any item
  //
  if ( 0 == b_w ) {
    for ( t = c; u3_nul != t; t = u3t(t) ) {
      if ( c3n == u3a_is_atom(u3h(t)) ) {
        return u3m_bail(c3__exit);
      }
    }
    return 0;
  }

  //  a step of a word's bits or less: through words
  //
  if ( b_w <= (u3a_word_bits >> a_g) ) {
    return _rep_words((c3_g)(b_w << a_g), c);
  }

  //  measure, and check the list: an item that's a cell exits, as does
  //  a list ending in an atom other than null (the formula takes its
  //  head). the end: [b_w] blocks for each item, to the last item's
  //  data. one past any atom's length (or a saturated step) runs the
  //  formula out of memory
  //
  for ( i_w = 0, t = c; u3_nul != t; i_w++, t = u3t(t) ) {
    u3_noun i_t = u3h(t);
    c3_w    wid_w, pos_w;

    if ( c3n == u3a_is_atom(i_t) ) {
      return u3m_bail(c3__exit);
    }
    if ( 0 == (wid_w = c3_min(u3r_met(a_g, i_t), b_w)) ) {
      continue;
    }
    if (  (i_w && (u3r_step_max == b_w))
       || __builtin_mul_overflow(b_w, i_w, &pos_w)
       || __builtin_add_overflow(pos_w, wid_w, &end_w) )
    {
      return u3m_bail(c3__fail);
    }
  }

  if ( 0 == end_w ) {
    return 0;
  }

  //  a wider step of bytes or more: by bytes
  //
  if ( a_g >= 3 ) {
    c3_g sif_g = a_g - 3;
    c3_d ste_d = ( (c3_d)b_w > (~(c3_d)0 >> sif_g) )
                 ? ~(c3_d)0
                 : ((c3_d)b_w << sif_g);

    return _rep_bytes(ste_d, (c3_d)end_w << sif_g, c);
  }

  //  a wider step of blocks under a byte: by chops
  //
  return _rep_chops(a_g, b_w, end_w, c);
}

u3_noun
u3wc_rep(u3_noun cor)
{
  u3_atom bloq, step;
  u3_noun a, b;
  u3x_mean(cor, {u3x_sam_2, &a},
                {u3x_sam_3, &b});

  //  the formula reads the bite only to place an item
  //
  if ( u3_nul == b ) {
    return 0;
  }

  u3x_bite(a, &bloq, &step);

  return u3qc_rep(bloq, step, b);
}

u3_noun
u3kc_rep(u3_atom a,
         u3_atom b,
         u3_noun c)
{
  u3_noun res = u3qc_rep(a, b, c);
  u3z(a); u3z(b); u3z(c);
  return res;
}
