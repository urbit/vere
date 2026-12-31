/// @file

#include "direct.h"

#include "allocate.h"
#include "hashtable.h"
#include "imprison.h"
#include "jets.h"
#include "jets/q.h"
#include "log.h"
#include "manage.h"
#include "nock-compile.h"
#include "nock.h"
#include "retrieve.h"
#include "serial.h"
#include "trace.h"
#include "vortex.h"
#include "xtract.h"

#define _CVX_LOAD  4
#define _CVX_PEEK 22
#define _CVX_POKE 23
#define _CVX_WISH 10

/*  The SKA core is an arvo-shaped core whose +poke is the arm at axis 23:
**
**    [%full sub=* fol=^]                 ->  [%ir bell straight new]
**    [%dire bell mono=?]                 ->  [%ir bell straight ~]
**    [%jets (list [ring need-ordered])]  ->  [%drop (list bell)]
**    [%fast reset=? regs]                ->  ~
**
**  %drop: the functions a change of the jets invalidated, which the core
**  has forgotten the compiled forms of, and vere drops the programs of:
**  a driver added, changed or removed, or a ring for a function the core
**  had seen without one.  Those only change here: a core registered at
**  runtime gives rings to new functions alone, as programs may be running.
**  Its +peek at /ver is its version, and its +load is a gate from a core
**  of any version to itself with that core's state.
**
**  regs: (list [path sock]), cores registered with %fast hints, a label
**  path and the template of the core's shape.  jets.c builds the same for
**  the cores u3n registers, and keeps them all in u3R->ska.tem_p; those
**  the core hasn't seen wait in u3R->ska.new and are fed to it before it
**  analyzes.  new: (list [path sock clue]), the registrations the analysis
**  made, parents first, with the clues of their hints: u3n registers the
**  cores from those, as compiled nock runs no %fast hint.
*/

/* _d_loob(): assert loobean.
*/
static inline c3_o
_d_loob(u3_noun som)
{
  if ( som > 1 ) {
    u3m_bail(c3__fail);
  }
  return som;
}

/* _d_rip(): head and tail of a cape.  RETAINS.
*/
static void
_d_rip(u3_noun cape, u3_noun* l, u3_noun* r)
{
  if ( c3y == u3ud(cape) ) {
    *l = *r = _d_loob(cape);
  }
  else {
    u3x_cell(cape, l, r);
  }
}

/* _d_huge(): does sock two nest under sock one?  RETAINS.
**            (everything known by one is also known by two)
*/
static c3_o
_d_huge(u3_noun cape_one, u3_noun data_one,
        u3_noun cape_two, u3_noun data_two)
{
#ifdef U3NC_STAT
  u3nc_Stat.hug_d++;
  if ( (c3y == u3r_sing(cape_one, cape_two)) && (data_one != data_two) ) {
    c3_o ret_o;
#  ifdef __x86_64__
    c3_d tsc_d = __builtin_ia32_rdtsc();
#  endif
    u3nc_Stat.hus_d++;
    ret_o = u3r_sing(data_one, data_two);
#  ifdef __x86_64__
    u3nc_Stat.hus_c += __builtin_ia32_rdtsc() - tsc_d;
#  endif
    if ( c3y == ret_o ) {
      return c3y;
    }
  }
  else
#endif
  if (  (c3y == u3r_sing(cape_one, cape_two))
     && (c3y == u3r_sing(data_one, data_two)) )
  {
    return c3y;
  }

  if ( c3y == u3ud(data_one) ) {
    if ( c3n == _d_loob(cape_one) ) {
      return c3y;
    }
    return c3a(u3ud(cape_two),
           c3a(_d_loob(cape_two),
               u3r_sing(data_one, data_two)));
  }

  u3_assert( c3n != cape_one );

  if ( c3y == u3ud(data_two) ) {
    _d_loob(cape_two);
    return c3n;
  }

  {
    u3_noun lope, rope, loop, roop;
    u3_noun l_one, r_one, l_two, r_two;

    u3x_cell(data_one, &l_one, &r_one);
    u3x_cell(data_two, &l_two, &r_two);
    _d_rip(cape_one, &lope, &rope);
    _d_rip(cape_two, &loop, &roop);
    //  XX manual stack?
    //
    //  holding uncounted references for one side while comparing nouns
    //  in the other should be fine because the fact that both sides make a cell
    //  is reflected in the refcounts
    return c3a(_d_huge(lope, l_one, loop, l_two),
               _d_huge(rope, r_one, roop, r_two));
  }
}

