import Jets
import Jets.Ledger
import Lean.Elab.Command
import Lean.Util.CollectAxioms

namespace Jets.Checks

-- Check all the interfaces, including the reference-counting model, for
-- dependencies on placeholders, native evaluation or project axioms.
run_cmd do
  for name in [``Jets.lth, ``Jets.min, ``Jets.min_owned, ``Jets.flop, ``Jets.flop_owned,
               ``Jets.dor, ``Jets.tap, ``Jets.tap_owned,
               ``Entry.lth, ``Entry.min, ``Entry.flop, ``Entry.dor, ``Entry.tap,
               ``C.compare_words, ``Ledger.laws] do
    for ax in ← Lean.collectAxioms name do
      unless [``propext, ``Quot.sound, ``Classical.choice].contains ax do
        throwError "{name} depends on unexpected axiom {ax}"

-- Construct small witnesses for the context hypotheses independently of
-- Vere. 2398 and 2399 are the two children of 1199.
private def embed : Nat → Nat → Noun → Noun
  | 0, _, v => v
  | k+1, n, v => embed k (n/2) (if n%2 = 0 then v ◃ 0 else 0 ◃ v)

example : ∃ ctx, Nock.HasLth ctx :=
  ⟨embed 10 1199 (Battery.mkDec ◃ Battery.mkLth), rfl, rfl⟩

example : ∃ ctx, Nock.slot 1564411 ctx = some Battery.mkHomo :=
  ⟨embed 20 1564411 Battery.mkHomo, rfl⟩

private def R := Ledger.runtime (fun _ => false)
private def x := Ref.atom (2^80) 1
private def single := Ref.cell 2 x nul

-- A borrowed child is readable, but skipping u3k before u3nc fails.
example : (R.u3nc x nul).run ⟨[single], 3⟩ = none := by rfl
example : (C.u3kb_flop R 2 single).run ⟨[single], 3⟩ =
    some (.cell 3 x nul, ⟨[.cell 3 x nul], 4⟩) := by rfl

-- Aliasing does not turn two releases into one. The "k" call consumes two
-- input credits and must keep one for the result.
example : (C.u3ka_min R x x).run ⟨[x, x], 2⟩ = some (x, ⟨[x], 2⟩) := by rfl
example : (C.u3ka_min R x x).run ⟨[x], 2⟩ = some (x, ⟨[], 2⟩) := by rfl
example : (R.u3z x).run ⟨[], 2⟩ = none := by rfl

-- Distinct handles for equal heads can be unified. The tails decide.
private def lhs := Ref.cell 3 x (.atom 5 0)
private def rhs := Ref.cell 4 (.atom (2^80) 2) (.atom 4 0)
example : (C.u3qc_dor R lhs rhs).run ⟨[lhs, rhs], 5⟩ =
    some (.atom 1 0, ⟨[lhs, rhs], 5⟩) := by rfl

-- Exercise both orders at a node with a nonempty left subtree.
private def leafNode := Ref.cell 2 x (.cell 3 nul nul)
private def tree := Ref.cell 4 x (.cell 5 leafNode nul)
private def result := Ref.cell 7 x (.cell 6 x nul)
example (order : Bool) :
    (C.u3kdi_tap (Ledger.runtime (fun _ => order)) 3 tree).run ⟨[tree], 6⟩ =
      some (result, ⟨[result], 8⟩) := by cases order <;> rfl

-- Malformed input is outside the ++flop theorem.
example : (C.u3qb_flop R 1 x).run ⟨[x], 2⟩ = none := by rfl

end Jets.Checks
