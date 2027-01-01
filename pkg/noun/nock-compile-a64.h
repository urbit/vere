/// @file
///
/// An AArch64 encoder for the machine code of u3nc programs
/// (nock-compile-emit.c): the roles and the functions of
/// nock-compile-x64.h, for this machine.  Included by nock-compile-emit.c.
/// Not a standalone header.
///
/// What the lowering was written against, and how it is had here:
///
///   - a call leaves its return address on the stack, under the frame of
///     the callee: here it comes in a register, and _nx_enter() puts it
///     where the other machine's call does, so the frames are the same;
///   - an instruction of arithmetic sets the flags: the ones here that
///     set them are used, and a test follows an or;
///   - an instruction works on a word in memory, or with any immediate:
///     here through the registers the encoder keeps (nx_ip0: an address;
///     nx_ip1: a value; nx_ip2: an immediate);
///   - a helper keeps every register but nx_t5 and the one its product
///     comes in: the convention of the helpers here (preserve_most) keeps
///     the slot registers and not the scratch, so a helper is called
///     through a veneer (_nx_veneer()) that keeps the rest;
///   - a jump reaches anywhere in the arena: here 128 megabytes, which is
///     the size of the arena (_nx_arena_z), and a conditional one a
///     megabyte, which is the most code a function may have
///     (_nx_code_max).

/* the registers, by their numbers in the encoding; 31 is the stack
** pointer, or zero, by the instruction
*/
enum {
  nx_x0,  nx_x1,  nx_x2,  nx_x3,  nx_x4,  nx_x5,  nx_x6,  nx_x7,
  nx_x8,  nx_x9,  nx_x10, nx_x11, nx_x12, nx_x13, nx_x14, nx_x15,
  nx_x16, nx_x17, nx_x18, nx_x19, nx_x20, nx_x21, nx_x22, nx_x23,
  nx_x24, nx_x25, nx_x26, nx_x27, nx_x28, nx_x29, nx_x30, nx_x31
};

/* their roles: see nock-compile-x64.h.  A C function keeps x19 to x28;
** a helper, x9 to x15 too.
*/
enum {
  nx_t0 = nx_x4, nx_t1 = nx_x3, nx_t2 = nx_x2, nx_t3 = nx_x1,
  nx_t4 = nx_x0, nx_t5 = nx_x5,
  nx_a0 = nx_x0, nx_a1 = nx_x1, nx_a2 = nx_x2, nx_a3 = nx_x3,
  nx_bas = nx_x27, nx_ctx = nx_x28, nx_sp = nx_x31,
  nx_ip0 = nx_x16, nx_ip1 = nx_x17, nx_ip2 = nx_x15,
  nx_lr = nx_x30, nx_zr = nx_x31
};

#define _nx_sot_w    7
#define _nx_sot_kep  4
#define _nx_shadow   0

static const c3_y _nx_sot_y[_nx_sot_w] = {
  nx_x19, nx_x20, nx_x21, nx_x22, nx_x9, nx_x10, nx_x11
};
static const c3_y _nx_sav_y[6] = {
  nx_x19, nx_x20, nx_x21, nx_x22, nx_x27, nx_x28
};
#define _nx_sav_w  (sizeof(_nx_sav_y) / sizeof(_nx_sav_y[0]))

#define nx_cr         nx_x0
#define _nx_arena_z   ((c3_z)128 << 20)
#define _nx_code_max  ((c3_w)1 << 20)
#define _nx_veneers   1

/* the word of the loom: see nock-compile-x64.h.
*/
#ifdef VERE64
#  define _nx_W   1
#  define _nx_ws  3
#  define _nx_os  1
#else
#  define _nx_W   0
#  define _nx_ws  2
#  define _nx_os  2
#endif

/* conditions, after a compare, a test, an and or an or: as the
** instruction has them
*/
enum {
  nx_e = 0, nx_ne = 1, nx_ae = 2, nx_b = 3, nx_s = 4, nx_ns = 5,
  nx_o = 6, nx_no = 7, nx_a = 8, nx_be = 9
};

/* arithmetic
*/
enum { nx_add = 0, nx_or = 1, nx_and = 4, nx_sub = 5, nx_xor = 6, nx_cmp = 7 };

/* nx_fix: an instruction that waits for an address.
*/
enum {
  nx_b26,     //  a jump or a call: the distance to a label, or to an
              //  address outside the code
  nx_b19,     //  a conditional jump, or the load of a word of the code:
              //  the distance to a label
  nx_adr,     //  the address of a label
  nx_adrp,    //  the page of an address outside the code
  nx_abs64    //  eight bytes, the address of a label
};

typedef struct {
  c3_w  pos_w;    //  where
  c3_y  kin_y;    //  nx_b26..
  c3_w  lab_w;    //  the label, or ~0
  c3_d  ext_d;    //  the address
} nx_fix;

/* nx_asm: code being written.
*/
typedef struct {
  c3_y*   buf_y;    //  the code
  c3_w    len_w;    //    its length
  c3_w    cap_w;    //    and its capacity
  c3_w*   lab_w;    //  label -> offset, or ~0 until bound
  c3_w    lan_w;
  c3_w    lac_w;
  nx_fix* fix_u;    //  the places that wait
  c3_w    fin_w;
  c3_w    fic_w;
} nx_asm;

#define _nx_grow(ptr, len, cap, typ)  do {                                      \
    if ( (len) >= (cap) ) {                                                     \
      (cap) = (cap) ? (2 * (cap)) : 64;                                         \
      (ptr) = c3_realloc((ptr), (cap) * sizeof(typ));                           \
    }                                                                           \
  } while ( 0 )

/* _nx_i(): an instruction.
*/
static inline void
_nx_i(nx_asm* asm_u, c3_h ins_h)
{
  if ( (asm_u->len_w + 4) > asm_u->cap_w ) {
    asm_u->cap_w = asm_u->cap_w ? (2 * asm_u->cap_w) : 1024;
    asm_u->buf_y = c3_realloc(asm_u->buf_y, asm_u->cap_w);
  }
  memcpy(asm_u->buf_y + asm_u->len_w, &ins_h, 4);
  asm_u->len_w += 4;
}

static c3_w
_nx_label(nx_asm* asm_u)
{
  _nx_grow(asm_u->lab_w, asm_u->lan_w, asm_u->lac_w, c3_w);
  asm_u->lab_w[asm_u->lan_w] = ~(c3_w)0;
  return asm_u->lan_w++;
}

