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
#include "apgar_timer.h"
#include "text_console.h"
#include "cue_icons.h"
#include "panel.h"

/* ---- layout constants ---- */
#define BG_COLOR              COLOR_BLACK

#define ICON_COL_X            0       /* icon column starts at left edge */
/* 480x320 landscape layout:
 *
 *   x 0..65   the icon column, y 0..261: FAIL, ALARM, SENSOR, as the
 *             ST7735's at 2x
 *   x 66      grey vertical divider, down to the horizontal one
 *   x 67..389 the baby picture (323x262, baby.h), y 0..261
 *   x 390     grey vertical divider, down to the horizontal one
 *   x 391..479 the heater column: vertical bargraph, HEATER, percent
 *   y 262     grey horizontal divider, full width
 *   y 263..319 the bottom row, full width: the APGAR clock (x 0..149),
 *             the mode word AUTO/MANUAL (x 151..259), SET (x 261..479),
 *             grey vertical dividers between them
 *
 * The heater element and rays above the face are gone with the
 * pictures (staff read the rays as hair). The mode word was the icon
 * column's 4th slot, left of the clock, until 2026-12-09: swapped, so
 * the clock is in the corner and the mode sits next to SET. */
#define ICON_SLOT_H           80      /* 3 slots x 80, above the bottom row */
#define ICON_OFFSET_X         4       /* small inset from left edge */
#define ICON_OFFSET_Y         12      /* (80 - ICON_H) / 2: centred in slot */

/* Order per direction: FAIL, ALARM, SENSOR (top to bottom) */
#define ICON_SLOT_WARNING     0
#define ICON_SLOT_ALARM       1
#define ICON_SLOT_SENSOR      2

#define DIVIDER_X             66      /* icons | picture */
#define PIC_X                 (DIVIDER_X + 1)
#define PIC_Y                 0
#define COLUMN_DIVIDER_X      (PIC_X + BABY_PIC_W)          /* 390: picture | heater */
#define BOTTOM_DIVIDER_Y      (PIC_Y + BABY_PIC_H)          /* 262: picture | bottom row */
#define BOTTOM_Y              (BOTTOM_DIVIDER_Y + 1)        /* 263 */
#define BOTTOM_H              (ST7796_HEIGHT - BOTTOM_Y)    /* 57 */
#define APGAR_DIVIDER_X       150     /* APGAR | mode word */
#define SET_DIVIDER_X         260     /* mode word | SET */

/* the mode word, "AUTO" or "MANUAL", in white: a 62x56 cell
 * (icon_bitmaps.h MODE_W x ICON_H), centred in x 151..259 */
#define MODE_WORD_W           62
#define MODE_WORD_X           (APGAR_DIVIDER_X + 1 + (SET_DIVIDER_X - APGAR_DIVIDER_X - 1 - MODE_WORD_W) / 2)
#define MODE_WORD_Y           (BOTTOM_Y + (BOTTOM_H - ICON_H) / 2)

static const panel_t PANEL = {
    .heater = { COLUMN_DIVIDER_X + 1, 0,
                ST7796_WIDTH - COLUMN_DIVIDER_X - 1, BOTTOM_DIVIDER_Y },
    .set    = { SET_DIVIDER_X + 1, BOTTOM_Y,
                ST7796_WIDTH - SET_DIVIDER_X - 1, BOTTOM_H },
};

/* APGAR timer (MM:SS, 92 wide: 4 digits of 20 + the 12 colon, 32 tall,
 * art/render_timer.py) with the clock cue (32) 8px right of it,
 * centred as one block in the bottom row's left part, x 0..149. */
#define TIMER_W               92
#define CLOCK_GAP             8
#define CLOCK_W               32      /* CLOCK_ICON_SIZE, art/render_cue_icons.py */
#define APGAR_BLOCK_X         ((APGAR_DIVIDER_X - (TIMER_W + CLOCK_GAP + CLOCK_W)) / 2)
#define TIMER_CX              (APGAR_BLOCK_X + TIMER_W / 2)
#define TIMER_Y               (BOTTOM_Y + (BOTTOM_H - 32) / 2)
#define CLOCK_CUE_X           (APGAR_BLOCK_X + TIMER_W + CLOCK_GAP)
#define CLOCK_CUE_Y           TIMER_Y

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
    int16_t y = MODE_WORD_Y;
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

