import Jets.ScalarSource
import Jets.Slices

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

/-- A typed u3r_chop statement. Source and destination are independent
    block offsets. The slab requires consecutive initialized spans. -/
inductive Index where
  | zero | step | len | rest | left | right | width | pos | explicitSize | measuredSize

def Index.print : Index → Bytes
  | .zero => ascii% "0"
  | .step => ascii% "b_w"
  | .len => ascii% "len_w"
  | .rest => ascii% "(len_w - b_w)"
  | .left => ascii% "lew_w"
  | .right => ascii% "ler_w"
  | .width => ascii% "c_w"
  | .pos => ascii% "pos_w"
  | .explicitSize => ascii% "pi_cab"
  | .measuredSize => ascii% "len_w"

structure Chop where
  src : Index
  count : Index
  dst : Index

def Chop.print (c : Chop) :=
  c.src.print ++ ascii% ", " ++ c.count.print ++ ascii% ", " ++ c.dst.print

def Chop.exec (c : Chop) (env : Index → Nat) (s : Slab) (a n : Nat) :=
  s.chop a (env c.src) (env c.count) (env c.dst) n

def offsets (b len : Nat) : Index → Nat
  | .zero => 0
  | .step | .left => b
  | .rest => len-b
  | _ => len

def single (c : Chop) (env : Index → Nat) (a width n : Nat) : Option Nat := do
  let s ← c.exec env {cap := width} a n
  s.finish

def shifted (w : Nat) (f : Nat → Nat → Nat → Ref → Op H Ref) (cor : Ref) : Op H Ref := do
  let (bit,x) ← u3x_cell R (← sample R cor)
  let some (a,b) := decodeBite (← R.read bit).val | failure
  let .atom n _ ← R.read x | failure
  if a ≥ w then failure else f a b n x

def release3 (r1 r2 r3 : Bool) (op : Op H Ref) (a b c : Ref) : Op H Ref := do
  let d ← op
  if r1 then R.u3z a
  if r2 then R.u3z b
  if r3 then R.u3z c
  pure d

theorem release3_ok {s : H} {rs : List Ref} {a b c : Ref} {op : Op H Ref} {v : Noun}
    (M : Laws R) (h : Returns R s op v (a :: b :: c :: rs)) :
    Returns R s (release3 R true true true op a b c) v rs := by
  simpa [release3,bind_assoc] using C.consume M (C.consume M (C.consume M h))

structure LshCode where
  zero : Chop
  put : Chop
  loseA : Bool
  loseB : Bool
  loseC : Bool

def lshCode : LshCode := ⟨⟨.zero, .step, .zero⟩, ⟨.zero, .len, .step⟩, true, true, true⟩

