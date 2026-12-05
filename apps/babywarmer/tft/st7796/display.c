/*
 * display.c - Display state machine
 *
 * Core idea: the main loop calls display_update() with a snapshot of
 * the warmer state. We compare against last-rendered state and only
 * repaint things that changed. Blink phase is driven by a single
 * timer so everything blinks in sync.
 */
#include "display.h"

#include <string.h>

#include "st7796.h"
#include "gfx.h"
#include "icons.h"
#include "baby.h"
#include "heat_indicator.h"
#include "apgar_timer.h"
#include "text_console.h"
#include "cue_icons.h"
#include "panel.h"

/* ---- layout constants ---- */
#define BG_COLOR              COLOR_BLACK

#define ICON_COL_X            0       /* icon column starts at left edge */
/* 480x320 landscape layout. The left 256x320 is the ST7735 (128x160)
 * UI at exactly 2x - every size and position doubled, the artwork
 * re-rendered at 2x (input/art). The right 223x320 is the panel with
 * the setpoint and the heater bargraph (panel.c). */
#define ICON_SLOT_H           80      /* 4 slots x 80 = 320 (full height) */
#define ICON_OFFSET_X         4       /* small inset from left edge */
#define ICON_OFFSET_Y         12      /* (80 - ICON_H) / 2: centred in slot */

/* Order per direction: FAIL, ALARM, SENSOR, MODE (top to bottom; MODE
 * shows the word "AUTO" or "MANUAL", in white) */
#define ICON_SLOT_WARNING     0
#define ICON_SLOT_ALARM       1
#define ICON_SLOT_SENSOR      2
#define ICON_SLOT_MODE        3
#define MODE_WORD_X           1       /* "AUTO"/"MANUAL" is 62 wide: x 1..62,
                                       * left of the divider at 66 */

#define DIVIDER_X             66      /* grey vertical line, icons | content */
#define PANEL_DIVIDER_X       256     /* grey vertical line, content | panel */

/* the panel: right of PANEL_DIVIDER_X, full height */
static const panel_box_t PANEL = {
    PANEL_DIVIDER_X + 1, 0, ST7796_WIDTH - PANEL_DIVIDER_X - 1, ST7796_HEIGHT
};

/* 2nd divider: horizontal, between the face row and the APGAR row,
 * from DIVIDER_X to PANEL_DIVIDER_X - touches both vertical dividers,
 * so the lines read as one connected frame rather than a floating stray
 * line. Sits 12px above the timer, inside the face's 160x160 box's
 * own empty bottom margin (the visible circle stops well above this,
 * see baby.c) - not in the gap right above the timer, that read as
 * touching the digits. Being inside the face's box means it has to be
 * redrawn whenever the face is, so it's folded into render_baby() too
 * (like THERM_CUE below) rather than drawn once in render_graphical_frame(). */
#define DIVIDER2_Y            272

#define FACE_CENTER_X         158
#define FACE_CENTER_Y         200     /* center, but a bit below screen middle;
                                       * the 160x160 box is y 120..279 */

/* Thermometer/clock cue icons: plain, neutral, permanent labels (not
 * status indicators) disambiguating "this row is about temperature"
 * (the face) from "this row is a clock reading" (the APGAR timer) -
 * see art/render_cue_icons.py. Positioned in the empty margin to the
 * right of each row's actual content - the face bitmap's visible
 * circle only fills the center of its 160x160 box, and the timer only
 * spans 92px of its row, leaving room on both without shrinking
 * either. THERM_CUE overlaps the tail end of the face's 160x160 blit
 * box, so it's folded into render_baby() rather than drawn separately
 * - see the comment there. */
#define THERM_CUE_X            210
#define THERM_CUE_Y            180    /* (200 - 40/2): THERM_ICON_SIZE is 40 */
#define THERM_CUE_SIZE         40     /* = THERM_ICON_SIZE (cue_icon_bitmaps.h) */
#define CLOCK_CUE_X            212
#define CLOCK_CUE_Y             TIMER_Y

/* heater bar + heat rays, centered above the face */
#define BAR_CX                158
#define BAR_Y                 28
#define BAR_W                 140
#define BAR_H                 16
#define RAYS_TOP_Y            54
#define RAYS_BOT_Y            116     /* just above the face (face top = 120) */

