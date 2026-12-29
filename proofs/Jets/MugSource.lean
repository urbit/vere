import Jets.MukSource
import Jets.LogicSource
import Jets.PackNock

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

structure MugCode where
  sam : Bool

def mugCode : MugCode := ⟨true⟩

def MugCode.print (u : MugCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n  u3_noun\n" ++
    ascii% "  u3wc_mug(u3_noun cor)\n  {\n    u3_noun sam;\n\n    if ( u3_none == (sam = u3r_at(" ++
    (if u.sam then ascii% "u3x_sam" else ascii% "u3x_con_sam") ++
    ascii% ", cor)) ) {\n      return u3m_bail(c3__exit);\n    } else {\n      return u3r_mug(sam);\n    }\n" ++
    ascii% "  }\n"

def mugFile : Bytes := source% "c/mug.c"
set_option maxRecDepth 16000 in
theorem exact_mug : mugCode.print = mugFile := by rfl

abbrev Hash32 := Nat → Nat → Nat → Nat

def foldHash (v : Nat) := v / scale 0 31 ^^^ v % scale 0 31

def retry (hashFn : Hash32) (fallback key : Nat) : Nat → Nat → Nat
  | 0, _ => fallback
  | i+1, seed =>
    let v := foldHash (hashFn seed (blocks 3 key) key)
    if v = 0 then retry hashFn fallback key i (seed+1) else v

/-- Runtime summary for u3r_mug. Memoization is invisible to caller roots. -/
def digest (hashFn : Hash32) : Noun → Nat
  | .atom key => retry hashFn 0x7fff key 8 0xcafebabe
  | .cell x y =>
    let a := digest hashFn x
    let b := digest hashFn y
    retry hashFn 0xfffe (b * scale 5 (blocks 5 a) + a) 8 0xdeadbeef

def mugArms := Nock.body Battery.mug
def mum := (Nock.slot 61 mugArms).getD 0
def retryLoop := Nock.body ((Nock.slot 31 mum).getD 0)

structure MugCtx (e ctx : Noun) (hashFn : Hash32) : Prop extends Nock.PackCtx e ctx where
  muk : Nock.slot 12216 (e ◃ ctx) = some Battery.mkMuk
  mix : Nock.slot 188 (e ◃ ctx) = some Battery.mkMix
  hash : ∀ s l k, Nock.Eval (Battery.muk ◃ (.atom s ◃ .atom l ◃ .atom k) ◃ e ◃ ctx)
    Battery.muk (.atom (hashFn s l k))

variable {e ctx : Noun} {hashFn : Hash32} (h : MugCtx e ctx hashFn)
include h
set_option maxHeartbeats 2000000

private theorem retry_eval (x : Noun) (fal key i j seed : Nat) (len : i+j=8) :
    Nock.Eval (retryLoop ◃ .atom i ◃ .atom (blocks 3 key) ◃ mum ◃
      (.atom seed ◃ .atom fal ◃ .atom key) ◃ mugArms ◃ Battery.mug ◃ x ◃ e ◃ ctx)
      retryLoop (.atom (retry hashFn fal key j seed)) := by
  induction j generalizing i seed with
  | zero =>
    obtain rfl : i = 8 := by omega
    exact .yes (.same .const (.axis rfl)) (.axis rfl)
  | succ j ih =>
    let v := hashFn seed (blocks 3 key) key
    refine .no (.diff .const (.axis rfl) (fun eq => (by omega : 8 ≠ i) (Noun.atom.inj eq)))
      (.push (.push (.call (.axis rfl) h.muk
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.pair (.axis rfl) (.axis rfl))) (.axis rfl) rfl) rfl (h.hash seed (blocks 3 key) key)))
        (.push (.push (.call (.axis rfl) h.mix
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.push (.call (.axis rfl) h.right
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.rsh h.toShiftCtx (a := 0) (b := 31) (.inl rfl) v)))) (.seq (.axis rfl) (.push (.call (.axis rfl) h.low
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.low h.toShiftCtx (a := 0) (b := 31) (.inl rfl) v))))) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .different (v / scale 0 31) (v % scale 0 31)))) ?_))
    rw [retry]
    dsimp only
    split
    · rename_i eq
      exact .yes (.same .const (.axis (congrArg (fun n => some (Noun.atom n)) eq)))
        (.call (.set (.inc (.axis rfl)) (.set (.inc (.axis rfl)) (.axis rfl) rfl) rfl)
          rfl (ih (i+1) (seed+1) (by omega)))
    · rename_i nz
      exact .no (.diff .const (.axis rfl) (fun eq => nz (Noun.atom.inj eq.symm))) (.axis rfl)

private theorem mum_eval (x : Noun) (seed fal key : Nat) :
    Nock.Eval (mum ◃ (.atom seed ◃ .atom fal ◃ .atom key) ◃ mugArms ◃ Battery.mug ◃ x ◃ e ◃ ctx)
      mum (.atom (retry hashFn fal key 8 seed)) :=
  .push (.push (.call (.axis rfl) h.met
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.met h.toShiftCtx h.right 3 key)))
    (.push .const (.push .const (.call (.axis rfl) rfl (retry_eval h x fal key 0 8 seed rfl))))

