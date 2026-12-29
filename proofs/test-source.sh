#!/bin/sh
# Exercise Lake's dependency on the C sources without changing this checkout.
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -r "$tmp"' EXIT
mkdir -p "$tmp/proofs" "$tmp/pkg/noun/jets"
cp -R Jets Jets.lean Checks.lean lakefile.toml lean-toolchain lake-manifest.json "$tmp/proofs/"
cp -R ../pkg/noun/jets/a "$tmp/pkg/noun/jets/"
cp -R ../pkg/noun/jets/c "$tmp/pkg/noun/jets/"
cp -R ../pkg/noun/jets/b "$tmp/pkg/noun/jets/"
cd "$tmp/proofs"
cp ../pkg/noun/jets/a/min.c "$tmp/original.c"
lake build Jets.CompareSource
python3 - <<'PY'
from pathlib import Path
f = Path("../pkg/noun/jets/a/min.c")
src = f.read_text()
assert src.count("u3k(a)") == 1
f.write_text(src.replace("u3k(a)", "a"))
PY
if lake build Jets.CompareSource > "$tmp/log" 2>&1; then
  echo "unexpected success after removing a retain" >&2
  exit 1
fi
grep -q 'error: Jets/CompareSource.lean:.*rfl' "$tmp/log" || { cat "$tmp/log"; exit 1; }
echo "Lean rejected the modified min.c"

# Restore the source, then inject a translation error only in the old lift.
cp "$tmp/original.c" ../pkg/noun/jets/a/min.c
lake build Jets.Refinement Jets.CapSource Jets.FlopSource Jets.WeldSource Jets.SortSource Jets.StateSource \
  Jets.DivSource Jets.MulSource Jets.CarrySource Jets.ChopSource Jets.LogicSource \
  Jets.HewSource Jets.SqrtSource Jets.PoTable Jets.MukSource Jets.RepSource
cp Jets/Lifted.lean "$tmp/original.lean"
python3 - <<'PY'
from pathlib import Path
f = Path("Jets/Lifted.lean")
src = f.read_text()
old = "if (← u3r_comp R a b) < (0 : Int) then R.u3k a else R.u3k b"
assert src.count(old) == 1
f.write_text(src.replace(old, old.replace("R.u3k a", "pure a")))
PY
if lake build Jets.Refinement > "$tmp/log" 2>&1; then
  echo "unexpected success with an incorrect translation" >&2
  exit 1
fi
grep -q 'error: Jets/Refinement.lean:.*unsolved goals' "$tmp/log" || { cat "$tmp/log"; exit 1; }
echo "Lean rejected the modified worker translation"

# Force source equations to be rechecked after a successful build.
cp "$tmp/original.lean" Jets/Lifted.lean
# Check dependent layer C modules before mutating their shared inputs.
cp -R ../pkg/noun/jets/c "$tmp/original-c"
python3 - <<'PY'
from pathlib import Path
for name, old, new in (("hew", "out   = r;", "out   = l;"),
                       ("sqt", "(a_lim_i - r_lim_i)", "0"),
                       ("po", "case 'c': return u3nc(0, 238);", "case 'c': return u3nc(0, 239);"),
                       ("muk", "u3a_free(key_y);", ""),
                       ("rep", "if (use_w)", "if (0)")):
    f = Path("../pkg/noun/jets/c") / (name + ".c")
    src = f.read_text()
    assert old in src
    f.write_text(src.replace(old, new, 1))
PY
for module in HewSource SqrtSource PoTable MukSource RepSource; do
  if lake build "Jets.$module" > "$tmp/log" 2>&1; then
    echo "unexpected success for modified $module" >&2
    exit 1
  fi
  grep -q "error: Jets/$module.lean:.*rfl" "$tmp/log" || { cat "$tmp/log"; exit 1; }
  echo "Lean rejected the modified C source for $module"
done
cp "$tmp/original-c/"*.c ../pkg/noun/jets/c/
python3 - <<'PY'
from pathlib import Path
for file, old, new in (("add.c", "c3_max(a_met0_w, b_met0_w) + 1", "c3_max(a_met0_w, b_met0_w)"),
                       ("divide.h", "u3i_slab_free(&quo_u);", "(void)0;"),
                       ("mul.c", "p_lim_l[a_lim_i] = mpn_mul_1", "mpn_mul_1")):
    f = Path("../pkg/noun/jets/a") / file
    src = f.read_text()
    assert src.count(old) == 1
    f.write_text(src.replace(old, new))
for name, old, new in (("spin", "u3z(res);", ""),
                       ("flop", "u3nc(u3k(i), b)", "u3nc(i, b)"),
                       ("weld", "lit  = tel;", "lit  = hed;"),
                       ("sort", "rit_u, rit_w * sizeof", "rit_u, lef_w * sizeof")):
    f = Path("../pkg/noun/jets/b") / (name + ".c")
    src = f.read_text()
    assert src.count(old) == 1
    f.write_text(src.replace(old, new))
for name, old, new in (("lsh.c", "0, len_w, b_w", "0, len_w, 0"),
                       ("bitwise.h", "(a_len_w - b_len_w)", "a_len_w")):
    f = Path("../pkg/noun/jets/c") / name
    src = f.read_text()
    assert src.count(old) == 1
    f.write_text(src.replace(old, new))
PY
for module in ChopSource LogicSource FlopSource WeldSource SortSource StateSource CarrySyntax DivSyntax MulSyntax; do
  if lake build "Jets.$module" > "$tmp/log" 2>&1; then
    echo "unexpected success for modified $module" >&2
    exit 1
  fi
  grep -q "error: Jets/$module.lean:.*rfl" "$tmp/log" || { cat "$tmp/log"; exit 1; }
  echo "Lean rejected the modified C source for $module"
done
