import Jets.RipSource

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

structure RepCode where
  flush : Bool
  advance : Bool
  stride : Bool
  da : Bool
  db : Bool
  dc : Bool

def repCode : RepCode := ⟨true, true, true, true, true, true⟩

def RepCode.print (u : RepCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/k.h\"\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n" ++
    ascii% "/*\n  Get the lowest `n` bits of a word `w` using a bitmask.\n*/\n#define TAKEBITS(n,w) \\\n" ++
    ascii% "  ((n)==u3a_word_bits) ? (w) :   \\\n  ((n)==0)  ? 0   :   \\\n  ((w) & (((c3_w)1 << (n)) - 1))\n" ++
    ascii% "\n/*\n  Divide, rounding up.\n*/\n#define DIVCEIL(x,y) \\\n  (x==0) ? 0 :       \\\n" ++
    ascii% "  1 + ((x - 1) / y);\n\nstatic u3_noun\n_bit_rep(u3_atom bits, u3_noun blox)\n{\n" ++
    ascii% "  if ( (c3n == u3a_is_cat(bits) || bits==0 || bits>(u3a_word_bits-1)) ) {\n" ++
    ascii% "    return u3m_bail(c3__fail);\n  }\n\n  //\n  //  Calculate input and output size.\n  //\n" ++
    ascii% "  c3_w num_blox_w = u3qb_lent(blox);\n" ++
    ascii% "  //  guard against 32-bit overflow of the bit count: num_blox_w * bits can\n" ++
    ascii% "  //  wrap, undersizing the slab before the FLUSH loop writes the full count.\n  //\n" ++
    ascii% "  c3_d bit_widt_d = (c3_d)num_blox_w * bits;\n  if ( bit_widt_d > 0xffffffffULL ) {\n" ++
    ascii% "    return u3m_bail(c3__fail);\n  }\n  c3_w bit_widt_w = (c3_w)bit_widt_d;\n\n" ++
    ascii% "  //  no blocks: nothing below would write the slab's one word\n  //\n  if ( !bit_widt_w ) {\n" ++
    ascii% "    return 0;\n  }\n\n  c3_w wor_widt_w = DIVCEIL(bit_widt_w, u3a_word_bits);\n" ++
    ascii% "  u3i_slab  sab_u;\n  u3i_slab_bare(&sab_u, u3a_word_bits_log, wor_widt_w);\n\n  //\n" ++
    ascii% "  //  Fill the atom buffer with bits from each block.\n  //\n" ++
    ascii% "  //  Bits are pushed into the `acc_w` register and flushed to the buffer\n  //  once full.\n" ++
    ascii% "  //\n  //  acc_w  register\n  //  use_w  number of register bits filled (used)\n" ++
    ascii% "  //  cur_w  next buffer word to flush into.\n  //\n  {\n" ++
    ascii% "    c3_w acc_w=0, use_w=0, *cur_w=sab_u.buf_w;\n\n" ++
    ascii% "#   define FLUSH() *cur_w++=acc_w; acc_w=use_w=0\n" ++
    ascii% "#   define SLICE(sz,off,val) TAKEBITS(sz, val) << off\n\n" ++
    ascii% "    for (c3_w i=0; i<num_blox_w; i++) {\n      u3_noun blok_h = u3h(blox);\n" ++
    ascii% "      blox = u3t(blox);\n\n      if ( c3n == u3a_is_cat(blok_h) ) {\n" ++
    ascii% "        return u3m_bail(c3__fail);\n      }\n\n      c3_w blok_w = blok_h;\n\n" ++
    ascii% "      for (c3_w rem_in_blok_w=bits; rem_in_blok_w;) {\n" ++
    ascii% "        c3_w rem_in_acc_w = u3a_word_bits - use_w;\n" ++
    ascii% "        if (rem_in_blok_w == rem_in_acc_w) {              //  EQ\n" ++
    ascii% "          acc_w |= SLICE(rem_in_blok_w, use_w, blok_w);\n          FLUSH();\n" ++
    ascii% "          rem_in_blok_w = 0;\n        }\n" ++
    ascii% "        else if (rem_in_blok_w < rem_in_acc_w) {          //  LT\n" ++
    ascii% "          acc_w |= SLICE(rem_in_blok_w, use_w, blok_w);\n          use_w += rem_in_blok_w;\n" ++
    ascii% "          rem_in_blok_w = 0;\n        }\n" ++
    ascii% "        else {                                            //  GT\n" ++
    ascii% "          acc_w |= SLICE(rem_in_acc_w, use_w, blok_w);\n" ++
    ascii% "          rem_in_blok_w -= rem_in_acc_w;\n          blok_w = blok_w >> rem_in_acc_w;\n" ++
    ascii% "          FLUSH();\n        }\n      }\n    }\n\n    //\n" ++
    ascii% "    //  If the last word isn't fully used, it will still need to be\n    //  flushed.\n    //\n" ++
    ascii% "    " ++
    (if u.flush then ascii% "if (use_w)" else ascii% "if (0)") ++
    ascii% " {\n      FLUSH();\n    }\n  }\n\n  return u3i_slab_mint(&sab_u);\n}\n\nstatic u3_noun\n" ++
    ascii% "_block_rep(u3_atom a,\n           u3_noun b)\n{\n" ++
    ascii% "  if ( !_(u3a_is_cat(a)) || (a >= u3a_word_bits) ) {\n    return u3m_bail(c3__fail);\n  }\n" ++
    ascii% "  else {\n    c3_g       a_g = a;\n    c3_w     tot_w = 0;\n    u3i_slab sab_u;\n\n" ++
    ascii% "    /* Measure and validate the slab required.\n    */\n    {\n      u3_noun cab = b;\n\n" ++
    ascii% "      while ( 1 ) {\n        u3_noun h_cab;\n        c3_w    len_w;\n\n" ++
    ascii% "        if ( 0 == cab ) {\n          break;\n        }\n        else if ( c3n == u3du(cab) ) {\n" ++
    ascii% "          return u3m_bail(c3__exit);\n        }\n" ++
    ascii% "        else if ( c3n == u3ud(h_cab = u3h(cab)) ) {\n          return u3m_bail(c3__exit);\n" ++
    ascii% "        }\n        else if ( (tot_w + (len_w = u3r_met(a_g, h_cab))) < tot_w ) {\n" ++
    ascii% "          return u3m_bail(c3__fail);\n        }\n        tot_w++;\n        cab = u3t(cab);\n" ++
    ascii% "      }\n\n      if ( 0 == tot_w ) {\n        return 0;\n      }\n\n" ++
    ascii% "      u3i_slab_bare(&sab_u, a_g, tot_w);\n    }\n\n    /* Chop the list atoms in.\n    */\n    {\n" ++
    ascii% "      u3_noun cab = b;\n      c3_w  pos_w = 0;\n\n      while ( 0 != cab ) {\n" ++
    ascii% "        u3_noun h_cab = u3h(cab);\n\n        u3r_chop(a_g, 0, 1, pos_w, sab_u.buf_w, h_cab);\n" ++
    ascii% "        " ++
    (if u.advance then ascii% "pos_w++;" else ascii% "") ++
    ascii% "\n        cab = u3t(cab);\n      }\n    }\n\n    return u3i_slab_mint(&sab_u);\n  }\n}\n\nu3_noun\n" ++
    ascii% "u3qc_rep(u3_atom a,\n         u3_atom b,\n         u3_noun c)\n{\n" ++
    ascii% "  if ( c3n == u3a_is_cat(a) ||\n       c3n == u3a_is_cat(b) ) {\n" ++
    ascii% "    return u3m_bail(c3__fail);\n  }\n\n  if ( 1 == b ) {\n    return _block_rep(a, c);\n  }\n\n" ++
    ascii% "  if ( 0 == a ) {\n    return _bit_rep(b, c);\n  }\n\n  c3_w  len_w = u3qb_lent(c);\n\n" ++
    ascii% "  if ( c3n == u3a_is_cat(len_w) ) {\n    return u3m_bail(c3__fail);\n  }\n\n" ++
    ascii% "  if (a >= u3a_word_bits) {\n    return u3m_bail(c3__fail);\n  }\n\n" ++
    ascii% "  //  the product's length in blocks must not wrap: the slab is sized by\n" ++
    ascii% "  //  it, and each chop below is placed by an offset within it\n  //\n  c3_w sep_w;\n\n" ++
    ascii% "  if ( __builtin_mul_overflow((c3_w)b, len_w, &sep_w) ) {\n    return u3m_bail(c3__fail);\n" ++
    ascii% "  }\n\n  u3i_slab sab_u;\n  u3i_slab_bare(&sab_u, a, sep_w);\n  c3_w    i_w = 0;\n  \n" ++
    ascii% "  while ( u3_nul != c ) {\n    u3_noun i_c = u3h(c);\n    if ( c3n == u3a_is_atom(i_c) ) {\n" ++
    ascii% "      return u3m_bail(c3__exit);\n    }\n    u3r_chop(a, 0, b, " ++
    (if u.stride then ascii% "b * i_w" else ascii% "i_w") ++
    ascii% ", sab_u.buf_w, i_c);\n    c = u3t(c);\n    i_w++;\n  }\n  \n  return u3i_slab_mint(&sab_u);\n}\n\n" ++
    ascii% "u3_noun\nu3wc_rep(u3_noun cor)\n{\n  u3_atom bloq, step;\n  u3_noun a, b;\n" ++
    ascii% "  u3x_mean(cor, {u3x_sam_2, &a},\n                {u3x_sam_3, &b});\n\n" ++
    ascii% "  //  the formula reads the bite only to place an item\n  //\n  if ( u3_nul == b ) {\n" ++
    ascii% "    return 0;\n  }\n\n  u3x_bite(a, &bloq, &step);\n\n  return u3qc_rep(bloq, step, b);\n}\n\n" ++
    ascii% "u3_noun\nu3kc_rep(u3_atom a,\n         u3_atom b,\n         u3_noun c)\n{\n" ++
    ascii% "  u3_noun res = u3qc_rep(a, b, c);\n  " ++
    (if u.da then ascii% "u3z(a);" else []) ++
    ascii% " " ++
    (if u.db then ascii% "u3z(b);" else []) ++
    ascii% " " ++
    (if u.dc then ascii% "u3z(c);" else []) ++
    ascii% "\n  return res;\n}\n"

def repFile : Bytes := source% "c/rep.c"
set_option maxRecDepth 16000 in
theorem exact_rep : repCode.print = repFile := by rfl

def fixed (a b : Nat) (xs : List Nat) := Jets.pack a (xs.map fun x => (b,x))

private def repLoop := Nock.body (match Battery.rep with
  | .cell _ (.cell _ (.cell _ (.cell _ f))) => f
  | _ => 0)

variable {e ctx bit : Noun} {a b : Nat}
set_option maxHeartbeats 1000000
private theorem rep_eval_loop (h : Nock.PackCtx e ctx) (bit : Noun) (a b : Nat)
    (xs : List Nat) (i : Nat) :
    Nock.Eval (repLoop ◃ .atom i ◃ (.atom a ◃ .atom b) ◃ Battery.rep ◃
      (bit ◃ list (xs.map Noun.atom)) ◃ e ◃ ctx) repLoop
      (.atom (fixed a b xs * scale a (b*i))) := by
  induction xs generalizing i with
  | nil =>
    simp only [fixed,List.map_nil,Jets.pack,Nat.zero_mul]
    exact .yes (.same .const (.axis rfl)) .const
  | cons x xs ih =>
    have eq : fixed a b (x::xs) * scale a (b*i) =
        fixed a b xs * scale a (b*(i+1)) + x % scale a b * scale a (b*i) := by
      rw [Nat.mul_succ,Nat.add_comm (b*i),scale_sum]
      simp [fixed,Jets.pack,Nat.add_mul,Nat.mul_assoc,Nat.add_comm]
    rw [eq]
    exact .no (.diff .const (.axis rfl) (by intro eq; cases eq))
      (.push (.call (.axis rfl) h.mul.2.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.call (.set (.axis rfl) (.set (.inc (.axis rfl)) (.axis rfl) rfl) rfl) rfl (ih (i+1)))) (.seq (.axis rfl) (.push (.call (.axis rfl) h.left
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.pair (.axis rfl) (.push (.call (.axis rfl) h.mul.1
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.mul h.mul.2 b i))))) (.seq (.axis rfl) (.push (.call (.axis rfl) h.low
      (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
      (.call (.set (.pair (.seq (.axis rfl) (.pair (.axis rfl) (.axis rfl))) (.axis rfl)) (.axis rfl) rfl) rfl (Nock.low h.toShiftCtx (a := a) (b := b) (.inl rfl) x))))) (.axis rfl) rfl) rfl (Nock.lsh h.toShiftCtx (a := a) (b := (b*i)) (.inl rfl) (x % scale a b)))))) (.axis rfl) rfl) rfl (Nock.add h.mul.2.2 (fixed a b xs * scale a (b*(i+1))) (x % scale a b * scale a (b*i)))))

