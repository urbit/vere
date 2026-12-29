import Jets.ArithChecks
import Jets.FragmentChecks
import Jets
import Jets.Ledger
import Lean.Elab.Command
import Lean.Util.CollectAxioms

namespace Jets.Checks

-- Check all the interfaces, including the reference-counting model, for
-- dependencies on placeholders, native evaluation or project axioms.
run_cmd do
  for name in [``Fragment.LayerC.rep_consume_correct,
               ``Fragment.LayerC.rip_consume_correct,
               ``Fragment.LayerC.swp_consume_correct,
               ``Fragment.LayerC.rev_consume_correct,
               ``Fragment.LayerC.gor_correct,
               ``Fragment.LayerC.mor_correct,
               ``Fragment.LayerC.mug_correct,
               ``Fragment.LayerC.muk_correct,
               ``Fragment.LayerC.tos_correct,
               ``Fragment.LayerC.ins_correct,
               ``Fragment.LayerC.tod_correct,
               ``Fragment.LayerC.ind_correct,
               ``Fragment.LayerC.ins_high_byte,
               ``Fragment.LayerC.ind_high_byte,
               ``Fragment.LayerC.hew_outer,
               ``Fragment.LayerC.flushed_ok,
               ``Fragment.LayerC.sqt_correct,
               ``Fragment.LayerC.aor_correct,
               ``Fragment.LayerC.hew_correct,
               ``Fragment.LayerC.rig_correct,
               ``Fragment.LayerC.rig_atom_correct,
               ``Fragment.LayerC.rev_correct,
               ``Fragment.LayerC.swp_correct,
               ``Fragment.LayerC.rep_correct,
               ``Fragment.LayerC.rip_correct,
               ``Fragment.LayerC.sew_correct,
               ``Fragment.LayerC.pow_correct,
               ``Fragment.LayerC.dvr_correct,
               ``Fragment.LayerC.dis_correct,
               ``Fragment.LayerC.con_correct,
               ``Fragment.LayerC.con_consume_correct,
               ``Fragment.LayerC.mix_correct,
               ``Fragment.LayerC.mix_consume_correct,
               ``Fragment.LayerC.can_correct,
               ``Fragment.LayerC.rap_correct,
               ``Fragment.LayerC.ham_correct,
               ``Fragment.LayerC.ctz_correct,
               ``Fragment.LayerC.clz_correct,
               ``Fragment.LayerC.lsh_correct,
               ``Fragment.LayerC.rsh_correct,
               ``Fragment.LayerC.end_correct,
               ``Fragment.LayerC.cut_correct,
               ``Fragment.LayerC.cat_correct,
               ``Fragment.LayerC.lsh_owned_correct,
               ``Fragment.LayerC.rsh_owned_correct,
               ``Fragment.LayerC.xeb_correct,
               ``Fragment.LayerC.met_correct,
               ``Fragment.LayerC.bex_correct,
               ``Fragment.LayerC.mas_correct,
               ``Fragment.LayerC.peg_correct,
               ``Fragment.LayerC.dor_correct,
               ``Fragment.Arith.product_layout, ``Fragment.Arith.division_layout,
               ``Fragment.Arith.load_layout, ``Fragment.Arith.single_layout,
               ``Fragment.Arith.align_ok, ``Fragment.Arith.tdiv_fits, ``Fragment.Arith.quotient_bound,
               ``Fragment.Arith.div_correct,
               ``Fragment.Arith.mod_correct,
               ``Fragment.Arith.mul_correct,
               ``Fragment.Arith.mpn_ok, ``Fragment.Arith.mulWord_ok, ``Fragment.Arith.divWord_ok,
               ``Fragment.Arith.add_correct,
               ``Fragment.Arith.sub_correct,
               ``Fragment.Arith.dec_correct,
               ``Fragment.Arith.dec_entry_correct,
               ``Fragment.Arith.dec_owned_correct,
               ``Fragment.Arith.inc_correct,
               ``Fragment.Arith.addBuffer_ok, ``Fragment.Arith.subWords_ok,
               ``Fragment.Lists.skid_correct,
               ``Fragment.Lists.skid_entry_correct,
               ``Fragment.Lists.spin_correct,
               ``Fragment.Lists.spin_entry_correct,
               ``Fragment.Lists.turn_correct,
               ``Fragment.Lists.turn_entry_correct,
               ``Fragment.Lists.skim_correct,
               ``Fragment.Lists.skim_entry_correct,
               ``Fragment.Lists.skip_correct,
               ``Fragment.Lists.skip_entry_correct,
               ``Fragment.Lists.murn_correct,
               ``Fragment.Lists.murn_entry_correct,
               ``Fragment.Lists.levy_correct,
               ``Fragment.Lists.levy_entry_correct,
               ``Fragment.Lists.lien_correct,
               ``Fragment.Lists.lien_entry_correct,
               ``Fragment.Lists.roll_correct,
               ``Fragment.Lists.roll_entry_correct,
               ``Fragment.Lists.reel_correct,
               ``Fragment.Lists.reel_entry_correct,
               ``Fragment.Lists.scag_correct,
               ``Fragment.Lists.scag_entry_correct,
               ``Fragment.Lists.zing_correct,
               ``Fragment.Lists.zing_entry_correct,
               ``Fragment.Lists.find_correct,
               ``Fragment.Lists.find_entry_correct,
               ``Fragment.Lists.need_correct,
               ``Fragment.Lists.need_entry_correct,
               ``Fragment.Lists.lent_correct,
               ``Fragment.Lists.lent_entry_correct,
               ``Fragment.Lists.lent_owned_correct,
               ``Fragment.Lists.reap_correct,
               ``Fragment.Lists.reap_entry_correct,
               ``Fragment.Lists.slag_correct,
               ``Fragment.Lists.slag_entry_correct,
               ``Fragment.Lists.snag_correct,
               ``Fragment.Lists.snag_entry_correct,
               ``Fragment.sort_correct, ``Fragment.sort_entry_correct, ``Fragment.exact_sort,
               ``Fragment.Workspace.quick_correct, ``Fragment.Workspace.views,
               ``Fragment.Workspace.memcpy_safe, ``Fragment.Workspace.restore_eq,
               ``Fragment.Workspace.scope_eq, ``Fragment.weld_correct, ``Fragment.weld_entry_correct, ``Fragment.weld_owned_correct,
               ``Fragment.weld_loop_eq, ``Fragment.exact_weld,
               ``Fragment.flop_correct, ``Fragment.flop_entry_correct, ``Fragment.flop_owned_correct,
               ``Fragment.flop_loop_eq, ``Fragment.exact_flop,
               ``Fragment.exact_cap, ``Fragment.cap_correct,
               ``Fragment.exact_source, ``Fragment.worker_eq, ``Fragment.entry_eq,
               ``Fragment.consuming_eq, ``Fragment.worker_correct, ``Fragment.entry_correct,
               ``Fragment.consuming_correct,
               ``Entry.clz, ``C.leading_ok, ``Entry.ham, ``Entry.ctz, ``Entry.pop_fits, ``Entry.logic, ``C.bitSlab_ok,
               ``Entry.can, ``Entry.rap, ``Entry.cat, ``Entry.cut, ``Nock.can, ``Nock.rap, ``C.fill_ok,
               ``Entry.cap, ``Entry.mas, ``Entry.peg, ``Entry.lsh, ``Entry.rsh, ``Entry.low,
               ``Entry.met, ``Entry.xeb, ``Nock.rsh, ``Nock.lsh, ``Nock.low, ``Entry.bex, ``Entry.dvr,
               ``Nock.mul, ``Nock.bex, ``Nock.sub, ``Nock.dvr, ``Nock.div, ``Nock.mod, ``Ledger.atomLaws,
               ``Jets.sort, ``Entry.sort, ``C.sort_run, ``C.quick_run, ``Raw.scope_ok, ``Raw.bytes_safe, ``Raw.copy_ok,
               ``Nock.sort, ``Jets.lth, ``Jets.min, ``Jets.min_owned, ``Jets.flop, ``Jets.flop_owned,
               ``Jets.weld, ``Jets.weld_owned, ``Entry.weld, ``Nock.weld_lists,
               ``C.publish_full, ``C.head_once,
               ``C.weld, ``C.weld_owned, ``C.weld_entry, ``Ledger.deferredLaws,
               ``Jets.dor, ``Jets.tap, ``Jets.tap_owned,
               ``Entry.lth, ``Entry.min, ``Entry.flop, ``Entry.dor, ``Entry.tap,
               ``Jets.lte, ``Jets.gte, ``Jets.gth, ``Jets.max,
               ``Jets.lte_owned, ``Jets.gth_owned, ``Jets.max_owned,
               ``Entry.lte, ``Entry.gte, ``Entry.gth, ``Entry.max,
               ``Jets.need, ``Jets.need_null, ``Jets.reap, ``Jets.slag, ``Jets.snag,
               ``Jets.snag_oob, ``Nock.snag_oob, ``Jets.indirect_count,
               ``Entry.need, ``Entry.reap, ``Entry.slag, ``Entry.snag,
               ``Jets.lent, ``Jets.lent_owned, ``Jets.wyt, ``Entry.lent, ``Entry.wyt,
               ``Jets.zing, ``Jets.scag, ``Entry.zing, ``Entry.scag, ``C.zing, ``C.scag,
               ``Jets.cell, ``Jets.face, ``Jets.core, ``Jets.cons,
               ``Entry.cell, ``Entry.face, ``Entry.core, ``Entry.cons,
               ``Jets.levy, ``Jets.lien, ``Entry.levy, ``Entry.lien, ``C.scan_run,
               ``Jets.turn, ``Jets.murn, ``Jets.skim, ``Jets.skip,
               ``Entry.turn, ``Entry.murn, ``Entry.skim, ``Entry.skip,
               ``C.turn_run, ``C.filter_run, ``C.murn_run,
               ``Jets.roll, ``Jets.reel, ``Entry.roll, ``Entry.reel,
               ``Jets.find, ``Entry.find,
               ``Jets.spin_owned, ``Entry.spin, ``C.spin_run,
               ``Jets.skid, ``Entry.skid, ``C.skid_run,
               ``Ledger.wordLaws, ``C.compare_words, ``Ledger.laws] do
    for ax in ← Lean.collectAxioms name do
      unless [``propext, ``Quot.sound, ``Classical.choice].contains ax do
        throwError "{name} depends on unexpected axiom {ax}"

