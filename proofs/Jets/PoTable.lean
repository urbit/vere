import Jets.SourceBytes
import Jets.Batteries

namespace Jets.Fragment.LayerC.Po
open Lean Elab Term

-- Pack each ASCII line little endian with a sentinel byte. Splitting
-- retains the final empty line, so this also checks the final newline.
private def encode (s : String) : Nat :=
  s.toUTF8.data.toList.foldr (fun x acc => x.toNat + 256*acc) 1

elab "row% " s:str : term => do
  return toExpr (encode (s.getString.map fun c => if c = '~' then Char.ofNat 0 else c))

elab "poFile%" : term => do
  let some dir := (System.FilePath.mk (← getFileName)).parent | throwError "missing directory"
  let data ← IO.FS.readBinFile (dir / ".." / ".." / "pkg/noun/jets/c/po.c")
  let some src := String.fromUTF8? data | throwError "invalid source"
  return toExpr ((src.splitOn "\n").map encode)

def atom : Noun → Nat
  | .atom n => n
  | _ => 0

def prefixTable := atom Battery.sis
def suffixTable := atom Battery.dex

def syllable (table i : Nat) := table / 2^(24*i) % 2^24

-- Decimal case labels and quoted byte literals fill the tilde holes.
def decimal (i : Nat) := if i < 10 then 48+i else if i < 100 then
    48+i/10 + 256*(48+i%10)
  else 48+i/100 + 256*(48+i/10%10) + 65536*(48+i%10)

def first (c : Nat) :=
  row% "    case '~': switch (two) {" + 256^10*(c)

def second (c : Nat) :=
  row% "      case '~': switch (three)  {" + 256^12*(c)

def third (c i : Nat) :=
  if i < 10 then row% "        case '~': return u3nc(0, ~);" + 256^14*(c) + 256^33*(decimal i)
  else if i < 100 then row% "        case '~': return u3nc(0, ~~);" + 256^14*(c) + 256^33*(decimal i)
  else row% "        case '~': return u3nc(0, ~~~);" + 256^14*(c) + 256^33*(decimal i)

def emit (a b c i : Nat) :=
  if i < 10 then row% "    case ~: *a = '~'; *b = '~'; *c = '~'; break;" + 256^9*(decimal i) + 256^18*(a) + 256^28*(b) + 256^38*(c)
  else if i < 100 then row% "    case ~~: *a = '~'; *b = '~'; *c = '~'; break;" + 256^9*(decimal i) + 256^19*(a) + 256^29*(b) + 256^39*(c)
  else row% "    case ~~~: *a = '~'; *b = '~'; *c = '~'; break;" + 256^9*(decimal i) + 256^20*(a) + 256^30*(b) + 256^40*(c)

def pre : List (List (List Nat)) := [
  [[238, 107, 92, 183, 172], [56, 106, 144, 2, 60, 182], [45, 244, 188, 171, 98]],
  [[181, 117, 37, 234, 66, 23, 61, 215, 105], [179, 57, 193, 49, 217, 11, 129, 116], [146, 102, 233, 18, 24, 187, 47, 236, 0]],
  [[120, 206, 152, 214, 158, 195], [8, 138, 194, 90, 255, 169, 226], [247, 20, 27, 91, 213, 50, 46, 221]],
  [[209, 174, 145, 203, 41, 156, 198, 170, 218, 176], [7, 190, 200], [197, 223, 26, 32, 22, 180]],
  [[161, 34, 235, 205, 232, 240, 225, 128, 134, 252], [39, 21, 111, 178, 9, 5, 36], [69, 186, 166, 135, 63, 25, 48]],
  [[191, 103, 110, 130, 1, 202, 253], [157, 62, 199, 212, 79, 254, 31, 126, 196], [148, 19, 162, 67, 122, 208, 93, 231, 82]],
  [[219, 230, 243, 87, 65, 77, 137], [140, 72, 210, 224, 124], [250, 136, 216, 139, 88, 97, 211, 70]],
  [[149, 114, 141, 127, 78, 185, 33, 159], [104, 43, 51, 165, 242], [173, 81, 239, 248, 86]],
  [[131, 184, 201, 204, 143, 52, 123, 228, 150], [222, 167, 147, 16, 64, 28, 151, 220, 80, 237], [58, 133, 96, 75, 245, 35]],
  [[13, 115, 4, 68, 177, 229, 38, 85], [15, 74, 119, 6, 30, 163, 95, 71, 112], [100, 10, 17, 89, 164, 142, 251, 249]],
  [[40, 160, 55, 113, 241, 83, 118, 168, 121, 109], [42, 175, 154, 108, 155, 73, 53], [132, 189, 153, 29, 84, 192, 246, 207, 44]],
  [[12, 227, 3, 101], [99, 59, 54, 14, 76], [125, 94]]]

