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
#include <thread>
#include <chrono>

static const program_t *reg[4]; static int nreg;
void prog_register(const program_t *p) { reg[nreg++] = p; }
void prog_calc_register(void);

// Two files: "calc" (the stack) and "calc.prog" (the programs, step 2).
static char file[1100]; static int file_len = -1;      // -1: not there yet
static char pfile[1100]; static int pfile_len = -1;
static char vfile[1100]; static int vfile_len = -1;    // the vectors, step 4a
static bool fram_full;
static bool which(const char *name, char **f, int **len)
{
    if (!strcmp(name, "calc")) { *f = file; *len = &file_len; return true; }
    if (!strcmp(name, "calc.prog")) { *f = pfile; *len = &pfile_len; return true; }
    if (!strcmp(name, "calc.vec")) { *f = vfile; *len = &vfile_len; return true; }
    return false;
}
static int f_read(const char *name, char *b, int len)
{
    char *f; int *fl;
    if (!which(name, &f, &fl) || *fl < 0) { werrstr("'%s': file does not exist", name); return -1; }
    int n = *fl < len ? *fl : len;
    memcpy(b, f, n);
    return n;
}
static int f_write(const char *name, const char *b, int len, bool append)
{
    char *f; int *fl;
    if (fram_full || !which(name, &f, &fl)) return -1;
    if (!append || *fl < 0) *fl = 0;
    memcpy(f + *fl, b, len);
    *fl += len;
    return len;
}
static int f_remove(const char *name)
{
    char *f; int *fl;
    if (!which(name, &f, &fl) || *fl < 0) { werrstr("no such file"); return -1; }
    *fl = -1;
    return 0;
}
static int f_list(int, char *, int, int *) { return -1; }
static int f_df(int *fr, int *t) { *fr = 30000; *t = 32000; return 0; }
static int nope(void) { return -1; }
static const mount_t fram = { "/fram", f_read, f_write, f_remove, f_list, nope, f_df, 0, 0, 0, 0 };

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
    run("purge na", "calc: purge na: no such name or program (calc help lists them)\n");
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
    run("-4 sqrt drop", "7\n");                            // since step 3b: 2j (below)
    run("0 ln", "calc: ln: 0 has no logarithm\n");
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
    printf("-- programs (step 2): def <name> <words...>, kept in /fram/calc.prog\n");
    run("def", "no programs yet: def <name> <words...> (calc help)\n");
    run("def c2f 9 * 5 / 32 +", "c2f      9 * 5 / 32 +\n");
    run("clear 37.5 c2f", "99.5\n");
    run("def par over over * rot rot + /", "par      over over * rot rot + /\n");
    run("1000 470 par", "319.727891156\n");
    run("def hyp sq swap sq + sqrt", "hyp      sq swap sq + sqrt\n");
    run("clear 3 4 hyp", "5\n");
    run("DEF Vat 1.21 *", "vat      1.21 *\n");                          // upper case too
    run("def net 1.21 /", "net      1.21 /\n");                            // the price without VAT
    run("clear 121 net", "100\n");
    run("def odd vat inv *", "odd      vat inv *\n");                    // a program with too few numbers:
    run("clear 121 odd", "calc: odd: *: needs two numbers, the stack has 1\n");   // said, inside
    run("purge odd", "100\n");                                          // the failed line left 100
    printf("   /fram/calc.prog:\n%.*s", pfile_len, pfile);
    printf("-- a program using programs, and names\n");
    run("def gross 100 vat", "gross    100 vat\n");
    run("clear gross", "121\n");
    run("def keep sto k", "keep     sto k\n");
    run("clear 42 keep rcl k 2 *", "84\n");
    printf("-- show, replace, list, purge\n");
    run("def par", "par      over over * rot rot + /\n");
    run("def c2f 1.8 * 32 +", "replaced: c2f      1.8 * 32 +\n");
    run("clear 100 c2f", "212\n");
    run("def", "c2f      1.8 * 32 +\npar      over over * rot rot + /\nhyp ...");
    run("purge gross", "212\n");
    run("def gross", "calc: def gross: no such program (calc def lists them)\n");
    printf("-- mistakes, in words; a line still whole or not at all\n");
    run("def sqrt 2 *", "calc: def sqrt: that's a word of calc's own\n");
    run("def k 2 *", "calc: def k: that's a stored number's name (purge k first)\n");
    run("def 9x 2 *", "calc: def 9x: a name is a letter, then letters or digits, at most 11\n");
    run("def loop loop", "calc: def loop: a program can't use itself\n");
    run("def bad 2 foo", "calc: def bad: 'foo': not a number, a word calc knows, or a program\n");
    run("1 sto hyp", "calc: sto hyp: that's a program's name (purge hyp first)\n");
    run("def root2 sqrt 2 *", "root2    sqrt 2 *\n");
    run("clear", "(stack empty)\n");
    run("def half 0 /", "half     0 /\n");
    run("4 half", "calc: half: /: division by zero\n");     // inside: the program's name
    run("purge half", "(stack empty)\n");
    run("", "(stack empty)\n");                                          // untouched
    run("purge par 1 0 /", "calc: /: division by zero\n");
    run("def par", "par      over over * rot rot + /\n");                // the purge didn't happen
    run("drop", "calc: drop: needs a number, the stack has 0\n");
    printf("-- a loop through a program changed afterwards: stopped\n");
    run("def a1 2 *", "a1       2 *\n");
    run("def a2 a1 a1", "a2       a1 a1\n");
    run("def a1 a2", "replaced: a1       a2\n");                    // a1 -> a2 -> a1 ...
    run("clear 1 a1", "calc: a1: a2: a1: a2: a1: a2: a1: a2: a1: too deep (a program using itself?)\n");
    run("purge a1 purge a2", "(stack empty)\n");
    printf("-- the session: def works there too\n");
    run("-s|def sq3 sq 3 *", "sq3      sq 3 *\n");
    run("-s|clear 2 sq3", "1:  12\n");
    run("-s|help", "calc: a stack calculator (RPN, as the HP48)...");     // (the programs: at its end)
    printf("   /fram/calc.prog:\n%.*s", pfile_len, pfile);
    printf("-- the file: readable, one program a line; typed in by hand works too\n");
    memcpy(pfile + pfile_len, "dbl   2   *\n", 12); pfile_len += 12;
    run("clear 21 dbl", "42\n");

    printf("-- step 2b (2026-12-07): tests, 1 or 0\n");
    run("clear 3 4 lt", "1\n");
    run("clear 4 3 lt", "0\n");
    run("clear 2 2 le 2 2 ge and", "1\n");
    run("clear 5 3 gt 5 3 eq or", "1\n");
    run("clear 5 3 ne not", "0\n");
    run("-s|clear 3 4 <", "1:  1\n");                          // the symbols: in calc -i
    run("-s|clear 3 4 >= 1 1 == and", "1:  0\n");
    printf("-- mod abs ip fp min max\n");
    run("clear 7 3 mod", "1\n");
    run("clear -7 3 mod", "2\n");                              // as the HP48: the sign of the divisor
    run("clear 7 -3 mod", "-2\n");
    run("clear 7 0 mod", "calc: mod: division by zero\n");
    run("clear -2.5 abs", "2.5\n");
    run("clear -2.5 ip", "-2\n");
    run("clear -2.5 fp", "-0.5\n");
    run("clear 3 8 min", "3\n");
    run("clear 3 8 max", "8\n");
    printf("-- if\n");
    run("clear -5 if dup 0 lt then neg end", "5\n");
    run("clear 5 if dup 0 lt then neg end", "5\n");
    run("clear 3 if dup 2 mod 0 eq then 100 else 200 end", "200\n");
    run("clear 4 if dup 2 mod 0 eq then 100 else 200 end", "100\n");
    run("clear 3 IF DUP 2 GT THEN 10 * END", "30\n");              // upper case too
    run("def sign if dup 0 lt then drop -1 else 0 gt end", "sign     if dup 0 lt then drop -1 else 0 gt end\n");
    run("clear -4 sign", "-1\n");
    run("clear 0 sign", "0\n");
    run("clear 9 sign", "1\n");
    printf("-- for ... next\n");
    run("clear 0 1 100 for n n + next", "5050\n");               // on a line too
    run("clear 1 2 for k next", "calc: for k: that's a stored number's name\n");
    run("def fact 1 swap 1 swap for i i * next", "fact     1 swap 1 swap for i i * next\n");
    run("clear 5 fact", "120\n");
    run("clear 0 fact", "1\n");                                // 1 to 0: not even once
    run("def sumfact 0 1 4 for m m fact + next", "sumfact  0 1 4 for m m fact + next\n");
    run("clear sumfact", "33\n");                              // 1+2+6+24: fact's own i inside
    run("clear 0 1 3 for i 1 3 for j i j * + next next", "36\n");   // nested: i and j
    run("def grow 1 swap for y 1.05 * next", "grow     1 swap for y 1.05 * next\n");
    run("clear 100 10 grow", "162.889462678\n");                // 10 years at 5%
    printf("-- while ... repeat ... end, do ... until ... end\n");
    run("def gcd while dup 0 ne repeat swap over mod end drop", "gcd      while dup 0 ne repeat swap over mod end drop\n");
    run("clear 12 18 gcd", "6\n");
    run("clear 1071 462 gcd", "21\n");
    run("clear 1 do 2 * until dup 100 gt end", "128\n");
    run("clear 0 1 5 for i if i 2 mod then i + end next", "9\n");     // if inside for: 1+3+5
    printf("-- mistakes in the structure: said before anything is done\n");
    run("clear 7", "7\n");
    run("clear 1 if 1 then 2", "calc: 'if' without 'end'\n");
    run("1 2 end", "calc: 'end' without 'if, while or do' before it\n");
    run("1 if 2 end", "calc: 'end' where 'then' was expected (after 'if')\n");
    run("next", "calc: 'next' without 'for' before it\n");
    run("1 2 for", "calc: for: needs a name after it (for i)\n");
    run("1 2 for sqrt next", "calc: for sqrt: that's a word of calc's own\n");
    run("1 3 for i 1 2 for i next next", "calc: for i: already the name of the for around it\n");
    run("1 2 for fact next", "calc: for fact: that's a program's name\n");
    run("def bad2 if 1 then 2", "calc: def bad2: 'if' without 'end'\n");
    run("def bad3 1 3 for i j next", "calc: def bad3: 'j': not a number, a word calc knows, or a program\n");
    run("def bad4 i", "calc: def bad4: 'i': not a number, a word calc knows, or a program\n");   // i only inside its for
    run("1 sto if", "calc: sto if: that's a word of calc's own\n");
    run("", "1:  7\n");                                          // untouched by all of these
    printf("-- a mistake inside a loop: the line undone\n");
    run("1 3 for i 0 / next", "calc: /: division by zero\n");
    run("", "1:  7\n");
    printf("-- a loop that doesn't end: stopped after 0.5 s, undone\n");
    run("def forever while 1 repeat end", "forever  while 1 repeat end\n");
    {
        std::thread clock([] { std::this_thread::sleep_for(std::chrono::milliseconds(100)); fake_now += 1000000; });
        run("clear 1 forever", "calc: forever: stopped after 0.5 s (a loop that doesn't end?)\n");
        clock.join();
    }
    run("", "1:  7\n");

    printf("-- step 3a (2026-12-10): SI letters in, eng out\n");
    run("clear 4.7k 10u *", "0.047\n");                         // RC: 47 ms
    run("eng", "47m\n");
    run("clear 1k 470 par", "319.727891156\n");
    run("clear 4k7", "4.7k\n");                                 // as on a resistor
    run("clear 2M2 1n *", "2.2m\n");                            // M mega, m milli
    run("clear 2.2m 1000 *", "2.2\n");
    run("clear 0.0000221", "22.1u\n");
    run("clear 1.5e15", "1.5e15\n");                            // past G: as e
    run("clear -3.3p 1000 /", "-3.3e-15\n");
    run("clear 999.9999999999", "1k\n");                        // 12 digits: rounds up to the next letter
    run("clear 47m", "47m\n");                                  // shown as typed: reads back the same
    run("clear 4k7x", "calc: '4k7x': not a number or a word calc knows (calc help)\n");
    run("clear 4.7k7", "calc: '4.7k7': not a number or a word calc knows (calc help)\n");
    run("dec clear 47m", "0.047\n");
    printf("-- hex and bin: a word of ws bits (16 at first), three readings\n");
    run("clear 0xff38", "0xff38   65336   -200\n");            // typed in hex: shown in hex
    run("clear -200 hex", "0xff38   65336   -200\n");
    run("clear 0x7fff", "0x7fff   32767\n");                    // top bit clear: one reading
    run("clear 0x1ff38", "calc: 0x1ff38: over 16 bits (ws 32: more)\n");
    run("clear 65536", "65536   (over 16 bits)\n");
    run("clear 2.5", "2.5\n");                                  // no word: as itself
    run("ws 8 0x9c", "0x9c   156   -100\n");
    run("clear -1", "0xff   255   -1\n");
    run("ws 32 -1", "0xffffffff   4294967295   -1\n");
    run("clear 0b1010_0101", "0b1010_0101   165\n");
    run("ws 8", "0b1010_0101   165   -91\n");
    run("clear 0x12 0xf0 bor 4 shr", "0xf   15\n");
    run("clear 0xF0", "0xf0   240   -16\n");                     // upper case digits too
    run("clear 0x0f bnot", "0xf0   240   -16\n");
    run("clear 0x81 1 shl", "0x2   2\n");                          // the top bit falls off, as in hardware
    run("ws 16 clear 0xff 0x0f band", "0xf   15\n");
    run("clear 0xff 0x0f bxor", "0xf0   240\n");
    run("clear 0x10 4.7k *", "75200   (over 16 bits)\n");    // mixed: one kind of number
    run("clear 2.5 1 band", "calc: band: 2.5 isn't a whole number\n");
    run("clear 70000 1 band", "calc: band: 70000 is over 16 bits (ws 32: more)\n");
    run("clear 1 99 shl", "calc: shl: shift by 0 to 64 bits, not 99\n");
    run("ws 12", "calc: ws 12: the word size is 8, 16, 32 or 64 bits\n");
    run("ws", "calc: ws: needs 8, 16, 32 or 64 after it (ws 32); now 16\n");
    run("ws 64 clear -1", "0xffffffffffffffff   18446744073709551615   -1\n");
    run("clear 0xffffffffffffffff", "0xffffffffffffffff   18446744073709551615   -1\n");
    run("clear 0x8000000000000000", "0x8000000000000000   9223372036854775808   -9223372036854775808\n");
    run("clear 0x123456789abcdef1", "calc: 0x123456789abcdef1: over 53 bits as a number: calc keeps a number as a double\n");
    run("clear 0x1ffffffffffffffff", "calc: 0x1ffffffffffffffff: over 64 bits\n");
    run("clear 0 bnot", "0xffffffffffffffff   18446744073709551615   -1\n");
    run("ws 16 bin clear 0xff38", "0xff38   65336   -200\n");          // typed hex: hex again
    run("bin", "0b1111_1111_0011_1000   65336   -200\n");
    run("clear 255 0b1 +", "0b1_0000_0000   256\n");
    run("dec", "256\n");
    printf("   /fram/calc: %.*s", file_len, file);
    run("help", "calc: a stack calculator (RPN, as the HP48)...");
    printf("-- for ... step: another step than 1 (at least once, as the HP48)\n");
    run("clear 0 0 1 for x x + 0.1 step", "5.5\n");             // 0 + 0.1 + ... + 1: all eleven
    run("clear 0 10 1 for x x + -3 step", "22\n");              // 10 7 4 1
    run("clear 0 5 1 for x x + 1 step", "5\n");                 // 5 to 1 counting up: once
    run("clear 1 3 for x 0 step", "calc: step: 0 (the loop would never end)\n");
    run("clear 1 3 for x step", "calc: step: needs a number, the stack has 0\n");
    run("clear 1 3 for x 1 end", "calc: 'end' where 'next or step' was expected (after 'for')\n");
    run("clear step", "calc: 'step' without 'for' before it\n");
    run("def evens 0 swap 0 swap for e e + 2 step", "evens    0 swap 0 swap for e e + 2 step\n");
    run("clear 10 evens", "30\n");
    run("def mask 0xff band", "mask     0xff band\n");
    run("dec clear 4660 mask", "52\n");                        // a program's 0xff: the display stays

    printf("-- step 3b (2026-12-10): complex numbers, j as engineers write it\n");
    run("clear 3+4j", "3+4j\n");
    run("abs", "5\n");                                          // the magnitude: plain again
    run("clear 3+4j arg", "53.1301023542\n");                   // degrees, as the angles
    run("clear 4j", "4j\n");
    run("clear -2.2kj", "-2200j\n");                            // an SI letter, then j
    run("clear 1+j", "1+1j\n");
    run("clear 1-j 1+j *", "2\n");                              // the j part 0: a plain number
    run("clear 1e-3+2e3j", "0.001+2000j\n");                    // an exponent's sign isn't the split
    run("clear 3+4J", "3+4j\n");
    run("clear 2+3j 1-1j +", "3+2j\n");
    run("clear 2+3j 1-1j -", "1+4j\n");
    run("clear 2+3j 1-1j *", "5+1j\n");
    run("clear 2+3j 1-1j /", "-0.5+2.5j\n");
    run("clear 3+4j inv", "0.12-0.16j\n");
    run("clear 3+4j sq", "-7+24j\n");
    run("clear 3+4j neg", "-3-4j\n");
    run("clear 3+4j conj", "3-4j\n");
    run("clear 3+4j re", "3\n");
    run("clear 3+4j im", "4\n");
    run("clear 3+4j c2r", "4\n");
    run("", "2:  3\n1:  4\n");
    run("r2c", "3+4j\n");
    run("clear -4 sqrt", "2j\n");                               // as the HP48: complex when it must be
    run("clear -7+24j sqrt", "3+4j\n");
    run("clear 3-4j sqrt", "2-1j\n");
    run("clear -1 ln", "3.14159265359j\n");                     // j pi: the angle always in radians
    run("clear -100 log", "2+1.36437635384j\n");
    run("clear pi 1j * exp", "-1\n");                           // Euler: the rounding left over is 0
    run("clear -8 0.5 ^", "2.82842712475j\n");
    run("clear 1+1j 2 ^", "2j\n");
    run("clear 0 -1 ^", "calc: ^: zero to a power not above 0\n");
    run("clear 0 0j ln", "calc: ln: 0 has no logarithm\n");
    run("clear 0j inv", "calc: inv: 1/0, division by zero\n");
    printf("-- the bench: R 1k and C 100n in series, at 1 kHz\n");
    run("clear 1 2 pi * 1k * 100n * 1j * / 1k +", "1000-1591.54943092j\n");
    run("polar", "1879.6354942@-57.8580923647\n");            // 1.88 kohm at -57.9 degrees
    run("", "1:  1879.6354942@-57.8580923647\n");
    run("eng", "1.8796354942k@-57.8580923647\n");
    run("rect", "1k-1.59154943092kj\n");
    run("dec clear 5@53.1301023542", "3+4j\n");
    run("clear 5@90", "5j\n");                                  // exact at multiples of 90 degrees
    run("clear 2@180", "-2\n");
    run("clear 5 90 p2c", "5j\n");
    run("rad clear 2 pi p2c", "-2\n");
    run("deg clear", "(stack empty)\n");
    printf("-- the words with no complex meaning say so\n");
    run("clear 3+4j 1 lt", "calc: lt: a complex number has no order (3+4j): abs or re first\n");
    run("clear 3+4j 30 sin", "0.5\n");                         // the 3+4j below isn't sin's
    run("clear 3+4j sin", "calc: sin: not for a complex number (3+4j): abs, re or im first\n");
    run("clear 3+4j 2 mod", "calc: mod: not for a complex number (3+4j): abs, re or im first\n");
    run("clear 1j 3 for x next", "calc: for: not for a complex number (1j): abs, re or im first\n");
    run("clear 2 3+4j %", "calc: %: not for a complex number (3+4j): abs, re or im first\n");
    run("clear 3+4j 3+4j eq", "1\n");
    run("clear 3+4j 3-4j ne", "1\n");
    run("clear 1j if 1j then 7 end", "7\n");                    // a test: not 0, so true
    printf("-- kept: the stack and names, j parts exact\n");
    run("clear 1+2j sto z 0.1+0.2j", "0.1+0.2j\n");
    printf("   /fram/calc: %.*s", file_len, file);
    run("rcl z +", "1.1+2.2j\n");
    run("polar", "2.45967477525@63.4349488229\n");
    run("rect clear", "(stack empty)\n");
    run("purge z", "(stack empty)\n");
    run("clear 3+4x", "calc: '3+4x': not a number or a word calc knows (calc help)\n");
    run("clear 3+0xfj", "calc: '3+0xfj': not a number or a word calc knows (calc help)\n");
    run("clear 5@", "calc: '5@': not a number or a word calc knows (calc help)\n");

    printf("-- step 4b (2026-12-19): units\n");
    run("clear 5_V 2k2_ohm /", "2.27272727273_mA\n");
    run("clear 1_in to mm", "25.4_mm\n");
    run("clear 10_mil to mm", "0.254_mm\n");
    run("clear 98.6_degF to degC", "37_degC\n");
    run("clear 37_degC to K", "310.15_K\n");
    run("clear 0_degC to degF", "32_degF\n");
    run("clear 37_degC base", "310.15_K\n");
    run("clear 3_A 2_h *", "6_Ah\n");
    run("clear 3_mA 2_h *", "6_mAh\n");
    run("clear 2_kW 3_h *", "6_kWh\n");
    run("clear 1_m 2_s +", "calc: +: m and s aren't the same kind of unit (1_m, 2_s)\n");
    run("clear 5 2_m +", "calc: +: 5 has no unit and 2_m has one (5_m: with one)\n");
    run("clear 1_in 1_mm +", "1.03937007874_in\n");
    run("clear 1_mm 1_in +", "26.4_mm\n");
    run("clear 5_V 2_A *", "10_W\n");
    run("clear 9.81_m/s^2 2_kg *", "19.62_N\n");
    run("clear 1_m 1_s /", "1_m/s\n");
    run("clear 3_m sq", "9_m^2\n");
    run("clear 2_in sq", "4_in^2\n");
    run("clear 3_V sq", "9_V^2\n");
    run("clear 4_m^2 sqrt", "2_m\n");
    run("clear 2_ms inv", "500_Hz\n");
    run("clear 1_h inv", "1_h^-1\n");
    run("clear 2_in 3 *", "6_in\n");
    run("clear 2 3_in /", "0.666666666667_in^-1\n");
    run("clear 1_in 1_mm /", "25.4\n");
    run("clear 2_m 3 ^", "8_m^3\n");
    run("clear 2_m 0.5 ^", "calc: ^: m to the power 0.5 has no unit\n");
    run("clear 100+50j_ohm 2_A *", "200+100j_V\n");
    run("clear 1_ft to in", "12_in\n");
    run("clear 1_psi to kPa", "6.89475729317_kPa\n");
    run("clear 1_bar to psi", "14.503773773_psi\n");
    run("clear 1_L to m^3", "0.001_m^3\n");
    run("clear 2.5_kg", "2.5_kg\n");
    run("clear 2500_g 1 *", "2500_g\n");
    run("clear 1_kg 1 /", "1_kg\n");
    run("clear 1_lb to g", "453.59237_g\n");
    run("clear 60_km/h to m/s", "16.6666666667_m/s\n");
    run("clear 1_eV to J", "1.602176634e-19_J\n");
    run("clear 1_kWh to MJ", "3.6_MJ\n");
    run("clear 1_m to s", "calc: to s: m and s aren't the same kind of unit\n");
    run("clear 5 to mm", "calc: to mm: 5 has no unit (5_mm: with one)\n");
    run("clear 5_xyz", "calc: 5_xyz: 'xyz' isn't a unit calc knows (calc help: units)\n");
    run("clear 5_V sin", "calc: sin: 5_V has a unit (uval drops it)\n");
    run("clear 1_in 25.4_mm eq", "1\n");
    run("clear 1_in 25_mm gt", "1\n");
    run("clear 1_in 25_mm max", "1_in\n");
    run("clear 5_V uval", "5\n");
    run("clear 5_V sto u 1", "1\n");
    run("rcl u", "5_V\n");
    run("", "2:  1\n1:  5_V\n");
    printf("   /fram/calc: %.*s", file_len, file);
    run("purge u clear 1_mA 10_kohm * to V", "10_V\n");
    run("clear 1_uF 1_kohm *", "1_ms\n");
    run("clear 1_mH 1_uF * sqrt 2 pi * * inv", "5.03292121045_kHz\n");
    run("clear 3_V 4_V r2c", "3+4j_V\n");
    run("clear 5_V neg abs", "5_V\n");
    run("clear 1_V 1_s 1_A dup rot", "1_s\n");
    run("hex clear 5_V", "5_V\n");
    run("dec", "5_V\n");
    run("clear 2_m 0.1_s ^", "calc: ^: the power 0.1_s can't have a unit\n");
    run("clear 5_V 10 %", "0.5_V\n");
    run("clear 1_m 1_m /", "1\n");
    run("clear 1_cm to in", "0.393700787402_in\n");
    run("clear 1_d to h", "24_h\n");
    run("clear 1_m to MIN", "calc: to MIN: 'MIN' isn't a unit calc knows (calc help: units)\n");
    run("clear 1_V TO mV", "1000_mV\n");                     // the unit after to keeps its case
    run("def vr 1k_ohm * to mV", "vr       1k_ohm * to mV\n");
    run("clear 2_mA vr", "2000_mV\n");
    run("def bad to xyz", "calc: def bad: to xyz: 'xyz' isn't a unit calc knows (calc help: units)\n");
    run("purge vr clear 1 to", "calc: to: needs a unit after it (1_in to mm)\n");
    run("dup dup dup dup dup dup dup dup dup dup dup dup dup", "1.23456789012+1.23456789012j_kg*m^2/s^3\n(the stack isn't kept: /fram/calc would be over 1 KB (drop or clear some levels))\n",
        "clear 1.23456789012+1.23456789012j_kg*m^2/s^3");       // 14 levels: over 1 KB
    run("clear", "(stack empty)\n");
    printf("-- step 4a (2026-12-19): vectors\n");
    run("clear", "(stack empty)\n");
    run("clear [36.8 37.0 37.4] mean", "37.0666666667\n");
    run("clear [1,2,3] 10 *", "[10 20 30]\n");
    run("clear [1 2 3] [4 5 6] +", "[5 7 9]\n");
    run("clear [1 2 3] [4 5 6] dot", "32\n");
    run("clear [3 4] abs", "5\n");
    run("clear [1 4 9] sqrt", "[1 2 3]\n");
    run("clear [1 2] [3] cat", "[1 2 3]\n");
    run("clear 10 [1 2 4] /", "[10 5 2.5]\n");
    run("clear [1 2 3] 2 ^", "[1 4 9]\n");
    run("clear [-4 4] sqrt", "[2j 2]\n");
    run("clear [1+2j 3] 1j *", "[-2+1j 3j]\n");
    run("clear [1 2 3] [3 4] +", "calc: +: vectors of 3 and 2 numbers: must be the same\n");
    run("clear [1 2 3] size", "3\n");
    run("clear [1 2 3] 2 get", "2\n");
    run("clear [1 2 3] 4 get", "calc: get: 4: the vector's numbers are 1 to 3\n");
    run("clear [1 2 3] 2 9 put", "[1 9 3]\n");
    run("clear [3 1 2] dup sort -", "[2 -1 -1]\n");
    run("clear [1 2 3 4] sdev", "1.29099444874\n");
    run("clear [1] sdev", "calc: sdev: needs two numbers or more\n");
    run("clear [1 0 0] [0 1 0] cross", "[0 0 1]\n");
    run("clear [1 2 3] [4 5 6] cross", "[-3 6 -3]\n");
    run("clear [1 2] [4 5 6] cross", "calc: cross: vectors of 3 numbers, not 2 and 3\n");
    run("clear 1 2 3 3 pack", "[1 2 3]\n");
    run("unpack", "3\n");
    run("pack", "[1 2 3]\n");
    run("clear 1 2 5 pack", "calc: pack: 5 numbers, the stack has 2 under it\n");
    run("clear 5 size", "calc: size: needs a vector ([1 2 3]), not 5\n");
    run("clear [1 2] sto v 3 rcl v rcl v *", "[1 4]\n");
    printf("%.*s--\n%.*s", file_len, file, vfile_len < 0 ? 0 : vfile_len, vfile);
    run("", "2:  3\n1:  [1 4]\n");
    run("rcl v + 0.1 *", "[0.2 0.6]\n");
    run("", "2:  3\n1:  [0.2 0.6]\n");
    printf("%.*s--\n%.*s", file_len, file, vfile_len < 0 ? 0 : vfile_len, vfile);
    run("purge v clear", "(stack empty)\n");
    printf("%.*s--\n%.*s", file_len, file, vfile_len < 0 ? 0 : vfile_len, vfile);
    run("clear [1 2] 5_V *", "calc: *: 5_V: units go on numbers, not on vectors (uval drops it)\n");
    run("clear [1_V 2]", "calc: [: 1_V: units go on numbers, not in a vector\n");
    run("clear [1 2]_V", "calc: ]_v: units go on numbers, not on a vector\n");
    run("clear [1 dup]", "calc: [: 'dup' isn't a number (3 pack: a vector of the top 3)\n");
    run("clear [[1 2] 3]", "calc: [: a vector holds numbers, not vectors (no matrices)\n");
    run("clear [1 2", "calc: '[' without ']'\n");
    run("clear 1 ]", "calc: ']' without '[' before it\n");
    run("clear []", "calc: []: a vector has at least one number\n");
    run("clear [1 2] if 1 then 2 end", "2\n");
    run("clear [1 2] 3 lt", "calc: lt: not for a vector (of 2 numbers)\n");
    run("clear [1 2] [1 2] eq", "1\n");
    run("clear [1 2] 3 ne", "1\n");
    run("clear [1 2] to mm", "calc: to: not for a vector (of 2 numbers)\n");
    run("clear [1 2] 3 swap 4 rot over", "4\n");
    run("clear [0 30 90] sin", "[0 0.5 1]\n");
    run("clear [1 0] inv", "calc: inv: 1/0, division by zero\n");
    run("clear [3 4] [0 1] r2c", "[3 4+1j]\n");
    run("clear [1.5 -2.5] neg ip", "[-1 2]\n");
    run("clear hex [0x10 200 -1]", "[0x10 0xc8 0xffff]\n");
    run("dec clear [4k7 2M] eng", "[4.7k 2M]\n");
    run("dec clear 1 [2 3] cat 4 cat", "[1 2 3 4]\n");
    run("def avg dup sum swap size /", "avg      dup sum swap size /\n");
    run("clear [1 2 6] avg", "3\n");
    run("def w [1 2.2M 3] sum", "w        [ 1 2.2M 3 ] sum\n");
    run("w", "2200004\n");
    run("def x [1 2", "calc: def x: '[' without ']'\n");
    run("clear [1] 2 64 for i i cat next", "[1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29\n 30 31 32 33 34 35 36 37 38 39 40 41 42 43 44 45 46 47 48 49 50 51 52 53 54 55\n 56 57 58 59 60 61 62 63 64]\n");
    run("clear [1 2] [3 4] 1 5 for i over cat next size", "12\n");
    run("clear [1 2 3] 3 / dup", "[0.333333333333 0.666666666667 1]\n");
    printf("%.*s--\n%.*s", file_len, file, vfile_len < 0 ? 0 : vfile_len, vfile);
    vfile[0] = '7';   // calc.vec isn't the one /fram/calc names: said, not used
    run("", "(stack empty)\n(2 vectors lost: /fram/calc.vec doesn't match /fram/calc)\n");
    run("1", "1\n(2 vectors lost: /fram/calc.vec doesn't match /fram/calc)\n");
    printf("%.*s--\n%.*s", file_len, file, vfile_len < 0 ? 0 : vfile_len, vfile);
    run("clear [1 2 3] sum", "6\n");
    run("clear 1 2 cat -1 cat", "[1 2 -1]\n");
    run("-s|[1 2 3] 2 *", "2:  [1 2 -1]\n1:  [2 4 6]\n");
    run("-s|", "3:  [1 2 -1]\n2:  [2 4 6]\n1:  [2 4 6]\n");
    run("1 +", "[3 5 7]\n");
    run("size", "3\n", "[5 6 7]");
    run("clear [1 2 3] 2 min", "[1 2 2]\n");
    run("clear 5_V [1 2] 1 get", "1\n");
    run("clear 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 size", "calc: size: needs a vector ([1 2 3]), not 16\n");
    run("[1 2] clear 0 pack", "calc: pack: 0: how many numbers? 1 or more\n");
    run("clear [1e999]", "calc: [: 1e999 is too large\n");
    run("clear [0 1 0.1+0.2j] neg", "[0 -1 -0.1-0.2j]\n");
    run("", "1:  [0 -1 -0.1-0.2j]\n");
    run("clear [1] 2 64 for i i cat next 7 /", "[0.142857142857 0.285714285714 0.428571428571 0.571428571429 0.714285714286\n 0.857142857143 1 1.14285714286 1.28571428571 1.42857142857 1.57142857143\n 1.71428571429 1.85714285714 2 2.14285714286 2.28571428571 2.42857142857\n 2.57142857143 2.71428571429 2.85714285714 3 3.14285714286 3.28571428571\n 3.42857142857 3.57142857143 3.71428571429 3.85714285714 4 4.14285714286\n 4.28571428571 4.42857142857 4.57142857143 4.71428571429 4.85714285714 5\n 5.14285714286 5.28571428571 5.42857142857 5.57142857143 5.71428571429\n 5.85714285714 6 6.14285714286 6.28571428571 6.42857142857 6.57142857143\n 6.71428571429 6.85714285714 7 7.14285714286 7.28571428571 7.42857142857\n 7.57142857143 7.71428571429 7.85714285714 8 8.14285714286 8.28571428571\n 8.42857142857 8.57142857143 8.71428571429 8.85714285714 9 9.14285714286]\n");
    run("sum", "297.142857143\n");
    run("clear [1] 2 64 for i i cat next dup * sum", "89440\n");
    run("clear [1] 2 64 for i i cat next dup sq", "calc: sq: no room for 64 numbers more: 64 of 64 in use (all vectors together)\n");
    run("clear [1] 2 65 for i i cat next", "calc: cat: no room for 1 numbers more: 64 of 64 in use (all vectors together)\n");
    run("5 sto stack", "calc: sto stack: that's a word of calc's own\n");
    run("purge avg purge w clear", "(stack empty)\n");
    file_len = -1;
    run("0x10", "0x10   16\n");                    // a new board: ws 16
    run("dec clear", "(stack empty)\n");
    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
