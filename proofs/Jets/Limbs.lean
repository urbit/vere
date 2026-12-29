import Jets.ArithInterface
namespace Jets.Fragment.Arith
open C

abbrev L := 2^64
abbrev W := 2^32

/-- Read-only inputs and separate fresh outputs. The low output and
    returned carry of mul_1 are distinct. Q and R have separate views.
    Only the numerical behavior of GMP on admissible calls is assumed. -/
structure GMP where
  mul1 : Nat → Nat → Nat → Nat × Nat
  mul : Nat → Nat → Nat → Nat → Nat
  divrem1 : Nat → Nat → Nat → Nat × Nat
  mod1 : Nat → Nat → Nat → Nat
  tdiv : Nat → Nat → Nat → Nat → Nat × Nat

structure GmpLaws (g : GMP) : Prop where
  mul1 : ∀ {a n d}, 0 < n → a < L^n → d < L →
    g.mul1 a n d = (a*d % L^n, a*d / L^n)
  mul : ∀ {a n b m}, 0 < m → m ≤ n → a < L^n → b < L^m → g.mul a n b m = a*b
  divrem1 : ∀ {a n d}, 0 < n → a < L^n → 0 < d → d < L →
    g.divrem1 a n d = (a/d,a%d)
  mod1 : ∀ {a n d}, 0 < n → a < L^n → 0 < d → d < L →
    g.mod1 a n d = a%d
  tdiv : ∀ {a n b m}, 0 < m → m ≤ n → a < L^n → b < L^m → L^(m-1) ≤ b →
    g.tdiv a n b m = (a/b,a%b)

theorem count_pos (lg a : Nat) : 0 < wordCount lg a := Nat.le_max_left _ _

theorem normal {lg b : Nat} (pos : 0 < b) : base lg ^ (wordCount lg b - 1) ≤ b := by
  apply Decidable.byContradiction
  intro h
  rw [base, ← Nat.pow_mul] at h
  have z := (blocks_le lg b (wordCount lg b - 1)).mpr (Nat.lt_of_not_ge h)
  have nz : 0 < blocks lg b := by simp [blocks,Nat.ne_of_gt pos]
  unfold wordCount at *
  omega

theorem product_bound {B a b n m : Nat} (x : a < B^n) (y : b < B^m) :
    a*b < B^(n+m) := by
  rw [Nat.pow_add]
  exact Nat.mul_lt_mul_of_lt_of_lt x y

theorem quotient_bound {lg a b : Nat} (pos : 0 < b) (ge : b ≤ a) :
    a/b < base lg ^ (wordCount lg a - wordCount lg b + 1) := by
  have h := count_mono lg ge
  have p := count_pos lg b
  rw [Nat.div_lt_iff_lt_mul pos]
  refine Nat.lt_of_lt_of_le (bound lg a) ?_
  have le := Nat.mul_le_mul_left (base lg ^ (wordCount lg a - wordCount lg b + 1))
    (normal (lg := lg) pos)
  rw [← Nat.pow_add, show wordCount lg a - wordCount lg b + 1 + (wordCount lg b - 1) =
    wordCount lg a by omega] at le
  exact le

theorem half (a : Nat) : (wordCount 5 a + 1)/2 = wordCount 6 a := by
  unfold wordCount blocks
  split <;> omega

/-- Each scratch allocation has a private address space. The slices
    start at successive prefix sums. No empty input is loaded. -/
structure Scratch where
  localSize : Nat
  pad : Bool
  clear : Bool
  release : Bool

def scratch : Scratch := ⟨96,true,true,true⟩

def Scratch.usable (u : Scratch) (len : Nat) : Bool :=
  if len ≤ u.localSize then true
  else u.pad && u.release && decide (2*len+1 < W)

def Scratch.load (u : Scratch) (words x : Nat) : Option Nat := do
  let limbs := (words+1)/2
  guard (0 < limbs ∧ words ≤ 2*limbs ∧ (words = 2*limbs ∨ u.clear = true))
  pure (x % W^words)

theorem load_ok (a : Nat) : scratch.load (wordCount 5 a) a = some a := by
  have pos := count_pos 5 a
  have fit : a < W ^ wordCount 5 a := bound 5 a
  simp [Scratch.load,scratch,guard,Nat.mod_eq_of_lt fit,
    show 0 < (wordCount 5 a+1)/2 by omega,
    show wordCount 5 a ≤ 2*((wordCount 5 a+1)/2) by omega]

/-- All input and output lengths, converted byte counts and aligned
    scratch sizes must be representable. This conservative bound also
    leaves room for the extra word used by the 32-bit road allocator. -/
def Fits (lg a b : Nat) := 8*(wordCount lg a + wordCount lg b + 2) < base lg

theorem usable {a b len : Nat} (fit : Fits 5 a b)
    (size : len ≤ 2*(wordCount 6 a + wordCount 6 b)) :
    scratch.usable len = true := by
  have lim : 8*(wordCount 5 a + wordCount 5 b + 2) < W := fit
  rw [← half,← half] at size
  simp [Scratch.usable,scratch,show 2*len+1 < W by omega]

/-- A fresh result slab with n+m initialized limbs. For mul_1,
    l[n] receives the returned high limb before minting. -/
def mpnProduct (g : GMP) (high : Bool) (a n b m : Nat) : Option Nat := do
  guard (0 < m ∧ m ≤ n)
  if m = 1 then
    let (lo,c) := g.mul1 a n b
    guard (high = true ∧ c < L)
    pure (lo + L^n*c)
  else pure (g.mul a n b m)

theorem mpn_ok {g : GMP} (G : GmpLaws g) {a n b m : Nat}
    (pos : 0 < m) (ord : m ≤ n) (x : a < L^n) (y : b < L^m) :
    mpnProduct g true a n b m = some (a*b) := by
  by_cases h : m = 1
  · subst m
    have z := product_bound x y
    rw [Nat.pow_succ,Nat.mul_comm (L^n) L] at z
    have carry := (Nat.div_lt_iff_lt_mul (show 0 < L^n from Nat.pow_pos (by decide))).mpr z
    rw [Nat.pow_one] at y
    simp [mpnProduct,guard,ord,G.mul1 (by omega) x y,carry,Nat.mod_add_div]
  · simp [mpnProduct,guard,pos,ord,h,G.mul pos ord x y]

end Jets.Fragment.Arith
