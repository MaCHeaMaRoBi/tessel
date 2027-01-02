/* GLFW 3.3 C ABI shim for legacy Minecraft (LWJGL 3.2.2) on PS4/Orbis.
 *
 * Old Minecraft versions use GLFW (through LWJGL 3.2.2's dyncall bindings)
 * instead of SDL3.  Implement the needed GLFW entry points on top of the
 * existing libSDL3.so shim (window, EGL GL context, PS4 pad -> mouse/keyboard
 * bridge, IME).  libSDL3.so is loaded on first use so the modern 26.x path is
 * untouched.
 */
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

typedef int32_t VkResult;
typedef struct VkAllocationCallbacks VkAllocationCallbacks;

#include <orbis/libkernel.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tessel_diag.h"
#include "launch_env.h"
#include "display_modes.h"
#include "pad_state.h"

/* The GLFW 3.4.1 IME/preedit ABI lives on top of the extended 3.4 API
 * surface.  Keep it opt-in so the legacy 3.2.2 and 3.4.0 builds are
 * unchanged. */
#if defined(TESSEL_GLFW_341) && !defined(TESSEL_GLFW_EXTENDED)
#define TESSEL_GLFW_EXTENDED
#endif

#define GLFW_LOG_PATH "/data/tessel/glfw.log"
#define SDL3_PATH "/data/tessel/natives/libSDL3.so"
/* SDL key events from the USB HID keyboard carry this source id; their text is
 * delivered through SDL_EVENT_TEXT_INPUT, so do not synth a second char here. */
#define TESSEL_USB_KEY_SRC 2

static void flog(const char *fmt, ...) {
    if (!tessel_diag_verbose_enabled()) return;
    char body[384];
    va_list ap;
    va_start(ap, fmt);
    int bn = vsnprintf(body, sizeof body, fmt, ap);
    va_end(ap);
    if (bn <= 0) return;
    if (bn >= (int)sizeof body) bn = (int)sizeof body - 1;
    char b[448];
    int n = snprintf(b, sizeof b, "[glfw %llu] %s",
                     (unsigned long long)(sceKernelGetProcessTime() / 1000ULL), body);
    if (n <= 0) return;
    if (n >= (int)sizeof b) n = (int)sizeof b - 1;
    sceKernelDebugOutText(0, b);
    int fd = sceKernelOpen(GLFW_LOG_PATH, 0x1 | 0x8 | 0x200, 0644);
    if (fd >= 0) {
        sceKernelWrite(fd, b, (size_t)n);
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
    __typeof__(&SDL_HideWindow) SDL_HideWindow;
    __typeof__(&SDL_SetWindowTitle) SDL_SetWindowTitle;
    __typeof__(&SDL_SetWindowIcon) SDL_SetWindowIcon;
    __typeof__(&SDL_SetWindowPosition) SDL_SetWindowPosition;
    __typeof__(&SDL_SetWindowSize) SDL_SetWindowSize;
    __typeof__(&SDL_SetWindowMinimumSize) SDL_SetWindowMinimumSize;
    __typeof__(&SDL_SetWindowMaximumSize) SDL_SetWindowMaximumSize;
    __typeof__(&SDL_SetWindowBordered) SDL_SetWindowBordered;
    __typeof__(&SDL_SetWindowFullscreen) SDL_SetWindowFullscreen;
    __typeof__(&SDL_SetWindowFullscreenMode) SDL_SetWindowFullscreenMode;
    __typeof__(&SDL_RestoreWindow) SDL_RestoreWindow;
    __typeof__(&SDL_MaximizeWindow) SDL_MaximizeWindow;
    __typeof__(&SDL_SetWindowMouseGrab) SDL_SetWindowMouseGrab;
    __typeof__(&SDL_ShowCursor) SDL_ShowCursor;
    __typeof__(&SDL_HideCursor) SDL_HideCursor;
    __typeof__(&SDL_SetCursor) SDL_SetCursor;
    __typeof__(&SDL_CreateSystemCursor) SDL_CreateSystemCursor;
    __typeof__(&SDL_DestroyCursor) SDL_DestroyCursor;
    __typeof__(&SDL_SetWindowRelativeMouseMode) SDL_SetWindowRelativeMouseMode;
    __typeof__(&SDL_WarpMouseInWindow) SDL_WarpMouseInWindow;
    __typeof__(&SDL_GetWindowSize) SDL_GetWindowSize;
    __typeof__(&SDL_GetWindowSizeInPixels) SDL_GetWindowSizeInPixels;
    __typeof__(&SDL_GetWindowPosition) SDL_GetWindowPosition;
    __typeof__(&SDL_GetWindowFlags) SDL_GetWindowFlags;
    __typeof__(&SDL_GL_SetAttribute) SDL_GL_SetAttribute;
    __typeof__(&SDL_GL_GetAttribute) SDL_GL_GetAttribute;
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
    __typeof__(&SDL_GetModState) SDL_GetModState;
    __typeof__(&SDL_GetMouseState) SDL_GetMouseState;
    __typeof__(&SDL_GetKeyName) SDL_GetKeyName;
    __typeof__(&SDL_StartTextInput) SDL_StartTextInput;
    __typeof__(&SDL_StopTextInput) SDL_StopTextInput;
    __typeof__(&SDL_SetClipboardText) SDL_SetClipboardText;
    __typeof__(&SDL_GetClipboardText) SDL_GetClipboardText;
    __typeof__(&SDL_free) SDL_free;
    __typeof__(&SDL_CreateSurfaceFrom) SDL_CreateSurfaceFrom;
    __typeof__(&SDL_DestroySurface) SDL_DestroySurface;
    __typeof__(&SDL_Vulkan_LoadLibrary) SDL_Vulkan_LoadLibrary;
    __typeof__(&SDL_Vulkan_UnloadLibrary) SDL_Vulkan_UnloadLibrary;
    __typeof__(&SDL_Vulkan_GetVkGetInstanceProcAddr) SDL_Vulkan_GetVkGetInstanceProcAddr;
    __typeof__(&SDL_Vulkan_GetInstanceExtensions) SDL_Vulkan_GetInstanceExtensions;
    __typeof__(&SDL_Vulkan_GetPresentationSupport) SDL_Vulkan_GetPresentationSupport;
    __typeof__(&SDL_Vulkan_CreateSurface) SDL_Vulkan_CreateSurface;
    __typeof__(&tessel_sdl_pad_state) tessel_sdl_pad_state;
};

static struct SdlProcs sdl;
static bool g_sdl_loaded;
static int32_t g_sdl_mod = -1;

static bool native_pad_enabled(void);
static bool legacy4j_fullscreen_fix_enabled(void);
static void native_pad_poll_connection(void);

#define LOAD_SDL(name) do { \
    void *_p = NULL; \
    if (sceKernelDlsym(g_sdl_mod, #name, &_p) != 0 || !_p) { \
        flog("[glfw] missing SDL symbol %s\n", #name); \
        return false; \
    } \
    memcpy(&sdl.name, &_p, sizeof(_p)); \
} while (0)

static bool load_sdl(void) {
    if (g_sdl_loaded) return true;
    g_sdl_mod = (int32_t)sceKernelLoadStartModule(SDL3_PATH, 0, NULL, 0, NULL, NULL);
    if (g_sdl_mod < 0) {
        flog("[glfw] load %s failed 0x%08x\n", SDL3_PATH, (unsigned)g_sdl_mod);
        return false;
    }
    /* libSDL3 is a C++-linked PRX (Mesa/RADV/ACO) with .init_array
     * constructors (notably aco::instr_info's opcode tables). Loading it
     * directly with sceKernelLoadStartModule bypasses lwjgl_glue's dlopen
     * contract, so run the module initializers ourselves before any call. */
    {
        void *initp = NULL;
        if (sceKernelDlsym(g_sdl_mod, "orbis_run_initializers", &initp) == 0 && initp) {
            int (*init_fn)(void) = NULL;
            memcpy(&init_fn, &initp, sizeof(initp));
            int rc = init_fn();
            flog("[glfw] libSDL3 initializers ran rc=%d\n", rc);
        } else {
            flog("[glfw] libSDL3 orbis_run_initializers missing\n");
        }
    }
    LOAD_SDL(SDL_Init);
    LOAD_SDL(SDL_Quit);
    LOAD_SDL(SDL_GetTicksNS);
    LOAD_SDL(SDL_GetError);
    LOAD_SDL(SDL_CreateWindow);
    LOAD_SDL(SDL_DestroyWindow);
    LOAD_SDL(SDL_ShowWindow);
    LOAD_SDL(SDL_HideWindow);
    LOAD_SDL(SDL_SetWindowTitle);
    LOAD_SDL(SDL_SetWindowIcon);
    LOAD_SDL(SDL_SetWindowPosition);
    LOAD_SDL(SDL_SetWindowSize);
    LOAD_SDL(SDL_SetWindowMinimumSize);
    LOAD_SDL(SDL_SetWindowMaximumSize);
    LOAD_SDL(SDL_SetWindowBordered);
    LOAD_SDL(SDL_SetWindowFullscreen);
    LOAD_SDL(SDL_SetWindowFullscreenMode);
    LOAD_SDL(SDL_RestoreWindow);
    LOAD_SDL(SDL_MaximizeWindow);
    LOAD_SDL(SDL_SetWindowMouseGrab);
    LOAD_SDL(SDL_ShowCursor);
    LOAD_SDL(SDL_HideCursor);
    LOAD_SDL(SDL_SetCursor);
    LOAD_SDL(SDL_CreateSystemCursor);
    LOAD_SDL(SDL_DestroyCursor);
    LOAD_SDL(SDL_SetWindowRelativeMouseMode);
    LOAD_SDL(SDL_WarpMouseInWindow);
    LOAD_SDL(SDL_GetWindowSize);
    LOAD_SDL(SDL_GetWindowSizeInPixels);
    LOAD_SDL(SDL_GetWindowPosition);
    LOAD_SDL(SDL_GetWindowFlags);
    LOAD_SDL(SDL_GL_SetAttribute);
    LOAD_SDL(SDL_GL_GetAttribute);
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
    LOAD_SDL(SDL_GetModState);
    LOAD_SDL(SDL_GetMouseState);
    LOAD_SDL(SDL_GetKeyName);
    LOAD_SDL(SDL_StartTextInput);
    LOAD_SDL(SDL_StopTextInput);
    LOAD_SDL(SDL_SetClipboardText);
    LOAD_SDL(SDL_GetClipboardText);
    LOAD_SDL(SDL_free);
    LOAD_SDL(SDL_CreateSurfaceFrom);
    LOAD_SDL(SDL_DestroySurface);
    LOAD_SDL(SDL_Vulkan_LoadLibrary);
    LOAD_SDL(SDL_Vulkan_UnloadLibrary);
    LOAD_SDL(SDL_Vulkan_GetVkGetInstanceProcAddr);
    LOAD_SDL(SDL_Vulkan_GetInstanceExtensions);
    LOAD_SDL(SDL_Vulkan_GetPresentationSupport);
    LOAD_SDL(SDL_Vulkan_CreateSurface);
    {
        void *pump = NULL;
        if (sceKernelDlsym(g_sdl_mod, "tessel_sdl_poll_pump", &pump) == 0 && pump) {
            void (*set_pump)(int) = NULL;
            memcpy(&set_pump, &pump, sizeof(pump));
            set_pump(0);
            flog("[glfw] SDL poll auto-pump disabled\n");
        }
    }
    {
        void *pad = NULL;
        if (sceKernelDlsym(g_sdl_mod, "tessel_sdl_pad_state", &pad) == 0 && pad)
            memcpy(&sdl.tessel_sdl_pad_state, &pad, sizeof(pad));
        else
            flog("[glfw] missing tessel_sdl_pad_state\n");
    }
    g_sdl_loaded = true;
    flog("[glfw] libSDL3 bridge ready mod=0x%08x\n", (unsigned)g_sdl_mod);
    return true;
}
#undef LOAD_SDL

/* ---- error callback ---- */
static GLFWerrorfun g_error_cb;
static int g_last_error;
static char g_last_error_desc[256];

static void set_error(int code, const char *desc) {
    g_last_error = code;
    snprintf(g_last_error_desc, sizeof g_last_error_desc, "%s", desc ? desc : "");
    if (g_error_cb) g_error_cb(code, g_last_error_desc);
}

/* ---- constants not in glfw3.h defaults ---- */
#ifndef GLFW_ANY_POSITION
#define GLFW_ANY_POSITION 0x80000000
#endif
#ifndef GLFW_ANY_RELEASE_BEHAVIOR
#define GLFW_ANY_RELEASE_BEHAVIOR 0
#endif
#ifndef VK_ERROR_INITIALIZATION_FAILED
#define VK_ERROR_INITIALIZATION_FAILED (-3)
#endif

#ifdef TESSEL_GLFW_341
/* LWJGL 3.4.1 / GLFW 3.4.1 IME and preedit ABI additions.  The host GLFW
 * header does not declare these, so keep the minimal owned ABI here. */
#ifndef GLFW_IME
#define GLFW_IME 0x33007
#endif
#ifndef GLFW_MANAGE_PREEDIT_CANDIDATE
#define GLFW_MANAGE_PREEDIT_CANDIDATE 0x50004
#endif

typedef void (*GLFWpreeditfun)(GLFWwindow*, int preedit_count,
                               unsigned int* preedit_string, int block_count,
                               int* block_sizes, int focused_block, int caret);
typedef void (*GLFWimestatusfun)(GLFWwindow*);
typedef void (*GLFWpreeditcandidatefun)(GLFWwindow*, int candidates_count,
                                        int selected_index, int page_start,
                                        int page_size);

GLFWpreeditfun glfwSetPreeditCallback(GLFWwindow* window, GLFWpreeditfun cbfun);
GLFWimestatusfun glfwSetIMEStatusCallback(GLFWwindow* window, GLFWimestatusfun cbfun);
GLFWpreeditcandidatefun glfwSetPreeditCandidateCallback(GLFWwindow* window,
                                                        GLFWpreeditcandidatefun cbfun);
void glfwGetPreeditCursorRectangle(GLFWwindow* window, int* x, int* y, int* w, int* h);
void glfwSetPreeditCursorRectangle(GLFWwindow* window, int x, int y, int w, int h);
void glfwResetPreeditText(GLFWwindow* window);
unsigned int* glfwGetPreeditCandidate(GLFWwindow* window, int index, int* textCount);
#endif

/* ---- key/button mapping ---- */
static int sdl_scancode_to_key(SDL_Scancode sc) {
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z)
        return GLFW_KEY_A + (sc - SDL_SCANCODE_A);
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9)
        return GLFW_KEY_1 + (sc - SDL_SCANCODE_1);
    switch (sc) {
        case SDL_SCANCODE_0: return GLFW_KEY_0;
        case SDL_SCANCODE_RETURN: return GLFW_KEY_ENTER;
        case SDL_SCANCODE_ESCAPE: return GLFW_KEY_ESCAPE;
        case SDL_SCANCODE_BACKSPACE: return GLFW_KEY_BACKSPACE;
        case SDL_SCANCODE_TAB: return GLFW_KEY_TAB;
        case SDL_SCANCODE_SPACE: return GLFW_KEY_SPACE;
        case SDL_SCANCODE_MINUS: return GLFW_KEY_MINUS;
        case SDL_SCANCODE_EQUALS: return GLFW_KEY_EQUAL;
        case SDL_SCANCODE_LEFTBRACKET: return GLFW_KEY_LEFT_BRACKET;
        case SDL_SCANCODE_RIGHTBRACKET: return GLFW_KEY_RIGHT_BRACKET;
        case SDL_SCANCODE_BACKSLASH: return GLFW_KEY_BACKSLASH;
        case SDL_SCANCODE_SEMICOLON: return GLFW_KEY_SEMICOLON;
        case SDL_SCANCODE_APOSTROPHE: return GLFW_KEY_APOSTROPHE;
        case SDL_SCANCODE_GRAVE: return GLFW_KEY_GRAVE_ACCENT;
        case SDL_SCANCODE_COMMA: return GLFW_KEY_COMMA;
        case SDL_SCANCODE_PERIOD: return GLFW_KEY_PERIOD;
        case SDL_SCANCODE_SLASH: return GLFW_KEY_SLASH;
        case SDL_SCANCODE_DELETE: return GLFW_KEY_DELETE;
        case SDL_SCANCODE_INSERT: return GLFW_KEY_INSERT;
        case SDL_SCANCODE_RIGHT: return GLFW_KEY_RIGHT;
        case SDL_SCANCODE_LEFT: return GLFW_KEY_LEFT;
        case SDL_SCANCODE_DOWN: return GLFW_KEY_DOWN;
        case SDL_SCANCODE_UP: return GLFW_KEY_UP;
        case SDL_SCANCODE_PAGEUP: return GLFW_KEY_PAGE_UP;
        case SDL_SCANCODE_PAGEDOWN: return GLFW_KEY_PAGE_DOWN;
        case SDL_SCANCODE_HOME: return GLFW_KEY_HOME;
        case SDL_SCANCODE_END: return GLFW_KEY_END;
        case SDL_SCANCODE_CAPSLOCK: return GLFW_KEY_CAPS_LOCK;
        case SDL_SCANCODE_SCROLLLOCK: return GLFW_KEY_SCROLL_LOCK;
        case SDL_SCANCODE_NUMLOCKCLEAR: return GLFW_KEY_NUM_LOCK;
        case SDL_SCANCODE_PRINTSCREEN: return GLFW_KEY_PRINT_SCREEN;
        case SDL_SCANCODE_PAUSE: return GLFW_KEY_PAUSE;
        case SDL_SCANCODE_LSHIFT: return GLFW_KEY_LEFT_SHIFT;
        case SDL_SCANCODE_RSHIFT: return GLFW_KEY_RIGHT_SHIFT;
        case SDL_SCANCODE_LCTRL: return GLFW_KEY_LEFT_CONTROL;
        case SDL_SCANCODE_RCTRL: return GLFW_KEY_RIGHT_CONTROL;
        case SDL_SCANCODE_LALT: return GLFW_KEY_LEFT_ALT;
        case SDL_SCANCODE_RALT: return GLFW_KEY_RIGHT_ALT;
        case SDL_SCANCODE_LGUI: return GLFW_KEY_LEFT_SUPER;
        case SDL_SCANCODE_RGUI: return GLFW_KEY_RIGHT_SUPER;
        case SDL_SCANCODE_MENU: return GLFW_KEY_MENU;
        case SDL_SCANCODE_F1: return GLFW_KEY_F1;
        case SDL_SCANCODE_F2: return GLFW_KEY_F2;
        case SDL_SCANCODE_F3: return GLFW_KEY_F3;
        case SDL_SCANCODE_F4: return GLFW_KEY_F4;
        case SDL_SCANCODE_F5: return GLFW_KEY_F5;
        case SDL_SCANCODE_F6: return GLFW_KEY_F6;
        case SDL_SCANCODE_F7: return GLFW_KEY_F7;
        case SDL_SCANCODE_F8: return GLFW_KEY_F8;
        case SDL_SCANCODE_F9: return GLFW_KEY_F9;
        case SDL_SCANCODE_F10: return GLFW_KEY_F10;
        case SDL_SCANCODE_F11: return GLFW_KEY_F11;
        case SDL_SCANCODE_F12: return GLFW_KEY_F12;
        case SDL_SCANCODE_F13: return GLFW_KEY_F13;
        case SDL_SCANCODE_F14: return GLFW_KEY_F14;
        case SDL_SCANCODE_F15: return GLFW_KEY_F15;
        case SDL_SCANCODE_F16: return GLFW_KEY_F16;
        case SDL_SCANCODE_F17: return GLFW_KEY_F17;
        case SDL_SCANCODE_F18: return GLFW_KEY_F18;
        case SDL_SCANCODE_F19: return GLFW_KEY_F19;
        case SDL_SCANCODE_F20: return GLFW_KEY_F20;
        case SDL_SCANCODE_F21: return GLFW_KEY_F21;
        case SDL_SCANCODE_F22: return GLFW_KEY_F22;
        case SDL_SCANCODE_F23: return GLFW_KEY_F23;
        case SDL_SCANCODE_F24: return GLFW_KEY_F24;
        case SDL_SCANCODE_KP_0: return GLFW_KEY_KP_0;
        case SDL_SCANCODE_KP_1: return GLFW_KEY_KP_1;
        case SDL_SCANCODE_KP_2: return GLFW_KEY_KP_2;
        case SDL_SCANCODE_KP_3: return GLFW_KEY_KP_3;
        case SDL_SCANCODE_KP_4: return GLFW_KEY_KP_4;
        case SDL_SCANCODE_KP_5: return GLFW_KEY_KP_5;
        case SDL_SCANCODE_KP_6: return GLFW_KEY_KP_6;
        case SDL_SCANCODE_KP_7: return GLFW_KEY_KP_7;
        case SDL_SCANCODE_KP_8: return GLFW_KEY_KP_8;
        case SDL_SCANCODE_KP_9: return GLFW_KEY_KP_9;
        case SDL_SCANCODE_KP_PERIOD: return GLFW_KEY_KP_DECIMAL;
        case SDL_SCANCODE_KP_DIVIDE: return GLFW_KEY_KP_DIVIDE;
        case SDL_SCANCODE_KP_MULTIPLY: return GLFW_KEY_KP_MULTIPLY;
        case SDL_SCANCODE_KP_MINUS: return GLFW_KEY_KP_SUBTRACT;
        case SDL_SCANCODE_KP_PLUS: return GLFW_KEY_KP_ADD;
        case SDL_SCANCODE_KP_ENTER: return GLFW_KEY_KP_ENTER;
        case SDL_SCANCODE_KP_EQUALS: return GLFW_KEY_KP_EQUAL;
        default: return GLFW_KEY_UNKNOWN;
    }
}

