#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
"""The download service (g_vg_download_net.c) on a real socket: files, ranges,
limits, map change in the middle, bad visitors. argv: service program, library."""
import hashlib, os, random, re, select, signal, socket, subprocess, sys, tempfile, threading, time

PROG, LIB = sys.argv[1:3]
SLOW = int(os.environ.get('VG_TEST_SLOW', '1'))   # sanitizers: more patience
bad = n = 0


def ck(name, ok, info=''):
    global bad, n
    n += 1
    bad += not ok
    if not ok:
        print('BAD', name, info, flush=True)


def port():
    s = socket.socket()
    s.bind(('127.0.0.1', 0))
    p = s.getsockname()[1]
    s.close()
    return p


class Service:
    def __init__(self, files, rate=0, rclient=0, mx=64, ip=200):
        self.port = port()
        args = [PROG, LIB, str(self.port), str(rate), str(rclient), str(mx), str(ip)]
        for f in files:
            args += list(f)
        self.p = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        self.hello = self.p.stdout.readline().strip()
        time.sleep(.25)

    def say(self, c):
        self.p.stdin.write(c + '\n')
        self.p.stdin.flush()
        return self.p.stdout.readline().strip()

    def stats(self):
        time.sleep(.2)
        return {k: int(v) for k, v in re.findall(r'(\w+)=(\d+)', self.say('stats'))}

    def end(self):
        self.p.stdin.write('quit\n')
        self.p.stdin.flush()
        return self.p.wait(20)


def ask(p, req, wait=20, slow=0):
    s = socket.create_connection(('127.0.0.1', p), wait)
    s.settimeout(wait)
    s.sendall(req if isinstance(req, bytes) else req.encode())
    out = []
    try:
        while True:
            b = s.recv(65536)
            if not b:
                break
            out.append(b)
            if slow:
                time.sleep(slow)
    except OSError:
        pass
    s.close()
    head, _, body = b''.join(out).partition(b'\r\n\r\n')
    m = re.match(rb'HTTP/1.1 (\d+) ', head)
    return int(m[1]) if m else 0, head.decode('latin1'), body


def get(p, name, extra='', **k):
    return ask(p, f'GET /vgdl/{name} HTTP/1.1\r\nHost: x\r\n{extra}\r\n', **k)


tmp = tempfile.TemporaryDirectory()
T = tmp.name + '/'
rnd = random.Random(7)


def pk(name, size):
    d = b'PK\x03\x04' + rnd.randbytes(size - 4)
    open(T + name, 'wb').write(d)
    return d


small = pk('small.pk3', 100003)
big = pk('big.pk3', 16 * 1024 * 1024 + 11)
open(T + 'fake.pk3', 'w').write('root:x:0:0: not a pk3')
open(T + 'empty.pk3', 'w').close()
os.symlink(T + 'small.pk3', T + 'link.pk3')
os.symlink('/etc/passwd', T + 'evil.pk3')
os.mkdir(T + 'dir.pk3')
os.mkfifo(T + 'fifo.pk3')
open(T + 'server.cfg', 'w').write('set rconpassword secret')

# --- what is offered -------------------------------------------------------
F = [('etmain/small.pk3', T + 'small.pk3'), ('etmain/big.pk3', T + 'big.pk3'), ('etmain/link.pk3', T + 'link.pk3')]
B = [('etmain/' + x, T + x) for x in ('fake.pk3', 'evil.pk3', 'empty.pk3', 'dir.pk3', 'fifo.pk3', 'none.pk3')] + \
    [('etmain/pak0.pk3', T + 'small.pk3'), ('vanguard/server.cfg', T + 'server.cfg')]
s = Service(F + B)
ck('only real pk3s are offered', 'offered=3 bad=etmain/fake.pk3' in s.hello, s.hello)
P = s.port
c, h, b = get(P, 'etmain/small.pk3')
ck('whole file', c == 200 and b == small and f'Content-Length: {len(small)}' in h, h)
ck('a link to a pk3', get(P, 'etmain/link.pk3')[2] == small)
ck('big file', get(P, 'etmain/big.pk3')[2] == big)
c, h, b = ask(P, 'HEAD /vgdl/etmain/big.pk3 HTTP/1.1\r\n\r\n')
ck('HEAD', c == 200 and not b and f'Content-Length: {len(big)}' in h, h)
c, h, b = get(P, 'etmain/big.pk3', 'Range: bytes=1000-1999\r\n')
ck('range', c == 206 and b == big[1000:2000] and f'Content-Range: bytes 1000-1999/{len(big)}' in h, h)
ck('range to the end', get(P, 'etmain/big.pk3', 'Range: bytes=15000000-\r\n')[2] == big[15000000:])
ck('range behind the end', get(P, 'etmain/small.pk3', 'Range: bytes=100003-\r\n')[0] == 416)
c, h, b = ask(P, 'GET / HTTP/1.1\r\n\r\n')
ck('the page to test with', c == 200 and b'can be reached' in b and b'pk3' not in b, b)
for x in ('etmain/fake.pk3', 'etmain/evil.pk3', 'etmain/pak0.pk3', 'vanguard/server.cfg', '../server.cfg', 'etmain/../server.cfg',
          'etmain/%2e%2e/server.cfg', 'etmain/', 'etmain', 'etmain/none.pk3', 'etmain/SMALL.pk3', '/etc/passwd', 'etmain//small.pk3',
          'etmain/small.pk3/', 'etmain/small.pk3?x', 'etmain/.hidden.pk3', 'etmain\\small.pk3'):
    c, h, b = get(P, x)
    ck('refused ' + x, c == 404 and not b and T not in h, (c, h))