/* _d_huge_las(): does sub nest under the sock [cape data], given las, a
**   noun that nested under it before, or u3_none?  A part of sub that is
**   the very same noun as the part of las at its axis nests too, so it is
**   neither walked nor compared: only the parts that changed since las
**   are checked, and an equal copy is compared once, when it first comes.
**   RETAINS.
*/
static c3_o
_d_huge_las(u3_noun cape, u3_noun data, u3_noun sub, u3_weak las)
{
  while ( 1 ) {
    if ( sub == las ) {
      return c3y;
    }
#ifdef U3NC_STAT
    u3nc_Stat.hug_d++;
#endif
    if ( c3y == u3ud(cape) ) {
      c3_o ret_o;

      if ( c3n == _d_loob(cape) ) {
        return c3y;
      }
#ifdef U3NC_STAT
      if ( data != sub ) {
#  ifdef __x86_64__
        c3_d tsc_d = __builtin_ia32_rdtsc();
#  endif
        u3nc_Stat.hus_d++;
        ret_o = u3r_sing(data, sub);
#  ifdef __x86_64__
        u3nc_Stat.hus_c += __builtin_ia32_rdtsc() - tsc_d;
#  endif
        return ret_o;
      }
#endif
      ret_o = u3r_sing(data, sub);
      return ret_o;
    }

    if ( c3n == u3du(sub) ) {
      return c3n;
    }

    {
      u3_noun dh, dt;
      u3_weak lh = u3_none, lt = u3_none;

      u3x_cell(data, &dh, &dt);
      if ( (u3_none != las) && (c3y == u3du(las)) ) {
        lh = u3h(las);
        lt = u3t(las);
      }
      if ( c3n == _d_huge_las(u3h(cape), dh, u3h(sub), lh) ) {
        return c3n;
      }
      cape = u3t(cape);
      data = dt;
      sub  = u3t(sub);
      las  = lt;
    }
  }
}

/* u3d_fits_las(): does sub nest under the sock of the entry i, [sock *],
**   given las, a noun that did?  RETAINS.
*/
/* _d_huge_new(): does sub nest under the sock [cape data], nothing
**   known of it?  A cell of sub that something else holds too may come
**   again under the same part of a sock, with another subject of the
**   event: what was found of it is remembered (u3nc_see()) and not walked
**   again.  dep_w: how many such cells this one is under by their tails,
**   which is as deep as this goes for them.  RETAINS.
*/
static c3_o
_d_huge_new(u3_noun cape, u3_noun data, u3_noun sub, c3_w dep_w)
{
  while ( 1 ) {
#ifdef U3NC_STAT
    u3nc_Stat.hug_d++;
#endif
    if ( c3y == u3ud(cape) ) {
      return ( c3n == _d_loob(cape) ) ? c3y : u3r_sing(data, sub);
    }
    if ( c3n == u3du(sub) ) {
      return c3n;
    }

    {
      u3_noun dh, dt;
      c3_t    sha_t = (dep_w < 64)
                   && (((u3a_noun*)u3a_to_ptr(sub))->use_w > 1);

      if ( sha_t && u3nc_seen(cape, data, sub) ) {
        return c3y;
      }
      u3x_cell(data, &dh, &dt);

      if ( c3n == _d_huge_new(u3h(cape), dh, u3h(sub), 0) ) {
        return c3n;
      }
      if ( sha_t ) {
        if ( c3n == _d_huge_new(u3t(cape), dt, u3t(sub), dep_w + 1) ) {
          return c3n;
        }
        u3nc_see(cape, data, sub);
        return c3y;
      }
      cape = u3t(cape);
      data = dt;
      sub  = u3t(sub);
    }
  }
}

