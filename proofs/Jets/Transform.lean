import Jets.Map

namespace Jets
open C

variable {H : Type} {R : Runtime H} {slam : Slam H} {s : H} {a b : Ref} {rs : List Ref}
  {xs : List Noun} {p : Noun → Bool} {f : Noun → Option Noun} {g : Noun → Noun} {ctx : Noun}

namespace Nock

private def inner (bat : Noun) := body (match bat with
  | .cell _ (.cell _ next) => next
  | _ => 0)

private theorem turn_iter (spec : OnList R slam b xs g) (ctx : Noun) :
    Eval (inner Battery.turn ◃ Battery.turn ◃ (list xs ◃ b.val) ◃ ctx)
      (inner Battery.turn) (list (xs.map g)) := by
  induction xs with
  | nil => exact .yes (.same .const (.axis rfl)) .const
  | cons x xs ih =>
    exact .no (.diff .const (.axis rfl) (by intro e; cases e))
      (.pair (invoke spec.head.nock _ _ _ _)
        (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (ih spec.tail)))

theorem turn (spec : OnList R slam b xs g) (h : slot 1564411 ctx = some Battery.mkHomo) :
    Eval (Battery.turn ◃ (list xs ◃ b.val) ◃ ctx) Battery.turn (list (xs.map g)) :=
  .seq (.set (.push (.call (.axis rfl) h (.push .const (.pair .const (.axis rfl))))
    (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (.axis rfl))) (.axis rfl) rfl)
    (.push .const (.call (.axis rfl) rfl (turn_iter spec ctx)))

private theorem murn_iter (spec : OnList R slam b xs (unitNoun ∘ f)) (ctx : Noun) :
    Eval (inner Battery.murn ◃ Battery.murn ◃ (list xs ◃ b.val) ◃ ctx)
      (inner Battery.murn) (list (xs.filterMap f)) := by
  induction xs with
  | nil => exact .yes (.same .const (.axis rfl)) .const
  | cons x xs ih =>
    have test := invoke spec.head.nock (inner Battery.murn) Battery.murn (list xs) ctx
    simp only [Function.comp_apply] at test
    rw [List.filterMap_cons]
    cases v : f x <;> rw [v] at test
    · exact .no (.diff .const (.axis rfl) (by intro e; cases e))
        (.push test (.yes (.same .const (.axis rfl))
          (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (ih spec.tail))))
    · exact .no (.diff .const (.axis rfl) (by intro e; cases e))
        (.push test (.no (.diff .const (.axis rfl) (by intro e; cases e))
          (.pair (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (ih spec.tail)))))

theorem murn (spec : OnList R slam b xs (unitNoun ∘ f)) (h : slot 1564411 ctx = some Battery.mkHomo) :
    Eval (Battery.murn ◃ (list xs ◃ b.val) ◃ ctx) Battery.murn (list (xs.filterMap f)) :=
  .seq (.set (.push (.call (.axis rfl) h (.push .const (.pair .const (.axis rfl))))
    (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (.axis rfl))) (.axis rfl) rfl)
    (.push .const (.call (.axis rfl) rfl (murn_iter spec ctx)))

private theorem filter_iter (bat : Noun) (keep : Bool)
    (eq : bat = if keep then Battery.skim else Battery.skip)
    (spec : OnList R slam b xs (truth ∘ p)) (ctx : Noun) :
    Eval (body bat ◃ bat ◃ (list xs ◃ b.val) ◃ ctx) (body bat)
      (list (xs.filterMap (choose keep p))) := by
  induction xs with
  | nil =>
    subst bat
    cases keep <;> exact .yes (.same .const (.axis rfl)) .const
  | cons x xs ih =>
    have test := invoke spec.head.nock (body bat) bat (list xs) ctx
    have next := ih spec.tail
    subst bat
    rw [List.filterMap_cons, choose]
    simp only [Function.comp_apply] at test
    cases keep <;> cases value : p x <;> rw [value] at test
    · exact .no (.diff .const (.axis rfl) (by intro e; cases e))
        (.no test (.pair (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl next)))
    · exact .no (.diff .const (.axis rfl) (by intro e; cases e))
        (.yes test (.call (.set (.axis rfl) (.axis rfl) rfl) rfl next))
    · exact .no (.diff .const (.axis rfl) (by intro e; cases e))
        (.no test (.call (.set (.axis rfl) (.axis rfl) rfl) rfl next))
    · exact .no (.diff .const (.axis rfl) (by intro e; cases e))
        (.yes test (.pair (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl next)))

theorem skim (spec : OnList R slam b xs (truth ∘ p)) (ctx : Noun) :
    Eval (Battery.skim ◃ (list xs ◃ b.val) ◃ ctx) Battery.skim
      (list (xs.filterMap (choose true p))) :=
  .push .const (.call (.axis rfl) rfl (filter_iter _ true rfl spec ctx))

theorem skip (spec : OnList R slam b xs (truth ∘ p)) (ctx : Noun) :
    Eval (Battery.skip ◃ (list xs ◃ b.val) ◃ ctx) Battery.skip
      (list (xs.filterMap (choose false p))) :=
  .push .const (.call (.axis rfl) rfl (filter_iter _ false rfl spec ctx))

