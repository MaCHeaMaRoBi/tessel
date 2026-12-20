/* Minimal libGL.so.1 shim for LWJGL GL.create(): exposes eglGetProcAddress by
 * forwarding to SDL_GL_GetProcAddress in the libSDL3 PRX (Mesa zink/RADV). */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <orbis/libkernel.h>

#define LOG_PATH "/data/tessel/gl.log"
#define O_WRONLY 1
#define O_APPEND 0x8
#define O_CREAT 0x200

static void glog(const char *fmt, ...) {
    char b[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    if (n > (int)sizeof b) n = (int)sizeof b;
    int fd = sceKernelOpen(LOG_PATH, O_WRONLY | O_APPEND | O_CREAT, 0666);
    if (fd >= 0) {
        sceKernelWrite(fd, b, (size_t)n);
        sceKernelClose(fd);
    }
}

typedef void *(*GpaFn)(const char *);

/* Reuse the libSDL3 PRX instance the GLFW/SDL front-end already loaded; loading
 * a second copy would create a separate Mesa/EGL state and a different context
 * table. */
static int32_t find_sdl3_module(void) {
    OrbisKernelModule mods[128];
    size_t avail = 0;
    int32_t r = sceKernelGetModuleList(mods, 128, &avail);
    if (r < 0) return -1;
    size_t n = avail < 128 ? avail : 128;
    for (size_t i = 0; i < n; i++) {
        OrbisKernelModuleInfo info;
        memset(&info, 0, sizeof(info));
        info.size = sizeof(info);
        if (sceKernelGetModuleInfo(mods[i], &info) < 0) continue;
        info.name[sizeof(info.name) - 1] = '\0';
        if (strstr(info.name, "libSDL3.so") != NULL) return (int32_t)mods[i];
    }
    return -1;
}

__attribute__((visibility("default"))) void *eglGetProcAddress(const char *name) {
    static GpaFn gpa;
    if (!name) return NULL;
    if (!gpa) {
        int32_t mod = find_sdl3_module();
        if (mod < 0)
            mod = sceKernelLoadStartModule("/data/tessel/natives/libSDL3.so", 0, NULL, 0, NULL, NULL);
        if (mod < 0) {
            glog("[gl] load libSDL3.so failed 0x%08x\n", (unsigned)mod);
            return NULL;
        }
        void *p = NULL;
        int32_t r = sceKernelDlsym(mod, "SDL_GL_GetProcAddress", &p);
        if (r < 0 || !p) {
            glog("[gl] SDL_GL_GetProcAddress not found 0x%08x\n", (unsigned)r);
            return NULL;
        }
        gpa = (GpaFn)p;
        glog("[gl] SDL_GL_GetProcAddress ok mod=0x%08x\n", (unsigned)mod);
    }
    return gpa(name);
}

/* LWJGL 3.2.x GL.create() on Linux resolves glXGetProcAddress from
 * libGL.so.1 (newer LWJGL/SDL uses eglGetProcAddress). Both land on Mesa's
 * EGL/zink proc table here. */
__attribute__((visibility("default"))) void *glXGetProcAddress(const unsigned char *name) {
    return eglGetProcAddress((const char *)name);
}

__attribute__((visibility("default"))) void *glXGetProcAddressARB(const unsigned char *name) {
    return eglGetProcAddress((const char *)name);
}
