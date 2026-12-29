import Jets.Render

namespace Jets.Fragment

def checkAtoms : Stmt :=
  .set .a (.head (.head (.tail (.var .cor))))
    (.set .b (.tail (.head (.tail (.var .cor))))
      (.branch (.or (.nonAtom .b) (.nonAtom .a))
        (.ret .bail) (.ret (.call .a .b))))

def releaseBoth : Stmt :=
  .init (.call .a .b) (.lose .a (.lose .b (.ret (.var .c))))

def Arm.unit : Arm → UnitC
  | .lth => ⟨.ret (.loobean (.rel .negOne .eq (.compare .a .b))), checkAtoms, none⟩
  | .gte => ⟨.ret (.loobean (.rel .negOne .ne (.compare .a .b))), checkAtoms, none⟩
  | .gth => ⟨.ret (.loobean (.rel .one .eq (.compare .a .b))), checkAtoms, some releaseBoth⟩
  | .lte => ⟨.ret (.loobean (.rel .one .ne (.compare .a .b))), checkAtoms, some releaseBoth⟩
  | .min => ⟨.ret (.cond (.rel (.compare .a .b) .lt .zero) (.gain .a) (.gain .b)),
      checkAtoms, some releaseBoth⟩
  | .max => ⟨.ret (.cond (.rel (.compare .a .b) .gt .zero) (.gain .a) (.gain .b)),
      checkAtoms, some releaseBoth⟩

set_option maxRecDepth 4096
def Arm.source : Arm → Bytes
  | .lth => source% "a/lth.c"
  | .gte => source% "a/gte.c"
  | .gth => source% "a/gth.c"
  | .lte => source% "a/lte.c"
  | .min => source% "a/min.c"
  | .max => source% "a/max.c"

theorem exact_source (arm : Arm) : render arm arm.unit = arm.source := by
  cases arm <;> rfl

end Jets.Fragment
