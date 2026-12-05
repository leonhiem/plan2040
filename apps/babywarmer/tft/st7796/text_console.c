/*
 * text_console.c - see text_console.h.
 */
#include "text_console.h"
#include "st7796.h"
#include "font_bitmaps.h"

#include <stddef.h>

_Static_assert(FONT_W * TEXT_COLS <= ST7796_WIDTH, "text grid too wide for screen");
_Static_assert(FONT_H * TEXT_ROWS <= ST7796_HEIGHT, "text grid too tall for screen");

/* the grid (21x16 cells of 12x20 = 252x320) is centred on the screen:
 * it fills the height exactly, with 114px left and right */
#define TEXT_X0 ((ST7796_WIDTH  - FONT_W * TEXT_COLS) / 2)
#define TEXT_Y0 ((ST7796_HEIGHT - FONT_H * TEXT_ROWS) / 2)

void text_console_clear(uint16_t bg) {
    st7796_fill_screen(bg);
}

void text_console_write_row(uint8_t row, const char *line, uint16_t bg) {
    (void)bg; /* glyph bitmaps are full-bleed (black bg baked in) */
    if (row >= TEXT_ROWS) return;

    int16_t y = TEXT_Y0 + row * FONT_H;
    int ended = 0; /* once the NUL is seen, pad the rest of the row with spaces */

    for (int col = 0; col < TEXT_COLS; col++) {
        char c = line ? line[col] : '\0';
        if (c == '\0') ended = 1;
        if (ended) c = ' ';

        uint8_t idx = (uint8_t)c;
        const uint16_t *glyph;
        if (idx >= FONT_FIRST_CHAR && idx < FONT_FIRST_CHAR + FONT_NUM_CHARS) {
            glyph = font_bitmaps[idx - FONT_FIRST_CHAR];
        } else {
            /* unsupported byte (control char, non-ASCII) - '?' rather
             * than indexing out of bounds into flash */
            glyph = font_bitmaps['?' - FONT_FIRST_CHAR];
        }
        st7796_draw_bitmap(TEXT_X0 + col * FONT_W, y, FONT_W, FONT_H, glyph);
    }
}
