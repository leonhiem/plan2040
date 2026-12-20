/**
 * dev/screen.cpp — the 4" TFT as a terminal, 80 x 32; /dev/screen
 *
 * Everything the console prints (the prompt, what's typed, vi) also shows
 * here, next to the USB terminal: this is a second output of the SDK's
 * stdio, so no program knows about it. Black on white.
 *
 *   echo dark > /dev/screen/ctl    white on black; light: back again
 *   echo off > /dev/screen/ctl     the backlight; on
 *   echo fast > /dev/screen/ctl    the panel's SPI at 62.5 MHz; slow: 31.25
 *   cat /dev/screen/ctl            these, and the longest redraw since the last look
 *   echo hello > /dev/screen       text on the TFT only
 *
 * For the cyberdeck (2026-12-21, TODO.md 18; plan2040_ideas IDEAS.md 10).
 *
 * Printing only changes the text in memory (cell[]); the "screen" task
 * compares it with what the panel shows and draws the difference, at most
 * ~8 ms at a time, so typing never waits for the screen (Leon's rule 1).
 * Lines that come and go between two looks are never drawn: a long text
 * costs one redraw, not one per line.
 *
 * The terminal codes are the few that plan2040's programs send, a part of
 * the VT100's: CR LF BS TAB, ESC 7 and 8, and ESC [ with H J K A B C D
 * ?25h ?25l 6n. Others are skipped. UTF-8's Western letters have glyphs;
 * curly quotes and dashes become plain ones, the rest '?'.
 *
 * The panel's driver is the babywarmer's, as it is, with its pins (GPIO
 * 20-25, free on cpu_rp2040).
 */
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include "kernel/task.h"
#include "dev/font6x10.h"
#include "pico/stdlib.h"
#include "pico/stdio/driver.h"
#include <cstdio>
#include <cstring>
#include "apps/babywarmer/tft/st7796/st7796.c"   // no build rule for it here yet

#define COLS 80
#define ROWS 32
#define FW 6
#define FH 10
#define DRAW_US 8000                // a turn of the task draws at most about this long

typedef unsigned char uchar;

// ---- the terminal: text in memory ----------------------------------------

static uchar cell[ROWS][COLS];      // ASCII and Latin-1, never below ' '
static int cr, cc;                  // the cursor; cc == COLS: the line is full, the next character wraps
static int sr, sc;                  // saved by ESC 7
static bool cursor_on = true;
static int esc;                     // 0; 1 after ESC; 2 in ESC [ ...
static int par[2], npar;
static bool priv;                   // ESC [ ?
static int utf, utf_left;           // a UTF-8 character under way
static char answer[16];             // to ESC [ 6n, read as if typed
static int answer_at;

static void newline(void)
{
    if (cr < ROWS - 1) { cr++; return; }
    memmove(cell[0], cell[1], (ROWS - 1) * COLS);
    memset(cell[ROWS - 1], ' ', COLS);
}

static void put(int c)
{
    if (cc >= COLS) { cc = 0; newline(); }
    cell[cr][cc++] = (uchar)c;
}

static int plain(int u)             // a Unicode character: as one the font has
{
    if (u >= 160 && u <= 255) return u;
    if (u == 0x2018 || u == 0x2019) return '\'';
    if (u == 0x201c || u == 0x201d || u == 0x201e) return '"';
    if (u >= 0x2010 && u <= 0x2015) return '-';
    return '?';
}

static int clamp(int v, int max) { return v < 0 ? 0 : v > max ? max : v; }

