import Jets.SpinLoop

namespace Jets.C
variable {H : Type} (R : Runtime H)

/-- Model sing by the equality projection of the ordered noun walk.
    The logical handles abstract over its optional unification effects. -/
def findMatch : Nat → Ref → Ref → Op H Bool
  | 0, _, _ => failure
  | fuel+1, n, h => do
    let (ih, th) ← u3x_cell R h
    let (in_, tn) ← u3x_cell R n
    if (← u3r_rift R in_ ih) ≠ 0 then return false
    if 0 = tn.val then return true
    if 0 = th.val then return false
    findMatch fuel tn th

def findLoop : Nat → Ref → Ref → Nat → Op H Ref
  | 0, _, _, _ => failure
  | fuel+1, n, h, i => do
    if 0 = h.val then return nul
    if ← findMatch R (fuel+1) n h then
      R.u3nc nul (← R.u3i_word i)
    else
      findLoop fuel n (← u3t R h) ((i+1) % R.wordMod)

end Jets.C
