/**
 * prog/vi.cpp — vi <file>: a small screen editor (2026-12-12, TODO.md 13)
 *
 *   % vi /fram/boot
 *
 * After Bill Joy's vi (Berkeley, 1976), kept very small on purpose (Leon:
 * "a very minimal simple vi first"). Plan 9 itself went another way, with
 * sam and acme; vi is what fingers know.
 *
 *   h j k l, the arrows   move
 *   i a o                 type: before the cursor, after it, on a new line
 *   ESC                   stop typing (Backspace and Enter work while typing)
 *   x                     delete the character under the cursor
 *   dd                    delete the line
 *   :w [file] :q :q! :wq  write, quit, quit without writing, both
 *   Ctrl-L, Ctrl-R        draw the whole screen again
 *
 * The file is in one static buffer of VIBUF bytes (16 KB), a gap buffer:
 * the text before the cursor at the start, the text after it at the end,
 * the free space (the gap) between, so typing is a byte stored, not a
 * move of the rest. No heap.
 *
 * The console: vi takes it from the shell (shell_take_console(), from the
 * prompt only) and gets every key typed, then a -1 once a tick when the
 * keys are in: it draws then, once, so typing (or pasting) never lags
 * (Leon's rule 1). The other tasks run on meanwhile: vi only has the
 * shell's turn. The screen is drawn with VT100 codes; its size is asked
 * of the terminal at the start (the cursor sent to the far corner, then
 * "where is it?": minicom and tio answer), 80 x 24 if nothing answers.
 *
 * Writing: the whole text at once, so a /fram file (at most 1 KB) is
 * replaced whole or not at all; to a mount (/n/pc) in pieces of 4 KB, as
 * 9P takes them.
 */
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include <cstdio>
#include <cstring>

#ifndef VIBUF
#define VIBUF 16384
#endif
#define PIECE 4096          // the most a mount (9P) takes in one write
#define PATHLEN 64

static char buf[VIBUF];
static int gs, ge;          // the gap: [gs, ge); the cursor is at gs
static char path[PATHLEN];
static bool changed;
static enum { NORMAL, INSERT, COLON } mode;
static char cmd[PATHLEN + 8];   // what's typed after ':'
static int cmdlen;
static char msg[120];       // the status line's message, until the next key
static int rows = 24, cols = 80;
static int top;             // the first line shown
static int want;            // the column j and k aim for
static bool pending_d;      // 'd' typed, waiting for the second
static int esc;             // 0, 1 ESC seen, 2 ESC [ (or ESC O) seen
static int esc_ticks;       // ticks since a lone ESC: ESC alone after 2
static int par[2], npar;    // ESC [ 24 ; 80 R: the numbers
static bool asked;          // the terminal asked for its size
static bool sized;          // ...and it answered
static bool dirty;          // the screen needs drawing

// ---- the text --------------------------------------------------------------

static int len(void) { return VIBUF - (ge - gs); }
static char at(int i) { return i < gs ? buf[i] : buf[i + ge - gs]; }

static void go(int p)       // the cursor (the gap) to p
{
    while (gs > p) buf[--ge] = buf[--gs];
    while (gs < p) buf[gs++] = buf[ge++];
}

static int bol(int p) { while (p > 0 && at(p - 1) != '\n') p--; return p; }
static int eol(int p) { int n = len(); while (p < n && at(p) != '\n') p++; return p; }

static int col_of(int p)    // the screen column of p in its line (tabs every 8)
{
    int c = 0;
    for (int i = bol(p); i < p; i++) c = at(i) == '\t' ? (c / 8 + 1) * 8 : c + 1;
    return c;
}

static int at_col(int b, int c)   // the position in the line from b nearest column c
{
    int e = eol(b), x = 0, p = b;
    while (p < e) {
        int nx = at(p) == '\t' ? (x / 8 + 1) * 8 : x + 1;
        if (nx > c) break;
        x = nx;
        p++;
    }
    return p;
}

// In NORMAL mode the cursor stands on a character, not after the last one.
static void settle(void)
{
    int b = bol(gs), e = eol(gs);
    if (mode == NORMAL && gs == e && e > b) go(e - 1);
}

static bool insert(char c)
{
    if (gs == ge) {
        snprintf(msg, sizeof(msg), "the buffer is full (%d KB): not typed", VIBUF / 1024);
        return false;
    }
    buf[gs++] = c;
    changed = true;
    return true;
}

static int lines(void)
{
    int n = len(), k = 0;
    for (int i = 0; i < n; i++) if (at(i) == '\n') k++;
    return k + (n > 0 && at(n - 1) != '\n');
}