static void
_nx_bind(nx_asm* asm_u, c3_w lab_w)
{
  u3_assert( ~(c3_w)0 == asm_u->lab_w[lab_w] );
  asm_u->lab_w[lab_w] = asm_u->len_w;
}

/* _nx_wait(): the instruction ins_h, which waits; for nx_abs64, eight
**             bytes.
*/
static void
_nx_wait(nx_asm* asm_u, c3_y kin_y, c3_w lab_w, c3_d ext_d, c3_h ins_h)
{
  nx_fix* fix_u;

  _nx_grow(asm_u->fix_u, asm_u->fin_w, asm_u->fic_w, nx_fix);
  fix_u = &asm_u->fix_u[asm_u->fin_w++];
  fix_u->pos_w = asm_u->len_w;
  fix_u->kin_y = kin_y;
  fix_u->lab_w = lab_w;
  fix_u->ext_d = ext_d;

  _nx_i(asm_u, ins_h);
  if ( nx_abs64 == kin_y ) {
    _nx_i(asm_u, 0);
  }
}

/* _nx_link(): the code has its place: it will run at exe_y, and is
**             written at cod_y: fill what waited.
*/
static void
_nx_link(nx_asm* asm_u, c3_y* cod_y, c3_y* exe_y)
{
  c3_w i_w;

  for ( i_w = 0; i_w < asm_u->fin_w; i_w++ ) {
    nx_fix* fix_u = &asm_u->fix_u[i_w];
    c3_y*   her_y = cod_y + fix_u->pos_w;
    c3_d    pc_d  = (c3_d)(uintptr_t)(exe_y + fix_u->pos_w);
    c3_d    tar_d;
    c3_ds   dis_ds;
    c3_h    ins_h;

    if ( ~(c3_w)0 != fix_u->lab_w ) {
      u3_assert( ~(c3_w)0 != asm_u->lab_w[fix_u->lab_w] );
      tar_d = (c3_d)(uintptr_t)(exe_y + asm_u->lab_w[fix_u->lab_w]);
    }
    else {
      tar_d = fix_u->ext_d;
    }
    dis_ds = (c3_ds)(tar_d - pc_d);
    memcpy(&ins_h, her_y, 4);

    switch ( fix_u->kin_y ) {
      case nx_b26: {
        u3_assert( !(dis_ds & 3) && (dis_ds >= -((c3_ds)1 << 27))
                                 && (dis_ds < ((c3_ds)1 << 27)) );
        ins_h |= (c3_h)((dis_ds >> 2) & 0x3ffffff);
        memcpy(her_y, &ins_h, 4);
      } break;

      case nx_b19: {
        u3_assert( !(dis_ds & 3) && (dis_ds >= -((c3_ds)1 << 20))
                                 && (dis_ds < ((c3_ds)1 << 20)) );
        ins_h |= (c3_h)((dis_ds >> 2) & 0x7ffff) << 5;
        memcpy(her_y, &ins_h, 4);
      } break;

      case nx_adr: {
        u3_assert( (dis_ds >= -((c3_ds)1 << 20)) && (dis_ds < ((c3_ds)1 << 20)) );
        ins_h |= ((c3_h)(dis_ds & 3) << 29)
              |  ((c3_h)((dis_ds >> 2) & 0x7ffff) << 5);
        memcpy(her_y, &ins_h, 4);
      } break;

      case nx_adrp: {
        c3_ds pag_ds = (c3_ds)(tar_d >> 12) - (c3_ds)(pc_d >> 12);

        u3_assert( (pag_ds >= -((c3_ds)1 << 20)) && (pag_ds < ((c3_ds)1 << 20)) );
        ins_h |= ((c3_h)(pag_ds & 3) << 29)
              |  ((c3_h)((pag_ds >> 2) & 0x7ffff) << 5);
        memcpy(her_y, &ins_h, 4);
      } break;

      case nx_abs64: {
        memcpy(her_y, &tar_d, 8);
      } break;
    }
  }
}

static void
_nx_done(nx_asm* asm_u)
{
  c3_free(asm_u->buf_y);
  c3_free(asm_u->lab_w);
  c3_free(asm_u->fix_u);
}

/*  the instructions, by their forms; sf_t: on 64 bits
*/
#define _nx_SF(sf_t)  ((sf_t) ? 0x80000000U : 0)

//  op_h: add 0x0b000000, adds 0x2b000000, sub 0x4b000000, subs 0x6b000000;
//  and 0x0a000000, orr 0x2a000000, eor 0x4a000000, ands 0x6a000000:
//  dst <- one op (two << shift); no register is the stack pointer
//
static inline void
_nx_rrr(nx_asm* asm_u, c3_t sf_t, c3_h op_h, c3_y dst_y, c3_y one_y,
        c3_y two_y, c3_y sif_y)
{
  _nx_i(asm_u, _nx_SF(sf_t) | op_h | ((c3_h)two_y << 16) | ((c3_h)sif_y << 10)
               | ((c3_h)one_y << 5) | dst_y);
}

//  add 0x0b206000, subs 0x6b206000..: dst <- one op two, where one, and
//  the destination of the ones that leave the flags, may be the stack
//  pointer; 64 bits
//
static inline void
_nx_rrr_sp(nx_asm* asm_u, c3_h op_h, c3_y dst_y, c3_y one_y, c3_y two_y)
{
  _nx_i(asm_u, 0x80000000U | op_h | ((c3_h)two_y << 16) | ((c3_h)one_y << 5)
               | dst_y);
}

//  add 0x11000000, adds 0x31000000, sub 0x51000000, subs 0x71000000:
//  dst <- one op imm, twelve bits, or with sif_t twelve bits above those;
//  one, and the destination of the ones that leave the flags, may be the
//  stack pointer
//
static inline void
_nx_rri(nx_asm* asm_u, c3_t sf_t, c3_h op_h, c3_y dst_y, c3_y one_y,
        c3_h imm_h, c3_t sif_t)
{
  _nx_i(asm_u, _nx_SF(sf_t) | op_h | (sif_t ? 0x400000 : 0) | (imm_h << 10)
               | ((c3_h)one_y << 5) | dst_y);
}

