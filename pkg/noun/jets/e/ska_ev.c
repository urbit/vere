/// @file
///
/// +eval:ev of the SKA lib (nock-compilation.hoon): Nock with fuel over a
/// partially known subject, for the analysis to fold the calls it can run.
///
/// An exact port: the same product, the same cape of what it read (rid),
/// the same %fast registrations (fas) and the same steps, so the analysis
/// takes the same decisions with the jet as without it.  The hoon is the
/// spec; a change there goes here too.
///
/// Values (ev-val) are nouns as in the hoon: [%k n] known, [%r a] axis a
/// of the subject, [%c h t] a cell of values.  The state the hoon threads
/// (ev-st) is linear, so it lives in _ev_t; a failure ends the run with the
/// fuel left, except where +jet finds no jet (%|), which leaves the state
/// as it was but for the fuel.  Recursion past EV_DEEP punts to the hoon.

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"
#include <stdlib.h>

#define EV_K  'k'
#define EV_R  'r'
#define EV_C  'c'

//  fuel a native jet call takes (+ev-jet-cost)
//
#define EV_JET_COST  8

//  C recursion of +go and +real, past which the hoon runs it
//
#define EV_DEEP  20000

//  cells of values, as a tree, of what a run gives without reading it
//  (+ev-wide)
//
#define EV_WIDE  16777216ULL

//  +real's .cod: c3y read as code, c3n as data, EV_TEST as a test (+flag)
//
#define EV_TEST  2

typedef struct {
  u3_noun       suk;    //  sock of the subject
  u3_noun       rot;    //  root.reg
  u3_noun       kor;    //  core.reg
  u3_noun       bat;    //  batt.reg
  u3_noun       hot;    //  (set ring) vere has jets for
  c3_o          sta_o;  //  the subject is static: all of it may be read
  u3_noun       src;    //  provenance of the subject in the caller
  u3_noun       kok;    //  cape of the subject: what is made of constants
                        //  of the callers' code (+kon-of)
  u3p(u3h_root) mem_p;  //  [s f] -> product of the ~+ formulas the run ran
  u3_noun       tra;    //  what the run asked of the subject: a list of
                        //  [[tag axis] answer] (_ev_note())
  u3p(u3h_root) trh_p;  //  [tag axis] noted
  c3_d          fel_d;  //  fuel left
  u3_noun       rid;    //  cape read
  u3_noun       cal;    //  (set @) cores whose arms the run called
  u3_noun       fas;    //  (list [clue=sock core=sock])
  u3_noun       faz;    //  (set ^) batteries registered
  u3_noun       shy;    //  (list @) parts of the subject taken for cells on
                        //  the sock's word, latest first (.shy of ev-st)
  c3_w          dep_w;  //  recursion depth
  c3_o          pun_o;  //  too deep: punt
#ifdef U3NC_STAT
  c3_y          why_y;  //  the last failure, an EV_WHY_*
  c3_w          wha_w;  //  its axis, if direct
  u3_noun       wha;    //  its axis
  u3_noun       now;    //  the formula +go runs (not counted)
  u3_noun       wen;    //  the formula at the last failure (not counted)
#endif
  u3p(u3h_root) cha_p;  //  +chain-cape by axis
  u3p(u3h_root) cod_p;  //  +code by axis, for the current cal
  u3p(u3h_root) cow_p;  //  by axis, of those +code walked to: the capes
                        //  of the templates at its prefixes, each at the
                        //  axis (_ev_code_in())
} _ev_t;

c3_d u3we_ev_stat_d[4];   //  calls, memo hits, punts, steps
c3_d u3we_ev_call_d[2];   //  native calls: by the jet's driver, by nock
#ifdef U3NC_STAT
static c3_t _ev_vrb_t;    //  a run says why it fails
#endif
static c3_d _ev_memo_d;   //  ~+ hits in runs

//  why tries fail (stat builds): of each, the tries and their steps
//
#define EV_WHY_FORM  0      //  a formula Nock doesn't run
#define EV_WHY_FUEL  1      //  out of fuel
#define EV_WHY_SLOT  2      //  an axis the subject may not have
#define EV_WHY_DATA  3      //  a read of a part of the subject not code
#define EV_WHY_HIDE  4      //  a read of a part the sock doesn't know whole
#define EV_WHY_CRAS  5      //  a crash: an increment of a cell, a bad test
#define EV_WHY_JET   6      //  a sample a jet's arm doesn't take, or large
#define EV_WHY_HINT  7      //  a hint vere acts on
#define EV_WHY_WIDE  8      //  a value too wide to give as it is

#ifdef U3NC_STAT
c3_d u3we_ev_why_d[9][2];
#  define EV_WHY(ev, w, a)                                    \
     do { (ev)->why_y = (w);                                  \
          (ev)->wha_w = ( c3y == u3a_is_cat(a) ) ? (a) : ~(c3_w)0;  \
          u3z((ev)->wha);                                      \
          (ev)->wha = u3k(a);                                  \
          if ( (EV_WHY_FORM != (w)) && (EV_WHY_FUEL != (w)) ) {  \
            if ( u3_none != (ev)->wen ) u3z((ev)->wen);        \
            (ev)->wen = ( u3_none == (ev)->now ) ? u3_none : u3k((ev)->now); \
          }                                                    \
     } while (0)
#else
#  define EV_WHY(ev, w, a)  do {} while (0)
#endif

/* axes
*/
static inline c3_y
_ev_cap(u3_atom a)
{
  return ( c3y == u3a_is_cat(a) ) ? u3x_cap(a) : (c3_y)u3qc_cap(a);
}

static inline u3_atom
_ev_mas(u3_atom a)
{
  return ( c3y == u3a_is_cat(a) ) ? u3x_mas(a) : u3qc_mas(a);
}

/* _ev_dep(): the depth of the axis a, which is not 0: its bits under the
**            top one.
*/
static inline c3_w
_ev_dep(u3_atom a)
{
  return ( ( c3y == u3a_is_cat(a) ) ? c3_bits_word(a) : u3r_met(0, a) ) - 1;
}

/* _ev_bit(): bit i_w of the axis a: 1 for the tail.
*/
static inline c3_t
_ev_bit(u3_atom a, c3_w i_w)
{
  return ( c3y == u3a_is_cat(a) ) ? ((a >> i_w) & 1) : u3r_bit(i_w, a);
}

/* capes
*/

/* _ev_all(): +all:ca
*/
static c3_o
_ev_all(u3_noun c)
{
  while ( c3y == u3du(c) ) {
    if ( c3n == _ev_all(u3h(c)) ) {
      return c3n;
    }
    c = u3t(c);
  }
  return c;
}

/* _ev_lot(): +lot:ca, RETAIN, the cape produced is in c.
*/
static u3_noun
_ev_lot(u3_noun c, u3_atom axe)
{
  c3_w i_w;

  if ( 0 == axe ) {
    return u3m_bail(c3__exit);
  }
  i_w = u3r_met(0, axe) - 1;
  while ( i_w ) {
    if ( c3y == u3ud(c) ) {
      return c;
    }
    c = u3r_bit(i_w - 1, axe) ? u3t(c) : u3h(c);
    i_w--;
  }
  return c;
}

/* _ev_con(): +con:ca, TRANSFER.
*/
static u3_noun
_ev_con(u3_noun h, u3_noun t)
{
  if ( (c3n == h) && (c3n == t) ) {
    return c3n;
  }
  return u3nc(h, t);
}

/* _ev_uni(): +uni:ca, RETAIN.
*/
static u3_noun
_ev_uni(u3_noun a, u3_noun b)
{
  if ( c3y == u3r_sing(a, b) ) {
    return u3k(a);
  }
  if ( c3y == u3ud(a) ) {
    return ( c3y == a ) ? c3y : u3k(b);
  }
  if ( c3y == u3ud(b) ) {
    return ( c3y == b ) ? c3y : u3k(a);
  }
  return _ev_con(_ev_uni(u3h(a), u3h(b)), _ev_uni(u3t(a), u3t(b)));
}

/* _ev_pat(): (pat:ca & a)
*/
static u3_noun
_ev_pat(u3_atom a)
{
  u3_noun c = c3y;
  c3_w    i_w, len_w;

  if ( 0 == a ) {
    return u3m_bail(c3__exit);
  }
  len_w = u3r_met(0, a) - 1;
  for ( i_w = 0; i_w < len_w; i_w++ ) {
    c = u3r_bit(i_w, a) ? u3nc(c3n, c) : u3nc(c, c3n);
  }
  return c;
}

/* socks
*/

/* _ev_pull(): +pull:so, RETAIN.
*/
static u3_noun
_ev_pull(u3_noun s, u3_atom axe)
{
  u3_noun cap, dat;
  c3_w    i_w;

  if ( 0 == axe ) {
    return u3m_bail(c3__exit);
  }
  if ( c3y == u3ud(s) ) {
    return s;
  }
  if ( 1 == axe ) {
    return u3k(s);
  }
  cap = u3h(s);
  dat = u3t(s);
  i_w = u3r_met(0, axe) - 1;
  while ( i_w ) {
    c3_b bit_b;

    if ( (c3n == cap) || (c3y == u3ud(dat)) ) {
      return u3nc(c3n, 0);
    }
    bit_b = u3r_bit(i_w - 1, axe);
    if ( c3y == u3du(cap) ) {
      cap = bit_b ? u3t(cap) : u3h(cap);
    }
    dat = bit_b ? u3t(dat) : u3h(dat);
    i_w--;
  }
  return u3nc(u3k(cap), u3k(dat));
}

/* _ev_knit(): +knit:so, RETAIN: a cell, [| |] if no more is known of it.
*/
static u3_noun
_ev_knit(u3_noun one, u3_noun two)
{
  u3_noun l, r;

  if ( (c3y == u3ud(one)) || (c3y == u3ud(two)) ) {
    return c3__void;
  }
  l = u3h(one);
  r = u3h(two);
  return u3nc(u3nc(u3k(l), u3k(r)), u3nc(u3k(u3t(one)), u3k(u3t(two))));
}

/* _ev_huge_in(): +huge:so on [c1 d1] and [c2 d2], neither void.
*/
static c3_o
_ev_huge_in(u3_noun c1, u3_noun d1, u3_noun c2, u3_noun d2)
{
  while ( 1 ) {
    u3_noun lc1, rc1, lc2, rc2;

    if ( (c3y == u3r_sing(c1, c2)) && (c3y == u3r_sing(d1, d2)) ) {
      return c3y;
    }
    if ( c3y == u3ud(d1) ) {
      if ( c3n == u3ud(c1) ) {
        return u3m_bail(c3__exit);
      }
      if ( c3n == c1 ) {
        return c3y;
      }
      return __( (c3y == c2) && (c3y == u3r_sing(d1, d2)) );
    }
    if ( c3y == u3ud(d2) ) {
      if ( (c3n == u3ud(c2)) || (c3n == c1) ) {
        return u3m_bail(c3__exit);
      }
      return c3n;
    }
    if ( c3y == u3du(c1) ) { lc1 = u3h(c1); rc1 = u3t(c1); }
    else                   { lc1 = rc1 = c1; }
    if ( c3y == u3du(c2) ) { lc2 = u3h(c2); rc2 = u3t(c2); }
    else                   { lc2 = rc2 = c2; }

    if ( c3n == _ev_huge_in(lc1, u3h(d1), lc2, u3h(d2)) ) {
      return c3n;
    }
    c1 = rc1; d1 = u3t(d1);
    c2 = rc2; d2 = u3t(d2);
  }
}

/* _ev_huge(): +huge:so, RETAIN.
*/
static c3_o
_ev_huge(u3_noun one, u3_noun two)
{
  if ( c3y == u3r_sing(one, two) ) {
    return c3y;
  }
  if ( c3y == u3ud(two) ) {
    return c3y;
  }
  if ( c3y == u3ud(one) ) {
    return c3n;
  }
  return _ev_huge_in(u3h(one), u3t(one), u3h(two), u3t(two));
}

/* _ev_bat_of(): +ev-bat, RETAIN; the battery, or none.
*/
static u3_weak
_ev_bat_of(u3_noun cor)
{
  u3_noun b = _ev_pull(cor, 2);
  u3_noun pro;

  if ( c3y == u3ud(b) ) {
    return u3_none;
  }
  if ( (c3n == _ev_all(u3h(b))) || (c3y == u3ud(u3t(b))) ) {
    u3z(b);
    return u3_none;
  }
  pro = u3k(u3t(b));
  u3z(b);
  return pro;
}

/* registrations
*/

/* _ev_ju_tap(): ~(tap in (~(get ju jug) key)), RETAIN.
*/
static u3_noun
_ev_ju_tap(u3_noun jug, u3_noun key)
{
  u3_noun got = u3qdb_get(jug, key);
  u3_noun pro;

  if ( u3_nul == got ) {
    return u3_nul;
  }
  pro = u3qdi_tap(u3t(got));
  u3z(got);
  return pro;
}

/* _ev_chain_in(): +chain-cape, RETAIN; the cape, or none.
*/
static u3_weak
_ev_chain_in(_ev_t* ev, u3_noun bus)
{
  u3_noun bat, bad, paz, i;

  if ( (c3y == u3ud(bus)) || (c3y == u3ud(u3t(bus))) ) {
    return u3_none;
  }
  bat = _ev_pull(bus, 2);
  if ( c3y == u3ud(bat) ) {
    return u3_none;
  }
  if ( c3n == _ev_all(u3h(bat)) ) {
    u3z(bat);
    return u3_none;
  }
  bad = u3t(bat);
  if ( c3y == u3ud(bad) ) {
    u3z(bat);
    return u3_none;
  }
  if (  (c3y == u3qdb_has(ev->rot, u3t(bus)))
     && (c3y == _ev_all(u3h(bus))) )
  {
    u3z(bat);
    return c3y;
  }
  paz = _ev_ju_tap(ev->bat, bad);
  u3z(bat);

  for ( i = paz; u3_nul != i; i = u3t(i) ) {
    u3_noun tez = _ev_ju_tap(ev->kor, u3h(i));
    u3_noun j;

    for ( j = tez; u3_nul != j; j = u3t(j) ) {
      u3_noun tem = u3h(j);

      if ( c3y == u3ud(tem) ) {
        continue;
      }
      if ( c3y == _ev_huge(tem, bus) ) {
        u3_noun pro = u3k(u3h(tem));
        u3z(tez);
        u3z(paz);
        return pro;
      }
    }
    u3z(tez);
  }
  u3z(paz);
  return u3_none;
}

