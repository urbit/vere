import Jets.Partition

namespace Jets.C

variable {H : Type} (R : Runtime H)

/-- A regular cell allocation during a deferred build leaves the open
    cells alone. This is needed for the gate's pair sample. -/
structure SpinLaws : Prop extends DeferredLaws R where
  stable : ∀ {s t a b c}, (R.u3nc a b).run s = some (c,t) → R.pending t = R.pending s

/-- Retain the three arguments in any C evaluation order. -/
def retainArgs : List Ref → Op H Unit
  | [] => pure ()
  | x :: xs => do
    let _ ← R.u3k x
    retainArgs xs

def spinLoop (slam : Slam H) : Nat → Ref → Ref → Ref → Draft → Slot → Op H Ref
  | 0, _, _, _, _, _ => failure
  | fuel+1, a, b, c, pro, lit => do
    if 0 = a.val then
      let pro ← store pro lit nul
      R.u3z c
      R.u3nc (← publish R pro) b
    else
      let (i,t) ← u3x_cell R a
      let _ ← R.u3k i
      let _ ← R.u3k t
      R.u3z a
      let res ← slam c (← R.u3nc i b)
      let b ← R.u3k (← u3t R res)
      let (pro, hed, tel) ← defcons R pro lit
      let pro ← store pro hed (← R.u3k (← u3h R res))
      R.u3z res
      spinLoop slam fuel t b c pro tel

end Jets.C
