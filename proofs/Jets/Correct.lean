import Jets.Lifted

namespace Jets.C

variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {a b : Ref}

private theorem consume (M : Laws R) {op : Op H Ref} {out : Noun}
    (q : Returns R s op out (a :: rs)) :
    Returns R s (do let r ← op; R.u3z a; pure r) out rs := by
  obtain ⟨r, t, run, value, post⟩ := q
  obtain ⟨u, lose, done⟩ := M.lose post.swap
  exact ⟨r, u, by simp [StateT.run_bind, run, lose], value, done⟩

variable {m n i j : Nat}

private theorem compare_atoms (M : Laws R) (own : Own R s rs)
    (ha : Live rs (.atom m i)) (hb : Live rs (.atom n j)) :
    (u3r_comp R (.atom m i) (.atom n j)).run s = some (comp m n, s) := by
  simp [u3r_comp, StateT.run_bind, M.read own ha, M.read own hb]

theorem lth (M : Laws R) (own : Own R s rs)
    (ha : Live rs (.atom m i)) (hb : Live rs (.atom n j)) :
    Returns R s (u3qa_lth R (.atom m i) (.atom n j)) (loobean (m < n)) rs := by
  refine ⟨_, s, ?_, ?_, own.flag (-1 = comp m n)⟩
  · simp [u3qa_lth, compare_atoms M own ha hb]
  · rw [flag_val]
    unfold comp loobean
    grind

theorem min (M : Laws R) (own : Own R s rs)
    (ha : Live rs (.atom m i)) (hb : Live rs (.atom n j)) :
    Returns R s (u3qa_min R (.atom m i) (.atom n j)) (.atom (Min.min m n)) rs := by
  unfold Returns
  simp only [u3qa_min, StateT.run_bind, compare_atoms M own ha hb]
  by_cases h : m < n
  · obtain ⟨t, gain, post⟩ := M.gain own ha
    exact ⟨_, t, by simp [comp_lt, h, gain], by rw [Nat.min_eq_left (by omega)]; rfl, post⟩
  · obtain ⟨t, gain, post⟩ := M.gain own hb
    exact ⟨_, t, by simp [comp_lt, h, gain], by rw [Nat.min_eq_right (by omega)]; rfl, post⟩

theorem min_owned (M : Laws R) (own : Own R s (.atom m i :: .atom n j :: rs)) :
    Returns R s (u3ka_min R (.atom m i) (.atom n j)) (.atom (Min.min m n)) rs := by
  obtain ⟨r, t, run, value, post⟩ := min M own (.root (.head _)) (.root (.tail _ (.head _)))
  obtain ⟨u, loseA, first⟩ := M.lose post.swap
  obtain ⟨v, loseB, done⟩ := M.lose first.swap
  exact ⟨r, v, by simp [u3ka_min, StateT.run_bind, run, loseA, loseB], value, done⟩

/-- Connect the read API to direct words and canonical indirect buffers. -/
theorem compare_words (M : Laws R) (own : Own R s rs) {tag : Nat} (pos : 0 < tag)
    (x y : Words.Atom tag) (alias : x.raw = y.raw → x.val = y.val)
    (ha : Live rs (.atom x.val i)) (hb : Live rs (.atom y.val j)) :
    (u3r_comp R (.atom x.val i) (.atom y.val j)).run s = some (Words.compare x y, s) := by
  rw [Words.correct pos x y alias]
  exact compare_atoms M own ha hb

