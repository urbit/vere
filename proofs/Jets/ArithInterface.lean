import Jets.Ripple
import Jets.GateSpec
import Jets.Comparisons
import Jets.CountedSource

namespace Jets.Fragment.Arith
open C

/-- Canonical Vere encoding. A nonzero address denotes an indirect atom.
    Machine-size limits for lengths and available storage are separate. -/
def Canon (lg a i : Nat) := i = 0 ↔ a < base lg / 2

structure Wrappers where
  swap : Bool := false
  loseA : Bool := true
  loseB : Bool := true

def wrappers : Wrappers := {}

abbrev Binary (H : Type) := Nat → Nat → Nat → Nat → Op H Ref

def call {H : Type} (f : Binary H) : Worker H
  | .atom a i, .atom b j => f a i b j
  | _, _ => failure

variable {H : Type} (R : Runtime H)

def enter (w : Wrappers) (f : Binary H) (cor : Ref) : Op H Ref := do
  let a ← u3h R (← u3h R (← u3t R cor))
  let b ← u3t R (← u3h R (← u3t R cor))
  if isAtom a = false ∨ isAtom b = false then failure
  else Lists.invoke w.swap (call f) a b

def consumeBoth (w : Wrappers) (f : Binary H) (a b : Ref) : Op H Ref := do
  let c ← call f a b
  if w.loseA then R.u3z a
  if w.loseB then R.u3z b
  pure c

/-- All three ABIs, with the input and output ownership visible in the frame. -/
structure Verified (w : Wrappers) (f : Binary H) (a i b j : Nat) (bat ctx : Noun) : Prop where
  worker : ∀ {s rs}, Own R s rs → Live rs (.atom a i) → Live rs (.atom b j) →
    Equivalent R s (call f (.atom a i) (.atom b j)) rs
      (bat ◃ (.atom a ◃ .atom b) ◃ ctx) bat
  entry : ∀ {s rs cor}, Own R s rs → Live rs cor →
    Entry.Arguments cor (.atom a i) (.atom b j) →
    cor.val = bat ◃ (.atom a ◃ .atom b) ◃ ctx →
    Equivalent R s (enter R w f cor) rs cor.val bat
  owned : ∀ {s rs}, Own R s (.atom a i :: .atom b j :: rs) →
    Equivalent R s (consumeBoth R w f (.atom a i) (.atom b j)) rs
      (bat ◃ (.atom a ◃ .atom b) ◃ ctx) bat

variable {R}
theorem verify {f : Binary H} {a i b j result : Nat} {bat ctx : Noun} (M : Laws R)
    (nock : Nock.Eval (bat ◃ (.atom a ◃ .atom b) ◃ ctx) bat (.atom result))
    (run : ∀ {s rs}, Own R s rs → Live rs (.atom a i) → Live rs (.atom b j) →
      Returns R s (f a i b j) (.atom result) rs) :
    Verified R wrappers f a i b j bat ctx := by
  constructor
  · exact fun own ha hb => agree (run own ha hb) nock
  · intro s rs cor own live args core
    rw [core]
    obtain ⟨_,_,_,_,_,rfl⟩ := args
    refine Entry.replace (agree (run own live.tail.head.head live.tail.head.tail) nock) ?_
    simp [enter, u3h, u3t, StateT.run_bind, read_cell M own live,
      read_cell M own live.tail, read_cell M own live.tail.head, isAtom, Lists.invoke, wrappers, call]
  · intro s rs own
    have h := Equivalent.consumePair M (a := .atom a i) (b := .atom b j)
      (agree (run own (.root (.head _)) (.root (.tail _ (.head _)))) nock)
    simpa [consumeBoth,wrappers,call] using h

theorem immediate {s : H} {rs : List Ref} (own : Own R s rs) (n : Nat) :
    Returns R s (pure (.atom n 0)) (.atom n) rs := ⟨_,s,rfl,rfl,own⟩

theorem retained {s : H} {rs : List Ref} {a i : Nat}
    (M : Laws R) (own : Own R s rs) (live : Live rs (.atom a i)) :
    Returns R s (R.u3k (.atom a i)) (.atom a) rs := by
  obtain ⟨t,g,post⟩ := M.gain own live
  exact ⟨_,t,g,rfl,post⟩

end Jets.Fragment.Arith
