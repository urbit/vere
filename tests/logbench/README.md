# logbench

How long does it take to commit one event to vere's event log, and how much
is written to do it? `logbench` commits one small record at a time, durably,
six ways: with LMDB as vere uses it, and with plain appends to a file. It
prints the time per commit for each (p50, p90, p99), and on Linux the bytes
written per commit.

The numbers depend on the disk and the filesystem, so they are wanted from
real hardware. A VM or a container on a virtual disk says little: a flush is
often cheaper there than on a real device.

## Run it

    ./run.sh /path/to/a/directory/on/the/disk

- Needs about 2 GB free on that disk, no root, and a few minutes (longer on
  a spinning disk).
- It works in a new directory under the one given and removes it at the end.
- It writes `logbench-result-<time>.txt` to the current directory: please
  send that file back. It holds the kernel version, the CPU model, the
  filesystem and its mount options, the disk's model and queue settings, and
  the timings. No hostname or user name, but read it before sending.
- Best on an otherwise idle disk. If the machine has more than one kind of
  disk (NVMe, SATA SSD, a network volume), a run on each is welcome.

The tarball has static binaries for x86_64 and aarch64 Linux, and `run.sh`
picks one. From a source checkout, run `./build.sh` first: it fetches LMDB at
the commit vere builds and compiles `./logbench` with `cc`.

## The six cases

| Case | What a commit does |
| --- | --- |
| lmdb, one event per commit | one `mdb_put` in its own transaction, default flags |
| lmdb, meta page not synced | the same with `MDB_NOMETASYNC` (not durable: it isolates the cost of LMDB's second sync) |
| append, one sync | `pwrite` at the tail, `fdatasync` |
| append into preallocated space | the same into space already written, so the file doesn't grow |
| append + header slot, one sync | `pwrite` at the tail, `pwrite` of a 4 KB header slot, one `fdatasync` |
| append, sync, header, sync | the same with a sync after each write |

The second line under each case, on Linux, is read from `/proc/self/io`:
bytes passed to write calls, the number of write calls, and `write_bytes`
(what the kernel charged the process for dirtied pages: whole pages, the
file's data only, not the journal or metadata).

`logbench <empty dir> [event bytes=300] [commits=300] [preload=200000]` runs
it by hand.
