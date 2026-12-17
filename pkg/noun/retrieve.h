/// @file

#ifndef U3_RETRIEVE_H
#define U3_RETRIEVE_H

#include "c3/c3.h"
#include "allocate.h"
#include "error.h"
#include "gmp.h"
#include "types.h"

    /** u3r_*: read without ever crashing.
    **/

      /* u3r_cell(): factor (a) as a cell (b c).
      */
        inline c3_o
        u3r_cell(u3_noun a, u3_noun* b, u3_noun* c)
        {
          u3a_cell* cel_u;

          u3_assert(u3_none != a);

          if ( c3y == u3a_is_cell(a) ) {
            cel_u = u3a_to_ptr(a);
            if ( b ) *b = cel_u->hed;
            if ( c ) *c = cel_u->tel;
            return c3y;
          }
          else {
            return c3n;
          }
        }

      /* u3r_trel(): factor (a) as a trel (b c d).
      */
        inline c3_o
        u3r_trel(u3_noun a, u3_noun *b, u3_noun *c, u3_noun *d)
        {
          u3_noun guf;

          if ( (c3y == u3r_cell(a, b, &guf)) &&
               (c3y == u3r_cell(guf, c, d)) ) {
            return c3y;
          }
          else {
            return c3n;
          }
        }

      /* u3r_qual(): factor (a) as a qual (b c d e).
      */
        inline c3_o
        u3r_qual(u3_noun  a,
                 u3_noun* b,
                 u3_noun* c,
                 u3_noun* d,
                 u3_noun* e)
        {
          u3_noun guf;

          if ( (c3y == u3r_cell(a, b, &guf)) &&
               (c3y == u3r_trel(guf, c, d, e)) ) {
            return c3y;
          }
          else return c3n;
        }

      /* u3r_quil(): factor (a) as a quil (b c d e f).
      */
        inline c3_o
        u3r_quil(u3_noun  a,
                 u3_noun* b,
                 u3_noun* c,
                 u3_noun* d,
                 u3_noun* e,
                 u3_noun* f)
        {
          u3_noun guf;

          if ( (c3y == u3r_cell(a, b, &guf)) &&
               (c3y == u3r_qual(guf, c, d, e, f)) ) {
            return c3y;
          }
          else return c3n;
        }

      /* u3r_hext(): factor (a) as a hext (b c d e f g)
      */
        inline c3_o
        u3r_hext(u3_noun  a,
                 u3_noun* b,
                 u3_noun* c,
                 u3_noun* d,
                 u3_noun* e,
                 u3_noun* f,
                 u3_noun* g)
        {
          u3_noun guf;

          if ( (c3y == u3r_cell(a, b, &guf)) &&
               (c3y == u3r_quil(guf, c, d, e, f, g)) ) {
            return c3y;
          }
          else return c3n;
        }

      /* u3r_cat: assert direct atom
      */
        inline u3_atom
        u3r_cat(u3_noun a)
        {
          return ( c3y == u3a_is_cat(a) ) ? a : u3m_bail(c3__fail);
        }

      /* u3r_at(): fragment `a` of `b`, or u3_none.
      */
        u3_weak
        u3r_at(u3_atom a, u3_weak b);

      /* u3r_mean():
      **
      **   Attempt to deconstruct `a` by axis, noun pairs.
      **   Axes must be sorted in tree order.
      */
        typedef struct {c3_w axe_w; u3_noun* som;} u3r_mean_pair;

        c3_o
        u3r_vmean(u3_noun a, u3r_mean_pair pairs[], c3_z len_z);

