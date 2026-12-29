import Jets.Measure

namespace Jets.Nock

def HasMul (ctx : Noun) := slot 8 ctx = some Battery.mkMul ∧ HasAdd ctx

private def mulLoop := body (match Battery.mul with
  | .cell _ (.cell _ f) => f
  | _ => 0)

private theorem mul_iter {ctx : Noun} (h : HasAdd ctx) (a b c : Nat) :
    Eval (mulLoop ◃ .atom c ◃ Battery.mul ◃ (.atom a ◃ .atom b) ◃ ctx)
      mulLoop (.atom (a*b+c)) := by
  induction a generalizing c with
  | zero =>
    rw [Nat.zero_mul, Nat.zero_add]
    exact .yes (.same .const (.axis rfl)) (.axis rfl)
  | succ a ih =>
    rw [Nat.succ_mul, Nat.add_assoc]
    exact .no (.diff .const (.axis rfl) (by intro e; cases e))
      (.call (.set (call_dec h.2 a 124 rfl rfl)
        (.set (.push (.call (.axis rfl) h.1
          (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
          (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl)
            rfl (add h.2 b c))) (.axis rfl) rfl) rfl) rfl (ih (b+c)))

theorem mul {ctx : Noun} (h : HasAdd ctx) (a b : Nat) :
    Eval (Battery.mul ◃ (.atom a ◃ .atom b) ◃ ctx) Battery.mul (.atom (a*b)) :=
  .push .const (.push .const (.call (.axis rfl) rfl (mul_iter h a b 0)))

theorem bex {ctx : Noun} (h : HasMul ctx) (extra : Noun) (n : Nat) :
    Eval (Battery.bex ◃ .atom n ◃ extra ◃ ctx) Battery.bex (.atom (2^n)) := by
  induction n with
  | zero => exact .yes (.same .const (.axis rfl)) .const
  | succ n ih =>
    rw [Nat.pow_succ, Nat.mul_comm]
    exact .no (.diff .const (.axis rfl) (by intro e; cases e))
      (.push (.call (.axis rfl) h.1
        (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
        (.call (.set (.pair (.seq (.axis rfl) .const)
          (.seq (.axis rfl) (.call (.set (call_dec h.2.2 n 14 rfl rfl)
            (.axis rfl) rfl) rfl ih))) (.axis rfl) rfl) rfl (mul h.2 2 (2^n))))

theorem sub {ctx : Noun} (h : HasDec ctx) (a b : Nat) (le : b ≤ a) :
    Eval (Battery.sub ◃ (.atom a ◃ .atom b) ◃ ctx) Battery.sub (.atom (a-b)) := by
  induction b generalizing a with
  | zero => exact .hint (.pair .const (.axis rfl)) (.yes (.same .const (.axis rfl)) (.axis rfl))
  | succ b ih =>
    cases a with
    | zero => omega
    | succ a =>
      rw [Nat.succ_sub_succ]
      exact .hint (.pair .const (.axis rfl)) (.no (.diff .const (.axis rfl) (by intro e; cases e))
        (.call (.set (.pair (call_dec h a 28 rfl rfl) (call_dec h b 29 rfl rfl))
          (.axis rfl) rfl) rfl (ih a (by omega))))

def HasSub (ctx : Noun) := slot 79 ctx = some Battery.mkSub ∧ HasLth ctx
def HasDvr (ctx : Noun) := slot 298 ctx = some Battery.mkDvr ∧ HasSub ctx

private def dvrLoop := body (match Battery.dvr with
  | .cell _ (.cell _ (.cell _ (.cell _ (.cell _ (.cell _ (.cell _ f)))))) => f
  | _ => 0)

private theorem dvr_iter {ctx : Noun} (h : HasSub ctx) (a b c : Nat) (pos : 0 < b) :
    Eval (dvrLoop ◃ .atom c ◃ Battery.dvr ◃ (.atom a ◃ .atom b) ◃ ctx)
      dvrLoop (.atom (c+a/b) ◃ .atom (a%b)) := by
  have cmp : Eval (dvrLoop ◃ .atom c ◃ Battery.dvr ◃ (.atom a ◃ .atom b) ◃ ctx)
      (8 ◃ (9 ◃ 2399 ◃ 0 ◃ 31) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ (0 ◃ 124) ◃ 0 ◃ 125) ◃ 0 ◃ 2)
      (loobean (a < b)) :=
    .push (.call (.axis rfl) h.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (lth a b h.2.2))
  by_cases lt : a < b
  · rw [Nat.div_eq_of_lt lt, Nat.mod_eq_of_lt lt]
    simp only [loobean, lt, ite_true] at cmp
    exact .yes cmp (.pair (.axis rfl) (.axis rfl))
  · have le := Nat.le_of_not_lt lt
    simp only [loobean, lt, ite_false] at cmp
    rw [Nat.div_eq_sub_div pos le, Nat.mod_eq_sub_mod le,
      show c + ((a-b)/b+1) = c+1+(a-b)/b by omega]
    exact .no cmp (.call (.set
      (.push (.call (.axis rfl) h.1
        (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
        (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (sub h.2.2 a b le)))
      (.set (.inc (.axis rfl)) (.axis rfl) rfl) rfl) rfl (dvr_iter h (a-b) b (c+1) pos))
termination_by a

theorem dvr {ctx : Noun} (h : HasSub ctx) (a b : Nat) (pos : 0 < b) :
    Eval (Battery.dvr ◃ (.atom a ◃ .atom b) ◃ ctx) Battery.dvr (.atom (a/b) ◃ .atom (a%b)) := by
  have loop := dvr_iter h a b 0 pos
  rw [Nat.zero_add] at loop
  exact .hint (.pair .const (.axis rfl)) (.no (.diff .const (.axis rfl) (by change Noun.atom 0 ≠ .atom b; simp; omega))
    (.push .const (.push .const (.call (.axis rfl) rfl loop))))

private theorem call_dvr {ctx : Noun} (h : HasDvr ctx) (f : Noun) (a b : Nat) (pos : 0 < b) :
    Eval (f ◃ (.atom a ◃ .atom b) ◃ ctx)
      (8 ◃ (9 ◃ 298 ◃ 0 ◃ 7) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ (0 ◃ 28) ◃ 0 ◃ 29) ◃ 0 ◃ 2)
      (.atom (a/b) ◃ .atom (a%b)) :=
  .push (.call (.axis rfl) h.1
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (dvr h.2 a b pos))

theorem div {ctx : Noun} (h : HasDvr ctx) (a b : Nat) (pos : 0 < b) :
    Eval (Battery.div ◃ (.atom a ◃ .atom b) ◃ ctx) Battery.div (.atom (a/b)) :=
  .seq (call_dvr h _ a b pos) (.axis rfl)

theorem mod {ctx : Noun} (h : HasDvr ctx) (a b : Nat) (pos : 0 < b) :
    Eval (Battery.mod ◃ (.atom a ◃ .atom b) ◃ ctx) Battery.mod (.atom (a%b)) :=
  .seq (call_dvr h _ a b pos) (.axis rfl)

end Jets.Nock