def suf : List (List (List Nat)) := [
  [[238, 107, 92, 183, 172, 56, 106, 144], [2, 60, 182], [176, 45, 244, 188]],
  [[171, 98, 181, 117, 37, 234, 66, 23, 61, 215, 105, 179, 57], [193, 49, 217, 11, 129, 116, 146], [102, 233, 18, 24, 187]],
  [[47, 236, 120, 206, 152, 158, 255, 214, 195], [8, 138, 194, 90], [169, 226, 247]],
  [[20, 27, 91, 213, 50, 46], [221, 209, 174]],
  [[145, 203, 41, 156, 198, 170, 218, 7, 190, 200], [197, 223, 26, 32, 22, 180, 161, 34, 235], [205, 232, 240, 225, 128, 134]],
  [[114, 141, 127, 78, 185, 33, 159, 104, 43, 51, 165], [242, 173, 81, 239, 248, 93, 86], [191, 103, 110]],
  [[130, 1, 202, 253, 157, 62, 199, 212, 79, 254, 31], [126, 196, 148, 19, 162, 67, 122], [208, 231, 82, 219, 230, 243, 87]],
  [[252, 39, 21, 111, 178, 9, 5, 36, 69, 186], [166, 135, 63, 25], [48, 149]],
  [[65, 77, 137, 140, 72, 210, 224, 124, 250, 136, 216, 139, 88], [97, 211, 70, 131, 184, 201, 143, 52, 123], [228, 204, 150, 222, 167, 147, 16, 64, 28, 151]],
  [[220, 80, 237, 58, 133, 96, 75, 245, 35, 13, 115, 4], [68, 177, 229, 38, 85, 15, 74, 119, 6], [30, 163, 95, 71, 112, 100, 10, 17]],
  [[89, 164, 142, 251, 249, 40, 160, 55, 113, 241, 83, 118], [168, 121, 109, 42, 175, 154, 108], [155, 73, 53, 132, 189, 153, 29]],
  [[84, 192, 246, 207, 44, 12, 227, 3, 101, 99], [59, 54, 14, 76, 125, 94]],
  [[0]]]

def parseRows (t : Nat) (groups : List (List (List Nat))) : List Nat :=
  groups.flatMap fun g =>
    [first (syllable t ((g.headD []).headD 0) % 256)] ++
    (g.flatMap fun ids =>
      [second (syllable t (ids.headD 0) / 256 % 256)] ++
      ids.map (fun i => third (syllable t i / 65536) i) ++
      [row% "        default: return 0;", row% "      }"]) ++
    [row% "      default: return 0;", row% "    }"]

def emitRows (t : Nat) := (List.range 256).map fun i =>
  let x := syllable t i
  emit (x%256) (x/256%256) (x/65536) i

-- The inverse switches are serialized in trie order. Every index
-- occurs once and each leaf agrees with its two enclosing labels.
def complete (t : Nat) (groups : List (List (List Nat))) : Bool :=
  let ids := groups.flatten.flatten
  ids.length == 256 && ids.foldl (fun m i => m ||| 2^i) 0 == 2^256-1 &&
    groups.all fun g => g.all fun row => row.all fun i =>
      syllable t i % 256 == syllable t ((g.headD []).headD 0) % 256 &&
      syllable t i / 256 % 256 == syllable t (row.headD 0) / 256 % 256

