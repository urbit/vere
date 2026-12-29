import Jets.CollectSource

namespace Jets.Fragment.Lists
open C
variable {H : Type} (R : Runtime H)

structure SkidCode where
  walk : Walk
  hold : Bool
  gain : Bool
  left : Bool
  right : Bool
  flip : Bool
  swap : Bool

def skidCode : SkidCode := ⟨walk, true, true, true, true, false, false⟩

def SkidCode.print (u : SkidCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nu3_noun\n" ++
    ascii% "u3qb_skid(u3_noun a, u3_noun b)\n{\n  u3_noun l, r;\n  u3_noun* lef = &l;\n  u3_noun* rig = &r;\n" ++
    ascii% "\n  if ( u3_nul != a) {\n    u3_noun   i, t;\n    u3_noun*   hed;\n    u3_noun*   tel;\n" ++
    ascii% "    u3j_site sit_u;\n    u3j_gate_prep(&sit_u, " ++
    gainText u.walk.prep (ascii% "b") ++
    ascii% ");\n    " ++
    gainText u.walk.hold (ascii% "a") ++
    ascii% ";\n\n    do {\n      i = " ++
    gainText u.hold (gainText u.gain (ascii% "u3h(a)")) ++
    ascii% ";\n\n      if ( c3y == u3x_loob(u3j_gate_slam(&sit_u, i)) ) {\n" ++
    ascii% "        *lef = u3i_defcons(&hed, &tel);\n        *hed = i;\n        " ++
    ascii% "lef  = " ++ cursorText u.left ++ ascii% ";" ++
    ascii% "\n      }\n      else {\n        *rig = u3i_defcons(&hed, &tel);\n        *hed = i;\n        " ++
    ascii% "rig  = " ++ cursorText u.right ++ ascii% ";" ++
    ascii% "\n      }\n      \n      t = " ++
    gainText u.walk.tail (ascii% "u3t(a)") ++
    ascii% ";\n      " ++
    (if u.walk.release then ascii% "u3z(a)," else []) ++
    ascii% " a = t;\n    }\n    while ( u3_nul != a );\n\n    " ++
    loseText u.walk.lose ++
    ascii% "\n  }\n\n  *lef = u3_nul;\n  *rig = u3_nul;\n\n  return " ++
    (if u.flip then ascii% "u3nc(r, l)" else ascii% "u3nc(l, r)") ++
    ascii% ";\n}\n\nu3_noun\nu3wb_skid(u3_noun cor)\n{\n  u3_noun a, b;\n" ++
    ascii% "  u3x_mean(cor, {u3x_sam_2, &a}, {u3x_sam_3, &b});\n  return " ++
    ascii% "u3qb_skid" ++ pairText u.swap ++
    ascii% "\n}\n"

def skidFile : Bytes := source% "b/skid.c"
set_option maxRecDepth 16000 in
theorem exact_skid : skidCode.print = skidFile := by rfl

def appendSide (tail : Bool) (dst : Builder) (i : Ref) : Op H Builder := do
  let (p,h,t) ← defcons R dst.1 dst.2
  let p ← store p h i
  pure (p,selectSlot tail h t)

def splitEnd (u : SkidCode) (s : List Bool) (l r : Builder) : Op H Ref := do
  let .full ls x ← store l.1 l.2 nul | failure
  let .full rs y ← store r.1 r.2 nul | failure
  let (x,y) ← sealBoth R s ls rs x y
  if u.flip then R.u3nc y x else R.u3nc x y

def splitLoop (u : SkidCode) (slam : Slam H) :
    Nat → Ref → Ref → List Bool → Builder → Builder → Op H Ref
  | 0, _, _, _, _, _ => failure
  | k+1, a, site, s, l, r => do
    if 0 = a.val then
      releaseIf R u.walk.lose site
      splitEnd R u s l r
    else
      let i ← retainIf R u.hold (← retainIf R u.gain (← u3h R a))
      let yes ← boolean (← slam site i)
      let (l,r) ← if yes then do pure (← appendSide R u.left l i,r)
                   else do pure (l,← appendSide R u.right r i)
      splitLoop u slam k (← move R u.walk a) site (yes :: s) l r

def run_skid (u : SkidCode) (slam : Slam H) (fuel : Nat) (a b : Ref) : Op H Ref := do
  let empty : Builder := (.gap [], .pro)
  if 0 = a.val then splitEnd R u [] empty empty else
    let site ← retainIf R u.walk.prep b
    let _ ← retainIf R u.walk.hold a
    splitLoop R u slam fuel a site [] empty empty

theorem skid_eq (slam : Slam H) (fuel : Nat) (a b : Ref) :
    run_skid R skidCode slam fuel a b = u3qb_skid R slam fuel a b := by
  have step (k : Nat) (x site : Ref) (s : List Bool) (l r : Builder) :
      splitLoop R skidCode slam k x site s l r = partitionLoop R slam k x site s l r := by
    induction k generalizing x s l r with
    | zero => rfl
    | succ k ih => rw [splitLoop, partitionLoop]; simp only [ih]; rfl
  simp only [run_skid, u3qb_skid, partitionList, step]
  rfl

def entry_skid (u : SkidCode) (slam : Slam H) (fuel : Nat) (cor : Ref) : Op H Ref := do
  let (a, b) ← u3x_cell R (← sample R cor)
  invoke u.swap (run_skid R u slam fuel) a b

theorem skid_entry_eq (slam : Slam H) (fuel : Nat) (cor : Ref) :
    entry_skid R skidCode slam fuel cor = u3wb_skid R slam fuel cor := by
  simp only [entry_skid, u3wb_skid, show skidCode.swap = false from rfl, invoke, skid_eq] <;> rfl

theorem skid_correct {H : Type} {R : Runtime H} {slam : Slam H} {a b : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {p : Noun → Bool} (D : DeferredLaws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b) (input : Spine a xs)
  (spec : OnList R slam b xs (truth ∘ p)) (ctx : Noun) :
    skidCode.print = skidFile ∧
    Equivalent R s (run_skid R skidCode slam (xs.length + 1) a b) rs (Battery.skid ◃ (list xs ◃ b.val) ◃ ctx) Battery.skid := by
  rw [skid_eq]
  exact ⟨exact_skid, Jets.skid D own ha hb input spec ctx⟩

theorem skid_entry_correct {H : Type} {R : Runtime H} {slam : Slam H} {cor a b : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {p : Noun → Bool} {ctx : Noun} (D : DeferredLaws R) (own : Own R s rs) (live : Live rs cor)
  (args : Entry.Arguments cor a b) (input : Spine a xs) (core : cor.val = Battery.skid ◃ (list xs ◃ b.val) ◃ ctx)
  (spec : OnList R slam b xs (truth ∘ p)) :
    skidCode.print = skidFile ∧
    Equivalent R s (entry_skid R skidCode slam (xs.length + 1) cor) rs cor.val Battery.skid := by
  rw [skid_entry_eq]
  exact ⟨exact_skid, Jets.Entry.skid D own live args input core spec⟩

structure SpinCode where
  emptyRelease : Bool
  head : Bool
  tail : Bool
  release : Bool
  acc : Bool
  result : Bool
  discard : Bool
  lose : Bool

def spinCode : SpinCode := ⟨true, true, true, true, true, true, true, true⟩

def SpinCode.print (u : SpinCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n  u3_noun\n" ++
    ascii% "  u3kb_spin(u3_noun a,\n            u3_noun b,\n            u3_noun c)\n  {\n" ++
    ascii% "    if ( u3_nul == a ) {\n      " ++
    (if u.emptyRelease then ascii% "u3z(c);" else []) ++
    ascii% "\n      return u3nc(u3_nul, b);\n    }\n\n\n    u3j_site sit_u;\n" ++
    ascii% "    u3_noun pro, *lit = &pro, *hed, *tel, i, t;\n    u3j_gate_prep(&sit_u, c);\n\n    do {\n" ++
    ascii% "      u3x_cell(a, &i, &t);\n      " ++
    (gainText u.head (ascii% "i")) ++
    ascii% ", " ++
    (gainText u.tail (ascii% "t")) ++
    ascii% ";\n      " ++
    (if u.release then ascii% "u3z(a);" else []) ++
    ascii% "\n      a = t;\n\n      u3_noun res = u3j_gate_slam(&sit_u, u3nc(i, b));\n      b = " ++
    (gainText u.acc (ascii% "u3t(res)")) ++
    ascii% ";\n      *lit = u3i_defcons(&hed, &tel);\n      *hed = " ++
    (gainText u.result (ascii% "u3h(res)")) ++
    ascii% ";\n      lit = tel;\n      " ++
    (if u.discard then ascii% "u3z(res);" else []) ++
    ascii% "\n    } while (u3_nul != a);\n\n    *lit = u3_nul;\n    " ++
    loseText u.lose ++
    ascii% "\n    return u3nc(pro, b);\n  }\n\n  u3_noun\n  u3wb_spin(u3_noun cor)\n  {\n    u3_noun a, b, c;\n\n" ++
    ascii% "    a = u3h(u3h(u3t(cor)));\n    b = u3h(u3t(u3h(u3t(cor))));\n" ++
    ascii% "    c = u3t(u3t(u3h(u3t(cor))));\n    return u3kb_spin(u3k(a), u3k(b), u3k(c));\n  }\n\n"

def spinFile : Bytes := source% "b/spin.c"
set_option maxRecDepth 16000 in
theorem exact_spin : spinCode.print = spinFile := by rfl

def stateLoop (u : SpinCode) (slam : Slam H) :
    Nat → Ref → Ref → Ref → Draft → Slot → Op H Ref
  | 0, _, _, _, _, _ => failure
  | k+1, a, b, site, p, l => do
    if 0 = a.val then
      let p ← store p l nul
      releaseIf R u.lose site
      R.u3nc (← publish R p) b
    else
      let (i,t) ← u3x_cell R a
      let _ ← retainIf R u.head i
      let _ ← retainIf R u.tail t
      releaseIf R u.release a
      let res ← slam site (← R.u3nc i b)
      let b ← retainIf R u.acc (← u3t R res)
      let (p,h,d) ← defcons R p l
      let p ← store p h (← retainIf R u.result (← u3h R res))
      releaseIf R u.discard res
      stateLoop u slam k t b site p d

def run_spin (u : SpinCode) (slam : Slam H) (fuel : Nat) (a b c : Ref) : Op H Ref := do
  if 0 = a.val then
    releaseIf R u.emptyRelease c
    R.u3nc nul b
  else stateLoop R u slam fuel a b c (.gap []) .pro

theorem spin_eq (slam : Slam H) (fuel : Nat) (a b c : Ref) :
    run_spin R spinCode slam fuel a b c = u3kb_spin R slam fuel a b c := by
  have step (k : Nat) (x y : Ref) (p : Draft) (l : Slot) :
      stateLoop R spinCode slam k x y c p l = spinLoop R slam k x y c p l := by
    induction k generalizing x y p l with
    | zero => rfl
    | succ k ih => rw [stateLoop, spinLoop]; simp only [ih]; rfl
  simp only [run_spin, u3kb_spin, step]
  rfl

def entry_spin (u : SpinCode) (slam : Slam H) (fuel : Nat) (order : Ref → Ref → Ref → List Ref) (cor : Ref) : Op H Ref := do
  let a ← u3h R (← u3h R (← u3t R cor))
  let b ← u3h R (← u3t R (← u3h R (← u3t R cor)))
  let c ← u3t R (← u3t R (← u3h R (← u3t R cor)))
  retainArgs R (order a b c)
  run_spin R u slam fuel a b c

theorem spin_entry_eq (slam : Slam H) (fuel : Nat) (order : Ref → Ref → Ref → List Ref) (cor : Ref) :
    entry_spin R spinCode slam fuel order cor = u3wb_spin R slam fuel order cor := by
  simp only [entry_spin, u3wb_spin, spin_eq] <;> rfl

theorem spin_correct {H : Type} {R : Runtime H} {slam : Slam H} {a b c : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {ctx : Noun} {f : Step} (D : SpinLaws R) (own : Own R s (a :: b :: c :: rs)) (input : Spine a xs)
  (spec : SpinSteps R slam c xs f) (h : Nock.HasFlop ctx) :
    spinCode.print = spinFile ∧
    Equivalent R s (run_spin R spinCode slam (xs.length + 1) a b c) rs (Battery.spin ◃ (list xs ◃ b.val ◃ c.val) ◃ ctx)
    Battery.spin := by
  rw [spin_eq]
  exact ⟨exact_spin, Jets.spin_owned D own input spec h⟩

theorem spin_entry_correct {H : Type} {R : Runtime H} {slam : Slam H} {a b c : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {ctx : Noun} {f : Step} (D : SpinLaws R) (own : Own R s rs) {cor : Ref} (live : Live rs cor)
  (args : ∃ i j k l bat env, cor = Ref.cell i bat (Ref.cell j (Ref.cell k a (Ref.cell l b c)) env))
  (core : cor.val = Battery.spin ◃ (list xs ◃ b.val ◃ c.val) ◃ ctx) (input : Spine a xs)
  (spec : SpinSteps R slam c xs f) (h : Nock.HasFlop ctx) (order : Ref → Ref → Ref → List Ref)
  (valid : (order a b c).Perm [a, b, c]) :
    spinCode.print = spinFile ∧
    Equivalent R s (entry_spin R spinCode slam (xs.length + 1) order cor) rs cor.val Battery.spin := by
  rw [spin_entry_eq]
  exact ⟨exact_spin, Jets.Entry.spin D own live args core input spec h order valid⟩

end Jets.Fragment.Lists