def LshCode.print (u : LshCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n" ++
    ascii% "u3_noun\nu3qc_lsh(u3_atom a,\n         u3_atom b,\n         u3_atom c)\n{\n" ++
    ascii% "  if ( !_(u3a_is_cat(a)) || (a >= u3a_word_bits) ) {\n    return u3m_bail(c3__fail);\n  }\n" ++
    ascii% "  else if ( !_(u3a_is_cat(b)) ) {\n    return u3m_bail(c3__fail);\n  }\n  else {\n" ++
    ascii% "    c3_g a_g   = a;\n    c3_w b_w   = b;\n    c3_w len_w = u3r_met(a_g, c);\n\n" ++
    ascii% "    if ( 0 == len_w ) {\n      return 0;\n    }\n    else if ( (b_w + len_w) < len_w ) {\n" ++
    ascii% "      return u3m_bail(c3__exit);\n    }\n    else {\n      u3i_slab sab_u;\n" ++
    ascii% "      u3i_slab_bare(&sab_u, a_g, (b_w + len_w));\n\n" ++
    ascii% "      //  zeros below [c]: a chop from 0 sets its span to zero\n      //\n      u3r_chop(a_g, " ++
    u.zero.print ++
    ascii% ", sab_u.buf_w, 0);\n      u3r_chop(a_g, " ++
    u.put.print ++
    ascii% ", sab_u.buf_w, c);\n\n      return u3i_slab_mint(&sab_u);\n    }\n  }\n}\n\nu3_noun\n" ++
    ascii% "u3wc_lsh(u3_noun cor)\n{\n  u3_atom bloq, step;\n  u3_noun a, b;\n" ++
    ascii% "  u3x_mean(cor, {u3x_sam_2, &a},\n                {u3x_sam_3, &b});\n" ++
    ascii% "  u3x_bite(a, &bloq, &step);\n\n  return u3qc_lsh(bloq, step, u3x_atom(b));\n}\n\nu3_noun\n" ++
    ascii% "u3kc_lsh(u3_noun a,\n         u3_noun b,\n         u3_noun c)\n{\n" ++
    ascii% "  u3_noun d = u3qc_lsh(a, b, c);\n\n  " ++
    (if u.loseA then ascii% "u3z(a);" else []) ++
    ascii% " " ++
    (if u.loseB then ascii% "u3z(b);" else []) ++
    ascii% " " ++
    (if u.loseC then ascii% "u3z(c);" else []) ++
    ascii% "\n  return d;\n}\n"

def lshFile : Bytes := source% "c/lsh.c"
set_option maxRecDepth 16000 in
theorem exact_lsh : lshCode.print = lshFile := by rfl

def left (u : LshCode) (a b n : Nat) (_ : Ref) : Op H Ref :=
  let len := blocks a n
  if b ≥ R.wordMod/2 then failure
  else if len = 0 then pure nul
  else if b + len ≥ R.wordMod then failure
  else finalize mint (do
    let s ← u.zero.exec (offsets b len) {cap := b+len} a 0
    let s ← u.put.exec (offsets b len) s a n
    s.finish)

theorem lsh_correct {H : Type} {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref} {ctx e bit : Noun} {a b n w : Nat}
  {cor : Ref} (M : AtomLaws R mint) (h : Nock.ShiftCtx e ctx) (own : Own R s rs) (live : Live rs cor)
  (bite : Bite bit a b) (valid : a < w) (core : cor.val = Battery.lsh ◃ (bit ◃ Noun.atom n) ◃ e ◃ ctx)
  (direct : b < R.wordMod / 2) (fit : b + blocks a n < R.wordMod) :
    lshCode.print = lshFile ∧
    Equivalent R s (shifted R w (left R mint lshCode) cor) rs cor.val Battery.lsh := by
  exact ⟨exact_lsh,Jets.Entry.lsh M h own live bite valid core direct fit⟩

structure RshCode where
  put : Chop
  loseA : Bool
  loseB : Bool
  loseC : Bool

def rshCode : RshCode := ⟨⟨.step, .rest, .zero⟩, true, true, true⟩

def RshCode.print (u : RshCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n" ++
    ascii% "u3_noun\nu3qc_rsh(u3_atom a,\n         u3_atom b,\n         u3_atom c)\n{\n" ++
    ascii% "  if ( !_(u3a_is_cat(a)) || (a >= u3a_word_bits) ) {\n    return u3m_bail(c3__fail);\n  }\n" ++
    ascii% "  else {\n    c3_g a_g   = a;\n    c3_w len_w = u3r_met(a_g, c);\n    c3_w b_w;\n\n" ++
    ascii% "    //  .len_w fits a word (or u3r_met() bailed): a step that doesn't\n" ++
    ascii% "    //  shifts all of .c out. a step that does need not be direct\n    //\n" ++
    ascii% "    if ( !_(u3r_safe_word(b, &b_w)) || (b_w >= len_w) ) {\n      return 0;\n    }\n    else {\n" ++
    ascii% "      u3i_slab sab_u;\n      u3i_slab_bare(&sab_u, a_g, (len_w - b_w));\n\n      u3r_chop(a_g, " ++
    u.put.print ++
    ascii% ", sab_u.buf_w, c);\n\n      return u3i_slab_mint(&sab_u);\n    }\n  }\n}\n\nu3_noun\n" ++
    ascii% "u3wc_rsh(u3_noun cor)\n{\n  u3_atom bloq, step;\n  u3_noun a, b;\n" ++
    ascii% "  u3x_mean(cor, {u3x_sam_2, &a},\n                {u3x_sam_3, &b});\n" ++
    ascii% "  u3x_bite(a, &bloq, &step);\n\n  return u3qc_rsh(bloq, step, u3x_atom(b));\n}\n\nu3_noun\n" ++
    ascii% "u3kc_rsh(u3_noun a,\n         u3_noun b,\n         u3_noun c)\n{\n" ++
    ascii% "  u3_noun d = u3qc_rsh(a, b, c);\n\n  " ++
    (if u.loseA then ascii% "u3z(a);" else []) ++
    ascii% " " ++
    (if u.loseB then ascii% "u3z(b);" else []) ++
    ascii% " " ++
    (if u.loseC then ascii% "u3z(c);" else []) ++
    ascii% "\n  return d;\n}\n"

def rshFile : Bytes := source% "c/rsh.c"
set_option maxRecDepth 16000 in
theorem exact_rsh : rshCode.print = rshFile := by rfl

def right (u : RshCode) (a b n : Nat) (_ : Ref) : Op H Ref :=
  let len := blocks a n
  if b ≥ R.wordMod ∨ b ≥ len then pure nul
  else finalize mint (single u.put (offsets b len) a (len-b) n)

theorem rsh_correct {H : Type} {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref} {ctx e bit : Noun} {a b n w : Nat}
  {cor : Ref} (M : AtomLaws R mint) (h : Nock.ShiftCtx e ctx) (own : Own R s rs) (live : Live rs cor)
  (bite : Bite bit a b) (valid : a < w) (core : cor.val = Battery.rsh ◃ (bit ◃ Noun.atom n) ◃ e ◃ ctx)
  (fit : blocks a n < R.wordMod) :
    rshCode.print = rshFile ∧
    Equivalent R s (shifted R w (right R mint rshCode) cor) rs cor.val Battery.rsh := by
  exact ⟨exact_rsh,Jets.Entry.rsh M h own live bite valid core fit⟩

structure EndCode where
  share : Bool
  put : Chop

def endCode : EndCode := ⟨true, ⟨.zero, .step, .zero⟩⟩

def EndCode.print (u : EndCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\nu3_noun\n" ++
    ascii% "u3qc_end(u3_atom a,\n         u3_atom b,\n         u3_atom c)\n{\n" ++
    ascii% "  if ( !_(u3a_is_cat(a)) || (a >= u3a_word_bits) ) {\n    return u3m_bail(c3__fail);\n  }\n" ++
    ascii% "  else {\n    c3_g a_g   = a;\n    c3_w len_w = u3r_met(a_g, c);\n    c3_w b_w;\n\n" ++
    ascii% "    //  .len_w fits a word (or u3r_met() bailed): a step that doesn't\n" ++
    ascii% "    //  runs past the end of .c. a step that does need not be direct\n    //\n" ++
    ascii% "    if ( !_(u3r_safe_word(b, &b_w)) || (b_w >= len_w) ) {\n      return " ++
    (gainText u.share (ascii% "c")) ++
    ascii% ";\n    }\n    else if ( 0 == b_w ) {\n      return 0;\n    }\n    else {\n      u3i_slab sab_u;\n" ++
    ascii% "      u3i_slab_bare(&sab_u, a_g, b_w);\n\n      u3r_chop(a_g, " ++
    u.put.print ++
    ascii% ", sab_u.buf_w, c);\n\n      return u3i_slab_mint(&sab_u);\n    }\n  }\n}\n\nu3_noun\n" ++
    ascii% "u3wc_end(u3_noun cor)\n{\n  u3_atom bloq, step;\n  u3_noun a, b;\n" ++
    ascii% "  u3x_mean(cor, {u3x_sam_2, &a},\n                {u3x_sam_3, &b});\n" ++
    ascii% "  u3x_bite(a, &bloq, &step);\n\n  return u3qc_end(bloq, step, u3x_atom(b));\n}\n"

def endFile : Bytes := source% "c/end.c"
set_option maxRecDepth 16000 in
theorem exact_end : endCode.print = endFile := by rfl

def low (u : EndCode) (a b n : Nat) (x : Ref) : Op H Ref :=
  let len := blocks a n
  if b ≥ R.wordMod ∨ b ≥ len then retainIf R u.share x
  else if b = 0 then pure nul
  else finalize mint (single u.put (offsets b len) a b n)

theorem end_correct {H : Type} {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref} {ctx e bit : Noun} {a b n w : Nat}
  {cor : Ref} (M : AtomLaws R mint) (h : Nock.ShiftCtx e ctx) (own : Own R s rs) (live : Live rs cor)
  (bite : Bite bit a b) (valid : a < w) (core : cor.val = Battery.low ◃ (bit ◃ Noun.atom n) ◃ e ◃ ctx)
  (fit : blocks a n < R.wordMod) :
    endCode.print = endFile ∧
    Equivalent R s (shifted R w (low R mint endCode) cor) rs cor.val Battery.low := by
  exact ⟨exact_end,Jets.Entry.low M h own live bite valid core fit⟩

structure CutCode where
  share : Bool
  put : Chop
  clamp : Bool

def cutCode : CutCode := ⟨true, ⟨.step, .width, .zero⟩, true⟩

def CutCode.print (u : CutCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n  u3_noun\n" ++
    ascii% "  u3qc_cut(u3_atom a,\n           u3_atom b,\n           u3_atom c,\n           u3_atom d)\n  {\n" ++
    ascii% "    c3_w b_w, c_w;\n    if ( !_(u3a_is_cat(a)) || (a >= u3a_word_bits) ) {\n" ++
    ascii% "      return u3m_bail(c3__fail);\n    }\n\n    {\n      c3_g a_g   = a;\n" ++
    ascii% "      c3_w len_w = u3r_met(a_g, d);\n\n" ++
    ascii% "      //  .len_w always fits a word: an offset that doesn't starts past\n" ++
    ascii% "      //  the end of .d, and a width that doesn't runs past it\n      //\n" ++
    ascii% "      if ( !_(u3r_safe_word(b, &b_w)) || (b_w >= len_w) ) {\n        return 0;\n      }\n" ++
    ascii% "      //  .b_w < .len_w here, so this can't wrap like .b_w + .c_w\n      //\n" ++
    ascii% "      if ( !_(u3r_safe_word(c, &c_w)) || (c_w > len_w - b_w) ) {\n        " ++
    (if u.clamp then ascii% "c_w = len_w - b_w" else ascii% "c_w = len_w") ++
    ascii% ";\n      }\n      if ( 0 == c_w ) {\n        return 0;\n      }\n" ++
    ascii% "      if ( (b_w == 0) && (c_w == len_w) ) {\n        return " ++
    (gainText u.share (ascii% "d")) ++
    ascii% ";\n      }\n      else {\n        u3i_slab sab_u;\n        u3i_slab_bare(&sab_u, a_g, c_w);\n\n" ++
    ascii% "        u3r_chop(a_g, " ++
    u.put.print ++
    ascii% ", sab_u.buf_w, d);\n\n        return u3i_slab_mint(&sab_u);\n      }\n    }\n  }\n  u3_noun\n" ++
    ascii% "  u3wc_cut(u3_noun cor)\n  {\n    u3_noun a, b, c, d;\n\n    a = u3h(u3h(u3t(cor)));\n" ++
    ascii% "    b = u3h(u3h(u3t(u3h(u3t(cor)))));\n    c = u3t(u3h(u3t(u3h(u3t(cor)))));\n" ++
    ascii% "    d = u3t(u3t(u3h(u3t(cor))));\n\n    if ( (c3n == u3ud(a)) ||\n         (c3n == u3ud(b)) ||\n" ++
    ascii% "         (c3n == u3ud(c)) ||\n         (c3n == u3ud(d)) )\n    {\n" ++
    ascii% "      return u3m_bail(c3__exit);\n    } else {\n      return u3qc_cut(a, b, c, d);\n    }\n  }\n\n"

def cutFile : Bytes := source% "c/cut.c"
set_option maxRecDepth 16000 in
theorem exact_cut : cutCode.print = cutFile := by rfl

def cut (u : CutCode) (w : Nat) (k tail : Ref) : Op H Ref := do
  let (a,p,x) ← readTriple R k tail
  let (y,z) ← u3x_cell R p
  let .atom b _ ← R.read y | failure
  let .atom c _ ← R.read z | failure
  let .atom n _ ← R.read x | failure
  if a ≥ w then failure else
    let len := blocks a n
    if b ≥ R.wordMod ∨ b ≥ len then pure nul else
      let width := if c ≥ R.wordMod ∨ c > len-b then (if u.clamp then len-b else len) else c
      if width = 0 then pure nul
      else if b = 0 ∧ width = len then retainIf R u.share x
      else finalize mint (single u.put (offsets b width) a width n)

theorem cut_correct {H : Type} {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref} {ctx e : Noun} {a b c n w : Nat}
  {cor : Ref} (M : AtomLaws R mint) (h : Nock.PackCtx e ctx) (own : Own R s rs) (live : Live rs cor) (valid : a < w)
  (core : cor.val = Battery.cut ◃ (Noun.atom a ◃ (Noun.atom b ◃ Noun.atom c) ◃ Noun.atom n) ◃ e ◃ ctx)
  (fit : blocks a n < R.wordMod) :
    cutCode.print = cutFile ∧
    Equivalent R s (two R (cut R mint cutCode w) cor) rs cor.val Battery.cut := by
  refine ⟨exact_cut, Entry.replace (Jets.Entry.cut M h own live valid core fit) ?_⟩
  exact two_ok R M.toLaws own live core _

structure CatCode where
  first : Chop
  second : Chop

def catCode : CatCode := ⟨⟨.zero, .left, .zero⟩, ⟨.zero, .right, .left⟩⟩

def CatCode.print (u : CatCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n  u3_noun\n" ++
    ascii% "  u3qc_cat(u3_atom a,\n           u3_atom b,\n           u3_atom c)\n  {\n" ++
    ascii% "    if ( !_(u3a_is_cat(a)) || (a >= u3a_word_bits) ) {\n      return u3m_bail(c3__fail);\n" ++
    ascii% "    }\n    else {\n      c3_g   a_g = a;\n      c3_w   lew_w = u3r_met(a_g, b);\n" ++
    ascii% "      c3_w   ler_w = u3r_met(a_g, c);\n      c3_w   all_w;\n\n" ++
    ascii% "      //  the length must not wrap: the slab is sized by it, and [c]\n" ++
    ascii% "      //  is written at [lew_w]\n      //\n" ++
    ascii% "      if ( __builtin_add_overflow(lew_w, ler_w, &all_w) ) {\n" ++
    ascii% "        return u3m_bail(c3__fail);\n      }\n\n      if ( 0 == all_w ) {\n        return 0;\n" ++
    ascii% "      }\n      else {\n        u3i_slab sab_u;\n        u3i_slab_bare(&sab_u, a_g, all_w);\n\n" ++
    ascii% "        u3r_chop(a_g, " ++
    u.first.print ++
    ascii% ", sab_u.buf_w, b);\n        u3r_chop(a_g, " ++
    u.second.print ++
    ascii% ", sab_u.buf_w, c);\n\n        return u3i_slab_mint(&sab_u);\n      }\n    }\n  }\n\n  u3_noun\n" ++
    ascii% "  u3wc_cat(u3_noun cor)\n  {\n    u3_noun a, b, c;\n\n    a = u3h(u3h(u3t(cor)));\n" ++
    ascii% "    b = u3h(u3t(u3h(u3t(cor))));\n    c = u3t(u3t(u3h(u3t(cor))));\n\n" ++
    ascii% "    if ( (c3n == u3ud(a)) ||\n         (c3n == u3ud(b)) ||\n         (c3n == u3ud(c)) )\n    {\n" ++
    ascii% "      return u3m_bail(c3__exit);\n    } else {\n      return u3qc_cat(a, b, c);\n    }\n  }\n\n"

def catFile : Bytes := source% "c/cat.c"
set_option maxRecDepth 16000 in
theorem exact_cat : catCode.print = catFile := by rfl

def cat (u : CatCode) (w : Nat) (k tail : Ref) : Op H Ref := do
  let (a,x,y) ← readTriple R k tail
  let .atom b _ ← R.read x | failure
  let .atom c _ ← R.read y | failure
  let i := blocks a b
  let j := blocks a c
  if a ≥ w ∨ i+j ≥ R.wordMod then failure
  else if i+j = 0 then pure nul
  else finalize mint (do
    let s ← u.first.exec (offsets i j) {cap := i+j} a b
    let s ← u.second.exec (offsets i j) s a c
    s.finish)

theorem cat_eq (w : Nat) : cat R mint catCode w = u3wc_catBody R mint w := by
  funext k tail
  simp [cat,catCode,Chop.exec,offsets,u3wc_catBody,fillSlab,sized,Slab.chop]
  rfl

theorem cat_correct {H : Type} {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref} {ctx e : Noun} {a b c w : Nat}
  {cor : Ref} (M : AtomLaws R mint) (h : Nock.PackCtx e ctx) (own : Own R s rs) (live : Live rs cor) (valid : a < w)
  (core : cor.val = Battery.cat ◃ (Noun.atom a ◃ Noun.atom b ◃ Noun.atom c) ◃ e ◃ ctx)
  (fit : blocks a b + blocks a c < R.wordMod) :
    catCode.print = catFile ∧
    Equivalent R s (two R (cat R mint catCode w) cor) rs cor.val Battery.cat := by
  refine ⟨exact_cat, Entry.replace (Jets.Entry.cat M h own live valid core fit) ?_⟩
  rw [cat_eq]
  exact two_ok R M.toLaws own live core _

variable {R mint} {s : H} {rs : List Ref} {a b n j i : Nat} {ctx e bit : Noun}
  (M : AtomLaws R mint) (h : Nock.ShiftCtx e ctx) (bt : Bite bit a b)
include M h bt

theorem lsh_owned_correct (own : Own R s (.atom a 0 :: .atom b 0 :: .atom n i :: rs))
    (w : Nat) (valid : a < w) (direct : b < R.wordMod/2) (fit : b + blocks a n < R.wordMod) :
    lshCode.print = lshFile ∧
    Equivalent R s (release3 R lshCode.loseA lshCode.loseB lshCode.loseC
      (if a < w then left R mint lshCode a b n (.atom n i) else failure)
      (.atom a 0) (.atom b 0) (.atom n i)) rs
      (Battery.lsh ◃ (bit ◃ .atom n) ◃ e ◃ ctx) Battery.lsh := by
  rw [ite_eq_left valid]
  refine ⟨exact_lsh,agree (release3_ok R M.toLaws ?_) (Nock.lsh h bt n)⟩
  change Returns R s (u3qc_lsh R mint a b n (.atom n i)) _ _
  by_cases zero : n = 0
  · subst n
    exact ⟨nul,s,by simp [u3qc_lsh,blocks,Nat.not_le_of_lt direct],by simp [Ref.val,nul],own.nul⟩
  have nz : blocks a n ≠ 0 := by simp [blocks,zero]
  simp only [u3qc_lsh,Nat.not_le_of_lt direct,Nat.not_le_of_lt fit,nz,ite_false,left_ok,finalize]
  exact M.finish own _

theorem rsh_owned_correct (own : Own R s (.atom a 0 :: .atom b j :: .atom n i :: rs))
    (w : Nat) (valid : a < w) (fit : blocks a n < R.wordMod) :
    rshCode.print = rshFile ∧
    Equivalent R s (release3 R rshCode.loseA rshCode.loseB rshCode.loseC
      (if a < w then right R mint rshCode a b n (.atom n i) else failure)
      (.atom a 0) (.atom b j) (.atom n i)) rs
      (Battery.rsh ◃ (bit ◃ .atom n) ◃ e ◃ ctx) Battery.rsh := by
  rw [ite_eq_left valid]
  refine ⟨exact_rsh,agree (release3_ok R M.toLaws ?_) (Nock.rsh h bt n)⟩
  change Returns R s (u3qc_rsh R mint a b n (.atom n i)) _ _
  by_cases ge : blocks a n ≤ b
  · rw [Nat.div_eq_of_lt ((blocks_le _ _ _).mp ge)]
    exact ⟨nul,s,by simp [u3qc_rsh,ge],rfl,own.nul⟩
  simp [u3qc_rsh,show ¬ b ≥ R.wordMod by omega,ge,right_ok a b n (by omega),finalize]
  exact M.finish own _

end Jets.Fragment.LayerC
