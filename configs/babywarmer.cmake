# configs/babywarmer.cmake — plan2040 on the babywarmer: the old PCB with
# the cpu_rp2040 board wired in as its CPU (TODO.md idea 3, "The
# babywarmer_v1 hardware hack"), and the next PCB, the same without the
# wires (the same GPIOs, so the same firmware). Until 2026-12-05 it was
# called babywarmer_v1. Build it in a directory of its own:
#
#   mkdir build-babywarmer && cd build-babywarmer
#   cmake -DPLAN2040_CONFIG=babywarmer .. && make -j$(nproc)
#
# Built up step by step (TODO.md idea 3): 3a the generic devices, as on
# cpu_rp2040, to test the hack; 3c the babywarmer's sensors; 3d its
# outputs (heater, safety relay, buzzer + alarm LED, 7-segment + LEDs),
# each off at boot and only switched by a write to its device; 3e the
# control (setpoint, auto/manual, PID, phases, alarms) and the boot
# script that wires it all (apps/babywarmer/scripts/boot); 3f the
# ST7735 TFT; since 2026-12-05 the ST7796 too (below).

set(PLAN2040_BOARD   babywarmer)
set(PLAN2040_APP     babywarmer)     # apps/babywarmer/: from picoos @ 89c16e5

# The TFT panel, chosen when building (one uf2 per panel, the same pins):
# st7796, the 4" 480x320 (the default), or st7735, the 1.8" 160x128. The
# PCB takes either, whichever is soldered in. A build directory per panel:
#   cmake -DPLAN2040_CONFIG=babywarmer -DBABYWARMER_TFT=st7735 ..
# The code is apps/babywarmer/tft/<panel>/, a blackbox copy of the
# panel's repo (tft/README.md). dev/tft.cpp uses either through the same
# display.h; TFT_ST7796 or TFT_ST7735 tells it which pins to check.
set(BABYWARMER_TFT st7796 CACHE STRING "the TFT panel: st7796 (4\") or st7735 (1.8\")")
set_property(CACHE BABYWARMER_TFT PROPERTY STRINGS st7796 st7735)
if(BABYWARMER_TFT STREQUAL "st7796")
    set(tft_src st7796.c panel.c)
elseif(BABYWARMER_TFT STREQUAL "st7735")
    set(tft_src st7735.c heat_indicator.c)
else()
    message(FATAL_ERROR "BABYWARMER_TFT=${BABYWARMER_TFT}: st7796 or st7735")
endif()
list(APPEND tft_src gfx.c icons.c baby.c apgar_timer.c
    text_console.c cue_icons.c display.c)
list(TRANSFORM tft_src PREPEND tft/${BABYWARMER_TFT}/)
string(TOUPPER "TFT_${BABYWARMER_TFT}" tft_define)
add_compile_definitions(${tft_define})

# The crystal: wait 64x the SDK's default for it to start (a few ms more at
# power-up). Since the 4" TFT, about 1 power-up in 10 hung before main():
# the backlight on, the alarm LED dim (an unconfigured pin), no lamp test,
# no USB. A slow-starting crystal on a rail still settling under the
# backlight's load is the usual cause (2026-12-09, a first, cheap test).
add_compile_definitions(PICO_XOSC_STARTUP_DELAY_MULTIPLIER=64)
message(STATUS "plan2040: babywarmer TFT ${BABYWARMER_TFT}")

set(PLAN2040_DEVS
    lamp         # /dev/lamp: the baby light (GPIO6, active-high here)
    buttons      # /dev/buttons + /dev/buttons/<name>
    rtc          # /dev/rtc, /dev/rtc/vl (PCF8563, local bus)
    uptime
    version      # /dev/version: the firmware version (cmake/version.cmake)
    cputemp
    reboot       # /dev/reboot: now | bootsel
    fram         # mounts /fram, and /dev/fram (raw)
    mem
    hours        # power-on hours, from the FRAM's system area
    cron         # runs /fram/crontab lines, on the RTC's minutes
    cons         # /dev/cons: write to the terminal
    # babywarmer (apps/babywarmer/dev/)
    ntc          # /dev/ntc/{lut,status,skin,room}: the NTC table (EEPROM, or built-in)
    skintemp     # /dev/skintemp: skin NTC, ADS1115 channels 0-1 (the "adc" task samples)
    ambient      # /dev/ambient: room NTC, ADS1115 channels 2-3
    current      # /dev/current: heater current sense, ADC0 (raw counts)
    heater       # /dev/heater: 0-100 %, time-proportional SSR + bargraph; the "tpo" task
    relay        # /dev/relay: the mechanical safety relay, on/off
    alarm        # /dev/alarm: buzzer + alarm LED (on | muted | off); /dev/alarm/{heater,temphigh,templow,sensor,room,check}
    seg7         # /dev/seg7big, /dev/seg7small, /dev/leds + /dev/leds/<name>; lamp test at boot
    setpoint     # /dev/setpoint: 30.0-39.0 C, default 35.0; /dev/setpoint/raised
    heaterauto   # /dev/heaterauto: on = auto (PID), off = manual
    percent      # /dev/percent: manual heater power 0-80, default 10
    warmer       # /dev/state, /dev/autopower, /dev/pid/{kp,ti,td,min,max,outmax,integral,ff}
    guard        # /dev/guard: all heater safety, an unkillable kernel task
    resume       # /dev/resume: after a power cut < 10 min, the settings from /fram/resume
    tft          # /dev/tft/<name>: the TFT screen, 16 files; the "tftflush" task
)

set(PLAN2040_PROGS
    cat echo label thresh hyst toggle adjust follow select date uptime
    wc grep headtail tee hexdump remember cpmv rm fsck mkfs df ls
    # babywarmer (apps/babywarmer/prog/)
    warmer alarm ledwire monitor tftwire
)

# Built-in scripts: scripts/<name> (or the app's), "boot" runs at power-up
# unless /fram/boot exists.
set(PLAN2040_SCRIPTS boot tftmon)

set(PLAN2040_FS      framfs hours)
set(PLAN2040_DRIVERS pcf8563 fm24cl64 buttons at24c ads1115)
set(PLAN2040_APP_SRC ntclut.cpp ntcadc.cpp heater.cpp seg7.cpp  # apps/babywarmer/: NTC
    # table + sampling, TPO, 74HC595 (the feed-forward is feedforward.h),
    ${tft_src})                                     # and the TFT panel (above)
set(PLAN2040_LIBS    hardware_i2c hardware_adc hardware_gpio hardware_pwm hardware_spi)

set(PLAN2040_SIZES
    MAX_JOBS=20
    STAGE_BUF=4096
    PROG_MAX=48
    FS_MAX_DEVICES=96    # 66 used with the TFT
    TASK_MAX=32          # MAX_JOBS + shell, hours, cron, tpo, tftflush, adc, guard, seg7, ntcw, resume = 30
    FRAM_BOOT=0          # power-up always runs the built-in boot script, never
                         # /fram/boot: a warmer in use runs the tested wiring
                         # (`run /fram/boot` still works by hand, on the bench)
)
