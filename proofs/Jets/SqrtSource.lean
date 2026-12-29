import Jets.DivSource
import Jets.ChopSource
import Jets.Comparisons

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

structure SqtCode where
  round : Bool
  zero64 : Bool
  zero32 : Bool
  release : Bool

def sqtCode : SqtCode := ⟨true, true, true, true⟩

def SqtCode.print (u : SqtCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n" ++
    ascii% "#include \"jets/a/limbs.h\"\n\n\n" ++
    ascii% "  /* u3qc_sqt(): [a]'s integer square root and remainder, through\n" ++
    ascii% "  **             mpn_sqrtrem(): on [a]'s words in place at 64 bits, on\n" ++
    ascii% "  **             a copy of them as limbs at 32.\n  */\n  u3_noun\n  u3qc_sqt(u3_atom a)\n  {\n" ++
    ascii% "    const c3_w* buf_w;\n    c3_w        len_w;\n\n    if ( 0 == a ) {\n      return u3nc(0, 0);\n" ++
    ascii% "    }\n\n    buf_w = u3r_word_buffer(&a, &len_w);\n\n" ++
    ascii% "    //  the root fits in half of [a]'s words, rounded up; the remainder,\n" ++
    ascii% "    //  at most twice the root, in [a]'s\n    //\n    c3_w     s_len_w = (c3_w)(" ++
    (if u.round then ascii% "((c3_d)len_w + 1)" else ascii% "((c3_d)len_w)") ++
    ascii% " >> 1);\n    u3_atom  s, r;\n\n#ifdef VERE64\n    {\n      u3i_slab  s_u, r_u;\n" ++
    ascii% "      mp_size_t r_lim_i;\n\n      u3i_slab_bare(&s_u, u3a_word_bits_log, s_len_w);\n" ++
    ascii% "      u3i_slab_bare(&r_u, u3a_word_bits_log, len_w);\n\n" ++
    ascii% "      r_lim_i = mpn_sqrtrem((mp_limb_t*)s_u.buf_w, (mp_limb_t*)r_u.buf_w,\n" ++
    ascii% "                            (const mp_limb_t*)buf_w, len_w);\n\n" ++
    ascii% "      //  only the remainder's [r_lim_i] limbs are written\n      //\n" ++
    ascii% "      memset(r_u.buf_w + r_lim_i, 0,\n             (size_t)" ++
    (if u.zero64 then ascii% "(len_w - r_lim_i)" else ascii% "0") ++
    ascii% " * sizeof(c3_w));\n\n      s = u3i_slab_mint(&s_u);\n      r = u3i_slab_mint(&r_u);\n    }\n" ++
    ascii% "#else\n    {\n      //  limbs for [a], the root and the remainder, in one buffer\n      //\n" ++
    ascii% "      mp_size_t  a_lim_i = _cqa_limbs_size(len_w);\n" ++
    ascii% "      mp_size_t  s_lim_i = (a_lim_i + 1) >> 1;\n      mp_size_t  r_lim_i;\n" ++
    ascii% "      _cqa_limbs scr_u;\n" ++
    ascii% "      mp_limb_t* a_lim_l = _cqa_limbs_get(&scr_u, (c3_d)a_lim_i + s_lim_i\n" ++
    ascii% "                                                 + a_lim_i);\n" ++
    ascii% "      mp_limb_t* s_lim_l = a_lim_l + a_lim_i;\n      mp_limb_t* q_lim_l = s_lim_l + s_lim_i;\n" ++
    ascii% "\n      _cqa_limbs_load(a_lim_l, buf_w, len_w);\n\n" ++
    ascii% "      r_lim_i = mpn_sqrtrem(s_lim_l, q_lim_l, a_lim_l, a_lim_i);\n\n" ++
    ascii% "      //  only the remainder's [r_lim_i] limbs are written\n      //\n" ++
    ascii% "      memset(q_lim_l + r_lim_i, 0,\n             (size_t)" ++
    (if u.zero32 then ascii% "(a_lim_i - r_lim_i)" else ascii% "0") ++
    ascii% " * sizeof(mp_limb_t));\n\n      s = _cqa_limbs_mint(s_lim_l, s_len_w);\n" ++
    ascii% "      r = _cqa_limbs_mint(q_lim_l, len_w);\n\n      " ++
    (if u.release then ascii% "_cqa_limbs_put(&scr_u);" else ascii% "") ++
    ascii% "\n    }\n#endif\n\n    return u3nc(s, r);\n  }\n  u3_noun\n  u3wc_sqt(u3_noun cor)\n  {\n" ++
    ascii% "    u3_noun a;\n\n    if ( (u3_none == (a = u3r_at(u3x_sam, cor))) ||\n" ++
    ascii% "         (c3n == u3ud(a)) )\n    {\n      return u3m_bail(c3__exit);\n    } else {\n" ++
    ascii% "      return u3qc_sqt(a);\n    }\n  }\n\n"

def sqtFile : Bytes := source% "c/sqt.c"
set_option maxRecDepth 16000 in
theorem exact_sqt : sqtCode.print = sqtFile := by rfl

private def sqrtLoop := (Nock.slot 2037 Battery.sqt).getD 0

structure IsRoot (n k : Nat) : Prop where
  lo : k*k ≤ n
  hi : n < (k+1)*(k+1)

variable {e ctx : Noun} {n k : Nat}
set_option maxHeartbeats 2000000
private theorem sqrt_iter (h : Nock.PackCtx e ctx) (cmp : Nock.HasLte ctx)
    (root : IsRoot n k) (q r : Nat) (lo : r ≤ k) (hi : k < r + 2^(q+1)) :
    Nock.Eval (sqrtLoop ◃ (.atom q ◃ .atom r) ◃ Battery.sqt ◃ .atom n ◃ e ◃ ctx)
      sqrtLoop (.atom k ◃ .atom (k*k)) := by
  induction q generalizing r with
  | zero =>
    let t := r + 2^0
    have test := Nock.lte (t*t) n cmp.2
    unfold loobean at test
    refine .push (.push (.call (.axis rfl) h.mul.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) h.bex
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (Nock.bex h.mul e 0))))) (.axis rfl) rfl) rfl (Nock.add h.mul.2.2 r (2^0)))) (.push (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 t t))) ?_)
    refine .yes (.same (.axis rfl) .const) ?_
    by_cases ok : t*t ≤ n
    · have le : t ≤ k := Nat.le_of_not_gt fun gt =>
        Nat.not_le_of_lt root.hi (Nat.le_trans (Nat.mul_le_mul gt gt) ok)
      rw [ite_eq_left ok] at test
      refine .yes (.push (.call (.axis rfl) cmp.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (test))) ?_
      have eq : k = t := by unfold t at *; omega
      rw [eq]; exact .pair (.axis rfl) (.axis rfl)
    · have lt : k < t := Nat.lt_of_not_ge fun ge =>
        ok (Nat.le_trans (Nat.mul_le_mul ge ge) root.lo)
      rw [ite_eq_right ok] at test
      refine .no (.push (.call (.axis rfl) cmp.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (test))) ?_
      have eq : k = r := by unfold t at *; omega
      rw [eq]; exact .pair (.axis rfl) (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 r r)))
  | succ j ih =>
    let t := r + 2^(j+1)
    have test := Nock.lte (t*t) n cmp.2
    unfold loobean at test
    refine .push (.push (.call (.axis rfl) h.mul.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) h.bex
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (Nock.bex h.mul e (j+1)))))) (.axis rfl) rfl) rfl (Nock.add h.mul.2.2 r (2^(j+1))))) (.push (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 t t))) ?_)
    refine .no (.diff (.axis rfl) .const (by intro eq; cases eq)) ?_
    rw [Nat.pow_succ] at hi
    by_cases ok : t*t ≤ n
    · have le : t ≤ k := Nat.le_of_not_gt fun gt =>
        Nat.not_le_of_lt root.hi (Nat.le_trans (Nat.mul_le_mul gt gt) ok)
      rw [ite_eq_left ok] at test
      refine .yes (.push (.call (.axis rfl) cmp.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (test))) ?_
      exact .call (.set (.pair (.push (.call (.axis rfl) h.mul.2.2
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (Nock.dec j ctx))) (.axis rfl)) (.axis rfl) rfl) rfl (ih t le (by unfold t; omega))
    · have lt : k < t := Nat.lt_of_not_ge fun ge =>
        ok (Nat.le_trans (Nat.mul_le_mul ge ge) root.lo)
      rw [ite_eq_right ok] at test
      refine .no (.push (.call (.axis rfl) cmp.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (test))) ?_
      exact .call (.set (.push (.call (.axis rfl) h.mul.2.2
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (Nock.dec j ctx))) (.axis rfl) rfl) rfl (ih r lo lt)