-- Construct small witnesses for the context hypotheses independently of
-- Vere. 2398 and 2399 are the two children of 1199.
private def embed : Nat → Nat → Noun → Noun
  | 0, _, v => v
  | k+1, n, v => embed k (n/2) (if n%2 = 0 then v ◃ 0 else 0 ◃ v)

example : ∃ ctx, Nock.HasLth ctx :=
  ⟨embed 10 1199 (Battery.mkDec ◃ Battery.mkLth), rfl, rfl⟩

example : ∃ ctx, Nock.slot 1564411 ctx = some Battery.mkHomo :=
  ⟨embed 20 1564411 Battery.mkHomo, rfl⟩

example : ∃ ctx, Nock.HasGth ctx ∧ Nock.HasAdd ctx :=
  ⟨embed 4 18 (Battery.mkAdd ◃ (Battery.mkLte ◃
    embed 3 1199 (Battery.mkDec ◃ Battery.mkLth)) ◃ Battery.mkGth),
    ⟨rfl, rfl, rfl, rfl⟩, ⟨rfl, rfl⟩⟩

example : ∃ ctx, Nock.slot 195540 ctx = some Battery.mkWelp :=
  ⟨embed 17 195540 Battery.mkWelp, rfl⟩

-- All arithmetic constructor axes can coexist in one pair of contexts.
private def mathCtx := (((Battery.mkMul ◃ ((Battery.mkAdd ◃ ((Battery.mkLte ◃ (Battery.mkDvr ◃ (0 ◃ (Battery.mkDiv ◃ (Battery.mkDec ◃ Battery.mkLth))))) ◃ Battery.mkGth)) ◃ (0 ◃ ((0 ◃ Battery.mkMod) ◃ Battery.mkSub)))) ◃ 0) ◃ 0)
private def bitCtx := (0 ◃ (((0 ◃ ((0 ◃ (Battery.mkRip ◃ (0 ◃ Battery.mkLsh))) ◃ (Battery.mkCat ◃ ((Battery.mkCut ◃ ((Battery.mkBex ◃ (0 ◃ (Battery.mkMet ◃ Battery.mkLow))) ◃ (Battery.mkSwp ◃ ((Battery.mkXeb ◃ 0) ◃ (0 ◃ (Battery.mkRsh ◃ (0 ◃ Battery.mkCan))))))) ◃ (Battery.mkFe ◃ (0 ◃ Battery.mkRep)))))) ◃ 0) ◃ ((0 ◃ (0 ◃ (0 ◃ Battery.mkDor))) ◃ (0 ◃ ((Battery.mkMix ◃ ((Battery.mkCon ◃ 0) ◃ (0 ◃ (Battery.mkDis ◃ 0)))) ◃ ((0 ◃ (0 ◃ (0 ◃ (((Battery.mkMuk ◃ Battery.mkMug) ◃ 0) ◃ ((0 ◃ ((0 ◃ (0 ◃ (0 ◃ (0 ◃ (0 ◃ (0 ◃ (0 ◃ Battery.mkFlop))))))) ◃ (0 ◃ (0 ◃ (0 ◃ ((0 ◃ (0 ◃ Battery.mkHomo)) ◃ 0)))))) ◃ 0))))) ◃ 0))))))
example : Nock.slot 1518 (bitCtx ◃ mathCtx) = some Battery.mkDis := rfl
example : Nock.slot 668 (bitCtx ◃ mathCtx) = some Battery.mkCut := rfl
private theorem packCtx : Nock.PackCtx bitCtx mathCtx :=
  ⟨⟨⟨rfl,rfl,rfl⟩,⟨rfl,rfl,rfl,rfl⟩,rfl,rfl,rfl⟩,rfl,rfl,rfl,rfl,rfl⟩

