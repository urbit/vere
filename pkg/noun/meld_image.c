/// @file
///
/// Meld into a new image: canonicalize and pack in one walk. The loom is
/// only read until the new image is mapped over it.
///
///   number: from each root, in postorder, head first, every noun the
///           roots reach is given a number: every distinct atom, and
///           every distinct pair of child numbers, so two nouns have
///           the same number exactly when they are equal (as the
///           numbering jam numbers them, jam_numb.h). a new cell's
///           number counts one reference to each child's; a root or a
///           hashtable slot counts one to its noun's. those counts are
///           the new image's reference counts.
///   emit:   the numbers in order, each written once: a number's
///           children have smaller numbers, so they are placed before
///           it and every pointer in a noun is to a lower address. each
///           size class fills its own pages in that order (an atom of
///           more than half a page takes pages of its own). then the
///           hashtables, each node after its children, their slots
///           pointing at the new nouns. then, as a pack into a new
///           image does, records, directory and the road's struct.
///
///   a cell's mug is kept if any copy of it had one cached; an atom's
///   likewise. an indirect atom is hashed by its words, so nothing is
///   written to the loom (melt writes the mugs it computes).
///
/// Included by allocate.c after pack_image.c, whose statics it uses.

#include "ent/ent.h"

/* _mi_numb: a number. number [i] is at index [i - 1]; 0 is no number.
**
**   its count and mug are read only when it is emitted, and its new noun
**   only after, so the new noun takes their place: 16 bytes at 32 bits,
**   24 at 64, against 20 and 32.
*/
typedef struct {
  u3_noun lef;      //  cell: its head's number; atom: the atom, as first met
  c3_h  rit_h;      //  cell: its tail's number; atom: 0
  union {
    struct {        //  until it is emitted:
      c3_h  mug_h;  //    its mug, if a copy met had one cached
      c3_h  use_h;  //    references to it in the new image
    };
    u3_noun new;    //  once emitted: the new noun
  };
} _mi_numb;

_Static_assert(sizeof(_mi_numb) == ((2 * sizeof(u3_noun)) + 8),
               "meld: image: a number's size");

/* _mi_seen: the number of a cell that can be reached again.
*/
typedef struct {
  u3_noun som;
  c3_h  num_h;
} _mi_seen;

/* _mi_slot: a number, by its hash.
*/
typedef struct {
  c3_h num_h;
  c3_h has_h;
} _mi_slot;

/* _mi_fore: a cell under way in the walk.
*/
typedef struct {
  u3_noun som;    //  the cell
  c3_h  hed_h;    //  its head's number; 0 while the head is under way
  c3_h  sen_h;    //  it can be reached again: its number is to be noted
} _mi_fore;

/* _mi_list: a list of words that grows at its end.
*/
typedef struct {
  c3_w* buf_w;
  c3_w  len_w;
  c3_w  cap_w;
  c3_w  nex_w;    //  the next to read
} _mi_list;

static struct {
  _mi_numb*  num_u;            //  numbers, in postorder
  c3_h       len_h;            //    how many
  c3_h       cap_h;            //    room for
  _mi_seen*  sen_u;            //  cells seen, by address
  c3_w       sel_w;            //    how many
  c3_w       sec_w;            //    slots, a power of two
  _mi_slot*  sot_u;            //  numbers, by hash
  c3_w       sol_w;            //    how many
  c3_w       soc_w;            //    slots, a power of two
  c3_h       sma_h[256];       //  numbers of the atoms under 256
  c3_d       key_d[2];         //  the hashes' key
  _mi_list   hot_u;            //  numbers of hashtable slot nouns, in walk order
  _mi_list   rot_u;            //  numbers of noun roots, in walk order
  _mi_list   har_u;            //  new hashtable roots, in walk order
  struct {                     //  by class, the open data page:
    c3_w*    buf_w;            //    its contents, or 0
    c3_w     pag_w;            //    its new page
    c3_w     pos_w;            //    its next chunk
    c3_t     liv_t;            //    a page is open
  } opn_u[u3a_crag_no];
} _mi_u;

/* _mi_held(): bytes the numbering's tables and lists hold.
*/
static c3_d
_mi_held(void)
{
  return   (c3_d)_mi_u.cap_h * sizeof(_mi_numb)
         + (c3_d)_mi_u.sec_w * sizeof(_mi_seen)
         + (c3_d)_mi_u.soc_w * sizeof(_mi_slot)
         + ((c3_d)_mi_u.hot_u.cap_w + _mi_u.rot_u.cap_w + _mi_u.har_u.cap_w)
           * sizeof(c3_w);
}

