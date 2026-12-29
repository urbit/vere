import Jets.ShiftNock
namespace Jets
namespace C

variable {H : Type} (R : Runtime H)

/-- The u3r_met API on canonical atoms returns the number of occupied
    blocks. Its internal length arithmetic must succeed. -/
def measureAtom (a : Nat) (x : Ref) : Op H Ref := do
  let .atom n _ ← R.read x | failure
  let len := blocks a n
  if len < R.wordMod / 2 then return .atom len 0
  R.u3i_word len

def u3qc_met (w : Nat) (a x : Ref) : Op H Ref := do
  if x.val = 0 then return nul
  let .atom k _ ← R.read a | failure
  if k ≥ w then failure else measureAtom R k x

def u3qc_xeb := measureAtom R 0

end C
open C
variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {cor x : Ref}
  {ctx e : Noun} {a n w : Nat} (M : WordLaws R)
include M

private theorem measure_run (own : Own R s rs) (hx : Live rs x) (val : x.val = .atom n)
    (fit : blocks a n < R.wordMod) :
    Returns R s (measureAtom R a x) (.atom (blocks a n)) rs := by
  obtain ⟨_,rfl⟩ := Entry.atom val
  by_cases small : blocks a n < R.wordMod / 2
  · exact ⟨.atom (blocks a n) 0,s,by simp [measureAtom, StateT.run_bind, M.read own hx,small],rfl,own⟩
  obtain ⟨_,t,run,post⟩ := M.word own fit
  exact ⟨_,t,by simp [measureAtom, StateT.run_bind, M.read own hx,small,run],rfl,post⟩

variable (h : Nock.ShiftCtx e ctx) (shift : Nock.slot 21438 (e ◃ ctx) = some Battery.mkRsh)
include h shift

theorem Entry.xeb (own : Own R s rs) (live : Live rs cor)
    (core : cor.val = Battery.xeb ◃ .atom n ◃ e ◃ ctx)
    (met : Nock.slot 10710 (e ◃ ctx) = some Battery.mkMet)
    (fit : blocks 0 n < R.wordMod) :
    Equivalent R s (unaryJet R (u3qc_xeb R) cor) rs cor.val Battery.xeb :=
  unaryJet_eq M.toLaws own live core _ fun _ hx val =>
    agree (measure_run M own hx val fit) (Nock.xeb h shift met n)

theorem Entry.met (own : Own R s rs) (live : Live rs cor)
    (core : cor.val = Battery.met ◃ (.atom a ◃ .atom n) ◃ e ◃ ctx)
    (valid : n ≠ 0 → a < w) (fit : blocks a n < R.wordMod) :
    Equivalent R s (binaryJet R (u3qc_met R w) cor) rs cor.val Battery.met := by
  refine binaryJet_eq M.toLaws own live core _ fun k x hk hx vk vx => agree ?_ (Nock.met h shift a n)
  by_cases zero : n = 0
  · subst n
    exact ⟨nul,s,by rw [u3qc_met,vx]; rfl,rfl,own.nul⟩
  obtain ⟨_,rfl⟩ := atom vk
  obtain ⟨out,t,run,val,post⟩ := measure_run M own hx vx fit
  have ne : Noun.atom n ≠ 0 := fun eq => zero (Noun.atom.inj eq)
  exact ⟨out,t,by simp [u3qc_met,vx,ne,StateT.run_bind,M.read own hk,
    Nat.not_le_of_lt (valid zero),run],val,post⟩

end Jets
