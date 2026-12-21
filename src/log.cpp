#include "log.h"

#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <mutex>
#include <sys/stat.h>
#include <orbis/libkernel.h>
#include <unistd.h>

static FILE *g_log = NULL;
// Recursive so log_init()/atexit callbacks can log without re-entering a
// held non-recursive lock; serializes watcher-thread and main-thread output.
static std::recursive_mutex g_log_mutex;

static void tessel_atexit_log(void) {
    logf("launcher: atexit reached");
}

void log_init(void) {
    std::lock_guard<std::recursive_mutex> lock(g_log_mutex);
    if (mkdir("/data/tessel", 0755) != 0 && errno != EEXIST) {
        // Existing path: keep it as-is and let the log open below report failure.
    }
    int flags = O_WRONLY | O_CREAT | O_APPEND;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    int fd = open("/data/tessel/launcher.log", flags, 0644);
    if (fd >= 0) {
        if (fchmod(fd, 0644) == 0) g_log = fdopen(fd, "a");
        if (!g_log) close(fd);
    }
    atexit(tessel_atexit_log);
    logf("==== launcher start ====");
}

void logf(const char *fmt, ...) {
    char line[512];
    char kline[540];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    snprintf(kline, sizeof(kline), "[tessel] %s\n", line);
    std::lock_guard<std::recursive_mutex> lock(g_log_mutex);
    sceKernelDebugOutText(0, kline);
    if (g_log) {
        fprintf(g_log, "%s\n", line);
        fflush(g_log);
    }
}
