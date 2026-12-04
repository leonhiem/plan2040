"""
tests/pc/hops.py: hops (2026-12-04): Linux reads beta's files through the
fake board alpha (/n/beta/...), alpha's server asking beta itself (a wait
inside a wait, the real link loop); beta is p9pc's own 9P server, named
beta, on the UART. Also: no hop straight back (a loop), the import's own
name isn't a hop, a file made on beta through alpha, two requests in
flight at once.

    python3 hops.py <build dir>     (make check does it)
"""
import os
import struct
import sys
import time
from p9client import Rig, Client, s, msg, Checks

check = Checks()
rig = Rig(sys.argv[1], beta=True)
rig.start_pc()
rig.start_board(5, "serve-usb", "serve-eia", "import-eia", "import-usb")
time.sleep(1.5)
c = Client(rig.sock)
c.start()
o, e = c.cat("dev", "sysname")
check(o == b"alpha\n", "alpha's own sysname")
t0 = time.time()
o, e = c.cat("n", "beta", "dev", "sysname")
check(o == b"beta\n", "a hop: /n/beta/dev/sysname through alpha: %r %s (%.0f ms)" % (o, e, (time.time() - t0) * 1000))
o, e = c.cat("n", "beta", "dev", "sysstat")
check(o and o.startswith(b"jobs "), "a hop: beta's sysstat")
o, e = c.cat("n", "pc", "dev", "sysname")
check(o is None and "back over the link" in e, "straight back refused: %s" % e)
f, t, b = c.walk("n", "pc")
t, b = c.ask(124, 20, struct.pack("<I", f))
check(t == 125, "the details of /n/pc itself (ls /n): answered")
f, t, b = c.walk("n", "beta", "files")
t, b = c.ask(124, 21, struct.pack("<I", f))
mode = struct.unpack_from("<I", b, 2 + 2 + 2 + 4 + 13)[0] if t == 125 else 0
check(t == 125 and mode & 0o777 == 0o775, "/n/beta/files through alpha: mode %o" % (mode & 0o777))
t, b = c.ask(114, 22, struct.pack("<I", f) + s("viaalpha") + struct.pack("<IB", 0o664, 1))
check(t == 115, "create /n/beta/files/viaalpha through alpha")
t, b = c.ask(118, 23, struct.pack("<IQI", f, 0, 11) + b"hello beta\n")
check(t == 119, "write it")
c.ask(120, 24, struct.pack("<I", f))
o, e = c.cat("n", "beta", "files", "viaalpha")
check(o == b"hello beta\n", "read it back through alpha")
check(open(os.path.join(os.environ["P9PC_FILES"], "viaalpha")).read() == "hello beta\n", "it is on beta")
f, t, b = c.walk("n", "beta")
c.ask(112, 25, struct.pack("<IB", f, 0))
t, b = c.ask(116, 26, struct.pack("<IQI", f, 0, 1024))
check(t == 117 and struct.unpack_from("<I", b)[0] > 0 and b"files" in b, "ls /n/beta through alpha")
# A big directory through the hop, as `ls` does it: list it, then the
# details of every entry. Beta should answer a handful of listings, not
# one per entry (found on the boards 2026-12-04: 1.9 s for beta's /dev).
for i in range(25):
    with open(os.path.join(os.environ["P9PC_FILES"], "f%02d" % i), "w") as fh:
        fh.write("x" * i)
time.sleep(0.6)       # made behind alpha's back: its kept listings (500 ms) must age
before = rig.beta_requests
t0 = time.time()
f, t, b = c.walk("n", "beta", "files")
c.ask(112, 30, struct.pack("<IB", f, 0))
listing, off = b"", 0
while True:
    t, b = c.ask(116, 31, struct.pack("<IQI", f, off, 1024))
    n = struct.unpack_from("<I", b)[0] if t == 117 else 0
    if n == 0:
        break
    listing += b[4:4 + n]
    off += n
names = []
while listing:
    n = struct.unpack_from("<H", listing)[0] + 2
    d, listing = listing[:n], listing[n:]
    nl = struct.unpack_from("<H", d, 41)[0]
    names.append(d[43:43 + nl].decode())
stats = 0
for name in names:
    g, t, b = c.walk("n", "beta", "files", name)
    t, b = c.ask(124, 32, struct.pack("<I", g))
    stats += t == 125
    c.ask(120, 33, struct.pack("<I", g))
asked = rig.beta_requests - before
print("      ls -l of /n/beta/files (%d entries) through alpha: %d requests to beta, %.0f ms" %
      (len(names), asked, (time.time() - t0) * 1000))
check(len(names) >= 25 and stats == len(names), "ls -l of a 25-file directory through alpha: all listed and described")
check(asked < 4 * len(names), "beta asked %d times for %d entries (not a listing per entry)" % (asked, len(names)))
c.send(msg(110, 27, struct.pack("<IIH", 0, 60, 4) + s("n") + s("beta") + s("dev") + s("sysname")) +
       msg(110, 28, struct.pack("<IIH", 0, 61, 2) + s("dev") + s("sysname")))
r1, r2 = c.recv(), c.recv()
check(r1[0] == 111 and r2[0] == 111, "two requests in flight, one a hop: both answered")
c.close()
r = rig.board_output()
rig.stop()
check(r.get("dropped") == "eia 0 usb 0", "nothing dropped: %s" % r.get("dropped"))
check.done()
