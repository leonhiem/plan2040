"""
tests/pc/mount.py: Linux mounting a board (step 4): a 9P client on
p9pc's socket, as Linux's kernel client, through p9pc and the USB link
to the fake board's real link loop and server.

    python3 mount.py <build dir>     (make check does it)
"""
import struct
import sys
import time
from p9client import Rig, Client, s, msg, err, Checks

check = Checks()
rig = Rig(sys.argv[1])
rig.start_pc()
rig.start_board(3, "serve-usb")
time.sleep(0.5)
c = Client(rig.sock)
check(c.start(8192) == 4120, "version 8192 -> msize 4120 (Linux wants at least 4096)")
f, t, b = c.walk("dev", "sysname")
t, b = c.ask(112, 3, struct.pack("<IB", f, 0))
check(t == 113 and struct.unpack_from("<I", b, 13)[0] == 1024, "open: iounit 1024")
t, b = c.ask(116, 4, struct.pack("<IQI", f, 0, 4096))
n = struct.unpack_from("<I", b)[0]
check(t == 117 and b[4:4 + n] == b"alpha\n", "read 4096 -> 'alpha'")
c.send(msg(110, 5, struct.pack("<IIH", 0, 30, 1) + s("fram")) + msg(110, 6, struct.pack("<IIH", 0, 31, 2) + s("dev") + s("lamp")))
r1, r2 = c.recv(), c.recv()
check(r1[0] == 111 and r2[0] == 111, "two requests in flight, as Linux sends them: both answered")
c.ask(112, 7, struct.pack("<IB", 30, 0))
t, b = c.ask(116, 8, struct.pack("<IQI", 30, 0, 4096))
n = struct.unpack_from("<I", b)[0]
check(t == 117 and 0 < n <= 1024 and b"boot" in b, "ls /fram: %d bytes (at most 1024), has boot" % n)
c.ask(112, 9, struct.pack("<IB", 31, 1 | 0x10))
t, b = c.ask(118, 10, struct.pack("<IQI", 31, 0, 3) + b"on\n")
check(t == 119, "echo on > /dev/lamp")
o, e = c.cat("dev", "lamp")
check(o == b"on\n", "and it is on: %r" % o)
f, t, b = c.walk("fram")
t, b = c.ask(114, 11, struct.pack("<I", f) + s("big") + struct.pack("<IB", 0o664, 1))
check(t == 115, "create /fram/big")
t, b = c.ask(118, 12, struct.pack("<IQI", f, 0, 3000) + b"x" * 3000)
check(t == 107 and err(b) == "too big (files are at most 1 KB)", "a 3000-byte write: refused in words")
f, t, b = c.walk("nope")
check(t == 107 and err(b) == "file does not exist", "a name that isn't there: Plan 9's exact words")
c.send(struct.pack("<IBH", 9000, 118, 13) + b"y" * 20)
check(c.recv()[0] is None, "a 9000-byte message: p9pc closes the connection")
c.close()
said = rig.stop()
check("the board says: too big" in said and "file does not exist" not in said,
      "p9pc's log: the board's words, but not 'file does not exist'")
check.done()
