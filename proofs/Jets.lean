import Jets.HashOrderSource
import Jets.MugSource
import Jets.MukSource
import Jets.PoSource
import Jets.SqrtSource
import Jets.AorSource
import Jets.HewSource
import Jets.RigSource
import Jets.RevSource
import Jets.SwapSource
import Jets.RepSource
import Jets.RipSource
import Jets.SewSource
import Jets.PowSource
import Jets.DvrSource
import Jets.LogicSource
import Jets.PackSource
import Jets.CountSource
import Jets.ChopSource
import Jets.ScalarSource
import Jets.GmpMemory
import Jets.DivSource
import Jets.MulSource
import Jets.SingleWord
import Jets.CarrySource
import Jets.Ripple
import Jets.StateSource
import Jets.CollectSource
import Jets.GateSource
import Jets.NestedSource
import Jets.CountedSource
import Jets.SortSource
import Jets.WeldSource
import Jets.FlopSource
import Jets.CapSource
import Jets.Refinement
import Jets.Leading
import Jets.Logic
import Jets.Assembly
import Jets.Slices
import Jets.Axes
import Jets.Sort
import Jets.Find
import Jets.Spin
import Jets.Skid
import Jets.Folds
import Jets.Transform
import Jets.Scan
import Jets.Constructors
import Jets.Prefixes
import Jets.Measure
import Jets.Comparisons
import Jets.Weld
import Jets.Lists

namespace Jets

variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref}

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

variable (M : Laws R) (own : Own R s rs) (live : Live rs cor)
  {m n : Nat} {ctx : Noun}
include M own live

