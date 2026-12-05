/**
 * prog/calc.cpp — calc [word...]: a stack (RPN) calculator, step 1
 * (2026-12-05, plan2040_ideas IDEAS.md 8.3)
 *
 *   % calc 3 4 +          7         one line, no mode: the answer
 *   % calc 2 *            14        the stack is kept between calls
 *   % calc                          nothing more: show the stack
 *   2:  14
 *   1:  0.7
 *   % calc 2 sqrt > /fram/x         the answer is a plain number
 *   % cat /fram/x | calc 2 *        piped words come first
 *   % calc -i                       a session (the shell's calc> prompt)
 *
 * Reverse Polish, as the HP48 (Hewlett-Packard, 1990) and before it Unix's
 * dc, the desk calculator (Robert Morris and Lorinda Cherry, Bell Labs):
 * numbers go on the stack, a word takes its numbers off it and puts the
 * result back. "calc help" lists the words.
 *
 * The stack lives in /fram/calc, plain text, so it survives a power-off
 * and calc itself keeps nothing (a program, like every other):
 *
 *   angle deg
 *   stack 14=402c000000000000 0.7=3fe6666666666666     level n ... level 1
 *   x 3.14159265359=400921fb54442d18                     sto x
 *
 * Each number readable, then '=' and its 64 bits in hex: read back exact.
 * A number typed in by hand, without the '=' part, works too.
 *
 * A line is done as a whole or not at all: on a mistake the stack stays
 * as it was and the error says which word and why. Without /fram the
 * sums still work, for this one line, and say the stack isn't kept.
 *
 * double (IEEE 754, ~16 digits; the RP2040 in software, fast enough by
 * far), shown with 12 significant digits as the HP48 shows them. Not
 * with printf: the Pico SDK's own printf (pico_printf) gives at most 9
 * significant digits and keeps %g's trailing zeros (7.00000000000), so
 * calc writes its numbers itself, the same on the PC and the board. In
 * degrees, sin/cos/tan of a multiple of 90 are exact (cos 90 is 0, not
 * 6.12e-17).
 */
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <stdint.h>

#define FILE_PATH "/fram/calc"
#define DEPTH     16             // stack levels
#define NVARS     8              // sto names
#define NAME_LEN  12

typedef struct {
    double s[DEPTH];
    int n;                       // levels in use; s[n-1] is level 1
    bool rad;                    // angles in radians (default: degrees, as the HP48)
    char name[NVARS][NAME_LEN];
    double val[NVARS];
    int nvars;
} State;

static State st, saved;          // static: ~600 bytes, off the task's stack
static bool kept;                // the file could be read (or didn't exist yet)
static char buf[1024];           // /fram/calc's text, read or written (at most 1 KB a file)

static const double PI = 3.14159265358979323846;

// ---- numbers as text, without printf (see the top) ----

// 12 significant digits, as %.12g would: 7, 0.7, 1.41421356237,
// 5.55111512313e-17, 1.204428152e+24; -0 shown as 0.
static int num(char *out, int len, double v)
{
    char s[32];
    int n = 0;
    if (v != v) return snprintf(out, len, "nan");
    if (v < 0) { s[n++] = '-'; v = -v; }
    if (v == 0) return snprintf(out, len, "0");
    if (std::isinf(v)) return snprintf(out, len, "%sinf", n ? "-" : "");
    int e = (int)floor(log10(v));
    int k = 11 - e;                                // v * 10^k: 12 digits before the point
    double m = v;
    if (k > 300) { m *= 1e100; k -= 100; }         // tiny numbers: pow(10, k) would overflow
    m = k >= 0 ? m * pow(10, k) : m / pow(10, -k);
    uint64_t q = (uint64_t)(m + 0.5);
    if (q >= 1000000000000ULL) { q = (q + 5) / 10; e++; }   // 9.99999999999 rounded up
    else if (q < 100000000000ULL) { q *= 10; e--; }         // log10 just below a power of 10
    char d[12];
    for (int i = 11; i >= 0; i--) { d[i] = (char)('0' + q % 10); q /= 10; }
    int nd = 12;
    while (nd > 1 && d[nd - 1] == '0') nd--;      // no trailing zeros
    if (e >= -4 && e < 12) {                       // plain: 0.0001, 14, 0.7 (as %g)
        if (e < 0) {
            s[n++] = '0'; s[n++] = '.';
            for (int i = -1; i > e; i--) s[n++] = '0';
            for (int i = 0; i < nd; i++) s[n++] = d[i];
        } else {
            for (int i = 0; i <= e; i++) s[n++] = i < nd ? d[i] : '0';
            if (nd > e + 1) { s[n++] = '.'; for (int i = e + 1; i < nd; i++) s[n++] = d[i]; }
        }
        s[n] = '\0';
        return snprintf(out, len, "%s", s);
    }
    s[n++] = d[0];                                 // 1.204428152e+24
    if (nd > 1) { s[n++] = '.'; for (int i = 1; i < nd; i++) s[n++] = d[i]; }
    s[n] = '\0';
    return snprintf(out, len, "%se%c%02d", s, e < 0 ? '-' : '+', e < 0 ? -e : e);
}

