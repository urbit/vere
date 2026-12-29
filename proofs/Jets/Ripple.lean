import Jets.BitWords

namespace Jets.Fragment.Arith
open C

/-- Word views use their numerical contents and remaining length.
    Reading the low word and shifting the view correspond to buf[i]
    and i++. The output slab is fresh, disjoint and zero initialized. -/
def base (lg : Nat) := 2^(2^lg)
def Arch (lg : Nat) := lg = 5 ∨ lg = 6

theorem bound (lg a : Nat) : a < base lg ^ wordCount lg a := by
  rw [base, ← Nat.pow_mul]
  exact (blocks_le _ _ _).mp (Nat.le_max_right _ _)

theorem count_mono (lg : Nat) {a b : Nat} (h : a ≤ b) : wordCount lg a ≤ wordCount lg b := by
  have z := Nat.lt_of_le_of_lt h (bound lg b)
  rw [base, ← Nat.pow_mul] at z
  have := (blocks_le lg a (wordCount lg b)).mpr z
  unfold wordCount at *
  omega

/-- The paired loop and the propagation loop differ only in the
    second addend. No read is performed from an exhausted view.
    The branch with no carry copies the untouched suffix. -/
def addWords (B : Nat) (copy : Bool) : Nat → Nat → Nat → Nat → Nat → Nat → Option Nat
  | 0, 0, room, _, _, c => if c = 0 then some 0 else if room > 0 then some 1 else none
  | 0, _+1, _, _, _, _ | _+1, _, 0, _, _, _ => none
  | n+1, m, room+1, a, b, c => do
    if m = 0 ∧ c = 0 then
      if copy ∧ n ≤ room then some (a % B^(n+1)) else none
    else
      let s := a%B + (if m = 0 then 0 else b%B) + c
      let high ← addWords B copy n (m-1) room (a/B) (b/B) (s/B)
      pure (s%B + B*high)

def subWords (B : Nat) (copy : Bool) : Nat → Nat → Nat → Nat → Nat → Option Nat
  | 0, 0, _, _, c => if c = 0 then some 0 else none
  | 0, _+1, _, _, _ => none
  | n+1, m, a, b, c => do
    if m = 0 ∧ c = 0 then
      if copy then some (a % B^(n+1)) else none
    else
      let y := (if m = 0 then 0 else b%B) + c
      let high ← subWords B copy n (m-1) (a/B) (b/B) (if a%B < y then 1 else 0)
      pure ((a%B + B - y)%B + B*high)

private theorem shrink {B b m : Nat} (pos : 0 < B) (fit : b < B^m) :
    b/B < B^(m-1) ∧ (if m = 0 then 0 else b%B) = b%B := by
  cases m with
  | zero =>
    simp at fit
    have : b = 0 := by omega
    simp [this]
  | succ m =>
    rw [Nat.pow_succ] at fit
    exact ⟨(Nat.div_lt_iff_lt_mul pos).mpr fit, ite_eq_right (by omega)⟩

private theorem plusDigit {B : Nat} (arch : B = 2^32 ∨ B = 2^64)
    (a b c : Nat) (hc : c ≤ 1) :
    (a%B + b%B + c)/B ≤ 1 ∧
    (a%B + b%B + c)%B + B*(a/B + b/B + (a%B + b%B + c)/B) = a+b+c := by
  rcases arch with rfl | rfl <;> omega

private theorem minusDigit {B : Nat} (arch : B = 2^32 ∨ B = 2^64)
    (a b c : Nat) (hc : c ≤ 1) (le : b+c ≤ a) :
    let borrow := if a%B < b%B+c then 1 else 0
    b/B + borrow ≤ a/B ∧
    (a%B + B - (b%B+c))%B + B*(a/B - (b/B + borrow)) = a-(b+c) := by
  dsimp
  rcases arch with rfl | rfl <;> split <;> omega

