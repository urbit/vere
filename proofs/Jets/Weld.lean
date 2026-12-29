import Jets.Correct

namespace Jets

/-- Exact sharing specification. The result has one fresh cell per input
    cell, the very same head handles, and b itself as its final tail.
    The forbidden addresses grow on descent, so the new cells are distinct. -/
inductive Copied (rs : List Ref) : List Nat → Ref → Ref → Ref → Prop where
  | nil : Copied rs used (.atom 0 addr) b b
  | cons : i ∉ used → Fresh rs i → Copied rs (i :: used) t b r →
      Copied rs used (.cell j x t) b (.cell i x r)

variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {a b : Ref}

theorem Copied.value {used : List Nat} {r : Ref} {xs : List Noun}
    (copy : Copied rs used a b r) (input : a.val = list xs) :
    r.val = xs.foldr Noun.cell b.val := by
  induction copy generalizing xs with
  | nil => cases xs <;> first | rfl | cases input
  | cons _ _ _ ih =>
    cases xs with
    | nil => cases input
    | cons x xs =>
      obtain ⟨rfl, ht⟩ := Noun.cell.inj input
      exact congrArg (Noun.cell _) (ih ht)

/-- In addition to Returns, recover the exact shape of the output and
    restore the incoming set of deferred allocations, even if nonempty. -/
def Welded (R : Runtime H) (s : H) (op : Op H Ref) (a b : Ref) (before after : List Ref) : Prop :=
  ∃ r t, op.run s = some (r,t) ∧ Copied before (R.pending s) a b r ∧
    Own R t (r :: after) ∧ R.pending t = R.pending s

theorem Welded.returns {op : Op H Ref} {before : List Ref} {xs : List Noun}
    (h : Welded R s op a b before rs) (input : a.val = list xs) :
    Returns R s op (xs.foldr Noun.cell b.val) rs := by
  obtain ⟨r, t, run, copy, own, _⟩ := h
  exact ⟨r, t, run, copy.value input, own⟩

private theorem Live.frame (ha : Live rs a) (xs : List Ref) : Live (xs ++ rs) a := by
  induction xs with
  | nil => exact ha
  | cons x _ ih => exact ih.weaken x

namespace C

/-- Plug the final tail into an already built prefix, newest frame first. -/
private def plug : Frames → Ref → Ref
  | [], b => b
  | (i,a) :: fs, b => plug fs (.cell i a b)

private theorem seal_all (M : DeferredLaws R) {fs : Frames} {base : List Nat}
    (own : Own R s (b :: (fs.map Prod.snd ++ rs)))
    (pending : R.pending s = fs.map Prod.fst ++ base) :
    ∃ t, (sealAll R fs b).run s = some (plug fs b,t) ∧
      Own R t (plug fs b :: rs) ∧ R.pending t = base := by
  induction fs generalizing s b with
  | nil => exact ⟨s, rfl, own, pending⟩
  | cons f fs ih =>
    obtain ⟨i, x⟩ := f
    obtain ⟨t, run, post, rest⟩ :=
      M.sealCell (i := i) (ids := fs.map Prod.fst ++ base) pending
        (Own.swap (a := b) (b := x) (rs := fs.map Prod.snd ++ rs) own)
    obtain ⟨u, loop, done⟩ := ih post rest
    exact ⟨u, by simp [sealAll, plug, StateT.run_bind, run, loop], done⟩

/-- At the top of the loop, lit is exactly the gap in pro. The pending
    cells and their retained heads are in one-to-one correspondence.
    Only the original, borrowed inputs are traversed. -/
