import Jets.GateSpec

namespace Jets

open C

/-- A fold changes the accumulator sample on every iteration. The
    battery and context of the gate stay fixed. -/
def FoldSteps {H : Type} (R : Runtime H) (slam : Slam H) (b : Ref)
    (xs : List Noun) (f : Noun → Noun → Noun) :=
  ∀ x ∈ xs, ∀ acc, Call R slam b (x ◃ acc) (f x acc)

def foldForward (f : Noun → Noun → Noun) (acc : Noun) (xs : List Noun) :=
  xs.foldl (fun z x => f x z) acc

variable {H : Type} {R : Runtime H} {slam : Slam H} {b : Ref} {xs : List Noun}
  {f : Noun → Noun → Noun} {bat old start env : Noun}

theorem FoldSteps.tail {x : Noun} (spec : FoldSteps R slam b (x :: xs) f) :
    FoldSteps R slam b xs f := fun y m => spec y (.tail _ m)

namespace Nock

private theorem fold_step {x y : Noun} (shape : b.val = bat ◃ (old ◃ start) ◃ env)
    (spec : Call R slam b x y) : Eval (bat ◃ x ◃ env) bat y := by
  obtain ⟨_, _, _, eq, run⟩ := spec.nock
  rw [shape] at eq
  cases eq
  exact run

variable (shape : b.val = bat ◃ (old ◃ start) ◃ env) (spec : FoldSteps R slam b xs f)
include shape spec

private theorem roll_iter (ctx acc : Noun) :
    Eval (body Battery.roll ◃ Battery.roll ◃ (list xs ◃ bat ◃ (old ◃ acc) ◃ env) ◃ ctx)
      (body Battery.roll) (foldForward f acc xs) := by
  induction xs generalizing acc with
  | nil => exact .yes (.same .const (.axis rfl)) (.axis rfl)
  | cons x xs ih =>
    have step := fold_step shape (spec x (.head _) acc)
    exact .no (.diff .const (.axis rfl) (by intro e; cases e))
      (.call (.set (.pair (.axis rfl)
        (.set (.push (.axis rfl) (.call (.set (.pair (.axis rfl) (.axis rfl))
          (.axis rfl) rfl) rfl step)) (.axis rfl) rfl)) (.axis rfl) rfl)
        rfl (ih spec.tail (f x acc)))

theorem roll (ctx : Noun) :
    Eval (Battery.roll ◃ (list xs ◃ b.val) ◃ ctx) Battery.roll (foldForward f start xs) := by
  rw [shape]
  exact .push .const (.call (.axis rfl) rfl (roll_iter shape spec ctx start))

private theorem reel_iter (ctx : Noun) :
    Eval (body Battery.reel ◃ Battery.reel ◃ (list xs ◃ bat ◃ (old ◃ start) ◃ env) ◃ ctx)
      (body Battery.reel) (xs.foldr f start) := by
  induction xs with
  | nil => exact .yes (.same .const (.axis rfl)) (.axis rfl)
  | cons x xs ih =>
    have step := fold_step shape (spec x (.head _) (xs.foldr f start))
    exact .no (.diff .const (.axis rfl) (by intro e; cases e))
      (.push (.axis rfl) (.call (.set (.pair (.axis rfl)
        (.seq (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (ih spec.tail))))
        (.axis rfl) rfl) rfl step))

theorem reel (ctx : Noun) :
    Eval (Battery.reel ◃ (list xs ◃ b.val) ◃ ctx) Battery.reel (xs.foldr f start) := by
  rw [shape]
  exact .push .const (.call (.axis rfl) rfl (reel_iter shape spec ctx))

end Nock
end Jets