/* _ev_chain(): +chain-cape of the subject at axis n, RETAIN, cached.
*/
static u3_weak
_ev_chain_raw(_ev_t* ev, u3_atom n)
{
  u3_weak hit = u3h_get(ev->cha_p, n);
  u3_weak pro;

  if ( u3_none != hit ) {
    if ( u3_nul == hit ) {
      return u3_none;
    }
    pro = u3k(u3t(hit));
    u3z(hit);
    return pro;
  }
  {
    u3_noun bus = _ev_pull(ev->suk, n);
    pro = _ev_chain_in(ev, bus);
    u3z(bus);
  }
  u3h_put(ev->cha_p, n, ( u3_none == pro ) ? u3_nul : u3nc(u3_nul, u3k(pro)));
  return pro;
}

/* _ev_note(): the run asked [tag axis] of the subject and got ans: once
**             each.  A try of the same formula on another subject that
**             answers every question the same way runs the same way
**             (_ev_replay()).  TRANSFER ans.
*/
static void
_ev_note(_ev_t* ev, c3_y tag_y, u3_atom a, u3_noun ans)
{
  u3_noun key = u3nc(tag_y, u3k(a));

  if ( u3_none != u3h_git(ev->trh_p, key) ) {
    u3z(key);
    u3z(ans);
    return;
  }
  u3h_put(ev->trh_p, key, c3y);
  ev->tra = u3nc(u3nc(key, ans), ev->tra);
}

static u3_weak
_ev_chain(_ev_t* ev, u3_atom n)
{
  u3_weak pro = _ev_chain_raw(ev, n);

  _ev_note(ev, 'c', n, ( u3_none == pro ) ? u3_nul : u3nc(u3_nul, u3k(pro)));
  return pro;
}

/* _ev_pre(): the axis a less its lowest low_w bits: a prefix of it.
*/
static inline u3_atom
_ev_pre(u3_atom a, c3_w low_w)
{
  if ( 0 == low_w ) {
    return u3k(a);
  }
  return ( c3y == u3a_is_cat(a) ) ? (a >> low_w) : u3qc_rsh(0, low_w, a);
}

/* _ev_lot_low(): +lot:ca of c by the lowest low_w bits of the axis a,
**                RETAIN, the cape produced is in c.
*/
static u3_noun
_ev_lot_low(u3_noun c, u3_atom a, c3_w low_w)
{
  while ( low_w && (c3y == u3du(c)) ) {
    low_w--;
    c = _ev_bit(a, low_w) ? u3t(c) : u3h(c);
  }
  return c;
}

/* _ev_cal_bat(): the axis a, dep_w deep, is in the battery of a core the
**                run called that is less than lim_w deep.
*/
static c3_t
_ev_cal_bat(_ev_t* ev, u3_atom a, c3_w dep_w, c3_w lim_w)
{
  u3_noun tap, i;
  c3_t    hit_t = 0;

  if ( (0 == lim_w) || (u3_nul == ev->cal) ) {
    return 0;
  }
  tap = u3qdi_tap(ev->cal);

  for ( i = tap; (u3_nul != i) && !hit_t; i = u3t(i) ) {
    u3_atom m     = u3h(i);
    c3_w    mep_w = _ev_dep(m);

    if ( (mep_w < lim_w) && !_ev_bit(a, dep_w - mep_w - 1) ) {
      u3_atom pre = _ev_pre(a, dep_w - mep_w);

      hit_t = ( c3y == u3r_sing(pre, m) );
      u3z(pre);
    }
  }
  u3z(tap);
  return hit_t;
}

static c3_o
_ev_code(_ev_t* ev, u3_atom a);

/* _ev_code_in(): +code, RETAIN.
**
**   +code walks the prefixes of a from the root and stops at the first
**   whose template knows the rest of a whole, or which is a core the run
**   called with the rest of a in its battery.  The walk to a prefix does
**   not depend on what is under it but for those two tests, so what it
**   leaves is kept by prefix in cow_p: the capes of the templates met,
**   each taken at the prefix, less those that know nothing there.  A walk
**   starts at the deepest prefix of a that has one, and asks +chain-cape
**   only of the prefixes under it, which are those the whole walk would
**   have asked for the first time.
*/
static c3_o
_ev_code_in(_ev_t* ev, u3_atom a)
{
  c3_w    dep_w = _ev_dep(a);
  c3_w    d_w   = dep_w;      //  the depth of n
  u3_atom n     = u3k(a);     //  a prefix of a
  u3_weak lis;                //  its capes
  u3_noun chk;                //  those not yet tried on a, in lis
  c3_o    pro;

  while ( u3_none == (lis = u3h_get(ev->cow_p, n)) ) {
    if ( 0 == d_w ) {
      u3_weak t = _ev_chain(ev, 1);

      lis = ( (u3_none == t) || (c3n == t) ) ? u3_nul : u3nc(t, u3_nul);
      u3h_put(ev->cow_p, 1, u3k(lis));
      break;
    }
    u3z(n);
    d_w--;
    n = _ev_pre(a, dep_w - d_w);
  }

  if ( _ev_cal_bat(ev, a, dep_w, d_w) ) {
    u3z(n);
    u3z(lis);
    return c3y;
  }
  chk = lis;

  while ( 1 ) {
    c3_w low_w = dep_w - d_w;
    c3_t bit_t;

    for ( ; u3_nul != chk; chk = u3t(chk) ) {
      if ( c3y == _ev_all(_ev_lot_low(u3h(chk), a, low_w)) ) {
        break;
      }
    }
    if ( u3_nul != chk ) {
      pro = c3y;
      break;
    }
    if ( 0 == low_w ) {
      if ( c3y == u3qdi_has(ev->cal, n) ) {
        u3_atom pay = u3qc_peg(n, 3);

        pro = _ev_code(ev, pay);
        u3z(pay);
      }
      else {
        pro = c3n;
      }
      break;
    }
    bit_t = _ev_bit(a, low_w - 1);

    if ( !bit_t && (c3y == u3qdi_has(ev->cal, n)) ) {
      pro = c3y;
      break;
    }
    //  the next prefix: only its own template is new to a
    //
    {
      u3_noun nex = u3_nul, i;
      u3_weak t;

      for ( i = lis; u3_nul != i; i = u3t(i) ) {
        u3_noun c = u3h(i);
        u3_noun s = ( c3y == u3ud(c) ) ? c : bit_t ? u3t(c) : u3h(c);

        if ( c3n != s ) {
          nex = u3nc(u3k(s), nex);
        }
      }
      u3z(n);
      d_w++;
      n = _ev_pre(a, dep_w - d_w);
      t = _ev_chain(ev, n);

      if ( (u3_none != t) && (c3n != t) ) {
        nex = u3nc(t, nex);
        chk = nex;
      }
      else {
        chk = u3_nul;
      }
      u3z(lis);
      lis = nex;
      u3h_put(ev->cow_p, n, u3k(lis));
    }
  }
  u3z(n);
  u3z(lis);
  return pro;
}

/* _ev_code(): +code for the current cal, cached.
*/
static c3_o
_ev_code(_ev_t* ev, u3_atom a)
{
  u3_weak hit = u3h_get(ev->cod_p, a);
  c3_o    pro;

  if ( u3_none != hit ) {
    return hit;
  }
  pro = _ev_code_in(ev, a);
  u3h_put(ev->cod_p, a, pro);
  return pro;
}

/* _ev_cal(): the run called an arm of the core at axis a.
*/
static void
_ev_cal(_ev_t* ev, u3_atom a)
{
  if ( c3n == u3qdi_has(ev->cal, a) ) {
    u3_noun cal = u3qdi_put(ev->cal, a);
    u3z(ev->cal);
    ev->cal = cal;
    u3h_free(ev->cod_p);
    ev->cod_p = u3h_new();
  }
}

/* values
*/

/* _ev_src(): +slot:pi of the subject's provenance at axis a: 0 if there
**            is none (the part is made of the caller's constants), 1 if
**            it is a part of the caller's subject, 2 if the caller consed
**            it.
*/
static c3_y
_ev_src(_ev_t* ev, u3_atom a)
{
  u3_noun pin = ev->src;
  c3_w    dep_w = _ev_dep(a);

  while ( dep_w-- ) {
    if ( u3_nul == pin ) {
      return 0;
    }
    if ( c3y == u3ud(pin) ) {
      return 1;
    }
    pin = _ev_bit(a, dep_w) ? u3t(pin) : u3h(pin);
  }
  return ( u3_nul == pin ) ? 0 : ( c3y == u3ud(pin) ) ? 1 : 2;
}

/* _ev_kon(): for +flag: the subject at axis a is made of constants of the
**            callers' code.
*/
static c3_o
_ev_kon(_ev_t* ev, u3_atom a)
{
  u3_noun c = ev->kok;
  c3_w    dep_w = _ev_dep(a);

  while ( dep_w-- ) {
    if ( c3y == u3ud(c) ) {
      return c;
    }
    c = _ev_bit(a, dep_w) ? u3t(c) : u3h(c);
  }
  return _ev_all(c);
}

/* _ev_built_in(): the loop of +built: a known part with no provenance
**                 under the cape c and the provenance p.  RETAIN.
*/
static c3_t
_ev_built_in(u3_noun c, u3_noun p)
{
  if ( c3n == c ) {
    return 0;
  }
  if ( u3_nul == p ) {
    return 1;
  }
  if ( c3y == u3ud(p) ) {
    return 0;
  }
  return _ev_built_in(( c3y == u3ud(c) ) ? c : u3h(c), u3h(p))
      || _ev_built_in(( c3y == u3ud(c) ) ? c : u3t(c), u3t(p));
}

/* _ev_built(): +built: the subject at axis a is a cell the caller consed
**              over a constant of its code.
*/
static c3_t
_ev_built(_ev_t* ev, u3_atom a)
{
  u3_noun pin = ev->src;
  u3_noun cap, dat;
  c3_w    dep_w = _ev_dep(a);
  c3_t    pro_t;

  if ( c3n == u3du(ev->suk) ) {
    return 0;
  }
  cap = u3h(ev->suk);
  dat = u3t(ev->suk);

  while ( dep_w-- ) {
    c3_t tal_t = _ev_bit(a, dep_w);

    if ( (u3_nul == pin) || (c3y == u3ud(pin)) ) {
      return 0;
    }
    //  +pull:so knows nothing under an atom
    //
    if ( c3y == u3ud(dat) ) {
      return 0;
    }
    pin = tal_t ? u3t(pin) : u3h(pin);
    dat = tal_t ? u3t(dat) : u3h(dat);
    if ( c3n == u3ud(cap) ) {
      cap = tal_t ? u3t(cap) : u3h(cap);
    }
  }
  if ( c3n == u3du(pin) ) {
    return 0;
  }
  pro_t = _ev_built_in(( c3y == u3ud(cap) ) ? cap : u3h(cap), u3h(pin))
       || _ev_built_in(( c3y == u3ud(cap) ) ? cap : u3t(cap), u3t(pin));
  return pro_t;
}

/* _ev_cons(): +cons, TRANSFER.
*/
static u3_noun
_ev_cons(u3_noun h, u3_noun t)
{
  if ( (EV_K == u3h(h)) && (EV_K == u3h(t)) ) {
    u3_noun pro = u3nc(EV_K, u3nc(u3k(u3t(h)), u3k(u3t(t))));
    u3z(h);
    u3z(t);
    return pro;
  }
  return u3nt(EV_C, h, t);
}

/* _ev_has(): +has, the sock knows the subject has axis c.
*/
static c3_o
_ev_has_raw(_ev_t* ev, u3_atom c)
{
  u3_noun s = ev->suk;
  u3_noun cap, dat;
  c3_w    i_w;

  if ( 1 == c ) {
    return c3y;
  }
  if ( c3y == u3ud(s) ) {
    return c3n;
  }
  cap = u3h(s);
  dat = u3t(s);
  i_w = u3r_met(0, c) - 1;
  while ( i_w ) {
    c3_b bit_b;

    if ( c3y == u3ud(cap) ) {
      if ( c3n == cap ) {
        return c3n;
      }
      while ( i_w ) {
        if ( c3y == u3ud(dat) ) {
          return c3n;
        }
        dat = u3r_bit(i_w - 1, c) ? u3t(dat) : u3h(dat);
        i_w--;
      }
      return c3y;
    }
    if ( c3y == u3ud(dat) ) {
      return c3n;
    }
    bit_b = u3r_bit(i_w - 1, c);
    cap = bit_b ? u3t(cap) : u3h(cap);
    dat = bit_b ? u3t(dat) : u3h(dat);
    i_w--;
  }
  return c3y;
}

static c3_o
_ev_has(_ev_t* ev, u3_atom c)
{
  c3_o has_o = _ev_has_raw(ev, c);

  _ev_note(ev, 'h', c, has_o);
  return has_o;
}

/* _ev_slot(): +slot, RETAIN.
*/
static u3_weak
_ev_slot(_ev_t* ev, u3_noun v, u3_atom b)
{
  u3_noun axe;
  u3_weak pro;

  if ( 0 == b ) {
    return u3_none;
  }
  axe = u3k(b);
  while ( 1 ) {
    if ( 1 == axe ) {
      pro = u3k(v);
      break;
    }
    if ( EV_K == u3h(v) ) {
      u3_weak n = u3r_at(axe, u3t(v));
      if ( u3_none == n ) {
        EV_WHY(ev, EV_WHY_SLOT, b);
        pro = u3_none;
      }
      else {
        pro = u3nc(EV_K, u3k(n));
      }
      break;
    }
    if ( EV_C == u3h(v) ) {
      u3_noun nax;
      v   = ( 2 == _ev_cap(axe) ) ? u3h(u3t(v)) : u3t(u3t(v));
      nax = _ev_mas(axe);
      u3z(axe);
      axe = nax;
      continue;
    }
    {
      u3_noun c = u3qc_peg(u3t(v), axe);
      if ( c3n == _ev_has(ev, c) ) {
        EV_WHY(ev, EV_WHY_SLOT, c);
        u3z(c);
        pro = u3_none;
      }
      else {
        ev->shy = u3nc(u3qc_rsh(0, 1, c), ev->shy);
        pro = u3nc(EV_R, c);
      }
      break;
    }
  }
  u3z(axe);
  return pro;
}

