/// @file
///
/// Pack into a new image. The loom is only read: seek and the trace
/// build off-loom tables, and the emitter writes the packed heap to a
/// file, with new page records, directory and road.
///
///   seek:   the forwarding tables of u3a_Gack, as _pack_seek() builds
///           them, from the directory and the chunk-page records. the
///           allocator's own chunks (records kept apart from their
///           pages, page free-list entries) and its directory are left
///           out. layout as in place: address order, a partial chunk
///           page's chunks poured into the previous partial page of
///           its class.
///   trace:  from the roots, a type for each chunk that holds pointers
///           (cell, hashtable node or root, bucket), in two bits per
///           minimum chunk. nothing is stored to the loom.
///   emit:   the new pages, whole and in order: a page's chunks copied
///           from its source page (and, into the room a partial page
///           has, from the partial pages of its class that follow),
///           the pointers in each typed chunk relocated. records kept
///           apart go to pages of their own after the data, then the
///           directory; the road's struct last.
///
/// Included by allocate.c after palloc.c, whose statics it uses.

#define _PI_CELL  1
#define _PI_NODE  2   //  hashtable node, or root (see rot_p)
#define _PI_BUCK  3

#define _PI_BAT   256                              //  pages to a write
#define _PI_BIG   16                               //  pages written from the loom
#define _PI_ROT   32
#define _PI_PW    (((c3_w)1) << u3a_page)
#define _PI_PB    ((c3_z)_PI_PW * sizeof(c3_w))
#define _PI_TOP   (((c3_w)1) << (u3a_word_bits-1))  //  partial, in u3a_Gack.buf_w

static struct {
  c3_y*    typ_y;                //  chunk types
  u3_post  rot_p[_PI_ROT];       //  hashtable roots
  c3_w     rot_w;
  c3_o     ok_o;                 //  the trace had room, and no write failed
  c3_i     fid_i;                //  new image
  c3_w     bas_w;                //  loom page of heap page 0
  c3_w*    del_w;                //  by loom page: a post's move, or 1
  c3_w*    sta_w;                //  staging: a run of new pages
  c3_w     sac_w;                //  its capacity
  c3_w     sat_w;                //  its first page
  c3_w     sal_w;                //  pages in it
  u3_post* dir_p;                //  new directory
  c3_w     dic_w;                //  its capacity
  c3_w     nex_w;                //  next new page after the data
  struct {                       //  by class:
    c3_w*   buf_w;               //    open page of records, or 0
    c3_w    pag_w;               //    its new page
    c3_w    fre_w;               //    slots free in it
    u3_post wee_p;               //    record of the partial data page
  } rec_u[u3a_crag_no];
} _pi_u;

/* types
*/
static inline c3_y
_pi_type(u3_post som_p)
{
  c3_w uni_w = som_p >> u3a_min_log;
  return (_pi_u.typ_y[uni_w >> 2] >> ((uni_w & 3) << 1)) & 3;
}

static inline void
_pi_type_set(u3_post som_p, c3_y typ_y)
{
  c3_w uni_w = som_p >> u3a_min_log;
  _pi_u.typ_y[uni_w >> 2] |= (c3_y)(typ_y << ((uni_w & 3) << 1));
}

static inline c3_t
_pi_is_root(u3_post som_p)
{
  for ( c3_w i_w = 0; i_w < _pi_u.rot_w; i_w++ ) {
    if ( som_p == _pi_u.rot_p[i_w] ) return 1;
  }
  return 0;
}

/* seek
*/
/* _pi_rag(): the seek record of chunk page [pag_w].
**
**   NB: [dir_p] in it is the next partial page of the class, or 0
*/
static inline _ca_prag*
_pi_rag(c3_w pag_w)
{
  return (void*)(u3a_Gack.buf_w + (u3a_Gack.buf_w[pag_w] & ~_PI_TOP));
}

static inline c3_t
_pi_kept(c3_w pag_w)
{
  return 1 & (u3a_Gack.pap_w[pag_w >> u3a_word_bits_log]
              >> (pag_w & (u3a_word_bits-1)));
}

/* _pi_excl(): leave the chunk at [som_p] out.
*/
static void
_pi_excl(u3_post som_p)
{
  c3_w pag_w = post_to_page(som_p);

  u3_assert( pag_w < HEAP.len_w );
  u3_assert( u3a_Gack.buf_w[pag_w] & _PI_TOP );

  {
    _ca_prag* rag_u = _pi_rag(pag_w);
    c3_h*     hap_h = &(rag_u->mar_h[u3a_Hunk[rag_u->log_s - u3a_min_log].map_s]);
    c3_w      pos_w = (som_p & (_PI_PW - 1)) >> rag_u->log_s;

    u3_assert( hap_h[pos_w >> 5] & (((c3_h)1) << (pos_w & 31)) );
    hap_h[pos_w >> 5] &= ~(((c3_h)1) << (pos_w & 31));
  }
}