/* The probe on the picture follows the skin sensor: taped on while
 * connected; when not, the red alarm probe blinks on and off with the
 * SENSOR icon (same slow phase). */
static baby_probe_t probe_for(const warmer_display_state_t *s, bool blink_phase) {
    if (s->mode == MODE_MANUAL) return BABY_PROBE_NONE;
    if (s->sensor_connected) return BABY_PROBE_OK;
    return blink_phase ? BABY_PROBE_ALARM : BABY_PROBE_NONE;
}

/* Manual mode: the neutral baby without the probe, whatever `baby` and
 * `sensor_connected` say - staff run the heater by hand, so the skin
 * reading isn't what the screen is about (2026-12-09). The SENSOR icon
 * still shows the sensor. */
static baby_state_t picture_for(const warmer_display_state_t *s) {
    return s->mode == MODE_MANUAL ? BABY_NONE : s->baby;
}

static void render_baby(const warmer_display_state_t *s, bool blink_phase) {
    baby_draw(PIC_X, PIC_Y, picture_for(s), probe_for(s, blink_phase));
}

static void render_probe(const warmer_display_state_t *s, bool blink_phase) {
    baby_draw_probe(PIC_X, PIC_Y, picture_for(s), probe_for(s, blink_phase));
}

/* Static graphical-mode frame: the dividers, the clock cue and the
 * panel's captions - none ever changes, but they need repainting
 * whenever the screen is wiped (display_init(), and re-entering
 * GRAPHICAL mode from TEXT mode). None overlaps the picture. */
static void render_graphical_frame(void) {
    gfx_vline(DIVIDER_X, 0, BOTTOM_DIVIDER_Y, COLOR_DIM_GREY);
    gfx_vline(COLUMN_DIVIDER_X, 0, BOTTOM_DIVIDER_Y, COLOR_DIM_GREY);
    gfx_hline(0, BOTTOM_DIVIDER_Y, ST7796_WIDTH, COLOR_DIM_GREY);
    gfx_vline(APGAR_DIVIDER_X, BOTTOM_Y, BOTTOM_H, COLOR_DIM_GREY);
    gfx_vline(SET_DIVIDER_X, BOTTOM_Y, BOTTOM_H, COLOR_DIM_GREY);
    cue_icon_clock_draw(CLOCK_CUE_X, CLOCK_CUE_Y, BG_COLOR);
    panel_draw_frame(&PANEL, BG_COLOR);
}

/* The bargraph and the percent under HEATER. The percent is auto mode
 * only: in manual mode the big number in SET shows it (render_setpoint). */
static void render_heat_indicator(const warmer_display_state_t *s) {
    panel_draw_heater(&PANEL, s->heater_percent, s->heater_failed,
                      s->mode != MODE_MANUAL, BG_COLOR);
}

/* SET. Auto mode: the temperature setpoint. Manual mode: the heater
 * power, big - the setpoint doesn't apply there, the power is what
 * staff set. Either blinks (shown / blank) on the shared slow blink
 * while being adjusted (setpoint_editing), like the paused APGAR clock. */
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
    render_baby(&blank, true);
    render_heat_indicator(&blank);
    render_setpoint(&blank, true);
    render_apgar_timer(APGAR_STOPPED, 0, true);

    memset(&ctx, 0, sizeof(ctx));   /* also: apgar_state = APGAR_STOPPED */
    ctx.initialized       = true;
    ctx.last              = blank;
    ctx.blink_warn_phase  = true;
    ctx.blink_alarm_phase = true;
}

void display_backlight(bool on) {
    st7796_backlight(on);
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
            render_baby(state, ctx.blink_warn_phase);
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

        bool manual = state->mode == MODE_MANUAL;
        if (state->mode != ctx.last.mode ||
            (!manual && (state->baby != ctx.last.baby ||
                         state->sensor_connected != ctx.last.sensor_connected))) {
            render_baby(state, ctx.blink_warn_phase);
        } else if (!manual && !state->sensor_connected && warn_changed) {
            render_probe(state, ctx.blink_warn_phase);
        }

        bool mode_changed = state->mode != ctx.last.mode;
        bool heat_changed = state->heater_percent != ctx.last.heater_percent ||
                            state->heater_failed  != ctx.last.heater_failed;
        if (heat_changed || mode_changed) {
            render_heat_indicator(state);
        }

        if (mode_changed) {
            /* "36.5 °C" and "70%" have different layouts: blank the number */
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
