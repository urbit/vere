import Jets.Order

/-! Refinement of the u3r_comp algorithm in pkg/noun/retrieve.c.
    Lists are in the order the C loop *visits* limbs, high to low. -/
namespace Jets.Words

def value (base : Nat) : List Nat → Nat
  | [] => 0
  | x :: xs => x * base ^ xs.length + value base xs

def bounded (base : Nat) (xs : List Nat) := ∀ x ∈ xs, x < base

def normal (base : Nat) (xs : List Nat) :=
  bounded base xs ∧ ∀ x rest, xs = x :: rest → x ≠ 0

private theorem upper {base : Nat} {xs : List Nat} (h : bounded base xs) :
    value base xs < base ^ xs.length := by
  induction xs with
  | nil => simp [value]
  | cons x xs ih =>
    have small := h x (.head _)
    have tail := ih (fun w hw => h w (.tail _ hw))
    have bound := Nat.mul_le_mul_right (base ^ xs.length) small
    rw [Nat.succ_mul] at bound
    rw [value, List.length_cons, Nat.pow_succ, Nat.mul_comm _ base]
    omega

private theorem shorter {base : Nat} {xs ys : List Nat} (pos : 0 < base)
    (x : bounded base xs) (y : normal base ys) (h : xs.length < ys.length) :
    value base xs < value base ys := by
  cases ys with
  | nil => cases h
  | cons a ys =>
    have nz := y.2 a ys rfl
    have ge := Nat.mul_le_mul_right (base ^ ys.length) (show 1 ≤ a by omega)
    rw [Nat.one_mul] at ge
    have := Nat.pow_le_pow_right pos (show xs.length ≤ ys.length from Nat.le_of_lt_succ h)
    have := upper x
    rw [value]
    omega

def scan : List Nat → List Nat → Int
  | a :: xs, b :: ys => if a ≠ b then comp a b else scan xs ys
  | _, _ => 0

private theorem scan_eq {base : Nat} {xs ys : List Nat} (x : bounded base xs)
    (y : bounded base ys) (len : xs.length = ys.length) :
    scan xs ys = comp (value base xs) (value base ys) := by
  induction xs generalizing ys with
  | nil => cases ys <;> simp_all [scan, value, comp]
  | cons a xs ih =>
    cases ys with
    | nil => cases len
    | cons b ys =>
      have tx : bounded base xs := fun w hw => x w (.tail _ hw)
      have ty : bounded base ys := fun w hw => y w (.tail _ hw)
      have ex := upper tx
      have ey := upper ty
      have e := Nat.succ.inj len
      rw [e] at ex
      rw [scan, value, value, e]
      split
      · have ab := fun (h : a < b) => Nat.mul_le_mul_right (base ^ ys.length) h
        have ba := fun (h : b < a) => Nat.mul_le_mul_right (base ^ ys.length) h
        rcases Nat.lt_trichotomy a b with lt | eq | gt
        · have z := ab lt
          rw [Nat.succ_mul] at z
          unfold comp
          grind
        · contradiction
        · have z := ba gt
          rw [Nat.succ_mul] at z
          unfold comp
          grind
      · rw [ih tx ty e]
        unfold comp
        grind

/-- tag is the top-bit threshold, 2^31 or 2^63. Raw is the actual
    tagged word. The fields below express the canonical atom invariant. -/
structure Atom (tag : Nat) where
  raw : Nat
  limbs : List Nat
  canonical : tag ≤ raw → normal (2*tag) limbs
  large : tag ≤ raw → tag ≤ value (2*tag) limbs

def Atom.val {tag : Nat} (x : Atom tag) :=
  if x.raw < tag then x.raw else value (2*tag) x.limbs

def compare {tag : Nat} (x y : Atom tag) : Int :=
  if x.raw < tag ∨ y.raw < tag then comp x.raw y.raw
  else if x.raw = y.raw then 0
  else if x.limbs.length ≠ y.limbs.length then comp x.limbs.length y.limbs.length
  else scan x.limbs y.limbs

theorem correct {tag : Nat} (pos : 0 < tag) (x y : Atom tag)
    (alias : x.raw = y.raw → x.val = y.val) : compare x y = comp x.val y.val := by
  unfold compare
  split
  · have := x.large
    have := y.large
    unfold comp Atom.val
    grind
  split
  · rename_i e
    rw [alias e]
    simp [comp]
  rename_i indirect _
  have hx : tag ≤ x.raw := by omega
  have hy : tag ≤ y.raw := by omega
  have nx := x.canonical hx
  have ny := y.canonical hy
  simp only [Atom.val, ite_eq_right (Nat.not_lt.mpr hx), ite_eq_right (Nat.not_lt.mpr hy)]
  rcases Nat.lt_trichotomy x.limbs.length y.limbs.length with lt | eq | gt
  · have := shorter (by omega) nx.1 ny lt
    unfold comp
    grind
  · simp [eq, scan_eq nx.1 ny.1 eq]
  · have := shorter (by omega) ny.1 nx gt
    unfold comp
    grind

end Jets.Words
