import Jets.CountedSource

namespace Jets.Fragment.Lists
open C
variable {H : Type} (R : Runtime H)

/-- After defcons, hed and tel point to distinct fields of the new cell. -/
def cursorText (tail : Bool) :=
  if tail then ascii% "tel" else ascii% "hed"

def selectSlot (tail : Bool) (hed tel : Slot) := if tail then tel else hed

structure ScagCode where
  gain : Bool
  tail : Bool
  swap : Bool

def scagCode : ScagCode := ⟨true, true, false⟩

def ScagCode.print (u : ScagCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nu3_noun\n" ++
    ascii% "u3qb_scag(u3_atom a, u3_noun b)\n{\n  if ( u3_nul == b ) {\n    return u3_nul;\n  }\n" ++
    ascii% "  else if ( !_(u3a_is_cat(a)) ) {\n    return u3m_bail(c3__fail);\n  }\n  else {\n" ++
    ascii% "    u3_noun  pro;\n    u3_noun* lit = &pro;\n\n    {\n      c3_w   len_w = (c3_w)a;\n" ++
    ascii% "      u3_noun* hed;\n      u3_noun* tel;\n      u3_noun i, t = b;\n\n" ++
    ascii% "      while ( len_w-- && (u3_nul != t) ) {\n        u3x_cell(t, &i, &t);\n\n" ++
    ascii% "        *lit = u3i_defcons(&hed, &tel);\n        *hed = " ++
    (gainText u.gain (ascii% "i")) ++
    ascii% ";\n        " ++
    ascii% "lit  = " ++ cursorText u.tail ++ ascii% ";" ++
    ascii% "\n      }\n    }\n\n    *lit = u3_nul;\n\n    return pro;\n  }\n}\n\nu3_noun\nu3wb_scag(u3_noun cor)\n{\n" ++
    ascii% "  u3_noun a, b;\n  u3x_mean(cor, {u3x_sam_2, &a}, {u3x_sam_3, &b});\n\n" ++
    ascii% "  if ( (c3n == u3ud(a)) && (u3_nul != b) ) {\n    return u3m_bail(c3__exit);\n  }\n\n  return " ++
    ascii% "u3qb_scag" ++ pairText u.swap ++
    ascii% "\n}\n"

def scagFile : Bytes := source% "b/scag.c"
set_option maxRecDepth 16000 in
theorem exact_scag : scagCode.print = scagFile := by rfl

def closeNull (p : Draft) (l : Slot) : Op H Ref := do
  let p ← store p l (← pure nul)
  publish R p

def takeLoop (u : ScagCode) : Nat → Ref → Draft → Slot → Op H Ref
  | 0, _, p, l => closeNull R p l
  | n+1, t, p, l => do
    if 0 ≠ t.val then
      let (i,t) ← u3x_cell R t
      let (p,h,d) ← defcons R p l
      let p ← store p h (← retainIf R u.gain i)
      takeLoop u n t p (selectSlot u.tail h d)
    else closeNull R p l

def run_scag (u : ScagCode) (a b : Ref) : Op H Ref := do
  if 0 = b.val then return nul
  let .atom n 0 := a | failure
  takeLoop R u n b (.gap []) .pro

theorem scag_eq (a b : Ref) :
    run_scag R scagCode a b = u3qb_scag R a b := by
  have step (n : Nat) (t : Ref) (p : Draft) (l : Slot) :
      takeLoop R scagCode n t p l = scagLoop R n t p l := by
    induction n generalizing t p l with
    | zero => rfl
    | succ n ih => rw [takeLoop, scagLoop]; simp only [ih]; rfl
  simp only [run_scag, u3qb_scag, step]
  rfl

def entry_scag (u : ScagCode) (cor : Ref) : Op H Ref := do
  let (a, b) ← u3x_cell R (← sample R cor)
  if isAtom a = false ∧ (0 : Noun) ≠ b.val then return ← failure
  invoke u.swap (run_scag R u) a b

theorem scag_entry_eq (cor : Ref) :
    entry_scag R scagCode cor = u3wb_scag R cor := by
  simp only [entry_scag, u3wb_scag, show scagCode.swap = false from rfl, invoke, scag_eq] <;> rfl

theorem scag_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {a : Ref} {xs : List Noun} {ctx : Noun}
  (D : DeferredLaws R) (own : Own R s rs) (live : Live rs a) (input : a.val = list xs) (n : Nat) (extra : Noun)
  (h : Nock.HasDec ctx) :
    scagCode.print = scagFile ∧
    Equivalent R s (run_scag R scagCode (Ref.atom n 0) a) rs (Battery.scag ◃ (Noun.atom n ◃ list xs) ◃ extra ◃ ctx) Battery.scag := by
  rw [scag_eq]
  exact ⟨exact_scag, Jets.scag D own live input n extra h⟩

theorem scag_entry_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {xs : List Noun} {n : Nat} {ctx : Noun}
  (D : DeferredLaws R) {cor : Ref} {extra : Noun} (own : Own R s rs) (live : Live rs cor)
  (input : cor.val = Battery.scag ◃ (Noun.atom n ◃ list xs) ◃ extra ◃ ctx) (direct : DirectCount cor n)
  (h : Nock.HasDec ctx) :
    scagCode.print = scagFile ∧
    Equivalent R s (entry_scag R scagCode cor) rs cor.val Battery.scag := by
  rw [scag_entry_eq]
  exact ⟨exact_scag, Jets.Entry.scag D own live input direct h⟩

structure ZingCode where
  gain : Bool
  tail : Bool
  next : Field
  share : Bool

def zingCode : ZingCode := ⟨true, true, .tel, true⟩

def ZingCode.print (u : ZingCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nu3_noun\n" ++
    ascii% "u3qb_zing(u3_noun a)\n{\n  u3_noun  pro;\n  u3_noun* lit = &pro;\n\n  if ( u3_nul == a ) {\n" ++
    ascii% "    *lit = u3_nul;\n  }\n  else {\n    u3_noun i, t = a;\n    u3x_cell(t, &i, &t);\n\n" ++
    ascii% "    while ( u3_nul != t ) {\n      u3_noun* hed;\n      u3_noun* tel;\n" ++
    ascii% "      u3_noun  i_i, t_i = i;\n\n      while ( u3_nul != t_i ) {\n" ++
    ascii% "        u3x_cell(t_i, &i_i, &t_i);\n\n        *lit = u3i_defcons(&hed, &tel);\n        *hed = " ++
    (gainText u.gain (ascii% "i_i")) ++
    ascii% ";\n        " ++
    ascii% "lit  = " ++ cursorText u.tail ++ ascii% ";" ++
    ascii% "\n      }\n\n      u3x_cell(t, &i, &t);\n    }\n\n" ++
    ascii% "    //  the last list is shared, not copied; the arm walks it, and\n" ++
    ascii% "    //  crashes if it doesn't end in null\n    //\n    {\n      u3_noun t_i = i;\n\n" ++
    ascii% "      while ( u3_nul != t_i ) {\n        t_i = " ++
    (projectText u.next (ascii% "t_i")) ++
    ascii% ";\n      }\n    }\n\n    *lit = " ++
    (gainText u.share (ascii% "i")) ++
    ascii% ";\n  }\n\n  return pro;\n}\n\nu3_noun\nu3wb_zing(u3_noun cor)\n{\n" ++
    ascii% "  return u3qb_zing(u3x_at(u3x_sam, cor));\n}\n"

def zingFile : Bytes := source% "b/zing.c"
set_option maxRecDepth 16000 in
theorem exact_zing : zingCode.print = zingFile := by rfl

def copyRow (u : ZingCode) : Nat → Ref → Draft → Slot → Op H (Draft × Slot)
  | 0, _, _, _ => failure
  | n+1, t, p, l => do
    if 0 ≠ t.val then
      let (i,t) ← u3x_cell R t
      let (p,h,d) ← defcons R p l
      let p ← store p h (← retainIf R u.gain i)
      copyRow u n t p (selectSlot u.tail h d)
    else pure (p,l)

def validateRow (u : ZingCode) : Nat → Ref → Op H Unit
  | 0, _ => failure
  | n+1, t => do
    if 0 ≠ t.val then validateRow u n (← u.next.project R t) else pure ()

def rowsLoop (u : ZingCode) (w : Nat) : Nat → Ref → Ref → Draft → Slot → Op H Ref
  | 0, _, _, _, _ => failure
  | n+1, i, t, p, l => do
    if 0 ≠ t.val then
      let (p,l) ← copyRow R u w i p l
      let (i,t) ← u3x_cell R t
      rowsLoop u w n i t p l
    else
      validateRow R u w i
      let p ← store p l (← retainIf R u.share i)
      publish R p

theorem rows_eq (w n : Nat) (i t : Ref) (p : Draft) (l : Slot) :
    rowsLoop R zingCode w n i t p l = zingLoop R w n i t p l := by
  have copy (k : Nat) (x : Ref) (a : Draft) (b : Slot) :
      copyRow R zingCode k x a b = zingCopy R k x a b := by
    induction k generalizing x a b with
    | zero => rfl
    | succ k ih => rw [copyRow, zingCopy]; simp only [ih]; rfl
  have check (k : Nat) (x : Ref) : validateRow R zingCode k x = zingCheck R k x := by
    induction k generalizing x with
    | zero => rfl
    | succ k ih => rw [validateRow, zingCheck]; simp only [ih]; rfl
  induction n generalizing i t p l with
  | zero => rfl
  | succ n ih => rw [rowsLoop, zingLoop]; simp only [ih, copy, check]; rfl

def run_zing (u : ZingCode) (fuel : Nat) (a : Ref) : Op H Ref := do
  if 0 = a.val then closeNull R (.gap []) .pro else
    let (i,t) ← u3x_cell R a
    rowsLoop R u fuel fuel i t (.gap []) .pro

theorem zing_eq (fuel : Nat) (a : Ref) :
    run_zing R zingCode fuel a = u3qb_zing R fuel a := by
  simp only [run_zing, u3qb_zing, rows_eq]
  rfl

def entry_zing (u : ZingCode) (fuel : Nat) (cor : Ref) : Op H Ref := do
  run_zing R u fuel (← sample R cor)

theorem zing_entry_eq (fuel : Nat) (cor : Ref) :
    entry_zing R zingCode fuel cor = u3wb_zing R fuel cor := by
  simp only [entry_zing, u3wb_zing, zing_eq] <;> rfl

theorem zing_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {a : Ref} {ctx : Noun} (D : DeferredLaws R)
  {rows : List (List Noun)} (own : Own R s rs) (live : Live rs a) (input : a.val = list (List.map list rows))
  (h : Nock.slot 195540 ctx = some Battery.mkWelp) :
    zingCode.print = zingFile ∧
    Equivalent R s (run_zing R zingCode (zingFuel rows) a) rs (Battery.zing ◃ list (List.map list rows) ◃ ctx) Battery.zing := by
  rw [zing_eq]
  exact ⟨exact_zing, Jets.zing D own live input h⟩

theorem zing_entry_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {ctx : Noun} (D : DeferredLaws R)
  {rows : List (List Noun)} {cor : Ref} (own : Own R s rs) (live : Live rs cor)
  (input : cor.val = Battery.zing ◃ list (List.map list rows) ◃ ctx) (h : Nock.slot 195540 ctx = some Battery.mkWelp) :
    zingCode.print = zingFile ∧
    Equivalent R s (entry_zing R zingCode (zingFuel rows) cor) rs cor.val Battery.zing := by
  rw [zing_entry_eq]
  exact ⟨exact_zing, Jets.Entry.zing D own live input h⟩

structure FindCode where
  restart : Field
  swapTest : Bool
  inc : Bool
  swap : Bool

def findCode : FindCode := ⟨.tel, false, true, false⟩

def FindCode.print (u : FindCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n" ++
    ascii% "STATIC_ASSERT( (c3_w_max > u3a_cells),\n               \"list index precision\" );\n\nu3_noun\n" ++
    ascii% "u3qb_find(u3_noun nedl, u3_noun hstk)\n{\n  if ( u3_nul != nedl ) {\n    c3_w  i_w = 0;\n\n" ++
    ascii% "    while ( u3_nul != hstk ) {\n      u3_noun i_h, t_h = hstk;\n" ++
    ascii% "      u3_noun i_n, t_n = nedl;\n      u3x_cell(t_h, &i_h, &t_h);\n" ++
    ascii% "      u3x_cell(t_n, &i_n, &t_n);\n\n      while ( c3y == " ++
    (if u.swapTest then ascii% "u3r_sing(i_h, i_n)" else ascii% "u3r_sing(i_n, i_h)") ++
    ascii% " ) {\n        if ( u3_nul == t_n ) {\n          return u3nc(u3_nul, u3i_word(i_w));\n        }\n" ++
    ascii% "        else if ( u3_nul == t_h ) {\n          break;\n        }\n        else {\n" ++
    ascii% "          u3x_cell(t_h, &i_h, &t_h);\n          u3x_cell(t_n, &i_n, &t_n);\n        }\n      }\n" ++
    ascii% "\n      hstk = " ++
    (projectText u.restart (ascii% "hstk")) ++
    ascii% ";\n      " ++
    (if u.inc then ascii% "i_w++;" else []) ++
    ascii% "\n    }\n  }\n\n  return u3_nul;\n}\n\nu3_noun\nu3wb_find(u3_noun cor)\n{\n  u3_noun a, b;\n" ++
    ascii% "  u3x_mean(cor, {u3x_sam_2, &a}, {u3x_sam_3, &b});\n  return " ++
    ascii% "u3qb_find" ++ pairText u.swap ++
    ascii% "\n}\n"

def findFile : Bytes := source% "b/find.c"
set_option maxRecDepth 16000 in
theorem exact_find : findCode.print = findFile := by rfl

/-- Each successful comparison advances both local cursors. A break
    discards them and the caller advances the original haystack once. -/
def matchLoop (u : FindCode) : Nat → Ref → Ref → Op H Bool
  | 0, _, _ => failure
  | k+1, n, h => do
    let (x,t) ← u3x_cell R h
    let (y,v) ← u3x_cell R n
    let diff ← if u.swapTest then u3r_rift R x y else u3r_rift R y x
    if diff ≠ 0 then return false
    if 0 = v.val then return true
    if 0 = t.val then return false
    matchLoop u k v t

def searchLoop (u : FindCode) : Nat → Ref → Ref → Nat → Op H Ref
  | 0, _, _, _ => failure
  | k+1, n, h, i => do
    if 0 = h.val then return nul
    if ← matchLoop R u (k+1) n h then
      R.u3nc nul (← R.u3i_word i)
    else
      searchLoop u k n (← u.restart.project R h) (if u.inc then (i+1) % R.wordMod else i)

theorem search_eq (k : Nat) (n h : Ref) (i : Nat) :
    searchLoop R findCode k n h i = findLoop R k n h i := by
  have inner (m : Nat) (x y : Ref) : matchLoop R findCode m x y = findMatch R m x y := by
    induction m generalizing x y with
    | zero => rfl
    | succ m ih => rw [matchLoop, findMatch]; simp only [ih]; rfl
  induction k generalizing h i with
  | zero => rfl
  | succ k ih => rw [searchLoop, findLoop]; simp only [inner, ih]; rfl

def run_find (u : FindCode) (fuel : Nat) (nedl hstk : Ref) : Op H Ref := do
  if 0 = nedl.val then pure nul else searchLoop R u fuel nedl hstk 0

theorem find_eq (fuel : Nat) (nedl hstk : Ref) :
    run_find R findCode fuel nedl hstk = u3qb_find R fuel nedl hstk := by
  simp only [run_find, u3qb_find, search_eq]

def entry_find (u : FindCode) (fuel : Nat) (cor : Ref) : Op H Ref := do
  let (a, b) ← u3x_cell R (← sample R cor)
  invoke u.swap (run_find R u fuel) a b

theorem find_entry_eq (fuel : Nat) (cor : Ref) :
    entry_find R findCode fuel cor = u3wb_find R fuel cor := by
  simp only [entry_find, u3wb_find, show findCode.swap = false from rfl, invoke, find_eq] <;> rfl

theorem find_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {a b : Ref} {xs ys : List Noun} (M : WordLaws R)
  (own : Own R s rs) (ha : Live rs a) (hb : Live rs b) (left : a.val = list xs) (right : b.val = list ys)
  (fits : ys.length < R.wordMod) (ctx : Noun) :
    findCode.print = findFile ∧
    Equivalent R s (run_find R findCode (ys.length + 1) a b) rs (Battery.find ◃ (list xs ◃ list ys) ◃ ctx) Battery.find := by
  rw [find_eq]
  exact ⟨exact_find, Jets.find M own ha hb left right fits ctx⟩

theorem find_entry_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {xs ys : List Noun} (M : WordLaws R) {cor : Ref}
  {ctx : Noun} (own : Own R s rs) (live : Live rs cor) (core : cor.val = Battery.find ◃ (list xs ◃ list ys) ◃ ctx)
  (fits : ys.length < R.wordMod) :
    findCode.print = findFile ∧
    Equivalent R s (entry_find R findCode (ys.length + 1) cor) rs cor.val Battery.find := by
  rw [find_entry_eq]
  exact ⟨exact_find, Jets.Entry.find M own live core fits⟩

end Jets.Fragment.Lists
