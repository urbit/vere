import Jets.WeldSource
import Jets.FlopSource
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

private def single := Ref.cell 2 x nul
private def pair := Ref.cell 3 (.atom 7 0) single
private def reversed := Ref.cell 5 x (.cell 4 (.atom 7 0) nul)

-- Both evaluation orders, a shared head and the final guard check.
example : (runFlop R flopUnit 3 pair).run ⟨[pair],4,[]⟩ =
    some (reversed,⟨[reversed,pair],6,[]⟩) := by rfl
example : (consumeFlop (Ledger.runtime (fun _ => true)) flopUnit 3 pair).run ⟨[pair],4,[]⟩ =
    some (reversed,⟨[reversed],6,[]⟩) := by rfl
example : (runFlop R flopUnit 2 pair).run ⟨[pair],4,[]⟩ = none := by rfl
example : (runFlop R flopUnit 1 nul).run empty = some (nul,empty) := by rfl

-- An alias of the left list's tail is also the suffix. Reservation 4
-- belongs to the caller and must remain pending after both new cells.
private def joined := Ref.cell 5 (.atom 7 0) (.cell 6 x single)
example : (runWeld R weldUnit 3 pair single).run ⟨[pair],4,[4]⟩ =
    some (joined,⟨[joined,pair],7,[4]⟩) := by rfl
example : (consumeWeld R weldUnit 3 pair single).run ⟨[pair,single],4,[4]⟩ =
    some (joined,⟨[joined],7,[4]⟩) := by rfl
example : (consumeWeld R weldUnit 1 nul single).run ⟨[single],3,[]⟩ =
    some (single,⟨[single],3,[]⟩) := by rfl

-- Reuse the interpreter on faulty syntax trees. Each should get stuck.
private def broken (ops : List (Action PtrAction)) : WeldUnit :=
  { weldUnit with loop := ⟨.t,[.cell .t .i .t,.extra (.link .lit .hed .tel)] ++ ops⟩ }

-- Skipping the head store leaves a blank cell, even if lit is advanced.
example : (runWeld R (broken [.extra (.copy .lit .tel)]) 2 single nul).run
    ⟨[single],3,[]⟩ = none := by rfl
-- Returning to an already initialized head is not a valid tail store.
example : (runWeld R (broken [.extra (.write .hed (.gain .i)),.extra (.copy .lit .hed)])
    2 single nul).run ⟨[single],3,[]⟩ = none := by rfl
-- tel itself is out of scope at the final store.
example : (runWeld R { weldUnit with close := .write .tel (.gain .b) }
    2 single nul).run ⟨[single],3,[]⟩ = none := by rfl
-- Without a suffix write the chain cannot be published.
example : (runWeld R { weldUnit with close := .copy .lit .lit }
    2 single nul).run ⟨[single],3,[]⟩ = none := by rfl

end Jets.Fragment
