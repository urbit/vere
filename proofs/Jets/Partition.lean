import Jets.Gates

namespace Jets.C
variable {H : Type} (R : Runtime H)

/-- Publish the two lists in reverse allocation order. Each bit names
    the draft that received that cell. This is ghost accounting only. -/
def sealBoth : List Bool → Frames → Frames → Ref → Ref → Op H (Ref × Ref)
  | [], [], [], l, r => pure (l,r)
  | true :: sides, (i,x) :: ls, rs, l, r => do
    R.sealCell i x l
    sealBoth sides ls rs (.cell i x l) r
  | false :: sides, ls, (i,x) :: rs, l, r => do
    R.sealCell i x r
    sealBoth sides ls rs l (.cell i x r)
  | _, _, _, _, _ => failure

/-- The two cursors are relative to separate C locals (l and r). -/
abbrev Builder := Draft × Slot

def pushSide (p : Builder) (x : Ref) : Op H Builder := do
  let (pro, hed, tel) ← defcons R p.1 p.2
  let pro ← store pro hed x
  pure (pro, tel)

def partitionEnd (sides : List Bool) (left right : Builder) : Op H Ref := do
  let .full ls l ← store left.1 left.2 nul | failure
  let .full rs r ← store right.1 right.2 nul | failure
  let (l,r) ← sealBoth R sides ls rs l r
  R.u3nc l r

def partitionLoop (slam : Slam H) :
    Nat → Ref → Ref → List Bool → Builder → Builder → Op H Ref
  | 0, _, _, _, _, _ => failure
  | fuel+1, a, b, sides, left, right => do
    if 0 = a.val then
      R.u3z b
      partitionEnd R sides left right
    else
      let i ← R.u3k (← R.u3k (← u3h R a))
      let yes ← boolean (← slam b i)
      let (left,right) ← if yes then do pure (← pushSide R left i, right)
                        else do pure (left, ← pushSide R right i)
      partitionLoop slam fuel (← advance R a) b (yes :: sides) left right

def partitionList (slam : Slam H) (fuel : Nat) (a b : Ref) : Op H Ref := do
  let init : Builder := (.gap [], .pro)
  if 0 = a.val then partitionEnd R [] init init else
    let site ← R.u3k b
    let _ ← R.u3k a
    partitionLoop R slam fuel a site [] init init

end Jets.C
