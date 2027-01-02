// tessel launcher UI: a PlayStation-style menu drawn with the Scene2D
// rectangle/text primitives (1920x1080, Gontserrat).
//
// This header is shared with the host-side preview renderer so the design can
// be rendered to a PNG with the exact same drawing code used on the PS4.

#pragma once

#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cmath>

#ifdef LAUNCHER_HOST_PREVIEW
#include "preview_scene2d.h"
#endif
#include "text_render.h"
#include "tessel_theme.h"
#include "lucide_icons.h"

#include "mc_version.h"
#include "overrides.h"
#include "auth.h"
#include "play_mode.h"
#include "mc_install.h"
#include "controls.h"
#include "profiles.h"
#include "diagnostics.h"
#include "fabric.h"
#include "fabric_api.h"
#include "screenshots.h"
#include "resource_packs.h"
#include "crash_report.h"
#include "qr_code.h"
#include "worlds.h"
#include "world_manager.h"
#include "whats_new.h"
#include "update_checker.h"
#include "modrinth.h"
#include "sodium_iris.h"

#ifndef TESSEL_VERSION
#define TESSEL_VERSION "1.29"
#endif

// ---------------------------------------------------------------------------
// Shared menu model (used by main.cpp for navigation and logging).
// ---------------------------------------------------------------------------

enum Page {
    P_HOME, P_ACCOUNTS, P_VERSIONS, P_PROFILES, P_PROFILE_DETAIL,
    P_PROFILE_DELETE, P_PROFILE_FABRIC_API, P_SCREENSHOTS, P_SCREENSHOT_VIEW,
    P_SETTINGS, P_CONTROLS, P_SETTINGS_BACKUP, P_SETTINGS_IMPORT_CONFIRM,
    P_RESOURCE_PACKS, P_CRASH_REPORT, P_WORLDS, P_WORLD_DETAIL,
    P_WORLD_BACKUPS, P_WORLD_RESTORE, P_WORLD_DELETE, P_MODRINTH, P_WHATS_NEW,
    P_PROFILE_SODIUM_IRIS, P_DISABLE_OVERRIDES_CONFIRM,
    P_PLAY_OFFLINE_CONFIRM, P_CONTROLS_BINDINGS, P_COUNT
};

enum Action {
    A_PLAY, A_OPEN_PROFILES, A_OPEN_ACCOUNTS, A_OPEN_VERSIONS,
    A_OPEN_SETTINGS, A_OPEN_CONTROLS, A_BACK, A_SIGNIN, A_NETTEST, A_CONTROL_CYCLE,
    A_RENAME_OFFLINE, A_DIAG_CYCLE, A_REPORT_BUG, A_INSTALL_FABRIC,
    A_PROFILE_SET_ACTIVE, A_PROFILE_RAM_CYCLE, A_PROFILE_JVM_EDIT,
    A_PROFILE_RENAME, A_PROFILE_DELETE, A_PROFILE_SCREENSHOTS,
    A_PROFILE_INSTALL_FABRIC_API, A_DELETE_CONFIRM, A_FABRIC_API_CONFIRM,
    A_SCREENSHOT_VIEW, A_OPEN_SETTINGS_BACKUP, A_EXPORT_SETTINGS,
    A_IMPORT_SETTINGS, A_IMPORT_CONFIRM, A_PROFILE_RESOURCE_PACKS,
    A_OPEN_CRASH_REPORT, A_PROFILE_WORLDS, A_WORLD_BACKUP,
    A_WORLD_RESTORE_LIST, A_WORLD_RESTORE_CONFIRM, A_WORLD_DELETE,
    A_WORLD_DELETE_CONFIRM, A_OPEN_WHATS_NEW, A_PROFILE_COLOR_CYCLE,
    A_UPDATE_CHECK, A_UPDATE_QUIET_CYCLE, A_OPEN_MODRINTH,
    A_PROFILE_INSTALL_SODIUM_IRIS, A_SODIUM_IRIS_CONFIRM,
    A_PROFILE_RESOLUTION_CYCLE, A_PROFILE_GRAPHICS_CYCLE,
    A_DISABLE_OVERRIDES, A_DISABLE_OVERRIDES_CONFIRM,
    A_PROFILE_PERFORMANCE_CYCLE, A_PLAY_OFFLINE_CONFIRM,
    A_PROFILE_ONLINE_SKINS_CYCLE, A_PROFILE_NATIVE_CONTROLLER_CYCLE,
    A_OPEN_CONTROLS_BINDINGS, A_CONTROLS_BIND_PROFILE_CYCLE,
    A_CONTROLS_BIND_CYCLE, A_CONTROLS_BIND_RESET
};

static const char BUG_REPORT_URL[] = CRASH_ISSUE_URL;

struct Item { const char *label; Action action; };

static const Item HOME_ITEMS[] = {
    {"Play", A_PLAY},
    {"Profiles", A_OPEN_PROFILES},
    {"Accounts", A_OPEN_ACCOUNTS},
    {"Versions", A_OPEN_VERSIONS},
    {"Settings", A_OPEN_SETTINGS},
};
static const Item ACCOUNT_ITEMS[] = {
    {"Microsoft sign-in (unavailable)", A_SIGNIN},
    {"Rename offline account", A_RENAME_OFFLINE},
    {"Back", A_BACK},
};
static const Item VERSION_ITEMS[] = {
    {"Back", A_BACK},
};
static const Item PROFILE_ITEMS[] = {
    {"Back", A_BACK},
};
static const Item PROFILE_DETAIL_ITEMS[] = {
    {"Set active profile", A_PROFILE_SET_ACTIVE},
    {"Memory (RAM)", A_PROFILE_RAM_CYCLE},
    {"Extra JVM options", A_PROFILE_JVM_EDIT},
    {"Rename profile", A_PROFILE_RENAME},
    {"Delete profile", A_PROFILE_DELETE},
    {"Worlds", A_PROFILE_WORLDS},
    {"Screenshots", A_PROFILE_SCREENSHOTS},
    {"Install Fabric API", A_PROFILE_INSTALL_FABRIC_API},
    {"Resource packs", A_PROFILE_RESOURCE_PACKS},
    {"Profile color", A_PROFILE_COLOR_CYCLE},
    {"Browse Modrinth", A_OPEN_MODRINTH},
    {"Install Sodium + Iris", A_PROFILE_INSTALL_SODIUM_IRIS},
    {"Resolution", A_PROFILE_RESOLUTION_CYCLE},
    {"Graphics backend", A_PROFILE_GRAPHICS_CYCLE},
    {"Performance", A_PROFILE_PERFORMANCE_CYCLE},
    {"Online skins (needs internet)", A_PROFILE_ONLINE_SKINS_CYCLE},
    {"Native controller (mods)", A_PROFILE_NATIVE_CONTROLLER_CYCLE},
    {"Back", A_BACK},
};

// The Graphics backend row (index 13) is shown only for versions where the
// opt-in OpenGL backend is viable (currently 26.4.1). The Resolution row
// (index 12) is hidden for LWJGL 2 and pre-1.6 profiles because that setting
// only applies to LWJGL 3 profiles (those stay at 1080p). The Online skins row
// (index 15) is shown only for versions whose offline Services key loading was
// checked (currently exact 1.21.11 and 26.4.1). The Native controller (mods)
// row (index 16) is Experimental and shown only for exact 1.21.11.
static inline bool profile_graphics_backend_available(const LaunchProfile *p) {
    return p && mc_version_id_opengl_backend_viable(p->version);
}

static inline bool profile_resolution_available(const LaunchProfile *p) {
    if (!p || !p->version[0]) return true;
    McNativePlan plan = mc_version_id_plan_estimate(p->version, NULL);
    return mc_native_plan_uses_lwjgl3(plan);
}

static inline bool profile_online_skins_available(const LaunchProfile *p) {
    return p && mc_version_id_supports_online_skins(p->version);
}

static inline bool profile_native_controller_available(const LaunchProfile *p) {
    return p && mc_version_id_supports_native_controller(p->version);
}

static inline int profile_detail_row_count(const LaunchProfile *p) {
    const int n = (int)(sizeof(PROFILE_DETAIL_ITEMS) /
                        sizeof(PROFILE_DETAIL_ITEMS[0]));
    int count = n;
    if (!profile_resolution_available(p)) count--;
    if (!profile_graphics_backend_available(p)) count--;
    if (!profile_online_skins_available(p)) count--;
    if (!profile_native_controller_available(p)) count--;
    return count;
}

static inline int profile_detail_row_item(int row, const LaunchProfile *p) {
    const int n = (int)(sizeof(PROFILE_DETAIL_ITEMS) /
                        sizeof(PROFILE_DETAIL_ITEMS[0]));
    if (row < 0) return -1;
    bool show_resolution = profile_resolution_available(p);
    bool show_graphics = profile_graphics_backend_available(p);
    bool show_online_skins = profile_online_skins_available(p);
    bool show_native_controller = profile_native_controller_available(p);
    int out = 0;
    for (int item = 0; item < n; item++) {
        if (item == 12 && !show_resolution) continue;
        if (item == 13 && !show_graphics) continue;
        if (item == 15 && !show_online_skins) continue;
        if (item == 16 && !show_native_controller) continue;
        if (out == row) return item;
        out++;
    }
    return -1;
}

static const Item PROFILE_DELETE_ITEMS[] = {
    {"Delete profile (keep game folder)", A_DELETE_CONFIRM},
    {"Cancel", A_BACK},
};
static const Item PROFILE_FABRIC_API_ITEMS[] = {
    {"Install Fabric API", A_FABRIC_API_CONFIRM},
    {"Cancel", A_BACK},
};
static const Item PROFILE_SODIUM_IRIS_ITEMS[] = {
    {"Install Sodium + Iris", A_SODIUM_IRIS_CONFIRM},
    {"Cancel", A_BACK},
};
static const Item WORLD_LIST_ITEMS[] = {
    {"Back", A_BACK},
};
static const Item WORLD_DETAIL_ITEMS[] = {
    {"Back up world", A_WORLD_BACKUP},
    {"Restore from backup", A_WORLD_RESTORE_LIST},
    {"Delete world", A_WORLD_DELETE},
    {"Back", A_BACK},
};
static const Item WORLD_RESTORE_ITEMS[] = {
    {"Restore backup (replaces world)", A_WORLD_RESTORE_CONFIRM},
    {"Cancel", A_BACK},
};
static const Item WORLD_DELETE_ITEMS[] = {
    {"Delete world permanently", A_WORLD_DELETE_CONFIRM},
    {"Cancel", A_BACK},
};
static const Item SCREENSHOT_ITEMS[] = {
    {"Back", A_BACK},
};
static const Item RESOURCE_PACK_ITEMS[] = {
    {"Back", A_BACK},
};
static const Item CRASH_ITEMS[] = {
    {"Back", A_BACK},
};
static const Item SETTING_ITEMS[] = {
    {"Test network (Mojang manifest)", A_NETTEST},
    {"Controls", A_OPEN_CONTROLS},
    {"Diagnostic logging", A_DIAG_CYCLE},
    {"Report a bug", A_REPORT_BUG},
    {"Install Fabric", A_INSTALL_FABRIC},
    {"Crash report", A_OPEN_CRASH_REPORT},
    {"Back up settings", A_OPEN_SETTINGS_BACKUP},
    {"What's new", A_OPEN_WHATS_NEW},
    {"Check for updates", A_UPDATE_CHECK},
    {"Quiet startup check", A_UPDATE_QUIET_CYCLE},
    {"Disable runtime_env.cfg", A_DISABLE_OVERRIDES},
    {"Back", A_BACK},
};
static const Item OVERRIDE_DISABLE_ITEMS[] = {
    {"Disable runtime_env.cfg", A_DISABLE_OVERRIDES_CONFIRM},
    {"Cancel", A_BACK},
};
static const Item SETTINGS_BACKUP_ITEMS[] = {
    {"Export settings", A_EXPORT_SETTINGS},
    {"Import settings", A_IMPORT_SETTINGS},
    {"Back", A_BACK},
};
static const Item SETTINGS_IMPORT_CONFIRM_ITEMS[] = {
    {"Import and overwrite settings", A_IMPORT_CONFIRM},
    {"Cancel", A_BACK},
};
static const Item CONTROL_ITEMS[] = {
    {"Look sensitivity", A_CONTROL_CYCLE},
    {"Invert Y axis", A_CONTROL_CYCLE},
    {"Sprint mode", A_CONTROL_CYCLE},
    {"Swap L2 / R2", A_CONTROL_CYCLE},
    {"Swap Triangle / Square", A_CONTROL_CYCLE},
    {"Stick deadzone", A_CONTROL_CYCLE},
    {"IME chat confirm mode", A_CONTROL_CYCLE},
    {"Mouse and keyboard", A_CONTROL_CYCLE},
    {"Mouse sensitivity", A_CONTROL_CYCLE},
    {"Button remapping", A_OPEN_CONTROLS_BINDINGS},
    {"Back", A_BACK},
};
// Row layout for P_CONTROLS_BINDINGS is dynamic (15 menu actions or 16
// in-game actions); main.cpp computes the count/actions, while this array
// provides the maximum fixed shape for PAGE_ITEMS.
static const Item CONTROLS_BIND_ITEMS[] = {
    {"Profile: Menus", A_CONTROLS_BIND_PROFILE_CYCLE},
    {"Action 1", A_CONTROLS_BIND_CYCLE}, {"Action 2", A_CONTROLS_BIND_CYCLE},
    {"Action 3", A_CONTROLS_BIND_CYCLE}, {"Action 4", A_CONTROLS_BIND_CYCLE},
    {"Action 5", A_CONTROLS_BIND_CYCLE}, {"Action 6", A_CONTROLS_BIND_CYCLE},
    {"Action 7", A_CONTROLS_BIND_CYCLE}, {"Action 8", A_CONTROLS_BIND_CYCLE},
    {"Action 9", A_CONTROLS_BIND_CYCLE}, {"Action 10", A_CONTROLS_BIND_CYCLE},
    {"Action 11", A_CONTROLS_BIND_CYCLE}, {"Action 12", A_CONTROLS_BIND_CYCLE},
    {"Action 13", A_CONTROLS_BIND_CYCLE}, {"Action 14", A_CONTROLS_BIND_CYCLE},
    {"Action 15", A_CONTROLS_BIND_CYCLE}, {"Action 16", A_CONTROLS_BIND_CYCLE},
    {"Reset to default", A_CONTROLS_BIND_RESET},
    {"Back", A_BACK},
};
static const Item MODRINTH_ITEMS[] = {
    {"Browse Modrinth", A_OPEN_MODRINTH},
};
static const Item WHATS_NEW_ITEMS[] = {
    {"Back", A_BACK},
};
static const Item PLAY_OFFLINE_CONFIRM_ITEMS[] = {
    {"Play offline", A_PLAY_OFFLINE_CONFIRM},
    {"Cancel", A_BACK},
};

static const Item *PAGE_ITEMS[P_COUNT] = {
    HOME_ITEMS, ACCOUNT_ITEMS, VERSION_ITEMS, PROFILE_ITEMS,
    PROFILE_DETAIL_ITEMS, PROFILE_DELETE_ITEMS, PROFILE_FABRIC_API_ITEMS,
    SCREENSHOT_ITEMS, SCREENSHOT_ITEMS, SETTING_ITEMS, CONTROL_ITEMS,
    SETTINGS_BACKUP_ITEMS, SETTINGS_IMPORT_CONFIRM_ITEMS, RESOURCE_PACK_ITEMS,
    CRASH_ITEMS, WORLD_LIST_ITEMS, WORLD_DETAIL_ITEMS, WORLD_LIST_ITEMS,
    WORLD_RESTORE_ITEMS, WORLD_DELETE_ITEMS, MODRINTH_ITEMS, WHATS_NEW_ITEMS,
    PROFILE_SODIUM_IRIS_ITEMS, OVERRIDE_DISABLE_ITEMS,
    PLAY_OFFLINE_CONFIRM_ITEMS, CONTROLS_BIND_ITEMS
};
static const int PAGE_NITEMS[P_COUNT] = {5, 3, 1, 1, 18, 2, 2, 1, 1, 12, 11, 3, 2, 1, 1, 1, 4, 1, 2, 2, 1, 1, 2, 2, 2, 19};
static const char *PAGE_TITLE[P_COUNT] = {
    "Home", "Accounts", "Versions", "Profiles", "Profile", "Delete profile",
    "Install Fabric API", "Screenshots", "Screenshot", "Settings", "Controls",
    "Back up settings", "Import settings", "Resource packs", "Crash report",
    "Worlds", "World", "Backups", "Restore world", "Delete world",
    "Browse Modrinth", "What's new", "Sodium + Iris", "Disable overrides",
    "Play offline?", "Button remapping"
};

struct UiModel {
    Page page;
    int sel;
    int frame;
    const McVersion *versions;
    int version_count;
    bool versions_loaded;
    bool show_snapshots;
    const AuthStatus *auth;
    bool install_busy;
    const InstallStatus *install;
    const char *status;
    const ControlSettings *controls;
    int controls_bind_profile; // 0 = menus, 1 = in-game remapping profile
    const ProfileStore *profiles;
    // Complete world(s) left by Legacy4J in the active profile's current-world.
    const char *current_world_name;
    const char *current_world_path;
    int current_world_count;
    const DiagnosticsSettings *diagnostics;
    const FabricStatus *fabric;
    const FabricApiStatus *fabric_api;
    // Selected profile for detail/delete/screenshots/resource-pack pages and
    // screenshot viewer state (image pointer is owned by main.cpp).
    int profile_index;
    const ResourcePackList *resource_packs;
    const ScreenshotList *screenshots;
    const AdvancedOverrides *overrides;
    int screenshot_index;
    const char *screenshot_name;
    const unsigned char *screenshot_rgba;
    int screenshot_w;
    int screenshot_h;
    bool screenshot_loading;
    const char *screenshot_msg;
    // Crash/log viewer state (owned by main.cpp).
    const CrashReportView *crash;
    const char *report_qr_url;
    int crash_scroll;
    bool report_qr_open;
    // World manager state (owned by main.cpp/world_manager.cpp).
    const WorldList *worlds;
    const WorldBackupList *backups;
    const char *world_folder;
    const char *backup_id;
    const WorldJobStatus *world_job;
    bool world_busy;
    // What's new release notes (owned by main.cpp).
    const WhatsNewView *whats_new;
    int whats_new_scroll;
    // Update checker state (owned by main.cpp).
    const UpdateCheckResult *update_check;
    int update_check_phase;
    bool update_check_busy;
    bool update_check_manual;
    bool update_quiet_check;
    // Modrinth browser state (owned by main.cpp / modrinth.cpp).
    const ModrinthSnapshot *modrinth;
    ModrinthProjectType modrinth_filter;
    int modrinth_mode; // 0 results, 1 versions, 2 installed
    bool modrinth_busy;
};

// ---------------------------------------------------------------------------
// Renderer
// ---------------------------------------------------------------------------

class LauncherUI {
public:
    LauncherUI(Scene2D *scene, FT_Face f)
        : s(scene), face(f), cur_px(-1), modal_was_open(false),
          full_repaint_frames(0) {}

    // Full frame (backdrop + UI); used by the host preview renderer.
    void draw(const UiModel &m);
    // Draws the static backdrop once; call on every Scene2D frame buffer.
    void render_backdrop() { draw_backdrop(); }
    // Draws the interactive UI over a previously rendered backdrop.
    void draw_dynamic(const UiModel &m);
    // Full-frame loading screen shown while the JVM/Minecraft starts.
    void draw_loading(const char *profile, const char *version, bool offline,
                      const char *notice = NULL, const char *notice2 = NULL);

private:
    enum {
        UI_W = 1920,
        UI_H = 1080,
        LEFT_X = 96,
        LEFT_W = 560,
        LIST_W = 540,
        RIGHT_X = 712,
        RIGHT_W = 1112,
        PANEL_Y = 156,
        PANEL_H = 728,
        FOOTER_Y = 928,
        FOOTER_H = 92,
        FOOTER_W = 1728,
        MAX_PX = 120
    };

    Scene2D *s;
    FT_Face face;
    int cur_px;
    bool modal_was_open;
    int full_repaint_frames;

    // ---- palette (single source: src/tessel_theme.h) ---------------------
    static Color theme_color(tessel_theme::Rgb v) {
        Color out;
        out.r = v.r;
        out.g = v.g;
        out.b = v.b;
        return out;
    }
    Color bg_top()        const { return theme_color(tessel_theme::backdrop_top); }
    Color bg_bottom()     const { return theme_color(tessel_theme::backdrop_bottom); }
    Color surface()       const { return theme_color(tessel_theme::panel); }
    Color surface_hi()    const { return theme_color(tessel_theme::panel_highlight); }
    Color surface_lo()    const { return theme_color(tessel_theme::panel_low); }
    Color border()        const { return theme_color(tessel_theme::border); }
    Color border_hi()     const { return theme_color(tessel_theme::border_strong); }
    Color text()          const { return theme_color(tessel_theme::text); }
    Color text_soft()     const { return theme_color(tessel_theme::text_soft); }
    Color dim()           const { return theme_color(tessel_theme::dim); }
    Color muted()         const { return theme_color(tessel_theme::muted); }
    Color accent()        const { return theme_color(tessel_theme::accent_solid); }
    Color accent_hi()     const { return theme_color(tessel_theme::accent_lime); }
    Color accent_pale()   const { return theme_color(tessel_theme::accent_pale); }
    Color success()       const { return theme_color(tessel_theme::success); }
    Color warning()       const { return theme_color(tessel_theme::warning); }
    Color error()         const { return theme_color(tessel_theme::error); }

    // ---- small integer helpers ------------------------------------------
    static int imin(int a, int b) { return a < b ? a : b; }
    static int imax(int a, int b) { return a > b ? a : b; }
    static int iabs(int a) { return a < 0 ? -a : a; }
    static int clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

    static Color lerp(Color a, Color b, int num, int den) {
        if (den <= 0) den = 1;
        if (num < 0) num = 0;
        if (num > den) num = den;
        Color o;
        o.r = (uint8_t)((a.r * (den - num) + b.r * num + den / 2) / den);
        o.g = (uint8_t)((a.g * (den - num) + b.g * num + den / 2) / den);
        o.b = (uint8_t)((a.b * (den - num) + b.b * num + den / 2) / den);
        return o;
    }

    // Analytic coverage (0..255) of a rounded rectangle at pixel (ix, iy).
    // Coordinates are local to the shape's w x h box; pixel centers are at
    // (ix+0.5, iy+0.5). The 1 px linear ramp removes stair-stepped corners
    // while preserving the exact corner radius and overall box.
    static unsigned char round_rect_coverage(int ix, int iy, int w, int h,
                                             int r) {
        if (w <= 0 || h <= 0 || ix < -1 || iy < -1 ||
            ix > w || iy > h)
            return 0;
        const float px = (float)ix + 0.5f;
        const float py = (float)iy + 0.5f;
        const float hw = (float)w * 0.5f;
        const float hh = (float)h * 0.5f;
        const float qx = fabsf(px - hw) - (hw - (float)r);
        const float qy = fabsf(py - hh) - (hh - (float)r);
        const float ax = qx > 0.0f ? qx : 0.0f;
        const float ay = qy > 0.0f ? qy : 0.0f;
        const float outside = sqrtf(ax * ax + ay * ay);
        float inside = qx > qy ? qx : qy;
        if (inside > 0.0f) inside = 0.0f;
        const float sdf = outside + inside - (float)r;
        const float cov = 0.5f - sdf;
        if (cov <= 0.0f) return 0;
        if (cov >= 1.0f) return 255;
        return (unsigned char)(cov * 255.0f + 0.5f);
    }

    static unsigned char circle_coverage(float radius, float dist) {
        if (radius <= 0.0f) return 0;
        const float cov = radius + 0.5f - dist;
        if (cov <= 0.0f) return 0;
        if (cov >= 1.0f) return 255;
        return (unsigned char)(cov * 255.0f + 0.5f);
    }

    static const int SHAPE_MASK_MAX_R = 128;

    void draw_round_corner_mask(int x, int y, int w, int h, int r,
                                int ox, int oy, Color col) {
        if (r <= 0 || r > SHAPE_MASK_MAX_R) return;
        static unsigned char mask[SHAPE_MASK_MAX_R * SHAPE_MASK_MAX_R];
        for (int yy = 0; yy < r; yy++) {
            for (int xx = 0; xx < r; xx++) {
                mask[yy * r + xx] =
                    round_rect_coverage(ox + xx, oy + yy, w, h, r);
            }
        }
        draw_alpha_mask(mask, r, r, x + ox, y + oy, col);
    }

    void draw_round_stroke_corner_mask(int x, int y, int w, int h, int r,
                                       int t, int r2, int ox, int oy,
                                       Color col) {
        if (r <= 0 || r > SHAPE_MASK_MAX_R) return;
        static unsigned char mask[SHAPE_MASK_MAX_R * SHAPE_MASK_MAX_R];
        const int iw = w - 2 * t;
        const int ih = h - 2 * t;
        for (int yy = 0; yy < r; yy++) {
            for (int xx = 0; xx < r; xx++) {
                const int lx = ox + xx;
                const int ly = oy + yy;
                const unsigned char oc =
                    round_rect_coverage(lx, ly, w, h, r);
                unsigned char ic = 0;
                if (iw > 0 && ih > 0)
                    ic = round_rect_coverage(lx - t, ly - t, iw, ih, r2);
                mask[yy * r + xx] = oc > ic ? (unsigned char)(oc - ic) : 0;
            }
        }
        draw_alpha_mask(mask, r, r, x + ox, y + oy, col);
    }

    // ---- primitives ------------------------------------------------------
    void rect(int x, int y, int w, int h, Color col) {
        if (x < 0) { w += x; x = 0; }
        if (y < 0) { h += y; y = 0; }
        if (x + w > UI_W) w = UI_W - x;
        if (y + h > UI_H) h = UI_H - y;
        if (w <= 0 || h <= 0) return;
        s->DrawRectangle(x, y, w, h, col);
    }

    void round_rect(int x, int y, int w, int h, int r, Color col) {
        if (w <= 0 || h <= 0) return;
        if (r < 0) r = 0;
        r = imin(r, imin(w / 2, h / 2));
        if (r == 0) { rect(x, y, w, h, col); return; }
        if (h > 2 * r) rect(x, y + r, w, h - 2 * r, col);
        if (w > 2 * r) {
            rect(x + r, y, w - 2 * r, r, col);
            rect(x + r, y + h - r, w - 2 * r, r, col);
        }
        draw_round_corner_mask(x, y, w, h, r, 0, 0, col);
        draw_round_corner_mask(x, y, w, h, r, w - r, 0, col);
        draw_round_corner_mask(x, y, w, h, r, 0, h - r, col);
        draw_round_corner_mask(x, y, w, h, r, w - r, h - r, col);
    }

    void round_rect_vgrad(int x, int y, int w, int h, int r, Color top, Color bot) {
        if (w <= 0 || h <= 0) return;
        if (r < 0) r = 0;
        r = imin(r, imin(w / 2, h / 2));
        if (r == 0) {
            for (int i = 0; i < h; i++)
                rect(x, y + i, w, 1, lerp(top, bot, i, h - 1));
            return;
        }
        static unsigned char left_row[SHAPE_MASK_MAX_R];
        static unsigned char right_row[SHAPE_MASK_MAX_R];
        for (int i = 0; i < r; i++) {
            const int yt = y + i;
            const int yb = y + h - 1 - i;
            const Color ct = lerp(top, bot, i, h - 1);
            const Color cb = lerp(top, bot, h - 1 - i, h - 1);
            for (int xx = 0; xx < r; xx++) {
                left_row[xx] = round_rect_coverage(xx, i, w, h, r);
                right_row[xx] = round_rect_coverage(w - r + xx, i, w, h, r);
            }
            if (w > 2 * r) {
                rect(x + r, yt, w - 2 * r, 1, ct);
                rect(x + r, yb, w - 2 * r, 1, cb);
            }
            draw_alpha_mask(left_row, r, 1, x, yt, ct);
            draw_alpha_mask(right_row, r, 1, x + w - r, yt, ct);
            draw_alpha_mask(left_row, r, 1, x, yb, cb);
            draw_alpha_mask(right_row, r, 1, x + w - r, yb, cb);
        }
        for (int i = r; i < h - r; i++)
            rect(x, y + i, w, 1, lerp(top, bot, i, h - 1));
    }

    // True outline (does not rely on the background colour).
    void stroke_round_rect(int x, int y, int w, int h, int r, int t, Color col) {
        if (w <= 0 || h <= 0 || t <= 0) return;
        if (r < 0) r = 0;
        r = imin(r, imin(w / 2, h / 2));
        if (t > imin(w, h) / 2) t = imin(w, h) / 2;
        if (t <= 0) return;
        int r2 = r - t;
        if (r2 < 0) r2 = 0;
        if (w > 2 * r) {
            rect(x + r, y, w - 2 * r, t, col);
            rect(x + r, y + h - t, w - 2 * r, t, col);
        }
        if (h > 2 * r) {
            rect(x, y + r, t, h - 2 * r, col);
            rect(x + w - t, y + r, t, h - 2 * r, col);
        }
        if (r > 0) {
            draw_round_stroke_corner_mask(x, y, w, h, r, t, r2, 0, 0, col);
            draw_round_stroke_corner_mask(x, y, w, h, r, t, r2, w - r, 0, col);
            draw_round_stroke_corner_mask(x, y, w, h, r, t, r2, 0, h - r, col);
            draw_round_stroke_corner_mask(x, y, w, h, r, t, r2, w - r, h - r, col);
        }
    }

    void panel(int x, int y, int w, int h, int r, Color fill, Color line, int t = 1) {
        round_rect(x, y, w, h, r, fill);
        if (t > 0) stroke_round_rect(x, y, w, h, r, t, line);
    }

    static int qr_cache_get(const char *text, const unsigned char **mods) {
        static char cached_text[QR_CODE_MAX_BYTES + 1];
        static unsigned char cached_mods[QR_CODE_MAX_DIM * QR_CODE_MAX_DIM];
        static int cached_dim = 0;
        if (mods) *mods = cached_mods;
        if (!text || !text[0]) return 0;
        if (strcmp(text, cached_text) != 0) {
            cached_dim = qr_encode_byte_l(text, cached_mods,
                                          sizeof(cached_mods), NULL);
            if (cached_dim > 0) {
                size_t n = strlen(text);
                if (n > QR_CODE_MAX_BYTES) n = QR_CODE_MAX_BYTES;
                memcpy(cached_text, text, n);
                cached_text[n] = '\0';
            } else {
                cached_text[0] = '\0';
            }
        }
        return cached_dim;
    }

    static int qr_side_for(const char *text, int max_side) {
        if (max_side < 1) return 0;
        int dim = qr_cache_get(text, NULL);
        if (dim <= 0) return 0;
        int module_px = max_side / (dim + 8);
        if (module_px < 1) module_px = 1;
        return (dim + 8) * module_px;
    }

    void draw_qr_centered(const char *text, int center_x, int top,
                          int max_side) {
        if (!text || !text[0] || max_side < 1) return;
        const unsigned char *mods = NULL;
        int dim = qr_cache_get(text, &mods);
        if (dim <= 0 || !mods) return;
        const int quiet = 4;
        int total = dim + quiet * 2;
        int module_px = max_side / total;
        if (module_px < 1) module_px = 1;
        int side = total * module_px;
        int x0 = center_x - side / 2;
        int y0 = top;
        Color bg = theme_color(tessel_theme::qr_bg);
        Color fg = theme_color(tessel_theme::qr_fg);
        rect(x0, y0, side, side, bg);
        for (int r = 0; r < dim; r++) {
            for (int c = 0; c < dim; c++) {
                if (!mods[r * dim + c]) continue;
                rect(x0 + (c + quiet) * module_px,
                     y0 + (r + quiet) * module_px, module_px, module_px, fg);
            }
        }
    }

