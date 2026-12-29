import Jets.SortExec
import Jets.Sequence
import Jets.Measure
import Jets.Prefixes
import Jets.Find

namespace Jets.Fragment.Lists
open C
variable {H : Type} (R : Runtime H)

def gainText (gain : Bool) (x : Bytes) :=
  if gain then ascii% "u3k(" ++ x ++ ascii% ")" else x

def projectText (f : Field) (x : Bytes) :=
  (match f with | .hed => ascii% "u3h(" | .tel => ascii% "u3t(") ++ x ++ ascii% ")"

def pairText (swap : Bool) :=
  if swap then ascii% "(b, a);" else ascii% "(a, b);"

def invoke (swap : Bool) (worker : Worker H) (a b : Ref) :=
  if swap then worker b a else worker a b

structure NeedCode where
  gain : Bool
  field : Field

def needCode : NeedCode := ⟨true, .tel⟩

def NeedCode.print (u : NeedCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n  u3_noun\n" ++
    ascii% "  u3qb_need(u3_noun a)\n  {\n    if ( 0 == a ) {\n      return u3m_bail(c3__exit);\n    }\n" ++
    ascii% "    else {\n      return " ++
    gainText u.gain (projectText u.field (ascii% "a")) ++
    ascii% ";\n    }\n  }\n  u3_noun\n  u3wb_need(u3_noun cor)\n  {\n    u3_noun a;\n\n" ++
    ascii% "    if ( u3_none == (a = u3r_at(u3x_sam, cor)) ) {\n      return u3m_bail(c3__exit);\n" ++
    ascii% "    } else {\n      return u3qb_need(a);\n    }\n  }\n\n"

def needFile : Bytes := source% "b/need.c"
set_option maxRecDepth 16000 in
theorem exact_need : needCode.print = needFile := by rfl

def run_need (u : NeedCode) (a : Ref) : Op H Ref := do
  if 0 = a.val then failure else retainIf R u.gain (← u.field.project R a)

theorem need_eq (a : Ref) :
    run_need R needCode a = u3qb_need R a := by
  rfl

def entry_need (u : NeedCode) (cor : Ref) : Op H Ref := do
  let a ← sample R cor
  run_need R u a

theorem need_entry_eq (cor : Ref) :
    entry_need R needCode cor = u3wb_need R cor := by
  simp only [entry_need, u3wb_need, need_eq] <;> rfl

theorem need_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {a b : Ref} (M : Laws R) (own : Own R s rs) {i : Nat}
  (live : Live rs (Ref.cell i a b)) (ctx : Noun) :
    needCode.print = needFile ∧
    Equivalent R s (run_need R needCode (Ref.cell i a b)) rs (Battery.need ◃ (a.val ◃ b.val) ◃ ctx) Battery.need := by
  rw [need_eq]
  exact ⟨exact_need, Jets.need M own live ctx⟩

theorem need_entry_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {ctx : Noun} {cor : Ref} {x y : Noun} (M : Laws R)
  (own : Own R s rs) (live : Live rs cor) (input : cor.val = Battery.need ◃ (x ◃ y) ◃ ctx) :
    needCode.print = needFile ∧
    Equivalent R s (entry_need R needCode cor) rs cor.val Battery.need := by
  rw [need_entry_eq]
  exact ⟨exact_need, Jets.Entry.need M own live input⟩

structure LentCode where
  next : Field
  release : Bool

def lentCode : LentCode := ⟨.tel, true⟩

def LentCode.print (u : LentCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n" ++
    ascii% "STATIC_ASSERT( (c3_w_max > u3a_cells),\n              \"length precision\" );\n\nu3_noun\n" ++
    ascii% "u3qb_lent(u3_noun a)\n{\n  c3_w len_w = 0;\n\n  while ( u3_nul != a ) {\n    a = " ++
    (projectText u.next (ascii% "a")) ++
    ascii% ";\n    len_w++;\n  }\n\n  return u3i_word(len_w);\n}\n\nu3_noun\nu3wb_lent(u3_noun cor)\n{\n" ++
    ascii% "  return u3qb_lent(u3x_at(u3x_sam, cor));\n}\n\nu3_noun\nu3kb_lent(u3_noun a)\n{\n" ++
    ascii% "  u3_noun b = u3qb_lent(a);\n  " ++
    (if u.release then ascii% "u3z(a);" else []) ++
    ascii% "\n  return b;\n}\n"

def lentFile : Bytes := source% "b/lent.c"
set_option maxRecDepth 16000 in
theorem exact_lent : lentCode.print = lentFile := by rfl

def lengthLoop (u : LentCode) : Nat → Ref → Nat → Op H Ref
  | 0, _, _ => failure
  | fuel+1, a, i => do
    if 0 ≠ a.val then
      lengthLoop u fuel (← u.next.project R a) ((i+1) % R.wordMod)
    else R.u3i_word i

def run_lent (u : LentCode) (fuel : Nat) (a : Ref) : Op H Ref := do
  lengthLoop R u fuel a 0

theorem lent_eq (fuel : Nat) (a : Ref) :
    run_lent R lentCode fuel a = u3qb_lent R fuel a := by
  unfold run_lent u3qb_lent
  generalize 0 = i
  induction fuel generalizing a i with
  | zero => rfl
  | succ fuel ih => rw [lengthLoop, lentLoop]; simp only [ih]; rfl

def entry_lent (u : LentCode) (fuel : Nat) (cor : Ref) : Op H Ref := do
  run_lent R u fuel (← sample R cor)

theorem lent_entry_eq (fuel : Nat) (cor : Ref) :
    entry_lent R lentCode fuel cor = u3wb_lent R fuel cor := by
  simp only [entry_lent, u3wb_lent, lent_eq] <;> rfl

def consume_lent (u : LentCode) (fuel : Nat) (a : Ref) : Op H Ref := do
  let b ← run_lent R u fuel a
  if u.release then R.u3z a
  pure b

theorem lent_owned_eq (fuel : Nat) (a : Ref) :
    consume_lent R lentCode fuel a = u3kb_lent R fuel a := by
  rw [consume_lent, lent_eq]
  rfl

theorem lent_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {a : Ref} {xs : List Noun} (M : WordLaws R)
  (own : Own R s rs) (live : Live rs a) (input : a.val = list xs) (fits : xs.length < R.wordMod) (ctx : Noun) :
    lentCode.print = lentFile ∧
    Equivalent R s (run_lent R lentCode (xs.length + 1) a) rs (Battery.lent ◃ list xs ◃ ctx) Battery.lent := by
  rw [lent_eq]
  exact ⟨exact_lent, Jets.lent M own live input fits ctx⟩

theorem lent_entry_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {xs : List Noun} {ctx : Noun} (M : WordLaws R)
  {cor : Ref} (own : Own R s rs) (live : Live rs cor) (input : cor.val = Battery.lent ◃ list xs ◃ ctx)
  (fits : xs.length < R.wordMod) :
    lentCode.print = lentFile ∧
    Equivalent R s (entry_lent R lentCode (xs.length + 1) cor) rs cor.val Battery.lent := by
  rw [lent_entry_eq]
  exact ⟨exact_lent, Jets.Entry.lent M own live input fits⟩

theorem lent_owned_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {a : Ref} {xs : List Noun} (M : WordLaws R)
  (own : Own R s (a :: rs)) (input : a.val = list xs) (fits : xs.length < R.wordMod) (ctx : Noun) :
    lentCode.print = lentFile ∧
    Equivalent R s (consume_lent R lentCode (xs.length + 1) a) rs (Battery.lent ◃ list xs ◃ ctx) Battery.lent := by
  rw [lent_owned_eq]
  exact ⟨exact_lent, Jets.lent_owned M own input fits ctx⟩

structure ReapCode where
  gain : Bool
  swap : Bool

def reapCode : ReapCode := ⟨true, false⟩

def ReapCode.print (u : ReapCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n  u3_noun\n" ++
    ascii% "  u3qb_reap(u3_atom a,\n            u3_noun b)\n  {\n    if ( !_(u3a_is_cat(a)) ) {\n" ++
    ascii% "      return u3m_bail(c3__fail);\n    }\n    else {\n      u3_noun acc = u3_nul;\n" ++
    ascii% "      c3_w i_w = a;\n\n      while ( i_w ) {\n        acc = u3nc(" ++
    (gainText u.gain (ascii% "b")) ++
    ascii% ", acc);\n        i_w--;\n      }\n\n      return acc;\n    }\n  }\n\n  u3_noun\n" ++
    ascii% "  u3wb_reap(u3_noun cor)\n  {\n    u3_noun a, b;\n\n    a = u3h(u3h(u3t(cor)));\n" ++
    ascii% "    b = u3t(u3h(u3t(cor)));\n\n    if ( (c3n == u3ud(a)) )\n    {\n" ++
    ascii% "      return u3m_bail(c3__exit);\n    } else {\n      return " ++
    ascii% "u3qb_reap" ++ pairText u.swap ++
    ascii% "\n    }\n  }\n"

def reapFile : Bytes := source% "b/reap.c"
set_option maxRecDepth 16000 in
theorem exact_reap : reapCode.print = reapFile := by rfl

def repeatLoop (u : ReapCode) : Nat → Ref → Ref → Op H Ref
  | 0, _, acc => pure acc
  | n+1, b, acc => do
    let next ← consM R (retainIf R u.gain b) (pure acc)
    repeatLoop u n b next

def run_reap (u : ReapCode) (a b : Ref) : Op H Ref := do
  let .atom n 0 := a | failure
  repeatLoop R u n b nul

theorem reap_eq (a b : Ref) :
    run_reap R reapCode a b = u3qb_reap R a b := by
  have loop (n : Nat) (acc : Ref) : repeatLoop R reapCode n b acc = reapLoop R n b acc := by
    induction n generalizing acc with
    | zero => rfl
    | succ n ih => rw [repeatLoop, reapLoop]; simp only [ih]; rfl
  simp only [run_reap, u3qb_reap, loop]
  rfl

def entry_reap (u : ReapCode) (cor : Ref) : Op H Ref := do
  let a ← u3h R (← u3h R (← u3t R cor))
  let b ← u3t R (← u3h R (← u3t R cor))
  if isAtom a = false then
    failure
  else
    invoke u.swap (run_reap R u) a b

theorem reap_entry_eq (cor : Ref) :
    entry_reap R reapCode cor = u3wb_reap R cor := by
  simp only [entry_reap, u3wb_reap, show reapCode.swap = false from rfl, invoke, reap_eq] <;> rfl

theorem reap_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {b : Ref} {ctx : Noun} (M : Laws R) (own : Own R s rs)
  (live : Live rs b) (n : Nat) (extra : Noun) (h : Nock.HasDec ctx) :
    reapCode.print = reapFile ∧
    Equivalent R s (run_reap R reapCode (Ref.atom n 0) b) rs (Battery.reap ◃ (Noun.atom n ◃ b.val) ◃ extra ◃ ctx) Battery.reap := by
  rw [reap_eq]
  exact ⟨exact_reap, Jets.reap M own live n extra h⟩

theorem reap_entry_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {n : Nat} {ctx : Noun} {cor : Ref} {x extra : Noun}
  (M : Laws R) (own : Own R s rs) (live : Live rs cor)
  (input : cor.val = Battery.reap ◃ (Noun.atom n ◃ x) ◃ extra ◃ ctx) (direct : DirectCount cor n)
  (h : Nock.HasDec ctx) :
    reapCode.print = reapFile ∧
    Equivalent R s (entry_reap R reapCode cor) rs cor.val Battery.reap := by
  rw [reap_entry_eq]
  exact ⟨exact_reap, Jets.Entry.reap M own live input direct h⟩

structure SlagCode where
  next : Field
  gain : Bool
  swap : Bool

def slagCode : SlagCode := ⟨.tel, true, false⟩

def SlagCode.print (u : SlagCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n  u3_noun\n" ++
    ascii% "  u3qb_slag(u3_atom a, u3_noun b)\n  {\n    if ( u3_nul == b ) {\n      return u3_nul;\n    }\n" ++
    ascii% "    else if ( !_(u3a_is_cat(a)) ) {\n      return u3m_bail(c3__fail);\n    }\n    else {\n" ++
    ascii% "      c3_w len_w = a;\n\n      while ( len_w ) {\n" ++
    ascii% "        //  the arm stops at null, and crashes on any other atom, as\n        //  u3t() does\n" ++
    ascii% "        //\n        if ( u3_nul == b ) {\n          return u3_nul;\n        }\n        b = " ++
    (projectText u.next (ascii% "b")) ++
    ascii% ";\n        len_w--;\n      }\n      return " ++
    (gainText u.gain (ascii% "b")) ++
    ascii% ";\n    }\n  }\n  u3_noun\n  u3wb_slag(u3_noun cor)\n  {\n    u3_noun a, b;\n\n" ++
    ascii% "    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n\n" ++
    ascii% "    if ( (c3n == u3ud(a) && u3_nul != b) )\n    {\n      return u3m_bail(c3__exit);\n" ++
    ascii% "    } else {\n      return " ++
    ascii% "u3qb_slag" ++ pairText u.swap ++
    ascii% "\n    }\n  }\n"

def slagFile : Bytes := source% "b/slag.c"
set_option maxRecDepth 16000 in
theorem exact_slag : slagCode.print = slagFile := by rfl

def slagWalk (u : SlagCode) : Nat → Ref → Op H Ref
  | 0, x => do
    retainIf R u.gain x
  | i+1, x => do
    if 0 = x.val then return nul
    slagWalk u i (← u.next.project R x)

def run_slag (u : SlagCode) (a b : Ref) : Op H Ref := do
  if 0 = b.val then return nul
  let .atom i 0 := a | failure
  slagWalk R u i b

theorem slag_eq (a b : Ref) :
    run_slag R slagCode a b = u3qb_slag R a b := by
  have loop (i : Nat) (x : Ref) : slagWalk R slagCode i x = slagLoop R i x := by
    induction i generalizing x with
    | zero => rfl
    | succ i ih => rw [slagWalk, slagLoop]; simp only [ih]; rfl
  simp only [run_slag, u3qb_slag, loop]
  rfl

def entry_slag (u : SlagCode) (cor : Ref) : Op H Ref := do
  let a ← u3h R (← u3h R (← u3t R cor))
  let b ← u3t R (← u3h R (← u3t R cor))
  if isAtom a = false ∧ (0 : Noun) ≠ b.val then
    failure
  else
    invoke u.swap (run_slag R u) a b

theorem slag_entry_eq (cor : Ref) :
    entry_slag R slagCode cor = u3wb_slag R cor := by
  simp only [entry_slag, u3wb_slag, show slagCode.swap = false from rfl, invoke, slag_eq] <;> rfl

theorem slag_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {b : Ref} {xs : List Noun} {ctx : Noun} (M : Laws R)
  (own : Own R s rs) (live : Live rs b) (input : b.val = list xs) (n : Nat) (extra : Noun) (h : Nock.HasDec ctx) :
    slagCode.print = slagFile ∧
    Equivalent R s (run_slag R slagCode (Ref.atom n 0) b) rs (Battery.slag ◃ (Noun.atom n ◃ list xs) ◃ extra ◃ ctx) Battery.slag := by
  rw [slag_eq]
  exact ⟨exact_slag, Jets.slag M own live input n extra h⟩

theorem slag_entry_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {n : Nat} {xs : List Noun} {ctx : Noun} {cor : Ref}
  {extra : Noun} (M : Laws R) (own : Own R s rs) (live : Live rs cor)
  (input : cor.val = Battery.slag ◃ (Noun.atom n ◃ list xs) ◃ extra ◃ ctx) (direct : DirectCount cor n)
  (h : Nock.HasDec ctx) :
    slagCode.print = slagFile ∧
    Equivalent R s (entry_slag R slagCode cor) rs cor.val Battery.slag := by
  rw [slag_entry_eq]
  exact ⟨exact_slag, Jets.Entry.slag M own live input direct h⟩

structure SnagCode where
  next : Field
  gain : Bool
  swap : Bool

def snagCode : SnagCode := ⟨.tel, true, false⟩

def SnagCode.print (u : SnagCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n  u3_noun\n" ++
    ascii% "  u3qb_snag(u3_atom a,\n            u3_noun b)\n  {\n    if ( !_(u3a_is_cat(a)) ) {\n" ++
    ascii% "      return u3m_bail(c3__fail);\n    }\n    else {\n      c3_w len_w = a;\n\n" ++
    ascii% "      while ( len_w ) {\n        if ( c3n == u3du(b) ) {\n" ++
    ascii% "          return u3m_bail(c3__exit);\n        }\n        b = " ++
    (projectText u.next (ascii% "b")) ++
    ascii% ";\n        len_w--;\n      }\n      if ( c3n == u3du(b) ) {\n        return u3m_bail(c3__exit);\n" ++
    ascii% "      }\n      return " ++
    (gainText u.gain (ascii% "u3h(b)")) ++
    ascii% ";\n    }\n  }\n  u3_noun\n  u3wb_snag(u3_noun cor)\n  {\n    u3_noun a, b;\n\n" ++
    ascii% "    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n\n    if ( (c3n == u3ud(a)) )\n    {\n" ++
    ascii% "      return u3m_bail(c3__exit);\n    } else {\n      return " ++
    ascii% "u3qb_snag" ++ pairText u.swap ++
    ascii% "\n    }\n  }\n"

def snagFile : Bytes := source% "b/snag.c"
set_option maxRecDepth 16000 in
theorem exact_snag : snagCode.print = snagFile := by rfl

def snagWalk (u : SnagCode) : Nat → Ref → Op H Ref
  | 0, x => do
    if isAtom x = true then return ← failure
    retainIf R u.gain (← u3h R x)
  | i+1, x => do
    if isAtom x = true then return ← failure
    snagWalk u i (← u.next.project R x)

def run_snag (u : SnagCode) (a b : Ref) : Op H Ref := do
  let .atom i 0 := a | failure
  snagWalk R u i b

theorem snag_eq (a b : Ref) :
    run_snag R snagCode a b = u3qb_snag R a b := by
  have loop (i : Nat) (x : Ref) : snagWalk R snagCode i x = snagLoop R i x := by
    induction i generalizing x with
    | zero => rfl
    | succ i ih => rw [snagWalk, snagLoop]; simp only [ih]; rfl
  simp only [run_snag, u3qb_snag, loop]
  rfl

def entry_snag (u : SnagCode) (cor : Ref) : Op H Ref := do
  let a ← u3h R (← u3h R (← u3t R cor))
  let b ← u3t R (← u3h R (← u3t R cor))
  if isAtom a = false then
    failure
  else
    invoke u.swap (run_snag R u) a b

theorem snag_entry_eq (cor : Ref) :
    entry_snag R snagCode cor = u3wb_snag R cor := by
  simp only [entry_snag, u3wb_snag, show snagCode.swap = false from rfl, invoke, snag_eq] <;> rfl

theorem snag_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {b : Ref} {n : Nat} {xs : List Noun} {ctx : Noun}
  (M : Laws R) (own : Own R s rs) (live : Live rs b) (input : b.val = list xs) (ok : n < xs.length) (extra : Noun)
  (h : Nock.HasDec ctx) :
    snagCode.print = snagFile ∧
    Equivalent R s (run_snag R snagCode (Ref.atom n 0) b) rs (Battery.snag ◃ (Noun.atom n ◃ list xs) ◃ extra ◃ ctx) Battery.snag := by
  rw [snag_eq]
  exact ⟨exact_snag, Jets.snag M own live input ok extra h⟩

theorem snag_entry_correct {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {n : Nat} {xs : List Noun} {ctx : Noun} {cor : Ref}
  {extra : Noun} (M : Laws R) (own : Own R s rs) (live : Live rs cor)
  (input : cor.val = Battery.snag ◃ (Noun.atom n ◃ list xs) ◃ extra ◃ ctx) (direct : DirectCount cor n)
  (ok : n < xs.length) (h : Nock.HasDec ctx) :
    snagCode.print = snagFile ∧
    Equivalent R s (entry_snag R snagCode cor) rs cor.val Battery.snag := by
  rw [snag_entry_eq]
  exact ⟨exact_snag, Jets.Entry.snag M own live input direct ok h⟩

end Jets.Fragment.Lists
