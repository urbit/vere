import Jets.FeNock

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

/-- The MurmurHash3 x86-32 contract expressed in terms of little-endian
    block reads, wrapping arithmetic and a separate partial tail. -/
def scramble (x : Nat) :=
  truncate32 (rotate 15 (truncate32 (x*3432918353)) * 461845907)

def round32 (v x : Nat) :=
  truncate32 (truncate32 (rotate 13 (v ^^^ scramble x) * 5) + 3864292196)

def rounds (read : Nat → Nat) (count : Nat) : Nat → Nat → Nat
  | 0, v => v
  | j+1, v => rounds read count j (round32 v (read (count-(j+1))))

def tailBy (scramble : Nat → Nat) (byte : Nat → Nat) (v : Nat) : Nat → Nat
  | 3 => v ^^^ scramble (((0 ^^^ (byte 2 * scale 0 16)) ^^^ (byte 1 * scale 0 8)) ^^^ byte 0)
  | 2 => v ^^^ scramble ((0 ^^^ (byte 1 * scale 0 8)) ^^^ byte 0)
  | 1 => v ^^^ scramble (0 ^^^ byte 0)
  | _ => v

abbrev tail32 := tailBy scramble

def smear (x b : Nat) := LogicOp.different.apply x (x / scale 0 b)

def avalanche (x : Nat) :=
  let y := truncate32 (smear x 16 * 2246822507)
  let z := truncate32 (smear y 13 * 3266489909)
  smear z 16

def wordAt (key i : Nat) := key / scale 5 i % scale 5 1
def byteAt (tail i : Nat) := tail / scale 3 i % scale 3 1
def murmur (seed len key : Nat) :=
  let n := len/4
  let v := rounds (wordAt key) n n (truncate32 seed)
  let t := key / scale 3 (4*n)
  avalanche (tail32 (byteAt t) v (len &&& 3) ^^^ truncate32 len)

private def loop := (Nock.slot 8388285 Battery.muk).getD 0
private def tailArm := (Nock.slot 67108853 Battery.muk).getD 0
private def finalArm := (Nock.slot 8589934525 Battery.muk).getD 0
private def finalPair := (Nock.slot 268435453 Battery.muk).getD 0

private def baseCtx (s n k e ctx : Noun) :=
  feCtx e ctx ◃ Battery.muk ◃ (s ◃ n ◃ k) ◃ e ◃ ctx

private def frame (i v c s n k : Nat) (e ctx : Noun) :=
  Noun.atom i ◃ (3432918353 ◃ 461845907) ◃ .atom v ◃ .atom c ◃
  baseCtx (.atom s) (.atom n) (.atom k) e ctx

variable {e ctx : Noun} (h : MukCtx e ctx)
include h
set_option maxHeartbeats 900000
set_option maxRecDepth 8000
private theorem rounds_eval (s n k v c i : Nat) (le : i ≤ c) :
    Nock.Eval (loop ◃ .atom v ◃ frame i s c s n k e ctx)
      loop (.atom (rounds (wordAt k) c i v)) := by
  induction i generalizing v with
  | zero => exact .yes (.same .const (.axis rfl)) (.axis rfl)
  | succ i ih =>
    rw [rounds]
    let x := wordAt k (c-(i+1))
    let y := v ^^^ scramble x
    exact .no (.diff .const (.axis rfl) (by intro eq; cases eq))
      (.push (.push (.call (.axis rfl) h.cut
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) (.pair (.push (.call (.axis rfl) h.dvr.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.sub h.mul.2.2 c (i+1) le))) .const)) (.axis rfl))) (.axis rfl) rfl) rfl (Nock.cut h.toPackCtx 5 (c-(i+1)) 1 k)))
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 x 3432918353)))) (.axis rfl) rfl) rfl (sit_eval h (x*3432918353)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) .const) (.axis rfl))) (.axis rfl) rfl) rfl (rol_eval h 15 (truncate32 (x*3432918353))))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 (rotate 15 (truncate32 (x*3432918353))) 461845907)))) (.axis rfl) rfl) rfl (sit_eval h ((rotate 15 (truncate32 (x*3432918353)))*461845907)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) h.mix
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .different v (scramble x)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) .const) (.axis rfl))) (.axis rfl) rfl) rfl (rol_eval h 13 y))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) .const)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 (rotate 13 y) 5)))) (.axis rfl) rfl) rfl (sit_eval h ((rotate 13 y)*5))))) (.seq (.axis rfl) .const)) (.axis rfl) rfl) rfl (sum_eval h (truncate32 (rotate 13 y * 5)) 3864292196))) (.axis rfl) rfl)
    (.call (.set (.push (.call (.axis rfl) h.mul.2.2
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (Nock.dec i ctx))) (.axis rfl) rfl) rfl (ih (round32 v x) (by omega))))))))))

