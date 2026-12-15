/// @file

#ifndef U3_SERIAL_H
#define U3_SERIAL_H

#include "c3/c3.h"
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

      /* u3s_jam(): jam into a slab.
      **
      **   returns the length in bits; [sab_u] holds the bytes, with zeros
      **   to the end of its last word. finish with u3i_slab_mint(), or
      **   dispose of it with u3i_slab_free().
      */
        c3_d
        u3s_jam(u3i_slab* sab_u, u3_noun a);

      /* u3s_jam_mint(): the jam of [a]: +jam. a result long enough to
      **   be far is written as it's made, and never held.
      */
        u3_atom
        u3s_jam_mint(u3_noun a);

      /* u3s_jam_sink(): +jam of [a] into [sik_u], a piece at a time,
      **   with the caller's road for its table. produces the length in
      **   bits: the sink may hold zero bytes past it.
      */
        struct ur_sink_s;

        c3_d
        u3s_jam_sink(u3_noun a, struct ur_sink_s* sik_u);

      /* u3s_jam_xeno(): jam with off-loom buffer (re-)allocation: +jam's
      **                 bytes. it takes no references, and leaves
      **                 nothing on the caller's road but the mugs and
      **                 unified slots its comparisons store: it compares
      **                 on a road of its own, with its table off the
      **                 loom and its stack in the scratch yard (crib.h).
      */
        c3_d
        u3s_jam_xeno(u3_noun a, c3_d* len_d, c3_y** byt_y);

      /* u3s_ram_xeno(): jam by pointer, with off-loom buffer
      **                 (re-)allocation: equal nouns apart in memory are
      **                 each written out, so the bytes depend on the
      **                 noun's layout, not only its value. they cue to
      **                 the same noun, and are no longer than the noun
      **                 is in memory. reads nothing on the loom but the
      **                 noun, and writes nothing there, on any road.
      **                 for bytes read once and thrown away (ipc); the
      **                 event log and exports take u3s_jam_xeno().
      */
        c3_d
        u3s_ram_xeno(u3_noun a, c3_d* len_d, c3_y** byt_y);

      /* u3s_jam_xeno_sink(): jam into a sink, the bytes of +jam: for a
      **   jam too long to hold. produces the length in bits; the sink's
      **   error says if it's whole.
      */
        struct ur_sink_s;

        c3_d
        u3s_jam_xeno_sink(u3_noun a, struct ur_sink_s* sik_u);

      /* u3s_ram_xeno_fd(): jam by pointer, to a file: for a jam too
      **   long to hold. [len_d] is its length in bytes. c3n if a write
      **   failed.
      */
        c3_o
        u3s_ram_xeno_fd(u3_noun a, c3_i fid_i, c3_d* len_d);

      /* u3s_long(): c3y if the atoms of [a] come to [lim_d] bytes or
      **   more, as far as its first [max_w] nouns say.
      */
        c3_o
        u3s_long(u3_noun a, c3_d lim_d, c3_w max_w);

      /* u3s_jam_xeno_far(), u3s_ram_xeno_far(): as u3s_jam_xeno() and
      **   u3s_ram_xeno(), but a far atom is written as its name, and its
      **   files are kept (see far.h): for the king, mars and the event
      **   log, never for anything Hoon or another program reads.
      */
        c3_d
        u3s_jam_xeno_far(u3_noun a, c3_d* len_d, c3_y** byt_y);

        c3_d
        u3s_ram_xeno_far(u3_noun a, c3_d* len_d, c3_y** byt_y);

      /* u3s_cue_xeno_far(): far atoms by name are expected by [sil_u],
      **   or aren't (as at first): one is otherwise a failure.
      */
        void
        u3s_cue_xeno_far(u3_cue_xeno* sil_u, c3_t far_t);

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

      /* u3s_cue_xeno_font(): cue on-loom from a font (see ur/stream.h),
      **                      with off-loom dictionary in handle.
      **
      **   reads from the font's cursor, and may read past the noun.
      **   fails if the font has an [error] when the cue is done, even
      **   if a noun was read: check [error] to tell a failed read from
      **   a bad jam.
      **
      **   NB: use a font that knows its length where the input is not
      **   trusted. an atom that says it is longer than the rest of the
      **   stream is sized by what is left only if that is known.
      */
        struct ur_font_s;

        u3_weak
        u3s_cue_xeno_font(u3_cue_xeno* sil_u, struct ur_font_s* fon_u);

      /* u3s_cue_xeno_init(): dispose cue_xeno handle.
      */
        void
        u3s_cue_xeno_done(u3_cue_xeno* sil_u);

      /* u3s_cue_xeno(): cue on-loom, with off-loom dictionary.
      */
        u3_weak
        u3s_cue_xeno(c3_d        len_d,
                     const c3_y* byt_y);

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
