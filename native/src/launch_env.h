#ifndef TESSEL_LAUNCH_ENV_H
#define TESSEL_LAUNCH_ENV_H

/* Per-launch native shim settings written by the launcher.
 *
 * The SDK libc is a static musl archive, so the eboot and every PRX it loads
 * have their own `environ`; setenv() in the launcher is not visible inside
 * libSDL3.so / libglfw.so.  The launcher therefore writes these KEY=VALUE
 * lines to a file and each PRX applies them to its own environment before
 * consulting Mesa or the shim getenv() helpers. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TESSEL_LAUNCH_ENV_PATH "/data/tessel/launch_env.cfg"

static inline bool tessel_launch_env_apply_file(const char *path) {
    if (!path || !path[0]) return false;
    FILE *f = fopen(path, "r");
    if (!f) return false;
    char line[512];
    bool any = false;
    while (fgets(line, sizeof(line), f)) {
        size_t n = strlen(line);
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r' ||
                         line[n - 1] == ' ' || line[n - 1] == '\t'))
            line[--n] = '\0';
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (!*p || *p == '#') continue;
        char *eq = strchr(p, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = p;
        size_t kl = strlen(key);
        while (kl > 0 && (key[kl - 1] == ' ' || key[kl - 1] == '\t'))
            key[--kl] = '\0';
        char *val = eq + 1;
        while (*val == ' ' || *val == '\t') val++;
        if (!key[0] || strchr(key, ' ') || strchr(key, '\t')) continue;
        if (setenv(key, val, 1) == 0) any = true;
    }
    fclose(f);
    return any;
}

static inline void tessel_launch_env_apply(void) {
    static int done;
    if (done) return;
    done = 1;
    tessel_launch_env_apply_file(TESSEL_LAUNCH_ENV_PATH);
}

#endif /* TESSEL_LAUNCH_ENV_H */