/* _d_sot(): what a subject has at the places of a cape, for _d_sat():
**   0 where the cape has no place; 1 at a place where sub has no noun (an
**   atom is above it); [2 noun] at a place where it has one; [3 l r] above
**   places.  0 if there is no place at all.  sub may be u3_none.
**
**   A cape is a noun with shared parts, and this walks it as a tree:
**   *bud_w is how many cells of it are still walked.  Below that, a part
**   of the cape counts as one place: the subject must have the noun
**   that sub has there, or none where sub has none, which asks no less.
**   RETAINS.
*/
static u3_noun
_d_sot(u3_noun cape, u3_weak sub, c3_w* bud_w)
{
  if ( c3y == u3ud(cape) ) {
    if ( c3n == _d_loob(cape) ) {
      return 0;
    }
    return ( u3_none == sub ) ? 1 : u3nc(2, u3k(sub));
  }
  if ( 0 == *bud_w ) {
    return ( u3_none == sub ) ? 1 : u3nc(2, u3k(sub));
  }
  (*bud_w)--;
  {
    c3_t    cel_t = (u3_none != sub) && (c3y == u3du(sub));
    u3_noun l = _d_sot(u3h(cape), cel_t ? u3h(sub) : u3_none, bud_w);
    u3_noun r = _d_sot(u3t(cape), cel_t ? u3t(sub) : u3_none, bud_w);

    return ( (0 == l) && (0 == r) ) ? 0 : u3nt(3, l, r);
  }
}

/* _d_sat(): does sub know no more than the subject of sot (_d_sot()) at
**           its places?  It has no noun at a place, or the noun that the
**           other has there.  RETAINS.
*/
static c3_o
_d_sat(u3_noun sot, u3_noun sub)
{
  while ( c3y == u3du(sot) ) {
    if ( 2 == u3h(sot) ) {
      return u3r_sing(u3t(sot), sub);
    }
    if ( c3n == u3du(sub) ) {
      return c3y;
    }
    if ( c3n == _d_sat(u3h(u3t(sot)), u3h(sub)) ) {
      return c3n;
    }
    sot = u3t(u3t(sot));
    sub = u3t(sub);
  }
  return __(0 == sot);
}

/* _d_seek(): the second condition of the library's +git, for an entry i,
**   [sock fol program] or [sock fol program sot].  The function of the
**   entry sought formulas at the places of sot (.seek of its datum) and
**   made indirect calls of them; sot has what its own subject had there
**   (u3d_full()).  A subject that knows more there, a cell where that one
**   had an atom, or another noun, is not the entry's: the library may
**   give it a function with a direct call.  RETAINS.
*/
static inline c3_o
_d_seek(u3_noun i, u3_noun sub)
{
  u3_noun pog = u3t(u3t(i));

  return ( c3n == u3du(pog) ) ? c3y : _d_sat(u3t(pog), sub);
}

c3_o
u3d_fits_las(u3_noun i, u3_noun sub, u3_noun las)
{
  if ( c3n == _d_seek(i, sub) ) {
    return c3n;
  }
  if ( u3_none == las ) {
    return _d_huge_new(u3h(u3h(i)), u3t(u3h(i)), sub, 0);
  }
  return _d_huge_las(u3h(u3h(i)), u3t(u3h(i)), sub, las);
}

