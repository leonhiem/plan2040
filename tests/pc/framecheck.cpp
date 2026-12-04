// tests/pc/framecheck.cpp — the boards' framing (9p/frame.cpp) as a small
// program, for framecheck.py to compare with p9pc's (2026-12-04).
// stdin lines: "E <hex>" -> the frame of that message, in hex;
//              "D <hex frame>" -> the message, in hex, or BAD.
#include "9p/frame.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
// stdin: lines "E <hex>" -> print frame hex; "D <hex frame>" -> print decoded hex or BAD
static int unhex(const char *s, uint8_t *o){ int n=0; while(s[0]&&s[1]&&s[0]!='\n'){ unsigned v; sscanf(s,"%2x",&v); o[n++]=v; s+=2;} return n; }
int main(){ static char line[40000]; static uint8_t a[20000], b[20000];
  while(fgets(line,sizeof line,stdin)){
    int n=unhex(line+2,a);
    if(line[0]=='E'){ unsigned f=frame_encode(a,n,b,sizeof b); for(unsigned i=0;i<f;i++) printf("%02x",b[i]); printf("\n"); }
    else { static uint8_t fb[FRAME_BUF_FOR(5000)]; Framer fr; frame_init(&fr,fb,sizeof fb); unsigned m=0; for(int i=0;i<n;i++){ unsigned k=frame_rx(&fr,a[i]); if(k) m=k; }
      if(!m) printf("BAD\n"); else { for(unsigned i=0;i<m;i++) printf("%02x",fr.buf[i]); printf("\n"); } }
    fflush(stdout); } }
