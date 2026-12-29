import Jets.CapSource
import Jets.CountedSource

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

/-- Checked sample projections. Failed projections and type checks bail. -/
def one (worker : Ref → Op H Ref) (cor : Ref) : Op H Ref := do
  let x ← u3h R (← u3t R cor)
  if isAtom x then worker x else failure

def two (worker : Worker H) (cor : Ref) : Op H Ref := do
  let a ← u3h R (← u3h R (← u3t R cor))
  let b ← u3t R (← u3h R (← u3t R cor))
  worker a b

theorem one_ok {s : H} {rs : List Ref} {cor : Ref} {bat ctx : Noun} {n : Nat}
    (M : Laws R) (own : Own R s rs) (live : Live rs cor)
    (core : cor.val = bat ◃ .atom n ◃ ctx) (worker : Ref → Op H Ref) :
    (one R worker cor).run s = (unaryJet R worker cor).run s := by
  obtain ⟨_,_,_,_,_,rfl,val⟩ := Entry.unary core
  obtain ⟨_,rfl⟩ := Entry.atom val
  simp [one,unaryJet,sample,u3h,u3t,StateT.run_bind,isAtom,read_cell M own live,
    read_cell M own live.tail]

theorem two_ok {s : H} {rs : List Ref} {cor : Ref} {bat ctx x y : Noun}
    (M : Laws R) (own : Own R s rs) (live : Live rs cor)
    (core : cor.val = bat ◃ (x ◃ y) ◃ ctx) (worker : Worker H) :
    (two R worker cor).run s = (binaryJet R worker cor).run s := by
  obtain ⟨_,_,_,_,_,_,_,rfl,_,_⟩ := Entry.binary core
  simp [two,binaryJet,sample,u3h,u3t,StateT.run_bind,read_cell M own live,
    read_cell M own live.tail,read_cell M own live.tail.head]

def boxed (box : Bool) (a : Nat) (x : Ref) : Op H Ref := do
  let .atom n _ ← R.read x | failure
  let len := blocks a n
  if len < R.wordMod/2 then pure (.atom len 0)
  else if box then R.u3i_word len else pure (.atom len 0)

structure XebCode where
  box : Bool
  bit : Bool

def xebCode : XebCode := ⟨true, true⟩

