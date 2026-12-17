/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

/* _plot_add(): a length plus a length, bailing where the sum wraps.
**
**   Each length is summed twice, sizing the slab and placing what
**   is written into it: a wrapped sum sizes the slab short of the
**   places written.
*/
static inline c3_w
_plot_add(c3_w a_w, c3_w b_w)
{
  c3_w c_w;

  if ( __builtin_add_overflow(a_w, b_w, &c_w) ) {
    return (c3_w)u3m_bail(c3__fail);
  }

  return c_w;
}

/* _plot_rig(): a length of [foq_g] bloqs in [toq_g] bloqs, rounded up,
**              bailing where it doesn't fit a word.
*/
static inline c3_w
_plot_rig(c3_g foq_g, c3_w sep_w, c3_g toq_g)
{
  if ( foq_g >= toq_g ) {
    c3_g dif_g = foq_g - toq_g;

    if ( dif_g && sep_w
       && ((dif_g >= u3a_word_bits) || (sep_w >> (u3a_word_bits - dif_g))) )
    {
      return (c3_w)u3m_bail(c3__fail);
    }

    return ( dif_g ) ? (sep_w << dif_g) : sep_w;
  }
  else {
    c3_g dif_g = toq_g - foq_g;

    if ( dif_g >= u3a_word_bits ) {
      return !!sep_w;
    }

    return (sep_w >> dif_g) + !!(sep_w & (((c3_w)1 << dif_g) - 1));
  }
}

// XX optimize
//
static c3_w
_met_plat_m(c3_g a_g, c3_w fum_w, c3_w met_w, u3_atom vat)
{
  c3_w len_w, wor_w;

  {
    u3i_slab sab_u;
    u3i_slab_init(&sab_u, a_g, met_w);
    u3r_chop(a_g, fum_w, met_w, 0, sab_u.buf_w, vat);

    len_w = sab_u.len_w;

    while ( len_w && !sab_u.buf_w[len_w - 1] ) {
      len_w--;
    }

    wor_w = !len_w ? 0 : sab_u.buf_w[len_w - 1];

    u3i_slab_free(&sab_u);
  }


  if ( !len_w ) {
    return 0;
  }

  //  the slice's length in bloqs, as u3r_met() measures it, for any
  //  word size
  //
  {
    c3_d bit_d = ((c3_d)(len_w - 1) << u3a_word_bits_log)
               + c3_bits_word(wor_w);
    c3_d met_d = (bit_d >> a_g) + !!(bit_d & (((c3_d)1 << a_g) - 1));

#ifndef VERE64
    if ( met_d > c3_w_max ) {
      return (c3_w)u3m_bail(c3__fail);
    }
#endif

    return (c3_w)met_d;
  }
}

static c3_w
_met_list(c3_g    a_g,
          c3_w  sep_w,
          u3_noun b_p,
          u3_noun end);

static c3_w
_met_pair(c3_g* las_g,
          c3_w  sep_w,
          u3_noun a_p,
          u3_noun b_p,
          c3_g* new_g)
{
  c3_g res_g, a_g;

  while ( c3y == u3a_is_cell(a_p) ) {
    sep_w = _met_pair(las_g, sep_w, u3h(a_p), u3t(a_p), &res_g);
    las_g = &res_g;
    a_p   = u3h(b_p);
    b_p   = u3t(b_p);
  }

  if ( !_(u3a_is_cat(a_p)) || (a_p >= u3a_word_bits) ) {
    return u3m_bail(c3__fail);
  }

  a_g = (c3_g)a_p;

  if ( las_g && (a_g != *las_g) ) {
    sep_w = _plot_rig(*las_g, sep_w, a_g);
  }

  *new_g = a_g;
  return _met_list(a_g, sep_w, b_p, u3_nul);
}

