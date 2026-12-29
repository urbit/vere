import Jets.BitWords
import Jets.PackNock

namespace Jets
def LogicOp.battery : LogicOp → Noun
  | .both => Battery.dis
  | .either => Battery.con
  | .different => Battery.mix

namespace Nock
private def test (either : Bool) (x y : Noun) : Noun :=
  if either then 6 ◃ (5 ◃ (1 ◃ 0) ◃ x) ◃ (1 ◃ 0) ◃ 6 ◃ (5 ◃ (1 ◃ 0) ◃ y) ◃ (1 ◃ 0) ◃ 1 ◃ 1
  else 6 ◃ (5 ◃ (1 ◃ 0) ◃ x) ◃ (6 ◃ (5 ◃ (1 ◃ 0) ◃ y) ◃ (1 ◃ 0) ◃ 1 ◃ 1) ◃ 1 ◃ 1

private def stop (op : LogicOp) (a b : Nat) :=
  if op = .both then decide (a = 0 ∨ b = 0) else decide (a = 0 ∧ b = 0)

private def digit (op : LogicOp) (x y : Noun) : Noun :=
  if op = .different then 5 ◃ x ◃ y else test (decide (op = .both)) x y

private theorem bit_eval {s x y : Noun} (op : LogicOp) {a b : Nat}
    (ha : Eval s x (.atom a)) (hb : Eval s y (.atom b)) (l : a < 2) (r : b < 2) :
    Eval s (digit op x y) (.atom (op.apply a b)) := by
  have al : a = 0 ∨ a = 1 := by omega
  have bl : b = 0 ∨ b = 1 := by omega
  cases op <;> rcases al with rfl|rfl <;> rcases bl with rfl|rfl
  · exact .yes (.same .const ha) .const
  · exact .yes (.same .const ha) .const
  · exact .no (.diff .const ha (by decide)) (.yes (.same .const hb) .const)
  · exact .no (.diff .const ha (by decide)) (.no (.diff .const hb (by decide)) .const)
  · exact .yes (.same .const ha) (.yes (.same .const hb) .const)
  · exact .yes (.same .const ha) (.no (.diff .const hb (by decide)) .const)
  · exact .no (.diff .const ha (by decide)) .const
  · exact .no (.diff .const ha (by decide)) .const
  · exact .same ha hb
  · exact .diff ha hb (by decide)
  · exact .diff ha hb (by decide)
  · exact .same ha hb

private theorem stop_eval {s x y : Noun} (op : LogicOp) {a b : Nat}
    (ha : Eval s x (.atom a)) (hb : Eval s y (.atom b)) :
    Eval s (test (decide (op = .both)) x y) (if stop op a b then 0 else 1) := by
  by_cases ea : a = 0
  · subst a
    by_cases eb : b = 0
    · subst b
      cases op
      · exact .yes (.same .const ha) .const
      all_goals exact .yes (.same .const ha) (.yes (.same .const hb) .const)
    have nb : Noun.atom 0 ≠ .atom b := by simp; omega
    cases op <;> simp [stop,eb]
    · exact .yes (.same .const ha) .const
    all_goals exact .yes (.same .const ha) (.no (.diff .const hb nb) .const)
  have na : Noun.atom 0 ≠ .atom a := by simp; omega
  cases op <;> simp [stop,ea]
  · by_cases eb : b = 0
    · subst b
      exact .no (.diff .const ha na) (.yes (.same .const hb) .const)
    simp [eb]
    exact .no (.diff .const ha na) (.no (.diff .const hb (by change Noun.atom 0 ≠ .atom b; simp; omega)) .const)
  all_goals exact .no (.diff .const ha na) .const

private def getBit (axis k : Nat) : Noun :=
  8 ◃ (9 ◃ .atom axis ◃ 0 ◃ 31) ◃ 9 ◃ 2 ◃ 10 ◃
    (6 ◃ (7 ◃ (0 ◃ 3) ◃ 1 ◃ 0) ◃ 0 ◃ .atom k) ◃ 0 ◃ 2

private def logicLoop (op : LogicOp) : Noun :=
  6 ◃ test (decide (op = .both)) (0 ◃ 60) (0 ◃ 61) ◃ (0 ◃ 13) ◃
  9 ◃ 2 ◃ 10 ◃ (30 ◃ getBit 21438 124 ◃ getBit 21438 125) ◃
  10 ◃ (6 ◃ (4 ◃ 0 ◃ 12) ◃ 8 ◃ (9 ◃ 36 ◃ 0 ◃ 63) ◃ 9 ◃ 2 ◃ 10 ◃
    (6 ◃ (0 ◃ 29) ◃ 7 ◃ (0 ◃ 3) ◃ 8 ◃ (9 ◃ 663 ◃ 0 ◃ 31) ◃ 9 ◃ 2 ◃ 10 ◃
      (6 ◃ (7 ◃ (0 ◃ 3) ◃ (1 ◃ 0) ◃ 0 ◃ 12) ◃ 7 ◃ (0 ◃ 3) ◃
        digit op (getBit 10711 124) (getBit 10711 125)) ◃ 0 ◃ 2) ◃ 0 ◃ 2) ◃ 0 ◃ 1

private theorem logic_formula (op : LogicOp) :
    op.battery = (8 ◃ (1 ◃ 0 ◃ 0) ◃ 8 ◃ (1 ◃ logicLoop op) ◃ 9 ◃ 2 ◃ 0 ◃ 1) := by
  cases op <;> rfl

