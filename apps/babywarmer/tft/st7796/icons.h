/*
 * icons.h - Five status row icons for the baby warmer display.
 *
 * Each icon fits in a 56x56 box and is drawn at (x, y) = top-left.
 * State controls visibility:
 *   ICON_OFF = dim/grey (inactive)
 *   ICON_ON  = bright (active - the caller toggles ON/OFF over time to
 *              blink, e.g. warning/alarm/sensor-problem)
 *
 * NOTE: each draw function fully repaints the 56x56 region (it's a full
 *       bitmap blit), so no stale pixels remain.
 */
#ifndef ICONS_H
#define ICONS_H

#include <stdint.h>
#include <stdbool.h>

#define ICON_W 56   /* art/render_icons.py */
#define ICON_H 56

typedef enum {
    ICON_OFF   = 0,
    ICON_ON    = 1,
} icon_state_t;

/* Each icon clears its 56x56 box to `bg` first. The two mode words
 * ("AUTO" / "MANUAL") are wider: a MODE_W x MODE_H box (62x56, see
 * icon_bitmaps.h), so "MANUAL" fits at the same letter size as "AUTO". */
void icon_mode_auto   (int16_t x, int16_t y, icon_state_t s, uint16_t bg);
void icon_mode_manual (int16_t x, int16_t y, icon_state_t s, uint16_t bg);
void icon_sensor      (int16_t x, int16_t y, icon_state_t s, uint16_t bg);
void icon_warning     (int16_t x, int16_t y, icon_state_t s, uint16_t bg);
void icon_alarm       (int16_t x, int16_t y, icon_state_t s, uint16_t bg);

#endif /* ICONS_H */
