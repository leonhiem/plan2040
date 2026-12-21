# Host tests (PC)

The PC-side tests of plan2040, built up during the cpu_rp2040 sessions
(2026-11-10 .. 2026-11-21) and committed with the restructure into one
tree for all boards (TODO.md idea 3, step 1). They compile the REAL
sources (kernel/, fs/, dev/, prog/) with g++ on the PC, against fakes:

- `fake/board.h`: the FRAM's size and layout (FRAM_SIZE, SYSAREA_*), in
  place of a real `boards/<board>/board.h`.
- `fake/pico/stdlib.h`: a fake clock (`fake_now`, `sleep_ms()` moves it)
  and keyboard input from a string (`getchar_timeout_us`).
- `fake/hardware/gpio.h`, `pwm.h`, `i2c.h`: pin levels in `fake_gpio[]`
  (with a hook on every `gpio_put()`), PWM levels, just enough I2C for a
  real `board.h` (a test that runs a driver implements the two I2C calls:
  `adctest`'s fake ADS1115); `spi.h` counts the bytes sent. These are C-compatible:
  the TFT code is C, built with `$(CC)`. `fake_bw/board.h` is the real
  babywarmer pin map (for the babywarmer app's tests).
- `fakefram.cpp`, `fakefram2.cpp`: the FRAM as an 8 KB array, with an
  optional power cut after N writes, and read failures.

Run them from this directory:

    make check      # build, run each test, diff its output against expected/
    make expected   # rewrite expected/ after a deliberate change
    make clean

`make check` prints `ok` or `FAIL` per test. On a FAIL, `diff
expected/<test>.out <test>.out` shows what changed. When the change is
intended (e.g. a new message), run `make expected` and check `git diff
expected/` before committing: the expected files are the record of what
the shell did, line by line.

## The tests

| Test | What it covers |
|---|---|
| `fstest` | framfs: mkfs, create/write/read/append, full disk, full directory, a power cut at every write (always old or new contents, never half) |
| `hourstest` | hour counters in the system area: A/B records, torn writes, never backwards, mkfs leaves them alone |
| `fscktest` | fsck on damaged filesystems: leaked blocks, crossed chains, what it may and may not fix |
| `mvcut` | `mv` (rename) with a power cut at every write |
| `sim` | a whole shell session: pipes, redirects, ls, grep, wc, head/tail, tee, rm, df |
| `bootsim` | a firmware built with `FRAM_BOOT=0` (the babywarmer): at power-up the built-in boot script runs although a `/fram/boot` exists, and says so; `run /fram/boot` still runs it by hand |
| `quotesim` | shell quotes `"..."` / `'...'`, `#` comments, too many arguments, empty pipelines |
| `cronsim` | cron minute by minute with a fake RTC, `/dev/cons` |
| `catsim` | `cat > file` / `cat >> file` typing mode |
| `cpsim` | `cp` and `mv`, onto mounts and onto themselves |
| `remsim` | `remember` with a fake lamp and button |
| `hexsim` | `hexdump -s -n` on files and `/dev/fram` |
| `rmsim` | `rm` walkthrough, with hexdumps of what stays behind |
| `fscksim` | `fsck /fram` from the shell |
| `helpsim` | `help` output |
| `progtest` | `wc`, `grep`, `head`, `tail` on their own, self-checking |
| `outtest` | babywarmer's outputs on fake GPIO/PWM with the real babywarmer pin map: `/dev/heater`'s SSR ticks per 15 s window and the bargraph, `/dev/relay`, `/dev/alarm`, and the exact 56 bits `/dev/seg7big`, `/dev/seg7small`, `/dev/leds` shift into the 74HC595s |
| `bwsim` | the whole babywarmer controller for 188 simulated minutes: the real scheduler, shell, jobs, babywarmer boot script, devices and programs; only the sensors are fakes, fed by a thermal model (below). The guard's cases: the sensor out from the start, falling off while warm, `kill` of the control job, heater faults, a dead ADS1115 (none, manual; the big display blinks SEn) and back, the skin sensor unplugged at 160:00 (safe, SEn) and back; the rod warm-up at 169:00 (a cold rod: 80 % for 45 s, then the PID) at 173:00 in safe (the guard's 80 % for 45 s, then its safe power), and at 182:00 the sensor unplugged 3 s into warmer's rod (the guard carries on with the 43 s left; `/dev/state` logged from 169:00); step 5's field-warmer control: the feed-forward, the room NTC down, manual at 10 % and 5 % per press, `monitor`'s field line; the IEC gaps: 0.1 °C steps, the manual check timer, the deviation alarms (a lamp, a draught; no HIGH and no hot face below 35.5 °C skin, a lamp at setpoint 33); LOW silent, the big display blinking from 0.5 °C under once the warm-up reached the setpoint (the draught, 44:00), the 37.5 °C limit; also START and `run tftmon` (the TFT code runs too, on a fake SPI), and the 2 s machine-hours screen at power-up. The thermal model is fitted to the first logged warm-up on the board, 2026-11-26 (power through three 51 s lags to the skin, loss to the room over 347 s; rms error 0.18 °C; steady 3.72 % per °C, the feed-forward's K): the skin rises ~2 min after the heater goes on and keeps rising through the coast, as on the board. The status lines show both 7-segment displays, decoded from the 74HC595 bits (`~` blinking, `-` blank; SEn reads `5En`, the S is a 5), and the CHK LED. What the jobs print while the ADS1115 is dead is counted, not shown |
| `tfttest` | `/dev/tft/backlight` on the 4" ST7796: dark after `display_init()`; nothing written: lit by itself at 10 s, said on the console; `off` darkens it; text mode and `on` written together: the text screen is drawn before the backlight goes on (a GPIO hook counts the bytes sent when the pin goes high). bwsim logs the pin too: lit at 0:03, with the hours screen |
| `bwsim7735` | the same as `bwsim`, built with the 1.8" ST7735 panel instead of the 4" ST7796 (the firmware's build choice `BABYWARMER_TFT`): the way back stays tested; its output is what bwsim gave before the ST7796 (2026-12-05) |
| `adctest` | our ADS1115 driver and the babywarmer's background sampling (`ntcadc.cpp`, the real scheduler) against a fake ADS1115 with a real conversion time: how fast a change shows, CPU/bus time normally and with each fault (not answering, stuck bus, conversion never finishing), when and with what text the devices fail, how fast they recover, and that one glitch never shows |
| `luttest` | the NTC table generator (`apps/babywarmer/ntclut.cpp`) against the physics computed independently: the built-in MF58 table, a Steinhart-Hart calibration from exact and from slightly wrong points, the agnostic interpolation, the round trip, and every error a calibration text can have |
| `p9test` | 9P (`9p/fcall.cpp`, `9p/frame.cpp`): every 9P2000 message there and back, a Dir (stat) there and back, the exact bytes of a Tversion and a Twalk, bad messages refused (cut short at every length, bytes left over, unknown types, 17 names, a 4 GB count), the CRC's check value, frames of every length up to the largest message through COBS and back, and a stream with noise, a cut-off frame and a garbled byte |
| `srvtest` | the 9P server (`9p/srv.cpp`) against the real file layer, fake devices and `/fram` on a simulated FRAM: not serving without `serve`, version and attach, walks (whole, stopped part way, `..`, a device below a device, refused into `/n`), reading a value then its end, a device's error in words, writing a device, replacing and adding to a `/fram` file, read-only, a new session forgetting fids; stat, listing `/`, `/dev` and `/fram` in small reads, a directory read at a wrong offset or too small, removing a file (and the fid going with it), refusing to remove a device or a directory |
| `sptest` | `/dev/setpoint`'s range: 30.0-37.5 °C (`echo 25` gives 30.0); separate presses stop at 37.5; UP held 3 s at 37.5 unlocks up to 39.0; `echo on > /dev/setpoint/high` from the shell; back at 37.5 the limit returns |
| `resumetest` | after a power cut (each boot a fork, the FRAM and the running RTC shared): settings restored within 10 min (auto, manual %, a setpoint above 37.5 back as 37.5), the defaults after 25 min, the guard's own manual not saved as the nurse's, and the defaults with a reason for an RTC that lost its time, a clock set back, a garbled `/fram/resume`, an RTC not answering; the heater's off-time (`/dev/heater/off`) back after 2 min (+ the time off), as saved without the RTC, not written after 12 min (the rod cold) |
| `alarmtest` | the alarm job's two sounds: a condition after `-w` at `warn` beeps 0.3 s every 5 s, `on` sounds continuously, a `warn` before `-w` (the room sensor) stays quiet; MUTE silences both for a minute (the LED stays lit), and the beeps start again at once when the minute is up |
| `btntest` | `drivers/buttons.cpp` with a consumer polling every 150 ms as `adjust` does: a press is one step, UP/DOWN held repeat (3 s: 17 steps of 0.1 °C), MANUAL and MUTE held never repeat |
| `drvtest` | the FRAM and RTC drivers' reasons (drivers/README.md rule 3): the real `fm24cl64`, `pcf8563`, `dev/rtc`, `dev/fram`, `framfs` on a fake I2C bus whose chips can stop answering: `RTC (0x51, local bus) not answering`, wrong dates refused with what's wrong, `/fram` mounted again by itself when the FRAM answers again; a boot with both chips silent (a fresh process) |
| `eetest` | `/dev/ntc/*` with the real EEPROM driver against a fake 24C512 (pages, ~5 ms busy): writing a calibration in the background, verifying, booting again (a fresh process, the same EEPROM image), a power cut halfway, a damaged byte, refused texts |

## Notes

- The sims register only the devices and programs they need, by their
  real names (`dev_fram_register()`, `prog_cat_register()`, ...), not
  through a config's generated `conf.cpp`.
- `quotesim` starts with `kill 1`: the built-in boot script starts
  `toggle ... &`, and `toggle` isn't in that sim (it would print "not
  found" every tick).
- The PC is not a Cortex-M0+: a PC test won't show an unaligned 32-bit
  load (that faults on the RP2040). Use memcpy from byte buffers.
- Re-run the sims after any change to the shell or the parser.
