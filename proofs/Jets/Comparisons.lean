import Jets.Equivalence

namespace Jets

namespace Nock

def HasLte (ctx : Noun) := slot 148 ctx = some Battery.mkLte ∧ HasLth ctx
def HasGth (ctx : Noun) := slot 75 ctx = some Battery.mkGth ∧ HasLte ctx

variable {ctx : Noun}

theorem lte (m n : Nat) (h : HasLth ctx) :
    Eval (Battery.lte ◃ (.atom m ◃ .atom n) ◃ ctx) Battery.lte (loobean (m ≤ n)) := by
  by_cases e : m = n
  · subst n
    simp only [loobean, Nat.le_refl, ite_true]
    exact .yes (.same (.axis rfl) (.axis rfl)) .const
  · rw [show loobean (m ≤ n) = loobean (m < n) by unfold loobean; grind]
    exact .no (.diff (.axis rfl) (.axis rfl) (by simpa using e))
      (.bool (call_lth h m n 7 rfl rfl rfl))

theorem gte (m n : Nat) (h : HasLth ctx) :
    Eval (Battery.gte ◃ (.atom m ◃ .atom n) ◃ ctx) Battery.gte (loobean (m ≥ n)) := by
  have test := call_lth (s := Battery.gte ◃ (.atom m ◃ .atom n) ◃ ctx) h m n 7 rfl rfl rfl
  unfold loobean at *
  split at test
  · exact .yes test (by rw [ite_eq_right (by omega)]; exact .const)
  · exact .no test (by rw [ite_eq_left (by omega)]; exact .const)

theorem gth (m n : Nat) (h : HasLte ctx) :
    Eval (Battery.gth ◃ (.atom m ◃ .atom n) ◃ ctx) Battery.gth (loobean (m > n)) := by
  have test : Eval (Battery.gth ◃ (.atom m ◃ .atom n) ◃ ctx)
      (8 ◃ (9 ◃ 148 ◃ 0 ◃ 7) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ (0 ◃ 28) ◃ 0 ◃ 29) ◃ 0 ◃ 2)
      (loobean (m ≤ n)) :=
    .push (.call (.axis rfl) h.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (lte m n h.2))
  unfold loobean at *
  split at test
  · exact .yes test (by rw [ite_eq_right (by omega)]; exact .const)
  · exact .no test (by rw [ite_eq_left (by omega)]; exact .const)

theorem max (m n : Nat) (h : HasGth ctx) :
    Eval (Battery.max ◃ (.atom m ◃ .atom n) ◃ ctx) Battery.max (.atom (Max.max m n)) := by
  have test : Eval (Battery.max ◃ (.atom m ◃ .atom n) ◃ ctx)
      (8 ◃ (9 ◃ 75 ◃ 0 ◃ 7) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ (0 ◃ 28) ◃ 0 ◃ 29) ◃ 0 ◃ 2)
      (loobean (m > n)) :=
    .push (.call (.axis rfl) h.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (gth m n h.2))
  unfold loobean at test
  split at test
  · rw [Nat.max_eq_left (by omega)]
    exact .yes test (.axis rfl)
  · rw [Nat.max_eq_right (by omega)]
    exact .no test (.axis rfl)

end Nock

variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {i j m n : Nat} {ctx : Noun}
  (M : Laws R)
include M

theorem Equivalent.consumePair {a b : Ref} {op : Op H Ref} {subj f : Noun}
    (q : Equivalent R s op (a :: b :: rs) subj f) :
    Equivalent R s (do let r ← op; R.u3z a; R.u3z b; pure r) rs subj f := by
  obtain ⟨_, ⟨r, t, run, value, post⟩, eval, unique⟩ := q
  obtain ⟨u, loseA, first⟩ := M.lose post.swap
  obtain ⟨v, loseB, done⟩ := M.lose first.swap
  exact ⟨_, ⟨r, v, by simp [StateT.run_bind, run, loseA, loseB], value, done⟩, eval, unique⟩

open C
section
variable (own : Own R s rs) (ha : Live rs (.atom m i)) (hb : Live rs (.atom n j))
include own ha hb

theorem lte (h : Nock.HasLth ctx) :
    Equivalent R s (u3qa_lte R (.atom m i) (.atom n j)) rs
      (Battery.lte ◃ (.atom m ◃ .atom n) ◃ ctx) Battery.lte := by
  refine agree ?_ (Nock.lte m n h)
  refine ⟨_, s, ?_, ?_, own.flag (1 ≠ comp m n)⟩
  · simp [u3qa_lte, compare_atoms M own ha hb]
  · rw [flag_val]
    unfold comp loobean
    grind

theorem gte (h : Nock.HasLth ctx) :
    Equivalent R s (u3qa_gte R (.atom m i) (.atom n j)) rs
      (Battery.gte ◃ (.atom m ◃ .atom n) ◃ ctx) Battery.gte := by
  refine agree ?_ (Nock.gte m n h)
  refine ⟨_, s, ?_, ?_, own.flag (-1 ≠ comp m n)⟩
  · simp [u3qa_gte, compare_atoms M own ha hb]
  · rw [flag_val]
    unfold comp loobean
    grind