/* _met_list(): the list [b_p] as vat as [end]: its tail, or nothing.
*/
static c3_w
_met_list(c3_g    a_g,
          c3_w  sep_w,
          u3_noun b_p,
          u3_noun end)
{
  if ( end != b_p ) {
    c3_w met_w;
    u3_noun  i, t = b_p;

    do {
      u3x_cell(t, &i, &t);

      //  ?@  i.b.p
      if ( c3y == u3a_is_atom(i) ) {
        met_w  = u3r_met(a_g, i);
        sep_w  = _plot_add(sep_w, met_w);
      }
      else {
        u3_noun i_i, t_i;
        u3x_cell(i, &i_i, &t_i);

        //  ?=(@ -.i.b.p)
        if ( c3y == u3a_is_atom(i_i) ) {
          if ( !_(u3a_is_cat(i_i)) ) {
            return u3m_bail(c3__fail);
          }

          //  the formula's +fax takes (end [a.p p.i.b.p] q.i.b.p) of it
          //
          u3x_atom(t_i);

          met_w  = (c3_w)i_i;
          sep_w  = _plot_add(sep_w, met_w);
        }
        else {
          u3_noun  l, r;
          c3_o cel_o = u3r_cell(i_i, &l, &r);

          //  ?=([%c ~] -.i.b.p)
          if ( (c3y == cel_o) && ('c' == l) && (u3_nul == r) ) {
            u3_atom p_p_t_i = u3x_atom(u3h(u3h(t_i)));
            u3_atom q_p_t_i = u3x_atom(u3t(u3h(t_i)));
            u3_atom q_t_i   = u3x_atom(u3t(t_i));

            if (  !_(u3a_is_cat(p_p_t_i))
               || !_(u3a_is_cat(q_p_t_i))
               || !_(u3a_is_cat(q_t_i)) )
            {
              return u3m_bail(c3__fail);
            }

            met_w  = (c3_w)q_p_t_i;
            sep_w  = _plot_add(sep_w, met_w);
          }
          //  ?=([%m ~] -.i.b.p)
          else if ( (c3y == cel_o) && ('m' == l) && (u3_nul == r) ) {
            u3_atom p_p_t_i = u3x_atom(u3h(u3h(t_i)));
            u3_atom q_p_t_i = u3x_atom(u3t(u3h(t_i)));
            u3_atom q_t_i   = u3x_atom(u3t(t_i));

            if (  !_(u3a_is_cat(p_p_t_i))
               || !_(u3a_is_cat(q_p_t_i))
               || !_(u3a_is_cat(q_t_i)) )
            {
              return u3m_bail(c3__fail);
            }

            met_w  = _met_plat_m(a_g, (c3_w)p_p_t_i, (c3_w)q_p_t_i, q_t_i);
            sep_w  = _plot_add(sep_w, met_w);
          }
          //  ?=([%s ~] -.i.b.p) (assumed)
          else {
            c3_g new_g;
            u3x_cell(t_i, &l, &r);

            sep_w = _met_pair(&a_g, sep_w, l, r, &new_g);

            if ( new_g != a_g ) {
              sep_w = _plot_rig(new_g, sep_w, a_g);
            }
          }
        }
      }
    }
    while ( end != t );
  }

  return sep_w;
}

static c3_w
_fax_list(u3i_slab* sab_u,
          c3_g        a_g,
          c3_w      sep_w,
          u3_noun     b_p,
          u3_noun     end);

static c3_w
_fax_pair(u3i_slab* sab_u,
          c3_g*     las_g,
          c3_w      sep_w,
          u3_noun     a_p,
          u3_noun     b_p,
          c3_g*     new_g)
{
  c3_g res_g, a_g;

  while ( c3y == u3a_is_cell(a_p) ) {
    sep_w = _fax_pair(sab_u, las_g, sep_w, u3h(a_p), u3t(a_p), &res_g);
    las_g = &res_g;
    a_p   = u3h(b_p);
    b_p   = u3t(b_p);
  }

  if ( !_(u3a_is_cat(a_p)) || (a_p >= u3a_word_bits) ) {
    return u3m_bail(c3__fail);
  }

  a_g = (c3_g)a_p;

  if ( las_g && (a_g != *las_g) ) {
    sep_w = _plot_rig(*las_g, sep_w, a_g);
  }

  *new_g = a_g;
  return _fax_list(sab_u, a_g, sep_w, b_p, u3_nul);
}