static SDL_Scancode glfw_key_to_scancode(int key) {
    if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z)
        return (SDL_Scancode)(SDL_SCANCODE_A + (key - GLFW_KEY_A));
    if (key >= GLFW_KEY_1 && key <= GLFW_KEY_9)
        return (SDL_Scancode)(SDL_SCANCODE_1 + (key - GLFW_KEY_1));
    if (key >= GLFW_KEY_F1 && key <= GLFW_KEY_F24)
        return (SDL_Scancode)(SDL_SCANCODE_F1 + (key - GLFW_KEY_F1));
    if (key >= GLFW_KEY_KP_0 && key <= GLFW_KEY_KP_9)
        return (SDL_Scancode)(SDL_SCANCODE_KP_0 + (key - GLFW_KEY_KP_0));
    switch (key) {
        case GLFW_KEY_0: return SDL_SCANCODE_0;
        case GLFW_KEY_ENTER: return SDL_SCANCODE_RETURN;
        case GLFW_KEY_ESCAPE: return SDL_SCANCODE_ESCAPE;
        case GLFW_KEY_BACKSPACE: return SDL_SCANCODE_BACKSPACE;
        case GLFW_KEY_TAB: return SDL_SCANCODE_TAB;
        case GLFW_KEY_SPACE: return SDL_SCANCODE_SPACE;
        case GLFW_KEY_MINUS: return SDL_SCANCODE_MINUS;
        case GLFW_KEY_EQUAL: return SDL_SCANCODE_EQUALS;
        case GLFW_KEY_LEFT_BRACKET: return SDL_SCANCODE_LEFTBRACKET;
        case GLFW_KEY_RIGHT_BRACKET: return SDL_SCANCODE_RIGHTBRACKET;
        case GLFW_KEY_BACKSLASH: return SDL_SCANCODE_BACKSLASH;
        case GLFW_KEY_SEMICOLON: return SDL_SCANCODE_SEMICOLON;
        case GLFW_KEY_APOSTROPHE: return SDL_SCANCODE_APOSTROPHE;
        case GLFW_KEY_GRAVE_ACCENT: return SDL_SCANCODE_GRAVE;
        case GLFW_KEY_COMMA: return SDL_SCANCODE_COMMA;
        case GLFW_KEY_PERIOD: return SDL_SCANCODE_PERIOD;
        case GLFW_KEY_SLASH: return SDL_SCANCODE_SLASH;
        case GLFW_KEY_DELETE: return SDL_SCANCODE_DELETE;
        case GLFW_KEY_INSERT: return SDL_SCANCODE_INSERT;
        case GLFW_KEY_RIGHT: return SDL_SCANCODE_RIGHT;
        case GLFW_KEY_LEFT: return SDL_SCANCODE_LEFT;
        case GLFW_KEY_DOWN: return SDL_SCANCODE_DOWN;
        case GLFW_KEY_UP: return SDL_SCANCODE_UP;
        case GLFW_KEY_PAGE_UP: return SDL_SCANCODE_PAGEUP;
        case GLFW_KEY_PAGE_DOWN: return SDL_SCANCODE_PAGEDOWN;
        case GLFW_KEY_HOME: return SDL_SCANCODE_HOME;
        case GLFW_KEY_END: return SDL_SCANCODE_END;
        case GLFW_KEY_LEFT_SHIFT: return SDL_SCANCODE_LSHIFT;
        case GLFW_KEY_RIGHT_SHIFT: return SDL_SCANCODE_RSHIFT;
        case GLFW_KEY_LEFT_CONTROL: return SDL_SCANCODE_LCTRL;
        case GLFW_KEY_RIGHT_CONTROL: return SDL_SCANCODE_RCTRL;
        case GLFW_KEY_LEFT_ALT: return SDL_SCANCODE_LALT;
        case GLFW_KEY_RIGHT_ALT: return SDL_SCANCODE_RALT;
        case GLFW_KEY_LEFT_SUPER: return SDL_SCANCODE_LGUI;
        case GLFW_KEY_RIGHT_SUPER: return SDL_SCANCODE_RGUI;
        case GLFW_KEY_CAPS_LOCK: return SDL_SCANCODE_CAPSLOCK;
        case GLFW_KEY_SCROLL_LOCK: return SDL_SCANCODE_SCROLLLOCK;
        case GLFW_KEY_NUM_LOCK: return SDL_SCANCODE_NUMLOCKCLEAR;
        case GLFW_KEY_PRINT_SCREEN: return SDL_SCANCODE_PRINTSCREEN;
        case GLFW_KEY_PAUSE: return SDL_SCANCODE_PAUSE;
        case GLFW_KEY_KP_DECIMAL: return SDL_SCANCODE_KP_PERIOD;
        case GLFW_KEY_KP_DIVIDE: return SDL_SCANCODE_KP_DIVIDE;
        case GLFW_KEY_KP_MULTIPLY: return SDL_SCANCODE_KP_MULTIPLY;
        case GLFW_KEY_KP_SUBTRACT: return SDL_SCANCODE_KP_MINUS;
        case GLFW_KEY_KP_ADD: return SDL_SCANCODE_KP_PLUS;
        case GLFW_KEY_KP_ENTER: return SDL_SCANCODE_KP_ENTER;
        case GLFW_KEY_KP_EQUAL: return SDL_SCANCODE_KP_EQUALS;
        default: return SDL_SCANCODE_UNKNOWN;
    }
}

