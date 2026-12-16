#!/usr/bin/env python3
"""Summarize a jb/measure log (<pier>/.urb/measure/measure-<time>.log).

Usage: measure-report.py [--intervals] [--keep-first] [--keep-ops] [--keep-long] LOG|DIR ...

Accepts any number of logs, or directories (a pier, its .urb, its
.urb/measure, or any directory holding measure-*.log files). Logs are aggregated. Each log
starts at a restart, so by default the first snapshot interval of each
log is dropped (it includes startup); --keep-first keeps it. Intervals
in which a pack, meld or melt ran are dropped too (--keep-ops keeps
them), as are a live ship's intervals more than 2.5 times its snapshot
interval, from host sleep or an idle ship (--keep-long keeps them).
Elapsed time counts only the intervals kept. Tasks recorded after a
log's last snapshot are ignored.

Log lines (one snapshot interval ends at each S line):
  E <eve> <poke|task> <changed> <first-faults> <dirty> <hash-us>: <pages...>
  S <eve> <time> <patch-pages> <skipped-free> <tasks> <image-pages>
                                            image-pages: the image after this save
                                            (not in older logs)
  F <phase> <kind> <chunk-log2> <pages>     first write that dirtied a patch page
                                            (take-pek, jam-pek, free-pek: a peek's
                                            product taken, its response encoded
                                            and freed, apart from an event's)
  U <pages>                                 patch pages with no fault (fresh pages)
  J <events> <event-us> <failed> <failed-us> <peeks> <peek-us> <longest-event-us> <save-us>
    <minor-faults> <major-faults> <save-minor-faults> <save-major-faults>
                                            events computed, failed events and peeks
                                            in the interval, and the microseconds each
                                            took. replay after a crash recomputes the
                                            events only. then the longest event, and
                                            how long the save that ended the interval
                                            took (the serf does no work meanwhile).
                                            then page faults between the last save and
                                            this one, and during this one: minor (no
                                            I/O) and major (read from disk). a save maps
                                            the image again, so what the ship uses is
                                            faulted back in afterwards. zeros on windows.
                                            on macos minor is faults less page-ins, and
                                            a fault can page in a cluster, so it reads
                                            low, and 0 where page-ins outran faults
  w <peeks-waited> <wait-bound-us> <longest-wait-bound-us> <events-waited>
    <longest-run-us> <longest-peek-us> <load-x100> <cpus>
                                            tasks that waited. a message the serf sees
                                            within 2 ms of its last task's end (or a
                                            save's) was most likely queued behind it; a
                                            run is tasks so joined. peeks that followed
                                            work at once, with the sum and the most of
                                            the bound on their wait (the run's start to
                                            when the peek was seen: the wait is between
                                            zero and that). events that followed work at
                                            once. the longest run and the longest peek.
                                            the host's 1-minute load average times 100
                                            (0 on windows), and its processors online
  c <events> <held-us> <longest-held-us> <releases>
                                            effects held for the log. an event's effects
                                            go to the king once it is committed, and the
                                            serf sees a commit only between tasks. events
                                            whose effects were released, the microseconds
                                            from computing each to releasing its effects,
                                            the longest, and the times any were released
  l <commits> <events> <bytes> <write-us> <longest-write-us> <n1> <n2> <n3-4> <n5-8>
    <n9-16> <n17-32> <n33-64> <n65+>
                                            commits to the event log: how many, their
                                            events and entry bytes, the microseconds in
                                            the write (the transaction and its syncs, on
                                            the disk thread) and the longest; then the
                                            commits by events in the batch
  v <vane> <events> <event-us> <longest-us> <longest-tag>
                                            events computed, by the vane their wire
                                            names (a to z; - for none, as on a %crud):
                                            how many, their microseconds, the longest,
                                            and the longest's card tag
  x <cause> <events> <failed-us> <recovered>
                                            events whose first attempt failed, by cause
                                            (exit: a deterministic crash. meme, alrm,
                                            intr, over: memory, timer, interrupt, stack.
                                            oops, evil, other): how many, the
                                            microseconds the failed attempts took, and
                                            how many were recovered, the %crud computed
                                            and logged in the event's place. J counts a
                                            recovered event as computed, and as failed
                                            only one that left nothing in the log
  Q <tasks> <events> <event-us> <failed-us> <peek-us> <dirty-pages>
                                            a sample of the interval so far, written
                                            at each power of two tasks, before the
                                            interval's S line
  Q 0 <atom-gains> <atom-cancelled> <atom-refs> <atom-same-position> <effect-refs> <effect-atom-refs>
                                            after the S line, the G and Y lines by kind:
                                            deferred gains on atoms and those cancelled;
                                            alignment's references to atoms and those at
                                            the same position; home nouns referenced from
                                            the event's effects (which the alignment walk
                                            leaves out) and those that are atoms. atoms
                                            that fit a word at 64 bits are allocated at 32
  R <table> <exits-home> <empty-home> <entries-home> <exits-all> <empty-all> <entries-all>
  K <jet> <declined> <no-jet> <unregistered>      (jb/measure only)
  B <home|inner> <nock2|site> <cur-ptr> <cur-cur> <cur-sen> <anc-ptr> <anc-cur> <anc-sen> <miss>
                                            bytecode lookups by formula pointer (jb/measure only)
  L <home|inner> <ptr> <copy-cur> <copy-sen> <diff> <none>
                                            call-site battery checks (jb/measure only)
  T <war> <cod> <han> <bas> <byc> <per> <for> <dup> <memo>
                                            home-road table entries at the snapshot
  C <reclaims> <byc-cleared> <han-cleared> [<dup-before-prune> <dup-pruned>
    [<cap-clears> <cap-byc-cleared>]]
                                            u3m_reclaim() calls since the last snapshot
                                            (the dedup-prune fields: older logs only,
                                            now zeros); then clears of the bytecode
                                            table at its cap, which don't go through
                                            u3m_reclaim(), and the programs they cleared
  A <record-frees> <clean-allocs> <with-dirty-room> <frees-then-allocated>
                                            home-road page records and allocation
  M <resident> <anonymous> <file-backed> <swapped>
                                            process memory in bytes at the snapshot
  P <programs> <bytes> <formula-only> <looked-up> <compiled> <added>
                                            bytecode: the home table at the snapshot,
                                            then compiles and additions to it
  H <atoms> <cells> <bytes> <added> <removed> <rebuilds> <rebuild-ms>
    <per> <for> <byc> <war> <bas> <hot> <cod>
                                            home hashcons set at the snapshot, its
                                            traffic, and cells added per root at the
                                            last rebuild
  D <probe-take> <probe-older> <probe-try> <hit-new> <hit-cache> <hit-warm>
    <hit-cold> <buckets> <table-pages> <faults-major> <faults-minor>
    <tab-steps> <tab-compared> <tab-grow-between> <tab-grow-limit>
    <tab-resize-us> <tab-max-distance>
                                            home hashcons probes by path, hits by the
                                            member's origin, the last rebuild's faults,
                                            and the compact table's buckets visited,
                                            members compared, resizes and longest probe
                                            (logs from verstable builds, such as
                                            develop's, have the first 11)
  G <windows> <gains> <nouns> <most-pending> <cancelled> <direct> <written>
    <written-nouns> <shrinks>               deferred gains across the state swap
  Y <references> <same-position> <refcount-1>
                                            new arvo state's alignment with the old
  W <senior-merges> <give-ups> <wrote-outside-home> <wrote-home>
    <home-refused>
                                            unification (u3a_wed()): merges on senior
                                            inner roads, and when no road can merge,
                                            slot writes by place and home writes
                                            refused
  X <home-put> <home-leaked> <home-lost> <home-most-lost> <home-left>
    <inner-put> <inner-leaked> <inner-lost> <inner-most-lost> <inner-left>
    <inner-copied>
                                            the lose lists: values put, leaked with
                                            the list full (inner: no room on the
                                            loom), lost after an exit's takes (and most
                                            at one exit), left by an interrupted exit
                                            (inner: dropped with its road), and inner
                                            entries copied up a road at an exit
  I <calls-home> <calls-inner> <junior-cells> <visited-hits>
    <home-probes-inner> <home-hits-inner>
                                            canonicalizing (u3m_sole_try): calls by
                                            road, and on inner roads cells walked,
                                            visited-set hits, home-set probes and hits
  Z <looked-up> <found> <noted> <us-takes> <us-drain> <most-added>
    <members-then> <passes> <us-pass> <us-pass-most>
    <slots-jet> <slots-byc> <slots-per> <slots-for>
    <words-jet> <words-byc> <words-per> <words-for>
                                            exits to home: junior nouns looked up by the
                                            canonicalizing take and those found (not
                                            copied); taken nouns noted and canonicalized
                                            after the takes; microseconds in each step; the
                                            most members added at one exit, before its
                                            drain, and the set's size then. the pass after
                                            the takes: exits with one, its microseconds
                                            (part of us-takes) and the most at one exit;
                                            then, by the take that noted the noun (jet
                                            state, bytecode, persistent memo, ford memo),
                                            slots repointed at a member, and words in the
                                            nouns that freed at once. a Z line without
                                            the pass's fields reads as zeros there
  N <crib> <capacity> <largest> <ceiling> <peak-entries> <grows> <shrinks>
    <clears-logged> <clears-dropped> <at-ceiling>
                                            use in the interval. cribs, in entries:
                                            visited-set, lose-list. the yards' users, in
                                            entries, with a ceiling, a peak and fills but
                                            no capacity of their own: notes (the exit
                                            home's), home-marks and walk-frames (the home
                                            walk's). the yards, in bytes: yard-scratch,
                                            yard-result

  z <opened> <none-deep> <none-small> <filled-sand> <filled-counted>
    <exits-eighth> <exits-half> <exits-room> <exits-filled>
    <zone-words> <used-words> <most-used-words>
                                            sand zones of inner roads (the header's
                                            sand_mb: their size): zones opened; roads
                                            leapt to with none, too deep (past 10) or
                                            with too little room; zones filled, by a
                                            sand allocation with no room or by counted
                                            blocks beside the zone outgrowing it; exits
                                            from a road with a zone, by its use (under
                                            1/8, under 1/2, with room, filled); and at
                                            those exits, the zones' words, the words in
                                            use, and the most in use at one exit whose
                                            zone had room

W, X, I, Z, z and N lines of other widths (from prototype builds) are
skipped; measure-piers/scripts/measure-report-proto.py reads them.
  O <time> <eve> <pack|meld|melt> <why> <options> <ms> <freed-words>
                                            a pack, meld or melt, logged when it ran.
                                            why: live (|pack, |meld, conn), memory
                                            (memory threshold), loom (replay out of
                                            loom), offline (urbit pack/meld/melt).
                                            options: 1 memo, 2 ford, 4 cold.
                                            then fields by name (not in older logs):
                                            image (its pages when the operation ran),
                                            before and after (home heap pages), dirty
                                            (pages the next save will write), melt,
                                            reclaim, seek, rewrite, move, ream, emit
                                            (ms by step; a meld is a melt and a pack;
                                            emit is the write of a new image), peak
                                            (the most the process has had resident,
                                            bytes: since it started, not the operation's)

Lines after an S line report on that interval, except O lines, which
carry their own time. The header gives the ship, the runtime version,
OS and architecture, the mode (live, replay, or offline for a log
holding only an offline operation) and the snapshot interval
(snap_secs for live, snap_events for replay). With snap_by=work in the
header, a live ship snapshots after snap_secs seconds of event
computation, or with snap_dirty_mb dirty, checked every snap_tasks
tasks; without it, every snap_secs of wall-clock time. To integrate logs across ships, see measure-aggregate.py.
"""

