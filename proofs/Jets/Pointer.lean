import Jets.ListLoop
import Jets.Deferred

namespace Jets.Fragment
open C

/-- Variables of type u3_noun*. Slot addresses are distinct from the
    local variables containing them. None means uninitialized. -/
inductive Ptr where
  | lit | hed | tel
  deriving DecidableEq

structure Store where
  draft : Draft
  ptr : Ptr → Option Slot

def Store.start : Store :=
  ⟨.gap [], fun p => if p = .lit then some .pro else none⟩

def Store.put (s : Store) (v : Ptr) (slot : Slot) : Store :=
  { s with ptr := fun p => if p = v then some slot else s.ptr p }

/-- Only lit survives the block. A copied pointer into the reserved
    cell still denotes the field itself after tel goes out of scope. -/
def Store.leave (s : Store) : Store :=
  { s with ptr := fun p => if p = .lit then s.ptr .lit else none }

inductive PtrAction where
  | link (dst hd tl : Ptr)
  | write (dst : Ptr) (value : Expr)
  | copy (dst src : Ptr)

variable {H : Type} (R : Runtime H)

def deref (s : Store) (v : Ptr) : Op H Slot :=
  match s.ptr v with
  | none => failure
  | some slot => pure slot

/-- Install the reserved cell in the open slot. No ready noun is
    manufactured by this operation. Both new fields start empty. -/
def linkAt (s : Store) (p : Slot) (i : Nat) : Op H Store := do
  let .gap fs := s.draft | failure
  if p ≠ cursor fs then failure else pure { s with draft := .blank fs i }

def ptrStep : Effect H PtrAction Store
  | .link dst hd tl, _, s => do
    -- Distinct output locals keep the lhs independent of the call.
    if dst = hd ∨ dst = tl ∨ hd = tl then failure
    let p ← deref s dst
    let i ← R.reserve
    let s := (s.put hd (.hed i)).put tl (.tel i)
    linkAt s p i
  | .write dst value, ρ, s => do
    let p ← deref s dst
    let v ← localEval R ρ value
    let d ← C.store s.draft p v
    pure { s with draft := d }
  | .copy dst src, _, s => do
    pure (s.put dst (← deref s src))

def Ptr.print : Ptr → Bytes
  | .lit => ascii% "lit"
  | .hed => ascii% "hed"
  | .tel => ascii% "tel"

def PtrAction.print : PtrAction → Bytes
  | .link dst hd tl => ascii% "*" ++ dst.print ++ ascii% " = u3i_defcons(&" ++
      hd.print ++ ascii% ", &" ++ tl.print ++ ascii% ");"
  | .write dst v => ascii% "*" ++ dst.print ++ ascii% " = " ++ v.print none ++ ascii% ";"
  | .copy dst src => dst.print ++ ascii% "  = " ++ src.print ++ ascii% ";"

end Jets.Fragment
