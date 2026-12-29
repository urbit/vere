import Jets.CompareSource
import Jets.Lifted

/-! Translation validation. These equations quantify over the entire
    runtime, including failing executions. No primitive laws are used. -/
namespace Jets.Fragment
open C
variable {H : Type} (R : Runtime H)

def lifted : Arm → Worker H
  | .lth => u3qa_lth R
  | .lte => u3qa_lte R
  | .gth => u3qa_gth R
  | .gte => u3qa_gte R
  | .min => u3qa_min R
  | .max => u3qa_max R

def wrapped : Arm → Ref → Op H Ref
  | .lth => u3wa_lth R
  | .lte => u3wa_lte R
  | .gth => u3wa_gth R
  | .gte => u3wa_gte R
  | .min => u3wa_min R
  | .max => u3wa_max R

def owned : Arm → Option (Worker H)
  | .gth => some (u3ka_gth R)
  | .lte => some (u3ka_lte R)
  | .min => some (u3ka_min R)
  | .max => some (u3ka_max R)
  | _ => none

theorem worker_eq (arm : Arm) : borrow R arm.unit = lifted R arm := by
  funext a b
  cases arm <;>
    simp [borrow, Arm.unit, exec, eval, test, signed, relation, load, pairFrame, lifted,
      u3qa_lth, u3qa_lte, u3qa_gth, u3qa_gte, u3qa_min, u3qa_max, flag]

private theorem wrapper_eq (arm : Arm) : arm.unit.wrapper = checkAtoms := by cases arm <;> rfl

private theorem wrapper_run (q : Worker H) (cor : Ref) :
    exec R q (coreFrame cor) checkAtoms = (do
      let a ← u3h R (← u3h R (← u3t R cor))
      let b ← u3t R (← u3h R (← u3t R cor))
      if isAtom b = false ∨ isAtom a = false then failure else q a b) := by
  have guard (a b : Ref) :
      ((if isAtom b = false then pure true else pure (!isAtom a)) >>=
        fun stop => if stop then failure else q a b) =
      (if isAtom b = false ∨ isAtom a = false then failure else q a b) := by
    cases a <;> cases b <;> rfl
  simp [checkAtoms,exec,eval,test,load,Frame.store,coreFrame,guard]

theorem entry_eq (arm : Arm) : entry R arm.unit = wrapped R arm := by
  funext cor
  rw [entry,wrapper_eq,worker_eq,wrapper_run]
  cases arm <;> rfl

theorem consuming_eq (arm : Arm) :
    arm.unit.consuming.map (fun _ => consume R arm.unit) = owned R arm := by
  have step (q : Worker H) (a b : Ref) :
      exec R q (pairFrame a b) releaseBoth = (do
        let c ← q a b
        R.u3z a
        R.u3z b
        pure c) := by
    simp [exec,releaseBoth,eval,load,Frame.store,pairFrame]
  have call (a b : Ref) (body : arm.unit.consuming = some releaseBoth) :
      consume R arm.unit a b = (do
        let c ← lifted R arm a b
        R.u3z a
        R.u3z b
        pure c) := by rw [consume,body,worker_eq]; exact step _ _ _
  cases arm
  all_goals first | rfl | exact congrArg some (funext fun a => funext fun b => call a b rfl)

end Jets.Fragment
