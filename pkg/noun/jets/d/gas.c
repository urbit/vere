/// @file

#include "gas.h"
#include "jets/q.h"

/* _gas_row: a list item and the mug of its key.
*/
typedef struct {
  u3_noun tem;
  c3_h    mug_h;
} _gas_row;

/* _gas_fram: a node on the open right spine.
*/
typedef struct {
  u3_noun tem;
  u3_noun lef;
  c3_h    pri_h;
} _gas_fram;

/* _gas_key(): the key of an item.
*/
static inline u3_noun
_gas_key(u3_noun tem, c3_t map_t)
{
  return map_t ? u3h(tem) : tem;
}

/* _gas_run(): the next item of [*lit], which moves past it.
**
**   items that follow with the identical key are passed over too,
**   and the last of them is the one produced: in a map its value
**   is the one that stays.
*/
static u3_noun
_gas_run(u3_noun* lit, c3_t map_t)
{
  u3_noun tem = u3h(*lit);
  u3_noun key = _gas_key(tem, map_t);
  u3_noun nex;

  *lit = u3t(*lit);

  while ( u3_nul != *lit ) {
    nex = u3h(*lit);

    if ( key != _gas_key(nex, map_t) ) {
      break;
    }

    tem  = nex;
    *lit = u3t(*lit);
  }

  return tem;
}

/* _gas_before(): [a] is not after [b]: by mug, then by +dor.
*/
static c3_t
_gas_before(_gas_row a, _gas_row b, c3_t map_t)
{
  if ( a.mug_h != b.mug_h ) {
    return a.mug_h < b.mug_h;
  }
  else {
    u3_noun k_a = _gas_key(a.tem, map_t);
    u3_noun k_b = _gas_key(b.tem, map_t);

    return (k_a == k_b) || (c3y == u3qc_dor(k_a, k_b));
  }
}

/* _gas_sort(): stable merge sort, for short lists and for rows
** of one mug. [tmp_u] has room for [len_z] rows.
*/
static void
_gas_sort(_gas_row* row_u, _gas_row* tmp_u, c3_z len_z, c3_t map_t)
{
  c3_z mid_z = len_z / 2;
  c3_z   l_z = 0;
  c3_z   r_z = mid_z;
  c3_z   i_z = 0;

  if ( len_z < 2 ) {
    return;
  }

  _gas_sort(row_u, tmp_u, mid_z, map_t);
  _gas_sort(row_u + mid_z, tmp_u + mid_z, len_z - mid_z, map_t);

  if ( _gas_before(row_u[mid_z - 1], row_u[mid_z], map_t) ) {
    return;
  }

  while ( (l_z < mid_z) && (r_z < len_z) ) {
    tmp_u[i_z++] = _gas_before(row_u[l_z], row_u[r_z], map_t)
                   ? row_u[l_z++]
                   : row_u[r_z++];
  }

  while ( l_z < mid_z ) {
    tmp_u[i_z++] = row_u[l_z++];
  }

  memcpy(row_u, tmp_u, i_z * sizeof(*row_u));
}

/* _gas_radix(): sort by mug in four stable passes of a byte each,
** then sort the rows of each mug. [tmp_u] has room for [len_z] rows.
*/
static void
_gas_radix(_gas_row* row_u, _gas_row* tmp_u, c3_z len_z, c3_t map_t)
{
  _gas_row* swp_u;
  c3_z      bin_z[256];
  c3_z      i_z, k_z, beg_z, num_z, end_z;
  c3_w      sif_w;

  for ( sif_w = 0; sif_w < 32; sif_w += 8 ) {
    memset(bin_z, 0, sizeof(bin_z));

    for ( i_z = 0; i_z < len_z; i_z++ ) {
      bin_z[(row_u[i_z].mug_h >> sif_w) & 255]++;
    }

    beg_z = 0;

    for ( k_z = 0; k_z < 256; k_z++ ) {
      num_z      = bin_z[k_z];
      bin_z[k_z] = beg_z;
      beg_z     += num_z;
    }

    for ( i_z = 0; i_z < len_z; i_z++ ) {
      tmp_u[bin_z[(row_u[i_z].mug_h >> sif_w) & 255]++] = row_u[i_z];
    }

    //  four passes: the rows end where they began
    //
    swp_u = row_u;
    row_u = tmp_u;
    tmp_u = swp_u;
  }

  for ( beg_z = 0; beg_z < len_z; beg_z = end_z ) {
    end_z = beg_z + 1;

    while ( (end_z < len_z) && (row_u[end_z].mug_h == row_u[beg_z].mug_h) ) {
      end_z++;
    }

    if ( (end_z - beg_z) > 1 ) {
      _gas_sort(row_u + beg_z, tmp_u, end_z - beg_z, map_t);
    }
  }
}

