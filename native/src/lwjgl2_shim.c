/* Owned LWJGL 2 platform bridge for PS4/Orbis.
 *
 * LWJGL 2 expects a Linux/X11/GLX platform layer.  Instead of X11, this
 * bridge drives the already-confirmed libSDL3.so shim (EGL/Mesa/zink GL,
 * PS4 pad -> SDL mouse/keyboard, PS4 system IME) and exposes a small JNI
 * surface for the compat platform classes in the LWJGL 2 native set.
 */
#include <SDL3/SDL.h>
#include <orbis/libkernel.h>
#include <jni.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tessel_diag.h"

#define SDL3_PATH "/data/tessel/natives/libSDL3.so"
#define LOG_PATH "/data/tessel/lwjgl2.log"

static void l2log(const char *fmt, ...) {
    if (!tessel_diag_verbose_enabled()) return;
    char body[448];
    va_list ap;
    va_start(ap, fmt);
    int bn = vsnprintf(body, sizeof(body), fmt, ap);
    va_end(ap);
    if (bn <= 0) return;
    if (bn >= (int)sizeof(body)) bn = (int)sizeof(body) - 1;
    char line[512];
    int ln = snprintf(line, sizeof(line), "[lwjgl2 %llu] %s\n",
                      (unsigned long long)(sceKernelGetProcessTime() / 1000ULL), body);
    if (ln <= 0) return;
    if (ln >= (int)sizeof(line)) ln = (int)sizeof(line) - 1;
    int fd = sceKernelOpen(LOG_PATH, 0x1 | 0x8 | 0x200, 0644);
    if (fd >= 0) {
        sceKernelWrite(fd, line, (size_t)ln);
        sceKernelClose(fd);
    }
}

struct SdlProcs {
    __typeof__(&SDL_Init) SDL_Init;
    __typeof__(&SDL_Quit) SDL_Quit;
    __typeof__(&SDL_GetTicksNS) SDL_GetTicksNS;
    __typeof__(&SDL_GetError) SDL_GetError;
    __typeof__(&SDL_CreateWindow) SDL_CreateWindow;
    __typeof__(&SDL_DestroyWindow) SDL_DestroyWindow;
    __typeof__(&SDL_ShowWindow) SDL_ShowWindow;
    __typeof__(&SDL_SetWindowTitle) SDL_SetWindowTitle;
    __typeof__(&SDL_GetWindowSize) SDL_GetWindowSize;
    __typeof__(&SDL_GetWindowFlags) SDL_GetWindowFlags;
    __typeof__(&SDL_GL_SetAttribute) SDL_GL_SetAttribute;
    __typeof__(&SDL_GL_CreateContext) SDL_GL_CreateContext;
    __typeof__(&SDL_GL_MakeCurrent) SDL_GL_MakeCurrent;
    __typeof__(&SDL_GL_DestroyContext) SDL_GL_DestroyContext;
    __typeof__(&SDL_GL_GetProcAddress) SDL_GL_GetProcAddress;
    __typeof__(&SDL_GL_SetSwapInterval) SDL_GL_SetSwapInterval;
    __typeof__(&SDL_GL_SwapWindow) SDL_GL_SwapWindow;
    __typeof__(&SDL_GL_LoadLibrary) SDL_GL_LoadLibrary;
    __typeof__(&SDL_PollEvent) SDL_PollEvent;
    __typeof__(&SDL_PumpEvents) SDL_PumpEvents;
    __typeof__(&SDL_GetKeyboardState) SDL_GetKeyboardState;
    __typeof__(&SDL_GetMouseState) SDL_GetMouseState;
    __typeof__(&SDL_SetWindowRelativeMouseMode) SDL_SetWindowRelativeMouseMode;
    __typeof__(&SDL_WarpMouseInWindow) SDL_WarpMouseInWindow;
    __typeof__(&SDL_ShowCursor) SDL_ShowCursor;
    __typeof__(&SDL_HideCursor) SDL_HideCursor;
    __typeof__(&SDL_StartTextInput) SDL_StartTextInput;
    __typeof__(&SDL_StopTextInput) SDL_StopTextInput;
    __typeof__(&SDL_SetClipboardText) SDL_SetClipboardText;
    __typeof__(&SDL_GetClipboardText) SDL_GetClipboardText;
    __typeof__(&SDL_free) SDL_free;
    __typeof__(&SDL_SetWindowSize) SDL_SetWindowSize;
    __typeof__(&SDL_GetWindowPosition) SDL_GetWindowPosition;
};

static struct SdlProcs sdl;
static bool g_sdl_loaded;
static int32_t g_sdl_mod = -1;

