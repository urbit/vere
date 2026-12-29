import Jets.Pack

namespace Jets

def fields (xs : List Field) := list (xs.map fun (k,x) => Noun.atom k ◃ .atom x)
def sized (a : Nat) (xs : List Nat) := xs.map fun x => (blocks a x,x)

namespace Nock

structure PackCtx (e ctx : Noun) : Prop extends ShiftCtx e ctx where
  right : slot 21438 (e ◃ ctx) = some Battery.mkRsh
  left : slot 663 (e ◃ ctx) = some Battery.mkLsh
  low : slot 10711 (e ◃ ctx) = some Battery.mkLow
  met : slot 10710 (e ◃ ctx) = some Battery.mkMet
  cat : slot 166 (e ◃ ctx) = some Battery.mkCat

variable {e ctx : Noun} (h : PackCtx e ctx)
include h

theorem cut (a b c n : Nat) :
    Eval (Battery.cut ◃ (.atom a ◃ (.atom b ◃ .atom c) ◃ .atom n) ◃ e ◃ ctx)
      Battery.cut (.atom (n / scale a b % scale a c)) :=
  .push (.call (.axis rfl) h.low
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair (.seq (.axis rfl) (.pair (.axis rfl) (.axis rfl)))
      (.seq (.axis rfl) (.push (.call (.axis rfl) h.right
        (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
        (.call (.set (.pair (.seq (.axis rfl) (.pair (.axis rfl) (.axis rfl))) (.axis rfl))
          (.axis rfl) rfl) rfl (rsh h.toShiftCtx (a := a) (b := b) (.inl rfl) n)))))
      (.axis rfl) rfl) rfl (low h.toShiftCtx (a := a) (b := c) (.inl rfl) _))

theorem cat (a b c : Nat) :
    Eval (Battery.cat ◃ (.atom a ◃ .atom b ◃ .atom c) ◃ e ◃ ctx)
      Battery.cat (.atom (c * scale a (blocks a b) + b)) :=
  .push (.call (.axis rfl) h.mul.2.1
    (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
    (.call (.set (.pair (.seq (.axis rfl) (.push (.call (.axis rfl) h.left
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.pair (.axis rfl)
        (.push (.call (.axis rfl) h.met
          (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
          (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl
            (met h.toShiftCtx h.right a b))))) (.axis rfl)) (.axis rfl) rfl)
        rfl (lsh h.toShiftCtx (a := a) (b := blocks a b) (.inl rfl) c)))) (.axis rfl))
      (.axis rfl) rfl) rfl (add h.mul.2.2 _ _))

theorem rap (a : Nat) (xs : List Nat) :
    Eval (Battery.rap ◃ (.atom a ◃ list (xs.map Noun.atom)) ◃ e ◃ ctx)
      Battery.rap (.atom (pack a (sized a xs))) := by
  induction xs with
  | nil => exact .yes (.same .const (.axis rfl)) .const
  | cons x xs ih =>
    change Eval _ _ (.atom (pack a ((blocks a x,x) :: sized a xs)))
    rw [pack, Nat.mod_eq_of_lt ((blocks_le a x _).mp (Nat.le_refl _)), Nat.add_comm]
    exact .no (.diff .const (.axis rfl) (by intro eq; cases eq))
      (.push (.call (.axis rfl) h.cat
        (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
        (.call (.set (.pair (.axis rfl) (.pair (.axis rfl) (.seq (.axis rfl)
          (.call (.set (.axis rfl) (.axis rfl) rfl) rfl ih)))) (.axis rfl) rfl)
          rfl (cat h a x _)))

theorem can (a : Nat) (xs : List Field) :
    Eval (Battery.can ◃ (.atom a ◃ fields xs) ◃ e ◃ ctx)
      Battery.can (.atom (pack a xs)) := by
  induction xs with
  | nil => exact .yes (.same .const (.axis rfl)) .const
  | cons item xs ih =>
    obtain ⟨k,x⟩ := item
    rw [pack]
    exact .no (.diff .const (.axis rfl) (by intro eq; cases eq))
      (.push (.call (.axis rfl) h.mul.2.1
        (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
        (.call (.set (.pair
          (.seq (.axis rfl) (.push (.call (.axis rfl) h.low
            (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
            (.call (.set (.pair (.seq (.axis rfl) (.pair (.axis rfl) (.axis rfl)))
              (.axis rfl)) (.axis rfl) rfl) rfl (low h.toShiftCtx (a := a) (b := k) (.inl rfl) x))))
          (.seq (.axis rfl) (.push (.call (.axis rfl) h.left
            (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
            (.call (.set (.pair (.seq (.axis rfl) (.pair (.axis rfl) (.axis rfl)))
              (.seq (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl ih)))
              (.axis rfl) rfl) rfl (lsh h.toShiftCtx (a := a) (b := k) (.inl rfl) _)))))
          (.axis rfl) rfl) rfl (add h.mul.2.2 _ _)))

end Jets.Nock