/* _nx_mask(): the fields of an instruction of logic for an immediate
**             (N, immr, imms, as the instruction has them), if it has
**             them: a run of ones, rotated, repeated every 2, 4, .. or
**             64 bits.
*/
static c3_t
_nx_mask(c3_t sf_t, c3_d imm_d, c3_h* fil_h)
{
  c3_w siz_w = sf_t ? 64 : 32;
  c3_w len_w, rot_w, one_w;
  c3_d mas_d, elm_d;

  if ( !sf_t ) {
    imm_d &= 0xffffffffULL;
    imm_d |= imm_d << 32;
  }
  if ( !imm_d || !~imm_d ) {
    return 0;
  }

  //  the shortest element the immediate repeats
  //
  for ( len_w = 64; len_w > 2; len_w >>= 1 ) {
    c3_w haf_w = len_w >> 1;
    c3_d low_d = ((c3_d)1 << haf_w) - 1;

    if ( (imm_d & low_d) != ((imm_d >> haf_w) & low_d) ) {
      break;
    }
  }
  mas_d = (64 == len_w) ? ~(c3_d)0 : (((c3_d)1 << len_w) - 1);
  elm_d = imm_d & mas_d;

  //  the element, rotated until its ones are its low bits
  //
  for ( rot_w = 0; rot_w < len_w; rot_w++ ) {
    c3_d ror_d = rot_w ? (((elm_d >> rot_w) | (elm_d << (len_w - rot_w))) & mas_d)
                       : elm_d;

    if ( (ror_d & 1) && !(ror_d & (ror_d + 1)) && !((ror_d >> (len_w - 1)) & 1) ) {
      one_w = __builtin_popcountll(ror_d);
      {
        //  the ones start at bit rot_w: the instruction rotates them
        //  right from the low bits
        //
        c3_h imr_h = (len_w - rot_w) % len_w;
        c3_h ims_h = ((~(len_w - 1) << 1) | (one_w - 1)) & 0x3f;
        c3_h n_h   = (64 == len_w) ? 1 : 0;

        (void)siz_w;
        *fil_h = (n_h << 22) | (imr_h << 16) | (ims_h << 10);
        return 1;
      }
    }
  }
  return 0;
}

/*  moves
*/
static void
_nx_mov_rr64(nx_asm* asm_u, c3_y dst_y, c3_y src_y)
{
  if ( (nx_sp == dst_y) || (nx_sp == src_y) ) {
    _nx_rri(asm_u, 1, 0x11000000, dst_y, src_y, 0, 0);
  }
  else {
    _nx_rrr(asm_u, 1, 0x2a000000, dst_y, nx_zr, src_y, 0);
  }
}

static void
_nx_mov_rr(nx_asm* asm_u, c3_y dst_y, c3_y src_y)
{
  if ( dst_y != src_y ) {
    _nx_rrr(asm_u, _nx_W, 0x2a000000, dst_y, nx_zr, src_y, 0);
  }
}

//  sixteen bits at a time: the first with the others zero, or all ones
//
static void
_nx_mov_i(nx_asm* asm_u, c3_t sf_t, c3_y dst_y, c3_d imm_d)
{
  c3_w num_w = sf_t ? 4 : 2;
  c3_w zer_w = 0, one_w = 0, i_w;
  c3_t neg_t, fir_t = 1;

  if ( !sf_t ) {
    imm_d &= 0xffffffffULL;
  }
  for ( i_w = 0; i_w < num_w; i_w++ ) {
    c3_h par_h = (imm_d >> (16 * i_w)) & 0xffff;

    zer_w += (0 == par_h);
    one_w += (0xffff == par_h);
  }
  neg_t = (one_w > zer_w);

  for ( i_w = 0; i_w < num_w; i_w++ ) {
    c3_h par_h = (imm_d >> (16 * i_w)) & 0xffff;

    if ( par_h == (neg_t ? 0xffff : 0) ) {
      continue;
    }
    if ( fir_t ) {
      _nx_i(asm_u, _nx_SF(sf_t) | (neg_t ? 0x12800000 : 0x52800000)
                   | (i_w << 21) | ((neg_t ? (~par_h & 0xffff) : par_h) << 5)
                   | dst_y);
      fir_t = 0;
    }
    else {
      _nx_i(asm_u, _nx_SF(sf_t) | 0x72800000 | (i_w << 21) | (par_h << 5)
                   | dst_y);
    }
  }
  if ( fir_t ) {
    _nx_i(asm_u, _nx_SF(sf_t) | (neg_t ? 0x12800000 : 0x52800000) | dst_y);
  }
}

static void
_nx_mov_ri64(nx_asm* asm_u, c3_y dst_y, c3_d imm_d)
{
  _nx_mov_i(asm_u, 1, dst_y, imm_d);
}

static void
_nx_mov_ri(nx_asm* asm_u, c3_y dst_y, c3_w imm_w)
{
  _nx_mov_i(asm_u, _nx_W, dst_y, (c3_d)imm_w);
}

/* _nx_fits(): any word can be the immediate of the functions here.
*/
static inline c3_t
_nx_fits(c3_w imm_w)
{
  (void)imm_w;
  return 1;
}

/* _nx_add_i(): dst <- one + dis, 64 bits, the flags left: either may be
**              the stack pointer.
*/
static void
_nx_add_i(nx_asm* asm_u, c3_y dst_y, c3_y one_y, c3_ds dis_ds)
{
  c3_h op_h  = (dis_ds < 0) ? 0x51000000 : 0x11000000;
  c3_d abs_d = (dis_ds < 0) ? (c3_d)-dis_ds : (c3_d)dis_ds;

  u3_assert( abs_d < ((c3_d)1 << 24) );
  if ( (abs_d & 0xfff) || !abs_d ) {
    _nx_rri(asm_u, 1, op_h, dst_y, one_y, abs_d & 0xfff, 0);
    one_y = dst_y;
  }
  if ( abs_d >> 12 ) {
    _nx_rri(asm_u, 1, op_h, dst_y, one_y, abs_d >> 12, 1);
  }
}

