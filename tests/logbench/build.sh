#!/bin/sh
#  build.sh: build ./logbench from source with the system compiler.
#  Fetches LMDB at the commit vere builds (ext/lmdb/build.zig.zon).
#
set -eu
cd "$(dirname "$0")"
rev=40d3741b7d40ba4c75cb91dd9987ce692d376d71
url=https://github.com/LMDB/lmdb/archive/$rev.tar.gz
if [ ! -d "lmdb-$rev" ]; then
  if command -v curl >/dev/null 2>&1; then curl -fsSL "$url" -o lmdb.tar.gz
  else wget -q "$url" -O lmdb.tar.gz
  fi
  #  illumos tar exits nonzero on github's pax header after extracting everything
  tar xzf lmdb.tar.gz || [ -f "lmdb-$rev/libraries/liblmdb/mdb.c" ]
fi
L=lmdb-$rev/libraries/liblmdb
cc=${CC:-cc}; flags=
if [ "$(uname -s)" = SunOS ]; then
  #  omnios has gcc and no cc, and its gcc may default to 32-bit
  [ -n "${CC:-}" ] || cc=gcc
  flags=-m64
fi
$cc -O2 -w $flags ${CFLAGS:-} -I"$L" logbench.c "$L/mdb.c" "$L/midl.c" -lpthread -o logbench
echo "built ./logbench"
