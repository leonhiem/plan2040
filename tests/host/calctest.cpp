// tests/host/calctest.cpp — calc (prog/calc.cpp), 2026-12-05: the real
// program and file layer, /fram faked in memory (one file, "calc"), so the
// stack kept between calls is tested as on the board.
#include <stdint.h>
uint64_t fake_now = 0;
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>

static const program_t *reg[4]; static int nreg;
void prog_register(const program_t *p) { reg[nreg++] = p; }
void prog_calc_register(void);

static char file[1100]; static int file_len = -1;      // -1: not there yet
static bool fram_full;
static int f_read(const char *name, char *b, int len)
{
    if (strcmp(name, "calc") || file_len < 0) { werrstr("'%s': file does not exist", name); return -1; }
    int n = file_len < len ? file_len : len;
    memcpy(b, file, n);
    return n;
}
static int f_write(const char *name, const char *b, int len, bool append)
{
    if (fram_full || strcmp(name, "calc")) return -1;
    if (!append) file_len = 0;
    memcpy(file + file_len, b, len);
    file_len += len;
    return len;
}
static int f_list(int, char *, int, int *) { return -1; }
static int f_df(int *fr, int *t) { *fr = 30000; *t = 32000; return 0; }
static int nope(void) { return -1; }
static const mount_t fram = { "/fram", f_read, f_write, 0, f_list, nope, f_df, 0, 0, 0, 0 };

static int fails;
// Runs calc with the words of line (one argument each); "-s|<line>" as
// the shell's session passes it (one argument after -s). piped: input.
static void run(const char *line, const char *expect, const char *piped = "")
{
    char buf[200]; snprintf(buf, sizeof buf, "%s", line);
    char *argv[40]; int argc = 0;
    if (!strncmp(buf, "-s|", 3)) { argv[argc++] = (char *)"-s"; argv[argc++] = buf + 3; }
    else for (char *p = strtok(buf, " "); p; p = strtok(0, " ")) argv[argc++] = p;
    static char out[4096];
    errstr_clear();
    int n = reg[0]->run(piped, strlen(piped), argc, argv, out, sizeof out);
    char got[4200];
    if (n < 0) snprintf(got, sizeof got, "calc: %s\n", errstr());
    else snprintf(got, sizeof got, "%.*s", n, out);
    int el = strlen(expect);                                 // "...": only the start
    bool ok = el > 3 && !strcmp(expect + el - 3, "...") ? !strncmp(got, expect, el - 3) : !strcmp(got, expect);
    printf("%s %% calc %s%s%s\n%s", ok ? "ok  " : "FAIL", line, *piped ? "   <- " : "", piped, got);
    if (!ok) { printf("     expected: %s", expect); fails++; }
}