/* u3d_fits_con(): does sub, a cell [h s c], nest under the sock of the
**   entry i, [sock *], given that c is the very noun a subject that did
**   had there?  Only h and s are checked.  RETAINS.
*/
c3_o
u3d_fits_con(u3_noun i, u3_noun sub)
{
  u3_noun cape = u3h(u3h(i)), data = u3t(u3h(i));
  u3_noun tal  = u3t(sub);
  u3_noun cat, dat;

  if ( c3n == _d_seek(i, sub) ) {
    return c3n;
  }
  if ( c3y == u3ud(cape) ) {
    return ( c3n == _d_loob(cape) ) ? c3y : u3r_sing(data, sub);
  }

  if ( c3n == _d_huge_las(u3h(cape), u3h(data), u3h(sub), u3_none) ) {
    return c3n;
  }

  cat = u3t(cape);
  dat = u3t(data);

  if ( c3y == u3ud(cat) ) {
    return ( c3n == _d_loob(cat) ) ? c3y : u3r_sing(dat, tal);
  }

  return _d_huge_las(u3h(cat), u3h(dat), u3h(tal), u3_none);
}

/* u3d_match(): find the most specific [sock *] in `lis` whose sock
**              matches sub.  RETAINS.  Produces u3_none if none do.
*/
u3_weak
u3d_match(u3_noun sub, u3_noun lis)
{
  u3_weak pro = u3_none;
  u3_noun cape_max = 0, data_max = 0;
  u3_noun i, cape_i, data_i;

  while ( u3_nul != lis ) {
    u3x_cell(lis, &i, &lis);
    cape_i = u3h(u3h(i));
    data_i = u3t(u3h(i));

    //  not _d_huge(), which would walk a part that sub holds in many places
    //  once for each path to it
    //
    if (  (c3n == _d_seek(i, sub))
       || (c3n == _d_huge_new(cape_i, data_i, sub, 0)) )
    {
      continue;
    }

    if (  (u3_none == pro)
       || (c3y == _d_huge(cape_max, data_max, cape_i, data_i)) )
    {
      pro      = i;
      cape_max = cape_i;
      data_max = data_i;
    }
  }

  return pro;
}

/* _d_slog(): print a list of tanks.  RETAINS.
*/
static void
_d_slog(u3_noun tan)
{
  for ( ; u3_nul != tan; tan = u3t(tan) ) {
    u3t_slog(u3nc(0, u3k(u3h(tan))));
  }
}

/* _d_ver_d: commits of a core state that changes what the core knows: of
**           every poke but %dire, whose changes are caches.  A poke made
**           from inside another one (the core running its own code
**           compiled, see u3a_flag_ska) commits into the junior road of the
**           outer poke, whose product, computed from the state before,
**           would undo it on return: the outer poke then runs again, on the
**           new state.
*/
static c3_d _d_ver_d;

