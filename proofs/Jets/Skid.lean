import Jets.GateSpec

namespace Jets
open C

variable {H : Type} {R : Runtime H} {slam : Slam H} {a b l r : Ref} {s : H} {rs : List Ref}
  {xs : List Noun} {p : Noun → Bool} {ctx : Noun}

namespace C

/-- Each new allocation belongs to exactly one of the two drafts. Its
    head credit and its position in the global reservation list agree. -/
private inductive Split : List Bool → Frames → Frames → Frames → Prop where
  | nil : Split [] [] [] []
  | left : Split sides ls rt all → Split (true :: sides) (x :: ls) rt (x :: all)
  | right : Split sides ls rt all → Split (false :: sides) ls (x :: rt) (x :: all)

variable {sides : List Bool} {ls rt all : Frames} {base : List Nat} (D : DeferredLaws R)
include D

private theorem close_both (h : Split sides ls rt all)
    (own : Own R s (l :: r :: (all.map Prod.snd ++ rs)))
    (pending : R.pending s = all.map Prod.fst ++ base) :
    ∃ t, (sealBoth R sides ls rt l r).run s = some ((plug ls l, plug rt r), t) ∧
      Own R t (plug ls l :: plug rt r :: rs) ∧ R.pending t = base := by
  induction h generalizing l r s with
  | nil => exact ⟨s, rfl, own, pending⟩
  | @left _ _ _ all x _ ih =>
    obtain ⟨i, x⟩ := x
    have ready : Own R s (x :: l :: r :: (all.map Prod.snd ++ rs)) :=
      ⟨own.1, own.2.trans ((List.perm_middle (l₁ := [l,r])).filter _)⟩
    obtain ⟨u, close, post, rest⟩ :=
      D.sealCell (i := i) (ids := all.map Prod.fst ++ base) pending ready
    obtain ⟨t, run, done⟩ := ih post rest
    exact ⟨t, by simp [sealBoth, plug, StateT.run_bind, close, run], done⟩
  | @right _ _ _ all x _ ih =>
    obtain ⟨i, x⟩ := x
    have ready : Own R s (x :: r :: l :: (all.map Prod.snd ++ rs)) :=
      ⟨own.1, own.swap.2.trans ((List.perm_middle (l₁ := [r,l])).filter _)⟩
    obtain ⟨u, close, post, rest⟩ :=
      D.sealCell (i := i) (ids := all.map Prod.fst ++ base) pending ready
    obtain ⟨t, run, done⟩ := ih post.swap rest
    exact ⟨t, by simp [sealBoth, plug, StateT.run_bind, close, run], done⟩

private def build (fs : Frames) : Builder := (.gap fs, cursor fs)

private theorem finish (h : Split sides ls rt all) (own : Own R s (all.map Prod.snd ++ rs))
    (pending : R.pending s = all.map Prod.fst ++ base) :
    Returns R s (partitionEnd R sides (build ls) (build rt)) (fill ls 0 ◃ fill rt 0) rs := by
  obtain ⟨t, run, post, _⟩ := close_both D h own.nul.nul pending
  obtain ⟨i, v, alloc, done⟩ := D.cons post
  refine ⟨_, v, ?_, ?_, done⟩
  · simp [partitionEnd, build, StateT.run_bind, store, run, alloc]
  · rw [Ref.val, plug_val, plug_val]; rfl

private theorem push (own : Own R s (l :: a :: b :: rs)) (fs : Frames) :
    ∃ i t, (pushSide R (build fs) l).run s = some (build ((i,l) :: fs), t) ∧
      Own R t (a :: b :: l :: rs) ∧ R.pending t = i :: R.pending s := by
  obtain ⟨i, t, alloc, post, more, _, _⟩ := D.reserve own
  refine ⟨i, t, ?_, ⟨post.1, post.2.trans ((List.perm_middle (l₁ := [a,b])).symm.filter _)⟩, more⟩
  simp [pushSide, build, defcons, alloc, store, cursor]