    // Analytic anti-aliased filled circle with the same bounding box/size as
    // the old integer spans. Every filled dot, avatar and status circle uses
    // this path, blended over the existing pixel like text.
    void fill_circle(int cx, int cy, int r, Color col) {
        if (r <= 0 || r > SHAPE_MASK_MAX_R) return;
        const int n = 2 * r + 1;
        static unsigned char mask[(2 * SHAPE_MASK_MAX_R + 1) *
                                  (2 * SHAPE_MASK_MAX_R + 1)];
        for (int yy = 0; yy < n; yy++) {
            const float dy = (float)(yy - r);
            for (int xx = 0; xx < n; xx++) {
                const float dx = (float)(xx - r);
                const float d = sqrtf(dx * dx + dy * dy);
                mask[yy * n + xx] = circle_coverage((float)r, d);
            }
        }
        draw_alpha_mask(mask, n, n, cx - r, cy - r, col);
    }

    // Anti-aliased ring (outer radius r, thickness t), alpha-blended like
    // text. Used by profile dots, avatars, status dots and controller buttons.
    void stroke_circle(int cx, int cy, int r, int t, Color col) {
        if (r <= 0 || t <= 0 || r > SHAPE_MASK_MAX_R) return;
        const int n = 2 * r + 1;
        const int ri = r - t;
        static unsigned char mask[(2 * SHAPE_MASK_MAX_R + 1) *
                                  (2 * SHAPE_MASK_MAX_R + 1)];
        for (int yy = 0; yy < n; yy++) {
            const float dy = (float)(yy - r);
            for (int xx = 0; xx < n; xx++) {
                const float dx = (float)(xx - r);
                const float d = sqrtf(dx * dx + dy * dy);
                const unsigned char oc = circle_coverage((float)r, d);
                const unsigned char ic =
                    ri > 0 ? circle_coverage((float)ri, d) : 0;
                mask[yy * n + xx] =
                    oc > ic ? (unsigned char)(oc - ic) : 0;
            }
        }
        draw_alpha_mask(mask, n, n, cx - r, cy - r, col);
    }

