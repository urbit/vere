import Jets.ChopSource
import Jets.PackNock
import Jets.Deferred

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

structure HewCode where
  head : Bool
  tail : Bool
  offset : Bool
  next : Bool

def hewCode : HewCode := ⟨true, true, true, true⟩

def HewCode.print (u : HewCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nstatic c3_w\n" ++
    ascii% "_hew_in(c3_g     a_g,\n        c3_w   pos_w,\n        u3_atom  vat,\n        u3_noun  sam,\n" ++
    ascii% "        u3_noun* out)\n{\n  u3_noun h, t, *l, *r;\n\n  while ( c3y == u3r_cell(sam, &h, &t) ) {\n" ++
    ascii% "    *out  = u3i_defcons(&l, &r);\n    pos_w = _hew_in(a_g, pos_w, " ++
    (if u.head then ascii% "vat, h, l" else ascii% "vat, h, r") ++
    ascii% ");\n    sam   = t;\n    " ++
    (if u.tail then ascii% "out   = r" else ascii% "out   = l") ++
    ascii% ";\n  }\n\n  if ( !_(u3a_is_cat(sam)) ) {\n    return u3m_bail(c3__fail);\n  }\n\n  if ( !sam ) {\n" ++
    ascii% "    *out = 0;\n    return pos_w;\n  }\n  else {\n    c3_w     wid_w = (c3_w)sam;\n" ++
    ascii% "    c3_w     new_w = pos_w + wid_w;\n    u3i_slab sab_u;\n\n    if ( new_w < pos_w ) {\n" ++
    ascii% "      return u3m_bail(c3__fail);\n    }\n\n    u3i_slab_bare(&sab_u, a_g, wid_w);\n" ++
    ascii% "    u3r_chop(a_g, " ++
    (if u.offset then ascii% "pos_w, wid_w, 0" else ascii% "0, wid_w, 0") ++
    ascii% ", sab_u.buf_w, vat);\n\n    *out = u3i_slab_mint(&sab_u);\n    return new_w;\n  }\n}\n\nu3_noun\n" ++
    ascii% "u3qc_hew(u3_atom boq,\n         u3_atom sep,\n         u3_atom vat,\n         u3_noun sam)\n{\n" ++
    ascii% "  if ( !_(u3a_is_cat(boq)) || (boq >= u3a_word_bits) ) {\n    return u3m_bail(c3__fail);\n  }\n" ++
    ascii% "\n  if ( !_(u3a_is_cat(sep)) ) {\n    return u3m_bail(c3__fail);\n  }\n\n  u3_noun pro;\n" ++
    ascii% "  c3_w  pos_w = _hew_in((c3_g)boq, (c3_w)sep, vat, sam, &pro);\n  return u3nt(pro, boq, " ++
    (if u.next then ascii% "u3i_word(pos_w)" else ascii% "u3i_word(sep)") ++
    ascii% ");\n}\n\nu3_noun\nu3wc_hew(u3_noun cor)\n{\n  u3_atom boq, sep, vat;\n  u3_noun sam;\n  {\n" ++
    ascii% "    u3_noun pay = u3t(cor);\n    u3_noun con = u3t(pay);\n" ++
    ascii% "    u3_noun gat = u3t(con);       // outer gate\n" ++
    ascii% "    u3_noun cam = u3h(u3t(gat));  // outer sample\n    u3_noun   d = u3h(con);\n\n" ++
    ascii% "    boq = u3x_atom(u3h(d));\n    sep = u3x_atom(u3t(d));\n    vat = u3x_atom(u3t(cam));\n" ++
    ascii% "    sam = u3h(pay);\n  }\n\n  return u3qc_hew(boq, sep, vat, sam);\n}\n"

def hewFile : Bytes := source% "c/hew.c"
set_option maxRecDepth 16000 in
theorem exact_hew : hewCode.print = hewFile := by rfl

/-- The installed jet is the inner gate returned by +hew. -/
def hewBody : Noun := match Battery.hew with
  | .cell _ (.cell _ (.cell _ (.cell (.cell _ (.cell _ (.cell (.cell _ f) _))) _))) => f
  | _ => 0

def hewCtx (a p n : Nat) (bit e ctx : Noun) :=
  (Noun.atom a ◃ .atom p) ◃ Battery.hew ◃ (bit ◃ .atom n) ◃ e ◃ ctx

def widths : Noun → Nat
  | .atom x => x
  | .cell x y => widths x + widths y

def carve (a n p : Nat) : Noun → Noun
  | .atom x => .atom (n / scale a p % scale a x)
  | .cell x y => carve a n p x ◃ carve a n (p + widths x) y

variable {e ctx bit : Noun} {a p n : Nat}

theorem hew_outer (a p n : Nat) (e ctx : Noun) (bit : Noun)
    (input : bit = (.atom a ◃ .atom p) ∨ bit = .atom a ∧ p = 0) :
    Nock.Eval (Battery.hew ◃ (bit ◃ .atom n) ◃ e ◃ ctx) Battery.hew
      (hewBody ◃ 0 ◃ hewCtx a p n bit e ctx) := by
  rcases input with rfl | ⟨rfl,rfl⟩
  · exact .push (.no (.yes (.cell (.axis rfl)) .const) (.axis rfl))
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl)))
  · exact .push (.yes (.no (.atom (.axis rfl)) .const) (.pair (.axis rfl) .const))
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl)))

