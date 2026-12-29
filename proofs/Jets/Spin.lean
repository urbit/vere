import Jets.GateSpec
import Jets.Lists

namespace Jets
open C

abbrev Step := Noun → Noun → Noun × Noun

def outputs (f : Step) : List Noun → Noun → List Noun
  | [], _ => []
  | x :: xs, b => (f x b).1 :: outputs f xs (f x b).2

def finalAcc (f : Step) : List Noun → Noun → Noun
  | [], b => b
  | x :: xs, b => finalAcc f xs (f x b).2

variable {H : Type} {R : Runtime H} {slam : Slam H} {a b c : Ref} {s : H}
  {rs : List Ref} {xs : List Noun} {ctx : Noun} {f : Step}

def SpinSteps (R : Runtime H) (slam : Slam H) (c : Ref) (xs : List Noun) (f : Step) :=
  ∀ x ∈ xs, ∀ y, Call R slam c (x ◃ y) ((f x y).1 ◃ (f x y).2)

namespace Nock

def HasFlop (ctx : Noun) :=
  slot 3128703 ctx = some Battery.mkFlop ∧ slot 1564411 ctx = some Battery.mkHomo

private def loop := body (match Battery.spin with
  | .cell _ (.cell _ (.cell _ (.cell _ k))) => k
  | _ => 0)

private theorem step {x y out : Noun} (h : Applies c.val (x ◃ y) out) (acc t ctx : Noun) :
    Eval (loop ◃ acc ◃ Battery.spin ◃ ((x ◃ t) ◃ y ◃ c.val) ◃ ctx)
      (7 ◃ (0 ◃ 1) ◃ 8 ◃ (0 ◃ 123) ◃ 9 ◃ 2 ◃ 10 ◃ (6 ◃ (0 ◃ 248) ◃ 0 ◃ 250) ◃ 0 ◃ 2) out := by
  obtain ⟨_, _, _, eq, run⟩ := h
  rw [eq]
  exact .seq (.axis rfl) (.push (.axis rfl)
    (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl run))