private theorem partial_eval (s n k v c t r : Nat) :
    Nock.Eval (.atom r ◃ 0 ◃ .atom t ◃ frame c v c s n k e ctx) tailArm
      (.atom (tail32 (byteAt t) v r)) := by
  by_cases eq3 : r = 3
  · subst r
    rw [tail32,tailBy]
    exact .yes (.same .const (.axis rfl))
      (.seq (.set (.push (.call (.axis rfl) h.mix
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) h.left
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.seq (.axis rfl) (.push (.call (.axis rfl) h.cut
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) .const) (.axis rfl))) (.axis rfl) rfl) rfl (Nock.cut h.toPackCtx 3 2 1 t))))) (.axis rfl) rfl) rfl (Nock.lsh h.toShiftCtx (a := 0) (b := 16) (.inl rfl) (byteAt t 2)))))) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .different 0 (byteAt t 2 * scale 0 16)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) h.mix
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) h.left
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.seq (.axis rfl) (.push (.call (.axis rfl) h.cut
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) .const) (.axis rfl))) (.axis rfl) rfl) rfl (Nock.cut h.toPackCtx 3 1 1 t))))) (.axis rfl) rfl) rfl (Nock.lsh h.toShiftCtx (a := 0) (b := 8) (.inl rfl) (byteAt t 1)))))) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .different (0 ^^^ (byteAt t 2 * scale 0 16)) (byteAt t 1 * scale 0 8)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) h.mix
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) h.cut
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) .const) (.axis rfl))) (.axis rfl) rfl) rfl (Nock.cut h.toPackCtx 3 0 1 t))))) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .different ((0 ^^^ (byteAt t 2 * scale 0 16)) ^^^ (byteAt t 1 * scale 0 8)) (byteAt t 0)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 (((0 ^^^ (byteAt t 2 * scale 0 16)) ^^^ (byteAt t 1 * scale 0 8)) ^^^ (byteAt t 0)) 3432918353)))) (.axis rfl) rfl) rfl (sit_eval h ((((0 ^^^ (byteAt t 2 * scale 0 16)) ^^^ (byteAt t 1 * scale 0 8)) ^^^ (byteAt t 0))*3432918353)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) .const) (.axis rfl))) (.axis rfl) rfl) rfl (rol_eval h 15 (truncate32 ((((0 ^^^ (byteAt t 2 * scale 0 16)) ^^^ (byteAt t 1 * scale 0 8)) ^^^ (byteAt t 0))*3432918353))))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 (rotate 15 (truncate32 ((((0 ^^^ (byteAt t 2 * scale 0 16)) ^^^ (byteAt t 1 * scale 0 8)) ^^^ (byteAt t 0))*3432918353))) 461845907)))) (.axis rfl) rfl) rfl (sit_eval h ((rotate 15 (truncate32 ((((0 ^^^ (byteAt t 2 * scale 0 16)) ^^^ (byteAt t 1 * scale 0 8)) ^^^ (byteAt t 0))*3432918353)))*461845907)))) (.axis rfl) rfl)
    (.push (.call (.axis rfl) h.mix
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .different v (scramble (((0 ^^^ (byteAt t 2 * scale 0 16)) ^^^ (byteAt t 1 * scale 0 8)) ^^^ (byteAt t 0))))))))))))
  refine .no (.diff .const (.axis rfl) (fun eq => eq3 (Noun.atom.inj eq.symm))) ?_
  by_cases eq2 : r = 2
  · subst r
    rw [tail32,tailBy]
    exact .yes (.same .const (.axis rfl))
      (.seq (.set (.push (.call (.axis rfl) h.mix
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) h.left
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.seq (.axis rfl) (.push (.call (.axis rfl) h.cut
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) .const) (.axis rfl))) (.axis rfl) rfl) rfl (Nock.cut h.toPackCtx 3 1 1 t))))) (.axis rfl) rfl) rfl (Nock.lsh h.toShiftCtx (a := 0) (b := 8) (.inl rfl) (byteAt t 1)))))) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .different 0 (byteAt t 1 * scale 0 8)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) h.mix
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) h.cut
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) .const) (.axis rfl))) (.axis rfl) rfl) rfl (Nock.cut h.toPackCtx 3 0 1 t))))) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .different (0 ^^^ (byteAt t 1 * scale 0 8)) (byteAt t 0)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 ((0 ^^^ (byteAt t 1 * scale 0 8)) ^^^ (byteAt t 0)) 3432918353)))) (.axis rfl) rfl) rfl (sit_eval h (((0 ^^^ (byteAt t 1 * scale 0 8)) ^^^ (byteAt t 0))*3432918353)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) .const) (.axis rfl))) (.axis rfl) rfl) rfl (rol_eval h 15 (truncate32 (((0 ^^^ (byteAt t 1 * scale 0 8)) ^^^ (byteAt t 0))*3432918353))))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 (rotate 15 (truncate32 (((0 ^^^ (byteAt t 1 * scale 0 8)) ^^^ (byteAt t 0))*3432918353))) 461845907)))) (.axis rfl) rfl) rfl (sit_eval h ((rotate 15 (truncate32 (((0 ^^^ (byteAt t 1 * scale 0 8)) ^^^ (byteAt t 0))*3432918353)))*461845907)))) (.axis rfl) rfl)
    (.push (.call (.axis rfl) h.mix
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .different v (scramble ((0 ^^^ (byteAt t 1 * scale 0 8)) ^^^ (byteAt t 0)))))))))))
  refine .no (.diff .const (.axis rfl) (fun eq => eq2 (Noun.atom.inj eq.symm))) ?_
  by_cases eq1 : r = 1
  · subst r
    rw [tail32,tailBy]
    exact .yes (.same .const (.axis rfl))
      (.seq (.set (.push (.call (.axis rfl) h.mix
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) h.cut
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) .const) (.axis rfl))) (.axis rfl) rfl) rfl (Nock.cut h.toPackCtx 3 0 1 t))))) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .different 0 (byteAt t 0)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 (0 ^^^ (byteAt t 0)) 3432918353)))) (.axis rfl) rfl) rfl (sit_eval h ((0 ^^^ (byteAt t 0))*3432918353)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.pair (.seq (.axis rfl) .const) (.axis rfl))) (.axis rfl) rfl) rfl (rol_eval h 15 (truncate32 ((0 ^^^ (byteAt t 0))*3432918353))))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 (rotate 15 (truncate32 ((0 ^^^ (byteAt t 0))*3432918353))) 461845907)))) (.axis rfl) rfl) rfl (sit_eval h ((rotate 15 (truncate32 ((0 ^^^ (byteAt t 0))*3432918353)))*461845907)))) (.axis rfl) rfl)
    (.push (.call (.axis rfl) h.mix
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .different v (scramble (0 ^^^ (byteAt t 0))))))))))
  refine .no (.diff .const (.axis rfl) (fun eq => eq1 (Noun.atom.inj eq.symm))) ?_

  rw [tail32,tailBy]
  exact .hint .const (.axis rfl)
  all_goals assumption

