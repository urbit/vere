/// @file
///
/// clobs: large atoms whose bytes stay in a file.
///
/// ### the atom
///
///   a clob is an indirect atom of the home road, counted, taken, hashed
///   and compared like any other. what differs is where its buffer comes
///   from: the pages under it are a read-only mapping of a file, placed
///   over the loom (u3e_veil()). nothing that reads an atom can tell.
///
///   the allocation is one head page of ordinary memory and the body
///   pages after it (allocate.h: u3a_clob_pg, u3a_body_pg). the head
///   holds a u3a_clob at its base and the atom's header in its last
///   words, so the buffer begins on the page boundary. the snapshot
///   keeps the head and skips the body; u3a_clob_cover() maps every body
///   again after the image is loaded or remapped.
///
///   clobs are minted on the home road only, from a file. an atom built
///   by computation is an ordinary one where it's built, on an inner
///   road. if it's u3a_clob_min or more when it's taken to the home road
///   (allocate.c: u3a_take()), its bytes are written to a file there in
///   place of the copy, and it arrives as a clob (u3a_clob_lift()): the
///   snapshot and the event log then name it, and don't hold it.
///
/// ### the file
///
///   a clob owns one directory entry, named by its u3a_clob:
///
///     - loose: [tmp]/[ide_d as 16 hex digits]. the entry is removed when
///       the atom is freed. [tmp] is emptied when the pier is loaded, so
///       a loose file never outlives the processes that knew it.
///     - pinned (u3a_clob_fag_pin): [hom]/clob.[ide_d in decimal], where [hom]
///       is the current epoch. the entry stays until the epoch is
///       deleted: the event log or a snapshot there may name it.
///
///   a clob is pinned when an event that holds it is written to the log
///   (u3a_clob_pin()), and otherwise before any snapshot that could hold
///   it (u3a_clob_hold()). a new epoch is given a hard link to every
///   pinned clob that's live (u3a_clob_roll()), so an epoch's directory
///   holds every file its log and its first snapshot name, and deleting
///   an old epoch can never take a file a newer one needs.
///
/// ### passing a clob
///
///   a serialized noun refers to a clob by a u3a_hole: where in the jam
///   the atom stood, and the file to map in its place (serial.h). between
///   processes the sender makes a fresh loose link for the receiver
///   (u3a_clob_gift()), who adopts it (u3a_clob_take()); each side owns
///   its own name, and the filesystem counts them. in the event log the
///   hole names the pinned file (u3a_clob_pin(), u3a_clob_load()).
///
///   a large atom that isn't a clob is passed between processes the
///   same way, by a file written for the receiver (u3a_clob_gift()).
///
///   whoever can't make or pass a clob falls back to the bytes
///   themselves: the atom is serialized, or built, as it always was.
///
/// ### limits
///
///   64-bit, and not windows (a view there can't be placed on a 16KB
///   boundary). elsewhere u3a_clob_live() is always no.

#ifndef U3_CLOB_H
#define U3_CLOB_H

#include "c3/c3.h"
#include "types.h"

#if defined(VERE64) && !defined(U3_OS_windows)
#  define U3A_CLOB
#endif

  /** Constants.
  **/
    /* u3a_clob_min: the least file, in bytes, made a clob. a policy of
    **               whoever mints one, not of any format.
    */
#     define u3a_clob_min  ((c3_d)1 << 20)

    /* u3a_clob_mag: "u3a clob", little-endian.
    */
#     define u3a_clob_mag  0x626f6c6320613375ULL

    /* u3a_clob.fag_d
    */
#     define u3a_clob_fag_pin  ((c3_d)1 << 0)   //  file is in the epoch, by [ide_d]
#     define u3a_clob_fag_syn  ((c3_d)1 << 1)   //  file and its entry are synced

  /** Data types.
  **/
    /* u3a_clob: at the base of a clob's head page.
    */
      typedef struct _u3a_clob {
        c3_d mag_d;                         //  u3a_clob_mag
        c3_d fag_d;                         //  u3a_clob_fag_pin, u3a_clob_fag_syn
        c3_d ide_d;                         //  names the file (see above)
        c3_d len_d;                         //  file length, in bytes
      } u3a_clob;

    /* u3a_hole: a clob left out of a jam.
    */
      typedef struct _u3a_hole {
        c3_d bit_d;                         //  bit offset of its placeholder
        c3_d ide_d;                         //  names the file
        c3_d len_d;                         //  file length, in bytes
        c3_h mug_h;                         //  the atom's mug
      } u3a_hole;

    /* u3a_hole_size: bytes of a u3a_hole as written: its fields in
    **                order, little-endian.
    */
