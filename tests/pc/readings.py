"""
tests/pc/readings.py: tools/readings (2026-12-10) on its own: the
calendar, the conversion of the lectionary's verse numbers to the
Canisius', the day files. No board and no Bible text needed (the
references are checked against the text by tools/readings -c, on a PC
that has it).

    python3 readings.py <build dir>     (make check does it)
"""
import datetime
import os
import shutil
import subprocess
import sys
from importlib.machinery import SourceFileLoader

sys.dont_write_bytecode = True
TOOLS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools")
r = SourceFileLoader("tools_readings", os.path.join(TOOLS, "readings")).load_module()
D = datetime.date
fails = 0


def check(ok, what):
    global fails
    print(("ok   " if ok else "FAIL ") + what)
    fails += not ok


print("-- Easter (the computus)")
for d in (D(2008, 3, 23), D(2026, 4, 5), D(2027, 3, 28), D(2028, 4, 16), D(2038, 4, 25)):
    check(r.easter(d.year) == d, f"Easter {d.year}: {r.easter(d.year)}")

print("-- the day: the seasons, and the feasts with a date moved as the rules say")
for d, key in [("2026-12-06", "adv2-sun-B"), ("2026-12-10", "adv2-thu"), ("2026-12-18", "dec18"),
               ("2026-12-20", "adv4-sun-B"), ("2026-12-25", "christmas-day"), ("2026-12-27", "holy-family-B"),
               ("2027-01-01", "mary-mother"), ("2027-01-02", "jan02"), ("2027-01-03", "epiphany"),
               ("2027-01-04", "epiph-mon"), ("2027-01-10", "baptism-B"), ("2027-01-11", "ot1-mon-I"),
               ("2027-01-17", "ot2-sun-B"), ("2027-02-10", "ash-wed"), ("2027-02-14", "lent1-sun-B"),
               ("2027-03-21", "palm-B"), ("2027-03-25", "holy-thu"), ("2027-03-27", "easter-vigil-B"),
               ("2027-03-28", "easter"), ("2027-03-29", "east1-mon"), ("2027-04-04", "east2-sun-B"),
               ("2027-04-05", "mar25"),          # the Annunciation, after Easter week: the Monday after
               ("2027-05-06", "ascension-B"),    # the Thursday (the Netherlands)
               ("2027-05-16", "pentecost-B"), ("2027-05-17", "ot7-mon-I"), ("2027-05-23", "trinity-B"),
               ("2027-05-30", "corpus-B"), ("2027-06-04", "sacred-heart-B"), ("2027-11-21", "ot34-sun-B"),
               ("2026-11-26", "ot34-thu-II"), ("2026-11-29", "adv1-sun-B"),
               ("2023-01-08", "epiphany"), ("2023-01-09", "baptism-A"),   # Epiphany the 8th: the Monday
               ("2023-01-10", "ot1-tue-I"), ("2023-01-15", "ot2-sun-A"),
               ("2023-03-19", "lent4-sun-A"), ("2023-03-20", "mar19"),     # St Joseph on a Sunday of Lent
               ("2024-03-25", "holy-mon"), ("2024-04-08", "mar25"),        # the Annunciation in Holy Week
               ("2024-12-08", "adv2-sun-C"), ("2024-12-09", "dec08"),      # on a Sunday of Advent
               ("2025-11-02", "nov02"),                                    # All Souls on a Sunday
               ("2022-06-24", "sacred-heart-C"), ("2022-06-23", "jun24"),  # John the Baptist: the day before
               ("2026-08-06", "aug06-A"), ("2026-02-02", "feb02")]:
    got, _ = r.day(D.fromisoformat(d))
    check(got == key, f"{d}: {got}" + ("" if got == key else f" (not {key})"))

print("-- every day of 2026-2040 has its readings in the table")
days = r.table()
missing = []
d = D(2026, 1, 1)
while d <= D(2040, 12, 31):
    if r.day(d)[0] not in days:
        missing.append(d.isoformat())
    d += r.DAY
check(not missing, f"{len(days)} liturgical days in tools/lectionary.txt; days not found: {missing[:5]}")
check(any("Felix Just" in l for l in open(r.TABLE) if l.startswith("#")), "the table credits Felix Just, S.J.")

