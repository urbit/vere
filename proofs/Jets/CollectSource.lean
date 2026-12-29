import Jets.GateSource
import Jets.Transform
import Jets.Skid
import Jets.Spin

namespace Jets.Fragment.Lists
open C
variable {H : Type} (R : Runtime H)

def mapEnd (p : Draft) (l : Slot) : Op H Ref := do
  let p ← store p l nul
  publish R p

def collectLoop (w : Walk) (emit : Emit H) : Nat → Ref → Ref → Draft → Slot → Op H Ref
  | 0, _, _, _, _ => failure
  | k+1, a, site, p, l => do
    if 0 = a.val then
      releaseIf R w.lose site
      mapEnd R p l
    else
      let i ← u3h R a
      let (p,l) ← emit i site p l
      collectLoop w emit k (← move R w a) site p l

def collect (w : Walk) (emit : Emit H) (k : Nat) (a b : Ref) : Op H Ref := do
  if 0 = a.val then mapEnd R (.gap []) .pro else
    let site ← retainIf R w.prep b
    let _ ← retainIf R w.hold a
    collectLoop R w emit k a site (.gap []) .pro

theorem collect_eq (emit : Emit H) (k : Nat) (a b : Ref) :
    collect R walk emit k a b = buildList R emit k a b := by
  have step (n : Nat) (x site : Ref) (p : Draft) (l : Slot) :
      collectLoop R walk emit n x site p l = mapLoop R emit n x site p l := by
    induction n generalizing x p l with
    | zero => rfl
    | succ n ih => rw [collectLoop, mapLoop]; simp only [ih]; rfl
  simp only [collect, buildList, step]
  rfl

def filterStep (slam : Slam H) (hold gain keep tail drop : Bool) : Emit H := fun x site p l => do
  let i ← retainIf R hold (← retainIf R gain x)
  let yes ← boolean (← slam site i)
  if yes = keep then
    let (p,h,t) ← defcons R p l
    let p ← store p h i
    pure (p,selectSlot tail h t)
  else
    releaseIf R drop i
    pure (p,l)

structure TurnCode where
  walk : Walk
  gain : Bool
  tail : Bool
  swap : Bool

def turnCode : TurnCode := ⟨walk, true, true, false⟩