static void csi(char c)             // ESC [ par ; par c
{
    int n = par[0] ? par[0] : 1;
    int col = clamp(cc, COLS - 1);
    switch (c) {
    case 'A': cr = clamp(cr - n, ROWS - 1); break;
    case 'B': cr = clamp(cr + n, ROWS - 1); break;
    case 'C': cc = clamp(col + n, COLS - 1); break;
    case 'D': cc = clamp(col - n, COLS - 1); break;
    case 'H': case 'f':
        cr = clamp(par[0] - 1, ROWS - 1);
        cc = clamp(par[1] - 1, COLS - 1);
        break;
    case 'K':
        if (par[0] == 0) memset(&cell[cr][col], ' ', COLS - col);
        else if (par[0] == 1) memset(cell[cr], ' ', col + 1);
        else memset(cell[cr], ' ', COLS);
        break;
    case 'J':                       // all of it lies in one piece
        if (par[0] == 0) memset(&cell[cr][col], ' ', (ROWS - cr) * COLS - col);
        else if (par[0] == 1) memset(cell[0], ' ', cr * COLS + col + 1);
        else memset(cell, ' ', sizeof(cell));
        break;
    case 'h': if (priv && par[0] == 25) cursor_on = true; break;
    case 'l': if (priv && par[0] == 25) cursor_on = false; break;
    case 'n':
        if (par[0] == 6) {
            snprintf(answer, sizeof(answer), "\033[%d;%dR", cr + 1, col + 1);
            answer_at = 0;
        }
        break;
    }
}

static void term(uchar c)
{
    if (esc == 1) {
        esc = 0;
        if (c == '[') { esc = 2; par[0] = par[1] = npar = 0; priv = false; }
        else if (c == '7') { sr = cr; sc = cc; }
        else if (c == '8') { cr = sr; cc = sc; }
        return;
    }
    if (esc == 2 && c >= ' ') {
        if (c >= '0' && c <= '9') { if (npar < 2 && par[npar] < 1000) par[npar] = par[npar] * 10 + c - '0'; }
        else if (c == ';') npar++;
        else if (c == '?') priv = true;
        else if (c >= 0x40) { esc = 0; csi(c); }
        return;
    }
    if (c >= 0x80) {                // UTF-8
        if (c < 0xc0) {
            if (utf_left > 0) { utf = utf << 6 | (c & 0x3f); if (--utf_left == 0) put(plain(utf)); }
        } else if (c < 0xe0) { utf = c & 0x1f; utf_left = 1; }
        else if (c < 0xf0) { utf = c & 0x0f; utf_left = 2; }
        else { utf = c & 0x07; utf_left = 3; }
        return;
    }
    utf_left = 0;
    switch (c) {
    case 27: esc = 1; break;
    case '\r': cc = 0; break;
    case '\n': cc = 0; newline(); break;
    case '\b': cc = clamp(cc, COLS - 1); if (cc > 0) cc--; break;
    case '\t': cc = clamp((cc + 8) & ~7, COLS - 1); break;
    default: if (c >= ' ' && c < 0x7f) put(c);
    }
}

// ---- the panel -------------------------------------------------------------

static uchar shown[ROWS][COLS];     // what the panel has; 0: to be drawn anyhow
static int curs = -1;               // where the cursor is drawn: row * COLS + column, -1 not
static bool light = true;           // black on white reads better (Leon, 2026-12-21)
static bool lit = true, fast;
static int next_row;
static bool busy;                   // a redraw is under way since busy_from
static uint32_t busy_from, longest;

static void draw_span(int r, int c0, int c1)
{
    static uint8_t px[COLS * FW * 2];
    st7796_set_addr_window(c0 * FW, r * FH, (c1 + 1) * FW - 1, (r + 1) * FH - 1);
    for (int y = 0; y < FH; y++) {
        uint8_t *p = px;
        for (int c = c0; c <= c1; c++) {
            int g = cell[r][c] - ' ';
            if (g > 94) g -= 33;    // Latin-1 starts at 160, right after the ASCII ones here
            unsigned bits = font6x10[g][y];
            if ((r * COLS + c == curs) == light) bits = ~bits;   // a 1: black
            for (int x = 0; x < FW; x++, bits <<= 1) {
                uint8_t v = bits & 0x80 ? 0x00 : 0xff;
                *p++ = v;
                *p++ = v;
            }
        }
        st7796_write_data_buf(px, p - px);
    }
    memcpy(&shown[r][c0], &cell[r][c0], c1 - c0 + 1);
}

