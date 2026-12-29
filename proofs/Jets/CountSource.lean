import Jets.ChopSource
import Jets.Leading

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

structure HamCode where
  source : Bool
  add : Bool

def hamCode : HamCode := ⟨true, true⟩

def HamCode.print (u : HamCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nu3_atom\n" ++
    ascii% "u3qc_ham(u3_atom a)\n{\n  c3_w len_w = u3r_met(u3a_word_bits_log, a);\n  c3_d pop_d = 0;\n" ++
    ascii% "  c3_w wor_w;\n\n  for ( c3_w i_w = 0; i_w < len_w; i_w++ ) {\n    wor_w  = " ++
    (if u.source then ascii% "u3r_word(i_w, a)" else ascii% "u3r_word(0, a)") ++
    ascii% ";\n    " ++
    (if u.add then ascii% "pop_d +=" else ascii% "pop_d =") ++
    ascii% " c3_pc_w(wor_w);\n  }\n\n  return u3i_chub(pop_d);\n}\n\nu3_noun\nu3wc_ham(u3_noun cor)\n{\n" ++
    ascii% "  return u3qc_ham(u3x_atom(u3h(u3t(cor))));\n}\n"

def hamFile : Bytes := source% "c/ham.c"
set_option maxRecDepth 16000 in
theorem exact_ham : hamCode.print = hamFile := by rfl

/-- Execute the first i iterations. Each iteration reads exactly one
    word. Entry.pop_fits bounds every intermediate accumulator. -/
def population (u : HamCode) (n w : Nat) : Nat → Nat
  | 0 => 0
  | i+1 =>
    let acc := population u n w i
    let word := chunk n (w * (if u.source then i else 0)) w
    (if u.add then acc else 0) + ones word w

theorem population_eq (n w i : Nat) : population hamCode n w i = popLoop n w i := by
  induction i with
  | zero => rfl
  | succ i ih => rw [population,popLoop,ih]; rfl

def ham (u : HamCode) (lg : Nat) (x : Ref) : Op H Ref := do
  let .atom n _ ← R.read x | failure
  let len := blocks lg n
  if len ≥ R.wordMod then failure
  let pop := population u n (2^lg) len
  if pop ≥ 2^64 then failure else mint pop

theorem ham_eq (lg : Nat) : ham R mint hamCode lg = u3qc_ham R mint lg := by
  funext x
  simp only [ham,u3qc_ham,population_eq]
  rfl

theorem ham_correct {H : Type} {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref} {ctx e : Noun} {n : Nat} {cor : Ref}
  (M : AtomLaws R mint) (h : Nock.PackCtx e ctx) (arm : Nock.slot 668 (e ◃ ctx) = some Battery.mkCut) (own : Own R s rs)
  (live : Live rs cor) (lg : Nat) (words : blocks lg n < R.wordMod) (bits : blocks 0 n < 2 ^ 64)
  (core : cor.val = Battery.ham ◃ Noun.atom n ◃ e ◃ ctx) :
    hamCode.print = hamFile ∧
    Equivalent R s (one R (ham R mint hamCode lg) cor) rs cor.val Battery.ham := by
  refine ⟨exact_ham, Entry.replace (Jets.Entry.ham M h arm own live lg words bits core) ?_⟩
  rw [ham_eq]
  exact one_ok R M.toLaws own live core _

structure CtzCode where
  inc : Bool
  back : Bool

def ctzCode : CtzCode := ⟨true, true⟩

def CtzCode.print (u : CtzCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nu3_atom\n" ++
    ascii% "u3qc_ctz(u3_atom a)\n{\n  c3_w wor_w, i_w = 0;\n\n  if ( 0 == a ) {\n    return 0;\n  }\n\n  do {\n" ++
    ascii% "    wor_w = u3r_word(" ++
    (if u.inc then ascii% "i_w++" else ascii% "i_w") ++
    ascii% ", a);\n  }\n  while ( !wor_w );\n\n  {\n    c3_d bit_d = " ++
    (if u.back then ascii% "i_w - 1" else ascii% "i_w") ++
    ascii% ";\n    bit_d *= u3a_word_bits;\n    bit_d += c3_tz_w(wor_w);\n    return u3i_chub(bit_d);\n  }\n" ++
    ascii% "}\n\nu3_noun\nu3wc_ctz(u3_noun cor)\n{\n  return u3qc_ctz(u3x_atom(u3h(u3t(cor))));\n}\n"

def ctzFile : Bytes := source% "c/ctz.c"
set_option maxRecDepth 16000 in
theorem exact_ctz : ctzCode.print = ctzFile := by rfl

def trailing (u : CtzCode) (n w : Nat) : Nat → Nat → Option Nat
  | 0, _ => none
  | k+1, i =>
    let word := chunk n (w*i) w
    let after := if u.inc then i+1 else i
    if word = 0 then trailing u n w k after
    else some (w * (if u.back then after-1 else after) + ctzWord word w)

theorem trailing_eq (n w k i : Nat) : trailing ctzCode n w k i = tzLoop n w k i := by
  induction k generalizing i with
  | zero => rfl
  | succ k ih => rw [trailing,tzLoop]; simp only [ih]; rfl

def ctz (u : CtzCode) (lg : Nat) (x : Ref) : Op H Ref := do
  let .atom n _ ← R.read x | failure
  if n = 0 then return nul
  let len := blocks lg n
  if len ≥ R.wordMod then failure
  let some bit := trailing u n (2^lg) len 0 | failure
  if bit ≥ 2^64 then failure else mint bit

theorem ctz_eq (lg : Nat) : ctz R mint ctzCode lg = u3qc_ctz R mint lg := by
  funext x
  simp only [ctz,u3qc_ctz,trailing_eq]
  rfl

theorem ctz_correct {H : Type} {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref} {ctx e : Noun} {n : Nat} {cor : Ref}
  (M : AtomLaws R mint) (h : Nock.PackCtx e ctx) (arm : Nock.slot 668 (e ◃ ctx) = some Battery.mkCut) (own : Own R s rs)
  (live : Live rs cor) (lg : Nat) (words : blocks lg n < R.wordMod) (bits : blocks 0 n < 2 ^ 64)
  (core : cor.val = Battery.ctz ◃ Noun.atom n ◃ e ◃ ctx) :
    ctzCode.print = ctzFile ∧
    Equivalent R s (one R (ctz R mint ctzCode lg) cor) rs cor.val Battery.ctz := by
  refine ⟨exact_ctz, Entry.replace (Jets.Entry.ctz M h arm own live lg words bits core) ?_⟩
  rw [ctz_eq]
  exact one_ok R M.toLaws own live core _

structure ClzCode where
  mask : Bool
  add : Bool
  diff : Bool

def clzCode : ClzCode := ⟨true, true, true⟩

def ClzCode.print (u : ClzCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nu3_atom\n" ++
    ascii% "u3qc_clz(u3_atom boq, u3_atom sep, u3_atom a)\n{\n" ++
    ascii% "  if ( !_(u3a_is_cat(boq)) || (boq >= u3a_word_bits) ) {\n    return u3m_bail(c3__fail);\n  }\n" ++
    ascii% "\n  if ( !_(u3a_is_cat(sep)) ) {\n    return u3m_bail(c3__fail);\n  }\n\n  c3_g boq_g = boq;\n" ++
    ascii% "  c3_w sep_w = sep;\n  c3_w tot_w = sep_w << boq_g;\n\n  if ( (tot_w >> boq_g) != sep_w ) {\n" ++
    ascii% "    return u3m_bail(c3__fail);\n  }\n\n  c3_w met_w = u3r_met(0, a);\n\n" ++
    ascii% "  if ( met_w <= tot_w ) {\n    " ++
    (if u.diff then ascii% "tot_w -= met_w" else ascii% "tot_w = met_w") ++
    ascii% ";\n    return u3i_word(tot_w);\n  }\n  else {\n    c3_w wid_w = tot_w >>  u3a_word_bits_log;\n" ++
    ascii% "    c3_w bit_w = tot_w  & (u3a_word_bits - 1);\n    c3_w wor_w;\n\n    if ( bit_w ) {\n" ++
    ascii% "      wor_w  = u3r_word(wid_w, a);\n      wor_w &= " ++
    (if u.mask then ascii% "((c3_w)1 << bit_w) - 1" else ascii% "(c3_w)1 << bit_w") ++
    ascii% ";\n\n      if ( wor_w ) {\n        return bit_w - (u3a_word_bits - c3_lz_w(wor_w));\n      }\n" ++
    ascii% "    }\n\n    while ( wid_w-- ) {\n      wor_w = u3r_word(wid_w, a);\n\n      if ( wor_w ) {\n" ++
    ascii% "        bit_w += c3_lz_w(wor_w);\n        break;\n      }\n\n      " ++
    (if u.add then ascii% "bit_w += u3a_word_bits" else ascii% "bit_w = u3a_word_bits") ++
    ascii% ";\n    }\n\n    return u3i_word(bit_w);\n  }\n}\n\nu3_noun\nu3wc_clz(u3_noun cor)\n{\n" ++
    ascii% "  u3_atom boq, sep, vat;\n  {\n    u3_noun sam = u3h(u3t(cor));\n    u3_noun bit = u3h(sam);\n\n" ++
    ascii% "    u3x_bite(bit, &boq, &sep);\n    vat = u3x_atom(u3t(sam));\n  }\n\n" ++
    ascii% "  return u3qc_clz(boq, sep, vat);\n}\n"

def clzFile : Bytes := source% "c/clz.c"
set_option maxRecDepth 16000 in
theorem exact_clz : clzCode.print = clzFile := by rfl

/-- The false wid_w-- guard leaves a dead local. The loop body
    always sees the decremented index, never the one-past word. -/
def descend (u : ClzCode) (n w : Nat) : Nat → Nat → Nat
  | 0, acc => acc
  | i+1, acc =>
    let word := chunk n (w*i) w
    if word ≠ 0 then acc + (w - blocks 0 word)
    else descend u n w i (if u.add then acc+w else w)

theorem descend_eq (n w i acc : Nat) :
    descend clzCode n w (i+1) acc = acc + leading n w i w := by
  induction i generalizing acc with
  | zero =>
    by_cases e : chunk n 0 w = 0
    · simp [descend,clzCode,leading,e,blocks]
    · simp [descend,leading,e]
  | succ i ih =>
    rw [descend,leading]
    by_cases e : chunk n (w*(i+1)) w = 0
    · simp [e,show clzCode.add=true from rfl,ih,Nat.add_assoc]
    · simp [e]

def clz (u : ClzCode) (w a b n : Nat) (_ : Ref) : Op H Ref := do
  if b ≥ R.wordMod/2 then failure
  let len := (b <<< a) % R.wordMod
  if len >>> a ≠ b then failure
  let met := blocks 0 n
  if met ≤ len then R.u3i_word (if u.diff then len-met else met)
  else
    let i := len / w
    let bits := len % w
    let top := chunk n (w*i) (if u.mask then bits else w)
    if bits ≠ 0 ∧ top ≠ 0 then return .atom (bits - blocks 0 top) 0
    R.u3i_word (descend u n w i bits)

theorem clz_eq (w : Nat) : clz R clzCode w = clzBody R w := by
  funext a b n x
  have slow (i bits : Nat) (h : ¬ (bits ≠ 0 ∧ chunk n (w*i) bits ≠ 0)) :
      descend clzCode n w i bits = leading n w i bits := by
    have z : chunk n (w*i) bits = 0 := by
      by_cases e : bits = 0
      · simp [e,chunk,Nat.mod_one]
      exact Decidable.byContradiction fun nz => h ⟨e,nz⟩
    cases i with
    | zero =>
      rw [Nat.mul_zero] at z
      simp [descend,leading,z,blocks]
    | succ i => rw [descend_eq,leading]; simp [z]
  unfold clz clzBody
  simp only [show clzCode.diff = true from rfl,show clzCode.mask = true from rfl,ite_true]
  split <;> try rfl
  split <;> try rfl
  split <;> try rfl
  split <;> try rfl
  rw [slow _ _ (by assumption)]

theorem clz_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {ctx e bit : Noun} {a b n w : Nat} {cor : Ref}
  (M : WordLaws R) (h : Nock.PackCtx e ctx) (own : Own R s rs) (live : Live rs cor) (bite : Bite bit a b)
  (valid : a < w) (core : cor.val = Battery.clz ◃ (bit ◃ Noun.atom n) ◃ e ◃ ctx) (direct : b < R.wordMod / 2)
  (fit : 2 ^ a * b < R.wordMod) (_met : blocks 0 n < R.wordMod) :
    clzCode.print = clzFile ∧
    Equivalent R s (shifted R w (clz R clzCode w) cor) rs cor.val Battery.clz := by
  rw [clz_eq]
  exact ⟨exact_clz,Jets.Entry.clz M h own live bite valid core direct fit _met⟩

end Jets.Fragment.LayerC
