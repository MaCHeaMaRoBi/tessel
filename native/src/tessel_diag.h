/* Shared optional diagnostic-log gate for the native PRX shims.
 *
 * Verbose native logging is controlled by /data/tessel/diagnostics.cfg
 * (launcher Settings -> Diagnostic logging). Parser semantics match the
 * launcher's src/diagnostics.cpp for files within the 511-byte read window:
 * recognized keys are `verbose_logs` and `enabled` (case-sensitive), key and
 * value are trimmed of spaces/tabs/CR/LF, the value is compared exactly and
 * case-insensitively against 1/on/true/yes, and the last recognized line
 * wins. The file is read once per PRX; changes apply on the next Minecraft
 * launch. Missing/unreadable config means off. */
#ifndef TESSEL_DIAG_H
#define TESSEL_DIAG_H

#include <stddef.h>
#include <string.h>

static inline char *tessel_diag_trim(char *s) {
    if (!s) return s;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' ||
                     s[n - 1] == '\r' || s[n - 1] == '\n'))
        s[--n] = '\0';
    return s;
}

static inline int tessel_diag_eq_nocase(const char *a, const char *b) {
    for (; *a && *b; a++, b++) {
        unsigned char ca = (unsigned char)*a;
        unsigned char cb = (unsigned char)*b;
        if (ca >= 'A' && ca <= 'Z') ca = (unsigned char)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = (unsigned char)(cb - 'A' + 'a');
        if (ca != cb) return 0;
    }
    return *a == '\0' && *b == '\0';
}

static inline int tessel_diag_parse_bool(const char *v) {
    return strcmp(v, "1") == 0 || tessel_diag_eq_nocase(v, "on") ||
           tessel_diag_eq_nocase(v, "true") || tessel_diag_eq_nocase(v, "yes");
}

static inline int tessel_diag_parse_verbose_logs(const char *buf, size_t n) {
    if (!buf || n == 0) return 0;
    char text[512];
    if (n >= sizeof(text)) n = sizeof(text) - 1;
    memcpy(text, buf, n);
    text[n] = '\0';
    int enabled = 0;
    /* Match diagnostics_load()'s fgets(line, 256, f) chunking. A physical line
     * longer than 255 bytes is split into separate chunks; the launcher parses
     * each chunk independently, so emulate that over the bounded buffer. */
    size_t off = 0;
    while (off < n) {
        size_t chunk = 0;
        size_t limit = n - off;
        if (limit > 255) limit = 255;
        while (chunk < limit && text[off + chunk] != '\n') chunk++;
        if (chunk < limit) chunk++; /* include '\n' */
        size_t end = off + chunk;
        char saved = text[end];
        text[end] = '\0';
        char *line = text + off;
        char *eq = strchr(line, '=');
        if (eq) {
            *eq = '\0';
            char *key = tessel_diag_trim(line);
            char *val = tessel_diag_trim(eq + 1);
            if (strcmp(key, "verbose_logs") == 0 || strcmp(key, "enabled") == 0)
                enabled = tessel_diag_parse_bool(val) ? 1 : 0;
        }
        text[end] = saved;
        off = end;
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