end Nock

variable (D : DeferredLaws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
  (input : Spine a xs)
include D own ha hb input

theorem turn (spec : OnList R slam b xs g) (h : Nock.slot 1564411 ctx = some Battery.mkHomo) :
    Equivalent R s (u3qb_turn R slam (xs.length+1) a b) rs
      (Battery.turn ◃ (list xs ◃ b.val) ◃ ctx) Battery.turn :=
  agree (turn_run D own ha hb input spec).returns (Nock.turn spec h)

theorem murn (spec : OnList R slam b xs (unitNoun ∘ f))
    (h : Nock.slot 1564411 ctx = some Battery.mkHomo) :
    Equivalent R s (u3qb_murn R slam (xs.length+1) a b) rs
      (Battery.murn ◃ (list xs ◃ b.val) ◃ ctx) Battery.murn :=
  agree (murn_run D own ha hb input spec).returns (Nock.murn spec h)

theorem skim (spec : OnList R slam b xs (truth ∘ p)) (ctx : Noun) :
    Equivalent R s (u3qb_skim R slam (xs.length+1) a b) rs
      (Battery.skim ◃ (list xs ◃ b.val) ◃ ctx) Battery.skim :=
  agree (filter_run D own ha hb input spec true).returns (Nock.skim spec ctx)

theorem skip (spec : OnList R slam b xs (truth ∘ p)) (ctx : Noun) :
    Equivalent R s (u3qb_skip R slam (xs.length+1) a b) rs
      (Battery.skip ◃ (list xs ◃ b.val) ◃ ctx) Battery.skip :=
  agree (filter_run D own ha hb input spec false).returns (Nock.skip spec ctx)

end Jets

namespace Jets.Entry
open C

variable {H : Type} {R : Runtime H} {slam : Slam H} {cor a b : Ref} {s : H} {rs : List Ref}
  {xs : List Noun} {p : Noun → Bool} {ctx : Noun} (D : DeferredLaws R)
  (own : Own R s rs) (live : Live rs cor) (args : Arguments cor a b) (input : Spine a xs)
include D own live args input

theorem turn {f : Noun → Noun} (core : cor.val = Battery.turn ◃ (list xs ◃ b.val) ◃ ctx)
    (spec : OnList R slam b xs f)
    (h : Nock.slot 1564411 ctx = some Battery.mkHomo) :
    Equivalent R s (u3wb_turn R slam (xs.length+1) cor) rs cor.val Battery.turn := by
  rw [core]
  obtain ⟨_, _, _, _, _, rfl⟩ := args
  refine replace (Jets.turn D own live.tail.head.head live.tail.head.tail input spec h) ?_
  simp [u3wb_turn, sample, u3h, u3t, StateT.run_bind, read_cell D.toLaws own live,
    read_cell D.toLaws own live.tail, read_cell D.toLaws own live.tail.head]

theorem murn {f : Noun → Option Noun} (core : cor.val = Battery.murn ◃ (list xs ◃ b.val) ◃ ctx)
    (spec : OnList R slam b xs (unitNoun ∘ f))
    (h : Nock.slot 1564411 ctx = some Battery.mkHomo) :
    Equivalent R s (u3wb_murn R slam (xs.length+1) cor) rs cor.val Battery.murn := by
  rw [core]
  obtain ⟨_, _, _, _, _, rfl⟩ := args
  refine replace (Jets.murn D own live.tail.head.head live.tail.head.tail input spec h) ?_
  simp [u3wb_murn, sample, u3h, u3t, StateT.run_bind, read_cell D.toLaws own live,
    read_cell D.toLaws own live.tail, read_cell D.toLaws own live.tail.head]

theorem skim (core : cor.val = Battery.skim ◃ (list xs ◃ b.val) ◃ ctx)
    (spec : OnList R slam b xs (truth ∘ p)) :
    Equivalent R s (u3wb_skim R slam (xs.length+1) cor) rs cor.val Battery.skim := by
  rw [core]
  obtain ⟨_, _, _, _, _, rfl⟩ := args
  refine replace (Jets.skim D own live.tail.head.head live.tail.head.tail input spec ctx) ?_
  simp [u3wb_skim, sample, u3h, u3t, StateT.run_bind, read_cell D.toLaws own live,
    read_cell D.toLaws own live.tail, read_cell D.toLaws own live.tail.head]

theorem skip (core : cor.val = Battery.skip ◃ (list xs ◃ b.val) ◃ ctx)
    (spec : OnList R slam b xs (truth ∘ p)) :
    Equivalent R s (u3wb_skip R slam (xs.length+1) cor) rs cor.val Battery.skip := by
  rw [core]
  obtain ⟨_, _, _, _, _, rfl⟩ := args
  refine replace (Jets.skip D own live.tail.head.head live.tail.head.tail input spec ctx) ?_
  simp [u3wb_skip, sample, u3h, u3t, StateT.run_bind, read_cell D.toLaws own live,
    read_cell D.toLaws own live.tail, read_cell D.toLaws own live.tail.head]

end Jets.Entry
