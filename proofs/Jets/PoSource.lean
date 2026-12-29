import Jets.PoTable
import Jets.ChopSource

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

open Po
set_option maxHeartbeats 1000000

def poCtx (f g j e ctx : Noun) := f ◃ (Battery.sis ◃ Battery.dex) ◃ g ◃ j ◃ e ◃ ctx

def poChecked := Po.print prefixTable suffixTable = file ∧
    complete prefixTable pre ∧ complete suffixTable suf

theorem tables : poChecked := ⟨exact_po,complete_po⟩

/-- Normalize disjoint switch leaves into index order. The inverse
    switches include every id, with the same byte triple as the forward
    switch. A zero result has no credit, a hit allocates a unit cell. -/
def search (t n : Nat) : Nat → Nat → Option Nat
  | 0, _ => none
  | k+1, i => if n = syllable t i then some i else search t n k (i+1)

def unitVal : Option Nat → Noun
  | none => 0
  | some i => 0 ◃ .atom i

def fetch (t : Nat) : Ref → Op H Ref
  | .atom n _ => if n < 256 then pure (.atom (syllable t n) 0) else failure
  | _ => failure

def parsePo (t : Nat) : Ref → Op H Ref
  | .atom n _ =>
    match search t (n % 2^24) 256 0 with
    | none => pure nul
    | some i => R.u3nc nul (.atom i 0)
  | _ => failure

variable {R} {s : H} {rs : List Ref} {cor : Ref} {f g j e ctx : Noun} {n : Nat}
  (h : Nock.PackCtx e ctx) (arm : Nock.slot 668 (e ◃ ctx) = some Battery.mkCut)
  (M : Laws R) (own : Own R s rs) (live : Live rs cor)

theorem parse_run (t : Nat) (small : n < 2^24) (i : Nat) (M : Laws R) (own : Own R s rs) :
    Returns R s (parsePo R t (.atom n i)) (unitVal (search t n 256 0)) rs := by
  rw [parsePo,Nat.mod_eq_of_lt small]
  cases search t n 256 0 with
  | none => exact ⟨nul,s,rfl,rfl,own.nul⟩
  | some k =>
    have held : Own R s (nul :: .atom k 0 :: rs) := own
    obtain ⟨_,_,run,post⟩ := M.cons held
    exact ⟨_,_,run,rfl,post⟩

include h arm

theorem tos_eval (lt : n < 256) :
    Nock.Eval (Battery.tos ◃ .atom n ◃ poCtx f g j e ctx) Battery.tos
      (.atom (syllable prefixTable n)) := by
  have test := Nock.lth n 256 h.mul.2.2
  rw [loobean,ite_eq_left lt] at test
  have eq : syllable prefixTable n = prefixTable / scale 3 (3*n) % scale 3 3 := by
    have mul : 2^3 * (3*n) = 24*n := by omega
    simp only [syllable,scale,mul]
  rw [eq]
  exact .yes (.push (.call (.axis rfl) h.dvr.2.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) .const)) (.axis rfl) rfl) rfl (test)))
    (.push (.call (.axis rfl) arm
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) (.pair (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 3 n))) .const)) (.axis rfl))) (.axis rfl) rfl) rfl (Nock.cut h 3 (3*n) 3 prefixTable)))

include M own live in
theorem tos_correct (lt : n < 256)
    (core : cor.val = Battery.tos ◃ .atom n ◃ poCtx f g j e ctx) :
    poChecked ∧ Equivalent R s (unaryJet R (fetch prefixTable) cor) rs cor.val Battery.tos := by
  refine ⟨tables,Entry.unaryJet_eq M own live core _ ?_⟩
  intro x _ vx
  obtain ⟨_,rfl⟩ := Entry.atom vx
  exact agree ⟨.atom (syllable prefixTable n) 0,s,by rw [fetch,ite_eq_left lt]; rfl,rfl,own⟩
    (tos_eval h arm lt)

omit h arm in
private def insLoop := Nock.body (match Battery.ins with
  | .cell _ (.cell _ x) => x
  | _ => 0)

