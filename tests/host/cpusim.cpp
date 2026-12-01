// cpusim: cpu <board> <command line> (prog/cpu.cpp). This board is "beta",
// with the real shell, jobs and /proc; the other board, "alpha", is a fake
// /n/alpha mount that plays its /proc: clone, ctl, status, out, kill, as
// dev/proc.cpp answers over 9P. It can be busy, fail, or never finish.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <stdint.h>
#include "kernel/task.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
uint64_t fake_now = 0;
static task_fn_t fns[40]; static int nfn;
void task_register(const char*, task_fn_t f, uint32_t){ fns[nfn++]=f; }
static const char *input; static size_t inpos;
int getchar_timeout_us(uint32_t){ if(!input||!input[inpos]) return -1; return (unsigned char)input[inpos++]; }
// The link, faked: cpu waits "while serving"; here that only lets time pass.
static int polls;
bool link_any_started(void){ return true; }
void link_poll(void){ polls++; fake_now += 1000; }
int sysname_get(char *b, int n){ return snprintf(b, n, "beta"); }
void prog_cat_register(); void prog_echo_register(); void prog_ls_register(); void prog_mkfs_register();
void prog_toggle_register(); void prog_grep_register(); void prog_wc_register(); void prog_cpu_register();
void dev_fram_register(); void dev_proc_register(); void jobs_init(); void task_shell();
extern unsigned char mem[];
static bool lamp; static bool pressed;
static int lamp_read(char *b, int n){ return snprintf(b,n,lamp?"on\n":"off\n"); }
static int lamp_write(const char *b, int n){ if(n>=2&&!strncmp(b,"on",2)){lamp=true;return n;} if(n>=3&&!strncmp(b,"off",3)){lamp=false;return n;} return -1; }
static int btn_read(char *b, int n){ bool p=pressed; pressed=false; return snprintf(b,n,p?"1\n":"0\n"); }
static const device_t dlamp={"/dev/lamp",0,0,lamp_read,lamp_write};
static const device_t dbtn={"/dev/buttons/lamp",0,0,btn_read,0};
static int name_read(char *b, int n){ return snprintf(b,n,"beta\n"); }
static const device_t dname={"/dev/sysname",0,0,name_read,0};   // the shell reads it (prompt, cpu alpha)

