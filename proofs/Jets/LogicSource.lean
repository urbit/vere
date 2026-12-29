import Jets.Comparisons
import Jets.ScalarSource
import Jets.Logic

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

def operator : LogicOp → Bytes
  | .both => ascii% "&"
  | .either => ascii% "|"
  | .different => ascii% "^"

def opcode : LogicOp → Bytes
  | .both => ascii% "_cqc_bit_and"
  | .either => ascii% "_cqc_bit_ior"
  | .different => ascii% "_cqc_bit_xor"

structure BitwiseHeaderCode where
  directBoth : LogicOp
  loopBoth : LogicOp
  directEither : LogicOp
  loopEither : LogicOp
  directDifferent : LogicOp
  loopDifferent : LogicOp
  swap : Bool
  short : Bool
  copy : Bool

def bitwiseHeaderCode : BitwiseHeaderCode := ⟨.both, .both, .either, .either, .different, .different, true, true, true⟩

def BitwiseHeaderCode.print (u : BitwiseHeaderCode) : Bytes :=
    ascii% "/// @file\n///\n/// +dis, +con and +mix's shared word loop.\n\n#ifndef U3_JETS_C_BITWISE_H\n" ++
    ascii% "#define U3_JETS_C_BITWISE_H\n\n#include \"noun.h\"\n\ntypedef enum {\n  _cqc_bit_and,  //  +dis\n" ++
    ascii% "  _cqc_bit_ior,  //  +con\n  _cqc_bit_xor   //  +mix\n} _cqc_bit_op;\n\n" ++
    ascii% "/* _cqc_bitwise(): [a] and [b] word by word, borrowed; the product is new.\n**\n" ++
    ascii% "**   Each operand's words are read in place, and each word of the product\n" ++
    ascii% "**   written once, into a bare slab. Two direct atoms make a direct one.\n*/\n" ++
    ascii% "static inline u3_atom\n_cqc_bitwise(u3_atom a, u3_atom b, _cqc_bit_op op_e)\n{\n" ++
    ascii% "  const c3_w* a_buf_w;\n  const c3_w* b_buf_w;\n  c3_w        a_len_w, b_len_w;\n" ++
    ascii% "  u3i_slab    sab_u;\n\n  if ( _(u3a_is_cat(a)) && _(u3a_is_cat(b)) ) {\n    switch ( op_e ) {\n" ++
    ascii% "      case _cqc_bit_and: return " ++
    (ascii% "a " ++ operator u.directBoth ++ ascii% " b") ++
    ascii% ";\n      case _cqc_bit_ior: return " ++
    (ascii% "a " ++ operator u.directEither ++ ascii% " b") ++
    ascii% ";\n      default:           return " ++
    (ascii% "a " ++ operator u.directDifferent ++ ascii% " b") ++
    ascii% ";\n    }\n  }\n\n  //  a direct atom is one word, 0 included\n  //\n" ++
    ascii% "  a_buf_w = u3r_word_buffer(&a, &a_len_w);\n  b_buf_w = u3r_word_buffer(&b, &b_len_w);\n\n" ++
    ascii% "  //  [a] the longer\n  //\n  if ( " ++
    (if u.swap then ascii% "a_len_w < b_len_w" else ascii% "a_len_w > b_len_w") ++
    ascii% " ) {\n    const c3_w* t_buf_w = a_buf_w;\n    c3_w        t_len_w = a_len_w;\n" ++
    ascii% "    a_buf_w = b_buf_w;  a_len_w = b_len_w;\n    b_buf_w = t_buf_w;  b_len_w = t_len_w;\n  }\n\n" ++
    ascii% "  if ( _cqc_bit_and == op_e ) {\n    u3i_slab_bare(&sab_u, " ++
    (if u.short then ascii% "u3a_word_bits_log, b_len_w" else ascii% "u3a_word_bits_log, a_len_w") ++
    ascii% ");\n\n    for ( c3_w i_w = 0; i_w < b_len_w; i_w++ ) {\n      sab_u.buf_w[i_w] = " ++
    (ascii% "a_buf_w[i_w] " ++ operator u.loopBoth ++ ascii% " b_buf_w[i_w]") ++
    ascii% ";\n    }\n  }\n  else {\n    u3i_slab_bare(&sab_u, u3a_word_bits_log, a_len_w);\n\n" ++
    ascii% "    if ( _cqc_bit_ior == op_e ) {\n      for ( c3_w i_w = 0; i_w < b_len_w; i_w++ ) {\n" ++
    ascii% "        sab_u.buf_w[i_w] = " ++
    (ascii% "a_buf_w[i_w] " ++ operator u.loopEither ++ ascii% " b_buf_w[i_w]") ++
    ascii% ";\n      }\n    }\n    else {\n      for ( c3_w i_w = 0; i_w < b_len_w; i_w++ ) {\n" ++
    ascii% "        sab_u.buf_w[i_w] = " ++
    (ascii% "a_buf_w[i_w] " ++ operator u.loopDifferent ++ ascii% " b_buf_w[i_w]") ++
    ascii% ";\n      }\n    }\n\n    memcpy(sab_u.buf_w + b_len_w,\n           a_buf_w + b_len_w,\n" ++
    ascii% "           (size_t)" ++
    (if u.copy then ascii% "(a_len_w - b_len_w)" else ascii% "0") ++
    ascii% " * sizeof(c3_w));\n  }\n\n  return u3i_slab_mint(&sab_u);\n}\n\n" ++
    ascii% "#endif /* ifndef U3_JETS_C_BITWISE_H */\n"