/* _ev_real(): +real, RETAIN; +flag with EV_TEST for cod_o.  None with
**             the fuel left in ev, the rest of the state the caller's to
**             restore where the hoon goes on with the one it had.
*/
static u3_weak
_ev_real(_ev_t* ev, u3_noun v, c3_o cod_o)
{
  switch ( u3h(v) ) {
    default: return u3m_bail(c3__fail);

    case EV_K: return u3k(u3t(v));

    case EV_C: {
      u3_weak h, t = u3_none;

      //  a cell of values is a step
      //
      if ( 0 == ev->fel_d ) {
        EV_WHY(ev, EV_WHY_FUEL, 0);
        return u3_none;
      }
      ev->fel_d--;
      if ( ++ev->dep_w > EV_DEEP ) {
        ev->pun_o = c3y;
        ev->dep_w--;
        return u3_none;
      }
      if ( EV_TEST == cod_o ) {
        cod_o = c3n;
      }
      h = _ev_real(ev, u3h(u3t(v)), cod_o);
      if ( u3_none != h ) {
        t = _ev_real(ev, u3t(u3t(v)), cod_o);
      }
      ev->dep_w--;
      if ( u3_none == t ) {
        if ( u3_none != h ) {
          u3z(h);
        }
        return u3_none;
      }
      return u3nc(h, t);
    }

    case EV_R: {
      u3_noun a = u3t(v);
      u3_noun s, pro, pat, rid;
      c3_t    tes_t = 0;

      if ( (c3n == ev->sta_o) && (c3y != cod_o) && (c3n == _ev_code(ev, a)) ) {
        c3_y src_y = _ev_src(ev, a);

        _ev_note(ev, 's', a, src_y);
        if ( 0 != src_y ) {
          //  +flag: a flag made of constants of the callers' code
          //
          c3_o kon_o = c3n;

          if ( EV_TEST == cod_o ) {
            kon_o = _ev_kon(ev, a);
            _ev_note(ev, 'k', a, kon_o);
          }
          if ( c3n == kon_o ) {
            EV_WHY(ev, EV_WHY_DATA, a);
            return u3_none;
          }
          tes_t = 1;
        }
      }
      s = _ev_pull(ev->suk, a);
      if ( (c3y == u3ud(s)) || (c3n == _ev_all(u3h(s))) ) {
        EV_WHY(ev, EV_WHY_HIDE, a);
        _ev_note(ev, 'p', a, u3_nul);
        u3z(s);
        return u3_none;
      }
      pro = u3k(u3t(s));
      _ev_note(ev, 'p', a, u3nc(u3_nul, u3k(pro)));
      u3z(s);
      if ( tes_t && (0 != pro) && (1 != pro) ) {
        EV_WHY(ev, EV_WHY_DATA, a);
        u3z(pro);
        return u3_none;
      }
      pat = _ev_pat(a);
      rid = _ev_uni(ev->rid, pat);
      u3z(pat);
      u3z(ev->rid);
      ev->rid = rid;
      return pro;
    }
  }
}

/* _ev_last(): +last: the axis of the last atom that the sock [c d] at
**             axis a knows, the tail first; none if it knows none, or to
**             punt (ev->pun_o).  RETAIN c and d, TRANSFER a.
*/
static u3_weak
_ev_last(_ev_t* ev, u3_noun c, u3_noun d, u3_atom a)
{
  while ( 1 ) {
    if ( c3n == c ) {
      u3z(a);
      return u3_none;
    }
    if ( c3y == u3ud(d) ) {
      if ( c3y == c ) {
        return a;
      }
      u3z(a);
      return u3_none;
    }
    if ( c3y == c ) {
      u3_noun b = u3qc_peg(a, 3);
      u3z(a);
      a = b;
      d = u3t(d);
      continue;
    }
    {
      u3_weak t;

      if ( ++ev->dep_w > EV_DEEP ) {
        ev->pun_o = c3y;
        ev->dep_w--;
        u3z(a);
        return u3_none;
      }
      t = _ev_last(ev, u3t(c), u3t(d), u3qc_peg(a, 3));
      ev->dep_w--;
      if ( (u3_none != t) || (c3y == ev->pun_o) ) {
        u3z(a);
        return t;
      }
      {
        u3_noun b = u3qc_peg(a, 2);
        u3z(a);
        a = b;
      }
      c = u3h(c);
      d = u3h(d);
    }
  }
}

/* _ev_leaf_raw(): +last of what the sock knows of the subject at axis p.
*/
static u3_weak
_ev_leaf_raw(_ev_t* ev, u3_atom p)
{
  u3_noun s = _ev_pull(ev->suk, p);
  u3_weak a;

  if ( c3y == u3ud(s) ) {
    return u3_none;
  }
  a = _ev_last(ev, u3h(s), u3t(s), u3k(p));
  u3z(s);
  return a;
}

/* _ev_firm(): +firm: what the run read with what makes cells of the
**             parts of the subject it took for cells (ev->shy); none if
**             one has nothing that may be pinned, or to punt.
*/
static u3_weak
_ev_firm(_ev_t* ev)
{
  u3p(u3h_root) see_p = u3h_new();
  u3_noun       pin   = u3k(ev->rid);
  c3_t          bad_t = 0;
  u3_noun       l;

  for ( l = ev->shy; (u3_nul != l) && !bad_t; l = u3t(l) ) {
    u3_noun p = u3h(l);

    if ( u3_none != u3h_git(see_p, p) ) {
      continue;
    }
    u3h_put(see_p, p, c3y);

    if ( c3n != _ev_lot(ev->rid, p) ) {
      continue;
    }
    {
      c3_y src_y = _ev_src(ev, p);
      c3_t bil_t;

      _ev_note(ev, 's', p, src_y);
      if ( 0 == src_y ) {
        continue;
      }
      bil_t = _ev_built(ev, p);
      _ev_note(ev, 'b', p, bil_t ? c3y : c3n);
      if ( bil_t ) {
        continue;
      }
    }
    {
      u3_weak a = _ev_leaf_raw(ev, p);

      if ( c3y == ev->pun_o ) {
        bad_t = 1;
        break;
      }
      _ev_note(ev, 'l', p, ( u3_none == a ) ? u3_nul : u3nc(u3_nul, u3k(a)));
      if ( u3_none == a ) {
        EV_WHY(ev, EV_WHY_SLOT, p);
        bad_t = 1;
      }
      else {
        if ( c3n == _ev_code(ev, a) ) {
          EV_WHY(ev, EV_WHY_SLOT, p);
          bad_t = 1;
        }
        else {
          u3_noun pat = _ev_pat(a);
          u3_noun new = _ev_uni(pin, pat);

          u3z(pat);
          u3z(pin);
          pin = new;
        }
        u3z(a);
      }
    }
  }
  u3h_free(see_p);
  if ( bad_t ) {
    u3z(pin);
    return u3_none;
  }
  return pin;
}

/* _ev_cell(): +cell, RETAIN; c3y, c3n or none.
*/
static u3_weak
_ev_cell(_ev_t* ev, u3_noun v)
{
  switch ( u3h(v) ) {
    default:   return u3m_bail(c3__fail);
    case EV_K: return u3du(u3t(v));
    case EV_C: return c3y;
    case EV_R: {
      u3_weak z;
      c3_o    pro;

      {
        c3_t bil_t = _ev_built(ev, u3t(v));

        _ev_note(ev, 'b', u3t(v), bil_t ? c3y : c3n);
        if ( bil_t ) {
          return c3y;
        }
      }
      z = _ev_real(ev, v, c3n);
      if ( u3_none == z ) {
        return u3_none;
      }
      pro = u3du(z);
      u3z(z);
      return pro;
    }
  }
}

/* _ev_shape(): +shape, RETAIN: c3y a cell, c3n an atom, or none.
*/
static u3_weak
_ev_shape(_ev_t* ev, u3_noun v)
{
  switch ( u3h(v) ) {
    default:   return u3m_bail(c3__fail);
    case EV_K: return u3du(u3t(v));
    case EV_C: return c3y;
    case EV_R: {
      c3_t bil_t = _ev_built(ev, u3t(v));

      _ev_note(ev, 'b', u3t(v), bil_t ? c3y : c3n);
      return bil_t ? c3y : u3_none;
    }
  }
}

/* _ev_edit_in(): +edit's loop, RETAIN.
*/
static u3_weak
_ev_edit_in(_ev_t* ev, u3_noun v, u3_atom b, u3_noun new)
{
  u3_weak l, r, e;
  u3_noun m;

  if ( 1 == b ) {
    return u3k(new);
  }
  if ( u3_none == (l = _ev_slot(ev, v, 2)) ) {
    return u3_none;
  }
  if ( u3_none == (r = _ev_slot(ev, v, 3)) ) {
    u3z(l);
    return u3_none;
  }
  m = _ev_mas(b);
  if ( 2 == _ev_cap(b) ) {
    e = _ev_edit_in(ev, l, m, new);
    u3z(m);
    u3z(l);
    if ( u3_none == e ) {
      u3z(r);
      return u3_none;
    }
    return _ev_cons(e, r);
  }
  else {
    e = _ev_edit_in(ev, r, m, new);
    u3z(m);
    u3z(r);
    if ( u3_none == e ) {
      u3z(l);
      return u3_none;
    }
    return _ev_cons(l, e);
  }
}

/* _ev_sock_in(): +sock-of, RETAIN; had_p: of the cells of values done.
*/
static u3_noun
_ev_sock_in(_ev_t* ev, u3p(u3h_root) had_p, u3_noun v)
{
  switch ( u3h(v) ) {
    default:   return u3m_bail(c3__fail);
    case EV_K: return u3nc(c3y, u3k(u3t(v)));
    case EV_R: return _ev_pull(ev->suk, u3t(v));
    case EV_C: {
      u3_weak pro = u3h_get(had_p, v);

      if ( u3_none == pro ) {
        u3_noun h = _ev_sock_in(ev, had_p, u3h(u3t(v)));
        u3_noun t = _ev_sock_in(ev, had_p, u3t(u3t(v)));

        pro = _ev_knit(h, t);
        u3z(h);
        u3z(t);
        u3h_put(had_p, v, u3k(pro));
      }
      return pro;
    }
  }
}

/* _ev_sock_of(): +sock-of, RETAIN.  Each cell of values once: a value
**                has parts shared, and is a tree of millions of cells
**                where a few thousand are not the same.
*/
static u3_noun
_ev_sock_of(_ev_t* ev, u3_noun v)
{
  u3p(u3h_root) had_p = u3h_new();
  u3_noun       pro   = _ev_sock_in(ev, had_p, v);

  u3h_free(had_p);
  return pro;
}

/* _ev_spring_in(): +spring-of, RETAIN; had_p as in _ev_sock_in().
*/
static u3_noun
_ev_spring_in(u3p(u3h_root) had_p, u3_noun v)
{
  switch ( u3h(v) ) {
    default:   return u3m_bail(c3__fail);
    case EV_K: return u3_nul;
    case EV_R: return u3k(u3t(v));
    case EV_C: {
      u3_weak pro = u3h_get(had_p, v);

      if ( u3_none == pro ) {
        u3_noun h = _ev_spring_in(had_p, u3h(u3t(v)));
        u3_noun t = _ev_spring_in(had_p, u3t(u3t(v)));

        pro = ( (u3_nul == h) && (u3_nul == t) ) ? u3_nul : u3nc(h, t);
        u3h_put(had_p, v, u3k(pro));
      }
      return pro;
    }
  }
}

/* _ev_spring_of(): +spring-of, RETAIN.
*/
static u3_noun
_ev_spring_of(u3_noun v)
{
  u3p(u3h_root) had_p = u3h_new();
  u3_noun       pro   = _ev_spring_in(had_p, v);

  u3h_free(had_p);
  return pro;
}

/* _ev_spring_memo(): +spring-of, one noun for a value: a result replayed
**                     is finished again (_ev_finish()), and its provenance
**                     is the first argument of the +compose:pi that
**                     follows, a memoized arm whose key is then equal to
**                     the last and not the same noun.  RETAIN.
*/
static u3_noun
_ev_spring_memo(u3_noun v)
{
  u3_weak pro = u3z_find_m(u3z_memo_toss, c3_s4('e','v','s','o'), v);

  if ( u3_none == pro ) {
    pro = _ev_spring_of(v);
    u3z_save_m(u3z_memo_toss, c3_s4('e','v','s','o'), v, pro);
  }
  return pro;
}

/* _ev_tree(): the cells of values in v as a tree, EV_WIDE + 1 for
**             more; RETAIN.  had_p: of the cells counted.
*/
static c3_d
_ev_tree(u3p(u3h_root) had_p, u3_noun v)
{
  u3_weak got;
  c3_d    num_d;

  if ( EV_C != u3h(v) ) {
    return 0;
  }
  if ( u3_none != (got = u3h_git(had_p, v)) ) {
    return u3r_chub(0, got);
  }
  num_d = _ev_tree(had_p, u3h(u3t(v)));
  if ( num_d <= EV_WIDE ) {
    num_d += 1 + _ev_tree(had_p, u3t(u3t(v)));
  }
  if ( num_d > EV_WIDE ) {
    num_d = EV_WIDE + 1;
  }
  u3h_put(had_p, v, u3i_chub(num_d));
  return num_d;
}

/* _ev_wide(): +wide: v is EV_WIDE cells of values at most, as a tree.
**             RETAIN.
*/
static c3_o
_ev_wide(u3_noun v)
{
  u3p(u3h_root) had_p = u3h_new();
  c3_o          pro_o = __( _ev_tree(had_p, v) <= EV_WIDE );

  u3h_free(had_p);
  return pro_o;
}

/* _ev_peek(): v as a noun if all of it is known, noting what that asks
**             of the subject; under no rule about reading: for what the
**             run decides by and does not produce (the battery by which a
**             %fast hint registers once).  RETAIN; none if not known.
*/
static u3_weak
_ev_peek(_ev_t* ev, u3_noun v)
{
  switch ( u3h(v) ) {
    default:   return u3m_bail(c3__fail);
    case EV_K: return u3k(u3t(v));
    case EV_C: {
      u3_weak h = _ev_peek(ev, u3h(u3t(v)));
      u3_weak t;

      if ( u3_none == h ) {
        return u3_none;
      }
      if ( u3_none == (t = _ev_peek(ev, u3t(u3t(v)))) ) {
        u3z(h);
        return u3_none;
      }
      return u3nc(h, t);
    }
    case EV_R: {
      u3_noun s = _ev_pull(ev->suk, u3t(v));
      u3_noun pro;

      if ( (c3y == u3ud(s)) || (c3n == _ev_all(u3h(s))) ) {
        _ev_note(ev, 'p', u3t(v), u3_nul);
        u3z(s);
        return u3_none;
      }
      pro = u3k(u3t(s));
      _ev_note(ev, 'p', u3t(v), u3nc(u3_nul, u3k(pro)));
      u3z(s);
      return pro;
    }
  }
}

