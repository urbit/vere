import Jets.RevSource
import Jets.Comparisons

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

structure RigCode where
  round : Bool
  dl : Bool
  df : Bool
  dr : Bool
  share : Bool

def rigCode : RigCode := ⟨true, true, true, true, true⟩

def RigCode.print (u : RigCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nc3_d\n" ++
    ascii% "u3qc_rig_s(c3_g foq_g,\n           c3_w sep_w,\n           c3_g toq_g)\n{\n" ++
    ascii% "  c3_d sep_d = sep_w;\n\n  if ( foq_g >= toq_g ) {\n    return sep_d << (foq_g - toq_g);\n  }\n" ++
    ascii% "  else {\n    c3_g dif_g = toq_g - foq_g;\n\n    sep_d += " ++
    (if u.round then ascii% "(1ULL << dif_g) - 1" else ascii% "0") ++
    ascii% ";\n    return sep_d >> dif_g;\n  }\n}\n\nu3_noun\nu3qc_rig(u3_atom foq,\n         u3_atom sep,\n" ++
    ascii% "         u3_atom toq)\n{\n  if ( c3y == u3r_sing(foq, toq) ) {\n    return u3k(sep);\n  }\n\n" ++
    ascii% "  //  u3qc_rig_s() shifts in 64 bits: a step to smaller blocks must\n" ++
    ascii% "  //  fit there (as any does where a direct atom is 31 bits)\n  //\n" ++
    ascii% "  if (  (c3y == u3a_is_cat(foq)) && (foq < u3a_word_bits)\n" ++
    ascii% "     && (c3y == u3a_is_cat(toq)) && (toq < u3a_word_bits)\n     && (c3y == u3a_is_cat(sep))\n" ++
    ascii% "     && (  (foq <= toq)\n        || ((c3_bits_word(sep) + (foq - toq)) <= 64) ) )\n  {\n" ++
    ascii% "    c3_d sep_d = u3qc_rig_s((c3_g)foq, (c3_w)sep, (c3_g)toq);\n    return u3i_chub(sep_d);\n" ++
    ascii% "  }\n\n  if ( c3y == u3qa_gth(foq, toq) ) {\n    u3_atom d = u3qa_sub(foq, toq);\n" ++
    ascii% "    u3_atom e = u3qc_lsh(0, d, sep);\n    " ++
    (if u.dl then ascii% "u3z(d);" else []) ++
    ascii% "\n    return e;\n  }\n  else {\n    u3_atom d = u3qa_sub(toq, foq);\n" ++
    ascii% "    u3_atom e = u3qc_rsh(0, d, sep);\n    u3_atom f = u3qc_end(0, d, sep);\n\n    if ( f ) {\n" ++
    ascii% "      e = u3i_vint(e);\n      " ++
    (if u.df then ascii% "u3z(f);" else []) ++
    ascii% "\n    }\n\n    " ++
    (if u.dr then ascii% "u3z(d);" else []) ++
    ascii% "\n    return e;\n  }\n}\n\nu3_noun\nu3wc_rig(u3_noun cor)\n{\n  u3_atom boq, sep, vat;\n  {\n" ++
    ascii% "    u3_noun sam = u3h(u3t(cor));\n    u3_noun bit = u3h(sam);\n\n" ++
    ascii% "    if ( c3y == u3a_is_atom(bit) ) {\n      return 0;\n    }\n\n" ++
    ascii% "    //  the formula returns the step when the bloqs are the same noun,\n" ++
    ascii% "    //  before it reads any of the three as an atom\n    //\n" ++
    ascii% "    if ( c3y == u3r_sing(u3h(bit), u3t(sam)) ) {\n      return " ++
    (if u.share then ascii% "u3k(u3t(bit))" else ascii% "u3t(bit)") ++
    ascii% ";\n    }\n\n    boq = u3x_atom(u3h(bit));\n    sep = u3x_atom(u3t(bit));\n" ++
    ascii% "    vat = u3x_atom(u3t(sam));\n  }\n\n  return u3qc_rig(boq, sep, vat);\n}\n"

def rigFile : Bytes := source% "c/rig.c"
set_option maxRecDepth 16000 in
theorem exact_rig : rigCode.print = rigFile := by rfl

def roundUp (n d : Nat) := if n%d = 0 then n/d else n/d+1

def resized (a n b : Nat) := if a = b then n else
  if a > b then n * scale 0 (a-b) else roundUp n (scale 0 (b-a))

theorem rig_eval {e ctx : Noun} (h : Nock.PackCtx e ctx) (g : Nock.HasGth ctx) (a n b : Nat) :
    Nock.Eval (Battery.rig ◃ ((.atom a ◃ .atom n) ◃ .atom b) ◃ e ◃ ctx)
      Battery.rig (.atom (resized a n b)) := by
  refine .no (.yes (.cell (.axis rfl)) .const) (.push (.axis rfl) ?_)
  unfold resized
  split
  · rename_i eq
    subst b
    exact .yes (.same (.axis rfl) (.axis rfl)) (.axis rfl)
  rename_i ne
  refine .no (.diff (.axis rfl) (.axis rfl) (fun eq => ne (Noun.atom.inj eq))) ?_
  have test := Nock.gth a b g.2
  unfold loobean at test
  split
  · rename_i gt
    rw [ite_eq_left gt] at test
    exact .yes (.push (.call (.axis rfl) g.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (test)))
      (.push (.call (.axis rfl) h.left
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.pair .const (.push (.call (.axis rfl) h.dvr.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.sub h.mul.2.2 a b (by omega)))))) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.lsh h.toShiftCtx (a := 0) (b := (a-b)) (.inl rfl) n)))
  · rename_i le
    rw [ite_eq_right le] at test
    refine .no (.push (.call (.axis rfl) g.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (test)))
      (.push (.pair .const (.push (.call (.axis rfl) h.dvr.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.sub h.mul.2.2 b a (by omega)))))
        (.push (.push (.call (.axis rfl) h.right
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.rsh h.toShiftCtx (a := 0) (b := (b-a)) (.inl rfl) n))) ?_))
    have lowBit := Nock.low h.toShiftCtx (a := 0) (b := b-a) (.inl rfl) n
    unfold roundUp
    split
    · rename_i eq
      rw [eq] at lowBit
      exact .yes (.same .const (.push (.call (.axis rfl) h.low
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (lowBit)))) (.axis rfl)
    · rename_i nz
      exact .no (.diff .const (.push (.call (.axis rfl) h.low
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (lowBit)))
        (fun eq => nz (Noun.atom.inj eq.symm))) (.inc (.axis rfl))

