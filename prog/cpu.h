/**
 * prog/cpu.h — a run-once job on another board, for other programs
 * (2026-12-09: bible -s runs grep on the PC). prog/cpu.cpp's own steps:
 * clone, "run <line>" to ctl, wait for done (5 s at most), then the
 * caller reads the output file at its own pace, and cpu_done() frees the
 * slot.
 */
#pragma once

// Start <line> on board <b> ("pc", "alpha": imported as /n/<b>) and wait
// until it's done. The job's number, and the path of its output in
// outpath; -1 with errstr saying why ("pc: grep: not allowed on the PC").
int cpu_job(const char *b, const char *line, char *outpath, int len);

// The job is read: its slot is free again.
void cpu_done(int id);
