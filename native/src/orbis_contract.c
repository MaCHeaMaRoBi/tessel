/* Minimal Orbis native module contract expected by the Orbis OpenJDK loader. */
#include <stdint.h>

extern void (*__init_array_start[])(void);
extern void (*__init_array_end[])(void);

__attribute__((visibility("default"))) int orbis_set_debug_log(const char *path) {
    (void)path;
    return 0;
}

__attribute__((visibility("default"))) int orbis_configure_runtime_v2(
    const char *native_home, const char *cwd, const char *tmp_dir) {
    (void)native_home;
    (void)cwd;
    (void)tmp_dir;
    return 0;
}

__attribute__((visibility("default"))) int orbis_run_initializers(void) {
    static int ran;
    if (!ran) {
        ran = 1;
        for (void (**fn)(void) = __init_array_start; fn != __init_array_end; ++fn)
            (*fn)();
    }
    return 0;
}
