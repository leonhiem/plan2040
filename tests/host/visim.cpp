#define _GNU_SOURCE 1
// visim: vi (prog/vi.cpp) at the real shell, 2026-12-12: the shell hands
// it the console (shell_take_console), keys are typed a tick's worth at a
// time, and what vi wrote is read back with cat from the real FRAM
// filesystem. The screen's escape codes are left out of the output
// (stdout passes through plain() below): a cursor move becomes a new
// line, the rest is dropped, so the expected output stays readable.
#include <cstdio>
#include <cstring>
#include <stdint.h>
#include <unistd.h>
#include "kernel/task.h"
#include "kernel/fs.h"
uint64_t fake_now = 0;
static FILE *real;
static int st;                   // 0 text, 1 after ESC, 2 inside ESC [ ...
static ssize_t plain(void *, const char *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        char c = b[i];
        if (st == 0) { if (c == 27) st = 1; else fputc(c, real); }
        else if (st == 1) st = c == '[' ? 2 : 0;           // ESC 7, ESC 8: one character
        else if (c >= 0x40 && c <= 0x7e) { if (c == 'H') fputc('\n', real); st = 0; }
    }
    return (ssize_t)n;
}
static task_fn_t fns[40]; static int nfn;
void task_register(const char*, task_fn_t f, uint32_t){ fns[nfn++]=f; }
static const char *input; static size_t inpos;
static int per_tick = 1000;      // keys handed over per tick (vi gets them as typed)
static int given;
int getchar_timeout_us(uint32_t){ if(!input||!input[inpos]||given>=per_tick) return -1; given++; return (unsigned char)input[inpos++]; }
void prog_cat_register(); void prog_echo_register(); void prog_mkfs_register(); void prog_vi_register(); void prog_wc_register();
void dev_fram_register(); void jobs_init(); void task_shell();
extern unsigned char mem[];
#define SIZE "\x1b[8;40R"   // the terminal answers: 8 rows, 40 columns
static void run(const char *in, int ticks){ input=in; inpos=0; for(int i=0;i<ticks;i++){ given=0; task_shell(); for(int k=0;k<nfn;k++) fns[k](); fake_now+=30000; } fflush(stdout); }
int main(){
  real = fdopen(dup(1), "w");
  cookie_io_functions_t io = { 0, plain, 0, 0 };
  stdout = fopencookie(0, "w", io);
  memset(mem,0,8192);
  dev_fram_register(); prog_cat_register(); prog_echo_register(); prog_mkfs_register(); prog_vi_register(); prog_wc_register(); jobs_init();
  run("mkfs /fram\n", 20);
  printf("\n--- a new file: i, typing, Enter, ESC, :wq ---\n");
  run("vi /fram/a\n", 3); run(SIZE, 1);
  run("ihello\rworld\x1b:wq\r", 10);
  run("cat /fram/a\n", 10);
  run("cat >> /fram/a\nappended\n.\n", 10);     // vi ended the file with a newline: a line of its own
  run("cat /fram/a\n", 10);
  printf("\n--- x, dd, o, a, the arrows, :w then :q ---\n");
  run("echo hello > /fram/a\necho world >> /fram/a\n", 10);
  run("vi /fram/a\n", 3); run(SIZE, 1);
  run("xx", 2);                            // "llo"
  run("\x1b[B", 2);                        // down (an arrow)
  run("dd", 2);                            // world gone
  run("onew line\x1b", 3);                 // below llo
  run("k" "a!\x1b", 3);                    // "l!lo"
  run(":w\r", 3);
  run(":q\r", 3);
  run("cat /fram/a\n", 10);
  printf("\n--- :q refuses with changes; :q! quits without writing ---\n");
  run("vi /fram/a\n", 3); run(SIZE, 1);
  run("dd:q\r", 3);
  run(":q!\r", 3);
  run("cat /fram/a\n", 10);
  printf("\n--- backspace while typing, ESC with the next key in the same tick ---\n");
  run("vi /fram/b\n", 3); run(SIZE, 1);
  run("iabcX\x7f\x1bx:wq\r", 5);            // abc, then x deletes c
  run("cat /fram/b\n", 10);
  printf("\n--- the terminal's size answer (ESC [ rows ; cols R), unknown keys ---\n");
  run("vi /fram/b\n", 3); run(SIZE, 1);
  run("\x1b[6;30R" "Z", 3);
  run(":zz\r", 3);
  run(":q\r", 3);
  printf("\n--- over 1 KB to /fram: refused, the old file kept ---\n");
  run("vi /fram/b\n", 3); run(SIZE, 1);
  {
    static char big[1300];
    strcpy(big, "o");
    for (int i = 0; i < 120; i++) strcat(big, "0123456789");
    strcat(big, "\x1b:w\r");
    run(big, 5);
  }
  run(":q!\r", 3);
  run("cat /fram/b\n", 10);
  printf("\n--- Ctrl-L in vi: the screen again; Ctrl-R at the prompt: the line again ---\n");
  run("vi /fram/a\n", 3); run(SIZE, 1);
  run("\x0c", 2);
  run(":q\r", 3);
  run("echo half", 2);
  printf("[a message lands here]");
  run("\x12 typed\n", 5);
  printf("\n--- not at the prompt: in a pipe's input, from a script; mistakes ---\n");
  run("echo x | vi /fram/a\n", 10);
  run("vi /fram/a > /fram/x\n", 10);
  run("cat /fram/x\n", 10);
  run("vi a\n", 10);
  run("vi\n", 10);
  run("echo vi /fram/a > /fram/s\n", 10);
  run("run /fram/s\n", 20);
  printf("\n");
  fflush(stdout); fflush(real);
}