private theorem final_eval (s n k v c t r x : Nat) :
    Nock.Eval (finalArm ◃ .atom x ◃ finalPair ◃ .atom r ◃ 0 ◃ .atom t ◃ frame c v c s n k e ctx)
      finalArm (.atom (avalanche x)) := by
  rw [avalanche]
  let y := truncate32 (smear x 16 * 2246822507)
  let z := truncate32 (smear y 13 * 3266489909)
  exact (.seq (.set (.push (.call (.axis rfl) h.mix
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) h.right
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.rsh h.toShiftCtx (a := 0) (b := 16) (.inl rfl) x))))) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .different x (x / scale 0 16)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) .const)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 (smear x 16) 2246822507)))) (.axis rfl) rfl) rfl (sit_eval h ((smear x 16)*2246822507)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) h.mix
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) h.right
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.rsh h.toShiftCtx (a := 0) (b := 13) (.inl rfl) y))))) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .different y (y / scale 0 13)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) .const)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 (smear y 13) 3266489909)))) (.axis rfl) rfl) rfl (sit_eval h ((smear y 13)*3266489909)))) (.axis rfl) rfl)
    (.seq (.set (.push (.call (.axis rfl) h.mix
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) h.right
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.rsh h.toShiftCtx (a := 0) (b := 16) (.inl rfl) z))))) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .different z (z / scale 0 16)))) (.axis rfl) rfl)
    (.axis rfl))))))


