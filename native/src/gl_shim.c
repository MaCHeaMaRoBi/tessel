/* Minimal libGL.so.1 shim for LWJGL GL.create(): exposes glXGetProcAddress
 * (LWJGL 3.2.x) and eglGetProcAddress (newer LWJGL/SDL) forwarding to the
 * libSDL3 PRX (Mesa zink/RADV).  With diagnostic logging enabled, wrap a set
 * of common OpenGL entry points so the last call before a native crash is
 * visible in /data/tessel/gl.log. */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <orbis/libkernel.h>

#define LOG_PATH "/data/tessel/gl.log"
#define O_WRONLY 0x1
#define O_APPEND 0x8
#define O_CREAT 0x200

/* Verbose GL tracing is opt-in via /data/tessel/diagnostics.cfg, matching
 * sdl3_shim.c/vulkan_shim.c. Off by default for normal play. */
static int g_diag_loaded;
static int g_diag_verbose;
static int g_log_fd = -1;
static int g_log_fd_tried;

static int diag_verbose_enabled(void) {
    if (g_diag_loaded) return g_diag_verbose;
    g_diag_loaded = 1;
    int fd = sceKernelOpen("/data/tessel/diagnostics.cfg", 0, 0);
    if (fd < 0) return 0;
    char buf[512];
    size_t n = sceKernelRead(fd, buf, sizeof(buf) - 1);
    sceKernelClose(fd);
    if (n == 0 || n >= sizeof(buf)) return 0;
    buf[n] = '\0';
    char *line = buf;
    while (line && *line) {
        char *end = line;
        while (*end && *end != '\n' && *end != '\r') end++;
        char saved = *end;
        *end = '\0';
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (strncmp(p, "verbose_logs", 12) == 0) {
            char *q = p + 12;
            while (*q == ' ' || *q == '\t') q++;
            if (*q == '=') {
                q++;
                while (*q == ' ' || *q == '\t') q++;
                if (*q == '1' || *q == 'o' || *q == 'O' || *q == 't' ||
                    *q == 'T' || *q == 'y' || *q == 'Y')
                    g_diag_verbose = 1;
            }
        }
        if (!saved) break;
        line = end + 1;
    }
    return g_diag_verbose;
}

static void glog(const char *fmt, ...) {
    if (!diag_verbose_enabled()) return;
    char body[256];
    va_list ap;
    va_start(ap, fmt);
    int bn = vsnprintf(body, sizeof body, fmt, ap);
    va_end(ap);
    if (bn <= 0) return;
    if (bn >= (int)sizeof body) bn = (int)sizeof body - 1;
    char b[320];
    int n = snprintf(b, sizeof b, "[gl %llu] %s", (unsigned long long)(sceKernelGetProcessTime() / 1000ULL), body);
    if (n <= 0) return;
    if (n >= (int)sizeof b) n = (int)sizeof b - 1;
    if (g_log_fd < 0 && !g_log_fd_tried) {
        g_log_fd_tried = 1;
        g_log_fd = sceKernelOpen(LOG_PATH, O_WRONLY | O_APPEND | O_CREAT, 0666);
    }
    if (g_log_fd >= 0) sceKernelWrite(g_log_fd, b, (size_t)n);
}

typedef void *(*GpaFn)(const char *);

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

static GpaFn g_gpa;

static void *raw_proc(const char *name) {
    if (!g_gpa) {
        int32_t mod = find_sdl3_module();
        if (mod < 0)
            mod = sceKernelLoadStartModule("/data/tessel/natives/libSDL3.so", 0, NULL, 0, NULL, NULL);
        if (mod < 0) {
            glog("[gl] load libSDL3.so failed 0x%08x\n", (unsigned)mod);
            return NULL;
        }
        /* Direct sceKernelLoadStartModule bypasses lwjgl_glue's dlopen
         * contract; run libSDL3's .init_array (Mesa/ACO globals) before use. */
        {
            void *initp = NULL;
            if (sceKernelDlsym(mod, "orbis_run_initializers", &initp) == 0 && initp) {
                int (*init_fn)(void) = NULL;
                memcpy(&init_fn, &initp, sizeof(initp));
                init_fn();
            }
        }
        void *p = NULL;
        int32_t r = sceKernelDlsym(mod, "SDL_GL_GetProcAddress", &p);
        if (r < 0 || !p) {
            glog("[gl] SDL_GL_GetProcAddress not found 0x%08x\n", (unsigned)r);
            return NULL;
        }
        g_gpa = (GpaFn)p;
        glog("[gl] SDL_GL_GetProcAddress ok mod=0x%08x\n", (unsigned)mod);
    }
    return g_gpa(name);
}

