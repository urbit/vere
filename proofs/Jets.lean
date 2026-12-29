import Jets.Weld
import Jets.Lists

/-! The public equivalence theorems. See README.md for the C and Nock boundaries. -/

namespace Jets

variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref}

/-- The lifted C computation terminates, returns the unique unjetted result,
    and leaves exactly that result's ownership plus the indicated frame. -/
def Equivalent (R : Runtime H) (s : H) (op : Op H Ref) (frame : List Ref)
    (subject formula : Noun) : Prop :=
  ∃ result, Returns R s op result frame ∧ Nock.Eval subject formula result ∧
    ∀ other, Nock.Eval subject formula other → other = result

private theorem agree {op : Op H Ref} {subject formula result : Noun}
    (run : Returns R s op result rs) (eval : Nock.Eval subject formula result) :
    Equivalent R s op rs subject formula :=
  ⟨result, run, eval, fun _ h => h.unique eval⟩

variable {ctx : Noun} {i j m n : Nat} {a b : Ref}

theorem lth (M : Laws R) (own : Own R s rs)
    (ha : Live rs (.atom m i)) (hb : Live rs (.atom n j)) (context : Nock.HasDec ctx) :
    Equivalent R s (C.u3qa_lth R (.atom m i) (.atom n j)) rs
      (Battery.lth ◃ (.atom m ◃ .atom n) ◃ ctx) Battery.lth :=
  agree (C.lth M own ha hb) (Nock.lth m n context)

theorem min (M : Laws R) (own : Own R s rs)
    (ha : Live rs (.atom m i)) (hb : Live rs (.atom n j)) (context : Nock.HasLth ctx) :
    Equivalent R s (C.u3qa_min R (.atom m i) (.atom n j)) rs
      (Battery.min ◃ (.atom m ◃ .atom n) ◃ ctx) Battery.min :=
  agree (C.min M own ha hb) (Nock.min m n context)

theorem min_owned (M : Laws R) (own : Own R s (.atom m i :: .atom n j :: rs))
    (context : Nock.HasLth ctx) :
    Equivalent R s (C.u3ka_min R (.atom m i) (.atom n j)) rs
      (Battery.min ◃ (.atom m ◃ .atom n) ◃ ctx) Battery.min :=
  agree (C.min_owned M own) (Nock.min m n context)

theorem flop (M : Laws R) {xs : List Noun} (own : Own R s rs) (ha : Live rs a)
    (input : a.val = list xs) (context : Nock.slot 1564411 ctx = some Battery.mkHomo) :
    Equivalent R s (C.u3qb_flop R (xs.length + 1) a) rs
      (Battery.flop ◃ a.val ◃ ctx) Battery.flop :=
  agree (C.flop M (Nat.lt_succ_self _) own ha input) (by rw [input]; exact Nock.flop xs ctx context)

theorem flop_owned (M : Laws R) {xs : List Noun} (own : Own R s (a :: rs))
    (input : a.val = list xs) (context : Nock.slot 1564411 ctx = some Battery.mkHomo) :
    Equivalent R s (C.u3kb_flop R (xs.length + 1) a) rs
      (Battery.flop ◃ a.val ◃ ctx) Battery.flop :=
  agree (C.flop_owned M (Nat.lt_succ_self _) own input) (by rw [input]; exact Nock.flop xs ctx context)

theorem weld (M : DeferredLaws R) {xs : List Noun} (own : Own R s rs)
    (ha : Live rs a) (hb : Live rs b) (input : a.val = list xs) (ctx : Noun) :
    Equivalent R s (C.u3qb_weld R (xs.length + 1) a b) rs
      (Battery.weld ◃ (a.val ◃ b.val) ◃ ctx) Battery.weld :=
  agree ((C.weld M (Nat.lt_succ_self _) own ha hb input).returns input)
    (by rw [input]; exact Nock.weld xs b.val ctx)

theorem weld_owned (M : DeferredLaws R) {xs : List Noun} (own : Own R s (a :: b :: rs))
    (input : a.val = list xs) (ctx : Noun) :
    Equivalent R s (C.u3kb_weld R (xs.length + 1) a b) rs
      (Battery.weld ◃ (a.val ◃ b.val) ◃ ctx) Battery.weld :=
  agree ((C.weld_owned M (Nat.lt_succ_self _) own input).returns input)
    (by rw [input]; exact Nock.weld xs b.val ctx)

