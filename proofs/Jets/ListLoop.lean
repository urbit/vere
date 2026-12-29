import Jets.Render

namespace Jets.Fragment

/-- Straight-line loop bodies. Extra statements can operate on a
    separate store (e.g. pointer locals and unpublished cells). -/
inductive Action (α : Type) where
  | cell (src head tail : Var)
  | assign (dst : Var) (rhs : Expr)
  | extra (op : α)

structure Loop (α : Type) where
  testVar : Var
  body : List (Action α)

variable {H α σ : Type}
abbrev Effect (H α σ : Type) := α → Frame → σ → Op H σ

def localEval (R : Runtime H) := eval R (fun _ _ => failure)

def runActions (R : Runtime H) (effect : Effect H α σ) :
    List (Action α) → Frame → σ → Op H (Frame × σ)
  | [], ρ, s => pure (ρ,s)
  | .cell src hd tl :: rest, ρ, s => do
    -- Read the source before writing either output, including when src = tl.
    let (i,t) ← C.u3x_cell R (← load ρ src)
    runActions R effect rest ((ρ.store hd i).store tl t) s
  | .assign v rhs :: rest, ρ, s => do
    let x ← localEval R ρ rhs
    runActions R effect rest (ρ.store v x) s
  | .extra op :: rest, ρ, s => do
    runActions R effect rest ρ (← effect op ρ s)

/-- Fuel counts guard evaluations, including the final false guard. -/
def runWhile (R : Runtime H) (effect : Effect H α σ) (loop : Loop α)
    (exit : Frame → σ → Op H Ref) : Nat → Frame → σ → Op H Ref
  | 0, _, _ => failure
  | fuel+1, ρ, s => do
    let t ← load ρ loop.testVar
    if (0 : Noun) ≠ t.val then
      let (ρ',s') ← runActions R effect loop.body ρ s
      runWhile R effect loop exit fuel ρ' s'
    else exit ρ s

def Action.print (extra : α → Bytes) : Action α → Bytes
  | .cell src hd tl => ascii% "u3x_cell(" ++ src.print ++ ascii% ", &" ++ hd.print ++
      ascii% ", &" ++ tl.print ++ ascii% ");"
  | .assign v rhs => v.print ++ ascii% " = " ++ rhs.print none ++ ascii% ";"
  | .extra op => extra op

def Loop.print (extra : α → Bytes) (indent : Bytes) (loop : Loop α)
    (before : Action α → Bytes := fun _ => []) : Bytes :=
  indent ++ ascii% "while ( u3_nul != " ++ loop.testVar.print ++ ascii% " ) {\n" ++
    loop.body.flatMap (fun op => before op ++ indent ++ ascii% "  " ++ op.print extra ++ ascii% "\n") ++
    indent ++ ascii% "}\n"

def listHeaders : Bytes :=
  ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n"

end Jets.Fragment