/* _d_poke(): poke the SKA core, rebails.
*/
static u3_noun
_d_poke(u3_noun ovo)
{
  u3_noun gat, pro, res;

  u3_assert( u3_nul != u3R->ska.cor );

  c3_m    tag_m = u3h(ovo);
  c3_d    beg_d = u3t_trace_time();
  c3_c    tag_c[5] = {0};
  c3_w    try_w = 0;

  memcpy(tag_c, &tag_m, 4);
  if ( getenv("U3NC_VERBOSE") ) {
    u3l_log("ska: poke %%%s: start, ovum mug %08x", tag_c, u3r_mug(u3t(ovo)));
  }

  while ( 1 ) {
    c3_d ver_d = _d_ver_d;
    c3_w fag_w = u3R->how.fag_w;
    c3_w dep_w = u3a_ska_depth(fag_w);

    //  the core runs one poke deeper, see u3a_flag_ska
    //
    u3R->how.fag_w = (fag_w & ~u3a_flag_ska)
                   | ((( dep_w < 3 ) ? (dep_w + 1) : 3)
                      << c3_tz_w((c3_w)u3a_flag_ska1));
    gat = u3n_nock_on(u3k(u3R->ska.cor), u3nt(9, _CVX_POKE, u3nc(0, 1)));
    pro = u3n_slam_et(u3_nul, gat, u3k(ovo));
    u3R->how.fag_w = (u3R->how.fag_w & ~u3a_flag_ska)
                   | (fag_w & u3a_flag_ska);

    if ( 0 != u3h(pro) ) {
      u3l_log("ska: poke failed: %%%" PRIc3_w ", %" PRIc3_w " frames", u3h(pro),
              ( 2 == u3h(pro) ) ? u3qb_lent(u3t(pro)) : 0);

      //  the trace of a crash, rendered
      //
      if ( 2 == u3h(pro) ) {
        u3_noun tan = u3t_mook(u3k(u3t(pro)));

        _d_slog(tan);
        u3z(tan);
      }

      u3z(pro);
      u3z(ovo);
      return u3m_bail(c3__fail);
    }

    if ( ver_d == _d_ver_d ) {
      break;
    }

    //  a poke made from inside this one changed the state it ran on
    //
    try_w++;
    if ( getenv("U3NC_VERBOSE") ) {
      u3l_log("ska: poke %%%s: the state changed underneath, again (%"
              PRIc3_w ")", tag_c, try_w);
    }
    u3z(pro);
  }

  u3z(ovo);
  res = u3k(u3h(u3t(pro)));

  if ( getenv("U3NC_VERBOSE") ) {
    u3l_log("ska: poke %%%s: %" PRIu64 " us", tag_c,
            u3t_trace_time() - beg_d);
  }

  u3z(u3R->ska.cor);
  u3R->ska.cor = u3k(u3t(u3t(pro)));
  u3z(pro);

  if ( c3__dire != tag_m ) {
    _d_ver_d++;
  }

  return res;
}

/* _d_fast(): feed registrations to the core, in place of what it has if
**            res_o.  TRANSFERS lis.
*/
static void
_d_fast(c3_o res_o, u3_noun lis)
{
  u3z(_d_poke(u3nt(c3__fast, res_o, lis)));
}

/* _d_flush(): feed the core the registrations it hasn't seen.
*/
static void
_d_flush(void)
{
  u3_noun lis = u3R->ska.new;

  if ( u3_nul != lis ) {
    u3R->ska.new = u3_nul;
    _d_fast(c3n, lis);
  }
}

/* _d_ir(): unpack [%ir bell straight new], registering the cores the
**          analysis registered: for SKA, by their [path sock]; for u3n,
**          by their clues through u3j_mine(), which locates the data of
**          a template as it would the core.
*/
static u3_noun
_d_ir(u3_noun pro, u3_noun* bell)
{
  u3_noun tag, bel, ir, new, pax, tem, clu;

  u3x_qual(pro, &tag, &bel, &ir, &new);

  if ( c3__ir != tag ) {
    u3m_bail(c3__fail);
  }

  if ( bell ) {
    *bell = u3k(bel);
  }

  for ( ; u3_nul != new; new = u3t(new) ) {
    u3x_trel(u3h(new), &pax, &tem, &clu);
    u3j_ska_put(u3nc(u3k(pax), u3k(tem)), c3n);
    u3j_mine(u3k(clu), u3k(u3t(tem)));
  }

  u3k(ir);
  u3z(pro);
  return ir;
}

/* _d_shape(): $need-ordered from flat axis array, assumes the array is depth-
**             first-ordered. Consumes the array. Assumes that the shape never
**             includes %both case.
*/
static u3_noun
_d_shape(c3_l* axe_l, c3_w len_w)
{
  c3_w piv_w = 0, i_w;

  if ( 0 == len_w ) {
    return u3nc(c3__none, u3_nul);
  }
  if ( (1 == len_w) && (1 == axe_l[0]) ) {
    return u3nc(c3__this, u3_nul);
  }

  while ( (piv_w < len_w) && (2 == u3x_cap(axe_l[piv_w])) ) {
    axe_l[piv_w] = u3x_mas(axe_l[piv_w]);
    piv_w++;
  }
  for ( i_w = piv_w; i_w < len_w; i_w++ ) {
    axe_l[i_w] = u3x_mas(axe_l[i_w]);
  }

  return u3nc(_d_shape(axe_l, piv_w),
              _d_shape(axe_l + piv_w, len_w - piv_w));
}

