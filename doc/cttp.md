# Measuring outgoing HTTPS requests

The runtime reads these optional environment variables when it starts. Each
takes one exact DNS hostname, such as `inference.example.org`. Leave out the
scheme, port and path. Both variables default to off and work independently.
Unset a variable and restart the runtime to turn that feature off.

| Setting | Effect |
| --- | --- |
| `U3_CTTP_TIMING_HOST` | Log one timing record when the HTTP driver hands a result or error to the ship for that host. |
| `U3_CTTP_KEEPALIVE_HOST` | Allow the driver to keep one idle HTTPS connection for eligible POSTs to that host. |

## Timing

The log includes a request ID, status, reuse flag and cumulative microseconds
on one monotonic clock. Fields that were never observed have value `-1`.
The origin is driver dispatch, after the ship issues the effect. Cancellations
produce no result record. The timing record omits hostnames, URLs, headers
and bodies.

| Field | Milestone |
| --- | --- |
| `dns_us` | Address resolution returned. A reused connection skips resolution. |
| `ready_us` | The connection is ready to serialize the POST. Includes TCP and TLS setup on a new connection. |
| `headers_us` | The client parsed response headers. |
| `body_us` | The first nonempty body bytes reached the driver. These can be stream metadata. |
| `done_us` | The complete result or error is about to be queued for the ship. |

For a comparison, leave timing enabled and alternate blocks with reuse off
and on. Count the first request after each restart separately. Check the
`reused` flag, status, and receipt at the application. Subtract
`ready_us` from `headers_us` to include request serialization, upload, time
at the peer, and the return of headers. Server processing alone requires
separate server timestamps. Streaming bodies continue to reach the ship at
end of stream.

## Connection lifetime

Only ordinary HTTPS POSTs with a body to the same host and effective port
qualify. Explicit authority, connection and framing headers take the original
path. The driver only saves a socket after a complete HTTP/1.1 200 body when
the HTTP parser allows persistence and the TLS stream is open and drained.
The socket remains on the same event loop. It expires after 15 idle seconds
or 60 seconds from the original request start. Concurrent requests can open
fresh connections. There is no request queue or pipelining.

The driver drops the idle connection on a peer close or unexpected data.
The peer can still close concurrently with a write. The normal failure
path applies in that case. The driver never replays a POST since the server
may already have accepted it.

The two small H2O adapters compile the pinned HTTP/1 and socket sources once.
When updating H2O, recheck the parser's keep-alive decision, socket ownership
after the last body callback and OpenSSL shutdown handling.

## Local tests

Run from `vere/` with Zig, Python 3 and the OpenSSL CLI available. The
loopback test creates an ephemeral certificate trusted only by the test
binary. The optional expiry tests add about 77 seconds.

```sh
zig build test-bins -Dno-lto
./unit-tests.sh zig-out/bin
python3 tests/cttp_loopback.py zig-out/bin/cttp-test --expiry
```