section
open Fragment.LayerC
example : MukCtx bitCtx mathCtx := ⟨packCtx,rfl,rfl,rfl,rfl,rfl⟩
example : Nock.HasGth mathCtx := ⟨rfl,rfl,rfl,rfl⟩
example : SwapArms (bitCtx ◃ mathCtx) := ⟨rfl,rfl,rfl,rfl⟩
private def phonetic := poCtx (0 ◃ Battery.mkTod ◃ 0 ◃ Battery.mkTos) 0 0 bitCtx mathCtx
example : Nock.slot 10 phonetic = some Battery.mkTod ∧
          Nock.slot 23 phonetic = some Battery.mkTos := ⟨rfl,rfl⟩
example : Nock.slot 12216 (bitCtx ◃ mathCtx) = some Battery.mkMuk := rfl
example : Nock.slot 12217 (bitCtx ◃ mathCtx) = some Battery.mkMug := rfl
example : Nock.slot 183 (bitCtx ◃ mathCtx) = some Battery.mkDor := rfl
example : Nock.slot 2678 (bitCtx ◃ mathCtx) = some Battery.mkSwp := rfl
example : Nock.slot 42879 (bitCtx ◃ mathCtx) = some Battery.mkCan := rfl
example : Nock.slot 10716 (bitCtx ◃ mathCtx) = some Battery.mkXeb := rfl
end

private def R := Ledger.runtime (fun _ => false)
private def x := Ref.atom (2^80) 1
private def single := Ref.cell 2 x nul

-- A borrowed child is readable, but skipping u3k before u3nc fails.
example : (R.u3nc x nul).run ⟨[single], 3, []⟩ = none := by rfl
example : (C.u3kb_flop R 2 single).run ⟨[single], 3, []⟩ =
    some (.cell 3 x nul, ⟨[.cell 3 x nul], 4, []⟩) := by rfl

-- Aliasing does not turn two releases into one. The "k" call consumes two
-- input credits and must keep one for the result.
example : (C.u3ka_min R x x).run ⟨[x, x], 2, []⟩ = some (x, ⟨[x], 2, []⟩) := by rfl
example : (C.u3ka_min R x x).run ⟨[x], 2, []⟩ = some (x, ⟨[], 2, []⟩) := by rfl
example : (R.u3z x).run ⟨[], 2, []⟩ = none := by rfl

