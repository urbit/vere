/// @file

#include "vortex.h"

#include "allocate.h"
#include "imprison.h"
#include "jets/k.h"
#include "jets/q.h"
#include "log.h"
#include "events.h"
#include "manage.h"
#include "nock.h"
#include "retrieve.h"
#include "trace.h"
#include "xtract.h"

#define _CVX_LOAD  4
#define _CVX_PEEK 22
#define _CVX_POKE 23
#define _CVX_WISH 10

u3v_home* u3v_Home;

/* u3v_life(): execute initial lifecycle, producing Arvo core.
*/
u3_noun
u3v_life(u3_noun eve)
{
  u3_noun lyf = u3nt(2, u3nc(0, 3), u3nc(0, 2));
  u3_noun gat = u3n_nock_on(eve, lyf);
  u3_noun cor = u3k(u3x_at(7, gat));

  u3z(gat);
  return cor;
}

/* u3v_boot(): evaluate boot sequence, making a kernel
*/
u3_weak
u3v_boot(u3_noun eve)
{
  c3_d len_d;
  {
    u3_noun len = u3qb_lent(eve);
    u3_assert( c3y == u3r_safe_chub(len, &len_d) );
    u3z(len);
  }

  {
    u3_noun pro = u3m_soft(0, u3v_life, eve);

    if ( u3_blip != u3h(pro) ) {
      u3_noun mot = u3h(pro);
      if ( _(u3a_is_cat(mot)) ) {
        c3_c mot_c[5] = {0};
        mot_c[0] = (mot >>  0) & 0xff;
        mot_c[1] = (mot >>  8) & 0xff;
        mot_c[2] = (mot >> 16) & 0xff;
        mot_c[3] = (mot >> 24) & 0xff;
        fprintf(stderr, "boot: bail: %%%s\r\n", mot_c);
      }
      else {
        fprintf(stderr, "boot: bail\r\n");
      }
      return pro;
    }

    u3z(u3A->roc);
    u3A->roc   = u3k(u3t(pro));
    u3A->eve_d = len_d;
    u3z(pro);
  }

  return u3_none;
}

/* _cv_lite(): load lightweight, core-only pill.
*/
static u3_noun
_cv_lite(u3_noun pil)
{
  u3_noun eve, pro;

  {
    u3_noun hed, tal;
    u3x_cell(pil, &hed, &tal);
    if ( !_(u3r_sing_c("ivory", hed)) ) {
      u3m_bail(c3__exit);
    }
    eve = tal;
  }

  u3l_log("lite: arvo formula %x", u3r_mug(pil));
  pro = u3v_life(u3k(eve));
  u3l_log("lite: core %x", u3r_mug(pro));

  u3z(pil);
  return pro;
}

/* u3v_Ivory_canon_t: canonicalize the ivory pill before a lite boot.
**   tests clear it to keep duplicates on the home road.
*/
c3_t u3v_Ivory_canon_t = 1;

/* u3v_boot_lite(): light bootstrap sequence, just making a kernel.
*/
c3_o
u3v_boot_lite(u3_noun pil)
{
  //  ensure zero-initialized kernel
  //
  u3A->roc = 0;

  //  canonicalize the pill here, on the home road, so that the boot's
  //  inner road finds its nouns as members, by pointer
  //
  if ( u3v_Ivory_canon_t ) {
    pil = u3m_sole_home(pil);
  }

  {
    u3_noun pro = u3m_soft(0, _cv_lite, pil);

    if ( u3_blip != u3h(pro) ) {
      u3z(pro);
      return c3n;
    }

    u3A->roc = u3k(u3t(pro));
    u3z(pro);
  }

  u3l_log("lite: final state %x", u3r_mug(u3A->roc));

  return c3y;
}

/* _cv_nock_wish(): call wish through hardcoded interface.
*/
static u3_noun
_cv_nock_wish(u3_noun txt)
{
  u3_noun fun, pro;

  fun = u3n_nock_on(u3k(u3A->roc), u3k(u3x_at(_CVX_WISH, u3A->roc)));
  pro = u3n_slam_on(fun, txt);

  return pro;
}

/* u3v_wish_w(): text expression with cache. with the input as a u3_noun.
*/
u3_noun
u3v_wish_w(u3_noun txt)
{
  u3t_event_trace("u3v_wish", 'b');
  u3_weak exp = u3kdb_get(u3k(u3A->yot), u3k(txt));

  if ( u3_none == exp ) {
    exp = _cv_nock_wish(u3k(txt));

    //  It's probably not a good idea to use u3v_wish()
    //  outside the top level... (as the result is uncached)
    //
    if ( u3R == &u3H->rod_u ) {
      u3A->yot = u3kdb_put(u3A->yot, u3k(txt), u3k(exp));
    }
  }

  u3t_event_trace("u3v_wish", 'e');

  u3z(txt);
  return exp;
}