theorem addWords_ok {B : Nat} (arch : B = 2^32 ∨ B = 2^64)
    (n m room a b c : Nat) (le : m ≤ n) (space : n ≤ room)
    (ha : a < B^n) (hb : b < B^m) (hc : c ≤ 1) (fits : a+b+c < B^room) :
    addWords B true n m room a b c = some (a+b+c) := by
  have pos : 0 < B := by omega
  induction n generalizing m room a b c with
  | zero =>
    have : m = 0 := by omega
    subst m
    simp at ha hb
    rw [addWords]
    cases room <;> simp_all <;> split <;> simp_all <;> omega
  | succ n ih =>
    cases room with
    | zero => omega
    | succ room =>
      rw [addWords]
      split
      · obtain ⟨rfl,rfl⟩ := ‹m = 0 ∧ c = 0›
        simp at hb
        simp [show b = 0 by omega, show n ≤ room by omega,Nat.mod_eq_of_lt ha]
      · obtain ⟨small,eq⟩ := shrink pos hb
        obtain ⟨carry,digit⟩ := plusDigit arch a b c hc
        have high := (shrink pos ha).1
        rw [Nat.pow_succ, Nat.mul_comm] at fits
        have next : a/B + b/B + (a%B + b%B + c)/B < B^room := by
          exact Nat.lt_of_mul_lt_mul_left (Nat.lt_of_le_of_lt (by omega) fits)
        simp only [eq, ih _ _ _ _ _ (by omega) (by omega) high small carry next]
        simp [digit]

theorem subWords_ok {B : Nat} (arch : B = 2^32 ∨ B = 2^64)
    (n m a b c : Nat) (le : m ≤ n) (ha : a < B^n) (hb : b < B^m)
    (hc : c ≤ 1) (ok : b+c ≤ a) :
    subWords B true n m a b c = some (a-(b+c)) := by
  have pos : 0 < B := by omega
  induction n generalizing m a b c with
  | zero =>
    have : m = 0 := by omega
    subst m
    simp at ha hb
    simp [subWords, show c = 0 by omega,show a = 0 by omega]
  | succ n ih =>
    rw [subWords]
    split
    · obtain ⟨rfl,rfl⟩ := ‹m = 0 ∧ c = 0›
      simp at hb
      simp [show b = 0 by omega,Nat.mod_eq_of_lt ha]
    · obtain ⟨small,eq⟩ := shrink pos hb
      obtain ⟨next,digit⟩ := minusDigit arch a b c hc ok
      simp only [eq, ih _ _ _ _ (by omega) (shrink pos ha).1 small (by split <;> omega) next]
      simp [digit]

theorem radix {lg : Nat} (arch : Arch lg) : base lg = 2^32 ∨ base lg = 2^64 := by
  rcases arch with rfl | rfl <;> decide

def bits (a : Nat) := blocks 0 a

theorem bits_le (a n : Nat) : bits a ≤ n ↔ a < 2^n := by
  simpa [scale,bits] using blocks_le 0 a n

def sumRoom (lg a b : Nat) := (max (bits a) (bits b) / 2^lg) + 1

theorem room_ok (lg a b : Nat) :
    wordCount lg a ≤ sumRoom lg a b ∧ a+b < base lg ^ sumRoom lg a b := by
  let m := max (bits a) (bits b)
  have x := (bits_le a m).mp (Nat.le_max_left _ _)
  have y := (bits_le b m).mp (Nat.le_max_right _ _)
  have h : m < 2^lg * sumRoom lg a b := by
    rw [Nat.mul_comm, ← Nat.div_lt_iff_lt_mul (Nat.two_pow_pos lg)]
    exact Nat.lt_succ_self _
  have z := Nat.pow_le_pow_right (show 0 < 2 by decide) h
  rw [Nat.pow_succ] at z
  have f : a+b < 2^(2^lg * sumRoom lg a b) := by omega
  have k := (blocks_le lg a _).mpr (Nat.lt_of_le_of_lt (Nat.le_add_right a b) f)
  rw [base, ← Nat.pow_mul]
  have pos : 0 < sumRoom lg a b := Nat.succ_pos _
  exact ⟨by unfold wordCount; omega,f⟩

def addBuffer (lg a b : Nat) (copy : Bool) :=
  let na := wordCount lg a
  let nb := wordCount lg b
  let room := sumRoom lg a b
  if na < nb then addWords (base lg) copy nb na room b a 0
  else addWords (base lg) copy na nb room a b 0

theorem addBuffer_ok {lg : Nat} (arch : Arch lg) (a b : Nat) :
    addBuffer lg a b true = some (a+b) := by
  obtain ⟨cap,fit⟩ := room_ok lg a b
  unfold addBuffer
  dsimp only
  split
  · have cap' : wordCount lg b ≤ sumRoom lg a b := by
      simpa [sumRoom,Nat.max_comm] using (room_ok lg b a).1
    rw [addWords_ok (radix arch) _ _ _ _ _ _ (by omega) cap' (bound lg b) (bound lg a)
      (by decide) (by omega), Nat.add_comm b a, Nat.add_zero]
  · exact addWords_ok (radix arch) _ _ _ _ _ 0 (by omega) cap (bound lg a) (bound lg b)
      (by decide) fit

end Jets.Fragment.Arith
