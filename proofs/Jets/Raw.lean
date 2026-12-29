import Jets.Memory

/-! Local raw storage for jets/b/sort.c. Offsets and lengths are in
    whole noun slots. The private allocation has its own address space,
    disjoint from noun handles. Each view contains only its initialized
    prefix. An unused scratch suffix, including old bits, is inaccessible. -/
namespace Jets.Raw

structure Layout where
  bytes : Nat
  sizeMod : Nat

def Fits (abi : Layout) (n : Nat) : Prop :=
  0 < abi.bytes ∧ 3 * n * abi.bytes < abi.sizeMod

instance (abi : Layout) (n : Nat) : Decidable (Fits abi n) := by unfold Fits; infer_instance

/-- One allocation local to this invocation. None denotes a free slot. -/
abbrev Heap := Option Nat

def malloc (abi : Layout) (n : Nat) : Op Heap Unit := fun h =>
  if h = none ∧ Fits abi n then some ((), some (3*n)) else none

def free (base : Nat) : Op Heap Unit := fun h =>
  if base = 0 ∧ h.isSome then some ((), none) else none

/-- Absolute source and destination ranges must fit the same live block.
    Empty intervals may start one past the last slot. -/
def Safe (slots src dst count : Nat) :=
  src + count ≤ slots ∧ dst + count ≤ slots ∧
  (src + count ≤ dst ∨ dst + count ≤ src ∨ count = 0)

instance (s i j k : Nat) : Decidable (Safe s i j k) := by unfold Safe; infer_instance

/-- Views of the source and destination are separated. A source shorter
    than the requested copy contains uninitialized memory. -/
def memcpy (slots src base pos count : Nat) (buf data : List Ref) : Option (List Ref) :=
  if Safe slots src (base+pos) count ∧ count ≤ data.length ∧ pos + count ≤ buf.length then
    some (buf.take pos ++ data.take count ++ buf.drop (pos+count))
  else none

def copyBack (cap off : Nat) (buf : List Ref) (pivot : Ref) (l r : List Ref) :
    Option (List Ref) := do
  guard (off + buf.length ≤ cap ∧ l.length < buf.length)
  let a := buf.take l.length ++ [pivot] ++ buf.drop (l.length+1)
  let a ← memcpy (3*cap) cap off 0 l.length a l
  memcpy (3*cap) (2*cap) off (l.length+1) r.length a r

theorem copy_ok {cap off : Nat} {buf l r : List Ref} (pivot : Ref)
    (fit : off + buf.length ≤ cap) (len : l.length + 1 + r.length = buf.length) :
    copyBack cap off buf pivot l r = some (l ++ pivot :: r) := by
  let a := buf.take l.length ++ [pivot] ++ buf.drop (l.length+1)
  have size : a.length = buf.length := by simp [a]; omega
  have left : memcpy (3*cap) cap off 0 l.length a l =
      some (l ++ pivot :: buf.drop (l.length+1)) := by
    unfold memcpy
    rw [ite_eq_left (by unfold Safe; omega)]
    have h : (buf.take l.length).length = l.length := by simp; omega
    simp [a, List.append_assoc, h]
  have right : memcpy (3*cap) (2*cap) off (l.length+1) r.length
      (l ++ pivot :: buf.drop (l.length+1)) r = some (l ++ pivot :: r) := by
    unfold memcpy
    have size' : (l ++ pivot :: buf.drop (l.length+1)).length = buf.length := by simp; omega
    rw [ite_eq_left (by unfold Safe; omega), List.drop_eq_nil_of_le (i := l.length+1+r.length) (by omega)]
    simp [List.take_append, List.take_of_length_le (show l.length ≤ l.length+1 by omega)]
  have inbounds : l.length < buf.length := by omega
  unfold copyBack
  change (do
    guard (off + buf.length ≤ cap ∧ l.length < buf.length)
    let b ← memcpy (3*cap) cap off 0 l.length a l
    memcpy (3*cap) (2*cap) off (l.length+1) r.length b r) = _
  simp [guard, fit, inbounds, left, right]

/-- The check on the final state makes a missing free observable. -/
def scope {H α : Type} (abi : Layout) (n : Nat) (work : Nat → Op H α) : Op H α := fun s => do
  let (_, block) ← (malloc abi n).run none
  let some slots := block | none
  let result ← (work (slots / 3)).run s
  let (_, final) ← (free 0).run block
  guard (final = none)
  pure result

theorem scope_ok {H α : Type} {abi : Layout} {n : Nat} (fit : Fits abi n)
    (work : Nat → Op H α) (s : H) : (scope abi n work).run s = (work n).run s := by
  simp [scope, StateT.run, malloc, free, fit, guard]

/-- Disjointness and bounds survive conversion to byte addresses. -/
theorem bytes_safe {abi : Layout} {n src dst count : Nat} (fit : Fits abi n)
    (h : Safe (3*n) src dst count) :
    Safe (3*n*abi.bytes) (src*abi.bytes) (dst*abi.bytes) (count*abi.bytes) ∧
    (src+count)*abi.bytes < abi.sizeMod ∧ (dst+count)*abi.bytes < abi.sizeMod := by
  obtain ⟨a,b,c⟩ := h
  have x := Nat.mul_le_mul_right abi.bytes a
  have y := Nat.mul_le_mul_right abi.bytes b
  refine ⟨?_, Nat.lt_of_le_of_lt x fit.2, Nat.lt_of_le_of_lt y fit.2⟩
  unfold Safe
  simp only [← Nat.add_mul]
  refine ⟨x,y,?_⟩
  rcases c with e | e | e
  · exact .inl (Nat.mul_le_mul_right _ e)
  · exact .inr (.inl (Nat.mul_le_mul_right _ e))
  · exact .inr (.inr (by rw [e, Nat.zero_mul]))

end Jets.Raw