set_option maxHeartbeats 1000000 in
theorem hew_eval (h : Nock.PackCtx e ctx) (arm : Nock.slot 668 (e ◃ ctx) = some Battery.mkCut)
    (a p n : Nat) (bit x : Noun) :
    Nock.Eval (hewBody ◃ x ◃ hewCtx a p n bit e ctx) hewBody
      (carve a n p x ◃ .atom a ◃ .atom (p + widths x)) := by
  induction x generalizing p with
  | atom x =>
    exact .yes (.no (.atom (.axis rfl)) .const)
      (.pair (.push (.call (.axis rfl) arm
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.pair (.seq (.axis rfl) (.pair (.axis rfl) (.axis rfl))) (.axis rfl))) (.axis rfl) rfl) rfl (Nock.cut h a p x n))) (.pair (.axis rfl) (.push (.call (.axis rfl) h.mul.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.add h.mul.2.2 p x)))))
  | cell x y ih it =>
    rw [widths,← Nat.add_assoc,carve]
    exact .no (.yes (.cell (.axis rfl)) .const)
      (.seq (.axis rfl)
      (.push (.seq (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (ih p)))
      (.seq (.set (.axis rfl) (.axis rfl) rfl)
      (.seq (.pair (.axis rfl) (.axis rfl))
      (.seq (.axis rfl)
      (.push (.seq (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (it (p+widths x))))
      (.seq (.set (.axis rfl) (.axis rfl) rfl)
      (.seq (.pair (.axis rfl) (.axis rfl))
        (.pair (.pair (.axis rfl) (.axis rfl)) (.axis rfl))))))))))

def smallWidths (limit : Nat) : Noun → Prop
  | .atom x => x < limit/2
  | .cell x y => smallWidths limit x ∧ smallWidths limit y

/-- Each recursive invocation fills exactly one output hole. A new cell
    stays pending throughout both calls. Sealing transfers both results. -/
def hewIn (u : HewCode) (a n p : Nat) : Noun → Op H (Ref × Nat)
  | .atom x => do
    if x ≥ R.wordMod/2 then failure
    if x = 0 then return (nul,p)
    if p+x ≥ R.wordMod then failure
    let v ← finalize mint (oneSlab a (if u.offset then p else 0) x n)
    pure (v,p+x)
  | .cell x y => do
    let i ← R.reserve
    let (l,q) ← hewIn u a n p x
    let (r,t) ← hewIn u a n q y
    if u.head = u.tail then
      let (h,d) := if u.head then (l,r) else (r,l)
      R.sealCell i h d
      pure (.cell i h d,t)
    else failure

variable {R mint} {s : H} {rs : List Ref}
structure HewLaws (R : Runtime H) (mint : Mint H) : Prop extends AtomLaws R mint, DeferredLaws R where
  stable : ∀ {s t r x}, (mint x).run s = some (r,t) → R.pending t = R.pending s