static int mods_from_sdl(SDL_Keymod m) {
    int mods = 0;
    if (m & (SDL_KMOD_LSHIFT | SDL_KMOD_RSHIFT)) mods |= GLFW_MOD_SHIFT;
    if (m & (SDL_KMOD_LCTRL | SDL_KMOD_RCTRL)) mods |= GLFW_MOD_CONTROL;
    if (m & (SDL_KMOD_LALT | SDL_KMOD_RALT)) mods |= GLFW_MOD_ALT;
    if (m & (SDL_KMOD_LGUI | SDL_KMOD_RGUI)) mods |= GLFW_MOD_SUPER;
    return mods;
}

/* ---- windows ---- */
#define MAX_GLFW_WINDOWS 4

typedef struct GWindow {
    SDL_Window *sdl;
    SDL_GLContext gl;
    int width, height;
    int should_close;
    int visible;
    int focused;
    int iconified;
    int maximized;
#ifdef TESSEL_GLFW_EXTENDED
    char title[256];
#endif
    int cursor_mode;
    int ibeam;
    double cursor_x, cursor_y;
    int cursor_entered;
    void *user_ptr;
    GLFWmonitor *monitor;
    GLFWwindowposfun pos_cb;
    GLFWwindowsizefun size_cb;
    GLFWwindowclosefun close_cb;
    GLFWwindowrefreshfun refresh_cb;
    GLFWwindowfocusfun focus_cb;
    GLFWwindowiconifyfun iconify_cb;
    GLFWwindowmaximizefun maximize_cb;
    GLFWframebuffersizefun fb_size_cb;
    GLFWwindowcontentscalefun content_scale_cb;
    GLFWkeyfun key_cb;
    GLFWcharfun char_cb;
    GLFWcharmodsfun char_mods_cb;
    GLFWmousebuttonfun mouse_cb;
    GLFWcursorposfun cursor_pos_cb;
    GLFWcursorenterfun cursor_enter_cb;
    GLFWscrollfun scroll_cb;
    GLFWdropfun drop_cb;
#ifdef TESSEL_GLFW_341
    int ime;
    int preedit_x, preedit_y, preedit_w, preedit_h;
    GLFWpreeditfun preedit_cb;
    GLFWimestatusfun ime_status_cb;
    GLFWpreeditcandidatefun preedit_candidate_cb;
#endif
} GWindow;

static GWindow *g_windows[MAX_GLFW_WINDOWS];
static GWindow *g_current;
static GWindow *g_main_window;
static bool g_initialized;
static SDL_Cursor *g_sdl_cursor;
static GLFWcursor *g_cursor_token = (GLFWcursor *)(intptr_t)1;
#define GLFW_STD_CURSOR_BASE 0x100000
static GLFWcursor *std_cursor_token(int shape) {
    return (GLFWcursor *)(intptr_t)(GLFW_STD_CURSOR_BASE + (unsigned)shape);
}
static bool is_ibeam_cursor(GLFWcursor *cursor) {
    return (intptr_t)cursor == (intptr_t)(GLFW_STD_CURSOR_BASE + GLFW_IBEAM_CURSOR);
}
static GLFWmonitor *g_monitor_token = (GLFWmonitor *)(intptr_t)1;
static char g_clipboard[4096];
static uint64_t g_time_offset_ns;
static uint64_t g_time_base_ns;

static GWindow *as_gw(GLFWwindow *w) { return (GWindow *)w; }
static GWindow *first_window(void) {
    for (int i = 0; i < MAX_GLFW_WINDOWS; i++) if (g_windows[i]) return g_windows[i];
    return NULL;
}
static GWindow *window_from_sdl(SDL_Window *sw) {
    if (!sw) return NULL;
    for (int i = 0; i < MAX_GLFW_WINDOWS; i++)
        if (g_windows[i] && g_windows[i]->sdl == sw) return g_windows[i];
    return first_window();
}
static void free_window(GWindow *w) {
    if (!w) return;
    if (g_current == w) g_current = NULL;
    if (g_main_window == w) g_main_window = NULL;
    for (int i = 0; i < MAX_GLFW_WINDOWS; i++)
        if (g_windows[i] == w) g_windows[i] = NULL;
    if (w->gl && sdl.SDL_GL_DestroyContext) sdl.SDL_GL_DestroyContext(w->gl);
    if (w->sdl && sdl.SDL_DestroyWindow) sdl.SDL_DestroyWindow(w->sdl);
    free(w);
}

/* ---- window hints ---- */
typedef struct {
    int client_api;
    int ctx_major, ctx_minor, ctx_profile, forward_compat, debug_ctx;
    int red, green, blue, alpha, depth, stencil;
    int doublebuffer, stereo, samples;
    int resizable, visible, decorated, focused, floating, maximized;
    int transparent, center_cursor, srgb, scale_to_monitor;
    int mouse_passthrough, retain_on_fullscreen, scale_framebuffer, cocoa_graphics_switching;
    char title[256];
} WHints;
static WHints g_hints;
static bool g_hints_init;

static void hints_defaults(void) {
    memset(&g_hints, 0, sizeof g_hints);
    g_hints.client_api = GLFW_OPENGL_API;
    g_hints.ctx_major = 1;
    g_hints.ctx_minor = 0;
    g_hints.ctx_profile = GLFW_OPENGL_ANY_PROFILE;
    g_hints.forward_compat = GLFW_FALSE;
    g_hints.debug_ctx = GLFW_FALSE;
    g_hints.red = 8;
    g_hints.green = 8;
    g_hints.blue = 8;
    g_hints.alpha = 8;
    g_hints.depth = 24;
    g_hints.stencil = 8;
    g_hints.doublebuffer = GLFW_TRUE;
    g_hints.resizable = GLFW_TRUE;
    g_hints.visible = GLFW_TRUE;
    g_hints.decorated = GLFW_TRUE;
    g_hints.focused = GLFW_TRUE;
    g_hints.center_cursor = GLFW_TRUE;
    g_hints.retain_on_fullscreen = GLFW_TRUE;
    g_hints.scale_framebuffer = GLFW_TRUE;
    g_hints_init = true;
}

static void apply_gl_hints(void) {
    if (g_hints.ctx_major > 0)
        sdl.SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, g_hints.ctx_major);
    if (g_hints.ctx_minor >= 0)
        sdl.SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, g_hints.ctx_minor);
    SDL_GLProfile prof = 0;
    if (g_hints.ctx_profile == GLFW_OPENGL_CORE_PROFILE)
        prof = SDL_GL_CONTEXT_PROFILE_CORE;
    else if (g_hints.ctx_profile == GLFW_OPENGL_COMPAT_PROFILE)
        prof = SDL_GL_CONTEXT_PROFILE_COMPATIBILITY;
    sdl.SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, prof);
    sdl.SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS,
                            g_hints.debug_ctx == GLFW_TRUE ? SDL_GL_CONTEXT_DEBUG_FLAG : 0);
    sdl.SDL_GL_SetAttribute(SDL_GL_RED_SIZE, g_hints.red);
    sdl.SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, g_hints.green);
    sdl.SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, g_hints.blue);
    sdl.SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, g_hints.alpha);
    sdl.SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, g_hints.depth);
    sdl.SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, g_hints.stencil);
    sdl.SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, g_hints.doublebuffer);
    sdl.SDL_GL_SetAttribute(SDL_GL_STEREO, g_hints.stereo);
    sdl.SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, g_hints.samples > 0 ? 1 : 0);
    sdl.SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, g_hints.samples);
    sdl.SDL_GL_SetAttribute(SDL_GL_FRAMEBUFFER_SRGB_CAPABLE, g_hints.srgb);
}

static void cursor_pos_cb_invoke(GWindow *w, double x, double y) {
    if (!w) return;
    w->cursor_x = x;
    w->cursor_y = y;
    if (w->cursor_pos_cb)
        w->cursor_pos_cb((GLFWwindow *)w, x, y);
}

static void size_cb_invoke(GWindow *w) {
    if (!w) return;
    int nw = w->width, nh = w->height;
    if (sdl.SDL_GetWindowSize && w->sdl) sdl.SDL_GetWindowSize(w->sdl, &nw, &nh);
    if (nw <= 0) nw = 1920;
    if (nh <= 0) nh = 1080;
    if (nw != w->width || nh != w->height) {
        if (w->width > 0 && w->height > 0) {
            w->cursor_x = w->cursor_x * (double)nw / (double)w->width;
            w->cursor_y = w->cursor_y * (double)nh / (double)w->height;
        }
        if (w->cursor_x < 0.0) w->cursor_x = 0.0;
        if (w->cursor_y < 0.0) w->cursor_y = 0.0;
        if (w->cursor_x > (double)(nw - 1)) w->cursor_x = (double)(nw - 1);
        if (w->cursor_y > (double)(nh - 1)) w->cursor_y = (double)(nh - 1);
        w->width = nw;
        w->height = nh;
        if (w->size_cb) w->size_cb((GLFWwindow *)w, nw, nh);
        if (w->fb_size_cb) w->fb_size_cb((GLFWwindow *)w, nw, nh);
    }
}

/* ---- init/terminate ---- */
int glfwInit(void) {
    if (g_initialized) return GLFW_TRUE;
    if (!load_sdl()) {
        set_error(GLFW_PLATFORM_ERROR, "could not load libSDL3.so");
        return GLFW_FALSE;
    }
    if (!sdl.SDL_Init(0)) {
        set_error(GLFW_PLATFORM_ERROR, sdl.SDL_GetError());
        return GLFW_FALSE;
    }
    hints_defaults();
    g_time_base_ns = sdl.SDL_GetTicksNS();
    g_time_offset_ns = 0;
    g_initialized = true;
    flog("[glfw] init ok\n");
    return GLFW_TRUE;
}

void glfwTerminate(void) {
    if (!g_initialized) return;
    for (int i = 0; i < MAX_GLFW_WINDOWS; i++) {
        if (g_windows[i]) free_window(g_windows[i]);
    }
    g_current = NULL;
    g_main_window = NULL;
    if (sdl.SDL_Quit) sdl.SDL_Quit();
    g_error_cb = NULL;
    g_initialized = false;
    flog("[glfw] terminated\n");
}

void glfwInitHint(int hint, int value) { (void)hint; (void)value; }

#ifdef TESSEL_GLFW_EXTENDED
/* GLFW 3.3+/3.4 API additions needed by LWJGL 3.3.x GLFW bindings.  Kept
 * behind a compile-time guard so the legacy 1.16.5 libglfw322.so build and
 * behavior remain unchanged. */
