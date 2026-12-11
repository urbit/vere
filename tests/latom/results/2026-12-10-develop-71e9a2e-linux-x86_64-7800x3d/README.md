# Large-atom benchmarks: `develop` at `71e9a2e`, Linux x86-64, Ryzen 7800X3D

Run 2026-12-10 and 2026-12-11. Raw rows are in the `.jsonl` files beside this one; the tables at the end are `latom.py report` over them. The candidate fixes measured on the same host are in `../2026-12-10-candidates-linux-x86_64-7800x3d/`.

This host has enough memory to run 1 GB to 4 GB payloads without swapping, which neither the 24 GB Mac (`../2026-12-09-develop-71e9a2e-macos-arm64/`) nor the 7.9 GB Linux VM (`../2026-12-10-develop-71e9a2e-linux-x86_64/`) could.

| | |
|---|---|
| Source | `develop` at `71e9a2eda8` (the base of `ml/latom-all`), ReleaseFast, static `x86_64-linux-musl`, built on this host with zig 0.15.2 |
| Binaries | `urbit 5.0-0000000 once (64-bit)`, sha256 `5c62652b…a4bf4f6`; `urbit 5.0-0000000 once (32-bit)`, sha256 `57a54d21…5827ec3`. The version string carries no commit hash |
| Suite | `tests/latom` from `ml/latom` at `0dd686a960`. The `--no-swap` option of `plot` was added afterwards and changes only the charts |
| Machine | AMD Ryzen 7 7800X3D (8 cores, 16 threads), 93 GB RAM, 102 GB swap file, Ubuntu 22.04.5, Linux 6.8.0-136, ext4 on NVMe. `/tmp`, where h2o spills large request bodies, is on the same ext4 disk, not tmpfs |
| Pill | `urbit/urbit` `bin/brass.pill` at `88c6173048` |
| Work directory | `--work` on the same ext4 disk, 600 GB free |

| File | Configuration | Sweep | Passes |
|---|---|---|---|
| `develop-64-default.jsonl` | 64-bit, no `--urbit-arg` | every scenario, to 1 GB | one |
| `develop-64-loom36.jsonl` | 64-bit, `--loom 36` | every scenario, to 4 GB | one |
| `develop-64-loom36-3g.jsonl` | 64-bit, `--loom 36` | the eight single-ship scenarios at 3G and 3900M | one |
| `develop-32-default.jsonl` | 32-bit, no `--urbit-arg` | every scenario, to 1 GB | one |
| `develop-64-loom36-fresh-{1,2,3}.jsonl` | 64-bit, `--loom 36`, `--fresh` | seven local scenarios at 256M, 1G, 2G | three |
| `develop-32-fresh.jsonl` | 32-bit, `--fresh` | the same seven at 64M, 256M | one |
| `repro-develop-iris-2g.jsonl` | 64-bit, `--loom 36` | `iris-fetch` at 2G alone, to keep the ship log of its crash | one |

`--fresh` runs were given `--max-size 2G`, and the 3G/3900M runs `--max-size 4G`. Without it `--max-size` defaults to 1G and silently drops the larger `--sizes`.

**One run or three.** Only the `--fresh` 64-bit files have three passes. Every other number here, including every limit and the whole 32-bit column, comes from one run.

## Largest size that worked

"Largest tried" means the sweep ended without a failure. Notes quote the ship log lines the suite recorded with the failure.

| Scenario | 64-bit, default flags | 64-bit, `--loom 36` (sweep, then 3G and 3900M) | 32-bit, default flags |
|---|---|---|---|
| `http-upload` | 512M; 1G: `request entity is too large 413` | 512M; 1G and 3G: `413` | 256M; 512M: crash |
| `http-download` | 512M; 1G: fail, `5 500`, log `bail: 3` | **3900M**; 4G: `15 504`, log `mars: event 110: effects too large to send (4294967520 bytes, past the cap of 4294967295): dropped` | 256M; 512M: crash, `pier: serf unexpectedly shut down` |
| `http-range` | 256M; 512M: timeout, log `bail: meme` | 1G (largest tried in the sweep); 3G: timeout, log `wrong # of bytes read in file …/f3221225472.atom: 3221225472 2147479552` | 256M; 512M: crash |
| `iris-fetch` | 512M; 1G: timeout, log `bail: meme` | 1G; **2G and 3G: crash**. At 2G the ship log has `bail: fail` in `_cttp_bods_to_octs` (below); at 3G only the last backtrace lines were kept | 256M; 512M: crash |
| `clay-commit` | 256M; 512M: timeout, log `bail: meme` | 1G; **2G and 3G: timeout**, log `wrong # of bytes read in file …/f2147483648.atom: 2147483648 2147479552` | 256M; 512M: crash |
| `clay-mount` | 256M; 512M: timeout, log `bail: meme` | 1G; 2G and 3G: timeout, the same `wrong # of bytes read` line | 256M; 512M: crash |
| `conn-result` | 64K; 1M: `conn closed`, log `newt: write canceled` | 64K; 1M: the same | 64K; 1M: the same |
| `conn-arg` | 1G (largest tried) | **3900M**; 4G: refused by the driver, `a 4294967340-byte message does not fit the 32-bit frame length` | 256M; 512M: crash |
| `ames-poke` | 256M; 512M: the thread failed at once; the error noun the suite kept begins `bail`, `meme` | 1G (largest tried), 452 s | 256M; 512M: as in the 64-bit default column |
| `mesa-poke` | 128M; 256M: timeout | 128M; 256M: timeout | 128M; 256M: timeout |
| `clay-remote-ames` | 256M; 512M: timeout, log `bail: meme` | 1G (largest tried), 449 s | 256M; 512M: crash |
| `clay-remote-mesa` | 128M; 256M: timeout | 128M; 256M: timeout | 128M; 256M: timeout |

The crashes of the 32-bit build at 512M are recorded with the last two lines of the backtrace, `libc_start_main_stage2 …/musl/src/env/__libc_start_main.c:95`, except `http-download`, recorded as `pier: serf unexpectedly shut down`.

The crash of `iris-fetch` at 2G on 64-bit, from `repro-develop-iris-2g`, whose ship log was kept whole:

```
bail: fail
home: bailing out

Stacktrace:
0   u3m_stacktrace                      pkg/noun/manage.c:1101
1   u3m_bail                            pkg/noun/manage.c:0
2   _cttp_bods_to_octs                  pkg/vere/io/cttp.c:143
3   _cttp_creq_respond                  pkg/vere/io/cttp.c:762
4   _cttp_creq_on_body                  pkg/vere/io/cttp.c:798
5   on_body_content_length              …/h2o/lib/common/http1client.c:0
6   uv__read                            …/libuv/src/unix/stream.c:1148
```

## Answers

- **A 2 GB payload does cross between king and serf on Linux.** `http-download` and `conn-arg` worked at 2G in the sweep and in all three `--fresh` passes, and at 3G and 3900M. On macOS a build of the same source crashes at 2G (`mars: ipc error: invalid argument`). `iris-fetch` at 2G crashes here too, with a backtrace in the king's HTTP client (`_cttp_bods_to_octs`, `pkg/vere/io/cttp.c:143`): three `--fresh` runs of three, once in the sweep, and again at 3G.
- **A 2 GB `clay-commit` never arrives.** The king logs `wrong # of bytes read in file /…/f2147483648.atom: 2147483648 2147479552` and the commit times out after 900 s. Three `--fresh` runs of three, and once more in the sweep. On macOS it was skipped without a message. `clay-mount` at 2G stops the same way: the file has to go in through the mount first.
- **A first commit of a 1 GB file works on `develop` here**: three `--fresh` runs of three, 15.3 s (15.2–15.4), king peak 5,182 MB, serf peak 9,381 MB (9,366–9,461). On macOS it crashes the ship.
- **`mesa-poke` takes 110 s at 64 MB and 121 s at 128 MB** in each 64-bit run (one run per configuration, the same in both). On 32-bit, 64 MB took 109 s and 128 MB 121 s.
- **32-bit `develop` still crashes the ship at 512 MB on every local path,** as on the Mac and the VM. One run.
- **Ames runs at about 2.4 MB/s on this host** (2.2–2.8 from 16 MB up, in every run), two to ten times the earlier hosts, so `ames-poke` and `clay-remote-ames` reach 1 GB within the time limit on `--loom 36`.

## Time and memory: three passes with `--fresh`

64-bit, `--loom 36`, fresh ships for every size. Median of three, with the range where the runs differ. King and serf peaks are on `zod`. The comparison with the candidates is in the candidates folder.

