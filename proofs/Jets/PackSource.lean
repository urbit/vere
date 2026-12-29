import Jets.ChopSource
import Jets.Assembly

namespace Jets.Fragment.LayerC
open C Lists
variable {H : Type} (R : Runtime H) (mint : Mint H)

def fieldOffsets (pos size : Nat) : Index → Nat
  | .pos => pos
  | .explicitSize | .measuredSize => size
  | _ => 0

/-- The size loop rejects unsigned wrap. The second traversal checks each
    destination against both the initialized prefix and the first pass's bound. -/
def pack (w : Nat) (explicit empty check advance : Bool) (put : Chop) (k xs : Ref) : Op H Ref := do
  if empty && xs.val == 0 then return nul
  let .atom a _ ← R.read k | failure
  if a ≥ w then failure
  let mode := if explicit then Widths.given else Widths.measured a
  let len ← walkFields R mode (fun n item =>
    if check then countField R.wordMod n item else some ((n + item.1) % R.wordMod)) xs 0
  if len = 0 then return nul
  let s ← walkFields R mode (fun (s : Slab) item =>
    put.exec (fieldOffsets (if advance then s.used else 0) item.1) s a item.2) xs {cap := len}
  finalize mint s.finish

structure CanCode where
  check : Bool
  put : Chop
  advance : Bool

def canCode : CanCode := ⟨true, ⟨.zero,.explicitSize,.pos⟩, true⟩

