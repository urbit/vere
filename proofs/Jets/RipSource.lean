import Jets.ChopSource

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

structure RipCode where
  mask : Bool
  index : Bool
  small : Bool
  da : Bool
  db : Bool
  dc : Bool

def ripCode : RipCode := ⟨true, true, true, true, true, true⟩

def RipCode.print (u : RipCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n" ++
    ascii% "/* _word_rip(): [c] in items of [wid_g] bits (1 to a word's), low first.\n**\n" ++
    ascii% "**   Each item is read from the atom's words: no slab, no chop. The\n" ++
    ascii% "**   item count is figured in 64 bits, so no atom is too long to measure.\n*/\nstatic u3_noun\n" ++
    ascii% "_word_rip(c3_g wid_g, u3_atom c)\n{\n  c3_w        dat_w = c;\n  const c3_w* buf_w;\n" ++
    ascii% "  c3_w        len_w;\n  c3_d        bit_d, num_d, i_d;\n" ++
    ascii% "  c3_w        mas_w = ~(c3_w)0 >> (u3a_word_bits - wid_g);\n  u3_noun     pro   = u3_nul;\n\n" ++
    ascii% "  if ( _(u3a_is_cat(c)) ) {\n    buf_w = &dat_w;\n    len_w = c ? 1 : 0;\n  }\n  else {\n" ++
    ascii% "    u3a_atom* c_u = u3a_to_ptr(c);\n    buf_w = c_u->buf_w;\n    len_w = c_u->len_w;\n  }\n\n" ++
    ascii% "  if ( !len_w ) {\n    return u3_nul;\n  }\n\n" ++
    ascii% "  bit_d = ((c3_d)(len_w - 1) << u3a_word_bits_log)\n" ++
    ascii% "        + c3_bits_word(buf_w[len_w - 1]);\n  num_d = (bit_d + wid_g - 1) / wid_g;\n\n" ++
    ascii% "  //  cons from the last item down\n  //\n  for ( i_d = num_d; i_d > 0; i_d-- ) {\n" ++
    ascii% "    c3_d pos_d = (i_d - 1) * wid_g;\n    c3_d wor_d = pos_d >> u3a_word_bits_log;\n" ++
    ascii% "    c3_g off_g = pos_d & (u3a_word_bits - 1);\n    c3_w val_w = buf_w[wor_d] >> off_g;\n\n" ++
    ascii% "    if ( ((c3_w)off_g + wid_g > u3a_word_bits) && (wor_d + 1 < len_w) ) {\n" ++
    ascii% "      val_w |= buf_w[wor_d + 1] << (u3a_word_bits - off_g);\n    }\n\n    pro = u3nc(u3i_word(" ++
    (if u.mask then ascii% "val_w & mas_w" else ascii% "val_w") ++
    ascii% "), pro);\n  }\n\n  return pro;\n}\n\n" ++
    ascii% "/* _slab_rip(): [c] in items of [b] bloqs of [a], wider than a word.\n*/\nstatic u3_noun\n" ++
    ascii% "_slab_rip(c3_g a_g, c3_w b_w, u3_atom c)\n{\n  c3_w    met_w = u3r_met(a_g, c);\n" ++
    ascii% "  c3_w    num_w = ( met_w ) ? (1 + ((met_w - 1) / b_w)) : 0;\n  u3_noun pro   = u3_nul;\n\n" ++
    ascii% "  for ( c3_w i_w = num_w; i_w > 0; i_w-- ) {\n    u3i_slab sab_u;\n\n" ++
    ascii% "    u3i_slab_bare(&sab_u, a_g, b_w);\n    u3r_chop(a_g, " ++
    (if u.index then ascii% "(i_w - 1) * b_w" else ascii% "i_w * b_w") ++
    ascii% ", b_w, 0, sab_u.buf_w, c);\n    pro = u3nc(u3i_slab_mint(&sab_u), pro);\n  }\n\n  return pro;\n}\n" ++
    ascii% "\nu3_noun\nu3qc_rip(u3_atom a,\n         u3_atom b,\n         u3_atom c)\n{\n" ++
    ascii% "  if ( c3n == u3a_is_cat(a) ) {\n    return u3m_bail(c3__fail);\n  }\n\n" ++
    ascii% "  if ( c3n == u3a_is_cat(b) ) {\n    return u3m_bail(c3__fail);\n  }\n\n" ++
    ascii% "  if ( a >= u3a_word_bits ) {\n    return u3m_bail(c3__fail);\n  }\n\n" ++
    ascii% "  //  a step of 0 cuts nothing off a nonzero atom: the formula never\n" ++
    ascii% "  //  ends. below, the list's length would divide by it\n  //\n  if ( 0 == b ) {\n" ++
    ascii% "    return u3m_bail(c3__fail);\n  }\n\n" ++
    ascii% "  //  items of a word or less. the shift is a word's: at 64 bits, [a]\n" ++
    ascii% "  //  can be 32 or more, past the width of an int\n  //\n  if ( " ++
    (if u.small then ascii% "b <= ((c3_w)u3a_word_bits >> a)" else ascii% "0") ++
    ascii% " ) {\n    return _word_rip((c3_g)(b << a), c);\n  }\n\n  return _slab_rip((c3_g)a, b, c);\n}\n\n" ++
    ascii% "u3_noun\nu3wc_rip(u3_noun cor)\n{\n  u3_atom bloq, step;\n  u3_noun a, b;\n" ++
    ascii% "  u3x_mean(cor, {u3x_sam_2, &a},\n                {u3x_sam_3, &b});\n\n" ++
    ascii% "  //  the formula reads the bite only to cut a nonzero atom\n  //\n  if ( 0 == b ) {\n" ++
    ascii% "    return u3_nul;\n  }\n\n  u3x_bite(a, &bloq, &step);\n\n" ++
    ascii% "  return u3qc_rip(bloq, step, u3x_atom(b));\n}\n\nu3_noun\nu3kc_rip(u3_atom a,\n" ++
    ascii% "         u3_atom b,\n         u3_atom c)\n{\n  u3_noun pro = u3qc_rip(a, b, c);\n  " ++
    (if u.da then ascii% "u3z(a);" else []) ++
    ascii% " " ++
    (if u.db then ascii% "u3z(b);" else []) ++
    ascii% " " ++
    (if u.dc then ascii% "u3z(c);" else []) ++
    ascii% "\n  return pro;\n}\n"

def ripFile : Bytes := source% "c/rip.c"
set_option maxRecDepth 16000 in
theorem exact_rip : ripCode.print = ripFile := by rfl

def pieces (a b n : Nat) := if n = 0 then 0 else (blocks a n - 1) / b + 1

theorem pieces_le {b : Nat} (pos : 0 < b) (a n i : Nat) :
    pieces a b n ≤ i ↔ n < scale a (i*b) := by
  rw [← blocks_le]
  by_cases z : n = 0
  · simp [pieces,z,blocks]
  have nz : 0 < blocks a n := by simp [blocks,z]
  rw [pieces,ite_eq_right z,Nat.succ_le_iff,Nat.div_lt_iff_lt_mul pos]
  omega

theorem scale_sum (a b c : Nat) : scale a (b+c) = scale a b * scale a c := by
  simp [scale,Nat.mul_add,Nat.pow_add]

def digits (a b n : Nat) : Nat → List Nat
  | 0 => []
  | i+1 => digits a b n i ++ [n / scale a (i*b) % scale a b]

theorem digits_step (a b n i : Nat) :
    digits a b n (i+1) = n % scale a b :: digits a b (n / scale a b) i := by
  induction i with
  | zero => simp [digits,scale_zero]
  | succ i ih =>
    rw [digits,ih,digits.eq_2,Nat.div_div_eq_div_mul,
      ← scale_sum,Nat.succ_mul,Nat.add_comm (i*b)]
    rfl

def items (a b n : Nat) := digits a b n (pieces a b n)

theorem rip_eval {e ctx bit : Noun} {a b : Nat} (h : Nock.PackCtx e ctx)
    (bite : Bite bit a b) (pos : 0 < b) (n : Nat) :
    Nock.Eval (Battery.rip ◃ (bit ◃ .atom n) ◃ e ◃ ctx) Battery.rip
      (list ((items a b n).map Noun.atom)) := by
  unfold items
  generalize eq : pieces a b n = i
  induction i generalizing n with
  | zero =>
    have lt := (pieces_le pos a n 0).mp (by omega)
    rw [Nat.zero_mul,scale_zero] at lt
    obtain rfl : n = 0 := by omega
    exact .yes (.same .const (.axis rfl)) .const
  | succ i ih =>
    have nz : n ≠ 0 := by intro z; simp [z,pieces] at eq
    have step (j : Nat) : pieces a b (n / scale a b) ≤ j ↔ i ≤ j := by
      rw [pieces_le pos,Nat.div_lt_iff_lt_mul (by unfold scale; exact Nat.two_pow_pos _),
        ← scale_sum,← Nat.succ_mul,← pieces_le pos,eq,Nat.succ_le_succ_iff]
    have next := ih (n / scale a b) (Nat.le_antisymm ((step i).mpr (Nat.le_refl _))
      ((step _).mp (Nat.le_refl _)))
    rw [digits_step,List.map_cons,list]
    exact .no (.diff .const (.axis rfl) (by intro x; cases x; contradiction))
      (.pair (.push (.call (.axis rfl) h.low
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.low h.toShiftCtx bite n)))
        (.call (.set (.push (.call (.axis rfl) h.right
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.rsh h.toShiftCtx bite n))) (.axis rfl) rfl) rfl next))

