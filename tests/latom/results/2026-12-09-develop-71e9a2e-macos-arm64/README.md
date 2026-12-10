# Large-atom benchmarks: `develop` at `71e9a2e`, macOS arm64

Run 2026-12-09 and 2026-12-10. Raw rows are in the `.jsonl` files beside this one; the tables at the end are `latom.py report` over them.

| | |
|---|---|
| Source | `origin/develop` at `71e9a2eda8`, ReleaseFast |
| Machine | Apple M4 Pro, 24 GB, macOS 27.2.1 |
| Pill | `urbit/urbit` `bin/brass.pill` at `88c6173048` |

| File | Configuration | Sweep |
|---|---|---|
| `develop-32.jsonl` | default (32-bit) build | every scenario, to 1 GB |
| `develop-64.jsonl` | `-Dvere64=true` | every scenario, to 1 GB |
| `develop-64-loom34.jsonl` | 64-bit, `--loom 34` (16 GB) | every scenario, to 1 GB |
| `develop-64-loom36.jsonl` | 64-bit, `--loom 36` (64 GB) | the local paths that passed 1 GB, at 2 GB and up; `conn-arg` from 1 GB |
| `conn-fix-64-loom36.jsonl` | `ml/conn-reply-flush` (#1248), 64-bit, `--loom 36` | `conn-result` only, to 2 GB |

## Limits

Every path now has a size that works and a size that does not. "Works at" and "fails at" are adjacent sizes in the sweep; the boundary between them was not bisected.

| Scenario | 32-bit | 64-bit, default loom | 64-bit, large loom | What stops it at the large-loom limit |
|---|---|---|---|---|
| `http-upload` | 256M, crash at 512M | 512M, refused at 1G | 512M, refused at 1G | h2o's 512 MiB request cap: 413 or reset |
| `http-download` | 256M, crash at 512M | 512M, 500 at 1G | 1G, crash at 2G | `mars: ipc error: invalid argument`: the serf's write to the king is rejected |
| `http-range` | 256M, crash at 512M | 256M, hang at 512M | 1G, hang at 2G | the 2 GB file cannot be committed first |
| `iris-fetch` | 256M, crash at 512M | 512M, hang at 1G | 1G, crash at 2G | the king dies on receipt |
| `clay-commit` | 256M, crash at 512M | 256M, hang at 512M | 1G, hang at 2G | `error reading file …: Invalid argument`; nothing is committed and no error reaches the user |
| `clay-mount` | 256M, crash at 512M | 256M, hang at 512M | 1G, hang at 2G | the 2 GB file cannot be committed first |
| `conn-result` | 4K, truncated at 64K | 4K, truncated at 64K | 4K, truncated at 64K | the close-before-write bug; with #1248: 1G, crash at 2G (`mars: ipc error: invalid argument`) |
| `conn-arg` | 256M, crash at 512M | 512M (not run higher) | 1G, crash at 2G | `newt: write failed invalid argument`: the king's write to the serf is rejected |
| `ames-poke` | 16M in 57 to 72 s | same | same | not a size limit: about 0.25 MB/s, and the suite's time limit at 64M |
| `mesa-poke` | 128M, never at 256M | same | same | one jumbo frame is 2^31 bits |
| `clay-remote-ames` | 16M in 58 to 68 s | same | same | not a size limit: the suite's time limit at 64M |
| `clay-remote-mesa` | 128M, never at 256M | same | same | one jumbo frame is 2^31 bits |

**The 2 GB wall.** On macOS, nothing of 2 GB or more crosses the pipe between king and serf, in either direction: the write is rejected with `EINVAL` and the ship goes down. This is below the 4 GB frame cap, so the cap never gets to refuse the message cleanly. `http-download`, `conn-arg` and `conn-result` all end here, and `iris-fetch` ends at the same size with the king dying. macOS rejects a single write above `INT_MAX` bytes; Linux takes part of it and continues, so the same tests may pass there. That was not tested: the Linux host used for these benchmarks has 7 GB.

**The 2 GB file limit.** A file of 2 GB in the mount is skipped with a line on the terminal, and `|commit` reports nothing. The ship stays up. This is the single `read()` in `unix.c`; #1229 replaces it with a loop.

**Correction, 2026-12-10: the 1 GB commit figure is for a file added to an existing directory.** A first commit of a 1 GB file into a directory new to the mount crashes the ship on this source: files in a new directory are read twice, the event is 2 GB, and the pipe write is rejected. In these runs smaller files had always created the directory first. The first size of every `clay-commit`, `clay-mount`, `http-range` and `clay-remote-*` row here also carries double the king memory for the same reason. See `../2026-12-10-candidates-macos-arm64/`.

**Still not a limit:** Ames. At 0.25 MB/s, finding where it fails rather than where the test gives up would take hours per size.

## What the run shows

**Limits**

- **32-bit: the ship crashes at 512 MB on every local path.** The king or serf dies; the ship has to be restarted. 256 MB works everywhere.
- **64-bit with the default 2 GB loom: 512 MB hangs.** Commit, mount and range never complete; the ship stays up. A re-run with the ship log kept shows `bail: meme`: the loom is exhausted and the event is dropped, with nothing reported to the user. The serf's default loom is 2 GB on 64-bit as well as 32-bit.
- **64-bit with a 16 GB loom: every local path reaches 1 GB,** except HTTP upload. With a 64 GB loom, every one of them then fails at 2 GB; see the table above.
- **HTTP upload stops at 512 MB on every build.** That is h2o's `max_request_entity_size`. The client sees a 413 or a reset connection.
- **Thread results over the conn socket are truncated above the socket buffer** (8 KB here). This is a bug, fixed in #1248; with the fix, results of 64 KB to 256 MB arrive whole.
- **256 MB never crosses Mesa.** That is the size of one jumbo frame (2^31 bits).
- **Above 1 GB, two more limits appear at 2 GB:** the pipe write and the file read, described above.

**Memory.** Peak resident size grows by several times the payload in each process. At 1 GB on the 16 GB loom:

| Scenario | King peak | Serf peak |
|---|---|---|
| `http-download` | 4.0 GB | 5.2 GB |
| `http-range` (after committing the file) | 3.8 GB | 4.4 GB |
| `iris-fetch` | 4.0 GB | 7.9 GB |
| `clay-commit` | 4.0 GB | 6.1 GB |
| `clay-mount` | 5.4 GB | 6.4 GB |

**Disk.** Every inbound payload adds its own size to the event log (`Log growth`). Outbound paths (`http-download`, `conn-result`) add nothing.

**Time**

- **Local paths are fast once they fit.** 256 MB moves in about 1 s by HTTP or Iris. A commit costs about 2.3 s at any size plus roughly 10 s per GB.
- **The range fast path does what it should.** One 4 MiB range of a 1 GB Clay file returns in 0.03 s, 0.01 s on repeat. The file must already have been committed, which is where the cost is.
- **Ames moves about 0.25 MB/s:** 16 MB takes 57 to 72 s. The 64 MB rows are the suite's time limit, not a failure.
- **Mesa is about 60 times faster than Ames:** 16 MB in about 1 s, 64 MB in about 2.5 s, 128 MB of remote Clay read in 4.5 to 5 s.

**Open question: a fixed delay of about 110 s on large Mesa pokes.** In the main runs, `mesa-poke` took 2.2 to 2.6 s at 64 MB and 108 s at 128 MB, in all three configurations. In a re-run that started at 64 MB, 64 MB took 111 s and 128 MB took 121 s. So the delay is not tied to one size, and `clay-remote-mesa` moves 128 MB in under 5 s without it. It looks like a timer (a retry or a backoff) rather than transfer time. Not investigated further.

## Caveats

- One machine, one run per cell. Treat a figure as an order of magnitude until it has been repeated.
- Memory is sampled every 100 ms and can miss the peak of a sub-second test.
- The snapshot is not measured; it is written on a timer after the test.
- Payloads are synthetic: `0xff` bytes from the ship's side, a repeating pattern from the host's side.
- The 2 GB tests ran with the machine in swap; their times and memory peaks are not meaningful, only their outcomes.
- `http-range`, `clay-commit` and `clay-mount` at 2 GB each ran to a 30-minute time limit: the ship stays up and never commits.

## Charts

Drawn by `latom.py plot` from the files in this folder (and, for the candidates, the `develop` baseline folder). Each chart is also an `.svg` here; opened on its own, a marker shows its value on hover.

![Largest payload that worked](limits.svg)

![Wall time by payload size](time.svg)

![Peak memory by payload size](memory.svg)

Reading the memory chart: the multiplier is peak resident memory above freshly booted ships, per byte of payload. Sizes in a sweep run on the same ships, so for scenarios that keep what they are given (`clay-*`), a later size also carries the earlier ones. At 2 GB and up the machine was in swap and resident memory is capped by RAM, so those points read low.

> **Peak / size, corrected 2026-12-10.** This column is peak resident memory of king plus serf above freshly booted ships, per byte of payload. It was first computed from each test's own starting size, which within a sweep still holds what earlier sizes left behind, so later sizes read far too low (a 1 GB commit showed under 1×). The king and serf peak columns were always the raw measurements and have not changed. Sizes in a sweep share ships, so for `clay-*` scenarios a later size also carries the earlier files; `--fresh` avoids that in new runs.

## Full results: 32-bit

Binary: `urbit 5.0-71e9a2e once (32-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 1M | ok | 0.06 s | 17.1 | 191 MB | 362 MB | 0.0× | 1 MB |  |
| `http-upload` | 16M | ok | 0.07 s | 230.2 | 192 MB | 362 MB | 0.0× | 16 MB |  |
| `http-upload` | 64M | ok | 0.19 s | 331.5 | 369 MB | 566 MB | 5.9× | 64 MB |  |
| `http-upload` | 128M | ok | 0.40 s | 318.5 | 593 MB | 954 MB | 7.8× | 128 MB |  |
| `http-upload` | 256M | ok | 1.02 s | 252.1 | 1047 MB | 1652 MB | 8.4× | 256 MB |  |
| `http-upload` | 512M | crash | 1.14 s |  | 1000 MB | 1652 MB | 4.1× | 0 MB | zod died: 10  urbit-32                            0x0000000102c532c4 main + 3660 / 11  dyld                                0x0000000197fc4d7c start + 6652 |
| `http-download` | 1M | ok | 0.06 s | 15.7 | 131 MB | 359 MB | 0.0× | 0 MB |  |
| `http-download` | 16M | ok | 0.05 s | 304.9 | 132 MB | 359 MB | 0.1× | 0 MB |  |
| `http-download` | 64M | ok | 0.15 s | 415.9 | 202 MB | 522 MB | 3.7× | 0 MB |  |
| `http-download` | 128M | ok | 0.25 s | 509.0 | 637 MB | 839 MB | 7.7× | 0 MB |  |
| `http-download` | 256M | ok | 0.51 s | 500.4 | 1254 MB | 1408 MB | 8.5× | 0 MB |  |
| `http-download` | 512M | crash | 0.27 s |  | 1254 MB | 1916 MB | 5.2× | 0 MB | zod died: pier: serf unexpectedly shut down |
| `http-range` | 16M | ok | 0.07 s | 239.8 | 192 MB | 394 MB | 5.8× | 16 MB | repeat 0.02s |
| `http-range` | 64M | ok | 0.01 s | 4557.4 | 429 MB | 766 MB | 10.9× | 64 MB | repeat 0.02s |
| `http-range` | 128M | ok | 0.02 s | 6212.9 | 743 MB | 1219 MB | 11.5× | 128 MB | repeat 0.02s |
| `http-range` | 256M | ok | 0.02 s | 14302.4 | 1361 MB | 2312 MB | 12.4× | 272 MB | repeat 0.02s |
| `http-range` | 512M | crash | 1.02 s |  | 2040 MB | 2215 MB | 7.3× | 0 MB | zod died: 13  urbit-32                            0x000000010046b2c4 main + 3660 / 14  dyld                                0x0000000197fc4d7c start + 6652 |
| `iris-fetch` | 1M | ok | 0.08 s | 11.8 | 132 MB | 357 MB | 42.9× | 1 MB |  |
| `iris-fetch` | 16M | ok | 0.07 s | 242.7 | 111 MB | 335 MB | 0.0× | 16 MB |  |
| `iris-fetch` | 64M | ok | 0.20 s | 327.6 | 317 MB | 408 MB | 4.4× | 64 MB |  |
| `iris-fetch` | 128M | ok | 0.39 s | 329.7 | 510 MB | 1082 MB | 9.0× | 128 MB |  |
| `iris-fetch` | 256M | ok | 0.86 s | 296.3 | 953 MB | 1810 MB | 9.0× | 256 MB |  |
| `iris-fetch` | 512M | crash | 0.37 s |  | 1290 MB | 1649 MB | 4.9× | 0 MB | zod died: 10  urbit-32                            0x000000010287b2c4 main + 3660 / 11  dyld                                0x0000000197fc4d7c start + 6652 |
| `clay-commit` | 1M | ok | 2.56 s | 0.4 | 132 MB | 360 MB | 88.5× | 1 MB |  |
| `clay-commit` | 16M | ok | 2.64 s | 6.1 | 141 MB | 358 MB | 6.0× | 16 MB |  |
| `clay-commit` | 64M | ok | 2.96 s | 21.6 | 375 MB | 721 MB | 10.8× | 64 MB |  |
| `clay-commit` | 128M | ok | 3.44 s | 37.2 | 691 MB | 1111 MB | 10.9× | 128 MB |  |
| `clay-commit` | 256M | ok | 4.77 s | 53.7 | 1264 MB | 2115 MB | 11.6× | 256 MB |  |
| `clay-commit` | 512M | crash | 1.00 s |  | 1833 MB | 1742 MB | 6.2× | 0 MB | zod died: 13  urbit-32                            0x0000000100f9b2c4 main + 3660 / 14  dyld                                0x0000000197fc4d7c start + 6652 |
| `clay-mount` | 1M | ok | 0.14 s | 7.0 | 125 MB | 358 MB | 32.6× | 1 MB | whole desk remounted |
| `clay-mount` | 16M | ok | 0.13 s | 122.9 | 147 MB | 376 MB | 4.5× | 16 MB | whole desk remounted |
| `clay-mount` | 64M | ok | 0.24 s | 266.8 | 477 MB | 830 MB | 13.4× | 64 MB | whole desk remounted |
| `clay-mount` | 128M | ok | 0.42 s | 303.4 | 1139 MB | 1811 MB | 19.5× | 144 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 1.01 s | 254.0 | 1734 MB | 2409 MB | 14.4× | 240 MB | whole desk remounted |
| `clay-mount` | 512M | crash | 1.00 s |  | 2484 MB | 1666 MB | 7.2× | 0 MB | zod died: 13  urbit-32                            0x0000000102d6f2c4 main + 3660 / 14  dyld                                0x0000000197fc4d7c start + 6652 |
| `conn-result` | 4K | ok | 0.04 s | 0.1 | 132 MB | 359 MB | 1348.0× | 0 MB |  |
| `conn-result` | 64K | fail | 0.03 s |  | 127 MB | 359 MB | 0.0× | 0 MB | conn closed |
| `conn-arg` | 4K | ok | 0.02 s | 0.2 | 130 MB | 361 MB | 6628.0× | 0 MB |  |
| `conn-arg` | 64K | ok | 0.02 s | 3.8 | 104 MB | 361 MB | 0.0× | 1 MB |  |
| `conn-arg` | 1M | ok | 0.02 s | 51.2 | 104 MB | 361 MB | 0.1× | 1 MB |  |
| `conn-arg` | 16M | ok | 0.09 s | 187.9 | 104 MB | 362 MB | 0.0× | 15 MB |  |
| `conn-arg` | 64M | ok | 0.34 s | 189.5 | 227 MB | 566 MB | 5.1× | 64 MB |  |
| `conn-arg` | 128M | ok | 0.73 s | 175.9 | 414 MB | 890 MB | 6.5× | 128 MB |  |
| `conn-arg` | 256M | ok | 1.42 s | 179.7 | 739 MB | 1455 MB | 6.8× | 256 MB |  |
| `conn-arg` | 512M | crash | 2.36 s |  | 1212 MB | 1456 MB | 4.3× | 0 MB | zod died: 10  urbit-32                            0x0000000100d4b2c4 main + 3660 / 11  dyld                                0x0000000197fc4d7c start + 6652 |
| `ames-poke` | 64K | ok | 0.78 s | 0.1 | 108 MB | 338 MB | 3423.0× | 1 MB |  |
| `ames-poke` | 1M | ok | 4.38 s | 0.2 | 108 MB | 339 MB | 215.2× | 1 MB |  |
| `ames-poke` | 16M | ok | 71.11 s | 0.2 | 108 MB | 340 MB | 13.5× | 20 MB |  |
| `ames-poke` | 64M | timeout | 216.04 s |  | 23 MB | 209 MB | 0.0× | 82 MB | timed out |
| `mesa-poke` | 64K | ok | 0.21 s | 0.3 | 138 MB | 362 MB | 7409.2× | 1 MB |  |
| `mesa-poke` | 1M | ok | 0.09 s | 11.1 | 139 MB | 362 MB | 463.2× | 1 MB |  |
| `mesa-poke` | 16M | ok | 0.99 s | 16.1 | 144 MB | 362 MB | 29.3× | 15 MB |  |
| `mesa-poke` | 64M | ok | 2.59 s | 24.7 | 294 MB | 644 MB | 14.1× | 64 MB |  |
| `mesa-poke` | 128M | ok | 108.23 s | 1.2 | 547 MB | 1227 MB | 13.6× | 144 MB |  |
| `mesa-poke` | 256M | timeout | 504.03 s |  | 25 MB | 23 MB | 0.0× | 0 MB | timed out |
| `clay-remote-ames` | 64K | ok | 2.12 s | 0.0 | 107 MB | 293 MB | 60.2× | 1 MB |  |
| `clay-remote-ames` | 1M | ok | 3.50 s | 0.3 | 105 MB | 294 MB | 1.7× | 1 MB |  |
| `clay-remote-ames` | 16M | ok | 64.13 s | 0.2 | 148 MB | 358 MB | 6.9× | 17 MB |  |
| `clay-remote-ames` | 64M | timeout | 219.14 s |  | 357 MB | 725 MB | 10.7× | 80 MB | timed out |
| `clay-remote-mesa` | 64K | ok | 1.33 s | 0.0 | 191 MB | 361 MB | 1304.2× | 1 MB |  |
| `clay-remote-mesa` | 1M | ok | 0.12 s | 8.5 | 134 MB | 340 MB | 3.9× | 1 MB |  |
| `clay-remote-mesa` | 16M | ok | 1.52 s | 10.5 | 189 MB | 382 MB | 6.3× | 16 MB |  |
| `clay-remote-mesa` | 64M | ok | 2.32 s | 27.6 | 533 MB | 795 MB | 13.4× | 63 MB |  |
| `clay-remote-mesa` | 128M | ok | 4.43 s | 28.9 | 927 MB | 1544 MB | 15.6× | 128 MB |  |
| `clay-remote-mesa` | 256M | timeout | 508.98 s |  | 1346 MB | 2068 MB | 11.5× | 256 MB | timed out |

## Full results: 64-bit

Binary: `urbit 5.0-71e9a2e once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 1M | ok | 0.07 s | 14.6 | 233 MB | 477 MB | 1.3× | 1 MB |  |
| `http-upload` | 16M | ok | 0.06 s | 269.1 | 233 MB | 477 MB | 0.1× | 16 MB |  |
| `http-upload` | 64M | ok | 0.18 s | 356.9 | 410 MB | 664 MB | 5.7× | 64 MB |  |
| `http-upload` | 128M | ok | 0.31 s | 407.8 | 666 MB | 1101 MB | 8.3× | 128 MB |  |
| `http-upload` | 256M | ok | 0.74 s | 346.2 | 1178 MB | 1982 MB | 9.6× | 256 MB |  |
| `http-upload` | 512M | ok | 1.95 s | 262.8 | 1846 MB | 2518 MB | 7.1× | 512 MB |  |
| `http-upload` | 1G | fail | 1.10 s |  | 1746 MB | 2463 MB | 3.4× | 0 MB | curl exit 55 |
| `http-download` | 1M | ok | 0.06 s | 16.9 | 210 MB | 480 MB | 0.0× | 0 MB |  |
| `http-download` | 16M | ok | 0.04 s | 356.3 | 210 MB | 480 MB | 0.0× | 0 MB |  |
| `http-download` | 64M | ok | 0.11 s | 589.1 | 413 MB | 616 MB | 5.3× | 0 MB |  |
| `http-download` | 128M | ok | 0.22 s | 580.3 | 471 MB | 936 MB | 5.6× | 0 MB |  |
| `http-download` | 256M | ok | 0.39 s | 650.1 | 1228 MB | 1577 MB | 8.3× | 0 MB |  |
| `http-download` | 512M | ok | 0.83 s | 615.6 | 2582 MB | 2858 MB | 9.3× | 0 MB |  |
| `http-download` | 1G | fail | 0.09 s |  | 2582 MB | 2858 MB | 4.6× | 0 MB | got '5 500' |
| `http-range` | 16M | ok | 0.06 s | 264.4 | 269 MB | 510 MB | 4.3× | 16 MB | repeat 0.02s |
| `http-range` | 64M | ok | 0.02 s | 4140.3 | 517 MB | 863 MB | 10.5× | 64 MB | repeat 0.02s |
| `http-range` | 128M | ok | 0.03 s | 5049.5 | 965 MB | 1632 MB | 14.7× | 128 MB | repeat 0.02s |
| `http-range` | 256M | ok | 0.02 s | 13846.7 | 1606 MB | 2684 MB | 14.0× | 272 MB | repeat 0.02s |
| `http-range` | 512M | timeout | 889.05 s |  | 2261 MB | 2759 MB | 8.4× | 512 MB | timed out after 888s |
| `iris-fetch` | 1M | ok | 0.08 s | 12.5 | 234 MB | 480 MB | 0.0× | 1 MB |  |
| `iris-fetch` | 16M | ok | 0.07 s | 234.2 | 236 MB | 480 MB | 0.1× | 16 MB |  |
| `iris-fetch` | 64M | ok | 0.20 s | 321.9 | 420 MB | 547 MB | 4.0× | 64 MB |  |
| `iris-fetch` | 128M | ok | 0.41 s | 312.7 | 613 MB | 1167 MB | 8.3× | 128 MB |  |
| `iris-fetch` | 256M | ok | 0.80 s | 318.1 | 998 MB | 2024 MB | 9.0× | 256 MB |  |
| `iris-fetch` | 512M | ok | 1.64 s | 312.2 | 1931 MB | 3945 MB | 10.1× | 512 MB |  |
| `iris-fetch` | 1G | timeout | 900.03 s |  | 3385 MB | 3945 MB | 6.5× | 1040 MB | timed out |
| `clay-commit` | 1M | ok | 2.31 s | 0.4 | 233 MB | 476 MB | 0.7× | 1 MB |  |
| `clay-commit` | 16M | ok | 2.37 s | 6.8 | 234 MB | 479 MB | 0.3× | 16 MB |  |
| `clay-commit` | 64M | ok | 2.74 s | 23.4 | 481 MB | 820 MB | 9.3× | 64 MB |  |
| `clay-commit` | 128M | ok | 3.21 s | 39.9 | 804 MB | 1530 MB | 12.7× | 128 MB |  |
| `clay-commit` | 256M | ok | 4.18 s | 61.2 | 1700 MB | 3047 MB | 15.8× | 256 MB |  |
| `clay-commit` | 512M | timeout | 889.17 s |  | 2638 MB | 3333 MB | 10.3× | 528 MB | timed out after 888s |
| `clay-mount` | 1M | ok | 0.07 s | 14.4 | 234 MB | 483 MB | 5.4× | 1 MB | whole desk remounted |
| `clay-mount` | 16M | ok | 0.09 s | 183.0 | 259 MB | 488 MB | 2.2× | 16 MB | whole desk remounted |
| `clay-mount` | 64M | ok | 0.19 s | 330.9 | 603 MB | 946 MB | 13.1× | 64 MB | whole desk remounted |
| `clay-mount` | 128M | ok | 0.40 s | 322.9 | 1267 MB | 1920 MB | 19.3× | 144 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 0.93 s | 276.7 | 2071 MB | 2762 MB | 16.1× | 240 MB | whole desk remounted |
| `clay-mount` | 512M | timeout | 889.09 s |  | 2911 MB | 3067 MB | 10.3× | 528 MB | timed out after 888s |
| `conn-result` | 4K | ok | 0.05 s | 0.1 | 233 MB | 478 MB | 0.0× | 0 MB |  |
| `conn-result` | 64K | fail | 0.03 s |  | 233 MB | 478 MB | 1.5× | 0 MB | conn closed |
| `conn-arg` | 4K | ok | 0.02 s | 0.2 | 232 MB | 478 MB | 2780.0× | 0 MB |  |
| `conn-arg` | 64K | ok | 0.02 s | 3.8 | 232 MB | 478 MB | 174.5× | 1 MB |  |
| `conn-arg` | 1M | ok | 0.02 s | 48.2 | 232 MB | 478 MB | 10.9× | 1 MB |  |
| `conn-arg` | 16M | ok | 0.08 s | 205.8 | 232 MB | 479 MB | 0.7× | 15 MB |  |
| `conn-arg` | 64M | ok | 0.34 s | 189.6 | 333 MB | 665 MB | 4.7× | 64 MB |  |
| `conn-arg` | 128M | ok | 0.69 s | 186.0 | 404 MB | 823 MB | 4.1× | 128 MB |  |
| `conn-arg` | 256M | ok | 1.27 s | 201.9 | 761 MB | 1775 MB | 7.2× | 256 MB |  |
| `conn-arg` | 512M | ok | 2.86 s | 178.9 | 1296 MB | 2802 MB | 6.6× | 512 MB |  |
| `ames-poke` | 64K | ok | 0.72 s | 0.1 | 130 MB | 410 MB | 43.5× | 1 MB |  |
| `ames-poke` | 1M | ok | 4.00 s | 0.3 | 130 MB | 411 MB | 4.0× | 1 MB |  |
| `ames-poke` | 16M | ok | 57.22 s | 0.3 | 126 MB | 431 MB | 1.2× | 20 MB |  |
| `ames-poke` | 64M | timeout | 216.03 s |  | 126 MB | 443 MB | 0.5× | 82 MB | timed out |
| `mesa-poke` | 64K | ok | 0.20 s | 0.3 | 233 MB | 480 MB | 10663.8× | 1 MB |  |
| `mesa-poke` | 1M | ok | 0.09 s | 11.6 | 233 MB | 480 MB | 666.6× | 1 MB |  |
| `mesa-poke` | 16M | ok | 1.43 s | 11.2 | 255 MB | 480 MB | 43.1× | 15 MB |  |
| `mesa-poke` | 64M | ok | 2.24 s | 28.6 | 388 MB | 619 MB | 15.0× | 64 MB |  |
| `mesa-poke` | 128M | ok | 108.13 s | 1.2 | 710 MB | 1365 MB | 15.9× | 144 MB |  |
| `mesa-poke` | 256M | timeout | 504.04 s |  | 25 MB | 31 MB | 0.0× | 0 MB | timed out |
| `clay-remote-ames` | 64K | ok | 2.23 s | 0.0 | 233 MB | 478 MB | 318.2× | 1 MB |  |
| `clay-remote-ames` | 1M | ok | 3.58 s | 0.3 | 234 MB | 479 MB | 21.2× | 1 MB |  |
| `clay-remote-ames` | 16M | ok | 57.60 s | 0.3 | 258 MB | 485 MB | 3.2× | 17 MB |  |
| `clay-remote-ames` | 64M | timeout | 219.03 s |  | 473 MB | 854 MB | 9.9× | 80 MB | timed out |
| `clay-remote-mesa` | 64K | ok | 1.30 s | 0.0 | 221 MB | 479 MB | 5.2× | 1 MB |  |
| `clay-remote-mesa` | 1M | ok | 0.11 s | 8.8 | 223 MB | 481 MB | 3.9× | 1 MB |  |
| `clay-remote-mesa` | 16M | ok | 1.01 s | 15.9 | 279 MB | 495 MB | 4.7× | 16 MB |  |
| `clay-remote-mesa` | 64M | ok | 2.62 s | 24.4 | 605 MB | 906 MB | 12.7× | 63 MB |  |
| `clay-remote-mesa` | 128M | ok | 5.08 s | 25.2 | 823 MB | 1333 MB | 11.4× | 128 MB |  |
| `clay-remote-mesa` | 256M | timeout | 508.83 s |  | 1356 MB | 2108 MB | 10.8× | 256 MB | timed out |

## Full results: 64-bit, 16 GB loom

Binary: `urbit 5.0-71e9a2e once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-upload` | 1M | ok | 0.06 s | 16.4 | 233 MB | 478 MB | 0.0× | 1 MB |  |
| `http-upload` | 16M | ok | 0.05 s | 305.1 | 234 MB | 479 MB | 0.1× | 16 MB |  |
| `http-upload` | 64M | ok | 0.17 s | 377.5 | 411 MB | 507 MB | 3.2× | 64 MB |  |
| `http-upload` | 128M | ok | 0.33 s | 389.2 | 667 MB | 1104 MB | 8.3× | 128 MB |  |
| `http-upload` | 256M | ok | 0.63 s | 408.9 | 1179 MB | 2000 MB | 9.6× | 256 MB |  |
| `http-upload` | 512M | ok | 1.86 s | 274.7 | 2092 MB | 2000 MB | 6.6× | 512 MB |  |
| `http-upload` | 1G | fail | 0.38 s |  | 1555 MB | 1763 MB | 2.5× | 0 MB | got 'request entity is too large 413' |
| `http-download` | 1M | ok | 0.05 s | 18.2 | 211 MB | 478 MB | 0.0× | 0 MB |  |
| `http-download` | 16M | ok | 0.04 s | 443.3 | 212 MB | 478 MB | 0.0× | 0 MB |  |
| `http-download` | 64M | ok | 0.11 s | 573.3 | 414 MB | 614 MB | 5.3× | 0 MB |  |
| `http-download` | 128M | ok | 0.21 s | 610.6 | 487 MB | 935 MB | 5.7× | 0 MB |  |
| `http-download` | 256M | ok | 0.39 s | 656.7 | 1374 MB | 1575 MB | 8.8× | 0 MB |  |
| `http-download` | 512M | ok | 0.75 s | 684.1 | 2655 MB | 2856 MB | 9.4× | 0 MB |  |
| `http-download` | 1G | ok | 1.87 s | 547.5 | 4009 MB | 5214 MB | 8.3× | 0 MB |  |
| `http-range` | 16M | ok | 0.06 s | 279.5 | 279 MB | 510 MB | 4.8× | 16 MB | repeat 0.02s |
| `http-range` | 64M | ok | 0.01 s | 4996.1 | 519 MB | 865 MB | 10.5× | 64 MB | repeat 0.01s |
| `http-range` | 128M | ok | 0.02 s | 5169.4 | 967 MB | 1634 MB | 14.8× | 128 MB | repeat 0.01s |
| `http-range` | 256M | ok | 0.01 s | 19427.6 | 1864 MB | 3171 MB | 16.9× | 272 MB | repeat 0.01s |
| `http-range` | 512M | ok | 0.02 s | 31164.5 | 3142 MB | 3519 MB | 11.6× | 496 MB | repeat 0.02s |
| `http-range` | 1G | ok | 0.03 s | 37054.6 | 3839 MB | 4404 MB | 7.4× | 1040 MB | repeat 0.01s |
| `iris-fetch` | 1M | ok | 0.08 s | 12.1 | 234 MB | 479 MB | 0.0× | 1 MB |  |
| `iris-fetch` | 16M | ok | 0.07 s | 233.4 | 234 MB | 480 MB | 0.1× | 16 MB |  |
| `iris-fetch` | 64M | ok | 0.18 s | 364.9 | 419 MB | 548 MB | 4.0× | 64 MB |  |
| `iris-fetch` | 128M | ok | 0.32 s | 402.8 | 611 MB | 921 MB | 6.4× | 128 MB |  |
| `iris-fetch` | 256M | ok | 0.61 s | 419.3 | 1117 MB | 2202 MB | 10.2× | 256 MB |  |
| `iris-fetch` | 512M | ok | 1.17 s | 438.8 | 1894 MB | 4250 MB | 10.6× | 512 MB |  |
| `iris-fetch` | 1G | ok | 2.65 s | 386.9 | 4034 MB | 7898 MB | 11.0× | 1040 MB |  |
| `clay-commit` | 1M | ok | 2.38 s | 0.4 | 210 MB | 479 MB | 0.9× | 1 MB |  |
| `clay-commit` | 16M | ok | 2.47 s | 6.5 | 241 MB | 483 MB | 2.3× | 16 MB |  |
| `clay-commit` | 64M | ok | 2.78 s | 23.0 | 492 MB | 835 MB | 10.0× | 64 MB |  |
| `clay-commit` | 128M | ok | 3.17 s | 40.4 | 941 MB | 1596 MB | 14.4× | 128 MB |  |
| `clay-commit` | 256M | ok | 4.01 s | 63.8 | 1838 MB | 3133 MB | 16.7× | 256 MB |  |
| `clay-commit` | 512M | ok | 5.64 s | 90.8 | 3604 MB | 6206 MB | 17.8× | 512 MB |  |
| `clay-commit` | 1G | ok | 12.34 s | 83.0 | 4010 MB | 6096 MB | 9.2× | 1040 MB |  |
| `clay-mount` | 1M | ok | 0.07 s | 15.3 | 232 MB | 482 MB | 0.9× | 1 MB | whole desk remounted |
| `clay-mount` | 16M | ok | 0.09 s | 182.9 | 279 MB | 510 MB | 4.7× | 16 MB | whole desk remounted |
| `clay-mount` | 64M | ok | 0.19 s | 332.1 | 604 MB | 946 MB | 13.1× | 64 MB | whole desk remounted |
| `clay-mount` | 128M | ok | 0.38 s | 337.2 | 1266 MB | 1920 MB | 19.3× | 144 MB | whole desk remounted |
| `clay-mount` | 256M | ok | 0.77 s | 331.8 | 2631 MB | 3926 MB | 22.8× | 240 MB | whole desk remounted |
| `clay-mount` | 512M | ok | 1.93 s | 265.7 | 3912 MB | 6413 MB | 18.8× | 512 MB | whole desk remounted |
| `clay-mount` | 1G | ok | 6.41 s | 159.7 | 5351 MB | 6427 MB | 10.8× | 1040 MB | whole desk remounted |
| `conn-result` | 4K | ok | 0.04 s | 0.1 | 232 MB | 481 MB | 0.0× | 0 MB |  |
| `conn-result` | 64K | fail | 0.02 s |  | 232 MB | 481 MB | 0.0× | 0 MB | conn closed |
| `conn-arg` | 4K | ok | 0.02 s | 0.2 | 232 MB | 477 MB | 2884.0× | 0 MB |  |
| `conn-arg` | 64K | ok | 0.02 s | 3.9 | 232 MB | 477 MB | 180.5× | 1 MB |  |
| `conn-arg` | 1M | ok | 0.02 s | 55.7 | 232 MB | 477 MB | 11.3× | 1 MB |  |
| `conn-arg` | 16M | ok | 0.08 s | 209.7 | 232 MB | 477 MB | 0.7× | 15 MB |  |
| `conn-arg` | 64M | ok | 0.30 s | 211.8 | 332 MB | 513 MB | 2.3× | 64 MB |  |
| `conn-arg` | 128M | ok | 0.59 s | 217.9 | 524 MB | 1103 MB | 7.3× | 128 MB |  |
| `conn-arg` | 256M | ok | 1.17 s | 218.7 | 909 MB | 1999 MB | 8.6× | 256 MB |  |
| `conn-arg` | 512M | ok | 2.27 s | 225.7 | 1677 MB | 3792 MB | 9.3× | 512 MB |  |
| `ames-poke` | 64K | ok | 0.76 s | 0.1 | 233 MB | 477 MB | 1107.2× | 1 MB |  |
| `ames-poke` | 1M | ok | 4.20 s | 0.2 | 233 MB | 478 MB | 70.5× | 1 MB |  |
| `ames-poke` | 16M | ok | 71.89 s | 0.2 | 233 MB | 479 MB | 4.4× | 20 MB |  |
| `ames-poke` | 64M | timeout | 216.03 s |  | 210 MB | 440 MB | 0.1× | 82 MB | timed out |
| `mesa-poke` | 64K | ok | 0.20 s | 0.3 | 234 MB | 480 MB | 3.0× | 1 MB |  |
| `mesa-poke` | 1M | ok | 0.09 s | 11.2 | 234 MB | 480 MB | 0.3× | 1 MB |  |
| `mesa-poke` | 16M | ok | 0.96 s | 16.6 | 255 MB | 490 MB | 2.0× | 15 MB |  |
| `mesa-poke` | 64M | ok | 2.42 s | 26.5 | 426 MB | 804 MB | 8.1× | 64 MB |  |
| `mesa-poke` | 128M | ok | 108.32 s | 1.2 | 779 MB | 1289 MB | 10.6× | 144 MB |  |
| `mesa-poke` | 256M | timeout | 504.04 s |  | 346 MB | 685 MB | 1.2× | 0 MB | timed out |
| `clay-remote-ames` | 64K | ok | 2.06 s | 0.0 | 233 MB | 480 MB | 1272.0× | 1 MB |  |
| `clay-remote-ames` | 1M | ok | 3.56 s | 0.3 | 235 MB | 480 MB | 81.0× | 1 MB |  |
| `clay-remote-ames` | 16M | ok | 67.81 s | 0.2 | 258 MB | 485 MB | 6.9× | 17 MB |  |
| `clay-remote-ames` | 64M | timeout | 218.84 s |  | 477 MB | 821 MB | 10.4× | 80 MB | timed out |
| `clay-remote-mesa` | 64K | ok | 1.31 s | 0.0 | 233 MB | 477 MB | 632.0× | 1 MB |  |
| `clay-remote-mesa` | 1M | ok | 0.12 s | 8.4 | 235 MB | 477 MB | 40.9× | 1 MB |  |
| `clay-remote-mesa` | 16M | ok | 1.01 s | 15.9 | 290 MB | 495 MB | 7.1× | 16 MB |  |
| `clay-remote-mesa` | 64M | ok | 2.45 s | 26.1 | 678 MB | 953 MB | 15.0× | 63 MB |  |
| `clay-remote-mesa` | 128M | ok | 4.49 s | 28.5 | 1205 MB | 1491 MB | 15.8× | 128 MB |  |
| `clay-remote-mesa` | 256M | timeout | 508.72 s |  | 1842 MB | 2812 MB | 15.6× | 256 MB | timed out |

## Full results: 64-bit, 64 GB loom (2 GB and up)

Binary: `urbit 5.0-71e9a2e once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `http-download` | 2G | crash | 2.42 s |  | 216 MB | 2250 MB | 0.9× | 0 MB | zod died: mars: ipc error: invalid argument / pier: serf unexpectedly shut down |
| `http-range` | 2G | timeout | 1801.84 s |  | 232 MB | 482 MB | 0.0× | 2 MB | timed out after 1800s / zod log: error reading file /private/tmp/claude-501/s/800585781119/scratchpad/latom-work/zod/base/latom/f2147483648.atom: Invalid argument / error reading file /private/tmp/claude-501/s/800585781119/scratchpad/latom-work/zod/base/latom/f2147483648.atom: Invalid argument |
| `iris-fetch` | 2G | crash | 0.95 s |  | 2331 MB | 476 MB | 1.0× | 0 MB | zod died: 9   urbit-64                            0x00000001050902c8 main + 3664 / 10  dyld                                0x0000000197fc4d7c start + 6652 |
| `clay-commit` | 2G | timeout | 1800.77 s |  | 230 MB | 482 MB | 0.0× | 2 MB | timed out after 1800s / zod log: error reading file /private/tmp/claude-501/s/800585781119/scratchpad/latom-work/zod/base/latom/f2147483648.atom: Invalid argument / error reading file /private/tmp/claude-501/s/800585781119/scratchpad/latom-work/zod/base/latom/f2147483648.atom: Invalid argument |
| `clay-mount` | 2G | timeout | 1800.78 s |  | 235 MB | 480 MB | 0.0× | 2 MB | timed out after 1800s / zod log: error reading file /private/tmp/claude-501/s/800585781119/scratchpad/latom-work/zod/base/latom/f2147483648.atom: Invalid argument / error reading file /private/tmp/claude-501/s/800585781119/scratchpad/latom-work/zod/base/latom/f2147483648.atom: Invalid argument |
| `conn-arg` | 1G | ok | 3.47 s | 294.9 | 2258 MB | 3429 MB | 4.9× | 1040 MB |  |
| `conn-arg` | 2G | crash | 3.42 s |  | 1660 MB | 2698 MB | 1.8× | 0 MB | zod died: mdns: fake-zod registered on all interfaces / newt: write failed invalid argument / pier: serf error: invalid argument |

## Full results: #1248 fix, 64-bit, 64 GB loom

Binary: `urbit 5.0-0000000 once (64-bit)`

| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |
|---|---|---|---|---|---|---|---|---|---|
| `conn-result` | 64K | ok | 0.04 s | 1.4 | 133 MB | 458 MB | 436.5× | 0 MB |  |
| `conn-result` | 256M | ok | 0.76 s | 334.8 | 879 MB | 1351 MB | 6.5× | 0 MB |  |
| `conn-result` | 512M | ok | 1.63 s | 314.7 | 1710 MB | 2568 MB | 7.3× | 0 MB |  |
| `conn-result` | 1G | ok | 3.77 s | 271.4 | 2851 MB | 4264 MB | 6.4× | 0 MB |  |
| `conn-result` | 2G | crash | 2.86 s |  | 2391 MB | 4192 MB | 2.9× | 0 MB | zod died: mars: ipc error: invalid argument / pier: serf unexpectedly shut down |
