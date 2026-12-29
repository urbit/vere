import Jets.Fragment
import Jets.SourceBytes

/-! Exact concrete syntax for the accepted fragment. There are no
    verbatim body strings or user-supplied operator or variable names.
    Only the concrete units with checked source equations are used. -/
namespace Jets.Fragment

inductive Arm where
  | lth | lte | gth | gte | min | max

def Arm.name : Arm → Bytes
  | .lth => ascii% "lth"
  | .lte => ascii% "lte"
  | .gth => ascii% "gth"
  | .gte => ascii% "gte"
  | .min => ascii% "min"
  | .max => ascii% "max"

def Var.print : Var → Bytes
  | .i => ascii% "i"
  | .t => ascii% "t"
  | .cor => ascii% "cor"
  | .a => ascii% "a"
  | .b => ascii% "b"
  | .c => ascii% "c"

def Signed.print : Signed → Bytes
  | .negOne => ascii% "-1"
  | .zero => ascii% "0"
  | .one => ascii% "1"
  | .compare x y => ascii% "u3r_comp(" ++ x.print ++ ascii% ", " ++ y.print ++ ascii% ")"

def Rel.print : Rel → Bytes
  | .eq => ascii% " == "
  | .ne => ascii% " != "
  | .lt => ascii% " < "
  | .gt => ascii% " > "

def Test.print : Test → Bytes
  | .rel x op y => x.print ++ op.print ++ y.print
  | .nonAtom x => ascii% "(c3n == u3ud(" ++ x.print ++ ascii% "))"
  | .or p q => p.print ++ ascii% "\n     || " ++ q.print

inductive Target where
  | comparison (arm : Arm)
  | weld
  | sort

def Target.name : Target → Bytes
  | .comparison arm => ascii% "u3qa_" ++ arm.name
  | .weld => ascii% "u3qb_weld"
  | .sort => ascii% "u3qb_sort"

def Expr.print (arm : Option Target) : Expr → Bytes
  | .var v => v.print
  | .sample v => ascii% "u3x_at(u3x_sam, " ++ v.print ++ ascii% ")"
  | .atom x => ascii% "u3x_atom(" ++ x.print arm ++ ascii% ")"
  | .head x => ascii% "u3h(" ++ x.print arm ++ ascii% ")"
  | .tail x => ascii% "u3t(" ++ x.print arm ++ ascii% ")"
  | .null => ascii% "u3_nul"
  | .cons x y => ascii% "u3nc(" ++ x.print arm ++ ascii% ", " ++ y.print arm ++ ascii% ")"
  | .gain v => ascii% "u3k(" ++ v.print ++ ascii% ")"
  | .loobean p => ascii% "__( " ++ p.print ++ ascii% " )"
  | .cond p y n => ascii% "( " ++ p.print ++ ascii% " ) ? " ++ y.print arm ++ ascii% " : " ++ n.print arm
  | .call x y =>
    match arm with
    | none => ascii% "<unbound call>" -- No binary worker in this translation unit.
    | some fn => fn.name ++ ascii% "(" ++ x.print ++ ascii% ", " ++ y.print ++ ascii% ")"
  | .bail => ascii% "u3m_bail(c3__fail)"

def Stmt.print (arm : Target) (indent : Bytes) : Stmt → Bytes
  | .ret x => indent ++ ascii% "return " ++ x.print arm ++ ascii% ";\n"
  | .set v x next => indent ++ v.print ++ ascii% " = " ++ x.print arm ++ ascii% ";\n" ++
      next.print arm indent
  | .init x next => indent ++ ascii% "u3_noun c = " ++ x.print arm ++ ascii% ";\n" ++
      next.print arm indent
  | .lose v next => indent ++ ascii% "u3z(" ++ v.print ++ ascii% ");" ++
      (match next with
       | .lose .. => next.print arm (ascii% " ")
       | _ => ascii% "\n" ++ next.print arm (ascii% "  "))
  | .branch p y n => ascii% "\n" ++ indent ++ ascii% "if (  " ++ p.print ++
      ascii% " )\n  {\n" ++ y.print arm (ascii% "    ") ++ ascii% "  }\n  else {\n" ++
      n.print arm (ascii% "    ") ++ ascii% "  }\n"

def render (arm : Arm) (u : UnitC) : Bytes :=
  ascii% "/// @file\n\n" ++
  (if u.consuming.isSome then ascii% "#include \"jets/k.h\"\n" else []) ++
  ascii% "#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n" ++
  ascii% "u3_noun\nu3qa_" ++ arm.name ++ ascii% "(u3_atom a, u3_atom b)\n{\n" ++
  u.worker.print (.comparison arm) (ascii% "  ") ++ ascii% "}\n\nu3_noun\nu3wa_" ++ arm.name ++
  ascii% "(u3_noun cor)\n{\n  u3_noun a, b;\n\n" ++
  u.wrapper.print (.comparison arm) (ascii% "  ") ++ ascii% "}\n" ++
  match u.consuming with
  | none => []
  | some body =>
    ascii% "\nu3_noun\nu3ka_" ++ arm.name ++ ascii% "(u3_noun a, u3_noun b)\n{\n" ++
    body.print (.comparison arm) (ascii% "  ") ++ ascii% "}\n"

end Jets.Fragment