    void line(int x0, int y0, int x1, int y1, int thick, Color col) {
        if (thick < 1) thick = 1;
        int dx = iabs(x1 - x0), sx = x0 < x1 ? 1 : -1;
        int dy = -iabs(y1 - y0), sy = y0 < y1 ? 1 : -1;
        int err = dx + dy;
        for (int guard = 0; guard < 4096; guard++) {
            rect(x0 - thick / 2, y0 - thick / 2, thick, thick, col);
            if (x0 == x1 && y0 == y1) break;
            int e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
    }

    void triangle_right(int x, int y, int w, int h, Color col) {
        if (w <= 0 || h <= 0) return;
        for (int i = 0; i < w; i++) {
            int hh = h - (h - 1) * i / (w - 1 > 0 ? w - 1 : 1);
            if (hh < 1) hh = 1;
            int yy = y + (h - hh) / 2;
            rect(x + i, yy, 1, hh, col);
        }
    }

    void progress_bar(int x, int y, int w, int h, int done, int total, Color fillc, Color track) {
        if (w <= 0 || h <= 0) return;
        round_rect(x, y, w, h, h / 2, track);
        if (total <= 0 || done <= 0) return;
        int fw;
        if (done >= total) fw = w;
        else {
            fw = (int)((long long)w * done / total);
            if (fw < h) fw = h;
            if (fw > w) fw = w;
        }
        round_rect(x, y, fw, h, h / 2, fillc);
    }

    // ---- text ------------------------------------------------------------
    struct TextCache {
        int adv[MAX_PX + 1][128];
        bool have[MAX_PX + 1][128];
        int cap[MAX_PX + 1];
        bool cap_have[MAX_PX + 1];
    };

    static int clamp_px(int px) {
        if (px < 1) return 1;
        if (px > MAX_PX) return MAX_PX;
        return px;
    }

    TextCache &cache() {
        static TextCache tc;
        static FT_Face cache_face = NULL;
        if (cache_face != face) {
            memset(&tc, 0, sizeof(tc));
            cache_face = face;
        }
        return tc;
    }

    void ensure_px(int px) {
        px = clamp_px(px);
        if (!face) return;
        if (cur_px == px) return;
        if (FT_Set_Pixel_Sizes(face, 0, (FT_UInt)px) == 0)
            cur_px = px;
        else
            cur_px = -1;
    }

    int glyph_adv(uint32_t cp, int px) {
        px = clamp_px(px);
        if (!face) return 0;
        TextCache &tc = cache();
        if (cp < 128u && tc.have[px][cp]) return tc.adv[px][cp];
        ensure_px(px);
        FT_UInt gi = FT_Get_Char_Index(face, cp);
        int a = 0;
        if (gi != 0 && FT_Load_Glyph(face, gi, FT_LOAD_DEFAULT) == 0) {
            a = (int)(face->glyph->advance.x >> 6);
        }
        if (cp < 128u) {
            tc.adv[px][cp] = a;
            tc.have[px][cp] = true;
        }
        return a;
    }

    int text_w_n(const char *str, size_t len, int px) {
        if (!str) return 0;
        int w = 0;
        size_t pos = 0;
        while (pos < len && str[pos]) {
            uint32_t cp = tessel_utf8_next(str, len, pos);
            w += glyph_adv(cp, px);
        }
        return w;
    }

    int text_w(const char *str, int px) {
        if (!str) return 0;
        return text_w_n(str, strlen(str), px);
    }

    int cap_h(int px) {
        px = clamp_px(px);
        if (!face) return (int)(px * 72 / 100);
        TextCache &tc = cache();
        if (tc.cap_have[px]) return tc.cap[px];
        ensure_px(px);
        int h = (int)(px * 72 / 100);
        FT_UInt gi = FT_Get_Char_Index(face, 'H');
        if (gi != 0 && FT_Load_Glyph(face, gi, FT_LOAD_DEFAULT) == 0) {
            int mh = (int)(face->glyph->metrics.height >> 6);
            if (mh > 0) h = mh;
        }
        tc.cap[px] = h;
        tc.cap_have[px] = true;
        return h;
    }

    void text(const char *str, int x, int baseline, int px, Color col) {
        if (!str || !str[0] || !face) return;
        ensure_px(px);
#ifdef LAUNCHER_HOST_PREVIEW
        char buf[512];
        snprintf(buf, sizeof(buf), "%s", str);
        s->DrawText(buf, face, x, baseline, col, col);
#else
        tessel_draw_text_blended(s, str, face, x, baseline, col);
#endif
    }

    void text_center(const char *str, int cx, int baseline, int px, Color col) {
        text(str, cx - text_w(str, px) / 2, baseline, px, col);
    }

    void text_right(const char *str, int rx, int baseline, int px, Color col) {
        text(str, rx - text_w(str, px), baseline, px, col);
    }

    int baseline_vc(int cy, int px) { return cy + cap_h(px) / 2; }

    void text_vc(const char *str, int x, int cy, int px, Color col) {
        text(str, x, baseline_vc(cy, px), px, col);
    }

    // Brand wordmark: "tes" in Mist, "sel" in Lime (see
    // assets/branding/tessel/BRAND_NOTES.md and wordmark_dark.svg).
    void text_tessel_word(int x, int cy, int px) {
        static const char prefix[] = "tes";
        static const char suffix[] = "sel";
        const int baseline = baseline_vc(cy, px);
        text(prefix, x, baseline, px, theme_color(tessel_theme::wordmark_prefix));
        text(suffix, x + text_w(prefix, px), baseline, px,
             theme_color(tessel_theme::wordmark_suffix));
    }

    static size_t utf8_prefix_within(const char *src, size_t len, size_t cap) {
        size_t pos = 0;
        size_t last = 0;
        while (pos < len && src[pos]) {
            size_t next = pos;
            (void)tessel_utf8_next(src, len, next);
            if (next > cap) break;
            pos = next;
            last = pos;
        }
        return last;
    }

    void fit_text(const char *src, int px, int maxw, char *out, int outsz) {
        if (!out || outsz <= 0) return;
        if (!src) src = "";
        const size_t len = strlen(src);
        if (text_w_n(src, len, px) <= maxw) {
            const size_t last =
                utf8_prefix_within(src, len, (size_t)(outsz - 1));
            memcpy(out, src, last);
            out[last] = '\0';
            return;
        }
        if (outsz < 4) {
            const size_t last =
                utf8_prefix_within(src, len, (size_t)(outsz - 1));
            memcpy(out, src, last);
            out[last] = '\0';
            return;
        }
        const int ell_w = text_w("...", px);
        if (ell_w > maxw) {
            out[0] = '\0';
            return;
        }
        const size_t budget = (size_t)(outsz - 4);
        size_t pos = 0;
        size_t keep = 0;
        int w = 0;
        while (pos < len && src[pos]) {
            const size_t start = pos;
            const uint32_t cp = tessel_utf8_next(src, len, pos);
            const size_t seq = pos - start;
            if (keep + seq > budget) break;
            const int adv = glyph_adv(cp, px);
            if (w + adv + ell_w > maxw) break;
            w += adv;
            keep = pos;
        }
        memcpy(out, src, keep);
        out[keep] = '.';
        out[keep + 1] = '.';
        out[keep + 2] = '.';
        out[keep + 3] = '\0';
    }

    void text_fit(const char *src, int x, int baseline, int px, Color col, int maxw) {
        char buf[512];
        fit_text(src, px, maxw, buf, sizeof(buf));
        text(buf, x, baseline, px, col);
    }

    void text_fit_right(const char *src, int rx, int baseline, int px, Color col, int maxw) {
        char buf[512];
        fit_text(src, px, maxw, buf, sizeof(buf));
        text_right(buf, rx, baseline, px, col);
    }

    void text_fit_vc(const char *src, int x, int cy, int px, Color col, int maxw) {
        char buf[512];
        fit_text(src, px, maxw, buf, sizeof(buf));
        text_vc(buf, x, cy, px, col);
    }

    // Wraps long paths/error text at the last '/' or space that fits within
    // maxw; used for full log-path hints without ellipsis truncation.
    int draw_wrapped_text(const char *src, int x, int y, int px, Color col,
                          int maxw, int max_lines, int line_h) {
        if (!src || !src[0] || max_lines <= 0) return y;
        const size_t len = strlen(src);
        size_t pos = 0;
        int line = 0;
        while (pos < len && src[pos] && line < max_lines) {
            size_t start = pos;
            size_t p = pos;
            size_t fit = pos;
            size_t break_at = 0;
            int w = 0;
            while (p < len && src[p]) {
                size_t next = p;
                uint32_t cp = tessel_utf8_next(src, len, next);
                int adv = glyph_adv(cp, px);
                if (w + adv > maxw && fit > start) break;
                w += adv;
                fit = next;
                p = next;
                if (src[p - 1] == '/' || src[p - 1] == ' ')
                    break_at = p;
            }
            if (p < len && src[p] && break_at > start && break_at < fit)
                fit = break_at;
            if (fit <= start) break;
            char buf[512];
            size_t n = fit - start;
            if (n >= sizeof(buf)) n = sizeof(buf) - 1;
            memcpy(buf, src + start, n);
            buf[n] = '\0';
            while (n > 0 && (buf[n - 1] == ' ' || buf[n - 1] == '\t'))
                buf[--n] = '\0';
            if (buf[0]) text(buf, x, y, px, col);
            y += line_h;
            line++;
            pos = fit;
            while (pos < len && src[pos] == ' ') pos++;
        }
        return y;
    }

    int tracked_w(const char *str, int px, int tracking) {
        if (!str) return 0;
        const size_t len = strlen(str);
        size_t pos = 0;
        int w = 0;
        bool first = true;
        while (pos < len && str[pos]) {
            const uint32_t cp = tessel_utf8_next(str, len, pos);
            if (!first) w += tracking;
            w += glyph_adv(cp, px);
            first = false;
        }
        return w;
    }

    void text_tracked(const char *str, int x, int baseline, int px, Color col, int tracking) {
        if (!str || !str[0] || !face) return;
        ensure_px(px);
        const size_t len = strlen(str);
        size_t pos = 0;
        int cx = x;
        while (pos < len && str[pos]) {
            const size_t start = pos;
            const uint32_t cp = tessel_utf8_next(str, len, pos);
            size_t seq = pos - start;
            if (seq > 4) seq = 4;
            char ch[5];
            memcpy(ch, str + start, seq);
            ch[seq] = '\0';
#ifdef LAUNCHER_HOST_PREVIEW
            s->DrawText(ch, face, cx, baseline, col, col);
#else
            tessel_draw_text_blended(s, ch, face, cx, baseline, col);
#endif
            cx += glyph_adv(cp, px) + tracking;
        }
    }

    void text_tracked_center(const char *str, int cx, int baseline, int px, Color col, int tracking) {
        int w = tracked_w(str, px, tracking);
        text_tracked(str, cx - w / 2, baseline, px, col, tracking);
    }

    // ---- icons / glyphs --------------------------------------------------
    static LucideIcon home_lucide_icon(int row) {
        switch (row) {
        case 0: return LUCIDE_PLAY;
        case 1: return LUCIDE_LAYERS;
        case 2: return LUCIDE_CIRCLE_USER_ROUND;
        case 3: return LUCIDE_LIBRARY;
        case 4: return LUCIDE_SETTINGS;
        default: return LUCIDE_ICON_NONE;
        }
    }

    void draw_alpha_mask(const unsigned char *alpha, int w, int h, int x, int y,
                         Color col) {
        if (!alpha || w <= 0 || h <= 0) return;
#ifdef LAUNCHER_HOST_PREVIEW
        s->DrawAlphaMask(alpha, w, h, x, y, col);
#else
        tessel_draw_alpha_mask(s, alpha, w, h, x, y, col);
#endif
    }

    // Exact-size pre-rasterized Lucide alpha masks (no runtime scaling).
    void draw_lucide_icon(LucideIcon id, int x, int y, int sz, Color col) {
        if (id < 0 || id >= LUCIDE_ICON_COUNT || sz <= 0) return;
        const LucideBitmap *bmp = lucide_bitmap(id, sz);
        if (!bmp || !bmp->alpha) return;
        draw_alpha_mask(bmp->alpha, bmp->size, bmp->size, x, y, col);
    }

    void glyph_cross(int cx, int cy, int r, Color col) {
        stroke_circle(cx, cy, r, imax(2, r / 7),
                         theme_color(tessel_theme::glyph_ring));
        int a = r * 32 / 100;
        int t = imax(2, r / 8);
        line(cx - a, cy - a, cx + a, cy + a, t, col);
        line(cx - a, cy + a, cx + a, cy - a, t, col);
    }

    void glyph_circle(int cx, int cy, int r, Color col) {
        stroke_circle(cx, cy, r, imax(2, r / 7),
                         theme_color(tessel_theme::glyph_ring));
        stroke_circle(cx, cy, r * 30 / 100, imax(2, r / 7), col);
    }

    void glyph_dpad(int cx, int cy, int r, Color col) {
        stroke_circle(cx, cy, r, imax(2, r / 7),
                         theme_color(tessel_theme::glyph_ring));
        int a = r * 46 / 100;
        int t = imax(3, r / 5);
        rect(cx - a, cy - t / 2, 2 * a, t, col);
        rect(cx - t / 2, cy - a, t, 2 * a, col);
    }

    static LucideIcon icon_for_action(Action a) {
        switch (a) {
        case A_PLAY: return LUCIDE_PLAY;
        case A_PLAY_OFFLINE_CONFIRM: return LUCIDE_PLAY;
        case A_OPEN_PROFILES: return LUCIDE_LAYERS;
        case A_OPEN_ACCOUNTS: return LUCIDE_CIRCLE_USER_ROUND;
        case A_OPEN_VERSIONS: return LUCIDE_LIBRARY;
        case A_OPEN_SETTINGS: return LUCIDE_SETTINGS;
        case A_OPEN_CONTROLS: return LUCIDE_GAMEPAD_2;
        case A_BACK: return LUCIDE_ARROW_LEFT;
        case A_SIGNIN: return LUCIDE_LOG_IN;
        case A_NETTEST: return LUCIDE_WIFI;
        case A_CONTROL_CYCLE: return LUCIDE_SLIDERS_HORIZONTAL;
        case A_RENAME_OFFLINE: return LUCIDE_PENCIL;
        case A_DIAG_CYCLE: return LUCIDE_ACTIVITY;
        case A_REPORT_BUG: return LUCIDE_BUG;
        case A_INSTALL_FABRIC: return LUCIDE_PACKAGE_PLUS;
        case A_PROFILE_SET_ACTIVE: return LUCIDE_CHECK;
        case A_PROFILE_RAM_CYCLE: return LUCIDE_CPU;
        case A_PROFILE_JVM_EDIT: return LUCIDE_TERMINAL;
        case A_PROFILE_RENAME: return LUCIDE_PENCIL;
        case A_PROFILE_DELETE: return LUCIDE_TRASH;
        case A_PROFILE_SCREENSHOTS: return LUCIDE_IMAGE;
        case A_PROFILE_INSTALL_FABRIC_API: return LUCIDE_PACKAGE_PLUS;
        case A_DELETE_CONFIRM: return LUCIDE_TRASH;
        case A_FABRIC_API_CONFIRM: return LUCIDE_PACKAGE_PLUS;
        case A_SCREENSHOT_VIEW: return LUCIDE_IMAGE;
        case A_OPEN_SETTINGS_BACKUP: return LUCIDE_ARCHIVE;
        case A_EXPORT_SETTINGS: return LUCIDE_DOWNLOAD;
        case A_IMPORT_SETTINGS: return LUCIDE_UPLOAD;
        case A_IMPORT_CONFIRM: return LUCIDE_UPLOAD;
        case A_PROFILE_RESOURCE_PACKS: return LUCIDE_PALETTE;
        case A_OPEN_CRASH_REPORT: return LUCIDE_TRIANGLE_EXCLAMATION_POINT;
        case A_PROFILE_WORLDS: return LUCIDE_GLOBE;
        case A_WORLD_BACKUP: return LUCIDE_ARCHIVE;
        case A_WORLD_RESTORE_LIST: return LUCIDE_ROTATE_CCW;
        case A_WORLD_RESTORE_CONFIRM: return LUCIDE_ROTATE_CCW;
        case A_WORLD_DELETE: return LUCIDE_TRASH;
        case A_WORLD_DELETE_CONFIRM: return LUCIDE_TRASH;
        case A_OPEN_WHATS_NEW: return LUCIDE_SPARKLES;
        case A_PROFILE_COLOR_CYCLE: return LUCIDE_PALETTE;
        case A_UPDATE_CHECK: return LUCIDE_REFRESH_CW;
        case A_UPDATE_QUIET_CYCLE: return LUCIDE_BELL;
        case A_OPEN_MODRINTH: return LUCIDE_STORE;
        case A_PROFILE_INSTALL_SODIUM_IRIS: return LUCIDE_SPARKLES;
        case A_SODIUM_IRIS_CONFIRM: return LUCIDE_SPARKLES;
        case A_PROFILE_RESOLUTION_CYCLE: return LUCIDE_MONITOR;
        case A_PROFILE_GRAPHICS_CYCLE: return LUCIDE_SLIDERS_HORIZONTAL;
        case A_DISABLE_OVERRIDES: return LUCIDE_WRENCH;
        case A_DISABLE_OVERRIDES_CONFIRM: return LUCIDE_WRENCH;
        case A_PROFILE_PERFORMANCE_CYCLE: return LUCIDE_GAUGE;
        case A_PROFILE_ONLINE_SKINS_CYCLE: return LUCIDE_GLOBE;
        case A_OPEN_CONTROLS_BINDINGS: return LUCIDE_GAMEPAD_2;
        case A_CONTROLS_BIND_PROFILE_CYCLE: return LUCIDE_GAMEPAD_2;
        case A_CONTROLS_BIND_CYCLE: return LUCIDE_SLIDERS_HORIZONTAL;
        case A_CONTROLS_BIND_RESET: return LUCIDE_ROTATE_CCW;
        default: return LUCIDE_PLAY;
        }
    }

    // ---- backdrop --------------------------------------------------------
    // Draws a horizontal-thickness arc band. `offset` shifts the band inward
    // from the outer radius curve, letting an inner highlight follow the same
    // arc as its parent band instead of drifting out of it as the x changes.
    // Each pixel column samples the curve at 4 subpixel x positions and
    // accumulates vertical coverage for smooth edges; rows covered by every
    // sample keep the fast opaque rect fill.
    void draw_arc(int cx, int cy, int R, int thick, int offset, Color col,
                  int rx, int ry, int rw, int rh) {
        int x0 = cx - R;
        if (x0 < rx) x0 = rx;
        int x1 = rx + rw;
        if (x1 > UI_W) x1 = UI_W;
        static unsigned char col_mask[2048];
        const double r2 = (double)R * (double)R;
        for (int x = x0; x < x1; x++) {
            float tops[4];
            bool valid[4];
            float top_min = 1e9f, top_max = -1e9f;
            float bot_min = 1e9f, bot_max = -1e9f;
            for (int s = 0; s < 4; s++) {
                float px = (float)x + ((float)s + 0.5f) * 0.25f;
                double dx = (double)cx - (double)px;
                if (dx < 0.0) dx = -dx;
                double rem = r2 - dx * dx;
                valid[s] = rem >= 0.0;
                if (!valid[s]) continue;
                float y = (float)((double)cy - sqrt(rem)) + (float)offset;
                tops[s] = y;
                if (y < top_min) top_min = y;
                if (y > top_max) top_max = y;
                float b = y + (float)thick;
                if (b < bot_min) bot_min = b;
                if (b > bot_max) bot_max = b;
            }
            if (top_max < top_min) continue;
            int ys = (int)floorf(top_min);
            int ye = (int)ceilf(bot_max);
            if (ys < ry) ys = ry;
            if (ye > ry + rh) ye = ry + rh;
            if (ye <= ys) continue;
            int full0 = (int)ceilf(top_max);
            int full1 = (int)floorf(bot_min);
            int fi0 = imax(ys, full0);
            int fi1 = imin(ye, full1);
            if (fi1 > fi0) rect(x, fi0, 1, fi1 - fi0, col);
            int segs[2][2];
            int nseg = 0;
            if (full1 <= full0) {
                segs[nseg][0] = ys;
                segs[nseg][1] = ye;
                nseg++;
            } else {
                if (ys < full0) {
                    segs[nseg][0] = ys;
                    segs[nseg][1] = imin(ye, full0);
                    if (segs[nseg][1] > segs[nseg][0]) nseg++;
                }
                if (ye > full1) {
                    segs[nseg][0] = imax(ys, full1);
                    segs[nseg][1] = ye;
                    if (segs[nseg][1] > segs[nseg][0]) nseg++;
                }
            }
            for (int q = 0; q < nseg; q++) {
                int a = segs[q][0], b = segs[q][1];
                int n = b - a;
                if (n <= 0) continue;
                if (n > (int)sizeof(col_mask)) n = (int)sizeof(col_mask);
                for (int yy = 0; yy < n; yy++) {
                    int py = a + yy;
                    float sum = 0.0f;
                    for (int s = 0; s < 4; s++) {
                        if (!valid[s]) continue;
                        float lo = tops[s] > (float)py ? tops[s] : (float)py;
                        float hi = tops[s] + (float)thick < (float)(py + 1)
                                       ? tops[s] + (float)thick
                                       : (float)(py + 1);
                        if (hi > lo) sum += hi - lo;
                    }
                    float cov = sum * 0.25f;
                    col_mask[yy] = cov <= 0.0f ? 0
                                   : cov >= 1.0f ? 255
                                   : (unsigned char)(cov * 255.0f + 0.5f);
                }
                draw_alpha_mask(col_mask, 1, n, x, a, col);
            }
        }
    }

    void draw_backdrop_region(int rx, int ry, int rw, int rh) {
        if (rx < 0) { rw += rx; rx = 0; }
        if (ry < 0) { rh += ry; ry = 0; }
        if (rx + rw > UI_W) rw = UI_W - rx;
        if (ry + rh > UI_H) rh = UI_H - ry;
        if (rw <= 0 || rh <= 0) return;
        Color top = bg_top(), bot = bg_bottom();
        int y = ry, yend = ry + rh;
        while (y < yend) {
            Color col = lerp(top, bot, y, UI_H - 1);
            int y1 = y + 1;
            while (y1 < yend) {
                Color n = lerp(top, bot, y1, UI_H - 1);
                if (n.r != col.r || n.g != col.g || n.b != col.b) break;
                y1++;
            }
            rect(rx, y, rw, y1 - y, col);
            y = y1;
        }
        // Soft sweeping ribbons, like the PS4 dynamic menu backdrop.
        draw_arc(2100, 1250, 1900, 170, 0, theme_color(tessel_theme::backdrop_arc_deep), rx, ry, rw, rh);
        draw_arc(2100, 1250, 1600, 150, 0, theme_color(tessel_theme::backdrop_arc_mid), rx, ry, rw, rh);
        draw_arc(2100, 1250, 1300, 130, 0, theme_color(tessel_theme::backdrop_arc_soft), rx, ry, rw, rh);
        // Keep the thin rim inside the soft ribbon across the whole arc.
        draw_arc(2100, 1250, 1300, 3, 100, theme_color(tessel_theme::backdrop_arc_rim), rx, ry, rw, rh);
    }

    void draw_backdrop() {
        draw_backdrop_region(0, 0, UI_W, UI_H);
    }

    // Panels drawn straight over the static backdrop are re-rendered every
    // frame; reset just their anti-aliased corner squares so repeated
    // blending cannot slowly darken/thicken the rounded edges.
    void repaint_panel_corners(int x, int y, int w, int h, int r) {
        if (r <= 0 || w <= 0 || h <= 0) return;
        int s = imin(r + 2, imin(w, h));
        if (s <= 0) return;
        draw_backdrop_region(x, y, s, s);
        draw_backdrop_region(x + w - s, y, s, s);
        draw_backdrop_region(x, y + h - s, s, s);
        draw_backdrop_region(x + w - s, y + h - s, s, s);
    }

    // App icon mark: rounded dark-green tile with the 5x5 tile grid from
    // assets/icon0.png (column 0 lime, column 1 rows 1-3 green, center teal).
    void draw_tessel_icon(int x, int y, int size, int radius) {
        if (size <= 0) return;
        round_rect_vgrad(x, y, size, size, radius,
                         theme_color(tessel_theme::icon_bg_top),
                         theme_color(tessel_theme::icon_bg_bottom));
        stroke_round_rect(x, y, size, size, radius, 1,
                          theme_color(tessel_theme::icon_border));
        int pad = (size * 112 + 256) / 512;
        int gap = (size * 8 + 256) / 512;
        if (gap < 1) gap = 1;
        int tile = (size - 2 * pad - 4 * gap) / 5;
        if (tile < 3) tile = 3;
        int grid = 5 * tile + 4 * gap;
        int gx = x + (size - grid) / 2;
        int gy = y + (size - grid) / 2;
        int tr = imax(1, tile / 4);
        for (int row = 0; row < 5; row++) {
            for (int col = 0; col < 5; col++) {
                int tx = gx + col * (tile + gap);
                int ty = gy + row * (tile + gap);
                bool lit = (col == 0) ||
                           (col == 1 && row >= 1 && row <= 3) ||
                           (col == 2 && row == 2);
                if (!lit) {
                    stroke_round_rect(tx, ty, tile, tile, tr, 1,
                                      theme_color(tessel_theme::icon_tile_outline));
                    continue;
                }
                tessel_theme::Rgb fill = tessel_theme::icon_tile_lime;
                if (col == 1) fill = tessel_theme::icon_tile_green;
                else if (col == 2) fill = tessel_theme::icon_tile_teal;
                round_rect(tx, ty, tile, tile, tr, theme_color(fill));
            }
        }
    }

    // ---- header ----------------------------------------------------------
    void draw_header(const UiModel &m) {
        // App icon brand mark.
        draw_tessel_icon(LEFT_X, 44, 52, 14);
        text_tessel_word(LEFT_X + 72, 70, 36);
        int divx = LEFT_X + 72 + text_w("tessel", 36) + 24;
        rect(divx, 54, 2, 34, theme_color(tessel_theme::panel_highlight_line));
        text_vc("Minecraft: Java Edition", divx + 24, 71, 20, dim());

        // Account pill on the right.
        const char *label = "Not signed in";
        Color dot = muted();
        if (m.auth) {
            if (m.auth->state == AUTH_WAITING) { label = "Signing in..."; dot = accent_hi(); }
            else if (m.auth->profile_name[0]) { label = m.auth->profile_name; dot = success(); }
        }
        char shown[64];
        fit_text(label, 20, 194, shown, sizeof(shown));
        int pw = 260;
        int px = UI_W - LEFT_X - pw;
        repaint_panel_corners(px, 46, pw, 48, 24);
        panel(px, 46, pw, 48, 24, surface_lo(), border(), 1);
        fill_circle(px + 24, 70, 5, dot);
        text_vc(shown, px + 40, 70, 20, text_soft());
    }

    // ---- left column -----------------------------------------------------
    void row_surface(int x, int y, int w, int h, bool selected) {
        if (selected) {
            round_rect_vgrad(x, y, w, h, 18,
                             theme_color(tessel_theme::selected_top),
                             theme_color(tessel_theme::selected_bottom));
            stroke_round_rect(x, y, w, h, 18, 2,
                              theme_color(tessel_theme::selected_border));
        } else {
            round_rect(x, y, w, h, 18, surface_lo());
            stroke_round_rect(x, y, w, h, 18, 1, theme_color(tessel_theme::row_border));
        }
    }

    void draw_menu_row(int x, int y, int w, int h, const char *label,
                       LucideIcon ic, bool selected, const char *sub = NULL) {
        row_surface(x, y, w, h, selected);
        int cy = y + h / 2;
        Color ic_col = selected ? text() : theme_color(tessel_theme::icon_dim);
        Color tx_col = selected ? text() : text_soft();
        draw_lucide_icon(ic, x + 26, cy - 14, 28, ic_col);
        int tx = x + 26 + 28 + 22;
        int maxw = w - (tx - x) - (selected ? 60 : 28);
        if (sub && sub[0]) {
            text_fit_vc(label, tx, cy - 12, 25, tx_col, maxw);
            text_fit_vc(sub, tx, cy + 15, 15,
                        selected ? text_soft() : dim(), maxw);
        } else {
            text_fit_vc(label, tx, cy, 25, tx_col, maxw);
        }
        if (selected) {
            // Chevron pointing at the detail panel.
            int ax = x + w - 34;
            line(ax - 6, cy - 11, ax + 5, cy, 3, text());
            line(ax - 6, cy + 11, ax + 5, cy, 3, text());
        }
    }

    void badge(const char *raw, int x, int y, bool on_blue = false, bool align_right = false) {
        if (!raw) raw = "";
        char up[24];
        int n = 0;
        for (; raw && raw[n] && n < 23; n++)
            up[n] = (raw[n] >= 'a' && raw[n] <= 'z') ? (char)(raw[n] - 32) : raw[n];
        up[n] = '\0';

        Color fg, bg, br;
        if (strcmp(raw, "release") == 0) { fg = success(); bg = theme_color(tessel_theme::success_bg); br = theme_color(tessel_theme::success_border); }
        else if (strcmp(raw, "snapshot") == 0) { fg = warning(); bg = theme_color(tessel_theme::warning_bg); br = theme_color(tessel_theme::warning_border); }
        else { fg = theme_color(tessel_theme::badge_default_fg); bg = theme_color(tessel_theme::badge_default_bg); br = theme_color(tessel_theme::badge_default_border); }
        if (on_blue) { fg = theme_color(tessel_theme::selected_badge_text); bg = theme_color(tessel_theme::selected_badge_bg); br = theme_color(tessel_theme::selected_badge_border); }

        int tw = tracked_w(up, 14, 1);
        int bw = tw + 22;
        int bh = 28;
        if (align_right) x -= bw;
        round_rect(x, y, bw, bh, 14, bg);
        stroke_round_rect(x, y, bw, bh, 14, 1, br);
        text_tracked(up, x + 11, baseline_vc(y + bh / 2, 14), 14, fg, 1);
    }

    int visible_version_rows() const { return 7; }

    Color profile_accent(int color_id) const {
        if (color_id < 0 || color_id >= PROFILE_COLOR_COUNT)
            color_id = PROFILE_COLOR_BLUE;
        return theme_color(tessel_theme::profile_colors[color_id]);
    }

    void draw_profile_color_dot(int cx, int cy, int r, int color_id,
                                bool selected) {
        Color fill = profile_accent(color_id);
        fill_circle(cx, cy, r, fill);
        stroke_circle(cx, cy, r, 2,
                      selected ? theme_color(tessel_theme::selected_badge_text) : theme_color(tessel_theme::row_border));
    }

    Color version_status_color(McVersionStatus st, bool selected = false) const {
        switch (st) {
            case MC_VERSION_STATUS_CONFIRMED:
                return selected ? theme_color(tessel_theme::success_selected) : success();
            case MC_VERSION_STATUS_EXPERIMENTAL:
                return selected ? theme_color(tessel_theme::warning_selected) : warning();
            case MC_VERSION_STATUS_NOT_SUPPORTED:
            default:
                return selected ? theme_color(tessel_theme::error_selected) : error();
        }
    }

    void draw_version_list(const UiModel &m) {
        int vc = (m.version_count > 0 && m.versions) ? m.version_count : 0;
        int count = vc + 1;
        int visible = visible_version_rows();
        int first = 0;
        if (count > visible) {
            first = m.sel - visible / 2;
            if (first < 0) first = 0;
            if (first > count - visible) first = count - visible;
        }
        int y0 = 284, rh = 76, gap = 10;
        for (int r = 0; r < visible && first + r < count; r++) {
            int i = first + r;
            int y = y0 + r * (rh + gap);
            bool selected = (i == m.sel);
            row_surface(LEFT_X, y, LIST_W, rh, selected);
            int cy = y + rh / 2;
            if (i < vc) {
                const McVersion &v = m.versions[i];
                McVersionStatus vst = mc_version_status_for_id(v.id, v.type);
                text_fit_vc(v.id, LEFT_X + 26, cy - 12, 22,
                            selected ? text() : text_soft(), LIST_W - 26 - 150);
                text_fit_vc(mc_version_status_label(vst), LEFT_X + 26,
                            cy + 15, 15, version_status_color(vst, selected),
                            LIST_W - 52);
                badge(v.type, LEFT_X + LIST_W - 22, cy - 14, selected, true);
            } else {
                draw_lucide_icon(LUCIDE_ARROW_LEFT, LEFT_X + 26, cy - 14, 28, selected ? text() : theme_color(tessel_theme::icon_dim));
                text_vc("Back", LEFT_X + 26 + 28 + 20, cy, 24,
                        selected ? text() : text_soft());
            }
        }
        // Scrollbar + range readout.
        if (count > visible) {
            int track_x = LEFT_X + LIST_W + 12;
            int track_y = y0;
            int track_h = visible * rh + (visible - 1) * gap;
            round_rect(track_x, track_y, 6, track_h, 3, theme_color(tessel_theme::scroll_track));
            int thumb_h = track_h * visible / count;
            if (thumb_h < 52) thumb_h = 52;
            int range = count - visible;
            int thumb_y = track_y + (range > 0 ? (track_h - thumb_h) * first / range : 0);
            round_rect(track_x, thumb_y, 6, thumb_h, 3, theme_color(tessel_theme::scroll_thumb));
        }
        char info[96];
        if (vc > 0) {
            int last = first + visible;
            if (last > vc) last = vc;
            int shown_first = first + 1;
            snprintf(info, sizeof(info), "%d-%d of %d versions", shown_first, last,
                     vc);
        } else {
            snprintf(info, sizeof(info), "No versions loaded");
        }
        text(info, LEFT_X + 4, 906, 18, dim());
    }

    void draw_profile_list(const UiModel &m) {
        int pc = m.profiles ? m.profiles->count : 0;
        if (pc < 0) pc = 0;
        if (pc > MAX_LAUNCH_PROFILES) pc = MAX_LAUNCH_PROFILES;
        int active = m.profiles ? m.profiles->active : -1;
        if (active < 0 || active >= pc) active = 0;
        int count = pc + 1;
        int visible = visible_version_rows();
        int first = 0;
        if (count > visible) {
            first = m.sel - visible / 2;
            if (first < 0) first = 0;
            if (first > count - visible) first = count - visible;
        }
        int y0 = 284, rh = 76, gap = 10;
        for (int r = 0; r < visible && first + r < count; r++) {
            int i = first + r;
            int y = y0 + r * (rh + gap);
            bool selected = (i == m.sel);
            row_surface(LEFT_X, y, LIST_W, rh, selected);
            int cy = y + rh / 2;
            if (i < pc) {
                const LaunchProfile &p = m.profiles->items[i];
                draw_profile_color_dot(LEFT_X + 38, cy, 13, p.color, selected);
                text_fit_vc(p.name, LEFT_X + 64, cy - 12, 22,
                            selected ? text() : text_soft(), 280);
                char when[64], sub[128];
                profiles_format_last_played(p.last_played, when, sizeof(when));
                if (p.last_played == 0 && p.play_count == 0)
                    snprintf(sub, sizeof(sub), "Never played");
                else
                    snprintf(sub, sizeof(sub), "%s - %u play%s", when,
                             p.play_count, p.play_count == 1 ? "" : "s");
                text_fit_vc(sub, LEFT_X + 64, cy + 15, 14, dim(), 280);
                if (i == active) {
                    int bw = 86, bx = LEFT_X + LIST_W - 22 - bw;
                    round_rect(bx, cy - 14, bw, 28, 14,
                               selected ? theme_color(tessel_theme::selected_badge_bg) : theme_color(tessel_theme::success_bg));
                    stroke_round_rect(bx, cy - 14, bw, 28, 14, 1,
                                      selected ? theme_color(tessel_theme::selected_badge_border) : theme_color(tessel_theme::success_border));
                    text_center("ACTIVE", bx + bw / 2, baseline_vc(cy, 13), 13,
                                selected ? theme_color(tessel_theme::selected_badge_text) : success());
                } else if (strcmp(p.name, p.version) != 0) {
                    text_fit_right(p.version, LEFT_X + LIST_W - 22, cy, 18, dim(), 160);
                }
            } else {
                draw_lucide_icon(LUCIDE_ARROW_LEFT, LEFT_X + 26, cy - 14, 28, selected ? text() : theme_color(tessel_theme::icon_dim));
                text_vc("Back", LEFT_X + 26 + 28 + 20, cy, 24,
                        selected ? text() : text_soft());
            }
        }
        if (count > visible) {
            int track_x = LEFT_X + LIST_W + 12;
            int track_y = y0;
            int track_h = visible * rh + (visible - 1) * gap;
            round_rect(track_x, track_y, 6, track_h, 3, theme_color(tessel_theme::scroll_track));
            int thumb_h = track_h * visible / count;
            if (thumb_h < 52) thumb_h = 52;
            int range = count - visible;
            int thumb_y = track_y + (range > 0 ? (track_h - thumb_h) * first / range : 0);
            round_rect(track_x, thumb_y, 6, thumb_h, 3, theme_color(tessel_theme::scroll_thumb));
        }
        char info[96];
        const LaunchProfile *ap = profiles_active(m.profiles);
        if (ap) snprintf(info, sizeof(info), "%d profiles - active: %s", pc, ap->name);
        else snprintf(info, sizeof(info), "No profiles");
        text_fit(info, LEFT_X + 4, 906, 18, dim(), LIST_W);
    }

    void draw_profile_detail_list(const UiModel &m) {
        const LaunchProfile *p = m.profiles && m.profile_index >= 0 &&
                                 m.profile_index < m.profiles->count
                                     ? &m.profiles->items[m.profile_index] : NULL;
        int count = profile_detail_row_count(p);
        int visible = visible_version_rows();
        int first = 0;
        if (count > visible) {
            first = m.sel - visible / 2;
            if (first < 0) first = 0;
            if (first > count - visible) first = count - visible;
        }
        int y0 = 292, rh = 76, gap = 10;
        for (int r = 0; r < visible && first + r < count; r++) {
            int i = first + r;
            int item = profile_detail_row_item(i, p);
            if (item < 0) continue;
            char dyn[200];
            const char *lbl = PAGE_DETAIL_LABEL(item, p, dyn, sizeof(dyn));
            draw_menu_row(LEFT_X, y0 + r * (rh + gap), LEFT_W, rh, lbl,
                          icon_for_action(PROFILE_DETAIL_ITEMS[item].action),
                          i == m.sel);
        }
        if (count > visible) {
            int track_x = LEFT_X + LEFT_W + 12;
            int track_y = y0;
            int track_h = visible * rh + (visible - 1) * gap;
            round_rect(track_x, track_y, 6, track_h, 3, theme_color(tessel_theme::scroll_track));
            int thumb_h = track_h * visible / count;
            if (thumb_h < 52) thumb_h = 52;
            int range = count - visible;
            int thumb_y = track_y + (range > 0 ? (track_h - thumb_h) * first / range : 0);
            round_rect(track_x, thumb_y, 6, thumb_h, 3, theme_color(tessel_theme::scroll_thumb));
        }
    }

    static void format_size(long long bytes, char *out, size_t sz) {
        if (!out || sz == 0) return;
        if (bytes < 0) bytes = 0;
        if (bytes >= 1024LL * 1024LL * 1024LL)
            snprintf(out, sz, "%.2f GB", (double)bytes / (1024.0 * 1024.0 * 1024.0));
        else if (bytes >= 1024LL * 1024LL)
            snprintf(out, sz, "%.1f MB", (double)bytes / (1024.0 * 1024.0));
        else if (bytes >= 1024LL)
            snprintf(out, sz, "%.1f KB", (double)bytes / 1024.0);
        else
            snprintf(out, sz, "%lld B", bytes);
    }

    static void format_last_played(long long ms, char *out, size_t sz) {
        if (!out || sz == 0) return;
        if (ms <= 0) {
            snprintf(out, sz, "Unknown");
            return;
        }
        worlds_format_utc_datetime(ms / 1000, out, sz);
    }

    static const WorldEntry *find_world_entry(const UiModel &m, const char *folder) {
        if (!m.worlds || !folder || !folder[0]) return NULL;
        for (int i = 0; i < m.worlds->count && i < MAX_WORLDS; i++) {
            if (strcmp(m.worlds->items[i].folder, folder) == 0)
                return &m.worlds->items[i];
        }
        return NULL;
    }

    static const WorldBackup *find_backup_entry(const UiModel &m, const char *id) {
        if (!m.backups || !id || !id[0]) return NULL;
        for (int i = 0; i < m.backups->count && i < MAX_WORLD_BACKUPS; i++) {
            if (strcmp(m.backups->items[i].id, id) == 0)
                return &m.backups->items[i];
        }
        return NULL;
    }

    void draw_world_list(const UiModel &m) {
        int wc = m.worlds ? m.worlds->count : 0;
        if (wc < 0) wc = 0;
        if (wc > MAX_WORLDS) wc = MAX_WORLDS;
        int count = wc + 1;
        int visible = visible_version_rows();
        int first = 0;
        if (count > visible) {
            first = m.sel - visible / 2;
            if (first < 0) first = 0;
            if (first > count - visible) first = count - visible;
        }
        int y0 = 284, rh = 76, gap = 10;
        for (int r = 0; r < visible && first + r < count; r++) {
            int i = first + r;
            int y = y0 + r * (rh + gap);
            bool selected = (i == m.sel);
            row_surface(LEFT_X, y, LIST_W, rh, selected);
            int cy = y + rh / 2;
            if (i < wc) {
                const WorldEntry &w = m.worlds->items[i];
                text_fit(w.display_name, LEFT_X + 26, y + 33, 21,
                         selected ? text() : text_soft(), LIST_W - 26 - 120);
                char played[64], pline[96];
                format_last_played(w.last_played_ms, played, sizeof(played));
                snprintf(pline, sizeof(pline), "Last played: %s", played);
                text_fit(pline, LEFT_X + 26, y + 60, 15,
                         selected ? theme_color(tessel_theme::selected_dim) : dim(), LIST_W - 26 - 26);
                char szbuf[32];
                format_size(w.size_bytes, szbuf, sizeof(szbuf));
                text_fit_right(szbuf, LEFT_X + LIST_W - 22, y + 33, 17,
                               dim(), 96);
            } else {
                draw_lucide_icon(LUCIDE_ARROW_LEFT, LEFT_X + 26, cy - 14, 28, selected ? text() : theme_color(tessel_theme::icon_dim));
                text_vc("Back", LEFT_X + 26 + 28 + 20, cy, 24,
                        selected ? text() : text_soft());
            }
        }
        if (count > visible) {
            int track_x = LEFT_X + LIST_W + 12;
            int track_y = y0;
            int track_h = visible * rh + (visible - 1) * gap;
            round_rect(track_x, track_y, 6, track_h, 3, theme_color(tessel_theme::scroll_track));
            int thumb_h = track_h * visible / count;
            if (thumb_h < 52) thumb_h = 52;
            int range = count - visible;
            int thumb_y = track_y + (range > 0 ? (track_h - thumb_h) * first / range : 0);
            round_rect(track_x, thumb_y, 6, thumb_h, 3, theme_color(tessel_theme::scroll_thumb));
        }
        char info[96];
        if (m.world_busy && m.world_job && m.world_job->op == WORLD_OP_SCAN_WORLDS)
            snprintf(info, sizeof(info), "Scanning worlds...");
        else
            snprintf(info, sizeof(info), "%d world%s", wc, wc == 1 ? "" : "s");
        text_fit(info, LEFT_X + 4, 906, 18, dim(), LIST_W);
    }

    void draw_world_backup_list(const UiModel &m) {
        int bc = m.backups ? m.backups->count : 0;
        if (bc < 0) bc = 0;
        if (bc > MAX_WORLD_BACKUPS) bc = MAX_WORLD_BACKUPS;
        int count = bc + 1;
        int visible = visible_version_rows();
        int first = 0;
        if (count > visible) {
            first = m.sel - visible / 2;
            if (first < 0) first = 0;
            if (first > count - visible) first = count - visible;
        }
        int y0 = 284, rh = 76, gap = 10;
        for (int r = 0; r < visible && first + r < count; r++) {
            int i = first + r;
            int y = y0 + r * (rh + gap);
            bool selected = (i == m.sel);
            row_surface(LEFT_X, y, LIST_W, rh, selected);
            int cy = y + rh / 2;
            if (i < bc) {
                const WorldBackup &b = m.backups->items[i];
                text_fit(b.id, LEFT_X + 26, y + 33, 20,
                         selected ? text() : text_soft(), LIST_W - 26 - 120);
                char when[64];
                if (b.created_unix > 0)
                    worlds_format_utc_datetime(b.created_unix, when, sizeof(when));
                else
                    snprintf(when, sizeof(when), "Unknown");
                char cline[112];
                if (b.legacy)
                    snprintf(cline, sizeof(cline), "Created: %s UTC - legacy", when);
                else
                    snprintf(cline, sizeof(cline), "Created: %s UTC", when);
                text_fit(cline, LEFT_X + 26, y + 60, 15,
                         selected ? theme_color(tessel_theme::selected_dim) : dim(), LIST_W - 26 - 26);
                char szbuf[32];
                format_size(b.size_bytes, szbuf, sizeof(szbuf));
                text_fit_right(szbuf, LEFT_X + LIST_W - 22, y + 33, 17,
                               dim(), 96);
            } else {
                draw_lucide_icon(LUCIDE_ARROW_LEFT, LEFT_X + 26, cy - 14, 28, selected ? text() : theme_color(tessel_theme::icon_dim));
                text_vc("Back", LEFT_X + 26 + 28 + 20, cy, 24,
                        selected ? text() : text_soft());
            }
        }
        if (count > visible) {
            int track_x = LEFT_X + LIST_W + 12;
            int track_y = y0;
            int track_h = visible * rh + (visible - 1) * gap;
            round_rect(track_x, track_y, 6, track_h, 3, theme_color(tessel_theme::scroll_track));
            int thumb_h = track_h * visible / count;
            if (thumb_h < 52) thumb_h = 52;
            int range = count - visible;
            int thumb_y = track_y + (range > 0 ? (track_h - thumb_h) * first / range : 0);
            round_rect(track_x, thumb_y, 6, thumb_h, 3, theme_color(tessel_theme::scroll_thumb));
        }
        char info[96];
        if (m.world_busy && m.world_job && m.world_job->op == WORLD_OP_SCAN_BACKUPS)
            snprintf(info, sizeof(info), "Loading backups...");
        else
            snprintf(info, sizeof(info), "%d backup%s", bc, bc == 1 ? "" : "s");
        text_fit(info, LEFT_X + 4, 906, 18, dim(), LIST_W);
    }

    static const char *PAGE_DETAIL_LABEL(int i, const LaunchProfile *p,
                                         char *buf, size_t sz) {
        if (i == 1 && p) {
            snprintf(buf, sz, "Memory (RAM): %d MB", p->ram_mb);
            return buf;
        }
        if (i == 2 && p) {
            snprintf(buf, sz, "Extra JVM options: %s",
                     p->jvm_args[0] ? p->jvm_args : "none");
            return buf;
        }
        if (i == 9 && p) {
            snprintf(buf, sz, "Profile color: %s",
                     profiles_color_label((int)p->color));
            return buf;
        }
        if (i == 12 && p) {
            int rh = profiles_valid_resolution(p->resolution_h)
                         ? p->resolution_h : PROFILE_RESOLUTION_DEFAULT;
            snprintf(buf, sz, "Resolution: %s",
                     profiles_resolution_label(rh));
            return buf;
        }
        if (i == 13 && p) {
            int b = profiles_valid_graphics_backend((int)p->graphics_backend)
                        ? (int)p->graphics_backend : PROFILE_GRAPHICS_VULKAN;
            snprintf(buf, sz, "Graphics backend: %s",
                     profiles_graphics_backend_label(b));
            return buf;
        }
        if (i == 14 && p) {
            int perf = profiles_valid_performance((int)p->performance)
                           ? (int)p->performance : PROFILE_PERF_BALANCED;
            snprintf(buf, sz, "Performance: %s",
                     profiles_performance_label(perf));
            return buf;
        }
        if (i == 15 && p) {
            int enabled = profiles_valid_online_skins((int)p->online_skins)
                              ? (int)p->online_skins : 0;
            snprintf(buf, sz, "Online skins (needs internet): %s",
                     profiles_online_skins_label(enabled));
            return buf;
        }
        if (i == 16 && p) {
            int enabled = profiles_valid_native_controller(
                              (int)p->native_controller)
                              ? (int)p->native_controller : 0;
            snprintf(buf, sz, "Native controller (mods): %s",
                     enabled ? "On (Experimental)" : "Off (default)");
            return buf;
        }
        return PROFILE_DETAIL_ITEMS[i].label;
    }

    void draw_screenshot_list(const UiModel &m) {
        int sc = m.screenshots ? m.screenshots->count : 0;
        if (sc < 0) sc = 0;
        if (sc > MAX_SCREENSHOTS) sc = MAX_SCREENSHOTS;
        int count = sc + 1;
        int visible = visible_version_rows();
        int first = 0;
        if (count > visible) {
            first = m.sel - visible / 2;
            if (first < 0) first = 0;
            if (first > count - visible) first = count - visible;
        }
        int y0 = 284, rh = 76, gap = 10;
        for (int r = 0; r < visible && first + r < count; r++) {
            int i = first + r;
            int y = y0 + r * (rh + gap);
            bool selected = (i == m.sel);
            row_surface(LEFT_X, y, LIST_W, rh, selected);
            int cy = y + rh / 2;
            if (i < sc) {
                draw_lucide_icon(LUCIDE_IMAGE, LEFT_X + 26, cy - 14, 28,
                     selected ? text() : theme_color(tessel_theme::icon_dim));
                text_fit_vc(m.screenshots->names[i], LEFT_X + 26 + 28 + 20,
                            cy, 21, selected ? text() : text_soft(),
                            LIST_W - 26 - 28 - 20 - 18);
            } else {
                draw_lucide_icon(LUCIDE_ARROW_LEFT, LEFT_X + 26, cy - 14, 28,
                     selected ? text() : theme_color(tessel_theme::icon_dim));
                text_vc("Back", LEFT_X + 26 + 28 + 20, cy, 24,
                        selected ? text() : text_soft());
            }
        }
        if (count > visible) {
            int track_x = LEFT_X + LIST_W + 12;
            int track_y = y0;
            int track_h = visible * rh + (visible - 1) * gap;
            round_rect(track_x, track_y, 6, track_h, 3, theme_color(tessel_theme::scroll_track));
            int thumb_h = track_h * visible / count;
            if (thumb_h < 52) thumb_h = 52;
            int range = count - visible;
            int thumb_y = track_y + (range > 0 ? (track_h - thumb_h) * first / range : 0);
            round_rect(track_x, thumb_y, 6, thumb_h, 3, theme_color(tessel_theme::scroll_thumb));
        }
        char info[96];
        snprintf(info, sizeof(info), "%d screenshot%s", sc, sc == 1 ? "" : "s");
        text(info, LEFT_X + 4, 906, 18, dim());
    }

    void draw_resource_pack_list(const UiModel &m) {
        int pc = m.resource_packs ? m.resource_packs->count : 0;
        if (pc < 0) pc = 0;
        if (pc > MAX_RESOURCE_PACKS) pc = MAX_RESOURCE_PACKS;
        int count = pc + 1;
        int visible = visible_version_rows();
        int first = 0;
        if (count > visible) {
            first = m.sel - visible / 2;
            if (first < 0) first = 0;
            if (first > count - visible) first = count - visible;
        }
        int y0 = 284, rh = 76, gap = 10;
        for (int r = 0; r < visible && first + r < count; r++) {
            int i = first + r;
            int y = y0 + r * (rh + gap);
            bool selected = (i == m.sel);
            row_surface(LEFT_X, y, LIST_W, rh, selected);
            int cy = y + rh / 2;
            if (i < pc) {
                const ResourcePackEntry &e = m.resource_packs->items[i];
                draw_lucide_icon(LUCIDE_PALETTE, LEFT_X + 26, cy - 14, 28,
                     selected ? text() : theme_color(tessel_theme::icon_dim));
                int bw = 62, bx = LEFT_X + LIST_W - 22 - bw;
                text_fit_vc(e.name, LEFT_X + 26 + 28 + 20, cy, 21,
                            selected ? text() : text_soft(),
                            LIST_W - 26 - 28 - 20 - 18 - bw - 12);
                round_rect(bx, cy - 14, bw, 28, 14,
                           e.enabled ? (selected ? theme_color(tessel_theme::selected_badge_bg) : theme_color(tessel_theme::success_bg))
                                     : (selected ? theme_color(tessel_theme::disabled_selected_fill) : theme_color(tessel_theme::disabled_fill)));
                stroke_round_rect(bx, cy - 14, bw, 28, 14, 1,
                                  e.enabled
                                      ? (selected ? theme_color(tessel_theme::selected_badge_border) : theme_color(tessel_theme::success_border))
                                      : theme_color(tessel_theme::disabled_border));
                text_center(e.enabled ? "ON" : "OFF", bx + bw / 2,
                            baseline_vc(cy, 12), 12,
                            e.enabled ? (selected ? theme_color(tessel_theme::selected_badge_text) : success())
                                      : dim());
            } else {
                draw_lucide_icon(LUCIDE_ARROW_LEFT, LEFT_X + 26, cy - 14, 28,
                     selected ? text() : theme_color(tessel_theme::icon_dim));
                text_vc("Back", LEFT_X + 26 + 28 + 20, cy, 24,
                        selected ? text() : text_soft());
            }
        }
        if (count > visible) {
            int track_x = LEFT_X + LIST_W + 12;
            int track_y = y0;
            int track_h = visible * rh + (visible - 1) * gap;
            round_rect(track_x, track_y, 6, track_h, 3, theme_color(tessel_theme::scroll_track));
            int thumb_h = track_h * visible / count;
            if (thumb_h < 52) thumb_h = 52;
            int range = count - visible;
            int thumb_y = track_y + (range > 0 ? (track_h - thumb_h) * first / range : 0);
            round_rect(track_x, thumb_y, 6, thumb_h, 3, theme_color(tessel_theme::scroll_thumb));
        }
        int enabled = 0;
        for (int i = 0; i < pc; i++)
            if (m.resource_packs->items[i].enabled) enabled++;
        char info[128];
        snprintf(info, sizeof(info), "%d resource pack%s - %d enabled", pc,
                 pc == 1 ? "" : "s", enabled);
        text_fit(info, LEFT_X + 4, 906, 18, dim(), LIST_W);
    }

    void draw_controls_bind_list(const UiModel &m) {
        const ControlSettings *ctl = m.controls;
        int profile = m.controls_bind_profile == CTRL_PROFILE_GAME
                          ? CTRL_PROFILE_GAME : CTRL_PROFILE_MENU;
        int na = controls_action_count(profile);
        int count = 1 + na + 2;
        int visible = visible_version_rows();
        int first = 0;
        if (count > visible) {
            first = m.sel - visible / 2;
            if (first < 0) first = 0;
            if (first > count - visible) first = count - visible;
        }
        int y0 = 292, rh = 76, gap = 10;
        for (int r = 0; r < visible && first + r < count; r++) {
            int i = first + r;
            int y = y0 + r * (rh + gap);
            bool selected = (i == m.sel);
            if (i == 0) {
                char lbl[80];
                snprintf(lbl, sizeof(lbl), "Profile: %s",
                         profile == CTRL_PROFILE_MENU ? "Menus" : "In-game");
                draw_menu_row(LEFT_X, y, LEFT_W, rh, lbl, LUCIDE_GAMEPAD_2,
                              selected, "Cross switches profile");
                continue;
            }
            if (i >= 1 && i <= na) {
                int a = i - 1;
                const char *label = controls_action_label(profile, a);
                int btn = ctl ? controls_binding(ctl, profile, a) : -1;
                const char *bn = controls_button_name(btn);
                bool conflict = ctl && controls_action_has_conflict(
                                           ctl, profile, a);
                row_surface(LEFT_X, y, LEFT_W, rh, selected);
                int cy = y + rh / 2;
                draw_lucide_icon(LUCIDE_SLIDERS_HORIZONTAL, LEFT_X + 26,
                                 cy - 14, 28,
                                 selected ? text()
                                          : theme_color(tessel_theme::icon_dim));
                int tx = LEFT_X + 26 + 28 + 20;
                int bw = text_w(bn, 13) + 28;
                if (bw < 72) bw = 72;
                int bx = LEFT_X + LEFT_W - 22 - bw;
                text_fit_vc(label, tx, cy, 20,
                            selected ? text() : text_soft(),
                            bx - 12 - tx);
                Color chip_fg = conflict ? warning()
                                         : (selected ? theme_color(tessel_theme::selected_badge_text)
                                                     : text_soft());
                Color chip_bg = conflict ? theme_color(tessel_theme::warning_bg)
                                         : (selected ? theme_color(tessel_theme::selected_badge_bg)
                                                     : theme_color(tessel_theme::card_fill));
                Color chip_br = conflict ? theme_color(tessel_theme::warning_border)
                                         : (selected ? theme_color(tessel_theme::selected_badge_border)
                                                     : theme_color(tessel_theme::card_border));
                round_rect(bx, cy - 14, bw, 28, 14, chip_bg);
                stroke_round_rect(bx, cy - 14, bw, 28, 14, 1, chip_br);
                text_center(bn, bx + bw / 2, baseline_vc(cy, 13), 13, chip_fg);
                continue;
            }
            if (i == na + 1) {
                draw_menu_row(LEFT_X, y, LEFT_W, rh, "Reset to default",
                              LUCIDE_ROTATE_CCW, selected,
                              "Restores the default menu and in-game buttons");
            } else {
                draw_menu_row(LEFT_X, y, LEFT_W, rh, "Back", LUCIDE_ARROW_LEFT,
                              selected);
            }
        }
        if (count > visible) {
            int track_x = LEFT_X + LEFT_W + 12;
            int track_y = y0;
            int track_h = visible * rh + (visible - 1) * gap;
            round_rect(track_x, track_y, 6, track_h, 3, theme_color(tessel_theme::scroll_track));
            int thumb_h = track_h * visible / count;
            if (thumb_h < 52) thumb_h = 52;
            int range = count - visible;
            int thumb_y = track_y + (range > 0 ? (track_h - thumb_h) * first / range : 0);
            round_rect(track_x, thumb_y, 6, thumb_h, 3, theme_color(tessel_theme::scroll_thumb));
        }
        char info[128];
        snprintf(info, sizeof(info), "%s profile - %d actions - scroll with D-pad",
                 profile == CTRL_PROFILE_MENU ? "Menus" : "In-game", na);
        text_fit(info, LEFT_X + 4, 906, 18, dim(), LEFT_W);
    }

    void draw_modrinth_left(const UiModel &m) {
        const ModrinthSnapshot *sn = m.modrinth;
        ModrinthProjectType filter = m.modrinth_filter;
        int mode = m.modrinth_mode;
        if (mode < 0 || mode > 2) mode = 0;
        int rc = (sn && sn->filter == filter) ? sn->result_count : 0;
        int vc = (mode == 1 && sn) ? sn->version_count : 0;
        int ic = (mode == 2 && sn) ? sn->installed_count : 0;
        int installed_total = sn ? sn->installed_count : 0;
        char labels[84][170];
        LucideIcon icons[84];
        int count = 0;
        char tmp[170];

        snprintf(tmp, sizeof(tmp), "Filter: %s",
                 modrinth_type_label(filter));
        snprintf(labels[count], sizeof(labels[count]), "%s", tmp);
        icons[count++] = LUCIDE_FUNNEL;
        snprintf(labels[count], sizeof(labels[count]), "%s",
                 "Search (PS4 keyboard)");
        icons[count++] = LUCIDE_SEARCH;

        if (mode == 2) {
            snprintf(labels[count], sizeof(labels[count]), "%s",
                     "<- Back to results");
            icons[count++] = LUCIDE_ARROW_LEFT;
            for (int i = 0; i < ic && count < 82; i++) {
                snprintf(labels[count], sizeof(labels[count]), "%s  %s",
                         sn->installed[i].title[0]
                             ? sn->installed[i].title
                             : sn->installed[i].filename,
                         sn->installed[i].version_number);
                icons[count++] = LUCIDE_PACKAGE;
            }
        } else if (mode == 1) {
            snprintf(labels[count], sizeof(labels[count]), "%s",
                     "<- Back to results");
            icons[count++] = LUCIDE_ARROW_LEFT;
            snprintf(labels[count], sizeof(labels[count]),
                     "Installed files (%d)", installed_total);
            icons[count++] = LUCIDE_PACKAGE;
            for (int i = 0; i < vc && count < 82; i++) {
                snprintf(labels[count], sizeof(labels[count]), "%s  (%s)",
                         sn->versions[i].version_number[0]
                             ? sn->versions[i].version_number
                             : sn->versions[i].version_id,
                         sn->versions[i].version_type);
                icons[count++] = LUCIDE_DOWNLOAD;
            }
        } else {
            snprintf(labels[count], sizeof(labels[count]),
                     "Installed files (%d)", installed_total);
            icons[count++] = LUCIDE_PACKAGE;
            for (int i = 0; i < rc && count < 82; i++) {
                snprintf(labels[count], sizeof(labels[count]), "%s",
                         sn->results[i].title[0] ? sn->results[i].title
                                                 : sn->results[i].slug);
                icons[count++] = LUCIDE_PACKAGE;
            }
        }
        if (count < 84) {
            snprintf(labels[count], sizeof(labels[count]), "%s", "Back");
            icons[count++] = LUCIDE_ARROW_LEFT;
        }

        int visible = visible_version_rows();
        int first = 0;
        if (count > visible) {
            first = m.sel - visible / 2;
            if (first < 0) first = 0;
            if (first > count - visible) first = count - visible;
        }
        int y0 = 292, rh = 76, gap = 10;
        for (int r = 0; r < visible && first + r < count; r++) {
            int i = first + r;
            draw_menu_row(LEFT_X, y0 + r * (rh + gap), LEFT_W, rh,
                          labels[i], icons[i], i == m.sel);
        }
        if (count > visible) {
            int track_x = LEFT_X + LEFT_W + 12;
            int track_y = y0;
            int track_h = visible * rh + (visible - 1) * gap;
            round_rect(track_x, track_y, 6, track_h, 3, theme_color(tessel_theme::scroll_track));
            int thumb_h = track_h * visible / count;
            if (thumb_h < 52) thumb_h = 52;
            int range = count - visible;
            int thumb_y = track_y + (range > 0 ? (track_h - thumb_h) * first / range : 0);
            round_rect(track_x, thumb_y, 6, thumb_h, 3, theme_color(tessel_theme::scroll_thumb));
        }
        char info[180];
        snprintf(info, sizeof(info), "%d result%s - %d version%s - %d installed",
                 rc, rc == 1 ? "" : "s", vc, vc == 1 ? "" : "s",
                 installed_total);
        text_fit(info, LEFT_X + 4, 906, 18, dim(), LIST_W);
    }

    static const char *modrinth_phase_label(ModrinthPhase p) {
        switch (p) {
        case MODRINTH_PHASE_IDLE: return "Idle";
        case MODRINTH_PHASE_REFRESHING: return "Loading installed files";
        case MODRINTH_PHASE_REFRESHED: return "Installed files ready";
        case MODRINTH_PHASE_SEARCHING: return "Searching";
        case MODRINTH_PHASE_RESULTS: return "Search results";
        case MODRINTH_PHASE_LOADING_VERSIONS: return "Loading versions";
        case MODRINTH_PHASE_VERSIONS_READY: return "Versions ready";
        case MODRINTH_PHASE_RESOLVING: return "Resolving dependencies";
        case MODRINTH_PHASE_DOWNLOADING: return "Downloading";
        case MODRINTH_PHASE_VERIFYING: return "Verifying hashes";
        case MODRINTH_PHASE_COMMITTING: return "Installing";
        case MODRINTH_PHASE_CONFIRM_REPLACE: return "Confirm replacement";
        case MODRINTH_PHASE_INSTALLED: return "Installed";
        case MODRINTH_PHASE_REMOVING: return "Removing";
        case MODRINTH_PHASE_REMOVED: return "Removed";
        case MODRINTH_PHASE_ERROR: return "Error";
        case MODRINTH_PHASE_CANCELLED: return "Cancelled";
        default: return "Unknown";
        }
    }

    void draw_modrinth(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const ModrinthSnapshot *sn = m.modrinth;
        text("Browse Modrinth", ix, PANEL_Y + 96, 42, text());
        char line[256], line2[256];
        const char *pname = (sn && sn->profile_name[0]) ? sn->profile_name : "-";
        const char *mcv = (sn && sn->mc_version[0]) ? sn->mc_version : "-";
        snprintf(line, sizeof(line), "Profile %s - Minecraft %s - %s",
                 pname, mcv,
                 sn && sn->is_fabric ? "Fabric" : "Vanilla");
        text_fit(line, ix, PANEL_Y + 156, 22, dim(), 1000);
        snprintf(line2, sizeof(line2), "Filter: %s    Search: %.120s",
                 modrinth_type_label(m.modrinth_filter),
                 (sn && sn->query[0]) ? sn->query : "(empty)");
        text_fit(line2, ix, PANEL_Y + 190, 22, text_soft(), 1000);
        rect(ix, PANEL_Y + 224, 1000, 1, theme_color(tessel_theme::divider));

        const char *msg = (sn && sn->message[0]) ? sn->message
                                                 : "Ready to browse Modrinth.";
        Color sc = result_color(msg);
        panel(ix, PANEL_Y + 246, 1000, 196, 18, theme_color(tessel_theme::card_fill),
              theme_color(tessel_theme::card_border), 1);
        fill_circle(ix + 32, PANEL_Y + 286, 6, m.modrinth_busy ? accent_hi() : sc);
        text("Status", ix + 56, PANEL_Y + 278, 18, dim());
        char ph[160];
        snprintf(ph, sizeof(ph), "%s%s",
                 sn ? modrinth_phase_label(sn->phase) : "Idle",
                 m.modrinth_busy ? "..." : "");
        text_fit(ph, ix + 56, PANEL_Y + 316, 26, m.modrinth_busy ? accent_hi() : sc,
                 900);
        text_fit(msg, ix + 56, PANEL_Y + 352, 21, text_soft(), 900);
        if (m.modrinth_busy && sn && sn->files_total > 0) {
            char prog[160];
            snprintf(prog, sizeof(prog), "%d/%d files", sn->files_done,
                     sn->files_total);
            progress_bar(ix + 56, PANEL_Y + 388, 700, 10, sn->files_done,
                         sn->files_total, theme_color(tessel_theme::progress_fill),
                         theme_color(tessel_theme::progress_track));
            if (sn->bytes_total > 0) {
                char b1[64], b2[64];
                format_size((long long)sn->bytes_done, b1, sizeof(b1));
                format_size((long long)sn->bytes_total, b2, sizeof(b2));
                snprintf(prog, sizeof(prog), "%s / %s", b1, b2);
            }
            text_fit(prog, ix + 56, PANEL_Y + 412, 18, dim(), 900);
        } else {
            text("Network, hash and file work runs in the background.",
                 ix + 56, PANEL_Y + 402, 18, dim());
        }

        int y = PANEL_Y + 464;
        if (sn && sn->warning_count > 0) {
            int shown = sn->warning_count < 3 ? sn->warning_count : 3;
            for (int i = 0; i < shown; i++) {
                text_fit(sn->warnings[i], ix, y, 18, warning(), 1000);
                y += 23;
            }
            if (sn->warning_count > shown) {
                char more[64];
                snprintf(more, sizeof(more), "+%d more dependency warning%s",
                         sn->warning_count - shown,
                         sn->warning_count - shown == 1 ? "" : "s");
                text_fit(more, ix, y, 18, warning(), 1000);
                y += 23;
            } else {
                y += 4;
            }
        }
        if (sn && sn->project_id[0]) {
            char proj[256];
            snprintf(proj, sizeof(proj), "Project: %s (%s)",
                     sn->project_title[0] ? sn->project_title : sn->project_id,
                     sn->project_slug[0] ? sn->project_slug : sn->project_id);
            text_fit(proj, ix, y, 22, text_soft(), 1000);
            y += 28;
        }
        if (sn && sn->version_number[0]) {
            char ver[200];
            snprintf(ver, sizeof(ver), "Selected version: %s",
                     sn->version_number);
            text_fit(ver, ix, y, 21, text_soft(), 1000);
            y += 26;
        }
        if (sn) {
            char count[180];
            snprintf(count, sizeof(count),
                     "Results: %d    Versions: %d    Installed files: %d",
                     sn->filter == m.modrinth_filter ? sn->result_count : 0,
                     sn->version_count, sn->installed_count);
            text_fit(count, ix, y, 20, dim(), 1000);
        }
        const char *hint = "Cross  Select option";
        if (sn && sn->phase == MODRINTH_PHASE_CONFIRM_REPLACE)
            hint = "Cross  Replace Tessel-installed files / Circle cancel";
        else if (m.modrinth_mode == 2)
            hint = "Cross twice on an installed file  Remove (Tessel-owned only)";
        else if (m.modrinth_mode == 1)
            hint = "Cross twice on a version  Install with required dependencies";
        else
            hint = "Cross  Search (IME), change filter or select a result";
        glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
        text_vc(hint, ix + 42, PANEL_Y + 656, 20, accent_hi());
    }

    void draw_left_column(const UiModel &m) {
        text(PAGE_TITLE[m.page], LEFT_X, 212, 46, text());

        char sub[160];
        if (m.page == P_HOME) snprintf(sub, sizeof(sub), "Choose an action to get started.");
        else if (m.page == P_ACCOUNTS) snprintf(sub, sizeof(sub), "Microsoft sign-in unavailable; Play uses the local profile when needed.");
        else if (m.page == P_VERSIONS) {
            if (m.version_count > 0)
                snprintf(sub, sizeof(sub), "%d versions from the Mojang manifest.", m.version_count);
            else
                snprintf(sub, sizeof(sub), "Mojang version manifest.");
        } else if (m.page == P_PROFILES) {
            const LaunchProfile *ap = profiles_active(m.profiles);
            if (ap) snprintf(sub, sizeof(sub), "Active profile: %s (Minecraft %s).", ap->name, ap->version);
            else snprintf(sub, sizeof(sub), "Choose what Play launches.");
        } else if (m.page == P_PROFILE_DETAIL) {
            const LaunchProfile *p = m.profiles && m.profile_index >= 0 &&
                                     m.profile_index < m.profiles->count
                                         ? &m.profiles->items[m.profile_index] : NULL;
            if (p) snprintf(sub, sizeof(sub), "%s - Minecraft %s.", p->name, p->version);
            else snprintf(sub, sizeof(sub), "Profile settings.");
        } else if (m.page == P_PROFILE_DELETE) {
            snprintf(sub, sizeof(sub), "Confirm profile removal.");
        } else if (m.page == P_PROFILE_FABRIC_API) {
            snprintf(sub, sizeof(sub), "Confirm official Fabric API download.");
        } else if (m.page == P_WORLDS) {
            int wc = m.worlds ? m.worlds->count : 0;
            snprintf(sub, sizeof(sub), "%d worlds in this profile.", wc);
        } else if (m.page == P_WORLD_DETAIL) {
            const WorldEntry *w = find_world_entry(m, m.world_folder);
            if (w) snprintf(sub, sizeof(sub), "%s - world options.", w->display_name);
            else snprintf(sub, sizeof(sub), "World options.");
        } else if (m.page == P_WORLD_BACKUPS) {
            int bc = m.backups ? m.backups->count : 0;
            snprintf(sub, sizeof(sub), "%d backups for this world.", bc);
        } else if (m.page == P_WORLD_RESTORE) {
            snprintf(sub, sizeof(sub), "Confirm backup restore.");
        } else if (m.page == P_WORLD_DELETE) {
            snprintf(sub, sizeof(sub), "Confirm world deletion.");
        } else if (m.page == P_SCREENSHOTS) {
            int sc = m.screenshots ? m.screenshots->count : 0;
            snprintf(sub, sizeof(sub), "%d screenshots in this profile.", sc);
        } else if (m.page == P_SCREENSHOT_VIEW) {
            snprintf(sub, sizeof(sub), "Screenshot viewer.");
        } else if (m.page == P_SETTINGS_BACKUP) {
            snprintf(sub, sizeof(sub), "Export or import launcher settings.");
        } else if (m.page == P_SETTINGS_IMPORT_CONFIRM) {
            snprintf(sub, sizeof(sub), "Confirm settings import.");
        } else if (m.page == P_DISABLE_OVERRIDES_CONFIRM) {
            snprintf(sub, sizeof(sub), "Confirm runtime_env.cfg rename.");
        } else if (m.page == P_PLAY_OFFLINE_CONFIRM) {
            snprintf(sub, sizeof(sub), "Microsoft sign-in did not complete.");
        } else if (m.page == P_CONTROLS_BINDINGS) {
            snprintf(sub, sizeof(sub), "Reassign controller buttons for menus and in-game.");
        } else if (m.page == P_RESOURCE_PACKS) {
            snprintf(sub, sizeof(sub), "Enable or disable local resource packs.");
        } else if (m.page == P_CRASH_REPORT) {
            bool failed = m.crash && m.crash->launch_failed;
            snprintf(sub, sizeof(sub), "%s",
                     failed ? "Launch failure details and logs."
                            : "Latest log and crash report summary.");
        } else if (m.page == P_WHATS_NEW) {
            const char *ver = (m.whats_new && m.whats_new->version[0])
                                  ? m.whats_new->version : TESSEL_VERSION;
            snprintf(sub, sizeof(sub), "What's new in Tessel %s.", ver);
        } else if (m.page == P_MODRINTH) {
            const ModrinthSnapshot *sn = m.modrinth;
            const char *pname = (sn && sn->profile_name[0]) ? sn->profile_name : "-";
            const char *mcv = (sn && sn->mc_version[0]) ? sn->mc_version : "-";
            snprintf(sub, sizeof(sub), "%s - Minecraft %s - %s.", pname, mcv,
                     modrinth_type_label(m.modrinth_filter));
        } else if (m.page == P_PROFILE_SODIUM_IRIS) {
            const LaunchProfile *p = sodium_iris_profile(m);
            if (!p) snprintf(sub, sizeof(sub), "Sodium + Iris install.");
            else if (sodium_iris_page_supported(m))
                snprintf(sub, sizeof(sub), "Confirm pinned Fabric API, Sodium and Iris.");
            else {
                char sr[200] = "";
                (void)sodium_iris_support(p->version, profiles_is_fabric(p), sr,
                                          sizeof(sr));
                snprintf(sub, sizeof(sub), "%s", sr);
            }
        } else snprintf(sub, sizeof(sub), "Network and launcher information.");
        text_fit(sub, LEFT_X, 252, 20, dim(), LEFT_W);

        if (m.page == P_VERSIONS) {
            draw_version_list(m);
            return;
        }
        if (m.page == P_PROFILES) {
            draw_profile_list(m);
            return;
        }
        if (m.page == P_PROFILE_DETAIL) {
            draw_profile_detail_list(m);
            return;
        }
        if (m.page == P_WORLDS) {
            draw_world_list(m);
            return;
        }
        if (m.page == P_WORLD_BACKUPS) {
            draw_world_backup_list(m);
            return;
        }
        if (m.page == P_SCREENSHOTS) {
            draw_screenshot_list(m);
            return;
        }
        if (m.page == P_RESOURCE_PACKS) {
            draw_resource_pack_list(m);
            return;
        }
        if (m.page == P_SCREENSHOT_VIEW) return;
        if (m.page == P_CRASH_REPORT) {
            draw_crash_report_left(m);
            return;
        }
        if (m.page == P_WHATS_NEW) {
            draw_whats_new_left(m);
            return;
        }
        if (m.page == P_MODRINTH) {
            draw_modrinth_left(m);
            return;
        }
        if (m.page == P_PROFILE_SODIUM_IRIS) {
            draw_sodium_iris_left(m);
            return;
        }
        if (m.page == P_CONTROLS_BINDINGS) {
            draw_controls_bind_list(m);
            return;
        }

        int count = PAGE_NITEMS[m.page];
        int y0 = 292, rh = 88, gap = 12;
        if (count > 11) { rh = 44; gap = 4; }
        else if (count > 10) { rh = 48; gap = 6; }
        else if (count > 8) { rh = 60; gap = 8; }
        else if (count > 7) { rh = 66; gap = 8; }
        else if (count > 6) { rh = 76; gap = 10; }
        for (int i = 0; i < count; i++) {
            const Item &it = PAGE_ITEMS[m.page][i];
            char dyn[160];
            const char *lbl = it.label;
            if (m.page == P_SETTINGS && i == 2 && m.diagnostics) {
                snprintf(dyn, sizeof(dyn), "Diagnostic logging: %s",
                         diagnostics_value(m.diagnostics));
                lbl = dyn;
            } else if (m.page == P_SETTINGS && i == 9) {
                snprintf(dyn, sizeof(dyn), "Quiet startup check: %s",
                         m.update_quiet_check ? "On" : "Off");
                lbl = dyn;
            } else if (m.page == P_PROFILE_FABRIC_API && i == 1 &&
                       m.fabric_api && m.fabric_api->phase == FAB_API_INSTALLING) {
                lbl = "Back";
            }
            char play_sub[96];
            const char *subline = NULL;
            if (m.page == P_HOME && i == 0) {
                play_mode_text(m.auth, play_sub, sizeof(play_sub));
                subline = play_sub;
            }
            LucideIcon lic = (m.page == P_HOME) ? home_lucide_icon(i)
                                                : icon_for_action(it.action);
            draw_menu_row(LEFT_X, y0 + i * (rh + gap), LEFT_W, rh, lbl,
                          lic, i == m.sel, subline);
        }
    }

    // ---- right panel shell ----------------------------------------------
    void panel_shell() {
        repaint_panel_corners(RIGHT_X, PANEL_Y, RIGHT_W, PANEL_H, 28);
        panel(RIGHT_X, PANEL_Y, RIGHT_W, PANEL_H, 28, surface(), border(), 1);
        // Subtle inner top edge highlight.
        rect(RIGHT_X + 34, PANEL_Y + 1, RIGHT_W - 68, 1, theme_color(tessel_theme::panel_highlight_line));
    }

    // ---- home ------------------------------------------------------------
    void draw_pixel_block(int x, int y, int cell) {
        // 16x16 grass block, deterministic pixel texture.
        rect(x - 5, y - 5, cell * 16 + 10, cell * 16 + 10, theme_color(tessel_theme::shadow));
        rect(x - 2, y - 2, cell * 16 + 4, cell * 16 + 4, theme_color(tessel_theme::block_border));
        const Color grass[4] = {
            theme_color(tessel_theme::art_grass[0]),
            theme_color(tessel_theme::art_grass[1]),
            theme_color(tessel_theme::art_grass[2]),
            theme_color(tessel_theme::art_grass[3]),
        };
        const Color dirt[5] = {
            theme_color(tessel_theme::art_dirt[0]),
            theme_color(tessel_theme::art_dirt[1]),
            theme_color(tessel_theme::art_dirt[2]),
            theme_color(tessel_theme::art_dirt[3]),
            theme_color(tessel_theme::art_dirt[4]),
        };
        for (int r = 0; r < 16; r++) {
            for (int col = 0; col < 16; col++) {
                int h = (r * 73 + col * 37 + ((r * col) % 17) * 11) % 12;
                bool is_grass = (r < 3) ||
                    (r == 3 && ((col * 7 + r * 3) % 5 != 0)) ||
                    (r == 4 && ((col * 5) % 7 == 0)) ||
                    (r == 5 && ((col + 2) % 9 == 0));
                Color px;
                if (is_grass) {
                    px = grass[h % 4];
                    if (col == 15 || r == 0) px = grass[3];
                } else {
                    px = dirt[h % 5];
                    if (col == 15 || r == 15) px = dirt[4];
                    if (r >= 12 && (h % 3 == 0)) px = dirt[4];
                }
                rect(x + col * cell, y + r * cell, cell, cell, px);
            }
        }
        // Dark outline + top-left sheen.
        stroke_round_rect(x - 1, y - 1, cell * 16 + 2, cell * 16 + 2, 0, 1, theme_color(tessel_theme::block_outline));
    }

    struct ActionCopy { const char *title; const char *l1; const char *l2; const char *hint; };

    static ActionCopy home_copy(int sel) {
        switch (sel) {
        case 0: return {"Play", "Starts online with a saved Microsoft account,", "or offline with the local offline profile.", "Cross  Launch Minecraft"};
        case 1: return {"Profiles", "Choose which Minecraft version Play", "launches.", "Cross  Open profiles"};
        case 2: return {"Accounts", "Microsoft sign-in is unavailable;", "Play starts offline when no account is saved.", "Cross  Open accounts"};
        case 3: return {"Versions", "Browse Mojang's version manifest and", "install a game version.", "Cross  Open versions"};
        default: return {"Settings", "Test the Mojang manifest connection and", "review launcher details.", "Cross  Open settings"};
        }
    }

    void account_status_text(const UiModel &m, char *out, int outsz, Color *dot) {
        *dot = muted();
        if (!m.auth) { snprintf(out, outsz, "Not signed in"); return; }
        if (m.auth->state == AUTH_WAITING) {
            snprintf(out, outsz, "Signing in...");
            *dot = accent_hi();
        } else if (m.auth->profile_name[0]) {
            snprintf(out, outsz, "%s", m.auth->profile_name);
            *dot = success();
        } else {
            snprintf(out, outsz, "Not signed in");
        }
    }

    void draw_home(const UiModel &m) {
        int ix = RIGHT_X + 56;
        int top = PANEL_Y + 56;

        text("Minecraft", ix, top + 76, 72, text());
        text("Java Edition", ix, top + 138, 46, accent_hi());
        text("Play Java Edition on your PS4 with a local offline profile.", ix, top + 200, 22, dim());
        text("Microsoft sign-in is currently unavailable.", ix, top + 232, 22, dim());

        rect(ix, top + 272, 520, 1, theme_color(tessel_theme::divider));

        const LaunchProfile *ap = profiles_active(m.profiles);
        const char *ap_name = ap ? ap->name : MC_VERSION_ID;
        const char *ap_ver = ap ? ap->version : MC_VERSION_ID;
        char prof_disp[128];
        if (strcmp(ap_name, ap_ver) == 0) snprintf(prof_disp, sizeof(prof_disp), "%s", ap_name);
        else snprintf(prof_disp, sizeof(prof_disp), "%s (%s)", ap_name, ap_ver);
        text("Profile", ix, top + 314, 18, dim());
        text_fit(prof_disp, ix, top + 358, 28, text(), 210);

        Color dot = muted();
        char acct[96];
        account_status_text(m, acct, sizeof(acct), &dot);
        int col2 = ix + 236;
        text("Account", col2, top + 314, 18, dim());
        fill_circle(col2 + 6, top + 348, 5, dot);
        text_fit(acct, col2 + 22, top + 358, 26, text(), 280);

        ActionCopy cp = home_copy(m.sel);
        rect(ix, top + 398, 520, 1, theme_color(tessel_theme::divider));
        text(cp.title, ix, top + 446, 30, text());
        if (m.sel == 0) {
            char mode[96];
            play_mode_text(m.auth, mode, sizeof(mode));
            text_fit(mode, ix, top + 480, 19, accent_hi(), 520);
            text_fit(cp.l1, ix, top + 508, 21, dim(), 520);
            text_fit(cp.l2, ix, top + 534, 21, dim(), 520);
            glyph_cross(ix + 15, top + 578, 15, accent_hi());
            text_vc(cp.hint, ix + 42, top + 578, 21, accent_hi());
        } else {
            text_fit(cp.l1, ix, top + 486, 21, dim(), 520);
            text_fit(cp.l2, ix, top + 516, 21, dim(), 520);
            glyph_cross(ix + 15, top + 556, 15, accent_hi());
            text_vc(cp.hint, ix + 42, top + 556, 21, accent_hi());
        }

        // Launch warning / leftover complete-world warning.
        if (m.current_world_count > 0 && m.current_world_name &&
            m.current_world_name[0] && m.current_world_path &&
            m.current_world_path[0]) {
            char wname[256], wpath[640];
            if (m.current_world_count > 1)
                snprintf(wname, sizeof(wname),
                         "Complete world left in current-world: %s (+%d more)",
                         m.current_world_name, m.current_world_count - 1);
            else
                snprintf(wname, sizeof(wname),
                         "Complete world left in current-world: %s",
                         m.current_world_name);
            snprintf(wpath, sizeof(wpath), "Location: %s",
                     m.current_world_path);
            text_fit(wname, ix, top + 614, 19, warning(), 520);
            text_fit(wpath, ix, top + 644, 17, warning(), 520);
        } else {
            McVersionStatus active_status = mc_version_status_for_id(ap_ver, NULL);
            if (active_status == MC_VERSION_STATUS_EXPERIMENTAL) {
                char warn[192];
                if (mc_version_experimental_warning(ap_ver, warn, sizeof(warn)))
                    text_fit(warn, ix, top + 614, 20,
                             version_status_color(active_status), 520);
            } else {
                text("Game loading may take up to a minute.", ix, top + 614, 20, error());
            }
            text("A loading screen is shown while Minecraft starts.", ix, top + 644, 20, error());
        }

        // Game tile.
        int tile = 352;
        int tx = RIGHT_X + RIGHT_W - 56 - tile;
        int ty = top + 36;
        round_rect(tx + 6, ty + 12, tile, tile, 36, theme_color(tessel_theme::shadow));
        round_rect_vgrad(tx, ty, tile, tile, 36, theme_color(tessel_theme::tile_top), theme_color(tessel_theme::tile_bottom));
        stroke_round_rect(tx, ty, tile, tile, 36, 2, theme_color(tessel_theme::tile_border));
        draw_pixel_block(tx + (tile - 288) / 2, ty + (tile - 288) / 2, 18);
    }

    // ---- accounts --------------------------------------------------------
    void draw_avatar(int cx, int cy, int r, const char *name) {
        fill_circle(cx, cy, r, accent());
        stroke_circle(cx, cy, r, 2, theme_color(tessel_theme::avatar_border));
        if (name && name[0]) {
            char initial[2] = {name[0], 0};
            if (initial[0] >= 'a' && initial[0] <= 'z') initial[0] = (char)(initial[0] - 32);
            int px = 52;
            text_center(initial, cx, baseline_vc(cy, px), px, text());
        } else {
            draw_lucide_icon(LUCIDE_USER_ROUND, cx - 24, cy - 24, 48, theme_color(tessel_theme::avatar_icon));
        }
    }

    void draw_message_box(int x, int y, int w, int h, const char *msg, Color dot,
                          Color bg, Color line) {
        round_rect(x, y, w, h, 16, bg);
        stroke_round_rect(x, y, w, h, 16, 1, line);
        fill_circle(x + 28, y + h / 2, 5, dot);
        text_fit_vc(msg, x + 48, y + h / 2, 20, text_soft(), w - 76);
    }

    void draw_offline_account(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const char *name = (m.auth && m.auth->offline_name[0])
            ? m.auth->offline_name : "OfflinePlayer";
        text("Offline account", ix, PANEL_Y + 92, 38, text());
        text("Local player name used when Play starts offline. No Microsoft sign-in.", ix,
             PANEL_Y + 132, 20, dim());

        int av_cx = ix + 60;
        int av_cy = PANEL_Y + 256;
        draw_avatar(av_cx, av_cy, 60, name);
        int tx = ix + 152;
        text_fit(name, tx, av_cy - 6, 42, text(), 760);
        fill_circle(tx + 6, av_cy + 30, 5, success());
        text("Local offline profile", tx + 22, av_cy + 38, 22, success());

        rect(ix, PANEL_Y + 366, 1000, 1, theme_color(tessel_theme::divider));
        int c1 = ix, c2 = ix + 360, c3 = ix + 720;
        text("Player name", c1, PANEL_Y + 408, 18, dim());
        text_fit(name, c1, PANEL_Y + 450, 28, text(), 330);
        text("Used by", c2, PANEL_Y + 408, 18, dim());
        text("Play (offline)", c2, PANEL_Y + 450, 28, text());
        text("Profile file", c3, PANEL_Y + 408, 18, dim());
        text_fit("/data/tessel/profiles/default_offline.json", c3, PANEL_Y + 448, 20, text(), 280);

        text("Renaming keeps your player ID and existing offline worlds.", ix,
             PANEL_Y + 548, 21, dim());
        glyph_cross(ix + 15, PANEL_Y + 624, 15, accent_hi());
        text_vc("Cross  Change name with the PS4 keyboard", ix + 42, PANEL_Y + 624, 21,
                accent_hi());
    }

    void draw_accounts(const UiModel &m) {
        if (m.sel == 1) {
            draw_offline_account(m);
            return;
        }
        int ix = RIGHT_X + 56;
        const AuthStatus *as = m.auth;
        int state = as ? (int)as->state : 0;

        text("Microsoft account", ix, PANEL_Y + 92, 38, text());
        text_fit("Microsoft sign-in is currently unavailable; Play starts offline when needed.",
                 ix, PANEL_Y + 132, 20, warning(), 1000);

        if (state == AUTH_WAITING && as) {
            // Step 1: address.
            panel(ix, PANEL_Y + 174, 600, 116, 18, theme_color(tessel_theme::card_wait_fill), theme_color(tessel_theme::card_border), 1);
            text("Open this address in a browser", ix + 36, PANEL_Y + 212, 20, dim());
            text_fit(as->verify_uri, ix + 36, PANEL_Y + 256, 26, accent_hi(), 528);

            // Step 2: code.
            panel(ix, PANEL_Y + 310, 600, 190, 20, theme_color(tessel_theme::card_wait_fill), accent(), 2);
            text("Enter this code", ix + 36, PANEL_Y + 350, 20, dim());
            if (as->user_code[0])
                text_tracked_center(as->user_code, ix + 300, PANEL_Y + 464, 60, text(), 10);
            else
                text_center("------", ix + 300, PANEL_Y + 464, 60, dim());

            // Scan shortcut for the same device-code sign-in URL.
            int qx = ix + 640, qy = PANEL_Y + 174, qw = 360, qh = 420;
            panel(qx, qy, qw, qh, 18, theme_color(tessel_theme::card_wait_fill),
                  theme_color(tessel_theme::card_border), 1);
            text_center("Scan with your phone", qx + qw / 2, qy + 30, 18, dim());
            const int qr_max = 334;
            int qr_side = qr_side_for(as->verify_uri, qr_max);
            int qr_area_top = qy + 46;
            int qr_area_h = 334;
            if (qr_side > 0) {
                int qr_top = qr_area_top + (qr_area_h - qr_side) / 2;
                draw_qr_centered(as->verify_uri, qx + qw / 2, qr_top, qr_max);
            } else {
                text_center("QR code unavailable", qx + qw / 2,
                            qy + qh / 2, 20, dim());
            }
            text_center("Then enter the code", qx + qw / 2, qy + 402, 16,
                        dim());

            int dots = 1 + (m.frame / 24) % 3;
            char line[64];
            snprintf(line, sizeof(line), "Waiting for authorization%.*s", dots, "...");
            text(line, ix, PANEL_Y + 562, 24, accent_hi());
            if (as->message[0]) {
                char shown[160];
                fit_text(as->message, 20, 600, shown, sizeof(shown));
                text(shown, ix, PANEL_Y + 602, 20, dim());
            }
            char note[160];
            fit_text("This screen updates automatically when sign-in finishes.",
                     20, 600, note, sizeof(note));
            text(note, ix, PANEL_Y + 642, 20, dim());
            return;
        }

        bool signed_in = as && as->profile_name[0];
        int av_cx = ix + 60;
        int av_cy = PANEL_Y + 256;
        draw_avatar(av_cx, av_cy, 60, signed_in ? as->profile_name : NULL);

        int tx = ix + 152;
        if (signed_in) {
            text_fit(as->profile_name, tx, av_cy - 6, 42, text(), 760);
            fill_circle(tx + 6, av_cy + 30, 5, success());
            text("Signed in to Microsoft", tx + 22, av_cy + 38, 22, success());
        } else {
            text("Not signed in", tx, av_cy - 6, 40, text());
            text("No Microsoft account on this console", tx, av_cy + 38, 21, dim());
        }

        int y = PANEL_Y + 386;
        if (state == AUTH_ERROR && as && as->message[0]) {
            draw_message_box(ix, y, 1000, 88, as->message, error(), theme_color(tessel_theme::error_bg), theme_color(tessel_theme::error_border));
            y += 112;
        } else if (state == AUTH_DONE && signed_in) {
            draw_message_box(ix, y, 1000, 88,
                "Account saved on this console. Ready to play Minecraft: Java Edition.",
                success(), theme_color(tessel_theme::success_bg), theme_color(tessel_theme::success_border));
            y += 112;
        } else if (as && as->message[0]) {
            draw_message_box(ix, y, 1000, 88, as->message, accent_hi(),
                             theme_color(tessel_theme::card_wait_fill), theme_color(tessel_theme::card_border));
            y += 112;
        } else if (signed_in) {
            text("Ready to play Minecraft: Java Edition.", ix, y + 20, 22, dim());
            y += 50;
        } else {
            text("Microsoft sign-in is currently unavailable.", ix, y + 8, 22, warning());
            text("Use Play from the Home menu to play with the local profile.", ix, y + 40, 22, dim());
            y += 84;
        }

        if (signed_in) {
            int by = PANEL_Y + 556;
            text("Your Microsoft profile is stored on this console and used to", ix, by, 20, dim());
            text("verify ownership through Xbox Live when you play online.", ix, by + 32, 20, dim());
            text("Sign-in to switch accounts is currently unavailable.", ix, by + 74, 20, dim());
        } else {
            int by = PANEL_Y + 520;
            if (by < y + 20) by = y + 20;
            text("When sign-in is available", ix, by, 22, text());
            draw_lucide_icon(LUCIDE_LOG_IN, ix, by + 22, 26, accent_hi());
            text("Use Microsoft sign-in when it becomes available again.", ix + 40, by + 42, 20, dim());
            fill_circle(ix + 13, by + 73, 4, accent_hi());
            text("Open the web address on your phone or PC and enter the code.",
                 ix + 40, by + 82, 20, dim());
            fill_circle(ix + 13, by + 113, 4, accent_hi());
            text("Keep the console online until your profile is saved.", ix + 40, by + 122, 20, dim());
        }
    }

    // ---- versions --------------------------------------------------------
    static const char *pretty_type(const char *t) {
        if (strcmp(t, "release") == 0) return "Release";
        if (strcmp(t, "snapshot") == 0) return "Snapshot";
        if (strcmp(t, "old_beta") == 0) return "Old Beta";
        if (strcmp(t, "old_alpha") == 0) return "Old Alpha";
        if (strcmp(t, "old_beta_alpha") == 0) return "Old Beta / Alpha";
        return t[0] ? t : "Unknown";
    }

    void draw_install_progress_box(const UiModel &m, int x, int y, int w, int h,
                                   const char *title) {
        if (!m.install) return;
        const InstallStatus *is = m.install;
        Color sc = accent_hi();
        if (is->phase == INST_ERROR) sc = error();
        else if (is->phase == INST_DONE) sc = success();
        Color line = (is->phase == INST_ERROR) ? theme_color(tessel_theme::error_border) :
                     (is->phase == INST_DONE) ? theme_color(tessel_theme::success_border) : theme_color(tessel_theme::card_border);
        panel(x, y, w, h, 18, theme_color(tessel_theme::card_fill), line, 1);
        fill_circle(x + 28, y + 38, 5, sc);
        if (title && title[0]) {
            text(title, x + 48, y + 46, 24, text());
        } else {
            text("Install in progress", x + 48, y + 46, 24, text());
        }
        if (is->version_id[0]) {
            char right[96];
            snprintf(right, sizeof(right), "%s", is->version_id);
            text_fit_right(right, x + w - 28, y + 46, 20, dim(), 260);
        }
        text_fit(is->message[0] ? is->message : "Preparing install...",
                 x + 28, y + 82, 20, dim(), w - 56);
        if (is->phase != INST_DONE && is->phase != INST_ERROR) {
            progress_bar(x + 28, y + h - 26, w - 56, 10,
                         is->done, is->total, theme_color(tessel_theme::progress_fill),
                         theme_color(tessel_theme::progress_track));
            if (is->total > 0) {
                char pct[32];
                snprintf(pct, sizeof(pct), "%d%%",
                         (int)((long long)is->done * 100 / is->total));
                text_right(pct, x + w - 28, y + 82, 18, dim());
            }
        }
    }

    void draw_versions(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const InstallStatus *is = m.install;
        bool sel_is_version = (m.sel >= 0 && m.sel < m.version_count && m.versions != NULL);

        if (sel_is_version) {
            const McVersion &v = m.versions[m.sel];
            char head[80];
            snprintf(head, sizeof(head), "%s", v.id);
            text_fit(head, ix, PANEL_Y + 96, 42, text(), 1000);
            badge(v.type, ix, PANEL_Y + 118, false, false);
            McVersionStatus vst = mc_version_status_for_id(v.id, v.type);
            char status_line[192];
            if (!mc_version_experimental_warning(v.id, status_line,
                                                 sizeof(status_line))) {
                snprintf(status_line, sizeof(status_line), "Status: %s",
                         mc_version_status_label(vst));
            }
            text_fit(status_line, ix, PANEL_Y + 166, 20,
                     version_status_color(vst), 1000);

            text("Press Cross to download client.jar and install the", ix, PANEL_Y + 206, 22, dim());
            text("libraries, assets and logging config for this version.", ix, PANEL_Y + 238, 22, dim());

            bool has_job = is && is->phase != INST_IDLE && strcmp(is->version_id, v.id) == 0;
            if (has_job) {
                const char *title = "Installing files";
                if (is->phase == INST_DONE) title = "Installed";
                else if (is->phase == INST_ERROR) title = "Install failed";
                draw_install_progress_box(m, ix, PANEL_Y + 294, 1000, 136, title);
            } else {
                rect(ix, PANEL_Y + 294, 1000, 1, theme_color(tessel_theme::divider));
                text("Download", ix, PANEL_Y + 336, 18, dim());
                text("client.jar", ix, PANEL_Y + 378, 26, text());
                int c2 = ix + 380;
                text("Then install", c2, PANEL_Y + 336, 18, dim());
                text("libraries, assets, logging config", c2, PANEL_Y + 378, 26, text());
                rect(ix, PANEL_Y + 422, 1000, 1, theme_color(tessel_theme::divider));
            }

            if (m.install_busy && is && strcmp(is->version_id, v.id) != 0) {
                draw_install_progress_box(m, ix, PANEL_Y + 482, 1000, 142,
                                          "Install in progress");
            } else if (!m.install_busy && m.version_count > 0) {
                text("Versions are installed into /data/tessel on this console.", ix,
                     PANEL_Y + 560, 20, dim());
            }
            {
                const LaunchProfile *ap = profiles_active(m.profiles);
                char pline[160];
                if (ap)
                    snprintf(pline, sizeof(pline),
                             "Play launches active profile %s (Minecraft %s).",
                             ap->name, ap->version);
                else
                    snprintf(pline, sizeof(pline), "Play launches " MC_VERSION_ID ".");
                text_fit(pline, ix, PANEL_Y + 640, 20, dim(), 1000);
            }
            text(m.show_snapshots ? "Square  Hide snapshots"
                                  : "Square  Show snapshots",
                 ix, PANEL_Y + 680, 20, accent_hi());
        } else {
            bool empty = (m.version_count <= 0);
            text(empty ? "No versions loaded" : "Version library", ix, PANEL_Y + 96, 42, text());
            if (empty) {
                text("The Mojang version list could not be loaded. Check the network", ix,
                     PANEL_Y + 176, 22, dim());
                text("connection in Settings, then return to Home and open Versions again.", ix,
                     PANEL_Y + 208, 22, dim());
            } else {
                text("Choose a version on the left and press Cross to download and", ix,
                     PANEL_Y + 176, 22, dim());
                text("install its client, libraries, assets and logging configuration.", ix,
                     PANEL_Y + 208, 22, dim());
            }
            rect(ix, PANEL_Y + 266, 1000, 1, theme_color(tessel_theme::divider));
            text("Loaded versions", ix, PANEL_Y + 316, 18, dim());
            char cnt[32];
            if (m.version_count > 0) snprintf(cnt, sizeof(cnt), "%d", m.version_count);
            else snprintf(cnt, sizeof(cnt), "Not loaded");
            text(cnt, ix, PANEL_Y + 360, 28, text());
            int c2 = ix + 380;
            const LaunchProfile *ap = profiles_active(m.profiles);
            text("Launcher target", c2, PANEL_Y + 316, 18, dim());
            text_fit(ap ? ap->version : MC_VERSION_ID, c2, PANEL_Y + 360, 28, text(), 300);
            int c3 = ix + 720;
            text("Source", c3, PANEL_Y + 316, 18, dim());
            text("Mojang manifest", c3, PANEL_Y + 360, 28, text());
            rect(ix, PANEL_Y + 404, 1000, 1, theme_color(tessel_theme::divider));

            if (m.install_busy) {
                draw_install_progress_box(m, ix, PANEL_Y + 452, 1000, 142,
                                          "Install in progress");
            }
            text(m.show_snapshots ? "Square  Hide snapshots"
                                  : "Square  Show snapshots",
                 ix, PANEL_Y + 640, 20, accent_hi());
        }
    }

    // ---- settings --------------------------------------------------------
    Color result_color(const char *msg) {
        if (!msg) return accent_hi();
        if (strstr(msg, "FAIL") || strstr(msg, "failed") || strstr(msg, "error") ||
            strstr(msg, "Error") || strstr(msg, "not supported") ||
            strstr(msg, "Not supported") || strstr(msg, "missing") ||
            strstr(msg, "mismatch") || strstr(msg, "Another") ||
            strstr(msg, "Blocked") || strstr(msg, "refused"))
            return error();
        if (strstr(msg, "OK") || strstr(msg, "Loaded") || strstr(msg, "done") ||
            strstr(msg, "renamed") || strstr(msg, "Active profile") ||
            strstr(msg, "Installed Fabric") || strstr(msg, "Exported") ||
            strstr(msg, "Imported"))
            return success();
        return accent_hi();
    }

    void draw_diagnostics_settings(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const DiagnosticsSettings *d = m.diagnostics;
        bool on = d && d->verbose_logs;
        text("Diagnostic logging", ix, PANEL_Y + 96, 42, text());
        text("Writes sdl.log, mesa.log, vk_shim.log, gl.log, glfw.log, dlopen.log,",
             ix, PANEL_Y + 156, 20, dim());
        text("openal.log, jit.log and lwjgl2.log. Off by default; can slow or use disk.",
             ix, PANEL_Y + 188, 20, dim());
        rect(ix, PANEL_Y + 224, 1000, 1, theme_color(tessel_theme::divider));

        panel(ix, PANEL_Y + 268, 1000, 112, 18,
              on ? theme_color(tessel_theme::success_bg) : theme_color(tessel_theme::card_fill),
              on ? theme_color(tessel_theme::success_border) : theme_color(tessel_theme::card_border), 1);
        fill_circle(ix + 32, PANEL_Y + 324, 6, on ? success() : muted());
        text(on ? "On" : "Off", ix + 56, PANEL_Y + 316, 30, on ? success() : text());
        text(on ? "Writes these verbose logs on the console."
                : "No verbose native logs are written.",
             ix + 56, PANEL_Y + 352, 20, dim());

        text("Saved setting", ix, PANEL_Y + 438, 18, dim());
        text("/data/tessel/diagnostics.cfg", ix, PANEL_Y + 478, 26, text());
        text("Changes take effect the next time Minecraft launches.", ix,
             PANEL_Y + 542, 21, dim());
        glyph_cross(ix + 15, PANEL_Y + 624, 15, accent_hi());
        text_vc("Cross  Toggle diagnostic logging", ix + 42, PANEL_Y + 624, 21,
                accent_hi());
    }

    void draw_bug_report_settings(const UiModel &m) {
        (void)m;
        int ix = RIGHT_X + 56;
        text("Report a bug", ix, PANEL_Y + 96, 42, text());
        text("Found a problem? Open a GitHub issue and describe what happened.", ix,
             PANEL_Y + 156, 22, dim());
        text("Crash report prefills a redacted summary; add steps and expected results.", ix,
             PANEL_Y + 188, 22, dim());
        rect(ix, PANEL_Y + 224, 1000, 1, theme_color(tessel_theme::divider));

        panel(ix, PANEL_Y + 268, 1000, 112, 18, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border), 1);
        fill_circle(ix + 32, PANEL_Y + 324, 6, accent_hi());
        text("GitHub Issues", ix + 56, PANEL_Y + 316, 20, dim());
        text_fit("github.com/MaCHeaMaRoBi/tessel/issues/new", ix + 56, PANEL_Y + 352,
                 26, text(), 900);
        text("Tessel " TESSEL_VERSION, ix, PANEL_Y + 438, 18, dim());
        text("Press Cross to show a large QR code for the new issue page.", ix,
             PANEL_Y + 542, 21, dim());
        text("Scan it with your phone, or type the address on your phone or PC.", ix,
             PANEL_Y + 574, 21, dim());
        glyph_cross(ix + 15, PANEL_Y + 648, 15, accent_hi());
        text_vc("Cross  Show bug report QR code", ix + 42, PANEL_Y + 648, 21,
                accent_hi());
    }

