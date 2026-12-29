import Jets.BitCount
namespace Jets.Nock

private def after : Nat → Noun → Noun
  | 0, x => x
  | k+1, .cell _ y => after k y
  | _, _ => 0

private def tz := body (after 5 Battery.ctz)
private def pop := body (after 7 Battery.ham)

private theorem digit_eq (n i : Nat) :
    n / scale 0 i % scale 0 1 = (n.testBit i).toNat := by
  simp [scale,Nat.testBit_eq_decide_div_mod_eq]
  by_cases yes : n / 2^i % 2 = 1
  · simp [yes]
  simp [yes]
  omega

variable {e ctx : Noun} (h : PackCtx e ctx)
  (arm : slot 668 (e ◃ ctx) = some Battery.mkCut)
include h arm

private theorem test_bit {s : Noun} (axis k i n : Nat)
    (c : slot axis s = some (e ◃ ctx)) (idx : slot 6 s = some (.atom i))
    (arg : slot k ((Battery.cut ◃ (0 ◃ (1 ◃ 1) ◃ 0) ◃ e ◃ ctx) ◃ s) = some (.atom n)) :
    Eval s (8 ◃ (9 ◃ 668 ◃ 0 ◃ .atom axis) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃
      (7 ◃ (0 ◃ 3) ◃ 1 ◃ 0) ◃ (7 ◃ (0 ◃ 3) ◃ (0 ◃ 6) ◃ 1 ◃ 1) ◃ 0 ◃ .atom k) ◃ 0 ◃ 2)
      (.atom (n.testBit i).toNat) := by
  rw [← digit_eq]
  exact .push (.call (.axis c) arm
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair (.seq (.axis rfl) .const)
      (.pair (.seq (.axis rfl) (.pair (.axis idx) .const)) (.axis arg)))
      (.axis rfl) rfl) rfl (cut h 0 i 1 n))

private theorem tz_iter (n k i : Nat) (first : First n k) (le : i ≤ k) :
    Eval (tz ◃ .atom i ◃ Battery.ctz ◃ .atom n ◃ e ◃ ctx) tz (.atom k) := by
  have bit := test_bit h arm (s := tz ◃ .atom i ◃ Battery.ctz ◃ .atom n ◃ e ◃ ctx)
    31 62 i n rfl rfl rfl
  by_cases eq : i = k
  · subst i
    rw [first.1] at bit
    exact .yes (.same .const bit) (.axis rfl)
  rw [first.2 _ (by omega)] at bit
  exact .no (.diff .const bit (by decide))
    (.call (.set (.inc (.axis rfl)) (.axis rfl) rfl) rfl (tz_iter n k (i+1) first (by omega)))
termination_by k-i

theorem ctz (n k : Nat) (nz : n ≠ 0) (first : First n k) :
    Eval (Battery.ctz ◃ .atom n ◃ e ◃ ctx) Battery.ctz (.atom k) :=
  .no (.diff .const (.axis rfl) (by change Noun.atom 0 ≠ .atom n; simp;omega))
    (.push .const (.push .const (.call (.axis rfl) rfl (tz_iter h arm n k 0 first (by omega)))))

private theorem pop_iter (n i acc : Nat) :
    Eval (pop ◃ .atom i ◃ .atom acc ◃ Battery.ham ◃ .atom n ◃ e ◃ ctx)
      pop (.atom (acc + ones n (i+1))) := by
  induction i generalizing acc with
  | zero =>
    rw [ones,ones,Nat.zero_add]
    have bit := test_bit h arm (s := pop ◃ 0 ◃ .atom acc ◃ Battery.ham ◃ .atom n ◃ e ◃ ctx)
      63 126 0 n rfl rfl rfl
    cases eq : n.testBit 0 <;> rw [eq] at bit
    · exact .seq (.set (.no (.diff .const bit (by decide)) (.axis rfl)) (.axis rfl) rfl)
        (.yes (.same .const (.axis rfl)) (.axis rfl))
    · exact .seq (.set (.yes (.same .const bit) (.inc (.axis rfl))) (.axis rfl) rfl)
        (.yes (.same .const (.axis rfl)) (.axis rfl))
  | succ i ih =>
    have bit := test_bit h arm (s := pop ◃ .atom (i+1) ◃ .atom acc ◃ Battery.ham ◃ .atom n ◃ e ◃ ctx)
      63 126 (i+1) n rfl rfl rfl
    rw [ones, Nat.add_comm (ones n (i+1)), ← Nat.add_assoc]
    refine .seq (.set (v := .atom (acc+(n.testBit (i+1)).toNat)) ?_ (.axis rfl) rfl)
      (.no (.diff .const (.axis rfl) (by intro eq;cases eq))
        (.call (.set (call_dec h.mul.2.2 i 14 rfl rfl) (.axis rfl) rfl) rfl (ih _)))
    cases eq : n.testBit (i+1) <;> rw [eq] at bit
    · exact .no (.diff .const bit (by decide)) (.axis rfl)
    · exact .yes (.same .const bit) (.inc (.axis rfl))

theorem ham (n : Nat) :
    Eval (Battery.ham ◃ .atom n ◃ e ◃ ctx) Battery.ham (.atom (ones n (blocks 0 n))) := by
  by_cases nz : n = 0
  · subst n; exact .yes (.same .const (.axis rfl)) .const
  have len : blocks 0 n = n.log2 + 1 := by simp [blocks,nz]
  have count := met h.toShiftCtx h.right 0 n
  rw [len] at count ⊢
  have loop := pop_iter h arm n n.log2 0
  rw [Nat.zero_add] at loop
  exact .no (.diff .const (.axis rfl) (by change Noun.atom 0 ≠ .atom n; simp;omega))
    (.push .const (.push (.push (.call (.axis rfl) h.mul.2.2
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.met
        (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
        (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl)
          rfl count))) (.axis rfl) rfl) rfl (dec n.log2 ctx)))
      (.push .const (.call (.axis rfl) rfl loop))))

end Jets.Nock