/* _nx_ea(): the address [bas + (idx << sca) + dis], idx ~0 for none, as
**           an instruction that reads or writes 1 << siz_y bytes can have
**           it: a base and a distance, the base nx_ip0 if it had to be
**           made.
*/
static c3_y
_nx_ea(nx_asm* asm_u, c3_y siz_y, c3_y bas_y, c3_y idx_y, c3_y sca_y,
       int32_t* dis_i)
{
  if ( 0xff != idx_y ) {
    u3_assert( nx_sp != bas_y );
    _nx_rrr(asm_u, 1, 0x0b000000, nx_ip0, bas_y, idx_y, sca_y);
    bas_y = nx_ip0;
  }
  if (  ((*dis_i >= 0) && !(*dis_i & ((1 << siz_y) - 1))
                       && ((*dis_i >> siz_y) < 4096))
     || ((*dis_i >= -256) && (*dis_i <= 255)) )
  {
    return bas_y;
  }
  _nx_add_i(asm_u, nx_ip0, bas_y, *dis_i);
  *dis_i = 0;
  return nx_ip0;
}

/* _nx_mem(): read (lod_t) or write reg_y, 1 << siz_y bytes, at
**            [bas + dis], which _nx_ea() has made.
*/
static void
_nx_mem(nx_asm* asm_u, c3_t lod_t, c3_y siz_y, c3_y reg_y, c3_y bas_y,
        int32_t dis_i)
{
  c3_h siz_h = (c3_h)siz_y << 30;

  if ( (dis_i >= 0) && !(dis_i & ((1 << siz_y) - 1)) && ((dis_i >> siz_y) < 4096) ) {
    _nx_i(asm_u, siz_h | (lod_t ? 0x39400000 : 0x39000000)
                 | ((c3_h)(dis_i >> siz_y) << 10) | ((c3_h)bas_y << 5) | reg_y);
  }
  else {
    u3_assert( (dis_i >= -256) && (dis_i <= 255) );
    _nx_i(asm_u, siz_h | (lod_t ? 0x38400000 : 0x38000000)
                 | (((c3_h)dis_i & 0x1ff) << 12) | ((c3_h)bas_y << 5) | reg_y);
  }
}

//  the same, at any [bas + (idx << sca) + dis]
//
static void
_nx_acc(nx_asm* asm_u, c3_t lod_t, c3_y siz_y, c3_y reg_y, c3_y bas_y,
        c3_y idx_y, c3_y sca_y, int32_t dis_i)
{
  if ( (0xff != idx_y) && !dis_i && (!sca_y || (sca_y == siz_y)) ) {
    //  the form with an index
    //
    _nx_i(asm_u, ((c3_h)siz_y << 30) | (lod_t ? 0x38606800 : 0x38206800)
                 | (sca_y ? 0x1000 : 0) | ((c3_h)idx_y << 16)
                 | ((c3_h)bas_y << 5) | reg_y);
    return;
  }
  bas_y = _nx_ea(asm_u, siz_y, bas_y, idx_y, sca_y, &dis_i);
  _nx_mem(asm_u, lod_t, siz_y, reg_y, bas_y, dis_i);
}

#define _nx_wz   (_nx_W ? 3 : 2)    //  the size of a word, as _nx_mem() has it
#define _nx_no   0xff               //  no index

static void
_nx_ld(nx_asm* asm_u, c3_y dst_y, c3_y bas_y, int32_t dis_i)
{
  _nx_acc(asm_u, 1, _nx_wz, dst_y, bas_y, _nx_no, 0, dis_i);
}

static void
_nx_st(nx_asm* asm_u, c3_y bas_y, int32_t dis_i, c3_y src_y)
{
  _nx_acc(asm_u, 0, _nx_wz, src_y, bas_y, _nx_no, 0, dis_i);
}

//  a zero is written from the register that is zero
//
static void
_nx_st_i(nx_asm* asm_u, c3_y bas_y, int32_t dis_i, c3_w imm_w)
{
  if ( imm_w ) {
    _nx_mov_ri(asm_u, nx_ip1, imm_w);
  }
  _nx_acc(asm_u, 0, _nx_wz, imm_w ? nx_ip1 : nx_zr, bas_y, _nx_no, 0, dis_i);
}

static void
_nx_ld32(nx_asm* asm_u, c3_y dst_y, c3_y bas_y, int32_t dis_i)
{
  _nx_acc(asm_u, 1, 2, dst_y, bas_y, _nx_no, 0, dis_i);
}

static void
_nx_st32(nx_asm* asm_u, c3_y bas_y, int32_t dis_i, c3_y src_y)
{
  _nx_acc(asm_u, 0, 2, src_y, bas_y, _nx_no, 0, dis_i);
}

//  the stack pointer is read through a register
//
static void
_nx_ld64(nx_asm* asm_u, c3_y dst_y, c3_y bas_y, int32_t dis_i)
{
  if ( nx_sp == dst_y ) {
    _nx_acc(asm_u, 1, 3, nx_ip1, bas_y, _nx_no, 0, dis_i);
    _nx_mov_rr64(asm_u, nx_sp, nx_ip1);
  }
  else {
    _nx_acc(asm_u, 1, 3, dst_y, bas_y, _nx_no, 0, dis_i);
  }
}

static void
_nx_st64(nx_asm* asm_u, c3_y bas_y, int32_t dis_i, c3_y src_y)
{
  u3_assert( nx_sp != src_y );
  _nx_acc(asm_u, 0, 3, src_y, bas_y, _nx_no, 0, dis_i);
}

static void
_nx_ldx(nx_asm* asm_u, c3_y dst_y, c3_y bas_y, c3_y idx_y, int32_t dis_i)
{
  _nx_acc(asm_u, 1, _nx_wz, dst_y, bas_y, idx_y, _nx_os, dis_i);
}

static void
_nx_stx(nx_asm* asm_u, c3_y bas_y, c3_y idx_y, int32_t dis_i, c3_y src_y)
{
  _nx_acc(asm_u, 0, _nx_wz, src_y, bas_y, idx_y, _nx_os, dis_i);
}

static void
_nx_stx_i(nx_asm* asm_u, c3_y bas_y, c3_y idx_y, int32_t dis_i, c3_w imm_w)
{
  if ( imm_w ) {
    _nx_mov_ri(asm_u, nx_ip1, imm_w);
  }
  _nx_acc(asm_u, 0, _nx_wz, imm_w ? nx_ip1 : nx_zr, bas_y, idx_y, _nx_os,
          dis_i);
}