private theorem digest_eval (x : Noun) :
    Nock.Eval (mugArms ◃ Battery.mug ◃ x ◃ e ◃ ctx) ((Nock.slot 2 mugArms).getD 0)
      (.atom (digest hashFn x)) := by
  induction x with
  | atom n =>
    exact .yes (.no (.atom (.axis rfl)) .const)
      (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
        (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) .const)
          (.axis rfl))) (.axis rfl) rfl) rfl (mum_eval h (.atom n) 0xcafebabe 0x7fff n)))
  | cell x y ix iy =>
    let a := digest hashFn x
    let b := digest hashFn y
    exact .no (.yes (.cell (.axis rfl)) .const)
      (.push (.push (.call (.axis rfl) h.cat
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl ix)) (.seq (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl iy)))) (.axis rfl) rfl) rfl (Nock.cat h.toPackCtx 5 a b)))
        (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
          (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) .const)
            (.axis rfl))) (.axis rfl) rfl) rfl
            (mum_eval h (x ◃ y) 0xdeadbeef 0xfffe (b * scale 5 (blocks 5 a) + a)))))

theorem mug_eval (x : Noun) :
    Nock.Eval (Battery.mug ◃ x ◃ e ◃ ctx) Battery.mug (.atom (digest hashFn x)) :=
  .push .const (.call (.axis rfl) rfl (digest_eval h x))

omit h

theorem withMurmur (c : MukCtx e ctx) (arm : Nock.slot 12216 (e ◃ ctx) = some Battery.mkMuk) :
    MugCtx e ctx murmur :=
  ⟨c.toPackCtx,arm,c.mix,muk_eval c⟩

private theorem avalanche_bound (x : Nat) : avalanche x < 2^32 := by
  have last (y : Nat) : smear (truncate32 y) 16 < 2^32 := by
    have lt : truncate32 y < 2^32 := Nat.mod_lt _ (by decide : 0 < scale 5 1)
    exact Nat.xor_lt_two_pow lt (Nat.lt_of_le_of_lt (Nat.div_le_self _ _) lt)
  exact last _

private theorem retry_range (key fal steps seed : Nat) (lo : 0 < fal) (hi : fal < 2^31) :
    0 < retry murmur fal key steps seed ∧ retry murmur fal key steps seed < 2^31 := by
  induction steps generalizing seed with
  | zero => exact ⟨lo,hi⟩
  | succ i ih =>
    rw [retry]
    dsimp only
    split
    · exact ih _
    · rename_i nz
      have small : murmur seed (blocks 3 key) key < 2^32 := avalanche_bound _
      refine ⟨Nat.pos_of_ne_zero nz,Nat.xor_lt_two_pow ?_ (Nat.mod_lt _ (by decide))⟩
      rw [Nat.div_lt_iff_lt_mul (by decide : 0 < scale 0 31)]
      exact Nat.lt_trans small (by decide)

theorem digest_range (x : Noun) : 0 < digest murmur x ∧ digest murmur x < 2^31 := by
  cases x <;> rw [digest] <;> exact retry_range _ _ _ _ (by decide) (by decide)

/-- The runtime hashes a canonical byte sequence. For a cell the first
    child contributes exactly four bytes, followed by the second child. -/
def mugValue : Noun → Nat
  | .atom n => retry murmur 0x7fff n 8 0xcafebabe
  | .cell x y => retry murmur 0xfffe (mugValue y * 2^32 + mugValue x) 8 0xdeadbeef

theorem mug_value (x : Noun) : mugValue x = digest murmur x := by
  induction x with
  | atom => rfl
  | cell x y ix iy =>
    obtain ⟨lo,hi⟩ := digest_range x
    have le := (blocks_le 5 (digest murmur x) 1).mpr (Nat.lt_trans hi (by decide))
    have pos : 0 < blocks 5 (digest murmur x) := by simp [blocks,Nat.ne_of_gt lo]
    rw [mugValue,ix,iy,digest]
    dsimp only
    rw [show blocks 5 (digest murmur x) = 1 by omega]
    rfl

def mug (u : MugCode) (cor : Ref) : Op H Ref :=
  if u.sam then unaryJet R (fun x => pure (.atom (mugValue x.val) 0)) cor
  else failure

theorem mug_correct {R : Runtime H} {s : H} {rs : List Ref} {cor : Ref} {x : Noun}
    (M : Laws R) (c : MukCtx e ctx) (arm : Nock.slot 12216 (e ◃ ctx) = some Battery.mkMuk)
    (own : Own R s rs) (live : Live rs cor)
    (core : cor.val = Battery.mug ◃ x ◃ e ◃ ctx) :
    mugCode.print = mugFile ∧ 0 < mugValue x ∧ mugValue x < 2^31 ∧
    Equivalent R s (mug R mugCode cor) rs cor.val Battery.mug := by
  rw [mug_value]
  refine ⟨exact_mug,(digest_range x).1,(digest_range x).2,?_⟩
  unfold mug
  rw [ite_eq_left (show mugCode.sam = true from rfl)]
  refine Entry.unaryJet_eq M own live core _ ?_
  intro a _ va
  exact agree ⟨.atom (mugValue a.val) 0,s,rfl,by rw [va,mug_value]; rfl,own⟩
    (mug_eval (withMurmur c arm) x)

end Jets.Fragment.LayerC
