import Lean.Elab.Term
/-! The only source adapter. Embed bytes as kernel literals, leaving
    concatenation and equality to ordinary Lean definitions and proofs. -/
namespace Jets.Fragment
open Lean Elab Term

abbrev Bytes := List Nat

private def literal (b : ByteArray) : Expr :=
  toExpr (b.data.toList.map UInt8.toNat)

elab "ascii% " s:str : term => return literal s.getString.toUTF8

elab "source% " path:str : term => do
  let some dir := (System.FilePath.mk (← getFileName)).parent | throwError "missing source directory"
  let file := dir / ".." / ".." / "pkg" / "noun" / "jets" / path.getString
  return literal (← IO.FS.readBinFile file)

end Jets.Fragment
