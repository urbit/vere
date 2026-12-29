import Jets.Nock
import Jets.Batteries

namespace Jets

/-- The signed result of _comp_words and the u3r_comp API. -/
def comp (a b : Nat) : Int := (if a > b then 1 else 0) - (if a < b then 1 else 0)

theorem comp_lt (a b : Nat) : comp a b < 0 ↔ a < b := by
  unfold comp
  grind

/-- Value semantics of the ordered _cr_sing_walk, with the atom callback
    supplied by +dor. Equal heads resume the pending tail comparison. -/
def rift : Noun → Noun → Int
  | .atom a, .atom b => comp a b
  | .atom _, .cell .. => -1
  | .cell .., .atom _ => 1
  | .cell a b, .cell c d =>
    let n := rift a c
    if n = 0 then rift b d else n

theorem rift_zero (a b : Noun) : rift a b = 0 ↔ a = b := by
  induction a generalizing b with
  | atom a =>
    cases b with
    | atom b =>
      simp only [rift, Noun.atom.injEq, comp]
      grind
    | cell => simp [rift]
  | cell a b ih it =>
    cases b with
    | atom => simp [rift]
    | cell c d =>
      rw [rift]
      by_cases h : rift a c = 0
      · simp only [h, ite_true]
        simp [(ih c).mp h, it]
      · simp [h, mt (ih c).mpr h]

namespace Nock

private def decLoop : Noun :=
  6 ◃ (5 ◃ (0 ◃ 30) ◃ 4 ◃ 0 ◃ 6) ◃ (0 ◃ 6) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ 4 ◃ 0 ◃ 6) ◃ 0 ◃ 1

private theorem dec_iter (n i : Nat) (ctx : Noun) (le : i ≤ n) :
    Eval (decLoop ◃ .atom i ◃ Battery.dec ◃ .atom (n+1) ◃ ctx) decLoop (.atom n) := by
  by_cases h : i = n
  · subst i
    exact .yes (.same (.axis rfl) (.inc (.axis rfl))) (.axis rfl)
  · refine .no (.diff (.axis rfl) (.inc (.axis rfl)) ?_) ?_
    · simp; omega
    exact .call (.set (.inc (.axis rfl)) (.axis rfl) rfl) rfl (dec_iter n (i+1) ctx (by omega))
termination_by n-i

theorem dec (n : Nat) (ctx : Noun) :
    Eval (Battery.dec ◃ .atom (n+1) ◃ ctx) Battery.dec (.atom n) := by
  exact .hint (.pair .const (.axis rfl))
    (.no (.diff .const (.axis rfl) (by intro h; cases h))
    (.push .const (.push .const (.call (.axis rfl) rfl (dec_iter n 0 ctx (Nat.zero_le _))))))

/-- These are facts about the gate context, not specifications of any jet. -/
def HasDec (ctx : Noun) := slot 2398 ctx = some Battery.mkDec
def HasLth (ctx : Noun) := slot 2399 ctx = some Battery.mkLth ∧ HasDec ctx

theorem call_dec {ctx s : Noun} {axis : Nat} (h : HasDec ctx) (n k : Nat)
    (subj : slot axis s = some ctx)
    (arg : slot k ((Battery.dec ◃ 0 ◃ ctx) ◃ s) = some (.atom (n+1))) :
    Eval s (8 ◃ (9 ◃ 2398 ◃ 0 ◃ .atom axis) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ 0 ◃ .atom k) ◃ 0 ◃ 2) (.atom n) :=
  .push (.call (.axis subj) h
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.axis arg) (.axis rfl) rfl) rfl (dec n ctx))

private def lthLoop : Noun :=
  6 ◃ (5 ◃ (1 ◃ 0) ◃ 0 ◃ 28) ◃ (1 ◃ 0) ◃
  6 ◃ (6 ◃ (6 ◃ (5 ◃ (1 ◃ 0) ◃ 0 ◃ 29) ◃ (1 ◃ 1) ◃ 1 ◃ 0) ◃
    (6 ◃ (9 ◃ 2 ◃ 10 ◃ (14 ◃
      (8 ◃ (9 ◃ 2398 ◃ 0 ◃ 15) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ 0 ◃ 60) ◃ 0 ◃ 2) ◃
       8 ◃ (9 ◃ 2398 ◃ 0 ◃ 15) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ 0 ◃ 61) ◃ 0 ◃ 2) ◃ 0 ◃ 1) ◃
      (1 ◃ 0) ◃ 1 ◃ 1) ◃ 1 ◃ 1) ◃ (1 ◃ 0) ◃ 1 ◃ 1