import glob
import os
import sys
from collections import defaultdict


#  fields in each hash-consing line (see the legend above)
WIDTH = {"W": 5, "X": 11, "I": 6, "Z": 18, "z": 12}

#  a Z line from before the pass was metered
Z_OLD = 7


def pct(a, b):
    return f"{100.0 * a / b:5.1f}%" if b else "    -"


def parse_header(line):
    """Header fields, e.g. {"ship": "~zod", "mode": "live"}."""
    out = {}
    for w in line[1:].split():
        k, sep, v = w.partition("=")
        if sep:
            out[k] = v
    return out


OPTS = ((1, "memo"), (2, "ford"), (4, "cold"))


def new_interval():
    return {
        "events": None,
        "patch": 0, "skip": 0, "tasks": 0, "eve": 0,
        "F": defaultdict(int),
        "U": 0,
        "J": None,
        "w": None,
        "x": {},
        "c": None,
        "l": None,
        "v": {},
        "Q": [],
        "Q0": None,
        "A": None,
        "M": None,
        "R": {},
        "K": None,
        "B": {},
        "L": {},
        "T": None,
        "C": None,
        "H": None,
        "D": None,
        "P": None,
        "G": None,
        "Y": None,
        "V": None,
        "W": None,
        "X": None,
        "I": None,
        "Z": None,
        "z": None,
        "N": {},
        "ops": [],
    }