/* ── alpha's /proc, played ─────────────────────────────────────────── */
enum { FREE, RESERVED, STARTING, DONE, FAILED, RUNNING };
static struct { int state; char cmd[100]; int polls_left; char out[3100]; int outlen; char why[96]; } aj[5];
static int busy_writes;     // the next this many runs: busy (another board's run holds the output)
static int a_reads, a_writes;
static int a_id(const char *name, const char **file){   // "proc/3/ctl" -> 3, "ctl"
  if (strncmp(name, "proc/", 5)) return -1;
  char *e; long id = strtol(name + 5, &e, 10);
  if (e == name + 5 || id < 1 || id > 4) return -1;
  *file = *e == '/' ? e + 1 : e;
  return (int)id;
}
static int a_pread(const char *name, char *b, int len, uint32_t off){
  a_reads++;
  char v[200]; int n;
  if (!strcmp(name, "proc/clone")) {
    if (len == 0 || off) return 0;
    for (int i = 1; i <= 4; i++) if (aj[i].state == FREE) { aj[i].state = RESERVED; return snprintf(b, len, "%d\n", i); }
    werrstr("no free job slots (max 4)"); return -1;
  }
  const char *f; int id = a_id(name, &f);
  if (id < 0 || aj[id].state == FREE) { werrstr("'%s': file does not exist", name); return -1; }
  if (len == 0) return 0;
  if (!strcmp(f, "status")) {
    switch (aj[id].state) {
    case RESERVED: n = snprintf(v, sizeof v, "reserved\n"); break;
    case STARTING:
      if (aj[id].polls_left > 0 && --aj[id].polls_left == 0) aj[id].state = DONE;
      n = snprintf(v, sizeof v, aj[id].state == DONE ? "done\n" : "starting\n"); break;
    case DONE: n = snprintf(v, sizeof v, "done\n"); break;
    case FAILED: n = snprintf(v, sizeof v, "failed: %s\n", aj[id].why); break;
    default: n = snprintf(v, sizeof v, "running\n");
    }
  } else if (!strcmp(f, "cmd")) n = snprintf(v, sizeof v, "%s\n", aj[id].cmd);
  else if (!strcmp(f, "out")) {
    if (off >= (uint32_t)aj[id].outlen) return 0;
    n = aj[id].outlen - off; if (n > len) n = len; if (n > 1024) n = 1024;   // one 9P read
    memcpy(b, aj[id].out + off, n); return n;
  } else { werrstr("'%s': file does not exist", f); return -1; }
  if (off >= (uint32_t)n) return 0;
  n -= off; if (n > len) n = len; memcpy(b, v + off, n); return n;
}
static int a_read(const char *name, char *b, int len){ return a_pread(name, b, len, 0); }
static int a_write(const char *name, const char *b, int len, bool){
  a_writes++;
  const char *f; int id = a_id(name, &f);
  if (id < 0 || aj[id].state == FREE || strcmp(f, "ctl")) { werrstr("'%s': file does not exist", name); return -1; }
  char m[120]; snprintf(m, sizeof m, "%.*s", len, b); m[strcspn(m, "\n")] = 0;
  if (!strcmp(m, "kill")) { aj[id].state = FREE; return len; }
  if (strncmp(m, "run ", 4)) { werrstr("'%s': not a ctl message (run <command line>, kill)", m); return -1; }
  const char *c = m + 4;
  if (busy_writes > 0) { busy_writes--; werrstr("busy: one run at a time (job 9), try again"); return -1; }
  if (!strcmp(c, "sleep 5")) { werrstr("sleep: a shell builtin, not a program"); return -1; }
  snprintf(aj[id].cmd, sizeof aj[id].cmd, "%s", c);
  int l = strlen(c);
  if (l && c[l-1] == '&') { aj[id].state = RUNNING; return len; }
  aj[id].state = STARTING; aj[id].polls_left = 2; aj[id].outlen = 0;
  if (!strcmp(c, "cat /dev/sysname")) aj[id].outlen = snprintf(aj[id].out, sizeof aj[id].out, "alpha\n");
  else if (!strcmp(c, "cat /dev/rtc | grep 2026")) aj[id].outlen = snprintf(aj[id].out, sizeof aj[id].out, "2026-12-02 10:00:00\n");
  else if (!strcmp(c, "echo \"a  b\"")) aj[id].outlen = snprintf(aj[id].out, sizeof aj[id].out, "a  b\n");
  else if (!strcmp(c, "hang")) aj[id].polls_left = 0;                     // never done
  else if (!strcmp(c, "big")) { for (int i = 0; i < 3000; i++) aj[id].out[i] = (i % 60 == 59) ? '\n' : 'a' + (i / 60) % 26; aj[id].outlen = 3000; }
  else if (!strcmp(c, "cat /dev/nope")) { aj[id].state = FAILED; snprintf(aj[id].why, sizeof aj[id].why, "cat: /dev/nope: no such device or file"); }
  return len;
}
static int a_remove(const char*){ return -1; }
static int a_list(int i, char *name, int nl, int *size){ *size = 0; if (i == 0) { snprintf(name, nl, "proc/"); return 0; } return -1; }
static int a_listdir(const char *dir, int i, char *name, int nl, int *size){
  *size = 0;
  if (strcmp(dir, "proc")) return -1;
  if (i == 0) { snprintf(name, nl, "clone"); return 0; }
  for (int id = 1; id <= 4; id++) if (aj[id].state != FREE && --i == 0) { snprintf(name, nl, "%d/", id); return 0; }
  return -1;
}
static int a_format(void){ return -1; }
static int a_df(int*, int*){ werrstr("df over 9P: not yet"); return -1; }
static const mount_t alpha = { "/n/alpha", a_read, a_write, a_remove, a_list, a_format, a_df, 0, 0, a_listdir, a_pread };

