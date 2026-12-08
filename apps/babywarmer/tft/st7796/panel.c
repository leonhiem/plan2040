/*
 * panel.c - see panel.h.
 */
#include "panel.h"
#include "st7796.h"
#include "gfx.h"
#include "heat_indicator.h"
#include "panel_bitmaps.h"

#define SEG_OFF_COLOR    COLOR_DIM_GREY      /* unlit segment outline: as the
                                              * dividers. Outline, not fill: at
                                              * low percent the lit colour is a
                                              * dark grey too */

/* SET row: "SET" gap "dd.d" gap "°C" */
#define SP_VALUE_W       (3 * SP_W + SP_DOT_W)
#define SET_ROW_W        (LABEL_SET_W + PANEL_SET_GAP + SP_VALUE_W + PANEL_UNIT_GAP + LABEL_UNIT_C_W)
#define SET_NUMBER_W     (SP_VALUE_W + PANEL_UNIT_GAP + LABEL_UNIT_C_W)   /* >= 4 * SP_W ("100%") */

/* percent row: always 3 digit cells + '%' (blank leading cells), so the
 * '%' doesn't move as the number changes */
#define PC_ROW_W         (3 * PC_W + PC_PCT_W)

static const uint16_t *const SP_DIGITS[10] = {
    sp_digit_0, sp_digit_1, sp_digit_2, sp_digit_3, sp_digit_4,
    sp_digit_5, sp_digit_6, sp_digit_7, sp_digit_8, sp_digit_9,
};
static const uint16_t *const PC_DIGITS[10] = {
    pc_digit_0, pc_digit_1, pc_digit_2, pc_digit_3, pc_digit_4,
    pc_digit_5, pc_digit_6, pc_digit_7, pc_digit_8, pc_digit_9,
};

static int16_t heater_cx(const panel_t *p) { return p->heater.x0 + p->heater.w / 2; }
static int16_t set_row_x(const panel_t *p) { return p->set.x0 + (p->set.w - SET_ROW_W) / 2; }

int16_t panel_set_number_x(const panel_t *p) {
    return set_row_x(p) + LABEL_SET_W + PANEL_SET_GAP;
}
int16_t panel_set_number_y(const panel_t *p) {
    return p->set.y0 + (p->set.h - SP_H) / 2;
}

void panel_draw_frame(const panel_t *p, uint16_t bg) {
    (void)bg;
    /* caption on the digits' optical middle */
    st7796_draw_bitmap(set_row_x(p), panel_set_number_y(p) + (SP_H - LABEL_SET_H) / 2,
                       LABEL_SET_W, LABEL_SET_H, label_set);
    st7796_draw_bitmap(heater_cx(p) - LABEL_HEATER_W / 2, p->heater.y0 + PANEL_HEATER_LABEL_Y,
                       LABEL_HEATER_W, LABEL_HEATER_H, label_heater);
}

void panel_clear_set_row(const panel_t *p, uint16_t bg) {
    st7796_fill_rect(panel_set_number_x(p), panel_set_number_y(p), SET_NUMBER_W, SP_H, bg);
}

/* "ppp" in 3 cells (leading cells blank, "--" when failed), from x */
static void percent_cells(int16_t x, int16_t y, int16_t w, int16_t h,
                          const uint16_t *const digits[10], const uint16_t *minus,
                          uint8_t percent, bool heater_failed, uint16_t bg) {
    if (percent > 100) percent = 100;
    const uint16_t *c[3] = { 0, 0, 0 };     /* 0 = blank cell */
    if (heater_failed) {
        c[1] = c[2] = minus;
    } else {
        if (percent >= 100) c[0] = digits[1];
        if (percent >= 10)  c[1] = digits[(percent / 10) % 10];
        c[2] = digits[percent % 10];
    }
    for (int i = 0; i < 3; i++, x += w) {
        if (c[i]) st7796_draw_bitmap(x, y, w, h, c[i]);
        else      st7796_fill_rect(x, y, w, h, bg);
    }
}

