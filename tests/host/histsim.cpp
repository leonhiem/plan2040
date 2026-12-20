// histsim: the shell's history (2026-12-20): Up and Down at the real
// shell, /dev/history. ESC is shown as ^[ and a carriage return as ^M, so
// the drawing can be read in the expected output.
#include <cstdio>
#include <cstring>
#include <stdint.h>
#include <unistd.h>
#include "kernel/task.h"
#include "kernel/fs.h"
uint64_t fake_now = 0;
static task_fn_t fns[40]; static int nfn;
void task_register(const char*, task_fn_t f, uint32_t){ fns[nfn++]=f; }
static const char *input; static size_t inpos;
int getchar_timeout_us(uint32_t){ if(!input||!input[inpos]) return -1; return (unsigned char)input[inpos++]; }
void prog_cat_register(); void prog_echo_register(); void prog_mkfs_register(); void prog_calc_register(); void prog_grep_register();
void dev_fram_register(); void dev_history_register(); void jobs_init(); void task_shell();
extern unsigned char mem[];
static void run(const char *in, int ticks){ input=in; inpos=0; for(int i=0;i<ticks;i++){ task_shell(); for(int k=0;k<nfn;k++) fns[k](); fake_now+=30000; } }
#define UP   "\x1b[A"
#define DOWN "\x1b[B"
int main(){
  FILE *t = tmpfile();                       // what the terminal gets, escapes made visible at the end
  int real = dup(1); fflush(stdout); dup2(fileno(t), 1);
  memset(mem,0,8192);
  dev_fram_register(); dev_history_register(); prog_cat_register(); prog_echo_register(); prog_mkfs_register(); prog_calc_register(); prog_grep_register(); jobs_init();
  printf("--- no history yet: Up and Down do nothing ---\n");
  run("", 20);
  run(UP DOWN "echo one\n", 10);
  printf("\n--- Up, Enter; Up twice; the end changed ---\n");
  run("echo two\n", 5);
  run(UP "\n", 5);
  run(UP UP "\n", 5);
  run(UP "\x7f\x7f\x7fthree\n", 5);
  printf("\n--- Up past the oldest stays there; Down: back to what was typed ---\n");
  run("echo hal" UP UP UP UP UP UP UP DOWN DOWN DOWN DOWN DOWN DOWN DOWN "f\n", 5);
  printf("\n--- empty lines and the same line twice: not kept; ESC O A too ---\n");
  run("\n\necho x\necho x\n", 10);
  run("\x1bOA\x1bOA\n", 5);
  run("cat /dev/history\n", 5);
  run("cat /dev/history | grep one\n", 5);
  printf("\n--- other keys (Left, Delete, a lone ESC) do nothing; Ctrl-R as before ---\n");
  run("echo a\x1b[D\x1b[3~b\x1b", 3);
  run("c\x12\n", 5);
  printf("\n--- a key split over two ticks ---\n");
  run("\x1b", 1); run("[", 1); run("A\n", 5);
  printf("\n--- calc -i shares it; cat > file stays out ---\n");
  run("mkfs /fram\ncalc -i\n1 2 +\n", 10);
  run(UP "\n", 5);
  run("q\n", 3);
  run("cat > /fram/a\n", 3);
  run("secret" UP "\n.\n", 5);
  run("cat /fram/a\n", 5);
  run("cat /dev/history | grep secret\n", 5);
  run(UP UP UP "", 3); run(DOWN DOWN DOWN "\n", 3);
  printf("\n--- a line over 80 columns: a fresh line ---\n");
  run("echo 345678901234567890123456789012345678901234567890123456789012345678901234567890123456789012345\n", 5);
  run(UP UP DOWN "\n", 5);
  printf("\n--- full: the oldest go, 1 KB at most, whole lines ---\n");
  for (int i = 0; i < 300; i++) { char l[40]; snprintf(l, sizeof l, "echo line%d%.*s\n", i, i % 9, "........."); run(l, 2); }
  { char b[1200]; int n = fs_read(fs_open("/dev/history"), b, sizeof b); int nl = 0;
    for (int i = 0; i < n; i++) nl += b[i] == '\n';
    printf("%d bytes, %d lines, first: %.*s, ends in a newline: %s\n", n, nl, (int)strcspn(b, "\n"), b, b[n-1]=='\n' ? "yes" : "no"); }
  for (int i = 0; i < 100; i++) run(UP, 1);
  run("\n", 3);
  printf("\n");
  fflush(stdout); dup2(real, 1); rewind(t);
  for (int c; (c = fgetc(t)) != EOF; ) if (c == 27) printf("^["); else if (c == '\r') printf("^M"); else putchar(c);
}