theorem rep_eval (h : Nock.PackCtx e ctx) (bite : Bite bit a b) (xs : List Nat) :
    Nock.Eval (Battery.rep ◃ (bit ◃ list (xs.map Noun.atom)) ◃ e ◃ ctx)
      Battery.rep (.atom (fixed a b xs)) := by
  have step := rep_eval_loop h bit a b xs 0
  rw [Nat.mul_zero,scale_zero,Nat.mul_one] at step
  exact .push (Nock.bite bite _ _ _) (.push .const (.push .const (.call (.axis rfl) rfl step)))

def atoms : Noun → Option (List Nat)
  | .atom 0 => some []
  | .cell (.atom x) t => List.cons x <$> atoms t
  | _ => none

theorem atoms_list (xs : List Nat) : atoms (list (xs.map Noun.atom)) = some xs := by
  induction xs <;> simp_all [list,atoms]
  rfl

/-- A crossing field fills the accumulator, flushes it, then puts
    the high part at the start of the next word. The bit slab retains
    both the flushed prefix and the low bits in the current register. -/
def putField (w a b dst x : Nat) (s : Slab) : Option Slab := do
  let free := w - s.used%w
  if a = 0 ∧ b ≠ 1 ∧ free < b then
    let t ← s.chop a 0 free dst x
    t.chop a free (b-free) (dst+free) x
  else s.chop a 0 b dst x

