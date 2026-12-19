/**
 * prog/calc.cpp — calc [word...]: a stack (RPN) calculator
 * (2026-12-05, plan2040_ideas IDEAS.md 8.3; step 2, programs: 2026-12-06)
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
 * Programs (step 2): `def <name> <words...>` makes a new word of the rest
 * of the line, kept in /fram/calc.prog, one per line ("par over over * rot
 * rot + /"): readable with cat, sent to another board with one cp. A
 * program is used by its name, as a built-in word; programs can use
 * programs, at most DEEP levels down.
 *
 * If and loops (step 2b, 2026-12-07), in the HP48's order, in a program
 * or on a line:
 *
 *   if <test> then <words> [else <words>] end
 *   <from> <to> for <name> <words> next      <name>: the counter, on the stack
 *   while <test> repeat <words> end
 *   do <words> until <test> end
 *
 * A test is a number: 0 false, anything else true; lt le gt ge eq ne (the
 * names of Unix test's -lt ...: < and > are the shell's) give 1 or 0. The
 * structure is checked before a word is done (def: when the program is
 * made). No list of words is kept to run them: the words are walked where
 * they are, a jump back is a pointer, a jump forward a scan to the
 * matching word. A line that runs longer than LIMIT_US is stopped (the
 * board does nothing else meanwhile) and undone, as any mistake.
 *
 * A line is done as a whole or not at all: on a mistake the stack stays
 * as it was and the error says which word and why. Without /fram the
 * sums still work, for this one line, and say the stack isn't kept.
 *
 * Complex numbers (step 3b, 2026-12-10): a second double per level, the
 * j part; 0 for a plain number, and a result whose j part is 0 is plain
 * again. Typed 3+4j or 5@53.13 (polar), shown rect or polar.
 *
 * Units (step 4b, 2026-12-19): 5_V, 4k7_ohm, 9.81_m/s^2; a third part per
 * level, the unit as text ("" for none). * and / work the unit out (V/ohm
 * is A), + - and the tests need the same kind (1_in 1_mm + is in inches),
 * `to <unit>` converts, `base` gives SI base units, `uval` drops it.
 *
 * Vectors (step 4a, 2026-12-19): [1 2 3], at most 64 numbers in all of
 * them, in a pool of their own; /fram/calc names them ([1:3:5f2a]), the
 * numbers are in /fram/calc.vec.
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
#include "pico/stdlib.h"           // the time, for LIMIT_US

#define FILE_PATH "/fram/calc"
#define PROG_PATH "/fram/calc.prog"
#define VEC_PATH  "/fram/calc.vec"
#define NPROGS    32             // programs (the file: at most 1 KB)
#define DEEP      8              // a program using a program using ...: levels
#define LIMIT_US  500000         // a line runs at most 0.5 s (Leon, 2026-12-07)
#define NCTL      8              // if/for/while/do open at once, all programs together
#define DEPTH     16             // stack levels
#define NVARS     8              // sto names
#define POOL      64             // numbers in all vectors together
#define NWORDS    128            // words on a line, [ and ] counted
#define NAME_LEN  12
#define UL        16             // a unit as text, at most 15 characters (kg*m^2/s^3/A)

typedef struct {
    double s[DEPTH];
    double im[DEPTH];            // the imaginary parts (step 3b): 0 for a plain number
    int n;                       // levels in use; s[n-1] is level 1
    bool rad;                    // angles in radians (default: degrees, as the HP48)
    char name[NVARS][NAME_LEN];
    double val[NVARS];
    double vim[NVARS];           // their imaginary parts
    int nvars;
    bool polar;                  // complex numbers shown as 5@53.13 (else 3+4j)
    char disp;                   // the display: d(ec) e(ng) h(ex) b(in) (step 3a)
    int ws;                      // the word size for hex and bin: 8, 16, 32 or 64
    char u[DEPTH][UL];           // each level's unit (step 4b): "" for a plain number
    char vu[NVARS][UL];          // the stored numbers' units
    // Vectors (step 4a): their numbers in one pool. A level with vl other
    // than 0 is a vector of vl numbers, s[] then where it starts in the
    // pool; dup and rcl share the numbers, gc() closes the holes.
    unsigned char vl[DEPTH], vvl[NVARS];
    double pre[POOL], pim[POOL];
    int npool;
} State;

static State st, saved;          // static: ~2 KB, off the task's stack
static bool had_vec;             // /fram/calc.vec is there
static int lost;                 // vectors /fram/calc names that calc.vec doesn't have
static bool kept;                // the file could be read (or didn't exist yet)
static char buf[1024];           // /fram/calc's text, read or written (at most 1 KB a file)

// Programs, from /fram/calc.prog: each one's words, nul-separated, in
// buf (free once load() has read the stack; save() uses it again only
// at the very end), or, for a def, in the line's own words.
static struct { const char *name; const char *body; int nwords; } prog[NPROGS];
static int nprogs;
static bool progs_changed;       // def or purge on this line: write the file at the end
static int steps;                // words done in this line
static uint64_t deadline;        // the line stops when the time is past this

// The open if/for/while/do's, of every program running (each one's from
// its own base up): where a loop goes back to, a for's counter.
typedef struct { char type; const char *start; const char *name; double i, to, from; int k; } Ctl;
static Ctl ctl[NCTL];
static int nctl;

static const double PI = 3.14159265358979323846;

// ---- numbers as text, without printf (see the top) ----

// v (above 0, finite) as 12 digits d[], v = d.ddddddddddd * 10^e; the
// digits without the trailing zeros returned.
static int digits(double v, char *d, int *e)
{
    int ex = (int)floor(log10(v));
    int k = 11 - ex;                               // v * 10^k: 12 digits before the point
    double m = v;
    if (k > 300) { m *= 1e100; k -= 100; }         // tiny numbers: pow(10, k) would overflow
    m = k >= 0 ? m * pow(10, k) : m / pow(10, -k);
    uint64_t q = (uint64_t)(m + 0.5);
    if (q >= 1000000000000ULL) { q = (q + 5) / 10; ex++; }  // 9.99999999999 rounded up
    else if (q < 100000000000ULL) { q *= 10; ex--; }        // log10 just below a power of 10
    for (int i = 11; i >= 0; i--) { d[i] = (char)('0' + q % 10); q /= 10; }
    int nd = 12;
    while (nd > 1 && d[nd - 1] == '0') nd--;      // no trailing zeros
    *e = ex;
    return nd;
}

// The digits with the point after digit e (e < 0: 0.000ddd), at s + n.
static int plain(char *s, int n, const char *d, int nd, int e)
{
    if (e < 0) {
        s[n++] = '0'; s[n++] = '.';
        for (int i = -1; i > e; i--) s[n++] = '0';
        for (int i = 0; i < nd; i++) s[n++] = d[i];
    } else {
        for (int i = 0; i <= e; i++) s[n++] = i < nd ? d[i] : '0';
        if (nd > e + 1) { s[n++] = '.'; for (int i = e + 1; i < nd; i++) s[n++] = d[i]; }
    }
    return n;
}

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
    char d[12];
    int e, nd = digits(v, d, &e);
    if (e >= -4 && e < 12) {                       // plain: 0.0001, 14, 0.7 (as %g)
        n = plain(s, n, d, nd, e);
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

// ---- step 3a: SI letters, eng, hex and bin (2026-12-10) ----

// Engineering: the power of 10 a multiple of 3, as an SI letter: 47m,
// 22u, 4.7k, 1.5M; outside p..G as e-15, e12. Typed back, it's the same
// number.
static int eng(char *out, int len, double v)
{
    if (v == 0 || !std::isfinite(v)) return num(out, len, v);
    char s[40], d[12];
    int n = 0, e;
    if (v < 0) { s[n++] = '-'; v = -v; }
    int nd = digits(v, d, &e);
    int k = e >= 0 ? e / 3 * 3 : -((-e + 2) / 3 * 3);
    n = plain(s, n, d, nd, e - k);
    s[n] = '\0';
    static const char pre[] = "pnum kMG";          // 10^-12 ... 10^9
    int i = k / 3 + 4;
    if (i >= 0 && i < 8) { if (k) { s[n++] = pre[i]; s[n] = '\0'; } }
    else n += snprintf(s + n, sizeof(s) - n, "e%d", k);
    return snprintf(out, len, "%s", s);
}

static uint64_t mask(void) { return st.ws == 64 ? ~(uint64_t)0 : ((uint64_t)1 << st.ws) - 1; }

// v as a word of ws bits (two's complement when below 0): 0; 1: not a
// whole number; 2: doesn't fit in ws bits.
static int pattern(double v, uint64_t *p)
{
    if (!std::isfinite(v) || v != floor(v)) return 1;
    if (v < -ldexp(1, st.ws - 1) || v >= ldexp(1, st.ws)) return 2;
    *p = v < 0 ? (uint64_t)(int64_t)v & mask() : (uint64_t)v;
    return 0;
}

// A word back as a number: as it reads unsigned if that's exact in a
// double (always, up to 32 bits), else signed (ws 64: 0xff..ff is -1).
// False if neither is exact (more than 53 bits).
static bool exact(uint64_t p, double *v)
{
    double d = (double)p;
    if (d < 18446744073709551616.0 && (uint64_t)d == p) { *v = d; return true; }
    uint64_t m = 0 - p;                            // ws 64, the top bit set: -m
    d = (double)m;
    if (p >> 63 && (uint64_t)d == m) { *v = -d; return true; }
    return false;
}

static int udec(char *out, int len, uint64_t u)
{
    char t[24];
    int n = 0;
    do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    int k = 0;
    while (n > 0 && k < len - 1) out[k++] = t[--n];
    out[k] = '\0';
    return k;
}

// hex or bin: "0xff38   65336   -200" (the signed reading when it
// differs); a number that isn't a word of ws bits as itself.
static int word_of(char *out, int len, double v)
{
    uint64_t p;
    int r = pattern(v, &p);
    if (r == 1) return num(out, len, v);
    if (r == 2) {
        int n = num(out, len, v);
        return n + snprintf(out + n, len - n, "   (over %d bits)", st.ws);
    }
    char b[96];
    int n = 0, bits = 64;
    while (bits > 1 && !(p >> (bits - 1) & 1)) bits--;
    b[n++] = '0';
    if (st.disp == 'h') {
        b[n++] = 'x';
        for (int i = (bits + 3) / 4 - 1; i >= 0; i--) b[n++] = "0123456789abcdef"[p >> (4 * i) & 15];
    } else {
        b[n++] = 'b';
        for (int i = bits - 1; i >= 0; i--) {
            b[n++] = (char)('0' + (p >> i & 1));
            if (i && i % 4 == 0) b[n++] = '_';  // 0b1010_0101
        }
    }
    b[n] = '\0';
    n = snprintf(out, len, "%s   ", b);
    n += udec(out + n, len - n, p);
    if (p >> (st.ws - 1) & 1) {                    // the top bit: negative, signed
        uint64_t m = st.ws == 64 ? 0 - p : ((uint64_t)1 << st.ws) - p;
        n += snprintf(out + n, len - n, "   -");
        n += udec(out + n, len - n, m);
    }
    return n;
}

// A number as the display shows it.
static int fmt(char *out, int len, double v)
{
    if (st.disp == 'e') return eng(out, len, v);
    if (st.disp == 'h' || st.disp == 'b') return word_of(out, len, v);
    return num(out, len, v);
}

// ---- step 3b: complex numbers (2026-12-10) ----
// A number with an imaginary part other than 0 is complex; one whose
// imaginary part comes out 0 is a plain number again ((1+2j)(1-2j) is 5).

static void real_part(char *out, int len, double v, int *n)
{
    *n += st.disp == 'e' ? eng(out + *n, len - *n, v) : num(out + *n, len - *n, v);
}

// 3+4j, -2j, 1000-1591.54943092j; polar: 5@53.1301023542 (the angle in
// deg or rad). eng gives the parts SI letters; hex and bin: as dec.
static int fmtz(char *out, int len, double re, double im)
{
    if (im == 0) return fmt(out, len, re);
    int n = 0;
    if (st.polar) {
        real_part(out, len, hypot(re, im), &n);
        double a = atan2(im, re);
        n += snprintf(out + n, len - n, "@");
        n += num(out + n, len - n, st.rad ? a : a * 180 / PI);
        return n;
    }
    if (re != 0) {
        real_part(out, len, re, &n);
        if (im > 0 && n < len - 1) out[n++] = '+';
    }
    real_part(out, len, im, &n);
    return n + snprintf(out + n, len - n, "j");
}

// A number for an error text, complex too.
static const char *strz(double re, double im)
{
    static char b[64];
    char d = st.disp;
    st.disp = 'd';                                 // as typed: plain
    fmtz(b, sizeof(b), re, im);
    st.disp = d;
    return b;
}

// ---- step 4b: units (2026-12-19) ----
// A number may carry a unit after '_': 5_V, 4k7_ohm, 25.4_mm, 9.81_m/s^2,
// 100+50j_ohm. The number stays as typed, in its unit; the unit is kept
// as text and read again when it's needed: its factor to SI and the
// powers of the seven SI base units (m kg s A K mol cd). As the HP48's
// units (1990), smaller: no unit menus, ~35 units, SI letters in front.

typedef struct { const char *name; double f; signed char d[7]; char prefix; } Unit;

static const Unit units[] = {   // prefix 2: also chosen for a result (V/ohm is A)
//   name    factor to SI          m kg  s  A  K mol cd
    {"m",    1,                  { 1, 0, 0, 0, 0, 0, 0}, 2},
    {"g",    1e-3,               { 0, 1, 0, 0, 0, 0, 0}, 2},
    {"s",    1,                  { 0, 0, 1, 0, 0, 0, 0}, 2},
    {"A",    1,                  { 0, 0, 0, 1, 0, 0, 0}, 2},
    {"K",    1,                  { 0, 0, 0, 0, 1, 0, 0}, 2},
    {"mol",  1,                  { 0, 0, 0, 0, 0, 1, 0}, 2},
    {"cd",   1,                  { 0, 0, 0, 0, 0, 0, 1}, 2},
    {"Hz",   1,                  { 0, 0,-1, 0, 0, 0, 0}, 2},
    {"N",    1,                  { 1, 1,-2, 0, 0, 0, 0}, 2},
    {"Pa",   1,                  {-1, 1,-2, 0, 0, 0, 0}, 2},
    {"J",    1,                  { 2, 1,-2, 0, 0, 0, 0}, 2},
    {"W",    1,                  { 2, 1,-3, 0, 0, 0, 0}, 2},
    {"C",    1,                  { 0, 0, 1, 1, 0, 0, 0}, 2},
    {"V",    1,                  { 2, 1,-3,-1, 0, 0, 0}, 2},
    {"F",    1,                  {-2,-1, 4, 2, 0, 0, 0}, 2},
    {"ohm",  1,                  { 2, 1,-3,-2, 0, 0, 0}, 2},
    {"S",    1,                  {-2,-1, 3, 2, 0, 0, 0}, 2},
    {"H",    1,                  { 2, 1,-2,-2, 0, 0, 0}, 2},
    {"T",    1,                  { 0, 1,-2,-1, 0, 0, 0}, 2},
    {"Wb",   1,                  { 2, 1,-2,-1, 0, 0, 0}, 2},
    {"min",  60,                 { 0, 0, 1, 0, 0, 0, 0}, 0},
    {"h",    3600,               { 0, 0, 1, 0, 0, 0, 0}, 0},
    {"d",    86400,              { 0, 0, 1, 0, 0, 0, 0}, 0},
    {"in",   0.0254,             { 1, 0, 0, 0, 0, 0, 0}, 0},
    {"ft",   0.3048,             { 1, 0, 0, 0, 0, 0, 0}, 0},
    {"mil",  25.4e-6,            { 1, 0, 0, 0, 0, 0, 0}, 0},
    {"L",    1e-3,               { 3, 0, 0, 0, 0, 0, 0}, 1},
    {"lb",   0.45359237,         { 0, 1, 0, 0, 0, 0, 0}, 0},
    {"bar",  1e5,                {-1, 1,-2, 0, 0, 0, 0}, 1},
    {"psi",  6894.757293168361,  {-1, 1,-2, 0, 0, 0, 0}, 0},
    {"eV",   1.602176634e-19,    { 2, 1,-2, 0, 0, 0, 0}, 1},
    {"Wh",   3600,               { 2, 1,-2, 0, 0, 0, 0}, 1},
    {"Ah",   3600,               { 0, 0, 1, 1, 0, 0, 0}, 1},
    {"degC", 1,                  { 0, 0, 0, 0, 1, 0, 0}, 0},
    {"degF", 5.0 / 9,            { 0, 0, 0, 0, 1, 0, 0}, 0},
};
#define NUNITS ((int)(sizeof(units) / sizeof(units[0])))

static const char upre[] = "pnumkMGc";          // the SI letters in front of a unit
static const double uten[] = {1e-12, 1e-9, 1e-6, 1e-3, 1e3, 1e6, 1e9, 1e-2};

// A unit as numbers: x_unit is x * f (+ off: degC and degF only, for
// `to` and `base`; + and - take temperatures as differences) in SI.
typedef struct { double f, off; signed char d[7]; } Dim;

// One unit name, an SI letter in front if it takes one: mA, kHz, ohm, cm.
// The unit's index, -1 if it isn't one.
static int token(const char *s, int len, double *f)
{
    for (int i = 0; i < NUNITS; i++)               // whole names first: min, mil, Pa, cd
        if ((int)strlen(units[i].name) == len && !strncmp(s, units[i].name, len)) { *f = units[i].f; return i; }
    const char *p = len > 1 ? strchr(upre, s[0]) : 0;
    if (!p) return -1;
    for (int i = 0; i < NUNITS; i++)
        if (units[i].prefix && (int)strlen(units[i].name) == len - 1 && !strncmp(s + 1, units[i].name, len - 1)) {
            *f = units[i].f * uten[p - upre];
            return i;
        }
    return -1;
}

// A unit as typed: names joined by * and /, each with ^n if wanted
// (m/s^2, kg*m^2, 1/h; a/b/c is a/(b c)). "" is no unit. False, errstr
// set, if it isn't one.
static bool unit_of(const char *s, Dim *u)
{
    memset(u, 0, sizeof(*u));
    u->f = 1;
    char op = '*';
    int ntok = 0, last = -1, lastexp = 1;
    for (const char *p = s; *p; ) {
        const char *q = p;
        while (*q && *q != '*' && *q != '/' && *q != '^') q++;
        double f = 1;
        int i = -1, e = 1;
        if (!(q - p == 1 && *p == '1') && (i = token(p, (int)(q - p), &f)) < 0) {
            werrstr("'%.*s' isn't a unit calc knows", (int)(q - p), p);
            return false;
        }
        if (*q == '^') {
            char *end;
            long k = strtol(q + 1, &end, 10);
            if (end == q + 1 || k < -9 || k > 9 || k == 0) { werrstr("'%s': a power is ^1 to ^9 (or ^-1 to ^-9)", s); return false; }
            e = (int)k;
            q = end;
        }
        if (op == '/') e = -e;
        u->f *= pow(f, e);
        if (i >= 0) for (int k = 0; k < 7; k++) u->d[k] += (signed char)(units[i].d[k] * e);
        ntok++; last = i; lastexp = e;
        if (!*q) break;
        if ((*q != '*' && *q != '/') || !q[1]) { werrstr("'%s': units are joined by * and / (m/s^2)", s); return false; }
        op = *q;
        p = q + 1;
    }
    if (ntok == 1 && lastexp == 1 && last >= 0 && !strncmp(units[last].name, "deg", 3))
        u->off = units[last].name[3] == 'C' ? 273.15 : 459.67 * 5 / 9;
    return true;
}

static bool same_kind(const Dim *a, const Dim *b) { return !memcmp(a->d, b->d, 7); }
static bool no_kind(const Dim *a) { static const signed char z[7] = {0}; return !memcmp(a->d, z, 7); }

// The powers as base units: kg*m^2/s^3/A ("" when all are 0). False if
// it doesn't fit in UL.
static bool base_name(const signed char *d, char *out)
{
    static const char *const b[7] = {"m", "kg", "s", "A", "K", "mol", "cd"};
    int n = 0;
    out[0] = '\0';
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < 7; k++) {
            int e = pass ? -d[k] : d[k];
            if (e <= 0) continue;
            if (n) n += snprintf(out + n, UL - n, "%s", pass ? "/" : "*");
            else if (pass) n += snprintf(out + n, UL - n, "1/");
            n += snprintf(out + n, UL - n, "%s", b[k]);
            if (e != 1) n += snprintf(out + n, UL - n, "^%d", e);
            if (n >= UL - 1) return false;
        }
    return true;
}

// A unit with a power of its own, one name only (in, m^2, s^-1): the
// unit to the power p (in 2: in^2; m^2 0.5: m). False if it isn't one
// name, or the power comes out not whole.
static bool power_name(const char *u, double p, char *out)
{
    const char *c = strchr(u, '^');
    int len = c ? (int)(c - u) : (int)strlen(u);
    double f;
    if (strpbrk(u, "*/") || token(u, len, &f) < 0) return false;
    double e = (c ? atoi(c + 1) : 1) * p;
    if (e != floor(e) || e < -9 || e > 9) return false;
    if (e == 0) out[0] = '\0';
    else if (e == 1) snprintf(out, UL, "%.*s", len, u);
    else snprintf(out, UL, "%.*s^%d", len, u, (int)e);
    return true;
}