/-- A bounded pair of little-endian word loads. The two disjoint
    fields of the OR are represented by addition before masking. -/
def loadWindow (w n pos width : Nat) :=
  let base := pos / w * w
  let off := pos % w
  let buf := n / 2^base
  let val := buf % 2^w / 2^off
  let room := w-off
  if off+width > w ∧ base+w < blocks 0 n then
    val + 2^room * (buf / 2^w % 2^w)
  else val

theorem load_window (w n pos width : Nat) (p : 0 < width) (small : width ≤ w)
    (start : pos < blocks 0 n) :
    loadWindow w n pos width % 2^width = n / 2^pos % 2^width := by
  let base := pos/w*w
  let off := pos%w
  let room := w-off
  let buf := n / 2^base
  have inside : off < w := Nat.mod_lt _ (by omega)
  have offset : base + off = pos := Nat.div_add_mod' pos w
  have first : base < blocks 0 n := by omega
  have low : buf % 2^w / 2^off = n / 2^pos % 2^room := by
    have split : 2^w = 2^off * 2^room := by rw [← Nat.pow_add, Nat.add_sub_of_le (by omega : off ≤ w)]
    rw [split,Nat.mod_mul_right_div_self]
    unfold buf
    rw [Nat.div_div_eq_div_mul,← Nat.pow_add,offset]
  have next : buf / 2^w = n / 2^pos / 2^room := by
    unfold buf
    rw [Nat.div_div_eq_div_mul,Nat.div_div_eq_div_mul,← Nat.pow_add,← Nat.pow_add,
      show pos+room = base+w by unfold room; omega]
  unfold loadWindow
  dsimp only
  rw [low]
  split
  · rw [next,← Nat.mod_mul,← Nat.pow_add,Nat.mod_mod_of_dvd _ (Nat.pow_dvd_pow _ (by omega))]
  · rename_i stop
    by_cases narrow : width ≤ room
    · exact Nat.mod_mod_of_dvd _ (Nat.pow_dvd_pow _ narrow)
    have bound : blocks 0 n ≤ base+w := by unfold room off base at *; omega
    have lt := (blocks_le _ _ _).mp bound
    simp only [scale,Nat.pow_zero,Nat.one_mul] at lt
    have last : n / 2^pos < 2^room := by
      rw [Nat.div_lt_iff_lt_mul (Nat.two_pow_pos _),← Nat.pow_add,
        show room+pos = base+w by unfold room; omega]
      exact lt
    rw [Nat.mod_eq_of_lt last]

