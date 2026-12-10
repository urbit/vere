# Candidate fixes measured with latom: Linux x86-64, 2026-12-10

The Linux side of `../2026-12-10-candidates-macos-arm64/`, which describes the branches. Raw rows are in the `.jsonl` files beside this one. The baseline for this host is `../2026-12-10-develop-71e9a2e-linux-x86_64/`.

Machine: 8 vCPUs of an i7-12700, 7.9 GB, no swap, Debian 13, Linux 6.12. Static `x86_64-linux-musl` binaries, 64-bit, ReleaseFast, cross-compiled. Each run inside a 6.5 GB `systemd-run` scope and capped at 256 MB, which is as far as this host's memory goes on 64-bit. One run per cell.

| File | Branch | Flags |
|---|---|---|
| `loom-defaults-64.jsonl` | `ml/latom-loom-defaults` | none |
| `all-64-default.jsonl` | `ml/latom-all` (before `ml/latom-unix-echo`) | none |

## What it shows

- **64-bit now boots here with default flags.** On `develop` the king's 16 GB mapping fails and the ship exits unless `--urth-loom` is given. Both branches boot, run the whole suite, and survive the snapshot saves that fall inside the longer scenarios.
- **Nothing regressed at the sizes this host can run.** Every local path passes to 256 MB on both branches, as on `develop` with `--urth-loom 32`.
- **Thread results over conn work on `ml/latom-all`** (to 256 MB); on `develop` they are truncated between 64 KB and 1 MB.
- **The serf's peak is lower on `ml/latom-all`** where the event-log and hash copies went away: 256 MB commit 2,043 MB to 1,789 MB, fetch 1,533 MB to 1,317 MB. Times are within what one run can distinguish.
- **The network paths are unchanged,** including the delay of about 108 s on a 64 MB Mesa poke.
- **Not shown here:** any limit above 256 MB, and whether a 2 GB message crosses the king/serf pipe on Linux without the pieces fix. This host cannot hold either test.

## Charts

Drawn by `latom.py plot` from the files in this folder (and, for the candidates, the `develop` baseline folder). Each chart is also an `.svg` here; opened on its own, a marker shows its value on hover.

![Largest payload that worked](limits.svg)

![Wall time by payload size](time.svg)

![Peak memory by payload size](memory.svg)

Reading the memory chart: the multiplier is peak resident memory above freshly booted ships, per byte of payload. Sizes in a sweep run on the same ships, so for scenarios that keep what they are given (`clay-*`), a later size also carries the earlier ones. At 2 GB and up the machine was in swap and resident memory is capped by RAM, so those points read low.

> **Peak / size, corrected 2026-12-10.** This column is peak resident memory of king plus serf above freshly booted ships, per byte of payload. It was first computed from each test's own starting size, which within a sweep still holds what earlier sizes left behind, so later sizes read far too low (a 1 GB commit showed under 1×). The king and serf peak columns were always the raw measurements and have not changed. Sizes in a sweep share ships, so for `clay-*` scenarios a later size also carries the earlier files; `--fresh` avoids that in new runs.

