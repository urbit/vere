# Candidate fixes measured with latom: macOS arm64, 2026-12-10

One night of using the suite as a fitness function. Each candidate is a local branch off `develop` at `71e9a2eda8`; none is pushed. Raw rows are in the `.jsonl` files beside this one (the file name is the label). Baseline numbers for `develop` are in `../2026-12-09-develop-71e9a2e-macos-arm64/`, plus the fresh `base-64-loom34` and `rep-develop` here.

Machine: Apple M4 Pro, 24 GB, macOS 27.2.1. All 64-bit, ReleaseFast. One run per cell unless a range is given. Tests at 2 GB and up ran with the machine in swap: their outcomes are reliable, their times and memory peaks are not.

## Branches

| Branch | At | What it is |
|---|---|---|
| `ml/latom-prs` | `6ac34860fb` | merge of the open fix branches: `ml/unix-sync` (#1229), `ml/newt-send-pieces` (#1253), `ml/conn-reply-flush` (#1248), `ml/mesa-auth-before-alloc` (#1228), `ml/mesa-last-leaf` (#1227), `ml/http-content-length` (#1226) |
| `ml/latom-loom-defaults` | `68d5c17090` | 64-bit serf loom defaults to 16 GB; loom mappings are `MAP_NORESERVE` |
| `ml/latom-http-large` | `e64d2de5cb` | request body cap raised on 64-bit; a response body is sent in parts of at most 1 GB |
| `ml/latom-cttp-large` | `f6ca439c94` | Iris: an oversized response fails the request with a 504, where it killed the king; 2 GB cap lifted on 64-bit; one body copy removed |
| `ml/latom-etch-once` | `b7abb98f21` | the event log buffer is serialized once (removes one copy of each event) |
| `ml/latom-hash-in-place` | `f46862a0f6` | sha-256/512, keccak and blake3 jets hash the atom in place |
| `ml/latom-unix-newdir` | `351d0eeba0` | files in a directory new to the mount are read once, not twice (found tonight; on top of `ml/unix-sync`) |
| `ml/latom-all` | `6d79d0ce5e` | everything above merged |
| `ml/latom-unix-echo` | `2998a9c353` | when clay sends a committed file back, don't reread it from disk to learn it is unchanged (on top of `ml/latom-unix-newdir`) |
| `ml/latom-all-echo` | (merge) | `ml/latom-all` plus the echo change; not in `ml/latom-all` |
| `ml/latom-ipc-file` | `885eea4216` | **prototype, not for merging**: king/serf messages of 1 MiB or more go by a spool file the receiver maps, not through the pipe |
| `ml/latom-all-ipc` | `52e6172a09` | `ml/latom-all` plus the prototype |

## Limits: `develop` against `ml/latom-all`

Large loom on both sides (`--loom 34` or `36`), so the loom is not what stops anything.

| Scenario | `develop` | `ml/latom-all` | What stops `ml/latom-all` |
|---|---|---|---|
| `http-upload` | 512M, refused at 1G | 1.9G, 413 at 2G | macOS rejects a single `read()` of 2 GB, which is what h2o does past about 2 GB; the cap sits just under it. On Linux the cap is just under 4 GB (not run) |
| `http-download` | 1G, crash at 2G | 3.8G, refused at 4G | the 4 GB frame between serf and king; logged, ship stays up, client gets a 504 |
| `http-range` | 1G, file not committable at 2G | 3G (largest tried) | bounded by `clay-commit` |
| `iris-fetch` | 1G, crash at 2G | 3.8G, 504 at 4G | cttp's own limit, set from the frame |
| `clay-commit` | under 1G for a first commit (see below); 1G otherwise; 2G skipped | 3.8G, refused at 4G | the 4 GB frame: `lord: event too large to send`; ship stays up, the commit does not happen |
| `clay-mount` | 1G | 3G (largest tried) | the whole desk goes in one effect, so the sum of its files must fit the 4 GB frame |
| `conn-arg` | 1G, crash at 2G | 3.8G, unframeable at 4G | the 32-bit frame length |
| `conn-result` | 4K, truncated at 64K | 3.8G, refused at 4G | the 4 GB frame; the client is left waiting |

Every local path on `ml/latom-all` now ends at the same wall, the 4 GB frame, except upload on macOS. None of them takes the ship down.

With **default flags** (`all-64-default`), `ml/latom-all` passes the whole suite to 1 GB on every local path. `develop` with default flags hangs at 512 MB (`bail: meme`).

The network scenarios are unchanged by any of this: Ames about 0.25 MB/s, Mesa to 128 MB and never 256 MB, and the unexplained delay of about 108 s on a 128 MB Mesa poke is still there.

## A bug found on the way: files in a new directory are read twice

When a commit finds a directory that is new to the mount, `_unix_update_dir` updates it as soon as it is watched and then again with its siblings. Every file in it is read, mugged and put in the `%into` event twice. Clay drops the duplicate and the event log's jam shares it, so nothing on disk shows it. The king's jam for the pipe is by pointer, so the event crosses at twice the size.

- On `develop`, a first commit of a **1 GB** file into a new directory makes a 2 GB event, the pipe write is rejected, and **the ship crashes** (`first-commit-develop`). Every earlier "1 GB commit works on `develop`" result had smaller files create the directory first.
- On `ml/latom-prs` and the first build of `ml/latom-all`, a first commit of 2 GB made an event of 4 GiB + 128 bytes and was refused by the frame cap.
- With `ml/latom-unix-newdir`, the first 1 GB commit takes 9.6 s, and commits work to 3.8 GB.

This also means the **first size** of every `clay-commit`, `clay-mount`, `http-range` and `clay-remote-*` row measured before this fix carried double the king memory and pipe traffic.

## Cost: `develop` against `ml/latom-all` against the prototype

Three passes each, `--loom 34`, range over the passes. Times in seconds, peaks in MB. Commit at 256 MB is a first commit into a new directory.

| Scenario | Size | `develop` time | `all` time | `all`+ipc time | `develop` serf | `all` serf | `develop` king | `all` king | `all`+ipc king |
|---|---|---|---|---|---|---|---|---|---|
| `clay-commit` | 256M | 4.32–4.49 | 3.81–3.93 | 3.52–3.63 | 2,680–2,684 | 1,630–1,631 | 1,748 | 1,234–1,237 | 1,486–1,488 |
| `clay-commit` | 512M | 5.59–6.25 | 5.31–6.26 | 4.76–5.76 | 5,240–5,246 | 3,935–3,936 | 1,748–2,517 | 2,706–3,030 | 2,655–3,537 |
| `iris-fetch` | 256M | 0.67–0.73 | 0.64–0.69 | 0.48–0.56 | 1,522–1,635 | 1,349–1,352 | 1,015–1,039 | 1,038–1,039 | 1,038 |
| `iris-fetch` | 512M | 1.19–1.27 | 1.11–1.22 | 0.68–0.98 | 3,571–3,684 | 2,886–2,889 | 1,870–1,894 | 1,893–1,894 | 1,893 |
| `conn-arg` | 256M | 0.65–0.86 | 0.69–0.83 | 0.50–0.56 | 1,284–1,432 | 1,149–1,150 | 701–725 | 723–724 | 718–720 |
| `conn-arg` | 512M | 1.40–1.57 | 1.33–1.60 | 1.15–1.34 | 3,078–3,224 | 2,430–2,431 | 1,486–1,493 | 1,492 | 1,486–1,488 |
| `http-upload` | 256M | 0.58–0.65 | 0.60–0.63 | 0.42–0.44 | 1,438 | 1,022–1,158 | 991–995 | 961–993 | 988–989 |
| `http-upload` | 512M | 1.12–1.16 | 1.07–1.11 | 0.65–0.99 | 3,221 | 2,293–2,430 | 2,015–2,019 | 1,986–2,017 | 2,013–2,014 |
| `http-download` | 256M | 0.40–0.45 | 0.39–0.45 | 0.25–0.34 | 1,392–1,393 | 1,367–1,369 | 475–974 | 468–981 | 229–720 |
| `http-download` | 512M | 0.65–0.73 | 0.62–0.73 | 0.37–0.54 | 2,670–2,671 | 2,645–2,647 | 1,750–2,260 | 1,911–2,261 | 1,486–1,488 |

Reading it:

- **`ml/latom-all` does not make anything faster to speak of.** Times are within the run-to-run range of `develop`, except the first commit (about 0.5 s less, from not reading the file twice).
- **It lowers the serf's peak on every inbound path** by 0.3 to 1.3 GB at these sizes: about 1.3 GB of 5.2 GB on a 512 MB commit, 0.7 GB of 3.6 GB on a 512 MB fetch, 0.8 GB of 3.2 GB on a 512 MB upload. That is the event-log copy and the hash copy going away.
- **It does not lower the king's peak.** Nothing in stage 0 touches the king's copies.
- **The prototype is where time moves:** 20 to 45% less on the pipe-bound paths (`iris-fetch`, `conn-arg`, `http-upload`, `http-download`), and a lower king peak on download (1.5 GB against 1.9 to 2.3 GB at 512 MB). It changes no limit and removes no jam or cue.

## The commit echo

`ml/latom-unix-echo`, measured as `ml/latom-all-echo` against `ml/latom-all`, three passes each, `--loom 34` (`rep-all-echo`, `rep1g-all`):

| Commit | `all` time | `all`+echo time |
|---|---|---|
| 256M | 3.86–4.09 s | 3.80–4.08 s |
| 512M | 5.34–5.82 s | 5.11–6.08 s |
| 1G | 11.81–12.71 s | 9.47–10.22 s |

About 2.3 s less on a 1 GB commit; nothing measurable at 256 MB or 512 MB. Peaks did not move outside their run-to-run range. Change detection was checked on a ship in eight cases, including two rewrites of a file at the same size within one second; all were picked up. This removes only the king's reread: Clay still sends the file back, and the serf still jams it and the king still cues it. Stopping that needs Clay to not send it.

## Each candidate alone

`--loom 34` unless stated; baseline is `base-64-loom34`, same night, quiet machine.

| Candidate | Result |
|---|---|
| `ml/latom-loom-defaults`, **no flags** (`loomdef-64-default`) | commit, mount, range and fetch all work at 512 MB and 1 GB. `develop` with no flags hangs at 512 MB. On the 7 GB Linux host it boots with no flags and passes the suite to 256 MB, where `develop` 64-bit does not start (see `../2026-12-10-candidates-linux-x86_64/`) |
| `ml/latom-http-large` (`http-64-loom34`) | upload: 1 GB in 2.2 s, 1.9 GB in 7.0 s, 2 GB gets a 413. Download unchanged at 1 GB; at 2 GB and up it needs the pipe fix too, measured in `ml/latom-all` |
| `ml/latom-cttp-large` (`cttp-64-loom34`) | no change at 256 MB or 1 GB. Its effect is at 2 GB and up, measured in `ml/latom-all`: 2 GB in 6.9 s, 3.8 GB in 16 s, 4 GB a 504 |
| `ml/latom-etch-once` (`etch-once-64-loom34`) | serf peak down by about one payload on fetch, conn and upload (1 GB fetch: 6.2 GB to 4.9 GB). 1 GB commit 11.8 s to 10.2 s, one run each |
| `ml/latom-hash-in-place` (`hash-64-loom34`) | 1 GB commit 11.8 s to 11.1 s, one run each. Serf peak down one payload at 256 MB; no clear change at 1 GB |
| `ml/latom-prs` (`prs-64-loom36`) | commit, range, conn argument and conn result reach 3 GB (largest tried); mount 2 GB; 2 GB download still fails without `ml/latom-http-large` |

## The Mesa delay: the kernel's two-minute retry

Large Mesa transfers sometimes take about 108 to 121 s where the same size otherwise takes seconds (128 MB poke on macOS; 64 MB poke and 128 MB remote read on Linux). Not fixed, but there is now a likely cause.

- `ames.hoon` has `retry-timer ~m2`, "only used in /mesa/retry and /dead-flow timers", started when the vane initializes.
- The slow transfers finish about two minutes after the ships boot, whatever their size: the delay plus the ship's uptime when the transfer starts comes to roughly 120 s each time.
- So the first attempt at a large transfer is being lost, and the transfer completes when `/mesa/retry` next fires. Smaller transfers complete on the first attempt.

A direct test agrees. The same 128 MB poke on `develop`, started at two different points after launching the ships:

| Started after launch | Took | Finished after launch |
|---|---|---|
| 25 s | 112.2 s | 137 s |
| 95 s | 42.6 s | 138 s |

The transfer ends at the same moment either way, about two minutes after the vane started, not a fixed time after the poke.

What loses the first attempt was not found. The place to look is the serving side while its whole-message scry is still being computed: requests that arrive in that window are dropped, and nothing in the runtime re-serves them when the scry lands. That would also explain why the threshold is lower on the slower Linux host. This is inference from timing and from reading; no packet trace was taken.

## Charts

Drawn by `latom.py plot` from the files in this folder (and, for the candidates, the `develop` baseline folder). Each chart is also an `.svg` here; opened on its own, a marker shows its value on hover.

![Largest payload that worked](limits.svg)

![Wall time by payload size](time.svg)

![Peak memory by payload size](memory.svg)

Reading the memory chart: the multiplier is peak resident memory above freshly booted ships, per byte of payload. Sizes in a sweep run on the same ships, so for scenarios that keep what they are given (`clay-*`), a later size also carries the earlier ones. At 2 GB and up the machine was in swap and resident memory is capped by RAM, so those points read low.

## Caveats

- The candidates were written by subagents that could not boot a ship. What is verified is what this suite and the unit tests exercise. In particular: nothing ran over TLS or HTTP/2, no 32-to-64 migration was run with the new loom default, and the failure paths (a write that fails partway, an oversized Iris response by content-length) ran only where a row above says so.
- `ml/latom-loom-defaults` lets a runaway computation use up to 16 GB before `bail: meme`. Windows keeps the 2 GB default.
- The prototype writes its spool file synchronously on the sender, which stalls the king's event loop for the duration, and leaves a file behind if the receiver dies before reading it.
- Memory peaks are sampled every 100 ms. Single-run peaks at 1 GB varied by more than 1 GB between runs for no visible reason; the three-pass table is the one to trust.
- Nothing here was run on the 32-bit build.
