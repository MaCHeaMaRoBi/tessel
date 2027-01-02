/* Minimal SDL3 shim for the PS4 Minecraft launcher.
 * Real implementations for the functions Minecraft calls; the remaining LWJGL
 * entry points are generated stubs in sdl_stubs.c.
 * GL is EGL (Mesa zink/RADV), display is the fixed 1920x1080 scan-out, input is
 * the DualShock 4 via scePad. Logging goes to /data/tessel/sdl.log. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <EGL/egl.h>
#include <stddef.h>
#include <orbis_log.h>
#include <orbis/libkernel.h>
#include <orbis/Pad.h>
#include <orbis/Keyboard.h>
#include <orbis/UserService.h>
#include <orbis/ImeDialog.h>
#include <orbis/CommonDialog.h>
#include <orbis/Sysmodule.h>
#include <orbis/SystemService.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "tessel_diag.h"
#include "display_modes.h"
#include "launch_env.h"
#include "pad_state.h"

#define SLOG_PATH "/data/tessel/sdl.log"
#define O_WRONLY 1
#define O_APPEND 0x8
#define O_CREAT 0x200

/* Optional verbose native logging, controlled by /data/tessel/diagnostics.cfg
 * (launcher Settings -> Diagnostic logging). Off by default for normal play. */
/* Optional runtime environment overrides for Mesa/RADV experiments, e.g.
 * ORBIS_DRM_TRACE=1 or ZINK_DEBUG=flushsync. Read once before Mesa initialises
 * so driver knobs can be changed over FTP without rebuilding this PRX. */
static void load_runtime_env(void) {
    static int done;
    if (done) return;
    done = 1;
    tessel_launch_env_apply();
    int fd = sceKernelOpen("/data/tessel/runtime_env.cfg", 0, 0);
    if (fd < 0) return;
    char buf[4096];
    size_t n = sceKernelRead(fd, buf, sizeof(buf) - 1);
    sceKernelClose(fd);
    if (n == 0 || n >= sizeof(buf)) return;
    buf[n] = '\0';
    char *p = buf;
    while (p && *p) {
        char *line = p;
        char *nl = strchr(p, '\n');
        if (nl) { *nl = '\0'; p = nl + 1; }
        else p = NULL;
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\r' || line[l - 1] == ' ' || line[l - 1] == '\t'))
            line[--l] = '\0';
        while (*line == ' ' || *line == '\t') line++;
        if (!*line || *line == '#') continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = line;
        size_t kl = strlen(key);
        while (kl && (key[kl - 1] == ' ' || key[kl - 1] == '\t')) key[--kl] = '\0';
        char *val = eq + 1;
        while (*val == ' ' || *val == '\t') val++;
        if (*key && strchr(key, ' ') == NULL && strchr(key, '\t') == NULL)
            setenv(key, val, 1);
    }
}

static void slog_write(const char *b, int n) {
    if (n <= 0) return;
    if (!tessel_diag_verbose_enabled()) return;
    if (n > 512) n = 512;
    sceKernelDebugOutText(0, b);
    int fd = sceKernelOpen(SLOG_PATH, O_WRONLY | O_APPEND | O_CREAT, 0644);
    if (fd >= 0) {
        sceKernelWrite(fd, b, (size_t)n);
        sceKernelClose(fd);
    }
}

static void slog(const char *fmt, ...) {
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    slog_write(b, n);
}

static void orbis_slog(const char *fmt, va_list ap) {
    char b[512];
    int n = vsnprintf(b, sizeof b, fmt, ap);
    slog_write(b, n);
}

static char g_error[256] = "";

static void set_error(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_error, sizeof g_error, fmt, ap);
    va_end(ap);
}

static void push_event(const SDL_Event *ev);
static void queue_window_size_events(Uint32 window_id, int old_w, int old_h,
                                      int new_w, int new_h);
static void sync_vk_cursor_state(void);

/* ---- time ---- */
static Uint64 g_start_ns;

static Uint64 mono_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (Uint64)ts.tv_sec * 1000000000ull + (Uint64)ts.tv_nsec;
}

Uint64 SDL_GetTicksNS(void) {
    if (!g_start_ns) g_start_ns = mono_ns();
    return mono_ns() - g_start_ns;
}

Uint64 SDL_GetTicks(void) {
    return SDL_GetTicksNS() / 1000000ull;
}

/* ---- memory ---- */
void SDL_free(void *mem) { free(mem); }

const char *SDL_GetError(void) { return g_error; }

/* ---- display ---- */
static SDL_DisplayMode g_modes[TESSEL_DISPLAY_MODE_COUNT];
static bool g_modes_ready;

/* The launcher enables the extra modes only for Modern SDL profiles. Legacy
 * GLFW/LWJGL clients keep the previous single 1080p mode list so their fixed
 * EGL scan-out path never advertises a resolution it cannot apply. */
static bool resolution_modes_enabled(void) {
    static int enabled = -1;
    if (enabled < 0) {
        tessel_launch_env_apply();
        const char *v = getenv("TESSEL_SDL_RESOLUTION_MODES");
        enabled = (v && v[0] == '1') ? 1 : 0;
    }
    return enabled != 0;
}

static bool window_size_enabled(void) {
    static int enabled = -1;
    if (enabled < 0) {
        tessel_launch_env_apply();
        const char *v = getenv("TESSEL_SDL_WINDOW_SIZE");
        enabled = (v && v[0] == '1') ? 1 : 0;
    }
    return enabled != 0;
}

static int display_mode_count(void) {
    return resolution_modes_enabled() ? TESSEL_DISPLAY_MODE_COUNT : 1;
}

static int default_display_mode_index(void) {
    static int index = -1;
    if (index < 0) {
        index = 0;
        tessel_launch_env_apply();
        const char *v = getenv("TESSEL_DEFAULT_RESOLUTION");
        int w = 0, h = 0;
        if (v && sscanf(v, "%dx%d", &w, &h) == 2 && w > 0 && h > 0)
            index = tessel_display_mode_closest(w, h);
    }
    return index;
}

static void ensure_display_modes(void) {
    if (g_modes_ready) return;
    for (int i = 0; i < TESSEL_DISPLAY_MODE_COUNT; i++) {
        SDL_DisplayMode m;
        memset(&m, 0, sizeof m);
        m.displayID = 1;
        m.format = SDL_PIXELFORMAT_RGBA8888;
        m.w = TESSEL_DISPLAY_MODES[i].width;
        m.h = TESSEL_DISPLAY_MODES[i].height;
        m.pixel_density = 1.0f;
        m.refresh_rate = 60.0f;
        m.refresh_rate_numerator = 60;
        m.refresh_rate_denominator = 1;
        g_modes[i] = m;
    }
    g_modes_ready = true;
}

SDL_DisplayID *SDL_GetDisplays(int *count) {
    SDL_DisplayID *ids = (SDL_DisplayID *)malloc(sizeof(SDL_DisplayID));
    if (!ids) return NULL;
    ids[0] = 1;
    if (count) *count = 1;
    return ids;
}

SDL_DisplayID SDL_GetPrimaryDisplay(void) { return 1; }

const char *SDL_GetDisplayName(SDL_DisplayID displayID) {
    (void)displayID;
    return "PS4";
}

bool SDL_GetDisplayBounds(SDL_DisplayID displayID, SDL_Rect *rect) {
    (void)displayID;
    if (!rect) return false;
    rect->x = 0;
    rect->y = 0;
    rect->w = 1920;
    rect->h = 1080;
    return true;
}

const SDL_DisplayMode *SDL_GetDesktopDisplayMode(SDL_DisplayID displayID) {
    (void)displayID;
    ensure_display_modes();
    int idx = default_display_mode_index();
    if (idx < 0 || idx >= display_mode_count()) idx = 0;
    return &g_modes[idx];
}

const SDL_DisplayMode *SDL_GetCurrentDisplayMode(SDL_DisplayID displayID) {
    (void)displayID;
    ensure_display_modes();
    int idx = default_display_mode_index();
    if (idx < 0 || idx >= display_mode_count()) idx = 0;
    return &g_modes[idx];
}

SDL_DisplayMode **SDL_GetFullscreenDisplayModes(SDL_DisplayID displayID, int *count) {
    (void)displayID;
    ensure_display_modes();
    int n = display_mode_count();
    SDL_DisplayMode **modes = (SDL_DisplayMode **)malloc(
        sizeof(SDL_DisplayMode *) * (size_t)n);
    if (!modes) {
        set_error("out of memory listing display modes");
        return NULL;
    }
    for (int i = 0; i < n; i++) modes[i] = &g_modes[i];
    if (count) *count = n;
    return modes;
}

bool SDL_GetClosestFullscreenDisplayMode(SDL_DisplayID displayID, int w, int h,
                                         float refresh_rate, bool include_high_density_modes,
                                         SDL_DisplayMode *closest) {
    (void)displayID;
    (void)refresh_rate;
    (void)include_high_density_modes;
    if (!closest) return false;
    ensure_display_modes();
    *closest = resolution_modes_enabled()
                   ? g_modes[tessel_display_mode_closest(w, h)]
                   : g_modes[0];
    return true;
}

const char *SDL_GetCurrentVideoDriver(void) { return "orbis"; }
const char *SDL_GetPlatform(void) { return "Linux"; }

void *SDL_GetPointerProperty(SDL_PropertiesID props, const char *name, void *default_value) {
    (void)props;
    (void)name;
    return default_value;
}

/* ---- windows ---- */
typedef struct {
    Uint32 id;
    SDL_WindowFlags flags;
    int w, h, minw, minh, maxw, maxh, x, y;
    char title[256];
    bool alive;
} SWin;

#define MAX_WINS 16
static SWin *g_wins[MAX_WINS];
static Uint32 g_next_win_id = 1;
static SWin *g_main_win;
static SWin *g_input_win;
static SWin *g_gl_window;
static SDL_DisplayMode g_fs_mode;
static bool g_has_fs_mode;

static SWin *as_win(SDL_Window *w) { return (SWin *)w; }

static float g_mouse_x = 960.0f, g_mouse_y = 540.0f;

/* Launcher sets TESSEL_SDL_WINDOW_SIZE for LWJGL 3 profiles so the shim
 * reports the game's requested window size (e.g. 1280x720) instead of a fixed
 * 1080p. Modern SDL profiles also enable in-game mode selection. */
static bool window_follows_requested_size(const SWin *win) {
    return win && (resolution_modes_enabled() || window_size_enabled());
}

static void window_effective_size(const SWin *win, int *w, int *h) {
    if (window_follows_requested_size(win)) {
        int fullscreen = (win->flags & SDL_WINDOW_FULLSCREEN) != 0;
        int has_mode = resolution_modes_enabled() && g_has_fs_mode;
        tessel_display_effective_size(fullscreen, has_mode,
                                      g_fs_mode.w, g_fs_mode.h,
                                      win->w, win->h, w, h);
    } else {
        if (w) *w = 1920;
        if (h) *h = 1080;
    }
}

static void current_window_size(int *w, int *h) {
    int ww = 1920, hh = 1080;
    SWin *win = g_input_win ? g_input_win : g_main_win;
    if (!win) {
        for (int i = 0; i < MAX_WINS; i++) {
            if (g_wins[i] && g_wins[i]->alive) { win = g_wins[i]; break; }
        }
    }
    if (win) window_effective_size(win, &ww, &hh);
    if (ww <= 0) ww = 1920;
    if (hh <= 0) hh = 1080;
    if (w) *w = ww;
    if (h) *h = hh;
}

static void notify_window_size_change(SWin *win, int old_w, int old_h) {
    if (!win) return;
    int new_w = 0, new_h = 0;
    window_effective_size(win, &new_w, &new_h);
    if (new_w == old_w && new_h == old_h) return;
    if (old_w > 0 && old_h > 0) {
        g_mouse_x = g_mouse_x * (float)new_w / (float)old_w;
        g_mouse_y = g_mouse_y * (float)new_h / (float)old_h;
    }
    if (g_mouse_x < 0.0f) g_mouse_x = 0.0f;
    if (g_mouse_y < 0.0f) g_mouse_y = 0.0f;
    if (g_mouse_x > (float)(new_w - 1)) g_mouse_x = (float)(new_w - 1);
    if (g_mouse_y > (float)(new_h - 1)) g_mouse_y = (float)(new_h - 1);
    sync_vk_cursor_state();
    queue_window_size_events(win->id, old_w, old_h, new_w, new_h);
}

static SWin *find_win_by_id(Uint32 id) {
    for (int i = 0; i < MAX_WINS; i++)
        if (g_wins[i] && g_wins[i]->alive && g_wins[i]->id == id) return g_wins[i];
    return NULL;
}

SDL_Window *SDL_CreateWindow(const char *title, int w, int h, SDL_WindowFlags flags) {
    SWin *win = (SWin *)calloc(1, sizeof(SWin));
    if (!win) {
        set_error("out of memory creating window");
        return NULL;
    }
    win->id = g_next_win_id++;
    win->flags = flags;
    win->w = w;
    win->h = h;
    win->minw = 320;
    win->minh = 240;
    win->alive = true;
    if (title) {
        strncpy(win->title, title, sizeof(win->title) - 1);
        win->title[sizeof(win->title) - 1] = '\0';
    }
    int slot = -1;
    for (int i = 0; i < MAX_WINS; i++) {
        if (!g_wins[i]) { slot = i; break; }
    }
    if (slot < 0) {
        free(win);
        set_error("too many windows");
        return NULL;
    }
    g_wins[slot] = win;
    if (flags & SDL_WINDOW_RESIZABLE) g_main_win = win;
    if (win->w > 0 && win->h > 0) {
        g_mouse_x = (float)win->w * 0.5f;
        g_mouse_y = (float)win->h * 0.5f;
    }
    slog("[sdl] CreateWindow '%s' %dx%d flags=0x%llx id=%u\n", title ? title : "", w, h,
         (unsigned long long)flags, win->id);
    return (SDL_Window *)win;
}

void SDL_DestroyWindow(SDL_Window *window) {
    SWin *win = as_win(window);
    if (!win || !win->alive) return;
    win->alive = false;
    if (g_main_win == win) g_main_win = NULL;
    if (g_input_win == win) g_input_win = NULL;
    if (g_gl_window == win) g_gl_window = NULL;
    for (int i = 0; i < MAX_WINS; i++) {
        if (g_wins[i] == win) {
            g_wins[i] = NULL;
            break;
        }
    }
    slog("[sdl] DestroyWindow id=%u\n", win->id);
    free(win);
}

SDL_PropertiesID SDL_GetWindowProperties(SDL_Window *window) { (void)window; return 0; }

bool SDL_GetWindowPosition(SDL_Window *window, int *x, int *y) {
    SWin *win = as_win(window);
    if (!win) return false;
    if (x) *x = win->x;
    if (y) *y = win->y;
    return true;
}

bool SDL_SetWindowPosition(SDL_Window *window, int x, int y) {
    SWin *win = as_win(window);
    if (!win) return false;
    if (x != SDL_WINDOWPOS_CENTERED && x != SDL_WINDOWPOS_UNDEFINED) win->x = x;
    if (y != SDL_WINDOWPOS_CENTERED && y != SDL_WINDOWPOS_UNDEFINED) win->y = y;
    return true;
}

bool SDL_GetWindowSizeInPixels(SDL_Window *window, int *w, int *h) {
    SWin *win = as_win(window);
    if (!win) return false;
    window_effective_size(win, w, h);
    return true;
}

bool SDL_GetWindowSize(SDL_Window *window, int *w, int *h) {
    SWin *win = as_win(window);
    if (!win) return false;
    window_effective_size(win, w, h);
    return true;
}

bool SDL_SetWindowSize(SDL_Window *window, int w, int h) {
    SWin *win = as_win(window);
    if (!win) return false;
    int old_w = 0, old_h = 0;
    window_effective_size(win, &old_w, &old_h);
    win->w = w;
    win->h = h;
    notify_window_size_change(win, old_w, old_h);
    return true;
}

float SDL_GetWindowPixelDensity(SDL_Window *window) { (void)window; return 1.0f; }

SDL_WindowFlags SDL_GetWindowFlags(SDL_Window *window) {
    SWin *win = as_win(window);
    return win ? win->flags : 0;
}

SDL_WindowID SDL_GetWindowID(SDL_Window *window) {
    SWin *win = as_win(window);
    return win ? win->id : 0;
}

SDL_Window *SDL_GetWindowFromEvent(const SDL_Event *event) {
    if (!event) return NULL;
    Uint32 id = 0;
    switch (event->type) {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            id = event->key.windowID;
            break;
        case SDL_EVENT_TEXT_EDITING:
            id = event->edit.windowID;
            break;
        case SDL_EVENT_TEXT_INPUT:
            id = event->text.windowID;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            id = event->motion.windowID;
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            id = event->button.windowID;
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            id = event->wheel.windowID;
            break;
        default:
            break;
    }
    SWin *win = find_win_by_id(id);
    if (win) return (SDL_Window *)win;
    if (event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_KEY_UP ||
        event->type == SDL_EVENT_MOUSE_MOTION || event->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
        event->type == SDL_EVENT_MOUSE_BUTTON_UP || event->type == SDL_EVENT_MOUSE_WHEEL ||
        event->type == SDL_EVENT_TEXT_INPUT || event->type == SDL_EVENT_TEXT_EDITING)
        return g_main_win ? (SDL_Window *)g_main_win : (SDL_Window *)g_input_win;
    return NULL;
}

SDL_DisplayID SDL_GetDisplayForWindow(SDL_Window *window) {
    (void)window;
    return 1;
}

bool SDL_ShowWindow(SDL_Window *window) {
    SWin *win = as_win(window);
    if (!win) return false;
    win->flags &= ~SDL_WINDOW_HIDDEN;
    if (win->flags & SDL_WINDOW_RESIZABLE) g_main_win = win;
    g_input_win = win;
    slog("[sdl] ShowWindow id=%u flags=0x%llx\n", win->id, (unsigned long long)win->flags);
    return true;
}

bool SDL_HideWindow(SDL_Window *window) {
    SWin *win = as_win(window);
    if (!win) return false;
    win->flags |= SDL_WINDOW_HIDDEN;
    return true;
}

bool SDL_SetWindowTitle(SDL_Window *window, const char *title) {
    SWin *win = as_win(window);
    if (!win) return false;
    if (title) {
        strncpy(win->title, title, sizeof(win->title) - 1);
        win->title[sizeof(win->title) - 1] = '\0';
    }
    return true;
}

bool SDL_SetWindowIcon(SDL_Window *window, SDL_Surface *icon) {
    (void)window;
    (void)icon;
    return true;
}

bool SDL_SetWindowMinimumSize(SDL_Window *window, int w, int h) {
    SWin *win = as_win(window);
    if (!win) return false;
    win->minw = w;
    win->minh = h;
    return true;
}

bool SDL_SetWindowMaximumSize(SDL_Window *window, int w, int h) {
    SWin *win = as_win(window);
    if (!win) return false;
    win->maxw = w;
    win->maxh = h;
    return true;
}

bool SDL_SetWindowBordered(SDL_Window *window, bool bordered) {
    SWin *win = as_win(window);
    if (!win) return false;
    if (bordered) win->flags &= ~SDL_WINDOW_BORDERLESS;
    else win->flags |= SDL_WINDOW_BORDERLESS;
    return true;
}

bool SDL_SetWindowFullscreen(SDL_Window *window, bool fullscreen) {
    SWin *win = as_win(window);
    if (!win) return false;
    int old_w = 0, old_h = 0;
    window_effective_size(win, &old_w, &old_h);
    if (fullscreen) win->flags |= SDL_WINDOW_FULLSCREEN;
    else win->flags &= ~SDL_WINDOW_FULLSCREEN;
    notify_window_size_change(win, old_w, old_h);
    return true;
}

bool SDL_SetWindowFullscreenMode(SDL_Window *window, const SDL_DisplayMode *mode) {
    SWin *win = as_win(window);
    int old_w = 0, old_h = 0;
    if (win) window_effective_size(win, &old_w, &old_h);
    if (mode) {
        g_fs_mode = *mode;
        g_has_fs_mode = true;
    } else {
        g_has_fs_mode = false;
    }
    if (win) notify_window_size_change(win, old_w, old_h);
    return true;
}

