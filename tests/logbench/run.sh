#!/bin/sh
#  run.sh: run logbench on one disk and save the result to a text file.
#
#    ./run.sh <a directory on the disk to test>
#
#  Needs about 2 GB free there, no root, and a few minutes. Everything it
#  writes goes in a new directory under the one given, removed at the end.
#  The result file is written to the current directory.
#
set -u
here=$(cd "$(dirname "$0")" && pwd)
dir=${1:-}
if [ -z "$dir" ] || [ ! -d "$dir" ]; then
  echo "usage: $0 <a directory on the disk to test>" >&2; exit 1
fi

#  the binary: $LOGBENCH, else the prebuilt one for this machine, else ./logbench (from build.sh)
case "$(uname -s)-$(uname -m)" in
  Linux-x86_64|Linux-amd64)  pre="$here/logbench-x86_64-linux-musl" ;;
  Linux-aarch64|Linux-arm64) pre="$here/logbench-aarch64-linux-musl" ;;
  SunOS-i86pc)               pre="$here/logbench-x86_64-illumos" ;;
  *)                         pre="" ;;
esac
if   [ -n "${LOGBENCH:-}" ];                              then bin=$LOGBENCH
elif [ -n "$pre" ] && [ -x "$pre" ];                      then bin=$pre
elif [ -x "$here/logbench" ];                             then bin="$here/logbench"
else echo "no logbench binary for $(uname -sm): run ./build.sh first" >&2; exit 1
fi

commits=${COMMITS:-300}
avail=$(df -Pk "$dir" | awk 'NR==2 {print $4}')
if [ "${avail:-0}" -lt 2097152 ]; then
  echo "less than 2 GB free in $dir" >&2; exit 1
fi

work=$(mktemp -d "$dir/logbench.XXXXXX") || exit 1
out="$PWD/logbench-result-$(date -u +%Y%m%dT%H%M%SZ).txt"

clean() {
  for d in "$work/a" "$work/b"; do
    rm -f "$d/lmdb/data.mdb" "$d/lmdb/lock.mdb" \
          "$d/append.log" "$d/prealloc.log" "$d/header.log" "$d/twosync.log"
    rmdir "$d/lmdb" "$d" 2>/dev/null
  done
}
trap 'clean; rmdir "$work" 2>/dev/null' EXIT
trap 'exit 1' INT TERM

sysinfo_linux() {
  if [ -r /proc/cpuinfo ]; then
    echo "cpu: $(grep -m1 -E 'model name|Hardware|CPU part' /proc/cpuinfo | sed 's/^[^:]*: *//')"
  fi
  if command -v systemd-detect-virt >/dev/null 2>&1; then
    echo "virtualization: $(systemd-detect-virt 2>/dev/null)"
  fi
  echo
  echo "== filesystem =="
  if command -v findmnt >/dev/null 2>&1; then
    findmnt -n -o SOURCE,FSTYPE,OPTIONS -T "$work"
    src=$(findmnt -n -o SOURCE -T "$work")
    fst=$(findmnt -n -o FSTYPE -T "$work")
  else
    df -P "$work"; src=""; fst=""
  fi
  case "$fst" in
    tmpfs|ramfs|overlay) echo "WARNING: $fst is not a real disk; the timings will mean little" ;;
  esac
  echo
  echo "== device =="
  if [ -n "$src" ] && command -v lsblk >/dev/null 2>&1; then
    lsblk -s -o NAME,TYPE,SIZE,ROTA,TRAN,MODEL "$src" 2>&1
    for d in $(lsblk -s -n -r -o NAME,TYPE "$src" 2>/dev/null | awk '$2=="disk" {print $1}'); do
      for f in write_cache scheduler rotational fua logical_block_size physical_block_size; do
        [ -r "/sys/block/$d/queue/$f" ] && echo "$d $f: $(cat "/sys/block/$d/queue/$f")"
      done
    done
  else
    echo "(no findmnt or lsblk: please say what the disk is)"
  fi
}

#  illumos: the cpu, the zone, the filesystem (for zfs: the dataset's
#  properties and the pool's layout) and the disks, without serial numbers.
sysinfo_illumos() {
  echo "cpu: $(kstat -p -m cpu_info -i 0 -s brand 2>/dev/null | cut -f2)"
  if [ "$(zonename 2>/dev/null)" = global ]; then echo "zone: global"; else echo "zone: non-global"; fi
  echo
  echo "== filesystem =="
  fst=$(df -n "$work" | awk -F: '{gsub(/ /,"",$2); print $2}')
  src=$(df -Pk "$work" | awk 'NR==2 {print $1}')
  echo "$fst"   # not the dataset: its name often holds a user name
  case "$fst" in
    tmpfs|swap|lofs) echo "WARNING: $fst is not a real disk; the timings will mean little" ;;
  esac
  if [ "$fst" = zfs ]; then
    zfs get -H -o property,value recordsize,compression,sync,logbias,atime,primarycache,encryption "$src" 2>&1
    if [ "$(zfs get -H -o value sync "$src" 2>/dev/null)" = disabled ]; then
      echo "WARNING: sync=disabled: no commit here is durable; the timings will mean little"
    fi
    pool=${src%%/*}
    echo
    echo "== pool =="
    zpool list -H -o size,capacity,fragmentation "$pool" 2>&1 | awk '{print "size " $1 ", " $2 " full, " $3 " fragmented"}'
    echo "ashift: $(zpool get -H -o value ashift "$pool" 2>&1)"
    zpool status "$pool" 2>&1 | sed -n '/^config:/,/^errors:/p' | sed -e '/^config:/d' -e '/^errors:/d' -e '/^$/d' \
      -e "s/$pool/pool/" -e 's/c[0-9][0-9]*t[0-9A-Fa-f]*d[0-9][0-9s]*/disk/'
  fi
  echo
  echo "== device =="
  iostat -En 2>/dev/null | grep -E 'Model:|Vendor:|^Size:' | sed -e 's/ *Serial No:.*$//'
}

{
  echo "logbench result, $(date -u +%Y-%m-%dT%H:%MZ)"
  echo "kernel: $(uname -srm)"
  if [ "$(uname -s)" = SunOS ]; then
    sysinfo_illumos
  else
    sysinfo_linux
  fi
  echo
  echo "== 300 B events, after 200,000 entries =="
  mkdir "$work/a" && "$bin" "$work/a" 300 "$commits" 200000
  echo "exit $?"
  clean
  echo
  echo "== 6,000 B events, after 50,000 entries =="
  mkdir "$work/b" && "$bin" "$work/b" 6000 "$commits" 50000
  echo "exit $?"
} 2>&1 | tee "$out"

echo
echo "saved: $out"