static void
_pi_seek(void)
{
  u3p(u3a_crag)* dir_u = u3to(u3p(u3a_crag), HEAP.pag_p);
  c3_w len_w = HEAP.len_w;
  c3_w pag_w;

  //  a record for every chunk page, with its map of allocated chunks
  //
  for ( pag_w = 0; pag_w < len_w; pag_w++ ) {
    u3_post dir_p = dir_u[pag_w];

    if ( u3a_rest_pg >= dir_p ) {
      u3a_Gack.buf_w[pag_w] = dir_p;
    }
    else {
      u3a_crag* pag_u = u3to(u3a_crag, dir_p);
      const u3a_hunk_dose* hun_u = &(u3a_Hunk[pag_u->log_s - u3a_min_log]);
      c3_w      off_w = u3a_Gack.len_w;
      _ca_prag* rag_u = u3a_pack_alloc(c3_wiseof(_ca_prag) + (3 * hun_u->map_s));
      c3_h*     hap_h = &(rag_u->mar_h[hun_u->map_s]);

      u3_assert( pag_u->pag_w == pag_w );

      memset(rag_u, 0, sizeof(*rag_u) + ((c3_z)hun_u->map_s << 2));
      rag_u->log_s = pag_u->log_s;

      for ( c3_w i_w = 0; i_w < hun_u->map_s; i_w++ ) {
        hap_h[i_w] = ~(pag_u->map_h[i_w]);
      }
      if ( hun_u->tot_s < 32 ) {
        hap_h[0] &= (((c3_h)1) << hun_u->tot_s) - 1;
      }

      u3a_Gack.buf_w[pag_w] = off_w | _PI_TOP;
    }
  }

  //  the directory's pages are not copied
  //
  pag_w = post_to_page(HEAP.pag_p);
  u3_assert( u3a_head_pg == u3a_Gack.buf_w[pag_w] );
  do {
    u3a_Gack.buf_w[pag_w++] = u3a_free_pg;
  }
  while ( (pag_w < len_w) && (u3a_rest_pg == u3a_Gack.buf_w[pag_w]) );

  //  nor are the allocator's chunks: records kept apart from their
  //  pages, and the page free list
  //
  for ( pag_w = 0; pag_w < len_w; pag_w++ ) {
    if ( (u3a_rest_pg < dir_u[pag_w]) && (dir_u[pag_w] != page_to_post(pag_w)) ) {
      _pi_excl(dir_u[pag_w]);
    }
  }

  for ( u3_post fre_p = HEAP.fre_p; fre_p; fre_p = u3to(u3a_dell, fre_p)->nex_p ) {
    _pi_excl(fre_p);
  }

  if ( HEAP.cac_p ) {
    _pi_excl(HEAP.cac_p);
  }

  //  layout: pages kept in address order; a partial chunk page pours its
  //  chunks into the previous partial page of its class
  //  (as _pack_seek_hunks())
  //
  {
    struct {
      _ca_prag* rag_u;  //  last partial page
      c3_w      pag_w;  //  last one kept
      c3_s      fre_s;  //  slots free in it
      c3_s      pos_s;  //  slots used in it
    } pre_u[u3a_crag_no] = {0};

    for ( pag_w = 0; pag_w < len_w; pag_w++ ) {
      c3_w dir_w = u3a_Gack.buf_w[pag_w];
      c3_t kep_t = (u3a_free_pg != dir_w);

      if ( u3a_rest_pg < dir_w ) {
        _ca_prag* rag_u = _pi_rag(pag_w);
        c3_g      bit_g = rag_u->log_s - u3a_min_log;
        const u3a_hunk_dose* hun_u = &(u3a_Hunk[bit_g]);
        c3_h*     hap_h = &(rag_u->mar_h[hun_u->map_s]);
        c3_h*     hum_h = &(hap_h[hun_u->map_s]);
        c3_w      sum_w = 0;
        c3_s      pos_s;

        for ( c3_w i_w = 0; i_w < hun_u->map_s; i_w++ ) {
          hum_h[i_w] = sum_w;
          sum_w += c3_pc_h(hap_h[i_w]);
        }

        u3_assert( sum_w >= hun_u->hun_s );
        pos_s = (c3_s)(sum_w - hun_u->hun_s);

        //  full: its chunks stay where they are in it
        //
        if ( pos_s == hun_u->ful_s ) {
          u3a_Gack.buf_w[pag_w] &= ~_PI_TOP;
        }
        else {
          if ( pre_u[bit_g].rag_u ) {
            pre_u[bit_g].rag_u->dir_p = pag_w;
          }
          pre_u[bit_g].rag_u = rag_u;

          rag_u->pre_u.pag_w = pre_u[bit_g].pag_w;
          rag_u->pre_u.fre_s = pre_u[bit_g].fre_s;
          rag_u->pre_u.pos_s = pre_u[bit_g].pos_s;

          if ( pos_s < pre_u[bit_g].fre_s ) {
            pre_u[bit_g].fre_s -= pos_s;
            pre_u[bit_g].pos_s += pos_s;
            kep_t = 0;
          }
          else if ( pos_s == pre_u[bit_g].fre_s ) {
            pre_u[bit_g].pag_w = pre_u[bit_g].fre_s = pre_u[bit_g].pos_s = 0;
            kep_t = 0;
          }
          else {
            pos_s -= pre_u[bit_g].fre_s;
            pre_u[bit_g].pag_w = pag_w;
            pre_u[bit_g].fre_s = hun_u->ful_s - pos_s;
            pre_u[bit_g].pos_s = pos_s;
          }
        }
      }

      if ( kep_t ) {
        u3a_Gack.pap_w[pag_w >> u3a_word_bits_log] |=
          ((c3_w)1) << (pag_w & (u3a_word_bits-1));
      }
    }
  }

  //  cumulative sums of the page bitmap's popcounts
  //
  {
    c3_w sum_w = 0, max_w = (len_w + (u3a_word_bits-1)) >> u3a_word_bits_log;

    for ( c3_w i_w = 0; i_w < max_w; i_w++ ) {
      u3a_Gack.pum_w[i_w] = sum_w;
      sum_w += c3_pc_w(u3a_Gack.pap_w[i_w]);
    }

    _pi_u.nex_w = sum_w;
  }

  //  what relocation adds to a post, by its loom page: but in a partial
  //  page, where it differs by chunk
  //
  _pi_u.del_w = c3_calloc((c3_z)(_pi_u.bas_w + len_w) * sizeof(c3_w));

  for ( pag_w = 0; pag_w < len_w; pag_w++ ) {
    _pi_u.del_w[_pi_u.bas_w + pag_w] = ( u3a_Gack.buf_w[pag_w] & _PI_TOP )
                                     ? 1
                                     : (_pack_relocate_page(pag_w) - pag_w) << u3a_page;
  }
}

