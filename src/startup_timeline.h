#pragma once

#include <stddef.h>
#include <stdint.h>

// Process-relative startup timeline marks for PS4 profiling.
//
// Marks are emitted to launcher.log as:
//   timeline: <phase> t=<elapsed>ms
// where elapsed is measured from startup_timeline_begin() (called once near
// the start of main()). The format is intentionally tiny, thread-safe and
// dependency-free so the PS4 build and host tests share it. The launcher host
// tool tools/startup_timeline.py parses these lines into an SVG timeline.
void startup_timeline_begin(void);
uint64_t startup_timeline_elapsed_ms(void);
int startup_timeline_format_line(char *out, size_t out_sz, const char *phase,
                                 uint64_t elapsed_ms);
void startup_timeline_mark(const char *phase);