| Scenario | Size | Branch | Result | Time, s | King peak, MB | Serf peak, MB |
|---|---|---|---|---|---|---|
| `http-upload` | 256M | develop | ok ×3 | 1.3 | 827 (827–855) | 1234 (1142–1273) |
| `http-upload` | 1G | develop | fail ×3 | | | |
| `http-upload` | 2G | develop | not run (stopped at a smaller size) | | | |
| `http-download` | 256M | develop | ok ×3 | 0.9 | 703 (670–749) | 1312 (1270–1312) |
| `http-download` | 1G | develop | ok ×3 | 3.3 | 3132 (3131–3175) | 4385 (4347–4386) |
| `http-download` | 2G | develop | ok ×3 | 6.5 (6.5–6.6) | 6204 | 8484 (8483–8484) |
| `iris-fetch` | 256M | develop | ok ×3 | 1.4 (1.4–1.5) | 647 (638–654) | 1468 (1457–1476) |
| `iris-fetch` | 1G | develop | ok ×3 | 5.7 (5.6–5.7) | 3177 (3122–3199) | 5137 (5110–5224) |
| `iris-fetch` | 2G | develop | crash ×3 | | | |
| `clay-commit` | 256M | develop | ok ×3 | 5.9 (5.8–5.9) | 1340 | 2451 (2447–2560) |
| `clay-commit` | 1G | develop | ok ×3 | 15.3 (15.2–15.4) | 5182 | 9381 (9366–9461) |
| `clay-commit` | 2G | develop | timeout ×3 | | | |
| `clay-mount` | 256M | develop | ok ×3 | 0.7 | 1344 (1344–1361) | 2368 (2342–2468) |
| `clay-mount` | 1G | develop | ok ×3 | 2.5 | 5186 (5186–5208) | 9373 (9341–9477) |
| `clay-mount` | 2G | develop | timeout ×3 | | | |
| `conn-arg` | 256M | develop | ok ×3 | 1.3 (1.2–1.3) | 571 | 1186 (1157–1213) |
| `conn-arg` | 1G | develop | ok ×3 | 4.9 (4.9–5.0) | 2108 (2107–2108) | 4258 (4193–4275) |
| `conn-arg` | 2G | develop | ok ×3 | 9.7 (9.7–9.8) | 4156 | 8380 (8346–8391) |
| `conn-result` | 256M | develop | fail ×3 | | | |
| `conn-result` | 1G | develop | not run (stopped at a smaller size) | | | |
| `conn-result` | 2G | develop | not run (stopped at a smaller size) | | | |

32-bit, `--fresh`, one pass: see the table in the candidates folder, which sets it against `ml/latom-all`.

## Swap and other load

Swap in use stayed at the 1.3 GB that other processes held before the runs started. "Pages swapped out" is the change in `pswpout` from `/proc/vmstat` over each run; MemAvailable was sampled every second.

| Run | Started | Took | Pages swapped out | Lowest MemAvailable | Other urbit processes |
|---|---|---|---|---|---|
| `develop-64-loom36-fresh-1` | 2026-12-10 13:06 | 37 min | 0 | 75.0 GB | not sampled; ran before the other session started (21:34) |
| `all-64-loom36-fresh-1` | 2026-12-10 13:43 | 9 min | 0 | 73.2 GB | not sampled; ran before the other session started (21:34) |
| `all-ipc-64-loom36-fresh-1` | 2026-12-10 13:52 | 9 min | 0 | 75.3 GB | not sampled; ran before the other session started (21:34) |
| `develop-64-loom36-fresh-2` | 2026-12-10 14:01 | 37 min | 0 | 74.7 GB | not sampled; ran before the other session started (21:34) |
| `all-64-loom36-fresh-2` | 2026-12-10 14:37 | 9 min | 0 | 73.6 GB | not sampled; ran before the other session started (21:34) |
| `all-ipc-64-loom36-fresh-2` | 2026-12-10 14:46 | 9 min | 0 | 75.4 GB | not sampled; ran before the other session started (21:34) |
| `develop-64-loom36-fresh-3` | 2026-12-10 14:55 | 37 min | 0 | 76.1 GB | not sampled; ran before the other session started (21:34) |
| `all-64-loom36-fresh-3` | 2026-12-10 15:32 | 9 min | 0 | 73.1 GB | not sampled; ran before the other session started (21:34) |
| `all-ipc-64-loom36-fresh-3` | 2026-12-10 15:41 | 9 min | 0 | 75.2 GB | not sampled; ran before the other session started (21:34) |
| `develop-32-fresh` | 2026-12-10 15:50 | 4 min | 0 | 83.7 GB | not sampled; ran before the other session started (21:34) |
| `all-32-fresh` | 2026-12-10 15:53 | 4 min | 0 | 85.8 GB | not sampled; ran before the other session started (21:34) |
| `develop-64-default` | 2026-12-10 15:58 | 109 min | 0 | 81.8 GB | not sampled; ran before the other session started (21:34) |
| `develop-64-loom36` | 2026-12-10 17:47 | 100 min | 0 | 68.9 GB | not sampled; ran before the other session started (21:34) |
| `develop-64-loom36-3g` | 2026-12-10 19:26 | 49 min | 0 | 64.4 GB | not sampled; ran before the other session started (21:34) |
| `all-64-default` | 2026-12-10 20:15 | 59 min | 0 | 76.6 GB | not sampled; ran before the other session started (21:34) |
| `all-32-default` | 2026-12-11 09:06 | 31 min | 1 | 82.4 GB | none seen (sampled every second) |
| `repro-develop-iris-2g` | 2026-12-11 09:52 | 18 s | 0 | 87.1 GB | none seen (sampled every second) |
| `develop-32-default` | 2026-12-11 10:07 | 33 min | 0 | 82.8 GB | none seen (sampled every second) |
| `all-64-loom36` | 2026-12-11 10:55 | 117 min | 23 | 67.4 GB | none seen (sampled every second) |
| `all-64-loom36-3g` | 2026-12-11 13:08 | 19 min | 61150 | 55.9 GB | none seen (sampled every second) |

From 21:34 on 2026-12-10 another session on this host ran urbit (a 32-bit ship on its own ports and repeated `urbit play` under `perf`, about one core). Three limit runs overlapped it and were discarded and run again once the host had been quiet for 15 minutes; the reruns sampled every second for any other urbit process and found none. `develop-32-default.jsonl` is the rerun.

## Charts

Drawn by `latom.py plot --no-swap` from the files in this folder. Limits and time pool every file of a series (`64-bit, --loom 36` pools the sweep, the 3G/3900M run and the three `--fresh` passes; `32-bit` pools the sweep and the `--fresh` pass), and a repeated cell is drawn at its median with its range. The memory chart is drawn from the `--fresh` files only. Each chart is also an `.svg` here; opened on its own, a marker shows its value on hover.

![Largest payload that worked](limits.svg)

![Wall time by payload size](time.svg)

![Peak memory by payload size, --fresh only](memory.svg)

## Caveats

- Every limit, and every 32-bit number, is from one run. Only the 64-bit `--fresh` cells have three.
- Memory is sampled every 100 ms and can miss the peak of a sub-second test.
- Sweep files share ships across sizes, so their peaks include what earlier sizes left behind; use the `--fresh` table and chart for memory.
- The `ames-poke` error at 512M is quoted only as far as the suite kept it: the note is cut at 200 characters.
- The snapshot is not measured.

## Full results

### Largest size that worked