#define LOAD_SDL(name) do { \
    void *_p = NULL; \
    if (sceKernelDlsym(g_sdl_mod, #name, &_p) != 0 || !_p) { \
        l2log("missing SDL symbol %s", #name); \
        return false; \
    } \
    memcpy(&sdl.name, &_p, sizeof(_p)); \
} while (0)

static bool load_sdl(void) {
    if (g_sdl_loaded) return true;
    g_sdl_mod = (int32_t)sceKernelLoadStartModule(SDL3_PATH, 0, NULL, 0, NULL, NULL);
    if (g_sdl_mod < 0) {
        l2log("load %s failed 0x%08x", SDL3_PATH, (unsigned)g_sdl_mod);
        return false;
    }
    void *initp = NULL;
    if (sceKernelDlsym(g_sdl_mod, "orbis_run_initializers", &initp) == 0 && initp) {
        int (*init_fn)(void) = NULL;
        memcpy(&init_fn, &initp, sizeof(initp));
        int rc = init_fn();
        l2log("libSDL3 initializers rc=%d", rc);
    }
    LOAD_SDL(SDL_Init);
    LOAD_SDL(SDL_Quit);
    LOAD_SDL(SDL_GetTicksNS);
    LOAD_SDL(SDL_GetError);
    LOAD_SDL(SDL_CreateWindow);
    LOAD_SDL(SDL_DestroyWindow);
    LOAD_SDL(SDL_ShowWindow);
    LOAD_SDL(SDL_SetWindowTitle);
    LOAD_SDL(SDL_GetWindowSize);
    LOAD_SDL(SDL_GetWindowFlags);
    LOAD_SDL(SDL_GL_SetAttribute);
    LOAD_SDL(SDL_GL_CreateContext);
    LOAD_SDL(SDL_GL_MakeCurrent);
    LOAD_SDL(SDL_GL_DestroyContext);
    LOAD_SDL(SDL_GL_GetProcAddress);
    LOAD_SDL(SDL_GL_SetSwapInterval);
    LOAD_SDL(SDL_GL_SwapWindow);
    LOAD_SDL(SDL_GL_LoadLibrary);
    LOAD_SDL(SDL_PollEvent);
    LOAD_SDL(SDL_PumpEvents);
    LOAD_SDL(SDL_GetKeyboardState);
    LOAD_SDL(SDL_GetMouseState);
    LOAD_SDL(SDL_SetWindowRelativeMouseMode);
    LOAD_SDL(SDL_WarpMouseInWindow);
    LOAD_SDL(SDL_ShowCursor);
    LOAD_SDL(SDL_HideCursor);
    LOAD_SDL(SDL_StartTextInput);
    LOAD_SDL(SDL_StopTextInput);
    LOAD_SDL(SDL_SetClipboardText);
    LOAD_SDL(SDL_GetClipboardText);
    LOAD_SDL(SDL_free);
    LOAD_SDL(SDL_SetWindowSize);
    LOAD_SDL(SDL_GetWindowPosition);
    void *pump = NULL;
    if (sceKernelDlsym(g_sdl_mod, "tessel_sdl_poll_pump", &pump) == 0 && pump) {
        void (*set_pump)(int) = NULL;
        memcpy(&set_pump, &pump, sizeof(pump));
        set_pump(0);
    }
    g_sdl_loaded = true;
    return true;
}
#undef LOAD_SDL

/* LWJGL2 scancode-style key codes from SDL scancodes. */
static int key_from_scancode(SDL_Scancode sc) {
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) {
        static const unsigned char map[26] = {
            30, 48, 46, 32, 18, 33, 34, 35, 23, 36, 37, 38, 50,
            49, 24, 25, 16, 19, 31, 20, 22, 47, 17, 45, 21, 44
        };
        return map[sc - SDL_SCANCODE_A];
    }
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_0)
        return 2 + (sc - SDL_SCANCODE_1);
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F10)
        return 59 + (sc - SDL_SCANCODE_F1);
    switch (sc) {
        case SDL_SCANCODE_ESCAPE: return 1;
        case SDL_SCANCODE_MINUS: return 12;
        case SDL_SCANCODE_EQUALS: return 13;
        case SDL_SCANCODE_BACKSPACE: return 14;
        case SDL_SCANCODE_TAB: return 15;
        case SDL_SCANCODE_LEFTBRACKET: return 26;
        case SDL_SCANCODE_RIGHTBRACKET: return 27;
        case SDL_SCANCODE_RETURN: return 28;
        case SDL_SCANCODE_LCTRL: return 29;
        case SDL_SCANCODE_SEMICOLON: return 39;
        case SDL_SCANCODE_APOSTROPHE: return 40;
        case SDL_SCANCODE_GRAVE: return 41;
        case SDL_SCANCODE_LSHIFT: return 42;
        case SDL_SCANCODE_BACKSLASH: return 43;
        case SDL_SCANCODE_RSHIFT: return 54;
        case SDL_SCANCODE_LALT: return 56;
        case SDL_SCANCODE_SPACE: return 57;
        case SDL_SCANCODE_CAPSLOCK: return 58;
        case SDL_SCANCODE_F11: return 87;
        case SDL_SCANCODE_F12: return 88;
        case SDL_SCANCODE_RCTRL: return 157;
        case SDL_SCANCODE_RALT: return 184;
        case SDL_SCANCODE_COMMA: return 51;
        case SDL_SCANCODE_PERIOD: return 52;
        case SDL_SCANCODE_SLASH: return 53;
        case SDL_SCANCODE_UP: return 200;
        case SDL_SCANCODE_LEFT: return 203;
        case SDL_SCANCODE_RIGHT: return 205;
        case SDL_SCANCODE_DOWN: return 208;
        case SDL_SCANCODE_PAGEUP: return 201;
        case SDL_SCANCODE_PAGEDOWN: return 209;
        case SDL_SCANCODE_HOME: return 199;
        case SDL_SCANCODE_END: return 207;
        case SDL_SCANCODE_INSERT: return 210;
        case SDL_SCANCODE_DELETE: return 211;
        case SDL_SCANCODE_KP_0: return 82;
        case SDL_SCANCODE_KP_1: return 79;
        case SDL_SCANCODE_KP_2: return 80;
        case SDL_SCANCODE_KP_3: return 81;
        case SDL_SCANCODE_KP_4: return 75;
        case SDL_SCANCODE_KP_5: return 76;
        case SDL_SCANCODE_KP_6: return 77;
        case SDL_SCANCODE_KP_7: return 71;
        case SDL_SCANCODE_KP_8: return 72;
        case SDL_SCANCODE_KP_9: return 73;
        case SDL_SCANCODE_KP_PERIOD: return 83;
        case SDL_SCANCODE_KP_DIVIDE: return 181;
        case SDL_SCANCODE_KP_MULTIPLY: return 55;
        case SDL_SCANCODE_KP_MINUS: return 74;
        case SDL_SCANCODE_KP_PLUS: return 78;
        case SDL_SCANCODE_KP_ENTER: return 156;
        default: return 0;
    }
}