private theorem ins_iter (gate : Nock.slot 23 (poCtx f g j e ctx) = some Battery.mkTos)
    (n i k : Nat) (len : i+k = 256) :
    Nock.Eval (insLoop ◃ .atom i ◃ Battery.ins ◃ .atom n ◃ poCtx f g j e ctx)
      insLoop (unitVal (search prefixTable n k i)) := by
  induction k generalizing i with
  | zero =>
    obtain rfl : i = 256 := by omega
    exact .yes (.same .const (.axis rfl)) .const
  | succ k ih =>
    have lt : i < 256 := by omega
    refine .no (.diff .const (.axis rfl) (fun eq => Nat.ne_of_lt lt (Noun.atom.inj eq.symm))) ?_
    have eq := tos_eval (f := f) (g := g) (j := j) h arm lt
    rw [search]
    split
    · rename_i hit
      subst n
      exact .yes (.same (.axis rfl) (.push (.call (.axis rfl) gate
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (eq)))) (.pair .const (.axis rfl))
    · rename_i miss
      exact .no (.diff (.axis rfl) (.push (.call (.axis rfl) gate
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (eq)))
        (fun e => miss (Noun.atom.inj e))) (.call (.set (.inc (.axis rfl)) (.axis rfl) rfl)
          rfl (ih (i+1) (by omega)))

theorem ins_eval (gate : Nock.slot 23 (poCtx f g j e ctx) = some Battery.mkTos) (n : Nat) :
    Nock.Eval (Battery.ins ◃ .atom n ◃ poCtx f g j e ctx) Battery.ins
      (unitVal (search prefixTable n 256 0)) :=
  .push .const (.push .const (.call (.axis rfl) rfl (ins_iter h arm gate n 0 256 rfl)))

include M own live in
theorem ins_correct (gate : Nock.slot 23 (poCtx f g j e ctx) = some Battery.mkTos)
    (small : n < 2^24) (core : cor.val = Battery.ins ◃ .atom n ◃ poCtx f g j e ctx) :
    poChecked ∧ Equivalent R s (unaryJet R (parsePo R prefixTable) cor) rs cor.val Battery.ins := by
  refine ⟨tables,Entry.unaryJet_eq M own live core _ ?_⟩
  intro x _ vx
  obtain ⟨_,rfl⟩ := Entry.atom vx
  exact agree (parse_run _ small _ M own) (ins_eval h arm gate n)

theorem tod_eval (lt : n < 256) :
    Nock.Eval (Battery.tod ◃ .atom n ◃ poCtx f g j e ctx) Battery.tod
      (.atom (syllable suffixTable n)) := by
  have test := Nock.lth n 256 h.mul.2.2
  rw [loobean,ite_eq_left lt] at test
  have eq : syllable suffixTable n = suffixTable / scale 3 (3*n) % scale 3 3 := by
    have mul : 2^3 * (3*n) = 24*n := by omega
    simp only [syllable,scale,mul]
  rw [eq]
  exact .yes (.push (.call (.axis rfl) h.dvr.2.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) .const)) (.axis rfl) rfl) rfl (test)))
    (.push (.call (.axis rfl) arm
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) (.pair (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 3 n))) .const)) (.axis rfl))) (.axis rfl) rfl) rfl (Nock.cut h 3 (3*n) 3 suffixTable)))

include M own live in
theorem tod_correct (lt : n < 256)
    (core : cor.val = Battery.tod ◃ .atom n ◃ poCtx f g j e ctx) :
    poChecked ∧ Equivalent R s (unaryJet R (fetch suffixTable) cor) rs cor.val Battery.tod := by
  refine ⟨tables,Entry.unaryJet_eq M own live core _ ?_⟩
  intro x _ vx
  obtain ⟨_,rfl⟩ := Entry.atom vx
  exact agree ⟨.atom (syllable suffixTable n) 0,s,by rw [fetch,ite_eq_left lt]; rfl,rfl,own⟩
    (tod_eval h arm lt)

omit h arm in
private def indLoop := Nock.body (match Battery.ind with
  | .cell _ (.cell _ x) => x
  | _ => 0)

