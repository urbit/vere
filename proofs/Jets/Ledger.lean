import Jets.AtomMemory
import Jets.Deferred

/-! A witness for the memory hypotheses. The ledger follows references from
    roots on demand. It is an executable checker, not an allocator for Vere. -/
namespace Jets.Ledger

structure State where
  held : List Ref
  next : Nat
  pending : List Nat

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

private def occupied (s : State) : List Nat :=
  s.pending ++ (s.held.flatMap family).map Ref.addr

private def fresh (s : State) : Nat :=
  max s.next ((0 :: occupied s).max (by simp) + 1)

private theorem free (s : State) : fresh s ∉ occupied s := by
  intro used
  have le := List.le_max_of_mem (List.mem_cons_of_mem 0 used)
  unfold fresh at le
  omega

private def allocate (s : State) : State :=
  {s with next := fresh s + 1, pending := fresh s :: s.pending}

def runtime (order : State → Bool) : Runtime State where
  valid _ := True
  roots := State.held
  read a := fun s => if accessible s a then some (a,s) else none
  u3k a := fun s => if accessible s a then some (a,add a s) else none
  u3z a := fun s => (remove a s).map ((), ·)
  u3nc a b := fun s => do
    let t ← remove a s
    let u ← remove b t
    let c := Ref.cell (fresh s) a b
    pure (c, add c { u with next := fresh s + 1 })
  wordMod := 2^32
  u3i_word n := fun s =>
    if n < 2^31 then some (.atom n 0, s)
    else
      let a := Ref.atom n (fresh s)
      some (a, add a {s with next := fresh s + 1})
  wed a b := fun s =>
    if accessible s a && accessible s b && decide (a.val = b.val) then some ((),s) else none
  pending := State.pending
  reserve := fun s => some (fresh s, allocate s)
  sealCell i a b := fun s => do
    let j :: rest := s.pending | none
    guard (i = j)
    let t ← remove a s
    let u ← remove b t
    pure ((), add (.cell i a b) {u with pending := rest})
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
  cons {s rs a b} h := by
    obtain ⟨t, first, ht⟩ := debit h
    obtain ⟨u, second, hu⟩ := debit ht
    refine ⟨fresh s, _, ?_, credit (s := {u with next := fresh s + 1}) ⟨trivial, hu.2⟩ _⟩
    simp [runtime, StateT.run, first, second]
  wed h ha hb equal := ⟨_, by simp [runtime, StateT.run, reach h ha, reach h hb, equal], h⟩

private theorem add_pending (s : State) (a : Ref) : (add a s).pending = s.pending := by
  unfold add
  split <;> rfl

theorem word_pending {s t : State} {x : Nat} {r : Ref} (order : State → Bool)
    (h : ((runtime order).u3i_word x).run s = some (r,t)) : t.pending = s.pending := by
  simp only [runtime,StateT.run] at h
  split at h <;> cases h
  · rfl
  · exact add_pending _ _

private theorem remove_pending {t : State} (h : remove a s = some t) :
    t.pending = s.pending := by
  unfold remove at h
  split at h
  · split at h <;> cases h
    rfl
  · cases h
    rfl

theorem cons_pending {b c : Ref} {v : State}
    (run : ((runtime order).u3nc a b).run s = some (c,v)) : v.pending = s.pending := by
  cases first : remove a s with
  | none => simp [runtime, StateT.run, first] at run
  | some t =>
    cases second : remove b t with
    | none => simp [runtime, StateT.run, first, second] at run
    | some u =>
      simp [runtime, StateT.run, first, second] at run
      rw [← run.2, add_pending]
      exact (remove_pending second).trans (remove_pending first)

theorem wordLaws (order : State → Bool) : WordLaws (runtime order) where
  toLaws := laws order
  word {s rs n} h _ := by
    by_cases e : n < 2^31
    · exact ⟨0, s, by simp [runtime, StateT.run, e], h⟩
    · refine ⟨fresh s, _, ?_, credit (s := {s with next := fresh s + 1}) ⟨trivial, h.2⟩ _⟩
      simp [runtime, StateT.run, e]

-- The ledger constructor already works for unbounded Nat arguments.
theorem atomLaws (order : State → Bool) :
    AtomLaws (runtime order) (runtime order).u3i_word where
  toWordLaws := wordLaws order
  finish {s rs} h n := by
    by_cases e : n < 2^31
    · exact ⟨.atom n 0, s, by simp [runtime, StateT.run, e], rfl, h⟩
    · refine ⟨.atom n (fresh s), _, ?_, rfl,
        credit (s := {s with next := fresh s + 1}) ⟨trivial, h.2⟩ _⟩
      simp [runtime, StateT.run, e]

theorem deferredLaws (order : State → Bool) : DeferredLaws (runtime order) where
  toLaws := laws order
  reserve {s rs} own := by
    refine ⟨fresh s, allocate s, rfl, ⟨trivial, own.2⟩, rfl, ?_, ?_⟩
    · exact fun h => free s (List.mem_append_left _ h)
    · have nz : fresh s ≠ 0 := by unfold fresh; omega
      refine ⟨nz, ?_⟩
      intro x live eq
      have counted : x.counted = true := by
        cases x with
        | atom n addr => cases addr <;> first | rfl | exact (nz eq.symm).elim
        | cell => rfl
      have mem : x ∈ s.held.flatMap family := by
        simpa [accessible, counted] using reach own live
      exact free s (List.mem_append_right _ (List.mem_map.mpr ⟨_, mem, eq⟩))
  gain_pending {s t a} h := by
    change (if accessible s a then some (a, add a s) else none) = some (a,t) at h
    split at h <;> cases h
    exact add_pending s a
  lose_pending {s t a} h := by
    change (remove a s).map ((), ·) = some ((),t) at h
    obtain ⟨u, rem, eq⟩ := Option.map_eq_some_iff.mp h
    cases eq
    exact remove_pending rem
  sealCell {s rs i ids a b} reserved own := by
    obtain ⟨t, first, ht⟩ := debit own
    obtain ⟨u, second, hu⟩ := debit ht
    change s.pending = _ at reserved
    refine ⟨add (.cell i a b) {u with pending := ids}, ?_,
      credit (s := {u with pending := ids}) ⟨trivial, hu.2⟩ _, rfl⟩
    simp [runtime, StateT.run, reserved, first, second, guard]

end Jets.Ledger