theorem gth (h : Nock.HasLte ctx) :
    Equivalent R s (u3qa_gth R (.atom m i) (.atom n j)) rs
      (Battery.gth ◃ (.atom m ◃ .atom n) ◃ ctx) Battery.gth := by
  refine agree ?_ (Nock.gth m n h)
  refine ⟨_, s, ?_, ?_, own.flag (1 = comp m n)⟩
  · simp [u3qa_gth, compare_atoms M own ha hb]
  · rw [flag_val]
    unfold comp loobean
    grind

theorem max (h : Nock.HasGth ctx) :
    Equivalent R s (u3qa_max R (.atom m i) (.atom n j)) rs
      (Battery.max ◃ (.atom m ◃ .atom n) ◃ ctx) Battery.max := by
  refine agree ?_ (Nock.max m n h)
  have gt : comp m n > 0 ↔ m > n := by unfold comp; grind
  unfold Returns
  simp only [u3qa_max, StateT.run_bind, compare_atoms M own ha hb]
  by_cases e : m > n
  · obtain ⟨t, gain, post⟩ := M.gain own ha
    exact ⟨_, t, by simp [gt, e, gain], by rw [Nat.max_eq_left (by omega)]; rfl, post⟩
  · obtain ⟨t, gain, post⟩ := M.gain own hb
    exact ⟨_, t, by simp [gt, e, gain], by rw [Nat.max_eq_right (by omega)]; rfl, post⟩
end

theorem lte_owned (own : Own R s (.atom m i :: .atom n j :: rs)) (h : Nock.HasLth ctx) :
    Equivalent R s (u3ka_lte R (.atom m i) (.atom n j)) rs
      (Battery.lte ◃ (.atom m ◃ .atom n) ◃ ctx) Battery.lte :=
  Equivalent.consumePair M (lte M own (.root (.head _)) (.root (.tail _ (.head _))) h)

theorem gth_owned (own : Own R s (.atom m i :: .atom n j :: rs)) (h : Nock.HasLte ctx) :
    Equivalent R s (u3ka_gth R (.atom m i) (.atom n j)) rs
      (Battery.gth ◃ (.atom m ◃ .atom n) ◃ ctx) Battery.gth :=
  Equivalent.consumePair M (gth M own (.root (.head _)) (.root (.tail _ (.head _))) h)

theorem max_owned (own : Own R s (.atom m i :: .atom n j :: rs)) (h : Nock.HasGth ctx) :
    Equivalent R s (u3ka_max R (.atom m i) (.atom n j)) rs
      (Battery.max ◃ (.atom m ◃ .atom n) ◃ ctx) Battery.max :=
  Equivalent.consumePair M (max M own (.root (.head _)) (.root (.tail _ (.head _))) h)

namespace Entry
variable {cor : Ref} (own : Own R s rs) (live : Live rs cor)
include own live

theorem lte (input : cor.val = Battery.lte ◃ (.atom m ◃ .atom n) ◃ ctx) (h : Nock.HasLth ctx) :
    Equivalent R s (u3wa_lte R cor) rs cor.val Battery.lte := by
  rw [input]
  obtain ⟨_, _, _, _, _, _, _, rfl, a, b⟩ := binary input
  obtain ⟨_, rfl⟩ := atom a
  obtain ⟨_, rfl⟩ := atom b
  refine replace (Jets.lte M own live.tail.head.head live.tail.head.tail h) ?_
  simp [u3wa_lte, u3h, u3t, isAtom, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

theorem gte (input : cor.val = Battery.gte ◃ (.atom m ◃ .atom n) ◃ ctx) (h : Nock.HasLth ctx) :
    Equivalent R s (u3wa_gte R cor) rs cor.val Battery.gte := by
  rw [input]
  obtain ⟨_, _, _, _, _, _, _, rfl, a, b⟩ := binary input
  obtain ⟨_, rfl⟩ := atom a
  obtain ⟨_, rfl⟩ := atom b
  refine replace (Jets.gte M own live.tail.head.head live.tail.head.tail h) ?_
  simp [u3wa_gte, u3h, u3t, isAtom, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

theorem gth (input : cor.val = Battery.gth ◃ (.atom m ◃ .atom n) ◃ ctx) (h : Nock.HasLte ctx) :
    Equivalent R s (u3wa_gth R cor) rs cor.val Battery.gth := by
  rw [input]
  obtain ⟨_, _, _, _, _, _, _, rfl, a, b⟩ := binary input
  obtain ⟨_, rfl⟩ := atom a
  obtain ⟨_, rfl⟩ := atom b
  refine replace (Jets.gth M own live.tail.head.head live.tail.head.tail h) ?_
  simp [u3wa_gth, u3h, u3t, isAtom, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

theorem max (input : cor.val = Battery.max ◃ (.atom m ◃ .atom n) ◃ ctx) (h : Nock.HasGth ctx) :
    Equivalent R s (u3wa_max R cor) rs cor.val Battery.max := by
  rw [input]
  obtain ⟨_, _, _, _, _, _, _, rfl, a, b⟩ := binary input
  obtain ⟨_, rfl⟩ := atom a
  obtain ⟨_, rfl⟩ := atom b
  refine replace (Jets.max M own live.tail.head.head live.tail.head.tail h) ?_
  simp [u3wa_max, u3h, u3t, isAtom, StateT.run_bind, read_cell M own live,
    read_cell M own live.tail, read_cell M own live.tail.head]

end Entry
end Jets