#define KEY_EV_SIZE 18
#define MOUSE_EV_SIZE 22
#define KEY_Q_CAP 512
#define MOUSE_Q_CAP 512

typedef struct {
    int32_t key;
    uint8_t state;
    int32_t ch;
    int64_t nanos;
    uint8_t repeat;
} KeyEv;

typedef struct {
    int8_t button;
    uint8_t state;
    int32_t dx, dy, wheel;
    int64_t nanos;
} MouseEv;

/* LWJGL 2 reads mouse/keyboard event buffers from java.nio.ByteBuffer.allocate
 * (big-endian by default), and upstream LinuxMouse/LinuxKeyboard serialize
 * through buffers of that same order.  Encode multi-byte fields big-endian. */
static void put_be32(unsigned char *p, uint32_t v) {
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)v;
}

static void put_be64(unsigned char *p, uint64_t v) {
    put_be32(p, (uint32_t)(v >> 32));
    put_be32(p + 4, (uint32_t)v);
}

static KeyEv kq[KEY_Q_CAP];
static int kq_head, kq_count;
static MouseEv mq[MOUSE_Q_CAP];
static int mq_head, mq_count;
static uint8_t g_keys[256];
static uint8_t g_buttons[16];
/* The SDL menu probe injects Ctrl+A/C as one burst of synthetic key events
 * (including the final Ctrl release).  LWJGL 2's GuiScreen checks
 * Keyboard.isKeyDown(LCONTROL), which samples the polled key-down buffer, so
 * keep the synthetic Ctrl state asserted across a few polls after such a chord
 * instead of letting the release clear it before Minecraft processes A/C. */
static int g_lctrl_hold_polls;
static bool g_batch_lctrl_down, g_batch_a, g_batch_c;
static int g_button_count = 3;
static SDL_Window *g_window;
static SDL_GLContext g_glctx;
static bool g_initialized;
static bool g_grabbed;
static bool g_context_current;
static bool g_close_requested;
static bool g_resized;
static int g_mouse_x = 960, g_mouse_y = 540;
static int g_acc_dx, g_acc_dy, g_acc_wheel;
static uint64_t g_last_log_ns;

static int32_t now_ns(void) {
    return (int32_t)(sdl.SDL_GetTicksNS ? (int64_t)sdl.SDL_GetTicksNS() : 0);
}

static int64_t now_ns64(void) {
    return sdl.SDL_GetTicksNS ? (int64_t)sdl.SDL_GetTicksNS() : 0;
}

