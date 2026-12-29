import Jets.ScratchSyntax

namespace Jets.Fragment.Arith
open C Lists

structure DivideCode where
  retain : Bool
  release : Bool
  freeQ : Bool
  freeR : Bool
  extra : Bool
  reverse : Bool

def divideCode : DivideCode := ⟨true, true, true, true, true, false⟩

def DivideCode.print (u : DivideCode) : Bytes :=
    ascii% "/// @file\n///\n/// +div, +mod and +dvr's shared division.\n\n#ifndef U3_JETS_A_DIVIDE_H\n" ++
    ascii% "#define U3_JETS_A_DIVIDE_H\n\n#include \"noun.h\"\n#include \"limbs.h\"\n\n#ifdef VERE64\n" ++
    ascii% "_Static_assert(sizeof(mp_limb_t) == sizeof(c3_w),\n" ++
    ascii% "               \"an atom's words are GMP limbs\");\n#endif\n\n" ++
    ascii% "/* _cqa_divide(): [a] by [b], not 0: the quotient into [*q], the remainder\n" ++
    ascii% "**                into [*r], each if asked for (non-null). Products are\n" ++
    ascii% "**                new; [a] and [b] are borrowed.\n**\n" ++
    ascii% "**   Neither operand is copied: the quotient and the remainder are\n" ++
    ascii% "**   computed into bare slabs, from the operands' words in place.\n*/\nstatic inline void\n" ++
    ascii% "_cqa_divide(u3_atom a, u3_atom b, u3_atom* q, u3_atom* r)\n{\n  const c3_w* a_buf_w;\n" ++
    ascii% "  const c3_w* b_buf_w;\n  c3_w        a_len_w, b_len_w;\n\n" ++
    ascii% "  if ( _(u3a_is_cat(a)) && _(u3a_is_cat(b)) ) {\n    if ( q ) *q = a / b;\n" ++
    ascii% "    if ( r ) *r = a % b;\n    return;\n  }\n\n  //  a direct atom is one word, 0 included\n  //\n" ++
    ascii% "  a_buf_w = u3r_word_buffer(&a, &a_len_w);\n  b_buf_w = u3r_word_buffer(&b, &b_len_w);\n\n" ++
    ascii% "  //  [a] under [b]: no quotient, all remainder\n  //\n  {\n" ++
    ascii% "    c3_o les_o = __(a_len_w < b_len_w);\n\n    if ( a_len_w == b_len_w ) {\n" ++
    ascii% "      c3_w i_w = a_len_w;\n\n      while ( i_w && (a_buf_w[i_w - 1] == b_buf_w[i_w - 1]) ) {\n" ++
    ascii% "        i_w--;\n      }\n      les_o = __(i_w && (" ++
    (if u.reverse then ascii% "b_buf_w[i_w - 1] < a_buf_w[i_w - 1]" else ascii% "a_buf_w[i_w - 1] < b_buf_w[i_w - 1]") ++
    ascii% "));\n    }\n\n    if ( _(les_o) ) {\n      if ( q ) *q = 0;\n      if ( r ) *r = " ++
    (gainText u.retain (ascii% "a")) ++
    ascii% ";\n      return;\n    }\n  }\n\n  //  a one-word divisor\n  //\n  if ( 1 == b_len_w ) {\n" ++
    ascii% "    c3_w d_w = b_buf_w[0];\n    c3_w rem_w;\n\n#ifdef VERE64\n    if ( q ) {\n" ++
    ascii% "      u3i_slab sab_u;\n      u3i_slab_bare(&sab_u, u3a_word_bits_log, a_len_w);\n" ++
    ascii% "      rem_w = mpn_divrem_1((mp_limb_t*)sab_u.buf_w, 0,\n" ++
    ascii% "                           (const mp_limb_t*)a_buf_w, a_len_w, d_w);\n" ++
    ascii% "      *q = u3i_slab_mint(&sab_u);\n    }\n    else {\n" ++
    ascii% "      rem_w = mpn_mod_1((const mp_limb_t*)a_buf_w, a_len_w, d_w);\n    }\n#else\n" ++
    ascii% "    c3_d rem_d = 0;\n\n    if ( q ) {\n      u3i_slab sab_u;\n" ++
    ascii% "      u3i_slab_bare(&sab_u, u3a_word_bits_log, a_len_w);\n\n" ++
    ascii% "      for ( c3_w i_w = a_len_w; i_w > 0; i_w-- ) {\n" ++
    ascii% "        c3_d cur_d = (rem_d << u3a_word_bits) | a_buf_w[i_w - 1];\n" ++
    ascii% "        sab_u.buf_w[i_w - 1] = (c3_w)(cur_d / d_w);\n        rem_d = cur_d % d_w;\n      }\n" ++
    ascii% "      *q = u3i_slab_mint(&sab_u);\n    }\n    else {\n" ++
    ascii% "      for ( c3_w i_w = a_len_w; i_w > 0; i_w-- ) {\n" ++
    ascii% "        rem_d = ((rem_d << u3a_word_bits) | a_buf_w[i_w - 1]) % d_w;\n      }\n    }\n\n" ++
    ascii% "    rem_w = (c3_w)rem_d;\n#endif\n\n    if ( r ) *r = u3i_word(rem_w);\n    return;\n  }\n\n" ++
    ascii% "  //  a longer divisor\n  //\n#ifdef VERE64\n  {\n    u3i_slab quo_u, rem_u;\n\n" ++
    ascii% "    u3i_slab_bare(&quo_u, u3a_word_bits_log, " ++
    ascii% "(c3_d)(a_len_w - b_len_w)" ++ (if u.extra then ascii% " + 1" else []) ++
    ascii% ");\n    u3i_slab_bare(&rem_u, u3a_word_bits_log, b_len_w);\n\n" ++
    ascii% "    mpn_tdiv_qr((mp_limb_t*)quo_u.buf_w, (mp_limb_t*)rem_u.buf_w, 0,\n" ++
    ascii% "                (const mp_limb_t*)a_buf_w, a_len_w,\n" ++
    ascii% "                (const mp_limb_t*)b_buf_w, b_len_w);\n\n" ++
    ascii% "    if ( q ) *q = u3i_slab_mint(&quo_u); else " ++
    (if u.freeQ then ascii% "u3i_slab_free(&quo_u);" else []) ++
    ascii% "\n    if ( r ) *r = u3i_slab_mint(&rem_u); else " ++
    (if u.freeR then ascii% "u3i_slab_free(&rem_u);" else []) ++
    ascii% "\n  }\n#else\n  {\n    //  limbs for [a], [b], the quotient and the remainder, in one buffer;\n" ++
    ascii% "    //  [b]'s top word is not 0, so neither is its top limb\n    //\n" ++
    ascii% "    mp_size_t  a_lim_i = _cqa_limbs_size(a_len_w);\n" ++
    ascii% "    mp_size_t  b_lim_i = _cqa_limbs_size(b_len_w);\n" ++
    ascii% "    mp_size_t  q_lim_i = (a_lim_i - b_lim_i) + 1;\n    _cqa_limbs scr_u;\n" ++
    ascii% "    mp_limb_t* a_lim_l = _cqa_limbs_get(&scr_u, (c3_d)a_lim_i + b_lim_i\n" ++
    ascii% "                                               + q_lim_i + b_lim_i);\n" ++
    ascii% "    mp_limb_t* b_lim_l = a_lim_l + a_lim_i;\n    mp_limb_t* q_lim_l = b_lim_l + b_lim_i;\n" ++
    ascii% "    mp_limb_t* r_lim_l = q_lim_l + q_lim_i;\n\n" ++
    ascii% "    _cqa_limbs_load(a_lim_l, a_buf_w, a_len_w);\n" ++
    ascii% "    _cqa_limbs_load(b_lim_l, b_buf_w, b_len_w);\n\n" ++
    ascii% "    mpn_tdiv_qr(q_lim_l, r_lim_l, 0, a_lim_l, a_lim_i, b_lim_l, b_lim_i);\n\n" ++
    ascii% "    //  the quotient fits in [a_len_w - b_len_w + 1] words, the remainder\n" ++
    ascii% "    //  in [b_len_w]: any above are zero\n    //\n" ++
    ascii% "    if ( q ) *q = _cqa_limbs_mint(q_lim_l, (c3_d)(a_len_w - b_len_w) + 1);\n" ++
    ascii% "    if ( r ) *r = _cqa_limbs_mint(r_lim_l, b_len_w);\n\n    " ++
    (if u.release then ascii% "_cqa_limbs_put(&scr_u);" else []) ++
    ascii% "\n  }\n#endif\n}\n\n#endif /* ifndef U3_JETS_A_DIVIDE_H */\n"

