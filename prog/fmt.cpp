/**
 * prog/fmt.cpp — fmt [width]: rewrap piped text at word boundaries
 * (2026-12-05)
 *
 *   % cat /n/pc/files/dra/john/3/16 | fmt
 *   For God so loved the world, as to give his only begotten Son; that
 *   whosoever believeth in him, may not perish, but may have life
 *   everlasting.
 *   % cat /fram/notes | fmt 40
 *
 * Lines are joined and broken again so none is longer than width columns
 * (79 by default: an 80-column terminal, minicom's, without its own line
 * wrap). An empty line is a paragraph break and stays; a word longer than
 * the width stands on a line of its own. Spaces and tabs between words
 * become one space. Plan 9's and Unix's fmt, without their options.
 */
#include "kernel/prog.h"
#include "kernel/errstr.h"
#include <cstdio>
#include <cstdlib>

static int fmt_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    int width = 79;
    if (argc >= 1) {
        char *end;
        long w = strtol(argv[0], &end, 10);
        if (*end || w < 10 || w > 200) { werrstr("'%s': a width is 10 to 200 columns", argv[0]); return -1; }
        width = (int)w;
    }
    int n = 0, col = 0, newlines = 0;
    for (int i = 0; i < inlen;) {
        char c = in[i];
        if (c == ' ' || c == '\t' || c == '\r') { i++; continue; }
        if (c == '\n') { newlines++; i++; continue; }
        int start = i;                                  // a word
        while (i < inlen && in[i] != ' ' && in[i] != '\t' && in[i] != '\r' && in[i] != '\n') i++;
        int len = i - start;
        if (n + len + 3 > outlen) break;               // full: what fits (the pipe's 4 KB)
        if (newlines >= 2 && n > 0) {                   // an empty line before it: a new paragraph
            if (col > 0) out[n++] = '\n';
            out[n++] = '\n';
            col = 0;
        }
        newlines = 0;
        if (col > 0 && col + 1 + len > width) { out[n++] = '\n'; col = 0; }
        if (col > 0) { out[n++] = ' '; col++; }
        for (int k = 0; k < len; k++) out[n++] = in[start + k];
        col += len;
    }
    if (col > 0 && n < outlen) out[n++] = '\n';
    return n;
}

static const program_t prog_fmt = {"fmt", fmt_run, "fmt [width]\nrewrap piped text at word boundaries, 79 columns or <width> (10-200):\ncat /n/pc/files/dra/john/3/16 | fmt"};

void prog_fmt_register(void)
{
    prog_register(&prog_fmt);
}
