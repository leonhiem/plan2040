# plan2040

A Plan 9-flavored little OS for small CPUs: every device a file, small
programs, pipes, background jobs, scripts as files, a `%` shell. The
next version of [picoos](https://github.com/leonhiem/picoos), renamed
on 2026-11-21 (see "The name: plan2040" below). One source tree for all
boards: each firmware is described by a config file (`configs/`), Plan 9
kernel-config style (see "Source tree and configs").

It runs on **cpu_rp2040**, a small, general-purpose RP2040 board (the
first board, and the only config so far). The PCB is derived from the babywarmer board: same RP2040, power
supply, crystal, QSPI flash, CD4093/CD4013 on/off logic and USB, with
two header rows exposing all GPIOs, plus:

- **PCF8563T** real-time clock (I2C1, address `0x51`; `INT`/`CLKOUT` on pads only)
- **FM24CL64B** 8 KB FRAM (I2C1, address `0x50`; `WP` tied to GND)

Pin map: [`boards/cpu_rp2040/board.h`](boards/cpu_rp2040/board.h). Ideas and open items: [`TODO.md`](TODO.md).

## The name: plan2040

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

The code lives at
[github.com/leonhiem/plan2040](https://github.com/leonhiem/plan2040),
which carries the full history of the cpu_rp2040 repo, where this OS
grew from 2026-11-10 to 2026-11-21 (that repo is archived now).

## Hardware notes

- **Chip revision: RP2040 B2.** Read from the boot ROM's version byte
  (`hexdump -s 0x13 -n 1 /dev/mem` → `03`).
- **GPIOs are 3.3 V only, never wire a load to +5 V.** The first test
  LED had its anode on +5 V (cathode via 220 Ω to GPIO1). It blinked
  fine, but whenever the pin is high or unconfigured (every reset and
  boot) 5 V leaks through the LED into the pin's protection diode. RP2040
  pins tolerate at most IOVDD + 0.5 V. Fixed by moving the anode to 3V3.
  Anything that really needs 5 V gets a transistor or MOSFET in between.
- **Unconfigured pins have a pull-down: an LED to 3V3 on one glows.**
  Before picoos drove GPIO6, a test LED there (3V3 → LED → 220 Ω →
  GPIO6) glowed dimly, with 1.5 V on the pin. At reset every RP2040 GPIO
  is an input with a ~50 kΩ pull-down, which lets a few tens of µA
  through the LED. Outputs like this are now switched off first thing at
  boot (`board_lamp_init()`, also in `bringup`).
- **The push buttons have no external pull-ups:** the RP2040's internal
  pull-ups are switched on in software (`buttons_init()`): 3.3 V
  released, 0 V pressed.

### babywarmer GPIOs (now)

Every GPIO of the RP2040 on the babywarmer (the cpu_rp2040 board wired
into the babywarmer PCB; the next PCB the same without the wires), as
`boards/babywarmer/board.h` has them (2026-12-07). The outputs are
switched off first thing at boot (`board_pins_init()`). The buttons are
active low, with the internal pull-ups on (`buttons_init()`), on the
same GPIOs as cpu_rp2040.

| GPIO | Name in `board.h` | What | Direction, polarity |
|---:|---|---|---|
| 0 | `PIN_ALARM` | buzzer | out, 1 = sounding |
| 1 | `PIN_ALARM_LED` | alarm LED | out, 0 = lit |
| 2 | `BUTTON_PIN_MUTE` | MUTE button | in, 0 = pressed |
| 3 | `PIN_SEG_SER` | 7-segment 74HC595 chain: data | out |
| 4 | `PIN_SEG_LATCH` | 7-segment 74HC595 chain: latch | out |
| 5 | `PIN_SEG_SCK` | 7-segment 74HC595 chain: clock | out |
| 6 | `PIN_LAMP` | baby light | out, 1 = on |
| 7 | `BUTTON_PIN_UP` | UP button | in, 0 = pressed |
| 8 | `BUTTON_PIN_DOWN` | DOWN button | in, 0 = pressed |
| 9 | `BUTTON_PIN_MANUAL` | MANUAL button | in, 0 = pressed |
| 10 | `BUTTON_PIN_START` | START button (was GPIO28 on the old PCB: wired over) | in, 0 = pressed |
| 11 | `PIN_SSR` | heater SSR | out, 1 = on |
| 12 | `HEADER_I2C_SDA` | header bus, i2c0 SDA, 200 kHz: ADS1115 0x48, EEPROM 0x52 (on the babywarmer PCB) | I2C |
| 13 | `HEADER_I2C_SCL` | header bus, i2c0 SCL | I2C |
| 14 | `BOARD_I2C_SDA` | local bus, i2c1 SDA, 400 kHz: FRAM 0x50, RTC 0x51 (on the cpu_rp2040 board) | I2C |
| 15 | `BOARD_I2C_SCL` | local bus, i2c1 SCL | I2C |
| 16 | `PIN_SSR_BARGRPH` | heater bargraph (PWM slice 0 A) | out, PWM |
| 17 | `PIN_HEATERSAFE` | mechanical safety relay | out, 1 = energised (the heater may run) |
| 18 | | free | |
| 19 | | free | |
| 20 | `PIN_TFT_LED` | TFT backlight | out, 1 = on |
| 21 | `PIN_TFT_RST` | TFT reset | out |
| 22 | `PIN_TFT_SCK` | TFT spi0 SCK | out, SPI |
| 23 | `PIN_TFT_MOSI` | TFT spi0 TX (MOSI) | out, SPI |
| 24 | `PIN_TFT_DC` | TFT data/command | out |
| 25 | `PIN_TFT_CS` | TFT chip select | out |
| 26 | `PIN_CURRENT_ADC` | heater current sense (ADC0) | in, analog |
| 27 | `BUTTON_PIN_LAMP` | LAMP button (was GPIO29 on the old PCB: wired over) | in, 0 = pressed |
| 28 | | free: kept for the 9P UART to other boards (UART0 TX) | |
| 29 | | free: kept for the 9P UART to other boards (UART0 RX) | |

The TFT pins (20-25) are the same for both panels, the 4" ST7796 and
the 1.8" ST7735. The ST7796 module's MISO and touch interrupt (PEN) are
not connected; its touch chip select (CS2) is tied to 3.3 V (touch unused).
The NTCs (skin, room) aren't on GPIOs: they're on the ADS1115, on the
header bus. Not in the firmware: the old PCB's own RP2040 (RUN held low).

### RTC (PCF8563T)

- **Voltages:** the clock keeps time down to about **1.0 V**. The I2C
  interface needs at least 1.8 V, but that only matters while the board
  is powered, and then VDD comes from 3V3 anyway.
- **VL flag** (bit 7 of the seconds register): set when VDD has dropped
  below about 0.9 V, i.e. the time can't be trusted. Expect it on first
  power-up of a new board, or after the backup cap ran flat. Writing the
  time (`set`) clears it. A clear VL after a power-off means the backup
  held.
- **First power-up contents are garbage:** the first board woke up at
  `2000-12-14 06:02:20` (random registers), and `control_2` read
  `0x80`/`0xc0`: bits 7–6 are unused and come up random. The
  alarm/timer bits (AF, TF, AIE, TIE) were 0. A driver should write
  `control_2` explicitly at init, not trust its power-on value.
- **CLKOUT is on by default** (32.768 kHz square wave on its pad). The
  pad isn't wired to anything, so a driver should switch it off
  (register `0x0D` = `0x00`): it costs extra backup current for nothing.
- **INT and CLKOUT** are on pads only, not connected to a GPIO yet. A
  wire to a free GPIO later makes RTC alarms/timer interrupts possible.
- Bring-up result (2026-11-11): found at `0x51`, ticking, `set` works
  and clears VL. Kept the time over 15 minutes unplugged on the
  supercap (charged to ~1.8 V at the time), with VL still clear.

### RTC backup supercap

- **Circuit:** follows the PCF8563 application note, which uses 1 F. This
  board uses **10 F / 3 V** instead (that's what was at hand): charged
  from 3V3 through **220 Ω + 1N4007** in series, the cap sitting directly
  on the PCF8563's VDD. The diode does two jobs: its drop keeps the cap
  at or below its 3 V rating (it ends up around 2.8–2.9 V, as the drop
  shrinks at low current), and it blocks the cap from discharging back
  into the 3V3 rail when the board is off.
- **Charging takes hours:** RC = 10 F × 220 Ω = 2200 s (~37 min), and the
  tail is slower still as the diode drop falls off. Initial charging
  current is about 15 mA from 3V3. Don't judge the backup until the cap
  is fully charged.
- **The cap is useful well before it's full:** since the clock runs down
  to ~1.0 V, a cap at 1.8 V already backs up the RTC. Each extra volt
  just buys more time.
- **How long it lasts:** the PCF8563 draws about 0.25 µA in backup (with
  CLKOUT off). 10 F from 2.9 V down to 1.0 V is ~19 C, which on paper is
  years. In practice the supercap's own leakage dominates, so expect
  weeks to months. Measure it rather than trusting the estimate: power
  off, wait, power on, `rtc`, check VL.
- 10× the application note's capacitance means 10× the charge time and
  roughly 10× the backup time.

The cpu_rp2040 repo started fresh (2026-11-10). picoos's history up to
there lives in its own repo, at commit `89c16e5`.

## Building

Same toolchain setup as picoos (Slackware paths, adjust for your system):

```sh
export PICO_SDK_PATH=/home/leon/pico/pico-sdk
export PICO_TOOLCHAIN_PATH=/home/leon/pico/pico-sdk/toolchain/gcc-arm-none-eabi-10.3-2021.10
export CMAKE_FIND_ROOT_PATH=$PICO_TOOLCHAIN_PATH
export CMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER
export CMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY
export CMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY

mkdir -p build && cd build
cmake ..                              # config cpu_rp2040, the default
make -j$(nproc)
```

Another config: `cmake -DPLAN2040_CONFIG=<name> ..` in a build directory
of its own (e.g. `build-babywarmer`); switching configs in one build
directory needs `rm -rf build` first.

Flash a `.uf2` the usual way (hold BOOTSEL, plug in USB, copy the file),
or from a running plan2040: `echo bootsel > /dev/reboot`.

Two firmwares come out of one build:

- `build/plan2040.uf2`: the OS (below)
- `build/bringup.uf2`: the board's test (further below)

The PC tests: `make -C tests/host check` (see
[`tests/host/README.md`](tests/host/README.md)), and for 9P with the PC
(`tools/p9pc` and the board's 9P code together, on pseudo-terminals;
Linux, Python 3): `make -C tests/pc check` (see `tests/pc/Makefile`).

### Several boards on one PC: fixed names for their consoles

Each board's USB serial console is `/dev/ttyACM0`, `ttyACM1`, ... in the
order the boards come up, so after a restart two boards can swap
numbers and the terminal talks to the wrong one (seen 2026-11-25 with
two boards joined by `/dev/eia0`). Every board has its own USB serial
number (the flash chip's unique ID; its last 4 hex digits are the
board's fallback `/dev/sysname`), so:

```sh
ls -l /dev/serial/by-id/          # usb-Raspberry_Pi_Pico_<serial>-if00 -> ../../ttyACMn
```

and a udev rule gives each board a name of its own, here for the two 9P
test boards (`alpha`, `beta`):

```
# /etc/udev/rules.d/99-plan2040.rules
SUBSYSTEM=="tty", ATTRS{idVendor}=="2e8a", ATTRS{serial}=="E665B8388773B729", SYMLINK+="alpha"
SUBSYSTEM=="tty", ATTRS{idVendor}=="2e8a", ATTRS{serial}=="E665B83887439A27", SYMLINK+="beta"
```

```sh
sudo udevadm control --reload-rules && sudo udevadm trigger
minicom -D /dev/alpha             # or: tio /dev/alpha
```

`2e8a` is Raspberry Pi's USB vendor ID. In BOOTSEL mode the name is
gone (the board is a USB drive then) and comes back when it boots.
minicom drops the connection when a board restarts; `tio` reconnects by
itself.

## Source tree and configs

One tree for every board and every firmware (TODO.md idea 3, restructured
2026-11-21). The layers, from the same-everywhere core outwards:

| Directory | What | Same on every board? |
|---|---|---|
| `kernel/` | scheduler (`task`), files and devices (`fs`), programs table (`prog`), `klog`, the shell (`shell.cpp`), its pipelines and jobs (`jobs`), `main.cpp` | yes |
| `fs/` | filesystems and stores: `framfs` (the FRAM filesystem), `hours` (hour counters) | generic |
| `dev/` | devices, one file each: `dev/<name>.cpp` | generic, picked per config |
| `prog/` | programs, one file each: `prog/<name>.cpp` | generic, picked per config |
| `drivers/` | chips: `pcf8563` (RTC), `fm24cl64` (FRAM), `at24c` (24C256/512 EEPROM), `ads1115` (ADC), `buttons` (debounce); a driver is `drivers/<name>.cpp` (or `drivers/<name>/<name>.cpp` for one with files of its own). Every driver follows [`drivers/README.md`](drivers/README.md): bus and address from `board.h`, timeouts, a reason on failure, never waiting for the chip | generic, picked per config |
| `boards/<board>/` | `board.h` (pin map, buses, each chip's bus and address, FRAM layout), `board.cpp` (`board_init()`, `board_pins_init()`) | one per board: `cpu_rp2040`, `babywarmer` |
| `boards/bringup.cpp` | the board test, for every board (from its `board.h`) | yes |
| `scripts/` | built-in scripts, plain files: `boot` | generic, picked per config |
| `configs/<name>.cmake` | one firmware: board, devices, programs, sizes: `cpu_rp2040`, `babywarmer` | one per firmware |
| `apps/<app>/` | an application's own `dev/`, `prog/`, `scripts/` and other sources: babywarmer (step 3), gateway (later) | per application |
| `tests/host/` | PC tests | |
| `tests/pc/` | PC tests of 9P with the PC: `p9pc`, mounts, `/n/pc`, hops (a fake board on pseudo-terminals) | |
| `tools/` | programs for the PC: `ntclut` (check an NTC calibration text before it goes to the board) | |

A config is a short list, Plan 9 kernel-config style. From
[`configs/cpu_rp2040.cmake`](configs/cpu_rp2040.cmake):

```cmake
set(PLAN2040_BOARD   cpu_rp2040)
set(PLAN2040_DEVS    led lamp buttons rtc uptime cputemp reboot fram mem hours cron cons)
set(PLAN2040_PROGS   cat echo label thresh hyst toggle adjust follow select date uptime
                     wc grep headtail tee hexdump remember cpmv rm fsck mkfs df ls)
set(PLAN2040_SCRIPTS boot)
set(PLAN2040_FS      framfs hours)
set(PLAN2040_DRIVERS pcf8563 fm24cl64 buttons)
set(PLAN2040_SIZES   MAX_JOBS=20 STAGE_BUF=4096 PROG_MAX=48 FS_MAX_DEVICES=64 TASK_MAX=32)
```

How it's built:

- The names are files: `led` in `PLAN2040_DEVS` is `dev/led.cpp`, `cat`
  in `PLAN2040_PROGS` is `prog/cat.cpp` (a file can hold more than one
  program: `headtail` is `head` and `tail`, `cpmv` is `cp` and `mv`). A
  name without a file stops `cmake` with a message.
- **An app** (`set(PLAN2040_APP babywarmer)`) adds `apps/<app>/dev/`,
  `prog/` and `scripts/`: every name is looked up there first, then in
  the generic `dev/`, `prog/`, `scripts/`. An app's file of the same name
  shadows the generic one (cmake says so), like a Plan 9 `bind`. The
  app's other sources (a screen, a table) go in `PLAN2040_APP_SRC`,
  relative to `apps/<app>/`, and its headers are found from there.
- `PLAN2040_SCRIPTS` names the built-in scripts (see "Scripts").
- CMake writes `build/conf.cpp` from the lists, the way Plan 9's
  `mkdevc` builds a kernel's device table from its conf file: one
  `conf_register()` that calls `dev_<name>_register()` and
  `prog_<name>_register()` in the config's order. `main.cpp` calls
  `board_init()`, then `conf_register()`, then starts the shell; it knows
  nothing about any board or device.
- Order matters: it's the order `ls` lists them, and the order they
  start in (`fram` mounts `/fram` before `hours` reads the FRAM's system
  area, `rtc` comes before `cron`).
- The sizes are compile definitions for every file; each header has the
  same value as its default, so a config only needs the ones it changes.
  `MAX_JOBS` is 1..32; every job slot is a task, so `TASK_MAX` must hold
  the job slots plus the other tasks (on cpu_rp2040: shell, hours,
  cron = 23 of 32).
- The banner says which board: `plan2040 on cpu_rp2040`
  (`PLAN2040_BOARD`).
- Chosen at compile time, not detected at start-up: pins can't be probed
  safely, and a Pico W's wifi needs other SDK libraries. A config may set
  `PICO_BOARD` (it's read before the SDK).

**Buses and chips are a fact of the board** (decided 2026-11-21), so
`board.h` names each I2C bus and, per chip, its bus and address:
`FRAM_I2C` + `FRAM_I2C_ADDR`, `RTC_I2C` + `RTC_I2C_ADDR`, and on
babywarmer also `ADS1115_I2C`, `EEPROM_I2C` (+ `EEPROM_SIZE`,
`EEPROM_PAGE`). Drivers take them from there, so the same driver works
whichever bus a chip sits on. `board_i2c_init()` starts every bus.

| Board | Bus | Pins | Chips |
|---|---|---|---|
| cpu_rp2040 | local, i2c1, 400 kHz | GPIO14/15 | FRAM 0x50, RTC 0x51 |
| babywarmer | local, i2c1, 400 kHz | GPIO14/15 | FRAM 0x50, RTC 0x51 (on the cpu_rp2040 board) |
| babywarmer | header, i2c0, 200 kHz | GPIO12/13 | ADS1115 0x48, EEPROM 0x52 (on the babywarmer PCB) |

babywarmer is the cpu_rp2040 board wired in as the CPU of the old
babywarmer PCB (TODO idea 3, "The babywarmer_v1 hardware hack"); the
next PCB is the same without the wires (the same GPIOs, the same
firmware). It was called babywarmer_v1 until 2026-12-05 (the test log
below keeps that name).
Build it in its own directory:

```sh
mkdir -p build-babywarmer && cd build-babywarmer
cmake -DPLAN2040_CONFIG=babywarmer ..
make -j$(nproc)
```

**The babywarmer app** (`apps/babywarmer/`, from picoos @ 89c16e5) comes
in step by step (TODO idea 3, steps 3c-3g). So far the sensors (3c),
the outputs (3d), the control (3e) and the TFT (3f):

| Device | | |
|---|---|---|
| `/dev/skintemp` | read | Skin temperature, °C (`36.5`): the skin NTC on ADS1115 channels 0-1. Answered at once from the background sampling (below). When there's no fresh reading: `/dev/skintemp: ADS1115 (0x48, header bus) not answering`. |
| `/dev/ambient` | read | Room temperature, °C: the room NTC on channels 2-3. Same. |

**Background sampling** (`apps/babywarmer/ntcadc.cpp`, since 2026-11-23):
the "adc" kernel task keeps the ADS1115 converting, skin and room in
turn, each about every 100 ms, and never waits for a conversion (our own
driver, `drivers/ads1115.cpp`). Measured on the PC (`adctest`): ~1.3 % of
the CPU; a change shows within ~70 ms. When the chip stops answering it
tries again once a second (a stuck bus then costs ~1 % of the CPU, the
panel stays quick), the devices fail after 1.5 s with the reason (one
glitch never shows), and they're back within a second of the fix.
picoos converted on every read and waited ~8 ms for it, ~16 % of the CPU
with the boot script's readers.
| `/dev/current` | read | Heater current sense, raw ADC counts 0..4095 (GPIO26, 8 samples averaged). |
| `/dev/heater` | read/write | Heater power 0-100 % (`25`, `50.5`; `on` = 100, `off` = 0; clamped). Time-proportional: the SSR (GPIO11) is on for that share of every 15 s window, switched by the `tpo` kernel task every 100 ms; the bargraph (GPIO16, PWM ~3 kHz) shows it. Reading gives what's applied. Heats only with the safety relay energized. |
| `/dev/heater/ssr` | read | The SSR right now and how long it has been so, in ms: `on 1300`, `off 200`. What the heater-current check judges. |
| `/dev/relay` | read/write | The mechanical safety relay (GPIO17): `on` = energized, the heater may run; `off` = released. |
| `/dev/alarm` | write | Buzzer (GPIO0) + alarm LED (GPIO1): `on` both, `muted` LED only, `off` neither. |
| `/dev/seg7big`, `/dev/seg7small` | write | The two 3-digit displays: a number, up to 3 digits right-aligned, `.` lights the dot after the middle digit (`36.5`). More digits: the first three show. The letters `S` (as a 5), `E` and `n` count as digits: `ledwire` writes `SEn` while the skin sensor can't be read (2026-12-11); so does `-` (the middle segment): `-2.5` (2026-12-14; before, the minus was skipped and an ice bath showed 2.5). No digits (e.g. `echo off`): blank. |
| `/dev/seg7big/blink` | read/write | `on`: the big display blinks its value (0.5 s on, 0.5 s off; the "seg7" task); `off`: steady. `ledwire` sets it in safe, with `SEn` while the skin sensor can't be read (also in none, which used to be blank), and in auto while the skin reads 0.5 °C or more above the setpoint (until 0.3 °C or less), or 0.5 °C or more under it once the warm-up has reached it (`/dev/guard/under`, 2026-12-10). |
| `/dev/leds`, `/dev/leds/<name>` | write; read/write | The 7 front-panel LEDs (`aut warm low high fail chk man`): `echo "man on" > /dev/leds`, or `echo on > /dev/leds/man`. |

Every output is off at power-up (`board_pins_init()`: SSR off, relay
released, buzzer silent) and changes only by a write to its device; the
7-segment displays and LEDs light up for a 1 s lamp test at boot.

The control, as devices that hold values and programs that run as jobs
(all from picoos, see the comments in each file for the details):

| Device | | |
|---|---|---|
| `/dev/setpoint` | read/write | Skin setpoint, 30.0-37.0 °C; UP/DOWN go by the stops .0 .2 .4 .5 .6 .8 (at most 0.2 °C a step, as IEC 60601-2-21 allows, with 36.5 reachable; `adjust`'s list of stops; 0.1 until 2026-12-01), default 35.0 (at most 37.0 since 2026-12-01, users; the 3 s hold of UP up to 39.0 is gone). |
| `/dev/setpoint/raised` | read | How many times the setpoint was raised by 2 °C or more (counted 5 s after the last press): `warmer` boosts again if the skin is more than 3 °C below it, and the guard watches that as a warm-up. |
| `/dev/heaterauto` | read/write | `on` = auto (the PID), `off` = manual (`/dev/percent`). Starts `off`. Every switch to manual sets `/dev/percent` to 10 (the field warmer's customer request). |
| `/dev/percent` | read/write | Manual heater power, 0-80 (the field warmer's maximum), default 10. |
| `/dev/pid/kp`, `ti`, `td` | read/write | The PID's tuning (3.0 %/°C, 200 s, 5 s), read by `warmer` every second. |
| `/dev/pid/min`, `max`, `outmax`, `band` | read/write | The PID's part around the feed-forward within `min`..`max` (-35..+50 %), the total at most `outmax` (100 %); the integral only moves while the skin is within `band` (1.0 °C) of the setpoint. |
| `/dev/pid/integral`, `ff` | read | What `warmer` uses now: the integral and the feed-forward, 3.5 % per °C of (setpoint − room) (`feedforward.h`; 48 % at 37.3 °C in a 23.4 °C room; the room sensor down: the last room for 10 minutes, then 24 °C). |
| `/dev/state` | read/write | The phase: `idle boost coast pid safe` (written by `warmer`). |
| `/dev/autopower` | read/write | The power auto mode asks for (from `select`; in safe, what the guard heats with). |
| `/dev/alarm/heater`, `temphigh`, `templow`, `sensor`, `room`, `check` | read/write | The alarm conditions (written by the guard): `off`, `warn: <why>` (the LEDs and the TFT show it; `temphigh` also beeps every 5 s, `alarm -w`; `templow` never sounds: the boot script leaves it out of `alarm` (users, 2026-12-10); `sensor` beeps once as it starts, `alarm -1`) or `on: <why>` (the continuous buzzer too, except `templow`). `temphigh`/`templow`: the skin 1 °C off the setpoint warns, 2 °C alarms (below); `temphigh` only with the skin above 35.5 °C. `sensor`: `warn` in safe, `on` in none. `room`: the room sensor down in auto, `warn` (CHK only). `check` is manual mode's "check the baby". Reasons, e.g.: `on: no current while switched on (element, fuse or SSR?)`, `on: current while switched off (SSR stuck on?), relay held off`, `on: skin 24.0 C, more than 3 C below the setpoint for 20 s (sensor off the baby?)`. |
| `/dev/guard` | read | The guard's verdict on the skin reading, with the reason: `ok`, `safe: <why>`, `none: <why>` (see "The guard" below). |
| `/dev/guard/under` | read | `on` while the skin is 0.5 °C or more under the setpoint (until 0.3 °C), with LOW's quiet rules: auto with a trusted reading, the warm-up reached (within 0.8 °C), not in the coast, the setpoint steady for 10 min. `ledwire` blinks the big display on it. |
| `/dev/guard/blind` | read/write | Seconds since the last "blind" heat (the warm-up's boost, or safe/none in auto, lasting a minute or more), `none` if none yet. Within 5 minutes of it a new start of auto (a power cycle, or MANUAL twice) goes to safe instead of a new boost. The resume saves it in `/fram/resume` and writes it back after a power cut. |
| `/dev/heater/limit` | read | The guard's say over the heater: `cap 100.0` (the jobs' power, at most that) or `set 39.0` (the guard's own power, whatever the jobs ask). |

| Program | What it does |
|---|---|
| `warmer` | the skin control, the field-tested `warmer.cpp`'s state machine, once a second: idle (manual) → boost (80 %) → coast (0 %, 45 s) → pid (feed-forward for the room + PID, at most 100 %); back to boost when the setpoint is raised by 2 °C or more and the skin is more than 3 °C below it; `safe` while the guard says so, then back to the PID from the power in use. Its output is the auto power: `warmer > /dev/autopower &` |
| `alarm <cond...>` | buzzer + alarm LED from the conditions; MUTE silences the buzzer for a minute |
| `ledwire` | the front-panel LEDs from mode, phase and alarms |
| `monitor` | one status line, for `watch`: the field warmer's columns (`state setp skin amb heat low high curr fail warn pid_i pid_pm`, plus `ff`), so logs compare with the April 2026 field logs |

**The TFT**: the babywarmer screen, one of two panels with the same
pins, chosen when building (`-DBABYWARMER_TFT=st7796`, the default, or
`st7735`; one uf2 per panel, a build directory each, e.g.
`build-babywarmer-st7735`): the 4" ST7796 (480×320 landscape, since
2026-12-05) or the 1.8" ST7735 (160×128). Each is a blackbox copy of
Leon's repo of that name, in `apps/babywarmer/tft/st7796/` and
`tft/st7735/` (see `tft/README.md`), with the same `display.h`. Icons
for FAIL, ALARM, SENSOR and the mode, the heater bar, a baby face (ok,
cold, hot or none), and the APGAR clock (START: start, pause, continue;
held 2 s: reset), or a 21×16 text console. The ST7796 also shows the
setpoint in auto mode, and the heater power as a bargraph and big
number (in manual mode in the setpoint's place).

| Device | | |
|---|---|---|
| `/dev/tft/aut`, `man`, `chk`, `low`, `high`, `fail` | read/write | The screen's conditions, `on`/`off` (`tftwire` sets them from the same sources as the LEDs). |
| `/dev/tft/face` | read/write | The baby's face: `cold`, `warming`, `ok` or `hot`. `tftwire` sets `warming` during the warm-up's boost (the ST7796: the neutral baby with WARMING UP; the ST7735: its cold face; 2026-12-10), `none` in the coast after it (heater 0 %: the neutral baby without the text), after that from the skin vs the setpoint (more than 1 °C below or above, 0.2 °C hysteresis; `hot` only with the skin above 35.5 °C, else `ok`), not from the alarms, so it shows how warm the baby is; `none` (no face, st7735's `BABY_NONE`) in manual and while the guard doesn't trust the reading. |
| `/dev/tft/heater` | read/write | The heater bar, 0-100. |
| `/dev/tft/setpoint` | read/write | The setpoint, e.g. `36.5` (`none` or `0`: `--.-`); `tftwire` copies `/dev/setpoint`. The ST7796 shows it in auto mode, steady (no blinking while it's set); the ST7735 has no room for it. |
| `/dev/tft/panel` | read | `st7796` or `st7735`: the panel this firmware is built for. |
| `/dev/tft/apgar`, `apgarreset` | read/write | Pulses (`on` for a tick) the display edge-detects: `apgar` starts, pauses or continues the APGAR clock (a paused clock blinks); `apgarreset` sets it to 00:00, stopped. `tftwire`: START's short press (on release) and START held 2 s. |
| `/dev/tft/mode` | read/write | `graphical` (the warmer screen) or `text` (the console). |
| `/dev/tft/backlight` | read/write | `on` / `off`. The 4" panel is dark from power-up until written (the boot script lights it once the hours are on the text screen), lit after the next redraw so what was written before is on screen; nothing lit it 10 s after the display started (a `/fram/boot` without the line): lit anyway, `tft: backlight on by itself` on the console. The 1.8" panel is lit from power-up, as before. |
| `/dev/tft/seek`, `text`, `clear` | write; read/write; write | Text mode: cursor row 0-15, a line at the cursor (then the next row), clear the screen. `echo Heater: 42 > /dev/tft/text`. |

`tftwire` feeds the screen; the `tftflush` kernel task redraws it every
20 ms (a task, not a job, so `kill` can't freeze the screen). `run tftmon`
(`apps/babywarmer/scripts/tftmon`) shows ten values on the text console
once, `loop tftmon` every second; `echo graphical > /dev/tft/mode` goes
back. `scripts` lists both built-in scripts. At power-up the boot script
shows the machine hours for 2 s on the text console's first line
(`hours = 1234:30`, from `/dev/hours`) and two lines lower the release (`version = v1.0`, `/dev/version/release`), then the warmer screen; its jobs
already run meanwhile (since 2026-12-09). The 4" panel stays dark until
the hours are drawn (`/dev/tft/backlight`, 2026-12-10), so the warmer
screen no longer flashes by first.

**The guard** (`apps/babywarmer/dev/guard.cpp`, since 2026-11-24): all
of the heater's safety in one kernel task, once a second. `kill` can't
stop it and no boot script can leave it out: the control (phases, PID,
which power goes to the heater) is jobs, the safety isn't. It trusts
only hardware facts (skin, room, current, the SSR, the relay) and the
user's intent (setpoint, auto/manual), never what a job computed.

| `/dev/guard` | When (auto mode) | The heater |
|---|---|---|
| `ok` | the skin reading is used | the PID's power, as the jobs ask, at most 100 % |
| `safe: <why>` | the sensor fell off the baby (the skin fell > 0.08 °C/s for 3 s, or stays > 3 °C below the setpoint for 20 s); it was off from the start (< 0.3 °C rise in 5 min of warm-up, or after a setpoint raise with the skin more than 3 °C below); the skin reading fails; the control jobs are gone (nothing wrote `/dev/heater` for 10 s); or auto started again within 5 minutes of a boost or safe (a power cycle, MANUAL twice: no new boost) | **the guard's own power**: 90 % of the feed-forward for the setpoint and the last room seen, at most 55 %, whatever the jobs ask; one beep as it starts |
| `none: <why>` | no temperature at all (skin and room unreadable) | the guard switches to **manual** at that same power (else 10 %); UP/DOWN adjust it; the continuous buzzer |

Back to `ok` by itself: 2 minutes after the skin is within 3 °C of the
setpoint again (sensor causes), 5 s after a reading or the control is
back (hardware causes), then a new warm-up; from `none`, back to auto.
The guard also owns the relay (off at 3 °C over in auto, on when
heating), the heater-current check, the stuck SSR, the **check timer in
manual mode** (nothing watches the baby's temperature there, IEC
60601-2-21, as the GE Panda warmer: manual power above 25 % for 12
minutes sounds `/dev/alarm/check`; 3 more minutes unanswered switch the
heater off until MUTE) and the alarm files: `sensor` ("warn" in safe: one
beep; "on" in none: the buzzer), `room` ("warn", CHK only), `temphigh` and
`templow` (below). In manual the skin reading alarms nothing and cuts
nothing: the sensor is often elsewhere there. Each change is said once
on the console: `guard: safe: skin fell to 34.6 C in 3 s (sensor off the
baby?), heating 41 % from the room (24.8 C)`.

**Every threshold on the skin against the setpoint**, in one place
(auto, a trusted reading, unless said otherwise):

| Off the setpoint | What | Where |
|---|---|---|
| +0.5 °C (back at +0.3) | the big display blinks | `ledwire` |
| −0.5 °C (back at −0.3) | the big display blinks, with LOW's quiet rules (not in a warm-up, the coast, 10 min after a setpoint change; 2026-12-10) | guard (`/dev/guard/under`), `ledwire` |
| ±1 °C (back 0.2 inside) | HIGH/LOW warn: LED, TFT, a beep every 5 s (HIGH only: LOW never sounds, users 2026-12-10); the TFT face cold/hot (also during a warm-up). HIGH and hot only with the skin above 35.5 °C (back below 35.3; `hot.h`): below it isn't dangerous, however low the setpoint (2026-12-09); the face is ok instead | guard; `tftwire` (face) |
| ±2 °C (back 0.2 inside) | HIGH/LOW on: HIGH the buzzer (also above 35.5 °C skin); LOW its LED only | guard |
| −0.8 °C | a warm-up counts as reached: LOW (its LED) and the under blinking may come from then on | guard |
| −1 °C | the PID's integral only moves within 1 °C (`/dev/pid/band`) | `warmer` |
| −2 °C, falling > 0.08 °C/s for 3 s | safe (sensor off the baby) | guard |
| −3 °C | the boost ends (then 45 s coast); a setpoint raise further below boosts again; below it for 20 s: safe; within it for 2 min: back from safe | `warmer`, guard |
| +3 °C | the relay drops | guard |

**On purpose not as IEC 60601-2-21's deviation alarm** (an alarm at 1 °C off
the setpoint, gap c of 2026-11-24), from the users' feedback: HIGH sounds
only with the skin above 35.5 °C (2026-12-09), and LOW doesn't sound at all,
its LED and the blinking big display only (2026-12-10). Entering safe mode
still beeps once (`alarm -1 /dev/alarm/sensor`).

**The words files use to talk to each other.** These words are what one
part reads from another; changing one means changing its readers too:

| File | Words | Read by |
|---|---|---|
| `/dev/guard` | `ok`, `safe: <why>`, `none: <why>` | `warmer` (`ok`), `ledwire`, `tftwire`, the resume (`none`) |
| `/dev/resume` | `not yet ...`, `restored: ...`, `defaults: ...` | the guard (waits while `not yet`) |
| `/dev/alarm/<name>` | `off`, `warn: <why>`, `on: <why>` | `alarm`, `ledwire`, `tftwire`, `monitor` |
| `/dev/heaterauto` | `on`, `off` | nearly everything |
| `/dev/state` | `idle`, `boost`, `coast`, `pid`, `safe` | `select` (the small display), `ledwire` (WARM), `monitor` |
| `/dev/guard/blind` | seconds, or `none` | the resume (saves it, writes it back) |
Deliberately no cleverer plausibility checks (Leon: too many false
alarms, a ceiling fan already makes the heater work harder). Known
limit: a sensor lying on the mattress under the heater warms up and
isn't caught. The guard's decision acts in `tpo_apply()`, within 100 ms.

**What the nurse sees** (decided with Leon 2026-11-24; `ledwire` and
`tftwire` show it from `/dev/guard`, the boot script's `select` picks the
small display's value from `/dev/state`):

| | ok | safe | none |
|---|---|---|---|
| CHK LED, TFT SENSOR icon + triangle | off | on / blinking | on / blinking |
| big display | the skin temperature | **the reading, blinking**: shown, not trusted (it may be the room) | **blank**: no reading |
| small display | the setpoint (auto) or the manual % | the setpoint (the bargraph shows the power; until 2026-11-26 the power, which looked like manual) | the manual %, UP/DOWN adjust it |
| MODE (LEDs, TFT) | auto/manual | auto | **manual** (the guard switched) |
| buzzer | - | sounds, MUTE silences it for 1 min | the same |
| console | - | `guard: safe: <why>, heating N % from the room (T C)` once | `guard: none: <why>, manual at N %` once |

Putting the sensor back is all a nurse has to do: 2 minutes later the
warmer is back on skin control by itself (or MANUAL, to take over). A
text line on the TFT's warmer screen comes later, in the st7735 repo.

**The boot script** (`apps/babywarmer/scripts/boot`) wires the control
together: MANUAL toggles auto/manual, UP/DOWN adjust the
setpoint or the manual percent, `warmer` computes the auto power and
`follow` sends it or the manual power to `/dev/heater`, the displays
follow, `alarm` and `ledwire` show the alarms, and `tftwire` feeds the
TFT. `jobs` lists the 10 jobs it starts. Unlike other boards, the
babywarmer **never** lets `/fram/boot` replace it (`FRAM_BOOT=0` in its
config): a warmer in use always runs the tested wiring; on the bench
`run /fram/boot` runs a boot file by hand.

**The NTC table** (step 3g, 2026-11-24; `apps/babywarmer/ntclut.cpp`,
`dev/ntc.cpp`). Both NTCs (MF58 10k B3950, each in a Wheatstone bridge on
its own 3V3 LDO, see TODO "The NTC circuit") go through one table from
ADC code to temperature: one entry per 32 codes over the whole 16-bit
range (2048 entries, 0.01 °C, ~0.07 °C per step, linear in between), 4 KB
in RAM, so a reading never touches the bus. It's agnostic to circuit and
sensor (Leon's reason for a table): it's made from a **calibration
text**, and outside what's calibrated a reading fails with a reason
(`/dev/skintemp: code 31000 is outside the calibrated range (open or
shorted?)`), so the guard goes to safe instead of using a wrong number.

| File | |
|---|---|
| `/dev/ntc/lut` | write a calibration text: the table is made at once (or the write is refused with the reason), then written to the EEPROM and verified in the background (~1.6 s, page by page, the warmer running on), and put in use. Read: the text of the table in use, with what the generator did (`#=` lines). |
| `/dev/ntc/status` | which table is in use (`the EEPROM table`, `the built-in table (the EEPROM is empty)`), or how far a write is |
| `/dev/ntc/skin`, `/dev/ntc/room` | the raw ADC codes: what a calibration point needs |

Where the table comes from: the EEPROM (24C512, loaded at boot, with
checksums), or else the **built-in** one, made at boot from the bridge
and the MF58 datasheet curve (`ntc 10000 25 3950`): Leon's flash
fallback, accurate to ±0.005 °C against the physics, said once on the
console (`ntc: using the built-in table (the EEPROM is empty)`). A write
cut off by a power cut leaves "no valid table" (→ the built-in one), never
half a table.

A calibration text, one statement per line (`ntclut.h`):

```
# skin + room NTC, measured 2026-12-01 in water baths
bridge 3.3 47000 47000 10000   # supply V, R above the NTC, R above / below the reference
25118 0.0                      # ADC code (cat /dev/ntc/skin), reference thermometer C
0 25.0
-5625 35.0
-6521 37.0
-9497 45.0
```

With a `bridge` line and 3 or more points: a Steinhart-Hart fit through
the bridge (the PC test: 5 points with the reference thermometer off by
up to ±0.1 °C still give ±0.06 °C), valid 2 °C beyond the points. A
`bridge` and an `ntc <R25> <T25> <B>` line: the datasheet curve (`range`
says where). Points only (2 or more): a smooth, monotonic interpolation,
fully agnostic, but it needs more points (7 points left ±0.24 °C in a
10 °C gap). The calibration, step by step:

```
cat /dev/ntc/skin              # read the raw ADC code, NTC in the water bath next to your thermometer
                               # (repeat at e.g. 0, 25, 35, 37, 45 C and note code + temperature)
cat > /fram/ntc.pts            # type or paste the calibration text, end with ctrl-D:
  bridge 3.3 47000 47000 10000
  25118 0.0
  0 25.0
  -6521 37.0
  -9497 45.0
cp /fram/ntc.pts /dev/ntc/lut  # makes the table now; refused with a reason if the text is wrong
cat /dev/ntc/status            # "writing ..." then "the EEPROM table"
cat /dev/ntc/lut               # your text back, plus the #= lines: method, coefficients, error per point
cp /dev/ntc/lut /fram/ntc.pts  # back out, to add a point and write again
```

When it's written, it's the board's calibration: nothing writes the
EEPROM by itself, so an empty EEPROM means "not calibrated" (the
built-in table) and a valid table means someone calibrated this board.
The write takes ~1.6 s in the background, the warmer running on; it's
read back, then put in use, no reboot. No points yet? Write the datasheet
curve to the EEPROM the same way: `bridge 3.3 47000 47000 10000`, `ntc
10000 25 3950`, `range -5 60`.

Check a calibration text on the PC first: `tools/ntclut` runs the same
generator as the board, so what it prints is what the board will make.

```
make -C tools/ntclut
tools/ntclut/ntclut ntc.pts              # the #= lines (error at each point, valid range),
                                         # then the ADC code at each whole degree
tools/ntclut/ntclut -c -6521 0 ntc.pts   # the temperature for these codes
```

A text it refuses, it says why (`ntclut: ntc.pts: line 1: bridge <supply
V> ...`), exit status 1. Send the board your own text (`ntc.pts`), not
what `ntclut` printed: the per-degree table is comments, but it would use
up the 1 KB a `/fram` file has. `tools/ntclut/example.pts` is an example.

(Until 2026-11-24: picoos's `ntc_lut.h`, recalibrated 2026-08-30 for a
substitute NTC that wasn't an MF58, with a floor at 22.9 °C and a
wrap-around above code 21742.)

**The field warmer's control, back** (TODO idea 3, step 5,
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

Still to come: the gateway app (postponed).

## plan2040

Same kernel, shell and generic programs as picoos; the babywarmer-
specific parts (heater, NTC sensors, 7-segment, TFT, PID/phase/alarm
wiring) stayed behind for now (they come back as `apps/babywarmer`).
New: the cpu_rp2040 board's own devices and more small Unix-style
programs. Small commands, many of them, each doing one thing.

Connect a USB serial terminal; type `help` for the builtins, the grammar
and the commands most often looked up (`echo bootsel > /dev/reboot` to
reprogram, setting the clock, `mkfs`, ...), `ls` for every device and
program.

```
stage [| stage ...] [< path] [> path | >> path] [&]
stage := program [arg...]
```

At every power-up the built-in `boot` script prints the date and wires
the LAMP button to the lamp output, as on babywarmer
(`toggle /dev/buttons/lamp /dev/lamp &`).

### Devices (`/dev/...`)

| Device | R/W | What it does |
|---|---|---|
| `/dev/led` | read/write | The on-board LED (GPIO1). `on`/`off`. |
| `/dev/lamp` | read/write | The lamp output (GPIO6, babywarmer's baby-light). `on`/`off`. Active-low for now (`PIN_LAMP_ON` in `boards/cpu_rp2040/board.h`). |
| `/dev/beep` | read/write | The buzzer (GPIO0, an active buzzer: one tone). Write `on`, `off`, or `1`-`9`: that many short beeps (150 ms on, 150 ms off), timed in the background; the write returns at once. Read: `on`, `off` or `beeping`. `cal -r` beeps twice for an appointment. |
| `/dev/buttons` | read | Names of all buttons pressed since the last read, read-and-clear. |
| `/dev/buttons/<name>` | read | One button (`up`, `down`, `mute`, `manual`, `start`, `lamp`): `1` if pressed since the last read, else `0`. |
| `/dev/rtc` | read/write | The RTC: `YYYY-MM-DD HH:MM:SS`. Write the same format to set it. A clock that lost its time (VL: its backup supercap ran flat, after about a month without power) is restarted at boot at 2026-01-01 00:00:00, said once on the console: a wrong date matters little, a running clock matters. |
| `/dev/rtc/vl` | read | `on` if the RTC time can't be trusted (backup ran flat), else `off`. |
| `/dev/uptime` | read | Seconds since boot. |
| `/dev/version` | read | The firmware version, e.g. `LH20261130-c574748`: LH, the date of the last commit and its short hash, `+` when built with uncommitted changes (`cmake/version.cmake`, at every build). The boot banner shows it too: `plan2040 on babywarmer, LH20261130-c574748`. |
| `/dev/version/release` | read | The release, readable at a glance: the last release tag (`v1.0`) exactly on it, `v1.0+3` three commits after it, `*` at the end for uncommitted changes, `dev` before the first tag (`cmake/version.cmake`, `git describe`; only tags `v<digit>...` count). A release: tag the tested commit and push the tag, `git tag v1.0 && git push origin v1.0`, then rebuild. The babywarmer's power-up screen shows it (2026-12-10). |
| `/dev/cputemp` | read | RP2040 die temperature, °C (rough, a few degrees). Each read averages 16 ADC samples. |
| `/dev/reboot` | write | `now` reboots, `bootsel` reboots into the USB bootloader. |
| `/dev/sysname` | read | This board's name: the first word of `/fram/sysname` (`echo alpha > /fram/sysname`), else `rp-` and the last 4 hex digits of the flash's unique ID (the USB serial number). Other boards will find it as `/n/<name>` over 9P. |
| `/dev/eia0` | read/write | UART0, the link to another board (TX GPIO28, RX 29, CTS 18, RTS 19, crossed; 1 Mbaud, RTS/CTS on). Write: sends the bytes. Read: what has arrived since the last read, never waits (`cat /dev/eia0 > /dev/cons &` shows it as it comes). Plan 9's name for a serial port. |
| `/dev/eia0ctl` | read/write | Read: `b1000000 m1 cts on rx … tx … overrun … framing … break … dropped …`. Write `b<speed>` (both boards the same) or `m1`/`m0` (flow control on/off). |
| `/dev/9p` | read | 9P between boards and with the PC: for each link (`/dev/eia0`, `/dev/usb9p`) whether it's served (`serve`), the open files and the frame counters; what this board imported (`/n/beta up`, or down for how long). |
| `/dev/usb9p` | read/write | The second serial port in the USB cable (cpu_rp2040, since 2026-12-02), for 9P with the PC: on Linux `/dev/<board>-9p` (the udev rule, interface 02). A byte pipe as `/dev/eia0`: read gives what has arrived, never waits; write sends, or says in words that no program on the PC has the port open. `serve /dev/usb9p` takes it for 9P (see [The board's files on the PC](#the-boards-files-on-the-pc-p9pc)). |
| `/dev/usb9pctl` | read | `open yes waiting … rx … tx …`: whether a program on the PC has the 9P port open, the bytes arrived but not read yet, and the byte counters. |
| `/dev/sysstat` | read | How busy the board is, one item per line: `jobs <in use> <of>`, `uptime`, `busy` (% of the last second in tasks), `slowest <us> <task>` (the longest task call in the last 10-20 s), `links`, `import ... up\|down`, `fram <free> <of>`. See [How busy a board is](#how-busy-a-board-is-devsysstat-devtasks). |
| `/dev/tasks` | read | Every scheduler task: its period, how often it ran, its longest call since boot (us). |
| `/proc/...` | read/write | The job slots as files (Plan 9's `/proc`): `clone`, and per job `N/ctl`, `cmd`, `status`, `out`. See [/proc](#proc-the-jobs-as-files). |
| `/fram/<name>` | read/write | Files on the FRAM, see [Files on the FRAM](#files-on-the-fram-fram). |
| `/dev/fram` | read | The raw FRAM chip, all 8 KB, filesystem structures included. Read-only. Use `hexdump`. |
| `/dev/mem` | read | RP2040 memory by address (offset = address): boot ROM `0x0`, flash `0x10000000`, RAM `0x20000000`. Anything else is refused (no crash). Read-only. Use `hexdump`. |
| `/dev/hours` | read | Power-on hours, `hours:minutes` (e.g. `1234:30`), or `corrupt`/`error`. See [Hour counter](#hour-counter-devhours). |
| `/dev/hours/status` | read | `ok`, `new` (started at 0 this boot), `corrupt` or `error`. |
| `/dev/hours/ctl` | write | `set H:MM`: deliberately set or reset the counter. |
| `/dev/cron` | read/write | `on`/`off`: whether `/fram/crontab` lines run. `on` at power-up. See [cron](#cron-framcrontab). |
| `/dev/cons` | write | The console as a file (Plan 9's name): `echo hello > /dev/cons` prints on the terminal. |

### Programs (`bin/...`)

| Program | Usage | What it does |
|---|---|---|
| `ls` | `ls` | List every device and program. |
| `cat` | `cat [path]` | Read a device, or pass piped input through. |
| `echo` | `echo <words...>` | Print its arguments. |
| `date` | `date` | `/dev/rtc`, human-readable: `Wed Nov 11 22:18:00 2026`. |
| `uptime` | `uptime` | `/dev/uptime`, human-readable: `up 0d 01:02:03`. |
| `wc` | `wc [-l]` | Count lines, words, bytes of piped input (`-l`: lines only). |
| `grep` | `grep [-v] <text>` | Keep piped lines containing `<text>` (`-v`: not containing). Plain substring, no regex. |
| `head` | `head [n]` | First n lines (default 10). |
| `tail` | `tail [n]` | Last n lines (default 10). |
| `tee` | `tee <path>` | Write piped input to a device and pass it on. |
| `label` | `label <word...> <path>` | Words followed by a device's value: `label temp = /dev/cputemp`. |
| `thresh` | `thresh <n or path>` | Piped number `>=` threshold → `on`, else `off`. |
| `hyst` | `hyst <n or path> <band>` | Like `thresh` with a hysteresis band, heating polarity (`on` when below). |
| `toggle` | `toggle <button> <target>` | If the button was pressed, flip the target `on`/`off`. Run with `&`. |
| `adjust` | `adjust <gate> <on-target> <off-target> <step> [<off-step>]` | UP/DOWN steps whichever target the gate selects (by `<off-step>` for the off-target, if given). UP/DOWN repeat while held (after 0.5 s, every 0.15 s). Run with `&`. |
| `follow` | `follow <gate> <on-source> <off-source> <target>` | Copy whichever source the gate selects to the target. Run with `&`. |
| `select` | `select <state> <label>=<source> ...` | Output the source whose label matches the state device's value. |
| `ls` | `ls [-l] /fram` | List the files on a mount (`-l`: with sizes). |
| `rm` | `rm <path...>` | Remove files. |
| `cp` | `cp <from> <to>` | Copy a file, or a device's value into a file (at most 1 KB). `<to>` a mount (`/fram`): same name there. Refuses copying a file onto itself. |
| `fsck` | `fsck /fram` | Check the filesystem; frees blocks a power cut left behind, reports damaged files. Also runs by itself at every boot. See [fsck](#fsck-checking-the-filesystem). |
| `mv` | `mv <from> <to>` | Rename within `/fram`: only the name in the directory entry is rewritten (one write, no data copied). Replaces an existing `<to>`. Not for devices or between mounts (use `cp`, then `rm`). |
| `df` | `df` | Total, used and free space on every mount. |
| `mkfs` | `mkfs /fram` | Format: every file on it is gone. Never happens on its own. |
| `serve` | `serve [-r \| off] [/dev/eia0 \| /dev/usb9p]` | Answer 9P over a link: `/dev/eia0` (the other board; the default) or `/dev/usb9p` (the PC, `tools/p9pc`): all of this board's devices and `/fram` files, or read-only. Each link on its own: both can be served at once. Nothing is served until a `serve` line says so. Plan 9's `exportfs`. |
| `import` | `import /dev/eia0 \| /dev/usb9p [/n/<name>]` | The other board's files (`/dev/eia0`) or the PC's (`/dev/usb9p`, see [/n/pc](#the-pcs-files-on-a-board-npc)) here, one import per link, as `/n/<its /dev/sysname>` (or the name given): `cat /n/beta/dev/rtc`, `echo on > /n/beta/dev/lamp`. If it doesn't answer, says so; with a name given it mounts anyway and keeps trying every second (`/n/beta: ok again`). Plan 9's `import`. Writing a file that isn't there creates it; `rm`, `ls /n/beta/dev` (a directory ends in `/`), `mv` within a directory and `hexdump -s` of `/n/beta/dev/fram` work too. Not yet: hops through a board (`/n/alpha/n/beta`), serving part of the tree. |
| `cpu` | `cpu <board> <command line>`, `cpu <board> jobs`, `cpu <board> kill <n>` | Run a command line on another board (imported as `/n/<board>`), over its `/proc`; the output is `cpu`'s, so it pipes. A quoted `&` starts a background job there. See [cpu](#cpu-running-work-on-another-board). Plan 9's `cpu`. |
| `unmount` | `unmount /n/<name>` | Undo an `import`: `/n/beta` is gone, and `import` can run again. |
| `man` | `man [<name> [<part>]]` | The manual page of a program or device, from the PC (`/n/pc/files/man`): the whole story, with examples. `man` alone lists the pages. See [help and man](#help-and-man-two-levels-of-help). |
| `fmt` | `fmt [width]` | Rewrap piped text at word boundaries, 79 columns by default (an 80-column terminal without its own line wrap); an empty line is a paragraph break. `cat /n/pc/files/dra/john/3/16 \| fmt`. Plan 9's `fmt`, without its options. |
| `bible` | `bible [-v version] <book> <chapter>[:<verse>[-[<verse>]]]` | Look up the Bible, wrapped at 79 columns: `bible john 3:16`, `bible jn 3:16-18`, `bible ps 22`, `bible ps 118:50-`. The text is on the PC (`/n/pc/files/dra`). See [The Bible](#the-bible-bible). |
| `readings` | `readings [<date>\|+n\|-n] [<reading>]` | The day's readings at Mass: `readings` (today's list), `readings ev` (the Gospel's text, by `bible`), `readings +1` (tomorrow). The day files are on the PC (`/n/pc/files/readings`). See [The readings at Mass](#the-readings-at-mass-readings). |
| `cal` | `cal [[month] year]`, `cal -r` | A calendar: `cal` (this month, today as `[12]`), `cal 2027` (a year, three months across), `cal dec 2026`, `cal 12` (December this year). Weeks start on Sunday, the ISO week number in front of each row. Appointments in `/fram/calendar` (`2026-12-13 10:30 mass`, `12-25 Christmas` every year): days marked with `*`, a month's listed under it. `cal -r`: the ones due this minute, with beeps; for cron: `* * * * * cal -r > /dev/cons`. See `man cal`. |
| `vi` | `vi <file>` | A small screen editor (Bill Joy's vi, the first commands only): `h j k l` or the arrows move, `i a o` type, ESC stops, `x` and `dd` delete, `:w` `:q` `:q!` `:wq`. At most 16 KB. Only at the prompt. See `man vi`. |
| `calc` | `calc [word...]`, `calc -i` | A stack (RPN) calculator, HP48 style: `calc 3 4 +` prints 7, the stack is kept in `/fram/calc` (`calc 2 *` gives 14), `calc` alone shows it, `calc -i` a session. See [calc](#calc-a-stack-calculator). |
| `hexdump` | `hexdump [-s off] [-n len] [path]` | Hex + ASCII, `hexdump -C` layout, of a path or piped input. Repeated lines become `*`. See [hexdump](#hexdump). |
| `remember` | `remember <device> <file>` | Keep a file equal to a device: write the device's value to the file when they differ. Run with `&`. See [Settings that survive a power cycle](#settings-that-survive-a-power-cycle). |

Builtins (`help` lists them; they're not in `ls`, like `cd` isn't on
`$PATH`): `jobs`, `kill %<id>`, `sleep <ms>`, `run <name>`,
`loop <name>`, `scripts`, `watch <ms> <pipeline>`. Writing a file by
typing is `cat > <path>` / `cat >> <path>`, see [Writing a file:
`cat >`](#writing-a-file-cat-).

### /proc: the jobs as files

Since 2026-12-01 (cpu_rp2040): the job slots are files, as in Plan 9's
`/proc`. The same slots and numbers as the shell's jobs: job `[3]` is
`/proc/3`, and `kill %3` is `echo kill > /proc/3/ctl`. Served over 9P
like every other file, so another board can run work here; that's what
`cpu` will do (step 2).

| File | Read | Write |
|---|---|---|
| `/proc/clone` | a free job slot, reserved for you: `7` | - |
| `/proc/7/ctl` | `7` | `run <command line>`, as typed at the prompt (a trailing `&`: a background job); `kill` |
| `/proc/7/cmd` | the command line | - |
| `/proc/7/status` | `reserved`, `starting`, `running`, `running, failing: <why>`, `done`, `failed: <why>` | - |
| `/proc/7/out` | a run-once job's output | - |

```
% cat /proc/clone
7
% echo run cat /dev/sysname > /proc/7/ctl
% cat /proc/7/status
done
% cat /proc/7/out
alpha
% echo kill > /proc/7/ctl
```

- **Run once or in the background**: without `&` the line runs once
  (within 150 ms), its output kept in `out`; with `&` it's a background
  job, exactly as typed at the prompt, and `jobs` lists it.
- **One run-once job at a time** holds the output (4 KB); a second one
  is refused: `busy: one run at a time (job 7), try again`.
- **Nothing is left hanging**: a slot reserved but never given a `run`
  is freed after 60 s (and says so if you write to it later), a
  finished run-once job after 60 s (or at `kill`). A board that asked and then lost its link can't block slots.
- **Programs only**: builtins are refused in words
  (`sleep: a shell builtin, not a program`), so is a program that isn't
  there (`nope: not found (try 'ls')`) and `cat > path` (typing needs
  the prompt). Cron lines follow the same rules.
- **Nothing runs on the spot**: writing `ctl` only fills the slot; its
  own task runs it at the next tick. A write can arrive over 9P while
  the shell is inside a pipeline, waiting for the link.
- `jobs` shows `/proc` jobs that aren't background jobs too:
  `[7] cat /dev/sysname (done, /proc)`.

### The board's files on the PC (`p9pc`)

Since 2026-12-02 (cpu_rp2040, step 4): Linux mounts a board's files over
the second serial port in its USB cable. Linux has a 9P client in its
kernel (v9fs); `tools/p9pc` only carries the messages between Linux's
socket and the board's port, framed as the boards frame 9P (COBS + CRC).

```
alpha% serve /dev/usb9p
alpha: serving over /dev/usb9p

$ tools/p9pc /dev/alpha-9p /tmp/alpha.sock &
$ sudo mkdir -p /mnt/alpha
$ sudo mount -t 9p -o trans=unix,version=9p2000,dfltuid=1000,dfltgid=100 /tmp/alpha.sock /mnt/alpha
$ ls /mnt/alpha/dev
$ cat /mnt/alpha/dev/sysname
alpha
$ cp notes.txt /mnt/alpha/fram/
$ sudo umount /mnt/alpha
```

- **`tools/p9mount`** does it for one or more boards (2026-12-02):
  `tools/p9mount alpha beta` starts a `p9pc` for each (messages in
  `/tmp/p9pc-<board>.log`) and mounts `/mnt/alpha`, `/mnt/beta` with
  your own uid/gid; `tools/p9mount -u alpha beta` unmounts and stops
  them; `tools/p9mount -l` lists them. A failed mount shows `p9pc`'s last
  words (`beta doesn't serve (no serve line)`) and the hint.
- **Needs** the udev rule for `/dev/<board>-9p` (`99-plan2040.rules` in
  plan2040_ideas) and the board **straight into the PC**, no USB hub
  (TODO.md 7d). Plain Python 3, no extra packages.
- **`dfltuid`/`dfltgid`** make the files yours (`id -u`, `id -g`): plain
  9P2000 has no Unix user numbers.
- **Linux wants a server that takes 4096-byte messages**; the board takes
  4120 on this link (the UART between boards stays 1048) but still sends
  at most 1 KB of data per message (`iounit`), which Linux respects.
- **Both links at once**: `serve` on `/dev/eia0` (beta) and on
  `/dev/usb9p` (the PC) are independent, each with its own open files
  (`cat /dev/9p`).
- **When the board goes away** (unplugged, reset), `p9pc` closes the
  connection: the mount gives errors at once instead of hanging.
  Unmount, and mount again when the board is back; `p9pc` waits for it.
- **Errors**: Linux knows only its own list of error texts and shows
  any other as "Unknown error 526"; `p9pc` prints the board's words
  (except "file does not exist": Linux asks that all the time).
- **What Linux sends that boards don't**: `>` on an existing file is a
  wstat of length 0 and a new time first: length 0 empties a `/fram`
  file (a device or a `/proc` file: taken as is), times are taken and
  ignored (none kept yet). Other lengths, permissions, owners: refused.

### How busy a board is (`/dev/sysstat`, `/dev/tasks`)

Since 2026-12-03 (cpu_rp2040): every task call is timed by the scheduler
(`kernel/task.cpp`, in every build: two clock reads, about a
microsecond). Plan 9's `/dev/sysstat` is a row of numbers per CPU; this
one is one item per line, the name first, so `grep busy` picks a line:

```
alpha% cat /dev/sysstat
jobs 1 20
uptime 161
busy 0
slowest 25285 shell
links eia0 usb9p
import /n/beta up
import /n/pc up
fram 6720 7104
alpha% cat /dev/tasks
hours    1000 ms  runs 105  max 542 us
9p          1 ms  runs 105353  max 730 us
shell      30 ms  runs 3522  max 25285 us
...
```

- `slowest` names the task that held the board up longest lately: what
  to look at when a board feels slow (rule 1). It forgets a peak after
  10-20 s; `/dev/tasks` keeps each task's longest since boot.
- Another board's and the PC's: `cat /n/beta/dev/sysstat`,
  `cat /n/pc/dev/sysstat` (the PC: `jobs`, `uptime`, `load`, `files`
  free of total in `~/plan2040-pc`); on the PC `cat /mnt/alpha/dev/sysstat`.
- What a supervisor will read from every board (plan2040_ideas
  `IDEAS.md` section 3).
- **First measurements** (alpha, 2026-12-03): a `cpu pc date` holds the
  board up 25 ms (the whole round trip; every other task waits that
  long), a read from beta over the UART ~6 ms, answering a 9P request
  ~0.7 ms, background jobs under 0.1 ms; `busy 0`.

### The PC's files on a board (`/n/pc`)

Since 2026-12-02 (cpu_rp2040, step 6): the other direction over the same
USB port. `tools/p9pc` is also a 9P server, and a board imports the PC as
`/n/pc`, as it imports another board:

| Path | What it is |
|---|---|
| `/n/pc/dev/sysname` | `pc` |
| `/n/pc/proc` | the boards' own `/proc` (`clone`, `N/ctl`, `cmd`, `status`, `out`): `cpu pc ...` works unchanged |
| `/n/pc/files` | the folder `~/plan2040-pc` on the PC (made if missing): backups, logs, files bigger than 1 KB |

```
alpha% import /dev/usb9p /n/pc
/n/pc
alpha% cpu pc date
Wed Dec  2 23:36:23 +07 2026
alpha% cpu pc ls
cpu: pc: ls: not allowed on the PC (add it to ~/.config/p9pc/allow)
alpha% cp /fram/boot /n/pc/files/alpha-boot
```

- **Commands run only from a list you write**, `~/.config/p9pc/allow`,
  one command name per line (`#` comments). Empty or missing: none. It is
  read at every run, so an edit counts at once.
- **No shell**: plain words, and `|` between commands that are all on
  the list. `` ; & $ ` > < ( ) \ `` and quotes are refused in words, so a
  line from a board can't slip anything else in; so is a path as the
  command (`/bin/ls`).
- **At most 5 s and 4 KB of output** per run (as long as `cpu` waits; a
  board's pipe buffer). A longer run is stopped: `failed: still running
  after 5 s: stopped`. Commands run as you, in `~/plan2040-pc`.
- **No background jobs (`&`) on the PC** yet.
- **Both directions at once** on one port: requests from the board go to
  `p9pc`'s server, replies to Linux's mount (9P requests have even type
  numbers, replies odd).
- **`import /dev/usb9p /n/pc` in `/fram/boot`**: with the name given it
  mounts even when `p9pc` isn't running yet, and keeps trying (`/n/pc:
  ok again`). Without a name it asks the PC its name, and gives up if
  the PC doesn't answer.
- A board has **one import per link**: `/n/beta` over the UART and
  `/n/pc` over USB at the same time (`cat /dev/9p`).

### Trying it: two boards and a PC (steps 4-6)

To repeat the experiments of 2026-12-02 (README test log). Needed:

- **Both boards** on firmware with step 6 (main after `pcsrv`):
  `cat /dev/version`, `help` shows `cpu <board>`; `import /dev/usb9p`
  must not say "only /dev/eia0".
- **Each board straight into the PC**, no USB hub (TODO.md 7d), the UART
  between them as before (TX 28, RX 29, CTS 18, RTS 19, crossed).
- **The udev rule** `99-plan2040.rules` (plan2040_ideas) for `/dev/alpha`,
  `/dev/alpha-9p`, `/dev/beta`, `/dev/beta-9p`.
- **The allow-list** on the PC:
  ```
  mkdir -p ~/.config/p9pc
  printf 'date\nuptime\necho\n' > ~/.config/p9pc/allow
  ```

**1. The boot scripts.** `/fram/boot` on alpha (beta the same with
`/n/alpha` in its second import line):
```
date
toggle /dev/buttons/lamp /dev/lamp &
serve
import /dev/eia0 /n/beta
serve /dev/usb9p
import /dev/usb9p /n/pc
```
(Add lines with `cat >> /fram/boot`, end with `.`.) After a reboot, each
board serves the other board and the PC, and imports both.

**2. On the PC: mount both boards.**
```
cd ~/pico/plan2040/          # or wherever the repo is
tools/p9mount alpha beta     # /mnt/alpha, /mnt/beta; tools/p9mount -l lists them
cat /mnt/alpha/dev/sysname /mnt/beta/dev/sysname
ls -l /mnt/alpha/fram /mnt/beta/fram
cp /mnt/alpha/fram/boot /mnt/beta/fram/alphaboot     # alpha -> beta, through the PC
echo on > /mnt/alpha/dev/lamp                         # alpha's lamp, from the PC
cat /mnt/beta/proc/clone                              # say 2: a job on beta, from the PC
echo run cat /dev/uptime > /mnt/beta/proc/2/ctl
cat /mnt/beta/proc/2/out
echo kill > /mnt/beta/proc/2/ctl
```
`/tmp/p9pc-alpha.log` has `p9pc`'s messages (a board's error words, a
board going away). `tools/p9mount -u alpha beta` unmounts and stops.

**3. On alpha: beta over the UART, the PC over USB.**
```
cat /dev/9p                          # both links, both imports up
cat /n/beta/dev/uptime               # beta, over the UART
cpu beta date                        # runs on beta
cpu pc date                          # runs on the PC
cpu pc uptime
cpu pc ls                            # refused: not on the list
cp /fram/boot /n/pc/files/alpha-boot # a backup on the PC: ~/plan2040-pc/alpha-boot
ls /n/pc/files
cpu beta                             # beta% prompt: lines run on beta
cat /dev/sysname
exit
cpu pc                               # pc% prompt: lines run on the PC
date
exit
```

**4. On beta: the same the other way round.**
```
cat /n/alpha/dev/uptime
cpu alpha date
cpu pc echo hello from beta
cat /n/pc/files/alpha-boot           # alpha's backup, read on beta through the PC
```

**5. Everything at once.** On alpha a background job over the UART
(`cat /n/beta/dev/uptime > /dev/cons &`, stop it with `kill %N`), while
the PC copies between the boards and a board runs `cpu pc date`: the
links don't disturb each other (`cat /dev/9p`: frames grow, `bad_crc` 0).

**6. Something goes away.**
- Stop `p9pc` (`tools/p9mount -u alpha`): on alpha `/n/pc` says `down
  since ...` in words, `/n/beta` goes on; start it again: `/n/pc: ok
  again`.
- Reset beta: alpha's `/n/beta` goes down and comes back; on the PC
  `/mnt/beta` gives errors at once (unmount, mount again).

**7. Hops: through one board to the next** (see [Hops](#hops-nbetanpc-through-a-board)).
```
# on the PC: beta through alpha (only alpha's USB cable needed for this)
ls /mnt/alpha/n                                   # beta/ pc/
cat /mnt/alpha/n/beta/dev/sysname                 # beta
cat /mnt/alpha/n/beta/dev/sysstat
ls /mnt/alpha/n/beta/fram
cp /tmp/notes.txt /mnt/alpha/n/beta/fram/notes    # a file onto beta, through alpha
cat /mnt/beta/fram/notes                          # the same file, straight from beta
rm /mnt/alpha/n/beta/fram/notes
cat /mnt/alpha/n/pc/dev/sysname                   # refused: back to the PC (a loop)

# on alpha: the PC through beta
cat /n/beta/n/pc/dev/sysname                      # pc
cat /dev/tasks | grep 9p                          # what serving hops cost alpha
cat /dev/sysstat | grep slowest
```

### Hops: `/n/beta/n/pc`, through a board

Since 2026-12-04: a board serves its own imports too, so a file is
reached through a board: the PC reads beta's files through alpha
(`/mnt/alpha/n/beta/...`), alpha reads the PC's through beta
(`/n/beta/n/pc/...`). The board in the middle answers by asking the next
one itself: a client wait inside its server.

```
$ cat /mnt/alpha/n/beta/dev/sysname
beta
$ cp notes.txt /mnt/alpha/n/beta/fram/notes
alpha% cat /n/beta/n/pc/dev/sysname
pc
```

- **Not straight back**: a request doesn't hop out over the link it came
  in on, so no loops (alpha -> beta -> alpha). The PC can't reach
  `/n/pc` through alpha (Linux: "Unknown error 526"; `p9pc`'s log:
  `not served: back over the link it came in on (a loop)`); alpha can,
  through beta. `ls /mnt/alpha/n` still shows `pc/`: the import's own
  name is the board's, only going into it is a hop.
- **While a board waits for the next one**, it listens only for that
  answer; requests arriving meanwhile on its other link are put aside,
  one per link, and served right after (`cat /dev/9p`: `dropped` counts
  any second one, its sender times out and retries). A hop that comes
  in while the board's own client is waiting (the shell in `cat
  /n/beta/...`) is put aside the same way.
- **Directories inside an import** show as writable (`rwxrwxr-x`) when
  served read-write, and files can be made there: the board at the far
  end decides, and says why in words if it can't.
- **What it costs**: to describe a name, the board in the middle needs
  the listing of its directory on the next board, so a hop is a few
  round trips; alpha's other tasks wait meanwhile. The client keeps its
  last two listings for 500 ms (`ls -l` asks about every file within
  milliseconds), so a change made through it shows at once, one made on
  the other board itself within half a second. Measured (2026-12-04):
  `ls -l /mnt/alpha/n/beta/dev` (21 entries) 0.67 s, alpha held up at
  most 57 ms in one go (`cat /dev/tasks | grep 9p`); beta waiting 20 ms
  on the PC for alpha's `/n/beta/n/pc`.
- **The limit (the cooperative scheduler's)**: two boards hopping through
  each other at the same moment (alpha through beta while beta through
  alpha) each put the other's request aside and wait: both give up after
  300 ms, with an error in words, and retry. Rare; cooperative threads
  with their own stacks would lift it (plan2040_ideas `IDEAS.md` section
  4).

### The Bible (`bible`)

Since 2026-12-05 (cpu_rp2040; plan2040_ideas `IDEAS.md` 8.2): the
Douay-Rheims (1899 American edition of Challoner's revision, from the
Latin Vulgate: Catholic, 73 books; public domain, from eBible.org,
`engDRA`), one file per verse on the PC, looked up by reference on a
board. Since 2026-12-06 also the King James Version (`kjv`: the 1769
text with the Apocrypha, 80 books; public domain, from eBible.org,
`eng-kjv`), and the Petrus Canisius translation (`can`: the Dutch
Catholic translation of 1939, 73 books; public domain, from eBible.org,
`nld1939`), **the default**, with Dutch book names. All three versions
are public domain.

```
alpha% bible joh 3:16            # the Canisius, the default
Johannes 3:16  Want zo lief heeft God de wereld gehad, dat Hij zijn eengeboren
               Zoon heeft gegeven: opdat allen die in Hem geloven, niet
               verloren zouden gaan, maar het eeuwige leven zouden hebben.
alpha% bible -v dra john 3:16
John 3:16  For God so loved the world, as to give his only begotten Son; that
           whosoever believeth in him, may not perish, but may have life
           everlasting.
alpha% bible jn 3:16-18          # a range, verse numbers in front
alpha% bible -v dra john 3       # the chapter (more than 4 KB: it says where to go on)
...
33  He that hath received his testimony, hath set to his seal that God is true.
(more: bible -v dra jn 3:34-)
alpha% bible -v dra ps 22        # the Vulgate's numbering: "The Lord ruleth me"
alpha% bible -v kjv ps 23        # the KJV: "The LORD is my shepherd"
alpha% bible sus 1:1
bible: Susanna: not in can (Daniel 13 there)
alpha% echo dra > /fram/bible     # another default (rm /fram/bible: the Canisius again)
```

- **The text** is made on the PC by `tools/bible` from eBible.org's
  verse-per-line file: `~/plan2040-pc/<version>/<book>/<chapter>/<verse>`
  (73 books, 1,334 chapters, 35,811 verses for `dra`; 146 MB on disk, as
  every file takes a 4 KB block; `kjv` 80 books, 36,822 verses, 150 MB;
  `can` 73 books, 35,335 verses, 144 MB). `tools/bible engDRA_vpl.txt
  dra`, `tools/bible eng-kjv_vpl.txt kjv`, `tools/bible nld1939_vpl.txt can`;
  building again replaces only a folder it made. A board reads it through
  `/n/pc` (`import /dev/usb9p /n/pc`, `tools/p9pc` on the PC).
- **Books**: the full name (`john`, `1samuel`), the usual short form
  (`jn`, `1sam`, `ps`, `tob`), or any beginning that fits only one book;
  `1 john` with a space too. The familiar names in every version: the
  Douay-Rheims' "1 Kings" is `1samuel`, its "Apocalypse" `revelation`.
  The KJV's Apocrypha add `esthergreek` (`addesth`), `azariah`,
  `susanna`, `bel`, `1esdras`, `2esdras` and `manasseh` (`prman`); a book
  a version doesn't have says so, and where the Douay-Rheims or the
  Canisius has it.
- **Dutch names** in every version: the Canisius' titles (`johannes`,
  `1koningen`, `apokalyps`) and the usual short forms (`joh`, `1kon`,
  `hand`, `1kor`, `apk`, `re` Rechters, `ez` Ezechiel, `jud` Judas). The
  Canisius shows its titles in Dutch (`Johannes 3:16`), the others in
  English.
- **The default version** is `can`; another one goes in `/fram/bible`, one
  word (`echo dra > /fram/bible`). `(more: ...)` repeats a `-v` typed.
- **Plain ASCII**: the converter straightens quotes, writes æ as ae
  ("Caesar") and accented letters plain (the Canisius' "Daniël", "één":
  Daniel, een), drops the KJV's paragraph marks (¶) and the brackets
  around the words the KJV's and the Canisius' translators added. A few
  section headings stand inside the Canisius' verses, as in eBible's
  source (Sirach, Daniel 13:1).
- **Verse numbers are the version's own**: the Douay-Rheims' Psalms follow
  the Vulgate (Psalms 10-147 mostly one lower than in Hebrew-based Bibles).
- **At most 4 KB** (one pipe buffer): a long chapter stops at a whole verse
  with `(more: bible jn 3:34-)`; `3:34-` means to the end of the chapter.
- **In words**: `'jo': joshua, job, joel, jonah, john?`, `John 22: no such
  chapter`, `John 3:40: no such verse`, `nab: no such version`, and
  without `/n/pc` how to import it.
- **Search** (since 2026-12-09): `bible -s <words...>`, every verse with
  the words in a row, any case, shown as `bible` shows a verse (the
  reference in front, Dutch titles for the Canisius, wrapped at 79):

  ```
  alpha% bible -s eeuwige leven
  2 Makkabeeen 7:36  Thans zijn onze broeders volgens Gods belofte, na een
                     kortstondig lijden te hebben verduurd, het eeuwige leven
                     binnen gegaan; maar gij zult bij het oordeel van God de
                     verdiende straf voor uw hoogmoed ontvangen.
  ...
  (28 verses; more: bible -s eeuwige leven +22)
  alpha% bible -s liefde                  # more than 4 KB:
  ...
  (285 verses; more: bible -s liefde +17)
  alpha% bible -s liefde +17              # from the 17th found on
  alpha% bible -v kjv -s love
  ```

  Grep does it, on the PC (there a whole Bible takes milliseconds; on the
  board, verse by verse over 9P, minutes). `tools/bible` also writes
  `<version>/all`, every verse on a line with the reference in front as
  `bible` takes it (`joh 3:16 Want zo lief ...`); `bible -s` starts `grep
  -i <words> can/all` on the PC as `cpu pc` does (`prog/cpu.h`:
  `cpu_job()`), with `| tail -n +17` for more and a `grep -ic` to count,
  and reads the answer 1 KB at a time into its verse buffer: no extra RAM.
  The words get a `.` for each space (quotes don't reach the PC), and only
  the text is searched (`^[^:]*:[0-9]*..*` in front), not the reference.
  Once, on the PC: `grep` and `tail` in `~/.config/p9pc/allow`. Anything
  else grep can do, by hand: `cpu pc grep -ic liefde can/all` (how many),
  `cpu pc grep -i ^1kor.*liefde can/all` (one book), `cpu pc 'grep -i
  liefde can/all | grep ^joh'` (narrowed on the PC: a pipe on the board
  would only see the first 4 KB). `p9pc` now cuts an answer over 4 KB at a
  whole line and says so, `(cut at 4 KB: 212 more lines; narrow it down)`,
  and takes grep's exit 1 ("nothing found") as no lines, not a failure.
  The words are found inside other words too (`liefde`: geliefde,
  naastenliefde, but also kliefde; `love`: beloved, but also
  clovenfooted): only at the start of a word would lose ~190 good verses
  in the Canisius and KJV for 13 wrong ones (Leon's choice, 2026-12-10).
- **What it costs**: each verse is a 9P round trip to the PC, ~7.6 ms; a
  33-verse chapter holds the board 0.25 s (`/dev/tasks`, `shell`). +4.9 KB
  flash, +1 KB RAM.
- **References as the lectionary writes them** (since 2026-12-10, for
  `readings`): gaps `bible jes 40:1-5,9-11` (a line `...` for each),
  more chapters `bible jes 63:16-17,19;64:3-8`, a range across chapters
  `bible jes 52:13-53:12`. A single verse a version leaves out inside a
  range (the Canisius has no Mark 9:44) is stepped over.

### The readings at Mass (`readings`)

Since 2026-12-10 (cpu_rp2040; plan2040_ideas `IDEAS.md` 8.6): the day's
readings at Mass in the Catholic Church, in the Canisius.

```
alpha% readings
Sun 2026-12-13  3rd Sunday of Advent (year B)
1   jes 61:1-2,10-11
ps  lc 1:46-50,53-54
2   1tes 5:16-24
ev  joh 1:6-8,19-28
alpha% readings ev               # the Gospel's text (bible); 1, ps, 2 the others
alpha% readings +1               # tomorrow; -1 yesterday
alpha% readings 2026-12-25 1     # another day
```

- **No calendar on the board**: `tools/readings` on the PC works out each
  day and writes a file per date, `~/plan2040-pc/readings/2026-12-13`
  (the day's name, then a label and `bible`'s arguments per reading);
  `tools/readings` makes this year and the next two (`tools/readings 2029
  2031` for others; `-d 2026-12-13` shows one day; `-c` checks every
  reference against the text). The board reads the file for the
  RTC's date and hands one line to `bible`.
- **The calendar**: the General Roman Calendar as kept in the
  Netherlands: Sundays A/B/C, weekdays I/II, Easter (the computus), the
  Epiphany on the Sunday from January 2 to 8, the Ascension on the
  Thursday, Corpus Christi on the Sunday, the solemnities and feasts of
  the Lord with a date (moved as the rules say). Saints' days not yet.
  Checked against the 595 dates in the source's tables for 2025-2028:
  the same, apart from the other Masses of a day (Vigil, Night, Dawn).
- **The references**: `tools/lectionary.txt`, 724 liturgical days, made
  by `tools/lectionary` from Felix Just S.J.'s tables of the 1998/2002
  USA lectionary. *Material provided by Rev. Felix Just, S.J., at
  https://catholic-resources.org* (free for non-profit use with this
  credit). The lectionary's words themselves aren't free: the text shown
  is the Canisius.
- **Verse numbers**: the lectionary numbers as the Hebrew Bible, the
  Canisius as the English ones (as the King James); `tools/readings`
  converts. A psalm's heading is a verse of its own in the lectionary
  (`Ps 85:9` is the Canisius' `85:8`: 60 psalms 1 verse, 4 psalms 2,
  found by matching the Douay-Rheims' verses word by word against the
  King James'), and some chapters begin elsewhere (Christmas night's
  `Isa 9:1-6` is the Canisius' `9:2-7`; Malachi 3/4, Joel 3/4, Jonah 2,
  ...).
- **The King James where the Canisius can't**: Sirach and Tobit (the
  Canisius has the Vulgate's text, the lectionary the Greek), Daniel
  3:24-90 and Esther's Greek parts (not in the Canisius): about 45
  readings, with a note: `(kjv: the Canisius follows the Vulgate's text
  here)`.
- **What it costs**: +4.0 KB flash with `bible`'s new references (readings
  1.9 KB), no RAM (the file is read into the output buffer). Tests: 28
  new checks in `bibletest` (18 for `readings`, 10 for the references), 78
  in `tests/pc/readings.py`.

### help and man: two levels of help

Since 2026-12-05 (cpu_rp2040), as in Plan 9: a usage line in every
program, and a manual.

| | `help <name>` | `man <name>` |
|---|---|---|
| For | "how do I type it again?" | "how does it work, what can it do?" |
| Length | 1-4 lines | a page, with examples |
| Where | in the firmware, every board | text files on the PC (`~/plan2040-pc/man`, read as `/n/pc/files/man`) |
| Without the PC | always there | says so, shows the help text |

```
beta% help calc
calc [word...]      calc -i
    a stack (RPN) calculator: calc 3 4 + gives 7; the stack is kept (/fram/calc)
    calc help: every word, with examples; calc -i: a session (calc> prompt)
beta% help lamp                # a device: /dev/lamp
beta% help sleep               # a builtin
beta% help /fram               # a mount
beta% cp /fram/a               # used wrong: the same first line
cp: usage: cp <from> <to>
beta% man                      # the pages there are
beta% man calc                 # longer than 4 KB: ends between sections
...
(more: man calc 2)
beta% man calc 2
```

- **`help <name>`**: every program (`program_t`'s third field), the
  builtins (a table in `kernel/shell.cpp`), every shared device and the
  mounts (`device_t`'s and `mount_t`'s last field). `help lamp` finds
  `/dev/lamp`. A program used wrong says its first line (`prog_usage()`),
  so the text is written once. The babywarmer's own devices and programs
  say "no help text yet" until they get one. +8.6 KB flash.
- **`man <name> [<part>]`**: the pages are written in the source tree,
  `man/<name>`, plain text laid out for 80 columns, in Plan 9's layout
  (NAME, SYNOPSIS, DESCRIPTION, EXAMPLES, FILES, SEE ALSO, SOURCE, BUGS;
  (1) programs, (3) devices, (4) file systems, (8) the system). 13
  pages (2026-12-10): bible, calc, cpu, cron, dev (every shared device),
  fmt, fram (the files, with ls df cp mv rm fsck mkfs), hexdump, import,
  man, proc, serve, shell. `tools/man-install` checks them (ASCII, 79
  columns) and puts them in `~/plan2040-pc/man`, replacing only a folder
  it made. A page longer than one output (4 KB) comes in parts, ending
  between sections where it can. No flash for the pages (`man` itself:
  +2 KB), no RAM; a 4 KB part is 4-5 reads of 1 KB from the PC, ~0.11 s.
- **Pages so far**: `shell`, `calc`, `bible`, `cpu`, `proc`, `import`
  (and `unmount`), `serve`, `man`. More as questions come up.

### calc: a stack calculator

Since 2026-12-05 (cpu_rp2040; plan2040_ideas `IDEAS.md` 8.3, step 1):
Reverse Polish, as the HP48 (Hewlett-Packard, 1990) and before it Unix's
`dc` (Robert Morris and Lorinda Cherry, Bell Labs). A calculator is needed
at an instant, so one line at the prompt is enough:

```
beta% calc 3 4 +
7
beta% calc 2 *                  # the stack is kept: 7 is still there
14
beta% calc                      # the stack
2:  14
1:  0.7
beta% calc 9.81 sto g           # keep 9.81 under the name g (in /fram/calc too)
beta% calc rcl g 2 *            # put it back on the stack, times 2
19.62
beta% cat /fram/x | calc 2 *    # piped words come first
beta% calc -i                   # a session: the last 4 levels after each line
1:  2
calc> 3 +
1:  5
calc>                           # empty Enter: dup
calc> q                         # or exit, or Ctrl-D
```

- **Words** (`calc help`): `+ - * / ^`, `%` (y x %: x percent of y),
  `neg inv sq sqrt ln log exp pi`, `sin cos tan asin acos atan` with `deg`
  / `rad` (degrees first; exact at multiples of 90: `90 cos` is 0),
  `dup swap drop over rot clear`, `sto <name>` / `rcl <name>` / `purge
  <name>`: 8 numbers under names you choose (`g`, `price`, `r2`: a letter,
  then letters or digits; no numbered registers). `calc help` explains it
  all on one screen with examples, and lists the names in use.
  Upper case works too. 16 levels.
- **The stack lives in `/fram/calc`**, plain text, so it survives a
  power-off and `calc` itself keeps nothing: `stack 14=402c000000000000
  0.7=3fe6666666666680`, each number readable, then its 64 bits, so it is
  read back exact. A number typed into the file by hand, without `=...`,
  works too.
- **A line is done whole or not at all**: on a mistake the stack stays as
  it was, and the error names the word: `/: division by zero`, `+: needs
  two numbers, the stack has 1`, `'foo': not a number or a word calc knows`.
  Without `/fram` (or with it full) the answer still comes, with `(the
  stack isn't kept: ...)`.
- **Numbers**: `double`, shown with 12 significant digits (as `%.12g`).
  Not through `printf`: the Pico SDK's own printf (`pico_printf`) gives at
  most 9 significant digits and keeps `%g`'s trailing zeros (`7.00000000000`),
  so `calc` writes its numbers itself, the same code on the PC and the board.
- **Programs** (step 2, since 2026-12-06): `calc def <name> <words...>`
  makes a new word, used like `sqrt`, kept in `/fram/calc.prog`, one per
  line (`par over over * rot rot + /`): `cat` shows them, one `cp` gives
  another board all of them. `calc def` lists them, `calc def <name>`
  shows one, `purge <name>` removes one; `def` works in `calc -i` too.
  Every word is checked when the program is made; a program can't take a
  built-in's or a stored number's name, nor use itself (an indirect loop
  stops after 8 levels). A mistake inside names the program:
  `hyp: +: needs two numbers, the stack has 1`. 32 programs, 1 KB together.
  +3.8 KB flash, +0.5 KB RAM.

  ```
  beta% calc def par over over * rot rot + /     # two resistors in parallel
  beta% calc 1000 470 par
  319.727891156
  beta% calc def c2f 1.8 * 32 +                   # Celsius to Fahrenheit
  beta% calc 37.5 c2f
  99.5
  ```
- **If and loops** (step 2b, since 2026-12-07), as the HP48, in a program
  or on a line: `if <test> then ... [else ...] end`, `<from> <to> for
  <name> ... next` (the name puts the counter on the stack), `while <test>
  repeat ... end`, `do ... until <test> end`; nested. Tests `lt le gt ge
  eq ne` (Unix `test`'s names: `<` and `>` are the shell's; in `calc -i`
  the symbols work too) give 1 or 0; `and or not`; also `mod abs ip fp
  min max`. The structure is checked before a word is done (`'if' without
  'end'`); a line running longer than 0.5 s is stopped and undone (the
  board does nothing else meanwhile). The words are walked where they
  are stored: a jump back is a pointer, a jump forward a scan to the
  matching word. +6.1 KB flash, +0.4 KB RAM.

  ```
  beta% calc def fact 1 swap 1 swap for i i * next
  beta% calc 5 fact
  120
  beta% calc def gcd while dup 0 ne repeat swap over mod end drop
  beta% calc 12 18 gcd
  6
  beta% calc 0 1 100 for n n + next
  5050
  ```

- **At the bench** (step 3a, since 2026-12-10): SI letters in numbers
  (`4.7k 10u 2.2M`, `p n u m k M G`; resistor style `4k7`), and four
  ways to show the stack: `dec` (plain), `eng` (`47m`, `22.1u`, typed back
  the same), `hex` and `bin`. Hex and bin show a number as a word of `ws`
  bits (`ws 8|16|32|64`, 16 at first), with its unsigned and signed
  (two's complement) readings, so the conversion is always on screen;
  `0x`/`0b` typed switches the display. `band bor bxor bnot shl shr` on
  such words. All are plain doubles inside, so they mix (`0x10 4.7k *`);
  a 64-bit word over 53 bits is refused, not shown wrong. And `<n> step`
  ends a for with another step (`0 1 for x ... 0.1 step`; counted as
  from + k*n, so 0.1 ten times ends at 1). +6.5 KB flash, +0.1 KB RAM.

  ```
  beta% calc 0xff38
  0xff38   65336   -200
  beta% calc -100 hex
  0xff9c   65436   -100
  beta% calc ws 8 0x12 0xf0 bor
  0xf2   242   -14
  beta% calc dec 4.7k 10u * eng
  47m
  ```

- **Complex numbers** (step 3b, since 2026-12-10), with j as engineers
  write it: typed `3+4j`, `4j`, `-2.2kj`, `1+j`, or polar `5@53.13` (the
  angle in deg or rad); shown `rect` (`3+4j`) or `polar`
  (`5@53.1301023542`), with SI letters in `eng`. `+ - * / ^ neg inv sq
  sqrt ln log exp` work on them; `abs arg re im conj`, `r2c c2r p2c`. As
  on the HP48, `-4 sqrt` is `2j` and `-1 ln` is `3.14159265359j`. A
  second double per level holds the j part (0: a plain number, and a
  result whose j part is 0 is plain again), so the plain words are
  untouched; the words with no complex meaning say so (`lt: a complex
  number has no order (3+4j): abs or re first`).

  ```
  beta% calc 1 2 pi * 1k * 100n * 1j * / 1k +     R 1k + C 100n at 1 kHz
  1000-1591.54943092j
  beta% calc polar eng
  1.8796354942k@-57.8580923647
  ```

  **How the examples work**, word by word (the stack after each word, its
  top at the right; also in `man calc`):

  `calc clear -5 if dup 0 lt then neg end`: a number without its sign.

  | word | what it does | stack after |
  |---|---|---|
  | `clear` | empty the stack | *(empty)* |
  | `-5` | a number | -5 |
  | `if` | marks where the test starts | -5 |
  | `dup` | copy the top: the test uses one up | -5 -5 |
  | `0` | a number | -5 -5 0 |
  | `lt` | less than: is -5 < 0? yes: 1 | -5 1 |
  | `then` | takes the 1: true, so on to `end` | -5 |
  | `neg` | change the sign | 5 |
  | `end` | the end of the if | 5 |

  With 5 instead of -5, `lt` gives 0, `then` jumps past `end`, and the 5
  stays as it is.

  `calc def fact 1 swap 1 swap for i i * next` makes `fact` (the
  factorial, 5! = 1×2×3×4×5); nothing is calculated yet. `calc 5 fact`:

  | word | what it does | stack after |
  |---|---|---|
  | `5` | a number | 5 |
  | `1` | the product so far starts at 1 | 5 1 |
  | `swap` | swap the top two | 1 5 |
  | `1` | where the counter starts | 1 5 1 |
  | `swap` | again: now "from 1 to 5" | 1 1 5 |
  | `for i` | takes 1 and 5: count i from 1 to 5 | 1 |
  | `i` | the counter (the first time: 1) | 1 1 |
  | `*` | multiply | 1 |
  | `next` | i is 2; 2 ≤ 5, so back after `for i` | 1 |
  | `i *` | 1 × 2 | 2 |
  | `next`, `i *` | × 3 | 6 |
  | `next`, `i *` | × 4 | 24 |
  | `next`, `i *` | × 5 | 120 |
  | `next` | i is 6, past 5: the loop ends | 120 |

  The two `swap`s turn "5" into "product 1, from 1, to 5": `for` takes its
  from and to off the top, the product stays under them.

  `calc def gcd while dup 0 ne repeat swap over mod end drop` makes `gcd`,
  the greatest common divisor, by Euclid's method (about 300 BC): replace
  the pair (a, b) by (b, a mod b) until b is 0; then a is the answer. `mod`
  is the remainder: 12 mod 18 is 12, 18 mod 12 is 6. `calc 12 18 gcd`:

  | word | what it does | stack after |
  |---|---|---|
  | `12 18` | two numbers: a and b | 12 18 |
  | `while` | marks where the test starts | 12 18 |
  | `dup 0 ne` | b not equal to 0? 18: yes, 1 | 12 18 1 |
  | `repeat` | takes the 1: true, on to `end` | 12 18 |
  | `swap` | | 18 12 |
  | `over` | copy the second to the top | 18 12 18 |
  | `mod` | 12 mod 18 is 12 | 18 12 |
  | `end` | back to `while`: test again | 18 12 |
  | `dup 0 ne`, `repeat` | 12: not 0, go on | 18 12 |
  | `swap over mod` | 18 mod 12 is 6 | 12 6 |
  | `end`, test, `repeat` | 6: not 0, go on | 12 6 |
  | `swap over mod` | 12 mod 6 is 0 | 6 0 |
  | `end`, test, `repeat` | 0: `repeat` jumps past `end` | 6 0 |
  | `drop` | throw the 0 away | 6 |

  Each time round, (a, b) becomes (b, a mod b): (12, 18) → (18, 12) →
  (12, 6) → (6, 0).
- **What it costs**: +18.3 KB flash (most of it the C library's math and
  `strtod`), +2.2 KB RAM.

### cpu: running work on another board

Since 2026-12-02 (cpu_rp2040): `cpu` is a small program over the other
board's `/proc`, served over 9P (Plan 9's `cpu`, Bell Labs, without
the remote shell). On beta, with alpha imported:

```
beta% cpu alpha cat /dev/sysname
alpha
beta% cpu alpha 'cat /dev/rtc | grep 2026'      # the whole pipeline on alpha
beta% cpu alpha cat /dev/rtc | grep 2026        # grep here, on beta
beta% cpu alpha 'toggle /dev/buttons/lamp /dev/lamp &'
alpha: job 3
beta% cpu alpha jobs
[3] toggle /dev/buttons/lamp /dev/lamp &
beta% cpu alpha kill 3
beta% cpu alpha cat /dev/nope
cpu: alpha: cat: /dev/nope: no such device or file
```

- **What it does**: reads `/n/alpha/proc/clone`, writes `run <line>`
  to that job's `ctl`, waits for its `status`, prints its `out`, writes
  `kill`. The other board starts the job at its next scheduler pass
  (`task_wake()`), so a `cpu` takes milliseconds.
- **The words are parsed again on the other board**, as ssh does: quote
  what this board's shell would act on (`|`, `>`, `&`), and quote
  again inside for the other board: `cpu alpha 'echo "a  b"'`.
- **A background job there needs a quoted `&`**. Without quotes,
  `cpu alpha cat /dev/x &` is a background job *here*, running `cpu`
  every 150 ms (consistent, like `cat /n/beta/dev/x &`, but each run is
  ~5 short 9P exchanges).
- **Limits, in words**: `busy` (another run holds alpha's output) is
  retried for 1 s; a job not done after 5 s is left running there
  (`job 7 not done after 5 s; see /n/alpha/proc/7/status`), `/proc`
  frees it later; a board that isn't imported says how to import it.
- **Not a run-once job on its own board**: `cpu beta date` on beta says
  `beta is this board: type it without cpu`. `cpu` waits inside this
  shell's pipeline, and the job would only run after it returns. `&`,
  `jobs` and `kill` work here too.
- **While `cpu` waits**, this board keeps answering 9P, but its own
  jobs wait (milliseconds normally, at most the 5 s). Two boards each
  running `cpu` on the other at the same moment both wait out the 5 s:
  the cooperative scheduler's limit (plan2040_ideas `IDEAS.md`,
  section 4).
- **`cpu alpha` alone** (since 2026-12-02, part 2): every line typed
  after it runs on alpha, the prompt says `alpha% `, as Plan 9's `cpu`
  shows the other machine's name. The whole line goes there as typed
  (`cat /dev/rtc | grep 2026` runs entirely on alpha, quotes and all);
  `jobs` and `kill <n>` mean alpha's; `help` says what works; `exit` or
  Ctrl-D (on an empty line) comes back. Refused in words in a script
  (no one typing), for this board itself, for a board not imported.

```
beta% cpu alpha
(lines run on alpha; exit or Ctrl-D: back to beta)
alpha% cat /dev/rtc | grep 2026
2026-12-02 10:00:00
alpha% jobs
[1] toggle /dev/buttons/lamp /dev/lamp &
alpha% exit
beta%
```

### Shell rules in one place

- `|`, `<`, `>`, `>>` and `&` don't need spaces around them: `ls|grep dev`
  works the same as `ls | grep dev`.
- `#` at the start of a word starts a comment, to the end of the line
  (handy in script files). Inside a word it's an ordinary character: `a#b`.
- **Quotes: `"..."` and `'...'`** (since 2026-11-16). Inside quotes
  everything is plain text, spaces and `|` `<` `>` `&` `#` included:
  `echo "a > b"` prints `a > b`, and `echo "|"` prints `|` (a quoted `|`
  is never a pipe). Both kinds mean the same (there are no variables to
  expand); use one kind to quote the other: `echo "it's"`,
  `echo 'say "hi"'`. Quoted and unquoted parts next to each other make
  one word, as in sh: `a"b c"d` is `ab cd`; `""` is an empty word. No
  backslash escapes. A missing closing quote is an error
  (`missing closing "`), not a guess.
- **Up to 15 arguments per program**, and a quoted word can be as long
  as the line (95 characters).
- **Internal commands (shell builtins) can't be piped or redirected.**
  `help`, `jobs`, `kill`, `sleep`, `run`, `loop`, `scripts`, `watch` print
  straight to the terminal, and the shell ignores whatever follows them on
  the line: `help | grep hours` prints all of `help`, unfiltered (found
  2026-11-16). Programs and files are fine: `ls /fram | grep lam`,
  `cat /fram/boot | grep butt`, `hexdump -n 256 /dev/fram | grep cron`.
  `help` lists them under "internal commands".
- One foreground command at a time. `sleep`, `run`, `loop` and `watch`
  hold the shell until they're done; anything typed or pasted meanwhile
  waits its turn.
- Background jobs (`&`) all run every 150 ms. Up to 20 at once.

### Errors, in words

Since 2026-11-23 a failure says what failed, where, and why, in the
style of Plan 9's `errstr`, instead of `cat: error`:

```
% cat /fram/nope
cat: /fram/nope: no such file
% echo hello > /fram/waytoolongname
/fram/waytoolongname: bad name (1-11 characters, no spaces or /)
% cat /dev/skintemp                      (babywarmer, ADS1115 unplugged)
cat: /dev/skintemp: ADS1115 (0x48) not answering
% cat /dev/rtc                           (the RTC not answering)
cat: /dev/rtc: RTC (0x51, local bus) not answering
% echo 2026-13-01 10:00:00 > /dev/rtc
/dev/rtc: no such date or time (the year 2000-2199, month 1-12, day 1-31, 00:00:00-23:59:59)
% cat /fram/setpoint                     (the FRAM not answering)
cat: /fram/setpoint: FRAM (0x50, local bus) not answering
```

Every driver says why since 2026-11-24 (`drivers/README.md`). When the
FRAM stops answering, `/fram` mounts again by itself once it answers
(at most one try a second): `fram: the FRAM answers again, /fram
mounted`.

- The part that knows sets the reason (`werrstr()`, `kernel/errstr.h`):
  a device ("ADS1115 (0x48) not answering"), the FRAM filesystem
  ("directory full (32 files)", "no space left (df /fram)", "file full
  (files are at most 1 KB)", "not formatted (mkfs /fram)", "damaged
  file (run fsck /fram)"), or the kernel's file
  layer, which puts the path in front and fills in a general reason
  ("value not accepted", "can't be read (write-only)") when a device
  didn't say why.
- **A background job says it once.** A failing job prints its reason
  when it starts failing (and again only if the reason changes), and
  once when it works again; meanwhile `jobs` shows it:
  ```
  [6] cat: /dev/skintemp: ADS1115 (0x48) not answering
  % jobs
  [6] cat /dev/skintemp > /dev/seg7big &
      failing: cat: /dev/skintemp: ADS1115 (0x48) not answering
  ...
  [6] ok again
  ```
  Before, a failing job retried every 150 ms and either printed its
  error every time (11,250 lines in 10 minutes in the babywarmer
  simulation) or nothing at all.
- A cron line that fails says so, `cron: <reason>`, at most once a minute.
- Why (Leon, 2026-11-23): no cryptic errors, and a console that stays
  usable exactly when something is wrong.

### Examples

**Look around**

```
ls                                   # every device, mount and program
ls | grep /dev | wc -l               # how many devices?
ls | grep bin/ | head 5              # the first five programs
cat /dev/rtc/vl                      # can the clock be trusted?
```

**Time**

```
date                                 # Thu Nov 12 18:04:13 2026
echo 2026-11-12 18:04:00 > /dev/rtc  # set the clock (ISO, what you read is what you write)
uptime                               # up 0d 00:01:25
label up = /dev/uptime               # up = 85
```

**Lamp, LED, buttons**

```
echo on > /dev/lamp
cat /dev/lamp                        # on
toggle /dev/buttons/lamp /dev/lamp & # LAMP button flips the lamp (the built-in boot does this)
toggle /dev/buttons/mute /dev/led &  # and MUTE flips the LED
cat /dev/buttons                     # which buttons were pressed since the last look
jobs                                 # [1] toggle /dev/buttons/lamp /dev/lamp &  ...
kill %2                              # stop the MUTE one
```

**Sensors and control, no control-loop code**

```
watch 1000 cat /dev/cputemp                  # Ctrl-C to stop
cat /dev/cputemp | thresh 30 > /dev/led &    # LED on while the chip is at 30 C or more
cat /dev/cputemp | hyst 30 2 > /dev/lamp &   # lamp on below 29, off above 31: a thermostat
cat /dev/cputemp | tee /fram/temp | thresh 30 > /dev/led &   # tee: keep the last reading in a file AND drive the LED
```

**Files**

```
mkfs /fram                           # once, on a new board
echo hello > /fram/a.txt             # create or replace
echo again >> /fram/a.txt            # append
cat /fram/a.txt
cat /fram/a.txt | grep again
ls -l /fram
date >> /fram/log                    # a log, one line per entry
label temp /dev/cputemp >> /fram/log
cat /fram/log | tail 4               # the last two entries
cat /fram/log | wc -l
cp /fram/boot /fram/boot.old         # a copy before changing boot
mv /fram/boot.old /fram/boot         # ...and back (replaces boot)
cp /dev/rtc /fram                    # a device's value into /fram/rtc
rm /fram/a.txt
df
```

**Looking at raw bytes**

```
hexdump /fram/boot                   # a file, as bytes
cat /dev/rtc | hexdump               # anything piped
hexdump /dev/fram                    # the whole FRAM, one screen (thanks to '*')
hexdump -s 0x40 -n 64 /dev/fram      # the first four directory entries
hexdump -s 0x10000000 -n 64 /dev/mem # start of the flash: boot2
```

**Maintenance**

```
echo bootsel > /dev/reboot           # USB bootloader: copy the next .uf2, no BOOTSEL button needed
echo now > /dev/reboot               # plain restart
```

### Files on the FRAM (`/fram`)

The 8 KB FRAM holds a small flat filesystem, mounted at `/fram`. Files
work exactly like devices: `cat`, `>`, `<`, pipes, `tee`. picoos never
had storage that survives a power cycle; this is it.

```
mkfs /fram                       format, once (like format c:)
echo hello > /fram/a.txt         create / replace
date >> /fram/log                append: incremental logfiles
cat /fram/log | wc -l
ls -l /fram
rm /fram/a.txt
df
```

- **Flat names, 1–11 characters**, no directories, no spaces or `/`.
- **At most 32 files, each at most 1 KB** (a simple, safe append path that
  rewrites the whole file; pipes themselves carry 4 KB).
  7104 bytes of space, in 64-byte blocks: a 3-byte file uses 64.
  (7360 until 2026-11-15, when the last 256 bytes became the
  [system area](#hour-counter-devhours) for the hour counters.)
- **Never formatted automatically.** A blank FRAM at boot just says
  `fram: no filesystem, run: mkfs /fram`, so a glitch can't wipe files.
- **Scripts are files.** Typed with `cat > /fram/<name>`;
  `run`/`loop <name>` take `/fram/<name>` first, else a built-in one.
- **`/fram/boot` replaces the built-in boot script** when it exists, so
  what the board does at power-up is a file you edit, not firmware.
  `rm /fram/boot` brings the built-in one back. (Not on the babywarmer:
  its config has `FRAM_BOOT=0`, so it always runs its built-in one.)

### Settings that survive a power cycle

A setting is a device value saved in a file: one value per file, plain
text, as the device speaks it. `remember <device> <file>`, run as a
background job, writes the device's value to the file whenever they
differ: every change is saved, whatever made it (a button through
`toggle` or `adjust`, an `echo ... >`, a script). At power-up, the boot
script restores the file into the device.

Two lines per setting in `/fram/boot`, **in this order**:

```
cat /fram/lamp > /dev/lamp           # restore what was saved
remember /dev/lamp /fram/lamp &      # from now on, keep saving changes
```

Restore **first**: started the other way round, `remember` would save the
device's power-up default over the stored value before it's restored.
The very first time, when `/fram/lamp` doesn't exist yet, the restore
line just prints `cat: error` and `remember` creates the file. (Why so
generic: plan2040 has no separate error output, no stderr. A message
from `cat` itself would go where its output goes, here through
`> /dev/lamp` into the device, so errors are reported by the shell as
`<program>: error` on the terminal instead.)

A whole boot script that remembers the lamp across power cycles:

```
cat > /fram/boot
> date
> cat /fram/lamp > /dev/lamp
> remember /dev/lamp /fram/lamp &
> toggle /dev/buttons/lamp /dev/lamp &
> .
```

Press LAMP, switch the board off and on: the lamp comes back as it was.
On babywarmer the same two lines will keep the setpoint, manual power,
PID tunings, auto/manual mode, ...:

```
cat /fram/setpoint > /dev/setpoint
remember /dev/setpoint /fram/setpoint &
```

- **Run once by hand** it saves (`saved /fram/lamp`) or says `unchanged`,
  and stops.
- **Stateless:** it compares with the file, not with a value it keeps, so
  any number of `remember` jobs never get in each other's way.
- **No wear, power-cut safe:** FRAM doesn't wear, so saving on every change
  is fine, and the filesystem's write order means a power cut leaves the
  old or the new value, never half of one.
- **Settings are files, so `mkfs /fram` erases them**: a factory reset.
  Unlike the hour counters, on purpose: settings may be reset,
  operating hours may not.
- **Not for devices whose read changes them.** `/dev/buttons` and
  `/dev/buttons/<name>` are read-and-clear: `remember` would read them
  every 150 ms and swallow the button presses. Values that change all the
  time (`/dev/rtc`, `/dev/uptime`) work, but rewrite the file every
  second: pointless.
- Each `remember` takes one of the 20 job slots and reads a few bytes from
  the FRAM every 150 ms.

### cron (`/fram/crontab`)

Run commands at set times, driven by the RTC. `/fram/crontab` holds one
job per line: the classic five time fields, then a command, a pipeline
as typed at the prompt. Type it with `cat > /fram/crontab` (and add a
line later with `cat >> /fram/crontab`):

```
cat > /fram/crontab
> # min   hour  day  month  weekday   command
> *       *     *    *      *         echo tick > /dev/cons
> */2     *     *    *      *         echo on > /dev/led
> 1-59/2  *     *    *      *         echo off > /dev/led
> 0       8     *    *      1-5       date >> /fram/log
> 0       22    *    *      *         echo off > /dev/lamp
> .
```

Every minute a `tick` on the terminal, the LED on in even minutes and
off in odd ones, a log line at 08:00 on weekdays, the lamp off at 22:00.

- **Fields:** minute 0–59, hour 0–23, day 1–31, month 1–12, weekday 0–7
  (0 and 7 are both Sunday). Each is `*`, a number, a range `1-5`, a step
  (`*/15`, `1-59/2`, `5/20` = 5, 25, 45), or a comma list (`0,30`).
- **Day and weekday:** if both are given (not `*`), a line runs when
  *either* matches, as in Unix cron: `0 12 15 * 3` runs at noon on the
  15th *and* on every Wednesday.
- **Output is discarded unless redirected**, as in Unix cron. To see
  something on the terminal, send it to `/dev/cons`.
- **A line ending in `&` starts a background job**: e.g.
  `0 8 * * * cat /dev/cputemp | hyst 30 2 > /dev/lamp &` starts a
  thermostat at 08:00. Give such lines a *fixed* time: on `* * * * *` it
  would start another job every minute, until all 20 slots are full.
- **Pipelines only, no builtins** (`sleep`, `run`, `loop`, `watch`, ...):
  a timer shouldn't take over the shell. Such a line is refused with a
  message when it comes up.
- **Edits work from the next minute**: the crontab is read again every
  minute, no restart. Bad lines are reported once
  (`cron: /fram/crontab line 3: bad, ignored`), when the crontab is first
  read or changed, and skipped.
- **`echo off > /dev/cron` stops it**, `echo on > /dev/cron` starts it
  again; `cat /dev/cron` tells which. On at power-up.
- **Only on a trusted clock:** nothing runs while `/dev/rtc/vl` is `on`
  (the RTC lost its time), or if the RTC can't be read.
- **On the minute, not caught up:** a job runs at the start of its
  minute. The minute in which the board starts is skipped, and minutes
  the clock jumps over (setting the time, a power cut) aren't run later.
- How it works: a kernel task (no job slot), once a second reads the RTC;
  on each new minute it reads `/fram/crontab` and runs the matching lines
  (`dev/cron.cpp`). Not a background job on purpose: a job is a program
  inside the pipeline machinery, and pipelines can't start pipelines.

### Writing a file: `cat >`

The oldest Unix way to write a small file without an editor: `cat` with
nothing to read, redirected into the file. Type the lines; a line with
just `.` (or Ctrl-D) ends it.

```
% cat > /fram/hello            # replace (or create) the file
typing into /fram/hello: end with '.' or Ctrl-D
> date
> sleep 1000
> echo one second later
> .
% cat >> /fram/hello           # add lines to the end
typing onto the end of /fram/hello: end with '.' or Ctrl-D
> echo and one more line
> .
```

- **Lines are kept exactly as typed**, `|`, `>`, `>>`, `&` and `#`
  included, without having to quote anything. (With quotes, `echo` can
  write such lines too: `echo "line with > in it" >> file`.)
- **To change or delete a line**, write the file again with `cat >`.
  (A real line editor, `ed`, is in `TODO.md`.)
- **Ends silently** when the file was written, as Unix `cat` does; if it
  couldn't be written (no filesystem, over 1 KB, a name over 11
  characters) it says so.
- **Only at the prompt.** A `cat > file` line inside a script or a
  crontab doesn't wait for typing (no one is there): it writes an empty
  file, as on Unix. And `cat x > y`, `cat < x > y`, `echo x | cat > y`
  are ordinary copies.
- Until 2026-11-16 this was the `script <name>` builtin (from picoos). It
  could only replace, never add, and most files written this way aren't
  scripts; `cat >` and `cat >>` replaced it.

### Scripts

A script is a file of shell lines, run one line per shell tick. `sleep`
inside a script really waits; `&` inside a script starts a background
job, exactly as if typed.

```
cat > /fram/hello
> date
> sleep 1000
> echo one second later
> .
run hello               # once (looks for /fram/hello)
loop hello              # forever, Ctrl-C to stop
cat /fram/hello         # it's just a file
rm /fram/hello
```

**Your own boot script.** At power-up plan2040 runs `/fram/boot` if it
exists, otherwise the built-in one (`date` + the LAMP toggle). To make
your own, type it with `cat >`:

```
cat > /fram/boot
> date                                    # say hello
> toggle /dev/buttons/lamp /dev/lamp &
> toggle /dev/buttons/mute /dev/led &
> cat /dev/cputemp | hyst 30 2 > /dev/lamp &
> .
```

and add to it later with `cat >> /fram/boot`. `rm /fram/boot` brings the
built-in boot script back.

**Built-in scripts are files too**, in the source tree: `scripts/boot`
(the generic one above), and an app's own in `apps/<app>/scripts/`
(babywarmer's boot wires the whole heater controller). The config
names which ones go in (`PLAN2040_SCRIPTS boot`; an app's file of the
same name wins), and CMake builds them into the firmware as read-only
text: comment lines and empty lines left out, at most 1023 bytes each,
and `boot` must be there. `scripts` lists them. (Until 2026-11-21 they
were C strings in `shell.cpp`, copied into a 4 KB RAM table at start-up;
now they stay in flash: 4 KB more free RAM.)

**`cat >>` or `echo "..." >>`.** One line with `|`, `<`, `>`, `&` or `#`
in it can be added with `echo`, **if it's quoted**:

```
echo "toggle /dev/buttons/lamp /dev/lamp &" >> /fram/boot
echo '*/2 * * * *  echo on > /dev/led' >> /fram/crontab
```

**Without quotes** it goes wrong: `echo toggle /dev/buttons/lamp
/dev/lamp & >> /fram/boot` doesn't write that line. The shell takes `&`
and `>>` for itself and starts a background job that appends
`toggle /dev/buttons/lamp /dev/lamp` to `/fram/boot` every 150 ms (until
`kill`, or until the file is full at 1 KB). For several lines, or when
in doubt, `cat >>` stores what you type, untouched.

**A logger.** `loop` keeps the shell busy until Ctrl-C (it's a
foreground command), but everything else, background jobs included,
keeps running:

```
cat > /fram/logger
> date >> /fram/log
> label temp /dev/cputemp >> /fram/log
> sleep 60000
> .
loop logger             # one entry a minute; Ctrl-C to stop
```

The log stops growing at 1 KB: from then on every pass prints
`/fram/log: write failed`. `rm /fram/log` starts a new one.

### How the filesystem works

The FRAM layout (decided 2026-11-15, meant to stay):

```
0x0000  block 0         superblock: "pfs1", version 2, block size, 124 blocks, 32 entries
0x0040  blocks 1-8      directory: 32 entries x 16 bytes (name, size, first block)
0x0240  blocks 9-12     chain table: 2 bytes per block
0x0340  blocks 13-123   file data: 111 blocks = 7104 bytes
0x1f00  blocks 124-127  system area: hour counters (fs/hours.h), NEVER touched by mkfs
0x2000  end
```

`fs/framfs.h` owns blocks 0–123: a superblock (`pfs1`), a 32-entry
directory (name, size, first block), a chain table saying for every
block which block comes next in its file, then 111 data blocks. A file is a chain of
blocks, not one contiguous run, so a file can grow without moving any
other file (the FAT idea). Writes go in an order that survives a power
cut: new data blocks, then their chain, then the directory entry, then
the old blocks are freed. A cut can leak a few blocks (`mkfs` reclaims
them) but never leaves a file pointing at garbage: tested on the PC by
cutting power at every single write of an overwrite. Chain entries are
16-bit, so a bigger FRAM later only needs `FRAM_SIZE` changed in
`board.h` and a `mkfs`: the filesystem grows, and the system area stays
the last 256 bytes of the chip.

The kernel side is a **mount** (`kernel/fs.h`): `fs_open("/fram/a.txt")`
finds the mount for `/fram` and hands `a.txt` to the filesystem. Programs
can't tell files from devices. Plan 9's idea of mounting a file server
into the namespace, still in one global namespace.

### hexdump

`hexdump [-s offset] [-n length] [path]` shows bytes in the classic
`hexdump -C` layout: offset, 16 bytes in hex, the same 16 as ASCII
(`.` for anything not printable). `-s` and `-n` take decimal or `0x` hex.

```
% hexdump /fram/a.txt
00000000  68 65 6c 6c 6f 20 77 6f  72 6c 64 0a              |hello world.|
0000000c
```

- **The last line is the offset where the dump ended**, as in Unix: here
  `0xc`, 12 bytes.
- **Identical lines in a row show as one `*`.** The empty parts of the
  FRAM collapse that way, so `hexdump /dev/fram` shows the whole chip.
- **A path or a pipe.** `hexdump /fram/a.txt` and `cat /fram/a.txt |
  hexdump` print the same. With a path, hexdump reads at offsets itself
  (`fs_pread()`, 256 bytes at a time), which is what makes the raw
  devices work: `/dev/fram` (the chip) and `/dev/mem` (memory by
  address, where the offset *is* the address).
- **One screen at most.** The output has to fit one pipe buffer (4 KB, ~50
  lines, ~800 bytes without `*` lines). When it doesn't, the dump stops
  at a line and the last line tells you how to go on:

  ```
  -- more: hexdump -s 0x1330 -n 1232 /dev/fram
  ```

  Copy, paste, next screen.

**/dev/mem: only safe regions.** Reading an unmapped address makes the
RP2040 crash (bus fault), and reading some peripheral registers changes
them (a FIFO loses its data). So `/dev/mem` only reads the boot ROM
(`0x00000000`, 16 KB), the flash (`0x10000000`, 2 MB) and RAM
(`0x20000000`, 264 KB); anything else is a `read error`, never a crash.
Both raw devices are read-only.

### Looking inside the filesystem with hexdump

A real dump from the board (2026-11-13), holding two files: `log`
(35 bytes) and `boot` (89 bytes). Earlier, `a.txt` and `t` had been
created and removed.

```
% hexdump /dev/fram
00000000  70 66 73 31 01 00 40 00  80 00 20 00 00 00 00 00  |pfs1..@... .....|
00000010  00 00 00 00 00 00 00 00  bf ff f7 ff bf ff f7 ff  |................|
*
00000040  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
00000050  6c 6f 67 00 00 00 00 00  00 00 00 00 23 00 0f 00  |log.........#...|
00000060  62 6f 6f 74 00 00 00 00  00 00 00 00 59 00 0d 00  |boot........Y...|
00000070  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
*
00000250  00 00 00 00 00 00 00 00  00 00 10 00 00 00 ff ff  |................|
00000260  ff ff 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
00000270  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
*
00000340  64 61 74 65 20 20 20 20  20 20 20 23 20 6d 79 20  |date       # my |
00000350  6f 77 6e 20 62 6f 6f 74  0a 74 6f 67 67 6c 65 20  |own boot.toggle |
00000360  2f 64 65 76 2f 62 75 74  74 6f 6e 73 2f 6c 61 6d  |/dev/buttons/lam|
00000370  70 20 2f 64 65 76 2f 6c  61 6d 70 20 26 0a 65 63  |p /dev/lamp &.ec|
00000380  68 69 0a 6c 6f 0a 61 67  61 69 6e 0a bf ff f7 ff  |hi.lo.again.....|
00000390  00 00 00 00 00 00 00 00  bf ff f7 ff bf ff f7 ff  |................|
*
000003c0  46 72 69 20 4e 6f 76 20  31 33 20 32 31 3a 35 37  |Fri Nov 13 21:57|
000003d0  3a 33 36 20 32 30 32 36  0a 74 65 6d 70 20 32 30  |:36 2026.temp 20|
000003e0  2e 32 0a 00 00 00 00 00  bf ff f7 ff bf ff f7 ff  |.2..............|
000003f0  00 00 00 00 00 00 00 00  bf ff f7 ff bf ff f7 ff  |................|
00000400  68 6f 20 68 65 6c 6c 6f  20 66 72 6f 6d 20 2f 66  |ho hello from /f|
00000410  72 61 6d 2f 62 6f 6f 74  0a ff f7 ff bf ff f7 ff  |ram/boot........|
00000420  00 00 00 00 00 00 00 00  bf ff f7 ff bf ff f7 ff  |................|
*
00002000
```

(Made 2026-11-13, with layout version 1. Since 2026-11-15 the superblock
reads `pfs1 02 00 40 00 7c 00 20`: version 2, 124 blocks, the last 4
being the system area. Directory, chain table and data work the same.)

Reading it (numbers are little-endian: `23 00` is 0x23 = 35):

- **`0x000` superblock (block 0):** `pfs1`, version `01`, block size
  `40 00` (64), `80 00` (128) blocks, `20` (32) directory entries.
- **`0x040` directory (blocks 1–8), 16 bytes per entry:** name, size,
  first block.
  - Entry 0 is all zeros: free. `a.txt`, and later `t`, lived there.
  - `log`: size `23 00` = 35 bytes, first block `0f 00` = 15.
  - `boot`: size `59 00` = 89 bytes, first block `0d 00` = 13.
- **`0x240` chain table (blocks 9–12):** 2 bytes per block; block *n*'s
  entry is at `0x240 + 2n`.
  - Block 13 (`0x25a`): `10 00` = next is block 16. `boot` is 89 bytes,
    more than one 64-byte block, so it's a chain of two blocks, and
    they aren't even neighbours: the FAT idea at work.
  - Block 14 (`0x25c`): `00 00` = free.
  - Blocks 15 and 16 (`0x25e`, `0x260`): `ff ff` = END.
- **Data, block *n* at *n* × 64:**
  - Block 13 (`0x340`): the first 64 bytes of `boot`.
  - Block 16 (`0x400`): its last 25 bytes, `ho hello from /fram/boot`.
  - Block 15 (`0x3c0`): `log`.
- **Deleted data stays until it's overwritten.** Free block 14 (`0x380`)
  reads `hi\nlo\nagain\n`: it held `a.txt` (`hello\nagain\n`), was
  reused for `t` (`hi\n`, overwriting only the first three bytes), and
  both were removed. `rm` frees blocks, it doesn't wipe them, as on a
  real disk. Worth knowing before storing anything sensitive.
- **`bf ff f7 ff` and runs of `00`:** whatever the chip held before. `mkfs`
  writes only the superblock, directory and chain table, never the data
  area, and a file only overwrites the bytes it needs.

### fsck: checking the filesystem

A power cut in the middle of a write can't damage a file (old or new,
never half), but it can leave **lost blocks**: blocks marked "in use"
that no file points to (the new copy was half written, or `rm` was cut
short). They don't hurt anything, they just take space. On a board that
gets unplugged at random moments while `remember` and cron write to the
FRAM, they'd slowly add up. `fsck` finds and frees them.

```
% fsck /fram
/fram: 4 files, 5 blocks in use, 106 free, no lost blocks
ok
```

- **At every boot, automatically.** Silent when all is well; it says
  `fram: freed 3 lost block(s), left by a power cut during a write`, or
  `fram: 1 damaged file(s), run: fsck /fram`. It checks the directory and
  chain table already cached in RAM, so it costs no FRAM reads.
- **What it checks:** every file has a valid name, a size of at most 1 KB,
  and a chain of exactly the right number of blocks, ending in END, with
  no block out of range, marked free, or used twice. No name appears
  twice. Every block in use belongs to a file.
- **What it fixes: only what's safe.** Lost blocks are freed, but only
  when every file checked out fine. A damaged file is reported, never
  "repaired": you decide (look with `cat`, then `rm`, then `fsck` again).
  With a damaged file around, nothing is freed at all: a "lost" block
  might be the rest of its chain.
- **Two files sharing a block** can't tell which one is wrong, so both are
  named: `damaged: b and c share block 14 (check both with cat, rm the
  wrong one)`. And `rm` of one of them never frees a block the other one
  still uses (2026-11-16: `rm` and overwrites skip any block another file
  reaches), so removing the wrong one doesn't take the good one with it.

### Hour counter (`/dev/hours`)

An operating-hours counter like a car's odometer: it only goes up, and
it survives power cuts at any moment, firmware updates, and `mkfs /fram`.

```
% cat /dev/hours
1234:30
% cat /dev/hours/status
ok
% cat /dev/hours | thresh 500 > /dev/led &     # LED on after 500 hours: a service interval
% echo set 0:00 > /dev/hours/ctl               # factory reset, deliberate
% echo set 1234:30 > /dev/hours/ctl            # a replacement board takes over the old count
```

- **Where it lives.** In the **system area**, the last 256 bytes of the
  FRAM (`0x1f00`–`0x1fff`), outside the filesystem. `mkfs` never touches
  it (decided 2026-11-15: formatting the storage must not reset the
  operating hours). Room for 7 counters; counter 0 is power-on hours,
  the others are reserved (e.g. heater hours on babywarmer).
- **How it counts.** With the RP2040's own timer, never the RTC: setting
  the clock or a flat RTC backup can't change it. A kernel task (not a
  job: `kill` can't stop it) saves once a minute. A power cut loses at
  most the minute in progress.
- **Why it can't go corrupt.**
  - Every counter is stored **twice** (copies A and B), each with a
    sequence number and a CRC32. Saves alternate A, B, A, ... At power-up
    the valid copy with the highest sequence number wins. A power cut
    can only damage the copy being written; the other one is intact and
    at most one minute older. Tested on the PC with *torn* writes: only
    1, 2, ... 15 of a record's 16 bytes reaching the chip. Every case
    came back as the old or the new value.
  - **Never backwards.** A save lower than the current value is refused.
    Only `/dev/hours/ctl` can lower it, on purpose.
  - **No wear.** FRAM takes ~10^14 writes; EEPROM or flash counters (often
    rated 100k–1M writes) wear out when saved every minute. That's the
    usual reason hour counters die.
  - **Both copies bad can't come from one power cut.** If it ever
    happens (a chip fault, a bug), the counter reads `corrupt`, stops
    counting, and **stays** corrupt across reboots until set by hand.
    It's never silently restarted at 0: that would hide what happened.
  - **A lost header doesn't reset anything.** The area only counts as new
    (all counters at 0) if neither the header nor any counter record is
    valid. A damaged header alone is rewritten; the counters are kept.
  - **An unreadable FRAM at boot is `error`, not "new".** Nothing is
    written that boot, so a bus glitch can never reset the counters.
  - **Even `bringup` can't take both copies.** Its FRAM test rewrites the
    chip in 32-byte chunks and restores each; a counter's copy A and B
    always fall in different chunks, so a power cut in the middle of the
    test damages at most one of them.
- **First boot with the counter**: `hours: new counter, starting at 0:00`.

Layout of the system area (`fs/hours.h`):

```
+0x00  header: "sys1", version 1, 7 counters, ..., crc32      16 bytes
+0x10  counter 0, copy A: seq, minutes, reserved, crc32         16 bytes
+0x20  counter 0, copy B                                        16 bytes
+0x30  counter 1, copy A ... up to counter 6, copy B at +0xe0
```

### What `rm` does, step by step

A PC simulation of the FRAM (same code as on the board), starting from a
fresh `mkfs` on an all-zero chip. (Made 2026-11-13, with the first
layout: `df` said 7360 total then; it's 7104 now. Everything else below
is unchanged.) A short file `a` and a two-block file
`fox`, built with four `>>` appends:

```
% echo hi > /fram/a
% echo the quick brown fox > /fram/fox
% echo jumps over the lazy >> /fram/fox
% echo dog, and back again, >> /fram/fox
% echo all day long. >> /fram/fox
% ls -l /fram
/fram/a                  3
/fram/fox                75
% df
/fram     7360 total   192 used  7168 free
```

**1. Before `rm`.** Directory, chain table, data:

```
% hexdump -s 0x40 -n 32 /dev/fram
00000040  61 00 00 00 00 00 00 00  00 00 00 00 03 00 0d 00  |a...............|
00000050  66 6f 78 00 00 00 00 00  00 00 00 00 4b 00 0f 00  |fox.........K...|
00000060
% hexdump -s 0x250 -n 16 /dev/fram
00000250  00 00 00 00 00 00 00 00  00 00 ff ff 00 00 10 00  |................|
00000260
% hexdump -s 0x340 -n 256 /dev/fram
00000340  68 69 0a 00 00 00 00 00  00 00 00 00 00 00 00 00  |hi..............|
00000350  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
*
00000380  74 68 65 20 71 75 69 63  6b 20 62 72 6f 77 6e 20  |the quick brown |
00000390  66 6f 78 0a 6a 75 6d 70  73 20 6f 76 65 72 20 74  |fox.jumps over t|
000003a0  68 65 20 6c 61 7a 79 0a  64 6f 67 2c 20 61 6e 64  |he lazy.dog, and|
000003b0  20 62 61 63 6b 20 61 67  61 69 6e 2c 0a 00 00 00  | back again,....|
000003c0  74 68 65 20 71 75 69 63  6b 20 62 72 6f 77 6e 20  |the quick brown |
000003d0  66 6f 78 0a 6a 75 6d 70  73 20 6f 76 65 72 20 74  |fox.jumps over t|
000003e0  68 65 20 6c 61 7a 79 0a  64 6f 67 2c 20 61 6e 64  |he lazy.dog, and|
000003f0  20 62 61 63 6b 20 61 67  61 69 6e 2c 0a 61 6c 6c  | back again,.all|
00000400  20 64 61 79 20 6c 6f 6e  67 2e 0a 00 00 00 00 00  | day long.......|
00000410  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
*
00000440
```

- `a`: 3 bytes, block 13 (`0x340`), chain `ff ff` = END.
- `fox`: `4b 00` = 75 bytes, first block `0f 00` = **15**; chain:
  block 15 (`0x25e`) → `10 00` = block 16; block 16 → END (at `0x260`,
  just past this window).
- Data: block 15 (`0x3c0`) and block 16 (`0x400`) hold all 75 bytes.
- **Block 14 (`0x380`) is free but not empty**: it holds `fox` *as it
  was before the last `>>`*. An append writes the whole file again into
  free blocks, and only then frees the old copy: that's what makes it
  power-cut safe (old or new, never half), and it leaves old versions
  behind in free blocks. Here the third version ended up in block 14,
  the fourth (current) in blocks 15–16.

**2. After `rm /fram/fox`.**

```
% rm /fram/fox
% ls -l /fram
/fram/a                  3
% df
/fram     7360 total    64 used  7296 free
% hexdump -s 0x40 -n 32 /dev/fram
00000040  61 00 00 00 00 00 00 00  00 00 00 00 03 00 0d 00  |a...............|
00000050  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
00000060
% hexdump -s 0x250 -n 16 /dev/fram
00000250  00 00 00 00 00 00 00 00  00 00 ff ff 00 00 00 00  |................|
00000260
```

`rm` changed exactly two things:

- **The directory entry** at `0x50` is all zeros: free.
- **The chain entries** of blocks 15 and 16 are `00 00`: free. `df`
  agrees: 192 → 64 bytes used.

And one thing it did **not** change: **the data**. A hexdump of
`0x340`–`0x440` after `rm` is byte for byte the same as before: the
whole text is still in blocks 14, 15 and 16. Nothing points at it any
more, so `ls`, `cat` and `df` can't see it, but the bytes are there
until a new file needs those blocks.

**3. A new file reuses the space.**

```
% echo new > /fram/b
% hexdump -s 0x40 -n 32 /dev/fram
00000040  61 00 00 00 00 00 00 00  00 00 00 00 03 00 0d 00  |a...............|
00000050  62 00 00 00 00 00 00 00  00 00 00 00 04 00 0e 00  |b...............|
00000060
% hexdump -s 0x250 -n 16 /dev/fram
00000250  00 00 00 00 00 00 00 00  00 00 ff ff ff ff 00 00  |................|
00000260
% hexdump -s 0x380 -n 16 /dev/fram
00000380  6e 65 77 0a 71 75 69 63  6b 20 62 72 6f 77 6e 20  |new.quick brown |
00000390
```

- `b` takes the first free directory entry (the one `fox` had) and the
  first free block, 14.
- Only its 4 bytes are written: `new\n` overwrites `the ` and the rest
  of the old text, `quick brown fox ...`, stays in the block behind
  `b`'s end. `cat /fram/b` shows `new`, because the size says 4.

That's the same thing seen in the real dump above, where block 14 read
`hi\nlo\nagain\n`. Like a real disk: deleting frees space, it doesn't
erase. **Overwriting doesn't wipe either**: `echo x > /fram/secret`
writes the new contents into *free* blocks first and only then frees
the old ones (that's the power-cut safety), so the old bytes stay where
they were. Really wiping a file needs a dedicated tool (an idea for
later, see `TODO.md`: `shred`, or an `rm` that zeroes blocks).

### Extending plan2040

The rule from picoos holds: **a device owns hardware, a program only
ever touches paths** (`fs_open`/`fs_read`/`fs_write`/`fs_close`). No
`ioctl()`: a device that needs another behavior gets another file, as in
Plan 9 (e.g. `/dev/rtc` and `/dev/rtc/vl`, not one file with modes).

**A device** is a `device_t` in `dev/<name>.cpp`: a path, optional
open/close, and `read`/`write` that speak plain text. Template, from
`dev/led.cpp`:

```c++
static int led_read(char *buf, int len)
{
    return snprintf(buf, len, gpio_get(PIN_ALARM_LED) ? "off\n" : "on\n");
}

static int led_write(const char *buf, int len)   // buf is NOT nul-terminated
{
    if (len >= 2 && strncmp(buf, "on", 2) == 0)  { gpio_put(PIN_ALARM_LED, 0); return len; }
    if (len >= 3 && strncmp(buf, "off", 3) == 0) { gpio_put(PIN_ALARM_LED, 1); return len; }
    return -1;                                    // rejected
}

static const device_t dev_led = {"/dev/led", 0, 0, led_read, led_write};

void dev_led_register(void) { fs_register(&dev_led); }
```

**A program** is a `program_t` in `prog/<name>.cpp`: piped input + argv
in, text out. Template, from `prog/uptime.cpp`:

```c++
static int uptime_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    int fd = fs_open("/dev/uptime");
    if (fd < 0) return -1;
    char buf[16];
    int n = fs_read(fd, buf, sizeof(buf) - 1);
    fs_close(fd);                                 // always close: files use open-file slots
    if (n < 0) return -1;
    buf[n] = '\0';
    unsigned long s = strtoul(buf, 0, 10);
    return snprintf(out, outlen, "up %lud %02lu:%02lu:%02lu\n", s / 86400, (s / 3600) % 24, (s / 60) % 60, s % 60);
}

static const program_t prog_uptime = {"uptime", uptime_run};

void prog_uptime_register(void) { prog_register(&prog_uptime); }
```

Then: add its name to the config (`PLAN2040_DEVS` or `PLAN2040_PROGS`
in `configs/<name>.cmake`). The register function must be called
`dev_<name>_register()` / `prog_<name>_register()`, after the file's name;
the build generates the call. `ls` shows it right away.

**A mount** is a `mount_t` (`kernel/fs.h`): a prefix and the functions
of a filesystem. `dev/fram.cpp` is the example: twelve lines that put
`fs/framfs.h` at `/fram`.

Capacities (2026-11-15): 64 devices (`FS_MAX_DEVICES`, 21 used), 48
programs (`PROG_MAX`, 25 used), 4 mounts (1 used), 4 files open at once,
20 background jobs, 32 tasks (23 used: the shell, the hour counter,
cron, the 20 job slots).
Every table says so loudly on the console when it's full, rather than
dropping an entry silently (a lesson picoos learned three times).

### Known limits

- **Pipes pass whole buffers, 4 KB each** (`STAGE_BUF`, was 1 KB until
  hexdump), not streams. Long output (a big `hexdump`) has to be paged
  with `-s`. Files are at most 1 KB, separately (`fs/framfs.h`).
- **At most 15 arguments per program** (`JOB_MAX_ARGS 16`, the program
  name included; was 5 until 2026-11-16), and a line is at most 95
  characters. More words fail with `too many args in one stage (max 15)`.
- **Quotes, but no variables, no `$(...)`, no backslash escapes** in the
  shell. `label` covers the most common need ("some text: a device's
  value").
- **One shared poll rate** for all background jobs (150 ms).
- **`hyst` keeps one state for everyone**: two `hyst` jobs at once would
  share it (inherited from picoos, documented in `prog/hyst.cpp`).
- **One core, cooperative**: a slow device read (I2C) holds everything up
  for its duration. Core 1 is still free.

### Test log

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

## `bringup` — board test

Kept as a permanent test program: flash it whenever a board needs
checking. One program for every board (`boards/bringup.cpp`, since
2026-11-21): it tests what the board's `board.h` describes, and its
banner names the board (`cpu_rp2040 bring-up`, `babywarmer bring-up`).

`build/bringup.uf2` is a standalone test, no OS. Every output is
switched off first (`board_pins_init()`; on babywarmer that includes
the heater SSR and the safety relay, which bringup never switches on).
On boot (it waits up to 5 s for a USB serial terminal to attach) it runs:

- an I2C scan, expecting `0x50` (FRAM) and `0x51` (RTC); on a board
  with a second bus (babywarmer) both buses, `local` and `header`,
  the header bus expecting `0x48` (ADS1115) and `0x52` (EEPROM)
- a non-destructive test of all 8 KB of FRAM: every byte is written
  with a pattern and its inverse, then restored, plus an address-line
  aliasing check
- an RTC check: control registers, sane date/time fields, seconds
  actually ticking, and the VL (voltage-low) flag
- on a board with an EEPROM (babywarmer: 24C512): its last page
  written with a pattern and its inverse, then restored, plus the same
  address-line check as the FRAM's (a 24C256 fitted where `board.h`
  says 24C512 shows up there: `0x8000` lands on `0x0000`). An EEPROM
  wears (~1M writes per cell), so it isn't tested cell by cell: ~20 page
  writes per run

then prints a summary and drops into a `>` prompt:

| Command | |
|---|---|
| `all` | run every test again |
| `scan` / `fram` / `rtc` / `eeprom` | run one test (`eeprom` only on a board with one) |
| `time` | print the RTC date/time |
| `set YYYY-MM-DD HH:MM:SS` | set the RTC (clears VL) |

Meanwhile the alarm LED (GPIO1) blinks at 1 Hz and every push-button
press/release is printed (mute, up, down, manual, start, lamp).

## Resources and future hardware

### What plan2040 uses now (measured 2026-11-12, updated 2026-11-13 with hexdump)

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

### With babywarmer and the ST7735 TFT back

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

### Recommendation

**Stay on RP2040 + 2 MB for babywarmer + TFT.** Flash and RAM won't be
the problem: ~10 % and ~17 %. CPU time won't either: babywarmer ran this
on one core with the second idle, and PID at 1 Hz in software floating
point is nothing.

**For the next PCB, in order of value:**

1. **A bigger FRAM in the same SOIC-8 footprint.** The cheapest real
   improvement. A 32 KB part with the same 2-byte addressing (e.g.
   Infineon/Cypress FM24V02A or FM24W256, check the datasheet pinout
   against the FM24CL64B) needs no driver change: set `FRAM_SIZE` to
   32768 in `boards/cpu_rp2040/board.h` and `mkfs /fram`. The filesystem format already
   scales (16-bit chain entries). Parts of 128 KB and up (FM24V10) use
   17-bit addresses, which needs a small driver change.
2. **A flash footprint that takes bigger W25Q parts.** All W25QxxJV share
   the same 8-pin pinout, but the 2×3 mm USON of the W25Q16JVUXIQ isn't
   offered in every size; a WSON-8 6×5 mm or SOIC-8 208-mil footprint
   takes 2–16 MB parts (check availability per size). RP2040 handles up
   to 16 MB; software only needs `PICO_FLASH_SIZE_BYTES`. Only worth it
   for big assets (images, fonts) or a flash filesystem.
3. **RP2350 only when you need what it adds**, not for babywarmer:
   - It is **not pin compatible** with RP2040: RP2040 is QFN-56; RP2350A
     is QFN-60 (30 GPIO) and RP2350B QFN-80 (48 GPIO). Power is different
     too: the RP2350 has an on-chip switching regulator that needs an
     external inductor. It's a new layout, not a chip swap. (The Pico 2
     module is pin compatible with the Pico module; the chips aren't.)
   - What it adds: 520 KB RAM, two Cortex-M33 at 150 MHz with a hardware
     FPU, secure boot, and on the RP2350B, 48 GPIO. RP2354A/B versions
     have 2 MB flash inside the package, so no external flash chip.
   - Early RP2350 silicon (A2 stepping) has erratum E9, about GPIO inputs
     and internal pull-downs; later steppings fix it. Buttons here use
     pull-ups, but check the stepping you buy.
   - Software moves easily: same pico-sdk (`PICO_PLATFORM=rp2350`), and
     plan2040 only uses plain SDK calls. Two things to check then: the ADC
     channel of the temperature sensor differs on RP2350B, and
     `bringup` gets a pin map for the new board.

   If a redesign happens anyway (more GPIO for a bigger project), RP2350B
   + a bigger FRAM in one go is the natural step.

## License

MIT — see [LICENSE](LICENSE).