// A number for an error text (one at a time).
static const char *str(double v)
{
    static char b[32];
    num(b, sizeof(b), v);
    return b;
}

// "1.41421356237=3ff6a09e667f3bcd" in the file: readable, then exact.
static int put(char *out, int len, double v)
{
    uint64_t b;
    memcpy(&b, &v, sizeof(b));
    int n = num(out, len, v);
    return n + snprintf(out + n, len - n, "=%08lx%08lx", (unsigned long)(b >> 32), (unsigned long)(b & 0xffffffffUL));
}

// The other way: the bits after '=' if they're there, else the number.
// *end: past it. False if it isn't a number.
static bool get(char *s, double *v, char **end)
{
    char *e;
    *v = strtod(s, &e);
    if (e == s) return false;
    if (*e == '=') {
        uint64_t b = 0;
        int k = 0;
        for (e++; k < 16; e++, k++) {
            char c = *e;
            int h = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
            if (h < 0) break;
            b = b << 4 | (uint64_t)h;
        }
        if (k == 16) memcpy(v, &b, sizeof(b));
    }
    *end = e;
    return true;
}

// ---- the file ----

static void load(void)
{
    memset(&st, 0, sizeof(st));
    kept = true;
    int fd = fs_open(FILE_PATH);
    if (fd < 0) {                                  // not there yet: fine, if /fram is
        int fr, total;
        kept = fs_df("/fram", &fr, &total) >= 0;
        return;
    }
    int len = fs_read(fd, buf, sizeof(buf) - 1);
    fs_close(fd);
    if (len < 0) { kept = false; return; }
    buf[len] = '\0';
    for (char *line = strtok(buf, "\n"); line; line = strtok(0, "\n")) {
        char key[NAME_LEN];
        int off = 0;
        if (sscanf(line, "%11s %n", key, &off) < 1) continue;
        char *rest = line + off;
        if (!strcmp(key, "angle")) st.rad = !strncmp(rest, "rad", 3);
        else if (!strcmp(key, "stack")) {
            char *e;
            while (st.n < DEPTH && get(rest, &st.s[st.n], &e)) { st.n++; rest = e; }
        } else if (st.nvars < NVARS) {
            char *e;
            memcpy(st.name[st.nvars], key, sizeof(key));
            if (get(rest, &st.val[st.nvars], &e)) st.nvars++;
        }
    }
}

// Writes the file; false (errstr says why) if it can't.
static bool save(void)
{
    int n = snprintf(buf, sizeof(buf), "angle %s\nstack", st.rad ? "rad" : "deg");
    for (int i = 0; i < st.n; i++) {
        buf[n++] = ' ';
        n += put(buf + n, sizeof(buf) - n, st.s[i]);
    }
    buf[n++] = '\n';
    for (int i = 0; i < st.nvars; i++) {
        n += snprintf(buf + n, sizeof(buf) - n, "%s ", st.name[i]);
        n += put(buf + n, sizeof(buf) - n, st.val[i]);
        buf[n++] = '\n';
    }
    int fd = fs_open(FILE_PATH, FS_CREATE);
    if (fd < 0) return false;
    int w = fs_write(fd, buf, n);
    fs_close(fd);
    return w == n;
}

// ---- showing the stack ----

// The last `levels` levels, "2:  14" ... "1:  0.7"; "(empty)" without any.
static int show(char *out, int len, int levels)
{
    if (st.n == 0) return snprintf(out, len, "(stack empty)\n");
    int n = 0, from = st.n > levels ? st.n - levels : 0;
    for (int i = from; i < st.n && n < len - 40; i++) {
        n += snprintf(out + n, len - n, "%d:  ", st.n - i);
        n += num(out + n, len - n, st.s[i]);
        out[n++] = '\n';
    }
    return n;
}

// ---- the words ----

static const char *word;         // the word being done, for the errors

