/*
 * panel.h - The landscape layout's right-hand panel: the temperature
 * setpoint and the heater-power bargraph (see display.h for where it
 * sits, and art/render_panel.py for the glyphs).
 *
 *   [■■■■■■■□□□]           10 segments, lit = ceil(percent / 10), filled
 *                          in the heater element's colour for that
 *                          percent (heat_indicator.c); unlit ones are a
 *                          dim outline; all unlit when failed
 *   HEATER                 caption
 *   70%                    heater output; "--%" when the heater failed.
 *                          Auto mode only: in manual mode it's the big
 *                          number below instead
 *   ------------------     dim divider
 *   SET                    caption
 *   36.5 °C                auto mode: the setpoint, big; "--.-" when
 *                          there is none
 *   70%                    manual mode: the heater power instead (what
 *                          staff set by hand; the temperature setpoint
 *                          doesn't apply), big; "--%" when failed.
 *                          Either blinks while it's being adjusted.
 *
 * Heater on top, setpoint below (swapped 2026-12-02; the first version
 * had the setpoint on top, see docs/screenshots/). In the heater part
 * the bargraph comes first, level with the heater element, then its
 * caption and number (also 2026-12-02).
 */
#ifndef PANEL_H
#define PANEL_H

#include <stdint.h>
#include <stdbool.h>

/* Vertical layout, from the top of the box (box height 320); x is
 * centred on x0 + w / 2. Here rather than in panel.c so the host test
 * uses the same numbers. */
#define PANEL_BAR_Y           24     /* bargraph, 52 tall: to 75 */
#define PANEL_HEATER_LABEL_Y  92
#define PANEL_PC_Y            120    /* percent row, PC_H = 32 tall: to 151 */
#define PANEL_BAR_H           52
#define PANEL_N_SEG           10
#define PANEL_SEG_W           17
#define PANEL_SEG_GAP         2
#define PANEL_DIVIDER_Y       172
#define PANEL_SET_LABEL_Y     192
#define PANEL_SP_Y            222    /* setpoint row, SP_H = 60 tall: to 281 */

/* The panel's box; everything is centred on x0 + w / 2. */
typedef struct {
    int16_t x0, y0, w, h;
} panel_box_t;

/* Captions and the divider: static, drawn once per full repaint. */
void panel_draw_frame(const panel_box_t *b, uint16_t bg);

/* The SET row, auto mode: the setpoint in 0.1 °C (365 = 36.5 °C) and
 * "°C". 0 shows "--.-"; values over 99.9 °C show 99.9. `visible` false
 * blanks the number (the "off" half of the editing blink); the unit
 * stays. */
void panel_draw_setpoint(const panel_box_t *b, uint16_t setpoint_x10,
                         bool visible, uint16_t bg);

/* The SET row, manual mode: the heater power, big ("70%", "--%" when
 * failed). `visible` as above; the '%' stays. */
void panel_draw_set_power(const panel_box_t *b, uint8_t percent,
                          bool heater_failed, bool visible, uint16_t bg);

/* Blank the whole SET row: call it before switching between the two
 * above, whose layouts differ. */
void panel_clear_set_row(const panel_box_t *b, uint16_t bg);

/* The bargraph, and under HEATER the percent readout - or, with
 * `show_number` false (manual mode), a blank row there. */
void panel_draw_heater(const panel_box_t *b, uint8_t percent,
                       bool heater_failed, bool show_number, uint16_t bg);

/* Number of lit segments for `percent` (0..10), for tests. */
int panel_lit_segments(uint8_t percent);

#endif /* PANEL_H */
