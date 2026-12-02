/// @file

#ifndef U3_SERIAL_H
#define U3_SERIAL_H

#include "c3/c3.h"
#include "clob.h"
#include "imprison.h"
#include "types.h"
    /*  constants
    */
      /* u3_dit_y: digit table for @ux/@uv/@uw.
      */
        extern const c3_y u3s_dit_y[64];

    /*  opaque handles
    */
      /* u3_cue_xeno: handle for cue-ing with an off-loom dictionary.
      */
        typedef struct _u3_cue_xeno u3_cue_xeno;

    /*  Noun serialization. All noun arguments RETAINED.
    */

      /* u3s_jam_fib(): jam without atom allocation.
      **
      **   returns atom-suitable words, and *bit_w will have
      **   the length (in bits). return should be freed with u3a_wfree().
      */
        c3_w
        u3s_jam_fib(u3i_slab* sab_u, u3_noun a);

      /* u3s_sink: take the next [len_d] bytes of a stream.
      */
        typedef void (*u3s_sink)(void* ptr_v, const c3_y* byt_y, c3_d len_d);

      /* u3s_jam_sink(): jam [a], handing its bytes to [put_f] in order
      **                 as they are made: the jam is never held. produces
      **                 the length in bits.
      */
        c3_d
        u3s_jam_sink(u3_noun a, u3s_sink put_f, void* ptr_v);

      /* u3s_jam_xeno(): jam with off-loom buffer (re-)allocation.
      */
        c3_d
        u3s_jam_xeno(u3_noun a, c3_d* len_d, c3_y** byt_y);

      /* u3s_cue(): cue [a]
      */
        u3_noun
        u3s_cue(u3_atom a);

      /* u3s_cue_xeno_init_with(): initialize a cue_xeno handle as specified.
      */
        u3_cue_xeno*
        u3s_cue_xeno_init_with(c3_d pre_d, c3_d siz_d);

      /* u3s_cue_xeno_init(): initialize a cue_xeno handle.
      */
        u3_cue_xeno*
        u3s_cue_xeno_init(void);

      /* u3s_cue_xeno_init(): cue on-loom, with off-loom dictionary in handle.
      */
        u3_weak
        u3s_cue_xeno_with(u3_cue_xeno* sil_u,
                          c3_d         len_d,
                          const c3_y*  byt_y);

      /* u3s_cue_xeno_init(): dispose cue_xeno handle.
      */
        void
        u3s_cue_xeno_done(u3_cue_xeno* sil_u);

      /* u3s_cue_xeno(): cue on-loom, with off-loom dictionary.
      */
        u3_weak
        u3s_cue_xeno(c3_d        len_d,
                     const c3_y* byt_y);

    /*  Serialization that leaves clobs out (see clob.h).
    **
    **    u3s_jam_hole() writes 0 in place of each atom [put_f] agrees to
    **    leave out, and lists them. u3s_cue_hole() puts back what
    **    [get_f] makes of each. the jam is an ordinary one: only the
    **    list says that a 0 in it stands for something else.
    */
      /* u3s_hole_put: describe [a] in [hol_u] (but for [bit_d]) and
      **               leave it out; or no, and it's written.
      */
        typedef c3_o (*u3s_hole_put)(void* ptr_v, u3_atom a, u3a_hole* hol_u);

      /* u3s_hole_get: the atom [hol_u] describes, or none. called once
      **               for every hole, met or not.
      */
        typedef u3_weak (*u3s_hole_get)(void* ptr_v, const u3a_hole* hol_u);

      /* u3s_jam_hole(): u3s_jam_xeno(), offering each large atom to
      **                 [put_f]. [hol_u] is malloc'd, or null.
      */
        c3_d
        u3s_jam_hole(u3_noun       a,
                     u3s_hole_put  put_f,
                     void*         ptr_v,
                     c3_d*         len_d,
                     c3_y**        byt_y,
                     u3a_hole**    hol_u,
                     c3_w*         num_w);

      /* u3s_cue_hole(): u3s_cue_xeno_with(), getting the [num_w] atoms
      **                 that [hol_u] says were left out from [get_f].
      */
        u3_weak
        u3s_cue_hole(u3_cue_xeno*    sil_u,
                     c3_d            len_d,
                     const c3_y*     byt_y,
                     const u3a_hole* hol_u,
                     c3_w            num_w,
                     u3s_hole_get    get_f,
                     void*           ptr_v);

      /* u3s_jam_wire(): jam a message for another process of this pier:
      **                 a jam, the holes of the clobs linked for the
      **                 receiver, and their count in four bytes.
      */
        void
        u3s_jam_wire(u3_noun a, c3_d* len_d, c3_y** byt_y);

      /* u3s_cue_wire(): cue a message from another process of this
      **                 pier, adopting its clobs.
      */
        u3_weak
        u3s_cue_wire(u3_cue_xeno* sil_u,
                     c3_d         len_d,
                     const c3_y*  byt_y);

      /* u3s_cue_bytes(): cue bytes onto the loom.
      */
        u3_noun
        u3s_cue_bytes(c3_d len_d, const c3_y* byt_y);

      /* u3s_cue_atom(): cue atom.
      */
        u3_noun
        u3s_cue_atom(u3_atom a);

      /* u3s_etch_ud_smol(): c3_d to @ud
      **
      **   =(26 (met 3 (scot %ud (dec (bex 64)))))
      */
        c3_y*
        u3s_etch_ud_smol(c3_d a_d, c3_y hun_y[26]);

      /* u3s_etch_ud(): atom to @ud.
      */
        u3_atom
        u3s_etch_ud(u3_atom a);

      /* u3s_etch_ud_c(): atom to @ud, as a malloc'd c string.
      */
        size_t
        u3s_etch_ud_c(u3_atom a, c3_c** out_c);

      /* u3s_etch_ux(): atom to @ux.
      */
        u3_atom
        u3s_etch_ux(u3_atom a);

      /* u3s_etch_ux_c(): atom to @ux, as a malloc'd c string.
      */
        size_t
        u3s_etch_ux_c(u3_atom a, c3_c** out_c);

      /* u3s_etch_uv(): atom to @uv.
      */
        u3_atom
        u3s_etch_uv(u3_atom a);

      /* u3s_etch_uv_c(): atom to @uv, as a malloc'd c string.
      */
        size_t
        u3s_etch_uv_c(u3_atom a, c3_c** out_c);

      /* u3s_etch_uw(): atom to @uw.
      */
        u3_atom
        u3s_etch_uw(u3_atom a);

      /* u3s_etch_uw_c(): atom to @uw, as a malloc'd c string.
      */
        size_t
        u3s_etch_uw_c(u3_atom a, c3_c** out_c);

      /* u3s_sift_ud_bytes: parse @ud.
      */
        u3_weak
        u3s_sift_ud_bytes(c3_w len_w, c3_y* byt_y);

      /* u3s_sift_ud: parse @ud.
      */
        u3_weak
        u3s_sift_ud(u3_atom a);

#endif /* ifndef U3_SERIAL_H */
