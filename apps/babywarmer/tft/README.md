# apps/babywarmer/tft — the babywarmer's TFT screen (blackbox copies)

Two panels, the same pins, one chosen when building
(`configs/babywarmer.cmake`, `BABYWARMER_TFT`; one uf2 per panel):

| Folder | Panel | Copied from |
|---|---|---|
| `st7796/` (the default) | 4.0" ST7796S, 480×320 landscape (ZJY400S110TTG01; its touch screen is not used) | Leon's `st7796` repo (`../st7796/input/`), branch `babies` @ `0309bed`, 2026-12-10 (the baby pictures; `display_backlight()`; WARMING UP) |
| `st7735/` | 1.8" ST7735, 160×128 | Leon's `st7735` repo (`../st7735/input/`, github.com/leonhiem/st7735) @ `7ca8f22`, 2026-12-05 |

The babywarmer PCB takes either, whichever is soldered in. Build the
other one in a directory of its own:

```
mkdir build-babywarmer-st7735 && cd build-babywarmer-st7735
cmake -DPLAN2040_CONFIG=babywarmer -DBABYWARMER_TFT=st7735 .. && make -j$(nproc)
```

`cat /dev/tft/panel` on the board says which one a firmware is for.

Everything in the two folders is copied **unmodified** from its repo
(MIT, see each `LICENSE`). They're developed there, not here: treat
them as blackboxes. To bring in a newer version, re-copy the same file
list from the repo's `input/`:

```
st7735/: st7735.c st7735.h face_bitmaps.h
         heat_indicator.c heat_indicator.h
st7796/: st7796.c st7796.h panel.c panel.h panel_bitmaps.h baby_bitmaps.h
both:    gfx.c gfx.h
         icons.c icons.h icon_bitmaps.h
         baby.c baby.h
         apgar_timer.c apgar_timer.h digit_bitmaps.h
         text_console.c text_console.h font_bitmaps.h
         cue_icons.c cue_icons.h cue_icon_bitmaps.h
         display.c display.h
```

Rules:

- plan2040 code only includes `display.h` and calls `display_init()` /
  `display_update()` (`apps/babywarmer/dev/tft.cpp`, `prog/tftwire.cpp`).
  Both panels have the same `display.h` API: the st7796's adds
  `setpoint_x10` and `setpoint_editing`, and the st7735 has the same
  two fields since `7ca8f22`, ignored there. If plan2040 ever needs more,
  `display.h`'s API should grow, in both repos. One exception,
  compile-time only: `dev/tft.cpp` includes `st7796.h` or `st7735.h` to
  check that the panel's pins (`ST77xx_*_PIN`, defined there) are the
  board's (`PIN_TFT_*` in `boards/babywarmer/board.h`).
- The backlight (2026-12-10): the st7796's `display.h` has
  `display_backlight()`, and its `display_init()` leaves the backlight
  off; `dev/tft.cpp` lights it when `/dev/tft/backlight` says so (the
  boot script, after its hours screen), or by itself after 10 s. The
  st7735 didn't get it (no start-up trouble there, Leon): it lights in
  its own init as before, and `dev/tft.cpp` calls its driver's
  `st7735_backlight()` for `/dev/tft/backlight` (a second exception).
- The setpoint (`/dev/tft/setpoint`, filled by tftwire) is shown by the
  st7796 in auto mode; in manual mode its SET row shows the heater
  power. `setpoint_editing` (blinking while it's being set) is left
  off: kept simple (Leon, 2026-12-05).
- Don't define `APGAR_FAST_DEMO` (`apgar_timer.c`): it shrinks the APGAR
  checkpoints (1/5/10 minutes) to seconds, for bench previews only.

The st7796 sends ~7× the bytes of the st7735 (bwsim: 1.26 MB against
177 KB in the first 3 minutes), all with `spi_write_blocking` at 32 MHz,
so a redraw holds up the other tasks for its length (measured in bwsim,
2026-12-05: the biggest one, at start-up, ~200 ms; while running, up to
~50 ms, mostly 5-20 ms; the st7735 at most ~30 ms).

Why each copy is whole and not split (decided 2026-11-23): the chip
driver (`st77xx.c`, `gfx.c`) has only this screen as its user, and
keeping the file list whole keeps re-syncing a plain copy. When a second
user comes (a `/dev/cons` on the screen), the driver part moves to
`drivers/`.
