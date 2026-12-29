import Jets.Noun

namespace Jets.Nock

/-- Turn the bits below the leading 1 into a path, most significant first. -/
private def bits : Nat → Nat → List Bool → List Bool
  | 0, _, acc => acc
  | k+1, n, acc => bits k (n/2) (decide (n%2 = 1) :: acc)

private def get : List Bool → Noun → Option Noun
  | [], s => some s
  | false :: p, .cell h _ => get p h
  | true :: p, .cell _ t => get p t
  | _ :: _, .atom _ => none

private def put (v : Noun) : List Bool → Noun → Option Noun
  | [], _ => some v
  | false :: p, .cell h t => (fun a => a ◃ t) <$> put v p h
  | true :: p, .cell h t => (fun b => h ◃ b) <$> put v p t
  | _ :: _, .atom _ => none

def slot (n : Nat) (s : Noun) : Option Noun :=
  if n = 0 then none else get (bits n.log2 n []) s

def edit (n : Nat) (v s : Noun) : Option Noun :=
  if n = 0 then none else put v (bits n.log2 n []) s

/-- Successful, unjetted Nock evaluation, restricted to the rules used here.
    The dynamic hint in 11 must itself evaluate. No rule for an invalid axis. -/
inductive Eval : Noun → Noun → Noun → Prop where
  | pair : Eval s (a ◃ b) x → Eval s c y → Eval s ((a ◃ b) ◃ c) (x ◃ y)
  | axis : slot i s = some x → Eval s (0 ◃ .atom i) x
  | const : Eval s (1 ◃ x) x
  | cell : Eval s f (a ◃ b) → Eval s (3 ◃ f) 0
  | atom : Eval s f (.atom n) → Eval s (3 ◃ f) 1
  | inc : Eval s f (.atom n) → Eval s (4 ◃ f) (.atom (n+1))
  | eq : Eval s a x → Eval s b y → Eval s (5 ◃ a ◃ b) (loobean (x = y))
  | yes : Eval s a 0 → Eval s b x → Eval s (6 ◃ a ◃ b ◃ c) x
  | no : Eval s a 1 → Eval s c x → Eval s (6 ◃ a ◃ b ◃ c) x
  | seq : Eval s a t → Eval t b x → Eval s (7 ◃ a ◃ b) x
  | push : Eval s a t → Eval (t ◃ s) b x → Eval s (8 ◃ a ◃ b) x
  | call : Eval s f t → slot i t = some g → Eval t g x → Eval s (9 ◃ .atom i ◃ f) x
  | set : Eval s b v → Eval s c t → edit i v t = some x →
      Eval s (10 ◃ (.atom i ◃ b) ◃ c) x
  | hint : Eval s a v → Eval s b x → Eval s (11 ◃ (.atom i ◃ a) ◃ b) x

end Jets.Nock

namespace Jets.Nock.Eval

theorem same {s a b x : Noun} (ha : Eval s a x) (hb : Eval s b x) :
    Eval s (5 ◃ a ◃ b) 0 := by
  simpa [loobean] using eq ha hb

theorem diff {s a b x y : Noun} (ha : Eval s a x) (hb : Eval s b y) (h : x ≠ y) :
    Eval s (5 ◃ a ◃ b) 1 := by
  simpa [loobean, h] using eq ha hb

/-- Erase the repeated "if p then yes else no" produced by Hoon. -/
theorem bool {s a : Noun} {p : Prop} [Decidable p] (h : Eval s a (loobean p)) :
    Eval s (6 ◃ a ◃ (1 ◃ 0) ◃ (1 ◃ 1)) (loobean p) := by
  unfold loobean at *
  split <;> simp_all only [ite_true, ite_false]
  · exact yes h const
  · exact no h const

end Jets.Nock.Eval

namespace Jets.Nock
theorem Eval.unique {s f x y : Noun} (e : Eval s f x) (d : Eval s f y) : x = y := by
  have : (0 : Noun) ≠ 1 := by decide
  induction e generalizing y <;> cases d <;> grind
end Jets.Nock