def window (u : RipCode) (w n pos width : Nat) : Option Nat := do
  guard (0 < width ∧ width ≤ w ∧ pos < blocks 0 n)
  pure (loadWindow w n pos width % 2^(if u.mask then width else w))

def readPiece (u : RipCode) (w a b n i : Nat) :=
  if u.small ∧ b * 2^a ≤ w then window u w n (i*b*2^a) (b*2^a)
  else oneSlab a ((if u.index then i else i+1)*b) b n

theorem read_piece {a b n i w : Nat} (pos : 0 < b) (lt : i < pieces a b n) :
    readPiece ripCode w a b n i = some (n / scale a (i*b) % scale a b) := by
  have start : i*b*2^a < blocks 0 n := by
    apply Nat.lt_of_not_le
    rw [blocks_le]
    have bad := Nat.not_le_of_lt lt
    rw [pieces_le pos] at bad
    simpa [scale,Nat.mul_comm (i*b)] using bad
  by_cases small : b*2^a ≤ w
  · have p := Nat.mul_pos pos (Nat.two_pow_pos a)
    simp [readPiece,ripCode,small,window,guard,start,p,load_window _ _ _ _ p small start,
      scale, Nat.mul_comm (2^a) (i*b),Nat.mul_comm (2^a) b]
  · simp [readPiece,ripCode,small,Jets.one_ok]