/* _fax_list(): the list [b_p] as vat as [end]: its tail, or nothing.
*/
static c3_w
_fax_list(u3i_slab* sab_u,
          c3_g        a_g,
          c3_w      sep_w,
          u3_noun     b_p,
          u3_noun     end)
{
  if ( end != b_p ) {
    c3_w met_w;
    u3_noun  i, t = b_p;

    do {
      u3x_cell(t, &i, &t);

      //  ?@  i.b.p
      if ( c3y == u3a_is_atom(i) ) {
        met_w  = u3r_met(a_g, i);

        u3r_chop(a_g, 0, met_w, sep_w, sab_u->buf_w, i);

        sep_w  = _plot_add(sep_w, met_w);
      }
      else {
        u3_noun i_i, t_i;
        u3x_cell(i, &i_i, &t_i);

        //  ?=(@ -.i.b.p)
        if ( c3y == u3a_is_atom(i_i) ) {
          if ( !_(u3a_is_cat(i_i)) ) {
            return u3m_bail(c3__fail);
          }

          met_w  = (c3_w)i_i;

          u3r_chop(a_g, 0, met_w, sep_w, sab_u->buf_w, u3x_atom(t_i));

          sep_w  = _plot_add(sep_w, met_w);
        }
        else {
          u3_noun  l, r;
          c3_o cel_o = u3r_cell(i_i, &l, &r);

          //  ?=([%c ~] -.i.b.p)
          if ( (c3y == cel_o) && ('c' == l) && (u3_nul == r) ) {
            u3_atom p_p_t_i = u3x_atom(u3h(u3h(t_i)));
            u3_atom q_p_t_i = u3x_atom(u3t(u3h(t_i)));
            u3_atom q_t_i   = u3x_atom(u3t(t_i));

            if (  !_(u3a_is_cat(p_p_t_i))
               || !_(u3a_is_cat(q_p_t_i))
               || !_(u3a_is_cat(q_t_i)) )
            {
              return u3m_bail(c3__fail);
            }

            met_w  = (c3_w)q_p_t_i;

            u3r_chop(a_g, (c3_w)p_p_t_i, met_w, sep_w, sab_u->buf_w, q_t_i);

            sep_w  = _plot_add(sep_w, met_w);
          }
          //  ?=([%m ~] -.i.b.p)
          else if ( (c3y == cel_o) && ('m' == l) && (u3_nul == r) ) {
            u3_atom p_p_t_i = u3x_atom(u3h(u3h(t_i)));
            u3_atom q_p_t_i = u3x_atom(u3t(u3h(t_i)));
            u3_atom q_t_i   = u3x_atom(u3t(t_i));

            if (  !_(u3a_is_cat(p_p_t_i))
               || !_(u3a_is_cat(q_p_t_i))
               || !_(u3a_is_cat(q_t_i)) )
            {
              return u3m_bail(c3__fail);
            }

            met_w = _met_plat_m(a_g, (c3_w)p_p_t_i, (c3_w)q_p_t_i, q_t_i);

            u3r_chop(a_g, (c3_w)p_p_t_i, met_w, sep_w, sab_u->buf_w, q_t_i);

            sep_w  = _plot_add(sep_w, met_w);
          }
          //  ?=([%s ~] -.i.b.p) (assumed)
          else {
            c3_g new_g;
            u3x_cell(t_i, &l, &r);

            sep_w = _fax_pair(sab_u, &a_g, sep_w, l, r, &new_g);

            if ( new_g != a_g ) {
              sep_w = _plot_rig(new_g, sep_w, a_g);
            }
          }
        }
      }
    }
    while ( end != t );
  }

  return sep_w;
}

u3_noun
u3qg_plot_met(u3_noun a_p, u3_noun b_p)
{
  c3_g out_g;
  c3_w sep_w = _met_pair(NULL, 0, a_p, b_p, &out_g);

  return u3nc(out_g, u3i_word(sep_w));
}

u3_noun
u3wg_plot_met(u3_noun cor)
{
  u3_noun a_p, b_p;
  {
    u3_noun sam = u3h(u3t(cor));
    a_p = u3h(sam);
    b_p = u3t(sam);
  }
  return u3qg_plot_met(a_p, b_p);
}

