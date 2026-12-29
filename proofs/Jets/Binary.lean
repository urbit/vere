import Jets.Arithmetic
import Jets.AtomMemory

namespace Jets
namespace C

variable {H : Type} (R : Runtime H) (mint : Mint H)

/-- Word index and intra-word shift in the zero-filled slab. -/
def setBit (w n : Nat) := (1 <<< (n % w)) * 2^(n/w*w)

def bexLimit (w : Nat) := if w = 32 then 2^34 - 16 else 2^64 - 1

def u3qc_bex (w : Nat) (a : Ref) : Op H Ref := do
  let .atom n _ ← R.read a | failure
  if n < w-1 then return .atom (1 <<< n) 0
  if n ≥ bexLimit w then failure else mint (setBit w n)

/-- The direct path uses machine division. The smaller-dividend path
    retains the original handle. Limb division and conversion are
    summarized at the boundary where the two products are minted. -/
def u3qc_dvr (a b : Ref) : Op H Ref := do
  let .atom n i ← R.read a | failure
  let .atom m j ← R.read b | failure
  if m = 0 then failure
  else if i = 0 ∧ j = 0 then R.u3nc (.atom (n/m) 0) (.atom (n%m) 0)
  else if n < m then R.u3nc nul (← R.u3k a)
  else
    let q ← mint (n/m)
    let r ← mint (n%m)
    R.u3nc q r

def unaryJet (jet : Ref → Op H Ref) (cor : Ref) : Op H Ref := do
  jet (← sample R cor)

def binaryJet (jet : Ref → Ref → Op H Ref) (cor : Ref) : Op H Ref := do
  let (a,b) ← u3x_cell R (← sample R cor)
  jet a b

end C

open C
variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {mint : Mint H}
  {ctx extra : Noun} {a b cor : Ref} {n m w : Nat}

theorem Entry.unaryJet_eq (M : Laws R) (own : Own R s rs) (live : Live rs cor)
    {f x : Noun} (core : cor.val = f ◃ x ◃ ctx) (jet : Ref → Op H Ref)
    (proof : ∀ a, Live rs a → a.val = x → Equivalent R s (jet a) rs (f ◃ x ◃ ctx) f) :
    Equivalent R s (unaryJet R jet cor) rs cor.val f := by
  rw [core]
  obtain ⟨_,_,_,a,_,rfl,ha⟩ := unary core
  refine replace (proof a live.tail.head ha) ?_
  simp [unaryJet, sample, u3t, u3h, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail]

theorem Entry.binaryJet_eq (M : Laws R) (own : Own R s rs) (live : Live rs cor)
    {f x y : Noun} (core : cor.val = f ◃ (x ◃ y) ◃ ctx) (jet : Ref → Ref → Op H Ref)
    (proof : ∀ a b, Live rs a → Live rs b → a.val = x → b.val = y →
      Equivalent R s (jet a b) rs (f ◃ (x ◃ y) ◃ ctx) f) :
    Equivalent R s (binaryJet R jet cor) rs cor.val f := by
  rw [core]
  obtain ⟨_,_,_,_,a,b,_,rfl,ha,hb⟩ := binary core
  refine replace (proof a b live.tail.head.head live.tail.head.tail ha hb) ?_
  simp [binaryJet, sample, u3t, u3h, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

theorem setBit_ok (w n : Nat) : setBit w n = 2^n := by
  unfold setBit
  rw [Nat.shiftLeft_eq, Nat.one_mul, ← Nat.pow_add, Nat.mul_comm, Nat.mod_add_div]

variable (M : AtomLaws R mint)
include M

theorem Entry.bex (own : Own R s rs) (live : Live rs cor)
    (core : cor.val = Battery.bex ◃ .atom n ◃ extra ◃ ctx)
    (h : Nock.HasMul ctx) (_width : w = 32 ∨ w = 64) (fit : n < bexLimit w) :
    Equivalent R s (unaryJet R (u3qc_bex R mint w) cor) rs cor.val Battery.bex := by
  refine unaryJet_eq M.toLaws own live core _ fun a ha va => agree ?_ (Nock.bex h extra n)
  obtain ⟨i,rfl⟩ := atom va
  by_cases small : n < w-1
  · refine ⟨.atom (1 <<< n) 0, s, ?_, by simp [Ref.val, Nat.shiftLeft_eq], own⟩
    simp [u3qc_bex, StateT.run_bind, M.read own ha, small]
  · obtain ⟨r,t,run,val,post⟩ := M.finish own (2^n)
    exact ⟨r,t, by simp [u3qc_bex, StateT.run_bind, M.read own ha, small,
      Nat.not_le_of_lt fit, setBit_ok, run], val, post⟩

theorem Entry.dvr (own : Own R s rs) (live : Live rs cor)
    (core : cor.val = Battery.dvr ◃ (.atom n ◃ .atom m) ◃ ctx)
    (h : Nock.HasSub ctx) (pos : 0 < m) :
    Equivalent R s (binaryJet R (u3qc_dvr R mint) cor) rs cor.val Battery.dvr := by
  refine binaryJet_eq M.toLaws own live core _ fun a b ha hb va vb => agree ?_ (Nock.dvr h n m pos)
  obtain ⟨i,rfl⟩ := atom va
  obtain ⟨j,rfl⟩ := atom vb
  unfold Returns
  by_cases small : i = 0 ∧ j = 0
  · obtain ⟨rfl,rfl⟩ := small
    have held : Own R s (.atom (n/m) 0 :: .atom (n%m) 0 :: rs) := own
    obtain ⟨k,t,run,post⟩ := M.cons held
    exact ⟨_,t,by simp [u3qc_dvr, StateT.run_bind, M.read own ha, M.read own hb, Nat.ne_of_gt pos, run],rfl,post⟩
  by_cases lt : n < m
  · obtain ⟨t,gain,held⟩ := M.gain own ha
    obtain ⟨k,u,run,post⟩ := M.cons held.nul
    exact ⟨_,u,by simp [u3qc_dvr, StateT.run_bind, M.read own ha, M.read own hb, Nat.ne_of_gt pos, small, lt, gain, run],
      by rw [Nat.div_eq_of_lt lt, Nat.mod_eq_of_lt lt]; rfl,post⟩
  obtain ⟨q,t,qrun,qval,qheld⟩ := M.finish own (n/m)
  obtain ⟨r,u,rrun,rval,rheld⟩ := M.finish qheld (n%m)
  obtain ⟨k,v,run,post⟩ := M.cons rheld.swap
  exact ⟨_,v,by simp [u3qc_dvr, StateT.run_bind, M.read own ha, M.read own hb, Nat.ne_of_gt pos, small, lt, qrun, rrun, run],
    by simp [Ref.val,qval,rval],post⟩

end Jets