/* ---- diagnostic GL call tracing ---- */
static unsigned long g_trace_calls;
#define TRACE(name) do { \
    if (g_trace_calls < 60000) { \
        g_trace_calls++; \
        glog("[gl] " name "\n"); \
    } \
} while (0)

static void *real_of(const char *name) {
    return raw_proc(name);
}
#define REAL(fn, type) \
    static type p_##fn; \
    if (!p_##fn) p_##fn = (type)real_of(#fn)

/* types match the OpenGL C ABI */
typedef unsigned int GLenum_;
typedef unsigned char GLboolean_;
typedef unsigned int GLbitfield_;
typedef int GLint_;
typedef unsigned int GLuint_;
typedef int GLsizei_;
typedef float GLfloat_;
typedef double GLdouble_;
typedef char GLchar_;
typedef intptr_t GLintptr_;
typedef intptr_t GLsizeiptr_;

static const unsigned char *w_glGetString(GLenum_ name) {
    typedef const unsigned char *(*T)(GLenum_);
    REAL(glGetString, T);
    const unsigned char *r = p_glGetString ? p_glGetString(name) : NULL;
    TRACE("glGetString");
    if (name == 0x1F02 && r)
        glog("[gl] GL_VERSION=%s\n", (const char *)r);
    return r;
}
static GLenum_ w_glGetError(void) {
    typedef GLenum_ (*T)(void);
    REAL(glGetError, T);
    return p_glGetError ? p_glGetError() : 0;
}
static void w_glGetIntegerv(GLenum_ pname, GLint_ *params) {
    typedef void (*T)(GLenum_, GLint_ *);
    REAL(glGetIntegerv, T);
    if (p_glGetIntegerv) p_glGetIntegerv(pname, params);
    TRACE("glGetIntegerv");
}
static void w_glTexImage2D(GLenum_ target, GLint_ level, GLint_ internal,
                           GLsizei_ w, GLsizei_ h, GLint_ border,
                           GLenum_ fmt, GLenum_ type, const void *pixels) {
    typedef void (*T)(GLenum_, GLint_, GLint_, GLsizei_, GLsizei_, GLint_, GLenum_, GLenum_, const void *);
    REAL(glTexImage2D, T);
    int on = 0;
    if (g_trace_calls < 60000) {
        g_trace_calls++; on = 1;
        glog("[gl] glTexImage2D enter tgt=0x%x lvl=%d ifmt=0x%x w=%d h=%d b=%d fmt=0x%x type=0x%x px=%p\n",
             (unsigned)target, level, internal, w, h, border, (unsigned)fmt, (unsigned)type, pixels);
    }
    if (p_glTexImage2D) p_glTexImage2D(target, level, internal, w, h, border, fmt, type, pixels);
    else if (on) glog("[gl] glTexImage2D NULL fn\n");
    if (on) glog("[gl] glTexImage2D leave\n");
}
static void w_glTexSubImage2D(GLenum_ target, GLint_ level, GLint_ xoff, GLint_ yoff,
                              GLsizei_ w, GLsizei_ h, GLenum_ fmt, GLenum_ type,
                              const void *pixels) {
    typedef void (*T)(GLenum_, GLint_, GLint_, GLint_, GLsizei_, GLsizei_, GLenum_, GLenum_, const void *);
    REAL(glTexSubImage2D, T);
    int on = 0;
    if (g_trace_calls < 60000) {
        g_trace_calls++; on = 1;
        glog("[gl] glTexSubImage2D enter tgt=0x%x lvl=%d x=%d y=%d w=%d h=%d fmt=0x%x type=0x%x px=%p\n",
             (unsigned)target, level, xoff, yoff, w, h, (unsigned)fmt, (unsigned)type, pixels);
    }
    if (p_glTexSubImage2D) p_glTexSubImage2D(target, level, xoff, yoff, w, h, fmt, type, pixels);
    if (on) glog("[gl] glTexSubImage2D leave\n");
}
static void w_glBindTexture(GLenum_ target, GLuint_ texture) {
    typedef void (*T)(GLenum_, GLuint_);
    REAL(glBindTexture, T);
    if (g_trace_calls < 60000) { g_trace_calls++; glog("[gl] glBindTexture tgt=0x%x id=%u\n", (unsigned)target, texture); }
    if (p_glBindTexture) p_glBindTexture(target, texture);
}
static void w_glGenTextures(GLsizei_ n, GLuint_ *textures) {
    typedef void (*T)(GLsizei_, GLuint_ *);
    REAL(glGenTextures, T);
    if (g_trace_calls < 60000) { g_trace_calls++; glog("[gl] glGenTextures n=%d\n", n); }
    if (p_glGenTextures) p_glGenTextures(n, textures);
    if (g_trace_calls < 60000 && textures && n > 0)
        glog("[gl] glGenTextures ret id=%u\n", textures[0]);
}
static void w_glDeleteTextures(GLsizei_ n, const GLuint_ *textures) {
    typedef void (*T)(GLsizei_, const GLuint_ *);
    REAL(glDeleteTextures, T);
    if (g_trace_calls < 60000) { g_trace_calls++; glog("[gl] glDeleteTextures n=%d\n", n); }
    if (p_glDeleteTextures) p_glDeleteTextures(n, textures);
}
static void w_glTexParameteri(GLenum_ target, GLenum_ pname, GLint_ param) {
    typedef void (*T)(GLenum_, GLenum_, GLint_);
    REAL(glTexParameteri, T);
    if (g_trace_calls < 60000) { g_trace_calls++; glog("[gl] glTexParameteri tgt=0x%x pname=0x%x param=%d\n", (unsigned)target, (unsigned)pname, param); }
    if (p_glTexParameteri) p_glTexParameteri(target, pname, param);
}
static void w_glTexParameterf(GLenum_ target, GLenum_ pname, GLfloat_ param) {
    typedef void (*T)(GLenum_, GLenum_, GLfloat_);
    REAL(glTexParameterf, T);
    if (g_trace_calls < 60000) { g_trace_calls++; glog("[gl] glTexParameterf tgt=0x%x pname=0x%x param=%f\n", (unsigned)target, (unsigned)pname, (double)param); }
    if (p_glTexParameterf) p_glTexParameterf(target, pname, param);
}
static void w_glPixelStorei(GLenum_ pname, GLint_ param) {
    typedef void (*T)(GLenum_, GLint_);
    REAL(glPixelStorei, T);
    if (g_trace_calls < 60000) { g_trace_calls++; glog("[gl] glPixelStorei pname=0x%x param=%d\n", (unsigned)pname, param); }
    if (p_glPixelStorei) p_glPixelStorei(pname, param);
}
static void w_glGenerateMipmap(GLenum_ target) {
    typedef void (*T)(GLenum_);
    REAL(glGenerateMipmap, T);
    TRACE("glGenerateMipmap");
    if (p_glGenerateMipmap) p_glGenerateMipmap(target);
}
static void w_glActiveTexture(GLenum_ texture) {
    typedef void (*T)(GLenum_);
    REAL(glActiveTexture, T);
    TRACE("glActiveTexture");
    if (p_glActiveTexture) p_glActiveTexture(texture);
}
static GLuint_ w_glCreateShader(GLenum_ type) {
    typedef GLuint_ (*T)(GLenum_);
    REAL(glCreateShader, T);
    TRACE("glCreateShader");
    return p_glCreateShader ? p_glCreateShader(type) : 0;
}
static void w_glShaderSource(GLuint_ shader, GLsizei_ count, const GLchar_ *const *str, const GLint_ *len) {
    typedef void (*T)(GLuint_, GLsizei_, const GLchar_ *const *, const GLint_ *);
    REAL(glShaderSource, T);
    TRACE("glShaderSource");
    if (p_glShaderSource) p_glShaderSource(shader, count, str, len);
}
static void w_glCompileShader(GLuint_ shader) {
    typedef void (*T)(GLuint_);
    REAL(glCompileShader, T);
    TRACE("glCompileShader");
    if (p_glCompileShader) p_glCompileShader(shader);
}
static void w_glGetShaderiv(GLuint_ shader, GLenum_ pname, GLint_ *params) {
    typedef void (*T)(GLuint_, GLenum_, GLint_ *);
    REAL(glGetShaderiv, T);
    TRACE("glGetShaderiv");
    if (p_glGetShaderiv) p_glGetShaderiv(shader, pname, params);
}
static void w_glGetShaderInfoLog(GLuint_ shader, GLsizei_ maxlen, GLsizei_ *len, GLchar_ *log) {
    typedef void (*T)(GLuint_, GLsizei_, GLsizei_ *, GLchar_ *);
    REAL(glGetShaderInfoLog, T);
    TRACE("glGetShaderInfoLog");
    if (p_glGetShaderInfoLog) p_glGetShaderInfoLog(shader, maxlen, len, log);
}
static GLuint_ w_glCreateProgram(void) {
    typedef GLuint_ (*T)(void);
    REAL(glCreateProgram, T);
    TRACE("glCreateProgram");
    return p_glCreateProgram ? p_glCreateProgram() : 0;
}
static void w_glAttachShader(GLuint_ prog, GLuint_ shader) {
    typedef void (*T)(GLuint_, GLuint_);
    REAL(glAttachShader, T);
    TRACE("glAttachShader");
    if (p_glAttachShader) p_glAttachShader(prog, shader);
}
static void w_glBindAttribLocation(GLuint_ prog, GLuint_ index, const GLchar_ *name) {
    typedef void (*T)(GLuint_, GLuint_, const GLchar_ *);
    REAL(glBindAttribLocation, T);
    TRACE("glBindAttribLocation");
    if (p_glBindAttribLocation) p_glBindAttribLocation(prog, index, name);
}
static void w_glLinkProgram(GLuint_ prog) {
    typedef void (*T)(GLuint_);
    REAL(glLinkProgram, T);
    TRACE("glLinkProgram");
    if (p_glLinkProgram) p_glLinkProgram(prog);
}
static void w_glGetProgramiv(GLuint_ prog, GLenum_ pname, GLint_ *params) {
    typedef void (*T)(GLuint_, GLenum_, GLint_ *);
    REAL(glGetProgramiv, T);
    TRACE("glGetProgramiv");
    if (p_glGetProgramiv) p_glGetProgramiv(prog, pname, params);
}
static void w_glGetProgramInfoLog(GLuint_ prog, GLsizei_ maxlen, GLsizei_ *len, GLchar_ *log) {
    typedef void (*T)(GLuint_, GLsizei_, GLsizei_ *, GLchar_ *);
    REAL(glGetProgramInfoLog, T);
    TRACE("glGetProgramInfoLog");
    if (p_glGetProgramInfoLog) p_glGetProgramInfoLog(prog, maxlen, len, log);
}
static void w_glUseProgram(GLuint_ prog) {
    typedef void (*T)(GLuint_);
    REAL(glUseProgram, T);
    TRACE("glUseProgram");
    if (p_glUseProgram) p_glUseProgram(prog);
}
static GLint_ w_glGetUniformLocation(GLuint_ prog, const GLchar_ *name) {
    typedef GLint_ (*T)(GLuint_, const GLchar_ *);
    REAL(glGetUniformLocation, T);
    TRACE("glGetUniformLocation");
    return p_glGetUniformLocation ? p_glGetUniformLocation(prog, name) : -1;
}
static void w_glUniform1i(GLint_ loc, GLint_ v0) {
    typedef void (*T)(GLint_, GLint_);
    REAL(glUniform1i, T);
    TRACE("glUniform1i");
    if (p_glUniform1i) p_glUniform1i(loc, v0);
}
static void w_glUniformMatrix4fv(GLint_ loc, GLsizei_ count, GLboolean_ transpose, const GLfloat_ *val) {
    typedef void (*T)(GLint_, GLsizei_, GLboolean_, const GLfloat_ *);
    REAL(glUniformMatrix4fv, T);
    TRACE("glUniformMatrix4fv");
    if (p_glUniformMatrix4fv) p_glUniformMatrix4fv(loc, count, transpose, val);
}
static void w_glGenBuffers(GLsizei_ n, GLuint_ *buffers) {
    typedef void (*T)(GLsizei_, GLuint_ *);
    REAL(glGenBuffers, T);
    TRACE("glGenBuffers");
    if (p_glGenBuffers) p_glGenBuffers(n, buffers);
}
static void w_glBindBuffer(GLenum_ target, GLuint_ buffer) {
    typedef void (*T)(GLenum_, GLuint_);
    REAL(glBindBuffer, T);
    TRACE("glBindBuffer");
    if (p_glBindBuffer) p_glBindBuffer(target, buffer);
}
static void w_glBufferData(GLenum_ target, GLsizeiptr_ size, const void *data, GLenum_ usage) {
    typedef void (*T)(GLenum_, GLsizeiptr_, const void *, GLenum_);
    REAL(glBufferData, T);
    TRACE("glBufferData");
    if (p_glBufferData) p_glBufferData(target, size, data, usage);
}
static void w_glBufferSubData(GLenum_ target, GLintptr_ offset, GLsizeiptr_ size, const void *data) {
    typedef void (*T)(GLenum_, GLintptr_, GLsizeiptr_, const void *);
    REAL(glBufferSubData, T);
    TRACE("glBufferSubData");
    if (p_glBufferSubData) p_glBufferSubData(target, offset, size, data);
}
static void w_glGenVertexArrays(GLsizei_ n, GLuint_ *arrays) {
    typedef void (*T)(GLsizei_, GLuint_ *);
    REAL(glGenVertexArrays, T);
    TRACE("glGenVertexArrays");
    if (p_glGenVertexArrays) p_glGenVertexArrays(n, arrays);
}
static void w_glBindVertexArray(GLuint_ array) {
    typedef void (*T)(GLuint_);
    REAL(glBindVertexArray, T);
    TRACE("glBindVertexArray");
    if (p_glBindVertexArray) p_glBindVertexArray(array);
}
static void w_glEnableVertexAttribArray(GLuint_ index) {
    typedef void (*T)(GLuint_);
    REAL(glEnableVertexAttribArray, T);
    TRACE("glEnableVertexAttribArray");
    if (p_glEnableVertexAttribArray) p_glEnableVertexAttribArray(index);
}
static void w_glVertexAttribPointer(GLuint_ index, GLint_ size, GLenum_ type, GLboolean_ normalized,
                                    GLsizei_ stride, const void *ptr) {
    typedef void (*T)(GLuint_, GLint_, GLenum_, GLboolean_, GLsizei_, const void *);
    REAL(glVertexAttribPointer, T);
    TRACE("glVertexAttribPointer");
    if (p_glVertexAttribPointer) p_glVertexAttribPointer(index, size, type, normalized, stride, ptr);
}
static void w_glDrawArrays(GLenum_ mode, GLint_ first, GLsizei_ count) {
    typedef void (*T)(GLenum_, GLint_, GLsizei_);
    REAL(glDrawArrays, T);
    int on = 0;
    if (g_trace_calls < 60000) { g_trace_calls++; on = 1; glog("[gl] glDrawArrays enter mode=0x%x first=%d count=%d\n", (unsigned)mode, first, count); }
    if (p_glDrawArrays) p_glDrawArrays(mode, first, count);
    if (on) glog("[gl] glDrawArrays leave\n");
}
static void w_glDrawElements(GLenum_ mode, GLsizei_ count, GLenum_ type, const void *indices) {
    typedef void (*T)(GLenum_, GLsizei_, GLenum_, const void *);
    REAL(glDrawElements, T);
    TRACE("glDrawElements");
    if (p_glDrawElements) p_glDrawElements(mode, count, type, indices);
}
static void w_glClear(GLbitfield_ mask) {
    typedef void (*T)(GLbitfield_);
    REAL(glClear, T);
    TRACE("glClear");
    if (p_glClear) p_glClear(mask);
}
static void w_glClearColor(GLfloat_ r, GLfloat_ g, GLfloat_ b, GLfloat_ a) {
    typedef void (*T)(GLfloat_, GLfloat_, GLfloat_, GLfloat_);
    REAL(glClearColor, T);
    TRACE("glClearColor");
    if (p_glClearColor) p_glClearColor(r, g, b, a);
}
static void w_glViewport(GLint_ x, GLint_ y, GLsizei_ w, GLsizei_ h) {
    typedef void (*T)(GLint_, GLint_, GLsizei_, GLsizei_);
    REAL(glViewport, T);
    TRACE("glViewport");
    if (p_glViewport) p_glViewport(x, y, w, h);
}
static void w_glEnable(GLenum_ cap) {
    typedef void (*T)(GLenum_);
    REAL(glEnable, T);
    TRACE("glEnable");
    if (p_glEnable) p_glEnable(cap);
}
static void w_glDisable(GLenum_ cap) {
    typedef void (*T)(GLenum_);
    REAL(glDisable, T);
    TRACE("glDisable");
    if (p_glDisable) p_glDisable(cap);
}
static void w_glBlendFunc(GLenum_ sfactor, GLenum_ dfactor) {
    typedef void (*T)(GLenum_, GLenum_);
    REAL(glBlendFunc, T);
    TRACE("glBlendFunc");
    if (p_glBlendFunc) p_glBlendFunc(sfactor, dfactor);
}
static void w_glDepthFunc(GLenum_ func) {
    typedef void (*T)(GLenum_);
    REAL(glDepthFunc, T);
    TRACE("glDepthFunc");
    if (p_glDepthFunc) p_glDepthFunc(func);
}
static void w_glDepthMask(GLboolean_ flag) {
    typedef void (*T)(GLboolean_);
    REAL(glDepthMask, T);
    TRACE("glDepthMask");
    if (p_glDepthMask) p_glDepthMask(flag);
}
static void w_glScissor(GLint_ x, GLint_ y, GLsizei_ w, GLsizei_ h) {
    typedef void (*T)(GLint_, GLint_, GLsizei_, GLsizei_);
    REAL(glScissor, T);
    TRACE("glScissor");
    if (p_glScissor) p_glScissor(x, y, w, h);
}
static void w_glReadPixels(GLint_ x, GLint_ y, GLsizei_ w, GLsizei_ h, GLenum_ fmt, GLenum_ type, void *pixels) {
    typedef void (*T)(GLint_, GLint_, GLsizei_, GLsizei_, GLenum_, GLenum_, void *);
    REAL(glReadPixels, T);
    TRACE("glReadPixels");
    if (p_glReadPixels) p_glReadPixels(x, y, w, h, fmt, type, pixels);
}
static void w_glGetTexImage(GLenum_ target, GLint_ level, GLenum_ fmt, GLenum_ type, void *pixels) {
    typedef void (*T)(GLenum_, GLint_, GLenum_, GLenum_, void *);
    REAL(glGetTexImage, T);
    TRACE("glGetTexImage");
    if (p_glGetTexImage) p_glGetTexImage(target, level, fmt, type, pixels);
}
static void w_glBindFramebuffer(GLenum_ target, GLuint_ fb) {
    typedef void (*T)(GLenum_, GLuint_);
    REAL(glBindFramebuffer, T);
    TRACE("glBindFramebuffer");
    if (p_glBindFramebuffer) p_glBindFramebuffer(target, fb);
}
static void w_glGenFramebuffers(GLsizei_ n, GLuint_ *ids) {
    typedef void (*T)(GLsizei_, GLuint_ *);
    REAL(glGenFramebuffers, T);
    TRACE("glGenFramebuffers");
    if (p_glGenFramebuffers) p_glGenFramebuffers(n, ids);
}
static void w_glDeleteFramebuffers(GLsizei_ n, const GLuint_ *ids) {
    typedef void (*T)(GLsizei_, const GLuint_ *);
    REAL(glDeleteFramebuffers, T);
    TRACE("glDeleteFramebuffers");
    if (p_glDeleteFramebuffers) p_glDeleteFramebuffers(n, ids);
}
static void w_glFramebufferTexture2D(GLenum_ target, GLenum_ attachment, GLenum_ textarget, GLuint_ tex, GLint_ level) {
    typedef void (*T)(GLenum_, GLenum_, GLenum_, GLuint_, GLint_);
    REAL(glFramebufferTexture2D, T);
    TRACE("glFramebufferTexture2D");
    if (p_glFramebufferTexture2D) p_glFramebufferTexture2D(target, attachment, textarget, tex, level);
}
static GLenum_ w_glCheckFramebufferStatus(GLenum_ target) {
    typedef GLenum_ (*T)(GLenum_);
    REAL(glCheckFramebufferStatus, T);
    TRACE("glCheckFramebufferStatus");
    return p_glCheckFramebufferStatus ? p_glCheckFramebufferStatus(target) : 0;
}
static void w_glBlitFramebuffer(GLint_ a, GLint_ b, GLint_ c, GLint_ d, GLint_ e, GLint_ f, GLint_ g, GLint_ h,
                                GLbitfield_ mask, GLenum_ filter) {
    typedef void (*T)(GLint_, GLint_, GLint_, GLint_, GLint_, GLint_, GLint_, GLint_, GLbitfield_, GLenum_);
    REAL(glBlitFramebuffer, T);
    TRACE("glBlitFramebuffer");
    if (p_glBlitFramebuffer) p_glBlitFramebuffer(a, b, c, d, e, f, g, h, mask, filter);
}
static void w_glFinish(void) {
    typedef void (*T)(void);
    REAL(glFinish, T);
    TRACE("glFinish");
    if (p_glFinish) p_glFinish();
}
static void w_glFlush(void) {
    typedef void (*T)(void);
    REAL(glFlush, T);
    TRACE("glFlush");
    if (p_glFlush) p_glFlush();
}
static void w_glLineWidth(GLfloat_ width) {
    typedef void (*T)(GLfloat_);
    REAL(glLineWidth, T);
    TRACE("glLineWidth");
    if (p_glLineWidth) p_glLineWidth(width);
}
static void w_glPolygonOffset(GLfloat_ factor, GLfloat_ units) {
    typedef void (*T)(GLfloat_, GLfloat_);
    REAL(glPolygonOffset, T);
    TRACE("glPolygonOffset");
    if (p_glPolygonOffset) p_glPolygonOffset(factor, units);
}
static void w_glColorMask(GLboolean_ r, GLboolean_ g, GLboolean_ b, GLboolean_ a) {
    typedef void (*T)(GLboolean_, GLboolean_, GLboolean_, GLboolean_);
    REAL(glColorMask, T);
    TRACE("glColorMask");
    if (p_glColorMask) p_glColorMask(r, g, b, a);
}
static void w_glCullFace(GLenum_ mode) {
    typedef void (*T)(GLenum_);
    REAL(glCullFace, T);
    TRACE("glCullFace");
    if (p_glCullFace) p_glCullFace(mode);
}
static void w_glFrontFace(GLenum_ mode) {
    typedef void (*T)(GLenum_);
    REAL(glFrontFace, T);
    TRACE("glFrontFace");
    if (p_glFrontFace) p_glFrontFace(mode);
}
static void w_glDeleteShader(GLuint_ shader) {
    typedef void (*T)(GLuint_);
    REAL(glDeleteShader, T);
    TRACE("glDeleteShader");
    if (p_glDeleteShader) p_glDeleteShader(shader);
}
static void w_glDeleteProgram(GLuint_ prog) {
    typedef void (*T)(GLuint_);
    REAL(glDeleteProgram, T);
    TRACE("glDeleteProgram");
    if (p_glDeleteProgram) p_glDeleteProgram(prog);
}
static void w_glDeleteBuffers(GLsizei_ n, const GLuint_ *b) {
    typedef void (*T)(GLsizei_, const GLuint_ *);
    REAL(glDeleteBuffers, T);
    TRACE("glDeleteBuffers");
    if (p_glDeleteBuffers) p_glDeleteBuffers(n, b);
}
static void w_glDeleteVertexArrays(GLsizei_ n, const GLuint_ *a) {
    typedef void (*T)(GLsizei_, const GLuint_ *);
    REAL(glDeleteVertexArrays, T);
    TRACE("glDeleteVertexArrays");
    if (p_glDeleteVertexArrays) p_glDeleteVertexArrays(n, a);
}

static void *resolve_proc(const char *name) {
    if (!name) return NULL;
    if (!diag_verbose_enabled()) return raw_proc(name);
    struct { const char *n; void *p; } table[] = {
        {"glGetString", w_glGetString}, {"glGetError", w_glGetError},
        {"glGetIntegerv", w_glGetIntegerv},
        {"glTexImage2D", w_glTexImage2D}, {"glTexSubImage2D", w_glTexSubImage2D},
        {"glBindTexture", w_glBindTexture}, {"glGenTextures", w_glGenTextures},
        {"glDeleteTextures", w_glDeleteTextures}, {"glTexParameteri", w_glTexParameteri},
        {"glTexParameterf", w_glTexParameterf}, {"glPixelStorei", w_glPixelStorei},
        {"glGenerateMipmap", w_glGenerateMipmap}, {"glActiveTexture", w_glActiveTexture},
        {"glCreateShader", w_glCreateShader}, {"glShaderSource", w_glShaderSource},
        {"glCompileShader", w_glCompileShader}, {"glGetShaderiv", w_glGetShaderiv},
        {"glGetShaderInfoLog", w_glGetShaderInfoLog}, {"glCreateProgram", w_glCreateProgram},
        {"glAttachShader", w_glAttachShader}, {"glBindAttribLocation", w_glBindAttribLocation},
        {"glLinkProgram", w_glLinkProgram}, {"glGetProgramiv", w_glGetProgramiv},
        {"glGetProgramInfoLog", w_glGetProgramInfoLog}, {"glUseProgram", w_glUseProgram},
        {"glGetUniformLocation", w_glGetUniformLocation}, {"glUniform1i", w_glUniform1i},
        {"glUniformMatrix4fv", w_glUniformMatrix4fv},
        {"glGenBuffers", w_glGenBuffers}, {"glBindBuffer", w_glBindBuffer},
        {"glBufferData", w_glBufferData}, {"glBufferSubData", w_glBufferSubData},
        {"glGenVertexArrays", w_glGenVertexArrays}, {"glBindVertexArray", w_glBindVertexArray},
        {"glEnableVertexAttribArray", w_glEnableVertexAttribArray},
        {"glVertexAttribPointer", w_glVertexAttribPointer},
        {"glDrawArrays", w_glDrawArrays}, {"glDrawElements", w_glDrawElements},
        {"glClear", w_glClear}, {"glClearColor", w_glClearColor}, {"glViewport", w_glViewport},
        {"glEnable", w_glEnable}, {"glDisable", w_glDisable}, {"glBlendFunc", w_glBlendFunc},
        {"glDepthFunc", w_glDepthFunc}, {"glDepthMask", w_glDepthMask},
        {"glScissor", w_glScissor}, {"glReadPixels", w_glReadPixels},
        {"glGetTexImage", w_glGetTexImage}, {"glBindFramebuffer", w_glBindFramebuffer},
        {"glGenFramebuffers", w_glGenFramebuffers}, {"glDeleteFramebuffers", w_glDeleteFramebuffers},
        {"glFramebufferTexture2D", w_glFramebufferTexture2D},
        {"glCheckFramebufferStatus", w_glCheckFramebufferStatus},
        {"glBlitFramebuffer", w_glBlitFramebuffer}, {"glFinish", w_glFinish},
        {"glFlush", w_glFlush}, {"glLineWidth", w_glLineWidth},
        {"glPolygonOffset", w_glPolygonOffset}, {"glColorMask", w_glColorMask},
        {"glCullFace", w_glCullFace}, {"glFrontFace", w_glFrontFace},
        {"glDeleteShader", w_glDeleteShader}, {"glDeleteProgram", w_glDeleteProgram},
        {"glDeleteBuffers", w_glDeleteBuffers}, {"glDeleteVertexArrays", w_glDeleteVertexArrays},
    };
    for (size_t i = 0; i < sizeof(table) / sizeof(table[0]); i++)
        if (strcmp(name, table[i].n) == 0) return table[i].p;
    void *addr = raw_proc(name);
    if (!addr) glog("[gl] NULL proc %s\n", name);
    return addr;
}

__attribute__((visibility("default"))) void *eglGetProcAddress(const char *name) {
    return resolve_proc(name);
}

__attribute__((visibility("default"))) void *glXGetProcAddress(const unsigned char *name) {
    return resolve_proc((const char *)name);
}

__attribute__((visibility("default"))) void *glXGetProcAddressARB(const unsigned char *name) {
    return resolve_proc((const char *)name);
}
