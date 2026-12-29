import Jets.CarrySyntax

namespace Jets.Fragment.Arith
open C
variable {H : Type} (R : Runtime H) (mint : Mint H)

def runAdd (u : AddCode) (lg : Nat) : Binary H := fun a i b j => do
  if i = 0 ∧ j = 0 then R.u3i_word ((a+b) % R.wordMod)
  else if a = 0 then retainIf R u.right (.atom b j)
  else if b = 0 then retainIf R u.left (.atom a i)
  else
    if Max.max (bits a) (bits b) + 1 ≥ R.wordMod then return ← failure
    let room := if u.extra then sumRoom lg a b else (Max.max (bits a) (bits b) - 1) / 2^lg + 1
    let na := wordCount lg a
    let nb := wordCount lg b
    finalize mint (if na < nb then addWords (base lg) u.copy nb na room b a 0
      else addWords (base lg) u.copy na nb room a b 0)

def runSub (u : SubCode) (lg : Nat) : Binary H := fun a i b j => do
  if i = 0 ∧ j = 0 then
    if a < b then failure else pure (.atom (a-b) 0)
  else if b = 0 then retainIf R u.left (.atom a i)
  else
    let x := Ref.atom a i
    let y := Ref.atom b j
    let cmp ← if u.reverse then u3r_comp R y x else u3r_comp R x y
    if cmp = 0 then pure nul else if cmp = -1 then failure else
      finalize mint (subWords (base lg) u.copy (wordCount lg a) (wordCount lg b) a b 0)

def runDec (u : DecCode) (lg a i : Nat) : Op H Ref :=
  if a = 0 then failure else runSub R mint subCode lg a i (if u.one then 1 else 0) 0

def enterDec (u : DecCode) (lg : Nat) (cor : Ref) : Op H Ref := do
  let .atom a i ← sample R cor | failure
  runDec R mint u lg a i

def consumeDec (u : DecCode) (lg a i : Nat) : Op H Ref := do
  let b ← runDec R mint u lg a i
  if u.release then R.u3z (.atom a i)
  pure b

variable {R mint} {lg a i b j : Nat} {ctx : Noun} (M : AtomLaws R mint) (arch : Arch lg)
include M arch

theorem add_correct (width : R.wordMod = base lg) (ca : Canon lg a i) (cb : Canon lg b j)
    (size : Max.max (bits a) (bits b) + 1 < R.wordMod) (h : Nock.HasDec ctx) :
    addCode.print = addFile ∧ Verified R addCode.abi (runAdd R mint addCode lg) a i b j Battery.add ctx := by
  refine ⟨exact_add, verify M.toLaws (Nock.add h a b) ?_⟩
  intro s rs own ha hb
  unfold runAdd
  split
  · rename_i both
    have x := ca.mp both.1
    have y := cb.mp both.2
    have small : a+b < R.wordMod := by omega
    rw [Nat.mod_eq_of_lt small]
    obtain ⟨k,t,run,post⟩ := M.word own small
    exact ⟨_,t,run,rfl,post⟩
  split
  · rename_i e
    rw [e,Nat.zero_add]
    exact retained M.toLaws own hb
  split
  · rename_i e
    rw [e,Nat.add_zero]
    exact retained M.toLaws own ha
  rw [ite_eq_right (Nat.not_le.mpr size)]
  change Returns R s (finalize mint (addBuffer lg a b true)) _ _
  rw [addBuffer_ok arch]
  exact M.finish own _

theorem sub_run {s : H} {rs : List Ref} (own : Own R s rs)
    (ha : Live rs (.atom a i)) (hb : Live rs (.atom b j)) (le : b ≤ a) :
    Returns R s (runSub R mint subCode lg a i b j) (.atom (a-b)) rs := by
  unfold runSub
  split
  · rw [ite_eq_right (Nat.not_lt.mpr le)]
    exact immediate own _
  split
  · rename_i e
    rw [e,Nat.sub_zero]
    exact retained M.toLaws own ha
  have loop := subWords_ok (radix arch) _ _ _ _ 0 (count_mono lg le)
    (bound lg a) (bound lg b) (by decide) le
  have cmp := compare_atoms M.toLaws own ha hb
  rcases Nat.eq_or_lt_of_le le with eq | lt
  · subst b
    refine ⟨nul,s,?_,by simp; rfl,own.nul⟩
    simp [subCode, StateT.run_bind, cmp, comp]
  obtain ⟨r,t,run,val,post⟩ := M.finish own (a-b)
  exact ⟨r,t,by simp [subCode, StateT.run_bind, cmp, comp,lt,Nat.not_lt.mpr le,loop,finalize,run],
    val,post⟩

