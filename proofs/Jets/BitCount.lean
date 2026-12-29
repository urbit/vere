import Jets.PackNock
namespace Jets

def ones (n : Nat) : Nat → Nat
  | 0 => 0
  | k+1 => ones n k + (n.testBit k).toNat

def chunk (n start w : Nat) := n / 2^start % 2^w

theorem chunk_bit (n start w i : Nat) (lt : i < w) :
    (chunk n start w).testBit i = n.testBit (start+i) := by
  simp [chunk,Nat.testBit_mod_two_pow,Nat.testBit_div_two_pow,lt,Nat.add_comm]

theorem chunk_ones (n start w k : Nat) (le : k ≤ w) :
    ones n start + ones (chunk n start w) k = ones n (start+k) := by
  induction k with
  | zero => rfl
  | succ k ih =>
    rw [ones, ← Nat.add_assoc,ih (by omega),chunk_bit _ _ _ _ le,
      ← Nat.add_assoc,ones]

theorem ones_bound (n k : Nat) : ones n k ≤ k := by
  induction k with
  | zero => exact Nat.le_refl _
  | succ k ih =>
    rw [ones]
    cases n.testBit k <;> simp <;> omega

theorem ones_pad (n k : Nat) (le : blocks 0 n ≤ k) :
    ones n k = ones n (blocks 0 n) := by
  induction k with
  | zero => rw [show blocks 0 n = 0 by omega]
  | succ k ih =>
    by_cases eq : blocks 0 n = k+1
    · rw [eq]
    have fit := (blocks_le 0 n k).mp (by omega)
    simp [scale] at fit
    rw [ones, Nat.testBit_lt_two_pow fit,ih (by omega)]
    rfl

def First (n i : Nat) := n.testBit i = true ∧ ∀ j, j < i → n.testBit j = false

theorem first_exists (n k : Nat) (bit : n.testBit k = true) : ∃ i, i ≤ k ∧ First n i := by
  induction k using Nat.strongRecOn with
  | ind k ih =>
    by_cases h : ∀ i, i < k → n.testBit i = false
    · exact ⟨k,Nat.le_refl _,bit,h⟩
    have ex : ∃ i, i < k ∧ n.testBit i = true := by
      apply Classical.byContradiction
      intro no
      apply h
      intro i lt
      cases e : n.testBit i with
      | false => rfl
      | true => exact False.elim (no ⟨i,lt,e⟩)
    obtain ⟨j,lt,yes⟩ := ex
    obtain ⟨i,le,first⟩ := ih j lt yes
    exact ⟨i,by omega,first⟩

namespace C

def popLoop (n w : Nat) : Nat → Nat
  | 0 => 0
  | i+1 => popLoop n w i + ones (chunk n (w*i) w) w

theorem pop_ok (n w i : Nat) : popLoop n w i = ones n (w*i) := by
  induction i with
  | zero => simp [popLoop,ones]
  | succ i ih =>
    rw [popLoop, ih,Nat.mul_succ,chunk_ones _ _ _ _ (Nat.le_refl _)]

/-- First set bit of one machine word. -/
def ctzWord (n : Nat) : Nat → Nat
  | 0 => 0
  | i+1 => if n.testBit 0 then 0 else 1 + ctzWord (n/2) i

theorem ctz_word (n i w : Nat) (first : First n i) (lt : i < w) :
    ctzWord n w = i := by
  induction i generalizing n w with
  | zero =>
    cases w with
    | zero => omega
    | succ => simp [ctzWord,first.1]
  | succ i ih =>
    cases w with
    | zero => omega
    | succ w =>
      have bit (j : Nat) : (n/2).testBit j = n.testBit (j+1) := Nat.testBit_div_two_pow (n:=1) n j
      have step : First (n/2) i :=
        ⟨by rw [bit,first.1], fun j h => by rw [bit,first.2 _ (by omega)]⟩
      simp [ctzWord,first.2 0 (by omega),ih _ w step (by omega),Nat.add_comm]

def tzLoop (n w : Nat) : Nat → Nat → Option Nat
  | 0, _ => none
  | fuel+1, i =>
    let word := chunk n (w*i) w
    if word = 0 then tzLoop n w fuel (i+1)
    else some (w*i + ctzWord word w)

theorem tz_ok (n w k : Nat) (first : First n k) (fuel i : Nat)
    (lo : w*i ≤ k) (hi : k < w*(i+fuel)) : tzLoop n w fuel i = some k := by
  induction fuel generalizing i with
  | zero => simp at hi; omega
  | succ fuel ih =>
    rw [tzLoop]
    by_cases inWord : k < w*i+w
    · have first' : First (chunk n (w*i) w) (k-w*i) := by
        constructor
        · rw [chunk_bit _ _ _ _ (by omega),Nat.add_sub_of_le lo,first.1]
        · intro j lt
          rw [chunk_bit _ _ _ _ (by omega),first.2 _ (by omega)]
      have nz : chunk n (w*i) w ≠ 0 := by
        intro z
        have hit := first'.1
        simp [z] at hit
      simp [nz,ctz_word _ _ _ first' (show k-w*i < w by omega),Nat.add_sub_of_le lo]
    have z : chunk n (w*i) w = 0 := by
      apply Nat.eq_of_testBit_eq
      intro j
      by_cases lt : j < w
      · simp [chunk_bit _ _ _ _ lt,first.2 (w*i+j) (by omega)]
      simp [chunk,Nat.testBit_mod_two_pow,lt]
    simp [z,ih (i+1) (by rw [Nat.mul_succ];omega) (by rw [show i+1+fuel = i+(fuel+1) by omega];exact hi)]

end C
end Jets
