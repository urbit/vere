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
  tar xzf lmdb.tar.gz
fi
L=lmdb-$rev/libraries/liblmdb
${CC:-cc} -O2 -w -I"$L" logbench.c "$L/mdb.c" "$L/midl.c" -lpthread -o logbench
echo "built ./logbench"
