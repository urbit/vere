import Jets.ListLoop
import Jets.Lifted

namespace Jets.Fragment

structure FlopUnit where
  start : Expr
  initial : Expr
  loop : Loop Empty
  result : Expr
  sample : Expr
  argument : Var
  release : Var
  saved : Var

def flopUnit : FlopUnit where
  start := .var .a
  initial := .null
  loop := ⟨.t, [.cell .t .i .t, .assign .b (.cons (.gain .i) (.var .b))]⟩
  result := .var .b
  sample := .sample .cor
  argument := .a
  release := .a
  saved := .b

def renderFlop (u : FlopUnit) : Bytes :=
  listHeaders ++ ascii% "u3_noun\nu3qb_flop(u3_noun a)\n{\n  u3_noun i, t = " ++
  u.start.print none ++ ascii% ", b = " ++ u.initial.print none ++ ascii% ";\n\n" ++
  u.loop.print Empty.elim (ascii% "  ") ++ ascii% "\n  return " ++ u.result.print none ++
  ascii% ";\n}\n\nu3_noun\nu3wb_flop(u3_noun cor)\n{\n  return u3qb_flop(" ++
  u.sample.print none ++ ascii% ");\n}\n\nu3_noun\nu3kb_flop(u3_noun a)\n{\n" ++
  ascii% "  u3_noun b = u3qb_flop(" ++ u.argument.print ++ ascii% ");\n  u3z(" ++
  u.release.print ++ ascii% ");\n  return " ++ u.saved.print ++ ascii% ";\n}\n"

def flopSource : Bytes := source% "b/flop.c"
set_option maxRecDepth 4096 in
theorem exact_flop : renderFlop flopUnit = flopSource := by rfl

variable {H : Type} (R : Runtime H)

def unaryFrame (a : Ref) : Frame
  | .a => some a
  | _ => none

def flopExit (u : FlopUnit) (ρ : Frame) (_ : Unit) := localEval R ρ u.result

def runFlop (u : FlopUnit) (fuel : Nat) (a : Ref) : Op H Ref := do
  let ρ := unaryFrame a
  let ρ := ρ.store .t (← localEval R ρ u.start)
  let ρ := ρ.store .b (← localEval R ρ u.initial)
  runWhile R Empty.elim u.loop (flopExit R u) fuel ρ ()

def entryFlop (u : FlopUnit) (fuel : Nat) (cor : Ref) : Op H Ref := do
  runFlop R u fuel (← localEval R (coreFrame cor) u.sample)

def consumeFlop (u : FlopUnit) (fuel : Nat) (a : Ref) : Op H Ref := do
  let ρ := unaryFrame a
  let ρ := ρ.store .b (← runFlop R u fuel (← load ρ u.argument))
  R.u3z (← load ρ u.release)
  load ρ u.saved

/-- Only the cursor and accumulator need to survive a loop back edge.
    The next cell projection overwrites i before its next use. -/
theorem flop_loop_eq (fuel : Nat) (ρ : Frame) (t b : Ref)
    (ht : ρ .t = some t) (hb : ρ .b = some b) :
    runWhile R Empty.elim flopUnit.loop (flopExit R flopUnit) fuel ρ () =
      C.flopLoop R fuel t b := by
  induction fuel generalizing ρ t b with
  | zero => rfl
  | succ fuel ih =>
    rw [runWhile,C.flopLoop]
    simp [flopUnit,flopExit,runActions,localEval,eval,load,ht,hb,Frame.store]
    split
    · rfl
    · congr 1
      funext p
      congr 1
      funext r
      exact ih _ _ _ rfl rfl

theorem flop_eq (fuel : Nat) (a : Ref) :
    runFlop R flopUnit fuel a = C.u3qb_flop R fuel a := by
  simp [runFlop,localEval,eval,load,unaryFrame,flopUnit]
  exact flop_loop_eq R _ _ _ _ rfl rfl

theorem flop_entry_eq (fuel : Nat) (cor : Ref) :
    entryFlop R flopUnit fuel cor = C.u3wb_flop R fuel cor := by
  simp only [entryFlop,flop_eq]; simp [C.u3wb_flop,localEval,eval,load,coreFrame,flopUnit]

theorem flop_consume_eq (fuel : Nat) (a : Ref) :
    consumeFlop R flopUnit fuel a = C.u3kb_flop R fuel a := by
  simp only [consumeFlop,flop_eq]; simp [C.u3kb_flop,load,unaryFrame,Frame.store,flopUnit]

end Jets.Fragment