void panel_draw_set_power(const panel_t *p, uint8_t percent,
                          bool heater_failed, bool visible, uint16_t bg) {
    int16_t x = panel_set_number_x(p);
    int16_t y = panel_set_number_y(p);
    if (visible) {
        percent_cells(x, y, SP_W, SP_H, SP_DIGITS, sp_minus, percent, heater_failed, bg);
    } else {
        st7796_fill_rect(x, y, 3 * SP_W, SP_H, bg);
    }
    /* the '%' stays during the editing blink, like the °C */
    st7796_draw_bitmap(x + 3 * SP_W, y, SP_W, SP_H, sp_percent);
}

void panel_draw_setpoint(const panel_t *p, uint16_t setpoint_x10,
                         bool visible, uint16_t bg) {
    int16_t x = panel_set_number_x(p);
    int16_t y = panel_set_number_y(p);
    /* the unit stays during the editing blink; top-aligned with the
     * digits' cap height, as a superscript-ish unit */
    st7796_draw_bitmap(x + SP_VALUE_W + PANEL_UNIT_GAP, y + 3,
                       LABEL_UNIT_C_W, LABEL_UNIT_C_H, label_unit_c);
    if (!visible) {
        st7796_fill_rect(x, y, SP_VALUE_W, SP_H, bg);
        return;
    }
    if (setpoint_x10 > 999) setpoint_x10 = 999;
    const uint16_t *c[3];
    if (setpoint_x10 == 0) {
        c[0] = c[1] = c[2] = sp_minus;
    } else {
        c[0] = SP_DIGITS[setpoint_x10 / 100];
        c[1] = SP_DIGITS[(setpoint_x10 / 10) % 10];
        c[2] = SP_DIGITS[setpoint_x10 % 10];
    }
    if (setpoint_x10 != 0 && setpoint_x10 < 100) {
        st7796_fill_rect(x, y, SP_W, SP_H, bg);      /* " 9.5", no leading 0 */
    } else {
        st7796_draw_bitmap(x, y, SP_W, SP_H, c[0]);
    }
    x += SP_W;
    st7796_draw_bitmap(x, y, SP_W, SP_H, c[1]);     x += SP_W;
    st7796_draw_bitmap(x, y, SP_DOT_W, SP_H, sp_dot); x += SP_DOT_W;
    st7796_draw_bitmap(x, y, SP_W, SP_H, c[2]);
}

int panel_lit_segments(uint8_t percent) {
    if (percent > 100) percent = 100;
    return (percent + 9) / 10;      /* any output at all lights one */
}

void panel_draw_heater(const panel_t *p, uint8_t percent,
                       bool heater_failed, bool show_number, uint16_t bg) {
    if (percent > 100) percent = 100;

    /* readout (manual mode: blank, the big SET number shows it) */
    int16_t x = heater_cx(p) - PC_ROW_W / 2;
    int16_t y = p->heater.y0 + PANEL_PC_Y;
    if (show_number) {
        percent_cells(x, y, PC_W, PC_H, PC_DIGITS, pc_minus, percent, heater_failed, bg);
        st7796_draw_bitmap(x + 3 * PC_W, y, PC_PCT_W, PC_H, pc_percent);
    } else {
        st7796_fill_rect(x, y, PC_ROW_W, PC_H, bg);
    }

    /* bar: segment 0 at the bottom */
    int lit = heater_failed ? 0 : panel_lit_segments(percent);
    uint16_t on = heat_color_for_percent(percent);
    x = heater_cx(p) - PANEL_SEG_W / 2;
    y = p->heater.y0 + PANEL_BAR_Y + PANEL_BAR_H - PANEL_SEG_H;
    for (int i = 0; i < PANEL_N_SEG; i++, y -= PANEL_SEG_H + PANEL_SEG_GAP) {
        if (i < lit) {
            st7796_fill_rect(x, y, PANEL_SEG_W, PANEL_SEG_H, on);
        } else {
            st7796_fill_rect(x, y, PANEL_SEG_W, PANEL_SEG_H, bg);
            gfx_rect(x, y, PANEL_SEG_W, PANEL_SEG_H, SEG_OFF_COLOR);
        }
    }
}
