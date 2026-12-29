import Jets.API

/-! Executable semantics for the expression and statement fragment of C used in
    pkg/noun/jets/a/{lth,lte,gth,gte,min,max}.c. The grammar restricts
    binary worker calls to simple variable reads. Cell construction models
    both argument orders. There are no
    writes to locals within expressions or unsequenced runtime effects. -/
namespace Jets.Fragment

inductive Var where
  | cor | a | b | c | i | t
  deriving DecidableEq

/-- Automatic noun variables. An uninitialized local has no value.
    Storing a handle has no effect on its reference count. -/
abbrev Frame := Var → Option Ref

def Frame.store (ρ : Frame) (v : Var) (x : Ref) : Frame :=
  fun w => if w = v then some x else ρ w

def pairFrame (a b : Ref) : Frame
  | .a => some a
  | .b => some b
  | _ => none

def coreFrame (cor : Ref) : Frame
  | .cor => some cor
  | _ => none

/-- Signed comparisons only involve -1, 0, 1 and u3r_comp's signed
    result. All values fit a C int, and no arithmetic can overflow. -/
inductive Signed where
  | negOne | zero | one
  | compare (x y : Var)

inductive Rel where
  | eq | ne | lt | gt

inductive Test where
  | rel (lhs : Signed) (op : Rel) (rhs : Signed)
  | nonAtom (x : Var)
  | or (l r : Test)

inductive Expr where
  | var (v : Var)
  | sample (v : Var)
  | atom (x : Expr)
  | head (x : Expr)
  | tail (x : Expr)
  | null
  | cons (x y : Expr)
  | gain (v : Var)
  | loobean (p : Test)
  | cond (p : Test) (yes no : Expr)
  | call (x y : Var)
  | bail

/-- Continuations express C statement sequencing. Every branch returns.
    init introduces c in a consuming wrapper, set writes a declared local. -/
inductive Stmt where
  | ret (x : Expr)
  | set (v : Var) (x : Expr) (next : Stmt)
  | init (x : Expr) (next : Stmt)
  | lose (v : Var) (next : Stmt)
  | branch (p : Test) (yes no : Stmt)

/-- A translation unit contains one binary worker, its core wrapper,
    and optionally a consuming wrapper. The worker is not recursive. -/
structure UnitC where
  worker : Stmt
  wrapper : Stmt
  consuming : Option Stmt

variable {H : Type} (R : Runtime H)
abbrev Worker (H : Type) := Ref → Ref → Op H Ref

def load (ρ : Frame) (v : Var) : Op H Ref :=
  match ρ v with
  | none => failure
  | some x => pure x

def signed (ρ : Frame) : Signed → Op H Int
  | .negOne => pure (-1)
  | .zero => pure 0
  | .one => pure 1
  | .compare x y => do C.u3r_comp R (← load ρ x) (← load ρ y)

def relation (x y : Int) : Rel → Bool
  | .eq => decide (x = y)
  | .ne => decide (x ≠ y)
  | .lt => decide (x < y)
  | .gt => decide (x > y)

def test (ρ : Frame) : Test → Op H Bool
  | .rel l op r => do return relation (← signed R ρ l) (← signed R ρ r) op
  | .nonAtom v => do return !(C.isAtom (← load ρ v))
  | .or l r => do if ← test ρ l then return true else test ρ r

def eval (call : Worker H) (ρ : Frame) : Expr → Op H Ref
  | .var v => load ρ v
  | .sample v => do C.sample R (← load ρ v)
  | .atom x => do
    let a ← eval call ρ x
    if C.isAtom a then pure a else failure
  | .head x => do C.u3h R (← eval call ρ x)
  | .tail x => do C.u3t R (← eval call ρ x)
  | .null => pure nul
  | .cons x y => C.consM R (eval call ρ x) (eval call ρ y)
  | .gain v => do R.u3k (← load ρ v)
  | .loobean p => do return if ← test R ρ p then nul else .atom 1 0
  | .cond p y n => do if ← test R ρ p then eval call ρ y else eval call ρ n
  | .call x y => do call (← load ρ x) (← load ρ y)
  | .bail => failure

def exec (call : Worker H) (ρ : Frame) : Stmt → Op H Ref
  | .ret x => eval R call ρ x
  | .set v x next => do exec call (ρ.store v (← eval R call ρ x)) next
  | .init x next => do exec call (ρ.store .c (← eval R call ρ x)) next
  | .lose v next => do
    R.u3z (← load ρ v)
    exec call ρ next
  | .branch p y n => do if ← test R ρ p then exec call ρ y else exec call ρ n

def borrow (u : UnitC) (a b : Ref) : Op H Ref :=
  exec R (fun _ _ => failure) (pairFrame a b) u.worker

def entry (u : UnitC) (cor : Ref) : Op H Ref :=
  exec R (borrow R u) (coreFrame cor) u.wrapper

def consume (u : UnitC) (a b : Ref) : Op H Ref :=
  match u.consuming with
  | none => failure
  | some body => exec R (borrow R u) (pairFrame a b) body

end Jets.Fragment
