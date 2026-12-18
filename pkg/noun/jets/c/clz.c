/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

u3_atom
u3qc_clz(u3_atom boq, u3_atom sep, u3_atom a)
{
  c3_g boq_g;
  c3_w sep_w, tot_w;

  //  a span of more bits than a word counts: (2^boq * sep) less the
  //  bits of [a] cut to it, in atoms, as the formula computes it
  //
  if (  (c3n == u3a_is_cat(boq)) || (boq >= u3a_word_bits)
     || (c3n == u3r_safe_word(sep, &sep_w))
     || (((sep_w << (c3_g)boq) >> (c3_g)boq) != sep_w) )
  {
    u3_atom tot = u3ka_mul(u3qc_bex(boq), u3k(sep));
    u3_atom cut = u3qc_end(boq, sep, a);
    c3_w    met_w = u3r_met(0, cut);

    u3z(cut);
    return u3ka_sub(tot, u3i_word(met_w));
  }

  boq_g = boq;
  tot_w = sep_w << boq_g;

  c3_w met_w = u3r_met(0, a);

  if ( met_w <= tot_w ) {
    tot_w -= met_w;
    return u3i_word(tot_w);
  }
  else {
    c3_w wid_w = tot_w >>  u3a_word_bits_log;
    c3_w bit_w = tot_w  & (u3a_word_bits - 1);
    c3_w wor_w;

    if ( bit_w ) {
      wor_w  = u3r_word(wid_w, a);
      wor_w &= ((c3_w)1 << bit_w) - 1;

      if ( wor_w ) {
        return bit_w - (u3a_word_bits - c3_lz_w(wor_w));
      }
    }

    while ( wid_w-- ) {
      wor_w = u3r_word(wid_w, a);

      if ( wor_w ) {
        bit_w += c3_lz_w(wor_w);
        break;
      }

      bit_w += u3a_word_bits;
    }

    return u3i_word(bit_w);
  }
}

u3_noun
u3wc_clz(u3_noun cor)
{
  u3_atom boq, sep, vat;
  {
    u3_noun sam = u3h(u3t(cor));
    u3_noun bit = u3h(sam);

    u3x_bite(bit, &boq, &sep);
    vat = u3x_atom(u3t(sam));
  }

  return u3qc_clz(boq, sep, vat);
}
