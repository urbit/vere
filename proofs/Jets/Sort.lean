import Jets.Quick

namespace Jets
open C
variable {H : Type} {R : Runtime H} {slam : Slam H} {s : H} {rs : List Ref}
  {a b : Ref} {xs : List Noun} {p : CompareGate} {abi : Raw.Layout}
  (M : Laws R)
include M

namespace C

private theorem measure_run {fuel : Nat} (own : Own R s rs) (ha : Live rs a)
    (input : a.val = list xs) (n : Nat) (fit : n + xs.length < R.wordMod)
    (enough : xs.length < fuel) :
    (measureSort R fuel a n).run s = some (n + xs.length, s) := by
  induction xs generalizing a n fuel with
  | nil =>
    cases fuel with
    | zero => omega
    | succ => simp [measureSort, input, list]
  | cons x xs ih =>
    cases fuel with
    | zero => omega
    | succ fuel =>
      obtain ⟨_, _, _, rfl, _, tail⟩ := Entry.asCell input
      rw [List.length_cons] at fit enough
      have nz : (0 : Noun) ≠ list (x :: xs) := by intro e; cases e
      rw [measureSort, input, ite_eq_right nz]
      simp [u3t, StateT.run_bind, read_cell M own ha,
        Nat.mod_eq_of_lt (show n+1 < R.wordMod by omega),
        ih (fuel := fuel) ha.tail tail (n+1) (by omega) (by omega)]
      omega

private theorem load_run (own : Own R s rs) (ha : Live rs a) (input : a.val = list xs) :
    ∃ buf t, (loadSort R xs.length a).run s = some (buf,t) ∧
      buf.map Ref.val = xs ∧ Own R t (buf ++ rs) := by
  induction xs generalizing a s rs with
  | nil => exact ⟨[], s, rfl, rfl, own⟩
  | cons x xs ih =>
    obtain ⟨_, head, _, rfl, rfl, tail⟩ := Entry.asCell input
    obtain ⟨u, gain, held⟩ := M.gain own ha.head
    obtain ⟨buf, t, run, vals, post⟩ := ih held (ha.tail.weaken head) tail
    refine ⟨head :: buf, t, ?_, by simp [vals],
      post.1, post.2.trans ((List.perm_middle (l₁ := buf)).filter _)⟩
    rw [List.length_cons, loadSort]
    simp [StateT.run_bind, read_cell M own ha, gain, run]

private theorem unload_run (buf : List Ref) (own : Own R s (buf ++ rs)) :
    Returns R s (unloadSort R buf) (list (buf.map Ref.val)) rs := by
  induction buf generalizing rs with
  | nil => exact ⟨nul, s, rfl, rfl, own.nul⟩
  | cons x xs ih =>
    have ready : Own R s (xs ++ x :: rs) :=
      ⟨own.1, own.2.trans ((List.perm_middle (l₁ := xs)).symm.filter _)⟩
    obtain ⟨tail, t, run, value, post⟩ := ih ready
    obtain ⟨_, u, alloc, done⟩ := M.cons post.swap
    exact ⟨_, u, by simp [unloadSort, StateT.run_bind, run, alloc],
      by simp [Ref.val, list, value], done⟩

