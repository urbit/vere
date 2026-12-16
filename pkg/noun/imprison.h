/// @file

#ifndef U3_IMPRISON_H
#define U3_IMPRISON_H

#include "allocate.h"
#include "c3/c3.h"
#include "gmp.h"
#include "types.h"

  /**  Structures.
  **/
    /* u3i_slab: atom builder.
    */
      typedef struct _u3i_slab {
        struct {                              //  internals
          u3a_atom* _vat_u;                   //  heap atom (nullable)
          c3_w      _sat_w;                   //  static storage
        } _;                                  //
        union {                               //
          c3_y*      buf_y;                   //  bytes
          c3_w*      buf_w;                   //  words
        };                                    //
        c3_w         len_w;                   //  word length
      } u3i_slab;

      /* staged atom-building api
      */
        /* u3i_slab_init(): configure bloq-length slab, zero-initialize.
        */
          void
          u3i_slab_init(u3i_slab* sab_u, c3_g met_g, c3_d len_d);

        /* u3i_slab_bare(): configure bloq-length slab, uninitialized
        **                  but for its last word, which is zero.
        */
          void
          u3i_slab_bare(u3i_slab* sab_u, c3_g met_g, c3_d len_d);

        /* u3i_slab_from(): configure bloq-length slab, initialize with [a].
        */
          void
          u3i_slab_from(u3i_slab* sab_u, u3_atom a, c3_g met_g, c3_d len_d);

        /* u3i_slab_grow(): resize slab, zero-initializing new space.
        */
          void
          u3i_slab_grow(u3i_slab* sab_u, c3_g met_g, c3_d len_d);

        /* u3i_slab_grow_bare(): resize slab, new space uninitialized
        **                       but for a new last word, which is zero.
        */
          void
          u3i_slab_grow_bare(u3i_slab* sab_u, c3_g met_g, c3_d len_d);

        /* u3i_slab_free(): dispose memory backing slab.
        */
          void
          u3i_slab_free(u3i_slab* sab_u);

        /* u3i_slab_mint(): produce atom from slab, trimming.
        */
          u3_atom
          u3i_slab_mint(u3i_slab* sab_u);

        /* u3i_slab_moot(): produce atom from slab, no trimming.
        */
          u3_atom
          u3i_slab_moot(u3i_slab* sab_u);

        /* u3i_slab_mint_bytes(): produce atom from byte-slab, trimming.
        ** XX assumes little-endian, implement swap to support big-endian
        */
#  define u3i_slab_mint_bytes u3i_slab_mint

        /* u3i_slab_moot_bytes(): produce atom from byte-slab, no trimming.
        ** XX assumes little-endian, implement swap to support big-endian
        */
#  define u3i_slab_moot_bytes u3i_slab_moot

      /* General constructors.
      */
        /* u3i_half(): construct u3_atom from c3_h.
        */
          u3_atom
          u3i_half(c3_h dat_h);

        /* u3i_chub_atom(): u3i_chub() out of line.
        */
          u3_atom
          u3i_chub_atom(c3_d dat_d);

        /* u3i_chub(): construct u3_atom from c3_d.
        */
          static inline u3_atom
          u3i_chub(c3_d dat_d)
          {
            return ( c3y == u3a_is_cat(dat_d) )
                   ? (u3_atom)dat_d
                   : u3i_chub_atom(dat_d);
          }

        /* u3i_word(): construct u3_atom from c3_w.
        */
          static inline u3_atom
          u3i_word(c3_w dat_w)
          {
            if ( c3y == u3a_is_cat(dat_w) ) {
              return (u3_atom)dat_w;
            }
#ifndef VERE64
            return u3i_half(dat_w);
#else
            return u3i_chub_atom(dat_w);
#endif
          }

        /* u3i_bytes(): Copy [a] bytes from [b] to an LSB first atom.
        */
          u3_atom
          u3i_bytes(c3_w        a_w,
                    const c3_y* b_y);

        /* u3i_words(): Copy [a] words from [b] into an atom.
        */
          u3_atom
          u3i_halfs(c3_w        a_w,
                    const c3_h* b_h);

        /* u3i_chubs(): Copy [a] chubs from [b] into an atom.
        */
          u3_atom
          u3i_chubs(c3_w        a_w,
                    const c3_d* b_d);

        /* u3i_words(): Copy [a] words from [b] into an atom.
        */
          u3_atom
          u3i_words(c3_w        a_w,
                    const c3_w* b_w);

        /* u3i_mp(): Copy the GMP integer [a] into an atom, and clear it.
        */
          u3_atom
          u3i_mp(mpz_t a_mp);

        /* u3i_vint(): increment [a].
        */
          u3_atom
          u3i_vint_imp(u3_noun a);