/* _mi_alloc(): [old_v] resized to [siz_z] bytes, or new and zeroed if
**              [zer_t], for the table [nam_c]. out of memory, the meld
**              aborts with an account of what it holds; the loom is
**              only read, and boot deletes the partial image.
*/
static void*
_mi_alloc(const c3_c* nam_c, void* old_v, c3_z siz_z, c3_t zer_t)
{
  void* new_v = zer_t ? calloc(1, siz_z) : realloc(old_v, siz_z);

  if ( !new_v ) {
    c3_d hep_d = (c3_d)HEAP.len_w * _PI_PB;

    fprintf(stderr, "meld: image: out of memory: %s to %" PRIu64 " bytes;"
                    " %" PRIc3_h " nouns numbered, %" PRIc3_w " cells seen;"
                    " tables hold %" PRIu64 " bytes; heap %" PRIc3_w
                    " pages (%" PRIu64 " bytes)\r\n",
                    nam_c, (c3_d)siz_z, _mi_u.len_h, _mi_u.sel_w,
                    _mi_held(), HEAP.len_w, hep_d);
    u3_assert(!"meld: image: out of memory");
  }

  return new_v;
}

/* lists
*/
static void
_mi_list_put(_mi_list* lis_u, c3_w val_w)
{
  if ( lis_u->len_w == lis_u->cap_w ) {
    c3_w        cap_w = lis_u->cap_w ? (lis_u->cap_w * 2) : 1024;
    const c3_c* nam_c = ( lis_u == &_mi_u.hot_u ) ? "hashtable nouns"
                      : ( lis_u == &_mi_u.rot_u ) ? "roots"
                      :                             "hashtable roots";

    u3_assert( lis_u->cap_w < ((c3_w)1 << 31) );
    lis_u->buf_w = _mi_alloc(nam_c, lis_u->buf_w,
                             (c3_z)cap_w * sizeof(c3_w), 0);
    lis_u->cap_w = cap_w;
  }
  lis_u->buf_w[lis_u->len_w++] = val_w;
}

static inline c3_w
_mi_list_get(_mi_list* lis_u)
{
  u3_assert( lis_u->nex_w < lis_u->len_w );
  return lis_u->buf_w[lis_u->nex_w++];
}

static void
_mi_list_free(_mi_list* lis_u)
{
  c3_free(lis_u->buf_w);
  memset(lis_u, 0, sizeof(*lis_u));
}

/* hashes
*/
static inline c3_h
_mi_mix(c3_d x_d)
{
  x_d ^= _mi_u.key_d[0];
  x_d *= _mi_u.key_d[1];
  x_d ^= x_d >> 33;
  x_d *= 0xff51afd7ed558ccdULL;
  x_d ^= x_d >> 33;
  return (c3_h)x_d;
}

/* _mi_hash(): hash a pair of numbers, or an atom ([rit_h] 0): a direct
**             one by its value, an indirect one by its words.
*/
static c3_h
_mi_hash(u3_noun lef, c3_h rit_h)
{
  if ( rit_h ) {
    return _mi_mix(((c3_d)(c3_h)lef << 32) ^ rit_h);
  }
  else if ( c3y == u3a_is_cat(lef) ) {
    return _mi_mix((c3_d)lef);
  }
  else {
    u3a_atom* a_u = u3a_to_ptr(lef);
    c3_d      h_d = _mi_u.key_d[0] ^ (c3_d)a_u->len_w;

    for ( c3_w i_w = 0; i_w < a_u->len_w; i_w++ ) {
      h_d  = (h_d ^ (c3_d)a_u->buf_w[i_w]) * _mi_u.key_d[1];
      h_d ^= h_d >> 29;
    }
    return _mi_mix(h_d);
  }
}

/* _mi_same(): is [num_u] the pair, or the atom ([rit_h] 0)?
*/
static inline c3_t
_mi_same(const _mi_numb* num_u, u3_noun lef, c3_h rit_h)
{
  if ( num_u->rit_h != rit_h ) {
    return 0;
  }
  else if ( num_u->lef == lef ) {
    return 1;
  }
  else if (  rit_h
          || (c3y == u3a_is_cat(lef))
          || (c3y == u3a_is_cat(num_u->lef)) )
  {
    return 0;
  }
  else {
    u3a_atom* a_u = u3a_to_ptr(lef);
    u3a_atom* b_u = u3a_to_ptr(num_u->lef);

    return (a_u->len_w == b_u->len_w)
        && !memcmp(a_u->buf_w, b_u->buf_w, (c3_z)a_u->len_w * sizeof(c3_w));
  }
}

