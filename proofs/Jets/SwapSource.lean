import Jets.Comparisons
import Jets.RepSource

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

structure SwpCode where
  reverse : Bool
  single : Bool
  da : Bool
  db : Bool

def swpCode : SwpCode := ⟨true, true, true, true⟩

def SwpCode.print (u : SwpCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n" ++
    ascii% "u3_noun\nu3qc_swp(u3_atom a,\n         u3_atom b)\n{\n" ++
    ascii% "  if ( !_(u3a_is_cat(a)) || (a >= u3a_word_bits) ) {\n    return u3m_bail(c3__fail);\n  }\n" ++
    ascii% "  c3_g a_g = a;\n  c3_w len_w = u3r_met(a_g, b);\n  u3i_slab sab_u;\n" ++
    ascii% "  u3i_slab_bare(&sab_u, a_g, len_w);\n\n  for (c3_w i = 0; i < len_w; i++) {\n" ++
    ascii% "    u3r_chop(a_g, " ++
    (if u.single then ascii% "i, 1," else ascii% "i, 2,") ++
    ascii% " " ++
    (if u.reverse then ascii% "len_w - i - 1" else ascii% "i") ++
    ascii% ", sab_u.buf_w, b);\n  }\n         \n  return u3i_slab_mint(&sab_u);\n}\n\nu3_noun\n" ++
    ascii% "u3wc_swp(u3_noun cor)\n{\n  u3_noun a, b;\n  u3x_mean(cor, {u3x_sam_2, &a}, {u3x_sam_3, &b});\n\n" ++
    ascii% "  if (  (c3n == u3ud(a))\n     || (c3n == u3ud(b)) )\n  {\n    return u3m_bail(c3__exit);\n  }\n\n" ++
    ascii% "  return u3qc_swp(a, b);\n }\n\nu3_noun\nu3kc_swp(u3_atom a,\n         u3_atom b)\n{\n" ++
    ascii% "  u3_noun pro = u3qc_swp(a, b);\n  " ++
    (if u.da then ascii% "u3z(a);" else []) ++
    ascii% " " ++
    (if u.db then ascii% "u3z(b);" else []) ++
    ascii% "\n  return pro;\n}\n"

def swpFile : Bytes := source% "c/swp.c"
set_option maxRecDepth 16000 in
theorem exact_swp : swpCode.print = swpFile := by rfl

structure SwapArms (c : Noun) : Prop where
  split : Nock.slot 330 c = some Battery.mkRip
  flip : Nock.slot 3128703 c = some Battery.mkFlop
  homo : Nock.slot 1564411 c = some Battery.mkHomo
  join : Nock.slot 1343 c = some Battery.mkRep

def swapped (a n : Nat) := fixed a 1 (items a 1 n).reverse

variable {e ctx : Noun}
theorem swp_eval (h : Nock.PackCtx e ctx) (arms : SwapArms (e ◃ ctx)) (a n : Nat) :
    Nock.Eval (Battery.swp ◃ (.atom a ◃ .atom n) ◃ e ◃ ctx) Battery.swp (.atom (swapped a n)) := by
  have done := rep_eval h (a := a) (b := 1) (bit := .atom a) (.inr ⟨rfl,rfl⟩)
    (items a 1 n).reverse
  rw [List.map_reverse] at done
  exact (.push (.call (.axis rfl) arms.join
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) arms.flip
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) arms.split
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (rip_eval h (a := a) (b := 1) (.inr ⟨rfl,rfl⟩) (by decide) n)))) (.axis rfl) rfl) rfl (Nock.flop ((items a 1 n).map Noun.atom) _ arms.homo))))) (.axis rfl) rfl) rfl (done)))

/-- A fresh slab filled high to low. The pair is the next exclusive
    upper bound and the initialized suffix normalized to offset zero. -/
def reverseLoop (u : SwpCode) (a n len : Nat) : Nat → Option (Nat × Nat)
  | 0 => some (len,0)
  | i+1 => do
    let (hi,v) ← reverseLoop u a n len i
    let dst := if u.reverse then len-i-1 else i
    guard (dst + (if u.single then 1 else 2) = hi ∧ i < len)
    pure (dst,n / scale a i % scale a 1 + v * scale a 1)

theorem reverse_loop (a n len i : Nat) (bound : i ≤ len) :
    reverseLoop swpCode a n len i = some (len-i,fixed a 1 (digits a 1 n i).reverse) := by
  induction i with
  | zero => simp [reverseLoop,digits,fixed,Jets.pack]
  | succ i ih =>
    rw [reverseLoop,ih (by omega)]
    simp [swpCode,guard,show len-i-1+1=len-i by omega,show i < len by omega,digits,
      fixed,Jets.pack,show len-(i+1)=len-i-1 by omega]

theorem pieces_one (a n : Nat) : pieces a 1 n = blocks a n := by
  have h (i : Nat) := pieces_le (by decide : 0 < 1) a n i
  simp only [Nat.mul_one,← blocks_le] at h
  exact Nat.le_antisymm ((h _).mpr (Nat.le_refl _)) ((h _).mp (Nat.le_refl _))

def swp (u : SwpCode) (w : Nat) : Worker H
  | .atom a _, .atom n _ => do
    if a ≥ w then failure
    let len := blocks a n
    let some (0,v) := reverseLoop u a n len len | failure
    mint v
  | _, _ => failure

variable {R mint} {s : H} {rs : List Ref} {a n w : Nat}

theorem swp_run (M : AtomLaws R mint) (own : Own R s rs) (valid : a < w) (n i j : Nat) :
    Returns R s (swp mint swpCode w (.atom a i) (.atom n j)) (.atom (swapped a n)) rs := by
  simp only [swp,Nat.not_le_of_lt valid,ite_false,reverse_loop _ _ _ _ (Nat.le_refl _),
    Nat.sub_self,swapped,items,pieces_one]
  exact M.finish own _

theorem swp_correct {cor : Ref} (M : AtomLaws R mint) (h : Nock.PackCtx e ctx)
    (arms : SwapArms (e ◃ ctx)) (own : Own R s rs) (live : Live rs cor)
    (valid : a < w) (core : cor.val = Battery.swp ◃ (.atom a ◃ .atom n) ◃ e ◃ ctx) :
    swpCode.print = swpFile ∧
    Equivalent R s (binaryJet R (swp mint swpCode w) cor) rs cor.val Battery.swp := by
  refine ⟨exact_swp,Entry.binaryJet_eq M.toLaws own live core _ ?_⟩
  intro x y _ _ vx vy
  obtain ⟨_,rfl⟩ := Entry.atom vx
  obtain ⟨_,rfl⟩ := Entry.atom vy
  exact agree (swp_run M own valid n _ _) (swp_eval h arms a n)

theorem swp_consume_correct (M : AtomLaws R mint) (h : Nock.PackCtx e ctx)
    (arms : SwapArms (e ◃ ctx)) {i : Nat} (own : Own R s (.atom a 0 :: .atom n i :: rs))
    (valid : a < w) :
    Equivalent R s (do
      let v ← swp mint swpCode w (.atom a 0) (.atom n i)
      if swpCode.da then R.u3z (.atom a 0)
      if swpCode.db then R.u3z (.atom n i)
      pure v) rs (Battery.swp ◃ (.atom a ◃ .atom n) ◃ e ◃ ctx) Battery.swp := by
  exact Equivalent.consumePair M.toLaws (a := .atom a 0) (b := .atom n i)
    (agree (swp_run M own valid n 0 i) (swp_eval h arms a n))

end Jets.Fragment.LayerC
