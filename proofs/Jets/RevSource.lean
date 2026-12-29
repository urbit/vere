import Jets.SwapSource

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

structure RevCode where
  pad : Bool
  take : Bool
  consume : Bool
  da : Bool
  db : Bool
  dc : Bool

def revCode : RevCode := ⟨true, true, true, true, true, true⟩

def RevCode.print (u : RevCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n" ++
    ascii% "  u3_noun\n  u3qc_rev(u3_atom boz,\n           u3_atom len,\n           u3_atom dat)\n  {\n" ++
    ascii% "    if ( !_(u3a_is_cat(boz)) || (boz >= u3a_word_bits) ||\n         !_(u3a_is_cat(len)) ) {\n" ++
    ascii% "      return u3m_bail(c3__fail);\n    }\n\n    dat = u3qc_end(boz, len, dat);\n" ++
    ascii% "    c3_w met = u3r_met(boz, dat);\n    return " ++
    (if u.consume then ascii% "u3kc_lsh" else ascii% "u3qc_lsh") ++
    ascii% "(boz, " ++
    (if u.pad then ascii% "(len - met)" else ascii% "len") ++
    ascii% ", " ++
    (if u.take then ascii% "u3kc_swp" else ascii% "u3qc_swp") ++
    ascii% "(boz, dat));\n  }\n\n  u3_noun\n  u3wc_rev(u3_noun cor)\n  {\n    u3_noun boz, len, dat;\n\n" ++
    ascii% "    boz = u3h(u3h(u3t(cor)));\n    len = u3h(u3t(u3h(u3t(cor))));\n" ++
    ascii% "    dat = u3t(u3t(u3h(u3t(cor))));\n\n    if ( (c3n == u3ud(boz)) ||\n" ++
    ascii% "         (c3n == u3ud(len)) ||\n         (c3n == u3ud(dat)) )\n    {\n" ++
    ascii% "      return u3m_bail(c3__exit);\n    } else {\n      return u3qc_rev(boz, len, dat);\n    }\n" ++
    ascii% "  }\n\n  u3_noun\n  u3kc_rev(u3_atom boz,\n           u3_atom len,\n           u3_atom dat)\n  {\n" ++
    ascii% "    u3_noun res = u3qc_rev(boz, len, dat);\n    " ++
    (if u.da then ascii% "u3z(boz);" else []) ++
    ascii% " " ++
    (if u.db then ascii% "u3z(len);" else []) ++
    ascii% " " ++
    (if u.dc then ascii% "u3z(dat);" else []) ++
    ascii% "\n    return res;\n  }\n"

def revFile : Bytes := source% "c/rev.c"
set_option maxRecDepth 16000 in
theorem exact_rev : revCode.print = revFile := by rfl

def padded (a b n : Nat) :=
  let m := n % scale a b
  swapped a m * scale a (b - blocks a m)

theorem rev_eval {e ctx : Noun} (h : Nock.PackCtx e ctx) (arms : SwapArms (e ◃ ctx))
    (arm : Nock.slot 2678 (e ◃ ctx) = some Battery.mkSwp) (a b n : Nat) :
    Nock.Eval (Battery.rev ◃ (.atom a ◃ .atom b ◃ .atom n) ◃ e ◃ ctx)
      Battery.rev (.atom (padded a b n)) := by
  let m := n % scale a b
  have le : blocks a m ≤ b := (blocks_le _ _ _).mpr (Nat.mod_lt _ (Nat.two_pow_pos _))
  exact .seq (.set (.push (.call (.axis rfl) h.low
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.pair (.axis rfl) (.axis rfl))) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.low h.toShiftCtx (a := a) (b := b) (.inl rfl) n))) (.axis rfl) rfl)
    (.push (.call (.axis rfl) h.left
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.pair (.axis rfl) (.push (.call (.axis rfl) h.dvr.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) h.met
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.met h.toShiftCtx h.right a m))))) (.axis rfl) rfl) rfl (Nock.sub h.mul.2.2 b (blocks a m) le))))) (.seq (.axis rfl) (.push (.call (.axis rfl) arm
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (swp_eval h arms a m))))) (.axis rfl) rfl) rfl (Nock.lsh h.toShiftCtx (a := a) (b := (b - blocks a m)) (.inl rfl) (swapped a m))))

def taking (drop : Bool) (x : Ref) (op : Op H Ref) : Op H Ref := do
  let y ← op
  if drop then R.u3z x
  pure y

def rev (u : RevCode) (w : Nat) : Worker H
  | .atom a _, .cell _ (.atom b _) (.atom n i) => do
    if a ≥ w ∨ b ≥ R.wordMod/2 then failure
    let x ← low R mint endCode a b n (.atom n i)
    let .atom m _ := x | failure
    let d := if u.pad then b - blocks a m else b
    let y ← taking R u.take x (swp mint swpCode w (.atom a 0) x)
    let .atom v _ := y | failure
    taking R u.consume y (left R mint lshCode a d v y)
  | _, _ => failure

variable {R mint} {s : H} {rs : List Ref} {a b n i : Nat}

theorem low_run (M : AtomLaws R mint) (own : Own R s rs) (hx : Live rs (.atom n i))
    (fit : blocks a n < R.wordMod) (b : Nat) :
    Returns R s (low R mint endCode a b n (.atom n i)) (.atom (n % scale a b)) rs := by
  change Returns R s (u3qc_end R mint a b n (.atom n i)) _ _
  by_cases ge : blocks a n ≤ b
  · obtain ⟨t,gain,post⟩ := M.gain own hx
    rw [Nat.mod_eq_of_lt ((blocks_le _ _ _).mp ge)]
    exact ⟨_,t,by simp [u3qc_end,ge,gain],rfl,post⟩
  have small : ¬ b ≥ R.wordMod := by omega
  by_cases z : b = 0
  · subst b
    exact ⟨nul,s,by simp [u3qc_end,small,ge],by simp [scale_zero,Nat.mod_one,nul,Ref.val],own.nul⟩
  simp [u3qc_end,small,ge,z,Jets.one_ok,scale_zero,finalize]
  exact M.finish own _

