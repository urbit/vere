import Jets.Sequence
import Jets.Weld

namespace Jets

/-- The two new users of defcons finish by writing either null or a
    shared list. In both cases, restore even unrelated pending cells. -/
def Finished {H : Type} (R : Runtime H) (s : H) (op : Op H Ref) (out : Noun)
    (rs : List Ref) (base : List Nat) : Prop :=
  ∃ r t, op.run s = some (r,t) ∧ r.val = out ∧ Own R t (r :: rs) ∧ R.pending t = base

variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {a b : Ref}
  {xs : List Noun} {base : List Nat} {n : Nat} {ctx : Noun}

theorem Finished.returns {op : Op H Ref} {out : Noun} (h : Finished R s op out rs base) :
    Returns R s op out rs := by
  obtain ⟨r, t, run, value, post, _⟩ := h
  exact ⟨r, t, run, value, post⟩

namespace C

private def fill : Frames → Noun → Noun
  | [], tail => tail
  | (_,x) :: fs, tail => fill fs (x.val ◃ tail)

private theorem plug_val (fs : Frames) (b : Ref) : (plug fs b).val = fill fs b.val := by
  induction fs generalizing b with
  | nil => rfl
  | cons f fs ih => exact ih (.cell f.1 f.2 b)

private structure Building (R : Runtime H) (s : H) (rs : List Ref) (base : List Nat)
    (fs : Frames) : Prop where
  own : Own R s (fs.map Prod.snd ++ rs)
  pending : R.pending s = fs.map Prod.fst ++ base

variable (D : DeferredLaws R) {fs : Frames}
include D

private theorem extend (held : Building R s rs base fs) (live : Live rs a) :
    ∃ i t u, R.reserve.run s = some (i,t) ∧ (R.u3k a).run t = some (a,u) ∧
      Building R u rs base ((i,a) :: fs) := by
  obtain ⟨i, t, alloc, own, pushed, _, _⟩ := D.reserve held.own
  obtain ⟨u, gain, post⟩ := D.gain own (live.frame _)
  exact ⟨i, t, u, alloc, gain, post, by rw [D.gain_pending gain, pushed, held.pending]; rfl⟩

private theorem finish_null (held : Building R s rs base fs) :
    Finished R s (scagFinish R (.gap fs) (cursor fs)) (fill fs 0) rs base := by
  obtain ⟨t, run, post, done⟩ := seal_all D held.own.nul held.pending
  refine ⟨_, t, ?_, plug_val fs nul, post, done⟩
  simp [scagFinish, store, publish, run]

private theorem scag_iter (n : Nat) (held : Building R s rs base fs) (live : Live rs a)
    (input : a.val = list xs) :
    Finished R s (scagLoop R n a (.gap fs) (cursor fs)) (fill fs (list (xs.take n))) rs base := by
  induction n generalizing s a xs fs with
  | zero =>
    rw [List.take_zero]
    exact finish_null D held
  | succ n ih =>
    cases xs with
    | nil =>
      rw [List.take_nil, scagLoop, input, list, ite_eq_right (by simp)]
      exact finish_null D held
    | cons x xs =>
      obtain ⟨_, head, tail, rfl, rfl, ht⟩ := Entry.asCell input
      obtain ⟨i, t, u, alloc, gain, next⟩ := extend D held live.head
      obtain ⟨r, v, loop, result, post⟩ := ih next live.tail ht
      rw [List.take_succ_cons, list]
      refine ⟨r, v, ?_, result, post⟩
      have nz : (0 : Noun) ≠ list (head.val :: xs) := by intro e; cases e
      simpa [scagLoop, input, nz, StateT.run_bind, read_cell D.toLaws held.own (live.frame _),
        defcons, alloc, gain, store, cursor] using loop

theorem scag (own : Own R s rs) (live : Live rs a) (input : a.val = list xs) (n : Nat) :
    Finished R s (u3qb_scag R (.atom n 0) a) (list (xs.take n)) rs (R.pending s) := by
  cases xs with
  | nil => exact ⟨nul, s, by simp [u3qb_scag, input, list], by rw [List.take_nil]; rfl, own.nul, rfl⟩
  | cons =>
    have nz : (0 : Noun) ≠ a.val := by rw [input]; intro e; cases e
    rw [u3qb_scag, ite_eq_right nz]
    exact scag_iter D (base := R.pending s) (fs := []) n ⟨own, rfl⟩ live input

/-- One complete row may leave a longer draft, including an empty row.
    Its semantics is specified for every future suffix. -/
