/*
 * baby.c - The baby picture (baby.h), from baby_bitmaps.h.
 *
 * Encoding (art/render_babies.py): each picture is a list of tokens,
 * with an index of where each row starts, so any row decodes on its
 * own. A token is a header word, then colours:
 *   picture: bit 15 set   - a run: (h & 0x7FFF) pixels of the next word
 *            bit 15 clear - h literal colours follow
 *   probe:   bits 15..14 00 - (h & 0x3FFF) transparent pixels
 *                        01 - that many opaque colours follow
 *                        10 - that many {colour, alpha 0..255} pairs
 * The layers cover only their own box (BABY_<LAYER>_X/Y/W/H): the
 * taped probe, the alarm probe, and two texts in the same place under
 * the baby, never both: "CHECK SENSOR" (with the alarm probe) and
 * "WARMING UP" (BABY_WARMING with the taped probe, i.e. the sensor on).
 * The texts are layers of their own so the blink redraws two small
 * boxes rather than one box round the probe and the text.
 *
 * Drawing is row by row: decode the picture's row into a line buffer,
 * lay the probe's row over it, send the row.
 */
#include "baby.h"
#include "st7796.h"
#include "baby_bitmaps.h"

#if BABY_ART_W != BABY_PIC_W || BABY_ART_H != BABY_PIC_H
#error "baby_bitmaps.h and baby.h disagree on the picture's size"
#endif

typedef struct {
    const uint16_t *data;
    const uint32_t *rows;
} picture_t;

typedef struct {
    int16_t x, y, w, h;
    const uint16_t *data;
    const uint32_t *rows;
} layer_t;

static const picture_t PICTURES[] = {
    [BABY_COLD]    = { baby_cold_data,    baby_cold_rows },
    [BABY_WARMING] = { baby_neutral_data, baby_neutral_rows },   /* + WARMING UP */
    [BABY_OK]      = { baby_comfort_data, baby_comfort_rows },
    [BABY_HOT]     = { baby_hot_data,     baby_hot_rows },
    [BABY_NONE]    = { baby_neutral_data, baby_neutral_rows },
};

static const layer_t PROBE_OK = {
    BABY_PROBE_OK_X, BABY_PROBE_OK_Y, BABY_PROBE_OK_W, BABY_PROBE_OK_H,
    baby_probe_ok_data, baby_probe_ok_rows,
};
static const layer_t PROBE_ALARM = {
    BABY_PROBE_ALARM_X, BABY_PROBE_ALARM_Y, BABY_PROBE_ALARM_W, BABY_PROBE_ALARM_H,
    baby_probe_alarm_data, baby_probe_alarm_rows,
};
static const layer_t WARMING_UP = {
    BABY_WARMING_UP_X, BABY_WARMING_UP_Y, BABY_WARMING_UP_W, BABY_WARMING_UP_H,
    baby_warming_up_data, baby_warming_up_rows,
};
static const layer_t CHECK_SENSOR = {
    BABY_CHECK_SENSOR_X, BABY_CHECK_SENSOR_Y, BABY_CHECK_SENSOR_W, BABY_CHECK_SENSOR_H,
    baby_check_sensor_data, baby_check_sensor_rows,
};

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* the box covering both texts (they share a place) */
#define TEXT_BOX_X   MIN(BABY_CHECK_SENSOR_X, BABY_WARMING_UP_X)
#define TEXT_BOX_Y   MIN(BABY_CHECK_SENSOR_Y, BABY_WARMING_UP_Y)
#define TEXT_BOX_X1  MAX(BABY_CHECK_SENSOR_X + BABY_CHECK_SENSOR_W, BABY_WARMING_UP_X + BABY_WARMING_UP_W)
#define TEXT_BOX_Y1  MAX(BABY_CHECK_SENSOR_Y + BABY_CHECK_SENSOR_H, BABY_WARMING_UP_Y + BABY_WARMING_UP_H)

/* the box covering both probe layers */
#define PROBE_BOX_X  MIN(BABY_PROBE_OK_X, BABY_PROBE_ALARM_X)
#define PROBE_BOX_Y  MIN(BABY_PROBE_OK_Y, BABY_PROBE_ALARM_Y)
#define PROBE_BOX_X1 MAX(BABY_PROBE_OK_X + BABY_PROBE_OK_W, BABY_PROBE_ALARM_X + BABY_PROBE_ALARM_W)
#define PROBE_BOX_Y1 MAX(BABY_PROBE_OK_Y + BABY_PROBE_OK_H, BABY_PROBE_ALARM_Y + BABY_PROBE_ALARM_H)

