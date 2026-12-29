import Jets.Binary
namespace Jets

def scale (a b : Nat) := 2^(2^a*b)
def blocks (a n : Nat) := if n = 0 then 0 else n.log2 / 2^a + 1

theorem blocks_le (a n b : Nat) : blocks a n ≤ b ↔ n < scale a b := by
  unfold scale blocks
  by_cases nz : n = 0
  · simp [nz, Nat.two_pow_pos]
  rw [ite_eq_right nz, Nat.succ_le_iff, Nat.div_lt_iff_lt_mul (Nat.two_pow_pos a), Nat.mul_comm b]
  constructor
  · intro lt
    exact Nat.lt_of_lt_of_le Nat.lt_log2_self (Nat.pow_le_pow_right (by decide) lt)
  · intro lt
    apply Decidable.byContradiction
    intro ge
    exact Nat.not_le_of_lt lt (Nat.le_trans (Nat.pow_le_pow_right (by decide)
      (Nat.le_of_not_lt ge)) (Nat.log2_self_le nz))

theorem blocks_step (a n : Nat) (nz : n ≠ 0) :
    blocks a n = blocks a (n / scale a 1) + 1 := by
  have step (b : Nat) : blocks a (n / scale a 1) ≤ b ↔ blocks a n ≤ b+1 := by
    rw [blocks_le, blocks_le, Nat.div_lt_iff_lt_mul (by unfold scale; exact Nat.two_pow_pos _)]
    simp [scale, Nat.mul_add, Nat.pow_add]
  have pos : 0 < blocks a n := by simp [blocks,nz]
  have h := (step _).mp (Nat.le_refl _)
  have k := (step (blocks a n - 1)).mpr (by omega)
  omega

def Bite (x : Noun) (a b : Nat) := x = (.atom a ◃ .atom b) ∨ x = .atom a ∧ b = 1

namespace Nock

structure ShiftCtx (e ctx : Noun) : Prop where
  mul : HasMul ctx
  dvr : HasDvr ctx
  div : slot 1198 ctx = some Battery.mkDiv
  mod : slot 157 ctx = some Battery.mkMod
  bex : slot 2676 (e ◃ ctx) = some Battery.mkBex

private theorem bite {x : Noun} {a b : Nat} (h : Bite x a b) (f y c : Noun) :
    Eval (f ◃ (x ◃ y) ◃ c)
      (6 ◃ (6 ◃ (3 ◃ 0 ◃ 12) ◃ (1 ◃ 1) ◃ 1 ◃ 0) ◃ ((0 ◃ 12) ◃ 1 ◃ 1) ◃ 0 ◃ 12)
      (.atom a ◃ .atom b) := by
  rcases h with rfl | ⟨rfl,rfl⟩
  · exact .no (.yes (.cell (.axis rfl)) .const) (.axis rfl)
  · exact .yes (.no (.atom (.axis rfl)) .const) (.pair (.axis rfl) .const)

variable {e ctx x : Noun} {a b : Nat} (h : ShiftCtx e ctx)
include h

private theorem factor (f y z : Noun) (a b : Nat) :
    Eval (z ◃ (.atom a ◃ .atom b) ◃ f ◃ y ◃ e ◃ ctx)
      (7 ◃ (0 ◃ 3) ◃ 8 ◃ (9 ◃ 2676 ◃ 0 ◃ 15) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ 7 ◃ (0 ◃ 3) ◃ 8 ◃
        (9 ◃ 8 ◃ 0 ◃ 31) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ (7 ◃ (0 ◃ 3) ◃ 8 ◃ (9 ◃ 2676 ◃ 0 ◃ 15) ◃
        9 ◃ 2 ◃ 10 ◃ (6 ◃ 0 ◃ 12) ◃ 0 ◃ 2) ◃ 0 ◃ 13) ◃ 0 ◃ 2) ◃ 0 ◃ 2)
      (.atom (scale a b)) :=
  .seq (.axis rfl) (.push (.call (.axis rfl) h.bex
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.push (.call (.axis rfl) h.bex
        (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
        (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (bex h.mul e a)))) (.axis rfl))
        (.axis rfl) rfl) rfl (mul h.mul.2 (2^a) b)))) (.axis rfl) rfl)
      rfl (bex h.mul e (2^a*b))))

theorem lsh (bit : Bite x a b) (n : Nat) :
    Eval (Battery.lsh ◃ (x ◃ .atom n) ◃ e ◃ ctx) Battery.lsh (.atom (n * scale a b)) :=
  .push (bite bit _ _ _) (.push (.call (.axis rfl) h.mul.1
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair (.axis rfl) (factor h _ _ _ a b)) (.axis rfl) rfl)
      rfl (mul h.mul.2 n (scale a b))))

theorem rsh (bit : Bite x a b) (n : Nat) :
    Eval (Battery.rsh ◃ (x ◃ .atom n) ◃ e ◃ ctx) Battery.rsh (.atom (n / scale a b)) :=
  .push (bite bit _ _ _) (.push (.call (.axis rfl) h.div
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair (.axis rfl) (factor h _ _ _ a b)) (.axis rfl) rfl)
      rfl (div h.dvr n (scale a b) (Nat.two_pow_pos _))))

theorem low (bit : Bite x a b) (n : Nat) :
    Eval (Battery.low ◃ (x ◃ .atom n) ◃ e ◃ ctx) Battery.low (.atom (n % scale a b)) :=
  .push (bite bit _ _ _) (.push (.call (.axis rfl) h.mod
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair (.axis rfl) (factor h _ _ _ a b)) (.axis rfl) rfl)
      rfl (mod h.dvr n (scale a b) (Nat.two_pow_pos _))))

private def metLoop := body (match Battery.met with
  | .cell _ (.cell _ f) => f
  | _ => 0)

variable (shift : slot 21438 (e ◃ ctx) = some Battery.mkRsh)
include shift

private theorem met_iter (a n c : Nat) :
    Eval (metLoop ◃ .atom c ◃ Battery.met ◃ (.atom a ◃ .atom n) ◃ e ◃ ctx)
      metLoop (.atom (c + blocks a n)) := by
  by_cases nz : n = 0
  · subst n
    exact .yes (.same .const (.axis rfl)) (.axis rfl)
  have step := blocks_step a n nz
  rw [step, show c + (blocks a (n / scale a 1)+1) = c+1+blocks a (n / scale a 1) by omega]
  exact .no (.diff .const (.axis rfl) (by change Noun.atom 0 ≠ .atom n; simp; omega))
    (.call (.set (.push (.call (.axis rfl) shift
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl
        (rsh h (a := a) (b := 1) (.inr ⟨rfl,rfl⟩) n)))
      (.set (.inc (.axis rfl)) (.axis rfl) rfl) rfl) rfl
      (met_iter a (n / scale a 1) (c+1)))
termination_by blocks a n

theorem met (a n : Nat) :
    Eval (Battery.met ◃ (.atom a ◃ .atom n) ◃ e ◃ ctx) Battery.met (.atom (blocks a n)) := by
  have loop := met_iter h shift a n 0
  rw [Nat.zero_add] at loop
  exact .push .const (.push .const (.call (.axis rfl) rfl loop))

theorem xeb (measure : slot 10710 (e ◃ ctx) = some Battery.mkMet) (n : Nat) :
    Eval (Battery.xeb ◃ .atom n ◃ e ◃ ctx) Battery.xeb (.atom (blocks 0 n)) :=
  .push (.call (.axis rfl) measure
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl)
      rfl (met h shift 0 n))

end Jets.Nock