theorem put_field (w a b x : Nat) (s : Slab) (room : s.used+b ≤ s.cap) :
    putField w a b s.used x s = s.chop a 0 b s.used x := by
  unfold putField
  dsimp only
  split
  · rename_i crossing
    let f := w - s.used%w
    have lt : f < b := crossing.2.2
    have one : s.used+f ≤ s.cap := by omega
    have two : s.used+f+(b-f) = s.used+b := by omega
    have value : x % scale a b = x % scale a f +
        scale a f * (x / scale a f % scale a (b-f)) := by
      rw [← Nat.mod_mul,← scale_sum,Nat.add_sub_of_le (Nat.le_of_lt lt)]
    unfold f at *
    simp [Slab.chop,scale_zero,one,two,room,value,scale_sum a s.used (w-s.used%w)]
    simp only [Nat.add_mul,Nat.add_assoc]
    ac_rfl
  · rfl

/-- Number of stores after full flushes and the optional partial flush. -/
def flushed (w n : Nat) := n/w + if n%w = 0 then 0 else 1

theorem flushed_ok {w n : Nat} (p : 0 < w) (nz : 0 < n) :
    flushed w n = 1 + (n-1)/w := by
  have eq := Nat.div_add_mod' n w
  have lt := Nat.mod_lt n p
  unfold flushed
  split
  · have big : 0 < n/w := by
      by_cases bad : n/w = 0
      · rw [bad,Nat.zero_mul,Nat.zero_add] at eq; omega
      · exact Nat.pos_of_ne_zero bad
    have prev := Nat.sub_mul (n/w) 1 w
    rw [Nat.one_mul] at prev
    have h : (n-1)/w = n/w-1 := by
      apply Nat.div_eq_of_lt_le
      · omega
      · rw [Nat.sub_add_cancel big]; omega
    omega
  · have h : (n-1)/w = n/w := by
      apply Nat.div_eq_of_lt_le
      · omega
      · rw [Nat.succ_mul]; omega
    omega