ck('no upload', ask(P, 'PUT /etmain/x.pk3 HTTP/1.1\r\nContent-Length: 4\r\n\r\nPK\x03\x04')[0] == 405 and ask(P, 'POST / HTTP/1.1\r\n\r\n')[0] == 405)
ck('too long', ask(P, 'GET /' + 'a' * 5000)[0] in (0, 431) and ask(P, 'GET / HTTP/1.1\r\nX: ' + 'a' * 5000)[0] in (0, 431))
ck('rubbish', ask(P, os.urandom(300) + b'\r\n\r\n')[0] in (0, 400, 405))
# request in single bytes
q = socket.create_connection(('127.0.0.1', P))
for ch in 'GET /vgdl/etmain/small.pk3 HTTP/1.1\r\n\r\n':
    q.sendall(ch.encode())
    time.sleep(.001)
q.settimeout(5)
ck('request byte by byte', q.recv(12) == b'HTTP/1.1 200')
q.close()
st = s.stats()
ck('counted', st['files'] == 3 and st['done'] >= 4, st)
ck('log', 'big.pk3, 16.0 MB' in s.say('log'))

# --- a new list: what runs goes on, the rest is gone ----------------------
s.say('limits 8000 0 64 200')
res = {}
t = threading.Thread(target=lambda: res.update(a=get(P, 'etmain/big.pk3', wait=60)))
t.start()
time.sleep(.6)
ck('new list', s.say(f'offer etmain/small.pk3 {T}small.pk3') == 'offered=1 bad=')
time.sleep(.3)
ck('gone', get(P, 'etmain/big.pk3')[0] == 404 and get(P, 'etmain/small.pk3')[2] == small)
t.join()
ck('running one ends well', res['a'][2] == big)
ck('ends clean', s.end() == 0)

# --- map changes in the middle, eight downloads ---------------------------
s = Service(F, rate=14000)
P = s.port
res = {}


def one(i):
    res[i] = get(P, 'etmain/big.pk3', wait=60, slow=.002 if i % 2 else 0)


ts = [threading.Thread(target=one, args=(i,)) for i in range(8)]
[t.start() for t in ts]
time.sleep(.5)
early = socket.create_connection(('127.0.0.1', P))      # connected, asks only after the change
early.settimeout(20)
time.sleep(.3)
for ms in (1500, 10, 700, 300):
    r = s.say(f'swap {ms}')
    ck('taken over', 'started left=1 seen=1' in r, r)
    time.sleep(.5)
early.sendall(b'GET /vgdl/etmain/small.pk3 HTTP/1.1\r\n\r\n')
ck('who had not asked yet', early.recv(12) == b'HTTP/1.1 200')
early.close()
# calls while there is no library: the caller waits, he is not turned away
late = {}
s.p.stdin.write('swap 1500\n')
s.p.stdin.flush()
time.sleep(.6)
t = threading.Thread(target=lambda: late.update(a=get(P, 'etmain/small.pk3')))
t.start()
s.p.stdout.readline()
t.join()
ck('call during the change', late['a'][2] == small)
[t.join() for t in ts]
ck('all eight over five changes', all(r[2] == big for r in res.values()), [len(r[2]) for r in res.values()])
fds = len(os.listdir(f'/proc/{s.p.pid}/fd'))
ck('switched off in between', s.say('off') == 'dropped 1 seen=0 suspended=1 again=0')
s.p.stdout.readline()
time.sleep(.3)
ck('no handle left behind', len(os.listdir(f'/proc/{s.p.pid}/fd')) <= fds, os.listdir(f'/proc/{s.p.pid}/fd'))
ck('works again', get(P, 'etmain/small.pk3')[2] == small)
ck('ends clean', s.end() == 0)

# --- limits ----------------------------------------------------------------
s = Service(F, rate=4096)
P = s.port
t0 = time.time()
res = {}
ts = [threading.Thread(target=one, args=(i,)) for i in range(4)]


