/// @file

#ifndef U3_FAR_H
#define U3_FAR_H

#include "c3/c3.h"
#include "types.h"

  /** Far atoms: the store.
  ***
  ***  A far atom is an atom whose bytes are in files, not in the loom.
  ***  This module is those files; the atom's header, which names them,
  ***  is in allocate.h, and a loom isn't needed to use what's here.
  ***
  ***  A file holds bytes and nothing else, is never changed once it has
  ***  its name, and is named by the blake3 hash of its bytes (its root).
  ***  An atom is all the bytes of one file, and never ends in a zero
  ***  byte: so two atoms of the same bytes are the same file, and no
  ***  file need be read to tell if two are equal.
  ***
  ***  No atom is some of a file, or the bytes of several: to cut one, or
  ***  to join two, is to write a file. (An atom of pieces of files, for
  ***  which neither is, would be a longer u3f_ref, told from this one by
  ***  its length wherever one is written down.)
  ***
  ***  A file is written by a pour (bytes in order, nothing held), or by
  ***  a slab (a mapping the size of the result, written in any order).
  ***  Either gives a file among the temporaries, where u3f_tidy() ends
  ***  it unless u3f_keep() has moved it home: to the folder of the
  ***  epoch (see disk.c), where only an epoch's end removes it.
  ***
  ***  Reading is by window (u3f_read(): open, read, close) or by map
  ***  (u3f_map(): open, map, close). No descriptor outlives a call but
  ***  a pour's, and a map lasts until u3f_tidy().
  ***
  ***  Signals: what opens and closes in one call does so with signals
  ***  held (u3m_hold()). A pour or a slab is listed before it has
  ***  anything, and u3f_back() ends what was listed past a mark; the
  ***  marks are taken and put back with the yards' (see manage.c), so
  ***  what an interrupt or a bail unwinds leaves nothing open.
  **/

  /** Constants.
  **/
    /* u3f_root_len: bytes in a file's name.
    */
#     define u3f_root_len  32

    /* u3f_min_default: bytes at which an atom is far, unless configured.
    */