/* trace
*/
static c3_o
_pi_trace_noun(u3_noun som)
{
  u3a_yard* yar_u = &u3a_Yard_wok;
  size_t    bas_i = u3a_yard_here(yar_u);
  c3_w      dep_w = 0;

  while ( 1 ) {
    while ( (c3n == u3a_is_cat(som)) && (c3y == u3a_is_cell(som)) ) {
      u3_post   som_p = u3a_to_off(som);
      u3a_cell* cel_u;
      u3_noun*  top;

      if ( _pi_type(som_p) ) break;

      _pi_type_set(som_p, _PI_CELL);
      cel_u = u3to(u3a_cell, som_p);

      if ( !(top = u3a_yard_take(yar_u, sizeof(u3_noun), sizeof(u3_noun))) ) {
        u3a_yard_back(yar_u, bas_i);
        return c3n;
      }

      *top = cel_u->hed;
      dep_w++;
      som = cel_u->tel;
    }

    if ( !dep_w ) break;

    som = *(u3_noun*)(yar_u->buf_y + yar_u->use_i - sizeof(u3_noun));
    u3a_yard_give(yar_u, sizeof(u3_noun));
    dep_w--;
  }

  u3a_yard_back(yar_u, bas_i);
  return c3y;
}

static c3_o
_pi_trace_slot(u3h_slot sot, c3_w lef_w)
{
  if ( c3y == u3h_slot_is_noun(sot) ) {
    return _pi_trace_noun(u3h_slot_to_noun(sot));
  }
  else {
    u3_post nod_p = u3a_outa(u3h_slot_to_node(sot));

    if ( _pi_type(nod_p) ) return c3y;

    if ( !lef_w ) {
      u3h_buck* hab_u = u3to(u3h_buck, nod_p);
      _pi_type_set(nod_p, _PI_BUCK);

      for ( c3_w i_w = 0; i_w < hab_u->len_h; i_w++ ) {
        if ( c3n == _pi_trace_noun(u3h_slot_to_noun(hab_u->sot_w[i_w])) ) {
          return c3n;
        }
      }
    }
    else {
      u3h_node* han_u = u3to(u3h_node, nod_p);
      c3_w      len_w = c3_pc_w((c3_w)han_u->map_h);
      _pi_type_set(nod_p, _PI_NODE);

      for ( c3_w i_w = 0; i_w < len_w; i_w++ ) {
        if ( c3n == _pi_trace_slot(han_u->sot_w[i_w], lef_w - 5) ) {
          return c3n;
        }
      }
    }

    return c3y;
  }
}