/* _fax_far(): c3y if the element [i] of a list of blocks of [a_g],
**   which are whole bytes, is bytes of a far atom (see far.h): [vat],
**   and how many.
*/
static c3_t
_fax_far(c3_g a_g, u3_noun i, u3_atom* vat, c3_d* byt_d)
{
  if ( c3y == u3a_is_atom(i) ) {
    *vat   = i;
    *byt_d = u3r_met_d(a_g, i) << (a_g - 3);
    return u3r_is_far(i);
  }
  else {
    u3_noun i_i = u3h(i);
    u3_noun t_i = u3t(i);

    *vat = t_i;
    return (c3y == u3a_is_atom(i_i))
        && u3r_is_far(t_i)
        && u3r_bloq_bytes(a_g, i_i, byt_d);
  }
}

/* _fax_flat(): c3y if no plot in the list [b_p] has blocks longer than
**   [a_g]: what it comes to is then the same wherever it's put, in
**   blocks of [a_g].
*/
static c3_t
_fax_flat(c3_g a_g, u3_noun b_p)
{
  for ( ; c3y == u3du(b_p); b_p = u3t(b_p) ) {
    u3_noun i = u3h(b_p);
    u3_noun l, r;

    //  [[%s ~] a b]: a plot
    //
    if (  (c3y == u3du(i))
       && (c3y == u3du(u3h(i)))
       && ('c' != u3h(u3h(i)))
       && ('m' != u3h(u3h(i))) )
    {
      if (  (c3n == u3r_cell(u3t(i), &l, &r))
         || !_(u3a_is_cat(l))
         || (l > a_g)
         || !_fax_flat(a_g, r) )
      {
        return 0;
      }
    }
  }
  return u3_nul == b_p;
}

/* _fax_part: some of a list of blocks of [a_g]: from [run] as vat as
**   [end].
*/
typedef struct {
  c3_g    a_g;
  u3_noun run;
  u3_noun end;
} _fax_part;

/* _fax_bond: a plot as pieces, where the bytes of the far atoms in it
**   are theirs, and never copied: the parts since the last of them.
*/
typedef struct {
  u3i_bond   bon_u;
  c3_d       byt_d;                     //  bytes before the parts
  _fax_part* par_u;
  c3_w       num_w;
} _fax_bond;

/* _fax_count(): c3y if the plot [a_p b_p] is lists of blocks no longer
**   than a byte, each flat (see _fax_flat()): then a byte of it is the
**   same byte wherever it starts. counts the lists at [lis_w] and the
**   far atoms that are whole bytes of one at [far_w].
*/
static c3_t
_fax_count(u3_noun a_p, u3_noun b_p, c3_w* lis_w, c3_w* far_w)
{
  u3_noun t;

  while ( c3y == u3a_is_cell(a_p) ) {
    if (  !_fax_count(u3h(a_p), u3t(a_p), lis_w, far_w)
       || (c3n == u3du(b_p)) )
    {
      return 0;
    }
    a_p = u3h(b_p);
    b_p = u3t(b_p);
  }

  if ( !_(u3a_is_cat(a_p)) || (a_p > 3) ) {
    return 0;
  }

  if ( 3 == a_p ) {
    for ( t = b_p; c3y == u3du(t); t = u3t(t) ) {
      u3_atom vat;
      c3_d    byt_d;

      if ( _fax_far(3, u3h(t), &vat, &byt_d) ) {
        (*far_w)++;
      }
    }
  }

  (*lis_w)++;
  return _fax_flat(3, b_p);
}

/* _fax_parts(): the parts of [fab_u], measured or, into [sab_u],
**   made: produces their blocks, of the last part's length.
*/
static c3_w
_fax_parts(_fax_bond* fab_u, u3i_slab* sab_u)
{
  c3_w sep_w = 0;
  c3_w i_w;

  for ( i_w = 0; i_w < fab_u->num_w; i_w++ ) {
    _fax_part* par_u = &fab_u->par_u[i_w];

    if ( i_w && (par_u->a_g != par_u[-1].a_g) ) {
      sep_w = u3qc_rig_s(par_u[-1].a_g, sep_w, par_u->a_g);
    }

    sep_w = sab_u
          ? _fax_list(sab_u, par_u->a_g, sep_w, par_u->run, par_u->end)
          : _met_list(par_u->a_g, sep_w, par_u->run, par_u->end);
  }
  return sep_w;
}