const SDL_DisplayMode *SDL_GetWindowFullscreenMode(SDL_Window *window) {
    SWin *win = as_win(window);
    if (win && (win->flags & SDL_WINDOW_FULLSCREEN) && g_has_fs_mode) return &g_fs_mode;
    return NULL;
}

bool SDL_SetWindowMouseGrab(SDL_Window *window, bool grabbed) {
    SWin *win = as_win(window);
    if (!win) return false;
    if (grabbed) win->flags |= SDL_WINDOW_MOUSE_GRABBED;
    else win->flags &= ~SDL_WINDOW_MOUSE_GRABBED;
    return true;
}

bool SDL_RestoreWindow(SDL_Window *window) {
    SWin *win = as_win(window);
    if (!win) return false;
    win->flags &= ~(SDL_WINDOW_MINIMIZED | SDL_WINDOW_MAXIMIZED);
    return true;
}

bool SDL_SyncWindow(SDL_Window *window) { return window != NULL; }

/* ---- surfaces / pixels ---- */
typedef struct {
    Uint32 flags;      /* @0 */
    Uint32 format;     /* @4 */
    int w;             /* @8 */
    int h;             /* @12 */
    int pitch;         /* @16 */
    Uint32 _pad;       /* @20 */
    void *pixels;      /* @24 */
    Uint32 _rest[4];   /* pad to 48 */
} SSurface;

SDL_Surface *SDL_CreateSurfaceFrom(int width, int height, SDL_PixelFormat format,
                                   void *pixels, int pitch) {
    SSurface *s = (SSurface *)calloc(1, sizeof(SSurface));
    if (!s) {
        set_error("out of memory creating surface");
        return NULL;
    }
    s->format = format;
    s->w = width;
    s->h = height;
    s->pitch = pitch;
    s->pixels = pixels;
    s->flags = SDL_SURFACE_PREALLOCATED;
    return (SDL_Surface *)s;
}

void SDL_DestroySurface(SDL_Surface *surface) { free(surface); }

bool SDL_AddSurfaceAlternateImage(SDL_Surface *surface, SDL_Surface *image) {
    (void)surface;
    (void)image;
    return true;
}

static SDL_PixelFormatDetails g_pf_details;

const SDL_PixelFormatDetails *SDL_GetPixelFormatDetails(SDL_PixelFormat format) {
    memset(&g_pf_details, 0, sizeof g_pf_details);
    g_pf_details.format = format;
    switch (format) {
        case SDL_PIXELFORMAT_RGBA8888:
            g_pf_details.bits_per_pixel = 32;
            g_pf_details.bytes_per_pixel = 4;
            g_pf_details.Rmask = 0xFF000000u;
            g_pf_details.Gmask = 0x00FF0000u;
            g_pf_details.Bmask = 0x0000FF00u;
            g_pf_details.Amask = 0x000000FFu;
            g_pf_details.Rshift = 24;
            g_pf_details.Gshift = 16;
            g_pf_details.Bshift = 8;
            g_pf_details.Ashift = 0;
            g_pf_details.Rbits = g_pf_details.Gbits = g_pf_details.Bbits = g_pf_details.Abits = 8;
            break;
        case SDL_PIXELFORMAT_ABGR8888:
            g_pf_details.bits_per_pixel = 32;
            g_pf_details.bytes_per_pixel = 4;
            g_pf_details.Rmask = 0x000000FFu;
            g_pf_details.Gmask = 0x0000FF00u;
            g_pf_details.Bmask = 0x00FF0000u;
            g_pf_details.Amask = 0xFF000000u;
            g_pf_details.Rshift = 0;
            g_pf_details.Gshift = 8;
            g_pf_details.Bshift = 16;
            g_pf_details.Ashift = 24;
            g_pf_details.Rbits = g_pf_details.Gbits = g_pf_details.Bbits = g_pf_details.Abits = 8;
            break;
        case SDL_PIXELFORMAT_ARGB8888:
            g_pf_details.bits_per_pixel = 32;
            g_pf_details.bytes_per_pixel = 4;
            g_pf_details.Rmask = 0x00FF0000u;
            g_pf_details.Gmask = 0x0000FF00u;
            g_pf_details.Bmask = 0x000000FFu;
            g_pf_details.Amask = 0xFF000000u;
            g_pf_details.Rshift = 16;
            g_pf_details.Gshift = 8;
            g_pf_details.Bshift = 0;
            g_pf_details.Ashift = 24;
            g_pf_details.Rbits = g_pf_details.Gbits = g_pf_details.Bbits = g_pf_details.Abits = 8;
            break;
        case SDL_PIXELFORMAT_XRGB8888:
        case SDL_PIXELFORMAT_RGBX8888:
            g_pf_details.bits_per_pixel = 32;
            g_pf_details.bytes_per_pixel = 4;
            g_pf_details.Rmask = (format == SDL_PIXELFORMAT_XRGB8888) ? 0x00FF0000u : 0xFF000000u;
            g_pf_details.Gmask = 0x0000FF00u;
            g_pf_details.Bmask = (format == SDL_PIXELFORMAT_XRGB8888) ? 0x000000FFu : 0x0000FF00u;
            g_pf_details.Rbits = g_pf_details.Gbits = g_pf_details.Bbits = 8;
            g_pf_details.Rshift = 16;
            g_pf_details.Gshift = 8;
            g_pf_details.Bshift = 0;
            break;
        default:
            break;
    }
    return &g_pf_details;
}

/* ---- GL / EGL ---- */
static EGLDisplay g_egl_dpy = EGL_NO_DISPLAY;
static EGLConfig g_egl_cfg;
static EGLSurface g_egl_surf = EGL_NO_SURFACE;
static EGLContext g_egl_ctx = EGL_NO_CONTEXT;
static bool g_gl_loaded;
static int g_gl_attr[64];

static void gl_attr_defaults(void) {
    for (int i = 0; i < 64; i++) g_gl_attr[i] = 0;
    g_gl_attr[SDL_GL_RED_SIZE] = 8;
    g_gl_attr[SDL_GL_GREEN_SIZE] = 8;
    g_gl_attr[SDL_GL_BLUE_SIZE] = 8;
    g_gl_attr[SDL_GL_ALPHA_SIZE] = 8;
    g_gl_attr[SDL_GL_DEPTH_SIZE] = 24;
    g_gl_attr[SDL_GL_STENCIL_SIZE] = 8;
    g_gl_attr[SDL_GL_DOUBLEBUFFER] = 1;
    g_gl_attr[SDL_GL_CONTEXT_MAJOR_VERSION] = 3;
    g_gl_attr[SDL_GL_CONTEXT_MINOR_VERSION] = 3;
    g_gl_attr[SDL_GL_CONTEXT_PROFILE_MASK] = SDL_GL_CONTEXT_PROFILE_CORE;
}

bool SDL_GL_LoadLibrary(const char *path) {
    (void)path;
    if (g_gl_loaded) return true;
    load_runtime_env();
    if (!g_start_ns) g_start_ns = mono_ns();
    slog("[sdl] GL_LoadLibrary enter (build 2)\n");
    slog("[sdl] eglGetDisplay enter\n");
    g_egl_dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    slog("[sdl] eglGetDisplay -> %p\n", (void *)g_egl_dpy);
    if (g_egl_dpy == EGL_NO_DISPLAY) {
        set_error("eglGetDisplay failed");
        slog("[sdl] eglGetDisplay failed\n");
        return false;
    }
    EGLint emaj = 0, emin = 0;
    slog("[sdl] eglInitialize enter\n");
    EGLBoolean init_ok = eglInitialize(g_egl_dpy, &emaj, &emin);
    slog("[sdl] eglInitialize -> %d err=0x%x ver=%d.%d\n", (int)init_ok,
         (int)eglGetError(), (int)emaj, (int)emin);
    if (!init_ok) {
        set_error("eglInitialize failed 0x%x", eglGetError());
        slog("[sdl] eglInitialize failed 0x%x\n", eglGetError());
        return false;
    }
    slog("[sdl] eglQueryString enter\n");
    const char *vendor = eglQueryString(g_egl_dpy, EGL_VENDOR);
    const char *version = eglQueryString(g_egl_dpy, EGL_VERSION);
    const char *apis = eglQueryString(g_egl_dpy, EGL_CLIENT_APIS);
    slog("[sdl] EGL %d.%d vendor=%s version=%s apis=%s\n", (int)emaj, (int)emin,
         vendor ? vendor : "?", version ? version : "?", apis ? apis : "?");
    slog("[sdl] eglBindAPI enter\n");
    EGLBoolean bind_ok = eglBindAPI(EGL_OPENGL_API);
    slog("[sdl] eglBindAPI OpenGL -> %d err=0x%x\n", (int)bind_ok, (int)eglGetError());
    if (!bind_ok) {
        set_error("eglBindAPI(OpenGL) failed 0x%x", eglGetError());
        slog("[sdl] eglBindAPI OpenGL failed 0x%x (client apis=%s)\n", eglGetError(),
             apis ? apis : "?");
        return false;
    }
    static const EGLint cfg_attrs[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        EGL_DEPTH_SIZE, 24,
        EGL_NONE,
    };
    EGLint n = 0;
    slog("[sdl] eglChooseConfig enter\n");
    EGLBoolean cfg_ok = eglChooseConfig(g_egl_dpy, cfg_attrs, &g_egl_cfg, 1, &n);
    slog("[sdl] eglChooseConfig -> %d n=%d err=0x%x\n", (int)cfg_ok, (int)n,
         (int)eglGetError());
    if (!cfg_ok || n < 1) {
        set_error("eglChooseConfig failed (n=%d err=0x%x)", (int)n, eglGetError());
        slog("[sdl] eglChooseConfig failed n=%d err=0x%x\n", (int)n, eglGetError());
        return false;
    }
    slog("[sdl] EGL config ok\n");
    g_gl_loaded = true;
    return true;
}

void SDL_GL_UnloadLibrary(void) { /* keep the EGL display alive for the process */ }

static bool ensure_egl_surface(void) {
    if (g_egl_surf != EGL_NO_SURFACE) return true;
    g_egl_surf = eglCreateWindowSurface(g_egl_dpy, g_egl_cfg, (EGLNativeWindowType)1, NULL);
    if (g_egl_surf == EGL_NO_SURFACE) {
        set_error("eglCreateWindowSurface failed 0x%x", eglGetError());
        slog("[sdl] eglCreateWindowSurface failed 0x%x\n", eglGetError());
        return false;
    }
    EGLint sw = 0, sh = 0;
    eglQuerySurface(g_egl_dpy, g_egl_surf, EGL_WIDTH, &sw);
    eglQuerySurface(g_egl_dpy, g_egl_surf, EGL_HEIGHT, &sh);
    slog("[sdl] EGL surface %dx%d\n", (int)sw, (int)sh);
    return true;
}

bool SDL_GL_SetAttribute(SDL_GLAttr attr, int value) {
    if ((unsigned)attr < 64) g_gl_attr[attr] = value;
    return true;
}

bool SDL_GL_GetAttribute(SDL_GLAttr attr, int *value) {
    if (!value) return false;
    int v = 0;
    if ((unsigned)attr < 64) v = g_gl_attr[attr];
    if (attr == SDL_GL_CONTEXT_MAJOR_VERSION && v == 0) v = 3;
    if (attr == SDL_GL_CONTEXT_MINOR_VERSION && v == 0) v = 3;
    if (attr == SDL_GL_CONTEXT_PROFILE_MASK && v == 0) v = SDL_GL_CONTEXT_PROFILE_CORE;
    *value = v;
    return true;
}

SDL_GLContext SDL_GL_CreateContext(SDL_Window *window) {
    if (!g_gl_loaded) {
        if (!SDL_GL_LoadLibrary(NULL)) return NULL;
    }
    if (!ensure_egl_surface()) return NULL;
    EGLint major = g_gl_attr[SDL_GL_CONTEXT_MAJOR_VERSION];
    EGLint minor = g_gl_attr[SDL_GL_CONTEXT_MINOR_VERSION];
    EGLint profile = g_gl_attr[SDL_GL_CONTEXT_PROFILE_MASK];
    /* gl_attr_defaults() seeds 3.3/core; explicit 0 is meaningful (legacy
     * GLFW clients such as Minecraft 1.16.5 request OpenGL 2.0 with the
     * GLFW_OPENGL_ANY_PROFILE profile). */
    if (major <= 0) major = 3;
    if (minor < 0) minor = 3;
    EGLint attrs[16];
    int n = 0;
    attrs[n++] = EGL_CONTEXT_MAJOR_VERSION;
    attrs[n++] = major;
    attrs[n++] = EGL_CONTEXT_MINOR_VERSION;
    attrs[n++] = minor;
    if (profile == SDL_GL_CONTEXT_PROFILE_CORE ||
        profile == SDL_GL_CONTEXT_PROFILE_COMPATIBILITY) {
        attrs[n++] = EGL_CONTEXT_OPENGL_PROFILE_MASK;
        attrs[n++] = (profile == SDL_GL_CONTEXT_PROFILE_CORE)
                         ? EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT
                         : EGL_CONTEXT_OPENGL_COMPATIBILITY_PROFILE_BIT;
    }
    attrs[n++] = EGL_NONE;
    EGLContext ctx = eglCreateContext(g_egl_dpy, g_egl_cfg, EGL_NO_CONTEXT, attrs);
    if (ctx == EGL_NO_CONTEXT) {
        set_error("eglCreateContext(%d.%d) failed 0x%x", (int)major, (int)minor, eglGetError());
        slog("[sdl] eglCreateContext(%d.%d profile=%d) failed 0x%x\n", (int)major, (int)minor, (int)profile, eglGetError());
        return NULL;
    }
    slog("[sdl] eglCreateContext(%d.%d profile=%d) -> %p\n", (int)major, (int)minor, (int)profile, (void *)ctx);
    if (!eglMakeCurrent(g_egl_dpy, g_egl_surf, g_egl_surf, ctx)) {
        slog("[sdl] eglMakeCurrent after create failed 0x%x\n", eglGetError());
    }
    g_egl_ctx = ctx;
    g_gl_window = as_win(window);
    return (SDL_GLContext)ctx;
}

bool SDL_GL_MakeCurrent(SDL_Window *window, SDL_GLContext context) {
    if (!g_gl_loaded || g_egl_dpy == EGL_NO_DISPLAY) return false;
    if (!window || !context) {
        if (!eglMakeCurrent(g_egl_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT)) {
            slog("[sdl] eglMakeCurrent(NULL) failed 0x%x\n", eglGetError());
            return false;
        }
        g_gl_window = NULL;
        return true;
    }
    if (!ensure_egl_surface()) return false;
    if (!eglMakeCurrent(g_egl_dpy, g_egl_surf, g_egl_surf, (EGLContext)context)) {
        set_error("eglMakeCurrent failed 0x%x", eglGetError());
        slog("[sdl] eglMakeCurrent failed 0x%x\n", eglGetError());
        return false;
    }
    g_gl_window = as_win(window);
    return true;
}