theorem lth (input : cor.val = Battery.lth ◃ (.atom m ◃ .atom n) ◃ ctx)
    (context : Nock.HasDec ctx) :
    Equivalent R s (u3wa_lth R cor) rs cor.val Battery.lth := by
  rw [input]
  obtain ⟨_, _, _, rfl, _, payload⟩ := asCell input
  obtain ⟨_, _, _, rfl, pair, _⟩ := asCell payload
  obtain ⟨_, _, _, rfl, a, b⟩ := asCell pair
  obtain ⟨_, rfl⟩ := atom a
  obtain ⟨_, rfl⟩ := atom b
  refine replace (Jets.lth M own live.tail.head.head live.tail.head.tail context) ?_
  simp [u3wa_lth, u3h, u3t, isAtom, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

theorem min (input : cor.val = Battery.min ◃ (.atom m ◃ .atom n) ◃ ctx)
    (context : Nock.HasLth ctx) :
    Equivalent R s (u3wa_min R cor) rs cor.val Battery.min := by
  rw [input]
  obtain ⟨_, _, _, rfl, _, payload⟩ := asCell input
  obtain ⟨_, _, _, rfl, pair, _⟩ := asCell payload
  obtain ⟨_, _, _, rfl, a, b⟩ := asCell pair
  obtain ⟨_, rfl⟩ := atom a
  obtain ⟨_, rfl⟩ := atom b
  refine replace (Jets.min M own live.tail.head.head live.tail.head.tail context) ?_
  simp [u3wa_min, u3h, u3t, isAtom, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

theorem flop {xs : List Noun} (input : cor.val = Battery.flop ◃ list xs ◃ ctx)
    (context : Nock.slot 1564411 ctx = some Battery.mkHomo) :
    Equivalent R s (u3wb_flop R (xs.length + 1) cor) rs cor.val Battery.flop := by
  rw [input]
  obtain ⟨_, _, _, rfl, _, payload⟩ := asCell input
  obtain ⟨_, _, _, rfl, xs', _⟩ := asCell payload
  rw [← xs']
  refine replace (Jets.flop M own live.tail.head xs' context) ?_
  simp [u3wb_flop, sample, u3h, u3t, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail]

omit M in
theorem weld (D : DeferredLaws R) {xs : List Noun} {b : Noun}
    (input : cor.val = Battery.weld ◃ (list xs ◃ b) ◃ ctx) :
    Equivalent R s (u3wb_weld R (xs.length + 1) cor) rs cor.val Battery.weld := by
  rw [input]
  obtain ⟨_, _, _, rfl, _, payload⟩ := asCell input
  obtain ⟨_, _, _, rfl, pair, _⟩ := asCell payload
  obtain ⟨_, _, _, rfl, x, rfl⟩ := asCell pair
  exact agree ((C.weld_entry D (Nat.lt_succ_self _) own live x).returns x) (Nock.weld xs _ ctx)

theorem dor {a b extra : Noun}
    (input : cor.val = Battery.dor ◃ (a ◃ b) ◃ extra ◃ ctx) (context : Nock.HasLth ctx) :
    Equivalent R s (u3wc_dor R cor) rs cor.val Battery.dor := by
  rw [input]
  obtain ⟨_, _, _, rfl, _, payload⟩ := asCell input
  obtain ⟨_, _, _, rfl, pair, _⟩ := asCell payload
  obtain ⟨_, _, _, rfl, x, y⟩ := asCell pair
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
  obtain ⟨_, _, _, rfl, _, payload⟩ := asCell input
  obtain ⟨_, _, _, rfl, _, outer⟩ := asCell payload
  obtain ⟨_, _, _, rfl, _, inner⟩ := asCell outer
  obtain ⟨_, _, _, rfl, value, _⟩ := asCell inner
  refine replace (agree (C.tap M (Nat.lt_succ_self _) own live.tail.tail.tail.head value) ?_) ?_
  · simpa only [List.append_nil, list] using Nock.tap_iter tree [] bat ctx
  · simp [u3wdi_tap, contextSample, sample, u3h, u3t, StateT.run_bind, read_cell M own live,
      read_cell M own live.tail, read_cell M own live.tail.tail, read_cell M own live.tail.tail.tail]

end Jets.Entry

namespace Jets.Fragment

def Arm.battery : Arm → Noun
  | .lth => Battery.lth
  | .lte => Battery.lte
  | .gte => Battery.gte
  | .gth => Battery.gth
  | .min => Battery.min
  | .max => Battery.max

def Arm.context : Arm → Noun → Prop
  | .lth => Nock.HasDec
  | .lte | .gte | .min => Nock.HasLth
  | .gth => Nock.HasLte
  | .max => Nock.HasGth

variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref}
  {cor : Ref} {ctx : Noun} {m n i j : Nat} (M : Laws R) (arm : Arm)
include M

/-- The same syntax tree must account for every byte of the translation
    unit and compute the unique Nock result with the original frame. -/
theorem entry_correct (own : Own R s rs) (live : Live rs cor)
    (input : cor.val = arm.battery ◃ (.atom m ◃ .atom n) ◃ ctx) (h : arm.context ctx) :
    render arm arm.unit = arm.source ∧
    Equivalent R s (entry R arm.unit cor) rs cor.val arm.battery := by
  refine ⟨exact_source arm, ?_⟩
  rw [entry_eq]
  cases arm with
  | lth => exact Entry.lth M own live input h
  | lte => exact Entry.lte M own live input h
  | gte => exact Entry.gte M own live input h
  | gth => exact Entry.gth M own live input h
  | min => exact Entry.min M own live input h
  | max => exact Entry.max M own live input h

theorem worker_correct (own : Own R s rs) (ha : Live rs (.atom m i)) (hb : Live rs (.atom n j))
    (h : arm.context ctx) :
    render arm arm.unit = arm.source ∧
    Equivalent R s (borrow R arm.unit (.atom m i) (.atom n j)) rs
      (arm.battery ◃ (.atom m ◃ .atom n) ◃ ctx) arm.battery := by
  refine ⟨exact_source arm, ?_⟩
  rw [worker_eq]
  cases arm with
  | lth => exact Jets.lth M own ha hb h
  | lte => exact Jets.lte M own ha hb h
  | gte => exact Jets.gte M own ha hb h
  | gth => exact Jets.gth M own ha hb h
  | min => exact Jets.min M own ha hb h
  | max => exact Jets.max M own ha hb h

theorem consuming_correct (existsK : arm.unit.consuming.isSome)
    (own : Own R s (.atom m i :: .atom n j :: rs)) (h : arm.context ctx) :
    render arm arm.unit = arm.source ∧
    Equivalent R s (consume R arm.unit (.atom m i) (.atom n j)) rs
      (arm.battery ◃ (.atom m ◃ .atom n) ◃ ctx) arm.battery := by
  refine ⟨exact_source arm, ?_⟩
  have eq := consuming_eq R arm
  cases arm with
  | lth | gte => cases existsK
  | lte =>
    rw [show consume R Arm.lte.unit = C.u3ka_lte R from Option.some.inj eq]
    exact Jets.lte_owned M own h
  | gth =>
    rw [show consume R Arm.gth.unit = C.u3ka_gth R from Option.some.inj eq]
    exact Jets.gth_owned M own h
  | min =>
    rw [show consume R Arm.min.unit = C.u3ka_min R from Option.some.inj eq]
    exact Jets.min_owned M own h
  | max =>
    rw [show consume R Arm.max.unit = C.u3ka_max R from Option.some.inj eq]
    exact Jets.max_owned M own h

end Jets.Fragment

namespace Jets.Fragment
variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref}
  {cor a : Ref} {ctx : Noun} {xs : List Noun}
  (M : Laws R) (h : Nock.slot 1564411 ctx = some Battery.mkHomo)
include M h

theorem flop_correct (own : Own R s rs) (live : Live rs a) (input : a.val = list xs) :
    renderFlop flopUnit = flopSource ∧
    Equivalent R s (runFlop R flopUnit (xs.length+1) a) rs
      (Battery.flop ◃ a.val ◃ ctx) Battery.flop := by
  rw [flop_eq]
  exact ⟨exact_flop, Jets.flop M own live input h⟩

theorem flop_entry_correct (own : Own R s rs) (live : Live rs cor)
    (input : cor.val = Battery.flop ◃ list xs ◃ ctx) :
    renderFlop flopUnit = flopSource ∧
    Equivalent R s (entryFlop R flopUnit (xs.length+1) cor) rs cor.val Battery.flop := by
  rw [flop_entry_eq]
  exact ⟨exact_flop, Entry.flop M own live input h⟩

theorem flop_owned_correct (own : Own R s (a :: rs)) (input : a.val = list xs) :
    renderFlop flopUnit = flopSource ∧
    Equivalent R s (consumeFlop R flopUnit (xs.length+1) a) rs
      (Battery.flop ◃ a.val ◃ ctx) Battery.flop := by
  rw [flop_consume_eq]
  exact ⟨exact_flop, Jets.flop_owned M own input h⟩

end Jets.Fragment

namespace Jets.Fragment
variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref}
  {cor a b : Ref} {ctx : Noun} {xs : List Noun} (D : DeferredLaws R)
include D

/-- The witness includes the fresh spine, unchanged head handles, exact
    suffix and restoration of all reservations present at entry. -/
theorem weld_correct (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
    (input : a.val = list xs) (ctx : Noun) :
    renderWeld weldUnit = weldSource ∧
    Welded R s (runWeld R weldUnit (xs.length+1) a b) a b rs rs ∧
    Equivalent R s (runWeld R weldUnit (xs.length+1) a b) rs
      (Battery.weld ◃ (a.val ◃ b.val) ◃ ctx) Battery.weld := by
  rw [weld_eq]
  exact ⟨exact_weld, C.weld D (Nat.lt_succ_self _) own ha hb input, Jets.weld D own ha hb input ctx⟩

theorem weld_owned_correct (own : Own R s (a :: b :: rs)) (input : a.val = list xs) (ctx : Noun) :
    renderWeld weldUnit = weldSource ∧
    Welded R s (consumeWeld R weldUnit (xs.length+1) a b) a b (a :: b :: rs) rs ∧
    Equivalent R s (consumeWeld R weldUnit (xs.length+1) a b) rs
      (Battery.weld ◃ (a.val ◃ b.val) ◃ ctx) Battery.weld := by
  rw [weld_consume_eq]
  exact ⟨exact_weld, C.weld_owned D (Nat.lt_succ_self _) own input, Jets.weld_owned D own input ctx⟩

theorem weld_entry_correct {suffix : Noun} (own : Own R s rs) (live : Live rs cor)
    (input : cor.val = Battery.weld ◃ (list xs ◃ suffix) ◃ ctx) :
    renderWeld weldUnit = weldSource ∧
    Equivalent R s (entryWeld R weldUnit (xs.length+1) cor) rs cor.val Battery.weld ∧
    ∃ a b, Entry.Arguments cor a b ∧
      Welded R s (entryWeld R weldUnit (xs.length+1) cor) a b rs rs := by
  rw [weld_entry_eq]
  refine ⟨exact_weld, Entry.weld own live D input, ?_⟩
  obtain ⟨_,_,_,_,a,b,_,rfl,va,_⟩ := Entry.binary input
  exact ⟨a,b,⟨_,_,_,_,_,rfl⟩,C.weld_entry D (Nat.lt_succ_self _) own live va⟩

end Jets.Fragment