private theorem skid_iter (h : Split sides ls rt all)
    (own : Own R s (a :: b :: (all.map Prod.snd ++ rs)))
    (pending : R.pending s = all.map Prod.fst ++ base)
    (input : Spine a xs) (spec : OnList R slam b xs (truth ∘ p)) :
    Returns R s (partitionLoop R slam (xs.length+1) a b sides (build ls) (build rt))
      (fill ls (list (xs.filter p)) ◃ fill rt (list (xs.filter (fun x => !(p x))))) rs := by
  induction input generalizing s sides ls rt all with
  | nil =>
    obtain ⟨u, lose, post⟩ := D.lose (a := b) (rs := all.map Prod.snd ++ rs) own
    obtain ⟨r, v, done, result⟩ := finish D h post ((D.lose_pending lose).trans pending)
    exact ⟨r, v, by simp [partitionLoop, show nul.val = 0 from rfl, lose, done], result⟩
  | @cons t xs j x input ih =>
    have live := Live.root (List.mem_cons_self (a := Ref.cell j x t)
      (l := b :: (all.map Prod.snd ++ rs)))
    obtain ⟨u, first, one⟩ := D.gain own live.head
    obtain ⟨v, second, two⟩ := D.gain one (live.head.weaken x)
    obtain ⟨result, w, run, value, post, same⟩ :=
      predicate_run (p := p x.val) spec.head (.root (.tail _ (.tail _ (.head _)))) two
    have pend := same.trans ((D.gain_pending second).trans ((D.gain_pending first).trans pending))
    have nz : (0 : Noun) ≠ (Ref.cell j x t).val := by intro e; cases e
    rw [List.length_cons, partitionLoop, ite_eq_right nz]
    cases test : p x.val with
    | true =>
      obtain ⟨i, z, save, added, more⟩ := push D post ls
      obtain ⟨q, move, next, last⟩ := advance_run D added
      obtain ⟨r, y, loop, out, done⟩ := ih (.left (x := (i,x)) h) next
        (by rw [last, more, pend]; rfl) spec.tail
      refine ⟨r, y, ?_, ?_, done⟩
      · simp [u3h, StateT.run_bind, read_cell D.toLaws own live, first, second, run, value,
          test, save, move, loop]
      · simpa [List.filter_cons, test, list, fill] using out
    | false =>
      obtain ⟨i, z, save, added, more⟩ := push D post rt
      obtain ⟨q, move, next, last⟩ := advance_run D added
      obtain ⟨r, y, loop, out, done⟩ := ih (.right (x := (i,x)) h) next
        (by rw [last, more, pend]; rfl) spec.tail
      refine ⟨r, y, ?_, ?_, done⟩
      · simp [u3h, StateT.run_bind, read_cell D.toLaws own live, first, second, run, value,
          test, save, move, loop]
      · simpa [List.filter_cons, test, list, fill] using out

theorem skid_run (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
    (input : Spine a xs) (spec : OnList R slam b xs (truth ∘ p)) :
    Returns R s (u3qb_skid R slam (xs.length+1) a b)
      (list (xs.filter p) ◃ list (xs.filter (fun x => !(p x)))) rs := by
  cases input with
  | nil => exact finish D (base := R.pending s) .nil own rfl
  | @cons t xs i x input =>
    obtain ⟨u, site, held⟩ := D.gain own hb
    obtain ⟨v, gain, both⟩ := D.gain held (ha.weaken b)
    obtain ⟨r, w, run, done⟩ := skid_iter D (base := R.pending s) .nil both
      ((D.gain_pending gain).trans (D.gain_pending site)) (.cons input) spec
    refine ⟨r, w, ?_, done⟩
    have nz : (0 : Noun) ≠ (Ref.cell i x t).val := by intro e; cases e
    simpa [u3qb_skid, partitionList, nz, StateT.run_bind, site, gain, build, cursor] using run

end C

namespace Nock

private theorem skid_test {gate x y : Noun} (h : Applies gate x y) (result t ctx : Noun) :
    Eval (result ◃ body Battery.skid ◃ Battery.skid ◃ ((x ◃ t) ◃ gate) ◃ ctx)
      (8 ◃ (0 ◃ 61) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ 0 ◃ 248) ◃ 0 ◃ 2) y := by
  obtain ⟨_, _, _, rfl, run⟩ := h
  exact .push (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl run)