bool SDL_GL_DestroyContext(SDL_GLContext context) {
    if (!context) return true;
    EGLContext ctx = (EGLContext)context;
    if (ctx == g_egl_ctx) {
        eglMakeCurrent(g_egl_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        g_egl_ctx = EGL_NO_CONTEXT;
    }
    eglDestroyContext(g_egl_dpy, ctx);
    return true;
}

SDL_FunctionPointer SDL_GL_GetProcAddress(const char *proc) {
    if (!proc) return NULL;
    if (g_egl_dpy == EGL_NO_DISPLAY) {
        if (!g_gl_loaded && !SDL_GL_LoadLibrary(NULL)) return NULL;
    }
    return (SDL_FunctionPointer)eglGetProcAddress(proc);
}

bool SDL_GL_SetSwapInterval(int interval) {
    if (!g_gl_loaded || g_egl_dpy == EGL_NO_DISPLAY) return false;
    return eglSwapInterval(g_egl_dpy, interval) == EGL_TRUE;
}

static void (*g_self_cursor_fn)(int, int, int);
static void draw_software_cursor(void);
static void ensure_self_cursor_hook(void);

bool SDL_GL_SwapWindow(SDL_Window *window) {
    (void)window;
    if (!g_gl_loaded || g_egl_dpy == EGL_NO_DISPLAY || g_egl_surf == EGL_NO_SURFACE) return false;
    ensure_self_cursor_hook();
    /* The zink/kopper GL path still presents through RADV's Orbis WSI, which
     * draws the cursor into the scanout image when tessel_vk_cursor_state is
     * available.  Only use the GL overlay as a fallback: drawing both leaves a
     * second cursor at the WSI's default position. */
    if (!g_self_cursor_fn) draw_software_cursor();
    if (!eglSwapBuffers(g_egl_dpy, g_egl_surf)) {
        set_error("eglSwapBuffers failed 0x%x", eglGetError());
        return false;
    }
    return true;
}

/* ---- event queue ---- */
#define EVQ_SIZE 256
static SDL_Event g_evq[EVQ_SIZE];
static int g_evq_head, g_evq_tail, g_evq_count;

static bool is_release_event(const SDL_Event *ev) {
    return ev->type == SDL_EVENT_KEY_UP || ev->type == SDL_EVENT_MOUSE_BUTTON_UP;
}

static bool is_droppable_motion_event(const SDL_Event *ev) {
    return ev->type == SDL_EVENT_MOUSE_MOTION || ev->type == SDL_EVENT_MOUSE_WHEEL;
}

static void evq_remove_at(int idx) {
    for (int i = idx; i < g_evq_count - 1; i++) {
        int dst = (g_evq_head + i) % EVQ_SIZE;
        int src = (g_evq_head + i + 1) % EVQ_SIZE;
        g_evq[dst] = g_evq[src];
    }
    g_evq_tail = (g_evq_tail + EVQ_SIZE - 1) % EVQ_SIZE;
    g_evq_count--;
}

static void push_event(const SDL_Event *ev) {
    if (g_evq_count >= EVQ_SIZE) {
        /* Coalesce consecutive mouse motion so a full queue keeps relative
         * deltas, and prefer dropping motion/wheel over key/button releases. */
        if (ev->type == SDL_EVENT_MOUSE_MOTION && g_evq_count > 0) {
            int last = (g_evq_tail + EVQ_SIZE - 1) % EVQ_SIZE;
            if (g_evq[last].type == SDL_EVENT_MOUSE_MOTION) {
                SDL_Event *m = &g_evq[last];
                m->motion.xrel += ev->motion.xrel;
                m->motion.yrel += ev->motion.yrel;
                m->motion.x = ev->motion.x;
                m->motion.y = ev->motion.y;
                m->motion.state = ev->motion.state;
                m->common.timestamp = ev->common.timestamp;
                return;
            }
        }
        int drop = -1;
        for (int i = 0; i < g_evq_count; i++) {
            int idx = (g_evq_head + i) % EVQ_SIZE;
            if (is_droppable_motion_event(&g_evq[idx])) { drop = i; break; }
        }
        if (drop < 0 && is_release_event(ev)) {
            for (int i = 0; i < g_evq_count; i++) {
                int idx = (g_evq_head + i) % EVQ_SIZE;
                if (!is_release_event(&g_evq[idx])) { drop = i; break; }
            }
        }
        if (drop >= 0) evq_remove_at(drop);
        else return;
    }
    g_evq[g_evq_tail] = *ev;
    g_evq_tail = (g_evq_tail + 1) % EVQ_SIZE;
    g_evq_count++;
}

static void queue_window_size_events(Uint32 window_id, int old_w, int old_h,
                                      int new_w, int new_h) {
    if (new_w <= 0 || new_h <= 0) return;
    if (new_w == old_w && new_h == old_h) return;
    SDL_Event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = SDL_EVENT_WINDOW_RESIZED;
    ev.window.timestamp = SDL_GetTicksNS();
    ev.window.windowID = window_id;
    ev.window.data1 = new_w;
    ev.window.data2 = new_h;
    push_event(&ev);
    memset(&ev, 0, sizeof ev);
    ev.type = SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED;
    ev.window.timestamp = SDL_GetTicksNS();
    ev.window.windowID = window_id;
    ev.window.data1 = new_w;
    ev.window.data2 = new_h;
    push_event(&ev);
}

static bool pop_event(SDL_Event *ev) {
    if (g_evq_count <= 0) return false;
    if (ev) *ev = g_evq[g_evq_head];
    g_evq_head = (g_evq_head + 1) % EVQ_SIZE;
    g_evq_count--;
    return true;
}

void SDL_FlushEvents(Uint32 minType, Uint32 maxType) {
    int n = g_evq_count;
    for (int i = 0; i < n; i++) {
        SDL_Event ev;
        if (!pop_event(&ev)) break;
        if (ev.type < minType || ev.type > maxType) push_event(&ev);
    }
}

/* ---- optional USB keyboard/mouse (public PS4 sysmodules) ---- */
/* OpenOrbis ships sceKeyboard types/prototypes but only void placeholders for
 * libSceMouse, so declare the public mouse ABI here (40-byte data records,
 * 8-byte open param; matching the PS4 system library layout). */
typedef struct TesselMouseOpenParam {
    uint8_t behaviorFlag; /* 0x00 normal, 0x01 merge all mice */
    uint8_t reserved[7];
} TesselMouseOpenParam;

typedef struct TesselMouseData {
    uint64_t timestamp;
    uint8_t connected;
    uint8_t pad[3];
    uint32_t buttons; /* bit0 left, bit1 right, bit2 wheel press */
    int32_t xAxis;
    int32_t yAxis;
    int32_t wheel;
    int32_t tilt;
    uint8_t reserved[8];
} TesselMouseData;

extern int32_t sceMouseInit(void);
extern int32_t sceMouseOpen(int32_t userID, int32_t type, int32_t index,
                            const TesselMouseOpenParam *param);
extern int32_t sceMouseRead(int32_t handle, TesselMouseData *data, int32_t num);
extern int32_t sceMouseClose(int32_t handle);

/* SDL_EVENT_KEY_* source id for USB HID keys; the GLFW shim uses this to skip
 * its pad-style char synthesis because USB text arrives as SDL_EVENT_TEXT_INPUT. */
#define TESSEL_USB_KEY_SRC 2

/* ---- input ---- */
static bool g_keys[SDL_SCANCODE_COUNT];      /* effective (pad or USB) */
static bool g_pad_keys[SDL_SCANCODE_COUNT];  /* pad/synthetic-key source */
static bool g_usb_keys[SDL_SCANCODE_COUNT];  /* USB keyboard source */
static SDL_Keymod g_modstate;
static Uint32 g_mouse_buttons;      /* effective SDL masks: 1 left, 2 middle, 4 right */
static Uint32 g_pad_mouse_buttons;  /* pad source */
static Uint32 g_usb_mouse_buttons;  /* USB mouse source */
static bool g_relative_mouse;
static bool g_text_input_active;
static bool g_manual_ime_request;
static bool g_ime_running;
static bool g_ime_pending;
static bool g_ime_needs_neutral;
/* Opt-in chat/command IME confirm mode (controls.cfg ime_chat_confirm=1).
 * All of this stays dormant with the default-off setting so the confirmed
 * IME and pad paths are unchanged. */
#define CHAT_ENTRY_HINT_NS (1000000000ull)
#define CHAT_CONFIRM_TIMEOUT_NS (120ull * 1000000000ull)
static Uint64 g_chat_entry_hint_ns;
static bool g_ime_chat_confirm;
static bool g_chat_confirm_active;
static Uint64 g_chat_confirm_ns;
static bool p_chat_r2, p_chat_r3;
/* Menu click -> text-field probe.  Legacy GLFW Minecraft clients have no
 * text-input-start API; after a Cross click in menu/cursor mode we send the
 * focused EditBox's Ctrl+A/C selection/copy, and if Minecraft calls the
 * clipboard (even for an empty field) we open the IME via SDL_StartTextInput.
 * This lets clicking Add Server's address or a world-name field pop the PS4
 * keyboard automatically. */
static Uint64 g_menu_probe_due_ns;
static bool g_menu_probe_active;
static bool g_menu_probe_changed;
static Uint64 g_menu_probe_start_ns;
static char *g_clipboard;
static int g_pad_fd = -1;
static bool g_pad_tried;
static OrbisPadData g_pad;
static bool g_pad_left_down, g_pad_right_down;
static Uint64 g_last_pump;
static Uint64 g_pad_last_ns;
static SDL_Cursor *g_cursor;
static bool g_cursor_visible = true;
/* Exported by libvulkan's Orbis WSI; draws the in-menu software cursor into the
 * linear swapchain image because the Vulkan path has no GL swap hook. */
static void (*g_vk_cursor_state_fn)(int, int, int);
/* In the legacy GL path the executing WSI is the copy linked into this PRX. */
static bool g_self_cursor_tried;

/* Launcher-written controls.cfg options. */
typedef struct {
    int look_sensitivity; /* 0 low, 1 normal, 2 high */
    int invert_y;
    int sprint_toggle;
    int swap_triggers;
    int swap_face;
    int deadzone;         /* 0 small, 1 normal, 2 large */
    int ime_chat_confirm; /* 0 default, 1 keep chat open for suggestions */
    int mouse_keyboard;   /* 0 off (default), 1 USB mouse/keyboard enabled */
    int mouse_sensitivity;/* 0 low, 1 normal, 2 high */
} PadControls;
static PadControls g_ctl = {1, 0, 0, 0, 0, 1, 0, 0, 1};
static bool g_ctl_loaded;
static bool g_sprint_toggle_on;

/* Reassignable controller button mappings (controls.cfg menu_* / game_* keys).
 * Action ids and key names mirror src/controls.h; defaults stay identical to
 * the historical fixed layout, including swap_triggers / swap_face. Protected
 * essential actions are listed first in each table, use exclusive buttons, and
 * win duplicate conflict resolution (first action in table order wins). */
enum {
    PAD_BTN_CROSS = 0,
    PAD_BTN_CIRCLE,
    PAD_BTN_SQUARE,
    PAD_BTN_TRIANGLE,
    PAD_BTN_UP,
    PAD_BTN_DOWN,
    PAD_BTN_LEFT,
    PAD_BTN_RIGHT,
    PAD_BTN_L1,
    PAD_BTN_R1,
    PAD_BTN_L2,
    PAD_BTN_R2,
    PAD_BTN_L3,
    PAD_BTN_R3,
    PAD_BTN_OPTIONS,
    PAD_BTN_TOUCHPAD,
    PAD_BTN_COUNT
};

enum { PAD_BIND_MENU = 0, PAD_BIND_GAME = 1, PAD_BIND_PROFILE_COUNT };

enum {
    PAD_M_CLICK = 0,
    PAD_M_BACK,
    PAD_M_IME,
    PAD_M_SECONDARY,
    PAD_M_CURSOR_UP,
    PAD_M_CURSOR_DOWN,
    PAD_M_CURSOR_LEFT,
    PAD_M_CURSOR_RIGHT,
    PAD_M_QUICK_MOVE,
    PAD_M_INVENTORY,
    PAD_M_OFFHAND,
    PAD_M_SCROLL_UP,
    PAD_M_SCROLL_DOWN,
    PAD_M_CHAT_TAB,
    PAD_M_CHAT_SEND,
    PAD_M_ACTION_COUNT
};

enum {
    PAD_G_PAUSE = 0,
    PAD_G_ATTACK,
    PAD_G_USE,
    PAD_G_JUMP,
    PAD_G_SNEAK,
    PAD_G_INVENTORY,
    PAD_G_OFFHAND,
    PAD_G_PICK_BLOCK,
    PAD_G_DROP,
    PAD_G_CHAT,
    PAD_G_PERSPECTIVE,
    PAD_G_SPRINT,
    PAD_G_DEBUG,
    PAD_G_TAB,
    PAD_G_SCROLL_UP,
    PAD_G_SCROLL_DOWN,
    PAD_G_ACTION_COUNT
};

static const char *const k_pad_button_names[PAD_BTN_COUNT] = {
    "cross", "circle", "square", "triangle",
    "up", "down", "left", "right",
    "l1", "r1", "l2", "r2",
    "l3", "r3", "options", "touchpad",
};

static const char *const k_pad_menu_keys[PAD_M_ACTION_COUNT] = {
    "menu_click", "menu_back", "menu_keyboard", "menu_secondary",
    "menu_cursor_up", "menu_cursor_down", "menu_cursor_left",
    "menu_cursor_right", "menu_quick_move", "menu_inventory",
    "menu_offhand", "menu_scroll_up", "menu_scroll_down",
    "menu_chat_tab", "menu_chat_send",
};

static const char *const k_pad_game_keys[PAD_G_ACTION_COUNT] = {
    "game_pause", "game_attack", "game_use", "game_jump", "game_sneak",
    "game_inventory", "game_offhand", "game_pick_block", "game_drop",
    "game_chat", "game_perspective", "game_sprint", "game_debug",
    "game_tab", "game_scroll_up", "game_scroll_down",
};

static int g_pad_bind_over[PAD_BIND_PROFILE_COUNT][16];
static int g_pad_menu_bind[PAD_M_ACTION_COUNT];
static int g_pad_game_bind[PAD_G_ACTION_COUNT];
static bool g_pad_mode_reset;

/* Pad action edge trackers and repeat timers (reset when input is released
 * so a held/remapped button cannot stay latched or miss a key press across
 * mode/IME transitions). */
static bool p_cross, p_circle, p_square, p_triangle, p_options;
static bool p_up, p_down, p_left, p_right, p_l1, p_r1, p_l2;
static bool p_l3, p_r3, p_touch, p_menu_cross;
static Uint64 l1_repeat_ns, r1_repeat_ns;

static void reset_pad_edges(void) {
    p_cross = p_circle = p_square = p_triangle = p_options = false;
    p_up = p_down = p_left = p_right = p_l1 = p_r1 = p_l2 = false;
    p_l3 = p_r3 = p_touch = p_menu_cross = false;
    l1_repeat_ns = r1_repeat_ns = 0;
    g_menu_probe_due_ns = 0;
    g_menu_probe_active = false;
    g_menu_probe_changed = false;
    p_chat_r2 = p_chat_r3 = false;
}

static char *ctl_trim(char *s) {
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' ||
                     s[n - 1] == '\r' || s[n - 1] == '\n'))
        s[--n] = '\0';
    return s;
}

static int ctl_tristate(const char *v, const char *lo, const char *hi, int def) {
    if (strcmp(v, lo) == 0 || strcmp(v, "0") == 0) return 0;
    if (strcmp(v, "1") == 0 || strcmp(v, "normal") == 0) return 1;
    if (strcmp(v, hi) == 0 || strcmp(v, "2") == 0) return 2;
    return def;
}

static int pad_binding_count(int profile) {
    if (profile == PAD_BIND_MENU) return PAD_M_ACTION_COUNT;
    if (profile == PAD_BIND_GAME) return PAD_G_ACTION_COUNT;
    return 0;
}

static bool pad_action_protected(int profile, int action) {
    if (profile == PAD_BIND_MENU)
        return action >= PAD_M_CLICK && action <= PAD_M_SECONDARY;
    if (profile == PAD_BIND_GAME)
        return action >= PAD_G_PAUSE && action <= PAD_G_USE;
    return false;
}

static int pad_default_binding(int profile, int action) {
    bool swap_face = g_ctl.swap_face != 0;
    bool swap_triggers = g_ctl.swap_triggers != 0;
    if (profile == PAD_BIND_MENU) {
        switch (action) {
        case PAD_M_CLICK: return PAD_BTN_CROSS;
        case PAD_M_BACK: return PAD_BTN_OPTIONS;
        case PAD_M_IME: return PAD_BTN_TOUCHPAD;
        case PAD_M_SECONDARY: return PAD_BTN_CIRCLE;
        case PAD_M_CURSOR_UP: return PAD_BTN_UP;
        case PAD_M_CURSOR_DOWN: return PAD_BTN_DOWN;
        case PAD_M_CURSOR_LEFT: return PAD_BTN_LEFT;
        case PAD_M_CURSOR_RIGHT: return PAD_BTN_RIGHT;
        case PAD_M_QUICK_MOVE: return PAD_BTN_L2;
        case PAD_M_INVENTORY: return swap_face ? PAD_BTN_SQUARE : PAD_BTN_TRIANGLE;
        case PAD_M_OFFHAND: return swap_face ? PAD_BTN_TRIANGLE : PAD_BTN_SQUARE;
        case PAD_M_SCROLL_UP: return PAD_BTN_L1;
        case PAD_M_SCROLL_DOWN: return PAD_BTN_R1;
        case PAD_M_CHAT_TAB: return PAD_BTN_R3;
        case PAD_M_CHAT_SEND: return PAD_BTN_R2;
        default: return PAD_BTN_CROSS;
        }
    }
    if (profile == PAD_BIND_GAME) {
        switch (action) {
        case PAD_G_PAUSE: return PAD_BTN_OPTIONS;
        case PAD_G_ATTACK: return swap_triggers ? PAD_BTN_L2 : PAD_BTN_R2;
        case PAD_G_USE: return swap_triggers ? PAD_BTN_R2 : PAD_BTN_L2;
        case PAD_G_JUMP: return PAD_BTN_CROSS;
        case PAD_G_SNEAK: return PAD_BTN_CIRCLE;
        case PAD_G_INVENTORY: return swap_face ? PAD_BTN_SQUARE : PAD_BTN_TRIANGLE;
        case PAD_G_OFFHAND: return swap_face ? PAD_BTN_TRIANGLE : PAD_BTN_SQUARE;
        case PAD_G_PICK_BLOCK: return PAD_BTN_LEFT;
        case PAD_G_DROP: return PAD_BTN_DOWN;
        case PAD_G_CHAT: return PAD_BTN_RIGHT;
        case PAD_G_PERSPECTIVE: return PAD_BTN_UP;
        case PAD_G_SPRINT: return PAD_BTN_L3;
        case PAD_G_DEBUG: return PAD_BTN_R3;
        case PAD_G_TAB: return PAD_BTN_TOUCHPAD;
        case PAD_G_SCROLL_UP: return PAD_BTN_L1;
        case PAD_G_SCROLL_DOWN: return PAD_BTN_R1;
        default: return PAD_BTN_CROSS;
        }
    }
    return PAD_BTN_CROSS;
}

static int pad_button_from_name(const char *name) {
    if (!name) return -1;
    for (int i = 0; i < PAD_BTN_COUNT; i++)
        if (strcmp(name, k_pad_button_names[i]) == 0) return i;
    return -1;
}

static bool pad_bind_key_lookup(const char *key, int *profile, int *action) {
    if (!key || !profile || !action) return false;
    for (int a = 0; a < PAD_M_ACTION_COUNT; a++) {
        if (strcmp(key, k_pad_menu_keys[a]) == 0) {
            *profile = PAD_BIND_MENU;
            *action = a;
            return true;
        }
    }
    for (int a = 0; a < PAD_G_ACTION_COUNT; a++) {
        if (strcmp(key, k_pad_game_keys[a]) == 0) {
            *profile = PAD_BIND_GAME;
            *action = a;
            return true;
        }
    }
    return false;
}

static void pad_finalize_bindings(void) {
    for (int profile = 0; profile < PAD_BIND_PROFILE_COUNT; profile++) {
        int n = pad_binding_count(profile);
        int *over = g_pad_bind_over[profile];
        int *out = profile == PAD_BIND_MENU ? g_pad_menu_bind : g_pad_game_bind;
        for (int a = 0; a < n; a++) {
            if (over[a] >= PAD_BTN_COUNT) over[a] = -1;
            out[a] = over[a] >= 0 ? over[a] : pad_default_binding(profile, a);
        }
        bool protected_conflict = false;
        for (int i = 0; i < n && !protected_conflict; i++) {
            if (!pad_action_protected(profile, i)) continue;
            for (int j = i + 1; j < n; j++) {
                if (!pad_action_protected(profile, j)) continue;
                if (out[i] == out[j]) {
                    protected_conflict = true;
                    break;
                }
            }
        }
        if (protected_conflict) {
            for (int a = 0; a < n; a++) {
                if (!pad_action_protected(profile, a)) continue;
                over[a] = -1;
                out[a] = pad_default_binding(profile, a);
            }
        }
        for (int i = 0; i < n; i++) {
            int dupes = 0;
            for (int j = 0; j < n; j++)
                if (j != i && out[j] == out[i]) dupes++;
            if (dupes > 0 && i < 16) {
                /* First action in table order wins; log once per duplicate
                 * button when verbose diagnostics are enabled. */
                bool seen = false;
                for (int k = 0; k < i; k++)
                    if (out[k] == out[i]) seen = true;
                if (!seen && out[i] >= 0 && out[i] < PAD_BTN_COUNT)
                    slog("[sdl] controls bindings: profile=%d button=%s shared action=%s (first listed wins)\n",
                         profile, k_pad_button_names[out[i]],
                         profile == PAD_BIND_MENU ? k_pad_menu_keys[i]
                                                  : k_pad_game_keys[i]);
            }
        }
    }
    int custom = 0;
    for (int profile = 0; profile < PAD_BIND_PROFILE_COUNT; profile++)
        for (int a = 0; a < pad_binding_count(profile); a++)
            if (g_pad_bind_over[profile][a] >= 0) custom++;
    slog("[sdl] controls bindings: menu=%d game=%d custom=%d\n",
         PAD_M_ACTION_COUNT, PAD_G_ACTION_COUNT, custom);
}

static void load_pad_controls(void) {
    if (g_ctl_loaded) return;
    g_ctl_loaded = true;
    for (int profile = 0; profile < PAD_BIND_PROFILE_COUNT; profile++)
        for (int a = 0; a < 16; a++) g_pad_bind_over[profile][a] = -1;
    int fd = sceKernelOpen("/data/tessel/controls.cfg", 0, 0);
    if (fd >= 0) {
        char buf[2048];
        size_t n = sceKernelRead(fd, buf, sizeof(buf) - 1);
        sceKernelClose(fd);
        if (n > 0 && n < sizeof(buf)) {
            buf[n] = '\0';
            char *line = buf;
            while (line && *line) {
                char *end = line;
                while (*end && *end != '\n' && *end != '\r') end++;
                char saved = *end;
                *end = '\0';
                char *eq = strchr(line, '=');
                if (eq) {
                    *eq = '\0';
                    char *key = ctl_trim(line);
                    char *val = ctl_trim(eq + 1);
                    if (strcmp(key, "look_sensitivity") == 0)
                        g_ctl.look_sensitivity = ctl_tristate(val, "low", "high", 1);
                    else if (strcmp(key, "invert_y") == 0)
                        g_ctl.invert_y = (strcmp(val, "1") == 0 || strcmp(val, "on") == 0) ? 1 : 0;
                    else if (strcmp(key, "sprint_toggle") == 0)
                        g_ctl.sprint_toggle = (strcmp(val, "1") == 0 || strcmp(val, "on") == 0) ? 1 : 0;
                    else if (strcmp(key, "swap_triggers") == 0)
                        g_ctl.swap_triggers = (strcmp(val, "1") == 0 || strcmp(val, "on") == 0) ? 1 : 0;
                    else if (strcmp(key, "swap_face") == 0)
                        g_ctl.swap_face = (strcmp(val, "1") == 0 || strcmp(val, "on") == 0) ? 1 : 0;
                    else if (strcmp(key, "deadzone") == 0)
                        g_ctl.deadzone = ctl_tristate(val, "small", "large", 1);
                    else if (strcmp(key, "ime_chat_confirm") == 0)
                        g_ctl.ime_chat_confirm =
                            (strcmp(val, "1") == 0 || strcmp(val, "on") == 0) ? 1 : 0;
                    else if (strcmp(key, "mouse_keyboard") == 0)
                        g_ctl.mouse_keyboard =
                            (strcmp(val, "1") == 0 || strcmp(val, "on") == 0) ? 1 : 0;
                    else if (strcmp(key, "mouse_sensitivity") == 0)
                        g_ctl.mouse_sensitivity = ctl_tristate(val, "low", "high", 1);
                    else {
                        int profile = 0, action = 0;
                        if (pad_bind_key_lookup(key, &profile, &action)) {
                            int btn = pad_button_from_name(val);
                            if (btn >= 0) g_pad_bind_over[profile][action] = btn;
                        }
                    }
                }
                if (!saved) break;
                line = end + 1;
            }
            slog("[sdl] controls: look=%d invert=%d sprint_toggle=%d swap_triggers=%d swap_face=%d deadzone=%d ime_chat_confirm=%d mouse_keyboard=%d mouse_sensitivity=%d\n",
                 g_ctl.look_sensitivity, g_ctl.invert_y, g_ctl.sprint_toggle,
                 g_ctl.swap_triggers, g_ctl.swap_face, g_ctl.deadzone,
                 g_ctl.ime_chat_confirm, g_ctl.mouse_keyboard,
                 g_ctl.mouse_sensitivity);
        }
    }
    pad_finalize_bindings();
}

