/// @file

#include "zave.h"

#include "allocate.h"
#include "events.h"
#include "hashtable.h"
#include "imprison.h"
#include "options.h"
#include "vortex.h"

/* u3z_key(): construct a memo cache-key.  Arguments retained.
*/
u3_noun
u3z_key(c3_m fun, u3_noun one)
{
  return u3nc(fun, u3k(one));
}
u3_noun
u3z_key_2(c3_m fun, u3_noun one, u3_noun two)
{
  return u3nt(fun, u3k(one), u3k(two));
}
u3_noun
u3z_key_3(c3_m fun, u3_noun one, u3_noun two, u3_noun tri)
{
  return u3nq(fun, u3k(one), u3k(two), u3k(tri));
}
u3_noun
u3z_key_4(c3_m fun, u3_noun one, u3_noun two, u3_noun tri, u3_noun qua)
{
  return u3nc(fun, u3nq(u3k(one), u3k(two), u3k(tri), u3k(qua)));
}
u3_noun
u3z_key_5(c3_m fun, u3_noun one, u3_noun two, u3_noun tri, u3_noun qua, u3_noun qin)
{
  return u3nc(fun, u3nq(u3k(one), u3k(two), u3k(tri), u3nc(u3k(qua), u3k(qin))));
}

/* _har(): get the memo cache for the given cid.
*/
static u3p(u3h_root)
_har(u3a_road* rod_u, u3z_cid cid)
{
  switch ( cid ) {
    case u3z_memo_toss:
      return rod_u->cax.har_p;
    case u3z_memo_keep:
      return rod_u->cax.per_p;
    case u3z_memo_ford:
      return rod_u->cax.for_p;  // design cache key to handle arvo changes that invalidate
  }
  u3_assert(0);
}

/*  The toss cache of a road in a poke of the SKA core has a cap of its
**  own.
**
**  A road has one toss cache, shared by every `~+` site and every jet
**  that runs in it, and past its cap each save evicts one entry, in the
**  order of the mugs, whatever the entry cost to compute.  One poke of
**  the SKA core saves far more than the common cap (u3C.hap_w, a million)
**  holds: 12.6 million entries on whole +ream of hoon.hoon, 5.8 million
**  of them alive at once, and 11.5 million alive on a build of the steel
**  pill.  At a million the results of +eval:ev are evicted and computed
**  again.
**
**  So the cache of such a road, and of a road within it, holds up to
**  _z_ska_hap entries, and fewer on a small loom.  An entry took about
**  175 bytes of the loom in those runs; counted as 256, the entries may
**  fill half of what is free in the road when the cache is made, at the
**  first save there.  The cap is never under the common one.  The cache
**  goes with its road, when the poke is over.
*/
#define _z_ska_hap  16000000

/* _har_hap(): the cap of the current road's toss cache.
*/
static c3_w
_har_hap(void)
{
  if ( !u3C.hap_w || !u3a_ska_depth(u3R->how.fag_w) ) {
    return u3C.hap_w;
  }
  else {
    c3_d fit_d = ((c3_d)u3a_open(u3R) * sizeof(c3_w)) / (2 * 256);

    return c3_max((c3_d)u3C.hap_w, c3_min((c3_d)_z_ska_hap, fit_d));
  }
}

/* _har_need(): the current road's memo cache for the given cid, made
**   if there's none (an inner road's are made by their first put).
*/
static u3p(u3h_root)
_har_need(u3z_cid cid)
{
  switch ( cid ) {
    case u3z_memo_toss:
      return u3R->cax.har_p ? u3R->cax.har_p
                            : u3h_need(&u3R->cax.har_p, _har_hap());
    case u3z_memo_keep:
      return u3h_need(&u3R->cax.per_p, u3C.per_w);
    case u3z_memo_ford:
      return u3h_need(&u3R->cax.for_p, u3C.per_w);
  }
  u3_assert(0);
}

//  RETAINS
//  on hit returns the containing road via out_u
static u3_weak
_find_in_roads(u3z_cid cid, u3_noun key, u3a_road** out_u)
{
  //  XX needs to be benchmarked (up vs. down search)
  u3a_road* rod_u = &(u3H->rod_u);
  while ( 1 ) {
    u3_weak got = u3h_get(_har(rod_u, cid), key);
    if ( u3_none != got ) {
      if ( out_u ) *out_u = rod_u;
      return got;
    }
    if ( 0 == rod_u->kid_p ) {
      return u3_none;
    }
    rod_u = u3to(u3a_road, rod_u->kid_p);
  }
}

