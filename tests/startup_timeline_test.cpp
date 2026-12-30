#include "startup_timeline.h"

#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstring>

// Host test supplies the logf symbol instead of src/log.cpp (which needs
// Orbis kernel logging). startup_timeline_mark must call logf with the
// formatted timeline line.
static char g_last_log[256];

void logf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_last_log, sizeof(g_last_log), fmt, ap);
    va_end(ap);
}

int main(void) {
    char line[128];
    int n = startup_timeline_format_line(line, sizeof(line), "jvm:create_vm",
                                         1234);
    assert(n == (int)strlen("timeline: jvm:create_vm t=1234ms"));
    assert(strcmp(line, "timeline: jvm:create_vm t=1234ms") == 0);

    // Invalid/null inputs are no-ops and never leave partial output.
    assert(startup_timeline_format_line(NULL, 10, "x", 1) == 0);
    line[0] = 'x';
    assert(startup_timeline_format_line(line, sizeof(line), NULL, 1) == 0);
    assert(line[0] == '\0');
    assert(startup_timeline_format_line(line, sizeof(line), "", 1) == 0);
    assert(startup_timeline_format_line(line, 0, "x", 1) == 0);

    // Truncation stays NUL-terminated.
    char tiny[8];
    assert(startup_timeline_format_line(tiny, sizeof(tiny), "phase", 99) > 0);
    assert(tiny[sizeof(tiny) - 1] == '\0');

    assert(startup_timeline_elapsed_ms() == 0);
    startup_timeline_begin();
    uint64_t elapsed = startup_timeline_elapsed_ms();
    assert(startup_timeline_elapsed_ms() >= elapsed);

    g_last_log[0] = '\0';
    startup_timeline_mark("launcher:init");
    assert(strncmp(g_last_log, "timeline: launcher:init t=", 26) == 0);
    assert(strstr(g_last_log, "ms") != NULL);

    g_last_log[0] = '\0';
    startup_timeline_mark(NULL);
    assert(g_last_log[0] == '\0');

    printf("startup_timeline_test OK\n");
    return 0;
}
