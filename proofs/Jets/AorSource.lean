import Jets.ChopSource

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

structure AorCode where
  shorter : Bool
  forward : Bool

def aorCode : AorCode := ⟨true, true⟩

def AorCode.print (u : AorCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n" ++
    ascii% "  /* _cqc_aor_atom(): +aor's atom order: low byte first, and past the\n" ++
    ascii% "  **   end an atom has only zero bytes, so of two atoms equal through the\n" ++
    ascii% "  **   shorter's length, the shorter comes first. on a little-endian host,\n" ++
    ascii% "  **   memcmp() compares low bytes first. 0 only for equal atoms.\n  */\n  static c3_i\n" ++
    ascii% "  _cqc_aor_atom(u3_atom a, u3_atom b)\n  {\n    c3_w        len_a_w = u3r_met(3, a);\n" ++
    ascii% "    c3_w        len_b_w = u3r_met(3, b);\n    const c3_y* buf_a_y;\n    const c3_y* buf_b_y;\n" ++
    ascii% "    c3_i        cmp_i;\n\n    STATIC_ASSERT( __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__,\n" ++
    ascii% "                   \"+aor's byte order\" );\n\n    buf_a_y = ( c3y == u3a_is_cat(a) )\n" ++
    ascii% "              ? (const c3_y*)&a\n" ++
    ascii% "              : (const c3_y*)((u3a_atom*)u3a_to_ptr(a))->buf_w;\n" ++
    ascii% "    buf_b_y = ( c3y == u3a_is_cat(b) )\n              ? (const c3_y*)&b\n" ++
    ascii% "              : (const c3_y*)((u3a_atom*)u3a_to_ptr(b))->buf_w;\n\n" ++
    ascii% "    cmp_i = memcmp(buf_a_y, buf_b_y, " ++
    (if u.shorter then ascii% "c3_min(len_a_w, len_b_w)" else ascii% "c3_max(len_a_w, len_b_w)") ++
    ascii% ");\n\n    if ( cmp_i ) {\n      return cmp_i;\n    }\n    else {\n" ++
    ascii% "      return ( len_a_w < len_b_w ) ? -1 : ( len_a_w > len_b_w ) ? 1 : 0;\n    }\n  }\n\n" ++
    ascii% "  /* u3qc_aor(): +aor. at two unequal cells the arm goes on with the\n" ++
    ascii% "  **   tails if the heads are equal, else with the heads, so the order is\n" ++
    ascii% "  **   decided at the first unequal pair in a head-first walk of both,\n" ++
    ascii% "  **   which u3r_rift() finds in one walk, comparing each pair of atoms\n  **   once.\n  */\n" ++
    ascii% "  u3_noun\n  u3qc_aor(u3_noun a,\n           u3_noun b)\n  {\n    return __( 0 >= " ++
    (if u.forward then ascii% "u3r_rift(a, b" else ascii% "u3r_rift(b, a") ++
    ascii% ", _cqc_aor_atom) );\n  }\n\n  u3_noun\n  u3wc_aor(u3_noun cor)\n  {\n    u3_noun a, b;\n\n" ++
    ascii% "    a = u3h(u3h(u3t(cor)));\n    b = u3t(u3h(u3t(cor)));\n    return u3qc_aor(a, b);\n  }\n"

def aorFile : Bytes := source% "c/aor.c"
set_option maxRecDepth 16000 in
theorem exact_aor : aorCode.print = aorFile := by rfl

/-- Little-endian memcmp over the common prefix. The first empty view
    breaks a tie by length since every nonempty canonical view has a
    positive byte count. -/
def byteCmp (a b : Nat) : Int :=
  if a = 0 ∨ b = 0 then comp a b
  else if a%256 = b%256 then byteCmp (a/256) (b/256) else comp (a%256) (b%256)
termination_by a+b
decreasing_by omega

theorem byte_step (a b : Nat) (_ne : a ≠ b) :
    byteCmp a b = if a%256 = b%256 then byteCmp (a/256) (b/256)
      else comp (a%256) (b%256) := by
  rw [byteCmp]
  split
  · rename_i empty
    split
    · rw [byteCmp,ite_eq_left (by omega : a/256 = 0 ∨ b/256 = 0)]
      unfold comp; repeat' first | omega | split
    · unfold comp; repeat' first | omega | split
  · rfl

theorem byte_zero (a b : Nat) : byteCmp a b = 0 ↔ a = b := by
  rw [byteCmp]
  split
  · unfold comp; repeat' first | omega | split
  split
  · rw [byte_zero (a/256) (b/256)]; omega
  · unfold comp; repeat' first | omega | split
termination_by a+b
decreasing_by omega

def byteRift : Noun → Noun → Int
  | .atom a, .atom b => byteCmp a b
  | .atom _, .cell .. => -1
  | .cell .., .atom _ => 1
  | .cell a b, .cell c d =>
    let n := byteRift a c
    if n = 0 then byteRift b d else n

theorem byteRift_zero (a b : Noun) : byteRift a b = 0 ↔ a = b := by
  induction a generalizing b with
  | atom a =>
    cases b with
    | atom b =>
      simp only [byteRift, Noun.atom.injEq, byte_zero]
    | cell => simp [byteRift]
  | cell a b ih it =>
    cases b with
    | atom => simp [byteRift]
    | cell c d =>
      rw [byteRift]
      by_cases h : byteRift a c = 0
      · simp only [h, ite_true]
        simp [(ih c).mp h, it]
      · simp [h, mt (ih c).mpr h]


private def byteLoop := (Nock.slot 8117 Battery.aor).getD 0

variable {e ctx : Noun}
set_option maxHeartbeats 1000000
private theorem byte_eval (h : Nock.PackCtx e ctx) (a b : Nat) (ne : a ≠ b) :
    Nock.Eval (byteLoop ◃ Battery.aor ◃ (.atom a ◃ .atom b) ◃ e ◃ ctx)
      byteLoop (loobean (0 ≥ byteCmp a b)) := by
  rw [byte_step a b ne]
  refine .push (.pair (.push (.call (.axis rfl) h.low
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.low h.toShiftCtx (a := 3) (b := 1) (.inr ⟨rfl,rfl⟩) a))) (.push (.call (.axis rfl) h.low
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.low h.toShiftCtx (a := 3) (b := 1) (.inr ⟨rfl,rfl⟩) b)))) ?_
  split
  · rename_i eq
    have same : Noun.atom (a % scale 3 1) = .atom (b % scale 3 1) := congrArg Noun.atom eq
    have ih := byte_eval h (a/256) (b/256) (by omega)
    exact .yes (.same (.axis (congrArg some same)) (.axis rfl))
      (.call (.set (.pair (.push (.call (.axis rfl) h.right
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.rsh h.toShiftCtx (a := 3) (b := 1) (.inr ⟨rfl,rfl⟩) a))) (.push (.call (.axis rfl) h.right
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) .const) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.rsh h.toShiftCtx (a := 3) (b := 1) (.inr ⟨rfl,rfl⟩) b)))) (.axis rfl) rfl) rfl ih)
  · rename_i diff
    rw [show loobean (0 ≥ comp (a%256) (b%256)) = loobean (a%256 < b%256) by
      unfold comp loobean; grind]
    exact .no (.diff (.axis rfl) (.axis rfl) (fun eq => diff (Noun.atom.inj eq)))
      (.push (.call (.axis rfl) h.dvr.2.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.lth (a%256) (b%256) h.mul.2.2)))
