/*
 * panel.c - see panel.h.
 */
#include "panel.h"
#include "st7796.h"
#include "gfx.h"
#include "heat_indicator.h"
#include "panel_bitmaps.h"

/* vertical layout: PANEL_* in panel.h */
#define HEATER_LABEL_Y   PANEL_HEATER_LABEL_Y
#define PC_Y             PANEL_PC_Y
#define BAR_Y            PANEL_BAR_Y
#define BAR_H            PANEL_BAR_H
#define DIVIDER_Y        PANEL_DIVIDER_Y
#define SET_LABEL_Y      PANEL_SET_LABEL_Y
#define SP_Y             PANEL_SP_Y
#define N_SEG            PANEL_N_SEG
#define SEG_W            PANEL_SEG_W
#define SEG_GAP          PANEL_SEG_GAP
#define BAR_W            (N_SEG * SEG_W + (N_SEG - 1) * SEG_GAP)
#define SEG_OFF_COLOR    COLOR_DIM_GREY      /* unlit segment outline: as the
                                              * dividers. Outline, not fill: at
                                              * low percent the lit colour is a
                                              * dark grey too */

/* setpoint row: "dd.d" + 6px + "°C", centred as one block */
#define SP_VALUE_W       (3 * SP_W + SP_DOT_W)
#define SP_UNIT_GAP      6
#define SP_ROW_W         (SP_VALUE_W + SP_UNIT_GAP + LABEL_UNIT_C_W)

/* percent row: always 3 digit cells + '%' (blank leading cells), so the
 * '%' doesn't move as the number changes */
#define PC_ROW_W         (3 * PC_W + PC_PCT_W)
/* the same, big, in the SET row (manual mode) */
#define SP_PC_ROW_W      (4 * SP_W)

static const uint16_t *const SP_DIGITS[10] = {
    sp_digit_0, sp_digit_1, sp_digit_2, sp_digit_3, sp_digit_4,
    sp_digit_5, sp_digit_6, sp_digit_7, sp_digit_8, sp_digit_9,
};
static const uint16_t *const PC_DIGITS[10] = {
    pc_digit_0, pc_digit_1, pc_digit_2, pc_digit_3, pc_digit_4,
    pc_digit_5, pc_digit_6, pc_digit_7, pc_digit_8, pc_digit_9,
};

static int16_t cx(const panel_box_t *b) { return b->x0 + b->w / 2; }

void panel_draw_frame(const panel_box_t *b, uint16_t bg) {
    (void)bg;
    st7796_draw_bitmap(cx(b) - LABEL_SET_W / 2, b->y0 + SET_LABEL_Y,
                       LABEL_SET_W, LABEL_SET_H, label_set);
    st7796_draw_bitmap(cx(b) - LABEL_HEATER_W / 2, b->y0 + HEATER_LABEL_Y,
                       LABEL_HEATER_W, LABEL_HEATER_H, label_heater);
    gfx_hline(b->x0, b->y0 + DIVIDER_Y, b->w, COLOR_DIM_GREY);
}

void panel_clear_set_row(const panel_box_t *b, uint16_t bg) {
    st7796_fill_rect(b->x0, b->y0 + SP_Y, b->w, SP_H, bg);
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

void panel_draw_set_power(const panel_box_t *b, uint8_t percent,
                          bool heater_failed, bool visible, uint16_t bg) {
    int16_t x = cx(b) - SP_PC_ROW_W / 2;
    int16_t y = b->y0 + SP_Y;
    if (visible) {
        percent_cells(x, y, SP_W, SP_H, SP_DIGITS, sp_minus, percent, heater_failed, bg);
    } else {
        st7796_fill_rect(x, y, 3 * SP_W, SP_H, bg);
    }
    /* the '%' stays during the editing blink, like the °C */
    st7796_draw_bitmap(x + 3 * SP_W, y, SP_W, SP_H, sp_percent);
}

void panel_draw_setpoint(const panel_box_t *b, uint16_t setpoint_x10,
                         bool visible, uint16_t bg) {
    int16_t x = cx(b) - SP_ROW_W / 2;
    int16_t y = b->y0 + SP_Y;
    /* the unit stays during the editing blink */
    st7796_draw_bitmap(x + SP_VALUE_W + SP_UNIT_GAP, y + 4,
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

void panel_draw_heater(const panel_box_t *b, uint8_t percent,
                       bool heater_failed, bool show_number, uint16_t bg) {
    if (percent > 100) percent = 100;

    /* readout (manual mode: blank, the big SET-row number shows it) */
    int16_t x = cx(b) - PC_ROW_W / 2;
    int16_t y = b->y0 + PC_Y;
    if (show_number) {
        percent_cells(x, y, PC_W, PC_H, PC_DIGITS, pc_minus, percent, heater_failed, bg);
        st7796_draw_bitmap(x + 3 * PC_W, y, PC_PCT_W, PC_H, pc_percent);
    } else {
        st7796_fill_rect(x, y, PC_ROW_W, PC_H, bg);
    }

    /* bar */
    int lit = heater_failed ? 0 : panel_lit_segments(percent);
    uint16_t on = heat_color_for_percent(percent);
    x = cx(b) - BAR_W / 2;
    for (int i = 0; i < N_SEG; i++, x += SEG_W + SEG_GAP) {
        if (i < lit) {
            st7796_fill_rect(x, b->y0 + BAR_Y, SEG_W, BAR_H, on);
        } else {
            st7796_fill_rect(x, b->y0 + BAR_Y, SEG_W, BAR_H, bg);
            gfx_rect(x, b->y0 + BAR_Y, SEG_W, BAR_H, SEG_OFF_COLOR);
        }
    }
}
