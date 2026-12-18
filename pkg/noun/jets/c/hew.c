/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

/* _hew_ste: the step that +hew returns, its own plus each leaf's, in
**           bloqs of the bite: a chub while every addend is direct and
**           the sum fits, else an atom.
*/
typedef struct {
  c3_d    sum_d;              //  the sum, while [big] is none
  u3_weak big;                //  the sum, as an atom
} _hew_ste;

static inline void
_hew_ste_add(_hew_ste* ste_u, u3_atom a)
{
  c3_d sum_d;

  if ( c3_likely(  (u3_none == ste_u->big)
                && (c3y == u3a_is_cat(a))
                && !__builtin_add_overflow(ste_u->sum_d, (c3_d)a, &sum_d)) )
  {
    ste_u->sum_d = sum_d;
  }
  else {
    if ( u3_none == ste_u->big ) {
      ste_u->big = u3i_chub(ste_u->sum_d);
    }
    ste_u->big = u3ka_add(ste_u->big, u3k(a));
  }
}

/* _hew_in(): slice [vat] by the shape of [sam], from [pos_w] (in [a_g],
**            saturated), adding each leaf to [ste_u]: each leaf a width,
**            cut as +cut does.
*/
static c3_w
_hew_in(c3_g      a_g,
        c3_w    dif_w,
        c3_w    pos_w,
        u3_atom   vat,
        u3_noun   sam,
        u3_noun*  out,
        _hew_ste* ste_u)
{
  u3_noun h, t, *l, *r;

  while ( c3y == u3r_cell(sam, &h, &t) ) {
    *out  = u3i_defcons(&l, &r);
    pos_w = _hew_in(a_g, dif_w, pos_w, vat, h, l, ste_u);
    sam   = t;
    out   = r;
  }

  if ( !sam ) {
    *out = 0;
    return pos_w;
  }
  else {
    c3_w ful_w = u3r_step_fit(sam, dif_w);
    c3_w len_w = u3r_met(a_g, vat);

    _hew_ste_add(ste_u, sam);

    if ( pos_w >= len_w ) {
      *out = 0;
    }
    else {
      u3i_slab sab_u;
      c3_w     wid_w = c3_min(ful_w, len_w - pos_w);

      u3i_slab_bare(&sab_u, a_g, wid_w);
      u3r_chop(a_g, pos_w, wid_w, 0, sab_u.buf_w, vat);
      *out = u3i_slab_mint(&sab_u);
    }

    return ( (pos_w + ful_w) < pos_w ) ? u3r_step_max : (pos_w + ful_w);
  }
}

u3_noun
u3qc_hew(u3_atom boq,
         u3_atom sep,
         u3_atom vat,
         u3_noun sam)
{
  c3_g     a_g;
  c3_w     dif_w;
  u3_noun  pro;
  _hew_ste ste_u = { 0, u3_none };

  _hew_ste_add(&ste_u, sep);
  u3r_bloq_fit(boq, &a_g, &dif_w);
  _hew_in(a_g, dif_w, u3r_step_fit(sep, dif_w), vat, sam, &pro, &ste_u);

  return u3nt(pro, u3k(boq), ( u3_none == ste_u.big )
                             ? u3i_chub(ste_u.sum_d)
                             : ste_u.big);
}

u3_noun
u3wc_hew(u3_noun cor)
{
  u3_atom boq, sep, vat;
  u3_noun sam;
  {
    u3_noun pay = u3t(cor);
    u3_noun con = u3t(pay);
    u3_noun gat = u3t(con);       // outer gate
    u3_noun cam = u3h(u3t(gat));  // outer sample
    u3_noun   d = u3h(con);

    boq = u3x_atom(u3h(d));
    sep = u3x_atom(u3t(d));
    vat = u3x_atom(u3t(cam));
    sam = u3h(pay);
  }

  return u3qc_hew(boq, sep, vat, sam);
}