// ---- the file --------------------------------------------------------------

static bool load(const char *p)
{
    gs = 0; ge = VIBUF;
    int fd = fs_open(p);
    if (fd < 0) {
        if (strstr(errstr(), "no such file") || strstr(errstr(), "does not exist")) {
            snprintf(msg, sizeof(msg), "\"%s\" new file", p);
            return true;
        }
        return false;              // there, but can't be read (the PC not answering): say so, don't edit
    }
    int n = 0, k;
    while ((k = fs_pread(fd, buf + n, VIBUF - n, n)) > 0 && n + k < VIBUF) n += k;
    if (k > 0) {                   // filled up: is there more?
        char one;
        n += k;
        if (fs_pread(fd, &one, 1, n) > 0) {
            fs_close(fd);
            werrstr("%s: over %d KB, more than vi holds", p, VIBUF / 1024);
            return false;
        }
    }
    fs_close(fd);
    if (k < 0) return false;
    memmove(buf + VIBUF - n, buf, n);   // the text after the cursor: at the end
    ge = VIBUF - n;
    snprintf(msg, sizeof(msg), "\"%s\" %d lines, %d bytes", p, lines(), n);
    return true;
}

static bool save(const char *p)
{
    int cur = gs, n = len();
    go(n);                         // the whole text in one piece: buf[0, n)
    // Every line ends with a newline, the last one too, as vi always did
    // (board test 2026-12-12: a last line without one, and `cat >>` glued
    // the next line onto it: "12-25 Christmas2026-12-12 23:02 test").
    if (n > 0 && buf[n - 1] != '\n' && gs < ge) { buf[gs++] = '\n'; n++; }
    int fd = fs_open(p, FS_CREATE);
    int done = 0;
    if (fd >= 0) {
        do {                       // the first write replaces, the next ones add
            int k = n - done < PIECE ? n - done : PIECE;
            if (fs_write(fd, buf + done, k) != k) break;
            done += k;
        } while (done < n);
        fs_close(fd);
    }
    go(cur);
    if (fd < 0 || done < n) {
        if (done > 0) snprintf(msg, sizeof(msg), "\"%s\": only %d of %d bytes written: %s", p, done, n, errstr());
        else snprintf(msg, sizeof(msg), "\"%s\" not written: %s", p, errstr());
        return false;
    }
    changed = false;
    snprintf(msg, sizeof(msg), "\"%s\" written, %d lines, %d bytes", p, lines(), n);
    return true;
}

// ---- the screen ------------------------------------------------------------

static char ob[512];
static int on;
// fflush: the C library holds stdout until a newline, and a screen drawn
// with cursor moves has none (board test 2026-12-12: the screen came only
// after a few Enters, the cursor stayed hidden, the rest landed after :q).
static void flush(void) { fwrite(ob, 1, on, stdout); fflush(stdout); on = 0; }
static void put(char c) { if (on == sizeof(ob)) flush(); ob[on++] = c; }
static void puts_(const char *s) { while (*s) put(*s++); }
static void at_rc(int r, int c)    // move to row r, column c (from 0)
{
    char t[16];
    snprintf(t, sizeof(t), "\033[%d;%dH", r + 1, c + 1);
    puts_(t);
}

// Lay the text out from `top` (show: also draw it). True if the cursor is
// on the screen; *cr, *cc where.
static bool layout(bool show, int *cr, int *cc)
{
    int n = len(), r = 0, p = top;
    bool found = false;
    while (r < rows - 1) {
        if (p > n || (p == n && p > 0 && at(p - 1) == '\n' && gs != n)) break;   // past the last line
        if (show) at_rc(r, 0);
        int c = 0, e = eol(p);
        for (int i = p; ; i++) {
            if (i >= e) {
                if (i == gs && !found) { *cr = r; *cc = c < cols ? c : cols - 1; found = true; }
                break;
            }
            char ch = at(i);
            int w = ch == '\t' ? 8 - c % 8 : 1;
            if (c + w > cols && c > 0) {                     // wrap
                if (show) puts_("\033[K");
                if (++r >= rows - 1) return found;
                if (show) at_rc(r, 0);
                c = 0;
            }
            if (i == gs && !found) { *cr = r; *cc = c; found = true; }
            if (show) {
                if (ch == '\t') for (int k = 0; k < w; k++) put(' ');
                else put(ch >= 0x20 && ch < 0x7f ? ch : '?');
            }
            c += w;
        }
        if (show) puts_("\033[K");
        r++;
        if (e >= n) { p = n + 1; continue; }
        p = e + 1;
    }
    if (show)
        for (; r < rows - 1; r++) { at_rc(r, 0); puts_("~\033[K"); }
    return found;
}

