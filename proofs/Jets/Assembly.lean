import Jets.Slices
namespace Jets

/-- Explicit widths in can, minimal widths in rap. -/
inductive Widths where
  | given
  | measured (a : Nat)

def Widths.encode : Widths → Field → Noun
  | .given, (k,n) => .atom k ◃ .atom n
  | .measured _, (_,n) => .atom n

def Widths.valid (limit : Nat) : Widths → Field → Prop
  | .given, (k,_) => k < limit/2
  | .measured a, (k,n) => k = blocks a n

namespace C

def parseField (limit : Nat) : Widths → Noun → Option Field
  | .given, .cell (.atom k) (.atom n) => if k < limit/2 then some (k,n) else none
  | .measured a, .atom n => some (blocks a n,n)
  | _, _ => none

variable {H α : Type} (R : Runtime H)

def walkFields (mode : Widths) (step : α → Field → Option α) : Ref → α → Op H α
  | .atom 0 _, acc => pure acc
  | .atom _ _, _ => failure
  | .cell i x t, acc => do
    let _ ← R.read (.cell i x t)
    let some item := parseField R.wordMod mode (← R.read x).val | failure
    let some next := step acc item | failure
    walkFields mode step t next

def countField (limit n : Nat) (item : Field) : Option Nat :=
  if n + item.1 < limit then some (n + item.1) else none

def writeField (a : Nat) (s : Slab) (item : Field) :=
  s.chop a 0 item.1 s.used item.2

def assemble (mint : Mint H) (w : Nat) (explicit : Bool) (k xs : Ref) : Op H Ref := do
  if !explicit && xs.val == 0 then return nul
  let .atom a _ ← R.read k | failure
  if a ≥ w then failure
  let mode := if explicit then Widths.given else Widths.measured a
  let len ← walkFields R mode (countField R.wordMod) xs 0
  if len = 0 then return nul
  let s ← walkFields R mode (writeField a) xs {cap := len}
  finalize mint s.finish

variable {R} {s : H} {rs : List Ref} {xs : List Field} {mode : Widths}
  {x : Ref} (M : Laws R)

private theorem parse_ok {limit : Nat} {f : Field} (h : mode.valid limit f) :
    parseField limit mode (mode.encode f) = some f := by
  obtain ⟨k,n⟩ := f
  cases mode <;> simp_all [Widths.valid,Widths.encode,parseField]

include M
private theorem walk_ok (own : Own R s rs) (live : Live rs x)
    (val : x.val = list (xs.map mode.encode))
    (valid : ∀ f ∈ xs, mode.valid R.wordMod f)
    (step : α → Field → Option α) (init out : α)
    (run : xs.foldlM step init = some out) :
    (walkFields R mode step x init).run s = some (out,s) := by
  induction xs generalizing init x with
  | nil =>
    obtain ⟨_,rfl⟩ := Entry.atom (m := 0) val
    change some init = some out at run
    cases run
    rfl
  | cons f fs ih =>
    obtain ⟨_,_,_,rfl,head,tail⟩ := Entry.asCell val
    rw [List.foldlM_cons] at run
    cases eq : step init f with
    | none => simp [eq] at run
    | some next =>
      simp [eq] at run
      have rest := ih live.tail tail (fun g hg => valid g (by simp [hg])) next run
      rw [walkFields]
      simp [StateT.run_bind,M.read own live,M.read own live.head,head,
        parse_ok (valid f (by simp)),eq,rest]

omit M in
private theorem count_ok (limit : Nat) (xs : List Field) (n : Nat) (fit : n + total xs < limit) :
    xs.foldlM (countField limit) n = some (n + total xs) := by
  induction xs generalizing n with
  | nil => rfl
  | cons f fs ih =>
    obtain ⟨k,x⟩ := f
    rw [total] at fit
    rw [List.foldlM_cons,total,← Nat.add_assoc]
    simp [countField,show n+k < limit by omega]
    exact ih _ (by omega)

omit M in
private theorem write_ok (a : Nat) (xs : List Field) (slab : Slab) :
    (xs.foldlM (writeField a) slab).bind Slab.finish = fillSlab a xs slab := by
  induction xs generalizing slab with
  | nil => rfl
  | cons f fs ih =>
    obtain ⟨k,x⟩ := f
    rw [List.foldlM_cons,fillSlab]
    unfold writeField
    cases slab.chop a 0 k slab.used x <;> simp
    exact ih _

