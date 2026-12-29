import Jets.Words
import Jets.Memory

namespace Jets.C

variable {H : Type} (R : Runtime H)

/-- C operations on well-formed handles. A bad projection fails. -/
def u3x_cell (a : Ref) : Op H (Ref × Ref) := do
  let .cell _ x y ← R.read a | failure
  pure (x, y)

def u3x_trel (a : Ref) : Op H (Ref × Ref × Ref) := do
  let (x, t) ← u3x_cell R a
  let (l, r) ← u3x_cell R t
  pure (x, l, r)

def u3h (a : Ref) : Op H Ref := do pure (← u3x_cell R a).1
def u3t (a : Ref) : Op H Ref := do pure (← u3x_cell R a).2

def isAtom : Ref → Bool
  | .atom .. => true
  | .cell .. => false

-- u3x_sam = 6, u3x_con_sam = 30 (pkg/noun/xtract.h).
def sample (cor : Ref) : Op H Ref := do u3h R (← u3t R cor)
def contextSample (cor : Ref) : Op H Ref := do sample R (← u3t R (← u3t R cor))

/-- Use the value-level summary here. C.compare_words proves its agreement
    with the word-by-word implementation for every canonical representation. -/
def u3r_comp (a b : Ref) : Op H Int := do
  let .atom n _ ← R.read a | failure
  let .atom m _ ← R.read b | failure
  pure (comp n m)

def wed (a b : Ref) : Op H Unit :=
  if a = b then pure () else R.wed a b

/-- Ordered branch of _cr_sing_walk, with the pile represented by the
    recursion stack. SING_HEAD and SING_TAIL are the two resumptions after
    an equal comparison. The callback _cqc_dor_atom is checked by lift.py. -/
def u3r_rift (a b : Ref) : Op H Int := do
  if a = b then return 0
  let _ ← R.read a
  let _ ← R.read b
  match a, b with
  | .atom .., .atom .. => u3r_comp R a b
  | .atom .., .cell .. => pure (-1)
  | .cell .., .atom .. => pure 1
  | .cell _ ah atail, .cell _ bh btail =>
    let h ← u3r_rift ah bh
    if h ≠ 0 then return h
    wed R ah bh
    let t ← u3r_rift atail btail
    if t ≠ 0 then return t
    wed R atail btail
    pure 0

/-- u3nc takes ownership of both evaluated arguments. In _tap_in either
    the gain or the recursive call may happen first, even at different depths. -/
def consM (x y : Op H Ref) : Op H Ref := do
  if R.leftFirst (← get) then
    let a ← x
    let b ← y
    R.u3nc a b
  else
    let b ← y
    let a ← x
    R.u3nc a b

/-- The first argument to u3nt here is always an immediate. The other
    two may be evaluated in either order before u3i_trel builds its tail. -/
def trelM (tag : Nat) (x y : Op H Ref) : Op H Ref := do
  R.u3nc (.atom tag 0) (← consM R x y)

/-- u3r_p with tag 1. Comparison against an immediate cannot unify
    two indirect nouns. The returned payload is still borrowed. -/
def literal (x : Ref) : Op H (Option Ref) := do
  let .cell _ a b ← R.read x | return none
  if (1 : Noun) = a.val then return some b else return none

end Jets.C