/* APGAR timer (MM:SS), centered below the face and above the bottom edge.
 * Face bottom sits at FACE_CENTER_Y + 80 = 280; screen bottom is 320.
 * The digit glyphs are baked at 32px tall (art/render_timer.py), so the
 * timer spans y 284..315. */
#define TIMER_CX              158
#define TIMER_Y               284

/* ---- blink timing ---- */
#define BLINK_PERIOD_WARNING_MS  500   /* slow */
#define BLINK_PERIOD_ALARM_MS    250   /* fast */

/* ---- internal state ---- */
typedef enum {
    APGAR_STOPPED = 0,    /* at 0:00, steady (power-up, after a reset) */
    APGAR_RUNNING,        /* counting; checkpoint flashing as usual */
    APGAR_PAUSED,         /* frozen; the readout blinks, no checkpoint flash */
} apgar_run_state_t;

typedef struct {
    bool                   initialized;
    warmer_display_state_t last;       /* last rendered state */
    bool                   blink_warn_phase;
    bool                   blink_alarm_phase;
    uint32_t               last_warn_ms;
    uint32_t               last_alarm_ms;

    /* APGAR clock, owned entirely by the display: the caller just
     * forwards rising edges on state->apgar_press / apgar_reset (see
     * display.h); everything else - elapsed time, pause, checkpoint
     * flashing - is computed here.
     *
     * While running, elapsed = now - apgar_start_ms. Pausing stores the
     * elapsed ms in apgar_frozen_ms; continuing moves apgar_start_ms on
     * by the paused duration (start = now - frozen), so the pause
     * doesn't count. Kept in ms, not s, so a pause/continue doesn't
     * lose or gain the part-second it happened in. */
    apgar_run_state_t      apgar_state;
    uint32_t               apgar_start_ms;
    uint32_t               apgar_frozen_ms;
    uint32_t               last_apgar_elapsed_s;

    /* Text-mode cursor: which row the next TEXT_CMD_WRITE lands on.
     * Owned entirely here - the caller only issues CLEAR/SEEK/WRITE
     * commands (see warmer_display_state_t.text), it never tracks
     * position itself. */
    uint8_t                text_cursor_row;
} display_ctx_t;

static display_ctx_t ctx;

/* ---- helpers ---- */

static int16_t slot_y(int slot_index) {
    return slot_index * ICON_SLOT_H + ICON_OFFSET_Y;
}

/* draw mode icon based on state */
static void render_mode_icon(const warmer_display_state_t *s) {
    int16_t x = MODE_WORD_X;
    int16_t y = slot_y(ICON_SLOT_MODE);
    if (s->mode == MODE_AUTO) {
        icon_mode_auto(x, y, ICON_ON, BG_COLOR);
    } else {
        icon_mode_manual(x, y, ICON_ON, BG_COLOR);
    }
}

/* blinks in sync with the warning icon (same timer/phase) when the
 * sensor has a problem; otherwise stays quiet/off */
static void render_sensor_icon(const warmer_display_state_t *s, bool blink_phase) {
    int16_t x = ICON_COL_X + ICON_OFFSET_X;
    int16_t y = slot_y(ICON_SLOT_SENSOR);
    icon_state_t st;
    if (!s->sensor_connected) st = blink_phase ? ICON_ON : ICON_OFF;
    else                      st = ICON_OFF;
    icon_sensor(x, y, st, BG_COLOR);
}

/* warning icon: blinks yellow, but uses ICON_OFF (grey) on the off phase
 * so it looks like a flashing yellow vs grey, not yellow vs background.
 */
static void render_warning_icon(const warmer_display_state_t *s, bool blink_phase) {
    int16_t x = ICON_COL_X + ICON_OFFSET_X;
    int16_t y = slot_y(ICON_SLOT_WARNING);
    icon_state_t st;
    if (s->warning) st = blink_phase ? ICON_ON : ICON_OFF;
    else            st = ICON_OFF;
    icon_warning(x, y, st, BG_COLOR);
}

static void render_alarm_icon(const warmer_display_state_t *s, bool blink_phase) {
    int16_t x = ICON_COL_X + ICON_OFFSET_X;
    int16_t y = slot_y(ICON_SLOT_ALARM);
    icon_state_t st;
    if (s->alarm) st = blink_phase ? ICON_ON : ICON_OFF;
    else          st = ICON_OFF;
    icon_alarm(x, y, st, BG_COLOR);
}