/* tables
*/
static inline _mi_seen*
_mi_seek(u3_noun som)
{
  c3_w mas_w = _mi_u.sec_w - 1;
  c3_w   i_w = _mi_mix((c3_d)som) & mas_w;

  while ( _mi_u.sen_u[i_w].num_h && (_mi_u.sen_u[i_w].som != som) ) {
    i_w = (i_w + 1) & mas_w;
  }
  return &_mi_u.sen_u[i_w];
}

/* _mi_note(): cell [som], not seen before, has number [num_h].
*/
static void
_mi_note(u3_noun som, c3_h num_h)
{
  if ( _mi_u.sel_w == (_mi_u.sec_w - (_mi_u.sec_w / 4)) ) {
    _mi_seen* old_u = _mi_u.sen_u;
    c3_w      old_w = _mi_u.sec_w;

    u3_assert( old_w < ((c3_w)1 << 31) );
    _mi_u.sen_u = _mi_alloc("cells seen", 0,
                            (c3_z)old_w * 2 * sizeof(*old_u), 1);
    _mi_u.sec_w = old_w * 2;

    for ( c3_w i_w = 0; i_w < old_w; i_w++ ) {
      if ( old_u[i_w].num_h ) {
        *_mi_seek(old_u[i_w].som) = old_u[i_w];
      }
    }
    c3_free(old_u);
  }

  *_mi_seek(som) = (_mi_seen){ som, num_h };
  _mi_u.sel_w++;
}

static void
_mi_grow(void)
{
  c3_w      new_w = _mi_u.soc_w * 2;
  _mi_slot* new_u;

  u3_assert( _mi_u.soc_w < ((c3_w)1 << 31) );
  new_u = _mi_alloc("hash slots", 0, (c3_z)new_w * sizeof(*new_u), 1);

  for ( c3_w i_w = 0; i_w < _mi_u.soc_w; i_w++ ) {
    _mi_slot sot_u = _mi_u.sot_u[i_w];

    if ( sot_u.num_h ) {
      c3_w j_w = sot_u.has_h & (new_w - 1);

      while ( new_u[j_w].num_h ) {
        j_w = (j_w + 1) & (new_w - 1);
      }
      new_u[j_w] = sot_u;
    }
  }

  c3_free(_mi_u.sot_u);
  _mi_u.sot_u = new_u;
  _mi_u.soc_w = new_w;
}

/* _mi_make(): the number of the pair of numbers [lef] and [rit_h], or of
**             the atom [lef] ([rit_h] 0), whose copy met has the mug
**             [mug_h] cached (or 0). a new one if there is none.
**
**   as the numbering jam finds a number: an atom under 256 by its value;
**   a pair made just after the later of its children by position (the
**   number after that child), with no slot; anything else by its hash.
*/
static c3_h
_mi_make(u3_noun lef, c3_h rit_h, c3_h mug_h)
{
  c3_t sma_t = !rit_h && (lef < 256);
  c3_h kid_h = rit_h ? c3_max((c3_h)lef, rit_h) : 0;
  c3_t sot_t = !sma_t && (!rit_h || (kid_h < _mi_u.len_h));
  c3_h has_h = 0;
  c3_w   i_w = 0;
  c3_h num_h = 0;

  if ( sma_t ) {
    num_h = _mi_u.sma_h[lef];
  }
  else {
    if ( rit_h && (kid_h < _mi_u.len_h) ) {
      const _mi_numb* num_u = &_mi_u.num_u[kid_h];

      if ( (num_u->lef == lef) && (num_u->rit_h == rit_h) ) {
        num_h = kid_h + 1;
      }
    }

    if ( !num_h && sot_t ) {
      c3_w mas_w = _mi_u.soc_w - 1;

      has_h = _mi_hash(lef, rit_h);
      i_w   = has_h & mas_w;

      while ( _mi_u.sot_u[i_w].num_h ) {
        _mi_slot sot_u = _mi_u.sot_u[i_w];

        if (  (sot_u.has_h == has_h)
           && _mi_same(&_mi_u.num_u[sot_u.num_h - 1], lef, rit_h) )
        {
          num_h = sot_u.num_h;
          break;
        }
        i_w = (i_w + 1) & mas_w;
      }
    }
  }

  //  found: keep a mug, if this copy has one
  //
  if ( num_h ) {
    _mi_numb* num_u = &_mi_u.num_u[num_h - 1];

    if ( !num_u->mug_h ) {
      num_u->mug_h = mug_h;
    }
    return num_h;
  }

  if ( _mi_u.len_h == _mi_u.cap_h ) {
    u3_assert( _mi_u.cap_h <= (c3_h_max / 2) );
    _mi_u.num_u  = _mi_alloc("numbers", _mi_u.num_u,
                             (c3_z)_mi_u.cap_h * 2 * sizeof(_mi_numb), 0);
    _mi_u.cap_h *= 2;
  }

  num_h = ++_mi_u.len_h;
  _mi_u.num_u[num_h - 1] = (_mi_numb){ .lef = lef, .rit_h = rit_h,
                                       .mug_h = mug_h, .use_h = 0 };

  if ( rit_h ) {
    _mi_u.num_u[(c3_h)lef - 1].use_h++;
    _mi_u.num_u[rit_h - 1].use_h++;
  }

  if ( sma_t ) {
    _mi_u.sma_h[lef] = num_h;
  }
  else if ( sot_t ) {
    _mi_u.sot_u[i_w] = (_mi_slot){ num_h, has_h };

    if ( ++_mi_u.sol_w == (_mi_u.soc_w - (_mi_u.soc_w / 4)) ) {
      _mi_grow();
    }
  }

  return num_h;
}