/* _ev_replay(): does the subject of ev answer every question of the
**               trace tra as it was answered?  RETAIN.
*/
c3_d u3we_ev_miss_d[128];   //  replays that failed, by the tag that differed

static c3_t _ev_replay_in(_ev_t* ev, u3_noun tra, c3_y* tag_y);

static c3_t
_ev_replay(_ev_t* ev, u3_noun tra)
{
  c3_y tag_y = 0;
  c3_t hit_t = _ev_replay_in(ev, tra, &tag_y);

  if ( !hit_t ) u3we_ev_miss_d[tag_y & 127]++;
  return hit_t;
}

static c3_t
_ev_replay_in(_ev_t* ev, u3_noun tra, c3_y* tag_y)
{
  for ( ; u3_nul != tra; tra = u3t(tra) ) {
    u3_noun key = u3h(u3h(tra)), ans = u3t(u3h(tra));
    u3_atom a   = u3t(key);

    *tag_y = u3h(key);
    switch ( u3h(key) ) {
      default: return 0;

      case 'c': {
        u3_weak pro = _ev_chain_raw(ev, a);
        c3_t    sam_t;

        if ( u3_none == pro ) {
          sam_t = ( u3_nul == ans );
        }
        else {
          sam_t = (u3_nul != ans) && (c3y == u3r_sing(pro, u3t(ans)));
          u3z(pro);
        }
        if ( !sam_t ) return 0;
      } break;

      case 'h': {
        if ( _ev_has_raw(ev, a) != ans ) return 0;
      } break;

      case 's': {
        if ( _ev_src(ev, a) != ans ) return 0;
      } break;

      case 'k': {
        if ( _ev_kon(ev, a) != ans ) return 0;
      } break;

      case 'b': {
        if ( (_ev_built(ev, a) ? c3y : c3n) != ans ) return 0;
      } break;

      case 'l': {
        u3_weak pro;
        c3_t    sam_t;

        ev->dep_w = 0;
        ev->pun_o = c3n;
        pro = _ev_leaf_raw(ev, a);
        if ( c3y == ev->pun_o ) {
          return 0;
        }
        if ( u3_none == pro ) {
          sam_t = ( u3_nul == ans );
        }
        else {
          sam_t = (u3_nul != ans) && (c3y == u3r_sing(pro, u3t(ans)));
          u3z(pro);
        }
        if ( !sam_t ) return 0;
      } break;

      case 'p': {
        u3_noun s = _ev_pull(ev->suk, a);
        c3_t    sam_t;

        if ( (c3y == u3ud(s)) || (c3n == _ev_all(u3h(s))) ) {
          sam_t = ( u3_nul == ans );
        }
        else {
          sam_t = (u3_nul != ans) && (c3y == u3r_sing(u3t(s), u3t(ans)));
        }
        u3z(s);
        if ( !sam_t ) return 0;
      } break;
    }
  }
  return 1;
}

/* jets
*/
//  +ev-pure: a jet, and where the path of its core starts in the layers
//  of the kernel
//
static const c3_m _ev_lay_m[] = {
  c3_s3('q','u','a'), c3_s3('t','r','i'), c3_s3('t','w','o'),
  c3_s3('o','n','e'), c3_s4('k','1','3','5')
};

static const c3_m _ev_pure_m[][2] = {
  { c3_s3('d','e','c'), 3 },
  { c3_s3('a','d','d'), 3 },
  { c3_s3('s','u','b'), 3 },
  { c3_s3('m','u','l'), 3 },
  { c3_s3('d','i','v'), 3 },
  { c3_s3('m','o','d'), 3 },
  { c3_s3('d','v','r'), 3 },
  { c3_s3('g','t','e'), 3 },
  { c3_s3('g','t','h'), 3 },
  { c3_s3('l','t','e'), 3 },
  { c3_s3('l','t','h'), 3 },
  { c3_s3('m','a','x'), 3 },
  { c3_s3('m','i','n'), 3 },
  { c3_s3('b','e','x'), 2 },
  { c3_s3('c','a','n'), 2 },
  { c3_s3('c','a','t'), 2 },
  { c3_s3('c','u','t'), 2 },
  { c3_s3('e','n','d'), 2 },
  { c3_s3('l','s','h'), 2 },
  { c3_s3('m','e','t'), 2 },
  { c3_s3('r','a','p'), 2 },
  { c3_s3('r','e','p'), 2 },
  { c3_s3('r','e','v'), 2 },
  { c3_s3('r','i','p'), 2 },
  { c3_s3('r','s','h'), 2 },
  { c3_s3('s','w','p'), 2 },
  { c3_s3('s','q','t'), 2 },
  { c3_s3('m','i','x'), 2 },
  { c3_s3('c','o','n'), 2 },
  { c3_s3('d','i','s'), 2 },
  { c3_s3('p','o','w'), 2 },
  { c3_s3('x','e','b'), 2 },
  { c3_s3('f','i','l'), 2 },
  { c3_s3('m','u','g'), 2 },
  { c3_s3('m','u','k'), 2 },
  { c3_s3('g','o','r'), 2 },
  { c3_s3('m','o','r'), 2 },
  { c3_s3('d','o','r'), 2 },
  { c3_s3('a','o','r'), 2 },
  { c3_s4('l','e','n','t'), 2 },
  { c3_s4('f','l','o','p'), 2 },
  { c3_s4('w','e','l','d'), 2 },
  { c3_s4('s','l','a','g'), 2 },
  { c3_s4('s','c','a','g'), 2 },
  { c3_s3('j','a','m'), 2 },
  { c3_s3('m','a','t'), 2 },
  { c3_s4('t','r','i','p'), 0 },
  { 0, 0 }
};

static const c3_m _ev_door_m[] = {
  c3_s2('i','n'), c3_s2('b','y'), 0
};

static const c3_m _ev_door_arm_m[] = {
  c3_s3('p','u','t'), c3_s3('g','e','t'), c3_s3('h','a','s'),
  c3_s3('d','e','l'), c3_s3('g','a','s'), c3_s3('t','a','p'),
  c3_s3('w','y','t'), c3_s3('b','i','f'), c3_s3('u','n','i'),
  c3_s3('i','n','t'), c3_s3('d','i','f'), c3_s3('a','p','t'),
  0
};

static c3_o
_ev_in(u3_noun a, const c3_m* tab_m)
{
  if ( c3n == u3a_is_cat(a) ) {
    return c3n;
  }
  for ( ; *tab_m; tab_m++ ) {
    if ( a == *tab_m ) {
      return c3y;
    }
  }
  return c3n;
}

/* _ev_pure(): +pure, RETAIN.
*/
static c3_o
_ev_pure(_ev_t* ev, u3_noun p, u3_noun arm)
{
  u3_noun key = u3nc(u3k(p), u3k(arm));
  c3_o    has = u3qdi_has(ev->hot, key);

  u3z(key);
  if ( (c3n == has) || (c3n == u3du(p)) ) {
    return c3n;
  }
  for ( c3_w i_w = 0; _ev_pure_m[i_w][0]; i_w++ ) {
    if ( u3h(p) == _ev_pure_m[i_w][0] ) {
      u3_noun t = u3t(p);

      for ( c3_w j_w = _ev_pure_m[i_w][1]; j_w < 5; j_w++ ) {
        if ( (c3n == u3du(t)) || (u3h(t) != _ev_lay_m[j_w]) ) {
          return c3n;
        }
        t = u3t(t);
      }
      return __( u3_nul == t );
    }
  }
  //  XX experiment: the arms of the container doors crash on a malformed
  //  tree, so they are not run natively
  //
  (void)_ev_door_m; (void)_ev_door_arm_m; (void)_ev_in;
  return c3n;
}

//  +ev-big: the bits a native call's product may have, where its size
//  is not that of the sample
//
#define EV_BIG  65536ULL

//  a sum of sizes stops here: past +ev-big all compare the same
//
#define EV_TOP  (1ULL << 62)

/* _ev_bok(): a block size under 32.
*/
static c3_o
_ev_bok(u3_noun a)
{
  return __( (c3y == u3a_is_cat(a)) && (a < 32) );
}

/* _ev_sep(): a step under 2^31.
*/
static c3_o
_ev_sep(u3_noun a)
{
  return __( (c3y == u3a_is_cat(a)) && (a < 0x80000000ULL) );
}

/* _ev_bite(): a bite, as its block size and step.
*/
static c3_o
_ev_bite(u3_noun a, c3_d* bok_d, c3_d* sep_d)
{
  if ( c3y == u3ud(a) ) {
    if ( c3n == _ev_bok(a) ) {
      return c3n;
    }
    *bok_d = a;
    *sep_d = 1;
    return c3y;
  }
  if ( (c3n == _ev_bok(u3h(a))) || (c3n == _ev_sep(u3t(a))) ) {
    return c3n;
  }
  *bok_d = u3h(a);
  *sep_d = u3t(a);
  return c3y;
}

/* _ev_bits(): the bits of an atom.
*/
static c3_d
_ev_bits(u3_atom a)
{
  return u3r_met(0, a);
}

/* _ev_lis(): a list that ends in ~: its length, and by wic_w the sum of
**            the bits of its items, atoms (1), or of the steps of its
**            items, pairs of a step and an atom (2); any items (0).
*/
static c3_o
_ev_lis(u3_noun a, c3_w wic_w, c3_d* len_d, c3_d* sum_d)
{
  c3_d len = 0, sum = 0;

  while ( u3_nul != a ) {
    u3_noun i;

    if ( c3n == u3du(a) ) {
      return c3n;
    }
    i = u3h(a);
    if ( 1 == wic_w ) {
      if ( c3n == u3ud(i) ) {
        return c3n;
      }
      sum += _ev_bits(i);
    }
    else if ( 2 == wic_w ) {
      if (  (c3n == u3du(i))
         || (c3n == _ev_sep(u3h(i)))
         || (c3n == u3ud(u3t(i))) )
      {
        return c3n;
      }
      sum += u3h(i);
    }
    if ( sum > EV_TOP ) {
      sum = EV_TOP;
    }
    len++;
    a = u3t(a);
  }
  *len_d = len;
  *sum_d = sum;
  return c3y;
}

/* _ev_few(): a noun of *n_d bits at most, 64 a cell and those of its
**            atoms, walked as a tree; *n_d is then what is left.
*/
static c3_o
_ev_few(u3_noun a, c3_d* n_d)
{
  c3_d m_d;

  while ( c3y == u3du(a) ) {
    if ( *n_d < 64 ) {
      return c3n;
    }
    *n_d -= 64;
    if ( c3n == _ev_few(u3h(a), n_d) ) {
      return c3n;
    }
    a = u3t(a);
  }
  if ( (m_d = _ev_bits(a)) > *n_d ) {
    return c3n;
  }
  *n_d -= m_d;
  return c3y;
}

/* _ev_two(): a pair of atoms.
*/
static c3_o
_ev_two(u3_noun sam)
{
  return __(  (c3y == u3du(sam))
           && (c3y == u3ud(u3h(sam)))
           && (c3y == u3ud(u3t(sam))) );
}

