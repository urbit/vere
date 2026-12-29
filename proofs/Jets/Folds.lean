import Jets.FoldNock

namespace Jets
open C

variable {H : Type} {R : Runtime H} {slam : Slam H} {a b acc : Ref} {s : H} {rs : List Ref}
  {xs : List Noun} {f : Noun → Noun → Noun} {bat old start env ctx : Noun}

private theorem reorder {ss : List Ref} (own : Own R s rs) (h : rs.Perm ss) :
    Own R s ss := ⟨own.1, own.2.trans (h.filter _)⟩

namespace C

variable (D : DeferredLaws R)
include D

private theorem seed_run (own : Own R s rs) (hb : Live rs b)
    (shape : b.val = bat ◃ (old ◃ start) ◃ env) :
    Returns R s (seed R b) start rs := by
  obtain ⟨_, _, _, rfl, _, payload⟩ := Entry.asCell shape
  obtain ⟨_, _, _, rfl, pair, _⟩ := Entry.asCell payload
  obtain ⟨_, _, _, rfl, _, value⟩ := Entry.asCell pair
  obtain ⟨t, gain, post⟩ := D.gain own hb.tail.head.tail
  refine ⟨_, t, ?_, value, post⟩
  simp [seed, sample, u3t, u3h, StateT.run_bind, read_cell D.toLaws own hb,
    read_cell D.toLaws own hb.tail, read_cell D.toLaws own hb.tail.head, gain]

private theorem roll_iter (own : Own R s (a :: b :: acc :: rs))
    (input : Spine a xs) (spec : FoldSteps R slam b xs f) :
    Returns R s (rollLoop R slam (xs.length+1) a b acc) (foldForward f acc.val xs) rs := by
  induction input generalizing s acc with
  | nil =>
    obtain ⟨t, lose, post⟩ := D.lose (a := b) (rs := acc :: rs) own
    exact ⟨acc, t, by simp [rollLoop, show nul.val = 0 from rfl, lose], rfl, post⟩
  | @cons t xs i x input ih =>
    let cell := Ref.cell i x t
    have live : Live (cell :: b :: acc :: rs) cell := .root (.head _)
    have held : Own R s (acc :: cell :: b :: rs) :=
      reorder own (List.perm_middle (l₁ := [cell,b]))
    have root : Live (cell :: b :: rs) cell := .root (.head _)
    obtain ⟨arg, u, alloc, val, ready⟩ := prepend D.toLaws (y := pure acc) held root.head
      ⟨acc, s, rfl, rfl, held⟩ (fun {v} h => ⟨acc, v, rfl, rfl, h⟩)
    obtain ⟨r, v, run, out, _, _, next, _⟩ :=
      (spec x.val (.head _) acc.val).run val (.root (.tail _ (.head _))) ready
    have active : Own R v (cell :: b :: r :: rs) :=
      reorder next (List.perm_middle (l₁ := [cell,b])).symm
    obtain ⟨w, move, more, _⟩ := advance_run D active
    obtain ⟨o, z, loop, result, post⟩ := ih more spec.tail
    refine ⟨o, z, ?_, by rw [result, out]; rfl, post⟩
    have nz : (0 : Noun) ≠ cell.val := by intro e; cases e
    rw [List.length_cons, rollLoop, ite_eq_right nz]
    simp [u3h, StateT.run_bind, read_cell D.toLaws own live, alloc, run, move, loop]

theorem roll_run (own : Own R s rs) (ha : Live rs a) (hb : Live rs b) (input : Spine a xs)
    (shape : b.val = bat ◃ (old ◃ start) ◃ env) (spec : FoldSteps R slam b xs f) :
    Returns R s (u3qb_roll R slam (xs.length+1) a b) (foldForward f start xs) rs := by
  obtain ⟨acc, t, init, value, held⟩ := seed_run D own hb shape
  cases input with
  | nil => exact ⟨_, t, by simp [u3qb_roll, rollList, show nul.val = 0 from rfl, init], value, held⟩
  | @cons tail xs i x input =>
    obtain ⟨u, site, prepared⟩ := D.gain held (hb.weaken acc)
    obtain ⟨v, gain, active⟩ := D.gain prepared ((ha.weaken acc).weaken b)
    obtain ⟨out, w, run, result, post⟩ := roll_iter D active (.cons input) spec
    refine ⟨_, w, ?_, by rw [← value]; exact result, post⟩
    have nz : (0 : Noun) ≠ (Ref.cell i x tail).val := by intro e; cases e
    rw [List.length_cons] at run
    simp [u3qb_roll, rollList, StateT.run_bind, init, nz, site, gain, run]

/-- Every slot on the road pile owns its own retained reference, even
    when several elements alias. Reading the input never consumes it. -/
private theorem push_run {stack : List Ref} (own : Own R s (stack ++ rs))
    (ha : Live rs a) (input : Spine a xs) :
    ∃ pile t, (pilePush R (xs.length+1) a stack).run s = some (pile,t) ∧
      pile.map Ref.val = xs.reverse ++ stack.map Ref.val ∧ Own R t (pile ++ rs) := by
  induction input generalizing stack s with
  | nil => exact ⟨stack, s, rfl, rfl, own⟩
  | @cons tail xs i x input ih =>
    obtain ⟨u, gain, post⟩ := D.gain own (ha.head.frame stack)
    obtain ⟨pile, t, run, result, done⟩ := ih (stack := x :: stack) post ha.tail
    refine ⟨pile, t, ?_, by simp [result], done⟩
    have nz : (0 : Noun) ≠ (Ref.cell i x tail).val := by intro e; cases e
    rw [List.length_cons, pilePush, ite_eq_right nz]
    simp [StateT.run_bind, read_cell D.toLaws own (ha.frame stack), gain, run]

