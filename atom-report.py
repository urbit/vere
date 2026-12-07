#!/usr/bin/env python3
"""Render atom-bench runs, and compare a run against a baseline.

Usage: atom-report.py [--mem] [--only STR] RUN.tsv
       atom-report.py --against BASE.tsv [--time X] [--memory X]
                      [--floor NS] RUN.tsv

A run is the output of atom-bench (pkg/noun/atoms_bench.c): one line
per case, a scenario at an input size of n bytes:

  scenario  bytes  outcome  ns  x-memcpy  peak-kb  x-mem  note

With one run, prints a table of scenario by size. A cell is the time
of the operation as a multiple of a memcpy of n bytes (with --mem, the
rise in resident memory as a multiple of n), or the outcome when the
case was not ok. Then every case that was not ok and not skipped, with
its note.

With --against, prints every case whose outcome changed, and every case
ok in both whose time (x-memcpy) grew by more than --time (default 1.5)
or whose memory (x-mem) grew by more than --memory (default 1.25) and
by at least a quarter of n. Cases faster than --floor nanoseconds
(default 1,000,000) in both runs are not compared for time: they are
noise. Exits 1 if anything was printed, so a committed baseline is a
set of thresholds.
"""

import argparse
import sys


def size_name(n):
    for unit, suffix in ((1 << 30, "G"), (1 << 20, "M"), (1 << 10, "K")):
        up = -(-n // unit)
        off = up * unit - n
        if n >= unit and off < 1024:
            return f"{up}{suffix}-{off}" if off else f"{up}{suffix}"
    return str(n)


def load(path):
    """-> ({(scenario, bytes): row}, [scenario], [bytes], header)"""
    cases, scens, sizes, head = {}, [], [], ""
    with open(path) as f:
        for line in f:
            line = line.rstrip("\n")
            if line.startswith("#"):
                if not head:
                    head = line[2:]
                continue
            if not line:
                continue
            col = line.split("\t")
            col += [""] * (8 - len(col))
            row = {
                "scen": col[0],
                "bytes": int(col[1]),
                "how": col[2],
                "ns": int(col[3]),
                "xcpy": float(col[4]),
                "kb": int(col[5]),
                "xmem": float(col[6]),
                "note": col[7],
            }
            cases[(row["scen"], row["bytes"])] = row
            if row["scen"] not in scens:
                scens.append(row["scen"])
            if row["bytes"] not in sizes:
                sizes.append(row["bytes"])
    return cases, scens, sorted(sizes), head


def table(path, mem, only):
    cases, scens, sizes, head = load(path)
    if only:
        scens = [s for s in scens if only in s]

    print(head)
    print("cells: " + ("peak resident rise / n" if mem else
                       "time / memcpy of n") + ", or the outcome\n")

    wid = max(len(s) for s in scens) + 2
    print(" " * wid + "".join(f"{size_name(n):>10}" for n in sizes))

    for s in scens:
        out = f"{s:<{wid}}"
        for n in sizes:
            row = cases.get((s, n))
            if row is None:
                cel = ""
            elif row["how"] == "ok":
                cel = f"{row['xmem' if mem else 'xcpy']:.1f}"
            elif row["how"] == "skip":
                cel = "-"
            else:
                cel = row["how"].replace("crash:SIG", "!").replace("bail:", "%")
            out += f"{cel:>10}"
        print(out)

    bad = [r for r in cases.values()
           if r["how"] not in ("ok", "skip") and r["scen"] in scens]

    print("\n-  skipped   %mote  bailed   !SIG  crashed\n")
    if bad:
        print(f"{len(bad)} cases not ok:\n")
        for r in bad:
            print(f"  {r['scen']:<{wid}}{size_name(r['bytes']):>8}  "
                  f"{r['how']:<14} {r['note']}")
    else:
        print("every case run was ok")


def against(base_path, path, time_x, mem_x, floor):
    base, _, _, _ = load(base_path)
    cases, scens, sizes, _ = load(path)
    found = 0

    for s in scens:
        for n in sizes:
            new, old = cases.get((s, n)), base.get((s, n))
            if new is None or old is None:
                continue
            what = None

            if new["how"] != old["how"]:
                what = f"outcome {old['how']} -> {new['how']}  {new['note']}"
            elif new["how"] == "ok":
                if (max(new["ns"], old["ns"]) >= floor
                        and new["xcpy"] > old["xcpy"] * time_x):
                    what = (f"time {old['xcpy']:.1f}x -> {new['xcpy']:.1f}x "
                            f"memcpy")
                elif (new["xmem"] > old["xmem"] * mem_x
                      and new["xmem"] - old["xmem"] >= 0.25):
                    what = f"memory {old['xmem']:.2f}n -> {new['xmem']:.2f}n"

            if what:
                found += 1
                print(f"{s:<20}{size_name(n):>8}  {what}")

    if not found:
        print("no change against the baseline")
    return 1 if found else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("run")
    ap.add_argument("--mem", action="store_true")
    ap.add_argument("--only")
    ap.add_argument("--against", metavar="BASE")
    ap.add_argument("--time", type=float, default=1.5)
    ap.add_argument("--memory", type=float, default=1.25)
    ap.add_argument("--floor", type=int, default=1_000_000)
    arg = ap.parse_args()

    if arg.against:
        sys.exit(against(arg.against, arg.run, arg.time, arg.memory,
                         arg.floor))
    table(arg.run, arg.mem, arg.only)


if __name__ == "__main__":
    main()
