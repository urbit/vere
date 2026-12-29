import Jets.Noun

namespace Jets

/-- Logical handles. Address 0 on an atom denotes an immediate. Equal values
    can have distinct handles, and a handle can occur more than once. -/
inductive Ref where
  | atom (n addr : Nat)
  | cell (addr : Nat) (head tail : Ref)
  deriving DecidableEq

def Ref.val : Ref → Noun
  | .atom n _ => .atom n
  | .cell _ h t => h.val ◃ t.val

def Ref.counted : Ref → Bool
  | .atom _ 0 => false
  | _ => true

def nul := Ref.atom 0 0

def flag (p : Prop) [Decidable p] : Ref := if p then nul else .atom 1 0

/-- Borrowing requires a path from an existing root. It doesn't create
    a credit that can be passed to u3z or transferred into a new cell. -/
inductive Live (roots : List Ref) : Ref → Prop where
  | root : r ∈ roots → Live roots r
  | head : Live roots (.cell i a b) → Live roots a
  | tail : Live roots (.cell i a b) → Live roots b

theorem Live.weaken {rs : List Ref} {a : Ref} (h : Live rs a) (x : Ref) :
    Live (x :: rs) a := by
  induction h with
  | root m => exact .root (List.mem_cons_of_mem _ m)
  | head _ ih => exact ih.head
  | tail _ ih => exact ih.tail

abbrev Op (H α : Type) := StateT H Option α

/-- The state includes a ghost inventory of the caller's outstanding root
    references. Internal edges belong to the allocator, not the caller. -/
structure Runtime (H : Type) where
  valid : H → Prop
  roots : H → List Ref
  read : Ref → Op H Ref
  u3k : Ref → Op H Ref
  u3z : Ref → Op H Unit
  u3nc : Ref → Ref → Op H Ref
  /-- Modulus of unsigned c3_w arithmetic (2^32 or 2^64). -/
  wordMod : Nat
  u3i_word : Nat → Op H Ref
  wed : Ref → Ref → Op H Unit
  /-- Deferred allocations, newest first. Their fields are tracked separately
      from the inventory of ready-to-use nouns. -/
  pending : H → List Nat
  reserve : Op H Nat
  /-- Ghost transfer of two owned references into an already allocated cell.
      This changes the accounting only. There is no second allocation. -/
  sealCell : Nat → Ref → Ref → Op H Unit
  /-- C permits either order for evaluating function arguments. -/
  leftFirst : H → Bool

variable {H : Type} (R : Runtime H)

def Own (s : H) (rs : List Ref) : Prop :=
  R.valid s ∧ (R.roots s).Perm (rs.filter Ref.counted)

/-- The assumed Vere API, as local hypotheses rather than global axioms.
    Allocation and gains are assumed to have sufficient resources.
    Unification may change the heap but must preserve logical handles. -/
structure Laws : Prop where
  read : ∀ {s rs a}, Own R s rs → Live rs a → (R.read a).run s = some (a, s)
  gain : ∀ {s rs a}, Own R s rs → Live rs a →
    ∃ t, (R.u3k a).run s = some (a, t) ∧ Own R t (a :: rs)
  lose : ∀ {s rs a}, Own R s (a :: rs) →
    ∃ t, (R.u3z a).run s = some ((), t) ∧ Own R t rs
  cons : ∀ {s rs a b}, Own R s (a :: b :: rs) →
    ∃ i t, (R.u3nc a b).run s = some (.cell i a b, t) ∧ Own R t (.cell i a b :: rs)
  wed : ∀ {s rs a b}, Own R s rs → Live rs a → Live rs b → a.val = b.val →
    ∃ t, (R.wed a b).run s = some ((), t) ∧ Own R t rs

/-- The constructor may allocate an indirect atom. -/
structure WordLaws : Prop extends Laws R where
  word : ∀ {s rs n}, Own R s rs → n < R.wordMod →
    ∃ i t, (R.u3i_word n).run s = some (.atom n i, t) ∧ Own R t (.atom n i :: rs)

/-- Exact postcondition. A failed operation, a leaked root or a missing
    output credit cannot witness this predicate. -/
def Returns (s : H) (op : Op H Ref) (out : Noun) (frame : List Ref) : Prop :=
  ∃ r t, op.run s = some (r, t) ∧ r.val = out ∧ Own R t (r :: frame)

variable {R} {s : H} {rs : List Ref}

theorem Own.swap {a b : Ref} (h : Own R s (a :: b :: rs)) : Own R s (b :: a :: rs) :=
  ⟨h.1, h.2.trans ((List.Perm.swap b a rs).filter _)⟩

theorem Own.nul (h : Own R s rs) : Own R s (Jets.nul :: rs) := h

theorem Own.flag (h : Own R s rs) (p : Prop) [Decidable p] :
    Own R s (Jets.flag p :: rs) := by unfold Jets.flag; split <;> exact h

theorem flag_val (p : Prop) [Decidable p] : (flag p).val = loobean p := by
  unfold flag loobean; split <;> rfl

end Jets