/* _nx_out(): the address ext_d, outside the code: its page to nx_ip0,
**            and the rest of it, which is the distance of what is read
**            or written there.
*/
static int32_t
_nx_out(nx_asm* asm_u, c3_d ext_d)
{
  _nx_wait(asm_u, nx_adrp, ~(c3_w)0, ext_d, 0x90000000 | nx_ip0);
  return (int32_t)(ext_d & 0xfff);
}

//  the word at a label, or outside the code
//
static void
_nx_ld_s(nx_asm* asm_u, c3_y siz_y, c3_y dst_y, c3_w lab_w, c3_d ext_d)
{
  if ( ~(c3_w)0 == lab_w ) {
    int32_t dis_i = _nx_out(asm_u, ext_d);

    _nx_acc(asm_u, 1, siz_y, dst_y, nx_ip0, _nx_no, 0, dis_i);
  }
  else {
    _nx_wait(asm_u, nx_b19, lab_w, 0,
             ((3 == siz_y) ? 0x58000000 : 0x18000000) | dst_y);
  }
}

static void
_nx_ld_l(nx_asm* asm_u, c3_y dst_y, c3_w lab_w, c3_d ext_d)
{
  _nx_ld_s(asm_u, _nx_wz, dst_y, lab_w, ext_d);
}

static void
_nx_ld64_l(nx_asm* asm_u, c3_y dst_y, c3_w lab_w, c3_d ext_d)
{
  _nx_ld_s(asm_u, 3, dst_y, lab_w, ext_d);
}

static void
_nx_st_l(nx_asm* asm_u, c3_w lab_w, c3_d ext_d, c3_y src_y)
{
  if ( ~(c3_w)0 == lab_w ) {
    int32_t dis_i = _nx_out(asm_u, ext_d);

    _nx_acc(asm_u, 0, _nx_wz, src_y, nx_ip0, _nx_no, 0, dis_i);
  }
  else {
    _nx_wait(asm_u, nx_adr, lab_w, 0, 0x10000000 | nx_ip0);
    _nx_mem(asm_u, 0, _nx_wz, src_y, nx_ip0, 0);
  }
}

//  _nx_lea(): dst <- bas + dis, a word; _nx_lea2(): dst <- bas + idx;
//  _nx_lea64(): the address [bas + dis]: the flags are left
//
static void
_nx_lea(nx_asm* asm_u, c3_y dst_y, c3_y bas_y, int32_t dis_i)
{
  c3_h op_h  = (dis_i < 0) ? 0x51000000 : 0x11000000;
  c3_h abs_h = (dis_i < 0) ? (c3_h)-dis_i : (c3_h)dis_i;

  if ( abs_h < 4096 ) {
    _nx_rri(asm_u, _nx_W, op_h, dst_y, bas_y, abs_h, 0);
  }
  else {
    _nx_mov_i(asm_u, 1, nx_ip1, (c3_d)(c3_ds)dis_i);
    _nx_rrr(asm_u, _nx_W, 0x0b000000, dst_y, bas_y, nx_ip1, 0);
  }
}

static void
_nx_lea2(nx_asm* asm_u, c3_y dst_y, c3_y bas_y, c3_y idx_y)
{
  _nx_rrr(asm_u, _nx_W, 0x0b000000, dst_y, bas_y, idx_y, 0);
}

static void
_nx_lea64(nx_asm* asm_u, c3_y dst_y, c3_y bas_y, int32_t dis_i)
{
  _nx_add_i(asm_u, dst_y, bas_y, dis_i);
}

static void
_nx_lea64w(nx_asm* asm_u, c3_y dst_y, c3_y bas_y, c3_y idx_y)
{
  _nx_rrr(asm_u, 1, 0x0b000000, dst_y, bas_y, idx_y, _nx_ws);
}

static void
_nx_ldw(nx_asm* asm_u, c3_y dst_y, c3_y bas_y, c3_y idx_y, int32_t dis_i)
{
  _nx_acc(asm_u, 1, _nx_wz, dst_y, bas_y, idx_y, _nx_ws, dis_i);
}

static void
_nx_lea64_l(nx_asm* asm_u, c3_y dst_y, c3_w lab_w)
{
  _nx_wait(asm_u, nx_adr, lab_w, 0, 0x10000000 | dst_y);
}

static void
_nx_lea64x(nx_asm* asm_u, c3_y dst_y, c3_y bas_y, c3_y idx_y, int32_t dis_i)
{
  _nx_rrr(asm_u, 1, 0x0b000000, dst_y, bas_y, idx_y, _nx_os);
  if ( dis_i ) {
    _nx_add_i(asm_u, dst_y, dst_y, dis_i);
  }
}

/*  arithmetic and tests: op is nx_add..nx_cmp; the flags are set as the
**  other machine sets them, for the conditions above
*/
//  dst <- one op two
//
static void
_nx_alu(nx_asm* asm_u, c3_t sf_t, c3_y op_y, c3_y dst_y, c3_y one_y,
        c3_y two_y)
{
  switch ( op_y ) {
    default: u3_assert( 0 );

    case nx_add: _nx_rrr(asm_u, sf_t, 0x2b000000, dst_y, one_y, two_y, 0); break;
    case nx_sub: _nx_rrr(asm_u, sf_t, 0x6b000000, dst_y, one_y, two_y, 0); break;
    case nx_and: _nx_rrr(asm_u, sf_t, 0x6a000000, dst_y, one_y, two_y, 0); break;

    case nx_cmp: {
      if ( nx_sp == one_y ) {
        u3_assert( sf_t );
        _nx_rrr_sp(asm_u, 0x6b206000, nx_zr, one_y, two_y);
      }
      else {
        _nx_rrr(asm_u, sf_t, 0x6b000000, nx_zr, one_y, two_y, 0);
      }
    } break;

    case nx_or:
    case nx_xor: {
      _nx_rrr(asm_u, sf_t, (nx_or == op_y) ? 0x2a000000 : 0x4a000000,
              dst_y, one_y, two_y, 0);
      _nx_rrr(asm_u, sf_t, 0x6a000000, nx_zr, dst_y, dst_y, 0);
    } break;
  }
}

