# Candidate fixes measured with latom: Linux x86-64, Ryzen 7800X3D, 2026-12-10

The same host as `../2026-12-10-develop-71e9a2e-linux-x86_64-7800x3d/`, which is the baseline here and describes the machine and the method in full. Raw rows are in the `.jsonl` files beside this one; the tables at the end are `latom.py report` over them. The branches are described in `../2026-12-10-candidates-macos-arm64/`.

Machine: AMD Ryzen 7 7800X3D (8 cores, 16 threads), 93 GB RAM, 102 GB swap file, Ubuntu 22.04.5, Linux 6.8.0-136, ext4 on NVMe; `/tmp` on the same disk, not tmpfs. Static `x86_64-linux-musl` binaries, ReleaseFast, built on this host with zig 0.15.2. Swap: one run swapped out about 239 MB (see the caveats), the others at most 23 pages; the baseline folder has every run's swap and load record.

| Branch | Commit | Binary (`--version`, sha256) |
|---|---|---|
| `develop` (baseline) | `71e9a2eda8` | `urbit 5.0-0000000 once (64-bit)` `5c62652b…ac4bf4f6`; `(32-bit)` `57a54d21…95827ec3` |
| `ml/latom-all` | `6d79d0ce5e`, on `71e9a2eda8` | `urbit 5.0-0000000 once (64-bit)` `52bcd9ec…7341e655`; `(32-bit)` `fbab8f47…5c0d9d6b` |
| `ml/latom-all-ipc`, the prototype | `52e6172a09`: `ml/latom-all` plus `885eea4216` (newt: send large king↔serf messages as spool files) | `urbit 5.0-0000000 once (64-bit)` `5648e1b5…eef56496` |

| File | Branch | Flags | Sweep | Passes |
|---|---|---|---|---|
| `all-64-default.jsonl` | `ml/latom-all`, 64-bit | none | every scenario, to 1 GB | one |
| `all-64-loom36.jsonl` | `ml/latom-all`, 64-bit | `--loom 36` | every scenario, to 4 GB | one |
| `all-64-loom36-3g.jsonl` | `ml/latom-all`, 64-bit | `--loom 36` | the eight single-ship scenarios at 3G and 3900M | one |
| `all-32-default.jsonl` | `ml/latom-all`, 32-bit | none | every scenario, to 1 GB | one |
| `all-64-loom36-fresh-{1,2,3}.jsonl` | `ml/latom-all`, 64-bit | `--loom 36 --fresh` | seven local scenarios at 256M, 1G, 2G | three |
| `all-ipc-64-loom36-fresh-{1,2,3}.jsonl` | prototype, 64-bit | `--loom 36 --fresh` | the same | three |
| `all-32-fresh.jsonl` | `ml/latom-all`, 32-bit | `--fresh` | the same seven at 64M, 256M | one |

**One run or three.** The time-and-memory table below is the median of three `--fresh` passes per branch. Every limit, every 32-bit number and every network number is from one run.

## Largest size that worked: `ml/latom-all`

"Largest tried" means the sweep ended without a failure. Notes quote the ship log lines the suite recorded. The prototype was run only in the `--fresh` set, where every cell to 2G worked.

| Scenario | 64-bit, default flags | 64-bit, `--loom 36` (sweep, then 3G and 3900M) | 32-bit, default flags |
|---|---|---|---|
| `http-upload` | 1G (largest tried) | **3900M**; 4G: `request entity is too large 413` | 256M; 512M: crash |
| `http-download` | 1G (largest tried) | 3900M; 4G: `15 504`, log `mars: event 108: effects too large to send (4294967519 bytes, past the cap of 4294967295): dropped` | 256M; 512M: crash, `pier: serf unexpectedly shut down` |
| `http-range` | 1G (largest tried) | 3900M (largest tried) | 256M; 512M: crash |
| `iris-fetch` | 1G (largest tried) | 3900M; 4G: `got 0 bytes`, log `http: fail (14, 504): response body too large: 4294967296 bytes, past the limit of 4293918719` | 256M; 512M: `got 0 bytes`, log `http: fail (11, 504): response body too large: 536870912 bytes, past the limit of 536870904` |
| `clay-commit` | 1G (largest tried) | 3900M; 4G: timeout, log `unix: %into event on /sync/0v1o.ppp4s failed` | 256M; 512M: crash |
| `clay-mount` | 1G (largest tried) | 3G; 3900M: `HTTP Error 504: gateway timeout`, log `mars: event 135: effects too large to send (7314860040 bytes, past the cap of 4294967295): dropped`; 4G: timeout, log `unix: %into event on /sync/0v15.pu7d9 failed` | 256M; 512M: crash |
| `conn-result` | 1G (largest tried) | 3900M; 4G: timeout, log `mars: event 132: effects too large to send (4294967348 bytes, past the cap of 4294967295): dropped` | 256M; 512M: `conn closed`, log `pier: serf unexpectedly shut down` |
| `conn-arg` | 1G (largest tried) | 3900M; 4G: refused by the driver, `a 4294967340-byte message does not fit the 32-bit frame length` | 256M; 512M: crash |
| `ames-poke` | 1G (largest tried), 446 s | 1G (largest tried) | 256M; 512M: the thread failed at once; the error noun the suite kept begins `bail`, `meme` |
| `mesa-poke` | 128M; 256M: timeout | 128M; 256M: timeout | 128M; 256M: timeout |
| `clay-remote-ames` | 1G (largest tried), 458 s | 1G (largest tried) | 256M; 512M: crash |
| `clay-remote-mesa` | 128M; 256M: timeout | 128M; 256M: timeout | 128M; 256M: timeout |

The 32-bit crashes are recorded with the last two lines of the backtrace, `libc_start_main_stage2 …/musl/src/env/__libc_start_main.c:95`, except where quoted.

For comparison, `develop` on this host with `--loom 36` (baseline folder): `http-upload` works to 512M (413 at 1G); `iris-fetch` to 1G (crash at 2G); `clay-commit` and `clay-mount` to 1G (timeout at 2G after `wrong # of bytes read`); `conn-result` to 64K. With default flags most of its local paths stop at 256M or 512M with `bail: meme`.

## Answers