/* u3v_wish(): text expression with cache.
*/
u3_noun
u3v_wish(const c3_c* str_c)
{
  u3t_event_trace("u3v_wish", 'b');
  u3_noun txt = u3i_string(str_c);
  u3_weak exp = u3kdb_get(u3k(u3A->yot), u3k(txt));

  if ( u3_none == exp ) {
    exp = _cv_nock_wish(u3k(txt));

    //  It's probably not a good idea to use u3v_wish()
    //  outside the top level... (as the result is uncached)
    //
    if ( u3R == &u3H->rod_u ) {
      u3A->yot = u3kdb_put(u3A->yot, u3k(txt), u3k(exp));
    }
  }

  u3t_event_trace("u3v_wish", 'e');

  u3z(txt);
  return exp;
}

/* u3v_wish_gate(): keep a later slam inside the kernel's +wish scope.
**  Leave the value cached by +wish untouched. The adapter copies only
**  the leading literal hint, and transfers its sample to the real gate.
*/
u3_noun
u3v_wish_gate(const c3_c* txt_c)
{
  u3_noun gat = u3v_wish(txt_c);
  if ( !U3_WILD_ONLY ) return gat;

  u3_noun wis = u3n_nock_on(u3k(u3A->roc), u3k(u3x_at(_CVX_WISH, u3A->roc)));
  u3_noun fol = u3h(wis), tag, op;
  while ( c3y == u3r_pq(fol, 11, &tag, &fol) ) {
    if ( (c3y == u3r_pq(tag, c3__wild, &op, NULL)) && (1 == op) ) {
      //  [11 tag 9 2 10 [6 0 6] 0 7]
      //
      u3_noun sam = u3nt(10, u3nt(6, 0, 6), u3nc(0, 7));
      u3_noun bat = u3nt(11, u3k(tag), u3nt(9, 2, sam));
      u3z(wis);
      return u3nt(bat, 0, gat);
    }
  }
  u3z(wis);
  return gat;
}

/* u3v_do(): use a kernel gate.
*/
u3_noun
u3v_do(const c3_c* txt_c, u3_noun sam)
{
  u3_noun gat = u3v_wish_gate(txt_c);
  u3_noun pro;

#if 0
  if ( &u3H->rod_u == u3R ) {
    pro = u3m_soft_slam(gat, sam);
  }
  else {
    pro = u3n_slam_on(gat, sam);
  }
#else
  pro = u3n_slam_on(gat, sam);
#endif

  return pro;
}

/* u3v_lily(): parse little atom.
*/
c3_o
u3v_lily(u3_noun fot, u3_noun txt, c3_l* tid_l)
{
  c3_w wad_w;
  u3_noun uco = u3dc("slaw", fot, u3k(txt));
  u3_noun p_uco, q_uco;

  if ( (c3n == u3r_cell(uco, &p_uco, &q_uco)) ||
       (u3_nul != p_uco) ||
       (c3n == u3r_safe_word(q_uco, &wad_w)) ||
       (wad_w & u3a_indirect_flag) )
  {
    c3_c* txt_c = u3r_string(txt);
    u3l_log("strange lily %s", txt_c);
    c3_free(txt_c);
    u3z(txt); u3z(uco);
    return c3n;
  }
  else {
    *tid_l = (c3_l)wad_w;
    u3z(txt); u3z(uco);
    return c3y;
  }
}

/* u3v_peek(): query the reck namespace (protected).
*/
u3_noun
u3v_peek(u3_noun sam)
{
  u3_noun fun = u3n_nock_on(u3k(u3A->roc), u3k(u3x_at(_CVX_PEEK, u3A->roc)));
  return u3n_slam_on(fun, sam);
}

/* u3v_soft_peek(): softly query the reck namespace.
*/
u3_noun
u3v_soft_peek(c3_w mil_w, u3_noun sam)
{
  u3_noun gon = u3m_soft(mil_w, u3v_peek, sam);
  u3_noun tag, dat;
  u3x_cell(gon, &tag, &dat);

  //  read failed, produce trace
  //
  //    NB, reads *should not* fail deterministically
  //
  if ( u3_blip != tag ) {
    return u3nc(c3n, gon);
  }

  //  read succeeded, produce result
  //
  {
    u3_noun pro = u3nc(c3y, u3k(dat));
    u3z(gon);
    return pro;
  }
}

