import Jets.QuickSource
import Jets.ListLoop
import Jets.Sort

namespace Jets.Fragment
open Workspace C

inductive Field where
  | hed | tel

def Field.get (x t : Ref) : Field → Ref
  | .hed => x
  | .tel => t

structure SortUnit where
  split : Partition
  start : Field
  advance : Field
  singletonGain : Bool
  block : Allocation
  element : Field
  gain : Bool
  next : Field
  prepend : Bool
  fast : Expr
  prepare : Expr
  argument : Var
  lose : Bool
  wrapper : Stmt

def sortUnit : SortUnit where
  split := partition
  start := .tel
  advance := .tel
  singletonGain := true
  block := layout
  element := .hed
  gain := true
  next := .tel
  prepend := true
  fast := .gain .a
  prepare := .gain .b
  argument := .a
  lose := true
  wrapper := .set .a (.head (.head (.tail (.var .cor))))
    (.set .b (.tail (.head (.tail (.var .cor)))) (.ret (.call .a .b)))

variable {H : Type} (R : Runtime H) (slam : Slam H) (abi : Raw.Layout)

def Field.project : Field → Ref → Op H Ref
  | .hed => u3h R
  | .tel => u3t R

def countLoop (field : Field) : Nat → Ref → Nat → Op H Nat
  | 0, _, _ => failure
  | fuel+1, t, n => do
    if 0 = t.val then pure n else
      countLoop field fuel (← field.project R t) ((n+1) % R.wordMod)

def retainIf (gain : Bool) (x : Ref) : Op H Ref :=
  if gain then R.u3k x else pure x

/-- One output slot per iteration. Projecting through cel_u uses the
    runtime's cell read on the list validated by the counting pass. -/
def loadLoop (u : SortUnit) : Nat → Ref → Op H (List Ref)
  | 0, _ => pure []
  | n+1, a => do
    let (x,t) ← u3x_cell R a
    let v ← retainIf R u.gain (u.element.get x t)
    pure (v :: (← loadLoop u n (u.next.get x t)))

/-- Descending loop. Process the higher indices before consuming
    the current slot. The final false i_w-- leaves a dead local. -/
def buildLoop (u : SortUnit) : List Ref → Op H Ref
  | [] => pure nul
  | x :: xs => do
    let pro ← buildLoop u xs
    if u.prepend then R.u3nc x pro else R.u3nc pro x

def runArray (u : SortUnit) (fuel : Nat) (a b : Ref) (cap : Nat) : Op H Ref := do
  let arr ← loadLoop R u cap a
  let out ← runQuick R slam u.split abi.bytes cap b fuel 0 arr
  buildLoop R u out

def runBody (u : SortUnit) (fuel : Nat) (a b : Ref) : Op H Ref := do
  if 0 = a.val then return nul
  let len ← countLoop R u.advance fuel (← u.start.project R a) 1
  if len = 1 then retainIf R u.singletonGain a else
    scope u.block abi len (runArray R slam abi u fuel a b)

def runSort (u : SortUnit) (fuel : Nat) (a b : Ref) : Op H Ref := do
  let ρ := pairFrame a b
  if 0 = a.val then return ← localEval R ρ u.fast
  if 0 = (← u3t R a).val then return ← localEval R ρ u.fast
  let site ← localEval R ρ u.prepare
  let pro ← runBody R slam abi u fuel (← load ρ u.argument) site
  if u.lose then R.u3z site
  pure pro

def entrySort (u : SortUnit) (fuel : Nat) (cor : Ref) : Op H Ref :=
  exec R (runSort R slam abi u fuel) (coreFrame cor) u.wrapper

theorem count_eq (fuel : Nat) (t : Ref) (n : Nat) :
    countLoop R .tel fuel t n = measureSort R fuel t n := by
  induction fuel generalizing t n with
  | zero => rfl
  | succ fuel ih => simp only [countLoop, measureSort, Field.project, ih]

theorem load_eq (n : Nat) (a : Ref) : loadLoop R sortUnit n a = loadSort R n a := by
  induction n generalizing a with
  | zero => rfl
  | succ n ih => simp only [loadLoop, loadSort, ih]; rfl

theorem build_eq (xs : List Ref) : buildLoop R sortUnit xs = unloadSort R xs := by
  induction xs with
  | nil => rfl
  | cons x xs ih => rw [buildLoop, unloadSort, ih]; rfl

variable {abi} (hw : 0 < abi.bytes)
include hw

theorem array_eq (fuel : Nat) (a b : Ref) :
    runArray R slam abi sortUnit fuel a b = sortWork R slam fuel a b := by
  funext cap
  simp only [runArray, sortWork, load_eq, build_eq, show sortUnit.split = partition from rfl,
    quick_eq R slam hw]

theorem body_eq (fuel : Nat) (a b : Ref) :
    runBody R slam abi sortUnit fuel a b = sortBody R slam abi fuel a b := by
  simp only [runBody, sortBody, array_eq R slam hw, show sortUnit.block = layout from rfl,
    scope_eq, show sortUnit.advance = .tel from rfl, count_eq]
  rfl

theorem sort_eq (fuel : Nat) (a b : Ref) :
    runSort R slam abi sortUnit fuel a b = u3qb_sort R slam abi fuel a b := by
  simp only [runSort, body_eq R slam hw]
  simp [sortUnit, localEval, eval, load, pairFrame, u3qb_sort]

theorem sort_entry_eq (fuel : Nat) (cor : Ref) :
    entrySort R slam abi sortUnit fuel cor = u3wb_sort R slam abi fuel cor := by
  rw [entrySort, show runSort R slam abi sortUnit fuel = u3qb_sort R slam abi fuel from
    funext fun a => funext (sort_eq R slam hw fuel a)]
  simp [sortUnit, exec, eval, load, Frame.store, coreFrame, u3wb_sort]

end Jets.Fragment