print("-- the lectionary's verse numbers -> the Canisius' (or the King James', with a note)")
sc, sk = r.shorts()
for ref, want in [("Isa 40:1-5, 9-11", "jes 40:1-5,9-11"),
                  ("Isa 9:1-6", "jes 9:2-7"),                    # Christmas night: chapters begin elsewhere
                  ("Ps 85:9, 10, 11-12, 13-14", "ps 85:8-13"),   # the heading a verse; overlaps joined
                  ("Ps 51:3-4, 5-6, 12-13, 14, 17", "ps 51:1-4,10-12,15"),   # two verses of heading
                  ("Ps 23:1-3, 3-4, 5, 6", "ps 23:1-6"),         # no heading of its own
                  ("Mal 3:19-20", "mal 4:1-2"), ("Joel 3:1-5", "joel 2:28-32"),
                  ("Jon 2:1-2, 11", "jona 1:17-2:1,10"),
                  ("Isa 63:16-17, 19; 64:2-7", "jes 63:16-17,19;64:3-8"),
                  ("Gen 1:1-2:2", "gen 1:1-2:2"), ("Phlm 9-10, 12-17", "filem 1:9-10,12-17"),
                  ("2 Cor 13:11-13", "2kor 13:11-14"),
                  ("Dan 3:14-20, 91-92, 95", "dan 3:14-20,24-25,28"),
                  ("Ps 84:3, 4, 5, 10, 11", "ps 84:2-4,9")]:     # the Canisius file: no 84:9
    got, note = r.to_bible(ref, sc, sk)
    check(got == want and not note, f"{ref} -> {got}" + ("" if got == want else f" (not {want})"))
for ref, want in [("Sir 3:2-6, 12-14", "-v kjv sir 3:2-6,12-14"), ("Tob 12:1, 5-15, 20", "-v kjv tob 12:1,5-15,20"),
                  ("Dan 3:52, 53, 54, 55", "-v kjv azar 1:29-32"),
                  ("Esth C:12, 14-16, 23-25", "-v kjv addesth 14:1,3-5,12-14")]:
    got, note = r.to_bible(ref, sc, sk)
    check(got == want and note.startswith("kjv: "), f"{ref} -> {got} ({note})")

print("-- a day's file")
want = ["2nd Sunday of Advent (year B)", "1 jes 40:1-5,9-11", "ps ps 85:8-13", "2 2petr 3:8-14", "ev mc 1:1-8"]
got = r.lines_of(*r.day(D(2026, 12, 6)), days, sc, sk)
check(got == want, "2026-12-06: " + " | ".join(got))
got = r.lines_of(*r.day(D(2027, 3, 27)), days, sc, sk)
check([l.split()[0] for l in got[1:]] == ["1", "ps1", "2", "ps2", "3", "ps3", "4", "ps4", "5", "ps5", "6", "ps6",
                                          "7", "ps7", "8", "ps8", "ev"], "the Easter Vigil: " + " ".join(l.split()[0] for l in got[1:]))

print("-- tools/readings writes the files, in a folder of its own only")
out = os.path.join(sys.argv[1], "readings-pc")
shutil.rmtree(out, ignore_errors=True)            # the last run's, our own build folder
os.makedirs(out)
tool = os.path.join(TOOLS, "readings")
p = subprocess.run([sys.executable, "-B", tool, "2027", "-o", out], capture_output=True, text=True)
files = sorted(os.listdir(os.path.join(out, "readings"))) if os.path.isdir(os.path.join(out, "readings")) else []
check(p.returncode == 0 and len([f for f in files if f.startswith("2027-")]) == 365,
      f"tools/readings 2027: {p.stdout.strip() or p.stderr.strip()}")
check("README" in files and "Felix Just" in open(os.path.join(out, "readings", "README")).read(), "its README credits Felix Just")
check(open(os.path.join(out, "readings", "2027-03-28")).readline() == "Easter Sunday: the Resurrection of the Lord\n",
      "2027-03-28: Easter Sunday")
p = subprocess.run([sys.executable, "-B", tool, "2027", "-o", out], capture_output=True, text=True)
check(p.returncode == 0, "again: replaces its own folder")
os.remove(os.path.join(out, "readings", ".made-by-tools-readings"))
p = subprocess.run([sys.executable, "-B", tool, "2027", "-o", out], capture_output=True, text=True)
check(p.returncode != 0 and "not made by tools/readings: left alone" in p.stderr, "someone else's folder: " + p.stderr.strip())

print("all ok" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
