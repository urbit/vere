/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/u.h"
#include "jets/w.h"

#include "noun.h"

/* _word_rip(): [c] in items of [wid_g] bits (1 to a word's), low first.
**
**   Each item is read from the atom's words: no slab, no chop. The
**   item count is figured in 64 bits, so no atom is too long to measure.
*/
static u3_noun
_word_rip(c3_g wid_g, u3_atom c)
{
  c3_w        dat_w = c;
  const c3_w* buf_w;
  c3_w        len_w;
  c3_d        bit_d, num_d, i_d;
  c3_w        mas_w = ~(c3_w)0 >> (u3a_word_bits - wid_g);
  u3_noun     pro   = u3_nul;

  if ( _(u3a_is_cat(c)) ) {
    buf_w = &dat_w;
    len_w = c ? 1 : 0;
  }
  else {
    u3a_atom* c_u = u3a_to_ptr(c);
    buf_w = c_u->buf_w;
    len_w = c_u->len_w;
  }

  if ( !len_w ) {
    return u3_nul;
  }

  bit_d = ((c3_d)(len_w - 1) << u3a_word_bits_log)
        + c3_bits_word(buf_w[len_w - 1]);
  num_d = (bit_d + wid_g - 1) / wid_g;

  //  cons from the last item down
  //
  for ( i_d = num_d; i_d > 0; i_d-- ) {
    c3_d pos_d = (i_d - 1) * wid_g;
    c3_d wor_d = pos_d >> u3a_word_bits_log;
    c3_g off_g = pos_d & (u3a_word_bits - 1);
    c3_w val_w = buf_w[wor_d] >> off_g;

    if ( ((c3_w)off_g + wid_g > u3a_word_bits) && (wor_d + 1 < len_w) ) {
      val_w |= buf_w[wor_d + 1] << (u3a_word_bits - off_g);
    }

    pro = u3nc(u3i_word(val_w & mas_w), pro);
  }

  return pro;
}

/* _slab_rip(): [c] in items of [b] bloqs of [a], wider than a word.
*/
static u3_noun
_slab_rip(c3_g a_g, c3_w b_w, u3_atom c)
{
  c3_w    met_w = u3r_met(a_g, c);
  c3_w    num_w = ( met_w ) ? (1 + ((met_w - 1) / b_w)) : 0;
  u3_noun pro   = u3_nul;

  for ( c3_w i_w = num_w; i_w > 0; i_w-- ) {
    u3i_slab sab_u;

    u3i_slab_bare(&sab_u, a_g, b_w);
    u3r_chop(a_g, (i_w - 1) * b_w, b_w, 0, sab_u.buf_w, c);
    pro = u3nc(u3i_slab_mint(&sab_u), pro);
  }

  return pro;
}

u3_noun
u3qc_rip(u3_atom a,
         u3_atom b,
         u3_atom c)
{
  if ( c3n == u3a_is_cat(a) ) {
    return u3m_bail(c3__fail);
  }

  if ( c3n == u3a_is_cat(b) ) {
    return u3m_bail(c3__fail);
  }

  if ( a >= u3a_word_bits ) {
    return u3m_bail(c3__fail);
  }

  //  a step of 0 cuts nothing off a nonzero atom: the formula never
  //  ends. below, the list's length would divide by it
  //
  if ( 0 == b ) {
    return u3m_bail(c3__fail);
  }

  //  items of a word or less. the shift is a word's: at 64 bits, [a]
  //  can be 32 or more, past the width of an int
  //
  if ( b <= ((c3_w)u3a_word_bits >> a) ) {
    return _word_rip((c3_g)(b << a), c);
  }

  return _slab_rip((c3_g)a, b, c);
}

u3_noun
u3wc_rip(u3_noun cor)
{
  u3_atom bloq, step;
  u3_noun a, b;
  u3x_mean(cor, {u3x_sam_2, &a},
                {u3x_sam_3, &b});

  //  the formula reads the bite only to cut a nonzero atom
  //
  if ( 0 == b ) {
    return u3_nul;
  }

  u3x_bite(a, &bloq, &step);

  return u3qc_rip(bloq, step, u3x_atom(b));
}

u3_noun
u3kc_rip(u3_atom a,
         u3_atom b,
         u3_atom c)
{
  u3_noun pro = u3qc_rip(a, b, c);
  u3z(a); u3z(b); u3z(c);
  return pro;
}

/* u3uc_rip(): array driver of u3wc_rip.
*/
u3_noun
u3uc_rip(u3_noun* arg)
{
  u3_atom bloq, step;

  if ( 0 == arg[1] ) {
    return u3_nul;
  }

  u3x_bite(arg[0], &bloq, &step);
  return u3qc_rip(bloq, step, u3x_atom(arg[1]));
}
