# Large-atom benchmarks: `develop` at `71e9a2e`, Linux x86-64

Run 2026-12-10. Raw rows are in the `.jsonl` files beside this one; the tables at the end are `latom.py report` over them. The macOS run of the same source is in `../2026-12-09-develop-71e9a2e-macos-arm64/`.

| | |
|---|---|
| Source | `origin/develop` at `71e9a2eda8`, ReleaseFast, static `x86_64-linux-musl`, cross-compiled. The binary reports `5.0-38a4fd6`: it was built from `ml/latom`, which adds only `tests/` |
| Machine | 8 vCPUs of an i7-12700, 7.9 GB, no swap, Debian 13, Linux 6.12 |
| Pill | `urbit/urbit` `bin/brass.pill` at `88c6173048` |
| Memory guard | each run inside a 6.5 GB `systemd-run` scope, so a runaway test could not take the host down |

| File | Configuration | Sweep |
|---|---|---|
| `develop-32.jsonl` | default (32-bit) build | every scenario, to 512 MB |
| `develop-64-urth32.jsonl` | 64-bit, `--urth-loom 32` | every scenario, to 256 MB |
| `develop-64-urth32-loom32.jsonl` | 64-bit, `--urth-loom 32 --loom 32` | every scenario, to 256 MB; same outcomes as the row above |

**This machine cannot find limits above 256 MB on 64-bit.** A 512 MB payload needs more memory than it has. "Largest tried" in the 64-bit column means exactly that.

## 64-bit does not boot here by default

On 64-bit the king's own loom defaults to 16 GB and is mapped at start. On this host that fails and the ship exits:

```
boot: mapping 16384MB failed
see https://docs.urbit.org/user-manual/running/cloud-hosting for adding swap space
```

`--urth-loom 32` (4 GB) gets past it, and the 64-bit results here were taken with that flag. A 64-bit binary with default settings needs either 16 GB of mappable memory or this flag.

## Largest size that worked

| Scenario | 32-bit | 64-bit, `--urth-loom 32` |
|---|---|---|
| `http-upload` | 256M (crash at 512M) | 256M (largest tried) |
| `http-download` | 256M (crash at 512M) | 256M (largest tried) |
| `http-range` | 256M (crash at 512M) | 256M (largest tried) |
| `iris-fetch` | 256M (crash at 512M) | 256M (largest tried) |
| `clay-commit` | 256M (crash at 512M) | 256M (largest tried) |
| `clay-mount` | 256M (crash at 512M) | 256M (largest tried) |
| `conn-result` | 64K (truncated at 1M) | 64K (truncated at 1M) |
| `conn-arg` | 256M (crash at 512M) | 256M (largest tried) |
| `ames-poke` | 128M in 300 s (time limit at 256M) | 64M in 167 s (time limit at 128M) |
| `mesa-poke` | 128M (never at 256M) | 128M (never at 256M) |
| `clay-remote-ames` | 64M in 166 s (time limit at 128M) | 64M in 172 s (time limit at 128M) |
| `clay-remote-mesa` | 128M (never at 256M) | 128M (never at 256M) |

## Compared with the macOS run

- **Same limits where both could be tested.** 32-bit crashes the ship at 512 MB on every local path, and 256 MB never crosses Mesa.
- **Thread results over conn truncate at a larger size** (between 64 KB and 1 MB here, between 4 KB and 64 KB on macOS), because the socket buffer is larger. Same bug, fixed in #1248.
- **Ames is two to three times faster here:** 16 MB in 21 to 41 s against 57 to 72 s.
- **Local paths are somewhat slower here:** 256 MB by HTTP or Iris takes about 1.7 s against about 1 s, and a 256 MB commit 7.3 s against 4.8 s.
- **The fixed delay on large Mesa transfers appears here too,** and on more rows: `mesa-poke` took 107 s at 64 MB and 121 s at 128 MB in both configurations, and `clay-remote-mesa` took 83 s at 128 MB where the Mac took under 5 s. Still unexplained.

## Caveats

- One run per cell.
- Memory is sampled every 100 ms and can miss the peak of a sub-second test.
- The snapshot is not measured.
- Whether a 2 GB payload crosses the king/serf pipe on Linux, where macOS rejects it, could not be tested here.

## Charts

Drawn by `latom.py plot` from the files in this folder (and, for the candidates, the `develop` baseline folder). Each chart is also an `.svg` here; opened on its own, a marker shows its value on hover.

