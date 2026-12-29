import Jets.Equivalence

namespace Jets
open C

variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {a b : Ref}
  (M : Laws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
include M own ha hb

/-- The two arguments may be the same borrowed handle. Both gains must
    happen, even if the evaluator chooses to execute the right one first. -/
private theorem pair :
    Returns R s (consM R (R.u3k a) (R.u3k b)) (a.val ◃ b.val) rs := by
  cases order : R.leftFirst s with
  | true =>
    obtain ⟨t, first, held⟩ := M.gain own ha
    obtain ⟨u, second, both⟩ := M.gain held (hb.weaken a)
    obtain ⟨_, v, alloc, post⟩ := M.cons both.swap
    exact ⟨_, v, by simp [consM, StateT.run_bind, order, first, second, alloc], rfl, post⟩
  | false =>
    obtain ⟨t, first, held⟩ := M.gain own hb
    obtain ⟨u, second, both⟩ := M.gain held (ha.weaken b)
    obtain ⟨_, v, alloc, post⟩ := M.cons both
    exact ⟨_, v, by simp [consM, StateT.run_bind, order, first, second, alloc], rfl, post⟩

private theorem tagged (tag : Nat) :
    Returns R s (trelM R tag (R.u3k a) (R.u3k b)) (.atom tag ◃ a.val ◃ b.val) rs := by
  obtain ⟨p, t, run, value, held⟩ := pair M own ha hb
  have ready : Own R t (.atom tag 0 :: p :: rs) := held
  obtain ⟨_, u, alloc, post⟩ := M.cons ready
  exact ⟨_, u, by simp [trelM, StateT.run_bind, run, alloc], by rw [← value]; rfl, post⟩

theorem cell (ctx : Noun) :
    Equivalent R s (u3qf_cell R a b) rs
      (Battery.cell ◃ (a.val ◃ b.val) ◃ ctx) Battery.cell := by
  unfold u3qf_cell
  by_cases x : (1684631414 : Noun) = a.val
  · rw [ite_eq_left (Or.inl x)]
    refine agree (result := 1684631414) ⟨.atom 1684631414 0, s, rfl, rfl, own⟩ ?_
    rw [← x]
    exact .yes (.same .const (.axis rfl)) .const
  by_cases y : (1684631414 : Noun) = b.val
  · rw [ite_eq_left (Or.inr y)]
    refine agree (result := 1684631414) ⟨.atom 1684631414 0, s, rfl, rfl, own⟩ ?_
    rw [← y]
    exact .no (.diff .const (.axis rfl) x) (.yes (.same .const (.axis rfl)) .const)
  rw [ite_eq_right (by simp [x, y])]
  exact agree (tagged M own ha hb 1819043171)
    (.no (.diff .const (.axis rfl) x) (.no (.diff .const (.axis rfl) y)
      (.pair .const (.pair (.axis rfl) (.axis rfl)))))

theorem face (ctx : Noun) :
    Equivalent R s (u3qf_face R a b) rs
      (Battery.face ◃ (a.val ◃ b.val) ◃ ctx) Battery.face := by
  unfold u3qf_face
  split
  · rename_i h
    refine agree (result := 1684631414) ⟨.atom 1684631414 0, s, rfl, rfl, own⟩ ?_
    rw [← h]
    exact .yes (.same .const (.axis rfl)) .const
  · rename_i h
    exact agree (tagged M own ha hb 1701011814)
      (.no (.diff .const (.axis rfl) h) (.pair .const (.pair (.axis rfl) (.axis rfl))))

/-- The C guard aborts on a legacy coil. Modern coils carry a seminoun
    with a tagged stencil as the first element of their third field. -/
def CurrentCoil (con : Noun) : Prop :=
  ∃ p q semi chapters, con = p ◃ q ◃ semi ◃ chapters ∧ semi ≠ (0 ◃ 0)

theorem core (valid : CurrentCoil b.val) (ctx : Noun) :
    Equivalent R s (u3qf_core R a b) rs
      (Battery.core ◃ (a.val ◃ b.val) ◃ ctx) Battery.core := by
  unfold u3qf_core
  split
  · rename_i h
    refine agree (result := 1684631414) ⟨.atom 1684631414 0, s, rfl, rfl, own⟩ ?_
    rw [← h]
    exact .yes (.same .const (.axis rfl)) .const
  · rename_i h
    obtain ⟨_, _, _, _, shape, current⟩ := valid
    obtain ⟨_, _, _, rfl, _, qr⟩ := Entry.asCell shape
    obtain ⟨_, _, _, rfl, _, r⟩ := Entry.asCell qr
    obtain ⟨_, _, _, rfl, rfl, _⟩ := Entry.asCell r
    refine Entry.replace (agree (tagged M own ha hb 1701998435)
      (.no (.diff .const (.axis rfl) h) (.pair .const (.pair (.axis rfl) (.axis rfl))))) ?_
    simp [StateT.run_bind, read_trel M own hb, read_cell M own hb.tail.tail, current]

/- Check the tag and expose the borrowed payload only on success. The
    same split determines the compiled pattern match at either sample axis. -/
omit hb in
private theorem quoted {subj : Noun} {k : Nat} (slot : Nock.slot k subj = some a.val)
    (headSlot : ∀ x y, a.val = x ◃ y → Nock.slot (2*k) subj = some x) :
    let test := 6 ◃ (3 ◃ 0 ◃ .atom k) ◃ (5 ◃ (1 ◃ 1) ◃ 0 ◃ .atom (2*k)) ◃ 1 ◃ 1
    ((literal R a).run s = some (none, s) ∧ Nock.Eval subj test 1) ∨
    ∃ p, (literal R a).run s = some (some p, s) ∧ Live rs p ∧
      a.val = 1 ◃ p.val ∧ Nock.Eval subj test 0 := by
  cases a with
  | atom =>
    exact .inl ⟨by simp [literal, StateT.run_bind, M.read own ha],
      .no (.atom (.axis slot)) .const⟩
  | cell _ x y =>
    have hd := headSlot x.val y.val rfl
    by_cases e : (1 : Noun) = x.val
    · rw [← e] at hd
      exact .inr ⟨y, by simp [literal, StateT.run_bind, M.read own ha, e], ha.tail,
        by rw [e]; rfl, .yes (.cell (.axis slot)) (.same .const (.axis hd))⟩
    · exact .inl ⟨by simp [literal, StateT.run_bind, M.read own ha, e],
        .yes (.cell (.axis slot)) (.diff .const (.axis hd) e)⟩

theorem cons (ctx : Noun) :
    Equivalent R s (u3qf_cons R a b) rs
      (Battery.cons ◃ (a.val ◃ b.val) ◃ ctx) Battery.cons := by
  let subject := Battery.cons ◃ (a.val ◃ b.val) ◃ ctx
  rcases quoted M own ha (subj := subject) (k := 12) rfl
    (by intro x y e; unfold subject; rw [e]; rfl) with ⟨left, no⟩ | ⟨p, left, hp, x, yes⟩
  · refine Entry.replace (agree (pair M own ha hb)
      (.no (.yes (.cell (.axis rfl)) (.no no .const)) (.pair (.axis rfl) (.axis rfl)))) ?_
    simp [u3qf_cons, StateT.run_bind, left]
  rcases quoted M own hb (subj := subject) (k := 13) rfl
    (by intro x y e; unfold subject; rw [e]; rfl) with ⟨right, no⟩ | ⟨q, right, hq, y, both⟩
  · refine Entry.replace (agree (pair M own ha hb)
      (.no (.yes (.cell (.axis rfl)) (.yes yes no)) (.pair (.axis rfl) (.axis rfl)))) ?_
    simp [u3qf_cons, StateT.run_bind, left, right]
  · refine Entry.replace (agree (tagged M own hp hq 1)
      (.yes (.yes (.cell (.axis rfl)) (.yes yes both)) ?_)) ?_
    · rw [x, y]
      exact .pair .const (.pair (.axis rfl) (.axis rfl))
    · simp [u3qf_cons, StateT.run_bind, left, right]

end Jets

namespace Jets.Entry
open C
variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {cor : Ref} {a b ctx : Noun}
  (M : Laws R) (own : Own R s rs) (live : Live rs cor)
include M own live

theorem cell (input : cor.val = Battery.cell ◃ (a ◃ b) ◃ ctx) :
    Equivalent R s (u3wf_cell R cor) rs cor.val Battery.cell := by
  rw [input]
  obtain ⟨_, _, _, _, _, _, _, rfl, rfl, rfl⟩ := binary input
  refine replace (Jets.cell M own live.tail.head.head live.tail.head.tail ctx) ?_
  simp [u3wf_cell, sample, u3h, u3t, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

theorem face (input : cor.val = Battery.face ◃ (a ◃ b) ◃ ctx) :
    Equivalent R s (u3wf_face R cor) rs cor.val Battery.face := by
  rw [input]
  obtain ⟨_, _, _, _, _, _, _, rfl, rfl, rfl⟩ := binary input
  refine replace (Jets.face M own live.tail.head.head live.tail.head.tail ctx) ?_
  simp [u3wf_face, sample, u3h, u3t, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

theorem core (input : cor.val = Battery.core ◃ (a ◃ b) ◃ ctx) (valid : CurrentCoil b) :
    Equivalent R s (u3wf_core R cor) rs cor.val Battery.core := by
  rw [input]
  obtain ⟨_, _, _, _, _, _, _, rfl, rfl, rfl⟩ := binary input
  refine replace (Jets.core M own live.tail.head.head live.tail.head.tail valid ctx) ?_
  simp [u3wf_core, sample, u3h, u3t, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

theorem cons (input : cor.val = Battery.cons ◃ (a ◃ b) ◃ ctx) :
    Equivalent R s (u3wf_cons R cor) rs cor.val Battery.cons := by
  rw [input]
  obtain ⟨_, _, _, _, _, _, _, rfl, rfl, rfl⟩ := binary input
  refine replace (Jets.cons M own live.tail.head.head live.tail.head.tail ctx) ?_
  simp [u3wf_cons, sample, u3h, u3t, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

end Jets.Entry
