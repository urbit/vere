import Jets.Memory

/-! Deferred construction in pkg/noun/imprison.c and jets/b/weld.c.
    An unfinished cell cannot be used as a Ref. Slots are symbolic pointers,
    and an invalid write or premature return fails the computation. -/

namespace Jets

def Ref.addr : Ref → Nat
  | .cell i .. | .atom _ i => i

/-- Freshness includes indirectly stored atoms and descendants of caller roots. -/
def Fresh (rs : List Ref) (i : Nat) := i ≠ 0 ∧ ∀ {x}, Live rs x → x.addr ≠ i

variable {H : Type} (R : Runtime H)

/-- Additional primitive assumptions for deferred allocation. In particular
    there is no axiom that a prefix is well formed or that weld fills it. -/
structure DeferredLaws : Prop extends Laws R where
  reserve : ∀ {s rs}, Own R s rs →
    ∃ i t, R.reserve.run s = some (i, t) ∧ Own R t rs ∧
      R.pending t = i :: R.pending s ∧ i ∉ R.pending s ∧ Fresh rs i
  gain_pending : ∀ {s t a}, (R.u3k a).run s = some (a, t) → R.pending t = R.pending s
  lose_pending : ∀ {s t a}, (R.u3z a).run s = some ((), t) → R.pending t = R.pending s
  sealCell : ∀ {s rs i ids a b}, R.pending s = i :: ids → Own R s (a :: b :: rs) →
    ∃ t, (R.sealCell i a b).run s = some ((), t) ∧ Own R t (.cell i a b :: rs) ∧
      R.pending t = ids

namespace C

inductive Slot where
  | pro
  | hed (addr : Nat)
  | tel (addr : Nat)
  deriving DecidableEq

/-- Newest first. Each frame owns a reserved cell and exactly one retained
    head. Every tail except the newest one points to the next cell. -/
abbrev Frames := List (Nat × Ref)

def cursor : Frames → Slot
  | [] => .pro
  | (i, _) :: _ => .tel i

inductive Draft where
  | gap (fs : Frames)                     -- only the cursor is writable
  | blank (fs : Frames) (addr : Nat)      -- the new cell has two empty slots
  | full (fs : Frames) (suffix : Ref)     -- no empty slots remain

/-- *lit = u3i_defcons(&hed, &tel). The link consumes the old hole. -/
def defcons (d : Draft) (lit : Slot) : Op H (Draft × Slot × Slot) := do
  let .gap fs := d | failure
  if lit ≠ cursor fs then failure else
    let i ← R.reserve
    pure (.blank fs i, .hed i, .tel i)

/-- A store must target the outstanding slot, including its address.
    Writing the head exposes the tail as the sole remaining obligation. -/
def store (d : Draft) (p : Slot) (v : Ref) : Op H Draft :=
  match d with
  | .blank fs i => if p = .hed i then pure (.gap ((i,v) :: fs)) else failure
  | .gap fs => if p = cursor fs then pure (.full fs v) else failure
  | .full .. => failure

/-- At return, account for the already-linked edges from the final tail
    back to pro. The fold updates the proof ledger only. -/
def sealAll : Frames → Ref → Op H Ref
  | [], b => pure b
  | (i,a) :: fs, b => do
    R.sealCell i a b
    sealAll fs (.cell i a b)

def publish : Draft → Op H Ref
  | .full fs b => sealAll R fs b
  | _ => failure

/-- Publication requires every field to have been written. This check
    precedes any invocation of the runtime's ownership operations. -/
theorem publish_full {d : Draft} {s t : H} {r : Ref}
    (ok : (publish R d).run s = some (r,t)) : ∃ fs b, d = .full fs b := by
  cases d with
  | gap | blank => cases ok
  | full => exact ⟨_, _, rfl⟩

/-- After the head store even the same pointer cannot be written again. -/
theorem head_once (fs : Frames) (i : Nat) (x y : Ref) (s : H) :
    (do
      let d ← store (.blank fs i) (.hed i) x
      store d (.hed i) y : Op H Draft).run s = none := by
  simp [store, cursor]
  rfl

end C
end Jets
