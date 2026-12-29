import Jets.NestedSource
import Jets.Scan
import Jets.Folds

namespace Jets.Fragment.Lists
open C
variable {H : Type} (R : Runtime H)

structure Walk where
  prep : Bool
  hold : Bool
  tail : Bool
  release : Bool
  lose : Bool

def walk : Walk := ⟨true,true,true,true,true⟩

def loseText (lose : Bool) := if lose then ascii% "u3j_gate_lose(&sit_u);" else []

def releaseIf (drop : Bool) (a : Ref) : Op H Unit :=
  if drop then R.u3z a else pure ()

/-- The comma operator sequences release before assignment, after
    acquisition of the successor. -/
def move (w : Walk) (a : Ref) : Op H Ref := do
  let t ← retainIf R w.tail (← u3t R a)
  releaseIf R w.release a
  pure t

def truthText (v : Bool) := if v then ascii% "c3y" else ascii% "c3n"

def scanExit (w : Walk) (release : Bool) (a b : Ref) (v : Bool) : Op H Ref := do
  releaseIf R release a
  releaseIf R w.lose b
  pure (flag (v = true))

def scanBody (w : Walk) (slam : Slam H) (init stop result gain release : Bool) :
    Nat → Ref → Ref → Op H Ref
  | 0, _, _ => failure
  | k+1, a, site => do
    if 0 = a.val then scanExit R w release a site init else
      let i ← u3h R a
      let loz ← boolean (← slam site (← retainIf R gain i))
      if stop = loz then scanExit R w release a site result else
        scanBody w slam init stop result gain release k (← move R w a) site

theorem scan_body_eq (slam : Slam H) (stop : Bool) (k : Nat) (a b : Ref) :
    scanBody R walk slam (!stop) stop stop true true k a b = scanLoop R slam stop k a b := by
  induction k generalizing a with
  | zero => rfl
  | succ k ih => rw [scanBody, scanLoop]; simp only [ih]; rfl

structure LevyCode where
  walk : Walk
  init : Bool
  stop : Bool
  result : Bool
  gain : Bool
  release : Bool
  swap : Bool

def levyCode : LevyCode := ⟨walk, true, false, false, true, true, false⟩