static bool need(int k)
{
    if (st.n >= k) return true;
    werrstr("%s: needs %s, the stack has %d", word, k == 1 ? "a number" : k == 2 ? "two numbers" : "three numbers", st.n);
    return false;
}

static bool push(double v)
{
    if (st.n == DEPTH) { werrstr("%s: the stack is full (%d levels)", word, DEPTH); return false; }
    if (!std::isfinite(v)) { werrstr("%s: no result (too large, or not a number)", word); return false; }
    st.s[st.n++] = v;
    return true;
}

static double pop(void) { return st.s[--st.n]; }

// Angles in and out of the current mode.
static double to_rad(double a) { return st.rad ? a : a * PI / 180; }
static double from_rad(double a) { return st.rad ? a : a * 180 / PI; }

// sin/cos/tan in degrees, exact at multiples of 90 (q: quarter turns).
static bool quarter(double a, int *q)
{
    if (st.rad || fmod(a, 90) != 0 || fabs(a) > 1e15) return false;
    *q = (int)fmod(a / 90, 4);
    if (*q < 0) *q += 4;
    return true;
}

static bool two(char op)
{
    if (!need(2)) return false;
    double x = pop(), y = pop();
    switch (op) {
    case '+': return push(y + x);
    case '-': return push(y - x);
    case '*': return push(y * x);
    case '/':
        if (x == 0) { werrstr("/: division by zero"); return false; }
        return push(y / x);
    case '^':
        if (y < 0 && x != floor(x)) { werrstr("^: a negative number to a broken power"); return false; }
        if (y == 0 && x < 0) { werrstr("^: zero to a negative power"); return false; }
        return push(pow(y, x));
    case '%': return push(y * x / 100);
    }
    return false;
}

static bool lookup(const char *name, int *i)
{
    for (*i = 0; *i < st.nvars; (*i)++)
        if (!strcmp(st.name[*i], name)) return true;
    return false;
}