def XebCode.print (u : XebCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n  u3_noun\n" ++
    ascii% "  u3qc_xeb(u3_atom a)\n  {\n    c3_w met_w = " ++
    (if u.bit then ascii% "u3r_met(0, a)" else ascii% "u3r_met(1, a)") ++
    ascii% ";\n\n    if ( !_(u3a_is_cat(met_w)) ) {\n      return " ++
    (if u.box then ascii% "u3i_word(met_w)" else ascii% "met_w") ++
    ascii% ";\n    }\n    else return met_w;\n  }\n  u3_noun\n  u3wc_xeb(u3_noun cor)\n  {\n    u3_noun a;\n\n" ++
    ascii% "    if ( (u3_none == (a = u3r_at(u3x_sam, cor))) ||\n         (c3n == u3ud(a)) )\n    {\n" ++
    ascii% "      return u3m_bail(c3__exit);\n    } else {\n      return u3qc_xeb(a);\n    }\n  }\n\n"

def xebFile : Bytes := source% "c/xeb.c"
set_option maxRecDepth 16000 in
theorem exact_xeb : xebCode.print = xebFile := by rfl

def xeb (u : XebCode) := boxed R u.box (if u.bit then 0 else 1)

theorem xeb_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {cor : Ref} {ctx e : Noun} {n : Nat} (M : WordLaws R)
  (h : Nock.ShiftCtx e ctx) (shift : Nock.slot 21438 (e ◃ ctx) = some Battery.mkRsh) (own : Own R s rs)
  (live : Live rs cor) (core : cor.val = Battery.xeb ◃ Noun.atom n ◃ e ◃ ctx)
  (met : Nock.slot 10710 (e ◃ ctx) = some Battery.mkMet) (fit : blocks 0 n < R.wordMod) :
    xebCode.print = xebFile ∧
    Equivalent R s (one R (xeb R xebCode) cor) rs cor.val Battery.xeb := by
  refine ⟨exact_xeb, Entry.replace (Jets.Entry.xeb M h shift own live core met fit) ?_⟩
  exact one_ok R M.toLaws own live core _

structure MetCode where
  box : Bool
  arg : Bool

def metCode : MetCode := ⟨true, true⟩

def MetCode.print (u : MetCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n  u3_noun\n" ++
    ascii% "  u3qc_met(u3_atom a,\n           u3_atom b)\n  {\n    if ( 0 == b ) {\n      return 0;\n    }\n" ++
    ascii% "    else if ( !_(u3a_is_cat(a)) || (a >= u3a_word_bits) ) {\n" ++
    ascii% "      return u3m_bail(c3__fail);;\n    }\n    else {\n      c3_w met_w = " ++
    (if u.arg then ascii% "u3r_met(a, b)" else ascii% "u3r_met(0, b)") ++
    ascii% ";\n\n      if ( !_(u3a_is_cat(met_w)) ) {\n        return " ++
    (if u.box then ascii% "u3i_word(met_w)" else ascii% "met_w") ++
    ascii% ";\n      }\n      else return met_w;\n    }\n  }\n  u3_noun\n  u3wc_met(u3_noun cor)\n  {\n" ++
    ascii% "    u3_noun a, b;\n\n    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n\n" ++
    ascii% "    if ( (c3n == u3ud(b)) ||\n         (c3n == u3ud(a) && 0 != b) )\n    {\n" ++
    ascii% "      return u3m_bail(c3__exit);\n    } else {\n      return u3qc_met(a, b);\n    }\n  }\n\n"

def metFile : Bytes := source% "c/met.c"
set_option maxRecDepth 16000 in
theorem exact_met : metCode.print = metFile := by rfl

def met (u : MetCode) (w : Nat) (a x : Ref) : Op H Ref := do
  if x.val = 0 then return nul
  let .atom k _ ← R.read a | failure
  if k ≥ w then failure else boxed R u.box (if u.arg then k else 0) x

theorem met_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {cor : Ref} {ctx e : Noun} {a n w : Nat}
  (M : WordLaws R) (h : Nock.ShiftCtx e ctx) (shift : Nock.slot 21438 (e ◃ ctx) = some Battery.mkRsh) (own : Own R s rs)
  (live : Live rs cor) (core : cor.val = Battery.met ◃ (Noun.atom a ◃ Noun.atom n) ◃ e ◃ ctx) (valid : n ≠ 0 → a < w)
  (fit : blocks a n < R.wordMod) :
    metCode.print = metFile ∧
    Equivalent R s (two R (met R metCode w) cor) rs cor.val Battery.met := by
  refine ⟨exact_met, Entry.replace (Jets.Entry.met M h shift own live core valid fit) ?_⟩
  exact two_ok R M.toLaws own live core _

structure BexCode where
  extra : Bool
  offset : Bool
  release : Bool

def bexCode : BexCode := ⟨true, true, true⟩

def BexCode.print (u : BexCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n" ++
    ascii% "u3_noun\nu3qc_bex(u3_atom a)\n{\n  c3_d a_d;\n  u3i_slab sab_u;\n\n" ++
    ascii% "  if ( a < (u3a_word_bits-1) ) {\n    return ((c3_w)1) << a;\n  }\n\n" ++
    ascii% "  if ( c3y == u3a_is_cat(a) ) {\n    a_d = a;\n  }\n  else {\n" ++
    ascii% "    if ( c3n == u3r_safe_chub(a, &a_d) ) {\n      return u3m_bail(c3__fail);\n    }\n  }\n\n" ++
    ascii% "#ifndef VERE64\n  // XX: max for vere64?\n" ++
    ascii% "  // We don't currently support atoms 2GB or larger.\n" ++
    ascii% "  // The extra term of 16 is experimentally determined.\n" ++
    ascii% "  if ( a_d >= ((c3_d)1 << (c3_d)34) - 16 ) {\n    u3l_log(\"bex: overflow\");\n" ++
    ascii% "    return u3m_bail(c3__fail);\n  }\n#endif\n\n  //  the length is a bit more than the exponent\n" ++
    ascii% "  //\n  if ( c3_d_max == a_d ) {\n    return u3m_bail(c3__fail);\n  }\n\n" ++
    ascii% "  u3i_slab_init(&sab_u, 0, " ++
    (if u.extra then ascii% "a_d + 1" else ascii% "a_d") ++
    ascii% ");\n\n  sab_u.buf_w[a_d >> u3a_word_bits_log] = (c3_d)1 << (" ++
    (if u.offset then ascii% "a_d & (u3a_word_bits-1)" else ascii% "0") ++
    ascii% ");\n\n  return u3i_slab_moot(&sab_u);\n}\n\nu3_noun\nu3kc_bex(u3_atom a)\n{\n" ++
    ascii% "  u3_noun b = u3qc_bex(a);\n  " ++
    (if u.release then ascii% "u3z(a);" else []) ++
    ascii% "\n  return b;\n}\n\nu3_noun\nu3wc_bex(u3_noun cor)\n{\n  u3_noun a = u3x_at(u3x_sam, cor);\n" ++
    ascii% "  return u3qc_bex(u3x_atom(a));\n}\n"

def bexFile : Bytes := source% "c/bex.c"
set_option maxRecDepth 16000 in
theorem exact_bex : bexCode.print = bexFile := by rfl

/-- The chosen word and bit must be in the zeroed allocation.
    Allocation length is measured in bits before rounding to words. -/
def bex (u : BexCode) (w : Nat) (x : Ref) : Op H Ref := do
  let .atom n _ ← R.read x | failure
  if n < w-1 then return .atom (1 <<< n) 0
  if n ≥ bexLimit w then failure else
    let size := if u.extra then n+1 else n
    if n < size then
      let offset := if u.offset then n%w else 0
      mint ((1 <<< offset) * 2^(n/w*w))
    else failure

theorem bex_eq (w : Nat) : bex R mint bexCode w = u3qc_bex R mint w := by
  funext x
  simp [bex,bexCode,u3qc_bex,setBit]
  rfl

def bexOwned (u : BexCode) (w : Nat) (x : Ref) : Op H Ref := do
  let r ← bex R mint u w x
  if u.release then R.u3z x
  pure r

theorem bex_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {mint : Mint H} {ctx extra : Noun} {cor : Ref}
  {n w : Nat} (M : AtomLaws R mint) (own : Own R s rs) (live : Live rs cor)
  (core : cor.val = Battery.bex ◃ Noun.atom n ◃ extra ◃ ctx) (h : Nock.HasMul ctx) (_width : w = 32 ∨ w = 64)
  (fit : n < bexLimit w) :
    bexCode.print = bexFile ∧
    Equivalent R s (one R (bex R mint bexCode w) cor) rs cor.val Battery.bex := by
  refine ⟨exact_bex, Entry.replace (Jets.Entry.bex M own live core h _width fit) ?_⟩
  rw [bex_eq]
  exact one_ok R M.toLaws own live core _

structure MasCode where
  clear : Bool
  set : Bool
  lower : Bool

def masCode : MasCode := ⟨true, true, true⟩

def MasCode.print (u : MasCode) : Bytes :=
    ascii% "#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nu3_noun\nu3qc_mas(u3_atom a)\n{\n" ++
    ascii% "  c3_w b_w;\n\n  if ( c3y == u3a_is_cat(a) ) {\n    b_w = c3_bits_word(a);\n\n" ++
    ascii% "    if ( 2 > b_w ) {\n      return u3m_bail(c3__exit);\n    }\n    else {\n" ++
    ascii% "      a  &= ~((c3_w)1 << (" ++
    (if u.clear then ascii% "b_w - 1" else ascii% "b_w - 2") ++
    ascii% "));\n      a  |=  ((c3_w)1 << (" ++
    (if u.set then ascii% "b_w - 2" else ascii% "b_w - 1") ++
    ascii% "));\n      return a;\n    }\n  }\n  else {\n    b_w = u3r_met(0, a);\n\n    if ( 64 > b_w ) {\n" ++
    ascii% "      c3_d a_d = u3r_chub(0, a);\n      a_d  &= ~((c3_d)1 << (b_w - 1));\n" ++
    ascii% "      a_d  |=  ((c3_d)1 << (b_w - 2));\n      return u3i_chub(a_d);\n    }\n    else {\n" ++
    ascii% "      u3i_slab sab_u;\n      u3i_slab_from(&sab_u, a, 0, b_w - 1);\n\n      " ++
    (if u.lower then ascii% "b_w -= 2" else ascii% "b_w -= 1") ++
    ascii% ";\n      sab_u.buf_w[(b_w >> u3a_word_bits_log)] |= ((c3_w)1 << (b_w & (u3a_word_bits-1)));\n\n" ++
    ascii% "      return u3i_slab_mint(&sab_u);\n    }\n  }\n}\n\nu3_noun\nu3wc_mas(u3_noun cor)\n{\n" ++
    ascii% "  return u3qc_mas(u3x_atom(u3x_at(u3x_sam, cor)));\n}\n"

def masFile : Bytes := source% "c/mas.c"
set_option maxRecDepth 16000 in
theorem exact_mas : masCode.print = masFile := by rfl

def mas (u : MasCode) (w : Nat) (x : Ref) : Op H Ref := do
  let .atom n i ← R.read x | failure
  let len := blocks 0 n
  if len < 2 then failure
  let low := n % 2^(len-1)
  if i = 0 then
    let clear := n % 2^(len - (if u.clear then 1 else 2))
    return .atom (clear ||| 2^(len - (if u.set then 2 else 1))) 0
  if len < 64 then mint (low ||| 2^(len-2))
  else mint (low ||| setBit w (len - (if u.lower then 2 else 1)))

theorem mas_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {cor : Ref} {mint : Mint H} {ctx : Noun} {n k : Nat}
  (h : Nock.AxisCtx ctx) (own : Own R s rs) (live : Live rs cor) (M : AtomLaws R mint) (w : Nat)
  (core : cor.val = Battery.mas ◃ Noun.atom n ◃ ctx) (len : blocks 0 n = k + 2) (_fit : blocks 0 n < R.wordMod) :
    masCode.print = masFile ∧
    Equivalent R s (one R (mas R mint masCode w) cor) rs cor.val Battery.mas := by
  refine ⟨exact_mas, Entry.replace (Jets.Entry.mas h own live M w core len _fit) ?_⟩
  exact one_ok R M.toLaws own live core _

structure PegCode where
  retain : Bool
  place : Bool
  xor : Bool

def pegCode : PegCode := ⟨true, true, true⟩

def PegCode.print (u : PegCode) : Bytes :=
    ascii% "#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nu3_noun\n" ++
    ascii% "u3qc_peg(u3_atom a, u3_atom b)\n{\n  if ( (0 == a) || (0 == b) ) {\n" ++
    ascii% "    return u3m_bail(c3__exit);\n  }\n  else if ( 1 == b ) {\n    return " ++
    (gainText u.retain (ascii% "a")) ++
    ascii% ";\n  }\n\n  c3_d a_d, b_d;\n  c3_w c_w;\n\n" ++
    ascii% "  //  two direct atoms make an axis of 64 bits or less only where a\n" ++
    ascii% "  //  direct atom is 31 bits\n  //\n#ifndef VERE64\n" ++
    ascii% "  if ( (c3y == u3a_is_cat(a)) && (c3y == u3a_is_cat(b)) ) {\n    c_w = c3_bits_word(b) - 1;\n" ++
    ascii% "    a_d = a;\n    b_d = b;\n  }\n  else\n#endif\n  {\n    c3_w d_w = u3r_met(0, a);\n    c3_d e_d;\n" ++
    ascii% "\n    c_w = u3r_met(0, b) - 1;\n    e_d = (c3_d)c_w + d_w;\n\n    if ( 64 <= e_d ) {\n" ++
    ascii% "      u3i_slab sab_u;\n      u3i_slab_bare(&sab_u, 0, e_d);\n\n" ++
    ascii% "      u3r_chop(0, 0, c_w,   0, sab_u.buf_w, b);\n      u3r_chop(0, 0, " ++
    (if u.place then ascii% "d_w, c_w, sab_u.buf_w" else ascii% "d_w, 0, sab_u.buf_w") ++
    ascii% ", a);\n\n      return u3i_slab_moot(&sab_u);\n    }\n\n    a_d = u3r_chub(0, a);\n" ++
    ascii% "    b_d = u3r_chub(0, b);\n  }\n\n  b_d  &= ((c3_d)1 << c_w) - 1;\n  a_d <<= c_w;\n  " ++
    (if u.xor then ascii% "a_d  ^= b_d" else ascii% "a_d  &= b_d") ++
    ascii% ";\n\n  return u3i_chub(a_d);\n}\n\nu3_noun\nu3wc_peg(u3_noun cor)\n{\n  u3_noun a, b;\n\n" ++
    ascii% "  a = u3h(u3h(u3t(cor)));\n  b = u3t(u3h(u3t(cor)));\n\n  if ( (c3n == u3ud(b)) ||\n" ++
    ascii% "       (c3n == u3ud(a) && b != 1) )\n  {\n    return u3m_bail(c3__exit);\n  }\n  else {\n" ++
    ascii% "    return u3qc_peg(a, b);\n  }\n}\n"

def pegFile : Bytes := source% "c/peg.c"
set_option maxRecDepth 16000 in
theorem exact_peg : pegCode.print = pegFile := by rfl

def peg (u : PegCode) (x y : Ref) : Op H Ref := do
  let .atom a _ ← R.read x | failure
  let .atom n _ ← R.read y | failure
  if a = 0 ∨ n = 0 then failure
  if n = 1 then return ← retainIf R u.retain x
  let k := blocks 0 n - 1
  let d := blocks 0 a
  if 64 ≤ k+d then
    finalize mint (do
      let s : Slab := {cap := k+d}
      let s ← s.chop 0 0 k 0 n
      let s ← s.chop 0 0 d (if u.place then k else 0) a
      s.finish)
  else
    let tail := n &&& (2^k-1)
    mint (if u.xor then (a <<< k) ^^^ tail else (a <<< k) &&& tail)

theorem peg_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {cor : Ref} {mint : Mint H} {ctx : Noun} {a n k : Nat}
  (h : Nock.AxisCtx ctx) (own : Own R s rs) (live : Live rs cor) (M : AtomLaws R mint)
  (core : cor.val = Battery.peg ◃ (Noun.atom a ◃ Noun.atom n) ◃ ctx) (pos : a ≠ 0) (len : blocks 0 n = k + 1)
  (_fit : blocks 0 n < R.wordMod ∧ blocks 0 a < R.wordMod ∧ k + blocks 0 a < 2 ^ 64) :
    pegCode.print = pegFile ∧
    Equivalent R s (two R (peg R mint pegCode) cor) rs cor.val Battery.peg := by
  refine ⟨exact_peg, Entry.replace (Jets.Entry.peg h own live M core pos len _fit) ?_⟩
  exact two_ok R M.toLaws own live core _

structure DorCode where
  forward : Bool
  ties : Bool

def dorCode : DorCode := ⟨true, true⟩

def DorCode.print (u : DorCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n" ++
    ascii% "  /* _cqc_dor_atom(): +dor's atom order, by value.\n  */\n  static c3_i\n" ++
    ascii% "  _cqc_dor_atom(u3_atom a, u3_atom b)\n  {\n    return u3r_comp(a, b);\n  }\n\n" ++
    ascii% "  /* u3qc_dor(): +dor. decided at the first unequal pair in a head-first\n" ++
    ascii% "  **   walk of both nouns, as u3qc_aor(); atoms by value.\n  */\n  u3_noun\n" ++
    ascii% "  u3qc_dor(u3_noun a,\n           u3_noun b)\n  {\n    return __( " ++
    (if u.ties then ascii% "0 >=" else ascii% "0 >") ++
    ascii% " " ++
    (if u.forward then ascii% "u3r_rift(a, b," else ascii% "u3r_rift(b, a,") ++
    ascii% " _cqc_dor_atom) );\n  }\n\n  u3_noun\n  u3wc_dor(u3_noun cor)\n  {\n    u3_noun a, b;\n\n" ++
    ascii% "    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n    return u3qc_dor(a, b);\n  }\n"

def dorFile : Bytes := source% "c/dor.c"
set_option maxRecDepth 16000 in
theorem exact_dor : dorCode.print = dorFile := by rfl

def dor (u : DorCode) (a b : Ref) : Op H Ref := do
  let cmp ← if u.forward then u3r_rift R a b else u3r_rift R b a
  if u.ties then pure (flag (0 ≥ cmp)) else pure (flag (0 > cmp))

theorem dor_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {cor : Ref} (M : Laws R) (own : Own R s rs)
  (live : Live rs cor) {ctx a b extra : Noun} (input : cor.val = Battery.dor ◃ (a ◃ b) ◃ extra ◃ ctx)
  (context : Nock.HasLth ctx) :
    dorCode.print = dorFile ∧
    Equivalent R s (two R (dor R dorCode) cor) rs cor.val Battery.dor := by
  refine ⟨exact_dor, ?_⟩
  rw [input]
  obtain ⟨_,_,_,_,_,_,_,rfl,vx,vy⟩ := Entry.binary input
  rw [← vx,← vy]
  refine Entry.replace (agree (C.dor M own live.tail.head.head live.tail.head.tail)
    (Nock.dor _ _ extra context)) ?_
  simp [two,u3h,u3t,StateT.run_bind,read_cell M own live,read_cell M own live.tail,
    read_cell M own live.tail.head]
  rfl

end Jets.Fragment.LayerC