// A result in SI with the powers d: in a unit of its own with an SI
// letter chosen as eng would (2.27272727273_mA), "" if all powers are 0;
// false if no unit has these powers (the caller writes it another way).
static bool si_named(double *re, double *im, const signed char *d, char *u)
{
    static const signed char z[7] = {0};
    u[0] = '\0';
    if (!memcmp(d, z, 7)) return true;
    for (int i = 0; i < NUNITS; i++) {
        if (units[i].prefix != 2 || memcmp(units[i].d, d, 7)) continue;
        double v = hypot(*re, *im) / units[i].f;
        int k = 0;
        if (v > 0 && std::isfinite(v)) {
            char dg[12];
            int e;
            digits(v, dg, &e);
            k = e >= 0 ? e / 3 * 3 : -((-e + 2) / 3 * 3);
            if (k < -12) k = -12;
            if (k > 9) k = 9;
        }
        static const char pre[] = "pnum kMG";
        double scale = units[i].f * (k == 0 ? 1 : uten[strchr(upre, pre[k / 3 + 4]) - upre]);
        *re /= scale;
        *im /= scale;
        if (k) snprintf(u, UL, "%c%s", pre[k / 3 + 4], units[i].name);
        else snprintf(u, UL, "%s", units[i].name);
        return true;
    }
    return false;
}

// A number with its unit, as shown: 2.27272727273_mA (with a unit, hex
// and bin show it as dec).
static int fmtu(char *out, int len, double re, double im, const char *u)
{
    if (!u[0]) return fmtz(out, len, re, im);
    char d = st.disp;
    if (d == 'h' || d == 'b') st.disp = 'd';
    int n = fmtz(out, len, re, im);
    st.disp = d;
    return n + snprintf(out + n, len - n, "_%s", u);
}

// A number or a vector ([1 2 3]; hex and bin: the bits only). A long one
// goes on on a next line, ind + 1 spaces in; one that doesn't fit in len
// ends in "...]".
static int fmtl(char *out, int len, double re, double im, const char *u, int vl, int ind)
{
    if (!vl) return fmtu(out, len, re, im, u);
    int n = 0, col = ind + 1;
    out[n++] = '[';
    for (int i = 0; i < vl; i++) {
        char t[160];
        int k = fmtz(t, sizeof(t), st.pre[(int)re + i], st.pim[(int)re + i]);
        char *more = strstr(t, "   ");             // hex: "0xff38   65336   -200"
        if (more) { *more = '\0'; k = (int)(more - t); }
        if (n + k + ind + 10 > len) { n += snprintf(out + n, len - n, " ..."); break; }
        if (i > 0) {
            if (col + 2 + k > 79) { n += snprintf(out + n, len - n, "\n%*s", ind + 1, ""); col = ind + 1; }
            else { out[n++] = ' '; col++; }
        }
        memcpy(out + n, t, k);
        n += k; col += k;
    }
    out[n++] = ']';
    out[n] = '\0';
    return n;
}

// A level, unit and all, for an error text (two at a time).
static const char *stru(int i)
{
    static char b[2][64];
    static int k;
    k ^= 1;
    char d = st.disp;
    st.disp = 'd';
    fmtu(b[k], sizeof(b[k]), st.s[i], st.im[i], st.u[i]);
    st.disp = d;
    return b[k];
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

// A unit after a number in the file ("_mA"); past it returned.
static char *get_unit(char *e, char *u)
{
    int k = 0;
    if (*e == '_')
        for (e++; *e && *e != ' ' && *e != '\n'; e++)
            if (k < UL - 1) u[k++] = *e;
    u[k] = '\0';
    return e;
}

static unsigned vsum(int off, int len);

// "[1:3:5f2a]" in /fram/calc: the vector of calc.vec's line 1, if it is
// the one that was meant; *s: past it.
static bool get_vec(char **s, double *off, unsigned char *vl, const int *at, const int *vn, int nvec)
{
    int line = 0, len = 0;
    unsigned sum = 0;
    sscanf(*s, "[%d:%d:%x]", &line, &len, &sum);
    char *e = strchr(*s, ' ');
    *s = e ? e : *s + strlen(*s);
    if (line < 1 || line > nvec || len < 1 || vn[line - 1] != len || vsum(at[line - 1], len) != sum) { lost++; return false; }
    *off = at[line - 1];
    *vl = (unsigned char)len;
    return true;
}

// The other way; *s: past it. False if there is none.
static bool get_short(char **s, double *v)
{
    char *e;
    if (**s != ':') {
        *v = strtod(*s, &e);
        if (e == *s) return false;
        *s = e;
        return true;
    }
    uint64_t b = 0;
    e = *s + 1;
    for (int i = 0; i < 11; i++, e++) {
        if (*e < '0' || *e >= '0' + 64) return false;
        b = b << 6 | (uint64_t)(*e - '0');
    }
    memcpy(v, &b, sizeof(b));
    *s = e;
    return true;
}

// A vector's numbers as 16 bits: /fram/calc names a vector by its line in
// calc.vec, its length and this, so a power cut between writing the two
// files can't give it other numbers.
static unsigned vsum(int off, int len)
{
    unsigned h = 0;
    for (int i = 0; i < len; i++) {
        double v[2] = {st.pre[off + i] + 0.0, st.pim[off + i] + 0.0};   // -0: as 0, as it's written
        unsigned char b[sizeof(v)];
        memcpy(b, v, sizeof(v));
        for (unsigned char c : b) h = (h * 31 + c) & 0xffff;
    }
    return h;
}

// /fram/calc.vec: a vector per line, "36.8 37 :3j0TO5VMnN_ 1,2" (put_short());
// re,im. Into the pool; at[], n[]: where each line's vector is. The lines returned.
static int load_vecs(int *at, int *n)
{
    had_vec = false;
    int fd = fs_open(VEC_PATH);
    if (fd < 0) return 0;
    had_vec = true;
    int len = fs_read(fd, buf, sizeof(buf) - 1);
    fs_close(fd);
    if (len < 0) return 0;
    buf[len] = '\0';
    int k = 0;
    for (char *line = strtok(buf, "\n"); line && k < DEPTH + NVARS; line = strtok(0, "\n"), k++) {
        at[k] = st.npool;
        while (st.npool < POOL) {
            while (*line == ' ') line++;
            if (!get_short(&line, &st.pre[st.npool])) break;
            st.pim[st.npool] = 0;
            if (*line == ',' && (line++, !get_short(&line, &st.pim[st.npool]))) break;
            st.npool++;
        }
        n[k] = st.npool - at[k];
    }
    return k;
}

static void load(void)
{
    memset(&st, 0, sizeof(st));
    st.ws = 16;                                    // Leon, 2026-12-10: most registers
    st.disp = 'd';
    kept = true;
    lost = 0;
    int at[DEPTH + NVARS], vn[DEPTH + NVARS];
    int nvec = load_vecs(at, vn);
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
        if (!strcmp(key, "angle")) { st.rad = !strncmp(rest, "rad", 3); st.polar = strstr(rest, "polar") != 0; }
        else if (!strcmp(key, "ws")) {                         // "ws 16 hex"
            int b = atoi(rest);
            if (b == 8 || b == 16 || b == 32 || b == 64) st.ws = b;
            const char *m = strchr(rest, ' ');
            if (m) st.disp = m[1] == 'e' ? 'e' : m[1] == 'h' ? 'h' : m[1] == 'b' ? 'b' : 'd';
        }
        else if (!strcmp(key, "stack")) {
            char *e;
            while (st.n < DEPTH) {                 // 3=..,4=..: 3+4j; [1:3:5f2a]: calc.vec's line 1
                while (*rest == ' ') rest++;
                if (*rest == '[') {
                    if (get_vec(&rest, &st.s[st.n], &st.vl[st.n], at, vn, nvec)) st.n++;
                    continue;
                }
                if (!get(rest, &st.s[st.n], &e)) break;
                st.im[st.n] = 0;
                if (*e == ',' && !get(e + 1, &st.im[st.n], &e)) st.im[st.n] = 0;
                e = get_unit(e, st.u[st.n]);
                st.n++;
                rest = e;
            }
        } else if (st.nvars < NVARS) {
            char *e;
            memcpy(st.name[st.nvars], key, sizeof(key));
            if (*rest == '[') {
                if (get_vec(&rest, &st.val[st.nvars], &st.vvl[st.nvars], at, vn, nvec)) st.nvars++;
            } else if (get(rest, &st.val[st.nvars], &e)) {
                st.vim[st.nvars] = 0;
                if (*e == ',' && !get(e + 1, &st.vim[st.nvars], &e)) st.vim[st.nvars] = 0;
                get_unit(e, st.vu[st.nvars]);
                st.nvars++;
            }
        }
    }
}