static void kq_push(int key, int state, int ch, bool repeat) {
    // key 0 is LWJGL's KEY_NONE marker for character-only text events.
    if (key < 0 || key > 255) return;
    if (kq_count >= KEY_Q_CAP) {
        kq_head = (kq_head + 1) % KEY_Q_CAP;
        kq_count--;
    }
    KeyEv *e = &kq[(kq_head + kq_count) % KEY_Q_CAP];
    e->key = key;
    e->state = state ? 1 : 0;
    e->ch = ch;
    e->nanos = now_ns64();
    e->repeat = repeat ? 1 : 0;
    if (key > 0) {
        if (key == 29 && !state && g_batch_lctrl_down && g_batch_a && g_batch_c) {
            g_lctrl_hold_polls = 8;
        } else {
            g_keys[key] = state ? 1 : 0;
            if (key == 29) g_lctrl_hold_polls = 0;
        }
    }
    kq_count++;
}

static void mq_push(int button, int state, int dx, int dy, int wheel) {
    if (mq_count >= MOUSE_Q_CAP) {
        mq_head = (mq_head + 1) % MOUSE_Q_CAP;
        mq_count--;
    }
    MouseEv *e = &mq[(mq_head + mq_count) % MOUSE_Q_CAP];
    e->button = (int8_t)button;
    e->state = state ? 1 : 0;
    e->dx = dx;
    e->dy = dy;
    e->wheel = wheel;
    e->nanos = now_ns64();
    mq_count++;
}

static void mouse_event_coords(int *dx, int *dy) {
    if (g_grabbed) {
        *dx = 0;
        *dy = 0;
    } else {
        *dx = g_mouse_x;
        *dy = 1079 - g_mouse_y;
    }
}

static void queue_text_utf8(const char *s) {
    if (!s) return;
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        uint32_t cp = *p++;
        if (cp < 0x80) {
        } else if ((cp & 0xE0) == 0xC0 && (*p & 0xC0) == 0x80) {
            cp = ((cp & 0x1F) << 6) | (*p++ & 0x3F);
        } else if ((cp & 0xF0) == 0xE0 && p[0] && p[1] &&
                   (p[0] & 0xC0) == 0x80 && (p[1] & 0xC0) == 0x80) {
            cp = ((cp & 0x0F) << 12) | ((p[0] & 0x3F) << 6) | (p[1] & 0x3F);
            p += 2;
        } else if ((cp & 0xF8) == 0xF0 && p[0] && p[1] && p[2] &&
                   (p[0] & 0xC0) == 0x80 && (p[1] & 0xC0) == 0x80 &&
                   (p[2] & 0xC0) == 0x80) {
            cp = ((cp & 0x07) << 18) | ((p[0] & 0x3F) << 12) |
                 ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
            p += 3;
        } else {
            continue;
        }
        if (cp <= 0xFFFF) {
            kq_push(0, 1, (int)cp, false);
        } else {
            cp -= 0x10000;
            kq_push(0, 1, (int)(0xD800 + (cp >> 10)), false);
            kq_push(0, 1, (int)(0xDC00 + (cp & 0x3FF)), false);
        }
    }
}

static void handle_sdl_event(const SDL_Event *ev) {
    switch (ev->type) {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            int key = key_from_scancode(ev->key.scancode);
            bool down = ev->type == SDL_EVENT_KEY_DOWN;
            if (key > 0) {
                if (key == 29 && down) g_batch_lctrl_down = true;
                else if (key == 30) g_batch_a = true;
                else if (key == 46) g_batch_c = true;
                kq_push(key, down, 0, ev->key.repeat);
                if (down && ev->key.scancode == SDL_SCANCODE_T && g_grabbed && sdl.SDL_StartTextInput)
                    sdl.SDL_StartTextInput(g_window);
                if (down && ev->key.scancode == SDL_SCANCODE_SLASH && g_grabbed && sdl.SDL_StartTextInput)
                    sdl.SDL_StartTextInput(g_window);
            }
            break;
        }
        case SDL_EVENT_TEXT_INPUT:
            l2log("text input '%s'", ev->text.text ? ev->text.text : "");
            queue_text_utf8(ev->text.text);
            break;
        case SDL_EVENT_MOUSE_MOTION: {
            int x = (int)(ev->motion.x + 0.5f);
            int y = (int)(ev->motion.y + 0.5f);
            if (g_grabbed) {
                int dx = (int)ev->motion.xrel;
                int dy = -(int)ev->motion.yrel;
                if (dx || dy) {
                    g_acc_dx += dx;
                    g_acc_dy += dy;
                    mq_push(-1, 0, dx, dy, 0);
                }
            } else {
                g_mouse_x = x;
                g_mouse_y = y;
                mq_push(-1, 0, x, 1079 - y, 0);
            }
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            int b = -1;
            switch (ev->button.button) {
                case SDL_BUTTON_LEFT: b = 0; break;
                case SDL_BUTTON_RIGHT: b = 1; break;
                case SDL_BUTTON_MIDDLE: b = 2; break;
                default: break;
            }
            if (b >= 0 && b < (int)sizeof(g_buttons)) {
                int st = ev->button.down ? 1 : 0;
                g_buttons[b] = (uint8_t)st;
                int dx, dy;
                mouse_event_coords(&dx, &dy);
                mq_push(b, st, dx, dy, 0);
            }
            break;
        }
        case SDL_EVENT_MOUSE_WHEEL: {
            int wheel = (int)(ev->wheel.y * 120.0f);
            g_acc_wheel += wheel;
            int dx, dy;
            mouse_event_coords(&dx, &dy);
            mq_push(-1, 0, dx, dy, wheel);
            break;
        }
        case SDL_EVENT_WINDOW_RESIZED:
            g_resized = true;
            break;
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            g_close_requested = true;
            break;
        default:
            break;
    }
}

