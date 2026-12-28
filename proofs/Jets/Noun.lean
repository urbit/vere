import Std

namespace Jets

inductive Noun where
  | atom (n : Nat)
  | cell (head tail : Noun)
  deriving DecidableEq, Repr

instance (n : Nat) : OfNat Noun n := ⟨.atom n⟩
infixr:60 " ◃ " => Noun.cell

/-- A loobean is 0 for yes and 1 for no. -/
def loobean (p : Prop) [Decidable p] : Noun := if p then 0 else 1

def list : List Noun → Noun
  | [] => 0
  | x :: xs => x ◃ list xs

/-- Hoon's (tree) mold. No ordering or balancing invariant is needed for +tap. -/
inductive Tree where
  | empty
  | node (value : Noun) (left right : Tree)

def Tree.noun : Tree → Noun
  | .empty => 0
  | .node n l r => n ◃ l.noun ◃ r.noun

def Tree.tap : Tree → List Noun
  | .empty => []
  | .node n l r => r.tap ++ n :: l.tap

end Jets