def print (p s : Nat) :=
  [
    row% "/// @file",
    row% "",
    row% "#include \"jets/q.h\"",
    row% "#include \"jets/w.h\"",
    row% "",
    row% "#include \"noun.h\"",
    row% "",
    row% "u3_noun",
    row% "u3_po_find_prefix(c3_y one, c3_y two, c3_y three) {",
    row% "  switch (one) {"] ++ parseRows p pre ++
  [
    row% "    default: return 0;",
    row% "  }",
    row% "}",
    row% "",
    row% "void",
    row% "u3_po_to_prefix(u3_noun id, c3_y* a, c3_y* b, c3_y* c)",
    row% "{",
    row% "  switch (id) {"] ++ emitRows p ++
  [
    row% "    default: u3m_bail(c3__exit);",
    row% "  }",
    row% "}",
    row% "",
    row% "u3_noun",
    row% "u3_po_find_suffix(c3_y one, c3_y two, c3_y three) {",
    row% "  switch (one) {"] ++ parseRows s suf ++
  [
    row% "    default: return 0;",
    row% "  }",
    row% "}",
    row% "",
    row% "void",
    row% "u3_po_to_suffix(u3_noun id, c3_y* a, c3_y* b, c3_y* c)",
    row% "{",
    row% "  switch (id) {"] ++ emitRows s ++
  [
    row% "    default: u3m_bail(c3__exit);",
    row% "  }",
    row% "}",
    row% "",
    row% "u3_noun",
    row% "u3qc_po_ins(u3_noun a)",
    row% "{",
    row% "  c3_y byt_y[3];",
    row% "  u3r_bytes(0, 3, byt_y, a);",
    row% "",
    row% "  return u3_po_find_prefix(byt_y[0], byt_y[1], byt_y[2]);",
    row% "}",
    row% "",
    row% "u3_noun",
    row% "u3wcp_ins(u3_noun cor)",
    row% "{",
    row% "  u3_noun a;",
    row% "  u3x_mean(cor, {u3x_sam, &a});",
    row% "",
    row% "  if ( c3n == u3ud(a) ) {",
    row% "    return u3m_bail(c3__fail);",
    row% "  }",
    row% "",
    row% "  return u3qc_po_ins(a);",
    row% "}",
    row% "",
    row% "u3_noun",
    row% "u3qc_po_ind(u3_noun a)",
    row% "{",
    row% "  c3_y byt_y[3];",
    row% "  u3r_bytes(0, 3, byt_y, a);",
    row% "",
    row% "  return u3_po_find_suffix(byt_y[0], byt_y[1], byt_y[2]);",
    row% "}",
    row% "",
    row% "u3_noun",
    row% "u3wcp_ind(u3_noun cor)",
    row% "{",
    row% "  u3_noun a;",
    row% "  u3x_mean(cor, {u3x_sam, &a});",
    row% "",
    row% "  if ( c3n == u3ud(a) ) {",
    row% "    return u3m_bail(c3__fail);",
    row% "  }",
    row% "",
    row% "  return u3qc_po_ind(a);",
    row% "}",
    row% "",
    row% "u3_noun",
    row% "u3wcp_tos(u3_noun cor)",
    row% "{",
    row% "  u3_noun a;",
    row% "",
    row% "  a = u3h(u3t(cor));",
    row% "",
    row% "  if ( (c3n == u3ud(a)) ||",
    row% "       (a >= 256) )",
    row% "  {",
    row% "    return u3m_bail(c3__exit);",
    row% "  }",
    row% "  else {",
    row% "    c3_y byt_y[3];",
    row% "    u3_po_to_prefix(a, &byt_y[0], &byt_y[1], &byt_y[2]);",
    row% "    return (byt_y[0] | (byt_y[1] << 8) | (byt_y[2] << 16));",
    row% "  }",
    row% "}",
    row% "",
    row% "u3_noun",
    row% "u3wcp_tod(u3_noun cor)",
    row% "{",
    row% "  u3_noun a;",
    row% "",
    row% "  a = u3h(u3t(cor));",
    row% "",
    row% "  if ( (c3n == u3ud(a)) ||",
    row% "       (a >= 256) )",
    row% "  {",
    row% "    return u3m_bail(c3__exit);",
    row% "  } else {",
    row% "    c3_y byt_y[3];",
    row% "    u3_po_to_suffix(a, &byt_y[0], &byt_y[1], &byt_y[2]);",
    row% "    return (byt_y[0] | (byt_y[1] << 8) | (byt_y[2] << 16));",
    row% "  }",
    row% "}",
    row% ""]

set_option exponentiation.threshold 8192
set_option maxRecDepth 16000
set_option maxHeartbeats 4000000

def file : List Nat := poFile%

theorem exact_po : print prefixTable suffixTable = file := by rfl
theorem complete_po : complete prefixTable pre ∧ complete suffixTable suf := by decide

end Jets.Fragment.LayerC.Po
