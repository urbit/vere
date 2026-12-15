#!/usr/bin/env python3
"""latom: end-to-end large-atom benchmarks against fake ships.

Boots fresh fake ships from a pill, installs a few threads and an eyre
generator (./hoon), and pushes payloads of increasing size through each
i/o path. For every (scenario, size) it records whether the payload
arrived whole, the wall time, the peak resident memory of the king and
serf, and the growth of the event log.

  latom.py run    --bin URBIT --pill PILL --label NAME [options]
  latom.py report results/A.jsonl [results/B.jsonl ...]
  latom.py plot   --series NAME=FILE[,FILE] ... --title TEXT --out DIR
  latom.py list

Only the standard library and `curl` are needed. One run at a time: fake
galaxies use fixed ames ports.
"""
import argparse, hashlib, http.server, json, os, shutil, signal, socket, subprocess
import sys, threading, time, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
KB, MB, GB = 1 << 10, 1 << 20, 1 << 30


def size_of(txt):
    txt = txt.strip().upper()
    for suf, mul in (('K', KB), ('M', MB), ('G', GB)):
        if txt.endswith(suf):
            return int(float(txt[:-1]) * mul)
    return int(txt)


def human(n):
    for suf, mul in (('G', GB), ('M', MB), ('K', KB)):
        if n >= mul:
            v = n / mul
            return ('%d%s' % (v, suf)) if v == int(v) else ('%.1f%s' % (v, suf))
    return str(n)


# ---------------------------------------------------------------- nouns

def cord(s):
    return int.from_bytes(s if isinstance(s, bytes) else s.encode(), 'little')


def path(s):
    """'/a/b' -> [%a %b ~]"""
    out = 0
    for seg in reversed([x for x in s.split('/') if x]):
        out = (cord(seg), out)
    return out


def _mat(a):
    if a == 0:
        return (1, 1)
    b = a.bit_length()
    c = b.bit_length()
    return (c + c + b,
            (1 << c) | ((b & ((1 << (c - 1)) - 1)) << (c + 1)) | (a << (c + c)))