| Scenario | develop-64-default | develop-64-loom36 | develop-64-loom36-3g | develop-32-default | develop-64-loom36-fresh-1 | develop-64-loom36-fresh-2 | develop-64-loom36-fresh-3 | develop-32-fresh | repro-develop-iris-2g |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 512M (fail at 1G) | 512M (fail at 1G) | none (fail at 3G) | 256M (crash at 512M) | 256M (fail at 1G) | 256M (fail at 1G) | 256M (fail at 1G) | 256M (largest tried) | not run |
| `http-download` | 512M (fail at 1G) | 2G (fail at 4G) | 3.8G (largest tried) | 256M (crash at 512M) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 256M (largest tried) | not run |
| `http-range` | 256M (timeout at 512M) | 1G (largest tried) | none (timeout at 3G) | 256M (crash at 512M) | not run | not run | not run | not run | not run |
| `iris-fetch` | 512M (timeout at 1G) | 1G (crash at 2G) | none (crash at 3G) | 256M (crash at 512M) | 1G (crash at 2G) | 1G (crash at 2G) | 1G (crash at 2G) | 256M (largest tried) | none (crash at 2G) |
| `clay-commit` | 256M (timeout at 512M) | 1G (timeout at 2G) | none (timeout at 3G) | 256M (crash at 512M) | 1G (timeout at 2G) | 1G (timeout at 2G) | 1G (timeout at 2G) | 256M (largest tried) | not run |
| `clay-mount` | 256M (timeout at 512M) | 1G (timeout at 2G) | none (timeout at 3G) | 256M (crash at 512M) | 1G (timeout at 2G) | 1G (timeout at 2G) | 1G (timeout at 2G) | 256M (largest tried) | not run |
| `conn-result` | 64K (fail at 1M) | 64K (fail at 1M) | none (fail at 3G) | 64K (fail at 1M) | none (fail at 256M) | none (fail at 256M) | none (fail at 256M) | none (fail at 64M) | not run |
| `conn-arg` | 1G (largest tried) | 3G (fail at 4G) | 3.8G (largest tried) | 256M (crash at 512M) | 2G (largest tried) | 2G (largest tried) | 2G (largest tried) | 256M (largest tried) | not run |
| `ames-poke` | 256M (fail at 512M) | 1G (largest tried) | not run | 256M (fail at 512M) | not run | not run | not run | not run | not run |
| `mesa-poke` | 128M (timeout at 256M) | 128M (timeout at 256M) | not run | 128M (timeout at 256M) | not run | not run | not run | not run | not run |
| `clay-remote-ames` | 256M (timeout at 512M) | 1G (largest tried) | not run | 256M (crash at 512M) | not run | not run | not run | not run | not run |
| `clay-remote-mesa` | 128M (timeout at 256M) | 128M (timeout at 256M) | not run | 128M (timeout at 256M) | not run | not run | not run | not run | not run |

### develop-64-default

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 1M | ok | 0.06 s | 18.1 | 81 MB | 399 MB | 0.0× | 1 MB |  |
| `http-upload` | 16M | ok | 0.10 s | 158.1 | 97 MB | 415 MB | 2.0× | 16 MB |  |
| `http-upload` | 64M | ok | 0.32 s | 202.5 | 251 MB | 489 MB | 4.1× | 64 MB |  |
| `http-upload` | 128M | ok | 0.61 s | 208.4 | 443 MB | 744 MB | 5.5× | 128 MB |  |
| `http-upload` | 256M | ok | 1.17 s | 218.3 | 827 MB | 1097 MB | 5.6× | 256 MB |  |
| `http-upload` | 512M | ok | 2.31 s | 221.3 | 1596 MB | 2127 MB | 6.3× | 512 MB |  |
| `http-upload` | 1G | fail | 0.77 s |  | 572 MB | 1008 MB | 1.1× | 0 MB | got 'request entity is too large 413' / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `http-download` | 1M | ok | 0.05 s | 18.8 | 81 MB | 396 MB | 0.0× | 0 MB |  |
| `http-download` | 16M | ok | 0.04 s | 371.2 | 81 MB | 396 MB | 0.0× | 0 MB |  |
| `http-download` | 64M | ok | 0.20 s | 320.7 | 111 MB | 538 MB | 2.7× | 0 MB |  |
| `http-download` | 128M | ok | 0.36 s | 358.7 | 443 MB | 794 MB | 5.9× | 0 MB |  |
| `http-download` | 256M | ok | 0.69 s | 373.6 | 827 MB | 1307 MB | 6.5× | 0 MB |  |
| `http-download` | 512M | ok | 1.34 s | 381.5 | 1533 MB | 2332 MB | 6.6× | 0 MB |  |
| `http-download` | 1G | fail | 0.09 s |  | 1099 MB | 1820 MB | 2.4× | 0 MB | got '5 500' / zod log: bail: 3 |
| `http-range` | 16M | ok | 0.07 s | 238.2 | 91 MB | 431 MB | 2.7× | 16 MB | repeat 0.01s |
| `http-range` | 64M | ok | 0.02 s | 3835.3 | 331 MB | 681 MB | 8.3× | 64 MB | repeat 0.01s |
| `http-range` | 128M | ok | 0.02 s | 8283.9 | 559 MB | 1222 MB | 10.2× | 128 MB | repeat 0.01s |
| `http-range` | 256M | ok | 0.02 s | 14674.0 | 1292 MB | 2270 MB | 12.0× | 256 MB | repeat 0.01s |
| `http-range` | 512M | timeout | 889.25 s |  | 1549 MB | 3121 MB | 8.2× | 513 MB | timed out after 888s / zod log: bail: meme |
| `iris-fetch` | 1M | ok | 0.07 s | 15.2 | 81 MB | 398 MB | 0.0× | 1 MB |  |
| `iris-fetch` | 16M | ok | 0.10 s | 167.2 | 81 MB | 399 MB | 0.0× | 16 MB |  |
| `iris-fetch` | 64M | ok | 0.35 s | 182.8 | 139 MB | 533 MB | 3.0× | 64 MB |  |
| `iris-fetch` | 128M | ok | 0.65 s | 196.4 | 345 MB | 781 MB | 5.1× | 128 MB |  |
| `iris-fetch` | 256M | ok | 1.29 s | 199.0 | 684 MB | 1293 MB | 5.8× | 256 MB |  |
| `iris-fetch` | 512M | ok | 2.54 s | 201.3 | 1611 MB | 2755 MB | 7.6× | 512 MB |  |
| `iris-fetch` | 1G | timeout | 900.10 s |  | 3196 MB | 4791 MB | 7.3× | 1024 MB | timed out / zod log: bail: meme |
| `clay-commit` | 1M | ok | 2.75 s | 0.4 | 81 MB | 401 MB | 2.2× | 1 MB |  |
| `clay-commit` | 16M | ok | 2.86 s | 5.6 | 81 MB | 415 MB | 1.0× | 16 MB |  |
| `clay-commit` | 64M | ok | 3.34 s | 19.2 | 331 MB | 662 MB | 8.0× | 64 MB |  |
| `clay-commit` | 128M | ok | 3.93 s | 32.6 | 597 MB | 1251 MB | 10.7× | 128 MB |  |
| `clay-commit` | 256M | ok | 5.20 s | 49.2 | 1292 MB | 2175 MB | 11.7× | 256 MB |  |
| `clay-commit` | 512M | timeout | 889.28 s |  | 1549 MB | 3172 MB | 8.3× | 513 MB | timed out after 888s / zod log: bail: meme |
| `clay-mount` | 1M | ok | 0.05 s | 21.3 | 82 MB | 404 MB | 6.5× | 1 MB | whole desk remounted |
| `clay-mount` | 16M | ok | 0.08 s | 188.5 | 97 MB | 447 MB | 4.0× | 16 MB | whole desk remounted |
| `clay-mount` | 64M | ok | 0.24 s | 271.2 | 352 MB | 700 MB | 9.0× | 64 MB | whole desk remounted |
| `clay-mount` | 128M | ok | 0.54 s | 238.6 | 737 MB | 1184 MB | 11.3× | 128 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 1.13 s | 225.7 | 1505 MB | 2154 MB | 12.4× | 256 MB | whole desk remounted |
| `clay-mount` | 512M | timeout | 889.43 s |  | 1549 MB | 3115 MB | 8.2× | 513 MB | timed out after 888s / zod log: bail: meme |
| `conn-result` | 4K | ok | 0.04 s | 0.1 | 81 MB | 398 MB | 0.0× | 0 MB |  |
| `conn-result` | 64K | ok | 0.01 s | 7.8 | 81 MB | 398 MB | 0.9× | 0 MB |  |
| `conn-result` | 1M | fail | 0.02 s |  | 81 MB | 398 MB | 0.1× | 0 MB | conn closed / zod log: mdns: fake-zod registered on all interfaces / newt: write canceled |
| `conn-arg` | 4K | ok | 0.01 s | 0.4 | 93 MB | 268 MB | 0.0× | 0 MB |  |
| `conn-arg` | 64K | ok | 0.01 s | 8.1 | 93 MB | 268 MB | 3.5× | 0 MB |  |
| `conn-arg` | 1M | ok | 0.01 s | 76.7 | 94 MB | 268 MB | 0.3× | 1 MB |  |
| `conn-arg` | 16M | ok | 0.08 s | 194.0 | 94 MB | 269 MB | 0.1× | 16 MB |  |
| `conn-arg` | 64M | ok | 0.31 s | 204.5 | 202 MB | 464 MB | 4.8× | 64 MB |  |
| `conn-arg` | 128M | ok | 0.61 s | 209.8 | 333 MB | 733 MB | 5.5× | 128 MB |  |
| `conn-arg` | 256M | ok | 1.21 s | 211.6 | 615 MB | 1238 MB | 5.8× | 256 MB |  |
| `conn-arg` | 512M | ok | 2.34 s | 218.6 | 1084 MB | 2159 MB | 5.6× | 534 MB |  |
| `conn-arg` | 1G | ok | 4.58 s | 223.8 | 2108 MB | 4261 MB | 5.9× | 1024 MB |  |
| `ames-poke` | 64K | ok | 0.61 s | 0.1 | 81 MB | 397 MB | 5.5× | 0 MB |  |
| `ames-poke` | 1M | ok | 0.61 s | 1.6 | 81 MB | 400 MB | 2.7× | 2 MB |  |
| `ames-poke` | 16M | ok | 6.23 s | 2.6 | 81 MB | 435 MB | 2.4× | 35 MB |  |
| `ames-poke` | 64M | ok | 26.33 s | 2.4 | 81 MB | 700 MB | 4.7× | 130 MB |  |
| `ames-poke` | 128M | ok | 52.17 s | 2.5 | 81 MB | 1244 MB | 6.6× | 263 MB |  |
| `ames-poke` | 256M | ok | 103.35 s | 2.5 | 81 MB | 2175 MB | 6.9× | 526 MB |  |
| `ames-poke` | 512M | fail | 0.28 s |  | 81 MB | 2175 MB | 3.5× | 0 MB | conn: '(7, (1818845538, ((1701668205, ((1702063986, (((58, 0), (0, 0)), ((1702063986, (((47, 0), ((47, 0), 0)), ((1717658988, (116, (101, (100, 0)))), ((1717658988, (108, (97, (116, (111, (109, (45, ( / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `mesa-poke` | 64K | ok | 0.22 s | 0.3 | 81 MB | 399 MB | 4390.1× | 0 MB |  |
| `mesa-poke` | 1M | ok | 0.48 s | 2.1 | 82 MB | 399 MB | 275.6× | 1 MB |  |
| `mesa-poke` | 16M | ok | 0.99 s | 16.2 | 107 MB | 399 MB | 18.7× | 16 MB |  |
| `mesa-poke` | 64M | ok | 109.75 s | 0.6 | 222 MB | 628 MB | 10.1× | 64 MB |  |
| `mesa-poke` | 128M | ok | 120.81 s | 1.1 | 427 MB | 780 MB | 7.8× | 128 MB |  |
| `mesa-poke` | 256M | timeout | 504.11 s |  | 203 MB | 605 MB | 2.4× | 0 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `clay-remote-ames` | 64K | ok | 1.95 s | 0.0 | 81 MB | 398 MB | 9.0× | 0 MB |  |
| `clay-remote-ames` | 1M | ok | 0.38 s | 2.6 | 81 MB | 398 MB | 1.4× | 1 MB |  |
| `clay-remote-ames` | 16M | ok | 5.64 s | 2.8 | 97 MB | 414 MB | 2.0× | 18 MB |  |
| `clay-remote-ames` | 64M | ok | 26.16 s | 2.4 | 335 MB | 662 MB | 8.1× | 71 MB |  |
| `clay-remote-ames` | 128M | ok | 50.41 s | 2.5 | 527 MB | 1224 MB | 9.9× | 141 MB |  |
| `clay-remote-ames` | 256M | ok | 103.79 s | 2.5 | 1296 MB | 2402 MB | 12.6× | 282 MB |  |
| `clay-remote-ames` | 512M | timeout | 889.40 s |  | 1552 MB | 2950 MB | 7.9× | 513 MB | timed out after 888s / zod log: bail: meme |
| `clay-remote-mesa` | 64K | ok | 1.32 s | 0.0 | 81 MB | 397 MB | 6.6× | 0 MB |  |
| `clay-remote-mesa` | 1M | ok | 0.87 s | 1.1 | 82 MB | 398 MB | 2.6× | 1 MB |  |
| `clay-remote-mesa` | 16M | ok | 0.99 s | 16.2 | 112 MB | 414 MB | 3.0× | 16 MB |  |
| `clay-remote-mesa` | 64M | ok | 2.70 s | 23.7 | 406 MB | 667 MB | 9.3× | 64 MB |  |
| `clay-remote-mesa` | 128M | ok | 90.76 s | 1.4 | 835 MB | 1131 MB | 11.6× | 128 MB |  |
| `clay-remote-mesa` | 256M | timeout | 509.47 s |  | 1839 MB | 2211 MB | 14.0× | 256 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |

### develop-64-loom36

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 1M | ok | 0.06 s | 16.1 | 81 MB | 399 MB | 0.1× | 1 MB |  |
| `http-upload` | 16M | ok | 0.10 s | 166.6 | 97 MB | 415 MB | 2.0× | 16 MB |  |
| `http-upload` | 64M | ok | 0.33 s | 194.4 | 251 MB | 463 MB | 3.7× | 64 MB |  |
| `http-upload` | 128M | ok | 0.61 s | 209.9 | 443 MB | 759 MB | 5.6× | 128 MB |  |
| `http-upload` | 256M | ok | 1.17 s | 219.2 | 827 MB | 1098 MB | 5.6× | 256 MB |  |
| `http-upload` | 512M | ok | 2.29 s | 223.2 | 1596 MB | 2136 MB | 6.4× | 512 MB |  |
| `http-upload` | 1G | fail | 0.77 s |  | 572 MB | 988 MB | 1.1× | 0 MB | got 'request entity is too large 413' / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `http-download` | 1M | ok | 0.05 s | 19.4 | 81 MB | 399 MB | 0.0× | 0 MB |  |
| `http-download` | 16M | ok | 0.04 s | 371.4 | 81 MB | 399 MB | 0.0× | 0 MB |  |
| `http-download` | 64M | ok | 0.20 s | 314.3 | 111 MB | 540 MB | 2.7× | 0 MB |  |
| `http-download` | 128M | ok | 0.36 s | 353.3 | 438 MB | 797 MB | 5.9× | 0 MB |  |
| `http-download` | 256M | ok | 0.68 s | 374.2 | 827 MB | 1309 MB | 6.5× | 0 MB |  |
| `http-download` | 512M | ok | 1.35 s | 380.5 | 1558 MB | 2334 MB | 6.7× | 0 MB |  |
| `http-download` | 1G | ok | 2.66 s | 384.6 | 3132 MB | 4383 MB | 6.9× | 0 MB |  |
| `http-download` | 2G | ok | 5.44 s | 376.8 | 6205 MB | 8482 MB | 6.9× | 0 MB |  |
| `http-download` | 4G | fail | 600.09 s |  | 3781 MB | 16400 MB | 4.8× | 0 MB | got '15 504' / zod log: mdns: fake-zod registered on all interfaces / mars: event 110: effects too large to send (4294967520 bytes, past the cap of 4294967295): dropped |
| `http-range` | 16M | ok | 0.07 s | 234.4 | 91 MB | 430 MB | 2.7× | 16 MB | repeat 0.02s |
| `http-range` | 64M | ok | 0.02 s | 3970.8 | 331 MB | 699 MB | 8.6× | 64 MB | repeat 0.01s |
| `http-range` | 128M | ok | 0.02 s | 7408.5 | 652 MB | 1142 MB | 10.3× | 128 MB | repeat 0.01s |
| `http-range` | 256M | ok | 0.02 s | 14878.6 | 1292 MB | 2195 MB | 11.8× | 256 MB | repeat 0.01s |
| `http-range` | 512M | ok | 0.02 s | 33549.7 | 2574 MB | 4166 MB | 12.2× | 512 MB | repeat 0.01s |
| `http-range` | 1G | ok | 0.02 s | 66249.7 | 5136 MB | 8240 MB | 12.6× | 1024 MB | repeat 0.01s |
| `iris-fetch` | 1M | ok | 0.07 s | 14.9 | 81 MB | 399 MB | 0.0× | 1 MB |  |
| `iris-fetch` | 16M | ok | 0.09 s | 173.7 | 81 MB | 399 MB | 0.0× | 16 MB |  |
| `iris-fetch` | 64M | ok | 0.38 s | 170.3 | 244 MB | 537 MB | 4.7× | 64 MB |  |
| `iris-fetch` | 128M | ok | 0.67 s | 190.0 | 323 MB | 717 MB | 4.4× | 128 MB |  |
| `iris-fetch` | 256M | ok | 1.30 s | 197.5 | 658 MB | 1512 MB | 6.6× | 256 MB |  |
| `iris-fetch` | 512M | ok | 2.57 s | 199.3 | 1592 MB | 2674 MB | 7.4× | 512 MB |  |
| `iris-fetch` | 1G | ok | 5.06 s | 202.3 | 3169 MB | 5224 MB | 7.7× | 1024 MB |  |
| `iris-fetch` | 2G | crash | 1.42 s |  | 3476 MB | 2935 MB | 2.9× | 0 MB | zod died: 12  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 13  -                                   - |
| `clay-commit` | 1M | ok | 2.74 s | 0.4 | 81 MB | 402 MB | 2.4× | 1 MB |  |
| `clay-commit` | 16M | ok | 2.85 s | 5.6 | 81 MB | 435 MB | 2.2× | 16 MB |  |
| `clay-commit` | 64M | ok | 3.44 s | 18.6 | 294 MB | 732 MB | 8.5× | 64 MB |  |
| `clay-commit` | 128M | ok | 3.95 s | 32.4 | 548 MB | 1189 MB | 9.8× | 128 MB |  |
| `clay-commit` | 256M | ok | 5.17 s | 49.5 | 1292 MB | 2207 MB | 11.8× | 256 MB |  |
| `clay-commit` | 512M | ok | 7.65 s | 66.9 | 2574 MB | 4319 MB | 12.5× | 512 MB |  |
| `clay-commit` | 1G | ok | 12.57 s | 81.5 | 5136 MB | 8409 MB | 12.8× | 1024 MB |  |
| `clay-commit` | 2G | timeout | 903.07 s |  | 4883 MB | 4333 MB | 4.3× | 1 MB | timed out after 900s / zod log: mdns: fake-zod registered on all interfaces / wrong # of bytes read in file <work>/zod/base/latom/f2147483648.atom: 2147483648 2147479552 |
| `clay-mount` | 1M | ok | 0.05 s | 21.1 | 81 MB | 401 MB | 2.1× | 1 MB | whole desk remounted |
| `clay-mount` | 16M | ok | 0.09 s | 182.2 | 91 MB | 416 MB | 1.7× | 16 MB | whole desk remounted |
| `clay-mount` | 64M | ok | 0.25 s | 259.6 | 331 MB | 655 MB | 7.9× | 64 MB | whole desk remounted |
| `clay-mount` | 128M | ok | 0.55 s | 233.0 | 737 MB | 1127 MB | 10.8× | 128 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 1.14 s | 225.3 | 1505 MB | 2153 MB | 12.4× | 256 MB | whole desk remounted |
| `clay-mount` | 512M | ok | 2.34 s | 219.0 | 3043 MB | 4225 MB | 13.3× | 512 MB | whole desk remounted |
| `clay-mount` | 1G | ok | 4.78 s | 214.4 | 6117 MB | 8360 MB | 13.7× | 1024 MB | whole desk remounted |
| `clay-mount` | 2G | timeout | 903.10 s |  | 4891 MB | 4333 MB | 4.3× | 1 MB | timed out after 900s / zod log: mdns: fake-zod registered on all interfaces / wrong # of bytes read in file <work>/zod/base/latom/f2147483648.atom: 2147483648 2147479552 |
| `conn-result` | 4K | ok | 0.04 s | 0.1 | 81 MB | 399 MB | 0.0× | 0 MB |  |
| `conn-result` | 64K | ok | 0.01 s | 7.6 | 81 MB | 399 MB | 1.1× | 0 MB |  |
| `conn-result` | 1M | fail | 0.02 s |  | 81 MB | 399 MB | 0.1× | 0 MB | conn closed / zod log: mdns: fake-zod registered on all interfaces / newt: write canceled |
| `conn-arg` | 4K | ok | 0.01 s | 0.4 | 81 MB | 398 MB | 0.0× | 0 MB |  |
| `conn-arg` | 64K | ok | 0.01 s | 7.4 | 81 MB | 398 MB | 0.0× | 0 MB |  |
| `conn-arg` | 1M | ok | 0.01 s | 75.9 | 81 MB | 398 MB | 0.0× | 1 MB |  |
| `conn-arg` | 16M | ok | 0.09 s | 183.9 | 81 MB | 398 MB | 0.0× | 16 MB |  |
| `conn-arg` | 64M | ok | 0.32 s | 198.9 | 187 MB | 556 MB | 4.1× | 64 MB |  |
| `conn-arg` | 128M | ok | 0.60 s | 212.6 | 315 MB | 781 MB | 4.8× | 128 MB |  |
| `conn-arg` | 256M | ok | 1.17 s | 218.0 | 571 MB | 1146 MB | 4.8× | 256 MB |  |
| `conn-arg` | 512M | ok | 2.33 s | 219.9 | 1084 MB | 2252 MB | 5.6× | 512 MB |  |
| `conn-arg` | 1G | ok | 4.63 s | 221.3 | 2108 MB | 4233 MB | 5.7× | 1024 MB |  |
| `conn-arg` | 2G | ok | 8.79 s | 232.9 | 4157 MB | 8277 MB | 5.8× | 2048 MB |  |
| `conn-arg` | 3G | ok | 13.30 s | 230.9 | 6207 MB | 12390 MB | 5.9× | 3072 MB |  |
| `conn-arg` | 4G | fail | 0.01 s |  | 3135 MB | 6075 MB | 2.1× | 0 MB | a 4294967340-byte message does not fit the 32-bit frame length / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `ames-poke` | 64K | ok | 0.62 s | 0.1 | 81 MB | 399 MB | 5.5× | 0 MB |  |
| `ames-poke` | 1M | ok | 0.60 s | 1.7 | 81 MB | 402 MB | 2.7× | 2 MB |  |
| `ames-poke` | 16M | ok | 5.78 s | 2.8 | 81 MB | 440 MB | 2.6× | 38 MB |  |
| `ames-poke` | 64M | ok | 26.44 s | 2.4 | 81 MB | 703 MB | 4.7× | 129 MB |  |
| `ames-poke` | 128M | ok | 49.28 s | 2.6 | 81 MB | 1264 MB | 6.8× | 281 MB |  |
| `ames-poke` | 256M | ok | 103.84 s | 2.5 | 81 MB | 2206 MB | 7.1× | 536 MB |  |
| `ames-poke` | 512M | ok | 215.86 s | 2.4 | 81 MB | 4363 MB | 7.7× | 1030 MB |  |
| `ames-poke` | 1G | ok | 452.23 s | 2.3 | 81 MB | 8678 MB | 8.1× | 2060 MB |  |
| `mesa-poke` | 64K | ok | 0.24 s | 0.3 | 81 MB | 399 MB | 4393.7× | 0 MB |  |
| `mesa-poke` | 1M | ok | 0.48 s | 2.1 | 82 MB | 399 MB | 275.8× | 1 MB |  |
| `mesa-poke` | 16M | ok | 0.66 s | 24.3 | 114 MB | 409 MB | 19.8× | 16 MB |  |
| `mesa-poke` | 64M | ok | 110.04 s | 0.6 | 210 MB | 725 MB | 11.4× | 64 MB |  |
| `mesa-poke` | 128M | ok | 120.80 s | 1.1 | 415 MB | 939 MB | 9.0× | 128 MB |  |
| `mesa-poke` | 256M | timeout | 504.08 s |  | 203 MB | 605 MB | 2.4× | 0 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `clay-remote-ames` | 64K | ok | 1.93 s | 0.0 | 81 MB | 398 MB | 8.9× | 0 MB |  |
| `clay-remote-ames` | 1M | ok | 0.38 s | 2.6 | 81 MB | 399 MB | 1.4× | 1 MB |  |
| `clay-remote-ames` | 16M | ok | 6.50 s | 2.5 | 97 MB | 414 MB | 2.0× | 18 MB |  |
| `clay-remote-ames` | 64M | ok | 25.92 s | 2.5 | 314 MB | 698 MB | 8.3× | 71 MB |  |
| `clay-remote-ames` | 128M | ok | 54.53 s | 2.3 | 655 MB | 1211 MB | 10.8× | 141 MB |  |
| `clay-remote-ames` | 256M | ok | 106.80 s | 2.4 | 1296 MB | 1972 MB | 10.9× | 282 MB |  |
| `clay-remote-ames` | 512M | ok | 218.65 s | 2.3 | 2577 MB | 4180 MB | 12.3× | 565 MB |  |
| `clay-remote-ames` | 1G | ok | 449.40 s | 2.3 | 5140 MB | 7679 MB | 12.1× | 1130 MB |  |
| `clay-remote-mesa` | 64K | ok | 1.30 s | 0.0 | 81 MB | 399 MB | 2.6× | 0 MB |  |
| `clay-remote-mesa` | 1M | ok | 0.27 s | 3.7 | 82 MB | 400 MB | 2.3× | 1 MB |  |
| `clay-remote-mesa` | 16M | ok | 0.75 s | 21.4 | 111 MB | 421 MB | 3.3× | 16 MB |  |
| `clay-remote-mesa` | 64M | ok | 2.64 s | 24.3 | 352 MB | 710 MB | 9.1× | 64 MB |  |
| `clay-remote-mesa` | 128M | ok | 92.33 s | 1.4 | 776 MB | 1223 MB | 11.9× | 128 MB |  |
| `clay-remote-mesa` | 256M | timeout | 509.51 s |  | 1784 MB | 2208 MB | 13.7× | 256 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |

### develop-64-loom36-3g

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 3G | fail | 1.50 s |  | 81 MB | 398 MB | 0.0× | 0 MB | got 'request entity is too large 413' / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `http-download` | 3G | ok | 9.85 s | 312.0 | 9277 MB | 12581 MB | 7.0× | 0 MB |  |
| `http-download` | 3.8G | ok | 9.31 s | 418.8 | 11763 MB | 15893 MB | 7.0× | 0 MB |  |
| `http-range` | 3G | timeout | 903.40 s |  | 1978 MB | 399 MB | 0.6× | 1 MB | timed out after 900s / zod log: wrong # of bytes read in file <work>/zod/base/latom/f3221225472.atom: 3221225472 2147479552 / wrong # of bytes read in file <work>/zod/base/latom/f3221225472.atom: 3221225472 2147479552 |
| `iris-fetch` | 3G | crash | 2.05 s |  | 3622 MB | 399 MB | 1.2× | 0 MB | zod died: 12  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 13  -                                   - |
| `clay-commit` | 3G | timeout | 903.48 s |  | 2007 MB | 398 MB | 0.6× | 1 MB | timed out after 900s / zod log: wrong # of bytes read in file <work>/zod/base/latom/f3221225472.atom: 3221225472 2147479552 / wrong # of bytes read in file <work>/zod/base/latom/f3221225472.atom: 3221225472 2147479552 |
| `clay-mount` | 3G | timeout | 903.46 s |  | 2094 MB | 266 MB | 0.7× | 26 MB | timed out after 900s / zod log: wrong # of bytes read in file <work>/zod/base/latom/f3221225472.atom: 3221225472 2147479552 / wrong # of bytes read in file <work>/zod/base/latom/f3221225472.atom: 3221225472 2147479552 |
| `conn-result` | 3G | fail | 10.09 s |  | 9163 MB | 12590 MB | 6.9× | 0 MB | conn closed / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `conn-arg` | 3G | ok | 14.59 s | 210.6 | 6205 MB | 12424 MB | 5.9× | 3072 MB |  |
| `conn-arg` | 3.8G | ok | 16.59 s | 235.1 | 7863 MB | 15868 MB | 6.0× | 3900 MB |  |

