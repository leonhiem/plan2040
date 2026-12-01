// procsim: /proc, the job slots as files (dev/proc.cpp, kernel/jobs.cpp)
// clone, run once, out, kill, background jobs, the "busy" rule, errors in
// words, and slots freed in time (a reservation after 60 s, a finished
// run-once job after 60 s).
#include <cstdio>
#include <cstring>
#include <stdint.h>
#include "kernel/task.h"
#include "kernel/fs.h"
uint64_t fake_now = 0;
// the job slots are real tasks on the board; here a tiny scheduler runs them
static task_fn_t fns[40]; static int nfn;
void task_register(const char*, task_fn_t f, uint32_t){ fns[nfn++]=f; }
static const char *input; static size_t inpos;
int getchar_timeout_us(uint32_t){ if(!input||!input[inpos]) return -1; return (unsigned char)input[inpos++]; }
void prog_cat_register(); void prog_echo_register(); void prog_ls_register(); void prog_mkfs_register();
void prog_toggle_register(); void prog_df_register(); void prog_rm_register();
void dev_fram_register(); void dev_proc_register(); void jobs_init(); void task_shell();
extern unsigned char mem[];
static bool lamp; static bool pressed;
static int lamp_read(char *b, int n){ return snprintf(b,n,lamp?"on\n":"off\n"); }
static int lamp_write(const char *b, int n){ if(n>=2&&!strncmp(b,"on",2)){lamp=true;return n;} if(n>=3&&!strncmp(b,"off",3)){lamp=false;return n;} return -1; }
static int btn_read(char *b, int n){ bool p=pressed; pressed=false; return snprintf(b,n,p?"1\n":"0\n"); }
static const device_t dlamp={"/dev/lamp",0,0,lamp_read,lamp_write};
static const device_t dbtn={"/dev/buttons/lamp",0,0,btn_read,0};
// 30 ms a tick; the shell reads a line, then every job slot runs once
static void run(const char *in, int ticks){ input=in; inpos=0; for(int i=0;i<ticks;i++){ task_shell(); for(int k=0;k<nfn;k++) fns[k](); fake_now+=30000; } }
static void say(const char *s){ printf("\n--- %s ---\n", s); }
int main(){
  memset(mem,0,8192);
  fs_register(&dlamp); fs_register(&dbtn);
  dev_fram_register(); dev_proc_register();
  prog_cat_register(); prog_echo_register(); prog_ls_register(); prog_mkfs_register();
  prog_toggle_register(); prog_df_register(); prog_rm_register(); jobs_init();
  run("mkfs /fram\n" "kill %1\n", 80);   // the boot script's toggle job

  say("an empty /proc");
  run("ls /proc\n" "jobs\n" "df\n", 100);

  say("clone, run once, read the output, kill");
  run("cat /proc/clone\n" "ls /proc\n" "ls /proc/1\n" "cat /proc/1/status\n" "jobs\n", 150);
  run("echo run cat /dev/lamp > /proc/1/ctl\n", 50);
  run("cat /proc/1/status\n" "cat /proc/1/cmd\n" "cat /proc/1/out\n" "ls -l /proc/1\n" "jobs\n", 150);

  say("a second run-once job while 1 holds the output: busy");
  run("cat /proc/clone\n" "echo run echo hi > /proc/2/ctl\n" "cat /proc/2/status\n", 100);
  run("echo kill > /proc/1/ctl\n" "ls /proc\n", 60);
  run("echo run echo hello there | cat > /proc/2/ctl\n", 50);
  run("cat /proc/2/status\n" "cat /proc/2/out\n" "echo run echo again > /proc/2/ctl\n" "kill %2\n" "ls /proc\n", 150);

  say("a background job through /proc: the same as & at the prompt");
  run("cat /proc/clone\n" "echo \"run toggle /dev/buttons/lamp /dev/lamp &\" > /proc/1/ctl\n", 80);
  run("cat /proc/1/status\n" "cat /proc/1/cmd\n" "cat /proc/1/out\n" "jobs\n", 100);
  pressed=true; run("", 20);
  run("cat /dev/lamp\n" "echo kill > /proc/1/ctl\n" "jobs\n", 100);

  say("& at the prompt shows in /proc too");
  run("toggle /dev/buttons/lamp /dev/lamp &\n" "ls /proc\n" "cat /proc/1/status\n" "cat /proc/1/cmd\n" "kill %1\n" "ls /proc\n", 150);

  say("a run-once job that fails says why");
  run("cat /proc/clone\n" "echo run cat /dev/nope > /proc/1/ctl\n", 80);
  run("cat /proc/1/status\n" "cat /proc/1/out\n" "jobs\n" "echo kill > /proc/1/ctl\n", 120);

  say("refused, in words");
  run("cat /proc/clone\n"
      "echo run sleep 100 > /proc/1/ctl\n"
      "echo run nope > /proc/1/ctl\n"
      "echo 'run cat > /fram/x' > /proc/1/ctl\n"
      "echo 'run cat \"/dev/lamp' > /proc/1/ctl\n"
      "echo 'run cat /dev/lamp |' > /proc/1/ctl\n"
      "echo hello > /proc/1/ctl\n"
      "echo x > /proc/1/status\n"
      "echo x > /proc/clone\n"
      "echo run cat /dev/lamp > /proc/9/ctl\n"
      "cat /proc/9/status\n"
      "cat /proc/1\n"
      "cat /proc/1/nope\n"
      "rm /proc/1/ctl\n"
      "mkfs /proc\n"
      "cat /proc/1/status\n", 600);

  say("a reservation nobody uses is freed after 60 s, and says so");
  run("cat /proc/clone\n", 40);
  run("ls /proc\n", 400);       // ~1 s: still there
  run("ls /proc\n", 1700);      // ~13 s: still there (10 s was too short to type the ctl line)
  run("ls /proc\n" "echo run cat /dev/lamp > /proc/1/ctl\n" "cat /proc/1/status\n", 100);   // ~64 s: gone
  run("cat /proc/clone\n" "echo kill > /proc/1/ctl\n" "cat /proc/1/status\n", 100);        // used again: plain "no job"

  say("a finished job nobody reads is freed after 60 s");
  run("cat /proc/clone\n" "echo run cat /dev/lamp > /proc/1/ctl\n", 80);
  run("cat /proc/1/status\n", 1000);
  run("ls /proc\n", 1100);
  run("ls /proc\n" "jobs\n", 60);

  say("all slots: clone says so");
  for(int i=0;i<20;i++) run("cat /proc/clone > /fram/c\n", 3);
  run("cat /proc/clone\n" "toggle /dev/buttons/lamp /dev/lamp &\n" "ls /proc\n", 80);
  printf("\n");
}
