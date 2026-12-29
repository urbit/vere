import Jets.BitSize

namespace Jets
namespace C

/-- A bare slab with an initialized low prefix, measured in blocks.
    The remaining capacity cannot be read or finalized. -/
structure Slab where
  cap : Nat
  used : Nat := 0
  value : Nat := 0

def Slab.chop (s : Slab) (a src count dst n : Nat) : Option Slab :=
  if dst = s.used ∧ dst + count ≤ s.cap then
    some { s with used := dst + count, value := s.value + n / scale a src % scale a count * scale a dst }
  else none

def Slab.finish (s : Slab) : Option Nat :=
  if s.used = s.cap then some s.value else none

def leftSlab (a b n len : Nat) : Option Nat := do
  let s : Slab := { cap := b + len }
  let s ← s.chop a 0 b 0 0
  let s ← s.chop a 0 len b n
  s.finish

def oneSlab (a src count n : Nat) : Option Nat := do
  let s : Slab := { cap := count }
  let s ← s.chop a src count 0 n
  s.finish

variable {H : Type} (R : Runtime H) (mint : Mint H)

def finalize (data : Option Nat) : Op H Ref :=
  match data with
  | none => failure
  | some v => mint v

def u3qc_lsh (a b n : Nat) (_ : Ref) : Op H Ref := do
  let len := blocks a n
  if b ≥ R.wordMod / 2 then failure
  else if len = 0 then pure nul
  else if b + len ≥ R.wordMod then failure
  else finalize mint (leftSlab a b n len)

def u3qc_rsh (a b n : Nat) (_ : Ref) : Op H Ref :=
  let len := blocks a n
  if b ≥ R.wordMod ∨ b ≥ len then pure nul
  else finalize mint (oneSlab a b (len-b) n)

def u3qc_end (a b n : Nat) (x : Ref) : Op H Ref :=
  let len := blocks a n
  if b ≥ R.wordMod ∨ b ≥ len then R.u3k x
  else if b = 0 then pure nul
  else finalize mint (oneSlab a 0 b n)

def decodeBite : Noun → Option (Nat × Nat)
  | .atom k => some (k,1)
  | .cell (.atom k) (.atom m) => some (k,m)
  | _ => none

def shiftJet (w : Nat) (op : Nat → Nat → Nat → Ref → Op H Ref) (k x : Ref) : Op H Ref := do
  let some (a,b) := decodeBite (← R.read k).val | failure
  let .atom n _ ← R.read x | failure
  if a ≥ w then failure else op a b n x

end C
open C

theorem scale_zero (a : Nat) : scale a 0 = 1 := by simp [scale]

theorem left_ok (a b n : Nat) :
    leftSlab a b n (blocks a n) = some (n * scale a b) := by
  have bound := (blocks_le a n _).mp (Nat.le_refl _)
  simp [leftSlab, Slab.chop, Slab.finish, scale_zero, Nat.mod_eq_of_lt bound]

theorem one_ok (a src count n : Nat) :
    oneSlab a src count n = some (n / scale a src % scale a count) := by
  simp [oneSlab, Slab.chop, Slab.finish, scale_zero]

theorem right_ok (a b n : Nat) (lt : b < blocks a n) :
    oneSlab a b (blocks a n-b) n = some (n / scale a b) := by
  rw [one_ok, Nat.mod_eq_of_lt]
  rw [Nat.div_lt_iff_lt_mul (by unfold scale; exact Nat.two_pow_pos _)]
  unfold scale
  rw [← Nat.pow_add, ← Nat.mul_add, Nat.sub_add_cancel (Nat.le_of_lt lt)]
  exact (blocks_le a n _).mp (Nat.le_refl _)

variable {H : Type} {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref}
  {ctx e bit : Noun} {a b n w : Nat} {cor : Ref}
  (M : AtomLaws R mint) (h : Nock.ShiftCtx e ctx)
  (own : Own R s rs) (live : Live rs cor) (bite : Bite bit a b) (valid : a < w)

