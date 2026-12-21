#include "diagnostics.h"
#include "fs_util.h"

#include <cstdio>
#include <cstring>

static char *trim(char *s) {
    if (!s) return s;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' ||
                     s[n - 1] == '\r' || s[n - 1] == '\n'))
        s[--n] = '\0';
    return s;
}

void diagnostics_defaults(DiagnosticsSettings *d) {
    if (d) d->verbose_logs = 0;
}

void diagnostics_cycle(DiagnosticsSettings *d) {
    if (d) d->verbose_logs = d->verbose_logs ? 0 : 1;
}

static bool eq_nocase(const char *a, const char *b) {
    for (; *a && *b; a++, b++) {
        unsigned char ca = (unsigned char)*a;
        unsigned char cb = (unsigned char)*b;
        if (ca >= 'A' && ca <= 'Z') ca = (unsigned char)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = (unsigned char)(cb - 'A' + 'a');
        if (ca != cb) return false;
    }
    return *a == '\0' && *b == '\0';
}

static bool parse_bool(const char *v) {
    return strcmp(v, "1") == 0 || eq_nocase(v, "on") ||
           eq_nocase(v, "true") || eq_nocase(v, "yes");
}

bool diagnostics_load(const char *path, DiagnosticsSettings *d) {
    if (!d) return false;
    diagnostics_defaults(d);
    if (!path || !path[0]) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char line[256];
    int good = 0;
    while (fgets(line, sizeof(line), f)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = trim(line);
        char *val = trim(eq + 1);
        if (strcmp(key, "verbose_logs") == 0 || strcmp(key, "enabled") == 0) {
            d->verbose_logs = parse_bool(val) ? 1 : 0;
            good++;
        }
    }
    fclose(f);
    return good > 0;
}

bool diagnostics_save(const char *path, const DiagnosticsSettings *d) {
    if (!path || !path[0] || !d) return false;
    char tmp[560];
    int tfd = tessel_open_atomic_temp(path, tmp, sizeof(tmp), 0644);
    if (tfd < 0) return false;
    FILE *f = fdopen(tfd, "wb");
    if (!f) {
        close(tfd);
        unlink(tmp);
        return false;
    }
    bool ok = fprintf(f, "verbose_logs=%d\n", d->verbose_logs ? 1 : 0) > 0;
    if (fflush(f) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok || rename(tmp, path) != 0) {
        remove(tmp);
        return false;
    }
    return true;
}

const char *diagnostics_value(const DiagnosticsSettings *d) {
    return (d && d->verbose_logs) ? "On" : "Off";
}
