/* Owned LWJGL 3.1.6 ThreadLocalUtil JNI replacement for PS4/Orbis.
 *
 * Stock LWJGL 3.1.6 copies the JNI function table through JVMTI's
 * GetJNIFunctionTable/Deallocate.  The Orbis JDK does not provide a usable
 * JVMTI environment here, so jvmtiGetJNIFunctionTable dereferenced a NULL
 * jvmtiEnv during GL.setCapabilities.  Instead, size and copy the current
 * JNIEnv function table using the same GetVersion-derived layout that
 * LWJGL 3.2.1+ uses for JNI_NATIVE_INTERFACE, without touching JVMTI.
 *
 * This file is compiled only into the experimental LWJGL 3.1.6 core PRX in
 * place of the stock ThreadLocalUtil native source; it is project-owned code,
 * not copied from LWJGL. */
#include <jni.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef JNI_VERSION_9
#define JNI_VERSION_9  0x00090000
#endif
#ifndef JNI_VERSION_10
#define JNI_VERSION_10 0x000a0000
#endif

static size_t lwjgl316_jni_interface_size(JNIEnv *env) {
    if (!env || !*env || !(*env)->GetVersion) return 0;

    jint version = (*env)->GetVersion(env);
    int reserved_count;
    switch (version) {
        case JNI_VERSION_1_1:
            reserved_count = 12;
            break;
        default:
            reserved_count = 4;
            break;
    }

    int jni_call_count;
    switch (version) {
        case JNI_VERSION_1_1:
            jni_call_count = 208;
            break;
        case JNI_VERSION_1_2:
            jni_call_count = 225;
            break;
        case JNI_VERSION_1_4:
            jni_call_count = 228;
            break;
        case JNI_VERSION_1_6:
        case JNI_VERSION_1_8:
            jni_call_count = 229;
            break;
        case JNI_VERSION_9:
        case JNI_VERSION_10:
            jni_call_count = 230;
            break;
        default:
            jni_call_count = 230;
            break;
    }

    return (size_t)(reserved_count + jni_call_count) * sizeof(void *);
}

static jint JNICALL function_missing_abort(void) {
    fprintf(stderr,
            "[LWJGL] A function that is not available in the current context "
            "was called. The JVM will abort execution.\n");
    fflush(stderr);
    abort();
    return 0;
}

JNIEXPORT jlong JNICALL Java_org_lwjgl_system_ThreadLocalUtil_getThreadJNIEnv(
    JNIEnv *env, jclass clazz) {
    (void)clazz;
    if (!env) return 0;
    return (jlong)(intptr_t)(*env);
}

JNIEXPORT void JNICALL Java_org_lwjgl_system_ThreadLocalUtil_setThreadJNIEnv(
    JNIEnv *env, jclass clazz, jlong function_table_address) {
    (void)clazz;
    if (!env) return;
    *env = (JNIEnv)(intptr_t)function_table_address;
}

JNIEXPORT jlong JNICALL Java_org_lwjgl_system_ThreadLocalUtil_jvmtiGetJNIFunctionTable(
    JNIEnv *env, jclass clazz) {
    (void)clazz;
    if (!env || !*env) return 0;

    size_t size = lwjgl316_jni_interface_size(env);
    if (size == 0) return 0;

    void *copy = malloc(size);
    if (!copy) return 0;
    memcpy(copy, (const void *)(*env), size);
    return (jlong)(intptr_t)copy;
}

JNIEXPORT void JNICALL Java_org_lwjgl_system_ThreadLocalUtil_jvmtiDeallocate(
    JNIEnv *env, jclass clazz, jlong mem_address) {
    (void)env;
    (void)clazz;
    free((void *)(intptr_t)mem_address);
}

JNIEXPORT jlong JNICALL Java_org_lwjgl_system_ThreadLocalUtil_getFunctionMissingAbort(
    JNIEnv *env, jclass clazz) {
    (void)env;
    (void)clazz;
    return (jlong)(intptr_t)&function_missing_abort;
}
