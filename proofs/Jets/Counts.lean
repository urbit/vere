import Jets.CountNock

namespace Jets
namespace C
variable {H : Type} (R : Runtime H) (mint : Mint H)

def u3qc_ham (lg : Nat) (x : Ref) : Op H Ref := do
  let .atom n _ ← R.read x | failure
  if blocks lg n ≥ R.wordMod then failure
  let count := popLoop n (2^lg) (blocks lg n)
  if count ≥ 2^64 then failure else mint count

def u3qc_ctz (lg : Nat) (x : Ref) : Op H Ref := do
  let .atom n _ ← R.read x | failure
  if n = 0 then return nul
  if blocks lg n ≥ R.wordMod then failure
  let some count := tzLoop n (2^lg) (blocks lg n) 0 | failure
  if count ≥ 2^64 then failure else mint count

end C
namespace Entry
open C
variable {H : Type} {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref}
  {ctx e : Noun} {n : Nat} {cor : Ref}
  (M : AtomLaws R mint) (h : Nock.PackCtx e ctx)
  (arm : Nock.slot 668 (e ◃ ctx) = some Battery.mkCut)
  (own : Own R s rs) (live : Live rs cor) (lg : Nat)
  (words : blocks lg n < R.wordMod) (bits : blocks 0 n < 2^64)

private theorem capacity (n lg : Nat) : blocks 0 n ≤ 2^lg * blocks lg n := by
  rw [blocks_le]
  simpa [scale] using (blocks_le lg n _).mp (Nat.le_refl _)

/-- Every intermediate sum is bounded by the bit length, even if
    the highest word has unused bits. -/
theorem pop_fits (lg n i : Nat) (fit : blocks 0 n < 2^64) :
    popLoop n (2^lg) i < 2^64 := by
  rw [pop_ok]
  by_cases le : blocks 0 n ≤ 2^lg*i
  · rw [ones_pad n _ le]
    exact Nat.lt_of_le_of_lt (ones_bound _ _) fit
  have := ones_bound n (2^lg*i)
  omega

include M h arm own live words bits

theorem ham (core : cor.val = Battery.ham ◃ .atom n ◃ e ◃ ctx) :
    Equivalent R s (unaryJet R (u3qc_ham R mint lg) cor) rs cor.val Battery.ham := by
  refine unaryJet_eq M.toLaws own live core _ fun x hx vx => agree ?_ (Nock.ham h arm n)
  obtain ⟨_,rfl⟩ := atom vx
  obtain ⟨r,t,run,v,post⟩ := M.finish own (ones n (blocks 0 n))
  have safe := pop_fits lg n (blocks lg n) bits
  rw [pop_ok, ones_pad _ _ (capacity n lg)] at safe
  exact ⟨r,t,by simp [u3qc_ham,Nat.not_le_of_lt words,Nat.not_le_of_lt safe,StateT.run_bind,M.read own hx,pop_ok,
    ones_pad _ _ (capacity n lg),run],v,post⟩

theorem ctz (core : cor.val = Battery.ctz ◃ .atom n ◃ e ◃ ctx) :
    Equivalent R s (unaryJet R (u3qc_ctz R mint lg) cor) rs cor.val Battery.ctz := by
  refine unaryJet_eq M.toLaws own live core _ fun x hx vx => ?_
  obtain ⟨_,rfl⟩ := atom vx
  by_cases z : n = 0
  · subst n
    exact agree ⟨nul,s,by simp [u3qc_ctz,StateT.run_bind,M.read own hx],rfl,own.nul⟩
      (.yes (.same .const (.axis rfl)) .const)
  obtain ⟨i,le,first⟩ := first_exists n _ (Nat.testBit_log2 z)
  have room := capacity n lg
  have len : blocks 0 n = n.log2+1 := by simp [blocks,z]
  have found := tz_ok n (2^lg) i first (blocks lg n) 0 (by simp) (by rw [Nat.zero_add]; omega)
  obtain ⟨r,t,run,v,post⟩ := M.finish own i
  exact agree ⟨r,t,by simp [u3qc_ctz,StateT.run_bind,M.read own hx,z,Nat.not_le_of_lt words,found,show ¬ i ≥ 2^64 by omega,run],v,post⟩
    (Nock.ctz h arm n i z first)

end Entry
end Jets