private theorem ind_iter (gate : Nock.slot 10 (poCtx f g j e ctx) = some Battery.mkTod)
    (n i k : Nat) (len : i+k = 256) :
    Nock.Eval (indLoop ◃ .atom i ◃ Battery.ind ◃ .atom n ◃ poCtx f g j e ctx)
      indLoop (unitVal (search suffixTable n k i)) := by
  induction k generalizing i with
  | zero =>
    obtain rfl : i = 256 := by omega
    exact .yes (.same .const (.axis rfl)) .const
  | succ k ih =>
    have lt : i < 256 := by omega
    refine .no (.diff .const (.axis rfl) (fun eq => Nat.ne_of_lt lt (Noun.atom.inj eq.symm))) ?_
    have eq := tod_eval (f := f) (g := g) (j := j) h arm lt
    rw [search]
    split
    · rename_i hit
      subst n
      exact .yes (.same (.axis rfl) (.push (.call (.axis rfl) gate
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (eq)))) (.pair .const (.axis rfl))
    · rename_i miss
      exact .no (.diff (.axis rfl) (.push (.call (.axis rfl) gate
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (eq)))
        (fun e => miss (Noun.atom.inj e))) (.call (.set (.inc (.axis rfl)) (.axis rfl) rfl)
          rfl (ih (i+1) (by omega)))

theorem ind_eval (gate : Nock.slot 10 (poCtx f g j e ctx) = some Battery.mkTod) (n : Nat) :
    Nock.Eval (Battery.ind ◃ .atom n ◃ poCtx f g j e ctx) Battery.ind
      (unitVal (search suffixTable n 256 0)) :=
  .push .const (.push .const (.call (.axis rfl) rfl (ind_iter h arm gate n 0 256 rfl)))

include M own live in
theorem ind_correct (gate : Nock.slot 10 (poCtx f g j e ctx) = some Battery.mkTod)
    (small : n < 2^24) (core : cor.val = Battery.ind ◃ .atom n ◃ poCtx f g j e ctx) :
    poChecked ∧ Equivalent R s (unaryJet R (parsePo R suffixTable) cor) rs cor.val Battery.ind := by
  refine ⟨tables,Entry.unaryJet_eq M own live core _ ?_⟩
  intro x _ vx
  obtain ⟨_,rfl⟩ := Entry.atom vx
  exact agree (parse_run _ small _ M own) (ind_eval h arm gate n)

-- 0x017a6f64 is 'doz' with a nonzero fourth byte.
omit h arm in
theorem high_miss (t n k i : Nat) (big : 2^24 ≤ n) : search t n k i = none := by
  induction k generalizing i with
  | zero => rfl
  | succ k ih =>
    have lt : syllable t i < 2^24 := Nat.mod_lt _ (by decide)
    rw [search,ite_eq_right (by omega : n ≠ syllable t i),ih]

include M own in
theorem ins_high_byte (gate : Nock.slot 23 (poCtx f g j e ctx) = some Battery.mkTos) :
    Nock.Eval (Battery.ins ◃ .atom 0x017a6f64 ◃ poCtx f g j e ctx) Battery.ins 0 ∧
    Returns R s (parsePo R prefixTable (.atom 0x017a6f64 0)) (0 ◃ 0) rs := by
  have miss := ins_eval h arm gate 0x017a6f64
  rw [high_miss _ _ _ _ (by decide)] at miss
  have held : Own R s (nul :: nul :: rs) := own
  obtain ⟨_,_,run,post⟩ := M.cons held
  exact ⟨miss,_,_,run,rfl,post⟩

-- 0x01646f7a is 'zod' with a nonzero fourth byte.
include M own in
theorem ind_high_byte (gate : Nock.slot 10 (poCtx f g j e ctx) = some Battery.mkTod) :
    Nock.Eval (Battery.ind ◃ .atom 0x01646f7a ◃ poCtx f g j e ctx) Battery.ind 0 ∧
    Returns R s (parsePo R suffixTable (.atom 0x01646f7a 0)) (0 ◃ 0) rs := by
  have miss := ind_eval h arm gate 0x01646f7a
  rw [high_miss _ _ _ _ (by decide)] at miss
  have held : Own R s (nul :: nul :: rs) := own
  obtain ⟨_,_,run,post⟩ := M.cons held
  exact ⟨miss,_,_,run,rfl,post⟩

end Jets.Fragment.LayerC
