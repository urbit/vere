import Jets.GateSpec

namespace Jets

def choose (keep : Bool) (p : Noun → Bool) (x : Noun) : Option Noun :=
  if p x = keep then some x else none

namespace C

variable {H : Type} {R : Runtime H} {slam : Slam H} {s : H} {a b : Ref} {rs : List Ref}
  {xs : List Noun} {fs : Frames} {base : List Nat} {f : Noun → Option Noun}

private theorem rotate {x : Ref} (own : Own R s (x :: a :: b :: rs)) :
    Own R s (a :: b :: x :: rs) :=
  ⟨own.1, own.swap.2.trans ((List.Perm.cons a (List.Perm.swap b x rs)).filter _)⟩

/-- Keep two independent credits for the moving input and the gate site
    ahead of the credits of all the stored heads. -/
private structure Active (R : Runtime H) (s : H) (a b : Ref) (rs : List Ref)
    (fs : Frames) (base : List Nat) : Prop where
  own : Own R s (a :: b :: (fs.map Prod.snd ++ rs))
  pending : R.pending s = fs.map Prod.fst ++ base

private def Emits (R : Runtime H) (b : Ref) (emit : Emit H) (x : Noun) (out : Option Noun) :=
  ∀ {s a i rs fs base}, Active R s a b rs fs base → i.val = x →
    Live (a :: b :: (fs.map Prod.snd ++ rs)) i →
    ∃ gs t, (emit i b (.gap fs) (cursor fs)).run s = some ((.gap gs, cursor gs), t) ∧
      Active R t a b rs gs base ∧ ∀ ys, fill gs (list ys) = fill fs (list (out.toList ++ ys))

variable (D : DeferredLaws R)
include D

private theorem turn_step {x y : Noun} (call : Call R slam b x y) :
    Emits R b (emitTurn R slam) x (some y) := by
  intro s a i rs fs base held val live
  obtain ⟨id, t, alloc, own, pushed, _, _⟩ := D.reserve held.own
  obtain ⟨u, gain, post⟩ := D.gain own live
  obtain ⟨r, v, run, result, _, _, done, pending⟩ := call.run val (.root (.tail _ (.head _))) post
  refine ⟨(id,r) :: fs, v, ?_, ⟨rotate done, ?_⟩, ?_⟩
  · simp [emitTurn, StateT.run_bind, defcons, alloc, gain, run, store, cursor]
  · rw [pending, D.gain_pending gain, pushed, held.pending]; rfl
  · intro ys; rw [← result]; rfl

private theorem filter_step {x : Noun} {p : Noun → Bool} (keep : Bool)
    (call : Call R slam b x (truth (p x))) :
    Emits R b (emitFilter R slam keep) x (choose keep p x) := by
  intro s a i rs fs base held val live
  subst x
  obtain ⟨t, first, one⟩ := D.gain held.own live
  obtain ⟨u, second, two⟩ := D.gain one (live.weaken i)
  obtain ⟨r, v, run, test, post, pending⟩ :=
    predicate_run call (.root (.tail _ (.tail _ (.head _)))) two
  have same := pending.trans ((D.gain_pending second).trans (D.gain_pending first))
  by_cases e : p i.val = keep
  · obtain ⟨id, w, alloc, own, pushed, _, _⟩ := D.reserve post
    refine ⟨(id,i) :: fs, w, ?_, ⟨rotate own, ?_⟩, ?_⟩
    · simp [emitFilter, StateT.run_bind, first, second, run, test, e, defcons, alloc, store, cursor]
    · rw [pushed, same, held.pending]; rfl
    · intro ys; rw [choose, ite_eq_left e]; rfl
  · obtain ⟨w, lose, done⟩ := D.lose post
    refine ⟨fs, w, ?_, ⟨done, (D.lose_pending lose).trans (same.trans held.pending)⟩, ?_⟩
    · simp [emitFilter, StateT.run_bind, first, second, run, test, e, lose]
    · intro ys; rw [choose, ite_eq_right e]; rfl

private theorem murn_step {x : Noun} {y : Option Noun} (call : Call R slam b x (unitNoun y)) :
    Emits R b (emitMurn R slam) x y := by
  intro s a i rs fs base held val live
  obtain ⟨t, first, one⟩ := D.gain held.own live
  obtain ⟨r, u, run, result, zero, _, post, pending⟩ :=
    call.run val (.root (.tail _ (.head _))) one
  have same := pending.trans ((D.gain_pending first).trans held.pending)
  cases y with
  | none =>
    have h := zero rfl
    subst r
    refine ⟨fs, u, ?_, ⟨post, same⟩, fun _ => rfl⟩
    simp [emitMurn, StateT.run_bind, first, run, result, unitNoun]
  | some y =>
    obtain ⟨k, head, tail, rfl, _, rfl⟩ := Entry.asCell result
    obtain ⟨id, v, alloc, own, pushed, _, _⟩ := D.reserve post
    have cell := read_cell D.toLaws own (.root (.head _))
    obtain ⟨w, gain, both⟩ := D.gain own (.tail (.root (.head _)))
    obtain ⟨z, lose, done⟩ := D.lose both.swap
    refine ⟨(id,tail) :: fs, z, ?_, ⟨rotate done, ?_⟩, fun _ => rfl⟩
    · simp [emitMurn, StateT.run_bind, first, run, result, unitNoun, defcons, alloc, u3t,
        cell, gain, store, cursor, lose]
    · rw [D.lose_pending lose, D.gain_pending gain, pushed, same]; rfl

