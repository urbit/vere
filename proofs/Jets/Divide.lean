import Jets.DivSyntax
namespace Jets.Fragment.Arith
open C

/-- Equal lengths. Visit the highest remaining word and stop at the
    first mismatch. The unvisited suffix below it can no longer matter. -/
def compareHigh (rev : Bool) (B a b : Nat) : Nat → Bool
  | 0 => false
  | n+1 =>
    let x := a / B^n % B
    let y := b / B^n % B
    if x = y then compareHigh rev B a b n
    else if rev then decide (y < x) else decide (x < y)

theorem compareHigh_ok {B a b : Nat} (n : Nat) (equal : a/B^n = b/B^n) :
    compareHigh false B a b n = decide (a < b) := by
  induction n with
  | zero =>
    simp at equal
    simp [compareHigh,equal]
  | succ n ih =>
    rw [Nat.pow_succ,← Nat.div_div_eq_div_mul,← Nat.div_div_eq_div_mul] at equal
    have x := Nat.mod_add_div (a/B^n) B
    have y := Nat.mod_add_div (b/B^n) B
    rw [equal] at x
    rw [compareHigh]
    dsimp only
    split
    · exact ih (by omega)
    · rcases Nat.lt_or_gt_of_ne ‹_› with lt | gt
      · have h := Nat.lt_of_div_lt_div (show a/B^n < b/B^n by omega)
        simp [h,lt]
      · have h := Nat.lt_of_div_lt_div (show b/B^n < a/B^n by omega)
        simp [Nat.not_lt.mpr (Nat.le_of_lt h),Nat.not_lt.mpr (Nat.le_of_lt gt)]

def less (u : DivideCode) (lg a b : Nat) :=
  let n := wordCount lg a
  let m := wordCount lg b
  if n = m then compareHigh u.reverse (base lg) a b n else decide (n < m)

theorem less_ok (lg a b : Nat) : less divideCode lg a b = decide (a < b) := by
  unfold less
  dsimp only
  split
  · rename_i e
    apply compareHigh_ok
    rw [Nat.div_eq_of_lt (bound lg a),e,Nat.div_eq_of_lt (bound lg b)]
  · apply decide_eq_decide.mpr
    constructor
    · intro h
      exact Nat.lt_of_not_ge fun ge => Nat.not_lt_of_ge (count_mono lg ge) h
    · intro h
      have := count_mono lg (Nat.le_of_lt h)
      omega

def pick (q : Bool) (a b : Nat) := if q then a/b else a%b

/-- The remainder-only 32-bit loop projects away the ghost quotient.
    No quotient slab is allocated on that path. -/
def shortDiv (g : GMP) (q : Bool) (lg a d : Nat) : Option Nat := do
  let n := wordCount lg a
  if lg = 5 then
    let (x,y) ← divWord W d n a
    pure (if q then x else y)
  else if q then pure (g.divrem1 a n d).1 else pure (g.mod1 a n d)

variable {g : GMP} (G : GmpLaws g)
include G
theorem short_ok (q : Bool) {lg a b : Nat} (arch : Arch lg)
    (one : wordCount lg b = 1) (pos : 0 < b) :
    shortDiv g q lg a b = some (pick q a b) := by
  have small := bound lg b
  rw [one,Nat.pow_one] at small
  rcases arch with rfl | rfl
  · simp [shortDiv,divWord_ok (B := W) (by decide) pos small _ _ (bound 5 a),pick]
  · have h : b < L := small
    cases q <;> simp [shortDiv,pick,G.divrem1 (count_pos 6 a) (bound 6 a) pos h,
      G.mod1 (count_pos 6 a) (bound 6 a) pos h]

/-- On VERE64 both output slabs are allocated. A successful branch
    mints exactly one and must free the other. On 32-bit Vere the
    packed views occur in order A, B, Q, R in one scratch allocation. -/
def longDiv (g : GMP) (s : Scratch) (u : DivideCode) (q : Bool) (lg a b : Nat) :
    Option Nat := do
  let na := wordCount lg a
  let nb := wordCount lg b
  if lg = 5 then
    let n := (na+1)/2
    let m := (nb+1)/2
    let len := n-m+1
    let slots := n+m+len+m
    guard (s.usable slots = true ∧ 0 < m ∧ m ≤ n ∧ na-nb+1 ≤ 2*len ∧ nb ≤ 2*m)
    let x ← s.load na a
    let y ← s.load nb b
    let (quot,rem) := g.tdiv x n y m
    guard (u.release = true)
    pure (if q then quot else rem)
  else
    guard (0 < nb ∧ nb ≤ na ∧ u.extra = true)
    let (quot,rem) := g.tdiv a na b nb
    if q then
      guard (u.freeR = true)
      pure quot
    else
      guard (u.freeQ = true)
      pure rem

theorem long_ok (q : Bool) {lg a b : Nat} (arch : Arch lg) (fit : Fits lg a b)
    (pos : 0 < b) (ge : b ≤ a) :
    longDiv g scratch divideCode q lg a b = some (pick q a b) := by
  have ord := count_mono 6 ge
  have nonzero := count_pos 6 b
  have div := G.tdiv nonzero ord (bound 6 a) (bound 6 b) (normal (lg := 6) pos)
  rcases arch with rfl | rfl
  · let n := wordCount 6 a
    let m := wordCount 6 b
    have space := usable fit (show n+m+(n-m+1)+m ≤ 2*(n+m) by omega)
    have qsize : wordCount 5 a-wordCount 5 b+1 ≤ 2*(wordCount 6 a-wordCount 6 b+1) := by
      rw [← half,← half]; omega
    have rsize : wordCount 5 b ≤ 2*wordCount 6 b := by rw [← half]; omega
    unfold n m at space
    simp [longDiv,divideCode,half,space,ord,nonzero,qsize,rsize,guard,load_ok,div,pick]
  · cases q <;> simp [longDiv,divideCode,ord,nonzero,guard,div,pick]

/-- Both GMP limb capacities and the shorter mint views are sufficient.
    In particular all discarded high half-limbs are zero. -/
theorem tdiv_fits {a b : Nat} (pos : 0 < b) (ge : b ≤ a) (lg : Nat) :
    let out := g.tdiv a (wordCount 6 a) b (wordCount 6 b)
    out.1 < base lg ^ (wordCount lg a - wordCount lg b + 1) ∧
    out.2 < base lg ^ wordCount lg b := by
  rw [G.tdiv (count_pos 6 b) (count_mono 6 ge) (bound 6 a) (bound 6 b) (normal (lg := 6) pos)]
  exact ⟨quotient_bound (lg := lg) pos ge,Nat.lt_trans (Nat.mod_lt _ pos) (bound lg b)⟩

end Jets.Fragment.Arith