termination_by a+b
decreasing_by omega

theorem aor_eval (a b : Noun) (h : Nock.PackCtx e ctx) :
    Nock.Eval (Battery.aor ◃ (a ◃ b) ◃ e ◃ ctx) Battery.aor (loobean (0 ≥ byteRift a b)) := by
  induction a generalizing b with
  | atom a =>
    cases b with
    | atom b =>
      by_cases e : a = b
      · subst a
        rw [(byteRift_zero _ _).mpr rfl]
        exact .yes (.same (.axis rfl) (.axis rfl)) .const
      · rw [byteRift]
        exact .no (.diff (.axis rfl) (.axis rfl) (by simpa using e))
          (.yes (.no (.atom (.axis rfl)) .const)
            (.yes (.no (.atom (.axis rfl)) .const) (.push .const (.call (.axis rfl) rfl (byte_eval h a b e)))))
    | cell =>
      exact .no (.diff (.axis rfl) (.axis rfl) (by intro e; cases e))
        (.yes (.no (.atom (.axis rfl)) .const) (.no (.yes (.cell (.axis rfl)) .const) .const))
  | cell a b ih it =>
    cases b with
    | atom =>
      exact .no (.diff (.axis rfl) (.axis rfl) (by intro e; cases e))
        (.no (.yes (.cell (.axis rfl)) .const) (.yes (.no (.atom (.axis rfl)) .const) .const))
    | cell c d =>
      by_cases e : a ◃ b = c ◃ d
      · rw [(byteRift_zero _ _).mpr e, e]
        exact .yes (.same (.axis rfl) (.axis rfl)) .const
      refine .no (.diff (.axis rfl) (.axis rfl) e)
        (.no (.yes (.cell (.axis rfl)) .const) (.no (.yes (.cell (.axis rfl)) .const) ?_))
      rw [byteRift]
      by_cases he : a = c
      · subst c
        simp only [(byteRift_zero a a).mpr rfl, ite_true]
        exact .yes (.same (.axis rfl) (.axis rfl))
          (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (it d))
      · simp only [ite_eq_right (mt (byteRift_zero a c).mp he)]
        exact .no (.diff (.axis rfl) (.axis rfl) he)
          (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (ih c))