private theorem spin_iter (spec : SpinSteps R slam c xs f) (h : HasFlop ctx)
    (acc : List Noun) (y : Noun) :
    Eval (loop ◃ list acc ◃ Battery.spin ◃ (list xs ◃ y ◃ c.val) ◃ ctx)
      loop (list (acc.reverse ++ outputs f xs y) ◃ finalAcc f xs y) := by
  induction xs generalizing acc y with
  | nil =>
    rw [outputs, List.append_nil]
    exact .yes (.same .const (.axis rfl))
      (.pair (.push (.call (.axis rfl) h.1
        (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
        (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (flop acc ctx h.2))) (.axis rfl))
  | cons x xs ih =>
    have next := ih (fun z hz => spec z (.tail _ hz)) ((f x y).1 :: acc) (f x y).2
    rw [List.reverse_cons, List.append_assoc, List.singleton_append] at next
    exact .no (.diff .const (.axis rfl) (by intro e; cases e))
      (.seq (.axis rfl) (.push (step (spec x (.head _) y).nock _ _ _)
        (.seq (.set (.axis rfl) (.axis rfl) rfl)
          (.seq (.pair (.axis rfl) (.axis rfl))
            (.call (.set (.axis rfl) (.set (.pair (.axis rfl) (.axis rfl))
              (.axis rfl) rfl) rfl) rfl next)))))

theorem spin (spec : SpinSteps R slam c xs f) (h : HasFlop ctx) (y : Noun) :
    Eval (Battery.spin ◃ (list xs ◃ y ◃ c.val) ◃ ctx) Battery.spin
      (list (outputs f xs y) ◃ finalAcc f xs y) :=
  .seq (.set (.axis rfl) (.axis rfl) rfl)
    (.push .const (.push .const (.call (.axis rfl) rfl (spin_iter spec h [] y))))

end Nock

private theorem perm {ss : List Ref} (own : Own R s rs) (p : rs.Perm ss) : Own R s ss :=
  ⟨own.1, own.2.trans (p.filter _)⟩

private theorem third (h : Own R s (a :: b :: c :: rs)) : Own R s (c :: a :: b :: rs) :=
  perm h (List.perm_middle (l₁ := [a,b]))

private theorem rotate (h : Own R s (a :: b :: c :: rs)) : Own R s (b :: c :: a :: rs) :=
  perm h (List.perm_middle (l₁ := [b,c])).symm

namespace C
variable (D : SpinLaws R) {fs : Frames} {base : List Nat}
include D

private theorem spin_iter (own : Own R s (a :: b :: c :: (fs.map Prod.snd ++ rs)))
    (pending : R.pending s = fs.map Prod.fst ++ base)
    (input : Spine a xs) (spec : SpinSteps R slam c xs f) :
    Finished R s (spinLoop R slam (xs.length+1) a b c (.gap fs) (cursor fs))
      (fill fs (list (outputs f xs b.val)) ◃ finalAcc f xs b.val) rs base := by
  induction input generalizing b s fs with
  | nil =>
    have held : Own R s (b :: c :: (fs.map Prod.snd ++ rs)) := own
    obtain ⟨u, lose, post⟩ := D.lose held.swap
    have ready := perm post (List.perm_middle (l₁ := fs.map Prod.snd)).symm
    obtain ⟨v, close, done, rest⟩ := seal_all D.toDeferredLaws ready.nul
      ((D.lose_pending lose).trans pending)
    obtain ⟨j, w, alloc, result⟩ := D.cons done
    refine ⟨_, w, ?_, ?_, result, (D.stable alloc).trans rest⟩
    · simp [spinLoop, show nul.val = 0 from rfl, store, publish, StateT.run_bind,
        lose, close, alloc]
    · rw [Ref.val, plug_val]; rfl
  | @cons t xs i x input ih =>
    have live := Live.root (List.mem_cons_self (a := Ref.cell i x t)
      (l := b :: c :: (fs.map Prod.snd ++ rs)))
    obtain ⟨s₁, head, o₁⟩ := D.gain own live.head
    obtain ⟨s₂, tail, o₂⟩ := D.gain o₁ (live.tail.weaken x)
    obtain ⟨s₃, release, o₃⟩ := D.lose (third o₂)
    obtain ⟨j, s₄, alloc, o₄⟩ := D.cons (rotate o₃)
    obtain ⟨res, s₅, run, shape, _, _, o₅, same⟩ :=
      (spec x.val (.head _) b.val).run (arg := .cell j x b) rfl (.root (.tail _ (.head _))) o₄
    obtain ⟨k, y, z, rfl, hy, hz⟩ := Entry.asCell shape
    have root := Live.root (List.mem_cons_self (a := Ref.cell k y z)
      (l := t :: c :: (fs.map Prod.snd ++ rs)))
    obtain ⟨s₆, carry, o₆⟩ := D.gain o₅ root.tail
    obtain ⟨id, s₇, reserve, o₇, pushed, _, _⟩ := D.reserve o₆
    obtain ⟨s₈, emit, o₈⟩ := D.gain o₇ (root.head.weaken z)
    obtain ⟨s₉, drop, o₉⟩ := D.lose (third o₈)
    have next : Own R s₉ (t :: z :: c :: y :: (fs.map Prod.snd ++ rs)) :=
      (perm o₉ (List.perm_middle (l₁ := [z,t,c])).symm).swap
    have more : R.pending s₉ = id :: (fs.map Prod.fst ++ base) := by
      rw [D.lose_pending drop, D.gain_pending emit, pushed, D.gain_pending carry, same,
        D.stable alloc, D.lose_pending release, D.gain_pending tail, D.gain_pending head, pending]
    obtain ⟨r, v, loop, value, done⟩ := ih (fs := (id,y) :: fs) next more
      (fun q h => spec q (.tail _ h))
    refine ⟨r, v, ?_, ?_, done⟩
    · have nz : (0 : Noun) ≠ (Ref.cell i x t).val := by intro e; cases e
      rw [List.length_cons, spinLoop, ite_eq_right nz]
      simpa [StateT.run_bind, u3h, u3t, read_cell D.toLaws own live, head, tail, release,
        alloc, run, read_cell D.toLaws o₅ root, carry, defcons, reserve,
        read_cell D.toLaws o₇ (root.weaken z), emit, store, drop, cursor] using loop
    · rw [value, fill, outputs, list, finalAcc, hy, hz]

theorem spin_run (own : Own R s (a :: b :: c :: rs)) (input : Spine a xs)
    (spec : SpinSteps R slam c xs f) :
    Finished R s (u3kb_spin R slam (xs.length+1) a b c)
      (list (outputs f xs b.val) ◃ finalAcc f xs b.val) rs (R.pending s) := by
  cases input with
  | nil =>
    obtain ⟨t, lose, held⟩ := D.lose (third own)
    obtain ⟨i, u, alloc, post⟩ := D.cons held
    exact ⟨_, u, by simp [u3kb_spin, show nul.val = 0 from rfl, lose, alloc],
      rfl, post, (D.stable alloc).trans (D.lose_pending lose)⟩
  | @cons t xs i x input =>
    have nz : (0 : Noun) ≠ (Ref.cell i x t).val := by intro e; cases e
    rw [u3kb_spin, ite_eq_right nz]
    exact spin_iter D (fs := []) own rfl (.cons input) spec

end C

theorem spin_owned (D : SpinLaws R) (own : Own R s (a :: b :: c :: rs))
    (input : Spine a xs) (spec : SpinSteps R slam c xs f) (h : Nock.HasFlop ctx) :
    Equivalent R s (u3kb_spin R slam (xs.length+1) a b c) rs
      (Battery.spin ◃ (list xs ◃ b.val ◃ c.val) ◃ ctx) Battery.spin :=
  agree (spin_run D own input spec).returns (Nock.spin spec h b.val)

private theorem retain (D : Laws R) (own : Own R s rs) (args : List Ref)
    (live : ∀ x ∈ args, Live rs x) :
    ∃ t, (retainArgs R args).run s = some ((),t) ∧ Own R t (args ++ rs) := by
  induction args generalizing s rs with
  | nil => exact ⟨_, rfl, own⟩
  | cons x args ih =>
    obtain ⟨u, gain, held⟩ := D.gain own (live x (.head _))
    obtain ⟨t, run, post⟩ := ih held (fun y m => (live y (.tail _ m)).weaken x)
    exact ⟨t, by simp [retainArgs, StateT.run_bind, gain, run], perm post List.perm_middle⟩

/-- All six argument evaluation orders, including aliases. -/
theorem Entry.spin (D : SpinLaws R) (own : Own R s rs) {cor : Ref} (live : Live rs cor)
    (args : ∃ i j k l bat env, cor = .cell i bat (.cell j (.cell k a (.cell l b c)) env))
    (core : cor.val = Battery.spin ◃ (list xs ◃ b.val ◃ c.val) ◃ ctx)
    (input : Spine a xs) (spec : SpinSteps R slam c xs f) (h : Nock.HasFlop ctx)
    (order : Ref → Ref → Ref → List Ref) (valid : (order a b c).Perm [a,b,c]) :
    Equivalent R s (u3wb_spin R slam (xs.length+1) order cor) rs cor.val Battery.spin := by
  obtain ⟨_, _, _, _, _, _, rfl⟩ := args
  have paths : ∀ x ∈ order a b c, Live rs x := by
    intro x hx
    have mem := valid.mem_iff.mp hx
    simp only [List.mem_cons, List.not_mem_nil, or_false] at mem
    rcases mem with rfl | rfl | rfl
    · exact live.tail.head.head
    · exact live.tail.head.tail.head
    · exact live.tail.head.tail.tail
  obtain ⟨t, gains, post⟩ := retain D.toLaws own _ paths
  have held : Own R t (a :: b :: c :: rs) := perm post (valid.append_right rs)
  obtain ⟨r, u, run, value, done, _⟩ := spin_run D held input spec
  rw [core]
  refine agree ⟨r, u, ?_, value, done⟩ (Nock.spin spec h b.val)
  simp [u3wb_spin, u3h, u3t, StateT.run_bind, read_cell D.toLaws own live,
    read_cell D.toLaws own live.tail, read_cell D.toLaws own live.tail.head,
    read_cell D.toLaws own live.tail.head.tail, gains, run]

end Jets
