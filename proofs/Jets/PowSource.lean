import Jets.PowNock
import Jets.ScalarSource

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

structure PowCode where
  init : Bool
  exp : Bool
  take : Bool
  retain : Bool

def powCode : PowCode := ⟨true, true, true, true⟩

def PowCode.print (u : PowCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n  u3_noun\n" ++
    ascii% "  u3qc_pow(u3_atom a,\n           u3_atom b)\n  {\n    if ( !_(u3a_is_cat(b)) ) {\n" ++
    ascii% "      return u3m_bail(c3__fail);\n    }\n    else {\n      mpz_t a_mp;\n\n      " ++
    (if u.init then ascii% "u3r_mp(a_mp, a);" else ascii% "") ++
    ascii% "\n      " ++
    (if u.exp then ascii% "mpz_pow_ui(a_mp, a_mp, b);" else ascii% "mpz_pow_ui(a_mp, a_mp, 0);") ++
    ascii% "\n\n      return " ++
    (if u.take then ascii% "u3i_mp(a_mp)" else ascii% "0") ++
    ascii% ";\n    }\n  }\n  u3_noun\n  u3wc_pow(u3_noun cor)\n  {\n    u3_noun a, b;\n\n" ++
    ascii% "    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n\n" ++
    ascii% "    //  the formula returns 1 for an exponent of 0 and the base for 1,\n" ++
    ascii% "    //  without reading the base\n    //\n    if ( 0 == b ) {\n      return 1;\n    }\n" ++
    ascii% "    else if ( 1 == b ) {\n      return " ++
    (gainText u.retain (ascii% "a")) ++
    ascii% ";\n    }\n\n    if ( (c3n == u3ud(a)) ||\n         (c3n == u3ud(b)) )\n    {\n" ++
    ascii% "      return u3m_bail(c3__exit);\n    } else {\n      return u3qc_pow(a, b);\n    }\n  }\n\n"

def powFile : Bytes := source% "c/pow.c"
set_option maxRecDepth 16000 in
theorem exact_pow : powCode.print = powFile := by rfl

/-- One mpz_t local. none represents an uninitialized or consumed object.
    The in-place update requires an initialized source and a representable
    unsigned long. u3i_mp transfers the value and clears the local. -/
abbrev MpSlot := Option Nat

def mpUpdate (power : Nat → Nat → Nat) (limit b : Nat) (slot : MpSlot) : Option MpSlot := do
  let some a := slot | none
  guard (b < limit)
  pure (some (power a b))

def mpTake (take : Bool) (slot : MpSlot) : Option (Nat × MpSlot) := do
  if !take then return (0,slot)
  let some n := slot | none
  pure (n,none)

def mpRun (power : Nat → Nat → Nat) (limit : Nat) (u : PowCode) (a b : Nat) : Option Nat := do
  let slot := if u.init then some a else none
  let next ← mpUpdate power limit (if u.exp then b else 0) slot
  let (n,left) ← mpTake u.take next
  guard (left = none)
  pure n

theorem mp_ok {power : Nat → Nat → Nat} {limit a b : Nat}
    (G : ∀ x y, y < limit → power x y = x^y) (fit : b < limit) :
    mpRun power limit powCode a b = some (a^b) := by
  simp [mpRun,powCode,mpUpdate,mpTake,guard,fit,G a b fit]

example : mpRun (· ^ ·) 32 {powCode with init := false} 3 2 = none := by decide
example : mpRun (· ^ ·) 32 {powCode with take := false} 3 2 = none := by decide

def pow (power : Nat → Nat → Nat) (limit : Nat) (u : PowCode) (x y : Ref) : Op H Ref := do
  if y.val = 0 then return .atom 1 0
  if y.val = 1 then retainIf R u.retain x
  else
    let .atom a _ ← R.read x | failure
    let .atom b j ← R.read y | failure
    if j ≠ 0 then failure
    finalize mint (mpRun power limit u a b)

variable {R mint} {s : H} {rs : List Ref} {ctx e : Noun} {a b limit : Nat} {cor : Ref}
  {power : Nat → Nat → Nat}

theorem pow_correct (M : AtomLaws R mint) (h : Nock.PackCtx e ctx)
    (dis : Nock.slot 1518 (e ◃ ctx) = some Battery.mkDis)
    (G : ∀ x y, y < limit → power x y = x^y) (fit : b < limit)
    (own : Own R s rs) (live : Live rs cor)
    (core : cor.val = Battery.pow ◃ (.atom a ◃ .atom b) ◃ e ◃ ctx)
    (direct : ∀ y, Live rs y → y.val = .atom b → y = .atom b 0) :
    powCode.print = powFile ∧
    Equivalent R s (two R (pow R mint power limit powCode) cor) rs cor.val Battery.pow := by
  refine ⟨exact_pow,Entry.replace
    (Entry.binaryJet_eq M.toLaws own live core _ ?_) (two_ok R M.toLaws own live core _)⟩
  intro x y hx hy vx vy
  refine agree ?_ (Nock.pow h dis a b)
  obtain ⟨i,rfl⟩ := Entry.atom vx
  obtain rfl := direct y hy vy
  by_cases zero : b = 0
  · subst b
    exact ⟨.atom 1 0,s,rfl,rfl,own⟩
  by_cases one : b = 1
  · subst b
    obtain ⟨_,gain,held⟩ := M.gain own hx
    exact ⟨_,_,gain,by simp [Ref.val],held⟩
  obtain ⟨_,_,run,val,post⟩ := M.finish own (a^b)
  have nz : Noun.atom b ≠ 0 := fun eq => zero (Noun.atom.inj eq)
  have ne : Noun.atom b ≠ 1 := fun eq => one (Noun.atom.inj eq)
  exact ⟨_,_,by simp [pow,Ref.val,nz,ne,StateT.run_bind,M.read own hx,M.read own hy,
    mp_ok G fit,finalize,run],val,post⟩

end Jets.Fragment.LayerC