-- Distinct handles for equal heads can be unified. The tails decide.
private def lhs := Ref.cell 3 x (.atom 5 0)
private def rhs := Ref.cell 4 (.atom (2^80) 2) (.atom 4 0)
example : (C.u3qc_dor R lhs rhs).run ⟨[lhs, rhs], 5, []⟩ =
    some (.atom 1 0, ⟨[lhs, rhs], 5, []⟩) := by rfl

-- Exercise both orders at a node with a nonempty left subtree.
private def leafNode := Ref.cell 2 x (.cell 3 nul nul)
private def tree := Ref.cell 4 x (.cell 5 leafNode nul)
private def result := Ref.cell 7 x (.cell 6 x nul)
example (order : Bool) :
    (C.u3kdi_tap (Ledger.runtime (fun _ => order)) 3 tree).run ⟨[tree], 6, []⟩ =
      some (result, ⟨[result], 8, []⟩) := by cases order <;> rfl

-- Malformed input is outside the ++flop theorem.
example : (C.u3qb_flop R 1 x).run ⟨[x], 2, []⟩ = none := by rfl

-- Empty left list: write pro directly and return the same suffix.
example : (C.u3kb_weld R 1 nul single).run ⟨[single], 3, []⟩ =
    some (single, ⟨[single], 3, []⟩) := by rfl

-- Share both a head and the suffix with the input. The unrelated reservation
-- 4 survives. The new cells are allocated left to right at 5 and 6.
private def twice := Ref.cell 3 x single
private def joined := Ref.cell 5 x (.cell 6 x single)
example : (C.u3qb_weld R 3 twice single).run ⟨[twice], 4, [4]⟩ =
    some (joined, ⟨[joined, twice], 7, [4]⟩) := by rfl
example : (C.u3kb_weld R 3 twice single).run ⟨[twice, single], 4, [4]⟩ =
    some (joined, ⟨[joined], 7, [4]⟩) := by rfl

-- Both arguments can also be the same owned list.
example : (C.u3kb_weld R 2 single single).run ⟨[single, single], 3, []⟩ =
    some (.cell 3 x single, ⟨[.cell 3 x single], 4, []⟩) := by rfl

-- No partial result can escape. A second head write, stale cursor, or
-- missing head credit also fails, independently of the value of the suffix.
private def pending : Ledger.State := ⟨[single], 4, [3]⟩
private def openTail := C.Draft.gap [(3, x)]
example : (C.publish R (.blank [] 3)).run pending = none := by rfl
example : (C.publish R openTail).run pending = none := by rfl
example : (C.store openTail (.hed 3) x).run pending = none := by rfl
example : (C.defcons R openTail .pro).run pending = none := by rfl
example : (C.store openTail (.tel 2) nul).run pending = none := by rfl
example : (C.publish R (.full [(3,x)] nul)).run pending = none := by rfl

-- Aliased arguments, immediate counts and the boundary between direct and boxed.
example : (C.u3ka_max R x x).run ⟨[x, x], 2, []⟩ = some (x, ⟨[x], 2, []⟩) := by rfl
example : (C.u3ka_lte R x x).run ⟨[x, x], 2, []⟩ = some (nul, ⟨[], 2, []⟩) := by rfl
example : (R.u3i_word (2^31)).run ⟨[], 3, []⟩ =
    some (.atom (2^31) 3, ⟨[.atom (2^31) 3], 4, []⟩) := by rfl
example : (C.u3kb_lent R 3 twice).run ⟨[twice], 4, []⟩ =
    some (.atom 2 0, ⟨[], 4, []⟩) := by rfl
example : (C.u3qdi_wyt R 3 tree).run ⟨[tree], 6, []⟩ =
    some (.atom 2 0, ⟨[tree], 6, []⟩) := by rfl
example : (C.u3qb_slag R (.atom 1 0) twice).run ⟨[twice], 4, []⟩ =
    some (single, ⟨[single, twice], 4, []⟩) := by rfl
example : (C.u3qb_snag R (.atom 2 0) twice).run ⟨[twice], 4, []⟩ = none := by rfl
example : (C.u3qb_scag R (.atom 1 0) twice).run ⟨[twice], 4, [4]⟩ =
    some (.cell 5 x nul, ⟨[.cell 5 x nul, twice], 6, [4]⟩) := by rfl

-- Flatten [twice, [], single]. The last row is shared and a pending cell survives.
private def rows := Ref.cell 6 twice (.cell 5 nul (.cell 4 single nul))
private def flat := Ref.cell 8 x (.cell 9 x single)
example : (C.u3qb_zing R 7 rows).run ⟨[rows], 7, [7]⟩ =
    some (flat, ⟨[flat, rows], 10, [7]⟩) := by rfl
example : (C.u3qb_zing R 3 single).run ⟨[single], 3, []⟩ = none := by rfl

-- Quoted formulas fold into a single quote. Both uses of the same payload
-- require a gain. Either order of evaluating the C arguments is valid.
private def quoted := Ref.cell 2 (.atom 1 0) x
private def folded := Ref.cell 4 (.atom 1 0) (.cell 3 x x)
example (order : Bool) :
    (C.u3qf_cons (Ledger.runtime (fun _ => order)) quoted quoted).run ⟨[quoted], 3, []⟩ =
      some (folded, ⟨[folded, quoted], 5, []⟩) := by cases order <;> rfl
