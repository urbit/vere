/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

/* u3qc_sew(): +sew, [e] with the span of [c] blocks of [a] at [b]
**             replaced by [d], cut to [c]:
**
**   (add (can a b^e c^d ~) (lsh [a (add b c)] (rsh [a (add b c)] e)))
**
**   The product ends where its data does: [d]'s cut at [b], or [e]'s
**   data, whichever is higher. A span running past any atom (its end
**   saturated, or wrapping) has nothing of [e] above it.
*/
u3_weak
u3qc_sew(u3_atom a,
         u3_atom b,
         u3_atom c,
         u3_atom d,
         u3_atom e
        )
{
  c3_g a_g;
  c3_w dif_w, b_w, c_w, end_w, len_e_w, len_d_w, top_w, siz_w;
  c3_t ful_t;

  if ( 0 == c ) {
    return u3k(e);
  }

  u3r_bloq_fit(a, &a_g, &dif_w);
  b_w = u3r_step_fit(b, dif_w);
  c_w = u3r_step_fit(c, dif_w);

  //  [d] at an offset past any atom: [e] whole, if [d] cut to [c] is 0.
  //  else the formula runs out of memory
  //
  if ( c3_unlikely(u3r_step_max == b_w) ) {
    u3_atom cut = u3qc_end(a, c, d);

    if ( 0 != cut ) {
      u3z(cut);
      return u3m_bail(c3__fail);
    }
    return u3k(e);
  }

  ful_t   = (u3r_step_max == c_w) || __builtin_add_overflow(b_w, c_w, &end_w);
  len_e_w = u3r_met(a_g, e);
  len_d_w = c3_min(u3r_met(a_g, d), c_w);

  //  [e] above the span: none if the span runs past any atom
  //
  top_w = ( !ful_t && (len_e_w > end_w) ) ? len_e_w : 0;

  //  the product's length: [e] below [b], [d]'s cut at [b], [e] above
  //  the span. [d] past a word of blocks: the formula runs out of memory
  //
  siz_w = c3_min(len_e_w, b_w);

  if ( len_d_w ) {
    c3_w dnd_w;

    if ( __builtin_add_overflow(b_w, len_d_w, &dnd_w) ) {
      return u3m_bail(c3__fail);
    }
    siz_w = c3_max(siz_w, dnd_w);
  }
  siz_w = c3_max(siz_w, top_w);

  if ( 0 == siz_w ) {
    return 0;
  }

  {
    u3i_slab    sab_u;
    c3_w        tmp_w;
    const c3_w* src_w;
    c3_w        len_src_w;

    if ( _(u3a_is_cat(e)) ) {
      tmp_w     = e;
      len_src_w = e ? 1 : 0;
      src_w     = &tmp_w;
    }
    else {
      u3a_atom* src_u = u3a_to_ptr(e);
      len_src_w = src_u->len_w;
      src_w     = src_u->buf_w;
    }

    u3i_slab_bare(&sab_u, a_g, siz_w);

    //  [e] below [b] (zeros past its data), then [d] cut to [c]: the
    //  whole span where [e] goes on above it, else [d]'s data
    //
    u3r_chop_words(a_g, 0, c3_min(b_w, siz_w), 0, sab_u.buf_w,
                   len_src_w, src_w);

    if ( top_w ) {
      u3r_chop(a_g, 0, c_w, b_w, sab_u.buf_w, d);
      u3r_chop_words(a_g, end_w, top_w - end_w, end_w, sab_u.buf_w,
                     len_src_w, src_w);
    }
    else if ( len_d_w ) {
      u3r_chop(a_g, 0, len_d_w, b_w, sab_u.buf_w, d);
    }

    return u3i_slab_mint(&sab_u);
  }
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