//  dst <- one op imm
//
static void
_nx_alu_i(nx_asm* asm_u, c3_t sf_t, c3_y op_y, c3_y dst_y, c3_y one_y,
          c3_d imm_d)
{
  c3_h fil_h;

  if ( !sf_t ) {
    imm_d &= 0xffffffffULL;
  }
  switch ( op_y ) {
    case nx_add: case nx_sub: case nx_cmp: {
      if ( imm_d < 4096 ) {
        _nx_rri(asm_u, sf_t, (nx_add == op_y) ? 0x31000000 : 0x71000000,
                (nx_cmp == op_y) ? nx_zr : dst_y, one_y, (c3_h)imm_d, 0);
        return;
      }
    } break;

    case nx_and: {
      if ( _nx_mask(sf_t, imm_d, &fil_h) ) {
        _nx_i(asm_u, _nx_SF(sf_t) | 0x72000000 | fil_h | ((c3_h)one_y << 5)
                     | dst_y);
        return;
      }
    } break;

    case nx_or: case nx_xor: {
      if ( _nx_mask(sf_t, imm_d, &fil_h) ) {
        _nx_i(asm_u, _nx_SF(sf_t) | ((nx_or == op_y) ? 0x32000000 : 0x52000000)
                     | fil_h | ((c3_h)one_y << 5) | dst_y);
        _nx_rrr(asm_u, sf_t, 0x6a000000, nx_zr, dst_y, dst_y, 0);
        return;
      }
    } break;
  }
  _nx_mov_i(asm_u, sf_t, nx_ip2, imm_d);
  _nx_alu(asm_u, sf_t, op_y, dst_y, one_y, nx_ip2);
}

static void
_nx_alu_rr(nx_asm* asm_u, c3_y op_y, c3_y dst_y, c3_y src_y)
{
  _nx_alu(asm_u, _nx_W, op_y, dst_y, dst_y, src_y);
}

static void
_nx_alu_ri(nx_asm* asm_u, c3_y op_y, c3_y dst_y, c3_w imm_w)
{
  _nx_alu_i(asm_u, _nx_W, op_y, dst_y, dst_y, (c3_d)imm_w);
}

//  dst op= [bas + dis]
//
static void
_nx_alu_rm(nx_asm* asm_u, c3_y op_y, c3_y dst_y, c3_y bas_y, int32_t dis_i)
{
  _nx_acc(asm_u, 1, _nx_wz, nx_ip1, bas_y, _nx_no, 0, dis_i);
  _nx_alu(asm_u, _nx_W, op_y, dst_y, dst_y, nx_ip1);
}

//  the word at [bas + (idx << sca) + dis] op= a register, or, with
//  src_y _nx_no, an immediate
//
static void
_nx_alu_m(nx_asm* asm_u, c3_y siz_y, c3_y op_y, c3_y bas_y, c3_y idx_y,
          c3_y sca_y, int32_t dis_i, c3_y src_y, c3_d imm_d)
{
  bas_y = _nx_ea(asm_u, siz_y, bas_y, idx_y, sca_y, &dis_i);
  _nx_mem(asm_u, 1, siz_y, nx_ip1, bas_y, dis_i);
  if ( _nx_no == src_y ) {
    _nx_alu_i(asm_u, 3 == siz_y, op_y, nx_ip1, nx_ip1, imm_d);
  }
  else {
    _nx_alu(asm_u, 3 == siz_y, op_y, nx_ip1, nx_ip1, src_y);
  }
  if ( nx_cmp != op_y ) {
    _nx_mem(asm_u, 0, siz_y, nx_ip1, bas_y, dis_i);
  }
}

//  [bas + dis] op= src
//
static void
_nx_alu_mr(nx_asm* asm_u, c3_y op_y, c3_y bas_y, int32_t dis_i, c3_y src_y)
{
  _nx_alu_m(asm_u, _nx_wz, op_y, bas_y, _nx_no, 0, dis_i, src_y, 0);
}

//  [bas + dis] op= imm
//
static void
_nx_alu_mi(nx_asm* asm_u, c3_y op_y, c3_y bas_y, int32_t dis_i, c3_w imm_w)
{
  _nx_alu_m(asm_u, _nx_wz, op_y, bas_y, _nx_no, 0, dis_i, _nx_no,
            (c3_d)imm_w);
}

//  whether a bit of the byte at [bas + dis] is set
//
static void
_nx_test_mi8(nx_asm* asm_u, c3_y bas_y, int32_t dis_i, c3_y imm_y)
{
  bas_y = _nx_ea(asm_u, 0, bas_y, _nx_no, 0, &dis_i);
  _nx_mem(asm_u, 1, 0, nx_ip1, bas_y, dis_i);
  _nx_alu_i(asm_u, 0, nx_and, nx_zr, nx_ip1, imm_y);
}

//  [bas + idx (the offset of a noun) + dis] op= imm
//
static void
_nx_alu_xi(nx_asm* asm_u, c3_y op_y, c3_y bas_y, c3_y idx_y, int32_t dis_i,
           c3_w imm_w)
{
  _nx_alu_m(asm_u, _nx_wz, op_y, bas_y, idx_y, _nx_os, dis_i, _nx_no,
            (c3_d)imm_w);
}

//  the 64-bit ones the trampolines and the frames use; the stack pointer
//  moves with the flags left
//
static void
_nx_alu_ri64(nx_asm* asm_u, c3_y op_y, c3_y dst_y, int32_t imm_i)
{
  if ( nx_sp == dst_y ) {
    u3_assert( (nx_add == op_y) || (nx_sub == op_y) );
    _nx_add_i(asm_u, nx_sp, nx_sp, (nx_add == op_y) ? (c3_ds)imm_i
                                                    : -(c3_ds)imm_i);
  }
  else {
    _nx_alu_i(asm_u, 1, op_y, dst_y, dst_y, (c3_d)(c3_ds)imm_i);
  }
}

static void
_nx_alu_rm64(nx_asm* asm_u, c3_y op_y, c3_y dst_y, c3_y bas_y, int32_t dis_i)
{
  _nx_acc(asm_u, 1, 3, nx_ip1, bas_y, _nx_no, 0, dis_i);
  _nx_alu(asm_u, 1, op_y, dst_y, dst_y, nx_ip1);
}

static void
_nx_test_rr(nx_asm* asm_u, c3_y one_y, c3_y two_y)
{
  _nx_rrr(asm_u, _nx_W, 0x6a000000, nx_zr, one_y, two_y, 0);
}

static void
_nx_test_rr64(nx_asm* asm_u, c3_y one_y, c3_y two_y)
{
  _nx_rrr(asm_u, 1, 0x6a000000, nx_zr, one_y, two_y, 0);
}