static uint16_t line[BABY_PIC_W];

static void decode_row(const picture_t *p, int y) {
    const uint16_t *t = p->data + p->rows[y];
    int x = 0;
    while (x < BABY_PIC_W) {
        uint16_t h = *t++;
        int n = h & 0x7FFF;
        if (n > BABY_PIC_W - x) n = BABY_PIC_W - x;     /* never past the buffer */
        if (h & 0x8000) {
            uint16_t c = *t++;
            for (int i = 0; i < n; i++) line[x++] = c;
        } else {
            for (int i = 0; i < n; i++) line[x++] = *t++;
        }
        if (n == 0) break;                              /* corrupt data: stop */
    }
}

/* a over b, alpha 0..255, per RGB565 channel */
static uint16_t blend(uint16_t a, uint16_t b, uint16_t alpha) {
    uint32_t ia = 255 - alpha;
    uint32_t r = (((a >> 11) & 0x1F) * alpha + ((b >> 11) & 0x1F) * ia + 127) / 255;
    uint32_t g = (((a >> 5) & 0x3F) * alpha + ((b >> 5) & 0x3F) * ia + 127) / 255;
    uint32_t bl = ((a & 0x1F) * alpha + (b & 0x1F) * ia + 127) / 255;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}

static void overlay_row(const layer_t *l, int y) {
    if (y < l->y || y >= l->y + l->h) return;
    const uint16_t *t = l->data + l->rows[y - l->y];
    int x = l->x;
    int x1 = l->x + l->w;
    while (x < x1) {
        uint16_t h = *t++;
        int kind = h >> 14;
        int n = h & 0x3FFF;
        if (n == 0 || n > x1 - x) break;                /* corrupt data: stop */
        if (kind == 1) {
            for (int i = 0; i < n; i++) line[x++] = *t++;
        } else if (kind == 2) {
            for (int i = 0; i < n; i++, t += 2, x++) line[x] = blend(t[0], line[x], t[1]);
        } else {
            x += n;
        }
    }
}

static void draw_rows(int16_t x0, int16_t y0, baby_state_t state, baby_probe_t probe,
                      int bx, int by, int bw, int bh) {
    if ((unsigned)state >= sizeof(PICTURES) / sizeof(PICTURES[0])) state = BABY_NONE;
    const picture_t *p = &PICTURES[state];
    const layer_t *l = probe == BABY_PROBE_OK    ? &PROBE_OK
                     : probe == BABY_PROBE_ALARM ? &PROBE_ALARM : 0;
    /* the text: CHECK SENSOR with the alarm probe; WARMING UP for the
     * warming baby with the sensor on; never both */
    const layer_t *t = probe == BABY_PROBE_ALARM ? &CHECK_SENSOR
                     : (probe == BABY_PROBE_OK && state == BABY_WARMING) ? &WARMING_UP : 0;
    for (int y = by; y < by + bh; y++) {
        decode_row(p, y);
        if (l) overlay_row(l, y);
        if (t) overlay_row(t, y);
        st7796_draw_bitmap(x0 + bx, y0 + y, bw, 1, line + bx);
    }
}

void baby_draw(int16_t x0, int16_t y0, baby_state_t state, baby_probe_t probe) {
    draw_rows(x0, y0, state, probe, 0, 0, BABY_PIC_W, BABY_PIC_H);
}

void baby_draw_probe(int16_t x0, int16_t y0, baby_state_t state, baby_probe_t probe) {
    draw_rows(x0, y0, state, probe, PROBE_BOX_X, PROBE_BOX_Y,
              PROBE_BOX_X1 - PROBE_BOX_X, PROBE_BOX_Y1 - PROBE_BOX_Y);
    draw_rows(x0, y0, state, probe, TEXT_BOX_X, TEXT_BOX_Y,
              TEXT_BOX_X1 - TEXT_BOX_X, TEXT_BOX_Y1 - TEXT_BOX_Y);
}

void baby_probe_box(int16_t *x, int16_t *y, int16_t *w, int16_t *h) {
    *x = PROBE_BOX_X;
    *y = PROBE_BOX_Y;
    *w = PROBE_BOX_X1 - PROBE_BOX_X;
    *h = PROBE_BOX_Y1 - PROBE_BOX_Y;
}

void baby_text_box(int16_t *x, int16_t *y, int16_t *w, int16_t *h) {
    *x = TEXT_BOX_X;
    *y = TEXT_BOX_Y;
    *w = TEXT_BOX_X1 - TEXT_BOX_X;
    *h = TEXT_BOX_Y1 - TEXT_BOX_Y;
}