example : (C.u3qf_face R x (.atom 1684631414 0)).run ⟨[x], 2, []⟩ =
    some (.atom 1684631414 0, ⟨[x], 2, []⟩) := by rfl
private def legacy := Ref.cell 5 nul (.cell 4 nul (.cell 3 (.cell 2 nul nul) nul))
example : (C.u3qf_core R nul legacy).run ⟨[legacy], 6, []⟩ = none := by rfl

-- An actual call contract, proved from the primitive laws. The constant
-- gate consumes each sample even when a predicate short-circuits.
private def constantGate (n : Nat) := Ref.cell (n+2) (.cell n (.atom 1 0) nul) (.cell (n+1) nul nul)
private def yesGate := constantGate 3
private def alwaysYes {H : Type} (r : Runtime H) : C.Slam H :=
  fun _ arg => do r.u3z arg; pure nul

theorem yes_calls {H : Type} {r : Runtime H} (D : DeferredLaws r) (xs : List Noun) :
    OnList r (alwaysYes r) yesGate xs (truth ∘ fun _ => true) := by
  intro x _
  refine ⟨⟨1 ◃ 0, 0, 0, rfl, .const⟩, ?_⟩
  intro s arg rs _ _ own
  obtain ⟨t, lose, post⟩ := D.lose own
  exact ⟨nul, t, by simp [alwaysYes, lose], rfl, fun _ => rfl,
    (by intro h; cases h), post.nul, D.lose_pending lose⟩

example : (C.u3qb_lien R (alwaysYes R) 3 twice yesGate).run ⟨[twice, yesGate], 6, []⟩ =
    some (nul, ⟨[twice, yesGate], 6, []⟩) := by rfl
example : (C.u3qb_levy R (alwaysYes R) 3 twice yesGate).run ⟨[twice, yesGate], 6, []⟩ =
    some (nul, ⟨[twice, yesGate], 6, []⟩) := by rfl

-- The same predicate keeps every element in skim and drops every one
-- in skip. The loop must balance the second gain either way.
private def kept := Ref.cell 7 x (.cell 8 x nul)
section
open Fragment.Lists
-- Dropping one of the two gains leaves no credit for the output.
example : (run_skim R {skimCode with hold := false} (alwaysYes R) 3 twice yesGate).run
    ⟨[twice,yesGate],6,[6]⟩ = none := by rfl
example : (run_skim R skimCode (alwaysYes R) 3 twice yesGate).run
    ⟨[twice,yesGate],6,[6]⟩ = some (kept, ⟨[kept,twice,yesGate],9,[6]⟩) := by rfl
-- A missing gate release is observable even when the loobean is correct.
example : (run_lien R {lienCode with walk := {walk with lose := false}} (alwaysYes R)
    3 twice yesGate).run ⟨[twice,yesGate],6,[]⟩ =
    some (nul, ⟨[yesGate,twice,yesGate],6,[]⟩) := by rfl
example : (run_scag R {scagCode with tail := false} (.atom 2 0) twice).run
    ⟨[twice],4,[]⟩ = none := by rfl
end

example : (C.u3qb_skim R (alwaysYes R) 3 twice yesGate).run ⟨[twice, yesGate], 6, [6]⟩ =
    some (kept, ⟨[kept, twice, yesGate], 9, [6]⟩) := by rfl
example : (C.u3qb_skip R (alwaysYes R) 3 twice yesGate).run ⟨[twice, yesGate], 6, [6]⟩ =
    some (nul, ⟨[twice, yesGate], 6, [6]⟩) := by rfl
example : (C.u3qb_turn R (alwaysYes R) 3 twice yesGate).run ⟨[twice, yesGate], 6, [6]⟩ =
    some (.cell 7 nul (.cell 8 nul nul), ⟨[.cell 7 nul (.cell 8 nul nul), twice, yesGate], 9, [6]⟩) := by rfl
example : (C.u3qb_murn R (alwaysYes R) 3 twice yesGate).run ⟨[twice, yesGate], 6, [6]⟩ =
    some (nul, ⟨[twice, yesGate], 6, [6]⟩) := by rfl

-- A gate returning [0 sample] transfers the sample into a new unit.
-- murn retains its payload before releasing that temporary unit.
private def wrapGate := Ref.cell 7 (.cell 5 (.cell 3 (.atom 1 0) nul)
  (.cell 4 nul (.atom 6 0))) (.cell 6 nul nul)
private def wrap {H : Type} (r : Runtime H) : C.Slam H := fun _ arg => r.u3nc nul arg

theorem wrap_calls (xs : List Noun) : OnList R (wrap R) wrapGate xs (unitNoun ∘ some) := by
  intro x _
  refine ⟨⟨(1 ◃ 0) ◃ 0 ◃ 6, 0, 0, rfl, .pair .const (.axis rfl)⟩, ?_⟩
  intro s arg rs value _ own
  obtain ⟨i, t, run, post⟩ := (Ledger.laws _).cons own.nul
  refine ⟨_, t, run, ?_, (by intro h; cases h), (by intro h; cases h), post,
    Ledger.cons_pending run⟩
  rw [← value]
  rfl

set_option maxRecDepth 4000 in
example : (C.u3qb_murn R (wrap R) 2 single wrapGate).run ⟨[single, wrapGate], 8, []⟩ =
    some (.cell 9 x nul, ⟨[.cell 9 x nul, single, wrapGate], 10, []⟩) := by rfl

-- A gate whose battery is [0 6] returns the entire sample. Each step
-- makes a pair, so the two fold directions produce different values.
private def pairGate := Ref.cell 7 (.cell 4 nul (.atom 6 0))
  (.cell 6 (.cell 5 nul (.atom 9 0)) nul)
