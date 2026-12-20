#pragma once

// Appends to /data/tessel/launcher.log and mirrors to the kernel log.
void log_init(void);
void logf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
