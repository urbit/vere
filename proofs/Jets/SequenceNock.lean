import Jets.Order

namespace Jets.Nock

/-- Extract the quoted loop body from [8 [1 body] ...]. All uses also
    check the enclosing formula by constructing its Eval derivation. -/
def body : Noun → Noun
  | .cell _ (.cell (.cell _ f) _) => f
  | _ => 0

theorem need (x y ctx : Noun) :
    Eval (Battery.need ◃ (x ◃ y) ◃ ctx) Battery.need y :=
  .no (.diff .const (.axis rfl) (by intro h; cases h)) (.axis rfl)

theorem need_null (ctx out : Noun) :
    ¬ Eval (Battery.need ◃ 0 ◃ ctx) Battery.need out := by
  have h : Eval (Battery.need ◃ 0 ◃ ctx) (5 ◃ (1 ◃ 0) ◃ 0 ◃ 6) 0 :=
    .same .const (.axis rfl)
  intro e
  unfold Battery.need at e
  cases e with
  | no test _ => cases test.unique h
  | yes _ bad =>
    cases bad with
    | hint _ axis =>
      cases axis with
      | axis h => cases h

variable {ctx : Noun} (h : HasDec ctx) (extra : Noun)
include h

private theorem reap_iter (n : Nat) (x : Noun) :
    let loop := body Battery.reap
    Eval (loop ◃ Battery.reap ◃ (.atom n ◃ x) ◃ extra ◃ ctx) loop
      (list (List.replicate n x)) := by
  induction n with
  | zero => exact .yes (.same .const (.axis rfl)) .const
  | succ n ih =>
    rw [List.replicate_succ, list]
    exact .no (.diff .const (.axis rfl) (by intro e; cases e))
      (.pair (.axis rfl) (.call (.set (call_dec h n 60 rfl rfl) (.axis rfl) rfl) rfl ih))

theorem reap (n : Nat) (x : Noun) :
    Eval (Battery.reap ◃ (.atom n ◃ x) ◃ extra ◃ ctx) Battery.reap
      (list (List.replicate n x)) :=
  .push .const (.call (.axis rfl) rfl (reap_iter h extra n x))

private theorem slag_iter (n : Nat) (xs : List Noun) :
    let loop := body Battery.slag
    Eval (loop ◃ Battery.slag ◃ (.atom n ◃ list xs) ◃ extra ◃ ctx) loop
      (list (xs.drop n)) := by
  induction n generalizing xs with
  | zero =>
    rw [List.drop_zero]
    exact .yes (.same .const (.axis rfl)) (.axis rfl)
  | succ n ih =>
    refine .no (.diff .const (.axis rfl) (by intro e; cases e)) ?_
    cases xs with
    | nil => exact .yes (.same .const (.axis rfl)) .const
    | cons x xs =>
      rw [List.drop_succ_cons]
      exact .no (.diff .const (.axis rfl) (by intro e; cases e))
        (.call (.set (.pair (call_dec h n 60 rfl rfl) (.axis rfl)) (.axis rfl) rfl) rfl (ih xs))

theorem slag (n : Nat) (xs : List Noun) :
    Eval (Battery.slag ◃ (.atom n ◃ list xs) ◃ extra ◃ ctx) Battery.slag
      (list (xs.drop n)) :=
  .push .const (.call (.axis rfl) rfl (slag_iter h extra n xs))

private theorem snag_iter (n : Nat) (xs : List Noun) (ok : n < xs.length) :
    let loop := body Battery.snag
    Eval (loop ◃ Battery.snag ◃ (.atom n ◃ list xs) ◃ extra ◃ ctx) loop xs[n] := by
  induction xs generalizing n with
  | nil => simp at ok
  | cons x xs ih =>
    refine .no (.diff .const (.axis rfl) (by intro e; cases e)) ?_
    cases n with
    | zero => exact .yes (.same .const (.axis rfl)) (.axis rfl)
    | succ n =>
      rw [List.getElem_cons_succ]
      exact .no (.diff .const (.axis rfl) (by intro e; cases e))
        (.call (.set (.pair (call_dec h n 60 rfl rfl) (.axis rfl)) (.axis rfl) rfl) rfl
          (ih n (by simpa using ok)))

