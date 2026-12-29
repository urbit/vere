#!/bin/sh
# Exercise Lake's dependency on the C sources without changing this checkout.
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -r "$tmp"' EXIT
mkdir -p "$tmp/proofs" "$tmp/pkg/noun/jets"
cp -R Jets Jets.lean Checks.lean lakefile.toml lean-toolchain lake-manifest.json "$tmp/proofs/"
cp -R ../pkg/noun/jets/a "$tmp/pkg/noun/jets/"
mkdir "$tmp/pkg/noun/jets/c"
cp ../pkg/noun/jets/c/cap.c "$tmp/pkg/noun/jets/c/"
mkdir "$tmp/pkg/noun/jets/b"
cp ../pkg/noun/jets/b/flop.c ../pkg/noun/jets/b/weld.c ../pkg/noun/jets/b/sort.c "$tmp/pkg/noun/jets/b/"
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
lake build Jets.Refinement Jets.CapSource Jets.FlopSource Jets.WeldSource Jets.SortSource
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

# Force list source equations to be rechecked after a successful build.
cp "$tmp/original.lean" Jets/Lifted.lean
python3 - <<'PY'
from pathlib import Path
for name, old, new in (("flop", "u3nc(u3k(i), b)", "u3nc(i, b)"),
                       ("weld", "lit  = tel;", "lit  = hed;"),
                       ("sort", "rit_u, rit_w * sizeof", "rit_u, lef_w * sizeof")):
    f = Path("../pkg/noun/jets/b") / (name + ".c")
    src = f.read_text()
    assert src.count(old) == 1
    f.write_text(src.replace(old, new))
PY
for module in FlopSource WeldSource SortSource; do
  if lake build "Jets.$module" > "$tmp/log" 2>&1; then
    echo "unexpected success for modified $module" >&2
    exit 1
  fi
  grep -q "error: Jets/$module.lean:.*rfl" "$tmp/log" || { cat "$tmp/log"; exit 1; }
  echo "Lean rejected the modified C source for $module"
done