static void slots(){
  printf("  [alpha's slots:");
  for (int i = 1; i <= 4; i++) if (aj[i].state != FREE) printf(" %d=%s", i, (const char*[]){"free","reserved","starting","done","failed","running"}[aj[i].state]);
  printf("]\n");
}
static void run(const char *in, int ticks){ input=in; inpos=0; for(int i=0;i<ticks;i++){ task_shell(); for(int k=0;k<nfn;k++) fns[k](); fake_now+=30000; } }
static void say(const char *s){ printf("\n--- %s ---\n", s); }

int main(){
  memset(mem,0,8192);
  fs_register(&dlamp); fs_register(&dbtn); fs_register(&dname);
  dev_fram_register(); dev_proc_register(); fs_mount(&alpha);
  prog_cat_register(); prog_echo_register(); prog_ls_register(); prog_mkfs_register();
  prog_toggle_register(); prog_grep_register(); prog_wc_register(); prog_cpu_register(); jobs_init();
  run("mkfs /fram\n" "kill %1\n", 80);

  say("run once on alpha: the output is cpu's, so it pipes");
  run("cpu alpha cat /dev/sysname\n", 30); slots();
  run("cpu alpha 'cat /dev/rtc | grep 2026'\n", 30);
  run("cpu alpha cat /dev/sysname | wc -c\n", 30);
  run("cpu alpha 'echo \"a  b\"'\n", 30); slots();

  say("bigger than one 9P read (3000 bytes in 1 KB pieces)");
  run("cpu alpha big | wc\n", 30); slots();

  say("a failure there, in words; the slot is freed");
  run("cpu alpha cat /dev/nope\n", 30); slots();
  run("cpu alpha sleep 5\n", 30); slots();

  say("busy: retried, and given up after 1 s");
  busy_writes = 3; polls = 0;
  run("cpu alpha cat /dev/sysname\n", 30); printf("  (waited %d polls)\n", polls); slots();
  busy_writes = 1000;
  run("cpu alpha cat /dev/sysname\n", 30); slots(); busy_writes = 0;

  say("never done: cpu says so after 5 s, the job is left for /proc to free");
  run("cpu alpha hang\n", 30); slots();
  run("cpu alpha kill 1\n", 30); slots();

  say("a background job there, jobs, kill");
  run("cpu alpha 'toggle /dev/buttons/lamp /dev/lamp &'\n" "cpu alpha jobs\n", 60); slots();
  run("cpu alpha kill %1\n" "cpu alpha jobs\n" "cpu alpha kill 3\n", 60); slots();

  say("this board (beta): & jobs kill work, a run-once job can't");
  run("cpu beta 'toggle /dev/buttons/lamp /dev/lamp &'\n" "cpu beta jobs\n" "jobs\n", 80);
  pressed = true; run("", 5); run("cat /dev/lamp\n", 20);
  run("cpu beta kill 1\n" "jobs\n" "cpu beta cat /dev/lamp\n" "cpu beta jobs\n", 80);

  say("cpu alpha alone: the lines typed run on alpha, as typed");
  run("cpu alpha\n" "cat /dev/sysname\n" "cat /dev/rtc | grep 2026\n" "echo \"a  b\"\n" "\n" "cat /dev/nope\n"
      "toggle /dev/buttons/lamp /dev/lamp &\n" "jobs\n" "kill 1\n" "kill %3\n" "jobs\n" "help\n" "exit\n" "cat /dev/lamp\n", 200);
  slots();
  run("cpu alpha\n" "cat /dev/sysname\n" "\x04" "cat /dev/lamp\n", 60);
  run("cpu alpha\n" "cat /dev/sys\x04name\n" "exit\n", 60);   // Ctrl-D in a half-typed line: ignored
  run("cpu beta\n" "cpu gamma\n" "cpu alpha jobs\n" "cpu alpha | wc\n", 80);

  say("mistakes, in words");
  run("cpu\n" "cpu alpha\n" "cpu gamma cat /dev/sysname\n" "cpu alpha kill\n" "cpu alpha kill x\n"
      "cpu alpha kill 4\n" "cpu beta kill 9\n", 200);
  printf("\nalpha saw %d reads, %d writes\n", a_reads, a_writes);
}