def storeFixed (u : RepCode) (w a b : Nat) : List Nat → Nat → Slab → Option Nat
  | [], _, s => s.finish
  | x::xs, i, s => do
    let dst := if b = 1 then (if u.advance then i else 0) else if u.stride then b*i else i
    let next ← putField w a b dst x s
    storeFixed u w a b xs (i+1) next

theorem store_fixed (w : Nat) (xs : List Nat) (i : Nat) (s : Slab)
    (pos : s.used = b*i) (room : s.used + b*xs.length = s.cap) :
    storeFixed repCode w a b xs i s = some (s.value + fixed a b xs * scale a s.used) := by
  induction xs generalizing s i with
  | nil => simp [fixed,Jets.pack,storeFixed,Slab.finish] at *; exact room
  | cons x xs ih =>
    simp only [List.length_cons,Nat.mul_succ] at room
    let t : Slab := ⟨s.cap,s.used+b,s.value+x%scale a b*scale a s.used⟩
    have dst : (if b = 1 then (if repCode.advance then i else 0)
        else if repCode.stride then b*i else i) = s.used := by
      split <;> simp_all [repCode]
    have step : s.chop a 0 b s.used x = some t := by
      simp [Slab.chop,scale_zero,t,show s.used+b ≤ s.cap by omega]
    rw [storeFixed,dst]; dsimp only; rw [put_field _ _ _ _ _ (by omega),step]
    change storeFixed repCode w a b xs (i+1) t = _
    rw [ih _ _ (by simp [t,Nat.mul_succ,pos]) (by simp [t];omega)]
    have sc : scale a (s.used+b) = scale a b * scale a s.used := by
      rw [Nat.add_comm,scale_sum]
    simp [t,sc,fixed,Jets.pack,Nat.add_mul,Nat.mul_assoc,Nat.add_assoc]

