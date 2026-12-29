import Jets.PackNock

namespace Jets
namespace C
variable {H : Type} (R : Runtime H) (mint : Mint H)

/-- The common part of the three-argument wrappers. -/
def readTriple (k tail : Ref) : Op H (Nat × Ref × Ref) := do
  let .atom a _ ← R.read k | failure
  let (x,y) ← u3x_cell R tail
  pure (a,x,y)

def u3wc_catBody (w : Nat) (k tail : Ref) : Op H Ref := do
  let (a,x,y) ← readTriple R k tail
  let .atom b _ ← R.read x | failure
  let .atom c _ ← R.read y | failure
  let len := blocks a b + blocks a c
  if a ≥ w ∨ len ≥ R.wordMod then failure
  else if len = 0 then pure nul
  else finalize mint (fillSlab a (sized a [b,c]) {cap := len})

def cutBody (a b c n : Nat) (x : Ref) : Op H Ref :=
  let len := blocks a n
  if b ≥ R.wordMod ∨ b ≥ len then pure nul
  else
    let width := if c ≥ R.wordMod ∨ c > len-b then len-b else c
    if width = 0 then pure nul
    else if b = 0 ∧ width = len then R.u3k x
    else finalize mint (oneSlab a b width n)

def u3wc_cutBody (w : Nat) (k tail : Ref) : Op H Ref := do
  let (a,p,x) ← readTriple R k tail
  let (y,z) ← u3x_cell R p
  let .atom b _ ← R.read y | failure
  let .atom c _ ← R.read z | failure
  let .atom n _ ← R.read x | failure
  if a ≥ w then failure else cutBody R mint a b c n x

end C

open C
variable {H : Type} {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref}
  {ctx e : Noun} {a b c n w : Nat} {cor x : Ref} (M : AtomLaws R mint)

private theorem cat_ok (a b c : Nat) :
    fillSlab a (sized a [b,c]) {cap := blocks a b + blocks a c} =
      some (c * scale a (blocks a b) + b) := by
  rw [fill_ok _ _ _ (by simp [total,sized])]
  simp [sized,pack,scale_zero,Nat.mod_eq_of_lt ((blocks_le a b _).mp (Nat.le_refl _)),
    Nat.mod_eq_of_lt ((blocks_le a c _).mp (Nat.le_refl _)),Nat.add_comm]

include M
private theorem cut_run (own : Own R s rs) (hx : Live rs x) (vx : x.val = .atom n)
    (b c : Nat) (fit : blocks a n < R.wordMod) :
    Returns R s (cutBody R mint a b c n x) (.atom (n / scale a b % scale a c)) rs := by
  unfold cutBody
  by_cases ge : blocks a n ≤ b
  · rw [Nat.div_eq_of_lt ((blocks_le _ _ _).mp ge),Nat.zero_mod]
    exact ⟨nul,s,by simp [ge],rfl,own.nul⟩
  have lt : b < blocks a n := by omega
  have bound : ¬ b ≥ R.wordMod := by omega
  have clamp : (if c ≥ R.wordMod ∨ c > blocks a n-b then blocks a n-b else c)
      = cutWidth a b c n := by unfold cutWidth; split <;> omega
  simp only [bound,ge,or_self,ite_false,clamp]
  by_cases z : cutWidth a b c n = 0
  · have eq : c = 0 := by unfold cutWidth at z; omega
    subst c
    exact ⟨nul,s,by simp [z],by simp [scale_zero,Nat.mod_one,nul,Ref.val],own.nul⟩
  by_cases full : b = 0 ∧ cutWidth a b c n = blocks a n
  · obtain ⟨rfl,eq⟩ := full
    have large : blocks a n ≤ c := by unfold cutWidth at eq; omega
    obtain ⟨t,gain,post⟩ := M.gain own hx
    exact ⟨x,t,by simp [eq,gain,show blocks a n ≠ 0 by omega],
      by rw [scale_zero,Nat.div_one,Nat.mod_eq_of_lt ((blocks_le _ _ _).mp large)];exact vx,post⟩
  rw [ite_eq_right z,ite_eq_right full,cut_ok a b c n lt]
  exact M.finish own _

variable (h : Nock.PackCtx e ctx) (own : Own R s rs) (live : Live rs cor) (valid : a < w)
include h own live valid

theorem Entry.cat (core : cor.val = Battery.cat ◃ (.atom a ◃ .atom b ◃ .atom c) ◃ e ◃ ctx)
    (fit : blocks a b + blocks a c < R.wordMod) :
    Equivalent R s (binaryJet R (u3wc_catBody R mint w) cor) rs cor.val Battery.cat := by
  refine binaryJet_eq M.toLaws own live core _ fun k t hk ht vk vt => agree ?_ (Nock.cat h a b c)
  obtain ⟨_,rfl⟩ := atom vk
  obtain ⟨_,_,_,rfl,vx,vy⟩ := asCell vt
  obtain ⟨_,rfl⟩ := atom vx
  obtain ⟨_,rfl⟩ := atom vy
  unfold Returns
  simp [u3wc_catBody,readTriple,StateT.run_bind,read_cell M.toLaws own ht,M.read own hk,
    M.read own ht.head,M.read own ht.tail,Nat.not_le_of_lt valid,Nat.not_le_of_lt fit,
    cat_ok,finalize]
  split
  · have bz : b = 0 := by by_cases z : b = 0 <;> simp_all [blocks]
    have cz : c = 0 := by by_cases z : c = 0 <;> simp_all [blocks]
    exact ⟨nul,s,rfl,by simp [bz,cz,nul,Ref.val],own.nul⟩
  exact M.finish own _

theorem Entry.cut (core : cor.val = Battery.cut ◃
    (.atom a ◃ (.atom b ◃ .atom c) ◃ .atom n) ◃ e ◃ ctx)
    (fit : blocks a n < R.wordMod) :
    Equivalent R s (binaryJet R (u3wc_cutBody R mint w) cor) rs cor.val Battery.cut := by
  refine binaryJet_eq M.toLaws own live core _ fun k t hk ht vk vt => agree ?_ (Nock.cut h a b c n)
  obtain ⟨_,rfl⟩ := atom vk
  obtain ⟨_,_,_,rfl,vp,vx⟩ := asCell vt
  obtain ⟨_,_,_,rfl,vy,vz⟩ := asCell vp
  obtain ⟨_,rfl⟩ := atom vx
  obtain ⟨_,rfl⟩ := atom vy
  obtain ⟨_,rfl⟩ := atom vz
  obtain ⟨r,u,run,val,post⟩ := cut_run M own ht.tail vx b c fit
  exact ⟨r,u,by simp [u3wc_cutBody,readTriple,StateT.run_bind,read_cell M.toLaws own ht,
    read_cell M.toLaws own ht.head,M.read own hk,M.read own ht.head.head,M.read own ht.head.tail,
    M.read own ht.tail,Nat.not_le_of_lt valid,run],val,post⟩

end Jets
