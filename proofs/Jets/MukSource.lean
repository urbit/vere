import Jets.MukNock
import Jets.RipSource

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

structure MukCode where
  pad : Bool
  copy : Bool
  free : Bool
  correctSeed : Bool
  current : Bool

def mukCode : MukCode := ⟨true, true, true, true, true⟩

def MukCode.print (u : MukCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n#include \"murmur3.h\"\n\n" ++
    ascii% "/* _muk(): murmur3 of the first [len_h] bytes of [key], which is taken\n" ++
    ascii% "**         to have zeros past its end.\n*/\nstatic u3_noun\n" ++
    ascii% "_muk(u3_atom sed, c3_h len_h, u3_atom key)\n{\n  c3_h  key_h = u3r_met(3, key);\n" ++
    ascii% "  c3_h  sed_h = " ++
    (if u.correctSeed then ascii% "u3r_half(0, sed)" else ascii% "u3r_half(1, sed)") ++
    ascii% ";\n  c3_o  loc_o = c3n;\n  c3_y* key_y = 0;\n  c3_h  out_h;\n\n" ++
    ascii% "  //  if we're hashing more bytes than we have, allocate and copy\n" ++
    ascii% "  //  to ensure trailing null bytes\n  //\n  if ( " ++
    (if u.pad then ascii% "len_h > key_h" else ascii% "len_h < key_h") ++
    ascii% " ) {\n    loc_o = c3y;\n    key_y = u3a_calloc(sizeof(c3_y), len_h);\n    " ++
    (if u.copy then ascii% "u3r_bytes(0, len_h, key_y, key);" else ascii% "") ++
    ascii% "\n  }\n  else if ( len_h > 0 ) {\n    //  XX assumes little-endian\n    //\n" ++
    ascii% "    key_y = ( c3y == u3a_is_cat(key) )\n            ? (c3_y*)&key\n" ++
    ascii% "            : (c3_y*)((u3a_atom*)u3a_to_ptr(key))->buf_w;\n  }\n\n" ++
    ascii% "  MurmurHash3_x86_32(key_y, len_h, sed_h, &out_h);\n\n  if ( c3y == loc_o ) {\n    " ++
    (if u.free then ascii% "u3a_free(key_y);" else ascii% "") ++
    ascii% "\n  }\n\n  return u3i_halfs(1, &out_h);\n}\n\n" ++
    ascii% "/* u3qc_muk(): +muk, from kelvin 136: the arm cuts its blocks and its\n" ++
    ascii% "**             tail out of the key, so any length will do, longer than\n" ++
    ascii% "**             the key or shorter.\n**\n**   XX: murmur3 only 32 bit lengths...\n*/\nu3_noun\n" ++
    ascii% "u3qc_muk(u3_atom sed,\n         u3_atom len,\n         u3_atom key)\n{\n" ++
    ascii% "  if ( len > u3a_direct_max_h ) {\n    return u3m_bail(c3__fail);\n  }\n  else {\n" ++
    ascii% "    return _muk(sed, (c3_h)len, key);\n  }\n}\n\n" ++
    ascii% "/* u3qc_muk_137(): +muk, to kelvin 137: the arm pads the key to [len]\n" ++
    ascii% "**                 bytes by subtracting its length, and indexes the\n" ++
    ascii% "**                 key's own 32-bit blocks. so it crashes on a key\n" ++
    ascii% "**                 longer than [len], and on a [len] that reaches a\n" ++
    ascii% "**                 block or more past the key.\n*/\nu3_noun\nu3qc_muk_137(u3_atom sed,\n" ++
    ascii% "             u3_atom len,\n             u3_atom key)\n{\n  if ( len > u3a_direct_max_h ) {\n" ++
    ascii% "    return u3m_bail(c3__fail);\n  }\n  else {\n    c3_h len_h = (c3_h)len;\n\n" ++
    ascii% "    if (  (u3r_met(3, key) > len_h)\n       || ((len_h >> 2) > u3r_met(5, key)) )\n    {\n" ++
    ascii% "      return u3m_bail(c3__exit);\n    }\n    return _muk(sed, len_h, key);\n  }\n}\n\n" ++
    ascii% "/* _muk_sam(): the sample of either.\n*/\nstatic void\n" ++
    ascii% "_muk_sam(u3_noun cor, u3_noun* sed, u3_noun* len, u3_noun* key)\n{\n" ++
    ascii% "  u3x_mean(cor, {u3x_sam_2, sed},\n                {u3x_sam_6, len},\n" ++
    ascii% "                {u3x_sam_7, key});\n\n  if (  (c3n == u3ud(*sed))\n     || (c3n == u3ud(*len))\n" ++
    ascii% "     || (c3n == u3ud(*key)) )\n  {\n    u3m_bail(c3__exit);\n  }\n}\n\nu3_noun\n" ++
    ascii% "u3wc_muk(u3_noun cor)\n{\n  u3_noun sed, len, key;\n\n  _muk_sam(cor, &sed, &len, &key);\n  " ++
    (if u.current then ascii% "return u3qc_muk(sed, len, key);" else ascii% "return u3qc_muk_137(sed, len, key);") ++
    ascii% "\n}\n\nu3_noun\nu3wc_muk_137(u3_noun cor)\n{\n  u3_noun sed, len, key;\n\n" ++
    ascii% "  _muk_sam(cor, &sed, &len, &key);\n  return u3qc_muk_137(sed, len, key);\n}\n"

def mukFile : Bytes := source% "c/muk.c"
set_option maxRecDepth 16000 in
theorem exact_muk : mukCode.print = mukFile := by rfl

theorem read_prefix (key len a i : Nat) (le : 2^a*i + 2^a ≤ 8*len) :
    key % scale 3 len / scale a i % scale a 1 = key / scale a i % scale a 1 := by
  rw [← Nat.mod_mul_right_div_self,← Nat.mod_mul_right_div_self key (scale a i)]
  have dvd : scale a i * scale a 1 ∣ scale 3 len := by
    unfold scale
    rw [← Nat.pow_add,Nat.mul_one]
    exact Nat.pow_dvd_pow _ le
  rw [Nat.mod_mod_of_dvd _ dvd]

private theorem rounds_prefix (key len v i : Nat) (le : i ≤ len/4) :
    rounds (wordAt (key % scale 3 len)) (len/4) i v =
    rounds (wordAt key) (len/4) i v := by
  induction i generalizing v with
  | zero => rfl
  | succ i ih =>
    have same : wordAt (key % scale 3 len) (len/4-(i+1)) = wordAt key (len/4-(i+1)) :=
      read_prefix key len 5 _ (by omega)
    rw [rounds,rounds,same,ih _ (by omega)]

private theorem tail_ext (scramble : Nat → Nat) (f g : Nat → Nat) (v r : Nat) (h : ∀ i, i < r → f i = g i) :
    tailBy scramble f v r = tailBy scramble g v r := by
  match r with
  | 0 => rfl
  | 1 => exact congrArg (fun a => v ^^^ scramble (0 ^^^ a)) (h 0 (by decide))
  | 2 =>
    have eq : ((0 ^^^ (f 1 * scale 0 8)) ^^^ f 0) = ((0 ^^^ (g 1 * scale 0 8)) ^^^ g 0) := by
      rw [h 0 (by decide),h 1 (by decide)]
    exact congrArg (fun x => v ^^^ scramble x) eq
  | 3 =>
    have eq : (((0 ^^^ (f 2 * scale 0 16)) ^^^ (f 1 * scale 0 8)) ^^^ f 0) =
        (((0 ^^^ (g 2 * scale 0 16)) ^^^ (g 1 * scale 0 8)) ^^^ g 0) := by
      rw [h 0 (by decide),h 1 (by decide),h 2 (by decide)]
    exact congrArg (fun x => v ^^^ scramble x) eq
  | _+4 => rfl

private theorem tail_prefix (key len v : Nat) :
    tail32 (byteAt (key % scale 3 len / scale 3 (4*(len/4)))) v (len &&& 3) =
    tail32 (byteAt (key / scale 3 (4*(len/4)))) v (len &&& 3) := by
  have same (i : Nat) (lt : i < len%4) :
      byteAt (key % scale 3 len / scale 3 (4*(len/4))) i =
      byteAt (key / scale 3 (4*(len/4))) i := by
    unfold byteAt
    rw [Nat.div_div_eq_div_mul,Nat.div_div_eq_div_mul,← scale_sum]
    exact read_prefix key len 3 _ (by omega)
  rw [show len &&& 3 = len%4 from Nat.and_two_pow_sub_one_eq_mod len 2]
  exact tail_ext scramble _ _ _ _ same

theorem murmur_prefix (s len key : Nat) :
    murmur (truncate32 s) len (key % scale 3 len) = murmur s len key := by
  have idem : truncate32 (truncate32 s) = truncate32 s := Nat.mod_mod _ _
  have eq : rounds (wordAt (key % scale 3 len)) (len/4) (len/4) (truncate32 (truncate32 s)) =
      rounds (wordAt key) (len/4) (len/4) (truncate32 s) := by
    rw [idem,rounds_prefix _ _ _ _ (Nat.le_refl _)]
  exact congrArg (fun x => avalanche (x ^^^ truncate32 len))
    ((congrArg (fun v => tail32 (byteAt (key % scale 3 len / scale 3 (4*(len/4)))) v (len &&& 3))
      eq).trans (tail_prefix key len _))

/-- Distinguish a null zero-length view, borrowed storage and an owned
    calloc buffer. A fresh buffer cannot be read until the copy completes. -/
inductive Buffer where
  | empty
  | view (cap data : Nat)
  | heap (cap : Nat) (data : Option Nat)

def Buffer.bytes (len : Nat) : Buffer → Option Nat
  | .empty => if len = 0 then some 0 else none
  | .view cap n | .heap cap (some n) => if len ≤ cap then some (n % scale 3 len) else none
  | .heap _ none => none

def Buffer.closed (localFree : Bool) : Buffer → Bool
  | .heap .. => localFree
  | _ => !localFree

abbrev MurmurFn := Nat → Nat → Nat → Nat

/-- Contract of the external library on an initialized little-endian
    byte span. The empty input permits a null pointer. -/
def MurmurLaw (lib : MurmurFn) : Prop :=
  ∀ s l k, s < scale 5 1 → k < scale 3 l → lib s l k = murmur s l k

def hashBuffer (u : MukCode) (lib : MurmurFn) (s len key : Nat) : Option Nat := do
  let cap := blocks 3 key
  let localBuf := if u.pad then decide (len > cap) else decide (len < cap)
  let buf := if localBuf then Buffer.heap len (if u.copy then some key else none)
    else if len > 0 then Buffer.view cap key else Buffer.empty
  let input ← buf.bytes len
  let seed := truncate32 (if u.correctSeed then s else s / scale 5 1)
  let output := lib seed len input
  guard (buf.closed (localBuf && u.free))
  pure output

theorem hash_buffer {lib : MurmurFn} (law : MurmurLaw lib) (s len key : Nat) :
    hashBuffer mukCode lib s len key = some (murmur s len key) := by
  have eq := (law (truncate32 s) len (key % scale 3 len) (Nat.mod_lt _ (Nat.two_pow_pos _))
    (Nat.mod_lt _ (Nat.two_pow_pos _))).trans (murmur_prefix s len key)
  by_cases gt : len > blocks 3 key
  · simp [hashBuffer,mukCode,gt,Buffer.bytes,Buffer.closed,guard,eq]
  have le := Nat.le_of_not_gt gt
  by_cases p : len > 0
  · simp [hashBuffer,mukCode,gt,p,le,Buffer.bytes,Buffer.closed,guard,eq]
  obtain rfl : len = 0 := by omega
  simp only [scale_zero,Nat.mod_one] at eq
  simp [hashBuffer,mukCode,Buffer.bytes,Buffer.closed,guard,eq]

def muk (u : MukCode) (lib : MurmurFn) (limit : Nat) : Worker H
  | .atom s _, .cell _ (.atom len _) (.atom key _) =>
    if len > limit ∨ (!u.current ∧ (blocks 3 key > len ∨ len/4 > blocks 5 key)) then failure
    else finalize mint (hashBuffer u lib s len key)
  | _, _ => failure

theorem muk_correct {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref}
    {e ctx : Noun} {seed len key limit : Nat} {lib : MurmurFn} {cor : Ref}
    (M : AtomLaws R mint) (h : MukCtx e ctx) (law : MurmurLaw lib) (fit : len ≤ limit)
    (own : Own R s rs) (live : Live rs cor)
    (core : cor.val = Battery.muk ◃ (.atom seed ◃ .atom len ◃ .atom key) ◃ e ◃ ctx) :
    mukCode.print = mukFile ∧
    Equivalent R s (binaryJet R (muk mint mukCode lib limit) cor) rs cor.val Battery.muk := by
  refine ⟨exact_muk,Entry.binaryJet_eq M.toLaws own live core _ ?_⟩
  intro x y _ _ vx vy
  obtain ⟨_,rfl⟩ := Entry.atom vx
  obtain ⟨_,_,_,rfl,vl,vk⟩ := Entry.asCell vy
  obtain ⟨_,rfl⟩ := Entry.atom vl
  obtain ⟨_,rfl⟩ := Entry.atom vk
  refine agree ?_ (muk_eval h seed len key)
  simp only [muk,Nat.not_lt_of_ge fit,show mukCode.current = true from rfl,Bool.not_true,
    Bool.false_eq_true,false_and,or_self,ite_false,hash_buffer law,finalize]
  exact M.finish own _

end Jets.Fragment.LayerC
