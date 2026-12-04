"""
tests/pc/framecheck.py: p9pc's framing (Python) against the boards' (C,
9p/frame.cpp), both ways: the same frame for the same message, and each
side reads the other's. COBS's edge cases (zero bytes, runs of 254 and
255), random messages up to 4 KB, and a broken CRC caught on both sides.

    python3 framecheck.py <build dir>     (make check does it)
"""
import os
import random
import subprocess
import sys
from p9client import p9pc, Checks

p = p9pc()
check = Checks()
fr = subprocess.Popen([os.path.join(sys.argv[1], "framecheck")], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)


def ask(line):
    fr.stdin.write(line + "\n")
    fr.stdin.flush()
    return fr.stdout.readline().strip()


check(p.crc16(b"123456789") == 0x29B1, "CRC-16/CCITT-FALSE check value 0x29B1")
random.seed(1)
cases = [b"\x00" * 7, b"\x01" * 254, b"\x01" * 253, b"\x01" * 255, b"\x01" * 600, bytes(range(256)) * 4]
cases += [bytes(random.choice([0, random.randrange(256)]) for _ in range(random.randrange(7, 4120))) for _ in range(200)]
same = reads_py = reads_c = 0
for m in cases:
    cf = ask("E " + m.hex())
    same += cf == p.frame(m).hex()
    reads_c += ask("D " + p.frame(m).hex()) == m.hex()
    reads_py += p.unframe(bytes.fromhex(cf)[1:-1]) == m
n = len(cases)
check(same == n, "the same frame from both sides: %d of %d" % (same, n))
check(reads_c == n, "the board reads p9pc's frames: %d of %d" % (reads_c, n))
check(reads_py == n, "p9pc reads the board's frames: %d of %d" % (reads_py, n))
f = bytearray(p.frame(b"hello world"))
f[3] ^= 1
check(p.unframe(bytes(f)[1:-1]) is None and ask("D " + bytes(f).hex()) == "BAD", "a broken CRC: caught by both")
check.done()