static void render_baby(const warmer_display_state_t *s) {
    baby_draw(FACE_CENTER_X, FACE_CENTER_Y, s->baby, BG_COLOR);
    /* baby_draw() is a full 160x160 blit that overlaps both THERM_CUE and
     * DIVIDER2_Y (see the layout comments above), so redraw them every
     * time the face does or they get overwritten with black.
     *
     * Except the thermometer with no face: it labels the face as "about
     * temperature", and next to an empty box it's a lonely label for
     * nothing. It sticks out past the 160x160 box (x 210..249 vs. ..237),
     * so baby_draw()'s fill doesn't erase all of it - clear it here. */
    if (s->baby == BABY_NONE) {
        st7796_fill_rect(THERM_CUE_X, THERM_CUE_Y, THERM_CUE_SIZE, THERM_CUE_SIZE, BG_COLOR);
    } else {
        cue_icon_thermometer_draw(THERM_CUE_X, THERM_CUE_Y, BG_COLOR);
    }
    gfx_hline(DIVIDER_X, DIVIDER2_Y, PANEL_DIVIDER_X - DIVIDER_X, COLOR_DIM_GREY);
}

/* Static graphical-mode frame: the vertical dividers, the clock cue and
 * the panel's captions -
 * neither ever changes, but they need repainting whenever the screen is
 * wiped (display_init(), and re-entering GRAPHICAL mode from TEXT mode).
 * The horizontal divider and thermometer cue are NOT here - both are
 * folded into render_baby() instead, since they overlap the face's blit
 * box and must be redrawn on every face update, not just on a full wipe. */
static void render_graphical_frame(void) {
    gfx_vline(DIVIDER_X, 0, ST7796_HEIGHT, COLOR_DIM_GREY);
    gfx_vline(PANEL_DIVIDER_X, 0, ST7796_HEIGHT, COLOR_DIM_GREY);
    cue_icon_clock_draw(CLOCK_CUE_X, CLOCK_CUE_Y, BG_COLOR);
    panel_draw_frame(&PANEL, BG_COLOR);
}

/* the heater element + rays above the face and the panel's percent +
 * bargraph show the same two fields, so they're always redrawn together.
 * The small percent under the bargraph is auto mode only: in manual
 * mode the big number in the SET row shows it (render_setpoint). */
static void render_heat_indicator(const warmer_display_state_t *s) {
    heat_indicator_update(BAR_CX, BAR_Y, BAR_W, BAR_H,
                           RAYS_TOP_Y, RAYS_BOT_Y,
                           s->heater_percent, s->heater_failed, BG_COLOR);
    panel_draw_heater(&PANEL, s->heater_percent, s->heater_failed,
                      s->mode != MODE_MANUAL, BG_COLOR);
}

/* The SET row. Auto mode: the temperature setpoint. Manual mode: the
 * heater power, big - the setpoint doesn't apply there, the power is
 * what staff set. Either blinks (shown / blank) on the shared slow
 * blink while being adjusted (setpoint_editing), like the paused APGAR
 * clock. */
static void render_setpoint(const warmer_display_state_t *s, bool blink_phase) {
    bool visible = !s->setpoint_editing || blink_phase;
    if (s->mode == MODE_MANUAL) {
        panel_draw_set_power(&PANEL, s->heater_percent, s->heater_failed, visible, BG_COLOR);
    } else {
        panel_draw_setpoint(&PANEL, s->setpoint_x10, visible, BG_COLOR);
    }
}

/* Running/stopped: plain white MM:SS, flashing black-on-yellow in a
 * checkpoint window. Paused: the frozen MM:SS blinks (white on the
 * on-phase, blank on the off-phase), never the checkpoint flash. */
static void render_apgar_timer(apgar_run_state_t st, uint32_t elapsed_s,
                               bool blink_phase) {
    if (st == APGAR_PAUSED) {
        if (blink_phase) apgar_timer_draw(TIMER_CX, TIMER_Y, elapsed_s, false, BG_COLOR);
        else             apgar_timer_clear(TIMER_CX, TIMER_Y, BG_COLOR);
        return;
    }
    bool in_window = apgar_timer_in_checkpoint_window(elapsed_s);
    apgar_timer_draw(TIMER_CX, TIMER_Y, elapsed_s,
                      in_window && blink_phase, BG_COLOR);
}

