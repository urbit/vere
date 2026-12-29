import Jets.ScalarSource
import Jets.DivSource

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

open Arith

structure DvrCode where
  both : Bool
  order : Bool

def dvrCode : DvrCode := ⟨true, true⟩

def DvrCode.print (u : DvrCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n" ++
    ascii% "#include \"jets/a/divide.h\"\n\n\n  u3_noun\n  u3qc_dvr(u3_atom a,\n           u3_atom b)\n  {\n" ++
    ascii% "    if ( 0 == b ) {\n      return u3m_error(\"divide-by-zero\");\n    }\n    else {\n" ++
    ascii% "      u3_atom q, r;\n\n      _cqa_divide(a, b, " ++
    (if u.both then ascii% "&q, &r" else ascii% "&q, NULL") ++
    ascii% ");\n      return " ++
    (if u.order then ascii% "u3nc(q, r)" else ascii% "u3nc(r, q)") ++
    ascii% ";\n    }\n  }\n\n  u3_noun\n  u3wc_dvr(u3_noun cor)\n  {\n    u3_noun a, b;\n\n" ++
    ascii% "    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n\n    if ( (c3n == u3ud(a)) ||\n" ++
    ascii% "         (c3n == u3ud(b)) )\n    {\n      return u3m_bail(c3__fail);\n    } else {\n" ++
    ascii% "      return u3qc_dvr(a, b);\n    }\n  }\n\n"

def dvrFile : Bytes := source% "c/dvr.c"
set_option maxRecDepth 16000 in
theorem exact_dvr : dvrCode.print = dvrFile := by rfl

/-- The call passes two distinct writable locals. The short path needs
    one slab plus the word returned by divrem_1. -/
def shortPair (g : GMP) (lg a d : Nat) : Option (Nat × Nat) :=
  if lg = 5 then divWord W d (wordCount lg a) a
  else some (g.divrem1 a (wordCount lg a) d)

variable {g : GMP} (G : GmpLaws g)
include G
theorem short_pair_ok {lg a b : Nat} (arch : Arch lg)
    (one : wordCount lg b = 1) (pos : 0 < b) :
    shortPair g lg a b = some (a/b,a%b) := by
  have small := bound lg b
  rw [one,Nat.pow_one] at small
  rcases arch with rfl | rfl
  · exact divWord_ok (B := W) (by decide) pos small _ _ (bound 5 a)
  · exact congrArg some (G.divrem1 (count_pos 6 a) (bound 6 a) pos small)

/-- In the long case both mint views are used. No spare slab remains. -/
def longPair (g : GMP) (s : Scratch) (u : DivideCode) (lg a b : Nat) :
    Option (Nat × Nat) := do
  let na := wordCount lg a
  let nb := wordCount lg b
  if lg = 5 then
    let n := (na+1)/2
    let m := (nb+1)/2
    let len := n-m+1
    let slots := n+m+len+m
    guard (s.usable slots = true ∧ 0 < m ∧ m ≤ n ∧ na-nb+1 ≤ 2*len ∧ nb ≤ 2*m)
    let x ← s.load na a
    let y ← s.load nb b
    let (quot,rem) := g.tdiv x n y m
    guard (u.release = true)
    pure (quot,rem)
  else
    guard (0 < nb ∧ nb ≤ na ∧ u.extra = true)
    let (quot,rem) := g.tdiv a na b nb
    pure (quot,rem)

theorem long_pair_ok {lg a b : Nat} (arch : Arch lg) (fit : Fits lg a b)
    (pos : 0 < b) (ge : b ≤ a) :
    longPair g scratch divideCode lg a b = some (a/b,a%b) := by
  have ord := count_mono 6 ge
  have nonzero := count_pos 6 b
  have div := G.tdiv nonzero ord (bound 6 a) (bound 6 b) (normal (lg := 6) pos)
  rcases arch with rfl | rfl
  · let n := wordCount 6 a
    let m := wordCount 6 b
    have space := usable fit (show n+m+(n-m+1)+m ≤ 2*(n+m) by omega)
    have qsize : wordCount 5 a-wordCount 5 b+1 ≤ 2*(wordCount 6 a-wordCount 6 b+1) := by
      rw [← half,← half]; omega
    have rsize : wordCount 5 b ≤ 2*wordCount 6 b := by rw [← half]; omega
    unfold n m at space
    simp [longPair,divideCode,half,space,ord,nonzero,qsize,rsize,guard,load_ok,div]
  · simp [longPair,divideCode,ord,nonzero,guard,div]


omit G in
def dvr (g : GMP) (s : Scratch) (u : DivideCode) (code : DvrCode) (lg : Nat) :
    Binary H := fun a i b j => do
  if b = 0 ∨ !code.both then failure
  let pair := fun q r => if code.order then R.u3nc q r else R.u3nc r q
  if i = 0 ∧ j = 0 then pair (.atom (a/b) 0) (.atom (a%b) 0)
  else if less u lg a b then pair nul (← retainIf R u.retain (.atom a i))
  else if wordCount lg b = 1 then
    let some (q,r) := shortPair g lg a b | failure
    let x ← mint q
    pair x (← R.u3i_word r)
  else
    let some (q,r) := longPair g s u lg a b | failure
    let x ← mint q
    pair x (← mint r)

variable {R mint} {lg a b : Nat} {ctx : Noun} {s : H} {rs : List Ref}
  (M : AtomLaws R mint) (arch : Arch lg) (width : R.wordMod = base lg)
  (fit : Fits lg a b) (pos : 0 < b)
include M arch width fit pos

theorem dvr_run {i j : Nat} (own : Own R s rs) (ha : Live rs (.atom a i)) :
    Returns R s (dvr R mint g scratch divideCode dvrCode lg a i b j)
      (.atom (a/b) ◃ .atom (a%b)) rs := by
  simp only [dvr,less_ok,dvrCode,Nat.ne_of_gt pos,decide_eq_true_eq,Bool.not_true,
    Bool.false_eq_true,or_self,ite_false,ite_true]
  split
  · have held : Own R s (.atom (a/b) 0 :: .atom (a%b) 0 :: rs) := own
    obtain ⟨_,_,run,post⟩ := M.cons held
    exact ⟨_,_,run,rfl,post⟩
  split
  · rename_i lt
    obtain ⟨_,gain,held⟩ := M.gain own ha
    obtain ⟨_,_,run,post⟩ := M.cons held.nul
    exact ⟨_,_,by simp [retainIf,divideCode,StateT.run_bind,gain,run],
      by rw [Nat.div_eq_of_lt lt,Nat.mod_eq_of_lt lt]; rfl,post⟩
  rename_i ge
  obtain ⟨q,t,qrun,qval,qheld⟩ := M.finish own (a/b)
  split
  · rename_i one
    have small := bound lg b
    rw [one,Nat.pow_one,← width] at small
    obtain ⟨_,_,rrun,rheld⟩ := M.word qheld (Nat.lt_trans (Nat.mod_lt a pos) small)
    obtain ⟨_,_,run,post⟩ := M.cons rheld.swap
    rw [short_pair_ok G arch one pos]
    exact ⟨_,_,by simp [StateT.run_bind,qrun,rrun,run],by simp [Ref.val,qval],post⟩
  · obtain ⟨_,_,rrun,rval,rheld⟩ := M.finish qheld (a%b)
    obtain ⟨_,_,run,post⟩ := M.cons rheld.swap
    rw [long_pair_ok G arch fit pos (Nat.le_of_not_lt ge)]
    exact ⟨_,_,by simp [StateT.run_bind,qrun,rrun,run],by simp [Ref.val,qval,rval],post⟩

theorem dvr_correct {cor : Ref} (h : Nock.HasSub ctx) (own : Own R s rs) (live : Live rs cor)
    (core : cor.val = Battery.dvr ◃ (.atom a ◃ .atom b) ◃ ctx) :
    dvrCode.print = dvrFile ∧ DivisionSource ∧
    Equivalent R s (two R (Arith.call (dvr R mint g scratch divideCode dvrCode lg)) cor)
      rs cor.val Battery.dvr := by
  refine ⟨exact_dvr,⟨exact_divide,exact_limbs⟩,Entry.replace
    (Entry.binaryJet_eq M.toLaws own live core _ ?_) (two_ok R M.toLaws own live core _)⟩
  intro x y hx _ vx vy
  obtain ⟨i,rfl⟩ := Entry.atom vx
  obtain ⟨j,rfl⟩ := Entry.atom vy
  exact agree (dvr_run G M arch width fit pos (j := j) own hx) (Nock.dvr h a b pos)

end Jets.Fragment.LayerC