#     define u3f_min_default  (1ULL << 20)

  /** Data structures.
  **/
    /* u3f_ref: the file [rut_y], which is [len_d] bytes: all of them.
    **   packed: it's read where it lies in a loom of 32-bit words.
    **   no file is of no bytes: [len_d] is then 0, and [rut_y] zeros.
    */
      typedef struct __attribute__((packed)) _u3f_ref {
        c3_y rut_y[u3f_root_len];
        c3_d len_d;
      } u3f_ref;

    /* u3f_pour: a file being written in order.
    */
      struct _u3f_work;
      typedef struct _u3f_work u3f_pour;

    /* u3f_debt: files to sync, and the folder they're in; and the
    **   debts before it that weren't paid.
    */
      typedef struct _u3f_debt {
        struct _u3f_debt* nex_u;
        c3_c* dir_c;
        c3_w  num_w;
        c3_c* pax_c[0];
      } u3f_debt;

    /* u3f_slab: a file being written through a mapping.
    */
      typedef struct _u3f_slab {
        c3_y*             buf_y;              //  [len_d] writable bytes
        c3_d              len_d;
        struct _u3f_work* wok_u;
      } u3f_slab;

  /** Globals.
  **/
    /* u3f_Min_d: bytes at which an atom is far; 0, as it is until
    **   it's set, if none are.
    */
      extern c3_d u3f_Min_d;

  /** Functions.
  **/
    /** Lifecycle.
    **/
      /* u3f_init(): temporaries go in [tmp_c], made if need be, and
      **   emptied if [wyp_o].
      */
        void
        u3f_init(const c3_c* tmp_c, c3_o wyp_o);

      /* u3f_home(): kept files are in [dir_c], made if need be.
      */
        void
        u3f_home(const c3_c* dir_c);

      /* u3f_live(): c3y if there's a store, and atoms to go in it.
      */
        c3_o
        u3f_live(void);

      /* u3f_tidy(): release every map, and delete the temporaries made
      **   since the last call that weren't kept. only where nothing
      **   holds a pointer from u3f_map().
      */
        void
        u3f_tidy(void);

      /* u3f_here(): mark the pours and slabs under way.
      */
        c3_d
        u3f_here(void);

      /* u3f_back(): end the pours and slabs begun since [her_d].
      */
        void
        u3f_back(c3_d her_d);

    /** Writing.
    **/
      /* u3f_pour_open(): begin a file. 0 if it can't be.
      */
        u3f_pour*
        u3f_pour_open(void);

      /* u3f_pour_add(): the next [len_d] bytes. c3n if the write failed;
      **   the pour is then only good to drop.
      */
        c3_o
        u3f_pour_add(u3f_pour* por_u, const c3_y* byt_y, c3_d len_d);

      /* u3f_pour_mint(): end the file: trailing zeros off, a temporary
      **   under its name, [ref_u] it and [mug_m] its mug. a file of no
      **   bytes isn't made: [ref_u] has length 0.
      */
        c3_o
        u3f_pour_mint(u3f_pour* por_u, u3f_ref* ref_u, c3_m* mug_m);

      /* u3f_pour_drop(): give the file up.
      */
        void
        u3f_pour_drop(u3f_pour* por_u);

      /* u3f_slab_open(): [len_d] zero bytes to write on. c3n if they
      **   can't be had.
      */
        c3_o
        u3f_slab_open(u3f_slab* sab_u, c3_d len_d);

      /* u3f_slab_grow(): make it [len_d] bytes; [buf_y] may move.
      */
        c3_o
        u3f_slab_grow(u3f_slab* sab_u, c3_d len_d);

      /* u3f_slab_mint(): as u3f_pour_mint().
      */
        c3_o
        u3f_slab_mint(u3f_slab* sab_u, u3f_ref* ref_u, c3_m* mug_m);

      /* u3f_slab_drop(): give the file up.
      */
        void
        u3f_slab_drop(u3f_slab* sab_u);

      /* u3f_file(): a file of the host's, as a file of the store:
      **   cloned if the filesystem can, else copied.
      */
        c3_o
        u3f_file(const c3_c* pax_c, u3f_ref* ref_u, c3_m* mug_m);

      /* u3f_take(): the host's file [pax_c], which must be on the
      **   store's filesystem, becomes a file of the store: moved, not
      **   copied. if it can't be, or what unwinds a computation ends
      **   this first, it's at [pax_c] still, less any zeros it ended in.
      */
        c3_o
        u3f_take(const c3_c* pax_c, u3f_ref* ref_u, c3_m* mug_m);

      /* u3f_keep(): the file [rut_y] is to outlast u3f_tidy(): move it
      **   home, if it isn't there. it isn't on disk until u3f_sync(),
      **   and nothing that is may name it before then: what a crash
      **   leaves of it is replaced when its bytes are next made.
      */
        c3_o
        u3f_keep(const c3_y* rut_y);

      /* u3f_sync(): what was kept since the last call is on disk. if
      **   it's c3n, all of it is owed still, to the next call.
      */
        c3_o
        u3f_sync(void);

      /* u3f_sync_plan(): what was kept since the last call, and what
      **   earlier debts left unpaid, as a debt to pay with
      **   u3f_sync_work(); 0 if there's nothing.
      */
        u3f_debt*
        u3f_sync_plan(void);

      /* u3f_sync_work(): the files of [det_u], and their folder's
      **   entries, are on disk. [det_u] is no longer the caller's: if
      **   it's c3n, the next u3f_sync_plan() has it. on any thread.
      */
        c3_o
        u3f_sync_work(u3f_debt* det_u);

    /** Reading.
    **/
      /* u3f_read(): [len_d] bytes at [off_d] of [ref_u], into [buf_y].
      **   past its end, zeros. c3n if the file can't be read, or hasn't
      **   the bytes [ref_u] says.
      */
        c3_o
        u3f_read(const u3f_ref* ref_u,
                 c3_d           off_d,
                 c3_d           len_d,
                 c3_y*          buf_y);

      /* u3f_open(): the file named [rut_y], open to read: the caller's
      **   to close. -1 if it can't be. for one who reads it elsewhere
      **   than here (a thread of a driver's).
      */
        c3_i
        u3f_open(const c3_y* rut_y);

      /* u3f_hand: a file kept open between reads, for one who reads
      **   many small pieces (a driver's stream): it holds a descriptor
      **   from its first read until u3f_hand_done().
      */
        typedef struct {
          c3_y rut_y[32];                 //  the file's name
          c3_i fid_i;                     //  or -1
        } u3f_hand;

        void
        u3f_hand_init(u3f_hand* han_u);

        void
        u3f_hand_done(u3f_hand* han_u);

      /* u3f_read_with(): as u3f_read(), with the file last read from
      **   kept open in [han_u].
      */
        c3_o
        u3f_read_with(u3f_hand*      han_u,
                      const u3f_ref* ref_u,
                      c3_d           off_d,
                      c3_d           len_d,
                      c3_y*          buf_y);

      /* u3f_scan(): the bytes of [ref_u], in order, to [fun_f], a piece
      **   at a time; c3n from it, or from a read, ends the scan and is
      **   produced.
      */
        c3_o
        u3f_scan(const u3f_ref* ref_u,
                 c3_o         (*fun_f)(void*, const c3_y*, c3_d),
                 void*          ptr_v);

      /* u3f_shed(): let the maps' pages go: they come back from their
      **   files when next read. after reading much of one.
      */
        void
        u3f_shed(void);

      /* u3f_have(): c3y if the file [ref_u] is there to read, and
      **   whole.
      */
        c3_o
        u3f_have(const u3f_ref* ref_u);

      /* u3f_map(): the bytes of [ref_u], mapped read-only until
      **   u3f_tidy(): on a page's boundary, and with zeros after them to
      **   the next 8 bytes, so they can be read as words. 0 if they
      **   can't be, or the file isn't whole.
      */
        const c3_y*
        u3f_map(const u3f_ref* ref_u);

      /* u3f_save(): the first [len_d] bytes of [ref_u], zeros past its
      **   end, as the host's file [pax_c]: cloned if the filesystem can.
      */
        c3_o
        u3f_save(const u3f_ref* ref_u,
                 c3_d           len_d,
                 const c3_c*    pax_c);

      /* u3f_mug(): the mug of the bytes of [ref_u]; 0 if they can't be
      **   read.
      */
        c3_m
        u3f_mug(const u3f_ref* ref_u);

      /* u3f_mug_path(): the mug of the atom that the host's file
      **   [pax_c] is; 0 if it can't be read.
      */
        c3_m
        u3f_mug_path(const c3_c* pax_c);

      /* u3f_mug_fd(): the mug of the atom that is [pre_d] bytes at
      **   [pre_y] and then [len_d] bytes at [off_d] of the open file
      **   [fid_i]; 0 if they can't be read.
      */
        c3_m
        u3f_mug_fd(const c3_y* pre_y, c3_d pre_d,
                   c3_i fid_i, c3_d off_d, c3_d len_d);

    /** Epochs.
    **/
      /* u3f_link(): the file [rut_y] of the folder [old_c] is also in
      **   [new_c]: linked, or copied if it can't be. a copy is whole
      **   and on disk before it has the name.
      */
        c3_o
        u3f_link(const c3_y* rut_y, const c3_c* old_c, const c3_c* new_c);

      /* u3f_link_all(): every file of [old_c] is also in [new_c].
      */
        c3_o
        u3f_link_all(const c3_c* old_c, const c3_c* new_c);

      /* u3f_wipe(): delete the folder [dir_c] and the files in it.
      */
        void
        u3f_wipe(const c3_c* dir_c);

      /* u3f_name(): [rut_y] in hex: 65 bytes at [nam_c].
      */
        void
        u3f_name(const c3_y* rut_y, c3_c* nam_c);

#endif /* ifndef U3_FAR_H */