variable {e ctx : Noun} (h : PackCtx e ctx)
include h
private theorem low_bit {s : Noun} (k n : Nat) (c : slot 31 s = some (e ◃ ctx))
    (arg : slot k ((Battery.low ◃ (0 ◃ 0) ◃ e ◃ ctx) ◃ s) = some (.atom n)) :
    Eval s (getBit 10711 k) (.atom (n%2)) :=
  .push (.call (.axis c) h.low
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair (.seq (.axis rfl) .const) (.axis arg)) (.axis rfl) rfl)
      rfl (low h.toShiftCtx (a := 0) (b := 1) (.inr ⟨rfl,rfl⟩) n))

private theorem high_bits {s : Noun} (k n : Nat) (c : slot 31 s = some (e ◃ ctx))
    (arg : slot k ((Battery.rsh ◃ (0 ◃ 0) ◃ e ◃ ctx) ◃ s) = some (.atom n)) :
    Eval s (getBit 21438 k) (.atom (n/2)) :=
  .push (.call (.axis c) h.right
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair (.seq (.axis rfl) .const) (.axis arg)) (.axis rfl) rfl)
      rfl (rsh h.toShiftCtx (a := 0) (b := 1) (.inr ⟨rfl,rfl⟩) n))

omit h in
private theorem advance (op : LogicOp) (a b c d : Nat) :
    d + op.apply a b * 2^c =
      d + op.apply (a%2) (b%2) * scale 0 c + op.apply (a/2) (b/2) * 2^(c+1) := by
  rw [← op.split a b 1, Nat.add_mul, Nat.pow_succ, Nat.mul_comm 2 (op.apply _ _),
      Nat.mul_assoc, Nat.mul_comm 2 (2^c), Nat.add_assoc]
  simp [scale,Nat.pow_succ]

set_option maxHeartbeats 800000
private theorem logic_iter (op : LogicOp) (f : Noun) (a b c d : Nat) :
    Eval (logicLoop op ◃ (.atom c ◃ .atom d) ◃ f ◃ (.atom a ◃ .atom b) ◃ e ◃ ctx)
      (logicLoop op) (.atom (d + op.apply a b * 2^c)) := by
  have done := stop_eval (a := a) (b := b) (x := 0 ◃ 60) (y := 0 ◃ 61)
    (s := logicLoop op ◃ (.atom c ◃ .atom d) ◃ f ◃ (.atom a ◃ .atom b) ◃ e ◃ ctx)
    op (.axis rfl) (.axis rfl)
  by_cases z : stop op a b = true
  · have zero : op.apply a b = 0 := by
      cases op <;> simp [stop] at z
      · rcases z with rfl | rfl <;> simp [LogicOp.apply]
      all_goals obtain ⟨rfl,rfl⟩ := z; rfl
    rw [zero,Nat.zero_mul,Nat.add_zero]
    rw [ite_eq_left z] at done
    exact .yes done (.axis rfl)
  rw [ite_eq_right z] at done
  rw [advance]
  refine .no done (.call (.set (.pair (high_bits h 124 a rfl rfl) (high_bits h 125 b rfl rfl))
    (.set (.pair (.inc (.axis rfl)) ?_) (.axis rfl) rfl) rfl) rfl
    (logic_iter op f (a/2) (b/2) (c+1) (d + op.apply (a%2) (b%2) * scale 0 c)))
  exact .push (.call (.axis rfl) h.mul.2.1
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) h.left
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.pair .const (.axis rfl)))
        (.seq (.axis rfl) (bit_eval op (low_bit h 124 a rfl rfl) (low_bit h 125 b rfl rfl)
          (by omega) (by omega)))) (.axis rfl) rfl)
        rfl (lsh h.toShiftCtx (a := 0) (b := c) (.inl rfl) _)))))
      (.axis rfl) rfl) rfl (add h.mul.2.2 _ _))
termination_by a+b
decreasing_by cases op <;> simp [stop] at z <;> omega

theorem logic (op : LogicOp) (a b : Nat) :
    Eval (op.battery ◃ (.atom a ◃ .atom b) ◃ e ◃ ctx) op.battery (.atom (op.apply a b)) := by
  have loop := logic_iter h op op.battery a b 0 0
  rw [Nat.pow_zero,Nat.mul_one,Nat.zero_add] at loop
  conv => arg 2; rw [logic_formula]
  exact .push .const (.push .const (.call (.axis rfl) rfl loop))

end Jets.Nock

namespace Jets.Entry
open C

/-- All three public jets share this proof. lg is the base-2 logarithm
    of the machine word width. Inputs use the canonical representation. -/
theorem logic {H : Type} {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref}
    {ctx e : Noun} {a b : Nat} {cor : Ref}
    (M : AtomLaws R mint) (h : Nock.PackCtx e ctx)
    (own : Own R s rs) (live : Live rs cor) (op : LogicOp) (lg : Nat)
    (core : cor.val = op.battery ◃ (.atom a ◃ .atom b) ◃ e ◃ ctx) :
    Equivalent R s (binaryJet R (bitwise R mint op lg) cor) rs cor.val op.battery :=
  binaryJet_eq M.toLaws own live core _ fun _ _ hx hy vx vy =>
    agree (bitwise_run M own hx hy vx vy op lg) (Nock.logic h op a b)

end Jets.Entry