def byteWalk (a b : Ref) : Op H Int := do
  if a = b then return 0
  let _ ← R.read a
  let _ ← R.read b
  match a, b with
  | .atom m _, .atom n _ => pure (byteCmp m n)
  | .atom .., .cell .. => pure (-1)
  | .cell .., .atom .. => pure 1
  | .cell _ ah atail, .cell _ bh btail =>
    let h ← byteWalk ah bh
    if h ≠ 0 then return h
    wed R ah bh
    let t ← byteWalk atail btail
    if t ≠ 0 then return t
    wed R atail btail
    pure 0

variable {R mint} {s : H} {rs : List Ref} {a b : Ref}

private theorem wed_equal (M : Laws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
    (eq : byteRift a.val b.val = 0) :
    ∃ t, (wed R a b).run s = some ((),t) ∧ Own R t rs := by
  unfold wed
  split
  · exact ⟨_, rfl, own⟩
  · exact M.wed own ha hb ((byteRift_zero _ _).mp eq)

theorem walk_ok (M : Laws R) (own : Own R s rs) (ha : Live rs a) (hb : Live rs b) :
    ∃ t, (byteWalk R a b).run s = some (byteRift a.val b.val,t) ∧ Own R t rs := by
  induction a generalizing b s with
  | atom m i =>
    cases b with
    | atom n j =>
      refine ⟨s, ?_, own⟩
      rw [byteWalk]
      split
      · rename_i h
        rw [h, (byteRift_zero _ _).mpr rfl]
        rfl
      · simp [StateT.run_bind, M.read own ha, M.read own hb,
          Ref.val, byteRift]
    | cell =>
      refine ⟨s, ?_, own⟩
      rw [byteWalk]
      simp [StateT.run_bind, M.read own ha, M.read own hb, Ref.val, byteRift]
  | cell i x y ih it =>
    cases b with
    | atom =>
      refine ⟨s, ?_, own⟩
      rw [byteWalk]
      simp [StateT.run_bind, M.read own ha, M.read own hb, Ref.val, byteRift]
    | cell j u v =>
      by_cases same : Ref.cell i x y = Ref.cell j u v
      · refine ⟨s, ?_, own⟩
        rw [same, (byteRift_zero _ _).mpr rfl, byteWalk]
        simp
      obtain ⟨t, first, pt⟩ := ih own ha.head hb.head
      by_cases he : byteRift x.val u.val = 0
      · obtain ⟨w, headWed, pw⟩ := wed_equal M pt ha.head hb.head he
        obtain ⟨z, last, pz⟩ := it pw ha.tail hb.tail
        by_cases te : byteRift y.val v.val = 0
        · obtain ⟨q, tailWed, pq⟩ := wed_equal M pz ha.tail hb.tail te
          refine ⟨q, ?_, pq⟩
          rw [byteWalk]
          simp [same, StateT.run_bind, M.read own ha, M.read own hb, first, he, headWed,
            last, te, tailWed, Ref.val, byteRift]
        · refine ⟨z, ?_, pz⟩
          rw [byteWalk]
          simp [same, StateT.run_bind, M.read own ha, M.read own hb, first, he, headWed,
            last, te, Ref.val, byteRift]
      · refine ⟨t, ?_, pt⟩
        rw [byteWalk]
        simp [same, StateT.run_bind, M.read own ha, M.read own hb, first, he, Ref.val, byteRift]


def aor (R : Runtime H) (u : AorCode) (x y : Ref) : Op H Ref := do
  if !u.shorter then failure
  let v ← (if u.forward then byteWalk R x y else byteWalk R y x)
  pure (flag (0 ≥ v))

theorem aor_correct {x y : Noun} {cor : Ref} (M : Laws R) (h : Nock.PackCtx e ctx)
    (own : Own R s rs) (live : Live rs cor)
    (core : cor.val = Battery.aor ◃ (x ◃ y) ◃ e ◃ ctx) :
    aorCode.print = aorFile ∧
    Equivalent R s (two R (aor R aorCode) cor) rs cor.val Battery.aor := by
  refine ⟨exact_aor,Entry.replace
    (Entry.binaryJet_eq M own live core _ ?_) (two_ok R M own live core _)⟩
  intro l r hl hr vl vr
  obtain ⟨t,run,post⟩ := walk_ok M own hl hr
  subst x y
  exact agree ⟨_,t,by simp [aor,aorCode,run],flag_val _,post.flag _⟩ (aor_eval _ _ h)

end Jets.Fragment.LayerC