def CanCode.print (u : CanCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n  u3_noun\n" ++
    ascii% "  u3qc_can(u3_atom a,\n           u3_noun b)\n  {\n" ++
    ascii% "    if ( !_(u3a_is_cat(a)) || (a >= u3a_word_bits) ) {\n      return u3m_bail(c3__fail);\n" ++
    ascii% "    }\n    else {\n      c3_g       a_g = a;\n      c3_w     tot_w = 0;\n      u3i_slab sab_u;\n\n" ++
    ascii% "      /* Measure and validate the slab required.\n      */\n      {\n        u3_noun cab = b;\n\n" ++
    ascii% "        while ( 1 ) {\n          u3_noun i_cab, pi_cab, qi_cab;\n\n          if ( 0 == cab ) {\n" ++
    ascii% "            break;\n          }\n          if ( c3n == u3du(cab) ) return u3m_bail(c3__fail);\n" ++
    ascii% "          i_cab = u3h(cab);\n          if ( c3n == u3du(i_cab) ) return u3m_bail(c3__fail);\n" ++
    ascii% "          pi_cab = u3h(i_cab);\n          qi_cab = u3t(i_cab);\n" ++
    ascii% "          if ( c3n == u3a_is_cat(pi_cab) ) return u3m_bail(c3__fail);\n" ++
    ascii% "          if ( c3n == u3ud(qi_cab) )  return u3m_bail(c3__fail);\n" ++
    ascii% "          if ( (tot_w + pi_cab) " ++
    (if u.check then ascii% "< tot_w" else ascii% "> tot_w") ++
    ascii% " ) return u3m_bail(c3__fail);\n\n          tot_w += pi_cab;\n          cab = u3t(cab);\n" ++
    ascii% "        }\n\n        if ( 0 == tot_w ) {\n          return 0;\n        }\n\n" ++
    ascii% "        u3i_slab_bare(&sab_u, a_g, tot_w);\n      }\n\n      /* Chop the list atoms in.\n" ++
    ascii% "      */\n      {\n        u3_noun cab = b;\n        c3_w    pos_w = 0;\n\n" ++
    ascii% "        while ( 0 != cab ) {\n          u3_noun i_cab = u3h(cab);\n" ++
    ascii% "          u3_atom pi_cab = u3h(i_cab);\n          u3_atom qi_cab = u3t(i_cab);\n\n" ++
    ascii% "          u3r_chop(a_g, " ++
    u.put.print ++
    ascii% ", sab_u.buf_w, qi_cab);\n          " ++
    (if u.advance then ascii% "pos_w += pi_cab" else ascii% "pos_w += 0") ++
    ascii% ";\n          cab = u3t(cab);\n        }\n      }\n\n      return u3i_slab_mint(&sab_u);\n    }\n" ++
    ascii% "  }\n  u3_noun\n  u3wc_can(u3_noun cor)\n  {\n    u3_noun a, b;\n\n    a = u3h(u3h(u3t(cor)));\n" ++
    ascii% "    b = u3t(u3h(u3t(cor)));\n\n    if ( (c3n == u3ud(a)) )\n    {\n" ++
    ascii% "      return u3m_bail(c3__fail);\n    } else {\n      return u3qc_can(a, b);\n    }\n  }\n\n"

def canFile : Bytes := source% "c/can.c"
set_option maxRecDepth 16000 in
theorem exact_can : canCode.print = canFile := by rfl

theorem can_correct {H : Type} {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref} {ctx e : Noun} {a w : Nat} {cor : Ref}
  (M : AtomLaws R mint) (h : Nock.PackCtx e ctx) (own : Own R s rs) (live : Live rs cor) (lt : a < w) (xs : List Jets.Field)
  (core : cor.val = Battery.can ◃ (Noun.atom a ◃ fields xs) ◃ e ◃ ctx)
  (direct : ∀ (f : Jets.Field), f ∈ xs → f.fst < R.wordMod / 2) (fit : total xs < R.wordMod) :
    canCode.print = canFile ∧
    Equivalent R s (two R (pack R mint w true false canCode.check canCode.advance canCode.put) cor) rs cor.val Battery.can := by
  refine ⟨exact_can, Entry.replace (Jets.Entry.can M h own live lt xs core direct fit) ?_⟩
  exact two_ok R M.toLaws own live core (assemble R mint w true)

structure RapCode where
  check : Bool
  put : Chop
  advance : Bool
  empty : Bool

def rapCode : RapCode := ⟨true, ⟨.zero,.measuredSize,.pos⟩, true, true⟩

def RapCode.print (u : RapCode) : Bytes :=
    ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n  u3_noun\n" ++
    ascii% "  u3qc_rap(u3_atom a,\n           u3_noun b)\n  {\n" ++
    ascii% "    if ( !_(u3a_is_cat(a)) || (a >= u3a_word_bits) ) {\n      return u3m_bail(c3__fail);\n" ++
    ascii% "    }\n    else {\n      c3_g       a_g = a;\n      c3_w     tot_w = 0;\n      u3i_slab sab_u;\n\n" ++
    ascii% "      /* Measure and validate the slab required.\n      */\n      {\n        u3_noun cab = b;\n\n" ++
    ascii% "        while ( 1 ) {\n          u3_noun h_cab;\n          c3_w    len_w;\n\n" ++
    ascii% "          if ( 0 == cab ) {\n            break;\n          }\n" ++
    ascii% "          else if ( c3n == u3du(cab) ) {\n            return u3m_bail(c3__exit);\n          }\n" ++
    ascii% "          else if ( c3n == u3ud(h_cab = u3h(cab)) ) {\n" ++
    ascii% "            return u3m_bail(c3__exit);\n          }\n" ++
    ascii% "          else if ( (tot_w + (len_w = u3r_met(a_g, h_cab))) " ++
    (if u.check then ascii% "< tot_w" else ascii% "> tot_w") ++
    ascii% " ) {\n            return u3m_bail(c3__fail);\n          }\n          tot_w += len_w;\n" ++
    ascii% "          cab = u3t(cab);\n        }\n\n        if ( 0 == tot_w ) {\n          return 0;\n" ++
    ascii% "        }\n\n        u3i_slab_bare(&sab_u, a_g, tot_w);\n      }\n\n" ++
    ascii% "      /* Chop the list atoms in.\n      */\n      {\n        u3_noun cab = b;\n" ++
    ascii% "        c3_w  pos_w = 0;\n\n        while ( 0 != cab ) {\n          u3_noun h_cab = u3h(cab);\n" ++
    ascii% "          c3_w    len_w = u3r_met(a_g, h_cab);\n\n          u3r_chop(a_g, " ++
    u.put.print ++
    ascii% ", sab_u.buf_w, h_cab);\n          " ++
    (if u.advance then ascii% "pos_w += len_w" else ascii% "pos_w += 0") ++
    ascii% ";\n          cab = u3t(cab);\n        }\n      }\n\n      return u3i_slab_mint(&sab_u);\n    }\n" ++
    ascii% "  }\n  u3_noun\n  u3wc_rap(u3_noun cor)\n  {\n    u3_noun a, b;\n\n    a = u3h(u3h(u3t(cor)));\n" ++
    ascii% "    b = u3t(u3h(u3t(cor)));\n\n    //  the formula reads the bloq only to place an item\n" ++
    ascii% "    //\n    if ( " ++
    (if u.empty then ascii% "u3_nul == b" else ascii% "0") ++
    ascii% " ) {\n      return 0;\n    }\n\n    if ( (c3n == u3ud(a)) )\n    {\n" ++
    ascii% "      return u3m_bail(c3__exit);\n    } else {\n      u3_noun pro;\n\n" ++
    ascii% "      pro = u3qc_rap(a, b);\n      return pro;\n    }\n  }\n\n"

def rapFile : Bytes := source% "c/rap.c"
set_option maxRecDepth 16000 in
theorem exact_rap : rapCode.print = rapFile := by rfl

theorem rap_correct {H : Type} {R : Runtime H} {mint : Mint H} {s : H} {rs : List Ref} {ctx e : Noun} {a w : Nat} {cor : Ref}
  (M : AtomLaws R mint) (h : Nock.PackCtx e ctx) (own : Own R s rs) (live : Live rs cor) (lt : a < w) (xs : List Nat)
  (core : cor.val = Battery.rap ◃ (Noun.atom a ◃ list (List.map Noun.atom xs)) ◃ e ◃ ctx)
  (fit : total (sized a xs) < R.wordMod) :
    rapCode.print = rapFile ∧
    Equivalent R s (two R (pack R mint w false rapCode.empty rapCode.check rapCode.advance rapCode.put) cor) rs cor.val Battery.rap := by
  refine ⟨exact_rap, Entry.replace (Jets.Entry.rap M h own live lt xs core fit) ?_⟩
  exact two_ok R M.toLaws own live core (assemble R mint w false)

end Jets.Fragment.LayerC
