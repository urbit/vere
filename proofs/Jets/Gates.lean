import Jets.API
import Jets.Deferred

/-! Common translations for the exact C loop patterns checked in lift.py.
    The retained gate stands for the site between prep and lose. Site
    metadata is internal to the runtime. Only the sample is consumed by
    each slam. -/
namespace Jets.C

abbrev Slam (H : Type) := Ref → Ref → Op H Ref

variable {H : Type} (R : Runtime H) (slam : Slam H)

def boolean (r : Ref) : Op H Bool :=
  match r with
  | .atom 0 0 => pure true
  | .atom 1 0 => pure false
  | _ => failure

def advance (a : Ref) : Op H Ref := do
  let t ← R.u3k (← u3t R a)
  R.u3z a
  pure t

def stopScan (a b : Ref) (result : Bool) : Op H Ref := do
  R.u3z a
  R.u3z b
  pure (flag (result = true))

def scanLoop (stop : Bool) : Nat → Ref → Ref → Op H Ref
  | 0, _, _ => failure
  | fuel+1, a, b => do
    if 0 = a.val then stopScan R a b (!stop) else
      let i ← u3h R a
      let value ← boolean (← slam b (← R.u3k i))
      if stop = value then stopScan R a b stop else
        scanLoop stop fuel (← advance R a) b

def scan (stop : Bool) (fuel : Nat) (a b : Ref) : Op H Ref := do
  if 0 = a.val then pure (flag ((!stop) = true)) else
    let site ← R.u3k b
    let _ ← R.u3k a
    scanLoop R slam stop fuel a site

abbrev Emit (H : Type) := Ref → Ref → Draft → Slot → Op H (Draft × Slot)

def emitTurn : Emit H := fun i b pro lit => do
  let (pro, hed, tel) ← defcons R pro lit
  let pro ← store pro hed (← slam b (← R.u3k i))
  pure (pro, tel)

def emitFilter (keep : Bool) : Emit H := fun head b pro lit => do
  let i ← R.u3k (← R.u3k head)
  let test ← boolean (← slam b i)
  if test = keep then
    let (pro, hed, tel) ← defcons R pro lit
    let pro ← store pro hed i
    pure (pro, tel)
  else
    R.u3z i
    pure (pro, lit)

def emitMurn : Emit H := fun i b pro lit => do
  let res ← slam b (← R.u3k i)
  if (0 : Noun) ≠ res.val then
    let (pro, hed, tel) ← defcons R pro lit
    let pro ← store pro hed (← R.u3k (← u3t R res))
    R.u3z res
    pure (pro, tel)
  else pure (pro, lit)

def finishMap (pro : Draft) (lit : Slot) : Op H Ref := do
  let pro ← store pro lit nul
  publish R pro

def mapLoop (emit : Emit H) : Nat → Ref → Ref → Draft → Slot → Op H Ref
  | 0, _, _, _, _ => failure
  | fuel+1, a, b, pro, lit => do
    if 0 = a.val then
      R.u3z b
      finishMap R pro lit
    else
      let i ← u3h R a
      let (pro, lit) ← emit i b pro lit
      mapLoop emit fuel (← advance R a) b pro lit

def buildList (emit : Emit H) (fuel : Nat) (a b : Ref) : Op H Ref := do
  if 0 = a.val then finishMap R (.gap []) .pro else
    let site ← R.u3k b
    let _ ← R.u3k a
    mapLoop R emit fuel a site (.gap []) .pro

/-- Axis 13 of the gate holds the initial accumulator. -/
def seed (b : Ref) : Op H Ref := do
  R.u3k (← u3t R (← sample R b))

def rollLoop : Nat → Ref → Ref → Ref → Op H Ref
  | 0, _, _, _ => failure
  | fuel+1, a, b, pro => do
    if 0 = a.val then
      R.u3z b
      pure pro
    else
      let i ← u3h R a
      let pro ← slam b (← consM R (R.u3k i) (pure pro))
      rollLoop fuel (← advance R a) b pro

def rollList (fuel : Nat) (a b : Ref) : Op H Ref := do
  let pro ← seed R b
  if 0 = a.val then pure pro else
    let site ← R.u3k b
    let _ ← R.u3k a
    rollLoop R slam fuel a site pro

/-- The road pile is modeled by a LIFO list of owned references. -/
def pilePush : Nat → Ref → List Ref → Op H (List Ref)
  | 0, _, _ => failure
  | fuel+1, t, stack => do
    if 0 = t.val then pure stack else
      let (i,t) ← u3x_cell R t
      let top ← R.u3k i
      pilePush fuel t (top :: stack)

def pilePop (b : Ref) : List Ref → Ref → Op H Ref
  | [], pro => do
    R.u3z b
    pure pro
  | top :: stack, pro => do
    let pro ← slam b (← R.u3nc top pro)
    pilePop b stack pro

def reelList (fuel : Nat) (a b : Ref) : Op H Ref := do
  let pro ← seed R b
  if 0 = a.val then pure pro else
    let stack ← pilePush R fuel a []
    let site ← R.u3k b
    pilePop R slam site stack pro

end Jets.C