#         define u3i_vint(a) ({                                                 \
            u3_noun __a = a;                                                    \
            ( __a < u3a_direct_max ) ? __a + 1 : u3i_vint_imp(__a);        \
          })

        /* u3i_cell_cold(): u3i_cell() out of line: the home road, an
        **                  empty cell cache, the profiling build.
        */
          u3_noun
          u3i_cell_cold(u3_noun a, u3_noun b);

        /* u3i_cell(): Produce the cell `[a b]`.
        */
          static inline u3_noun
          u3i_cell(u3_noun a, u3_noun b)
          {
            u3a_cell* nov_u = (void *)u3a_celloc_try();

            if ( c3_unlikely(!nov_u) ) {
              return u3i_cell_cold(a, b);
            }

            nov_u->use_w = 1;
            nov_u->mug_w = 0;
            nov_u->hed = a;
            nov_u->tel = b;

            return u3a_to_pom(u3a_outa(nov_u));
          }
#         define u3nc(a, b) u3i_cell(a, b)

        /* u3i_defcons(): allocate cell for deferred construction.
        **            NB: [hed] and [tel] pointers MUST be filled.
        */
          u3_cell
          u3i_defcons(u3_noun** hed, u3_noun** tel);

        /* u3i_trel(): Produce the triple `[a b c]`.
        */
          u3_noun
          u3i_trel(u3_noun a, u3_noun b, u3_noun c);
#         define u3nt(a, b, c) u3i_trel(a, b, c)

        /* u3i_qual(): Produce the cell `[a b c d]`.
        */
          u3_noun
          u3i_qual(u3_noun a, u3_noun b, u3_noun c, u3_noun d);
#         define u3nq(a, b, c, d) u3i_qual(a, b, c, d)

        /* u3i_string(): Produce an LSB-first atom from the C string [a].
        */
          u3_atom
          u3i_string(const c3_c* a_c);

        /* u3i_tape(): from a C string, to a list of bytes.
        */
          u3_noun
          u3i_tape(const c3_c* txt_c);

        /* u3i_list(): list from the arguments
        */
          u3_noun
          u3i_vlist(u3_noun* som, c3_z len_z);

#         define u3i_list(...) ({                               \
            u3_noun _args[] = {__VA_ARGS__};                    \
            u3i_vlist(_args, sizeof(_args) / sizeof(u3_noun));  \
          })

#         define u3nl u3i_list

        /* u3i_edit():
        **
        **   Mutate `big` at axis `axe` with new value `som`
        **   `axe` is RETAINED.
        */
          u3_noun
          u3i_edit(u3_noun big, u3_noun axe, u3_noun som);

        /* u3i_molt():
        **
        **   Mutate `som` with a list of axis, noun pairs.
        **   Axes must be cats (31 bit).
        */
          typedef struct {c3_w axe_w; u3_noun som;} u3i_molt_pair;

          u3_noun
          u3i_vmolt(u3_noun som, u3i_molt_pair pairs[], c3_z len_z);

#         define u3i_molt(a, ...) ({                                      \
            u3i_molt_pair _pairs[] = {__VA_ARGS__};                       \
            u3i_vmolt(a, _pairs, sizeof(_pairs) / sizeof(u3i_molt_pair)); \
          })

#endif /* ifndef U3_IMPRISON_H */
