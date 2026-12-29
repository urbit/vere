import Jets.MugSource

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

def hashKey (twice : Bool) (x : Noun) :=
  if twice then mugValue (.atom (mugValue x)) else mugValue x

def orderByHash (twice : Bool) (x y : Noun) :=
  if hashKey twice x = hashKey twice y then loobean (0 ≥ rift x y)
  else loobean (hashKey twice x < hashKey twice y)

def hashOrder (twiceA twiceB ties : Bool) (a b : Ref) : Op H Ref :=
  let x := hashKey twiceA a.val
  let y := hashKey twiceB b.val
  if x = y then
    if ties then dor R dorCode a b else pure nul
  else pure (flag (x < y))

variable {R} {s : H} {rs : List Ref} {e ctx x y : Noun} {cor : Ref}
  (M : Laws R) (c : MukCtx e ctx)
  (mu : Nock.slot 12216 (e ◃ ctx) = some Battery.mkMuk)
  (mg : Nock.slot 12217 (e ◃ ctx) = some Battery.mkMug)
  (dr : Nock.slot 183 (e ◃ ctx) = some Battery.mkDor)
  (own : Own R s rs) (live : Live rs cor)

theorem hash_run (M : Laws R) (own : Own R s rs) {a b : Ref} (ha : Live rs a)
    (hb : Live rs b) (twice : Bool) :
    Returns R s (hashOrder R twice twice true a b) (orderByHash twice a.val b.val) rs := by
  simp only [hashOrder,orderByHash,ite_true]
  split
  · exact C.dor M own ha hb
  · exact ⟨_,_,rfl,flag_val _,own.flag _⟩

include c mu in
private theorem hash_eval (x : Noun) :
    Nock.Eval (Battery.mug ◃ x ◃ e ◃ ctx) Battery.mug (.atom (mugValue x)) := by
  rw [mug_value]
  exact mug_eval (withMurmur c mu) x

structure GorCode where
  a : Bool
  b : Bool
  ties : Bool

def gorCode : GorCode := ⟨false, false, true⟩

def GorCode.print (u : GorCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n  u3_noun\n" ++
    ascii% "  u3qc_gor(u3_noun a,\n           u3_noun b)\n  {\n    c3_h c_h = " ++
    (if u.a then ascii% "u3r_mug_word(u3r_mug(a))" else ascii% "u3r_mug(a)") ++
    ascii% ";\n    c3_h d_h = " ++
    (if u.b then ascii% "u3r_mug_word(u3r_mug(b))" else ascii% "u3r_mug(b)") ++
    ascii% ";\n\n    if ( c_h == d_h ) {\n      " ++
    (if u.ties then ascii% "return u3qc_dor(a, b);" else ascii% "return 0;") ++
    ascii% "\n    }\n    else return (c_h < d_h) ? c3y : c3n;\n  }\n  u3_noun\n  u3wc_gor(u3_noun cor)\n  {\n" ++
    ascii% "    u3_noun a, b;\n\n    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n" ++
    ascii% "    return u3qc_gor(a, b);\n  }\n\n"

def gorFile : Bytes := source% "c/gor.c"
set_option maxRecDepth 16000 in
theorem exact_gor : gorCode.print = gorFile := by rfl

include c mu mg dr in
theorem gor_eval (x y : Noun) :
    Nock.Eval (Battery.gor ◃ (x ◃ y) ◃ e ◃ ctx) Battery.gor (orderByHash false x y) := by
  refine .push (.pair (.push (.call (.axis rfl) mg
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (hash_eval c mu x))) (.push (.call (.axis rfl) mg
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (hash_eval c mu y)))) ?_
  unfold orderByHash
  split
  · rename_i tie
    have eq := congrArg (fun i => some (Noun.atom i)) tie
    exact .yes (.same (.axis eq) (.axis rfl))
      (.push (.call (.axis rfl) dr
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.dor x y e c.dvr.2.2)))
  · rename_i ne
    exact .no (.diff (.axis rfl) (.axis rfl) (fun eq => ne (Noun.atom.inj eq)))
      (.push (.call (.axis rfl) c.dvr.2.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.lth (hashKey false x) (hashKey false y) c.mul.2.2)))

