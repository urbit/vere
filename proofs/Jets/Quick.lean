import Jets.SortNock
import Jets.SortLoop
import Jets.Constructors

namespace Jets.C

variable {H : Type} {R : Runtime H} {slam : Slam H} {s : H} {rs : List Ref}
  {b pivot : Ref} {cap off : Nat} {p : CompareGate} {buf : List Ref} (M : Laws R)
include M

private theorem distribute_run (own : Own R s rs) (hb : Live rs b)
    (hp : Live rs pivot) (live : ∀ x ∈ buf, Live rs x)
    (spec : ∀ x ∈ buf, Call R slam b (x.val ◃ pivot.val) (truth (p x.val pivot.val)))
    (l r : List Ref) (fit : l.length + r.length + buf.length ≤ cap) :
    ∃ t, (distribute R slam cap b pivot buf l r).run s =
      some ((l ++ buf.filter (fun x => p x.val pivot.val),
             r ++ buf.filter (fun x => !(p x.val pivot.val))),t) ∧ Own R t rs := by
  induction buf generalizing l r s with
  | nil => exact ⟨s, by simp [distribute], own⟩
  | cons x xs ih =>
    obtain ⟨sam, u, make, value, ready⟩ := pair M own (live x (.head _)) hp
    have call := spec x (.head _)
    rw [← value] at call
    obtain ⟨v, w, run, test, post, _⟩ := predicate_run call hb ready
    have next := ih post (fun z h => live z (.tail _ h)) (fun z h => spec z (.tail _ h))
    rw [List.length_cons] at fit
    rw [distribute]
    cases e : p x.val pivot.val with
    | true =>
      obtain ⟨t, loop, done⟩ := next (l ++ [x]) r (by simp; omega)
      refine ⟨t, ?_, done⟩
      simpa [StateT.run_bind, make, run, test, e, show l.length < cap by omega,
        List.filter_cons] using loop
    | false =>
      obtain ⟨t, loop, done⟩ := next l (r ++ [x]) (by simp; omega)
      refine ⟨t, ?_, done⟩
      simpa [StateT.run_bind, make, run, test, e, show r.length < cap by omega,
        List.filter_cons] using loop

/-- The entire root inventory survives every comparison. Permutation
    tracks handles, including multiplicity, independently of noun values. -/
theorem quick_run (fuel : Nat) (enough : buf.length < fuel) (fit : off + buf.length ≤ cap)
    (own : Own R s rs) (hb : Live rs b) (live : ∀ x ∈ buf, Live rs x)
    (spec : SortCalls R slam b (buf.map Ref.val) p) :
    ∃ out t, (quick R slam cap b fuel off buf).run s = some (out,t) ∧
      out.Perm buf ∧ out.map Ref.val = pivotSort p fuel (buf.map Ref.val) ∧ Own R t rs := by
  induction fuel generalizing buf s off with
  | zero => omega
  | succ fuel ih =>
    cases buf with
    | nil => rw [quick, ite_eq_right (Nat.not_lt.mpr fit)]; exact ⟨[], s, rfl, .refl _, rfl, own⟩
    | cons pivot rest =>
      cases rest with
      | nil =>
        rw [quick, ite_eq_right (Nat.not_lt.mpr fit)]
        refine ⟨[pivot], s, rfl, .refl _, ?_, own⟩
        cases fuel <;> rfl
      | cons x xs =>
        rw [quick, ite_eq_right (Nat.not_lt.mpr fit)]
        let tail := x :: xs
        let q := fun y : Ref => p y.val pivot.val
        let l := tail.filter q
        let r := tail.filter (fun y => !(q y))
        have parts : (l ++ r).Perm tail := List.filter_append_perm q tail
        have size := parts.length_eq
        rw [List.length_append] at size
        change (pivot :: tail).length < fuel+1 at enough
        change off + (pivot :: tail).length ≤ cap at fit
        rw [List.length_cons] at enough fit
        have paths : ∀ y ∈ tail, Live rs y := fun y m => live y (.tail _ m)
        have steps : ∀ y ∈ tail, Call R slam b (y.val ◃ pivot.val) (truth (p y.val pivot.val)) :=
          fun y m => spec (by simp) _ (List.mem_map_of_mem (.tail _ m)) _ (.head _)
        obtain ⟨u, splitRun, post⟩ :=
          distribute_run M (cap := cap) own hb (live pivot (.head _)) paths steps [] []
            (by simp; omega)
        change (distribute R slam cap b pivot tail [] []).run s = some ((l,r),u) at splitRun
        have copy := Raw.copy_ok (l := l) (r := r) (buf := pivot :: tail)
          pivot (off := off) (cap := cap) (by rw [List.length_cons]; omega)
          (by rw [List.length_cons]; omega)
        have sub (ys : List Ref) (inc : ys ⊆ tail) :
            (∀ y ∈ ys, Live rs y) ∧ SortCalls R slam b (ys.map Ref.val) p := by
          refine ⟨fun y m => paths y (inc m), ?_⟩
          have incl : ys.map Ref.val ⊆ (pivot :: tail).map Ref.val := by
            intro v hv
            obtain ⟨z, hz, rfl⟩ := List.mem_map.mp hv
            exact List.mem_map_of_mem (.tail _ (inc hz))
          exact fun _ y m z n => spec (by simp) y (incl m) z (incl n)
        obtain ⟨ll, sl⟩ := sub l (fun _ m => (List.mem_filter.mp m).1)
        obtain ⟨lr, sr⟩ := sub r (fun _ m => (List.mem_filter.mp m).1)
        obtain ⟨left, v, first, pl, vl, hl⟩ :=
          ih (buf := l) (off := off) (by omega) (by omega) post ll sl
        obtain ⟨right, w, last, pr, vr, hr⟩ :=
          ih (buf := r) (off := off+l.length+1) (by omega) (by omega) hl lr sr
        refine ⟨left ++ pivot :: right, w, ?_, ?_, ?_, hr⟩
        · have mid : (l ++ pivot :: r)[l.length]? = some pivot := by simp
          have endSlice : (l ++ pivot :: r).drop (l.length+1) = r := by
            rw [← List.drop_drop, List.drop_left]; rfl
          simp only [StateT.run_bind, splitRun, Option.bind_eq_bind, Option.bind_some, copy,
            mid, List.take_left, first, endSlice, List.take_length, last, tail]
          rfl
        · exact (pl.append (pr.cons pivot)).trans (List.perm_middle.trans (parts.cons pivot))
        · rw [List.map_append, List.map_cons, vl, vr, List.map_cons, pivotSort,
            List.filter_map, List.filter_map]
          rfl

end Jets.C