void glfwInitAllocator(const GLFWallocator *allocator) { (void)allocator; }
#ifdef TESSEL_GLFW_341
/* Stage B: remember an application-supplied Vulkan loader; when NULL the
 * GLFWVulkan wrappers use the existing SDL3 Vulkan bridge. */
static void *g_vk_loader_override;
void glfwInitVulkanLoader(void *loader) { g_vk_loader_override = loader; }
#else
void glfwInitVulkanLoader(void *loader) { (void)loader; }
#endif
void *glfwGetCocoaWindow(GLFWwindow *window) { (void)window; return NULL; }
#endif

void glfwGetVersion(int *major, int *minor, int *rev) {
    if (major) *major = 3;
#if defined(TESSEL_GLFW_341)
    if (minor) *minor = 4;
    if (rev) *rev = 1;
#elif defined(TESSEL_GLFW_EXTENDED)
    if (minor) *minor = 4;
    if (rev) *rev = 0;
#else
    if (minor) *minor = 3;
    if (rev) *rev = 0;
#endif
}

const char *glfwGetVersionString(void) {
#ifdef TESSEL_GLFW_341
    return "3.4.1 PS4 Tessel";
#elif defined(TESSEL_GLFW_EXTENDED)
    return "3.4.0 PS4 Tessel";
#else
    return "3.3.0 PS4 Tessel";
#endif
}

int glfwGetError(const char **description) {
    if (description) *description = g_last_error_desc[0] ? g_last_error_desc : NULL;
    int e = g_last_error;
    g_last_error = 0;
    g_last_error_desc[0] = '\0';
    return e;
}

GLFWerrorfun glfwSetErrorCallback(GLFWerrorfun callback) {
    GLFWerrorfun prev = g_error_cb;
    g_error_cb = callback;
    return prev;
}

int glfwGetPlatform(void) { return GLFW_PLATFORM_NULL; }
int glfwPlatformSupported(int platform) { (void)platform; return GLFW_FALSE; }

/* ---- monitors / video mode ---- */
static GLFWvidmode g_vidmode;
static bool g_vidmode_ready;
static GLFWgammaramp g_gamma = { NULL, NULL, NULL, 0 };

static void ensure_vidmode(void) {
    if (g_vidmode_ready) return;
    tessel_launch_env_apply();
    g_vidmode.width = 1920;
    g_vidmode.height = 1080;
    g_vidmode.redBits = 8;
    g_vidmode.greenBits = 8;
    g_vidmode.blueBits = 8;
    g_vidmode.refreshRate = 60;
    const char *res = getenv("TESSEL_DEFAULT_RESOLUTION");
    int w = 0, h = 0;
    if (res && sscanf(res, "%dx%d", &w, &h) == 2 &&
        ((w == 1920 && h == 1080) || (w == 1280 && h == 720))) {
        g_vidmode.width = w;
        g_vidmode.height = h;
    }
    g_vidmode_ready = true;
}

GLFWmonitor **glfwGetMonitors(int *count) {
    static GLFWmonitor *m[1];
    m[0] = g_monitor_token;
    if (count) *count = 1;
    return m;
}
GLFWmonitor *glfwGetPrimaryMonitor(void) { return g_monitor_token; }
void glfwGetMonitorPos(GLFWmonitor *monitor, int *xpos, int *ypos) {
    (void)monitor;
    if (xpos) *xpos = 0;
    if (ypos) *ypos = 0;
}
void glfwGetMonitorWorkarea(GLFWmonitor *monitor, int *xpos, int *ypos, int *width, int *height) {
    (void)monitor;
    if (xpos) *xpos = 0;
    if (ypos) *ypos = 0;
    if (width) *width = 1920;
    if (height) *height = 1080;
}
void glfwGetMonitorPhysicalSize(GLFWmonitor *monitor, int *widthMM, int *heightMM) {
    (void)monitor;
    if (widthMM) *widthMM = 476;
    if (heightMM) *heightMM = 268;
}
void glfwGetMonitorContentScale(GLFWmonitor *monitor, float *xscale, float *yscale) {
    (void)monitor;
    if (xscale) *xscale = 1.0f;
    if (yscale) *yscale = 1.0f;
}
const char *glfwGetMonitorName(GLFWmonitor *monitor) {
    (void)monitor;
    return "PS4";
}
void glfwSetMonitorUserPointer(GLFWmonitor *monitor, void *pointer) { (void)monitor; (void)pointer; }
void *glfwGetMonitorUserPointer(GLFWmonitor *monitor) { (void)monitor; return NULL; }
GLFWmonitorfun glfwSetMonitorCallback(GLFWmonitorfun callback) { (void)callback; return NULL; }
const GLFWvidmode *glfwGetVideoModes(GLFWmonitor *monitor, int *count) {
    (void)monitor;
    ensure_vidmode();
    if (count) *count = 1;
    return &g_vidmode;
}
const GLFWvidmode *glfwGetVideoMode(GLFWmonitor *monitor) {
    (void)monitor;
    ensure_vidmode();
    return &g_vidmode;
}
void glfwSetGamma(GLFWmonitor *monitor, float gamma) { (void)monitor; (void)gamma; }
const GLFWgammaramp *glfwGetGammaRamp(GLFWmonitor *monitor) {
    (void)monitor;
    return &g_gamma;
}
void glfwSetGammaRamp(GLFWmonitor *monitor, const GLFWgammaramp *ramp) {
    (void)monitor; (void)ramp;
}

/* ---- hints/windows ---- */
void glfwDefaultWindowHints(void) { hints_defaults(); }
void glfwWindowHintString(int hint, const char *value) {
    if (hint == GLFW_COCOA_FRAME_NAME || hint == GLFW_X11_CLASS_NAME ||
        hint == GLFW_X11_INSTANCE_NAME) { (void)value; }
}
void glfwWindowHint(int hint, int value) {
    if (!g_hints_init) hints_defaults();
    switch (hint) {
        case GLFW_CLIENT_API: g_hints.client_api = value; break;
        case GLFW_CONTEXT_VERSION_MAJOR: g_hints.ctx_major = value; break;
        case GLFW_CONTEXT_VERSION_MINOR: g_hints.ctx_minor = value; break;
        case GLFW_OPENGL_PROFILE: g_hints.ctx_profile = value; break;
        case GLFW_OPENGL_FORWARD_COMPAT: g_hints.forward_compat = value; break;
        case GLFW_OPENGL_DEBUG_CONTEXT: g_hints.debug_ctx = value; break;
        case GLFW_RED_BITS: g_hints.red = value; break;
        case GLFW_GREEN_BITS: g_hints.green = value; break;
        case GLFW_BLUE_BITS: g_hints.blue = value; break;
        case GLFW_ALPHA_BITS: g_hints.alpha = value; break;
        case GLFW_DEPTH_BITS: g_hints.depth = value; break;
        case GLFW_STENCIL_BITS: g_hints.stencil = value; break;
        case GLFW_DOUBLEBUFFER: g_hints.doublebuffer = value; break;
        case GLFW_STEREO: g_hints.stereo = value; break;
        case GLFW_SAMPLES: g_hints.samples = value; break;
        case GLFW_RESIZABLE: g_hints.resizable = value; break;
        case GLFW_VISIBLE: g_hints.visible = value; break;
        case GLFW_DECORATED: g_hints.decorated = value; break;
        case GLFW_FOCUSED: g_hints.focused = value; break;
        case GLFW_FLOATING: g_hints.floating = value; break;
        case GLFW_MAXIMIZED: g_hints.maximized = value; break;
        case GLFW_TRANSPARENT_FRAMEBUFFER: g_hints.transparent = value; break;
        case GLFW_CENTER_CURSOR: g_hints.center_cursor = value; break;
        case GLFW_SRGB_CAPABLE: g_hints.srgb = value; break;
        case GLFW_SCALE_TO_MONITOR: g_hints.scale_to_monitor = value; break;
        case GLFW_MOUSE_PASSTHROUGH: g_hints.mouse_passthrough = value; break;
        case GLFW_SCALE_FRAMEBUFFER: g_hints.scale_framebuffer = value; break;
        default: break;
    }
}