include M c mu mg dr own live in
theorem gor_correct (core : cor.val = Battery.gor ◃ (x ◃ y) ◃ e ◃ ctx) :
    gorCode.print = gorFile ∧ dorCode.print = dorFile ∧
    Equivalent R s (two R (hashOrder R gorCode.a gorCode.b gorCode.ties) cor) rs cor.val Battery.gor := by
  refine ⟨exact_gor,exact_dor,Entry.replace
    (Entry.binaryJet_eq M own live core _ ?_) (two_ok R M own live core _)⟩
  intro a b ha hb va vb
  subst x y
  exact agree (hash_run M own ha hb false) (gor_eval c mu mg dr _ _)

structure MorCode where
  a : Bool
  b : Bool
  ties : Bool

def morCode : MorCode := ⟨true, true, true⟩

def MorCode.print (u : MorCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n  u3_noun\n" ++
    ascii% "  u3qc_mor(u3_noun a,\n           u3_noun b)\n  {\n    c3_h c_h = " ++
    (if u.a then ascii% "u3r_mug_word(u3r_mug(a))" else ascii% "u3r_mug(a)") ++
    ascii% ";\n    c3_h d_h = " ++
    (if u.b then ascii% "u3r_mug_word(u3r_mug(b))" else ascii% "u3r_mug(b)") ++
    ascii% ";\n\n    if ( c_h == d_h ) {\n      " ++
    (if u.ties then ascii% "return u3qc_dor(a, b);" else ascii% "return 0;") ++
    ascii% "\n    }\n    else return (c_h < d_h) ? c3y : c3n;\n  }\n  u3_noun\n  u3wc_mor(u3_noun cor)\n  {\n" ++
    ascii% "    u3_noun a, b;\n\n    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n" ++
    ascii% "    return u3qc_mor(a, b);\n  }\n"

def morFile : Bytes := source% "c/mor.c"
set_option maxRecDepth 16000 in
theorem exact_mor : morCode.print = morFile := by rfl

include c mu mg dr in
theorem mor_eval (x y : Noun) :
    Nock.Eval (Battery.mor ◃ (x ◃ y) ◃ e ◃ ctx) Battery.mor (orderByHash true x y) := by
  refine .push (.pair (.push (.call (.axis rfl) mg
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) mg
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (hash_eval c mu x)))) (.axis rfl) rfl) rfl (hash_eval c mu (.atom (mugValue x))))) (.push (.call (.axis rfl) mg
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) mg
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (hash_eval c mu y)))) (.axis rfl) rfl) rfl (hash_eval c mu (.atom (mugValue y)))))) ?_
  simp only [orderByHash,hashKey,ite_true]
  split
  · rename_i tie
    have eq := congrArg (fun i => some (Noun.atom i)) tie
    exact .yes (.same (.axis eq) (.axis rfl))
      (.push (.call (.axis rfl) dr
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.dor x y e c.dvr.2.2)))
  · rename_i ne
    exact .no (.diff (.axis rfl) (.axis rfl) (fun eq => ne (Noun.atom.inj eq)))
      (.push (.call (.axis rfl) c.dvr.2.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.lth (mugValue (.atom (mugValue x))) (mugValue (.atom (mugValue y))) c.mul.2.2)))

include M c mu mg dr own live in
theorem mor_correct (core : cor.val = Battery.mor ◃ (x ◃ y) ◃ e ◃ ctx) :
    morCode.print = morFile ∧ dorCode.print = dorFile ∧
    Equivalent R s (two R (hashOrder R morCode.a morCode.b morCode.ties) cor) rs cor.val Battery.mor := by
  refine ⟨exact_mor,exact_dor,Entry.replace
    (Entry.binaryJet_eq M own live core _ ?_) (two_ok R M own live core _)⟩
  intro a b ha hb va vb
  subst x y
  exact agree (hash_run M own ha hb true) (mor_eval c mu mg dr _ _)

end Jets.Fragment.LayerC
