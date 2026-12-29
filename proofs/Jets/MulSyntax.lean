import Jets.ScratchSyntax

namespace Jets.Fragment.Arith
open C Lists

structure MulCode where
  last : Bool
  high32 : Bool
  high64 : Bool
  release : Bool
  order32 : Bool
  order64 : Bool
  retry : Bool
  abi : Wrappers

def mulCode : MulCode := ⟨true, true, true, true, true, true, true, wrappers⟩

def MulCode.print (u : MulCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n" ++
    ascii% "#include \"limbs.h\"\n\n#ifndef VERE64\n" ++
    ascii% "/* _mul_word(): [a] times the direct atom [d_w], neither 0, a word at a\n" ++
    ascii% "**              time into a bare slab: no copies, one allocation.\n*/\nstatic u3_atom\n" ++
    ascii% "_mul_word(u3_atom a, c3_w d_w)\n{\n  u3a_atom*   a_u   = u3a_to_ptr(a);\n" ++
    ascii% "  const c3_w* a_buf_w = a_u->buf_w;\n  c3_w        a_len_w = a_u->len_w;\n" ++
    ascii% "  c3_d        car_d = 0;\n  u3i_slab    sab_u;\n\n" ++
    ascii% "  u3i_slab_bare(&sab_u, u3a_word_bits_log, (c3_d)a_len_w + 1);\n\n" ++
    ascii% "  for ( c3_w i_w = 0; i_w < a_len_w; i_w++ ) {\n" ++
    ascii% "    c3_d pro_d = ((c3_d)a_buf_w[i_w] * d_w) + car_d;\n\n    sab_u.buf_w[i_w] = (c3_w)pro_d;\n" ++
    ascii% "    car_d = pro_d >> u3a_word_bits;\n  }\n\n  " ++
    (if u.last then ascii% "sab_u.buf_w[a_len_w] = (c3_w)car_d;" else []) ++
    ascii% "\n\n  return u3i_slab_mint(&sab_u);\n}\n\n" ++
    ascii% "/* _mul_limbs(): [a] times [b], both indirect, through mpn on copies of\n" ++
    ascii% "**               their words as limbs.\n*/\nstatic u3_atom\n_mul_limbs(u3_atom a, u3_atom b)\n{\n" ++
    ascii% "  u3a_atom*   a_u = u3a_to_ptr(a);\n  u3a_atom*   b_u = u3a_to_ptr(b);\n" ++
    ascii% "  const c3_w* a_buf_w = a_u->buf_w;\n  const c3_w* b_buf_w = b_u->buf_w;\n" ++
    ascii% "  c3_w        a_len_w = a_u->len_w;\n  c3_w        b_len_w = b_u->len_w;\n\n" ++
    ascii% "  //  mpn_mul() takes the longer operand first\n  //\n  if ( " ++
    (if u.order32 then ascii% "a_len_w < b_len_w" else ascii% "0") ++
    ascii% " ) {\n    const c3_w* t_buf_w = a_buf_w;\n    c3_w        t_len_w = a_len_w;\n" ++
    ascii% "    a_buf_w = b_buf_w;  a_len_w = b_len_w;\n    b_buf_w = t_buf_w;  b_len_w = t_len_w;\n  }\n\n" ++
    ascii% "  //  limbs for [a], [b] and the product, in one buffer\n  //\n" ++
    ascii% "  mp_size_t  a_lim_i = _cqa_limbs_size(a_len_w);\n" ++
    ascii% "  mp_size_t  b_lim_i = _cqa_limbs_size(b_len_w);\n  _cqa_limbs scr_u;\n" ++
    ascii% "  mp_limb_t* a_lim_l = _cqa_limbs_get(&scr_u, 2 * ((c3_d)a_lim_i + b_lim_i));\n" ++
    ascii% "  mp_limb_t* b_lim_l = a_lim_l + a_lim_i;\n  mp_limb_t* p_lim_l = b_lim_l + b_lim_i;\n\n" ++
    ascii% "  _cqa_limbs_load(a_lim_l, a_buf_w, a_len_w);\n  _cqa_limbs_load(b_lim_l, b_buf_w, b_len_w);\n" ++
    ascii% "\n  if ( 1 == b_lim_i ) {\n    " ++
    (if u.high32 then ascii% "p_lim_l[a_lim_i] = " else []) ++
    ascii% "mpn_mul_1(p_lim_l, a_lim_l, a_lim_i, b_lim_l[0]);\n  }\n  else {\n" ++
    ascii% "    mpn_mul(p_lim_l, a_lim_l, a_lim_i, b_lim_l, b_lim_i);\n  }\n\n" ++
    ascii% "  //  the product fits in [a_len_w + b_len_w] words: any above are zero\n  //\n" ++
    ascii% "  u3_atom pro = _cqa_limbs_mint(p_lim_l, (c3_d)a_len_w + b_len_w);\n\n  " ++
    (if u.release then ascii% "_cqa_limbs_put(&scr_u);" else []) ++
    ascii% "\n  return pro;\n}\n#endif\n\n#ifdef VERE64\n_Static_assert(sizeof(mp_limb_t) == sizeof(c3_w),\n" ++
    ascii% "               \"an atom's words are GMP limbs\");\n\n" ++
    ascii% "/* _mul_mpn(): [a] times [b], neither 0, through mpn into a bare slab:\n" ++
    ascii% "**             the atoms' words are read in place as limbs.\n*/\nstatic u3_atom\n" ++
    ascii% "_mul_mpn(u3_atom a, u3_atom b)\n{\n  const c3_w* a_buf_w;\n  const c3_w* b_buf_w;\n" ++
    ascii% "  c3_w        a_len_w, b_len_w;\n  u3i_slab    sab_u;\n\n" ++
    ascii% "  a_buf_w = u3r_word_buffer(&a, &a_len_w);\n  b_buf_w = u3r_word_buffer(&b, &b_len_w);\n\n" ++
    ascii% "  //  mpn_mul() takes the longer operand first\n  //\n  if ( " ++
    (if u.order64 then ascii% "a_len_w < b_len_w" else ascii% "0") ++
    ascii% " ) {\n    const c3_w* t_buf_w = a_buf_w;\n    c3_w        t_len_w = a_len_w;\n" ++
    ascii% "    a_buf_w = b_buf_w;  a_len_w = b_len_w;\n    b_buf_w = t_buf_w;  b_len_w = t_len_w;\n  }\n\n" ++
    ascii% "  u3i_slab_bare(&sab_u, u3a_word_bits_log, (c3_d)a_len_w + b_len_w);\n\n" ++
    ascii% "  if ( 1 == b_len_w ) {\n    " ++
    (if u.high64 then ascii% "sab_u.buf_w[a_len_w] = " else []) ++
    ascii% "mpn_mul_1((mp_limb_t*)sab_u.buf_w,\n" ++
    ascii% "                                     (const mp_limb_t*)a_buf_w,\n" ++
    ascii% "                                     a_len_w,\n" ++
    ascii% "                                     b_buf_w[0]);\n  }\n  else {\n" ++
    ascii% "    mpn_mul((mp_limb_t*)sab_u.buf_w,\n            (const mp_limb_t*)a_buf_w, a_len_w,\n" ++
    ascii% "            (const mp_limb_t*)b_buf_w, b_len_w);\n  }\n\n  return u3i_slab_mint(&sab_u);\n}\n" ++
    ascii% "#endif\n\nu3_noun\nu3qa_mul(u3_atom a,\n         u3_atom b)\n{\n#ifndef VERE64\n" ++
    ascii% "  if ( _(u3a_is_cat(a)) && _(u3a_is_cat(b)) ) {\n#else\n" ++
    ascii% "  c3_g bit_g = c3_bits_chub(a) + c3_bits_chub(b);\n  if (bit_g <= 64) {\n#endif\n" ++
    ascii% "    c3_d c = ((c3_d) a) * ((c3_d) b);\n#ifdef VERE64\n    bit_g = bit_g - c3_bits_chub(c);\n" ++
    ascii% "    " ++
    (if u.retry then ascii% "if (1 < bit_g) goto gmp_mul;" else []) ++
    ascii% "\n#endif\n    return u3i_chub(c);\n  }\n  else if ( (0 == a) || (0 == b) ) {\n    return 0;\n  }\n" ++
    ascii% "  else {\n#ifdef VERE64\n    gmp_mul:\n    return _mul_mpn(a, b);\n#else\n" ++
    ascii% "    //  one operand direct: a word at a time\n    //\n    if ( _(u3a_is_cat(b)) ) {\n" ++
    ascii% "      return _mul_word(a, b);\n    }\n    else if ( _(u3a_is_cat(a)) ) {\n" ++
    ascii% "      return _mul_word(b, a);\n    }\n\n    return _mul_limbs(a, b);\n#endif\n  }\n}\n\nu3_noun\n" ++
    ascii% "u3wa_mul(u3_noun cor)\n{\n  u3_noun a, b;\n\n  a = u3h(u3h(u3t(cor)));\n" ++
    ascii% "  b = u3t(u3h(u3t(cor)));\n\n  if ( (c3n == u3ud(a)) ||\n       (c3n == u3ud(b)) )\n  {\n" ++
    ascii% "    return u3m_bail(c3__fail);\n  }\n  else {\n    return " ++
    ascii% "u3qa_mul" ++ pairText u.abi.swap ++
    ascii% "\n  }\n}\n\nu3_noun\nu3ka_mul(u3_noun a,\n         u3_noun b)\n{\n  u3_noun c = u3qa_mul(a, b);\n\n  " ++
    (if u.abi.loseA then ascii% "u3z(a);" else []) ++
    ascii% " " ++
    (if u.abi.loseB then ascii% "u3z(b);" else []) ++
    ascii% "\n  return c;\n}\n"

def mulFile : Bytes := source% "a/mul.c"
set_option maxRecDepth 16000 in
theorem exact_mul : mulCode.print = mulFile := by rfl

end Jets.Fragment.Arith