//  shifts: the flags are left
//
static void
_nx_sif(nx_asm* asm_u, c3_t sf_t, c3_t lef_t, c3_y dst_y, c3_y imm_y)
{
  c3_h siz_h = sf_t ? 64 : 32;
  c3_h imr_h = lef_t ? ((siz_h - imm_y) % siz_h) : imm_y;
  c3_h ims_h = lef_t ? (siz_h - 1 - imm_y) : (siz_h - 1);

  _nx_i(asm_u, _nx_SF(sf_t) | 0x53000000 | (sf_t ? 0x400000 : 0)
               | (imr_h << 16) | (ims_h << 10) | ((c3_h)dst_y << 5) | dst_y);
}

static void
_nx_shl_ri(nx_asm* asm_u, c3_y dst_y, c3_y imm_y)
{
  _nx_sif(asm_u, _nx_W, 1, dst_y, imm_y);
}

static void
_nx_shr_ri(nx_asm* asm_u, c3_y dst_y, c3_y imm_y)
{
  _nx_sif(asm_u, _nx_W, 0, dst_y, imm_y);
}

static void
_nx_shr_ri64(nx_asm* asm_u, c3_y dst_y, c3_y imm_y)
{
  _nx_sif(asm_u, 1, 0, dst_y, imm_y);
}

static void
_nx_dec_r(nx_asm* asm_u, c3_y dst_y)
{
  _nx_rri(asm_u, _nx_W, 0x71000000, dst_y, dst_y, 1, 0);
}

//  the word at [bas + idx (the offset of a noun) + dis], one more or one
//  less
//
static void
_nx_incx(nx_asm* asm_u, c3_y bas_y, c3_y idx_y, int32_t dis_i)
{
  _nx_alu_m(asm_u, _nx_wz, nx_add, bas_y, idx_y, _nx_os, dis_i, _nx_no, 1);
}

static void
_nx_decx(nx_asm* asm_u, c3_y bas_y, c3_y idx_y, int32_t dis_i)
{
  _nx_alu_m(asm_u, _nx_wz, nx_sub, bas_y, idx_y, _nx_os, dis_i, _nx_no, 1);
}

//  a counter of eight bytes outside the code, one more
//
static void
_nx_inc64_l(nx_asm* asm_u, c3_d ext_d)
{
  int32_t dis_i = _nx_out(asm_u, ext_d);

  _nx_alu_m(asm_u, 3, nx_add, nx_ip0, _nx_no, 0, dis_i, _nx_no, 1);
}

/*  jumps, calls and the stack
*/
static void
_nx_jcc(nx_asm* asm_u, c3_y con_y, c3_w lab_w)
{
  _nx_wait(asm_u, nx_b19, lab_w, 0, 0x54000000 | con_y);
}

static void
_nx_jcc8(nx_asm* asm_u, c3_y con_y, c3_w lab_w)
{
  _nx_jcc(asm_u, con_y, lab_w);
}

static void
_nx_jmp(nx_asm* asm_u, c3_w lab_w)
{
  _nx_wait(asm_u, nx_b26, lab_w, 0, 0x14000000);
}

static void
_nx_jmp8(nx_asm* asm_u, c3_w lab_w)
{
  _nx_jmp(asm_u, lab_w);
}

static void
_nx_jmp_r(nx_asm* asm_u, c3_y reg_y)
{
  _nx_i(asm_u, 0xd61f0000 | ((c3_h)reg_y << 5));
}

//  a call leaves where to return in nx_lr
//
static void
_nx_call_r(nx_asm* asm_u, c3_y reg_y)
{
  _nx_i(asm_u, 0xd63f0000 | ((c3_h)reg_y << 5));
}

//  through the address at a label of the code, or outside it: two
//  instructions for a label (_nx_site_to())
//
static void
_nx_jmp_l(nx_asm* asm_u, c3_w lab_w, c3_d ext_d)
{
  _nx_ld64_l(asm_u, nx_ip0, lab_w, ext_d);
  _nx_jmp_r(asm_u, nx_ip0);
}

static void
_nx_call_l(nx_asm* asm_u, c3_w lab_w, c3_d ext_d)
{
  _nx_ld64_l(asm_u, nx_ip0, lab_w, ext_d);
  _nx_call_r(asm_u, nx_ip0);
}

static void
_nx_ret(nx_asm* asm_u)
{
  _nx_i(asm_u, 0xd65f03c0);
}

static void
_nx_trap(nx_asm* asm_u)
{
  _nx_i(asm_u, 0xd4200000);
}

//  the 64-bit ones on memory: a compare with, and a store of, a small
//  immediate
//
static void
_nx_cmp_mi64(nx_asm* asm_u, c3_y bas_y, int32_t dis_i, int8_t imm_i)
{
  _nx_alu_m(asm_u, 3, nx_cmp, bas_y, _nx_no, 0, dis_i, _nx_no,
            (c3_d)(c3_ds)imm_i);
}

static void
_nx_st_i64(nx_asm* asm_u, c3_y bas_y, int32_t dis_i, int8_t imm_i)
{
  if ( imm_i ) {
    _nx_mov_i(asm_u, 1, nx_ip1, (c3_d)(c3_ds)imm_i);
  }
  _nx_acc(asm_u, 0, 3, imm_i ? nx_ip1 : nx_zr, bas_y, _nx_no, 0, dis_i);
}

//  to an address outside the code, within reach
//
static void
_nx_jmp_ext(nx_asm* asm_u, c3_d ext_d)
{
  _nx_wait(asm_u, nx_b26, ~(c3_w)0, ext_d, 0x14000000);
}

/*  the frame of a function: fra_w bytes under its return address, which
**  is at [sp + fra_w] while the frame is on: the stack pointer is a
**  multiple of sixteen, so fra_w is eight short of one.
*/
static void
_nx_enter(nx_asm* asm_u, c3_w fra_w)
{
  u3_assert( 8 == (fra_w & 15) );
  _nx_add_i(asm_u, nx_sp, nx_sp, -(c3_ds)(fra_w + 8));
  _nx_acc(asm_u, 0, 3, nx_lr, nx_sp, _nx_no, 0, fra_w);
}