/* number
*/
/* _mi_number(): number [som], into [num_h]. c3n if the walk ran out of
**               room in the yard.
*/
static c3_o
_mi_number(u3_noun som, c3_h* out_h)
{
  u3a_yard* yar_u = &u3a_Yard_wok;
  size_t    bas_i = u3a_yard_here(yar_u);
  c3_w      dep_w = 0;
  _mi_fore* fam_u;
  c3_h      num_h;

  while ( 1 ) {
    if ( c3y == u3a_is_cell(som) ) {
      //  a cell with a count of one has one way in: it is met once, and
      //  its number needn't be kept. (offline, on the home road, the
      //  counts are exact.)
      //
      c3_t sen_t = (1 != u3a_use(som));

      num_h = sen_t ? _mi_seek(som)->num_h : 0;

      if ( !num_h ) {
        if ( !(fam_u = u3a_yard_take(yar_u, sizeof(*fam_u), alignof(_mi_fore))) ) {
          u3a_yard_back(yar_u, bas_i);
          return c3n;
        }
        *fam_u = (_mi_fore){ som, 0, sen_t };
        dep_w++;
        som = u3h(som);
        continue;
      }
    }
    else {
      c3_h mug_h = ( c3y == u3a_is_cat(som) )
                   ? 0
                   : (c3_h)((u3a_atom*)u3a_to_ptr(som))->mug_w;

      num_h = _mi_make(som, 0, mug_h);
    }

    //  finish the cells whose tail this was
    //
    while ( 1 ) {
      if ( !dep_w ) {
        u3a_yard_back(yar_u, bas_i);
        *out_h = num_h;
        return c3y;
      }

      fam_u = (void*)(yar_u->buf_y + yar_u->use_i - sizeof(*fam_u));

      if ( !fam_u->hed_h ) {
        fam_u->hed_h = num_h;
        som = u3t(fam_u->som);
        break;
      }

      {
        u3a_cell* cel_u = u3a_to_ptr(fam_u->som);
        num_h = _mi_make((u3_noun)fam_u->hed_h, num_h, (c3_h)cel_u->mug_w);
      }

      if ( fam_u->sen_h ) {
        _mi_note(fam_u->som, num_h);
      }

      u3a_yard_give(yar_u, sizeof(*fam_u));
      dep_w--;
    }
  }
}

/* _mi_number_ref(): number [som], a reference held by a root or a slot,
**                   onto [lis_u].
*/
static void
_mi_number_ref(u3_noun som, _mi_list* lis_u)
{
  c3_h num_h;

  if ( c3n == _pi_u.ok_o ) return;

  if ( c3n == _mi_number(som, &num_h) ) {
    _pi_u.ok_o = c3n;
    return;
  }

  _mi_u.num_u[num_h - 1].use_h++;
  _mi_list_put(lis_u, num_h);
}

