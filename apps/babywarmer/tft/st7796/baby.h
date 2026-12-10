/*
 * baby.h - The baby picture: a line drawing of the baby on its back,
 * head to the right (where the warmer's pole is), coloured and
 * decorated for its temperature state, with the skin probe on it.
 * Pre-baked by input/art/render_babies.py (from babies/png/) into
 * baby_bitmaps.h, run-length encoded.
 *
 * Replaced the emoji faces 2026-12-08; redrawn from Leon's second
 * sketch, with the words, 2026-12-09.
 */
#ifndef BABY_H
#define BABY_H

#include <stdint.h>
#include <stdbool.h>

typedef enum {
    BABY_COLD     = 0,    /* blue skin, unhappy, "COLD" above */
    BABY_WARMING  = 1,    /* the neutral picture, "WARMING UP" under the
                           * baby while the sensor is on (BABY_PROBE_OK) */
    BABY_OK       = 2,    /* comfortable, on target: pink, smiling */
    BABY_HOT      = 3,    /* red skin, unhappy, "HOT" above */
    BABY_NONE     = 4,    /* the skin reading isn't meaningful (manual
                           * mode, safe mode): the neutral picture, no
                           * words.
                           * Added at the end so the values above keep
                           * their numbers. */
} baby_state_t;

/* What is drawn at the probe's place on the baby. */
typedef enum {
    BABY_PROBE_NONE  = 0,   /* nothing: the bare picture */
    BABY_PROBE_OK    = 1,   /* the probe, taped on, yellow cable */
    BABY_PROBE_ALARM = 2,   /* the probe red with a red glow, orange cable,
                             * a warning triangle, and "CHECK SENSOR"
                             * under the baby */
} baby_probe_t;

/* Size of the picture (art/render_babies.py). */
#define BABY_PIC_W  323
#define BABY_PIC_H  262

/* The whole picture, top-left at (x0, y0). It covers its whole box. */
void baby_draw(int16_t x0, int16_t y0, baby_state_t state, baby_probe_t probe);

/* Only the probe's part of the picture: the box holding every probe
 * layer, and the text box (CHECK SENSOR / WARMING UP). What a blink between probes
 * needs, ~3x fewer pixels. */
void baby_draw_probe(int16_t x0, int16_t y0, baby_state_t state, baby_probe_t probe);

/* The two boxes baby_draw_probe() repaints, relative to (x0, y0); for
 * tests. */
void baby_probe_box(int16_t *x, int16_t *y, int16_t *w, int16_t *h);
void baby_text_box(int16_t *x, int16_t *y, int16_t *w, int16_t *h);

#endif /* BABY_H */