static void
_pi_trace_noun_v(u3a_pack_vis* vis_u, u3_noun* som)
{
  if ( c3n == _pi_trace_noun(*som) ) {
    _pi_u.ok_o = c3n;
  }
}

static void
_pi_trace_har_v(u3a_pack_vis* vis_u, u3_post* har_p)
{
  u3_post   rot_p = *har_p;
  u3h_root* har_u;

  if ( !rot_p || _pi_type(rot_p) ) return;

  u3_assert( _pi_u.rot_w < _PI_ROT );
  _pi_u.rot_p[_pi_u.rot_w++] = rot_p;
  _pi_type_set(rot_p, _PI_NODE);
  har_u = u3to(u3h_root, rot_p);

  for ( c3_w i_w = 0; i_w < 64; i_w++ ) {
    u3h_slot sot = har_u->sot_w[i_w];

    if ( (c3n == u3h_slot_is_null(sot)) && (c3n == _pi_trace_slot(sot, 25)) ) {
      _pi_u.ok_o = c3n;
      return;
    }
  }
}

/* relocation
*/
static inline u3_post
_pi_reloc(u3_post som_p)
{
  c3_w del_w = _pi_u.del_w[som_p >> u3a_page];
  return ( 1 == del_w ) ? _pack_relocate(som_p) : (som_p + del_w);
}

static inline u3_noun
_pi_reloc_noun(u3_noun som)
{
  if ( c3y == u3a_is_cat(som) ) return som;

  {
    u3_post new_p = _pi_reloc(u3a_to_off(som));
    return ( c3y == u3a_is_cell(som) ) ? u3a_to_pom(new_p) : u3a_to_pug(new_p);
  }
}

//  NB: keeps a slot's warm bit, where u3h_relocate() warms every slot
//
static inline u3h_slot
_pi_reloc_slot(u3h_slot sot)
{
  if ( c3y == u3h_slot_is_null(sot) ) return sot;

  if ( c3y == u3h_slot_is_noun(sot) ) {
    c3_t     war_t = ( c3y == u3h_slot_is_warm(sot) );
    u3h_slot neu   = u3h_noun_to_slot(_pi_reloc_noun(u3h_slot_to_noun(sot)));
    return war_t ? neu : u3h_noun_be_cold(neu);
  }

  return u3h_node_to_slot(u3a_into(_pi_reloc(u3a_outa(u3h_slot_to_node(sot)))));
}

/* _pi_fix(): relocate the pointers in a copy, at [dst_w], of the chunk
**            at [src_p].
*/
static void
_pi_fix(c3_w* dst_w, u3_post src_p)
{
  switch ( _pi_type(src_p) ) {
    default: break;

    case _PI_CELL: {
      u3a_cell* cel_u = (void*)dst_w;
      cel_u->hed = _pi_reloc_noun(cel_u->hed);
      cel_u->tel = _pi_reloc_noun(cel_u->tel);
    } break;

    case _PI_NODE: {
      if ( _pi_is_root(src_p) ) {
        u3h_root* har_u = (void*)dst_w;
        for ( c3_w i_w = 0; i_w < 64; i_w++ ) {
          har_u->sot_w[i_w] = _pi_reloc_slot(har_u->sot_w[i_w]);
        }
      }
      else {
        u3h_node* han_u = (void*)dst_w;
        c3_w      len_w = c3_pc_w((c3_w)han_u->map_h);
        for ( c3_w i_w = 0; i_w < len_w; i_w++ ) {
          han_u->sot_w[i_w] = _pi_reloc_slot(han_u->sot_w[i_w]);
        }
      }
    } break;

    case _PI_BUCK: {
      u3h_buck* hab_u = (void*)dst_w;
      for ( c3_w i_w = 0; i_w < hab_u->len_h; i_w++ ) {
        hab_u->sot_w[i_w] = _pi_reloc_slot(hab_u->sot_w[i_w]);
      }
    } break;
  }
}

/* output
*/
/* _pi_write_at(): write [len_z] bytes to the image at byte [off_d], all
**                 of them or (ok_o) none that count.
*/
static void
_pi_write_at(c3_d off_d, const void* buf_v, c3_z len_z)
{
  const c3_c* err_c;

  if ( c3n == _pi_u.ok_o ) return;

  if ( (err_c = u3e_pwrite_all(_pi_u.fid_i, buf_v, len_z, off_d)) ) {
    fprintf(stderr, "pack: image write: %s\r\n", err_c);
    _pi_u.ok_o = c3n;
  }
}

