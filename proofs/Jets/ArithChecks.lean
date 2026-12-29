import Jets.CarrySource
import Jets.MulSource
import Jets.DivSource
import Jets.Ledger

namespace Jets.Fragment.Arith.Tests

/-- Executable test double for the contracts. No linked GMP code runs. -/
def fake : GMP where
  mul1 a n d := (a*d % L^n,a*d / L^n)
  mul a _ b _ := a*b
  divrem1 a _ d := (a/d,a%d)
  mod1 a _ d := a%d
  tdiv a _ b _ := (a/b,a%b)

example : GmpLaws fake := by constructor <;> intros <;> rfl

private def R := Ledger.runtime (fun _ => true)

-- The extra bit is sometimes a whole new word.
example : addBuffer 5 (W-1) 1 true = some W := by rfl
example : addBuffer 6 (L^2-1) 1 true = some (L^2) := by rfl
example : addWords W true 1 1 1 (W-1) 1 0 = none := by rfl
example : subWords L true 3 1 (L^2) 1 0 = some (L^2-1) := by rfl
example : subWords W true 1 1 0 1 0 = none := by rfl

-- The output can alias a consumed operand.
example : (consumeBoth R wrappers (runAdd R R.u3i_word addCode 5) nul (.atom W 1)).run
    ⟨[.atom W 1],2,[]⟩ = some (.atom W 1,⟨[.atom W 1],2,[]⟩) := by rfl
example : (runDec R R.u3i_word decCode 5 0 0).run ⟨[],1,[]⟩ = none := by rfl
example : (runDec R R.u3i_word decCode 5 W 1).run ⟨[.atom W 1],2,[]⟩ =
    some (.atom (W-1) 2,⟨[.atom (W-1) 2,.atom W 1],3,[]⟩) := by rfl

example : scratch.usable 96 = true := by rfl
example : ({scratch with release := false} : Scratch).usable 97 = false := by rfl
example : ({scratch with clear := false} : Scratch).load 3 W = none := by rfl
example : packedMul fake scratch mulCode (W+1) (L+1) = some ((W+1)*(L+1)) := by rfl
example : packedMul fake scratch {mulCode with order32 := false} (W+1) (L+1) = none := by rfl
example : wideMul fake {mulCode with high64 := false} (L-1) 2 = none := by rfl
example : product fake scratch mulCode 6 0 0 (L^2) 1 = some 0 := by rfl
example : product fake scratch mulCode 5 (W+1) 1 3 0 = some ((W+1)*3) := by rfl

example : shortDiv fake true 5 (W^2+2) 3 = some ((W^2+2)/3) := by rfl
example : shortDiv fake false 6 (L+3) 5 = some ((L+3)%5) := by rfl
example : longDiv fake scratch divideCode true 5 (L^2+3) (W+1) =
    some ((L^2+3)/(W+1)) := by rfl
example : longDiv fake scratch {divideCode with release := false} true 5 (L^2+3) (W+1) =
    none := by rfl
example : longDiv fake scratch {divideCode with freeQ := false} false 6 (L^2+3) (L+1) =
    none := by rfl
example : longDiv fake scratch {divideCode with freeR := false} true 6 (L^2+3) (L+1) =
    none := by rfl
example : (divide R R.u3i_word fake scratch divideCode false 5 W 1 (W+1) 2).run
    ⟨[.atom W 1,.atom (W+1) 2],3,[]⟩ =
    some (.atom W 1,⟨[.atom W 1,.atom W 1,.atom (W+1) 2],3,[]⟩) := by rfl

end Jets.Fragment.Arith.Tests
