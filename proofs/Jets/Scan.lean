import Jets.GateSpec

namespace Jets
open C

variable {H : Type} {R : Runtime H} {slam : Slam H} {b a : Ref} {s : H} {rs : List Ref}
  {xs : List Noun} {p : Noun → Bool} {ctx : Noun}

namespace Nock

private theorem scan_iter (bat : Noun) (stop : Bool)
    (eq : bat = if stop then Battery.lien else Battery.levy)
    (spec : OnList R slam b xs (truth ∘ p)) (ctx : Noun) :
    Eval (body bat ◃ bat ◃ (list xs ◃ b.val) ◃ ctx) (body bat)
      (truth (scanResult stop p xs)) := by
  induction xs with
  | nil =>
    subst bat
    cases stop <;> exact .yes (.same .const (.axis rfl)) .const
  | cons x xs ih =>
    have test := invoke spec.head.nock (body bat) bat (list xs) ctx
    have next := ih spec.tail
    subst bat
    rw [scanResult]
    simp only [Function.comp_apply] at test
    cases stop <;> cases value : p x <;> rw [value] at test
    · exact .no (.diff .const (.axis rfl) (by intro e; cases e)) (.no test .const)
    · exact .no (.diff .const (.axis rfl) (by intro e; cases e))
        (.yes test (.call (.set (.axis rfl) (.axis rfl) rfl) rfl next))
    · exact .no (.diff .const (.axis rfl) (by intro e; cases e))
        (.no test (.call (.set (.axis rfl) (.axis rfl) rfl) rfl next))
    · exact .no (.diff .const (.axis rfl) (by intro e; cases e)) (.yes test .const)

theorem levy (spec : OnList R slam b xs (truth ∘ p)) (ctx : Noun) :
    Eval (Battery.levy ◃ (list xs ◃ b.val) ◃ ctx) Battery.levy (truth (scanResult false p xs)) :=
  .push .const (.call (.axis rfl) rfl (scan_iter _ false rfl spec ctx))

theorem lien (spec : OnList R slam b xs (truth ∘ p)) (ctx : Noun) :
    Eval (Battery.lien ◃ (list xs ◃ b.val) ◃ ctx) Battery.lien (truth (scanResult true p xs)) :=
  .push .const (.call (.axis rfl) rfl (scan_iter _ true rfl spec ctx))

end Nock

variable (D : DeferredLaws R)
include D

private theorem stop_run (own : Own R s (a :: b :: rs)) (v : Bool) :
    Finished R s (stopScan R a b v) (truth v) rs (R.pending s) := by
  obtain ⟨t, first, one⟩ := D.lose own
  obtain ⟨u, second, done⟩ := D.lose one
  exact ⟨_, u, by simp [stopScan, StateT.run_bind, first, second], flag_val _, done.flag _,
    (D.lose_pending second).trans (D.lose_pending first)⟩

private theorem scan_iter (stop : Bool) (own : Own R s (a :: b :: rs)) (input : Spine a xs)
    (spec : OnList R slam b xs (truth ∘ p)) :
    Finished R s (scanLoop R slam stop (xs.length+1) a b)
      (truth (scanResult stop p xs)) rs (R.pending s) := by
  induction input generalizing s with
  | nil => exact stop_run D own (!stop)
  | @cons t xs i x input ih =>
    have live : Live (.cell i x t :: b :: rs) (.cell i x t) := .root (.head _)
    obtain ⟨u, gain, held⟩ := D.gain own live.head
    obtain ⟨r, v, run, value, post, pend⟩ :=
      predicate_run (p := p x.val) spec.head (.root (.tail _ (.head _))) held
    have nz : (0 : Noun) ≠ (Ref.cell i x t).val := by intro e; cases e
    rw [List.length_cons, scanLoop, ite_eq_right nz, scanResult]
    have same := pend.trans (D.gain_pending gain)
    by_cases e : stop = p x.val
    · rw [ite_eq_left e]
      obtain ⟨o, w, done, result, roots, pending⟩ := stop_run D post stop
      refine ⟨o, w, ?_, result, roots, pending.trans same⟩
      simp [u3h, StateT.run_bind, read_cell D.toLaws own live, gain, run, value, ← e, done]
    · rw [ite_eq_right e]
      obtain ⟨w, step, next, pending⟩ := advance_run D post
      obtain ⟨o, z, done, result, roots, rest⟩ := ih next spec.tail
      refine ⟨o, z, ?_, result, roots, rest.trans (pending.trans same)⟩
      simp [u3h, StateT.run_bind, read_cell D.toLaws own live, gain, run, value, e, step, done]

