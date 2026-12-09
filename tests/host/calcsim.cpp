// calcsim: calc at the real shell, 2026-12-05 (programs: 2026-12-06): one line at a time (the
// stack kept in the real FRAM filesystem), and the calc -i session (the
// calc> prompt, empty Enter, help, q and Ctrl-D back to the % prompt).
#include <cstdio>
#include <cstring>
#include <stdint.h>
#include "kernel/task.h"
#include "kernel/fs.h"
uint64_t fake_now = 0;
static task_fn_t fns[40]; static int nfn;
void task_register(const char*, task_fn_t f, uint32_t){ fns[nfn++]=f; }
static const char *input; static size_t inpos;
int getchar_timeout_us(uint32_t){ if(!input||!input[inpos]) return -1; return (unsigned char)input[inpos++]; }
void prog_cat_register(); void prog_echo_register(); void prog_mkfs_register(); void prog_calc_register();
void dev_fram_register(); void jobs_init(); void task_shell();
extern unsigned char mem[];
static void run(const char *in, int ticks){ input=in; inpos=0; for(int i=0;i<ticks;i++){ task_shell(); for(int k=0;k<nfn;k++) fns[k](); fake_now+=30000; } }
int main(){
  memset(mem,0,8192);
  dev_fram_register(); prog_cat_register(); prog_echo_register(); prog_mkfs_register(); prog_calc_register(); jobs_init();
  run("mkfs /fram\n"
      "calc 3 4 +\n"
      "calc 2 *\n"
      "calc 37.5 36.8 -\n"
      "calc\n"
      "cat /fram/calc\n"
      "calc 2 sqrt > /fram/x\n"
      "cat /fram/x | calc 2 *\n"
      "calc 1 0 /\n", 300);
  printf("\n--- the session ---\n");
  run("calc -i\n"
      "clear 1 2 +\n"
      "\n"                       // empty Enter: dup
      "*\n"
      "30 sin\n"
      "+ foo\n"
      "q\n"
      "calc\n"
      "calc -i\n"
      "5\n"
      "\x04"                     // Ctrl-D: back
      "calc\n"
      "calc -i | wc\n", 400);
  printf("\n--- programs (step 2), in the real FRAM filesystem ---\n");
  run("calc def c2f 1.8 * 32 +\n"
      "calc clear 37.5 c2f\n"
      "calc def par over over * rot rot + /\n"
      "calc 1000 470 par\n"
      "cat /fram/calc.prog\n"
      "calc -i\n"
      "def dbl 2 *\n"
      "clear 21 dbl\n"
      "def\n"
      "q\n"
      "calc purge dbl\n"
      "cat /fram/calc.prog\n", 400);
  printf("\n");
}
