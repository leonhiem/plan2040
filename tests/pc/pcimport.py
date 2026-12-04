"""
tests/pc/pcimport.py: a board importing the PC (step 6): the fake board's
real client and cpu program use /n/pc through p9pc's server, while a
Linux-style mount reads the board the other way over the same port.

    python3 pcimport.py <build dir>     (make check does it)
"""
import os
import sys
import time
from p9client import Rig, Client, Checks

check = Checks()
rig = Rig(sys.argv[1])
rig.start_pc()
rig.start_board(3, "serve-usb", "import-usb", "cat:/n/pc/dev/sysname", "cpu:pc date", "cpu:pc echo hello",
                "cpu:pc ls", "cpu:pc jobs", "cp:/fram/boot:/n/pc/files/alpha-boot", "ls:/n/pc/files")
time.sleep(1.5)
c = Client(rig.sock)
c.start()
o, e = c.cat("dev", "sysname")
check(o == b"alpha\n", "meanwhile Linux reads the board: %r" % o)
c.close()
r = rig.board_output()
rig.stop()
check(r.get("import-usb", "").startswith("0 /n/pc"), "import /dev/usb9p /n/pc")
check(r.get("cat:/n/pc/dev/sysname") == "pc", "cat /n/pc/dev/sysname: pc")
check(" 20" in r.get("cpu:pc date", ""), "cpu pc date: %s" % r.get("cpu:pc date"))
check(r.get("cpu:pc echo hello") == "hello", "cpu pc echo hello")
check("ls: not allowed on the PC" in r.get("cpu:pc ls", ""), "cpu pc ls: refused")
check(r.get("cpu:pc jobs") == "no jobs on pc", "cpu pc jobs: nothing left behind")
check(r.get("cp:/fram/boot:/n/pc/files/alpha-boot") == "11", "cp /fram/boot /n/pc/files/alpha-boot")
check(open(os.path.join(os.environ["P9PC_FILES"], "alpha-boot")).read() == "date\nserve\n", "a real file on the PC")
check("alpha-boot" in r.get("ls:/n/pc/files", ""), "ls /n/pc/files")
check.done()