- **`http-upload` on `ml/latom-all` goes to 3900M**, in 15.0 s (king peak 11,762 MB, serf 12,027 MB, on ships that had taken 3G just before); 4G is refused with `413`, the cap just under 4 GB. One run. `develop` refuses 1G with the same `413`.
- **Every 2 GB local path works on `ml/latom-all` and on the prototype**, in all three `--fresh` passes, including `iris-fetch`, `clay-commit` and `clay-mount`, which do not work at 2G on `develop` here. With `--loom 36` all but `clay-mount` go on to 3900M (one run). At 4G every local path stops: the logs name a 4 GB limit for `http-download`, `iris-fetch` and `conn-result` (and the driver's frame length for `conn-arg`), and `unix: %into event … failed` for `clay-commit` and `clay-mount`. `clay-mount` already fails at 3900M with `effects too large to send (7314860040 bytes, …)`.
- **At 1 GB and 2 GB the serf's peak is lower on `ml/latom-all` in commit, mount, fetch and `conn-arg`:** a 1G commit 9,381 MB → 5,415 MB, a 1G fetch 5,137 → 4,366 MB, a 2G `conn-arg` 8,380 → 6,469 MB. The king's peak drops for commit (5,182 → 4,157 MB) and fetch (3,177 → 2,108 MB). `http-download` is unchanged. Times are equal or lower: a 1G commit 15.3 s → 11.7 s, a 1G fetch 5.7 s → 4.7 s. Three runs each.
- **The prototype is faster than `ml/latom-all` in all 21 cells, by 0.5 to 7.6 percent** (a 2G upload 8.7 s → 8.4 s, a 2G `conn-arg` 9.0 s → 8.7 s, a 2G commit 20.7 s → 20.2 s); in 16 of the 21 the three-run ranges do not overlap. Its peaks are the same as `ml/latom-all`'s to within a few MB, except `http-download` at 256M (serf 1,270 → 1,312 MB, king 764 → 827 MB) and the king in `conn-result`, which varies by up to 200 MB from run to run on both. Three runs each.
- **32-bit `ml/latom-all` still crashes the ship at 512 MB on most local paths, as `develop` does.** Two paths changed: `iris-fetch` now refuses 512M with a logged `response body too large` instead of crashing, and `conn-result` works to 256M where `develop` fails from 1M (in the sweep) or 64M (`--fresh`). One run.
- **The Mesa delay is unchanged on 64-bit:** `mesa-poke` took 110 s at 64M and 121 s at 128M in both 64-bit runs of `ml/latom-all`, as on `develop`. On 32-bit `ml/latom-all`, 64M took 2.8 s and 128M 107.5 s; 32-bit `develop` took 109 s and 121 s. One run each, so that difference at 64M has been seen once.

## Time and memory: three passes with `--fresh`

64-bit, `--loom 36`, fresh ships for every size. Median of three, with the range where the runs differ. King and serf peaks are on `zod`.

| Scenario | Size | Branch | Result | Time, s | King peak, MB | Serf peak, MB |
|---|---|---|---|---|---|---|
| `http-upload` | 256M | `develop` | ok ×3 | 1.3 | 827 (827–855) | 1234 (1142–1273) |
| `http-upload` | 256M | `ml/latom-all` | ok ×3 | 1.2 | 827 | 1101 (1100–1101) |
| `http-upload` | 256M | prototype | ok ×3 | 1.1 (1.1–1.2) | 827 (827–844) | 1100 (1018–1101) |
| `http-upload` | 1G | `develop` | fail ×3 | | | |
| `http-upload` | 1G | `ml/latom-all` | ok ×3 | 4.4 (4.4–4.5) | 3132 (3131–3132) | 3406 (3405–3406) |
| `http-upload` | 1G | prototype | ok ×3 | 4.2 | 3131 (3131–3132) | 3406 (3405–3406) |
| `http-upload` | 2G | `develop` | not run (stopped at a smaller size) | | | |
| `http-upload` | 2G | `ml/latom-all` | ok ×3 | 8.7 | 6204 | 6478 (6477–6478) |
| `http-upload` | 2G | prototype | ok ×3 | 8.4 (8.3–8.4) | 6204 | 6477 |
| `http-download` | 256M | `develop` | ok ×3 | 0.9 | 703 (670–749) | 1312 (1270–1312) |
| `http-download` | 256M | `ml/latom-all` | ok ×3 | 0.9 | 764 (676–799) | 1270 (1269–1312) |
| `http-download` | 256M | prototype | ok ×3 | 0.8 | 827 | 1312 (1311–1312) |
| `http-download` | 1G | `develop` | ok ×3 | 3.3 | 3132 (3131–3175) | 4385 (4347–4386) |
| `http-download` | 1G | `ml/latom-all` | ok ×3 | 3.3 | 3131 (3131–3132) | 4385 (4385–4386) |
| `http-download` | 1G | prototype | ok ×3 | 3.1 (3.1–3.4) | 3132 (3131–3153) | 4385 (4369–4386) |
| `http-download` | 2G | `develop` | ok ×3 | 6.5 (6.5–6.6) | 6204 | 8484 (8483–8484) |
| `http-download` | 2G | `ml/latom-all` | ok ×3 | 6.6 | 6204 | 8483 (8482–8484) |
| `http-download` | 2G | prototype | ok ×3 | 6.6 (6.5–6.6) | 6204 | 8483 (8483–8484) |
| `iris-fetch` | 256M | `develop` | ok ×3 | 1.4 (1.4–1.5) | 647 (638–654) | 1468 (1457–1476) |
| `iris-fetch` | 256M | `ml/latom-all` | ok ×3 | 1.2 (1.2–1.3) | 571 | 1294 (1293–1294) |
| `iris-fetch` | 256M | prototype | ok ×3 | 1.2 | 571 | 1294 (1293–1294) |
| `iris-fetch` | 1G | `develop` | ok ×3 | 5.7 (5.6–5.7) | 3177 (3122–3199) | 5137 (5110–5224) |
| `iris-fetch` | 1G | `ml/latom-all` | ok ×3 | 4.7 (4.7–4.8) | 2108 | 4366 (4366–4367) |
| `iris-fetch` | 1G | prototype | ok ×3 | 4.5 | 2108 | 4366 (4365–4367) |
| `iris-fetch` | 2G | `develop` | crash ×3 | | | |
| `iris-fetch` | 2G | `ml/latom-all` | ok ×3 | 9.2 (9.2–9.3) | 4156 (4156–4157) | 8464 (8463–8464) |
| `iris-fetch` | 2G | prototype | ok ×3 | 8.9 (8.9–9.2) | 4157 | 8463 |
| `clay-commit` | 256M | `develop` | ok ×3 | 5.9 (5.8–5.9) | 1340 | 2451 (2447–2560) |
| `clay-commit` | 256M | `ml/latom-all` | ok ×3 | 5.0 | 1083 (1083–1084) | 1575 (1574–1575) |
| `clay-commit` | 256M | prototype | ok ×3 | 4.9 (4.9–5.0) | 1084 | 1574 (1574–1575) |
| `clay-commit` | 1G | `develop` | ok ×3 | 15.3 (15.2–15.4) | 5182 | 9381 (9366–9461) |
| `clay-commit` | 1G | `ml/latom-all` | ok ×3 | 11.7 (11.7–11.8) | 4157 (4156–4157) | 5415 (5415–5416) |
| `clay-commit` | 1G | prototype | ok ×3 | 11.4 (11.4–11.5) | 4157 (4156–4157) | 5415 (5415–5416) |
| `clay-commit` | 2G | `develop` | timeout ×3 | | | |
| `clay-commit` | 2G | `ml/latom-all` | ok ×3 | 20.7 (20.5–20.7) | 8254 | 10536 (10536–10537) |
| `clay-commit` | 2G | prototype | ok ×3 | 20.2 (20.1–20.3) | 8254 | 10536 (10536–10537) |
| `clay-mount` | 256M | `develop` | ok ×3 | 0.7 | 1344 (1344–1361) | 2368 (2342–2468) |
| `clay-mount` | 256M | `ml/latom-all` | ok ×3 | 0.7 | 1088 (1087–1088) | 1575 (1574–1575) |
| `clay-mount` | 256M | prototype | ok ×3 | 0.7 (0.6–0.7) | 1088 | 1574 (1574–1575) |
| `clay-mount` | 1G | `develop` | ok ×3 | 2.5 | 5186 (5186–5208) | 9373 (9341–9477) |
| `clay-mount` | 1G | `ml/latom-all` | ok ×3 | 2.5 | 4161 | 5415 (5413–5416) |
| `clay-mount` | 1G | prototype | ok ×3 | 2.4 | 4161 | 5416 |
| `clay-mount` | 2G | `develop` | timeout ×3 | | | |
| `clay-mount` | 2G | `ml/latom-all` | ok ×3 | 4.9 | 8258 | 10537 (10536–10537) |
| `clay-mount` | 2G | prototype | ok ×3 | 4.8 (4.8–4.9) | 8258 | 10536 |
| `conn-arg` | 256M | `develop` | ok ×3 | 1.3 (1.2–1.3) | 571 | 1186 (1157–1213) |
| `conn-arg` | 256M | `ml/latom-all` | ok ×3 | 1.2 | 571 | 1092 (1092–1093) |
| `conn-arg` | 256M | prototype | ok ×3 | 1.1 | 571 (571–593) | 1092 (1092–1093) |
| `conn-arg` | 1G | `develop` | ok ×3 | 4.9 (4.9–5.0) | 2108 (2107–2108) | 4258 (4193–4275) |
| `conn-arg` | 1G | `ml/latom-all` | ok ×3 | 4.6 (4.6–4.7) | 2108 (2107–2108) | 3397 (3397–3398) |
| `conn-arg` | 1G | prototype | ok ×3 | 4.4 (4.3–4.4) | 2108 | 3397 (3397–3398) |
| `conn-arg` | 2G | `develop` | ok ×3 | 9.7 (9.7–9.8) | 4156 | 8380 (8346–8391) |
| `conn-arg` | 2G | `ml/latom-all` | ok ×3 | 9.0 (8.9–9.1) | 4156 | 6469 (6468–6470) |
| `conn-arg` | 2G | prototype | ok ×3 | 8.7 | 4156 | 6470 (6469–6470) |
| `conn-result` | 256M | `develop` | fail ×3 | | | |
| `conn-result` | 256M | `ml/latom-all` | ok ×3 | 1.0 | 819 (713–821) | 1319 (1319–1320) |
| `conn-result` | 256M | prototype | ok ×3 | 1.0 (0.9–1.0) | 627 (623–628) | 1320 |
| `conn-result` | 1G | `develop` | not run (stopped at a smaller size) | | | |
| `conn-result` | 1G | `ml/latom-all` | ok ×3 | 3.6 | 2987 (2915–2992) | 4393 |
| `conn-result` | 1G | prototype | ok ×3 | 3.6 (3.5–3.6) | 3116 (2834–3122) | 4394 (4393–4394) |
| `conn-result` | 2G | `develop` | not run (stopped at a smaller size) | | | |
| `conn-result` | 2G | `ml/latom-all` | ok ×3 | 7.1 | 6155 (6111–6179) | 8491 (8452–8492) |
| `conn-result` | 2G | prototype | ok ×3 | 7.1 (7.0–7.1) | 5973 (5961–6049) | 8492 (8491–8492) |

32-bit, `--fresh`, one pass each:

| Scenario | Size | `develop`: result, time, king, serf | `ml/latom-all`: result, time, king, serf |
|---|---|---|---|
| `http-upload` | 64M | ok, 0.38 s, 228 MB, 392 MB | ok, 0.34 s, 228 MB, 401 MB |
| `http-upload` | 256M | ok, 1.28 s, 804 MB, 1109 MB | ok, 1.16 s, 804 MB, 1004 MB |
| `http-download` | 64M | ok, 0.26 s, 177 MB, 383 MB | ok, 0.26 s, 171 MB, 384 MB |
| `http-download` | 256M | ok, 0.88 s, 657 MB, 1215 MB | ok, 0.89 s, 636 MB, 1215 MB |
| `iris-fetch` | 64M | ok, 0.42 s, 164 MB, 476 MB | ok, 0.47 s, 186 MB, 438 MB |
| `iris-fetch` | 256M | ok, 1.49 s, 689 MB, 1236 MB | ok, 1.20 s, 548 MB, 1206 MB |
| `clay-commit` | 64M | ok, 3.54 s, 292 MB, 642 MB | ok, 3.32 s, 228 MB, 515 MB |
| `clay-commit` | 256M | ok, 5.92 s, 1316 MB, 2342 MB | ok, 4.99 s, 1060 MB, 1475 MB |
| `clay-mount` | 64M | ok, 0.20 s, 296 MB, 738 MB | ok, 0.20 s, 282 MB, 475 MB |
| `clay-mount` | 256M | ok, 0.65 s, 1320 MB, 2491 MB | ok, 0.65 s, 1064 MB, 1474 MB |
| `conn-arg` | 64M | ok, 0.34 s, 164 MB, 396 MB | ok, 0.31 s, 164 MB, 414 MB |
| `conn-arg` | 256M | ok, 1.28 s, 548 MB, 1015 MB | ok, 1.18 s, 548 MB, 1000 MB |
| `conn-result` | 64M | fail, 0.26 s, 164 MB, 387 MB | ok, 0.29 s, 156 MB, 387 MB |
| `conn-result` | 256M | not run (stopped at a smaller size) | ok, 0.96 s, 753 MB, 1219 MB |

## Charts

Drawn by `latom.py plot --no-swap`. Three series: `develop` (from the baseline folder), `ml/latom-all` and the prototype, all 64-bit with `--loom 36`. Limits and time pool every file of a series (sweep, 3G/3900M and the three `--fresh` passes; the prototype has only its `--fresh` passes, so its limits stop at 2G, "largest tried"), and a repeated cell is drawn at its median with its range. The memory chart is drawn from the `--fresh` files only. Each chart is also an `.svg` here; opened on its own, a marker shows its value on hover.

![Largest payload that worked](limits.svg)

![Wall time by payload size](time.svg)

![Peak memory by payload size, --fresh only](memory.svg)

## Caveats

- Limits, network results and all 32-bit numbers are from one run each. Only the 64-bit `--fresh` cells have three.
- The prototype was not run through the limit sweeps.
- `all-64-loom36-3g` swapped out 61,150 pages (about 239 MB) in one burst between 13:10:49 and 13:11:08, at the end of `http-range` 3900M and the start of `iris-fetch` 3G, with at least 57 GB available. Its cells match, within 3 percent in time and to the megabyte in peak memory, an earlier run of the same configuration that did not swap and was discarded only because another process was using the host. `all-64-loom36` swapped out 23 pages.
- Memory is sampled every 100 ms and can miss the peak of a sub-second test. Sweep files share ships across sizes, so their peaks include what earlier sizes left behind.
- The snapshot is not measured.

## Full results

### Largest size that worked

| Scenario | all-64-default | all-64-loom36 | all-64-loom36-3g | all-32-default | all-64-loom36-fresh-1 | all-64-loom36-fresh-2 | all-64-loom36-fresh-3 | all-ipc-64-loom36-fresh-1 | all-ipc-64-loom36-fresh-2 | all-ipc-64-loom36-fresh-3 | all-32-fresh |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 1G (largest tried) | 2G (fail at 4G) | 3.8G (largest tried) | 256M (crash at 512M) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 256M (largest tried) |
| `http-download` | 1G (largest tried) | 2G (fail at 4G) | 3.8G (largest tried) | 256M (crash at 512M) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 256M (largest tried) |
| `http-range` | 1G (largest tried) | 1G (largest tried) | 3.8G (largest tried) | 256M (crash at 512M) | not run | not run | not run | not run | not run | not run | not run |
| `iris-fetch` | 1G (largest tried) | 2G (fail at 4G) | 3.8G (largest tried) | 256M (fail at 512M) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 256M (largest tried) |
| `clay-commit` | 1G (largest tried) | 2G (timeout at 4G) | 3.8G (largest tried) | 256M (crash at 512M) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 256M (largest tried) |
| `clay-mount` | 1G (largest tried) | 2G (timeout at 4G) | 3G (fail at 3.8G) | 256M (crash at 512M) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 256M (largest tried) |
| `conn-result` | 1G (largest tried) | 3G (timeout at 4G) | 3.8G (largest tried) | 256M (fail at 512M) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 256M (largest tried) |
| `conn-arg` | 1G (largest tried) | 3G (fail at 4G) | 3.8G (largest tried) | 256M (crash at 512M) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 256M (largest tried) |
| `ames-poke` | 1G (largest tried) | 1G (largest tried) | not run | 256M (fail at 512M) | not run | not run | not run | not run | not run | not run | not run |
| `mesa-poke` | 128M (timeout at 256M) | 128M (timeout at 256M) | not run | 128M (timeout at 256M) | not run | not run | not run | not run | not run | not run | not run |
| `clay-remote-ames` | 1G (largest tried) | 1G (largest tried) | not run | 256M (crash at 512M) | not run | not run | not run | not run | not run | not run | not run |
| `clay-remote-mesa` | 128M (timeout at 256M) | 128M (timeout at 256M) | not run | 128M (timeout at 256M) | not run | not run | not run | not run | not run | not run | not run |

### all-64-default

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 1M | ok | 0.06 s | 16.8 | 81 MB | 377 MB | 0.1× | 1 MB |  |
| `http-upload` | 16M | ok | 0.09 s | 183.4 | 97 MB | 393 MB | 2.0× | 16 MB |  |
| `http-upload` | 64M | ok | 0.31 s | 209.6 | 251 MB | 515 MB | 4.8× | 64 MB |  |
| `http-upload` | 128M | ok | 0.57 s | 223.6 | 425 MB | 707 MB | 5.3× | 128 MB |  |
| `http-upload` | 256M | ok | 1.12 s | 229.5 | 827 MB | 1091 MB | 5.7× | 256 MB |  |
| `http-upload` | 512M | ok | 2.18 s | 234.8 | 1596 MB | 1860 MB | 5.9× | 512 MB |  |
| `http-upload` | 1G | ok | 4.14 s | 247.4 | 3132 MB | 3396 MB | 5.9× | 1024 MB |  |
| `http-download` | 1M | ok | 0.06 s | 17.9 | 81 MB | 377 MB | 0.0× | 0 MB |  |
| `http-download` | 16M | ok | 0.04 s | 359.0 | 81 MB | 377 MB | 0.0× | 0 MB |  |
| `http-download` | 64M | ok | 0.21 s | 302.6 | 100 MB | 540 MB | 2.9× | 0 MB |  |
| `http-download` | 128M | ok | 0.36 s | 356.6 | 440 MB | 796 MB | 6.1× | 0 MB |  |
| `http-download` | 256M | ok | 0.69 s | 369.4 | 827 MB | 1309 MB | 6.6× | 0 MB |  |
| `http-download` | 512M | ok | 1.37 s | 373.5 | 1595 MB | 2333 MB | 6.8× | 0 MB |  |
| `http-download` | 1G | ok | 2.69 s | 381.0 | 3132 MB | 4383 MB | 6.9× | 0 MB |  |
| `http-range` | 16M | ok | 0.07 s | 232.3 | 98 MB | 332 MB | 4.9× | 16 MB | repeat 0.01s |
| `http-range` | 64M | ok | 0.02 s | 3348.1 | 347 MB | 532 MB | 8.2× | 64 MB | repeat 0.01s |
| `http-range` | 128M | ok | 0.01 s | 8613.6 | 536 MB | 1059 MB | 9.7× | 150 MB | repeat 0.01s |
| `http-range` | 256M | ok | 0.02 s | 13373.6 | 1292 MB | 1786 MB | 10.6× | 256 MB | repeat 0.01s |
| `http-range` | 512M | ok | 0.02 s | 32854.7 | 2573 MB | 3323 MB | 10.8× | 512 MB | repeat 0.01s |
| `http-range` | 1G | ok | 0.02 s | 65708.5 | 5136 MB | 6396 MB | 10.9× | 1024 MB | repeat 0.01s |
| `iris-fetch` | 1M | ok | 0.07 s | 14.8 | 84 MB | 268 MB | 0.0× | 1 MB |  |
| `iris-fetch` | 16M | ok | 0.09 s | 186.8 | 84 MB | 269 MB | 0.1× | 16 MB |  |
| `iris-fetch` | 64M | ok | 0.34 s | 190.2 | 189 MB | 421 MB | 4.0× | 64 MB |  |
| `iris-fetch` | 128M | ok | 0.58 s | 219.4 | 319 MB | 695 MB | 5.2× | 128 MB |  |
| `iris-fetch` | 256M | ok | 1.09 s | 234.8 | 575 MB | 1253 MB | 5.8× | 256 MB |  |
| `iris-fetch` | 512M | ok | 2.17 s | 236.4 | 1090 MB | 2278 MB | 5.9× | 512 MB |  |
| `iris-fetch` | 1G | ok | 4.38 s | 233.8 | 2125 MB | 4350 MB | 6.0× | 1024 MB |  |
| `clay-commit` | 1M | ok | 2.74 s | 0.4 | 81 MB | 399 MB | 21.6× | 23 MB |  |
| `clay-commit` | 16M | ok | 2.86 s | 5.6 | 81 MB | 393 MB | 1.0× | 16 MB |  |
| `clay-commit` | 64M | ok | 3.31 s | 19.4 | 203 MB | 554 MB | 4.7× | 64 MB |  |
| `clay-commit` | 128M | ok | 3.89 s | 32.9 | 652 MB | 952 MB | 8.9× | 128 MB |  |
| `clay-commit` | 256M | ok | 5.03 s | 50.9 | 1292 MB | 1767 MB | 10.2× | 256 MB |  |
| `clay-commit` | 512M | ok | 7.26 s | 70.6 | 2574 MB | 3304 MB | 10.6× | 512 MB |  |
| `clay-commit` | 1G | ok | 11.71 s | 87.4 | 5136 MB | 6378 MB | 10.8× | 1024 MB |  |
| `clay-mount` | 1M | ok | 0.05 s | 21.1 | 81 MB | 378 MB | 1.3× | 1 MB | whole desk remounted |
| `clay-mount` | 16M | ok | 0.09 s | 183.6 | 91 MB | 420 MB | 3.3× | 16 MB | whole desk remounted |
| `clay-mount` | 64M | ok | 0.25 s | 255.8 | 352 MB | 592 MB | 7.6× | 64 MB | whole desk remounted |
| `clay-mount` | 128M | ok | 0.55 s | 232.7 | 737 MB | 923 MB | 9.4× | 128 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 1.18 s | 217.4 | 1505 MB | 1767 MB | 11.0× | 256 MB | whole desk remounted |
| `clay-mount` | 512M | ok | 2.40 s | 213.2 | 3043 MB | 3304 MB | 11.5× | 512 MB | whole desk remounted |
| `clay-mount` | 1G | ok | 4.82 s | 212.6 | 6117 MB | 6378 MB | 11.8× | 1024 MB | whole desk remounted |
| `conn-result` | 4K | ok | 0.04 s | 0.1 | 81 MB | 375 MB | 0.0× | 0 MB |  |
| `conn-result` | 64K | ok | 0.01 s | 7.9 | 81 MB | 375 MB | 0.9× | 0 MB |  |
| `conn-result` | 1M | ok | 0.01 s | 73.2 | 81 MB | 375 MB | 0.1× | 0 MB |  |
| `conn-result` | 16M | ok | 0.06 s | 255.3 | 81 MB | 375 MB | 0.0× | 0 MB |  |
| `conn-result` | 64M | ok | 0.24 s | 268.3 | 187 MB | 535 MB | 4.2× | 0 MB |  |
| `conn-result` | 128M | ok | 0.41 s | 311.8 | 324 MB | 807 MB | 5.3× | 0 MB |  |
| `conn-result` | 256M | ok | 0.79 s | 324.9 | 659 MB | 1319 MB | 5.9× | 0 MB |  |
| `conn-result` | 512M | ok | 1.53 s | 335.1 | 1379 MB | 2344 MB | 6.4× | 0 MB |  |
| `conn-result` | 1G | ok | 2.99 s | 342.6 | 2981 MB | 4393 MB | 6.8× | 0 MB |  |
| `conn-arg` | 4K | ok | 0.15 s | 0.0 | 81 MB | 408 MB | 12667.0× | 22 MB |  |
| `conn-arg` | 64K | ok | 0.01 s | 7.8 | 81 MB | 377 MB | 299.2× | 0 MB |  |
| `conn-arg` | 1M | ok | 0.01 s | 83.6 | 81 MB | 377 MB | 18.7× | 1 MB |  |
| `conn-arg` | 16M | ok | 0.07 s | 223.6 | 81 MB | 377 MB | 1.2× | 16 MB |  |
| `conn-arg` | 64M | ok | 0.29 s | 222.0 | 187 MB | 484 MB | 3.6× | 64 MB |  |
| `conn-arg` | 128M | ok | 0.56 s | 229.3 | 315 MB | 666 MB | 4.2× | 128 MB |  |
| `conn-arg` | 256M | ok | 1.08 s | 237.5 | 571 MB | 1093 MB | 4.8× | 256 MB |  |
| `conn-arg` | 512M | ok | 2.13 s | 240.1 | 1084 MB | 1862 MB | 4.9× | 512 MB |  |
| `conn-arg` | 1G | ok | 4.23 s | 241.8 | 2108 MB | 3398 MB | 4.9× | 1024 MB |  |
| `ames-poke` | 64K | ok | 0.60 s | 0.1 | 81 MB | 376 MB | 5.8× | 0 MB |  |
| `ames-poke` | 1M | ok | 0.38 s | 2.7 | 81 MB | 378 MB | 2.5× | 2 MB |  |
| `ames-poke` | 16M | ok | 5.93 s | 2.7 | 81 MB | 416 MB | 2.5× | 38 MB |  |
| `ames-poke` | 64M | ok | 25.16 s | 2.5 | 81 MB | 709 MB | 5.2× | 136 MB |  |
| `ames-poke` | 128M | ok | 50.87 s | 2.5 | 81 MB | 1257 MB | 6.9× | 267 MB |  |
| `ames-poke` | 256M | ok | 105.02 s | 2.4 | 81 MB | 2188 MB | 7.1× | 525 MB |  |
| `ames-poke` | 512M | ok | 213.78 s | 2.4 | 81 MB | 4344 MB | 7.8× | 1030 MB |  |
| `ames-poke` | 1G | ok | 445.98 s | 2.3 | 81 MB | 8659 MB | 8.1× | 2060 MB |  |
| `mesa-poke` | 64K | ok | 0.22 s | 0.3 | 81 MB | 377 MB | 4039.2× | 0 MB |  |
| `mesa-poke` | 1M | ok | 0.27 s | 3.7 | 82 MB | 377 MB | 253.6× | 1 MB |  |
| `mesa-poke` | 16M | ok | 0.74 s | 21.5 | 100 MB | 393 MB | 18.0× | 16 MB |  |
| `mesa-poke` | 64M | ok | 110.23 s | 0.6 | 187 MB | 616 MB | 9.3× | 64 MB |  |
| `mesa-poke` | 128M | ok | 120.81 s | 1.1 | 435 MB | 798 MB | 8.0× | 128 MB |  |
| `mesa-poke` | 256M | timeout | 504.11 s |  | 188 MB | 605 MB | 2.3× | 0 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `clay-remote-ames` | 64K | ok | 1.93 s | 0.0 | 81 MB | 377 MB | 8.9× | 0 MB |  |
| `clay-remote-ames` | 1M | ok | 0.37 s | 2.7 | 81 MB | 378 MB | 1.4× | 1 MB |  |
| `clay-remote-ames` | 16M | ok | 6.19 s | 2.6 | 97 MB | 393 MB | 2.0× | 18 MB |  |
| `clay-remote-ames` | 64M | ok | 25.80 s | 2.5 | 269 MB | 592 MB | 6.3× | 71 MB |  |
| `clay-remote-ames` | 128M | ok | 50.05 s | 2.6 | 655 MB | 1016 MB | 9.5× | 141 MB |  |
| `clay-remote-ames` | 256M | ok | 105.30 s | 2.4 | 1296 MB | 2014 MB | 11.1× | 282 MB |  |
| `clay-remote-ames` | 512M | ok | 219.00 s | 2.3 | 2577 MB | 3405 MB | 10.8× | 565 MB |  |
| `clay-remote-ames` | 1G | ok | 457.88 s | 2.2 | 5139 MB | 5720 MB | 10.2× | 1130 MB |  |
| `clay-remote-mesa` | 64K | ok | 1.30 s | 0.0 | 81 MB | 377 MB | 2.3× | 0 MB |  |
| `clay-remote-mesa` | 1M | ok | 0.47 s | 2.1 | 82 MB | 378 MB | 2.3× | 1 MB |  |
| `clay-remote-mesa` | 16M | ok | 1.02 s | 15.7 | 112 MB | 393 MB | 2.9× | 16 MB |  |
| `clay-remote-mesa` | 64M | ok | 2.71 s | 23.6 | 383 MB | 667 MB | 9.3× | 64 MB |  |
| `clay-remote-mesa` | 128M | ok | 90.62 s | 1.4 | 776 MB | 1132 MB | 11.3× | 128 MB |  |
| `clay-remote-mesa` | 256M | timeout | 509.30 s |  | 1801 MB | 2212 MB | 13.9× | 256 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |

### all-64-loom36

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 1M | ok | 0.06 s | 18.0 | 81 MB | 377 MB | 0.0× | 1 MB |  |
| `http-upload` | 16M | ok | 0.09 s | 181.7 | 97 MB | 393 MB | 2.0× | 16 MB |  |
| `http-upload` | 64M | ok | 0.29 s | 223.8 | 251 MB | 515 MB | 4.8× | 64 MB |  |
| `http-upload` | 128M | ok | 0.55 s | 233.2 | 443 MB | 638 MB | 4.9× | 128 MB |  |
| `http-upload` | 256M | ok | 1.07 s | 239.5 | 827 MB | 1092 MB | 5.7× | 256 MB |  |
| `http-upload` | 512M | ok | 2.53 s | 202.7 | 1595 MB | 1860 MB | 5.9× | 512 MB |  |
| `http-upload` | 1G | ok | 4.18 s | 244.7 | 3132 MB | 3397 MB | 5.9× | 1024 MB |  |
| `http-upload` | 2G | ok | 8.74 s | 234.4 | 6205 MB | 6470 MB | 6.0× | 2048 MB |  |
| `http-upload` | 4G | fail | 3.63 s |  | 2893 MB | 3740 MB | 1.5× | 0 MB | got 'request entity is too large 413' / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `http-download` | 1M | ok | 0.09 s | 10.7 | 81 MB | 377 MB | 0.0× | 0 MB |  |
| `http-download` | 16M | ok | 0.04 s | 365.6 | 81 MB | 377 MB | 0.0× | 0 MB |  |
| `http-download` | 64M | ok | 0.21 s | 306.6 | 107 MB | 541 MB | 3.0× | 0 MB |  |
| `http-download` | 128M | ok | 0.38 s | 340.3 | 396 MB | 797 MB | 5.7× | 0 MB |  |
| `http-download` | 256M | ok | 0.75 s | 343.2 | 750 MB | 1310 MB | 6.3× | 0 MB |  |
| `http-download` | 512M | ok | 1.50 s | 341.5 | 1492 MB | 2335 MB | 6.6× | 0 MB |  |
| `http-download` | 1G | ok | 2.78 s | 368.6 | 3132 MB | 4384 MB | 6.9× | 0 MB |  |
| `http-download` | 2G | ok | 5.51 s | 371.8 | 6147 MB | 8483 MB | 6.9× | 0 MB |  |
| `http-download` | 4G | fail | 600.04 s |  | 2827 MB | 16494 MB | 4.6× | 0 MB | got '15 504' / zod log: mdns: fake-zod registered on all interfaces / mars: event 108: effects too large to send (4294967519 bytes, past the cap of 4294967295): dropped |
| `http-range` | 16M | ok | 0.07 s | 235.4 | 91 MB | 413 MB | 2.9× | 16 MB | repeat 0.02s |
| `http-range` | 64M | ok | 0.02 s | 3679.9 | 293 MB | 606 MB | 6.9× | 64 MB | repeat 0.02s |
| `http-range` | 128M | ok | 0.02 s | 7366.8 | 651 MB | 998 MB | 9.3× | 128 MB | repeat 0.02s |
| `http-range` | 256M | ok | 0.02 s | 15327.3 | 1292 MB | 1767 MB | 10.2× | 256 MB | repeat 0.01s |
| `http-range` | 512M | ok | 0.02 s | 26741.9 | 2573 MB | 3303 MB | 10.6× | 512 MB | repeat 0.01s |
| `http-range` | 1G | ok | 0.02 s | 59126.8 | 5136 MB | 6377 MB | 10.8× | 1024 MB | repeat 0.02s |
| `iris-fetch` | 1M | ok | 0.07 s | 15.2 | 92 MB | 268 MB | 0.0× | 1 MB |  |
| `iris-fetch` | 16M | ok | 0.09 s | 179.4 | 92 MB | 270 MB | 0.1× | 16 MB |  |
| `iris-fetch` | 64M | ok | 0.33 s | 193.7 | 192 MB | 421 MB | 4.0× | 64 MB |  |
| `iris-fetch` | 128M | ok | 0.59 s | 216.9 | 330 MB | 737 MB | 5.5× | 128 MB |  |
| `iris-fetch` | 256M | ok | 1.22 s | 209.8 | 592 MB | 1254 MB | 5.8× | 256 MB |  |
| `iris-fetch` | 512M | ok | 2.61 s | 195.9 | 1084 MB | 2319 MB | 5.9× | 534 MB |  |
| `iris-fetch` | 1G | ok | 4.53 s | 226.3 | 2109 MB | 4368 MB | 6.0× | 1024 MB |  |
| `iris-fetch` | 2G | ok | 8.74 s | 234.3 | 4158 MB | 8465 MB | 6.0× | 2048 MB |  |
| `iris-fetch` | 4G | fail | 0.10 s |  | 2110 MB | 6115 MB | 1.9× | 0 MB | got 0 bytes / zod log: mdns: fake-zod registered on all interfaces / http: fail (14, 504): response body too large: 4294967296 bytes, past the limit of 4293918719 |
| `clay-commit` | 1M | ok | 2.77 s | 0.4 | 81 MB | 378 MB | 1.1× | 1 MB |  |
| `clay-commit` | 16M | ok | 2.85 s | 5.6 | 81 MB | 423 MB | 2.9× | 16 MB |  |
| `clay-commit` | 64M | ok | 3.34 s | 19.2 | 331 MB | 568 MB | 6.9× | 64 MB |  |
| `clay-commit` | 128M | ok | 3.96 s | 32.3 | 614 MB | 998 MB | 9.0× | 128 MB |  |
| `clay-commit` | 256M | ok | 5.22 s | 49.0 | 1292 MB | 1767 MB | 10.2× | 256 MB |  |
| `clay-commit` | 512M | ok | 7.65 s | 66.9 | 2574 MB | 3303 MB | 10.6× | 512 MB |  |
| `clay-commit` | 1G | ok | 12.12 s | 84.5 | 5136 MB | 6377 MB | 10.8× | 1024 MB |  |
| `clay-commit` | 2G | ok | 21.58 s | 94.9 | 10261 MB | 12524 MB | 10.9× | 2048 MB |  |
| `clay-commit` | 4G | timeout | 909.01 s |  | 12252 MB | 6384 MB | 4.4× | 1 MB | timed out after 900s / zod log: unix: %into event on /sync/0v1o.ppp4s failed |
| `clay-mount` | 1M | ok | 0.05 s | 21.0 | 81 MB | 378 MB | 1.0× | 1 MB | whole desk remounted |
| `clay-mount` | 16M | ok | 0.09 s | 184.1 | 91 MB | 393 MB | 1.7× | 16 MB | whole desk remounted |
| `clay-mount` | 64M | ok | 0.25 s | 254.9 | 329 MB | 614 MB | 7.6× | 64 MB | whole desk remounted |
| `clay-mount` | 128M | ok | 0.58 s | 222.3 | 737 MB | 954 MB | 9.6× | 128 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 1.36 s | 188.7 | 1505 MB | 1767 MB | 11.0× | 256 MB | whole desk remounted |
| `clay-mount` | 512M | ok | 2.58 s | 198.5 | 3043 MB | 3304 MB | 11.5× | 512 MB | whole desk remounted |
| `clay-mount` | 1G | ok | 5.08 s | 201.4 | 6117 MB | 6378 MB | 11.8× | 1024 MB | whole desk remounted |
| `clay-mount` | 2G | ok | 10.06 s | 203.6 | 12266 MB | 12525 MB | 11.9× | 2048 MB | whole desk remounted |
| `clay-mount` | 4G | timeout | 909.69 s |  | 12251 MB | 6385 MB | 4.4× | 1 MB | timed out after 900s / zod log: unix: %into event on /sync/0v15.pu7d9 failed |
| `conn-result` | 4K | ok | 0.04 s | 0.1 | 81 MB | 377 MB | 0.0× | 0 MB |  |
| `conn-result` | 64K | ok | 0.01 s | 6.9 | 81 MB | 377 MB | 1.1× | 0 MB |  |
| `conn-result` | 1M | ok | 0.01 s | 71.1 | 81 MB | 377 MB | 0.1× | 0 MB |  |
| `conn-result` | 16M | ok | 0.06 s | 273.6 | 81 MB | 377 MB | 0.0× | 0 MB |  |
| `conn-result` | 64M | ok | 0.24 s | 268.4 | 208 MB | 535 MB | 4.5× | 0 MB |  |
| `conn-result` | 128M | ok | 0.43 s | 301.1 | 315 MB | 808 MB | 5.2× | 0 MB |  |
| `conn-result` | 256M | ok | 0.83 s | 307.5 | 676 MB | 1320 MB | 6.0× | 0 MB |  |
| `conn-result` | 512M | ok | 1.66 s | 308.9 | 1364 MB | 2345 MB | 6.3× | 0 MB |  |
| `conn-result` | 1G | ok | 3.25 s | 315.3 | 3070 MB | 4394 MB | 6.8× | 0 MB |  |
| `conn-result` | 2G | ok | 6.12 s | 334.8 | 6114 MB | 8493 MB | 6.9× | 0 MB |  |
| `conn-result` | 3G | ok | 8.45 s | 363.4 | 9049 MB | 12592 MB | 6.9× | 0 MB |  |
| `conn-result` | 4G | timeout | 900.03 s |  | 5806 MB | 16433 MB | 5.3× | 0 MB | timed out / zod log: mdns: fake-zod registered on all interfaces / mars: event 132: effects too large to send (4294967348 bytes, past the cap of 4294967295): dropped |
| `conn-arg` | 4K | ok | 0.01 s | 0.4 | 81 MB | 376 MB | 0.0× | 0 MB |  |
| `conn-arg` | 64K | ok | 0.01 s | 7.3 | 81 MB | 376 MB | 0.9× | 0 MB |  |
| `conn-arg` | 1M | ok | 0.01 s | 80.2 | 81 MB | 376 MB | 0.1× | 1 MB |  |
| `conn-arg` | 16M | ok | 0.08 s | 209.2 | 81 MB | 376 MB | 0.0× | 16 MB |  |
| `conn-arg` | 64M | ok | 0.30 s | 210.9 | 187 MB | 509 MB | 3.7× | 64 MB |  |
| `conn-arg` | 128M | ok | 0.59 s | 217.2 | 315 MB | 671 MB | 4.1× | 128 MB |  |
| `conn-arg` | 256M | ok | 1.15 s | 222.1 | 571 MB | 1094 MB | 4.7× | 256 MB |  |
| `conn-arg` | 512M | ok | 2.35 s | 217.9 | 1083 MB | 1862 MB | 4.9× | 512 MB |  |
| `conn-arg` | 1G | ok | 4.60 s | 222.5 | 2108 MB | 3399 MB | 4.9× | 1024 MB |  |
| `conn-arg` | 2G | ok | 8.84 s | 231.7 | 4157 MB | 6472 MB | 5.0× | 2048 MB |  |
| `conn-arg` | 3G | ok | 12.44 s | 246.9 | 6207 MB | 9545 MB | 5.0× | 3072 MB |  |
| `conn-arg` | 4G | fail | 0.01 s |  | 3135 MB | 6246 MB | 2.2× | 0 MB | a 4294967340-byte message does not fit the 32-bit frame length / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `ames-poke` | 64K | ok | 0.62 s | 0.1 | 81 MB | 377 MB | 5.4× | 0 MB |  |
| `ames-poke` | 1M | ok | 0.61 s | 1.6 | 81 MB | 380 MB | 2.7× | 2 MB |  |
| `ames-poke` | 16M | ok | 5.69 s | 2.8 | 81 MB | 418 MB | 2.6× | 38 MB |  |
| `ames-poke` | 64M | ok | 24.80 s | 2.6 | 81 MB | 713 MB | 5.2× | 140 MB |  |
| `ames-poke` | 128M | ok | 51.19 s | 2.5 | 81 MB | 1257 MB | 6.9× | 264 MB |  |
| `ames-poke` | 256M | ok | 109.97 s | 2.3 | 81 MB | 2178 MB | 7.0× | 516 MB |  |
| `ames-poke` | 512M | ok | 225.36 s | 2.3 | 81 MB | 4334 MB | 7.7× | 1030 MB |  |
| `ames-poke` | 1G | ok | 460.85 s | 2.2 | 81 MB | 8648 MB | 8.1× | 2061 MB |  |
| `mesa-poke` | 64K | ok | 0.21 s | 0.3 | 81 MB | 377 MB | 4043.6× | 0 MB |  |
| `mesa-poke` | 1M | ok | 0.27 s | 3.7 | 82 MB | 377 MB | 253.8× | 1 MB |  |
| `mesa-poke` | 16M | ok | 0.75 s | 21.5 | 100 MB | 389 MB | 17.7× | 16 MB |  |
| `mesa-poke` | 64M | ok | 110.11 s | 0.6 | 244 MB | 655 MB | 10.8× | 64 MB |  |
| `mesa-poke` | 128M | ok | 120.83 s | 1.1 | 413 MB | 856 MB | 8.3× | 128 MB |  |
| `mesa-poke` | 256M | timeout | 504.10 s |  | 187 MB | 605 MB | 2.3× | 0 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `clay-remote-ames` | 64K | ok | 1.96 s | 0.0 | 81 MB | 378 MB | 9.4× | 0 MB |  |
| `clay-remote-ames` | 1M | ok | 0.38 s | 2.7 | 81 MB | 378 MB | 1.4× | 1 MB |  |
| `clay-remote-ames` | 16M | ok | 6.56 s | 2.4 | 97 MB | 394 MB | 2.0× | 18 MB |  |
| `clay-remote-ames` | 64M | ok | 23.87 s | 2.7 | 286 MB | 634 MB | 7.2× | 71 MB |  |
| `clay-remote-ames` | 128M | ok | 52.38 s | 2.4 | 655 MB | 1078 MB | 10.0× | 141 MB |  |
| `clay-remote-ames` | 256M | ok | 107.70 s | 2.4 | 1296 MB | 2015 MB | 11.1× | 282 MB |  |
| `clay-remote-ames` | 512M | ok | 229.82 s | 2.2 | 2577 MB | 3405 MB | 10.8× | 565 MB |  |
| `clay-remote-ames` | 1G | ok | 460.30 s | 2.2 | 5140 MB | 5741 MB | 10.2× | 1130 MB |  |
| `clay-remote-mesa` | 64K | ok | 1.32 s | 0.0 | 81 MB | 377 MB | 2.3× | 0 MB |  |
| `clay-remote-mesa` | 1M | ok | 0.47 s | 2.1 | 82 MB | 378 MB | 2.3× | 1 MB |  |
| `clay-remote-mesa` | 16M | ok | 0.96 s | 16.7 | 112 MB | 394 MB | 2.9× | 16 MB |  |
| `clay-remote-mesa` | 64M | ok | 2.75 s | 23.3 | 340 MB | 645 MB | 8.2× | 64 MB |  |
| `clay-remote-mesa` | 128M | ok | 90.63 s | 1.4 | 868 MB | 1132 MB | 12.0× | 128 MB |  |
| `clay-remote-mesa` | 256M | timeout | 509.83 s |  | 1775 MB | 2222 MB | 13.8× | 256 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |

### all-64-loom36-3g

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 3G | ok | 13.47 s | 228.1 | 9277 MB | 9551 MB | 6.0× | 3072 MB |  |
| `http-upload` | 3.8G | ok | 15.03 s | 259.4 | 11763 MB | 12028 MB | 6.0× | 3900 MB |  |
| `http-download` | 3G | ok | 10.16 s | 302.3 | 9321 MB | 12543 MB | 7.0× | 22 MB |  |
| `http-download` | 3.8G | ok | 9.17 s | 425.3 | 11785 MB | 15894 MB | 7.0× | 0 MB |  |
| `http-range` | 3G | ok | 0.07 s | 44949.2 | 12352 MB | 15657 MB | 9.0× | 3072 MB | repeat 0.02s |
| `http-range` | 3.8G | ok | 0.02 s | 250467.6 | 18745 MB | 22873 MB | 10.6× | 3900 MB | repeat 0.01s |
| `iris-fetch` | 3G | ok | 14.71 s | 208.8 | 6205 MB | 12561 MB | 6.0× | 3072 MB |  |
| `iris-fetch` | 3.8G | ok | 16.21 s | 240.6 | 7863 MB | 15876 MB | 6.0× | 3900 MB |  |
| `clay-commit` | 3G | ok | 31.37 s | 97.9 | 12352 MB | 15657 MB | 9.0× | 3072 MB |  |
| `clay-commit` | 3.8G | ok | 37.29 s | 104.6 | 18744 MB | 22873 MB | 10.6× | 3900 MB |  |
| `clay-mount` | 3G | ok | 8.04 s | 382.2 | 12356 MB | 15657 MB | 9.0× | 3072 MB | whole desk remounted |
| `clay-mount` | 3.8G | fail | 641.35 s |  | 18745 MB | 22873 MB | 10.6× | 3900 MB | HTTP Error 504: gateway timeout / zod log: mdns: fake-zod registered on all interfaces / mars: event 135: effects too large to send (7314860040 bytes, past the cap of 4294967295): dropped |
| `conn-result` | 3G | ok | 11.33 s | 271.2 | 9172 MB | 12590 MB | 6.9× | 0 MB |  |
| `conn-result` | 3.8G | ok | 10.45 s | 373.1 | 11496 MB | 15905 MB | 6.9× | 0 MB |  |
| `conn-arg` | 3G | ok | 14.61 s | 210.3 | 6205 MB | 9542 MB | 5.0× | 3072 MB |  |
| `conn-arg` | 3.8G | ok | 16.08 s | 242.6 | 7863 MB | 12028 MB | 5.0× | 3900 MB |  |

### all-32-default

Binary: `urbit 5.0-0000000 once (32-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 1M | ok | 0.05 s | 18.5 | 58 MB | 279 MB | 0.0× | 1 MB |  |
| `http-upload` | 16M | ok | 0.09 s | 187.0 | 74 MB | 304 MB | 2.5× | 16 MB |  |
| `http-upload` | 64M | ok | 0.28 s | 228.0 | 228 MB | 424 MB | 4.9× | 64 MB |  |
| `http-upload` | 128M | ok | 0.54 s | 236.0 | 420 MB | 592 MB | 5.3× | 128 MB |  |
| `http-upload` | 256M | ok | 1.34 s | 191.5 | 804 MB | 1000 MB | 5.7× | 256 MB |  |
| `http-upload` | 512M | crash | 1.21 s |  | 1082 MB | 488 MB | 2.4× | 0 MB | zod died: 14  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 15  -                                   - |
| `http-download` | 1M | ok | 0.05 s | 19.2 | 58 MB | 279 MB | 0.0× | 0 MB |  |
| `http-download` | 16M | ok | 0.04 s | 364.8 | 58 MB | 279 MB | 0.0× | 0 MB |  |
| `http-download` | 64M | ok | 0.21 s | 307.9 | 77 MB | 446 MB | 2.9× | 0 MB |  |
| `http-download` | 128M | ok | 0.35 s | 360.9 | 420 MB | 702 MB | 6.1× | 0 MB |  |
| `http-download` | 256M | ok | 0.69 s | 370.4 | 804 MB | 1214 MB | 6.6× | 0 MB |  |
| `http-download` | 512M | crash | 3.74 s |  | 473 MB | 1781 MB | 3.7× | 0 MB | zod died: pier: serf unexpectedly shut down |
| `http-range` | 16M | ok | 0.07 s | 223.2 | 68 MB | 326 MB | 3.7× | 16 MB | repeat 0.01s |
| `http-range` | 64M | ok | 0.02 s | 3989.9 | 174 MB | 484 MB | 5.0× | 64 MB | repeat 0.01s |
| `http-range` | 128M | ok | 0.02 s | 8083.6 | 492 MB | 900 MB | 8.2× | 128 MB | repeat 0.01s |
| `http-range` | 256M | ok | 0.02 s | 14698.1 | 1253 MB | 1668 MB | 10.1× | 256 MB | repeat 0.01s |
| `http-range` | 512M | crash | 1.10 s |  | 1313 MB | 900 MB | 3.7× | 0 MB | zod died: 20  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 21  -                                   - |
| `iris-fetch` | 1M | ok | 0.07 s | 15.0 | 58 MB | 280 MB | 0.0× | 1 MB |  |
| `iris-fetch` | 16M | ok | 0.08 s | 194.7 | 58 MB | 280 MB | 0.0× | 16 MB |  |
| `iris-fetch` | 64M | ok | 0.28 s | 231.7 | 164 MB | 426 MB | 3.9× | 64 MB |  |
| `iris-fetch` | 128M | ok | 0.56 s | 226.8 | 293 MB | 656 MB | 4.8× | 128 MB |  |
| `iris-fetch` | 256M | ok | 1.33 s | 192.9 | 549 MB | 1207 MB | 5.5× | 256 MB |  |
| `iris-fetch` | 512M | fail | 0.02 s |  | 293 MB | 695 MB | 1.3× | 0 MB | got 0 bytes / zod log: mdns: fake-zod registered on all interfaces / http: fail (11, 504): response body too large: 536870912 bytes, past the limit of 536870904 |
| `clay-commit` | 1M | ok | 2.77 s | 0.4 | 58 MB | 280 MB | 1.1× | 1 MB |  |
| `clay-commit` | 16M | ok | 2.86 s | 5.6 | 58 MB | 296 MB | 1.0× | 16 MB |  |
| `clay-commit` | 64M | ok | 3.29 s | 19.5 | 187 MB | 495 MB | 5.4× | 64 MB |  |
| `clay-commit` | 128M | ok | 3.86 s | 33.1 | 613 MB | 895 MB | 9.1× | 128 MB |  |
| `clay-commit` | 256M | ok | 5.00 s | 51.2 | 1253 MB | 1668 MB | 10.1× | 256 MB |  |
| `clay-commit` | 512M | crash | 1.05 s |  | 1430 MB | 900 MB | 3.9× | 0 MB | zod died: 20  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 21  -                                   - |
| `clay-mount` | 1M | ok | 0.05 s | 21.2 | 58 MB | 279 MB | 1.1× | 1 MB | whole desk remounted |
| `clay-mount` | 16M | ok | 0.09 s | 186.6 | 68 MB | 295 MB | 1.7× | 16 MB | whole desk remounted |
| `clay-mount` | 64M | ok | 0.24 s | 264.9 | 313 MB | 490 MB | 7.3× | 64 MB | whole desk remounted |
| `clay-mount` | 128M | ok | 0.55 s | 233.0 | 698 MB | 842 MB | 9.4× | 128 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 1.17 s | 218.4 | 1466 MB | 1668 MB | 10.9× | 256 MB | whole desk remounted |
| `clay-mount` | 512M | crash | 1.21 s |  | 1424 MB | 900 MB | 3.9× | 0 MB | zod died: 20  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 21  -                                   - |
| `conn-result` | 4K | ok | 0.04 s | 0.1 | 58 MB | 278 MB | 0.0× | 0 MB |  |
| `conn-result` | 64K | ok | 0.01 s | 7.7 | 58 MB | 278 MB | 0.7× | 0 MB |  |
| `conn-result` | 1M | ok | 0.01 s | 75.4 | 58 MB | 278 MB | 0.0× | 0 MB |  |
| `conn-result` | 16M | ok | 0.06 s | 251.5 | 58 MB | 278 MB | 0.0× | 0 MB |  |
| `conn-result` | 64M | ok | 0.24 s | 272.2 | 164 MB | 434 MB | 4.1× | 0 MB |  |
| `conn-result` | 128M | ok | 0.41 s | 312.0 | 296 MB | 707 MB | 5.2× | 0 MB |  |
| `conn-result` | 256M | ok | 0.78 s | 326.9 | 644 MB | 1219 MB | 6.0× | 0 MB |  |
| `conn-result` | 512M | fail | 3.84 s |  | 293 MB | 1786 MB | 3.4× | 0 MB | conn closed / zod log: pier: serf unexpectedly shut down |
| `conn-arg` | 4K | ok | 0.01 s | 0.4 | 58 MB | 278 MB | 0.0× | 0 MB |  |
| `conn-arg` | 64K | ok | 0.01 s | 7.5 | 58 MB | 278 MB | 0.6× | 0 MB |  |
| `conn-arg` | 1M | ok | 0.01 s | 78.6 | 58 MB | 278 MB | 0.1× | 1 MB |  |
| `conn-arg` | 16M | ok | 0.08 s | 212.3 | 58 MB | 278 MB | 0.0× | 16 MB |  |
| `conn-arg` | 64M | ok | 0.29 s | 218.4 | 164 MB | 363 MB | 3.0× | 64 MB |  |
| `conn-arg` | 128M | ok | 0.54 s | 238.1 | 292 MB | 617 MB | 4.5× | 128 MB |  |
| `conn-arg` | 256M | ok | 1.07 s | 239.0 | 548 MB | 1001 MB | 4.7× | 256 MB |  |
| `conn-arg` | 512M | crash | 0.70 s |  | 965 MB | 489 MB | 2.2× | 0 MB | zod died: 14  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 15  -                                   - |
| `ames-poke` | 64K | ok | 0.61 s | 0.1 | 58 MB | 279 MB | 4.5× | 0 MB |  |
| `ames-poke` | 1M | ok | 0.60 s | 1.7 | 58 MB | 281 MB | 2.8× | 2 MB |  |
| `ames-poke` | 16M | ok | 5.48 s | 2.9 | 58 MB | 319 MB | 2.5× | 38 MB |  |
| `ames-poke` | 64M | ok | 22.86 s | 2.8 | 58 MB | 617 MB | 5.3× | 146 MB |  |
| `ames-poke` | 128M | ok | 47.71 s | 2.7 | 58 MB | 1161 MB | 6.9× | 277 MB |  |
| `ames-poke` | 256M | ok | 105.66 s | 2.4 | 58 MB | 2136 MB | 7.3× | 525 MB |  |
| `ames-poke` | 512M | fail | 0.27 s |  | 58 MB | 2136 MB | 3.6× | 0 MB | conn: '(7, (1818845538, ((1701668205, ((1702063986, (((58, 0), (0, 0)), ((1702063986, (((47, 0), ((47, 0), 0)), ((1717658988, (116, (101, (100, 0)))), ((1717658988, (108, (97, (116, (111, (109, (45, ( / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `mesa-poke` | 64K | ok | 0.21 s | 0.3 | 58 MB | 280 MB | 1.8× | 0 MB |  |
| `mesa-poke` | 1M | ok | 0.48 s | 2.1 | 60 MB | 280 MB | 1.4× | 1 MB |  |
| `mesa-poke` | 16M | ok | 0.78 s | 20.5 | 78 MB | 294 MB | 2.1× | 16 MB |  |
| `mesa-poke` | 64M | ok | 2.77 s | 23.1 | 165 MB | 503 MB | 5.2× | 64 MB |  |
| `mesa-poke` | 128M | ok | 107.55 s | 1.2 | 408 MB | 841 MB | 7.1× | 128 MB |  |
| `mesa-poke` | 256M | timeout | 504.11 s |  | 165 MB | 588 MB | 1.6× | 0 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `clay-remote-ames` | 64K | ok | 1.91 s | 0.0 | 58 MB | 280 MB | 7.2× | 0 MB |  |
| `clay-remote-ames` | 1M | ok | 0.35 s | 2.9 | 58 MB | 281 MB | 1.4× | 1 MB |  |
| `clay-remote-ames` | 16M | ok | 5.75 s | 2.8 | 74 MB | 305 MB | 2.6× | 18 MB |  |
| `clay-remote-ames` | 64M | ok | 24.28 s | 2.6 | 166 MB | 508 MB | 5.3× | 71 MB |  |
| `clay-remote-ames` | 128M | ok | 50.47 s | 2.5 | 614 MB | 966 MB | 9.7× | 141 MB |  |
| `clay-remote-ames` | 256M | ok | 103.85 s | 2.5 | 1255 MB | 1904 MB | 11.0× | 282 MB |  |
| `clay-remote-ames` | 512M | crash | 1.06 s |  | 1411 MB | 998 MB | 4.0× | 0 MB | zod died: 20  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 21  -                                   - |
| `clay-remote-mesa` | 64K | ok | 1.29 s | 0.0 | 58 MB | 280 MB | 4.7× | 0 MB |  |
| `clay-remote-mesa` | 1M | ok | 0.47 s | 2.1 | 59 MB | 281 MB | 2.5× | 1 MB |  |
| `clay-remote-mesa` | 16M | ok | 0.99 s | 16.2 | 88 MB | 296 MB | 2.9× | 16 MB |  |
| `clay-remote-mesa` | 64M | ok | 2.70 s | 23.7 | 259 MB | 509 MB | 6.7× | 64 MB |  |
| `clay-remote-mesa` | 128M | ok | 5.36 s | 23.9 | 865 MB | 1039 MB | 12.2× | 128 MB |  |
| `clay-remote-mesa` | 256M | timeout | 509.14 s |  | 1787 MB | 2220 MB | 14.3× | 256 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |

### all-64-loom36-fresh-1

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 256M | ok | 1.18 s | 216.7 | 827 MB | 1101 MB | 5.7× | 278 MB |  |
| `http-upload` | 1G | ok | 4.47 s | 229.3 | 3131 MB | 3406 MB | 5.9× | 1046 MB |  |
| `http-upload` | 2G | ok | 8.67 s | 236.1 | 6204 MB | 6478 MB | 6.0× | 2048 MB |  |
| `http-download` | 256M | ok | 0.89 s | 286.9 | 799 MB | 1270 MB | 6.7× | 0 MB |  |
| `http-download` | 1G | ok | 3.31 s | 309.1 | 3131 MB | 4385 MB | 7.0× | 0 MB |  |
| `http-download` | 2G | ok | 6.64 s | 308.5 | 6204 MB | 8482 MB | 7.0× | 0 MB |  |
| `iris-fetch` | 256M | ok | 1.28 s | 199.4 | 571 MB | 1294 MB | 5.5× | 256 MB |  |
| `iris-fetch` | 1G | ok | 4.76 s | 215.3 | 2108 MB | 4366 MB | 5.9× | 1024 MB |  |
| `iris-fetch` | 2G | ok | 9.28 s | 220.7 | 4156 MB | 8463 MB | 5.9× | 2048 MB |  |
| `clay-commit` | 256M | ok | 5.03 s | 50.9 | 1083 MB | 1574 MB | 8.6× | 256 MB |  |
| `clay-commit` | 1G | ok | 11.77 s | 87.0 | 4157 MB | 5415 MB | 8.9× | 1024 MB |  |
| `clay-commit` | 2G | ok | 20.51 s | 99.9 | 8254 MB | 10536 MB | 9.0× | 2048 MB |  |
| `clay-mount` | 256M | ok | 0.66 s | 389.2 | 1088 MB | 1575 MB | 8.6× | 256 MB | whole desk remounted |
| `clay-mount` | 1G | ok | 2.49 s | 410.6 | 4161 MB | 5415 MB | 8.9× | 1024 MB | whole desk remounted |
| `clay-mount` | 2G | ok | 4.86 s | 421.7 | 8258 MB | 10536 MB | 9.0× | 2048 MB | whole desk remounted |
| `conn-result` | 256M | ok | 1.00 s | 255.1 | 819 MB | 1319 MB | 6.9× | 0 MB |  |
| `conn-result` | 1G | ok | 3.60 s | 284.2 | 2987 MB | 4393 MB | 6.9× | 0 MB |  |
| `conn-result` | 2G | ok | 7.12 s | 287.6 | 6111 MB | 8452 MB | 6.9× | 0 MB |  |
| `conn-arg` | 256M | ok | 1.16 s | 219.9 | 571 MB | 1092 MB | 4.7× | 256 MB |  |
| `conn-arg` | 1G | ok | 4.66 s | 219.6 | 2108 MB | 3398 MB | 4.9× | 1024 MB |  |
| `conn-arg` | 2G | ok | 9.08 s | 225.6 | 4156 MB | 6470 MB | 5.0× | 2048 MB |  |

### all-64-loom36-fresh-2

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 256M | ok | 1.20 s | 213.7 | 827 MB | 1101 MB | 5.7× | 256 MB |  |
| `http-upload` | 1G | ok | 4.40 s | 232.8 | 3132 MB | 3405 MB | 5.9× | 1024 MB |  |
| `http-upload` | 2G | ok | 8.66 s | 236.6 | 6204 MB | 6478 MB | 6.0× | 2048 MB |  |
| `http-download` | 256M | ok | 0.89 s | 286.6 | 764 MB | 1269 MB | 6.5× | 0 MB |  |
| `http-download` | 1G | ok | 3.27 s | 313.1 | 3131 MB | 4385 MB | 7.0× | 0 MB |  |
| `http-download` | 2G | ok | 6.59 s | 310.8 | 6204 MB | 8483 MB | 7.0× | 0 MB |  |
| `iris-fetch` | 256M | ok | 1.24 s | 207.2 | 571 MB | 1293 MB | 5.8× | 256 MB |  |
| `iris-fetch` | 1G | ok | 4.65 s | 220.1 | 2108 MB | 4366 MB | 6.0× | 1024 MB |  |
| `iris-fetch` | 2G | ok | 9.17 s | 223.4 | 4157 MB | 8464 MB | 6.0× | 2070 MB |  |
| `clay-commit` | 256M | ok | 5.00 s | 51.2 | 1083 MB | 1575 MB | 8.6× | 256 MB |  |
| `clay-commit` | 1G | ok | 11.74 s | 87.2 | 4156 MB | 5416 MB | 8.9× | 1024 MB |  |
| `clay-commit` | 2G | ok | 20.73 s | 98.8 | 8254 MB | 10537 MB | 9.0× | 2048 MB |  |
| `clay-mount` | 256M | ok | 0.66 s | 388.3 | 1087 MB | 1574 MB | 8.6× | 256 MB | whole desk remounted |
| `clay-mount` | 1G | ok | 2.51 s | 407.5 | 4161 MB | 5416 MB | 8.9× | 1024 MB | whole desk remounted |
| `clay-mount` | 2G | ok | 4.93 s | 415.3 | 8258 MB | 10537 MB | 9.0× | 2048 MB | whole desk remounted |
| `conn-result` | 256M | ok | 1.01 s | 254.4 | 821 MB | 1320 MB | 6.6× | 0 MB |  |
| `conn-result` | 1G | ok | 3.59 s | 285.5 | 2992 MB | 4393 MB | 6.8× | 0 MB |  |
| `conn-result` | 2G | ok | 7.10 s | 288.4 | 6179 MB | 8491 MB | 6.9× | 0 MB |  |
| `conn-arg` | 256M | ok | 1.17 s | 219.2 | 571 MB | 1093 MB | 4.7× | 256 MB |  |
| `conn-arg` | 1G | ok | 4.60 s | 222.8 | 2107 MB | 3397 MB | 4.9× | 1024 MB |  |
| `conn-arg` | 2G | ok | 8.92 s | 229.5 | 4156 MB | 6468 MB | 5.0× | 2048 MB |  |

### all-64-loom36-fresh-3

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 256M | ok | 1.15 s | 221.7 | 827 MB | 1100 MB | 5.7× | 256 MB |  |
| `http-upload` | 1G | ok | 4.37 s | 234.4 | 3132 MB | 3406 MB | 5.9× | 1024 MB |  |
| `http-upload` | 2G | ok | 8.71 s | 235.2 | 6204 MB | 6477 MB | 6.0× | 2048 MB |  |
| `http-download` | 256M | ok | 0.88 s | 290.2 | 676 MB | 1312 MB | 6.0× | 0 MB |  |
| `http-download` | 1G | ok | 3.30 s | 309.9 | 3132 MB | 4386 MB | 6.9× | 0 MB |  |
| `http-download` | 2G | ok | 6.60 s | 310.1 | 6204 MB | 8484 MB | 6.9× | 0 MB |  |
| `iris-fetch` | 256M | ok | 1.24 s | 206.3 | 571 MB | 1294 MB | 5.5× | 256 MB |  |
| `iris-fetch` | 1G | ok | 4.72 s | 216.8 | 2108 MB | 4367 MB | 5.9× | 1024 MB |  |
| `iris-fetch` | 2G | ok | 9.20 s | 222.6 | 4156 MB | 8464 MB | 5.9× | 2048 MB |  |
| `clay-commit` | 256M | ok | 5.01 s | 51.1 | 1084 MB | 1575 MB | 8.6× | 256 MB |  |
| `clay-commit` | 1G | ok | 11.74 s | 87.2 | 4157 MB | 5415 MB | 8.9× | 1024 MB |  |
| `clay-commit` | 2G | ok | 20.68 s | 99.0 | 8254 MB | 10536 MB | 9.0× | 2048 MB |  |
| `clay-mount` | 256M | ok | 0.66 s | 385.1 | 1088 MB | 1575 MB | 8.6× | 256 MB | whole desk remounted |
| `clay-mount` | 1G | ok | 2.49 s | 412.0 | 4161 MB | 5413 MB | 8.9× | 1024 MB | whole desk remounted |
| `clay-mount` | 2G | ok | 4.94 s | 414.6 | 8258 MB | 10537 MB | 9.0× | 2048 MB | whole desk remounted |
| `conn-result` | 256M | ok | 1.00 s | 255.9 | 713 MB | 1319 MB | 6.2× | 0 MB |  |
| `conn-result` | 1G | ok | 3.63 s | 282.0 | 2915 MB | 4393 MB | 6.7× | 0 MB |  |
| `conn-result` | 2G | ok | 7.11 s | 288.1 | 6155 MB | 8492 MB | 6.9× | 0 MB |  |
| `conn-arg` | 256M | ok | 1.19 s | 215.4 | 571 MB | 1092 MB | 4.7× | 256 MB |  |
| `conn-arg` | 1G | ok | 4.56 s | 224.6 | 2108 MB | 3397 MB | 4.9× | 1024 MB |  |
| `conn-arg` | 2G | ok | 8.99 s | 227.7 | 4156 MB | 6469 MB | 5.0× | 2048 MB |  |

### all-ipc-64-loom36-fresh-1

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 256M | ok | 1.11 s | 229.7 | 827 MB | 1101 MB | 5.7× | 278 MB |  |
| `http-upload` | 1G | ok | 4.25 s | 241.0 | 3131 MB | 3406 MB | 5.9× | 1024 MB |  |
| `http-upload` | 2G | ok | 8.34 s | 245.6 | 6204 MB | 6477 MB | 6.0× | 2048 MB |  |
| `http-download` | 256M | ok | 0.83 s | 308.8 | 827 MB | 1312 MB | 6.6× | 0 MB |  |
| `http-download` | 1G | ok | 3.11 s | 329.2 | 3132 MB | 4385 MB | 6.9× | 0 MB |  |
| `http-download` | 2G | ok | 6.54 s | 313.2 | 6204 MB | 8484 MB | 6.9× | 0 MB |  |
| `iris-fetch` | 256M | ok | 1.16 s | 221.0 | 571 MB | 1294 MB | 5.5× | 256 MB |  |
| `iris-fetch` | 1G | ok | 4.46 s | 229.6 | 2108 MB | 4367 MB | 5.9× | 1024 MB |  |
| `iris-fetch` | 2G | ok | 8.91 s | 229.9 | 4157 MB | 8463 MB | 5.9× | 2048 MB |  |
| `clay-commit` | 256M | ok | 4.89 s | 52.3 | 1084 MB | 1575 MB | 8.6× | 256 MB |  |
| `clay-commit` | 1G | ok | 11.44 s | 89.5 | 4157 MB | 5415 MB | 8.9× | 1024 MB |  |
| `clay-commit` | 2G | ok | 20.08 s | 102.0 | 8254 MB | 10536 MB | 9.0× | 2048 MB |  |
| `clay-mount` | 256M | ok | 0.67 s | 380.9 | 1088 MB | 1575 MB | 8.6× | 256 MB | whole desk remounted |
| `clay-mount` | 1G | ok | 2.42 s | 423.4 | 4161 MB | 5416 MB | 8.9× | 1024 MB | whole desk remounted |
| `clay-mount` | 2G | ok | 4.84 s | 423.5 | 8258 MB | 10536 MB | 9.0× | 2048 MB | whole desk remounted |
| `conn-result` | 256M | ok | 0.94 s | 272.1 | 627 MB | 1320 MB | 5.8× | 0 MB |  |
| `conn-result` | 1G | ok | 3.55 s | 288.0 | 3116 MB | 4394 MB | 6.9× | 0 MB |  |
| `conn-result` | 2G | ok | 7.04 s | 290.9 | 6049 MB | 8492 MB | 6.9× | 0 MB |  |
| `conn-arg` | 256M | ok | 1.14 s | 223.8 | 571 MB | 1092 MB | 4.7× | 256 MB |  |
| `conn-arg` | 1G | ok | 4.40 s | 233.0 | 2108 MB | 3397 MB | 4.9× | 1024 MB |  |
| `conn-arg` | 2G | ok | 8.67 s | 236.1 | 4156 MB | 6470 MB | 5.0× | 2048 MB |  |

### all-ipc-64-loom36-fresh-2

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 256M | ok | 1.13 s | 225.6 | 827 MB | 1100 MB | 5.7× | 256 MB |  |
| `http-upload` | 1G | ok | 4.25 s | 241.0 | 3131 MB | 3405 MB | 5.9× | 1024 MB |  |
| `http-upload` | 2G | ok | 8.37 s | 244.7 | 6204 MB | 6477 MB | 6.0× | 2048 MB |  |
| `http-download` | 256M | ok | 0.82 s | 310.3 | 827 MB | 1312 MB | 6.9× | 0 MB |  |
| `http-download` | 1G | ok | 3.43 s | 298.8 | 3153 MB | 4369 MB | 7.0× | 22 MB |  |
| `http-download` | 2G | ok | 6.57 s | 311.7 | 6204 MB | 8483 MB | 7.0× | 0 MB |  |
| `iris-fetch` | 256M | ok | 1.19 s | 215.9 | 571 MB | 1293 MB | 5.5× | 256 MB |  |
| `iris-fetch` | 1G | ok | 4.53 s | 226.2 | 2108 MB | 4365 MB | 5.9× | 1024 MB |  |
| `iris-fetch` | 2G | ok | 8.88 s | 230.5 | 4157 MB | 8463 MB | 5.9× | 2048 MB |  |
| `clay-commit` | 256M | ok | 4.91 s | 52.2 | 1084 MB | 1574 MB | 8.6× | 256 MB |  |
| `clay-commit` | 1G | ok | 11.43 s | 89.6 | 4157 MB | 5416 MB | 8.9× | 1024 MB |  |
| `clay-commit` | 2G | ok | 20.28 s | 101.0 | 8254 MB | 10536 MB | 9.0× | 2048 MB |  |
| `clay-mount` | 256M | ok | 0.64 s | 398.1 | 1088 MB | 1574 MB | 8.9× | 256 MB | whole desk remounted |
| `clay-mount` | 1G | ok | 2.44 s | 420.2 | 4161 MB | 5416 MB | 9.0× | 1046 MB | whole desk remounted |
| `clay-mount` | 2G | ok | 4.88 s | 419.5 | 8258 MB | 10536 MB | 9.0× | 2048 MB | whole desk remounted |
| `conn-result` | 256M | ok | 0.99 s | 259.2 | 628 MB | 1320 MB | 5.8× | 0 MB |  |
| `conn-result` | 1G | ok | 3.56 s | 288.0 | 3122 MB | 4393 MB | 6.9× | 0 MB |  |
| `conn-result` | 2G | ok | 7.07 s | 289.5 | 5961 MB | 8491 MB | 6.8× | 0 MB |  |
| `conn-arg` | 256M | ok | 1.12 s | 227.8 | 571 MB | 1092 MB | 4.7× | 256 MB |  |
| `conn-arg` | 1G | ok | 4.34 s | 235.8 | 2108 MB | 3398 MB | 4.9× | 1024 MB |  |
| `conn-arg` | 2G | ok | 8.68 s | 236.0 | 4156 MB | 6470 MB | 5.0× | 2048 MB |  |

### all-ipc-64-loom36-fresh-3

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 256M | ok | 1.16 s | 221.0 | 844 MB | 1018 MB | 5.9× | 256 MB |  |
| `http-upload` | 1G | ok | 4.22 s | 242.6 | 3132 MB | 3406 MB | 6.0× | 1024 MB |  |
| `http-upload` | 2G | ok | 8.41 s | 243.6 | 6204 MB | 6477 MB | 6.0× | 2048 MB |  |
| `http-download` | 256M | ok | 0.82 s | 313.4 | 827 MB | 1311 MB | 6.6× | 0 MB |  |
| `http-download` | 1G | ok | 3.12 s | 328.6 | 3131 MB | 4386 MB | 6.9× | 0 MB |  |
| `http-download` | 2G | ok | 6.59 s | 310.8 | 6204 MB | 8483 MB | 6.9× | 0 MB |  |
| `iris-fetch` | 256M | ok | 1.19 s | 215.4 | 571 MB | 1294 MB | 5.5× | 256 MB |  |
| `iris-fetch` | 1G | ok | 4.50 s | 227.4 | 2108 MB | 4366 MB | 5.9× | 1024 MB |  |
| `iris-fetch` | 2G | ok | 9.16 s | 223.5 | 4157 MB | 8463 MB | 5.9× | 2048 MB |  |
| `clay-commit` | 256M | ok | 4.96 s | 51.7 | 1084 MB | 1574 MB | 8.6× | 256 MB |  |
| `clay-commit` | 1G | ok | 11.47 s | 89.3 | 4156 MB | 5415 MB | 8.9× | 1024 MB |  |
| `clay-commit` | 2G | ok | 20.22 s | 101.3 | 8254 MB | 10537 MB | 9.0× | 2048 MB |  |
| `clay-mount` | 256M | ok | 0.65 s | 393.1 | 1088 MB | 1574 MB | 8.6× | 256 MB | whole desk remounted |
| `clay-mount` | 1G | ok | 2.44 s | 419.5 | 4161 MB | 5416 MB | 8.9× | 1024 MB | whole desk remounted |
| `clay-mount` | 2G | ok | 4.81 s | 426.2 | 8258 MB | 10536 MB | 9.0× | 2048 MB | whole desk remounted |
| `conn-result` | 256M | ok | 0.99 s | 259.0 | 623 MB | 1320 MB | 5.8× | 0 MB |  |
| `conn-result` | 1G | ok | 3.53 s | 290.1 | 2834 MB | 4394 MB | 6.6× | 0 MB |  |
| `conn-result` | 2G | ok | 7.07 s | 289.8 | 5973 MB | 8492 MB | 6.8× | 0 MB |  |
| `conn-arg` | 256M | ok | 1.14 s | 224.3 | 593 MB | 1093 MB | 5.1× | 278 MB |  |
| `conn-arg` | 1G | ok | 4.41 s | 232.4 | 2108 MB | 3397 MB | 5.0× | 1024 MB |  |
| `conn-arg` | 2G | ok | 8.69 s | 235.7 | 4156 MB | 6469 MB | 5.0× | 2048 MB |  |

### all-32-fresh

Binary: `urbit 5.0-0000000 once (32-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 64M | ok | 0.34 s | 187.1 | 229 MB | 402 MB | 4.6× | 64 MB |  |
| `http-upload` | 256M | ok | 1.16 s | 221.3 | 804 MB | 1005 MB | 5.8× | 256 MB |  |
| `http-download` | 64M | ok | 0.26 s | 245.5 | 172 MB | 385 MB | 3.4× | 0 MB |  |
| `http-download` | 256M | ok | 0.89 s | 288.9 | 636 MB | 1216 MB | 5.9× | 0 MB |  |
| `iris-fetch` | 64M | ok | 0.47 s | 137.3 | 186 MB | 438 MB | 6.0× | 86 MB |  |
| `iris-fetch` | 256M | ok | 1.20 s | 212.8 | 549 MB | 1207 MB | 5.9× | 256 MB |  |
| `clay-commit` | 64M | ok | 3.32 s | 19.3 | 228 MB | 515 MB | 6.3× | 64 MB |  |
| `clay-commit` | 256M | ok | 4.99 s | 51.3 | 1061 MB | 1475 MB | 8.6× | 256 MB |  |
| `clay-mount` | 64M | ok | 0.20 s | 316.1 | 283 MB | 475 MB | 6.6× | 64 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 0.65 s | 392.0 | 1065 MB | 1475 MB | 8.6× | 256 MB | whole desk remounted |
| `conn-result` | 64M | ok | 0.29 s | 223.4 | 157 MB | 388 MB | 3.2× | 0 MB |  |
| `conn-result` | 256M | ok | 0.96 s | 267.2 | 754 MB | 1220 MB | 6.4× | 0 MB |  |
| `conn-arg` | 64M | ok | 0.31 s | 207.5 | 164 MB | 414 MB | 3.8× | 64 MB |  |
| `conn-arg` | 256M | ok | 1.18 s | 216.9 | 549 MB | 1000 MB | 4.7× | 256 MB |  |
