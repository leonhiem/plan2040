/**
 * prog/more.cpp — more [file]: a text a screen at a time (2026-12-21)
 *
 *   % man vi | more
 *   % more /n/pc/files/notes
 *
 *   Space   the next page          b   the page before
 *   Enter   one line               q   stop
 *
 * After Daniel Halbert's more (Berkeley, 1978). For the 4" TFT, where
 * what scrolled off the top is gone, but as useful in a terminal window.
 * A text that fits on the screen is just printed. Piped text is at most
 * 4 KB (a pipe's size); a file can be any length: 4 KB of it are in
 * memory, read again as needed.
 *
 * Only as the last one on a line typed at the prompt is there someone to
 * press a key: elsewhere (a script, cron, another board, `more | wc`) it
 * passes the text on, as cat does and as Unix's more.
 *
 * The console as vi's: shell_take_console(), the size asked of the
 * terminal (the smaller one if two answer).
 */
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include <cstdio>
#include <cstring>

#define BUF 4096
#define PATHLEN 64
#define BACK 64                     // pages b can go back
#define WAIT_TICKS 4                // ~120 ms for the terminal to say its size

static char buf[BUF];               // the text from base on, n bytes of it
static int base, n;
static char path[PATHLEN];          // where the rest is; "": buf has all of it
static bool failed;                 // a read went wrong: errstr says why
static int top, next;               // the page shown: its first character, the one after its last

static int rows, cols;
static bool sized;
static int ticks;                   // since the size was asked; -1: showing
static int esc, par[2], npar;       // the size answer, ESC [ rows ; cols R; arrow keys are skipped
static int before[BACK], nbefore;   // the tops of the pages before it

// The character at p, or -1 past the end.
static int at(int p)
{
    if (p >= base && p < base + n) return (unsigned char)buf[p - base];
    if (!path[0] || failed) return -1;
    if (p == base + n && n > 0 && n < BUF) return -1;   // the file's end is in the buffer
    int from = p >= top && p - top < BUF - 1024 ? top : p;   // the page shown stays in memory if it can
    int fd = fs_open(path), k = -1, got = 0;
    if (fd >= 0) {
        while (got < BUF && (k = fs_pread(fd, buf + got, BUF - got, from + got)) > 0) got += k;
        fs_close(fd);
    }
    if (k < 0) { failed = true; n = 0; return -1; }
    base = from;
    n = got;
    return p < base + n ? (unsigned char)buf[p - base] : -1;
}

// One row of the screen from p on, printed if show; returns where the next
// one starts. A line longer than the screen goes on in the next row.
static int row(int p, bool show)
{
    int c, w = 0;
    while ((c = at(p)) >= 0 && c != '\n') {
        int k = c == '\t' ? 8 - w % 8 : (c & 0xc0) == 0x80 || c == '\r' ? 0 : 1;   // UTF-8: the first byte counts
        if (w + k > cols) {
            if (c == '\t') p++;
            if (show) printf("\r\n");
            return p;
        }
        w += k;
        p++;
        if (!show) continue;
        if (c == '\t') while (k--) putchar(' ');
        else if (c == 127 || (c < ' ' && c != '\r')) putchar('.');   // an ESC would upset the screen
        else if (c != '\r') putchar(c);
    }
    if (show && !failed) printf("\r\n");
    return c == '\n' ? p + 1 : p;
}

// k rows more on the screen; false: that was the end.
static bool rows_more(int k)
{
    printf("\r\033[K");
    while (k-- > 0 && at(next) >= 0) next = row(next, true);
    if (at(next) >= 0) {
        printf(cols < 60 ? "--more--" : "--more--  (Space: page, Enter: line, b: back, q: quit)");
        fflush(stdout);
        return true;
    }
    if (failed) printf("\r\nmore: %s\r\n", errstr());
    return false;
}

static bool more_key(int c)
{
    if (c < 0) {
        if (ticks < 0 || ++ticks < WAIT_TICKS) return true;
        ticks = -1;
        return rows_more(rows - 1);
    }
    if (esc == 1) { esc = c == '[' || c == 'O' ? 2 : 0; par[0] = par[1] = npar = 0; return true; }
    if (esc == 2) {
        if (c >= '0' && c <= '9') { if (npar < 2 && par[npar] < 1000) par[npar] = par[npar] * 10 + c - '0'; }
        else if (c == ';') npar++;
        else if (c >= 0x40) {
            esc = 0;
            if (c == 'R' && npar == 1 && par[0] >= 3 && ticks >= 0) {
                if (!sized || par[0] < rows) rows = par[0];
                if (!sized || par[1] < cols) cols = par[1];
                sized = true;
            }
        }
        return true;
    }
    if (c == 27) { esc = 1; return true; }
    if (c == 'q' || c == 'Q' || c == 3 || c == 4) { printf("\r\033[K"); return false; }
    if (ticks >= 0) return true;                    // nothing shown yet
    if (c == ' ') {
        if (nbefore == BACK) memmove(before, before + 1, --nbefore * sizeof(before[0]));
        before[nbefore++] = top;
        top = next;
        return rows_more(rows - 1);
    }
    if (c == '\r' || c == '\n') {
        top = row(top, false);
        return rows_more(1);
    }
    if (c == 'b') {
        while (nbefore > 0 && before[nbefore - 1] >= top) nbefore--;
        if (nbefore == 0 && top == 0) return true;  // the first page already
        top = nbefore > 0 ? before[--nbefore] : 0;
        next = top;
        printf("\033[H\033[2J");
        return rows_more(rows - 1);
    }
    return true;
}

static int more_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    if (argc > 1 || (argc == 0 && inlen <= 0)) return argc ? prog_usage("more") : 0;
    if (argc == 1 && strlen(argv[0]) >= sizeof(path)) { werrstr("'%s': name too long", argv[0]); return -1; }
    if (!shell_take_console(more_key)) {            // no one at the keys: as cat
        if (argc == 0) {
            int k = inlen < outlen ? inlen : outlen;
            memcpy(out, in, k);
            return k;
        }
        int fd = fs_open(argv[0]);
        if (fd < 0) return -1;
        int k = fs_read(fd, out, outlen);
        fs_close(fd);
        return k;
    }
    failed = false;
    base = n = top = 0;
    path[0] = '\0';
    if (argc == 1) strcpy(path, argv[0]);
    else { n = inlen < BUF ? inlen : BUF; memcpy(buf, in, n); }
    if (argc == 1 && at(0) < 0) {                   // empty, or not to be read: say so at once
        shell_take_console(0);
        return failed ? -1 : 0;
    }
    rows = 24; cols = 80;                           // until the terminal says
    sized = false;
    ticks = esc = next = nbefore = 0;
    printf("\0337\033[999;999H\033[6n\0338");
    fflush(stdout);
    return 0;
}

static const program_t prog_more = {"more", more_run, "more [file]\na text a screen at a time: man vi | more; more /n/pc/files/notes\nSpace: the next page, Enter: one line, b: a page back, q: stop"};

void prog_more_register(void)
{
    prog_register(&prog_more);
}