def bitwiseHeaderFile : Bytes := source% "c/bitwise.h"
set_option maxRecDepth 16000 in
theorem exact_bitwiseHeader : bitwiseHeaderCode.print = bitwiseHeaderFile := by rfl

def BitwiseHeaderCode.select (u : BitwiseHeaderCode) (direct : Bool) : LogicOp → LogicOp
  | .both => if direct then u.directBoth else u.loopBoth
  | .either => if direct then u.directEither else u.loopEither
  | .different => if direct then u.directDifferent else u.loopDifferent

/-- wordLoop consumes one word of each view at each iteration. Its base
    case checks the exact length of the suffix copied to the fresh slab. -/
def BitwiseHeaderCode.words (u : BitwiseHeaderCode) (op : LogicOp) (lg a b : Nat) :=
  let run := fun na nb x y =>
    let cap := if op = .both ∧ u.short then nb else na
    if op ≠ .both ∧ !u.copy ∧ na ≠ nb then none
    else wordLoop (u.select false op) (2^lg) na nb cap x y
  let na := wordCount lg a
  let nb := wordCount lg b
  if (if u.swap then na < nb else na > nb) then run nb na b a else run na nb a b

theorem words_eq (op : LogicOp) (lg a b : Nat) :
    bitwiseHeaderCode.words op lg a b = bitSlab op lg a b := by
  cases op <;> simp [BitwiseHeaderCode.words,bitSlab,bitwiseHeaderCode,BitwiseHeaderCode.select,room]

def bits (u : BitwiseHeaderCode) (op : LogicOp) (lg : Nat) (x y : Ref) : Op H Ref := do
  if op = .both ∧ (x.val = 0 ∨ y.val = 0) then return nul
  let .atom a i ← R.read x | failure
  let .atom b j ← R.read y | failure
  if i = 0 ∧ j = 0 then return .atom ((u.select true op).apply a b) 0
  finalize mint (u.words op lg a b)

theorem bits_eq (op : LogicOp) (lg : Nat) :
    bits R mint bitwiseHeaderCode op lg = bitwise R mint op lg := by
  have same : bitwiseHeaderCode.select true op = op := by cases op <;> rfl
  funext x y
  simp only [bits,bitwise,words_eq,same]
  rfl

def dropPair (a b : Bool) (op : Op H Ref) (x y : Ref) : Op H Ref := do
  let r ← op
  if a then R.u3z x
  if b then R.u3z y
  pure r

variable {R mint} {s : H} {rs : List Ref} {ctx e : Noun} {a b : Nat} {cor : Ref}