/* _gas_close(): close the node on top of the spine over [rit].
*/
static u3_noun
_gas_close(u3a_pile* pil_u, u3_noun rit)
{
  _gas_fram* fam_u = u3a_peek(pil_u);
  u3_noun      pro = u3nt(fam_u->tem, fam_u->lef, rit);

  u3a_drop(pil_u);
  return pro;
}

/* _gas_tree(): the treap of sorted rows; their items are consumed.
**
**   in key order only the right spine is open. each row closes the
**   nodes on it that lose to it in heap order, once each, and takes
**   the last one closed as its left branch.
*/
static u3_noun
_gas_tree(_gas_row* row_u, c3_z len_z, c3_t map_t)
{
  u3a_pile   pil_u;
  _gas_fram* fam_u;
  u3_noun    tem, key, lef;
  u3_noun      pro = u3_nul;
  c3_h       pri_h;
  c3_z         i_z;

  u3a_pile_prep(&pil_u, sizeof(*fam_u), __alignof__(*fam_u));

  for ( i_z = 0; i_z < len_z; i_z++ ) {
    tem = row_u[i_z].tem;
    key = _gas_key(tem, map_t);

    //  of rows with equal keys, the last stays
    //
    if (  ((i_z + 1) < len_z)
       && (row_u[i_z].mug_h == row_u[i_z + 1].mug_h)
       && (c3y == u3r_sing(key, _gas_key(row_u[i_z + 1].tem, map_t))) )
    {
      u3z(tem);
      continue;
    }

    pri_h = u3r_mug_word(row_u[i_z].mug_h);
    lef   = u3_nul;

    while ( c3n == u3a_pile_done(&pil_u) ) {
      fam_u = u3a_peek(&pil_u);

      if (  (fam_u->pri_h < pri_h)
         || (  (fam_u->pri_h == pri_h)
            && (c3y == u3qc_dor(_gas_key(fam_u->tem, map_t), key)) ) )
      {
        break;
      }

      lef = _gas_close(&pil_u, lef);
    }

    fam_u  = u3a_push(&pil_u);
    *fam_u = (_gas_fram){ tem, lef, pri_h };
  }

  while ( c3n == u3a_pile_done(&pil_u) ) {
    pro = _gas_close(&pil_u, pro);
  }

  return pro;
}

/* u3qdi_gas_list(): the set, or the map if [map_t], of a list that
** isn't empty. [lit] is retained.
*/
u3_noun
u3qdi_gas_list(u3_noun lit, c3_t map_t)
{
  enum { sml_e = 32 };

  _gas_row  loc_u[2 * sml_e];
  _gas_row* row_u;
  _gas_row* tmp_u;
  u3_noun   res = lit;
  u3_noun   tem = u3_nul;
  u3_noun   pro;
  c3_z    len_z = 0;
  c3_z      i_z;

  while ( u3_nul != res ) {
    tem = _gas_run(&res, map_t);
    len_z++;
  }

  if ( 1 == len_z ) {
    return u3nt(u3k(tem), u3_nul, u3_nul);
  }

  if ( len_z > ((SIZE_MAX - 256) / (2 * sizeof(*row_u))) ) {
    u3m_bail(c3__meme);
  }

  row_u = ( len_z <= sml_e ) ? loc_u : u3a_malloc(2 * len_z * sizeof(*row_u));
  tmp_u = row_u + len_z;

  for ( i_z = 0; i_z < len_z; i_z++ ) {
    tem        = _gas_run(&lit, map_t);
    row_u[i_z] = (_gas_row){ u3k(tem), u3r_mug(_gas_key(tem, map_t)) };
  }

  if ( len_z <= sml_e ) {
    _gas_sort(row_u, tmp_u, len_z, map_t);
  }
  else {
    _gas_radix(row_u, tmp_u, len_z, map_t);
  }

  pro = _gas_tree(row_u, len_z, map_t);

  if ( row_u != loc_u ) {
    u3a_free(row_u);
  }

  return pro;
}