private theorem lth_iter (a b : Nat) {ctx : Noun} (h : HasDec ctx) :
    Eval (lthLoop ◃ Battery.lth ◃ (.atom a ◃ .atom b) ◃ ctx) lthLoop (loobean (a ≤ b)) := by
  induction a generalizing b with
  | zero =>
    simp only [loobean, Nat.zero_le, ite_true]
    exact .yes (.same .const (.axis rfl)) .const
  | succ a ih =>
    refine .no (.diff .const (.axis rfl) (by intro e; cases e)) (.bool ?_)
    cases b with
    | zero => exact .no (.yes (.same .const (.axis rfl)) .const) .const
    | succ b =>
      rw [show loobean (a+1 ≤ b+1) = loobean (a ≤ b) by simp [loobean]]
      exact .yes (.no (.diff .const (.axis rfl) (by intro e; cases e)) .const)
        (.bool (.call (.set (.pair (call_dec h a 60 rfl rfl)
          (call_dec h b 61 rfl rfl)) (.axis rfl) rfl) rfl (ih b)))

theorem lth (a b : Nat) {ctx : Noun} (h : HasDec ctx) :
    Eval (Battery.lth ◃ (.atom a ◃ .atom b) ◃ ctx) Battery.lth (loobean (a < b)) := by
  by_cases e : a = b
  · subst a
    simp only [loobean, Nat.lt_irrefl, ite_false]
    exact .no (.yes (.same (.axis rfl) (.axis rfl)) .const) .const
  · rw [show loobean (a < b) = loobean (a ≤ b) by unfold loobean; grind]
    exact .yes (.no (.diff (.axis rfl) (.axis rfl) (by simpa using e)) .const)
      (.bool (.push .const (.call (.axis rfl) rfl (lth_iter a b h))))

theorem call_lth {ctx s : Noun} (h : HasLth ctx) (a b k : Nat)
    (subj : slot k s = some ctx)
    (ha : slot 28 ((Battery.lth ◃ (0 ◃ 0) ◃ ctx) ◃ s) = some (.atom a))
    (hb : slot 29 ((Battery.lth ◃ (0 ◃ 0) ◃ ctx) ◃ s) = some (.atom b)) :
    Eval s (8 ◃ (9 ◃ 2399 ◃ 0 ◃ .atom k) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ (0 ◃ 28) ◃ 0 ◃ 29) ◃ 0 ◃ 2)
      (loobean (a < b)) :=
  .push (.call (.axis subj) h.1
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair (.axis ha) (.axis hb)) (.axis rfl) rfl) rfl (lth a b h.2))

theorem min (a b : Nat) {ctx : Noun} (h : HasLth ctx) :
    Eval (Battery.min ◃ (.atom a ◃ .atom b) ◃ ctx) Battery.min (.atom (Min.min a b)) := by
  have test := call_lth (s := Battery.min ◃ (.atom a ◃ .atom b) ◃ ctx) h a b 7 rfl rfl rfl
  unfold loobean at test
  split at test
  · rw [Nat.min_eq_left (by omega)]
    exact .yes test (.axis rfl)
  · rw [Nat.min_eq_right (by omega)]
    exact .no test (.axis rfl)

theorem dor (a b extra : Noun) {ctx : Noun} (h : HasLth ctx) :
    Eval (Battery.dor ◃ (a ◃ b) ◃ extra ◃ ctx) Battery.dor (loobean (0 ≥ rift a b)) := by
  induction a generalizing b with
  | atom a =>
    cases b with
    | atom b =>
      by_cases e : a = b
      · subst a
        rw [(rift_zero _ _).mpr rfl]
        exact .yes (.same (.axis rfl) (.axis rfl)) .const
      · rw [rift, show loobean (0 ≥ comp a b) = loobean (a < b) by unfold comp loobean; grind]
        exact .no (.diff (.axis rfl) (.axis rfl) (by simpa using e))
          (.yes (.no (.atom (.axis rfl)) .const)
            (.yes (.no (.atom (.axis rfl)) .const) (call_lth h a b 15 rfl rfl rfl)))
    | cell =>
      exact .no (.diff (.axis rfl) (.axis rfl) (by intro e; cases e))
        (.yes (.no (.atom (.axis rfl)) .const) (.no (.yes (.cell (.axis rfl)) .const) .const))
  | cell a b ih it =>
    cases b with
    | atom =>
      exact .no (.diff (.axis rfl) (.axis rfl) (by intro e; cases e))
        (.no (.yes (.cell (.axis rfl)) .const) (.yes (.no (.atom (.axis rfl)) .const) .const))
    | cell c d =>
      by_cases e : a ◃ b = c ◃ d
      · rw [(rift_zero _ _).mpr e, e]
        exact .yes (.same (.axis rfl) (.axis rfl)) .const
      refine .no (.diff (.axis rfl) (.axis rfl) e)
        (.no (.yes (.cell (.axis rfl)) .const) (.no (.yes (.cell (.axis rfl)) .const) ?_))
      rw [rift]
      by_cases he : a = c
      · subst c
        simp only [(rift_zero a a).mpr rfl, ite_true]
        exact .yes (.same (.axis rfl) (.axis rfl))
          (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (it d))
      · simp only [ite_eq_right (mt (rift_zero a c).mp he)]
        exact .no (.diff (.axis rfl) (.axis rfl) he)
          (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (ih c))

end Nock
end Jets
