import Jets.MulSyntax
namespace Jets.Fragment.Arith
open C

/-- Two nonoverlapping inputs followed by one product in scratch.
    On VERE64 the inputs stay in the noun heap and the output is a
    separate bare slab. The same ordering check applies to both. -/
def ordered (g : GMP) (order high : Bool) (na nb a b : Nat) :=
  let n := (na+1)/2
  let m := (nb+1)/2
  if order && decide (na < nb) then mpnProduct g high b m a n
  else mpnProduct g high a n b m

def packedMul (g : GMP) (s : Scratch) (u : MulCode) (a b : Nat) : Option Nat := do
  let na := wordCount 5 a
  let nb := wordCount 5 b
  let n := (na+1)/2
  let m := (nb+1)/2
  let len := 2*(n+m)
  guard (s.usable len = true ∧ n+m+(n+m) ≤ len ∧ na+nb ≤ 2*(n+m))
  let x ← s.load na a
  let y ← s.load nb b
  let p ← ordered g u.order32 u.high32 na nb x y
  guard (u.release = true)
  pure (p % W^(na+nb))

def wideMul (g : GMP) (u : MulCode) (a b : Nat) :=
  let n := wordCount 6 a
  let m := wordCount 6 b
  if u.order64 && decide (n < m) then mpnProduct g u.high64 b m a n
  else mpnProduct g u.high64 a n b m

variable {g : GMP} (G : GmpLaws g)
include G

theorem wide_ok (a b : Nat) : wideMul g mulCode a b = some (a*b) := by
  simp only [wideMul,mulCode,Bool.true_and,decide_eq_true_eq]
  split
  · rw [mpn_ok G (count_pos 6 a) (by omega) (bound 6 b) (bound 6 a),Nat.mul_comm]
  · exact mpn_ok G (count_pos 6 b) (by omega) (bound 6 a) (bound 6 b)

theorem packed_ok {a b : Nat} (fit : Fits 5 a b) :
    packedMul g scratch mulCode a b = some (a*b) := by
  have ok := usable fit (Nat.le_refl _)
  have room : wordCount 5 a + wordCount 5 b ≤ 2*(wordCount 6 a + wordCount 6 b) := by
    rw [← half,← half]; omega
  have mul : ordered g true true (wordCount 5 a) (wordCount 5 b) a b = some (a*b) := by
    simp only [ordered,half,Bool.true_and,decide_eq_true_eq]
    split
    · have le : wordCount 6 a ≤ wordCount 6 b := by rw [← half,← half]; omega
      rw [mpn_ok G (count_pos 6 a) le (bound 6 b) (bound 6 a),Nat.mul_comm]
    · have le : wordCount 6 b ≤ wordCount 6 a := by rw [← half,← half]; omega
      exact mpn_ok G (count_pos 6 b) le (bound 6 a) (bound 6 b)
  have fitOut : a*b < W^(wordCount 5 a+wordCount 5 b) := product_bound (bound 5 a) (bound 5 b)
  rw [Nat.two_mul] at ok room
  simp [packedMul,mulCode,half,ok,room,guard,load_ok,mul,Nat.mod_eq_of_lt fitOut,Nat.two_mul] <;> rfl

/-- The bit count uses the tagged handle before the fast path.
    Every indirect handle has its top bit set. In a product that
    passes the bit test the only possible indirect case multiplies
    by zero, so the low 64 bits are independent of the address. -/
def rawBits (a i : Nat) := if i = 0 then bits a else 64

def raw (a i : Nat) := if i = 0 then a else 2^63 + i % 2^63

omit G in
theorem fast64 {a i b j : Nat} (test : rawBits a i + rawBits b j ≤ 64) :
    raw a i * raw b j % L = a*b ∧ bits (a*b) ≤ rawBits a i + rawBits b j := by
  have zero (x : Nat) (h : bits x = 0) : x = 0 := by
    have := (bits_le x 0).mp (Nat.le_of_eq h)
    simp at this
    omega
  unfold rawBits raw at *
  split at test <;> split at test
  · rename_i hi hj
    have bound := product_bound ((bits_le a _).mp (Nat.le_refl _)) ((bits_le b _).mp (Nat.le_refl _))
    have fit : a*b < L := Nat.lt_of_lt_of_le bound (Nat.pow_le_pow_right (by decide) test)
    simp [hi,hj,Nat.mod_eq_of_lt fit,(bits_le _ _).mpr bound]
  · rename_i hi hj
    simp [hi,hj,zero a (by omega),bits,blocks]
  · rename_i hi hj
    simp [hi,hj,zero b (by omega),bits,blocks]
  · omega

