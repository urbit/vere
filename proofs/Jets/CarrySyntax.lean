import Jets.ArithInterface

namespace Jets.Fragment.Arith
open C Lists

structure AddCode where
  right : Bool
  left : Bool
  copy : Bool
  extra : Bool
  abi : Wrappers

def addCode : AddCode := ⟨true, true, true, true, wrappers⟩

def AddCode.print (u : AddCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n" ++
    ascii% "#if defined(__x86_64__)\n#include <immintrin.h>\n#endif\n\n#ifdef __IMMINTRIN_H\n  #ifdef VERE64\n" ++
    ascii% "    #define _addcarry_w _addcarry_u64\n" ++
    ascii% "    #define _addcarry_w_ptr(p) ((unsigned long long*)(p))\n  #else\n" ++
    ascii% "    #define _addcarry_w _addcarry_u32\n    #define _addcarry_w_ptr(p) ((unsigned int*)(p))\n" ++
    ascii% "  #endif\n#else\n  #ifdef VERE64\n    static inline c3_b\n" ++
    ascii% "    _addcarry_w(c3_b car_b, c3_w a_w, c3_w b_w, c3_w* restrict c_w)\n    {\n" ++
    ascii% "      c3_q sum = (c3_q)car_b + (c3_q)a_w + (c3_q)b_w;\n      *c_w = (c3_w)sum;\n" ++
    ascii% "      return (c3_b)(sum >> 64);\n    }\n  #else\n    static inline c3_b\n" ++
    ascii% "    _addcarry_w(c3_b car_b, c3_w a_w, c3_w b_w, c3_w* restrict c_w)\n    {\n" ++
    ascii% "      c3_d sum_d = (c3_d)car_b + (c3_d)a_w + (c3_d)b_w;\n      *c_w = (c3_w)sum_d;\n" ++
    ascii% "      return (c3_b)(sum_d >> 32);\n    }\n  #endif\n  #define _addcarry_w_ptr(p)  (p)\n#endif\n\n" ++
    ascii% "static void\n_add_words(c3_w* a_buf_w,\n           c3_w  a_len_w,\n           c3_w* b_buf_w,\n" ++
    ascii% "           c3_w  b_len_w,\n           c3_w* restrict c_buf_w)\n{\n" ++
    ascii% "  c3_w min_w = c3_min(a_len_w, b_len_w);\n  c3_w max_w = c3_max(a_len_w, b_len_w);\n" ++
    ascii% "  c3_b car_b = 0;\n\n  for (c3_w i_w = 0; i_w < min_w; i_w++) {\n" ++
    ascii% "    car_b = _addcarry_w(car_b,\n                        a_buf_w[i_w],\n" ++
    ascii% "                        b_buf_w[i_w],\n" ++
    ascii% "                        _addcarry_w_ptr(&c_buf_w[i_w]));\n  }\n\n" ++
    ascii% "  c3_w* rest_w = ( a_len_w < b_len_w ) ? b_buf_w : a_buf_w;\n\n  c3_w i_w = min_w;\n" ++
    ascii% "  for (; i_w < max_w && car_b; i_w++) {\n" ++
    ascii% "    car_b = _addcarry_w(car_b, rest_w[i_w], 0, _addcarry_w_ptr(&c_buf_w[i_w]));\n  }\n\n" ++
    ascii% "  if ( car_b ) {\n    c_buf_w[max_w] = 1;\n  }\n  else {\n    " ++
    (if u.copy then ascii% "memcpy(&c_buf_w[i_w], &rest_w[i_w], (max_w - i_w) * sizeof(c3_w));" else []) ++
    ascii% "\n  }\n}\n\nu3_noun\nu3qa_add(u3_atom a,\n         u3_atom b)\n{\n" ++
    ascii% "  if ( _(u3a_is_cat(a)) && _(u3a_is_cat(b)) ) {\n    c3_w c = a + b;\n\n" ++
    ascii% "    return u3i_word(c);\n  }\n  else if ( 0 == a ) {\n    return " ++
    (gainText u.right (ascii% "b")) ++
    ascii% ";\n  }\n  else if ( 0 == b ) {\n    return " ++
    (gainText u.left (ascii% "a")) ++
    ascii% ";\n  }\n  else {\n    u3i_slab sab_u;\n    c3_w *a_buf_w, *b_buf_w, *c_buf_w;\n" ++
    ascii% "    c3_w  a_len_w, b_len_w;\n\n    a_buf_w = u3r_word_buffer(&a, &a_len_w);\n" ++
    ascii% "    b_buf_w = u3r_word_buffer(&b, &b_len_w);\n" ++
    ascii% "    //  u3i_slab_init(&sab_u, 5, c3_max(a_len_w, b_len_w) + 1);\n" ++
    ascii% "    //  we have to do more measuring to avoid growing atom buffers on each\n" ++
    ascii% "    //  addition as u3a_wtrim noops as of 3e8473d\n    //\n    c3_w a_met0_w = u3r_met(0, a),\n" ++
    ascii% "         b_met0_w = u3r_met(0, b);\n    u3i_slab_init(&sab_u, 0, " ++
    ascii% "c3_max(a_met0_w, b_met0_w)" ++ (if u.extra then ascii% " + 1" else []) ++
    ascii% ");\n    \n    c_buf_w = sab_u.buf_w;\n\n" ++
    ascii% "    _add_words(a_buf_w, a_len_w, b_buf_w, b_len_w, c_buf_w);\n" ++
    ascii% "    return u3i_slab_mint(&sab_u);\n  }\n}\n\nu3_noun\nu3wa_add(u3_noun cor)\n{\n  u3_noun a, b;\n\n" ++
    ascii% "  a = u3h(u3h(u3t(cor)));\n  b = u3t(u3h(u3t(cor)));\n\n  if ( (c3n == u3ud(a)) ||\n" ++
    ascii% "       (c3n == u3ud(b)) )\n  {\n    return u3m_bail(c3__fail);\n  }\n  else {\n    return " ++
    ascii% "u3qa_add" ++ pairText u.abi.swap ++
    ascii% "\n  }\n}\n\nu3_noun\nu3ka_add(u3_noun a,\n         u3_noun b)\n{\n  u3_noun c = u3qa_add(a, b);\n\n  " ++
    (if u.abi.loseA then ascii% "u3z(a);" else []) ++
    ascii% " " ++
    (if u.abi.loseB then ascii% "u3z(b);" else []) ++
    ascii% "\n  return c;\n}\n"

def addFile : Bytes := source% "a/add.c"
set_option maxRecDepth 16000 in
theorem exact_add : addCode.print = addFile := by rfl

structure SubCode where
  left : Bool
  copy : Bool
  reverse : Bool
  abi : Wrappers

def subCode : SubCode := ⟨true, true, false, wrappers⟩

def SubCode.print (u : SubCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n" ++
    ascii% "#if defined(__x86_64__)\n#include <immintrin.h>\n#endif\n\n#ifdef __IMMINTRIN_H\n  #ifdef VERE64\n" ++
    ascii% "    #define _subborrow_w        _subborrow_u64\n" ++
    ascii% "    #define _subborrow_w_ptr(p) ((unsigned long long*)(p))\n  #else\n" ++
    ascii% "    #define _subborrow_w        _subborrow_u32\n" ++
    ascii% "    #define _subborrow_w_ptr(p) ((unsigned int*)(p))\n  #endif\n#else\n  #ifdef VERE64\n" ++
    ascii% "    static inline c3_b\n    _subborrow_w(c3_b bor_b, c3_w a_w, c3_w b_w, c3_w* restrict c_w)\n" ++
    ascii% "    {\n      c3_q dif_q = (c3_q)a_w - (c3_q)b_w - (c3_q)bor_b;\n      *c_w = (c3_w)dif_q;\n" ++
    ascii% "      return (c3_b)(dif_q >> 127);\n    }\n  #else\n    static inline c3_b\n" ++
    ascii% "    _subborrow_w(c3_b bor_b, c3_w a_w, c3_w b_w, c3_w* restrict c_w)\n    {\n" ++
    ascii% "      c3_d dif_d = (c3_d)a_w - (c3_d)b_w - (c3_d)bor_b;\n      *c_w = (c3_w)dif_d;\n" ++
    ascii% "      return (c3_b)(dif_d >> 63);\n    }\n  #endif\n  #define _subborrow_w_ptr(p)  (p)\n#endif\n\n" ++
    ascii% "static void\n_sub_words(c3_w* a_buf_w,\n           c3_w  a_len_w,\n           c3_w* b_buf_w,\n" ++
    ascii% "           c3_w  b_len_w,\n           c3_w* restrict c_buf_w)\n{\n  c3_b bor_b = 0;\n\n" ++
    ascii% "  for (c3_w i_w = 0; i_w < b_len_w; i_w++) {\n" ++
    ascii% "    bor_b = _subborrow_w(bor_b, a_buf_w[i_w], b_buf_w[i_w],\n" ++
    ascii% "                         _subborrow_w_ptr(&c_buf_w[i_w]));\n  }\n\n  c3_w i_w = b_len_w;\n" ++
    ascii% "  for (; i_w < a_len_w && bor_b; i_w++) {\n    bor_b = _subborrow_w(bor_b, a_buf_w[i_w], 0,\n" ++
    ascii% "                         _subborrow_w_ptr(&c_buf_w[i_w]));\n  }\n\n  u3_assert( 0 == bor_b );\n" ++
    ascii% "  " ++
    (if u.copy then ascii% "memcpy(&c_buf_w[i_w], &a_buf_w[i_w], (a_len_w - i_w) * sizeof(c3_w));" else []) ++
    ascii% "\n}\n\nu3_noun\nu3qa_sub(u3_atom a,\n         u3_atom b)\n{\n" ++
    ascii% "  if ( _(u3a_is_cat(a)) && _(u3a_is_cat(b)) ) {\n    if ( a < b ) {\n" ++
    ascii% "      return u3m_error(\"subtract-underflow\");\n    }\n    else {\n      return (a - b);\n    }\n" ++
    ascii% "  }\n  else if ( 0 == b ) {\n    return " ++
    (gainText u.left (ascii% "a")) ++
    ascii% ";\n  }\n  else {\n    c3_ys cmp_ys = " ++
    (if u.reverse then ascii% "u3r_comp(b, a)" else ascii% "u3r_comp(a, b)") ++
    ascii% ";\n    if ( 0 == cmp_ys ) {\n      return 0;\n    }\n    if ( -1 == cmp_ys ) {\n" ++
    ascii% "      return u3m_error(\"subtract-underflow\");\n    }\n    u3i_slab sab_u;\n" ++
    ascii% "    c3_w *a_buf_w, *b_buf_w, *c_buf_w;\n    c3_w  a_len_w, b_len_w;\n    \n" ++
    ascii% "    a_buf_w = u3r_word_buffer(&a, &a_len_w);\n    b_buf_w = u3r_word_buffer(&b, &b_len_w);\n" ++
    ascii% "    u3i_slab_init(&sab_u, u3a_word_bits_log, a_len_w);\n    c_buf_w = sab_u.buf_w;\n\n" ++
    ascii% "    _sub_words(a_buf_w, a_len_w, b_buf_w, b_len_w, c_buf_w);\n" ++
    ascii% "    return u3i_slab_mint(&sab_u);\n  }\n}\n\nu3_noun\nu3wa_sub(u3_noun cor)\n{\n  u3_noun a, b;\n\n" ++
    ascii% "  a = u3h(u3h(u3t(cor)));\n  b = u3t(u3h(u3t(cor)));\n\n  if ( (c3n == u3ud(b)) ||\n" ++
    ascii% "       (c3n == u3ud(a)) )\n  {\n    return u3m_bail(c3__fail);\n  }\n  else {\n    return " ++
    ascii% "u3qa_sub" ++ pairText u.abi.swap ++
    ascii% "\n  }\n}\n\nu3_noun\nu3ka_sub(u3_noun a,\n         u3_noun b)\n{\n  u3_noun c = u3qa_sub(a, b);\n\n  " ++
    (if u.abi.loseA then ascii% "u3z(a);" else []) ++
    ascii% " " ++
    (if u.abi.loseB then ascii% "u3z(b);" else []) ++
    ascii% "\n  return c;\n}\n"

def subFile : Bytes := source% "a/sub.c"
set_option maxRecDepth 16000 in
theorem exact_sub : subCode.print = subFile := by rfl

structure DecCode where
  inc : Bool
  one : Bool
  release : Bool

def decCode : DecCode := ⟨true, true, true⟩

def DecCode.print (u : DecCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n" ++
    ascii% "u3_noun\nu3qa_inc(u3_atom a)\n{\n  return u3i_vint(" ++
    (gainText u.inc (ascii% "a")) ++
    ascii% ");\n}\n\nu3_noun\nu3qa_dec(u3_atom a)\n{\n  if ( 0 == a ) {\n" ++
    ascii% "    return u3m_error(\"decrement-underflow\");\n  }\n  else {\n    return " ++
    (if u.one then ascii% "u3qa_sub(a, 1)" else ascii% "u3qa_sub(a, 0)") ++
    ascii% ";\n  }\n}\n\nu3_noun\nu3wa_dec(u3_noun cor)\n{\n  u3_noun a;\n\n" ++
    ascii% "  if ( (u3_none == (a = u3r_at(u3x_sam, cor))) ||\n       (c3n == u3ud(a)) )\n  {\n" ++
    ascii% "    return u3m_bail(c3__fail);\n  }\n  else {\n    return u3qa_dec(a);\n  }\n}\n\nu3_noun\n" ++
    ascii% "u3ka_dec(u3_atom a)\n{\n  u3_noun b = u3qa_dec(a);\n  " ++
    (if u.release then ascii% "u3z(a);" else []) ++
    ascii% "\n  return b;\n}\n"

def decFile : Bytes := source% "a/dec.c"
set_option maxRecDepth 16000 in
theorem exact_dec : decCode.print = decFile := by rfl

end Jets.Fragment.Arith
