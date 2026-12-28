import Jets.Memory

/-! A witness for the memory hypotheses. The ledger follows references from
    roots on demand. It is an executable checker, not an allocator for Vere. -/
namespace Jets.Ledger

structure State where
  held : List Ref
  next : Nat

private def family : Ref → List Ref
  | .atom n p => [.atom n p]
  | .cell i a b => .cell i a b :: (family a ++ family b)

private def accessible (s : State) (a : Ref) : Bool :=
  !a.counted || decide (a ∈ s.held.flatMap family)

private def add (a : Ref) (s : State) : State :=
  if a.counted then { s with held := a :: s.held } else s

private def remove (a : Ref) (s : State) : Option State :=
  if a.counted then
    if a ∈ s.held then some { s with held := s.held.erase a } else none
  else some s

def runtime (order : State → Bool) : Runtime State where
  valid _ := True
  roots := State.held
  read a := fun s => if accessible s a then some (a,s) else none
  u3k a := fun s => if accessible s a then some (a,add a s) else none
  u3z a := fun s => (remove a s).map ((), ·)
  u3nc a b := fun s => do
    let t ← remove a s
    let u ← remove b t
    let c := Ref.cell u.next a b
    pure (c, add c { u with next := u.next + 1 })
  wed a b := fun s =>
    if accessible s a && accessible s b && decide (a.val = b.val) then some ((),s) else none
  leftFirst := order

variable {order : State → Bool} {s : State} {rs : List Ref} {a : Ref}

private theorem reach (h : Own (runtime order) s rs) (live : Live rs a) :
    accessible s a = true := by
  have path : a.counted = true → ∀ x ∈ family a, x ∈ s.held.flatMap family := by
    induction live with
    | root m =>
      intro counted x incl
      exact List.mem_flatMap.mpr ⟨_, h.2.mem_iff.mpr (List.mem_filter.mpr ⟨m, counted⟩), incl⟩
    | head _ ih =>
      intro _ x incl
      exact ih rfl x (List.mem_cons_of_mem _ (List.mem_append_left _ incl))
    | tail _ ih =>
      intro _ x incl
      exact ih rfl x (List.mem_cons_of_mem _ (List.mem_append_right _ incl))
  cases hc : a.counted with
  | false => simp [accessible, hc]
  | true => simp [accessible, path hc a (by cases a <;> simp [family])]

private theorem credit (h : Own (runtime order) s rs) (a : Ref) :
    Own (runtime order) (add a s) (a :: rs) := by
  refine ⟨trivial, ?_⟩
  rw [List.filter_cons]
  unfold add
  split
  · exact h.2.cons a
  · exact h.2

private theorem debit (h : Own (runtime order) s (a :: rs)) :
    ∃ t, remove a s = some t ∧ Own (runtime order) t rs := by
  have p : s.held.Perm ((a :: rs).filter Ref.counted) := h.2
  rw [List.filter_cons] at p
  unfold remove
  split at p
  · rename_i hc
    have mem := p.mem_iff.mpr (List.mem_cons_self (a := a))
    exact ⟨{s with held := s.held.erase a}, by simp [hc, mem], trivial, by
      simpa only [runtime, List.erase_cons_head] using p.erase a⟩
  · rename_i hc
    exact ⟨s, by simp [hc], trivial, p⟩

theorem laws (order : State → Bool) : Laws (runtime order) where
  read h live := by simp [runtime, StateT.run, reach h live]
  gain h live := ⟨_, by simp [runtime, StateT.run, reach h live], credit h _⟩
  lose h := by
    obtain ⟨t, rem, ht⟩ := debit h
    exact ⟨t, by simp [runtime, StateT.run, rem], ht⟩
  cons h := by
    obtain ⟨t, first, ht⟩ := debit h
    obtain ⟨u, second, hu⟩ := debit ht
    refine ⟨u.next, _, ?_, credit (s := {u with next := u.next + 1}) ⟨trivial, hu.2⟩ _⟩
    simp [runtime, StateT.run, first, second]
  wed h ha hb equal := ⟨_, by simp [runtime, StateT.run, reach h ha, reach h hb, equal], h⟩

end Jets.Ledger