private theorem pop_run (pile : List Ref) (own : Own R s (acc :: b :: (pile ++ rs)))
    (spec : FoldSteps R slam b (pile.map Ref.val) f) :
    Returns R s (pilePop R slam b pile acc) (foldForward f acc.val (pile.map Ref.val)) rs := by
  induction pile generalizing s acc with
  | nil =>
    obtain ⟨t, lose, post⟩ := D.lose own.swap
    exact ⟨acc, t, by simp [pilePop, lose], rfl, post⟩
  | cons x pile ih =>
    have top : Own R s (x :: acc :: b :: (pile ++ rs)) :=
      reorder own (List.perm_middle (l₁ := [acc,b]))
    obtain ⟨i, u, alloc, ready⟩ := D.cons top
    obtain ⟨r, v, run, out, _, _, next, _⟩ :=
      (spec x.val (.head _) acc.val).run (arg := .cell i x acc) rfl (.root (.head _)) ready
    obtain ⟨o, w, loop, result, post⟩ := ih next spec.tail
    refine ⟨o, w, ?_, by rw [result, out]; rfl, post⟩
    simp [pilePop, StateT.run_bind, alloc, run, loop]

theorem reel_run (own : Own R s rs) (ha : Live rs a) (hb : Live rs b) (input : Spine a xs)
    (shape : b.val = bat ◃ (old ◃ start) ◃ env) (spec : FoldSteps R slam b xs f) :
    Returns R s (u3qb_reel R slam (xs.length+1) a b) (xs.foldr f start) rs := by
  obtain ⟨acc, t, init, value, held⟩ := seed_run D own hb shape
  cases input with
  | nil => exact ⟨_, t, by simp [u3qb_reel, reelList, show nul.val = 0 from rfl, init], value, held⟩
  | @cons tail xs i x input =>
    obtain ⟨pile, u, push, rev, pushed⟩ :=
      push_run D (stack := []) held (ha.weaken acc) (.cons input)
    rw [List.map_nil, List.append_nil] at rev
    obtain ⟨v, site, prepared⟩ := D.gain pushed ((hb.weaken acc).frame pile)
    have active : Own R v (acc :: b :: (pile ++ rs)) :=
      (reorder prepared (List.Perm.cons b (List.perm_middle (l₁ := pile)))).swap
    have steps : FoldSteps R slam b (pile.map Ref.val) f := by
      rw [rev]
      exact fun y h => spec y (List.mem_reverse.mp h)
    obtain ⟨out, w, run, result, post⟩ := pop_run D pile active steps
    refine ⟨_, w, ?_, ?_, post⟩
    · have nz : (0 : Noun) ≠ (Ref.cell i x tail).val := by intro e; cases e
      rw [List.length_cons] at push
      simp [u3qb_reel, reelList, StateT.run_bind, nz, init, push, site, run]
    · rw [result, rev, foldForward, List.foldl_reverse, value]

end C

section
variable (D : DeferredLaws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
  (input : Spine a xs) (shape : b.val = bat ◃ (old ◃ start) ◃ env)
  (spec : FoldSteps R slam b xs f)
include D own ha hb input shape spec

theorem roll (ctx : Noun) :
    Equivalent R s (u3qb_roll R slam (xs.length+1) a b) rs
      (Battery.roll ◃ (list xs ◃ b.val) ◃ ctx) Battery.roll :=
  agree (roll_run D own ha hb input shape spec) (Nock.roll shape spec ctx)

theorem reel (ctx : Noun) :
    Equivalent R s (u3qb_reel R slam (xs.length+1) a b) rs
      (Battery.reel ◃ (list xs ◃ b.val) ◃ ctx) Battery.reel :=
  agree (reel_run D own ha hb input shape spec) (Nock.reel shape spec ctx)
end

namespace Entry
variable {cor : Ref} (D : DeferredLaws R) (own : Own R s rs) (live : Live rs cor)
  (args : Arguments cor a b) (input : Spine a xs)
  (shape : b.val = bat ◃ (old ◃ start) ◃ env) (spec : FoldSteps R slam b xs f)
include D own live args input shape spec

theorem roll (core : cor.val = Battery.roll ◃ (list xs ◃ b.val) ◃ ctx) :
    Equivalent R s (u3wb_roll R slam (xs.length+1) cor) rs cor.val Battery.roll := by
  rw [core]
  obtain ⟨_, _, _, _, _, rfl⟩ := args
  refine replace (Jets.roll D own live.tail.head.head live.tail.head.tail input shape spec ctx) ?_
  simp [u3wb_roll, u3h, u3t, StateT.run_bind, read_cell D.toLaws own live,
    read_cell D.toLaws own live.tail, read_cell D.toLaws own live.tail.head]

theorem reel (core : cor.val = Battery.reel ◃ (list xs ◃ b.val) ◃ ctx) :
    Equivalent R s (u3wb_reel R slam (xs.length+1) cor) rs cor.val Battery.reel := by
  rw [core]
  obtain ⟨_, _, _, _, _, rfl⟩ := args
  refine replace (Jets.reel D own live.tail.head.head live.tail.head.tail input shape spec ctx) ?_
  simp [u3wb_reel, u3h, u3t, StateT.run_bind, read_cell D.toLaws own live,
    read_cell D.toLaws own live.tail, read_cell D.toLaws own live.tail.head]

end Entry
end Jets
