/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"


//  c3_w must be able to represent all possible list lengths
//
static_assert( (c3_w_max > u3a_cells),
               "length precision" );

static_assert(
  (u3a_cells < (SIZE_MAX / (3 * sizeof(u3_noun)))),
  "allocation size overflow"
);

//  a range waiting to be sorted
//
typedef struct {
  u3_noun* arr_u;
  c3_w     len_w;
} _sort_todo;

/* _quicksort(): +sort's head-pivot quicksort, comparison for comparison.
**
**   The ranges left to sort wait on [tod_u], not on the C stack: input
**   that is already in order makes one partition per item, so recursion
**   would be as deep as the list is long. Each range is partitioned, its
**   left side sorted, then its right side, as the recursion did. Pending
**   ranges are disjoint and hold two items or more, so [tod_u] needs
**   room for half the list.
*/
static void
_quicksort(u3_noun* restrict arr_u,
    c3_w len_w,
    u3_noun* restrict lef_u,
    u3_noun* restrict rit_u,
    _sort_todo* tod_u,
    u3j_site* sit_u)
{
  c3_w top_w = 0;

  while ( 1 ) {
    if ( len_w <= 1 ) {
      if ( 0 == top_w ) return;
      top_w--;
      arr_u = tod_u[top_w].arr_u;
      len_w = tod_u[top_w].len_w;
      continue;
    }

    u3_noun pivot = arr_u[0];
    c3_w lef_w = 0, rit_w = 0;
    for (c3_w i_w = 1; i_w < len_w; i_w++)
    {
      u3_noun sam = u3nc(u3k(arr_u[i_w]), u3k(pivot));
      c3_o hoz_o = u3x_loob(u3j_gate_slam(sit_u, sam));
      if ( _(hoz_o) )
      {
        lef_u[lef_w++] = arr_u[i_w];
      }
      else
      {
        rit_u[rit_w++] = arr_u[i_w];
      }
    }

    arr_u[lef_w] = pivot;
    memcpy(arr_u,             lef_u, lef_w * sizeof(u3_noun));
    memcpy(arr_u + lef_w + 1, rit_u, rit_w * sizeof(u3_noun));

    if ( 1 < rit_w ) {
      tod_u[top_w].arr_u = arr_u + lef_w + 1;
      tod_u[top_w].len_w = rit_w;
      top_w++;
    }
    len_w = lef_w;
  }
}

//  RETAINS list, transfers product
//
static u3_noun
_sort(u3j_site* sit_u, u3_noun list)
{
  if (u3_nul == list) return u3_nul;

  c3_w len_w = 1;
  {
    u3_noun t = u3t(list);
    while (u3_nul != t)
    {
      ++len_w; t = u3t(t);
    }
  }

  if (1 == len_w) return u3k(list);
  u3_noun* arr_u = u3a_malloc(sizeof(u3_noun) * len_w * 3);
  u3_noun* lef_u = arr_u + len_w;
  u3_noun* rit_u = lef_u + len_w;
  for (c3_w i_w = 0; i_w < len_w; i_w++)
  {
    //  inlined u3r_cell without any checks
    //  since the list was already validated and measured
    //
    u3a_cell* cel_u = u3a_to_ptr(list);
    arr_u[i_w] = u3k(cel_u->hed);
    list = cel_u->tel;
  }

  _sort_todo* tod_u = u3a_malloc(sizeof(_sort_todo) * (len_w / 2));
  _quicksort(arr_u, len_w, lef_u, rit_u, tod_u, sit_u);
  u3a_free(tod_u);

  u3_noun pro = u3_nul;
  for (c3_w i_w = len_w; i_w--;)
  {
    pro = u3nc(arr_u[i_w], pro);
  }
  
  u3a_free(arr_u);

  return pro;
}

u3_noun
u3qb_sort_135(u3_noun a,
              u3_noun b)
{
  u3_noun  pro;
  u3j_site sit_u;
  u3j_gate_prep(&sit_u, u3k(b));
  pro = _sort(&sit_u, a);
  u3j_gate_lose(&sit_u);
  return pro;
}

u3_noun
u3wb_sort_135(u3_noun cor)
{
  u3_noun a, b;

  a = u3h(u3h(u3t(cor)));
  b = u3t(u3h(u3t(cor)));
  return u3qb_sort_135(a, b);
}

/* _merge_before(): (b a c), the gate's answer: whether [a] goes before [c].
*/
static inline c3_t
_merge_before(u3j_site* sit_u, u3_noun a, u3_noun c)
{
  return _(u3x_loob(u3j_gate_slam(sit_u, u3nc(u3k(a), u3k(c)))));
}