static void resolve_pad_actions(int profile, const bool raw[PAD_BTN_COUNT],
                                bool *act) {
    const int *binds = profile == PAD_BIND_MENU ? g_pad_menu_bind
                                                : g_pad_game_bind;
    int n = pad_binding_count(profile);
    bool used[PAD_BTN_COUNT];
    memset(used, 0, sizeof used);
    for (int a = 0; a < n; a++) {
        int btn = binds[a];
        if (btn < 0 || btn >= PAD_BTN_COUNT || used[btn]) {
            act[a] = false;
            continue;
        }
        used[btn] = true;
        act[a] = raw[btn];
    }
}

static void set_key(SDL_Scancode sc, bool down);
static void chat_confirm_clear(void);

static void ensure_self_cursor_hook(void) {
    if (g_self_cursor_tried) return;
    g_self_cursor_tried = true;
    OrbisKernelModule mods[128];
    size_t avail = 0;
    if (sceKernelGetModuleList(mods, 128, &avail) < 0) return;
    size_t n = avail < 128 ? avail : 128;
    for (size_t i = 0; i < n; i++) {
        OrbisKernelModuleInfo info;
        memset(&info, 0, sizeof(info));
        info.size = sizeof(info);
        if (sceKernelGetModuleInfo(mods[i], &info) < 0) continue;
        info.name[sizeof(info.name) - 1] = '\0';
        if (strstr(info.name, "libSDL3") == NULL) continue;
        void *cp = NULL;
        if (sceKernelDlsym((int32_t)mods[i], "tessel_vk_cursor_state", &cp) == 0 && cp) {
            memcpy(&g_self_cursor_fn, &cp, sizeof(cp));
            slog("[sdl] self WSI cursor hook ready mod=0x%08x name=%s\n",
                 (unsigned)(int32_t)mods[i], info.name);
        } else {
            slog("[sdl] self WSI cursor hook unavailable in %s\n", info.name);
        }
        return;
    }
    slog("[sdl] self WSI cursor hook: libSDL3 module not found among %llu modules\n",
         (unsigned long long)n);
}

static void sync_vk_cursor_state(void) {
    ensure_self_cursor_hook();
    int x = (int)(g_mouse_x + 0.5f);
    int y = (int)(g_mouse_y + 0.5f);
    int visible = (g_cursor_visible && !g_relative_mouse && !g_ime_running &&
                   !g_ime_pending) ? 1 : 0;
    if (g_self_cursor_fn) g_self_cursor_fn(x, y, visible);
    if (g_vk_cursor_state_fn) g_vk_cursor_state_fn(x, y, visible);
}

static Uint32 input_window_id(void) {
    if (g_input_win && g_input_win->alive) return g_input_win->id;
    if (g_main_win && g_main_win->alive) return g_main_win->id;
    for (int i = 0; i < MAX_WINS; i++)
        if (g_wins[i] && g_wins[i]->alive) return g_wins[i]->id;
    return 0;
}

/* ---- PS4 on-screen keyboard (IME dialog) ---- */
enum { IME_MAX_TEXT = 256 };
static uint16_t g_ime_text[IME_MAX_TEXT + 1] __attribute__((aligned(4)));
static uint16_t g_ime_title[64] __attribute__((aligned(4)));
static uint16_t g_ime_placeholder[128] __attribute__((aligned(4)));
static char g_ime_utf8[IME_MAX_TEXT * 3 + 1];
static bool g_ime_ready;
static Uint64 g_ime_started_ns;
static uint32_t g_ime_dbg_buttons;
static uint32_t g_ime_none_runs;
static uint32_t g_ime_opened;
static int32_t g_ime_user = ORBIS_USER_SERVICE_USER_ID_SYSTEM;
static char g_ime_prefill[IME_MAX_TEXT * 4 + 1];
static bool g_ime_prefill_have;
static bool g_ime_capture_active;
static Uint64 g_ime_capture_start_ns;
/* Text copied by the menu click probe, reused directly as IME prefill so the
 * keyboard opens immediately after focus is confirmed (no second capture). */
static char g_menu_probe_prefill[IME_MAX_TEXT * 4 + 1];
static bool g_menu_probe_start_ime;

static void ime_ascii_to_utf16(const char *s, uint16_t *out, size_t out_count) {
    if (!out || out_count == 0) return;
    size_t o = 0;
    if (s) {
        for (size_t i = 0; s[i] && o + 1 < out_count; i++) {
            unsigned char c = (unsigned char)s[i];
            out[o++] = (c < 0x80) ? (uint16_t)c : (uint16_t)'?';
        }
    }
    out[o] = 0;
}

static void ime_utf8_to_utf16(const char *s, uint16_t *out, size_t out_count) {
    if (!out || out_count == 0) return;
    size_t o = 0;
    const unsigned char *p = (const unsigned char *)(s ? s : "");
    while (*p && o + 1 < out_count) {
        uint32_t c = *p++;
        if (c < 0x80) {
            /* ascii */
        } else if ((c & 0xE0) == 0xC0 && (p[0] & 0xC0) == 0x80) {
            c = ((c & 0x1F) << 6) | (p[0] & 0x3F);
            p += 1;
            if (c < 0x80) continue;
        } else if ((c & 0xF0) == 0xE0 && (p[0] & 0xC0) == 0x80 &&
                   (p[1] & 0xC0) == 0x80) {
            c = ((c & 0x0F) << 12) | ((p[0] & 0x3F) << 6) | (p[1] & 0x3F);
            p += 2;
            if (c < 0x800) continue;
        } else if ((c & 0xF8) == 0xF0 && (p[0] & 0xC0) == 0x80 &&
                   (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
            c = ((c & 0x07) << 18) | ((p[0] & 0x3F) << 12) |
                ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
            p += 3;
            if (c < 0x10000 || c > 0x10FFFF) continue;
        } else {
            continue;
        }
        if (c <= 0xFFFF) {
            if (c >= 0xD800 && c <= 0xDFFF) continue;
            out[o++] = (uint16_t)c;
        } else {
            if (o + 2 >= out_count) break;
            c -= 0x10000;
            out[o++] = (uint16_t)(0xD800 + (c >> 10));
            out[o++] = (uint16_t)(0xDC00 + (c & 0x3FF));
        }
    }
    out[o] = 0;
}

static void ime_utf16_to_utf8(char *out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    size_t o = 0;
    for (size_t i = 0; i < IME_MAX_TEXT && g_ime_text[i]; i++) {
        uint32_t c = g_ime_text[i];
        if (c >= 0xD800 && c <= 0xDBFF) {
            if (i + 1 < IME_MAX_TEXT) {
                uint32_t lo = g_ime_text[i + 1];
                if (lo >= 0xDC00 && lo <= 0xDFFF) {
                    c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00);
                    i++;
                } else {
                    continue;
                }
            } else {
                continue;
            }
        } else if (c >= 0xDC00 && c <= 0xDFFF) {
            continue;
        }
        if (c < 0x80) {
            if (o + 1 >= out_sz) break;
            out[o++] = (char)c;
        } else if (c < 0x800) {
            if (o + 2 >= out_sz) break;
            out[o++] = (char)(0xC0 | (c >> 6));
            out[o++] = (char)(0x80 | (c & 0x3F));
        } else if (c < 0x10000) {
            if (o + 3 >= out_sz) break;
            out[o++] = (char)(0xE0 | (c >> 12));
            out[o++] = (char)(0x80 | ((c >> 6) & 0x3F));
            out[o++] = (char)(0x80 | (c & 0x3F));
        } else {
            if (o + 4 >= out_sz) break;
            out[o++] = (char)(0xF0 | (c >> 18));
            out[o++] = (char)(0x80 | ((c >> 12) & 0x3F));
            out[o++] = (char)(0x80 | ((c >> 6) & 0x3F));
            out[o++] = (char)(0x80 | (c & 0x3F));
        }
    }
    out[o] = 0;
}

static bool ime_init(void) {
    if (g_ime_ready) return true;
    int32_t user_rc = sceUserServiceInitialize(NULL);
    int32_t uid = ORBIS_USER_SERVICE_USER_ID_INVALID;
    int32_t iu_rc = sceUserServiceGetInitialUser(&uid);
    if (iu_rc == 0 && uid != ORBIS_USER_SERVICE_USER_ID_INVALID)
        g_ime_user = uid;
    int32_t m1 = sceSysmoduleLoadModule(ORBIS_SYSMODULE_LIBIME);
    int32_t m2 = sceSysmoduleLoadModule(ORBIS_SYSMODULE_IME_DIALOG);
    int32_t cd = sceCommonDialogInitialize();
    int32_t eba = -1;
    int32_t eba_rc = sceSystemServiceParamGetInt(ORBIS_SYSTEM_SERVICE_PARAM_ID_ENTER_BUTTON_ASSIGN, &eba);
    slog("[sdl] ime: init userService=0x%08x initialUser=0x%08x(id %d) libime=0x%08x "
         "imeDialog=0x%08x commonDialog=0x%08x enterAssign=0x%08x/%d\n",
         (unsigned)user_rc, (unsigned)iu_rc, (int)g_ime_user,
         (unsigned)m1, (unsigned)m2, (unsigned)cd, (unsigned)eba_rc, (int)eba);
    g_ime_ready = (m2 == 0);
    if (!g_ime_ready)
        slog("[sdl] ime: IME_DIALOG sysmodule did not load; no on-screen keyboard\n");
    return g_ime_ready;
}

static int32_t ime_raw_init(void) {
    OrbisImeDialogSetting p;
    memset(&p, 0, sizeof p);
    p.userId = (uint32_t)g_ime_user;
    p.type = ORBIS_TYPE_BASIC_LATIN;
    p.supportedLanguages = 0;
    p.enterLabel = ORBIS_BUTTON_LABEL_DEFAULT;
    p.inputMethod = ORBIS__DEFAULT;
    p.filter = NULL;
    p.option = 0;
    p.maxTextLength = IME_MAX_TEXT;
    p.inputTextBuffer = (wchar_t *)g_ime_text;
    p.posx = 960.0f;
    p.posy = 540.0f;
    p.horizontalAlignment = ORBIS_H_CENTER;
    p.verticalAlignment = ORBIS_V_CENTER;
    p.placeholder = (const wchar_t *)g_ime_placeholder;
    p.title = (const wchar_t *)g_ime_title;
    return sceImeDialogInit(&p, NULL);
}

static bool ime_begin(void) {
    if (!ime_init()) return false;
    if (g_ime_running) return true;
    memset(g_ime_text, 0, sizeof g_ime_text);
    if (g_ime_prefill_have && g_ime_prefill[0])
        ime_utf8_to_utf16(g_ime_prefill, g_ime_text, IME_MAX_TEXT + 1);
    ime_ascii_to_utf16("Minecraft", g_ime_title, sizeof g_ime_title / sizeof g_ime_title[0]);
    ime_ascii_to_utf16("Enter text", g_ime_placeholder,
                       sizeof g_ime_placeholder / sizeof g_ime_placeholder[0]);
    g_ime_needs_neutral = true;

    if (g_ime_opened == 0) {
        int32_t rc = ime_raw_init();
        slog("[sdl] ime: panel 1 -> sceImeDialogInit 0x%08x\n", (unsigned)rc);
        if (rc == 0) {
            g_ime_opened++;
            g_ime_running = true;
            g_ime_started_ns = SDL_GetTicksNS();
            g_ime_none_runs = 0;
            return true;
        }
    }

    for (uint32_t attempt = 0; attempt < 4; attempt++) {
        if (attempt == 0) {
            slog("[sdl] ime: plain retry\n");
        } else if (attempt == 1) {
            sceImeDialogForceClose();
            int32_t t = sceImeDialogTerm();
            slog("[sdl] ime: ForceClose+Term -> 0x%08x\n", (unsigned)t);
        } else if (attempt == 2) {
            int32_t t = sceImeDialogTerm();
            slog("[sdl] ime: second Term -> 0x%08x\n", (unsigned)t);
        } else {
            int32_t u = sceSysmoduleUnloadModule(ORBIS_SYSMODULE_IME_DIALOG);
            int32_t l = sceSysmoduleLoadModule(ORBIS_SYSMODULE_IME_DIALOG);
            slog("[sdl] ime: unload+load IME_DIALOG -> 0x%08x / 0x%08x\n",
                 (unsigned)u, (unsigned)l);
        }
        int32_t rc = ime_raw_init();
        slog("[sdl] ime: panel %u attempt %u -> sceImeDialogInit 0x%08x\n",
             (unsigned)(g_ime_opened + 1), (unsigned)attempt, (unsigned)rc);
        if (rc == 0) {
            g_ime_opened++;
            g_ime_running = true;
            g_ime_started_ns = SDL_GetTicksNS();
            g_ime_none_runs = 0;
            return true;
        }
    }
    slog("[sdl] ime: could not raise panel after teardown ladder\n");
    return false;
}

static void ime_close(void) {
    if (!g_ime_running) return;
    g_ime_needs_neutral = true;
    sceImeDialogForceClose();
    int32_t t = sceImeDialogTerm();
    slog("[sdl] ime: close ForceClose+Term -> 0x%08x\n", (unsigned)t);
    g_ime_running = false;
    g_ime_none_runs = 0;
    sync_vk_cursor_state();
}

static void ime_poll(void) {
    if (!g_ime_running) return;
    OrbisDialogStatus st = sceImeDialogGetStatus();
    if (st == ORBIS_DIALOG_STATUS_RUNNING) {
        g_ime_none_runs = 0;
        return;
    }
    if (st != ORBIS_DIALOG_STATUS_STOPPED) {
        if (++g_ime_none_runs < 360) return;
        slog("[sdl] ime: NONE for %u polls; giving up\n", (unsigned)g_ime_none_runs);
        sceImeDialogTerm();
        g_ime_running = false;
        g_ime_needs_neutral = true;
        g_ime_none_runs = 0;
        sync_vk_cursor_state();
        return;
    }
    g_ime_none_runs = 0;

    OrbisDialogResult res;
    memset(&res, 0, sizeof res);
    int32_t rc = sceImeDialogGetResult(&res);
    bool ok = (rc == 0 && res.endstatus == ORBIS_DIALOG_OK);
    if (ok)
        ime_utf16_to_utf8(g_ime_utf8, sizeof g_ime_utf8);
    else
        g_ime_utf8[0] = 0;
    int32_t term = sceImeDialogTerm();
    unsigned elapsed_ms = (unsigned)((SDL_GetTicksNS() - g_ime_started_ns) / 1000000ull);
    slog("[sdl] ime: result rc=0x%08x endstatus=%d ok=%d term=0x%08x len=%u u0=0x%04x "
         "after %u ms\n",
         (unsigned)rc, (int)res.endstatus, ok ? 1 : 0, (unsigned)term,
         (unsigned)strlen(g_ime_utf8), (unsigned)g_ime_text[0], elapsed_ms);
    g_ime_running = false;
    g_ime_needs_neutral = true;
    g_ime_none_runs = 0;
    sync_vk_cursor_state();

    if (ok) {
        SDL_Event ev;
        memset(&ev, 0, sizeof ev);
        ev.type = SDL_EVENT_TEXT_INPUT;
        ev.common.timestamp = SDL_GetTicksNS();
        ev.text.windowID = input_window_id();
        ev.text.text = g_ime_utf8;
        push_event(&ev);
        if (g_ctl.ime_chat_confirm && g_ime_chat_confirm) {
            /* Opt-in chat/command confirm mode: insert the text without the
             * synthetic Enter so the chat box stays open and Minecraft's
             * command suggestions can render and be completed with R3/Tab. */
            g_chat_confirm_active = true;
            g_chat_confirm_ns = SDL_GetTicksNS();
            p_chat_r2 = p_chat_r3 = false;
            slog("[sdl] ime: chat confirm kept open (opt-in)\n");
        } else {
            /* R2 (system IME confirm) should also act as Enter for the focused
             * field.  Without this the chat box inserts the text but stays open
             * instead of sending the message and closing. */
            set_key(SDL_SCANCODE_RETURN, true);
            set_key(SDL_SCANCODE_RETURN, false);
        }
    }
    g_ime_chat_confirm = false;
}

static void ime_shutdown(void) {
    g_ime_pending = false;
    if (g_ime_running) ime_close();
}

static SDL_Keycode keycode_for_scancode(SDL_Scancode sc) {
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) return SDLK_A + (sc - SDL_SCANCODE_A);
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) return SDLK_1 + (sc - SDL_SCANCODE_1);
    if (sc == SDL_SCANCODE_0) return SDLK_0;
    switch (sc) {
        case SDL_SCANCODE_RETURN: return SDLK_RETURN;
        case SDL_SCANCODE_ESCAPE: return SDLK_ESCAPE;
        case SDL_SCANCODE_BACKSPACE: return SDLK_BACKSPACE;
        case SDL_SCANCODE_TAB: return SDLK_TAB;
        case SDL_SCANCODE_SPACE: return SDLK_SPACE;
        case SDL_SCANCODE_MINUS: return SDLK_MINUS;
        case SDL_SCANCODE_EQUALS: return SDLK_EQUALS;
        case SDL_SCANCODE_LEFTBRACKET: return SDLK_LEFTBRACKET;
        case SDL_SCANCODE_RIGHTBRACKET: return SDLK_RIGHTBRACKET;
        case SDL_SCANCODE_BACKSLASH: return SDLK_BACKSLASH;
        case SDL_SCANCODE_SEMICOLON: return SDLK_SEMICOLON;
        case SDL_SCANCODE_APOSTROPHE: return SDLK_APOSTROPHE;
        case SDL_SCANCODE_GRAVE: return SDLK_GRAVE;
        case SDL_SCANCODE_COMMA: return SDLK_COMMA;
        case SDL_SCANCODE_PERIOD: return SDLK_PERIOD;
        case SDL_SCANCODE_SLASH: return SDLK_SLASH;
        case SDL_SCANCODE_DELETE: return SDLK_DELETE;
        case SDL_SCANCODE_RIGHT: return SDLK_RIGHT;
        case SDL_SCANCODE_LEFT: return SDLK_LEFT;
        case SDL_SCANCODE_DOWN: return SDLK_DOWN;
        case SDL_SCANCODE_UP: return SDLK_UP;
        case SDL_SCANCODE_LSHIFT: return SDLK_LSHIFT;
        case SDL_SCANCODE_RSHIFT: return SDLK_RSHIFT;
        case SDL_SCANCODE_LCTRL: return SDLK_LCTRL;
        case SDL_SCANCODE_RCTRL: return SDLK_RCTRL;
        case SDL_SCANCODE_LALT: return SDLK_LALT;
        case SDL_SCANCODE_RALT: return SDLK_RALT;
        case SDL_SCANCODE_F1: return SDLK_F1;
        case SDL_SCANCODE_F2: return SDLK_F2;
        case SDL_SCANCODE_F3: return SDLK_F3;
        case SDL_SCANCODE_F4: return SDLK_F4;
        case SDL_SCANCODE_F5: return SDLK_F5;
        case SDL_SCANCODE_F6: return SDLK_F6;
        case SDL_SCANCODE_F7: return SDLK_F7;
        case SDL_SCANCODE_F8: return SDLK_F8;
        case SDL_SCANCODE_F9: return SDLK_F9;
        case SDL_SCANCODE_F10: return SDLK_F10;
        case SDL_SCANCODE_F11: return SDLK_F11;
        case SDL_SCANCODE_F12: return SDLK_F12;
        case SDL_SCANCODE_INSERT: return SDLK_INSERT;
        case SDL_SCANCODE_HOME: return SDLK_HOME;
        case SDL_SCANCODE_END: return SDLK_END;
        case SDL_SCANCODE_PAGEUP: return SDLK_PAGEUP;
        case SDL_SCANCODE_PAGEDOWN: return SDLK_PAGEDOWN;
        case SDL_SCANCODE_CAPSLOCK: return SDLK_CAPSLOCK;
        case SDL_SCANCODE_NUMLOCKCLEAR: return SDLK_NUMLOCKCLEAR;
        case SDL_SCANCODE_SCROLLLOCK: return SDLK_SCROLLLOCK;
        case SDL_SCANCODE_PRINTSCREEN: return SDLK_PRINTSCREEN;
        case SDL_SCANCODE_PAUSE: return SDLK_PAUSE;
        case SDL_SCANCODE_APPLICATION: return SDLK_APPLICATION;
        case SDL_SCANCODE_MENU: return SDLK_MENU;
        case SDL_SCANCODE_LGUI: return SDLK_LGUI;
        case SDL_SCANCODE_RGUI: return SDLK_RGUI;
        default: return SDLK_UNKNOWN;
    }
}

SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode scancode, SDL_Keymod modstate, bool key_event) {
    (void)modstate;
    (void)key_event;
    return keycode_for_scancode(scancode);
}

const char *SDL_GetKeyName(SDL_Keycode key) {
    static char name[32];
    if (key >= SDLK_A && key <= SDLK_Z) {
        name[0] = (char)('A' + (key - SDLK_A));
        name[1] = 0;
        return name;
    }
    if (key >= SDLK_0 && key <= SDLK_9) {
        name[0] = (char)key;
        name[1] = 0;
        return name;
    }
    switch (key) {
        case SDLK_SPACE: return "Space";
        case SDLK_ESCAPE: return "Escape";
        case SDLK_RETURN: return "Return";
        case SDLK_BACKSPACE: return "Backspace";
        case SDLK_TAB: return "Tab";
        case SDLK_LSHIFT: return "Left Shift";
        case SDLK_RSHIFT: return "Right Shift";
        case SDLK_LCTRL: return "Left Ctrl";
        case SDLK_RCTRL: return "Right Ctrl";
        case SDLK_LALT: return "Left Alt";
        case SDLK_RALT: return "Right Alt";
        case SDLK_UP: return "Up";
        case SDLK_DOWN: return "Down";
        case SDLK_LEFT: return "Left";
        case SDLK_RIGHT: return "Right";
        case SDLK_F1: return "F1";
        case SDLK_F2: return "F2";
        case SDLK_F3: return "F3";
        case SDLK_F4: return "F4";
        case SDLK_F5: return "F5";
        case SDLK_F6: return "F6";
        case SDLK_F7: return "F7";
        case SDLK_F8: return "F8";
        case SDLK_F9: return "F9";
        case SDLK_F10: return "F10";
        case SDLK_F11: return "F11";
        case SDLK_F12: return "F12";
        case SDLK_DELETE: return "Delete";
        case SDLK_MINUS: return "-";
        case SDLK_EQUALS: return "=";
        case SDLK_LEFTBRACKET: return "[";
        case SDLK_RIGHTBRACKET: return "]";
        case SDLK_SEMICOLON: return ";";
        case SDLK_APOSTROPHE: return "'";
        case SDLK_GRAVE: return "`";
        case SDLK_COMMA: return ",";
        case SDLK_PERIOD: return ".";
        case SDLK_SLASH: return "/";
        default:
            return "Unknown";
    }
}

static void push_key(SDL_Scancode sc, bool down, Uint32 source) {
    SDL_Event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    ev.common.timestamp = SDL_GetTicksNS();
    ev.key.windowID = input_window_id();
    ev.key.which = source;
    ev.key.scancode = sc;
    ev.key.key = keycode_for_scancode(sc);
    ev.key.mod = g_modstate;
    ev.key.raw = sc;
    ev.key.down = down;
    ev.key.repeat = false;
    push_event(&ev);
}

static void recompute_modstate(void) {
    SDL_Keymod m = (SDL_Keymod)0;
    if (g_keys[SDL_SCANCODE_LSHIFT] || g_keys[SDL_SCANCODE_RSHIFT])
        m |= SDL_KMOD_LSHIFT;
    if (g_keys[SDL_SCANCODE_LCTRL] || g_keys[SDL_SCANCODE_RCTRL])
        m |= SDL_KMOD_LCTRL;
    if (g_keys[SDL_SCANCODE_LALT] || g_keys[SDL_SCANCODE_RALT])
        m |= SDL_KMOD_LALT;
    if (g_keys[SDL_SCANCODE_LGUI] || g_keys[SDL_SCANCODE_RGUI])
        m |= SDL_KMOD_LGUI;
    if (g_keys[SDL_SCANCODE_CAPSLOCK]) m |= SDL_KMOD_CAPS;
    if (g_keys[SDL_SCANCODE_NUMLOCKCLEAR]) m |= SDL_KMOD_NUM;
    g_modstate = m;
}

/* Recompute the merged key state from the pad/synthetic and USB sources so
 * releasing one source never clears a key still held by the other. */
static void apply_key_source(SDL_Scancode sc, bool down, Uint32 source) {
    if (sc >= SDL_SCANCODE_COUNT) return;
    bool eff = g_pad_keys[sc] || g_usb_keys[sc];
    if (g_keys[sc] == eff) return;
    g_keys[sc] = eff;
    recompute_modstate();
    push_key(sc, eff, source);
    (void)down;
}

static void set_key(SDL_Scancode sc, bool down) {
    if (sc >= SDL_SCANCODE_COUNT) return;
    if (g_pad_keys[sc] == down) return;
    g_pad_keys[sc] = down;
    apply_key_source(sc, down, 0);
}

static void set_usb_key(SDL_Scancode sc, bool down) {
    if (sc >= SDL_SCANCODE_COUNT) return;
    if (g_usb_keys[sc] == down) return;
    g_usb_keys[sc] = down;
    apply_key_source(sc, down, TESSEL_USB_KEY_SRC);
}

static void release_all_keys(void) {
    for (int i = 0; i < SDL_SCANCODE_COUNT; i++) {
        g_pad_keys[i] = false;
        g_usb_keys[i] = false;
    }
    for (int i = 0; i < SDL_SCANCODE_COUNT; i++) {
        if (g_keys[i]) {
            g_keys[i] = false;
            recompute_modstate();
            push_key((SDL_Scancode)i, false, 0);
        }
    }
    recompute_modstate();
}

static void chat_confirm_clear(void) {
    if (!g_chat_confirm_active && !p_chat_r2 && !p_chat_r3) return;
    if (g_keys[SDL_SCANCODE_UP]) set_key(SDL_SCANCODE_UP, false);
    if (g_keys[SDL_SCANCODE_DOWN]) set_key(SDL_SCANCODE_DOWN, false);
    g_chat_confirm_active = false;
    g_chat_confirm_ns = 0;
    p_chat_r2 = false;
    p_chat_r3 = false;
}

static void apply_mouse_button_source(int button) {
    Uint32 mask = (button == 1) ? 1u : (button == 2 ? 2u : 4u);
    Uint32 eff = (g_pad_mouse_buttons | g_usb_mouse_buttons) & mask;
    Uint32 old = g_mouse_buttons;
    g_mouse_buttons = (g_mouse_buttons & ~mask) | eff;
    if ((old & mask) == (g_mouse_buttons & mask)) return;
    bool down = (g_mouse_buttons & mask) != 0;
    SDL_Event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    ev.common.timestamp = SDL_GetTicksNS();
    ev.button.windowID = input_window_id();
    ev.button.which = 0;
    ev.button.button = (Uint8)button;
    ev.button.down = down;
    ev.button.clicks = down ? 1 : 0;
    ev.button.x = g_mouse_x;
    ev.button.y = g_mouse_y;
    push_event(&ev);
}

static void set_mouse_button(int button, bool down) {
    Uint32 mask = (button == 1) ? 1u : (button == 2 ? 2u : 4u);
    if (down) g_pad_mouse_buttons |= mask;
    else g_pad_mouse_buttons &= ~mask;
    apply_mouse_button_source(button);
}

static void set_usb_mouse_button(int button, bool down) {
    Uint32 mask = (button == 1) ? 1u : (button == 2 ? 2u : 4u);
    if (down) g_usb_mouse_buttons |= mask;
    else g_usb_mouse_buttons &= ~mask;
    apply_mouse_button_source(button);
}

static void push_mouse_motion(float dx, float dy) {
    if (dx == 0.0f && dy == 0.0f) return;
    int win_w = 1920, win_h = 1080;
    current_window_size(&win_w, &win_h);
    if (g_relative_mouse) {
        g_mouse_x = (float)win_w * 0.5f;
        g_mouse_y = (float)win_h * 0.5f;
    } else {
        dx *= (float)win_w / 1920.0f;
        dy *= (float)win_h / 1080.0f;
        g_mouse_x += dx;
        g_mouse_y += dy;
        if (g_mouse_x < 0) g_mouse_x = 0;
        if (g_mouse_x > (float)(win_w - 1)) g_mouse_x = (float)(win_w - 1);
        if (g_mouse_y < 0) g_mouse_y = 0;
        if (g_mouse_y > (float)(win_h - 1)) g_mouse_y = (float)(win_h - 1);
    }
    SDL_Event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = SDL_EVENT_MOUSE_MOTION;
    ev.common.timestamp = SDL_GetTicksNS();
    ev.motion.windowID = input_window_id();
    ev.motion.which = 0;
    ev.motion.state = g_mouse_buttons;
    ev.motion.x = g_mouse_x;
    ev.motion.y = g_mouse_y;
    ev.motion.xrel = dx;
    ev.motion.yrel = dy;
    push_event(&ev);
    sync_vk_cursor_state();
}

static void push_mouse_wheel(float dx, float dy) {
    SDL_Event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = SDL_EVENT_MOUSE_WHEEL;
    ev.common.timestamp = SDL_GetTicksNS();
    ev.wheel.windowID = input_window_id();
    ev.wheel.which = 0;
    ev.wheel.x = dx;
    ev.wheel.y = dy;
    ev.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
    ev.wheel.mouse_x = g_mouse_x;
    ev.wheel.mouse_y = g_mouse_y;
    ev.wheel.integer_x = (Sint32)dx;
    ev.wheel.integer_y = (Sint32)dy;
    push_event(&ev);
}

/* ---- optional USB keyboard/mouse ---- */
/* Off by default via controls.cfg mouse_keyboard=0 so pad-only/IME behavior is
 * unchanged. When enabled, the public PS4 keyboard/mouse sysmodules are opened
 * lazily and their input is merged into the SDL event/state stream. Errors or
 * missing devices only disable USB input and leave the pad path untouched. */
static bool g_usb_running;
static bool g_usb_modules_tried;
static bool g_kbd_api_ok, g_mouse_api_ok;
static int32_t g_usb_user = 1;
static int32_t g_kbd_handle = -1, g_mouse_handle = -1;
static bool g_kbd_connected;
static Uint64 g_kbd_next_try_ns, g_mouse_next_try_ns;
static int32_t g_kbd_last_err, g_mouse_last_err;
static bool g_kbd_prev[256];
static bool g_usb_mouse_connected;
static char g_usb_text_ring[64][8];
static unsigned g_usb_text_ring_next;