/* _mi_number_slot(): number the nouns under hashtable slot [sot], in
**                    the order _mi_emit_slot() reads them.
*/
static void
_mi_number_slot(u3h_slot sot, c3_w lef_w)
{
  if ( c3y == u3h_slot_is_null(sot) ) return;

  if ( c3y == u3h_slot_is_noun(sot) ) {
    _mi_number_ref(u3h_slot_to_noun(sot), &_mi_u.hot_u);
  }
  else {
    u3_post nod_p = u3a_outa(u3h_slot_to_node(sot));

    if ( !lef_w ) {
      u3h_buck* hab_u = u3to(u3h_buck, nod_p);

      for ( c3_w i_w = 0; i_w < hab_u->len_h; i_w++ ) {
        _mi_number_ref(u3h_slot_to_noun(hab_u->sot_w[i_w]), &_mi_u.hot_u);
      }
    }
    else {
      u3h_node* han_u = u3to(u3h_node, nod_p);
      c3_w      len_w = c3_pc_w((c3_w)han_u->map_h);

      for ( c3_w i_w = 0; i_w < len_w; i_w++ ) {
        _mi_number_slot(han_u->sot_w[i_w], lef_w - 5);
      }
    }
  }
}

static void
_mi_number_noun_v(u3a_pack_vis* vis_u, u3_noun* som)
{
  _mi_number_ref(*som, &_mi_u.rot_u);
}

static void
_mi_number_har_v(u3a_pack_vis* vis_u, u3_post* har_p)
{
  if ( *har_p ) {
    u3h_root* har_u = u3to(u3h_root, *har_p);

    for ( c3_w i_w = 0; i_w < 64; i_w++ ) {
      _mi_number_slot(har_u->sot_w[i_w], 25);
    }
  }
}

/* emit
*/
static inline u3_noun
_mi_new(c3_h num_h)
{
  return _mi_u.num_u[num_h - 1].new;
}

/* _mi_close(): write the open page of class [bit_g]. a page with room
**              left is its class's last.
*/
static void
_mi_close(c3_g bit_g)
{
  const u3a_hunk_dose* hun_u = &(u3a_Hunk[bit_g]);
  c3_w    fre_w = hun_u->tot_s - _mi_u.opn_u[bit_g].pos_w;
  u3_post rec_p = _pi_crag(_mi_u.opn_u[bit_g].buf_w, _mi_u.opn_u[bit_g].pag_w,
                           bit_g, fre_w);

  if ( fre_w ) {
    u3_assert( !_pi_u.rec_u[bit_g].wee_p );
    _pi_u.rec_u[bit_g].wee_p = rec_p;
  }

  _pi_write(_pi_u.bas_w + _mi_u.opn_u[bit_g].pag_w, _mi_u.opn_u[bit_g].buf_w, 1);
}

/* _mi_chunk(): a chunk of [len_w] words, at most half a page, in the open
**              page of its class: its new post, and in [dst_w] where to
**              write it until the page is written.
*/
static u3_post
_mi_chunk(c3_w len_w, c3_w** dst_w)
{
  c3_g bit_g = (c3_g)c3_bits_word(c3_max(len_w, u3a_minimum) - 1) - u3a_min_log;
  const u3a_hunk_dose* hun_u = &(u3a_Hunk[bit_g]);
  c3_w pos_w;

  if ( _mi_u.opn_u[bit_g].liv_t && (hun_u->tot_s == _mi_u.opn_u[bit_g].pos_w) ) {
    _mi_close(bit_g);
    _mi_u.opn_u[bit_g].liv_t = 0;
  }

  //  NB: a class whose record is kept apart starts at chunk 0
  //
  if ( !_mi_u.opn_u[bit_g].liv_t ) {
    if ( !_mi_u.opn_u[bit_g].buf_w ) {
      _mi_u.opn_u[bit_g].buf_w = c3_malloc(_PI_PB);
    }
    memset(_mi_u.opn_u[bit_g].buf_w, 0, _PI_PB);
    _mi_u.opn_u[bit_g].pag_w = _pi_u.nex_w++;
    _mi_u.opn_u[bit_g].pos_w = hun_u->hun_s;
    _mi_u.opn_u[bit_g].liv_t = 1;
  }

  pos_w  = _mi_u.opn_u[bit_g].pos_w++;
  *dst_w = _mi_u.opn_u[bit_g].buf_w + (pos_w << hun_u->log_s);
  return page_to_post(_mi_u.opn_u[bit_g].pag_w) + (pos_w << hun_u->log_s);
}