    void draw_crash_settings(const UiModel &m) {
        int ix = RIGHT_X + 56;
        text("Crash report", ix, PANEL_Y + 96, 42, text());
        text("Inspect Minecraft's latest log exception summary and newest", ix,
             PANEL_Y + 156, 22, dim());
        text("crash-reports/ file for the active profile.", ix,
             PANEL_Y + 188, 22, dim());
        rect(ix, PANEL_Y + 224, 1000, 1, theme_color(tessel_theme::divider));

        char gd[256] = "/data/tessel/game";
        const LaunchProfile *ap = profiles_active(m.profiles);
        if (ap) (void)profiles_game_dir(ap, gd, sizeof(gd));
        char latest[CRASH_PATH_MAX] = "";
        (void)crash_latest_log_path(gd, latest, sizeof(latest));
        panel(ix, PANEL_Y + 264, 1000, 150, 18, theme_color(tessel_theme::card_fill),
              theme_color(tessel_theme::card_border), 1);
        text("Latest log path (copy into a bug report)", ix + 28,
             PANEL_Y + 304, 18, dim());
        int py = draw_wrapped_text(latest[0] ? latest : "(no log path)",
                                   ix + 28, PANEL_Y + 338, 19, text_soft(),
                                   944, 2, 24);
        text_fit(gd, ix + 28, py + 10, 18, dim(), 944);
        text("The viewer redacts tokens and account details before showing",
             ix, PANEL_Y + 468, 20, dim());
        text("log lines, and never reads account.json or settings.cfg.",
             ix, PANEL_Y + 500, 20, dim());
        text("Use the scrollable page to read the full summary and copy the",
             ix, PANEL_Y + 554, 20, dim());
        text("displayed log paths into a GitHub issue.",
             ix, PANEL_Y + 586, 20, dim());
        glyph_cross(ix + 15, PANEL_Y + 664, 15, accent_hi());
        text_vc("Cross  View crash report and logs", ix + 42,
                PANEL_Y + 664, 21, accent_hi());
    }