theorem sub_correct (le : b ≤ a) (h : Nock.HasDec ctx) :
    subCode.print = subFile ∧ Verified R subCode.abi (runSub R mint subCode lg) a i b j Battery.sub ctx :=
  ⟨exact_sub, verify M.toLaws (Nock.sub h a b le) fun own ha hb => sub_run M arch own ha hb le⟩

theorem dec_run {s : H} {rs : List Ref} (own : Own R s rs)
    (ha : Live rs (.atom (a+1) i)) :
    Returns R s (runDec R mint decCode lg (a+1) i) (.atom a) rs := by
  let one := Ref.atom 1 0
  have frame : Own R s (one :: rs) := own
  obtain ⟨r,t,run,val,post⟩ := sub_run M arch frame (ha.weaken one) (.root (.head _))
    (show 1 ≤ a+1 by omega)
  exact ⟨r,t,run,by simpa using val,post⟩

theorem dec_correct {s : H} {rs : List Ref} (own : Own R s rs)
    (ha : Live rs (.atom (a+1) i)) (ctx : Noun) :
    (decCode.print = decFile ∧ subCode.print = subFile) ∧
    Equivalent R s (runDec R mint decCode lg (a+1) i) rs
      (Battery.dec ◃ .atom (a+1) ◃ ctx) Battery.dec :=
  ⟨⟨exact_dec,exact_sub⟩,agree (dec_run M arch own ha) (Nock.dec a ctx)⟩

theorem dec_entry_correct {s : H} {rs : List Ref} {cor : Ref} (own : Own R s rs)
    (live : Live rs cor) (core : cor.val = Battery.dec ◃ .atom (a+1) ◃ ctx) :
    Equivalent R s (enterDec R mint decCode lg cor) rs cor.val Battery.dec := by
  rw [core]
  obtain ⟨_,_,_,x,_,rfl,val⟩ := Entry.unary core
  obtain ⟨i,rfl⟩ := Entry.atom val
  refine Entry.replace (dec_correct M arch own live.tail.head ctx).2 ?_
  simp [enterDec,sample,u3h,u3t,StateT.run_bind,read_cell M.toLaws own live,
    read_cell M.toLaws own live.tail]

theorem dec_owned_correct {s : H} {rs : List Ref} (own : Own R s (.atom (a+1) i :: rs))
    (ctx : Noun) :
    Equivalent R s (consumeDec R mint decCode lg (a+1) i) rs
      (Battery.dec ◃ .atom (a+1) ◃ ctx) Battery.dec := by
  have h := C.consume M.toLaws (dec_run M arch own (.root (.head _)))
  apply agree _ (Nock.dec a ctx)
  simpa [consumeDec,decCode] using h

/-- The additional helper in dec.c consumes the gain through u3i_vint. -/
def runInc (R : Runtime H) (u : DecCode) (vint : Ref → Op H Ref) (x : Ref) : Op H Ref := do
  vint (← retainIf R u.inc x)

omit arch in
theorem inc_correct {s : H} {rs : List Ref} (own : Own R s rs) (live : Live rs (.atom a i))
    (vint : Ref → Op H Ref)
    (law : ∀ {t}, Own R t (.atom a i :: rs) → Returns R t (vint (.atom a i)) (.atom (a+1)) rs) :
    decCode.print = decFile ∧ Returns R s (runInc R decCode vint (.atom a i)) (.atom (a+1)) rs := by
  obtain ⟨t,gain,held⟩ := M.gain own live
  obtain ⟨r,u,run,val,post⟩ := law held
  exact ⟨exact_dec,r,u,by simp [runInc,decCode,retainIf,StateT.run_bind,gain,run],val,post⟩

end Jets.Fragment.Arith
