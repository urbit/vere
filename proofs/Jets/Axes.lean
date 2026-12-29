import Jets.AxisNock

namespace Jets
namespace C
variable {H : Type} (R : Runtime H) (mint : Mint H)

def u3qc_cap (x : Ref) : Op H Ref := do
  let .atom n _ ← R.read x | failure
  let len := blocks 0 n
  if len < 2 then failure else return .atom (2 + n / 2^(len-2) % 2) 0

/-- Clear the leading bit (or truncate the source to len-1 bits)
    and set the bit just below it. -/
def u3qc_mas (w : Nat) (x : Ref) : Op H Ref := do
  let .atom n i ← R.read x | failure
  let len := blocks 0 n
  if len < 2 then failure
  let low := n % 2^(len-1)
  if i = 0 then return .atom (low ||| 2^(len-2)) 0
  if len < 64 then mint (low ||| 2^(len-2))
  else mint (low ||| setBit w (len-2))

def pegSlab (a n k d : Nat) : Option Nat := do
  let s : Slab := { cap := k+d }
  let s ← s.chop 0 0 k 0 n
  let s ← s.chop 0 0 d k a
  s.finish

def u3qc_peg (x y : Ref) : Op H Ref := do
  let .atom a _ ← R.read x | failure
  let .atom n _ ← R.read y | failure
  if a = 0 ∨ n = 0 then failure
  if n = 1 then return ← R.u3k x
  let k := blocks 0 n - 1
  let d := blocks 0 a
  if 64 ≤ k+d then finalize mint (pegSlab a n k d)
  else mint ((a <<< k) ^^^ (n &&& (2^k-1)))
end C

open C
theorem mas_mask (n k : Nat) :
    (n % 2^(k+1) ||| 2^k) = joinBits 1 n k := by
  rw [Nat.pow_succ, Nat.mod_mul]
  have bound := Nat.mod_lt n (Nat.two_pow_pos k)
  have cases : n / 2^k % 2 = 0 ∨ n / 2^k % 2 = 1 := by omega
  rcases cases with h | h
  · simp [h, joinBits, Nat.or_two_pow_eq_add_of_lt bound]
  · rw [h, Nat.mul_one, ← Nat.or_two_pow_eq_add_of_lt bound, Nat.or_assoc, Nat.or_self,
      Nat.or_two_pow_eq_add_of_lt bound]
    simp [joinBits]

theorem peg_mask (a n k : Nat) :
    ((a <<< k) ^^^ (n &&& (2^k-1))) = joinBits a n k := by
  rw [Nat.shiftLeft_eq, Nat.and_two_pow_sub_one_eq_mod]
  rw [← Nat.mod_add_div (a * 2^k ^^^ n % 2^k) (2^k),
    Nat.xor_mod_two_pow, Nat.xor_div_two_pow, Nat.mul_mod_left, Nat.mod_mod,
    Nat.zero_xor, Nat.mul_div_cancel _ (Nat.two_pow_pos _),
    Nat.div_eq_of_lt (Nat.mod_lt _ (Nat.two_pow_pos _)), Nat.xor_zero, Nat.mul_comm]
  rfl

theorem peg_slab (a n k : Nat) :
    pegSlab a n k (blocks 0 a) = some (joinBits a n k) := by
  have bound := (blocks_le 0 a _).mp (Nat.le_refl _)
  simp [scale] at bound
  simp [pegSlab, Slab.chop, Slab.finish, scale, joinBits, Nat.mod_eq_of_lt bound]

namespace Entry
variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {cor : Ref}
  {mint : Mint H} {ctx : Noun} {a n k : Nat} (h : Nock.AxisCtx ctx)
  (own : Own R s rs) (live : Live rs cor)

include h own live

theorem cap (M : Laws R) (core : cor.val = Battery.cap ◃ .atom n ◃ ctx)
    (len : blocks 0 n = k+2) (_fit : blocks 0 n < R.wordMod) :
    Equivalent R s (unaryJet R (u3qc_cap R) cor) rs cor.val Battery.cap := by
  refine unaryJet_eq M own live core _ fun x hx vx => agree ?_ (Nock.cap h k n len)
  obtain ⟨_,rfl⟩ := atom vx
  exact ⟨.atom (2+n/2^k%2) 0,s,by simp [u3qc_cap,StateT.run_bind,M.read own hx,len,show ¬ k+2 < 2 by omega],rfl,own⟩

variable (M : AtomLaws R mint)
include M

theorem mas (w : Nat) (core : cor.val = Battery.mas ◃ .atom n ◃ ctx)
    (len : blocks 0 n = k+2) (_fit : blocks 0 n < R.wordMod) :
    Equivalent R s (unaryJet R (u3qc_mas R mint w) cor) rs cor.val Battery.mas := by
  refine unaryJet_eq M.toLaws own live core _ fun x hx vx => agree ?_ (Nock.mas h k n len)
  obtain ⟨i,rfl⟩ := atom vx
  by_cases direct : i = 0
  · subst i
    exact ⟨.atom (joinBits 1 n k) 0,s,by simp [u3qc_mas,StateT.run_bind,M.read own hx,len,show ¬ k+2 < 2 by omega,mas_mask],
      rfl,own⟩
  obtain ⟨r,t,run,val,post⟩ := M.finish own (joinBits 1 n k)
  exact ⟨r,t,by simp [u3qc_mas,StateT.run_bind,M.read own hx,len,show ¬ k+2 < 2 by omega,direct,setBit_ok,mas_mask,run],
    val,post⟩

theorem peg (core : cor.val = Battery.peg ◃ (.atom a ◃ .atom n) ◃ ctx)
    (pos : a ≠ 0) (len : blocks 0 n = k+1)
    (_fit : blocks 0 n < R.wordMod ∧ blocks 0 a < R.wordMod ∧ k + blocks 0 a < 2^64) :
    Equivalent R s (binaryJet R (u3qc_peg R mint) cor) rs cor.val Battery.peg := by
  refine binaryJet_eq M.toLaws own live core _ fun x y hx hy vx vy => agree ?_ (Nock.peg h a k n pos len)
  obtain ⟨_,rfl⟩ := atom vx
  obtain ⟨_,rfl⟩ := atom vy
  have nz : n ≠ 0 := by intro eq; subst n; simp [blocks] at len
  by_cases one : n = 1
  · subst n
    have eq : k = 0 := by change 1 = _ at len; omega
    subst k
    obtain ⟨t,gain,held⟩ := M.gain own hx
    exact ⟨_,t,by simp [u3qc_peg,StateT.run_bind,M.read own hx,M.read own hy,pos,gain],
      by simp [joinBits,Ref.val],held⟩
  obtain ⟨r,t,run,val,post⟩ := M.finish own (joinBits a n k)
  exact ⟨r,t,by simp [u3qc_peg,StateT.run_bind,M.read own hx,M.read own hy,
    pos,nz,one,len,-Nat.and_two_pow_sub_one_eq_mod,peg_mask,peg_slab,finalize,run],val,post⟩

end Entry
end Jets