def divideFile : Bytes := source% "a/divide.h"
set_option maxRecDepth 16000 in
theorem exact_divide : divideCode.print = divideFile := by rfl

structure DivCode where
  quot : Bool
  abi : Wrappers

def divCode : DivCode := ⟨true, wrappers⟩

def DivCode.print (u : DivCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n" ++
    ascii% "#include \"jets/a/divide.h\"\n\nu3_noun\nu3qa_div(u3_atom a,\n         u3_atom b)\n{\n" ++
    ascii% "  if ( 0 == b ) {\n    return u3m_error(\"divide-by-zero\");\n  }\n  else {\n    u3_atom q;\n\n" ++
    ascii% "    _cqa_divide(a, b, " ++
    (if u.quot then ascii% "&q, 0" else ascii% "0, &r") ++
    ascii% ");\n    return q;\n  }\n}\n\nu3_noun\nu3wa_div(u3_noun cor)\n{\n  u3_noun a, b;\n\n" ++
    ascii% "  a = u3h(u3h(u3t(cor)));\n  b = u3t(u3h(u3t(cor)));\n\n  if ( (c3n == u3ud(a)) ||\n" ++
    ascii% "       (c3n == u3ud(b)) )\n  {\n    return u3m_bail(c3__fail);\n  }\n  else {\n    return " ++
    ascii% "u3qa_div" ++ pairText u.abi.swap ++
    ascii% "\n  }\n}\n\nu3_noun\nu3ka_div(u3_noun a,\n         u3_noun b)\n{\n  u3_noun c = u3qa_div(a, b);\n  " ++
    (if u.abi.loseA then ascii% "u3z(a);" else []) ++
    ascii% " " ++
    (if u.abi.loseB then ascii% "u3z(b);" else []) ++
    ascii% "\n  return c;\n}\n"

def divFile : Bytes := source% "a/div.c"
set_option maxRecDepth 16000 in
theorem exact_div : divCode.print = divFile := by rfl

structure ModCode where
  quot : Bool
  abi : Wrappers

def modCode : ModCode := ⟨false, wrappers⟩

def ModCode.print (u : ModCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n" ++
    ascii% "#include \"jets/a/divide.h\"\n\nu3_noun\nu3qa_mod(u3_atom a,\n         u3_atom b)\n{\n" ++
    ascii% "  if ( 0 == b ) {\n    return u3m_error(\"divide-by-zero\");\n  }\n  else {\n    u3_atom r;\n\n" ++
    ascii% "    _cqa_divide(a, b, " ++
    (if u.quot then ascii% "&q, 0" else ascii% "0, &r") ++
    ascii% ");\n    return r;\n  }\n}\n\nu3_noun\nu3wa_mod(u3_noun cor)\n{\n  u3_noun a, b;\n\n" ++
    ascii% "  a = u3h(u3h(u3t(cor)));\n  b = u3t(u3h(u3t(cor)));\n\n  if ( (c3n == u3ud(a)) ||\n" ++
    ascii% "       (c3n == u3ud(b)) )\n  {\n    return u3m_bail(c3__fail);\n  }\n  else {\n    return " ++
    ascii% "u3qa_mod" ++ pairText u.abi.swap ++
    ascii% "\n  }\n}\n\nu3_noun\nu3ka_mod(u3_noun a,\n         u3_noun b)\n{\n  u3_noun c = u3qa_mod(a, b);\n  " ++
    (if u.abi.loseA then ascii% "u3z(a);" else []) ++
    ascii% " " ++
    (if u.abi.loseB then ascii% "u3z(b);" else []) ++
    ascii% "\n  return c;\n}\n"

def modFile : Bytes := source% "a/mod.c"
set_option maxRecDepth 16000 in
theorem exact_mod : modCode.print = modFile := by rfl

end Jets.Fragment.Arith
