// moresim: more at the real shell (2026-12-21): pages, b, q, the size
// answers, a file longer than its buffer, and where no one can press a key.
// ESC is shown as ^[; carriage returns are left out.
#include <cstdio>
#include <cstring>
#include <string>
#include <stdint.h>
#include <unistd.h>
#include "kernel/task.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
uint64_t fake_now = 0;
static task_fn_t fns[40]; static int nfn;
void task_register(const char*, task_fn_t f, uint32_t){ fns[nfn++]=f; }
static const char *input; static size_t inpos;
int getchar_timeout_us(uint32_t){ if(!input||!input[inpos]) return -1; return (unsigned char)input[inpos++]; }
void prog_cat_register(); void prog_echo_register(); void prog_mkfs_register(); void prog_more_register(); void prog_vi_register(); void prog_wc_register();
void dev_fram_register(); void jobs_init(); void task_shell();
extern unsigned char mem[];
static void run(const char *in, int ticks){ input=in; inpos=0; for(int i=0;i<ticks;i++){ task_shell(); for(int k=0;k<nfn;k++) fns[k](); fake_now+=30000; } }

static std::string text; static int reads; static bool gone;
static int t_pread(const char *, char *b, int len, uint32_t off)
{
  if (gone) { werrstr("/n/pc: not answering"); return -1; }
  reads++; if (off >= text.size()) return 0;
  int n = text.size() - off; if (n > len) n = len; if (n > 1024) n = 1024; memcpy(b, text.data() + off, n); return n;
}
static int t_read(const char *f, char *b, int len) { return t_pread(f, b, len, 0); }
static int t_list(int, char *, int, int *) { return -1; }
static const mount_t pc = { "/n/pc", t_read, 0, 0, t_list, 0, 0, 0, 0, 0, t_pread, 0 };
static void lines(int n, const char *tail = "") { text.clear(); for (int i = 1; i <= n; i++) text += "line " + std::to_string(i) + tail + "\n"; }
#define SIZE "\x1b[10;80R"     // a small terminal: 10 rows

int main(){
  FILE *t = tmpfile(); int real = dup(1); fflush(stdout); dup2(fileno(t), 1);
  memset(mem,0,8192);
  dev_fram_register(); fs_mount(&pc);
  prog_cat_register(); prog_echo_register(); prog_mkfs_register(); prog_more_register(); prog_vi_register(); prog_wc_register(); jobs_init();
  run("mkfs /fram\n", 30);
  lines(25);
  printf("\n--- 25 lines on 10 rows: Space, Space, the end ---\n");
  run("cat /n/pc/t | more\n", 2); run(SIZE, 6); run(" ", 2); run(" ", 3);
  printf("\n--- Enter twice, b, b, q; the prompt is back ---\n");
  run("more /n/pc/t\n", 2); run(SIZE, 6); run("\n\n", 2); run("b", 2); run(" ", 2); run("b", 2); run("b", 2); run("q", 2); run("echo prompt\n", 3);
  printf("\n--- a text that fits; an empty one; no answer from the terminal (24 rows) ---\n");
  lines(3); run("more /n/pc/t\n", 2); run(SIZE, 6);
  text = ""; run("more /n/pc/t\n", 3);
  lines(25); run("more < /n/pc/t\n", 8); run("q", 2);
  printf("\n--- two terminals: the smaller one; arrows do nothing ---\n");
  run("more /n/pc/t\n", 1); run("\x1b[32;80R\x1b[6;80R", 6); run("\x1b[A", 2); run("\x03", 2);
  printf("\n--- long lines, tabs, an escape code in the text ---\n");
  text = std::string(170, 'x') + "\n" + std::string(80, 'y') + "\na\tb\x1b[2J\xc3\xa9\r\nend without a newline"; run("more /n/pc/t\n", 2); run(SIZE, 8);
  printf("\n--- no one to press a key: the text passes on ---\n");
  lines(12); run("more /n/pc/t | wc\n", 5); run("cat /n/pc/t | more > /fram/x\n", 5); run("cat /fram/x | wc\n", 5);
  run("echo 'cat /n/pc/t | more' > /fram/s\n", 5); run("run /fram/s\n", 8);
  printf("\n--- mistakes; vi in a pipe as before ---\n");
  run("more /fram/nothere\n", 4); run("more a b\n", 4); run("more\n", 4);
  run("echo x | vi /fram/a\n", 5); run("vi /fram/a | wc\n", 5); run("vi /fram/a > /fram/b\n", 5);
  printf("\n--- the PC goes away halfway ---\n");
  lines(2000, " of a long, long, long, long, long, long, long, long, long line"); run("more /n/pc/t\n", 2); run(SIZE, 6); gone = true; run("        ", 4); gone = false;
  run("echo prompt\n", 5);
  fflush(stdout);

  // a long file: page for page the same text, forwards; then back to the start
  lines(3000, " of a long file");
  long at0 = ftell(t); run("more /n/pc/t\n", 2); run(SIZE, 6); reads = 0;
  for (int i = 0; i < 60; i++) run(" ", 1);
  for (int i = 0; i < 60; i++) run("b", 1);
  int r1 = reads; run("\n\n\n\n\n\n\n\n\n\n", 2); int r2 = reads - r1; run("q", 2);
  for (int i = 0; i < 400; i++) if (i == 0) { run("more /n/pc/t\n", 2); run(SIZE, 6); } else run(" ", 1);
  fflush(stdout); fseek(t, at0, SEEK_SET);
  std::string all; for (int c; (c = fgetc(t)) != EOF; ) all += (char)c;
  size_t first = all.rfind("more /n/pc/t"); std::string got;
  for (size_t p = all.find("line 1 ", first); p != std::string::npos && p < all.size(); ) { size_t e = all.find('\n', p); std::string l = all.substr(p, e - p); size_t m = l.rfind("\x1b[K"); if (m != std::string::npos) l = l.substr(m + 3); while (!l.empty() && l.back() == '\r') l.pop_back(); if (l.compare(0, 5, "line ") == 0) got += l + "\n"; if (e == std::string::npos) break; p = e + 1; }
  bool same = got == text;
  size_t lastpage = all.rfind("\x1b[2J", first); bool home = lastpage != std::string::npos && all.find("line 1 of", lastpage) < lastpage + 12;
  dup2(real, 1); ftruncate(fileno(t), at0); rewind(t);
  for (int c; (c = fgetc(t)) != EOF; ) if (c == 27) printf("^["); else if (c != '\r') putchar(c);
  printf("\n--- 3000 lines ---\npage for page the same text: %s; 60 pages on and back: at line 1: %s\nreads of 1 KB for those: %d; for 10 x Enter: %d\n", same ? "yes" : "NO", home ? "yes" : "NO", r1, r2);
}