variable (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
  (input : Spine a xs) (spec : OnList R slam b xs (truth ∘ p))
include own ha hb input spec

theorem C.scan_run (stop : Bool) :
    Finished R s (scan R slam stop (xs.length+1) a b)
      (truth (scanResult stop p xs)) rs (R.pending s) := by
  cases input with
  | nil => exact ⟨_, s, rfl, flag_val _, own.flag _, rfl⟩
  | @cons t xs i x input =>
    obtain ⟨u, site, held⟩ := D.gain own hb
    obtain ⟨v, gain, both⟩ := D.gain held (ha.weaken b)
    obtain ⟨r, w, run, value, post, done⟩ := scan_iter D stop both (.cons input) spec
    refine ⟨r, w, ?_, value, post, done.trans ((D.gain_pending gain).trans (D.gain_pending site))⟩
    have nz : (0 : Noun) ≠ (Ref.cell i x t).val := by intro e; cases e
    simp only [scan, ite_eq_right nz, StateT.run_bind, site, gain, Option.bind_eq_bind,
      Option.bind_some, run]

theorem levy (ctx : Noun) :
    Equivalent R s (u3qb_levy R slam (xs.length+1) a b) rs
      (Battery.levy ◃ (list xs ◃ b.val) ◃ ctx) Battery.levy :=
  agree (C.scan_run D own ha hb input spec false).returns (Nock.levy spec ctx)

theorem lien (ctx : Noun) :
    Equivalent R s (u3qb_lien R slam (xs.length+1) a b) rs
      (Battery.lien ◃ (list xs ◃ b.val) ◃ ctx) Battery.lien :=
  agree (C.scan_run D own ha hb input spec true).returns (Nock.lien spec ctx)

end Jets

namespace Jets.Entry
open C

variable {H : Type} {R : Runtime H} {slam : Slam H} {cor a b : Ref} {s : H} {rs : List Ref}
  {xs : List Noun} {p : Noun → Bool} {ctx : Noun} (D : DeferredLaws R)
  (own : Own R s rs) (live : Live rs cor) (args : Arguments cor a b) (input : Spine a xs)
include D own live args input

theorem levy (core : cor.val = Battery.levy ◃ (list xs ◃ b.val) ◃ ctx)
    (spec : OnList R slam b xs (truth ∘ p)) :
    Equivalent R s (u3wb_levy R slam (xs.length+1) cor) rs cor.val Battery.levy := by
  rw [core]
  obtain ⟨_, _, _, _, _, rfl⟩ := args
  refine replace (Jets.levy D own live.tail.head.head live.tail.head.tail input spec ctx) ?_
  simp [u3wb_levy, u3h, u3t, StateT.run_bind, read_cell D.toLaws own live,
    read_cell D.toLaws own live.tail, read_cell D.toLaws own live.tail.head]

theorem lien (core : cor.val = Battery.lien ◃ (list xs ◃ b.val) ◃ ctx)
    (spec : OnList R slam b xs (truth ∘ p)) :
    Equivalent R s (u3wb_lien R slam (xs.length+1) cor) rs cor.val Battery.lien := by
  rw [core]
  obtain ⟨_, _, _, _, _, rfl⟩ := args
  refine replace (Jets.lien D own live.tail.head.head live.tail.head.tail input spec ctx) ?_
  simp [u3wb_lien, u3h, u3t, StateT.run_bind, read_cell D.toLaws own live,
    read_cell D.toLaws own live.tail, read_cell D.toLaws own live.tail.head]

end Jets.Entry