    void draw_crash_report_left(const UiModel &m) {
        const CrashReportView *cr = m.crash;
        bool failed = cr && cr->launch_failed;
        bool evidence = cr && cr->has_crash_evidence;
        bool overrides = cr && cr->overrides_active;
        int shift = overrides ? 36 : 0;
        Color dot = failed ? error() : (evidence ? warning() : accent_hi());
        Color fill = failed ? theme_color(tessel_theme::error_bg) : theme_color(tessel_theme::card_fill);
        Color line = failed ? theme_color(tessel_theme::error_border) : theme_color(tessel_theme::card_border);
        panel(LEFT_X, 292, LEFT_W, 154 + shift, 18, fill, line, 1);
        fill_circle(LEFT_X + 30, 330, 6, dot);
        const char *title = failed ? "Launch failed"
                          : evidence ? "Crash evidence found"
                                     : "Latest log and crash report";
        text_fit(title, LEFT_X + 50, 340, 25,
                 failed ? error() : (evidence ? warning() : text()), 480);
        char prof[160];
        if (cr && (cr->profile[0] || cr->version[0]))
            snprintf(prof, sizeof(prof), "%s  -  Minecraft %s",
                     cr->profile[0] ? cr->profile : "Profile",
                     cr->version[0] ? cr->version : "unknown");
        else
            snprintf(prof, sizeof(prof), "No profile recorded");
        text_fit(prof, LEFT_X + 30, 384, 19, dim(), 500);
        const char *why = "";
        if (cr) {
            if (failed && cr->launch_error[0]) why = cr->launch_error;
            else if (cr->crash_summary[0]) why = cr->crash_summary;
            else if (cr->latest_summary[0]) why = cr->latest_summary;
        }
        text_fit(why[0] ? why : "No exception recorded.", LEFT_X + 30, 422,
                 18, text_soft(), 500);
        if (overrides)
            text_fit("Advanced overrides active", LEFT_X + 30, 452, 18,
                     warning(), 500);

        panel(LEFT_X, 468 + shift, LEFT_W, 190, 18, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border),
              1);
        text("Report a bug", LEFT_X + 30, 508 + shift, 22, text());
        text("Cross opens a large QR code to", LEFT_X + 30, 540 + shift, 17, dim());
        text("scan with your phone. It prefills", LEFT_X + 30, 566 + shift, 17, dim());
        text("a GitHub issue with redacted logs.", LEFT_X + 30, 592 + shift, 17,
             dim());
        glyph_cross(LEFT_X + 30, 628 + shift, 14, accent_hi());
        text_vc("Cross  Report a bug", LEFT_X + 54, 628 + shift, 19,
                accent_hi());

