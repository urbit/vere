import Jets.Nock
import Jets.Batteries

namespace Jets.Nock

private def flopLoop : Noun :=
  6 ◃ (5 ◃ (1 ◃ 0) ◃ 0 ◃ 30) ◃ (0 ◃ 6) ◃
  9 ◃ 2 ◃ 10 ◃ (30 ◃ 0 ◃ 61) ◃ 10 ◃ (6 ◃ (0 ◃ 60) ◃ 0 ◃ 6) ◃ 0 ◃ 1

private theorem flop_iter (xs acc : List Noun) (ctx : Noun) :
    Eval (flopLoop ◃ list acc ◃ Battery.flop ◃ list xs ◃ ctx)
      flopLoop (list (xs.reverse ++ acc)) := by
  induction xs generalizing acc with
  | nil => exact .yes (.same .const (.axis rfl)) (.axis rfl)
  | cons x xs ih =>
    rw [List.reverse_cons, List.append_assoc, List.singleton_append]
    refine .no (.diff .const (.axis rfl) (by intro h; cases h)) ?_
    exact .call (.set (.axis rfl) (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl)
      rfl (ih (x :: acc))

theorem flop (xs : List Noun) (ctx : Noun) (h : slot 1564411 ctx = some Battery.mkHomo) :
    Eval (Battery.flop ◃ list xs ◃ ctx) Battery.flop (list xs.reverse) := by
  have init := flop_iter xs [] ctx
  rw [List.append_nil] at init
  exact .seq (.set (.push (.call (.axis rfl) h (.push .const (.pair .const (.axis rfl))))
    (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (.axis rfl))) (.axis rfl) rfl)
    (.push .const (.push .const (.call (.axis rfl) rfl init)))

def tapLoop : Noun :=
  6 ◃ (5 ◃ (1 ◃ 0) ◃ 0 ◃ 30) ◃ (0 ◃ 6) ◃
  9 ◃ 2 ◃ 10 ◃ (30 ◃ 0 ◃ 123) ◃ 10 ◃
  (6 ◃ (0 ◃ 60) ◃ 9 ◃ 2 ◃ 10 ◃ (30 ◃ 0 ◃ 122) ◃ 0 ◃ 1) ◃ 0 ◃ 1

theorem tap_iter (t : Tree) (acc : List Noun) (bat ctx : Noun) :
    Eval (tapLoop ◃ list acc ◃ bat ◃ t.noun ◃ ctx)
      tapLoop (list (t.tap ++ acc)) := by
  induction t generalizing acc with
  | empty => exact .yes (.same .const (.axis rfl)) (.axis rfl)
  | node n l r il ir =>
    rw [Tree.tap, List.append_assoc, List.cons_append]
    refine .no (.diff .const (.axis rfl) (by intro h; cases h)) ?_
    exact .call (.set (.axis rfl) (.set (.pair (.axis rfl)
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (il acc))) (.axis rfl) rfl) rfl)
      rfl (ir (n :: (l.tap ++ acc)))

/-- Axis 122 of the +in battery. The subject here is the +in core. -/
theorem tap (t : Tree) (bat ctx : Noun) :
    Eval (bat ◃ t.noun ◃ ctx) Battery.tap (list t.tap) := by
  have init := tap_iter t [] bat ctx
  rw [List.append_nil] at init
  exact .seq (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl)))
    (.call (.axis rfl) rfl init)

end Jets.Nock

namespace Jets.Nock

private def weldLoop : Noun :=
  6 ◃ (5 ◃ (1 ◃ 0) ◃ 0 ◃ 28) ◃ (0 ◃ 29) ◃
  (0 ◃ 56) ◃ 9 ◃ 2 ◃ 10 ◃ (28 ◃ 0 ◃ 57) ◃ 0 ◃ 1

private theorem weld_iter (xs : List Noun) (b ctx : Noun) :
    Eval (weldLoop ◃ Battery.weld ◃ (list xs ◃ b) ◃ ctx)
      weldLoop (xs.foldr Noun.cell b) := by
  induction xs with
  | nil => exact .yes (.same .const (.axis rfl)) (.axis rfl)
  | cons _ _ ih =>
    exact .no (.diff .const (.axis rfl) (by intro e; cases e))
      (.pair (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl ih))

/-- The compiled gate only inspects the left spine. -/
theorem weld (xs : List Noun) (b ctx : Noun) :
    Eval (Battery.weld ◃ (list xs ◃ b) ◃ ctx) Battery.weld (xs.foldr Noun.cell b) :=
  .seq (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl)
    (.push .const (.call (.axis rfl) rfl (weld_iter xs b ctx)))

theorem weld_lists (xs ys : List Noun) (ctx : Noun) :
    Eval (Battery.weld ◃ (list xs ◃ list ys) ◃ ctx) Battery.weld (list (xs ++ ys)) := by
  have append : list (xs ++ ys) = xs.foldr Noun.cell (list ys) := by
    induction xs <;> simp_all [list]
  rw [append]
  exact weld xs (list ys) ctx

end Jets.Nock
