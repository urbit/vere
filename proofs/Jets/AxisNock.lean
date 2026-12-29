import Jets.Shifts
namespace Jets

/-- Replace the high part of n by a, preserving k low bits. -/
def joinBits (a n k : Nat) := n % 2^k + a * 2^k

theorem join_step (a n k : Nat) :
    joinBits a n (k+1) = n%2 + joinBits a (n/2) k * 2 := by
  unfold joinBits
  rw [Nat.pow_succ, Nat.mul_comm (2^k), Nat.mod_mul, Nat.mul_left_comm a]
  omega

theorem bits_step (n : Nat) (nz : n ≠ 0) :
    blocks 0 n = blocks 0 (n/2) + 1 := blocks_step 0 n nz

theorem bits_two (n : Nat) (h : blocks 0 n = 2) : n = 2 ∨ n = 3 := by
  have lo := mt (blocks_le 0 n 1).mpr (by omega)
  have hi := (blocks_le 0 n 2).mp (by omega)
  change ¬ n < 2 at lo
  change n < 4 at hi
  omega

namespace Nock

structure AxisCtx (ctx : Noun) : Prop where
  mul : HasMul ctx
  dvr : HasDvr ctx
  div : slot 1198 ctx = some Battery.mkDiv
  mod : slot 157 ctx = some Battery.mkMod

variable {ctx : Noun} (h : AxisCtx ctx)
include h

private theorem half (f : Noun) (n : Nat) :
    Eval (f ◃ .atom n ◃ ctx)
      (8 ◃ (9 ◃ 1198 ◃ 0 ◃ 7) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ (0 ◃ 14) ◃ 7 ◃ (0 ◃ 3) ◃ 1 ◃ 2) ◃ 0 ◃ 2)
      (.atom (n/2)) :=
  .push (.call (.axis rfl) h.div
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) .const)) (.axis rfl) rfl)
      rfl (div h.dvr n 2 (by decide)))

set_option maxHeartbeats 800000
theorem cap (k n : Nat) (len : blocks 0 n = k+2) :
    Eval (Battery.cap ◃ .atom n ◃ ctx) Battery.cap (.atom (2+n/2^k%2)) := by
  induction k generalizing n with
  | zero =>
    rcases bits_two n len with rfl | rfl
    · exact .yes (.same .const (.axis rfl)) .const
    · exact .no (.diff .const (.axis rfl) (by decide)) (.yes (.same .const (.axis rfl)) .const)
  | succ k ih =>
    have big := mt (blocks_le 0 n 2).mpr (by omega)
    change ¬ n < 4 at big
    have step := bits_step n (by omega)
    rw [Nat.pow_succ, Nat.mul_comm (2^k), ← Nat.div_div_eq_div_mul]
    exact .no (.diff .const (.axis rfl) (by change Noun.atom 2 ≠ .atom n; simp; omega))
      (.no (.diff .const (.axis rfl) (by change Noun.atom 3 ≠ .atom n; simp; omega))
      (.no (.no (.diff .const (.axis rfl) (by change Noun.atom 1 ≠ .atom n; simp; omega))
        (.diff .const (.axis rfl) (by change Noun.atom 0 ≠ .atom n; simp; omega)))
        (.hint .const (.call (.set (half h _ n) (.axis rfl) rfl) rfl (ih (n/2) (by omega))))))

theorem mas (k n : Nat) (len : blocks 0 n = k+2) :
    Eval (Battery.mas ◃ .atom n ◃ ctx) Battery.mas (.atom (joinBits 1 n k)) := by
  induction k generalizing n with
  | zero =>
    rcases bits_two n len with rfl | rfl
    · exact .yes (.no (.diff .const (.axis rfl) (by decide)) (.same .const (.axis rfl))) .const
    · exact .yes (.yes (.same .const (.axis rfl)) .const) .const
  | succ k ih =>
    have big := mt (blocks_le 0 n 2).mpr (by omega)
    change ¬ n < 4 at big
    have step := bits_step n (by omega)
    rw [join_step]
    refine .no (.no (.diff .const (.axis rfl) (by change Noun.atom 3 ≠ .atom n; simp; omega))
      (.diff .const (.axis rfl) (by change Noun.atom 2 ≠ .atom n; simp; omega)))
      (.no (.no (.diff .const (.axis rfl) (by change Noun.atom 1 ≠ .atom n; simp; omega))
        (.diff .const (.axis rfl) (by change Noun.atom 0 ≠ .atom n; simp; omega))) (.hint .const ?_))
    exact .push (.call (.axis rfl) h.mul.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair
        (.seq (.axis rfl) (.push (.call (.axis rfl) h.mod
          (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
          (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) .const)) (.axis rfl) rfl)
            rfl (mod h.dvr n 2 (by decide)))))
        (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
          (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
          (.call (.set (.pair (.seq (.axis rfl) (.call (.set (half h _ n) (.axis rfl) rfl)
            rfl (ih (n/2) (by omega)))) (.seq (.axis rfl) .const)) (.axis rfl) rfl)
            rfl (mul h.mul.2 (joinBits 1 (n/2) k) 2)))))
        (.axis rfl) rfl) rfl (add h.mul.2.2 _ _))