static void draw(void)
{
    int cr = 0, cc = 0;
    if (gs < top) top = bol(gs);
    while (!layout(false, &cr, &cc) && top < bol(gs)) top = eol(top) + 1;   // scroll down to the cursor
    if (!layout(false, &cr, &cc)) { cr = rows - 2; cc = cols - 1; }      // in a line longer than the screen
    puts_("\033[?25l");            // the cursor hidden while drawing
    layout(true, &cr, &cc);
    at_rc(rows - 1, 0);
    char st[160];
    if (mode == COLON) snprintf(st, sizeof(st), ":%.*s", cmdlen, cmd);
    else if (msg[0]) snprintf(st, sizeof(st), "%s", msg);
    else {
        int ln = 1;
        for (int i = 0; i < gs; i++) if (at(i) == '\n') ln++;
        snprintf(st, sizeof(st), "%s\"%s\"%s line %d of %d", mode == INSERT ? "-- INSERT -- " : "", path,
                 changed ? " [changed]" : "", ln, lines() > ln ? lines() : ln);
    }
    st[cols - 1 < (int)sizeof(st) - 1 ? cols - 1 : (int)sizeof(st) - 1] = '\0';
    puts_(st);
    puts_("\033[K");
    if (mode == COLON) at_rc(rows - 1, cmdlen + 1);
    else at_rc(cr, cc);
    puts_("\033[?25h");
    flush();
    dirty = false;
}

// ---- the keys --------------------------------------------------------------

static bool quit(void)              // the screen cleared, the shell's again
{
    puts_("\033[H\033[2J");
    flush();
    return false;
}

static bool colon(void)             // a line typed after ':'; false: vi ends
{
    cmd[cmdlen] = '\0';
    char *a = cmd;
    while (*a == ' ') a++;
    char *arg = strchr(a, ' ');
    if (arg) { *arg++ = '\0'; while (*arg == ' ') arg++; if (!*arg) arg = 0; }
    if (!strcmp(a, "w") || !strcmp(a, "wq") || !strcmp(a, "x")) {
        if (arg) {
            if (strlen(arg) >= sizeof(path)) { snprintf(msg, sizeof(msg), "%.40s...: name too long", arg); return true; }
            strcpy(path, arg);
        }
        if (!strcmp(a, "x") && !changed) return quit();
        if (!save(path)) return true;
        return a[1] || a[0] == 'x' ? quit() : true;
    }
    if (!strcmp(a, "q")) {
        if (!changed) return quit();
        snprintf(msg, sizeof(msg), "changed: :wq writes and quits, :q! quits without");
        return true;
    }
    if (!strcmp(a, "q!")) return quit();
    if (*a) snprintf(msg, sizeof(msg), ":%.20s: not in this small vi (:w :q :q! :wq)", a);
    return true;
}

static void move(int c)             // h j k l and the arrows
{
    int b = bol(gs), e = eol(gs);
    if (c == 'h') { if (gs > b) go(gs - 1); want = col_of(gs); }
    else if (c == 'l') { if (gs + 1 < e || (mode == INSERT && gs < e)) go(gs + 1); want = col_of(gs); }
    else if (c == 'j') { if (e < len()) go(at_col(e + 1, want)); }
    else if (c == 'k') { if (b > 0) go(at_col(bol(b - 1), want)); }
    settle();
}

static bool normal(int c)
{
    if (pending_d) {
        pending_d = false;
        if (c == 'd') {                // dd: the line, with its newline
            int b = bol(gs), e = eol(gs), n = len();
            if (n == 0) return true;
            if (e < n) e++;
            else if (b > 0) b--;       // the last line: the newline before it
            go(b);
            ge += e - b;
            changed = true;
            if (gs > 0 && gs == len()) go(bol(gs - (at(gs - 1) == '\n')));
            go(bol(gs));
            want = 0;
            settle();
            return true;
        }
    }
    switch (c) {
    case 'h': case 'j': case 'k': case 'l': move(c); break;
    case 'i': mode = INSERT; break;
    case 'a': if (gs < eol(gs)) go(gs + 1); mode = INSERT; break;
    case 'o': go(eol(gs)); if (insert('\n')) mode = INSERT; want = 0; break;
    case 'x': if (gs < eol(gs)) { ge++; changed = true; settle(); want = col_of(gs); } break;
    case 'd': pending_d = true; break;
    case ':': mode = COLON; cmdlen = 0; break;
    case 12: case 18:                  // Ctrl-L, Ctrl-R: the whole screen again (as Joy's vi)
        puts_("\033[H\033[2J");
        break;
    case 27: break;
    default:
        if (c >= 0x20 && c < 0x7f)
            snprintf(msg, sizeof(msg), "%c: not in this small vi (h j k l, i a o, x dd, :w :q)", c);
    }
    return true;
}