#       define u3r_mean(a, ...) ({                                      \
          u3r_mean_pair _pairs[] = {__VA_ARGS__};                       \
          u3r_vmean(a, _pairs, sizeof(_pairs) / sizeof(u3r_mean_pair)); \
        })

      /* u3r_mug_both(): Join two mugs.
      */
        c3_h
        u3r_mug_both(c3_h lef_h, c3_h rit_h);

      /* u3r_peek: the words of an indirect atom, wherever they are.
      */
        typedef struct {
          c3_w        len_w;
          const c3_w* buf_w;
        } u3r_peek;

      /* u3r_far_words(): the words of a far atom, [*len_w] of them:
      **   mapped, until the event ends (see u3f_tidy()).
      */
        const c3_w*
        u3r_far_words(const u3a_atom* vat_u, c3_w* len_w);

      /* u3r_far_bytes(): the bytes of a far atom, [*len_d] of them:
      **   mapped, until the event ends.
      */
        const c3_y*
        u3r_far_bytes(const u3a_atom* vat_u, c3_d* len_d);

      /* u3r_look(): the words of [vat_u], at [pek_u], which is produced.
      **   in place of reading [len_w] and [buf_w] of an atom, which
      **   aren't its words if it's far (see u3a_far).
      */
        static inline const u3r_peek*
        u3r_look(u3r_peek* pek_u, const u3a_atom* vat_u)
        {
          if ( c3_unlikely(u3a_atom_far(vat_u)) ) {
            pek_u->buf_w = u3r_far_words(vat_u, &pek_u->len_w);
          }
          else {
            pek_u->len_w = vat_u->len_w;
            pek_u->buf_w = vat_u->buf_w;
          }
          return pek_u;
        }

      /* u3r_is_far(): true if [a] is a far atom (see u3a_far).
      */
        static inline c3_t
        u3r_is_far(u3_noun a)
        {
          return (c3y == u3a_is_pug(a))
              && u3a_atom_far((u3a_atom*)u3a_to_ptr(a));
        }

      /* u3r_bloq_bytes(): the bytes of [num] blocks of size [a_g],
      **   which is 3 or more, at [byt_d]. false if they're more than
      **   could be counted: [byt_d] is then more than any atom has.
      */
        c3_o
        u3r_safe_chub(u3_noun dat, c3_d* out_d);

        static inline c3_t
        u3r_bloq_bytes(c3_g a_g, u3_atom num, c3_d* byt_d)
        {
          c3_y sif_y = a_g - 3;
          c3_d num_d;

          if (  (c3n == u3r_safe_chub(num, &num_d))
             || (num_d > ((c3_d_max >> 1) >> sif_y)) )
          {
            *byt_d = c3_d_max >> 1;
            return 0;
          }
          *byt_d = num_d << sif_y;
          return 1;
        }

      /* u3r_bytes_peek(): the bytes of [vat_u], wherever they are: as
      **   u3r_look().
      */
        static inline const c3_y*
        u3r_bytes_peek(const u3a_atom* vat_u)
        {
          if ( c3_unlikely(u3a_atom_far(vat_u)) ) {
            c3_d len_d;

            return u3r_far_bytes(vat_u, &len_d);
          }
          return (const c3_y*)vat_u->buf_w;
        }

      /* u3r_bytes_lend(): the first [len_d] bytes of [a], zeros past
      **   its end: where they are, if they're all there to read, and
      **   else in an allocation, which is set at [fre_y] for the caller
      **   to u3a_free(). what's lent is good while [a] is, and the
      **   event (see u3f_tidy()).
      */
        const c3_y*
        u3r_bytes_lend(u3_atom a, c3_d len_d, c3_y** fre_y);

      /* u3r_spans(): the spans of [len_d] bytes of [a], if it's a far
      **   atom: at [spa_u], which holds one more than an atom can have,
      **   for zeros past its end. produces their count, or 0.
      */
        c3_w
        u3r_spans(u3_atom a, c3_d len_d, u3f_span* spa_u);

      /* u3r_met_d(): as u3r_met(), whatever the length.
      */
        c3_d
        u3r_met_d(c3_y    a_y,
                  u3_atom b);

      /* u3r_mug_bytes(): Compute the mug of `buf`, `len`, LSW first.
      */
        c3_h
        u3r_mug_bytes(const c3_y *buf_y,
                      c3_d        len_d);

      /* u3r_mug_c(): Compute the mug of `a`, LSB first.
      */
        c3_h
        u3r_mug_c(const c3_c *a_c);

      /* u3r_mug_cell(): Compute the mug of the cell `[hed tel]`.
      */
        c3_h
        u3r_mug_cell(u3_noun hed,
                     u3_noun tel);

      /* u3r_mug_chub(): Compute the mug of `num`, LSW first.
      */
        c3_h
        u3r_mug_chub(c3_d num_d);

      /* u3r_mug_words(): 31-bit nonzero MurmurHash3 on raw words.
      */
        c3_h
        u3r_mug_halfs(const c3_h* key_h, c3_w len_w);

      /* u3r_mug_words(): 31-bit nonzero MurmurHash3 on raw words.
      */
        c3_h
        u3r_mug_chubs(const c3_d* key_d, c3_w len_w);

      /* u3r_mug_words(): 31-bit nonzero MurmurHash3 on raw words.
      */
        c3_h
        u3r_mug_words(const c3_w* key_d, c3_w len_w);

      /* u3r_mug_word(): 31-bit nonzero MurmurHash3 of a single word.
      */
        c3_l
        u3r_mug_word(c3_w key_w);

      /* u3r_mug_cold(): mug a noun, whatever its mug slot holds.
      */
        c3_h
        u3r_mug_cold(u3_noun veb);

      /* u3r_mug(): statefully mug a noun with 31-bit murmur3.
      **
      **   the mug a noun already has is read here; a noun without one,
      **   or one that has left for a copy elsewhere (its slot holds the
      **   copy's address, above 31 bits), goes to u3r_mug_cold().
      */
        inline c3_h
        u3r_mug(u3_noun veb)
        {
          if ( c3y == u3a_is_cat(veb) ) {
            return u3r_mug_word(veb);
          }
          else {
            c3_w mug_w;

            u3_assert( u3_none != veb );

            mug_w = ((u3a_noun*)u3a_to_ptr(veb))->mug_w;

            return ( c3_likely(mug_w && !(mug_w >> 31)) )
                   ? (c3_h)mug_w
                   : u3r_mug_cold(veb);
          }
        }

      /* u3r_fing():
      **
      **   Yes iff (a) and (b) are the same copy of the same noun.
      **   (Ie, by pointer equality - u3r_sing with false negatives.)
      */
        c3_o
        u3r_fing(u3_noun a,
                 u3_noun b);

      /* u3r_fing_cell():
      **
      **   Yes iff `[p q]` and `b` are the same copy of the same noun.
      */
        c3_o
        u3r_fing_cell(u3_noun p,
                      u3_noun q,
                      u3_noun b);

      /* u3r_fing_mixt():
      **
      **   Yes iff `[p q]` and `b` are the same copy of the same noun.
      */
        c3_o
        u3r_fing_mixt(const c3_c* p_c,
                      u3_noun     q,
                      u3_noun     b);

      /* u3r_fing_trel():
      **
      **   Yes iff `[p q r]` and `b` are the same copy of the same noun.
      */
        c3_o
        u3r_fing_trel(u3_noun p,
                      u3_noun q,
                      u3_noun r,
                      u3_noun b);

      /* u3r_fing_qual():
      **
      **   Yes iff `[p q r s]` and `b` are the same copy of the same noun.
      */
        c3_o
        u3r_fing_qual(u3_noun p,
                      u3_noun q,
                      u3_noun r,
                      u3_noun s,
                      u3_noun b);

      /* u3r_sing_wed(): equality of the nouns in slots [a] and [b],
      **                 unifying the slots when equal: either may be
      **                 rewritten to hold the other's value. each slot
      **                 must be in a road's heap, or be u3R's (off the
      **                 loom, or on u3R's stack); it must own its
      **                 reference if the noun is on u3R (references to
      **                 senior nouns are never counted), and still owns
      **                 what it holds afterward. to compare a borrowed
      **                 noun, gain it first and lose the slot's value
      **                 after.
      */
        c3_o
        u3r_sing_wed_imp(u3_noun* a, u3_noun* b);

        //  pointer equality inline, as u3r_sing()
        //