private theorem wed_equal (M : Laws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
    (eq : rift a.val b.val = 0) :
    ∃ t, (wed R a b).run s = some ((),t) ∧ Own R t rs := by
  unfold wed
  split
  · exact ⟨_, rfl, own⟩
  · exact M.wed own ha hb ((rift_zero _ _).mp eq)

theorem rift_correct (M : Laws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b) :
    ∃ t, (u3r_rift R a b).run s = some (rift a.val b.val,t) ∧ Own R t rs := by
  induction a generalizing b s with
  | atom m i =>
    cases b with
    | atom n j =>
      refine ⟨s, ?_, own⟩
      rw [u3r_rift]
      split
      · rename_i h
        rw [h, (rift_zero _ _).mpr rfl]
        rfl
      · simp [StateT.run_bind, M.read own ha, M.read own hb, compare_atoms M own ha hb,
          Ref.val, rift]
    | cell =>
      refine ⟨s, ?_, own⟩
      rw [u3r_rift]
      simp [StateT.run_bind, M.read own ha, M.read own hb, Ref.val, rift]
  | cell i x y ih it =>
    cases b with
    | atom =>
      refine ⟨s, ?_, own⟩
      rw [u3r_rift]
      simp [StateT.run_bind, M.read own ha, M.read own hb, Ref.val, rift]
    | cell j u v =>
      by_cases same : Ref.cell i x y = Ref.cell j u v
      · refine ⟨s, ?_, own⟩
        rw [same, (rift_zero _ _).mpr rfl, u3r_rift]
        simp
      obtain ⟨t, first, pt⟩ := ih own ha.head hb.head
      by_cases he : rift x.val u.val = 0
      · obtain ⟨w, headWed, pw⟩ := wed_equal M pt ha.head hb.head he
        obtain ⟨z, last, pz⟩ := it pw ha.tail hb.tail
        by_cases te : rift y.val v.val = 0
        · obtain ⟨q, tailWed, pq⟩ := wed_equal M pz ha.tail hb.tail te
          refine ⟨q, ?_, pq⟩
          rw [u3r_rift]
          simp [same, StateT.run_bind, M.read own ha, M.read own hb, first, he, headWed,
            last, te, tailWed, Ref.val, rift]
        · refine ⟨z, ?_, pz⟩
          rw [u3r_rift]
          simp [same, StateT.run_bind, M.read own ha, M.read own hb, first, he, headWed,
            last, te, Ref.val, rift]
      · refine ⟨t, ?_, pt⟩
        rw [u3r_rift]
        simp [same, StateT.run_bind, M.read own ha, M.read own hb, first, he, Ref.val, rift]

theorem dor (M : Laws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b) :
    Returns R s (u3qc_dor R a b) (loobean (0 ≥ rift a.val b.val)) rs := by
  obtain ⟨t, run, post⟩ := rift_correct M own ha hb
  refine ⟨_, t, ?_, flag_val _, post.flag _⟩
  simp [u3qc_dor, run]

/-- An owned accumulator b and a borrowed element a. The tail computation
    must work even with the extra outstanding credit if u3k goes first. -/
private theorem prepend (M : Laws R) {y : Op H Ref} {out : Noun}
    (own : Own R s (b :: rs)) (ha : Live rs a)
    (tail : Returns R s y out rs)
    (framed : ∀ {t}, Own R t (b :: a :: rs) → Returns R t y out (a :: rs)) :
    Returns R s (consM R (R.u3k a) y) (a.val ◃ out) rs := by
  cases order : R.leftFirst s with
  | true =>
    obtain ⟨t, gain, post⟩ := M.gain own (ha.weaken b)
    obtain ⟨r, u, run, value, rest⟩ := framed post.swap
    obtain ⟨i, v, alloc, done⟩ := M.cons rest.swap
    exact ⟨_, v, by simp [consM, StateT.run_bind, order, gain, run, alloc],
      by simp [Ref.val, value], done⟩
  | false =>
    obtain ⟨r, t, run, value, rest⟩ := tail
    obtain ⟨u, gain, post⟩ := M.gain rest (ha.weaken r)
    obtain ⟨i, v, alloc, done⟩ := M.cons post
    exact ⟨_, v, by simp [consM, StateT.run_bind, order, gain, run, alloc],
      by simp [Ref.val, value], done⟩

theorem read_cell (M : Laws R) (own : Own R s rs)
    (ha : Live rs (.cell i a b)) :
    (u3x_cell R (.cell i a b)).run s = some ((a,b), s) := by
  simp [u3x_cell, StateT.run_bind, M.read own ha]

private theorem flop_iter (M : Laws R) {xs acc : List Noun} {fuel : Nat}
    (bound : xs.length < fuel) (own : Own R s (b :: rs)) (ha : Live rs a)
    (input : a.val = list xs) (init : b.val = list acc) :
    Returns R s (flopLoop R fuel a b) (list (xs.reverse ++ acc)) rs := by
  induction xs generalizing a b s acc fuel with
  | nil =>
    cases fuel with
    | zero => omega
    | succ fuel =>
      exact ⟨b, s, by simp [flopLoop, input, list], init, own⟩
  | cons x xs ih =>
    cases fuel with
    | zero => omega
    | succ fuel =>
      cases a with
      | atom => cases input
      | cell i head tail =>
        obtain ⟨rfl, ht⟩ := Noun.cell.inj input
        have step := prepend M (y := pure b) own ha.head
          ⟨b, s, rfl, rfl, own⟩ (fun {t} post => ⟨b, t, rfl, rfl, post⟩)
        obtain ⟨r, t, run, value, post⟩ := step
        rw [List.reverse_cons, List.append_assoc, List.singleton_append]
        obtain ⟨v, u, loop, result, done⟩ :=
          ih (fuel := fuel) (acc := head.val :: acc) (by simp at bound; omega)
            post ha.tail ht (by rw [value, init]; rfl)
        refine ⟨v, u, ?_, result, done⟩
        have nz : (0 : Noun) ≠ (Ref.cell i head tail).val := by intro h; cases h
        simp [flopLoop, nz, StateT.run_bind, read_cell M own (ha.weaken b), run, loop]

theorem flop (M : Laws R) {xs : List Noun} {fuel : Nat} (bound : xs.length < fuel)
    (own : Own R s rs) (ha : Live rs a) (input : a.val = list xs) :
    Returns R s (u3qb_flop R fuel a) (list xs.reverse) rs := by
  simpa only [u3qb_flop, List.append_nil] using flop_iter M (acc := []) bound own.nul ha input rfl

theorem flop_owned (M : Laws R) {xs : List Noun} {fuel : Nat} (bound : xs.length < fuel)
    (own : Own R s (a :: rs)) (input : a.val = list xs) :
    Returns R s (u3kb_flop R fuel a) (list xs.reverse) rs :=
  consume M (flop M bound own (.root (.head _)) input)

def height : Tree → Nat
  | .empty => 0
  | .node _ l r => 1 + max (height l) (height r)

private theorem read_trel (M : Laws R) {l r : Ref} (own : Own R s rs)
    (ha : Live rs (.cell i a (.cell j l r))) :
    (u3x_trel R (.cell i a (.cell j l r))).run s = some ((a, l, r), s) := by
  simp [u3x_trel, StateT.run_bind, read_cell M own ha, read_cell M own ha.tail]

private theorem tap_iter (M : Laws R) {tree : Tree} {acc : List Noun} {fuel : Nat}
    (bound : height tree < fuel) (own : Own R s (b :: rs)) (ha : Live rs a)
    (input : a.val = tree.noun) (init : b.val = list acc) :
    Returns R s (_tap_in R fuel a b) (list (tree.tap ++ acc)) rs := by
  induction tree generalizing a b s rs acc fuel with
  | empty =>
    cases fuel with
    | zero => omega
    | succ fuel =>
      exact ⟨b, s, by simp [_tap_in, input, Tree.noun], init, own⟩
  | node x l r il ir =>
    cases fuel with
    | zero => omega
    | succ fuel =>
      rw [height] at bound
      cases a with
      | atom => cases input
      | cell i n lr =>
        cases lr with
        | atom => cases (Noun.cell.inj input).2
        | cell j left right =>
          obtain ⟨rfl, children⟩ := Noun.cell.inj input
          obtain ⟨hl, hr⟩ := Noun.cell.inj children
          have lb : height l < fuel := by omega
          have step := prepend M own ha.head
            (il lb own ha.tail.head hl init)
            (fun h => il lb h (ha.tail.head.weaken n) hl init)
          obtain ⟨c, t, run, value, post⟩ := step
          rw [Tree.tap, List.append_assoc, List.cons_append]
          obtain ⟨v, u, rest, result, done⟩ :=
            ir (fuel := fuel) (acc := n.val :: (l.tap ++ acc)) (by omega)
              post ha.tail.tail hr value
          refine ⟨v, u, ?_, result, done⟩
          have nz : (0 : Noun) ≠ (Ref.cell i n (.cell j left right)).val := by intro h; cases h
          simp [_tap_in, nz, StateT.run_bind, read_trel M own (ha.weaken b), run, rest]

theorem tap (M : Laws R) {tree : Tree} {fuel : Nat} (bound : height tree < fuel)
    (own : Own R s rs) (ha : Live rs a) (input : a.val = tree.noun) :
    Returns R s (u3qdi_tap R fuel a) (list tree.tap) rs := by
  simpa only [u3qdi_tap, List.append_nil] using tap_iter M (acc := []) bound own.nul ha input rfl

theorem tap_owned (M : Laws R) {tree : Tree} {fuel : Nat} (bound : height tree < fuel)
    (own : Own R s (a :: rs)) (input : a.val = tree.noun) :
    Returns R s (u3kdi_tap R fuel a) (list tree.tap) rs :=
  consume M (tap M bound own (.root (.head _)) input)

end Jets.C
