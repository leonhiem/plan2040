"""
tests/pc/p9client.py: what the PC-side tests share (2026-12-04)

- p9pc():  tools/p9pc loaded as a module (its framing and its 9P server),
           without leaving a __pycache__ in tools/;
- Client:  a small 9P client on a Unix socket, as Linux's kernel client
           talks to p9pc (version, attach, walk, open, read, write, ...);
- Checks:  "ok"/"FAIL" lines and the exit code.
"""
import importlib.machinery
import importlib.util
import os
import socket
import struct
import sys

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
P9PC = os.path.join(ROOT, "tools", "p9pc")

# Every test gets a fresh folder for the PC's files (never the real
# ~/plan2040-pc) and a small allow-list, in the build folder it's given.
import tempfile
BUILD = sys.argv[1] if len(sys.argv) > 1 else "build"
os.makedirs(BUILD, exist_ok=True)
if "P9PC_FILES" not in os.environ:
    os.environ["P9PC_FILES"] = tempfile.mkdtemp(prefix="files-", dir=BUILD)
if "P9PC_ALLOW" not in os.environ:
    os.environ["P9PC_ALLOW"] = os.path.join(BUILD, "allow")
    with open(os.environ["P9PC_ALLOW"], "w") as f:
        f.write("date\necho\nsleep\nwc\ngrep\ntail\n")


def p9pc():
    loader = importlib.machinery.SourceFileLoader("p9pc", P9PC)
    spec = importlib.util.spec_from_loader("p9pc", loader)
    mod = importlib.util.module_from_spec(spec)
    loader.exec_module(mod)
    return mod


def s(text):
    b = text.encode()
    return struct.pack("<H", len(b)) + b


def msg(t, tag, body):
    return struct.pack("<IBH", 7 + len(body), t, tag) + body


def err(body):
    n = struct.unpack_from("<H", body)[0]
    return body[2:2 + n].decode()


class Client:
    """9P over a Unix socket; each call sends one request and returns
    (type, body) of its reply. Rerror is 107."""

    def __init__(self, path, timeout=5):
        self.c = socket.socket(socket.AF_UNIX)
        self.c.connect(path)
        self.c.settimeout(timeout)
        self.buf = b""
        self.nextfid = 10

    def send(self, data):
        self.c.sendall(data)

    def recv(self):
        while True:
            if len(self.buf) >= 4:
                n = struct.unpack_from("<I", self.buf)[0]
                if len(self.buf) >= n:
                    m, self.buf = self.buf[:n], self.buf[n:]
                    return m[4], m[7:]
            d = self.c.recv(65536)
            if not d:
                return None, None
            self.buf += d

    def ask(self, t, tag, body):
        self.send(msg(t, tag, body))
        return self.recv()

    def start(self, msize=8192, uname="leon"):
        t, b = self.ask(100, 0xFFFF, struct.pack("<I", msize) + s("9P2000"))
        msize = struct.unpack_from("<I", b)[0] if t == 101 else 0
        self.ask(104, 1, struct.pack("<II", 0, 0xFFFFFFFF) + s(uname) + s(""))
        return msize

    def walk(self, *names):
        self.nextfid += 1
        f = self.nextfid
        t, b = self.ask(110, 2, struct.pack("<IIH", 0, f, len(names)) + b"".join(s(n) for n in names))
        return f, t, b

    def cat(self, *names):
        """The whole file; (data, "") or (None, why)."""
        f, t, b = self.walk(*names)
        if t == 107:
            return None, err(b)
        if struct.unpack_from("<H", b)[0] != len(names):
            return None, "short walk"
        t, b = self.ask(112, 3, struct.pack("<IB", f, 0))
        if t == 107:
            return None, err(b)
        out = b""
        while True:
            t, b = self.ask(116, 4, struct.pack("<IQI", f, len(out), 1024))
            if t == 107:
                self.ask(120, 5, struct.pack("<I", f))
                return None, err(b)
            n = struct.unpack_from("<I", b)[0]
            if n == 0:
                break
            out += b[4:4 + n]
        self.ask(120, 5, struct.pack("<I", f))
        return out, ""

    def close(self):
        self.c.close()


class Checks:
    def __init__(self):
        self.ok = True

    def __call__(self, cond, what):
        print(("ok    " if cond else "FAIL  ") + what)
        self.ok = self.ok and bool(cond)

    def done(self):
        sys.exit(0 if self.ok else 1)


# ── starting the pieces ──────────────────────────────────────────────────

import subprocess
import threading
import time
import tty


class Rig:
    """Pseudo-terminals as the board's ports, tools/p9pc on the USB one,
    the fake board (fakeboard) with its actions, and optionally a fake
    beta on the UART one (p9pc's own 9P server, named beta)."""

    def __init__(self, build, beta=False):
        self.build = build
        self.usb_board, self.usb_pc = os.openpty()      # board side, PC side
        self.eia_board, self.eia_beta = os.openpty() if beta else (-1, -1)
        self.sock = os.path.join(build, "rig.sock")
        self.pc = None
        self.board = None
        self.beta_requests = 0          # how many 9P requests beta answered
        if beta:
            tty.setraw(self.eia_beta)
            self.beta = p9pc().Server(name="beta")
            threading.Thread(target=self._beta, daemon=True).start()

    def _beta(self):
        mod = p9pc()
        buf = bytearray()
        while True:
            try:
                data = os.read(self.eia_beta, 4096)
            except OSError:
                return
            for b in data:
                if b:
                    buf.append(b)
                    continue
                if not buf:
                    continue
                m = mod.unframe(bytes(buf))
                buf.clear()
                if m and m[4] & 1 == 0:
                    self.beta_requests += 1
                    os.write(self.eia_beta, mod.frame(self.beta.handle(m)))

    def start_pc(self):
        self.pc = subprocess.Popen([sys.executable, "-I", P9PC, os.ttyname(self.usb_pc), self.sock],
                                   stderr=subprocess.PIPE, text=True)
        for _ in range(50):
            if os.path.exists(self.sock):
                break
            time.sleep(0.1)
        time.sleep(0.3)

    def start_board(self, seconds, *actions):
        fds = (self.usb_board,) + ((self.eia_board,) if self.eia_board >= 0 else ())
        self.board = subprocess.Popen([os.path.join(self.build, "fakeboard"), str(seconds),
                                       str(self.usb_board), str(self.eia_board)] + list(actions),
                                      pass_fds=fds, stdout=subprocess.PIPE, text=True)

    def board_output(self):
        """The board's result lines, as {action: result}, once it has ended."""
        out = self.board.communicate(timeout=60)[0]
        res = {}
        for line in out.splitlines():
            if " -> " in line:
                k, v = line.split(" -> ", 1)
                res[k] = res.get(k, "") + v
            elif res:
                last = list(res)[-1]
                res[last] += "\n" + line
        return res

    def stop(self):
        said = ""
        if self.pc:
            self.pc.terminate()
            said = self.pc.communicate()[1]
        if self.board and self.board.poll() is None:
            self.board.terminate()
        return said
