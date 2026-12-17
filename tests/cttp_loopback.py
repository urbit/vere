"""Exercise the real cttp driver against a throwaway loopback-only HTTPS origin.

Run from vere/ after zig build test-bins -Dno-lto
    python3 tests/cttp_loopback.py zig-out/bin/cttp-test [--expiry]
"""
import argparse
import asyncio
import json
import os
from pathlib import Path
import re
import ssl
import subprocess
import tempfile


def certificate(directory):
    key = directory / "key.pem"
    cert = directory / "cert.pem"
    config = directory / "cert.cnf"
    config.write_text("[req]\nprompt=no\ndistinguished_name=dn\nx509_extensions=ext\n"
                      "[dn]\nCN=localhost\n[ext]\nsubjectAltName=DNS:localhost\n")
    subprocess.run(["openssl", "req", "-x509", "-nodes", "-newkey", "rsa:2048",
                    "-days", "1", "-config", str(config), "-keyout", str(key),
                    "-out", str(cert)], check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.PIPE)
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(cert, key)
    return ctx, cert


def chunk(data):
    return b"%x\r\n" % len(data) + data + b"\r\n"


async def check(binary, ctx, cert, case, expected, *, pause=15, parallel=1, n=4):
    seen, names, failures = [], [], []
    sessions = 0
    ctx.set_servername_callback(lambda obj, name, context: names.append(name))

    async def serve(reader, writer):
        nonlocal sessions
        sessions += 1
        connection = sessions
        try:
            while True:
                head = await reader.readuntil(b"\r\n\r\n")
                assert head.startswith(b"POST /fixture HTTP/1.1\r\n")
                assert b"Host: localhost:%d\r\n" % port in head
                assert b"Content-Length: 24576\r\n" in head
                ident = json.loads(await reader.readexactly(24576))["id"]
                seen.append((ident, connection))
                if ident == 2 and case == "abort":
                    # The server got the whole POST. The client must not replay it.
                    writer.transport.abort()
                    return
                close = case == "close" and ident == 2
                error = case == "unavailable" and ident == 2
                header = b"HTTP/1.1 " + (b"503 Busy" if error else b"200 OK") + b"\r\n"
                if close:
                    header += b"Connection: close\r\n"
                first = b"data: %d\n\n" % ident
                last = b"data: [DONE]\n\n"
                if case == "length":
                    header += b"Content-Length: %d\r\n\r\n" % len(first + last)
                else:
                    header += b"Transfer-Encoding: chunked\r\n\r\n"
                    first, last = chunk(first), chunk(last) + b"0\r\n\r\n"
                writer.write(header + first)
                await writer.drain()
                if case == "cancel" and ident == 2:
                    # The client cancels when it sees the first partial body.
                    await reader.read()
                    return
                await asyncio.sleep(.003)
                writer.write(last)
                await writer.drain()
                if close or case == "tls-close" or b"connection: close" in head.lower():
                    return
        except (asyncio.IncompleteReadError, ConnectionError, ssl.SSLError):
            pass
        except Exception as exc:
            failures.append(exc)
        finally:
            writer.close()

    env = os.environ.copy()
    env.pop("U3_CTTP_KEEPALIVE_HOST", None)
    env.pop("U3_CTTP_TIMING_HOST", None)
    if case != "disabled":
        env["U3_CTTP_KEEPALIVE_HOST"] = "elsewhere" if case == "other" else "localhost"
    if case != "no-timing":
        env["U3_CTTP_TIMING_HOST"] = "localhost"
    async with await asyncio.start_server(serve, "127.0.0.1", 0, ssl=ctx) as server:
        port = server.sockets[0].getsockname()[1]
        args = (cert, port, n, pause, parallel, 2 if case == "client-close" else 0,
                2 if case == "cancel" else 0)
        client = await asyncio.create_subprocess_exec(
            binary, *map(str, args), env=env, stdout=-1, stderr=-1)
        try:
            out, err = await asyncio.wait_for(client.communicate(), 15 + n * pause / 1000)
        finally:
            if client.returncode is None:
                client.kill()
                await client.wait()
        assert not failures, failures
        assert client.returncode == 0, (case, err, out)

    assert names == ["localhost"] * sessions
    assert sorted(i for i, _ in seen) == list(range(1, n + 1)), (case, seen)
    if parallel == 1:
        assert [conn for _, conn in seen] == expected, (case, seen)
    else:
        # Each group of concurrent requests can check out at most one idle socket.
        assert sessions == n - (n // parallel - 1), seen
    results = {i: 200 for i in range(1, n + 1)}
    if case == "cancel":
        del results[2]
    if case in ("abort", "unavailable"):
        results[2] = 504 if case == "abort" else 503
    rows = re.findall(rb"result (\d+) (\d+) \d+", out)
    assert sorted((int(i), int(s)) for i, s in rows) == list(results.items())
    logs = [line for line in err.splitlines() if b"cttp: timing " in line]
    assert len(logs) == (0 if case == "no-timing" else len(results)), (case, err)
    used = set()
    reused = {}
    for ident, conn in seen:
        reused[ident] = int(conn in used)
        used.add(conn)
    for line in logs:
        fields = {k: int(v) for k, v in re.findall(r"(\w+)=(-?\d+)", line.decode())}
        i = fields["id"]
        assert fields["status"] == results.pop(i)
        assert fields["reused"] == reused[i]
        assert (fields["dns_us"] < 0) == bool(reused[i])
        if fields["status"] == 200:
            times = [fields[k] for k in ("ready_us", "headers_us", "body_us", "done_us")]
            assert 0 <= times[0] and times == sorted(times)
    print(f"{case:14}  {n:3} POSTs   {sessions:3} connections   ok", flush=True)


async def main(args):
    with tempfile.TemporaryDirectory() as tmp:
        ctx, cert = certificate(Path(tmp))

        async def run(case, expected, **options):
            await check(args.binary, ctx, cert, case, expected, **options)

        for case in ("disabled", "other", "tls-close"):
            await run(case, [1, 2, 3, 4], pause=50)
        for case in ("chunked", "length", "no-timing"):
            await run(case, [1, 1, 1, 1])
        for case in ("close", "unavailable", "abort", "cancel"):
            await run(case, [1, 1, 2, 2])
        await run("client-close", [1, 2, 1, 1])
        await run("concurrent", None, n=9, parallel=3)
        await run("burst", [1] * 128, n=128, pause=0)
        if args.expiry:
            await run("idle", [1, 2], n=2, pause=15500)
            await run("lifetime", [1, 1, 1, 1, 1, 1, 2], n=7, pause=10200)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--expiry", action="store_true", help="include real 15s/60s expiry tests")
    if not __debug__:
        parser.error("the regression tests need Python assertions enabled")
    asyncio.run(main(parser.parse_args()))