theorem left_run (M : AtomLaws R mint) (own : Own R s rs) (direct : b < R.wordMod/2)
    (fit : b + blocks a n < R.wordMod) (x : Ref) :
    Returns R s (left R mint lshCode a b n x) (.atom (n * scale a b)) rs := by
  change Returns R s (u3qc_lsh R mint a b n x) _ _
  by_cases zero : n = 0
  · subst n
    exact ⟨nul,s,by simp [u3qc_lsh,blocks,Nat.not_le_of_lt direct],by simp [Ref.val,nul],own.nul⟩
  have nz : blocks a n ≠ 0 := by simp [blocks,zero]
  simp only [u3qc_lsh,Nat.not_le_of_lt direct,Nat.not_le_of_lt fit,nz,ite_false,left_ok,finalize]
  exact M.finish own _

theorem rev_run {w : Nat} (M : AtomLaws R mint) (own : Own R s rs)
    (live : Live rs (.atom n i)) (valid : a < w) (direct : b < R.wordMod/2)
    (fit : blocks a n < R.wordMod)
    (space : let m := n % scale a b; b - blocks a m + blocks a (swapped a m) < R.wordMod)
    (j k l : Nat) : Returns R s (rev R mint revCode w (.atom a j)
      (.cell k (.atom b l) (.atom n i))) (.atom (padded a b n)) rs := by
  let m := n % scale a b
  obtain ⟨x,t,cut,vx,held⟩ := low_run M own live fit b
  obtain ⟨j,rfl⟩ := Entry.atom vx
  have swap : Returns R t (taking R true (.atom m j) (swp mint swpCode w (.atom a 0) (.atom m j)))
      (.atom (swapped a m)) rs := C.consume M.toLaws (swp_run M held valid m 0 j)
  obtain ⟨z,u,run,vz,post⟩ := swap
  obtain ⟨l,rfl⟩ := Entry.atom vz
  have done : Returns R u (taking R true (.atom (swapped a m) l)
      (left R mint lshCode a (b-blocks a m) (swapped a m) (.atom (swapped a m) l)))
      (.atom (padded a b n)) rs :=
    C.consume M.toLaws (left_run M post (by omega) space _)
  obtain ⟨_,_,last,v,final⟩ := done
  refine ⟨_,_,?_,v,final⟩
  unfold m at run last
  simp [rev,revCode,Nat.not_le_of_lt valid,Nat.not_le_of_lt direct,StateT.run_bind,cut,run,last]

theorem rev_correct {e ctx : Noun} {cor : Ref} {w : Nat}
    (M : AtomLaws R mint) (h : Nock.PackCtx e ctx) (arms : SwapArms (e ◃ ctx))
    (arm : Nock.slot 2678 (e ◃ ctx) = some Battery.mkSwp)
    (own : Own R s rs) (live : Live rs cor) (valid : a < w) (direct : b < R.wordMod/2)
    (fit : blocks a n < R.wordMod)
    (space : let m := n % scale a b; b - blocks a m + blocks a (swapped a m) < R.wordMod)
    (core : cor.val = Battery.rev ◃ (.atom a ◃ .atom b ◃ .atom n) ◃ e ◃ ctx) :
    revCode.print = revFile ∧ swpCode.print = swpFile ∧ endCode.print = endFile ∧
    lshCode.print = lshFile ∧
    Equivalent R s (two R (rev R mint revCode w) cor) rs cor.val Battery.rev := by
  refine ⟨exact_rev,exact_swp,exact_end,exact_lsh,Entry.replace
    (Entry.binaryJet_eq M.toLaws own live core _ ?_) (two_ok R M.toLaws own live core _)⟩
  intro k y _ hy vk vy
  obtain ⟨_,rfl⟩ := Entry.atom vk
  obtain ⟨_,_,_,rfl,vb,vn⟩ := Entry.asCell vy
  obtain ⟨_,rfl⟩ := Entry.atom vb
  obtain ⟨i,rfl⟩ := Entry.atom vn
  refine agree ?_ (rev_eval h arms arm a b n)
  exact rev_run M own hy.tail valid direct fit space _ _ _

theorem rev_consume_correct {e ctx : Noun} {w : Nat}
    (M : AtomLaws R mint) (h : Nock.PackCtx e ctx) (arms : SwapArms (e ◃ ctx))
    (arm : Nock.slot 2678 (e ◃ ctx) = some Battery.mkSwp)
    (own : Own R s (.atom a 0 :: .atom b 0 :: (.atom n i) :: rs)) (valid : a < w) (direct : b < R.wordMod/2)
    (fit : blocks a n < R.wordMod)
    (space : let m := n % scale a b; b - blocks a m + blocks a (swapped a m) < R.wordMod) :
    Equivalent R s (release3 R revCode.da revCode.db revCode.dc
      (rev R mint revCode w (.atom a 0) (.cell 0 (.atom b 0) (.atom n i))) (.atom a 0) (.atom b 0) (.atom n i))
      rs (Battery.rev ◃ (.atom a ◃ .atom b ◃ .atom n) ◃ e ◃ ctx) Battery.rev := by
  exact agree (release3_ok R M.toLaws (rev_run M own (.root (by simp)) valid direct fit space 0 0 0))
    (rev_eval h arms arm a b n)

end Jets.Fragment.LayerC
