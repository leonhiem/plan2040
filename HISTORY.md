# plan2040: history

How plan2040 got where it is: the decisions and what came before them, and
the test log. `README.md` describes the firmware as it is today; this file
keeps the why and the when, so the README can stay short and current.

New entries: a dated paragraph under the topic in "Decisions and changes",
and a test-log entry (newest babywarmer entries are at the top of their
run, the rest in order of arrival) with the board checks, `pending` until
tested.

## Decisions and changes

(Moved here from the README's reference text, 2026-12-14; by topic.)

### Origins

plan2040 is the next version of [picoos](https://github.com/leonhiem/picoos),
renamed on 2026-11-21. The cpu_rp2040 repo started fresh on 2026-11-10;
picoos's history up to there lives in its own repo, at commit `89c16e5`.
The one-tree layout (`configs/`, `boards/`, `apps/`) is TODO.md idea 3,
restructured 2026-11-21.

**The babywarmer app** came in from picoos @ 89c16e5 step by step (TODO
idea 3, steps 3c-3g, 2026-11-21..24): the sensors (3c), the outputs (3d),
the control (3e), the TFT (3f), the NTC table (3g). The board was called
babywarmer_v1 until 2026-12-05 (the test log keeps that name): the
cpu_rp2040 board wired into the old PCB (TODO idea 3, "The babywarmer_v1
hardware hack"). plan2040 itself started as picoos's kernel, shell and
generic programs; the babywarmer parts stayed behind at first and came
back as `apps/babywarmer`. Still to come then: the gateway app
(postponed).

### The name

This OS started in August 2026 as **picoos**: *Pico* (the Raspberry Pi
Pico) + *OS*, a quick name for a multitasking experiment on the
babywarmer firmware. The experiment worked out better than expected:
the cooperative scheduler stayed simple, and the Plan 9 ideas (every
device a file, small programs, pipes, scripts as files) turned out to
be simple and good. By November it had a filesystem, an hour counter,
cron and a real shell, and three diverging copies (picoos on the old
babywarmer board, picogateway on a Pico W, this repo) were to become
one OS for all boards. That called for a real name, decided on
2026-11-21 in a long discussion:

- **It had to credit the Plan 9 team at Bell Labs**, whose ideas this OS
  re-uses (and whose 9P protocol is on the wish list for networking).
  So the word *plan* stays.
- **Humble, not a successor.** *plan10* was rejected: it would suggest
  improving on Plan 9, and this OS borrows their ideas, it doesn't
  better them. *nextplan* and *nextplan9* came close (new ideas keep
  coming, "the next plan"), but remind of NeXT. *planlet*, *plan8*,
  *plan9jr* and others were considered.
- **Not tied to one chip**, since the same ideas should also run on
  Leon's CDP1802 CPU in VHDL, an RP2350 later, or an array of many small
  CPUs working together.
- Other directions tried: Space Odyssey (*plan2061*, *plan3001*, after
  Clarke's sequels), the Bible (*Selah*, "pause", like a cooperative
  task; *Mustard*, the mustard seed), the Plan 9 bunny (*Warren*, *Kit*).

**plan2040** solves it as a family: *plan* for Plan 9, and the number is
the CPU it runs on. 2040 is the RP2040 this OS was born on, and reads
as a futuristic year too. The CDP1802 version will be **plan1802** (a
historical year, as it happens), an RP2350 build would be **plan2350**:
the plan family, Plan 9's ideas on small CPUs.

The repo [github.com/leonhiem/plan2040](https://github.com/leonhiem/plan2040)
carries the full history of the cpu_rp2040 repo, where this OS
grew from 2026-11-10 to 2026-11-21 (that repo is archived now).

### Hardware

**The +5 V test LED (2026-11):** the first test LED had its anode on
+5 V (cathode via 220 Ω to GPIO1). It blinked fine, but leaked 5 V into
the pin's protection diode whenever the pin was high or unconfigured.
Fixed by moving the anode to 3V3; hence the README's "3.3 V only" rule.

**The glowing LED on GPIO6 (2026-11-12):** before picoos drove GPIO6, a
test LED there (3V3 → LED → 220 Ω → GPIO6) glowed dimly, 1.5 V on the
pin: the reset pull-down. Since then outputs are switched off first
thing at boot (`board_lamp_init()`, later `board_pins_init()`).

**RTC bring-up (2026-11-11):** found at `0x51`, ticking, `set` works and
clears VL. Kept the time over 15 minutes unplugged on the supercap
(charged to ~1.8 V at the time), VL still clear. The first board woke up
at `2000-12-14 06:02:20` (random registers), `control_2` read
`0x80`/`0xc0`; the alarm/timer bits (AF, TF, AIE, TIE) were 0.

### Building

**Fixed console names (2026-11-25):** two boards joined by `/dev/eia0`
swapped `/dev/ttyACM0`/`1` after a restart, and the terminal talked to
the wrong one; hence the udev rule by USB serial number.

### OS: structure

**"A device owns hardware, a program only touches paths"** is picoos's
rule. Full tables say so loudly on the console: a lesson picoos learned
three times. Capacities on 2026-11-15: 64 devices (21 used), 48
programs (25 used), 4 mounts (1 used), 4 files open, 20 jobs, 32 tasks
(23 used). **bringup** is one program for every board since 2026-11-21.

### OS: shell and errors

**Quotes** in the shell since 2026-11-16; the internal commands ignoring a
pipe after them was found the same day. **Errors in words** since
2026-11-23 (Leon: no cryptic errors, a console that stays usable exactly
when something is wrong); every driver says why since 2026-11-24.

**`cat >` and `cat >>`** replaced the `script <name>` builtin (from picoos)
on 2026-11-16: it could only replace, never add, and most files written
that way weren't scripts. **Built-in scripts** were C strings in
`shell.cpp`, copied into a 4 KB RAM table at start-up, until 2026-11-21;
since then they stay in flash (4 KB more free RAM). **Arguments:** at most
5 per program until 2026-11-16, 15 since. `hyst`'s shared state is
inherited from picoos.

### OS: files

**/fram:** picoos never had storage that survives a power cycle; the FRAM
filesystem is the first. 7360 bytes of space until 2026-11-15, when the
last 256 bytes became the system area for the hour counters (7104 since).

**The FRAM layout** was decided 2026-11-15 (version 2, the system area);
the hexdump and `rm` walk-throughs in the README were made 2026-11-13
with layout version 1. Since 2026-11-16 `rm` and overwrites skip any
block another file reaches. Decided 2026-11-15: `mkfs` must not reset the
operating hours (the system area).

### OS: 9P and the PC

**The steps** (cpu_rp2040): `/proc` the job slots as files 2026-12-01
(step 2's `cpu` came after); `/dev/usb9p` and `p9pc`, Linux mounting a
board (step 4) 2026-12-02, `tools/p9mount` the same day; `/n/pc`, the PC's
files on a board (step 6) 2026-12-02; `/dev/sysstat` and the task timing
2026-12-03 (first measurements on alpha that day); hops through a board
2026-12-04 (measured that day).

### OS: programs

**bible** (plan2040_ideas `IDEAS.md` 8.2): the Douay-Rheims 2026-12-05, the
King James and the Canisius 2026-12-06, search (`bible -s`) 2026-12-09.

**help and man** 2026-12-05 (13 man pages by 2026-12-10). **calc**
(plan2040_ideas `IDEAS.md` 8.3): step 1 2026-12-05, programs (step 2)
2026-12-06, if and loops (2b) 2026-12-07, at the bench (3a) and complex
numbers (3b) 2026-12-10, units (4b) 2026-12-19: units before lists and
vectors, which follow as 4a (Leon: the bench first); `degC` and `degF`
typed, not `°C` (awkward in minicom); units on numbers only, not on
vectors; plotting waits for a talk about screens. Vectors (4a) 2026-12-19:
one type, `cat` joins (the HP48's `+` joins lists but adds vectors), no
matrices; `calc.cpp` built with `-Os` from then on, which saved 22.7 KB,
more than units or vectors cost. **readings** (`IDEAS.md` 8.6) and the lectionary
references in `bible` 2026-12-10; the word search matching inside words
was Leon's choice on 2026-12-10. **cpu** 2026-12-02, `cpu alpha` alone
(part 2) the same day.

**vi** (TODO.md 13) 2026-12-12: kept very small on purpose (Leon: "a very
minimal simple vi first"); with it the shell's console hook and Ctrl-R
at the prompt, the answer to the prompt redraw (which stays manual).
The shell's history 2026-12-20: Up and Down only, the easiest to build
(Leon), no `set -o vi` keys and no moving within a line; in RAM only; a
file, `/dev/history`, not a builtin, so it can be piped.
**The TFT as a console** 2026-12-21 (TODO.md 18, a test for the
cyberdeck): a second output of the SDK's stdio, so the shell and the
programs don't know about it; the 4" panel has 80 columns with xterm's
6x10 font. Black on white, which reads better (Leon).
**more** 2026-12-21: what scrolls off the TFT is gone, so a pager;
`more`, the Unix name (Leon), not Plan 9's `p`. A program can take the
console as the last one in a pipe now, not only alone on its line.
**cal** (TODO.md 10) 2026-12-12: Sunday first and ISO week numbers
(Leon); the appointments in `/fram/calendar` in `cal` itself, not a
separate `calendar` (Leon), reminders by `cal -r` from cron, with
`/dev/beep` (the buzzer, GPIO0, from Leon's schematic).

**rosary** (TODO.md 12) 2026-12-14: the 2002 weekday plan only, no
seasonal customs; in Dutch (Leon). The prayers' texts are not in the
repository (their rights): a file of Leon's own on his PC, as the
private Bible versions (2026-12-11).

### Babywarmer: sensors

**Background sampling (2026-11-23):** picoos converted on every read and
waited ~8 ms for it, ~16 % of the CPU with the boot script's readers; the
"adc" task's sampling costs ~1.3 %.

**The NTC table (step 3g, 2026-11-24).** Until then: picoos's `ntc_lut.h`,
recalibrated 2026-08-30 for a substitute NTC that wasn't an MF58, with a
floor at 22.9 °C and a wrap-around above code 21742. Replaced by the
table from a calibration text, with the built-in bridge + MF58 curve as
the fallback.

### Babywarmer: displays

**The big display:** `SEn` while the skin sensor can't be read since
2026-12-11 (the new skin-sensor connector: unplugged it blinked the last
temperature; in none it was blank). The minus sign since 2026-12-14
(before, `-` was skipped and an ice bath showed 2.5 for -2.5). Blinking
0.5 °C under the setpoint (`/dev/guard/under`) since 2026-12-10.

**The small display in safe** showed the power until 2026-11-26, which
looked like manual; since then the setpoint (the bargraph shows the
power).

**The TFT:** the 4" ST7796 since 2026-12-05 (before: the 1.8" ST7735,
still a build option). WARMING UP in the boost since 2026-12-10 (in the
coast too at first; Leon: confusing with the heater at 0 %, so only the
boost). The power-up screen with the machine hours since 2026-12-09, the
release under it since 2026-12-10; the 4" backlight dark until the hours
are drawn since 2026-12-10 (the warmer screen flashed by first). A text
line on the TFT's warmer screen was planned for later, in the st7735
repo.

### Babywarmer: control

**The setpoint:** UP/DOWN went by 0.1 °C until 2026-12-01; since then the
stops .0 .2 .4 .5 .6 .8. At most 37.0 since 2026-12-01 (the users); the
3 s hold of UP up to 39.0 is gone.

**The field warmer's control, back** (TODO idea 3, step 5, 2026-11-24) (TODO idea 3, step 5,
2026-11-24). `../warmer/warmer.cpp` (LH20260427) is the only firmware
tested for real (a real heater, NTC and room); compared with it, picoos
had lost the feed-forward, so the PID's integrator had to carry the
whole ~30 % by itself. Now, as in the field: the power in PID mode is
the feed-forward for the room (`fftable.cpp`, 30 % at 24 °C) plus the PID's
correction (-35..+25 %), at most 75 %; boost stays 80 %; manual at most
80 %, 5 % per press, 10 % on every switch to manual; a raise of the
setpoint by 2 °C or more boosts again; the temperature alarms are
relative again. The room table's 39 % turned out to be the field
warmer's own safe table, ~5 % above the real steady power (the field
log: 27.3 % at a 27.7 °C room), and the ~6.6 % in picoos's note was the
integrator on top of the feed-forward. (Fixed 2026-11-23/24: the heater-current
check's false alarms, a failing job's error every 150 ms, and a dead
ADS1115 leaving the heater at a stale power.)

Size with everything (2026-11-23): ~200 KB flash (10 % of 2 MB, ~88 KB
of it the TFT's bitmaps), ~33 KB RAM; 64 devices, 31 programs, 25 tasks.

**The rod warm-up (2026-12-21, Leon).** Starting cold (off 5 minutes or
more) the warm-up was slow in two cases: the skin sensor unplugged (safe:
90 % of the feed-forward from a cold heater) and the skin within 3 °C (no
boost: the PID from the feed-forward). Leon: keep the boost's 3 °C (tested
well; a smaller difference gave more overshoot), but warm the heater rod
itself first: 80 % for 45 s whenever heating starts after 5 minutes off,
in auto (warmer's new `rod` state) and in safe (the guard's own power);
not in manual; shown as the boost. "Off" is the SSR not switching on;
the resume keeps the time across a power cut, as the blind heat.

60 s instead of 45 (2026-12-23, Leon): a user found 45 s "such a little
time". 90 s was tried on the PC first: with a really cold heater (6.5 min
at 0 %) and the skin 1.2 °C under a 31.5 °C setpoint the model overshot
1.2 °C (none 0.1, 45 s 0.1, 120 s 2.0). 60 s, the same everywhere for
simplicity: 0.4 °C over, the setpoint in about 4.5 min (45 s: 7.5 min).

### Babywarmer: alarms

**The deviation alarms:** IEC 60601-2-21's alarm at 1 °C off the setpoint
was gap c of 2026-11-24. From the users' feedback: HIGH sounds only with
the skin above 35.5 °C since 2026-12-09 (`hot.h`), and LOW doesn't sound
at all since 2026-12-10 (its LED and the blinking big display only). The
guard review of 2026-12-10 pointed out that a genuinely cooling baby then
gets one beep at 3 °C under (safe); Leon: kept, safe mode catches the
sensor off the baby well.

### Babywarmer: guard

**The guard** since 2026-11-24 (`apps/babywarmer/dev/guard.cpp`); "What
the nurse sees" decided with Leon the same day.

**No integrated heat check (2026-12-23, Leon).** Considered: integrate the
heater power (with the relay on) over time, with a loss to the room, as an
estimate of the heat in the bed and the baby; very high means the heater
is stuck or the skin sensor reads too low (under the baby, a drifting
NTC), which no check catches today. Dropped: too much complexity for what
it adds, and a draught (a ceiling fan) makes the heater work harder, so
false alarms, as with the "suspect" checks dropped on 2026-11-24. Leon:
"I always want to be able to understand the system." A sensor reading
too low but believably is left to watching the baby (IFU, warnings).

**No second core (2026-12-23, Leon).** The idea of 2026-12-02: a small
supervisor on core 1, unused, sharing only a heartbeat, dropping the relay
itself on a stopped guard or a hard skin limit. Dropped: two cores need
locking and atomic operations (deadlocks, races), the relay would have
two owners, and core 1 would have to be stopped for any flash write. On
one core a freeze stops everything and the hardware watchdog (~8 s)
resets the chip, outputs off, the resume carrying on. Left open
(TODO.md): the watchdog fed only when the guard runs; a thermal cut-out
on the heater.

### Resources (November 2026)

These were the README's "Resources" before the babywarmer app came back;
kept for the record. Today's numbers are in the README.


#### What plan2040 used (measured 2026-11-12, updated 2026-11-13 with hexdump)

| | Used | Available | |
|---|---|---|---|
| Flash (W25Q16JV) | 101 KB (`picoos.bin` 2026-11-16; `plan2040.bin` the same 102988 bytes of code after the restructure, 2026-11-21) | 2048 KB | 5 % |
| RAM | ~35 KB (2026-11-21, built-in scripts moved to flash; ~39 KB 2026-11-16, ~45 KB before the pipeline storage change) | 264 KB | 13 % |
| Stack, worst path | ~1 KB | 2 KB reserved | ok |
| FRAM | ~1 KB metadata | 8 KB | the real limit |
| GPIO | 11 (I2C 2, LED, lamp, 6 buttons, + ADC temp internal) | 30 | |

RAM breakdown: 5.2 KB is the 20 background-job slots (a parsed pipeline
each, ~270 bytes; 13 KB until 2026-11-16, when words stopped having
fixed 24-byte slots), ~12 KB shell and pipe buffers (2 × 4 KB pipe buffers,
1 KB script, 1 KB capture, parsed pipelines), 1.8 KB FRAM filesystem
(directory + chain cache, 1 KB append buffer), ~1.3 KB hexdump/`fs_pread`
buffers, ~7.7 KB code copied to RAM by the SDK, ~3 KB USB stack, plus
2 KB heap and 2 KB stack.

**If space ever gets tight: what to cut first** (measured 2026-11-13,
biggest win first):

| What | Flash | RAM | How |
|---|---|---|---|
| Job slots (`MAX_JOBS` 20, config) | 0 | 5.2 KB | Fewer slots: ~270 bytes each (was ~650 / 13 KB until 2026-11-16). `MAX_JOBS=` in the config. |
| Pipe buffers (`STAGE_BUF` 4 KB, config) | 0 | 6 KB | Back to 1024. Everything keeps working; `hexdump` then shows ~192 bytes per screen instead of ~800 (`-- more:` still pages on). |
| `hexdump` (`prog/hexdump.cpp`) | 1.5 KB | 0.3 KB | Remove `hexdump` from the config's `PLAN2040_PROGS`. Nothing depends on it. |
| `/dev/mem` (`dev/mem.cpp`) | 0.2 KB | 0 | Same: remove `mem` from `PLAN2040_DEVS`. |
| `/dev/fram` (raw, in `dev/fram.cpp`) | 0.1 KB | 0 | Its three small functions + the `fs_register(&dev_fram)` line. |
| `fs_pread()` (`kernel/fs.cpp`) | 0.2 KB | 1 KB | Better kept: tiny, and other features may want reads at an offset. |

Programs in general are a few hundred bytes of flash each, so leaving
out small tools saves little; the buffers and tables are where the RAM
is. The config's lists and sizes switch such things on and off (see
"Source tree and configs").

**A stack finding, fixed.** Measuring with `-fstack-usage` showed the
deepest call path (shell → `dispatch` → `pipeline_run_once` → a program
→ `printf`) needed ~4 KB of stack, twice the 2 KB the SDK reserves. It
only worked because the overflow ran into the memory set aside for core
1's stack, unused so far. That would have broken the day core 1 got
work (the TFT was always the candidate). Inherited from picoos.
The 2 KB of pipe buffers (`kernel/jobs.cpp`) and the parsed pipeline
(`kernel/shell.cpp`) are `static` now; the worst path is ~1 KB.

#### With babywarmer and the ST7735 TFT back (an estimate then)

The picoos build with everything (heater, NTC/ADS1115, 7-segment,
PID/phase/alarm, TFT with its bitmaps) was ~194 KB flash and ~20 KB RAM.
Most of that was warmer- and TFT-specific, so an estimate for all of it
on this board: **~210 KB flash (~10 %), ~45 KB RAM (~17 %)**. The TFT
driver draws directly to the display, no framebuffer (a full 128×160
16-bit framebuffer would be 40 KB, and would still fit).

GPIOs are the tightest resource. babywarmer + TFT on this board:

| GPIO | Use |
|---|---|
| 0, 1 | buzzer, alarm LED |
| 2, 7, 8, 9, 10, 27 | buttons (START 10, LAMP 27; on the babywarmer PCB 28, 29) |
| 3, 4, 5 | 7-segment shift register |
| 6 | lamp |
| 11, 16, 17 | SSR, bargraph PWM, safety relay |
| 12, 13 | ADS1115 I2C (SDA 12, SCL 13), exported on the headers |
| 14, 15 | RTC + FRAM I2C, local to this board, not on the headers |
| 20–25 | TFT (LED, RST, SCK, MOSI, DC, CS) |
| 26 | current-sense ADC |
| 28, 29 | kept free for the 9P UART to other boards (UART0 TX 28, RX 29) |
| **18, 19** | **free** |

26 of 30 used, 28 with the UART. The pin assignments for the buttons (but START and LAMP, moved
2026-11-25 to keep GPIO28/29 for the UART), TFT, heater and
7-segment stay as on babywarmer: cpu_rp2040 becomes the daughter
board of the next babywarmer PCB, which carries those parts. The
ADS1115 gets its own bus on GPIO12/13 (exported on the headers); the
RTC/FRAM bus on GPIO14/15 is local to this board and not exported.

The recommendation then: "Stay on RP2040 + 2 MB for babywarmer + TFT.
Flash and RAM won't be the problem: ~10 % and ~17 %."

## Test log

**2026-11-12, first picoos build on the board** (`picoos.uf2`):

| Test | Result |
|---|---|
| Boot | ok: clean boot, banner, `boot` script ran automatically (`date`, then `toggle ... &` started as job `[1]`) |
| `help`, `ls` | ok: 13 devices, 17 programs listed |
| `cat /dev/rtc`, `date`, `cat /dev/rtc/vl` | ok: agree with each other, VL `off`; the RTC kept time across the power-off (supercap) |
| `cat /dev/uptime`, `uptime` | ok: 70 s, then `up 0d 00:01:25` |
| `cat /dev/cputemp` | ok: 19.2 °C (cool room) |
| `ls \| grep cpu`, `ls \| grep dev` | ok: `/dev/cputemp`; all 13 `/dev` entries |
| `ls \| grep dev \| wc -l` | ok: `13` (three stages) |
| `ls\|grep dev` (no spaces) | **bug**: `ls\|grep: not found`. The shell, inherited from picoos, only split words on spaces. Fixed: `\|`, `<`, `>`, `&` are now words of their own (`tokenize()` in `kernel/shell.cpp`) |
| `ls\|grep dev`, `ls\|grep dev\|wc -l` retest | ok: same 14 lines as with spaces (now including `/dev/lamp`); `14` |
| LAMP button toggles `/dev/led` (GPIO1) | ok: GPIO1 toggles on each press (multimeter) |
| LED on GPIO6 | dimly lit, 1.5 V on the pin. Not the toggle racing: picoos didn't drive GPIO6 at all, so the pin floated on its internal pull-down (see Hardware notes). Added `/dev/lamp` on GPIO6 (as babywarmer), switched off at boot; `boot` now toggles `/dev/lamp` with the LAMP button |
| `/dev/lamp` retest | ok: LED off after boot, LAMP button toggles it, `cat /dev/lamp` matches what's lit (active-low, `PIN_LAMP_ON 0`, confirmed) |
| `watch 1000 cat /dev/cputemp`, Ctrl-C | ok: one reading per second (19.2–21.1 °C), Ctrl-C prints `(watch stopped)` and returns to the prompt. Readings jump in ~0.5 °C steps: that's one ADC count (3.3 V / 4096 / 1.721 mV/°C ≈ 0.47 °C), single samples, no averaging. Changed: `/dev/cputemp` now averages 16 samples per read, inside the driver (no knobs, no `ioctl()`) |
| `/dev/cputemp` retest (16-sample average) | ok: 20.4–20.6 °C over 14 s, moving by 0.1 at a time instead of jumping 0.5–1.4 °C |
| `echo bootsel > /dev/reboot` | ok: prints `rebooting into USB bootloader`, the USB drive appears, a new `.uf2` copied onto it boots. That boot reports `Rebooted by watchdog`: expected, the bootloader restarts the chip through the watchdog after a UF2 copy |
| `bringup.uf2` at 400 kHz, shared drivers | ok: scan finds `0x50` + `0x51`, full FRAM test passes in 1606 ms (was 6116 ms at 100 kHz), RTC ticks. `control_1`/`control_2` now read `0x00`: picoos's `rtc_init()` had set them, as intended (they powered up `0x08`/`0x80` on the new chip). So 4k7 pull-ups are fine at 400 kHz on this board |

**2026-11-12, FRAM filesystem** (`picoos.uf2`): tested on the PC so far
(filesystem against a simulated FRAM incl. power cuts; whole shell
session with `>>`, scripts and `/fram/boot`). On the board:

| Test | Result |
|---|---|
| Blank FRAM at boot: `fram: no filesystem` hint | ok (2026-11-13): `fram: no filesystem, run: mkfs /fram` before the banner; `ls` shows the mount point `/fram/` |
| `mkfs /fram` | ok: `/fram: formatted, 7360 bytes free` |
| Format survives power off/on | ok: after power-on no more `no filesystem` hint, so the superblock was found and `/fram` mounted |
| `df` | ok: `/fram     7360 total     0 used  7360 free` |
| `>`, `>>`, `cat`, `ls -l /fram`, `rm` | ok: `hello`/`again` in `a.txt` (12 bytes); `date` and `label temp` appended to `log` (35 bytes); `rm` removed `a.txt`. `rm` printed an empty line: the shell (from picoos) printed a newline even for no output. Fixed: no output, no line, as in Unix |
| `rm` retest | ok: `echo hi > /fram/t`, `ls -l`, `cat`, `rm /fram/t`: no empty line |
| Files survive a firmware update | ok: after `echo bootsel > /dev/reboot` and flashing a new `picoos.uf2`, `/fram/log` and `/fram/boot` were still there and `boot` ran. The FRAM is separate from the flash: new firmware never touches it |
| `script` → `/fram/<name>`, `run` | ok: `script boot` saved `/fram/boot` (89 bytes, comment included) |
| Power off/on: files and `/fram/boot` survive | ok: `running /fram/boot automatically...`, all three lines ran, the LAMP toggle job started; `log` and `boot` still listed |
| New: `#` comments (`date # hi` runs `date`) | ok: typed and inside `/fram/boot` |
| Stack fix (pipe buffers static): no visible change expected, everything above should behave the same | ok: nothing changed |
| Shell fix found on the PC: lines typed or pasted after `run`/`sleep`/`watch` ran immediately, mixed into the script (inherited from picoos). Now they wait until it's done. Paste e.g. `sleep 2000` + `echo after` in one go | ok: `after` came after the sleep |

**2026-12-23, the rod warm-up 60 s** (`ROD_S`, `warmup.h`): on the PC 43
tests ok; `bwsim` 169:36 rod, 170:36 the PID; the guard's `80 % for 60 s
first`, and 58 s left when it takes over 3 s into warmer's. The cold-heater
comparison (a one-off `bwsim` variant: 169:05 0 %, 175:30 setpoint 31.5,
175:35 auto, the skin 30.3):

| `ROD_S` | Peak skin | Over | Setpoint reached |
|---|---|---|---|
| 0 (none) | 31.6 °C | 0.1 °C | ~18 min |
| 45 s | 31.6 °C | 0.1 °C | ~7.5 min |
| 60 s | 31.9 °C | 0.4 °C | ~4.5 min |
| 90 s | 32.7 °C | 1.2 °C | ~4 min |
| 120 s | 33.5 °C | 2.0 °C | ~4 min |

The model has no rod of its own (fitted to the whole field warmer), so a
real cold rod may take more. The board checks of 2026-12-21 below now with
60 s.

**2026-12-21, the rod warm-up** (`build-babywarmer/plan2040.uf2`): a
heater that hasn't heated for 5 minutes (`/dev/heater/off`, new; kept
across a power cut by the resume, `heater <s>` in `/fram/resume`) first
gets 80 % for 45 s when heating starts: in auto warmer's `rod` state
(then boost, or within 3 °C the PID), in safe the guard's own power (then
its safe power, `guard: the heater rod is cold: 80 % for 45 s first`).
WARM and WARMING UP as the boost; the small display the setpoint; monitor
`rod`. Also: the guard's message in manual with the sensor unplugged said
"heating 100 % from the room" (its cap), now "(manual: the heater as set)";
the README said `/dev/heaterauto` starts `off`, it starts `on`. On the PC:
43 tests ok; `bwsim` to 180 min: 169:36 rod 80 %, 170:21 the PID (45 s);
173:36 safe with the sensor unplugged, the guard 80 %, at 175:00 18.9 %;
176:05 plugged in: the PID, no rod (warm). In the model the rod's 45 s at
80 % near the setpoint overshot 0.8 °C (32.8 -> 33.8 at 33.0); the model
has no rod of its own, so the board will tell. `resumetest`: 143 s back
after 2 min (20 + the time off), as saved without the RTC, nothing after
12 min. First board try: powered up in auto with the sensor unplugged,
no rod warm-up. warmer had started its `rod` at 0:03, the guard went safe
at 0:06 and found the heater just on (`/dev/heater/off` 0): warm. Now one
rod warm-up for both (`/dev/heater/rod`, in the heater module): the guard
carries on with the seconds left (`bwsim` 182:38: 43 s; the same
power-up, unplugged from the start, tried on the PC: 0:06 safe, 80 % for
43 s). On the board (with the logger):

| Test | Result |
|---|---|
| Off 5+ min, sensor on the baby/dummy more than 3 °C below: `rod` 60 s at 80 % (WARM, WARMING UP), then `boost` | pending |
| Off 5+ min, skin within 3 °C: `rod` 60 s, then `pid`; how much overshoot? | pending |
| Off 5+ min, skin sensor unplugged, auto: `guard: the heater rod is cold ...`, 80 % for 60 s, then the safe power | pending |
| Power-up after 5+ min off, sensor unplugged from the start: `guard: the heater rod is cold: 80 % for 4x s first`, the bargraph at 80 % | first try failed (no rod); fixed: ok (off 9 min, resumed: `guard: the heater rod is cold: 80 % for 43 s first`) |
| A short power cut (under 5 min) while heating: no rod warm-up after it (`cat /dev/heater/off`) | pending |

**2026-12-14, the minus sign on the 7-segment displays** (`build-babywarmer/plan2040.uf2`):
Leon's ice bath: the skin sensor read below 0 C, but `/dev/seg7big`
skipped the `-`, so -2.5 C showed as 2.5. The minus is now a digit, the
middle segment alone (`SEG_MINUS`, both displays); -0.1..-5.0 fits the 3
digits (the built-in table ends at -5 C, below that SEn). Nothing else
writes a `-` to the displays. On the PC: 40 tests ok; `outtest`: `-2.5`
latches `02 db b6` (minus, 2 with the dot, 5), `SEn` `b6 9e 2a`. On the
board:

| Test | Result |
|---|---|
| Skin sensor in ice water: the big display shows e.g. `-0.3` | pending |

**2026-12-11, SEn on the big display without a skin reading** (`build-babywarmer/plan2040.uf2`):
Leon, with the new skin-sensor connector: unplugged, the guard goes to
safe as it should, but the big display blinked the last temperature.
Now it blinks `SEn` whenever `/dev/skintemp` can't be read (unplugged,
open, shorted, the ADS1115 dead), in any mode; in none it used to be
blank. `seg7.cpp` got the E and n patterns (the S is the 5),
`/dev/seg7big` takes the letters `S`, `E`, `n`; `ledwire` writes `SEn`
while the reading fails (the boot script's `cat` writes nothing then).
On the PC: 38 tests ok; `bwsim` runs to 166 min: 160:00 the skin sensor
unplugged (code 32767): safe, `5En~`; 163:00 plugged in: ok at 163:05,
the temperature again; 100-105 (ADS1115 dead, none): `5En~` instead of
blank. On the board:

| Test | Result |
|---|---|
| Auto, unplug the skin sensor: safe, the big display blinks SEn; plug in: the temperature again within seconds | ok (2026-12-11, Leon) |
| Manual, unplug the skin sensor: SEn blinking | ok (2026-12-11, Leon) |
| Power-up's lamp test and the digits look as before | ok (2026-12-11, Leon) |

**2026-12-10, the release on the power-up screen** (`build-babywarmer/plan2040.uf2`):
under the hours, two lines lower, `version = v1.0`: the full
`LH<date>-<hash>` is too hard to read in 2 s. `cmake/version.cmake` now
also writes `PLAN2040_RELEASE` from the last release tag (`git describe
--tags --match "v[0-9]*"`): `v1.0` on it, `v1.0+3` three commits after,
`*` for uncommitted changes, `dev` before the first tag; the OS's new
`/dev/version/release` shows it (both configs), `/dev/version` stays the
full version. Checked in a throwaway clone: no tag `dev`, 2 after `v1.0`
`v1.0+2`, on `v1.1` `v1.1`, changed `v1.1*`. No tag in the repo yet: the
board shows `dev` until the first `git tag v1.0` (pushed). On the PC: 38
tests ok; `bwsim` (a fake release, `v1.0+3`): the splash's last line
`  version = v1.0+3`. On the board:

| Test | Result |
|---|---|
| Power-up: `hours = ...` on the first line, `version = ...` two lines lower, 2 s, then the warmer screen | pending |
| `cat /dev/version/release`: the same as on the screen | pending |

**2026-12-10, no WARMING UP in the coast** (`build-babywarmer/plan2040.uf2`):
Leon: WARMING UP during the 45 s coast, with the heater at 0 %, looks a
bit confusing. `tftwire` now writes `none` in the coast: the neutral baby
without the text (the ST7735: no face); WARMING UP only while the heater
boosts. On the PC: 38 tests ok; `bwsim`: only the coast's face differs
(68:00 `none`). On the board:

| Test | Result |
|---|---|
| Auto from cold: WARMING UP during the boost; in the 45 s coast the neutral baby without text; then the face by the skin | pending |

**2026-12-10, WARMING UP on the 4" TFT** (`build-babywarmer/plan2040.uf2`;
`tft/st7796/` = st7796 `0309bed`, branch `babies`: for `BABY_WARMING`
with the sensor on, WARMING UP in orange under the neutral baby, in CHECK
SENSOR's place; `baby.c/h`, `baby_bitmaps.h`): plan2040 never sent
`BABY_WARMING`, so `/dev/tft/face` now takes `warming`, and `tftwire`
writes it during the warm-up's boost and coast (`/dev/state`; Leon: boost
+ coast, so the screen doesn't flip to COLD for the 45 s coast), then the
skin vs the setpoint as before. The ST7735 shows its cold face for
`warming`, as it did in the boost. On the PC: 38 tests ok; `bwsim`: the
face `warming` in the boost (1:10-6:00) and the re-boost and coast after
the raise to 37 (67:00-68:00), only the faces and the bytes sent differ.
On the board:

| Test | Result |
|---|---|
| Auto from cold: the neutral baby with WARMING UP during the boost and the 45 s coast, then the face by the skin (cold/ok) | ok (2026-12-10, Leon), but WARMING UP in the coast, with the heater at 0 %, looks a bit confusing |
| Sensor off during the boost: CHECK SENSOR blinking instead of WARMING UP | pending |

**2026-12-10, LOW silent; the big display blinks 0.5 °C under too**
(`build-babywarmer/plan2040.uf2`): the users: no sounding LOW alarm, only
the blinking 7-segment display when the skin is 0.5 °C off the setpoint.
The boot script's `alarm` job no longer lists `/dev/alarm/templow`: no
beeps at 1 °C under, no buzzer at 2 °C; the LOW LED and the TFT warning
stay. New `/dev/guard/under` (the guard: 0.5 °C under, until 0.3 °C, with
LOW's quiet rules: the warm-up reached, not in the coast, the setpoint
steady 10 min); `ledwire` blinks the big display on it, as on 0.5 °C over.
A deliberate departure from IEC 60601-2-21's deviation alarm, noted in
the README and IFU.md. Entering safe mode still beeps once (`-1
/dev/alarm/sensor`, unchanged). On the PC: 38 tests ok; `bwsim`: the
draught (44:00-52:44) LOW warn and on without a sound, the big display
blinking; no blinking in the warm-ups or for 10 min after the setpoint
raises (21:00, 66:00); a temporary copy logging every buzzer start: one
beep at each safe entry (6:03, 10:31, 30:21, 40:11), none during LOW.
Review (2026-12-10): a baby that really cools 3 C under for 20 s is
taken as a sensor off the baby (safe: one beep, 90 % of the
feed-forward, less than the PID gave), and with LOW silent that beep is
the only sound. Leon: kept as is; safe mode catches the sensor off the
baby well. On the board:

| Test | Result |
|---|---|
| Auto, settled, the skin sensor cooled 0.5-1 °C under (e.g. a fan, or lift it a little): the big digits blink, no sound | pending |
| 1-2 °C under: the LOW LED and the TFT warning, still no sound | pending |
| A warm-up from cold: no blinking until it has reached the setpoint | pending |
| Safe mode (take the sensor off the baby): CHK and one beep | pending |

**2026-12-10, the 4" TFT dark until the hours are up** (`build-babywarmer/plan2040.uf2`,
together with the entry below; `tft/st7796/` = st7796 `6a65f6b`, branch
`babies`: `display_backlight()`, `display_init()` leaves the backlight
off, asked for by plan2040): power-up was graphical, text, graphical.
Now `/dev/tft/backlight`: the boot script lights it after the hours
line, and the `tftflush` task lights it only after its next redraw, so
the first thing seen is the hours. The lamp test in `board_init()` no
longer lights the 4" backlight (the 1.8" one: as before). Nothing lit
it 10 s after the display started (a `/fram/boot` without the line): on
by itself, `tft: backlight on by itself` on the console. The st7735
didn't get `display_backlight()` (Leon: no trouble there): lit from
power-up as always. On the PC: 38 tests ok, the new `tfttest` (dark
after `display_init()`, on by itself at 10 s, the text drawn before it
lights); `bwsim` logs the pin: lit at 0:03 with the hours screen,
`bwsim7735` lit from the start. Firmware: st7796 515 KB, st7735 240 KB.
On the board:

| Test | Result |
|---|---|
| Power-up: the TFT dark (7-segment lamp test and beep as before), then `hours = ...` on the first line, 2 s later the warmer screen; no warmer screen before the hours | pending |
| `echo off > /dev/tft/backlight`, `echo on > /dev/tft/backlight` | pending |

**2026-12-09, the hours on one line; the crystal's start-up delay x64**
(`build-babywarmer/plan2040.uf2`): the users want only the machine
hours, so the boot script writes one line, `  hours = 1234:30` (`label`
can only put words before a value; `10:40 hours` would need a suffix in
`label`, an OS change for `../plan2040_ideas`). A hang at power-up since
the 4" TFT, about 1 in 10 (Leon): the backlight on, the alarm LED dimly
lit, the rest dark, no USB; only power off and on helps. The firmware
never ran: its first act, `board_init()`'s lamp test (all digits, the
alarm LED fully, a beep), didn't happen; a dim alarm LED is a pin at its
reset state (the ~50 kΩ pull-down against the LED to 3V3), and the
backlight lights by itself (BLK drives the module's NPN; its own
pull-up). So it hangs in the boot ROM or the clock start-up, before
`main()` (no watchdog yet). A first, cheap test:
`PICO_XOSC_STARTUP_DELAY_MULTIPLIER=64` (`configs/babywarmer.cmake`):
the crystal gets ~64 ms to start instead of ~1 ms (the `STARTUP` count
3008, checked in the firmware's `xosc_init`). On the PC: 37 tests ok.
On the board:

| Test | Result |
|---|---|
| Power-up: `hours` and the value on the first line for 2 s, then the warmer screen | pending |
| Power on and off ~20 times: any hang (backlight on, alarm LED dim, no beep)? | pending |

**2026-12-09, the machine hours at power-up** (`build-babywarmer/plan2040.uf2`):
the end of `apps/babywarmer/scripts/boot` puts the TFT in text mode,
`babywarmer` and `machine hours` with `/dev/hours` under it (centred,
`label`'s quoted spaces indent the value), `sleep 2000`, then back to
graphical. The jobs start before it, so nothing in the control waits.
Not changed: the panel's `display_init()` draws the warmer screen first
(the st7796 repo's). On the PC: 37 tests ok; `bwsim` has a fake
`/dev/hours` (1234:30) and logs the TFT mode: text at 0:03, graphical at
0:05; the warmer's status lines are the same, the display gets ~666 KB
more (two full-screen redraws). On the board:

| Test | Result |
|---|---|
| Power-up: text screen with `babywarmer`, `machine hours` and the same value as `cat /dev/hours`, for ~2 s, then the warmer screen | ok (Leon): the warmer screen first (the panel's `display_init()`), then the text, 2 s later the warmer screen. Users: only the hours, on the first line |
| The buttons, buzzer and 7-segment displays work during those 2 s | pending |
| A board with a `/fram/boot` doesn't show it (that script replaces the built-in one; `ls /fram`) | pending |

**2026-12-09, HIGH and the hot face only above 35.5 °C skin**
(`build-babywarmer/plan2040.uf2`): Leon: a skin above the setpoint but
not above 35.5 °C isn't dangerous, so no HIGH alarm (no beeps, no
buzzer, no HIGH LED) and the TFT shows the OK baby, not HOT, however
far above a low setpoint. Above 35.5 °C as before (+1 °C beeps, +2 °C
the buzzer, HOT); they clear below 35.3 °C. Unchanged: the big display
blinks from +0.5 °C, the relay drops at +3 °C. One number for both,
`apps/babywarmer/hot.h` (`HOT_MIN_C`), read by the guard and `tftwire`.
On the PC: 37 tests ok; `bwsim` (and `bwsim7735`) run 25 minutes
longer, the same output up to 135:00: setpoint 33.0, a lamp: the skin
2.3 °C over at 35.27 with no HIGH and the face ok; 35.6 at 142:48: HIGH
on, the buzzer, hot; the relay off at 36.0; HIGH off at 150:23 below
35.3. On the board:

| Test | Result |
|---|---|
| Setpoint e.g. 33.0, the skin sensor warmed to 34.5-35.3 (a hand): big digits blink, no HIGH LED, no beeps, the OK baby | ok (2026-12-09, `LH20261209-ce74a78`) |
| Warmed above 35.5: HIGH, beeps/buzzer, HOT; back below 35.3: quiet, OK | ok |
| Setpoint 36.5, skin 37.6: HIGH + beeps and HOT as before | ok |

**2026-12-09, the baby pictures, final layout** (branch `st7796`;
`build-babywarmer/plan2040.uf2`; `tft/st7796/` = st7796 `b0e85e1`,
branch `babies`, copied as its HANDOFF.md says; `tft/st7735/`
unchanged): COLD / HOT written above the cold and hot baby; CHECK
SENSOR under the baby while the probe blinks; manual mode always the
neutral baby, without the probe; the bargraph bright red; the bottom
row APGAR left, AUTO/MANUAL in the middle (no longer the icon column's
4th icon), SET right. `heat_indicator.c/h` are gone from the st7796
(st7735-only now: `configs/babywarmer.cmake`, `tests/host/Makefile`);
`display.h` is the same. On the PC: 36 tests ok; `bwsim` differs only
in the bytes sent (173 MB by 53:00, was 155 MB: the blink now ~14 ms of
SPI). Firmware: st7796 507 KB (was 527 KB), st7735 232 KB. On the board:

| Test | Result |
|---|---|
| The bottom row: APGAR left, AUTO/MANUAL in the middle, SET right; the icon column FAIL, ALARM, SENSOR | pending |
| COLD / HOT above the baby; the bargraph red | pending |
| Sensor off (`chk` on): the probe and CHECK SENSOR blink | pending |
| Manual: the neutral baby, no probe | pending |
| ST7735 build still as before | pending |

Leon, 2026-12-09: tested on the board, it works.

**2026-12-08, the baby pictures on the ST7796** (branch `st7796`;
`build-babywarmer/plan2040.uf2`; `tft/st7796/` = st7796 `5800306`,
branch `babies`, copied as its HANDOFF.md says; `tft/st7735/`
unchanged): the emoji face is replaced by a picture of the whole baby
(OK / cold / hot; warming and none the neutral one), the skin probe on
it taped on, or blinking red while `chk` is on (`sensor_connected` =
!chk); no heater rod and rays, the heater power a vertical bargraph on
the right; APGAR bottom left, SET bottom right. `display.h`'s API is
the same, so no plan2040 code changed. On the PC: 36 tests ok; `bwsim`
differs only in the bytes sent (1.51 MB in the first 3 minutes, was
1.26 MB; 153 MB by 51:00, was 78 MB: the probe blinking while `chk` was
on, 6:03-17:00, ~12 ms of SPI every 500 ms). Firmware: st7796 527 KB
(was 535 KB: the pictures are run-length encoded, 4 pictures + 2
probes 170 KB against 154 KB raw for the 3 faces; the smaller digits
and panel save 24 KB), st7735 232 KB. On the board:

| Test | Result |
|---|---|
| The screen: icons, the baby picture, heater bargraph, APGAR and SET at the bottom, orientation and colours | pending |
| The pictures: cold at boost, OK in pid; neutral in manual, safe, none | pending |
| The probe: taped on normally; blinking red with the SENSOR icon while `chk` is on (safe mode, or the skin sensor off the baby) | pending |
| No sluggishness while the probe blinks and at a picture change (~45 ms): buttons, 7-segment displays, the shell | pending |
| Start-up time against the 12-05 build | pending |

Leon, 2026-12-09: tested on the board, works very nice.

**2026-12-05, the 4" ST7796 TFT** (branch `st7796`;
`build-babywarmer/plan2040.uf2`, and `build-babywarmer-st7735/plan2040.uf2`
for the way back; `tft/st7796/` = st7796 `79edc7f`, branch `landscape`;
`tft/st7735/` = st7735 `7ca8f22`): the panel is a build choice
(`BABYWARMER_TFT`, st7796 the default); the setpoint on the ST7796
(`/dev/tft/setpoint`, steady), `/dev/tft/panel`. On the PC: `bwsim`
(st7796) and `bwsim7735` (st7735, the same output as before, so nothing
changed for it), 36 tests ok; the st7796 run differs only in timing (its
start-up is 240 ms longer; events a second or so apart). Measured in
bwsim: the st7796's biggest redraw blocks ~200 ms (at start-up), while
running up to ~50 ms (3 bursts over 50 ms in 2 hours, at mode changes;
109 of 20-50 ms; most 5-20 ms); the st7735 at most ~30 ms. Firmware: st7796
535 KB flash (+303 KB of artwork), st7735 232 KB. On the board:

| Test | Result |
|---|---|
| ST7796: banner, `cat /dev/tft/panel` | pending: `st7796` |
| The screen: icons, face, heater bar, APGAR, orientation and colours as on the st7796 bench | pending |
| Auto: the setpoint shown; UP/DOWN changes it (steady, no blinking) | pending |
| Manual: the SET row shows the heater power | pending |
| Text mode (`run tftmon`) and back (`echo graphical > /dev/tft/mode`) | pending |
| No sluggishness: buttons, the 7-segment displays, the shell while the screen redraws (alarm blinking, a mode change) | pending |
| ST7735 build (`build-babywarmer-st7735`) on the 1.8" panel: as before, `cat /dev/tft/panel` says `st7735` | pending |

Leon, 2026-12-08: the 4" display works well. Start-up is 1-2 s slower
than with the st7735. Known: the st7796's init sleeps 240 ms longer
(two more 120 ms waits), and its first full-screen fill is ~4x the
st7735's; the rest of the 1-2 s is not explained yet.

**2026-12-01, the TFT: no face, APGAR pause and reset**
(`build-babywarmer_v1/plan2040.uf2`; `tft/` = st7735 `5c562d7`, then
`f51c4c8`: AUTO/MAN as words, the thermometer hidden with the face; from
the st7735 chat's answer to `apps/babywarmer/TFT-CHANGES-WANTED.md`, in git at `b19dbf1`):
no face in manual, safe and none (the sensor is often elsewhere, or the
reading isn't trusted); the APGAR clock: START starts, pauses (the time
blinks), continues; START held 2 s resets to 00:00, stopped. The buttons
driver tells whether a button is held (`button_down()`). On the PC:
`bwsim` presses START, START again, and holds it 3 s (the reset at 2 s,
no press on release); the face column shows `none` in manual and safe.

| Test | Result |
|---|---|
| Manual mode, safe mode | ok (2026-12-01, `LH20261201-9c32ac1`): no face on the TFT; auto with a trusted reading: the face again |
| START, START, START | ok (2026-12-01, `LH20261201-9c32ac1`): running, paused (the time blinks, no yellow flashing), running again from the frozen time |
| START held 2 s | ok (2026-12-01, `LH20261201-9c32ac1`): 00:00, stopped; releasing it does nothing; the next press starts it |
| The mode icon (st7735 `f51c4c8`) | ok (2026-12-01, `LH20261201-9c32ac1`): the word AUTO (white) or MAN (orange) instead of the gear/hand |
| The mode icon (st7735 `a4dd34c`, 2026-12-02) | pending: MAN in white, the same as AUTO (was orange) |
| No face (st7735 `f51c4c8`) | ok (2026-12-01, `LH20261201-9c32ac1`): the thermometer next to the face hidden too; the divider stays |

**2026-12-02, manual mode: no over-temperature alarm** (users: in manual
the sensor is often elsewhere, and a high reading started the alarm):
in manual the skin reading alarms nothing and cuts nothing: no HIGH
above 39 °C any more, and the relay's cut at 3 °C above the setpoint is
auto only (the setpoint means nothing in manual; it silently stopped the
heater). Manual's safety is the check timer (above 25 % for 12 min) and
the heater-current checks. On the PC: all tests unchanged (the simulator's
manual stretch never reaches 39 °C).

| Test | Result |
|---|---|
| Manual, the skin sensor warmed above 39 °C (a hand, or the heater) | pending: no HIGH, no buzzer, the heater keeps the manual power (bargraph); back in auto: HIGH as before |

**2026-12-02, the big display blinks at +0.5 °C** (users): in auto, the
skin temperature blinks as in safe while it reads 0.5 °C or more above
the setpoint, and stops at 0.3 °C or less, so a reading on the border
doesn't flicker (`ledwire`). No sound (HIGH still warns at +1 °C). On the
PC (`bwsim`): blinking under the phototherapy lamp (23:00, 36.8 of 36.0)
and at 90:00 (37.5 of 37.0), steady again at 36.3 and in manual.

| Test | Result |
|---|---|
| Auto, the skin warmed to 0.5 °C above the setpoint (a hand) | pending: the big digits blink; back at 0.3 °C or less above: steady |

**2026-12-02, no new boost within 5 minutes of the last** (users: with
the sensor out of the bed, the boost goes to safe after 5 minutes, but a
nurse switching off and on started a new 80 % boost each time, and the
heat piled up). The guard notes the last "blind" heat (the boost, or
safe/none in auto, lasting a minute or more); auto starting again within
5 minutes of it (a power cycle, or MANUAL twice) goes to safe at once
(moderate heat, one beep, CHK) instead of a new warm-up. The resume keeps
that time across a power cut (`/fram/resume` ... `blind <s>`,
`/dev/guard/blind`); the guard waits for the resume's first run. On the
PC: `bwsim` presses MANUAL twice at 10:00/10:30, in safe after the
no-rise: `safe: auto again 30 s after a boost or safe (no new boost within
5 min)`; `resumetest`: `blind 42` saved, the guard told 165 s after 2 min
off.

| Test | Result |
|---|---|
| Sensor out of the bed, auto: safe after 5 min; then off/on within a minute | pending: no boost; `guard: safe: auto again ... s after a boost or safe`, moderate heat, one beep |
| The same with MANUAL twice | pending: the same |
| Switch on, MANUAL at once (manual), auto 2 min later | pending: a normal warm-up (the 1-2 s of boost at power-on doesn't count) |

**2026-12-02, a code review and clean-up** (no change in behaviour:
`bwsim` byte-for-byte the same at every step, 30 tests ok). The guard's
once-a-second function cut into named steps (`read_all`,
`auto_switched_on`, `judge`, `watch_trusted`, `track_blind`,
`hardware_safety`, `publish_alarms`), its header rewritten as a current
description; the device read/write helpers copied into seven files
replaced by `kernel/fsutil.{h,cpp}`; dated notes out of the comments (the
why kept, the history is in git); the thresholds and the words files use
to talk to each other in tables above; `/dev/seg7small/blink` (unused)
and the done `TFT-CHANGES-WANTED.md` removed. The babywarmer firmware
2.3 KB smaller. Two bugs found on the way:
- **`fs_read` passed on a device's full text length**, longer than the
  buffer when the text was cut (snprintf's return). The resume read
  `/dev/guard` into 8 bytes and put its end marker at that length: in
  safe (an ~80-character reason) a zero byte ~70 bytes past the buffer,
  on the stack, once a second, in every firmware since the resume. Fixed
  in `kernel/fs.cpp` (the length capped for every caller).
- **`bwsim`'s device table overflowed** (64 on the PC, 96 in the
  firmware's config): `/dev/tft/clear` was dropped. The simulator now has
  the firmware's 96.

| Test | Result |
|---|---|
| Everything as before, and safe for a while | pending: no visible change; the stack overflow in safe is gone |

**2026-12-02, the RTC after a long time unused** (TODO safety net item 4;
the RTC's backup is a supercap, flat after about a month without power):
- a clock that lost its time (VL, or an impossible time) is restarted at
  boot at 2026-01-01 00:00:00 (`dev/rtc.cpp`), said once:
  `rtc: had lost its time, restarted at 2026-01-01 00:00:00; set it: ...`;
- the no-re-boost rule no longer depends on the clock: when the resume
  can't know how long the power was off (no valid time, or a clock earlier
  than the last save), the settings go to the defaults as before, but the
  last boost or safe counts as just now, so within 5 minutes of one auto
  starts in safe, not in a new boost (before, the protection was lost
  exactly when the RTC was empty). With the RTC dead for good, every start
  is then in safe: slower warm-ups, never a boost on a guess.
On the PC: `drvtest` boots with VL set (restarted, VL off); `resumetest`
with the RTC not answering after a boost (`counted as just now`).

| Test | Result |
|---|---|
| `echo 2026-12-02 12:00:00 > /dev/rtc`, then it runs on | pending: as before (the restart only acts on a lost time; seen on the PC) |

**2026-12-01, the setpoint by the stops .0 .2 .4 .5 .6 .8** (users wanted
0.5 °C steps: fewer clicks, less wear, faster; IEC 60601-2-21 201.7.4.2
allows "resolution at intervals not greater than 0,2 °C"; Leon: 0.2,
with .5 as a stop, so 36.5 is reachable). `adjust` takes a list of stops
within each whole number (`adjust ... 0,.2,.4,.5,.6,.8 5`): UP to the
next stop above, DOWN to the next below; a value between stops (from
the shell) lands on the nearest one that way. Six presses a degree;
held, 35.0 → 37.0 in about 2.3 s. `sptest` steps through them.

| Test | Result |
|---|---|
| UP/DOWN in auto | ok (2026-12-01, `LH20261201-9c32ac1`): 35.0 → 35.2 → 35.4 → 35.5 → 35.6 → 35.8 → 36.0, and back; held, 35.0 → 37.0 in about 2.3 s |

**2026-12-01, a power-on beep** (Leon): with the lamp test at power-on,
`board_init()` lights the alarm LED and beeps 150 ms: a self-test of the
buzzer, and a reboot loop (a fault at every start) beeps every ~12 s
instead of going unnoticed. The firmware safety net (the watchdog, the
guard) and two gaps to close are in TODO.md.

| Test | Result |
|---|---|
| Power-on | ok (2026-12-01, `LH20261201-9c32ac1`): a short beep and the alarm LED with the lamp test; the LED off once the boot has run (no alarm) |

**2026-12-01, more users' feedback** (`build-babywarmer_v1/plan2040.uf2`):
the setpoint at most 37.0 °C (the hold of UP up to 39.0 and
`/dev/setpoint/high` gone); in safe one beep as it starts instead of a beep
every 5 s ("annoying"; the blinking skin display says it): `alarm`'s new
`-1` list (`/dev/alarm/sensor`), the alarm LED lit throughout. Both
sensors gone (none) stays continuous. On the PC: `sptest`, `alarmtest`
(one beep, quiet after, one again on the next safe), `resumetest` (38.5
asked: 37.0), `bwsim`.

| Test | Result |
|---|---|
| UP held in auto | ok (2026-12-01, `LH20261201-9c32ac1`): stops at 37.0, also when held on |
| The sensor out (safe) | ok (2026-12-01, `LH20261201-9c32ac1`): one beep, then quiet; CHK, the big digits blinking, the alarm LED lit |

**2026-11-30, users' feedback; the front panel lit at power-on**
(`build-babywarmer_v1/plan2040.uf2`): users find the warmer behaves well
and the temperature response good. But at power-on the 7-segment display
and the TFT stayed dark for 2-3 s, as if ONOFF hadn't been pressed: the
kernel waits up to 3 s for a USB terminal before the devices start (so
boot messages reach it), and the lamp test only came after. Now
`boards/babywarmer_v1` lights every digit, dot and LED and the TFT
backlight in `board_init()`, before that wait (the old warmer's lamp
test at once); the seg7 device's 1 s lamp test follows and clears it.
`bringup` is unchanged (it keeps every output off).

| Test | Result |
|---|---|
| Power-on | ok (Leon): the whole front panel lit at once, then the normal display |
| Power-on with minicom attached | ok (2026-11-30, after flashing): `ntc: ...`, the banner, the boot script and `resume: restored ...` all on the terminal |

**2026-11-30, the firmware version in the banner** (Leon: "hard to know
what runs the babywarmer"; the old warmer had a hand-written
`LH20260427`): `cmake/version.cmake` writes `plan2040_version.h` at every
build, LH + the date of the last commit + its short hash, `+` for
uncommitted changes. The banner reads `plan2040 on babywarmer_v1,
LH20261130-<hash>`; `cat /dev/version` gives it any time (both configs).
On the PC the banner stays as it was (no version there).

| Test | Result |
|---|---|
| Boot banner | ok: `plan2040 on babywarmer_v1, LH20261130-c45e2bf` |
| `cat /dev/version` | ok: `LH20261130-c45e2bf` |

**2026-11-26, the logged warm-up and the sensor off the baby**
(`build-babywarmer_v1/plan2040.uf2`, logged by Claude over the USB
serial port: `plan2040-logs/warmup-2026-11-26.log`,
`sensoroff-2026-11-26.log`). Pre-tests 1-4 first.

| Test | Result |
|---|---|
| 1: manual 10 %, relay, SSR, current | ok: relay `on`, SSR `on`/`off` with ms, current ~20 off, 220-236 on (~1.5 s of 15 s): the threshold 50 is well clear of both |
| 2: skin and room NTC; a finger on the skin NTC | ok: both 23.3; the skin climbs smoothly 0.3-0.4 °C/s |
| 3: auto, setpoint 30.0, a finger | ok: HIGH + beeps at 1 °C over, continuous at 2 °C, the relay off at 3 °C, MUTE; letting go: the guard's safe (the fall), as expected |
| 4: UP held 3 s at 37.5 | ok: on to 39.0, the small display blinking; DOWN locks it again |
| Warm-up to 37.0 (boost 80 %), logged | ok, slow: boost 6:00 (25.6 → 34.0), coast 48 s (→ 35.4, still rising), then **stuck at 35.4-35.9 for 10 min** and 37.0 at 23:42; peak 37.3 (+0.3, no overshoot); steady 36.9-37.3 for 20 min at 45-49 % (feed-forward 30 %: the integral carried +18.6 %); no alarms |
| The skin sensor thrown out of the bed (at 37.0), logged | ok: safe 16 s later (`skin fell to 34.6 C in 3 s`), heating 38 % (the room table), CHK, buzzer |
| The sensor back | **not ok:** the skin settled at 34.2-34.4 under the safe power, never within 2 °C of 37.0: no recovery in 15 minutes. The continuous buzzer in safe too annoying (Leon) |

Changed after it (on the PC: 26 tests ok, the simulator re-fitted to
this warm-up, rms 0.18 °C): the feed-forward 3.7 % per °C of (setpoint −
room) instead of the room tables; safe heats 90 % of it (at most 55 %)
and recovers within 3 °C (was 2); safe beeps every 5 s, both sensors
gone stays continuous; the room-sensor fault its own silent alarm
(`/dev/alarm/room`, CHK); any setpoint raise with the skin more than 3 °C
below boosts again; the PID's part up to +50 %.

| Test | Result |
|---|---|
| Warm-up to 37.0 again, logged (`warmup2-2026-11-26.log`) | ok: boost 6:41 (25.1 → 34.0), coast → 35.5, the PID from 55 %, **37.0 at 10:19** (was 23:42); peak 37.7 (+0.7) at 14:35, then a slow wave 37.6 → 36.6 → 37.2 (the integral seeded +3 % after the coast); steady 48 % at 37.1 in 24.6 °C (K ≈ 3.8). LOW blipped 14 s at 8:04 as the skin passed 36.0: the icy face Leon saw in run 1 too (fixed: the warm-up counts as reached within 0.8 °C, not 1.0) |
| The sensor out and back, logged (`sensoroff2-2026-11-26.log`) | ok: safe 13 s after the fall, 41 %, beeps; sensor back after 3:40: the skin settled at ~34.6 under 41 %; **recovered** at 34.6 (within 3 °C) after ~10 min. Not ok after that: LOW alarm (continuous) at once, 2.4 °C below, and the PID continued from the safe power (integral -11.7 %): 41 → 46 % in 5 min, 34.6 → 35.4. The small display showed the power in safe: looked like manual (Leon) |

Changed after it: recovery from safe is a new warm-up (LOW quiet until
within 0.8 °C; the PID fresh from the feed-forward, or a boost if more
than 3 °C below); the small display shows the setpoint in safe.

| Test | Result |
|---|---|
| The sensor out and back again, logged (`sensoroff3-2026-11-26.log`) | ok: safe 12 s after the fall, 40 %, beeps, the small display at 37.0; recovered at 35.2 (10 min after the fall); no LOW; the PID from 49.8 %, 37.0 five minutes later; **overshoot to 37.9** (+0.9) |
| Warm-up 3, cold bed, logged (`warmup3-2026-11-26.log`) | ok: boost 7:38 (24.5 → 34.0), 37.0 at 18:35, peak 37.4, no LOW blip, within ±0.3 °C from 23:40; the cold bed needed 52 % at the end (4.3 % per °C) |

Changed after it: the PID's integral only moves within 1 °C of the
setpoint (`/dev/pid/band`). Compared on a model of `warmer` fitted to
these runs (it reproduces their peaks within 0.1-0.3 °C): the recovery's
overshoot 37.8 → 37.2, a +1.5 °C step 37.7 → 37.2, after a draught 39.2
→ 37.2; about 2 minutes slower to 37.0 after a recovery or a step.

| Test | Result |
|---|---|
| Warm-up 4, cold bed, a cooler evening, logged (`warmup4-2026-11-26.log`) | ok but **overshoot 38.3 (+1.3)**, HIGH + beeps ~15:00-19:00: boost 7:17 (23.6 → 34.0), coast → 35.7, the PID from 54.5 % (feed-forward 49.6 in a 23.3 °C room + the +3 % start), 37.0 at 9:51; steady 43.6 % at 37.1 in 24.9 °C: 3.57 % per °C (run 3: 4.3 early). The band isn't the cause (the model: 38.1 with, 38.2 without) |
| The TFT face during warm-up 4 | ok: cold from the start, no LED or beeps meanwhile (`low` 0) |
| The sensor out and back, logged (`sensoroff4-2026-11-26.log`) | ok: safe 15 s after the fall, 40 %; recovered at 34.6, the PID from 52.3 %, no LOW; 37.0 after 11:06 (the integral only from 36.0 on), **peak 37.0** (was 37.9) |

Changed after it: the integral starts at 0 after the coast (was +3 %).
The model: the warm-up peak 0.3-0.4 °C lower (tonight's 38.3 → ~37.9),
about 3 minutes slower with a cold bed.

| Test | Result |
|---|---|
| Warm-up 5 from a cold bed, logged (`warmup5-2026-11-27.log`) | ok, **the best so far**: boost 7:54 (23.6 → 34.0), coast → 35.1, the PID from 54.7 %, within 0.3 °C from 15:00, 37.0 at 20:46, **peak 37.0 (+0.0)**, then 36.8-37.0 at 48 %; no LOW, HIGH, CHK or FAIL. (Part of the difference with warm-up 4 is the load: 35.1 after the coast against 35.7.) |
| The sensor out and back, logged (`sensoroff5-2026-11-27.log`) | ok but slow: safe 14 s after the fall, 39 %; recovered at 34.2, the PID from 51.7 %, no LOW; **stuck at 36.0 for ~6 min** (the edge of the band: the proportional part alone, 43 + 3 %, short of the 49 % this load needed), then 37.0 at 25:44 after the recovery, peak 37.0 |

**The room NTC sits in the metal pole that carries the heater head**
(Leon): its reading rose 1-2 °C in every run, also late in the evening
(run 4, 21:42-22:41: 23.3 → 24.8) and back to ~23.2-23.8 after a pause.
The pole conducts the heater's heat. So the feed-forward (and the safe
power) used a room ~1.5-2 °C too warm: ~7 % too little power, which the
slow integral had to make up (the stall at 36.0 above). K = 3.7 was
fitted against that warm reading too: against the real room it's
probably ~3.5.

| Test | Result |
|---|---|
| A thermometer at bed height next to `/dev/ambient` during a run | skipped (no second thermometer); instead the NTC was moved |
| The room NTC moved behind the pole, away from it (Leon, 2026-11-27), then a logged run (`nosensor-2026-11-27.log`) | ok: the room reading 24.0 → 23.3 in 25 min while heating (it rose 1-2 °C in every run before) |
| Warm-up with the skin sensor not in the bed (same log) | ok: **safe at exactly 5:00** (`skin rose only -2.7 C`: the loose sensor cooled), 44.6 %; the sensor on the bed: 23.9 → 34.9 in 6 min under safe; recovered at 35.2, PID from 54.6 %, no LOW, **37.0 4.5 min later** (no stall), peak 37.5 (+0.5): the feed-forward now ~6 % high, steady 48 % at 37.3 °C in 23.4 °C: K ≈ 3.45 |

Changed after it: `FF_K` 3.7 → 3.5 (this run, and the first warm-up
recalculated against the real room, both give ~3.5); the no-rise message
says "fell 2.7 C" when the skin fell.

| Test | Result |
|---|---|
| Warm-up 6 from a cold bed with K 3.5, logged (`warmup6-2026-11-27.log`) | ok, **the best so far**: boost 7:41 (23.4 → 33.9), coast → 35.2, the PID from 50.4 %, within 0.3 °C from 16:21, 37.0 at 19:06, **peak 37.0 (+0.0)**, then 37.0 at 49 %; the integral rose quietly to +3.7 % (a cold bed needs more at first), never negative; no LOW, HIGH, CHK or FAIL; the room reading +0.4 °C in 22 min (was +1.5-2 °C with the NTC in the pole) |
| The skin sensor moved from the centre to a corner of the bed, logged (`corner-2026-11-27.log`) | ok: the reading fell 37.0 → 33.6 in 1:45 (0.05 °C/s, slower than the fall check); LOW warned, then alarmed (2 °C below) for ~1 min while the PID pushed 48 → 58 %; then **safe** (`skin 33.6 C, more than 3 C below the setpoint for 20 s`), 41 %. The corner reads ~4 °C below the centre at the same power |
| The sensor back in the centre (same log) | ok: recovered at 34.7, new warm-up, no LOW; the last 0.6 °C took 8 min (the integral, Ti 200 s), 37.0 15:30 after the recovery, peak 37.4 (+0.4), then 37.2 |

**A known limit, confirmed:** a sensor 4 °C too cold (the corner) is
caught (safe heats less); a sensor only 1-2 °C too cold (half-way to the
edge) would not be: the PID would heat the centre 1-2 °C too warm, with
no alarm. Only the placement can prevent it (IFU.md section 4: the centre
of the abdomen, facing the heater, checked every time the baby is).
| A fan on the baby (a draught), logged | pending: how fast the PID follows (Kp 3, Ti 200 s): tuning |

**2026-11-26, the first warm-up, and what changed after it**
(`build-babywarmer_v1/plan2040.uf2`): the heater element and the right
NTC connected. Setpoint 37.0 in auto: boost (80 %), the skin rose slowly,
~25 min to 37.0, then **overshot to 38.5** and came down. HIGH and LOW lit
without the buzzer (as designed then: the buzzer only at 2 °C off).
Changed after it: setpoint minimum 30.0, the PID and the guard's cap
in auto up to 100 % (boost stays 80 % until a logged warm-up), a beep every
5 s at 1 °C off, power-up in auto. On the PC: 26 tests ok (`alarmtest`
new; `bwsim`: every guard and alarm event within seconds of before).

| Test | Result |
|---|---|
| First warm-up, setpoint 37.0 (80 % boost) | done: ~25 min to 37.0, overshoot to 38.5 |
| Power-up (after > 10 min off) | pending: auto, `35.0`, boost at 80 %, no `guard: none` at boot |
| DOWN held in auto | pending: down to 30.0 |
| Skin 1 °C off (a lamp, a fan) | pending: LOW/HIGH lit, a short beep every 5 s; MUTE: quiet a minute; 2 °C off: continuous |
| The next warm-up, logged | pending: `watch 1000 monitor` logged over the serial port, for the overshoot |

**2026-11-25, the babywarmer firmware's first boot on the PCB**
(`build-babywarmer_v1/plan2040.uf2`): the wrong NTC on the skin input
still, the heater element not connected.

| Test | Result |
|---|---|
| Boot | ok: `ntc: using the built-in table`, the built-in boot script, 10 jobs; big display the skin (13.8, the wrong NTC), small display `10.0` (manual %), bargraph 1 dot; TFT on |
| START | ok: the APGAR clock starts |
| MANUAL | ok: auto, small display `35.0`, bargraph to 80 % (boost) |
| UP/DOWN in auto | ok: 0.1 °C a press, fast when held, 34.0-37.5 |
| UP/DOWN in manual | ok: 5 % a press, fast when held, 0-80 % |
| The alarm after a while, MUTE | ok: `/dev/alarm/heater` = `on: no current while switched on (element, fuse or SSR?)`, the others off, `/dev/guard` ok: correct, the element isn't connected; the TFT blinks the yellow failure triangle, the red bell and the heater rod; MUTE: quiet for 1 minute |
| First boot after `mkfs` | ok: `resume: defaults: /fram/resume: no such file` |
| Power off ~1 min, on | ok: `resume: restored: manual, 34.0 C, manual 10 %; power was off 1 min` (the settings left by the DOWN test) |
| `select` line printed cut short | ok: minicom's line width; a wider window shows the whole line |
| UP held 3 s more at 37.5 | pending: on to 39.0, small display blinking |

**2026-11-25, babywarmer_v1 bringup** (`build-babywarmer_v1/bringup.uf2`,
the cpu_rp2040 board in the babywarmer PCB, START and LAMP on their new
pins). The NTC on the skin input is still the wrong type (to be
replaced), so the volts only show the inputs work.

| Test | Result |
|---|---|
| `bringup` at power-up | ok: local bus `0x50 0x51`, header bus `0x48 0x52`; fram ok (1605 ms); rtc ok, kept its time since the `set`; eeprom ok (65536 bytes, 128-byte pages, 166 ms, non-destructive); adc ok: in0 0.591 V, in1 0.299 V, in2 0.614 V, in3 0.299 V, skin pair 0.291 V, room pair 0.313 V; summary all ok |
| `all` again | ok: the same, the ADC within 20 codes (~1 mV) |
| Every button | ok: lamp, start, mute, down, up, manual: each `pressed` and `released` once |
| Outputs | ok: only the alarm LED blinks (the 1 Hz heartbeat); 7-segment and TFT dark, as `bringup` keeps every other output off |

**2026-11-25, buttons START and LAMP moved** (`build/bringup.uf2`,
cpu_rp2040): START from GPIO28 to GPIO10, LAMP from GPIO29 to GPIO27,
so GPIO28/29 stay free for the 9P UART to other boards (UART0 TX 28,
RX 29). The wires and their 3k3 pull-ups moved along.

| Test | Result |
|---|---|
| `bringup` at power-up | ok: i2c scan `0x50 0x51`; fram ok (8192 bytes, 1608 ms, non-destructive); rtc ticking, `VL: time not trusted` (it had lost its time); summary `i2c ok, fram ok, rtc ok`; the alarm LED blinks `bringup`'s 1 Hz heartbeat |
| Every button | ok: mute, lamp (GPIO27), start (GPIO10), manual, down, up: each `pressed` and `released` once |
| `set 2026-11-25 13:25:40`, `time`, `all` | ok: the RTC keeps the time (`13:25:47` seven seconds later), `control_1=0x00 control_2=0x00`, VL clear: `rtc: ok` |

**2026-11-24, the NTC table** (step 3g, `build-babywarmer_v1/plan2040.uf2`,
after the hack): the table format and generator, `/dev/ntc/*`, the
built-in MF58 table, writing to the EEPROM in the background. On the PC:
`luttest` (the generator against the physics), `eetest` (writing,
verifying, booting, power cut, damaged EEPROM, against a fake 24C512).

| Test | Result |
|---|---|
| Boot, EEPROM empty | pending: `ntc: using the built-in table (the EEPROM is empty)`; `cat /dev/skintemp` a plausible temperature (now with the MF58 curve, no longer the substitute's) |
| NTC in iced water (0 °C), 25 °C, 37 °C | pending: within a few tenths of the thermometer on the built-in table |
| `cat /dev/ntc/skin` | pending: the code (~ -6600 at 37 °C, 0 at 25 °C) |
| A calibration: points in `/fram/ntc.pts`, `cp /fram/ntc.pts /dev/ntc/lut`, `cat /dev/ntc/status` | pending: writing ..., then `in use: the EEPROM table`; after a reboot still the EEPROM table |
| NTC unplugged | pending: `/dev/skintemp: code ... is outside the calibrated range (open or shorted?)`, the guard: safe |

**2026-11-24, what the nurse sees** (`build-babywarmer_v1/plan2040.uf2`,
after the hack): CHK and the TFT's SENSOR icon from `/dev/guard`, the big
display blinking (safe) or blank (none), the small display showing the
power in safe. On the PC: `bwsim` decodes both displays from the
74HC595 bits, every state as in the table above.

| Test | Result |
|---|---|
| Skin NTC off the baby, auto | pending: CHK on, SENSOR icon blinks, big display blinks the reading, small display shows the power (e.g. `39.0`), buzzer; MUTE: quiet for a minute |
| NTC back on | pending: 2 min later all back: steady skin temperature, setpoint on the small display, CHK off |
| Header SDA off | pending: big display blank, small display the manual %, MAN, CHK on |

**2026-11-24, step 5: the field warmer's control back**
(`build-babywarmer_v1/plan2040.uf2`, after the hack). On the PC
(`bwsim`): after warm-up the PID runs on the feed-forward (30 % +
~7 % integrator in the model); setpoint +2 °C → the PID climbs, no pause;
the room NTC open → `/dev/alarm/sensor` says so, the PID carries on; MANUAL
→ 10 %, UP → 15 %; after a dead ADS1115 back to auto without the false
"safe" of before (108:58). `monitor` prints the field warmer's line.

| Test | Result |
|---|---|
| `watch 1000 monitor` through boost, coast, pid | pending: the field warmer's columns; compare with the April logs |
| Steady state in pid | pending: `heat` near the field's 27 % at a ~28 °C room, `pid_i` a few % |
| `cat /dev/pid/ff` | pending: the table's value for the room (30.0 at 24 °C) |
| UP four times in pid (+2.0 °C), skin near the old setpoint | pending: stays in pid, the power rises, no pause |
| A raise with the skin more than 3 °C below the new setpoint | pending: 5 s later boost (then coast, pid) |
| MANUAL: auto → manual | pending: small display `10`; UP → `15`, never above `80` |
| Room NTC unplugged in auto | pending: buzzer, `cat /dev/alarm/sensor` gives the reason; PID keeps the skin; after 10 min `/dev/pid/ff` 30.0 |
| Warm-up with the sensor out of the bed | pending: safe after 5 min (`skin rose only ... in 5 min`) |
| A normal warm-up at 80 % (`watch 1000 monitor`) | pending: when does the skin rise 0.3 °C? (April logs at 100 %: after ~2.5-3 min; 5 min must leave margin, also in a cool room) |

**2026-11-24, a faulty room sensor: CHK, no buzzer**
(`build-babywarmer_v1/plan2040.uf2`, after the hack): `/dev/alarm/sensor`
"warn" for the room sensor in auto (was "on"); CHK on the LEDs and the
TFT for any sensor alarm (was: the guard not ok). On the PC: `bwsim`
75:01-88:00 buzzer 0, CHK on, the control unchanged.

| Test | Result |
|---|---|
| Room NTC unplugged, auto | pending: CHK lit, no buzzer, big digits steady; `cat /dev/alarm/sensor` = `warn: room sensor: ...`; plugged back: CHK off |
| Skin NTC off the baby, auto | pending: as before: CHK, buzzer, big digits blinking |

**2026-11-24, after a power cut** (`build-babywarmer_v1/plan2040.uf2`,
after the hack): `/dev/resume` and `/fram/resume`, the "resume" task. Off
less than 10 minutes: the mode, the setpoint (above 37.5 back as 37.5)
and the manual % come back; longer, or anything uncertain: the defaults,
with the reason. On the PC (`resumetest`, 25 tests ok): every case above
(see tests/host/README.md); the firmware builds without warnings.

| Test | Result |
|---|---|
| Auto, setpoint 36.5; `cat /fram/resume` | pending: `auto 36.5 10 <RTC time>`, the time renewed every minute |
| Power off 1 min, on | pending: console `resume: restored: auto, 36.5 C, manual 10 %; power was off 1 min`; AUT, WARM (a new warm-up) |
| Manual 40 %, power off 2 min, on | pending: MAN, `40` on the small display |
| Power off 11 min, on | pending: `resume: defaults: power was off 11 min (more than 10)`; MAN, 10 %, 35.0 |
| The hardware buzzer during the cut | pending: sounds until the supercap is empty: how long? |

**2026-11-24, the guard** (`build-babywarmer_v1/plan2040.uf2`, after
the hack): all heater safety in a kernel task, `/dev/guard`,
`/dev/heater/limit`, `/dev/alarm/sensor`, the bumpless handover. On the
PC (`bwsim`): the sensor out from the start → safe after 5 min; falls off
while warm → safe in 21 s, ok 2 min after it's back, the PID continuing
from 39 %; `kill` of the control job → safe in 11 s; the ADS1115 dead →
none, manual at 39 %, UP adjusts, back to auto by itself.

| Test | Result |
|---|---|
| `cat /dev/guard`, `cat /dev/heater/limit` in auto | pending: `ok`, `cap 100.0` |
| Skin NTC off the baby (in the air), auto | pending: within ~20 s `guard: safe: ...` once on the console, buzzer; `cat /dev/heater/limit` = `set <room table %>`; back on: `ok` 2 min later |
| `jobs`, then `kill` the `follow ... /dev/heater` job | pending: ~10 s later `guard: safe: control jobs not running ...`; start it again: `ok` |
| Header SDA off (ADS1115 gone) | pending: `guard: none: ...`, MAN, the manual % on the small display; SDA back: auto again |

**2026-11-23, the heater check against the SSR's real state**
(`build-babywarmer_v1/plan2040.uf2`, after the hack): `/dev/heater/ssr`,
a readable `/dev/relay`, `/dev/alarm/heater` with its reason,
`alarmcheck`'s 1 s current check. On the PC (`bwsim`): no false alarms
in boost any more; a broken element is reported within ~6 s at 39 %
power and clears a second after the repair; a stuck SSR within ~9 s,
relay held off until released.

| Test | Result |
|---|---|
| `cat /dev/heater/ssr` a few times at 25 % | pending: `on <ms>` ~3.8 s of every 15 s, `off <ms>` the rest |
| `cat /dev/relay` | pending: `on` while heating, `off` with the heater at 0 after boot |
| Boost (80 %) for a few minutes | pending: no heater alarm |
| Heater element disconnected, heating | pending: within seconds `cat /dev/alarm/heater` = `on: no current while switched on (element, fuse or SSR?)`, buzzer, FAIL; reconnected: `off` again |

**2026-11-23, our own ADS1115 driver, background sampling**
(`build-babywarmer_v1/bringup.uf2` and `plan2040.uf2`, after the hack):
`drivers/ads1115.cpp` from the datasheet, the "adc" task, the driver
contract (`drivers/README.md`). On the PC: builds without warnings;
`adctest` against a fake ADS1115 (numbers above). `bringup` got an `adc`
test.

| Test | Result |
|---|---|
| `bringup`: `adc` | pending: four single-ended inputs and the two NTC pairs, plausible volts; no "full scale" |
| `cat /dev/skintemp`, `cat /dev/ambient` | pending: the same values as before (same conversion) |
| `watch 100 cat /dev/skintemp`, a finger on the NTC | pending: follows within a fraction of a second |
| Header SDA off (optional) | pending: after ~1.5 s `[n] cat: /dev/skintemp: ADS1115 (0x48, header bus) not answering`, once; buttons and displays stay quick; SDA back: `[n] ok again` |

**2026-11-23, errors in words** (`plan2040.uf2` on cpu_rp2040 is
enough): `errstr` in the kernel, FRAM filesystem reasons, a failing job
reports once and "ok again". On the PC: both configs build without
warnings; host tests 18 ok (the changed messages checked line by line;
bwsim: 3 lines instead of 11,250 while the ADS1115 is dead, and "ok
again" when it's back). Cost: ~2.6 KB RAM (a reason per job slot), ~4 KB
flash.

| Test | Result |
|---|---|
| `cat /fram/nope` | pending: `cat: /fram/nope: no such file` |
| `echo x > /fram/waytoolongname` | pending: `/fram/waytoolongname: bad name (1-11 characters, no spaces or /)` |
| `echo abc > /dev/lamp` | pending: `/dev/lamp: value not accepted` |
| `cat /dev/nope &`, then `jobs` | pending: `[n] cat: /dev/nope: no such device or file` once; `jobs` shows `failing: ...` |

**2026-11-23, babywarmer TFT** (step 3f,
`build-babywarmer_v1/plan2040.uf2`, after the hack): the ST7735 screen
from the `st7735` repo, `/dev/tft/<name>`, `tftwire`, `tftmon`. On the
PC: builds without warnings; `bwsim` runs the display code too (fake
SPI: ~640 KB to the display in the first 2 minutes, then ~6 KB/s), and
`run tftmon` switches to text mode and back.

| Test | Result |
|---|---|
| Boot | pending: backlight on, the warmer screen: MODE icon manual, heater bar at 10 %, baby face ok |
| MANUAL | pending: MODE icon auto; heater bar follows `/dev/heater` (80 % in boost) |
| START | pending: the APGAR clock starts at 00:00, flashes at 1, 5 and 10 minutes |
| Warm the NTC above 40 °C | pending: hot face, ALARM + FAIL icons blink |
| `run tftmon`, then `echo graphical > /dev/tft/mode` | pending: ten `name = value` rows, then the warmer screen again |

**2026-11-22, babywarmer control** (step 3e,
`build-babywarmer_v1/plan2040.uf2`, after the hack): the control devices
and programs from picoos and the babywarmer boot script. On the PC:
builds without warnings; `bwsim` runs the whole controller for 110
simulated minutes (see the open points above). On the board, **the
safety relay engages as soon as the heater power is above 0**
(the guard, since 2026-11-24), and manual mode starts at 10 %: test with the heater
element safe to run, or disconnected.

| Test | Result |
|---|---|
| Boot | pending: the babywarmer boot runs, `jobs` shows 14 jobs (13 before the TFT); small display shows `10` (manual percent), big display the skin temperature |
| UP/DOWN in manual | pending: percent changes in steps of 5 (small display), at most 80 |
| UP/DOWN in auto | pending: setpoint in steps of 0.1 °C; held: repeats after 0.5 s (2 °C in ~3 s) |
| MANUAL held for 3 s | pending: switches once, never back and forth |
| Manual at 30 % for 12 min | pending: buzzer, `cat /dev/alarm/check`: `on: manual 30 % for 12 min: check the baby, press MUTE`; 3 min more: heater off (`cat /dev/heater/limit`: `set 0.0`); MUTE: heater back, quiet |
| Manual at 20 % | pending: no check alarm, however long |
| Skin 1 °C over / under the setpoint in pid (a lamp, a fan) | pending: HIGH / LOW LED, no buzzer; `cat /dev/alarm/temphigh`: `warn: skin 37.1 C, 1.1 C above the setpoint` |
| ... 2 °C off | pending: the buzzer too; MUTE: quiet for a minute |
| Warm-up from cold, and a setpoint raised by 1 °C | pending: no LOW during the warm-up, nor for 10 min after the change |
| Manual, skin above 39 °C | pending: HIGH and the buzzer |
| UP to 37.5, keep pressing | pending: stops at 37.5 |
| At 37.5, hold UP 3 s | pending: 37.6 and on, the small display blinks; DOWN to 37.5: steady, the limit back |
| MANUAL | pending: auto on: small display shows the setpoint, `cat /dev/state` = `boost`, heater 80 %, AUT LED |
| `watch 1000 monitor` | pending: one line per second through boost, coast, pid |
| Warm the NTC by hand above 40 °C | pending: `/dev/alarm/temphigh` on, buzzer; MUTE silences it for a minute |
| Heater 50-99 % for a few minutes | pending: no `/dev/alarm/heater` (since 2026-11-23 the check judges only while the SSR is on; see the heater check rows above) |

**2026-11-21, babywarmer outputs** (step 3d,
`build-babywarmer_v1/plan2040.uf2`, after the hack): `/dev/heater` + the
`tpo` task, `/dev/relay`, `/dev/alarm`, `/dev/seg7big`/`small`, `/dev/leds`.
On the PC: `outtest` (SSR ticks per window, bargraph, relay and alarm
pins, the 56 bits per display write). On the board, **first with the
safety relay off** (`/dev/relay` stays off unless written), so the SSR
and the bargraph can be watched without heating:

| Test | Result |
|---|---|
| Boot | pending: 1 s lamp test (all digits, dots and LEDs), then blank; buzzer silent; heater off |
| `echo 36.5 > /dev/seg7big`, `echo 37 > /dev/seg7small` | pending: `36.5` and ` 37` |
| `echo on > /dev/leds/aut` ... each of the 7 | pending: the matching LED |
| `echo on > /dev/alarm`, `muted`, `off` | pending: buzzer + LED, LED only, neither |
| `echo 25 > /dev/heater` (relay off) | pending: SSR on ~3.8 s of every 15 s; bargraph at a quarter; `cat /dev/heater` = `25.0` |
| `echo on > /dev/relay`, then `off` | pending: the relay clicks |
| `ls` | pending: the generic devices + the 3c sensors + these, no `/dev/led` |

**2026-11-21, babywarmer sensors** (step 3c,
`build-babywarmer_v1/plan2040.uf2`, after the hack): `/dev/skintemp`,
`/dev/ambient`, `/dev/current` from picoos, on the ADS1115 driver with
timeouts. On the PC: builds without warnings; `ntctest` (since replaced by `luttest`) recorded the NTC
mapping.

| Test | Result |
|---|---|
| `cat /dev/skintemp`, `cat /dev/ambient` | pending: plausible °C, as picoos read them on this PCB |
| `watch 1000 cat /dev/skintemp` with a finger on the NTC | pending: rises |
| `cat /dev/current` | pending: a low count with the heater off (it stays off in 3c) |
| ADS1115 unplugged / header SDA pulled off (optional) | pending: `cat /dev/skintemp` says error, the shell keeps running, no watchdog reset |

**2026-11-21, built-in scripts from files, apps in CMake** (step 3b,
`plan2040.uf2` for cpu_rp2040): the built-in `boot` is `scripts/boot`
now, built into the firmware as read-only text (4160 bytes less RAM,
4 KB less flash). Behaviour should be the same as before. On the PC:
both configs build without warnings; host tests 15 ok, with the boot
script generated from the real `scripts/boot`.

| Test | Result |
|---|---|
| Boot without `/fram/boot` | pending: `running built-in 'boot' automatically...`, `date`, job 1 = the LAMP toggle |
| `scripts` | pending: `boot (built-in)`, `files: ls /fram` |
| `run boot` | pending: the same two lines again (a second LAMP toggle job) |

**2026-11-21, babywarmer_v1: the cpu_rp2040 board as the babywarmer
PCB's CPU** (`build-babywarmer_v1/bringup.uf2`, then `plan2040.uf2`):
step 3a, for after the hardware hack. Built on the PC, no hardware yet.
cpu_rp2040's firmwares are unchanged by it (same sizes, same bringup
output: the shared bringup prints the same as before there).

| Test | Result |
|---|---|
| `bringup.uf2`: banner and scan | pending: `babywarmer_v1 bring-up`; `local` bus `0x50 0x51`, `header` bus `0x48 0x52` |
| `bringup`: FRAM, RTC | pending: as on cpu_rp2040 (FRAM ~1.6 s at 400 kHz) |
| `bringup`: EEPROM | pending: `eeprom: ok`, no aliasing (it really is a 24C512) |
| `bringup`: buttons, alarm LED | pending: all six buttons reported; alarm LED blinks 1 Hz; buzzer, heater, relay, lamp stay off |
| `plan2040.uf2`: banner, `ls`, `date`, `df` | pending: `plan2040 on babywarmer_v1`; the same devices and programs as cpu_rp2040 |
| `echo on > /dev/lamp`, `echo on > /dev/led` | pending: the baby light and the alarm LED |

**2026-11-21, the restructure and the rename to plan2040**
(`plan2040.uf2`, `bringup.uf2`): one tree for all boards, config
`cpu_rp2040` (see "Source tree and configs"). Nothing should behave
differently except the banner. On the PC: both firmwares build without
warnings and come out exactly as big as before (`plan2040.elf` text
102988 / bss 27404 = old `picoos.elf`; `bringup.elf` 65076 / 3544 = old),
and the host tests give the same output as before the restructure
except the banner line (`make -C tests/host check`: 15 ok).

| Test | Result |
|---|---|
| Flash `plan2040.uf2` (`echo bootsel > /dev/reboot`): banner | ok: `Rebooted by watchdog` (expected after BOOTSEL), `plan2040 on cpu_rp2040`, then the built-in `boot` ran (`date`, `toggle /dev/buttons/lamp /dev/lamp &` as job 1): there's no `/fram/boot` on the board right now (`ls -l /fram`: only `crontab`, 325 bytes) |
| `ls` | ok: 21 `/dev` entries (`/dev/led` … `/dev/cons`), `/fram/`, 25 programs (`bin/cat` … `bin/ls`), in the config's order, the same as before: the generated `conf.cpp` works |
| `jobs` | ok: `[1] toggle /dev/buttons/lamp /dev/lamp &` (the built-in boot's one job) |
| `date`, `cat /dev/hours/status`, `df`, `fsck /fram` | `date`: ok, `Sat Nov 21 22:29:08 2026`. `fsck /fram`: ok, `1 files, 6 blocks in use, 105 free, no lost blocks`, so the FRAM contents survived. `cat /dev/hours/status`: ok. `df`: ok, `7104 total 384 used 6720 free`. Also `cat /fram/crontab` (intact), `cat /dev/cron` (`on`), `help` (unchanged) |
| LAMP button, cron LED on GPIO1 | pending: lamp toggles; LED follows `/fram/crontab` |
| `bringup.uf2` | ok: banner `cpu_rp2040 bring-up`, scan `0x50 0x51`, FRAM ok (1606 ms, as before), RTC `control_1=0x00 control_2=0x00`, ticking; `all` again the same. Button presses: not tried |

**2026-11-16, quotes, and the new pipeline storage** (`picoos.uf2`):
tested on the PC (`"..."` and `'...'` with spaces, `| < > & #` inside,
one kind inside the other, `a"b c"d`, `""`, a quoted `|` not being a
pipe, quoted paths, a quoted program name, a missing closing quote,
12 words OK and 16 refused, `jobs` showing quoted words quoted again;
and every earlier shell test again on the new parser: session, `cat >`,
`cp`/`mv`, cron minute by minute, `remember`, hexdump: all unchanged).
On the board:

| Test | Result |
|---|---|
| `echo "a > b \| c & d # e"`, `echo 'say "hi"'`, `echo "it's"` | ok: `a > b \| c & d # e`, `say "hi"`, `it's` |
| `echo "*/2 * * * *  echo on > /dev/led" >> /fram/crontab` (then check `cat /fram/crontab`, put the crontab back as it was) | ok: appended exactly; then the whole crontab rebuilt with `rm` and two quoted `echo ... >>` lines |
| `echo one two three four five six seven eight nine ten`; `echo "unterminated` → `missing closing "` | ok: all ten words; `missing closing "` |
| Everything else still as before: `boot` runs, `ls \| grep`, `cat >`, cron LED, `remember` | `boot`: ok, all four lines (`date`, the `> /dev/lamp` restore, both `&` jobs). `ls /fram \| grep cron`: ok. `remember`: ok, LAMP pressed → `/fram/lamp` followed (`off` → `on`), and after a power cycle the lamp came back `on`. Cron LED (GPIO1): ok, still alternating every minute from the crontab rebuilt with quoted `echo` lines |

**2026-11-16, `fsck`** (`picoos.uf2`): tested on the PC (lost blocks from a
power cut during an overwrite and during `rm`, freed and written back;
cross-linked files: both named, nothing freed, `rm` of one leaves the
other intact; a block marked free, a size over 1 KB, a block out of
range, an empty file with a block, a chain longer than its size, a name
twice, lost blocks together with a damaged file: nothing freed; the
boot message after a simulated power cut; the old filesystem and `mv`
power-cut tests still 20/20 and 16/16). On the board:

| Test | Result |
|---|---|
| `fsck /fram` on the board's filesystem: `ok`, no lost blocks | ok: `4 files, 6 blocks in use, 105 free, no lost blocks` (boot and crontab 2 blocks each, lamp and rtc 1 each), `ok`; the boot before it was silent |
| A real lost-block case (power cut while writing) | tried: `cat > /fram/junk`, four 96-character lines, power pulled right after `.`: the file was complete (384 bytes, 6 blocks), `fsck` ok, no lost blocks. A write takes milliseconds, too fast to cut by hand; the power-cut cases themselves are covered on the PC |
| `fsck`, `fsck /dev`: usage / refused | ok: `usage: fsck /fram`; `fsck: /dev: not a mount, or not formatted` |

**2026-11-16, `cp` and `mv`** (`picoos.uf2`): tested on the PC (`cp` file
→ file, device → file, to a mount point, onto itself refused, missing
source, too-long name; `mv` rename, replacing an existing file, refused
for devices / other mounts / same name / too-long name; a power cut at
every write of a rename, plain and replacing: 16/16 keep the source
data under exactly one name). On the board:

| Test | Result |
|---|---|
| `cp /fram/boot /fram/boot.old`, `ls -l /fram`, `cat /fram/boot.old` | ok: `boot.old` 101 bytes, same as `boot` |
| `cp /dev/rtc /fram`: a file `/fram/rtc` with the time | ok: `/fram/rtc`, 20 bytes, `2026-11-16 22:33:35` |
| `mv /fram/boot.old /fram/b2`, then `mv /fram/b2 /fram/boot` (replaces boot) | ok: renamed, then replaced `boot`; in `ls` the new `boot` sits where `b2` was (the old entry was removed, `b2`'s entry renamed, nothing copied), still 101 bytes |
| `cp /fram/boot /fram`, `mv /dev/rtc /fram/x`: refused with a message | ok: `cp: /fram/boot and /fram/boot are the same file`; `mv: /dev/rtc -> /fram/x: failed (...)`; nothing changed |
| `help`: "cp, mv, rm" under "often needed" | ok, also the "internal commands" heading and its "pipes ok" line |

**2026-11-16, `cat >` / `cat >>` replace `script`** (`picoos.uf2`): tested
on the PC (replace and append, lines with `>`, `&`, `#` kept, end with
`.` and with Ctrl-D incl. a half-typed last line, Ctrl-D on an empty
`cat >>` leaves the file alone, `cat < x > y` and `echo x | cat > y`
stay copies, `cat >` inside a running script doesn't wait for typing,
`script` gone, a too-long name reported). On the board:

| Test | Result |
|---|---|
| `cat > /fram/crontab` with the three example lines, `.`; `cat /fram/crontab` | ok (ended with Ctrl-D): the file replaced, `cat` shows the three lines; a cron `tick` arriving mid-typing only mixed the screen, the typed lines were intact |
| `cat >> /fram/crontab`, one more line, end with Ctrl-D; it's added at the end | ok: `bla bla bla` added as line 4 (a tick split the typed command on screen, `crtick`/`ontab`, the shell still had it whole) |
| `help` shows the "write a file" lines; `script` says `not found` | `help`: ok, the new layout as designed (the "write a file" lines, no `script`, `cat > /fram/crontab` under "often needed"). `script`: `scripts` lists only `boot (built-in)`; `script x` → `script: not found (try 'ls')` on the board too |

**2026-11-15, cron and `/dev/cons`** (`picoos.uf2`): tested on the PC
with a simulated clock (minute by minute: start-up minute skipped,
`*`, `*/2`, `1-59/2`, `1-5`, Sunday as 0 and 7, the day-or-weekday
rule, lists, `5/20` steps, `&` starting a job, a builtin refused, three
bad lines reported once, nothing on an untrusted clock / with
`/dev/cron` off / with an unreadable RTC). On the board:

| Test | Result |
|---|---|
| `echo hello > /dev/cons` | ok: `hello` |
| The example crontab: `tick` every minute, the LED on/off on even/odd minutes | `tick`: ok, every minute 00:02–00:06, from a crontab written with `script crontab` (191 bytes, comments included). A tick that arrives while the prompt is shown lands after the `%`, and the next typed line appears without a prompt (nothing lost, just confusing). LED (GPIO1, soldered 2026-11-16): ok, on for one minute, off for the next, repeating, from the `*/2` and `1-59/2` lines |
| `echo off > /dev/cron`: ticks stop; `on`: they come back | ok: off before 00:10:50, no ticks at 00:11 and 00:12 (not caught up later); on at ~00:12:10, next tick 00:13 |
| A bad line is reported once | ok: `61 * * * * echo x` → `cron: /fram/crontab line 1: bad, ignored` once, at the next minute (00:15), not again. Noted: `script crontab` replaces the whole file (as designed), so the tick lines were gone |
| Power off/on: cron runs again from the next minute, from the stored crontab | ok (with `echo now > /dev/reboot`): boot at 00:19:22, that minute skipped, first `tick` at 00:20 from `/fram/crontab`; `/dev/cron` `on` again |

**2026-11-15, `remember`** (`picoos.uf2`): tested on the PC (a simulated
lamp and button: first save creates the file, `unchanged` after that, a
button press through `toggle` and an `echo` both saved within a tick,
restore after a simulated reboot, bad arguments). On the board:

| Test | Result |
|---|---|
| `remember /dev/lamp /fram/lamp` by hand: `saved /fram/lamp`, again: `unchanged` | ok: with the job killed (`kill %1`), lamp switched on with LAMP: `saved /fram/lamp`, file `on`; run again: `unchanged` |
| The boot script from "Settings that survive a power cycle": press LAMP, power off/on, the lamp comes back as it was (both on and off) | **on**: ok, restored after two power cycles in a row. First boot without `/fram/lamp`: `cat: error` (harmless; the README said `not found`, corrected), then `remember` created it (`off`). **off**: ok, switched off with LAMP, power off/on: still off |
| `jobs` shows the `remember` job; `cat /fram/lamp` follows the lamp | ok: job `[1]`; `cat /fram/lamp` = `on` after LAMP was pressed |

**2026-11-15, hour counter and the new FRAM layout** (`picoos.uf2`):
tested on the PC (`fs/hours` against a simulated FRAM: counting,
persistence, never backwards, power cut before a save (200×), torn
records (1–15 of 16 bytes), lost header, both copies destroyed, set and
reset, a cut during set and during the very first init, an unreadable
FRAM at boot, `mkfs` and a full filesystem leaving the system area
byte-identical, a version-1 filesystem refusing to mount). On the board:

| Test | Result |
|---|---|
| First boot: `fram: no filesystem` (version 1 no longer mounts) and `hours: new counter, starting at 0:00` | ok: both messages on the first boot after flashing (22:55:30); `0:14` about 14 minutes later, after a reboot in between |
| `mkfs /fram`: 7104 bytes free; `/fram/boot` recreated with `script boot` | `mkfs` ok: `/fram: formatted, 7104 bytes free`; `ls /fram` empty. `/fram/boot` not recreated yet (the built-in boot ran) |
| `cat /dev/hours`, `/dev/hours/status` (`new`, after a reboot `ok`); the count goes up each minute | `cat /dev/hours` = `0:14`: counting since the first boot of this firmware, across `echo now > /dev/reboot`. `/dev/hours/status` = `ok` after that reboot (it was `new` on the first boot) |
| Power off for a while, on again: the count continues where it was (minus the minute in progress) | ok: `0:19` before power-off (23:16), `Clean boot` at 23:21, still `0:19`: the 5 minutes off don't count (power-on hours), nothing lost |
| `mkfs /fram` again: `/dev/hours` unchanged | ok: `mkfs` ran after the counter had started, and it still read `0:14` right after |
| `echo set 10:00 > /dev/hours/ctl`, then `set 0:00` | ok: `10:00`, then `0:00`, both at once; counting goes on from the set value (`0:05` five minutes later). `echo 5 > /dev/hours/ctl` refused (`write failed`), counter unchanged |
| `hexdump -s 0x1f00 /dev/fram`: `sys1` header, copies A/B alternating | ok at `0:19`: header `sys1 01 07`; counter 0 copy A seq 19 / 18 minutes, copy B seq 20 / 19 minutes (the newest, = `0:19`); counter 1 at seq 1 / 0. seq = minutes + 1: one save per minute since the init, none missed or doubled, across a reboot |

**2026-11-13, hexdump, `/dev/fram`, `/dev/mem`** (`picoos.uf2`): tested
on the PC (all of `hexdump` against a simulated FRAM, incl. `*`
collapsing, `-s`/`-n`, the `-- more:` hint, edge cases). On the board:

| Test | Result |
|---|---|
| `hexdump /fram/boot`, `cat /fram/boot \| hexdump` | ok: all three spellings (path, `\|` with and without spaces) identical, 0x59 = 89 bytes = what `ls -l` says; `0a` line ends and the `#` comment visible as stored |
| `hexdump /dev/fram`: superblock `pfs1`, directory with `log`/`boot` | ok: whole chip on one screen; superblock, directory (`log` 35 B at block 15, `boot` 89 B at block 13), chain 13 → 16 → END, data all where they should be. Annotated in [Looking inside the filesystem](#looking-inside-the-filesystem-with-hexdump) |
| `hexdump -s 0x10000000 -n 64 /dev/mem` (flash) | ok: boot2, the SDK's second-stage bootloader for the W25Q16JV (first 256 bytes of flash); starts `00 b5` = Thumb `push {lr}` |
| `hexdump -s 0x20000000 -n 64 /dev/mem` (RAM) | ok: the vector table, which the SDK copies to the start of RAM at startup (so drivers can install interrupt handlers): `00 20 04 20` = initial stack pointer 0x20042000 (`__StackTop` in the map file), `f7 01 00 10` = reset handler 0x100001f7 (Thumb bit set), then NMI, HardFault, and the SDK's catch-all handler `0x100001c1` |
| `hexdump -n 64 /dev/mem` (boot ROM) | ok: the ROM's vector table (stack `0x20041f00`, reset `0xeb`), then at `0x10` the magic `4d 75 01` (`'M' 'u' 0x01`) and at `0x13` the ROM version `03`: **this board's RP2040 is a B2** (B0 = 1, B1 = 2, B2 = 3) |
| `hexdump -s 0x30000000 /dev/mem`: refused with `read error`, no crash | ok: `hexdump: read error at 0x30000000`, prompt back, board keeps running |
| A dump too long for one screen ends with `-- more:` | ok: `hexdump -s 0x10000000 /dev/mem` stops after 58 lines (a `*` saved room) with `-- more: hexdump -s 0x100003a0 /dev/mem`. Along the way: boot2's CRC32 in its last 4 bytes (`0x100000fc`: `74 b2 4e 7a`), the vector table at `0x10000100` (same as the RAM copy), the SDK's binary-info marker `0x7188ebf2` at `0x100001d4` |
| STAGE_BUF 1 KB → 4 KB: `ls` and friends unchanged | ok: `ls` complete (16 devices, `/fram/`, 21 programs) |

**2026-11-25, the link between two boards, 9P steps 0 and 1** (branch
`9p`, two bare cpu_rp2040 boards, `alpha` and `beta`, UART0 crossed:
TX 28 -> RX 29, RTS 19 -> CTS 18, both ways, plus GND):

| Test | Result |
|---|---|
| `echo alpha > /fram/sysname`, `echo beta > /fram/sysname`, then `cat /dev/sysname` on both | ok: `alpha`, `beta` |
| `cat /dev/eia0ctl` on both | ok: `b1000000 m1 cts on`; no framing errors, no overruns |
| beta `echo hello > /dev/eia0`, alpha `cat /dev/eia0` | ok: `hello`, after one stray byte (below) |
| alpha `cat /dev/eia0 > /dev/cons &`, beta `echo hi from beta > /dev/eia0` | ok: appears on alpha's terminal at once |
| alpha `echo hello > /dev/eia0`, beta `cat /dev/eia0` | ok: the other way too |
| first flow-control try: beta `hexdump /dev/fram > /dev/eia0` | not a test: a fresh FRAM is mostly zeros, `hexdump` collapses them (`*`), only 1915 bytes, which fit alpha's 2 KB buffer |
| flow control: alpha not reading, beta `hexdump -n 2048 /dev/mem > /dev/eia0` (~4 KB) | ok: alpha took exactly its buffer (rx +2048 + a few), `overrun 0 dropped 0`; beta stopped and said so. **Bug**: the reason was cut off (`... not connected, not powered`): errstr holds 96 characters, the path included. Shortened to `CTS off: other board not reading, off or unwired; N of M sent` (retest pending) |
| a stray byte (`?hello`) on alpha, `break 1` on beta at boot | expected, from hardware: while a board resets (or sits in BOOTSEL), its TX pin is an input with the RP2040's ~50 kΩ pull-down, against the receiver's ~50 kΩ pull-up: the line floats at half supply and reads as garbage or a break. Fix on the next board: a 10 kΩ pull-up to 3V3 on each RX. The 9P framing drops such bytes anyway (no frame, bad CRC) |
| beta often didn't power on (USB serial missing, several tries) | **back-powering**: with only alpha on, beta's +3V3 rail measured **2.14 V**, fed by alpha's TX and RTS through beta's pin protection diodes (an RP2040 pin isn't fail-safe), so beta started from a half-powered rail. Without the UART wires (GND only) power cycling behaves. Fix on the bench: ~1 kΩ in series in each TX and RTS wire (re-measure); next board: 74LVC1G17-type buffers (Ioff) on RX/CTS, or the RP2350, whose pins are fail-safe |
| 1 kΩ in series in each TX and RTS (4 resistors) | back-powering down to **1 V**, not enough: beta, power-cycled while alpha runs, still starts badly, even as the BOOTSEL USB drive (probably the flash doesn't start cleanly from a half-powered rail and the boot ROM falls back to USB boot). Both boards on one USB hub, powered together: fine. Next board: an RS-232 transceiver (MAX3232 family), see `board.h` |

**2026-11-26, 9P steps 3 and 4: serve, import, /n/beta** (branch `9p`,
alpha and beta as above, both powered together):

| Test | Result |
|---|---|
| alpha `import /dev/eia0`, beta not serving yet | no answer: right (without `serve` beta doesn't listen to 9P at all), but the message was cut off at 96 characters. Now: `no answer (300 ms): is the other board on, and does it run serve?` |
| beta `serve`, alpha `import /dev/eia0` | ok: `/n/beta` (its name asked over 9P) |
| `cat /n/beta/dev/sysname`, `/n/beta/dev/rtc`, `/n/beta/fram/sysname` | ok: `beta`, beta's clock, beta's file |
| `cat /n/beta/dev/nope` | ok: `cat: /n/beta/dev/nope: 'nope': file does not exist` |
| `echo leon > /n/beta/fram/leon` (a new file) | `'leon': file does not exist`: creating wasn't there yet. Added: the client creates a missing file (Tcreate) in the directory above it, as `>` does locally (`srvtest`) |
| `cat > /n/beta/fram/leon` | the shell printed its old hint for local `/fram` (`no filesystem? full? ...`) instead of the reason. Now the file layer's reason when there is one (`catsim`'s expected output changed with it: `bad name (1-11 characters, no spaces or /)`) |
| `cat /dev/9p` on alpha | ok: `import: /n/beta up`, 44 frames, no bad ones |
| retest with Tcreate: `echo leon > /n/beta/fram/leon`, `cat` it, `echo hiemstra >> /n/beta/fram/leon`, `cat` it | ok: `leon`, then `leon` + `hiemstra`; beta's own `cat /fram/leon` the same |
| `cat > /n/beta/fram/note`, four lines, `.`; `cat /n/beta/fram/note` | ok: the four lines |
| `echo on > /n/beta/dev/lamp`, `echo off > /n/beta/dev/lamp` | ok: beta's lamp LED (GPIO6) on, then off |
| both ways at once: alpha `serve` too, beta `import /dev/eia0`, `cat /n/alpha/dev/sysname` | ok: `/n/alpha`, `alpha`; one wire carries alpha's client to beta's server and beta's client to alpha's server |
| load: alpha `cat /n/beta/dev/uptime > /dev/cons &` + `watch 200 cat /n/beta/dev/uptime`, beta `cat /n/alpha/dev/uptime > /dev/cons &`, together | ok: `/dev/9p` on both: **9370 frames received, bad_crc 0, bad_cobs 0, too_long 0**, and 1 fid in use (the root: no fids leaked). Both boards received exactly as many frames: each board receives the other's requests plus the replies to its own, and every request got its reply |
| the load test's output on the terminal | the uptime lines land in the middle of the prompt and the typed line (known open item: redraw the prompt after `/dev/cons` output) |
| link down: beta's USB pulled, alpha `cat /n/beta/dev/rtc` | ok: `CTS off: other board not reading, off or unwired; 1 of 16 sent`: alpha didn't even wait for a timeout, the UART's CTS said at once that beta wasn't there; the link is marked down |
| still down: `cat /n/beta/dev/rtc` again | ok, at once: `beta: no answer for 96 s; retrying every second`, then `100 s` |
| beta powered again, `serve` on beta | ok: alpha printed `/n/beta: ok again` by itself (the background retry: Tversion, Tattach, a new session on the restarted beta), and `cat /n/beta/dev/rtc` answered `2026-11-27 00:16:21`. Beta started fine this time |
| `/fram/boot` on both: `date`, `toggle /dev/buttons/lamp /dev/lamp &`, `serve`, `import /dev/eia0 /n/<the other>` | ok: after a power-up both serve and import each other, in either order (with the name given, `import` mounts at once and retries until the other board answers) |
| powering one board while the other runs | still needs several tries: the back-powering through TX/RTS (see above); both together on the hub is fine |

**2026-11-27, 9P step 5: ls, rm, unmount** (alpha imports beta, both
with `serve` + `import` in `/fram/boot`):

| Test | Result |
|---|---|
| `ls /n/beta` | ok: `/n/beta/dev/`, `/n/beta/fram/` |
| `ls /n/beta/dev` | ok: beta's 16 devices. Not shown: names below a device (`/dev/rtc/vl`, `/dev/buttons/lamp`): in 9P a name is a file or a directory, not both, so `rtc` is listed as the file; `cat /n/beta/dev/rtc/vl` still works |
| `ls -l /n/beta/fram` | ok: `sysname 5`, `leon 14`, `note 31`, `boot 74` |
| `rm /n/beta/fram/note`, `ls /n/beta/fram` | ok: gone |
| `rm /n/beta/dev/lamp` | refused, but said `no such file`: `rm` printed that for every failure. Now the file layer's reason (`rm: /n/beta/dev/lamp: a device can't be removed`); a missing local file reads as before (`rm: /fram/x: no such file`, `rmsim` unchanged) |
| `unmount /n/beta`, `ls` | ok: `/n/beta unmounted`, gone from the list |
| `import /dev/eia0`, `cat /n/beta/dev/sysname` | ok: imported again, `beta` |
| retest with the new `rm`: `rm /n/beta/dev/lamp` | ok: `rm: /n/beta/dev/lamp: a device can't be removed` |
| `cp /n/beta/fram/leon /n/beta/fram/note`, `ls -l`, `cat`, `rm`, `cat` again | ok: a copy on beta made from alpha (read over 9P, then created and written over 9P), 14 bytes like the original; after `rm`: `'note': file does not exist` |
| `cp /fram/to_cp /n/beta/fram/to_cp` (a file from alpha's FRAM to beta's) | ok: 16 bytes on beta, the same four lines |
| `cat > /n/beta/fram/cozybaby` (three lines), then `cp /n/beta/fram/cozybaby /fram/cozybaby` (beta's FRAM to alpha's) | ok: 24 bytes both sides, the same lines: copying works both ways |

**2026-11-28, 9P: reading at an offset, mv** (alpha imports beta):

| Test | Result |
|---|---|
| `hexdump -n 64 /n/beta/dev/fram` | ok: beta's filesystem header (`pfs1 ...`) |
| `hexdump -s 0x1000 -n 64 /n/beta/dev/fram` | ok: the dump starts at `00001000`: read there over 9P, not only the first 1 KB |
| `hexdump -s 0x10000000 -n 32 /n/beta/dev/mem` | ok: the start of beta's flash (the boot stage, `00 b5 32 4b ...`) |
| `mv /n/beta/fram/leon /n/beta/fram/hiemstra`, `ls /n/beta/fram` | ok: renamed (a 9P wstat of the name) |
| `mv /n/beta/dev/lamp /n/beta/dev/x` | refused, but with `mv`'s own fixed guesses, cut off (`failed (not found? a device? ...`). Now `cp` and `mv` print the file layer's reason, as `rm` does (`mv: /n/beta/dev/lamp: a device can't be renamed`); the local cases in `cpsim` read better too (`mv: /fram/nope: no such file`, `can only rename a file within one mount (else: cp, then rm)`) |

**2026-12-01, `/proc`: the jobs as files** (branch `proc`; alpha and
beta, beta imports alpha):

| Test | Result |
|---|---|
| `ls /proc`, `jobs` | ok: `clone` and `1/`, the boot script's `toggle` job |
| `cat /proc/clone`, `echo run cat /dev/sysname > /proc/2/ctl`, `status`, `out` | first try **failed**: `/proc/2/ctl: no job 2`. Typing the `ctl` line took longer than the 10 s a reservation lasted, and the message didn't say so. Now a reservation lasts 60 s, and an expired one says why (`job 2: reserved, but no run came within 60 s; read /proc/clone again`) |
| the same, retest | ok: `done`, `alpha` |
| a second run-once job while job 2 holds the output | ok: `/proc/3/ctl: busy: one run at a time (job 2), try again`; after `echo kill > /proc/2/ctl` accepted, `out` the date |
| `echo "run toggle /dev/buttons/lamp /dev/lamp &" > /proc/2/ctl`, `jobs`, `kill %2` | ok: listed as job `[2]` exactly as a typed `&` job; `kill %2` ends it |
| `echo run sleep 5 > /proc/clone` | ok: `/proc/clone: read it to get a job slot; write to /proc/N/ctl` |
| a reservation nobody uses; a finished job nobody reads | ok: both gone from `ls /proc` after 60 s |
| `df` | ok: `/proc    job slots, not a disk`, `/n/beta  df over 9P: not yet` |
| from beta: `ls /n/alpha/proc`, `cat /n/alpha/proc/clone`, `echo run cat /dev/sysname > /n/alpha/proc/2/ctl`, `status`, `out`, `kill` | ok: `done`, `alpha`: work run on alpha, started and read by beta over 9P (`cpu` by hand) |
| from beta: `ls /n/alpha/proc/1` | ok: `ctl cmd status out`: a directory inside a mount, over 9P |

**2026-12-02, `cpu`: running work on another board** (branch `cpu`;
alpha and beta, each imports the other):

| Test | Result |
|---|---|
| on alpha: `cpu beta cat /dev/sysname`, `cpu beta uptime` | ok: `beta`, `up 0d 00:03:33` |
| on beta: `cpu alpha cat /dev/sysname`, `cpu alpha date` | ok: `alpha`, alpha's date |
| `cpu alpha 'cat /dev/rtc \| grep 2026'` | ok: the whole pipeline on alpha |
| `cpu alpha cat /dev/sysname \| wc -c` | ok: `1 1 6`: alpha's output, counted on beta |
| `cpu alpha cat /dev/nope`, `cpu alpha sleep 5` | ok: `cpu: alpha: cat: /dev/nope: no such device or file`, `cpu: alpha: sleep: a shell builtin, not a program` |
| `cpu alpha 'toggle /dev/buttons/lamp /dev/lamp &'`, `cpu alpha jobs`, `cpu alpha kill 2` | ok: `alpha: job 2`; `jobs` lists it next to alpha's own job 1; after `kill 2` only job 1 is left |
| `cpu alpha hexdump -n 64 /dev/fram` | ok: alpha's filesystem header (`pfs1 ...`) |
| `cpu beta date` on beta | ok: refused, `beta is this board: type it without cpu (cpu would wait for itself)` |
| `cpu gamma date` | ok: `/n/gamma: not imported (import /dev/eia0 /n/gamma)` |

**2026-12-02, `cpu alpha` alone: lines typed run on alpha** (branch
`cpu2`; alpha and beta, each imports the other):

| Test | Result |
|---|---|
| on beta: `cpu alpha`, then Ctrl-D | ok: `(lines run on alpha; exit or Ctrl-D: back to beta)`, prompt `alpha% `, Ctrl-D back to `beta% ` |
| `cat /dev/sysname`, `date`, `cat /dev/rtc \| grep 2026` | ok: `alpha`, alpha's date; the whole pipeline on alpha |
| `echo "a  b"` | ok: `a  b`, both spaces: the line reached alpha as typed, quotes included |
| `cat /dev/nope` | ok: `cpu: alpha: cat: /dev/nope: no such device or file` |
| `toggle /dev/buttons/lamp /dev/lamp &`, `jobs`, `kill 2`, `jobs` | ok: `alpha: job 2`; alpha's jobs listed; after `kill 2` only job 1. On alpha meanwhile, its own `jobs` showed job 2 while it ran, and not after: the same slots from both sides |
| `help`, `exit` | ok: the hint; back to `beta% ` |
| `cpu beta` on beta, `cpu gamma` | ok: `beta is this board: type the commands here`, `/n/gamma: not imported (import /dev/eia0 /n/gamma)` |
| on alpha at the same time: `cpu beta`, Ctrl-D | ok: `beta% `, back to `alpha% ` |

Leon: "it feels like running telnet to another host".

**2026-12-02, two serial ports in one USB cable** (branch `usb9p`,
build 4; alpha alone, plugged straight into the PC):

| Test | Result |
|---|---|
| `ls -l /dev/alpha /dev/alpha-9p`, `ls /dev/serial/by-id/` | ok: `ttyACM0`, `ttyACM1`; `...-if00`, `...-if02` (the new udev rule) |
| the console | ok: prompt, `cpu beta date` (with beta connected, an earlier build) |
| PC: `stty -F /dev/alpha-9p raw -echo ... clocal`; `echo one`, `two`, `three > /dev/alpha-9p` (each its own open); alpha: `cat /dev/usb9pctl`, `cat /dev/usb9p` | ok: `waiting 14`; `one two three` |
| PC: `seq 1 100 > /dev/alpha-9p`; alpha: `cat /dev/usb9p` a few times | ok: 1 to 100, in order, in pieces (292 bytes, more than the 256-byte buffer) |
| PC: `cat /dev/alpha-9p`; alpha: `echo hi > /dev/usb9p` | ok: `hi` |
| the same with nothing open on the PC | ok: `no program on the PC has the 9P port open (/dev/<board>-9p); 0 of 3 sent` |
| `echo bootsel > /dev/reboot` | ok |
| the detour | behind a USB hub, writes got lost and USB went silent while the board ran on; `dmesg`: `disabled by hub (EMI?)`. Not TinyUSB: straight into the PC everything works. See TODO.md 7d |

**2026-12-02, alpha's files on the Linux PC: `p9pc`** (branch `pc9p`,
builds 1-3; alpha alone, straight into the PC; Slackware 15, Linux
5.15.193):

| Test | Result |
|---|---|
| alpha: `serve /dev/usb9p`, `cat /dev/9p` | ok: both links listed, each its own session |
| PC: `tools/p9pc /dev/alpha-9p /tmp/alpha.sock`; `sudo mount -t 9p -o trans=unix,version=9p2000,dfltuid=1000,dfltgid=100 /tmp/alpha.sock /mnt/alpha` | ok: `mounted` |
| `ls /mnt/alpha`, `ls /mnt/alpha/dev`, `cat /mnt/alpha/dev/sysname`, `cat /mnt/alpha/fram/boot` (as root and as leon) | ok: `dev/ fram/ proc/`, every device, `alpha`, the boot script |
| `echo on > /mnt/alpha/dev/lamp` (build 1) | **failed**: `Unknown error 526`. `>` on an existing file is first a wstat (length 0, a new time), which the server refused; Linux shows an error text it doesn't know as 526. Build 2: length 0 empties a `/fram` file, is taken as is for a device or a `/proc` file; times are taken and ignored; `p9pc` prints the board's words |
| the same (build 2) | ok: the lamp on and off; `echo hello > /mnt/alpha/fram/t`, `cat`, `ls -l` |
| `cp /tmp/boot.copy /mnt/alpha/fram/b2`, `rm` (build 2) | **failed**: `cp`: `Unknown error 526` (the board said `'b2': file does not exist`: Linux knows only the exact words); `rm`: `Permission denied` (`/fram` was reported `r-xr-xr-x`). Build 3: Plan 9's exact `file does not exist`; `/fram` `rwxrwxr-x` when served read-write |
| the same (build 3) | ok: `ls -ld` `drwxrwxr-x`; `cp` in, `cat`; `rm` of two files |
| `cat /mnt/alpha/proc/clone`, `echo run cat /dev/sysname > .../proc/2/ctl`, `status`, `out`, `kill` | ok: `2`, `done`, `alpha`: the PC ran a job on alpha with plain shell commands |
| flashing alpha with the mount up | ok: `p9pc`: `the board went away (Input/output error)`, then the port again, and the next mount |

**2026-12-02, both boards on the PC, the UART between them in use**
(step 5, firmware `main` 6ecde71 on both, each straight into the PC;
`serve /dev/usb9p` added to both `/fram/boot`):

| Test | Result |
|---|---|
| boot of both | ok: `serve` (UART), `import /dev/eia0 /n/beta` (`/n/alpha` on beta), `serve /dev/usb9p` |
| PC: `p9pc` and a mount for each; `mount` | ok: `/mnt/alpha`, `/mnt/beta`, both msize 4120 |
| `cat /mnt/alpha/dev/sysname /mnt/beta/dev/sysname`; `ls -l` of both `/fram` | ok: `alpha`, `beta`; both listings, `/fram` `rwxrwxr-x` |
| `cp /mnt/alpha/fram/boot /mnt/beta/fram/alphaboot` | ok: 90 bytes, alpha to beta through the PC |
| meanwhile on alpha: `cat /n/beta/dev/uptime`, `cpu beta date`, `cat /n/beta/dev/uptime > /dev/cons &` | ok: over the UART at the same time |
| `cat /dev/9p` on both | ok: alpha UART 2524 frames, USB 65; beta UART 730 (`bad_cobs 1`: one garbled frame since boot, dropped), USB 48; no CRC errors |
| `tools/p9mount alpha beta`, `-l`, `-u alpha beta`, `-l` | ok: both mounted and listed; unmounted, `p9pc` stopped, `no boards` |
| beta: `serve off /dev/usb9p`; PC: `tools/p9mount beta` | ok: fails in words: `beta doesn't serve (no serve line)`, the hint `serve /dev/usb9p`; after it, mounts |

**2026-12-02, the PC's files on alpha: `/n/pc`** (step 6, branch `pcsrv`,
build "pcsrv 1" on alpha; beta on `main` 6ecde71; each straight into the
PC; allow-list `date uptime echo`):

| Test | Result |
|---|---|
| alpha: `import /dev/usb9p` | ok: `/n/pc` |
| `cat /dev/9p` | ok: both links; `import: /n/beta up (/dev/eia0)`, `import: /n/pc up (/dev/usb9p)` |
| `ls /n/pc`, `cat /n/pc/dev/sysname` | ok: `dev/ proc/ files/`, `pc` |
| `cpu pc date`, `cpu pc uptime` | ok: the PC's date and uptime |
| `cpu pc ls` | ok: refused: `cpu: pc: ls: not allowed on the PC (add it to ~/.config/p9pc/allow)` |
| `cp /fram/boot /n/pc/files/alpha-boot`, `ls /n/pc/files`; PC: `cat ~/plan2040-pc/alpha-boot` | ok: alpha's boot script, a real file on the PC |
| `cpu pc`, `date`, `exit` | ok: `pc%` prompt, the PC's date, back to `alpha%` |
| meanwhile PC: `cat /mnt/alpha/dev/sysname` | ok: `alpha`: both directions on one port |
| `import /dev/usb9p /n/pc` in `/fram/boot`, reboot | ok: `/n/pc` at boot; `/n/beta` came a moment later (`/n/beta: ok again`) |

**2026-12-03, `/dev/sysstat` and `/dev/tasks`** (branch `sysstat`, build
"sysstat 1" on both boards; `p9pc` with its own `/dev/sysstat`):

| Test | Result |
|---|---|
| alpha: `cat /dev/sysstat`, `cat /dev/tasks` | ok: `jobs 1 20`, `busy 0`, both links, both imports up, `fram 6720 7104`; every task with its runs and longest call |
| `cat /n/beta/dev/sysstat`, `cat /n/pc/dev/sysstat` | ok: beta's; the PC's `jobs 0 20`, `uptime 1073084`, `load 0.58`, `files 12604055552 154623348736` |
| `cpu pc date`, then `cat /dev/sysstat` | ok: `slowest 25285 shell`: the round trip to the PC held alpha up 25 ms |
| PC: `cat /mnt/alpha/dev/sysstat /mnt/beta/dev/sysstat`, `cat /mnt/alpha/dev/tasks` | ok: both boards; `9p` max 759 us, `shell` max 25285 us |

**2026-12-04, hops: through one board to the next** (branch `hops`,
builds "hops 1" on beta, "hops 2" on alpha; both straight into the PC):

| Test | Result |
|---|---|
| PC (hops 1): `ls /mnt/alpha/n/beta`, `cat /mnt/alpha/n/beta/dev/sysname` | first empty, "No such file": a loose UART wire; with it back: ok |
| PC: `cat /mnt/alpha/n/beta/dev/sysname`, `.../dev/sysstat`, `ls /mnt/alpha/n/beta/fram` | ok: `beta`, beta's sysstat, beta's files: through alpha |
| alpha: `ls /n/beta`, `cat /n/beta/n/pc/dev/sysname` | ok: `pc`: the PC through beta |
| PC (hops 1): `ls /mnt/alpha/n` | `beta/ pc/` but "Unknown error 526" for `pc`: the loop rule refused even its details. Hops 2: the import's own name isn't a hop: ok |
| PC (hops 1): `cp ... /mnt/alpha/n/beta/fram/viaalpha` | "Permission denied": a directory inside an import showed `r-xr-xr-x`, and making files there was refused. Hops 2: writable, files can be made there: ok, `cat /mnt/beta/fram/viaalpha` shows it, `rm` through alpha |
| PC: `cat /mnt/alpha/n/pc/dev/sysname` | ok: refused (a loop) |
| alpha: `/dev/9p` | ok: `dropped 0` on both links |
| alpha: `cat /dev/tasks \| grep 9p`; beta: `/dev/sysstat` | `9p` max 30854 us on alpha (serving the PC's hops); beta `slowest 20541 9p` (alpha's hop to the PC) |

**2026-12-04, after the review: hops 3 and 4** (both boards):

| Test | Result |
|---|---|
| hops 3 (the review's fixes): `ls /mnt/alpha/dev /mnt/alpha/n/beta/dev`, `cat`, `cp`, `rm` through alpha | worked, but **slow**: `9p` max 1878997 us on alpha: one request held it 1.9 s. For every name it describes, alpha listed the whole directory on beta again (an old weakness of hops, first seen with a big directory, beta's `/dev`); and the review's "the board's name once per request" read the FRAM for each of the hundreds of small requests a hop makes |
| hops 4: the name read only by a request that describes files; the client keeps its last two listings 500 ms (PC test: 1257 requests to beta for `ls -l` of 26 files, now 11; 2.4 s, now 95 ms) | |
| `time ls -l /mnt/alpha/n/beta/dev` (21 entries) | ok: 0.67 s |
| `time ls /mnt/alpha/dev /mnt/alpha/n/beta/dev` | ok: 0.67 s |
| `cp ... /mnt/alpha/n/beta/fram/viaalpha`, `ls`, `rm` | ok: shows at once |
| alpha: `cat /dev/tasks \| grep 9p` | ok: max 56756 us |

**2026-12-05, `fmt` and `bible`** (branch `bible`, build "bible 2" on
alpha; the Douay-Rheims on the PC in `~/plan2040-pc/dra`):

| Test | Result |
|---|---|
| `cat /n/pc/files/dra/john/3/16` | ok: the whole verse (in minicom with line wrap on; before, off: only the last column showed the line's last character) |
| `... \| fmt`, `... \| fmt 40` | ok: wrapped at word boundaries, 79 and 40 columns |
| `ls /n/pc/files/dra/john/3` | ok: 1 to 36 in number order (`p9pc` sorts numbers by value) |
| `bible john 3:16`, `bible jn 3:16-18`, `bible 1 john 1:5`, `bible tob 1:1` | ok: wrapped, the reference in front, a range with verse numbers |
| `bible john 3`, `bible jn 3:34-` | ok: verses 1-33, `(more: bible jn 3:34-)`; then 34-36 |
| `bible ps 22`, `bible ps 118:1-3` | ok: "The Lord ruleth me" (the Vulgate's numbering); 3-digit verse numbers for Psalms |
| `bible jo 3:16`, `bible john 22` | ok: `'jo': joshua, job, joel, jonah, john?`, `John 22: no such chapter` |
| `cat /dev/tasks \| grep shell` | `max 252581 us`: a 33-verse chapter, 7.6 ms a verse over USB |

**2026-12-05, `calc` step 1** (branch `calc`, on beta):

| Test | Result |
|---|---|
| build "calc 1": `calc 3 4 +`, `calc 2 *`, `calc help`, `calc -i` | worked, but `7.00000000000` and `rcl r2 sq` gave `1.99999999900`: the SDK's printf gives 9 significant digits and keeps `%g`'s zeros (the PC tests used the PC's printf) |
| build "calc 2": numbers written by calc itself, 64 bits kept in `/fram/calc` | ok: `7`, `14`, `0.7`, `3.702e-05`, `1.204428152e+24`; `calc rcl r2 sq` gives `2` |
| `calc 1 0 /`, `+ foo` in a session | ok: `/: division by zero`, `'foo': not a number ...`, the stack untouched |
| `calc -i`: `clear 1 2 +`, empty Enter, `*`, `30 sin`, `q` | ok: 3; dup; 9; 0.5; back to `beta%` |
| power off and on, `calc`, `calc rcl r2 sq` | ok: the stack (9, 0.5) and `r2` still there; `2` |
| the file of build 1 (no `=` part) | read as typed |
| build "calc 3": `calc help` (one screen, examples, the names in use), `calc 9.81 sto g`, `calc rcl g 2 *`, `calc purge r2`, `calc rcl r2` | ok: 19.62; the names line `r2 = 1.41421356237, g = 9.81`; after purge `rcl r2: no such name` |

**2026-12-05, `help <name>` and `man`** (branch `help`, on beta; the pages
in `~/plan2040-pc/man` by `tools/man-install`):

| Test | Result |
|---|---|
| build "help 1": `help`, `help calc`, `help cpu`, `help sleep`, `help lamp`, `help /dev/rtc`, `help /fram`, `help /n/alpha`, `help nope` | ok: the usage line, then indented lines within 80 columns; `lamp` found as `/dev/lamp`; `nope`: not a program, a builtin or a device |
| `cp /fram/a`, `cpu` | ok: `cp: usage: cp <from> <to>`, `cpu: usage: ...`, the same line as `help` |
| build "help 2": `man`, `man calc`, `man calc 2`, `man calc 3` | ok: the 8 pages; calc in two parts with `(more: man calc 2)`; `calc has 2 parts` |
| `man cpu`, `man shell`, `man wc`, `man nope` | ok: whole pages; no page yet: the help text instead |
| `unmount /n/pc`, `man calc`, `import /dev/usb9p` | ok: where the manual is, and `help calc` meanwhile |
| `cat /dev/tasks \| grep shell` | `max 109712 us`: a 4 KB part, 4-5 reads from the PC |
| build "help 3" (PC tests only): a part ends between sections | `man calc 2` starts at FILES |

**2026-12-06, `calc` step 2: programs** (branch `calc2`, build "calc2 1" on beta):

| Test | Result |
|---|---|
| `calc def c2f 1.8 * 32 +`, `calc 37.5 c2f`; `calc def par over over * rot rot + /`, `calc 1000 470 par` | ok: 99.5; 319.727891156 |
| `calc def`, `cat /fram/calc.prog` | ok: both programs, one per line |
| `calc def bad 2 foo`; `calc def root2 sqrt 2 *`, `calc clear -4 root2` | ok: `'foo': not a number, a word calc knows, or a program`; `root2: sqrt: a negative number (-4)` |
| `calc help`, `man calc 2` | ok: the programs section; `programs: c2f par root2` at the end; the man page's PROGRAMS part |
| `calc -i`: `def dbl 2 *`, `21 dbl`, `q` | ok: 42 |
| power off and on, `calc 1000 470 par` | ok: 319.727891156, the programs kept |

**2026-12-06, the King James Version** (branch `kjv`, build "kjv 1" on
alpha; `~/plan2040-pc/kjv` made by `tools/bible` from eBible.org `eng-kjv`):

| Test | Result |
|---|---|
| `bible -v kjv john 3:16`, `bible -v kjv ps 23` | ok: no ¶ marks or brackets; Psalm 23 "The LORD is my shepherd" (Hebrew numbering) |
| `bible ps 22` | ok: the same psalm in the Douay-Rheims (Vulgate numbering) |
| `bible -v kjv mt 22:17` | ok: "Caesar" (æ written ae) |
| `bible -v kjv sus 1` | ok: Susanna a book of its own; verses 1-33, `(more: bible sus 1:34-)` |
| `bible sus 1:1`, `bible 1esd 1:1`, `bible -v nab john 3:16` | ok: `Susanna: not in dra (Daniel 13 there)`, `1 Esdras: not in dra`, `nab: no such version in /n/pc/files` |
| `help bible`, `man bible` | ok: the versions dra and kjv; the page 3.6 KB, one part |

**2026-12-06, the Canisius** (branch `canisius`, build "canisius 1" on
alpha; `~/plan2040-pc/can` made by `tools/bible` from eBible.org `nld1939`):

| Test | Result |
|---|---|
| `bible joh 3:16`, `bible ps 23`, `bible 1 kor 13` | ok: the Canisius as the default (no `/fram/bible`), Dutch titles, plain ASCII |
| `bible jo 3:16`, `bible sus 1:1` | ok: `'jo': jozua, job, joel, jonas, johannes?`, `Susanna: not in can (Daniel 13 there)` |
| `bible dan 13:1` | ok: with the source's heading "Supplement. ..." inside the verse, as expected |
| `bible -v kjv joh 3:16` | ok: `John 3:16`, the English title for the KJV |
| `bible -v dra ps 118` | ok: verses 1-49, `(more: bible -v dra ps 118:50-)`: the `-v` kept |
| `echo dra > /fram/bible`, `bible joh 3:16` | ok: the Douay-Rheims |
| `echo nab > /fram/bible`, `bible joh 3:16`; `rm /fram/bible` | ok: `nab (the default, in /fram/bible): no such version in /n/pc/files`; the Canisius again |
| `help bible`, `man bible` | ok: the versions, Dutch names, `/fram/bible`; the page 5 KB: `(more: man bible 2)` |

**2026-12-07, `calc` step 2b: if and loops** (branch `calc2b`, build "calc2b 1" on beta):

| Test | Result |
|---|---|
| `calc clear -5 if dup 0 lt then neg end` | ok: 5 |
| `calc def fact 1 swap 1 swap for i i * next`, `calc 5 fact` | ok: 120 |
| `calc def gcd while dup 0 ne repeat swap over mod end drop`, `calc 12 18 gcd` | ok: 6 |
| `calc 0 1 100 for n n + next`, `calc 1 do 2 * until dup 100 gt end` | ok: 5050, 128 |
| `calc 1 if 2 end` | ok: `'end' where 'then' was expected (after 'if')` |
| `calc def forever while 1 repeat end`, `calc forever` | ok: `forever: stopped after 0.5 s (a loop that doesn't end?)`, the stack unchanged |
| `calc 0 1 1000 for n n + next`, `... 10000 ...` | ok: 500500, 50005000 (30,000 words in under 0.5 s: more than 60,000 words a second) |
| `cat /dev/tasks \| grep shell` | `max 510610 us`: the stopped `forever` line, 0.5 s |
| `calc -i`: `3 4 <` | ok: 1 (at the prompt `<` is the shell's: `< needs a path`) |
| `calc help`, `man calc 2` | ok: the new words, the IF AND LOOPS section |

**2026-12-14, `rosary`** (branch `rosary`, build "rosary 1" on alpha, `/n/pc` mounted):

| Test | Result |
|---|---|
| `rosary` (a Monday) | ok: `Maandag: de blijde geheimen`, the five with their passages |
| `rosary 1` | ok: the title, then Lucas 1:26-38 in the Canisius |
| `rosary 6` | ok: `'6': a mystery is 1-5` |
| `rosary glorierijke 4` | ok: the title, `(geen Bijbeltekst: de overlevering van de Kerk)` |
| `rosary gebeden` | ok: the whole file (2.5 KB, three 9P reads of 1 KB), without its `#` lines |

**2026-12-19, `calc` step 4b: units** (branch `calc4b`, build "calc4b 1" on beta):

| Test | Result |
|---|---|
| `calc clear 5_V 2k2_ohm /` | ok: `2.27272727273_mA` |
| `calc 1_in to mm`, `calc 98.6_degF to degC`, `calc 3_A 2_h *` | ok: `25.4_mm`, `37_degC`, `6_Ah` |
| `calc 1_m 2_s +` | ok: `+: m and s aren't the same kind of unit (1_m, 2_s)` |
| `calc help` | ok: the units lines, within 80 columns |
| power off and on, `calc` | ok: the four levels with their units still there |

**2026-12-20, `calc` step 4a: vectors** (branch `calc4a`, builds "calc4a 1" and "calc4a 2" on beta):

| Test | Result |
|---|---|
| `calc clear [36.8 37.0 37.4] mean` | ok: `37.0666666667` (build 1) |
| `calc [1,2,3] 7 /` | ok: `[0.142857142857 0.285714285714 0.428571428571]` (build 1) |
| `calc [1 2] [3] cat sto v`, `calc rcl v [4 5 6] dot` | ok: 32 (build 1) |
| `calc [1 2] [1 2 3] +` | ok: `+: vectors of 2 and 3 numbers: must be the same` (build 1) |
| `cat /fram/calc.vec` | ok: the three sevenths as `:` and 11 characters each, `1 2 3` as typed (build 1) |
| `calc 0 1 10000 for n n + next` | build 1: stopped after 0.5 s (the word lists were searched for every word); build 2 ok: 50005000 |
| `calc 0 1 10000 for n n sq + next` | stopped after 0.5 s, the stack unchanged: 40,000 words are too many for a line (build 2) |
| power off and on, `calc`, `calc rcl v` | ok: the six levels, vectors and all, and `[1 2 3]` (build 2) |

**2026-12-20, the shell's history** (branch `history`, build "history 1" on beta):

| Test | Result |
|---|---|
| Up, Enter: an older line again (`date`, `cal`) | ok |
| Up to `calc 3 4 +`, the `+` changed to `*` | ok: 12 |
| `echo hal`, Up, Down, then `f` | ok: `half` |
| `cat /dev/history`, and with `\| grep calc` | ok: every line typed, oldest first, the repeated ones once |
| `calc -i`, `1 2 +`, Up, Enter | ok: the line again (calc's stack was full by then, and said so) |

**2026-12-21, the 4" TFT as a console** (branch `tft80`, config `cpu_rp2040_tft`, builds "tft80 1" and "2" on alpha):

| Test | Result |
|---|---|
| a test page at power-up (build 1) | ok: exactly 80 columns and 32 lines |
| `/dev/screen/ctl`: `light`, `dark`, `on`, `off` | ok; light reads better than dark |
| the console on the TFT, `vi` (build 2) | ok: "feels much faster than the minicom display" |
| longest redraw | 104 ms at 31.25 MHz (`slow`), 91 ms at 62.5 MHz (`fast`), both without wrong pixels |

**2026-12-21, `more`** (branch `more`, config `cpu_rp2040_tft`, build "more 1" on alpha): the pager works correctly, `man more` too (Leon).