def repSpace (limit w a b : Nat) (xs : List Nat) : Bool :=
  decide (a < w ∧ b < limit/2 ∧ b*xs.length < limit) &&
  if b = 1 then xs.all (fun n => decide (xs.length + blocks a n ≤ limit))
  else if a = 0 then decide (0 < b ∧ b < w ∧ b*xs.length < 2^32) &&
    xs.all (fun n => decide (n < limit/2))
  else decide (xs.length < limit/2)

def rep (u : RepCode) (w : Nat) : Worker H := fun k x => do
  if x.val = 0 then return nul
  let some (a,b) := decodeBite k.val | failure
  let some xs := atoms x.val | failure
  if !repSpace R.wordMod w a b xs then failure
  if b ≠ 1 ∧ a = 0 ∧ b*xs.length % w ≠ 0 ∧ !u.flush then failure
  finalize mint (storeFixed u w a b xs 0 {cap := b*xs.length})

theorem rep_run {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref}
    {w : Nat} {xs : List Nat} (M : AtomLaws R mint) (own : Own R s rs)
    (fit : repSpace R.wordMod w a b xs) {k x : Ref} (dec : decodeBite k.val = some (a,b))
    (vx : x.val = list (xs.map Noun.atom)) :
    Returns R s (rep R mint repCode w k x) (.atom (fixed a b xs)) rs := by
  have fill := store_fixed w (a := a) (b := b) xs 0 {cap := b*xs.length}
    (by simp) (by simp)
  simp only [rep,vx,dec,atoms_list,fit,Bool.not_true,Bool.false_eq_true,ite_false,
    show repCode.flush = true from rfl,and_false,fill,scale_zero,Nat.mul_one,Nat.zero_add,finalize]
  cases xs with
  | nil => exact ⟨nul,s,rfl,rfl,own.nul⟩
  | cons x xs => exact M.finish own _

theorem rep_correct {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref}
    {w : Nat} {cor : Ref} {xs : List Nat} (M : AtomLaws R mint) (h : Nock.PackCtx e ctx)
    (bite : Bite bit a b) (fit : repSpace R.wordMod w a b xs)
    (own : Own R s rs) (live : Live rs cor)
    (core : cor.val = Battery.rep ◃ (bit ◃ list (xs.map Noun.atom)) ◃ e ◃ ctx) :
    repCode.print = repFile ∧
    Equivalent R s (binaryJet R (rep R mint repCode w) cor) rs cor.val Battery.rep := by
  refine ⟨exact_rep,Entry.binaryJet_eq M.toLaws own live core _ ?_⟩
  intro k x _ _ vk vx
  refine agree ?_ (rep_eval h bite xs)
  have dec : decodeBite k.val = some (a,b) := by
    rw [vk]
    rcases bite with rfl | ⟨rfl,rfl⟩ <;> rfl
  exact rep_run M own fit (k := k) dec vx

theorem rep_consume_correct {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref}
    {w : Nat} {xs : List Nat} (M : AtomLaws R mint) (h : Nock.PackCtx e ctx)
    (bite : Bite bit a b) (fit : repSpace R.wordMod w a b xs)
    {x : Ref} (vx : x.val = list (xs.map Noun.atom))
    (own : Own R s (.atom a 0 :: .atom b 0 :: x :: rs)) :
    Equivalent R s (release3 R repCode.da repCode.db repCode.dc
      (rep R mint repCode w (.cell 0 (.atom a 0) (.atom b 0)) x) (.atom a 0) (.atom b 0) x)
      rs (Battery.rep ◃ (bit ◃ list (xs.map Noun.atom)) ◃ e ◃ ctx) Battery.rep := by
  exact agree (release3_ok R M.toLaws (rep_run M own fit (k := .cell 0 (.atom a 0) (.atom b 0)) rfl vx))
    (rep_eval h bite xs)

end Jets.Fragment.LayerC