private theorem tailHalf (a n : Nat) :
    Eval (Battery.peg ◃ (.atom a ◃ .atom n) ◃ ctx)
      (8 ◃ (9 ◃ 1198 ◃ 0 ◃ 7) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ (0 ◃ 29) ◃ 7 ◃ (0 ◃ 3) ◃ 1 ◃ 2) ◃ 0 ◃ 2)
      (.atom (n/2)) :=
  .push (.call (.axis rfl) h.div
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) .const)) (.axis rfl) rfl)
      rfl (div h.dvr n 2 (by decide)))

private theorem twiceAxis (a n : Nat) :
    Eval (Battery.peg ◃ (.atom a ◃ .atom n) ◃ ctx)
      (8 ◃ (9 ◃ 8 ◃ 0 ◃ 7) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ (0 ◃ 28) ◃ 7 ◃ (0 ◃ 3) ◃ 1 ◃ 2) ◃ 0 ◃ 2)
      (.atom (a*2)) :=
  .push (.call (.axis rfl) h.mul.1
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) .const)) (.axis rfl) rfl)
      rfl (mul h.mul.2 a 2))

theorem peg (a k n : Nat) (pos : a ≠ 0) (len : blocks 0 n = k+1) :
    Eval (Battery.peg ◃ (.atom a ◃ .atom n) ◃ ctx) Battery.peg (.atom (joinBits a n k)) := by
  induction k generalizing n with
  | zero =>
    have hi := (blocks_le 0 n 1).mp (by omega)
    change n < 2 at hi
    have nz : n ≠ 0 := by intro e; subst n; simp [blocks] at len
    have eq : n = 1 := by omega
    subst n
    simp only [joinBits, Nat.pow_zero, Nat.mod_one, Nat.zero_add, Nat.mul_one]
    exact .no (.diff .const (.axis rfl) (by change Noun.atom 0 ≠ .atom a; simp; omega))
      (.no (.diff .const (.axis rfl) (by decide)) (.yes (.same .const (.axis rfl)) (.axis rfl)))
  | succ k ih =>
    have big := mt (blocks_le 0 n 1).mpr (by omega)
    change ¬ n < 2 at big
    refine .no (.diff .const (.axis rfl) (by change Noun.atom 0 ≠ .atom a; simp; omega))
      (.no (.diff .const (.axis rfl) (by change Noun.atom 0 ≠ .atom n; simp; omega))
      (.no (.diff .const (.axis rfl) (by change Noun.atom 1 ≠ .atom n; simp; omega)) ?_))
    by_cases two : n = 2
    · subst n
      have eq : k = 0 := by change 2 = _ at len; omega
      subst k
      rw [show joinBits a 2 1 = a*2 by unfold joinBits; omega]
      exact .yes (.same .const (.axis rfl)) (twiceAxis h a 2)
    refine .no (.diff .const (.axis rfl) (by change Noun.atom 2 ≠ .atom n; simp; omega)) ?_
    by_cases three : n = 3
    · subst n
      have eq : k = 0 := by change 2 = _ at len; omega
      subst k
      rw [show joinBits a 3 1 = a*2+1 by unfold joinBits; omega]
      exact .yes (.same .const (.axis rfl)) (.inc (twiceAxis h a 3))
    have step := bits_step n (by omega)
    rw [join_step]
    refine .no (.diff .const (.axis rfl) (by change Noun.atom 3 ≠ .atom n; simp; omega))
      (.hint .const ?_)
    exact .push (.call (.axis rfl) h.mul.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair
        (.seq (.axis rfl) (.push (.call (.axis rfl) h.mod
          (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
          (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) .const)) (.axis rfl) rfl)
            rfl (mod h.dvr n 2 (by decide)))))
        (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
          (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
          (.call (.set (.pair (.seq (.axis rfl) (.call (.set (tailHalf h a n) (.axis rfl) rfl)
            rfl (ih (n/2) (by omega)))) (.seq (.axis rfl) .const)) (.axis rfl) rfl)
            rfl (mul h.mul.2 (joinBits a (n/2) k) 2)))))
        (.axis rfl) rfl) rfl (add h.mul.2.2 _ _))

end Jets.Nock