/-- Nock computes the partition of the tail before testing the head.
    The shared gate specification makes the traversal order immaterial. -/
private theorem skid_iter {gate : Noun} (spec : ∀ x ∈ xs, Applies gate x (truth (p x))) (ctx : Noun) :
    Eval (body Battery.skid ◃ Battery.skid ◃ (list xs ◃ gate) ◃ ctx) (body Battery.skid)
      (list (xs.filter p) ◃ list (xs.filter (fun x => !(p x)))) := by
  induction xs with
  | nil => exact .yes (.same .const (.axis rfl)) .const
  | cons x xs ih =>
    refine .no (.diff .const (.axis rfl) (by intro e; cases e))
      (.push (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (ih (fun y m => spec y (.tail _ m)))) ?_)
    have test := skid_test (spec x (.head _))
      (list (xs.filter p) ◃ list (xs.filter (fun x => !(p x)))) (list xs) ctx
    cases e : p x <;> rw [e] at test <;> simp only [List.filter_cons, e, Bool.not_true,
      Bool.not_false, Bool.false_eq_true, ite_true, ite_false, list]
    · exact .no test (.pair (.axis rfl) (.pair (.axis rfl) (.axis rfl)))
    · exact .yes test (.pair (.pair (.axis rfl) (.axis rfl)) (.axis rfl))

theorem skid_gate {gate : Noun} (spec : ∀ x ∈ xs, Applies gate x (truth (p x))) (ctx : Noun) :
    Eval (Battery.skid ◃ (list xs ◃ gate) ◃ ctx) Battery.skid
      (list (xs.filter p) ◃ list (xs.filter (fun x => !(p x)))) :=
  .push .const (.call (.axis rfl) rfl (skid_iter spec ctx))

theorem skid (spec : OnList R slam b xs (truth ∘ p)) (ctx : Noun) :
    Eval (Battery.skid ◃ (list xs ◃ b.val) ◃ ctx) Battery.skid
      (list (xs.filter p) ◃ list (xs.filter (fun x => !(p x)))) :=
  skid_gate (fun x h => (spec x h).nock) ctx

end Nock

theorem skid (D : DeferredLaws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
    (input : Spine a xs) (spec : OnList R slam b xs (truth ∘ p)) (ctx : Noun) :
    Equivalent R s (u3qb_skid R slam (xs.length+1) a b) rs
      (Battery.skid ◃ (list xs ◃ b.val) ◃ ctx) Battery.skid :=
  agree (skid_run D own ha hb input spec) (Nock.skid spec ctx)

end Jets

namespace Jets.Entry
open C

variable {H : Type} {R : Runtime H} {slam : Slam H} {cor a b : Ref} {s : H} {rs : List Ref}
  {xs : List Noun} {p : Noun → Bool} {ctx : Noun} (D : DeferredLaws R)
  (own : Own R s rs) (live : Live rs cor) (args : Arguments cor a b) (input : Spine a xs)
include D own live args input

theorem skid (core : cor.val = Battery.skid ◃ (list xs ◃ b.val) ◃ ctx)
    (spec : OnList R slam b xs (truth ∘ p)) :
    Equivalent R s (u3wb_skid R slam (xs.length+1) cor) rs cor.val Battery.skid := by
  rw [core]
  obtain ⟨_, _, _, _, _, rfl⟩ := args
  refine replace (Jets.skid D own live.tail.head.head live.tail.head.tail input spec ctx) ?_
  simp [u3wb_skid, sample, u3h, u3t, StateT.run_bind, read_cell D.toLaws own live,
    read_cell D.toLaws own live.tail, read_cell D.toLaws own live.tail.head]

end Jets.Entry
