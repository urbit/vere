import Jets.SortExec

namespace Jets.Fragment
open Workspace

private def retained (gain : Bool) (v : Bytes) : Bytes :=
  if gain then ascii% "u3k(" ++ v ++ ascii% ")" else v

private def argText (a : Arg) : Bytes :=
  retained a.retain (match a.item with
    | .current => ascii% "arr_u[i_w]"
    | .pivot => ascii% "pivot")

private def sideText : Side → Bytes
  | .left => ascii% "lef"
  | .right => ascii% "rit"

private def writeText (s : Side) : Bytes :=
  ascii% "      " ++ sideText s ++ ascii% "_u[" ++ sideText s ++ ascii% "_w++] = arr_u[i_w];\n"

private def destText : Offset → Bytes
  | .start => ascii% "arr_u,             "
  | .afterLeft => ascii% "arr_u + lef_w + 1, "

private def copyText (c : Copy) : Bytes :=
  ascii% "  memcpy(" ++ destText c.pos ++ sideText c.src ++ ascii% "_u, " ++
  sideText c.count ++ ascii% "_w * sizeof(u3_noun));\n"

private def callText (s : Slice) : Bytes :=
  ascii% "  _quicksort(" ++ destText s.pos ++ sideText s.count ++
  ascii% "_w, lef_u, rit_u, sit_u);\n"

private def quickText (u : Partition) : Bytes :=
  ascii% "static void\n_quicksort(u3_noun* restrict arr_u,\n    c3_w len_w,\n" ++
  ascii% "    u3_noun* restrict lef_u,\n    u3_noun* restrict rit_u,\n    u3j_site* sit_u)\n{\n" ++
  ascii% "  if ( len_w <= 1 ) return;\n  u3_noun pivot = arr_u[0];\n" ++
  ascii% "  c3_w lef_w = 0, rit_w = 0;\n  for (c3_w i_w = 1; i_w < len_w; i_w++)\n  {\n" ++
  ascii% "    u3_noun sam = u3nc(" ++ argText u.head ++ ascii% ", " ++ argText u.tail ++
  ascii% ");\n    c3_o hoz_o = u3x_loob(u3j_gate_slam(sit_u, sam));\n" ++
  ascii% "    if ( _(hoz_o) )\n    {\n" ++ writeText u.yes ++
  ascii% "    }\n    else\n    {\n" ++ writeText u.no ++ ascii% "    }\n  }\n\n" ++
  ascii% "  arr_u[" ++ sideText u.store ++ ascii% "_w] = pivot;\n" ++
  copyText u.copy1 ++ copyText u.copy2 ++ ascii% "\n" ++
  callText u.call1 ++ callText u.call2 ++ ascii% "}\n\n"

private def ptrText : Ptr → Bytes
  | .arr => ascii% "arr_u"
  | .lef => ascii% "lef_u"
  | .rit => ascii% "rit_u"

private def allocText (u : Allocation) : Bytes :=
  ascii% "  u3_noun* arr_u = u3a_malloc(sizeof(u3_noun) * len_w" ++
  (if u.triple then ascii% " * 3" else []) ++ ascii% ");\n  u3_noun* lef_u = " ++
  ptrText u.leftBase ++ ascii% " + len_w;\n  u3_noun* rit_u = " ++
  ptrText u.rightBase ++ ascii% " + len_w;\n"

private def freeText : Option Ptr → Bytes
  | some p => ascii% "  u3a_free(" ++ ptrText p ++ ascii% ");\n"
  | none => []

private def projText : Field → Bytes
  | .hed => ascii% "u3h"
  | .tel => ascii% "u3t"

private def fieldText : Field → Bytes
  | .hed => ascii% "cel_u->hed"
  | .tel => ascii% "cel_u->tel"