GLFWwindow *glfwCreateWindow(int width, int height, const char *title, GLFWmonitor *monitor, GLFWwindow *share) {
    (void)share;
    if (!g_initialized && !glfwInit()) return NULL;
    if (width <= 0 || height <= 0) {
        set_error(GLFW_INVALID_VALUE, "invalid window size");
        return NULL;
    }
    if (!g_hints_init) hints_defaults();
#ifdef TESSEL_GLFW_EXTENDED
    if (g_hints.client_api != GLFW_NO_API)
#endif
    apply_gl_hints();
    SDL_WindowFlags flags = 0;
    if (g_hints.resizable == GLFW_TRUE) flags |= SDL_WINDOW_RESIZABLE;
    if (monitor) flags |= SDL_WINDOW_FULLSCREEN;
    int create_w = width, create_h = height;
    if (monitor && legacy4j_fullscreen_fix_enabled()) {
        const GLFWvidmode *mode = glfwGetVideoMode(monitor);
        if (mode)
            tessel_fullscreen_window_size(1, mode->width, mode->height,
                                          width, height, &create_w, &create_h);
    }
    SDL_Window *sw = sdl.SDL_CreateWindow(title ? title : "", create_w, create_h, flags);
    if (!sw) {
        set_error(GLFW_PLATFORM_ERROR, sdl.SDL_GetError());
        return NULL;
    }
    GWindow *w = (GWindow *)calloc(1, sizeof(GWindow));
    if (!w) {
        sdl.SDL_DestroyWindow(sw);
        set_error(GLFW_OUT_OF_MEMORY, "out of memory");
        return NULL;
    }
    w->sdl = sw;
#ifdef TESSEL_GLFW_EXTENDED
    snprintf(w->title, sizeof(w->title), "%s", title ? title : "");
#endif
    int real_w = width, real_h = height;
    if (sdl.SDL_GetWindowSize) sdl.SDL_GetWindowSize(sw, &real_w, &real_h);
    if (real_w <= 0) real_w = 1920;
    if (real_h <= 0) real_h = 1080;
    w->width = real_w;
    w->height = real_h;
    w->visible = g_hints.visible == GLFW_TRUE;
    w->focused = g_hints.focused == GLFW_TRUE;
    w->maximized = g_hints.maximized == GLFW_TRUE;
    w->cursor_mode = GLFW_CURSOR_NORMAL;
#ifdef TESSEL_GLFW_341
    w->ime = GLFW_FALSE;
    w->preedit_x = 0;
    w->preedit_y = real_h;
    w->preedit_w = 0;
    w->preedit_h = 0;
#endif
    w->cursor_x = real_w / 2.0;
    w->cursor_y = real_h / 2.0;
    w->monitor = monitor;
#ifdef TESSEL_GLFW_EXTENDED
    if (g_hints.client_api != GLFW_NO_API) {
#endif
    w->gl = sdl.SDL_GL_CreateContext(sw);
    if (!w->gl) {
        set_error(GLFW_PLATFORM_ERROR, sdl.SDL_GetError());
        sdl.SDL_DestroyWindow(sw);
        free(w);
        return NULL;
    }
#ifdef TESSEL_GLFW_EXTENDED
    }
#endif
#ifdef TESSEL_GLFW_EXTENDED
    if (w->gl && sdl.SDL_GL_GetProcAddress) {
#else
    if (sdl.SDL_GL_GetProcAddress) {
#endif
        const unsigned char *(*get_str)(unsigned int) =
            (const unsigned char *(*)(unsigned int))sdl.SDL_GL_GetProcAddress("glGetString");
        if (get_str) {
            const char *ver = (const char *)get_str(0x1F02);
            const char *ren = (const char *)get_str(0x1F01);
            const char *ven = (const char *)get_str(0x1F00);
            const char *glsl = (const char *)get_str(0x8B8C);
            flog("[glfw] GL version=%s renderer=%s vendor=%s glsl=%s\n",
                 ver ? ver : "?", ren ? ren : "?", ven ? ven : "?", glsl ? glsl : "?");
        }
    }
    int slot = -1;
    for (int i = 0; i < MAX_GLFW_WINDOWS; i++) if (!g_windows[i]) { slot = i; break; }
    if (slot < 0) {
#ifdef TESSEL_GLFW_EXTENDED
        if (w->gl && sdl.SDL_GL_DestroyContext) sdl.SDL_GL_DestroyContext(w->gl);
#else
        sdl.SDL_GL_DestroyContext(w->gl);
#endif
        sdl.SDL_DestroyWindow(sw);
        free(w);
        set_error(GLFW_OUT_OF_MEMORY, "too many windows");
        return NULL;
    }
    g_windows[slot] = w;
    if (!g_main_window) g_main_window = w;
    /* SDL_ShowWindow registers this window as the input window in the shim;
     * hide it again immediately when GLFW requested a hidden start window. */
    sdl.SDL_ShowWindow(sw);
    if (g_hints.visible != GLFW_TRUE) sdl.SDL_HideWindow(sw);
    if (monitor) {
        set_error(0, "");
    }
    flog("[glfw] CreateWindow %dx%d visible=%d ctx=%d.%d profile=0x%x (requested %dx%d)\n",
         create_w, create_h, g_hints.visible, g_hints.ctx_major, g_hints.ctx_minor,
         (unsigned)g_hints.ctx_profile, width, height);
    return (GLFWwindow *)w;
}

void glfwDestroyWindow(GLFWwindow *window) {
    GWindow *w = as_gw(window);
    if (!w) return;
    free_window(w);
}

int glfwWindowShouldClose(GLFWwindow *window) {
    GWindow *w = as_gw(window);
    return w ? w->should_close : 1;
}
void glfwSetWindowShouldClose(GLFWwindow *window, int value) {
    GWindow *w = as_gw(window);
    if (w) w->should_close = value ? 1 : 0;
}
const char *glfwGetWindowTitle(GLFWwindow *window) {
#ifdef TESSEL_GLFW_EXTENDED
    GWindow *w = as_gw(window);
    return w ? w->title : "";
#else
    (void)window;
    return "";
#endif
}
void glfwSetWindowTitle(GLFWwindow *window, const char *title) {
    GWindow *w = as_gw(window);
#ifdef TESSEL_GLFW_EXTENDED
    if (w) snprintf(w->title, sizeof(w->title), "%s", title ? title : "");
#endif
    if (w && w->sdl) sdl.SDL_SetWindowTitle(w->sdl, title ? title : "");
}
void glfwSetWindowIcon(GLFWwindow *window, int count, const GLFWimage *images) {
    GWindow *w = as_gw(window);
    if (!w || !w->sdl) return;
    if (count <= 0 || !images) { sdl.SDL_SetWindowIcon(w->sdl, NULL); return; }
    SDL_Surface *surf = sdl.SDL_CreateSurfaceFrom(images[0].width, images[0].height,
                                                  SDL_PIXELFORMAT_RGBA8888,
                                                  (void *)images[0].pixels,
                                                  images[0].width * 4);
    if (surf) {
        sdl.SDL_SetWindowIcon(w->sdl, surf);
        sdl.SDL_DestroySurface(surf);
    }
}
void glfwGetWindowPos(GLFWwindow *window, int *xpos, int *ypos) {
    GWindow *w = as_gw(window);
    int x = 0, y = 0;
    if (w && w->sdl) sdl.SDL_GetWindowPosition(w->sdl, &x, &y);
    if (xpos) *xpos = x;
    if (ypos) *ypos = y;
}
void glfwSetWindowPos(GLFWwindow *window, int xpos, int ypos) {
    GWindow *w = as_gw(window);
    if (w && w->sdl) sdl.SDL_SetWindowPosition(w->sdl, xpos, ypos);
}
void glfwGetWindowSize(GLFWwindow *window, int *width, int *height) {
    GWindow *w = as_gw(window);
    int ww = 1920, wh = 1080;
    if (w && w->sdl) {
        if (!sdl.SDL_GetWindowSize(w->sdl, &ww, &wh)) { ww = w->width; wh = w->height; }
    }
    if (width) *width = ww;
    if (height) *height = wh;
}
void glfwSetWindowSizeLimits(GLFWwindow *window, int minwidth, int minheight, int maxwidth, int maxheight) {
    GWindow *w = as_gw(window);
    if (!w || !w->sdl) return;
    if (minwidth > 0 || minheight > 0)
        sdl.SDL_SetWindowMinimumSize(w->sdl, minwidth > 0 ? minwidth : 0,
                                     minheight > 0 ? minheight : 0);
    if (maxwidth > 0 || maxheight > 0)
        sdl.SDL_SetWindowMaximumSize(w->sdl, maxwidth > 0 ? maxwidth : 1920,
                                     maxheight > 0 ? maxheight : 1080);
}
void glfwSetWindowAspectRatio(GLFWwindow *window, int numer, int denom) {
    (void)window; (void)numer; (void)denom;
}
void glfwSetWindowSize(GLFWwindow *window, int width, int height) {
    GWindow *w = as_gw(window);
    if (w && w->sdl) sdl.SDL_SetWindowSize(w->sdl, width, height);
    size_cb_invoke(w);
}
void glfwGetFramebufferSize(GLFWwindow *window, int *width, int *height) {
    GWindow *w = as_gw(window);
    int fw = 1920, fh = 1080;
    if (w && w->sdl) {
        if (!sdl.SDL_GetWindowSizeInPixels(w->sdl, &fw, &fh)) { fw = w->width; fh = w->height; }
    }
    if (width) *width = fw;
    if (height) *height = fh;
}
void glfwGetWindowFrameSize(GLFWwindow *window, int *left, int *top, int *right, int *bottom) {
    (void)window;
    if (left) *left = 0;
    if (top) *top = 0;
    if (right) *right = 0;
    if (bottom) *bottom = 0;
}
void glfwGetWindowContentScale(GLFWwindow *window, float *xscale, float *yscale) {
    (void)window;
    if (xscale) *xscale = 1.0f;
    if (yscale) *yscale = 1.0f;
}
float glfwGetWindowOpacity(GLFWwindow *window) { (void)window; return 1.0f; }
void glfwSetWindowOpacity(GLFWwindow *window, float opacity) { (void)window; (void)opacity; }
void glfwIconifyWindow(GLFWwindow *window) {
    GWindow *w = as_gw(window);
    if (w) w->iconified = 1;
}
void glfwRestoreWindow(GLFWwindow *window) {
    GWindow *w = as_gw(window);
    if (w) { w->iconified = 0; if (w->sdl) sdl.SDL_RestoreWindow(w->sdl); }
}
void glfwMaximizeWindow(GLFWwindow *window) {
    GWindow *w = as_gw(window);
    if (w) { w->maximized = 1; if (w->sdl) sdl.SDL_MaximizeWindow(w->sdl); }
}
void glfwShowWindow(GLFWwindow *window) {
    GWindow *w = as_gw(window);
    if (w) { w->visible = 1; if (w->sdl) sdl.SDL_ShowWindow(w->sdl); }
}
void glfwHideWindow(GLFWwindow *window) {
    GWindow *w = as_gw(window);
    if (w) { w->visible = 0; if (w->sdl) sdl.SDL_HideWindow(w->sdl); }
}
void glfwFocusWindow(GLFWwindow *window) { (void)window; }
void glfwRequestWindowAttention(GLFWwindow *window) { (void)window; }
GLFWmonitor *glfwGetWindowMonitor(GLFWwindow *window) {
    GWindow *w = as_gw(window);
    return w ? w->monitor : NULL;
}
void glfwSetWindowMonitor(GLFWwindow *window, GLFWmonitor *monitor, int xpos, int ypos,
                          int width, int height, int refreshRate) {
    (void)xpos; (void)ypos; (void)refreshRate;
    GWindow *w = as_gw(window);
    if (!w || !w->sdl) return;
    int target_w = width, target_h = height;
    const int legacy4j_fs = monitor != NULL && legacy4j_fullscreen_fix_enabled();
    if (legacy4j_fs) {
        const GLFWvidmode *mode = glfwGetVideoMode(monitor);
        if (mode)
            tessel_fullscreen_window_size(1, mode->width, mode->height,
                                          width, height, &target_w, &target_h);
    }
    w->monitor = monitor;
    sdl.SDL_SetWindowFullscreen(w->sdl, monitor != NULL);
    if (legacy4j_fs && target_w > 0 && target_h > 0 && sdl.SDL_SetWindowSize) {
        sdl.SDL_SetWindowSize(w->sdl, target_w, target_h);
        size_cb_invoke(w);
    } else if (width > 0 && height > 0) {
        w->width = width;
        w->height = height;
    }
}
int glfwGetWindowAttrib(GLFWwindow *window, int attrib) {
    GWindow *w = as_gw(window);
    if (!w) return 0;
    switch (attrib) {
        case GLFW_FOCUSED: return w->focused;
        case GLFW_VISIBLE: return w->visible;
        case GLFW_ICONIFIED: return w->iconified;
        case GLFW_RESIZABLE: return GLFW_TRUE;
        case GLFW_DECORATED: return GLFW_TRUE;
        case GLFW_FLOATING: return GLFW_FALSE;
        case GLFW_MAXIMIZED: return w->maximized;
        case GLFW_FOCUS_ON_SHOW: return GLFW_TRUE;
        case GLFW_MOUSE_PASSTHROUGH: return GLFW_FALSE;
        case GLFW_HOVERED: return w->focused;
        case GLFW_TRANSPARENT_FRAMEBUFFER: return GLFW_FALSE;
        case GLFW_CLIENT_API: return GLFW_OPENGL_API;
        case GLFW_CONTEXT_VERSION_MAJOR: return g_hints.ctx_major;
        case GLFW_CONTEXT_VERSION_MINOR: return g_hints.ctx_minor;
        case GLFW_CONTEXT_REVISION: return 0;
        case GLFW_OPENGL_PROFILE: return g_hints.ctx_profile;
        default: return 0;
    }
}
void glfwSetWindowAttrib(GLFWwindow *window, int attrib, int value) {
    GWindow *w = as_gw(window);
    if (!w) return;
    if (attrib == GLFW_VISIBLE) { if (value) glfwShowWindow(window); else glfwHideWindow(window); }
    else if (attrib == GLFW_FOCUSED) w->focused = value ? 1 : 0;
}
void glfwSetWindowUserPointer(GLFWwindow *window, void *pointer) {
    GWindow *w = as_gw(window);
    if (w) w->user_ptr = pointer;
}
void *glfwGetWindowUserPointer(GLFWwindow *window) {
    GWindow *w = as_gw(window);
    return w ? w->user_ptr : NULL;
}
#define DEF_CB(fn, ctype, field) \
    ctype fn(GLFWwindow *window, ctype cb) { \
        GWindow *w = as_gw(window); \
        if (!w) return NULL; \
        ctype prev = w->field; \
        w->field = cb; \
        flog("[glfw] %s set=%d\n", #fn, cb != NULL); \
        return prev; \
    }
DEF_CB(glfwSetWindowPosCallback, GLFWwindowposfun, pos_cb)
DEF_CB(glfwSetWindowSizeCallback, GLFWwindowsizefun, size_cb)
DEF_CB(glfwSetWindowCloseCallback, GLFWwindowclosefun, close_cb)
DEF_CB(glfwSetWindowRefreshCallback, GLFWwindowrefreshfun, refresh_cb)
DEF_CB(glfwSetWindowFocusCallback, GLFWwindowfocusfun, focus_cb)
DEF_CB(glfwSetWindowIconifyCallback, GLFWwindowiconifyfun, iconify_cb)
DEF_CB(glfwSetWindowMaximizeCallback, GLFWwindowmaximizefun, maximize_cb)
DEF_CB(glfwSetFramebufferSizeCallback, GLFWframebuffersizefun, fb_size_cb)
DEF_CB(glfwSetWindowContentScaleCallback, GLFWwindowcontentscalefun, content_scale_cb)
DEF_CB(glfwSetKeyCallback, GLFWkeyfun, key_cb)
DEF_CB(glfwSetCharCallback, GLFWcharfun, char_cb)
DEF_CB(glfwSetCharModsCallback, GLFWcharmodsfun, char_mods_cb)
DEF_CB(glfwSetMouseButtonCallback, GLFWmousebuttonfun, mouse_cb)
DEF_CB(glfwSetCursorPosCallback, GLFWcursorposfun, cursor_pos_cb)
DEF_CB(glfwSetCursorEnterCallback, GLFWcursorenterfun, cursor_enter_cb)
DEF_CB(glfwSetScrollCallback, GLFWscrollfun, scroll_cb)
DEF_CB(glfwSetDropCallback, GLFWdropfun, drop_cb)
#undef DEF_CB

/* ---- events ---- */
static bool printable_key_char(int key, bool shift, unsigned *out) {
    if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z) {
        unsigned c = (unsigned)('a' + (key - GLFW_KEY_A));
        if (shift) c = (unsigned)('A' + (key - GLFW_KEY_A));
        *out = c;
        return true;
    }
    if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9) {
        static const char shifted[] = ")!@#$%^&*(";
        if (shift) *out = (unsigned char)shifted[key - GLFW_KEY_0];
        else *out = (unsigned)('0' + (key - GLFW_KEY_0));
        return true;
    }
    switch (key) {
        case GLFW_KEY_SPACE: *out = ' '; return true;
        case GLFW_KEY_MINUS: *out = shift ? '_' : '-'; return true;
        case GLFW_KEY_EQUAL: *out = shift ? '+' : '='; return true;
        case GLFW_KEY_LEFT_BRACKET: *out = shift ? '{' : '['; return true;
        case GLFW_KEY_RIGHT_BRACKET: *out = shift ? '}' : ']'; return true;
        case GLFW_KEY_BACKSLASH: *out = shift ? '|' : '\\'; return true;
        case GLFW_KEY_SEMICOLON: *out = shift ? ':' : ';'; return true;
        case GLFW_KEY_APOSTROPHE: *out = shift ? '"' : '\''; return true;
        case GLFW_KEY_GRAVE_ACCENT: *out = shift ? '~' : '`'; return true;
        case GLFW_KEY_COMMA: *out = shift ? '<' : ','; return true;
        case GLFW_KEY_PERIOD: *out = shift ? '>' : '.'; return true;
        case GLFW_KEY_SLASH: *out = shift ? '?' : '/'; return true;
        default: return false;
    }
}

