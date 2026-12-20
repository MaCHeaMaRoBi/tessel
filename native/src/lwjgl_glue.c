/* POSIX dlopen/dlsym/dlerror/dlclose over the Orbis module loader, for LWJGL FreeBSDLibrary. */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <jni.h>
#include <orbis/libkernel.h>

#ifndef RTLD_NOLOAD
#define RTLD_NOLOAD 0x4
#endif

extern JavaVM *jvm;

typedef int (*SimpleFn)(const char *);
typedef int (*ConfigureFn)(const char *, const char *, const char *);
typedef int (*InitFn)(void);
typedef jint (JNICALL *OnLoadFn)(JavaVM *, void *);

static char last_error[256];
static int init_depth;

/* LWJGL's SharedLibraryUtil.getLibraryPath() uses libc dl_iterate_phdr,
 * which dereferences an uninitialized __libc.auxv in Orbis PRXs and faults.
 * Keep a tiny handle -> path registry instead. */
typedef struct {
    int32_t mod;
    int refs;
    char path[256];
} glue_mod;
static glue_mod mods[64];
static volatile int mods_lock;

static void glue_log(const char *fmt, ...) {
    char buf[384];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    if (n > (int)sizeof(buf)) n = (int)sizeof(buf);
    int32_t fd = sceKernelOpen("/data/tessel/dlopen.log", 0x1 | 0x8 | 0x200, 0666);
    if (fd >= 0) {
        sceKernelWrite(fd, buf, (size_t)n);
        sceKernelClose(fd);
    }
}

static void set_error(const char *what, int32_t code) {
    snprintf(last_error, sizeof(last_error), "%s: 0x%08x", what, (unsigned)code);
}

static void run_contract(int32_t mod, const char *filename) {
    void *p;
    glue_log("contract[%s] start\n", filename);
    if (sceKernelDlsym(mod, "orbis_set_debug_log", &p) == 0 && p) {
        glue_log("contract[%s] set_debug_log\n", filename);
        ((SimpleFn)p)("/data/tessel/jvm-native.log");
    }
    if (sceKernelDlsym(mod, "orbis_configure_runtime_v2", &p) == 0 && p) {
        glue_log("contract[%s] configure\n", filename);
        ((ConfigureFn)p)("/data/tessel/jre/25", "/data/tessel", "/data/tessel/tmp");
    }
    if (sceKernelDlsym(mod, "orbis_run_initializers", &p) == 0 && p && init_depth == 0) {
        glue_log("contract[%s] initializers begin\n", filename);
        init_depth++;
        ((InitFn)p)();
        init_depth--;
        glue_log("contract[%s] initializers end\n", filename);
    }
    if (jvm && sceKernelDlsym(mod, "JNI_OnLoad", &p) == 0 && p) {
        glue_log("contract[%s] JNI_OnLoad begin\n", filename);
        jint rc = ((OnLoadFn)p)(jvm, NULL);
        glue_log("contract[%s] JNI_OnLoad rc=0x%08x\n", filename, (unsigned)rc);
    }
    glue_log("contract[%s] done\n", filename);
}

static int32_t handle_to_mod(void *handle) {
    return (int32_t)((intptr_t)handle - 1);
}

static void mods_lock_acquire(void) {
    while (__atomic_test_and_set(&mods_lock, __ATOMIC_ACQUIRE)) {}
}
static void mods_lock_release(void) {
    __atomic_clear(&mods_lock, __ATOMIC_RELEASE);
}

static int find_mod_by_path(const char *path) {
    for (int i = 0; i < 64; i++) {
        if (mods[i].mod > 0 && strcmp(mods[i].path, path) == 0) return i;
    }
    return -1;
}

static int find_mod_by_id(int32_t mod) {
    for (int i = 0; i < 64; i++) {
        if (mods[i].mod == mod) return i;
    }
    return -1;
}

