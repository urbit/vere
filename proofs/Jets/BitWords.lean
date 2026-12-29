import Jets.Shifts
namespace Jets

inductive LogicOp where
  | both | either | different
  deriving DecidableEq

def LogicOp.apply : LogicOp → Nat → Nat → Nat
  | .both, a, b => a &&& b
  | .either, a, b => a ||| b
  | .different, a, b => a ^^^ b

theorem LogicOp.comm (op : LogicOp) (a b : Nat) : op.apply a b = op.apply b a := by
  cases op <;> simp [apply,Nat.and_comm,Nat.or_comm,Nat.xor_comm]

theorem LogicOp.split (op : LogicOp) (a b w : Nat) :
    op.apply (a % 2^w) (b % 2^w) + 2^w * op.apply (a / 2^w) (b / 2^w) = op.apply a b := by
  have h := Nat.mod_add_div (op.apply a b) (2^w)
  cases op <;> simp only [apply, Nat.and_div_two_pow,Nat.and_mod_two_pow,
    Nat.or_div_two_pow,Nat.or_mod_two_pow,Nat.xor_div_two_pow,Nat.xor_mod_two_pow] at h ⊢ <;> exact h

namespace C
/-- Remaining lengths of the longer and shorter word buffers and the
    remaining output capacity. Removing a low word advances a view.
    With the shorter buffer exhausted, copy the longer suffix in one
    operation into the separate output slab for OR and XOR. -/
def wordLoop (op : LogicOp) (w : Nat) : Nat → Nat → Nat → Nat → Nat → Option Nat
  | na, 0, cap, a, _ =>
    if op = .both then (if cap = 0 then some 0 else none)
    else if na = cap then some (a % 2^(w*na)) else none
  | 0, _+1, _, _, _ | _, _+1, 0, _, _ => none
  | na+1, nb+1, cap+1, a, b => do
    let low := op.apply (a % 2^w) (b % 2^w)
    let rest ← wordLoop op w na nb cap (a / 2^w) (b / 2^w)
    pure (low + 2^w * rest)

def room (op : LogicOp) (na nb : Nat) := if op = .both then nb else na

theorem words_ok (op : LogicOp) (w na nb a b : Nat) (le : nb ≤ na)
    (ha : a < 2^(w*na)) (hb : b < 2^(w*nb)) :
    wordLoop op w na nb (room op na nb) a b = some (op.apply a b) := by
  induction nb generalizing na a b with
  | zero =>
    simp at hb
    have z : b = 0 := by omega
    subst b
    cases op <;> simp [wordLoop,room,LogicOp.apply,Nat.mod_eq_of_lt ha]
  | succ nb ih =>
    cases na with
    | zero => omega
    | succ na =>
      have next (x n : Nat) (h : x < 2^(w*(n+1))) : x / 2^w < 2^(w*n) := by
        rw [Nat.div_lt_iff_lt_mul (Nat.two_pow_pos _),← Nat.pow_add,← Nat.mul_succ]
        exact h
      have cap : room op (na+1) (nb+1) = room op na nb + 1 := by unfold room; split <;> rfl
      rw [cap, wordLoop, ih _ _ _ (by omega) (next _ _ ha) (next _ _ hb)]
      simp [LogicOp.split]

def wordCount (lg n : Nat) := Max.max 1 (blocks lg n)

def bitSlab (op : LogicOp) (lg a b : Nat) : Option Nat :=
  let na := wordCount lg a
  let nb := wordCount lg b
  if na < nb then wordLoop op (2^lg) nb na (room op nb na) b a
  else wordLoop op (2^lg) na nb (room op na nb) a b

theorem bitSlab_ok (op : LogicOp) (lg a b : Nat) :
    bitSlab op lg a b = some (op.apply a b) := by
  have bound (x : Nat) : x < 2^(2^lg * wordCount lg x) :=
    (blocks_le lg x _).mp (Nat.le_max_right _ _)
  unfold bitSlab
  dsimp only
  split
  · rw [words_ok _ _ _ _ _ _ (by omega) (bound b) (bound a), LogicOp.comm op b a]
  · exact words_ok _ _ _ _ _ _ (by omega) (bound a) (bound b)

variable {H : Type} (R : Runtime H) (mint : Mint H)
def bitwise (op : LogicOp) (lg : Nat) (x y : Ref) : Op H Ref := do
  if op = .both ∧ (x.val = 0 ∨ y.val = 0) then return nul
  let .atom a i ← R.read x | failure
  let .atom b j ← R.read y | failure
  if i = 0 ∧ j = 0 then return .atom (op.apply a b) 0
  finalize mint (bitSlab op lg a b)

variable {R mint}
theorem bitwise_run (M : AtomLaws R mint) {s : H} {rs : List Ref}
    {x y : Ref} {a b : Nat} (own : Own R s rs) (hx : Live rs x) (hy : Live rs y)
    (vx : x.val = .atom a) (vy : y.val = .atom b) (op : LogicOp) (lg : Nat) :
    Returns R s (bitwise R mint op lg x y) (.atom (op.apply a b)) rs := by
  obtain ⟨i,rfl⟩ := Entry.atom vx
  obtain ⟨j,rfl⟩ := Entry.atom vy
  unfold bitwise
  split
  · rename_i early
    obtain ⟨rfl,z⟩ := early
    refine ⟨nul,s,rfl,?_,own.nul⟩
    change Noun.atom a = .atom 0 ∨ Noun.atom b = .atom 0 at z
    rcases z with z | z <;> cases z <;> simp [LogicOp.apply,nul,Ref.val]
  by_cases small : i = 0 ∧ j = 0
  · obtain ⟨rfl,rfl⟩ := small
    exact ⟨.atom (op.apply a b) 0,s,by simp [StateT.run_bind,M.read own hx,M.read own hy],rfl,own⟩
  obtain ⟨r,t,run,v,post⟩ := M.finish own (op.apply a b)
  exact ⟨r,t,by simp [StateT.run_bind,M.read own hx,M.read own hy,small,bitSlab_ok,finalize,run],v,post⟩

end C
end Jets
