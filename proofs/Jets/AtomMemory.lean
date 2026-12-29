import Jets.Memory

namespace Jets

/-- Finalization of a fully initialized arbitrary precision atom. The
    constructor may normalize the result into an immediate. -/
abbrev Mint (H : Type) := Nat → Op H Ref

structure AtomLaws {H : Type} (R : Runtime H) (mint : Mint H) : Prop extends WordLaws R where
  finish : ∀ {s rs}, Own R s rs → ∀ n, Returns R s (mint n) (.atom n) rs

end Jets