void *dlopen(const char *filename, int flags) {
    if (!filename || !filename[0]) {
        set_error("dlopen empty path", -1);
        return NULL;
    }
    /* Never let a dl_iterate_phdr-style probe load the main executable. */
    if (strcmp(filename, "/proc/self/exe") == 0) {
        set_error("dlopen self executable unsupported", -1);
        return NULL;
    }
    if (strlen(filename) >= sizeof(mods[0].path)) {
        set_error("dlopen path too long", -1);
        return NULL;
    }
    mods_lock_acquire();
    int idx = find_mod_by_path(filename);
    if (idx >= 0) {
        mods[idx].refs++;
        int32_t mod = mods[idx].mod;
        int refs = mods[idx].refs;
        mods_lock_release();
        glue_log("dlopen reuse %s mod=0x%08x refs=%d\n", filename, (unsigned)mod, refs);
        return (void *)(intptr_t)(mod + 1);
    }
    mods_lock_release();
    if (flags & RTLD_NOLOAD) {
        set_error("dlopen RTLD_NOLOAD not loaded", -1);
        return NULL;
    }

    glue_log("dlopen begin %s\n", filename);
    int32_t mod = (int32_t)sceKernelLoadStartModule(filename, 0, NULL, 0, NULL, NULL);
    if (mod < 0) {
        glue_log("dlopen failed %s mod=0x%08x\n", filename, (unsigned)mod);
        set_error("sceKernelLoadStartModule", mod);
        return NULL;
    }
    glue_log("dlopen loaded %s mod=0x%08x\n", filename, (unsigned)mod);
    run_contract(mod, filename);

    mods_lock_acquire();
    int slot = -1;
    for (int i = 0; i < 64; i++) {
        if (mods[i].mod <= 0) { slot = i; break; }
    }
    if (slot >= 0) {
        mods[slot].mod = mod;
        mods[slot].refs = 1;
        snprintf(mods[slot].path, sizeof(mods[slot].path), "%s", filename);
    } else {
        glue_log("dlopen registry full, path lookup disabled for %s\n", filename);
    }
    mods_lock_release();
    glue_log("dlopen done %s\n", filename);
    last_error[0] = 0;
    return (void *)(intptr_t)(mod + 1);
}

void *dlsym(void *handle, const char *name) {
    void *addr = NULL;
    if (handle == NULL || handle == (void *)-1) {
        set_error("dlsym unsupported handle", -1);
        return NULL;
    }
    int32_t mod = handle_to_mod(handle);
    int32_t r = sceKernelDlsym(mod, name, &addr);
    if (r < 0) {
        set_error("sceKernelDlsym", r);
        return NULL;
    }
    last_error[0] = 0;
    return addr;
}

char *dlerror(void) {
    if (!last_error[0]) return NULL;
    last_error[0] = 0;
    return last_error;
}

int dlclose(void *handle) {
    int32_t mod = handle_to_mod(handle);
    if (mod < 0) return -1;
    mods_lock_acquire();
    int idx = find_mod_by_id(mod);
    if (idx < 0) {
        mods_lock_release();
        set_error("dlclose unknown handle", -1);
        return -1;
    }
    if (mods[idx].refs > 1) {
        mods[idx].refs--;
        int refs = mods[idx].refs;
        mods_lock_release();
        glue_log("dlclose defer mod=0x%08x refs=%d\n", (unsigned)mod, refs);
        return 0;
    }
    mods[idx].mod = 0;
    mods[idx].refs = 0;
    mods[idx].path[0] = '\0';
    mods_lock_release();
    glue_log("dlclose mod=0x%08x\n", (unsigned)mod);
    int32_t r = sceKernelStopUnloadModule(mod, 0, NULL, 0, NULL, NULL);
    if (r < 0) {
        set_error("sceKernelStopUnloadModule", r);
        return -1;
    }
    return 0;
}

/* Strong override for LWJGL's SharedLibraryUtil native method (its stock
 * implementation is left out of the Orbis liblwjgl link). */
JNIEXPORT jint JNICALL Java_org_lwjgl_system_SharedLibraryUtil_getLibraryPath(
    JNIEnv *env, jclass clazz, jlong pLibAddress, jlong sOutAddress, jint bufSize) {
    (void)env;
    (void)clazz;
    void *handle = (void *)(intptr_t)pLibAddress;
    if (!handle || pLibAddress == -1) return 0;
    int32_t mod = handle_to_mod(handle);
    char path[256];
    int found = 0;
    mods_lock_acquire();
    int idx = find_mod_by_id(mod);
    if (idx >= 0) {
        snprintf(path, sizeof(path), "%s", mods[idx].path);
        found = 1;
    }
    mods_lock_release();
    if (!found) return 0;
    int len = (int)strlen(path);
    if (sOutAddress && bufSize > 0) {
        int n = len < bufSize - 1 ? len : bufSize - 1;
        if (n > 0) memcpy((char *)(intptr_t)sOutAddress, path, (size_t)n);
        ((char *)(intptr_t)sOutAddress)[n] = '\0';
    }
    return len + 1;
}