        panel(LEFT_X, 680 + shift, LEFT_W, 122, 18, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border),
              1);
        text("Navigation", LEFT_X + 30, 720 + shift, 20, text());
        text("Up/down or stick scrolls the report one line at a time.",
             LEFT_X + 30, 752 + shift, 18, dim());
        text("Circle returns to the previous page.", LEFT_X + 30, 780 + shift, 18,
             dim());
    }

    void draw_report_qr_overlay(const UiModel &m) {
        const char *qr_url = (m.report_qr_url && m.report_qr_url[0])
                                 ? m.report_qr_url : BUG_REPORT_URL;
        round_rect_vgrad(0, 0, UI_W, UI_H, 0, bg_top(), bg_bottom());
        int pw = 1080, ph = 1048;
        int px = (UI_W - pw) / 2;
        int py = (UI_H - ph) / 2;
        round_rect(px + 8, py + 10, pw, ph, 32, theme_color(tessel_theme::shadow));
        panel(px, py, pw, ph, 32, surface(), border_hi(), 2);
        int cx = UI_W / 2;
        text_center("Report a bug", cx, py + 62, 42, text());
        char sub[160];
        const char *summary = (m.page == P_CRASH_REPORT)
            ? "Scan with your phone: prefilled GitHub issue with redacted crash/log summary."
            : "Scan with your phone: prefilled GitHub issue with Tessel version and bug template.";
        fit_text(summary, 21, 960, sub, sizeof(sub));
        text_center(sub, cx, py + 100, 21, dim());

        const int max_side = 840;
        int side = qr_side_for(qr_url, max_side);
        int hint_cy = py + ph - 36;
        int area_top = py + 126;
        int area_bottom = hint_cy - 24;
        int top = area_top + (area_bottom - area_top - side) / 2;
        if (top < area_top) top = area_top;
        draw_qr_centered(qr_url, cx, top, max_side);

        int gl = 26, ggap = 10, tgap = 14;
        int label_w = text_w("Close", 21);
        int total = gl + ggap + gl + tgap + label_w;
        int hx = cx - total / 2;
        glyph_cross(hx + gl / 2, hint_cy, gl / 2, accent_hi());
        glyph_circle(hx + gl + ggap + gl / 2, hint_cy, gl / 2, error());
        text_vc("Close", hx + gl + ggap + gl + tgap, hint_cy, 21, text_soft());
    }

    void draw_crash_report(const UiModel &m) {
        const CrashReportView *cr = m.crash;
        int ix = RIGHT_X + 56;
        int body_y = PANEL_Y + 204;
        int body_lh = 25;
        int card_y = PANEL_Y + 24;
        int card_h = 164;
        panel(ix, card_y, 1000, card_h, 18, theme_color(tessel_theme::card_fill),
              theme_color(tessel_theme::card_border), 1);
        text("Copy log path into your bug report", ix + 26, card_y + 26, 17,
             dim());
        const char *latest =
            (cr && cr->latest_log_path[0]) ? cr->latest_log_path : "(no latest.log path)";
        draw_wrapped_text(latest, ix + 26, card_y + 48, 16, text_soft(),
                          948, 2, 18);
        text("Crash report path", ix + 26, card_y + 88, 17, dim());
        const char *rep =
            (cr && cr->crash_report_path[0]) ? cr->crash_report_path
                                           : "(no crash report found)";
        draw_wrapped_text(rep, ix + 26, card_y + 110, 16,
                          (cr && cr->crash_report_path[0]) ? text_soft() : dim(),
                          948, 3, 18);

        int total = cr ? cr->line_count : 0;
        if (total < 0) total = 0;
        if (total > CRASH_MAX_LINES) total = CRASH_MAX_LINES;
        int first = crash_scroll_clamp(total, CRASH_VISIBLE_LINES,
                                       m.crash_scroll);
        if (!cr || total == 0) {
            text("No crash report data loaded.", ix, body_y + 40, 26, dim());
        } else {
            for (int r = 0; r < CRASH_VISIBLE_LINES; r++) {
                int i = first + r;
                if (i >= total) break;
                const CrashLine &ln = cr->lines[i];
                Color col = text_soft();
                if (ln.kind == CRASH_LINE_HEADER) col = accent_hi();
                else if (ln.kind == CRASH_LINE_ERROR) col = error();
                else if (ln.kind == CRASH_LINE_DIM) col = dim();
                else if (ln.kind == CRASH_LINE_TRUNCATED) col = warning();
                text_fit(ln.text, ix, body_y + 18 + r * body_lh, 18, col, 950);
            }
        }
        if (total > CRASH_VISIBLE_LINES) {
            int track_x = ix + 982;
            int track_y = body_y + 4;
            int track_h = CRASH_VISIBLE_LINES * body_lh - 8;
            round_rect(track_x, track_y, 6, track_h, 3, theme_color(tessel_theme::scroll_track));
            int thumb_h = track_h * CRASH_VISIBLE_LINES / total;
            if (thumb_h < 48) thumb_h = 48;
            if (thumb_h > track_h) thumb_h = track_h;
            int range = total - CRASH_VISIBLE_LINES;
            int thumb_y = track_y +
                          (range > 0 ? (track_h - thumb_h) * first / range : 0);
            round_rect(track_x, thumb_y, 6, thumb_h, 3, theme_color(tessel_theme::scroll_thumb));
        }
        char info[96];
        if (total > 0) {
            int last = first + CRASH_VISIBLE_LINES;
            if (last > total) last = total;
            snprintf(info, sizeof(info), "Lines %d-%d of %d", first + 1, last,
                     total);
        } else {
            snprintf(info, sizeof(info), "No lines");
        }
        int hint_y = PANEL_Y + PANEL_H - 48;
        if (cr && cr->opengl_fallback_hint) {
            text_fit("The game switched to OpenGL after a crash. Relaunch to retry with Vulkan.",
                     ix, hint_y, 19, warning(), 1000);
            hint_y -= 24;
        }
        if (cr && cr->vulkan_oom_hint) {
            text_fit("Vulkan out of memory: try 720p, render distance 6, and keep memory at 768 MB.",
                     ix, hint_y, 19, warning(), 1000);
        }
        text(info, ix, PANEL_Y + PANEL_H - 22, 18, dim());
        if (cr && cr->truncated)
            text_right("Report truncated (see full log files)", ix + 1000,
                       PANEL_Y + PANEL_H - 22, 18, warning());
    }

    void draw_whats_new_left(const UiModel &m) {
        const char *ver = (m.whats_new && m.whats_new->version[0])
                              ? m.whats_new->version : TESSEL_VERSION;
        panel(LEFT_X, 292, LEFT_W, 154, 18, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border), 1);
        fill_circle(LEFT_X + 30, 330, 6, accent_hi());
        char title[128];
        snprintf(title, sizeof(title), "Tessel %s release notes", ver);
        text_fit(title, LEFT_X + 50, 340, 25, text(), 480);
        text("Launcher polish and compatibility", LEFT_X + 30, 384, 19, dim());
        text("improvements in this update.", LEFT_X + 30, 412, 19, dim());

        panel(LEFT_X, 468, LEFT_W, 220, 18, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border), 1);
        text("Navigation", LEFT_X + 30, 512, 22, text());
        text("Up/down or stick scrolls the notes.", LEFT_X + 30, 552, 18,
             dim());
        text("Cross or Circle closes this page.", LEFT_X + 30, 582, 18, dim());
        text("Reopen from Settings > What's new.", LEFT_X + 30, 612, 18, dim());
        glyph_cross(LEFT_X + 30, 654, 15, accent_hi());
        text_vc("Cross  Close release notes", LEFT_X + 56, 654, 20,
                accent_hi());
    }

    void draw_whats_new(const UiModel &m) {
        const WhatsNewView *wn = m.whats_new;
        int ix = RIGHT_X + 56;
        const char *ver = (wn && wn->version[0]) ? wn->version : TESSEL_VERSION;
        char head[160];
        snprintf(head, sizeof(head), "What's new in Tessel %s", ver);
        text_fit(head, ix, PANEL_Y + 96, 42, text(), 1000);
        text("Shown once after an update - scroll for all release notes.", ix,
             PANEL_Y + 148, 20, dim());
        rect(ix, PANEL_Y + 176, 1000, 1, theme_color(tessel_theme::divider));

        int body_y = PANEL_Y + 214;
        int body_lh = 25;
        int total = wn ? wn->line_count : 0;
        if (total < 0) total = 0;
        if (total > WHATS_NEW_MAX_LINES) total = WHATS_NEW_MAX_LINES;
        int first = whats_new_scroll_clamp(total, WHATS_NEW_VISIBLE_LINES,
                                           m.whats_new_scroll);
        if (!wn || total == 0) {
            text("No release notes available.", ix, body_y + 24, 22, dim());
        } else {
            for (int r = 0; r < WHATS_NEW_VISIBLE_LINES; r++) {
                int i = first + r;
                if (i >= total) break;
                const WhatsNewLine &ln = wn->lines[i];
                if (ln.kind == WHATS_NEW_BLANK) continue;
                Color col = text_soft();
                if (ln.kind == WHATS_NEW_HEADING) col = accent_hi();
                else if (ln.kind == WHATS_NEW_BODY) col = dim();
                text_fit(ln.text, ix + 8, body_y + r * body_lh, 18, col, 940);
            }
        }
        if (total > WHATS_NEW_VISIBLE_LINES) {
            int track_x = ix + 982;
            int track_y = body_y;
            int track_h = WHATS_NEW_VISIBLE_LINES * body_lh - 8;
            round_rect(track_x, track_y, 6, track_h, 3, theme_color(tessel_theme::scroll_track));
            int thumb_h = track_h * WHATS_NEW_VISIBLE_LINES / total;
            if (thumb_h < 48) thumb_h = 48;
            if (thumb_h > track_h) thumb_h = track_h;
            int range = total - WHATS_NEW_VISIBLE_LINES;
            int thumb_y = track_y +
                          (range > 0 ? (track_h - thumb_h) * first / range : 0);
            round_rect(track_x, thumb_y, 6, thumb_h, 3, theme_color(tessel_theme::scroll_thumb));
        }
        char info[96];
        if (total > 0) {
            int last = first + WHATS_NEW_VISIBLE_LINES;
            if (last > total) last = total;
            snprintf(info, sizeof(info), "Lines %d-%d of %d", first + 1, last,
                     total);
        } else {
            snprintf(info, sizeof(info), "No lines");
        }
        text(info, ix, PANEL_Y + PANEL_H - 22, 18, dim());
    }

    void draw_whats_new_settings(const UiModel &m) {
        (void)m;
        int ix = RIGHT_X + 56;
        text("What's new", ix, PANEL_Y + 96, 42, text());
        text("Read the release notes for this Tessel update.", ix,
             PANEL_Y + 156, 22, dim());
        text("The page also opens automatically once after an update.", ix,
             PANEL_Y + 188, 22, dim());
        rect(ix, PANEL_Y + 224, 1000, 1, theme_color(tessel_theme::divider));
        panel(ix, PANEL_Y + 268, 1000, 140, 18, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border),
              1);
        fill_circle(ix + 32, PANEL_Y + 328, 6, accent_hi());
        text("Installed version", ix + 56, PANEL_Y + 318, 20, dim());
        text("Tessel " TESSEL_VERSION, ix + 56, PANEL_Y + 360, 30, text());
        text("Highlights, fixes and compatibility changes in this release.",
             ix + 56, PANEL_Y + 394, 18, dim());
        text("From the release page: D-pad or stick scrolls the notes;", ix,
             PANEL_Y + 462, 21, dim());
        text("Cross or Circle closes and returns to Settings.", ix,
             PANEL_Y + 494, 21, dim());
        glyph_cross(ix + 15, PANEL_Y + 648, 15, accent_hi());
        text_vc("Cross  Open release notes", ix + 42, PANEL_Y + 648, 21,
                accent_hi());
    }

    void draw_fabric_settings(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const LaunchProfile *ap = profiles_active(m.profiles);
        const char *ver = ap ? ap->version : MC_VERSION_ID;
        char profile_name[80], mods[320], line[200];
        snprintf(profile_name, sizeof(profile_name), "Fabric %s", ver);
        LaunchProfile fp;
        memset(&fp, 0, sizeof(fp));
        if (ap && profiles_is_fabric(ap)) {
            snprintf(fp.name, sizeof(fp.name), "%s", ap->name);
            snprintf(fp.version, sizeof(fp.version), "%s", ap->version);
        } else {
            snprintf(fp.name, sizeof(fp.name), "%s", profile_name);
            snprintf(fp.version, sizeof(fp.version), "%s", ver);
        }
        char gd[256];
        if (!profiles_game_dir(&fp, gd, sizeof(gd)))
            snprintf(gd, sizeof(gd), "/data/tessel/games/Fabric");
        snprintf(mods, sizeof(mods), "%s/mods", gd);

        text("Fabric mod loader", ix, PANEL_Y + 96, 42, text());
        text("Install Fabric Loader for the active Minecraft version and", ix,
             PANEL_Y + 156, 22, dim());
        text("create/select a Fabric profile. Mods are user-supplied only.", ix,
             PANEL_Y + 188, 22, dim());
        rect(ix, PANEL_Y + 224, 1000, 1, theme_color(tessel_theme::divider));

        panel(ix, PANEL_Y + 252, 1000, 150, 18, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border), 1);
        fill_circle(ix + 32, PANEL_Y + 288, 6, accent_hi());
        snprintf(line, sizeof(line), "Fabric profile: %s (Minecraft %s)",
                 fp.name, fp.version);
        text_fit(line, ix + 56, PANEL_Y + 296, 22, text(), 900);
        if (ap && profiles_is_fabric(ap)) {
            snprintf(line, sizeof(line), "Fabric Loader %s", ap->fabric_loader);
            text_fit(line, ix + 56, PANEL_Y + 330, 20, dim(), 900);
        } else {
            text("Loader version is chosen from meta.fabricmc.net on install.",
                 ix + 56, PANEL_Y + 330, 20, dim());
        }
        text("Mods folder (create/copy user mods here):", ix + 56,
             PANEL_Y + 364, 19, dim());

        text_fit(mods, ix, PANEL_Y + 432, 24, text_soft(), 1000);
        text("Fabric official servers: meta.fabricmc.net, maven.fabricmc.net", ix,
             PANEL_Y + 478, 19, dim());
        const FabricStatus *fs = m.fabric;
        if (fs && fs->phase != FAB_IDLE) {
            text("Status", ix, PANEL_Y + 528, 18, dim());
            text_fit(fs->message, ix, PANEL_Y + 562, 21,
                     result_color(fs->message), 1000);
        }
        glyph_cross(ix + 15, PANEL_Y + 660, 15, accent_hi());
        text_vc("Cross  Install Fabric and select profile", ix + 42,
                PANEL_Y + 660, 21, accent_hi());
    }

    void draw_settings_backup_summary(const UiModel &m) {
        (void)m;
        int ix = RIGHT_X + 56;
        text("Back up settings", ix, PANEL_Y + 96, 42, text());
        text("Save launcher settings to one file, or restore them from it.", ix,
             PANEL_Y + 156, 22, dim());
        text("No account data, sign-in tokens or client ID are ever included.", ix,
             PANEL_Y + 188, 22, dim());
        rect(ix, PANEL_Y + 224, 1000, 1, theme_color(tessel_theme::divider));
        panel(ix, PANEL_Y + 268, 1000, 112, 18, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border), 1);
        fill_circle(ix + 32, PANEL_Y + 324, 6, accent_hi());
        text("Backup file", ix + 56, PANEL_Y + 316, 20, dim());
        text("/data/tessel/settings_backup.cfg", ix + 56, PANEL_Y + 352, 26, text());
        text("Includes controls, diagnostic logging and launch profiles", ix,
             PANEL_Y + 438, 21, dim());
        text("(RAM, JVM options, names, versions, colors and play counts).", ix,
             PANEL_Y + 470, 21, dim());
        glyph_cross(ix + 15, PANEL_Y + 648, 15, accent_hi());
        text_vc("Cross  Open backup options", ix + 42, PANEL_Y + 648, 21,
                accent_hi());
    }

    void draw_settings_backup(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const char *title = m.sel == 0 ? "Export settings"
                          : (m.sel == 1 ? "Import settings" : "Back up settings");
        text(title, ix, PANEL_Y + 96, 42, text());
        text("Backup file: /data/tessel/settings_backup.cfg", ix,
             PANEL_Y + 156, 22, dim());
        rect(ix, PANEL_Y + 224, 1000, 1, theme_color(tessel_theme::divider));
        if (m.sel == 0) {
            text("Writes controls, diagnostic logging and launch profile", ix,
                 PANEL_Y + 286, 22, dim());
            text("settings (RAM, JVM options, colors) to the backup file.", ix,
                 PANEL_Y + 318, 22, dim());
            text("Account data, tokens and the client ID are excluded.", ix,
                 PANEL_Y + 382, 22, text_soft());
            glyph_cross(ix + 15, PANEL_Y + 648, 15, accent_hi());
            text_vc("Cross  Export settings", ix + 42, PANEL_Y + 648, 21,
                    accent_hi());
        } else if (m.sel == 1) {
            text("Reads the backup file and replaces controls, diagnostic", ix,
                 PANEL_Y + 286, 22, dim());
            text("logging and launch profile settings (including colors).", ix,
                 PANEL_Y + 318, 22, dim());
            text("Game folders, worlds, screenshots and account files are kept.", ix,
                 PANEL_Y + 382, 22, text_soft());
            glyph_cross(ix + 15, PANEL_Y + 648, 15, accent_hi());
            text_vc("Cross  Review import", ix + 42, PANEL_Y + 648, 21,
                    accent_hi());
        } else {
            text("Choose Export settings or Import settings on the left.", ix,
                 PANEL_Y + 320, 24, dim());
        }
    }

    void draw_settings_import_confirm(const UiModel &m) {
        int ix = RIGHT_X + 56;
        text("Import and overwrite settings?", ix, PANEL_Y + 96, 42, text());
        panel(ix, PANEL_Y + 150, 1000, 96, 18, theme_color(tessel_theme::error_bg), theme_color(tessel_theme::error_border), 1);
        fill_circle(ix + 30, PANEL_Y + 198, 6, error());
        text_fit("/data/tessel/settings_backup.cfg", ix + 54, PANEL_Y + 210,
                 28, text(), 900);
        text("This replaces controls.cfg, diagnostics.cfg and launch_profiles.cfg.", ix,
             PANEL_Y + 296, 22, dim());
        text("Game folders, worlds, screenshots, mods and account files are not", ix,
             PANEL_Y + 338, 22, dim());
        text("changed. Nothing is written if the backup file is invalid.", ix,
             PANEL_Y + 370, 22, dim());
        const char *hint = m.sel == 0 ? "Cross  Import settings"
                                      : "Cross  Cancel";
        glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
        text_vc(hint, ix + 42, PANEL_Y + 656, 21, accent_hi());
    }

    void draw_disable_overrides_settings(const UiModel &m) {
        int ix = RIGHT_X + 56;
        bool present = m.overrides && m.overrides->runtime_env;
        text("Disable runtime_env.cfg", ix, PANEL_Y + 96, 42, text());
        text("runtime_env.cfg is an optional debugging override for Mesa/RADV", ix,
             PANEL_Y + 156, 22, dim());
        text("environment variables. Tessel never creates it.", ix,
             PANEL_Y + 188, 22, dim());
        rect(ix, PANEL_Y + 224, 1000, 1, theme_color(tessel_theme::divider));
        panel(ix, PANEL_Y + 268, 1000, 112, 18,
              present ? theme_color(tessel_theme::warning_bg)
                      : theme_color(tessel_theme::card_fill),
              present ? theme_color(tessel_theme::warning_border)
                      : theme_color(tessel_theme::card_border), 1);
        fill_circle(ix + 32, PANEL_Y + 324, 6, present ? warning() : muted());
        text(present ? "runtime_env.cfg is present" : "runtime_env.cfg is not present",
             ix + 56, PANEL_Y + 316, 26, present ? warning() : text());
        text(present ? "Disabling takes effect on the next launch."
                     : "Nothing will be renamed while the file is absent.",
             ix + 56, PANEL_Y + 352, 20, dim());
        text("Cross asks for confirmation, then renames:", ix,
             PANEL_Y + 438, 20, dim());
        text("/data/tessel/runtime_env.cfg", ix, PANEL_Y + 478, 24, text());
        text("to /data/tessel/runtime_env.cfg.disabled", ix, PANEL_Y + 514,
             24, accent_hi());
        text("Reversible by renaming it back. jvm_extra.txt is never changed.", ix,
             PANEL_Y + 564, 20, dim());
        glyph_cross(ix + 15, PANEL_Y + 648, 15, accent_hi());
        text_vc("Cross  Disable runtime_env.cfg (asks to confirm)", ix + 42,
                PANEL_Y + 648, 21, accent_hi());
    }

    void draw_override_disable_confirm(const UiModel &m) {
        int ix = RIGHT_X + 56;
        bool present = m.overrides && m.overrides->runtime_env;
        text("Disable runtime_env.cfg?", ix, PANEL_Y + 96, 42, text());
        panel(ix, PANEL_Y + 150, 1000, 120, 18,
              theme_color(tessel_theme::warning_bg),
              theme_color(tessel_theme::warning_border), 1);
        fill_circle(ix + 30, PANEL_Y + 198, 6, warning());
        text_fit("/data/tessel/runtime_env.cfg", ix + 54, PANEL_Y + 210, 26,
                 text(), 900);
        text(present ? "The file will be renamed; contents are kept."
                     : "The file is not present; confirming will report an error.",
             ix + 54, PANEL_Y + 244, 20, dim());
        text("/data/tessel/runtime_env.cfg.disabled", ix, PANEL_Y + 310, 26,
             accent_hi());
        text("Reversible: rename the .disabled file back to runtime_env.cfg.", ix,
             PANEL_Y + 354, 22, dim());
        text("jvm_extra.txt and profile JVM options are not changed.", ix,
             PANEL_Y + 392, 22, dim());
        text("The change applies to the next Minecraft launch.", ix,
             PANEL_Y + 430, 22, dim());
        const char *hint = m.sel == 0 ? "Cross  Disable runtime_env.cfg"
                                      : "Cross  Cancel";
        glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
        text_vc(hint, ix + 42, PANEL_Y + 656, 21, accent_hi());
    }

    void draw_update_check_settings(const UiModel &m) {
        int ix = RIGHT_X + 56;
        text("Check for updates", ix, PANEL_Y + 96, 42, text());
        text("Check GitHub for a newer Tessel release. The check runs in the", ix,
             PANEL_Y + 156, 22, dim());
        text("background and never downloads or installs anything.", ix,
             PANEL_Y + 188, 22, dim());
        rect(ix, PANEL_Y + 224, 1000, 1, theme_color(tessel_theme::divider));

        const UpdateCheckResult *r = m.update_check;
        int phase = m.update_check_phase;
        bool manual = m.update_check_manual;
        bool running = m.update_check_busy || phase == UPDATE_CHECK_RUNNING;
        char head[160], detail[240];
        Color col = text_soft();
        const char *current = (r && r->current_version[0])
                                  ? r->current_version : TESSEL_VERSION;
        const char *url = (r && r->release_url[0]) ? r->release_url : "";
        if (running) {
            snprintf(head, sizeof(head), "Checking for updates...");
            snprintf(detail, sizeof(detail),
                     "Contacting the official GitHub release API over HTTPS.");
            col = accent_hi();
        } else if (phase == UPDATE_CHECK_AVAILABLE && r) {
            const char *latest = r->latest_version[0] ? r->latest_version : "new";
            snprintf(head, sizeof(head), "Update available: Tessel %s", latest);
            if (r->latest_tag[0])
                snprintf(detail, sizeof(detail),
                         "Installed Tessel %s; latest release is %s.", current,
                         r->latest_tag);
            else
                snprintf(detail, sizeof(detail),
                         "Installed Tessel %s; a newer release is available.",
                         current);
            col = warning();
        } else if (phase == UPDATE_CHECK_UP_TO_DATE) {
            snprintf(head, sizeof(head), "Tessel %s is up to date", current);
            if (r && r->latest_tag[0])
                snprintf(detail, sizeof(detail), "Latest GitHub release: %s.",
                         r->latest_tag);
            else
                snprintf(detail, sizeof(detail),
                         "No newer release was found on GitHub.");
            col = success();
        } else if (phase == UPDATE_CHECK_FAILED && manual) {
            snprintf(head, sizeof(head), "Update check failed");
            snprintf(detail, sizeof(detail),
                     "Could not reach GitHub or read its release response.");
            col = error();
        } else if (phase == UPDATE_CHECK_CANCELLED && manual) {
            snprintf(head, sizeof(head), "Update check cancelled");
            snprintf(detail, sizeof(detail), "The check was stopped.");
            col = warning();
        } else {
            snprintf(head, sizeof(head), "Not checked yet");
            snprintf(detail, sizeof(detail),
                     "Press Cross to check GitHub for the latest release.");
            col = text_soft();
        }

        panel(ix, PANEL_Y + 252, 1000, 250, 18, theme_color(tessel_theme::card_fill),
              theme_color(tessel_theme::card_border), 1);
        fill_circle(ix + 32, PANEL_Y + 292, 6, col);
        text("Status", ix + 56, PANEL_Y + 284, 18, dim());
        text_fit(head, ix + 56, PANEL_Y + 324, 26, col, 900);
        text_fit(detail, ix + 56, PANEL_Y + 360, 20, dim(), 900);
        if (url[0] && (phase == UPDATE_CHECK_AVAILABLE ||
                       phase == UPDATE_CHECK_UP_TO_DATE)) {
            text("Release page", ix + 56, PANEL_Y + 402, 17, dim());
            draw_wrapped_text(url, ix + 56, PANEL_Y + 428, 17, text_soft(),
                              888, 3, 20);
        } else {
            text("Installed version", ix + 56, PANEL_Y + 402, 17, dim());
            char installed[96];
            snprintf(installed, sizeof(installed), "Tessel %s", current);
            text(installed, ix + 56, PANEL_Y + 428, 22, text());
        }
        text("The check sends no account data or tokens and uses TLS.", ix,
             PANEL_Y + 542, 21, dim());
        text("Updates are installed manually from the GitHub release page.", ix,
             PANEL_Y + 574, 21, dim());
        char q[96];
        snprintf(q, sizeof(q), "Quiet startup check: %s",
                 m.update_quiet_check ? "On" : "Off");
        text(q, ix, PANEL_Y + 614, 19, dim());
        glyph_cross(ix + 15, PANEL_Y + 664, 15, accent_hi());
        text_vc(running ? "Cross  Check again" : "Cross  Check for updates now",
                ix + 42, PANEL_Y + 664, 21, accent_hi());
    }

    void draw_update_quiet_settings(const UiModel &m) {
        int ix = RIGHT_X + 56;
        bool on = m.update_quiet_check;
        text("Quiet startup check", ix, PANEL_Y + 96, 42, text());
        text("Automatically check GitHub for a newer Tessel release when the", ix,
             PANEL_Y + 156, 22, dim());
        text("launcher starts. Available updates show a notice; failures stay silent.", ix,
             PANEL_Y + 188, 22, dim());
        rect(ix, PANEL_Y + 224, 1000, 1, theme_color(tessel_theme::divider));

        panel(ix, PANEL_Y + 268, 1000, 112, 18,
              on ? theme_color(tessel_theme::success_bg) : theme_color(tessel_theme::card_fill),
              on ? theme_color(tessel_theme::success_border) : theme_color(tessel_theme::card_border), 1);
        fill_circle(ix + 32, PANEL_Y + 324, 6, on ? success() : muted());
        text(on ? "On" : "Off", ix + 56, PANEL_Y + 316, 30,
             on ? success() : text());
        text(on ? "Available updates appear as a notice when the check finishes."
                : "Tessel will not check for updates automatically at startup.",
             ix + 56, PANEL_Y + 352, 20, dim());
        text("Saved setting", ix, PANEL_Y + 438, 18, dim());
        text("/data/tessel/update_check.cfg", ix, PANEL_Y + 478, 26, text());
        text("Changes take effect the next time Tessel starts.", ix,
             PANEL_Y + 542, 21, dim());
        text("Checks only contact the official GitHub release API over HTTPS.", ix,
             PANEL_Y + 574, 21, dim());
        glyph_cross(ix + 15, PANEL_Y + 648, 15, accent_hi());
        text_vc("Cross  Toggle quiet startup check", ix + 42, PANEL_Y + 648,
                21, accent_hi());
    }

    void draw_settings(const UiModel &m) {
        if (m.sel == 2) {
            draw_diagnostics_settings(m);
            return;
        }
        if (m.sel == 3) {
            draw_bug_report_settings(m);
            return;
        }
        if (m.sel == 4) {
            draw_fabric_settings(m);
            return;
        }
        if (m.sel == 5) {
            draw_crash_settings(m);
            return;
        }
        if (m.sel == 6) {
            draw_settings_backup_summary(m);
            return;
        }
        if (m.sel == 7) {
            draw_whats_new_settings(m);
            return;
        }
        if (m.sel == 8) {
            draw_update_check_settings(m);
            return;
        }
        if (m.sel == 9) {
            draw_update_quiet_settings(m);
            return;
        }
        if (m.sel == 10) {
            draw_disable_overrides_settings(m);
            return;
        }
        int ix = RIGHT_X + 56;
        text("Network test", ix, PANEL_Y + 96, 42, text());
        text("Fetch Mojang's version manifest to check that this console can", ix,
             PANEL_Y + 156, 22, dim());
        text("reach the Minecraft services.", ix, PANEL_Y + 188, 22, dim());

        panel(ix, PANEL_Y + 230, 1000, 108, 18, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border), 1);
        fill_circle(ix + 32, PANEL_Y + 284, 6, accent_hi());
        text("piston-meta.mojang.com", ix + 56, PANEL_Y + 276, 26, text());
        text("/mc/game/version_manifest_v2.json", ix + 56, PANEL_Y + 310, 20, dim());

        const char *st = m.status ? m.status : "";
        bool tested = (strstr(st, "Network") != NULL);
        text("Last result", ix, PANEL_Y + 398, 22, text());
        if (tested) {
            Color sc = result_color(st);
            fill_circle(ix + 7, PANEL_Y + 430, 5, sc);
            text_fit(st, ix + 26, PANEL_Y + 438, 22, text_soft(), 974);
        } else {
            text("No network test has been run yet.", ix, PANEL_Y + 438, 22, dim());
        }

        rect(ix, PANEL_Y + 484, 1000, 1, theme_color(tessel_theme::divider));
        int c1 = ix, c2 = ix + 360, c3 = ix + 720;
        const LaunchProfile *ap = profiles_active(m.profiles);
        text("Target version", c1, PANEL_Y + 532, 18, dim());
        text_fit(ap ? ap->version : MC_VERSION_ID, c1, PANEL_Y + 576, 28, text(), 300);
        text("Data folder", c2, PANEL_Y + 532, 18, dim());
        text("/data/tessel", c2, PANEL_Y + 576, 28, text());
        text("Offline play", c3, PANEL_Y + 532, 18, dim());
        text("Local profile", c3, PANEL_Y + 576, 28, text());

        if (m.sel == 0) {
            glyph_cross(ix + 15, PANEL_Y + 660, 15, accent_hi());
            text_vc("Cross  Run network test", ix + 42, PANEL_Y + 660, 21, accent_hi());
        }
    }

    void draw_profiles(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const ProfileStore *ps = m.profiles;
        int pc = ps ? ps->count : 0;
        if (pc < 0) pc = 0;
        if (pc > MAX_LAUNCH_PROFILES) pc = MAX_LAUNCH_PROFILES;
        int active = ps ? ps->active : -1;
        if (active < 0 || active >= pc) active = 0;

        if (ps && m.sel >= 0 && m.sel < pc) {
            const LaunchProfile &p = ps->items[m.sel];
            bool is_active = (m.sel == active);
            char head[96];
            snprintf(head, sizeof(head), "%s", p.name);
            draw_profile_color_dot(ix + 16, PANEL_Y + 82, 14, p.color, false);
            text_fit(head, ix + 42, PANEL_Y + 96, 42, text(), 958);
            if (is_active) {
                fill_circle(ix + 8, PANEL_Y + 140, 6, success());
                text("Active profile", ix + 26, PANEL_Y + 148, 21, success());
            } else {
                fill_circle(ix + 8, PANEL_Y + 140, 6, muted());
                text("Inactive profile", ix + 26, PANEL_Y + 148, 21, dim());
            }
            rect(ix, PANEL_Y + 190, 1000, 1, theme_color(tessel_theme::divider));

            char gd[256];
            if (!profiles_game_dir(&p, gd, sizeof(gd))) snprintf(gd, sizeof(gd), "/data/tessel/game");
            text("Minecraft version", ix, PANEL_Y + 238, 18, dim());
            text_fit(p.version, ix, PANEL_Y + 284, 30, text(), 300);
            int c2 = ix + 360;
            text("Game folder", c2, PANEL_Y + 238, 18, dim());
            text_fit(gd, c2, PANEL_Y + 284, 24, text(), 640);
            {
                char warn[192];
                if (mc_version_experimental_warning(p.version, warn,
                                                    sizeof(warn)))
                    text_fit(warn, ix, PANEL_Y + 322, 16, warning(), 1000);
            }

            rect(ix, PANEL_Y + 332, 1000, 1, theme_color(tessel_theme::divider));
            if (profiles_is_fabric(&p)) {
                char fline[200], mods[320];
                snprintf(fline, sizeof(fline),
                         "Fabric Loader %s - put user mods (.jar) in:",
                         p.fabric_loader);
                text_fit(fline, ix, PANEL_Y + 374, 21, dim(), 1000);
                snprintf(mods, sizeof(mods), "%s/mods", gd);
                text_fit(mods, ix, PANEL_Y + 406, 21, text_soft(), 1000);
                text("Saves, options.txt and logs stay in this profile folder.", ix,
                     PANEL_Y + 438, 19, dim());
            } else {
                text("Saves, options.txt and logs for this profile stay in its", ix,
                     PANEL_Y + 374, 21, dim());
                text("own game folder, separate from other versions.", ix,
                     PANEL_Y + 406, 21, dim());
            }

            char when[64], stats[160];
            profiles_format_last_played(p.last_played, when, sizeof(when));
            snprintf(stats, sizeof(stats), "Last played: %s  -  %u play%s",
                     when, p.play_count, p.play_count == 1 ? "" : "s");
            text_fit(stats, ix, PANEL_Y + 590, 20, dim(), 1000);
            {
                char warn[192];
                if (mc_version_experimental_warning(p.version, warn,
                                                    sizeof(warn)))
                    text_fit(warn, ix, PANEL_Y + 622, 17, warning(), 1000);
            }

            if (is_active) {
                panel(ix, PANEL_Y + 456, 1000, 92, 18, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border), 1);
                fill_circle(ix + 30, PANEL_Y + 502, 5, success());
                text_fit("Play launches this profile.",
                         ix + 52, PANEL_Y + 511, 21, text_soft(), 920);
            } else {
                panel(ix, PANEL_Y + 456, 1000, 92, 18, theme_color(tessel_theme::card_wait_fill), accent(), 2);
                fill_circle(ix + 30, PANEL_Y + 502, 5, accent_hi());
                text("Press Cross to open this profile's options.", ix + 52,
                     PANEL_Y + 511, 21, text_soft());
                glyph_cross(ix + 15, PANEL_Y + 624, 15, accent_hi());
                text_vc("Cross  Open profile options", ix + 42, PANEL_Y + 624, 21,
                        accent_hi());
            }
        } else {
            text("Launch profiles", ix, PANEL_Y + 96, 42, text());
            const LaunchProfile *ap = profiles_active(ps);
            if (ap) {
                char line[160];
                snprintf(line, sizeof(line), "%s  -  Minecraft %s", ap->name, ap->version);
                panel(ix, PANEL_Y + 156, 1000, 108, 18, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border), 1);
                fill_circle(ix + 32, PANEL_Y + 210, 6, success());
                text("Active profile", ix + 56, PANEL_Y + 202, 18, dim());
                text_fit(line, ix + 56, PANEL_Y + 238, 26, text(), 900);
                char warn[192];
                if (mc_version_experimental_warning(ap->version, warn,
                                                    sizeof(warn)))
                    text_fit(warn, ix, PANEL_Y + 294, 19, warning(), 1000);
            }
            text("Choose a profile on the left and press Cross to open its options.", ix,
                 PANEL_Y + 328, 22, dim());
            text("Play launches the active profile's version.", ix,
                 PANEL_Y + 360, 22, dim());
            text("A profile is added automatically for each version installed from", ix,
                 PANEL_Y + 424, 20, dim());
            text("the Versions page. New profiles start with a fresh game folder.", ix,
                 PANEL_Y + 456, 20, dim());
            text("Profiles are saved in /data/tessel/launch_profiles.cfg.", ix,
                 PANEL_Y + 528, 20, dim());
        }
    }

    void draw_profile_detail(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const ProfileStore *ps = m.profiles;
        if (!ps || m.profile_index < 0 || m.profile_index >= ps->count) {
            text("Profile unavailable", ix, PANEL_Y + 96, 42, text());
            return;
        }
        const LaunchProfile &p = ps->items[m.profile_index];
        bool is_active = (m.profile_index == ps->active);
        draw_profile_color_dot(ix + 16, PANEL_Y + 82, 14, p.color, false);
        text_fit(p.name, ix + 42, PANEL_Y + 96, 42, text(), 958);
        if (is_active) {
            fill_circle(ix + 8, PANEL_Y + 140, 6, success());
            text("Active profile", ix + 26, PANEL_Y + 148, 21, success());
        } else {
            fill_circle(ix + 8, PANEL_Y + 140, 6, muted());
            text("Inactive profile", ix + 26, PANEL_Y + 148, 21, dim());
        }
        rect(ix, PANEL_Y + 176, 1000, 1, theme_color(tessel_theme::divider));

        char gd[256];
        if (!profiles_game_dir(&p, gd, sizeof(gd))) snprintf(gd, sizeof(gd), "/data/tessel/game");
        text("Minecraft version", ix, PANEL_Y + 214, 18, dim());
        text_fit(p.version, ix, PANEL_Y + 252, 28, text(), 300);
        int c2 = ix + 360;
        text("Loader", c2, PANEL_Y + 214, 18, dim());
        char ldr[128];
        if (profiles_is_fabric(&p))
            snprintf(ldr, sizeof(ldr), "Fabric %s", p.fabric_loader);
        else
            snprintf(ldr, sizeof(ldr), "Vanilla");
        text_fit(ldr, c2, PANEL_Y + 252, 28, text(), 640);
        text("Game folder", ix, PANEL_Y + 294, 18, dim());
        text_fit(gd, ix, PANEL_Y + 330, 22, text(), 1000);

        if (profiles_is_fabric(&p)) {
            char mods[320];
            snprintf(mods, sizeof(mods), "%s/mods", gd);
            text("Mods folder", ix, PANEL_Y + 368, 18, dim());
            text_fit(mods, ix, PANEL_Y + 402, 20, text_soft(), 1000);
        } else {
            text("Saves, options.txt, screenshots and logs stay in this folder.", ix,
                 PANEL_Y + 382, 20, dim());
        }
        rect(ix, PANEL_Y + 426, 1000, 1, theme_color(tessel_theme::divider));

        text("Memory (RAM)", ix, PANEL_Y + 464, 18, dim());
        char ramtxt[64];
        snprintf(ramtxt, sizeof(ramtxt), "%d MB%s", p.ram_mb,
                 p.ram_mb == PROFILE_RAM_DEFAULT ? " (default)" : "");
        text(ramtxt, ix, PANEL_Y + 502, 28, accent_hi());
        int warn_y = PANEL_Y + 530;
        if (p.ram_mb > 1024) {
            text_fit("More memory can cause crashes on PS4. 768 or 1024 MB works best.",
                     ix, warn_y, 18, warning(), 1000);
            warn_y += 20;
        }
        int perf = profiles_valid_performance((int)p.performance)
                       ? (int)p.performance : PROFILE_PERF_BALANCED;
        if (perf == PROFILE_PERF_FAR)
            text_fit("Far can crash on PS4, especially on Vulkan versions.",
                     ix, warn_y, 18, warning(), 1000);
        int c3 = ix + 320;
        text("Extra JVM options", c3, PANEL_Y + 464, 18, dim());
        text_fit(p.jvm_args[0] ? p.jvm_args : "None", c3, PANEL_Y + 502, 24,
                 text(), 300);
        int c4 = ix + 640;
        text("Performance", c4, PANEL_Y + 464, 18, dim());
        text_fit(profiles_performance_label(perf), c4, PANEL_Y + 502, 24,
                 perf == PROFILE_PERF_FAR ? warning() : text(), 360);

        char when[64], playtxt[64];
        profiles_format_last_played(p.last_played, when, sizeof(when));
        snprintf(playtxt, sizeof(playtxt), "%u play%s", p.play_count,
                 p.play_count == 1 ? "" : "s");
        text("Last played", ix, PANEL_Y + 566, 18, dim());
        text(when, ix, PANEL_Y + 602, 24, accent_hi());
        text("Play count", c3, PANEL_Y + 566, 18, dim());
        text(playtxt, c3, PANEL_Y + 602, 24, text());
        if (profile_online_skins_available(&p)) {
            int enabled = profiles_valid_online_skins((int)p.online_skins)
                              ? (int)p.online_skins : 0;
            text("Online skins (needs internet)", c4, PANEL_Y + 566, 17,
                 dim());
            text_fit(enabled ? "On" : "Off (default)", c4, PANEL_Y + 602, 24,
                     enabled ? accent_hi() : text(), 360);
        }
        const char *hint = "Cross  Select option";
        int item = profile_detail_row_item(m.sel, &p);
        if (profile_native_controller_available(&p) && item == 16) {
            text_fit("Native controller needs a controller mod (for example Legacy4J).",
                     ix, PANEL_Y + 690, 18, warning(), 1000);
            text_fit("Without one, the PS4 pad will not work in game. Touchpad still opens the keyboard.",
                     ix, PANEL_Y + 712, 18, warning(), 1000);
        }
        if (profile_online_skins_available(&p) && item == 15) {
            text_fit("Offline LAN guests must join from the LAN world entry, not Add Server.",
                     ix, PANEL_Y + 690, 18, warning(), 1000);
            text_fit("Online skins keeps vanilla session checks; direct joins need a signed-in PC account.",
                     ix, PANEL_Y + 712, 18, warning(), 1000);
        }
        if (item == 0) hint = is_active ? "Already active - Cross still selects"
                                        : "Cross  Make this the active profile";
        else if (item == 1) hint = "Cross  Cycle RAM (512-1536 MB)";
        else if (item == 2) hint = "Cross  Edit extra JVM options (IME)";
        else if (item == 3) hint = "Cross  Rename profile (IME)";
        else if (item == 4) hint = "Cross  Delete profile (asks to confirm)";
        else if (item == 5) hint = "Cross  Open world manager";
        else if (item == 6) hint = "Cross  Open screenshots";
        else if (item == 7) hint = "Cross  Install Fabric API (asks to confirm)";
        else if (item == 8) hint = "Cross  Open resource packs";
        else if (item == 9) hint = "Cross  Cycle profile color";
        else if (item == 10) hint = "Cross  Open Modrinth browser";
        else if (item == 11) hint = "Cross  Install Sodium + Iris (asks to confirm)";
        else if (item == 12) hint = "Cross  Cycle resolution (1080p/720p)";
        else if (item == 13 && profile_graphics_backend_available(&p))
            hint = "Cross  Cycle graphics backend (Vulkan/OpenGL)";
        else if (item == 14) hint = "Cross  Cycle performance (Low/Balanced/Far/Keep)";
        else if (item == 15)
            hint = "Cross  Toggle online skins (checks Mojang, needs internet)";
        else if (item == 16)
            hint = "Cross  Toggle native controller (experimental; requires a controller mod)";
        else if (item == 17) hint = "Cross  Back to profiles";
        glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
        text_vc(hint, ix + 42, PANEL_Y + 656, 21, accent_hi());
    }

    void draw_profile_fabric_api(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const ProfileStore *ps = m.profiles;
        if (!ps || m.profile_index < 0 || m.profile_index >= ps->count) {
            text("Profile unavailable", ix, PANEL_Y + 96, 42, text());
            return;
        }
        const LaunchProfile &p = ps->items[m.profile_index];
        char gd[256], mods[320];
        if (!profiles_game_dir(&p, gd, sizeof(gd)))
            snprintf(gd, sizeof(gd), "/data/tessel/game");
        snprintf(mods, sizeof(mods), "%s/mods", gd);
        text("Install Fabric API?", ix, PANEL_Y + 96, 42, text());
        panel(ix, PANEL_Y + 150, 1000, 96, 18, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border), 1);
        fill_circle(ix + 30, PANEL_Y + 198, 6, accent_hi());
        text_fit(p.name, ix + 54, PANEL_Y + 210, 30, text(), 900);
        if (!profiles_is_fabric(&p)) {
            text("Fabric API requires a Fabric profile.", ix, PANEL_Y + 296, 24, error());
        } else {
            text("Downloads the official Fabric API jar from maven.fabricmc.net,",
                 ix, PANEL_Y + 296, 24, dim());
            text("verifies SHA-1, and saves it into this profile's mods folder:",
                 ix, PANEL_Y + 338, 22, dim());
            text_fit(mods, ix, PANEL_Y + 384, 22, text_soft(), 1000);
            text("No other mods are downloaded; existing user jars are never deleted.",
                 ix, PANEL_Y + 446, 20, dim());
        }
        const FabricApiStatus *as = m.fabric_api;
        if (as && as->phase != FAB_API_IDLE) {
            text("Status", ix, PANEL_Y + 500, 18, dim());
            text_fit(as->message, ix, PANEL_Y + 534, 21,
                     result_color(as->message), 1000);
        }
        bool api_busy = as && (as->phase == FAB_API_METADATA ||
                               as->phase == FAB_API_CHECKSUM ||
                               as->phase == FAB_API_DOWNLOAD ||
                               as->phase == FAB_API_INSTALLING);
        bool api_cancellable = api_busy &&
            fabric_api_phase_cancellable(as->phase);
        const char *hint = m.sel == 0
                               ? (api_busy ? "Cross  Fabric API install in progress"
                                           : "Cross  Install Fabric API")
                               : (api_busy && api_cancellable ? "Cross  Cancel"
                                 : (api_busy ? "Cross  Back" : "Cross  Cancel"));
        glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
        text_vc(hint, ix + 42, PANEL_Y + 656, 21, accent_hi());
    }

    static const LaunchProfile *sodium_iris_profile(const UiModel &m) {
        if (!m.profiles || m.profile_index < 0 ||
            m.profile_index >= m.profiles->count)
            return NULL;
        return &m.profiles->items[m.profile_index];
    }

    static bool sodium_iris_page_supported(const UiModel &m) {
        const LaunchProfile *p = sodium_iris_profile(m);
        if (!p) return false;
        return sodium_iris_support(p->version, profiles_is_fabric(p), NULL,
                                   0) == SODIUM_IRIS_SUPPORTED;
    }

    static bool sodium_iris_page_offer_ram(const UiModel &m) {
        const LaunchProfile *p = sodium_iris_profile(m);
        return sodium_iris_page_supported(m) && p &&
               sodium_iris_should_offer_ram_raise(p->ram_mb);
    }

    void draw_sodium_iris_left(const UiModel &m) {
        if (sodium_iris_page_supported(m)) {
            bool finalizing = m.modrinth_busy && m.modrinth &&
                !modrinth_phase_cancellable(m.modrinth->phase);
            const char *cancel_lbl = finalizing ? "Back" : "Cancel";
            if (sodium_iris_page_offer_ram(m)) {
                char raise_lbl[80];
                snprintf(raise_lbl, sizeof(raise_lbl),
                         "Raise RAM to %d MB + install",
                         SODIUM_IRIS_RAM_MINIMUM);
                draw_menu_row(LEFT_X, 292, LEFT_W, 76, raise_lbl,
                              LUCIDE_SPARKLES, m.sel == 0);
                draw_menu_row(LEFT_X, 292 + 86, LEFT_W, 76,
                              "Install without changing RAM", LUCIDE_SPARKLES,
                              m.sel == 1);
                draw_menu_row(LEFT_X, 292 + 172, LEFT_W, 76, cancel_lbl,
                              LUCIDE_ARROW_LEFT, m.sel == 2);
            } else {
                draw_menu_row(LEFT_X, 292, LEFT_W, 76, "Install Sodium + Iris",
                              LUCIDE_SPARKLES, m.sel == 0);
                draw_menu_row(LEFT_X, 292 + 86, LEFT_W, 76, cancel_lbl,
                              LUCIDE_ARROW_LEFT, m.sel == 1);
            }
        } else {
            draw_menu_row(LEFT_X, 292, LEFT_W, 76, "Back", LUCIDE_ARROW_LEFT,
                          m.sel == 0);
        }
    }

    void draw_profile_sodium_iris(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const LaunchProfile *p = sodium_iris_profile(m);
        if (!p) {
            text("Profile unavailable", ix, PANEL_Y + 96, 42, text());
            return;
        }
        char reason[220] = "";
        SodiumIrisSupport st = sodium_iris_support(
            p->version, profiles_is_fabric(p), reason, sizeof(reason));
        char gd[256], mods[320], shader[320];
        if (!profiles_game_dir(p, gd, sizeof(gd)))
            snprintf(gd, sizeof(gd), "/data/tessel/game");
        snprintf(mods, sizeof(mods), "%s/mods", gd);
        snprintf(shader, sizeof(shader), "%s/shaderpacks", gd);
        if (st != SODIUM_IRIS_SUPPORTED) {
            text("Sodium + Iris not supported", ix, PANEL_Y + 96, 42, text());
            panel(ix, PANEL_Y + 150, 1000, 92, 18, theme_color(tessel_theme::card_fill),
                  theme_color(tessel_theme::card_border), 1);
            fill_circle(ix + 30, PANEL_Y + 196, 6, error());
            text_fit(p->name, ix + 54, PANEL_Y + 188, 28, text(), 900);
            char pline[180];
            snprintf(pline, sizeof(pline), "Minecraft %s  -  %s", p->version,
                     profiles_is_fabric(p) ? "Fabric" : "Vanilla / non-Fabric");
            text_fit(pline, ix + 54, PANEL_Y + 218, 18, dim(), 900);

            panel(ix, PANEL_Y + 262, 1000, 168, 18, theme_color(tessel_theme::error_bg),
                  theme_color(tessel_theme::error_border), 1);
            fill_circle(ix + 30, PANEL_Y + 300, 6, error());
            text("Not available for this profile", ix + 54, PANEL_Y + 292, 24,
                 error());
            draw_wrapped_text(reason, ix + 28, PANEL_Y + 334, 21, text_soft(),
                              944, 2, 26);
            text("One-tap installs cover the audited OpenGL-family versions",
                 ix, PANEL_Y + 456, 20, dim());
            text("1.16.5, 1.18.2, 1.19.4, 1.20.1, 1.20.4-1.20.6, 1.21-1.21.4,",
                 ix, PANEL_Y + 486, 20, dim());
            text("1.21.6-1.21.11 and 26.1-26.1.2 on Fabric, plus 26.4.1 with",
                 ix, PANEL_Y + 516, 20, dim());
            text("the Experimental OpenGL backend. 26.2, 26.3 and other 26.4.x",
                 ix, PANEL_Y + 546, 20, dim());
            text("stay Vulkan-only; 1.21.5 has no pinned Sodium release.", ix,
                 PANEL_Y + 576, 20, dim());
            text("No files were downloaded and no profile settings were changed.",
                 ix, PANEL_Y + 608, 19, dim());
            glyph_circle(ix + 15, PANEL_Y + 656, 15, error());
            text_vc("Circle  Back to profile", ix + 42, PANEL_Y + 656, 21,
                    accent_hi());
            return;
        }

        const SodiumIrisPinned *pin = sodium_iris_pin(p->version);
        if (!pin) {
            text("Pinned versions unavailable", ix, PANEL_Y + 96, 42, text());
            return;
        }
        text("Install Sodium + Iris?", ix, PANEL_Y + 96, 42, text());
        panel(ix, PANEL_Y + 142, 1000, 70, 18, theme_color(tessel_theme::card_fill),
              theme_color(tessel_theme::card_border), 1);
        fill_circle(ix + 30, PANEL_Y + 177, 6, accent_hi());
        text_fit(p->name, ix + 54, PANEL_Y + 168, 26, text(), 880);
        char pline[200];
        snprintf(pline, sizeof(pline), "Minecraft %s  -  Fabric Loader %s",
                 p->version,
                 p->fabric_loader[0] ? p->fabric_loader : "not set");
        text_fit(pline, ix + 54, PANEL_Y + 196, 17, dim(), 900);

        panel(ix, PANEL_Y + 222, 1000, 124, 18, theme_color(tessel_theme::card_fill),
              theme_color(tessel_theme::card_border), 1);
        text("Pinned Modrinth versions (exact IDs, SHA-512 verified before install)",
             ix + 24, PANEL_Y + 246, 17, dim());
        char line[240];
        snprintf(line, sizeof(line), "Fabric API   %s   (%s)",
                 pin->fabric_api_display, pin->fabric_api_version_id);
        text_fit(line, ix + 24, PANEL_Y + 272, 20, text_soft(), 952);
        snprintf(line, sizeof(line), "Sodium       %s   (%s)",
                 pin->sodium_display, pin->sodium_version_id);
        text_fit(line, ix + 24, PANEL_Y + 298, 20, text_soft(), 952);
        snprintf(line, sizeof(line), "Iris         %s   (%s)",
                 pin->iris_display, pin->iris_version_id);
        text_fit(line, ix + 24, PANEL_Y + 324, 20, text_soft(), 952);

        panel(ix, PANEL_Y + 356, 1000, 80, 18, theme_color(tessel_theme::card_fill),
              theme_color(tessel_theme::card_border), 1);
        text("Mods folder", ix + 24, PANEL_Y + 378, 16, dim());
        text_fit(mods, ix + 210, PANEL_Y + 376, 19, text_soft(), 760);
        text("Shaderpacks folder", ix + 24, PANEL_Y + 410, 16, dim());
        text_fit(shader, ix + 210, PANEL_Y + 408, 19, text_soft(), 760);

        bool switch_opengl =
            sodium_iris_requires_opengl_backend(p->version) &&
            p->graphics_backend != PROFILE_GRAPHICS_OPENGL;
        int warn_y = PANEL_Y + (switch_opengl ? 438 : 446);
        int warn_h = switch_opengl ? 160 : 146;
        panel(ix, warn_y, 1000, warn_h, 18, theme_color(tessel_theme::warning_bg),
              theme_color(tessel_theme::warning_border), 1);
        int line_y = warn_y + 22;
        if (switch_opengl) {
            text_fit("Backend: confirm switches this profile to OpenGL (Experimental).",
                     ix + 24, line_y, 19, warning(), 952);
            line_y += 24;
        }
        text_fit("Performance: expect lower FPS and a long first shader compile.",
                 ix + 24, line_y, 19, warning(), 952);
        line_y += 24;
        text_fit("Use lightweight shader packs and render distance 4-6.",
                 ix + 24, line_y, 19, text_soft(), 952);
        line_y += 24;
        char ramline[220];
        snprintf(ramline, sizeof(ramline),
                 "Memory: suggested %d MB (current %d MB). 512/768 too low; 1280+ risks OOM.",
                 SODIUM_IRIS_RAM_RECOMMENDED, p->ram_mb);
        text_fit(ramline, ix + 24, line_y, 19,
                 sodium_iris_ram_advice(p->ram_mb) == SODIUM_IRIS_RAM_OK
                     ? text_soft() : warning(), 952);
        line_y += 24;
        text_fit("Shaderpacks are not downloaded; add .zip packs to the shaderpacks folder.",
                 ix + 24, line_y, 18, text_soft(), 952);
        line_y += 24;
        text_fit("Existing Sodium/Iris/Fabric API jars are never overwritten.",
                 ix + 24, line_y, 18, dim(), 952);

        const ModrinthSnapshot *sn = m.modrinth;
        const char *msg = "Ready to install pinned mods (second Cross confirms).";
        char statusline[280];
        if (m.modrinth_busy) {
            if (sn && sn->sodium_iris && sn->message[0])
                msg = sn->message;
            else if (!sn || !sn->sodium_iris)
                msg = "Another Modrinth operation is in progress - Circle cancels";
            else
                msg = "Installing pinned mods...";
        } else if (sn && sn->sodium_iris && sn->message[0]) {
            msg = sn->message;
        }
        snprintf(statusline, sizeof(statusline), "%s", msg);
        panel(ix, PANEL_Y + 602, 1000, 38, 14, theme_color(tessel_theme::card_fill),
              theme_color(tessel_theme::card_border), 1);
        fill_circle(ix + 24, PANEL_Y + 621, 5, m.modrinth_busy ? accent_hi()
                                                               : result_color(statusline));
        text_fit(statusline, ix + 44, PANEL_Y + 617, 18,
                 m.modrinth_busy ? accent_hi() : result_color(statusline), 936);
        if (m.modrinth_busy && sn && sn->files_total > 0)
            progress_bar(ix + 44, PANEL_Y + 633, 920, 5, sn->files_done,
                         sn->files_total, theme_color(tessel_theme::progress_fill),
                         theme_color(tessel_theme::progress_track));

        char hintbuf[180];
        const char *hint = "Cross  Select option";
        bool offer_ram = sodium_iris_should_offer_ram_raise(p->ram_mb);
        bool modrinth_can_cancel = m.modrinth_busy && sn &&
            modrinth_phase_cancellable(sn->phase);
        if (m.modrinth_busy)
            hint = modrinth_can_cancel
                       ? "Circle  Cancel installation"
                       : "Installing verified files - please wait";
        else if (offer_ram && m.sel == 0) {
            snprintf(hintbuf, sizeof(hintbuf),
                     "Cross  Raise RAM to %d MB and install",
                     SODIUM_IRIS_RAM_MINIMUM);
            hint = hintbuf;
        } else if (offer_ram && m.sel == 1)
            hint = "Cross  Install mods without changing RAM";
        else if (!offer_ram && m.sel == 0)
            hint = "Cross  Confirm install of Fabric API + Sodium + Iris";
        else
            hint = "Cross  Cancel";
        glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
        text_vc(hint, ix + 42, PANEL_Y + 656, 20, accent_hi());
    }

    void draw_profile_delete(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const ProfileStore *ps = m.profiles;
        if (!ps || m.profile_index < 0 || m.profile_index >= ps->count) {
            text("Profile unavailable", ix, PANEL_Y + 96, 42, text());
            return;
        }
        const LaunchProfile &p = ps->items[m.profile_index];
        text("Delete profile?", ix, PANEL_Y + 96, 42, text());
        panel(ix, PANEL_Y + 150, 1000, 96, 18, theme_color(tessel_theme::error_bg), theme_color(tessel_theme::error_border), 1);
        fill_circle(ix + 30, PANEL_Y + 198, 6, error());
        text_fit(p.name, ix + 54, PANEL_Y + 210, 30, text(), 900);
        text("This removes the profile from launch_profiles.cfg.", ix,
             PANEL_Y + 296, 24, dim());
        text("Saves, worlds, mods and screenshots stay on disk in:", ix,
             PANEL_Y + 338, 22, dim());
        char gd[256];
        if (!profiles_game_dir(&p, gd, sizeof(gd))) snprintf(gd, sizeof(gd), "/data/tessel/game");
        text_fit(gd, ix, PANEL_Y + 384, 22, text_soft(), 1000);
        text("A deleted installed-version profile will not be auto-added again.", ix,
             PANEL_Y + 446, 20, dim());
        const char *hint = m.sel == 0 ? "Cross  Delete profile (game folder kept)"
                                      : "Cross  Cancel";
        glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
        text_vc(hint, ix + 42, PANEL_Y + 656, 21, accent_hi());
    }

    void draw_resource_packs(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const ResourcePackList *rl = m.resource_packs;
        int pc = rl ? rl->count : 0;
        if (pc < 0) pc = 0;
        if (pc > MAX_RESOURCE_PACKS) pc = MAX_RESOURCE_PACKS;

        char gd[256];
        const LaunchProfile *p = m.profiles && m.profile_index >= 0 &&
                                 m.profile_index < m.profiles->count
                                     ? &m.profiles->items[m.profile_index] : NULL;
        if (!p || !profiles_game_dir(p, gd, sizeof(gd)))
            snprintf(gd, sizeof(gd), "/data/tessel/game");
        char dir[360];
        snprintf(dir, sizeof(dir), "%s/resourcepacks", gd);

        if (pc == 0) {
            text("Resource packs", ix, PANEL_Y + 96, 42, text());
            text("No local resource packs found for this profile.", ix,
                 PANEL_Y + 176, 26, text());
            text("Place pack folders (with pack.mcmeta) or .zip files here:", ix,
                 PANEL_Y + 236, 21, dim());
            panel(ix, PANEL_Y + 274, 1000, 72, 16, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border), 1);
            text_fit(dir, ix + 26, PANEL_Y + 318, 22, text_soft(), 948);
            text("Tessel does not download or bundle resource packs.", ix,
                 PANEL_Y + 394, 20, dim());
            glyph_circle(ix + 15, PANEL_Y + 464, 15, error());
            text_vc("Circle  Back to profile", ix + 42, PANEL_Y + 464, 21,
                    accent_hi());
            return;
        }
        if (m.sel < 0 || m.sel >= pc) {
            text("Resource packs", ix, PANEL_Y + 96, 42, text());
            char line[160];
            int enabled = 0;
            for (int i = 0; i < pc; i++)
                if (rl->items[i].enabled) enabled++;
            snprintf(line, sizeof(line), "%d resource pack%s (%d enabled).", pc,
                     pc == 1 ? "" : "s", enabled);
            text(line, ix, PANEL_Y + 176, 26, text());
            text("Choose a pack on the left and press Cross to enable or disable it.",
                 ix, PANEL_Y + 240, 21, dim());
            panel(ix, PANEL_Y + 286, 1000, 72, 16, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border), 1);
            text_fit(dir, ix + 26, PANEL_Y + 330, 22, text_soft(), 948);
            text("Changes are saved to this profile's options.txt.", ix,
                 PANEL_Y + 406, 20, dim());
            glyph_cross(ix + 15, PANEL_Y + 476, 15, accent_hi());
            text_vc("Cross  Back to profile", ix + 42, PANEL_Y + 476, 21,
                    accent_hi());
            return;
        }
        const ResourcePackEntry &e = rl->items[m.sel];
        text_fit(e.name, ix, PANEL_Y + 96, 42, text(), 1000);
        if (e.enabled) {
            fill_circle(ix + 8, PANEL_Y + 140, 6, success());
            text("Enabled", ix + 26, PANEL_Y + 148, 21, success());
        } else {
            fill_circle(ix + 8, PANEL_Y + 140, 6, muted());
            text("Disabled", ix + 26, PANEL_Y + 148, 21, dim());
        }
        rect(ix, PANEL_Y + 190, 1000, 1, theme_color(tessel_theme::divider));

        text("Type", ix, PANEL_Y + 238, 18, dim());
        text(e.is_zip ? "ZIP archive" : "Folder", ix, PANEL_Y + 284, 30, text());
        int c2 = ix + 360;
        text("Pack id", c2, PANEL_Y + 238, 18, dim());
        char idbuf[RESOURCE_PACK_NAME_MAX + 16];
        snprintf(idbuf, sizeof(idbuf), "file/%s", e.name);
        text_fit(idbuf, c2, PANEL_Y + 284, 24, text(), 660);

        text("Packs folder", ix, PANEL_Y + 342, 18, dim());
        text_fit(dir, ix, PANEL_Y + 378, 21, text_soft(), 1000);

        panel(ix, PANEL_Y + 424, 1000, 96, 18, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border), 1);
        fill_circle(ix + 30, PANEL_Y + 470, 5, accent_hi());
        text_fit("Changes are saved in options.txt for this profile.",
                 ix + 52, PANEL_Y + 462, 20, text_soft(), 920);
        text_fit("The previous file is kept as options.txt.bak before each change.",
                 ix + 52, PANEL_Y + 498, 19, dim(), 920);

        text("Changes take effect the next time Minecraft launches.", ix,
             PANEL_Y + 560, 20, dim());
        glyph_cross(ix + 15, PANEL_Y + 636, 15, accent_hi());
        text_vc(e.enabled ? "Cross  Disable selected pack"
                          : "Cross  Enable selected pack",
                ix + 42, PANEL_Y + 636, 21, accent_hi());
    }

    void draw_world_progress_box(const UiModel &m, int x, int y, int w, int h) {
        if (!m.world_job) return;
        const WorldJobStatus *ws = m.world_job;
        const char *title = "Working...";
        if (ws->stage == WORLD_STAGE_SAFETY_BACKUP)
            title = "Creating safety backup";
        else if (ws->op == WORLD_OP_SCAN_WORLDS) title = "Scanning worlds";
        else if (ws->op == WORLD_OP_SCAN_BACKUPS) title = "Loading backups";
        else if (ws->op == WORLD_OP_BACKUP) title = "Backing up world";
        else if (ws->op == WORLD_OP_RESTORE && ws->stage == WORLD_STAGE_VERIFY)
            title = "Verifying backup";
        else if (ws->op == WORLD_OP_RESTORE && ws->stage == WORLD_STAGE_COPY)
            title = "Restoring legacy backup";
        else if (ws->op == WORLD_OP_RESTORE) title = "Restoring backup";
        else if (ws->op == WORLD_OP_DELETE) title = "Deleting world";
        Color sc = accent_hi();
        if (ws->phase == WORLD_JOB_ERROR) sc = error();
        else if (ws->phase == WORLD_JOB_DONE) sc = success();
        Color line = (ws->phase == WORLD_JOB_ERROR) ? theme_color(tessel_theme::error_border) :
                     (ws->phase == WORLD_JOB_DONE) ? theme_color(tessel_theme::success_border) : theme_color(tessel_theme::card_border);
        panel(x, y, w, h, 18, theme_color(tessel_theme::card_fill), line, 1);
        fill_circle(x + 28, y + 38, 5, sc);
        text(title, x + 48, y + 46, 24, text());
        if (ws->world_folder[0]) {
            char right[128];
            snprintf(right, sizeof(right), "%s", ws->world_folder);
            text_fit_right(right, x + w - 28, y + 46, 18, dim(), 320);
        }
        text_fit(ws->message[0] ? ws->message : "Preparing...", x + 28, y + 82,
                 20, dim(), w - 56);
        if (ws->phase == WORLD_JOB_RUNNING) {
            long long total = ws->total_bytes > 0 ? ws->total_bytes : ws->total_files;
            long long done = ws->total_bytes > 0 ? ws->done_bytes : ws->done_files;
            int pct = total > 0 ? (int)((done * 100) / total) : 0;
            if (pct < 0) pct = 0;
            if (pct > 100) pct = 100;
            progress_bar(x + 28, y + h - 26, w - 56, 10, pct, 100,
                         theme_color(tessel_theme::progress_fill),
                         theme_color(tessel_theme::progress_track));
            if (total > 0) {
                char pctbuf[32];
                snprintf(pctbuf, sizeof(pctbuf), "%d%%", pct);
                text_right(pctbuf, x + w - 28, y + 82, 18, dim());
            }
        }
    }

    void draw_worlds(const UiModel &m) {
        int ix = RIGHT_X + 56;
        int wc = m.worlds ? m.worlds->count : 0;
        const WorldEntry *w = (m.worlds && m.sel >= 0 && m.sel < wc)
                                  ? &m.worlds->items[m.sel] : NULL;
        bool scanning = m.world_busy && m.world_job &&
                        m.world_job->op == WORLD_OP_SCAN_WORLDS;
        if (w) {
            text_fit(w->display_name, ix, PANEL_Y + 96, 42, text(), 1000);
            rect(ix, PANEL_Y + 136, 1000, 1, theme_color(tessel_theme::divider));
            text("World folder", ix, PANEL_Y + 176, 18, dim());
            text_fit(w->folder, ix, PANEL_Y + 214, 24, text_soft(), 1000);
            char sz[48], played[64];
            format_size(w->size_bytes, sz, sizeof(sz));
            format_last_played(w->last_played_ms, played, sizeof(played));
            text("Size", ix, PANEL_Y + 264, 18, dim());
            text(sz, ix, PANEL_Y + 302, 28, text());
            text("Last played (UTC)", ix + 320, PANEL_Y + 264, 18, dim());
            text(played, ix + 320, PANEL_Y + 302, 28, text());
            if (scanning) {
                draw_world_progress_box(m, ix, PANEL_Y + 386, 1000, 142);
            } else {
                panel(ix, PANEL_Y + 386, 1000, 92, 18, theme_color(tessel_theme::card_wait_fill), accent(), 2);
                fill_circle(ix + 30, PANEL_Y + 432, 5, accent_hi());
                text("Press Cross to open backup, restore and delete options.",
                     ix + 52, PANEL_Y + 441, 21, text_soft());
                glyph_cross(ix + 15, PANEL_Y + 552, 15, accent_hi());
                text_vc("Cross  Open world options", ix + 42, PANEL_Y + 552, 21,
                        accent_hi());
            }
        } else {
            text("Worlds", ix, PANEL_Y + 96, 42, text());
            if (scanning) {
                draw_world_progress_box(m, ix, PANEL_Y + 176, 1000, 142);
            } else if (wc > 0) {
                char line[96];
                snprintf(line, sizeof(line), "%d worlds in this profile's saves folder.", wc);
                text(line, ix, PANEL_Y + 190, 26, text());
                text("Choose a world on the left and press Cross to open its",
                     ix, PANEL_Y + 250, 21, dim());
                text("backup, restore and delete options.", ix, PANEL_Y + 282, 21, dim());
            } else {
                text("No worlds found in this profile's saves folder.", ix,
                     PANEL_Y + 190, 26, text());
                text("Create a world in Minecraft, then return here to manage",
                     ix, PANEL_Y + 250, 21, dim());
                text("backups, restores and deletions.", ix, PANEL_Y + 282, 21, dim());
            }
        }
    }

    void draw_world_detail(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const WorldEntry *w = find_world_entry(m, m.world_folder);
        if (!w) {
            text("World unavailable", ix, PANEL_Y + 96, 42, text());
            return;
        }
        text_fit(w->display_name, ix, PANEL_Y + 96, 42, text(), 1000);
        rect(ix, PANEL_Y + 136, 1000, 1, theme_color(tessel_theme::divider));
        text("World folder", ix, PANEL_Y + 176, 18, dim());
        text_fit(w->folder, ix, PANEL_Y + 214, 24, text_soft(), 1000);
        char sz[48], played[64];
        format_size(w->size_bytes, sz, sizeof(sz));
        format_last_played(w->last_played_ms, played, sizeof(played));
        text("Size", ix, PANEL_Y + 264, 18, dim());
        text(sz, ix, PANEL_Y + 302, 28, text());
        text("Last played (UTC)", ix + 320, PANEL_Y + 264, 18, dim());
        text(played, ix + 320, PANEL_Y + 302, 28, text());
        text("Backups are stored under /data/tessel/backups.", ix,
             PANEL_Y + 356, 19, dim());
        bool working = m.world_busy && m.world_job &&
                       (m.world_job->op == WORLD_OP_BACKUP ||
                        m.world_job->op == WORLD_OP_DELETE ||
                        m.world_job->op == WORLD_OP_RESTORE);
        if (working) {
            draw_world_progress_box(m, ix, PANEL_Y + 400, 1000, 142);
            return;
        }
        const char *hint = "Cross  Select option";
        if (m.sel == 0) hint = "Cross  Back up this world to /data/tessel/backups";
        else if (m.sel == 1) hint = "Cross  Choose a backup to restore";
        else if (m.sel == 2) hint = "Cross  Delete world (asks to confirm)";
        else if (m.sel == 3) hint = "Cross  Back to worlds";
        glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
        text_vc(hint, ix + 42, PANEL_Y + 656, 21, accent_hi());
    }

    void draw_world_backups(const UiModel &m) {
        int ix = RIGHT_X + 56;
        bool loading = m.world_busy && m.world_job &&
                       m.world_job->op == WORLD_OP_SCAN_BACKUPS;
        if (loading) {
            text("Backups", ix, PANEL_Y + 96, 42, text());
            draw_world_progress_box(m, ix, PANEL_Y + 176, 1000, 142);
            return;
        }
        int bc = m.backups ? m.backups->count : 0;
        const WorldBackup *b = (m.backups && m.sel >= 0 && m.sel < bc)
                                   ? &m.backups->items[m.sel] : NULL;
        if (!b) {
            text("Backups", ix, PANEL_Y + 96, 42, text());
            text("No backups for this world.", ix, PANEL_Y + 190, 26, text());
            text("Choose Back up world from the world menu to create one.",
                 ix, PANEL_Y + 250, 21, dim());
            text("Backups are stored under /data/tessel/backups.", ix,
                 PANEL_Y + 282, 20, dim());
            return;
        }
        text("Backup", ix, PANEL_Y + 96, 42, text());
        text_fit(b->id, ix, PANEL_Y + 176, 32, text(), 1000);
        rect(ix, PANEL_Y + 212, 1000, 1, theme_color(tessel_theme::divider));
        text("Profile", ix, PANEL_Y + 252, 18, dim());
        text_fit(b->profile[0] ? b->profile : "-", ix, PANEL_Y + 290, 24,
                 text_soft(), 420);
        text("Created (UTC)", ix + 480, PANEL_Y + 252, 18, dim());
        char when[64] = "Unknown";
        if (b->created_unix > 0) {
            worlds_format_utc_datetime(b->created_unix, when, sizeof(when));
            strncat(when, " UTC", sizeof(when) - strlen(when) - 1);
        }
        text(when, ix + 480, PANEL_Y + 290, 24, text_soft());
        char sz[48];
        format_size(b->size_bytes, sz, sizeof(sz));
        text("Backup size", ix, PANEL_Y + 344, 18, dim());
        text(sz, ix, PANEL_Y + 382, 28, text());
        text("World folder", ix + 480, PANEL_Y + 344, 18, dim());
        text_fit(b->world_folder, ix + 480, PANEL_Y + 382, 24, text_soft(), 480);
        if (b->legacy)
            text("Integrity: Legacy backup (no file hashes)",
                 ix, PANEL_Y + 430, 20, warning());
        else
            text("Integrity: SHA-1 manifest (verified on restore)",
                 ix, PANEL_Y + 430, 20, success());
        if (b->origin == WORLD_BACKUP_ORIGIN_SAFETY_RESTORE)
            text("Automatic safety backup before restore", ix,
                 PANEL_Y + 466, 19, dim());
        else if (b->origin == WORLD_BACKUP_ORIGIN_SAFETY_DELETE)
            text("Automatic safety backup before delete", ix,
                 PANEL_Y + 466, 19, dim());
        glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
        text_vc("Cross  Restore this backup (asks to confirm)", ix + 42,
                PANEL_Y + 656, 21, accent_hi());
    }

    void draw_world_restore(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const WorldBackup *b = find_backup_entry(m, m.backup_id);
        text("Restore backup?", ix, PANEL_Y + 96, 42, text());
        panel(ix, PANEL_Y + 150, 1000, 96, 18, theme_color(tessel_theme::warning_bg), theme_color(tessel_theme::warning_border), 1);
        fill_circle(ix + 30, PANEL_Y + 198, 6, warning());
        text_fit(b ? b->id : (m.backup_id ? m.backup_id : "-"),
                 ix + 54, PANEL_Y + 210, 30, text(), 900);
        text("This replaces the current world folder and all its files:",
             ix, PANEL_Y + 296, 24, dim());
        char folder[256];
        snprintf(folder, sizeof(folder), "%s",
                 (m.world_folder && m.world_folder[0]) ? m.world_folder : "-");
        text_fit(folder, ix, PANEL_Y + 342, 24, text_soft(), 1000);
        text("A safety backup is created first; backups stay in /data/tessel/backups.",
             ix, PANEL_Y + 404, 20, dim());
        if (b && b->legacy) {
            text("Legacy backup: file hashes are unavailable; restore is unverified.",
                 ix, PANEL_Y + 438, 20, warning());
        } else if (b && b->created_unix > 0) {
            char when[64] = "";
            worlds_format_utc_datetime(b->created_unix, when, sizeof(when));
            char line[160];
            snprintf(line, sizeof(line), "Backup created %s UTC (profile %s).",
                     when, b->profile[0] ? b->profile : "-");
            text_fit(line, ix, PANEL_Y + 438, 20, dim(), 1000);
        }
        if (m.world_busy && m.world_job && m.world_job->op == WORLD_OP_RESTORE) {
            draw_world_progress_box(m, ix, PANEL_Y + 476, 1000, 142);
            return;
        }
        const char *hint = m.sel == 0 ? "Cross  Restore backup (replaces world)"
                                      : "Cross  Cancel";
        glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
        text_vc(hint, ix + 42, PANEL_Y + 656, 21, accent_hi());
    }

    void draw_world_delete(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const WorldEntry *w = find_world_entry(m, m.world_folder);
        text("Delete world?", ix, PANEL_Y + 96, 42, text());
        panel(ix, PANEL_Y + 150, 1000, 96, 18, theme_color(tessel_theme::error_bg), theme_color(tessel_theme::error_border), 1);
        fill_circle(ix + 30, PANEL_Y + 198, 6, error());
        text_fit((w && w->display_name[0]) ? w->display_name :
                     (m.world_folder ? m.world_folder : "-"),
                 ix + 54, PANEL_Y + 210, 30, text(), 900);
        text("This permanently deletes the world folder and all files in:",
             ix, PANEL_Y + 296, 24, dim());
        text_fit((m.world_folder && m.world_folder[0]) ? m.world_folder : "-",
                 ix, PANEL_Y + 342, 24, text_soft(), 1000);
        text("A safety backup is created first; backups are still kept.", ix,
             PANEL_Y + 404, 20, dim());
        if (m.world_busy && m.world_job && m.world_job->op == WORLD_OP_DELETE) {
            draw_world_progress_box(m, ix, PANEL_Y + 476, 1000, 142);
            return;
        }
        const char *hint = m.sel == 0 ? "Cross  Delete world permanently"
                                      : "Cross  Cancel";
        glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
        text_vc(hint, ix + 42, PANEL_Y + 656, 21, accent_hi());
    }

    void draw_screenshots(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const ScreenshotList *sl = m.screenshots;
        int sc = sl ? sl->count : 0;
        if (sc < 0) sc = 0;
        if (sc > MAX_SCREENSHOTS) sc = MAX_SCREENSHOTS;
        if (sc == 0) {
            text("Screenshots", ix, PANEL_Y + 96, 42, text());
            text("No screenshots yet.", ix, PANEL_Y + 190, 30, text());
            char gd[256];
            const LaunchProfile *p = m.profiles && m.profile_index >= 0 &&
                                     m.profile_index < m.profiles->count
                                         ? &m.profiles->items[m.profile_index] : NULL;
            if (!p || !profiles_game_dir(p, gd, sizeof(gd)))
                snprintf(gd, sizeof(gd), "/data/tessel/game");
            char dir[360];
            snprintf(dir, sizeof(dir), "%s/screenshots", gd);
            text("Use the in-game screenshot key to save a PNG here:", ix,
                 PANEL_Y + 254, 22, dim());
            panel(ix, PANEL_Y + 292, 1000, 72, 16, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border), 1);
            text_fit(dir, ix + 26, PANEL_Y + 336, 23, text_soft(), 948);
            glyph_circle(ix + 15, PANEL_Y + 440, 15, error());
            text_vc("Circle  Back", ix + 42, PANEL_Y + 440, 21, accent_hi());
            return;
        }
        // Left column already shows the list; right panel displays selected
        // preview with aspect-fit letterboxing.
        if (m.sel < 0 || m.sel >= sc) {
            text("Screenshots", ix, PANEL_Y + 96, 42, text());
            const LaunchProfile *p = m.profiles && m.profile_index >= 0 &&
                                     m.profile_index < m.profiles->count
                                         ? &m.profiles->items[m.profile_index] : NULL;
            char gd[256];
            if (!p || !profiles_game_dir(p, gd, sizeof(gd)))
                snprintf(gd, sizeof(gd), "/data/tessel/game");
            char dir[360];
            snprintf(dir, sizeof(dir), "%s/screenshots", gd);
            text("%d screenshots available.", ix, PANEL_Y + 180, 24, dim());
            text("Choose a screenshot on the left to preview it, or press Cross to view it fullscreen.",
                 ix, PANEL_Y + 250, 21, dim());
            panel(ix, PANEL_Y + 316, 1000, 72, 16, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border), 1);
            text_fit(dir, ix + 26, PANEL_Y + 360, 23, text_soft(), 948);
            return;
        }
        const char *name = sl->names[m.sel];
        int bx = ix, by = PANEL_Y + 70, bw = 1000, bh = 480;
        panel(bx, by, bw, bh, 16, theme_color(tessel_theme::shadow), theme_color(tessel_theme::divider), 1);
        if (m.screenshot_loading) {
            text_center("Loading screenshot...", bx + bw / 2, by + bh / 2 + 8, 26, text_soft());
        } else if (m.screenshot_rgba && m.screenshot_w > 0 && m.screenshot_h > 0) {
            int dx, dy, dw, dh;
            screenshot_fit(m.screenshot_w, m.screenshot_h, bx + 8, by + 8,
                           bw - 16, bh - 16, &dx, &dy, &dw, &dh);
            if (dw > 0 && dh > 0) {
                rect(dx - 2, dy - 2, dw + 4, dh + 4, theme_color(tessel_theme::divider));
                tessel_blit_rgba_scaled(s, m.screenshot_rgba,
                                        m.screenshot_w, m.screenshot_h,
                                        dx, dy, dw, dh);
            }
        } else {
            text_center(m.screenshot_msg && m.screenshot_msg[0]
                            ? m.screenshot_msg : "Preview unavailable",
                        bx + bw / 2, by + bh / 2 + 8, 24, error());
        }
        text_fit(name, ix, PANEL_Y + 556, 20, text_soft(), 720);
        char counttxt[64];
        snprintf(counttxt, sizeof(counttxt), "%d of %d", m.sel + 1, sc);
        text_right(counttxt, ix + 1000, PANEL_Y + 556, 18, dim());
        if (m.screenshot_rgba && m.screenshot_w > 0 && m.screenshot_h > 0) {
            char dims[64];
            snprintf(dims, sizeof(dims), "%dx%d", m.screenshot_w, m.screenshot_h);
            text(dims, ix, PANEL_Y + 592, 18, dim());
        }
        glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
        text_vc("Cross  View fullscreen", ix + 42, PANEL_Y + 656, 20, accent_hi());
    }

    void draw_screenshot_view(const UiModel &m) {
        const ScreenshotList *sl = m.screenshots;
        int sc = sl ? sl->count : 0;
        if (sc < 0) sc = 0;
        if (sc > MAX_SCREENSHOTS) sc = MAX_SCREENSHOTS;
        draw_backdrop();
        if (m.screenshot_rgba && m.screenshot_w > 0 && m.screenshot_h > 0) {
            int dx, dy, dw, dh;
            screenshot_fit(m.screenshot_w, m.screenshot_h, 0, 84, UI_W, FOOTER_Y - 96,
                           &dx, &dy, &dw, &dh);
            if (dw > 0 && dh > 0)
                tessel_blit_rgba_scaled(s, m.screenshot_rgba,
                                        m.screenshot_w, m.screenshot_h,
                                        dx, dy, dw, dh);
        } else {
            const char *msg = m.screenshot_loading ? "Loading screenshot..."
                                                  : (m.screenshot_msg && m.screenshot_msg[0]
                                                         ? m.screenshot_msg : "Preview unavailable");
            text_center(msg, UI_W / 2, UI_H / 2, 30, text_soft());
        }
        panel(LEFT_X, 20, FOOTER_W, 52, 16, surface_lo(), border(), 1);
        text_fit(m.screenshot_name ? m.screenshot_name : "Screenshot",
                 LEFT_X + 28, 54, 22, text(), 1250);
        if (sc > 0 && m.screenshot_index >= 0 && m.screenshot_index < sc) {
            char counttxt[64];
            snprintf(counttxt, sizeof(counttxt), "%d of %d",
                     m.screenshot_index + 1, sc);
            text_right(counttxt, LEFT_X + FOOTER_W - 28, 54, 20, dim());
        }
    }

    void draw_controls(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const ControlSettings *ctl = m.controls;
        text("Controller and input settings", ix, PANEL_Y + 96, 42, text());
        text("Customize pad mapping and optional USB mouse/keyboard input.", ix,
             PANEL_Y + 156, 22, dim());
        text("Changes take effect the next time Minecraft launches.", ix,
             PANEL_Y + 188, 22, dim());
        rect(ix, PANEL_Y + 224, 1000, 1, theme_color(tessel_theme::divider));

        if (ctl && m.sel >= 0 && m.sel < CTRL_OPT_COUNT) {
            static const char *desc[CTRL_OPT_COUNT] = {
                "Right stick camera speed: Low, Normal or High.",
                "Invert vertical camera look direction.",
                "L3 holds sprint while pressed, or toggles sprint on each press.",
                "Off: R2 attacks and L2 uses/places. On: swap the triggers.",
                "Off: Triangle inventory, Square off-hand. On: swap them.",
                "Stick travel needed before movement starts: Small, Normal or Large.",
                "Off: IME confirm sends chat/command. On: keeps chat open for suggestions (R3 Tab, D-pad arrows, R2 Enter).",
                "Off by default. On: USB mouse and keyboard control Minecraft directly; pad input still works alongside them.",
                "USB mouse movement speed: Low, Normal or High. Applies with Mouse and keyboard = On.",
            };
            text(controls_option_label(m.sel), ix, PANEL_Y + 294, 34, text());
            text(controls_option_value(ctl, m.sel), ix, PANEL_Y + 352, 30, accent_hi());
            text_fit(desc[m.sel], ix, PANEL_Y + 418, 22, dim(), 1000);
            panel(ix, PANEL_Y + 484, 1000, 92, 18, theme_color(tessel_theme::card_fill), theme_color(tessel_theme::card_border), 1);
            fill_circle(ix + 30, PANEL_Y + 530, 5, success());
            text("Saved to /data/tessel/controls.cfg", ix + 52, PANEL_Y + 539, 21, text_soft());
            text("Menus: L2 (hold) = Shift quick-move; D-pad Left moves the cursor.",
                 ix, PANEL_Y + 582, 18, dim());
            text("Gameplay: D-pad Left = pick block (middle click); Circle = sneak.",
                 ix, PANEL_Y + 610, 18, dim());
            glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
            text_vc("Cross  Change value", ix + 42, PANEL_Y + 656, 21, accent_hi());
        } else if (m.sel == CTRL_OPT_COUNT) {
            text("Button remapping", ix, PANEL_Y + 294, 34, text());
            text("Menus and in-game have separate button profiles.", ix,
                 PANEL_Y + 352, 26, accent_hi());
            text_fit("Reassign Click, Back, movement, inventory and other controls; essential actions stay protected.",
                     ix, PANEL_Y + 418, 22, dim(), 1000);
            panel(ix, PANEL_Y + 484, 1000, 92, 18,
                  theme_color(tessel_theme::card_fill),
                  theme_color(tessel_theme::card_border), 1);
            fill_circle(ix + 30, PANEL_Y + 530, 5, success());
            text("Saved to /data/tessel/controls.cfg", ix + 52,
                 PANEL_Y + 539, 21, text_soft());
            text("Essential actions cannot share a button; duplicate non-essential buttons resolve first listed wins.",
                 ix, PANEL_Y + 606, 18, dim());
            glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
            text_vc("Cross  Open button remapping", ix + 42, PANEL_Y + 656, 21,
                    accent_hi());
        } else {
            text("Choose an option on the left and press Cross to change it.", ix,
                 PANEL_Y + 292, 24, dim());
            text("Settings save automatically to /data/tessel/controls.cfg.", ix,
                 PANEL_Y + 334, 22, dim());
            text("Menus: L2 (hold) = Shift quick-move; D-pad Left moves the cursor.",
                 ix, PANEL_Y + 366, 18, dim());
            text("Gameplay: D-pad Left = pick block (middle click); Circle = sneak.",
                 ix, PANEL_Y + 394, 18, dim());
            glyph_cross(ix + 15, PANEL_Y + 438, 15, accent_hi());
            text_vc("Cross  Select option", ix + 42, PANEL_Y + 438, 21, accent_hi());
        }
    }

    void draw_controls_bind(const UiModel &m) {
        int ix = RIGHT_X + 56;
        const ControlSettings *ctl = m.controls;
        int profile = m.controls_bind_profile == CTRL_PROFILE_GAME
                          ? CTRL_PROFILE_GAME : CTRL_PROFILE_MENU;
        int na = controls_action_count(profile);
        text("Button remapping", ix, PANEL_Y + 96, 42, text());
        char prof[80];
        snprintf(prof, sizeof(prof), "Editing: %s profile",
                 profile == CTRL_PROFILE_MENU ? "Menus" : "In-game");
        text(prof, ix, PANEL_Y + 156, 28, accent_hi());
        text("Changes save to /data/tessel/controls.cfg and apply next launch.",
             ix, PANEL_Y + 194, 21, dim());
        rect(ix, PANEL_Y + 224, 1000, 1, theme_color(tessel_theme::divider));

        static const char *menu_desc[CTRL_MENU_ACTION_COUNT] = {
            "Left mouse click in menus and inventories.",
            "Escape: close the current screen or go back.",
            "Open the PS4 on-screen keyboard fallback.",
            "Right mouse click (split/place in inventories).",
            "Move the cursor up.", "Move the cursor down.",
            "Move the cursor left.", "Move the cursor right.",
            "Hold Left Shift for quick-move (Shift + click).",
            "Open the inventory (E).", "Swap off-hand item (F).",
            "Scroll lists and hotbar up.", "Scroll lists and hotbar down.",
            "Tab in IME chat suggestions (ime_chat_confirm mode).",
            "Enter to send chat (ime_chat_confirm mode).",
        };
        static const char *game_desc[CTRL_GAME_ACTION_COUNT] = {
            "Escape: open the pause menu or go back.",
            "Left mouse click: attack / break blocks.",
            "Right mouse click: use / place blocks.",
            "Space: jump or fly up.", "Left Shift: sneak or fly down.",
            "Open the inventory (E).", "Swap off-hand item (F).",
            "D-pad pick block (middle mouse click).",
            "Drop the held item (Q).", "Open chat (T).",
            "Cycle camera perspective (F5).", "Hold or toggle sprint (Ctrl).",
            "Toggle the debug overlay (F3).",
            "Show the player list (Tab).", "Cycle hotbar up.",
            "Cycle hotbar down.",
        };
        const char *label = "Select an option on the left.";
        const char *button = "";
        const char *desc = "Cross changes the selected row; Reset restores menus and in-game defaults.";
        bool is_action = (m.sel >= 1 && m.sel <= na);
        if (m.sel == 0) {
            label = profile == CTRL_PROFILE_MENU ? "Profile: Menus" : "Profile: In-game";
            button = profile == CTRL_PROFILE_MENU ? "Menus" : "In-game";
            desc = "Cross switches between the separate menu and in-game button profiles.";
        } else if (is_action) {
            int a = m.sel - 1;
            label = controls_action_label(profile, a);
            button = controls_button_name(ctl ? controls_binding(ctl, profile, a) : -1);
            desc = profile == CTRL_PROFILE_MENU ? menu_desc[a] : game_desc[a];
        } else if (m.sel == na + 1) {
            label = "Reset to default";
            button = "Default";
            desc = "Cross restores both menu and in-game buttons to defaults (keeps swap and sensitivity settings).";
        } else {
            label = "Back";
            button = "Controls";
            desc = "Cross returns to Settings > Controls.";
        }
        text_fit(label, ix, PANEL_Y + 294, 34, text(), 1000);
        char button_line[128];
        snprintf(button_line, sizeof(button_line), "Button: %s",
                 button && button[0] ? button : "-");
        text_fit(button_line, ix, PANEL_Y + 352, 30, accent_hi(), 1000);
        text_fit(desc, ix, PANEL_Y + 412, 22, dim(), 1000);

        char cmsg[256] = "";
        bool conflict = ctl && controls_binding_conflict_desc(
                                   ctl, profile, cmsg, sizeof(cmsg));
        Color pfill = conflict ? theme_color(tessel_theme::warning_bg)
                               : theme_color(tessel_theme::success_bg);
        Color pborder = conflict ? theme_color(tessel_theme::warning_border)
                                 : theme_color(tessel_theme::success_border);
        panel(ix, PANEL_Y + 448, 1000, 92, 18, pfill, pborder, 1);
        fill_circle(ix + 30, PANEL_Y + 494, 6,
                    conflict ? warning() : success());
        text(conflict ? "Button conflict" : "No button conflicts in this profile",
             ix + 54, PANEL_Y + 486, 23, conflict ? warning() : success());
        if (conflict) {
            text_fit(cmsg, ix + 54, PANEL_Y + 520, 18, text_soft(), 912);
        } else {
            text_fit("Essential actions are protected and stay reachable.",
                     ix + 54, PANEL_Y + 520, 18, text_soft(), 912);
        }

        const char *prot = profile == CTRL_PROFILE_MENU
                               ? "Protected: Click, Back, Keyboard, Right click"
                               : "Protected: Pause, Attack, Use";
        if (is_action && controls_action_protected(profile, m.sel - 1))
            text_fit("This is a protected essential action; it cannot share a button.",
                     ix, PANEL_Y + 570, 18, warning(), 1000);
        else
            text_fit("Essential actions cannot share a button; duplicate non-essential buttons resolve first listed wins.",
                     ix, PANEL_Y + 570, 18, dim(), 1000);
        text_fit(prot, ix, PANEL_Y + 596, 18, dim(), 1000);

        int menu_custom = 0, game_custom = 0, menu_conf = 0, game_conf = 0;
        if (ctl) {
            for (int a = 0; a < CTRL_MENU_ACTION_COUNT; a++) {
                if (ctl->menu_bind[a] >= 0 && ctl->menu_bind[a] < CTRL_BTN_COUNT)
                    menu_custom++;
                for (int b = 0; b < a; b++)
                    if (controls_binding(ctl, CTRL_PROFILE_MENU, a) ==
                        controls_binding(ctl, CTRL_PROFILE_MENU, b))
                        menu_conf++;
            }
            for (int a = 0; a < CTRL_GAME_ACTION_COUNT; a++) {
                if (ctl->game_bind[a] >= 0 && ctl->game_bind[a] < CTRL_BTN_COUNT)
                    game_custom++;
                for (int b = 0; b < a; b++)
                    if (controls_binding(ctl, CTRL_PROFILE_GAME, a) ==
                        controls_binding(ctl, CTRL_PROFILE_GAME, b))
                        game_conf++;
            }
        }
        char summary[220];
        snprintf(summary, sizeof(summary),
                 "Menus: %d custom, %d conflict%s    In-game: %d custom, %d conflict%s",
                 menu_custom, menu_conf, menu_conf == 1 ? "" : "s",
                 game_custom, game_conf, game_conf == 1 ? "" : "s");
        text_fit(summary, ix, PANEL_Y + 626, 18, text_soft(), 1000);

        const char *hint = "Cross  Cycle button";
        if (m.sel == 0) hint = "Cross  Switch menu / in-game profile";
        else if (m.sel == na + 1) hint = "Cross  Reset all button mappings to default";
        else if (m.sel == na + 2) hint = "Cross  Back to controls";
        else if (is_action && controls_action_protected(profile, m.sel - 1))
            hint = "Cross  Cycle button (protected essential action)";
        glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
        text_vc(hint, ix + 42, PANEL_Y + 656, 20, accent_hi());
    }

    void draw_play_offline_confirm(const UiModel &m) {
        int ix = RIGHT_X + 56;
        text("Couldn't sign in. Play offline?", ix, PANEL_Y + 96, 42, text());
        panel(ix, PANEL_Y + 150, 1000, 148, 18,
              theme_color(tessel_theme::warning_bg),
              theme_color(tessel_theme::warning_border), 1);
        fill_circle(ix + 30, PANEL_Y + 194, 6, warning());
        const char *reason = (m.auth && m.auth->message[0])
                                 ? m.auth->message
                                 : "Microsoft sign-in did not complete.";
        text_fit(reason, ix + 54, PANEL_Y + 192, 24, warning(), 900);
        text_fit("Offline play uses only the local profile and never deletes account files.",
                 ix + 54, PANEL_Y + 232, 20, text_soft(), 900);
        text_fit("Play offline uses the local profile instead.",
                 ix + 54, PANEL_Y + 262, 20, dim(), 900);
        text("Play offline starts the active profile with the local player name.",
             ix, PANEL_Y + 336, 22, dim());
        text("Cancel returns to Home without launching the game.",
             ix, PANEL_Y + 368, 22, dim());
        const char *hint = m.sel == 0 ? "Cross  Play offline"
                                      : "Cross  Cancel";
        glyph_cross(ix + 15, PANEL_Y + 656, 15, accent_hi());
        text_vc(hint, ix + 42, PANEL_Y + 656, 21, accent_hi());
    }

    // ---- footer ----------------------------------------------------------
    void draw_footer(const UiModel &m) {
        repaint_panel_corners(LEFT_X, FOOTER_Y, FOOTER_W, FOOTER_H, 24);
        panel(LEFT_X, FOOTER_Y, FOOTER_W, FOOTER_H, 24, surface_lo(), border(), 1);

        struct Hint { const char *label; int kind; };
        Hint hints[3];
        int nh = 0;
        bool crash_page = (m.page == P_CRASH_REPORT);
        bool whats_new_page = (m.page == P_WHATS_NEW);
        hints[nh].label = (crash_page || whats_new_page) ? "Scroll" : "Navigate";
        hints[nh].kind = 0; nh++;
        hints[nh].label = crash_page ? "Report a bug"
                        : whats_new_page ? "Close"
                        : (m.page == P_SCREENSHOT_VIEW) ? "List" : "Select";
        hints[nh].kind = 1; nh++;
        if (m.page != P_HOME) {
            bool modrinth_cancel =
                (m.page == P_MODRINTH || m.page == P_PROFILE_SODIUM_IRIS) &&
                m.modrinth_busy && m.modrinth &&
                modrinth_phase_cancellable(m.modrinth->phase);
            bool fabric_api_cancel = m.page == P_PROFILE_FABRIC_API &&
                                     m.fabric_api &&
                                     fabric_api_phase_cancellable(
                                         m.fabric_api->phase);
            hints[nh].label = (modrinth_cancel || fabric_api_cancel)
                                  ? "Cancel" : "Back";
            hints[nh].kind = 2; nh++;
        }

        int right = LEFT_X + FOOTER_W - 36;
        int gap_item = 34;
        int gl = 32, gtext_gap = 10;
        int total = 0;
        for (int i = 0; i < nh; i++) {
            total += gl + gtext_gap + text_w(hints[i].label, 20);
            if (i + 1 < nh) total += gap_item;
        }
        int hx = right - total;
        int hint_x0 = hx;
        int hcy = FOOTER_Y + FOOTER_H / 2;
        for (int i = 0; i < nh; i++) {
            int cy = hcy;
            if (hints[i].kind == 0) glyph_dpad(hx + gl / 2, cy, gl / 2, theme_color(tessel_theme::glyph));
            else if (hints[i].kind == 1) glyph_cross(hx + gl / 2, cy, gl / 2, accent_hi());
            else glyph_circle(hx + gl / 2, cy, gl / 2, error());
            text_vc(hints[i].label, hx + gl + gtext_gap, cy, 20, dim());
            hx += gl + gtext_gap + text_w(hints[i].label, 20) + gap_item;
        }

        const char *st = (m.status && m.status[0]) ? m.status : "Ready.";
        Color sc = result_color(st);
        const InstallStatus *is = m.install;
        bool show_bar = m.install_busy && is && is->total > 0;
        int text_x = LEFT_X + 60;
        int maxw = hint_x0 - 42 - text_x;
        if (maxw < 200) maxw = 200;
        int dot_cx = LEFT_X + 40;
        if (show_bar) {
            fill_circle(dot_cx, FOOTER_Y + 34, 6, sc);
            text_fit_vc(st, text_x, FOOTER_Y + 34, 24, text_soft(), maxw);
            progress_bar(text_x, FOOTER_Y + 58, imin(760, maxw), 8,
                         is->done, is->total, theme_color(tessel_theme::progress_fill),
                         theme_color(tessel_theme::progress_track));
        } else {
            fill_circle(dot_cx, FOOTER_Y + FOOTER_H / 2, 6, sc);
            text_fit_vc(st, text_x, FOOTER_Y + FOOTER_H / 2, 24, text_soft(), maxw);
        }
    }

    void draw_right_panel(const UiModel &m) {
        panel_shell();
        switch (m.page) {
        case P_HOME: draw_home(m); break;
        case P_ACCOUNTS: draw_accounts(m); break;
        case P_VERSIONS: draw_versions(m); break;
        case P_PROFILES: draw_profiles(m); break;
        case P_PROFILE_DETAIL: draw_profile_detail(m); break;
        case P_PROFILE_DELETE: draw_profile_delete(m); break;
        case P_PROFILE_FABRIC_API: draw_profile_fabric_api(m); break;
        case P_PROFILE_SODIUM_IRIS: draw_profile_sodium_iris(m); break;
        case P_WORLDS: draw_worlds(m); break;
        case P_WORLD_DETAIL: draw_world_detail(m); break;
        case P_WORLD_BACKUPS: draw_world_backups(m); break;
        case P_WORLD_RESTORE: draw_world_restore(m); break;
        case P_WORLD_DELETE: draw_world_delete(m); break;
        case P_SCREENSHOTS: draw_screenshots(m); break;
        case P_RESOURCE_PACKS: draw_resource_packs(m); break;
        case P_CRASH_REPORT: draw_crash_report(m); break;
        case P_SETTINGS: draw_settings(m); break;
        case P_CONTROLS: draw_controls(m); break;
        case P_CONTROLS_BINDINGS: draw_controls_bind(m); break;
        case P_SETTINGS_BACKUP: draw_settings_backup(m); break;
        case P_SETTINGS_IMPORT_CONFIRM: draw_settings_import_confirm(m); break;
        case P_DISABLE_OVERRIDES_CONFIRM: draw_override_disable_confirm(m); break;
        case P_PLAY_OFFLINE_CONFIRM: draw_play_offline_confirm(m); break;
        case P_MODRINTH: draw_modrinth(m); break;
        case P_WHATS_NEW: draw_whats_new(m); break;
        default: break;
        }
        if (m.page == P_SETTINGS && m.overrides && m.overrides->any())
            text("Advanced overrides active", RIGHT_X + 56,
                 PANEL_Y + PANEL_H - 24, 19, warning());
    }
};