static bool typed(int c)            // one key, after the ESC sequences are sorted out
{
    msg[0] = '\0';
    dirty = true;
    if (mode == COLON) {
        if (c == '\r' || c == '\n') { mode = NORMAL; return colon(); }
        if (c == 27) mode = NORMAL;
        else if (c == 8 || c == 127) { if (cmdlen > 0) cmdlen--; else mode = NORMAL; }
        else if (c >= 0x20 && c < 0x7f && cmdlen < (int)sizeof(cmd) - 1) cmd[cmdlen++] = (char)c;
        return true;
    }
    if (mode == INSERT) {
        if (c == 27) { mode = NORMAL; if (gs > bol(gs)) go(gs - 1); want = col_of(gs); return true; }
        if (c == '\r' || c == '\n') insert('\n');
        else if (c == 8 || c == 127) { if (gs > 0) { gs--; changed = true; } }
        else if (c == '\t' || (c >= 0x20 && c < 0x7f)) insert((char)c);
        want = col_of(gs);
        return true;
    }
    return normal(c);
}

static bool vi_key(int c)
{
    if (c < 0) {                       // the keys of this tick are in
        if (!asked) {                  // the terminal's size: the cursor to the far corner, where is it?
            asked = true;
            puts_("\0337\033[999;999H\033[6n\0338");
            flush();
        }
        if (esc == 1 && ++esc_ticks >= 2) { esc = 0; if (!typed(27)) return false; }   // ESC alone
        if (dirty) draw();
        return true;
    }
    if (esc == 1) {
        if (c == '[' || c == 'O') { esc = 2; npar = 0; par[0] = par[1] = 0; return true; }
        esc = 0;
        if (!typed(27)) return false;  // ESC, then another key
    }
    if (esc == 2) {
        if (c >= '0' && c <= '9') { if (npar == 0) npar = 1; par[npar - 1] = par[npar - 1] * 10 + c - '0'; return true; }
        if (c == ';') { if (npar < 2) npar++; return true; }
        esc = 0;
        dirty = true;
        msg[0] = '\0';
        switch (c) {
        case 'A': move('k'); break;
        case 'B': move('j'); break;
        case 'C': move('l'); break;
        case 'D': move('h'); break;
        case 'R':                      // the size answer: ESC [ rows ; cols R
            // Two screens (USB and the TFT) both answer: what fits both.
            if (npar == 2 && par[0] >= 3 && par[1] >= 10) {
                if (!sized || par[0] < rows) rows = par[0];
                if (!sized || par[1] < cols) cols = par[1];
                sized = true;
            }
            break;
        case '~': if (par[0] == 3 && mode == NORMAL) return normal('x'); break;   // Delete
        }
        return true;
    }
    if (c == 27) { esc = 1; esc_ticks = 0; return true; }
    return typed(c);
}

static int vi_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    (void)in; (void)out; (void)outlen;
    if (argc != 1) return prog_usage("vi");
    if (inlen > 0) { werrstr("edits a file, not text piped in"); return -1; }
    if (argv[0][0] != '/') { werrstr("'%s': a whole path, as /fram/boot", argv[0]); return -1; }
    if (strlen(argv[0]) >= sizeof(path)) { werrstr("'%s': name too long", argv[0]); return -1; }
    char p[PATHLEN];
    strcpy(p, argv[0]);
    msg[0] = '\0';
    if (!load(p)) return -1;
    if (!shell_take_console(vi_key)) return -1;
    strcpy(path, p);
    changed = false;
    mode = NORMAL;
    top = want = 0;
    pending_d = false;
    esc = 0;
    asked = sized = false;
    rows = 24; cols = 80;          // until the terminal says
    dirty = true;
    on = 0;
    puts_("\033[H\033[2J");
    flush();
    return 0;
}

static const program_t prog_vi = {"vi", vi_run, "vi <file>\na small screen editor: h j k l (or the arrows) move; i a o type, ESC\nstops; x deletes a character, dd a line; :w writes, :q quits, :q!\nwithout writing, :wq both. At most 16 KB. man vi for more"};

void prog_vi_register(void)
{
    prog_register(&prog_vi);
}
