import Jets.Counts

namespace Jets
namespace C

/-- Scan the partial high word, then whole words in descending order. -/
def leading (n w : Nat) : Nat → Nat → Nat
  | 0, bits => bits - blocks 0 (chunk n 0 bits)
  | i+1, bits =>
    let top := chunk n (w*(i+1)) bits
    if top = 0 then bits + leading n w i w
    else bits - blocks 0 top

private theorem size_le (n k : Nat) : blocks 0 n ≤ k ↔ n < 2^k := by
  simpa [scale] using blocks_le 0 n k

private theorem size_chunks (n k w : Nat) :
    blocks 0 (n % 2^(k+w)) =
      if chunk n k w = 0 then blocks 0 (n % 2^k) else k + blocks 0 (chunk n k w) := by
  have part : n % 2^(k+w) / 2^k = chunk n k w := by
    rw [Nat.pow_add,Nat.mod_mul_right_div_self]; rfl
  have bound (i : Nat) :
      blocks 0 (chunk n k w) ≤ i ↔ blocks 0 (n % 2^(k+w)) ≤ k+i := by
    rw [size_le,← part,Nat.div_lt_iff_lt_mul (Nat.two_pow_pos _),size_le,Nat.add_comm k i,Nat.pow_add 2 i k]
  split
  · rename_i zero
    have lt : n % 2^(k+w) < 2^k := by
      have h := (bound 0).mp (by simp [zero,blocks])
      exact (size_le _ _).mp h
    rw [← Nat.mod_eq_of_lt lt, Nat.pow_add, Nat.mod_mul_right_mod]
  rename_i nz
  have pos : 0 < blocks 0 (chunk n k w) := by simp [blocks,nz]
  have hi := (bound _).mp (Nat.le_refl _)
  have lo := mt (bound (blocks 0 (chunk n k w)-1)).mpr (by omega)
  omega

theorem leading_ok (n w i bits : Nat) :
    leading n w i bits = w*i+bits - blocks 0 (n % 2^(w*i+bits)) := by
  induction i generalizing bits with
  | zero => simp [leading,chunk]
  | succ i ih =>
    rw [leading,size_chunks]
    dsimp only
    have bound := (size_le _ (w*(i+1))).mpr (Nat.mod_lt n (Nat.two_pow_pos _))
    split
    · rw [ih,Nat.mul_succ] at *
      omega
    omega

def clzBody {H : Type} (R : Runtime H) (w a b n : Nat) (_ : Ref) : Op H Ref := do
  if b ≥ R.wordMod/2 then failure
  let len := (b <<< a) % R.wordMod
  if len >>> a ≠ b then failure
  let met := blocks 0 n
  if met ≤ len then R.u3i_word (len-met)
  else
    let i := len / w
    let bits := len % w
    let top := chunk n (w*i) bits
    if bits ≠ 0 ∧ top ≠ 0 then return .atom (bits - blocks 0 top) 0
    R.u3i_word (leading n w i bits)

private theorem fast (n w i bits : Nat) (nz : chunk n (w*i) bits ≠ 0) :
    leading n w i bits = bits - blocks 0 (chunk n (w*i) bits) := by
  cases i <;> simp [leading,nz]

theorem clz_run {H : Type} {R : Runtime H} {s : H} {rs : List Ref}
    (M : WordLaws R) (own : Own R s rs) (w a b n : Nat) (x : Ref)
    (direct : b < R.wordMod/2) (fit : 2^a*b < R.wordMod) :
    Returns R s (clzBody R w a b n x)
      (.atom (2^a*b - blocks 0 (n % scale a b))) rs := by
  let len := 2^a*b
  have check : len >>> a = b := by
    rw [Nat.shiftRight_eq_div_pow]; exact Nat.mul_div_cancel_left b (Nat.two_pow_pos a)
  have scan : leading n w (len/w) (len%w) = len - blocks 0 (n % scale a b) := by
    rw [leading_ok,Nat.add_comm (w * _), Nat.mod_add_div]
    rfl
  obtain ⟨_,t,run,post⟩ := M.word (n := len - blocks 0 (n % scale a b)) own (by dsimp [len];omega)
  unfold len at check scan
  simp only [clzBody,Nat.not_le_of_lt direct,ite_false,Nat.shiftLeft_eq,Nat.mul_comm b (2^a),
    Nat.mod_eq_of_lt fit,check,ne_eq,not_true_eq_false]
  split
  · rename_i small
    have v : n % scale a b = n := Nat.mod_eq_of_lt ((size_le n len).mp small)
    rw [v] at run post ⊢
    exact ⟨_,t,run,rfl,post⟩
  split
  · rename_i nz
    rw [← scan, fast _ _ _ _ nz.2]
    exact ⟨.atom _ 0,s,rfl,rfl,own⟩
  rw [scan]
  exact ⟨_,t,run,rfl,post⟩

end C

namespace Nock
theorem clz {e ctx x : Noun} (h : PackCtx e ctx) {a b : Nat} (bit : Bite x a b) (n : Nat) :
    Eval (Battery.clz ◃ (x ◃ .atom n) ◃ e ◃ ctx) Battery.clz
      (.atom (2^a*b - blocks 0 (n % scale a b))) := by
  have le : blocks 0 (n % scale a b) ≤ 2^a*b := by
    rw [blocks_le]
    simp only [scale,Nat.pow_zero,Nat.one_mul]
    exact Nat.mod_lt _ (Nat.two_pow_pos _)
  exact .push (bite bit _ _ _) (.push (.call (.axis rfl) h.dvr.2.1
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair
      (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
        (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
        (.call (.set (.pair (.seq (.axis rfl) (.push (.call (.axis rfl) h.bex
          (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
          (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (bex h.mul e a)))) (.axis rfl))
          (.axis rfl) rfl) rfl (mul h.mul.2 (2^a) b))))
      (.seq (.axis rfl) (.push (.call (.axis rfl) h.met
        (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
        (.call (.set (.pair (.seq (.axis rfl) .const)
          (.seq (.axis rfl) (.push (.call (.axis rfl) h.low
            (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
            (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl
              (low h.toShiftCtx bit n))))) (.axis rfl) rfl) rfl
          (met h.toShiftCtx h.right 0 (n % scale a b)))))) (.axis rfl) rfl)
      rfl (sub h.mul.2.2 _ _ le)))
end Nock

open C
theorem Entry.clz {H : Type} {R : Runtime H} {s : H} {rs : List Ref}
    {ctx e bit : Noun} {a b n w : Nat} {cor : Ref}
    (M : WordLaws R) (h : Nock.PackCtx e ctx) (own : Own R s rs) (live : Live rs cor)
    (bite : Bite bit a b) (valid : a < w)
    (core : cor.val = Battery.clz ◃ (bit ◃ .atom n) ◃ e ◃ ctx)
    (direct : b < R.wordMod/2) (fit : 2^a*b < R.wordMod) (_met : blocks 0 n < R.wordMod) :
    Equivalent R s (binaryJet R (shiftJet R w (clzBody R w)) cor) rs cor.val Battery.clz :=
  shift_eq M.toLaws own live bite valid core _ (Nock.clz h bite n)
    fun x _ _ => clz_run M own w a b n x direct fit

end Jets
