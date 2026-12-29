import Jets.Render
import Jets.Axes

/-! Extension for an unsigned local, a guarded subtraction and a
    promoted bit. The result 2 + c3_b is always a direct noun. -/
namespace Jets.Fragment

inductive WordExpr where
  | met (x : Var)
  | localMet
  | minusTwo (x : WordExpr)

inductive WordStmt where
  | init (x : WordExpr) (next : WordStmt)
  | belowTwo (x : WordExpr) (yes no : WordStmt)
  | exit
  | twoPlusBit (index : WordExpr) (arg : Var)

structure Unary where
  body : WordStmt
  arg : Expr

variable {H : Type} (R : Runtime H)

def word (ρ : Frame) (m : Option Nat) : WordExpr → Op H Nat
  | .met v => do
    let .atom n _ ← R.read (← load ρ v) | failure
    let size := blocks 0 n
    if size < R.wordMod then pure size else failure
  | .localMet => match m with
    | some n => pure n
    | none => failure
  | .minusTwo x => do return ((← word ρ m x) + R.wordMod - 2) % R.wordMod

def runWord (ρ : Frame) (m : Option Nat) : WordStmt → Op H Ref
  | .init x next => do runWord ρ (some (← word R ρ m x)) next
  | .belowTwo x y n => do
    if 2 > (← word R ρ m x) then runWord ρ m y else runWord ρ m n
  | .exit => failure
  | .twoPlusBit idx v => do
    let i ← word R ρ m idx
    let .atom n _ ← R.read (← load ρ v) | failure
    return .atom (2 + (n.testBit i).toNat) 0

def unaryEntry (u : Unary) (cor : Ref) : Op H Ref := do
  let a ← eval R (fun _ _ => failure) (coreFrame cor) u.arg
  runWord R (fun v => if v = .a then some a else none) none u.body

def WordExpr.print : WordExpr → Bytes
  | .met v => ascii% "u3r_met(0, " ++ v.print ++ ascii% ")"
  | .localMet => ascii% "met_w"
  | .minusTwo x => ascii% "(" ++ x.print ++ ascii% " - 2)"

def WordStmt.print : WordStmt → Bytes
  | .init x next => ascii% "  c3_w met_w = " ++ x.print ++ ascii% ";\n\n" ++ next.print
  | .belowTwo x y n => ascii% "  if ( 2 > " ++ x.print ++ ascii% " ) {\n" ++ y.print ++
      ascii% "  }\n  else {\n" ++ n.print ++ ascii% "  }\n"
  | .exit => ascii% "    return u3m_bail(c3__exit);\n"
  | .twoPlusBit idx v => ascii% "    return 2 + u3r_bit(" ++ idx.print ++ ascii% ", " ++
      v.print ++ ascii% ");\n"

def renderCap (u : Unary) : Bytes :=
  ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n" ++
  ascii% "u3_noun\nu3qc_cap(u3_atom a)\n{\n" ++ u.body.print ++
  ascii% "}\n\nu3_noun\nu3wc_cap(u3_noun cor)\n{\n  return u3qc_cap(" ++
  u.arg.print none ++ ascii% ");\n}\n"

def capUnit : Unary where
  body := .init (.met .a) (.belowTwo .localMet .exit (.twoPlusBit (.minusTwo .localMet) .a))
  arg := .atom (.sample .cor)

def capSource : Bytes := source% "c/cap.c"
set_option maxRecDepth 2048 in
theorem exact_cap : renderCap capUnit = capSource := by rfl

private theorem bit_value (n k : Nat) : (n.testBit k).toNat = n / 2^k % 2 := by
  rw [Nat.testBit_eq_decide_div_mod_eq]
  by_cases one : n / 2^k % 2 = 1
  · simp [one]
  simp [one]; omega

open C
theorem cap_correct {s : H} {rs : List Ref} {cor : Ref} {n k : Nat} {ctx : Noun}
    (M : Laws R) (own : Own R s rs) (live : Live rs cor)
    (input : cor.val = Battery.cap ◃ .atom n ◃ ctx)
    (context : Nock.AxisCtx ctx) (len : blocks 0 n = k+2) (fit : blocks 0 n < R.wordMod) :
    renderCap capUnit = capSource ∧
    Equivalent R s (unaryEntry R capUnit cor) rs cor.val Battery.cap := by
  refine ⟨exact_cap, Entry.replace (Entry.cap context own live M input len fit) ?_⟩
  obtain ⟨_,_,_,_,_,rfl,va⟩ := Entry.unary input
  obtain ⟨_,rfl⟩ := Entry.atom va
  rw [len] at fit
  have offset : (k+2 + R.wordMod - 2) % R.wordMod = k := by
    rw [show k+2+R.wordMod-2 = k+R.wordMod by omega, Nat.add_mod_right,Nat.mod_eq_of_lt (by omega)]
  simp [unaryEntry,capUnit,eval,coreFrame,load,runWord,word,unaryJet,u3qc_cap,
    sample,u3h,u3t,isAtom,StateT.run_bind,read_cell M own live,read_cell M own live.tail,
    M.read own live.tail.head,len,fit,show ¬ k+2 < 2 by omega,offset,bit_value]

end Jets.Fragment