theorem sqt_eval (h : Nock.PackCtx e ctx) (cmp : Nock.HasLte ctx)
    (arm : Nock.slot 10716 (e ◃ ctx) = some Battery.mkXeb) (root : IsRoot n k) (nz : n ≠ 0) :
    Nock.Eval (Battery.sqt ◃ .atom n ◃ e ◃ ctx) Battery.sqt
      (.atom k ◃ .atom (n-k*k)) := by
  have bits := Nock.xeb h.toShiftCtx h.right h.met n
  have bound := (blocks_le 0 n _).mp (Nat.le_refl _)
  simp only [scale,Nat.pow_zero,Nat.one_mul] at bound
  have pos : 0 < blocks 0 n := by simp [blocks,nz]
  generalize blocks 0 n = len at bits bound pos
  cases len with
  | zero => omega
  | succ j =>
    have hi : k < 0 + 2^(j/2+1) := by
      rw [Nat.zero_add]
      apply Nat.lt_of_not_ge
      intro ge
      have bad := Nat.le_trans (Nat.mul_le_mul ge ge) root.lo
      rw [← Nat.pow_add] at bad
      exact Nat.not_le_of_lt bound (Nat.le_trans (Nat.pow_le_pow_right (by decide) (by omega)) bad)
    exact .no (.diff .const (.axis rfl) (fun eq => nz (Noun.atom.inj eq.symm)))
      (.push (.pair (.push (.call (.axis rfl) h.div
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.push (.call (.axis rfl) h.mul.2.2
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.seq (.axis rfl) (.push (.call (.axis rfl) arm
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.axis rfl) (.axis rfl) rfl) rfl (bits)))) (.axis rfl) rfl) rfl (Nock.dec j ctx)))) (.seq (.axis rfl) .const)) (.axis rfl) rfl) rfl (Nock.div h.dvr j 2 (by decide)))) .const)
        (.push (.push .const (.call (.axis rfl) rfl (sqrt_iter h cmp root (j/2) 0 (by omega) hi)))
          (.pair (.axis rfl) (.push (.call (.axis rfl) h.dvr.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.sub h.mul.2.2 n (k*k) root.lo))))))