/* _ev_safe(): +ev-safe.
*/
static c3_o
_ev_safe(u3_noun nam, u3_noun sam)
{
  c3_d bok_d, sep_d, len_d, sum_d;

  switch ( nam ) {
    default: return c3n;

    case c3__dec: return __( (c3y == u3ud(sam)) && (0 != sam) );

    case c3__add:
    case c3_s3('g','t','e'):
    case c3_s3('g','t','h'):
    case c3_s3('l','t','e'):
    case c3_s3('l','t','h'):
    case c3_s3('m','a','x'):
    case c3_s3('m','i','n'):
    case c3__mix:
    case c3__con:
    case c3__dis: return _ev_two(sam);

    case c3__sub: {
      if ( c3n == _ev_two(sam) ) {
        return c3n;
      }
      return u3qa_gte(u3h(sam), u3t(sam));
    }

    case c3__div:
    case c3__mod:
    case c3_s3('d','v','r'): {
      return __( (c3y == _ev_two(sam)) && (0 != u3t(sam)) );
    }

    case c3__mul: {
      return __(  (c3y == _ev_two(sam))
               && ((_ev_bits(u3h(sam)) + _ev_bits(u3t(sam))) <= EV_BIG) );
    }

    case c3_s3('s','q','t'):
    case c3_s3('x','e','b'):
    case c3_s3('m','a','t'): return u3ud(sam);

    case c3_s3('b','e','x'): {
      return __( (c3y == u3a_is_cat(sam)) && (sam < EV_BIG) );
    }

    case c3_s3('p','o','w'): {
      //  the bits first: the product of the two would not wrap
      //
      return __(  (c3y == _ev_two(sam))
               && (c3y == _ev_sep(u3t(sam)))
               && (  (0 == u3t(sam))
                  || (  (_ev_bits(u3h(sam)) <= EV_BIG)
                     && (((c3_d)u3t(sam) * _ev_bits(u3h(sam))) <= EV_BIG) ) ) );
    }

    case c3_s3('m','u','g'): return c3y;

    case c3__jam: {
      c3_d n_d = EV_BIG;

      return _ev_few(sam, &n_d);
    }

    case c3_s3('g','o','r'):
    case c3_s3('m','o','r'):
    case c3_s3('d','o','r'):
    case c3_s3('a','o','r'): return u3du(sam);

    case c3_s3('m','u','k'): {
      return __(  (c3y == u3du(sam))
               && (c3y == u3ud(u3h(sam)))
               && (c3y == _ev_two(u3t(sam)))
               && (c3y == u3a_is_cat(u3h(u3t(sam))))
               && (u3h(u3t(sam)) <= EV_BIG) );
    }

    case c3__trip: {
      return __( (c3y == u3ud(sam)) && (u3r_met(3, sam) <= EV_BIG) );
    }

    case c3_s4('l','e','n','t'):
    case c3_s4('f','l','o','p'): return _ev_lis(sam, 0, &len_d, &sum_d);

    case c3_s4('w','e','l','d'): {
      c3_d one_d;

      return __(  (c3y == u3du(sam))
               && (c3y == _ev_lis(u3h(sam), 0, &one_d, &sum_d))
               && (c3y == _ev_lis(u3t(sam), 0, &len_d, &sum_d))
               && ((one_d + len_d) <= EV_BIG) );
    }

    case c3_s4('s','l','a','g'):
    case c3_s4('s','c','a','g'): {
      return __(  (c3y == u3du(sam))
               && (c3y == _ev_sep(u3h(sam)))
               && (c3y == _ev_lis(u3t(sam), 0, &len_d, &sum_d)) );
    }

    case c3_s3('m','e','t'): {
      return __(  (c3y == u3du(sam))
               && (c3y == _ev_bok(u3h(sam)))
               && (c3y == u3ud(u3t(sam))) );
    }

    case c3_s3('e','n','d'):
    case c3_s3('r','s','h'): {
      return __(  (c3y == u3du(sam))
               && (c3y == _ev_bite(u3h(sam), &bok_d, &sep_d))
               && (c3y == u3ud(u3t(sam))) );
    }

    case c3_s3('l','s','h'): {
      return __(  (c3y == u3du(sam))
               && (c3y == _ev_bite(u3h(sam), &bok_d, &sep_d))
               && (c3y == u3ud(u3t(sam)))
               && ((_ev_bits(u3t(sam)) + (sep_d << bok_d)) <= EV_BIG) );
    }

    case c3_s3('r','i','p'): {
      return __(  (c3y == u3du(sam))
               && (c3y == _ev_bite(u3h(sam), &bok_d, &sep_d))
               && (0 != sep_d)
               && ((sep_d << bok_d) <= EV_BIG)
               && (c3y == u3ud(u3t(sam)))
               && (_ev_bits(u3t(sam)) <= EV_BIG) );
    }

    case c3_s3('s','w','p'): {
      return __(  (c3y == u3du(sam))
               && (c3y == _ev_bok(u3h(sam)))
               && (c3y == u3ud(u3t(sam)))
               && ((_ev_bits(u3t(sam)) + (1ULL << u3h(sam))) <= EV_BIG) );
    }

    case c3_s3('c','u','t'): {
      u3_noun a, bc, d;

      return __(  (c3y == u3r_trel(sam, &a, &bc, &d))
               && (c3y == _ev_bok(a))
               && (c3y == u3du(bc))
               && (c3y == _ev_sep(u3h(bc)))
               && (c3y == _ev_sep(u3t(bc)))
               && (c3y == u3ud(d)) );
    }

    case c3_s3('c','a','t'): {
      u3_noun a, b, c;

      return __(  (c3y == u3r_trel(sam, &a, &b, &c))
               && (c3y == _ev_bok(a))
               && (c3y == u3ud(b))
               && (c3y == u3ud(c))
               && ((_ev_bits(b) + _ev_bits(c) + (1ULL << a)) <= EV_BIG) );
    }

    case c3_s3('r','e','v'): {
      u3_noun a, b, c;

      return __(  (c3y == u3r_trel(sam, &a, &b, &c))
               && (c3y == _ev_bok(a))
               && (c3y == _ev_sep(b))
               && (c3y == u3ud(c))
               && (((c3_d)b << a) <= EV_BIG) );
    }

    case c3_s3('f','i','l'): {
      u3_noun a, b, c;

      return __(  (c3y == u3r_trel(sam, &a, &b, &c))
               && (c3y == _ev_bok(a))
               && (c3y == _ev_sep(b))
               && (c3y == u3ud(c))
               && (((c3_d)b << a) <= EV_BIG) );
    }

    case c3_s3('r','a','p'): {
      return __(  (c3y == u3du(sam))
               && (c3y == _ev_bok(u3h(sam)))
               && (c3y == _ev_lis(u3t(sam), 1, &len_d, &sum_d))
               && (len_d <= EV_BIG)
               && ((sum_d + (len_d << u3h(sam))) <= EV_BIG) );
    }

    case c3_s3('r','e','p'): {
      return __(  (c3y == u3du(sam))
               && (c3y == _ev_bite(u3h(sam), &bok_d, &sep_d))
               && (0 != sep_d)
               && ((0 != bok_d) || (1 == sep_d))
               && (c3y == _ev_lis(u3t(sam), 1, &len_d, &sum_d))
               && (  (0 == len_d)
                  || (  ((sep_d << bok_d) <= EV_BIG)
                     && ((len_d * (sep_d << bok_d)) <= EV_BIG) ) ) );
    }

    case c3_s3('c','a','n'): {
      return __(  (c3y == u3du(sam))
               && (c3y == _ev_bok(u3h(sam)))
               && (c3y == _ev_lis(u3t(sam), 2, &len_d, &sum_d))
               && (sum_d <= EV_BIG)
               && ((sum_d << u3h(sam)) <= EV_BIG) );
    }
  }
}

/* _ev_call(): +call: arm arm of the core kor, registered at the path p,
**             by the driver of its jet, whatever u3j knows of the core;
**             none if there is no driver, it is off, or it declines.
**             RETAIN.
*/
static u3_weak
_ev_call(u3_noun kor, u3_noun p, u3_noun arm)
{
  u3_noun         rin = u3nc(u3k(p), u3k(arm));
  u3j_harm*       ham_u;
  const u3u_harm* arm_u;
  u3_weak         pro = u3_none;

  u3j_ring(rin, &ham_u, &arm_u);
  u3z(rin);
  if ( ham_u && ham_u->fun_f && (c3y == ham_u->liv) ) {
    pro = ham_u->fun_f(kor);
  }
  return pro;
}

/* _ev_jet(): +jet, RETAIN; the product (%& of a value), or none: with
**            *no_o set, the run fails (%& of the fuel left): the arm is
**            a jet's, and the core is not known or its sample is not safe
**            (+ev-safe), or the core is registered at two paths with
**            a jet, or the arm is +mink or +mock; else there is no jet
**            (%|), and the state is as it was but for the fuel.
*/
static u3_weak
_ev_jet(_ev_t* ev, u3_noun core, u3_noun arm, c3_o* no_o)
{
  u3_noun rid = u3k(ev->rid);
  u3_noun shy = u3k(ev->shy);
#ifdef U3NC_STAT
  c3_y    why_y = ev->why_y;
  c3_w    wha_w = ev->wha_w;
  u3_noun wha   = u3k(ev->wha);
#endif
  u3_noun paz = u3_nul;
  u3_weak bat = u3_none, kor = u3_none, b;
  u3_weak fit = u3_none;                 //  of paz, not counted
  u3_noun pro;

  if ( u3_none == (b = _ev_slot(ev, core, 2)) ) {
    goto fail;
  }
  bat = _ev_real(ev, b, c3y);
  u3z(b);
  if ( (u3_none == bat) || (c3y == u3ud(bat)) ) {
    goto fail;
  }
  {
    u3_noun all = _ev_ju_tap(ev->bat, bat);
    u3_noun i;

    //  +mink and +mock interpret nock given as data: the run fails
    //
    for ( i = all; u3_nul != i; i = u3t(i) ) {
      u3_noun p = u3h(i);

      if (  (c3y == u3du(p))
         && (  (c3_s4('m','i','n','k') == u3h(p))
            || (c3_s4('m','o','c','k') == u3h(p)) ) )
      {
        u3_noun key = u3nc(u3k(p), u3k(arm));
        c3_o    has = u3qdi_has(ev->hot, key);

        u3z(key);
        if ( c3y == has ) {
          EV_WHY(ev, EV_WHY_JET, u3h(p));
          u3z(all);
          goto stop;
        }
      }
    }
    for ( i = all; u3_nul != i; i = u3t(i) ) {
      if ( c3y == _ev_pure(ev, u3h(i), arm) ) {
        paz = u3nc(u3k(u3h(i)), paz);
      }
    }
    u3z(all);
    paz = u3kb_flop(paz);
  }
  if ( u3_nul == paz ) {
    goto fail;
  }
  //  the arm of a jet: the core is known, or the run fails
  //
  if ( u3_none == (kor = _ev_real(ev, core, c3n)) ) {
    goto stop;
  }
  //  the paths at which the core itself is registered: the battery may
  //  be registered at others, with other cores around it.  At two, their
  //  jets may differ, and the run does not choose
  //
  {
    u3_noun two   = u3nc(c3y, u3k(kor));
    c3_w    fit_w = 0;
    u3_noun i;

    for ( i = paz; u3_nul != i; i = u3t(i) ) {
      u3_noun tez = _ev_ju_tap(ev->kor, u3h(i));
      u3_noun j;

      for ( j = tez; u3_nul != j; j = u3t(j) ) {
        if ( c3y == _ev_huge(u3h(j), two) ) {
          if ( !fit_w++ ) {
            fit = u3h(i);
          }
          break;
        }
      }
      u3z(tez);
    }
    u3z(two);
    if ( !fit_w ) {
      goto fail;
    }
    if ( 1 < fit_w ) {
      EV_WHY(ev, EV_WHY_JET, ( u3_nul == fit ) ? 0 : u3h(fit));
      goto stop;
    }
  }
  {
    u3_noun nam = ( u3_nul == fit ) ? 0 : u3h(fit);

    if ( (c3n == u3du(kor)) || (c3n == u3du(u3t(kor))) ) {
      goto fail;
    }
    if ( c3n == _ev_safe(nam, u3h(u3t(kor))) ) {
      EV_WHY(ev, EV_WHY_JET, nam);
      goto stop;
    }
  }
  //  by the driver of the jet: u3n runs it only for a core that u3j has
  //  located, and one registered in this poke it has not (+call)
  //
  pro = _ev_call(kor, fit, arm);
  if ( u3_none == pro ) {
    u3we_ev_call_d[1]++;
    pro = u3n_nock_on(u3k(kor), u3nt(9, u3k(arm), u3nc(0, 1)));
  }
  else {
    u3we_ev_call_d[0]++;
  }
  ev->fel_d = ( ev->fel_d < EV_JET_COST ) ? 0 : (ev->fel_d - EV_JET_COST);
  u3z(kor);
  u3z(bat);
  u3z(paz);
  u3z(rid);
  u3z(shy);
#ifdef U3NC_STAT
  u3z(wha);
#endif
  return u3nc(EV_K, pro);

stop:
  if ( u3_none != kor ) u3z(kor);
  u3z(bat);
  u3z(paz);
  u3z(rid);
  u3z(shy);
#ifdef U3NC_STAT
  u3z(wha);
#endif
  *no_o = c3y;
  return u3_none;

fail:
  if ( u3_none != kor ) u3z(kor);
  if ( u3_none != bat ) u3z(bat);
  u3z(paz);
  u3z(ev->rid);
  ev->rid = rid;
  u3z(ev->shy);
  ev->shy = shy;
#ifdef U3NC_STAT
  ev->why_y = why_y;
  ev->wha_w = wha_w;
  u3z(ev->wha);
  ev->wha   = wha;
#endif
  return u3_none;
}

/* _ev_peak(): +peak: the try of a formula that is the arm of a jet, the
**             subject its gate; as _ev_jet().
*/
static u3_weak
_ev_peak(_ev_t* ev, u3_noun fol, c3_o* no_o)
{
  u3_noun rid = u3k(ev->rid);
  u3_noun shy = u3k(ev->shy);
#ifdef U3NC_STAT
  c3_y    why_y = ev->why_y;
  c3_w    wha_w = ev->wha_w;
  u3_noun wha   = u3k(ev->wha);
#endif
  u3_noun one = u3nc(EV_R, 1);
  u3_weak b = u3_none, s = u3_none, c = u3_none, pro = u3_none;

  if ( u3_none == (b = _ev_slot(ev, one, 2)) ) {
    goto fail;
  }
  {
    u3_weak z = _ev_real(ev, b, c3y);
    c3_o    sam_o;

    if ( u3_none == z ) {
      goto fail;
    }
    sam_o = u3r_sing(z, fol);
    u3z(z);
    if ( c3n == sam_o ) {
      goto fail;
    }
  }
  if (  (u3_none == (s = _ev_slot(ev, one, 6)))
     || (u3_none == (c = _ev_slot(ev, one, 7))) )
  {
    goto fail;
  }
  {
    u3_noun core = u3nt(EV_C, u3k(b), u3nt(EV_C, u3k(s), u3k(c)));

    pro = _ev_jet(ev, core, 2, no_o);
    u3z(core);
  }
  if ( (u3_none == pro) && (c3n == *no_o) ) {
    goto fail;
  }
  u3z(one); u3z(b); u3z(s); u3z(c);
  u3z(rid);
  u3z(shy);
#ifdef U3NC_STAT
  u3z(wha);
#endif
  return pro;

fail:
  u3z(one);
  if ( u3_none != b ) u3z(b);
  if ( u3_none != s ) u3z(s);
  if ( u3_none != c ) u3z(c);
  u3z(ev->rid);
  ev->rid = rid;
  u3z(ev->shy);
  ev->shy = shy;
#ifdef U3NC_STAT
  ev->why_y = why_y;
  ev->wha_w = wha_w;
  u3z(ev->wha);
  ev->wha   = wha;
#endif
  return u3_none;
}

/* _ev_hint(): $hint-run: a hint a run goes on past.
*/
static c3_o
_ev_hint(u3_noun tag)
{
  switch ( tag ) {
    default: return c3n;

    case c3__hunk:
    case c3__hand:
    case c3__lose:
    case c3__mean:
    case c3__spot:
    case c3_s4('t','o','s','s'):
    case c3__fast:
    case c3__memo: return c3y;
  }
}

