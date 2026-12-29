import Jets.ChopSource
import Jets.PackNock

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

structure SewCode where
  keep : Bool
  wide : Bool
  pos : Bool
  tail : Bool

def sewCode : SewCode := ⟨true, true, true, true⟩

def SewCode.print (u : SewCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nu3_weak\n" ++
    ascii% "u3qc_sew(u3_atom a,\n         u3_atom b,\n         u3_atom c,\n         u3_atom d,\n" ++
    ascii% "         u3_atom e\n        )\n{\n  c3_w b_w, c_w, end_w;\n  if (0 == c) return " ++
    (gainText u.keep (ascii% "e")) ++
    ascii% ";\n  if ( !_(u3r_safe_word(b, &b_w)) ||\n       !_(u3r_safe_word(c, &c_w)) ) {\n" ++
    ascii% "    return u3_none;\n  }\n" ++
    ascii% "  //  the end of the span must not wrap: the slab is sized by it, and\n" ++
    ascii% "  //  the span is written at [b_w]\n  //\n  if ( __builtin_add_overflow(b_w, c_w, &end_w) ) {\n" ++
    ascii% "    return u3_none;\n  }\n  if ( !_(u3a_is_cat(a)) || (a >= u3a_word_bits) ) {\n" ++
    ascii% "    return u3m_bail(c3__fail);\n  }\n\n  c3_g a_g = a;\n  c3_w len_e_w = u3r_met(a_g, e);\n" ++
    ascii% "  u3i_slab sab_u;\n  c3_w* src_w;\n  c3_w len_src_w;\n  if ( _(u3a_is_cat(e)) ) {\n" ++
    ascii% "    len_src_w = e ? 1 : 0;\n    src_w = &e;\n  }\n  else {\n" ++
    ascii% "    u3a_atom* src_u = u3a_to_ptr(e);\n    len_src_w = src_u->len_w;\n" ++
    ascii% "    src_w = src_u->buf_w;\n  }\n  u3i_slab_bare(&sab_u, a_g, " ++
    (if u.wide then ascii% "c3_max(len_e_w, end_w)" else ascii% "end_w") ++
    ascii% ");\n  u3r_chop_words(a_g, 0, b_w, 0, sab_u.buf_w, len_src_w, src_w);\n  u3r_chop(a_g, " ++
    (if u.pos then ascii% "0, c_w, b_w" else ascii% "0, c_w, 0") ++
    ascii% ", sab_u.buf_w, d);\n  if (" ++
    (if u.tail then ascii% "len_e_w > end_w" else ascii% "0") ++
    ascii% ") {\n    u3r_chop_words(a_g,\n             end_w,\n             len_e_w - end_w,\n" ++
    ascii% "             end_w,\n             sab_u.buf_w,\n             len_src_w,\n             src_w);\n" ++
    ascii% "  }\n  return u3i_slab_mint(&sab_u);\n}\n\nu3_weak\nu3wc_sew(u3_noun cor)\n{\n" ++
    ascii% "  u3_noun a, b, c, d, e;\n  a = u3h(u3h(u3t(cor)));\n  b = u3h(u3h(u3t(u3h(u3t(cor)))));\n" ++
    ascii% "  c = u3h(u3t(u3h(u3t(u3h(u3t(cor))))));\n  d = u3t(u3t(u3h(u3t(u3h(u3t(cor))))));\n" ++
    ascii% "  e = u3t(u3t(u3h(u3t(cor))));\n\n  if ( (c3n == u3ud(a)) ||\n       (c3n == u3ud(b)) ||\n" ++
    ascii% "       (c3n == u3ud(c)) ||\n       (c3n == u3ud(d)) ||\n       (c3n == u3ud(e)) )\n  {\n" ++
    ascii% "    return u3m_bail(c3__fail);\n  } else {\n    return u3qc_sew(a, b, c, d, e);\n  }\n}\n"

def sewFile : Bytes := source% "c/sew.c"
set_option maxRecDepth 16000 in
theorem exact_sew : sewCode.print = sewFile := by rfl

def splice (a b c d n : Nat) :=
  Jets.pack a [(b,n),(c,d)] + n / scale a (b+c) * scale a (b+c)

def sewSample (a b c d n : Nat) : Noun :=
  .atom a ◃ (.atom b ◃ .atom c ◃ .atom d) ◃ .atom n

theorem sew_eval {e ctx : Noun} (h : Nock.PackCtx e ctx)
    (arm : Nock.slot 42879 (e ◃ ctx) = some Battery.mkCan) (a b c d n : Nat) :
    Nock.Eval (Battery.sew ◃ sewSample a b c d n ◃ e ◃ ctx) Battery.sew
      (.atom (splice a b c d n)) :=
  (.push (.call (.axis rfl) h.mul.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.push (.call (.axis rfl) arm
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.pair (.seq (.axis rfl) (.pair (.axis rfl) (.axis rfl))) (.pair (.seq (.axis rfl) (.pair (.axis rfl) (.axis rfl))) (.seq (.axis rfl) .const)))) (.axis rfl) rfl) rfl (Nock.can h a [(b,n),(c,d)])))) (.seq (.axis rfl) (.push (.pair (.axis rfl) (.push (.call (.axis rfl) h.mul.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.add h.mul.2.2 b c)))) (.push (.call (.axis rfl) h.left
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.seq (.axis rfl) (.push (.call (.axis rfl) h.right
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.rsh h.toShiftCtx (a := a) (b := (b+c)) (.inl rfl) n))))) (.axis rfl) rfl) rfl (Nock.lsh h.toShiftCtx (a := a) (b := (b+c)) (.inl rfl) (n / scale a (b+c)))))))) (.axis rfl) rfl) rfl (Nock.add h.mul.2.2 (Jets.pack a [(b,n),(c,d)]) (n / scale a (b+c) * scale a (b+c)))))

