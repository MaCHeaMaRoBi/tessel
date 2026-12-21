/* Shared optional diagnostic-log gate for the native PRX shims.
 *
 * Verbose native logging is controlled by /data/tessel/diagnostics.cfg
 * (launcher Settings -> Diagnostic logging). Semantics match the SDL/Vulkan/GL
 * shims: logging is off unless a `verbose_logs` line has a value starting with
 * one of 1/o/O/t/T/y/Y (1/on/true/yes). The file is read once per PRX; changes
 * apply on the next Minecraft launch. Missing/unreadable config means off. */
#ifndef TESSEL_DIAG_H
#define TESSEL_DIAG_H

#include <stddef.h>
#include <string.h>

static inline int tessel_diag_parse_verbose_logs(const char *buf, size_t n) {
    if (!buf || n == 0) return 0;
    char text[513];
    if (n >= sizeof(text)) n = sizeof(text) - 1;
    memcpy(text, buf, n);
    text[n] = '\0';
    int enabled = 0;
    char *line = text;
    while (line && *line) {
        char *end = line;
        while (*end && *end != '\n' && *end != '\r') end++;
        char saved = *end;
        *end = '\0';
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (strncmp(p, "verbose_logs", 12) == 0) {
            char *q = p + 12;
            while (*q == ' ' || *q == '\t') q++;
            if (*q == '=') {
                q++;
                while (*q == ' ' || *q == '\t') q++;
                if (*q == '1' || *q == 'o' || *q == 'O' || *q == 't' ||
                    *q == 'T' || *q == 'y' || *q == 'Y')
                    enabled = 1;
            }
        }
        if (!saved) break;
        line = end + 1;
    }
    return enabled;
}

#ifndef TESSEL_DIAG_HOST_TEST
#include <orbis/libkernel.h>

static inline int tessel_diag_verbose_enabled(void) {
    static int loaded;
    static int enabled;
    if (loaded) return enabled;
    loaded = 1;
    int fd = sceKernelOpen("/data/tessel/diagnostics.cfg", 0, 0);
    if (fd < 0) return 0;
    char buf[512];
    size_t n = sceKernelRead(fd, buf, sizeof(buf) - 1);
    sceKernelClose(fd);
    if (n == 0 || n >= sizeof(buf)) return 0;
    enabled = tessel_diag_parse_verbose_logs(buf, n);
    return enabled;
}
#endif

#endif