![Largest payload that worked](limits.svg)

![Wall time by payload size](time.svg)

![Peak memory by payload size](memory.svg)

Reading the memory chart: the multiplier is peak resident memory above freshly booted ships, per byte of payload. Sizes in a sweep run on the same ships, so for scenarios that keep what they are given (`clay-*`), a later size also carries the earlier ones. At 2 GB and up the machine was in swap and resident memory is capped by RAM, so those points read low.

> **Peak / size, corrected 2026-12-10.** This column is peak resident memory of king plus serf above freshly booted ships, per byte of payload. It was first computed from each test's own starting size, which within a sweep still holds what earlier sizes left behind, so later sizes read far too low (a 1 GB commit showed under 1×). The king and serf peak columns were always the raw measurements and have not changed. Sizes in a sweep share ships, so for `clay-*` scenarios a later size also carries the earlier files; `--fresh` avoids that in new runs.

## Full results: 32-bit

Binary: `urbit 5.0-38a4fd6 once (32-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 1M | ok | 0.08 s | 13.1 | 69 MB | 294 MB | 0.1× | 1 MB |  |
| `http-upload` | 16M | ok | 0.18 s | 87.3 | 101 MB | 302 MB | 2.5× | 16 MB |  |
| `http-upload` | 64M | ok | 0.48 s | 134.4 | 203 MB | 434 MB | 4.3× | 64 MB |  |
| `http-upload` | 128M | ok | 0.93 s | 137.9 | 431 MB | 614 MB | 5.3× | 128 MB |  |
| `http-upload` | 256M | ok | 1.79 s | 143.3 | 815 MB | 1182 MB | 6.4× | 256 MB |  |
| `http-upload` | 512M | crash | 1.69 s |  | 1079 MB | 508 MB | 2.4× | 0 MB | zod died: 14  libc_start_main_stage2              /Users/matt/.zvm/0.15.2/lib/libc/musl/src/env/__libc_start_main.c:95 / 15  -                                   - |
| `http-download` | 1M | ok | 0.09 s | 11.5 | 69 MB | 294 MB | 0.0× | 0 MB |  |
| `http-download` | 16M | ok | 0.08 s | 193.4 | 69 MB | 294 MB | 0.0× | 0 MB |  |
| `http-download` | 64M | ok | 0.25 s | 258.1 | 185 MB | 446 MB | 4.2× | 0 MB |  |
| `http-download` | 128M | ok | 0.40 s | 320.5 | 303 MB | 716 MB | 5.1× | 0 MB |  |
| `http-download` | 256M | ok | 0.91 s | 282.3 | 723 MB | 1228 MB | 6.2× | 0 MB |  |
| `http-download` | 512M | crash | 2.11 s |  | 301 MB | 1794 MB | 3.4× | 0 MB | zod died: pier: serf unexpectedly shut down |
| `http-range` | 16M | ok | 0.11 s | 141.8 | 111 MB | 327 MB | 4.6× | 16 MB | repeat 0.04s |
| `http-range` | 64M | ok | 0.05 s | 1274.4 | 271 MB | 577 MB | 7.6× | 64 MB | repeat 0.04s |
| `http-range` | 128M | ok | 0.03 s | 4240.8 | 617 MB | 1041 MB | 10.1× | 128 MB | repeat 0.05s |
| `http-range` | 256M | ok | 0.03 s | 8751.2 | 1294 MB | 2045 MB | 11.6× | 256 MB | repeat 0.03s |
| `http-range` | 512M | crash | 1.54 s |  | 1536 MB | 1191 MB | 4.6× | 0 MB | zod died: 20  libc_start_main_stage2              /Users/matt/.zvm/0.15.2/lib/libc/musl/src/env/__libc_start_main.c:95 / 21  -                                   - |
| `iris-fetch` | 1M | ok | 0.10 s | 9.6 | 69 MB | 294 MB | 0.0× | 1 MB |  |
| `iris-fetch` | 16M | ok | 0.17 s | 91.5 | 69 MB | 310 MB | 1.0× | 16 MB |  |
| `iris-fetch` | 64M | ok | 0.49 s | 130.1 | 208 MB | 510 MB | 5.6× | 64 MB |  |
| `iris-fetch` | 128M | ok | 0.90 s | 141.9 | 303 MB | 716 MB | 5.1× | 128 MB |  |
| `iris-fetch` | 256M | ok | 1.72 s | 148.5 | 725 MB | 1298 MB | 6.5× | 256 MB |  |
| `iris-fetch` | 512M | crash | 0.89 s |  | 1656 MB | 716 MB | 3.9× | 0 MB | zod died: 14  libc_start_main_stage2              /Users/matt/.zvm/0.15.2/lib/libc/musl/src/env/__libc_start_main.c:95 / 15  -                                   - |
| `clay-commit` | 1M | ok | 3.00 s | 0.3 | 69 MB | 296 MB | 2.1× | 1 MB |  |
| `clay-commit` | 16M | ok | 3.66 s | 4.4 | 75 MB | 326 MB | 2.4× | 16 MB |  |
| `clay-commit` | 64M | ok | 4.52 s | 14.2 | 303 MB | 599 MB | 8.4× | 64 MB |  |
| `clay-commit` | 128M | ok | 5.34 s | 24.0 | 623 MB | 1047 MB | 10.2× | 128 MB |  |
| `clay-commit` | 256M | ok | 7.31 s | 35.0 | 1263 MB | 2097 MB | 11.7× | 256 MB |  |
| `clay-commit` | 512M | crash | 1.60 s |  | 1372 MB | 1175 MB | 4.3× | 0 MB | zod died: 20  libc_start_main_stage2              /Users/matt/.zvm/0.15.2/lib/libc/musl/src/env/__libc_start_main.c:95 / 21  -                                   - |
| `clay-mount` | 1M | ok | 0.07 s | 14.8 | 69 MB | 296 MB | 2.1× | 1 MB | whole desk remounted |
| `clay-mount` | 16M | ok | 0.11 s | 148.1 | 100 MB | 337 MB | 4.6× | 16 MB | whole desk remounted |
| `clay-mount` | 64M | ok | 0.26 s | 242.9 | 324 MB | 599 MB | 8.7× | 64 MB | whole desk remounted |
| `clay-mount` | 128M | ok | 0.64 s | 200.5 | 708 MB | 945 MB | 10.1× | 128 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 1.36 s | 188.8 | 1476 MB | 2143 MB | 12.7× | 256 MB | whole desk remounted |
| `clay-mount` | 512M | crash | 1.82 s |  | 1283 MB | 1175 MB | 4.1× | 0 MB | zod died: 20  libc_start_main_stage2              /Users/matt/.zvm/0.15.2/lib/libc/musl/src/env/__libc_start_main.c:95 / 21  -                                   - |
| `conn-result` | 4K | ok | 0.06 s | 0.1 | 69 MB | 294 MB | 0.0× | 0 MB |  |
| `conn-result` | 64K | ok | 0.01 s | 5.3 | 69 MB | 294 MB | 0.7× | 0 MB |  |
| `conn-result` | 1M | fail | 0.03 s |  | 69 MB | 294 MB | 0.0× | 0 MB | conn closed / zod log: docket: fetching %http glob for %landscape desk / newt: write canceled |
| `conn-arg` | 4K | ok | 0.02 s | 0.2 | 69 MB | 294 MB | 0.0× | 0 MB |  |
| `conn-arg` | 64K | ok | 0.02 s | 2.7 | 69 MB | 294 MB | 0.9× | 0 MB |  |
| `conn-arg` | 1M | ok | 0.04 s | 25.2 | 69 MB | 294 MB | 0.1× | 1 MB |  |
| `conn-arg` | 16M | ok | 0.18 s | 89.6 | 69 MB | 310 MB | 1.0× | 16 MB |  |
| `conn-arg` | 64M | ok | 0.63 s | 101.2 | 113 MB | 426 MB | 2.8× | 64 MB |  |
| `conn-arg` | 128M | ok | 1.11 s | 115.1 | 303 MB | 764 MB | 5.5× | 128 MB |  |
| `conn-arg` | 256M | ok | 2.30 s | 111.1 | 559 MB | 1022 MB | 4.8× | 256 MB |  |
| `conn-arg` | 512M | crash | 2.95 s |  | 1069 MB | 510 MB | 2.4× | 0 MB | zod died: 14  libc_start_main_stage2              /Users/matt/.zvm/0.15.2/lib/libc/musl/src/env/__libc_start_main.c:95 / 15  -                                   - |
| `ames-poke` | 64K | ok | 0.89 s | 0.1 | 69 MB | 295 MB | 5.6× | 0 MB |  |
| `ames-poke` | 1M | ok | 2.16 s | 0.5 | 69 MB | 297 MB | 2.5× | 2 MB |  |
| `ames-poke` | 16M | ok | 20.54 s | 0.8 | 69 MB | 328 MB | 2.1× | 32 MB |  |
| `ames-poke` | 64M | ok | 112.46 s | 0.6 | 69 MB | 524 MB | 3.6× | 129 MB |  |
| `ames-poke` | 128M | ok | 300.12 s | 0.4 | 69 MB | 1049 MB | 5.9× | 257 MB |  |
| `ames-poke` | 256M | timeout | 504.12 s |  | 69 MB | 1081 MB | 3.1× | 419 MB | timed out / zod log: ames: packet dropped (1000 total) / ames: packet dropped (2000 total) |
| `mesa-poke` | 64K | ok | 0.38 s | 0.2 | 69 MB | 293 MB | 2618.8× | 0 MB |  |
| `mesa-poke` | 1M | ok | 0.44 s | 2.3 | 72 MB | 294 MB | 167.7× | 1 MB |  |
| `mesa-poke` | 16M | ok | 1.80 s | 8.9 | 89 MB | 323 MB | 13.4× | 16 MB |  |
| `mesa-poke` | 64M | ok | 107.33 s | 0.6 | 227 MB | 588 MB | 9.7× | 64 MB |  |
| `mesa-poke` | 128M | ok | 121.16 s | 1.1 | 365 MB | 733 MB | 7.0× | 128 MB |  |
| `mesa-poke` | 256M | timeout | 504.12 s |  | 195 MB | 609 MB | 2.4× | 0 MB | timed out / zod log: pier (33): live / docket: fetching %http glob for %landscape desk |
| `clay-remote-ames` | 64K | ok | 2.55 s | 0.0 | 69 MB | 295 MB | 1560.7× | 0 MB |  |
| `clay-remote-ames` | 1M | ok | 2.66 s | 0.4 | 69 MB | 296 MB | 98.5× | 1 MB |  |
| `clay-remote-ames` | 16M | ok | 41.53 s | 0.4 | 84 MB | 327 MB | 9.1× | 18 MB |  |
| `clay-remote-ames` | 64M | ok | 165.75 s | 0.4 | 305 MB | 616 MB | 10.2× | 71 MB |  |
| `clay-remote-ames` | 128M | timeout | 317.81 s |  | 625 MB | 865 MB | 9.6× | 141 MB | timed out / zod log: pier (33): live / docket: fetching %http glob for %landscape desk |
| `clay-remote-mesa` | 64K | ok | 1.41 s | 0.0 | 69 MB | 295 MB | 3.9× | 0 MB |  |
| `clay-remote-mesa` | 1M | ok | 0.60 s | 1.7 | 70 MB | 297 MB | 3.3× | 1 MB |  |
| `clay-remote-mesa` | 16M | ok | 1.20 s | 13.4 | 99 MB | 327 MB | 3.9× | 16 MB |  |
| `clay-remote-mesa` | 64M | ok | 3.98 s | 16.1 | 396 MB | 591 MB | 9.7× | 64 MB |  |
| `clay-remote-mesa` | 128M | ok | 83.33 s | 1.5 | 740 MB | 1053 MB | 11.2× | 128 MB |  |
| `clay-remote-mesa` | 256M | timeout | 512.07 s |  | 1754 MB | 2190 MB | 14.0× | 256 MB | timed out / zod log: pier (33): live / docket: fetching %http glob for %landscape desk |

## Full results: 64-bit, `--urth-loom 32`

Binary: `urbit 5.0-38a4fd6 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 1M | ok | 0.11 s | 9.0 | 90 MB | 414 MB | 2.0× | 1 MB |  |
| `http-upload` | 16M | ok | 0.17 s | 95.6 | 105 MB | 429 MB | 2.0× | 16 MB |  |
| `http-upload` | 64M | ok | 0.56 s | 113.9 | 197 MB | 545 MB | 3.8× | 64 MB |  |
| `http-upload` | 128M | ok | 1.13 s | 113.4 | 453 MB | 727 MB | 5.3× | 128 MB |  |
| `http-upload` | 256M | ok | 1.87 s | 137.1 | 837 MB | 1117 MB | 5.7× | 256 MB |  |
| `http-download` | 1M | ok | 0.08 s | 12.6 | 89 MB | 413 MB | 0.0× | 0 MB |  |
| `http-download` | 16M | ok | 0.08 s | 210.6 | 89 MB | 413 MB | 0.0× | 0 MB |  |
| `http-download` | 64M | ok | 0.21 s | 299.5 | 133 MB | 555 MB | 2.9× | 0 MB |  |
| `http-download` | 128M | ok | 0.46 s | 279.4 | 325 MB | 811 MB | 5.0× | 0 MB |  |
| `http-download` | 256M | ok | 0.90 s | 283.9 | 705 MB | 1323 MB | 6.0× | 0 MB |  |
| `http-range` | 16M | ok | 0.11 s | 146.4 | 105 MB | 445 MB | 3.0× | 16 MB | repeat 0.04s |
| `http-range` | 64M | ok | 0.04 s | 1814.1 | 329 MB | 713 MB | 8.4× | 64 MB | repeat 0.04s |
| `http-range` | 128M | ok | 0.02 s | 6851.5 | 573 MB | 1121 MB | 9.3× | 128 MB | repeat 0.03s |
| `http-range` | 256M | ok | 0.04 s | 5951.3 | 1301 MB | 2223 MB | 11.8× | 256 MB | repeat 0.03s |
| `iris-fetch` | 1M | ok | 0.09 s | 10.7 | 89 MB | 413 MB | 0.0× | 1 MB |  |
| `iris-fetch` | 16M | ok | 0.13 s | 121.6 | 89 MB | 429 MB | 1.0× | 16 MB |  |
| `iris-fetch` | 64M | ok | 0.52 s | 123.5 | 226 MB | 549 MB | 4.3× | 64 MB |  |
| `iris-fetch` | 128M | ok | 0.82 s | 156.1 | 343 MB | 809 MB | 5.1× | 128 MB |  |
| `iris-fetch` | 256M | ok | 1.68 s | 152.2 | 865 MB | 1533 MB | 7.4× | 256 MB |  |
| `clay-commit` | 1M | ok | 3.95 s | 0.3 | 89 MB | 415 MB | 2.1× | 1 MB |  |
| `clay-commit` | 16M | ok | 3.94 s | 4.1 | 101 MB | 461 MB | 3.8× | 16 MB |  |
| `clay-commit` | 64M | ok | 4.68 s | 13.7 | 341 MB | 667 MB | 7.9× | 64 MB |  |
| `clay-commit` | 128M | ok | 5.42 s | 23.6 | 661 MB | 1141 MB | 10.2× | 128 MB |  |
| `clay-commit` | 256M | ok | 7.51 s | 34.1 | 1301 MB | 2043 MB | 11.1× | 256 MB |  |
| `clay-mount` | 1M | ok | 0.08 s | 12.8 | 89 MB | 415 MB | 2.1× | 1 MB | whole desk remounted |
| `clay-mount` | 16M | ok | 0.16 s | 101.5 | 106 MB | 451 MB | 3.5× | 16 MB | whole desk remounted |
| `clay-mount` | 64M | ok | 0.32 s | 198.5 | 362 MB | 757 MB | 9.6× | 64 MB | whole desk remounted |
| `clay-mount` | 128M | ok | 0.64 s | 199.3 | 673 MB | 1147 MB | 10.3× | 128 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 1.44 s | 178.3 | 1514 MB | 2043 MB | 11.9× | 256 MB | whole desk remounted |
| `conn-result` | 4K | ok | 0.06 s | 0.1 | 89 MB | 413 MB | 0.0× | 0 MB |  |
| `conn-result` | 64K | ok | 0.03 s | 1.8 | 89 MB | 413 MB | 0.9× | 0 MB |  |
| `conn-result` | 1M | fail | 0.08 s |  | 89 MB | 413 MB | 0.1× | 0 MB | conn closed / zod log: docket: fetching %http glob for %landscape desk / newt: write canceled |
| `conn-arg` | 4K | ok | 0.02 s | 0.2 | 89 MB | 413 MB | 0.0× | 0 MB |  |
| `conn-arg` | 64K | ok | 0.02 s | 3.4 | 89 MB | 413 MB | 1.4× | 0 MB |  |
| `conn-arg` | 1M | ok | 0.04 s | 24.1 | 89 MB | 413 MB | 0.1× | 1 MB |  |
| `conn-arg` | 16M | ok | 0.15 s | 108.7 | 89 MB | 429 MB | 1.0× | 16 MB |  |
| `conn-arg` | 64M | ok | 0.59 s | 109.2 | 197 MB | 519 MB | 3.3× | 64 MB |  |
| `conn-arg` | 128M | ok | 1.18 s | 108.3 | 325 MB | 641 MB | 3.6× | 128 MB |  |
| `conn-arg` | 256M | ok | 2.10 s | 122.2 | 581 MB | 1225 MB | 5.1× | 256 MB |  |
| `ames-poke` | 64K | ok | 1.02 s | 0.1 | 87 MB | 413 MB | 6.4× | 0 MB |  |
| `ames-poke` | 1M | ok | 3.50 s | 0.3 | 87 MB | 415 MB | 2.5× | 2 MB |  |
| `ames-poke` | 16M | ok | 41.21 s | 0.4 | 87 MB | 447 MB | 2.1× | 32 MB |  |
| `ames-poke` | 64M | ok | 167.13 s | 0.4 | 87 MB | 564 MB | 2.4× | 129 MB |  |
| `ames-poke` | 128M | timeout | 312.14 s |  | 87 MB | 582 MB | 1.3× | 241 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / ames: packet dropped (1000 total) |
| `mesa-poke` | 64K | ok | 0.33 s | 0.2 | 87 MB | 413 MB | 4265.2× | 0 MB |  |
| `mesa-poke` | 1M | ok | 0.38 s | 2.6 | 90 MB | 414 MB | 270.3× | 1 MB |  |
| `mesa-poke` | 16M | ok | 1.42 s | 11.3 | 107 MB | 443 MB | 19.8× | 16 MB |  |
| `mesa-poke` | 64M | ok | 107.85 s | 0.6 | 229 MB | 619 MB | 9.6× | 64 MB |  |
| `mesa-poke` | 128M | ok | 120.88 s | 1.1 | 421 MB | 876 MB | 8.3× | 128 MB |  |
| `mesa-poke` | 256M | timeout | 504.12 s |  | 215 MB | 625 MB | 2.4× | 0 MB | timed out / zod log: pier (33): live / docket: fetching %http glob for %landscape desk |
| `clay-remote-ames` | 64K | ok | 2.56 s | 0.0 | 89 MB | 413 MB | 2889.4× | 0 MB |  |
| `clay-remote-ames` | 1M | ok | 3.09 s | 0.3 | 89 MB | 416 MB | 183.6× | 1 MB |  |
| `clay-remote-ames` | 16M | ok | 42.84 s | 0.4 | 135 MB | 460 MB | 17.1× | 18 MB |  |
| `clay-remote-ames` | 64M | ok | 171.96 s | 0.4 | 233 MB | 719 MB | 9.9× | 71 MB |  |
| `clay-remote-ames` | 128M | timeout | 318.12 s |  | 663 MB | 1055 MB | 10.9× | 140 MB | timed out / zod log: pier (33): live / docket: fetching %http glob for %landscape desk |
| `clay-remote-mesa` | 64K | ok | 1.46 s | 0.0 | 87 MB | 413 MB | 4.2× | 0 MB |  |
| `clay-remote-mesa` | 1M | ok | 0.58 s | 1.7 | 89 MB | 414 MB | 2.7× | 1 MB |  |
| `clay-remote-mesa` | 16M | ok | 1.30 s | 12.3 | 119 MB | 461 MB | 5.0× | 16 MB |  |
| `clay-remote-mesa` | 64M | ok | 3.96 s | 16.2 | 308 MB | 703 MB | 8.0× | 64 MB |  |
| `clay-remote-mesa` | 128M | ok | 82.84 s | 1.5 | 783 MB | 1157 MB | 11.3× | 128 MB |  |
| `clay-remote-mesa` | 256M | timeout | 511.94 s |  | 1802 MB | 2304 MB | 14.1× | 256 MB | timed out / zod log: pier (33): live / docket: fetching %http glob for %landscape desk |