def ripLoop (u : RipCode) (w a b n : Nat) : Nat → Ref → Op H Ref
  | 0, acc => pure acc
  | i+1, acc => do
    let some v := readPiece u w a b n i | failure
    let x ← (if u.small ∧ b*2^a ≤ w then R.u3i_word v else mint v)
    ripLoop u w a b n i (← R.u3nc x acc)

variable {R mint} {s : H} {rs : List Ref} {a b n w : Nat}
theorem rip_loop (M : AtomLaws R mint) (width : R.wordMod = 2^w) (pos : 0 < b)
    {i : Nat} (le : i ≤ pieces a b n) {acc : Ref} {xs : List Noun}
    (own : Own R s (acc :: rs)) (val : acc.val = list xs) :
    Returns R s (ripLoop R mint ripCode w a b n i acc)
      (list (((digits a b n i).map Noun.atom) ++ xs)) rs := by
  induction i generalizing s acc xs with
  | zero => exact ⟨_,_,rfl,val,own⟩
  | succ i ih =>
    let v := n / scale a (i*b) % scale a b
    have item : Returns R s (if ripCode.small ∧ b*2^a ≤ w then R.u3i_word v else mint v)
        (.atom v) (acc :: rs) := by
      split
      · rename_i h
        have bound : v < R.wordMod := by
          rw [width]
          exact Nat.lt_of_lt_of_le (Nat.mod_lt _ (Nat.two_pow_pos _))
            (Nat.pow_le_pow_right (by decide) (by rw [Nat.mul_comm]; exact h.2))
        obtain ⟨_,_,run,post⟩ := M.word own bound
        exact ⟨_,_,run,rfl,post⟩
      · exact M.finish own _
    obtain ⟨x,t,run,vx,held⟩ := item
    obtain ⟨k,u,cons,post⟩ := M.cons held
    obtain ⟨r,z,loop,vr,done⟩ := ih (by omega) post (xs := .atom v :: xs)
      (by simp [Ref.val,vx,val,list])
    rw [ripLoop,read_piece pos le]
    exact ⟨r,z,by unfold v at run; simp [StateT.run_bind,run,cons,loop],by simpa [digits,v] using vr,done⟩

def wordPieces (a b n : Nat) := (blocks 0 n + b*2^a - 1) / (b*2^a)