def spliceBuf (u : SewCode) (a b c d n : Nat) : Option Nat := do
  let len := blocks a n
  let last := b+c
  let s : Slab := {cap := if u.wide then max len last else last}
  let s ← s.chop a 0 b 0 n
  let s ← s.chop a 0 c (if u.pos then b else 0) d
  if u.tail ∧ len > last then
    let s ← s.chop a last (len-last) last n
    s.finish
  else s.finish

theorem splice_ok (a b c d n : Nat) :
    spliceBuf sewCode a b c d n = some (splice a b c d n) := by
  by_cases lt : b+c < blocks a n
  · have bound : n / scale a (b+c) < scale a (blocks a n - (b+c)) := by
      rw [Nat.div_lt_iff_lt_mul (by unfold scale; exact Nat.two_pow_pos _)]
      unfold scale
      rw [← Nat.pow_add,← Nat.mul_add,Nat.sub_add_cancel (Nat.le_of_lt lt)]
      exact (blocks_le a n _).mp (Nat.le_refl _)
    simp [spliceBuf,sewCode,Slab.chop,Slab.finish,scale_zero,splice,Jets.pack,
      Nat.max_eq_left (Nat.le_of_lt lt),lt,Nat.le_of_lt lt,show b ≤ blocks a n by omega,
      Nat.add_sub_of_le (Nat.le_of_lt lt),Nat.mod_eq_of_lt bound]
  · have le := Nat.le_of_not_lt lt
    simp [spliceBuf,sewCode,Slab.chop,Slab.finish,scale_zero,splice,Jets.pack,
      Nat.max_eq_right le,lt,Nat.div_eq_of_lt ((blocks_le a n _).mp le)]

def sew (u : SewCode) (w : Nat) : Worker H
  | .atom a _, .cell _ (.cell _ (.atom b _) (.cell _ (.atom c _) (.atom d _))) (.atom n i) =>
    if c = 0 then retainIf R u.keep (.atom n i)
    else if b+c ≥ R.wordMod ∨ a ≥ w then failure
    else finalize mint (spliceBuf u a b c d n)
  | _, _ => failure

theorem sew_correct {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref}
    {e ctx : Noun} {a b c d n w : Nat} {cor : Ref}
    (M : AtomLaws R mint) (h : Nock.PackCtx e ctx)
    (arm : Nock.slot 42879 (e ◃ ctx) = some Battery.mkCan)
    (own : Own R s rs) (live : Live rs cor) (valid : a < w) (fit : b+c < R.wordMod)
    (core : cor.val = Battery.sew ◃ (Noun.atom a ◃ (.atom b ◃ .atom c ◃ .atom d) ◃ .atom n) ◃ e ◃ ctx) :
    sewCode.print = sewFile ∧
    Equivalent R s (two R (sew R mint sewCode w) cor) rs cor.val Battery.sew := by
  refine ⟨exact_sew,Entry.replace
    (Entry.binaryJet_eq M.toLaws own live core _ ?_) (two_ok R M.toLaws own live core _)⟩
  intro x y _ hy vx vy
  obtain ⟨_,rfl⟩ := Entry.atom vx
  obtain ⟨_,_,_,rfl,v,vn⟩ := Entry.asCell vy
  obtain ⟨_,_,_,rfl,vb,v⟩ := Entry.asCell v
  obtain ⟨_,_,_,rfl,vc,vd⟩ := Entry.asCell v
  obtain ⟨_,rfl⟩ := Entry.atom vb
  obtain ⟨_,rfl⟩ := Entry.atom vc
  obtain ⟨_,rfl⟩ := Entry.atom vd
  obtain ⟨_,rfl⟩ := Entry.atom vn
  refine agree ?_ (sew_eval h arm a b c d n)
  by_cases z : c = 0
  · subst c
    have eq : splice a b 0 d n = n := by
      simp [splice,Jets.pack,scale_zero,Nat.mod_one,Nat.mul_comm (n / scale a b),Nat.mod_add_div]
    rw [eq]
    obtain ⟨_,run,post⟩ := M.gain own hy.tail
    exact ⟨_,_,run,rfl,post⟩
  simp only [sew,z,ite_false,Nat.not_le_of_lt valid,Nat.not_le_of_lt fit,or_self,splice_ok,finalize]
  exact M.finish own _

end Jets.Fragment.LayerC