static void screen_task(void)
{
    int now = cursor_on ? cr * COLS + clamp(cc, COLS - 1) : -1;
    if (now != curs) {
        if (curs >= 0) shown[curs / COLS][curs % COLS] = 0;
        if (now >= 0) shown[now / COLS][now % COLS] = 0;
        curs = now;
    }
    uint32_t from = time_us_32();
    for (int i = 0; i < ROWS; i++) {
        int r = next_row;
        if (memcmp(cell[r], shown[r], COLS)) {
            if (!busy) { busy = true; busy_from = from; }
            if (time_us_32() - from > DRAW_US) return;   // the rest in the next turn
            int a = 0, b = COLS - 1;
            while (cell[r][a] == shown[r][a]) a++;
            while (cell[r][b] == shown[r][b]) b--;
            draw_span(r, a, b);
        }
        next_row = (next_row + 1) % ROWS;
    }
    if (busy) {
        uint32_t t = time_us_32() - busy_from;
        if (t > longest) longest = t;
        busy = false;
    }
}

// ---- stdio, /dev -------------------------------------------------------------

static void out_chars(const char *buf, int len) { while (len-- > 0) term((uchar)*buf++); }

static int in_chars(char *buf, int len)
{
    int n = 0;
    while (n < len && answer[answer_at]) buf[n++] = answer[answer_at++];
    return n ? n : PICO_ERROR_NO_DATA;
}

static stdio_driver_t drv;          // filled in below: its fields differ with the SDK's options

static int screen_write(const char *buf, int len) { out_chars(buf, len); return len; }

static int ctl_read(char *buf, int len)
{
    int n = snprintf(buf, len, "%s %s %s, longest redraw %lu ms\n", light ? "light" : "dark", lit ? "on" : "off",
                     fast ? "fast" : "slow", (unsigned long)((longest + 500) / 1000));
    longest = 0;
    return n;
}

static int ctl_write(const char *buf, int len)
{
    char w[8];
    int n = len;
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == ' ')) n--;
    snprintf(w, sizeof(w), "%.*s", n, buf);
    if (!strcmp(w, "light") || !strcmp(w, "dark")) { light = w[0] == 'l'; memset(shown, 0, sizeof(shown)); }
    else if (!strcmp(w, "on") || !strcmp(w, "off")) { lit = w[1] == 'n'; st7796_backlight(lit); }
    else if (!strcmp(w, "fast") || !strcmp(w, "slow")) {
        fast = w[0] == 'f';
        spi_set_baudrate(ST7796_SPI_PORT, fast ? 62500000 : ST7796_SPI_BAUD);
        memset(shown, 0, sizeof(shown));
    } else { werrstr("/dev/screen/ctl: light, dark, on, off, fast or slow"); return -1; }
    return len;
}

static const device_t dev_screen = {"/dev/screen", 0, 0, 0, screen_write, 0,
    "write: text on the 4\" TFT only (80 x 32). What the console prints shows\nthere too. Colours, backlight, speed: /dev/screen/ctl"};
static const device_t dev_ctl = {"/dev/screen/ctl", 0, 0, ctl_read, ctl_write, 0,
    "write: light (black on white), dark; on, off (the backlight); fast, slow\n(the panel's SPI). read: these, and the longest redraw since the last read"};

void dev_screen_register(void)
{
    fs_register(&dev_screen);
    fs_register(&dev_ctl);
    memset(cell, ' ', sizeof(cell));
    st7796_init();
    while (next_row < ROWS) { draw_span(next_row, 0, COLS - 1); next_row++; }   // white before the light goes on
    next_row = 0;
    st7796_backlight(true);
    drv.out_chars = out_chars;
    drv.in_chars = in_chars;
    stdio_set_driver_enabled(&drv, true);
    task_register("screen", screen_task, 10);
}
