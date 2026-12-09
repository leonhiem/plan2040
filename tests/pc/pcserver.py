"""
tests/pc/pcserver.py: p9pc's own 9P server (/n/pc on a board), called
directly, as a board's client would use it: sysname, sysstat, listings,
/proc and its rules (the allow-list, no shell, 5 s), and files under
P9PC_FILES (never outside it).

    python3 pcserver.py <build dir>     (make check does it)
"""
import os
import struct
import time
from p9client import p9pc, s, err, Checks

p = p9pc()
srv = p.Server()
check = Checks()
FILES = os.environ["P9PC_FILES"]


def ask(t, body, tag=1):
    r = srv.handle(struct.pack("<IBH", 7 + len(body), t, tag) + body)
    return r[4], r[7:]


nextfid = [10]


def walk(*names):
    nextfid[0] += 1
    t, b = ask(110, struct.pack("<IIH", 0, nextfid[0], len(names)) + b"".join(s(n) for n in names))
    return nextfid[0], t, b


def readall(f, count=1024):
    out = b""
    while True:
        t, b = ask(116, struct.pack("<IQI", f, len(out), count))
        if t != 117:
            return None, err(b)
        n = struct.unpack_from("<I", b)[0]
        if n == 0:
            return out, ""
        out += b[4:4 + n]


def cat(*names):
    f, t, b = walk(*names)
    if t != 111 or struct.unpack_from("<H", b)[0] != len(names):
        return None, err(b) if t == 107 else "short walk"
    t, b = ask(112, struct.pack("<IB", f, 0))
    if t != 113:
        return None, err(b)
    out, e = readall(f)
    ask(120, struct.pack("<I", f))
    return out, e


def write(data, *names, create=None):
    f, t, b = walk(*names)
    if create:
        t, b = ask(114, struct.pack("<I", f) + s(create) + struct.pack("<IB", 0o664, 1))
    else:
        t, b = ask(112, struct.pack("<IB", f, 1 | 0x10))
    if t not in (113, 115):
        return err(b)
    t, b = ask(118, struct.pack("<IQI", f, 0, len(data)) + data)
    ask(120, struct.pack("<I", f))
    return "ok" if t == 119 else err(b)


def cpu(line, wait=8):
    o, e = cat("proc", "clone")
    jid = o.decode().strip()
    w = write(("run " + line + "\n").encode(), "proc", jid, "ctl")
    if w != "ok":
        return "ctl: " + w, None
    st = b""
    for _ in range(wait * 20):
        st, e = cat("proc", jid, "status")
        if st != b"starting\n":
            break
        time.sleep(0.05)
    out, e = cat("proc", jid, "out")
    write(b"kill\n", "proc", jid, "ctl")
    return st.decode().strip(), out


t, b = ask(100, struct.pack("<I", 1048) + s("9P2000"), 0xFFFF)
check(t == 101 and struct.unpack_from("<I", b)[0] == 1048, "version: msize 1048, as a board asks")
t, b = ask(104, struct.pack("<II", 0, 0xFFFFFFFF) + s("alpha") + s(""))
check(t == 105, "attach")
o, e = cat("dev", "sysname")
check(o == b"pc\n", "dev/sysname: pc")
o, e = cat("dev", "sysstat")
check(o and o.startswith(b"jobs 0 20\nuptime ") and b"\nload " in o and b"\nfiles " in o, "dev/sysstat: jobs, uptime, load, files")
f, t, b = walk()
ask(112, struct.pack("<IB", f, 0))
o, e = readall(f, 100)
names = []
while o:
    n = struct.unpack_from("<H", o)[0] + 2
    d, o = o[:n], o[n:]
    nl = struct.unpack_from("<H", d, 41)[0]
    names.append(d[43:43 + nl].decode())