def product (g : GMP) (s : Scratch) (u : MulCode) (lg a i b j : Nat) : Option Nat :=
  if lg = 5 then
    if i = 0 ∧ j = 0 then some ((a*b)%L)
    else if a = 0 ∨ b = 0 then some 0
    else if j = 0 then mulWord u.last b (wordCount 5 a) a 0
    else if i = 0 then mulWord u.last a (wordCount 5 b) b 0
    else packedMul g s u a b
  else
    let k := rawBits a i + rawBits b j
    if k ≤ 64 then
      let p := raw a i * raw b j % L
      if u.retry && decide (1 < k - bits p) then wideMul g u a b else some p
    else if a = 0 ∨ b = 0 then some 0 else wideMul g u a b

theorem product_ok {lg a i b j : Nat} (arch : Arch lg) (ca : Canon lg a i) (cb : Canon lg b j)
    (fit : Fits lg a b) : product g scratch mulCode lg a i b j = some (a*b) := by
  rcases arch with rfl | rfl
  · have x (h : i = 0) : a < 4294967296 := Nat.lt_of_lt_of_le (ca.mp h) (by decide)
    have y (h : j = 0) : b < 4294967296 := Nat.lt_of_lt_of_le (cb.mp h) (by decide)
    rw [product,ite_eq_left rfl]
    split
    · rename_i h
      have small := Nat.mul_lt_mul_of_lt_of_lt (x h.1) (y h.2)
      exact congrArg some (Nat.mod_eq_of_lt (show a*b < L from small))
    split
    · rcases ‹a = 0 ∨ b = 0› with rfl | rfl <;> simp
    split
    · exact mulWord_ok (y ‹_›) _ _ 0 (bound 5 a) (by decide)
    split
    · rw [Nat.mul_comm]; exact mulWord_ok (x ‹_›) _ _ 0 (bound 5 b) (by decide)
    exact packed_ok G fit
  · simp only [product,show (6 : Nat) ≠ 5 by decide,ite_false]
    split
    · rename_i test
      rw [(fast64 test).1,wide_ok G]
      simp
    split
    · rcases ‹a = 0 ∨ b = 0› with rfl | rfl <;> simp
    exact wide_ok G _ _

def runMul {H : Type} (mint : Mint H) (g : GMP) (s : Scratch) (u : MulCode) (lg : Nat) :
    Binary H := fun a i b j =>
  if lg ≠ 5 ∧ 64 < rawBits a i + rawBits b j ∧ (a = 0 ∨ b = 0) ∨
      lg = 5 ∧ ¬(i = 0 ∧ j = 0) ∧ (a = 0 ∨ b = 0) then pure nul
  else finalize mint (product g s u lg a i b j)

theorem mul_correct {H : Type} {R : Runtime H} {mint : Mint H} {lg a i b j : Nat} {ctx : Noun}
    (M : AtomLaws R mint) (arch : Arch lg) (ca : Canon lg a i) (cb : Canon lg b j)
    (fit : Fits lg a b) (h : Nock.HasAdd ctx) :
    mulCode.print = mulFile ∧ scratch.print = limbsFile ∧
    Verified R mulCode.abi (runMul mint g scratch mulCode lg) a i b j Battery.mul ctx := by
  refine ⟨exact_mul,exact_limbs, verify M.toLaws (Nock.mul h a b) ?_⟩
  intro s rs own _ _
  unfold runMul
  split
  · have z : a = 0 ∨ b = 0 := by grind
    rcases z with rfl | rfl <;> simp only [Nat.zero_mul,Nat.mul_zero] <;> exact immediate own 0
  rw [product_ok G arch ca cb fit]
  exact M.finish own _

end Jets.Fragment.Arith