static void pump_events(void) {
    if (!g_initialized || !g_window) return;
    if (g_lctrl_hold_polls > 0 && --g_lctrl_hold_polls == 0)
        g_keys[29] = 0;
    g_batch_lctrl_down = g_batch_a = g_batch_c = false;
    sdl.SDL_PumpEvents();
    SDL_Event ev;
    int guard = 0;
    while (guard++ < 256 && sdl.SDL_PollEvent(&ev))
        handle_sdl_event(&ev);
}

/* Exposed to org_lwjgl_opengl_GLContext.c / extgl resolution. */
void *extgl_GetProcAddress(const char *name) {
    if (!name) return NULL;
    if (!g_sdl_loaded && !load_sdl()) return NULL;
    return (void *)sdl.SDL_GL_GetProcAddress(name);
}
bool extgl_Open(JNIEnv *env) { (void)env; return true; }
void extgl_Close(void) {}
/* NV_present_video / NV_video_capture X11/GLX-only helpers are not
 * available on Orbis; report no devices and reject the operations. */
jint extgl_EnumerateVideoDevicesNV(JNIEnv *env, jobject peer_info_handle,
                                   jobject devices, jint devices_position) {
    (void)env; (void)peer_info_handle; (void)devices; (void)devices_position;
    return 0;
}
jboolean extgl_BindVideoDeviceNV(JNIEnv *env, jobject peer_info_handle,
                                 jint video_slot, jlong video_device,
                                 jobject attrib_list, jint attrib_list_position) {
    (void)env; (void)peer_info_handle; (void)video_slot; (void)video_device;
    (void)attrib_list; (void)attrib_list_position;
    return JNI_FALSE;
}
jboolean extgl_QueryContextNV(JNIEnv *env, jobject peer_info_handle,
                              jobject context_handle, jint attrib,
                              jobject value, jint value_position) {
    (void)env; (void)peer_info_handle; (void)context_handle; (void)attrib;
    (void)value; (void)value_position;
    return JNI_FALSE;
}
jboolean extgl_BindVideoCaptureDeviceNV(JNIEnv *env, jobject peer_info_handle,
                                        jint video_slot, jlong device) {
    (void)env; (void)peer_info_handle; (void)video_slot; (void)device;
    return JNI_FALSE;
}
jint extgl_EnumerateVideoCaptureDevicesNV(JNIEnv *env, jobject peer_info_handle,
                                          jobject devices, jint devices_position) {
    (void)env; (void)peer_info_handle; (void)devices; (void)devices_position;
    return 0;
}
jboolean extgl_LockVideoCaptureDeviceNV(JNIEnv *env, jobject peer_info_handle,
                                        jlong device) {
    (void)env; (void)peer_info_handle; (void)device;
    return JNI_FALSE;
}
jboolean extgl_QueryVideoCaptureDeviceNV(JNIEnv *env, jobject peer_info_handle,
                                         jlong device, jint attribute,
                                         jobject value, jint value_position) {
    (void)env; (void)peer_info_handle; (void)device; (void)attribute;
    (void)value; (void)value_position;
    return JNI_FALSE;
}
jboolean extgl_ReleaseVideoCaptureDeviceNV(JNIEnv *env, jobject peer_info_handle,
                                           jlong device) {
    (void)env; (void)peer_info_handle; (void)device;
    return JNI_FALSE;
}

JNIEXPORT jboolean JNICALL Java_org_lwjgl_opengl_TesselBridge_init(JNIEnv *env, jclass c) {
    (void)env; (void)c;
    if (g_initialized) return JNI_TRUE;
    if (!load_sdl()) return JNI_FALSE;
    if (!sdl.SDL_Init(0)) {
        l2log("SDL_Init failed: %s", sdl.SDL_GetError ? sdl.SDL_GetError() : "?");
        return JNI_FALSE;
    }
    g_initialized = true;
    l2log("SDL3 bridge init");
    return JNI_TRUE;
}