/* _ev_go(): +go, .*(s f), TRANSFER s and f; the value, or none.
*/
static u3_weak
_ev_go(_ev_t* ev, u3_noun s, u3_noun f)
{
  u3_weak pro = u3_none;
#ifdef U3NC_STAT
  u3_noun now = ev->now;   //  the caller's formula, alive while it is
#endif

  if ( ++ev->dep_w > EV_DEEP ) {
    ev->pun_o = c3y;
    goto done;
  }

  while ( 1 ) {
    u3_noun hf, tf;

    if ( 0 == ev->fel_d ) {
      EV_WHY(ev, EV_WHY_FUEL, 0);
      goto done;
    }
#ifdef U3NC_STAT
    ev->now = f;
#endif
    EV_WHY(ev, EV_WHY_FORM, 0);
    ev->fel_d--;
    if ( c3y == u3ud(f) ) {
      goto done;
    }
    hf = u3h(f);
    tf = u3t(f);

    if ( c3y == u3du(hf) ) {
      u3_weak h, t;

      if ( u3_none == (h = _ev_go(ev, u3k(s), u3k(hf))) ) {
        goto done;
      }
      if ( u3_none == (t = _ev_go(ev, u3k(s), u3k(tf))) ) {
        u3z(h);
        goto done;
      }
      pro = _ev_cons(h, t);
      goto done;
    }

    switch ( hf ) {
      default: goto done;

      case 0: {
        if ( c3y == u3ud(tf) ) {
          pro = _ev_slot(ev, s, tf);
        }
        goto done;
      }

      case 1: {
        pro = u3nc(EV_K, u3k(tf));
        goto done;
      }

      case 2: {
        u3_noun b, c;
        u3_weak x, y, z;

        if ( c3n == u3r_cell(tf, &b, &c) ) {
          goto done;
        }
        if ( u3_none == (x = _ev_go(ev, u3k(s), u3k(b))) ) {
          goto done;
        }
        if ( u3_none == (y = _ev_go(ev, u3k(s), u3k(c))) ) {
          u3z(x);
          goto done;
        }
        if ( u3_none == (z = _ev_real(ev, y, c3y)) ) {
          u3z(x);
          u3z(y);
          goto done;
        }
        //  +bat: axis a.y is in the battery of the core at a.x
        //
        if ( (EV_R == u3h(x)) && (EV_R == u3h(y)) ) {
          u3_noun r = u3qc_peg(u3t(x), 2);
          c3_w    d_w = u3r_met(0, r);
          c3_w    e_w = u3r_met(0, u3t(y));

          if ( e_w >= d_w ) {
            u3_noun q = u3qc_rsh(0, e_w - d_w, u3t(y));
            if ( c3y == u3r_sing(r, q) ) {
              _ev_cal(ev, u3t(x));
            }
            u3z(q);
          }
          u3z(r);
        }
        u3z(y);
        u3z(s); s = x;
        u3z(f); f = z;
        continue;
      }

      case 3: {
        u3_weak x, c;

        if ( u3_none == (x = _ev_go(ev, u3k(s), u3k(tf))) ) {
          goto done;
        }
        c = _ev_cell(ev, x);
        u3z(x);
        if ( u3_none != c ) {
          pro = u3nc(EV_K, ( c3y == c ) ? 0 : 1);
        }
        goto done;
      }

      case 4: {
        u3_weak x, z;

        if ( u3_none == (x = _ev_go(ev, u3k(s), u3k(tf))) ) {
          goto done;
        }
        z = _ev_real(ev, x, c3n);
        u3z(x);
        if ( u3_none == z ) {
          goto done;
        }
        if ( c3y == u3du(z) ) {
          EV_WHY(ev, EV_WHY_CRAS, 0);
          u3z(z);
          goto done;
        }
        pro = u3nc(EV_K, u3i_vint(z));
        goto done;
      }

      case 5: {
        u3_noun b, c;
        u3_weak x, y, p, q;

        if ( c3n == u3r_cell(tf, &b, &c) ) {
          goto done;
        }
        if ( u3_none == (x = _ev_go(ev, u3k(s), u3k(b))) ) {
          goto done;
        }
        if ( u3_none == (y = _ev_go(ev, u3k(s), u3k(c))) ) {
          u3z(x);
          goto done;
        }
        if ( c3y == u3r_sing(x, y) ) {
          u3z(x);
          u3z(y);
          pro = u3nc(EV_K, 0);
          goto done;
        }
        {
          u3_weak sx = _ev_shape(ev, x), sy = _ev_shape(ev, y);

          if ( (u3_none != sx) && (u3_none != sy) && (sx != sy) ) {
            u3z(x);
            u3z(y);
            pro = u3nc(EV_K, 1);
            goto done;
          }
        }
        p = _ev_real(ev, x, c3n);
        u3z(x);
        if ( u3_none == p ) {
          u3z(y);
          goto done;
        }
        q = _ev_real(ev, y, c3n);
        u3z(y);
        if ( u3_none == q ) {
          u3z(p);
          goto done;
        }
        pro = u3nc(EV_K, ( c3y == u3r_sing(p, q) ) ? 0 : 1);
        u3z(p);
        u3z(q);
        goto done;
      }

      case 6: {
        u3_noun b, c, d, nf;
        u3_weak x, z;

        if ( c3n == u3r_trel(tf, &b, &c, &d) ) {
          goto done;
        }
        if ( u3_none == (x = _ev_go(ev, u3k(s), u3k(b))) ) {
          goto done;
        }
        z = _ev_real(ev, x, EV_TEST);
        u3z(x);
        if ( u3_none == z ) {
          goto done;
        }
        if      ( 0 == z ) { nf = u3k(c); }
        else if ( 1 == z ) { nf = u3k(d); }
        else {
          EV_WHY(ev, EV_WHY_CRAS, 0);
          u3z(z);
          goto done;
        }
        u3z(f); f = nf;
        continue;
      }

      case 7: {
        u3_noun b, c, nf;
        u3_weak x;

        if ( c3n == u3r_cell(tf, &b, &c) ) {
          goto done;
        }
        if ( u3_none == (x = _ev_go(ev, u3k(s), u3k(b))) ) {
          goto done;
        }
        nf = u3k(c);
        u3z(s); s = x;
        u3z(f); f = nf;
        continue;
      }

      case 8: {
        u3_noun b, c, nf;
        u3_weak x;

        if ( c3n == u3r_cell(tf, &b, &c) ) {
          goto done;
        }
        if ( u3_none == (x = _ev_go(ev, u3k(s), u3k(b))) ) {
          goto done;
        }
        nf = u3k(c);
        s = _ev_cons(x, s);
        u3z(f); f = nf;
        continue;
      }

      case 9: {
        u3_noun b, c;
        u3_weak x, j, y, z;

        if ( (c3n == u3r_cell(tf, &b, &c)) || (c3n == u3ud(b)) ) {
          goto done;
        }
        if ( u3_none == (x = _ev_go(ev, u3k(s), u3k(c))) ) {
          goto done;
        }
        {
          c3_o no_o = c3n;

          j = _ev_jet(ev, x, b, &no_o);
          if ( (u3_none != j) || (c3y == no_o) ) {
            u3z(x);
            pro = j;
            goto done;
          }
        }
        if ( u3_none == (y = _ev_slot(ev, x, b)) ) {
          u3z(x);
          goto done;
        }
        z = _ev_real(ev, y, c3y);
        u3z(y);
        if ( u3_none == z ) {
          u3z(x);
          goto done;
        }
        if ( EV_R == u3h(x) ) {
          _ev_cal(ev, u3t(x));
        }
        u3z(s); s = x;
        u3z(f); f = z;
        continue;
      }

      case 10: {
        u3_noun bc, d, b, c;
        u3_weak x, y;

        if (  (c3n == u3r_cell(tf, &bc, &d))
           || (c3n == u3r_cell(bc, &b, &c))
           || (c3n == u3ud(b)) )
        {
          goto done;
        }
        if ( u3_none == (x = _ev_go(ev, u3k(s), u3k(c))) ) {
          goto done;
        }
        if ( u3_none == (y = _ev_go(ev, u3k(s), u3k(d))) ) {
          u3z(x);
          goto done;
        }
        if ( 0 != b ) {
          pro = _ev_edit_in(ev, y, b, x);
        }
        u3z(x);
        u3z(y);
        goto done;
      }

      case 11: {
        u3_noun p, c, b, d, nf;
        u3_weak x, y;

        if ( c3n == u3r_cell(tf, &p, &c) ) {
          goto done;
        }
        //  a hint vere may act on is not run past ($hint-run)
        //
        if ( c3y == u3ud(p) ) {
          if ( c3n == _ev_hint(p) ) {
            EV_WHY(ev, EV_WHY_HINT, p);
            goto done;
          }
          nf = u3k(c);
          u3z(f); f = nf;
          continue;
        }
        u3x_cell(p, &b, &d);
        if ( c3n == u3ud(b) ) {
          goto done;
        }
        if ( c3n == _ev_hint(b) ) {
          EV_WHY(ev, EV_WHY_HINT, b);
          goto done;
        }
        if ( u3_none == (x = _ev_go(ev, u3k(s), u3k(d))) ) {
          goto done;
        }
        if ( c3__memo == b ) {
          //  ~+: a product the run made of this subject and formula is
          //  not made again
          //
          u3_noun key = u3nc(u3k(s), u3k(c));

          u3z(x);
          if ( u3_none == (y = u3h_get(ev->mem_p, key)) ) {
            if ( u3_none != (y = _ev_go(ev, u3k(s), u3k(c))) ) {
              u3h_put(ev->mem_p, key, u3k(y));
            }
          }
          else {
            _ev_memo_d++;
          }
          u3z(key);
          pro = y;
          goto done;
        }
        if ( u3_none == (y = _ev_go(ev, u3k(s), u3k(c))) ) {
          u3z(x);
          goto done;
        }
        if ( c3__fast == b ) {
          //  the battery of the core, if known; the registration is kept
          //  as values, and made socks on the subject of each try that
          //  uses this run (_ev_finish())
          //
          u3_weak bav = _ev_slot(ev, y, 2);
          u3_weak bat = ( u3_none == bav ) ? u3_none : _ev_peek(ev, bav);

          if ( u3_none != bav ) {
            u3z(bav);
          }
          if ( (u3_none != bat) && (c3n == u3du(bat)) ) {
            u3z(bat);
            bat = u3_none;
          }
          if ( (u3_none != bat) && (c3y == u3qdi_has(ev->faz, bat)) ) {
            u3z(bat);
          }
          else {
            //  what is known of the clue and of the core is the
            //  analysis's to walk (+wide)
            //
            if ( (c3n == _ev_wide(x)) || (c3n == _ev_wide(y)) ) {
              EV_WHY(ev, EV_WHY_WIDE, 0);
              if ( u3_none != bat ) u3z(bat);
              u3z(x);
              u3z(y);
              goto done;
            }
            if ( u3_none != bat ) {
              u3_noun faz = u3qdi_put(ev->faz, bat);
              u3z(ev->faz);
              ev->faz = faz;
              u3z(bat);
            }
            ev->fas = u3nc(u3nc(u3k(x), u3k(y)), ev->fas);
          }
        }
        u3z(x);
        pro = y;
        goto done;
      }
    }
  }

done:
  u3z(s);
  u3z(f);
  ev->dep_w--;
#ifdef U3NC_STAT
  ev->now = now;
#endif
  return pro;
}

/* _ev_finish(): the product of +eval from the result of a run, res, on
**               the subject of ev: [%| use] as it is; [%& pro rid fas use]
**               and [%p val rid fas use] with the registrations, kept as
**               values, made socks, and val, the product known in part,
**               made what the sock knows of it and its provenance.
**               RETAIN.
*/
static u3_noun
_ev_finish(_ev_t* ev, u3_noun res)
{
  u3_noun pay, rid, fas, use, fos = u3_nul, rev = u3_nul, l;

  if ( c3n == u3h(res) ) {
    return u3k(res);
  }
  u3x_qual(u3t(res), &pay, &rid, &fas, &use);

  for ( l = fas; u3_nul != l; l = u3t(l) ) {
    rev = u3nc(u3k(u3h(l)), rev);
  }
  for ( l = rev; u3_nul != l; l = u3t(l) ) {
    fos = u3nc(u3nc(_ev_sock_of(ev, u3h(u3h(l))),
                    _ev_sock_of(ev, u3t(u3h(l)))),
               fos);
  }
  u3z(rev);

  if ( c3y == u3h(res) ) {
    return u3nc(c3y, u3nq(u3k(pay), u3k(rid), fos, u3k(use)));
  }
  //  [%p val sok src rid fas use]
  //
  return u3nc('p', u3nc(u3k(pay),
                        u3nc(_ev_sock_of(ev, pay),
                             u3nq(_ev_spring_memo(pay), u3k(rid), fos,
                                  u3k(use)))));
}

