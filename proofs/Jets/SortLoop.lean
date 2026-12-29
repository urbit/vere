import Jets.Gates
import Jets.Raw

namespace Jets.C
variable {H : Type} (R : Runtime H) (slam : Slam H)

/-- The list argument is the as-yet unread slice of arr_u. Scratch
    prefixes only borrow handles. A fresh pass resets both write indices. -/
def distribute (cap : Nat) (b pivot : Ref) :
    List Ref → List Ref → List Ref → Op H (List Ref × List Ref)
  | [], l, r => pure (l,r)
  | x :: xs, l, r => do
    let sam ← consM R (R.u3k x) (R.u3k pivot)
    let yes ← boolean (← slam b sam)
    if yes then
      if l.length < cap then distribute cap b pivot xs (l ++ [x]) r else failure
    else
      if r.length < cap then distribute cap b pivot xs l (r ++ [x]) else failure

/-- A subarray is a view at offset off in the first region. Splitting
    a view and joining the two recursive results do not allocate or
    copy in C. A sibling cannot write outside its own slice. -/
def quick (cap : Nat) (b : Ref) : Nat → Nat → List Ref → Op H (List Ref)
  | 0, _, _ => failure
  | fuel+1, off, buf => do
    if off + buf.length > cap then return ← failure
    match buf with
    | [] | [_] => pure buf
    | pivot :: x :: xs =>
      let (l,r) ← distribute R slam cap b pivot (x :: xs) [] []
      let some a := Raw.copyBack cap off buf pivot l r | failure
      let some mid := a[l.length]? | failure
      let left ← quick cap b fuel off (a.take l.length)
      let right ← quick cap b fuel (off + l.length + 1) (a.drop (l.length+1))
      pure (left ++ mid :: right)

end Jets.C