check(names == ["dev", "proc", "files"], "ls /, 100 bytes a read: %s" % names)
f, t, b = walk("nope")
check(t == 107 and err(b) == "file does not exist", "a name that isn't there: Plan 9's exact words")
f, t, b = walk("files", "..", "..", "etc")
check(t == 107 or struct.unpack_from("<H", b)[0] < 4, "no way out of files/ with ..")
st, out = cpu("date")
check(st == "done" and out and b"20" in out, "cpu pc date: %s %r" % (st, out))
st, out = cpu("echo hello there | wc -w")
check(st == "done" and out.strip() == b"2", "a pipeline, echo hello there | wc -w: %r" % out)
st, out = cpu("ls")
check(st.startswith("ctl: ls: not allowed on the PC"), "not on the list: %s" % st)
st, out = cpu("echo hi; ls")
check("isn't allowed on the PC" in st, "a ';': %s" % st)
st, out = cpu("echo $HOME")
check("isn't allowed" in st, "a '$': %s" % st)
st, out = cpu("/bin/date")
check("not allowed" in st, "a path as the command: %s" % st)
st, out = cpu("sleep 10")
check(st.startswith("failed: still running after 5 s"), "too long: %s" % st)
st, out = cpu("date &")
check("background" in st, "&: %s" % st)
with open(os.path.join(FILES, "many"), "w") as f:            # grep, as for the Bible (2026-12-09)
    f.writelines("joh %d:1 line number %d of the text\n" % (i, i) for i in range(1, 301))
st, out = cpu("grep -i number.7.of many")
check(st == "done" and out.startswith(b"joh 7:1 line number 7 ") and out.count(b"\n") == 1, "grep, a . for a space: %r" % out[:40])
st, out = cpu("grep nothing.like.this many")
check(st == "done" and out == b"", "grep finding nothing: done, no lines (not 'exit 1'): %s %r" % (st, out))
st, out = cpu("grep line many")
check(st == "done" and len(out) <= 4096 and out.endswith(b"; narrow it down)\n") and b"(cut at 4 KB: " in out,
      "more than 4 KB: cut at a whole line, said: %r" % out[-60:])
n = out.count(b"\n") - 1
check(out.rsplit(b"\n", 2)[-2] == b"(cut at 4 KB: %d more lines; narrow it down)" % (300 - n), "the count is right: %d shown" % n)
st, out = cpu("grep -q")
check(st.startswith("failed: grep: exit 2"), "a real grep failure still says so: %s" % st)
check(write(b"from alpha\n", "files", create="alpha-boot") == "ok", "create files/alpha-boot")
o, e = cat("files", "alpha-boot")
check(o == b"from alpha\n", "read it back")
big = bytes(range(256)) * 12
check(write(big[:1000], "files", create="big") == "ok", "a 1000-byte file")
o, e = cat("files", "big")
check(o == big[:1000], "read in pieces: %d bytes" % len(o or b""))
check(write(b"short\n", "files", "alpha-boot") == "ok", "OTRUNC replaces")
check(open(os.path.join(FILES, "alpha-boot")).read() == "short\n", "a real file on the PC")
f, t, b = walk("files", "big")
t, b = ask(122, struct.pack("<I", f))
check(t == 123 and not os.path.exists(os.path.join(FILES, "big")), "remove")
check(write(b"x", "dev", "sysname") == "read-only on the PC", "dev/sysname is read-only")
for v in ("10", "2", "1", "36"):
    os.makedirs(os.path.join(FILES, "chapter"), exist_ok=True)
    open(os.path.join(FILES, "chapter", v), "w").close()
f, t, b = walk("files", "chapter")
ask(112, struct.pack("<IB", f, 0))
o, e = readall(f)
order = []
while o:
    n = struct.unpack_from("<H", o)[0] + 2
    d, o = o[:n], o[n:]
    nl = struct.unpack_from("<H", d, 41)[0]
    order.append(d[43:43 + nl].decode())
check(order == ["1", "2", "10", "36"], "verses listed in number order: %s" % order)
check.done()