## Full results: `ml/latom-loom-defaults`, default flags

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 1M | ok | 0.10 s | 10.2 | 88 MB | 414 MB | 2.2× | 1 MB |  |
| `http-upload` | 16M | ok | 0.20 s | 80.0 | 103 MB | 429 MB | 2.0× | 16 MB |  |
| `http-upload` | 64M | ok | 0.66 s | 97.2 | 209 MB | 545 MB | 4.0× | 64 MB |  |
| `http-upload` | 128M | ok | 1.22 s | 105.1 | 451 MB | 689 MB | 5.0× | 128 MB |  |
| `http-upload` | 256M | ok | 1.86 s | 137.7 | 835 MB | 1111 MB | 5.6× | 256 MB |  |
| `http-download` | 1M | ok | 0.09 s | 11.5 | 87 MB | 413 MB | 0.0× | 0 MB |  |
| `http-download` | 16M | ok | 0.08 s | 200.1 | 87 MB | 413 MB | 0.0× | 0 MB |  |
| `http-download` | 64M | ok | 0.25 s | 253.5 | 195 MB | 555 MB | 3.9× | 0 MB |  |
| `http-download` | 128M | ok | 0.49 s | 260.3 | 323 MB | 811 MB | 5.0× | 0 MB |  |
| `http-download` | 256M | ok | 0.81 s | 315.6 | 579 MB | 1323 MB | 5.5× | 0 MB |  |
| `http-range` | 16M | ok | 0.12 s | 131.3 | 133 MB | 453 MB | 5.3× | 16 MB | repeat 0.05s |
| `http-range` | 64M | ok | 0.03 s | 1858.9 | 217 MB | 707 MB | 6.6× | 64 MB | repeat 0.04s |
| `http-range` | 128M | ok | 0.05 s | 2460.6 | 661 MB | 1078 MB | 9.7× | 128 MB | repeat 0.03s |
| `http-range` | 256M | ok | 0.05 s | 5027.4 | 1301 MB | 2206 MB | 11.7× | 256 MB | repeat 0.05s |
| `iris-fetch` | 1M | ok | 0.12 s | 8.5 | 89 MB | 413 MB | 0.1× | 1 MB |  |
| `iris-fetch` | 16M | ok | 0.19 s | 84.6 | 89 MB | 435 MB | 1.4× | 16 MB |  |
| `iris-fetch` | 64M | ok | 0.56 s | 113.6 | 228 MB | 609 MB | 5.2× | 64 MB |  |
| `iris-fetch` | 128M | ok | 1.09 s | 117.5 | 455 MB | 769 MB | 5.6× | 128 MB |  |
| `iris-fetch` | 256M | ok | 2.00 s | 127.9 | 838 MB | 1317 MB | 6.5× | 256 MB |  |
| `clay-commit` | 1M | ok | 4.07 s | 0.2 | 87 MB | 415 MB | 2.1× | 1 MB |  |
| `clay-commit` | 16M | ok | 4.04 s | 4.0 | 87 MB | 445 MB | 2.0× | 16 MB |  |
| `clay-commit` | 64M | ok | 3.97 s | 16.1 | 339 MB | 703 MB | 8.5× | 64 MB |  |
| `clay-commit` | 128M | ok | 4.81 s | 26.6 | 659 MB | 1045 MB | 9.4× | 128 MB |  |
| `clay-commit` | 256M | ok | 8.14 s | 31.5 | 1299 MB | 2043 MB | 11.1× | 256 MB |  |
| `clay-mount` | 1M | ok | 0.07 s | 13.7 | 91 MB | 415 MB | 4.1× | 1 MB | whole desk remounted |
| `clay-mount` | 16M | ok | 0.11 s | 150.0 | 105 MB | 445 MB | 3.0× | 16 MB | whole desk remounted |
| `clay-mount` | 64M | ok | 0.30 s | 214.0 | 298 MB | 643 MB | 6.9× | 64 MB | whole desk remounted |
| `clay-mount` | 128M | ok | 0.62 s | 205.1 | 746 MB | 1140 MB | 10.8× | 128 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 1.36 s | 187.9 | 1514 MB | 2044 MB | 11.9× | 256 MB | whole desk remounted |
| `conn-result` | 4K | ok | 0.05 s | 0.1 | 89 MB | 413 MB | 0.0× | 0 MB |  |
| `conn-result` | 64K | ok | 0.02 s | 3.7 | 89 MB | 413 MB | 1.4× | 0 MB |  |
| `conn-result` | 1M | fail | 0.05 s |  | 89 MB | 413 MB | 0.1× | 0 MB | conn closed / zod log: docket: fetching %http glob for %landscape desk / newt: write canceled |
| `conn-arg` | 4K | ok | 0.04 s | 0.1 | 89 MB | 413 MB | 0.0× | 0 MB |  |
| `conn-arg` | 64K | ok | 0.02 s | 3.1 | 89 MB | 413 MB | 1.4× | 0 MB |  |
| `conn-arg` | 1M | ok | 0.04 s | 26.1 | 89 MB | 413 MB | 0.1× | 1 MB |  |
| `conn-arg` | 16M | ok | 0.14 s | 115.5 | 89 MB | 429 MB | 1.0× | 16 MB |  |
| `conn-arg` | 64M | ok | 0.55 s | 115.7 | 197 MB | 549 MB | 3.8× | 64 MB |  |
| `conn-arg` | 128M | ok | 1.01 s | 126.7 | 307 MB | 627 MB | 3.4× | 128 MB |  |
| `conn-arg` | 256M | ok | 1.94 s | 132.2 | 581 MB | 1181 MB | 4.9× | 256 MB |  |
| `ames-poke` | 64K | ok | 1.04 s | 0.1 | 89 MB | 413 MB | 4.3× | 0 MB |  |
| `ames-poke` | 1M | ok | 3.00 s | 0.3 | 89 MB | 415 MB | 2.2× | 2 MB |  |
| `ames-poke` | 16M | ok | 41.28 s | 0.4 | 89 MB | 447 MB | 2.1× | 32 MB |  |
| `ames-poke` | 64M | ok | 167.36 s | 0.4 | 89 MB | 559 MB | 2.3× | 129 MB |  |
| `ames-poke` | 128M | timeout | 312.12 s |  | 89 MB | 584 MB | 1.3× | 243 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / ames: packet dropped (1000 total) |
| `mesa-poke` | 64K | ok | 0.35 s | 0.2 | 89 MB | 413 MB | 4265.3× | 0 MB |  |
| `mesa-poke` | 1M | ok | 0.40 s | 2.5 | 92 MB | 413 MB | 269.6× | 1 MB |  |
| `mesa-poke` | 16M | ok | 1.38 s | 11.6 | 109 MB | 443 MB | 19.8× | 16 MB |  |
| `mesa-poke` | 64M | ok | 107.89 s | 0.6 | 197 MB | 683 MB | 10.1× | 64 MB |  |
| `mesa-poke` | 128M | ok | 121.07 s | 1.1 | 425 MB | 876 MB | 8.3× | 128 MB |  |
| `mesa-poke` | 256M | timeout | 504.09 s |  | 217 MB | 626 MB | 2.4× | 0 MB | timed out / zod log: pier (33): live / docket: fetching %http glob for %landscape desk |
| `clay-remote-ames` | 64K | ok | 2.42 s | 0.0 | 89 MB | 413 MB | 2924.4× | 0 MB |  |
| `clay-remote-ames` | 1M | ok | 2.78 s | 0.4 | 89 MB | 414 MB | 183.6× | 1 MB |  |
| `clay-remote-ames` | 16M | ok | 42.24 s | 0.4 | 135 MB | 452 MB | 16.7× | 18 MB |  |
| `clay-remote-ames` | 64M | ok | 170.28 s | 0.4 | 343 MB | 655 MB | 10.6× | 71 MB |  |
| `clay-remote-ames` | 128M | timeout | 317.94 s |  | 611 MB | 1055 MB | 10.5× | 140 MB | timed out / zod log: pier (33): live / docket: fetching %http glob for %landscape desk |
| `clay-remote-mesa` | 64K | ok | 1.55 s | 0.0 | 89 MB | 413 MB | 4.3× | 0 MB |  |
| `clay-remote-mesa` | 1M | ok | 0.62 s | 1.6 | 90 MB | 414 MB | 2.3× | 1 MB |  |
| `clay-remote-mesa` | 16M | ok | 1.24 s | 12.9 | 122 MB | 461 MB | 5.0× | 16 MB |  |
| `clay-remote-mesa` | 64M | ok | 4.29 s | 14.9 | 439 MB | 681 MB | 9.7× | 64 MB |  |
| `clay-remote-mesa` | 128M | ok | 81.90 s | 1.6 | 841 MB | 1202 MB | 12.0× | 128 MB |  |
| `clay-remote-mesa` | 256M | timeout | 511.74 s |  | 1803 MB | 2306 MB | 14.1× | 256 MB | timed out / zod log: pier (33): live / docket: fetching %http glob for %landscape desk |