theorem ceil_bias (n d : Nat) (p : 0 < d) : (n + (d-1))/d = roundUp n d := by
  have h := Nat.div_add_mod' n d
  have lt := Nat.mod_lt n p
  unfold roundUp
  split <;> apply Nat.div_eq_of_lt_le <;> try simp only [Nat.succ_mul]
  all_goals omega

/-- Summaries for sub, rsh and end produce an owned atom. Zero is
    immediate, so skipping u3z on the null remainder is sound. -/
def rigSlow (u : RigCode) (a n b : Nat) : Op H Ref := do
  if a > b then
    let d ← mint (a-b)
    taking R u.dl d (left R mint lshCode 0 (a-b) n nul)
  else
    let d ← mint (b-a)
    let k := scale 0 (b-a)
    let q ← mint (n/k)
    if n%k = 0 then
      if u.dr then R.u3z d
      pure q
    else
      let f ← mint (n%k)
      R.u3z q
      let z ← mint (n/k+1)
      if u.df then R.u3z f
      if u.dr then R.u3z d
      pure z

def rig (u : RigCode) (w : Nat) : Worker H
  | .atom .., _ => pure nul
  | .cell _ (.atom a i) (.atom n j), .atom b l =>
    if a = b then retainIf R u.share (.atom n j)
    else if i = 0 ∧ j = 0 ∧ l = 0 ∧ a < w ∧ b < w ∧
        (a ≤ b ∨ blocks 0 n + (a-b) ≤ 64) then
      if a ≥ b then mint ((n <<< (a-b)) % 2^64)
      else mint (((n + (if u.round then 2^(b-a)-1 else 0)) % 2^64) >>> (b-a))
    else rigSlow R mint u a n b
  | _, _ => failure

variable {R mint} {rs : List Ref} {s : H} {a n b : Nat}

theorem slow_run (M : AtomLaws R mint) (own : Own R s rs) (ne : a ≠ b)
    (direct : a-b < R.wordMod/2) (fit : a-b + blocks 0 n < R.wordMod) :
    Returns R s (rigSlow R mint rigCode a n b) (.atom (resized a n b)) rs := by
  rw [resized,ite_eq_right ne,rigSlow]
  split
  · obtain ⟨d,t,run,_,held⟩ := M.finish own (a-b)
    obtain ⟨x,u,done,v,post⟩ := C.consume M.toLaws (left_run M held direct fit nul)
    exact ⟨x,u,by simp only [StateT.run_bind,run]; exact done,v,post⟩
  let k := scale 0 (b-a)
  obtain ⟨d,t,run,_,held⟩ := M.finish own (b-a)
  obtain ⟨q,v,qr,qv,qh⟩ := M.finish held (n/k)
  by_cases z : n%k = 0
  · obtain ⟨_,dr,post⟩ := M.lose qh.swap
    unfold k at *
    exact ⟨_,_,by simp [rigCode,StateT.run_bind,run,qr,z,dr],by simpa [roundUp,z] using qv,post⟩
  obtain ⟨f,_,fr,_,fh⟩ := M.finish qh (n%k)
  obtain ⟨_,lose,rem⟩ := M.lose fh.swap
  obtain ⟨x,_,xr,xv,xh⟩ := M.finish rem (n/k+1)
  obtain ⟨_,dropF,tmp⟩ := M.lose xh.swap
  obtain ⟨_,dropD,post⟩ := M.lose tmp.swap
  unfold k at *
  exact ⟨_,_,by simp [rigCode,StateT.run_bind,run,qr,z,fr,lose,xr,dropF,dropD],
    by simpa [roundUp,z] using xv,post⟩