int main()
{
    prog_calc_register();
    printf("-- without /fram: the sums work, the stack isn't kept\n");
    run("3 4 +", "7\n(the stack isn't kept: no /fram)\n");
    run("2 *", "calc: *: needs two numbers, the stack has 1\n");
    fs_mount(&fram);

    printf("-- one line, the stack kept between calls\n");
    run("3 4 +", "7\n");
    run("2 *", "14\n");
    run("37.5 36.8 -", "0.7\n");
    run("", "2:  14\n1:  0.7\n");
    printf("   /fram/calc: %.*s", file_len, file);
    run("clear 1 3 /", "0.333333333333\n");
    run("0.1 0.2 + 0.3 -", "5.55111512313e-17\n");   // double's base 2, shown honestly
    run("clear -3 4 *", "-12\n");
    run("1.5e3 2 /", "750\n");
    run("clear 2 10 ^", "1024\n");
    run("200 15 %", "30\n");
    printf("-- functions\n");
    run("clear 2 sqrt", "1.41421356237\n");
    run("sq", "2\n");
    run("clear 4 inv neg", "-0.25\n");
    run("clear 100 log 1 exp ln", "1\n");
    run("drop", "2\n");
    run("clear pi", "3.14159265359\n");
    printf("-- angles: degrees first, exact at multiples of 90\n");
    run("clear 90 cos", "0\n");
    run("clear 30 sin", "0.5\n");
    run("clear 180 sin", "0\n");
    run("clear 45 tan", "1\n");
    run("clear 0.5 asin", "30\n");
    run("clear rad pi 2 / sin", "1\n");
    run("clear 1 atan 4 *", "3.14159265359\n");
    run("deg clear", "(stack empty)\n");
    printf("-- the stack words\n");
    run("1 2 3 rot", "1\n");
    run("", "3:  2\n2:  3\n1:  1\n");
    run("swap over", "1\n");                                    // 2 3 1 -> 2 1 3 -> 2 1 3 1
    run("clear 5 dup *", "25\n");
    printf("-- names (kept in /fram/calc too)\n");
    run("clear 6.02214076e23 sto na", "(stack empty)\n");
    run("rcl na 2 *", "1.204428152e+24\n");
    run("rcl NA", "6.02214076e+23\n");
    run("clear 9.81 sto g", "(stack empty)\n");
    run("rcl g 2 *", "19.62\n");
    run("purge na", "19.62\n");
    run("rcl na", "calc: rcl na: no such name (calc help lists them)\n");
    run("purge na", "calc: purge na: no such name (calc help lists them)\n");
    run("1 sto a 2 sto b 3 sto c 4 sto d 5 sto e 6 sto f 7 sto h", "19.62\n");
    run("8 sto i", "calc: sto i: all 8 names are used (purge <name> frees one)\n");
    run("purge c 8 sto i rcl i rcl d +", "12\n");
    run("-s|help", "calc: a stack calculator (RPN, as the HP48)...");             // all 8 names: wrapped
    run("purge a purge b purge d purge e purge f purge h purge i", "12\n");
    printf("   /fram/calc: %.*s", file_len, file);
    printf("-- piped words come first\n");
    run("2 *", "4\n", "2\n");
    printf("-- the session (calc -i): -s <line>, the last 4 levels after it\n");
    run("-s|clear 1 2 3 4 5", "4:  2\n3:  3\n2:  4\n1:  5\n");
    run("-s|", "4:  3\n3:  4\n2:  5\n1:  5\n");                       // empty Enter: DUP
    run("-s|clear", "(stack empty)\n");
    run("-s|", "(stack empty)\n");                                    // DUP of nothing: just shows
    run("-s", "(stack empty)\n");                                     // the session starts
    run("-s|help", "calc: a stack calculator (RPN, as the HP48)...");
    printf("-- mistakes, in words; the stack untouched\n");
    run("clear 7", "7\n");
    run("0 /", "calc: /: division by zero\n");
    run("1 2 + foo", "calc: 'foo': not a number or a word calc knows (calc help)\n");
    run("", "1:  7\n");
    run("-4 sqrt", "calc: sqrt: a negative number (-4)\n");
    run("0 ln", "calc: ln: needs a number above 0 (0)\n");
    run("2 asin", "calc: asin: needs a number from -1 to 1 (2)\n");
    run("90 tan", "calc: tan: 90 degrees has no tangent\n");
    run("rcl zz", "calc: rcl zz: no such name (calc help lists them)\n");
    run("sto", "calc: sto: needs a name after it (sto x)\n");
    run("sto 9x", "calc: sto 9x: a name is a letter, then letters or digits, at most 11\n");
    run("1e300 1e300 *", "calc: *: no result (too large, or not a number)\n");
    run("1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16", "calc: 16: the stack is full (16 levels)\n");
    run("-i", "calc: calc -i: a session is typed at the prompt (calc -i alone)\n");
    run("", "1:  7\n");
    printf("-- /fram full: the answer, and that it isn't kept\n");
    fram_full = true;
    run("1 +", "8\n(the stack isn't kept: /fram/calc can't be written)\n");
    printf("-- numbers written by calc itself (the board's printf gives 9 digits, keeps\n"
           "   %%g's zeros): the same as the PC's %%.12g, and read back exact\n");
    fram_full = false;
    {
        double vals[] = {7, 14, 0.7, 2.82842712474619, 1.4142135623730951, 1e-5, 1.234e-5, 0.0001, 99999999999.9, 999999999999.6,
                         123456789012, 1234567890123.0, 9.99999999999999, 5.551115123125783e-17, 1.204428152e24, -0.25, -12,
                         1e300, 1e-300, 4.9e-324, 3.14159265358979, 0.1, 100, 1e12, 1e11, 2.5e-7, 6.02214076e23};
        int bad = 0, n = 0, lastdigit = 0;
        uint64_t seed = 12345;
        for (int i = 0; i < 20000; i++) {
            double v;
            if (i < (int)(sizeof vals / sizeof vals[0])) v = vals[i];
            else {                                        // random doubles, all sizes
                seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
                uint64_t b = seed >> 1;
                if (((b >> 52) & 0x7ff) == 0x7ff) continue;
                memcpy(&v, &b, sizeof v);
            }
            // v typed in full (17 digits), shown by calc; then "dup -": 0
            // only if the value came back from /fram/calc exact.
            char typed[40], want[40], got[40], zero[40];
            snprintf(typed, sizeof typed, "%.17g", v);
            snprintf(want, sizeof want, "%.12g", v);
            char *argv[2] = {(char *)"clear", typed};
            static char out[200];
            int k = reg[0]->run("", 0, 2, argv, out, sizeof out);
            snprintf(got, sizeof got, "%.*s", k > 0 ? k - 1 : 0, out);
            char *argv2[2] = {(char *)"dup", (char *)"-"};
            k = reg[0]->run("", 0, 2, argv2, out, sizeof out);
            snprintf(zero, sizeof zero, "%.*s", k > 0 ? k - 1 : 0, out);
            n++;
            // A 1 in the 12th digit, for a number right at a halfway point
            // (calc scales by a power of 10, not exact there): accepted, counted.
            double g = strtod(got, 0), w = strtod(want, 0);
            bool last = strcmp(got, want) && fabs(g - w) <= 1.01e-11 * fabs(v) && strcmp(zero, "0") == 0;
            if (last) lastdigit++;
            else if (strcmp(got, want) || strcmp(zero, "0")) {
                if (bad++ < 5) printf("     %s: calc %s, %%.12g %s, dup - %s\n", typed, got, want, zero);
            }
        }
        printf("%s %d numbers shown as %%.12g shows them (%d of them 1 off in the 12th digit), kept exact\n",
               bad ? "FAIL" : "ok  ", n, lastdigit);
        if (bad) fails++;
    }
    run("clear 2 sqrt", "1.41421356237\n");
    run("sq", "2\n");                                // read back exact (was 1.999999999 on the board)
    run("clear 2 sqrt sto r2", "(stack empty)\n");
    run("rcl r2 rcl r2 * 2 -", "4.4408920985e-16\n"); // exact: the same as 2 sqrt dup * 2 -
    run("clear 2 sqrt dup * 2 -", "4.4408920985e-16\n");
    printf("   /fram/calc: %.*s", file_len, file);
    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