def parse(path):
    """Return (header, intervals, trailing-task-count, ops) for one log.

    Each interval gets "secs", its length (from the header's time for
    the first), and "ops", the operations that ran in it.
    """
    intervals = []
    ops = []
    cur_events = []
    cur_samples = []
    cur = None
    header = ""
    with open(path) as f:
        for line in f:
            line = line.rstrip("\n")
            if not line:
                continue
            t = line[0]
            if t == "#":
                header = line
            elif t == "E":
                #  NB: the log is buffered, so the last line of a live or
                #  crashed run may be cut off; skip anything malformed
                head, sep, pages = line.partition(":")
                p = head.split()
                if not sep or len(p) < 7:
                    continue
                try:
                    cur_events.append({
                        "eve": int(p[1]), "tag": p[2], "n": int(p[3]),
                        "fal": int(p[4]), "dirty": int(p[5]), "us": int(p[6]),
                        "pages": set(int(x) for x in pages.split()),
                    })
                except ValueError:
                    continue
            elif t == "O":
                p = line.split()
                try:
                    ops.append({"time": int(p[1]), "eve": int(p[2]), "op": p[3],
                                "why": p[4], "opt": int(p[5]), "ms": int(p[6]),
                                "words": int(p[7]),
                                "by": dict(x.split("=", 1) for x in p[8:] if "=" in x)})
                except (IndexError, ValueError):
                    continue
            elif t == "S":
                p = line.split()
                cur = new_interval()
                cur["eve"], cur["time"], cur["patch"], cur["skip"], cur["tasks"] = (
                    int(p[1]), int(p[2]), int(p[3]), int(p[4]), int(p[5]))
                cur["events"] = cur_events
                cur_events = []
                intervals.append(cur)
            elif t == "F" and cur is not None:
                _, pha, kin, log2, n = line.split()
                cur["F"][(pha, kin, int(log2))] += int(n)
            elif t == "U" and cur is not None:
                cur["U"] = int(line.split()[1])
                #  the samples logged since the last S line are this interval's
                cur["Q"] = cur_samples
                cur_samples = []
            elif t == "Q":
                try:
                    v = tuple(int(x) for x in line.split()[1:])
                except ValueError:
                    continue
                if len(v) >= 7 and v[0] == 0:
                    if cur is not None:
                        cur["Q0"] = v[1:]
                elif len(v) >= 6:
                    cur_samples.append(v)
            elif t == "J" and cur is not None:
                cur["J"] = tuple(int(x) for x in line.split()[1:])
            elif t == "w" and cur is not None:
                try:
                    cur["w"] = tuple(int(x) for x in line.split()[1:])
                except ValueError:
                    continue
            elif t == "c" and cur is not None:
                try:
                    cur["c"] = tuple(int(x) for x in line.split()[1:])
                except ValueError:
                    continue
            elif t == "l" and cur is not None:
                try:
                    cur["l"] = tuple(int(x) for x in line.split()[1:])
                except ValueError:
                    continue
            elif t == "v" and cur is not None:
                p = line.split()
                try:
                    cur["v"][p[1]] = tuple(int(x) for x in p[2:5]) + (p[5],)
                except (ValueError, IndexError):
                    continue
            elif t == "x" and cur is not None:
                p = line.split()
                try:
                    cur["x"][p[1]] = tuple(int(x) for x in p[2:5])
                except (ValueError, IndexError):
                    continue
            elif t == "A" and cur is not None:
                cur["A"] = tuple(int(x) for x in line.split()[1:])
            elif t == "M" and cur is not None:
                cur["M"] = tuple(int(x) for x in line.split()[1:])
            elif t == "R" and cur is not None:
                p = line.split()
                cur["R"][p[1]] = tuple(int(x) for x in p[2:])
            elif t == "K" and cur is not None:
                cur["K"] = tuple(int(x) for x in line.split()[1:])
            elif t == "B" and cur is not None:
                p = line.split()
                cur["B"][(p[1], p[2])] = tuple(int(x) for x in p[3:])
            elif t == "T" and cur is not None:
                cur["T"] = tuple(int(x) for x in line.split()[1:])
            elif t == "P" and cur is not None:
                cur["P"] = tuple(int(x) for x in line.split()[1:])
            elif t == "C" and cur is not None:
                cur["C"] = tuple(int(x) for x in line.split()[1:])
            elif t == "H" and cur is not None:
                cur["H"] = tuple(int(x) for x in line.split()[1:])
            elif t == "D" and cur is not None:
                cur["D"] = tuple(int(x) for x in line.split()[1:])
            elif t == "G" and cur is not None:
                cur["G"] = tuple(int(x) for x in line.split()[1:])
            elif t == "Y" and cur is not None:
                cur["Y"] = tuple(int(x) for x in line.split()[1:])
            elif t == "V" and cur is not None:
                v = tuple(int(x) for x in line.split()[1:])
                if len(v) == 6:  # prototype logs have V lines of other shapes
                    cur["V"] = v
            elif t in WIDTH and cur is not None:
                #  take only lines of this shape
                v = line.split()[1:]
                if t == "Z" and len(v) == Z_OLD:
                    v += ["0"] * (WIDTH[t] - Z_OLD)
                if len(v) == WIDTH[t] and all(x.isdigit() for x in v):
                    cur[t] = tuple(int(x) for x in v)
            elif t == "N" and cur is not None:
                p = line.split()
                if len(p) == 11 and all(x.isdigit() for x in p[2:]):
                    cur["N"][p[1]] = tuple(int(x) for x in p[2:])
            elif t == "L" and cur is not None:
                p = line.split()
                cur["L"][p[1]] = tuple(int(x) for x in p[2:])
    hdr = parse_header(header) if header else {}
    prev = int(hdr.get("time", 0)) or None
    for i in intervals:
        i["secs"] = (i["time"] - prev) if prev else 0
        prev = i["time"]
    #  an operation belongs to the interval whose snapshot came next
    for o in ops:
        for i in intervals:
            if i["time"] >= o["time"]:
                i["ops"].append(o)
                break
    return header, intervals, len(cur_events), ops


