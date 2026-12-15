/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

u3_weak
u3qc_sew(u3_atom a,
         u3_atom b,
         u3_atom c,
         u3_atom d,
         u3_atom e
        )
{
  c3_w b_w, c_w, end_w;
  if (0 == c) return u3k(e);

  //  whole bytes, of a far atom or into one: its files, around the
  //  bytes sewn in, with nothing of its copied
  //
  if (  (c3y == u3a_is_cat(a))
     && (a >= 3) && (a < u3a_word_bits)
     && (u3r_is_far(e) || u3r_is_far(d)) )
  {
    u3i_bond bon_u;
    c3_d     off_d, wid_d, len_d = u3r_met_d(3, e);

    if (  !u3r_bloq_bytes((c3_g)a, b, &off_d)
       || !u3r_bloq_bytes((c3_g)a, c, &wid_d) )
    {
      return u3_none;
    }

    u3i_bond_init(&bon_u);
    u3i_bond_atom(&bon_u, e, 0, off_d);
    u3i_bond_atom(&bon_u, d, 0, wid_d);

    if ( len_d > (off_d + wid_d) ) {
      u3i_bond_atom(&bon_u, e, off_d + wid_d, len_d - (off_d + wid_d));
    }
    return u3i_bond_mint(&bon_u);
  }
  if ( !_(u3r_safe_word(b, &b_w)) ||
       !_(u3r_safe_word(c, &c_w)) ) {
    return u3_none;
  }
  //  the end of the span must not wrap: the slab is sized by it, and
  //  the span is written at [b_w]
  //
  if ( __builtin_add_overflow(b_w, c_w, &end_w) ) {
    return u3_none;
  }
  if ( !_(u3a_is_cat(a)) || (a >= u3a_word_bits) ) {
    return u3m_bail(c3__fail);
  }

  c3_g a_g = a;
  c3_w len_e_w = u3r_met(a_g, e);
  u3i_slab sab_u;
  c3_w* src_w;
  c3_w len_src_w;
  if ( _(u3a_is_cat(e)) ) {
    len_src_w = e ? 1 : 0;
    src_w = &e;
  }
  else {
    u3r_peek        src_v;
    const u3r_peek* src_u = u3r_look(&src_v, u3a_to_ptr(e));
    len_src_w = src_u->len_w;
    src_w = (c3_w*)src_u->buf_w;
  }
  u3i_slab_init(&sab_u, a_g, c3_max(len_e_w, end_w));
  u3r_chop_words(a_g, 0, b_w, 0, sab_u.buf_w, len_src_w, src_w);
  u3r_chop(a_g, 0, c_w, b_w, sab_u.buf_w, d);
  if (len_e_w > end_w) {
    u3r_chop_words(a_g,
             end_w,
             len_e_w - end_w,
             end_w,
             sab_u.buf_w,
             len_src_w,
             src_w);
  }
  return u3i_slab_mint(&sab_u);
}

u3_weak
u3wc_sew(u3_noun cor)
{
  u3_noun a, b, c, d, e;
  a = u3h(u3h(u3t(cor)));
  b = u3h(u3h(u3t(u3h(u3t(cor)))));
  c = u3h(u3t(u3h(u3t(u3h(u3t(cor))))));
  d = u3t(u3t(u3h(u3t(u3h(u3t(cor))))));
  e = u3t(u3t(u3h(u3t(cor))));

  if ( (c3n == u3ud(a)) ||
       (c3n == u3ud(b)) ||
       (c3n == u3ud(c)) ||
       (c3n == u3ud(d)) ||
       (c3n == u3ud(e)) )
  {
    return u3m_bail(c3__fail);
  } else {
    return u3qc_sew(a, b, c, d, e);
  }
}