structure DisCode where
  op : LogicOp

def disCode : DisCode := ⟨.both⟩

def DisCode.print (u : DisCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n" ++
    ascii% "#include \"jets/c/bitwise.h\"\n\n\n  u3_noun\n  u3qc_dis(u3_atom a,\n           u3_atom b)\n  {\n" ++
    ascii% "    return _cqc_bitwise(a, b, " ++
    (opcode u.op) ++
    ascii% ");\n  }\n\n  u3_noun\n  u3wc_dis(u3_noun cor)\n  {\n    u3_noun a, b;\n\n" ++
    ascii% "    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n\n" ++
    ascii% "    //  the formula's first test: either atom 0\n    //\n    if ( (0 == a) || (0 == b) ) {\n" ++
    ascii% "      return 0;\n    }\n\n    if ( (c3n == u3ud(a)) ||\n         (c3n == u3ud(b)) )\n    {\n" ++
    ascii% "      return u3m_bail(c3__exit);\n    } else {\n      return u3qc_dis(a, b);\n    }\n  }\n\n"

def disFile : Bytes := source% "c/dis.c"
set_option maxRecDepth 16000 in
theorem exact_dis : disCode.print = disFile := by rfl

theorem dis_correct (M : AtomLaws R mint) (h : Nock.PackCtx e ctx)
    (own : Own R s rs) (live : Live rs cor) (lg : Nat)
    (core : cor.val = Battery.dis ◃ (.atom a ◃ .atom b) ◃ e ◃ ctx) :
    disCode.print = disFile ∧ bitwiseHeaderCode.print = bitwiseHeaderFile ∧
    Equivalent R s (two R (bits R mint bitwiseHeaderCode disCode.op lg) cor) rs cor.val Battery.dis := by
  rw [bits_eq]
  exact ⟨exact_dis,exact_bitwiseHeader,Entry.replace (Entry.logic M h own live .both lg core)
    (two_ok R M.toLaws own live core _)⟩

structure ConCode where
  op : LogicOp
  loseA : Bool
  loseB : Bool

def conCode : ConCode := ⟨.either, true, true⟩

def ConCode.print (u : ConCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n" ++
    ascii% "#include \"jets/c/bitwise.h\"\n\n\n  u3_noun\n  u3qc_con(u3_atom a,\n           u3_atom b)\n  {\n" ++
    ascii% "    return _cqc_bitwise(a, b, " ++
    (opcode u.op) ++
    ascii% ");\n  }\n\n  u3_noun\n  u3wc_con(u3_noun cor)\n  {\n    u3_noun a, b;\n\n" ++
    ascii% "    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n\n    if ( (c3n == u3ud(a)) ||\n" ++
    ascii% "         (c3n == u3ud(b)) )\n    {\n      return u3m_bail(c3__exit);\n    } else {\n" ++
    ascii% "      return u3qc_con(a, b);\n    }\n  }\n\nu3_noun\nu3kc_con(u3_noun a,\n         u3_noun b)\n{\n" ++
    ascii% "  u3_noun c = u3qc_con(a, b);\n  " ++
    (if u.loseA then ascii% "u3z(a);" else []) ++
    ascii% " " ++
    (if u.loseB then ascii% "u3z(b);" else []) ++
    ascii% "\n  return c;\n}\n"

def conFile : Bytes := source% "c/c0n.c"
set_option maxRecDepth 16000 in
theorem exact_con : conCode.print = conFile := by rfl

theorem con_correct (M : AtomLaws R mint) (h : Nock.PackCtx e ctx)
    (own : Own R s rs) (live : Live rs cor) (lg : Nat)
    (core : cor.val = Battery.con ◃ (.atom a ◃ .atom b) ◃ e ◃ ctx) :
    conCode.print = conFile ∧ bitwiseHeaderCode.print = bitwiseHeaderFile ∧
    Equivalent R s (two R (bits R mint bitwiseHeaderCode conCode.op lg) cor) rs cor.val Battery.con := by
  rw [bits_eq]
  exact ⟨exact_con,exact_bitwiseHeader,Entry.replace (Entry.logic M h own live .either lg core)
    (two_ok R M.toLaws own live core _)⟩

theorem con_consume_correct (M : AtomLaws R mint) (h : Nock.PackCtx e ctx)
    (lg i j : Nat) (own : Own R s (.atom a i :: .atom b j :: rs)) :
    Equivalent R s (dropPair R conCode.loseA conCode.loseB
      (bits R mint bitwiseHeaderCode conCode.op lg (.atom a i) (.atom b j)) (.atom a i) (.atom b j))
      rs (Battery.con ◃ (.atom a ◃ .atom b) ◃ e ◃ ctx) Battery.con := by
  rw [bits_eq]
  exact Equivalent.consumePair M.toLaws (a := .atom a i) (b := .atom b j)
    (agree (bitwise_run M own (.root (.head _)) (.root (.tail _ (.head _))) rfl rfl .either lg)
      (Nock.logic h .either a b))

structure MixCode where
  op : LogicOp
  loseA : Bool
  loseB : Bool

def mixCode : MixCode := ⟨.different, true, true⟩

def MixCode.print (u : MixCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n" ++
    ascii% "#include \"jets/c/bitwise.h\"\n\n\n  u3_noun\n  u3qc_mix(u3_atom a,\n           u3_atom b)\n  {\n" ++
    ascii% "    return _cqc_bitwise(a, b, " ++
    (opcode u.op) ++
    ascii% ");\n  }\n\n  u3_noun\n  u3wc_mix(u3_noun cor)\n  {\n    u3_noun a, b;\n\n" ++
    ascii% "    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n\n    if ( (c3n == u3ud(a)) ||\n" ++
    ascii% "         (c3n == u3ud(b)) )\n    {\n      return u3m_bail(c3__exit);\n    } else {\n" ++
    ascii% "      return u3qc_mix(a, b);\n    }\n  }\n  u3_noun\n  u3kc_mix(u3_atom a,\n" ++
    ascii% "           u3_atom b)\n  {\n    u3_noun res = u3qc_mix(a, b);\n    " ++
    (if u.loseA then ascii% "u3z(a);" else []) ++
    ascii% " " ++
    (if u.loseB then ascii% "u3z(b);" else []) ++
    ascii% "\n    return res;\n  }\n"

def mixFile : Bytes := source% "c/mix.c"
set_option maxRecDepth 16000 in
theorem exact_mix : mixCode.print = mixFile := by rfl

theorem mix_correct (M : AtomLaws R mint) (h : Nock.PackCtx e ctx)
    (own : Own R s rs) (live : Live rs cor) (lg : Nat)
    (core : cor.val = Battery.mix ◃ (.atom a ◃ .atom b) ◃ e ◃ ctx) :
    mixCode.print = mixFile ∧ bitwiseHeaderCode.print = bitwiseHeaderFile ∧
    Equivalent R s (two R (bits R mint bitwiseHeaderCode mixCode.op lg) cor) rs cor.val Battery.mix := by
  rw [bits_eq]
  exact ⟨exact_mix,exact_bitwiseHeader,Entry.replace (Entry.logic M h own live .different lg core)
    (two_ok R M.toLaws own live core _)⟩

theorem mix_consume_correct (M : AtomLaws R mint) (h : Nock.PackCtx e ctx)
    (lg i j : Nat) (own : Own R s (.atom a i :: .atom b j :: rs)) :
    Equivalent R s (dropPair R mixCode.loseA mixCode.loseB
      (bits R mint bitwiseHeaderCode mixCode.op lg (.atom a i) (.atom b j)) (.atom a i) (.atom b j))
      rs (Battery.mix ◃ (.atom a ◃ .atom b) ◃ e ◃ ctx) Battery.mix := by
  rw [bits_eq]
  exact Equivalent.consumePair M.toLaws (a := .atom a i) (b := .atom b j)
    (agree (bitwise_run M own (.root (.head _)) (.root (.tail _ (.head _))) rfl rfl .different lg)
      (Nock.logic h .different a b))

end Jets.Fragment.LayerC