private def identityCall {H : Type} : C.Slam H := fun _ arg => pure arg

theorem pair_steps {H : Type} (r : Runtime H) (xs : List Noun) :
    FoldSteps r identityCall pairGate xs Noun.cell := by
  intro x _ acc
  refine ⟨⟨0 ◃ 6, 0 ◃ 9, 0, rfl, .axis rfl⟩, ?_⟩
  intro s arg rs value _ own
  exact ⟨arg, s, rfl, value, (by intro h; cases h), (by intro h; cases h), own, rfl⟩

private def inputs := Ref.cell 3 x (.cell 2 (.atom 3 0) nul)
private def forward := Ref.cell 9 (.atom 3 0) (.cell 8 x (.atom 9 0))
private def backward := Ref.cell 9 x (.cell 8 (.atom 3 0) (.atom 9 0))

set_option maxRecDepth 4000 in
example : (C.u3qb_roll R identityCall 3 inputs pairGate).run ⟨[inputs, pairGate], 8, []⟩ =
    some (forward, ⟨[forward, inputs, pairGate], 10, []⟩) := by rfl

set_option maxRecDepth 4000 in
example : (C.u3qb_reel R identityCall 3 inputs pairGate).run ⟨[inputs, pairGate], 8, []⟩ =
    some (backward, ⟨[backward, inputs, pairGate], 10, []⟩) := by rfl

-- Alternating true and false results allocate l, r, l, r. Both lists
-- close with null and keep their original order and the prior reservation.
private def no := Ref.atom 1 0
private def alternate := Ref.cell 11 nul (.cell 10 no (.cell 9 nul (.cell 8 no nul)))
private def splitPair := Ref.cell 17 (.cell 13 nul (.cell 15 nul nul))
  (.cell 14 no (.cell 16 no nul))

set_option maxRecDepth 6000 in
example : (C.u3qb_skid R identityCall 5 alternate pairGate).run ⟨[alternate, pairGate], 12, [12]⟩ =
    some (splitPair, ⟨[splitPair, alternate, pairGate], 18, [12]⟩) := by rfl

-- The trace must account for both lists. A stale side cannot close the other one.
example : (C.sealBoth R [false] [(3,x)] [] nul nul).run pending = none := by rfl
example : (C.sealBoth R [] [(3,x)] [] nul nul).run pending = none := by rfl

-- Restart one position later after matching the first element. The
-- needle is itself the shared tail of the haystack.
private def haystack := Ref.cell 8 x inputs
private def found := Ref.cell 9 nul (.atom 1 0)
set_option maxRecDepth 4000 in
example : (C.u3qb_find R 4 inputs haystack).run ⟨[haystack], 9, []⟩ =
    some (found, ⟨[found, haystack], 10, []⟩) := by rfl
example : (C.u3qb_find R 2 twice single).run ⟨[twice], 4, []⟩ =
    some (nul, ⟨[twice], 4, []⟩) := by rfl
example : (C.u3qb_find R 2 nul single).run ⟨[single], 3, []⟩ =
    some (nul, ⟨[single], 3, []⟩) := by rfl

example : ∃ ctx, Nock.HasSort ctx :=
  ⟨embed 19 782207 (embed 3 12515316 Battery.mkWeld ◃ embed 3 12515326 Battery.mkSkid), rfl, rfl⟩

example : ∃ ctx, Nock.HasFlop ctx :=
  ⟨embed 13 12221 (embed 7 3128703 Battery.mkFlop ◃ embed 6 1564411 Battery.mkHomo), rfl, rfl⟩

theorem spin_laws (order : Ledger.State → Bool) : C.SpinLaws (Ledger.runtime order) where
  toDeferredLaws := Ledger.deferredLaws order
  stable := Ledger.cons_pending

theorem spin_steps {H : Type} (r : Runtime H) (xs : List Noun) :
    SpinSteps r identityCall pairGate xs Prod.mk :=
  pair_steps r xs

-- The initial accumulator aliases the first element. The gate returns
-- its input pair, so both children must survive releasing that pair.
private def spun := Ref.cell 11 (.cell 10 x nul) x

set_option maxRecDepth 6000 in
example : (C.u3kb_spin R identityCall 2 single x pairGate).run ⟨[single,x,pairGate], 8, [8]⟩ =
    some (spun, ⟨[spun], 12, [8]⟩) := by rfl
example : (C.u3kb_spin R identityCall 1 nul x pairGate).run ⟨[x,pairGate], 8, []⟩ =
    some (.cell 8 nul x, ⟨[.cell 8 nul x], 9, []⟩) := by rfl

run_cmd do
  for name in [``Fragment.LayerC.ins_high_byte,
               ``spin_laws, ``spin_steps, ``yes_calls, ``wrap_calls, ``pair_steps] do
    for ax in ← Lean.collectAxioms name do
      unless [``propext, ``Quot.sound, ``Classical.choice].contains ax do
        throwError "{name} depends on unexpected axiom {ax}"

-- An isolated malloc slot, size overflow, invalid base and double free.
example : (Raw.malloc ⟨8, 48⟩ 2).run none = none := by rfl
example : (Raw.malloc ⟨8, 49⟩ 2).run none = some ((), some 6) := by rfl
example : (Raw.free 1).run (some 6) = none := by rfl
example : (Raw.free 0).run none = none := by rfl