/* _mi_pages(): the indirect atom [som] of [len_w] words, more than half a
**              page, in pages of its own, with [use_h] and [mug_h].
*/
static u3_post
_mi_pages(u3_atom som, c3_w len_w, c3_h use_h, c3_h mug_h)
{
  c3_w pgs_w = (len_w + (_PI_PW - 1)) >> u3a_page;
  c3_w new_w = _pi_u.nex_w;
  c3_w hed_w[2] = { use_h, mug_h };

  _pi_u.nex_w += pgs_w;

  for ( c3_w i_w = 0; i_w < pgs_w; i_w++ ) {
    _pi_dir_set(new_w + i_w, i_w ? u3a_rest_pg : u3a_head_pg);
  }

  //  the source is pages too, as many or more
  //
  if ( pgs_w >= _PI_BIG ) {
    _pi_write(_pi_u.bas_w + new_w, u3a_to_ptr(som), pgs_w);
  }
  else {
    c3_w* buf_w = c3_malloc((c3_z)pgs_w * _PI_PB);

    memcpy(buf_w, u3a_to_ptr(som), (c3_z)len_w * sizeof(c3_w));
    memset(buf_w + len_w, 0, ((c3_z)pgs_w * _PI_PW - len_w) * sizeof(c3_w));
    _pi_write(_pi_u.bas_w + new_w, buf_w, pgs_w);
    c3_free(buf_w);
  }

  STATIC_ASSERT( 0 == offsetof(u3a_atom, use_w), "atom header: use_w" );
  STATIC_ASSERT( sizeof(c3_w) == offsetof(u3a_atom, mug_w), "atom header: mug_w" );
  _pi_write_at((c3_d)(_pi_u.bas_w + new_w) * _PI_PB, hed_w, sizeof(hed_w));

  return page_to_post(new_w);
}

/* _mi_emit(): write number [num_h].
*/
static void
_mi_emit(c3_h num_h)
{
  _mi_numb* num_u = &_mi_u.num_u[num_h - 1];

  if ( num_u->rit_h ) {
    c3_w*     dst_w;
    u3_post   new_p = _mi_chunk(c3_wiseof(u3a_cell), &dst_w);
    u3a_cell* cel_u = (void*)dst_w;

    u3_assert( num_u->use_h );
    cel_u->use_w = num_u->use_h;
    cel_u->mug_w = num_u->mug_h;
    cel_u->hed   = _mi_new((c3_h)num_u->lef);
    cel_u->tel   = _mi_new(num_u->rit_h);
    num_u->new   = u3a_to_pom(new_p);
  }
  else if ( c3y == u3a_is_cat(num_u->lef) ) {
    num_u->new = num_u->lef;
  }
  else {
    u3a_atom* vat_u = u3a_to_ptr(num_u->lef);
    c3_w      len_w = c3_wiseof(u3a_atom) + vat_u->len_w;
    u3_post   new_p;

    u3_assert( num_u->use_h );

    if ( len_w > (((c3_w)1) << (u3a_page - 1)) ) {
      new_p = _mi_pages(num_u->lef, len_w, num_u->use_h, num_u->mug_h);
    }
    else {
      c3_w*     dst_w;
      u3a_atom* dat_u;

      new_p = _mi_chunk(len_w, &dst_w);
      dat_u = (void*)dst_w;
      memcpy(dat_u, vat_u, (c3_z)len_w * sizeof(c3_w));
      dat_u->use_w = num_u->use_h;
      dat_u->mug_w = num_u->mug_h;
    }

    num_u->new = u3a_to_pug(new_p);
  }
}

static u3h_slot _mi_emit_slot(u3h_slot sot, c3_w lef_w);

/* _mi_slot_noun(): the next hashtable slot noun's new slot, keeping
**                  [sot]'s warm bit.
*/
static inline u3h_slot
_mi_slot_noun(u3h_slot sot)
{
  c3_t     war_t = ( c3y == u3h_slot_is_warm(sot) );
  u3h_slot neu   = u3h_noun_to_slot(_mi_new(_mi_list_get(&_mi_u.hot_u)));
  return war_t ? neu : u3h_noun_be_cold(neu);
}