static void handle_event(const SDL_Event *ev) {
    GWindow *w = g_current ? g_current : (g_main_window ? g_main_window : first_window());
    if (!w) return;

    switch (ev->type) {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            if (!w) w = g_current ? g_current : g_main_window;
            if (!w) return;
            int key = sdl_scancode_to_key(ev->key.scancode);
            int sc = (int)ev->key.scancode;
            int action = (ev->type == SDL_EVENT_KEY_DOWN)
                             ? (ev->key.repeat ? GLFW_REPEAT : GLFW_PRESS)
                             : GLFW_RELEASE;
            bool usb_key = ev->key.which == TESSEL_USB_KEY_SRC;
            static unsigned long key_log;
            if (++key_log <= 20)
                flog("[glfw] key n=%lu key=%d action=%d cb=%d\n",
                     key_log, key, action, w->key_cb != NULL);
            int mods = mods_from_sdl(ev->key.mod);
            /* Minecraft 1.16.5 (GLFW) has no StartTextInput call.  The in-game
             * chat/command keys are the point where it opens a text field, so
             * raise the PS4 IME there and let SDL_EVENT_TEXT_INPUT below feed
             * the result to GLFW's char callbacks. */
            bool chat_ime = action == GLFW_PRESS &&
                            w->cursor_mode == GLFW_CURSOR_DISABLED &&
                            (sc == SDL_SCANCODE_T || sc == SDL_SCANCODE_SLASH);
            if (w->key_cb) w->key_cb((GLFWwindow *)w, key, sc, action, mods);
            if (!chat_ime && !usb_key && action == GLFW_PRESS && w->char_cb &&
                key != GLFW_KEY_UNKNOWN &&
                !(mods & (GLFW_MOD_CONTROL | GLFW_MOD_ALT | GLFW_MOD_SUPER))) {
                unsigned cp = 0;
                if (printable_key_char(key, (mods & GLFW_MOD_SHIFT) != 0, &cp)) {
                    w->char_cb((GLFWwindow *)w, cp);
                    if (w->char_mods_cb) w->char_mods_cb((GLFWwindow *)w, cp, mods);
                }
            }
            if (chat_ime && sdl.SDL_StartTextInput) {
                flog("[glfw] legacy chat/command key %d -> SDL_StartTextInput\n", sc);
                sdl.SDL_StartTextInput(w->sdl);
            }
            break;
        }
        case SDL_EVENT_TEXT_INPUT: {
            const char *s = ev->text.text ? ev->text.text : "";
            int mods = mods_from_sdl(sdl.SDL_GetModState ? sdl.SDL_GetModState() : 0);
            while (*s) {
                unsigned char c = (unsigned char)*s++;
                unsigned cp = c;
                int extra = 0;
                if (c < 0x80) {
                    extra = 0;
                } else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
                else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
                else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; extra = 3; }
                else continue;
                for (int i = 0; i < extra && (*s & 0xC0) == 0x80; i++)
                    cp = (cp << 6) | ((unsigned char)*s++ & 0x3F);
                if (w->char_cb) w->char_cb((GLFWwindow *)w, cp);
                if (w->char_mods_cb) w->char_mods_cb((GLFWwindow *)w, cp, mods);
            }
            break;
        }
        case SDL_EVENT_MOUSE_MOTION: {
            bool relative = w->cursor_mode == GLFW_CURSOR_DISABLED;
            double nx = relative ? w->cursor_x + ev->motion.xrel : ev->motion.x;
            double ny = relative ? w->cursor_y + ev->motion.yrel : ev->motion.y;
            if (!relative) {
                if (nx < 0) nx = 0;
                if (ny < 0) ny = 0;
                if (nx > (double)(w->width - 1)) nx = (double)(w->width - 1);
                if (ny > (double)(w->height - 1)) ny = (double)(w->height - 1);
            }
            if (!w->cursor_entered) {
                w->cursor_entered = 1;
                if (w->cursor_enter_cb) w->cursor_enter_cb((GLFWwindow *)w, GLFW_TRUE);
            }
            static unsigned long motion_log;
            if (++motion_log <= 10 || (motion_log % 600) == 0)
                flog("[glfw] motion n=%lu x=%.1f y=%.1f rel=%d cb=%d\n",
                     motion_log, nx, ny, relative ? 1 : 0, w->cursor_pos_cb != NULL);
            cursor_pos_cb_invoke(w, nx, ny);
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            int btn = 0;
            if (ev->button.button == SDL_BUTTON_LEFT) btn = GLFW_MOUSE_BUTTON_LEFT;
            else if (ev->button.button == SDL_BUTTON_RIGHT) btn = GLFW_MOUSE_BUTTON_RIGHT;
            else if (ev->button.button == SDL_BUTTON_MIDDLE) btn = GLFW_MOUSE_BUTTON_MIDDLE;
            else if (ev->button.button == SDL_BUTTON_X1) btn = GLFW_MOUSE_BUTTON_4;
            else if (ev->button.button == SDL_BUTTON_X2) btn = GLFW_MOUSE_BUTTON_5;
            else btn = ev->button.button;
            int action = ev->type == SDL_EVENT_MOUSE_BUTTON_DOWN ? GLFW_PRESS : GLFW_RELEASE;
            static unsigned long button_log;
            if (++button_log <= 20)
                flog("[glfw] button n=%lu btn=%d action=%d cb=%d\n",
                     button_log, btn, action, w->mouse_cb != NULL);
            int mods = mods_from_sdl(sdl.SDL_GetModState ? sdl.SDL_GetModState() : 0);
            if (w->mouse_cb) w->mouse_cb((GLFWwindow *)w, btn, action, mods);
            /* Modern GLFW Minecraft (e.g. 26.1) requests the standard I-beam
             * cursor while hovering an editable EditBox (glfwSetCursor).  The
             * click has just focused the field synchronously; open the PS4 IME
             * immediately without waiting for the generic click probe or
             * Touchpad. */
            if (action == GLFW_PRESS && btn == GLFW_MOUSE_BUTTON_LEFT &&
                w->cursor_mode != GLFW_CURSOR_DISABLED && w->ibeam &&
                sdl.SDL_StartTextInput) {
                flog("[glfw] I-beam field click -> SDL_StartTextInput\n");
                sdl.SDL_StartTextInput(w->sdl);
            }
            break;
        }
        case SDL_EVENT_MOUSE_WHEEL: {
            if (w->scroll_cb)
                w->scroll_cb((GLFWwindow *)w, (double)ev->wheel.x, (double)ev->wheel.y);
            break;
        }
        default:
            break;
    }
}

void glfwPollEvents(void) {
    if (!g_initialized) return;
    sdl.SDL_PumpEvents();
    SDL_Event ev;
    int guard = 0;
    while (guard++ < 256 && sdl.SDL_PollEvent(&ev)) handle_event(&ev);
    native_pad_poll_connection();
}
void glfwWaitEvents(void) { glfwPollEvents(); }
void glfwWaitEventsTimeout(double timeout) { (void)timeout; glfwPollEvents(); }
void glfwPostEmptyEvent(void) {}

/* ---- input ---- */
int glfwGetInputMode(GLFWwindow *window, int mode) {
    GWindow *w = as_gw(window);
    if (!w) return 0;
    switch (mode) {
        case GLFW_CURSOR: return w->cursor_mode;
#ifdef TESSEL_GLFW_341
        case GLFW_IME: return w->ime;
#endif
        case GLFW_STICKY_KEYS: return GLFW_FALSE;
        case GLFW_STICKY_MOUSE_BUTTONS: return GLFW_FALSE;
        case GLFW_LOCK_KEY_MODS: return GLFW_FALSE;
        case GLFW_RAW_MOUSE_MOTION: return GLFW_FALSE;
        default: return 0;
    }
}
void glfwSetInputMode(GLFWwindow *window, int mode, int value) {
    GWindow *w = as_gw(window);
    flog("[glfw] SetInputMode mode=0x%x value=%d\n", (unsigned)mode, value);
    if (!w) return;
#ifdef TESSEL_GLFW_341
    if (mode == GLFW_IME) {
        int enabled = value ? GLFW_TRUE : GLFW_FALSE;
        if (w->ime != enabled) {
            w->ime = enabled;
            flog("[glfw] IME mode=%d\n", enabled);
            if (w->ime_status_cb) w->ime_status_cb((GLFWwindow *)w);
        }
        return;
    }
#endif
    if (mode == GLFW_CURSOR) {
        w->cursor_mode = value;
        if (w->sdl) {
            bool rel = (value == GLFW_CURSOR_DISABLED);
            if (sdl.SDL_SetWindowRelativeMouseMode) sdl.SDL_SetWindowRelativeMouseMode(w->sdl, rel);
            if (sdl.SDL_SetWindowMouseGrab) sdl.SDL_SetWindowMouseGrab(w->sdl, rel);
            if (value == GLFW_CURSOR_HIDDEN) { if (sdl.SDL_HideCursor) sdl.SDL_HideCursor(); }
            else if (sdl.SDL_ShowCursor) sdl.SDL_ShowCursor();
            if (rel) {
                w->cursor_x = w->width / 2.0;
                w->cursor_y = w->height / 2.0;
                if (sdl.SDL_WarpMouseInWindow)
                    sdl.SDL_WarpMouseInWindow(w->sdl, (float)w->cursor_x, (float)w->cursor_y);
            }
        }
    }
}
int glfwRawMouseMotionSupported(void) { return GLFW_FALSE; }

const char *glfwGetKeyName(int key, int scancode) {
    (void)scancode;
    static char name[8];
    if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z) { name[0] = (char)('A' + key - GLFW_KEY_A); name[1] = 0; return name; }
    if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9) { name[0] = (char)('0' + key - GLFW_KEY_0); name[1] = 0; return name; }
    switch (key) {
        case GLFW_KEY_SPACE: return "Space";
        case GLFW_KEY_ESCAPE: return "Escape";
        case GLFW_KEY_ENTER: return "Enter";
        case GLFW_KEY_TAB: return "Tab";
        case GLFW_KEY_BACKSPACE: return "Backspace";
        case GLFW_KEY_MINUS: return "-";
        case GLFW_KEY_EQUAL: return "=";
        case GLFW_KEY_LEFT_BRACKET: return "[";
        case GLFW_KEY_RIGHT_BRACKET: return "]";
        case GLFW_KEY_BACKSLASH: return "\\";
        case GLFW_KEY_SEMICOLON: return ";";
        case GLFW_KEY_APOSTROPHE: return "'";
        case GLFW_KEY_GRAVE_ACCENT: return "`";
        case GLFW_KEY_COMMA: return ",";
        case GLFW_KEY_PERIOD: return ".";
        case GLFW_KEY_SLASH: return "/";
        default: return NULL;
    }
}

int glfwGetKeyScancode(int key) { return (int)glfw_key_to_scancode(key); }

int glfwGetKey(GLFWwindow *window, int key) {
    (void)window;
    if (!g_initialized || !sdl.SDL_GetKeyboardState) return GLFW_RELEASE;
    SDL_Scancode sc = glfw_key_to_scancode(key);
    if (sc == SDL_SCANCODE_UNKNOWN) return GLFW_RELEASE;
    int count = 0;
    const bool *keys = sdl.SDL_GetKeyboardState(&count);
    if (!keys || (int)sc >= count) return GLFW_RELEASE;
    return keys[sc] ? GLFW_PRESS : GLFW_RELEASE;
}