theorem snag (n : Nat) (xs : List Noun) (ok : n < xs.length) :
    Eval (Battery.snag ◃ (.atom n ◃ list xs) ◃ extra ◃ ctx) Battery.snag xs[n] :=
  .push .const (.call (.axis rfl) rfl (snag_iter h extra n xs ok))

private theorem scag_iter (n : Nat) (xs : List Noun) :
    let loop := body Battery.scag
    Eval (loop ◃ Battery.scag ◃ (.atom n ◃ list xs) ◃ extra ◃ ctx) loop
      (list (xs.take n)) := by
  induction xs generalizing n with
  | nil => rw [List.take_nil]; exact .yes (.yes (.same .const (.axis rfl)) .const) .const
  | cons x xs ih =>
    cases n with
    | zero =>
      exact .yes (.no (.diff .const (.axis rfl) (by intro e; cases e))
        (.yes (.same .const (.axis rfl)) .const)) .const
    | succ n =>
      rw [List.take_succ_cons, list]
      exact .no (.no (.diff .const (.axis rfl) (by intro e; cases e))
        (.no (.diff .const (.axis rfl) (by intro e; cases e)) .const))
        (.pair (.axis rfl) (.call (.set (.pair (call_dec h n 60 rfl rfl) (.axis rfl))
          (.axis rfl) rfl) rfl (ih n)))

theorem scag (n : Nat) (xs : List Noun) :
    Eval (Battery.scag ◃ (.atom n ◃ list xs) ◃ extra ◃ ctx) Battery.scag
      (list (xs.take n)) :=
  .push .const (.call (.axis rfl) rfl (scag_iter h extra n xs))

end Jets.Nock

namespace Jets.Nock

private theorem bad_call {s arg t f out : Noun} {i : Nat} (a : Eval s arg t)
    (lookup : slot i t = some f) (bad : ¬ Eval t f out) :
    ¬ Eval s (9 ◃ .atom i ◃ arg) out := by
  intro e
  cases e with
  | call d l r =>
    cases d.unique a
    rw [lookup] at l
    cases l
    exact bad r

private theorem bad_next {s a b c out : Noun} (test : Eval s a 1) (bad : ¬ Eval s c out) :
    ¬ Eval s (6 ◃ a ◃ b ◃ c) out := by
  intro e
  cases e with
  | yes d _ => cases test.unique d
  | no _ r => exact bad r

private theorem snag_past {ctx : Noun} (h : HasDec ctx) (extra out : Noun)
    (xs : List Noun) (n : Nat) (bad : xs.length ≤ n) :
    let loop := body Battery.snag
    ¬ Eval (loop ◃ Battery.snag ◃ (.atom n ◃ list xs) ◃ extra ◃ ctx) loop out := by
  induction xs generalizing n with
  | nil =>
    have test : Eval (body Battery.snag ◃ Battery.snag ◃ (.atom n ◃ list []) ◃ extra ◃ ctx)
        (5 ◃ (1 ◃ 0) ◃ 0 ◃ 29) 0 := .same .const (.axis rfl)
    intro loop e
    unfold loop at e
    simp only [Battery.snag, body] at e
    cases e with
    | no d _ => cases test.unique d
    | yes _ r =>
      cases r with
      | hint _ d =>
        cases d with
        | axis lookup => cases lookup
  | cons x xs ih =>
    cases n with
    | zero => simp at bad
    | succ n =>
      exact bad_next (.diff .const (.axis rfl) (by intro e; cases e))
        (bad_next (.diff .const (.axis rfl) (by intro e; cases e))
          (bad_call (.set (.pair (call_dec h n 60 rfl rfl) (.axis rfl)) (.axis rfl) rfl)
            rfl (ih n (by simpa using bad))))

theorem snag_oob {ctx : Noun} (h : HasDec ctx) (extra out : Noun)
    (xs : List Noun) (n : Nat) (bad : xs.length ≤ n) :
    ¬ Eval (Battery.snag ◃ (.atom n ◃ list xs) ◃ extra ◃ ctx) Battery.snag out := by
  intro e
  unfold Battery.snag at e
  cases e with
  | push d r =>
    cases d
    exact bad_call (.axis rfl) rfl (snag_past h extra out xs n bad) r

end Jets.Nock