### develop-32-default

Binary: `urbit 5.0-0000000 once (32-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 1M | ok | 0.05 s | 18.9 | 58 MB | 278 MB | 0.0× | 1 MB |  |
| `http-upload` | 16M | ok | 0.09 s | 173.1 | 74 MB | 299 MB | 2.4× | 16 MB |  |
| `http-upload` | 64M | ok | 0.31 s | 204.6 | 228 MB | 402 MB | 4.6× | 64 MB |  |
| `http-upload` | 128M | ok | 0.60 s | 212.7 | 420 MB | 676 MB | 5.9× | 128 MB |  |
| `http-upload` | 256M | ok | 1.17 s | 218.6 | 804 MB | 1000 MB | 5.7× | 256 MB |  |
| `http-upload` | 512M | crash | 1.19 s |  | 1101 MB | 488 MB | 2.4× | 0 MB | zod died: 14  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 15  -                                   - |
| `http-download` | 1M | ok | 0.05 s | 18.7 | 58 MB | 279 MB | 0.0× | 0 MB |  |
| `http-download` | 16M | ok | 0.04 s | 375.2 | 58 MB | 279 MB | 0.0× | 0 MB |  |
| `http-download` | 64M | ok | 0.21 s | 300.4 | 100 MB | 446 MB | 3.3× | 0 MB |  |
| `http-download` | 128M | ok | 0.35 s | 362.7 | 420 MB | 702 MB | 6.1× | 0 MB |  |
| `http-download` | 256M | ok | 0.70 s | 364.6 | 805 MB | 1214 MB | 6.6× | 0 MB |  |
| `http-download` | 512M | crash | 3.68 s |  | 435 MB | 1781 MB | 3.7× | 0 MB | zod died: pier: serf unexpectedly shut down |
| `http-range` | 16M | ok | 0.07 s | 226.7 | 84 MB | 328 MB | 4.7× | 16 MB | repeat 0.01s |
| `http-range` | 64M | ok | 0.02 s | 3809.6 | 197 MB | 571 MB | 6.7× | 64 MB | repeat 0.02s |
| `http-range` | 128M | ok | 0.02 s | 7965.0 | 517 MB | 1043 MB | 9.5× | 128 MB | repeat 0.01s |
| `http-range` | 256M | ok | 0.02 s | 16369.5 | 1285 MB | 2123 MB | 12.0× | 256 MB | repeat 0.01s |
| `http-range` | 512M | crash | 1.17 s |  | 1509 MB | 1172 MB | 4.6× | 0 MB | zod died: 20  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 21  -                                   - |
| `iris-fetch` | 1M | ok | 0.07 s | 14.5 | 58 MB | 280 MB | 0.0× | 1 MB |  |
| `iris-fetch` | 16M | ok | 0.10 s | 164.6 | 58 MB | 280 MB | 0.0× | 16 MB |  |
| `iris-fetch` | 64M | ok | 0.35 s | 181.0 | 116 MB | 438 MB | 3.4× | 64 MB |  |
| `iris-fetch` | 128M | ok | 0.67 s | 190.1 | 292 MB | 631 MB | 4.6× | 128 MB |  |
| `iris-fetch` | 256M | ok | 1.31 s | 195.7 | 641 MB | 1387 MB | 6.6× | 256 MB |  |
| `iris-fetch` | 512M | crash | 0.81 s |  | 1580 MB | 695 MB | 3.8× | 0 MB | zod died: 14  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 15  -                                   - |
| `clay-commit` | 1M | ok | 2.78 s | 0.4 | 58 MB | 279 MB | 2.1× | 1 MB |  |
| `clay-commit` | 16M | ok | 2.87 s | 5.6 | 58 MB | 293 MB | 1.1× | 16 MB |  |
| `clay-commit` | 64M | ok | 3.33 s | 19.2 | 293 MB | 582 MB | 8.4× | 64 MB |  |
| `clay-commit` | 128M | ok | 3.98 s | 32.2 | 613 MB | 1032 MB | 10.2× | 128 MB |  |
| `clay-commit` | 256M | ok | 5.26 s | 48.7 | 1253 MB | 1923 MB | 11.1× | 256 MB |  |
| `clay-commit` | 512M | crash | 1.18 s |  | 1482 MB | 1155 MB | 4.5× | 0 MB | zod died: 20  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 21  -                                   - |
| `clay-mount` | 1M | ok | 0.05 s | 21.1 | 58 MB | 282 MB | 2.2× | 1 MB | whole desk remounted |
| `clay-mount` | 16M | ok | 0.09 s | 187.2 | 68 MB | 296 MB | 1.7× | 16 MB | whole desk remounted |
| `clay-mount` | 64M | ok | 0.24 s | 264.3 | 264 MB | 579 MB | 7.9× | 64 MB | whole desk remounted |
| `clay-mount` | 128M | ok | 0.54 s | 236.7 | 698 MB | 1060 MB | 11.1× | 128 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 1.14 s | 225.0 | 1466 MB | 2116 MB | 12.7× | 256 MB | whole desk remounted |
| `clay-mount` | 512M | crash | 1.16 s |  | 1456 MB | 1156 MB | 4.4× | 0 MB | zod died: 20  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 21  -                                   - |
| `conn-result` | 4K | ok | 0.04 s | 0.1 | 58 MB | 278 MB | 0.0× | 0 MB |  |
| `conn-result` | 64K | ok | 0.01 s | 8.0 | 58 MB | 278 MB | 0.8× | 0 MB |  |
| `conn-result` | 1M | fail | 0.02 s |  | 58 MB | 278 MB | 0.1× | 0 MB | conn closed / zod log: mdns: fake-zod registered on all interfaces / newt: write canceled |
| `conn-arg` | 4K | ok | 0.01 s | 0.4 | 58 MB | 280 MB | 0.0× | 0 MB |  |
| `conn-arg` | 64K | ok | 0.01 s | 7.6 | 58 MB | 280 MB | 0.6× | 0 MB |  |
| `conn-arg` | 1M | ok | 0.01 s | 74.7 | 58 MB | 280 MB | 0.0× | 1 MB |  |
| `conn-arg` | 16M | ok | 0.08 s | 195.9 | 58 MB | 280 MB | 0.0× | 16 MB |  |
| `conn-arg` | 64M | ok | 0.32 s | 203.1 | 165 MB | 451 MB | 4.3× | 64 MB |  |
| `conn-arg` | 128M | ok | 0.60 s | 213.9 | 293 MB | 744 MB | 5.5× | 128 MB |  |
| `conn-arg` | 256M | ok | 1.18 s | 217.8 | 549 MB | 1001 MB | 4.7× | 256 MB |  |
| `conn-arg` | 512M | crash | 0.71 s |  | 957 MB | 489 MB | 2.2× | 0 MB | zod died: 14  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 15  -                                   - |
| `ames-poke` | 64K | ok | 0.61 s | 0.1 | 58 MB | 280 MB | 4.6× | 0 MB |  |
| `ames-poke` | 1M | ok | 0.36 s | 2.8 | 58 MB | 282 MB | 2.7× | 2 MB |  |
| `ames-poke` | 16M | ok | 6.02 s | 2.7 | 58 MB | 320 MB | 2.5× | 37 MB |  |
| `ames-poke` | 64M | ok | 24.81 s | 2.6 | 58 MB | 604 MB | 5.1× | 134 MB |  |
| `ames-poke` | 128M | ok | 49.65 s | 2.6 | 58 MB | 1143 MB | 6.7× | 271 MB |  |
| `ames-poke` | 256M | ok | 106.24 s | 2.4 | 58 MB | 2114 MB | 7.2× | 521 MB |  |
| `ames-poke` | 512M | fail | 0.26 s |  | 58 MB | 2114 MB | 3.6× | 0 MB | conn: '(7, (1818845538, ((1701668205, ((1702063986, (((58, 0), (0, 0)), ((1702063986, (((47, 0), ((47, 0), 0)), ((1717658988, (116, (101, (100, 0)))), ((1717658988, (108, (97, (116, (111, (109, (45, ( / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `mesa-poke` | 64K | ok | 0.24 s | 0.3 | 58 MB | 280 MB | 2716.9× | 0 MB |  |
| `mesa-poke` | 1M | ok | 0.48 s | 2.1 | 60 MB | 280 MB | 171.0× | 1 MB |  |
| `mesa-poke` | 16M | ok | 0.98 s | 16.3 | 78 MB | 283 MB | 12.0× | 16 MB |  |
| `mesa-poke` | 64M | ok | 109.42 s | 0.6 | 181 MB | 616 MB | 9.8× | 64 MB |  |
| `mesa-poke` | 128M | ok | 120.86 s | 1.1 | 443 MB | 807 MB | 8.5× | 128 MB |  |
| `mesa-poke` | 256M | timeout | 504.05 s |  | 181 MB | 587 MB | 2.3× | 0 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `clay-remote-ames` | 64K | ok | 1.92 s | 0.0 | 58 MB | 280 MB | 7.1× | 0 MB |  |
| `clay-remote-ames` | 1M | ok | 0.35 s | 2.8 | 58 MB | 281 MB | 1.4× | 1 MB |  |
| `clay-remote-ames` | 16M | ok | 6.28 s | 2.5 | 74 MB | 303 MB | 2.5× | 18 MB |  |
| `clay-remote-ames` | 64M | ok | 24.79 s | 2.6 | 268 MB | 597 MB | 8.2× | 71 MB |  |
| `clay-remote-ames` | 128M | ok | 50.93 s | 2.5 | 614 MB | 1098 MB | 10.7× | 141 MB |  |
| `clay-remote-ames` | 256M | ok | 104.41 s | 2.5 | 1255 MB | 2231 MB | 12.3× | 282 MB |  |
| `clay-remote-ames` | 512M | crash | 1.18 s |  | 1441 MB | 999 MB | 4.1× | 0 MB | zod died: 20  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 21  -                                   - |
| `clay-remote-mesa` | 64K | ok | 1.30 s | 0.0 | 58 MB | 280 MB | 2.4× | 0 MB |  |
| `clay-remote-mesa` | 1M | ok | 0.47 s | 2.1 | 60 MB | 281 MB | 2.3× | 1 MB |  |
| `clay-remote-mesa` | 16M | ok | 0.95 s | 16.9 | 88 MB | 296 MB | 2.9× | 16 MB |  |
| `clay-remote-mesa` | 64M | ok | 2.70 s | 23.7 | 362 MB | 577 MB | 9.4× | 64 MB |  |
| `clay-remote-mesa` | 128M | ok | 5.51 s | 23.2 | 707 MB | 1039 MB | 11.0× | 128 MB |  |
| `clay-remote-mesa` | 256M | timeout | 509.46 s |  | 1668 MB | 2220 MB | 13.9× | 256 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |

### develop-64-loom36-fresh-1

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 256M | ok | 1.28 s | 199.6 | 827 MB | 1273 MB | 6.3× | 256 MB |  |
| `http-upload` | 1G | fail | 0.77 s |  | 81 MB | 398 MB | 0.0× | 0 MB | got 'request entity is too large 413' / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `http-download` | 256M | ok | 0.87 s | 294.0 | 703 MB | 1312 MB | 6.0× | 0 MB |  |
| `http-download` | 1G | ok | 3.30 s | 310.4 | 3132 MB | 4386 MB | 6.9× | 0 MB |  |
| `http-download` | 2G | ok | 6.53 s | 313.9 | 6204 MB | 8483 MB | 6.9× | 0 MB |  |
| `iris-fetch` | 256M | ok | 1.47 s | 174.2 | 638 MB | 1476 MB | 6.4× | 256 MB |  |
| `iris-fetch` | 1G | ok | 5.70 s | 179.6 | 3199 MB | 5137 MB | 7.7× | 1024 MB |  |
| `iris-fetch` | 2G | crash | 1.66 s |  | 2436 MB | 399 MB | 1.2× | 0 MB | zod died: 12  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 13  -                                   - |
| `clay-commit` | 256M | ok | 5.89 s | 43.5 | 1340 MB | 2447 MB | 12.9× | 256 MB |  |
| `clay-commit` | 1G | ok | 15.36 s | 66.7 | 5182 MB | 9381 MB | 13.8× | 1024 MB |  |
| `clay-commit` | 2G | timeout | 902.92 s |  | 2055 MB | 399 MB | 1.0× | 1 MB | timed out after 900s / zod log: wrong # of bytes read in file <work>/zod/base/latom/f2147483648.atom: 2147483648 2147479552 / wrong # of bytes read in file <work>/zod/base/latom/f2147483648.atom: 2147483648 2147479552 |
| `clay-mount` | 256M | ok | 0.66 s | 387.3 | 1344 MB | 2342 MB | 12.5× | 256 MB | whole desk remounted |
| `clay-mount` | 1G | ok | 2.49 s | 411.1 | 5186 MB | 9373 MB | 13.8× | 1024 MB | whole desk remounted |
| `clay-mount` | 2G | timeout | 902.87 s |  | 2088 MB | 400 MB | 1.0× | 1 MB | timed out after 900s / zod log: wrong # of bytes read in file <work>/zod/base/latom/f2147483648.atom: 2147483648 2147479552 / wrong # of bytes read in file <work>/zod/base/latom/f2147483648.atom: 2147483648 2147479552 |
| `conn-result` | 256M | fail | 0.90 s |  | 717 MB | 1319 MB | 6.1× | 0 MB | conn closed / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `conn-arg` | 256M | ok | 1.26 s | 202.9 | 571 MB | 1213 MB | 5.1× | 256 MB |  |
| `conn-arg` | 1G | ok | 5.00 s | 204.9 | 2108 MB | 4193 MB | 5.7× | 1024 MB |  |
| `conn-arg` | 2G | ok | 9.76 s | 209.8 | 4156 MB | 8391 MB | 5.9× | 2048 MB |  |

### develop-64-loom36-fresh-2

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 256M | ok | 1.30 s | 196.2 | 855 MB | 1142 MB | 6.4× | 256 MB |  |
| `http-upload` | 1G | fail | 0.77 s |  | 81 MB | 399 MB | 0.1× | 0 MB | got 'request entity is too large 413' / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `http-download` | 256M | ok | 0.86 s | 299.3 | 749 MB | 1312 MB | 6.2× | 0 MB |  |
| `http-download` | 1G | ok | 3.29 s | 311.6 | 3131 MB | 4385 MB | 6.9× | 0 MB |  |
| `http-download` | 2G | ok | 6.60 s | 310.3 | 6204 MB | 8484 MB | 6.9× | 0 MB |  |
| `iris-fetch` | 256M | ok | 1.45 s | 177.0 | 647 MB | 1468 MB | 6.4× | 256 MB |  |
| `iris-fetch` | 1G | ok | 5.67 s | 180.5 | 3122 MB | 5224 MB | 7.7× | 1024 MB |  |
| `iris-fetch` | 2G | crash | 1.71 s |  | 2469 MB | 398 MB | 1.2× | 0 MB | zod died: 12  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 13  -                                   - |
| `clay-commit` | 256M | ok | 5.84 s | 43.8 | 1340 MB | 2451 MB | 12.9× | 256 MB |  |
| `clay-commit` | 1G | ok | 15.31 s | 66.9 | 5182 MB | 9366 MB | 13.7× | 1024 MB |  |
| `clay-commit` | 2G | timeout | 902.77 s |  | 2023 MB | 399 MB | 0.9× | 1 MB | timed out after 900s / zod log: wrong # of bytes read in file <work>/zod/base/latom/f2147483648.atom: 2147483648 2147479552 / wrong # of bytes read in file <work>/zod/base/latom/f2147483648.atom: 2147483648 2147479552 |
| `clay-mount` | 256M | ok | 0.65 s | 391.3 | 1344 MB | 2368 MB | 13.1× | 256 MB | whole desk remounted |
| `clay-mount` | 1G | ok | 2.52 s | 406.0 | 5208 MB | 9341 MB | 13.9× | 1046 MB | whole desk remounted |
| `clay-mount` | 2G | timeout | 902.95 s |  | 2031 MB | 398 MB | 1.0× | 1 MB | timed out after 900s / zod log: wrong # of bytes read in file <work>/zod/base/latom/f2147483648.atom: 2147483648 2147479552 / wrong # of bytes read in file <work>/zod/base/latom/f2147483648.atom: 2147483648 2147479552 |
| `conn-result` | 256M | fail | 0.90 s |  | 657 MB | 1319 MB | 5.8× | 0 MB | conn closed / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `conn-arg` | 256M | ok | 1.26 s | 202.9 | 571 MB | 1157 MB | 4.9× | 256 MB |  |
| `conn-arg` | 1G | ok | 4.93 s | 207.9 | 2108 MB | 4258 MB | 5.7× | 1024 MB |  |
| `conn-arg` | 2G | ok | 9.70 s | 211.0 | 4156 MB | 8346 MB | 5.9× | 2048 MB |  |

### develop-64-loom36-fresh-3

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 256M | ok | 1.28 s | 199.5 | 827 MB | 1234 MB | 6.2× | 256 MB |  |
| `http-upload` | 1G | fail | 0.76 s |  | 81 MB | 399 MB | 0.0× | 0 MB | got 'request entity is too large 413' / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `http-download` | 256M | ok | 0.89 s | 288.7 | 670 MB | 1270 MB | 6.2× | 0 MB |  |
| `http-download` | 1G | ok | 3.29 s | 311.2 | 3175 MB | 4347 MB | 7.0× | 0 MB |  |
| `http-download` | 2G | ok | 6.51 s | 314.7 | 6204 MB | 8484 MB | 7.0× | 0 MB |  |
| `iris-fetch` | 256M | ok | 1.45 s | 177.1 | 654 MB | 1457 MB | 6.4× | 256 MB |  |
| `iris-fetch` | 1G | ok | 5.62 s | 182.2 | 3177 MB | 5110 MB | 7.6× | 1024 MB |  |
| `iris-fetch` | 2G | crash | 1.68 s |  | 2429 MB | 399 MB | 1.1× | 0 MB | zod died: 12  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 13  -                                   - |
| `clay-commit` | 256M | ok | 5.88 s | 43.6 | 1340 MB | 2560 MB | 13.4× | 256 MB |  |
| `clay-commit` | 1G | ok | 15.24 s | 67.2 | 5182 MB | 9461 MB | 13.8× | 1024 MB |  |
| `clay-commit` | 2G | timeout | 902.93 s |  | 2118 MB | 399 MB | 1.0× | 1 MB | timed out after 900s / zod log: wrong # of bytes read in file <work>/zod/base/latom/f2147483648.atom: 2147483648 2147479552 / wrong # of bytes read in file <work>/zod/base/latom/f2147483648.atom: 2147483648 2147479552 |
| `clay-mount` | 256M | ok | 0.66 s | 386.1 | 1361 MB | 2468 MB | 13.6× | 256 MB | whole desk remounted |
| `clay-mount` | 1G | ok | 2.47 s | 415.1 | 5186 MB | 9477 MB | 14.0× | 1024 MB | whole desk remounted |
| `clay-mount` | 2G | timeout | 902.69 s |  | 2120 MB | 430 MB | 1.1× | 23 MB | timed out after 900s / zod log: wrong # of bytes read in file <work>/zod/base/latom/f2147483648.atom: 2147483648 2147479552 / wrong # of bytes read in file <work>/zod/base/latom/f2147483648.atom: 2147483648 2147479552 |
| `conn-result` | 256M | fail | 0.89 s |  | 626 MB | 1319 MB | 5.7× | 0 MB | conn closed / zod log: docket: fetching %http glob for %landscape desk / mdns: fake-zod registered on all interfaces |
| `conn-arg` | 256M | ok | 1.24 s | 206.3 | 571 MB | 1186 MB | 5.0× | 256 MB |  |
| `conn-arg` | 1G | ok | 4.94 s | 207.3 | 2107 MB | 4275 MB | 5.8× | 1024 MB |  |
| `conn-arg` | 2G | ok | 9.72 s | 210.7 | 4156 MB | 8380 MB | 5.9× | 2048 MB |  |

### develop-32-fresh

Binary: `urbit 5.0-0000000 once (32-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 64M | ok | 0.38 s | 169.3 | 228 MB | 393 MB | 4.4× | 64 MB |  |
| `http-upload` | 256M | ok | 1.28 s | 200.4 | 805 MB | 1109 MB | 6.2× | 256 MB |  |
| `http-download` | 64M | ok | 0.26 s | 246.7 | 177 MB | 383 MB | 3.5× | 0 MB |  |
| `http-download` | 256M | ok | 0.88 s | 291.7 | 658 MB | 1216 MB | 6.0× | 0 MB |  |
| `iris-fetch` | 64M | ok | 0.42 s | 154.0 | 164 MB | 476 MB | 4.8× | 64 MB |  |
| `iris-fetch` | 256M | ok | 1.49 s | 172.4 | 689 MB | 1236 MB | 6.2× | 256 MB |  |
| `clay-commit` | 64M | ok | 3.54 s | 18.1 | 292 MB | 643 MB | 9.3× | 64 MB |  |
| `clay-commit` | 256M | ok | 5.92 s | 43.2 | 1317 MB | 2342 MB | 13.0× | 256 MB |  |
| `clay-mount` | 64M | ok | 0.20 s | 315.4 | 297 MB | 738 MB | 10.9× | 64 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 0.65 s | 394.6 | 1321 MB | 2492 MB | 13.6× | 256 MB | whole desk remounted |
| `conn-result` | 64M | fail | 0.26 s |  | 164 MB | 387 MB | 3.3× | 0 MB | conn closed / zod log: mdns: fake-zod registered on all interfaces / newt: write canceled |
| `conn-arg` | 64M | ok | 0.34 s | 186.0 | 164 MB | 396 MB | 3.5× | 64 MB |  |
| `conn-arg` | 256M | ok | 1.28 s | 200.1 | 548 MB | 1015 MB | 4.8× | 256 MB |  |

### repro-develop-iris-2g

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `iris-fetch` | 2G | crash | 1.46 s |  | 2444 MB | 269 MB | 1.2× | 0 MB | zod died: 12  libc_start_main_stage2              <zig>/lib/libc/musl/src/env/__libc_start_main.c:95 / 13  -                                   - |