int glfwGetMouseButton(GLFWwindow *window, int button) {
    (void)window;
    if (!g_initialized || !sdl.SDL_GetMouseState) return GLFW_RELEASE;
    float x, y;
    Uint32 mask = sdl.SDL_GetMouseState(&x, &y);
    Uint32 bit = 0;
    if (button == GLFW_MOUSE_BUTTON_LEFT) bit = SDL_BUTTON_LMASK;
    else if (button == GLFW_MOUSE_BUTTON_RIGHT) bit = SDL_BUTTON_RMASK;
    else if (button == GLFW_MOUSE_BUTTON_MIDDLE) bit = SDL_BUTTON_MMASK;
    else return GLFW_RELEASE;
    return (mask & bit) ? GLFW_PRESS : GLFW_RELEASE;
}

void glfwGetCursorPos(GLFWwindow *window, double *xpos, double *ypos) {
    GWindow *w = as_gw(window);
    if (!w) return;
    if (xpos) *xpos = w->cursor_x;
    if (ypos) *ypos = w->cursor_y;
}
void glfwSetCursorPos(GLFWwindow *window, double xpos, double ypos) {
    GWindow *w = as_gw(window);
    if (!w) return;
    static unsigned long warp_log;
    if (++warp_log <= 10)
        flog("[glfw] SetCursorPos %.1f %.1f\n", xpos, ypos);
    w->cursor_x = xpos;
    w->cursor_y = ypos;
    if (w->sdl && sdl.SDL_WarpMouseInWindow)
        sdl.SDL_WarpMouseInWindow(w->sdl, (float)xpos, (float)ypos);
}
GLFWcursor *glfwCreateCursor(const GLFWimage *image, int xhot, int yhot) {
    (void)image; (void)xhot; (void)yhot;
    return g_cursor_token;
}
GLFWcursor *glfwCreateStandardCursor(int shape) {
    flog("[glfw] CreateStandardCursor shape=0x%x\n", (unsigned)shape);
    return std_cursor_token(shape);
}
void glfwDestroyCursor(GLFWcursor *cursor) { (void)cursor; }
void glfwSetCursor(GLFWwindow *window, GLFWcursor *cursor) {
    GWindow *w = as_gw(window);
    if (!w) return;
    w->ibeam = is_ibeam_cursor(cursor) ? 1 : 0;
    flog("[glfw] SetCursor ibeam=%d\n", w->ibeam);
    if (!sdl.SDL_SetCursor) return;
    if (cursor) {
        if (!g_sdl_cursor && sdl.SDL_CreateSystemCursor)
            g_sdl_cursor = sdl.SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
        if (g_sdl_cursor) sdl.SDL_SetCursor(g_sdl_cursor);
    }
}

#ifdef TESSEL_GLFW_341
/* ---- GLFW 3.4.1 IME/preedit ABI (Stage A) ---- */
GLFWpreeditfun glfwSetPreeditCallback(GLFWwindow *window, GLFWpreeditfun cbfun) {
    GWindow *w = as_gw(window);
    if (!w) return NULL;
    GLFWpreeditfun prev = w->preedit_cb;
    w->preedit_cb = cbfun;
    return prev;
}

GLFWimestatusfun glfwSetIMEStatusCallback(GLFWwindow *window, GLFWimestatusfun cbfun) {
    GWindow *w = as_gw(window);
    if (!w) return NULL;
    GLFWimestatusfun prev = w->ime_status_cb;
    w->ime_status_cb = cbfun;
    return prev;
}

GLFWpreeditcandidatefun glfwSetPreeditCandidateCallback(GLFWwindow *window,
                                                        GLFWpreeditcandidatefun cbfun) {
    GWindow *w = as_gw(window);
    if (!w) return NULL;
    GLFWpreeditcandidatefun prev = w->preedit_candidate_cb;
    w->preedit_candidate_cb = cbfun;
    return prev;
}

void glfwGetPreeditCursorRectangle(GLFWwindow *window, int *x, int *y, int *w, int *h) {
    GWindow *gw = as_gw(window);
    if (x) *x = gw ? gw->preedit_x : 0;
    if (y) *y = gw ? gw->preedit_y : 0;
    if (w) *w = gw ? gw->preedit_w : 0;
    if (h) *h = gw ? gw->preedit_h : 0;
}

void glfwSetPreeditCursorRectangle(GLFWwindow *window, int x, int y, int w, int h) {
    GWindow *gw = as_gw(window);
    if (!gw) return;
    gw->preedit_x = x;
    gw->preedit_y = y;
    gw->preedit_w = w;
    gw->preedit_h = h;
}

void glfwResetPreeditText(GLFWwindow *window) { (void)window; }

unsigned int *glfwGetPreeditCandidate(GLFWwindow *window, int index, int *textCount) {
    (void)window;
    (void)index;
    if (textCount) *textCount = 0;
    return NULL;
}
#endif

/* ---- joystick/gamepad ----
 * Default: the PS4 pad is bridged to mouse/keyboard in libSDL3 and GLFW reports
 * no joysticks. With per-profile native controller mode, GLFW exposes the raw
 * PS4 pad as joystick 0 and libSDL3 stops synthetic mouse/keyboard output. */
#define TESSEL_PS4_PAD_NAME "PS4 Controller"
#define TESSEL_PS4_PAD_GUID "030000005e0400008e02000000000000"

static GLFWjoystickfun g_joystick_cb;
static void *g_joystick_user;
static int g_last_pad_present = -1;

static bool native_pad_enabled(void) {
    static int cached = -1;
    if (cached < 0) {
        tessel_launch_env_apply();
        const char *v = getenv("TESSEL_NATIVE_PAD");
        cached = (v && strcmp(v, "1") == 0) ? 1 : 0;
    }
    return cached != 0;
}

/* Separate per-launch flag: Legacy4J's overrideWidth/Height 720x408 needs
 * fullscreen monitor-mode sizing whenever Legacy4J is installed, even with
 * Native controller Off. Profiles without Legacy4J receive 0 and keep the
 * old path. */
static bool legacy4j_fullscreen_fix_enabled(void) {
    static int cached = -1;
    if (cached < 0) {
        tessel_launch_env_apply();
        const char *v = getenv("TESSEL_LEGACY4J_FULLSCREEN");
        cached = (v && strcmp(v, "1") == 0) ? 1 : 0;
    }
    return cached != 0;
}

static bool read_native_pad(TesselPadRawState *st) {
    if (!native_pad_enabled() || !sdl.tessel_sdl_pad_state) return false;
    memset(st, 0, sizeof *st);
    return sdl.tessel_sdl_pad_state(st) != 0;
}

static void fill_gamepad_buttons(const TesselPadRawState *st,
                                 unsigned char out[15]) {
    memset(out, 0, 15);
    out[GLFW_GAMEPAD_BUTTON_A] = st->cross ? GLFW_PRESS : GLFW_RELEASE;
    out[GLFW_GAMEPAD_BUTTON_B] = st->circle ? GLFW_PRESS : GLFW_RELEASE;
    out[GLFW_GAMEPAD_BUTTON_X] = st->square ? GLFW_PRESS : GLFW_RELEASE;
    out[GLFW_GAMEPAD_BUTTON_Y] = st->triangle ? GLFW_PRESS : GLFW_RELEASE;
    out[GLFW_GAMEPAD_BUTTON_LEFT_BUMPER] = st->l1 ? GLFW_PRESS : GLFW_RELEASE;
    out[GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER] = st->r1 ? GLFW_PRESS : GLFW_RELEASE;
    out[GLFW_GAMEPAD_BUTTON_BACK] = GLFW_RELEASE;
    out[GLFW_GAMEPAD_BUTTON_START] = st->options ? GLFW_PRESS : GLFW_RELEASE;
    out[GLFW_GAMEPAD_BUTTON_GUIDE] = GLFW_RELEASE;
    out[GLFW_GAMEPAD_BUTTON_LEFT_THUMB] = st->l3 ? GLFW_PRESS : GLFW_RELEASE;
    out[GLFW_GAMEPAD_BUTTON_RIGHT_THUMB] = st->r3 ? GLFW_PRESS : GLFW_RELEASE;
    out[GLFW_GAMEPAD_BUTTON_DPAD_UP] = st->up ? GLFW_PRESS : GLFW_RELEASE;
    out[GLFW_GAMEPAD_BUTTON_DPAD_RIGHT] = st->right ? GLFW_PRESS : GLFW_RELEASE;
    out[GLFW_GAMEPAD_BUTTON_DPAD_DOWN] = st->down ? GLFW_PRESS : GLFW_RELEASE;
    out[GLFW_GAMEPAD_BUTTON_DPAD_LEFT] = st->left ? GLFW_PRESS : GLFW_RELEASE;
}

static void fill_gamepad_axes(const TesselPadRawState *st, float out[6]) {
    out[GLFW_GAMEPAD_AXIS_LEFT_X] = st->left_x;
    out[GLFW_GAMEPAD_AXIS_LEFT_Y] = st->left_y;
    out[GLFW_GAMEPAD_AXIS_RIGHT_X] = st->right_x;
    out[GLFW_GAMEPAD_AXIS_RIGHT_Y] = st->right_y;
    out[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] = st->left_trigger * 2.0f - 1.0f;
    out[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] = st->right_trigger * 2.0f - 1.0f;
}

static unsigned char pad_hat(const TesselPadRawState *st) {
    unsigned char hat = 0;
    if (st->up) hat |= 1;
    if (st->right) hat |= 2;
    if (st->down) hat |= 4;
    if (st->left) hat |= 8;
    return hat;
}

static void native_pad_poll_connection(void) {
    if (!g_joystick_cb || !native_pad_enabled()) return;
    TesselPadRawState st;
    int present = read_native_pad(&st) ? 1 : 0;
    if (g_last_pad_present < 0) {
        g_last_pad_present = present;
        return;
    }
    if (present != g_last_pad_present) {
        g_last_pad_present = present;
        g_joystick_cb(0, present ? GLFW_CONNECTED : GLFW_DISCONNECTED);
    }
}

int glfwJoystickPresent(int jid) {
    if (jid != 0 || !native_pad_enabled()) return GLFW_FALSE;
    TesselPadRawState st;
    return read_native_pad(&st) ? GLFW_TRUE : GLFW_FALSE;
}

const float *glfwGetJoystickAxes(int jid, int *count) {
    static float axes[6];
    if (count) *count = 0;
    if (jid != 0 || !native_pad_enabled()) return NULL;
    TesselPadRawState st;
    if (!read_native_pad(&st)) return NULL;
    fill_gamepad_axes(&st, axes);
    if (count) *count = 6;
    return axes;
}

const unsigned char *glfwGetJoystickButtons(int jid, int *count) {
    static unsigned char buttons[15];
    if (count) *count = 0;
    if (jid != 0 || !native_pad_enabled()) return NULL;
    TesselPadRawState st;
    if (!read_native_pad(&st)) return NULL;
    fill_gamepad_buttons(&st, buttons);
    if (count) *count = 15;
    return buttons;
}

const unsigned char *glfwGetJoystickHats(int jid, int *count) {
    static unsigned char hats[1];
    if (count) *count = 0;
    if (jid != 0 || !native_pad_enabled()) return NULL;
    TesselPadRawState st;
    if (!read_native_pad(&st)) return NULL;
    hats[0] = pad_hat(&st);
    if (count) *count = 1;
    return hats;
}

const char *glfwGetJoystickName(int jid) {
    if (jid != 0 || !native_pad_enabled()) return NULL;
    TesselPadRawState st;
    if (!read_native_pad(&st)) return NULL;
    return TESSEL_PS4_PAD_NAME;
}

const char *glfwGetJoystickGUID(int jid) {
    if (jid != 0 || !native_pad_enabled()) return NULL;
    TesselPadRawState st;
    if (!read_native_pad(&st)) return NULL;
    return TESSEL_PS4_PAD_GUID;
}

void glfwSetJoystickUserPointer(int jid, void *pointer) {
    if (jid == 0 && native_pad_enabled()) g_joystick_user = pointer;
}

void *glfwGetJoystickUserPointer(int jid) {
    if (jid == 0 && native_pad_enabled()) return g_joystick_user;
    return NULL;
}

int glfwJoystickIsGamepad(int jid) {
    if (jid != 0 || !native_pad_enabled()) return GLFW_FALSE;
    TesselPadRawState st;
    return read_native_pad(&st) ? GLFW_TRUE : GLFW_FALSE;
}