theorem muk_eval (seed len key : Nat) :
    Nock.Eval (Battery.muk ◃ (.atom seed ◃ .atom len ◃ .atom key) ◃ e ◃ ctx)
      Battery.muk (.atom (murmur seed len key)) := by
  let s := truncate32 seed
  let c := len/4
  let v := rounds (wordAt key) c c s
  let t := key / scale 3 (4*c)
  let r := len &&& 3
  let b := tail32 (byteAt t) v r
  let x := b ^^^ truncate32 len
  refine .push (.push (.call (.axis rfl) h.fe (.push .const (.pair .const (.axis rfl)))) (.set (.seq (.axis rfl) .const) (.axis rfl) rfl)) ?_
  refine .seq (.set (.push (.call (.axis rfl) h.low
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.low h.toShiftCtx (a := 5) (b := 1) (.inr ⟨rfl,rfl⟩) seed))) (.axis rfl) rfl) ?_
  refine .push (.push (.call (.axis rfl) h.div
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) .const)) (.axis rfl) rfl) rfl (Nock.div h.dvr len 4 (by decide)))) (.push (.axis rfl) (.push .const (.push (.axis rfl) ?_)))
  refine .seq (.set (.push (.axis rfl) (.push .const (.call (.axis rfl) rfl (rounds_eval h s len key s c c (Nat.le_refl _))))) (.axis rfl) rfl) ?_
  refine .push (.push (.call (.axis rfl) h.right
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.pair .const (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 4 c))))) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.rsh h.toShiftCtx (a := 3) (b := (4*c)) (.inl rfl) key))) (.push .const (.push (.push (.call (.axis rfl) h.dis
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) .const)) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .both len 3))) ?_))
  refine .seq (.set (partial_eval h s len key v c t r) (.axis rfl) rfl) ?_
  refine .seq (.set (.push (.call (.axis rfl) h.mix
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) h.low
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.low h.toShiftCtx (a := 5) (b := 1) (.inr ⟨rfl,rfl⟩) len))))) (.axis rfl) rfl) rfl (Nock.logic h.toPackCtx .different b (truncate32 len)))) (.axis rfl) rfl) ?_
  exact .push .const (.call (.axis rfl) rfl
    (.push (.call (.axis rfl) rfl (.push .const (.pair .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (final_eval h s len key x c t r x))))

end Jets.Fragment.LayerC
