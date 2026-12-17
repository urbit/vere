# latom: end-to-end large-atom benchmarks

Pushes payloads of increasing size through each I/O path of a fake ship and
records, for every (scenario, size):

- whether the payload arrived whole (`ok`, `fail`, `timeout`, `crash`), or did
  but past a bound on memory or the log (`over`);
- wall time and throughput;
- peak resident memory of the king and the serf;
- growth of the event log.

Each scenario stops at the first size that does not work (an `over` goes
on), so a run finds the
practical limit of every path as well as its cost below that limit.

## Run it

```sh
# build the binary under test
zig build -Doptimize=ReleaseFast            # add -Dvere64=true for 64-bit

# run every scenario up to 1G
tests/latom/latom.py run \
  --bin zig-out/<target>/urbit \
  --pill path/to/brass.pill \
  --label develop-32

# compare runs
tests/latom/latom.py report tests/latom/results/develop-32.jsonl \
                            tests/latom/results/my-branch-32.jsonl

# chart them: limits.svg, time.svg, memory.svg
tests/latom/latom.py plot --title "my branch against develop" --out tests/latom/results \
  --series "develop=tests/latom/results/develop-32.jsonl" \
  --series "my branch=tests/latom/results/my-branch-32.jsonl"
```

Each chart says how a test's time limit is set (by default 120 s plus 1.5 s
per MB of payload, capped at 900 s; see `--timeout-base`, `--timeout-per-mb`
and `--timeout-max`), taking the numbers from the result rows where they
record them. A timeout is drawn on the time chart at the time the test waited,
and labelled with it on the limits chart.

A series can pool several files (`NAME=a.jsonl,b.jsonl`): repeated runs of a
cell are drawn at their median with the range, and a cell counts as working
if any run of it worked. Up to four series.

Useful options:

| Option | Meaning |
|---|---|
| `--only a,b` / `--skip a,b` | choose scenarios (`latom.py list` names them) |
| `--sizes "1M 64M"` | sizes for every scenario, instead of each one's defaults |
| `--max-size 4G` | upper bound for the sweep; the default is `1G` |
| `--urbit-arg=--loom --urbit-arg=34` | extra arguments for `urbit`, repeatable |
| `--work DIR` | scratch directory for piers (default `/tmp/latom-work`) |
| `--fresh` | boot fresh ships for every size, not once per scenario |
| `--timeout-base`, `--timeout-per-mb`, `--timeout-max` | per-test time limit |
| `--max-rss 512`, `--max-log 4` | megabytes a king or serf, or the event log, may grow by in a test; past it the result is `over` |
| `--other-bin URBIT` | the binary of the other word size: `migrate` restarts a ship under it and back |
| `--pier-base DIR` | copy stopped piers `DIR/zod` and `DIR/nec` instead of booting from the pill |
| `--boot-timeout 1800` | seconds a ship has to boot; more when its kernel is built at boot |

### A kernel that is not in the pill

`kernel-jets`, and Mesa past a few hundred megabytes, need a kernel with the
hints for `+build:lss` and `+jam-shax` (the `ml/far` branch of `urbit/urbit`).
Boot the ships from a checkout of it, which takes some minutes, once; then
reuse their piers:

```sh
tests/latom/latom.py run --bin URBIT --pill brass.pill --label boot \
  --urbit-arg=--arvo --urbit-arg=path/to/urbit/pkg/arvo \
  --boot-timeout 1800 --keep --work /tmp/far-base \
  --only mesa-poke --sizes 64K
# stop the ships, then:
tests/latom/latom.py run ... --pier-base /tmp/far-base
```

A pier belongs to the word size that booted it: keep one set for 32-bit and
one for 64-bit.

Requirements: Python 3 (standard library only) and `curl`. Only one run at a
time on a machine: fake galaxies use fixed Ames ports.

**Memory.** A payload costs several times its size in resident memory across
the two processes. The default `--max-size 1G` wants about 10 GB free. Raise it
only on a machine that has the room.

## Scenarios

| Scenario | Path exercised | Ships |
|---|---|---|
| `http-upload` | `curl -T` → Eyre → generator, which answers with the body length | 1 |
| `http-download` | generator makes N bytes → one `%start` response → `curl` | 1 |
| `http-range` | one 4 MiB range of a Clay file through the runtime's `/_~_/` scry path, then the same range again | 1 |
| `iris-fetch` | thread asks Iris for N bytes from a local origin | 1 |
| `clay-commit` | file in the mount → `\|commit` → new revision | 1 |
| `clay-mount` | Clay file → `\|mount` (`%ergo`) → file on disk | 1 |
| `conn-result` | thread produces an N-byte atom → conn socket | 1 |
| `conn-arg` | N-byte atom over the conn socket → thread argument | 1 |
| `ames-poke` | `nec` pokes `zod` with an N-byte atom, peers on the Ames core | 2 |
| `mesa-poke` | the same, peers migrated to the Mesa core | 2 |
| `clay-remote-ames` | `nec` reads an N-byte file from `zod`'s desk | 2 |
| `clay-remote-mesa` | the same over Mesa | 2 |

Every scenario starts from freshly booted ships, so memory figures are not
carried over from one scenario to the next. Within a scenario, sizes run in
ascending order on the same ships, unless `--fresh` is given.

**Use `--fresh` when the memory numbers matter.** Without it, a size's peak
includes whatever the earlier sizes left resident, and for scenarios that keep
what they are given (`clay-*`) it includes the earlier payloads themselves.
With it, every size boots its own ships, at about a minute each.

## What gets installed on the ships

`hoon/` is copied into each ship's `%base` desk through the mount:

- `gen/latom-http.hoon`: an Eyre generator bound at `/latom`.
- `ted/latom-*.hoon`: small threads, run over the conn socket (`%fyrd`), that
  take plain nouns so that no mark is needed for their arguments.

## Reading the numbers

- **King peak / serf peak** are the highest resident sizes seen during the
  test, sampled every 100 ms, on the ship that receives the payload (`zod`).
  A very short test can finish between samples.
- **Peak / size** is the peak resident size of both processes, above their
  size on freshly booted ships, divided by the payload. It is the memory
  multiplier. (A test's own starting size is not used as the baseline: within
  a sweep, the ships still hold what earlier sizes left behind.)
- **Log growth** is the growth of `data.mdb`. The snapshot is not measured:
  it is written on a timer, not by the test.
- **Time** for `clay-commit` runs from `|commit` to the new revision. For
  `clay-mount` it includes rewriting the whole desk.

## Pitfalls found while writing this

- `+fil` is not jetted. Building a payload with it costs about 30 s per MB and
  swamps the path under test. The fixtures use `(dec (bex (mul 8 n)))`.
- `|pass [%a %load %mesa]` does not move existing peers to Mesa, and fake
  galaxies already know each other. The Mesa scenarios migrate with `%mate`.
- Lens must not be used for threads or for dojo expressions with large output:
  a request that does not finish leaves it answering 500 until restart. The
  driver uses lens only for hood generators.
- A desk must be made public (`|public`) before another ship can read it.
- An empty directory in the mount is removed by `|commit`.

## Using it to qualify a release

Run the same configuration on the release candidate and on the previous
release, then `report` both files together. The first table shows, per
scenario, the largest size that worked and what happened above it; the rest
shows time and memory at each size. A release claim of the form "files up to
N over path P" should point at a row in that table.
