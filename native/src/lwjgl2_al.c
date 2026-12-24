/* Owned OpenAL loader glue for the LWJGL 2 Orbis native set. */
#include <jni.h>
#include <orbis/libkernel.h>
#include <stdio.h>
#include <string.h>
#include "extal.h"
#include "tessel_diag.h"

static int32_t g_oal_mod = -1;
static int32_t g_oal_mem = -1;

static void run_contract(int32_t mod) {
    void *p = NULL;
    if (sceKernelDlsym(mod, "orbis_set_debug_log", &p) == 0 && p) {
        int (*fn)(const char *) = NULL;
        memcpy(&fn, &p, sizeof(p));
        if (tessel_diag_verbose_enabled()) fn("/data/tessel/openal.log");
    }
    if (sceKernelDlsym(mod, "orbis_configure_runtime_v2", &p) == 0 && p) {
        int (*fn)(const char *, const char *, const char *) = NULL;
        memcpy(&fn, &p, sizeof(p));
        fn("/data/tessel/jre/25", "/data/tessel", "/data/tessel/tmp");
    }
    if (sceKernelDlsym(mod, "orbis_run_initializers", &p) == 0 && p) {
        int (*fn)(void) = NULL;
        memcpy(&fn, &p, sizeof(p));
        fn();
    }
}

void *extal_NativeGetFunctionPointer(const char *function) {
    void *p = NULL;
    if (g_oal_mod < 0 || !function) return NULL;
    if (sceKernelDlsym(g_oal_mod, function, &p) != 0) return NULL;
    return p;
}

void extal_LoadLibrary(JNIEnv *env, jstring path) {
    if (g_oal_mod >= 0) return;
    const char *p = path ? (*env)->GetStringUTFChars(env, path, NULL) : NULL;
    if (!p) {
        throwException(env, "Could not load OpenAL library");
        return;
    }
    int32_t mod = sceKernelLoadStartModule(p, 0, NULL, 0, NULL, NULL);
    (*env)->ReleaseStringUTFChars(env, path, p);
    if (mod < 0) {
        throwException(env, "Could not load OpenAL library");
        return;
    }
    g_oal_mod = mod;
    run_contract(mod);
}

void extal_UnloadLibrary(void) {
    /* LWJGL 2's SoundSystem calls AL.destroy() on shutdown, which reaches
     * nDestroy -> extal_UnloadLibrary(). The shared libopenal.so PRX owns an
     * endless audio mixer thread; sceKernelStopUnloadModule() unmaps the PRX
     * while that thread is still executing in it, faulting after SoundSystem
     * shutdown (CE-34878-0). Minecraft immediately calls System.exit(0) and
     * the launcher shutdown hook replaces this process, so keep the PRX
     * resident until process exit instead of unloading it here. */
    (void)g_oal_mod;
    (void)g_oal_mem;
}

JNIEXPORT void JNICALL Java_org_lwjgl_openal_AL_nCreate(
    JNIEnv *env, jclass clazz, jstring path) {
    (void)clazz;
    extal_LoadLibrary(env, path);
}

JNIEXPORT void JNICALL Java_org_lwjgl_openal_AL_nCreateDefault(
    JNIEnv *env, jclass clazz) {
    (void)clazz;
    /* Only used by LWJGL 2 on macOS; present so AL class resolution covers
     * the complete native surface of the supported LWJGL 2 jars. */
    (void)env;
}

JNIEXPORT void JNICALL Java_org_lwjgl_openal_AL_nDestroy(JNIEnv *env, jclass clazz) {
    (void)env; (void)clazz;
    extal_UnloadLibrary();
}

JNIEXPORT void JNICALL Java_org_lwjgl_openal_AL_resetNativeStubs(
    JNIEnv *env, jclass clazz, jclass al_class) {
    (void)clazz;
    if (al_class) (*env)->UnregisterNatives(env, al_class);
}