static void usb_emit_text_cp(uint32_t cp) {
    if (!g_text_input_active) return;
    if (cp < 32 || cp == 127 || cp > 0x10ffff ||
        (cp >= 0xD800 && cp <= 0xDFFF))
        return;
    char *slot = g_usb_text_ring[g_usb_text_ring_next++ % 64];
    size_t o = 0;
    if (cp < 0x80) {
        slot[o++] = (char)cp;
    } else if (cp < 0x800) {
        slot[o++] = (char)(0xC0 | (cp >> 6));
        slot[o++] = (char)(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        slot[o++] = (char)(0xE0 | (cp >> 12));
        slot[o++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        slot[o++] = (char)(0x80 | (cp & 0x3F));
    } else {
        slot[o++] = (char)(0xF0 | (cp >> 18));
        slot[o++] = (char)(0x80 | ((cp >> 12) & 0x3F));
        slot[o++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        slot[o++] = (char)(0x80 | (cp & 0x3F));
    }
    slot[o] = '\0';
    SDL_Event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = SDL_EVENT_TEXT_INPUT;
    ev.common.timestamp = SDL_GetTicksNS();
    ev.text.windowID = input_window_id();
    ev.text.text = slot;
    push_event(&ev);
}

static bool usb_fallback_char(uint16_t usage, bool shift, bool caps, bool num,
                              uint32_t *cp) {
    if (usage >= 4 && usage <= 29) {
        char c = (char)('a' + (usage - 4));
        if (shift != caps) c = (char)(c - 'a' + 'A');
        *cp = (uint32_t)(unsigned char)c;
        return true;
    }
    if (usage >= 30 && usage <= 39) {
        static const char digits[] = "1234567890";
        static const char shifted[] = "!@#$%^&*()";
        *cp = (uint32_t)(unsigned char)(shift ? shifted[usage - 30]
                                             : digits[usage - 30]);
        return true;
    }
    switch (usage) {
        case 44: *cp = ' '; return true;
        case 45: *cp = shift ? '_' : '-'; return true;
        case 46: *cp = shift ? '+' : '='; return true;
        case 47: *cp = shift ? '{' : '['; return true;
        case 48: *cp = shift ? '}' : ']'; return true;
        case 49: *cp = shift ? '|' : '\\'; return true;
        case 51: *cp = shift ? ':' : ';'; return true;
        case 52: *cp = shift ? '"' : '\''; return true;
        case 53: *cp = shift ? '~' : '`'; return true;
        case 54: *cp = shift ? '<' : ','; return true;
        case 55: *cp = shift ? '>' : '.'; return true;
        case 56: *cp = shift ? '?' : '/'; return true;
        case 89: case 90: case 91: case 92: case 93:
        case 94: case 95: case 96: case 97:
            if (num) { *cp = (uint32_t)('1' + (usage - 89)); return true; }
            return false;
        case 98:
            if (num) { *cp = '0'; return true; }
            return false;
        case 99:
            if (num) { *cp = '.'; return true; }
            return false;
        default: return false;
    }
}

static uint32_t usb_lookup_cp(int32_t handle, uint16_t usage, uint32_t mods,
                              uint32_t locks) {
    OrbisKeyboardKey2Char k2c;
    memset(&k2c, 0, sizeof k2c);
    if (handle >= 0 &&
        sceKeyboardGetKey2Char(handle, false, (int32_t)locks, (int32_t)mods,
                               (int32_t)usage, &k2c) >= 0 &&
        k2c.ok) {
        int32_t c = k2c.keycode;
        if (c >= 32 && c != 127 && c <= 0x10ffff &&
            !(c >= 0xD800 && c <= 0xDFFF))
            return (uint32_t)c;
    }
    bool shift = (mods & (ORBIS_KEYBOARD_MOD_LEFT_SHIFT |
                          ORBIS_KEYBOARD_MOD_RIGHT_SHIFT)) != 0;
    bool caps = (locks & ORBIS_KEYBOARD_CAPS_LOCK) != 0;
    bool num = (locks & ORBIS_KEYBOARD_NUM_LOCK) != 0;
    uint32_t cp = 0;
    if (usb_fallback_char(usage, shift, caps, num, &cp)) return cp;
    return 0;
}

static void usb_release_inputs(void) {
    for (int i = 0; i < SDL_SCANCODE_COUNT; i++)
        if (g_usb_keys[i]) set_usb_key((SDL_Scancode)i, false);
    if (g_usb_mouse_buttons) {
        set_usb_mouse_button(1, false);
        set_usb_mouse_button(2, false);
        set_usb_mouse_button(3, false);
    }
}

static void usb_release_mouse_buttons(void) {
    if (g_usb_mouse_buttons) {
        set_usb_mouse_button(1, false);
        set_usb_mouse_button(2, false);
        set_usb_mouse_button(3, false);
    }
}

/* Menu/in-world transitions release pad-side buttons and USB side buttons,
 * but a physically held middle button on a USB mouse stays held. */
static void usb_release_mouse_except_middle(void) {
    if (g_usb_mouse_buttons & ~2u) {
        set_usb_mouse_button(1, false);
        set_usb_mouse_button(3, false);
    }
}

static void usb_shutdown(void) {
    usb_release_inputs();
    if (g_kbd_handle >= 0) {
        sceKeyboardClose(g_kbd_handle);
        g_kbd_handle = -1;
    }
    if (g_mouse_handle >= 0) {
        sceMouseClose(g_mouse_handle);
        g_mouse_handle = -1;
    }
    memset(g_kbd_prev, 0, sizeof g_kbd_prev);
    g_kbd_connected = false;
    g_usb_mouse_connected = false;
}

static void usb_init_modules(void) {
    if (g_usb_modules_tried) return;
    g_usb_modules_tried = true;
    int uid = -1;
    if (sceUserServiceGetInitialUser(&uid) < 0 || uid < 0) uid = 1;
    g_usb_user = (int32_t)uid;
    int32_t km = sceSysmoduleLoadModule(ORBIS_SYSMODULE_KEYBOARD);
    if (km == 0) {
        int32_t ki = sceKeyboardInit();
        g_kbd_api_ok = (ki == 0);
        slog("[sdl] usb hid: keyboard module=%d init=%d user=%d\n",
             (int)km, (int)ki, (int)g_usb_user);
    } else {
        slog("[sdl] usb hid: keyboard sysmodule load -> 0x%08x\n",
             (unsigned)km);
    }
    int32_t mm = sceSysmoduleLoadModule(ORBIS_SYSMODULE_MOUSE);
    if (mm == 0) {
        int32_t mi = sceMouseInit();
        g_mouse_api_ok = (mi == 0);
        slog("[sdl] usb hid: mouse module=%d init=%d user=%d\n",
             (int)mm, (int)mi, (int)g_usb_user);
    } else {
        slog("[sdl] usb hid: mouse sysmodule load -> 0x%08x\n",
             (unsigned)mm);
    }
}

static void usb_try_open(Uint64 now) {
    if (g_kbd_api_ok && g_kbd_handle < 0 && now >= g_kbd_next_try_ns) {
        g_kbd_next_try_ns = now + 2000000000ull;
        int32_t h = sceKeyboardOpen(g_usb_user, 0, 0, NULL);
        if (h >= 0) {
            g_kbd_handle = h;
            memset(g_kbd_prev, 0, sizeof g_kbd_prev);
            g_kbd_last_err = 0;
            slog("[sdl] usb hid: keyboard opened handle=%d\n", (int)h);
        } else if (h != g_kbd_last_err) {
            g_kbd_last_err = h;
            slog("[sdl] usb hid: keyboard open -> 0x%08x\n", (unsigned)h);
        }
    }
    if (g_mouse_api_ok && g_mouse_handle < 0 && now >= g_mouse_next_try_ns) {
        g_mouse_next_try_ns = now + 2000000000ull;
        TesselMouseOpenParam param;
        memset(&param, 0, sizeof param);
        int32_t h = sceMouseOpen(g_usb_user, 0, 0, &param);
        if (h >= 0) {
            g_mouse_handle = h;
            g_mouse_last_err = 0;
            g_usb_mouse_connected = false;
            slog("[sdl] usb hid: mouse opened handle=%d\n", (int)h);
        } else if (h != g_mouse_last_err) {
            g_mouse_last_err = h;
            slog("[sdl] usb hid: mouse open -> 0x%08x\n", (unsigned)h);
        }
    }
}

static void usb_drop_keyboard(Uint64 now, int32_t reason) {
    slog("[sdl] usb hid: keyboard disconnected (read 0x%08x)\n",
         (unsigned)reason);
    for (int i = 0; i < SDL_SCANCODE_COUNT; i++)
        if (g_usb_keys[i]) set_usb_key((SDL_Scancode)i, false);
    memset(g_kbd_prev, 0, sizeof g_kbd_prev);
    g_kbd_connected = false;
    if (g_kbd_handle >= 0) {
        int32_t c = sceKeyboardClose(g_kbd_handle);
        if (c == 0) g_kbd_handle = -1;
        else {
            slog("[sdl] usb hid: keyboard close -> 0x%08x; USB keyboard off\n",
                 (unsigned)c);
            g_kbd_api_ok = false;
        }
    }
    g_kbd_next_try_ns = now + 2000000000ull;
}

static void usb_drop_mouse(Uint64 now, int32_t reason) {
    slog("[sdl] usb hid: mouse read error 0x%08x\n", (unsigned)reason);
    usb_release_mouse_buttons();
    if (g_mouse_handle >= 0) {
        int32_t c = sceMouseClose(g_mouse_handle);
        if (c == 0) g_mouse_handle = -1;
        else {
            slog("[sdl] usb hid: mouse close -> 0x%08x; USB mouse off\n",
                 (unsigned)c);
            g_mouse_api_ok = false;
        }
    }
    g_usb_mouse_connected = false;
    g_mouse_next_try_ns = now + 2000000000ull;
}

static void usb_pump_keyboard(bool inject) {
    if (g_kbd_handle < 0) return;
    OrbisKeyboardData kd;
    memset(&kd, 0, sizeof kd);
    int32_t rc = sceKeyboardReadState(g_kbd_handle, &kd);
    if (rc != 0) {
        usb_drop_keyboard(SDL_GetTicksNS(), rc);
        return;
    }
    g_kbd_connected = true;
    bool next[256];
    memset(next, 0, sizeof next);
    int nkeys = kd.nkeys;
    if (nkeys < 0) nkeys = 0;
    if (nkeys > 32) nkeys = 32;
    for (int i = 0; i < nkeys; i++) {
        uint16_t u = kd.keycodes[i];
        if (u < 256) next[u] = true;
    }
    for (int i = 0; i < 8; i++)
        if (kd.mods & (1u << i)) next[224 + i] = true;
    if (inject) {
        for (int u = 4; u < 232; u++)
            if (g_kbd_prev[u] && !next[u])
                set_usb_key((SDL_Scancode)u, false);
        const uint32_t cmd = ORBIS_KEYBOARD_MOD_LEFT_CTRL |
                             ORBIS_KEYBOARD_MOD_RIGHT_CTRL |
                             ORBIS_KEYBOARD_MOD_LEFT_ALT |
                             ORBIS_KEYBOARD_MOD_RIGHT_ALT |
                             ORBIS_KEYBOARD_MOD_LEFT_META |
                             ORBIS_KEYBOARD_MOD_RIGHT_META;
        for (int u = 4; u < 232; u++) {
            if (g_kbd_prev[u] || !next[u]) continue;
            set_usb_key((SDL_Scancode)u, true);
            if (g_text_input_active && u < 224 && !(kd.mods & cmd)) {
                uint32_t cp = usb_lookup_cp(g_kbd_handle, (uint16_t)u,
                                            kd.mods, kd.locks);
                if (cp) usb_emit_text_cp(cp);
            }
        }
    }
    memcpy(g_kbd_prev, next, sizeof next);
}

static float usb_wheel_notches(int32_t raw) {
    if (!raw) return 0.0f;
    float v = (float)raw;
    if (v > 10.0f || v < -10.0f) v /= 120.0f;
    if (v > 5.0f) v = 5.0f;
    if (v < -5.0f) v = -5.0f;
    return v;
}

static void usb_pump_mouse(bool inject) {
    if (g_mouse_handle < 0) return;
    TesselMouseData md[8];
    memset(md, 0, sizeof md);
    int32_t n = sceMouseRead(g_mouse_handle, md, 8);
    if (n < 0) {
        usb_drop_mouse(SDL_GetTicksNS(), n);
        return;
    }
    if (n > 8) n = 8;
    static const float sens[3] = {0.6f, 1.0f, 1.6f};
    int si = g_ctl.mouse_sensitivity;
    if (si < 0 || si > 2) si = 1;
    for (int i = 0; i < n; i++) {
        bool connected = md[i].connected != 0;
        if (connected != g_usb_mouse_connected) {
            g_usb_mouse_connected = connected;
            slog("[sdl] usb hid: mouse %s\n",
                 connected ? "connected" : "disconnected");
            if (!connected) usb_release_mouse_buttons();
        }
        if (!inject || !connected) continue;
        int32_t rx = md[i].xAxis;
        int32_t ry = md[i].yAxis;
        if (rx > 16384) rx = 16384;
        if (rx < -16384) rx = -16384;
        if (ry > 16384) ry = 16384;
        if (ry < -16384) ry = -16384;
        float dx = (float)rx * sens[si];
        float dy = (float)ry * sens[si];
        if (g_ctl.invert_y) dy = -dy;
        if (dx != 0.0f || dy != 0.0f) push_mouse_motion(dx, dy);
        uint32_t b = md[i].buttons;
        set_usb_mouse_button(1, (b & 1u) != 0); /* left */
        set_usb_mouse_button(3, (b & 2u) != 0); /* right */
        set_usb_mouse_button(2, (b & 4u) != 0); /* wheel press */
        float wy = usb_wheel_notches(md[i].wheel);
        if (wy != 0.0f) push_mouse_wheel(0.0f, wy);
        float wx = usb_wheel_notches(md[i].tilt);
        if (wx != 0.0f) push_mouse_wheel(wx, 0.0f);
    }
}

static void pump_usb(void) {
    load_pad_controls();
    if (!g_ctl.mouse_keyboard) {
        if (g_usb_running) {
            usb_shutdown();
            g_usb_running = false;
        }
        return;
    }
    g_usb_running = true;
    usb_init_modules();
    Uint64 now = SDL_GetTicksNS();
    usb_try_open(now);
    bool inject = !(g_ime_running || g_ime_pending);
    if (!inject) usb_release_inputs();
    usb_pump_keyboard(inject);
    usb_pump_mouse(inject);
}

static float axis_norm(uint8_t v) {
    float f = ((float)v - 128.0f) / 127.0f;
    if (f > 1.0f) f = 1.0f;
    if (f < -1.0f) f = -1.0f;
    return f;
}

/* Radial dead-zone + quadratic response: fine aim near centre, full speed at
 * the rim (standard console gamepad look curve). */
static float stick_curve(float v, float dz) {
    float a = v < 0.0f ? -v : v;
    if (a <= dz) return 0.0f;
    float t = (a - dz) / (1.0f - dz);
    float c = t * (0.35f + 0.65f * t);
    return v < 0.0f ? -c : c;
}

static void menu_probe_poll(Uint64 now) {
    if (g_ime_running || g_ime_pending) {
        g_menu_probe_due_ns = 0;
        g_menu_probe_active = false;
        g_menu_probe_changed = false;
        return;
    }
    if (g_menu_probe_due_ns && now >= g_menu_probe_due_ns) {
        g_menu_probe_due_ns = 0;
        if (g_relative_mouse) return;
        g_menu_probe_active = true;
        g_menu_probe_changed = false;
        g_menu_probe_prefill[0] = '\0';
        g_menu_probe_start_ime = false;
        g_menu_probe_start_ns = now;
        slog("[sdl] menu click probe: Ctrl+A/C\n");
        set_key(SDL_SCANCODE_LCTRL, true);
        set_key(SDL_SCANCODE_A, true);
        set_key(SDL_SCANCODE_A, false);
        set_key(SDL_SCANCODE_C, true);
        set_key(SDL_SCANCODE_C, false);
        set_key(SDL_SCANCODE_LCTRL, false);
        return;
    }
    if (g_menu_probe_active) {
        if (g_relative_mouse) {
            g_menu_probe_active = false;
            g_menu_probe_changed = false;
            return;
        }
        if (g_menu_probe_changed) {
            g_menu_probe_active = false;
            g_menu_probe_changed = false;
            g_menu_probe_start_ime = true;
            slog("[sdl] menu click probe -> StartTextInput\n");
            SDL_StartTextInput(NULL);
        } else if (now - g_menu_probe_start_ns >= 300000000ull) {
            g_menu_probe_active = false;
            g_menu_probe_prefill[0] = '\0';
            slog("[sdl] menu click probe: no text field\n");
        }
    }
}

static bool native_pad_enabled(void) {
    static int cached = -1;
    if (cached < 0) {
        tessel_launch_env_apply();
        const char *v = getenv("TESSEL_NATIVE_PAD");
        cached = (v && strcmp(v, "1") == 0) ? 1 : 0;
    }
    return cached != 0;
}

static void pad_open_once(void) {
    if (g_pad_tried) return;
    g_pad_tried = true;
    if (!g_start_ns) g_start_ns = mono_ns();
    scePadInit();
    int uid = -1;
    if (sceUserServiceGetInitialUser(&uid) < 0) uid = 1;
    g_pad_fd = scePadOpen(uid, 0, 0, NULL);
    slog("[sdl] pad init uid=%d fd=%d\n", uid, g_pad_fd);
}

static bool pad_read_raw(void) {
    pad_open_once();
    memset(&g_pad, 0, sizeof g_pad);
    if (g_pad_fd < 0) return false;
    int rc = scePadReadState(g_pad_fd, &g_pad);
    if (rc < 0) {
        memset(&g_pad, 0, sizeof g_pad);
        return false;
    }
    return true;
}

/* Exported for libglfw's native controller path (via sceKernelDlsym). */
__attribute__((visibility("default")))
int tessel_sdl_pad_state(TesselPadRawState *out) {
    if (!out) return 0;
    memset(out, 0, sizeof *out);
    if (!native_pad_enabled()) return 0;
    if (!pad_read_raw()) return 0;
    out->connected = 1;
    /* The system IME dialog owns the pad while open; expose neutral input so
     * mods cannot act on presses meant for the keyboard dialog. */
    if (g_ime_running || g_ime_pending || g_ime_needs_neutral) return 1;
    uint32_t b = g_pad.buttons;
    out->cross = (b & ORBIS_PAD_BUTTON_CROSS) != 0;
    out->circle = (b & ORBIS_PAD_BUTTON_CIRCLE) != 0;
    out->square = (b & ORBIS_PAD_BUTTON_SQUARE) != 0;
    out->triangle = (b & ORBIS_PAD_BUTTON_TRIANGLE) != 0;
    out->up = (b & ORBIS_PAD_BUTTON_UP) != 0;
    out->down = (b & ORBIS_PAD_BUTTON_DOWN) != 0;
    out->left = (b & ORBIS_PAD_BUTTON_LEFT) != 0;
    out->right = (b & ORBIS_PAD_BUTTON_RIGHT) != 0;
    out->l1 = (b & ORBIS_PAD_BUTTON_L1) != 0;
    out->r1 = (b & ORBIS_PAD_BUTTON_R1) != 0;
    out->l2 = (b & ORBIS_PAD_BUTTON_L2) != 0;
    out->r2 = (b & ORBIS_PAD_BUTTON_R2) != 0;
    out->l3 = (b & ORBIS_PAD_BUTTON_L3) != 0;
    out->r3 = (b & ORBIS_PAD_BUTTON_R3) != 0;
    out->options = (b & ORBIS_PAD_BUTTON_OPTIONS) != 0;
    out->touchpad = (b & ORBIS_PAD_BUTTON_TOUCH_PAD) != 0;
    out->left_x = axis_norm(g_pad.leftStick.x);
    out->left_y = axis_norm(g_pad.leftStick.y);
    out->right_x = axis_norm(g_pad.rightStick.x);
    out->right_y = axis_norm(g_pad.rightStick.y);
    float l2 = (float)g_pad.analogButtons.l2 / 255.0f;
    float r2 = (float)g_pad.analogButtons.r2 / 255.0f;
    if (l2 <= 0.0f && out->l2) l2 = 1.0f;
    if (r2 <= 0.0f && out->r2) r2 = 1.0f;
    if (l2 < 0.0f) l2 = 0.0f;
    if (l2 > 1.0f) l2 = 1.0f;
    if (r2 < 0.0f) r2 = 0.0f;
    if (r2 > 1.0f) r2 = 1.0f;
    out->left_trigger = l2;
    out->right_trigger = r2;
    return 1;
}

static void native_pad_touch_ime(bool touch) {
    if (touch == p_touch) return;
    p_touch = touch;
    if (!touch || g_relative_mouse || g_ime_running || g_ime_pending ||
        g_ime_needs_neutral)
        return;
    slog("[sdl] native touchpad -> StartTextInput\n");
    g_manual_ime_request = true;
    SDL_StartTextInput(NULL);
    g_manual_ime_request = false;
}

static void pump_pad(void) {
    load_pad_controls();
    const bool native_pad = native_pad_enabled();
    pad_read_raw();
    uint32_t b = g_pad.buttons;
    float lx = axis_norm(g_pad.leftStick.x);
    float ly = axis_norm(g_pad.leftStick.y);
    float rx = axis_norm(g_pad.rightStick.x);
    float ry = axis_norm(g_pad.rightStick.y);
    static const float dz_values[3] = {0.14f, 0.20f, 0.28f};
    int dz_i = (g_ctl.deadzone < 0 || g_ctl.deadzone > 2) ? 1 : g_ctl.deadzone;
    const float dz = dz_values[dz_i];
    const bool triggers_neutral = g_pad.analogButtons.l2 <= 110 &&
                                  g_pad.analogButtons.r2 <= 110;
    const Uint64 now = SDL_GetTicksNS();
    float dt = 0.016f;
    if (g_pad_last_ns) {
        if (now > g_pad_last_ns)
            dt = (float)(now - g_pad_last_ns) / 1000000000.0f;
        else
            dt = 0.0f;
    }
    g_pad_last_ns = now;
    if (dt > 0.1f) dt = 0.1f;
    if (g_ctl.ime_chat_confirm && g_chat_confirm_active &&
        now >= g_chat_confirm_ns &&
        now - g_chat_confirm_ns > CHAT_CONFIRM_TIMEOUT_NS) {
        slog("[sdl] chat confirm: context timeout; clearing shortcuts\n");
        chat_confirm_clear();
    }
    if (!native_pad) menu_probe_poll(now);
    if (g_ime_running || g_ime_pending) {
        /* The system IME panel owns the controller while it is up (or about to
         * open).  Release anything the game still thinks is held, and don't let
         * the same Cross press that focused the text field reach the IME as an
         * initial button press: wait for a neutral controller before opening. */
        release_all_keys();
        usb_release_inputs();
        set_mouse_button(1, false);
        set_mouse_button(2, false);
        set_mouse_button(3, false);
        reset_pad_edges();
        g_pad_left_down = g_pad_right_down = false;
        g_sprint_toggle_on = false;
        if (g_ime_pending) {
            bool neutral = (b == 0 && triggers_neutral &&
                            lx >= -dz && lx <= dz && ly >= -dz && ly <= dz &&
                            rx >= -dz && rx <= dz && ry >= -dz && ry <= dz);
            if (!neutral) return;
            if (g_ime_capture_active) {
                /* Wait briefly for the synthetic Ctrl+A/C events to let the
                 * focused EditBox copy its existing text into the clipboard so
                 * the PS4 IME can open prefilled with it. */
                if (SDL_GetTicksNS() - g_ime_capture_start_ns < 300000000ull)
                    return;
                g_ime_capture_active = false;
            }
            g_ime_pending = false;
            g_ime_needs_neutral = true;
            g_ime_dbg_buttons = 0;
            bool up = ime_begin();
            slog("[sdl] ime: deferred open after neutral -> %d\n", up ? 1 : 0);
            sync_vk_cursor_state();
            (void)up;
        }
        if (b != g_ime_dbg_buttons) {
            g_ime_dbg_buttons = b;
            unsigned elapsed = (g_ime_running && g_ime_started_ns)
                                   ? (unsigned)((SDL_GetTicksNS() - g_ime_started_ns) / 1000000ull)
                                   : 0u;
            slog("[sdl] ime: pad buttons=0x%08x at %u ms (running=%d pending=%d)\n",
                 b, elapsed, g_ime_running ? 1 : 0, g_ime_pending ? 1 : 0);
        }
        return;
    }
    if (g_ime_needs_neutral) {
        /* The button that confirmed/closed the IME panel is usually still held
         * for a frame or two; swallow input until the controller is neutral so
         * that press does not click something behind the closed panel. */
        if (b != 0 || !triggers_neutral ||
            lx < -dz || lx > dz || ly < -dz || ly > dz ||
            rx < -dz || rx > dz || ry < -dz || ry > dz)
            return;
        g_ime_needs_neutral = false;
    }
    if (native_pad) {
        /* Native mode: the mod reads the raw pad via GLFW; Tessel only keeps
         * Touchpad as the PS4 on-screen keyboard fallback. */
        native_pad_touch_ime((b & ORBIS_PAD_BUTTON_TOUCH_PAD) != 0);
        return;
    }

    bool raw[PAD_BTN_COUNT];
    raw[PAD_BTN_CROSS] = (b & ORBIS_PAD_BUTTON_CROSS) != 0;
    raw[PAD_BTN_CIRCLE] = (b & ORBIS_PAD_BUTTON_CIRCLE) != 0;
    raw[PAD_BTN_SQUARE] = (b & ORBIS_PAD_BUTTON_SQUARE) != 0;
    raw[PAD_BTN_TRIANGLE] = (b & ORBIS_PAD_BUTTON_TRIANGLE) != 0;
    raw[PAD_BTN_UP] = (b & ORBIS_PAD_BUTTON_UP) != 0;
    raw[PAD_BTN_DOWN] = (b & ORBIS_PAD_BUTTON_DOWN) != 0;
    raw[PAD_BTN_LEFT] = (b & ORBIS_PAD_BUTTON_LEFT) != 0;
    raw[PAD_BTN_RIGHT] = (b & ORBIS_PAD_BUTTON_RIGHT) != 0;
    raw[PAD_BTN_L1] = (b & ORBIS_PAD_BUTTON_L1) != 0;
    raw[PAD_BTN_R1] = (b & ORBIS_PAD_BUTTON_R1) != 0;
    raw[PAD_BTN_L3] = (b & ORBIS_PAD_BUTTON_L3) != 0;
    raw[PAD_BTN_R3] = (b & ORBIS_PAD_BUTTON_R3) != 0;
    raw[PAD_BTN_OPTIONS] = (b & ORBIS_PAD_BUTTON_OPTIONS) != 0;
    raw[PAD_BTN_TOUCHPAD] = (b & ORBIS_PAD_BUTTON_TOUCH_PAD) != 0;
    raw[PAD_BTN_R2] = (b & ORBIS_PAD_BUTTON_R2) != 0 ||
                      g_pad.analogButtons.r2 > 110;
    raw[PAD_BTN_L2] = (b & ORBIS_PAD_BUTTON_L2) != 0 ||
                      g_pad.analogButtons.l2 > 110;

    bool scroll_up = false, scroll_down = false;

    if (!g_relative_mouse) {
        /* Menu / inventory cursor mode: 12 px per 60 Hz frame at full stick.
         * L2 is held as Shift (quick-move: Shift + Cross/click); D-pad Left
         * moves the cursor left again.  Action states come from the menu
         * remapping table; protected essentials are always exclusive. */
        bool act[16];
        resolve_pad_actions(PAD_BIND_MENU, raw, act);
        bool cross = act[PAD_M_CLICK];
        bool circle = act[PAD_M_SECONDARY];
        bool options = act[PAD_M_BACK];
        bool up = act[PAD_M_CURSOR_UP];
        bool down = act[PAD_M_CURSOR_DOWN];
        bool left = act[PAD_M_CURSOR_LEFT];
        bool right = act[PAD_M_CURSOR_RIGHT];
        bool l2 = act[PAD_M_QUICK_MOVE];
        bool inv_btn = act[PAD_M_INVENTORY];
        bool off_btn = act[PAD_M_OFFHAND];
        bool touch = act[PAD_M_IME];
        bool r2 = act[PAD_M_CHAT_SEND];
        bool r3 = act[PAD_M_CHAT_TAB];
        scroll_up = act[PAD_M_SCROLL_UP];
        scroll_down = act[PAD_M_SCROLL_DOWN];
        if (g_pad_mode_reset) {
            /* Mode transition: release_all_keys/mouse buttons already ran.
             * Seed edges to the new profile states so a held physical button
             * does not fire a fresh press in the new screen and releasing it
             * cannot leave a synthetic key/mouse button latched. */
            g_pad_mode_reset = false;
            p_cross = cross;
            p_circle = circle;
            p_options = options;
            p_up = up;
            p_down = down;
            p_left = left;
            p_right = right;
            p_square = off_btn;
            p_triangle = inv_btn;
            p_l2 = l2;
            p_l3 = false;
            p_r3 = false;
            p_touch = touch;
            p_menu_cross = cross;
            p_l1 = scroll_up;
            p_r1 = scroll_down;
            l1_repeat_ns = scroll_up ? now + 350000000ull : 0;
            r1_repeat_ns = scroll_down ? now + 350000000ull : 0;
        }
        bool chat_confirm = g_ctl.ime_chat_confirm && g_chat_confirm_active;
        float dx = stick_curve(lx, dz) * (12.0f * 60.0f * dt);
        float dy = stick_curve(ly, dz) * (12.0f * 60.0f * dt);
        if (left) dx -= 8.0f * 60.0f * dt;
        if (right) dx += 8.0f * 60.0f * dt;
        if (up && !chat_confirm) dy -= 8.0f * 60.0f * dt;
        if (down && !chat_confirm) dy += 8.0f * 60.0f * dt;
        push_mouse_motion(dx, dy);
        set_mouse_button(1, cross);
        set_mouse_button(2, false);
        set_mouse_button(3, circle);
        if (chat_confirm) {
            /* Opt-in chat confirm context only: R3 = Tab, D-pad Up/Down =
             * arrows, R2 = Enter (send).  Gated off by default and cleared on
             * exit, so menu/inventory/IME and default mappings are unchanged. */
            if (r3 != p_chat_r3) {
                p_chat_r3 = r3;
                if (r3) {
                    g_chat_confirm_ns = now;
                    set_key(SDL_SCANCODE_TAB, true);
                    set_key(SDL_SCANCODE_TAB, false);
                    slog("[sdl] chat confirm: R3 -> Tab\n");
                }
            }
            if (r2 != p_chat_r2) {
                p_chat_r2 = r2;
                if (r2) {
                    g_chat_confirm_ns = now;
                    set_key(SDL_SCANCODE_RETURN, true);
                    set_key(SDL_SCANCODE_RETURN, false);
                    slog("[sdl] chat confirm: R2 -> Enter (send)\n");
                    chat_confirm_clear();
                }
            }
            if (up != p_up) {
                g_chat_confirm_ns = now;
                set_key(SDL_SCANCODE_UP, up);
            }
            if (down != p_down) {
                g_chat_confirm_ns = now;
                set_key(SDL_SCANCODE_DOWN, down);
            }
        }
        if (options != p_options) {
            p_options = options;
            set_key(SDL_SCANCODE_ESCAPE, options);
            if (options && g_chat_confirm_active) {
                slog("[sdl] chat confirm: Escape closes chat context\n");
                chat_confirm_clear();
            }
        }
        if (off_btn != p_square) { p_square = off_btn; set_key(SDL_SCANCODE_F, off_btn); }
        if (inv_btn != p_triangle) { p_triangle = inv_btn; set_key(SDL_SCANCODE_E, inv_btn); }
        if (cross != p_menu_cross) {
            p_menu_cross = cross;
            if (cross && !g_ime_running && !g_ime_pending) {
                g_menu_probe_active = false;
                g_menu_probe_changed = false;
                g_menu_probe_prefill[0] = '\0';
                g_menu_probe_start_ime = false;
                /* Minecraft focuses an EditBox synchronously on the press;
                 * probe shortly after to confirm it consumes Ctrl+A/C. */
                g_menu_probe_due_ns = now + 30000000ull;
            }
        }
        /* Menu text fields have no GLFW/SDL text-input-start signal on legacy
         * GLFW clients.  Keep Touchpad as an explicit manual fallback for the
         * focused field (the click probe above is the primary auto-open).
         * In-world gameplay keeps Touchpad = Tab below. */
        if (touch != p_touch) {
            p_touch = touch;
            if (touch && !g_ime_running && !g_ime_pending) {
                slog("[sdl] menu touchpad -> StartTextInput\n");
                /* Touchpad is the explicit manual on-screen keyboard fallback,
                 * even when a USB keyboard is connected for direct typing. */
                g_manual_ime_request = true;
                SDL_StartTextInput(NULL);
                g_manual_ime_request = false;
            }
        }
        if (up != p_up) p_up = up;
        if (down != p_down) p_down = down;
        if (left != p_left) p_left = left;
        if (right != p_right) p_right = right;
        if (l2 != p_l2) { p_l2 = l2; set_key(SDL_SCANCODE_LSHIFT, l2); }
        g_pad_left_down = cross;
        g_pad_right_down = circle;
    } else {
        /* In-world gameplay: PS4 console-style layout with its own remapping
         * table. Action states are resolved independently from the menu
         * profile, so remapping one never changes the other. */
        bool act[16];
        resolve_pad_actions(PAD_BIND_GAME, raw, act);
        bool cross = act[PAD_G_JUMP];
        bool circle = act[PAD_G_SNEAK];
        bool options = act[PAD_G_PAUSE];
        bool up = act[PAD_G_PERSPECTIVE];
        bool down = act[PAD_G_DROP];
        bool left = act[PAD_G_PICK_BLOCK];
        bool right = act[PAD_G_CHAT];
        bool l3 = act[PAD_G_SPRINT];
        bool r3 = act[PAD_G_DEBUG];
        bool touch = act[PAD_G_TAB];
        bool inv_btn = act[PAD_G_INVENTORY];
        bool off_btn = act[PAD_G_OFFHAND];
        bool attack_btn = act[PAD_G_ATTACK];
        bool use_btn = act[PAD_G_USE];
        scroll_up = act[PAD_G_SCROLL_UP];
        scroll_down = act[PAD_G_SCROLL_DOWN];
        if (g_pad_mode_reset) {
            g_pad_mode_reset = false;
            p_cross = cross;
            p_circle = circle;
            p_options = options;
            p_up = up;
            p_down = down;
            p_left = left;
            p_right = right;
            p_square = off_btn;
            p_triangle = inv_btn;
            p_l2 = false;
            p_l3 = l3;
            p_r3 = r3;
            p_touch = touch;
            p_l1 = scroll_up;
            p_r1 = scroll_down;
            l1_repeat_ns = scroll_up ? now + 350000000ull : 0;
            r1_repeat_ns = scroll_down ? now + 350000000ull : 0;
        }
        bool w = ly < -dz, s = ly > dz, a = lx < -dz, d = lx > dz;
        set_key(SDL_SCANCODE_W, w);
        set_key(SDL_SCANCODE_S, s);
        set_key(SDL_SCANCODE_A, a);
        set_key(SDL_SCANCODE_D, d);
        static const float look_speed[3] = {0.65f, 1.0f, 1.4f};
        int li = (g_ctl.look_sensitivity < 0 || g_ctl.look_sensitivity > 2)
                     ? 1 : g_ctl.look_sensitivity;
        float dx = stick_curve(rx, dz) * (28.0f * 60.0f * look_speed[li] * dt);
        float dy = stick_curve(ry, dz) * (28.0f * 60.0f * look_speed[li] * dt);
        if (g_ctl.invert_y) dy = -dy;
        push_mouse_motion(dx, dy);
        set_mouse_button(1, attack_btn);
        set_mouse_button(2, left); /* D-pad Left: pick block (middle click) */
        set_mouse_button(3, use_btn);
        if (cross != p_cross) { p_cross = cross; set_key(SDL_SCANCODE_SPACE, cross); }
        if (circle != p_circle) { p_circle = circle; set_key(SDL_SCANCODE_LSHIFT, circle); }
        if (left != p_left) p_left = left;
        if (inv_btn != p_triangle) { p_triangle = inv_btn; set_key(SDL_SCANCODE_E, inv_btn); }
        if (off_btn != p_square) { p_square = off_btn; set_key(SDL_SCANCODE_F, off_btn); }
        if (options != p_options) { p_options = options; set_key(SDL_SCANCODE_ESCAPE, options); }
        if (up != p_up) { p_up = up; set_key(SDL_SCANCODE_F5, up); }
        if (down != p_down) { p_down = down; set_key(SDL_SCANCODE_Q, down); }
        if (right != p_right) {
            p_right = right;
            if (right && g_ctl.ime_chat_confirm) g_chat_entry_hint_ns = now;
            set_key(SDL_SCANCODE_T, right);
        }
        if (g_ctl.sprint_toggle) {
            if (l3 != p_l3) {
                p_l3 = l3;
                if (l3) g_sprint_toggle_on = !g_sprint_toggle_on;
            }
            set_key(SDL_SCANCODE_LCTRL, g_sprint_toggle_on);
        } else {
            if (l3 != p_l3) {
                p_l3 = l3;
                set_key(SDL_SCANCODE_LCTRL, l3);
            }
        }
        if (r3 != p_r3) { p_r3 = r3; set_key(SDL_SCANCODE_F3, r3); }
        if (touch != p_touch) { p_touch = touch; set_key(SDL_SCANCODE_TAB, touch); }
        g_pad_left_down = attack_btn;
        g_pad_right_down = use_btn;
    }

    /* Scroll up/down cycle the hotbar (mouse wheel), works in menus for lists.
     * Bindings are per-profile (menu_scroll_up/down, game_scroll_up/down). */
    bool l1 = scroll_up;
    bool r1 = scroll_down;
    if (l1 != p_l1) {
        p_l1 = l1;
        if (l1) { push_mouse_wheel(0.0f, 1.0f); l1_repeat_ns = now + 350000000ull; }
    } else if (l1 && now >= l1_repeat_ns) {
        push_mouse_wheel(0.0f, 1.0f); l1_repeat_ns = now + 130000000ull;
    }
    if (r1 != p_r1) {
        p_r1 = r1;
        if (r1) { push_mouse_wheel(0.0f, -1.0f); r1_repeat_ns = now + 350000000ull; }
    } else if (r1 && now >= r1_repeat_ns) {
        push_mouse_wheel(0.0f, -1.0f); r1_repeat_ns = now + 130000000ull;
    }

    (void)g_pad_left_down;
    (void)g_pad_right_down;
}

static bool g_poll_auto_pump = true;

/* GLFW's glfwPollEvents() calls SDL_PumpEvents() itself and then drains the
 * queue; without this opt-out the fallback below can re-pump the pad inside the
 * drain loop and flood it with motion events.  Modern SDL-only clients keep the
 * default auto-pump. */
__attribute__((visibility("default")))
void tessel_sdl_poll_pump(int enable) {
    g_poll_auto_pump = enable != 0;
}

void SDL_PumpEvents(void) {
    ime_poll();
    pump_pad();
    pump_usb();
    g_last_pump = mono_ns();
}

bool SDL_PollEvent(SDL_Event *event) {
    if (g_evq_count == 0) {
        ime_poll();
        if (g_evq_count == 0 && g_poll_auto_pump) {
            Uint64 now = mono_ns();
            if (now - g_last_pump >= 8000000ull) {
                pump_pad();
                pump_usb();
                g_last_pump = now;
            }
        }
    }
    return pop_event(event);
}

const bool *SDL_GetKeyboardState(int *numkeys) {
    if (numkeys) *numkeys = SDL_SCANCODE_COUNT;
    return g_keys;
}

SDL_Keymod SDL_GetModState(void) { return g_modstate; }

SDL_MouseButtonFlags SDL_GetMouseState(float *x, float *y) {
    if (x) *x = g_mouse_x;
    if (y) *y = g_mouse_y;
    return g_mouse_buttons;
}

SDL_MouseButtonFlags SDL_GetGlobalMouseState(float *x, float *y) {
    SWin *win = g_input_win ? g_input_win : g_main_win;
    if (!win) {
        for (int i = 0; i < MAX_WINS; i++) {
            if (g_wins[i] && g_wins[i]->alive) { win = g_wins[i]; break; }
        }
    }
    if (x) *x = g_mouse_x + (win ? (float)win->x : 0.0f);
    if (y) *y = g_mouse_y + (win ? (float)win->y : 0.0f);
    return g_mouse_buttons;
}

bool SDL_SetWindowRelativeMouseMode(SDL_Window *window, bool enabled) {
    (void)window;
    if (g_relative_mouse != enabled) {
        release_all_keys();
        usb_release_mouse_except_middle();
        set_mouse_button(1, false);
        set_mouse_button(2, false);
        set_mouse_button(3, false);
        /* Keep the pad edge trackers synchronized on the next pump instead of
         * clearing them: Triangle/Options (or their remapped buttons) are often
         * still held when their screen transition changes mouse mode, and the
         * next pump seeds every tracker to the new profile's action state so a
         * held button neither re-emits E/Escape nor sticks. */
        g_pad_mode_reset = true;
        g_relative_mouse = enabled;
        g_sprint_toggle_on = false;
        if (enabled) {
            chat_confirm_clear();
            g_chat_entry_hint_ns = 0;
            int win_w = 1920, win_h = 1080;
            current_window_size(&win_w, &win_h);
            g_mouse_x = (float)win_w * 0.5f;
            g_mouse_y = (float)win_h * 0.5f;
        }
        slog("[sdl] relative mouse mode %d\n", enabled ? 1 : 0);
        sync_vk_cursor_state();
    }
    return true;
}

bool SDL_GetWindowRelativeMouseMode(SDL_Window *window) {
    (void)window;
    return g_relative_mouse;
}

void SDL_WarpMouseInWindow(SDL_Window *window, float x, float y) {
    (void)window;
    int win_w = 1920, win_h = 1080;
    current_window_size(&win_w, &win_h);
    if (x < 0.0f) x = 0.0f;
    if (y < 0.0f) y = 0.0f;
    if (x > (float)(win_w - 1)) x = (float)(win_w - 1);
    if (y > (float)(win_h - 1)) y = (float)(win_h - 1);
    g_mouse_x = x;
    g_mouse_y = y;
    sync_vk_cursor_state();
}

SDL_Cursor *SDL_CreateSystemCursor(SDL_SystemCursor id) {
    (void)id;
    static int cursor_tokens[32];
    int i = (int)id & 31;
    g_cursor = (SDL_Cursor *)&cursor_tokens[i];
    return g_cursor;
}

SDL_Cursor *SDL_GetDefaultCursor(void) {
    static int token;
    return (SDL_Cursor *)&token;
}

bool SDL_SetCursor(SDL_Cursor *cursor) {
    if (cursor) g_cursor = cursor;
    return true;
}

bool SDL_ShowCursor(void) {
    g_cursor_visible = true;
    sync_vk_cursor_state();
    return true;
}

bool SDL_HideCursor(void) {
    g_cursor_visible = false;
    sync_vk_cursor_state();
    return true;
}

bool SDL_CursorVisible(void) { return g_cursor_visible; }

SDL_Cursor *SDL_GetCursor(void) { return g_cursor; }

void SDL_DestroyCursor(SDL_Cursor *cursor) { (void)cursor; }

/* ---- software cursor ----
 * The PS4 has no hardware cursor through this path, so draw a small arrow
 * directly into the default framebuffer just before the swap.  Filled
 * rectangles via scissor+clear work in any GL profile and need no shaders or
 * VAOs.  All touched state is saved and restored around the overlay. */
typedef unsigned int CGLenum;
typedef unsigned char CGLboolean;
typedef unsigned int CGLbitfield;
typedef unsigned int CGLuint;
typedef int CGLint;
typedef int CGLsizei;
typedef float CGLfloat;

enum {
    CGL_COLOR_BUFFER_BIT = 0x00004000,
    CGL_DITHER = 0x0BD0,
    CGL_SCISSOR_BOX = 0x0C10,
    CGL_SCISSOR_TEST = 0x0C11,
    CGL_COLOR_CLEAR_VALUE = 0x0C22,
    CGL_COLOR_WRITEMASK = 0x0C23,
    CGL_FRAMEBUFFER = 0x8D40,
    CGL_DRAW_FRAMEBUFFER_BINDING = 0x8CA6,
};

static struct {
    bool tried;
    bool ok;
    void (*get_integerv)(CGLenum, CGLint *);
    void (*get_floatv)(CGLenum, CGLfloat *);
    void (*get_booleanv)(CGLenum, CGLboolean *);
    CGLboolean (*is_enabled)(CGLenum);
    void (*enable)(CGLenum);
    void (*disable)(CGLenum);
    void (*scissor)(CGLint, CGLint, CGLsizei, CGLsizei);
    void (*clear_color)(CGLfloat, CGLfloat, CGLfloat, CGLfloat);
    void (*clear)(CGLbitfield);
    void (*color_mask)(CGLboolean, CGLboolean, CGLboolean, CGLboolean);
    void (*bind_framebuffer)(CGLenum, CGLuint);
} g_cgl;

static bool cgl_load(void) {
    if (g_cgl.tried) return g_cgl.ok;
    g_cgl.tried = true;
    g_cgl.get_integerv = (void *)eglGetProcAddress("glGetIntegerv");
    g_cgl.get_floatv = (void *)eglGetProcAddress("glGetFloatv");
    g_cgl.get_booleanv = (void *)eglGetProcAddress("glGetBooleanv");
    g_cgl.is_enabled = (void *)eglGetProcAddress("glIsEnabled");
    g_cgl.enable = (void *)eglGetProcAddress("glEnable");
    g_cgl.disable = (void *)eglGetProcAddress("glDisable");
    g_cgl.scissor = (void *)eglGetProcAddress("glScissor");
    g_cgl.clear_color = (void *)eglGetProcAddress("glClearColor");
    g_cgl.clear = (void *)eglGetProcAddress("glClear");
    g_cgl.color_mask = (void *)eglGetProcAddress("glColorMask");
    g_cgl.bind_framebuffer = (void *)eglGetProcAddress("glBindFramebuffer");
    g_cgl.ok = g_cgl.get_integerv && g_cgl.get_floatv && g_cgl.get_booleanv &&
               g_cgl.is_enabled && g_cgl.enable && g_cgl.disable &&
               g_cgl.scissor && g_cgl.clear_color && g_cgl.clear &&
               g_cgl.color_mask && g_cgl.bind_framebuffer;
    if (!g_cgl.ok) slog("[sdl] cursor: GL entry points unavailable\n");
    return g_cgl.ok;
}

static void cursor_rect(int x, int y_top, int w, int h, int surf_w, int surf_h,
                        float r, float g, float b) {
    if (w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y_top < 0) { h += y_top; y_top = 0; }
    if (x + w > surf_w) w = surf_w - x;
    if (y_top + h > surf_h) h = surf_h - y_top;
    if (w <= 0 || h <= 0) return;
    g_cgl.scissor(x, surf_h - (y_top + h), w, h);
    g_cgl.clear_color(r, g, b, 1.0f);
    g_cgl.clear(CGL_COLOR_BUFFER_BIT);
}

/* Smooth vector arrow matching the Vulkan WSI cursor.  The GL fallback has no
 * per-pixel blend path here (it paints with scissor+clear), so precompute the
 * outline/fill horizontal spans once at 1080p resolution and draw them as 1px
 * rows instead of the old chunky 3x staircase. */
typedef struct { float x, y; } CursorPt;
static const CursorPt g_cursor_arrow[] = {
    { 0.0f, 0.0f },
    { 0.0f, 25.5f },
    { 6.0f, 20.2f },
    { 10.1f, 29.2f },
    { 13.4f, 27.8f },
    { 9.3f, 19.0f },
    { 17.2f, 19.0f },
};

static float cursor_sqrt(float v) {
    if (v <= 0.0f) return 0.0f;
    union { float f; uint32_t u; } x;
    x.f = v;
    x.u = (x.u >> 1) + 0x1fc00000u;
    float y = x.f;
    y = 0.5f * (y + v / y);
    y = 0.5f * (y + v / y);
    y = 0.5f * (y + v / y);
    return y;
}

static float cursor_sdf(float px, float py) {
    const int n = (int)(sizeof(g_cursor_arrow) / sizeof(g_cursor_arrow[0]));
    bool inside = false;
    float min_d2 = 1.0e30f;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        const float xi = g_cursor_arrow[i].x, yi = g_cursor_arrow[i].y;
        const float xj = g_cursor_arrow[j].x, yj = g_cursor_arrow[j].y;
        if (((yi > py) != (yj > py)) &&
            (px < (xj - xi) * (py - yi) / (yj - yi) + xi))
            inside = !inside;
        const float vx = xj - xi, vy = yj - yi;
        const float wx = px - xi, wy = py - yi;
        float t = (wx * vx + wy * vy) / (vx * vx + vy * vy);
        if (t < 0.0f) t = 0.0f;
        else if (t > 1.0f) t = 1.0f;
        const float dx = wx - t * vx, dy = wy - t * vy;
        const float d2 = dx * dx + dy * dy;
        if (d2 < min_d2) min_d2 = d2;
    }
    const float d = cursor_sqrt(min_d2);
    return inside ? d : -d;
}

typedef struct { int x, y, w; } CursorSpan;

static void draw_software_cursor(void) {
    if (!g_cursor_visible || g_relative_mouse) return;
    if (!cgl_load()) return;

    int surf_w = 1920, surf_h = 1080;
    current_window_size(&surf_w, &surf_h);
    /* Keep the cursor the same on-screen size at 720p as at 1080p. */
    float scale = (float)surf_h / 1080.0f;
    if (scale <= 0.0f) scale = 1.0f;
    float inv_scale = 1.0f / scale;

    static bool spans_ready;
    static float spans_scale;
    static CursorSpan dark[256];
    static CursorSpan light[256];
    static int ndark, nlight;
    if (!spans_ready || spans_scale != scale) {
        spans_ready = true;
        spans_scale = scale;
        ndark = nlight = 0;
        int xmin = (int)(-3.0f * scale) - 1;
        int xmax = (int)(22.0f * scale) + 2;
        int ymin = (int)(-2.0f * scale) - 1;
        int ymax = (int)(32.0f * scale) + 2;
        for (int y = ymin; y < ymax; y++) {
            bool in_dark = false, in_light = false;
            int dx0 = 0, lx0 = 0;
            for (int x = xmin; x <= xmax; x++) {
                float sd = cursor_sdf(((float)x + 0.5f) * inv_scale,
                                      ((float)y + 0.5f) * inv_scale);
                bool d = (sd > -1.05f);
                bool l = (sd > 1.05f);
                if (d && !in_dark) { dx0 = x; in_dark = true; }
                if (!d && in_dark) {
                    if (ndark < 256) { dark[ndark].x = dx0; dark[ndark].y = y; dark[ndark].w = x - dx0; ndark++; }
                    in_dark = false;
                }
                if (l && !in_light) { lx0 = x; in_light = true; }
                if (!l && in_light) {
                    if (nlight < 256) { light[nlight].x = lx0; light[nlight].y = y; light[nlight].w = x - lx0; nlight++; }
                    in_light = false;
                }
            }
            if (in_dark && ndark < 256) { dark[ndark].x = dx0; dark[ndark].y = y; dark[ndark].w = xmax + 1 - dx0; ndark++; }
            if (in_light && nlight < 256) { light[nlight].x = lx0; light[nlight].y = y; light[nlight].w = xmax + 1 - lx0; nlight++; }
        }
    }

    int cx = (int)(g_mouse_x + 0.5f);
    int cy = (int)(g_mouse_y + 0.5f);

    CGLint prev_fbo = 0;
    CGLint scissor_box[4] = {0, 0, surf_w, surf_h};
    CGLfloat clear_col[4] = {0, 0, 0, 0};
    CGLboolean color_mask[4] = {1, 1, 1, 1};
    g_cgl.get_integerv(CGL_DRAW_FRAMEBUFFER_BINDING, &prev_fbo);
    g_cgl.get_integerv(CGL_SCISSOR_BOX, scissor_box);
    g_cgl.get_floatv(CGL_COLOR_CLEAR_VALUE, clear_col);
    g_cgl.get_booleanv(CGL_COLOR_WRITEMASK, color_mask);
    CGLboolean scissor_on = g_cgl.is_enabled(CGL_SCISSOR_TEST);
    CGLboolean dither_on = g_cgl.is_enabled(CGL_DITHER);

    g_cgl.bind_framebuffer(CGL_FRAMEBUFFER, 0);
    g_cgl.disable(CGL_DITHER);
    g_cgl.enable(CGL_SCISSOR_TEST);
    g_cgl.color_mask(1, 1, 1, 1);

    for (int i = 0; i < ndark; i++)
        cursor_rect(cx + dark[i].x, cy + dark[i].y, dark[i].w, 1, surf_w, surf_h,
                    0.06f, 0.08f, 0.12f);
    for (int i = 0; i < nlight; i++)
        cursor_rect(cx + light[i].x, cy + light[i].y, light[i].w, 1, surf_w, surf_h,
                    0.985f, 0.99f, 1.0f);

    g_cgl.color_mask(color_mask[0], color_mask[1], color_mask[2], color_mask[3]);
    g_cgl.clear_color(clear_col[0], clear_col[1], clear_col[2], clear_col[3]);
    g_cgl.scissor(scissor_box[0], scissor_box[1], scissor_box[2], scissor_box[3]);
    g_cgl.bind_framebuffer(CGL_FRAMEBUFFER, (CGLuint)prev_fbo);
    if (dither_on) g_cgl.enable(CGL_DITHER); else g_cgl.disable(CGL_DITHER);
    if (scissor_on) g_cgl.enable(CGL_SCISSOR_TEST); else g_cgl.disable(CGL_SCISSOR_TEST);
}

/* ---- text / clipboard ---- */
bool SDL_StartTextInput(SDL_Window *window) {
    (void)window;
    bool have_probe_prefill = g_menu_probe_start_ime;
    g_menu_probe_due_ns = 0;
    g_menu_probe_active = false;
    g_menu_probe_changed = false;
    g_menu_probe_start_ime = false;
    g_text_input_active = true;
    /* With USB mouse/keyboard enabled and a keyboard connected, text fields
     * accept direct typing: mark text input active without raising the PS4
     * IME dialog (Touchpad still forces the manual IME fallback above). */
    if (!g_manual_ime_request && g_ctl.mouse_keyboard && g_kbd_connected &&
        !g_ime_running && !g_ime_pending) {
        g_ime_chat_confirm = false;
        g_chat_entry_hint_ns = 0;
        slog("[sdl] StartTextInput (USB keyboard direct)\n");
        return true;
    }
    g_ime_needs_neutral = true;
    if (g_ctl.ime_chat_confirm) {
        Uint64 now = SDL_GetTicksNS();
        bool recent = g_chat_entry_hint_ns && now >= g_chat_entry_hint_ns &&
                      now - g_chat_entry_hint_ns <= CHAT_ENTRY_HINT_NS;
        bool chat = g_chat_confirm_active || recent;
        g_chat_entry_hint_ns = 0;
        if (!g_ime_running && !g_ime_pending)
            g_ime_chat_confirm = chat;
        else if (chat)
            g_ime_chat_confirm = true;
    } else {
        g_ime_chat_confirm = false;
    }
    slog("[sdl] StartTextInput\n");
    if (!g_ime_running && !g_ime_pending) {
        g_ime_pending = true;
        if (have_probe_prefill) {
            /* The click probe already sent Ctrl+A/C and Minecraft copied the
             * focused field's selected text.  Reuse it directly so the IME
             * opens as soon as the controller is neutral (no second 300 ms
             * capture wait); Ctrl+A also left the text selected for replace. */
            snprintf(g_ime_prefill, sizeof(g_ime_prefill), "%s",
                     g_menu_probe_prefill);
            g_ime_prefill_have = g_ime_prefill[0] != '\0';
            g_ime_capture_active = false;
            g_ime_capture_start_ns = SDL_GetTicksNS();
            g_menu_probe_prefill[0] = '\0';
            sync_vk_cursor_state();
        } else {
            g_ime_prefill_have = false;
            g_ime_prefill[0] = '\0';
            g_ime_capture_active = true;
            g_ime_capture_start_ns = SDL_GetTicksNS();
            /* Copy the focused Minecraft EditBox's current text into the shim
             * clipboard so the PS4 IME can open prefilled and editable. Ctrl+A
             * also leaves the old text selected, so confirming the IME replaces
             * it with the edited value instead of appending to it. */
            set_key(SDL_SCANCODE_LCTRL, true);
            set_key(SDL_SCANCODE_A, true);
            set_key(SDL_SCANCODE_A, false);
            set_key(SDL_SCANCODE_C, true);
            set_key(SDL_SCANCODE_C, false);
            set_key(SDL_SCANCODE_LCTRL, false);
            sync_vk_cursor_state();
        }
    }
    return true;
}

bool SDL_StartTextInputWithProperties(SDL_Window *window, SDL_PropertiesID props) {
    (void)props;
    return SDL_StartTextInput(window);
}

bool SDL_TextInputActive(SDL_Window *window) {
    (void)window;
    return g_text_input_active;
}

bool SDL_StopTextInput(SDL_Window *window) {
    (void)window;
    g_menu_probe_due_ns = 0;
    g_menu_probe_active = false;
    g_menu_probe_changed = false;
    g_text_input_active = false;
    chat_confirm_clear();
    g_ime_chat_confirm = false;
    g_chat_entry_hint_ns = 0;
    slog("[sdl] StopTextInput\n");
    g_ime_capture_active = false;
    g_ime_prefill_have = false;
    g_ime_prefill[0] = '\0';
    if (g_ime_pending) {
        g_ime_pending = false;
        sync_vk_cursor_state();
    }
    ime_close();
    return true;
}

bool SDL_SetTextInputArea(SDL_Window *window, const SDL_Rect *rect, int cursor) {
    (void)window;
    (void)rect;
    (void)cursor;
    return true;
}

bool SDL_ClearComposition(SDL_Window *window) {
    (void)window;
    return true;
}

bool SDL_HasScreenKeyboardSupport(void) { return true; }

bool SDL_ScreenKeyboardShown(SDL_Window *window) {
    (void)window;
    return g_ime_running;
}

char *SDL_GetClipboardText(void) {
    const char *src = g_clipboard ? g_clipboard : "";
    size_t len = strlen(src);
    char *out = (char *)malloc(len + 1);
    if (!out) return NULL;
    memcpy(out, src, len + 1);
    return out;
}

bool SDL_HasClipboardText(void) {
    return g_clipboard != NULL && g_clipboard[0] != '\0';
}

bool SDL_SetClipboardText(const char *text) {
    if (g_menu_probe_active) {
        g_menu_probe_changed = true;
        snprintf(g_menu_probe_prefill, sizeof(g_menu_probe_prefill), "%s",
                 text ? text : "");
    }
    if (g_ime_capture_active) {
        snprintf(g_ime_prefill, sizeof(g_ime_prefill), "%s", text ? text : "");
        g_ime_prefill_have = true;
        g_ime_capture_active = false;
        slog("[sdl] ime: captured field text len=%u\n",
             (unsigned)strlen(g_ime_prefill));
    }
    free(g_clipboard);
    g_clipboard = text ? strdup(text) : NULL;
    return true;
}

/* ---- misc ---- */
bool SDL_Init(SDL_InitFlags flags) {
    (void)flags;
    if (!g_start_ns) g_start_ns = mono_ns();
    load_runtime_env();
    orbis_set_log(orbis_slog);
    if (tessel_diag_verbose_enabled()) {
        setenv("MESA_LOG_FILE", "/data/tessel/mesa.log", 1);
        setenv("MESA_LOG_LEVEL", "info", 0);
    } else {
        setenv("MESA_LOG", "null", 1);
        setenv("MESA_LOG_LEVEL", "error", 1);
        setenv("MESA_LOG_FILE", "/dev/null", 1);
    }
    gl_attr_defaults();
    slog("[sdl] SDL_Init flags=0x%llx build 2\n", (unsigned long long)flags);
    return true;
}

void SDL_Quit(void) {
    ime_shutdown();
    usb_shutdown();
    g_usb_running = false;
    release_all_keys();
    g_pad_mouse_buttons = 0;
    g_usb_mouse_buttons = 0;
    if (g_pad_fd >= 0) {
        scePadClose(g_pad_fd);
        g_pad_fd = -1;
    }
    g_pad_tried = false;
    memset(&g_pad, 0, sizeof g_pad);
    g_pad_last_ns = 0;
    g_pad_left_down = g_pad_right_down = false;
    reset_pad_edges();
    g_evq_head = g_evq_tail = g_evq_count = 0;
    g_mouse_buttons = 0;
    g_relative_mouse = false;
    g_text_input_active = false;
    g_ime_pending = false;
    g_ime_running = false;
    g_ime_needs_neutral = false;
    g_ime_capture_active = false;
    g_ime_prefill_have = false;
    g_ime_prefill[0] = '\0';
    g_sprint_toggle_on = false;
    g_pad_mode_reset = false;
    g_chat_entry_hint_ns = 0;
    g_ime_chat_confirm = false;
    g_chat_confirm_active = false;
    g_chat_confirm_ns = 0;
    p_chat_r2 = p_chat_r3 = false;
    g_menu_probe_due_ns = 0;
    g_menu_probe_active = false;
    g_menu_probe_changed = false;
    g_menu_probe_start_ime = false;
    g_menu_probe_prefill[0] = '\0';
    g_modstate = (SDL_Keymod)0;
    g_cursor_visible = true;
    free(g_clipboard);
    g_clipboard = NULL;
    slog("[sdl] SDL_Quit\n");
}

bool SDL_SetHint(const char *name, const char *value) {
    (void)name;
    (void)value;
    return true;
}

bool SDL_SetAppMetadataProperty(const char *name, const char *value) {
    (void)name;
    (void)value;
    return true;
}

void SDL_SetLogPriorities(SDL_LogPriority priority) { (void)priority; }
void SDL_SetLogOutputFunction(SDL_LogOutputFunction callback, void *userdata) {
    (void)callback;
    (void)userdata;
}

bool SDL_OpenURL(const char *url) {
    slog("[sdl] OpenURL %s\n", url ? url : "");
    return true;
}

bool SDL_ShowSimpleMessageBox(SDL_MessageBoxFlags flags, const char *title, const char *message,
                              SDL_Window *window) {
    (void)flags;
    (void)window;
    slog("[sdl] MessageBox '%s': %s\n", title ? title : "", message ? message : "");
    return true;
}

bool SDL_ShowMessageBox(const SDL_MessageBoxData *data, int *buttonid) {
    if (data)
        slog("[sdl] MessageBox '%s': %s\n", data->title ? data->title : "",
             data->message ? data->message : "");
    if (buttonid) *buttonid = data && data->numbuttons > 0 && data->buttons ? data->buttons[0].buttonID : 0;
    return true;
}

/* ---- Vulkan loader bridge ----
 * Minecraft 26.4's RenderPearl Vulkan backend loads libvulkan.so.1 through
 * LWJGL.  The PS4 native library is a PRX exposing vkGetInstanceProcAddr on
 * top of Mesa RADV/Orbis.  SDL's Vulkan entry points share the same loaded
 * module and use RADV's VK_EXT_headless_surface, which the Orbis WSI turns
 * into the video-out scan-out. */
static int32_t g_vk_mod = -1;
static void *g_vk_gipa;
static bool g_vk_loaded;
static char g_vk_path[256] = "/data/tessel/natives/libvulkan.so.1";

/* LWJGL's dlopen bridge loads the PRX before SDL_Vulkan_LoadLibrary() is
 * called.  Reuse that loaded module (matching handles and function addresses)
 * and only fall back to loading it ourselves when it is not present. */
static bool find_loaded_vulkans(void) {
    OrbisKernelModule mods[128];
    size_t avail = 0;
    int32_t r = sceKernelGetModuleList(mods, 128, &avail);
    if (r < 0) {
        slog("[sdl] sceKernelGetModuleList failed 0x%08x avail=%llu\n",
             (unsigned)r, (unsigned long long)avail);
        return false;
    }
    size_t n = avail < 128 ? avail : 128;
    for (size_t i = 0; i < n; i++) {
        OrbisKernelModuleInfo info;
        memset(&info, 0, sizeof(info));
        info.size = sizeof(info);
        if (sceKernelGetModuleInfo(mods[i], &info) < 0) continue;
        info.name[sizeof(info.name) - 1] = '\0';
        if (strstr(info.name, "libvulkan.so.1") != NULL) {
            g_vk_mod = (int32_t)mods[i];
            g_vk_path[0] = '\0';
            snprintf(g_vk_path, sizeof(g_vk_path), "%s", info.name);
            slog("[sdl] found loaded libvulkan mod=0x%08x name=%s\n",
                 (unsigned)g_vk_mod, info.name);
            return true;
        }
    }
    slog("[sdl] no loaded libvulkan module among %llu modules\n",
         (unsigned long long)n);
    return false;
}

static bool ensure_vk_loader(void) {
    if (g_vk_loaded) return true;
    int32_t mod = -1;
    if (find_loaded_vulkans()) {
        mod = g_vk_mod;
    } else {
        mod = (int32_t)sceKernelLoadStartModule(
            "/data/tessel/natives/libvulkan.so.1", 0, NULL, 0, NULL, NULL);
        if (mod < 0) {
            set_error("load libvulkan.so.1 failed 0x%08x", (unsigned)mod);
            slog("[sdl] load libvulkan.so.1 failed 0x%08x\n", (unsigned)mod);
            return false;
        }
        g_vk_mod = mod;
        slog("[sdl] loaded libvulkan.so.1 mod=0x%08x\n", (unsigned)mod);
    }
    void *p = NULL;
    int32_t r = sceKernelDlsym(mod, "vkGetInstanceProcAddr", &p);
    if (r < 0 || !p) {
        set_error("vkGetInstanceProcAddr not found 0x%08x", (unsigned)r);
        slog("[sdl] vkGetInstanceProcAddr not found 0x%08x\n", (unsigned)r);
        return false;
    }
    g_vk_gipa = p;
    g_vk_loaded = true;
    void *cp = NULL;
    int32_t cr = sceKernelDlsym(mod, "tessel_vk_cursor_state", &cp);
    if (cr == 0 && cp) {
        g_vk_cursor_state_fn = (void (*)(int, int, int))cp;
        sync_vk_cursor_state();
        slog("[sdl] Vulkan software cursor hook ready\n");
    } else {
        slog("[sdl] Vulkan software cursor hook unavailable 0x%08x\n", (unsigned)cr);
    }
    slog("[sdl] Vulkan loader ready mod=0x%08x gipa=%p path=%s\n",
         (unsigned)mod, p, g_vk_path);
    return true;
}

bool SDL_Vulkan_LoadLibrary(const char *path) {
    if (path) slog("[sdl] SDL_Vulkan_LoadLibrary enter path=%s\n", path);
    if (!ensure_vk_loader()) return false;
    slog("[sdl] SDL_Vulkan_LoadLibrary ready mod=0x%08x gipa=%p\n",
         (unsigned)g_vk_mod, g_vk_gipa);
    return true;
}

void SDL_Vulkan_UnloadLibrary(void) {
    /* checkBackendAvailable() calls unload while LWJGL still owns its handle. */
    slog("[sdl] SDL_Vulkan_UnloadLibrary (no-op)\n");
}

SDL_FunctionPointer SDL_Vulkan_GetVkGetInstanceProcAddr(void) {
    if (!ensure_vk_loader()) return NULL;
    slog("[sdl] SDL_Vulkan_GetVkGetInstanceProcAddr -> %p\n", g_vk_gipa);
    return (SDL_FunctionPointer)g_vk_gipa;
}

char const *const *SDL_Vulkan_GetInstanceExtensions(Uint32 *count) {
    static const char *const exts[] = {
        "VK_KHR_surface",
        "VK_EXT_headless_surface",
    };
    if (count) *count = 2;
    slog("[sdl] SDL_Vulkan_GetInstanceExtensions n=2\n");
    return exts;
}

bool SDL_Vulkan_GetPresentationSupport(VkInstance instance, VkPhysicalDevice physicalDevice,
                                       Uint32 queueFamilyIndex) {
    (void)instance;
    (void)physicalDevice;
    (void)queueFamilyIndex;
    return true; /* wsi_headless_surface_get_support returns VK_TRUE */
}

bool SDL_Vulkan_CreateSurface(SDL_Window *window, VkInstance instance,
                              const struct VkAllocationCallbacks *allocator, VkSurfaceKHR *surface) {
    (void)window;
    slog("[sdl] SDL_Vulkan_CreateSurface enter instance=%p window=%p\n",
         (void *)instance, (void *)window);
    if (!ensure_vk_loader()) return false;

    typedef void *(*GipaFn)(void *, const char *);
    typedef int32_t (*CreateHeadlessSurfaceFn)(void *, const void *, const void *, uint64_t *);

    GipaFn gipa = (GipaFn)g_vk_gipa;
    CreateHeadlessSurfaceFn create_headless = (CreateHeadlessSurfaceFn)(uintptr_t)gipa(
        (void *)instance, "vkCreateHeadlessSurfaceEXT");
    if (!create_headless) {
        set_error("vkCreateHeadlessSurfaceEXT unavailable");
        slog("[sdl] vkCreateHeadlessSurfaceEXT unavailable\n");
        return false;
    }

    struct HeadlessSurfaceCreateInfo {
        int32_t sType;      /* VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT */
        uint32_t pad;
        const void *pNext;
        uint32_t flags;
    } ci = { 1000256000, 0, NULL, 0 };

    int32_t rc = create_headless((void *)instance, &ci, (const void *)allocator,
                                 (uint64_t *)surface);
    if (rc != 0) {
        set_error("vkCreateHeadlessSurfaceEXT failed %d", (int)rc);
        slog("[sdl] vkCreateHeadlessSurfaceEXT failed %d\n", (int)rc);
        return false;
    }
    slog("[sdl] Vulkan headless surface created rc=%d surface=%p\n",
         (int)rc, (void *)(uintptr_t)(surface ? *surface : 0));
    return true;
}
