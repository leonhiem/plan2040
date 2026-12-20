# configs/cpu_rp2040_tft.cmake — cpu_rp2040 with the babywarmer's 4" TFT
#
# A test for the cyberdeck (plan2040_ideas IDEAS.md 10): everything of
# cpu_rp2040, plus /dev/screen. The TFT on its babywarmer pins, GPIO 20-25.
include(${CMAKE_CURRENT_LIST_DIR}/cpu_rp2040.cmake)
list(APPEND PLAN2040_DEVS screen)        # /dev/screen, /dev/screen/ctl: 80 x 32 text
list(APPEND PLAN2040_LIBS hardware_spi)
# As configs/babywarmer.cmake: with this TFT's backlight on the 3V3, the
# crystal may start slowly.
add_compile_definitions(PICO_XOSC_STARTUP_DELAY_MULTIPLIER=64)
