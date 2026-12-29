import Jets.Pointer
import Jets.CompareSource
import Jets.Lifted

namespace Jets.Fragment
open C

structure WeldUnit where
  start : Expr
  loop : Loop PtrAction
  close : PtrAction
  arg2 : Var
  arg3 : Var
  wrapper : Stmt
  owned : Stmt

def weldUnit : WeldUnit where
  start := .var .a
  loop := ⟨.t, [.cell .t .i .t, .extra (.link .lit .hed .tel),
    .extra (.write .hed (.gain .i)), .extra (.copy .lit .tel)]⟩
  close := .write .lit (.gain .b)
  arg2 := .a
  arg3 := .b
  wrapper := .ret (.call .a .b)
  owned := releaseBoth

def renderWeld (u : WeldUnit) : Bytes :=
  listHeaders ++ ascii% "u3_noun\nu3qb_weld(u3_noun a, u3_noun b)\n{\n" ++
  ascii% "  u3_noun  pro;\n  u3_noun* lit = &pro;\n\n  {\n" ++
  ascii% "    u3_noun* hed;\n    u3_noun* tel;\n    u3_noun    i, t = " ++
  u.start.print none ++ ascii% ";\n\n" ++
  u.loop.print PtrAction.print (ascii% "    ") (fun
    | .extra (.link ..) => ascii% "\n"
    | _ => []) ++
  ascii% "  }\n\n  " ++ u.close.print ++ ascii% "\n\n  return pro;\n}\n\n" ++
  ascii% "u3_noun\nu3wb_weld(u3_noun cor)\n{\n  u3_noun a, b;\n" ++
  ascii% "  u3x_mean(cor, {u3x_sam_2, &" ++ u.arg2.print ++ ascii% "}, {u3x_sam_3, &" ++
  u.arg3.print ++ ascii% "});\n" ++ u.wrapper.print .weld (ascii% "  ") ++
  ascii% "}\n\nu3_noun\nu3kb_weld(u3_noun a, u3_noun b)\n{\n" ++
  u.owned.print .weld (ascii% "  ") ++ ascii% "}\n"

def weldSource : Bytes := source% "b/weld.c"
set_option maxRecDepth 4096 in
theorem exact_weld : renderWeld weldUnit = weldSource := by rfl

variable {H : Type} (R : Runtime H)

/-- Drop block locals before the last store. Reading pro requires
    a complete chain, including when the loop never ran. -/
def weldExit (u : WeldUnit) (ρ : Frame) (s : Store) : Op H Ref := do
  let outer : Frame := fun v => if v = .a ∨ v = .b then ρ v else none
  let done ← ptrStep R u.close outer s.leave
  publish R done.draft

def runWeld (u : WeldUnit) (fuel : Nat) (a b : Ref) : Op H Ref := do
  let ρ := pairFrame a b
  let t ← localEval R ρ u.start
  runWhile R (ptrStep R) u.loop (weldExit R u) fuel (ρ.store .t t) Store.start

def entryWeld (u : WeldUnit) (fuel : Nat) (cor : Ref) : Op H Ref := do
  let (a,b) ← u3x_cell R (← sample R cor)
  let ρ := ((coreFrame cor).store u.arg2 a).store u.arg3 b
  exec R (runWeld R u fuel) ρ u.wrapper

def consumeWeld (u : WeldUnit) (fuel : Nat) (a b : Ref) : Op H Ref :=
  exec R (runWeld R u fuel) (pairFrame a b) u.owned

/-- The invariant only constrains lit and the outstanding gap.
    Last iteration's head and tail pointers may contain stale values. -/
theorem weld_loop_eq (fuel : Nat) (ρ : Frame) (s : Store) (t b : Ref) (fs : Frames)
    (ht : ρ .t = some t) (hb : ρ .b = some b)
    (gap : s.draft = .gap fs) (pos : s.ptr .lit = some (cursor fs)) :
    runWhile R (ptrStep R) weldUnit.loop (weldExit R weldUnit) fuel ρ s =
      weldLoop R fuel t b (.gap fs) (cursor fs) := by
  induction fuel generalizing ρ s t fs with
  | zero => rfl
  | succ fuel ih =>
    rw [runWhile,weldLoop]
    simp [weldUnit,weldExit,runActions,ptrStep,localEval,eval,load,ht,hb,Frame.store,
      Store.leave,Store.put,deref,linkAt,gap,pos,defcons,store]
    split
    · rfl
    · congr 1
      funext pair
      congr 1
      funext i
      congr 1
      funext v
      exact ih _ _ _ _ rfl (by simpa [Frame.store] using hb) rfl rfl

theorem weld_eq (fuel : Nat) (a b : Ref) :
    runWeld R weldUnit fuel a b = u3qb_weld R fuel a b := by
  simp [runWeld,localEval,eval,load,pairFrame,weldUnit]
  exact weld_loop_eq R _ _ _ _ _ [] rfl rfl rfl rfl

theorem weld_entry_eq (fuel : Nat) (cor : Ref) :
    entryWeld R weldUnit fuel cor = u3wb_weld R fuel cor := by
  rw [entryWeld,show runWeld R weldUnit fuel = u3qb_weld R fuel from funext fun x => funext (weld_eq R fuel x)]
  simp [weldUnit,exec,eval,load,Frame.store,u3wb_weld]

theorem weld_consume_eq (fuel : Nat) (a b : Ref) :
    consumeWeld R weldUnit fuel a b = u3kb_weld R fuel a b := by
  rw [consumeWeld,show runWeld R weldUnit fuel = u3qb_weld R fuel from funext fun x => funext (weld_eq R fuel x)]
  simp [weldUnit,releaseBoth,exec,eval,load,Frame.store,pairFrame,u3kb_weld]

end Jets.Fragment