omit M in
private theorem pack_zero (a : Nat) (xs : List Field) (h : total xs = 0) : pack a xs = 0 := by
  induction xs with
  | nil => rfl
  | cons f fs ih =>
    obtain ⟨k,x⟩ := f
    simp [total] at h
    simp [pack,h.1,ih h.2,scale_zero,Nat.mod_one]

omit M in
theorem assemble_run {mint : Mint H} (A : AtomLaws R mint) (own : Own R s rs)
    {k : Ref} {a w : Nat} (hk : Live rs k) (live : Live rs x) (vk : k.val = .atom a)
    (lt : a < w) (explicit : Bool)
    (which : mode = if explicit then Widths.given else Widths.measured a)
    (val : x.val = list (xs.map mode.encode))
    (valid : ∀ f ∈ xs, mode.valid R.wordMod f) (fit : total xs < R.wordMod) :
    Returns R s (assemble R mint w explicit k x) (.atom (pack a xs)) rs := by
  obtain ⟨_,rfl⟩ := Entry.atom vk
  have count := count_ok R.wordMod xs 0 (by omega)
  rw [Nat.zero_add] at count
  have first := walk_ok A.toLaws own live val valid _ _ _ count
  by_cases z : total xs = 0
  · rw [pack_zero a xs z]
    refine ⟨nul,s,?_,rfl,own.nul⟩
    rw [assemble]
    split
    · rfl
    simp [StateT.run_bind,A.read own hk,Nat.not_le_of_lt lt,← which,first,z]
  have ne : x.val ≠ 0 := by
    rw [val]
    cases xs with
    | nil => exact False.elim (z rfl)
    | cons => intro eq; cases eq
  let slab : Slab := {cap := total xs}
  have done := write_ok a xs slab
  rw [fill_ok _ _ _ (by simp [slab])] at done
  cases eq : xs.foldlM (writeField a) slab with
  | none => simp [eq] at done
  | some out =>
    have second := walk_ok A.toLaws own live val valid _ _ _ eq
    simp [eq,slab,scale_zero] at done
    obtain ⟨r,t,run,value,post⟩ := A.finish own (pack a xs)
    refine ⟨r,t,?_,value,post⟩
    simp [assemble,ne,StateT.run_bind,A.read own hk,Nat.not_le_of_lt lt,
      ← which,first,z,second,done,finalize,run,slab]

end C
namespace Entry
open C
variable {H : Type} {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref}
  {ctx e : Noun} {a w : Nat} {cor : Ref}
  (M : AtomLaws R mint) (h : Nock.PackCtx e ctx)
  (own : Own R s rs) (live : Live rs cor) (lt : a < w)
include M h own live lt

theorem can (xs : List Field)
    (core : cor.val = Battery.can ◃ (.atom a ◃ fields xs) ◃ e ◃ ctx)
    (direct : ∀ f ∈ xs, f.1 < R.wordMod/2) (fit : total xs < R.wordMod) :
    Equivalent R s (binaryJet R (assemble R mint w true) cor) rs cor.val Battery.can :=
  binaryJet_eq M.toLaws own live core _ fun _ _ hk hx vk vx =>
    agree (assemble_run (mode := .given) M own hk hx vk lt true rfl vx direct fit)
      (Nock.can h a xs)

theorem rap (xs : List Nat)
    (core : cor.val = Battery.rap ◃ (.atom a ◃ list (xs.map Noun.atom)) ◃ e ◃ ctx)
    (fit : total (sized a xs) < R.wordMod) :
    Equivalent R s (binaryJet R (assemble R mint w false) cor) rs cor.val Battery.rap := by
  refine binaryJet_eq M.toLaws own live core _ fun _ _ hk hx vk vx => agree
    (assemble_run (mode := .measured a) M own hk hx vk lt false rfl ?_ ?_ fit) (Nock.rap h a xs)
  · rw [vx]; simp [sized, Function.comp_def, Widths.encode]
  · intro f hf
    obtain ⟨x,_,rfl⟩ := List.mem_map.mp hf
    rfl

end Entry
end Jets