static const char *disp_name(void)
{
    return st.disp == 'e' ? "eng" : st.disp == 'h' ? "hex" : st.disp == 'b' ? "bin" : "dec";
}

// /fram/calc.prog into prog[]: "name word word ...", one per line.
static void load_progs(void)
{
    nprogs = 0;
    progs_changed = false;
    int fd = fs_open(PROG_PATH);
    if (fd < 0) return;
    int len = fs_read(fd, buf, sizeof(buf) - 1);
    fs_close(fd);
    if (len < 0) return;
    buf[len] = '\0';
    char *line = buf;
    while (*line && nprogs < NPROGS) {
        char *end = strchr(line, '\n');
        char *next = end ? end + 1 : line + strlen(line);
        if (end) *end = '\0';
        // the words, packed: "par\0over\0over\0*..." (in place: never longer)
        char *dst = line, *src = line;
        int nw = 0;
        while (*src) {
            while (*src == ' ' || *src == '\t' || *src == '\r') src++;
            if (!*src) break;
            while (*src && *src != ' ' && *src != '\t' && *src != '\r') *dst++ = *src++;
            if (*src) src++;                       // past the space first: dst may stand on it
            *dst++ = '\0';
            nw++;
        }
        if (nw >= 2 && line[0] != '#') {
            prog[nprogs].name = line;
            prog[nprogs].body = line + strlen(line) + 1;
            prog[nprogs].nwords = nw - 1;
            nprogs++;
        }
        line = next;
    }
}

// prog[] back into /fram/calc.prog, through scratch (the caller's output
// buffer, before the output is made). False if it can't be written.
static bool save_progs(char *scratch, int len)
{
    int n = 0;
    for (int i = 0; i < nprogs; i++) {
        n += snprintf(scratch + n, len - n, "%s", prog[i].name);
        const char *w = prog[i].body;
        for (int k = 0; k < prog[i].nwords; k++) {
            n += snprintf(scratch + n, len - n, " %s", w);
            w += strlen(w) + 1;
        }
        scratch[n++] = '\n';
    }
    if (n > 1023) { werrstr("%s is full (1 KB): purge a program", PROG_PATH); return false; }
    if (nprogs == 0) return fs_remove(PROG_PATH) == 0 || strstr(errstr(), "no such") != 0;
    int fd = fs_open(PROG_PATH, FS_CREATE);
    if (fd < 0) return false;
    int w = fs_write(fd, scratch, n);
    fs_close(fd);
    return w == n;
}

static int find_prog(const char *name)
{
    for (int i = 0; i < nprogs; i++)
        if (!strcmp(prog[i].name, name)) return i;
    return -1;
}

// The vectors for calc.vec, each once (levels may share one): off[] where
// each is in the pool, len[]; a line per vector. How many.
static int vec_list(int *off, int *len)
{
    int k = 0;
    for (int i = 0; i < st.n + st.nvars; i++) {
        int vl = i < st.n ? st.vl[i] : st.vvl[i - st.n];
        if (!vl) continue;
        int o = (int)(i < st.n ? st.s[i] : st.val[i - st.n]), j = 0;
        while (j < k && off[j] != o) j++;
        if (j == k) { off[k] = o; len[k++] = vl; }
    }
    return k;
}

// A number, or a vector by its line, into buf at n; the new n.
static int put_level(int n, double re, double im, const char *u, int vl, const int *off, int nvec)
{
    if (vl) {
        int j = 0;
        while (j < nvec && off[j] != (int)re) j++;
        return n + snprintf(buf + n, sizeof(buf) - n, "[%d:%d:%x]", j + 1, vl, vsum((int)re, vl));
    }
    n += put(buf + n, sizeof(buf) - n, re);
    if (im != 0) { buf[n++] = ','; n += put(buf + n, sizeof(buf) - n, im); }
    if (u[0]) n += snprintf(buf + n, sizeof(buf) - n, "_%s", u);
    return n;
}

// /fram/calc's text into buf; its length, -1 (errstr) if it's over 1 KB.
static int stack_text(const int *off, int nvec)
{
    int n = snprintf(buf, sizeof(buf), "angle %s %s\nws %d %s\nstack", st.rad ? "rad" : "deg",
                     st.polar ? "polar" : "rect", st.ws, disp_name());
    for (int i = 0; i < st.n; i++) {               // a level: at most ~90 characters
        if (n > (int)sizeof(buf) - 100) { werrstr("%s would be over 1 KB (drop or clear some levels)", FILE_PATH); return -1; }
        buf[n++] = ' ';
        n = put_level(n, st.s[i], st.im[i], st.u[i], st.vl[i], off, nvec);
    }
    buf[n++] = '\n';
    for (int i = 0; i < st.nvars; i++) {
        if (n > (int)sizeof(buf) - 112) { werrstr("%s would be over 1 KB (purge a name)", FILE_PATH); return -1; }
        n += snprintf(buf + n, sizeof(buf) - n, "%s ", st.name[i]);
        n = put_level(n, st.val[i], st.vim[i], st.vu[i], st.vvl[i], off, nvec);
        buf[n++] = '\n';
    }
    return n;
}

// One part of a vector's number: as it reads if that's exact and at most
// 12 characters, else ':' and its 64 bits, 6 in each of 11 characters
// ('0' + 6 bits). So 64 numbers always fit in the file.
static int put_short(char *out, int len, double v)
{
    char t[32];
    if (num(t, sizeof(t), v) <= 12 && strtod(t, 0) == v) return snprintf(out, len, "%s", t);
    uint64_t b;
    memcpy(&b, &v, sizeof(b));
    t[0] = ':';
    for (int i = 11; i > 0; i--, b >>= 6) t[i] = (char)('0' + (b & 63));
    t[12] = '\0';
    return snprintf(out, len, "%s", t);
}

// calc.vec's text into buf, as stack_text().
static int vec_text(const int *off, const int *len, int nvec)
{
    int n = 0;
    for (int j = 0; j < nvec; j++)
        for (int i = 0; i < len[j]; i++) {
            if (n > (int)sizeof(buf) - 50) { werrstr("%s would be over 1 KB (drop a vector)", VEC_PATH); return -1; }
            n += put_short(buf + n, sizeof(buf) - n, st.pre[off[j] + i]);
            if (st.pim[off[j] + i] != 0) { buf[n++] = ','; n += put_short(buf + n, sizeof(buf) - n, st.pim[off[j] + i]); }
            buf[n++] = i + 1 < len[j] ? ' ' : '\n';
        }
    return n;
}

static bool write_file(const char *path, int n)
{
    int fd = fs_open(path, FS_CREATE);
    if (fd < 0) return false;
    int w = fs_write(fd, buf, n);
    fs_close(fd);
    return w == n;
}

// Writes the files; false (errstr says why) if it can't. Both must fit
// before one is written.
static bool save(void)
{
    int off[DEPTH + NVARS], len[DEPTH + NVARS], n;
    int nvec = vec_list(off, len);
    if (nvec) {
        if (stack_text(off, nvec) < 0 || (n = vec_text(off, len, nvec)) < 0) return false;
        if (!write_file(VEC_PATH, n)) return false;
    }
    if ((n = stack_text(off, nvec)) < 0 || !write_file(FILE_PATH, n)) return false;
    if (!nvec && had_vec) fs_remove(VEC_PATH);     // left over: harmless
    return true;
}

// ---- showing the stack ----

