# TODO

Ideas and open items for plan2040 (was picoos), on cpu_rp2040 so far. Nothing here is decided
until it's picked; the notes are first thoughts on how each would fit,
not a design. Newest ideas first.

## Ideas (2026-11-13)

### 1a. Config files

Now that `/fram` survives power cycles and firmware updates, settings
can live in files instead of in the firmware.

- A lot of this already works without new code, because the boot script
  is a file: `/fram/boot` can hold `echo 36.5 > /dev/setpoint`, and
  `cat /fram/setpoint > /dev/setpoint` restores a value saved earlier
  with `cat /dev/setpoint > /fram/setpoint`. Worth trying that way
  first, and seeing what's actually missing.
- What's missing then is probably the *saving*: something that writes a
  value back to a file when it changes (e.g. after UP/DOWN adjusted the
  setpoint), without wearing anything out (FRAM doesn't wear, so writing
  on every change is fine).
- Formats to choose from: one value per file (`/fram/setpoint` holds
  `36.5`; Plan 9 style, works with `cat` and `>` today) or `key=value`
  lines in one file with small `get`/`set` programs. One value per file
  fits picoos best; the 32-file directory limit is the cost.
- No directories yet, so naming carries the grouping: `pid.kp`,
  `pid.ti`, ... (11 characters max).