GLFWjoystickfun glfwSetJoystickCallback(GLFWjoystickfun callback) {
    if (!native_pad_enabled()) return NULL;
    GLFWjoystickfun prev = g_joystick_cb;
    g_joystick_cb = callback;
    return prev;
}

int glfwUpdateGamepadMappings(const char *string) {
    (void)string;
    if (!native_pad_enabled()) return GLFW_FALSE;
    return GLFW_TRUE;
}

const char *glfwGetGamepadName(int jid) {
    if (jid != 0 || !native_pad_enabled()) return NULL;
    TesselPadRawState st;
    if (!read_native_pad(&st)) return NULL;
    return TESSEL_PS4_PAD_NAME;
}

int glfwGetGamepadState(int jid, GLFWgamepadstate *state) {
    if (jid != 0 || !native_pad_enabled() || !state) return GLFW_FALSE;
    TesselPadRawState st;
    if (!read_native_pad(&st)) return GLFW_FALSE;
    memset(state, 0, sizeof *state);
    fill_gamepad_buttons(&st, state->buttons);
    fill_gamepad_axes(&st, state->axes);
    return GLFW_TRUE;
}

/* ---- clipboard/time/GL ---- */
void glfwSetClipboardString(GLFWwindow *window, const char *string) {
    (void)window;
    if (sdl.SDL_SetClipboardText) sdl.SDL_SetClipboardText(string ? string : "");
}
const char *glfwGetClipboardString(GLFWwindow *window) {
    (void)window;
    if (!sdl.SDL_GetClipboardText) return NULL;
    char *s = sdl.SDL_GetClipboardText();
    if (!s) return NULL;
    snprintf(g_clipboard, sizeof g_clipboard, "%s", s);
    if (sdl.SDL_free) sdl.SDL_free(s);
    return g_clipboard;
}
double glfwGetTime(void) {
    if (!g_initialized || !sdl.SDL_GetTicksNS) return 0.0;
    uint64_t now = sdl.SDL_GetTicksNS() - g_time_base_ns + g_time_offset_ns;
    return (double)now / 1e9;
}
void glfwSetTime(double time) {
    if (!g_initialized || !sdl.SDL_GetTicksNS) return;
    uint64_t now = sdl.SDL_GetTicksNS() - g_time_base_ns;
    g_time_offset_ns = (uint64_t)(time * 1e9) - now;
}
uint64_t glfwGetTimerValue(void) {
    if (!g_initialized || !sdl.SDL_GetTicksNS) return 0;
    return sdl.SDL_GetTicksNS();
}
uint64_t glfwGetTimerFrequency(void) { return 1000000000ull; }

void glfwMakeContextCurrent(GLFWwindow *window) {
    GWindow *w = as_gw(window);
    if (!w) {
        if (g_current && g_current->sdl && sdl.SDL_GL_MakeCurrent)
            sdl.SDL_GL_MakeCurrent(g_current->sdl, NULL);
        g_current = NULL;
        return;
    }
#ifdef TESSEL_GLFW_EXTENDED
    if (w->gl && sdl.SDL_GL_MakeCurrent) sdl.SDL_GL_MakeCurrent(w->sdl, w->gl);
#else
    if (sdl.SDL_GL_MakeCurrent) sdl.SDL_GL_MakeCurrent(w->sdl, w->gl);
#endif
    g_current = w;
}
GLFWwindow *glfwGetCurrentContext(void) { return (GLFWwindow *)g_current; }
void glfwSwapBuffers(GLFWwindow *window) {
    static unsigned long swaps;
    GWindow *w = as_gw(window);
    unsigned long n = swaps + 1;
    if (n <= 4 || n == 10 || n == 60 || n == 300 || n == 600 || n == 1200 || (n % 3600) == 0)
        flog("[glfw] swap %lu begin\n", n);
#ifdef TESSEL_GLFW_EXTENDED
    if (w && w->sdl && w->gl && sdl.SDL_GL_SwapWindow) sdl.SDL_GL_SwapWindow(w->sdl);
#else
    if (w && w->sdl && sdl.SDL_GL_SwapWindow) sdl.SDL_GL_SwapWindow(w->sdl);
#endif
    swaps = n;
    if (n <= 4 || n == 10 || n == 60 || n == 300 || n == 600 || n == 1200 || (n % 3600) == 0)
        flog("[glfw] swap %lu end\n", n);
}
void glfwSwapInterval(int interval) {
    if (sdl.SDL_GL_SetSwapInterval) sdl.SDL_GL_SetSwapInterval(interval);
}
int glfwExtensionSupported(const char *extension) {
    if (!extension) return GLFW_FALSE;
    if (strcmp(extension, "GL_KHR_debug") == 0) return GLFW_TRUE;
    if (sdl.SDL_GL_GetProcAddress) {
        const char *pfx = "GL_";
        if (strncmp(extension, pfx, 3) == 0 && extension[3] && extension[4])
            return GLFW_FALSE;
    }
    return GLFW_FALSE;
}
GLFWglproc glfwGetProcAddress(const char *procname) {
    if (!procname || !sdl.SDL_GL_GetProcAddress) return NULL;
    return (GLFWglproc)sdl.SDL_GL_GetProcAddress(procname);
}

/* ---- native platform escape hatches (LWJGL GLFWNativeX11/GLX/EGL/OSMesa) ---- */
void *glfwGetX11Display(void) { return NULL; }
unsigned long glfwGetX11Adapter(GLFWmonitor *monitor) { (void)monitor; return 0; }
unsigned long glfwGetX11Monitor(GLFWmonitor *monitor) { (void)monitor; return 0; }
unsigned long glfwGetX11Window(GLFWwindow *window) { (void)window; return 0; }
void glfwSetX11SelectionString(const char *string) { (void)string; }
const char *glfwGetX11SelectionString(void) { return ""; }
void *glfwGetGLXContext(GLFWwindow *window) { (void)window; return NULL; }
unsigned long glfwGetGLXWindow(GLFWwindow *window) { (void)window; return 0; }
int glfwGetGLXFBConfig(GLFWwindow *window, void **config) { (void)window; (void)config; return 0; }
void *glfwGetEGLDisplay(void) { return NULL; }
void *glfwGetEGLContext(GLFWwindow *window) { (void)window; return NULL; }
void *glfwGetEGLSurface(GLFWwindow *window) { (void)window; return NULL; }
int glfwGetEGLConfig(GLFWwindow *window, void **config) { (void)window; (void)config; return 0; }
int glfwGetOSMesaColorBuffer(GLFWwindow *window, int *width, int *height, int *format, void **buffer) {
    (void)window; (void)width; (void)height; (void)format; (void)buffer; return 0;
}
int glfwGetOSMesaDepthBuffer(GLFWwindow *window, int *width, int *height, int *bytesPerValue, void **buffer) {
    (void)window; (void)width; (void)height; (void)bytesPerValue; (void)buffer; return 0;
}
void *glfwGetOSMesaContext(GLFWwindow *window) { (void)window; return NULL; }

#ifdef TESSEL_GLFW_341
/* ---- GLFWVulkan (Stage B, GLFW 3.4.1) ----
 * LWJGL 3.4.1's GLFWVulkan calls these six entry points for Minecraft 26.2.
 * They reuse the existing SDL3 Vulkan bridge (already loaded libvulkan.so.1 on
 * RADV/Orbis and the headless WSI extension that Orbis scan-out hangs off).
 * The confirmed SDL3/26.4.1 path is untouched. */
static bool g_vk_bridge_ready;
static void *g_vk_bridge_gipa;

static void *glfw_vk_bridge_gipa(void) {
    if (g_vk_bridge_ready) return g_vk_bridge_gipa;
    if (!load_sdl()) return NULL;
    if (!sdl.SDL_Vulkan_LoadLibrary ||
        !sdl.SDL_Vulkan_GetVkGetInstanceProcAddr) {
        set_error(GLFW_API_UNAVAILABLE, "Vulkan bridge unavailable");
        return NULL;
    }
    if (!sdl.SDL_Vulkan_LoadLibrary(NULL)) {
        set_error(GLFW_API_UNAVAILABLE, "Vulkan loader unavailable");
        flog("[glfw] SDL_Vulkan_LoadLibrary failed: %s\n",
             sdl.SDL_GetError ? sdl.SDL_GetError() : "");
        return NULL;
    }
    void *gipa = (void *)(uintptr_t)sdl.SDL_Vulkan_GetVkGetInstanceProcAddr();
    if (!gipa) {
        set_error(GLFW_API_UNAVAILABLE, "vkGetInstanceProcAddr unavailable");
        return NULL;
    }
    g_vk_bridge_gipa = gipa;
    g_vk_bridge_ready = true;
    flog("[glfw] Vulkan bridge ready gipa=%p\n", gipa);
    return gipa;
}

int glfwVulkanSupported(void) {
    if (g_vk_loader_override) return GLFW_TRUE;
    return glfw_vk_bridge_gipa() ? GLFW_TRUE : GLFW_FALSE;
}

const char **glfwGetRequiredInstanceExtensions(uint32_t *count) {
    if (count) *count = 0;
    if (!glfw_vk_bridge_gipa() || !sdl.SDL_Vulkan_GetInstanceExtensions)
        return NULL;
    Uint32 n = 0;
    char const *const *exts = sdl.SDL_Vulkan_GetInstanceExtensions(&n);
    if (!exts || n == 0) return NULL;
    if (count) *count = (uint32_t)n;
    flog("[glfw] RequiredInstanceExtensions n=%u\n", (unsigned)n);
    return (const char **)exts;
}

GLFWvkproc glfwGetInstanceProcAddress(VkInstance instance, const char *procname) {
    if (!procname) return NULL;
    void *gipa_ptr = g_vk_loader_override
                         ? g_vk_loader_override
                         : glfw_vk_bridge_gipa();
    if (!gipa_ptr) return NULL;
    typedef GLFWvkproc (*GipaFn)(void *, const char *);
    GipaFn gipa;
    memcpy(&gipa, &gipa_ptr, sizeof(gipa));
    return gipa((void *)instance, procname);
}

int glfwGetPhysicalDevicePresentationSupport(VkInstance instance,
                                             VkPhysicalDevice device,
                                             uint32_t queuefamily) {
    if (!load_sdl() || !sdl.SDL_Vulkan_GetPresentationSupport)
        return GLFW_FALSE;
    return sdl.SDL_Vulkan_GetPresentationSupport(instance, device, queuefamily)
               ? GLFW_TRUE
               : GLFW_FALSE;
}

VkResult glfwCreateWindowSurface(VkInstance instance, GLFWwindow *window,
                                  const VkAllocationCallbacks *allocator,
                                  VkSurfaceKHR *surface) {
    GWindow *w = as_gw(window);
    if (!w || !w->sdl || !surface) return VK_ERROR_INITIALIZATION_FAILED;
    if (!load_sdl() || !sdl.SDL_Vulkan_CreateSurface)
        return VK_ERROR_INITIALIZATION_FAILED;
    bool ok = sdl.SDL_Vulkan_CreateSurface(w->sdl, instance, allocator, surface);
    if (!ok) {
        set_error(GLFW_PLATFORM_ERROR, "Vulkan surface creation failed");
        flog("[glfw] SDL_Vulkan_CreateSurface failed: %s\n",
             sdl.SDL_GetError ? sdl.SDL_GetError() : "");
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    flog("[glfw] Vulkan surface created surface=%p\n",
         (void *)(uintptr_t)(*surface));
    return 0;
}
#else
/* ---- Vulkan (not used by legacy OpenGL Minecraft; implemented minimally) ---- */
int glfwVulkanSupported(void) { return GLFW_FALSE; }
const char **glfwGetRequiredInstanceExtensions(uint32_t *count) {
    if (count) *count = 0;
    return NULL;
}
GLFWvkproc glfwGetInstanceProcAddress(VkInstance instance, const char *procname) {
    (void)instance; (void)procname;
    return NULL;
}
int glfwGetPhysicalDevicePresentationSupport(VkInstance instance, VkPhysicalDevice device, uint32_t queuefamily) {
    (void)instance; (void)device; (void)queuefamily;
    return GLFW_FALSE;
}
VkResult glfwCreateWindowSurface(VkInstance instance, GLFWwindow *window,
                                  const VkAllocationCallbacks *allocator, VkSurfaceKHR *surface) {
    (void)instance; (void)window; (void)allocator; (void)surface;
    return VK_ERROR_INITIALIZATION_FAILED;
}
#endif