private def bodyText (u : SortUnit) : Bytes :=
  ascii% "//  RETAINS list, transfers product\n//\nstatic u3_noun\n" ++
  ascii% "_sort(u3j_site* sit_u, u3_noun list)\n{\n  if (u3_nul == list) return u3_nul;\n\n" ++
  ascii% "  c3_w len_w = 1;\n  {\n    u3_noun t = " ++ projText u.start ++
  ascii% "(list);\n    while (u3_nul != t)\n    {\n      ++len_w; t = " ++
  projText u.advance ++ ascii% "(t);\n    }\n  }\n\n  if (1 == len_w) return " ++
  retained u.singletonGain (ascii% "list") ++ ascii% ";\n" ++ allocText u.block ++
  ascii% "  for (c3_w i_w = 0; i_w < len_w; i_w++)\n  {\n" ++
  ascii% "    //  inlined u3r_cell without any checks\n" ++
  ascii% "    //  since the list was already validated and measured\n    //\n" ++
  ascii% "    u3a_cell* cel_u = u3a_to_ptr(list);\n    arr_u[i_w] = " ++
  retained u.gain (fieldText u.element) ++ ascii% ";\n    list = " ++ fieldText u.next ++
  ascii% ";\n  }\n\n  _quicksort(arr_u, len_w, lef_u, rit_u, sit_u);\n\n" ++
  ascii% "  u3_noun pro = u3_nul;\n  for (c3_w i_w = len_w; i_w--;)\n  {\n    pro = u3nc(" ++
  (if u.prepend then ascii% "arr_u[i_w], pro" else ascii% "pro, arr_u[i_w]") ++
  ascii% ");\n  }\n  \n" ++ freeText u.block.release ++ ascii% "\n  return pro;\n}\n\n"

def renderSort (u : SortUnit) : Bytes :=
  ascii% "/// @file\n\n#include \"jets/q.h\"\n#include \"jets/w.h\"\n\n#include \"noun.h\"\n\n\n" ++
  ascii% "//  c3_w must be able to represent all possible list lengths\n//\n" ++
  ascii% "static_assert( (c3_w_max > u3a_cells),\n               \"length precision\" );\n\n" ++
  ascii% "static_assert(\n  (u3a_cells < (SIZE_MAX / (3 * sizeof(u3_noun)))),\n" ++
  ascii% "  \"allocation size overflow\"\n);\n\n" ++ quickText u.split ++ bodyText u ++
  ascii% "u3_noun\nu3qb_sort(u3_noun a,\n          u3_noun b)\n{\n  u3_noun  pro;\n  u3j_site sit_u;\n\n" ++
  ascii% "  //  the formula reads the gate only to compare two items\n  //\n" ++
  ascii% "  if ( (u3_nul == a) || (u3_nul == u3t(a)) ) {\n    return " ++
  u.fast.print none ++ ascii% ";\n  }\n\n  u3j_gate_prep(&sit_u, " ++ u.prepare.print none ++
  ascii% ");\n  pro = _sort(&sit_u, " ++ u.argument.print ++ ascii% ");\n" ++
  (if u.lose then ascii% "  u3j_gate_lose(&sit_u);\n" else []) ++
  ascii% "  return pro;\n}\n\nu3_noun\nu3wb_sort(u3_noun cor)\n{\n  u3_noun a, b;\n\n" ++
  u.wrapper.print .sort (ascii% "  ") ++ ascii% "}\n"

def sortSource : Bytes := source% "b/sort.c"

set_option maxRecDepth 16000 in
theorem exact_sort : renderSort sortUnit = sortSource := by rfl

variable {H : Type} {R : Runtime H} {slam : C.Slam H} {s : H} {rs : List Ref}
  {a b cor : Ref} {xs : List Noun} {p : CompareGate} {abi : Raw.Layout} {ctx : Noun}
  (M : Laws R)
include M

theorem sort_correct (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
    (input : a.val = list xs) (spec : SortCalls R slam b xs p)
    (word : xs.length < R.wordMod) (size : Raw.Fits abi xs.length) (h : Nock.HasSort ctx) :
    renderSort sortUnit = sortSource ∧
    Equivalent R s (runSort R slam abi sortUnit (xs.length+1) a b) rs
      (Battery.sort ◃ (list xs ◃ b.val) ◃ ctx) Battery.sort := by
  rw [sort_eq R slam size.1]
  exact ⟨exact_sort, Jets.sort M own ha hb input spec word size h⟩

theorem sort_entry_correct (own : Own R s rs) (live : Live rs cor)
    (args : Entry.Arguments cor a b) (input : a.val = list xs)
    (core : cor.val = Battery.sort ◃ (list xs ◃ b.val) ◃ ctx)
    (spec : SortCalls R slam b xs p) (word : xs.length < R.wordMod)
    (size : Raw.Fits abi xs.length) (h : Nock.HasSort ctx) :
    renderSort sortUnit = sortSource ∧
    Equivalent R s (entrySort R slam abi sortUnit (xs.length+1) cor) rs cor.val Battery.sort := by
  rw [sort_entry_eq R slam size.1]
  exact ⟨exact_sort, Entry.sort M own live args input core spec word size h⟩

end Jets.Fragment
