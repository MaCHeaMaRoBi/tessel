/* Minimal Orbis native module contract expected by the Orbis OpenJDK loader. */
#include <stdint.h>

extern void (*__init_array_start[])(void);
extern void (*__init_array_end[])(void);

/* Each Orbis PRX links a private static musl, but Java threads are created by
 * the JVM runtime rather than through this PRX's pthread_create(). musl's
 * __libc.threads_minus_1 therefore stays zero, making __lock() and malloc's
 * locking fast paths skip all synchronization even when several Java threads
 * enter this PRX concurrently (parallel texture decoding, LWJGL allocations).
 * Mark the module's libc as multithreaded before any native code runs. */
extern unsigned char __libc[];
static void enable_thread_locks(void) {
    *(int *)(__libc + 0x0c) = 1;
}

__attribute__((visibility("default"))) int orbis_set_debug_log(const char *path) {
    (void)path;
    return 0;
}

__attribute__((visibility("default"))) int orbis_configure_runtime_v2(
    const char *native_home, const char *cwd, const char *tmp_dir) {
    (void)native_home;
    (void)cwd;
    (void)tmp_dir;
    enable_thread_locks();
    return 0;
}

__attribute__((visibility("default"))) int orbis_run_initializers(void) {
    static int ran;
    if (!ran) {
        ran = 1;
        enable_thread_locks();
        for (void (**fn)(void) = __init_array_start; fn != __init_array_end; ++fn)
            (*fn)();
    }
    return 0;
}
