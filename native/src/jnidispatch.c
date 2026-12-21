/* Minimal JNA jnidispatch PRX: satisfies com.sun.jna.Native startup used by Minecraft. */
#include <errno.h>
#include <jni.h>
#include <stddef.h>
#include <stdint.h>

JNIEXPORT jstring JNICALL Java_com_sun_jna_Native_getNativeVersion(JNIEnv *env, jclass cls) {
    (void)cls;
    return (*env)->NewStringUTF(env, "7.0.4");
}

JNIEXPORT jstring JNICALL Java_com_sun_jna_Native_getAPIChecksum(JNIEnv *env, jclass cls) {
    (void)cls;
    return (*env)->NewStringUTF(env, "tessel");
}

JNIEXPORT jint JNICALL Java_com_sun_jna_Native_sizeof(JNIEnv *env, jclass cls, jint type) {
    (void)env; (void)cls;
    static const int sizes[6] = { 8, 8, 4, 8, 1, 16 }; /* ptr, long, wchar, size_t, bool, long double */
    return (type >= 0 && type < 6) ? sizes[type] : 0;
}

JNIEXPORT void JNICALL Java_com_sun_jna_Native_initIDs(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
}

JNIEXPORT void JNICALL Java_com_sun_jna_Native_setProtected(JNIEnv *env, jclass cls, jboolean on) {
    (void)env; (void)cls; (void)on;
}

JNIEXPORT jboolean JNICALL Java_com_sun_jna_Native_isProtected(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    return JNI_FALSE;
}

JNIEXPORT jint JNICALL Java_com_sun_jna_Native_getLastError(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    return errno;
}

JNIEXPORT void JNICALL Java_com_sun_jna_Native_setLastError(JNIEnv *env, jclass cls, jint err) {
    (void)env; (void)cls;
    errno = err;
}

JNIEXPORT jlong JNICALL Java_com_sun_jna_Native__1getPointer(JNIEnv *env, jclass cls, jlong peer) {
    (void)env; (void)cls;
    return peer;
}

JNIEXPORT jlong JNICALL Java_com_sun_jna_Native_malloc(JNIEnv *env, jclass cls, jlong size) {
    (void)env; (void)cls;
    extern void *malloc(unsigned long);
    return (jlong)(uintptr_t)malloc((unsigned long)size);
}

JNIEXPORT void JNICALL Java_com_sun_jna_Native_free(JNIEnv *env, jclass cls, jlong ptr) {
    (void)env; (void)cls;
    extern void free(void *);
    free((void *)(uintptr_t)ptr);
}

_Static_assert(sizeof(void *) == 8 && sizeof(long) == 8 && sizeof(int) == 4, "JNA ABI sizes");
_Static_assert(sizeof(wchar_t) == 4, "JNA wchar_t size");
_Static_assert(sizeof(size_t) == 8, "JNA size_t size");
_Static_assert(sizeof(long double) == 16, "JNA long double size");
_Static_assert(sizeof(_Bool) == 1, "JNA bool size");