theorem hew_loop (M : HewLaws R mint) (own : Own R s rs) (a n : Nat) (x : Noun)
    (small : smallWidths R.wordMod x) (fit : p + widths x < R.wordMod) :
    ∃ r t, (hewIn R mint hewCode a n p x).run s = some ((r,p+widths x),t) ∧
      r.val = carve a n p x ∧ Own R t (r::rs) ∧ R.pending t = R.pending s := by
  induction x generalizing p s rs with
  | atom x =>
    rw [smallWidths] at small
    rw [widths] at fit
    by_cases z : x = 0
    · subst x
      exact ⟨nul,s,by simp [hewIn,widths,Nat.not_le_of_lt small],
        by simp [carve,scale_zero,Nat.mod_one,nul,Ref.val],own.nul,rfl⟩
    obtain ⟨_,_,run,val,post⟩ := M.finish own (n / scale a p % scale a x)
    exact ⟨_,_,by simp [hewIn,hewCode,widths,Nat.not_le_of_lt small,z,Nat.not_le_of_lt fit,
      Jets.one_ok,finalize,run],val,post,M.stable run⟩
  | cell x y ih it =>
    rw [smallWidths] at small
    rw [widths,← Nat.add_assoc] at fit
    obtain ⟨i,t,res,held,pend,_,_⟩ := M.reserve own
    obtain ⟨l,v,run,vl,hl,pl⟩ := ih held small.1 (p := p) (by omega)
    obtain ⟨r,z,run',vr,hr,pr⟩ := it hl small.2 fit
    obtain ⟨u,sealed,post,done⟩ := M.sealCell (pr.trans (pl.trans pend)) hr.swap
    exact ⟨_,_,by simp [hewIn,show hewCode.head = true from rfl,show hewCode.tail = true from rfl,StateT.run_bind,res,run,run',sealed,widths,Nat.add_assoc],
      by simp [Ref.val,vl,vr,carve],post,done⟩

def hew (R : Runtime H) (mint : Mint H) (u : HewCode) (w : Nat) (cor : Ref) : Op H Ref := do
  let .cell _ (.cell sam (.cell (.cell (.atom a) (.atom p))
    (.cell _ (.cell (.cell _ (.atom n)) _)))) := (← R.read cor).val | failure
  if a ≥ w ∨ p ≥ R.wordMod/2 then failure
  let (r,q) ← hewIn R mint u a n p sam
  let z ← R.u3i_word (if u.next then q else p)
  let d ← R.u3nc (.atom a 0) z
  R.u3nc r d

theorem hew_correct {cor : Ref} {w : Nat} {x : Noun} (M : HewLaws R mint)
    (h : Nock.PackCtx e ctx) (arm : Nock.slot 668 (e ◃ ctx) = some Battery.mkCut)
    (own : Own R s rs) (live : Live rs cor) (valid : a < w) (direct : p < R.wordMod/2)
    (small : smallWidths R.wordMod x) (fit : p + widths x < R.wordMod)
    (core : cor.val = hewBody ◃ x ◃ hewCtx a p n bit e ctx) :
    hewCode.print = hewFile ∧
    Equivalent R s (hew R mint hewCode w cor) rs cor.val hewBody := by
  obtain ⟨r,t,run,val,held,_⟩ := hew_loop M own a n x small fit
  obtain ⟨j,v,word,after⟩ := M.word held fit
  have credit : Own R v (.atom a 0 :: .atom (p+widths x) j :: r :: rs) := after
  obtain ⟨k,z,first,fr⟩ := M.cons credit
  obtain ⟨l,u,last,post⟩ := M.cons fr.swap
  refine ⟨exact_hew,agree ?_ (core.symm ▸ hew_eval h arm a p n bit x)⟩
  exact ⟨_,_,by simp [hew,StateT.run_bind,M.read own live,core,hewCtx,Nat.not_le_of_lt valid,
    Nat.not_le_of_lt direct,run,show hewCode.next = true from rfl,word,first,last],
    by simp [Ref.val,val],post⟩

end Jets.Fragment.LayerC
