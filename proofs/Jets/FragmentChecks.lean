import Jets.Fragment
import Jets.Ledger

namespace Jets.Fragment

private def R := Ledger.runtime (fun _ => false)
private def empty : Ledger.State := ⟨[],1,[]⟩
private def x := Ref.atom (2^70) 1
private def bad : Worker Ledger.State := fun _ _ => failure

-- Uninitialized reads fail, including on a reachable RHS of ||.
example : (load (coreFrame nul) .a).run empty = none := by rfl
example : (test R (coreFrame nul) (.or (.nonAtom .cor) (.nonAtom .b))).run empty = none := by rfl
example : (test R (coreFrame (.cell 1 nul nul))
    (.or (.nonAtom .cor) (.nonAtom .b))).run empty = some (true,empty) := by rfl

-- Only the selected arm of ?: retains a reference. Two locals can alias.
example : (eval R bad (pairFrame x x)
    (.cond (.rel .one .gt .zero) (.gain .a) (.gain .b))).run ⟨[x],2,[]⟩ =
    some (x,⟨[x,x],2,[]⟩) := by rfl

-- A local copy does not mint another reference. Releasing both fails.
example : (exec R bad (pairFrame x nul)
    (.init (.var .a) (.lose .a (.lose .c (.ret (.var .b)))))).run ⟨[x],2,[]⟩ =
    none := by rfl

end Jets.Fragment