// The last `levels` levels, "2:  14" ... "1:  0.7"; "(empty)" without any.
static int show(char *out, int len, int levels)
{
    if (st.n == 0) return snprintf(out, len, "(stack empty)\n");
    int n = 0, from = st.n > levels ? st.n - levels : 0;
    for (int i = from; i < st.n && n < len - 140; i++) {
        n += snprintf(out + n, len - n, "%d:  ", st.n - i);
        n += fmtl(out + n, len - n - 100 * (st.n - i), st.s[i], st.im[i], st.u[i], st.vl[i], 4);   // room for the levels after it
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

static bool pushz(double re, double im)
{
    if (st.n == DEPTH) { werrstr("%s: the stack is full (%d levels)", word, DEPTH); return false; }
    if (!std::isfinite(re) || !std::isfinite(im)) { werrstr("%s: no result (too large, or not a number)", word); return false; }
    st.s[st.n] = re;
    st.im[st.n] = im;
    st.vl[st.n] = 0;
    st.u[st.n++][0] = '\0';
    return true;
}

static bool push(double v) { return pushz(v, 0); }

// The top level's unit (step 4b): the result just pushed gets it.
// (By hand: snprintf for every number, mostly without one, slowed loops.)
static bool setu(const char *u)
{
    char *to = st.u[st.n - 1];
    int i = 0;
    for (; u[i] && i < UL - 1; i++) to[i] = u[i];
    to[i] = '\0';
    return true;
}
static bool pushu(double re, double im, const char *u) { return pushz(re, im) && setu(u); }

// A vector of len numbers, from off in the pool on.
static bool pushv(int off, int len)
{
    if (!pushz(off, 0)) return false;
    st.vl[st.n - 1] = (unsigned char)len;
    return true;
}

// A copy of level index i on top: unit, vector and all.
static bool pushl(int i)
{
    if (!pushz(st.s[i], st.im[i])) return false;
    memcpy(st.u[st.n - 1], st.u[i], UL);
    st.vl[st.n - 1] = st.vl[i];
    return true;
}

// Two levels change places, unit and all.
static void swapl(int i, int j)
{
    double t = st.s[i]; st.s[i] = st.s[j]; st.s[j] = t;
    t = st.im[i]; st.im[i] = st.im[j]; st.im[j] = t;
    char u[UL];
    memcpy(u, st.u[i], UL); memcpy(st.u[i], st.u[j], UL); memcpy(st.u[j], u, UL);
    unsigned char l = st.vl[i]; st.vl[i] = st.vl[j]; st.vl[j] = l;
}

// The words that take plain numbers only: false (errstr) if one of the
// top k has a unit.
static bool nounit(int k)
{
    for (int i = st.n - k; i < st.n; i++)
        if (i >= 0 && st.u[i][0]) { werrstr("%s: %s has a unit (uval drops it)", word, stru(i)); return false; }
    return true;
}

// The top two of the same kind (m and in; both plain), for + - and the
// tests: level 1 in level 2's unit then (1_mm to in). False (errstr) if
// they don't go together.
static bool converted;           // alike() changed level 1's unit: eq and ne allow for the rounding

static bool alike(void)
{
    converted = false;
    char *uy = st.u[st.n - 2], *ux = st.u[st.n - 1];
    if (!strcmp(uy, ux)) return true;
    Dim y, x;
    if (!unit_of(uy, &y) || !unit_of(ux, &x)) return false;
    if (!same_kind(&y, &x)) {
        int plain = !uy[0] ? st.n - 2 : !ux[0] ? st.n - 1 : -1;
        if (plain >= 0)
            werrstr("%s: %s has no unit and %s has one (%s_%s: with one)", word, stru(plain), stru(2 * st.n - 3 - plain),
                    strz(st.s[plain], st.im[plain]), st.u[2 * st.n - 3 - plain]);
        else werrstr("%s: %s and %s aren't the same kind of unit (%s, %s)", word, uy, ux, stru(st.n - 2), stru(st.n - 1));
        return false;
    }
    st.s[st.n - 1] *= x.f / y.f;
    st.im[st.n - 1] *= x.f / y.f;
    memcpy(ux, uy, UL);
    converted = true;
    return true;
}

static double pop(void) { return st.s[--st.n]; }
static void popz(double *re, double *im) { st.n--; *re = st.s[st.n]; *im = st.im[st.n]; }

// The top k levels plain numbers, for the words that have no complex
// meaning; false (errstr) if one is complex.
static bool real(int k)
{
    for (int i = st.n - k; i < st.n; i++)
        if (i >= 0 && st.im[i] != 0) {
            const char *z = strz(st.s[i], st.im[i]);
            bool order = !strcmp(word, "lt") || !strcmp(word, "le") || !strcmp(word, "gt") || !strcmp(word, "ge")
                      || !strcmp(word, "min") || !strcmp(word, "max") || word[0] == '<' || word[0] == '>';
            if (order) werrstr("%s: a complex number has no order (%s): abs or re first", word, z);
            else werrstr("%s: not for a complex number (%s): abs, re or im first", word, z);
            return false;
        }
    return true;
}

// A part that's only rounding next to the other (exp(j pi): -1+1.2e-16j)
// is 0: 1e-15 of the size.
static bool pushc(double re, double im)
{
    double m = hypot(re, im);
    if (fabs(re) < m * 1e-15) re = 0;
    if (fabs(im) < m * 1e-15) im = 0;
    return pushz(re, im);
}

// cos and sin of an angle in the current mode, exact at multiples of 90 degrees.
static void cis(double a, double *c, double *s)
{
    if (!st.rad && fmod(a, 90) == 0 && fabs(a) < 1e15) {
        static const double t[4] = {0, 1, 0, -1};
        int q = (int)fmod(a / 90, 4);
        if (q < 0) q += 4;
        *s = t[q]; *c = t[(q + 1) % 4];
        return;
    }
    double r = st.rad ? a : a * PI / 180;
    *c = cos(r); *s = sin(r);
}

// A number as a word of ws bits, for band ... shr; false (errstr) if it isn't one.
static bool bits(double v, uint64_t *p)
{
    int r = pattern(v, p);
    if (r == 1) werrstr("%s: %s isn't a whole number", word, str(v));
    else if (r == 2) werrstr("%s: %s is over %d bits (ws %d: more)", word, str(v), st.ws, st.ws == 64 ? 64 : st.ws == 32 ? 64 : st.ws * 2);
    return r == 0;
}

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

// y op x for two plain numbers, the top two levels; the result pushed.
static bool arith(char op)
{
    double a, b, c, d;                             // y = a + bj, x = c + dj
    popz(&c, &d);
    popz(&a, &b);
    switch (op) {
    case '+': return pushz(a + c, b + d);
    case '-': return pushz(a - c, b - d);
    case '*': return pushz(a * c - b * d, a * d + b * c);
    case '/': {
        if (c == 0 && d == 0) { werrstr("/: division by zero"); return false; }
        if (d == 0) return pushz(a / c, b / c);
        double m = c * c + d * d;
        return pushz((a * c + b * d) / m, (b * c - a * d) / m);
    }
    case '^':
        if (a == 0 && b == 0) {
            if (c > 0) return push(0);
            werrstr("^: zero to a power %s", c == 0 && d == 0 ? "0" : "not above 0");
            return false;
        }
        if (b == 0 && d == 0 && (a > 0 || c == floor(c))) return push(pow(a, c));
        {                                          // y^x = exp(x ln y): -8 0.5 ^ is 2.83j
            double lr = log(hypot(a, b)), li = atan2(b, a);
            double er = c * lr - d * li, ei = c * li + d * lr;
            double m = exp(er);
            return pushc(m * cos(ei), m * sin(ei));
        }
    case '%': return push(a * c / 100);
    }
    return false;
}

static int pow10_exact(double f) { double e = log10(f); return fabs(e - floor(e + 0.5)) < 1e-9; }

// * / ^ with units: the result's unit. In order: no unit left (in/mm: a
// plain number); a unit of its own for SI units (V/ohm: A, V*A: W); the
// units written together (A*h: Ah, in*in: in^2, m/s); in base units.
static bool two_units(char op)
{
    char uy[UL], ux[UL];
    memcpy(uy, st.u[st.n - 2], UL);
    memcpy(ux, st.u[st.n - 1], UL);
    Dim y, x;
    if (!unit_of(uy, &y) || !unit_of(ux, &x)) return false;
    if (op == '%' || op == '^') {
        if (ux[0] && !no_kind(&x)) {
            werrstr(op == '%' ? "%%: the percentage %s can't have a unit" : "^: the power %s can't have a unit", stru(st.n - 1));
            return false;
        }
        st.s[st.n - 1] *= x.f;                     // in/mm: a plain number
        st.im[st.n - 1] *= x.f;
        if (op == '%') return arith(op) && setu(uy);
        if (st.im[st.n - 1] != 0) { werrstr("^: %s to a complex power has no unit", stru(st.n - 2)); return false; }
        double e = st.s[st.n - 1];
        char nu[UL];
        if (power_name(uy, e, nu)) return arith(op) && setu(nu);
        signed char d[7];
        for (int k = 0; k < 7; k++) {
            double p = y.d[k] * e;
            if (fabs(p - floor(p + 0.5)) > 1e-9 || fabs(p) > 99) { werrstr("^: %s to the power %s has no unit", uy, str(e)); return false; }
            d[k] = (signed char)floor(p + 0.5);
        }
        st.s[st.n - 2] *= y.f;
        st.im[st.n - 2] *= y.f;
        if (!arith(op)) return false;
        if (si_named(&st.s[st.n - 1], &st.im[st.n - 1], d, nu) || base_name(d, nu)) return setu(nu);
        werrstr("^: the unit is too long (at most %d characters): base gives it in base units", UL - 1);
        return false;
    }
    // * and /
    if (!ux[0]) return arith(op) && setu(uy);      // 2_in 3 *: 6_in
    if (!uy[0] && op == '*') return arith(op) && setu(ux);
    signed char d[7];
    for (int k = 0; k < 7; k++) d[k] = (signed char)(op == '*' ? y.d[k] + x.d[k] : y.d[k] - x.d[k]);
    char nu[UL];
    double ya = st.s[st.n - 2], yb = st.im[st.n - 2], xa = st.s[st.n - 1], xb = st.im[st.n - 1];
    bool coherent = pow10_exact(y.f) && pow10_exact(x.f) && !y.off && !x.off;
    static const signed char z[7] = {0};
    if (!memcmp(d, z, 7) || coherent) {            // in SI
        st.s[st.n - 2] *= y.f; st.im[st.n - 2] *= y.f;
        st.s[st.n - 1] *= x.f; st.im[st.n - 1] *= x.f;
        if (!arith(op)) return false;
        if (si_named(&st.s[st.n - 1], &st.im[st.n - 1], d, nu)) return setu(nu);
                                                   // no unit of its own: back as they were, written together below
        st.s[st.n - 1] = ya; st.im[st.n - 1] = yb;
        st.s[st.n] = xa; st.im[st.n] = xb;
        memcpy(st.u[st.n - 1], uy, UL); memcpy(st.u[st.n], ux, UL);
        st.n++;
    }
    // the units written together
    nu[0] = '\0';
    Dim t;
    if (op == '*' && !strcmp(uy, ux) && power_name(uy, 2, nu)) {}
    else if (op == '*' && strlen(uy) + strlen(ux) < UL && !strpbrk(uy, "*/^") && !strpbrk(ux, "*/^")) {
        int ly = (int)strlen(uy);                  // A h: Ah, W h: Wh
        memcpy(nu, uy, ly);
        memcpy(nu + ly, ux, strlen(ux) + 1);
        double f;
        if (token(nu, (int)strlen(nu), &f) < 0 || !unit_of(nu, &t) || memcmp(t.d, d, 7) || fabs(f / (y.f * x.f) - 1) > 1e-12) nu[0] = '\0';
    }
    if (!nu[0] && !uy[0] && power_name(ux, -1, nu)) {}   // 2 3_in /: 0.666666666667_in^-1
    else if (!nu[0] && strlen(uy) + strlen(ux) + 3 < UL) {
        char fx[UL];                               // a/(b*c) is a/b/c: the operators of x turned
        int k = 0;
        for (const char *p = ux; *p; p++) fx[k++] = *p == '*' ? '/' : *p == '/' ? '*' : *p;
        fx[k] = '\0';
        snprintf(nu, UL, "%s%c%s", uy[0] ? uy : "1", op, op == '/' ? fx : ux);
    }
    if (nu[0]) return arith(op) && setu(nu);
    st.s[st.n - 2] *= y.f; st.im[st.n - 2] *= y.f; // too long: in base units
    st.s[st.n - 1] *= x.f; st.im[st.n - 1] *= x.f;
    if (!base_name(d, nu)) { werrstr("%c: the unit would be too long (at most %d characters)", op, UL - 1); return false; }
    return arith(op) && setu(nu);
}

static bool two(char op)
{
    if (!need(2)) return false;
    if (op == '%' && !real(2)) return false;
    if (op == '+' || op == '-') {
        if (!alike()) return false;
        char u[UL];
        memcpy(u, st.u[st.n - 2], UL);
        return arith(op) && setu(u);
    }
    if (st.u[st.n - 2][0] || st.u[st.n - 1][0]) return two_units(op);
    return arith(op);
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

// A number as people write it: 3, -3, .5, 1.5e3 ("-" alone is a word);
// with an SI letter, 4.7k 10u 2.2M, or as on a resistor, 4k7 (the letter
// is the point); a word of bits, 0xff38 0b1010_0101 (_ to read it
// easier), ws bits at most. 1: a number (*kind: 'h' or 'b' if one of
// those); 0: not a number; -1: one that can't be, errstr says why.
static int number1(const char *w, double *v, char *kind = 0)
{
    const char *p = w;
    bool neg = *p == '-';
    if (*p == '-' || *p == '+') p++;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X' || p[1] == 'b' || p[1] == 'B')) {
        int base = p[1] == 'x' || p[1] == 'X' ? 16 : 2, nd = 0;
        uint64_t u = 0;
        bool over = false;
        for (p += 2; *p; p++) {
            if (*p == '_') continue;
            char c = *p >= 'A' && *p <= 'F' ? *p + 'a' - 'A' : *p;
            int h = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 99;
            if (h >= base) return 0;
            if (u >> (base == 16 ? 60 : 63)) over = true;
            u = u * base + h;
            nd++;
        }
        if (!nd) return 0;
        if (over || u > mask()) {
            if (st.ws == 64 || over) werrstr("%s: over 64 bits", w);
            else werrstr("%s: over %d bits (ws %d: more)", w, st.ws, st.ws == 32 ? 64 : st.ws * 2);
            return -1;
        }
        if (!exact(u, v)) { werrstr("%s: over 53 bits as a number: calc keeps a number as a double", w); return -1; }
        if (neg) *v = -*v;
        if (kind) *kind = base == 16 ? 'h' : 'b';
        return 1;
    }
    if (!((*p >= '0' && *p <= '9') || (*p == '.' && p[1] >= '0' && p[1] <= '9'))) return 0;
    char *e;
    *v = strtod(w, &e);
    if (*e == '\0') return 1;
    static const char si[] = "pnumkMG";
    static const double ten[] = {1e12, 1e9, 1e6, 1e3, 1e3, 1e6, 1e9};
    const char *s = strchr(si, *e);
    if (!s) return 0;
    int i = (int)(s - si);
    if (e[1]) {                                    // 4k7: 4.7k
        for (const char *q = e + 1; *q; q++) if (*q < '0' || *q > '9') return 0;
        for (const char *q = w; q < e; q++) if (*q == '.' || *q == 'e' || *q == 'E') return 0;
        char t[48];
        snprintf(t, sizeof(t), "%.*s.%s", (int)(e - w), w, e + 1);
        *v = strtod(t, 0);
    }
    *v = i < 4 ? *v / ten[i] : *v * ten[i];        // 47m: 47 / 1000, exact as typed
    return 1;
}

// Complex too (step 3b): 3+4j, 1k-1.59kj, 4j, -2.2kj, 1+j; polar 5@53.13
// (the angle in deg or rad). *im: the imaginary part (0 for a plain
// number). The parts are plain numbers as above, SI letters included.
static int number(const char *w, double *v, double *im, char *kind = 0)
{
    *im = 0;
    int len = strlen(w);
    const char *at = strchr(w, '@');
    if (!at && (len < 2 || (w[len - 1] != 'j' && w[len - 1] != 'J'))) return number1(w, v, kind);
    char a[48], b[48];
    if (len >= (int)sizeof(a)) return 0;
    double re, x;
    if (at) {                                      // 5@53.13
        snprintf(a, sizeof(a), "%.*s", (int)(at - w), w);
        snprintf(b, sizeof(b), "%s", at + 1);
        char k1 = 0, k2 = 0;
        if (number1(a, &re, &k1) != 1 || number1(b, &x, &k2) != 1 || k1 || k2) return 0;
        double c, s;
        cis(x, &c, &s);
        *v = re * c;
        *im = re * s;
        if (fabs(*v) < fabs(re) * 1e-15) *v = 0;
        if (fabs(*im) < fabs(re) * 1e-15) *im = 0;
        return 1;
    }
    // 3+4j: the sign that starts the imaginary part (not the first
    // character, nor an exponent's: 1e-3+2j)
    int split = -1;
    for (int i = len - 2; i > 0; i--)
        if ((w[i] == '+' || w[i] == '-') && w[i - 1] != 'e' && w[i - 1] != 'E') { split = i; break; }
    snprintf(a, sizeof(a), "%.*s", split < 0 ? 0 : split, w);
    snprintf(b, sizeof(b), "%.*s", len - 1 - (split < 0 ? 0 : split), w + (split < 0 ? 0 : split));
    re = 0;
    char k = 0;
    if (split > 0 && (number1(a, &re, &k) != 1 || k)) return 0;
    if (!b[0] || !strcmp(b, "+") || !strcmp(b, "-")) x = b[0] == '-' ? -1 : 1;   // 1+j
    else if (number1(b, &x, &k) != 1 || k) return 0;
    *v = re;
    *im = x;
    return 1;
}

// A number with a unit after '_' (step 4b): 5_V, 4k7_ohm, 3+4j_ohm,
// 9.81_m/s^2; *u: the unit ("" without one). Not for 0x and 0b (their _
// is a separator). As number(): 1, 0, or -1 with errstr.
static int numu(const char *w, double *v, double *im, char *u, char *kind = 0)
{
    u[0] = '\0';
    const char *us = strchr(w, '_');
    const char *p = w + (*w == '-' || *w == '+');
    if (!us || (p[0] == '0' && p[1] && strchr("xXbB", p[1]))) return number(w, v, im, kind);
    char nb[48];
    if (us - w >= (int)sizeof(nb)) return 0;
    snprintf(nb, sizeof(nb), "%.*s", (int)(us - w), w);
    int r = number(nb, v, im, kind);
    if (r != 1) return r;
    Dim d;
    if (strlen(us + 1) >= UL) { werrstr("%s: the unit is too long (at most %d characters)", w, UL - 1); return -1; }
    if (!us[1] || !unit_of(us + 1, &d)) {
        static char why[80];
        snprintf(why, sizeof(why), "%s", us[1] ? errstr() : "a unit after _ (5_V)");
        werrstr("%s: %s (calc help: units)", w, why);
        return -1;
    }
    memcpy(u, us + 1, strlen(us + 1) + 1);
    return 1;
}

// A word as calc takes it: lower case (DUP, IF), but a number as typed
// (m and M, milli and mega).
static void lower(char *p)
{
    const char *d = *p == '-' || *p == '+' ? p + 1 : p;
    if ((*d >= '0' && *d <= '9') || (*d == '.' && d[1] >= '0' && d[1] <= '9')) return;
    for (; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 'a' - 'A';
}

// The built-in words, for def: a program can't take their names, and
// its words must be these, numbers, names after sto/rcl, or programs.
static const char *const builtins[] = {
    "neg", "inv", "sq", "sqrt", "ln", "log", "exp", "pi", "sin", "cos", "tan",
    "asin", "acos", "atan", "deg", "rad", "dup", "drop", "swap", "over", "rot",
    "clear", "sto", "rcl", "purge", "help", "def", "q", "exit",
    // step 2b
    "if", "then", "else", "end", "for", "next", "while", "repeat", "do", "until",
    "lt", "le", "gt", "ge", "eq", "ne", "<", "<=", ">", ">=", "==", "!=",
    "and", "or", "not", "mod", "abs", "ip", "fp", "min", "max",
    // step 3a
    "step", "dec", "eng", "hex", "bin", "ws", "band", "bor", "bxor", "bnot", "shl", "shr",
    // step 3b
    "rect", "polar", "re", "im", "conj", "arg", "r2c", "c2r", "p2c",
    // step 4b
    "to", "base", "uval",
    // step 4a
    "[", "]", "size", "get", "put", "sum", "mean", "sdev", "sort", "cat", "dot", "cross", "pack", "unpack",
};

static bool builtin(const char *w)
{
    if (!w[1] && strchr("+-*/^%", w[0])) return true;
    for (const char *b : builtins)
        if (!strcmp(w, b)) return true;
    return false;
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
    "more        mod abs ip (integer part) fp (fraction part) min max\n"
    "tests       lt le gt ge eq ne: 1 (true) or 0 (false); and or not\n"
    "            (calc -i: also < <= > >= == !=; at the prompt < > are the shell's)\n"
    "numbers     4.7k 10u 2.2M (p n u m k M G), 4k7 as on a resistor, 0xff 0b1010\n"
    "shown as    dec (plain), eng (47m 4.7k), hex, bin; each stays until changed\n"
    "bits        hex and bin show a word of ws bits (ws 8, 16, 32, 64), unsigned\n"
    "            and signed: calc -200 hex gives 0xff38   65336   -200\n"
    "            band bor bxor bnot; shl shr (0x12 4 shl: shifted 4 bits)\n"
    "complex     3+4j 4j 1k-1.6kj, polar 5@53.13; + - * / ^ sq sqrt inv ln exp\n"
    "            abs arg re im conj; r2c (3 4: 3+4j) c2r p2c (5 53.13: 5@53.13)\n"
    "            shown as rect (3+4j) or polar (5@53.1301023542); -4 sqrt is 2j\n"
    "units       5_V 2k2_ohm / gives 2.27272727273_mA; 1_in to mm gives 25.4_mm;\n"
    "            98.6_degF to degC; base: in SI base units; uval: the number alone\n"
    "            V A ohm W J C F H S Hz N Pa T Wb  s min h d  m in ft mil L  g lb\n"
    "            bar psi eV Wh Ah  K degC degF mol cd; p n u m k M G c in front\n"
    "            (mA kHz uF cm); joined: m/s^2 kg*m^2; + - need the same kind\n"
    "vectors     [1 2 3] or [1,2,3]: + sqrt ... on each number ([1 2 3] 10 *);\n"
    "            size sum mean sdev sort cat (joins) dot cross abs (the length);\n"
    "            2 get; 2 9 put (the 2nd: 9); 1 2 3 3 pack, unpack: back\n"
    "\n"
    "memory: 8 numbers, each under a name you choose (a letter, then letters\n"
    "or digits, at most 11). sto <name> takes the top number and keeps it,\n"
    "rcl <name> puts a copy back on the stack, purge <name> forgets it.\n"
    "  calc 9.81 sto g     keep 9.81 as g (the stack: without it)\n"
    "  calc rcl g 2 *      19.62\n"
    "\n"
    "programs: def <name> <words...> makes a new word of the words after the\n"
    "name; it is used like sqrt, and kept in /fram/calc.prog. calc def: your\n"
    "programs; purge <name>: one away. If and loops, as the HP48 (a test: 0 is\n"
    "false), in programs and on a line; a line stops after 0.5 s:\n"
    "  if <test> then ... [else ...] end      <from> <to> for <name> ... next\n"
    "  while <test> repeat ... end            do ... until <test> end\n"
    "  <from> <to> for <name> ... <n> step    the counter n further (0.1, -1)\n"
    "  calc def c2f 9 * 5 / 32 +                Celsius to Fahrenheit\n"
    "  calc 37.5 c2f                            99.5\n"
    "  calc def par over over * rot rot + /     two resistors in parallel\n"
    "  calc 1000 470 par                        319.727891156\n"
    "  calc def fact 1 swap 1 swap for i i * next   5 fact: 120 (i: the counter)\n"
    "\n"
    "calc -i: a session; lines as above, the stack shown after each one;\n"
    "an empty line copies the top (dup); q or Ctrl-D: back to the prompt.\n";

static bool step(const char *in, const char *arg, bool *used, int depth);

// ---- if and loops (step 2b) ----

// (the first letter first: a loop asks this dozens of times a word)
static bool is(const char *w, const char *a) { return *w == *a && !strcmp(w, a); }
static bool named(const char *w) { return is(w, "sto") || is(w, "rcl") || is(w, "purge") || is(w, "for") || is(w, "ws") || is(w, "to"); }

// The words of a line or a program in lower case (DUP: dup), but a
// number as typed, and the unit after `to` (to mV).
static void lower_words(char **w, int nw)
{
    for (int i = 0; i < nw; i++)
        if (!(i > 0 && is(w[i - 1], "to"))) lower(w[i]);
}
static const char *after(const char *p) { return p + strlen(p) + 1; }

// The word that ends the structure opened before p (if/while/do: end, for:
// next), or else/end for an if's then: from p on, the first `a` (or `b`)
// not inside a structure opened after p. The words were checked, so it's
// there.
static const char *skip(const char *p, const char *lim, const char *a, const char *b)
{
    int depth = 0;
    for (; p < lim; p = after(p)) {
        if (depth == 0 && (is(p, a) || (b && is(p, b)))) return p;
        if (is(p, "if") || is(p, "while") || is(p, "do") || is(p, "for")) depth++;
        else if (is(p, "end") || is(p, "next") || is(p, "step")) depth--;
        if (named(p)) p = after(p);                // its name isn't a word
    }
    return lim;
}

// A vector's words from w[k], its "[", on: where its "]" is, 0 (errstr)
// if something other than numbers is inside.
static int check_vec(char **w, int nw, int k)
{
    int from = k;
    for (k++; k < nw && !is(w[k], "]"); k++) {
        double v, vi;
        char u[UL];
        if (is(w[k], "[")) { werrstr("[: a vector holds numbers, not vectors (no matrices)"); return 0; }
        int r = numu(w[k], &v, &vi, u);            // -1: run() says why (ws may change before it)
        if (r == 0) { werrstr("[: '%s' isn't a number (3 pack: a vector of the top 3)", w[k]); return 0; }
        if (r > 0 && u[0]) { werrstr("[: %s: units go on numbers, not in a vector", w[k]); return 0; }
    }
    if (k == nw) { werrstr("'[' without ']'"); return 0; }
    if (k == from + 1) { werrstr("[]: a vector has at least one number"); return 0; }
    if (k + 1 < nw && w[k + 1][0] == '_') { werrstr("]%s: units go on numbers, not on a vector", w[k + 1]); return 0; }
    return k;
}

// The structure of a line's or a program's words, before any is done:
// every if has its then and end, every for its name and next, ...; the
// for names are new. In a def (prog: its name) every word must be known
// now: a number, a word of calc's, a program, a for's name in reach.
static bool check(char **w, int nw, const char *prog_name)
{
    struct { char type; const char *word; const char *name; } open[NCTL];
    int n = 0;
    // what each open structure waits for, by type: i(f) t(hen) e(lse) w(hile) r(epeat) d(o) u(ntil) f(or)
    static const char wants[] = "i then\0t else or end\0e end\0w repeat\0r end\0d until\0u end\0f next or step\0";
    for (int k = 0; k < nw; k++) {
        const char *x = w[k];
        char top = n ? open[n - 1].type : 0;
        const char *misplaced = 0;                      // the word expected instead, if x is wrong here
        if (is(x, "if") || is(x, "while") || is(x, "do") || is(x, "for")) {
            if (n == NCTL) { werrstr("'%s': more than %d if/for/while/do inside each other", x, NCTL); return false; }
            open[n].type = x[0] == 'i' ? 'i' : x[0] == 'w' ? 'w' : x[0] == 'd' ? 'd' : 'f';
            open[n].word = x;
            open[n].name = 0;
            if (x[0] == 'f') {
                const char *nm = k + 1 < nw ? w[k + 1] : 0;
                int i;
                if (!nm) { werrstr("for: needs a name after it (for i)"); return false; }
                if (!valid_name(nm)) { werrstr("for %s: a name is a letter, then letters or digits, at most %d", nm, NAME_LEN - 1); return false; }
                if (builtin(nm)) { werrstr("for %s: that's a word of calc's own", nm); return false; }
                if (find_prog(nm) >= 0 || (prog_name && is(nm, prog_name))) { werrstr("for %s: that's a program's name", nm); return false; }
                if (lookup(nm, &i)) { werrstr("for %s: that's a stored number's name", nm); return false; }
                for (int j = 0; j < n; j++)
                    if (open[j].name && is(open[j].name, nm)) { werrstr("for %s: already the name of the for around it", nm); return false; }
                open[n].name = nm;
                k++;
            }
            n++;
            continue;
        }
        if (is(x, "then"))        { if (top == 'i') { open[n - 1].type = 't'; continue; } misplaced = "then"; }
        else if (is(x, "else"))   { if (top == 't') { open[n - 1].type = 'e'; continue; } misplaced = "else"; }
        else if (is(x, "repeat")) { if (top == 'w') { open[n - 1].type = 'r'; continue; } misplaced = "repeat"; }
        else if (is(x, "until"))  { if (top == 'd') { open[n - 1].type = 'u'; continue; } misplaced = "until"; }
        else if (is(x, "end"))    { if (top == 't' || top == 'e' || top == 'r' || top == 'u') { n--; continue; } misplaced = "end"; }
        else if (is(x, "next") || is(x, "step")) { if (top == 'f') { n--; continue; } misplaced = x[0] == 'n' ? "next" : "step"; }
        if (is(x, "[")) { if (!(k = check_vec(w, nw, k))) return false; continue; }
        if (is(x, "]")) { werrstr("']' without '[' before it"); return false; }
        if (misplaced) {
            if (!top) {
                static const char *const opener[][2] = {{"then", "if"}, {"else", "if ... then"}, {"repeat", "while"},
                                                        {"until", "do"}, {"end", "if, while or do"}, {"next", "for"}, {"step", "for"}};
                for (auto &o : opener)
                    if (is(misplaced, o[0])) { werrstr("'%s' without '%s' before it", x, o[1]); return false; }
            }
            for (const char *p = wants; *p; p += strlen(p) + 1)
                if (*p == top) { werrstr("'%s' where '%s' was expected (after '%s')", x, p + 2, open[n - 1].word); return false; }
        }
        if (is(x, "to") && k + 1 < nw) {
            Dim d;
            if (strlen(w[k + 1]) >= UL) { werrstr("to %s: the unit is too long (at most %d characters)", w[k + 1], UL - 1); return false; }
            if (!unit_of(w[k + 1], &d)) {
                static char why[80];
                snprintf(why, sizeof(why), "%s", errstr());
                werrstr("to %s: %s (calc help: units)", w[k + 1], why);
                return false;
            }
        }
        if (is(x, "sto") || is(x, "rcl") || is(x, "purge") || is(x, "ws") || is(x, "to")) { k++; continue; }
        if (!prog_name) continue;                  // a line: its words are tried as they come
        double v, vi;
        char u[UL];
        int r = numu(x, &v, &vi, u);
        if (r < 0) return false;
        if (r || builtin(x)) continue;
        bool loopname = false;
        for (int j = 0; j < n; j++) if (open[j].name && is(open[j].name, x)) loopname = true;
        if (loopname) continue;
        if (is(x, prog_name)) { werrstr("a program can't use itself"); return false; }
        if (find_prog(x) < 0) { werrstr("'%s': not a number, a word calc knows, or a program", x); return false; }
    }
    if (n) {
        static const char *const closer[] = {"i then", "t end", "e end", "w repeat", "r end", "d until", "u end", "f next or step"};
        for (const char *c : closer)
            if (c[0] == open[n - 1].type) { werrstr("'%s' without '%s'", open[n - 1].word, c + 2); return false; }
    }
    return true;
}

// The time: a line may run LIMIT_US (checked every 256 words: cheap).
static bool in_time(void)
{
    if ((++steps & 255) || to_us_since_boot(get_absolute_time()) < deadline) return true;
    werrstr("stopped after %d.%d s (a loop that doesn't end?)", LIMIT_US / 1000000, LIMIT_US / 100000 % 10);
    return false;
}

static bool step(const char *in, const char *arg, bool *used, int depth);

// ---- step 4a: vectors (2026-12-19) ----
// [1 2 3]: one type for lists and vectors, worked number by number (Leon:
// the HP48's + joins two lists but adds two vectors; here cat joins).

// The top k levels are numbers; false (errstr) if one is a vector.
static bool novec(int k)
{
    for (int i = st.n - k; i < st.n; i++)
        if (i >= 0 && st.vl[i]) { werrstr("%s: not for a vector (of %d numbers)", word, st.vl[i]); return false; }
    return true;
}

static bool needvec(int i)
{
    if (st.vl[i]) return true;
    werrstr("%s: needs a vector ([1 2 3]), not %s", word, stru(i));
    return false;
}

// The vectors still on the stack or under a name to the front of the pool.
static void gc(void)
{
    int to = 0;
    for (int from = 0;;) {
        int off = POOL, len = 0;                   // the next one in use
        for (int i = 0; i < st.n + st.nvars; i++) {
            int l = i < st.n ? st.vl[i] : st.vvl[i - st.n];
            double o = i < st.n ? st.s[i] : st.val[i - st.n];
            if (l && o >= from && o < off) { off = (int)o; len = l; }
        }
        if (!len) break;
        memmove(&st.pre[to], &st.pre[off], len * sizeof(double));
        memmove(&st.pim[to], &st.pim[off], len * sizeof(double));
        for (int i = 0; i < st.n; i++) if (st.vl[i] && st.s[i] == off) st.s[i] = to;
        for (int i = 0; i < st.nvars; i++) if (st.vvl[i] && st.val[i] == off) st.val[i] = to;
        to += len;
        from = off + len;
    }
    st.npool = to;
}

// Room for len numbers: where, or -1 (errstr). It may move the others.
static int alloc(int len)
{
    if (st.npool + len > POOL) gc();
    if (st.npool + len > POOL) {
        werrstr("%s: no room for %d numbers more: %d of %d in use (all vectors together)", word, len, st.npool, POOL);
        return -1;
    }
    st.npool += len;
    return st.npool - len;
}

// Is level i, one of the top k, the only one with its numbers (the other
// k not counted)? Then the result may go over them.
static bool own(int i, int k)
{
    for (int j = 0; j < st.n - k; j++) if (st.vl[j] && st.s[j] == st.s[i]) return false;
    for (int j = 0; j < st.nvars; j++) if (st.vvl[j] && st.val[j] == st.s[i]) return false;
    return true;
}

// Room for a result of len numbers made from the top k levels.
static int room(int k, int len)
{
    for (int i = st.n - k; i < st.n; i++) if (st.vl[i] == len && own(i, k)) return (int)st.s[i];
    return alloc(len);
}

// "[" 1 2 3 "]": *p from the first number to past the "]" (check() saw
// that they are numbers).
static bool literal(const char **p, int depth)
{
    int n = 0;
    const char *q = *p;
    for (; !is(q, "]"); q = after(q)) n++;
    int off = alloc(n);
    if (off < 0) return false;
    q = *p;
    for (int i = 0; i < n; i++, q = after(q)) {
        char kind = 0;
        if (number(q, &st.pre[off + i], &st.pim[off + i], &kind) < 0) return false;
        if (!std::isfinite(st.pre[off + i]) || !std::isfinite(st.pim[off + i])) { werrstr("[: %s is too large", q); return false; }
        if (kind && depth == 0) st.disp = kind;
    }
    *p = after(q);
    return pushv(off, n);
}

// The word w (of k numbers) for every number of the vectors it stands
// on; a plain number goes with each ([1 2 3] 10 *).
static bool map(const char *w, int k, int depth)
{
    if (!need(k)) return false;
    for (int i = st.n - k; i < st.n; i++)
        if (st.u[i][0]) { werrstr("%s: %s: units go on numbers, not on vectors (uval drops it)", w, stru(i)); return false; }
    int l[2] = {k == 2 ? st.vl[st.n - 2] : 0, st.vl[st.n - 1]};
    if (l[0] && l[1] && l[0] != l[1]) { werrstr("%s: vectors of %d and %d numbers: must be the same", w, l[0], l[1]); return false; }
    int len = l[0] ? l[0] : l[1];
    int to = room(k, len);
    if (to < 0) return false;
    double re[2], im[2];                           // a number, or where the vector is
    for (int j = 2 - k; j < 2; j++) { re[j] = st.s[st.n - 2 + j]; im[j] = st.im[st.n - 2 + j]; }
    st.n -= k;
    for (int i = 0; i < len; i++) {
        for (int j = 2 - k; j < 2; j++)
            if (!(l[j] ? pushz(st.pre[(int)re[j] + i], st.pim[(int)re[j] + i]) : pushz(re[j], im[j]))) return false;
        bool used;
        if (!step(w, 0, &used, depth) || !in_time()) return false;
        word = w;
        popz(&st.pre[to + i], &st.pim[to + i]);
    }
    return pushv(to, len);
}

// A number for get and put: which one of len, from 1.
static bool which_one(int lev, int len, int *i)
{
    double x = st.s[lev];
    if (st.vl[lev] || st.u[lev][0] || st.im[lev] != 0 || x != floor(x) || x < 1 || x > len) {
        if (st.vl[lev]) werrstr("%s: which one? a number from 1 to %d, not a vector", word, len);
        else werrstr("%s: %s: the vector's numbers are 1 to %d", word, stru(lev), len);
        return false;
    }
    *i = (int)x - 1;
    return true;
}

// Two vectors, or a number and a vector, one after the other.
static bool cat(void)
{
    int a = st.n - 2, b = st.n - 1;
    for (int i = a; i <= b; i++)
        if (st.u[i][0]) { werrstr("cat: %s: units go on numbers, not in a vector (uval drops it)", stru(i)); return false; }
    int la = st.vl[a] ? st.vl[a] : 1, lb = st.vl[b] ? st.vl[b] : 1;
    gc();
    int off;
    bool mine = st.vl[a] && own(a, 2);
    if (mine && st.vl[b] && own(b, 2) && st.s[b] == st.s[a] + la) off = (int)st.s[a];   // already so in the pool
    else {
        bool grow = mine && !st.vl[b] && st.s[a] + la == st.npool;   // the last one: one more behind it
        int got = alloc(grow ? 1 : la + lb);
        if (got < 0) return false;
        off = grow ? (int)st.s[a] : got;
        for (int i = grow ? la : 0; i < la + lb; i++) {
            int lev = i < la ? a : b, j = i < la ? i : i - la;
            st.pre[off + i] = st.vl[lev] ? st.pre[(int)st.s[lev] + j] : st.s[lev];
            st.pim[off + i] = st.vl[lev] ? st.pim[(int)st.s[lev] + j] : st.im[lev];
        }
    }
    st.n -= 2;
    return pushv(off, la + lb);
}

// The k in a list like "1neg 2+ ": how many numbers w takes; 0: not in it.
// By hand, in one pass: every word of a loop comes here.
static int takes(const char *list, const char *w)
{
    for (const char *p = list; *p;) {
        int k = *p++ - '0';
        const char *q = w;
        while (*q && *q == *p) { q++; p++; }
        if (!*q && *p == ' ') return k;
        while (*p++ != ' ') { }
    }
    return 0;
}

// w if a vector is in it: the vector words, and the others on a vector.
// *done: it was one of those (the result says if it went well).
static bool vec_step(const char *w, int depth, bool *done)
{
    *done = true;
    int top = st.n - 1;
    int k = !w[1] ? 0 : takes("1size 1sum 1mean 1sdev 1sort 1unpack 2get 2dot 2cross 2cat 3put 1pack ", w);
    if (k) {
        if (!need(k)) return false;
        if (is(w, "cat")) return cat();
        if (is(w, "pack")) {                       // 1 2 3 3 pack: [1 2 3]
            double c = st.s[top];
            if (!novec(1) || !nounit(1) || !real(1)) return false;
            if (c != floor(c) || c < 1) { werrstr("pack: %s: how many numbers? 1 or more", str(c)); return false; }
            if (c > top) { werrstr("pack: %s numbers, the stack has %d under it", str(c), top); return false; }
            int n = (int)c;
            for (int i = top - n; i < top; i++) {
                if (st.vl[i]) { werrstr("pack: a vector holds numbers, not vectors (cat joins two)"); return false; }
                if (st.u[i][0]) { werrstr("pack: %s: units go on numbers, not in a vector (uval drops it)", stru(i)); return false; }
            }
            int off = alloc(n);
            if (off < 0) return false;
            for (int i = 0; i < n; i++) { st.pre[off + i] = st.s[top - n + i]; st.pim[off + i] = st.im[top - n + i]; }
            st.n -= n + 1;
            return pushv(off, n);
        }
        int v = st.n - k, len = st.vl[v], i;
        if (!needvec(v)) return false;
        int off = (int)st.s[v];
        if (is(w, "size")) { st.n--; return push(len); }
        if (is(w, "get")) {
            if (!which_one(top, len, &i)) return false;
            st.n -= 2;
            return pushz(st.pre[off + i], st.pim[off + i]);
        }
        if (is(w, "put")) {                        // [1 2 3] 2 9 put: [1 9 3]
            if (!which_one(top - 1, len, &i) || !novec(1) || !nounit(1)) return false;
            int to = room(3, len);
            if (to < 0) return false;
            off = (int)st.s[v];                    // room() may have moved it
            memmove(&st.pre[to], &st.pre[off], len * sizeof(double));
            memmove(&st.pim[to], &st.pim[off], len * sizeof(double));
            st.pre[to + i] = st.s[top];
            st.pim[to + i] = st.im[top];
            st.n -= 3;
            return pushv(to, len);
        }
        if (is(w, "unpack")) {                     // [1 2 3] unpack: 1 2 3 3 (pack: back again)
            if (st.n + len > DEPTH) { werrstr("unpack: %d numbers and how many: the stack has room for %d", len, DEPTH - st.n + 1); return false; }
            st.n--;
            for (i = 0; i < len; i++) if (!pushz(st.pre[off + i], st.pim[off + i])) return false;
            return push(len);
        }
        if (is(w, "dot") || is(w, "cross")) {
            if (!needvec(top)) return false;
            int lx = st.vl[top], b = (int)st.s[top];
            if (w[0] == 'c' && (len != 3 || lx != 3)) { werrstr("cross: vectors of 3 numbers, not %d and %d", len, lx); return false; }
            if (len != lx) { werrstr("dot: vectors of %d and %d numbers: must be the same", len, lx); return false; }
            double re[3] = {0}, im[3] = {0};
            for (i = 0; i < (w[0] == 'c' ? 6 : len); i++) {   // cross: each of 3 is two products
                int r = w[0] == 'd' ? 0 : i % 3;
                int p = w[0] == 'd' ? i : i < 3 ? (r + 1) % 3 : (r + 2) % 3;
                int q = w[0] == 'd' ? i : i < 3 ? (r + 2) % 3 : (r + 1) % 3;
                double sg = w[0] == 'c' && i >= 3 ? -1 : 1;
                const double *x = st.pre, *y = st.pim;
                re[r] += sg * (x[off + p] * x[b + q] - y[off + p] * y[b + q]);
                im[r] += sg * (x[off + p] * y[b + q] + y[off + p] * x[b + q]);
            }
            if (w[0] == 'd') { st.n -= 2; return pushz(re[0], im[0]); }
            int to = room(2, 3);
            if (to < 0) return false;
            for (i = 0; i < 3; i++) {
                if (!std::isfinite(re[i]) || !std::isfinite(im[i])) { werrstr("cross: no result (too large)"); return false; }
                st.pre[to + i] = re[i]; st.pim[to + i] = im[i];
            }
            st.n -= 2;
            return pushv(to, 3);
        }
        if (is(w, "sdev") || is(w, "sort"))        // an order, a spread: plain numbers only
            for (i = 0; i < len; i++)
                if (st.pim[off + i] != 0) { werrstr("%s: not for complex numbers (%s): abs, re or im first", w, strz(st.pre[off + i], st.pim[off + i])); return false; }
        if (is(w, "sort")) {                       // the smallest first
            int to = room(1, len);
            if (to < 0) return false;
            off = (int)st.s[v];
            for (i = 0; i < len; i++) {            // one by one into its place
                double x = st.pre[off + i];
                int j = i;
                for (; j > 0 && st.pre[to + j - 1] > x; j--) st.pre[to + j] = st.pre[to + j - 1];
                st.pre[to + j] = x;
                st.pim[to + i] = 0;
            }
            st.n--;
            return pushv(to, len);
        }
        double re = 0, im = 0;                     // sum, mean, sdev
        for (i = 0; i < len; i++) { re += st.pre[off + i]; im += st.pim[off + i]; }
        if (is(w, "sdev")) {                       // of a sample (n - 1), as the HP48
            if (len < 2) { werrstr("sdev: needs two numbers or more"); return false; }
            double m = re / len, q = 0;
            for (i = 0; i < len; i++) q += (st.pre[off + i] - m) * (st.pre[off + i] - m);
            st.n--;
            return push(sqrt(q / (len - 1)));
        }
        st.n--;
        return is(w, "sum") ? pushz(re, im) : pushz(re / len, im / len);
    }
    bool v1 = st.n >= 1 && st.vl[top], v2 = st.n >= 2 && st.vl[top - 1];
    if (!v1 && !v2) { *done = false; return true; }   // plain numbers, mostly: no more lists
    if (v1 && is(w, "abs")) {                      // [3 4] abs: 5, the length
        double h = 0;
        for (int i = 0; i < st.vl[top]; i++) h = hypot(h, hypot(st.pre[(int)st.s[top] + i], st.pim[(int)st.s[top] + i]));
        st.n--;
        return push(h);
    }
    if ((v1 || v2) && (is(w, "eq") || is(w, "ne") || is(w, "==") || is(w, "!="))) {   // all the same?
        if (!need(2)) return false;
        bool same = st.vl[top] == st.vl[top - 1];
        for (int i = 0; same && i < st.vl[top]; i++) {
            int a = (int)st.s[top - 1] + i, b = (int)st.s[top] + i;
            same = st.pre[a] == st.pre[b] && st.pim[a] == st.pim[b];
        }
        st.n -= 2;
        return push(same == (w[0] == 'e' || w[0] == '='));
    }
    k = takes("2+ 2- 2* 2/ 2^ 2% 2mod 2min 2max 1neg 1inv 1sq 1sqrt 1ln 1log 1exp 1sin 1cos 1tan 1asin 1acos 1atan "
              "1ip 1fp 1re 1im 1conj 1arg 2r2c 2p2c 2band 2bor 2bxor 1bnot 2shl 2shr ", w);
    if (k && (v1 || (k == 2 && v2))) return map(w, k, depth);
    k = takes("2lt 2le 2gt 2ge 2< 2<= 2> 2>= 2and 2or 1not 1to 1base 1uval 1c2r ", w);
    if (k && (v1 || v2)) { if (!novec(k)) return false; }
    *done = false;
    return true;
}

// Words packed one after the other ("over\0over\0*\0"), from p up to lim,
// as if typed, if and loops included. depth: inside how many programs.
static bool run(const char *p, const char *lim, int depth)
{
    int base = nctl;
    bool ok = true;
    while (ok && p < lim) {
        const char *x = p, *next = after(p);
        const char *arg = next < lim ? next : 0;
        word = x;
        if (!(ok = in_time())) break;
        Ctl *top = nctl > base ? &ctl[nctl - 1] : 0;
        if (is(x, "if") || is(x, "while") || is(x, "do")) {
            if (nctl == NCTL) { werrstr("%s: more than %d if/for/while/do open at once", x, NCTL); ok = false; break; }
            ctl[nctl].type = x[0];
            ctl[nctl].start = next;                // while/do: back to here
            ctl[nctl++].name = 0;
        } else if (is(x, "then") || is(x, "repeat")) {
            if (!(ok = need(1)) || !(ok = novec(1))) break;
            double tr, ti;
            popz(&tr, &ti);
            if (tr == 0 && ti == 0) {              // false: on after else, or after end
                const char *q = skip(next, lim, x[0] == 't' ? "else" : "end", x[0] == 't' ? "end" : 0);
                if (is(q, "end")) nctl--;
                next = after(q);
            }
        } else if (is(x, "else")) {                // the then part is done
            next = after(skip(next, lim, "end", 0));
            nctl--;
        } else if (is(x, "end")) {
            if (top->type == 'w') next = top->start;
            else if (top->type == 'd') {
                if (!(ok = need(1)) || !(ok = novec(1))) break;
                double tr, ti;
                popz(&tr, &ti);
                if (tr == 0 && ti == 0) next = top->start; else nctl--;
            } else nctl--;
        } else if (is(x, "for")) {
            if (!(ok = need(2)) || !(ok = novec(2)) || !(ok = real(2))) break;
            double to = pop(), from = pop();
            next = after(arg);                     // past the name
            const char *close = skip(next, lim, "next", "step");
            if (is(close, "next") && from > to) next = after(close);   // not even once
            else {                                 // ... step: at least once, as the HP48
                if (nctl == NCTL) { werrstr("for: more than %d if/for/while/do open at once", NCTL); ok = false; break; }
                Ctl *c = &ctl[nctl++];
                c->type = 'f'; c->start = next; c->name = arg; c->i = from; c->to = to; c->from = from; c->k = 0;
            }
        } else if (is(x, "next")) {
            if (++top->i <= top->to) next = top->start; else nctl--;
        } else if (is(x, "step")) {               // <n> step: the counter n further
            if (!(ok = need(1)) || !(ok = novec(1)) || !(ok = real(1))) break;
            double inc = pop();
            if (inc == 0) { werrstr("step: 0 (the loop would never end)"); ok = false; break; }
            top->i = top->from + ++top->k * inc;   // counted, not added up: 0.1 ten times is 1
            double slack = fabs(inc) * 1e-9;
            if (inc > 0 ? top->i <= top->to + slack : top->i >= top->to - slack) next = top->start;
            else nctl--;
        } else if (is(x, "[")) {
            ok = literal(&next, depth);
        } else if (!is(x, "until")) {
            const Ctl *loop = 0;                   // a for's name: its counter
            for (int j = nctl - 1; j >= base && !loop; j--)
                if (ctl[j].name && is(ctl[j].name, x)) loop = &ctl[j];
            if (loop) ok = push(loop->i);
            else {
                bool used;
                ok = step(x, arg, &used, depth);
                if (used) next = after(arg);
            }
        }
        p = next;
    }
    nctl = base;
    return ok;
}

// A program's words, as if typed; a mistake inside says the program's
// name in front: "hyp: sqrt: a negative number (-7)".
static bool run_prog(int p, int depth)
{
    if (depth >= DEEP) { werrstr("%s: too deep (a program using itself?)", prog[p].name); return false; }
    const char *lim = prog[p].body;
    for (int k = 0; k < prog[p].nwords; k++) lim = after(lim);
    if (run(prog[p].body, lim, depth + 1)) return true;
    static char why[120];
    snprintf(why, sizeof(why), "%s", errstr());
    if (strncmp(why, prog[p].name, strlen(prog[p].name)) || why[strlen(prog[p].name)] != ':')
        werrstr("%s: %s", prog[p].name, why);
    return false;
}

// Words in a line's buffer, packed where they are ("a\0b\0..."): each
// moves only towards the front. The end returned.
static char *pack(char **w, int nw)
{
    char *body = w[0];
    int n = 0;
    for (int k = 0; k < nw; k++) {
        int l = strlen(w[k]);
        memmove(body + n, w[k], l + 1);
        n += l + 1;
    }
    return body + n;
}

// One word; false with errstr set on a mistake. arg: the word after it;
// *used: it was used too (sto/rcl's name). depth: inside how many programs.
static bool step(const char *in, const char *arg, bool *used, int depth)
{
    char w[40];
    int len = strlen(in);
    if (len >= (int)sizeof(w)) { werrstr("'%.20s...': too long for a word or a number", in); return false; }
    memcpy(w, in, len + 1);
    lower(w);
    word = w;
    *used = false;
    double x, xi;
    char kind = 0, nu[UL];
    bool op = !w[1] && strchr("+-*/^%", w[0]);
    nu[0] = '\0';
    int r = op || (w[0] >= 'a' && w[0] <= 'z') ? 0 // sq, +: no number starts so
            : numu(in, &x, &xi, nu, &kind);        // as typed: 2.2M, 3+4J, 5_mV
    if (r < 0) return false;
    if (r) {
        if (kind && depth == 0) st.disp = kind;   // 0xff38 typed: shown in hex (a program's: not)
        return pushu(x, xi, nu);
    }
    bool done;                                     // vectors (step 4a)
    bool fine = vec_step(w, depth, &done);
    if (done || !fine) return fine;
    // words for plain numbers only (step 4b): a unit is dropped with uval first
    static const char plainonly[] = "1sin 1cos 1tan 1asin 1acos 1atan 1ln 1log 1exp 2and 2or 1not "
                                    "2band 2bor 2bxor 1bnot 2shl 2shr ";
    // (the lists only if the top two have one: a loop's words are mostly plain)
    int t = st.n - 1;
    int k = (t >= 0 && st.u[t][0]) || (t > 0 && st.u[t - 1][0]) ? takes(plainonly, w) : 0;
    if (k && (!need(k) || !nounit(k))) return false;
    const char *u1 = st.n ? st.u[st.n - 1] : "";  // the top's unit, for the words that keep it
    memcpy(nu, u1, strlen(u1) + 1);
    if (is(w, "to")) {                        // 1_in to mm: 25.4_mm
        if (!arg) { werrstr("to: needs a unit after it (1_in to mm)"); return false; }
        *used = true;
        if (!need(1)) return false;
        Dim a, b;
        if (strlen(arg) >= UL) { werrstr("to %s: the unit is too long (at most %d characters)", arg, UL - 1); return false; }
        if (!unit_of(arg, &b)) {
            static char why[80];
            snprintf(why, sizeof(why), "%s", errstr());
            werrstr("to %s: %s (calc help: units)", arg, why);
            return false;
        }
        if (!nu[0]) { werrstr("to %s: %s has no unit (%s_%s: with one)", arg, stru(st.n - 1), stru(st.n - 1), arg); return false; }
        if (!unit_of(nu, &a)) return false;
        if (!same_kind(&a, &b)) { werrstr("to %s: %s and %s aren't the same kind of unit", arg, nu, arg); return false; }
        popz(&x, &xi);
        return pushu((x * a.f + a.off - b.off) / b.f, xi * a.f / b.f, arg);   // degC and degF: with their offsets
    }
    if (is(w, "base") || is(w, "uval")) {   // 25.4_mm: 0.0254_m, or 25.4
        if (!need(1)) return false;
        Dim a;
        if (!unit_of(nu, &a)) return false;
        popz(&x, &xi);
        if (w[0] == 'u') return pushz(x, xi);
        char b[UL];
        base_name(a.d, b);                         // fits: the longest is kg*m^2/s^3/A
        return pushu(x * a.f + a.off, xi * a.f, b);
    }
    if (nu[0] && (is(w, "inv") || is(w, "sq"))) {   // as 1 x / and x x *
        if (st.n == DEPTH) { werrstr("%s: the stack is full (%d levels)", w, DEPTH); return false; }
        if (w[1] == 'n') { swapl(st.n - 1, st.n); st.s[st.n - 1] = 1; st.im[st.n - 1] = 0; st.u[st.n - 1][0] = '\0'; }
        else { st.s[st.n] = st.s[st.n - 1]; st.im[st.n] = st.im[st.n - 1]; memcpy(st.u[st.n], nu, UL); }
        st.n++;
        return two(w[1] == 'n' ? '/' : '*');
    }
    if (nu[0] && is(w, "sqrt")) {             // 4_m^2: 2_m; 9_V^2: 3_V
        char su[UL];
        Dim a;
        signed char d[7];
        bool si = !power_name(nu, 0.5, su);
        if (si) {
            if (!unit_of(nu, &a)) return false;
            for (int k = 0; k < 7; k++) {
                if (a.d[k] % 2) { werrstr("sqrt: %s has no square root as a unit", nu); return false; }
                d[k] = (signed char)(a.d[k] / 2);
            }
            st.s[st.n - 1] *= a.f; st.im[st.n - 1] *= a.f;
        }
        st.u[st.n - 1][0] = '\0';
        if (!step("sqrt", 0, used, depth)) return false;
        if (si && !si_named(&st.s[st.n - 1], &st.im[st.n - 1], d, su) && !base_name(d, su)) { werrstr("sqrt: the unit would be too long"); return false; }
        return setu(su);
    }
    // words with no complex meaning: their numbers must be plain
    static const char realonly[] = "1sin 1cos 1tan 1asin 1acos 1atan 2lt 2le 2gt 2ge 2< 2<= 2> 2>= "
                                   "2and 2or 1not 2mod 1ip 1fp 2min 2max 2band 2bor 2bxor 1bnot 2shl 2shr ";
    k = (t >= 0 && st.im[t] != 0) || (t > 0 && st.im[t - 1] != 0) ? takes(realonly, w) : 0;
    if (k && (!need(k) || !real(k))) return false;
    if (op) return two(w[0]);
    if (is(w, "neg")) { if (!need(1)) return false; popz(&x, &xi); return pushu(-x, -xi, nu); }
    if (is(w, "inv")) {
        if (!need(1)) return false;
        if (st.s[st.n - 1] == 0 && st.im[st.n - 1] == 0) { werrstr("inv: 1/0, division by zero"); return false; }
        popz(&x, &xi);
        double m = x * x + xi * xi;
        return xi == 0 ? push(1 / x) : pushz(x / m, -xi / m);
    }
    if (is(w, "sq")) { if (!need(1)) return false; popz(&x, &xi); return pushz(x * x - xi * xi, 2 * x * xi); }
    if (is(w, "sqrt")) {                      // -4 sqrt: 2j, as the HP48
        if (!need(1)) return false;
        popz(&x, &xi);
        if (xi == 0) return x >= 0 ? push(sqrt(x)) : pushz(0, sqrt(-x));
        double m = hypot(x, xi);
        return pushz(sqrt((m + x) / 2), (xi < 0 ? -1 : 1) * sqrt((m - x) / 2));
    }
    if (is(w, "ln") || is(w, "log")) {   // of a negative or complex number: complex
        if (!need(1)) return false;
        if (st.s[st.n - 1] == 0 && st.im[st.n - 1] == 0) { werrstr("%s: 0 has no logarithm", w); return false; }
        popz(&x, &xi);
        double k = w[1] == 'n' ? 1 : 1 / log(10.0);
        if (xi == 0 && x > 0) return push(w[1] == 'n' ? log(x) : log10(x));
        return pushc(log(hypot(x, xi)) * k, atan2(xi, x) * k);   // the angle in radians, always
    }
    if (is(w, "exp")) {
        if (!need(1)) return false;
        popz(&x, &xi);
        if (xi == 0) return push(exp(x));
        double m = exp(x);
        return pushc(m * cos(xi), m * sin(xi));
    }
    if (is(w, "rect") || is(w, "polar")) { st.polar = w[0] == 'p'; return true; }
    if (is(w, "re") || is(w, "im") || is(w, "conj") || is(w, "arg")) {
        if (!need(1)) return false;
        popz(&x, &xi);
        if (w[0] == 'c') return pushu(x, -xi, nu);
        if (w[0] == 'a') { double a = atan2(xi, x); return push(st.rad ? a : a * 180 / PI); }
        return pushu(w[0] == 'r' ? x : xi, 0, nu);
    }
    if (is(w, "r2c") || is(w, "p2c")) {  // 3 4 r2c: 3+4j; 5 53.13 p2c: 5@53.13
        if (!need(2) || !real(2)) return false;
        if (w[0] == 'r' ? !alike() : !nounit(1)) return false;   // 3_V 4_V r2c: 3+4j_V; the angle plain
        char yu[UL];
        memcpy(yu, st.u[st.n - 2], UL);
        double y;
        x = pop(); y = pop();
        if (w[0] == 'r') return pushu(y, x, yu);
        double c, s;
        cis(x, &c, &s);
        return pushc(y * c, y * s) && setu(yu);
    }
    if (is(w, "c2r")) {                       // 3+4j c2r: 3 4
        if (!need(1)) return false;
        popz(&x, &xi);
        return pushu(x, 0, nu) && pushu(xi, 0, nu);
    }
    if (is(w, "pi")) return push(PI);
    if (is(w, "sin") || is(w, "cos") || is(w, "tan")) {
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
    if (is(w, "asin") || is(w, "acos") || is(w, "atan")) {
        if (!need(1)) return false;
        x = st.s[st.n - 1];
        if (w[1] != 't' && (x < -1 || x > 1)) { werrstr("%s: needs a number from -1 to 1 (%s)", w, str(x)); return false; }
        pop();
        return push(from_rad(w[1] == 's' ? asin(x) : w[1] == 'c' ? acos(x) : atan(x)));
    }
    if (is(w, "deg")) { st.rad = false; return true; }
    if (is(w, "rad")) { st.rad = true; return true; }
    if (is(w, "dup")) { if (!need(1)) return false; return pushl(st.n - 1); }
    if (is(w, "drop")) { if (!need(1)) return false; pop(); return true; }
    if (is(w, "swap")) { if (!need(2)) return false; swapl(st.n - 1, st.n - 2); return true; }
    if (is(w, "over")) { if (!need(2)) return false; return pushl(st.n - 2); }
    if (is(w, "rot")) {                       // level 3 to level 1, as the HP48
        if (!need(3)) return false;
        swapl(st.n - 3, st.n - 2);
        swapl(st.n - 2, st.n - 1);
        return true;
    }
    if (is(w, "clear")) { st.n = 0; return true; }
    if (is(w, "dec") || is(w, "eng") || is(w, "hex") || is(w, "bin")) {
        st.disp = w[0] == 'd' ? 'd' : w[0] == 'e' ? 'e' : w[0] == 'h' ? 'h' : 'b';
        return true;
    }
    if (is(w, "ws")) {
        if (!arg) { werrstr("ws: needs 8, 16, 32 or 64 after it (ws 32); now %d", st.ws); return false; }
        if (strcmp(arg, "8") && strcmp(arg, "16") && strcmp(arg, "32") && strcmp(arg, "64")) {
            werrstr("ws %s: the word size is 8, 16, 32 or 64 bits", arg);
            return false;
        }
        *used = true;
        st.ws = atoi(arg);
        return true;
    }
    if (is(w, "band") || is(w, "bor") || is(w, "bxor") || is(w, "bnot")
        || is(w, "shl") || is(w, "shr")) {
        bool one = w[1] == 'n';
        if (!need(one ? 1 : 2)) return false;
        uint64_t a, b = 0;
        double y = 0;
        x = pop();
        if (!one) y = pop();
        bool shift = w[0] == 's';
        if (shift) {                               // 0x12 4 shl: x is how far
            if (x < 0 || x != floor(x) || x > 64) { werrstr("%s: shift by 0 to 64 bits, not %s", w, str(x)); return false; }
        } else if (!bits(x, &b)) return false;
        if (!bits(one ? x : y, &a)) return false;
        int k = shift ? (int)x : 0;
        uint64_t p = w[1] == 'n' ? ~a : w[1] == 'a' ? a & b : w[1] == 'o' ? a | b : w[1] == 'x' ? a ^ b
                   : w[2] == 'l' ? (k >= 64 ? 0 : a << k) : (k >= 64 ? 0 : a >> k);
        p &= mask();
        if (!exact(p, &x)) { werrstr("%s: over 53 bits as a number: calc keeps a number as a double", w); return false; }
        return push(x);
    }
    static const char *const tests[] = {"lt", "le", "gt", "ge", "eq", "ne", "<", "<=", ">", ">=", "==", "!="};
    for (int t = 0; t < 12; t++)
        if (is(w, tests[t])) {
            if (!need(2) || !alike()) return false;   // 1_in 25.4_mm eq: 1
            double y, yi;
            popz(&x, &xi);
            popz(&y, &yi);
            bool same = y == x && yi == xi;
            if (converted && !same)                // 25.4_mm in inches: 1 within the last bits
                same = hypot(y - x, yi - xi) <= 1e-12 * fmax(hypot(x, xi), hypot(y, yi));
            bool r[6] = {y < x, y <= x, y > x, y >= x, same, !same};
            return push(r[t % 6]);
        }
    if (is(w, "and") || is(w, "or")) {
        if (!need(2)) return false;
        bool a = pop() != 0, b = pop() != 0;
        return push(w[0] == 'a' ? (a && b) : (a || b));
    }
    if (is(w, "not")) { if (!need(1)) return false; return push(pop() == 0); }
    if (is(w, "abs")) { if (!need(1)) return false; popz(&x, &xi); return pushu(xi == 0 ? fabs(x) : hypot(x, xi), 0, nu); }
    if (is(w, "ip")) { if (!need(1)) return false; return pushu(trunc(pop()), 0, nu); }
    if (is(w, "fp")) { if (!need(1)) return false; x = pop(); return pushu(x - trunc(x), 0, nu); }
    if (is(w, "mod") || is(w, "min") || is(w, "max")) {
        if (!need(2) || !alike()) return false;    // in level 2's unit
        memcpy(nu, st.u[st.n - 2], UL);
        x = pop();
        double y = pop();
        if (w[1] == 'i') return pushu(y < x ? y : x, 0, nu);
        if (w[1] == 'a') return pushu(y > x ? y : x, 0, nu);
        if (x == 0) { werrstr("mod: division by zero"); return false; }
        return pushu(y - x * floor(y / x), 0, nu); // as the HP48: the sign of x
    }
    if (is(w, "sto") || is(w, "rcl") || is(w, "purge")) {
        if (!arg) { werrstr("%s: needs a name after it (%s x)", w, w); return false; }
        static char name[NAME_LEN + 4];
        snprintf(name, sizeof(name), "%s", arg);
        for (char *p = name; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 'a' - 'A';
        *used = true;
        int i;
        if (w[0] == 'p') {                         // purge: the name is free again
            int p = find_prog(name);
            if (p >= 0) {                          // a program: out of the file at the end
                for (; p + 1 < nprogs; p++) prog[p] = prog[p + 1];
                nprogs--;
                progs_changed = true;
                return true;
            }
            if (!lookup(name, &i)) { werrstr("purge %s: no such name or program (calc help lists them)", name); return false; }
            for (; i + 1 < st.nvars; i++) {
                memcpy(st.name[i], st.name[i + 1], NAME_LEN); memcpy(st.vu[i], st.vu[i + 1], UL);
                st.val[i] = st.val[i + 1]; st.vim[i] = st.vim[i + 1]; st.vvl[i] = st.vvl[i + 1];
            }
            st.nvars--;
            return true;
        }
        if (w[0] == 'r') {
            if (!lookup(name, &i)) { werrstr("rcl %s: no such name%s", name, st.nvars ? " (calc help lists them)" : ""); return false; }
            if (!pushu(st.val[i], st.vim[i], st.vu[i])) return false;
            st.vl[st.n - 1] = st.vvl[i];
            return true;
        }
        if (!valid_name(name)) { werrstr("sto %s: a name is a letter, then letters or digits, at most %d", arg, NAME_LEN - 1); return false; }
        if (find_prog(name) >= 0) { werrstr("sto %s: that's a program's name (purge %s first)", name, name); return false; }
        if (builtin(name) || is(name, "stack") || is(name, "angle")) { werrstr("sto %s: that's a word of calc's own", name); return false; }
        if (!need(1)) return false;
        if (!lookup(name, &i)) {
            if (st.nvars == NVARS) { werrstr("sto %s: all %d names are used (purge <name> frees one)", name, NVARS); return false; }
            i = st.nvars++;
            memcpy(st.name[i], name, strlen(name) + 1);  // valid_name: it fits
        }
        memcpy(st.vu[i], nu, UL);
        st.vvl[i] = st.vl[st.n - 1];
        popz(&st.val[i], &st.vim[i]);
        return true;
    }
    int p = find_prog(w);
    if (p >= 0) return run_prog(p, depth);
    werrstr("'%s': not a number or a word calc knows (calc help)", w);
    return false;
}

// One program as text: "par  over over * rot rot + /".
static int show_prog(char *out, int len, int p)
{
    int n = snprintf(out, len, "%-8s", prog[p].name);
    const char *w = prog[p].body;
    for (int k = 0; k < prog[p].nwords && n < len - 2; k++) {
        n += snprintf(out + n, len - n, " %s", w);
        w += strlen(w) + 1;
    }
    out[n++] = '\n';
    return n;
}

// def                     the programs
// def <name>              one program
// def <name> <words...>   make (or replace) it, and keep it in /fram/calc.prog
static int def(char **w, int nw, char *out, int outlen)
{
    lower_words(w + 1, nw - 1);
    if (nw == 1) {
        if (!nprogs) return snprintf(out, outlen, "no programs yet: def <name> <words...> (calc help)\n");
        int n = 0;
        for (int i = 0; i < nprogs; i++) n += show_prog(out + n, outlen - n, i);
        return n;
    }
    const char *name = w[1];
    int p = find_prog(name);
    if (nw == 2) {
        if (p < 0) { werrstr("def %s: no such program (calc def lists them)", name); return -1; }
        return show_prog(out, outlen, p);
    }
    int i;
    if (!valid_name(name)) { werrstr("def %s: a name is a letter, then letters or digits, at most %d", name, NAME_LEN - 1); return -1; }
    if (builtin(name)) { werrstr("def %s: that's a word of calc's own", name); return -1; }
    if (lookup(name, &i)) { werrstr("def %s: that's a stored number's name (purge %s first)", name, name); return -1; }
    if (!check(w + 2, nw - 2, name)) {             // every word known now: no surprises later
        static char why[120];
        snprintf(why, sizeof(why), "%s", errstr());
        werrstr("def %s: %s", name, why);
        return -1;
    }
    char *body = w[2];
    pack(w + 2, nw - 2);
    int n;
    bool replaced = p >= 0;
    if (p < 0) {
        if (nprogs == NPROGS) { werrstr("def %s: all %d programs are used (purge one)", name, NPROGS); return -1; }
        p = nprogs++;
    }
    prog[p].name = name;
    prog[p].body = body;
    prog[p].nwords = nw - 2;
    if (!save_progs(out, outlen)) {
        if (!strstr(errstr(), "full")) werrstr("def %s: %s can't be written", name, PROG_PATH);
        return -1;
    }
    n = snprintf(out, outlen, "%s", replaced ? "replaced: " : "");
    return n + show_prog(out + n, outlen - n, p);
}

static int note_lost(char *out, int len, int n)
{
    if (lost) n += snprintf(out + n, len - n, "(%d vector%s lost: %s doesn't match %s)\n", lost, lost > 1 ? "s" : "", VEC_PATH, FILE_PATH);
    return n;
}

// Text onto the words buffer, "[" and "]" as words of their own; inside
// them a comma is a space too ([1,2,3]: one argument for the shell, which
// takes 15). False if it doesn't fit.
static bool add_words(char *words, int size, int *len, const char *p, int n, bool *in_vec)
{
    for (; n > 0; n--, p++) {
        if (*len + 5 > size) return false;
        bool br = *p == '[' || *p == ']';
        if (br) { words[(*len)++] = ' '; *in_vec = *p == '['; }
        words[(*len)++] = *p == ',' && *in_vec ? ' ' : *p;
        if (br) words[(*len)++] = ' ';
    }
    words[(*len)++] = ' ';
    return true;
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
    load_progs();
    steps = 0;
    if (session && argc == 1) return note_lost(out, outlen, show(out, outlen, 4));

    // The words: piped ones first, then the line's (a session's line is one
    // argument, split here).
    static char words[512];
    int len = 0, nw = 0;
    bool in_vec = false, fits = inlen <= 0 || add_words(words, sizeof(words), &len, in, inlen, &in_vec);
    for (int i = session ? 1 : 0; fits && i < argc; i++)
        fits = add_words(words, sizeof(words), &len, argv[i], strlen(argv[i]), &in_vec);
    if (!fits) { werrstr("calc: the line is too long (at most %d characters, piped ones too)", (int)sizeof(words) - 5); return -1; }
    words[len] = '\0';
    static char *w[NWORDS];
    for (char *p = strtok(words, " \t\r\n"); p; p = strtok(0, " \t\r\n")) {
        if (nw == NWORDS) { werrstr("calc: more than %d words on a line", NWORDS); return -1; }
        w[nw++] = p;
    }
    lower_words(w, nw);                            // DUP, IF: as dup, if; 2.2M and to mV stay

    if (nw == 0 && !session) return note_lost(out, outlen, show(out, outlen, DEPTH));
    if (nw >= 1 && !strcmp(w[0], "def")) {
        if (!kept) { werrstr("def: no /fram, so a program can't be kept"); return -1; }
        return def(w, nw, out, outlen);
    }
    if (nw >= 1 && !strcmp(w[0], "help")) {
        int n = snprintf(out, outlen, "%s\nnow: angles in %s; shown in %s, %d bits; names: %s", help,
                         st.rad ? "radians" : "degrees", disp_name(), st.ws, st.nvars ? "" : "none yet");
        int col = n - (int)(strrchr(out, '\n') - out) - 1;
        for (int i = 0; i < st.nvars; i++) {               // "g = 9.81, r2 = 1.41421356237", wrapped
            char one[NAME_LEN + 80];
            int k = snprintf(one, sizeof(one), "%s = ", st.name[i]);
            if (st.vvl[i]) k += snprintf(one + k, sizeof(one) - k, "[%d numbers]", st.vvl[i]);
            else k += fmtu(one + k, sizeof(one) - k, st.val[i], st.vim[i], st.vu[i]);
            if (n + k > outlen - 200) { n += snprintf(out + n, outlen - n, " ..."); break; }
            if (i > 0) { out[n++] = ','; col++; }
            if (col + 1 + k > 79) { n += snprintf(out + n, outlen - n, "\n      "); col = 6; }
            else if (i > 0) { out[n++] = ' '; col++; }
            n += snprintf(out + n, outlen - n, "%s", one);
            col += k;
        }
        n += snprintf(out + n, outlen - n, "\n%s", nprogs ? "programs:" : "programs: none yet\n");
        col = 9;
        for (int i = 0; i < nprogs; i++) {                 // the names; calc def shows their words
            int k = strlen(prog[i].name);
            if (n + k > outlen - 40) { n += snprintf(out + n, outlen - n, " ..."); break; }   // calc def has them all
            if (col + 1 + k > 79) { n += snprintf(out + n, outlen - n, "\n         "); col = 9; }
            n += snprintf(out + n, outlen - n, " %s", prog[i].name);
            col += k + 1;
        }
        if (nprogs) out[n++] = '\n';
        return n;
    }
    saved = st;
    static char dup[] = "dup";
    if (nw == 0) { w[0] = dup; nw = 1; }           // a session's empty Enter: DUP, as the HP48
    if (session && st.n == 0 && nw == 1 && w[0] == dup) return show(out, outlen, 4);
    if (!check(w, nw, 0)) return -1;
    deadline = to_us_since_boot(get_absolute_time()) + LIMIT_US;
    nctl = 0;
    char *lim = pack(w, nw);
    if (!run(w[0], lim, 0)) { st = saved; return -1; }     // nothing changed

    if (progs_changed && !save_progs(out, outlen)) { st = saved; return -1; }   // a purge
    int n;
    if (session) n = show(out, outlen, 4);
    else if (st.n == 0) n = snprintf(out, outlen, "(stack empty)\n");
    else {
        n = fmtl(out, outlen - 300, st.s[st.n - 1], st.im[st.n - 1], st.u[st.n - 1], st.vl[st.n - 1], 0);
        out[n++] = '\n';
    }
    n = note_lost(out, outlen, n);
    if (!kept) n += snprintf(out + n, outlen - n, "(the stack isn't kept: no /fram)\n");
    else if (!save()) {
        if (strstr(errstr(), "1 KB")) n += snprintf(out + n, outlen - n, "(the stack isn't kept: %s)\n", errstr());
        else n += snprintf(out + n, outlen - n, "(the stack isn't kept: %s can't be written)\n", FILE_PATH);
    }
    return n;
}

static const program_t prog_calc = {"calc", calc_run, "calc [word...]      calc -i\na stack (RPN) calculator: calc 3 4 + gives 7; the stack is kept (/fram/calc)\ncalc help: every word, with examples; calc -i: a session (calc> prompt)\ncalc def <name> <words...>: a program of your own; calc def: yours"};

void prog_calc_register(void)
{
    prog_register(&prog_calc);
}