/* _fax_flush(): the parts of [fab_u] are made, and are next: whole
**   bytes, if [far_t] says a far atom follows them. produces their
**   blocks, of the last part's length.
*/
static c3_w
_fax_flush(_fax_bond* fab_u, c3_t far_t)
{
  c3_w sep_w = _fax_parts(fab_u, 0);
  c3_d byt_d = fab_u->num_w
             ? (((c3_d)sep_w << fab_u->par_u[fab_u->num_w - 1].a_g) + 7) >> 3
             : 0;

  if ( byt_d ) {
    u3i_slab sab_u;
    u3_atom  vat;

    u3i_slab_init(&sab_u, 3, byt_d);
    _fax_parts(fab_u, &sab_u);
    vat = u3i_slab_mint(&sab_u);

    u3i_bond_atom(&fab_u->bon_u, vat, 0,
                  far_t ? byt_d : u3r_met_d(3, vat));
    u3z(vat);
  }

  if ( far_t ) {
    fab_u->byt_d += byt_d;
    fab_u->num_w  = 0;
  }
  return sep_w;
}

/* _fax_join(): the plot [a_p b_p], which _fax_count() has passed, is
**   next: what's between two far atoms is made as ever.
*/
static void
_fax_join(_fax_bond* fab_u, u3_noun a_p, u3_noun b_p)
{
  while ( c3y == u3a_is_cell(a_p) ) {
    _fax_join(fab_u, u3h(a_p), u3t(a_p));
    a_p = u3h(b_p);
    b_p = u3t(b_p);
  }

  {
    c3_g    a_g = (c3_g)a_p;
    u3_noun run = b_p;
    u3_noun t;

    for ( t = b_p; u3_nul != t; t = u3t(t) ) {
      u3_atom vat;
      c3_d    byt_d;

      if ( (3 == a_g) && _fax_far(3, u3h(t), &vat, &byt_d) ) {
        //  the part before it, if empty, still ends on a whole byte
        //
        fab_u->par_u[fab_u->num_w++] = (_fax_part){ a_g, run, t };
        _fax_flush(fab_u, 1);

        u3i_bond_atom(&fab_u->bon_u, vat, 0, byt_d);
        fab_u->byt_d += byt_d;
        run = u3t(t);
      }
    }

    fab_u->par_u[fab_u->num_w++] = (_fax_part){ a_g, run, u3_nul };
  }
}

u3_noun
u3qg_plot_fax(u3_noun a_p, u3_noun b_p)
{
  //  whole bytes of far atoms, in lists of bytes
  //
  {
    c3_w lis_w = 0, far_w = 0;

    if ( _fax_count(a_p, b_p, &lis_w, &far_w) && far_w ) {
      _fax_bond fab_u = {0};
      c3_g      las_g;
      c3_w      sep_w;
      u3_atom   pro;

      fab_u.par_u = u3a_malloc((c3_z)(lis_w + far_w) * sizeof(_fax_part));
      u3i_bond_init(&fab_u.bon_u);

      _fax_join(&fab_u, a_p, b_p);

      las_g = fab_u.par_u[fab_u.num_w - 1].a_g;
      sep_w = _fax_flush(&fab_u, 0);
      pro   = u3i_bond_mint(&fab_u.bon_u);
      u3a_free(fab_u.par_u);

      return u3nt(pro, las_g,
                  u3i_chub((fab_u.byt_d << (3 - las_g)) + sep_w));
    }
  }

  c3_g     out_g;
  c3_w     sep_w = _met_pair(NULL, 0, a_p, b_p, &out_g);
  u3i_slab sab_u;

  u3i_slab_init(&sab_u, out_g, sep_w);

  _fax_pair(&sab_u, NULL, 0, a_p, b_p, &out_g);

  return u3nt(u3i_slab_mint(&sab_u), out_g, u3i_word(sep_w));
}

u3_noun
u3wg_plot_fax(u3_noun cor)
{
  u3_noun a_p, b_p;
  {
    u3_noun sam = u3h(u3t(cor));
    a_p = u3h(sam);
    b_p = u3t(sam);
  }
  return u3qg_plot_fax(a_p, b_p);
}