inline void LauncherUI::draw_dynamic(const UiModel &m) {
    bool modal_open = m.report_qr_open;
    if (modal_was_open && !modal_open) full_repaint_frames = 2;
    modal_was_open = modal_open;
    if (full_repaint_frames > 0) {
        // The full-screen report QR overlay covers both frame buffers; repaint
        // the static backdrop after it closes so no modal pixels remain.
        draw_backdrop();
        full_repaint_frames--;
    }
    if (m.page == P_SCREENSHOT_VIEW) {
        draw_screenshot_view(m);
        draw_footer(m);
        return;
    }
    // The left column sits directly on the backdrop and changes per page, so
    // repaint its backdrop slice; the header pill and panels are opaque.
    draw_backdrop_region(LEFT_X - 16, 160, LEFT_W + 48, FOOTER_Y - 160);
    // The header's left wordmark/subtitle are alpha-blended text drawn every
    // frame over the backdrop; repaint that backdrop slice first too, so
    // repeated frames never compound glyph edge coverage into fake bold.
    draw_backdrop_region(LEFT_X - 24, 16, 760, 132);
    draw_header(m);
    draw_left_column(m);
    draw_right_panel(m);
    draw_footer(m);
    if (m.report_qr_open) draw_report_qr_overlay(m);
}

