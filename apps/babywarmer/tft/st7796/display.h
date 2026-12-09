/*
 * display.h - High-level display state machine.
 *
 * Holds a "warmer state" struct and renders it. Designed to be
 * called from the main loop at any rate; it tracks what's actually
 * on screen and only redraws what changed (dirty tracking).
 *
 * Blinking is driven by a single boolean toggled internally by a
 * timer, so all blinking icons stay in sync.
 *
 * Two display modes, selected by `screen_mode` on the state struct:
 *
 *   DISPLAY_MODE_GRAPHICAL (0, default) - the warmer UI below.
 *   DISPLAY_MODE_TEXT      (1)          - a 21x16 fixed-font ASCII
 *                                         console, centred, see `text` below
 *                                         and text_console.h.
 *
 * Graphical layout (480x320 landscape, ST7796), dim grey lines between
 * the parts (exact coordinates: the top of display.c):
 *
 *   icon column           (x = 0..63, full height, 4 icons:
 *                          FAIL / ALARM / SENSOR / MODE top to bottom,
 *                          as the ST7735's at 2x)
 *   the baby picture      (x 67..389, y 0..261: the baby on its back,
 *                          head right, for `baby`, with the skin probe
 *                          for `sensor_connected`; baby.h)
 *   heater column         (x 391..479: vertical bargraph, HEATER, 70%)
 *   bottom row            (y 263..319: the APGAR timer MM:SS left; SET
 *                          right - auto: the setpoint, 36.5 °C; manual:
 *                          the heater power, 70%, and no small 70% in
 *                          the column; blinks while being adjusted)
 *
 * Changes to this struct have been additive so far; the one exception
 * is `apgar_start`, replaced by `apgar_press` + `apgar_reset` (start /
 * pause / continue / reset, see below).
 */
#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>
#include <stdbool.h>

#include "baby.h"
#include "text_console.h"

typedef enum {
    MODE_AUTO   = 0,
    MODE_MANUAL = 1,
} warmer_mode_t;

/* Which of the two display modes is on screen. 0 = graphical is the
 * default so that any caller which doesn't yet know about text mode
 * (a zero-initialized or partially-filled state struct) keeps getting
 * today's graphical UI, unchanged - this field is purely additive. */
typedef enum {
    DISPLAY_MODE_GRAPHICAL = 0,
    DISPLAY_MODE_TEXT      = 1,
} display_mode_t;

/* Text-mode commands, dispatched from `warmer_display_state_t.text`.
 * Only one command can be "in flight" per struct - bump `seq` to fire
 * whatever `cmd` currently says; display.c edge-detects the seq change
 * the same way it already does for apgar_press/apgar_reset. */
typedef enum {
    TEXT_CMD_NONE  = 0,
    TEXT_CMD_CLEAR = 1,   /* clear the whole text screen, cursor -> row 0 */
    TEXT_CMD_SEEK  = 2,   /* move the cursor to `.row` */
    TEXT_CMD_WRITE = 3,   /* write `.line` at the cursor row, then cursor++ */
} text_cmd_t;

/* Current state of the warmer that the display reflects.
 * The main loop fills this in, then calls display_update().
 */
typedef struct {
    warmer_mode_t mode;
    bool         heater_on;          /* heater currently outputting */
    bool         heater_failed;      /* heater fault detected */
    bool         sensor_connected;   /* skin sensor in place */
    bool         warning;            /* yellow triangle (safe mode) */
    bool         alarm;              /* red bell (urgent) */
    uint8_t      heater_percent;     /* 0..100 PID output */
    baby_state_t baby;               /* which baby picture; BABY_NONE
                                       * is the neutral one, no state */

    /* APGAR MM:SS clock. The display owns the clock itself (it tracks
     * now_ms); the caller only forwards two momentary inputs, each
     * acting on a rising edge (false -> true between two calls):
     *
     *   apgar_press  stopped at 0:00 -> runs from 0:00
     *                running         -> paused: time freezes, readout
     *                                   blinks, no checkpoint flash
     *                paused          -> runs on from the frozen time
     *                                   (the pause doesn't count)
     *   apgar_reset  any state       -> stopped at 0:00 (the next
     *                                   press starts it)
     *
     * If both rise in the same call, the press is applied first and
     * then the reset, so the clock ends up stopped at 0:00. The clock
     * keeps going regardless of `screen_mode`. A long press is the
     * caller's job to detect; the display only sees `apgar_reset`. */
    bool         apgar_press;
    bool         apgar_reset;

    /* Temperature setpoint, landscape panel. Added after the fields
     * above, and 0 means "none" ("--.-"), so callers that don't know
     * about it keep working. The heater bargraph next to it needs no
     * field of its own: it shows heater_percent / heater_failed. */
    uint16_t     setpoint_x10;       /* 0.1 °C: 365 = 36.5 °C; 0 = none.
                                       * Auto mode only: in manual mode the
                                       * SET row shows heater_percent */
    bool         setpoint_editing;   /* the SET value blinks (shared 500 ms
                                       * blink) while staff adjust it: the
                                       * setpoint in auto, the power in
                                       * manual */

    display_mode_t screen_mode;      /* DISPLAY_MODE_GRAPHICAL (default)
                                       * or DISPLAY_MODE_TEXT - see above.
                                       * (Named separately from `mode`
                                       * above, which is auto/manual.) */
    struct {
        text_cmd_t cmd;               /* which command `seq` fires */
        uint32_t   seq;               /* bump to fire `cmd` (edge-detected
                                        * against the previous call, same
                                        * pattern as apgar_press) */
        uint8_t    row;                /* TEXT_CMD_SEEK's target row */
        char       line[TEXT_COLS + 1]; /* TEXT_CMD_WRITE's payload - NUL-
                                        * terminated; extra bytes past the
                                        * NUL are ignored, missing columns
                                        * are blank-padded on screen */
    } text;                          /* only used while screen_mode == DISPLAY_MODE_TEXT */
} warmer_display_state_t;

/* Initialize the display layer (calls st7796_init internally
 * and paints the static frame). Leaves the backlight OFF: the screen
 * is drawn in the dark, and the caller lights it with
 * display_backlight(true) when it wants it seen - e.g. after first
 * putting a text screen up, so the user doesn't see the warmer screen
 * flash by first (2026-12-10, plan2040's request). */
void display_init(void);

/* The backlight: true = lit. Drawing (display_update()) goes on as
 * normal either way. */
void display_backlight(bool on);

/* Call this often (e.g. every main-loop tick).
 * It will only do work if state changed or blink phase changed.
 *
 * `now_ms` is the system millisecond counter — use the same
 * monotonic clock everywhere (e.g. to_ms_since_boot).
 */
void display_update(const warmer_display_state_t *state, uint32_t now_ms);

#endif /* DISPLAY_H */