/* _ev_eval(): a run of +eval on the subject of ev, whose trace it leaves
**             in ev->tra: [%| use], [%& pro rid fas use] or [%p val rid
**             fas use], see _ev_finish(); none to punt.
*/
static u3_weak
_ev_eval(_ev_t* ev_u, u3_noun fol, c3_d fel_d, c3_o cor_o)
{
#define ev (*ev_u)
  u3_noun suk = ev.suk;
  u3_weak r, z = u3_none, pro;
  c3_t    wid_t = 0;    //  a product known in part, too wide

  (void)suk;
  ev.tra   = u3_nul;
  ev.trh_p = u3h_new();
  ev.fel_d = fel_d;
  ev.rid   = c3n;
  ev.cal   = ( c3y == cor_o ) ? u3qdi_put(u3_nul, 1) : u3_nul;
  ev.fas   = u3_nul;
  ev.faz   = u3_nul;
  ev.shy   = u3_nul;
  ev.dep_w = 0;
  ev.pun_o = c3n;
#ifdef U3NC_STAT
  ev.why_y = EV_WHY_FORM;
  ev.wha_w = 0;
  ev.wha   = 0;
  ev.now   = u3_none;
  ev.wen   = u3_none;
#endif
  ev.cod_p = u3h_new();
  ev.cow_p = u3h_new();
  ev.mem_p = u3h_new();

  //  the arm of a jet is the jet's (+peak)
  //
  {
    c3_o no_o = c3n;

    r = _ev_peak(&ev, fol, &no_o);
    if ( (u3_none == r) && (c3n == no_o) && (c3n == ev.pun_o) ) {
      r = _ev_go(&ev, u3nc(EV_R, 1), u3k(fol));
    }
  }
  if ( u3_none != r ) {
    //  where +real fails, the hoon goes on with the state it gave it
    //
    u3_noun rid   = u3k(ev.rid);
    c3_d    fuw_d = ev.fel_d;

    z = _ev_real(&ev, r, c3n);
    if ( u3_none == z ) {
      u3z(ev.rid);
      ev.rid   = rid;
      ev.fel_d = fuw_d;
      //  what is known of the product is the analysis's to walk
      //  (+wide)
      //
      if ( (c3n == ev.pun_o) && (c3n == _ev_wide(r)) ) {
        EV_WHY(&ev, EV_WHY_WIDE, 0);
        wid_t = 1;
      }
    }
    else {
      u3z(rid);
    }
  }

  if ( c3y == ev.pun_o ) {
    if ( u3_none != z ) u3z(z);
    pro = u3_none;
  }
  else if ( (u3_none == r) || wid_t ) {
    pro = u3nc(c3n, u3i_chub(fel_d - ev.fel_d));
  }
  else if ( u3_none == z ) {
    //  the run ended in a noun known in part
    //
    pro = u3nc('p', u3nq(u3k(r), u3k(ev.rid), u3k(ev.fas),
                         u3i_chub(fel_d - ev.fel_d)));
  }
  else {
    //  a product that stands for the call: the bell says the subject
    //  has the axes the run took (+firm)
    //
    u3_weak pin = _ev_firm(&ev);

    if ( c3y == ev.pun_o ) {
      u3z(z);
      pro = u3_none;
    }
    else if ( u3_none == pin ) {
      u3z(z);
      pro = u3nc(c3n, u3i_chub(fel_d - ev.fel_d));
    }
    else {
      pro = u3nc(c3y, u3nq(z, pin, u3k(ev.fas),
                           u3i_chub(fel_d - ev.fel_d)));
    }
  }
  if ( u3_none != r ) {
    u3z(r);
  }
  u3we_ev_stat_d[3] += fel_d - ev.fel_d;
#ifdef U3NC_STAT
  if ( (u3_none != pro) && (c3n == u3h(pro)) ) {
    u3we_ev_why_d[ev.why_y][0]++;
    u3we_ev_why_d[ev.why_y][1] += fel_d - ev.fel_d;

    //  U3NC_EV_WHY=N: the failures of N steps or more
    //
    if (  _ev_vrb_t
       || (  getenv("U3NC_EV_WHY")
          && ((fel_d - ev.fel_d) >= strtoull(getenv("U3NC_EV_WHY"), 0, 10)) ) )
    {
      static const c3_c* why_c[] = {"form", "fuel", "slot", "data", "hide", "crash",
                                    "jet", "hint", "wide"};
      fprintf(stderr, "ev fail: %s at %" PRIxc3_w ", %" PRIu64 " steps, formula %x\r\n",
                      why_c[ev.why_y], ev.wha_w, fel_d - ev.fel_d,
                      u3r_mug(fol));

      //  an axis that is not a direct atom: its bits from the top, what
      //  the provenance and the sock have there
      //
      if ( c3n == u3a_is_cat(ev.wha) ) {
        c3_w    dep_w = _ev_dep(ev.wha);
        u3_noun k     = _ev_pull(suk, ev.wha);

        fprintf(stderr, "  axis of %u bits: 1", dep_w + 1);
        while ( dep_w-- ) {
          fputc(_ev_bit(ev.wha, dep_w) ? '1' : '0', stderr);
        }
        fprintf(stderr, "\r\n  there: provenance %u (0 none, 1 the caller's "
                        "subject, 2 a cons), constants %s\r\n",
                        _ev_src(&ev, ev.wha),
                        ( c3y == _ev_kon(&ev, ev.wha) ) ? "yes" : "no");
        if ( c3y == u3du(k) ) {
          fprintf(stderr, "  known there: cape %s, data mug %x\r\n",
                          ( c3y == u3h(k) ) ? "&" : ( c3n == u3h(k) ) ? "|" : "partial",
                          u3r_mug(u3t(k)));
        }
        u3z(k);
        if ( u3_none != ev.wen ) {
          fprintf(stderr, "  in formula %x\r\n", u3r_mug(ev.wen));
          if ( getenv("U3NC_EV_WHY_FOL") ) u3m_p("  formula", ev.wen);
        }
      }

      //  a try of a hinted formula, as the %memo.%core of a rule's trap
      //
      if (  (11 == u3h(fol)) && (c3y == u3du(u3t(fol)))
         && (c3y == u3du(u3h(u3t(fol)))) )
      {
        u3_noun hin = u3h(u3t(fol));
        u3m_p("  try of hinted formula, hint", u3h(hin));
        if ( c3y == u3du(u3t(hin)) ) u3m_p("  clue", u3t(hin));
      }

      //  where the read lands: the nearest registered core above it, the
      //  axis from that core, and what the sock knows there
      //
      if ( (EV_WHY_DATA == ev.why_y) && (~(c3_w)0 != ev.wha_w) && ev.wha_w ) {
        c3_w n_w = ev.wha_w;

        while ( n_w >= 1 ) {
          u3_noun bus = _ev_pull(suk, n_w);
          u3_weak bat = _ev_bat_of(bus);
          u3_noun paz = ( u3_none == bat ) ? u3_nul : _ev_ju_tap(ev.bat, bat);

          if ( u3_nul != paz ) {
            c3_w r_w = 1, d_w = 0, a_w = ev.wha_w;
            while ( a_w > n_w ) { r_w |= (a_w & 1) << d_w; d_w++; a_w >>= 1; }
            r_w |= ((c3_w)1 << d_w);
            u3m_p("  under core", u3h(paz));
            fprintf(stderr, "  at its axis %" PRIc3_w " (subject axis %" PRIxc3_w " of core at %" PRIxc3_w ")\r\n",
                            r_w, ev.wha_w, n_w);
            u3z(paz);
            u3z(bat);
            u3z(bus);
            break;
          }
          if ( u3_none != bat ) u3z(bat);
          u3z(bus);
          if ( 1 == n_w ) {
            fprintf(stderr, "  under no registered core\r\n");
            break;
          }
          n_w >>= 1;
        }
        {
          u3_noun k = _ev_pull(suk, ev.wha_w);
          if ( c3y == u3du(k) ) {
            fprintf(stderr, "  known there: cape %s, data mug %x\r\n",
                            ( c3y == u3h(k) ) ? "&" : ( c3n == u3h(k) ) ? "|" : "partial",
                            u3r_mug(u3t(k)));
            if ( c3y == u3h(k) ) {
              u3_noun jam = u3qe_jam(u3t(k));
              c3_w    len_w = u3r_met(3, jam);
              u3z(jam);
              fprintf(stderr, "  value: %u bytes jammed\r\n", len_w);
              if ( len_w < 400 ) u3m_p("  value", u3t(k));
            }
          }
          u3z(k);
        }
        if ( u3_none != ev.wen ) {
          fprintf(stderr, "  in formula %x\r\n", u3r_mug(ev.wen));
          if ( getenv("U3NC_EV_WHY_FOL") ) u3m_p("  formula", ev.wen);
        }
      }
      if (  (EV_WHY_DATA != ev.why_y) && (u3_none != ev.wen)
         && (c3y == u3a_is_cat(ev.wha)) )
      {
        fprintf(stderr, "  in formula %x\r\n", u3r_mug(ev.wen));
        if ( getenv("U3NC_EV_WHY_FOL") ) u3m_p("  formula", ev.wen);
      }
    }
  }
#endif

#ifdef U3NC_STAT
  if ( u3_none != ev.wen ) u3z(ev.wen);
  u3z(ev.wha);
#endif
  u3z(ev.rid);
  u3z(ev.cal);
  u3z(ev.fas);
  u3z(ev.faz);
  u3z(ev.shy);
  u3h_free(ev.cod_p);
  u3h_free(ev.cow_p);
  u3h_free(ev.mem_p);
  u3h_free(ev.trh_p);
  if ( u3_none == pro ) {
    u3z(ev.tra);
    ev.tra = u3_nul;
  }
  return pro;
#undef ev
}

#ifdef U3NC_STAT
/* U3NC_EV_DUP: for each formula tried, the fresh runs (memo misses), how
** many of them gave a product equal to one given before (by mug), and
** their steps: where equal products are made again.  Diagnostics.
*/
#define EV_DUP_N  (1 << 16)
static struct { c3_w fol_w; c3_w run_w; c3_w dup_w; c3_d ste_d; } _ev_dup_u[EV_DUP_N];
static c3_w  _ev_pro_w[1 << 20];
static c3_d  _ev_dup_run_d, _ev_dup_dup_d;

static int
_ev_dup_cmp(const void* a_v, const void* b_v)
{
  c3_d a_d = ((const typeof(_ev_dup_u[0])*)a_v)->ste_d;
  c3_d b_d = ((const typeof(_ev_dup_u[0])*)b_v)->ste_d;
  return ( a_d < b_d ) - ( a_d > b_d );
}

static void
_ev_dup_dump(void)
{
  qsort(_ev_dup_u, EV_DUP_N, sizeof(_ev_dup_u[0]), _ev_dup_cmp);
  fprintf(stderr, "ev dup: %" PRIu64 " fresh runs, %" PRIu64 " with a product "
                  "given before\r\n", _ev_dup_run_d, _ev_dup_dup_d);
  fprintf(stderr, "ev replay misses: chain %" PRIu64 " has %" PRIu64 " src %" PRIu64
                  " built %" PRIu64 " pull %" PRIu64 "\r\n",
          u3we_ev_miss_d['c'], u3we_ev_miss_d['h'], u3we_ev_miss_d['s'],
          u3we_ev_miss_d['b'], u3we_ev_miss_d['p']);
  for ( c3_w i_w = 0; (i_w < 14) && _ev_dup_u[i_w].run_w; i_w++ ) {
    fprintf(stderr, "ev dup: formula %08x: %u fresh runs, %u equal products, "
                    "%" PRIu64 " steps\r\n",
            _ev_dup_u[i_w].fol_w, _ev_dup_u[i_w].run_w, _ev_dup_u[i_w].dup_w,
            _ev_dup_u[i_w].ste_d);
  }
}

static void
_ev_dup_note(u3_noun fol, u3_noun pro, c3_d ste_d)
{
  static c3_t ini_t = 0;
  c3_w fol_w = u3r_mug(fol), pro_w = u3r_mug(pro);
  c3_w i_w   = fol_w & (EV_DUP_N - 1), j_w = pro_w & ((1 << 20) - 1);
  c3_t dup_t = 0;

  if ( !ini_t ) { ini_t = 1; atexit(_ev_dup_dump); }
  while ( _ev_dup_u[i_w].run_w && (_ev_dup_u[i_w].fol_w != fol_w) ) {
    i_w = (i_w + 1) & (EV_DUP_N - 1);
  }
  while ( _ev_pro_w[j_w] && (_ev_pro_w[j_w] != pro_w) ) {
    j_w = (j_w + 1) & ((1 << 20) - 1);
  }
  if ( _ev_pro_w[j_w] ) { dup_t = 1; } else { _ev_pro_w[j_w] = pro_w ? pro_w : 1; }
  _ev_dup_u[i_w].fol_w  = fol_w;
  _ev_dup_u[i_w].run_w++;
  _ev_dup_u[i_w].dup_w += dup_t;
  _ev_dup_u[i_w].ste_d += ste_d;
  _ev_dup_run_d++;
  _ev_dup_dup_d += dup_t;
}

/* The jets against the hoon.  U3NC_EV_HOON: the jets punt, the hoon runs.
** U3NC_EV_CHECK: a call of a jet makes its product, then the hoon runs on
** the same core, and the two products are compared as nouns; what differs
** is reported, and the hoon's is the product, so the analysis goes as it
** does without the jets and every call is checked on what the hoon was
** given.  U3NC_EV_CHECK=2: the hoon of +eval runs with the three jets off.
** That is some seven times slower: +sock-of runs at every %fast hint of a
** try.  So with U3NC_EV_CHECK=1 the hoon of +eval calls the jets of
** +sock-of and +spring-of, and those calls are checked against the hoon,
** the jets off, where the value is small, and one in 64 of the rest
** (_ev_some()); the calls of the analysis, all.
*/
static c3_t _ev_ini_t;        //  the switches are read
static c3_w _ev_hoo_w;        //  the hoon runs: 0 no; 1 of +eval, with the
                              //  jets of +sock-of and +spring-of; 2 all jets
                              //  punt
static c3_w _ev_chk_w;        //  U3NC_EV_CHECK
static c3_d _ev_chk_d[3][2];  //  eval, sock-of, spring-of: checked, differ
static c3_d _ev_how_d[4][2];  //  eval by memo, replay, run, punt: the same
static c3_d _ev_ned_d[2];     //  calls of sock-of, spring-of by the hoon of
                              //  +eval

static void
_ev_stat_dump(void)
{
  static const c3_c* why_c[] = {"form", "fuel", "slot", "data", "hide", "crash",
                                    "jet", "hint", "wide"};

  fprintf(stderr, "ev: %" PRIu64 " calls, %" PRIu64 " memo hits, %" PRIu64
                  " punts, %" PRIu64 " steps, %" PRIu64 " ~+ hits\r\n",
          u3we_ev_stat_d[0], u3we_ev_stat_d[1], u3we_ev_stat_d[2],
          u3we_ev_stat_d[3], _ev_memo_d);
  fprintf(stderr, "ev: native calls: %" PRIu64 " by the driver, %" PRIu64
                  " by nock\r\n",
          u3we_ev_call_d[0], u3we_ev_call_d[1]);
  for ( c3_w i_w = 0; i_w < 9; i_w++ ) {
    fprintf(stderr, "ev fails: %s %" PRIu64 " tries, %" PRIu64 " steps\r\n",
            why_c[i_w], u3we_ev_why_d[i_w][0], u3we_ev_why_d[i_w][1]);
  }
  if ( _ev_chk_w ) {
    static const c3_c* wic_c[] = {"eval", "sock-of", "spring-of"};
    static const c3_c* how_c[] = {"memo", "replay", "run", "punt"};

    for ( c3_w i_w = 0; i_w < 3; i_w++ ) {
      fprintf(stderr, "ev check: %s: %" PRIu64 " calls, %" PRIu64
                      " differ from the hoon\r\n",
              wic_c[i_w], _ev_chk_d[i_w][0], _ev_chk_d[i_w][1]);
    }
    for ( c3_w i_w = 0; i_w < 4; i_w++ ) {
      fprintf(stderr, "ev check: eval by %s: %" PRIu64 " calls, %" PRIu64
                      " differ\r\n",
              how_c[i_w], _ev_how_d[i_w][0], _ev_how_d[i_w][1]);
    }
    fprintf(stderr, "ev check: the hoon of eval called the jets of sock-of %"
                    PRIu64 " times, of spring-of %" PRIu64 "\r\n",
            _ev_ned_d[0], _ev_ned_d[1]);
    //  a run of the hoon that bailed left the jets off
    //
    if ( _ev_hoo_w ) {
      fprintf(stderr, "ev check: a run of the hoon did not return: no check "
                      "since\r\n");
    }
  }
}

static void
_ev_init(void)
{
  if ( !_ev_ini_t ) {
    _ev_ini_t = 1;
    _ev_hoo_w = getenv("U3NC_EV_HOON") ? 2 : 0;
    _ev_chk_w = getenv("U3NC_EV_CHECK") ? atoi(getenv("U3NC_EV_CHECK")) : 0;
    atexit(_ev_stat_dump);
  }
}