private theorem shift_eq (L : Laws R) (o : Own R s rs) (l : Live rs cor)
    (bt : Bite bit a b) (v : a < w) {f : Noun} {result : Nat}
    (core : cor.val = f ◃ (bit ◃ .atom n) ◃ e ◃ ctx)
    (op : Nat → Nat → Nat → Ref → Op H Ref)
    (eval : Nock.Eval (f ◃ (bit ◃ .atom n) ◃ e ◃ ctx) f (.atom result))
    (run : ∀ x, Live rs x → x.val = .atom n → Returns R s (op a b n x) (.atom result) rs) :
    Equivalent R s (binaryJet R (shiftJet R w op) cor) rs cor.val f := by
  refine Entry.binaryJet_eq L o l core _ fun k x hk hx vk vx => ?_
  have dec : decodeBite bit = some (a,b) := by
    rcases bt with rfl | ⟨rfl,rfl⟩ <;> rfl
  obtain ⟨_,rfl⟩ := Entry.atom vx
  refine Entry.replace (agree (run _ hx vx) eval) ?_
  simp [shiftJet, StateT.run_bind, L.read o hk, L.read o hx, vk, dec, Nat.not_le_of_lt v]

include M h own live bite valid

theorem Entry.lsh (core : cor.val = Battery.lsh ◃ (bit ◃ .atom n) ◃ e ◃ ctx)
    (direct : b < R.wordMod / 2) (fit : b + blocks a n < R.wordMod) :
    Equivalent R s (binaryJet R (shiftJet R w (u3qc_lsh R mint)) cor) rs cor.val Battery.lsh := by
  refine shift_eq M.toLaws own live bite valid core _ (Nock.lsh h bite n) fun _ _ _ => ?_
  by_cases zero : n = 0
  · subst n
    exact ⟨nul,s,by simp [u3qc_lsh,blocks,Nat.not_le_of_lt direct],by simp [Ref.val,nul],own.nul⟩
  have nonempty : blocks a n ≠ 0 := by simp [blocks,zero]
  simp only [u3qc_lsh, Nat.not_le_of_lt direct, Nat.not_le_of_lt fit, nonempty, ite_false,
    left_ok, finalize]
  exact M.finish own _

theorem Entry.rsh (core : cor.val = Battery.rsh ◃ (bit ◃ .atom n) ◃ e ◃ ctx)
    (fit : blocks a n < R.wordMod) :
    Equivalent R s (binaryJet R (shiftJet R w (u3qc_rsh R mint)) cor) rs cor.val Battery.rsh := by
  refine shift_eq M.toLaws own live bite valid core _ (Nock.rsh h bite n) fun _ _ _ => ?_
  by_cases ge : blocks a n ≤ b
  · rw [Nat.div_eq_of_lt ((blocks_le _ _ _).mp ge)]
    exact ⟨nul,s,by simp [u3qc_rsh, ge],rfl,own.nul⟩
  have small : ¬ b ≥ R.wordMod := by omega
  simp [u3qc_rsh, small, ge, right_ok a b n (by omega), finalize]
  exact M.finish own _

theorem Entry.low (core : cor.val = Battery.low ◃ (bit ◃ .atom n) ◃ e ◃ ctx)
    (fit : blocks a n < R.wordMod) :
    Equivalent R s (binaryJet R (shiftJet R w (u3qc_end R mint)) cor) rs cor.val Battery.low := by
  refine shift_eq M.toLaws own live bite valid core _ (Nock.low h bite n) fun x hx vx => ?_
  by_cases ge : blocks a n ≤ b
  · obtain ⟨t,gain,post⟩ := M.gain own hx
    rw [Nat.mod_eq_of_lt ((blocks_le _ _ _).mp ge)]
    exact ⟨x,t,by simp [u3qc_end,ge,gain],vx,post⟩
  have small : ¬ b ≥ R.wordMod := by omega
  by_cases z : b = 0
  · subst b
    exact ⟨nul,s,by simp [u3qc_end,small,ge],by simp [scale_zero,Nat.mod_one,nul,Ref.val],own.nul⟩
  simp [u3qc_end, small, ge, z, one_ok, scale_zero, finalize]
  exact M.finish own _

end Jets
