# plan2040

A Plan 9-flavored little OS for small CPUs: every device a file, small
programs, pipes, background jobs, scripts as files, a `%` shell. One
source tree for all boards: each firmware is described by a config file
(`configs/`), Plan 9 kernel-config style (see "Source tree and configs").
How it got here: [`HISTORY.md`](HISTORY.md).

It runs on **cpu_rp2040**, a small, general-purpose RP2040 board, and on
the **babywarmer** (`configs/babywarmer.cmake`, `apps/babywarmer/`).
The cpu_rp2040 PCB is derived from the babywarmer board: same RP2040, power
supply, crystal, QSPI flash, CD4093/CD4013 on/off logic and USB, with
two header rows exposing all GPIOs, plus:

- **PCF8563T** real-time clock (I2C1, address `0x51`; `INT`/`CLKOUT` on pads only)
- **FM24CL64B** 8 KB FRAM (I2C1, address `0x50`; `WP` tied to GND)

Pin map: [`boards/cpu_rp2040/board.h`](boards/cpu_rp2040/board.h). Ideas and open items: [`TODO.md`](TODO.md).

## The name: plan2040

*plan* for Plan 9 from Bell Labs, whose ideas this OS re-uses, and the
number is the CPU it runs on: the RP2040. A CDP1802 version would be
**plan1802**, an RP2350 build **plan2350**. Why this name and not
others: [`HISTORY.md`](HISTORY.md#the-name). The code lives at
[github.com/leonhiem/plan2040](https://github.com/leonhiem/plan2040).

## Hardware notes

- **Chip revision: RP2040 B2.** Read from the boot ROM's version byte
  (`hexdump -s 0x13 -n 1 /dev/mem` → `03`).
- **GPIOs are 3.3 V only, never wire a load to +5 V.** An LED from +5 V
  to a pin leaks 5 V into the pin's protection diode whenever the pin is
  high or unconfigured (every reset and boot); RP2040 pins tolerate at
  most IOVDD + 0.5 V. Anything that really needs 5 V gets a transistor or
  MOSFET in between.
- **Unconfigured pins have a pull-down: an LED to 3V3 on one glows.** At
  reset every RP2040 GPIO is an input with a ~50 kΩ pull-down, which lets
  a few tens of µA through an LED (3V3 → LED → 220 Ω → pin: dim, 1.5 V on
  the pin). So outputs are switched off first thing at boot
  (`board_pins_init()`, also in `bringup`).
- **The push buttons have no external pull-ups:** the RP2040's internal
  pull-ups are switched on in software (`buttons_init()`): 3.3 V
  released, 0 V pressed.

### babywarmer GPIOs (now)

Every GPIO of the RP2040 on the babywarmer (the cpu_rp2040 board wired
into the babywarmer PCB; the next PCB the same without the wires), as
`boards/babywarmer/board.h` has them. The outputs are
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
| 18 | | kept for the 9P UART to other boards (UART0 CTS); on the new PCB to the MAX3232 | |
| 19 | | kept for the 9P UART to other boards (UART0 RTS); on the new PCB to the MAX3232 | |
| 20 | `PIN_TFT_LED` | TFT backlight | out, 1 = on |
| 21 | `PIN_TFT_RST` | TFT reset | out |
| 22 | `PIN_TFT_SCK` | TFT spi0 SCK | out, SPI |
| 23 | `PIN_TFT_MOSI` | TFT spi0 TX (MOSI) | out, SPI |
| 24 | `PIN_TFT_DC` | TFT data/command | out |
| 25 | `PIN_TFT_CS` | TFT chip select | out |
| 26 | `PIN_CURRENT_ADC` | heater current sense (ADC0) | in, analog |
| 27 | `BUTTON_PIN_LAMP` | LAMP button (was GPIO29 on the old PCB: wired over) | in, 0 = pressed |
| 28 | | kept for the 9P UART to other boards (UART0 TX); on the new PCB to the MAX3232 | |
| 29 | | kept for the 9P UART to other boards (UART0 RX); on the new PCB to the MAX3232 | |

The TFT pins (20-25) are the same for both panels, the 4" ST7796 and
the 1.8" ST7735. The ST7796 module's MISO and touch interrupt (PEN) are
not connected; its touch chip select (CS2) is tied to 3.3 V (touch unused).
GPIO 18, 19, 28 and 29 are cpu_rp2040's UART0 link (`/dev/eia0`, the
same pins), not used by the babywarmer firmware (no `eia` in
`configs/babywarmer.cmake`). The new PCB takes them to a MAX3232E (at
3.3 V) and a 2x5 header in the PC motherboard COM-port layout (header pin
n = DE-9 pin n), for a ribbon cable to a DE-9 with pins: 2 RXD, 3 TXD,
5 GND, 7 RTS, 8 CTS; 1, 4, 6 and 9 not connected, 10 none. 115200 baud
would suit it (a plain MAX3232 isn't made for 1 Mbaud).

The UART on the new PCB (MAX3232E, SOIC/DIP-16 pin numbers: check the
datasheet of the part used):

```
                 3V3                                       2x5 header
                  |                                      (= DE-9 pin n)
                [10k]       +----------------------+
                  |         |       MAX3232E       |
  GPIO28 (TX)  ---+------ 11| T1IN          T1OUT  |14 ---------- 3  TXD
                 3V3        |                      |
                  |         |                      |
                [10k]       |                      |
                  |         |                      |
  GPIO19 (RTS) ---+------ 10| T2IN          T2OUT  |7  ---------- 7  RTS
                            |                      |
  GPIO29 (RX)  <--------- 12| R1OUT          R1IN  |13 <--------- 2  RXD
                            |                      |
  GPIO18 (CTS) <---------  9| R2OUT          R2IN  |8  <--------- 8  CTS
                            |                      |
  3V3 ------------+------ 16| VCC             GND  |15 ---+------ 5  GND
                  |         |                      |      |
              C5 ===        |                      |     GND
                  |         |                      |
                 GND        |                      |
              +---------- 1 | C1+              V+  |2  ---||--- GND   C3
           C1 ===           |                      |
              +---------- 3 | C1-              V-  |6  ---||--- GND   C4
              +---------- 4 | C2+                  |
           C2 ===           |                      |
              +---------- 5 | C2-                  |
                            +----------------------+
  C1..C5: 100 nF, close to the chip.  Header pins 1, 4, 6, 9, 10: not connected.
```

- VCC at **3.3 V**, so R1OUT and R2OUT (to GPIO29 and 18) never go
  above 3.3 V. All five capacitors 100 nF (the datasheet's value at
  3.3 V), close to the chip.
- The 10k pull-ups hold TX and RTS high during reset and boot (against
  the RP2040's ~50k pull-downs: about 2.75 V, a logic high for the
  MAX3232): TX idle, RTS "not ready", so the other side waits. The UART
  driver takes over once it starts. The receivers need none: the
  MAX3232's own ~5k pull-downs on R1IN/R2IN keep RX idle and CTS "not
  ready" with no cable.
- The header carries RS-232 levels (about ±5 V), never to a 3.3 V UART
  directly. The cable: a motherboard COM-port cable, 2x5 to a DE-9 with
  pins (check: header pin 3 to DE-9 pin 3); to a PC's USB-RS-232
  adapter or another board, a crossed (null-modem) cable with sockets on
  both ends. A DE-9 on the case: its shield to the chassis, not to GND
  (pin 5).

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
- **First power-up contents are garbage:** random date and time
  registers, and `control_2`'s unused bits 7–6 come up random
  (`0x80`/`0xc0`). A driver should write `control_2` explicitly at init,
  not trust its power-on value.
- **CLKOUT is on by default** (32.768 kHz square wave on its pad). The
  pad isn't wired to anything, so a driver should switch it off
  (register `0x0D` = `0x00`): it costs extra backup current for nothing.
- **INT and CLKOUT** are on pads only, not connected to a GPIO yet. A
  wire to a free GPIO later makes RTC alarms/timer interrupts possible.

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

## Building

The toolchain setup (Slackware paths, adjust for your system):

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
numbers and the terminal talks to the wrong one. Every board has its own USB serial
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

One tree for every board and every firmware. The layers, from the
same-everywhere core outwards:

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
| `configs/<name>.cmake` | one firmware: board, devices, programs, sizes: `cpu_rp2040`, `cpu_rp2040_tft` (the same with a 4" TFT as a second console), `babywarmer` | one per firmware |
| `apps/<app>/` | an application's own `dev/`, `prog/`, `scripts/` and other sources: babywarmer | per application |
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

**Buses and chips are a fact of the board**, so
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
babywarmer PCB; the next PCB is the same without the wires (the same
GPIOs, the same firmware). Build it in its own directory:

```sh
mkdir -p build-babywarmer && cd build-babywarmer
cmake -DPLAN2040_CONFIG=babywarmer ..
make -j$(nproc)
```

**The babywarmer app** (`apps/babywarmer/`): the sensors, the outputs,
the control, the guard and the TFT.

| Device | | |
|---|---|---|
| `/dev/skintemp` | read | Skin temperature, °C (`36.5`): the skin NTC on ADS1115 channels 0-1. Answered at once from the background sampling (below). When there's no fresh reading: `/dev/skintemp: ADS1115 (0x48, header bus) not answering`. |
| `/dev/ambient` | read | Room temperature, °C: the room NTC on channels 2-3. Same. |

**Background sampling** (`apps/babywarmer/ntcadc.cpp`):
the "adc" kernel task keeps the ADS1115 converting, skin and room in
turn, each about every 100 ms, and never waits for a conversion (our own
driver, `drivers/ads1115.cpp`). Measured on the PC (`adctest`): ~1.3 % of
the CPU; a change shows within ~70 ms. When the chip stops answering it
tries again once a second (a stuck bus then costs ~1 % of the CPU, the
panel stays quick), the devices fail after 1.5 s with the reason (one
glitch never shows), and they're back within a second of the fix.

| Device | | |
|---|---|---|
| `/dev/current` | read | Heater current sense, raw ADC counts 0..4095 (GPIO26, 8 samples averaged). |
| `/dev/heater` | read/write | Heater power 0-100 % (`25`, `50.5`; `on` = 100, `off` = 0; clamped). Time-proportional: the SSR (GPIO11) is on for that share of every 15 s window, switched by the `tpo` kernel task every 100 ms; the bargraph (GPIO16, PWM ~3 kHz) shows it. Reading gives what's applied. Heats only with the safety relay energized. |
| `/dev/heater/ssr` | read | The SSR right now and how long it has been so, in ms: `on 1300`, `off 200`. What the heater-current check judges. |
| `/dev/heater/off` | read/write | Seconds since the heater last heated (the SSR on), `none` if not since boot. 300 or more: the rod is cold, and heating in auto or safe starts with the rod warm-up (below). The resume saves it and writes it back after a power cut (+ the time off; a cut of 10 minutes or more: not written, cold). |
| `/dev/heater/rod` | read/write | The rod warm-up, one for `warmer` and the guard: `echo start` begins one if the rod is cold and none is running; read: the seconds to go, or `off`. A warm-up begun by one carries on when the other takes over (e.g. the sensor found unplugged a few seconds after power-up). |
| `/dev/relay` | read/write | The mechanical safety relay (GPIO17): `on` = energized, the heater may run; `off` = released. |
| `/dev/alarm` | write | Buzzer (GPIO0) + alarm LED (GPIO1): `on` both, `muted` LED only, `off` neither. |
| `/dev/seg7big`, `/dev/seg7small` | write | The two 3-digit displays: a number, up to 3 digits right-aligned, `.` lights the dot after the middle digit (`36.5`). More digits: the first three show. The letters `S` (as a 5), `E` and `n` count as digits: `ledwire` writes `SEn` while the skin sensor can't be read; so does `-` (the middle segment): `-2.5`. No digits (e.g. `echo off`): blank. |
| `/dev/seg7big/blink` | read/write | `on`: the big display blinks its value (0.5 s on, 0.5 s off; the "seg7" task); `off`: steady. `ledwire` sets it in safe, with `SEn` while the skin sensor can't be read (also in none), and in auto while the skin reads 0.5 °C or more above the setpoint (until 0.3 °C or less), or 0.5 °C or more under it once the warm-up has reached it (`/dev/guard/under`). |
| `/dev/leds`, `/dev/leds/<name>` | write; read/write | The 7 front-panel LEDs (`aut warm low high fail chk man`): `echo "man on" > /dev/leds`, or `echo on > /dev/leds/man`. |

Every output is off at power-up (`board_pins_init()`: SSR off, relay
released, buzzer silent) and changes only by a write to its device; the
7-segment displays and LEDs light up for a 1 s lamp test at boot.

The control, as devices that hold values and programs that run as jobs
(see the comments in each file for the details):

| Device | | |
|---|---|---|
| `/dev/setpoint` | read/write | Skin setpoint, 30.0-37.0 °C; UP/DOWN go by the stops .0 .2 .4 .5 .6 .8 (at most 0.2 °C a step, as IEC 60601-2-21 allows, with 36.5 reachable; `adjust`'s list of stops), default 35.0, at most 37.0 (the users). |
| `/dev/setpoint/raised` | read | How many times the setpoint was raised by 2 °C or more (counted 5 s after the last press): `warmer` boosts again if the skin is more than 3 °C below it, and the guard watches that as a warm-up. |
| `/dev/heaterauto` | read/write | `on` = auto (the PID), `off` = manual (`/dev/percent`). Starts `on` (auto), as the field warmer. Every switch to manual sets `/dev/percent` to 10 (the field warmer's customer request). |
| `/dev/percent` | read/write | Manual heater power, 0-80 (the field warmer's maximum), default 10. |
| `/dev/pid/kp`, `ti`, `td` | read/write | The PID's tuning (3.0 %/°C, 200 s, 5 s), read by `warmer` every second. |
| `/dev/pid/min`, `max`, `outmax`, `band` | read/write | The PID's part around the feed-forward within `min`..`max` (-35..+50 %), the total at most `outmax` (100 %); the integral only moves while the skin is within `band` (1.0 °C) of the setpoint. |
| `/dev/pid/integral`, `ff` | read | What `warmer` uses now: the integral and the feed-forward, 3.5 % per °C of (setpoint − room) (`feedforward.h`; 48 % at 37.3 °C in a 23.4 °C room; the room sensor down: the last room for 10 minutes, then 24 °C). |
| `/dev/state` | read/write | The phase: `idle rod boost coast pid safe` (written by `warmer`). |
| `/dev/autopower` | read/write | The power auto mode asks for (from `select`; in safe, what the guard heats with). |
| `/dev/alarm/heater`, `temphigh`, `templow`, `sensor`, `room`, `check` | read/write | The alarm conditions (written by the guard): `off`, `warn: <why>` (the LEDs and the TFT show it; `temphigh` also beeps every 5 s, `alarm -w`; `templow` never sounds: the boot script leaves it out of `alarm` (the users, see below); `sensor` beeps once as it starts, `alarm -1`) or `on: <why>` (the continuous buzzer too, except `templow`). `temphigh`/`templow`: the skin 1 °C off the setpoint warns, 2 °C alarms (below); `temphigh` only with the skin above 35.5 °C. `sensor`: `warn` in safe, `on` in none. `room`: the room sensor down in auto, `warn` (CHK only). `check` is manual mode's "check the baby". Reasons, e.g.: `on: no current while switched on (element, fuse or SSR?)`, `on: current while switched off (SSR stuck on?), relay held off`, `on: skin 24.0 C, more than 3 C below the setpoint for 20 s (sensor off the baby?)`. |
| `/dev/guard` | read | The guard's verdict on the skin reading, with the reason: `ok`, `safe: <why>`, `none: <why>` (see "The guard" below). |
| `/dev/guard/under` | read | `on` while the skin is 0.5 °C or more under the setpoint (until 0.3 °C), with LOW's quiet rules: auto with a trusted reading, the warm-up reached (within 0.8 °C), not in the coast, the setpoint steady for 10 min. `ledwire` blinks the big display on it. |
| `/dev/guard/blind` | read/write | Seconds since the last "blind" heat (the warm-up's boost, or safe/none in auto, lasting a minute or more), `none` if none yet. Within 5 minutes of it a new start of auto (a power cycle, or MANUAL twice) goes to safe instead of a new boost. The resume saves it in `/fram/resume` and writes it back after a power cut. |
| `/dev/heater/limit` | read | The guard's say over the heater: `cap 100.0` (the jobs' power, at most that) or `set 39.0` (the guard's own power, whatever the jobs ask). |

| Program | What it does |
|---|---|
| `warmer` | the skin control, the field-tested `warmer.cpp`'s state machine, once a second: idle (manual) → rod (80 %, 45 s, only with a cold rod: the heater off 5 minutes or more, `/dev/heater/off`) → boost (80 %, while the skin is more than 3 °C below the setpoint) → coast (0 %, 45 s) → pid (feed-forward for the room + PID, at most 100 %); a rod warm-up goes on to boost or, within 3 °C, straight to the PID; back to boost when the setpoint is raised by 2 °C or more and the skin is more than 3 °C below it; `safe` while the guard says so, then a new warm-up (rod if cold, boost if more than 3 °C below, else the PID fresh from the feed-forward). Its output is the auto power: `warmer > /dev/autopower &` |
| `alarm <cond...>` | buzzer + alarm LED from the conditions; MUTE silences the buzzer for a minute |
| `ledwire` | the front-panel LEDs from mode, phase and alarms |
| `monitor` | one status line, for `watch`: the field warmer's columns (`state setp skin amb heat low high curr fail warn pid_i pid_pm`, plus `ff`), so logs compare with the April 2026 field logs |

**The TFT**: the babywarmer screen, one of two panels with the same
pins, chosen when building (`-DBABYWARMER_TFT=st7796`, the default, or
`st7735`; one uf2 per panel, a build directory each, e.g.
`build-babywarmer-st7735`): the 4" ST7796 (480×320 landscape) or the
1.8" ST7735 (160×128). Each is a blackbox copy of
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
| `/dev/tft/face` | read/write | The baby's face: `cold`, `warming`, `ok` or `hot`. `tftwire` sets `warming` during the warm-up's boost (the ST7796: the neutral baby with WARMING UP; the ST7735: its cold face), `none` in the coast after it (heater 0 %: the neutral baby without the text), after that from the skin vs the setpoint (more than 1 °C below or above, 0.2 °C hysteresis; `hot` only with the skin above 35.5 °C, else `ok`), not from the alarms, so it shows how warm the baby is; `none` (no face, st7735's `BABY_NONE`) in manual and while the guard doesn't trust the reading. |
| `/dev/tft/heater` | read/write | The heater bar, 0-100. |
| `/dev/tft/setpoint` | read/write | The setpoint, e.g. `36.5` (`none` or `0`: `--.-`); `tftwire` copies `/dev/setpoint`. The ST7796 shows it in auto mode, steady (no blinking while it's set); the ST7735 has no room for it. |
| `/dev/tft/panel` | read | `st7796` or `st7735`: the panel this firmware is built for. |
| `/dev/tft/apgar`, `apgarreset` | read/write | Pulses (`on` for a tick) the display edge-detects: `apgar` starts, pauses or continues the APGAR clock (a paused clock blinks); `apgarreset` sets it to 00:00, stopped. `tftwire`: START's short press (on release) and START held 2 s. |
| `/dev/tft/mode` | read/write | `graphical` (the warmer screen) or `text` (the console). |
| `/dev/tft/backlight` | read/write | `on` / `off`. The 4" panel is dark from power-up until written (the boot script lights it once the hours are on the text screen), lit after the next redraw so what was written before is on screen; nothing lit it 10 s after the display started (a `/fram/boot` without the line): lit anyway, `tft: backlight on by itself` on the console. The 1.8" panel is lit from power-up. |
| `/dev/tft/seek`, `text`, `clear` | write; read/write; write | Text mode: cursor row 0-15, a line at the cursor (then the next row), clear the screen. `echo Heater: 42 > /dev/tft/text`. |

`tftwire` feeds the screen; the `tftflush` kernel task redraws it every
20 ms (a task, not a job, so `kill` can't freeze the screen). `run tftmon`
(`apps/babywarmer/scripts/tftmon`) shows ten values on the text console
once, `loop tftmon` every second; `echo graphical > /dev/tft/mode` goes
back. `scripts` lists both built-in scripts. At power-up the boot script
shows the machine hours for 2 s on the text console's first line
(`hours = 1234:30`, from `/dev/hours`) and two lines lower the release
(`version = v1.0`, `/dev/version/release`), then the warmer screen; its
jobs already run meanwhile. The 4" panel stays dark until the hours are
drawn (`/dev/tft/backlight`), so the warmer screen doesn't flash by first.

**The guard** (`apps/babywarmer/dev/guard.cpp`): all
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
| −0.5 °C (back at −0.3) | the big display blinks, with LOW's quiet rules (not in a warm-up, the coast, 10 min after a setpoint change) | guard (`/dev/guard/under`), `ledwire` |
| ±1 °C (back 0.2 inside) | HIGH/LOW warn: LED, TFT, a beep every 5 s (HIGH only: LOW never sounds, the users); the TFT face cold/hot (also during a warm-up). HIGH and hot only with the skin above 35.5 °C (back below 35.3; `hot.h`): below it isn't dangerous, however low the setpoint; the face is ok instead | guard; `tftwire` (face) |
| ±2 °C (back 0.2 inside) | HIGH/LOW on: HIGH the buzzer (also above 35.5 °C skin); LOW its LED only | guard |
| −0.8 °C | a warm-up counts as reached: LOW (its LED) and the under blinking may come from then on | guard |
| −1 °C | the PID's integral only moves within 1 °C (`/dev/pid/band`) | `warmer` |
| −2 °C, falling > 0.08 °C/s for 3 s | safe (sensor off the baby) | guard |
| −3 °C | the boost ends (then 45 s coast); a setpoint raise further below boosts again; below it for 20 s: safe; within it for 2 min: back from safe | `warmer`, guard |
| +3 °C | the relay drops | guard |

**On purpose not as IEC 60601-2-21's deviation alarm** (an alarm at 1 °C off
the setpoint), from the users' feedback: HIGH sounds only with the skin
above 35.5 °C, and LOW doesn't sound at all, its LED and the blinking big
display only. Entering safe mode still beeps once (`alarm -1
/dev/alarm/sensor`). A baby that really cools 3 °C under for 20 s is
taken as a sensor off the baby (safe: one beep, 90 % of the feed-forward),
and that beep is then the only sound: accepted, safe mode catches the
sensor off the baby well.

**The words files use to talk to each other.** These words are what one
part reads from another; changing one means changing its readers too:

| File | Words | Read by |
|---|---|---|
| `/dev/guard` | `ok`, `safe: <why>`, `none: <why>` | `warmer` (`ok`), `ledwire`, `tftwire`, the resume (`none`) |
| `/dev/resume` | `not yet ...`, `restored: ...`, `defaults: ...` | the guard (waits while `not yet`) |
| `/dev/alarm/<name>` | `off`, `warn: <why>`, `on: <why>` | `alarm`, `ledwire`, `tftwire`, `monitor` |
| `/dev/heaterauto` | `on`, `off` | nearly everything |
| `/dev/state` | `idle`, `rod`, `boost`, `coast`, `pid`, `safe` | `select` (the small display), `ledwire` (WARM), `tftwire` (WARMING UP), `monitor` |
| `/dev/guard/blind` | seconds, or `none` | the resume (saves it, writes it back) |

Deliberately no cleverer plausibility checks (Leon: too many false
alarms, a ceiling fan already makes the heater work harder). Known
limit: a sensor lying on the mattress under the heater warms up and
isn't caught. The guard's decision acts in `tpo_apply()`, within 100 ms.

**What the nurse sees** (`ledwire` and
`tftwire` show it from `/dev/guard`, the boot script's `select` picks the
small display's value from `/dev/state`):

| | ok | safe | none |
|---|---|---|---|
| CHK LED, TFT SENSOR icon + triangle | off | on / blinking | on / blinking |
| big display | the skin temperature | **the reading, blinking**: shown, not trusted (it may be the room); **SEn, blinking** if the skin sensor can't be read | **SEn, blinking**: no reading |
| small display | the setpoint (auto) or the manual % | the setpoint (the bargraph shows the power) | the manual %, UP/DOWN adjust it |
| MODE (LEDs, TFT) | auto/manual | auto | **manual** (the guard switched) |
| buzzer | - | sounds, MUTE silences it for 1 min | the same |
| console | - | `guard: safe: <why>, heating N % from the room (T C)` once | `guard: none: <why>, manual at N %` once |

Putting the sensor back is all a nurse has to do: 2 minutes later the
warmer is back on skin control by itself (or MANUAL, to take over).

**The boot script** (`apps/babywarmer/scripts/boot`) wires the control
together: MANUAL toggles auto/manual, UP/DOWN adjust the
setpoint or the manual percent, `warmer` computes the auto power and
`follow` sends it or the manual power to `/dev/heater`, the displays
follow, `alarm` and `ledwire` show the alarms, and `tftwire` feeds the
TFT. `jobs` lists the 10 jobs it starts. Unlike other boards, the
babywarmer **never** lets `/fram/boot` replace it (`FRAM_BOOT=0` in its
config): a warmer in use always runs the tested wiring; on the bench
`run /fram/boot` runs a boot file by hand.

**The NTC table** (`apps/babywarmer/ntclut.cpp`, `dev/ntc.cpp`). Both NTCs (MF58 10k B3950, each in a Wheatstone bridge on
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
# skin + room NTC, measured in water baths (an example)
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

**The rod warm-up.** A heater that hasn't heated for 5 minutes or more
(`/dev/heater/off`, across a power cut too) has a cold rod. When heating
starts in auto (auto on, back from safe, a raise that boosts) the warmer
first gives it 80 % for 60 s (`rod`: WARM lit, the TFT's WARMING UP, as
the boost), then boosts or, with the skin within 3 °C, goes straight to the
PID. When the guard starts heating by itself (safe in auto) it does the
same: 80 % for 60 s, said once on the console (`guard: the heater rod is
cold: 80 % for 60 s first`), then its safe power. It's one warm-up for both (`/dev/heater/rod`): when the guard takes over in the middle of warmer's, it carries on with the seconds left. Not in manual: the
nurse's power is hers. Only the start of heating: a heater asked 0 % for
a while (a warm room) doesn't get one in the middle. The numbers are in
`warmup.h` (`ROD_COLD_S`, `ROD_S`).

**The control follows the field warmer**: `../warmer/warmer.cpp`
(LH20260427) is the only firmware tested for real (a real heater, NTC
and room). In PID mode the power is the feed-forward for the room (3.5 %
per °C of setpoint − room) plus the PID's correction (`/dev/pid/*`
above); boost 80 %; manual at most 80 %, 5 % per press, 10 % on every
switch to manual; a raise of the setpoint by 2 °C or more boosts again;
the temperature alarms are relative to the setpoint.

## plan2040

The kernel, the shell and the generic programs, the same on every
board, plus the cpu_rp2040 board's own devices. Small commands, many of
them, each doing one thing.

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
| `/dev/usb9p` | read/write | The second serial port in the USB cable (cpu_rp2040), for 9P with the PC: on Linux `/dev/<board>-9p` (the udev rule, interface 02). A byte pipe as `/dev/eia0`: read gives what has arrived, never waits; write sends, or says in words that no program on the PC has the port open. `serve /dev/usb9p` takes it for 9P (see [The board's files on the PC](#the-boards-files-on-the-pc-p9pc)). |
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
| `/dev/history` | read | The lines typed at the prompt, in `calc -i` and in `cpu <board>`, oldest first: about the last 1 KB, in RAM (gone at a reboot). Up and Down at the prompt bring them back. Empty lines, a line the same as the one before, and text typed into `cat > file` aren't kept. `cat /dev/history \| grep calc`; `cp /dev/history /fram/h` keeps them. |
| `/dev/screen` | write | Config `cpu_rp2040_tft` only: the 4" TFT (ST7796, the babywarmer's, GPIO 20-25) as a terminal of 80 x 32 characters in X11's 6x10 font. Everything the console prints shows there too, next to the USB terminal; a write shows on the TFT only. |
| `/dev/screen/ctl` | read/write | `light` (black on white) or `dark`, `on`/`off` (the backlight), `slow`/`fast` (the panel's SPI at 31.25 or 62.5 MHz). Read: these, and the longest redraw since the last read (about 100 ms for a full page). |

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
| `rosary` | `rosary [blijde\|lichtende\|droevige\|glorierijke] [1-5]`, `rosary gebeden` | The Rosary, in Dutch: `rosary` (today's mysteries, by the weekday), `rosary 3` (today's third, with its Bible text, by `bible`), `rosary blijde` (a set), `rosary gebeden` (the prayers, a file on the PC). See [The Rosary](#the-rosary-rosary). |
| `readings` | `readings [<date>\|+n\|-n] [<reading>]` | The day's readings at Mass: `readings` (today's list), `readings ev` (the Gospel's text, by `bible`), `readings +1` (tomorrow). The day files are on the PC (`/n/pc/files/readings`). See [The readings at Mass](#the-readings-at-mass-readings). |
| `cal` | `cal [[month] year]`, `cal -r` | A calendar: `cal` (this month, today as `[12]`), `cal 2027` (a year, three months across), `cal dec 2026`, `cal 12` (December this year). Weeks start on Sunday, the ISO week number in front of each row. Appointments in `/fram/calendar` (`2026-12-13 10:30 mass`, `12-25 Christmas` every year): days marked with `*`, a month's listed under it. `cal -r`: the ones due this minute, with beeps; for cron: `* * * * * cal -r > /dev/cons`. See `man cal`. |
| `vi` | `vi <file>` | A small screen editor (Bill Joy's vi, the first commands only): `h j k l` or the arrows move, `i a o` type, ESC stops, `x` and `dd` delete, `:w` `:q` `:q!` `:wq`. At most 16 KB. Only at the prompt. See `man vi`. |
| `more` | `more [file]` | A text a screen at a time: `man vi \| more`, `more /n/pc/files/notes`. Space: the next page, Enter: one line, `b`: a page back, `q`: stop. Piped text is at most 4 KB, a file any length. Not the last on a line typed at the prompt (a script, cron, `more \| wc`): passes the text on, as `cat`. After Daniel Halbert's `more` (Berkeley, 1978). See `man more`. |
| `calc` | `calc [word...]`, `calc -i` | A stack (RPN) calculator, HP48 style: `calc 3 4 +` prints 7, the stack is kept in `/fram/calc` (`calc 2 *` gives 14), `calc` alone shows it, `calc -i` a session. See [calc](#calc-a-stack-calculator). |
| `hexdump` | `hexdump [-s off] [-n len] [path]` | Hex + ASCII, `hexdump -C` layout, of a path or piped input. Repeated lines become `*`. See [hexdump](#hexdump). |
| `remember` | `remember <device> <file>` | Keep a file equal to a device: write the device's value to the file when they differ. Run with `&`. See [Settings that survive a power cycle](#settings-that-survive-a-power-cycle). |

Builtins (`help` lists them; they're not in `ls`, like `cd` isn't on
`$PATH`): `jobs`, `kill %<id>`, `sleep <ms>`, `run <name>`,
`loop <name>`, `scripts`, `watch <ms> <pipeline>`. Writing a file by
typing is `cat > <path>` / `cat >> <path>`, see [Writing a file:
`cat >`](#writing-a-file-cat-).

### /proc: the jobs as files

On cpu_rp2040 the job slots are files, as in Plan 9's `/proc`. The same
slots and numbers as the shell's jobs: job `[3]` is `/proc/3`, and
`kill %3` is `echo kill > /proc/3/ctl`. Served over 9P like every other
file, so another board can run work here: that's what `cpu` does.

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

On cpu_rp2040, Linux mounts a board's files over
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

- **`tools/p9mount`** does it for one or more boards:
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

On cpu_rp2040 every task call is timed by the scheduler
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
- **Measured** (alpha): a `cpu pc date` holds the
  board up 25 ms (the whole round trip; every other task waits that
  long), a read from beta over the UART ~6 ms, answering a 9P request
  ~0.7 ms, background jobs under 0.1 ms; `busy 0`.

### The PC's files on a board (`/n/pc`)

On cpu_rp2040, the other direction over the same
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

### Trying it: two boards and a PC

The 9P set-up of the experiments in HISTORY.md's test log. Needed:

- **Both boards** on current cpu_rp2040 firmware: `help` shows
  `cpu <board>`; `import /dev/usb9p` must not say "only /dev/eia0".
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

A board serves its own imports too, so a file is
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
  the other board itself within half a second. Measured:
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

On cpu_rp2040: the Douay-Rheims (1899 American edition of Challoner's revision, from the
Latin Vulgate: Catholic, 73 books; public domain, from eBible.org,
`engDRA`), one file per verse on the PC, looked up by reference on a
board. Also the King James Version (`kjv`: the 1769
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
- **Search**: `bible -s <words...>`, every verse with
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
  in the Canisius and KJV for 13 wrong ones (Leon's choice).
- **What it costs**: each verse is a 9P round trip to the PC, ~7.6 ms; a
  33-verse chapter holds the board 0.25 s (`/dev/tasks`, `shell`). +4.9 KB
  flash, +1 KB RAM.
- **References as the lectionary writes them** (for
  `readings`): gaps `bible jes 40:1-5,9-11` (a line `...` for each),
  more chapters `bible jes 63:16-17,19;64:3-8`, a range across chapters
  `bible jes 52:13-53:12`. A single verse a version leaves out inside a
  range (the Canisius has no Mark 9:44) is stepped over.

### The readings at Mass (`readings`)

On cpu_rp2040: the day's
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

### The Rosary (`rosary`)

The Rosary in Dutch, on cpu_rp2040: the day's mysteries by the weekday
from `/dev/rtc`, as John Paul II set them (Rosarium Virginis Mariae,
2002): de blijde geheimen on Monday and Saturday, de lichtende on
Thursday, de droevige on Tuesday and Friday, de glorierijke on Wednesday
and Sunday. No seasonal customs (Leon's choice).

```
alpha% rosary
Maandag: de blijde geheimen
  1  lc 1:26-38    De aankondiging van de geboorte van de Heer
  2  lc 1:39-56    Het bezoek van Maria aan Elisabet
  3  lc 2:1-20     De geboorte van Jezus in Betlehem
  4  lc 2:22-40    De opdracht van Jezus in de tempel
  5  lc 2:41-52    Het terugvinden van Jezus in de tempel
(rosary <1-5>: een geheim met de tekst; rosary gebeden: de gebeden)
alpha% rosary 1
Het eerste blijde geheim: De aankondiging van de geboorte van de Heer
Lucas 1
26  In de zesde maand werd de engel Gabriel door God naar een stad van Galilea
...
```

- `rosary 1` .. `rosary 5`: one of today's mysteries with its passage,
  read by `bible` from the PC (`/n/pc`). Without the PC: the title, and
  why the text isn't there.
- `rosary glorierijke`, `rosary droevige 5`: a set, or one of its
  mysteries, on any day (the English names work too).
- `rosary gebeden`: the prayers, the order of the Rosary and the texts.
  They are a plain text file on the PC, `~/plan2040-pc/rosary/gebeden`
  (`/n/pc/files/rosary/gebeden`), **not in this repository**: the Dutch
  texts prayed in the churches today have their rights, so the file is
  the user's own, as the Bible versions that aren't public domain are.
  Lines starting with `#` are not shown.

The 20 titles are plan2040's own wording, the passages the Canisius
(public domain). `man rosary` for more.

### help and man: two levels of help

On cpu_rp2040, as in Plan 9: a usage line in every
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
  (1) programs, (3) devices, (4) file systems, (8) the system). Pages
  for: bible, calc, cpu, cron, dev (every shared device),
  fmt, fram (the files, with ls df cp mv rm fsck mkfs), hexdump, import,
  man, proc, serve, shell. `tools/man-install` checks them (ASCII, 79
  columns) and puts them in `~/plan2040-pc/man`, replacing only a folder
  it made. A page longer than one output (4 KB) comes in parts, ending
  between sections where it can. No flash for the pages (`man` itself:
  +2 KB), no RAM; a 4 KB part is 4-5 reads of 1 KB from the PC, ~0.11 s.
- **Pages so far**: `shell`, `calc`, `bible`, `cpu`, `proc`, `import`
  (and `unmount`), `serve`, `man`. More as questions come up.

### calc: a stack calculator

On cpu_rp2040:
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
- **Programs**: `calc def <name> <words...>`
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
- **If and loops**, as the HP48, in a program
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

- **At the bench**: SI letters in numbers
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

- **Complex numbers**, with j as engineers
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

- **Units**, after `_`, as the HP48's: `5_V`, `4k7_ohm`, `25.4_mm`,
  `9.81_m/s^2`, `100+50j_ohm`. About 35 units (`V A ohm W J C F H S Hz N
  Pa T Wb`, `s min h d`, `m in ft mil L`, `g lb`, `bar psi eV Wh Ah`, `K
  degC degF mol cd`), the SI letters `p n u m k M G` and `c` in front
  (`mA`, `kHz`, `uF`, `cm`), joined with `*`, `/` and `^n`. `*` and `/`
  work the unit out: SI units get a unit of their own with an SI letter
  (`5_V 2k2_ohm /` is `2.27272727273_mA`), others are written together
  (`3_A 2_h *` is `6_Ah`, `2_in sq` is `4_in^2`). `+`, `-`, the tests,
  `min max mod` need the same kind (`1_in 1_mm +` is in inches; `1_m
  2_s +`: `m and s aren't the same kind of unit`). `to <unit>` converts
  (temperatures with their offsets; `+` and `-` take them as
  differences), `base` gives SI base units, `uval` drops the unit. The
  words with no meaning for a unit say so (`sin: 5_V has a unit (uval
  drops it)`). The unit is a third part of each level, kept as text
  (`5=4014000000000000_V` in `/fram/calc`). +12.4 KB flash, +1.1 KB RAM.

  ```
  beta% calc 5_V 2k2_ohm /
  2.27272727273_mA
  beta% calc 1_in to mm
  25.4_mm
  beta% calc 98.6_degF to degC
  37_degC
  beta% calc 1_mH 1_uF * sqrt 2 pi * * inv        LC resonance
  5.03292121045_kHz
  ```

- **Vectors**, `[1 2 3]`: one type for lists and vectors, worked number
  by number. `+ - * / ^ %`, `mod min max` take two of the same length or
  one and a plain number (`[1 2 3] 10 *`); `sqrt`, `sin`, `neg` and the
  other words of one number go over each. `size sum mean sdev sort`,
  `cat` (joins), `dot cross`, `abs` (the length: `[3 4] abs` is 5), `2
  get`, `2 9 put` (the second becomes 9), `1 2 3 3 pack` and `unpack`.
  `eq` and `ne` compare whole vectors. Complex numbers may be in them,
  units not, nor vectors (no matrices). The shell takes 15 arguments, so
  `[1,2,3]` works too. At most 64 numbers in all vectors together, kept
  in `/fram/calc.vec`; `/fram/calc` names them by line, length and a
  checksum (`[1:3:5f2a]`), so after a power cut between the two writes a
  vector is reported lost, never wrong. +2.6 KB RAM.

  ```
  beta% calc [36.8 37.0 37.4] mean
  37.0666666667
  beta% calc [1,4,9] sqrt
  [1 2 3]
  beta% calc def avg dup sum swap size /
  ```

`prog/calc.cpp` is built for size (`-Os`, `CMakeLists.txt`): 44 KB of
flash, 66 KB with the release build's `-O3`.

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

On cpu_rp2040, `cpu` is a small program over the other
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
- **`cpu alpha` alone**: every line typed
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
- **Quotes: `"..."` and `'...'`**. Inside quotes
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
  the line: `help | grep hours` prints all of `help`, unfiltered.
  Programs and files are fine: `ls /fram | grep lam`,
  `cat /fram/boot | grep butt`, `hexdump -n 256 /dev/fram | grep cron`.
  `help` lists them under "internal commands".
- One foreground command at a time. `sleep`, `run`, `loop` and `watch`
  hold the shell until they're done; anything typed or pasted meanwhile
  waits its turn.
- Background jobs (`&`) all run every 150 ms. Up to 20 at once.

### Errors, in words

A failure says what failed, where, and why, in the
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

Every driver says why (`drivers/README.md`). When the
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
- Why (Leon): no cryptic errors, and a console that stays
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
work exactly like devices: `cat`, `>`, `<`, pipes, `tee`.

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
  7104 bytes of space, in 64-byte blocks: a 3-byte file uses 64 (the
  last 256 bytes of the FRAM are the [system area](#hour-counter-devhours)
  for the hour counters).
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
and `boot` must be there. `scripts` lists them. They stay in flash,
not copied to RAM.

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

The FRAM layout (meant to stay):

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

A real dump from a board, holding two files: `log`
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

(Made with layout version 1. Today's superblock reads `pfs1 02 00 40 00
7c 00 20`: version 2, 124 blocks, the last 4 being the system area.
Directory, chain table and data work the same.)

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
  still uses (`rm` and overwrites skip any block another file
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
  it: formatting the storage must not reset the operating hours. Room for 7 counters; counter 0 is power-on hours,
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
fresh `mkfs` on an all-zero chip. (Made with the first layout: `df`
said 7360 total then; it's 7104 now. Everything else below is the
same.) A short file `a` and a two-block file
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

The rule: **a device owns hardware, a program only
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

Capacities: the config's `PLAN2040_SIZES` (`FS_MAX_DEVICES`, `PROG_MAX`,
`MAX_JOBS`, `TASK_MAX`; `configs/*.cmake`); 4 mounts and 4 files open at
once. Every table says so loudly on the console when it's full, rather
than dropping an entry silently.

### Known limits

- **Pipes pass whole buffers, 4 KB each** (`STAGE_BUF`, was 1 KB until
  hexdump), not streams. Long output (a big `hexdump`) has to be paged
  with `-s`. Files are at most 1 KB, separately (`fs/framfs.h`).
- **At most 15 arguments per program** (`JOB_MAX_ARGS 16`, the program
  name included), and a line is at most 95
  characters. More words fail with `too many args in one stage (max 15)`.
- **Quotes, but no variables, no `$(...)`, no backslash escapes** in the
  shell. `label` covers the most common need ("some text: a device's
  value").
- **One shared poll rate** for all background jobs (150 ms).
- **`hyst` keeps one state for everyone**: two `hyst` jobs at once would
  share it (documented in `prog/hyst.cpp`).
- **One core, cooperative**: a slow device read (I2C) holds everything up
  for its duration. Core 1 is still free.

### Test log

The board tests, dated, with their results: in [HISTORY.md](HISTORY.md#test-log).
New features add their entry there, with the board checks `pending` until tested.

## `bringup` — board test

Kept as a permanent test program: flash it whenever a board needs
checking. One program for every board (`boards/bringup.cpp`): it tests what the board's `board.h` describes, and its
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

### What the firmwares use

Measured from the builds (`arm-none-eabi-size`, 2026-12-14; the RAM is
the static part, data + bss, of the RP2040's 264 KB):

| Firmware | Flash (of 2 MB) | RAM |
|---|---|---|
| cpu_rp2040 | 236 KB (12 %) | ~80 KB (30 %) |
| babywarmer, 4" ST7796 | 515 KB (25 %; most of it the panel's bitmaps) | ~50 KB (19 %) |
| babywarmer, 1.8" ST7735 | 235 KB (11 %) | ~49 KB (19 %) |

The big RAM users are the job slots (a parsed pipeline each, `MAX_JOBS`)
and the pipe buffers (`STAGE_BUF`), both set in the config; programs are
a few hundred bytes of flash each. The stack's worst path is ~1 KB of the
2 KB the SDK reserves (`-fstack-usage`). The FRAM's 8 KB is the real
limit for files. GPIOs: the babywarmer uses 26 of 30, 28 with the UART
kept free for 9P (see "babywarmer GPIOs").

### Recommendation

**Stay on RP2040 + 2 MB for babywarmer + TFT.** Flash and RAM aren't the
problem (above). CPU time isn't either: the warmer runs on one core with
the second idle, and PID at 1 Hz in software floating point is nothing.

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
