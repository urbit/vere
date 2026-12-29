import Jets.SingleWord

namespace Jets.Fragment.Arith
open C Lists

def Scratch.print (u : Scratch) : Bytes :=
    ascii% "/// @file\n///\n/// Atoms as GMP limbs at 32 bits, for the mpn calls of the atom jets.\n///\n" ++
    ascii% "/// At 32 bits an atom's words are half-limbs and are not 8-byte\n" ++
    ascii% "/// aligned: an operand is copied into limbs, and a product out of them\n" ++
    ascii% "/// into a bare slab. Small operands use storage in the scratch struct;\n" ++
    ascii% "/// larger ones a buffer on the road, which a bail discards with it.\n\n" ++
    ascii% "#ifndef U3_JETS_A_LIMBS_H\n#define U3_JETS_A_LIMBS_H\n\n#include \"noun.h\"\n\n#ifndef VERE64\n\n" ++
    ascii% "_Static_assert(2 * sizeof(c3_w) == sizeof(mp_limb_t),\n" ++
    ascii% "               \"a limb is two words\");\n\n/* _cqa_limbs: scratch limbs.\n*/\ntypedef struct {\n" ++
    ascii% "  mp_limb_t  " ++
    ascii% "loc_l[" ++ (if u.localSize = 96 then ascii% "96" else ascii% "?") ++ ascii% "]" ++
    ascii% ";\n  void*      mem_v;\n} _cqa_limbs;\n\n/* _cqa_limbs_get(): [lim_d] limbs of scratch.\n*/\n" ++
    ascii% "static inline mp_limb_t*\n_cqa_limbs_get(_cqa_limbs* scr_u, c3_d lim_d)\n{\n" ++
    ascii% "  scr_u->mem_v = 0;\n\n  if ( lim_d <= (sizeof(scr_u->loc_l) / sizeof(mp_limb_t)) ) {\n" ++
    ascii% "    return scr_u->loc_l;\n  }\n  else {\n    //  in words, with one to align to a limb\n    //\n" ++
    ascii% "    c3_d wor_d = (" ++
    ascii% "lim_d * 2)" ++ (if u.pad then ascii% " + 1" else []) ++
    ascii% ";\n\n    if ( (lim_d > (c3_w_max / 2)) || (wor_d > c3_w_max) ) {\n" ++
    ascii% "      return (u3m_bail(c3__meme), (mp_limb_t*)0);\n    }\n" ++
    ascii% "    scr_u->mem_v = u3a_walloc((c3_w)wor_d);\n" ++
    ascii% "    return c3_align(scr_u->mem_v, sizeof(mp_limb_t), C3_ALGHI);\n  }\n}\n\n" ++
    ascii% "/* _cqa_limbs_put(): release scratch.\n*/\nstatic inline void\n" ++
    ascii% "_cqa_limbs_put(_cqa_limbs* scr_u)\n{\n  if ( scr_u->mem_v ) {\n    " ++
    (if u.release then ascii% "u3a_wfree(scr_u->mem_v);" else []) ++
    ascii% "\n    scr_u->mem_v = 0;\n  }\n}\n\n/* _cqa_limbs_size(): limbs for [len_w] words.\n*/\n" ++
    ascii% "static inline mp_size_t\n_cqa_limbs_size(c3_w len_w)\n{\n" ++
    ascii% "  return (mp_size_t)(((c3_d)len_w + 1) >> 1);\n}\n\n" ++
    ascii% "/* _cqa_limbs_load(): [len_w] words, not 0, into limbs at [lim_l].\n*/\nstatic inline void\n" ++
    ascii% "_cqa_limbs_load(mp_limb_t* lim_l, const c3_w* buf_w, c3_w len_w)\n{\n" ++
    ascii% "  //  an odd length leaves a high half-limb to zero\n  //\n  " ++
    (if u.clear then ascii% "lim_l[_cqa_limbs_size(len_w) - 1] = 0;" else []) ++
    ascii% "\n  memcpy(lim_l, buf_w, (size_t)len_w * sizeof(c3_w));\n}\n\n" ++
    ascii% "/* _cqa_limbs_mint(): an atom of the low [len_d] words of [lim_l]; any\n" ++
    ascii% "**                    words above them must be zero.\n*/\nstatic inline u3_atom\n" ++
    ascii% "_cqa_limbs_mint(const mp_limb_t* lim_l, c3_d len_d)\n{\n  u3i_slab sab_u;\n\n" ++
    ascii% "  u3i_slab_bare(&sab_u, u3a_word_bits_log, len_d);\n" ++
    ascii% "  memcpy(sab_u.buf_w, lim_l, (size_t)len_d * sizeof(c3_w));\n\n" ++
    ascii% "  return u3i_slab_mint(&sab_u);\n}\n\n#endif /* ifndef VERE64 */\n\n" ++
    ascii% "#endif /* ifndef U3_JETS_A_LIMBS_H */\n"
def limbsFile : Bytes := source% "a/limbs.h"

set_option maxRecDepth 16000 in
theorem exact_limbs : scratch.print = limbsFile := by rfl

end Jets.Fragment.Arith