private theorem zing_copy {fuel : Nat} (bound : xs.length < fuel)
    (held : Building R s rs base fs) (live : Live rs a) (input : a.val = list xs) :
    ∃ gs t, (zingCopy R fuel a (.gap fs) (cursor fs)).run s = some ((.gap gs, cursor gs),t) ∧
      Building R t rs base gs ∧ ∀ ys, fill gs (list ys) = fill fs (list (xs ++ ys)) := by
  induction xs generalizing s a fs fuel with
  | nil =>
    cases fuel with
    | zero => omega
    | succ => exact ⟨fs, s, by simp [zingCopy, input, list], held, fun _ => rfl⟩
  | cons x xs ih =>
    cases fuel with
    | zero => omega
    | succ fuel =>
      obtain ⟨_, head, tail, rfl, rfl, ht⟩ := Entry.asCell input
      obtain ⟨i, t, u, alloc, gain, next⟩ := extend D held live.head
      obtain ⟨gs, v, loop, post, value⟩ :=
        ih (fuel := fuel) (by simpa using bound) next live.tail ht
      refine ⟨gs, v, ?_, post, fun ys => value ys⟩
      have nz : (0 : Noun) ≠ list (head.val :: xs) := by intro e; cases e
      simpa [zingCopy, input, nz, StateT.run_bind, read_cell D.toLaws held.own (live.frame _),
        defcons, alloc, gain, store, cursor] using loop

private theorem zing_check {fuel : Nat} (bound : xs.length < fuel)
    (own : Own R s rs) (live : Live rs a) (input : a.val = list xs) :
    (zingCheck R fuel a).run s = some ((),s) := by
  induction xs generalizing fuel a with
  | nil =>
    cases fuel with
    | zero => omega
    | succ => simp [zingCheck, input, list]
  | cons x xs ih =>
    cases fuel with
    | zero => omega
    | succ fuel =>
      obtain ⟨_, _, _, rfl, _, ht⟩ := Entry.asCell input
      have nz : (0 : Noun) ≠ list (x :: xs) := by intro e; cases e
      simp [zingCheck, input, nz, u3t, StateT.run_bind, read_cell D.toLaws own live,
        ih (fuel := fuel) (by simpa using bound) live.tail ht]

private theorem zing_iter {rows : List (List Noun)} {fuel width : Nat}
    (bound : rows.length < fuel) (wide : xs.length + rows.flatten.length < width)
    (held : Building R s rs base fs) (row : Live rs a) (tail : Live rs b)
    (first : a.val = list xs) (rest : b.val = list (rows.map list)) :
    Finished R s (zingLoop R width fuel a b (.gap fs) (cursor fs))
      (fill fs (list (xs ++ rows.flatten))) rs base := by
  induction rows generalizing s a b fs xs fuel with
  | nil =>
    cases fuel with
    | zero => omega
    | succ =>
      simp only [List.flatten_nil, List.append_nil]
      have check := zing_check D (fuel := width) (by omega) held.own (row.frame _) first
      obtain ⟨t, gain, post⟩ := D.gain held.own (row.frame _)
      obtain ⟨u, run, done⟩ := seal_all D post ((D.gain_pending gain).trans held.pending)
      refine ⟨_, u, ?_, by rw [plug_val, first], done⟩
      simp [zingLoop, rest, list, StateT.run_bind, check, gain, store, publish, run]
  | cons ys rows ih =>
    cases fuel with
    | zero => omega
    | succ fuel =>
      obtain ⟨_, _, _, rfl, y, more⟩ := Entry.asCell rest
      obtain ⟨gs, t, copy, next, value⟩ :=
        zing_copy D (fuel := width) (by omega) held row first
      simp only [List.flatten_cons, List.length_append] at wide
      obtain ⟨r, u, loop, result, post⟩ :=
        ih (fuel := fuel) (by simpa using bound) (by omega) next tail.head tail.tail y more
      refine ⟨r, u, ?_, result.trans (value _), post⟩
      have nz : (0 : Noun) ≠ list ((ys :: rows).map list) := by intro e; cases e
      rw [zingLoop, rest, ite_eq_left nz]
      simp [StateT.run_bind, copy, read_cell D.toLaws next.own (tail.frame _), loop]

def zingFuel (rows : List (List Noun)) := rows.length + rows.flatten.length + 1