#     define u3a_hole_size  28

  /** The allocator's side (allocate.c).
  **/
    /* u3a_clob_mint(): the atom of [dat_u]'s length over [fid_i], on the
    **                  home road. [dat_u]'s flags and id are recorded;
    **                  [mug_h] is the atom's mug if known, or 0.
    **
    **   none if the loom can't take it. the atom may be direct: a file of
    **   zeros is 0. whenever the product is not a clob, the file has been
    **   let go as by u3a_clob_fall().
    */
      u3_weak
      u3a_clob_mint(c3_i fid_i, const u3a_clob* dat_u, c3_h mug_h);

    /* u3a_clob_of(): the u3a_clob of [som], or null if it isn't a clob.
    */
      u3a_clob*
      u3a_clob_of(u3_noun som);

    /* u3a_clob_veil(): map [fid_i] under the clob [cob_u].
    */
      c3_o
      u3a_clob_veil(u3a_clob* cob_u, c3_i fid_i);

    /* u3a_clob_raze(): let go of every clob's file and unmap it, leaving
    **                  its pages ordinary memory. for a loom about to be
    **                  paved over: no atom is freed.
    */
      void
      u3a_clob_raze(void);

    /* u3a_clob_walk(): call [fun_f] on every clob of the home road.
    **                  [fun_f] must not allocate or free on the loom.
    */
      void
      u3a_clob_walk(void (*fun_f)(void*, u3a_clob*, u3_atom), void* ptr_v);

  /** The store (clob.c).
  **/
    /* u3a_clob_init(): start the store for the pier at [pir_c]. [kep_o]
    **                  if this process keeps snapshots: it then adopts a
    **                  clob only once it has an epoch to pin it in.
    */
      void
      u3a_clob_init(const c3_c* pir_c, c3_o kep_o);

    /* u3a_clob_live(): yes if clobs can be made here.
    */
      c3_o
      u3a_clob_live(void);

    /* u3a_clob_wipe(): remove every loose file. for the one process that
    **                  holds the pier, before any clob exists.
    */
      void
      u3a_clob_wipe(void);

    /* u3a_clob_home(): pinned files live in [epo_c] from now on. [pro_f],
    **                  if any, is called with [ptr_v] before the first
    **                  file is moved there.
    */
      void
      u3a_clob_home(const c3_c* epo_c, void (*pro_f)(void*), void* ptr_v);

    /* u3a_clob_file(): the bytes of the file at [pax_c], as an atom over
    **                  a private copy of it, [len_d] bytes long; none if
    **                  that can't be done, and the caller should read the
    **                  file instead. the atom's mug is known.
    */
      u3_weak
      u3a_clob_file(const c3_c* pax_c, c3_d* len_d);

    /* u3a_clob_bytes(): the atom of the [len_d] bytes at [byt_y], over a
    **                   new file of them; none if that can't be done, and
    **                   the caller should build the atom instead.
    */
      u3_weak
      u3a_clob_bytes(const c3_y* byt_y, c3_d len_d);

    /* u3a_clob_lift(): the atom of the [len_d] bytes at [byt_y], whose
    **                  mug is [mug_h] if known or 0, as a clob over a new
    **                  file of them, if policy makes it one: it's at
    **                  least u3a_clob_min, and a snapshot could name it.
    **                  none otherwise, and the caller builds the atom.
    **                  for a computed atom that arrives on the home road
    **                  (allocate.c: u3a_take()).
    */
      u3_weak
      u3a_clob_lift(const c3_y* byt_y, c3_d len_d, c3_h mug_h);

    /* u3a_clob_send(): if [a] is a clob, make [pax_c] a private copy of
    **                  its file, replacing a plain file there: a clone
    **                  where the filesystem can. no means: write the
    **                  bytes.
    */
      c3_o
      u3a_clob_send(u3_atom a, const c3_c* pax_c);

    /* u3a_clob_warm(): if [a] is a clob, all of it is about to be read.
    */
      void
      u3a_clob_warm(u3_atom a);

    /* u3a_clob_gift(): if [a] is a clob, link its file for another
    **                  process; if it's any other atom of u3a_clob_min
    **                  or more, write it a file. describe the file in
    **                  [hol_u] (but for [bit_d]). no means: send the
    **                  bytes.
    */
      c3_o
      u3a_clob_gift(u3_atom a, u3a_hole* hol_u);

    /* u3a_clob_take(): adopt the file another process linked for us: as
    **                  a clob, or as its bytes if we can't keep one.
    */
      u3_weak
      u3a_clob_take(const u3a_hole* hol_u);

    /* u3a_clob_pin(): if [a] is a clob, pin it and describe it in [hol_u]
    **                 (but for [bit_d]). if its file is not known to be
    **                 synced, append to [fid_i] a descriptor of it. the
    **                 caller syncs and closes each, and syncs the
    **                 directory of pinned files (u3a_clob_home()) once,
    **                 before it commits anything that names the clob.
    **                 no means: write the bytes.
    */
      c3_o
      u3a_clob_pin(u3_atom a, u3a_hole* hol_u, c3_i** fid_i, c3_w* num_w);

    /* u3a_clob_load(): the clob over the pinned file [hol_u] names.
    */
      u3_weak
      u3a_clob_load(const u3a_hole* hol_u);

    /* u3a_clob_hold(): pin and sync every clob. before a snapshot.
    */
      void
      u3a_clob_hold(void);

    /* u3a_clob_cover(): map every clob's file under it again: after the
    **                   image is loaded, or mapped over the loom. a file
    **                   that's missing or changed is fatal. produces the
    **                   number of clobs.
    */
      c3_w
      u3a_clob_cover(void);

    /* u3a_clob_roll(): link every pinned clob into [epo_c], a new epoch,
    **                  and sync it. [num_w] is how many.
    */
      c3_o
      u3a_clob_roll(const c3_c* epo_c, c3_w* num_w);

    /* u3a_clob_open(): open the file of [cob_u] for reading, or -1.
    */
      c3_i
      u3a_clob_open(const u3a_clob* cob_u);

    /* u3a_clob_fall(): [cob_u] is being freed: let go of its file.
    */
      void
      u3a_clob_fall(u3a_clob* cob_u);

    /* u3a_hole_etch(): write [hol_u] to [byt_y], u3a_hole_size bytes.
    */
      void
      u3a_hole_etch(const u3a_hole* hol_u, c3_y* byt_y);

    /* u3a_hole_sift(): read [hol_u] from [byt_y], u3a_hole_size bytes.
    */
      void
      u3a_hole_sift(u3a_hole* hol_u, const c3_y* byt_y);

#endif /* ifndef U3_CLOB_H */
