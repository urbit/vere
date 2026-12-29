import Jets.Workspace
import Jets.Quick

namespace Jets.Fragment.Workspace
open C

inductive Item where
  | current | pivot

structure Arg where
  item : Item
  retain : Bool

structure Partition where
  head : Arg
  tail : Arg
  yes : Side
  no : Side
  store : Side
  copy1 : Copy
  copy2 : Copy
  call1 : Slice
  call2 : Slice

def partition : Partition :=
  ⟨⟨.current,true⟩, ⟨.pivot,true⟩, .left, .right, .left, first, second,
    first.toSlice, second.toSlice⟩

variable {H : Type} (R : Runtime H) (slam : Slam H)

def Arg.read (arg : Arg) (x pivot : Ref) : Op H Ref :=
  let v := match arg.item with
    | .current => x
    | .pivot => pivot
  if arg.retain then R.u3k v else pure v

/-- The unread suffix starts at i_w. Each initialized scratch prefix
    has length equal to its post-incrementing write cursor. -/
def scan (u : Partition) (cap : Nat) (b pivot : Ref) :
    List Ref → List Ref → List Ref → Op H (List Ref × List Ref)
  | [], l, r => pure (l,r)
  | x :: xs, l, r => do
    let sam ← consM R (u.head.read R x pivot) (u.tail.read R x pivot)
    let yes ← boolean (← slam b sam)
    match (if yes then u.yes else u.no) with
    | .left => if l.length < cap then scan u cap b pivot xs (l ++ [x]) r else failure
    | .right => if r.length < cap then scan u cap b pivot xs l (r ++ [x]) else failure

theorem scan_eq (cap : Nat) (b pivot : Ref) (xs l r : List Ref) :
    scan R slam partition cap b pivot xs l r = distribute R slam cap b pivot xs l r := by
  induction xs generalizing l r with
  | nil => rfl
  | cons x xs ih =>
    rw [scan, distribute]
    congr 1
    funext sam
    congr 1
    funext result
    congr 1
    funext yes
    simp only [ih]
    cases yes <;> rfl

def Slice.view (s : Slice) (l r a : List Ref) :=
  (a.drop (s.pos.index l)).take (s.count.data l r).length

/-- Recursive calls borrow disjoint views. Joining them around the
    untouched slot represents the caller's view after both returns. -/
def runQuick (u : Partition) (width cap : Nat) (b : Ref) :
    Nat → Nat → List Ref → Op H (List Ref)
  | 0, _, _ => failure
  | fuel+1, off, buf => do
    if off + buf.length > cap then return ← failure
    match buf with
    | [] | [_] => pure buf
    | pivot :: x :: xs =>
      let (l,r) ← scan R slam u cap b pivot (x :: xs) [] []
      let some a := restore u.store u.copy1 u.copy2 width cap off buf pivot l r | failure
      let some mid := a[(u.store.data l r).length]? | failure
      let left ← runQuick u width cap b fuel (off + u.call1.pos.index l) (u.call1.view l r a)
      let right ← runQuick u width cap b fuel (off + u.call2.pos.index l) (u.call2.view l r a)
      pure (left ++ mid :: right)

theorem quick_eq {width : Nat} (hw : 0 < width) (cap : Nat) (b : Ref)
    (fuel off : Nat) (buf : List Ref) :
    runQuick R slam partition width cap b fuel off buf = quick R slam cap b fuel off buf := by
  induction fuel generalizing off buf with
  | zero => rfl
  | succ fuel ih =>
    cases buf with
    | nil => rfl
    | cons pivot rest => cases rest with
      | nil => rfl
      | cons x xs =>
        rw [runQuick, quick]
        simp only [scan_eq, show partition.store = .left from rfl,
          show partition.copy1 = first from rfl, show partition.copy2 = second from rfl,
          restore_eq hw, ih]
        simp only [Slice.view, show partition.call1 = first.toSlice from rfl,
          show partition.call2 = second.toSlice from rfl, first, second, Side.data,
          Offset.index, List.drop_zero, Nat.add_zero, ← Nat.add_assoc]
        rfl

/-- After both byte copies the recursive arguments are exact views,
    including a possible one-past pointer for an empty right slice. -/
theorem views {width cap off : Nat} {buf l r : List Ref} (pivot : Ref)
    (hw : 0 < width) (fit : off + buf.length ≤ cap)
    (len : l.length + 1 + r.length = buf.length) :
    ∃ a, restore .left first second width cap off buf pivot l r = some a ∧
      partition.call1.view l r a = l ∧ a[l.length]? = some pivot ∧
      partition.call2.view l r a = r ∧
      off + l.length < off + partition.call2.pos.index l ∧
      off + partition.call2.pos.index l + r.length ≤ cap := by
  rw [restore_eq hw, Raw.copy_ok pivot fit len]
  refine ⟨_,rfl,?_,by simp,?_,?_,?_⟩
  · exact List.take_left
  · change ((l ++ pivot :: r).drop (l.length+1)).take r.length = r
    rw [← List.drop_drop, List.drop_left]
    exact List.take_length
  all_goals simp only [partition, second, Offset.index]; omega

theorem quick_correct {s : H} {rs buf : List Ref} {b : Ref} {p : CompareGate}
    {width cap off fuel : Nat} (M : Laws R) (hw : 0 < width)
    (enough : buf.length < fuel) (fit : off + buf.length ≤ cap)
    (own : Own R s rs) (hb : Live rs b) (live : ∀ x ∈ buf, Live rs x)
    (spec : SortCalls R slam b (buf.map Ref.val) p) :
    ∃ out t, (runQuick R slam partition width cap b fuel off buf).run s = some (out,t) ∧
      out.Perm buf ∧ out.map Ref.val = pivotSort p fuel (buf.map Ref.val) ∧ Own R t rs := by
  rw [quick_eq R slam hw]
  exact quick_run M fuel enough fit own hb live spec

end Jets.Fragment.Workspace