def long_limit(hdr, ivs):
    """Seconds past which a live interval counts as long, or None.

    Uses the header's snap_secs; for older logs without it, the log's
    median interval, if it looks live (a replay's intervals are short).
    """
    #  snap_by=work: snapshots follow work done, so no interval is long
    if hdr.get("mode") in ("replay", "offline") or hdr.get("snap_by") == "work":
        return None
    sap = int(hdr.get("snap_secs", 0) or 0)
    if not sap:
        secs = sorted(i["secs"] for i in ivs if i["secs"] > 0)
        if not secs or secs[len(secs) // 2] < 60:
            return None
        sap = secs[len(secs) // 2]
    return 2.5 * sap


def find_logs(args):
    logs = []
    for a in args:
        if os.path.isdir(a):
            found = (glob.glob(os.path.join(a, "measure-*.log")) or
                     glob.glob(os.path.join(a, "measure", "measure-*.log")) or
                     glob.glob(os.path.join(a, ".urb", "measure", "measure-*.log")) or
                     glob.glob(os.path.join(a, ".urb", "measure-*.log")))
            if not found:
                print(f"no measure-*.log in {a}", file=sys.stderr)
            logs.extend(found)
        else:
            logs.append(a)
    return sorted(set(logs))


def main():
    flags = {a for a in sys.argv[1:] if a.startswith("--")}
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not args:
        print(__doc__)
        sys.exit(1)
    show_intervals = "--intervals" in flags
    keep_first = "--keep-first" in flags
    keep_ops = "--keep-ops" in flags
    keep_long = "--keep-long" in flags

    intervals = []
    headers = set()
    dropped = trailing = 0
    op_dropped = long_dropped = 0
    all_ops = []
    rebuilds = []
    logs = find_logs(args)
    for path in logs:
        hed, ivs, tail, ops = parse(path)
        hdr = parse_header(hed) if hed else {}
        all_ops.extend(dict(o, ship=hdr.get("ship", "?")) for o in ops)
        #  hashcons rebuilds, including at startup
        rebuilds.extend((i["H"], i["D"]) for i in ivs if i["H"] and i["H"][5])
        if hed and ivs:
            headers.add(" ".join(w for w in hed.split()
                                 if w.split("=")[0] in ("word_bits", "page_bytes", "sand_mb")))
        trailing += tail
        lim = long_limit(hdr, ivs)
        if ivs and not keep_first:
            ivs = ivs[1:]
            dropped += 1
        if not keep_ops:
            op_dropped += sum(1 for i in ivs if i["ops"])
            ivs = [i for i in ivs if not i["ops"]]
        if lim and not keep_long:
            long_dropped += sum(1 for i in ivs if i["secs"] > lim)
            ivs = [i for i in ivs if i["secs"] <= lim]
        intervals.extend(ivs)
    elapsed = sum(i["secs"] for i in intervals)

    header = (f"# {len(logs)} log(s); {' / '.join(sorted(headers))}; "
              f"dropped {dropped} startup, {op_dropped} pack/meld/melt and "
              f"{long_dropped} long interval(s); "
              f"{trailing} task(s) after a log's last snapshot ignored")
    print(header)
    if all_ops:
        import datetime
        print("\n== packs, melds and melts ==")
        for o in sorted(all_ops, key=lambda o: o["time"]):
            when = datetime.datetime.fromtimestamp(o["time"]).strftime("%Y-%m-%d %H:%M")
            opts = ",".join(n for b, n in OPTS if o["opt"] & b) or "-"
            print(f"  {when}  {o['ship']:<16} event {o['eve']:<12} {o['op']:<5} "
                  f"{o['why']:<8} options {opts:<15} {o['ms'] / 1000:7.1f} s   "
                  f"freed {o['words']} words")
            by = o.get("by")
            if by:
                steps = ", ".join(f"{k} {int(by[k]) / 1000:.1f}" for k in
                                  ("melt", "reclaim", "seek", "rewrite", "move", "ream",
                                   "emit")
                                  if by.get(k, "0").isdigit() and int(by[k]))
                print(f"      image {by.get('image', '?')} pages; heap "
                      f"{by.get('before', '?')} to {by.get('after', '?')} pages; "
                      f"{by.get('dirty', '?')} to save; s by step: {steps or '-'}; "
                      f"peak resident {int(by.get('peak', 0)) / 2**20:.0f} MiB")
        print()
    if not intervals:
        print("no complete snapshot intervals yet (or only startup ones; "
              "try --keep-first)")
        return

    tot_patch = sum(i["patch"] for i in intervals)
    tot_tasks = sum(i["tasks"] for i in intervals)
    print(f"snapshots: {len(intervals)}   tasks: {tot_tasks}   "
          f"patch pages: {tot_patch} ({tot_patch * 16 / 1024:.1f} MiB)   "
          f"mean/snapshot: {tot_patch / len(intervals):.1f}")
    if elapsed > 0:
        print(f"elapsed: {elapsed / 3600:.1f} h   patch pages/hour: {tot_patch * 3600 / elapsed:.0f} "
              f"({tot_patch * 16 / 1024 * 3600 / elapsed / 1024:.1f} GiB/hour)")

    # ---- attribution ------------------------------------------------------
    by_pha = defaultdict(int)
    by_kin = defaultdict(int)
    by_pk = defaultdict(int)
    uns = 0
    for i in intervals:
        uns += i["U"]
        for (pha, kin, log2), n in i["F"].items():
            by_pha[pha] += n
            by_kin[kin] += n
            key = f"{kin}/{1 << log2}w" if kin in ("w0", "w1", "body", "crag") else kin
            by_pk[(pha, key)] += n

    print("\n== what first dirtied each patch page ==")
    print(f"  {'fresh (no fault: new heap pages)':<34}{uns:>9}  {pct(uns, tot_patch)}")
    print("  by phase:")
    for pha, n in sorted(by_pha.items(), key=lambda x: -x[1]):
        print(f"    {pha:<30}{n:>9}  {pct(n, tot_patch)}")
    print("  by store location:")
    for kin, n in sorted(by_kin.items(), key=lambda x: -x[1]):
        print(f"    {kin:<30}{n:>9}  {pct(n, tot_patch)}")
    print("  top phase x location (w0 = refcount, w1 = mug for nouns; Nw = chunk words):")
    for (pha, key), n in sorted(by_pk.items(), key=lambda x: -x[1])[:25]:
        print(f"    {pha + ' ' + key:<30}{n:>9}  {pct(n, tot_patch)}")

    # ---- per-event overlap -------------------------------------------------
    print("\n== per-task pages changed, per snapshot interval ==")
    print("  union = pages changed by any task; sum = total over tasks;")
    print("  if union ~ mean, tasks touch the same pages and batching can't help")
    tot_u = tot_s = tot_n = 0
    us = []
    rows = []
    for i in intervals:
        evs = [e for e in i["events"] if e["tag"] == "poke"]
        if not evs:
            continue
        union = set()
        for e in evs:
            union |= e["pages"]
        s = sum(e["n"] for e in evs)
        mean = s / len(evs)
        mx = max(e["n"] for e in evs)
        tot_u += len(union)
        tot_s += s
        tot_n += len(evs)
        us.extend(e["us"] for e in i["events"])
        rows.append((i["eve"], len(evs), len(union), s, mean, mx, i["patch"]))
    if tot_n:
        ratios = [r[2] / r[4] for r in rows if r[4]]
        print(f"  pokes: {tot_n}   mean changed/poke: {tot_s / tot_n:.1f}   "
              f"sum/union: {tot_s / max(tot_u, 1):.2f}   "
              f"union/mean, averaged over intervals: {sum(ratios) / len(ratios):.2f}")
        if us:
            us.sort()
            print(f"  hashing overhead per task: median {us[len(us) // 2] / 1000:.1f} ms, "
                  f"max {us[-1] / 1000:.1f} ms")
        if show_intervals:
            print(f"  {'eve':>10} {'pokes':>6} {'union':>7} {'sum':>8} {'mean':>7} {'max':>6} {'patch':>7}")
            for r in rows:
                print(f"  {r[0]:>10} {r[1]:>6} {r[2]:>7} {r[3]:>8} {r[4]:>7.1f} {r[5]:>6} {r[6]:>7}")
    else:
        print("  no pokes recorded (per-task hashing is off unless U3_MEASURE_HASH=1)")

    # ---- road exits --------------------------------------------------------
    print("\n== road exits, per promoted table ==")
    print(f"  {'table':<6} {'exits->home':>12} {'empty':>7} {'avg entries':>12}"
          f"   {'exits(all)':>11} {'empty':>7} {'avg entries':>12}")
    tabs = ["war", "cod", "han", "bas", "byc", "per", "for", "dup"]
    for t in tabs:
        eh = nh = ch = ea = na = ca = 0
        for i in intervals:
            r = i["R"].get(t)
            if r:
                eh += r[0]; nh += r[1]; ch += r[2]
                ea += r[3]; na += r[4]; ca += r[5]
        print(f"  {t:<6} {eh:>12} {pct(nh, eh):>7} {ch / eh if eh else 0:>12.1f}"
              f"   {ea:>11} {pct(na, ea):>7} {ca / ea if ea else 0:>12.1f}")

    # ---- kicks (jb/measure only) -------------------------------------------
    kis = [i for i in intervals if i["K"]]
    if kis:
        k = [sum(i["K"][j] for i in kis) for j in range(4)]
        tk = sum(k)
        print("\n== nock 9 kicks through call sites ==")
        print(f"  total {tk}")
        for name, n in zip(["jet fired", "jet declined", "registered core, no jet at axis",
                            "unregistered core"], k):
            print(f"    {name:<34}{n:>12}  {pct(n, tk)}")


    mis = [i for i in intervals if i["M"]]
    if mis:
        mib = lambda b: f"{b / (1 << 20):.0f} MB"
        print("\n== process memory at each snapshot ==")
        print("  (anonymous memory can only be swapped; file-backed loom pages")
        print("  can be dropped and read back. on macOS, swap is compressed memory)")
        print("                  min      median         max        last")
        for j, name in enumerate(["resident", "anonymous", "file-backed", "swapped"]):
            v = [i["M"][j] for i in mis]
            sv = sorted(v)
            print(f"  {name:<12}{mib(sv[0]):>9}{mib(sv[len(sv) // 2]):>12}"
                  f"{mib(sv[-1]):>12}{mib(v[-1]):>12}")

    ais = [i for i in intervals if i["A"]]
    if ais:
        a = [sum(i["A"][j] for i in ais) for j in range(4)]
        pat = sum(i["patch"] for i in ais)
        print("\n== page records and allocation (home road) ==")
        print(f"  frees that dirtied a clean page via its page record: {a[0]} "
              f"({pct(a[0], pat).strip()} of patch pages)")
        print(f"    of those pages, later allocated into: {a[3]} ({pct(a[3], a[0]).strip()})")
        print(f"  clean pages first written by a chunk allocation: {a[1]} "
              f"({pct(a[1], pat).strip()} of patch pages)")
        print(f"    while a dirty page in the same class had room: {a[2]} "
              f"({pct(a[2], a[1]).strip()}; {pct(a[2], pat).strip()} of patch pages)")

    # ---- home tables and reclaims ------------------------------------------
    tis = [i for i in intervals if i["T"]]
    if tis:
        print("\n== home-road table entries at each snapshot ==")
        print(f"  {'table':<6} {'min':>9} {'median':>9} {'max':>9} {'first':>9} {'last':>9}")
        names = ["war", "cod", "han", "bas", "byc", "per", "for", "dup", "memo", "wish"]
        for j, name in enumerate(names):
            if any(len(i["T"]) <= j for i in tis):
                continue  # older logs lack later columns
            v = [i["T"][j] for i in tis]
            sv = sorted(v)
            print(f"  {name:<6} {sv[0]:>9} {sv[len(sv) // 2]:>9} {sv[-1]:>9} {v[0]:>9} {v[-1]:>9}")
    wis = [i for i in intervals if i["J"] and len(i["J"]) >= 6]
    if wis:
        def q(v, f):
            v = sorted(v)
            return v[min(len(v) - 1, int(f * len(v)))]
        secs = sum(i["secs"] for i in wis)
        tasks = sum(i["tasks"] for i in wis)
        eve, eus, fal, fus, pek, pus = (sum(i["J"][j] for i in wis) for j in range(6))
        per = [i["J"][1] / 1e6 for i in wis]
        print("\n== work per snapshot interval ==")
        print("  (replay after a crash recomputes the events since the last"
              " snapshot, not the peeks)")
        print(f"  {'':<16}{'count':>12}{'seconds':>12}{'ms each':>10}{'of elapsed':>12}")
        for nam, n, us in (("events", eve, eus), ("failed events", fal, fus),
                           ("peeks", pek, pus)):
            print(f"  {nam:<16}{n:>12}{us / 1e6:>12.1f}"
                  f"{us / 1e3 / n if n else 0:>10.2f}{pct(us / 1e6, secs):>12}")
        print(f"  other tasks: {tasks - eve - fal - pek} of {tasks}")
        print(f"  event seconds per interval: median {q(per, .5):.1f}, "
              f"p90 {q(per, .9):.1f}, max {max(per):.1f}")
        sis = [i for i in wis if len(i["J"]) >= 8]
        if sis:
            lon = [i["J"][6] / 1e6 for i in sis]
            sav = [i["J"][7] / 1e3 for i in sis]
            pgs = sum(i["patch"] for i in sis)
            print(f"  longest event in an interval, seconds: median {q(lon, .5):.2f}, "
                  f"p90 {q(lon, .9):.2f}, max {max(lon):.2f}")
            print(f"  save, ms: median {q(sav, .5):.0f}, p90 {q(sav, .9):.0f}, "
                  f"max {max(sav):.0f}; {sum(sav) / pgs if pgs else 0:.3f} ms per patch page; "
                  f"{pct(sum(sav) / 1e3, sum(i['secs'] for i in sis)).strip()} of elapsed")
        fis = [i for i in wis if len(i["J"]) >= 12]
        if fis:
            mn = [i["J"][8] for i in fis]; mj = [i["J"][9] for i in fis]
            pgs = sum(i["patch"] for i in fis)
            print(f"  page faults between saves: minor median {q(mn, .5)}, max {max(mn)} "
                  f"({sum(mn) / pgs if pgs else 0:.1f} per patch page); "
                  f"major median {q(mj, .5)}, max {max(mj)}, "
                  f"{sum(mj) / (sum(i['secs'] for i in fis) / 3600 or 1):.0f} an hour")
            print(f"  page faults during saves: minor {sum(i['J'][10] for i in fis)}, "
                  f"major {sum(i['J'][11] for i in fis)}")
        wws = [i for i in wis if i["w"] and len(i["w"]) >= 7]
        if wws:
            w = [sum(i["w"][j] for i in wws) for j in range(4)]
            pk = sum(i["J"][4] for i in wws)
            ev = sum(i["J"][0] + i["J"][2] for i in wws)
            lod = [i["w"][6] / 100 for i in wws]
            print("\n== waiting behind other work ==")
            print("  (a task counts as waiting if the serf saw it within 2 ms of"
                  " the last task's end;\n   the bound on a peek's wait is the"
                  " time from the run's start to when it was seen)")
            cpu = sorted(set(i["w"][7] for i in wws if len(i["w"]) > 7))
            print(f"  host: {'/'.join(str(c) for c in cpu) or '?'} processors; "
                  f"load average median "
                  f"{q(lod, .5):.2f}, p90 {q(lod, .9):.2f}, max {max(lod):.2f}")
            print(f"  peeks that followed work at once: {w[0]} of {pk} "
                  f"({pct(w[0], pk).strip()})")
            if w[0]:
                print(f"    bound on their wait, ms: mean {w[1] / 1e3 / w[0]:.2f}, "
                      f"longest {max(i['w'][2] for i in wws) / 1e3:.1f}")
            print(f"  events that followed work at once: {w[3]} of {ev} "
                  f"({pct(w[3], ev).strip()})")
            run = [i["w"][4] / 1e6 for i in wws]
            lpk = [i["w"][5] / 1e3 for i in wws]
            print(f"  longest run of work in an interval, seconds: median "
                  f"{q(run, .5):.2f}, p90 {q(run, .9):.2f}, max {max(run):.2f}")
            print(f"  longest peek in an interval, ms: median {q(lpk, .5):.1f}, "
                  f"p90 {q(lpk, .9):.1f}, max {max(lpk):.1f}")
        cws = [i for i in wis if i["c"] and len(i["c"]) >= 4 and i["c"][0]]
        if cws:
            c = [sum(i["c"][j] for i in cws) for j in (0, 1, 3)]
            eus = sum(i["J"][1] for i in cws)
            print("\n== effects held for the log ==")
            print("  (from an event's computing to its effects' release: the commit,"
                  "\n   and any task the serf ran before it saw the commit)")
            print(f"  events released: {c[0]}, {c[0] / c[2] if c[2] else 0:.2f} at a time")
            print(f"  held, ms: mean {c[1] / 1e3 / c[0]:.2f}, longest "
                  f"{max(i['c'][2] for i in cws) / 1e3:.1f}")
            print(f"  held against computed: {c[1] / 1e6:.1f} s against {eus / 1e6:.1f} s "
                  f"({c[1] / eus if eus else 0:.2f} to 1)")
        lws = [i for i in wis if i["l"] and len(i["l"]) >= 13 and i["l"][0]]
        if lws:
            l = [sum(i["l"][j] for i in lws) for j in range(13)]
            secs = sum(i["secs"] for i in lws)
            eus = sum(i["J"][1] for i in lws if i["J"])
            lon = [i["l"][4] / 1e3 for i in lws]
            print("\n== commits to the event log ==")
            print("  (the write on the disk thread: the transaction and its syncs)")
            print(f"  commits: {l[0]}, {l[1] / l[0]:.2f} events and "
                  f"{l[2] / l[0]:.0f} bytes each"
                  + (f", {l[0] / secs:.2f} a second" if secs else ""))
            print(f"  write, ms: mean {l[3] / 1e3 / l[0]:.2f}; longest in an interval: "
                  f"median {q(lon, .5):.1f}, p90 {q(lon, .9):.1f}, max {max(lon):.1f}")
            print(f"  writing against computing: {l[3] / 1e6:.1f} s against "
                  f"{eus / 1e6:.1f} s ({l[3] / eus if eus else 0:.2f} to 1)")
            print("  commits by events in the batch: " + ", ".join(
                f"{n}: {l[5 + j]}" for j, n in enumerate(
                    ("1", "2", "3-4", "5-8", "9-16", "17-32", "33-64", "65+"))
                if l[5 + j]))
        if wws and any(i["v"] for i in wws):
            vs = defaultdict(lambda: [0, 0, 0, "-"])
            for i in wws:
                for k, v in i["v"].items():
                    vs[k][0] += v[0]; vs[k][1] += v[1]
                    if v[2] >= vs[k][2]:
                        vs[k][2] = v[2]; vs[k][3] = v[3]
            tot = sum(v[1] for v in vs.values())
            print("\n== events by vane ==")
            print(f"  {'vane':<6}{'events':>10}{'seconds':>10}{'of events':>11}"
                  f"{'ms each':>10}{'longest s':>11}  its card")
            for k, v in sorted(vs.items(), key=lambda kv: -kv[1][1]):
                print(f"  {k:<6}{v[0]:>10}{v[1] / 1e6:>10.1f}{pct(v[1], tot):>11}"
                      f"{v[1] / 1e3 / v[0]:>10.2f}{v[2] / 1e6:>11.2f}  %{v[3]}")
        if wws:
            xs = defaultdict(lambda: [0, 0, 0])
            for i in wws:
                for k, v in i["x"].items():
                    if len(v) == 3:
                        for j in range(3):
                            xs[k][j] += v[j]
            ev = sum(i["J"][0] + i["J"][2] for i in wws)
            n = sum(v[0] for v in xs.values())
            print("\n== events whose first attempt failed ==")
            print(f"  {n} of {ev} events ({pct(n, ev).strip()}); only exit is"
                  " deterministic")
            if xs:
                print(f"  {'cause':<8}{'events':>10}{'seconds':>10}{'recovered':>11}")
                for k, v in sorted(xs.items(), key=lambda kv: -kv[1][0]):
                    print(f"  {k:<8}{v[0]:>10}{v[1] / 1e6:>10.1f}{v[2]:>11}")
        #  the interval so far, at each power of two tasks
        by_n = defaultdict(list)
        for i in wis:
            for s in i["Q"]:
                by_n[s[0]].append(s)
        if by_n:
            print("  within an interval, after N tasks (medians; intervals that got that far):")
            print(f"  {'tasks':>10}{'intervals':>11}{'event s':>10}{'peek s':>9}"
                  f"{'dirty pages':>13}{'dirty MB':>10}{'p90 pages':>11}")
            for n in sorted(by_n):
                ss = by_n[n]
                dit = [s[5] for s in ss]
                print(f"  {n:>10}{len(ss):>11}{q([s[2] for s in ss], .5) / 1e6:>10.2f}"
                      f"{q([s[4] for s in ss], .5) / 1e6:>9.2f}"
                      f"{q(dit, .5):>13}{q(dit, .5) * 16 / 1024:>10.1f}{q(dit, .9):>11}")

    kis = [i for i in intervals if i["Q0"] and i["G"] and i["Y"]]
    if kis and any(i["G"][0] for i in kis):
        k = [sum(i["Q0"][j] for i in kis) for j in range(6)]
        kg = sum(i["G"][1] for i in kis); kc = sum(i["G"][4] for i in kis)
        kw = sum(i["G"][0] for i in kis) or 1
        ya = sum(i["Y"][0] for i in kis); yp = sum(i["Y"][1] for i in kis)
        print("\n== deferral and alignment by kind ==")
        print("  (atoms that fit a word at 64 bits are allocated, and counted, at 32)")
        print(f"  deferred gains: atoms {k[0]} ({pct(k[0], kg).strip()}), "
              f"{pct(k[1], k[0]).strip()} cancelled; cells {kg - k[0]}, "
              f"{pct(kc - k[1], kg - k[0]).strip()} cancelled")
        print(f"  alignment's references: atoms {k[2]} ({pct(k[2], ya).strip()}), "
              f"{pct(k[3], k[2]).strip()} at the same position; cells {ya - k[2]}, "
              f"{pct(yp - k[3], ya - k[2]).strip()}")
        print(f"  home nouns referenced from effects (not in the alignment walk): "
              f"{k[4] / kw:.0f} per window, {pct(k[5], k[4]).strip()} atoms")

    cis = [i for i in intervals if i["C"]]
    if cis:
        rec = sum(i["C"][0] for i in cis)
        tasks = sum(i["tasks"] for i in cis)
        byc = sum(i["C"][1] for i in cis)
        han = sum(i["C"][2] for i in cis)
        #  older logs, from the on-loom set's periodic prune
        pre = sum(i["C"][3] for i in cis if len(i["C"]) > 4)
        pru = sum(i["C"][4] for i in cis if len(i["C"]) > 4)  # zeros in newer logs
        print("\n== u3m_reclaim() ==")
        print(f"  reclaims: {rec}   tasks per reclaim: {tasks / rec if rec else 0:.0f}")
        cap = sum(i["C"][5] for i in cis if len(i["C"]) > 6)
        if any(len(i["C"]) > 6 for i in cis):
            capn = sum(i["C"][6] for i in cis if len(i["C"]) > 6)
            print(f"  bytecode cap clears: {cap}"
                  + (f", {capn / cap:.0f} programs each" if cap else ""))
        if rec:
            print(f"  per reclaim: bytecode entries cleared {byc / rec:.0f}, "
                  f"hank entries cleared {han / rec:.0f}")
        if rec and pre:
            print(f"  dedup prune: {pre / rec:.0f} entries before, "
                  f"{pru / rec:.0f} removed ({pct(pru, pre).strip()})")

    pis = [i for i in intervals if i["P"]]
    if pis:
        tasks = sum(i["tasks"] for i in pis)
        cmp = sum(i["P"][4] for i in pis)
        add = sum(i["P"][5] for i in pis)
        print("\n== bytecode programs (home road) ==")
        print("  per snapshot:     programs       bytes   dead keys   looked up")
        for lab, f in (("first", lambda v: v[0]), ("median", lambda v: sorted(v)[len(v) // 2]),
                       ("max", max), ("last", lambda v: v[-1])):
            row = [f([i["P"][k] for i in pis]) for k in range(4)]
            print(f"  {lab:<14}{row[0]:>12}{row[1]:>12}{row[2]:>12}{row[3]:>12}")
        last = pis[-1]["P"]
        print(f"  last: {last[1] / last[0] if last[0] else 0:.0f} bytes per program, "
              f"{pct(last[2], last[0]).strip()} with a dead key, "
              f"{pct(last[3], last[0]).strip()} looked up in the last interval")
        print(f"  compiled: {cmp} ({cmp / tasks if tasks else 0:.2f} per task); "
              f"added to the home table: {add} ({add / tasks if tasks else 0:.2f} per task)")
    his = [i for i in intervals if i["H"]]
    if his:
        cel = [i["H"][1] for i in his]
        scel = sorted(cel)
        mib = lambda b: f"{b / (1 << 20):.0f} MB"
        add = sum(i["H"][3] for i in his)
        dele = sum(i["H"][4] for i in his)
        tasks = sum(i["tasks"] for i in his)
        print("\n== home-road hashcons set ==")
        print(f"  cells: min {scel[0]}, median {scel[len(scel) // 2]}, max {scel[-1]}, "
              f"first {cel[0]}, last {cel[-1]}")
        print(f"  atoms: last {his[-1]['H'][0]}   "
              f"memory: first {mib(his[0]['H'][2])}, last {mib(his[-1]['H'][2])}")
        print(f"  added {add}, removed {dele} "
              f"({add / tasks if tasks else 0:.1f} and {dele / tasks if tasks else 0:.1f} per task)")
    dis = [i for i in intervals if i["D"]]
    if dis:
        D = [sum(i["D"][k] for i in dis) for k in range(7)]
        last = dis[-1]["D"]
        tasks = sum(i["tasks"] for i in dis)
        pro = sum(D[0:3])
        hit = sum(D[3:7])
        per = lambda x: f"{x / tasks if tasks else 0:.1f}"
        print(f"  probes: {pro} ({per(pro)} per task): road-exit take {D[0]}, "
              f"the pass after it {D[1]}, u3m_sole_try {D[2]}")
        print(f"  hits: {hit} ({pct(hit, pro).strip()} of probes), by the member's origin:")
        for name, c in zip(["added since the last rebuild", "caches (per for byc)",
                            "warm jet state (war bas hot)", "cold state alone (cod)"],
                           D[3:7]):
            print(f"    {name:<30}{c:>12}  {pct(c, hit)}")
        cel = dis[-1]["H"][1] if dis[-1]["H"] else 0
        if last[7]:
            print(f"  cell buckets: {last[7]} ({pct(cel, last[7]).strip()} full)")
        pgs = [i["D"][8] for i in dis]
        if any(pgs):
            sp = sorted(pgs)
            print(f"  pages an on-loom cell table would write per interval "
                  f"(by home bucket): median {sp[len(sp) // 2]}, max {sp[-1]}")
        #  the compact table (not in logs from verstable builds)
        tab = [i["D"] for i in dis if len(i["D"]) == 17]
        if tab:
            T = [sum(d[k] for d in tab) for k in range(11, 16)]
            print(f"  compact table: {T[0] / pro if pro else 0:.2f} buckets visited "
                  f"and {T[1] / pro if pro else 0:.2f} members compared per probe; "
                  f"resizes {T[2]} between events, {T[3]} at the limit "
                  f"({T[4] / 1000:.0f} ms); largest distance {max(d[16] for d in tab)}")
    if rebuilds:
        n = sum(h[5] for h, _ in rebuilds)
        ms = sum(h[6] for h, _ in rebuilds)
        print(f"  rebuilds: {n}, mean {ms / n:.0f} ms")
        h, d = rebuilds[-1]
        if d:
            print(f"  last rebuild, page faults: {d[9]} major, {d[10]} minor")
        last = h[7:]
        tot = sum(last)
        names = ["per", "for", "byc", "war", "bas", "hot", "cod"]
        print("  last rebuild, cells added by root (in walk order; shared cells"
              " count once, so cod counts only what it alone reaches):")
        for name, c in zip(names, last):
            print(f"    {name:<6}{c:>12}  {pct(c, tot)}")
    gis = [i for i in intervals if i["G"]]
    if gis and any(i["G"][0] for i in gis):
        win, gan, nou, _, can, spl, rit, ent, shr = (
            sum(i["G"][j] for i in gis) for j in range(9))
        mx = max(i["G"][3] for i in gis)
        print("\n== deferred gains across the state swap ==")
        print(f"  windows: {win}   gains deferred: {gan} "
              f"({gan / win if win else 0:.0f} per window, on {nou / win if win else 0:.0f} nouns)")
        print(f"  cancelled by a lose: {can}  {pct(can, gan)}")
        print(f"  written at close: {rit}  {pct(rit, gan)}  on {ent} nouns")
        print(f"  written directly, table at its cap: {spl}  {pct(spl, gan + spl)}")
        print(f"  most nouns pending in one window: {mx}   table shrinks: {shr}")
    vis = [i for i in intervals if i["V"]]
    if vis and any(any(i["V"]) for i in vis):
        v = [sum(i["V"][j] for i in vis) for j in range(6)]
        print("\n== grabs asked for by u3o_check_corrupt ==")
        print(f"  asked: {v[0]} by a signal recovered on the home road, "
              f"{v[1]} by an overflow with signals held, "
              f"{v[2]} by a full home lose list")
        print(f"  grabs run: {v[3]}   time: {v[4]} ms"
              f" ({v[4] / v[3] if v[3] else 0:.0f} ms each,"
              f" longest interval {max(i['V'][4] for i in vis)} ms)")
        print(f"  words freed as leaks: {v[5]}")
    yis = [i for i in intervals if i["Y"]]
    if yis and any(i["Y"][0] for i in yis):
        y = [sum(i["Y"][j] for i in yis) for j in range(3)]
        print("\n== new arvo state's alignment with the old ==")
        print(f"  home nouns referenced from the new state's new cells: {y[0]}")
        print(f"    same noun at the same position in the old state: {y[1]}  {pct(y[1], y[0])}")
        print(f"      and below old cells with a refcount of 1: {y[2]}  {pct(y[2], y[0])}")
    wis = [i for i in intervals if i["W"]]
    xis = [i for i in intervals if i["X"]]
    if (wis and any(any(i["W"]) for i in wis)) or (xis and any(any(i["X"]) for i in xis)):
        tasks = sum(i["tasks"] for i in intervals)
        per = lambda x: f"{x / tasks if tasks else 0:.2f}"
        print("\n== unification of home values on inner roads ==")
        if wis:
            w = [sum(i["W"][j] for i in wis) for j in range(5)]
            print(f"  merges on senior inner roads: {w[0]}")
            g = w[1]
            print(f"  give-ups, no road could merge: {g} ({per(g)} per task)")
            for name, c in (("written, outside home memory", w[2]),
                            ("written, in home memory", w[3]),
                            ("not written: home write refused", w[4])):
                print(f"    {name:<36}{c:>12}  {pct(c, g)}")
        if xis:
            x = [sum(i["X"][j] for i in xis) for j in range(11)]
            x[3] = max(i["X"][3] for i in xis)
            x[8] = max(i["X"][8] for i in xis)
            for name, o in (("home", 0), ("inner", 5)):
                print(f"  {name} lose list: {x[o]} put, {x[o + 1]} leaked (full), "
                      f"{x[o + 2]} lost after takes (most at one exit: {x[o + 3]}), "
                      f"{x[o + 4]} left by interrupted exits")
            print(f"  inner entries copied up a road at an exit: {x[10]}")
    iis = [i for i in intervals if i["I"]]
    if iis and any(any(i["I"]) for i in iis):
        e = [sum(i["I"][j] for i in iis) for j in range(6)]
        print("\n== canonicalizing on inner roads (u3m_sole_try) ==")
        print(f"  calls: home road {e[0]}, inner roads {e[1]}")
        print(f"  junior cells walked: {e[2]}   visited-set hits: {e[3]}")
        print(f"  home-set probes from inner roads: {e[4]}, hits {e[5]} {pct(e[5], e[4])}")
    zis = [i for i in intervals if i["Z"]]
    if zis and any(any(i["Z"]) for i in zis):
        z = [sum(i["Z"][j] for i in zis) for j in range(5)]
        top = max(zis, key=lambda i: i["Z"][5])["Z"]
        print("\n== exits to home: canonicalizing take ==")
        print(f"  junior nouns looked up {z[0]}, found a member {z[1]}  {pct(z[1], z[0])}")
        print(f"  taken nouns canonicalized after the takes: {z[2]}")
        print(f"  time, ms: takes {z[3] / 1000:.1f}, pins and drain {z[4] / 1000:.1f}; "
              f"total {(z[3] + z[4]) / 1000:.1f}")
        print(f"  most members added at one exit, before its drain: {top[5]} "
              f"(set then {top[6]}, {pct(top[5], top[6])})")
        m = [sum(i["Z"][j] for i in zis) for j in range(7, 18)]
        if any(m):
            most = max(i["Z"][9] for i in zis)
            print("\n== the pass after an exit home's takes (u3m_sole_mend) ==")
            print(f"  exits with a pass: {m[0]}   time, ms: {m[1] / 1000:.1f} "
                  f"(of the takes' {z[3] / 1000:.1f}), most at one exit {most / 1000:.1f}")
            print(f"  {'noted by the take of':<22}{'slots repointed':>17}{'words freed at once':>21}")
            for k, n in enumerate(("jet state", "bytecode", "persistent memo", "ford memo")):
                print(f"  {n:<22}{m[3 + k]:>17}{m[7 + k]:>21}")
            print(f"  {'all':<22}{sum(m[3:7]):>17}{sum(m[7:11]):>21}")
    sis = [i for i in intervals if i["z"]]
    if sis and any(any(i["z"]) for i in sis):
        z = [sum(i["z"][j] for i in sis) for j in range(11)]
        most = max(i["z"][11] for i in sis)
        roads = z[0] + z[1] + z[2]
        exits = sum(z[5:9])
        print("\n== sand zones of inner roads ==")
        print(f"  roads leapt to with zones on: {roads}; zones opened {z[0]}  {pct(z[0], roads)}")
        print(f"    no zone: too deep {z[1]}, too little room {z[2]}")
        print(f"  zones filled: {z[3] + z[4]}  {pct(z[3] + z[4], z[0])} of opened")
        print(f"    a sand allocation found no room: {z[3]}")
        print(f"    counted blocks beside the zone outgrew it: {z[4]}")
        print(f"  exits from a road with a zone: {exits}")
        for name, c in (("used under 1/8", z[5]), ("used under 1/2", z[6]),
                        ("used 1/2 or more, with room", z[7]), ("filled", z[8])):
            print(f"    {name:<32}{c:>12}  {pct(c, exits)}")
        print(f"  sand in use at exits: {pct(z[10], z[9])} of the zones' words")
        print(f"  most sand in use at one exit with room: {most} words")
    names = sorted({n for i in intervals for n in i["N"]})
    if names:
        print("\n== cribs ==")
        print(f"  {'crib':<22}{'cap now':>10}{'largest':>10}{'ceiling':>10}"
              f"{'peak':>10}{'grows':>8}{'shrinks':>8}{'clr-log':>9}{'clr-drop':>9}"
              f"{'at-ceil':>9}")
        for n in names:
            rows = [i["N"][n] for i in intervals if n in i["N"]]
            c = rows[-1]
            print(f"  {n:<22}{c[0]:>10}{max(r[1] for r in rows):>10}{c[2]:>10}"
                  f"{max(r[3] for r in rows):>10}{sum(r[4] for r in rows):>8}"
                  f"{sum(r[5] for r in rows):>8}{sum(r[6] for r in rows):>9}"
                  f"{sum(r[7] for r in rows):>9}{sum(r[8] for r in rows):>9}")

    # ---- formula / battery identity ----------------------------------------
    have_b = any(i["B"] for i in intervals)
    if not have_b:
        return
    print("\n== bytecode lookups (_n_find), by formula pointer ==")
    print("  ptr = table key is this formula; copy = table key is an equal formula")
    print("  elsewhere (cur: formula on the current road, sen: formula senior to it)")
    names = ["cur-ptr", "cur-copy/cur", "cur-copy/sen",
             "anc-ptr", "anc-copy/cur", "anc-copy/sen", "miss"]
    for road in ("home", "inner"):
        for src in ("nock2", "site"):
            v = [sum(i["B"].get((road, src), (0,) * 7)[j] for i in intervals)
                 for j in range(7)]
            t = sum(v)
            if not t:
                continue
            print(f"  {road}/{src}: total {t}")
            for name, n in zip(names, v):
                print(f"    {name:<16}{n:>14}  {pct(n, t)}")
    print("\n== call-site battery checks (_cj_site_lock) ==")
    names = ["same pointer", "copy, on road", "copy, senior", "different", "empty site"]
    for road in ("home", "inner"):
        v = [sum(i["L"].get(road, (0,) * 5)[j] for i in intervals) for j in range(5)]
        t = sum(v)
        if not t:
            continue
        print(f"  {road}: total {t}")
        for name, n in zip(names, v):
            print(f"    {name:<16}{n:>14}  {pct(n, t)}")


if __name__ == "__main__":
    main()