JNIEXPORT jboolean JNICALL Java_org_lwjgl_opengl_TesselBridge_createWindow(
    JNIEnv *env, jclass c, jint width, jint height, jstring title, jboolean resizable) {
    (void)c;
    if (!g_initialized && Java_org_lwjgl_opengl_TesselBridge_init(env, c) != JNI_TRUE)
        return JNI_FALSE;
    if (g_window) {
        sdl.SDL_DestroyWindow(g_window);
        g_window = NULL;
    }
    const char *t = title ? (*env)->GetStringUTFChars(env, title, NULL) : "";
    SDL_WindowFlags flags = resizable ? SDL_WINDOW_RESIZABLE : 0;
    g_window = sdl.SDL_CreateWindow(t ? t : "Minecraft", (int)width, (int)height, flags);
    if (title && t) (*env)->ReleaseStringUTFChars(env, title, t);
    if (!g_window) {
        l2log("CreateWindow failed: %s", sdl.SDL_GetError ? sdl.SDL_GetError() : "?");
        return JNI_FALSE;
    }
    if (sdl.SDL_ShowWindow) sdl.SDL_ShowWindow(g_window);
    g_mouse_x = 960;
    g_mouse_y = 540;
    g_acc_dx = g_acc_dy = g_acc_wheel = 0;
    memset(g_keys, 0, sizeof(g_keys));
    memset(g_buttons, 0, sizeof(g_buttons));
    g_lctrl_hold_polls = 0;
    g_batch_lctrl_down = g_batch_a = g_batch_c = false;
    g_close_requested = false;
    g_resized = false;
    g_grabbed = false;
    l2log("window created %dx%d", (int)width, (int)height);
    return JNI_TRUE;
}

JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_destroyWindow(JNIEnv *env, jclass c) {
    (void)env; (void)c;
    if (g_glctx && sdl.SDL_GL_DestroyContext) {
        sdl.SDL_GL_DestroyContext(g_glctx);
        g_glctx = NULL;
    }
    if (g_window && sdl.SDL_DestroyWindow) {
        sdl.SDL_DestroyWindow(g_window);
        g_window = NULL;
    }
    g_context_current = false;
    l2log("window destroyed");
}

JNIEXPORT jboolean JNICALL Java_org_lwjgl_opengl_TesselBridge_createContext(JNIEnv *env, jclass c) {
    (void)env; (void)c;
    if (!g_window) return JNI_FALSE;
    if (g_glctx) return JNI_TRUE;
    if (sdl.SDL_GL_SetAttribute) {
        sdl.SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
        sdl.SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
        sdl.SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, 0);
        sdl.SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        sdl.SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
        sdl.SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    }
    if (sdl.SDL_GL_LoadLibrary && !sdl.SDL_GL_LoadLibrary(NULL)) {
        l2log("SDL_GL_LoadLibrary failed: %s", sdl.SDL_GetError ? sdl.SDL_GetError() : "?");
    }
    g_glctx = sdl.SDL_GL_CreateContext(g_window);
    if (!g_glctx) {
        l2log("SDL_GL_CreateContext failed: %s", sdl.SDL_GetError ? sdl.SDL_GetError() : "?");
        return JNI_FALSE;
    }
    l2log("GL context created");
    return JNI_TRUE;
}

JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_destroyContext(JNIEnv *env, jclass c) {
    (void)env; (void)c;
    l2log("destroyContext enter ctx=%p", g_glctx);
    if (g_glctx && sdl.SDL_GL_DestroyContext)
        sdl.SDL_GL_DestroyContext(g_glctx);
    g_glctx = NULL;
    g_context_current = false;
    l2log("context destroyed");
}

JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_makeCurrent(
    JNIEnv *env, jclass c, jboolean current) {
    (void)env; (void)c;
    if (!g_sdl_loaded || !g_window || !g_glctx) return;
    g_context_current = current ? true : false;
    l2log("makeCurrent %d", g_context_current ? 1 : 0);
    sdl.SDL_GL_MakeCurrent(g_window, g_context_current ? g_glctx : NULL);
}