#       define u3r_sing_wed(a, b) ({                                          \
          u3_noun* __sa = (a);                                                \
          u3_noun* __sb = (b);                                                \
          ( *__sa == *__sb ) ? c3y : u3r_sing_wed_imp(__sa, __sb);            \
        })

      /* u3r_sing(): noun value equality.
      **
      **   Unifies noun pointers on inner roads.
      */
        c3_o
        u3r_sing_imp(u3_noun a, u3_noun b);

        #define u3r_sing(a, b) ({                                               \
          u3_noun __a = a;                                                      \
          u3_noun __b = b;                                                      \
          ( __a == __b ) ? c3y :                                                \
          ( _(c3o(u3a_is_cat(__a), u3a_is_cat(__b))) ) ? c3n :                  \
          u3r_sing_imp(__a, __b);                                               \
        })

      /* u3r_rift(): order nouns where they first differ.
      **
      **   Walks [a] and [b] head first, unifying as u3r_sing(), to their
      **   first unequal pair: an atom comes before a cell, and two atoms
      **   are ordered by [ord_f], which is 0 only for equal atoms. <0, 0
      **   if [a] and [b] are equal, or >0.
      */
        c3_i
        u3r_rift(u3_noun a, u3_noun b, c3_i (*ord_f)(u3_atom, u3_atom));

      /* u3r_sing_c(): cord/C-string value equivalence.
      */
        c3_o
        u3r_sing_c(const c3_c* a_c,
                   u3_noun     b);

      /* u3r_sing_cell():
      **
      **   Yes iff `[p q]` and `b` are the same noun.
      */
        c3_o
        u3r_sing_cell(u3_noun p,
                      u3_noun q,
                      u3_noun b);

      /* u3r_sing_mixt():
      **
      **   Yes iff `[p q]` and `b` are the same noun.
      */
        c3_o
        u3r_sing_mixt(const c3_c* p_c,
                      u3_noun     q,
                      u3_noun     b);

      /* u3r_sing_trel():
      **
      **   Yes iff `[p q r]` and `b` are the same noun.
      */
        c3_o
        u3r_sing_trel(u3_noun p,
                      u3_noun q,
                      u3_noun r,
                      u3_noun b);

      /* u3r_sing_qual():
      **
      **   Yes iff `[p q r s]` and `b` are the same noun.
      */
        c3_o
        u3r_sing_qual(u3_noun p,
                      u3_noun q,
                      u3_noun r,
                      u3_noun s,
                      u3_noun b);

      /* u3r_nord():
      **
      **   Return 0, 1 or 2 if `a` is below, equal to, or above `b`.
      */
        u3_atom
        u3r_nord(u3_noun a,
                 u3_noun b);

      /* u3r_mold():
      **
      **   Divide `a` as a mold `[b.[p q] c]`.
      */
        c3_o
        u3r_mold(u3_noun  a,
                 u3_noun* b,
                 u3_noun* c);

      /* u3r_bite(): retrieve/default $bloq and $step from $bite.
      */
        c3_o
        u3r_bite(u3_noun bite, u3_atom* bloq, u3_atom *step);

      /* u3r_p():
      **
      **   & [0] if [a] is of the form [b *c].
      */
        c3_o
        u3r_p(u3_noun  a,
              u3_noun  b,
              u3_noun* c);

      /* u3r_bush():
      **
      **   Factor [a] as a bush [b.[p q] c].
      */
        c3_o
        u3r_bush(u3_noun  a,
                 u3_noun* b,
                 u3_noun* c);

      /* u3r_pq():
      **
      **   & [0] if [a] is of the form [b *c d].
      */
        c3_o
        u3r_pq(u3_noun  a,
               u3_noun  b,
               u3_noun* c,
               u3_noun* d);

      /* u3r_pqr():
      **
      **   & [0] if [a] is of the form [b *c *d *e].
      */
        c3_o
        u3r_pqr(u3_noun  a,
                u3_noun  b,
                u3_noun* c,
                u3_noun* d,
                u3_noun* e);

      /* u3r_pqrs():
      **
      **   & [0] if [a] is of the form [b *c *d *e *f].
      */
        c3_o
        u3r_pqrs(u3_noun  a,
                 u3_noun  b,
                 u3_noun* c,
                 u3_noun* d,
                 u3_noun* e,
                 u3_noun* f);

      /* u3r_met():
      **
      **   Return the size of (b) in bits, rounded up to
      **   (1 << a_y).
      **
      **   For example, (a_y == 3) returns the size in bytes.
      **   NB: (a_y) must be < 37.
      */
        c3_w
        u3r_met(c3_y    a_y,
                u3_atom b);

      /* u3r_bit():
      **
      **   Return bit (a_w) of (b).
      */
        c3_b
        u3r_bit(c3_w    a_w,
                u3_atom b);

      /* u3r_byte():
      **
      **   Return byte (a_w) of (b).
      */
        c3_y
        u3r_byte(c3_w    a_w,
                 u3_atom b);

      /* u3r_bytes():
      **
      **   Copy bytes (a_w) through (a_w + b_w - 1) from (d) to (c).
      */
        void
        u3r_bytes(c3_w    a_w,
                  c3_w    b_w,
                  c3_y*   c_y,
                  u3_atom d);

      /* u3r_bytes_fit():
      **
      **   Copy (len_w) bytes of (a) into (buf_y) if it fits, returning overage.
      */
        c3_w
        u3r_bytes_fit(c3_w    len_w,
                      c3_y*   buf_y,
                      u3_atom a);

      /* u3r_bytes_alloc():
      **
      **  Copy (len_w) bytes starting at (a_w) from (b) into a fresh allocation.
      */
        c3_y*
        u3r_bytes_alloc(c3_w    a_w,
                        c3_w    len_w,
                        u3_atom b);

      /* u3r_bytes_all():
      **
      **  Allocate and return a new byte array with all the bytes of (a),
      **  storing the length in (len_w).
      */
        c3_y*
        u3r_bytes_all(c3_w*   len_w,
                      u3_atom a);

      /* u3r_chop_bits():
      **
      **   Set `wid_d` bits of `dst_w` at bit `bit_g` to those
      **   of `src_w` at bit `bif_g`.
      **
      **   NB: [dst_w] must have space for [bit_g + wid_d] bits;
      **       [src_w] must hold [bif_g + wid_d] bits.
      */
        void
        u3r_chop_bits(c3_g  bif_g,
                      c3_d  wid_d,
                      c3_g  bit_g,
                      c3_w* dst_w,
                const c3_w* src_w);

      /* u3r_chop_words():
      **
      **   Into the bloq space of `met`, set `wid` bloqs of `dst_w`
      **   at `tou` to those of `src_w` (`len_w` words) at `fum`,
      **   which are zero past its end. Bits of `dst_w` outside
      **   that span are unchanged.
      **
      **   NB: [dst_w] must have space for [tou_w + wid_w] bloqs
      */
        void
        u3r_chop_words(c3_g  met_g,
                       c3_w  fum_w,
                       c3_w  wid_w,
                       c3_w  tou_w,
                       c3_w* dst_w,
                       c3_w  len_w,
                 const c3_w* src_w);

      /* u3r_chop_atom(): u3r_chop() out of line.
      */
        void
        u3r_chop_atom(c3_g    met_g,
                      c3_w    fum_w,
                      c3_w    wid_w,
                      c3_w    tou_w,
                      c3_w*   dst_w,
                      u3_atom src);

      /* u3r_chop():
      **
      **   Into the bloq space of `met`, set `wid` bloqs of `dst_w`
      **   at `tou` to those of atom `src` at `fum`. Bits of `dst_w`
      **   outside that span are unchanged.
      **
      **   NB: [dst_w] must have space for [tou_w + wid_w] bloqs
      */
        static inline void
        u3r_chop(c3_g    met_g,
                 c3_w    fum_w,
                 c3_w    wid_w,
                 c3_w    tou_w,
                 c3_w*   dst_w,
                 u3_atom src)
        {
          //  a direct atom in bloqs under a word, into a span within
          //  one destination word
          //
          if ( (c3y == u3a_is_cat(src))
             && (met_g < u3a_word_bits_log)
             && wid_w
             && (wid_w <= (c3_w)(u3a_word_bits >> met_g)) )
          {
            c3_d tou_d = (c3_d)tou_w << met_g;
            c3_g bit_g = tou_d & (u3a_word_bits - 1);
            c3_g wid_g = wid_w << met_g;

            if ( (c3_w)bit_g + wid_g <= u3a_word_bits ) {
              c3_w mas_w = ~(c3_w)0 >> (u3a_word_bits - wid_g);
              c3_w val_w = ( fum_w < (c3_w)(u3a_word_bits >> met_g) )
                           ? (((c3_w)src >> (fum_w << met_g)) & mas_w)
                           : 0;

              dst_w += tou_d >> u3a_word_bits_log;
              *dst_w = (*dst_w & ~(mas_w << bit_g)) | (val_w << bit_g);
              return;
            }
          }

          u3r_chop_atom(met_g, fum_w, wid_w, tou_w, dst_w, src);
        }

      /* u3r_mp():
      **
      **   Copy (b) into (a_mp).
      */
        void
        u3r_mp(mpz_t   a_mp,
               u3_atom b);

      /* u3r_short():
      **
      **   Return short (a_w) of (b).
      */
        c3_s
        u3r_short(c3_w  a_w,
                  u3_atom b);

      /* u3r_word():
      **
      **   Return word (a_w) of (b).
      */
        c3_h
        u3r_half(c3_w    a_w,
                 u3_atom b);

      /* u3r_chub():
      **
      **   Return double-word (a_w) of (b).
      */
        c3_d
        u3r_chub(c3_w    a_w,
                 u3_atom b);

      /* u3r_word():
      **
      **   Return double-word (a_w) of (b).
      */
        c3_w
        u3r_word(c3_w    a_w,
                 u3_atom b);


      /* u3r_word_fit():
      **
      **   Fill (out_w) with (a) if it fits, returning success.
      */
        c3_t
        u3r_half_fit(c3_h*   out_w,
                     u3_atom a);

      /* u3r_chub_fit():
      **
      **   Fill (out_w) with (a) if it fits, returning success.
      */
        c3_t
        u3r_chub_fit(c3_d*   out_w,
                     u3_atom a);

      /* u3r_word_fit():
      **
      **   Fill (out_w) with (a) if it fits, returning success.
      */
        c3_t
        u3r_word_fit(c3_w*   out_w,
                     u3_atom a);

      /* u3r_words():
      **
      **  copy words (a_w) through (a_w + b_w - 1) from (d) to (c).
      */
        void
        u3r_halfs(c3_w    a_w,
                  c3_w    b_w,
                  c3_h*   c_w,
                  u3_atom d);

      /* u3r_chubs():
      **
      **  Copy double-words (a_w) through (a_w + b_w - 1) from (d) to (c).
      */
        void
        u3r_chubs(c3_w    a_w,
                  c3_w    b_w,
                  c3_d*   c_d,
                  u3_atom d);


      /* u3r_words():
      **
      **  Copy double-words (a_w) through (a_w + b_w - 1) from (d) to (c).
      */
        void
        u3r_words(c3_w    a_w,
                  c3_w    b_w,
                  c3_w*   c_w,
                  u3_atom d);

      /* u3r_safe_byte(): validate and retrieve byte.
      */
        c3_o
        u3r_safe_byte(u3_noun dat, c3_y* out_y);

      /* u3r_safe_word(): validate and retrieve word.
      */
        c3_o
        u3r_safe_half(u3_noun dat, c3_h* out_w);

      /* u3r_safe_chub(): validate and retrieve chub.
      */
        c3_o
        u3r_safe_chub(u3_noun dat, c3_d* out_d);

      /* u3r_safe_word(): validate and retrieve word.
      */
        c3_o
        u3r_safe_word(u3_noun dat, c3_w* out_w);

      /* u3r_string(): `a`, a text atom, as malloced C string.
      */
        c3_c*
        u3r_string(u3_atom a);

      /* u3r_tape(): `a`, a list of bytes, as malloced C string.
      */
        c3_y*
        u3r_tape(u3_noun a);

      /* u3r_skip():
      **
      **  Extract a constant from a formula, ignoring
      **  safe/static hints, doing no computation.
      */
        u3_weak
        u3r_skip(u3_noun fol);

      /* u3r_safe():
      **
      **  Returns yes if the formula won't crash
      **  and has no hints, returning constant result
      **  if possible
      */
      c3_o
      u3r_safe(u3_noun fol, u3_weak* out);

      /* u3r_word_buffer(): returns word buffer pointer of atom `*a`
      ** and the length of the buffer
      */
      c3_w*
      u3r_word_buffer(u3_atom* a, c3_w* len_w);

      /* u3r_comp(): compares two atoms:
      ** returns 1 if a > b, -1 if a < b, 0 if they are equal
      */
      c3_ys
      u3r_comp(u3_atom a, u3_atom b);

#endif /* ifndef U3_RETRIEVE_H */