open Arith

/-- The runtime contract for mpn_sqrtrem includes the number of initialized
    remainder limbs. The unwritten suffix is the caller's responsibility. -/
abbrev SqrtRem := Nat → Nat → Nat × Nat × Nat

def SqrtLaw (g : SqrtRem) : Prop :=
  ∀ x len, 0 < len → x < L^len → L^(len-1) ≤ x →
    let (r,d,i) := g x len
    IsRoot x r ∧ d = x-r*r ∧ i ≤ len ∧ d < L^i

def sqrtBuffers (g : SqrtRem) (u : SqtCode) (lg n : Nat) : Option (Nat × Nat) := do
  let words := wordCount lg n
  let out := (words + (if u.round then 1 else 0))/2
  let len := if lg = 5 then (words+1)/2 else words
  let roots := (len+1)/2
  let x ← (if lg = 5 then do
      guard (scratch.usable (len+roots+len))
      scratch.load words n
    else some n)
  let (r,d,i) := g x len
  let zero := if lg = 5 then u.zero32 else u.zero64
  guard (i ≤ len ∧ i + (if zero then len-i else 0) = len)
  guard (r < base lg ^ out ∧ d < base lg ^ words)
  guard (if lg = 5 then u.release ∧ out ≤ 2*roots ∧ words ≤ 2*len else out = roots)
  pure (r,d)