def jam(n):
    """jam a noun (ints and 2-tuples) to bytes. no backreferences: valid,
    and the nouns we send are small trees with at most one large atom."""
    chunks = []          # (bit length, int)

    def go(n):
        if isinstance(n, int):
            l, v = _mat(n)
            chunks.append((l + 1, v << 1))
        else:
            chunks.append((2, 1))
            go(n[0])
            go(n[1])
    go(n)
    out, pos = 0, 0
    # fold small chunks first; shift the (single) large one once
    for l, v in chunks:
        out |= v << pos
        pos += l
    return out.to_bytes((pos + 7) // 8, 'little')


class Ones:
    """an atom of n 0xff bytes, as the last leaf of a noun to send. its jam
    is written without building the atom: shifted ones are still ones."""

    def __init__(self, n):
        self.n = n


class Big:
    """a received atom too large to be worth building: only its size"""

    def __init__(self, bits):
        self.bits = bits

    def bit_length(self):
        return self.bits


def jam_chunks(n):
    """jam a noun, one of whose leaves may be Ones(n), as (total length, chunks)"""
    big = None
    pre = []             # (bit length, int) before the large payload
    post = []            # and after it

    def go(n):
        nonlocal big
        if isinstance(n, Ones):
            assert big is None
            big = n
            b = 8 * n.n
            c = b.bit_length()
            # tag 0, then mat's header: c zeros, a one, the low c-1 bits of b
            pre.append((1, 0))
            pre.append((c + c, (1 << c) | ((b & ((1 << (c - 1)) - 1)) << (c + 1))))
        elif isinstance(n, int):
            l, v = _mat(n)
            (pre if big is None else post).append((l + 1, v << 1))
        else:
            (pre if big is None else post).append((2, 1))
            go(n[0])
            go(n[1])
    go(n)

    def pack(bits):
        out, pos = 0, 0
        for l, v in bits:
            out |= v << pos
            pos += l
        return out, pos
    out, pos = pack(pre)
    if big is None:
        byt = out.to_bytes((pos + 7) // 8, 'little')
        return len(byt), [byt]
    tail, tlen = pack(post)
    ones = 8 * big.n
    total = (pos + ones + tlen + 7) // 8
    full, part = pos >> 3, pos & 7
    head = bytearray(out.to_bytes((pos + 7) // 8, 'little'))
    if part:
        take = min(8 - part, ones)
        head[full] |= ((1 << take) - 1) << part
        ones -= take
    mid, last = ones >> 3, ones & 7
    # the ones that don't fill a byte, then what follows the payload
    end = ((1 << last) - 1) | (tail << last)

    def gen():
        yield bytes(head)
        blk = b'\xff' * MB
        left = mid
        while left > 0:
            k = min(left, MB)
            yield blk[:k]
            left -= k
        if last + tlen:
            yield end.to_bytes((last + tlen + 7) // 8, 'little')
    return total, gen()


def cue(buf):
    """cue bytes to a noun. reads windows of the buffer, so a large atom
    costs one slice, not a shift of the whole message per bit."""
    refs = {}

    def bits(pos, n):
        if n == 0:
            return 0
        lo, hi = pos >> 3, (pos + n + 7) >> 3
        v = int.from_bytes(buf[lo:hi], 'little') >> (pos & 7)
        return v & ((1 << n) - 1)

    def rub(pos):
        c = 0
        while not bits(pos + c, 1):
            c += 1
        if c == 0:
            return (1, 0)
        b = (1 << (c - 1)) | bits(pos + c + 1, c - 1)
        if b > (8 * MB):
            return (c + c + b, Big(b))
        return (c + c + b, bits(pos + c + c, b))

    # iterative, to survive long lists
    stack, out = [('noun', 0)], []
    while stack:
        op, pos = stack.pop()
        if op == 'noun':
            if not bits(pos, 1):
                l, v = rub(pos + 1)
                refs[pos] = v
                out.append((l + 1, v))
            elif not bits(pos + 1, 1):
                stack.append(('tail', pos))
                stack.append(('noun', pos + 2))
            else:
                l, r = rub(pos + 2)
                out.append((2 + l, refs[r]))
        elif op == 'tail':
            l1, _ = out[-1]
            stack.append(('cons', pos))
            stack.append(('noun', pos + 2 + l1))
        else:
            l2, t = out.pop()
            l1, h = out.pop()
            v = (h, t)
            refs[pos] = v
            out.append((2 + l1 + l2, v))
    return out[0][1]


# ---------------------------------------------------------------- ships

class Dead(Exception):
    pass


CWD_LOCK = threading.Lock()


def unix_connect(folder, name, timeout):
    """connect to the unix socket `name` in `folder`. sun_path is short, so
    the connect is from inside the folder; the working directory is the
    process's, so one thread at a time, or a thread that saved it while
    another was inside a pier would put the process back there for good."""
    s = socket.socket(socket.AF_UNIX)
    s.settimeout(timeout)
    with CWD_LOCK:
        cwd = os.getcwd()
        try:
            os.chdir(folder)
            s.connect(name)
        finally:
            os.chdir(cwd)
    return s


class Ship:
    def __init__(self, name, num, work, args):
        self.name, self.num = name, num
        self.pier = os.path.join(work, name)
        self.log = os.path.join(work, name + '.log')
        self.args = args
        self.king = None

    def boot(self):
        shutil.rmtree(self.pier, ignore_errors=True)
        base = getattr(self.args, 'pier_base', None)
        if base and os.path.isdir(os.path.join(base, self.name)):
            shutil.copytree(os.path.join(base, self.name), self.pier, symlinks=True)
            open(self.log, 'wb').close()
            return self.start()
        cmd = [self.args.bin, '-t', '--lite-boot', '--fake', self.name,
               '--bootstrap', self.args.pill, '--pier', self.pier]
        cmd += self.args.urbit_arg
        self.mark = 0
        self.logf = open(self.log, 'wb')
        self.king = subprocess.Popen(cmd, stdin=subprocess.PIPE,
                                     stdout=self.logf, stderr=subprocess.STDOUT,
                                     start_new_session=True)

    def start(self, more=()):
        """start the ship again from its pier."""
        cmd = [self.args.bin, '-t', self.pier] + self.args.urbit_arg + list(more)
        self.logf = open(self.log, 'ab')
        self.logf.write(b'\n---- start ----\n')
        self.logf.flush()
        self.mark = os.path.getsize(self.log)
        self.king = subprocess.Popen(cmd, stdin=subprocess.PIPE,
                                     stdout=self.logf, stderr=subprocess.STDOUT,
                                     start_new_session=True)

    def tool(self, *sub, timeout=900):
        """run a subcommand (roll, chop, ...) on the stopped pier."""
        r = subprocess.run([self.args.bin] + list(sub) + [self.pier],
                           capture_output=True, text=True, timeout=timeout)
        if r.returncode != 0:
            raise RuntimeError('urbit %s: exit %d: %s' %
                               (sub[0], r.returncode, (r.stdout + r.stderr).strip()[-200:]))
        return r.stdout + r.stderr

    def epochs(self):
        """{epoch number: set of far file names} for the pier's epochs."""
        log = os.path.join(self.pier, '.urb', 'log')
        out = {}
        for d in os.listdir(log):
            if d.startswith('0i'):
                far = os.path.join(log, d, 'far')
                out[int(d[2:])] = set(os.listdir(far)) if os.path.isdir(far) else set()
        return out

    def wait_live(self, timeout=None):
        timeout = timeout or getattr(self.args, 'boot_timeout', 300)
        end = time.time() + timeout
        while time.time() < end:
            if self.king.poll() is not None:
                raise Dead('%s exited during boot' % self.name)
            try:
                txt = open(self.log, 'rb').read()[getattr(self, 'mark', 0):]
            except OSError:
                txt = b''
            if b'): live' in txt and os.path.exists(self.ports_file()):
                time.sleep(3)
                return
            time.sleep(0.5)
        raise Dead('%s did not boot in %ds' % (self.name, timeout))

    def ports_file(self):
        return os.path.join(self.pier, '.http.ports')

    def port(self, kind):
        for line in open(self.ports_file()):
            f = line.split()
            if len(f) == 3 and f[2] == kind:
                return int(f[0])
        raise Dead('no %s port for %s' % (kind, self.name))

    def serf(self):
        try:
            out = subprocess.run(['pgrep', '-P', str(self.king.pid)],
                                 capture_output=True, text=True).stdout.split()
            return int(out[0]) if out else None
        except Exception:
            return None

    def alive(self):
        return self.king is not None and self.king.poll() is None and self.serf()

    def check(self):
        if not self.alive():
            raise Dead('%s died: %s' % (self.name, self.tail()))

    def tail(self, n=3):
        try:
            lines = open(self.log, 'rb').read().decode(errors='replace').splitlines()
            return ' | '.join(l.strip() for l in lines[-n:] if l.strip())[:300]
        except OSError:
            return ''

    def stop(self):
        if self.king is None:
            return
        try:
            os.killpg(self.king.pid, signal.SIGTERM)
            self.king.wait(timeout=15)
        except Exception:
            try:
                os.killpg(self.king.pid, signal.SIGKILL)
            except Exception:
                pass
        self.king = None
        try:
            self.logf.close()
        except Exception:
            pass

    # -- talking to the ship

    def hood(self, gen, timeout=120):
        """run a hood generator through lens. never used for threads or for
        dojo expressions with large output: those wedge lens."""
        body = json.dumps({'source': {'dojo': gen}, 'sink': {'app': 'hood'}}).encode()
        req = urllib.request.Request('http://localhost:%d' % self.port('loopback'), data=body)
        return urllib.request.urlopen(req, timeout=timeout).read()

    def dojo(self, expr, timeout=60):
        body = json.dumps({'source': {'dojo': expr}, 'sink': {'stdout': None}}).encode()
        req = urllib.request.Request('http://localhost:%d' % self.port('loopback'), data=body)
        return json.loads(urllib.request.urlopen(req, timeout=timeout).read())

    def khan(self, thread, arg, timeout=60):
        """run a thread from %base over the conn socket. returns its product."""
        s = unix_connect(os.path.join(self.pier, '.urb'), 'conn.sock', timeout)
        try:
            tot, chunks = jam_chunks((7, (cord('fyrd'), (cord('base'), (cord(thread),
                                      (cord('noun'), (cord('noun'), arg)))))))
            # a length past 32 bits has the tag 1 and 8 bytes
            if tot >= (1 << 32):
                s.sendall(b'\x01' + tot.to_bytes(8, 'little'))
            else:
                s.sendall(b'\x00' + tot.to_bytes(4, 'little'))
            for chunk in chunks:
                s.sendall(chunk)

            def rd(k):
                d = bytearray()
                while len(d) < k:
                    x = s.recv(min(k - len(d), 1 << 20))
                    if not x:
                        raise EOFError('conn closed')
                    d += x
                return bytes(d)
            hed = rd(5)
            if hed[0] == 1:
                hed += rd(4)
            lef = int.from_bytes(hed[1:], 'little')
            # keep the front of the reply, count the rest: a large product
            # is the last thing in it, and only its length is wanted
            fro = rd(min(lef, 4 * MB))
            lef -= len(fro)
            while lef > 0:
                x = s.recv(min(lef, 4 * MB))
                if not x:
                    raise EOFError('conn closed')
                lef -= len(x)
            r = cue(fro)
        finally:
            s.close()
        if r[0] == 0 or r[1][0] != cord('avow'):
            raise RuntimeError('conn: %r' % (str(r)[:200],))
        if r[1][1][0] != 0:
            raise RuntimeError('thread %s failed: %s' % (thread, goof(r[1][1][1])))
        return r[1][1][1][1]

    def log_bytes(self):
        tot = 0
        for root, _, files in os.walk(os.path.join(self.pier, '.urb', 'log')):
            for f in files:
                if f == 'data.mdb':
                    tot += os.stat(os.path.join(root, f)).st_blocks * 512
        return tot


def goof(n):
    """best-effort rendering of a goof's mote"""
    try:
        return n[0].to_bytes((n[0].bit_length() + 7) // 8, 'little').decode()
    except Exception:
        return str(n)[:120]


class Sampler(threading.Thread):
    """peak resident memory of each ship's king and serf, in bytes"""

    def __init__(self, ships):
        super().__init__(daemon=True)
        self.pids = {}
        for sh in ships:
            self.pids[sh.name + '.king'] = sh.king.pid
            self.pids[sh.name + '.serf'] = sh.serf()
        self.base, self.peak = {}, {}
        self.done = threading.Event()
        self.sample(first=True)

    def sample(self, first=False):
        ids = [str(p) for p in self.pids.values() if p]
        out = subprocess.run(['ps', '-o', 'pid=,rss=', '-p', ','.join(ids)],
                             capture_output=True, text=True).stdout
        rss = {}
        for line in out.splitlines():
            f = line.split()
            if len(f) == 2:
                rss[int(f[0])] = int(f[1]) * 1024
        for k, p in self.pids.items():
            v = rss.get(p, 0)
            if first:
                self.base[k] = v
            self.peak[k] = max(self.peak.get(k, 0), v)

    def run(self):
        while not self.done.wait(0.1):
            self.sample()

    def finish(self):
        self.done.set()
        self.join()
        return self.base, self.peak


# ---------------------------------------------------------------- fixtures

class Origin:
    """a local http origin: GET /<n> streams n bytes"""

    def __init__(self):
        blk = b'latom' * (MB // 5 + 1)

        class H(http.server.BaseHTTPRequestHandler):
            protocol_version = 'HTTP/1.1'

            def do_GET(self):
                n = int(self.path.strip('/') or 0)
                self.send_response(200)
                self.send_header('Content-Type', 'application/octet-stream')
                self.send_header('Content-Length', str(n))
                self.end_headers()
                while n > 0:
                    k = min(n, MB)
                    self.wfile.write(blk[:k])
                    n -= k

            def log_message(self, *a):
                pass
        self.srv = http.server.ThreadingHTTPServer(('127.0.0.1', 0), H)
        self.port = self.srv.server_address[1]
        threading.Thread(target=self.srv.serve_forever, daemon=True).start()

    def close(self):
        self.srv.shutdown()


def make_file(pax, n):
    """n bytes, no zero bytes, so the atom is exactly n bytes long"""
    blk = bytes((i % 251) + 1 for i in range(MB))
    with open(pax, 'wb') as f:
        left = n
        while left > 0:
            k = min(left, MB)
            f.write(blk[:k])
            left -= k


class Ctx:
    def __init__(self, args):
        self.args = args
        self.work = args.work
        self.zod = Ship('zod', 0, self.work, args)
        self.nec = Ship('nec', 1, self.work, args)
        self.origin = Origin()
        self.payload = os.path.join(self.work, 'payload.bin')
        self.far_min = int(os.environ.get('U3_FAR_MIN', 1 << 20))

    def ships(self, two):
        return [self.zod, self.nec] if two else [self.zod]

    def up(self, two, mesa=False):
        self.down()
        ships = self.ships(two)
        for sh in ships:
            sh.boot()
        for sh in ships:
            sh.wait_live()
        if mesa:
            self.zod.hood('+hood/pass [%a %mate [~ ~nec] |]')
            self.nec.hood('+hood/pass [%a %mate [~ ~zod] |]')
            time.sleep(2)
        for sh in ships:
            sh.hood('+hood/mount %base')
        for sh in ships:
            self.wait_for(lambda: os.path.isdir(os.path.join(sh.pier, 'base', 'ted')), 60)
            for sub in ('gen', 'ted'):
                src = os.path.join(HERE, 'hoon', sub)
                for f in os.listdir(src):
                    shutil.copy(os.path.join(src, f), os.path.join(sh.pier, 'base', sub, f))
            sh.hood('+hood/commit %base')
        for sh in ships:
            self.wait_for(lambda: self.try_khan(sh, 'latom-len', 5) == 1, 120)
        self.zod.hood('+hood/eyre/serve /latom %base /gen/latom-http/hoon')
        time.sleep(1)

    def try_khan(self, sh, thread, arg):
        try:
            return sh.khan(thread, arg, timeout=30)
        except Exception:
            return None

    def wait_for(self, fn, timeout, ships=None):
        end = time.time() + timeout
        while time.time() < end:
            if fn():
                return True
            for sh in (ships or []):
                sh.check()
            time.sleep(0.25)
        raise TimeoutError('timed out after %ds' % timeout)

    def down(self):
        for sh in (self.zod, self.nec):
            sh.stop()

    def url(self, tail):
        return 'http://localhost:%d%s' % (self.zod.port('public'), tail)

    def commit_file(self, n, timeout):
        """put an n-byte %atom file in zod's %base and wait for clay to have it.
        returns (file name, seconds from |commit to the new revision)."""
        nam = 'f%d' % n
        os.makedirs(os.path.join(self.zod.pier, 'base', 'latom'), exist_ok=True)
        make_file(os.path.join(self.zod.pier, 'base', 'latom', nam + '.atom'), n)
        rev = self.zod.khan('latom-rev', cord('base'))
        t0 = time.time()
        self.zod.hood('+hood/commit %base', timeout=timeout)
        self.wait_for(lambda: self.zod.khan('latom-rev', cord('base'), timeout=timeout) > rev,
                      timeout, [self.zod])
        dt = time.time() - t0
        got = self.zod.khan('latom-size', (cord('base'), path('/latom/%s/atom' % nam)), timeout=timeout)
        if got != n:
            raise RuntimeError('clay has %d bytes, wanted %d' % (got, n))
        return nam, dt


# ---------------------------------------------------------------- scenarios
#
# each takes (ctx, n, timeout) and returns (seconds, note). it raises on a
# wrong or missing result. `two` ships and `mesa` are per-scenario setup.

def curl(args, timeout):
    r = subprocess.run(['curl', '-s', '--max-time', str(int(timeout))] + args,
                       capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError('curl exit %d' % r.returncode)
    return r.stdout


def s_http_upload(c, n, t):
    make_file(c.payload, n)
    t0 = time.time()
    out = curl(['-T', c.payload, '-H', 'Expect:', '-w', ' %{http_code}', c.url('/latom/put')], t)
    dt = time.time() - t0
    if out.strip() != '%d 200' % n:
        raise RuntimeError('got %r' % out.strip()[:80])
    return dt, ''


def s_http_download(c, n, t):
    t0 = time.time()
    out = curl(['-o', '/dev/null', '-w', '%{size_download} %{http_code}', c.url('/latom/get/%d' % n)], t)
    dt = time.time() - t0
    if out.strip() != '%d 200' % n:
        raise RuntimeError('got %r' % out.strip()[:80])
    return dt, ''


def s_http_range(c, n, t):
    """one 4MiB range from the middle of a committed file, by the runtime's
    /_~_/ scry path, then the same range again (runtime cache)."""
    nam, _ = c.commit_file(n, t)
    code = c.zod.dojo('+code').strip().strip('"').replace('\\n', '')
    jar = os.path.join(c.work, 'cookies')
    curl(['-c', jar, '-d', 'password=' + code, '-o', '/dev/null', c.url('/~/login')], 30)
    beg = (n // 2) & ~(4 * MB - 1)
    end = min(beg + 4 * MB, n) - 1
    args = ['-b', jar, '-H', 'Range: bytes=%d-%d' % (beg, end), '-o', '/dev/null',
            '-w', '%{size_download} %{http_code}', c.url('/_~_/=/=/=/cx/latom/%s/atom' % nam)]
    t0 = time.time()
    out = curl(args, t)
    dt = time.time() - t0
    want = end - beg + 1
    if out.split()[:1] != [str(want)] or out.split()[1:] not in (['206'], ['200']):
        raise RuntimeError('got %r, wanted %d bytes' % (out.strip()[:80], want))
    t1 = time.time()
    curl(args, t)
    return dt, 'repeat %.2fs' % (time.time() - t1)


def range_hash(c, nam, n, t):
    """the sha-256 of a 4MiB range from the middle of a committed file."""
    code = c.zod.dojo('+code').strip().strip('"').replace('\\n', '')
    jar = os.path.join(c.work, 'cookies')
    out = os.path.join(c.work, 'range.bin')
    curl(['-c', jar, '-d', 'password=' + code, '-o', '/dev/null', c.url('/~/login')], 30)
    beg = (n // 2) & ~(4 * MB - 1)
    end = min(beg + 4 * MB, n) - 1
    curl(['-b', jar, '-H', 'Range: bytes=%d-%d' % (beg, end), '-o', out,
          c.url('/_~_/=/=/=/cx/latom/%s/atom' % nam)], t)
    dat = open(out, 'rb').read()
    if len(dat) != end - beg + 1:
        raise RuntimeError('range: got %d bytes, wanted %d' % (len(dat), end - beg + 1))
    src = open(os.path.join(c.zod.pier, 'base', 'latom', nam + '.atom'), 'rb')
    src.seek(beg)
    if src.read(len(dat)) != dat:
        raise RuntimeError('range: bytes differ from the file')
    return hashlib.sha256(dat).hexdigest()


def s_restart(c, n, t):
    """commit a file, stop the ship, start it, and read the file back."""
    nam, _ = c.commit_file(n, t)
    h0 = range_hash(c, nam, n, t)
    c.zod.stop()
    t0 = time.time()
    c.zod.start()
    c.zod.wait_live()
    dt = time.time() - t0
    if range_hash(c, nam, n, t) != h0:
        raise RuntimeError('the file changed across a restart')
    return dt, 'restart'


def s_migrate(c, n, t):
    """commit a file; restart under the binary of the other word size
    (--other-bin), which migrates the loom, and read it back; restart under
    the first, which migrates it again, and read it back."""
    other = getattr(c.zod.args, 'other_bin', None)
    if not other:
        raise RuntimeError('needs --other-bin')
    nam, _ = c.commit_file(n, t)
    h0 = range_hash(c, nam, n, t)
    mine = c.zod.args.bin
    t0 = time.time()
    try:
        for bin in (other, mine):
            c.zod.stop()
            c.zod.args.bin = bin
            c.zod.start()
            c.zod.wait_live()
            if range_hash(c, nam, n, t) != h0:
                raise RuntimeError('the file changed under %s' % bin)
    finally:
        c.zod.args.bin = mine
    return time.time() - t0, 'there and back'


def s_inject(c, n, t):
    """stop the ship; start it with -I and the jam of an event that puts an
    n-byte file in clay; see that clay has it."""
    nam = 'inj%d' % n
    ovo = ((cord('c'), (cord('sync'), 0)),
           (cord('into'), (cord('base'), (1,
            ((path('/latom/%s/atom' % nam),
              (0, (path('/application/octet-stream'), (n, Ones(n))))), 0)))))
    jam = os.path.join(c.work, 'inject.jam')
    _, chunks = jam_chunks(ovo)
    with open(jam, 'wb') as f:
        for x in chunks:
            f.write(x)
    try:
        c.zod.stop()
        t0 = time.time()
        c.zod.start(['-I', jam])
        c.zod.wait_live()
        want = (cord('base'), path('/latom/%s/atom' % nam))
        c.wait_for(lambda: c.try_khan(c.zod, 'latom-size', want) == n, t, [c.zod])
        return time.time() - t0, 'with the restart'
    finally:
        os.remove(jam)


def s_chop(c, n, t):
    """commit a file; roll and chop until the epoch it arrived in is gone;
    read it back; check that each epoch holds the far files of the next."""
    nam, _ = c.commit_file(n, t)
    h0 = range_hash(c, nam, n, t)
    first = set(c.zod.epochs())
    t0 = time.time()
    for _ in range(2):
        c.zod.stop()
        c.zod.tool('roll')
        c.zod.start()
        c.zod.wait_live()
    c.zod.stop()
    c.zod.tool('chop')
    eps = c.zod.epochs()
    c.zod.start()
    c.zod.wait_live()
    dt = time.time() - t0
    if first & set(eps):
        raise RuntimeError('chop left epochs %r' % sorted(first & set(eps)))
    if range_hash(c, nam, n, t) != h0:
        raise RuntimeError('the file changed across a chop')
    big = [f for e in eps.values() for f in e
           if os.path.getsize(os.path.join(c.zod.pier, '.urb', 'log', '0i%d' % max(eps), 'far', f)) >= n
           ] if eps[max(eps)] else []
    if n >= c.far_min and not big:
        raise RuntimeError('no far file of %d bytes in epoch %d' % (n, max(eps)))
    return dt, 'epochs %s' % ' '.join('%d:%d' % (e, len(eps[e])) for e in sorted(eps))


def s_mars_edit(c, n, t):
    """make, join, slice and sew an n-byte atom inside mars."""
    t0 = time.time()
    got = c.zod.khan('latom-edit', n, timeout=t)
    dt = time.time() - t0
    flat = []
    while isinstance(got, tuple):
        flat.append(got[0])
        got = got[1]
    flat.append(got)
    want = [n, 2 * n, n - (n // 2), 2 * n, n + 1, 0xdeadbeef, 0xab, 0]
    if flat != want:
        raise RuntimeError('got %r, wanted %r' % (flat[:8], want))
    tmp = os.path.join(c.zod.pier, '.urb', 'far', 'mars')
    left = os.listdir(tmp) if os.path.isdir(tmp) else []
    if left:
        raise RuntimeError('%d temporaries left in %s' % (len(left), tmp))
    return dt, ''


def s_kernel_jets(c, n, t):
    """+build:lss and +jam-shax of n bytes, against their formulas up to a
    megabyte and against each other past it. needs a kernel with their hints
    (see README): on another the thread doesn't build, and this fails."""
    big = n > MB
    t0 = time.time()
    got = c.zod.khan('latom-lss', (n, 0 if big else 1), timeout=t)
    dt = time.time() - t0
    if got != (0, (0, n)):
        raise RuntimeError('got %r' % (got,))
    return dt, ''


def lick_open(sh, name, timeout, agent='hood'):
    """connect to a %lick port's socket in the pier."""
    # the port is under the name of the agent that spun it
    return unix_connect(os.path.join(sh.pier, '.urb', 'dev', agent), name, timeout)


def frame_len(s):
    """read a frame's header; produce the length of its body."""
    def rd(k):
        d = bytearray()
        while len(d) < k:
            x = s.recv(k - len(d))
            if not x:
                raise EOFError('closed')
            d += x
        return bytes(d)
    hed = rd(5)
    if hed[0] == 1:
        hed += rd(4)
    return int.from_bytes(hed[1:], 'little')


def s_lick_out(c, n, t):
    """a thread spins a %lick port and spits an n-byte atom to it; count
    the bytes at the socket."""
    res = {}

    def go():
        try:
            res['got'] = c.zod.khan('latom-spit', n, timeout=t)
        except Exception as e:
            res['err'] = e
    thr = threading.Thread(target=go, daemon=True)
    t0 = time.time()
    thr.start()
    # the socket of a size before this one may still be there, with
    # nobody listening: connect until this one's port is up
    end = time.time() + 30
    while True:
        if 'err' in res:
            raise res['err']
        try:
            s = lick_open(c.zod, 'latom', t, 'spider')
            break
        except (FileNotFoundError, ConnectionRefusedError):
            if time.time() > end:
                raise
            time.sleep(0.25)
    try:
        lef = frame_len(s)
        got = lef
        while lef > 0:
            x = s.recv(min(lef, 4 * MB))
            if not x:
                raise EOFError('lick closed with %d bytes to go' % lef)
            lef -= len(x)
        dt = time.time() - t0
    finally:
        s.close()
    thr.join(30)
    if not (n <= got <= n + 64):
        raise RuntimeError('got a %d-byte message for a %d-byte atom' % (got, n))
    return dt, 'with 5s of waiting'


def s_lick_in(c, n, t):
    """send an n-byte atom into a %lick port, and see that the ship takes it."""
    c.zod.hood('+hood/pass [%l %spin /latom]')
    c.wait_for(lambda: os.path.exists(os.path.join(c.zod.pier, '.urb', 'dev', 'hood', 'latom')), 30)
    s = lick_open(c.zod, 'latom', t)
    eve = c.zod.log_bytes()
    try:
        tot, chunks = jam_chunks((cord('noun'), Ones(n)))
        t0 = time.time()
        if tot >= (1 << 32):
            s.sendall(b'\x01' + tot.to_bytes(8, 'little'))
        else:
            s.sendall(b'\x00' + tot.to_bytes(4, 'little'))
        for chunk in chunks:
            s.sendall(chunk)
        # the %soak is an event: the ship answers once it has been through
        c.wait_for(lambda: c.try_khan(c.zod, 'latom-len', 5) == 1, t, [c.zod])
        dt = time.time() - t0
    finally:
        s.close()
    c.zod.check()
    return dt, ''


def s_iris_fetch(c, n, t):
    t0 = time.time()
    got = c.zod.khan('latom-fetch', cord('http://127.0.0.1:%d/%d' % (c.origin.port, n)), timeout=t)
    dt = time.time() - t0
    if got != n:
        raise RuntimeError('got %d bytes' % got)
    return dt, ''


def s_clay_commit(c, n, t):
    _, dt = c.commit_file(n, t)
    return dt, ''


def s_clay_mount(c, n, t):
    nam, _ = c.commit_file(n, t)
    out = os.path.join(c.zod.pier, 'base', 'latom', nam + '.atom')
    c.zod.hood('+hood/unmount %base', timeout=t)
    c.wait_for(lambda: not os.path.exists(out), t, [c.zod])
    t0 = time.time()
    c.zod.hood('+hood/mount %base', timeout=t)
    c.wait_for(lambda: os.path.exists(out) and os.path.getsize(out) == n, t, [c.zod])
    return time.time() - t0, 'whole desk remounted'


def s_clay_remote(c, n, t):
    c.zod.hood('+hood/public %base')
    nam, _ = c.commit_file(n, t)
    t0 = time.time()
    got = c.nec.khan('latom-read', (0, (cord('base'), path('/latom/%s/atom' % nam))), timeout=t)
    dt = time.time() - t0
    if got != n:
        raise RuntimeError('got %d bytes' % got)
    return dt, ''


def s_poke(c, n, t):
    t0 = time.time()
    got = c.nec.khan('latom-poke', (0, n), timeout=t)
    dt = time.time() - t0
    if got != n:
        raise RuntimeError('got %r' % (got,))
    return dt, ''


def s_conn_result(c, n, t):
    t0 = time.time()
    got = c.zod.khan('latom-make', n, timeout=t)
    dt = time.time() - t0
    if (got.bit_length() + 7) // 8 != n:
        raise RuntimeError('got %d bytes' % ((got.bit_length() + 7) // 8))
    return dt, ''


def s_conn_arg(c, n, t):
    t0 = time.time()
    got = c.zod.khan('latom-len', Ones(n), timeout=t)
    dt = time.time() - t0
    if got != n:
        raise RuntimeError('got %r' % (got,))
    return dt, ''


BIG = '1M 16M 64M 128M 256M 512M 1G 2G 4G'
NET = '64K 1M 16M 64M 128M 256M 512M 1G'
SCENARIOS = {
    #  name: (function, two ships, mesa, default sizes, what it exercises)
    'http-upload':       (s_http_upload,   False, False, BIG, 'PUT body -> eyre generator'),
    'http-download':     (s_http_download, False, False, BIG, 'eyre generator -> GET body, one %start'),
    'http-range':        (s_http_range,    False, False, '16M 64M 128M 256M 512M 1G', 'one 4MiB range of a clay file via /_~_/'),
    'iris-fetch':        (s_iris_fetch,    False, False, BIG, 'iris GET from a local origin'),
    'clay-commit':       (s_clay_commit,   False, False, BIG, 'mount file -> |commit'),
    'clay-mount':        (s_clay_mount,    False, False, BIG, 'clay file -> |mount (%ergo)'),
    'conn-result':       (s_conn_result,   False, False, '4K 64K 1M 16M 64M 128M 256M 512M 1G 2G 3G 4G', 'thread product -> conn socket'),
    'conn-arg':          (s_conn_arg,      False, False, '4K 64K 1M 16M 64M 128M 256M 512M 1G 2G 3G 4G', 'conn socket -> thread argument'),
    'lick-out':          (s_lick_out,      False, False, BIG, '%spit an atom to a %lick socket'),
    'lick-in':           (s_lick_in,       False, False, BIG, 'an atom into a %lick socket'),
    'mars-edit':         (s_mars_edit,     False, False, BIG, 'make, join, slice and sew an atom inside mars'),
    'kernel-jets':       (s_kernel_jets,   False, False, '4K 100K 1M 64M 1G 4G', '+build:lss, +jam-shax vs their formulas'),
    'restart':           (s_restart,       False, False, '16M 1G', 'commit, stop, start, read back'),
    'migrate':           (s_migrate,       False, False, '16M 1G', 'commit; restart under the other word size, and back'),
    'inject':            (s_inject,        False, False, '16M 1G', 'an event from a file at start (-I) -> clay'),
    'chop':              (s_chop,          False, False, '16M 1G', 'commit, roll twice, chop, read back'),
    'ames-poke':         (s_poke,          True,  False, NET, 'poke nec -> zod over ames'),
    'mesa-poke':         (s_poke,          True,  True,  NET, 'poke nec -> zod over mesa'),
    'clay-remote-ames':  (s_clay_remote,   True,  False, NET, 'nec reads a zod file over ames'),
    'clay-remote-mesa':  (s_clay_remote,   True,  True,  NET, 'nec reads a zod file over mesa'),
}


# ---------------------------------------------------------------- runner

def timeout_for(n, args):
    return min(args.timeout_max, args.timeout_base + args.timeout_per_mb * n / MB)


def run(args):
    os.makedirs(args.work, exist_ok=True)
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    names = args.only.split(',') if args.only else list(SCENARIOS)
    skip = set(args.skip.split(',')) if args.skip else set()
    c = Ctx(args)
    ver = subprocess.run([args.bin, '--version'], capture_output=True, text=True)
    version = (ver.stdout + ver.stderr).splitlines()[0] if (ver.stdout + ver.stderr) else '?'
    out = open(args.out, 'a')
    bad = 0

    def emit(row):
        row.update(label=args.label, version=version, when=int(time.time()))
        out.write(json.dumps(row) + '\n')
        out.flush()
        m = lambda k: row.get(k, 0) / MB
        print('%-18s %6s  %-8s %8.2fs  king %6.0fM  serf %6.0fM  log +%.0fM  %s' % (
            row['scenario'], human(row['size']), row['result'], row.get('secs', 0),
            m('king_peak'), m('serf_peak'), m('log_delta'), row.get('note', '')), flush=True)

    try:
        for name in names:
            if name in skip:
                continue
            fn, two, mesa, sizes, _ = SCENARIOS[name]
            todo = [size_of(s) for s in (args.sizes or sizes).split()]
            todo = [n for n in todo if args.min_size <= n <= args.max_size]
            if not todo:
                continue
            try:
                c.up(two, mesa)
            except Exception as e:
                emit(dict(scenario=name, size=0, result='setup', note=str(e)[:200]))
                bad += 1
                continue
            for k, n in enumerate(todo):
                if args.fresh and k:
                    try:
                        c.up(two, mesa)
                    except Exception as e:
                        emit(dict(scenario=name, size=n, result='setup', note=str(e)[:200]))
                        bad += 1
                        break
                t = timeout_for(n, args)
                ships = c.ships(two)
                sam = Sampler(ships)
                sam.start()
                log0 = c.zod.log_bytes()
                row = dict(scenario=name, size=n, fresh=bool(args.fresh), limit=t,
                           timeout=[args.timeout_base, args.timeout_per_mb, args.timeout_max])
                t0 = time.time()
                try:
                    secs, note = fn(c, n, t)
                    row.update(result='ok', secs=secs, note=note)
                except Exception as e:
                    dead = [sh for sh in ships if not sh.alive()]
                    kind = 'crash' if dead else ('timeout' if isinstance(e, (TimeoutError, socket.timeout)) or 'curl exit 28' in str(e) else 'fail')
                    note = str(e)[:200]
                    if dead:
                        note = '%s died: %s' % (dead[0].name, dead[0].tail())
                    else:
                        note += ' | zod log: ' + c.zod.tail(2)
                    row.update(result=kind, secs=time.time() - t0, note=note)
                base, peak = sam.finish()
                # the busier ship: zod receives in every scenario
                row.update(king_base=base['zod.king'], king_peak=peak['zod.king'],
                           serf_base=base['zod.serf'], serf_peak=peak['zod.serf'])
                if two:
                    row.update(nec_king_peak=peak['nec.king'], nec_serf_peak=peak['nec.serf'])
                try:
                    row['log_delta'] = c.zod.log_bytes() - log0
                except Exception:
                    pass
                # the bounds a payload's size must not move: what a process
                # holds over what it held before, and what the log grew by
                if 'ok' == row['result']:
                    over = []
                    if args.max_rss is not None:
                        for who in ['zod.king', 'zod.serf'] + (['nec.king', 'nec.serf'] if two else []):
                            grew = (peak[who] - base[who]) / MB
                            if grew > args.max_rss:
                                over.append('%s +%.0fM' % (who, grew))
                    if args.max_log is not None and row.get('log_delta', 0) / MB > args.max_log:
                        over.append('log +%.0fM' % (row['log_delta'] / MB))
                    if over:
                        row.update(result='over', note=(row['note'] + ' ' if row['note'] else '') + 'over: ' + ', '.join(over))
                bad += row['result'] != 'ok'
                emit(row)
                if row['result'] not in ('ok', 'over'):
                    break
    finally:
        c.down()
        c.origin.close()
        try:
            os.remove(c.payload)
        except OSError:
            pass
        if not args.keep:
            for sh in (c.zod, c.nec):
                shutil.rmtree(sh.pier, ignore_errors=True)
    return bad


# ---------------------------------------------------------------- report

def load(paths):
    """rows from result files. each gets `base0`: the resident size of king
    plus serf on freshly booted ships for its scenario, taken as the lowest
    starting size seen in its file. a test's own starting size is no
    baseline: within a sweep it still holds what earlier sizes left behind."""
    rows = []
    for p in paths:
        mine = []
        for line in open(p):
            if line.strip():
                mine.append(json.loads(line))
        low = {}
        for r in mine:
            if 'king_base' in r:
                b = r['king_base'] + r.get('serf_base', 0)
                low[r['scenario']] = min(low.get(r['scenario'], b), b)
        for r in mine:
            r['base0'] = low.get(r['scenario'], 0)
        rows += mine
    return rows


def growth(r):
    """peak resident growth of king plus serf over fresh ships, in bytes"""
    return max(r.get('king_peak', 0) + r.get('serf_peak', 0) - r.get('base0', 0), 0)


def report(args):
    rows = load(args.files)
    labels = []
    for r in rows:
        if r['label'] not in labels:
            labels.append(r['label'])
    last = {}
    for r in rows:                         # later rows replace earlier ones
        last[(r['label'], r['scenario'], r['size'])] = r
    print('## Largest size that worked\n')
    print('| Scenario | ' + ' | '.join(labels) + ' |')
    print('|---|' + '---|' * len(labels))
    for name in SCENARIOS:
        cells = []
        for lab in labels:
            rs = sorted((r for (l, s, _), r in last.items() if l == lab and s == name), key=lambda r: r['size'])
            if not rs:
                cells.append('not run')
                continue
            ok = [r for r in rs if r['result'] == 'ok']
            bad = [r for r in rs if r['result'] != 'ok']
            cell = human(ok[-1]['size']) if ok else 'none'
            if bad:
                cell += ' (%s at %s)' % (bad[0]['result'], human(bad[0]['size']))
            else:
                cell += ' (largest tried)'
            cells.append(cell)
        print('| `%s` | ' % name + ' | '.join(cells) + ' |')
    for lab in labels:
        print('\n## %s\n' % lab)
        vers = {r['version'] for r in rows if r['label'] == lab}
        print('Binary: `%s`\n' % '`, `'.join(sorted(vers)))
        print('| Scenario | Size | Result | Time | MB/s | King peak | Serf peak | Peak / size | Log growth | Note |')
        print('|---|---|---|---|---|---|---|---|---|---|')
        for name in SCENARIOS:
            rs = sorted((r for (l, s, _), r in last.items() if l == lab and s == name), key=lambda r: r['size'])
            for r in rs:
                n = r['size']
                secs = r.get('secs', 0)
                kp, sp = r.get('king_peak', 0), r.get('serf_peak', 0)
                over = growth(r) / n if n else 0
                rate = ('%.1f' % (n / MB / secs)) if (r['result'] == 'ok' and secs > 0) else ''
                print('| `%s` | %s | %s | %.2f s | %s | %.0f MB | %.0f MB | %.1f× | %.0f MB | %s |' % (
                    name, human(n), r['result'], secs, rate, kp / MB, sp / MB, over,
                    r.get('log_delta', 0) / MB, r.get('note', '').replace('|', '/')))



# ---------------------------------------------------------------- plot
#
# three svg charts from result files, drawn by hand so the suite needs
# nothing but python: limits.svg, time.svg and memory.svg.

INK, INK2, GRID, AXIS, SURF = '#191919', '#666666', '#e7e7e7', '#c2c2c2', '#ffffff'
HUES = ['#257de0', '#f47230', '#00b894', '#f2a600']      # fixed order, max 4 series
FONT = 'font-family="-apple-system,Segoe UI,Helvetica,Arial,sans-serif"'
SWAP = 2 * GB        # at and above this the reference machines were in swap


def _esc(t):
    return str(t).replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')


def _text(x, y, t, size=11, fill=INK2, anchor='start', weight='normal'):
    return '<text x="%.1f" y="%.1f" font-size="%d" fill="%s" text-anchor="%s" font-weight="%s">%s</text>' % (
        x, y, size, fill, anchor, weight, _esc(t))


def _mark(i, x, y, hollow=False, tip=''):
    """series i's marker: a shape as well as a hue, with a surface ring"""
    c = HUES[i]
    fill = SURF if hollow else c
    sw = 2 if hollow else 1.5
    st = 'fill="%s" stroke="%s" stroke-width="%s"' % (fill, c if hollow else SURF, sw)
    r = 4.2
    if i == 0:
        g = '<circle cx="%.1f" cy="%.1f" r="%.1f" %s>' % (x, y, r, st)
        end = '</circle>'
    elif i == 1:
        g = '<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" %s>' % (x - r + .4, y - r + .4, 2 * r - .8, 2 * r - .8, st)
        end = '</rect>'
    elif i == 2:
        g = '<path d="M%.1f %.1f L%.1f %.1f L%.1f %.1f Z" %s>' % (x, y - r - .6, x + r + .4, y + r - .4, x - r - .4, y + r - .4, st)
        end = '</path>'
    else:
        g = '<path d="M%.1f %.1f L%.1f %.1f L%.1f %.1f L%.1f %.1f Z" %s>' % (x, y - r - 1, x + r + 1, y, x, y + r + 1, x - r - 1, y, st)
        end = '</path>'
    return g + ('<title>%s</title>' % _esc(tip) if tip else '') + end


def _cross(i, x, y, tip=''):
    c, r = HUES[i], 3.6
    return ('<path d="M%.1f %.1f L%.1f %.1f M%.1f %.1f L%.1f %.1f" stroke="%s" stroke-width="2.2" stroke-linecap="round">'
            '<title>%s</title></path>') % (x - r, y - r, x + r, y + r, x - r, y + r, x + r, y - r, c, _esc(tip))


def _series(defs):
    """'name=file,file' -> [(name, {(scenario, size): [rows]})]"""
    out = []
    for d in defs:
        name, _, files = d.partition('=')
        cells = {}
        for f in files.split(','):
            for r in load([f]):
                if r['result'] != 'setup':
                    cells.setdefault((r['scenario'], r['size']), []).append(r)
        out.append((name, cells))
    if len(out) > len(HUES):
        sys.exit('plot: at most %d series' % len(HUES))
    return out


def _cell(rows):
    """collapse repeated rows for one (scenario, size): ok wins over failure"""
    ok = [r for r in rows if r['result'] == 'ok']
    if not ok:
        r = rows[-1]
        return dict(ok=False, kind=r['result'], secs=r.get('secs', 0), limit=r.get('limit'))
    secs = sorted(r.get('secs', 0) for r in ok)
    mem = sorted(growth(r) for r in ok)
    mid = lambda v: v[len(v) // 2]
    return dict(ok=True, secs=mid(secs), slo=secs[0], shi=secs[-1], mem=mid(mem), mlo=mem[0], mhi=mem[-1], n=len(ok))


def _limit_note(series):
    """one line on how a test's time limit is set. new rows carry the
    parameters; older ones don't, and ran with the defaults unless the
    summary beside them says otherwise."""
    seen = set()
    for _, cells in series:
        for rs in cells.values():
            for r in rs:
                seen.add(tuple(r['timeout']) if r.get('timeout') else None)
    form = lambda b, m, c: '%g s + %g s per MB of payload, capped at %g s' % (b, m, c)
    if len(seen) == 1 and None not in seen:
        return 'Timeout: no result within the test\u2019s time limit, which is ' + form(*seen.pop()) + '.'
    known = sorted(x for x in seen if x)
    if not known:
        return ('Timeout: no result within the test\u2019s time limit. By default that is ' + form(120, 1.5, 900) +
                '; some runs raised the cap.')
    return ('Timeout: no result within the test\u2019s time limit: a base plus a rate per MB of payload, capped. '
            'It varied between these runs (cap %g to %g s).' % (min(k[2] for k in known), max(k[2] for k in known)))


def _legend(names, x, y, extra):
    out, cx = [], x
    for i, n in enumerate(names):
        out.append(_mark(i, cx + 5, y - 4))
        out.append(_text(cx + 14, y, n, 11, INK))
        cx += 26 + 6.4 * len(n)
    for sym, lab in extra:
        out.append(sym(cx + 5, y - 4))
        out.append(_text(cx + 14, y, lab, 11, INK2))
        cx += 26 + 6.0 * len(lab)
    return ''.join(out)


def _xscale(sizes, x0, x1, fine=False):
    import math
    lo, hi = math.log2(min(sizes)), math.log2(max(sizes))
    if hi == lo:
        hi = lo + 1
    pad = 0.04 * (hi - lo)
    lo, hi = lo - pad, hi + pad
    fx = lambda n: x0 + (math.log2(n) - lo) / (hi - lo) * (x1 - x0)
    ticks = [t for t in (KB, 4 * KB, 16 * KB, 64 * KB, 256 * KB, MB, 4 * MB, 16 * MB, 64 * MB, 256 * MB, GB, 4 * GB)
             if lo <= math.log2(t) <= hi]
    while not fine and len(ticks) > 5:
        ticks = ticks[::2]
    if len(ticks) < 2:
        ticks = sorted(set(sizes))[:: max(1, len(set(sizes)) // 4)]
    return fx, ticks


def _panels(series, title, sub, ylab, yof, ylog, fname, out, legend_extra, hollow_swap=True, minsize=0, note=''):
    import math
    names = [n for n, _ in series]
    scen = [sc for sc in SCENARIOS if any(k[0] == sc for _, cells in series for k in cells)]
    cols = 4 if len(scen) > 6 else 3 if len(scen) > 2 else max(1, len(scen))
    pw, ph, gx, gy = 250, 196, 26, 44
    ml, mt = 46, 84 + (16 if note else 0)
    rows_n = (len(scen) + cols - 1) // cols
    W = ml + cols * pw + (cols - 1) * gx + 20
    H = mt + rows_n * ph + (rows_n - 1) * gy + 40
    o = ['<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d" %s>' % (W, H, W, H, FONT),
         '<rect width="%d" height="%d" fill="%s"/>' % (W, H, SURF),
         _text(ml - 30, 26, title, 15, INK, weight='600'), _text(ml - 30, 44, sub, 11),
         _legend(names, ml - 30, 66, legend_extra)]
    if note:
        o.append(_text(ml - 30, 84, note, 11))
    on_plot = (ylab == 's')               # a timeout has a place on a time axis
    # one y domain for every panel, so panels compare
    yv = (lambda n, c: yof(c)) if yof else (lambda n, c: c['mem'] / float(n))
    vals = [yv(n, _cell(rs)) for _, cells in series for (sc, n), rs in cells.items() if n >= minsize and _cell(rs)['ok']]
    vals = [v for v in vals if v and v > 0]
    if not vals:
        return
    if on_plot:
        vals += [_cell(rs)['secs'] for _, cells in series for rs in cells.values()
                 if not _cell(rs)['ok'] and _cell(rs)['kind'] == 'timeout' and _cell(rs)['secs'] > 0]
    if ylog:
        ylo, yhi = math.floor(math.log10(min(vals))), math.ceil(math.log10(max(vals)))
        ylo = max(ylo, -2)
        yticks = [10 ** e for e in range(ylo, yhi + 1)]
    else:
        yhi = max(2, math.ceil(max(vals) / 2.0) * 2)
        ylo = 0
        yticks = list(range(0, int(yhi) + 1, 2 if yhi <= 14 else 4))
    for pi, sc in enumerate(scen):
        px = ml + (pi % cols) * (pw + gx)
        py = mt + (pi // cols) * (ph + gy)
        top = py + 22 + 9 * len(series) + 6     # room for the failure strip
        bot = py + ph - 18
        sizes = [n for _, cells in series for (s2, n) in cells if s2 == sc and n >= minsize]
        if not sizes:
            continue
        fx, xt = _xscale(sizes, px + 8, px + pw - 8)
        if ylog:
            fy = lambda v: bot - (math.log10(max(v, 10 ** ylo)) - ylo) / (yhi - ylo) * (bot - top)
        else:
            fy = lambda v: bot - (min(v, yhi) - ylo) / float(yhi - ylo) * (bot - top)
        o.append(_text(px, py + 10, sc, 12, INK, weight='600'))
        for t in yticks:
            o.append('<line x1="%d" y1="%.1f" x2="%d" y2="%.1f" stroke="%s" stroke-width="1"/>' % (px, fy(t), px + pw, fy(t), GRID))
            if pi % cols == 0:
                lab = ('%g' % t) + ('' if ylab == 's' else '×')
                o.append(_text(px - 6, fy(t) + 3.5, lab, 10, INK2, 'end'))
        o.append('<line x1="%d" y1="%.1f" x2="%d" y2="%.1f" stroke="%s" stroke-width="1"/>' % (px, bot, px + pw, bot, AXIS))
        for t in xt:
            o.append(_text(fx(t), bot + 13, human(t), 10, INK2, 'middle'))
        for si, (name, cells) in enumerate(series):
            pts, fails = [], []
            for (s2, n), rs in sorted(cells.items(), key=lambda kv: kv[0][1]):
                if s2 != sc or n < minsize:
                    continue
                c = _cell(rs)
                if c['ok']:
                    pts.append((n, c))
                else:
                    fails.append((n, c))
            if pts:
                val = (lambda n, c: yof(c)) if yof else (lambda n, c: c['mem'] / float(n))
                d = ' '.join('%s%.1f %.1f' % ('M' if k == 0 else 'L', fx(n), fy(val(n, c))) for k, (n, c) in enumerate(pts))
                o.append('<path d="%s" fill="none" stroke="%s" stroke-width="2" stroke-linejoin="round"/>' % (d, HUES[si]))
                for n, c in pts:
                    lo, hi = (c['slo'], c['shi']) if ylab == 's' else (c['mlo'] / float(n), c['mhi'] / float(n))
                    if c['n'] > 1 and hi > lo:
                        o.append('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-width="2" stroke-linecap="round" opacity="0.55"/>' % (
                            fx(n), fy(lo), fx(n), fy(hi), HUES[si]))
                    v = val(n, c)
                    tip = '%s, %s: %s' % (name, human(n), ('%.2f s' % v) if ylab == 's' else ('%.1f× the payload' % v))
                    if c['n'] > 1:
                        tip += ' (median of %d)' % c['n']
                    o.append(_mark(si, fx(n), fy(v), hollow=(hollow_swap and n >= SWAP), tip=tip))
            for n, c in fails:
                if on_plot and c['kind'] == 'timeout' and c['secs'] > 0:
                    o.append(_cross(si, fx(n), fy(c['secs']), '%s, %s: gave up after %.0f s' % (name, human(n), c['secs'])))
                    o.append(_text(fx(n) - 7, fy(c['secs']) + 3.5, '%.0f s' % c['secs'], 9, INK2, 'end'))
                else:
                    o.append(_cross(si, fx(n), py + 20 + 9 * si, '%s, %s: %s' % (name, human(n), c['kind'])))
    o.append('</svg>')
    open(os.path.join(out, fname), 'w').write('\n'.join(o) + '\n')


def _limits(series, title, sub, out):
    import math
    names = [n for n, _ in series]
    scen = [sc for sc in SCENARIOS if any(k[0] == sc for _, cells in series for k in cells)]
    sizes = [n for _, cells in series for (_, n) in cells]
    rowh, grp = 16, 14
    ml, mt = 150, 122
    W = 940
    fx, xt = _xscale(sizes, ml + 10, W - 130, fine=True)
    H = mt + len(scen) * (len(series) * rowh + grp) + 30
    o = ['<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d" %s>' % (W, H, W, H, FONT),
         '<rect width="%d" height="%d" fill="%s"/>' % (W, H, SURF),
         _text(16, 26, title, 15, INK, weight='600'), _text(16, 44, sub, 11),
         _legend(names, 16, 66, [(lambda x, y: _cross_ink(x, y), 'first size that did not work')]),
         _text(16, 84, _limit_note(series), 11),
         _text(16, 100, 'The seconds beside a timeout are how long that test waited before giving up.', 11)]
    for t in xt:
        o.append('<line x1="%.1f" y1="%d" x2="%.1f" y2="%d" stroke="%s" stroke-width="1"/>' % (fx(t), mt - 6, fx(t), H - 26, GRID))
        o.append(_text(fx(t), H - 12, human(t), 10, INK2, 'middle'))
    y = mt
    for sc in scen:
        o.append(_text(16, y + (len(series) * rowh) / 2.0 + 3, sc, 12, INK, weight='600'))
        for si, (name, cells) in enumerate(series):
            cy = y + si * rowh + rowh / 2.0
            mine = sorted((n, _cell(rs)) for (s2, n), rs in cells.items() if s2 == sc)
            if not mine:
                o.append(_text(ml + 10, cy + 3.5, 'not run', 10, INK2))
                continue
            oks = [n for n, c in mine if c['ok']]
            bad = [(n, c['kind'], c) for n, c in mine if not c['ok']]
            x0 = fx(mine[0][0])
            if oks:
                x1 = fx(max(oks))
                o.append('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-width="4" stroke-linecap="round"/>' % (
                    x0, cy, x1, cy, HUES[si]))
                o.append(_mark(si, x1, cy, tip='%s, %s: works to %s' % (name, sc, human(max(oks)))))
                lx = x1 + 9
                lab = human(max(oks))
            else:
                lx, lab = x0, ''
            if bad:
                n, kind, c = min(bad, key=lambda b: b[0])
                lab = '%s at %s' % (kind, human(n))
                if kind == 'timeout' and c['secs'] > 0:
                    lab += ' (%.0f s)' % c['secs']
                o.append(_cross(si, fx(n), cy, '%s, %s: %s' % (name, sc, lab)))
                o.append(_text(fx(n) + 8, cy + 3.5, lab, 10, INK2))
            elif oks:
                o.append(_text(lx, cy + 3.5, lab + ', largest tried', 10, INK2))
        y += len(series) * rowh + grp
    o.append('</svg>')
    open(os.path.join(out, 'limits.svg'), 'w').write('\n'.join(o) + '\n')


def _cross_ink(x, y):
    r = 3.6
    return '<path d="M%.1f %.1f L%.1f %.1f M%.1f %.1f L%.1f %.1f" stroke="%s" stroke-width="2.2" stroke-linecap="round"/>' % (
        x - r, y - r, x + r, y + r, x - r, y + r, x + r, y - r, INK2)


def plot(args):
    series = _series(args.series)
    os.makedirs(args.out, exist_ok=True)
    what = args.title
    hollow = lambda x, y: '<circle cx="%.1f" cy="%.1f" r="4.2" fill="%s" stroke="%s" stroke-width="2"/>' % (x, y, SURF, INK2)
    cross = lambda x, y: _cross_ink(x, y)
    swap = [] if args.no_swap else [(hollow, '2G and up: machine in swap')]
    note = _limit_note(series)
    _limits(series, 'Largest payload that worked \u2014 ' + what,
            'Bar: sizes that worked. Cross: the first size that did not, and how. Log scale.', args.out)
    _panels(series, 'Wall time by payload size \u2014 ' + what,
            'Seconds, log scale on both axes. A short vertical stroke is the range over repeated runs.',
            's', lambda c: c['secs'], True, 'time.svg', args.out,
            [(cross, 'on the plot: timed out after that long; above it: crashed or failed')] + swap,
            hollow_swap=not args.no_swap, note=note)
    _panels(series, 'Peak memory by payload size \u2014 ' + what,
            'Peak resident memory of king plus serf, above freshly booted ships, divided by the payload. 4\u00d7 means four copies\u2019 worth. Sizes from 64M.',
            'x', None, False, 'memory.svg', args.out,
            [(cross, 'did not work')] + swap, hollow_swap=not args.no_swap, minsize=64 * MB)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    r = sub.add_parser('run')
    r.add_argument('--bin', required=True, help='urbit binary')
    r.add_argument('--pill', required=True, help='brass pill')
    r.add_argument('--label', required=True, help='name for this configuration, e.g. develop-32')
    r.add_argument('--out', help='results file (default results/<label>.jsonl)')
    r.add_argument('--work', default='/tmp/latom-work', help='scratch directory for piers')
    r.add_argument('--only', help='comma-separated scenarios')
    r.add_argument('--skip', help='comma-separated scenarios')
    r.add_argument('--sizes', help='sizes for every scenario, e.g. "1M 16M"')
    r.add_argument('--min-size', type=size_of, default=0)
    r.add_argument('--max-size', type=size_of, default=GB)
    r.add_argument('--timeout-base', type=float, default=120)
    r.add_argument('--timeout-per-mb', type=float, default=1.5)
    r.add_argument('--timeout-max', type=float, default=900)
    r.add_argument('--max-rss', type=float,
                   help='megabytes a king or serf may grow by during a test; more is result "over"')
    r.add_argument('--max-log', type=float,
                   help='megabytes the event log may grow by during a test; more is result "over"')
    r.add_argument('--other-bin', help='urbit binary of the other word size, for migrate')
    r.add_argument('--pier-base',
                   help='directory of stopped piers (zod, nec) to copy instead of booting from the pill')
    r.add_argument('--boot-timeout', type=float, default=300,
                   help='seconds a ship has to boot: more with --urbit-arg=--arvo')
    r.add_argument('--urbit-arg', action='append', default=[], help='extra argument for urbit, repeatable')
    r.add_argument('--keep', action='store_true', help='keep the piers afterwards')
    r.add_argument('--fresh', action='store_true',
                   help='boot fresh ships for every size, not once per scenario: slower, but a size\'s '
                        'memory peak then owes nothing to the sizes before it')
    p = sub.add_parser('report')
    p.add_argument('files', nargs='+')
    g = sub.add_parser('plot', help='write limits.svg, time.svg and memory.svg')
    g.add_argument('--series', action='append', required=True, metavar='NAME=FILE[,FILE...]',
                   help='one line per series, up to 4; rows from several files are pooled')
    g.add_argument('--title', required=True, help='what is being compared, for the chart titles')
    g.add_argument('--out', required=True, help='directory for the svg files')
    g.add_argument('--no-swap', action='store_true',
                   help='the machine did not swap: draw 2G and up as ordinary points')
    sub.add_parser('list')
    args = ap.parse_args()
    if args.cmd == 'list':
        for k, v in SCENARIOS.items():
            print('%-18s %-45s %s' % (k, v[4], v[3]))
    elif args.cmd == 'report':
        report(args)
    elif args.cmd == 'plot':
        plot(args)
    else:
        args.bin = os.path.abspath(args.bin)
        args.pill = os.path.abspath(args.pill)
        args.out = args.out or os.path.join(HERE, 'results', args.label + '.jsonl')
        sys.exit(1 if run(args) else 0)


if __name__ == '__main__':
    main()