/* u3v_poke(): compute a timestamped ovum.
*/
u3_noun
u3v_poke(u3_noun sam)
{
  u3_noun fun = u3n_nock_on(u3k(u3A->roc), u3k(u3x_at(_CVX_POKE, u3A->roc)));
  u3_noun pro;

  {
# ifdef  U3_MEMORY_DEBUG
    c3_w cod_w = u3a_lush(u3h(u3t(u3t(sam))));
# endif

    pro = u3n_slam_on(fun, sam);

# ifdef  U3_MEMORY_DEBUG
    u3a_lop(cod_w);
# endif
  }

  //  measurement: the new state's alignment with the old
  //
  if ( c3y == u3a_is_cell(pro) ) {
    u3e_measure_align(u3t(pro), u3A->roc);
    u3e_measure_effect(u3h(pro));
  }

  return pro;
}

/* u3v_poke_sure(): inject an event, saving new state if successful.
**
**   on success, home-road gains are still deferred (u3a_defer_open()):
**   the caller frees what it won't keep of [*pro], then calls
**   u3a_defer_close().
*/
c3_o
u3v_poke_sure(c3_w mil_w, u3_noun eve, u3_noun* pro)
{
  //  defer home-road gains from the product's take to the old state's
  //  release, so that the many that cancel are never written. the
  //  effects' gains on the state they point into cancel when the
  //  caller frees them, if the window is still open then
  //
  u3_noun gon = u3m_soft_with(mil_w, u3v_poke, eve, u3a_defer_open);
  u3_noun tag, dat;
  u3x_cell(gon, &tag, &dat);

  //  event failed, produce trace
  //
  if ( u3_blip != tag ) {
    *pro = gon;
    return c3n;
  }

  //  event succeeded, persist state and produce effects
  //
  {
    u3_noun vir, cor;
    u3x_cell(dat, &vir, &cor);

    c3_y pha_y = u3e_Phase;

    u3e_Phase = u3e_pha_roc_lose;
    u3z(u3A->roc);
    u3e_Phase = u3e_pha_roc_misc;
    u3A->roc = u3k(cor);
    u3A->eve_d++;

    *pro = u3k(vir);
    u3z(gon);
    u3e_Phase = pha_y;
    return c3y;
  }
}

/* u3v_tank(): dump single tank.
*/
void
u3v_tank(u3v_blew blu_u, c3_l tab_l, u3_noun tac)
{
  u3v_punt(blu_u, tab_l, u3nc(tac, u3_nul));
}

/* u3v_punt(): dump tank list.
*/
void
u3v_punt(u3v_blew blu_u, c3_l tab_l, u3_noun tac)
{
#if 0
  u3v_blew blu_u   = u3_term_get_blew(0);
#endif
  c3_h    col_h = blu_u.col_h;
  u3_noun cat   = tac;

  //  We are calling nock here, but hopefully need no protection.
  //
  while ( c3y == u3du(cat) ) {
    u3_noun wol = u3dc("wash", u3nc(tab_l, col_h), u3k(u3h(cat)));

    u3m_wall(wol);
    cat = u3t(cat);
  }
  u3z(tac);
}

/* u3v_sway(): print trace.
*/
void
u3v_sway(u3v_blew blu_u, c3_l tab_l, u3_noun tax)
{
  u3_noun mok = u3dc("mook", 2, tax);

  u3v_punt(blu_u, tab_l, u3k(u3t(mok)));
  u3z(mok);
}

/* u3v_mark(): mark arvo kernel.
*/
u3m_quac*
u3v_mark()
{
  u3v_arvo* arv_u = &(u3H->arv_u);

  u3m_quac** qua_u = c3_malloc(sizeof(*qua_u) * 3);

  qua_u[0] = c3_calloc(sizeof(*qua_u[0]));
  qua_u[0]->nam_c = strdup("kernel");
  qua_u[0]->siz_w = u3a_mark_noun(arv_u->roc) * sizeof(c3_w);

  qua_u[1] = c3_calloc(sizeof(*qua_u[2]));
  qua_u[1]->nam_c = strdup("wish cache");
  qua_u[1]->siz_w = u3a_mark_noun(arv_u->yot) * sizeof(c3_w);

  qua_u[2] = NULL;

  u3m_quac* tot_u = c3_malloc(sizeof(*tot_u));
  tot_u->nam_c = strdup("total arvo stuff");
  tot_u->siz_w = qua_u[0]->siz_w + qua_u[1]->siz_w;
  tot_u->qua_u = qua_u;

  return tot_u;
}

/* u3v_reclaim(): clear ad-hoc persistent caches to reclaim memory.
*/
void
u3v_reclaim(void)
{
  //  clear the u3v_wish cache
  //
  //    NB: this would leak if not on the home road
  //
  if ( &(u3H->rod_u) == u3R ) {
    u3z(u3A->yot);
    u3A->yot = u3_nul;
  }
}

/* u3v_rewrite_compact(): rewrite arvo kernel for compaction.
*/
void
u3v_rewrite_compact(void)
{
  //  XX fix these to correctly no-op on inner roads
  //
  u3a_relocate_noun(&(u3A->roc));
  u3a_relocate_noun(&(u3A->yot));
}