private theorem map_iter {emit : Emit H} (held : Active R s a b rs fs base)
    (input : Spine a xs) (step : ∀ x ∈ xs, Emits R b emit x (f x)) :
    Finished R s (mapLoop R emit (xs.length+1) a b (.gap fs) (cursor fs))
      (fill fs (list (xs.filterMap f))) rs base := by
  induction input generalizing s fs with
  | nil =>
    obtain ⟨t, lose, post⟩ := D.lose (a := b) (rs := fs.map Prod.snd ++ rs) held.own
    obtain ⟨u, run, done⟩ :=
      seal_all D post.nul ((D.lose_pending lose).trans held.pending)
    refine ⟨_, u, ?_, plug_val fs nul, done⟩
    simp [mapLoop, show nul.val = 0 from rfl, StateT.run_bind, lose, finishMap, store, publish, run]
  | @cons t xs i x input ih =>
    have live := Live.root (List.mem_cons_self (a := Ref.cell i x t)
      (l := b :: (fs.map Prod.snd ++ rs)))
    obtain ⟨gs, u, emitRun, next, value⟩ := step _ (.head _) held rfl live.head
    obtain ⟨v, move, post, pending⟩ := advance_run D next.own
    obtain ⟨r, w, run, result, done⟩ := ih (fs := gs) ⟨post, pending.trans next.pending⟩
      (fun y mem => step y (.tail _ mem))
    refine ⟨r, w, ?_, ?_, done⟩
    · have nz : (0 : Noun) ≠ (Ref.cell i x t).val := by intro e; cases e
      rw [List.length_cons, mapLoop, ite_eq_right nz]
      simp [u3h, StateT.run_bind, read_cell D.toLaws held.own live, emitRun, move, run]
    · rw [result, value, List.filterMap_cons]
      cases f x.val <;> rfl

private theorem build_run {emit : Emit H} (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
    (input : Spine a xs) (step : ∀ x ∈ xs, Emits R b emit x (f x)) :
    Finished R s (buildList R emit (xs.length+1) a b)
      (list (xs.filterMap f)) rs (R.pending s) := by
  cases input with
  | nil => exact ⟨nul, s, rfl, rfl, own.nul, rfl⟩
  | @cons t xs i x input =>
    obtain ⟨u, site, held⟩ := D.gain own hb
    obtain ⟨v, gain, both⟩ := D.gain held (ha.weaken b)
    have active : Active R v (.cell i x t) b rs [] (R.pending s) :=
      ⟨both, (D.gain_pending gain).trans (D.gain_pending site)⟩
    obtain ⟨r, w, run, done⟩ := map_iter D active (.cons input) step
    refine ⟨r, w, ?_, done⟩
    have nz : (0 : Noun) ≠ (Ref.cell i x t).val := by intro e; cases e
    simpa [buildList, nz, StateT.run_bind, site, gain, cursor] using run

variable (own : Own R s rs) (ha : Live rs a) (hb : Live rs b) (input : Spine a xs)
include own ha hb input

theorem turn_run {g : Noun → Noun} (spec : OnList R slam b xs g) :
    Finished R s (u3qb_turn R slam (xs.length+1) a b) (list (xs.map g)) rs (R.pending s) := by
  simpa only [u3qb_turn, List.filterMap_eq_map] using
    build_run D (f := some ∘ g) own ha hb input (fun x h => turn_step D (spec x h))

theorem filter_run {p : Noun → Bool} (spec : OnList R slam b xs (truth ∘ p)) (keep : Bool) :
    Finished R s (buildList R (emitFilter R slam keep) (xs.length+1) a b)
      (list (xs.filterMap (choose keep p))) rs (R.pending s) :=
  build_run D own ha hb input (fun x h => filter_step D keep (spec x h))

theorem murn_run (spec : OnList R slam b xs (unitNoun ∘ f)) :
    Finished R s (u3qb_murn R slam (xs.length+1) a b)
      (list (xs.filterMap f)) rs (R.pending s) :=
  build_run D own ha hb input (fun x h => murn_step D (spec x h))

end C
end Jets