/* u3z_find(): find in memo cache.  Arguments retained.
*/
u3_weak
u3z_find(u3z_cid cid, u3_noun key)
{
  if ( (u3z_memo_keep == cid) && (u3R->how.fag_w & u3a_flag_cash) ) {
    //  XX jet mismatch in +mice when portable memo hints are nested
    //  XX put +mice behind runtime flag?
    //
    u3a_road* rod_u;
    u3_noun pro = _find_in_roads(cid, key, &rod_u);
    if ( u3_none != pro && rod_u != u3R ) {
      u3h_put(_har_need(cid), key, u3k(pro));
    }
    return pro;
  }

  if ( (u3z_memo_toss == cid) || (u3R->how.fag_w & u3a_flag_cash) ) {
    //  we have to check the current road only so that we don't skip portable
    //  memo hints
    //
    return u3h_get(_har(u3R, cid), key);
  }

  return _find_in_roads(cid, key, NULL);
}

/* u3z_find_up(): find in persistent memo cache,
  starting from the current road. Arguments retained
*/
u3_weak
u3z_find_up(u3_noun key)
{
  u3a_road* rod_u = u3R;
  while ( 1 ) {
    u3_weak got = u3h_get(_har(rod_u, u3z_memo_keep), key);
    if ( u3_none != got ) {
      return got;
    }
    if ( rod_u == &(u3H->rod_u) ) {
      return u3_none;
    }
    rod_u = u3to(u3a_road, rod_u->par_p);
  }
}

u3_weak
u3z_find_m(u3z_cid cid, c3_m fun, u3_noun one)
{
  u3_noun key = u3nc(fun, u3k(one));
  u3_weak val;
  val = u3z_find(cid, key);
  u3z(key);

  return val;
}

/* u3z_save(): save in memo cache. TRANSFER key; RETAIN val
*/
u3_noun
u3z_save(u3z_cid cid, u3_noun key, u3_noun val)
{
  u3h_put(_har_need(cid), key, u3k(val));
  u3z(key);
  return val;
}

/* u3z_save_m(): save in memo cache. Arguments retained.
*/
u3_noun
u3z_save_m(u3z_cid cid, c3_m fun, u3_noun one, u3_noun val)
{
  u3_noun key = u3nc(fun, u3k(one));
  u3h_put(_har_need(cid), key, u3k(val));
  u3z(key);
  return val;
}

/* u3z_save_m_sole(): save in memo cache, canonicalized. All but val is retained.
*/
u3_noun
u3z_save_m_sole(u3z_cid cid, c3_m fun, u3_noun one, u3_noun val)
{
  u3_noun key = u3nc(fun, u3k(one));
  if ( u3z_memo_toss != cid ) {
    key = u3m_sole_try(key);
    val = u3m_sole_home(val);
  }

  u3h_put(_har_need(cid), key, u3k(val));
  u3z(key);
  return val;
}

/* u3z_save_sole(): save in memo cache, canonicalized unless transient.
**                  TRANSFER key and val; produces val.
*/
u3_noun
u3z_save_sole(u3z_cid cid, u3_noun key, u3_noun val)
{
  if ( u3z_memo_toss != cid ) {
    key = u3m_sole_try(key);
    val = u3m_sole_home(val);
  }

  u3h_put(_har_need(cid), key, u3k(val));
  u3z(key);
  return val;
}

/* u3z_uniq(): uniquify with memo cache. XX not used.
*/
u3_noun
u3z_uniq(u3z_cid cid, u3_noun som)
{
  u3_noun key = u3nc(c3__uniq, u3k(som));
  u3_noun val = u3h_get(_har(u3R, cid), key);
  u3_noun pro;
  if ( u3_none != val ) {
    u3z(som);
    pro = val;
  }
  else {
    u3h_put(_har_need(cid), key, u3k(som));
    pro = som;
  }
  u3z(key);
  return pro;
}

/* u3z_reap(): promote memoization cache state.
*/
void
u3z_reap(u3z_cid cid, u3p(u3h_root) har_p)
{
  u3_assert(u3z_memo_toss != cid);

  u3h_uni(_har_need(cid), har_p);
  u3h_free(har_p);
}