/* _mi_emit_node(): write the hashtable node or bucket ([lef_w] 0) at
**                  [nod_p], after its children. produces its new post.
*/
static u3_post
_mi_emit_node(u3_post nod_p, c3_w lef_w)
{
  c3_w*   dst_w;
  u3_post new_p;

  if ( !lef_w ) {
    u3h_buck* hab_u = u3to(u3h_buck, nod_p);
    u3h_buck* bab_u;
    c3_w      len_w = hab_u->len_h;

    new_p = _mi_chunk(c3_wiseof(u3h_buck) + (len_w * c3_wiseof(u3h_slot)), &dst_w);
    bab_u = (void*)dst_w;
    memcpy(bab_u, hab_u, offsetof(u3h_buck, sot_w));

    for ( c3_w i_w = 0; i_w < len_w; i_w++ ) {
      bab_u->sot_w[i_w] = _mi_slot_noun(hab_u->sot_w[i_w]);
    }
  }
  else {
    u3h_node* han_u = u3to(u3h_node, nod_p);
    u3h_node* nan_u;
    c3_w      len_w = c3_pc_w((c3_w)han_u->map_h);
    u3h_slot  sot_w[32];

    u3_assert( len_w <= 32 );

    //  the children first: writing them may write out the page this
    //  node would be in
    //
    for ( c3_w i_w = 0; i_w < len_w; i_w++ ) {
      sot_w[i_w] = _mi_emit_slot(han_u->sot_w[i_w], lef_w - 5);
    }

    new_p = _mi_chunk(c3_wiseof(u3h_node) + (len_w * c3_wiseof(u3h_slot)), &dst_w);
    nan_u = (void*)dst_w;
    memcpy(nan_u, han_u, offsetof(u3h_node, sot_w));
    memcpy(nan_u->sot_w, sot_w, (c3_z)len_w * sizeof(u3h_slot));
  }

  return new_p;
}

static u3h_slot
_mi_emit_slot(u3h_slot sot, c3_w lef_w)
{
  if ( c3y == u3h_slot_is_null(sot) ) {
    return sot;
  }
  else if ( c3y == u3h_slot_is_noun(sot) ) {
    return _mi_slot_noun(sot);
  }
  else {
    u3_post new_p = _mi_emit_node(u3a_outa(u3h_slot_to_node(sot)), lef_w);
    return u3h_node_to_slot(u3a_into(new_p));
  }
}

static void
_mi_emit_noun_v(u3a_pack_vis* vis_u, u3_noun* som)
{
}

static void
_mi_emit_har_v(u3a_pack_vis* vis_u, u3_post* har_p)
{
  u3_post new_p = 0;

  if ( *har_p ) {
    u3h_root* har_u = u3to(u3h_root, *har_p);
    u3h_root* rah_u;
    u3h_slot  sot_w[64];
    c3_w*     dst_w;

    for ( c3_w i_w = 0; i_w < 64; i_w++ ) {
      sot_w[i_w] = _mi_emit_slot(har_u->sot_w[i_w], 25);
    }

    new_p = _mi_chunk(c3_wiseof(u3h_root), &dst_w);
    rah_u = (void*)dst_w;
    memcpy(rah_u, har_u, offsetof(u3h_root, sot_w));
    memcpy(rah_u->sot_w, sot_w, sizeof(sot_w));
  }

  _mi_list_put(&_mi_u.har_u, new_p);
}

/* roots, in the new road's struct
*/
static void
_mi_reloc_noun_v(u3a_pack_vis* vis_u, u3_noun* som)
{
  u3_noun* new = _pi_rot_off(vis_u->ptr_v, som);
  *new = _mi_new(_mi_list_get(&_mi_u.rot_u));
}

static void
_mi_reloc_har_v(u3a_pack_vis* vis_u, u3_post* har_p)
{
  u3_post* new_p = _pi_rot_off(vis_u->ptr_v, har_p);
  *new_p = _mi_list_get(&_mi_u.har_u);
}