-- Reject overlap, uninitialized scratch and writes outside a subarray.
example : Raw.memcpy 9 1 0 0 2 [x,x] [x,x] = none := by rfl
example : Raw.memcpy 9 3 0 0 2 [x,x] [x] = none := by rfl
example : Raw.memcpy 9 6 0 1 2 [x,x] [x,x] = none := by rfl
section
open Fragment.Workspace
example : memcpy 8 3 3 0 0 7 [x] [x] = none := by rfl
example : memcpy 8 3 1 0 0 16 [x,x] [x,x] = none := by rfl
example : memcpy 8 3 6 2 1 0 [x] [] = some [x] := by rfl
example : (scope {layout with release := none} ⟨8,49⟩ 2 pure).run () = none := by rfl
example : (scope {layout with release := some .lef} ⟨8,49⟩ 2 pure).run () = none := by rfl
example : (scope {layout with rightBase := .arr} ⟨8,49⟩ 2 pure).run () = none := by rfl
end

example : Raw.copyBack 3 1 [x,nul] x [nul] [] = some [nul,x] := by rfl

-- A comparator that puts every element before the pivot. No order laws
-- are required for equivalence. The pair sample is consumed at address 7.
private def cmpGate := constantGate 4
private def sortedPair := Ref.cell 9 (.atom 3 0) (.cell 8 x nul)
example : (C.u3qb_sort R (alwaysYes R) ⟨8,2^64⟩ 3 inputs cmpGate).run ⟨[inputs,cmpGate],7,[]⟩ =
    some (sortedPair, ⟨[sortedPair,inputs,cmpGate],10,[]⟩) := by rfl

-- Two references to one indirect atom must survive the transfer.
private def repeated := Ref.cell 9 x (.cell 8 x nul)
example : (C.u3qb_sort R (alwaysYes R) ⟨4,2^64⟩ 3 twice cmpGate).run ⟨[twice,cmpGate],7,[]⟩ =
    some (repeated, ⟨[repeated,twice,cmpGate],10,[]⟩) := by rfl

example : Raw.copyBack 5 2 [x,nul,single] x [single] [nul] = some [single,x,nul] := by rfl

-- Neither a usable gate nor a raw block is needed for the singleton.
example : (C.u3qb_sort R (fun _ _ => failure) ⟨8,1⟩ 2 single nul).run ⟨[single],3,[]⟩ =
    some (single, ⟨[single,single],3,[]⟩) := by rfl

section
open Fragment
example : (runSort R (alwaysYes R) ⟨4,2^64⟩ sortUnit 3 twice cmpGate).run ⟨[twice,cmpGate],7,[]⟩ =
    some (repeated, ⟨[repeated,twice,cmpGate],10,[]⟩) := by rfl

-- Nonzero recursive offset, three sample allocations, then three list cells.
private def keepOrder : C.Slam Ledger.State := fun _ arg => do R.u3z arg; pure (.atom 1 0)
private def triple := Ref.cell 14 x (.cell 13 x (.cell 12 (.atom 3 0) nul))
set_option maxRecDepth 4096 in
set_option maxHeartbeats 800000 in
example : (runSort R keepOrder ⟨8,73⟩ sortUnit 4 haystack cmpGate).run ⟨[haystack,cmpGate],9,[]⟩ =
    some (triple, ⟨[triple,haystack,cmpGate],15,[]⟩) := by rfl

-- An erroneous second copy would read a nonexistent right slot.
private def badCopy : SortUnit :=
  {sortUnit with split := {Workspace.partition with
    copy2 := {Workspace.second with count := .left}}}
example : (runSort R (alwaysYes R) ⟨8,49⟩ badCopy 3 inputs cmpGate).run
    ⟨[inputs,cmpGate],7,[]⟩ = none := by rfl
example : (runSort R (alwaysYes R) ⟨8,49⟩ {sortUnit with gain := false} 3 inputs cmpGate).run
    ⟨[inputs,cmpGate],7,[]⟩ = none := by rfl
end

example {H : Type} {r : Runtime H} (D : DeferredLaws r) (xs : List Noun) :
    SortCalls r (alwaysYes r) yesGate xs (fun _ _ => true) := by
  intro _ a _ b _
  exact yes_calls D [a ◃ b] _ (.head _)

-- Check direct and slab cases at the 31-bit tag boundary.
example : (C.u3qc_bex R R.u3i_word 32 (.atom 30 0)).run ⟨[],1,[]⟩ =
    some (.atom (2^30) 0, ⟨[],1,[]⟩) := by rfl
example : (C.u3qc_bex R R.u3i_word 32 (.atom 80 0)).run ⟨[],1,[]⟩ =
    some (x, ⟨[x],2,[]⟩) := by rfl

-- When the dividend is smaller the remainder aliases the caller's root.
private def larger := Ref.atom (2^81) 2
example : (C.u3qc_dvr R R.u3i_word x larger).run ⟨[x,larger],3,[]⟩ =
    some (.cell 3 nul x, ⟨[.cell 3 nul x,x,larger],4,[]⟩) := by rfl

-- A gap, overwrite or unfinished slab cannot pass the shift model.
example : (C.Slab.mk 3 1 1).chop 0 0 1 2 0 = none := by rfl
example : (C.Slab.mk 3 1 1).chop 0 0 1 0 0 = none := by rfl
example : (C.Slab.mk 3 1 1).finish = none := by rfl
example : C.leftSlab 3 2 255 1 = some 16711680 := by rfl
example : (C.u3qc_end R R.u3i_word 0 81 (2^80) x).run ⟨[x],2,[]⟩ =
    some (x, ⟨[x,x],2,[]⟩) := by rfl