/* _pi_write(): write [pgs_w] pages to the image at loom page [lom_w],
**              all of them or (ok_o) none that count.
*/
static void
_pi_write(c3_w lom_w, c3_w* buf_w, c3_w pgs_w)
{
  _pi_write_at((c3_d)lom_w * _PI_PB, buf_w, (c3_z)pgs_w * _PI_PB);
}

static void
_pi_stage_flush(void)
{
  if ( _pi_u.sal_w ) {
    _pi_write(_pi_u.bas_w + _pi_u.sat_w, _pi_u.sta_w, _pi_u.sal_w);
    _pi_u.sal_w = 0;
  }
}

/* _pi_stage(): staging for the next [pgs_w] new pages, from [new_w].
*/
static c3_w*
_pi_stage(c3_w new_w, c3_w pgs_w)
{
  c3_w* buf_w;

  if ( (_pi_u.sal_w + pgs_w) > _PI_BAT ) {
    _pi_stage_flush();
  }

  if ( !_pi_u.sal_w ) {
    _pi_u.sat_w = new_w;

    if ( pgs_w > _pi_u.sac_w ) {
      c3_free(_pi_u.sta_w);
      _pi_u.sta_w = c3_malloc((c3_z)pgs_w * _PI_PB);
      _pi_u.sac_w = pgs_w;
    }
  }

  u3_assert( new_w == (_pi_u.sat_w + _pi_u.sal_w) );

  buf_w = _pi_u.sta_w + ((c3_z)_pi_u.sal_w * _PI_PW);
  _pi_u.sal_w += pgs_w;
  return buf_w;
}

static void
_pi_dir_set(c3_w new_w, u3_post val_p)
{
  if ( new_w >= _pi_u.dic_w ) {
    c3_w dic_w = c3_max(new_w + 1, _pi_u.dic_w * 2);
    _pi_u.dir_p = c3_realloc(_pi_u.dir_p, (c3_z)dic_w * sizeof(u3_post));
    memset(_pi_u.dir_p + _pi_u.dic_w, 0, (c3_z)(dic_w - _pi_u.dic_w) * sizeof(u3_post));
    _pi_u.dic_w = dic_w;
  }

  _pi_u.dir_p[new_w] = val_p;
}

static u3_post
_pi_crag(c3_w* buf_w, c3_w new_w, c3_g bit_g, c3_w fre_w);

/* _pi_alloc(): a chunk of [wor_w] words for the allocator's own records,
**              in its class's open page of them.
*/
static u3_post
_pi_alloc(c3_w wor_w, c3_w** ptr_w)
{
  c3_w wan_w = c3_max(wor_w, u3a_minimum) - 1;
  c3_g bit_g = (c3_g)c3_bits_word(wan_w) - u3a_min_log;
  const u3a_hunk_dose* hun_u = &(u3a_Hunk[bit_g]);
  c3_w pos_w;

  u3_assert( hun_u->hun_s );  //  the page's own record is in it

  if ( !_pi_u.rec_u[bit_g].fre_w ) {
    if ( _pi_u.rec_u[bit_g].buf_w ) {
      _pi_write(_pi_u.bas_w + _pi_u.rec_u[bit_g].pag_w, _pi_u.rec_u[bit_g].buf_w, 1);
    }
    else {
      _pi_u.rec_u[bit_g].buf_w = c3_malloc(_PI_PB);
    }

    memset(_pi_u.rec_u[bit_g].buf_w, 0, _PI_PB);
    _pi_u.rec_u[bit_g].pag_w = _pi_u.nex_w++;
    _pi_u.rec_u[bit_g].fre_w = hun_u->ful_s;
    _pi_crag(_pi_u.rec_u[bit_g].buf_w, _pi_u.rec_u[bit_g].pag_w, bit_g, 0);
  }

  pos_w  = hun_u->tot_s - _pi_u.rec_u[bit_g].fre_w--;
  *ptr_w = _pi_u.rec_u[bit_g].buf_w + (pos_w << hun_u->log_s);
  return page_to_post(_pi_u.rec_u[bit_g].pag_w) + (pos_w << hun_u->log_s);
}