def TurnCode.print (u : TurnCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nu3_noun\n" ++
    ascii% "u3qb_turn(u3_noun a, u3_noun b)\n{\n  u3_noun  pro;\n  u3_noun* lit = &pro;\n\n" ++
    ascii% "  if ( u3_nul != a ) {\n    u3_noun*   hed;\n    u3_noun*   tel;\n    u3_noun   i, t;\n" ++
    ascii% "    u3j_site sit_u;\n\n    u3j_gate_prep(&sit_u, " ++
    gainText u.walk.prep (ascii% "b") ++
    ascii% ");\n    " ++
    gainText u.walk.hold (ascii% "a") ++
    ascii% ";\n\n    do {\n      i = u3h(a);\n\n      *lit = u3i_defcons(&hed, &tel);\n" ++
    ascii% "      *hed = u3j_gate_slam(&sit_u, " ++
    (gainText u.gain (ascii% "i")) ++
    ascii% ");\n      " ++
    ascii% "lit  = " ++ cursorText u.tail ++ ascii% ";" ++
    ascii% "\n\n      t = " ++
    gainText u.walk.tail (ascii% "u3t(a)") ++
    ascii% ";\n      " ++
    (if u.walk.release then ascii% "u3z(a)," else []) ++
    ascii% " a = t;\n    }\n    while ( u3_nul != a );\n\n    " ++
    loseText u.walk.lose ++
    ascii% "\n  }\n\n  *lit = u3_nul;\n\n  return pro;\n}\n\nu3_noun\nu3wb_turn(u3_noun cor)\n{\n  u3_noun a, b;\n" ++
    ascii% "  u3x_mean(cor, {u3x_sam_2, &a}, {u3x_sam_3, &b});\n  return " ++
    ascii% "u3qb_turn" ++ pairText u.swap ++
    ascii% "\n}\n"

def turnFile : Bytes := source% "b/turn.c"
set_option maxRecDepth 16000 in
theorem exact_turn : turnCode.print = turnFile := by rfl

def run_turn (u : TurnCode) (slam : Slam H) (fuel : Nat) (a b : Ref) : Op H Ref := do
  collect R u.walk (fun i site p l => do
    let (p,h,t) ← defcons R p l
    let p ← store p h (← slam site (← retainIf R u.gain i))
    pure (p,selectSlot u.tail h t)) fuel a b

theorem turn_eq (slam : Slam H) (fuel : Nat) (a b : Ref) :
    run_turn R turnCode slam fuel a b = u3qb_turn R slam fuel a b := by
  unfold run_turn
  rw [show turnCode.walk = walk from rfl, collect_eq]
  rfl

def entry_turn (u : TurnCode) (slam : Slam H) (fuel : Nat) (cor : Ref) : Op H Ref := do
  let (a, b) ← u3x_cell R (← sample R cor)
  invoke u.swap (run_turn R u slam fuel) a b

theorem turn_entry_eq (slam : Slam H) (fuel : Nat) (cor : Ref) :
    entry_turn R turnCode slam fuel cor = u3wb_turn R slam fuel cor := by
  simp only [entry_turn, u3wb_turn, show turnCode.swap = false from rfl, invoke, turn_eq] <;> rfl

theorem turn_correct {H : Type} {R : Runtime H} {slam : Slam H} {s : H} {a b : Ref} {rs : List Ref} {xs : List Noun}
  {g : Noun → Noun} {ctx : Noun} (D : DeferredLaws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
  (input : Spine a xs) (spec : OnList R slam b xs g) (h : Nock.slot 1564411 ctx = some Battery.mkHomo) :
    turnCode.print = turnFile ∧
    Equivalent R s (run_turn R turnCode slam (xs.length + 1) a b) rs (Battery.turn ◃ (list xs ◃ b.val) ◃ ctx) Battery.turn := by
  rw [turn_eq]
  exact ⟨exact_turn, Jets.turn D own ha hb input spec h⟩

theorem turn_entry_correct {H : Type} {R : Runtime H} {slam : Slam H} {cor a b : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {ctx : Noun} (D : DeferredLaws R) (own : Own R s rs) (live : Live rs cor) (args : Entry.Arguments cor a b)
  (input : Spine a xs) {f : Noun → Noun} (core : cor.val = Battery.turn ◃ (list xs ◃ b.val) ◃ ctx)
  (spec : OnList R slam b xs f) (h : Nock.slot 1564411 ctx = some Battery.mkHomo) :
    turnCode.print = turnFile ∧
    Equivalent R s (entry_turn R turnCode slam (xs.length + 1) cor) rs cor.val Battery.turn := by
  rw [turn_entry_eq]
  exact ⟨exact_turn, Jets.Entry.turn D own live args input core spec h⟩

def branches (keep tail drop : Bool) : Bytes :=
  let push := ascii% "*lit = u3i_defcons(&hed, &tel);\n        *hed = i;\n        lit  = " ++
    cursorText tail ++ ascii% ";"
  let skip := if drop then ascii% "u3z(i);" else []
  (if keep then push else skip) ++ ascii% "\n      }\n      else {\n        " ++
    (if keep then skip else push)

structure SkimCode where
  walk : Walk
  hold : Bool
  gain : Bool
  keep : Bool
  tail : Bool
  drop : Bool
  swap : Bool

def skimCode : SkimCode := ⟨walk, true, true, true, true, true, false⟩

def SkimCode.print (u : SkimCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nu3_noun\n" ++
    ascii% "u3qb_skim(u3_noun a, u3_noun b)\n{\n  u3_noun  pro;\n  u3_noun* lit = &pro;\n\n" ++
    ascii% "  if ( u3_nul != a) {\n    u3_noun   i, t;\n    u3_noun*   hed;\n    u3_noun*   tel;\n" ++
    ascii% "    u3j_site sit_u;\n    u3j_gate_prep(&sit_u, " ++
    gainText u.walk.prep (ascii% "b") ++
    ascii% ");\n    " ++
    gainText u.walk.hold (ascii% "a") ++
    ascii% ";\n\n    do {\n      i = " ++
    gainText u.hold (gainText u.gain (ascii% "u3h(a)")) ++
    ascii% ";\n\n      if ( c3y == u3x_loob(u3j_gate_slam(&sit_u, i)) ) {\n        " ++
    branches u.keep u.tail u.drop ++
    ascii% "\n      }\n      \n      t = " ++
    gainText u.walk.tail (ascii% "u3t(a)") ++
    ascii% ";\n      " ++
    (if u.walk.release then ascii% "u3z(a)," else []) ++
    ascii% " a = t;\n    }\n    while ( u3_nul != a );\n\n    " ++
    loseText u.walk.lose ++
    ascii% "\n  }\n\n  *lit = u3_nul;\n\n  return pro;\n}\n\nu3_noun\nu3wb_skim(u3_noun cor)\n{\n  u3_noun a, b;\n" ++
    ascii% "  u3x_mean(cor, {u3x_sam_2, &a}, {u3x_sam_3, &b});\n  return " ++
    ascii% "u3qb_skim" ++ pairText u.swap ++
    ascii% "\n}\n"

def skimFile : Bytes := source% "b/skim.c"
set_option maxRecDepth 16000 in
theorem exact_skim : skimCode.print = skimFile := by rfl

def run_skim (u : SkimCode) (slam : Slam H) (fuel : Nat) (a b : Ref) : Op H Ref := do
  collect R u.walk (filterStep R slam u.hold u.gain u.keep u.tail u.drop) fuel a b

theorem skim_eq (slam : Slam H) (fuel : Nat) (a b : Ref) :
    run_skim R skimCode slam fuel a b = u3qb_skim R slam fuel a b := by
  unfold run_skim
  rw [show skimCode.walk = walk from rfl, collect_eq]
  rfl

def entry_skim (u : SkimCode) (slam : Slam H) (fuel : Nat) (cor : Ref) : Op H Ref := do
  let (a, b) ← u3x_cell R (← sample R cor)
  invoke u.swap (run_skim R u slam fuel) a b

theorem skim_entry_eq (slam : Slam H) (fuel : Nat) (cor : Ref) :
    entry_skim R skimCode slam fuel cor = u3wb_skim R slam fuel cor := by
  simp only [entry_skim, u3wb_skim, show skimCode.swap = false from rfl, invoke, skim_eq] <;> rfl

theorem skim_correct {H : Type} {R : Runtime H} {slam : Slam H} {s : H} {a b : Ref} {rs : List Ref} {xs : List Noun}
  {p : Noun → Bool} (D : DeferredLaws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b) (input : Spine a xs)
  (spec : OnList R slam b xs (truth ∘ p)) (ctx : Noun) :
    skimCode.print = skimFile ∧
    Equivalent R s (run_skim R skimCode slam (xs.length + 1) a b) rs (Battery.skim ◃ (list xs ◃ b.val) ◃ ctx) Battery.skim := by
  rw [skim_eq]
  exact ⟨exact_skim, Jets.skim D own ha hb input spec ctx⟩

theorem skim_entry_correct {H : Type} {R : Runtime H} {slam : Slam H} {cor a b : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {p : Noun → Bool} {ctx : Noun} (D : DeferredLaws R) (own : Own R s rs) (live : Live rs cor)
  (args : Entry.Arguments cor a b) (input : Spine a xs) (core : cor.val = Battery.skim ◃ (list xs ◃ b.val) ◃ ctx)
  (spec : OnList R slam b xs (truth ∘ p)) :
    skimCode.print = skimFile ∧
    Equivalent R s (entry_skim R skimCode slam (xs.length + 1) cor) rs cor.val Battery.skim := by
  rw [skim_entry_eq]
  exact ⟨exact_skim, Jets.Entry.skim D own live args input core spec⟩

structure SkipCode where
  walk : Walk
  hold : Bool
  gain : Bool
  keep : Bool
  tail : Bool
  drop : Bool
  swap : Bool

def skipCode : SkipCode := ⟨walk, true, true, false, true, true, false⟩

def SkipCode.print (u : SkipCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nu3_noun\n" ++
    ascii% "u3qb_skip(u3_noun a, u3_noun b)\n{\n  u3_noun  pro;\n  u3_noun* lit = &pro;\n\n" ++
    ascii% "  if ( u3_nul != a) {\n    u3_noun   i, t;\n    u3_noun*   hed;\n    u3_noun*   tel;\n" ++
    ascii% "    u3j_site sit_u;\n    u3j_gate_prep(&sit_u, " ++
    gainText u.walk.prep (ascii% "b") ++
    ascii% ");\n    " ++
    gainText u.walk.hold (ascii% "a") ++
    ascii% ";\n\n    do {\n      i = " ++
    gainText u.hold (gainText u.gain (ascii% "u3h(a)")) ++
    ascii% ";\n\n      if ( c3y == u3x_loob(u3j_gate_slam(&sit_u, i)) ) {\n        " ++
    branches u.keep u.tail u.drop ++
    ascii% "\n      }\n      \n      t = " ++
    gainText u.walk.tail (ascii% "u3t(a)") ++
    ascii% ";\n      " ++
    (if u.walk.release then ascii% "u3z(a)," else []) ++
    ascii% " a = t;\n    }\n    while ( u3_nul != a );\n\n    " ++
    loseText u.walk.lose ++
    ascii% "\n  }\n\n  *lit = u3_nul;\n\n  return pro;\n}\n\nu3_noun\nu3wb_skip(u3_noun cor)\n{\n  u3_noun a, b;\n" ++
    ascii% "  u3x_mean(cor, {u3x_sam_2, &a}, {u3x_sam_3, &b});\n  return " ++
    ascii% "u3qb_skip" ++ pairText u.swap ++
    ascii% "\n}\n"

def skipFile : Bytes := source% "b/skip.c"
set_option maxRecDepth 16000 in
theorem exact_skip : skipCode.print = skipFile := by rfl

def run_skip (u : SkipCode) (slam : Slam H) (fuel : Nat) (a b : Ref) : Op H Ref := do
  collect R u.walk (filterStep R slam u.hold u.gain u.keep u.tail u.drop) fuel a b

theorem skip_eq (slam : Slam H) (fuel : Nat) (a b : Ref) :
    run_skip R skipCode slam fuel a b = u3qb_skip R slam fuel a b := by
  unfold run_skip
  rw [show skipCode.walk = walk from rfl, collect_eq]
  rfl

def entry_skip (u : SkipCode) (slam : Slam H) (fuel : Nat) (cor : Ref) : Op H Ref := do
  let (a, b) ← u3x_cell R (← sample R cor)
  invoke u.swap (run_skip R u slam fuel) a b

theorem skip_entry_eq (slam : Slam H) (fuel : Nat) (cor : Ref) :
    entry_skip R skipCode slam fuel cor = u3wb_skip R slam fuel cor := by
  simp only [entry_skip, u3wb_skip, show skipCode.swap = false from rfl, invoke, skip_eq] <;> rfl

theorem skip_correct {H : Type} {R : Runtime H} {slam : Slam H} {s : H} {a b : Ref} {rs : List Ref} {xs : List Noun}
  {p : Noun → Bool} (D : DeferredLaws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b) (input : Spine a xs)
  (spec : OnList R slam b xs (truth ∘ p)) (ctx : Noun) :
    skipCode.print = skipFile ∧
    Equivalent R s (run_skip R skipCode slam (xs.length + 1) a b) rs (Battery.skip ◃ (list xs ◃ b.val) ◃ ctx) Battery.skip := by
  rw [skip_eq]
  exact ⟨exact_skip, Jets.skip D own ha hb input spec ctx⟩

theorem skip_entry_correct {H : Type} {R : Runtime H} {slam : Slam H} {cor a b : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {p : Noun → Bool} {ctx : Noun} (D : DeferredLaws R) (own : Own R s rs) (live : Live rs cor)
  (args : Entry.Arguments cor a b) (input : Spine a xs) (core : cor.val = Battery.skip ◃ (list xs ◃ b.val) ◃ ctx)
  (spec : OnList R slam b xs (truth ∘ p)) :
    skipCode.print = skipFile ∧
    Equivalent R s (entry_skip R skipCode slam (xs.length + 1) cor) rs cor.val Battery.skip := by
  rw [skip_entry_eq]
  exact ⟨exact_skip, Jets.Entry.skip D own live args input core spec⟩

structure MurnCode where
  walk : Walk
  gain : Bool
  payload : Bool
  tail : Bool
  release : Bool
  swap : Bool

def murnCode : MurnCode := ⟨walk, true, true, true, true, false⟩

def MurnCode.print (u : MurnCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nu3_noun\n" ++
    ascii% "u3qb_murn(u3_noun a, u3_noun b)\n{\n  u3_noun  pro;\n  u3_noun* lit = &pro;\n\n" ++
    ascii% "  if ( u3_nul != a ) {\n    u3_noun*   hed;\n    u3_noun*   tel;\n    u3_noun res, i, t;\n" ++
    ascii% "    u3j_site sit_u;\n\n    u3j_gate_prep(&sit_u, " ++
    gainText u.walk.prep (ascii% "b") ++
    ascii% ");\n    " ++
    gainText u.walk.hold (ascii% "a") ++
    ascii% ";\n\n    do {\n      i = u3h(a);\n\n      res = u3j_gate_slam(&sit_u, " ++
    (gainText u.gain (ascii% "i")) ++
    ascii% ");\n\n      if ( u3_nul != res ) {\n        *lit = u3i_defcons(&hed, &tel);\n        *hed = " ++
    (gainText u.payload (ascii% "u3t(res)")) ++
    ascii% ";\n        " ++
    ascii% "lit  = " ++ cursorText u.tail ++ ascii% ";" ++
    ascii% "\n        " ++
    (if u.release then ascii% "u3z(res);" else []) ++
    ascii% "\n      }\n      \n      t = " ++
    gainText u.walk.tail (ascii% "u3t(a)") ++
    ascii% ";\n      " ++
    (if u.walk.release then ascii% "u3z(a)," else []) ++
    ascii% " a = t;\n    }\n    while ( u3_nul != a );\n\n    " ++
    loseText u.walk.lose ++
    ascii% "\n  }\n\n  *lit = u3_nul;\n\n  return pro;\n}\n\nu3_noun\nu3wb_murn(u3_noun cor)\n{\n  u3_noun a, b;\n" ++
    ascii% "  u3x_mean(cor, {u3x_sam_2, &a}, {u3x_sam_3, &b});\n  return " ++
    ascii% "u3qb_murn" ++ pairText u.swap ++
    ascii% "\n}\n"

def murnFile : Bytes := source% "b/murn.c"
set_option maxRecDepth 16000 in
theorem exact_murn : murnCode.print = murnFile := by rfl

def run_murn (u : MurnCode) (slam : Slam H) (fuel : Nat) (a b : Ref) : Op H Ref := do
  collect R u.walk (fun i site p l => do
    let res ← slam site (← retainIf R u.gain i)
    if 0 ≠ res.val then
      let (p,h,t) ← defcons R p l
      let p ← store p h (← retainIf R u.payload (← u3t R res))
      releaseIf R u.release res
      pure (p,selectSlot u.tail h t)
    else pure (p,l)) fuel a b

theorem murn_eq (slam : Slam H) (fuel : Nat) (a b : Ref) :
    run_murn R murnCode slam fuel a b = u3qb_murn R slam fuel a b := by
  unfold run_murn
  rw [show murnCode.walk = walk from rfl, collect_eq]
  rfl

def entry_murn (u : MurnCode) (slam : Slam H) (fuel : Nat) (cor : Ref) : Op H Ref := do
  let (a, b) ← u3x_cell R (← sample R cor)
  invoke u.swap (run_murn R u slam fuel) a b

theorem murn_entry_eq (slam : Slam H) (fuel : Nat) (cor : Ref) :
    entry_murn R murnCode slam fuel cor = u3wb_murn R slam fuel cor := by
  simp only [entry_murn, u3wb_murn, show murnCode.swap = false from rfl, invoke, murn_eq] <;> rfl

theorem murn_correct {H : Type} {R : Runtime H} {slam : Slam H} {s : H} {a b : Ref} {rs : List Ref} {xs : List Noun}
  {f : Noun → Option Noun} {ctx : Noun} (D : DeferredLaws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
  (input : Spine a xs) (spec : OnList R slam b xs (unitNoun ∘ f)) (h : Nock.slot 1564411 ctx = some Battery.mkHomo) :
    murnCode.print = murnFile ∧
    Equivalent R s (run_murn R murnCode slam (xs.length + 1) a b) rs (Battery.murn ◃ (list xs ◃ b.val) ◃ ctx) Battery.murn := by
  rw [murn_eq]
  exact ⟨exact_murn, Jets.murn D own ha hb input spec h⟩

theorem murn_entry_correct {H : Type} {R : Runtime H} {slam : Slam H} {cor a b : Ref} {s : H} {rs : List Ref} {xs : List Noun}
  {ctx : Noun} (D : DeferredLaws R) (own : Own R s rs) (live : Live rs cor) (args : Entry.Arguments cor a b)
  (input : Spine a xs) {f : Noun → Option Noun} (core : cor.val = Battery.murn ◃ (list xs ◃ b.val) ◃ ctx)
  (spec : OnList R slam b xs (unitNoun ∘ f)) (h : Nock.slot 1564411 ctx = some Battery.mkHomo) :
    murnCode.print = murnFile ∧
    Equivalent R s (entry_murn R murnCode slam (xs.length + 1) cor) rs cor.val Battery.murn := by
  rw [murn_entry_eq]
  exact ⟨exact_murn, Jets.Entry.murn D own live args input core spec h⟩

end Jets.Fragment.Lists
