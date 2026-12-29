#!/bin/sh
# Exercise Lake's dependency on the C sources without changing this checkout.
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -r "$tmp"' EXIT
mkdir -p "$tmp/proofs" "$tmp/pkg/noun/jets"
cp -R Jets Jets.lean Checks.lean lakefile.toml lean-toolchain lake-manifest.json "$tmp/proofs/"
cp -R ../pkg/noun/jets/a "$tmp/pkg/noun/jets/"
cd "$tmp/proofs"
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
