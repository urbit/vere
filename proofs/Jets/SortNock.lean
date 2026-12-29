import Jets.Skid
import Jets.Lists

namespace Jets
open C

abbrev CompareGate := Noun → Noun → Bool

def SortCalls {H : Type} (R : Runtime H) (slam : Slam H) (b : Ref)
    (xs : List Noun) (p : CompareGate) :=
  2 ≤ xs.length → ∀ x ∈ xs, ∀ y ∈ xs, Call R slam b (x ◃ y) (truth (p x y))

/-- Stable partition around the first element. No ordering laws needed. -/
def pivotSort (p : CompareGate) : Nat → List Noun → List Noun
  | 0, xs => xs
  | _+1, [] => []
  | n+1, x :: xs =>
    pivotSort p n (xs.filter (fun y => p y x)) ++
      x :: pivotSort p n (xs.filter (fun y => !(p y x)))

namespace Nock

def HasSort (ctx : Noun) := slot 12515326 ctx = some Battery.mkSkid ∧
  slot 12515316 ctx = some Battery.mkWeld

private def loop := body (match Battery.sort with
  | .cell _ (.cell _ k) => k
  | _ => 0)

private def test : Noun :=
  8 ◃ (0 ◃ 125) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ (0 ◃ 14) ◃ 0 ◃ 504) ◃ 0 ◃ 2

private def subject (xs : List Noun) (gate ctx : Noun) :=
  loop ◃ Battery.sort ◃ (list xs ◃ gate) ◃ ctx

private theorem capture {x y gate ctx v : Noun} {xs : List Noun}
    (run : Applies gate (y ◃ x) v) :
    Applies (test ◃ x ◃ subject (x :: xs) gate ctx) y v := by
  obtain ⟨bat, sample, env, rfl, ev⟩ := run
  exact ⟨test, x, _, rfl, .push (.axis rfl)
    (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl ev)⟩

variable {H : Type} {R : Runtime H} {slam : Slam H} {b : Ref} {xs : List Noun}
  {ctx : Noun} {p : CompareGate}

private theorem sort_iter (fuel : Nat) (fit : xs.length < fuel)
    (spec : SortCalls R slam b xs p) (h : HasSort ctx) :
    Eval (subject xs b.val ctx) loop (list (pivotSort p fuel xs)) := by
  induction fuel generalizing xs with
  | zero => omega
  | succ n ih =>
    cases xs with
    | nil => exact .yes (.same .const (.axis rfl)) .const
    | cons x xs =>
      have smaller (q : Noun → Bool) :
          Eval (subject (xs.filter q) b.val ctx) loop (list (pivotSort p n (xs.filter q))) :=
        ih (by have := List.length_filter_le q xs; simp at fit; omega)
          (fun big a ha z hz => spec (by have := List.length_filter_le q xs; simp; omega) a (.tail _ (List.mem_filter.mp ha).1)
            z (.tail _ (List.mem_filter.mp hz).1))
      let q := fun y => p y x
      have part := skid_gate (xs := xs) (gate := test ◃ x ◃ subject (x :: xs) b.val ctx)
        (p := q) (fun y m => capture (spec (by have := List.length_pos_of_mem m; simp; omega) y (.tail _ m) x (.head _)).nock) ctx
      rw [pivotSort]
      exact .no (.diff .const (.axis rfl) (by intro e; cases e))
        (.push (.push (.call (.axis rfl) h.1
          (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
          (.call (.set (.pair (.axis rfl) (.seq (.axis rfl)
            (.push (.axis rfl) (.pair .const (.axis rfl))))) (.axis rfl) rfl) rfl part))
          (.push (.call (.axis rfl) h.2
            (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
            (.call (.set (.pair
              (.seq (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (smaller q)))
              (.seq (.axis rfl) (.pair (.axis rfl)
                (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (smaller (fun y => !(q y)))))))
              (.axis rfl) rfl) rfl (weld_lists (pivotSort p n (xs.filter q))
                (x :: pivotSort p n (xs.filter (fun y => !(q y)))) ctx))))

theorem sort (spec : SortCalls R slam b xs p) (h : HasSort ctx) :
    Eval (Battery.sort ◃ (list xs ◃ b.val) ◃ ctx) Battery.sort
      (list (pivotSort p (xs.length+1) xs)) :=
  .seq (.set (.axis rfl) (.axis rfl) rfl)
    (.push .const (.call (.axis rfl) rfl (sort_iter _ (Nat.lt_succ_self _) spec h)))

end Nock
end Jets