/* _pi_crag(): the record of new page [new_w], of class [bit_g], whose
**             last [fre_w] slots are free: at the front of the page
**             (in [buf_w]), or kept apart. produces the record.
*/
static u3_post
_pi_crag(c3_w* buf_w, c3_w new_w, c3_g bit_g, c3_w fre_w)
{
  const u3a_hunk_dose* hun_u = &(u3a_Hunk[bit_g]);
  u3_post rec_p = page_to_post(new_w);

  if ( !hun_u->hun_s ) {
    rec_p = _pi_alloc(hun_u->siz_s, &buf_w);
  }

  {
    u3a_crag* pag_u = (void*)buf_w;

    pag_u->nex_p = 0;
    pag_u->pag_w = new_w;
    pag_u->log_s = hun_u->log_s;
    pag_u->fre_s = (c3_s)fre_w;
    memset(pag_u->map_h, 0, (c3_z)hun_u->map_s << 2);

    for ( c3_w pos_w = hun_u->tot_s - fre_w; pos_w < hun_u->tot_s; pos_w++ ) {
      pag_u->map_h[pos_w >> 5] |= ((c3_h)1) << (pos_w & 31);
    }
  }

  _pi_dir_set(new_w, rec_p);
  return rec_p;
}

/* _pi_pages(): the [pgs_w] pages of the allocation at page [pag_w].
*/
static void
_pi_pages(c3_w pag_w, c3_w pgs_w)
{
  u3_post som_p = page_to_post(pag_w);
  c3_w    new_w = _pack_relocate_page(pag_w);

  for ( c3_w i_w = 0; i_w < pgs_w; i_w++ ) {
    _pi_dir_set(new_w + i_w, i_w ? u3a_rest_pg : u3a_head_pg);
  }

  //  a long one that holds no pointers is written from the loom
  //
  if ( (pgs_w >= _PI_BIG) && !_pi_type(som_p) ) {
    _pi_stage_flush();
    _pi_write(_pi_u.bas_w + new_w, u3to(c3_w, som_p), pgs_w);
  }
  else {
    c3_w* buf_w = _pi_stage(new_w, pgs_w);
    memcpy(buf_w, u3to(c3_w, som_p), (c3_z)pgs_w * _PI_PB);
    _pi_fix(buf_w, som_p);
  }
}

/* _pi_pour(): copy to [dst_w] the live chunks of partial page [pag_w],
**             but for the first [skp_w], and [max_w] at most. produces
**             their number.
*/
static c3_w
_pi_pour(c3_w* dst_w, c3_w pag_w, c3_w skp_w, c3_w max_w)
{
  _ca_prag* rag_u = _pi_rag(pag_w);
  const u3a_hunk_dose* hun_u = &(u3a_Hunk[rag_u->log_s - u3a_min_log]);
  c3_h*     hap_h = &(rag_u->mar_h[hun_u->map_s]);
  c3_w      got_w = 0;

  for ( c3_w blk_w = 0; blk_w < hun_u->map_s; blk_w++ ) {
    c3_h map_h = hap_h[blk_w];

    if ( !blk_w ) {
      map_h &= ~((((c3_h)1) << hun_u->hun_s) - 1);
    }

    for ( ; map_h; map_h &= map_h - 1 ) {
      if ( skp_w ) {
        skp_w--;
      }
      else if ( got_w == max_w ) {
        return got_w;
      }
      else {
        u3_post src_p = page_to_post(pag_w)
                      + (((blk_w << 5) + c3_tz_h(map_h)) << rag_u->log_s);

        memcpy(dst_w, u3to(c3_w, src_p), sizeof(c3_w) << rag_u->log_s);
        _pi_fix(dst_w, src_p);
        dst_w += ((c3_w)1) << rag_u->log_s;
        got_w++;
      }
    }
  }

  return got_w;
}

/* _pi_chunks(): the new page of kept chunk page [pag_w].
*/
static void
_pi_chunks(c3_w pag_w)
{
  _ca_prag* rag_u = _pi_rag(pag_w);
  c3_g      bit_g = rag_u->log_s - u3a_min_log;
  const u3a_hunk_dose* hun_u = &(u3a_Hunk[bit_g]);
  c3_w      new_w = _pack_relocate_page(pag_w);
  c3_w*     dst_w = _pi_stage(new_w, 1);
  c3_w      fre_w = 0;

  //  full: the page, as it is
  //
  if ( !(u3a_Gack.buf_w[pag_w] & _PI_TOP) ) {
    u3_post bas_p = page_to_post(pag_w);

    memcpy(dst_w, u3to(c3_w, bas_p), _PI_PB);

    for ( c3_w pos_w = hun_u->hun_s; pos_w < hun_u->tot_s; pos_w++ ) {
      _pi_fix(dst_w + (pos_w << rag_u->log_s), bas_p + (pos_w << rag_u->log_s));
    }
  }
  //  partial: its chunks, but for those the previous page took; then
  //  those of the partial pages that follow, while there is room
  //
  else {
    c3_w pos_w = hun_u->hun_s;
    c3_w skp_w = rag_u->pre_u.fre_s;

    memset(dst_w, 0, _PI_PB);
    fre_w = hun_u->ful_s;

    do {
      c3_w got_w = _pi_pour(dst_w + (pos_w << rag_u->log_s), pag_w, skp_w, fre_w);
      pos_w += got_w;
      fre_w -= got_w;
      skp_w  = 0;
    }
    while ( fre_w && (pag_w = _pi_rag(pag_w)->dir_p) );
  }

  //  a page with room left is the last of its class
  //
  {
    u3_post rec_p = _pi_crag(dst_w, new_w, bit_g, fre_w);

    if ( fre_w ) {
      u3_assert( !_pi_u.rec_u[bit_g].wee_p );
      _pi_u.rec_u[bit_g].wee_p = rec_p;
    }
  }
}

