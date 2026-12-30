#include "startup_timeline.h"
#include "log.h"

#include <atomic>
#include <cstdio>
#include <time.h>

static std::atomic<bool> g_started(false);
static std::atomic<uint64_t> g_start_ms(0);

static uint64_t monotonic_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (uint64_t)ts.tv_sec * 1000ull + (uint64_t)ts.tv_nsec / 1000000ull;
}

void startup_timeline_begin(void) {
    g_start_ms.store(monotonic_ms(), std::memory_order_relaxed);
    g_started.store(true, std::memory_order_release);
}

uint64_t startup_timeline_elapsed_ms(void) {
    if (!g_started.load(std::memory_order_acquire)) return 0;
    uint64_t start = g_start_ms.load(std::memory_order_relaxed);
    uint64_t now = monotonic_ms();
    return now >= start ? now - start : 0;
}

int startup_timeline_format_line(char *out, size_t out_sz, const char *phase,
                                 uint64_t elapsed_ms) {
    if (!out || out_sz == 0) return 0;
    if (!phase || !phase[0]) {
        out[0] = '\0';
        return 0;
    }
    int n = snprintf(out, out_sz, "timeline: %s t=%llums", phase,
                     (unsigned long long)elapsed_ms);
    return n > 0 ? n : 0;
}

void startup_timeline_mark(const char *phase) {
    char line[192];
    int n = startup_timeline_format_line(line, sizeof(line), phase,
                                         startup_timeline_elapsed_ms());
    if (n > 0) logf("%s", line);
}