private theorem weld_iter (M : DeferredLaws R) {fs : Frames} {base : List Nat}
    {fuel : Nat} {xs : List Noun} (bound : xs.length < fuel)
    (own : Own R s (fs.map Prod.snd ++ rs)) (pending : R.pending s = fs.map Prod.fst ++ base)
    (ha : Live rs a) (hb : Live rs b) (input : a.val = list xs) :
    ∃ r t, (weldLoop R fuel a b (.gap fs) (cursor fs)).run s = some (plug fs r,t) ∧
      Copied rs (R.pending s) a b r ∧ Own R t (plug fs r :: rs) ∧ R.pending t = base := by
  induction xs generalizing a s fuel fs with
  | nil =>
    cases a with
    | cell => cases input
    | atom n addr =>
      cases input
      cases fuel with
      | zero => omega
      | succ fuel =>
        obtain ⟨t, gain, post⟩ := M.gain own (hb.frame _)
        obtain ⟨u, run, done⟩ := seal_all M post ((M.gain_pending gain).trans pending)
        refine ⟨b, u, ?_, .nil, done⟩
        have stop : (Ref.atom 0 addr).val = 0 := rfl
        simp [weldLoop, stop, StateT.run_bind, gain, store, publish, run]
  | cons x xs ih =>
    cases fuel with
    | zero => omega
    | succ fuel =>
      cases a with
      | atom => cases input
      | cell j head tail =>
        obtain ⟨rfl, ht⟩ := Noun.cell.inj input
        obtain ⟨i, t, alloc, held, pushed, unused, fresh⟩ := M.reserve own
        obtain ⟨u, gain, post⟩ := M.gain held (ha.head.frame _)
        have more : R.pending u = i :: R.pending s := (M.gain_pending gain).trans pushed
        obtain ⟨r, v, loop, copy, done⟩ :=
          ih (fs := (i,head) :: fs) (fuel := fuel) (by simp at bound; omega)
            post (by rw [more, pending]; rfl) ha.tail ht
        rw [more] at copy
        have disjoint : Fresh rs i := ⟨fresh.1, fun live => fresh.2 (live.frame _)⟩
        refine ⟨.cell i head r, v, ?_, .cons unused disjoint copy, done⟩
        have nz : (0 : Noun) ≠ (Ref.cell j head tail).val := by intro e; cases e
        simpa [weldLoop, nz, StateT.run_bind, read_cell M.toLaws own (ha.frame _),
          defcons, alloc, gain, store, cursor, plug] using loop

theorem weld (M : DeferredLaws R) {xs : List Noun} {fuel : Nat} (bound : xs.length < fuel)
    (own : Own R s rs) (ha : Live rs a) (hb : Live rs b) (input : a.val = list xs) :
    Welded R s (u3qb_weld R fuel a b) a b rs rs :=
  weld_iter M (fs := []) (base := R.pending s) bound own rfl ha hb input

theorem weld_owned (M : DeferredLaws R) {xs : List Noun} {fuel : Nat} (bound : xs.length < fuel)
    (own : Own R s (a :: b :: rs)) (input : a.val = list xs) :
    Welded R s (u3kb_weld R fuel a b) a b (a :: b :: rs) rs := by
  obtain ⟨r, t, run, copy, post, pending⟩ :=
    weld M bound own (.root (.head _)) (.root (.tail _ (.head _))) input
  obtain ⟨u, loseA, first⟩ := M.lose post.swap
  obtain ⟨v, loseB, done⟩ := M.lose first.swap
  refine ⟨r, v, ?_, copy, done, ?_⟩
  · simp [u3kb_weld, StateT.run_bind, run, loseA, loseB]
  · rw [M.lose_pending loseB, M.lose_pending loseA, pending]

theorem weld_entry (M : DeferredLaws R) {xs : List Noun} {fuel i j k : Nat}
    {bat ctx : Ref} (bound : xs.length < fuel) (own : Own R s rs)
    (live : Live rs (.cell i bat (.cell j (.cell k a b) ctx))) (input : a.val = list xs) :
    Welded R s (u3wb_weld R fuel (.cell i bat (.cell j (.cell k a b) ctx))) a b rs rs := by
  obtain ⟨r, t, run, done⟩ := weld M bound own live.tail.head.head live.tail.head.tail input
  refine ⟨r, t, ?_, done⟩
  simp [u3wb_weld, sample, u3h, u3t, StateT.run_bind, read_cell M.toLaws own live,
    read_cell M.toLaws own live.tail, read_cell M.toLaws own live.tail.head, run]

end C
end Jets