theorem word_count (a n : Nat) (pos : 0 < b) : wordPieces a b n = pieces a b n := by
  have p := Nat.mul_pos pos (Nat.two_pow_pos a)
  have same (i : Nat) : wordPieces a b n ≤ i ↔ pieces a b n ≤ i := by
    rw [wordPieces,← Nat.lt_succ_iff,Nat.div_lt_iff_lt_mul p,Nat.succ_mul,
      pieces_le pos,show scale a (i*b) = scale 0 (i*(b*2^a)) by
        simp [scale,← Nat.mul_assoc,Nat.mul_comm (2^a)],← blocks_le]
    omega
  exact Nat.le_antisymm ((same _).mpr (Nat.le_refl _)) ((same _).mp (Nat.le_refl _))

def rip (R : Runtime H) (mint : Mint H) (u : RipCode) (w : Nat) : Worker H := fun bit x => do
  if x.val = 0 then return nul
  let some (a,b) := decodeBite bit.val | failure
  let .atom n _ := x | failure
  if a ≥ w ∨ b ≥ R.wordMod/2 ∨ b = 0 then failure
  else
    let count := if u.small ∧ b*2^a ≤ w then wordPieces a b n else pieces a b n
    ripLoop R mint u w a b n count nul

theorem rip_run (M : AtomLaws R mint) (own : Own R s rs)
    (width : R.wordMod = 2^w) (pos : 0 < b) (valid : a < w) (direct : b < R.wordMod/2)
    {k : Ref} (dec : decodeBite k.val = some (a,b)) (n j : Nat) :
    Returns R s (rip R mint ripCode w k (.atom n j)) (list ((items a b n).map Noun.atom)) rs := by
  by_cases z : n = 0
  · subst n
    exact ⟨nul,s,rfl,rfl,own.nul⟩
  have nz : (Ref.atom n j).val ≠ 0 := fun eq => z (Noun.atom.inj eq)
  simp only [rip,nz,ite_false,dec,Nat.not_le_of_lt valid,Nat.not_le_of_lt direct,
    Nat.ne_of_gt pos,or_self,word_count a n pos,ite_self]
  simpa [items] using rip_loop M width pos (a := a) (n := n) (Nat.le_refl _) own.nul (xs := []) rfl

theorem rip_correct {e ctx bit : Noun} {cor : Ref}
    (M : AtomLaws R mint) (width : R.wordMod = 2^w) (h : Nock.PackCtx e ctx)
    (bite : Bite bit a b) (pos : 0 < b) (valid : a < w) (direct : b < R.wordMod/2)
    (own : Own R s rs) (live : Live rs cor)
    (core : cor.val = Battery.rip ◃ (bit ◃ .atom n) ◃ e ◃ ctx) :
    ripCode.print = ripFile ∧
    Equivalent R s (binaryJet R (rip R mint ripCode w) cor) rs cor.val Battery.rip := by
  refine ⟨exact_rip,Entry.binaryJet_eq M.toLaws own live core _ ?_⟩
  intro k x _ _ vk vx
  obtain ⟨j,rfl⟩ := Entry.atom vx
  refine agree ?_ (rip_eval h bite pos n)
  have dec : decodeBite k.val = some (a,b) := by
    rw [vk]
    rcases bite with rfl | ⟨rfl,rfl⟩ <;> rfl
  exact rip_run M own width pos valid direct (k := k) dec n j

theorem rip_consume_correct {e ctx bit : Noun}
    (M : AtomLaws R mint) (width : R.wordMod = 2^w) (h : Nock.PackCtx e ctx)
    (bite : Bite bit a b) (pos : 0 < b) (valid : a < w) (direct : b < R.wordMod/2)
    {j : Nat} (own : Own R s (.atom a 0 :: .atom b 0 :: (.atom n j) :: rs)) :
    Equivalent R s (release3 R ripCode.da ripCode.db ripCode.dc
      (rip R mint ripCode w (.cell 0 (.atom a 0) (.atom b 0)) (.atom n j)) (.atom a 0) (.atom b 0) (.atom n j))
      rs (Battery.rip ◃ (bit ◃ .atom n) ◃ e ◃ ctx) Battery.rip := by
  exact agree (release3_ok R M.toLaws (rip_run M own width pos valid direct (k := .cell 0 (.atom a 0) (.atom b 0)) rfl n j))
    (rip_eval h bite pos n)

end Jets.Fragment.LayerC
