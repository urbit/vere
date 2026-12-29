import Jets.Equivalence
import Jets.SequenceNock

namespace Jets

variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {a b : Ref}
  {n : Nat} {xs : List Noun} {ctx : Noun}
open C

theorem need (M : Laws R) (own : Own R s rs) {i : Nat} (live : Live rs (.cell i a b))
    (ctx : Noun) :
    Equivalent R s (u3qb_need R (.cell i a b)) rs
      (Battery.need ◃ (a.val ◃ b.val) ◃ ctx) Battery.need := by
  obtain ⟨t, gain, post⟩ := M.gain own live.tail
  refine agree ⟨b, t, ?_, rfl, post⟩ (Nock.need a.val b.val ctx)
  have nz : (0 : Noun) ≠ (Ref.cell i a b).val := by intro e; cases e
  simp [u3qb_need, nz, u3t, StateT.run_bind, read_cell M own live, gain]

theorem need_null (R : Runtime H) (s : H) (ctx : Noun) :
    (u3qb_need R nul).run s = none ∧
    ∀ out, ¬ Nock.Eval (Battery.need ◃ 0 ◃ ctx) Battery.need out :=
  ⟨rfl, Nock.need_null ctx⟩

private theorem reap_iter (M : Laws R) (n : Nat) (own : Own R s (a :: rs))
    (live : Live rs b) :
    Returns R s (reapLoop R n b a) ((List.replicate n b.val).foldr Noun.cell a.val) rs := by
  induction n generalizing a s with
  | zero => exact ⟨_, s, rfl, rfl, own⟩
  | succ n ih =>
    obtain ⟨r, t, run, value, post⟩ := prepend M (y := pure a) own live
      ⟨a, s, rfl, rfl, own⟩ (fun {t} h => ⟨a, t, rfl, rfl, h⟩)
    obtain ⟨out, u, loop, result, done⟩ := ih post
    refine ⟨out, u, by simp [reapLoop, StateT.run_bind, run, loop], ?_, done⟩
    rw [result, value, List.replicate_succ', List.foldr_append]
    rfl

theorem reap (M : Laws R) (own : Own R s rs) (live : Live rs b)
    (n : Nat) (extra : Noun) (h : Nock.HasDec ctx) :
    Equivalent R s (u3qb_reap R (.atom n 0) b) rs
      (Battery.reap ◃ (.atom n ◃ b.val) ◃ extra ◃ ctx) Battery.reap := by
  refine agree ?_ (Nock.reap h extra n b.val)
  have fold (xs : List Noun) : list xs = xs.foldr Noun.cell nul.val := by
    induction xs <;> simp_all [list, nul, Ref.val] <;> rfl
  rw [fold]
  exact reap_iter M n own.nul live

private theorem slag_iter (M : Laws R) (n : Nat) (own : Own R s rs) (live : Live rs b)
    (input : b.val = list xs) :
    Returns R s (slagLoop R n b) (list (xs.drop n)) rs := by
  induction n generalizing xs b with
  | zero =>
    obtain ⟨t, gain, post⟩ := M.gain own live
    exact ⟨b, t, gain, by rw [List.drop_zero]; exact input, post⟩
  | succ n ih =>
    cases xs with
    | nil => exact ⟨nul, s, by simp [slagLoop, input, list], rfl, own.nul⟩
    | cons x xs =>
      obtain ⟨i, a, b, rfl, _, tail⟩ := Entry.asCell input
      obtain ⟨r, t, run, result, done⟩ := ih live.tail tail
      rw [List.drop_succ_cons]
      refine ⟨r, t, ?_, result, done⟩
      have nz : (0 : Noun) ≠ (Ref.cell i a b).val := by intro e; cases e
      simp [slagLoop, nz, u3t, StateT.run_bind, read_cell M own live, run]

theorem slag (M : Laws R) (own : Own R s rs) (live : Live rs b)
    (input : b.val = list xs) (n : Nat) (extra : Noun) (h : Nock.HasDec ctx) :
    Equivalent R s (u3qb_slag R (.atom n 0) b) rs
      (Battery.slag ◃ (.atom n ◃ list xs) ◃ extra ◃ ctx) Battery.slag := by
  refine agree ?_ (Nock.slag h extra n xs)
  cases xs with
  | nil => exact ⟨nul, s, by simp [u3qb_slag, input, list], by rw [List.drop_nil]; rfl, own.nul⟩
  | cons =>
    have nz : (0 : Noun) ≠ b.val := by rw [input]; intro e; cases e
    simpa only [u3qb_slag, ite_eq_right nz] using slag_iter M n own live input

private theorem snag_iter (M : Laws R) (own : Own R s rs) (live : Live rs b)
    (input : b.val = list xs) (ok : n < xs.length) :
    Returns R s (snagLoop R n b) xs[n] rs := by
  induction xs generalizing n b with
  | nil => simp at ok
  | cons x xs ih =>
    obtain ⟨i, a, b, rfl, rfl, tail⟩ := Entry.asCell input
    cases n with
    | zero =>
      obtain ⟨t, gain, post⟩ := M.gain own live.head
      refine ⟨a, t, ?_, rfl, post⟩
      simp [snagLoop, isAtom, u3h, StateT.run_bind, read_cell M own live, gain]
    | succ n =>
      obtain ⟨r, t, run, result, done⟩ := ih (n := n) live.tail tail (by simpa using ok)
      rw [List.getElem_cons_succ]
      refine ⟨r, t, ?_, result, done⟩
      simp [snagLoop, isAtom, u3t, StateT.run_bind, read_cell M own live, run]

theorem snag (M : Laws R) (own : Own R s rs) (live : Live rs b)
    (input : b.val = list xs) (ok : n < xs.length) (extra : Noun) (h : Nock.HasDec ctx) :
    Equivalent R s (u3qb_snag R (.atom n 0) b) rs
      (Battery.snag ◃ (.atom n ◃ list xs) ◃ extra ◃ ctx) Battery.snag :=
  agree (snag_iter M own live input ok) (Nock.snag h extra n xs ok)

/-- No ownership operation occurs before the out-of-range bail. -/
theorem snag_oob (M : Laws R) (own : Own R s rs) (live : Live rs b)
    (input : b.val = list xs) (bad : xs.length ≤ n) :
    (u3qb_snag R (.atom n 0) b).run s = none := by
  change (snagLoop R n b).run s = none
  induction xs generalizing n b with
  | nil =>
    obtain ⟨_, rfl⟩ := Entry.atom input
    cases n <;> rfl
  | cons x xs ih =>
    obtain ⟨_, _, _, rfl, _, tail⟩ := Entry.asCell input
    cases n with
    | zero => simp at bad
    | succ n =>
      simp [snagLoop, isAtom, u3t, StateT.run_bind, read_cell M own live,
        ih (n := n) live.tail tail (by simpa using bad)]

/-- The first sample field is a direct atom. The raw count is used only
    after this representation test succeeds. -/
def DirectCount (cor : Ref) (n : Nat) :=
  ∃ i j k bat b t, cor = .cell i bat (.cell j (.cell k (.atom n 0) b) t)

theorem indirect_count (R : Runtime H) (s : H) (n i : Nat) (b : Ref) (nz : 0 ≠ b.val) :
    (u3qb_reap R (.atom n (i+1)) b).run s = none ∧
    (u3qb_snag R (.atom n (i+1)) b).run s = none ∧
    (u3qb_slag R (.atom n (i+1)) b).run s = none ∧
    (u3qb_scag R (.atom n (i+1)) b).run s = none := by
  unfold u3qb_slag u3qb_scag
  simp only [ite_eq_right nz]
  exact ⟨rfl, rfl, rfl, rfl⟩

namespace Entry

variable {cor : Ref} {x y extra : Noun} (M : Laws R) (own : Own R s rs) (live : Live rs cor)
include M own live

theorem need (input : cor.val = Battery.need ◃ (x ◃ y) ◃ ctx) :
    Equivalent R s (u3wb_need R cor) rs cor.val Battery.need := by
  rw [input]
  obtain ⟨_, _, _, _, _, _, _, rfl, rfl, rfl⟩ := binary input
  refine replace (Jets.need M own live.tail.head ctx) ?_
  simp [u3wb_need, sample, u3h, u3t, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail]

theorem reap (input : cor.val = Battery.reap ◃ (.atom n ◃ x) ◃ extra ◃ ctx)
    (direct : DirectCount cor n)
    (h : Nock.HasDec ctx) :
    Equivalent R s (u3wb_reap R cor) rs cor.val Battery.reap := by
  obtain ⟨_, _, _, _, _, _, rfl⟩ := direct
  rw [input]
  obtain ⟨_, payload⟩ := Noun.cell.inj input
  obtain ⟨_, rfl⟩ := Noun.cell.inj (Noun.cell.inj payload).1
  refine replace (Jets.reap M own live.tail.head.tail n extra h) ?_
  simp [u3wb_reap, u3h, u3t, isAtom, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

theorem slag (input : cor.val = Battery.slag ◃ (.atom n ◃ list xs) ◃ extra ◃ ctx)
    (direct : DirectCount cor n)
    (h : Nock.HasDec ctx) :
    Equivalent R s (u3wb_slag R cor) rs cor.val Battery.slag := by
  obtain ⟨_, _, _, _, _, _, rfl⟩ := direct
  rw [input]
  obtain ⟨_, payload⟩ := Noun.cell.inj input
  obtain ⟨_, value⟩ := Noun.cell.inj (Noun.cell.inj payload).1
  refine replace (Jets.slag M own live.tail.head.tail value n extra h) ?_
  simp [u3wb_slag, u3h, u3t, isAtom, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

theorem snag (input : cor.val = Battery.snag ◃ (.atom n ◃ list xs) ◃ extra ◃ ctx)
    (direct : DirectCount cor n)
    (ok : n < xs.length) (h : Nock.HasDec ctx) :
    Equivalent R s (u3wb_snag R cor) rs cor.val Battery.snag := by
  obtain ⟨_, _, _, _, _, _, rfl⟩ := direct
  rw [input]
  obtain ⟨_, payload⟩ := Noun.cell.inj input
  obtain ⟨_, value⟩ := Noun.cell.inj (Noun.cell.inj payload).1
  refine replace (Jets.snag M own live.tail.head.tail value ok extra h) ?_
  simp [u3wb_snag, u3h, u3t, isAtom, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

end Entry
end Jets