static bool valid_name(const char *s)
{
    if (!*s || strlen(s) >= NAME_LEN || !((*s >= 'a' && *s <= 'z'))) return false;
    for (; *s; s++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9'))) return false;
    return true;
}

// A number as people write it: 3, -3, .5, 1.5e3 ("-" alone is a word).
static bool number(const char *w, double *v)
{
    const char *p = w;
    if (*p == '-' || *p == '+') p++;
    if (!((*p >= '0' && *p <= '9') || (*p == '.' && p[1] >= '0' && p[1] <= '9'))) return false;
    char *e;
    *v = strtod(w, &e);
    return *e == '\0';
}

// calc help: one screen, under 80 columns. Not a printf format (no %%):
// the names in use are added after it.
static const char help[] =
    "calc: a stack calculator (RPN, as the HP48). The words are read from left\n"
    "to right: a number goes onto the stack; a word takes numbers off the stack\n"
    "and puts its result back. The stack is kept between calls, in /fram/calc.\n"
    "\n"
    "  calc 3 4 +          7       3, then 4, then + adds them\n"
    "  calc 2 *            14      the 7 was still on the stack\n"
    "  calc 37.5 36.8 -    0.7     the first number minus the last\n"
    "  calc 200 15 %       30      15 percent of 200\n"
    "  calc 2 sqrt         1.41421356237\n"
    "  calc 30 sin         0.5     angles in degrees (rad: radians, deg: back)\n"
    "  calc                        show the stack; level 1 is the top\n"
    "\n"
    "arithmetic  + - * /  ^ (power: 2 10 ^ is 1024)  % neg (sign)  inv (1/x)\n"
    "functions   sq sqrt  ln log exp pi  sin cos tan asin acos atan  deg rad\n"
    "the stack   dup (copy the top) swap (the top two) drop (the top)\n"
    "            over (copy the second) rot (the third to the top) clear (all)\n"
    "\n"
    "memory: 8 numbers, each under a name you choose (a letter, then letters\n"
    "or digits, at most 11). sto <name> takes the top number and keeps it,\n"
    "rcl <name> puts a copy back on the stack, purge <name> forgets it.\n"
    "  calc 9.81 sto g     keep 9.81 as g (the stack: without it)\n"
    "  calc rcl g 2 *      19.62\n"
    "\n"
    "calc -i: a session; lines as above, the stack shown after each one;\n"
    "an empty line copies the top (dup); q or Ctrl-D: back to the prompt.\n";

// One word; false with errstr set on a mistake. arg: the word after it;
// *used: it was used too (sto/rcl's name).
static bool step(char *w, const char *arg, bool *used)
{
    for (char *p = w; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 'a' - 'A';
    word = w;
    *used = false;
    double x;
    if (number(w, &x)) return push(x);
    if (!w[1] && strchr("+-*/^%", w[0])) return two(w[0]);
    if (!strcmp(w, "neg")) { if (!need(1)) return false; return push(-pop()); }
    if (!strcmp(w, "inv")) {
        if (!need(1)) return false;
        if (st.s[st.n - 1] == 0) { werrstr("inv: 1/0, division by zero"); return false; }
        return push(1 / pop());
    }
    if (!strcmp(w, "sq")) { if (!need(1)) return false; x = pop(); return push(x * x); }
    if (!strcmp(w, "sqrt")) {
        if (!need(1)) return false;
        if (st.s[st.n - 1] < 0) { werrstr("sqrt: a negative number (%s)", str(st.s[st.n - 1])); return false; }
        return push(sqrt(pop()));
    }
    if (!strcmp(w, "ln") || !strcmp(w, "log")) {
        if (!need(1)) return false;
        if (st.s[st.n - 1] <= 0) { werrstr("%s: needs a number above 0 (%s)", w, str(st.s[st.n - 1])); return false; }
        x = pop();
        return push(w[1] == 'n' ? log(x) : log10(x));
    }
    if (!strcmp(w, "exp")) { if (!need(1)) return false; return push(exp(pop())); }
    if (!strcmp(w, "pi")) return push(PI);
    if (!strcmp(w, "sin") || !strcmp(w, "cos") || !strcmp(w, "tan")) {
        if (!need(1)) return false;
        x = pop();
        int q;
        if (quarter(x, &q)) {                      // degrees, a multiple of 90: exact
            static const double s[4] = {0, 1, 0, -1};
            if (w[0] == 's') return push(s[q]);
            if (w[0] == 'c') return push(s[(q + 1) % 4]);
            if (q % 2) { werrstr("tan: %s degrees has no tangent", str(x)); return false; }
            return push(0);
        }
        double r = to_rad(x);
        return push(w[0] == 's' ? sin(r) : w[0] == 'c' ? cos(r) : tan(r));
    }
    if (!strcmp(w, "asin") || !strcmp(w, "acos") || !strcmp(w, "atan")) {
        if (!need(1)) return false;
        x = st.s[st.n - 1];
        if (w[1] != 't' && (x < -1 || x > 1)) { werrstr("%s: needs a number from -1 to 1 (%s)", w, str(x)); return false; }
        pop();
        return push(from_rad(w[1] == 's' ? asin(x) : w[1] == 'c' ? acos(x) : atan(x)));
    }
    if (!strcmp(w, "deg")) { st.rad = false; return true; }
    if (!strcmp(w, "rad")) { st.rad = true; return true; }
    if (!strcmp(w, "dup")) { if (!need(1)) return false; return push(st.s[st.n - 1]); }
    if (!strcmp(w, "drop")) { if (!need(1)) return false; pop(); return true; }
    if (!strcmp(w, "swap")) {
        if (!need(2)) return false;
        x = st.s[st.n - 1]; st.s[st.n - 1] = st.s[st.n - 2]; st.s[st.n - 2] = x;
        return true;
    }
    if (!strcmp(w, "over")) { if (!need(2)) return false; return push(st.s[st.n - 2]); }
    if (!strcmp(w, "rot")) {                       // level 3 to level 1, as the HP48
        if (!need(3)) return false;
        x = st.s[st.n - 3];
        st.s[st.n - 3] = st.s[st.n - 2]; st.s[st.n - 2] = st.s[st.n - 1]; st.s[st.n - 1] = x;
        return true;
    }
    if (!strcmp(w, "clear")) { st.n = 0; return true; }
    if (!strcmp(w, "sto") || !strcmp(w, "rcl") || !strcmp(w, "purge")) {
        if (!arg) { werrstr("%s: needs a name after it (%s x)", w, w); return false; }
        static char name[NAME_LEN + 4];
        snprintf(name, sizeof(name), "%s", arg);
        for (char *p = name; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 'a' - 'A';
        *used = true;
        int i;
        if (w[0] == 'p') {                         // purge: the name is free again
            if (!lookup(name, &i)) { werrstr("purge %s: no such name (calc help lists them)", name); return false; }
            for (; i + 1 < st.nvars; i++) { memcpy(st.name[i], st.name[i + 1], NAME_LEN); st.val[i] = st.val[i + 1]; }
            st.nvars--;
            return true;
        }
        if (w[0] == 'r') {
            if (!lookup(name, &i)) { werrstr("rcl %s: no such name%s", name, st.nvars ? " (calc help lists them)" : ""); return false; }
            return push(st.val[i]);
        }
        if (!valid_name(name)) { werrstr("sto %s: a name is a letter, then letters or digits, at most %d", arg, NAME_LEN - 1); return false; }
        if (!need(1)) return false;
        if (!lookup(name, &i)) {
            if (st.nvars == NVARS) { werrstr("sto %s: all %d names are used (purge <name> frees one)", name, NVARS); return false; }
            i = st.nvars++;
            memcpy(st.name[i], name, strlen(name) + 1);  // valid_name: it fits
        }
        st.val[i] = pop();
        return true;
    }
    werrstr("'%s': not a number or a word calc knows (calc help)", w);
    return false;
}

static int calc_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    // -s: from the shell's session (calc -i): one line in argv[1], and the
    // last 4 levels shown after it; -s alone (the session starts): the
    // stack only.
    bool session = argc >= 1 && !strcmp(argv[0], "-s");
    if (argc >= 1 && !strcmp(argv[0], "-i")) {
        werrstr("calc -i: a session is typed at the prompt (calc -i alone)");
        return -1;
    }
    load();
    if (session && argc == 1) return show(out, outlen, 4);

    // The words: piped ones first, then the line's (a session's line is one
    // argument, split here).
    static char words[512];
    int len = 0;
    if (inlen > 0) {
        len = inlen < (int)sizeof(words) - 2 ? inlen : (int)sizeof(words) - 2;
        memcpy(words, in, len);
        words[len++] = ' ';
    }
    for (int i = session ? 1 : 0; i < argc; i++) {
        int k = strlen(argv[i]);
        if (len + k + 2 > (int)sizeof(words)) { werrstr("calc: the line is too long"); return -1; }
        memcpy(words + len, argv[i], k);
        len += k;
        words[len++] = ' ';
    }
    words[len] = '\0';
    char *w[64];
    int nw = 0;
    for (char *p = strtok(words, " \t\r\n"); p && nw < 64; p = strtok(0, " \t\r\n")) w[nw++] = p;

    if (nw == 0 && !session) return show(out, outlen, DEPTH);
    if (nw >= 1 && !strcmp(w[0], "help")) {
        int n = snprintf(out, outlen, "%s\nnow: angles in %s; names: %s", help,
                         st.rad ? "radians" : "degrees", st.nvars ? "" : "none yet");
        int col = n - (int)(strrchr(out, '\n') - out) - 1;
        for (int i = 0; i < st.nvars; i++) {               // "g = 9.81, r2 = 1.41421356237", wrapped
            char one[NAME_LEN + 40];
            int k = snprintf(one, sizeof(one), "%s = ", st.name[i]);
            k += num(one + k, sizeof(one) - k, st.val[i]);
            if (i > 0) { out[n++] = ','; col++; }
            if (col + 1 + k > 79) { n += snprintf(out + n, outlen - n, "\n      "); col = 6; }
            else if (i > 0) { out[n++] = ' '; col++; }
            n += snprintf(out + n, outlen - n, "%s", one);
            col += k;
        }
        out[n++] = '\n';
        return n;
    }
    saved = st;
    static char dup[] = "dup";
    if (nw == 0) { w[0] = dup; nw = 1; }           // a session's empty Enter: DUP, as the HP48
    if (session && st.n == 0 && nw == 1 && w[0] == dup) return show(out, outlen, 4);
    for (int i = 0; i < nw; i++) {
        bool used;
        if (!step(w[i], i + 1 < nw ? w[i + 1] : 0, &used)) { st = saved; return -1; }  // nothing changed
        if (used) i++;
    }

    int n;
    if (session) n = show(out, outlen, 4);
    else if (st.n == 0) n = snprintf(out, outlen, "(stack empty)\n");
    else {
        n = num(out, outlen, st.s[st.n - 1]);
        out[n++] = '\n';
    }
    if (!kept) n += snprintf(out + n, outlen - n, "(the stack isn't kept: no /fram)\n");
    else if (!save()) n += snprintf(out + n, outlen - n, "(the stack isn't kept: %s can't be written)\n", FILE_PATH);
    return n;
}

static const program_t prog_calc = {"calc", calc_run, "calc [word...]      calc -i\na stack (RPN) calculator: calc 3 4 + gives 7; the stack is kept (/fram/calc)\ncalc help: every word, with examples; calc -i: a session (calc> prompt)"};

void prog_calc_register(void)
{
    prog_register(&prog_calc);
}
