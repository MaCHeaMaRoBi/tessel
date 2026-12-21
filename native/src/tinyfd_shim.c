/* Minimal TinyFileDialogs native shim for legacy LWJGL 3.2.2 / Minecraft 1.16.5.
 * The old client loads liblwjgl_tinyfd.so eagerly for its GLFW error callback.
 * Provide pointer/result stubs and log message boxes instead of pulling in the
 * desktop dialog implementation. */
#include <jni.h>
#include <orbis/libkernel.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>

#include "tessel_diag.h"

static char g_version[] = "tessel-tinyfd";
static char g_needs[] = "";
static char g_response[] = "";
static int g_verbose;
static int g_silent = 1;
static int g_win_utf8;
static int g_force_console;

static void tlog(const char *fmt, ...) {
    if (!tessel_diag_verbose_enabled()) return;
    char b[384];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    if (n > (int)sizeof b) n = (int)sizeof b;
    int fd = sceKernelOpen("/data/tessel/glfw.log", 0x1 | 0x8 | 0x200, 0644);
    if (fd >= 0) {
        sceKernelWrite(fd, b, (size_t)n);
        sceKernelClose(fd);
    }
}

#define PTR(p) ((jlong)(intptr_t)(p))

JNIEXPORT jlong JNICALL Java_org_lwjgl_util_tinyfd_TinyFileDialogs_ntinyfd_1version(
    JNIEnv *e, jclass c) { (void)e; (void)c; return PTR(g_version); }
JNIEXPORT jlong JNICALL Java_org_lwjgl_util_tinyfd_TinyFileDialogs_ntinyfd_1needs(
    JNIEnv *e, jclass c) { (void)e; (void)c; return PTR(g_needs); }
JNIEXPORT jlong JNICALL Java_org_lwjgl_util_tinyfd_TinyFileDialogs_ntinyfd_1verbose(
    JNIEnv *e, jclass c) { (void)e; (void)c; return PTR(&g_verbose); }
JNIEXPORT jlong JNICALL Java_org_lwjgl_util_tinyfd_TinyFileDialogs_ntinyfd_1silent(
    JNIEnv *e, jclass c) { (void)e; (void)c; return PTR(&g_silent); }
JNIEXPORT jlong JNICALL Java_org_lwjgl_util_tinyfd_TinyFileDialogs_ntinyfd_1winUtf8(
    JNIEnv *e, jclass c) { (void)e; (void)c; return PTR(&g_win_utf8); }
JNIEXPORT jlong JNICALL Java_org_lwjgl_util_tinyfd_TinyFileDialogs_ntinyfd_1forceConsole(
    JNIEnv *e, jclass c) { (void)e; (void)c; return PTR(&g_force_console); }
JNIEXPORT jlong JNICALL Java_org_lwjgl_util_tinyfd_TinyFileDialogs_ntinyfd_1response(
    JNIEnv *e, jclass c) { (void)e; (void)c; return PTR(g_response); }
JNIEXPORT void JNICALL Java_org_lwjgl_util_tinyfd_TinyFileDialogs_tinyfd_1beep(
    JNIEnv *e, jclass c) { (void)e; (void)c; }

JNIEXPORT jint JNICALL Java_org_lwjgl_util_tinyfd_TinyFileDialogs_ntinyfd_1notifyPopup(
    JNIEnv *e, jclass c, jlong title, jlong msg, jlong icon) {
    (void)e; (void)c; (void)icon;
    tlog("[tinyfd] notify: %s: %s\n", title ? (const char *)(intptr_t)title : "",
         msg ? (const char *)(intptr_t)msg : "");
    return 0;
}

JNIEXPORT jint JNICALL Java_org_lwjgl_util_tinyfd_TinyFileDialogs_ntinyfd_1messageBox(
    JNIEnv *e, jclass c, jlong title, jlong msg, jlong type, jlong icon, jint defbtn) {
    (void)e; (void)c; (void)type; (void)icon; (void)defbtn;
    tlog("[tinyfd] messagebox: %s: %s\n", title ? (const char *)(intptr_t)title : "",
         msg ? (const char *)(intptr_t)msg : "");
    return 0;
}

JNIEXPORT jlong JNICALL Java_org_lwjgl_util_tinyfd_TinyFileDialogs_ntinyfd_1inputBox(
    JNIEnv *e, jclass c, jlong title, jlong msg, jlong def) {
    (void)e; (void)c; (void)title; (void)msg; (void)def; return 0;
}
JNIEXPORT jlong JNICALL Java_org_lwjgl_util_tinyfd_TinyFileDialogs_ntinyfd_1saveFileDialog(
    JNIEnv *e, jclass c, jlong title, jlong def, jint n, jlong pats, jlong desc) {
    (void)e; (void)c; (void)title; (void)def; (void)n; (void)pats; (void)desc; return 0;
}
JNIEXPORT jlong JNICALL Java_org_lwjgl_util_tinyfd_TinyFileDialogs_ntinyfd_1openFileDialog(
    JNIEnv *e, jclass c, jlong title, jlong def, jint n, jlong pats, jlong desc, jint multi) {
    (void)e; (void)c; (void)title; (void)def; (void)n; (void)pats; (void)desc; (void)multi; return 0;
}
JNIEXPORT jlong JNICALL Java_org_lwjgl_util_tinyfd_TinyFileDialogs_ntinyfd_1selectFolderDialog(
    JNIEnv *e, jclass c, jlong title, jlong def) {
    (void)e; (void)c; (void)title; (void)def; return 0;
}
JNIEXPORT jlong JNICALL Java_org_lwjgl_util_tinyfd_TinyFileDialogs_ntinyfd_1colorChooser(
    JNIEnv *e, jclass c, jlong title, jlong defhex, jlong defrgb, jlong outrgb) {
    (void)e; (void)c; (void)title; (void)defhex; (void)defrgb; (void)outrgb; return 0;
}
