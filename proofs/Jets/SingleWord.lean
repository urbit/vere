import Jets.Limbs

namespace Jets.Fragment.Arith

local notation "B32" => 4294967296
local notation "B64" => 18446744073709551616

/-- 32-bit _mul_word writes low to high, including the last carry
    in the extra word of the bare slab. -/
def mulWord (high : Bool) (d : Nat) : Nat → Nat → Nat → Option Nat
  | 0, _, c => if high ∧ c < B32 then some c else none
  | n+1, a, c => do
    let p := (a%B32)*d+c
    guard (p < B64)
    let rest ← mulWord high d n (a/B32) (p/B32)
    pure (p%B32 + B32*rest)

theorem mulWord_ok {d : Nat} (small : d < B32) (n a c : Nat) (fit : a < B32^n) (carry : c < B32) :
    mulWord true d n a c = some (a*d+c) := by
  induction n generalizing a c with
  | zero =>
    rw [Nat.pow_zero] at fit
    simp [mulWord,carry,show a = 0 by omega]
  | succ n ih =>
    let p := a%B32*d+c
    have bound := Nat.mul_le_mul_right d (show a%B32 ≤ B32-1 by omega)
    have wide : p < B64 := by unfold p; omega
    rw [Nat.pow_succ] at fit
    have next := ih (a/B32) (p/B32) ((Nat.div_lt_iff_lt_mul (by decide)).mpr fit) (by omega)
    have eq : p%B32 + B32*(a/B32*d+p/B32) = a*d+c := by
      rw [Nat.mul_add, ← Nat.mul_assoc B32 (a/B32)]
      have h := congrArg (fun x => x*d) (Nat.mod_add_div a B32)
      rw [Nat.add_mul] at h
      have s := Nat.mod_add_div p B32
      unfold p at *
      omega
    unfold p at next wide eq
    simp [mulWord,guard,wide,next,eq]

/-- Process the higher words first. The induction result supplies
    the remainder just before the next descending iteration. -/
def divWord (B d : Nat) : Nat → Nat → Option (Nat × Nat)
  | 0, _ => some (0,0)
  | n+1, a => do
    let (q,r) ← divWord B d n (a/B)
    let cur := r*B + a%B
    guard (cur < B*B ∧ cur/d < B)
    pure (q*B + cur/d,cur%d)

theorem divWord_ok {B d : Nat} (bp : 0 < B) (pos : 0 < d) (small : d < B) (n a : Nat) (fit : a < B^n) :
    divWord B d n a = some (a/d,a%d) := by
  induction n generalizing a with
  | zero =>
    rw [Nat.pow_zero] at fit
    simp [divWord,show a = 0 by omega]
  | succ n ih =>
    rw [Nat.pow_succ] at fit
    let r := a/B%d
    let cur := r*B+a%B
    have rem : r < d := Nat.mod_lt _ pos
    have lo : cur < B*d := by
      rw [Nat.mul_comm B d]
      have z := Nat.mul_le_mul_right B rem
      rw [Nat.succ_mul] at z
      have := Nat.mod_lt a bp
      unfold cur
      omega
    have wide : cur < B*B := Nat.lt_of_lt_of_le lo (Nat.mul_le_mul_left B (Nat.le_of_lt small))
    have room := (Nat.div_lt_iff_lt_mul pos).mpr lo
    have eq : a/d = a/B/d*B + cur/d ∧ a%d = cur%d := by
      apply (Nat.div_mod_unique pos).mpr
      refine ⟨?_,Nat.mod_lt _ pos⟩
      rw [Nat.mul_add,← Nat.mul_assoc d (a/B/d)]
      have one : r+d*(a/B/d) = a/B := Nat.mod_add_div _ _
      have two := Nat.mod_add_div cur d
      rw [Nat.add_left_comm, two]
      unfold cur
      rw [Nat.add_comm (r*B), Nat.add_left_comm, ← Nat.add_mul,
        Nat.add_comm (d * _), one, Nat.mul_comm (a/B), Nat.mod_add_div]
    have next := ih (a/B) ((Nat.div_lt_iff_lt_mul bp).mpr fit)
    rw [divWord,next,eq.1,eq.2]
    simp only [Option.bind_eq_bind, Option.bind_some]
    have ok : (guard (cur < B*B ∧ cur/d < B) : Option Unit) = some () := by
      simp [guard,wide,room]
    unfold cur r at ok
    rw [ok]
    unfold cur r
    simp only [Option.bind_some,Option.pure_def]

end Jets.Fragment.Arith