/* _ev_hoon(): the product of the hoon of the gate cor, the jets as hoo_w
**             says (_ev_hoo_w).  RETAIN.
*/
static u3_noun
_ev_hoon(u3_noun cor, c3_w hoo_w)
{
  c3_w    old_w = _ev_hoo_w;
  u3_noun pro;

  _ev_hoo_w = hoo_w;
  pro = u3n_nock_on(u3k(cor), u3k(u3h(cor)));
  _ev_hoo_w = old_w;
  return pro;
}

/* _ev_size(): the nodes of the value v, lim_w at most.
*/
static c3_w
_ev_size(u3_noun v, c3_w lim_w)
{
  c3_w siz_w = 1;

  if ( (EV_C == u3h(v)) && (lim_w > 1) ) {
    siz_w += _ev_size(u3h(u3t(v)), lim_w - 1);
    if ( siz_w < lim_w ) {
      siz_w += _ev_size(u3t(u3t(v)), lim_w - siz_w);
    }
  }
  return siz_w;
}

/* _ev_some(): of the calls of +sock-of (0) and +spring-of (1) by the hoon
**             of +eval, the ones to check: of a value of EV_SOME nodes at
**             most, the first 4.096, and one in 64 of the rest.
*/
#define EV_SOME  512

static c3_t
_ev_some(c3_w wic_w, u3_noun v)
{
  c3_d num_d = _ev_ned_d[wic_w]++;

  return  (num_d < 4096) || !(num_d & 63)
       || (_ev_size(v, EV_SOME + 1) <= EV_SOME);
}

/* _ev_differ(): the first axis, head first, where a and b differ, as its
**               bits from the top in pat_c; 0 if they are equal.
*/
static c3_t
_ev_differ(u3_noun a, u3_noun b, c3_c* pat_c, c3_w len_w, c3_w max_w)
{
  if ( c3y == u3r_sing(a, b) ) {
    return 0;
  }
  if ( (c3y == u3du(a)) && (c3y == u3du(b)) && (len_w + 1 < max_w) ) {
    pat_c[len_w] = '0';
    if ( _ev_differ(u3h(a), u3h(b), pat_c, len_w + 1, max_w) ) {
      return 1;
    }
    pat_c[len_w] = '1';
    return _ev_differ(u3t(a), u3t(b), pat_c, len_w + 1, max_w);
  }
  pat_c[len_w] = 0;
  return 1;
}

/* _ev_show(): a product of +eval, in short.
*/
static void
_ev_show(const c3_c* cap_c, u3_weak pro)
{
  if ( u3_none == pro ) {
    fprintf(stderr, "  %s: punt\r\n", cap_c);
  }
  else if ( c3n == u3h(pro) ) {
    fprintf(stderr, "  %s: %%| use %u\r\n", cap_c, (c3_w)u3r_chub(0, u3t(pro)));
  }
  else if ( c3y == u3h(pro) ) {
    u3_noun p, rid, fas, use;
    u3x_qual(u3t(pro), &p, &rid, &fas, &use);
    fprintf(stderr, "  %s: %%& use %u, pro %x, rid %x, fas %x\r\n", cap_c,
            (c3_w)u3r_chub(0, use), u3r_mug(p), u3r_mug(rid), u3r_mug(fas));
  }
  else {
    u3_noun val, sok, src, rid, fas, use;
    u3x_mean(u3t(pro), {2, &val}, {6, &sok}, {14, &src}, {30, &rid},
                       {62, &fas}, {63, &use});
    fprintf(stderr, "  %s: %%p use %u, val %x, sok %x, src %x, rid %x, fas %x\r\n",
            cap_c, (c3_w)u3r_chub(0, use), u3r_mug(val), u3r_mug(sok),
            u3r_mug(src), u3r_mug(rid), u3r_mug(fas));
  }
}

/* _ev_check(): the product of jet wic_w on cor, pro (TRANSFER, or none),
**              against the hoon's, which is produced.
*/
static u3_noun
_ev_check(c3_w wic_w, u3_noun cor, u3_weak pro)
{
  static const c3_c* wic_c[] = {"eval", "sock-of", "spring-of"};
  u3_noun hoo = _ev_hoon(cor, ((0 == wic_w) && (1 == _ev_chk_w)) ? 1 : 2);

  _ev_chk_d[wic_w][0]++;
  if ( (u3_none == pro) || (c3n == u3r_sing(pro, hoo)) ) {
    c3_c pat_c[256];

    _ev_chk_d[wic_w][1]++;
    fprintf(stderr, "ev check: %s differs (%" PRIu64 " of %" PRIu64 "): ",
            wic_c[wic_w], _ev_chk_d[wic_w][1], _ev_chk_d[wic_w][0]);
    if ( 0 == wic_w ) {
      fprintf(stderr, "formula %x, subject %x\r\n",
              u3r_mug(u3x_at(u3x_sam_2, cor)), u3r_mug(u3x_at(60, cor)));
      _ev_show("jet ", pro);
      _ev_show("hoon", hoo);
    }
    else {
      fprintf(stderr, "value %x, subject %x: jet %x, hoon %x\r\n",
              u3r_mug(u3x_at(u3x_sam, cor)), u3r_mug(u3x_at(60, cor)),
              ( u3_none == pro ) ? 0 : u3r_mug(pro), u3r_mug(hoo));
    }
    if ( (u3_none != pro) && _ev_differ(pro, hoo, pat_c, 0, sizeof(pat_c)) ) {
      fprintf(stderr, "  first at axis 1%s of the product\r\n", pat_c);
    }
    if ( getenv("U3NC_EV_CHECK_SHOW") && (0 != wic_w) && (u3_none != pro) ) {
      u3m_p("  value", u3x_at(u3x_sam, cor));
      u3m_p("  jet ", pro);
      u3m_p("  hoon", hoo);
    }
  }
  if ( u3_none != pro ) {
    u3z(pro);
  }
  return hoo;
}
#endif

/* _ev_eval_jet(): +eval:ev, memoized as the hoon is (~+); how_w is how
**                 the product was made: 0 by the memo, 1 by the replay of
**                 a trace, 2 by a run, 3 not at all (a punt).
*/
static u3_weak
_ev_eval_jet(u3_noun cor, c3_w* how_w)
{
  u3_noun fol, fel, coo, suk, reg, hot, sta, src, kok;
  u3_weak pro;

  u3x_mean(cor, {u3x_sam_2, &fol}, {u3x_sam_6, &fel}, {u3x_sam_7, &coo},
                {60, &suk}, {122, &reg}, {246, &hot}, {494, &sta},
                {990, &src}, {991, &kok});

  *how_w = 3;
  if (  (c3n == u3a_is_cat(fel))
     || ((c3y != coo) && (c3n != coo))
     || ((c3y != sta) && (c3n != sta)) )
  {
    return u3_none;
  }
  u3we_ev_stat_d[0]++;
  if ( u3_none != (pro = u3z_find_m(u3z_memo_toss, c3__eval, cor)) ) {
    u3we_ev_stat_d[1]++;
    *how_w = 0;
    return pro;
  }
  //  A run asks its subject questions (_ev_note()), and nothing else of
  //  it decides the run: so a subject that answers the questions of an
  //  earlier run of this formula the same way gets that run's result,
  //  the same nouns, without running.  The runs are kept by the formula
  //  and what else +eval is given but the subject and its provenance.
  //
  {
    _ev_t   ev;
    u3_noun arm, new;
    u3_noun key = u3nc(u3k(fol), u3nq(u3k(fel), coo, sta,
                                      u3nc(u3k(reg), u3k(hot))));
    u3_weak lis = u3z_find_m(u3z_memo_toss, c3_s4('e','v','t','r'), key);
    u3_weak res = u3_none;
    u3_noun l;

    u3x_quil(reg, &ev.rot, &ev.kor, &ev.bat, &arm, &new);
    ev.suk   = suk;
    ev.hot   = hot;
    ev.sta_o = sta;
    ev.src   = src;
    ev.kok   = kok;
    ev.cha_p = u3h_new();

#ifdef U3NC_STAT
    //  U3NC_EV_NOTRACE: no run is given from an earlier one
    //
    if ( (u3_none != lis) && getenv("U3NC_EV_NOTRACE") ) {
      u3z(lis);
      lis = u3_none;
    }
#endif
    if ( u3_none != lis ) {
      for ( l = lis; u3_nul != l; l = u3t(l) ) {
        if ( _ev_replay(&ev, u3h(u3h(l))) ) {
          res = u3k(u3t(u3h(l)));
          u3we_ev_stat_d[1]++;
          *how_w = 1;
          break;
        }
      }
    }
    if ( u3_none == res ) {
      res = _ev_eval(&ev, fol, fel, coo);

      if ( u3_none == res ) {
        u3h_free(ev.cha_p);
        if ( u3_none != lis ) u3z(lis);
        u3z(key);
        u3we_ev_stat_d[2]++;
        return u3_none;
      }
      *how_w = 2;
      {
        u3_noun nel = u3nc(u3nc(ev.tra, u3k(res)),
                           ( u3_none == lis ) ? u3_nul : u3k(lis));

        u3z_save_m(u3z_memo_toss, c3_s4('e','v','t','r'), key, nel);
        u3z(nel);
      }
#ifdef U3NC_STAT
      if ( getenv("U3NC_EV_DUP") ) {
        u3_noun use = res;
        while ( c3y == u3du(use) ) { use = u3t(use); }
        _ev_dup_note(fol, res, u3r_chub(0, use));
      }
#endif
    }
    pro = _ev_finish(&ev, res);
    u3z(res);
    u3h_free(ev.cha_p);
    if ( u3_none != lis ) u3z(lis);
    u3z(key);
  }
  //  one noun for equal products: the analysis keys maps by socks that
  //  hold them, and compares what is not the same noun cell by cell
  //
  return u3z_save_m(u3z_memo_toss, c3__eval, cor, pro);
}

#ifdef U3NC_STAT
/* _ev_eval_why(): a run of the jet on cor that says why it fails, for a
**                 product that differs from the hoon's.
*/
static void
_ev_eval_why(u3_noun cor)
{
  u3_noun fol, fel, coo, suk, reg, hot, sta, src, kok, arm, new;
  u3_weak res;
  _ev_t   ev;

  u3x_mean(cor, {u3x_sam_2, &fol}, {u3x_sam_6, &fel}, {u3x_sam_7, &coo},
                {60, &suk}, {122, &reg}, {246, &hot}, {494, &sta},
                {990, &src}, {991, &kok});
  u3x_quil(reg, &ev.rot, &ev.kor, &ev.bat, &arm, &new);
  ev.suk   = suk;
  ev.hot   = hot;
  ev.sta_o = sta;
  ev.src   = src;
  ev.kok   = kok;
  ev.cha_p = u3h_new();

  _ev_vrb_t = 1;
  res = _ev_eval(&ev, fol, fel, coo);
  _ev_vrb_t = 0;
  if ( u3_none != res ) {
    u3z(res);
    u3z(ev.tra);
  }
  u3h_free(ev.cha_p);
}
#endif

/* u3we_ev_eval(): +eval:ev.
*/
u3_noun
u3we_ev_eval(u3_noun cor)
{
  c3_w how_w;

#ifdef U3NC_STAT
  _ev_init();
  if ( _ev_hoo_w ) {
    return u3_none;
  }
  if ( _ev_chk_w ) {
    u3_weak pro   = _ev_eval_jet(cor, &how_w);
    c3_d    dif_d = _ev_chk_d[0][1];
    u3_noun hoo   = _ev_check(0, cor, ( u3_none == pro ) ? pro : u3k(pro));

    _ev_how_d[how_w][0]++;
    if ( dif_d != _ev_chk_d[0][1] ) {
      static const c3_c* how_c[] = {"memo", "replay", "run", "punt"};

      _ev_how_d[how_w][1]++;
      fprintf(stderr, "  the jet's by %s; a run of it now:\r\n", how_c[how_w]);
      if ( 3 != how_w ) {
        c3_d sav_d[4], why_d[9][2];

        memcpy(sav_d, u3we_ev_stat_d, sizeof(sav_d));
        memcpy(why_d, u3we_ev_why_d, sizeof(why_d));
        _ev_eval_why(cor);
        memcpy(u3we_ev_stat_d, sav_d, sizeof(sav_d));
        memcpy(u3we_ev_why_d, why_d, sizeof(why_d));
      }
    }
    if ( u3_none != pro ) {
      u3z(pro);
    }
    return hoo;
  }
#endif

  return _ev_eval_jet(cor, &how_w);
}

/* u3we_ev_call(): +call:ev: the arm of a jetted core by the driver of
**                 its jet.  The hoon's .* reaches the driver through
**                 u3j, which has not located a core the analysis
**                 registered in the poke that is running.
*/
u3_noun
u3we_ev_call(u3_noun cor)
{
  u3_noun kor, p, arm;

  u3x_mean(cor, {u3x_sam_2, &kor}, {u3x_sam_6, &p}, {u3x_sam_7, &arm});
  return _ev_call(kor, p, arm);
}

/* u3we_ev_sock_of(): +sock-of:ev: what the sock of the door's subject
**                    knows of a value.  +know reads the value of every
**                    call site whose product +ev found in part, at every
**                    evaluation of its function.
*/
u3_noun
u3we_ev_sock_of(u3_noun cor)
{
  u3_noun v, suk, pro;
  _ev_t   ev;

#ifdef U3NC_STAT
  _ev_init();
  if ( 2 == _ev_hoo_w ) {
    return u3_none;
  }
#endif
  u3x_mean(cor, {u3x_sam, &v}, {60, &suk});
  memset(&ev, 0, sizeof(ev));
  ev.suk = suk;
  pro = _ev_sock_of(&ev, v);
#ifdef U3NC_STAT
  if ( _ev_chk_w && ((0 == _ev_hoo_w) || _ev_some(0, v)) ) {
    return _ev_check(1, cor, pro);
  }
#endif
  return pro;
}

/* u3we_ev_spring_of(): +spring-of:ev.
*/
u3_noun
u3we_ev_spring_of(u3_noun cor)
{
  u3_noun v = u3x_at(u3x_sam, cor);
  u3_noun pro;

#ifdef U3NC_STAT
  _ev_init();
  if ( 2 == _ev_hoo_w ) {
    return u3_none;
  }
#endif
  pro = _ev_spring_memo(v);
#ifdef U3NC_STAT
  if ( _ev_chk_w && ((0 == _ev_hoo_w) || _ev_some(1, v)) ) {
    return _ev_check(2, cor, pro);
  }
#endif
  return pro;
}
