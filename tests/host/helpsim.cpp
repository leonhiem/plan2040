// helpsim: the shell's help, and help <name> (2026-12-05) for a program,
// a builtin, a device (with and without a text), a mount, and a mistake.
#include <cstdio>
#include <stdint.h>
#include "kernel/task.h"
#include "kernel/fs.h"
uint64_t fake_now = 0;
void task_register(const char*, task_fn_t, uint32_t){}
static const char *input=
  "help\n"
  "help wc\n"
  "help cp\n"
  "cp /fram/a\n"
  "help sleep\n"
  "help /dev/lamp\n"
  "help lamp\n"
  "help /dev/heater\n"
  "help /fram\n"
  "help /fram/\n"
  "help nope\n"
  "help a b\n";
static int inpos;
int getchar_timeout_us(uint32_t){ if(!input[inpos]) return -1; return (unsigned char)input[inpos++]; }
void jobs_init(); void task_shell(); void prog_wc_register(); void prog_cpmv_register(); void dev_fram_register();
extern unsigned char mem[];
static int rd(char *b, int n){ return snprintf(b, n, "off\n"); }
static const device_t lamp = {"/dev/lamp", 0, 0, rd, 0, 0, "read: on or off; write: on or off. The lamp output"};
static const device_t heater = {"/dev/heater", 0, 0, rd, 0};       // no help text (yet)
int main(){
  fs_register(&lamp); fs_register(&heater); dev_fram_register();
  prog_wc_register(); prog_cpmv_register();
  jobs_init(); for(int i=0;i<600;i++){ task_shell(); fake_now+=30000; }
}