JNIEXPORT jboolean JNICALL Java_org_lwjgl_opengl_TesselBridge_isContextCurrent(JNIEnv *env, jclass c) {
    (void)env; (void)c;
    return g_context_current ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_swapBuffers(JNIEnv *env, jclass c) {
    (void)env; (void)c;
    if (g_window && sdl.SDL_GL_SwapWindow) sdl.SDL_GL_SwapWindow(g_window);
}

JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_setSwapInterval(
    JNIEnv *env, jclass c, jint interval) {
    (void)env; (void)c;
    if (sdl.SDL_GL_SetSwapInterval) sdl.SDL_GL_SetSwapInterval((int)interval);
}

JNIEXPORT jlong JNICALL Java_org_lwjgl_opengl_TesselBridge_getProcAddress(
    JNIEnv *env, jclass c, jstring name) {
    (void)c;
    if (!name) return 0;
    if (!g_sdl_loaded && !load_sdl()) return 0;
    const char *s = (*env)->GetStringUTFChars(env, name, NULL);
    void *p = s ? (void *)sdl.SDL_GL_GetProcAddress(s) : NULL;
    if (s) (*env)->ReleaseStringUTFChars(env, name, s);
    return (jlong)(intptr_t)p;
}

JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_pumpEvents(JNIEnv *env, jclass c) {
    (void)env; (void)c;
    pump_events();
}

JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_getKeyboardState(
    JNIEnv *env, jclass c, jbyteArray out) {
    (void)c;
    if (!out) return;
    jbyte buf[256];
    memcpy(buf, g_keys, 256);
    (*env)->SetByteArrayRegion(env, out, 0, 256, buf);
}

JNIEXPORT jint JNICALL Java_org_lwjgl_opengl_TesselBridge_getKeyboardEvents(
    JNIEnv *env, jclass c, jbyteArray out, jint max_bytes) {
    (void)c;
    if (!out || max_bytes < KEY_EV_SIZE) return 0;
    jsize out_len = (*env)->GetArrayLength(env, out);
    int limit = max_bytes < (int)out_len ? (int)max_bytes : (int)out_len;
    int max_events = limit / KEY_EV_SIZE;
    if (max_events > kq_count) max_events = kq_count;
    unsigned char *tmp = (unsigned char *)malloc((size_t)max_events * KEY_EV_SIZE);
    if (!tmp) return 0;
    for (int i = 0; i < max_events; i++) {
        KeyEv *e = &kq[(kq_head + i) % KEY_Q_CAP];
        unsigned char *p = tmp + i * KEY_EV_SIZE;
        int32_t key = e->key;
        int32_t ch = e->ch;
        uint8_t st = e->state, rp = e->repeat;
        put_be32(p + 0, (uint32_t)key);
        p[4] = st;
        put_be32(p + 5, (uint32_t)ch);
        put_be64(p + 9, (uint64_t)e->nanos);
        p[17] = rp;
    }
    if (max_events > 0) {
        (*env)->SetByteArrayRegion(env, out, 0, max_events * KEY_EV_SIZE, (const jbyte *)tmp);
        kq_head = (kq_head + max_events) % KEY_Q_CAP;
        kq_count -= max_events;
    }
    free(tmp);
    return max_events * KEY_EV_SIZE;
}

JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_getMouseState(
    JNIEnv *env, jclass c, jboolean grabbed, jintArray coords, jbyteArray buttons) {
    (void)c;
    int x, y;
    if (grabbed) {
        x = g_acc_dx;
        y = g_acc_dy;
        g_acc_dx = g_acc_dy = 0;
    } else {
        x = g_mouse_x;
        y = 1079 - g_mouse_y;
    }
    int cvals[3] = {x, y, g_acc_wheel};
    g_acc_wheel = 0;
    if (coords) {
        jint jvals[3] = {cvals[0], cvals[1], cvals[2]};
        (*env)->SetIntArrayRegion(env, coords, 0, 3, jvals);
    }
    if (buttons) {
        jbyte b[16];
        memcpy(b, g_buttons, sizeof(b));
        (*env)->SetByteArrayRegion(env, buttons, 0, 16, b);
    }
}

JNIEXPORT jint JNICALL Java_org_lwjgl_opengl_TesselBridge_getMouseEvents(
    JNIEnv *env, jclass c, jbyteArray out, jint max_bytes) {
    (void)c;
    if (!out || max_bytes < MOUSE_EV_SIZE) return 0;
    jsize out_len = (*env)->GetArrayLength(env, out);
    int limit = max_bytes < (int)out_len ? (int)max_bytes : (int)out_len;
    int max_events = limit / MOUSE_EV_SIZE;
    if (max_events > mq_count) max_events = mq_count;
    unsigned char *tmp = (unsigned char *)malloc((size_t)max_events * MOUSE_EV_SIZE);
    if (!tmp) return 0;
    for (int i = 0; i < max_events; i++) {
        MouseEv *e = &mq[(mq_head + i) % MOUSE_Q_CAP];
        unsigned char *p = tmp + i * MOUSE_EV_SIZE;
        p[0] = (unsigned char)e->button;
        p[1] = e->state;
        put_be32(p + 2, (uint32_t)e->dx);
        put_be32(p + 6, (uint32_t)e->dy);
        put_be32(p + 10, (uint32_t)e->wheel);
        put_be64(p + 14, (uint64_t)e->nanos);
    }
    if (max_events > 0) {
        (*env)->SetByteArrayRegion(env, out, 0, max_events * MOUSE_EV_SIZE, (const jbyte *)tmp);
        mq_head = (mq_head + max_events) % MOUSE_Q_CAP;
        mq_count -= max_events;
    }
    free(tmp);
    return max_events * MOUSE_EV_SIZE;
}

JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_setGrabbed(
    JNIEnv *env, jclass c, jboolean grabbed) {
    (void)env; (void)c;
    g_grabbed = grabbed ? true : false;
    g_acc_dx = g_acc_dy = g_acc_wheel = 0;
    if (!g_sdl_loaded || !g_window) return;
    sdl.SDL_SetWindowRelativeMouseMode(g_window, g_grabbed);
    if (g_grabbed) {
        g_mouse_x = 960;
        g_mouse_y = 540;
        if (sdl.SDL_WarpMouseInWindow) sdl.SDL_WarpMouseInWindow(g_window, 960.0f, 540.0f);
    }
    l2log("setGrabbed %d", g_grabbed ? 1 : 0);
}

JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_warpCursor(
    JNIEnv *env, jclass c, jint x, jint sdl_y) {
    (void)env; (void)c;
    g_mouse_x = x;
    g_mouse_y = sdl_y;
    if (sdl.SDL_WarpMouseInWindow && g_window)
        sdl.SDL_WarpMouseInWindow(g_window, (float)x, (float)sdl_y);
}

JNIEXPORT jboolean JNICALL Java_org_lwjgl_opengl_TesselBridge_isCloseRequested(JNIEnv *env, jclass c) {
    (void)env; (void)c; return g_close_requested ? JNI_TRUE : JNI_FALSE;
}
JNIEXPORT jboolean JNICALL Java_org_lwjgl_opengl_TesselBridge_isVisible(JNIEnv *env, jclass c) {
    (void)env; (void)c; return (g_window != NULL) ? JNI_TRUE : JNI_FALSE;
}
JNIEXPORT jboolean JNICALL Java_org_lwjgl_opengl_TesselBridge_isActive(JNIEnv *env, jclass c) {
    (void)env; (void)c; return JNI_TRUE;
}
JNIEXPORT jboolean JNICALL Java_org_lwjgl_opengl_TesselBridge_wasResized(JNIEnv *env, jclass c) {
    (void)env; (void)c; return g_resized ? JNI_TRUE : JNI_FALSE;
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_clearResized(JNIEnv *env, jclass c) {
    (void)env; (void)c; g_resized = false;
}
JNIEXPORT jint JNICALL Java_org_lwjgl_opengl_TesselBridge_getWidth(JNIEnv *env, jclass c) {
    (void)env; (void)c; return 1920;
}
JNIEXPORT jint JNICALL Java_org_lwjgl_opengl_TesselBridge_getHeight(JNIEnv *env, jclass c) {
    (void)env; (void)c; return 1080;
}
JNIEXPORT jint JNICALL Java_org_lwjgl_opengl_TesselBridge_getX(JNIEnv *env, jclass c) {
    (void)env; (void)c; return 0;
}
JNIEXPORT jint JNICALL Java_org_lwjgl_opengl_TesselBridge_getY(JNIEnv *env, jclass c) {
    (void)env; (void)c; return 0;
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_setTitle(
    JNIEnv *env, jclass c, jstring title) {
    (void)c;
    if (!title || !g_window || !sdl.SDL_SetWindowTitle) return;
    const char *s = (*env)->GetStringUTFChars(env, title, NULL);
    if (s) {
        sdl.SDL_SetWindowTitle(g_window, s);
        (*env)->ReleaseStringUTFChars(env, title, s);
    }
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_setResizable(
    JNIEnv *env, jclass c, jboolean resizable) { (void)env; (void)c; (void)resizable; }
JNIEXPORT jint JNICALL Java_org_lwjgl_opengl_TesselBridge_getButtonCount(JNIEnv *env, jclass c) {
    (void)env; (void)c; return g_button_count;
}

JNIEXPORT jstring JNICALL Java_org_lwjgl_opengl_TesselBridge_getClipboard(JNIEnv *env, jclass c) {
    (void)c;
    if (!g_sdl_loaded && !load_sdl()) return NULL;
    if (!sdl.SDL_GetClipboardText) return NULL;
    char *s = sdl.SDL_GetClipboardText();
    if (!s) return NULL;
    jstring out = (*env)->NewStringUTF(env, s);
    if (sdl.SDL_free) sdl.SDL_free(s);
    return out;
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_setClipboard(
    JNIEnv *env, jclass c, jstring text) {
    (void)c;
    if (!g_sdl_loaded && !load_sdl()) return;
    if (!text || !sdl.SDL_SetClipboardText) return;
    const char *s = (*env)->GetStringUTFChars(env, text, NULL);
    if (s) {
        sdl.SDL_SetClipboardText(s);
        (*env)->ReleaseStringUTFChars(env, text, s);
    }
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_startTextInput(JNIEnv *env, jclass c) {
    (void)env; (void)c;
    if (g_window && sdl.SDL_StartTextInput) sdl.SDL_StartTextInput(g_window);
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_TesselBridge_stopTextInput(JNIEnv *env, jclass c) {
    (void)env; (void)c;
    if (g_window && sdl.SDL_StopTextInput) sdl.SDL_StopTextInput(g_window);
}

JNIEXPORT jint JNICALL Java_org_lwjgl_DefaultSysImplementation_getJNIVersion(
    JNIEnv *env, jobject self) {
    (void)env; (void)self;
    return 19;
}
