import Jets.LogicSource
import Jets.PackNock

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

structure MukCtx (e ctx : Noun) : Prop extends Nock.PackCtx e ctx where
  fe : Nock.slot 670 (e ◃ ctx) = some Battery.mkFe
  con : Nock.slot 756 (e ◃ ctx) = some Battery.mkCon
  mix : Nock.slot 188 (e ◃ ctx) = some Battery.mkMix
  dis : Nock.slot 1518 (e ◃ ctx) = some Battery.mkDis
  cut : Nock.slot 668 (e ◃ ctx) = some Battery.mkCut

def feCtx (e ctx : Noun) := Battery.fe ◃ 5 ◃ e ◃ ctx
def truncate32 (n : Nat) := n % scale 5 1
def rotate (n a : Nat) :=
  let x := truncate32 a
  let g := n % 32
  truncate32 ((x * scale 0 g) ||| (x / scale 0 (32-g)))

variable {e ctx : Noun} (h : MukCtx e ctx)
include h
theorem sit_eval (x : Nat) :
    Nock.Eval (Battery.sit ◃ .atom x ◃ feCtx e ctx) Battery.sit (.atom (truncate32 x)) :=
  (.push (.call (.axis rfl) h.low
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.low h.toShiftCtx (a := 5) (b := 1) (.inr ⟨rfl,rfl⟩) x)))

theorem sum_eval (x y : Nat) :
    Nock.Eval (Battery.sum ◃ (.atom x ◃ .atom y) ◃ feCtx e ctx)
      Battery.sum (.atom (truncate32 (x+y))) :=
  (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.add h.mul.2.2 x y)))) (.axis rfl) rfl) rfl (sit_eval h (x+y))))

set_option maxHeartbeats 1000000 in
theorem rol_eval (n x : Nat) :
    Nock.Eval (Battery.rol ◃ (0 ◃ .atom n ◃ .atom x) ◃ feCtx e ctx)
      Battery.rol (.atom (rotate n x)) := by
  let g := n%32
  let v := truncate32 x
  have le : g ≤ 32 := Nat.le_of_lt (Nat.mod_lt _ (by decide))
  exact .push (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (sit_eval h x)))
    (.push (.push (.call (.axis rfl) h.bex
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.dvr.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.sub h.mul.2.2 5 0 (by decide))))) (.axis rfl) rfl) rfl (Nock.bex h.mul e 5)))
    (.push (.push (.call (.axis rfl) h.mod
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mod h.dvr n 32 (by decide))))
    (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.con
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.push (.call (.axis rfl) h.left
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.pair (.axis rfl) (.axis rfl))) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.lsh h.toShiftCtx (a := 0) (b := g) (.inl rfl) v)))) (.seq (.axis rfl) (.push (.call (.axis rfl) h.right
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.pair (.axis rfl) (.push (.call (.axis rfl) h.dvr.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.sub h.mul.2.2 32 g le))))) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.rsh h.toShiftCtx (a := 0) (b := (32-g)) (.inl rfl) v))))) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .either (v * scale 0 g) (v / scale 0 (32-g)))))) (.axis rfl) rfl) rfl (sit_eval h ((v * scale 0 g) ||| (v / scale 0 (32-g))))))))

end Jets.Fragment.LayerC