/* _pi_rot_off(): [fld_v], a root in the home road's struct, in the copy
**                [buf_w] of the pages under the heap.
*/
static void*
_pi_rot_off(c3_w* buf_w, void* fld_v)
{
  c3_w off_w = (c3_w)((c3_w*)fld_v - (c3_w*)u3a_into(0));
  u3_assert( off_w < u3R->rut_p );
  return buf_w + off_w;
}

static void
_pi_reloc_noun_v(u3a_pack_vis* vis_u, u3_noun* som)
{
  u3_noun* new = _pi_rot_off(vis_u->ptr_v, som);
  *new = _pi_reloc_noun(*new);
}

static void
_pi_reloc_har_v(u3a_pack_vis* vis_u, u3_post* har_p)
{
  u3_post* new_p = _pi_rot_off(vis_u->ptr_v, har_p);
  if ( *new_p ) {
    *new_p = _pi_reloc(*new_p);
  }
}

/* _pi_tail(): after the data: the cached page free-list entry, the pages
**             of records, the directory, and the pages under the heap
**             with the home road's struct, its roots rewritten by
**             [non_f] and [har_f] (on the copy, in [ptr_v]). produces
**             the directory's pages, and its first page in [dir_w].
*/
static c3_w
_pi_tail(u3a_pack_roots_f rot_f,
         void (*non_f)(u3a_pack_vis*, u3_noun*),
         void (*har_f)(u3a_pack_vis*, u3_post*),
         c3_w* out_w)
{
  c3_w    dir_w, dis_w;
  c3_w*   buf_w;
  u3_post cac_p, wee_p[u3a_crag_no];

  //  the cached page free-list entry, and the pages of records: each
  //  listed before its class's partial data page
  //
  cac_p = _pi_alloc(c3_wiseof(u3a_dell), &buf_w);
  memset(buf_w, 0, sizeof(u3a_dell));

  for ( c3_g bit_g = 0; bit_g < u3a_crag_no; bit_g++ ) {
    wee_p[bit_g] = _pi_u.rec_u[bit_g].wee_p;

    if ( (buf_w = _pi_u.rec_u[bit_g].buf_w) ) {
      c3_w pag_w = _pi_u.rec_u[bit_g].pag_w;

      if ( _pi_u.rec_u[bit_g].fre_w ) {
        _pi_crag(buf_w, pag_w, bit_g, _pi_u.rec_u[bit_g].fre_w);
        ((u3a_crag*)buf_w)->nex_p = wee_p[bit_g];
        wee_p[bit_g] = page_to_post(pag_w);
      }

      _pi_write(_pi_u.bas_w + pag_w, buf_w, 1);
      c3_free(buf_w);
    }
  }

  //  the directory, which lists its own pages, last
  //
  dir_w = _pi_u.nex_w;
  dis_w = 1;
  while ( (dir_w + dis_w) > (dis_w << u3a_page) ) {
    dis_w++;
  }

  for ( c3_w i_w = 0; i_w < dis_w; i_w++ ) {
    _pi_dir_set(dir_w + i_w, i_w ? u3a_rest_pg : u3a_head_pg);
  }

  buf_w = c3_calloc((c3_z)dis_w * _PI_PB);
  memcpy(buf_w, _pi_u.dir_p, (c3_z)(dir_w + dis_w) * sizeof(u3_post));
  _pi_write(_pi_u.bas_w + dir_w, buf_w, dis_w);
  c3_free(buf_w);

  //  the pages under the heap, with the home road's struct: the heap's
  //  new shape, and its roots relocated
  //
  {
    u3a_road* rod_u;

    buf_w = c3_malloc((c3_z)_pi_u.bas_w * _PI_PB);
    memcpy(buf_w, u3a_into(0), (c3_z)_pi_u.bas_w * _PI_PB);
    rod_u = (void*)(buf_w + ((c3_w*)u3R - (c3_w*)u3a_into(0)));

    rod_u->hep.fre_p = 0;
    rod_u->hep.erf_p = 0;
    rod_u->hep.cac_p = cac_p;
    rod_u->hep.siz_w = dis_w << u3a_page;
    rod_u->hep.len_w = dir_w + dis_w;
    rod_u->hep.pag_p = page_to_post(dir_w);
    memcpy(rod_u->hep.wee_p, wee_p, sizeof(wee_p));
    rod_u->hat_p = rod_u->rut_p + ((dir_w + dis_w) << u3a_page);

    {
      u3a_pack_vis vis_u = { non_f, har_f, buf_w };
      rot_f(&vis_u);
    }

    _pi_write(0, buf_w, _pi_u.bas_w);
    c3_free(buf_w);
  }

  *out_w = dir_w;
  return dis_w;
}