def LevyCode.print (u : LevyCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n  u3_noun\n" ++
    ascii% "  u3qb_levy(u3_noun a,\n            u3_noun b)\n  {\n    u3_noun pro = " ++
    truthText u.init ++
    ascii% ";\n    c3_o loz_o;\n\n    if ( u3_nul != a ) {\n      u3j_site sit_u;\n      u3_noun  i, t;\n" ++
    ascii% "      u3j_gate_prep(&sit_u, " ++
    gainText u.walk.prep (ascii% "b") ++
    ascii% ");\n      " ++
    gainText u.walk.hold (ascii% "a") ++
    ascii% ";\n\n      do {\n        i = u3h(a);\n\n        loz_o = u3x_loob(u3j_gate_slam(&sit_u, " ++
    (gainText u.gain (ascii% "i")) ++
    ascii% "));\n        if ( " ++
    truthText u.stop ++
    ascii% " == loz_o ) {\n          pro = " ++
    truthText u.result ++
    ascii% ";\n          break;\n        }\n        \n        t = " ++
    gainText u.walk.tail (ascii% "u3t(a)") ++
    ascii% ";\n        " ++
    (if u.walk.release then ascii% "u3z(a)," else []) ++
    ascii% " a = t;\n      } while ( u3_nul != a );\n\n      " ++
    (if u.release then ascii% "u3z(a);" else []) ++
    ascii% "\n      " ++
    loseText u.walk.lose ++
    ascii% "\n    }\n\n    return pro;\n  }\n\n  u3_noun\n  u3wb_levy(u3_noun cor)\n  {\n    u3_noun a, b;\n\n" ++
    ascii% "    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n    return " ++
    ascii% "u3qb_levy" ++ pairText u.swap ++
    ascii% "\n  }\n"

def levyFile : Bytes := source% "b/levy.c"
set_option maxRecDepth 16000 in
theorem exact_levy : levyCode.print = levyFile := by rfl

def run_levy (u : LevyCode) (slam : Slam H) (fuel : Nat) (a b : Ref) : Op H Ref := do
  if 0 = a.val then pure (flag (u.init = true)) else
    let site ← retainIf R u.walk.prep b
    let _ ← retainIf R u.walk.hold a
    scanBody R u.walk slam u.init u.stop u.result u.gain u.release fuel a site

theorem levy_eq (slam : Slam H) (fuel : Nat) (a b : Ref) :
    run_levy R levyCode slam fuel a b = u3qb_levy R slam fuel a b := by
  have loop := scan_body_eq R slam false
  unfold run_levy u3qb_levy scan
  simp only [show levyCode.walk = walk from rfl, show levyCode.init = (!false) from rfl,
    show levyCode.stop = false from rfl, show levyCode.result = false from rfl,
    show levyCode.gain = true from rfl, show levyCode.release = true from rfl, loop]
  rfl

def entry_levy (u : LevyCode) (slam : Slam H) (fuel : Nat) (cor : Ref) : Op H Ref := do
  let a ← u3h R (← u3h R (← u3t R cor))
  let b ← u3t R (← u3h R (← u3t R cor))
  invoke u.swap (run_levy R u slam fuel) a b

theorem levy_entry_eq (slam : Slam H) (fuel : Nat) (cor : Ref) :
    entry_levy R levyCode slam fuel cor = u3wb_levy R slam fuel cor := by
  simp only [entry_levy, u3wb_levy, show levyCode.swap = false from rfl, invoke, levy_eq] <;> rfl

theorem levy_correct {H : Type} {R : Runtime H} {slam : Slam H} {b a : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {p : Noun → Bool} (D : DeferredLaws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b) (input : Spine a xs)
  (spec : OnList R slam b xs (truth ∘ p)) (ctx : Noun) :
    levyCode.print = levyFile ∧
    Equivalent R s (run_levy R levyCode slam (xs.length + 1) a b) rs (Battery.levy ◃ (list xs ◃ b.val) ◃ ctx) Battery.levy := by
  rw [levy_eq]
  exact ⟨exact_levy, Jets.levy D own ha hb input spec ctx⟩

theorem levy_entry_correct {H : Type} {R : Runtime H} {slam : Slam H} {cor a b : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {p : Noun → Bool} {ctx : Noun} (D : DeferredLaws R) (own : Own R s rs) (live : Live rs cor)
  (args : Entry.Arguments cor a b) (input : Spine a xs) (core : cor.val = Battery.levy ◃ (list xs ◃ b.val) ◃ ctx)
  (spec : OnList R slam b xs (truth ∘ p)) :
    levyCode.print = levyFile ∧
    Equivalent R s (entry_levy R levyCode slam (xs.length + 1) cor) rs cor.val Battery.levy := by
  rw [levy_entry_eq]
  exact ⟨exact_levy, Jets.Entry.levy D own live args input core spec⟩

structure LienCode where
  walk : Walk
  init : Bool
  stop : Bool
  result : Bool
  gain : Bool
  release : Bool
  swap : Bool

def lienCode : LienCode := ⟨walk, false, true, true, true, true, false⟩

def LienCode.print (u : LienCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n  u3_noun\n" ++
    ascii% "  u3qb_lien(u3_noun a,\n            u3_noun b)\n  {\n    u3_noun pro = " ++
    truthText u.init ++
    ascii% ";\n    c3_o loz_o;\n\n    if ( u3_nul != a ) {\n      u3j_site sit_u;\n      u3_noun  i, t;\n" ++
    ascii% "      u3j_gate_prep(&sit_u, " ++
    gainText u.walk.prep (ascii% "b") ++
    ascii% ");\n      " ++
    gainText u.walk.hold (ascii% "a") ++
    ascii% ";\n\n      do {\n        i = u3h(a);\n\n        loz_o = u3x_loob(u3j_gate_slam(&sit_u, " ++
    (gainText u.gain (ascii% "i")) ++
    ascii% "));\n        if ( " ++
    truthText u.stop ++
    ascii% " == loz_o ) {\n          pro = " ++
    truthText u.result ++
    ascii% ";\n          break;\n        }\n        \n        t = " ++
    gainText u.walk.tail (ascii% "u3t(a)") ++
    ascii% ";\n        " ++
    (if u.walk.release then ascii% "u3z(a)," else []) ++
    ascii% " a = t;\n      } while ( u3_nul != a );\n      \n      " ++
    (if u.release then ascii% "u3z(a);" else []) ++
    ascii% "\n      " ++
    loseText u.walk.lose ++
    ascii% "\n    }\n\n    return pro;\n  }\n\n  u3_noun\n  u3wb_lien(u3_noun cor)\n  {\n    u3_noun a, b;\n\n" ++
    ascii% "    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n    return " ++
    ascii% "u3qb_lien" ++ pairText u.swap ++
    ascii% "\n  }\n"

def lienFile : Bytes := source% "b/lien.c"
set_option maxRecDepth 16000 in
theorem exact_lien : lienCode.print = lienFile := by rfl

def run_lien (u : LienCode) (slam : Slam H) (fuel : Nat) (a b : Ref) : Op H Ref := do
  if 0 = a.val then pure (flag (u.init = true)) else
    let site ← retainIf R u.walk.prep b
    let _ ← retainIf R u.walk.hold a
    scanBody R u.walk slam u.init u.stop u.result u.gain u.release fuel a site

theorem lien_eq (slam : Slam H) (fuel : Nat) (a b : Ref) :
    run_lien R lienCode slam fuel a b = u3qb_lien R slam fuel a b := by
  have loop := scan_body_eq R slam true
  unfold run_lien u3qb_lien scan
  simp only [show lienCode.walk = walk from rfl, show lienCode.init = (!true) from rfl,
    show lienCode.stop = true from rfl, show lienCode.result = true from rfl,
    show lienCode.gain = true from rfl, show lienCode.release = true from rfl, loop]
  rfl

def entry_lien (u : LienCode) (slam : Slam H) (fuel : Nat) (cor : Ref) : Op H Ref := do
  let a ← u3h R (← u3h R (← u3t R cor))
  let b ← u3t R (← u3h R (← u3t R cor))
  invoke u.swap (run_lien R u slam fuel) a b

theorem lien_entry_eq (slam : Slam H) (fuel : Nat) (cor : Ref) :
    entry_lien R lienCode slam fuel cor = u3wb_lien R slam fuel cor := by
  simp only [entry_lien, u3wb_lien, show lienCode.swap = false from rfl, invoke, lien_eq] <;> rfl

theorem lien_correct {H : Type} {R : Runtime H} {slam : Slam H} {b a : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {p : Noun → Bool} (D : DeferredLaws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b) (input : Spine a xs)
  (spec : OnList R slam b xs (truth ∘ p)) (ctx : Noun) :
    lienCode.print = lienFile ∧
    Equivalent R s (run_lien R lienCode slam (xs.length + 1) a b) rs (Battery.lien ◃ (list xs ◃ b.val) ◃ ctx) Battery.lien := by
  rw [lien_eq]
  exact ⟨exact_lien, Jets.lien D own ha hb input spec ctx⟩

theorem lien_entry_correct {H : Type} {R : Runtime H} {slam : Slam H} {cor a b : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {p : Noun → Bool} {ctx : Noun} (D : DeferredLaws R) (own : Own R s rs) (live : Live rs cor)
  (args : Entry.Arguments cor a b) (input : Spine a xs) (core : cor.val = Battery.lien ◃ (list xs ◃ b.val) ◃ ctx)
  (spec : OnList R slam b xs (truth ∘ p)) :
    lienCode.print = lienFile ∧
    Equivalent R s (entry_lien R lienCode slam (xs.length + 1) cor) rs cor.val Battery.lien := by
  rw [lien_entry_eq]
  exact ⟨exact_lien, Jets.Entry.lien D own live args input core spec⟩

structure RollCode where
  walk : Walk
  seed : Bool
  gain : Bool
  swap : Bool

def rollCode : RollCode := ⟨walk, true, true, false⟩

def RollCode.print (u : RollCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n  u3_noun\n" ++
    ascii% "  u3qb_roll(u3_noun a,\n            u3_noun b)\n  {\n    u3_noun pro = " ++
    (gainText u.seed (ascii% "u3x_at(u3x_sam_3, b)")) ++
    ascii% ";\n\n    if ( u3_nul != a ) {\n      u3j_site sit_u;\n      u3_noun  i, t;\n" ++
    ascii% "      u3j_gate_prep(&sit_u, " ++
    gainText u.walk.prep (ascii% "b") ++
    ascii% ");\n      " ++
    gainText u.walk.hold (ascii% "a") ++
    ascii% ";\n\n      do {\n        i = u3h(a);\n\n        pro = u3j_gate_slam(&sit_u, u3nc(" ++
    (gainText u.gain (ascii% "i")) ++
    ascii% ", pro));\n        \n        t = " ++
    gainText u.walk.tail (ascii% "u3t(a)") ++
    ascii% ";\n        " ++
    (if u.walk.release then ascii% "u3z(a)," else []) ++
    ascii% " a = t;\n      } while ( u3_nul != a );\n      " ++
    loseText u.walk.lose ++
    ascii% "\n    }\n\n    return pro;\n  }\n  u3_noun\n  u3wb_roll(u3_noun cor)\n  {\n    u3_noun a, b;\n\n" ++
    ascii% "    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n    return " ++
    ascii% "u3qb_roll" ++ pairText u.swap ++
    ascii% "\n  }\n\n"

def rollFile : Bytes := source% "b/roll.c"
set_option maxRecDepth 16000 in
theorem exact_roll : rollCode.print = rollFile := by rfl

def foldLoop (u : RollCode) (slam : Slam H) : Nat → Ref → Ref → Ref → Op H Ref
  | 0, _, _, _ => failure
  | k+1, a, site, pro => do
    if 0 = a.val then
      releaseIf R u.walk.lose site
      pure pro
    else
      let i ← u3h R a
      let pro ← slam site (← consM R (retainIf R u.gain i) (pure pro))
      foldLoop u slam k (← move R u.walk a) site pro

def run_roll (u : RollCode) (slam : Slam H) (fuel : Nat) (a b : Ref) : Op H Ref := do
  let pro ← (do retainIf R u.seed (← u3t R (← sample R b)))
  if 0 = a.val then pure pro else
    let site ← retainIf R u.walk.prep b
    let _ ← retainIf R u.walk.hold a
    foldLoop R u slam fuel a site pro

theorem roll_eq (slam : Slam H) (fuel : Nat) (a b : Ref) :
    run_roll R rollCode slam fuel a b = u3qb_roll R slam fuel a b := by
  have loop (k : Nat) (x site pro : Ref) :
      foldLoop R rollCode slam k x site pro = rollLoop R slam k x site pro := by
    induction k generalizing x pro with
    | zero => rfl
    | succ k ih => rw [foldLoop, rollLoop]; simp only [ih]; rfl
  simp only [run_roll, u3qb_roll, rollList, loop]
  rfl

def entry_roll (u : RollCode) (slam : Slam H) (fuel : Nat) (cor : Ref) : Op H Ref := do
  let a ← u3h R (← u3h R (← u3t R cor))
  let b ← u3t R (← u3h R (← u3t R cor))
  invoke u.swap (run_roll R u slam fuel) a b

theorem roll_entry_eq (slam : Slam H) (fuel : Nat) (cor : Ref) :
    entry_roll R rollCode slam fuel cor = u3wb_roll R slam fuel cor := by
  simp only [entry_roll, u3wb_roll, show rollCode.swap = false from rfl, invoke, roll_eq] <;> rfl

theorem roll_correct {H : Type} {R : Runtime H} {slam : Slam H} {a b : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {f : Noun → Noun → Noun} {bat old start env : Noun} (D : DeferredLaws R) (own : Own R s rs) (ha : Live rs a)
  (hb : Live rs b) (input : Spine a xs) (shape : b.val = bat ◃ (old ◃ start) ◃ env) (spec : FoldSteps R slam b xs f)
  (ctx : Noun) :
    rollCode.print = rollFile ∧
    Equivalent R s (run_roll R rollCode slam (xs.length + 1) a b) rs (Battery.roll ◃ (list xs ◃ b.val) ◃ ctx) Battery.roll := by
  rw [roll_eq]
  exact ⟨exact_roll, Jets.roll D own ha hb input shape spec ctx⟩

theorem roll_entry_correct {H : Type} {R : Runtime H} {slam : Slam H} {a b : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {f : Noun → Noun → Noun} {bat old start env ctx : Noun} {cor : Ref} (D : DeferredLaws R) (own : Own R s rs)
  (live : Live rs cor) (args : Entry.Arguments cor a b) (input : Spine a xs) (shape : b.val = bat ◃ (old ◃ start) ◃ env)
  (spec : FoldSteps R slam b xs f) (core : cor.val = Battery.roll ◃ (list xs ◃ b.val) ◃ ctx) :
    rollCode.print = rollFile ∧
    Equivalent R s (entry_roll R rollCode slam (xs.length + 1) cor) rs cor.val Battery.roll := by
  rw [roll_entry_eq]
  exact ⟨exact_roll, Jets.Entry.roll D own live args input shape spec core⟩

structure ReelCode where
  seed : Bool
  gain : Bool
  prep : Bool
  lose : Bool
  flip : Bool
  swap : Bool

def reelCode : ReelCode := ⟨true, true, true, true, false, false⟩

def ReelCode.print (u : ReelCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n  u3_noun\n" ++
    ascii% "  u3qb_reel(u3_noun a,\n            u3_noun b)\n  {\n    u3_noun pro = " ++
    (gainText u.seed (ascii% "u3x_at(u3x_sam_3, b)")) ++
    ascii% ";\n\n    if ( u3_nul != a ) {\n      u3a_pile pil_u;\n      u3j_site sit_u;\n" ++
    ascii% "      u3_noun*   top;\n      u3_noun   i, t = a;\n\n" ++
    ascii% "      u3a_pile_prep(&pil_u, sizeof(u3_noun), alignof(u3_noun));\n\n" ++
    ascii% "      //  push list onto road stack\n      //\n      do {\n        u3x_cell(t, &i, &t);\n" ++
    ascii% "        top  = u3a_push(&pil_u);\n        *top = " ++
    (gainText u.gain (ascii% "i")) ++
    ascii% ";\n      } while ( u3_nul != t );\n\n      u3j_gate_prep(&sit_u, " ++
    (gainText u.prep (ascii% "b")) ++
    ascii% ");\n\n      while ( c3n == u3a_pile_done(&pil_u) ) {\n        pro = u3j_gate_slam(&sit_u, " ++
    (if u.flip then ascii% "u3nc(pro, *top)" else ascii% "u3nc(*top, pro)") ++
    ascii% ");\n        top = u3a_pop(&pil_u);\n      }\n\n      " ++
    loseText u.lose ++
    ascii% "\n    }\n\n    return pro;\n  }\n  u3_noun\n  u3wb_reel(u3_noun cor)\n  {\n    u3_noun a, b;\n\n" ++
    ascii% "    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n    return " ++
    ascii% "u3qb_reel" ++ pairText u.swap ++
    ascii% "\n  }\n"

def reelFile : Bytes := source% "b/reel.c"
set_option maxRecDepth 16000 in
theorem exact_reel : reelCode.print = reelFile := by rfl

/-- A typed road pile. Only initialized entries can be dereferenced.
    The top reference transfers into the sample before the pop. -/
def pushLoop (u : ReelCode) : Nat → Ref → List Ref → Op H (List Ref)
  | 0, _, _ => failure
  | k+1, t, stack => do
    if 0 = t.val then pure stack else
      let (i,t) ← u3x_cell R t
      let top ← retainIf R u.gain i
      pushLoop u k t (top :: stack)

def popLoop (u : ReelCode) (slam : Slam H) (site : Ref) : List Ref → Ref → Op H Ref
  | [], pro => do
    releaseIf R u.lose site
    pure pro
  | top :: stack, pro => do
    let pro ← slam site (← if u.flip then R.u3nc pro top else R.u3nc top pro)
    popLoop u slam site stack pro

def run_reel (u : ReelCode) (slam : Slam H) (fuel : Nat) (a b : Ref) : Op H Ref := do
  let pro ← (do retainIf R u.seed (← u3t R (← sample R b)))
  if 0 = a.val then pure pro else
    let pile ← pushLoop R u fuel a []
    let site ← retainIf R u.prep b
    popLoop R u slam site pile pro

theorem reel_eq (slam : Slam H) (fuel : Nat) (a b : Ref) :
    run_reel R reelCode slam fuel a b = u3qb_reel R slam fuel a b := by
  have push (k : Nat) (t : Ref) (p : List Ref) :
      pushLoop R reelCode k t p = pilePush R k t p := by
    induction k generalizing t p with
    | zero => rfl
    | succ k ih => rw [pushLoop, pilePush]; simp only [ih]; rfl
  have pop (site : Ref) (p : List Ref) (v : Ref) :
      popLoop R reelCode slam site p v = pilePop R slam site p v := by
    induction p generalizing v with
    | nil => rfl
    | cons i p ih => rw [popLoop, pilePop]; simp only [ih]; rfl
  simp only [run_reel, u3qb_reel, reelList, push, pop]
  rfl

def entry_reel (u : ReelCode) (slam : Slam H) (fuel : Nat) (cor : Ref) : Op H Ref := do
  let a ← u3h R (← u3h R (← u3t R cor))
  let b ← u3t R (← u3h R (← u3t R cor))
  invoke u.swap (run_reel R u slam fuel) a b

theorem reel_entry_eq (slam : Slam H) (fuel : Nat) (cor : Ref) :
    entry_reel R reelCode slam fuel cor = u3wb_reel R slam fuel cor := by
  simp only [entry_reel, u3wb_reel, show reelCode.swap = false from rfl, invoke, reel_eq] <;> rfl

theorem reel_correct {H : Type} {R : Runtime H} {slam : Slam H} {a b : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {f : Noun → Noun → Noun} {bat old start env : Noun} (D : DeferredLaws R) (own : Own R s rs) (ha : Live rs a)
  (hb : Live rs b) (input : Spine a xs) (shape : b.val = bat ◃ (old ◃ start) ◃ env) (spec : FoldSteps R slam b xs f)
  (ctx : Noun) :
    reelCode.print = reelFile ∧
    Equivalent R s (run_reel R reelCode slam (xs.length + 1) a b) rs (Battery.reel ◃ (list xs ◃ b.val) ◃ ctx) Battery.reel := by
  rw [reel_eq]
  exact ⟨exact_reel, Jets.reel D own ha hb input shape spec ctx⟩

theorem reel_entry_correct {H : Type} {R : Runtime H} {slam : Slam H} {a b : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {f : Noun → Noun → Noun} {bat old start env ctx : Noun} {cor : Ref} (D : DeferredLaws R) (own : Own R s rs)
  (live : Live rs cor) (args : Entry.Arguments cor a b) (input : Spine a xs) (shape : b.val = bat ◃ (old ◃ start) ◃ env)
  (spec : FoldSteps R slam b xs f) (core : cor.val = Battery.reel ◃ (list xs ◃ b.val) ◃ ctx) :
    reelCode.print = reelFile ∧
    Equivalent R s (entry_reel R reelCode slam (xs.length + 1) cor) rs cor.val Battery.reel := by
  rw [reel_entry_eq]
  exact ⟨exact_reel, Jets.Entry.reel D own live args input shape spec core⟩

end Jets.Fragment.Lists
