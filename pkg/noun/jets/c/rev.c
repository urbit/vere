/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

/* _rev_bits(): [len_w] blocks of 2^[a_g] bits (under a byte) reversed,
**              of which the [num_w] lowest of [dat] have data: no block
**              crosses a word.
*/
static u3_atom
_rev_bits(c3_g a_g, c3_w len_w, c3_w num_w, u3_atom dat)
{
  c3_w        wor_w;
  const c3_w* buf_w = u3r_word_buffer(&dat, &wor_w);
  c3_w        mas_w = ((c3_w)1 << (1 << a_g)) - 1;
  u3i_slab    sab_u;

  u3i_slab_init(&sab_u, a_g, len_w);

  for ( c3_w j_w = 0; j_w < num_w; j_w++ ) {
    c3_d src_d = (c3_d)j_w << a_g;
    c3_d dst_d = (c3_d)(len_w - 1 - j_w) << a_g;
    c3_w val_w = buf_w[src_d >> u3a_word_bits_log]
               >> (src_d & (u3a_word_bits - 1));

    sab_u.buf_w[dst_d >> u3a_word_bits_log]
      |= (val_w & mas_w) << (dst_d & (u3a_word_bits - 1));
  }

  return u3i_slab_mint(&sab_u);
}

/* _rev_bytes(): [len_d] blocks of [bys_d] bytes reversed, from [dat]'s
**               [met_w] bytes. The product ends with the top block's
**               data, so a block wider than any atom isn't allocated.
*/
static u3_atom
_rev_bytes(c3_d bys_d, c3_d len_d, c3_w met_w, u3_atom dat)
{
  c3_w        len_w;
  const c3_y* dat_y = (const c3_y*)u3r_word_buffer(&dat, &len_w);
  c3_d        num_d = ((c3_d)met_w / bys_d) + !!((c3_d)met_w % bys_d);
  c3_d        top_d = c3_min(bys_d, (c3_d)met_w);
  c3_d        tot_d;
  u3i_slab    sab_u;
  c3_y*       buf_y;

  //  the blocks past [len_d] are cut off
  //
  num_d = c3_min(num_d, len_d);

  //  the product: (len - 1) blocks, then the top block's data. past
  //  any atom's length, the formula runs out of memory
  //
  if (  __builtin_mul_overflow(len_d - 1, bys_d, &tot_d)
     || __builtin_add_overflow(tot_d, top_d, &tot_d) )
  {
    return u3m_bail(c3__fail);
  }

  u3i_slab_bare(&sab_u, 3, tot_d);
  buf_y = sab_u.buf_y;

  if ( 1 == bys_d ) {
    memset(buf_y, 0, len_d - num_d);

    for ( c3_d j_d = 0; j_d < num_d; j_d++ ) {
      buf_y[len_d - 1 - j_d] = dat_y[j_d];
    }
  }
  else {
    memset(buf_y, 0, (len_d - num_d) * bys_d);

    for ( c3_d j_d = 0; j_d < num_d; j_d++ ) {
      c3_d src_d = j_d * bys_d;
      c3_d dst_d = (len_d - 1 - j_d) * bys_d;
      c3_d cnt_d = c3_min(bys_d, (c3_d)met_w - src_d);
      c3_d pad_d = ( j_d ) ? (bys_d - cnt_d) : (top_d - cnt_d);

      memcpy(buf_y + dst_d, dat_y + src_d, cnt_d);
      memset(buf_y + dst_d + cnt_d, 0, pad_d);
    }
  }

  return u3i_slab_mint(&sab_u);
}

/* u3qc_rev(): +rev, the [len] blocks of [boz] in [dat] in reverse order.
*/
u3_noun
u3qc_rev(u3_atom boz,
         u3_atom len,
         u3_atom dat)
{
  c3_g a_g;
  c3_w dif_w;
  c3_d len_d;

  //  no data, or no blocks: the formula cuts [dat] to nothing
  //
  if ( (0 == dat) || (0 == len) ) {
    return 0;
  }

  //  a length past a chub: more blocks than any atom has (saturated)
  //
  if ( c3n == u3r_safe_chub(len, &len_d) ) {
    len_d = ~(c3_d)0;
  }

  u3r_bloq_fit(boz, &a_g, &dif_w);

  if ( a_g < 3 ) {
    c3_w num_w = u3r_met(a_g, dat);

    //  a product of more blocks than a word counts: past any atom
    //
    if ( len_d > u3r_step_max ) {
      return u3m_bail(c3__fail);
    }
    return _rev_bits(a_g, (c3_w)len_d, c3_min(num_w, (c3_w)len_d), dat);
  }
  else {
    //  bytes a block: 2^(a_g - 3), scaled by the laundered shift, and
    //  saturated past a chub (one block holds any atom)
    //
    c3_d bys_d = (c3_d)1 << (a_g - 3);

    if ( dif_w ) {
      bys_d = (  (dif_w >= u3a_chub_bits)
              || (bys_d > (~(c3_d)0 >> dif_w)) )
              ? ~(c3_d)0
              : (bys_d << dif_w);
    }

    return _rev_bytes(bys_d, len_d, u3r_met(3, dat), dat);
  }
}

u3_noun
u3wc_rev(u3_noun cor)
{
  u3_noun boz, len, dat;

  boz = u3h(u3h(u3t(cor)));
  len = u3h(u3t(u3h(u3t(cor))));
  dat = u3t(u3t(u3h(u3t(cor))));

  if ( (c3n == u3ud(boz)) ||
       (c3n == u3ud(len)) ||
       (c3n == u3ud(dat)) )
  {
    return u3m_bail(c3__exit);
  } else {
    return u3qc_rev(boz, len, dat);
  }
}

u3_noun
u3kc_rev(u3_atom boz,
         u3_atom len,
         u3_atom dat)
{
  u3_noun res = u3qc_rev(boz, len, dat);
  u3z(boz); u3z(len); u3z(dat);
  return res;
}