example : (C.u3qc_rsh R R.u3i_word 0 (2^40) (2^80) x).run ⟨[x],2,[]⟩ =
    some (nul, ⟨[x],2,[]⟩) := by rfl

example : Nock.AxisCtx mathCtx :=
  ⟨⟨rfl,rfl,rfl⟩,⟨rfl,rfl,rfl,rfl⟩,rfl,rfl⟩
example : (C.u3qc_peg R R.u3i_word x (.atom 1 0)).run ⟨[x],2,[]⟩ =
    some (x, ⟨[x,x],2,[]⟩) := by rfl
example : C.pegSlab 5 6 2 3 = some 22 := by rfl
example : (C.u3qc_mas R R.u3i_word 32 x).run ⟨[x],2,[]⟩ =
    some (.atom (2^79) 2, ⟨[.atom (2^79) 2,x],3,[]⟩) := by rfl

example : (C.assemble R R.u3i_word 32 false nul twice).run ⟨[twice],4,[]⟩ =
    some (.atom (2^80+2^161) 4, ⟨[.atom (2^80+2^161) 4,twice],5,[]⟩) := by rfl
example : C.fillSlab 0 [(0,3),(2,7),(3,4)] {cap := 5} = some 19 := by rfl
example : C.fillSlab 0 [(2,3),(3,4)] {cap := 4} = none := by rfl
example : (C.cutBody R R.u3i_word 0 0 (2^40) (2^80) x).run ⟨[x],2,[]⟩ =
    some (x, ⟨[x,x],2,[]⟩) := by rfl

-- Shorter left operand, copied suffix, cancellation and missing space.
example : C.bitSlab .different 5 7 (2^80+3) = some (2^80+4) := by rfl
example : C.bitSlab .both 6 (2^80+5) 7 = some 5 := by rfl
example : C.wordLoop .either 32 3 1 2 (2^80) 1 = none := by rfl
example : (C.bitwise R R.u3i_word .different 5 x x).run ⟨[x],2,[]⟩ =
    some (nul, ⟨[x],2,[]⟩) := by rfl

example : (C.u3qc_ham R R.u3i_word 5 x).run ⟨[x],2,[]⟩ =
    some (.atom 1 0, ⟨[x],2,[]⟩) := by rfl
example : (C.u3qc_ctz R R.u3i_word 5 x).run ⟨[x],2,[]⟩ =
    some (.atom 80 0, ⟨[x],2,[]⟩) := by rfl
example : C.tzLoop (2^80) 32 2 0 = none := by rfl

-- Truncation leaves a nonzero partial word, whole words only, or zero.
example : (C.clzBody R 32 0 70 (2^80+2^65) nul).run ⟨[],1,[]⟩ =
    some (.atom 4 0, ⟨[],1,[]⟩) := by rfl
example : (C.clzBody R 32 0 70 (2^80+2^31) nul).run ⟨[],1,[]⟩ =
    some (.atom 38 0, ⟨[],1,[]⟩) := by rfl
example : (C.clzBody R 32 0 64 (2^80) nul).run ⟨[],1,[]⟩ =
    some (.atom 64 0, ⟨[],1,[]⟩) := by rfl

section
open Fragment.LayerC

example (order : Ledger.State → Bool) :
    HewLaws (Ledger.runtime order) (Ledger.runtime order).u3i_word where
  toAtomLaws := Ledger.atomLaws order
  reserve := (Ledger.deferredLaws order).reserve
  gain_pending := (Ledger.deferredLaws order).gain_pending
  lose_pending := (Ledger.deferredLaws order).lose_pending
  sealCell := (Ledger.deferredLaws order).sealCell
  stable h := Ledger.word_pending order h

-- The second reservation stays nested inside the first one.
example : (hewIn R R.u3i_word hewCode 0 13 0 (1 ◃ 2 ◃ 1)).run ⟨[],1,[]⟩ =
    some ((.cell 1 (.atom 1 0) (.cell 2 (.atom 2 0) (.atom 1 0)),4),
      ⟨[.cell 1 (.atom 1 0) (.cell 2 (.atom 2 0) (.atom 1 0))],3,[]⟩) := by rfl


-- Overwrite the zero prefix instead of filling the remaining interval.
example : (left R R.u3i_word {lshCode with put := ⟨.zero,.len,.zero⟩} 0 1 7 nul).run
    ⟨[],1,[]⟩ = none := by rfl
example : ({bitwiseHeaderCode with copy := false} : BitwiseHeaderCode).words
    .either 5 (2^80) 1 = none := by decide
example : trailing {ctzCode with inc := false} (2^80) 32 3 0 = none := by decide
example : population hamCode (2^80+1) 32 3 = 2 := by decide

-- Exponent one aliases a borrowed base. Without a retain the result
-- has no credit of its own and the consumer cannot release it.
private def releasePower (u : PowCode) : Op Ledger.State Unit := do
  R.u3z (← Fragment.LayerC.pow R R.u3i_word (· ^ ·) (2^32) u x (.atom 1 0))

example : (releasePower powCode).run ⟨[single],3,[]⟩ =
    some ((),⟨[single],3,[]⟩) := by rfl
example : (releasePower {powCode with retain := false}).run ⟨[single],3,[]⟩ = none := by rfl
example : mpRun (· ^ ·) 16 powCode 3 16 = none := by decide
example : mpRun (· ^ ·) 16 powCode 3 5 = some 243 := by decide
end

end Jets.Checks
