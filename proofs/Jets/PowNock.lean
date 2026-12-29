import Jets.Logic

namespace Jets.Nock

private def powLoop := body (match Battery.pow with
  | .cell _ (.cell _ (.cell _ f)) => f
  | _ => 0)

variable {e ctx : Noun} (h : PackCtx e ctx) (dis : slot 1518 (e ◃ ctx) = some Battery.mkDis)
include h dis

set_option maxHeartbeats 1000000 in
private theorem pow_iter (a b : Nat) (pos : 0 < b) :
    Eval (powLoop ◃ Battery.pow ◃ (.atom a ◃ .atom b) ◃ e ◃ ctx) powLoop (.atom (a^b)) := by
  by_cases one : b = 1
  · subst b
    rw [Nat.pow_one]
    exact .yes (.same (.axis rfl) .const) (.axis rfl)
  have recStep := pow_iter a (b/2) (by omega)
  let c := a^(b/2)
  have parity := logic h .both b 1
  change Eval _ _ (.atom (b &&& 1)) at parity
  rw [show b &&& 1 = b%2 from Nat.and_two_pow_sub_one_eq_mod b 1] at parity
  refine .no (.diff (.axis rfl) .const (by intro eq; cases eq; contradiction))
    (.push (.call (.set (.push (.call (.axis rfl) h.div
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) .const)) (.axis rfl) rfl)
        rfl (div h.dvr b 2 (by decide)))) (.axis rfl) rfl) rfl recStep)
    (.push (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (mul h.mul.2 c c)))
    (.push (.push (.call (.axis rfl) dis
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) .const)) (.axis rfl) rfl) rfl parity)) ?_)))
  by_cases even : b%2 = 0
  · have eq : a^b = c*c := by
      unfold c
      rw [← Nat.pow_add,show b/2+b/2=b by omega]
    rw [even,eq]
    exact .yes (.same .const (.axis rfl)) (.axis rfl)
  · have eq : a^b = c*c*a := by
      unfold c
      rw [← Nat.pow_add,← Nat.pow_succ,show (b/2+b/2).succ=b by omega]
    rw [eq,show b%2 = 1 by omega]
    exact .no (.diff .const (.axis rfl) (by decide))
      (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.1
        (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
        (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (mul h.mul.2 (c*c) a))))
termination_by b
decreasing_by omega

theorem pow (a b : Nat) :
    Eval (Battery.pow ◃ (.atom a ◃ .atom b) ◃ e ◃ ctx) Battery.pow (.atom (a^b)) := by
  cases b with
  | zero => exact .yes (.same (.axis rfl) .const) .const
  | succ b =>
    exact .no (.diff (.axis rfl) .const (by intro eq; cases eq))
      (.push .const (.call (.axis rfl) rfl (pow_iter h dis a _ (by omega))))

end Jets.Nock