/* ---- public API ---- */

void display_init(void) {
    st7796_init();
    st7796_fill_screen(BG_COLOR);

    render_graphical_frame();

    /* paint all icons greyed initially */
    warmer_display_state_t blank;
    memset(&blank, 0, sizeof(blank));
    blank.mode = MODE_AUTO;
    blank.baby = BABY_OK;
    render_mode_icon(&blank);
    render_sensor_icon(&blank, true);
    render_warning_icon(&blank, true);
    render_alarm_icon(&blank, true);
    render_baby(&blank);
    render_heat_indicator(&blank);
    render_setpoint(&blank, true);
    render_apgar_timer(APGAR_STOPPED, 0, true);

    memset(&ctx, 0, sizeof(ctx));   /* also: apgar_state = APGAR_STOPPED */
    ctx.initialized       = true;
    ctx.last              = blank;
    ctx.blink_warn_phase  = true;
    ctx.blink_alarm_phase = true;
}

void display_update(const warmer_display_state_t *state, uint32_t now_ms) {
    if (!ctx.initialized) return;
    if (!state) return;

    /* ---- update blink phases ---- */
    bool warn_changed = false, alarm_changed = false;

    if ((uint32_t)(now_ms - ctx.last_warn_ms) >= BLINK_PERIOD_WARNING_MS) {
        ctx.last_warn_ms = now_ms;
        ctx.blink_warn_phase = !ctx.blink_warn_phase;
        warn_changed = true;
    }
    if ((uint32_t)(now_ms - ctx.last_alarm_ms) >= BLINK_PERIOD_ALARM_MS) {
        ctx.last_alarm_ms = now_ms;
        ctx.blink_alarm_phase = !ctx.blink_alarm_phase;
        alarm_changed = true;
    }

    /* ---- APGAR clock: real elapsed time, kept running no matter which
     * display mode is on screen (e.g. staff can flip to a text screen
     * and back without pausing or losing it) ---- */
    bool press_edge = state->apgar_press && !ctx.last.apgar_press;
    bool reset_edge = state->apgar_reset && !ctx.last.apgar_reset;
    apgar_run_state_t apgar_prev = ctx.apgar_state;
    if (press_edge) {
        switch (ctx.apgar_state) {
        case APGAR_STOPPED:
            ctx.apgar_state    = APGAR_RUNNING;
            ctx.apgar_start_ms = now_ms;
            break;
        case APGAR_RUNNING:
            ctx.apgar_state     = APGAR_PAUSED;
            ctx.apgar_frozen_ms = (uint32_t)(now_ms - ctx.apgar_start_ms);
            break;
        case APGAR_PAUSED:
            ctx.apgar_state    = APGAR_RUNNING;
            ctx.apgar_start_ms = now_ms - ctx.apgar_frozen_ms;
            break;
        }
    }
    if (reset_edge) {
        ctx.apgar_state     = APGAR_STOPPED;
        ctx.apgar_frozen_ms = 0;
    }
    /* force a redraw on any state change (and on a reset, even from
     * stopped - cheap, and keeps the readout honest) */
    bool apgar_edge = reset_edge || ctx.apgar_state != apgar_prev;

    uint32_t apgar_elapsed_ms;
    switch (ctx.apgar_state) {
    case APGAR_RUNNING: apgar_elapsed_ms = (uint32_t)(now_ms - ctx.apgar_start_ms); break;
    case APGAR_PAUSED:  apgar_elapsed_ms = ctx.apgar_frozen_ms;                      break;
    case APGAR_STOPPED:
    default:            apgar_elapsed_ms = 0;                                        break;
    }
    uint32_t apgar_elapsed_s = apgar_elapsed_ms / 1000;
    /* does the readout change with the blink phase? paused: always
     * (it blinks); running: only inside a checkpoint window */
    bool apgar_blinks = ctx.apgar_state == APGAR_PAUSED ||
        (ctx.apgar_state == APGAR_RUNNING &&
         apgar_timer_in_checkpoint_window(apgar_elapsed_s));

    /* ---- mode switch: wipe the screen and force a full repaint of
     * whichever mode we're entering. Needed because the dirty-tracking
     * below only looks at whether individual fields changed since the
     * last call - right after a switch, fields that happen to have
     * stayed the same would otherwise be (wrongly) treated as "already
     * on screen", leaving a blank display. ---- */
    bool screen_mode_changed = state->screen_mode != ctx.last.screen_mode;
    if (screen_mode_changed) {
        st7796_fill_screen(BG_COLOR);
        if (state->screen_mode == DISPLAY_MODE_GRAPHICAL) {
            render_graphical_frame();
            render_mode_icon(state);
            render_sensor_icon(state, ctx.blink_warn_phase);
            render_warning_icon(state, ctx.blink_warn_phase);
            render_alarm_icon(state, ctx.blink_alarm_phase);
            render_baby(state);
            render_heat_indicator(state);
            render_setpoint(state, ctx.blink_warn_phase);
            render_apgar_timer(ctx.apgar_state, apgar_elapsed_s, ctx.blink_warn_phase);
            ctx.last_apgar_elapsed_s = apgar_elapsed_s;
        } else {
            ctx.text_cursor_row = 0;
        }
    }

    if (state->screen_mode == DISPLAY_MODE_TEXT) {
        bool cmd_pending = state->text.seq != ctx.last.text.seq;
        if (cmd_pending) {
            switch (state->text.cmd) {
            case TEXT_CMD_CLEAR:
                text_console_clear(BG_COLOR);
                ctx.text_cursor_row = 0;
                break;
            case TEXT_CMD_SEEK:
                ctx.text_cursor_row = (state->text.row < TEXT_ROWS)
                                       ? state->text.row : (TEXT_ROWS - 1);
                break;
            case TEXT_CMD_WRITE:
                text_console_write_row(ctx.text_cursor_row, state->text.line, BG_COLOR);
                if (ctx.text_cursor_row + 1 < TEXT_ROWS) ctx.text_cursor_row++;
                break;
            case TEXT_CMD_NONE:
            default:
                break;
            }
        }
        ctx.last = *state;
        return;
    }

    /* ---- GRAPHICAL mode: dirty-tracked redraw of whatever changed.
     * Skipped the same tick screen_mode_changed fired, since that
     * already painted everything fresh above. ---- */
    if (!screen_mode_changed) {
        if (state->mode != ctx.last.mode) {
            render_mode_icon(state);
        }
        if (state->sensor_connected != ctx.last.sensor_connected ||
            (!state->sensor_connected && warn_changed)) {
            render_sensor_icon(state, ctx.blink_warn_phase);
        }
        if (state->warning != ctx.last.warning ||
            (state->warning && warn_changed)) {
            render_warning_icon(state, ctx.blink_warn_phase);
        }
        if (state->alarm != ctx.last.alarm ||
            (state->alarm && alarm_changed)) {
            render_alarm_icon(state, ctx.blink_alarm_phase);
        }

        if (state->baby != ctx.last.baby) {
            render_baby(state);
        }

        bool mode_changed = state->mode != ctx.last.mode;
        bool heat_changed = state->heater_percent != ctx.last.heater_percent ||
                            state->heater_failed  != ctx.last.heater_failed;
        if (heat_changed || mode_changed) {
            render_heat_indicator(state);
        }

        if (mode_changed) {
            /* "36.5 °C" and "70%" have different layouts: blank the row */
            panel_clear_set_row(&PANEL, BG_COLOR);
        }
        if (mode_changed ||
            (state->mode == MODE_MANUAL ? heat_changed
                                        : state->setpoint_x10 != ctx.last.setpoint_x10) ||
            state->setpoint_editing != ctx.last.setpoint_editing ||
            (state->setpoint_editing && warn_changed)) {
            render_setpoint(state, ctx.blink_warn_phase);
        }

        if (apgar_edge ||
            apgar_elapsed_s != ctx.last_apgar_elapsed_s ||
            (apgar_blinks && warn_changed)) {
            render_apgar_timer(ctx.apgar_state, apgar_elapsed_s, ctx.blink_warn_phase);
            ctx.last_apgar_elapsed_s = apgar_elapsed_s;
        }
    }

    ctx.last = *state;
}