## Full results: `ml/latom-all`, default flags

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 1M | ok | 0.10 s | 10.5 | 91 MB | 391 MB | 1.6× | 1 MB |  |
| `http-upload` | 16M | ok | 0.19 s | 83.1 | 105 MB | 407 MB | 2.0× | 16 MB |  |
| `http-upload` | 64M | ok | 0.65 s | 97.8 | 197 MB | 471 MB | 2.9× | 64 MB |  |
| `http-upload` | 128M | ok | 1.28 s | 99.7 | 453 MB | 615 MB | 4.6× | 128 MB |  |
| `http-upload` | 256M | ok | 2.09 s | 122.7 | 837 MB | 1111 MB | 5.7× | 256 MB |  |
| `http-download` | 1M | ok | 0.08 s | 13.1 | 87 MB | 277 MB | 0.0× | 0 MB |  |
| `http-download` | 16M | ok | 0.09 s | 182.5 | 87 MB | 278 MB | 0.1× | 0 MB |  |
| `http-download` | 64M | ok | 0.26 s | 246.3 | 195 MB | 507 MB | 5.3× | 0 MB |  |
| `http-download` | 128M | ok | 0.47 s | 271.3 | 323 MB | 763 MB | 5.6× | 0 MB |  |
| `http-download` | 256M | ok | 0.89 s | 289.0 | 829 MB | 1277 MB | 6.8× | 0 MB |  |
| `http-range` | 16M | ok | 0.12 s | 130.6 | 101 MB | 423 MB | 2.8× | 16 MB | repeat 0.05s |
| `http-range` | 64M | ok | 0.06 s | 988.6 | 215 MB | 571 MB | 4.8× | 64 MB | repeat 0.05s |
| `http-range` | 128M | ok | 0.06 s | 2279.8 | 661 MB | 1021 MB | 9.4× | 128 MB | repeat 0.05s |
| `http-range` | 256M | ok | 0.08 s | 3408.9 | 1301 MB | 1789 MB | 10.2× | 256 MB | repeat 0.06s |
| `iris-fetch` | 1M | ok | 0.12 s | 8.2 | 87 MB | 392 MB | 1.1× | 1 MB |  |
| `iris-fetch` | 16M | ok | 0.15 s | 108.5 | 87 MB | 407 MB | 1.0× | 16 MB |  |
| `iris-fetch` | 64M | ok | 0.46 s | 137.7 | 143 MB | 485 MB | 2.3× | 64 MB |  |
| `iris-fetch` | 128M | ok | 0.84 s | 151.9 | 323 MB | 805 MB | 5.1× | 128 MB |  |
| `iris-fetch` | 256M | ok | 2.03 s | 126.0 | 579 MB | 1317 MB | 5.5× | 256 MB |  |
| `clay-commit` | 1M | ok | 3.82 s | 0.3 | 89 MB | 393 MB | 2.3× | 1 MB |  |
| `clay-commit` | 16M | ok | 4.17 s | 3.8 | 129 MB | 407 MB | 3.5× | 16 MB |  |
| `clay-commit` | 64M | ok | 4.74 s | 13.5 | 341 MB | 571 MB | 6.8× | 64 MB |  |
| `clay-commit` | 128M | ok | 5.11 s | 25.1 | 661 MB | 967 MB | 9.0× | 128 MB |  |
| `clay-commit` | 256M | ok | 8.02 s | 31.9 | 1301 MB | 1789 MB | 10.2× | 256 MB |  |
| `clay-mount` | 1M | ok | 0.12 s | 8.5 | 89 MB | 392 MB | 1.5× | 1 MB | whole desk remounted |
| `clay-mount` | 16M | ok | 0.13 s | 124.4 | 104 MB | 423 MB | 3.0× | 16 MB | whole desk remounted |
| `clay-mount` | 64M | ok | 0.31 s | 208.1 | 362 MB | 589 MB | 7.4× | 64 MB | whole desk remounted |
| `clay-mount` | 128M | ok | 0.62 s | 206.2 | 746 MB | 993 MB | 9.8× | 128 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 1.33 s | 192.3 | 1514 MB | 1790 MB | 11.0× | 256 MB | whole desk remounted |
| `conn-result` | 4K | ok | 0.09 s | 0.0 | 89 MB | 391 MB | 0.0× | 0 MB |  |
| `conn-result` | 64K | ok | 0.02 s | 3.0 | 89 MB | 391 MB | 1.4× | 0 MB |  |
| `conn-result` | 1M | ok | 0.04 s | 26.2 | 89 MB | 391 MB | 0.1× | 0 MB |  |
| `conn-result` | 16M | ok | 0.09 s | 171.0 | 89 MB | 391 MB | 0.0× | 0 MB |  |
| `conn-result` | 64M | ok | 0.33 s | 194.1 | 133 MB | 567 MB | 3.4× | 0 MB |  |
| `conn-result` | 128M | ok | 0.53 s | 239.6 | 387 MB | 823 MB | 5.7× | 0 MB |  |
| `conn-result` | 256M | ok | 1.17 s | 218.5 | 641 MB | 1335 MB | 5.8× | 0 MB |  |
| `conn-arg` | 4K | ok | 0.04 s | 0.1 | 89 MB | 391 MB | 0.0× | 0 MB |  |
| `conn-arg` | 64K | ok | 0.03 s | 2.3 | 89 MB | 391 MB | 1.4× | 0 MB |  |
| `conn-arg` | 1M | ok | 0.04 s | 26.3 | 89 MB | 391 MB | 0.1× | 1 MB |  |
| `conn-arg` | 16M | ok | 0.15 s | 103.9 | 89 MB | 407 MB | 1.0× | 16 MB |  |
| `conn-arg` | 64M | ok | 0.50 s | 129.2 | 197 MB | 525 MB | 3.8× | 64 MB |  |
| `conn-arg` | 128M | ok | 1.02 s | 125.8 | 325 MB | 731 MB | 4.5× | 128 MB |  |
| `conn-arg` | 256M | ok | 2.00 s | 127.7 | 581 MB | 1115 MB | 4.8× | 256 MB |  |
| `ames-poke` | 64K | ok | 0.99 s | 0.1 | 89 MB | 391 MB | 4.1× | 0 MB |  |
| `ames-poke` | 1M | ok | 3.30 s | 0.3 | 89 MB | 393 MB | 2.2× | 2 MB |  |
| `ames-poke` | 16M | ok | 41.64 s | 0.4 | 89 MB | 425 MB | 2.1× | 32 MB |  |
| `ames-poke` | 64M | ok | 170.08 s | 0.4 | 89 MB | 564 MB | 2.7× | 129 MB |  |
| `ames-poke` | 128M | timeout | 312.13 s |  | 89 MB | 586 MB | 1.5× | 246 MB | timed out / zod log: docket: fetching %http glob for %landscape desk / ames: packet dropped (1000 total) |
| `mesa-poke` | 64K | ok | 0.34 s | 0.2 | 89 MB | 391 MB | 3915.1× | 0 MB |  |
| `mesa-poke` | 1M | ok | 0.40 s | 2.5 | 93 MB | 391 MB | 248.3× | 1 MB |  |
| `mesa-poke` | 16M | ok | 1.38 s | 11.6 | 109 MB | 407 MB | 17.5× | 16 MB |  |
| `mesa-poke` | 64M | ok | 108.14 s | 0.6 | 197 MB | 611 MB | 8.9× | 64 MB |  |
| `mesa-poke` | 128M | ok | 120.95 s | 1.1 | 423 MB | 820 MB | 7.9× | 128 MB |  |
| `mesa-poke` | 256M | timeout | 504.12 s |  | 197 MB | 626 MB | 2.3× | 0 MB | timed out / zod log: pier (33): live / docket: fetching %http glob for %landscape desk |
| `clay-remote-ames` | 64K | ok | 2.44 s | 0.0 | 89 MB | 391 MB | 2554.8× | 0 MB |  |
| `clay-remote-ames` | 1M | ok | 2.56 s | 0.4 | 89 MB | 394 MB | 162.0× | 1 MB |  |
| `clay-remote-ames` | 16M | ok | 42.54 s | 0.4 | 103 MB | 423 MB | 12.9× | 18 MB |  |
| `clay-remote-ames` | 64M | ok | 170.82 s | 0.4 | 215 MB | 657 MB | 8.6× | 71 MB |  |
| `clay-remote-ames` | 128M | timeout | 318.15 s |  | 663 MB | 880 MB | 9.6× | 140 MB | timed out / zod log: pier (33): live / docket: fetching %http glob for %landscape desk |
| `clay-remote-mesa` | 64K | ok | 1.46 s | 0.0 | 89 MB | 391 MB | 2.0× | 0 MB |  |
| `clay-remote-mesa` | 1M | ok | 0.38 s | 2.7 | 90 MB | 393 MB | 3.3× | 1 MB |  |
| `clay-remote-mesa` | 16M | ok | 1.23 s | 13.0 | 134 MB | 439 MB | 5.8× | 16 MB |  |
| `clay-remote-mesa` | 64M | ok | 3.82 s | 16.7 | 390 MB | 681 MB | 9.2× | 64 MB |  |
| `clay-remote-mesa` | 128M | ok | 82.95 s | 1.5 | 758 MB | 1146 MB | 11.1× | 128 MB |  |
| `clay-remote-mesa` | 256M | timeout | 511.93 s |  | 1686 MB | 2311 MB | 13.7× | 256 MB | timed out / zod log: pier (33): live / docket: fetching %http glob for %landscape desk |
