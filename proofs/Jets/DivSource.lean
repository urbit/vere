import Jets.Divide

namespace Jets.Fragment.Arith
open C

variable {H : Type} (R : Runtime H) (mint : Mint H)

/-- Only one pointer is non-null at these two call sites. The
    one-word remainder uses u3i_word rather than a bare slab. -/
def divide (g : GMP) (s : Scratch) (u : DivideCode) (q : Bool) (lg : Nat) :
    Binary H := fun a i b j => do
  if b = 0 then failure
  else if i = 0 ∧ j = 0 then pure (.atom (pick q a b) 0)
  else if less u lg a b then
    if q then pure nul else retainIf R u.retain (.atom a i)
  else if wordCount lg b = 1 then
    let some result := shortDiv g q lg a b | failure
    if q then mint result else R.u3i_word result
  else finalize mint (longDiv g s u q lg a b)

variable {R mint} {g : GMP} {lg a i b j : Nat} {ctx : Noun}
  (G : GmpLaws g) (M : AtomLaws R mint) (arch : Arch lg)
  (width : R.wordMod = base lg) (fit : Fits lg a b) (pos : 0 < b)
include G M arch width fit pos

theorem divide_run {s : H} {rs : List Ref} (own : Own R s rs)
    (ha : Live rs (.atom a i)) (q : Bool) :
    Returns R s (divide R mint g scratch divideCode q lg a i b j) (.atom (pick q a b)) rs := by
  rw [divide,ite_eq_right (Nat.ne_of_gt pos),less_ok]
  split
  · exact immediate own _
  by_cases lt : a < b
  · rw [ite_eq_left (decide_eq_true lt)]
    cases q with
    | false =>
      simp only [pick,Bool.false_eq_true,ite_false,Nat.mod_eq_of_lt lt]
      exact retained M.toLaws own ha
    | true =>
      simp only [pick,ite_true,Nat.div_eq_of_lt lt]
      exact immediate own 0
  rw [ite_eq_right (by simpa using lt : ¬ decide (a < b) = true)]
  split
  · rename_i one
    rw [short_ok G q arch one pos]
    cases q with
    | true => exact M.finish own _
    | false =>
      have small := bound lg b
      rw [one,Nat.pow_one,← width] at small
      obtain ⟨k,t,run,post⟩ := M.word own (Nat.lt_trans (Nat.mod_lt a pos) small)
      exact ⟨_,t,run,rfl,post⟩
  · rw [long_ok G q arch fit pos (Nat.le_of_not_lt lt)]
    exact M.finish own _

def DivisionSource :=
  divideCode.print = divideFile ∧ scratch.print = limbsFile

theorem div_correct (h : Nock.HasDvr ctx) :
    divCode.print = divFile ∧ DivisionSource ∧
    Verified R divCode.abi (divide R mint g scratch divideCode divCode.quot lg) a i b j Battery.div ctx :=
  ⟨exact_div,⟨exact_divide,exact_limbs⟩,
    verify M.toLaws (Nock.div h a b pos) fun own ha _ =>
      divide_run G M arch width fit pos own ha true⟩

theorem mod_correct (h : Nock.HasDvr ctx) :
    modCode.print = modFile ∧ DivisionSource ∧
    Verified R modCode.abi (divide R mint g scratch divideCode modCode.quot lg) a i b j Battery.mod ctx :=
  ⟨exact_mod,⟨exact_divide,exact_limbs⟩,
    verify M.toLaws (Nock.mod h a b pos) fun own ha _ =>
      divide_run G M arch width fit pos own ha false⟩

end Jets.Fragment.Arith