/* _d_rings_cb(): collect [ring need-ordered] of one jet arm that has an
**                array driver and is on.
*/
static void
_d_rings_cb(u3_noun kev, void* ptr_v)
{
  u3_noun*        lis = ptr_v;
  u3j_harm*       ham_u;
  const u3u_harm* arm_u;

  u3j_ring(u3h(kev), &ham_u, &arm_u);

  if ( arm_u ) {
    //  XX VLA. Assumes sane number of arguments in the driver
    c3_l axe_l[arm_u->len_w];

    memcpy(axe_l, arm_u->axe_l, sizeof(axe_l));
    *lis = u3nc(u3nc(u3k(u3h(kev)), _d_shape(axe_l, arm_u->len_w)), *lis);
  }
}

/* _d_rings(): (list [ring need-ordered]) of all array-jetted arms.
*/
static u3_noun
_d_rings(void)
{
  u3_noun lis = u3_nul;
  u3h_walk_with(u3H->rod_u.ska.pax_p, _d_rings_cb, &lis);
  return lis;
}

/* _d_version(): the version of a core.  RETAINS.
*/
static u3_noun
_d_version(u3_noun cor)
{
  u3_noun gat = u3n_nock_on(u3k(cor), u3nt(9, _CVX_PEEK, u3nc(0, 1)));
  u3_noun pro = u3n_slam_on(gat, u3nc(c3__ver, u3_nul));
  u3_noun ver = u3k(u3t(u3t(pro)));

  u3z(pro);
  return ver;
}

/* _d_state(): the state of a core, which its +peek gives at /state; u3_none
**             if it gives none there.  RETAINS.
*/
static u3_weak
_d_state(u3_noun cor)
{
  u3_noun gat = u3n_nock_on(u3k(cor), u3nt(9, _CVX_PEEK, u3nc(0, 1)));
  u3_noun pro = u3n_slam_on(gat, u3nc(u3i_string("state"), u3_nul));
  u3_weak sat = (u3_nul == pro) ? u3_none : u3k(u3t(u3t(pro)));

  u3z(pro);
  return sat;
}

/* _d_load(): the core of a jammed steel pill [%steel nok trap ~], if none is
**            installed; if one is, ~ if it is of the pill's version, else the
**            pill's +load of its state, or the pill's core as it is if the
**            installed one gives no state (_d_Anew says so: the core then
**            wants the registrations).  All on the junior road: the pill is
**            cued here and hash-consed, so that the kernel of the core is the
**            one the cold state has batteries of, for jet lookups not to
**            compare them whole, and a pill that isn't kept costs the home
**            road nothing.  RETAINS.
*/
static c3_t _d_Anew = 0;

static u3_noun
_d_load(u3_atom pil)
{
  u3_noun old   = u3R->ska.cor;
  u3_noun steel = u3m_sole_try(u3s_cue_atom(pil));
  u3_noun tag, nok, trap, nul, cor, ver, ole;
  u3_weak sat;

  u3x_qual(steel, &tag, &nok, &trap, &nul);

  if ( (c3n == u3r_sing_c("steel", tag)) || (u3_nul != nul) ) {
    u3m_bail(c3__fail);
  }

  cor = u3n_nock_on(u3nc(u3k(trap), u3_nul), u3k(nok));
  u3z(steel);

  if ( u3_nul == old ) {
    return cor;
  }

  ver = _d_version(cor);
  ole = _d_version(old);

  if ( c3y == u3r_sing(ver, ole) ) {
    u3z(cor);
    return u3_nul;
  }

  u3l_log("ska: loading the core of version %" PRIc3_w " into version %"
          PRIc3_w, ole, ver);

  sat = _d_state(old);

  if ( u3_none == sat ) {
    u3l_log("ska: the installed core gives no state: the pill's core as it is");
    _d_Anew = 1;
    return cor;
  }

  return u3n_slam_on(u3n_nock_on(cor, u3nt(9, _CVX_LOAD, u3nc(0, 1))), sat);
}