**`remember <device> <file>`** (name: Leon's choice), run as a background
job. **Built 2026-11-15**, see the README's "Settings that survive a
power cycle". The plan as it was:

- **What it does:** every tick (150 ms) it reads the device and the file;
  if they differ, it writes the device's value to the file. Otherwise
  nothing. One value per file, plain text, as the device speaks it.
- **Two lines per setting in `/fram/boot`, in this order:**
  ```
  cat /fram/setpoint > /dev/setpoint       # restore what was saved
  remember /dev/setpoint /fram/setpoint &  # from now on, keep saving changes
  ```
  Restore **first**: started the other way round, `remember` would save
  the device's default over the stored value before it's restored.
  (Only the very first time, when `/fram/setpoint` doesn't exist yet,
  the restore line fails harmlessly and `remember` creates the file.)
- **Why a program and not inside `/dev/setpoint`:** saving would then be a
  hidden fact of one driver. As a job it's visible wiring, like
  `adjust`/`follow`, and works for every device without new code:
  `/dev/percent`, `/dev/pid/kp`, `/dev/heaterauto`, `/dev/lamp`, ...
- **It saves every change, whatever made it:** the UP/DOWN buttons
  (through `adjust`), `echo 36.5 > /dev/setpoint`, a script.
- **Stateless on purpose:** it compares with the file, not with a value
  it remembers, so any number of `remember` jobs never share state (the
  trap `hyst` has). Cost: a few bytes read over I2C per job per tick.
- **Safe and free:** FRAM doesn't wear, so writing on every change is
  fine; a power cut mid-write leaves the old or the new value (the
  filesystem's write order), never half of one.
- **Settings are files, so `mkfs` erases them:** that works as a factory
  reset. Different from the hour counters on purpose: settings may be
  reset, operating hours may not.
- **Testable on cpu_rp2040 now**, before babywarmer: let the lamp
  remember whether it was on across a power cycle:
  ```
  cat /fram/lamp > /dev/lamp
  remember /dev/lamp /fram/lamp &
  ```

### 1b. cron — built 2026-11-15

Built as planned below: a kernel task + `/dev/cron` (on/off), lines from
`/fram/crontab`, plus `/dev/cons` for text on the terminal. See the
README's "cron". Decided: pipelines only (no builtins), nothing on an
untrusted clock, no catching up of skipped minutes. Original notes:

#### (original idea)

A crontab on the FRAM, driven by the RTC: run commands at set times.

- `/fram/crontab`, classic five fields plus a command:
  `min hour day month weekday command`, with `*`, numbers, lists
  (`1,15`) and steps (`*/5`). Write it with `cat > /fram/crontab` (`echo`
  can't write lines with `>`, `|`, `&` in them until the shell has quotes).
- A kernel task, not a job: checks `/dev/rtc` once a second, and on
  each new minute reads the crontab and runs the matching lines through
  the same pipeline machinery as the shell. Unkillable by `kill`, like
  the TFT's flush task was.
- Solves a known limit: a logger today needs `loop` and holds the
  shell. With cron, `*/1 * * * * date >> /fram/log` runs in the
  background.
- Questions to decide: where output goes (nowhere unless redirected, as
  real cron mails it; or a `/fram/cron.log`); what to do while
  `/dev/rtc/vl` says the time can't be trusted (probably: run nothing);
  shell builtins (`sleep`, `run`) in cron lines or only programs (a
  line could be `run <script>` to get both).
- Minute changes missed while the CPU was busy (a long I2C transfer) are
  impossible at a 1 s check, but a reboot at :59 could skip a minute;
  fine for logging, worth a note.

### 2. hexdump — done 2026-11-13

Built as below: `hexdump [-s] [-n] [path]`, `fs_pread()`, read-only
`/dev/fram` and `/dev/mem`, STAGE_BUF 4 KB. See the README. Original notes:

#### (original idea)

`hexdump` in the classic `hexdump -C` layout: offset, 16 bytes in hex,
the same bytes as ASCII:

```
00000000  70 66 73 31 01 00 40 00  80 00 20 00 00 00 00 00  |pfs1..@... .....|
```

- For files and anything else, as a filter: `cat /fram/boot | hexdump`.
- For the raw FRAM and for memory, devices are needed: a read-only
  `/dev/fram` (the whole 8 KB, under the filesystem) and maybe
  `/dev/mem`. Read-only on purpose: a stray `>` must not wreck the
  filesystem.
- The catch: picoos devices have no offsets (one read = the whole
  value) and pipes carry 1 KB. A hexdump line turns 16 bytes into ~78
  characters, so one pipe holds a dump of only ~200 bytes. Options:
  `hexdump <path> <offset> <length>` reading the device itself (simple);
  or a window device, `echo 4096 > /dev/fram/offset` then
  `cat /dev/fram | hexdump`, the same seek-then-read pattern as the TFT's
  `/dev/tft/seek` (`lseek()` + `read()`). Also a reason to look at
  streaming pipes (see below).
- Nice first use: look at the superblock (`pfs1`), the directory
  entries, and a file's chain, to see the filesystem the README
  describes.

### 3. Choosing what to build in — one plan2040 for all boards (planned 2026-11-20)

**Step 1 done 2026-11-21** (board test pending, see the README's Test
log): the tree is restructured into `kernel/` (now with the shell and
jobs), `fs/`, `dev/`, `prog/`, `drivers/`, `boards/cpu_rp2040/`,
`configs/cpu_rp2040.cmake`, `tests/host/`, and renamed plan2040 (banner,
CMake target `plan2040` → `plan2040.uf2`, README). The config lists
devices and programs by name; CMake generates `conf.cpp` with the
`dev_<name>_register()` / `prog_<name>_register()` calls. Sizes
(`MAX_JOBS`, `STAGE_BUF`, `PROG_MAX`, `FS_MAX_DEVICES`, `TASK_MAX`) come
from the config. Decided 2026-11-21: the shell and jobs go in `kernel/`;
the I2C bus/chip table waits for step 3; the PC tests are committed
with a Makefile (`make -C tests/host check`, outputs diffed against
`expected/`). The firmware came out byte-for-byte the same size, and the
tests' output was the same apart from the banner. Step 2 was done
differently: the new repo itself is the merge point. Next: step 3.

**Decided 2026-11-21: the babywarmer app comes from `../picoos`, not
from `../babywarmer`.** `../babywarmer` hasn't changed since 2026-08-15
(6e8418c, the "stable release line" split off picoos): PID and heater
run inside the firmware's own tasks there, not as jobs. `../picoos`
carried on to 2026-09-08 (89c16e5): heater control copied from
babywarmer and redone Plan 9 style as devices and programs (`dev/heater`,
`heaterauto`, `percent`, `phase`, `pid`, `relay`, `setpoint`,
`skintemp`, `ambient`, `current`, `alarm`, `alarmcheck`, `seg7`, `tft`;
`prog/pid`, `phase`, `safelut`, `alarm`, `alarmcheck`, `ledwire`,
`tftwire`, `monitor`), plus the ST7735 TFT (`tft/`) and `ntc.cpp` /
`ntc_lut.h`. So `apps/babywarmer/` is built from picoos @ 89c16e5, and
each commit says where its parts came from. `babywarmer_v1` stays the
name of the *board* (the old babywarmer PCB) and its config.
`../picogateway` (2026-09-08, d514ba0: wifi, LoRa, ThingSpeak, OLED,
EEPROM) is the source for the gateway app, step 4. **Postponed
(Leon, 2026-11-21): babywarmer first.** The gateway needs a Pico W
build (`PICO_BOARD=pico_w`, the cyw43 wifi driver, lwIP, its own
`lwipopts.h`), different SDK libraries and options from everything
else; the config can set `PICO_BOARD` already, the rest waits.

**The babywarmer_v1 hardware hack** (decided 2026-11-21, Leon; plan
changed the same day): **the cpu_rp2040 board becomes the CPU of the
old babywarmer PCB.** The babywarmer's own RP2040 is no longer used; the
cpu_rp2040 board is wired in its place, the way it will sit on the
future carrier board. The babywarmer pin map carries over unchanged
(buttons, buzzer, LEDs, 7-segment, lamp, SSR, relay, TFT, ADS1115). So
the babywarmer app runs on real hardware with everything plan2040 has
(files on `/fram`, `remember`, cron, the hour counter, `date`), long
before the new carrier exists, and on the very CPU board it will have
there. Two I2C buses, as on the future carrier:

| Bus | Pins | Chip | Address | Where |
|---|---|---|---|---|
| local (i2c1) | GPIO14/15 | FM24CL64B FRAM | 0x50 | on cpu_rp2040, as now |
| local (i2c1) | GPIO14/15 | PCF8563T RTC | 0x51 | on cpu_rp2040, as now (supercap backup) |
| header (i2c0) | GPIO12/13 | ADS1115 ADC (NTCs) | 0x48 | on the babywarmer PCB |
| header (i2c0) | GPIO12/13 | 24C512 EEPROM, the NTC lookup table | 0x52 | added by Leon, next to the ADS1115 |

The EEPROM sits on the ADS1115's bus on purpose: the same place it will
have on the future ADC module (ADS1115 + EEPROM), so the software never
has to move it. A2 A1 A0 = 010; WP to GND, or to a free GPIO to guard it
in hardware; 128-byte pages, ~5 ms per page write. Wiring: Leon keeps the
wires short and neat; 3.3 V only (the RP2040 isn't 5 V tolerant, the
LESSON in `boards/cpu_rp2040/board.h`); the header bus's pull-ups come
from the babywarmer PCB / the added parts, ~2-5 kOhm in total.

**The old RP2040 stays on the PCB, held in reset** (Leon, 2026-11-22):
not desoldered; its RUN pin tied to GND, and it **stays powered** (an
unpowered RP2040 would clamp every shared net through its ESD diodes
and be back-powered through its pins). In reset its pads are in their
reset state: input, output driver off, and (per the RP2040 datasheet,
to confirm with a meter) the **internal pull-down on, ~50-80 kOhm, on
every GPIO**. So the nets aren't floating; each gets a weak pull-down:
- Outputs (SSR, relay, buzzer, LEDs, 7-segment, TFT, lamp): fine, ~66 uA
  extra load for the new chip.
- I2C GPIO12/13: fine, the 4k7 pull-ups still give ~3.0 V high.
- **The six buttons (GPIO 2, 7, 8, 9, 28, 29): a problem.** plan2040 uses
  only the RP2040's internal pull-ups (~50 kOhm); against the old chip's
  pull-down a released button sits around 1.65 V, undefined: random
  presses. **Fix: an external ~10 kOhm pull-up from each button line to
  3V3** (never 5 V), giving ~2.75 V. Unless the babywarmer PCB has
  pull-ups there already (picoos used only the internal ones, so
  probably not).
- GPIO26 (current sense): the extra ~50 kOhm to ground loads the sense
  circuit a little; `/dev/current` may read lower than on the old board.
- RUN straight to GND (a pull-up/reset button on RUN only costs a few
  hundred uA). One 3V3 source for the shared rail, never two regulator
  outputs in parallel.
- Check after soldering, before plan2040: `bringup` with the buttons
  untouched must report no presses; a released button line measures
  close to 3.3 V.
- **Done (Leon, 2026-11-23):** 3k3 pull-ups to 3V3 on the six button
  lines (a released button then sits at ~3.1 V against the old chip's
  ~50 k; 1 mA when pressed); every pull-up checked, any to +5 V moved to
  3V3. The 24C512 is soldered: its datasheet marks A2 as NC (that chip
  has only A1 and A0; the A2 address bit is 0 inside), so A0 and the NC
  pin to GND, A1 to 3V3: address `1010 0 1 0` = **0x52**, as in
  `board.h`. (A part whose A2 does work, like Microchip's 24LC512, gives
  the same address with A2 on GND.) Hack not finished yet.

Software for this combination, in step 3:
- `boards/babywarmer_v1/`: cpu_rp2040's local bus (FRAM, RTC) plus the
  babywarmer pin map (`../picoos/warmer.h`) and the header bus i2c0
  12/13 (ADS1115, EEPROM). Two buses in one board: the first real use for
  the bus/chip description below.
- `bringup.cpp` for it: local scan 0x50 0x51, header scan 0x48 0x52, the
  FRAM and RTC tests as on cpu_rp2040, an EEPROM test (read, and a
  write-and-restore of one page), the buttons. First thing to run after
  the hack.
- The EEPROM is the first place to build `/dev/eeprom`, `/dev/lut` and
  the calibration workflow (`cat > /fram/ntc.pts`, `cp /fram/ntc.pts
  /dev/lut`, see below). Until a table is written, picoos's `ntc_lut.h`
  in flash is the fallback.
- A whole-table EEPROM write (512 pages, ~3 s) holds the header bus,
  and with it the ADS1115: bench only, not while the heater runs (as
  noted below).

**Step 3: decided 2026-11-21, and the order.** From the picoos survey
(picoos @ 89c16e5: ~45 devices, 8 programs, the ST7735 code, `ntc_lut.h`,
a 13-line boot script that wires the whole controller):
- The babywarmer's own parts live in `apps/babywarmer/{dev,prog,tft}`;
  the config names them like any other device or program (looked up in
  the app first, then in `dev/`/`prog/`). Chip drivers in `drivers/`
  (ADS1115, ST7735), the babywarmer screen in `apps/babywarmer/tft`.
- I2C buses and each chip's bus + address in `board.h` (a fact of the
  board, not of the firmware), not in the config. The config table above
  stays possible later.
- `../pico-ads1115` (BSD-3, Antonio González) copied into
  `drivers/ads1115/` with its LICENSE and where it came from.
  (Replaced 2026-11-23 by our own driver, see step 3e below.)
- The built-in boot script is a plain file in the app
  (`apps/babywarmer/boot`, and `tftmon`), embedded by CMake; `/fram/boot`
  still overrides it.
- Kept from plan2040 where both have one (newer): `lamp`, `buttons`,
  `cat`, `echo`, `select`, ... `/dev/alarm` owns GPIO1, so the
  babywarmer config drops `led`. Dropped from picoos: `pico-onewire`
  (linked, never used) and C++ exceptions (switched on, never used).
- ~66 devices: the babywarmer config sets `FS_MAX_DEVICES` higher.

Order, one commit each, tested on the PC and then the board:
- **3a** `boards/babywarmer_v1/` (two buses), the shared
  `boards/bringup.cpp` (EEPROM test), `drivers/at24c`,
  `configs/babywarmer_v1.cmake` with the generic devices only: the
  first test after the hack. **Built 2026-11-21**, board test pending.
- **3b** apps in CMake (`apps/<app>/dev,prog,scripts`), the built-in
  scripts as files (`scripts/boot`). **Built 2026-11-21** (saves 4 KB
  RAM: the scripts stay in flash), board test pending.
- **3c** sensors: `drivers/ads1115`, ntc, skintemp, ambient, current.
  **Built 2026-11-21**, board test pending. The ADS1115 library is
  copied in as it was, then changed in its own commit: I2C timeouts, a
  limit on the conversion wait, true/false results (a missing ADS1115
  could otherwise spin until the watchdog reset the board, every boot
  again), and an unset `fsr` for two PGA codes. **Open questions
  (2026-11-21), to decide with the control step (3e):**
  - `ntc_convert()` (unchanged from picoos): codes 9744..21742 clamp to
    the coldest entry, but codes from 21743 up wrap around (`short`
    arithmetic) to the *hottest*, 91.8 C. What does a broken or
    unplugged NTC give on this circuit, near full scale or near zero?
    Out-of-table readings should probably be an error (cat fails, the
    alarm logic sees it) rather than any temperature. `ntctest` shows
    the mapping.
  - The recalibrated table (2026-08-30, substitute NTC) bottoms out at
    22.9 C: a colder room reads 22.9 (picoos's alarmcheck puts its low
    alarm at 23 C for exactly that reason, so it can still fire;
    corrected 2026-11-22, an earlier note here said a 10 C alarm).
    The EEPROM table (3g) is the real fix; until then, worth knowing.
  - **Decided 2026-11-21 (Leon):** the NTC table is messy and
    experimental; both points get fixed with the full EEPROM lookup
    table (3g), not in `ntc.cpp` now.
- **3d** outputs: heater + its tpo task, relay, seg7 + `/dev/leds`, alarm.
  **Built 2026-11-21**, board test pending. Ported unchanged apart from
  the includes and init: `/dev/heater` registers the `tpo` task and the
  bargraph PWM itself, `/dev/seg7`'s register does the 1 s lamp test (both
  were in picoos's main()). The config drops `/dev/led` (`/dev/alarm`
  owns GPIO1). `tests/host/outtest` checks them on fake GPIO/PWM.
- **3e** control: setpoint, heaterauto, percent, pid, phase, safelut,
  alarmcheck, alarm, ledwire, monitor, and the boot script.
  **Built 2026-11-22**, board test pending. The 13 files ported
  unchanged apart from includes and register names; the boot script is
  picoos's, plus `date` and the LAMP button, minus `tftwire` (3f).
  `tests/host/bwsim` runs the whole controller on the PC. **Open
  points it showed (2026-11-22), to decide:**
  - **A dead ADS1115 keeps the heater running.** Every control program
    reads a failed device as a fallback value (skin 0.0): `alarmcheck`
    raises the low alarm (buzzer) but keeps the relay on whenever the
    power is > 0; `phase` ends in `safe`; and `cat /dev/ambient | safelut`
    now fails every time, so `/dev/safepower` keeps its last value: the
    heater runs at, e.g., 39 % with no working sensor. (In picoos a dead
    ADS1115 hung the board instead, not better.) A sensor fault should
    probably be an alarm of its own that switches the heater off and the
    relay off: e.g. `alarmcheck` treating an unreadable `/dev/skintemp`
    as a fault, and `phase` going to a state with 0 % power.
  - **The heater-fail check can false-alarm between 50 and 99 % power.**
    It reads `/dev/current` once every 15 s, 8 samples within
    microseconds; the TPO has the SSR off for part of every 15 s window,
    and a check landing there sees "heating hard, no current". bwsim
    shows it during boost (80 %). babywarmer's original kept a rolling
    average over time (`curr_sense_table`); picoos's 8 instant samples
    don't. On the board it depends on whether the current-sense circuit
    filters (an RC). Fixes: average over a TPO window, or only judge
    while the SSR is on.
  - **A failing background job prints its error every 150 ms** (bwsim:
    11250 `cat: error` lines in 10 minutes from the two NTC pipelines):
    unusable console exactly when something's wrong. Print once per job
    until it works again?
  - In bwsim, safe mode at 39 % never reached the recovery temperature,
    so it stayed in `safe`; that's the rough thermal model, not a
    finding, but worth watching on the real warmer.
  - **Decided 2026-11-23, the principle (Leon):** "machines work for us,
    we not for them, so try to do at least something for - in this case
    the baby". Never (1) a sluggish, delayed user interface, (2) a machine
    giving up its work because one subsystem fails, (3) a cryptic error
    message followed by giving up. So: **degrade, keep retrying, explain**;
    switch off only where carrying on would harm (overtemp, a stuck SSR),
    and say so.
  - **Decided 2026-11-23, the design for the three points:**
    1. **A fallback ladder for the sensors**, instead of a stale value:
       | What works | What the warmer does | What it says |
       |---|---|---|
       | skin + room NTC | PID, as now | - |
       | room NTC only | safe mode, power from `safelut` (as now) | SENSOR alarm: skin sensor failed, heating from room temperature |
       | neither (ADS1115 dead) | **manual mode** (MAN), power = `safelut` for the last room temperature it saw, capped; `/dev/percent`'s 10 % if it never saw one; UP/DOWN adjust it, as in normal manual mode | SENSOR alarm: no temperature sensors, heating at N % |
       | any | keeps retrying; back up the ladder by itself when sensors answer (auto again) | sensor OK again |
       The relay still goes off on overtemp or a stuck SSR. To check:
       what IEC 60601-2-21 (radiant warmers) requires on a sensor fault.
    2. **Heater check only while the SSR is on**: no current while it's
       switched on = heater alarm ("no current while switched on:
       element, fuse or SSR?"); current while it's off = stuck SSR (relay
       off, as now). No more false alarms between 50 and 99 %.
    3. **Errors in plain words, once, without slowing anything down**
       (a kernel change, for every board):
       - `errstr`, as in Plan 9: a device or program that fails sets a
         short reason text; `cat` prints `cat: /dev/skintemp: ADS1115
         (0x48, header bus) not answering` instead of `cat: error`.
       - A background job prints its error once when it starts failing
         and once when it works again (`job 7: ok again`); `jobs` shows
         each job's last error.
       - Backoff: after a failed transfer a device answers "still
         failing" at once for ~1 s before trying the chip again, so a
         stuck bus (10 ms per timed-out transfer) can't make the buttons,
         displays or console sluggish.
    Order: 3 first (kernel, all boards, the others use it), then 2,
    then 1; each with PC tests (bwsim) before the board.
  - **Decided 2026-11-23: our own ADS1115 driver, and a driver standard.**
    The copied pico-ads1115 (BSD-3: legally fine to keep) goes, for
    technical reasons: four of its functions needed fixing already
    (timeouts, results, the conversion wait, the PGA bug), it takes bus
    and address as arguments instead of from `board.h`, keeps a shadow
    of the config register, can't say why it failed, and above all it
    **busy-waits ~8 ms per reading** (start, poll until done): with the
    boot script's three ADC pipelines plus `phase` and `alarmcheck`
    that's ~25 ms of a blocked CPU per 150 ms, buttons/displays/console
    waiting (Leon's principle 1). Instead:
    - `drivers/ads1115.cpp`, ~80 lines from the datasheet, plan2040
      style; the library credited in a comment (picoos started with it;
      git history keeps both).
    - **Background sampling**: a small kernel task starts a conversion,
      reads it on a later tick, next channel (skin, room, ...), never
      waiting. `/dev/skintemp`, `/dev/ambient` answer at once with the
      latest value, or fail with an errstr when it's too old or the chip
      stopped answering. Retry/backoff in one place; the fallback ladder
      gets a reliable "sensor dead"; the EEPROM table (3g) plugs in there.
    - **`drivers/README.md`, the contract every driver follows:** bus and
      address from `board.h`; a timeout on every transfer; true/false
      results with an errstr text; no call blocks longer than ~1 ms
      (conversions, EEPROM page writes split across ticks); the plain
      C++ subset (no heap, exceptions, STL, templates); a header comment
      with the chip's facts. `pcf8563`, `fm24cl64`, `at24c` mostly meet
      it already (`at24c`'s ~5 ms page wait is the next to split).
    **New order:** (1) errstr in the kernel, (2) the driver standard and
    our own ADS1115 with background sampling, (3) the heater check, (4)
    the sensor ladder.
  - **(1) built 2026-11-23**, board test pending: `kernel/errstr.{h,cpp}`
    (`werrstr()`, `errstr()`), `kernel/fs.cpp` puts the path in front and
    a general reason when a device gives none, `fs/framfs.cpp` says why
    at every failure, `kernel/jobs.cpp`: `pipeline_run_once()` returns
    ok/failed with `pipeline_error()`; a background job prints its reason
    once (again if it changes) and "ok again"; `jobs` shows `failing:`;
    cron prints a failing line's reason. `/dev/skintemp`, `/dev/ambient`
    say "ADS1115 (0x48) not answering" (until the new driver). Not yet:
    the 1 s backoff (came with the new ADS1115 driver, step 2), and
    more reasons in other devices and programs (gradually). A job's
    message can still land right after the `% ` prompt (the prompt
    redraw item below).
  - **(2) built 2026-11-23**, board test pending: `drivers/ads1115.cpp`
    from the datasheet (start / ready / result, never waiting;
    `ads1115_convert()` for bringup and boot), `drivers/README.md` (the
    contract, and where each driver stands: `fm24cl64`, `pcf8563` lack
    errstr reasons (**done 2026-11-24**, `tests/host/drvtest`; `/fram`
    also mounts again by itself when the FRAM answers again); `at24c`
    waits ~5 ms per page, to split with 3g, done),
    `apps/babywarmer/ntcadc.cpp`: the "adc" task, each channel every
    ~100 ms, 1 s backoff, fresh for 1.5 s. `/dev/skintemp`, `/dev/ambient`
    answer at once. `tests/host/adctest` against a fake ADS1115: ~1.3 %
    CPU normally, ~1 % with a stuck bus, a failure shows after 1.5 s with
    its reason, recovery within a second, one glitch never shows.
    `bringup` reads all ADS1115 inputs (`adc`).
  - **(3) built 2026-11-23**, board test pending. While building it, a
    second problem with picoos's check showed: it ran every 15 s
    against a 15 s TPO window, so it landed at nearly the same point of
    the cycle every time, and at low power a dead heater could go
    unnoticed for minutes. Now `alarmcheck` judges the current **every
    second** against the SSR's real state (new `/dev/heater/ssr`: `on
    1300`, ms in that state; `/dev/relay` readable): no current after
    the SSR and relay have been on for 0.5 s, or current after the SSR
    has been off for 0.5 s (stuck SSR), each after 3 such seconds in a
    row. `/dev/alarm/heater` keeps its reason (`on: no current while
    switched on (element, fuse or SSR?)`). A stuck SSR opens the relay
    and keeps it open (latched) until `echo off > /dev/alarm/heater` or
    a reboot. bwsim: no false alarms in boost; broken element found in
    ~6 s, stuck SSR in ~9 s.
    **Decided 2026-11-23 (Leon): a stuck SSR is the exception to "keep
    doing something for the baby".** An SSR that's always on means the
    heater is out of control; letting the mechanical relay click away as
    a stand-in switch is too dangerous. So: relay off and held off,
    heater-failure alarm, until the repair (`echo off >
    /dev/alarm/heater`) or a reboot. (That's what step 3 does.)
  - **Step 4, discussed 2026-11-24: the guard.** Leon: the fallback
    ladder is the most important ruling task, and it isn't only about
    hardware: a skin sensor that falls out of the bed still *works* but
    measures the wrong thing, and the PID then drives the heater up.
    Three scenarios with a working sensor: (1) it falls out while the
    baby is warm, (2) it's out of the bed from the start, during
    warm-up, (3) it's wrongly placed. What picoos's `phase` watchdogs
    catch today: (1) yes (fast drop, or > 3 C below setpoint for 20 s),
    but the PID ramps up until then; (2) yes ("no rise" in 5 min at
    80 %), **but not when the sensor lies on the mattress under the
    heater** and warms up; (3) "too low" partly, "too high" (under the
    baby, in direct radiation: the baby gets cold) not at all. And
    `phase` is a job: `kill` stops it, a `/fram/boot` without it has no
    watchdogs at all.
    **Decided 2026-11-24, the guard as a kernel task:**
    - `apps/babywarmer/guard.cpp`, a kernel task, once a second,
      registered by the app itself: can't be killed, doesn't depend on a
      boot script.
    - It reads only **hardware facts and the user's intent** (skin, room,
      current, the SSR, setpoint, auto/manual), never what a job computed
      (`/dev/state`, `/dev/pidout`): those are what it guards. In auto
      mode a `/dev/pidout` not updated for ~10 s means the control jobs
      are gone: fall back.
    - **Scope: trust + power limit + all of alarmcheck's safety**:
      overtemp -> relay off, the heater-current check, stuck SSR, writing
      `/dev/alarm/*`. `alarmcheck` (the job) goes. `alarm`, `ledwire`,
      `tftwire` stay jobs: they only show what the guard decided.
    - **Three levels of trust** in the skin reading, in `/dev/guard`
      with the reason: `ok`, `safe: <why>`, `none: <why>` (`suspect` in
      the first draft, see the decision below).
    - **In safe and none the guard provides the power itself**
      (safe: safelut from the room temperature; none: the
      conservative manual %, adjustable with UP/DOWN), whatever the jobs
      do: the ladder works with every control job dead, and also when the
      sensor reads too high (a cap alone would let the baby get cold).
      In ok it caps (a sane maximum).
    - **Enforced where the hardware is:** `tpo_apply()` drives the SSR
      with the guard's decision (cap, or the fallback power), so it acts
      within 100 ms even if no job writes `/dev/heater` again.
      `/dev/heater/limit` shows it.
    - **Manual mode: hardware safety only** (overtemp, heater current,
      stuck SSR, the skin temperature alarms); no plausibility power
      limit: in manual the nurse decides the power.
    - **phase's watchdogs move into the guard** (one owner of "can the
      skin reading be trusted"). `phase` keeps only the warm-up sequence
      (idle, boost, coast, pid), follows `/dev/guard` (shows safe,
      reseeds the PID on recovery).
    - Test: bwsim kills the control jobs and takes the sensor off; the
      heater stays within the guard's limits.
    **Decided 2026-11-24 (Leon): no "suspect" plausibility detection.**
    Proposed were extra checks (heating effort much above safelut for
    minutes, skin rising faster than a baby can, skin high on ~0 %
    power, a 15 s TPO ripple test). Leon: too hard to detect reliably,
    too many false alarms; e.g. a ceiling fan also makes the heater work
    harder than normal. A warmer that alarms for nothing gets ignored.
    So the guard keeps **only picoos's proven checks, for two
    scenarios**:
    - (1) the sensor falls out while warm: **fast drop** (> 0.08 C/s for
      3 s, more than 2 C below setpoint) or **sustained low** (more than
      3 C below setpoint for 20 s) -> safe;
    - (2) the sensor is out during warm-up: **no rise** (< 0.3 C in 5 min
      of boost) -> safe;
    - plus the hardware cases (no skin reading -> safe; no sensors at all
      -> none).
    **Recovery: by itself** (Leon), when the skin is within 2 C of the
    setpoint (picoos's rule) for 2 minutes, so it doesn't flip back and
    forth.
    **Known limit, accepted:** a sensor lying on the mattress under the
    heater warms up, passes "no rise", and the PID then controls the
    mattress spot (scenario 3, wrongly placed, isn't detected).
    **Decided 2026-11-24, what the nurse sees:**
    | | ok | safe (sensor off the baby, no rise, skin unreadable) | none (no sensors) |
    |---|---|---|---|
    | the warmer does | PID | heats from the room temperature (safelut) | manual at a conservative %, UP/DOWN adjust it |
    | CHK LED | off | on | on |
    | TFT | normal | SENSOR icon + yellow triangle blink | same, MODE icon shows manual |
    | big display | skin temperature | **the reading, blinking** (shown, not trusted: it may be the room) | blank (no reading) |
    | small display | setpoint | the power it heats with now (e.g. `39`) | the manual % |
    | buzzer | - | **sounds; MUTE silences it for 1 min**, then again until fixed | the same |
    | the nurse | - | puts the sensor back: skin control again by itself after 2 min plausible; or takes over with MANUAL | fixes the sensor/cable; meanwhile UP/DOWN |
    | console | - | once: `guard: safe: <why>, heating N % from room T`; later `guard: ok again` | once, with the reason |
    A text line on the TFT's warmer screen ("SENSOR OFF BABY? heating
    39 %"): **later**, designed in the st7735 repo (display.h) and
    re-synced; for now icons, LEDs, displays, buzzer.
    **Still to look at:** what IEC 60601-2-21 (radiant warmers) requires
    (sensor fault alarm, temperature deviation alarm, output limits in
    baby control mode).
  - **4a built 2026-11-24** (the safety core), board test pending:
    `apps/babywarmer/dev/guard.cpp` (the task, `/dev/guard`), the
    guard's say in `heater.cpp` (`heater_guard()`: cap, or its own
    power; applied in `tpo_apply()`; `/dev/heater/limit`), the room
    table shared (`safelut.cpp`), `/dev/alarm/sensor`, `prog/alarmcheck`
    gone (into the guard), `phase` slimmed to the warm-up sequence.
    **Bumpless handover (Leon, 2026-11-24):** back from safe, `phase`
    seeds the PID integral so its first output is the power in use
    (picoos seeded 0.0: bwsim showed the power dropping from 39 % to
    ~3 %, the baby cooling, and a false "sensor off the baby" every ~10
    minutes). bwsim covers every case (see its story).
    **Open, the 39 % bench check (Leon):** the room table is a guess
    ("helps the baby a bit better than nothing"). It conflicts with
    picoos's note that the real PID integrator settled at ~6.6 %. Which
    is right decides two things: (a) if ~7-10 % is the real steady
    power, safe mode's 39 % is 3-4x too much, and safe mode is open
    loop (with the sensor off the baby nothing sees the baby getting
    too warm): **too low is safer than too high there**; (b) if ~39 % is
    right, picoos's coast seed (3 %) is far too low (bwsim: after `none`
    the fresh start-up coasts, the PID starts from 3 %, the baby cools,
    a false "safe" at 108:58).
  - **4b built 2026-11-24**, board test pending: `ledwire` (CHK; the
    big display blinks in safe, blank in none) and `tftwire` (SENSOR
    icon) from `/dev/guard`; `/dev/seg7big/blink` with a "seg7" task;
    the boot script's small display line is a `select` on `/dev/state`
    (manual %, setpoint, or the power in safe). bwsim decodes both
    displays: every state as decided. Left for later: the TFT text line
    (st7735 repo).
  - **Step 5: the field warmer's lessons back, before the first
    hardware test** (evaluated 2026-11-24). `../warmer/warmer.cpp`
    (LH20260427, 2026-04-27) is the **only firmware tested for real**
    (real heater, real NTC, a real room in Vietnam); `../babywarmer`
    and `../picoos` came later and were bench tests only. Compared line
    by line with plan2040's babywarmer app. Leon: "otherwise we would be
    wasting time and re-inventing what we already did before."
    **The decisive difference: plan2040 has no feed-forward.** In the
    field warmer the power in PID mode is `ff_table(room)` (30 % at
    24 C, 25 % at 28 C) + PID, the PID part clamped to -35..+25 %, the
    total to 0..75 % (`DUTY_MAX`). picoos cut the feed-forward on
    purpose ("PID alone", `prog/pid.cpp`), so the integrator has to
    carry the whole ~27-30 % by itself: at Kp/Ti = 0.015 %/(C s) that's
    ~1800 C s of error, e.g. 1 C too cold for half an hour. The coast
    seed of 3 % was meant *on top of* the feed-forward; alone it's far
    too low. That is what bwsim showed (power 3 % after coast, the baby
    cooling, a false "safe" at 108:58).
    **It settles the 39 % question:** picoos's "integrator settled at
    ~6.6 %" was the integrator on top of the feed-forward, not the total
    power. The field log: the heater settled at 27.3 % in a 27.7 C room;
    the safe table (`safelut.cpp` is exactly the field's
    `safe_ff_table`) gives ~32.5 % there, ~5 % above the real steady
    power: a mild warm bias in open loop, field-derived, not a guess.
    The bench check becomes a confirmation.
    **The NTC table is right:** the field's `ntc_lut.h` (650 entries,
    0.1 C) and plan2040's built-in MF58 B3950 table agree within
    +-0.15 C over 30-40 C (+-0.2 C over 14-50 C).
    **Everything compared:**
    | | Field warmer | plan2040 (2026-11-24) | |
    |---|---|---|---|
    | NTC table | 650 entries, 0.1 C, clamps out of range (templow/temphigh) | built-in MF58 table, interpolated; out of range a reading fails, guard to safe | agree +-0.15 C |
    | PID gains | Kp 3, Ti 200, Td 5, dt 1 s, D on measurement, anti-windup | the same | ok |
    | PID output | FF + PID(-35..+25), total cap 75 % | PID(0..100), no cap in ok (`guard.cpp`: 100) | **to fix** |
    | Boost / coast | 80 % to setpoint-3, 0 % for 45 s, seed 3 | the same (the seed wrong without FF) | ok with FF |
    | Setpoint raised >= 2 C | back to boost (commit 2026-04-27) | missing | **to fix** |
    | Manual | step 5 %, max 80 %, back to 10 % on every switch to manual (customer request) | step 0.5 % (`adjust`'s one step), max 100 %, no reset | **to fix** |
    | No-rise | coded as 5 min, but counts 1 s ticks against `300000/TICK_MS`: really **50 min** (a bug) | really 5 min | **to decide**: 5 min never field-tested |
    | Sensor off the baby | fast drop, sustained low -> safe | the same thresholds | ok |
    | Safe mode | safe table capped 55 %; CHK LED only, no buzzer (commented out); back to PID at once at setpoint-2 | the same table; buzzer, blinking display; back after 2 min, bumpless | stricter, decided; nothing above 55 % in safe |
    | Temperature alarms | high: skin > setpoint+2; low: skin < room-2 | fixed 40 C / 23 C (picoos's test thresholds) | **to fix** |
    | Relay off, overtemperature | skin > setpoint+3 | the same | ok |
    | Heater current | every 15 s, 8-sample average (false alarms at 50-99 %) | every 1 s, after the SSR settles, 3 s confirm, stuck-SSR latch | better |
    | Dead ADS1115 | the library waits forever: watchdog reboot every ~8 s, each back into 80 % boost | reason in words, safe, retry every 1 s | much better |
    | Dead control | impossible (one loop) | possible (jobs, `/fram/boot`); the guard catches it in 10 s | new risk, covered |
    | Structure | one 1245-line loop | ~12 jobs from a script + kernel tasks (~0.6 s chain delay, nothing against a 15 s TPO) | flexible, observable, more parts |
    | Telemetry | one line per second (state setp skin amb heat low high curr fail warn pid_i pid_pm): Leon's tuning logs | `monitor`, another format | **to add** |
    **Chances:** as it is now, plan2040 would keep the baby warm *worse*
    than the field warmer (slow undershooting approach, false safe
    alarms) while failing *more* safely. With the field's control back,
    it equals the proven control and exceeds its safety.
    **To do, in this order, before the first hardware test:**
    1. **Feed-forward back.** **Decided 2026-11-24 (Leon):**
       - `fftable`, built in exactly like `safelut`: the field's
         `ff_table` compiled in (reflash to change, as in the field; a
         `/fram` override can come later without redesign):
         `cat /dev/ambient | fftable > /dev/ffpower &`.
       - **`pid` takes the feed-forward as a bias**, an optional 4th
         argument: `pid /dev/state pid /dev/setpoint /dev/ffpower`, and
         computes the field's formula in one place:
         `pidout = clamp(ff + clamp(P + I + D, -35, +25), 0, 75)`, the
         anti-windup on the PID part's clamp, as in `warmer.cpp`. The
         limits are devices (`/dev/pid/min`, `/dev/pid/max`,
         `/dev/pid/outmax`). Without the 4th argument `pid` works as now.
       - **Room sensor down** (decided 2026-11-24, Leon): keep the last
         feed-forward while it's younger than ~10 minutes (a room changes
         slowly), then a conservative 30 % (the table at 24 C); the PID
         corrects the rest, an alarm says the room sensor is down. (The
         field used 50 %: a high bias in a warm room.)
       - `phase`'s seeds include the FF: the coast seed of 3 % is the
         integrator on top of it again, and the bumpless handover from
         safe seeds `integral = power in use - ff - P - D`.
    2. Caps (decided 2026-11-24, Leon): **75 % in `pid`'s formula only**
       (the PID phase, as `DUTY_MAX` in the field); **boost stays a fixed
       80 %**, never capped (40 % was too little, 100 % overshot ~1 C
       from the heat stored in the mattress); the **guard's backstop in
       auto: 80 %** (the most auto ever asks; it only stops a broken or
       edited job); **manual at most 80 %** (`/dev/percent`).
    3. Manual: 5 % per step; back to 10 % on every switch to manual.
    4. Re-boost when the setpoint goes up by 2 C or more (and, decided
       later the same day, the skin is more than 3 C below it).
    5. Alarms: high at setpoint+2, low at room-2, as in the field.
    6. No-rise: **5 minutes** (decided 2026-11-24, Leon; 10 in the first
       decision that morning, changed after the April field logs, see
       below): what the field code meant (the tick bug made it 50).
    7. The field's telemetry line, as an option, so new logs compare
       side by side with the April logs.
    8. Then board and bench tests; the 39 % bench check confirms.
    **Built 2026-11-24** (items 1-7), board test pending (README Test
    log): `fftable.{h,cpp}` + `prog/fftable`, `/dev/ffpower` (last value
    10 min, then 30 %), `pid`'s bias and `/dev/pid/{min,max,outmax,bias}`,
    `phase`'s re-boost and FF-aware bumpless seed, `/dev/setpoint/raised`,
    `/dev/percent` 0-80, the switch to manual at 10 %, `adjust`'s own step
    for the off-target (5 %), the guard's 80 % cap in auto, no-rise 10 min,
    the field alarms, the room-sensor alarm, `monitor` as the field line.
    bwsim: the false "safe" at 108:58 is gone. Two things it showed, **to
    discuss**:
    - **A +2..3 C re-boost is a 45 s pause.** As in the field code: boost
      ends when the skin is within 3 C of the setpoint, so after +2 C it
      goes straight to coast (0 % for 45 s) and pid starts again from the
      3 % seed, dropping the converged integrator. In bwsim's light model
      the skin falls ~1 C meanwhile. Perhaps re-boost only when the skin
      is more than 3 C below the new setpoint, and otherwise let the PID
      climb. **Decided 2026-11-24 (Leon): so.** bwsim, 36 -> 38 C: no dip
      (the field rule: skin down to 34.9 C in the 45 s at 0 %), 38 C
      reached ~3 minutes sooner. Built the same day.
    - **10 minutes of no-rise is 10 minutes of 80 % open loop** when the
      sensor is out of the bed: in bwsim the baby reaches 41 C before safe.
      **The April field logs** (`../warmer-1apr/warmerlog-{1,2,3}.txt`,
      `../warmer-5apr/warmerlog7.txt`, boost at 100 % then) show four real
      warm-ups: ~2 min dead time, then 1-2 C per minute; the 0.3 C rise
      after ~2.5-3 min; a whole warm-up to setpoint-3 in 3.5-5.5 min. So
      10 min is ~2 warm-ups of heat with the sensor out. **Decided
      2026-11-24 (Leon): back to 5 min**, built the same day. Unknown from
      the logs: what the sensor was on, and a cooler room (the room read
      25.0 C throughout, perhaps unconnected); the hardware test at 80 %
      checks the margin.
  - **Step 6: a critical review, and IEC 60601-2-21** (2026-11-24,
    Leon: "we added so much code that I lost track a bit ... ../warmer
    was very simple"). Written while Leon works on the hardware; nothing
    decided yet.
    **Size.** Code lines without comments: `warmer.cpp` 822 (one file,
    one loop). plan2040's babywarmer control + safety + UI wiring 1682,
    plus the kernel 918 (shell, jobs, files: shared by every board), the
    generic programs the boot script uses 219, the NTC table 551, the
    TFT 4893 lines (a copy of the st7735 repo, as in warmer's successors).
    So the warmer's own job is ~2x the code, plus an OS. Resources are
    no issue (flash 11 %, RAM 17 %, CPU a few %): the cost is in
    understanding and verifying it.
    **What earns its size** (keep): the guard (one unkillable owner of
    safety: overtemp, current, stuck SSR, sensor trust, dead control;
    warmer.cpp had safety spread through the loop and a dead ADS1115 made
    it reboot into 80 % every 8 s); errors in words; the driver contract;
    the PC tests (bwsim found the missing feed-forward's effect before
    any hardware did); the calibratable NTC table.
    **Where it's more complex than it needs to be:**
    1. **The power decision is a 7-hop chain over 6 jobs:** skintemp ->
       `pid` (gated on /dev/state, reading setpoint, ffpower, 7 tunables)
       -> /dev/pidout -> `select` -> /dev/autopower -> `follow` ->
       /dev/heater -> the guard's cap/set -> the SSR. warmer.cpp: one
       switch statement. State crosses programs through devices
       (`phase` writes `pid`'s integral and prevmeas; `pid` writes
       /dev/pid/bias for `phase`). 59 babywarmer devices in all.
       Candidate: **one `warmer` control program** (phase + pid + the
       feed-forward + the power select, ~250 lines, warmer.cpp's state
       machine) writing /dev/autopower, the tunables staying devices.
       14 jobs -> ~10, ~8 devices fewer, no state passed through files.
    2. **Two owners of "warm-up":** `phase` and the guard both model the
       boost (both use setpoint-3, both consume /dev/setpoint/raised). If
       they ever disagree, the guard judges the wrong phase. With (1),
       the guard could read the state from one place it trusts less but
       checks (or keep its own copy, documented as deliberate).
    3. **Dead weight:** the `safelut` job and /dev/safepower (the guard
       sets the power in safe itself; `select safe=/dev/safepower` is
       overridden); dev/alarmcheck.cpp's name and comment (still about
       the removed prog/alarmcheck and 40/10 C); stale comments in
       `monitor` and `pid`.
    4. **Comments are ~60 % of the app's lines**, much of it history
       ("From picoos @ ...", "Changed 2026-11-24 ..."). History belongs
       in git and TODO; the files should say what and why.
    5. **/fram/boot can rewire the clinical controller.** Good for the
       bench; on a warmer in use, a wrong boot file degrades control (the
       guard keeps it safe, not good). A clinical build could ignore
       /fram/boot, or only on a deliberate unlock.
    6. The on-board NTC generator (Steinhart-Hart, PCHIP: 331 lines) could
       live in `tools/ntclut` only, the board storing a finished table.
       Leon chose the on-board workflow; a candidate only if we simplify.
    **IEC 60601-2-21** (the 2020 edition is current; its text is paid,
    the public preview ends at clause 201.7). Verified from the 2020
    preview and a CB test report (against 2009 + AMD1:2016):
    - 201.7.4.2: **the control temperature in steps of at most 0.2 C.**
      Ours (and warmer.cpp's): 0.5 C. A gap, easy to close.
    - Table 201.101, essential performance: **201.12.1.103 (the
      temperature control/deviation) and a visual and audible alarm**
      (201.15.4.2.1). The thresholds weren't in the readable text.
    - 201.5.3: works in **18-30 C rooms**, air < 0.3 m/s. (Vietnam rooms
      can be warmer.)
    - 201.10.6: on the mattress **<= 60 mW/cm2 total infrared, <= 10
      mW/cm2 near infrared** (760-1400 nm): to measure on our heater.
    - 201.12.1.102: the five test discs within 2 C of the middle one.
    - 201.7.9.2.2: what the instructions for use must say (a list a-n:
      the nurse checks the baby independently, sensor detachment, no
      rectal probe, fever vs hypothermia, trained staff, ...).
    - 201.14: software = PEMS (IEC 60601-1 clause 14): risk management,
      requirements traced to tests. Our tests help; point 5 matters.
    From a warmer designed to it (GE Panda iRes manual; F&P and Draeger
    manuals agree on the 15 min reminder), **not the standard's text**:
    - setpoint 34-37.5 C in 0.1 C steps (ours 30-39 in 0.5);
    - "Baby cold/hot": skin 1 C from the setpoint -> low-priority alarm,
      2 C -> high priority (ours: high at setpoint+2, low at room-2);
    - "Check baby": 100 % for > 12 min in baby mode, or > 25 % for > 12 min
      in manual -> alarm; unanswered 3 more minutes -> **heater off**
      (ours: nothing in manual; 80 % manual can run for ever);
    - probe unplugged / probe fault alarms (ours: out of range -> safe);
    - power failure alarm, battery-backed (ours: none; hardware);
    - system failure: heater off, alarm that can't be silenced;
    - accuracy +-0.3 C at 30-42 C (ours: to measure after calibration).
    **Points 3 and 4 done 2026-11-24:** `/dev/safepower` and the
    `safelut` job gone (the program stays, for a look from the shell);
    in safe, `select` asks for what the guard heats with
    (`safe=/dev/heater`), which keeps the bumpless handover (bwsim showed
    that the job wasn't dead weight after all: without an ask the PID
    restarted from 3.5 %). dev/alarmcheck.cpp merged into dev/alarm.cpp.
    The boot script rewritten as a readable guide. Comments trimmed to
    what and why, the history left to git: the app went from 4219 to 3557
    lines, the code unchanged (bwsim the same to 0.01 C).
    **Point 1 done 2026-11-24 (Leon: option A):** `prog/warmer.cpp`, the
    field warmer's state machine as one program (`warmer >
    /dev/autopower &`): idle, boost, coast, feed-forward + PID, safe,
    the re-boost and the bumpless handover, no state passed through
    files. Its devices in `dev/warmer.cpp` (/dev/state, /dev/autopower,
    the tuning, the integral and feed-forward published). Gone: `phase`,
    `pid`, `fftable`, `safelut` (programs only the warmer used; Leon:
    only `select` and `follow` are generic, they stay), /dev/pidout,
    /dev/ffpower, /dev/pid/{dt,prevmeas,bias}. Jobs 13 -> 10; control +
    safety code 1682 -> 1446 lines. bwsim: every guard and alarm event at
    the same second as before.
    **Point 2 done 2026-11-24:** the guard keeps its own idea of the
    warm-up on purpose (it must not trust /dev/state, a job's), but the
    numbers both use are in one header, `apps/babywarmer/warmup.h`: the
    boost power (80 %, also the guard's cap in auto) and the boost exit
    (3 C). The 2 C raise was already in one place (dev/setpoint.cpp).
    **Point 5 done 2026-11-24 (Leon: option A):** `FRAM_BOOT=0` in
    configs/babywarmer_v1.cmake: at power-up the babywarmer always runs
    its built-in, tested boot script and says so when it ignores a
    /fram/boot; `run /fram/boot` still runs one by hand on the bench.
    Other boards are unchanged. tests/host/bootsim. Consequence: settings
    kept with `remember` in /fram/boot (README) don't apply to the
    warmer; it starts at 35.0 C and manual 10 %, as the field warmer did.
    **Point 6, decided 2026-11-24 (Leon): kept as it is.** The board
    makes its NTC table itself (no PC needed to calibrate, the built-in
    table needs the code anyway, no file transfer exists for a finished
    table). The review is done.
    **Gap (a) done 2026-11-24 (Leon):** the setpoint in **0.1 C** steps
    (`adjust ... 0.1 5`), and **UP/DOWN repeat while held** (drivers/
    buttons.cpp: after 0.5 s, every 0.15 s; 2 C in ~3 s; MANUAL, MUTE,
    START, LAMP never repeat). tests/host/btntest.
    **Gap (b) done 2026-11-24 (Leon, as the GE Panda):** manual mode's
    check timer in the guard: above 25 % for 12 min -> /dev/alarm/check
    ("check the baby, press MUTE", buzzer); unanswered 3 more min ->
    heater off until MUTE; MUTE answers and restarts the timer (the
    guard counts presses, drivers/buttons.h button_presses[], without
    taking them from the `alarm` job); 25 % or less, or auto, stop it.
    bwsim 110:00-135:00.
    **Gap (c) done 2026-11-24 (Leon):** the deviation from the setpoint
    in the guard: auto with a trusted reading, 1 C off -> "warn" (LOW or
    HIGH LED, TFT), 2 C off -> "on" (the buzzer too), 0.2 C hysteresis;
    LOW quiet during a warm-up (until the skin first comes within 1 C)
    and for 10 min after a setpoint change; manual: HIGH above 39 C only.
    The alarm files now have three levels: off, warn: <why>, on: <why>.
    Found on the way, fixed: the guard judged drops during the coast
    after a boost (0 % on purpose); the field warmer only did in the PID
    phase. Now it waits WARMUP_COAST_S (warmup.h). bwsim: a lamp at 22:00
    (HIGH), a draught at 44:00 (LOW). Known model limit, documented in
    bwsim: no mattress storing heat, so the skin falls during the coast
    and the guard calls safe at 93:07; the April field logs show the
    real skin rising through the coast (33.0 -> 33.9 C in 30 s). A
    two-node model (heater -> mattress -> skin) would fix the model.
    **Done 2026-11-24:** bwsim's heat model fitted to the field log
    ../warmer-5apr/warmerlog7.txt (32 minutes: warm-up, coast, PID):
    power -> three 60 s lags -> skin, 0.0405 C/s at 100 %, loss to the
    room over 600 s, rms 0.37 C (one stage: 0.66, two: 0.46). The heat
    flows only with the relay on and the element whole. The false safe
    after the coast is gone. Caveats: the April 1 logs (warmerlog-2/3)
    show a plant 3-4x faster (the skin +4 C in 30-60 s; their room sensor
    read 25.0 throughout, unconnected?), so the sensor sat on something
    else then; the model is one plausible baby. And it shows the PID slow
    after a large step: its part stops at +25 %, the skin sags 1.5-2 C for
    ~10 min, as warmerlog7 itself does (35.8 -> 33.3 C at 540-1200 s,
    before the feed-forward was raised): a point for the hardware test.
    **Gap (d) done 2026-11-24 (Leon):** the setpoint 34.0-37.5 C (was
    30-39); above 37.5, up to 39.0, only on purpose: hold UP 3 s at 37.5
    (dev/setpoint.cpp counts writes past the limit, the buttons repeat),
    or `echo on > /dev/setpoint/high`; the small display blinks meanwhile
    (/dev/seg7small/blink). Default stays 35.0 (the field warmer's).
    LOW is also quiet during the coast now. tests/host/sptest.
    **Gaps, in order (to discuss):** (a) setpoint steps 0.1 or 0.2 C;
    (b) a manual-mode check timer; (c) deviation alarms relative to the
    setpoint (+-1 / +-2 C); (d) the setpoint range (34-37.5, more only on
    purpose?); (e) a power-fail alarm (hardware); (f) measure irradiance
    and uniformity on the heater; (g) the instructions-for-use list.
    The standard itself is needed for (b)-(d)'s exact numbers.
    **Gap (g) drafted 2026-11-24:** `apps/babywarmer/IFU.md`, the
    instructions for use in English: the warnings a)-n), the controls,
    the sensor, auto and manual, every alarm with what to do, a map from
    each IEC item to its section. TODO there: the heater-mattress
    distance, loads, the applied part type, accuracy, irradiance (f),
    cleaning, and a clinician's review of the sensor placement. Found
    while writing it: after a power cut the warmer starts in manual at
    10 % with the setpoint 35.0, so auto mode is lost silently: a reason
    for (e), or for remembering the mode in FRAM (to discuss).
    **Done 2026-11-24 (Leon):** the hardware already covers (e)'s
    alarm: during a cut the RP2040 is dead and the buzzer sounds from a
    supercapacitor until it's empty. The cold boot now carries on:
    `apps/babywarmer/dev/resume.cpp`, a kernel task, saves the mode, the
    setpoint and the manual % to `/fram/resume` on a change and the RTC
    time every minute; at boot it restores them when the power was off
    less than 10 minutes (longer: maybe another baby: the defaults). A
    setpoint above 37.5 comes back as 37.5; while the guard says none
    (its own manual) the nurse's mode stays saved. No notice beyond the
    supercap buzzer (Leon). Anything uncertain (no file, garbled, the RTC
    lost its time or doesn't answer, the clock gone back) means the
    defaults, the reason in `/dev/resume`. tests/host/resumetest.
    **Done 2026-11-24 (Leon):** a faulty room sensor in auto is a "warn"
    (CHK, no buzzer; was the buzzer without any hint): the skin control
    and its alarms go on, it's a repair job. CHK (ledwire, tftwire) now
    means any sensor alarm, /dev/alarm/sensor not off; the big digits
    still blink only for an untrusted skin reading.
    **First warm-up on the board, 2026-11-26 (Leon):** setpoint 37.0,
    boost 80 %, ~25 min to 37.0, then an **overshoot to 38.5** before it
    came down. Changed (Leon): the setpoint minimum 30.0 (was 34.0); auto
    up to 100 % (/dev/pid/outmax 100, the guard's cap in auto 100; manual
    stays at most 80 %; boost stays 80 % until a logged warm-up, Leon); the skin 1 C off the setpoint
    beeps every 5 s (`alarm -w`), 2 C off the continuous buzzer (was: the
    LED only at 1 C); power-up in auto, as the field warmer (was manual:
    inherited from picoos, no reason found); the guard waits up to 3 s
    for the first readings at boot (the lamp test blocks: auto at
    power-up mustn't look like "no sensors"). tests/host/alarmtest.
    **Open:** the overshoot (and boost 80 or 100 %). The field warmer's
    own note says 100 % overshot, which is why it boosted at 80; at 100 %
    it will be worse unless the boost ends earlier (exit at setpoint - 3 C, then 45 s
    coast). To decide from a logged warm-up (Claude logging the serial
    port, `watch 1000 monitor`). Also: the PID's part is still capped at
    +25 % over the feed-forward, so outside the boost auto reaches ~55 %
    at most, not 100.
    **Logged warm-up and sensor-off test, 2026-11-26** (Claude logging
    the USB serial port; plan2040-logs/): the warm-up slow (24 min: the
    feed-forward table 30 % where 47.5 % was needed, the integral made up
    18 % at ~1.2 %/min), no overshoot; the sensor off: safe in 16 s, but
    safe's 38 % held the skin 2.7 C under the setpoint, so it never
    recovered (needed within 2 C). Changed (Leon): `feedforward.h`, FF_K
    3.7 % per C of (setpoint - room), replaces fftable and safelut; safe
    90 % of it (at most 55 %), recovery within 3 C; safe beeps (sensor
    "warn"), none continuous ("on"); `/dev/alarm/room` for the room
    sensor (silent, CHK); any raise with the skin > 3 C below boosts
    (RAISE_C 0.1); the "stays low" check waits until the setpoint has
    settled (6 s); PID max +50 %. bwsim's model re-fitted to the log
    (3 lags of 51 s, G 0.0775, loss 347 s: rms 0.18 C, steady 3.72 %/C).
    **Open:** PID tuning (Kp 3, Ti 200 s are slow for this plant: a draught
    x1.8 in bwsim drops the skin 3 C in 4 min and ends in a false safe);
    to tune on the board with a fan, logged. And boost 80 or 100 %.
    **Second warm-up and sensor-off, 2026-11-26** (logged): 37.0 at 10:19
    (was 23:42), peak +0.7, a slow wave to 36.6; K ≈ 3.8 from the steady
    end. A 14 s LOW blip as the skin passed 36.0 (fixed: reached within
    0.8 C). Sensor off: safe in 13 s at 41 %; recovered at 34.6, but then
    LOW screamed and the PID crept from the safe power. Changed (Leon):
    recovery = a new warm-up (guard: start_warmup; warmer: PID from the
    feed-forward, integral 0, or boost if > 3 C below); small display
    shows the setpoint in safe. **Next to discuss:** the integral seed
    after the coast (+3 % -> 0: less overshoot), K 3.7 -> 3.8, then the
    PID tuning with a fan.
    **Third warm-up and sensor-off, 2026-11-26** (logged): the cold bed
    took 18:35 to 37.0 (4.3 %/C needed early), peak 37.4, no LOW blip;
    recovery from safe clean (no LOW, PID from 49.8 %) but +0.9 C
    overshoot. Compared on a model of warmer.cpp on the fitted plant
    (scratch study, reproduces the board's peaks within 0.1-0.3 C):
    integral only within 1 C of the setpoint wins (recovery peak 37.8 ->
    37.2, step 37.7 -> 37.2, after a draught 39.2 -> 37.2; ~2 min slower);
    a longer derivative barely helps; starting at the feed-forward is
    slow. Done (Leon: change little): `/dev/pid/band`, 1.0 C. Later: the
    +3 % integral start after the coast (warm bed peak 37.5 -> 37.2 at 0,
    cold bed 3 min slower).
    **The TFT face (Leon, 2026-11-26):** it showed the alarms (yellow
    whenever LOW was kept quiet, also in safe), now how warm the baby is:
    the skin vs the setpoint, 1 C either way (tftwire -> /dev/tft/face);
    unchanged while the reading isn't trusted (the display code has no
    "no face"). bwsim's status lines show it.
    **Warm-up 4 and sensor-off 4, 2026-11-26 evening** (logged): warm-up
    overshoot +1.3 C (a 23.3 C room, this load 3.57 %/C where run 3 needed
    4.3: the setup varies +-15 % run to run; the PID started at 54.5 %
    while the boost's stored heat still came out). Recovery from safe:
    no overshoot with the band (37.0, was 37.9), 11 min to 37.0. Changed
    (Leon): COAST_SEED 3 -> 0. On the model a later boost exit or a
    longer coast made it worse, not better.
    **Warm-up 5 and sensor-off 5, 2026-11-27** (logged): COAST_SEED 0 from a
    cold bed: peak 37.0, no overshoot, within 0.3 C from 15:00. The
    recovery stalled 6 min at 36.0 (the band's edge: P alone 3 % short).
    **Open, hardware first:** the room NTC sits in the metal pole under the
    heater head and reads 1-2 C high while the warmer runs (every run,
    also late evening), so the feed-forward and the safe power are ~7 % low.
    Check with a thermometer, then move the NTC out of the pole and re-fit
    K (probably ~3.5 against the real room). No software correction
    (guesswork per pole and room).
    **Done 2026-11-27 (Leon):** the room NTC moved behind the pole, away
    from it: the reading now stays flat while heating. K re-fitted: 3.5
    (48 % at 37.3 C in 23.4 C; the first warm-up against the real room
    gives 3.5 too). The no-rise message says "fell" for a negative change.
    **Warm-up 6, 2026-11-27** (logged, K 3.5, the NTC moved): peak 37.0, no
    alarms, within 0.3 C from 16:21, the room reading +0.4 C in 22 min.
    The warm-up is done for now (Leon: "pretty good"). Later: re-fit
    bwsim's model to this clean log; PID tuning with a fan; boost 80/100 %.
    **The sensor in a corner, 2026-11-27** (logged): the corner reads ~4 C
    below the centre; the guard went to safe after 1:45 (stays > 3 C below),
    after 2 min of LOW and the PID at up to 58 %. Back in the centre:
    recovered, 37.0 15:30 later, peak 37.4. A sensor only 1-2 C off isn't
    caught (a limit for the IFU, not for software). The slow last degree
    and the small overshoot after a recovery: the PID tuning (Ti 200 s).
    **Firmware safety net (discussed 2026-12-01, Leon: after the board
    tests).** There is: the hardware watchdog (~8.4 s, fed only by the
    main loop: a hang or a CPU fault resets the chip; it starts with all
    outputs off and the resume carries on); jobs can't crash on their own
    (an error marks them failing and they retry; a hang stops everything,
    the watchdog then); the guard, a kernel task, owns the relay, the
    current check and the alarms, and goes to safe when nothing writes
    /dev/heater for 10 s. Gaps, to do:
    1. Count watchdog resets (the RP2040's watchdog scratch registers
       survive a reset): after 3 within 5 minutes the heater stays off and
       the buzzer sounds continuously ("firmware fault, use another
       warmer") instead of restarting silently. (The power-on beep, done
       2026-12-01, already makes a reboot loop audible: a beep every ~12 s.)
    2. A "warmer alive" check in the guard: warmer failing while follow
       keeps writing its last power isn't caught today (the skin drifts at
       a fixed power; LOW/HIGH and the +3 C relay catch the extremes).
       The guard should also see warmer update /dev/state every second;
       10 s without: safe.
    Also to ask on the hardware side: does the heater have its own thermal
    cut-out (a thermal fuse or bimetal thermostat), independent of the
    electronics?
    3. **An overseer that doesn't rely on the watchdog alone (Leon,
       2026-12-02).** The watchdog only catches a stopped main loop; a
       loop that keeps running but does the wrong thing (the guard task
       not called any more, a corrupted state, the heater left on) isn't
       caught. Idea to discuss: core 1, unused today, runs a small
       independent supervisor, sharing nothing with the scheduler but a
       heartbeat. It checks once a second that the guard has run (a
       counter it increments), and reads the hardware itself: the skin
       ADC value, the relay and SSR pins. On a stopped guard (a few
       seconds), or an absolute skin limit in auto (e.g. 39-40 C), it
       drops the relay itself and sounds the buzzer, whatever core 0
       does. Kept minimal (no fs, no jobs), so it can be read and trusted
       on one screen. Plus the hardware question above: a thermal cut-out
       on the heater is the last net if both cores fail.
    4. **The RTC after a long time unused (Leon, 2026-12-02).** The PCF8563
       runs on a supercapacitor, which empties far sooner than a lithium
       cell: after about a month without power the RTC loses its time (VL
       set; the oscillator may need a kick). The warmer must then still run
       normally. Today: /dev/rtc reports VL, and the resume takes the
       defaults ("the RTC lost its time"), which is fine. To do:
       - at boot, if VL is set (or the time is out of range), set the RTC
         to a fixed start time (e.g. 2026-01-01 00:00), which clears VL
         and restarts it, and say so once on the console ("rtc: had lost
         its time, restarted at 2026-01-01; set it: echo ... > /dev/rtc").
         A wrong date matters little; a running clock matters (the
         resume's minutes off, the no-re-boost rule, cron, the hours).
       - the no-re-boost rule must not depend on a valid clock: when the
         resume can't tell how long the power was off (no valid time),
         it should assume "just now" for the blind heat (safe at once,
         no boost), not forget it. Today an unknown time means the
         defaults, i.e. a new boost: the protection is lost exactly when
         the RTC is empty.
       **Done 2026-12-02:** both (dev/rtc.cpp restarts a lost clock at
       2026-01-01; dev/resume.cpp counts the blind heat as just now when
       the time off is unknown). drvtest, resumetest.
- **An info screen on the TFT (Leon, 2026-12-02, to do):** pressing two
  buttons at the same time (which two: still to choose, e.g. MUTE +
  START, or UP + DOWN, something not pressed together by accident)
  switches the TFT to text mode with the machine's facts: the power-on
  hours (`/dev/hours`), the firmware version (`/dev/version`), and maybe
  the RTC's time, the NTC table in use (`/dev/ntc/status`), the
  feed-forward K, the last guard reason, the setpoint range. Back to the
  warmer screen by itself after some seconds, or with the next press.
  Much of it exists: text mode (`/dev/tft/mode`, `seek`, `text`), the
  `tftmon` script (a status screen through `label`), and the buttons'
  `button_down()` (tftwire's long press). To decide: which buttons, what
  to show, how it ends; and that the warmer keeps controlling and
  alarming meanwhile (the alarms must still be seen: back to the warmer
  screen at once on an alarm?).
- **3f** the TFT: `drivers/st7735`, `apps/babywarmer/tft`, `/dev/tft`,
  tftwire, tftmon. **Built 2026-11-23**, board test pending. **Decided
  2026-11-23:** the whole `st7735` repo copy stays together, unmodified,
  in `apps/babywarmer/tft/` (from `../st7735/input` @ 4940778, identical
  to picoos's `tft/`), so re-syncing is a plain copy; the chip driver
  moves to `drivers/` when a second user comes (the 4" ST7796S, a
  `/dev/cons` on the screen). `dev/tft.cpp` checks at compile time that
  `st7735.h`'s pins are the board's. `tftwire &` back in the boot script;
  `tftmon` is a built-in script file. With everything: ~200 KB flash,
  ~33 KB RAM, 64 devices, 25 tasks.
- **3g** `/dev/eeprom`, `/dev/lut` and the calibration workflow.

**Later, a name for the Pico W build?** (Leon, 2026-11-21): maybe
**plan2040w**, since the wifi build is so different (cyw43 driver,
lwIP, other SDK libraries and options). Note: the Pico W's CPU is the
same RP2040; the wifi is a separate chip (CYW43439) on SPI. The Pico 2 W
is the one with another CPU (RP2350: that would be plan2350w).

**Decided 2026-11-20:** one source tree instead of three diverging copies
(`../picoos` babywarmer, `../picogateway` on a Pico W, this repo). Layers:
`kernel/` + shell (same for all), generic `dev/` `prog/` `fs/`, `drivers/`
(chips), `boards/<board>/` (pin maps), `apps/<app>/` (babywarmer: heater,
PID, phases, alarms, TFT; gateway: LoRa, wifi, ThingSpeak, OLED), and
`configs/<name>.cmake`, one per firmware, Plan 9 kernel-config style.
Compile time, not detected at start-up (pins can't be probed safely; the
Pico W's wifi needs other SDK libraries). Order: (1) restructure this
repo, the `cpu_rp2040` firmware unchanged, `bringup` per board; (2) move
into the existing `picoos` repo as its next major version, both
histories kept (show the git steps first); (3) the babywarmer app,
first on the old babywarmer board as `babywarmer_v1`, with FRAM + RTC
added by wire on its ADS1115 bus (GPIO12/13: ADS1115 0x48, FRAM 0x50,
RTC 0x51; GPIO14/15 aren't routed there); (4) the gateway app later. (Update 2026-11-21: step 2 became the new
repo itself; for step 3 the cpu_rp2040 board is wired into the old
babywarmer PCB as its CPU instead, see "The babywarmer_v1 hardware hack"
above; step 4 postponed.)
Old boards without FRAM: supported as reduced configs.

**I2C buses and chips in the config** (2026-11-21): the config describes
buses and the chips on them, so any chip can sit on any bus at any
address without code changes; drivers take their bus + address from it
instead of the global `BOARD_I2C`:

```cmake
set(PLAN2040_I2C   "local  i2c1 14 15 400000"      # name controller SDA SCL speed
                   "header i2c0 12 13 400000")
set(PLAN2040_CHIPS "fm24cl64 local  0x50"          # driver bus address [options]
                   "pcf8563  local  0x51"
                   "ads1115  header 0x48"
                   "24c256   header 0x52 size=32768 page=64")
```

**EEPROM with the NTC lookup table** (2026-11-21): a 24C256 (32 KB) or
24C512 (64 KB) holding a table from ADS1115 code to temperature, on a
future **ADC module** (ADS1115 + EEPROM on one small PCB), so the
calibration travels with the sensor electronics and no firmware change
is ever needed for a new sensor or module (unlike `ntc_lut.h` in the
old picoos, edited and rebuilt when the NTC was swapped, 2026-08-30).
- Addresses: 0x50 is the FRAM and 0x51 the RTC (fixed), so strap the
  EEPROM to **0x52** or higher (A2 A1 A0 = 010).
- Single-ended ADS1115 codes are 0..32767: one 2-byte temperature per
  code is exactly 64 KB (24C512, full table); the 24C256 holds every
  second code, linearly interpolated (2 ADC steps = ~0.25 mV, far below
  what the NTC resolves). The table carries its own header (magic,
  step, units) so either chip works.
- Written once (EEPROMs wear, ~1M writes, ~5 ms per page: 64 bytes on
  the 24C256, 128 on the 24C512), read often. Generated on the PC,
  loaded once over USB.
- In picoos: a raw `/dev/eeprom` (hexdump-able, like `/dev/fram`; writing
  guarded), and the temperature device (e.g. `/dev/skintemp`) reads the
  ADC and looks the value up in it.
- Flash would also fit (today ~101 KB + babywarmer/TFT ~100 KB + a 64 KB
  table = ~13 % of 2 MB), but the EEPROM-on-the-module design is better;
  a table in flash stays a possible fallback for boards without one.

- **Reading** (2026-11-21): one I2C address covers the whole chip (2-byte
  memory address, as with the FRAM). Pages only limit *writes*; a read can
  start anywhere and be any length, so one ADC conversion = one 4-byte
  read (the two neighbouring entries, for interpolation), ~0.2 ms at
  400 kHz. Single-ended ADS1115 codes are already 15 bits; with the
  24C256's every-second-code table, interpolation still uses all 15.

**Building and writing the table: needs software + a calibration
procedure** (2026-11-21). The measuring is manual: the NTC (in its real
housing) next to a reference thermometer, in an ice bath, then warmer
water, recording pairs of *(ADC code, reference temperature)*. Leon's
first idea: a point every 0.5 °C from 0.0 to 50.0 °C, with the
temperatures in between interpolated. Notes for when it's built:
- **On the board itself, picoos style**, so no PC tool is needed to read
  the ADC: e.g. `ntccal` shows the live, averaged ADC code (say 64
  samples, and "stable" once it stops drifting); you type the reference
  temperature and it appends the point to a file (`/fram/ntc.pts`, plain
  text, one `code temp` pair per line, editable with `cat >`). Then
  `mklut` builds the table from the points and writes it to the EEPROM
  page by page (64 or 128 bytes, waiting out each ~5 ms write), and
  reads it back to verify.
- **Fewer points can be enough.** An NTC follows a known smooth curve
  (Steinhart-Hart / Beta). If the divider's fixed resistor and reference
  voltage are known, ~3-5 good points (ice bath 0 °C, room, ~37 °C,
  ~50 °C) give a better curve than 101 hand readings (it averages out
  reading errors). If they're not known (as in 2026-08), interpolate
  smoothly and monotonically through all the measured points instead.
  `mklut` could do both; worth comparing on real data.
- **Decided 2026-11-21: a few points by hand + a calculated curve**
  (Steinhart-Hart), not 101 hand readings.
- **Decided 2026-11-21, the workflow: FRAM as the scratch book, the EEPROM
  as the final record.** The full table (32-64 KB) can't be a FRAM file
  (files are at most 1 KB), but the points can, and a device can turn
  points into a table when they're copied into it:
  ```
  cat > /fram/ntc.pts          # a few points by hand, "code temp" per line
  cp /fram/ntc.pts /dev/lut    # fit the curve, write table + points to the EEPROM, verify
  cat /dev/lut                 # what the module carries: points + curve, as text
  cp /dev/lut /fram/ntc.pts    # and back out, to adjust and write again
  ```
  Writing text to `/dev/lut` makes it act (Plan 9 style); reading gives
  the stored points and coefficients from the EEPROM header, so a module
  always carries its own calibration, readable and round-trippable.
  (So rather than a separate `mklut` program, it's the device's write.)
- Writing a whole table is 512 page writes x ~5 ms = ~3 s of busy
  system: fine on the bench, not while a heater runs. Either "bench
  only", or let the write continue in small steps across ticks.
- Outside the measured range (below the first / above the last point):
  clamp, or mark "out of range" in the table, rather than extrapolate.
- The table header records the calibration: date, number of points,
  range, method, step, so `hexdump /dev/eeprom` (or a small `lutinfo`)
  shows what a module carries.

**The NTC circuit as it is (Leon, 2026-11-24)**, on the babywarmer PCB:
a Wheatstone bridge per sensor, both on a separate AMS1117-3V3 LDO that
powers only the bridges and the ADS1115. Skin: reference leg 3V3 - 47k -
**AIN1** - 10k - GND; NTC leg 3V3 - 47k - **AIN0** - NTC - GND; each centre
through 4k7 to the ADS1115. Room: the same on AIN3 (reference) / AIN2
(NTC). Filtering: 2.2 uF across the NTC, 100 nF AIN0-AIN1, 100 nF
AIN0-3V3, 100 nF AIN1-GND. Both NTCs MF58 10k@25 C, B = 3950 (the
substitute of 2026-08 that messed up `ntc_lut.h` was not an MF58).
What it gives (AIN0 - AIN1, the ADS1115 at +-1.024 V, 31.25 uV a code):
| T | R_NTC | AIN0-AIN1 | code |
|---|---|---|---|
| 0 C | 33.6 k | +0.797 V | +25 500 |
| 10 C | 19.9 k | +0.403 V | +12 900 |
| 25 C | 10.0 k | 0 | 0 |
| 37 C | 6.0 k | -0.206 V | -6 600 |
| 50 C | 3.6 k | -0.345 V | -11 025 |
About 14 mV/K near 37 C: **1 code = ~0.002 C**. (picoos's `ntc.cpp`
comment "0V -> 50degC" is wrong: 0 V is 25 C; its table starts at code
-11025 = 50 C, which matches this circuit.)

**3g, decided 2026-11-24 (Leon):**
- **Still open: calculate or look up.** The LUT's strength (Leon): simple,
  and agnostic to circuit and sensor type. So the format keeps both open:
- **The table: the full 16-bit range, one entry per 32 codes**: 2048
  entries x 2 bytes = **4 KB** (~0.07 C per step here, linear in between;
  as `ntc_lut.h`'s step). Entries in 0.01 C; a marker for "not calibrated
  here", so a reading outside the calibrated range fails with a reason
  (`outside the calibrated range (open or shorted?)`) and the guard goes
  to safe. Plus a header: magic, version, step, date, the measured
  points, an optional bridge description, fitted coefficients, a
  checksum: whatever "calculate" would need later is already on the
  module.
- **One table for both NTCs** (same sensor, same bridge): **`/dev/ntc/lut`**
  (write the points: it builds and writes the table; read: the
  calibration as text). `/dev/skintemp`, `/dev/ambient` stay.
- **The EEPROM is the table's home.** A built-in table in flash,
  generated from this circuit and the MF58 datasheet (bridge formula +
  B = 3950), replaces the messed-up `ntc_lut.h` as the fallback while the
  EEPROM has no valid table (said once on the console). **Decided
  (Leon): use the flash fallback, and build the EEPROM side fully now**:
  the driver and the writing tools (`/dev/ntc/lut`, the points file, the
  generator), ready for the calibration later.
- **Built 2026-11-24**, board test pending: `tools/ntclut` (the PC checker) and `apps/babywarmer/ntclut.{h,cpp}`
  (the format, the parser, the generator: Steinhart-Hart through the
  bridge, the Beta curve, or Fritsch-Carlson interpolation; the lookup),
  `dev/ntc.cpp` (`/dev/ntc/lut`, `status`, `skin`, `room`; the table in
  RAM, from the EEPROM or built-in at boot; writing and verifying in the
  background, header invalid first and valid last), `drivers/at24c`
  non-blocking (`eeprom_page_start()`, `eeprom_ready()`). picoos's
  `ntc.cpp`/`ntc_lut.h` are gone (the built-in table replaces them, made
  from the bridge and the MF58 curve: +-0.005 C against the physics).
  RAM +13 KB (the table in use, a pending one, their texts). PC tests:
  `luttest`, `eetest` (and `adctest` now reads correct temperatures:
  code 0 = 25.0 C). Still open: calculate-or-lookup (the format keeps
  both; the coefficients are in the stored text).
- The generator: with a `bridge ...` line in the points file, code ->
  resistance and a Steinhart-Hart fit through the points (3-5 points
  enough); without it, a smooth monotonic interpolation through the
  points (agnostic, needs more points).

**The ADC module, next revision: ratiometric (Leon, 2026-11-24: later).**
Today's bridge isn't ratiometric: it runs on the AMS1117 (initial
accuracy ~+-1-2 %, plus drift with temperature and load), but the ADS1115
measures against its own internal reference, so every change of the 3V3
shows in the reading: **~0.14 C per 1 %** near 37 C. Options, to check
against datasheets before buying:
- **Ratiometric (recommended):** use the bridge supply as the ADC's
  reference, so supply changes affect bridge and reference alike and
  cancel; even the AMS1117 is good enough then. The ADS1115 has no
  reference input; TI's **ADS1219** (24-bit, I2C, 4 inputs = 2
  differential pairs, external REFP/REFN) does, as far as known: same
  header bus, a similar driver (start / ready / result).
- A precision reference (REF30xx, MCP1501 class) for the bridge: a stable
  excitation, but the ADC's own internal reference still drifts on its
  own: two errors that add. Second choice.
- Either way: **0.1 %, 25 ppm/C resistors** for the 47k/10k (the reference
  leg sets the zero point); the NTC's self-heating is no issue (~60 uA,
  ~20 uW). The 4k7 series resistors plus the ADC's finite input
  impedance give a small fixed error (~1 %): a calibration on the real
  circuit absorbs it (another reason for measured points over a formula).
- On the module: the 24C512 with the table (0x52), so the calibration
  travels with the bridge and its supply.

**The NTC, 2026-12-14 (Leon): where it stands, what's next.**
- **Today:** the board still runs the built-in table (`cat /dev/ntc/status`:
  `in use: the built-in table (no valid table in the EEPROM)`): the bridge
  and the MF58 B3950 curve, valid -5..60 C. Against an analog thermometer
  almost the same over 24..39 C; a warmed skin sensor reads up to 60 C, an
  ice bath below 0 C. Nothing written to the EEPROM yet. Good enough for
  now; to improve later: 0..50 C properly calibrated.
- **First, measure the supply (not done: the PCB is deep in the box).**
  Log the bridge supply during a warm-up (the case warms, the heater loads
  the 3V3): the reference leg is a fixed divider of it, so **AIN1 to GND
  single-ended** (`ADS1115_MUX_SINGLE_1`, ~0.579 V = 3.3 x 10/57, inside
  the +-1.024 V range) gives the supply as the ADS1115 sees it; AIN3 for
  the room bridge. If it moves less than ~0.1 %, ratiometric hardly
  matters (0.1 % = ~0.015 C at 37 C).
- **If it moves: ratiometric in firmware, no new hardware.** Measure AIN1
  (and AIN3) single-ended now and then (once a second is plenty, the
  supply moves slowly) next to the differential AIN0-AIN1: both against
  the same internal reference, so the ratio NTC-leg / supply follows and
  the supply's and the ADS1115's own reference drift both cancel. The
  ADS1219 module above only if this isn't enough.
- **The connector changes the calibration:** probes get swapped, but an
  EEPROM table calibrates the board + probe pair (two MF58s differ by
  ~+-0.3 C at 37 C: +-1 % R25, +-1 % B). Better split it: **the board**
  with 0.1 % resistors in place of the probe (33.6k, 10k, 6.0k, 3.6k for
  0, 25, 37, 50 C; quick, repeatable, no water bath; per channel, so skin
  and room could get their own tables); **the probe** by its datasheet
  curve, or interchangeable clinical probes (YSI 400 type, ~+-0.1 C). The
  water bath (ice water, 25, 37, 45, 50 C) then only checks the chain.
- **Done 2026-12-14: the minus sign.** `/dev/seg7big` skipped the `-`,
  so -2.5 C (Leon's ice bath) showed as 2.5: a wrong number. Now the
  minus is a digit (segment g alone); -0.1..-5.0 fits the 3 digits (the
  table ends at -5, below that SEn).

**Name: decided 2026-11-21: plan2040.** The repo is
github.com/leonhiem/plan2040; development continues there.

#### Original notes

picoos grows by many small commands; a project shouldn't have to carry
all of them.

- Plan 9 did exactly this: a kernel configuration file listing which
  devices and parts go into a kernel. picoos could have one list, e.g.
  in `CMakeLists.txt` or a `picoos.conf`, naming the devices and
  programs to build; registration in `picoos.cpp` generated from the
  same list, so adding a program stays a one-line change.
- Measure before cutting: most programs are a few hundred bytes of
  flash, which won't matter with 2 MB (see the README's resources
  section: 4 % used). The real RAM costs are elsewhere: the 20 job slots
  (5.2 KB, was 13 KB), the pipe/script buffers, the FRAM filesystem's caches. Making
  those sizes configurable (`MAX_JOBS`, `STAGE_BUF`, ...) would save
  more than leaving out `grep`.
- Whole features worth a switch: the FRAM filesystem, cron, the TFT,
  `bringup`-style tests.
- Real numbers to design it around are in the README ("If space ever gets
  tight"): job slots 5.2 KB RAM (was 13 KB), pipe buffers 6 KB RAM, hexdump 1.5 KB
  flash, /dev/mem + /dev/fram + fs_pread under 1 KB flash together.

### 4. Hour counter (power-fail safe) — built 2026-11-15

Built as `/dev/hours` (counter 0, power-on hours) in the FRAM's system
area, see the README's "Hour counter". Decided 2026-11-15: `mkfs` never
erases it; system area 256 bytes = 7 counters; first version counts
power-on hours only (heater hours etc. later, in the spare slots).
Original notes:

#### (original idea)

An operating-hours counter, like a car's odometer: babywarmer needs one
(service intervals, warranty), and so will other systems. It must never
go corrupt, never go backwards, and survive anything: power cuts at any
moment, firmware updates, and `mkfs /fram`.

Why counters go corrupt elsewhere, and what that means here:

- **Wear.** Many counters live in EEPROM or flash, rated ~100k–1M writes
  per cell. Saving every minute wears out a cell within a few years; then
  the value goes bad. **The FRAM doesn't have this problem**: ~10^14
  writes, so saving every minute for thousands of years is fine. No
  wear-leveling needed.
- **Torn writes.** A power cut halfway through writing a multi-byte
  value leaves half old, half new bytes: a random number. This one
  *does* apply to FRAM (it writes byte by byte as the I2C transfer
  arrives). The classic fix:
  - Keep **two copies** (A and B), each a record of
    `{sequence number, minutes, CRC}`.
  - Write them **alternately**: A, then B, then A, ...
  - At power-up, check both CRCs and take the valid record with the
    highest sequence number.
  - A cut can only tear the copy being written; the other copy is intact
    and at most one step older. Worst case: one minute lost, never a
    corrupt or reset counter.
- **Formatting.** If the counter were a file, `mkfs /fram` would erase
  it. So it should live in a small **reserved area of the FRAM outside
  the filesystem** (e.g. the last block), which `mkfs` never touches.
  That takes one block from the filesystem: a format change, so best
  decided before there are files worth keeping. (A `/fram` file would
  otherwise be safe against power cuts: the filesystem's write order
  already guarantees old-or-new.)

Further thoughts:

- **Count with the RP2040's own timer, not the RTC.** Setting the clock,
  or a flat RTC backup, must not change operating hours.
- **Resolution:** minutes in a 32-bit number covers ~8000 years. Saved
  once a minute, a power cut loses at most the minute in progress.
- **As files:** e.g. a read-only `/dev/hours` showing `1234.5`, or
  `1234:30` (hours:minutes). Setting it (a replaced board taking over
  the old counter, or a factory reset) should be deliberate and hard to
  do by accident: a separate `/dev/hours/ctl` taking `set 1234`, in
  Plan 9 style, rather than a writable `/dev/hours`.
- **More than one counter?** Board powered on vs. heater actually
  heating are different numbers for babywarmer. A counter could be gated
  by a device ("count while `/dev/heater` > 0"), the same gate idea as
  `follow`. Possibly a few counters: `/dev/hours/power`,
  `/dev/hours/heater`.
- **Proving it:** the same PC test as the filesystem (cut power at every
  write, check the value after remount), and on the board a script or
  relay that cuts power hundreds of times, then checks the counter only
  ever went up.

## Wishlist

### 5. A bigger display: 4" ST7796S, 320×480 — done

The babywarmer drives the 4" ST7796 (480×320 landscape, `-DBABYWARMER_TFT=st7796`,
the default; README, "/dev/tft"). Still open from the plan of 2026-11-14:
- **Touch** (the module's XPT2046, on SPI): not connected yet (its chip
  select tied to 3.3 V); needs calibration (three points, kept in `/fram`).
- **A keyboard for the console**, an external one; Leon's order of
  preference (2026-11-14): 1. a USB keyboard through a converter chip,
  2. anything that sends keys over a UART, 3. PS/2, 4. (last) USB on a
  PIO-driven port (it would take a core). The full notes: git history
  of this file (before 2026-12-10).

### 6. picoos ideas on the CDP1802 (2026-11-21, future, a separate project)

Leon's CDP1802 CPU in VHDL should get the ideas of picoos: devices as
files (open/read/write, no ioctl), a cooperative scheduler of small
resumable tasks, a shell with pipes/redirects, small programs, scripts
as files. A separate project and discussion; noted here for the one
consequence for *this* code:
- **No rewrite to C** (decided 2026-11-21). The 1802 needs the ideas
  more than this exact code (its drivers and memory handling would be
  new anyway), and its known C compiler (the LCC port, lcc1802) has no
  C++.
- **Guideline instead: keep `kernel/`, `shell.cpp` and `jobs.cpp` in a
  plain C++ subset**: no heap, no exceptions, no STL, no templates, no
  RTTI. Almost true today (two small lambdas, in the parser and in
  `fsck`, would be quick to turn into functions). Then the core can be
  carried to a C compiler later without a rewrite.
- **Size:** the 1802's 64 KB is the whole machine (like a PDP-11
  process). Today's picoos (~100 KB code, ~39 KB RAM incl. 8 KB pipe
  buffers) won't fit as is; a core config with small buffers would
  (another reason for idea 3's configurable sizes).
- **Later topic: memory beyond 64 KB**, banked memory and locking (an
  expansion register in the FPGA switching which RAM bank appears in
  part of the address space), as many 8-bit machines grew.
- Perspective: Unix grew up on PDP-11s (64 KB per process, < 1 MIPS)
  and Plan 9 on early-1990s 386/486/MIPS machines; the RP2040 is faster
  than most of them. "Small" is relative.

### 7. An array of CPUs: one large computer from many small ones (2026-11-21, future)

Leon's idea (and long dream): since every small CPU has a memory limit
(the CDP1802's 64 KB; the RP2040 has no memory bus to expand), build an
**array of CPUs**, each working with its own memory block, plus one
extra CPU (N+1) as **supervisor** that allocates and delegates. A large
computer made of many small ones, while staying with small micro CPUs.

It's a known, respected architecture:
- **INMOS transputers** (1980s): arrays of small CPUs with their own
  memory, joined by fast serial links, a root node loading and directing
  the others; their language Occam used channels between processes
  (the same idea as pipes).
- **Plan 9 was designed for exactly this**: CPU servers, file servers and
  terminals, each with its own memory, joined into one namespace by
  **9P**; the `cpu` command runs work on a CPU server that still sees
  your files. So this idea and the wish for 9P (see the name entry under
  idea 3) are really one idea.

Two ways to build it:

| | Shared memory | Message passing |
|---|---|---|
| How | One big memory; each CPU gets its own window/block; a bus arbiter decides who may access | Each CPU has its own memory; CPUs talk over links (UART, SPI, PIO, or in VHDL your own) |
| Supervisor (N+1) | Allocates memory blocks (sets each CPU's window/bank registers) | Allocates *work*: run this pipeline stage, serve this device |
| Hard part | Locking and arbitration: two CPUs must never use the same data at once (the topic Leon wants to learn, see idea 6) | Latency; designing the messages |
| Fits | The CDP1802 in VHDL: the bus, arbiter and bank registers are self-designed | RP2040s: no external memory bus, but fast links (PIO: several Mbit/s) |

How picoos carries over:
- **Devices as files make distribution natural**: a node offers its
  devices as files; the supervisor mounts them over the link (9P, or
  something simpler first): `cat /node2/dev/skintemp` like a local file.
- **Pipes across nodes**: `cat /node1/dev/adc | pid ... > /node2/dev/heater`,
  each stage possibly on another node.
- The supervisor holds the namespace and hands out work, Plan 9 style.
- First step whenever it starts: two RP2040 boards and one link, one
  remote device file read through it.

### 7a. 9P between boards, over a UART — built 2026-11-25..28 (branch `9p`)

The first step of idea 7: two cpu_rp2040 boards (`alpha`, `beta`) joined
by UART0, each seeing the other's devices and files as `/n/<name>`, by
Plan 9's file protocol 9P2000 (Bell Labs). Designed in Leon's ideas chat
(plan2040_ideas, `IDEAS.md` sections 1-3, 2026-11-24); built and
board-tested step by step, see the test log in HISTORY.md (2026-11-25 to 28).

**Decided:**
- Namespace `/n/<name>` (Plan 9's); the name is the board's
  `/dev/sysname` (`/fram/sysname`, else `rp-` + 4 hex digits of the flash
  ID). Not the Newcastle Connection's `/../name`.
- Links: the hardware UART first, Ethernet (W5500 on SPI; WiFi on a Pico
  W) later. Never PIO, I2C, SPI or CAN *as the board-to-board link*.
- Explicit mounting, as Plan 9: `import` in the boot script; nothing is
  served until a `serve` line says so.
- Plain 9P2000 on the wire, msize 1048 (a 1 KB file in one write: /fram's
  "old or new, never half" holds across the link); on the UART framed as
  `0x00 | COBS(message | CRC-16) | 0x00`.
- Every board sees every board (no supervisor in the file path).
- Waiting: "wait, but keep serving" now (the client answers the other
  board while it waits); cooperative threads with their own stacks
  later; never copies of remote values.

**Built (and tested on the boards):**
- `/dev/sysname`; `/dev/eia0` + `/dev/eia0ctl` (drivers/eia: UART0, GPIO
  28 TX / 29 RX / 18 CTS / 19 RTS, 1 Mbaud, RTS/CTS, interrupt into a
  2 KB ring buffer, nothing lost when it's full; sending never hangs).
- `9p/`: fcall (messages, stat), frame (COBS + CRC), link (both
  directions on one wire), srv (server), mnt (client); `/dev/9p` status.
- `serve [-r | off]`, `import /dev/eia0 [/n/<name>]`, `unmount /n/<name>`.
- Over 9P: cat, echo `>`/`>>`, `cat >`, creating files, `ls` (and `-l`),
  `rm`, `cp` (any direction, local or remote), `mv` within a directory,
  `hexdump -s` of another board's `/dev/fram` and `/dev/mem`.
- The link going down is said once and in words, later reads fail at
  once; it comes back by itself (`/n/beta: ok again`), also after the
  other board restarted.
- `kernel/fs`: `fs_unmount()`, and two optional mount operations,
  `listdir()` and `pread()`. `ls`, `rm`, `cp`, `mv` and `cat >` print the
  file layer's reason now, not a fixed guess.
- PC tests: `p9test` (messages, framing), `srvtest` (the server).
- Cost on cpu_rp2040: ~+35 KB flash (now ~140 KB of 2 MB), ~+13 KB RAM, all of it
  together (UART driver, 9P, programs; measured 2026-11-28).

**Open:**
- `serve -r /dev`: serve only part of the tree (decided for a babywarmer,
  which joins over its UART only, through a gateway board).
- Names below a device (`/dev/rtc/vl`) don't show in a remote `ls`: in
  9P a name is a file or a directory, not both. `cat` of them works.
- Ethernet (W5500), 9P over TCP, port 564, names in `/fram/ndb`; then a
  Linux PC can mount a board (`mount -t 9p`).
- Hardware: an RP2040 pin isn't fail-safe: a running board feeds an
  unpowered one through TX/RTS (2.14 V, still 1 V with 1 kΩ), which then
  starts badly. Next board: an RS-232 transceiver (MAX3232 family; mind
  its speed) on a DE-9. See `boards/cpu_rp2040/board.h`.
- The prompt redraw (below) matters more now.
- Next big steps (ideas chat): `/proc` (7b) + `cpu` (run a job on
  another board), the rack computer.

### 7b. `/proc`: the jobs as files — built 2026-12-01 (branch `proc`)

Step 1 of the order in the ideas chat (plan2040_ideas, `IDEAS.md` 8.1,
"The order"): `/proc` first, then `cpu` over it (step 2), then the PC
(two USB serial ports, `p9pc`, the PC as a 9P server).

**Decided (Leon, 2026-12-01):**
- The same slots and numbers as the shell's jobs (`[3]` is `/proc/3`).
- `ctl` takes a line as typed: without `&` run once (output in `out`),
  with `&` a background job.
- One shared 4 KB output buffer, one run-once job at a time ("busy").
- Freed in time: a reservation after 60 s (10 s was too short to type
  the ctl line by hand, found on the board), a finished job after 60 s.
- Writing `ctl` never runs anything on the spot (a 9P request may arrive
  while the shell waits inside a pipeline).
- Programs only, no builtins. `jobs` and `kill` stay builtins for now.
- In the cpu_rp2040 config only (not the babywarmer's).

**Built:**
- `dev/proc.cpp` (a mount with directories), `kernel/jobs` (slot states,
  `job_reserve`/`job_ctl`/...), `kernel/shell` (`shell_parse_job()`,
  shared with cron; the parser reports through errstr).
- `9p/srv`: directories *inside* a mount (`/proc/7/`), so another board
  can walk to `/n/alpha/proc/7/ctl`.
- `df` and `mkfs` print the mount's reason (`/proc: job slots, not a
  disk`); cron says why it refused a line.
- PC tests: `procsim`; `srvtest` walks and lists a mount's directory.
- Cost: +2.3 KB flash, +5.3 KB RAM (the output buffer and the parser's
  own buffers).

**Open:**
- `jobs` and `kill` as programs over `/proc` (pipeable); a `cons`
  stream for interactive remote programs; a background job's last line
  in `out`.

### 7c. `cpu`: running work on another board — built 2026-12-02 (branch `cpu`)

Step 2 of the order (plan2040_ideas `IDEAS.md` 8.1): a program over the
other board's `/proc` (7b), served over 9P.

**Decided (Leon, 2026-12-02):**
- `cpu <board> <command line>`: the words joined and parsed again on
  the other board (as ssh); the output is `cpu`'s, so it pipes.
- A remote background job needs a quoted `&`; `cpu <board> jobs` and
  `cpu <board> kill <n>` are done by `cpu` over the files.
- `task_wake()` in `kernel/task.cpp`: a job started through `ctl` runs
  at the next scheduler pass, not up to 150 ms later.
- Errors in words: busy retried 1 s, not done after 5 s, not imported.

**Built:** `prog/cpu.cpp`; `task_wake()`; `job_ctl()` wakes the slot.
Found while building: a run-once `cpu` on its own board can't work
(cpu waits inside the shell's pipeline, the job would only run after
it), so it is refused in words; `&`, `jobs`, `kill` work there.
PC test `cpusim` (beta's real `/proc`, alpha's played by a fake mount).
Cost: +3.3 KB flash, +0.25 KB RAM.

**Part 2, built 2026-12-02 (branch `cpu2`):** `cpu alpha` alone: every
line typed runs on alpha, as typed (not split here), prompt `alpha% `;
`jobs`, `kill <n>` are alpha's; `exit` or Ctrl-D back. A shell mode
(`remote`), refused in a script, for this board, for a board not
imported; in `help` only where the cpu program is built in. Cost: +1.3
KB flash, +0.3 KB RAM.

**Open:**
- Two boards running `cpu` on each other at once wait out the 5 s: the
  scheduler's limit (threads with their own stacks, IDEAS section 4).

### 7d. Two serial ports in one USB cable — built 2026-12-02 (branch `usb9p`)

Step 3 of the order (plan2040_ideas `IDEAS.md` 8.1): the console and a
port for 9P with the PC in the one USB cable every board has; safe
against back-powering, no extra hardware.

**Decided (Leon, 2026-12-02):**
- Only the cpu_rp2040 config (`PLAN2040_USBDEV`); the babywarmer keeps
  the Pico SDK's console unchanged.
- Our own USB description (`drivers/usbdev`), the same vendor/product
  (2E8A:000A) and serial number; the reset interface kept (picotool).
- `/dev/usb9p` a byte pipe as `/dev/eia0`; no 9P on it yet (step 4).
- udev: interface 00 `/dev/alpha`, interface 02 `/dev/alpha-9p`.
- Stay on Pico SDK 1.4 (it works, see below); SDK 2.3.1 is fetched in
  `~/pico/pico-sdk-2.3.1` for later, the babywarmer's SDK untouched.

**Built:** `drivers/usbdev/` (`tusb_config.h`: 2 CDC; `usbdev.c`: the
description, the reset interface and the 1200-baud BOOTSEL reset,
adapted from the SDK's, BSD-3; port 2 read/write), `dev/usb9p.cpp`
(`/dev/usb9p`, `/dev/usb9pctl`: open, waiting, rx, tx; the "usb" task
running `tud_task()`), `kernel/main.cpp` (TinyUSB up before the SDK's
console, serviced in the boot wait). Cost: +0.1 KB flash (ours replaces
the SDK's description), +0.7 KB RAM (the second port's buffers).

**The detour (2026-12-02), and its lesson: no USB hub under test.**
- With alpha behind a USB hub, writes from the PC got lost and USB went
  silent (console too) while the board ran on (the LAMP button still
  toggled). It looked like TinyUSB 0.12; a lock around every TinyUSB call
  and our own console (build 3) were tried and made it worse, and the
  work was paused.
- TinyUSB's own two-port example on SDK 2.3.1 showed the real cause in
  `dmesg`: `usb 1-1.2-port2: disabled by hub (EMI?), re-enabling...`:
  the hub kept switching the port off. Without the hub the example
  worked, and so did plan2040 on SDK 1.4 (build 4, without the lock).
- TinyUSB 0.12's RP2040 driver does have an empty "todo" lock between
  its interrupt and the code starting transfers, but so does 0.18:
  TinyUSB's own examples run `tud_task()` from the main loop as plan2040
  does. Not the cause.
- Lesson: plug a board under test straight into the PC, or check
  `dmesg` for `disabled by hub` first.
- What the message means: the hub (here a Targus ACH124) switched the
  port off by itself after seeing the line misbehave (babble or
  signalling errors); Linux switched it on again. Not current: that would
  say `over-current`, and beta was unplugged. Likely: the hub's
  transaction translator (alpha talks full speed, the hub high speed to
  the PC) with two busy ports, stricter about signal quality than the
  PC's own port. cpu_rp2040 has the 27 ohm series resistors in D+/D-
  (Leon). RP2040 erratum E15 (the USB device controller can hang after
  certain bus errors) has a workaround in newer TinyUSB, but the example
  on SDK 2.3.1 failed behind the hub too, so that wasn't it.
- If a hub is needed: one with its own power supply and a good
  reputation, tested first with the two-port load (`seq 1 100`). USB
  stays a short, direct link between one board and one PC; between
  boards UART, later Ethernet (as decided).

**Board-tested (build 4, alpha straight into the PC):** both ports
(`/dev/alpha`, `/dev/alpha-9p`; `-if00`, `-if02`), the console, PC ->
board (`one two three`, `seq 1 100`: all arrive, in order), board -> PC
(`hi`), "nobody listening" in words, `bootsel`. Plain bytes, no 9P yet.

### 7e. The board's files on the PC: `p9pc` — built 2026-12-02 (branch `pc9p`)

Step 4 of the order (plan2040_ideas `IDEAS.md` 8.1).

**Decided (Leon, 2026-12-02):**
- Two links at once (UART to another board, USB to the PC), each with
  its own 9P session (fids, msize, serve line): needed for step 5 too.
- Linux's minimum (its 9P client refuses a server under msize 4096,
  `net/9p/client.c`): handled on the board: the USB link takes 4120-byte
  messages, every link still sends at most iounit (1 KB) of data.
- `tools/p9pc`: plain Python 3, no extra packages; a cable, not a 9P
  program (Linux's kernel client does the 9P).

**Built:** `9p/link.cpp` (two links, a framer each; replies on the link
the request came in on), `9p/srv.cpp` (a session per link; directory
reads capped at 1 KB), `9p/frame` (the buffer is the caller's),
`serve [-r | off] [/dev/eia0 | /dev/usb9p]`, `/dev/9p` per link,
`/dev/usb9p` refused while 9P uses it, `tools/p9pc`. PC checks: srvtest
(the second session, msize 4120, 1 KB reads); p9pc's framing against the
board's (207 messages, 0 differences); the whole chain on the PC (the
real server on a pty, p9pc, a 9P client): 13 checks pass. Cost: +1.4 KB
flash, +4.8 KB RAM (the PC link's receive buffer, the second session).

**Board-tested 2026-12-02** (alpha straight into the PC, Linux 5.15):
mount, `ls`, `cat`, `echo >` to a device and a file, `cp` in and out,
`rm`, `/proc` (clone, run, status, out, kill), the board going away.
What Linux needed beyond what boards ask each other (builds 2 and 3):
- a wstat of length 0 and a new time before `>` on an existing file:
  length 0 empties a `/fram` file (a device or `/proc` file as is);
  times taken and ignored;
- Plan 9's exact `file does not exist` (Linux maps only known texts;
  anything else is "Unknown error 526"; `p9pc` prints the board's words);
- `/fram` reported `rwxrwxr-x` when served read-write (Linux checks the
  bits before it asks to create or remove).

**Step 5, board-tested 2026-12-02:** both boards each straight into the
PC, mounted at `/mnt/alpha` and `/mnt/beta`, the PC copying between them,
while alpha and beta use the UART (`/n/beta`, `cpu beta`, a background
job): the two links don't disturb each other. No firmware change needed.
`tools/p9mount <board>...` (and `-u`, `-l`) starts `p9pc` and mounts.

**Open:**
- Other things Linux may ask (permissions, times kept): as they show up.

### 7f. The PC's files on a board: `/n/pc`, `cpu pc` — built 2026-12-02 (branch `pcsrv`)

Step 6, the last of the order (plan2040_ideas `IDEAS.md` 8.1).

**Decided (Leon, 2026-12-02):**
- `/n/pc`: `dev/sysname`, `proc` (the boards' own, so `cpu pc` works
  unchanged), `files` = `~/plan2040-pc` on the PC.
- Commands only from `~/.config/p9pc/allow` (empty by default); no
  shell (`` ; & $ ` > < ( ) \ `` and quotes refused); 5 s, 4 KB; run as
  the user; no background jobs on the PC yet.

**Built:**
- Board: `9p/mnt.cpp`: one import per link (state per import, the burst
  machinery shared; a mount_t's functions per link pick the import);
  `import /dev/eia0 | /dev/usb9p [/n/<name>]`; `/dev/9p` lists each import;
  `cpu`'s hint for `/n/pc` says `/dev/usb9p`. Cost: +2.0 KB flash.
- PC: `tools/p9pc` is also a 9P server for the board (requests from the
  board answered, replies to Linux's mount): `Server`, `Proc` (jobs in a
  thread, "starting" until done, as the boards: "running" means a
  background job there), files under `~/plan2040-pc` (never outside it).
  One loop for both directions; the board can use `/n/pc` without a
  Linux mount.
- Tests: `imptest` (two imports at once against the real server, over a
  faked loop: import, use, a link cut and back, unmount); on the PC
  `p9pc`'s server alone (23 checks), the Linux direction (13), and the
  whole step-6 chain with the board's real client and `cpu`.

**Board-tested 2026-12-02** (HISTORY.md test log): `import /dev/usb9p`,
`cpu pc date`/`uptime`, refused `ls`, `cp` to `/n/pc/files`, `cpu pc`
alone, both directions at once, `/n/pc` from `/fram/boot`. How to repeat
steps 4-6: README, "Trying it: two boards and a PC".

**`/dev/sysstat` and `/dev/tasks` — built 2026-12-03 (branch `sysstat`):**
every task call timed in `kernel/task.cpp` (every build, the babywarmer
too: about a microsecond per call; `task_stat()`, `task_busy_percent()`,
`task_slowest()`); `dev/sysstat.cpp` (cpu_rp2040): `jobs`, `uptime`,
`busy`, `slowest <us> <task>`, `links`, `import`, `fram`; `/dev/tasks` per
task. `p9pc` serves the PC's (`jobs`, `uptime`, `load`, `files`). PC test
`tasktest`. Board-tested: a `cpu pc date` holds alpha up 25 ms, a read
from beta ~6 ms. Cost: +1.4 KB flash, +0.3 KB RAM.

**Hops — built 2026-12-04 (branch `hops`):** a board serves its own
imports (`/mnt/alpha/n/beta/...` from the PC, `/n/beta/n/pc/...` on
alpha). `9p/link.cpp`: a nested `link_poll()` (a client wait inside the
server) reads only the link it waits on; requests arriving meanwhile, and
a hop while the client waits itself, are put aside (one per link, ~1 KB
each) and served after; a second is dropped and counted (`/dev/9p`).
`9p/srv.cpp`: no hop straight back over the link a request came in on
(no loops); the import's own name isn't a hop; directories inside an
import writable, files can be made there. Board-tested; PC: a fake alpha
with the real link loop between `p9pc` and a fake beta (12 checks).
Measured: serving a hop holds alpha up to 31 ms. The limit: two boards
hopping through each other at the same moment both give up after
300 ms (rare; threads would lift it). Cost: +1 KB flash (the compiler
made `srv_request` 1.6 KB smaller, so the total went down), +2.1 KB RAM.

**Review (2026-12-04), before calling 9P done:** the PC-side tests moved
into the repo, `tests/pc/` (`make -C tests/pc check`: framing against
the boards', `p9pc`'s server, a Linux mount, a board importing the PC,
hops; one fake board with the real link loop on pseudo-terminals; 63
checks). Comments that had gone wrong corrected (the server no longer
says link_poll() never nests; `p9.h` describes two links). The server
reads the board's name only for a request that describes files, once
(an FRAM read; a listing describes dozens, a hop sends hundreds of
requests that describe none). Replies start with one helper, `answer()`.
On the boards the first try of these was slow: `ls` of beta's `/dev`
through alpha held alpha 1.9 s, because for every name it describes the
server listed the whole directory on beta again. Now the client keeps
its last two listings for 500 ms (forgotten on any change made through
it): `ls -l` of 26 files through a hop went from 1257 requests to beta to
11 (PC test in `tests/pc/hops.py`); on the boards `ls -l` of beta's
`/dev` through alpha takes 0.67 s, alpha held up at most 57 ms. +2.1 KB
RAM.

**Open:**
- Background jobs on the PC (`cpu pc '... &'`): only when there's a use.
- The client's "retry once if the other side restarted" is written out
  five times (read, write, remove, list, rename): one helper, if it can
  stay as readable.

### 7g. The Bible: `tools/bible`, `bible`, `fmt` — built 2026-12-05 (branch `bible`)

The first app (plan2040_ideas `IDEAS.md` 8.2): the Bible on alpha, the
text on the PC until a board has a big flash disk.

**Decided (Leon, 2026-12-04/05):**
- Public domain texts only in the project: first the **Douay-Rheims**
  (1899 American edition, eBible.org `engDRA`, "Public Domain"; folder
  `dra`, the usual abbreviation). Then the KJV; Dutch: the Statenvertaling
  (free), the Canisius once its status is checked; the NBV21 (Leon's daily
  Bible) is under copyright: never part of the project.
- One file per verse, `<version>/<book>/<chapter>/<verse>`, built by a
  converter; the familiar book names in every version; each version's own
  verse numbers.
- A program `bible` with the reference as people write it (`bible john
  3:16`), not `cat` of a directory (a directory read gives entries, not
  text: Leon). As Plan 9's `dict`.

**Built:** `tools/bible` (eBible.org's VPL file -> the tree; plain ASCII;
replaces only a folder it made); `prog/bible.cpp` (books by name, short
form or unambiguous beginning; ranges; wrapped at 79; the 4 KB limit with
"(more: ...)"; errors in words); `prog/fmt.cpp`; `p9pc` sorts numbers by
value. Tests: `bibletest` (19 checks, on a public domain sample in
`tests/host/bible-sample.txt`), `fmt` in `progtest`, the order in
`tests/pc`. Board-tested. Cost: +5.5 KB flash (`bible` 4.9, `fmt` 0.6),
+1 KB RAM. The source zip is kept outside the repo
(`plan2040_ideas/bible-sources/`).

**The KJV, 2026-12-06 (branch `kjv`; Leon chose `eng-kjv` of eBible's
three):** the 1769 Oxford text with the Apocrypha (80 books), folder
`kjv`: `bible -v kjv ps 23`. Converter: ¶ dropped, æ -> ae, the brackets
round the translators' added words dropped (KJV only: the Douay-Rheims'
brackets are cross-references), a README note per version. `bible`: 7
more books (`esthergreek azariah susanna bel 1esdras 2esdras manasseh`);
a book a version lacks says so: `Susanna: not in dra (Daniel 13 there)`
(found by listing the book's folder). Tests: a KJV sample
`tests/host/bible-sample-kjv.txt`, 6 more checks in `bibletest`.

**The Canisius, 2026-12-06 (branch `canisius`; Leon: "I often use
Canisius"):** De Heilige Schrift, Petrus Canisiusvertaling 1939 (eBible.org
`nld1939`, "Public Domain": the publisher, KVO and KBS raised no
objection), folder `can`, **the default version** (another in
`/fram/bible`, one word). Plain ASCII (accents dropped: Leon, no UTF-8).
Dutch titles and short forms for every book, understood in every version;
the Canisius shows its own titles (`Johannes 3:16`). `(more: ...)` now
repeats a typed `-v`. The source has a few section headings inside verses
(Sirach, Daniel 13:1), not marked even in its USFM: left as they are.
Tests: `tests/host/bible-sample-can.txt`, a fake `/fram/bible`, 12 more
checks in `bibletest`.

**Search, 2026-12-09 (branch `search`; Leon: "like the grep tool"):**
grep on the PC, no new code on the board. `tools/bible` also writes
`<version>/all` (every verse a line, the reference as `bible` takes it, in
the version's language, the short forms read from `prog/bible.cpp`'s
table); `cpu pc grep -i eeuwige.leven can/all` (grep in
`~/.config/p9pc/allow`). `p9pc`: an answer over 4 KB is cut at a whole
line with `(cut at 4 KB: N more lines; narrow it down)` (before: cut
anywhere, silently); grep's exit 1 is "nothing found", no failure.
Quotes still don't reach the PC (the board's shell takes them, `cpu`
joins with spaces, `p9pc` refuses them): a `.` stands for a space. Tests:
`tests/pc/pcserver.py` (5 more checks). `man bible`: SEARCH.
Then (Leon, on the board: grep's lines too long, and no way past the 4 KB
cut) **`bible -s <words...> [+<n>]`**: the verses found shown as `bible`
shows one (wrapped, Dutch titles), `(285 verses; more: bible -s liefde
+17)`; on the PC `grep -i ^[^:]*:[0-9]*..*<words> can/all [| tail -n
+17]`, a `grep -ic` to count. `prog/cpu.cpp` split so other programs can
run a job and read its output at their own pace (`prog/cpu.h`:
`cpu_job()`, `cpu_done()`). Tests: `bibletest` (14 more checks, a fake
grep and tail with POSIX regex), `tests/pc/biblesearch.py` (10 checks:
the real `tools/bible`, `p9pc`, grep, tail and 9P client). Board test
2026-12-10 (build "search 2"): all fine; words are found inside other
words (kliefde, clovenfooted), kept that way: start-of-word only would
lose geliefde, beloved, naastenliefde (285 -> 204 for liefde).

**Open:**
- A chapter costs 0.25 s on the board (a 9P round trip per verse): the
  client could ask for several verses at once (it sends up to 8 requests
  in one burst).
- The book titles and "about" texts per version; `bible -s` in one book
  (`bible -s 1kor liefde`), or with the words anywhere in a verse; `bible` without `/n/pc`, from a
  board's own flash disk later.

### 7h. `calc`, step 1 — built 2026-12-05 (branch `calc`)

A stack (RPN) calculator, HP48 style (plan2040_ideas `IDEAS.md` 8.3).

**Decided (Leon, 2026-12-05):** a calculator is needed at an instant: one
line at the prompt (`calc 3 4 +`), the stack kept between calls; `calc -i`
for a session; the name `calc` only (`=` is weird and might conflict);
RPN only; the stack in `/fram/calc`; Enter per line (keys that act at
once later, with `term`); `double`, 12 digits shown.

**Built:** `prog/calc.cpp`; the session in the shell (`calc -i` alone:
`calc>` prompt, lines go to `calc -s <line>`, as `cpu <board>`'s mode).
Tests: `calctest` (the words, the errors, 19,987 numbers shown as
`%.12g` and kept exact), `calcsim` (the real shell and FRAM filesystem).
`calc help`: one screen with examples (Leon: `sto r2` / `rcl r2 sq` weren't
clear; names are free, no numbered registers), and the names in use;
`purge <name>`. Board-tested on beta. +18.3 KB flash, +2.2 KB RAM.

**Learned:** the Pico SDK's printf gives at most 9 significant digits
for `%g`/`%f`/`%e` (and keeps `%g`'s trailing zeros); the PC tests use the
PC's printf and can't see it. Numbers that need more digits are written
without printf (calc's `num()`). The other float output (cputemp,
adjust, select) uses 1-2 decimals: fine.

**Step 2, programs — built 2026-12-06 (branch `calc2`):** decided (Leon):
`def <name> <words...>`, the rest of the line (not « », whose ASCII form
`<< >>` is a redirection in our shell); all programs in one file,
`/fram/calc.prog`, one per line; only words in a row (if and loops: step
2b, if wanted); `def` in `calc -i` too; useful help text. Built: programs
as words, `calc def` (list, show, replace), `purge` for programs, checks
when made, 8 levels deep at most, errors naming the program; `calc
help`, `help calc`, `man calc` updated. Tests: calctest (42 more checks),
calcsim. Board-tested on beta. +3.8 KB flash, +0.5 KB RAM.

**Step 2b, if and loops — built 2026-12-07 (branch `calc2b`):** decided
(Leon): the HP48's order (`if <test> then ... else ... end`, `<from> <to>
for <name> ... next`, `while ... repeat ... end`, `do ... until ...
end`), in programs and on a line; tests as words `lt le gt ge eq ne`
(`<`, `>` are the shell's; the symbols in `calc -i`), `and or not`; `mod
abs ip fp min max`; a line stops after 0.5 s (rule 1), undone. Built:
`check()` (the structure before anything runs, the for names new;
in a def every word known), `run()` walks the packed words with a small
control stack (8 open at once), `skip()` finds the matching word. Tests:
calctest (59 more checks; a thread moves the fake clock for the 0.5 s
stop). +6.1 KB flash, +0.4 KB RAM.

**Step 3a, at the bench — built 2026-12-10 (branch `calc3a`):** decided
(Leon): hex/bin with signed numbers is the big wish ("I often need python
or octave to convert"); word size 16 at first, `ws 8|16|32|64` only (no
60 bits), 64 accepted with the 53-bit limit of a double (refused when
not exact); SI letters, `eng`, `hex`, `bin`, `dec`; `step`. Built: SI
letters in (`4k7` too), `eng` out (reads back the same), hex/bin showing
a word of ws bits as bits, unsigned and signed (`0xff38   65336   -200`);
`0x`/`0b` typed switches the display (a program's don't); `band bor
bxor bnot shl shr`; `for ... <n> step` (at least once, as the HP48;
counted from + k*n). Numbers stay doubles, so all mix. `/fram/calc` gets
a line `ws 16 dec`. Tests: calctest (59 more checks). +6.5 KB flash
(estimated 2-3 KB: the help and man text, the parsing and three ways of
showing), +0.1 KB RAM.

**Step 3b, complex numbers — built 2026-12-10 (branch `calc3b`):** decided
(Leon: "I grew up with j"): typed `3+4j`, `4j`, `-2.2kj`, polar `5@53.13`;
shown `rect` or `polar` with `@` (both read back); `-4 sqrt` is `2j`, `ln`
of a negative complex (as the HP48); no 64-bit integer type until the
53-bit limit is missed. Built: a second double per level (and per name)
for the j part; a result with j part 0 is a plain number again, so the
plain words and tests stay as they were; `+ - * / ^ neg inv sq sqrt ln
log exp abs arg re im conj r2c c2r p2c rect polar`; the words with no
complex meaning check their numbers (`sin: not for a complex number
(3+4j): abs, re or im first`). `/fram/calc`: `re=bits,im=bits`.
Tests: calctest (61 more checks). +8.7 KB flash (estimated 6-8), +0.4 KB
RAM (the j parts, twice: the stack and its undo copy).

**Step 4b, units — built 2026-12-19 (branch `calc4b`):** decided
(Leon): units first, then lists and vectors (4a) as one type `[1 2 3]`,
element by element, `cat` to join, no `{ }`; units on numbers only (not
on vectors); `degC` and `degF`; plotting after a talk about screens.
Built: a unit after `_` (`5_V`, `4k7_ohm`, `9.81_m/s^2`), ~35 units
with SI letters; `*` `/` work the unit out (a unit of its own for SI
units, else written together: `6_Ah`, `4_in^2`); `+ -`, tests, `min max
mod` need the same kind; `to <unit>`, `base`, `uval`. The unit is text,
a third part per level and per name. Also: `/fram/calc` over 1 KB is
refused in words (a full stack of complex numbers wrote past the
buffer before). Tests: calctest (72 more checks). +12.4 KB flash
(estimated 6-8: the -O3 build no longer folds `step()` into `run()`),
+1.1 KB RAM.

**Step 4a, vectors — done 2026-12-20 (71d15e3):** `[1 2 3]` or
`[1,2,3]` (the shell takes 15 arguments), the words of numbers on each
number, `size get put sum mean sdev sort cat dot cross abs pack unpack`.
A pool of 64 numbers, shared by copies; `/fram/calc.vec`, with a checksum
per vector in `/fram/calc`. Fixed with it: `calc 0x10` on a board without
`/fram/calc` (word size 0), `sto stack` (it landed on the stack), a piped
line over 510 characters was cut without a word. Tests: calctest (86 more
checks); 72,000 random lines against a model in Python. `calc.cpp` is
built with `-Os`: the firmware is 4.0 KB smaller than before vectors
(with `-O3` it would be 18.5 KB larger). +2.6 KB RAM. Build 1 on beta
stopped the loop of 10,000 turns at 0.5 s: the cost of a word had grown
with every step, to about 5 times 2b's. Build 2 looks up the word lists
only when there is a vector, a unit or a complex number: on the PC that
loop is then within 15% of 2b's, and it passes on beta (2026-12-20).

**Open (IDEAS.md 8.3, steps 3-4):** plotting on `term`'s screen; a 64-bit integer type if the 53-bit limit is missed. Smaller: the 12th digit is 1 off for a number right at a
halfway point (1 in 20,000), as it scales by a power of 10.

### 7i. `help <name>` and `man` — built 2026-12-05 (branch `help`)

Two levels of help, as Plan 9 (Leon: "more info in help ... per command a
help"; `sto r2` / `rcl r2 sq` hadn't been clear).

**Decided (Leon, 2026-12-05):** short help in the firmware, long pages on
the PC; the pages put there by `tools/man-install`; plain text, laid out
already (not troff); one branch, `help` first, then `man`.

**Built:** `help <name>` for programs, builtins, the shared devices and
the mounts (a help field at the end of `program_t`, `device_t`,
`mount_t`; `fs_help()`); `prog_usage()` (11 usage messages now say the
help's first line); `prog/man.cpp` (parts of at most 4 KB, ending
between sections where possible); `man/` with 8 pages;
`tools/man-install`. Tests: `helpsim` (help <name>), `mantest` (13 checks
on the real pages). Board-tested on beta. +10.6 KB flash, no RAM.

**Open:**
- Help texts for the babywarmer's own devices and programs (`apps/babywarmer`,
  the other chat's): "no help text yet" until then.
- More pages: **done 2026-12-10** (branch `tidy`): `fmt`, `hexdump`, `fram`
  (with `ls df cp mv rm fsck mkfs`), `cron`, `dev`; 13 pages now.
- `man` reads from `/n/pc`; from a board's own flash disk later (`MANDIR`).

### 8. Forth on plan2040 (idea, Leon, 2026-12-07)

calc with if and loops "starts to look like Forth" (Leon): a stack,
words, new words of words. The idea: Forth itself (Charles H. Moore,
around 1970) as a program `forth`, with a session as `calc -i`; files
for words (the devices are files, Plan 9's way, so that reaches
everything); the core in the plain C++ subset, dictionary and stacks in
static arrays (a guess: 5-10 KB flash, 4-8 KB RAM); close to Forth 2012's
core words; later the same words on the CDP1802 (6.). How calc and Forth
differ, and the open questions: plan2040_ideas `IDEAS.md` 8.8.

### 9. The daily Catholic readings — built 2026-12-10 (branch `readings`)

**Built:** `tools/lectionary` (Felix Just S.J.'s tables ->
`tools/lectionary.txt`, 724 days, with his credit), `tools/readings` (the
calendar, the Netherlands' rules; the lectionary's verse numbers -> the
Canisius'; the King James with a note for Sirach, Tobit, Daniel 3:24-90,
Greek Esther; a file per date in `~/plan2040-pc/readings`),
`prog/readings.cpp`, `bible` with gaps and more chapters, `man readings`.
Tests: `bibletest`, `tests/pc/readings.py`. +4.0 KB flash, no RAM.
Open: saints' days (LiturgicalCalendarAPI has the Dutch calendar); the
other Masses of a day (Christmas Vigil, Night, Dawn); the Douay-Rheims'
psalms renumbered to the Hebrew numbering in `tools/bible` (Leon,
2026-12-10: later, a step of its own).

The idea: a tool that shows the day's readings (first reading, psalm, second
reading on Sundays, Gospel) in the Canisius: Sundays a 3-year cycle
(A, B, C; B since Advent 2026), weekdays a 2-year cycle for the first
reading. Needs the date (RTC), the calendar (Easter and the moveable
feasts), a table of about 1,000 days -> references on the PC (first: a
free source for it), and `bible` with lists of ranges ("jes
40:1-5,9-11"). plan2040_ideas `IDEAS.md` 8.6.

### 10. `cal`: a calendar, and appointments — built 2026-12-12 (branch `cal`)

`cal [[month] year]` as in Unix and Plan 9 (today marked), appointments
as a plain text file (`2026-12-07 10:00 dentist`) shown by a
`calendar`-like word, reminders through cron. Open: where the
appointments live (/fram is small, the PC not always there), repeated
ones, how a reminder shows. plan2040_ideas `IDEAS.md` 8.7.

**Step 1 built (2026-12-12, branch `cal`):** `prog/cal.cpp`, `man cal`.
`cal`, `cal <year>`, `cal <month> <year>`, `cal <month>` (this year's,
as Plan 9; months also as names). Weeks start on Sunday (Leon), the
ISO week number of the row's Monday in front; today as `[12]`. English
names. No tables, no static RAM; checked against Python's calendar for
every month 1900-2199.

**Step 2 built (2026-12-12, branch `cal`):** the appointments in
`/fram/calendar` (Leon), one program (no separate `calendar`): `cal`
marks their days with `*` and lists a month's under it; `cal -r` prints
the ones due this minute with the terminal's bell and beeps twice on
the new `/dev/beep` (the buzzer, GPIO0, as on the babywarmer: Leon's
schematic; now in `boards/cpu_rp2040/board.h`). Cron unchanged: the
crontab line `* * * * * cal -r > /dev/cons`. Later, if missed: weekly
repeats, a reminder minutes before, the file on the PC.

### 11. A more modern Catholic Dutch Bible (wish, Leon, 2026-12-11)

The Canisius (1939) that `bible` and `readings` use is quite antique
("den Zoon", "Jesus van Nazaret", "gewrocht"). Leon's readings app,
Evangelizo (https://dagelijksevangelie.org/NL/gospel), shows a more
modern version of the Canisius, but no download of that text has been
found. To find out:
- which translation and edition Evangelizo NL uses (they may name it on
  their site, or answer if asked), and who holds the rights;
- whether a modern Catholic Dutch text can be had as a file at all:
  the usual ones (the Willibrordvertaling, the NBV21) are under
  copyright. eBible.org's free Dutch texts are the Canisius and the
  Statenvertaling (Protestant, older still);

Decided (Leon, 2026-12-11): a copyrighted version is fine for his own
use, **kept local**: the source file and its tree in `~/plan2040-pc`
on his PC only, never in the repo (which keeps public domain texts
only). `tools/bible` makes the tree from any verse-per-line file;
`echo <version> > /fram/bible` makes it the default for `bible` and
`readings`. Its verse numbering is to be checked against the readings:
`tools/readings -c` checks the Canisius now, so it needs a version to
check (a small change). The project's docs and tests keep using the
public domain texts.

Found (2026-12-11):
- Evangelizo NL credits "Petrus Canisius bijbelvertaling &
  vernieuwingen": the 1939 Canisius, modernized by themselves (no other
  edition exists; they didn't answer Leon's email). Not available.
  Modernizing the Canisius ourselves: no (Leon).
- **NBV21** (not Catholic, but with the deuterocanonical books in some
  editions): an EPUB e-book on bol.com, ISBN 9789089124135 (NBG, 2021,
  ~EUR 21). To check (Leon): a watermark only, or Adobe DRM? The
  deuterocanonical books in it (Sirach, Tobit, ... for the readings)?
- **Willibrordvertaling 2012** (KBS, the Catholic one): found only on
  paper and as a Logos module (no file to export). API.Bible gives a few
  licensed Bibles free for non-commercial use; whether a Dutch modern
  one is among them shows only after signing up.

Plan if the EPUB has a watermark only (no DRM removal, ever):
`tools/epub2vpl`, a converter from a Bible EPUB to the verse-per-line
file `tools/bible` reads (generic, no text in it: may be in the repo);
the text itself only in `~/plan2040-pc/nbv`. The NBV21 likely numbers
as the Hebrew Bible (psalm headings as verses), which is the
lectionary's own numbering: `tools/readings` then needs to know per
version which numbering it has (convert for the Canisius and the KJV,
not for the NBV21).

### 12. The Holy Rosary in Dutch — built 2026-12-14 (branch `rosary`)

The prayers of the Rosary in Dutch, and above all the mysteries of the
day: joyful (Monday, Saturday), sorrowful (Tuesday, Friday), glorious
(Wednesday, Sunday), luminous (Thursday), as John Paul II set them in
2002 (Rosarium Virginis Mariae). From the RTC's weekday, like
`readings`. Open: the Dutch texts and their rights; the seasons'
customs (Sundays of Advent and Lent). plan2040_ideas `IDEAS.md` 9.1.

Built: `rosary` (`man rosary`). Decided (Leon, 2026-12-14): the 2002
weekday plan only; all in Dutch; the prayers in a file of his own on the
PC, not in the repository. Later: praying along, `rosary -i` (Enter per
bead, where you are on screen, a short beep after each decade), with
the console hook `vi` uses.

### 13. `vi`: a small, simple editor — built 2026-12-12 (branch `vi`)

The editor most wished for: a real small and simpler vi (modes, hjkl,
x dd yy p, :w :q, / search), on the console. Open: the size of a file
it edits (RAM, no heap), the terminal it assumes (VT100), undo.
plan2040_ideas `IDEAS.md` 9.2.

**Step 1 built (2026-12-12, branch `vi`):** `prog/vi.cpp`, `man vi`.
Kept small on purpose (Leon: "a very minimal simple vi first"):
`h j k l` and the arrows, `i a o`, ESC, `x`, `dd`, `:w [file]`, `:q`,
`:q!`, `:wq`, `:x`. A 16 KB gap buffer (static, no heap); the screen
size asked of the terminal (80 x 24 without an answer). The shell got
one small hook, `shell_take_console()` (kernel/prog.h): a program
typed at the prompt gets every key, and draws once a tick after them.
Later, only if missed: counts, `yy p`, `/` search, one level of `u`,
`J r`.

**The shell's history — built 2026-12-20 (branch `history`):** Up and
Down at the prompt bring back the lines typed, 1 KB in RAM, also as
`/dev/history`. The easiest version (Leon): the end of a line can be
changed, there is no moving within it. Later, only if missed: Left and
Right, or bash's `set -o vi` keys (ESC, then `k j h l x`).

### 14. LoRa (idea, Leon, 2026-12-11)

A LoRa interface with the cheap RF96 module (SX1276-family, SPI), as
Leon used it with the RP2040 in `../picogateway` (`lora.cpp`: up to 3
remote soil probes, restartable bring-up). As a device: `/dev/lora`.
plan2040_ideas `IDEAS.md` 9.3.

### 15. Weather and remote sensing (idea, Leon, 2026-12-11)

Comes with LoRa (14): remote sensors (temperature, humidity, soil, ...)
sending over LoRa to a board, read as files. plan2040_ideas `IDEAS.md`
9.4.

### 16. The Pico W: wifi (idea, Leon, 2026-12-11)

The RP2040 with wifi (CYW43); `../picogateway` already runs it
(`pico_cyw43_arch_lwip_threadsafe_background`, uploads to ThingSpeak).
plan2040_ideas `IDEAS.md` 9.5.

### 17. The MPU-6050 (idea, Leon, 2026-12-11)

Learn to use the MPU-6050 (I2C, 3-axis accelerometer and gyroscope):
a driver and `/dev` files. plan2040_ideas `IDEAS.md` 9.6.

### 18. A Psion-like handheld: a cyberdeck on the RP2350 (idea, Leon, 2026-12-11)

Remember the Psion organizers: re-use one or rebuild one, with the
RP2350 (plan2350). plan2040_ideas `IDEAS.md` 9.7 and 10.

**Step 1, the screen — built 2026-12-21 (branch `tft80`):** the
babywarmer's 4" TFT as a second console, 80 x 32, on alpha: config
`cpu_rp2040_tft`, `dev/screen.cpp`, `/dev/screen`. Tests: `screentest`.
**Step 2, `more` — built 2026-12-21 (branch `more`):** a text a screen at
a time, also in a pipe (`man vi | more`). Tests: `moresim`.
Next: the keyboard's layout, then the schematic.

## Known open items

- **babywarmer back, later**: cpu_rp2040 (73 × 54 mm, 2 × 20-pin
  headers, USB-C powered) will be the *daughter board* of the next
  babywarmer PCB. Buzzer, LEDs, 7-segment, TFT, ADC front end and power
  supply live on that carrier board, so the heater, NTC/ADS1115,
  7-segment and PID/phase/alarm code from picoos waits until it exists.
  Pins stay as on babywarmer (buttons, TFT, heater, 7-segment). The
  ADS1115 goes on GPIO12 (SDA) / GPIO13 (SCL), which the headers export;
  the RTC/FRAM bus on GPIO14/15 stays local to this board.
- **ST7735 TFT, on core 1**: the stack fix (2026-11-12) made core 1 safe
  to use. `klog`'s "no locks needed" assumption ends there (see
  `kernel/klog.h`); anything shared between cores needs a look.
- **Streaming or larger pipes**: pipes pass whole buffers (4 KB since
  hexdump, was 1 KB), which limits long output (a big `hexdump` pages
  with `-s`). Files are at most 1 KB, separately.
- **`shred` / wiping `rm`**: `rm` frees blocks but leaves the bytes (see
  the README's "What `rm` does").
- **Internal commands can't be piped** (2026-11-16, noted, not to fix
  now): `help | grep hours` prints all of `help`, because builtins print
  straight to the terminal and the shell ignores the rest of the line.
  Same for `jobs | grep ...`. Marked as "internal commands" in `help`.
  Possible fixes later: make the read-only ones (`help`, `jobs`, `scripts`)
  programs that output text, like `ls` became one in picoos; and/or warn
  (`help: builtins can't be piped`) instead of silently ignoring `|`/`>`
  after a builtin. `sleep`, `run`, `loop`, `watch`, `kill` change the
  shell itself, so they stay builtins.
- **Prompt redraw after `/dev/cons` output?** **Solved with Ctrl-R**
  (2026-12-12, Leon): the shell's reprint key, as on Unix; nothing is
  redrawn by itself. The history below, for the record. (2026-11-16) Text written to
  `/dev/cons` (a cron `tick`) lands right after the `% ` prompt, and the
  next typed line appears without a prompt: nothing is lost, it only looks
  mixed. bash (readline) and zsh redraw: fresh line, the message, then
  the prompt and the half-typed line again. Plain Unix terminals and Plan
  9's `rc` don't, and picoos doesn't either, for now (decided: leave the
  code as is). Decide together with the TFT console (wishlist 5), where
  the screen handling gets written anyway.
  **Update 2026-11-16:** in practice a `tick` every minute *was* really
  annoying (it split typed commands on screen several times). Worked
  around by taking `tick` out of the crontab (cron output now only goes
  to devices/files). So the redraw is wanted, not just nice to have, as
  soon as anything prints to `/dev/cons` regularly; it's a small change
  (`/dev/cons` asks the shell to redraw prompt + typed line).
  **Update 2026-11-27 (branch `9p`):** 9P makes it more pressing: a
  background job reading another board (`cat /n/beta/dev/uptime >
  /dev/cons &`) and the link's own `/n/beta: ok again` land in the
  middle of the prompt. Leon: keep it on this list, not now.
  **2026-12-10:** proposed: every message printed while the prompt shows
  goes through one shell function that erases the line, prints the
  message and puts the prompt and the half-typed line back (as bash and
  zsh). Leon: not now, "not compatible with the Unix way the console
  works; I have to think about it more". The Unix answers, for that
  thinking: **Ctrl-R** (the tty driver's reprint key, VREPRINT, since
  4.2BSD): nothing is redrawn by itself, Ctrl-R prints the line being
  typed again on a fresh line (~50 bytes in the shell); **`stty tostop`**:
  a background job that writes to the terminal is stopped until it's in
  the foreground. Plan 9's rc does neither.
  **2026-12-12 (branch `vi`): Ctrl-R built** at the prompt (`^R`, then
  the prompt and the typed line again); nothing is redrawn by itself.
- **Per-job poll rate**: all background jobs run every 150 ms.
- **`hyst` shares one state** between all its users (from picoos).
- **Directories on `/fram`**: not yet, by choice.
- **Next PCB**: bigger FRAM in the same SOIC-8 footprint (32 KB, no
  driver change), a flash footprint for bigger W25Q parts; RP2350 only
  if more GPIO/RAM/FPU is needed. See the README's resources section.
