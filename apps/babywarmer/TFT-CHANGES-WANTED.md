# TFT changes wanted from the st7735 repo (babywarmer, 2026-12-01)

**Done:** st7735 `5c562d7` (`../st7735/input/HANDOFF.md`), copied into
`tft/` and wired up on the babywarmer side the same day.

For the st7735 chat (`../st7735`, `input/`). plan2040 keeps
`apps/babywarmer/tft/` as an unmodified copy of `../st7735/input` (now
`4940778`) and only uses `display.h` (`display_init()`,
`display_update()`). These two changes grow that API; when they're done
there, the babywarmer chat copies the same file list back
(`apps/babywarmer/tft/README.md`) and does its side.

Both come from users' feedback on the babywarmer (Leon, 2026-12-01).

## 1. A "no face" state

**Why:** in manual mode the skin sensor is often not on a baby, and in
safe mode the skin reading isn't trusted, so any face (cold, ok, hot)
misleads. Today the display can only draw one of the three faces.

**Wanted:** a fourth `baby_state_t` value, `BABY_NONE`, added at the end
(`= 4`, so the existing values keep their numbers). `display_update()`
with `state.baby = BABY_NONE` shows no face: the face area is the
background colour. Whatever `render_baby()` redraws together with the
face today (the cues that overlap its 80x80 blit) stays correct. Going
from `BABY_NONE` back to a face draws the face as usual.

## 2. The APGAR clock: start, pause, continue, reset

**Why:** today one input, `apgar_start`, (re)starts the clock at 0:00 on
a rising edge, so a single accidental press loses the time since birth.
Users want: a press starts the clock; a press while running pauses it; a
press while paused continues it; a long press resets it.

**Wanted:** replace `apgar_start` in `warmer_display_state_t` by two
momentary inputs, each acting on a rising edge (the same pattern as
`apgar_start` and `text.seq` today), with the clock still owned by
`display.c`:

| Field | Rising edge | Effect |
|---|---|---|
| `apgar_press` | stopped at 0:00 | start running from 0:00 |
|               | running | pause: the time freezes |
|               | paused | continue from the frozen time |
| `apgar_reset` | any state | back to 0:00, stopped (the next press starts it) |

The long press itself (2 s) is detected on the plan2040 side (the
buttons driver); the display only sees `apgar_reset`.

**How the three states look:**

- **Stopped at 0:00** (power-up, and after a reset): `0:00`, steady, as
  at power-up today.
- **Running:** as today, including the yellow flashing around the 1, 5
  and 10 minute checkpoints (`apgar_timer_in_checkpoint_window()`).
- **Paused:** unmistakable, so an accidental press is noticed: the
  frozen MM:SS **blinks** (on the shared blink timer); **no** checkpoint
  flashing while paused (the time doesn't move, so a checkpoint isn't
  "due"). Continuing restores the running look at once.

The pause must not count: after continuing, the readout goes on from the
frozen value (the start time moves by the paused duration).

## Not wanted

- No other behaviour or layout change.
- `APGAR_FAST_DEMO` stays as it is (bench only).
- If the st7735 demo (`main.c`) needs updating for the new fields, that's
  up to the st7735 chat.

## The babywarmer side afterwards (this repo, for the babywarmer chat)

- Copy the file list back; `tft/README.md` gets the new st7735 commit.
- `dev/tft.cpp`: `/dev/tft/face` accepts `none` (`BABY_NONE`);
  `/dev/tft/apgar` becomes `press` / `reset` (or two files).
- `prog/tftwire.cpp`: the face `none` in manual, safe and none; START's
  short press -> `press`, held 2 s -> `reset`.
- `drivers/buttons.cpp`: a long-press signal for START (held 2 s), next
  to the existing press count.
- Tests: `bwsim` (the TFT code runs there on a fake SPI); the test log.