## Full results: 64-bit, `--urth-loom 32 --loom 32`

Binary: `urbit 5.0-38a4fd6 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 1M | ok | 0.09 s | 10.8 | 88 MB | 412 MB | 2.5× | 1 MB |  |
| `http-upload` | 16M | ok | 0.16 s | 97.1 | 103 MB | 429 MB | 2.1× | 16 MB |  |
| `http-upload` | 64M | ok | 0.65 s | 98.3 | 195 MB | 555 MB | 3.9× | 64 MB |  |
| `http-upload` | 128M | ok | 1.19 s | 107.5 | 451 MB | 821 MB | 6.0× | 128 MB |  |
| `http-upload` | 256M | ok | 1.98 s | 129.6 | 835 MB | 1309 MB | 6.4× | 256 MB |  |
| `http-download` | 1M | ok | 0.14 s | 7.4 | 89 MB | 413 MB | 0.0× | 0 MB |  |
| `http-download` | 16M | ok | 0.08 s | 209.1 | 89 MB | 413 MB | 0.0× | 0 MB |  |
| `http-download` | 64M | ok | 0.30 s | 213.4 | 201 MB | 533 MB | 3.6× | 0 MB |  |
| `http-download` | 128M | ok | 0.49 s | 262.3 | 325 MB | 811 MB | 5.0× | 0 MB |  |
| `http-download` | 256M | ok | 0.87 s | 293.1 | 659 MB | 1323 MB | 5.8× | 0 MB |  |
| `http-range` | 16M | ok | 0.14 s | 117.1 | 119 MB | 445 MB | 3.9× | 16 MB | repeat 0.04s |
| `http-range` | 64M | ok | 0.03 s | 1963.1 | 295 MB | 721 MB | 8.0× | 64 MB | repeat 0.04s |
| `http-range` | 128M | ok | 0.04 s | 3276.0 | 659 MB | 1105 MB | 9.9× | 128 MB | repeat 0.05s |
| `http-range` | 256M | ok | 0.05 s | 5198.8 | 1301 MB | 2059 MB | 11.2× | 256 MB | repeat 0.05s |
| `iris-fetch` | 1M | ok | 0.11 s | 8.8 | 89 MB | 413 MB | 0.1× | 1 MB |  |
| `iris-fetch` | 16M | ok | 0.18 s | 87.5 | 89 MB | 429 MB | 1.0× | 16 MB |  |
| `iris-fetch` | 64M | ok | 0.60 s | 106.2 | 197 MB | 559 MB | 4.0× | 64 MB |  |
| `iris-fetch` | 128M | ok | 1.06 s | 120.5 | 325 MB | 797 MB | 4.8× | 128 MB |  |
| `iris-fetch` | 256M | ok | 1.94 s | 132.3 | 813 MB | 1451 MB | 6.9× | 256 MB |  |
| `clay-commit` | 1M | ok | 3.84 s | 0.3 | 89 MB | 415 MB | 2.1× | 1 MB |  |
| `clay-commit` | 16M | ok | 3.99 s | 4.0 | 101 MB | 445 MB | 2.8× | 16 MB |  |
| `clay-commit` | 64M | ok | 4.70 s | 13.6 | 259 MB | 703 MB | 7.2× | 64 MB |  |
| `clay-commit` | 128M | ok | 5.51 s | 23.2 | 661 MB | 1267 MB | 11.1× | 128 MB |  |
| `clay-commit` | 256M | ok | 7.61 s | 33.6 | 1301 MB | 2085 MB | 11.3× | 256 MB |  |
| `clay-mount` | 1M | ok | 0.10 s | 10.2 | 87 MB | 415 MB | 2.3× | 1 MB | whole desk remounted |
| `clay-mount` | 16M | ok | 0.13 s | 122.9 | 118 MB | 445 MB | 4.0× | 16 MB | whole desk remounted |
| `clay-mount` | 64M | ok | 0.30 s | 212.4 | 296 MB | 699 MB | 7.7× | 64 MB | whole desk remounted |
| `clay-mount` | 128M | ok | 0.65 s | 198.2 | 744 MB | 1215 MB | 11.4× | 128 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 1.46 s | 175.5 | 1512 MB | 2069 MB | 12.0× | 256 MB | whole desk remounted |
| `conn-result` | 4K | ok | 0.06 s | 0.1 | 87 MB | 411 MB | 0.0× | 0 MB |  |
| `conn-result` | 64K | ok | 0.03 s | 1.9 | 87 MB | 411 MB | 0.9× | 0 MB |  |
| `conn-result` | 1M | fail | 0.05 s |  | 87 MB | 411 MB | 0.1× | 0 MB | conn closed / zod log: docket: fetching %http glob for %landscape desk / newt: write canceled |
| `conn-arg` | 4K | ok | 0.03 s | 0.1 | 89 MB | 413 MB | 0.0× | 0 MB |  |
| `conn-arg` | 64K | ok | 0.02 s | 2.6 | 89 MB | 413 MB | 1.4× | 0 MB |  |
| `conn-arg` | 1M | ok | 0.05 s | 20.2 | 89 MB | 413 MB | 0.1× | 1 MB |  |
| `conn-arg` | 16M | ok | 0.17 s | 93.0 | 89 MB | 429 MB | 1.0× | 16 MB |  |
| `conn-arg` | 64M | ok | 0.65 s | 98.9 | 197 MB | 485 MB | 2.8× | 64 MB |  |
| `conn-arg` | 128M | ok | 1.18 s | 108.5 | 325 MB | 839 MB | 5.2× | 128 MB |  |
| `conn-arg` | 256M | ok | 2.47 s | 103.5 | 581 MB | 1219 MB | 5.1× | 256 MB |  |
| `ames-poke` | 64K | ok | 1.02 s | 0.1 | 89 MB | 413 MB | 4.1× | 0 MB |  |
| `ames-poke` | 1M | ok | 3.49 s | 0.3 | 89 MB | 415 MB | 2.2× | 2 MB |  |
| `ames-poke` | 16M | ok | 43.02 s | 0.4 | 89 MB | 447 MB | 2.1× | 32 MB |  |
| `ames-poke` | 64M | ok | 171.08 s | 0.4 | 89 MB | 559 MB | 2.3× | 129 MB |  |
| `ames-poke` | 128M | timeout | 312.12 s |  | 89 MB | 589 MB | 1.4× | 247 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / ames: packet dropped (1000 total) |
| `mesa-poke` | 64K | ok | 0.34 s | 0.2 | 89 MB | 413 MB | 4269.6× | 0 MB |  |
| `mesa-poke` | 1M | ok | 0.57 s | 1.7 | 92 MB | 413 MB | 269.9× | 1 MB |  |
| `mesa-poke` | 16M | ok | 1.32 s | 12.1 | 125 MB | 443 MB | 20.8× | 16 MB |  |
| `mesa-poke` | 64M | ok | 107.99 s | 0.6 | 197 MB | 619 MB | 9.1× | 64 MB |  |
| `mesa-poke` | 128M | ok | 121.07 s | 1.1 | 425 MB | 968 MB | 9.0× | 128 MB |  |
| `mesa-poke` | 256M | timeout | 504.12 s |  | 217 MB | 625 MB | 2.4× | 0 MB | timed out / zod log: pier (33): live / docket: fetching %http glob for %landscape desk |
| `clay-remote-ames` | 64K | ok | 2.53 s | 0.0 | 89 MB | 413 MB | 2908.1× | 0 MB |  |
| `clay-remote-ames` | 1M | ok | 2.79 s | 0.4 | 89 MB | 414 MB | 182.6× | 1 MB |  |
| `clay-remote-ames` | 16M | ok | 41.36 s | 0.4 | 135 MB | 429 MB | 15.2× | 18 MB |  |
| `clay-remote-ames` | 64M | ok | 170.45 s | 0.4 | 279 MB | 701 MB | 10.3× | 71 MB |  |
| `clay-remote-ames` | 128M | timeout | 317.97 s |  | 663 MB | 938 MB | 10.0× | 141 MB | timed out / zod log: pier (33): live / docket: fetching %http glob for %landscape desk |
| `clay-remote-mesa` | 64K | ok | 1.45 s | 0.0 | 87 MB | 413 MB | 4.2× | 0 MB |  |
| `clay-remote-mesa` | 1M | ok | 0.62 s | 1.6 | 88 MB | 415 MB | 3.3× | 1 MB |  |
| `clay-remote-mesa` | 16M | ok | 1.31 s | 12.2 | 119 MB | 445 MB | 4.0× | 16 MB |  |
| `clay-remote-mesa` | 64M | ok | 4.56 s | 14.0 | 372 MB | 713 MB | 9.2× | 64 MB |  |
| `clay-remote-mesa` | 128M | ok | 81.02 s | 1.6 | 737 MB | 1265 MB | 11.7× | 128 MB |  |
| `clay-remote-mesa` | 256M | timeout | 511.70 s |  | 1745 MB | 2286 MB | 13.8× | 256 MB | timed out / zod log: pier (33): live / docket: fetching %http glob for %landscape desk |
