import Jets.Correct

/-! The public equivalence theorems. See README.md for the C and Nock boundaries. -/

namespace Jets

variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref}

/-- The lifted C computation terminates, returns the unique unjetted result,
    and leaves exactly that result's ownership plus the indicated frame. -/
def Equivalent (R : Runtime H) (s : H) (op : Op H Ref) (frame : List Ref)
    (subject formula : Noun) : Prop :=
  ∃ result, Returns R s op result frame ∧ Nock.Eval subject formula result ∧
    ∀ other, Nock.Eval subject formula other → other = result

theorem agree {op : Op H Ref} {subject formula result : Noun}
    (run : Returns R s op result rs) (eval : Nock.Eval subject formula result) :
    Equivalent R s op rs subject formula :=
  ⟨result, run, eval, fun _ h => h.unique eval⟩

end Jets

namespace Jets.Entry
open C

variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {cor : Ref}

theorem asCell {x : Ref} {a b : Noun} (h : x.val = a ◃ b) :
    ∃ i y z, x = .cell i y z ∧ y.val = a ∧ z.val = b := by
  cases x with
  | atom => cases h
  | cell => exact ⟨_, _, _, rfl, Noun.cell.inj h⟩

theorem atom {x : Ref} {m : Nat} (h : x.val = .atom m) :
    ∃ i, x = .atom m i := by
  cases x with
  | atom => cases h; exact ⟨_, rfl⟩
  | cell => cases h

/-- Replace the operation by another with the same execution on this state. -/
theorem replace {op op' : Op H Ref} {subj f : Noun}
    (e : Equivalent R s op rs subj f) (run : op'.run s = op.run s) :
    Equivalent R s op' rs subj f := by
  unfold Equivalent Returns at *
  rw [run]
  exact e

end Jets.Entry

namespace Jets.Entry
variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {cor : Ref}

theorem binary {f x y ctx : Noun} (h : cor.val = f ◃ (x ◃ y) ◃ ctx) :
    ∃ i j k bat a b t, cor = .cell i bat (.cell j (.cell k a b) t) ∧
      a.val = x ∧ b.val = y := by
  obtain ⟨_, _, _, rfl, _, payload⟩ := asCell h
  obtain ⟨_, _, _, rfl, pair, _⟩ := asCell payload
  obtain ⟨_, _, _, rfl, hx, hy⟩ := asCell pair
  exact ⟨_, _, _, _, _, _, _, rfl, hx, hy⟩

theorem unary {f x ctx : Noun} (h : cor.val = f ◃ x ◃ ctx) :
    ∃ i j bat a t, cor = .cell i bat (.cell j a t) ∧ a.val = x := by
  obtain ⟨_, _, _, rfl, _, payload⟩ := asCell h
  obtain ⟨_, _, _, rfl, hx, _⟩ := asCell payload
  exact ⟨_, _, _, _, _, rfl, hx⟩

end Jets.Entry