theorem dor (M : Laws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
    (extra : Noun) (context : Nock.HasLth ctx) :
    Equivalent R s (C.u3qc_dor R a b) rs
      (Battery.dor ◃ (a.val ◃ b.val) ◃ extra ◃ ctx) Battery.dor :=
  agree (C.dor M own ha hb) (Nock.dor a.val b.val extra context)

theorem tap (M : Laws R) {tree : Tree} (own : Own R s rs) (ha : Live rs a)
    (input : a.val = tree.noun) (bat ctx : Noun) :
    Equivalent R s (C.u3qdi_tap R (C.height tree + 1) a) rs (bat ◃ a.val ◃ ctx) Battery.tap :=
  agree (C.tap M (Nat.lt_succ_self _) own ha input) (by rw [input]; exact Nock.tap tree bat ctx)

theorem tap_owned (M : Laws R) {tree : Tree} (own : Own R s (a :: rs))
    (input : a.val = tree.noun) (bat ctx : Noun) :
    Equivalent R s (C.u3kdi_tap R (C.height tree + 1) a) rs (bat ◃ a.val ◃ ctx) Battery.tap :=
  agree (C.tap_owned M (Nat.lt_succ_self _) own input) (by rw [input]; exact Nock.tap tree bat ctx)

end Jets

namespace Jets.Entry
open C

variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {cor : Ref}

private theorem cell {x : Ref} {a b : Noun} (h : x.val = a ◃ b) :
    ∃ i y z, x = .cell i y z ∧ y.val = a ∧ z.val = b := by
  cases x with
  | atom => cases h
  | cell => exact ⟨_, _, _, rfl, Noun.cell.inj h⟩

private theorem atom {x : Ref} {m : Nat} (h : x.val = .atom m) :
    ∃ i, x = .atom m i := by
  cases x with
  | atom => cases h; exact ⟨_, rfl⟩
  | cell => cases h

/-- Replace the operation by another with the same execution on this state. -/
private theorem replace {op op' : Op H Ref} {subj f : Noun}
    (e : Equivalent R s op rs subj f) (run : op'.run s = op.run s) :
    Equivalent R s op' rs subj f := by
  unfold Equivalent Returns at *
  rw [run]
  exact e

variable (M : Laws R) (own : Own R s rs) (live : Live rs cor)
  {m n : Nat} {ctx : Noun}
include M own live

theorem lth (input : cor.val = Battery.lth ◃ (.atom m ◃ .atom n) ◃ ctx)
    (context : Nock.HasDec ctx) :
    Equivalent R s (u3wa_lth R cor) rs cor.val Battery.lth := by
  rw [input]
  obtain ⟨_, _, _, rfl, _, payload⟩ := cell input
  obtain ⟨_, _, _, rfl, pair, _⟩ := cell payload
  obtain ⟨_, _, _, rfl, a, b⟩ := cell pair
  obtain ⟨_, rfl⟩ := atom a
  obtain ⟨_, rfl⟩ := atom b
  refine replace (Jets.lth M own live.tail.head.head live.tail.head.tail context) ?_
  simp [u3wa_lth, u3h, u3t, isAtom, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

theorem min (input : cor.val = Battery.min ◃ (.atom m ◃ .atom n) ◃ ctx)
    (context : Nock.HasLth ctx) :
    Equivalent R s (u3wa_min R cor) rs cor.val Battery.min := by
  rw [input]
  obtain ⟨_, _, _, rfl, _, payload⟩ := cell input
  obtain ⟨_, _, _, rfl, pair, _⟩ := cell payload
  obtain ⟨_, _, _, rfl, a, b⟩ := cell pair
  obtain ⟨_, rfl⟩ := atom a
  obtain ⟨_, rfl⟩ := atom b
  refine replace (Jets.min M own live.tail.head.head live.tail.head.tail context) ?_
  simp [u3wa_min, u3h, u3t, isAtom, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

theorem flop {xs : List Noun} (input : cor.val = Battery.flop ◃ list xs ◃ ctx)
    (context : Nock.slot 1564411 ctx = some Battery.mkHomo) :
    Equivalent R s (u3wb_flop R (xs.length + 1) cor) rs cor.val Battery.flop := by
  rw [input]
  obtain ⟨_, _, _, rfl, _, payload⟩ := cell input
  obtain ⟨_, _, _, rfl, xs', _⟩ := cell payload
  rw [← xs']
  refine replace (Jets.flop M own live.tail.head xs' context) ?_
  simp [u3wb_flop, sample, u3h, u3t, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail]

omit M in
theorem weld (D : DeferredLaws R) {xs : List Noun} {b : Noun}
    (input : cor.val = Battery.weld ◃ (list xs ◃ b) ◃ ctx) :
    Equivalent R s (u3wb_weld R (xs.length + 1) cor) rs cor.val Battery.weld := by
  rw [input]
  obtain ⟨_, _, _, rfl, _, payload⟩ := cell input
  obtain ⟨_, _, _, rfl, pair, _⟩ := cell payload
  obtain ⟨_, _, _, rfl, x, rfl⟩ := cell pair
  exact agree ((C.weld_entry D (Nat.lt_succ_self _) own live x).returns x) (Nock.weld xs _ ctx)

theorem dor {a b extra : Noun}
    (input : cor.val = Battery.dor ◃ (a ◃ b) ◃ extra ◃ ctx) (context : Nock.HasLth ctx) :
    Equivalent R s (u3wc_dor R cor) rs cor.val Battery.dor := by
  rw [input]
  obtain ⟨_, _, _, rfl, _, payload⟩ := cell input
  obtain ⟨_, _, _, rfl, pair, _⟩ := cell payload
  obtain ⟨_, _, _, rfl, x, y⟩ := cell pair
  rw [← x, ← y]
  refine replace (Jets.dor M own live.tail.head.head live.tail.head.tail extra context) ?_
  simp [u3wc_dor, u3h, u3t, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

/-- +tap jets the inner gate constructed by the +in arm at axis 122.
    Its initial accumulator is empty and the tree is at axis 30. -/
theorem tap {tree : Tree} {bat : Noun}
    (input : cor.val = Nock.tapLoop ◃ 0 ◃ bat ◃ tree.noun ◃ ctx) :
    Equivalent R s (u3wdi_tap R (height tree + 1) cor) rs cor.val Nock.tapLoop := by
  rw [input]
  obtain ⟨_, _, _, rfl, _, payload⟩ := cell input
  obtain ⟨_, _, _, rfl, _, outer⟩ := cell payload
  obtain ⟨_, _, _, rfl, _, inner⟩ := cell outer
  obtain ⟨_, _, _, rfl, value, _⟩ := cell inner
  refine replace (agree (C.tap M (Nat.lt_succ_self _) own live.tail.tail.tail.head value) ?_) ?_
  · simpa only [List.append_nil, list] using Nock.tap_iter tree [] bat ctx
  · simp [u3wdi_tap, contextSample, sample, u3h, u3t, StateT.run_bind, read_cell M own live,
      read_cell M own live.tail, read_cell M own live.tail.tail, read_cell M own live.tail.tail.tail]

end Jets.Entry