/* u3a_pack_image(): write the home road, packed, to [fid_i] (a new
**                   image), reading the loom only. produces the
**                   image's pages, or 0 if it couldn't be written; the
**                   loom is as it was either way.
*/
c3_w
u3a_pack_image(c3_i fid_i, u3a_pack_roots_f rot_f)
{
  c3_w    len_w = HEAP.len_w;
  c3_w    tot_w = 0;
  c3_w    dat_w, dir_w, dis_w;

  u3_assert( &(u3H->rod_u) == u3R );
  u3_assert( 1 == HEAP.dir_ws );
  u3_assert( !(u3R->rut_p & (_PI_PW - 1)) );
  u3_assert( !u3R->cel.cel_p );

  memset(&_pi_u, 0, sizeof(_pi_u));
  _pi_u.ok_o  = c3y;
  _pi_u.fid_i = fid_i;
  _pi_u.bas_w = u3R->rut_p >> u3a_page;
  _pi_u.typ_y = c3_calloc((u3R->hat_p >> (u3a_min_log + 2)) + 1);

  u3a_pack_init();
  _pi_seek();
  dat_w = _pi_u.nex_w;

  {
    u3a_pack_vis vis_u = { _pi_trace_noun_v, _pi_trace_har_v, 0 };
    rot_f(&vis_u);
  }

  if ( c3n == _pi_u.ok_o ) {
    fprintf(stderr, "pack: image: trace out of room\r\n");
    goto done;
  }

  _pi_u.sac_w = _PI_BAT;
  _pi_u.sta_w = c3_malloc(_PI_BAT * _PI_PB);
  _pi_u.dic_w = dat_w + (dat_w >> 6) + 64;
  _pi_u.dir_p = c3_calloc((c3_z)_pi_u.dic_w * sizeof(u3_post));

  //  the data
  //
  for ( c3_w pag_w = 0; pag_w < len_w; pag_w++ ) {
    c3_w dir_w = u3a_Gack.buf_w[pag_w];

    if ( u3a_head_pg == dir_w ) {
      c3_w end_w = pag_w + 1;

      while ( (end_w < len_w) && (u3a_rest_pg == u3a_Gack.buf_w[end_w]) ) {
        end_w++;
      }
      _pi_pages(pag_w, end_w - pag_w);
      pag_w = end_w - 1;
    }
    else if ( (u3a_rest_pg < dir_w) && _pi_kept(pag_w) ) {
      _pi_chunks(pag_w);
    }
  }
  _pi_stage_flush();

  dis_w = _pi_tail(rot_f, _pi_reloc_noun_v, _pi_reloc_har_v, &dir_w);

  if ( c3y == _pi_u.ok_o ) {
    tot_w = _pi_u.bas_w + dir_w + dis_w;

    fprintf(stderr, "pack: image: %" PRIc3_w " heap pages to %" PRIc3_w
                    " (%" PRIc3_w " of records, %" PRIc3_w " of directory)\r\n",
                    len_w, dir_w + dis_w, dir_w - dat_w, dis_w);
  }

done:
  c3_free(u3a_Gack.bit_w);  //  XX in u3a_pack_done()
  u3a_pack_done();
  c3_free(_pi_u.typ_y);
  c3_free(_pi_u.del_w);
  c3_free(_pi_u.sta_w);
  c3_free(_pi_u.dir_p);

  return tot_w;
}

/* u3a_pack_image_done(): after the new image is mapped over the loom.
*/
void
u3a_pack_image_done(void)
{
  _jump_reset();

#ifdef U3_CPU_DEBUG
  u3R->all.fre_w = (_idle_pages() << u3a_page) + _idle_words();
#endif
}