inline void LauncherUI::draw_loading(const char *profile, const char *version,
                                     bool offline, const char *notice,
                                     const char *notice2) {
    draw_backdrop();
    int cx = UI_W / 2;

    // Centered tessel brand lockup (same mark/wordmark as the header).
    int mark = 88;
    int word_px = 72;
    const char *word = "tessel";
    int gap = 26;
    int total_w = mark + gap + text_w(word, word_px);
    int bx = cx - total_w / 2;
    int by = 296;
    draw_tessel_icon(bx, by, mark, 24);
    text_tessel_word(bx + mark + gap, by + mark / 2, word_px);

    rect(cx - 300, by + mark + 56, 600, 1, theme_color(tessel_theme::divider));

    text_center("Starting Minecraft...", cx, 548, 52, text());

    char sub[384], shown[512];
    snprintf(sub, sizeof(sub), "Profile %s  -  Minecraft %s  -  %s",
             (profile && profile[0]) ? profile : MC_VERSION_ID,
             (version && version[0]) ? version : MC_VERSION_ID,
             offline ? "Offline profile" : "Microsoft account");
    fit_text(sub, 26, 1180, shown, sizeof(shown));
    text_center(shown, cx, 610, 26, text_soft());

    const char *shown_ver = (version && version[0]) ? version : MC_VERSION_ID;
    char warn[224];
    if (mc_version_experimental_warning(shown_ver, warn, sizeof(warn))) {
        char fitwarn[256];
        fit_text(warn, 24, 1180, fitwarn, sizeof(fitwarn));
        text_center(fitwarn, cx, 686, 24, warning());
    } else {
        text_center("Loading the Java runtime and game files.", cx, 686, 24, dim());
    }
    text_center("This can take up to a minute.", cx, 722, 24, dim());
    bool have_notice = notice && notice[0];
    bool have_notice2 = notice2 && notice2[0];
    if (have_notice && have_notice2) {
        char fitnotice[512], fitnotice2[512];
        fit_text(notice, 20, 1180, fitnotice, sizeof(fitnotice));
        text_center(fitnotice, cx, 746, 20, warning());
        fit_text(notice2, 20, 1180, fitnotice2, sizeof(fitnotice2));
        text_center(fitnotice2, cx, 774, 20, warning());
    } else if (have_notice || have_notice2) {
        char fitnotice[512];
        fit_text(have_notice ? notice : notice2, 22, 1180, fitnotice,
                 sizeof(fitnotice));
        text_center(fitnotice, cx, 764, 22, warning());
    }

    int bar_w = 620, bar_h = 8;
    int bar_x = cx - bar_w / 2, bar_y = 806;
    round_rect(bar_x, bar_y, bar_w, bar_h, bar_h / 2, theme_color(tessel_theme::progress_track));
    int seg_w = 190;
    round_rect(bar_x + (bar_w - seg_w) / 2, bar_y, seg_w, bar_h, bar_h / 2, accent_hi());

    panel(LEFT_X, FOOTER_Y, FOOTER_W, FOOTER_H, 24, surface_lo(), border(), 1);
    fill_circle(LEFT_X + 40, FOOTER_Y + FOOTER_H / 2, 6, accent_hi());
    text_vc("Please wait - Minecraft will appear when it is ready.",
            LEFT_X + 60, FOOTER_Y + FOOTER_H / 2, 24, text_soft());
    text_right("Tessel " TESSEL_VERSION,
               LEFT_X + FOOTER_W - 36, baseline_vc(FOOTER_Y + FOOTER_H / 2, 20),
               20, dim());
}

inline void LauncherUI::draw(const UiModel &m) {
    draw_backdrop();
    draw_dynamic(m);
}