/* u3a_meld_image(): write the home road, canonicalized and packed, to
**                   [fid_i] (a new image), reading the loom only.
**                   produces the image's pages, or 0 if it couldn't be
**                   written; the loom is as it was either way.
*/
c3_w
u3a_meld_image(c3_i fid_i, u3a_pack_roots_f rot_f)
{
  c3_w len_w = HEAP.len_w;
  c3_w tot_w = 0;
  c3_w dir_w, dis_w;

  u3_assert( &(u3H->rod_u) == u3R );
  u3_assert( 1 == HEAP.dir_ws );
  u3_assert( !(u3R->rut_p & (_PI_PW - 1)) );
  u3_assert( !u3R->cel.cel_p );

  memset(&_pi_u, 0, sizeof(_pi_u));
  _pi_u.ok_o  = c3y;
  _pi_u.fid_i = fid_i;
  _pi_u.bas_w = u3R->rut_p >> u3a_page;

  memset(&_mi_u, 0, sizeof(_mi_u));
  {
    c3_d key_d[2];

    if ( 0 != ent_getentropy(key_d, sizeof(key_d)) ) {
      fprintf(stderr, "meld: image: no entropy for a key: %s\r\n",
                      strerror(errno));
      u3_assert(!"meld: image: entropy");
    }

    _mi_u.key_d[0] = key_d[0];
    _mi_u.key_d[1] = key_d[1] | 1;
  }
  _mi_u.num_u = _mi_alloc("numbers", 0, ((c3_z)1 << 20) * sizeof(_mi_numb), 0);
  _mi_u.cap_h = (c3_h)1 << 20;
  _mi_u.sen_u = _mi_alloc("cells seen", 0, ((c3_z)1 << 16) * sizeof(_mi_seen), 1);
  _mi_u.sec_w = (c3_w)1 << 16;
  _mi_u.sot_u = _mi_alloc("hash slots", 0, ((c3_z)1 << 16) * sizeof(_mi_slot), 1);
  _mi_u.soc_w = (c3_w)1 << 16;

  //  number everything the roots reach
  //
  {
    u3a_pack_vis vis_u = { _mi_number_noun_v, _mi_number_har_v, 0 };
    rot_f(&vis_u);
  }

  c3_free(_mi_u.sen_u);
  c3_free(_mi_u.sot_u);
  _mi_u.sen_u = 0;
  _mi_u.sot_u = 0;
  _mi_u.sec_w = 0;
  _mi_u.soc_w = 0;

  if ( c3n == _pi_u.ok_o ) {
    fprintf(stderr, "meld: image: walk out of room\r\n");
    goto done;
  }

  _pi_u.dic_w = len_w + 64;
  _pi_u.dir_p = _mi_alloc("directory", 0,
                          (c3_z)_pi_u.dic_w * sizeof(u3_post), 1);

  //  the nouns, in postorder
  //
  for ( c3_h num_h = 1; num_h <= _mi_u.len_h; num_h++ ) {
    _mi_emit(num_h);
  }

  //  the hashtables, then the open pages
  //
  {
    u3a_pack_vis vis_u = { _mi_emit_noun_v, _mi_emit_har_v, 0 };
    rot_f(&vis_u);
  }
  u3_assert( _mi_u.hot_u.nex_w == _mi_u.hot_u.len_w );

  for ( c3_g bit_g = 0; bit_g < u3a_crag_no; bit_g++ ) {
    if ( _mi_u.opn_u[bit_g].liv_t ) {
      _mi_close(bit_g);
      _mi_u.opn_u[bit_g].liv_t = 0;
    }
  }

  {
    c3_w dat_w = _pi_u.nex_w;

    dis_w = _pi_tail(rot_f, _mi_reloc_noun_v, _mi_reloc_har_v, &dir_w);
    u3_assert( _mi_u.rot_u.nex_w == _mi_u.rot_u.len_w );
    u3_assert( _mi_u.har_u.nex_w == _mi_u.har_u.len_w );

    if ( c3y == _pi_u.ok_o ) {
      tot_w = _pi_u.bas_w + dir_w + dis_w;

      fprintf(stderr, "meld: image: %" PRIc3_w " heap pages to %" PRIc3_w
                      " (%" PRIc3_w " of records, %" PRIc3_w " of directory)\r\n",
                      len_w, dir_w + dis_w, dir_w - dat_w, dis_w);
    }
  }

done:
  for ( c3_g bit_g = 0; bit_g < u3a_crag_no; bit_g++ ) {
    c3_free(_mi_u.opn_u[bit_g].buf_w);
  }
  c3_free(_mi_u.sen_u);
  c3_free(_mi_u.sot_u);
  c3_free(_mi_u.num_u);
  _mi_list_free(&_mi_u.hot_u);
  _mi_list_free(&_mi_u.rot_u);
  _mi_list_free(&_mi_u.har_u);
  c3_free(_pi_u.dir_p);

  return tot_w;
}
