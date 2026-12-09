"""
tests/pc/biblesearch.py: bible -s (2026-12-09) end to end: the real
tools/bible makes a small Canisius-like text and its all file in the
PC's folder; the fake board's real bible program asks the real p9pc to
run the real grep (and tail) over it, through the real 9P client.

    python3 biblesearch.py <build dir>     (make check does it)
"""
import os
import subprocess
import sys
import time
from p9client import Rig, Checks, P9PC

check = Checks()
files = os.environ["P9PC_FILES"]
src = os.path.join(sys.argv[1], "test_vpl.txt")
with open(src, "w") as f:
    f.write("JOH 3:16 Want zo lief heeft God de wereld gehad, dat Hij zijn eengeboren Zoon heeft gegeven: "
            "opdat allen die in Hem geloven, niet verloren zouden gaan, maar het eeuwige leven zouden hebben.\n")
    f.write("JOH 3:17 Want God heeft zijn Zoon in de wereld gezonden, niet om de wereld te oordelen.\n")
    f.write("1CO 13:13 Zo blijven bestaan Geloof, hoop en liefde, Drie in getal; Maar de grootste daarvan is de liefde.\n")
    for v in range(1, 121):          # more than 4 KB of answers: "liefde" in every one
        f.write("PSA 119:%d Hoe lief heb ik uw wet, met heel mijn hart, uw liefde is mijn vreugde, vers %d.\n" % (v, v))
tools_bible = os.path.join(os.path.dirname(P9PC), "bible")
r = subprocess.run([sys.executable, tools_bible, src, "can", files], capture_output=True, text=True)
check(r.returncode == 0 and os.path.exists(os.path.join(files, "can", "all")), "tools/bible: can/all made: %s" % r.stdout.strip())
first = open(os.path.join(files, "can", "all")).readline()
check(first.startswith("ps 119:1 Hoe lief"), "can/all: the reference as bible takes it: %r" % first[:30])

rig = Rig(sys.argv[1])
rig.start_pc()
rig.start_board(3, "import-usb", "bible:-s eeuwige leven", "bible:-s liefde", "bible:-s liefde +115",
                "bible:-s lief +200", "bible:-s xyzzy", "bible:-s joh", "bible:-v nab -s wet")
time.sleep(1)
r = rig.board_output()
rig.stop()
out = r.get("bible:-s eeuwige leven", "")
check(out.startswith("Johannes 3:16  Want zo lief heeft God de wereld gehad") and out.endswith("(1 verse)"),
      "bible -s eeuwige leven: two words, the Dutch title, wrapped: %r" % out[-40:])
check(max(len(l) for l in out.splitlines()) <= 79, "no line over 79 columns")
out = r.get("bible:-s liefde", "")
check(out.startswith("Psalm 119:1  ") and "(121 verses; more: bible -s liefde +" in out, "more than fits: %r" % out[-50:])
out = r.get("bible:-s liefde +115", "")
check(out.startswith("Psalm 119:115  ") and out.endswith("(verses 115-121 of 121)") and "1 Korintiers 13:13" in out,
      "from the 115th on (tail on the PC): %r" % out[-40:])
check(r.get("bible:-s lief +200", "") == "error: 'lief': 122 verses in can, so +200 is past the end",
      "past the end: %r" % r.get("bible:-s lief +200"))
check(r.get("bible:-s xyzzy", "") == "error: 'xyzzy': not in can", "nothing found: %r" % r.get("bible:-s xyzzy"))
check(r.get("bible:-s joh", "") == "error: 'joh': not in can", "the reference isn't searched: %r" % r.get("bible:-s joh"))
check(r.get("bible:-v nab -s wet", "") == "error: nab: no such version in /n/pc/files", "no such version: %r" % r.get("bible:-v nab -s wet"))
check.done()