private theorem work_run (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
    (input : a.val = list xs) (spec : SortCalls R slam b xs p) :
    Returns R s (sortWork R slam (xs.length+1) a b xs.length)
      (list (pivotSort p (xs.length+1) xs)) rs := by
  obtain ⟨buf, t, load, value, held⟩ := load_run M own ha input
  have len : buf.length = xs.length := by rw [← value, List.length_map]
  obtain ⟨out, u, run, perm, result, post⟩ :=
    quick_run M (cap := xs.length) (off := 0) (p := p) (xs.length+1)
      (by omega) (by omega) held (hb.frame buf)
      (fun x h => .root (List.mem_append_left _ h)) (by rw [value]; exact spec)
  have ready : Own R u (out ++ rs) :=
    ⟨post.1, post.2.trans ((perm.symm.append_right rs).filter _)⟩
  obtain ⟨r, v, done, val, roots⟩ := unload_run M out ready
  exact ⟨r, v, by simp [sortWork, StateT.run_bind, load, run, done],
    by rw [val, result, value], roots⟩

private theorem body_run (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
    (input : a.val = list xs) (spec : SortCalls R slam b xs p)
    (big : 2 ≤ xs.length) (word : xs.length < R.wordMod) (size : Raw.Fits abi xs.length) :
    Returns R s (sortBody R slam abi (xs.length+1) a b)
      (list (pivotSort p (xs.length+1) xs)) rs := by
  obtain ⟨r, t, run, value, post⟩ := work_run M own ha hb input spec
  refine ⟨r, t, ?_, value, post⟩
  cases xs with
  | nil => simp at big
  | cons x xs =>
    obtain ⟨_, _, _, rfl, _, tail⟩ := Entry.asCell input
    rw [List.length_cons] at word big size run
    have len := measure_run M (fuel := xs.length+1+1) own ha.tail tail 1 (by omega) (by omega)
    rw [Nat.add_comm 1 xs.length] at len
    have nz : (0 : Noun) ≠ list (x :: xs) := by intro e; cases e
    simp [sortBody, input, nz, u3t, StateT.run_bind, read_cell M own ha,
      len, show xs.length ≠ 0 by omega, Raw.scope_ok size, run]

theorem sort_run (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
    (input : a.val = list xs) (spec : SortCalls R slam b xs p)
    (word : xs.length < R.wordMod) (size : Raw.Fits abi xs.length) :
    Returns R s (u3qb_sort R slam abi (xs.length+1) a b)
      (list (pivotSort p (xs.length+1) xs)) rs := by
  cases xs with
  | nil =>
    obtain ⟨t, gain, post⟩ := M.gain own ha
    exact ⟨a, t, by simp [u3qb_sort, input, list, gain], input, post⟩
  | cons x xs =>
    obtain ⟨_, _, _, rfl, _, tail⟩ := Entry.asCell input
    have nz : (0 : Noun) ≠ list (x :: xs) := by intro e; cases e
    rw [u3qb_sort, input, ite_eq_right nz]
    cases xs with
    | nil =>
      obtain ⟨t, gain, post⟩ := M.gain own ha
      exact ⟨_, t, by simp [u3t, StateT.run_bind, read_cell M own ha, tail, list, gain],
        input, post⟩
    | cons y ys =>
      obtain ⟨t, gain, held⟩ := M.gain own hb
      obtain ⟨r, u, run, value, post⟩ := body_run M held (ha.weaken b) (.root (.head _))
        input spec (by simp) word size
      obtain ⟨v, lose, done⟩ := M.lose post.swap
      refine ⟨r, v, ?_, value, done⟩
      simp only [List.length_cons] at run
      simp [u3t, StateT.run_bind, read_cell M own ha, tail, list, gain, run, lose]

end C

theorem sort {ctx : Noun} (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
    (input : a.val = list xs) (spec : SortCalls R slam b xs p)
    (word : xs.length < R.wordMod) (size : Raw.Fits abi xs.length) (h : Nock.HasSort ctx) :
    Equivalent R s (u3qb_sort R slam abi (xs.length+1) a b) rs
      (Battery.sort ◃ (list xs ◃ b.val) ◃ ctx) Battery.sort :=
  agree (sort_run M own ha hb input spec word size) (Nock.sort spec h)

theorem Entry.sort {cor : Ref} {ctx : Noun} (own : Own R s rs) (live : Live rs cor)
    (args : Arguments cor a b) (input : a.val = list xs)
    (core : cor.val = Battery.sort ◃ (list xs ◃ b.val) ◃ ctx)
    (spec : SortCalls R slam b xs p) (word : xs.length < R.wordMod)
    (size : Raw.Fits abi xs.length) (h : Nock.HasSort ctx) :
    Equivalent R s (u3wb_sort R slam abi (xs.length+1) cor) rs cor.val Battery.sort := by
  rw [core]
  obtain ⟨_, _, _, _, _, rfl⟩ := args
  refine replace (Jets.sort M own live.tail.head.head live.tail.head.tail input spec word size h) ?_
  simp [u3wb_sort, u3h, u3t, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

end Jets
