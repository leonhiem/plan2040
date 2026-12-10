# tests/pc/Makefile — the PC-side tests of 9P (2026-12-04)
#
#   make check     build the helpers, run every test
#   make clean
#
# Linux PC only: Python 3, g++, pseudo-terminals. They test tools/p9pc and
# the board's 9P code together: the fake board (fakeboard.cpp) runs the
# real link loop, server, client and cpu program, its ports on
# pseudo-terminals, p9pc on one of them as on a real PC:
#   framecheck   p9pc's framing against the boards' (both ways)
#   pcserver     p9pc's own 9P server (/n/pc): /proc and its rules, files
#   mount        Linux mounting a board (step 4)
#   pcimport     a board importing the PC: /n/pc, cpu pc (step 6)
#   biblesearch  bible -s: tools/bible's all file, grep and tail on the PC
#   hops         Linux reading beta through alpha (hops)
#   readings     tools/readings: the calendar, the verse numbers, the files
# Each makes its own folder for the PC's files in build/ (never the real
# ~/plan2040-pc). The board-only tests are in ../host.

P   ?= ../..
CXX ?= g++
BOARD = $(P)/9p/link.cpp $(P)/9p/mnt.cpp $(P)/9p/srv.cpp $(P)/9p/fcall.cpp $(P)/9p/frame.cpp \
        $(P)/kernel/fs.cpp $(P)/kernel/fsutil.cpp $(P)/kernel/prog.cpp $(P)/kernel/errstr.cpp \
        $(P)/dev/fram.cpp $(P)/fs/framfs.cpp ../host/fakefram.cpp $(P)/prog/cpu.cpp $(P)/prog/bible.cpp
TESTS = framecheck pcserver mount pcimport hops biblesearch readings

all: build/fakeboard build/framecheck

build/fakeboard: fakeboard.cpp $(BOARD)
	@mkdir -p build
	$(CXX) -w -I ../host/fake -I $(P) -DPLAN2040_USBDEV=1 -o $@ $^
build/framecheck: framecheck.cpp $(P)/9p/frame.cpp
	@mkdir -p build
	$(CXX) -w -I $(P) -o $@ $^

check: all
	@fail=0; for t in $(TESTS); do \
	    if python3 -B $$t.py build > build/$$t.out 2>&1; \
	    then echo "ok    $$t ($$(grep -c '^ok' build/$$t.out) checks)"; \
	    else echo "FAIL  $$t  (see build/$$t.out)"; grep '^FAIL' build/$$t.out; fail=1; fi; \
	done; exit $$fail

clean:
	rm -rf build __pycache__

.PHONY: all check clean
