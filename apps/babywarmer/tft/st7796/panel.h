/*
 * panel.h - The heater bargraph (right column) and the SET box (bottom
 * right) of the landscape layout (see display.h for where they sit,
 * and art/render_panel.py for the glyphs).
 *
 * Heater column, top to bottom:
 *   ▯ 10 segments, stacked, filling from the bottom: lit =
 *   ▮ ceil(percent / 10), in the heater colour for that percent
 *   ▮ (heat_indicator.c); unlit ones are a dim outline; all unlit
 *   ▮ when the heater failed
 *   HEATER                 caption
 *   70%                    heater output; "--%" when failed. Auto mode
 *                          only: in manual mode the SET box shows it, big
 *
 * SET box, one row:
 *   SET 36.5 °C            auto mode: the setpoint; "--.-" when none
 *   SET  70%               manual mode: the heater power instead (what
 *                          staff set by hand), "--%" when failed
 *                          Either number blinks while being adjusted.
 *
 * History: the first landscape panel was one 223px column with the
 * bargraph horizontal (docs/screenshots/landscape-v*.png). With the
 * baby pictures (2026-12-08) the bargraph went vertical in a narrow
 * column and SET moved to the bottom row.
 */
#ifndef PANEL_H
#define PANEL_H

#include <stdint.h>
#include <stdbool.h>

/* Heater column layout, from the column's top; x centred in it. Here
 * rather than in panel.c so the host test uses the same numbers. */
#define PANEL_N_SEG           10
#define PANEL_SEG_W           44
#define PANEL_SEG_H           15
#define PANEL_SEG_GAP         3
#define PANEL_BAR_Y           10     /* top of the top segment */
#define PANEL_BAR_H           (PANEL_N_SEG * PANEL_SEG_H + (PANEL_N_SEG - 1) * PANEL_SEG_GAP)
#define PANEL_HEATER_LABEL_Y  196
#define PANEL_PC_Y            222    /* percent row, PC_H = 32 tall */

/* SET box: "SET", a gap, then the number; the row as wide as "SET 36.5 °C",
 * centred in the box, so the caption doesn't move between modes. Digits
 * centred in the box's height. */
#define PANEL_SET_GAP         10     /* caption .. number */
#define PANEL_UNIT_GAP        5      /* number .. °C */

typedef struct {
    int16_t x0, y0, w, h;
} panel_box_t;

typedef struct {
    panel_box_t heater;      /* right column */
    panel_box_t set;         /* bottom right */
} panel_t;

/* Captions: static, drawn once per full repaint. */
void panel_draw_frame(const panel_t *p, uint16_t bg);

/* SET, auto mode: the setpoint in 0.1 °C (365 = 36.5 °C) and "°C". 0
 * shows "--.-"; values over 99.9 °C show 99.9. `visible` false blanks
 * the number (the "off" half of the editing blink); the unit stays. */
void panel_draw_setpoint(const panel_t *p, uint16_t setpoint_x10,
                         bool visible, uint16_t bg);

/* SET, manual mode: the heater power, big ("70%", "--%" when failed).
 * `visible` as above; the '%' stays. */
void panel_draw_set_power(const panel_t *p, uint8_t percent,
                          bool heater_failed, bool visible, uint16_t bg);

/* Blank the SET number and unit: call it before switching between the
 * two above, whose layouts differ. The caption stays. */
void panel_clear_set_row(const panel_t *p, uint16_t bg);

/* The bargraph, and under HEATER the percent readout - or, with
 * `show_number` false (manual mode), a blank row there. */
void panel_draw_heater(const panel_t *p, uint8_t percent,
                       bool heater_failed, bool show_number, uint16_t bg);

/* Number of lit segments for `percent` (0..10), for tests. */
int panel_lit_segments(uint8_t percent);

/* Where SET's number starts (x) and its top (y), for tests. */
int16_t panel_set_number_x(const panel_t *p);
int16_t panel_set_number_y(const panel_t *p);

#endif /* PANEL_H */
