/*
 * heat_indicator.c - The heater-power colour scale (heat_indicator.h).
 */
#include "heat_indicator.h"
#include "gfx.h"

/* 6-stop palette across heater percent, per direction: grey (idle, same
 * grey as an "off" icon) -> light grey -> dark red -> red -> dark orange
 * -> orange (full power). Linearly interpolated between stops. */
typedef struct { uint8_t p, r, g, b; } heat_stop_t;

static const heat_stop_t STOPS[] = {
    {  0,  32,  32,  32 },
    { 20, 110, 110, 110 },
    { 40, 120,  20,  20 },
    { 60, 215,  35,  35 },
    { 80, 180,  90,  10 },
    {100, 255, 150,   0 },
};
#define N_STOPS (sizeof(STOPS) / sizeof(STOPS[0]))

uint16_t heat_color_for_percent(uint8_t percent) {
    if (percent > 100) percent = 100;
    for (int i = 0; i < (int)N_STOPS - 1; i++) {
        const heat_stop_t *a = &STOPS[i];
        const heat_stop_t *b = &STOPS[i + 1];
        if (percent >= a->p && percent <= b->p) {
            int span = b->p - a->p;
            int t = span ? (percent - a->p) : 0;
            int r = a->r + (b->r - a->r) * t / span;
            int g = a->g + (b->g - a->g) * t / span;
            int bl = a->b + (b->b - a->b) * t / span;
            return RGB565(r, g, bl);
        }
    }
    return RGB565(STOPS[N_STOPS - 1].r, STOPS[N_STOPS - 1].g, STOPS[N_STOPS - 1].b);
}