/* u3d_boot(): bring the SKA core up to a jammed steel pill: install it if
**             there is no core; if the pill's version is not the installed
**             core's, replace the core by the pill's +load of its state and
**             drop all programs; then u3d_hot().  The empty pill, (jam 0), is
**             a binary without SKA: no core, and one a previous binary
**             installed goes, with its programs.  TRANSFERS.
*/
void
u3d_boot(u3_atom pil)
{
  c3_o    nuu_o;
  u3_noun pro;

  if ( 2 == pil ) {
    if ( u3_nul != u3R->ska.cor ) {
      u3l_log("ska: no core in this binary, dropping the installed one");
      u3z(u3R->ska.cor);
      u3R->ska.cor = u3_nul;
      u3z(u3R->ska.new);
      u3R->ska.new = u3_nul;
      u3nc_reclaim();
    }
    return;
  }

  nuu_o   = __(u3_nul == u3R->ska.cor);
  _d_Anew = 0;
  pro     = u3m_soft(0, _d_load, pil);

  if ( 0 != u3h(pro) ) {
    u3l_log("ska: boot failed: %%%s", u3r_string(u3h(pro)));
    _d_slog(u3t(pro));
    u3m_bail(c3__fail);
  }

  if ( u3_nul != u3t(pro) ) {
    u3z(u3R->ska.cor);
    u3R->ska.cor = u3k(u3t(pro));

    if ( c3n == nuu_o ) {
      u3nc_reclaim();
    }
  }

  u3z(pro);

  u3d_hot();

  if ( (c3y == nuu_o) || _d_Anew ) {
    u3d_cold();
  }
}

/* u3d_drop(): forget the core with all it has analyzed, and every program:
**             what the hints keep on the loom goes when memory is short (an
**             event out of memory, the thresholds of mars) or the kernel is
**             replaced, as the other caches do.  On the home road, with
**             nothing running.  Until u3d_boot() installs the core anew
**             (u3d_Gone says it should) every hint is left to u3n.
**             Produces whether there was a core.
*/
c3_t u3d_Gone = 0;

c3_t
u3d_drop(void)
{
  if ( (u3_nul == u3R->ska.cor) || (&(u3H->rod_u) != u3R) ) {
    return 0;
  }

  u3l_log("ska: the analysis of the core and the programs go");
  u3z(u3R->ska.cor);
  u3R->ska.cor = u3_nul;
  u3z(u3R->ska.new);
  u3R->ska.new = u3_nul;
  u3nc_reclaim();
  u3d_Gone = 1;
  return 1;
}

/* _d_jets(): feed the core the jet drivers lis, and drop the programs of
**            the functions a change in them invalidates.  TRANSFERS.
*/
static void
_d_jets(u3_noun lis)
{
  u3_noun pro, tag, bes;

  u3l_log("ska: %" PRIc3_w " jetted arms", u3qb_lent(lis));

  _d_flush();
  pro = _d_poke(u3nc(c3__jets, lis));
  u3x_cell(pro, &tag, &bes);

  if ( c3__drop != tag ) {
    u3m_bail(c3__fail);
  }

  if ( u3_nul != bes ) {
    u3l_log("ska: the jets changed: dropping %" PRIc3_w " functions",
            u3qb_lent(bes));
    u3nc_drop(bes);
  }

  u3z(pro);
}

