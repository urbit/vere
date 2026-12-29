import Jets.Raw

namespace Jets.Fragment.Workspace

inductive Ptr where
  | arr | lef | rit

structure Allocation where
  triple : Bool
  leftBase : Ptr
  rightBase : Ptr
  release : Option Ptr

def layout : Allocation := ⟨true, .arr, .lef, some .arr⟩

/-- Local pointers are offsets from a single malloc. A declaration
    cannot use the pointer it is initializing. Only the proven three
    adjacent, equal slices can be passed to the split-view interpreter. -/
def bases (u : Allocation) (n : Nat) : Option (Ptr → Nat) := do
  let l ← match u.leftBase with
    | .arr => some n
    | _ => none
  let r ← match u.rightBase with
    | .arr => some n
    | .lef => some (l+n)
    | .rit => none
  guard (l = n ∧ r = 2*n)
  return fun
    | .arr => 0
    | .lef => l
    | .rit => r

def scope {H α : Type} (u : Allocation) (abi : Raw.Layout) (n : Nat)
    (work : Nat → Op H α) : Op H α := fun s => do
  guard u.triple
  let (_, block) ← (Raw.malloc abi n).run none
  let some slots := block | none
  let addr ← bases u n
  let result ← (work (slots / 3)).run s
  let (_, final) ← match u.release with
    | some ptr => (Raw.free (addr ptr)).run block
    | none => some ((), block)
  guard (final = none)
  pure result

theorem scope_eq {H α : Type} (abi : Raw.Layout) (n : Nat) (work : Nat → Op H α) :
    scope layout abi n work = Raw.scope abi n work := by
  funext s
  simp [scope, layout, bases, Nat.two_mul, guard, Raw.scope]
  rfl

inductive Side where
  | left | right

inductive Offset where
  | start | afterLeft

structure Slice where
  pos : Offset
  count : Side

structure Copy extends Slice where
  src : Side

def first : Copy := ⟨⟨.start, .left⟩, .left⟩
def second : Copy := ⟨⟨.afterLeft, .right⟩, .right⟩

def Side.data (l r : List Ref) : Side → List Ref
  | .left => l
  | .right => r

def Side.base (cap : Nat) : Side → Nat
  | .left => cap
  | .right => 2*cap

def Offset.index (l : List Ref) : Offset → Nat
  | .start => 0
  | .afterLeft => l.length+1

/-- Typed pointers advance in noun slots. memcpy alone takes bytes.
    There is no rule for copying a partial handle. -/
def memcpy (width cap src off pos bytes : Nat) (a data : List Ref) : Option (List Ref) := do
  guard (0 < width ∧ bytes % width = 0)
  Raw.memcpy (3*cap) src off pos (bytes / width) a data

theorem memcpy_safe {abi : Raw.Layout} {cap src off pos bytes : Nat}
    {a data out : List Ref} (fit : Raw.Fits abi cap)
    (ok : memcpy abi.bytes cap src off pos bytes a data = some out) :
    Raw.Safe (3*cap*abi.bytes) (src*abi.bytes) ((off+pos)*abi.bytes) bytes ∧
    src*abi.bytes + bytes < abi.sizeMod ∧ (off+pos)*abi.bytes + bytes < abi.sizeMod ∧
    bytes ≤ data.length * abi.bytes ∧ pos * abi.bytes + bytes ≤ a.length * abi.bytes := by
  simp [memcpy, guard, fit.1] at ok
  split at ok
  · rename_i aligned
    simp [Raw.memcpy] at ok
    obtain ⟨⟨safe,read,write⟩,_⟩ := ok
    obtain ⟨disjoint,x,y⟩ := Raw.bytes_safe fit safe
    have eq : bytes / abi.bytes * abi.bytes = bytes := by
      rw [Nat.div_mul_cancel (Nat.dvd_of_mod_eq_zero aligned)]
    simpa only [Nat.add_mul, eq] using
      And.intro disjoint (And.intro x (And.intro y (And.intro (Nat.mul_le_mul_right abi.bytes read)
        (Nat.mul_le_mul_right abi.bytes write))))
  · contradiction

def Copy.run (c : Copy) (width cap off : Nat) (l r a : List Ref) :=
  memcpy width cap (c.src.base cap) off (c.pos.index l)
    ((c.count.data l r).length * width) a (c.src.data l r)

def restore (idx : Side) (x y : Copy) (width cap off : Nat)
    (buf : List Ref) (pivot : Ref) (l r : List Ref) : Option (List Ref) := do
  let i := (idx.data l r).length
  guard (off + buf.length ≤ cap ∧ i < buf.length)
  let a := buf.take i ++ [pivot] ++ buf.drop (i+1)
  let a ← x.run width cap off l r a
  y.run width cap off l r a

theorem restore_eq {width : Nat} (hw : 0 < width) (cap off : Nat)
    (buf : List Ref) (pivot : Ref) (l r : List Ref) :
    restore .left first second width cap off buf pivot l r =
      Raw.copyBack cap off buf pivot l r := by
  simp [restore, first, second, Copy.run, Side.base, Side.data, Offset.index, memcpy,
    guard, hw, Nat.mul_div_cancel _ hw, Raw.copyBack]
  rfl

end Jets.Fragment.Workspace
