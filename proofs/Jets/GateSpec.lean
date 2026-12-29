import Jets.Prefixes

namespace Jets

/-- Traversals release each visited cell and transfer the final zero into
    a local that goes out of scope. In a real noun this zero is immediate. -/
inductive Spine : Ref → List Noun → Prop where
  | nil : Spine nul []
  | cons : Spine t xs → Spine (.cell i a t) (a.val :: xs)

theorem Spine.value {a : Ref} {xs : List Noun} (h : Spine a xs) : a.val = list xs := by
  induction h with
  | nil => rfl
  | cons _ ih => simp [list, Ref.val, ih]

def truth (v : Bool) := loobean (v = true)

def unitNoun : Option Noun → Noun
  | none => 0
  | some x => 0 ◃ x

def scanResult (stop : Bool) (p : Noun → Bool) : List Noun → Bool
  | [] => !stop
  | x :: xs => if stop = p x then stop else scanResult stop p xs

def Nock.Applies (gate x y : Noun) : Prop :=
  ∃ bat sample ctx, gate = bat ◃ sample ◃ ctx ∧ Nock.Eval (bat ◃ x ◃ ctx) bat y

open C
variable {H : Type} {R : Runtime H} {slam : Slam H} {b : Ref}

/-- An application contract on one sample. No contract on the traversal
    or its result. The sample credit is consumed and the gate is retained.
    Zero and one are always direct. -/
structure Call (R : Runtime H) (slam : Slam H) (b : Ref) (x y : Noun) : Prop where
  nock : Nock.Applies b.val x y
  run : ∀ {s arg rs}, arg.val = x → Live rs b → Own R s (arg :: rs) →
    ∃ r t, (slam b arg).run s = some (r,t) ∧ r.val = y ∧
      (y = 0 → r = nul) ∧ (y = 1 → r = .atom 1 0) ∧
      Own R t (r :: rs) ∧ R.pending t = R.pending s

def OnList (R : Runtime H) (slam : Slam H) (b : Ref) (xs : List Noun) (f : Noun → Noun) :=
  ∀ x ∈ xs, Call R slam b x (f x)

variable {xs : List Noun} {x : Noun} {f : Noun → Noun}

theorem OnList.head (h : OnList R slam b (x :: xs) f) : Call R slam b x (f x) :=
  h x (.head _)

theorem OnList.tail (h : OnList R slam b (x :: xs) f) : OnList R slam b xs f :=
  fun y m => h y (.tail _ m)

namespace Nock

theorem invoke {gate x y : Noun} (h : Applies gate x y) (loop bat t ctx : Noun) :
    Eval (loop ◃ bat ◃ ((x ◃ t) ◃ gate) ◃ ctx)
      (8 ◃ (0 ◃ 29) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ 0 ◃ 120) ◃ 0 ◃ 2) y := by
  obtain ⟨_, _, _, rfl, run⟩ := h
  exact .push (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl run)

end Nock

namespace C

variable {s : H} {rs : List Ref} {i : Nat} {a t : Ref}

theorem advance_run (D : DeferredLaws R) (own : Own R s (.cell i a t :: rs)) :
    ∃ u, (advance R (.cell i a t)).run s = some (t,u) ∧ Own R u (t :: rs) ∧
      R.pending u = R.pending s := by
  have live : Live (.cell i a t :: rs) (.cell i a t) := .root (.head _)
  obtain ⟨v, gain, held⟩ := D.gain own live.tail
  obtain ⟨u, lose, post⟩ := D.lose held.swap
  refine ⟨u, ?_, post, (D.lose_pending lose).trans (D.gain_pending gain)⟩
  simp [advance, u3t, StateT.run_bind, read_cell D.toLaws own live, gain, lose]

theorem predicate_run {p : Bool} (spec : Call R slam b a.val (truth p))
    (live : Live rs b) (own : Own R s (a :: rs)) :
    ∃ r t, (slam b a).run s = some (r,t) ∧ (boolean r : Op H Bool) = pure p ∧
      Own R t rs ∧ R.pending t = R.pending s := by
  obtain ⟨r, t, run, _, yes, no, post, pending⟩ := spec.run rfl live own
  cases p with
  | false =>
    have h := no rfl
    subst r
    exact ⟨_, _, run, rfl, post, pending⟩
  | true =>
    have h := yes rfl
    subst r
    exact ⟨_, _, run, rfl, post, pending⟩

end C
end Jets

namespace Jets.Entry
/-- Identify the actual list and gate handles inside the caller's core.
    A value equality by itself would lose the identity of the gate. -/
def Arguments (cor a b : Ref) :=
  ∃ i j k bat ctx, cor = .cell i bat (.cell j (.cell k a b) ctx)
end Jets.Entry