theorem rig_correct {e ctx : Noun} {cor : Ref} (M : AtomLaws R mint) (h : Nock.PackCtx e ctx)
    (g : Nock.HasGth ctx) (own : Own R s rs) (live : Live rs cor) (w : Nat) (arch : w ≤ 64)
    (canon : ∀ i, Live rs (.atom n i) → i = 0 → n < 2^63)
    (direct : a-b < R.wordMod/2) (fit : a-b + blocks 0 n < R.wordMod)
    (core : cor.val = Battery.rig ◃ ((.atom a ◃ .atom n) ◃ .atom b) ◃ e ◃ ctx) :
    rigCode.print = rigFile ∧
    Equivalent R s (two R (rig R mint rigCode w) cor) rs cor.val Battery.rig := by
  refine ⟨exact_rig,Entry.replace
    (Entry.binaryJet_eq M.toLaws own live core _ ?_) (two_ok R M.toLaws own live core _)⟩
  intro x y hx _ vx vy
  obtain ⟨_,_,_,rfl,va,vn⟩ := Entry.asCell vx
  obtain ⟨_,rfl⟩ := Entry.atom va
  obtain ⟨_,rfl⟩ := Entry.atom vn
  obtain ⟨_,rfl⟩ := Entry.atom vy
  refine agree ?_ (rig_eval h g a n b)
  rw [rig]
  split
  · rename_i eq
    obtain ⟨_,gain,held⟩ := M.gain own hx.tail
    rw [resized,ite_eq_left eq]
    exact ⟨_,_,gain,rfl,held⟩
  rename_i ne
  split
  · rename_i fast
    obtain ⟨_,cat,_,ha,hb,safe⟩ := fast
    rw [resized,ite_eq_right ne]
    split
    · rename_i ge
      rw [ite_eq_left (by omega : a > b),Nat.shiftLeft_eq]
      have len : blocks 0 n ≤ 64-(a-b) := by omega
      have small := (blocks_le _ _ _).mp len
      simp only [scale,Nat.pow_zero,Nat.one_mul] at small ⊢
      have bound := Nat.mul_lt_mul_of_pos_right small (Nat.two_pow_pos (a-b))
      rw [← Nat.pow_add, Nat.sub_add_cancel (by omega : a-b ≤ 64)] at bound
      rw [Nat.mod_eq_of_lt bound]
      exact M.finish own _
    · rename_i lt
      rw [ite_eq_right (by omega : ¬ a > b),Nat.shiftRight_eq_div_pow]
      have ns := canon _ hx.tail cat
      have ds := Nat.pow_le_pow_right (by decide : 0 < 2) (by omega : b-a ≤ 63)
      have room : n + (2^(b-a)-1) < 2^64 := by omega
      simp only [rigCode,ite_true,scale,Nat.pow_zero,Nat.one_mul,Nat.mod_eq_of_lt room,
        ceil_bias _ _ (Nat.two_pow_pos _)]
      exact M.finish own _
  exact slow_run M own ne direct fit

theorem rig_atom_correct {e ctx : Noun} {cor : Ref} (M : AtomLaws R mint)
    (own : Own R s rs) (live : Live rs cor) (w : Nat)
    (core : cor.val = Battery.rig ◃ (.atom a ◃ .atom b) ◃ e ◃ ctx) :
    Equivalent R s (two R (rig R mint rigCode w) cor) rs cor.val Battery.rig := by
  refine Entry.replace (Entry.binaryJet_eq M.toLaws own live core _ ?_) (two_ok R M.toLaws own live core _)
  intro x y _ _ vx _
  obtain ⟨_,rfl⟩ := Entry.atom vx
  exact agree (result := 0) ⟨nul,s,rfl,rfl,own.nul⟩ (.yes (.no (.atom (.axis rfl)) .const) .const)

end Jets.Fragment.LayerC