/* _merge_sort(): +sort's natural merge sort, comparison for comparison.
**
**   The list is cut into runs where the order turns, comparing each
**   item with the one before it, left to right; a descending run is
**   reversed. Then each pass merges the runs in pairs, left to right,
**   an odd last run carried over, until one is left. A merge takes the
**   right item first if (b right left). [run_w] holds the runs' starts
**   and, after them, the end of the list.
**
**   RETAINS list, transfers product
*/
static u3_noun
_merge_sort(u3j_site* sit_u, u3_noun list)
{
  if ( u3_nul == list ) return u3_nul;

  c3_w len_w = 1;
  {
    u3_noun t = u3t(list);
    while ( u3_nul != t ) {
      ++len_w; t = u3t(t);
    }
  }

  if ( 1 == len_w ) return u3k(list);

  //  items are borrowed from [list] until the product is made
  //
  u3_noun* bas_u = u3a_malloc(sizeof(u3_noun) * len_w * 2);
  u3_noun* arr_u = bas_u;
  u3_noun* tmp_u = bas_u + len_w;
  c3_w*    run_w = u3a_malloc(sizeof(c3_w) * (len_w + 1));
  {
    u3_noun t = list;
    for ( c3_w i_w = 0; i_w < len_w; i_w++ ) {
      u3a_cell* cel_u = u3a_to_ptr(t);
      arr_u[i_w] = cel_u->hed;
      t = cel_u->tel;
    }
  }

  c3_w num_w = 0;
  c3_t rev_t = 0;
  {
    c3_w i_w = 0;

    while ( i_w < len_w ) {
      run_w[num_w++] = i_w;

      if ( i_w + 1 == len_w ) break;

      c3_t dec_t = _merge_before(sit_u, arr_u[i_w + 1], arr_u[i_w]);
      c3_w j_w   = i_w + 2;

      while (  (j_w < len_w)
            && (dec_t == _merge_before(sit_u, arr_u[j_w], arr_u[j_w - 1])) )
      {
        j_w++;
      }

      if ( dec_t ) {
        rev_t = 1;
        for ( c3_w l_w = i_w, r_w = j_w - 1; l_w < r_w; l_w++, r_w-- ) {
          u3_noun tem = arr_u[l_w];
          arr_u[l_w]  = arr_u[r_w];
          arr_u[r_w]  = tem;
        }
      }
      i_w = j_w;
    }
    run_w[num_w] = len_w;
  }

  u3_noun pro;

  if ( (1 == num_w) && !rev_t ) {
    pro = u3k(list);
  }
  else {
    while ( 1 < num_w ) {
      c3_w new_w = 0, r_w = 0;

      for ( ; r_w + 1 < num_w; r_w += 2 ) {
        c3_w lo_w = run_w[r_w], mid_w = run_w[r_w + 1], hi_w = run_w[r_w + 2];
        c3_w l_w  = lo_w, m_w = mid_w, o_w = lo_w;

        while ( (l_w < mid_w) && (m_w < hi_w) ) {
          if ( _merge_before(sit_u, arr_u[m_w], arr_u[l_w]) ) {
            tmp_u[o_w++] = arr_u[m_w++];
          }
          else {
            tmp_u[o_w++] = arr_u[l_w++];
          }
        }
        memcpy(tmp_u + o_w, arr_u + l_w, (mid_w - l_w) * sizeof(u3_noun));
        o_w += mid_w - l_w;
        memcpy(tmp_u + o_w, arr_u + m_w, (hi_w - m_w) * sizeof(u3_noun));

        run_w[new_w++] = lo_w;
      }

      if ( r_w < num_w ) {
        c3_w lo_w = run_w[r_w], hi_w = run_w[r_w + 1];
        memcpy(tmp_u + lo_w, arr_u + lo_w, (hi_w - lo_w) * sizeof(u3_noun));
        run_w[new_w++] = lo_w;
      }

      run_w[new_w] = len_w;
      num_w = new_w;

      u3_noun* tem_u = arr_u;
      arr_u = tmp_u;
      tmp_u = tem_u;
    }

    pro = u3_nul;
    for ( c3_w i_w = len_w; i_w--; ) {
      pro = u3nc(u3k(arr_u[i_w]), pro);
    }
  }

  u3a_free(bas_u);
  u3a_free(run_w);

  return pro;
}

u3_noun
u3qb_sort(u3_noun a,
          u3_noun b)
{
  u3_noun  pro;
  u3j_site sit_u;

  //  the formula reads the gate only to compare two items
  //
  if ( (u3_nul == a) || (u3_nul == u3t(a)) ) {
    return u3k(a);
  }

  u3j_gate_prep(&sit_u, u3k(b));
  pro = _merge_sort(&sit_u, a);
  u3j_gate_lose(&sit_u);
  return pro;
}

u3_noun
u3wb_sort(u3_noun cor)
{
  u3_noun a, b;

  a = u3h(u3h(u3t(cor)));
  b = u3t(u3h(u3t(cor)));
  return u3qb_sort(a, b);
}
