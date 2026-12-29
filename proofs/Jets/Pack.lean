import Jets.Shifts
namespace Jets
abbrev Field := Nat × Nat

def pack (a : Nat) : List Field → Nat
  | [] => 0
  | (k,x) :: xs => x % scale a k + pack a xs * scale a k

def total : List Field → Nat
  | [] => 0
  | (k,_) :: xs => k + total xs

namespace C

/-- The second pass writes in ascending order. Each write checks its
    start against the initialized prefix and its end against capacity. -/
def fillSlab (a : Nat) : List Field → Slab → Option Nat
  | [], s => s.finish
  | (k,x) :: xs, s => do
    let t ← s.chop a 0 k s.used x
    fillSlab a xs t

theorem fill_ok (a : Nat) (xs : List Field) (s : Slab)
    (room : s.used + total xs = s.cap) :
    fillSlab a xs s = some (s.value + pack a xs * scale a s.used) := by
  induction xs generalizing s with
  | nil =>
    simp [total] at room
    simp [fillSlab, Slab.finish, room, pack]
  | cons item xs ih =>
    obtain ⟨k,x⟩ := item
    rw [total] at room
    let t : Slab := ⟨s.cap, s.used+k, s.value+x%scale a k*scale a s.used⟩
    have step : s.chop a 0 k s.used x = some t := by
      simp [Slab.chop, t, scale_zero, show s.used+k ≤ s.cap by omega]
    have sc : scale a (s.used+k) = scale a k * scale a s.used := by
      unfold scale
      rw [Nat.add_comm s.used, Nat.mul_add, Nat.pow_add]
    rw [fillSlab,step]
    change fillSlab a xs t = _
    rw [ih t (by simp [t];omega),pack]
    simp [t,sc,Nat.add_mul,Nat.mul_assoc,Nat.add_assoc]

def cutWidth (a b c n : Nat) := Min.min c (blocks a n - b)

theorem cut_ok (a b c n : Nat) (lt : b < blocks a n) :
    oneSlab a b (cutWidth a b c n) n = some (n / scale a b % scale a c) := by
  unfold cutWidth
  by_cases short : c ≤ blocks a n-b
  · rw [Nat.min_eq_left short, one_ok]
  rw [Nat.min_eq_right (by omega), right_ok a b n lt, Nat.mod_eq_of_lt]
  rw [Nat.div_lt_iff_lt_mul (by unfold scale; exact Nat.two_pow_pos _)]
  unfold scale
  rw [← Nat.pow_add, ← Nat.mul_add]
  exact (blocks_le a n (c+b)).mp (by omega)

end C
end Jets