theorem zing {rows : List (List Noun)} (own : Own R s rs) (live : Live rs a)
    (input : a.val = list (rows.map list)) :
    Finished R s (u3qb_zing R (zingFuel rows) a) (list rows.flatten) rs (R.pending s) := by
  cases rows with
  | nil =>
    refine ⟨nul, s, ?_, rfl, own.nul, rfl⟩
    simp [u3qb_zing, input, list, store, cursor, publish, sealAll]
  | cons xs rows =>
    obtain ⟨_, _, _, rfl, first, rest⟩ := Entry.asCell input
    have bound : rows.length < zingFuel (xs :: rows) := by simp [zingFuel]; omega
    have wide : xs.length + rows.flatten.length < zingFuel (xs :: rows) := by simp [zingFuel]; omega
    obtain ⟨r, t, loop, done⟩ :=
      zing_iter D (fs := []) (base := R.pending s) bound wide ⟨own, rfl⟩ live.head live.tail first rest
    refine ⟨r, t, ?_, done⟩
    rw [u3qb_zing, input]
    simpa [list, StateT.run_bind, read_cell D.toLaws own live, cursor] using loop

end C

namespace Nock

private theorem welp (xs ys : List Noun) (ctx : Noun) :
    Eval (Battery.welp ◃ (list xs ◃ list ys) ◃ ctx) Battery.welp (list (xs ++ ys)) := by
  induction xs with
  | nil =>
    exact .yes (.same .const (.axis rfl)) (.set (.axis rfl) (.axis rfl) rfl)
  | cons x xs ih =>
    exact .no (.diff .const (.axis rfl) (by intro e; cases e))
      (.set (.call (.set (.axis rfl) (.axis rfl) rfl) rfl ih) (.axis rfl) rfl)

theorem zing (rows : List (List Noun)) (h : slot 195540 ctx = some Battery.mkWelp) :
    Eval (Battery.zing ◃ list (rows.map list) ◃ ctx) Battery.zing (list rows.flatten) := by
  induction rows with
  | nil => exact .yes (.same .const (.axis rfl)) (.axis rfl)
  | cons xs rows ih =>
    exact .no (.diff .const (.axis rfl) (by intro e; cases e))
      (.push (.call (.axis rfl) h
        (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
        (.call (.set (.pair (.axis rfl)
          (.seq (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl ih)))
          (.axis rfl) rfl) rfl (welp xs rows.flatten ctx)))

end Nock

open C
variable (D : DeferredLaws R) {rows : List (List Noun)}
include D

theorem zing (own : Own R s rs) (live : Live rs a) (input : a.val = list (rows.map list))
    (h : Nock.slot 195540 ctx = some Battery.mkWelp) :
    Equivalent R s (u3qb_zing R (zingFuel rows) a) rs
      (Battery.zing ◃ list (rows.map list) ◃ ctx) Battery.zing :=
  agree (C.zing D own live input).returns (Nock.zing rows h)

theorem scag (own : Own R s rs) (live : Live rs a) (input : a.val = list xs)
    (n : Nat) (extra : Noun) (h : Nock.HasDec ctx) :
    Equivalent R s (u3qb_scag R (.atom n 0) a) rs
      (Battery.scag ◃ (.atom n ◃ list xs) ◃ extra ◃ ctx) Battery.scag :=
  agree (C.scag D own live input n).returns (Nock.scag h extra n xs)

namespace Entry
variable {cor : Ref} {extra : Noun} (own : Own R s rs) (live : Live rs cor)
include own live

theorem zing (input : cor.val = Battery.zing ◃ list (rows.map list) ◃ ctx)
    (h : Nock.slot 195540 ctx = some Battery.mkWelp) :
    Equivalent R s (u3wb_zing R (zingFuel rows) cor) rs cor.val Battery.zing := by
  rw [input]
  obtain ⟨_, _, _, _, _, rfl, value⟩ := unary input
  refine replace (Jets.zing D own live.tail.head value h) ?_
  simp [u3wb_zing, sample, u3h, u3t, StateT.run_bind, read_cell D.toLaws own live,
    read_cell D.toLaws own live.tail]

theorem scag (input : cor.val = Battery.scag ◃ (.atom n ◃ list xs) ◃ extra ◃ ctx)
    (direct : DirectCount cor n)
    (h : Nock.HasDec ctx) :
    Equivalent R s (u3wb_scag R cor) rs cor.val Battery.scag := by
  obtain ⟨_, _, _, _, _, _, rfl⟩ := direct
  rw [input]
  obtain ⟨_, payload⟩ := Noun.cell.inj input
  obtain ⟨_, value⟩ := Noun.cell.inj (Noun.cell.inj payload).1
  refine replace (Jets.scag D own live.tail.head.tail value n extra h) ?_
  simp [u3wb_scag, sample, u3h, u3t, isAtom, StateT.run_bind, read_cell D.toLaws own live,
    read_cell D.toLaws own live.tail, read_cell D.toLaws own live.tail.head]

end Entry
end Jets