theorem sqrt_buffers {lg : Nat} {g : SqrtRem} (G : SqrtLaw g) (arch : Arch lg)
    (fit : Fits lg n n) (nz : n ≠ 0) :
    ∃ k, IsRoot n k ∧ sqrtBuffers g sqtCode lg n = some (k,n-k*k) := by
  have law := G n (wordCount 6 n) (count_pos _ _) (bound 6 n)
    (normal (lg := 6) (Nat.pos_of_ne_zero nz))
  generalize eq : g n (wordCount 6 n) = res at law
  obtain ⟨r,d,i⟩ := res
  obtain ⟨root,rfl,le,_⟩ := law
  have init := Nat.add_sub_of_le le
  have small : r < base lg ^ ((wordCount lg n+1)/2) := by
    apply Nat.lt_of_not_ge
    intro ge
    have bad := Nat.le_trans (Nat.mul_le_mul ge ge) root.lo
    rw [← Nat.pow_add] at bad
    exact Nat.not_le_of_lt (bound lg n)
      (Nat.le_trans (Nat.pow_le_pow_right (Nat.two_pow_pos _) (by omega)) bad)
  have rem := Nat.lt_of_le_of_lt (Nat.sub_le n (r*r)) (bound lg n)
  refine ⟨r,root,?_⟩
  rcases arch with rfl | rfl
  · have space := usable fit (len := wordCount 6 n + (wordCount 6 n+1)/2 + wordCount 6 n)
      (by omega)
    have cap : wordCount 5 n ≤ 2*wordCount 6 n := by rw [← half]; omega
    have size : wordCount 6 n ≤ 2*((wordCount 6 n+1)/2) := by omega
    rw [half] at small
    simp [sqrtBuffers,sqtCode,half,space,load_ok,guard,eq,le,init,small,rem,cap,size]
  · simp [sqrtBuffers,sqtCode,guard,eq,le,init,small,rem]

def sqt (g : SqrtRem) (u : SqtCode) (lg : Nat) : Ref → Op H Ref
  | .atom 0 _ => R.u3nc nul nul
  | .atom x _ => do
    let some (r,d) := sqrtBuffers g u lg x | failure
    let a ← mint r
    let b ← mint d
    R.u3nc a b
  | _ => failure

theorem sqt_correct {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref}
    {lg : Nat} {g : SqrtRem} {cor : Ref} (M : AtomLaws R mint)
    (G : SqrtLaw g) (arch : Arch lg) (fit : Fits lg n n) (h : Nock.PackCtx e ctx)
    (cmp : Nock.HasLte ctx) (arm : Nock.slot 10716 (e ◃ ctx) = some Battery.mkXeb)
    (own : Own R s rs) (live : Live rs cor)
    (core : cor.val = Battery.sqt ◃ .atom n ◃ e ◃ ctx) :
    sqtCode.print = sqtFile ∧ scratch.print = limbsFile ∧
    Equivalent R s (unaryJet R (sqt R mint g sqtCode lg) cor) rs cor.val Battery.sqt := by
  refine ⟨exact_sqt,exact_limbs,Entry.unaryJet_eq M.toLaws own live core _ ?_⟩
  intro x _ vx
  obtain ⟨j,rfl⟩ := Entry.atom vx
  cases n with
  | zero =>
    obtain ⟨_,_,run,post⟩ := M.cons own.nul.nul
    exact agree (result := 0 ◃ 0) ⟨_,_,run,rfl,post⟩ (.yes (.same .const (.axis rfl)) .const)
  | succ n =>
    obtain ⟨r,root,run⟩ := sqrt_buffers G arch fit (by omega)
    obtain ⟨_,_,rr,vr,hr⟩ := M.finish own r
    obtain ⟨_,_,rd,vd,hd⟩ := M.finish hr (n+1-r*r)
    obtain ⟨_,_,cons,post⟩ := M.cons hd.swap
    exact agree ⟨_,_,by simp [sqt,run,StateT.run_bind,rr,rd,cons],
      by simp [Ref.val,vr,vd],post⟩ (sqt_eval h cmp arm root (by omega))

end Jets.Fragment.LayerC