static void
_nx_leave(nx_asm* asm_u, c3_w fra_w)
{
  u3_assert( 8 == (fra_w & 15) );
  _nx_acc(asm_u, 1, 3, nx_lr, nx_sp, _nx_no, 0, fra_w);
  _nx_add_i(asm_u, nx_sp, nx_sp, fra_w + 8);
}

/* _nx_ccall_r(): call the C function whose address is in a register, its
**                arguments in nx_a0.., its product to nx_t0.
*/
static void
_nx_ccall_r(nx_asm* asm_u, c3_y reg_y)
{
  _nx_call_r(asm_u, reg_y);
  _nx_mov_rr64(asm_u, nx_t0, nx_x0);
}

//  the same, through the cell of a helper: its veneer moves the product
//
static void
_nx_ccall_l(nx_asm* asm_u, c3_d ext_d)
{
  _nx_call_l(asm_u, ~(c3_w)0, ext_d);
}

/* _nx_veneer(): what the code calls for the C function at fun_d, a
**               helper: the arguments, which are the scratch, are kept
**               from it, and its product goes to nx_t0, which is kept
**               too if it has none (val_t).
*/
static void
_nx_veneer(nx_asm* asm_u, c3_d fun_d, c3_t val_t)
{
  c3_w fun_w = _nx_label(asm_u);

  _nx_add_i(asm_u, nx_sp, nx_sp, -48);
  _nx_i(asm_u, 0xa9000000 | (0 << 15) | (nx_x1 << 10) | (nx_sp << 5) | nx_x0);
  _nx_i(asm_u, 0xa9000000 | (2 << 15) | (nx_x3 << 10) | (nx_sp << 5) | nx_x2);
  _nx_i(asm_u, 0xa9000000 | (4 << 15) | (nx_lr << 10) | (nx_sp << 5) | nx_x4);
  _nx_ld64_l(asm_u, nx_ip0, fun_w, 0);
  _nx_call_r(asm_u, nx_ip0);
  if ( val_t ) {
    _nx_mov_rr64(asm_u, nx_t0, nx_x0);
    _nx_acc(asm_u, 1, 3, nx_lr, nx_sp, _nx_no, 0, 40);
  }
  else {
    _nx_i(asm_u, 0xa9400000 | (4 << 15) | (nx_lr << 10) | (nx_sp << 5) | nx_x4);
  }
  _nx_i(asm_u, 0xa9400000 | (0 << 15) | (nx_x1 << 10) | (nx_sp << 5) | nx_x0);
  _nx_i(asm_u, 0xa9400000 | (2 << 15) | (nx_x3 << 10) | (nx_sp << 5) | nx_x2);
  _nx_add_i(asm_u, nx_sp, nx_sp, 48);
  _nx_ret(asm_u);
  if ( asm_u->len_w & 7 ) {
    _nx_trap(asm_u);
  }
  _nx_bind(asm_u, fun_w);
  _nx_i(asm_u, (c3_h)fun_d);
  _nx_i(asm_u, (c3_h)(fun_d >> 32));
}

/*  the thunk of a program (_ne_thunk()): nx_t5 <- an address of eight
**  bytes, which follow, and on to a place outside the code; _nx_thunk_w
**  bytes.  Once the program has code, a jump to that (_nx_thunk_to()).
*/
#define _nx_thunk_w  16

static void
_nx_thunk(nx_asm* asm_u, c3_d val_d, c3_d ext_d)
{
  _nx_i(asm_u, 0x58000040 | nx_t5);
  _nx_jmp_ext(asm_u, ext_d);
  _nx_i(asm_u, (c3_h)val_d);
  _nx_i(asm_u, (c3_h)(val_d >> 32));
}

/* _nx_flush(): code was written where it runs at exe_y: the machine
**              forgets what it had read there.
*/
static inline void
_nx_flush(const c3_y* exe_y, c3_z len_z)
{
  __builtin___clear_cache((char*)exe_y, (char*)exe_y + len_z);
}

//  a jump, or a call, from exe_y to tar_y
//
static inline c3_h
_nx_far(const c3_y* exe_y, const c3_y* tar_y, c3_t cal_t)
{
  c3_ds dis_ds = tar_y - exe_y;

  u3_assert( !(dis_ds & 3) && (dis_ds >= -((c3_ds)1 << 27))
                           && (dis_ds < ((c3_ds)1 << 27)) );
  return (cal_t ? 0x94000000 : 0x14000000) | (c3_h)((dis_ds >> 2) & 0x3ffffff);
}

//  wri_y: where the thunk is written; exe_y: where it runs
//
static void
_nx_thunk_to(c3_y* wri_y, const c3_y* exe_y, const c3_y* tar_y)
{
  c3_h ins_h = _nx_far(exe_y, tar_y, 0);

  memcpy(wri_y, &ins_h, 4);
  _nx_flush(exe_y, 4);
}

/*  the call through the cell of a site (_nx_call_l(), _nx_jmp_l()), two
**  instructions at exe_y, written at wri_y: once the site is linked it
**  calls its target directly, and returns to the same place: nothing,
**  call; or, in tail position, jump.
*/
static void
_nx_site_to(c3_y* wri_y, const c3_y* exe_y, const c3_y* tar_y, c3_t tal_t)
{
  c3_h ins_h[2];

  if ( tal_t ) {
    ins_h[0] = _nx_far(exe_y, tar_y, 0);
    memcpy(wri_y, ins_h, 4);
  }
  else {
    //  the call first: what runs between the two writes is whole
    //
    ins_h[0] = 0xd503201f;
    ins_h[1] = _nx_far(exe_y + 4, tar_y, 1);
    memcpy(wri_y + 4, &ins_h[1], 4);
    memcpy(wri_y, &ins_h[0], 4);
  }
  _nx_flush(exe_y, 8);
}

//  eight bytes of data: an address, or the address of a label; before
//  them, the code is padded to a multiple of eight
//
static void
_nx_align8(nx_asm* asm_u)
{
  if ( asm_u->len_w & 7 ) {
    _nx_trap(asm_u);
  }
}

static void
_nx_quad(nx_asm* asm_u, c3_d val_d)
{
  _nx_i(asm_u, (c3_h)val_d);
  _nx_i(asm_u, (c3_h)(val_d >> 32));
}

static void
_nx_quad_l(nx_asm* asm_u, c3_w lab_w)
{
  _nx_wait(asm_u, nx_abs64, lab_w, 0, 0);
}