/* u3d_hot(): feed the core the jet drivers there are, and drop the programs
**            of the functions a change in them invalidates.  The trust of
**            an arm (its ice flag) is no concern of the core's, nor does
**            a change of it drop programs: a call compiled checked reads
**            the flags as it runs, and one compiled trusting keeps
**            trusting (_nc_kind()).
*/
void
u3d_hot(void)
{
  _d_jets(_d_rings());
}

/* _d_tem_cb(): collect the registrations of a battery.
*/
static void
_d_tem_cb(u3_noun kev, void* ptr_v)
{
  u3_noun* lis = ptr_v;
  u3_noun  i;

  for ( i = u3t(kev); u3_nul != i; i = u3t(i) ) {
    *lis = u3nc(u3k(u3h(i)), *lis);
  }
}

/* u3d_cold(): feed the core every registration there is, in place of
**             those it has: after installing a core.
*/
void
u3d_cold(void)
{
  u3a_road* rod_u;
  u3_noun   lis = u3_nul;

  for ( rod_u = u3R; rod_u; rod_u = u3tn(u3a_road, rod_u->par_p) ) {
    u3h_walk_with(rod_u->ska.tem_p, _d_tem_cb, &lis);
  }

  u3l_log("ska: %" PRIc3_w " registered cores", u3qb_lent(lis));
  u3z(u3R->ska.new);
  u3R->ska.new = u3_nul;
  _d_fast(c3y, lis);
}

/* _d_seek_axe: where the state of the core, as its +peek gives it at
**   /state, has .seek of +long-ska: (map bell cape), for a compiled
**   function the places of its subject where it sought a formula and
**   called it indirectly.  [%0 long-ska jets-hot cache], and .seek the
**   last of the seven parts of long-ska: of the library of the pill in
**   pkg/vere/steel, to follow it.  _test_ent_seek() fails if it is not
**   there.
*/
#define _d_seek_axe  447

/* _d_sought(): .seek of the function of a bell, from the state of the
**              installed core; c3n, no place, if the state has none for
**              it.  RETAINS.
*/
static u3_noun
_d_sought(u3_noun bell)
{
  u3_weak sat = _d_state(u3R->ska.cor);
  u3_noun pro = c3n;

  if ( u3_none != sat ) {
    u3_weak map = u3r_at(_d_seek_axe, sat);

    if ( u3_none != map ) {
      u3_noun got = u3qdb_get(map, bell);

      if ( u3_nul != got ) {
        pro = u3k(u3t(got));
      }
      u3z(got);
    }
    u3z(sat);
  }
  return pro;
}

/* u3d_full(): compile [sub fol] as a unary function of its whole
**             subject.  RETAINS sub and fol.  Produces the IR and,
**             in *bell, the [sock formula] identity of the function;
**             in *sot, what sub has at the places where the function
**             sought a formula for an indirect call (_d_sot() of its
**             .seek), or 0 if it sought none.
*/
u3_noun
u3d_full(u3_noun sub, u3_noun fol, u3_noun* bell, u3_noun* sot)
{
  u3_noun ir, seek;
  c3_w    bud_w = 256;

  _d_flush();
  ir   = _d_ir(_d_poke(u3nt(c3__full, u3k(sub), u3k(fol))), bell);
  seek = _d_sought(*bell);
  *sot = _d_sot(seek, sub, &bud_w);
  u3z(seek);
  return ir;
}

/* u3d_dire(): compile a bell [sock formula] as a function of the
**             parts of its subject that it uses.  RETAINS. Assumes that the
**             analysis of its transitive caller was already done (how else
**             would we get the bell?)
*/
u3_noun
u3d_dire(u3_noun bell, c3_o mon_o)
{
  _d_flush();
  return _d_ir(_d_poke(u3nt(c3__dire, u3k(bell), mon_o)), 0);
}