def part(i):
    a = time.time()
    r = get(P, 'etmain/big.pk3', f'Range: bytes=0-{2 * 1048576 - 1}\r\n')
    res[i] = (len(r[2]), time.time() - a)


ts = [threading.Thread(target=part, args=(i,)) for i in range(4)]
[t.start() for t in ts]
[t.join() for t in ts]
el = time.time() - t0
ck('8 MB at 4 MB/s together', 1.6 < el < 2.6 * SLOW, el)
ck('shared fairly', min(r[1] for r in res.values()) > max(r[1] for r in res.values()) * .7, res)
s.say('limits 0 1024 64 200')
time.sleep(.2)
t0 = time.time()
part(0)
ck('one at 1 MB/s', 1.6 < time.time() - t0 < 2.6 * SLOW, time.time() - t0)
s.say('limits 6000 0 2 200')
time.sleep(.2)
order = []


def third(i):
    r = get(P, 'etmain/big.pk3', wait=60)
    order.append((i, r[2] == big))


ts = []
for i in range(5):
    ts.append(threading.Thread(target=third, args=(i,)))
    ts[-1].start()
    time.sleep(.15)
time.sleep(.3)
ck('two run, three wait', s.stats()['running'] == 5 and get(P, 'nothing/x.pk3')[0] == 404)
gone = socket.create_connection(('127.0.0.1', P))
gone.sendall(b'GET /vgdl/etmain/big.pk3 HTTP/1.1\r\n\r\n')
time.sleep(.2)
gone.close()
ck('who waits survives a map change', 'left=1' in s.say('swap 300'))
time.sleep(.3)
st = s.stats()
ck('who left does not wait any more', st['running'] == 5, st)
[t.join() for t in ts]
ck('all get it, first come first served', len(order) == 5 and all(o for _, o in order) and [i for i, _ in order][-1] == 4, order)
s.say('limits 6000 0 64 1')
time.sleep(.2)
order.clear()
ts = [threading.Thread(target=third, args=(i,)) for i in range(2)]
[t.start() for t in ts]
[t.join() for t in ts]
ck('one after the other for one address', len(order) == 2 and all(o for _, o in order))
s.say('limits 0 0 64 64')
hold = [socket.create_connection(('127.0.0.1', P)) for _ in range(64)]
time.sleep(.3)
x = socket.create_connection(('127.0.0.1', P))
x.settimeout(3)
try:
    r = x.recv(1)
except OSError:
    r = b''
ck('65th connection of one address', r == b'')
[h.close() for h in hold]

# --- unfriendly visitors ---------------------------------------------------
s.say('limits 0 0 64 128')
time.sleep(.3)
fl = []                                                 # say nothing, from many addresses
for i in range(250):
    q = socket.socket()
    q.bind(('127.0.%d.2' % (i // 50 + 1), 0))
    q.connect(('127.0.0.1', P))
    fl.append(q)
ck('silent crowd does not lock the others out', get(P, 'etmain/small.pk3')[2] == small)
t0 = time.time()
drip = socket.create_connection(('127.0.0.1', P))
drip.settimeout(.5)
gone = None
while time.time() - t0 < 14:
    try:
        drip.sendall(b'G' if time.time() - t0 < 1 else b'x')
        if drip.recv(1) == b'':
            gone = time.time() - t0
            break
    except TimeoutError:
        continue
    except OSError:
        gone = time.time() - t0
        break
ck('dripping request is cut off', gone and gone < 13, gone)
[f.close() for f in fl]


def flood(stop):
    while time.time() < stop:
        try:
            q = socket.create_connection(('127.0.0.1', P), 2)
            q.sendall(rnd.choice([b'', b'GET ', b'GET /vgdl/etmain/big.pk3 HTTP/1.1\r\n\r\n', b'\0' * 100]))
            if rnd.random() < .5:
                q.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, b'\1\0\0\0\0\0\0\0')
            q.close()
        except OSError:
            pass


ts = [threading.Thread(target=flood, args=(time.time() + 3,)) for _ in range(8)]
[t.start() for t in ts]
ok = sum(get(P, 'etmain/big.pk3', wait=30)[2] == big for _ in range(3))
[t.join() for t in ts]
ck('downloads during a flood', ok == 3, ok)
time.sleep(.5)
st = s.stats()
ck('nothing hangs around', st['running'] == 0, st)
nfd = len(os.listdir(f'/proc/{s.p.pid}/fd'))
ck('handles closed', nfd < 25, nfd)
cpu = lambda: sum(map(int, open(f'/proc/{s.p.pid}/stat').read().rsplit(')')[-1].split()[11:13]))
a = cpu()
time.sleep(1)
ck('idle is idle', cpu() - a <= 3, cpu() - a)
ck('ends clean', s.end() == 0)
print(f'vg_download service: {n} checks, {bad} bad')
sys.exit(bad > 0)
