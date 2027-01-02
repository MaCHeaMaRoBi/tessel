// tessel - native PS4 Minecraft Java launcher.
// Milestone 3: page navigation, logging, network test, and Microsoft
// device-code sign-in (Accounts page).

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>
#include <atomic>
#include <mutex>
#include <thread>
#include <sys/stat.h>
#include <unistd.h>
#include <time.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <orbis/SystemService.h>
#include <orbis/NetCtl.h>

#include "graphics.h"
#include "scene2d_ext.h"
#include "launcher_ui.h"
#include "loading_screen.h"
#include "text_render.h"
#include <cstdlib>
#include "log.h"
#include "startup_timeline.h"
#if defined(__has_include)
#if __has_include("native_manifest.h")
#include "native_manifest.h"
#endif
#endif
#ifndef TESSEL_NATIVES_PACKAGE_ID
#define TESSEL_NATIVES_PACKAGE_ID ""
#endif
#include "async_job.h"
#include "http.h"
#include "auth.h"
#include "play_mode.h"
#include "mc_version.h"
#include "mc_download.h"
#include "mc_install.h"
#include "mc_launch.h"
#include "jvm_runner.h"
#include "relaunch.h"
#include "controls.h"
#include "profiles.h"
#include "profile_perms.h"
#include "legacy4j_compat.h"
#include "diagnostics.h"
#include "settings_backup.h"
#include "launcher_ime.h"
#include "natives_sync.h"
#include "runtime_sync.h"
#include "overrides.h"
#include "fabric.h"
#include "fabric_api.h"
#include "screenshots.h"
#include "screenshot_image.h"
#include "resource_packs.h"
#include "crash_report.h"
#include "worlds.h"
#include "world_manager.h"
#include "whats_new.h"
#include "update_checker.h"
#include "online_skins.h"
#include "modrinth.h"
#include "sodium_iris.h"
#include "fs_util.h"

extern "C" int32_t tessel_launch_web_browser(const char *uri, void *param)
    __asm__("sceSystemServiceLaunchWebBrowser");

static const int W = 1920;
static const int H = 1080;

// _common/log.h declares this; every sample defines it once.
std::stringstream debugLogStream;

static const int STICK_ACTIVATE_DEADZONE = 56;  // stick.y is uint8_t centred on 128
static const int STICK_RELEASE_DEADZONE = 32;   // hysteresis prevents threshold jitter
static const int STICK_REPEAT_DELAY_MS = 350;    // pause before held-stick repeat
static const int STICK_REPEAT_INTERVAL_MS = 160;
static const int DPAD_REPEAT_DELAY_MS = 150;    // pause after first D-pad tap
static const int DPAD_REPEAT_INTERVAL_MS = 55;  // fast repeat while held

static uint64_t mono_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ull + (uint64_t)ts.tv_nsec / 1000000ull;
}

static void die(const char *msg) {
    logf("FATAL %s", msg);
    for (;;) sceKernelSleep(60);
}


// Query the console network DNS servers and write them to /data/tessel/dns.conf
// for the patched JDK DNS resolver (the PS4 has no readable /etc/resolv.conf).
static void configure_ps4_dns(void) {
    int irc = sceNetCtlInit();
    char primary[17] = "";
    char secondary[17] = "";
    int prc = -1;
    int src = -1;
    OrbisNetCtlInfo info;
    memset(&info, 0, sizeof(info));
    prc = sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_PRIMARY_DNS, &info);
    if (prc == 0) snprintf(primary, sizeof(primary), "%.15s", info.primary_dns);
    memset(&info, 0, sizeof(info));
    src = sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_SECONDARY_DNS, &info);
    if (src == 0) snprintf(secondary, sizeof(secondary), "%.15s", info.secondary_dns);
    if (irc == 0) sceNetCtlTerm();
    char derr[128] = "";
    if (!runtime_sync_write_dns_config("/data/tessel/dns.conf", primary, secondary,
                                       derr, sizeof(derr)))
        logf("dns config: %s", derr[0] ? derr : "failed");
    else
        logf("dns config: init=0x%x primary=%d secondary=%d",
             (unsigned)irc, prc, src);
}

static const int MAX_LOADED_VERSIONS = 1200;
static McVersion g_versions[MAX_LOADED_VERSIONS];          // UI view (snapshots optionally hidden)
static McVersion g_manifest_versions[MAX_LOADED_VERSIONS]; // full manifest for profile lookups
static int g_version_count = 0;
static int g_manifest_version_count = 0;
static bool g_versions_loaded = false;
static bool g_show_snapshots = false;

// Background job state. Worker-written result fields are only read by the UI
// thread after AsyncJob::poll() observes completion (acquire/release).
static bool g_pending_manifest_play = false;
static char g_pending_play_version[64] = "";
static bool g_pending_play_offline = false;

static AsyncJob g_manifest_job;
static int g_manifest_job_count = 0;
static bool g_manifest_job_ok = false;
static char g_manifest_job_err[160] = "";
static bool g_manifest_active = false;

static AsyncJob g_download_job;
static McVersion g_download_version;
static char g_download_err[160] = "";
static int g_download_rc = -1;
static bool g_download_active = false;
static bool g_download_auto_launch = false;
static bool g_download_offline = false;

static AsyncJob g_check_job;
static char g_check_version[64] = "";
static char g_check_profile[64] = "";
static bool g_check_installed = false;
static bool g_check_active = false;
static bool g_check_offline = false;
static bool g_check_is_fabric = false;
static bool g_check_base_installed = false;
static bool g_check_fabric_ready = false;
static bool g_check_for_fabric_install = false;
static int g_check_native_state = 0;
static char g_check_native_status[160] = "";
static char g_check_native_detail[256] = "";

// Pending Fabric install state (settings action or auto-install for Play on a
// Fabric profile whose base version or Fabric files are missing).
static bool g_fabric_after_install = false;
static bool g_fabric_then_launch = false;
static bool g_fabric_launch_offline = false;
static char g_fabric_target_version[64] = "";
static char g_fabric_target_profile[64] = "";

static AsyncJob g_net_job;
static char g_net_result[256] = "";
static int g_net_rc = -1;
static bool g_net_active = false;

// Background Mojang Services reachability probe for the opt-in per-profile
// Online skins setting. Only offline launches on checked versions wait here.
static OnlineSkinsChecker g_online_skins_checker;
static bool g_online_skins_pending_launch = false;
static bool g_online_skins_pending_offline = false;
static char g_online_skins_pending_version[PROFILE_VERSION_MAX] = "";

static void filter_versions_for_ui(void) {
    int kept = 0;
    for (int i = 0; i < g_manifest_version_count && kept < MAX_LOADED_VERSIONS; i++) {
        if (mc_version_visible_for_ui(g_manifest_versions[i].type,
                                      g_show_snapshots))
            g_versions[kept++] = g_manifest_versions[i];
    }
    g_version_count = kept;
}

static int find_manifest_version(const char *id, McVersion *out) {
    if (!g_versions_loaded) return -1;
    for (int i = 0; i < g_manifest_version_count; i++) {
        if (strcmp(g_manifest_versions[i].id, id) == 0) { *out = g_manifest_versions[i]; return 1; }
    }
    return 0;
}

static const char PROFILE_CFG[] = "/data/tessel/launch_profiles.cfg";
static ProfileStore g_profiles;
// Selected profile on the Settings > Controls > Button remapping page.
static int g_controls_bind_profile = CTRL_PROFILE_MENU;
static const char WHATS_NEW_CFG[] = "/data/tessel/whats_new.cfg";
static WhatsNewView g_whats_new_view;

// Optional GitHub release update checker. The worker never touches UI state;
// the UI thread polls it each frame and stops it before launch/teardown.
static UpdateCheckSettings g_update_check_settings;
static UpdateChecker g_update_checker;
static bool g_update_check_manual = false;
struct UpdateCheckUiState {
    bool busy;
    bool manual;
    UpdateCheckPhase phase;
    UpdateCheckResult result;
};
static UpdateCheckUiState g_update_ui = {};

// Crash/log viewer state. The launch outcome marker survives the fresh-process
// relaunch after jvm_run(); it contains only profile/path/error metadata (never
// tokens or account data). g_crash_view is owned by the UI thread.
static const char LAUNCH_ENV_CFG[] = "/data/tessel/launch_env.cfg";

// The eboot and each loaded PRX have separate static-musl `environ` copies,
// so setenv() here cannot reach libSDL3.so/libglfw.so. Write the launch
// shim variables to a file the PRXs apply to their own environment before
// reading ORBIS_EGL_MODE / TESSEL_* settings.
static void write_launch_env(bool lwjgl3, int width, int height,
                             bool modern_sdl, bool native_pad,
                             bool legacy4j_fullscreen) {
    FILE *f = fopen(LAUNCH_ENV_CFG, "wb");
    if (!f) {
        /* Never leave a previous launch's shim settings behind. */
        remove(LAUNCH_ENV_CFG);
        logf("play: could not write %s (using default resolution env)", LAUNCH_ENV_CFG);
        return;
    }
    if (lwjgl3) {
        fprintf(f, "TESSEL_DEFAULT_RESOLUTION=%dx%d\n", width, height);
        fprintf(f, "ORBIS_EGL_MODE=%dx%d\n", width, height);
        fputs("TESSEL_SDL_WINDOW_SIZE=1\n", f);
        if (modern_sdl) fputs("TESSEL_SDL_RESOLUTION_MODES=1\n", f);
    }
    /* Always written so a disabled feature can never inherit a previous
     * launch's mode; Legacy4J fullscreen sizing is independent of Native
     * controller mode and follows whether Legacy4J is installed. */
    fprintf(f, "TESSEL_NATIVE_PAD=%d\n", native_pad ? 1 : 0);
    fprintf(f, "TESSEL_LEGACY4J_FULLSCREEN=%d\n",
            legacy4j_fullscreen ? 1 : 0);
    bool ok = fflush(f) == 0;
    if (fclose(f) != 0) ok = false;
    if (ok) {
        chmod(LAUNCH_ENV_CFG, 0666);
    } else {
        remove(LAUNCH_ENV_CFG);
        logf("play: could not write %s (using default resolution env)", LAUNCH_ENV_CFG);
    }
}
static CrashReportView g_crash_view;
static char g_crash_issue_url[CRASH_ISSUE_URL_MAX + 1];
static char g_bug_report_url[CRASH_ISSUE_URL_MAX + 1];
static AdvancedOverrides g_overrides;

static void rebuild_bug_report_url(void) {
    std::string summary = overrides_summary(g_overrides);
    const char *ov = g_overrides.any() ? summary.c_str() : NULL;
    if (!crash_build_issue_url(NULL, TESSEL_VERSION, g_bug_report_url,
                               sizeof(g_bug_report_url), ov))
        snprintf(g_bug_report_url, sizeof(g_bug_report_url), "%s",
                 BUG_REPORT_URL);
}

static void refresh_overrides(bool log_it, const char *where) {
    const LaunchProfile *ap = profiles_active(&g_profiles);
    overrides_scan("/data/tessel", ap ? ap->jvm_args : "", &g_overrides);
    if (log_it) {
        std::string summary = overrides_summary(g_overrides);
        logf("overrides: %s %s", where ? where : "state", summary.c_str());
    }
    rebuild_bug_report_url();
}

static const char OPTIONS_PATCH_NOTICE[] =
    "Couldn't apply performance options. The game may use heavy settings and run out of memory.";
static const char ONLINE_SKINS_UNREACHABLE_NOTICE[] =
    "Mojang services unreachable - online skins skipped; launched in offline mode.";
static bool g_crash_auto_open = false;
static bool g_crash_open_requested = false;
static char g_crash_pending_error[CRASH_ERROR_MAX] = "";
static char g_crash_pending_game_dir[256] = "";
static char g_crash_pending_profile[CRASH_PROFILE_MAX] = "";
static char g_crash_pending_version[CRASH_VERSION_MAX] = "";

// Pre-JVM, user-fixable launch failures (missing account/profile, incomplete
// Fabric/game install) get guided status/navigation instead of a crash report.
enum PreflightNav {
    PREFLIGHT_NAV_NONE = 0,
    PREFLIGHT_NAV_OFFLINE_CONFIRM,
    PREFLIGHT_NAV_ACCOUNTS_OFFLINE,
    PREFLIGHT_NAV_PROFILES,
    PREFLIGHT_NAV_SETTINGS_FABRIC
};
static PreflightNav g_preflight_nav = PREFLIGHT_NAV_NONE;
static bool g_preflight_auto_open = false;
static char g_preflight_startup_status[256] = "";

static McPreflightAction preflight_apply_error(const char *error,
                                               char *status,
                                               size_t status_sz) {
    McPreflightAction action = mc_preflight_action_for_error(error);
    if (action == MC_PREFLIGHT_NONE) return action;
    const char *msg = mc_preflight_status_message(action);
    if (status && status_sz)
        snprintf(status, status_sz, "Play: %s", msg);
    else
        snprintf(g_preflight_startup_status, sizeof(g_preflight_startup_status),
                 "%s", msg);
    switch (action) {
    case MC_PREFLIGHT_ACCOUNT:
        g_preflight_nav = PREFLIGHT_NAV_OFFLINE_CONFIRM;
        break;
    case MC_PREFLIGHT_OFFLINE_ACCOUNT:
        g_preflight_nav = PREFLIGHT_NAV_ACCOUNTS_OFFLINE;
        break;
    case MC_PREFLIGHT_PROFILE:
        g_preflight_nav = PREFLIGHT_NAV_PROFILES;
        break;
    case MC_PREFLIGHT_FABRIC:
        g_preflight_nav = PREFLIGHT_NAV_SETTINGS_FABRIC;
        break;
    default:
        g_preflight_nav = PREFLIGHT_NAV_NONE;
        break;
    }
    g_crash_open_requested = false;
    g_crash_pending_error[0] = '\0';
    logf("play: preflight issue handled (action=%d, page=%d): %s",
         (int)action, (int)g_preflight_nav, error ? error : "");
    return action;
}

// Screenshot viewer state: listing/display are UI-thread owned; the worker
// decodes into g_shot_result and the UI swaps it into g_shot_image after poll
// joins the worker. Request tokens reject stale completions after leave/switch.
static ScreenshotList g_shots;
static ResourcePackList g_resource_packs;
static ScreenshotImage g_shot_image;   // UI-thread owned displayed image
static ScreenshotImage g_shot_result;  // worker writes only; UI reads after join
static AsyncJob g_shot_job;
static bool g_shot_job_ok = false;
static char g_shot_job_err[160] = "";
static char g_shot_job_name[SCREENSHOT_NAME_MAX] = "";
static char g_shot_want[SCREENSHOT_NAME_MAX] = "";
static char g_shot_game_dir[256] = "";
static bool g_shot_loading = false;
static char g_shot_msg[160] = "";
static uint64_t g_shot_next_token = 0;
static uint64_t g_shot_want_token = 0;
static uint64_t g_shot_job_token = 0;

// World manager UI state. Listing/selection are UI-thread owned; the worker
// publishes results/status through world_manager.cpp.
static WorldList g_worlds;
static WorldBackupList g_world_backups;
static char g_world_game_dir[256] = "";
static char g_world_profile_name[PROFILE_NAME_MAX] = "";
static char g_world_selected_folder[WORLD_FOLDER_MAX] = "";
static char g_world_selected_backup[WORLD_BACKUP_ID_MAX] = "";
static bool g_world_job_active = false;
static WorldJobStatus g_world_view;

static const int RAM_PRESETS[] = {512, 768, 1024, 1280, 1536};
static const int RAM_PRESET_COUNT = (int)(sizeof(RAM_PRESETS) / sizeof(RAM_PRESETS[0]));

static int next_ram_preset(int current) {
    for (int i = 0; i < RAM_PRESET_COUNT; i++) {
        if (RAM_PRESETS[i] == current) return RAM_PRESETS[(i + 1) % RAM_PRESET_COUNT];
    }
    for (int i = 0; i < RAM_PRESET_COUNT; i++)
        if (RAM_PRESETS[i] > current) return RAM_PRESETS[i];
    return RAM_PRESETS[0];
}

static void screenshot_clear_display(void) {
    screenshot_image_clear(&g_shot_image);
    g_shot_loading = false;
    g_shot_msg[0] = '\0';
}

static void screenshot_start_want(void) {
    if (!g_shot_want[0] || g_shot_image.rgba || g_shot_job.active()) return;
    char path[600];
    if (!screenshots_path(g_shot_game_dir, g_shot_want, path, sizeof(path))) {
        snprintf(g_shot_msg, sizeof(g_shot_msg), "Invalid screenshot path");
        g_shot_loading = false;
        return;
    }
    screenshot_image_clear(&g_shot_result);
    g_shot_job_ok = false;
    g_shot_job_err[0] = '\0';
    snprintf(g_shot_job_name, sizeof(g_shot_job_name), "%s", g_shot_want);
    g_shot_job_token = g_shot_want_token;
    g_shot_loading = true;
    g_shot_msg[0] = '\0';
    std::string spath(path);
    if (!g_shot_job.start([spath](AsyncJob &job, uint64_t gen) {
            (void)job;
            (void)gen;
            g_shot_job_ok = screenshot_image_load(
                spath.c_str(), &g_shot_result, g_shot_job_err,
                sizeof(g_shot_job_err));
        })) {
        g_shot_job_token = 0;
        g_shot_loading = false;
        snprintf(g_shot_msg, sizeof(g_shot_msg), "Could not start screenshot decoder");
    }
}

static void screenshot_select(const char *name) {
    if (!name || !name[0]) {
        g_shot_want[0] = '\0';
        g_shot_want_token = ++g_shot_next_token;
        screenshot_clear_display();
        if (g_shot_job.active()) g_shot_job.cancel();
        return;
    }
    if (strcmp(g_shot_want, name) == 0 && (g_shot_loading || g_shot_image.rgba ||
                                           g_shot_msg[0]))
        return;
    g_shot_want[0] = '\0';
    screenshot_clear_display();
    snprintf(g_shot_want, sizeof(g_shot_want), "%s", name);
    g_shot_want_token = ++g_shot_next_token;
    // A previous decode may still be running; its result is discarded by
    // poll_screenshot_job after it joins, then this request starts.
    if (g_shot_job.active()) {
        g_shot_job.cancel();
        g_shot_loading = true;
        return;
    }
    screenshot_start_want();
}

static void screenshot_leave_page(void) {
    g_shot_want[0] = '\0';
    g_shot_want_token = ++g_shot_next_token;
    screenshot_clear_display();
    if (g_shot_job.active()) g_shot_job.cancel();
}

static void poll_screenshot_job(void) {
    if (!g_shot_job.active()) return;
    if (!g_shot_job.poll()) return;
    bool matches = screenshot_request_matches(g_shot_want_token,
                                              g_shot_job_token, g_shot_want);
    g_shot_job_token = 0;
    if (matches) {
        if (g_shot_job_ok) {
            screenshot_image_clear(&g_shot_image);
            g_shot_image = g_shot_result;
            memset(&g_shot_result, 0, sizeof(g_shot_result));
            g_shot_loading = false;
            g_shot_msg[0] = '\0';
            logf("screenshots: loaded %s (%dx%d)", g_shot_job_name,
                 g_shot_image.width, g_shot_image.height);
        } else {
            screenshot_image_clear(&g_shot_result);
            g_shot_loading = false;
            snprintf(g_shot_msg, sizeof(g_shot_msg), "%s",
                     g_shot_job_err[0] ? g_shot_job_err
                                       : "Could not decode screenshot");
            logf("screenshots: %s failed: %s", g_shot_job_name, g_shot_msg);
        }
    } else {
        screenshot_image_clear(&g_shot_result);
        if (g_shot_want[0]) {
            screenshot_start_want();
        } else {
            g_shot_loading = false;
        }
    }
}

static void screenshot_open_profile(const LaunchProfile *p, int *sel_out) {
    char gd[256] = "/data/tessel/game";
    if (!p || !profiles_game_dir(p, gd, sizeof(gd)))
        snprintf(gd, sizeof(gd), "/data/tessel/game");
    screenshot_leave_page();
    snprintf(g_shot_game_dir, sizeof(g_shot_game_dir), "%s", gd);
    screenshots_list(gd, &g_shots);
    logf("screenshots: profile=%s count=%d dir=%s/screenshots",
         p ? p->name : "-", g_shots.count, gd);
    *sel_out = 0;
    if (g_shots.count > 0) screenshot_select(g_shots.names[0]);
}

static void resource_packs_open_profile(const LaunchProfile *p, int *sel_out) {
    char gd[256] = "/data/tessel/game";
    if (!p || !profiles_game_dir(p, gd, sizeof(gd)))
        snprintf(gd, sizeof(gd), "/data/tessel/game");
    char lerr[160] = "";
    int n = resource_packs_list(gd, &g_resource_packs, lerr, sizeof(lerr));
    logf("resourcepacks: profile=%s count=%d dir=%s/resourcepacks",
         p ? p->name : "-", n, gd);
    if (lerr[0]) logf("resourcepacks: options warning: %s", lerr);
    *sel_out = 0;
}

static int world_find_folder_index(const char *folder) {
    if (!folder || !folder[0]) return -1;
    for (int i = 0; i < g_worlds.count; i++) {
        if (strcmp(g_worlds.items[i].folder, folder) == 0) return i;
    }
    return -1;
}

static int world_find_backup_index(const char *id) {
    if (!id || !id[0]) return -1;
    for (int i = 0; i < g_world_backups.count; i++) {
        if (strcmp(g_world_backups.items[i].id, id) == 0) return i;
    }
    return -1;
}

static void world_open_profile(const LaunchProfile *p, int *sel_out) {
    char gd[256] = "/data/tessel/game";
    if (!p || !profiles_game_dir(p, gd, sizeof(gd)))
        snprintf(gd, sizeof(gd), "/data/tessel/game");
    snprintf(g_world_game_dir, sizeof(g_world_game_dir), "%s", gd);
    snprintf(g_world_profile_name, sizeof(g_world_profile_name), "%s",
             p ? p->name : "");
    g_worlds.count = 0;
    g_world_backups.count = 0;
    g_world_selected_folder[0] = '\0';
    g_world_selected_backup[0] = '\0';
    if (sel_out) *sel_out = 0;
    if (world_manager_scan_worlds(g_world_game_dir) == 0) {
        g_world_job_active = true;
        world_manager_snapshot(&g_world_view);
        logf("worlds: scan start profile=%s dir=%s", g_world_profile_name,
             g_world_game_dir);
    } else {
        g_world_job_active = false;
        logf("worlds: could not start scan dir=%s", g_world_game_dir);
    }
}

static bool world_start_rescan(void) {
    if (!g_world_game_dir[0]) return false;
    if (world_manager_scan_worlds(g_world_game_dir) == 0) {
        g_world_job_active = true;
        world_manager_snapshot(&g_world_view);
        return true;
    }
    g_world_job_active = false;
    return false;
}

static void poll_world_job(char *status, size_t status_sz, Page *page, int *sel) {
    if (!g_world_job_active) return;
    int t = world_manager_tick();
    world_manager_snapshot(&g_world_view);
    if (t == 0) return;
    if (t == 1) {
        if (g_world_view.message[0])
            snprintf(status, status_sz, "%s", g_world_view.message);
        return;
    }
    g_world_job_active = false;
    world_manager_snapshot(&g_world_view);
    WorldJobOp op = g_world_view.op;
    WorldJobPhase phase = g_world_view.phase;
    logf("worlds: op=%d phase=%d msg=%s", (int)op, (int)phase,
         g_world_view.message);
    if (phase == WORLD_JOB_DONE) {
        if (op == WORLD_OP_SCAN_WORLDS) {
            world_manager_result_worlds(&g_worlds);
            if (*page == P_WORLDS && (*sel < 0 || *sel > g_worlds.count))
                *sel = g_worlds.count > 0 ? g_worlds.count - 1 : 0;
            snprintf(status, status_sz, "%d worlds found", g_worlds.count);
        } else if (op == WORLD_OP_SCAN_BACKUPS) {
            world_manager_result_backups(&g_world_backups);
            if (*page == P_WORLD_BACKUPS &&
                (*sel < 0 || *sel > g_world_backups.count))
                *sel = g_world_backups.count > 0 ? g_world_backups.count - 1 : 0;
            snprintf(status, status_sz, "%d backups found",
                     g_world_backups.count);
        } else if (op == WORLD_OP_BACKUP) {
            snprintf(status, status_sz, "%s",
                     g_world_view.message[0] ? g_world_view.message
                                             : "Backup created");
        } else if (op == WORLD_OP_RESTORE) {
            snprintf(status, status_sz, "%s",
                     g_world_view.message[0] ? g_world_view.message
                                             : "World restored");
            if (*page == P_WORLD_RESTORE) {
                *page = P_WORLDS;
                *sel = 0;
            }
            world_start_rescan();
        } else if (op == WORLD_OP_DELETE) {
            snprintf(status, status_sz, "%s",
                     g_world_view.message[0] ? g_world_view.message
                                             : "World deleted");
            if (*page == P_WORLD_DELETE || *page == P_WORLD_DETAIL) {
                *page = P_WORLDS;
                *sel = 0;
            }
            world_start_rescan();
        }
    } else if (phase == WORLD_JOB_CANCELLED) {
        snprintf(status, status_sz, "%s",
                 g_world_view.message[0] ? g_world_view.message
                                         : "Cancelled.");
    } else {
        snprintf(status, status_sz, "%s",
                 g_world_view.message[0] ? g_world_view.message
                                         : "World operation failed");
    }
}

static ModrinthSnapshot g_modrinth_view;

static int modrinth_row_count(const ModrinthSnapshot *sn,
                              ModrinthProjectType filter, int mode) {
    int rc = (sn && sn->filter == filter) ? sn->result_count : 0;
    int vc = (sn && mode == 1) ? sn->version_count : 0;
    int ic = (sn && mode == 2) ? sn->installed_count : 0;
    if (mode == 1) return 4 + vc + 1;
    if (mode == 2) return 3 + ic + 1;
    return 3 + rc + 1;
}

static void poll_modrinth(char *status, size_t status_sz) {
    int t = modrinth_tick();
    if (t == 0) return;
    modrinth_snapshot(&g_modrinth_view);
    if (t == 1) {
        if (g_modrinth_view.message[0])
            snprintf(status, status_sz, "%s", g_modrinth_view.message);
        return;
    }
    logf("modrinth: final phase=%d msg=%s",
         (int)g_modrinth_view.phase, g_modrinth_view.message);
    if (g_modrinth_view.message[0])
        snprintf(status, status_sz, "%s", g_modrinth_view.message);
}

static bool profiles_sync_and_save(void) {
    bool changed = profiles_sync_installed(&g_profiles, "/data/tessel/versions");
    if (changed) profiles_save(PROFILE_CFG, &g_profiles);
    return changed;
}

static SodiumIrisSupport sodium_iris_profile_state(const LaunchProfile *p,
                                                   char *reason,
                                                   size_t reason_sz) {
    if (!p) {
        if (reason && reason_sz)
            snprintf(reason, reason_sz, "Profile unavailable.");
        return SODIUM_IRIS_UNSUPPORTED_INVALID;
    }
    return sodium_iris_support(p->version, profiles_is_fabric(p), reason,
                               reason_sz);
}

static const char *item_label(Page page, int i, int profile_index, char *buf,
                              size_t sz) {
    if (page == P_CONTROLS_BINDINGS) {
        int profile = g_controls_bind_profile == CTRL_PROFILE_GAME
                          ? CTRL_PROFILE_GAME : CTRL_PROFILE_MENU;
        int na = controls_action_count(profile);
        if (i == 0) {
            snprintf(buf, sz, "Profile: %s",
                     profile == CTRL_PROFILE_MENU ? "Menus" : "In-game");
        } else if (i >= 1 && i <= na) {
            snprintf(buf, sz, "%s", controls_action_label(profile, i - 1));
        } else if (i == na + 1) {
            snprintf(buf, sz, "Reset to default");
        } else {
            snprintf(buf, sz, "Back");
        }
        return buf;
    }
    if (page == P_PROFILE_SODIUM_IRIS) {
        const LaunchProfile *p = (profile_index >= 0 &&
                                  profile_index < g_profiles.count)
                                     ? &g_profiles.items[profile_index] : NULL;
        bool supported = sodium_iris_profile_state(p, NULL, 0) ==
                         SODIUM_IRIS_SUPPORTED;
        if (supported) {
            bool offer_ram = p &&
                sodium_iris_should_offer_ram_raise(p->ram_mb);
            if (offer_ram) {
                if (i == 0)
                    snprintf(buf, sz, "Raise RAM to %d MB + install",
                             SODIUM_IRIS_RAM_MINIMUM);
                else if (i == 1) snprintf(buf, sz, "Install without changing RAM");
                else if (i == 2) snprintf(buf, sz, "Cancel");
                else snprintf(buf, sz, "-");
            } else {
                if (i == 0) snprintf(buf, sz, "Install Sodium + Iris");
                else if (i == 1) snprintf(buf, sz, "Cancel");
                else snprintf(buf, sz, "-");
            }
        } else {
            if (i == 0) snprintf(buf, sz, "Back");
            else snprintf(buf, sz, "-");
        }
        return buf;
    }
    if (page == P_VERSIONS) {
        if (i < g_version_count) {
            snprintf(buf, sz, "%s  (%s)", g_versions[i].id, g_versions[i].type);
        } else {
            snprintf(buf, sz, "Back");
        }
        return buf;
    }
    if (page == P_PROFILES) {
        if (i >= 0 && i < g_profiles.count) {
            snprintf(buf, sz, "%s  (Minecraft %s)",
                     g_profiles.items[i].name, g_profiles.items[i].version);
        } else {
            snprintf(buf, sz, "Back");
        }
        return buf;
    }
    if (page == P_SCREENSHOTS) {
        if (i >= 0 && i < g_shots.count) snprintf(buf, sz, "%s", g_shots.names[i]);
        else snprintf(buf, sz, "Back");
        return buf;
    }
    if (page == P_RESOURCE_PACKS) {
        if (i >= 0 && i < g_resource_packs.count)
            snprintf(buf, sz, "%s%s", g_resource_packs.items[i].name,
                     g_resource_packs.items[i].enabled ? " (enabled)" : "");
        else
            snprintf(buf, sz, "Back");
        return buf;
    }
    if (page == P_SCREENSHOT_VIEW) {
        if (i >= 0 && i < g_shots.count) snprintf(buf, sz, "%s", g_shots.names[i]);
        else snprintf(buf, sz, "Screenshot");
        return buf;
    }
    if (page == P_WORLDS) {
        if (i >= 0 && i < g_worlds.count)
            snprintf(buf, sz, "%s", g_worlds.items[i].display_name);
        else
            snprintf(buf, sz, "Back");
        return buf;
    }
    if (page == P_WORLD_BACKUPS) {
        if (i >= 0 && i < g_world_backups.count)
            snprintf(buf, sz, "%s", g_world_backups.items[i].id);
        else
            snprintf(buf, sz, "Back");
        return buf;
    }
    if (page == P_PROFILE_DETAIL) {
        const LaunchProfile *p = (profile_index >= 0 &&
                                  profile_index < g_profiles.count)
                                     ? &g_profiles.items[profile_index] : NULL;
        int item = profile_detail_row_item(i, p);
        if (item < 0) {
            snprintf(buf, sz, "-");
            return buf;
        }
        if (item == 1 && p) {
            snprintf(buf, sz, "Memory (RAM): %d MB", p->ram_mb);
            return buf;
        }
        if (item == 2 && p) {
            snprintf(buf, sz, "Extra JVM options: %s",
                     p->jvm_args[0] ? p->jvm_args : "none");
            return buf;
        }
        if (item == 9 && p) {
            snprintf(buf, sz, "Profile color: %s",
                     profiles_color_label((int)p->color));
            return buf;
        }
        if (item == 12 && p) {
            int rh = profiles_valid_resolution(p->resolution_h)
                         ? p->resolution_h : PROFILE_RESOLUTION_DEFAULT;
            snprintf(buf, sz, "Resolution: %s",
                     profiles_resolution_label(rh));
            return buf;
        }
        if (item == 13 && p) {
            int b = profiles_valid_graphics_backend((int)p->graphics_backend)
                        ? (int)p->graphics_backend : PROFILE_GRAPHICS_VULKAN;
            snprintf(buf, sz, "Graphics backend: %s",
                     profiles_graphics_backend_label(b));
            return buf;
        }
        if (item == 14 && p) {
            int perf = profiles_valid_performance((int)p->performance)
                           ? (int)p->performance : PROFILE_PERF_BALANCED;
            snprintf(buf, sz, "Performance: %s",
                     profiles_performance_label(perf));
            return buf;
        }
        if (item == 15 && p) {
            int enabled = profiles_valid_online_skins((int)p->online_skins)
                              ? (int)p->online_skins : 0;
            snprintf(buf, sz, "Online skins (needs internet): %s",
                     profiles_online_skins_label(enabled));
            return buf;
        }
        if (item == 16 && p) {
            int enabled = profiles_valid_native_controller(
                              (int)p->native_controller)
                              ? (int)p->native_controller : 0;
            snprintf(buf, sz, "Native controller (mods): %s",
                     enabled ? "On (Experimental)" : "Off (default)");
            return buf;
        }
        return PROFILE_DETAIL_ITEMS[item].label;
    }
    if (i < 0 || i >= PAGE_NITEMS[page]) {
        snprintf(buf, sz, "-");
        return buf;
    }
    return PAGE_ITEMS[page][i].label;
}

struct Input {
    int fd;
    OrbisPadData d;
    uint32_t prev;
    uint64_t dpadNextMs;
    int dpadDir;
    std::atomic<int> stick_y;
    int stickDir;
    uint64_t stickNextMs;
    int nav;
    bool cross;
    bool circle;
    bool square;

    // Raw state from the polling thread.
    int raw_nav;
    bool raw_cross;
    bool raw_circle;
    bool raw_square;

    // Queued events drained by the UI loop so fast taps are not lost if a
    // frame takes longer than the gap between press and release.
    static const int QN = 64;
    int q[QN];
    int qh, qn;
    std::mutex qlock;
    std::atomic<bool> stop_flag;
    std::thread worker;

    void init() {
        fd = -1;
        memset(&d, 0, sizeof(d));
        prev = 0;
        dpadNextMs = 0;
        dpadDir = 0;
        stick_y.store(128);
        stickDir = 0;
        stickNextMs = 0;
        nav = 0;
        cross = circle = square = false;
        raw_nav = 0;
        raw_cross = raw_circle = raw_square = false;
        qh = qn = 0;
        stop_flag.store(false);
    }

    void poll_once() {
        raw_nav = 0;
        raw_cross = raw_circle = raw_square = false;
        if (fd < 0) {
            stick_y.store(128);
            prev = 0;
            dpadDir = 0;
            dpadNextMs = 0;
            return;
        }
        if (scePadReadState(fd, &d) < 0) {
            stick_y.store(128);
            prev = 0;
            dpadDir = 0;
            dpadNextMs = 0;
            return;
        }
        stick_y.store((int)d.leftStick.y);

        uint32_t pressed = d.buttons & ~prev;
        prev = d.buttons;

        bool upHeld = (d.buttons & ORBIS_PAD_BUTTON_UP) != 0;
        bool downHeld = (d.buttons & ORBIS_PAD_BUTTON_DOWN) != 0;
        int heldDir = (upHeld && !downHeld) ? -1 : ((downHeld && !upHeld) ? 1 : 0);
        uint64_t now_ms = mono_ms();

        if (pressed & ORBIS_PAD_BUTTON_UP) {
            raw_nav = -1;
            dpadDir = -1;
            dpadNextMs = now_ms + DPAD_REPEAT_DELAY_MS;
        } else if (pressed & ORBIS_PAD_BUTTON_DOWN) {
            raw_nav = 1;
            dpadDir = 1;
            dpadNextMs = now_ms + DPAD_REPEAT_DELAY_MS;
        } else if (heldDir != 0) {
            if (heldDir != dpadDir) {
                dpadDir = heldDir;
                dpadNextMs = now_ms + DPAD_REPEAT_DELAY_MS;
            } else if (now_ms >= dpadNextMs) {
                if (raw_nav == 0) raw_nav = heldDir;
                dpadNextMs = now_ms + DPAD_REPEAT_INTERVAL_MS;
            }
        } else {
            dpadDir = 0;
            dpadNextMs = 0;
        }

        raw_cross = (pressed & ORBIS_PAD_BUTTON_CROSS) != 0;
        raw_circle = (pressed & ORBIS_PAD_BUTTON_CIRCLE) != 0;
        raw_square = (pressed & ORBIS_PAD_BUTTON_SQUARE) != 0;
    }

    void run() {
        while (!stop_flag.load(std::memory_order_relaxed)) {
            poll_once();
            if (raw_nav != 0 || raw_cross || raw_circle || raw_square) {
                std::lock_guard<std::mutex> lk(qlock);
                if (raw_nav != 0 && qn < QN) {
                    q[(qh + qn) % QN] = raw_nav;
                    qn++;
                }
                if (raw_cross && qn < QN) {
                    q[(qh + qn) % QN] = 2;
                    qn++;
                }
                if (raw_circle && qn < QN) {
                    q[(qh + qn) % QN] = 3;
                    qn++;
                }
                if (raw_square && qn < QN) {
                    q[(qh + qn) % QN] = 4;
                    qn++;
                }
            }
            sceKernelUsleep(4000);
        }
    }

    void start() {
        if (fd < 0) return;
        stop_flag.store(false);
        worker = std::thread(&Input::run, this);
    }

    void stop() {
        stop_flag.store(true);
        if (worker.joinable()) worker.join();
    }

    void poll() {
        nav = 0;
        cross = circle = square = false;
        std::lock_guard<std::mutex> lk(qlock);
        while (qn > 0) {
            int e = q[qh];
            qh = (qh + 1) % QN;
            qn--;
            if (e == -1 || e == 1) nav += e;
            else if (e == 2) cross = true;
            else if (e == 3) circle = true;
            else if (e == 4) square = true;
        }

        // Left stick is sampled once per UI frame (not queued by the polling
        // thread), so slow frames can never accumulate several moves at once.
        int y = stick_y.load(std::memory_order_relaxed) - 128;
        int dir = stickDir;
        if (dir != 0 && dir * y <= STICK_RELEASE_DEADZONE) dir = 0;
        if (dir == 0) {
            if (y < -STICK_ACTIVATE_DEADZONE) dir = -1;
            else if (y > STICK_ACTIVATE_DEADZONE) dir = 1;
        }
        bool stick_fire = false;
        if (dir != 0) {
            uint64_t now = mono_ms();
            if (dir != stickDir) {
                stickDir = dir;
                stickNextMs = now + STICK_REPEAT_DELAY_MS;
                stick_fire = true;
            } else if (now >= stickNextMs) {
                stickNextMs = now + STICK_REPEAT_INTERVAL_MS;
                stick_fire = true;
            }
        } else {
            stickDir = 0;
            stickNextMs = 0;
        }
        if (nav == 0 && stick_fire) nav = dir;
    }
};

enum ImePurpose {
    IME_NONE = 0,
    IME_OFFLINE_RENAME,
    IME_PROFILE_RENAME,
    IME_PROFILE_JVM,
    IME_MODRINTH_SEARCH,
};

// Stop the pad polling thread and wait for buttons to be released before a
// modal system IME dialog. Returns the last raw button mask for reset.
static uint32_t input_stop_for_ime(Input *in) {
    in->stop();
    OrbisPadData pd;
    memset(&pd, 0, sizeof(pd));
    if (in->fd >= 0) {
        for (int tries = 0; tries < 120; tries++) {
            if (scePadReadState(in->fd, &pd) < 0) {
                memset(&pd, 0, sizeof(pd));
                break;
            }
            uint32_t mask = ORBIS_PAD_BUTTON_CROSS | ORBIS_PAD_BUTTON_CIRCLE |
                            ORBIS_PAD_BUTTON_SQUARE |
                            ORBIS_PAD_BUTTON_UP | ORBIS_PAD_BUTTON_DOWN;
            if ((pd.buttons & mask) == 0) break;
            sceKernelUsleep(10000);
        }
    }
    return pd.buttons;
}

static void input_restart_after_dialog(Input *in, uint32_t prev_buttons) {
    in->prev = prev_buttons;
    in->qh = in->qn = 0;
    in->nav = 0;
    in->cross = in->circle = in->square = false;
    in->stickDir = 0;
    in->stickNextMs = 0;
    in->stick_y.store(128);
    in->start();
}

static void input_reset_after_dialog(Input *in) {
    OrbisPadData pd;
    memset(&pd, 0, sizeof(pd));
    if (in->fd >= 0 && scePadReadState(in->fd, &pd) < 0)
        memset(&pd, 0, sizeof(pd));
    input_restart_after_dialog(in, pd.buttons);
}

static const char NET_TEST_URL[] =
    "https://piston-meta.mojang.com/mc/game/version_manifest_v2.json";

static void start_net_test(char *status, size_t status_sz) {
    if (g_net_active) {
        snprintf(status, status_sz, "Testing network...");
        return;
    }
    g_net_job.poll();
    if (g_net_job.active()) {
        snprintf(status, status_sz, "Testing network...");
        return;
    }
    g_net_rc = -1;
    g_net_result[0] = '\0';
    g_net_active = true;
    snprintf(status, status_sz, "Testing network...");
    logf("net test -> %s", NET_TEST_URL);
    if (!g_net_job.start([](AsyncJob &job, uint64_t gen) {
            (void)job;
            (void)gen;
            int st = 0, err = 0;
            size_t bytes = 0;
            int rc = http_get(NET_TEST_URL, "/data/tessel/net_test.json",
                              &st, &bytes, &err);
            g_net_rc = rc;
            if (rc == 0) {
                snprintf(g_net_result, sizeof(g_net_result),
                         "Network OK - HTTP %d, %u bytes", st, (unsigned)bytes);
            } else {
                snprintf(g_net_result, sizeof(g_net_result),
                         "Network FAIL - HTTP %d, err 0x%08x, %u bytes",
                         st, (unsigned)err, (unsigned)bytes);
            }
        })) {
        g_net_active = false;
        snprintf(status, status_sz, "Network FAIL - could not start test");
    }
}

static void poll_net_test(char *status, size_t status_sz) {
    if (!g_net_active) return;
    g_net_job.poll();
    if (g_net_job.running()) return;
    g_net_active = false;
    snprintf(status, status_sz, "%s", g_net_result);
    logf("net test rc=%d %s", g_net_rc, g_net_result);
}

// Reads a small text file (used for asset index metadata).
static bool read_small_text_path(const char *path, size_t max_bytes,
                                 std::string *out) {
    out->clear();
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return false; }
    long n = ftell(f);
    if (n <= 0 || (size_t)n > max_bytes ||
        (size_t)n >= (size_t)~0u / 2 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return false;
    }
    out->resize((size_t)n);
    size_t got = fread(&(*out)[0], 1, (size_t)n, f);
    bool read_ok = !ferror(f);
    fclose(f);
    if (!read_ok || got != (size_t)n) {
        out->clear();
        return false;
    }
    return true;
}

// Reads the raw version JSON from /data/tessel/versions/<id>/<id>.json.
static bool read_version_json_text(const char *version_id, std::string *out) {
    out->clear();
    char path[384];
    snprintf(path, sizeof(path), "/data/tessel/versions/%s/%s.json", version_id, version_id);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0 || n > 4 * 1024 * 1024) {
        fclose(f);
        return false;
    }
    out->resize((size_t)n);
    size_t got = fread(&(*out)[0], 1, (size_t)n, f);
    fclose(f);
    if (got != (size_t)n) {
        out->clear();
        return false;
    }
    return true;
}

// Reads assetIndex.id or LWJGL version from
// /data/tessel/versions/<id>/<id>.json.
static bool read_version_json_field(const char *version_id, bool want_lwjgl,
                                    char *out, size_t sz) {
    std::string text;
    if (!read_version_json_text(version_id, &text)) return false;
    return want_lwjgl ? version_lwjgl_version(text.c_str(), out, sz)
                      : version_asset_index_id(text.c_str(), out, sz);
}

static bool read_asset_index(const char *version_id, char *out, size_t sz) {
    return read_version_json_field(version_id, false, out, sz);
}

enum NativePreflightState {
    NATIVE_PREFLIGHT_OK = 0,
    NATIVE_PREFLIGHT_NEEDS_JSON,
    NATIVE_PREFLIGHT_UNSUPPORTED,
    NATIVE_PREFLIGHT_MISSING_FILES
};

struct NativePreflight {
    NativePreflightState state;
    McNativeClassification info;
    char dir[256];
    char status[160];
    char detail[256];
};

static bool native_preflight_refused(const NativePreflight &pf) {
    return pf.state == NATIVE_PREFLIGHT_UNSUPPORTED ||
           pf.state == NATIVE_PREFLIGHT_MISSING_FILES;
}

// Classifies an installed/cached version JSON and verifies its native set is
// present. Missing version JSON is not a refusal (the download path will fetch
// and classify the metadata first).
static NativePreflight native_preflight_version(const char *version_id) {
    NativePreflight pf;
    memset(&pf, 0, sizeof(pf));
    pf.state = NATIVE_PREFLIGHT_NEEDS_JSON;
    pf.info.plan = MC_NATIVE_UNSUPPORTED_UNKNOWN;
    if (!version_id || !version_id[0]) {
        snprintf(pf.status, sizeof(pf.status), "Play: no version selected");
        snprintf(pf.detail, sizeof(pf.detail), "version id missing");
        return pf;
    }
    std::string json;
    if (!read_version_json_text(version_id, &json)) {
        snprintf(pf.detail, sizeof(pf.detail),
                 "version=%s version JSON not downloaded yet", version_id);
        return pf;
    }
    (void)version_native_classify(json.c_str(), &pf.info);
    if (!mc_native_plan_supported(pf.info.plan)) {
        pf.state = NATIVE_PREFLIGHT_UNSUPPORTED;
        mc_native_unsupported_status(version_id, &pf.info, pf.status,
                                     sizeof(pf.status));
        snprintf(pf.detail, sizeof(pf.detail),
                 "version=%s plan=%s lwjgl=%s window=%s", version_id,
                 mc_native_plan_name(pf.info.plan),
                 pf.info.lwjgl_version[0] ? pf.info.lwjgl_version : "none",
                 pf.info.windowing[0] ? pf.info.windowing : "none");
        return pf;
    }
    char missing[128] = "";
    if (!mc_native_plan_dir(pf.info.plan, "/data/tessel/natives", pf.dir,
                            sizeof(pf.dir)) ||
        !natives_set_ready("/data/tessel/natives", pf.info.plan, missing,
                           sizeof(missing))) {
        pf.state = NATIVE_PREFLIGHT_MISSING_FILES;
        snprintf(pf.status, sizeof(pf.status),
                 "Minecraft %.60s native files are missing - reinstall package",
                 version_id);
        snprintf(pf.detail, sizeof(pf.detail),
                 "version=%s plan=%s dir=%.120s missing=%.80s", version_id,
                 mc_native_plan_name(pf.info.plan),
                 pf.dir[0] ? pf.dir : "?", missing[0] ? missing : "?");
        return pf;
    }
    pf.state = NATIVE_PREFLIGHT_OK;
    snprintf(pf.detail, sizeof(pf.detail),
             "version=%s plan=%s lwjgl=%s window=%s dir=%s", version_id,
             mc_native_plan_name(pf.info.plan),
             pf.info.lwjgl_version[0] ? pf.info.lwjgl_version : "none",
             pf.info.windowing[0] ? pf.info.windowing : "none", pf.dir);
    return pf;
}

struct ResolvedNativeSet {
    McNativeClassification info;
    char dir[256];
};

// Resolves the native directory for a version from its parsed metadata. Never
// falls back to the modern SDL3 set for unsupported plans or missing files.
static bool resolve_native_set(const char *version_id, ResolvedNativeSet *out,
                               char *err, size_t err_sz) {
    if (!version_id || !out || !err || err_sz == 0) return false;
    memset(out, 0, sizeof(*out));
    out->info.plan = MC_NATIVE_UNSUPPORTED_UNKNOWN;
    err[0] = '\0';
    std::string json;
    if (!read_version_json_text(version_id, &json)) {
        snprintf(err, err_sz, "version JSON missing");
        return false;
    }
    (void)version_native_classify(json.c_str(), &out->info);
    if (!mc_native_plan_supported(out->info.plan)) {
        mc_native_unsupported_status(version_id, &out->info, err, err_sz);
        return false;
    }
    if (!mc_native_plan_dir(out->info.plan, "/data/tessel/natives", out->dir,
                            sizeof(out->dir))) {
        snprintf(err, err_sz, "native set path unavailable");
        return false;
    }
    char missing[128] = "";
    if (!natives_set_ready("/data/tessel/natives", out->info.plan, missing,
                           sizeof(missing))) {
        snprintf(err, err_sz,
                 "Minecraft %.60s native files are missing - reinstall package",
                 version_id);
        logf("native: %s incomplete plan=%s dir=%s missing=%s", version_id,
             mc_native_plan_name(out->info.plan), out->dir,
             missing[0] ? missing : "?");
        return false;
    }
    return true;
}

static bool prepare_launch(const LaunchProfile *profile, const McAccount *acct,
                           bool offline, bool online_skins,
                           McLaunchSpec *spec, char *err,
                           size_t err_sz, bool *options_failed) {
    if (options_failed) *options_failed = false;
    if (!profile || !profile->version[0]) {
        snprintf(err, err_sz, "no launch profile selected");
        return false;
    }
    const char *version_id = profile->version;
    const char *libs_dir = "/data/tessel/libraries";
    char assets_dir_buf[256];
    snprintf(assets_dir_buf, sizeof(assets_dir_buf), "/data/tessel/assets");
    const char *assets_dir = assets_dir_buf;
    ResolvedNativeSet native_set;
    if (!resolve_native_set(version_id, &native_set, err, err_sz))
        return false;
    const char *natives_dir = native_set.dir;
    const char *tmp_dir = "/data/tessel/tmp";
    logf("play: %s native plan=%s lwjgl=%s window=%s dir=%s", version_id,
         mc_native_plan_name(native_set.info.plan),
         native_set.info.lwjgl_version[0] ? native_set.info.lwjgl_version : "none",
         native_set.info.windowing[0] ? native_set.info.windowing : "none",
         natives_dir);

    char game_dir[256];
    if (!profiles_game_dir(profile, game_dir, sizeof(game_dir))) {
        snprintf(err, err_sz, "profile game folder path invalid");
        return false;
    }

    char version_json[384], client_jar[384];
    snprintf(version_json, sizeof(version_json), "/data/tessel/versions/%s/%s.json",
             version_id, version_id);
    snprintf(client_jar, sizeof(client_jar), "/data/tessel/versions/%s/client.jar", version_id);
    std::string cp_str;
    if (!mc_classpath_build_version(libs_dir, version_json, client_jar, &cp_str, err, err_sz))
        return false;

    FabricProfile fabric_profile;
    bool is_fabric = profiles_is_fabric(profile);
    if (is_fabric) {
        if (!fabric_load_profile(version_id, profile->fabric_loader, &fabric_profile,
                                 err, err_sz))
            return false;
        for (int i = 0; i < fabric_profile.n_libs; i++) {
            char fp[700];
            if (!fabric_library_full_path(version_id, profile->fabric_loader,
                                          fabric_profile.libs[i].path, fp,
                                          sizeof(fp))) {
                snprintf(err, err_sz, "Fabric library path invalid");
                return false;
            }
            long long actual = 0;
            if (!tessel_is_regular(fp) || !tessel_file_size(fp, &actual)) {
                snprintf(err, err_sz, "Fabric library missing; reinstall Fabric");
                return false;
            }
            if (fabric_profile.libs[i].size > 0 &&
                actual != fabric_profile.libs[i].size) {
                snprintf(err, err_sz, "Fabric library incomplete; reinstall Fabric");
                return false;
            }
            cp_str.push_back(':');
            cp_str.append(fp);
        }
    }

    char ai_buf[64];
    const char *asset_index = read_asset_index(version_id, ai_buf, sizeof(ai_buf)) ? ai_buf : NULL;
    bool is_lwjgl2 = native_set.info.plan == MC_NATIVE_LWJGL2;
    std::string asset_index_text;
    McLaunchMetadata legacy_meta;
    memset(&legacy_meta, 0, sizeof(legacy_meta));
    if (is_lwjgl2) {
        if (!asset_index || !asset_index[0]) {
            snprintf(err, err_sz, "version asset index missing; reinstall version");
            return false;
        }
        char index_path[640];
        snprintf(index_path, sizeof(index_path), "/data/tessel/assets/indexes/%s.json",
                 asset_index);
        if (!read_small_text_path(index_path, 4 * 1024 * 1024, &asset_index_text)) {
            snprintf(err, err_sz, "asset index missing; install version first");
            return false;
        }
        bool virtual_assets = false;
        if (!version_asset_index_virtual(asset_index_text.c_str(),
                                         &virtual_assets)) {
            snprintf(err, err_sz, "asset index invalid; reinstall version");
            return false;
        }
        if (!mc_launch_assets_dir("/data/tessel/assets", asset_index,
                                  virtual_assets, assets_dir_buf,
                                  sizeof(assets_dir_buf))) {
            snprintf(err, err_sz, "assets directory path invalid");
            return false;
        }
        if (!tessel_is_dir(assets_dir_buf)) {
            snprintf(err, err_sz, "assets directory missing; install version first");
            return false;
        }
        std::string vjson_text;
        if (!read_version_json_text(version_id, &vjson_text) ||
            !version_launch_metadata_parse(vjson_text.c_str(), &legacy_meta)) {
            snprintf(err, err_sz, "version launch metadata invalid");
            return false;
        }
    }
    char perr[160] = "";
    if (!profile_perms_ensure_dir("/data/tessel", game_dir, NULL, perr,
                                  sizeof(perr))) {
        snprintf(err, err_sz, "could not create profile game folder: %s",
                 perr[0] ? perr : "invalid path");
        logf("play: %s", err);
        return false;
    }
    static const char *const PROFILE_SUBDIRS[] = {
        "mods", "resourcepacks", "shaderpacks", "saves",
        "screenshots", "config", "logs",
    };
    for (size_t i = 0;
         i < sizeof(PROFILE_SUBDIRS) / sizeof(PROFILE_SUBDIRS[0]); i++) {
        if (!profile_perms_ensure_dir("/data/tessel", game_dir,
                                      PROFILE_SUBDIRS[i], perr, sizeof(perr))) {
            snprintf(err, err_sz, "could not create profile %s folder: %s",
                     PROFILE_SUBDIRS[i], perr[0] ? perr : "invalid path");
            logf("play: %s", err);
            return false;
        }
    }
    if (is_lwjgl2 && asset_index &&
        mc_version_is_pre_1_6_release(version_id)) {
        char rerr[200] = "";
        if (!mc_install_profile_resources_prepare(
                "/data/tessel", game_dir, asset_index,
                asset_index_text.c_str(), rerr, sizeof(rerr))) {
            snprintf(err, err_sz, "could not prepare legacy resources: %s",
                     rerr[0] ? rerr : "asset tree not ready");
            logf("play: %s", err);
            return false;
        }
    }
    char l4j_err[192] = "";
    bool legacy4j_present = legacy4j_installed(game_dir);
    int l4j_res = legacy4j_disable_save_cache("/data/tessel", game_dir,
                                              l4j_err, sizeof(l4j_err));
    if (l4j_res == LEGACY4J_SAVECACHE_CREATED)
        logf("legacy4j: created config with saveCache=false for %s",
             profile->name);
    else if (l4j_res == LEGACY4J_SAVECACHE_UPDATED)
        logf("legacy4j: disabled saveCache for %s", profile->name);
    else if (l4j_res == LEGACY4J_SAVECACHE_UNCHANGED)
        logf("legacy4j: saveCache already false for %s", profile->name);
    else if (l4j_res == LEGACY4J_SAVECACHE_ERROR)
        logf("legacy4j: saveCache config failed for %s: %s", profile->name,
             l4j_err[0] ? l4j_err : "unknown error");

    char opt_path[320];
    char opt_err[192] = "";
    bool options_ok = true;
    if (!profile_perms_prepare_file("/data/tessel", game_dir, "options.txt",
                                    opt_path, sizeof(opt_path), perr,
                                    sizeof(perr))) {
        snprintf(opt_err, sizeof(opt_err), "profile options path invalid: %s",
                 perr[0] ? perr : "invalid path");
        options_ok = false;
    } else if (strncmp(opt_path, game_dir, strlen(game_dir)) != 0 ||
               opt_path[strlen(game_dir)] != '/') {
        snprintf(opt_err, sizeof(opt_err),
                 "options path is outside game folder");
        options_ok = false;
    } else if (!mc_options_apply_perf(
                   opt_path, opt_err, sizeof(opt_err), native_set.info.plan,
                   version_id, profile->graphics_backend,
                   (int)profile->performance)) {
        options_ok = false;
    }
    if (options_ok) {
        McOptionsPerfWritten vals;
        if (mc_options_perf_written(version_id, &vals,
                                    (int)profile->performance)) {
            logf("options patch: profile=%s gameDir=%s renderDistance=%s simulationDistance=%s",
                 profile->name, game_dir, vals.render_value, vals.sim_value);
        } else {
            options_ok = false;
            snprintf(opt_err, sizeof(opt_err), "options values unavailable");
        }
    }
    if (!options_ok) {
        if (options_failed) *options_failed = true;
        logf("options patch: profile=%s gameDir=%s failed: %s",
             profile->name, game_dir, opt_err[0] ? opt_err : "unknown error");
    }
    if (is_lwjgl2) {
        std::string unsealed_cp;
        if (!mc_lwjgl2_unseal_classpath(cp_str.c_str(), tmp_dir, &unsealed_cp,
                                        err, err_sz)) {
            logf("play: lwjgl2 classpath prepare failed: %s", err);
            return false;
        }
        if (unsealed_cp != cp_str) {
            logf("play: lwjgl2 unsealed classpath copy ready");
            cp_str.swap(unsealed_cp);
        }
        if (!mc_launch_spec_lwjgl2(acct, version_id, asset_index, cp_str.c_str(),
                                   game_dir, assets_dir, natives_dir, tmp_dir,
                                   &legacy_meta, spec, offline, profile->ram_mb,
                                   profile->jvm_args, err, err_sz))
            return false;
    } else {
        mc_launch_spec(acct, version_id, asset_index, cp_str.c_str(),
                       game_dir, assets_dir, natives_dir, tmp_dir, spec, offline,
                       profile->ram_mb, profile->jvm_args,
                       profile->graphics_backend, online_skins ? 1 : 0);
        if (offline && online_skins)
            logf("play: online skins enabled for %s (offlineDeveloperMode omitted)",
                 version_id);
    }
    if (is_fabric) {
        spec->main_class = fabric_profile.main_class;
        for (int i = 0; i < fabric_profile.n_jvm_args; i++)
            spec->jvm_opts.push_back(fabric_profile.jvm_args[i]);
        logf("fabric: launching mainClass=%s loader=%s libs=%d",
             fabric_profile.main_class, profile->fabric_loader,
             fabric_profile.n_libs);
    }
    int resolution_h = profiles_valid_resolution(profile->resolution_h)
                           ? profile->resolution_h : PROFILE_RESOLUTION_DEFAULT;
    int resolution_w = profiles_resolution_width(resolution_h);
    if (!mc_launch_apply_resolution(spec, resolution_w, resolution_h))
        logf("play: could not apply profile resolution");
    char resolution_dims[32];
    snprintf(resolution_dims, sizeof(resolution_dims), "%dx%d",
             resolution_w, resolution_h);
    bool lwjgl3 = mc_native_plan_uses_lwjgl3(native_set.info.plan);
    bool modern_sdl = native_set.info.plan == MC_NATIVE_MODERN_SDL;
    if (lwjgl3) {
        setenv("TESSEL_DEFAULT_RESOLUTION", resolution_dims, 1);
        setenv("ORBIS_EGL_MODE", resolution_dims, 1);
        setenv("TESSEL_SDL_WINDOW_SIZE", "1", 1);
        if (modern_sdl)
            setenv("TESSEL_SDL_RESOLUTION_MODES", "1", 1);
        else
            unsetenv("TESSEL_SDL_RESOLUTION_MODES");
    } else {
        unsetenv("TESSEL_DEFAULT_RESOLUTION");
        unsetenv("ORBIS_EGL_MODE");
        unsetenv("TESSEL_SDL_WINDOW_SIZE");
        unsetenv("TESSEL_SDL_RESOLUTION_MODES");
    }
    bool native_pad = profile->native_controller == 1 &&
                      mc_version_id_supports_native_controller(version_id);
    write_launch_env(lwjgl3, resolution_w, resolution_h, modern_sdl,
                     native_pad, legacy4j_present);
    logf("play: resolution=%dx%d", resolution_w, resolution_h);
    if (legacy4j_present)
        logf("play: legacy4j fullscreen fix enabled for %s", version_id);
    if (native_pad)
        logf("play: native controller enabled for %s (requires a controller mod in game)",
             version_id);
    else if (profile->native_controller == 1)
        logf("play: native controller ignored for unsupported version %s",
             version_id);
    return true;
}

static int run_jvm(const McLaunchSpec *spec, const char *game_dir, char *err, size_t err_sz) {
    // Optional per-launch extra JVM options for tuning without rebuilding the pkg.
    std::vector<std::string> extra_opts;
    FILE *ef = fopen("/data/tessel/jvm_extra.txt", "rb");
    if (ef) {
        char line[512];
        while (fgets(line, sizeof(line), ef)) {
            char *p = line;
            while (*p == ' ' || *p == '\t') p++;
            size_t n = strlen(p);
            while (n > 0 && (p[n - 1] == '\n' || p[n - 1] == '\r' ||
                             p[n - 1] == ' ' || p[n - 1] == '\t'))
                p[--n] = '\0';
            if (n == 0 || p[0] == '#') continue;
            extra_opts.push_back(p);
        }
        fclose(ef);
    }

    std::vector<const char *> jvm_opts;
    jvm_opts.reserve(spec->jvm_opts.size() + extra_opts.size());
    for (const auto &a : spec->jvm_opts) jvm_opts.push_back(a.c_str());
    for (const auto &a : extra_opts) jvm_opts.push_back(a.c_str());

    std::vector<char *> jargv;
    jargv.reserve(spec->game_args.size());
    for (const auto &a : spec->game_args) jargv.push_back(const_cast<char *>(a.c_str()));

    const char *main_class = spec->main_class.empty()
        ? "net.minecraft.client.main.Main" : spec->main_class.c_str();
    return jvm_run("/data/tessel/jre/25", game_dir, "/data/tessel/tmp",
                   main_class,
                   jvm_opts.data(), (int)jvm_opts.size(),
                   jargv.data(), (int)jargv.size(), err, (int)err_sz);
}

// Cancel and join every background worker before loading account/profile files
// or tearing down Scene2D for the JVM. Stop may wait for an in-flight network
// call to hit its HTTP timeout; workers never outlive the launcher UI.
static void stop_all_background_jobs(void) {
    g_manifest_job.stop();
    g_download_job.stop();
    g_check_job.stop();
    g_net_job.stop();
    g_online_skins_checker.stop();
    g_online_skins_pending_launch = false;
    g_online_skins_pending_offline = false;
    g_online_skins_pending_version[0] = '\0';
    g_update_checker.stop();
    g_update_check_manual = false;
    g_update_ui.busy = false;
    g_update_ui.manual = false;
    g_update_ui.phase = UPDATE_CHECK_IDLE;
    memset(&g_update_ui.result, 0, sizeof(g_update_ui.result));
    g_manifest_active = false;
    g_download_active = false;
    g_check_active = false;
    g_net_active = false;
    g_pending_manifest_play = false;
    install_stop();
    mc_install_verify_stop();
    fabric_stop();
    fabric_api_stop();
    modrinth_stop();
    memset(&g_modrinth_view, 0, sizeof(g_modrinth_view));
    g_shot_job.stop();
    g_shot_job_token = 0;
    g_shot_want_token = ++g_shot_next_token;
    screenshot_image_clear(&g_shot_result);
    screenshot_image_clear(&g_shot_image);
    g_shot_want[0] = '\0';
    g_shot_loading = false;
    world_manager_stop();
    g_world_job_active = false;
    world_manager_snapshot(&g_world_view);
    auth_shutdown();
}

static int crash_collect_literals(const AuthStatus *a, const char *out[4]) {
    int n = 0;
    if (!a || !out) return 0;
    if (a->profile_id[0]) out[n++] = a->profile_id;
    if (a->profile_name[0]) out[n++] = a->profile_name;
    if (a->offline_name[0]) out[n++] = a->offline_name;
    return n;
}

static bool crash_load_for_ui(const char *game_dir, const char *profile,
                              const char *version, const char *error,
                              const char *prev_crash, const AuthStatus *auth,
                              CrashReportView *out,
                              const char *hs_err_dir = NULL,
                              const char *prev_hs_err = NULL,
                              bool normal_jvm_exit = false) {
    const char *lits[4];
    int n = crash_collect_literals(auth, lits);
    std::string summary = overrides_summary(g_overrides);
    const char *ov = g_overrides.any() ? summary.c_str() : NULL;
    bool loaded = crash_report_load(game_dir, profile, version, error,
                                    prev_crash, lits, n, out, ov, hs_err_dir,
                                    prev_hs_err, normal_jvm_exit);
    if (out) {
        if (!crash_build_issue_url(out, TESSEL_VERSION, g_crash_issue_url,
                                   sizeof(g_crash_issue_url), ov))
            snprintf(g_crash_issue_url, sizeof(g_crash_issue_url), "%s",
                     BUG_REPORT_URL);
    }
    return loaded;
}

static void update_check_start_quiet(void) {
    if (!g_update_check_settings.quiet_check) return;
    g_update_check_manual = false;
    if (!g_update_checker.start(TESSEL_VERSION)) {
        logf("update: quiet startup check could not start");
        return;
    }
    g_update_ui.busy = true;
    g_update_ui.manual = false;
    g_update_ui.phase = UPDATE_CHECK_RUNNING;
    memset(&g_update_ui.result, 0, sizeof(g_update_ui.result));
    snprintf(g_update_ui.result.current_version,
             sizeof(g_update_ui.result.current_version), "%s", TESSEL_VERSION);
    logf("update: quiet startup check started for %s", TESSEL_VERSION);
}

static void update_check_begin_manual(char *status, size_t status_sz) {
    g_update_check_manual = true;
    if (g_update_checker.busy()) {
        g_update_ui.busy = true;
        g_update_ui.manual = true;
        g_update_ui.phase = UPDATE_CHECK_RUNNING;
        snprintf(status, status_sz, "Checking for updates...");
        logf("update: manual check requested while check active");
        return;
    }
    if (!g_update_checker.start(TESSEL_VERSION)) {
        g_update_ui.busy = false;
        g_update_ui.manual = true;
        g_update_ui.phase = UPDATE_CHECK_FAILED;
        memset(&g_update_ui.result, 0, sizeof(g_update_ui.result));
        snprintf(g_update_ui.result.current_version,
                 sizeof(g_update_ui.result.current_version), "%s", TESSEL_VERSION);
        snprintf(status, status_sz,
                 "Update check failed - check your connection.");
        logf("update: manual check could not start");
        return;
    }
    g_update_ui.busy = true;
    g_update_ui.manual = true;
    g_update_ui.phase = UPDATE_CHECK_RUNNING;
    memset(&g_update_ui.result, 0, sizeof(g_update_ui.result));
    snprintf(g_update_ui.result.current_version,
             sizeof(g_update_ui.result.current_version), "%s", TESSEL_VERSION);
    snprintf(status, status_sz, "Checking for updates...");
    logf("update: manual check started for %s", TESSEL_VERSION);
}

static void poll_update_check(char *status, size_t status_sz) {
    int t = g_update_checker.tick();
    if (t == 1) {
        g_update_ui.busy = true;
        return;
    }
    if (t != 2) {
        if (!g_update_checker.busy()) g_update_ui.busy = false;
        return;
    }
    g_update_ui.busy = false;
    UpdateCheckPhase ph = g_update_checker.phase();
    g_update_checker.snapshot(&g_update_ui.result);
    bool manual = g_update_check_manual;
    g_update_check_manual = false;
    g_update_ui.manual = manual;
    g_update_ui.phase = ph;
    const char *current = g_update_ui.result.current_version[0]
                              ? g_update_ui.result.current_version
                              : TESSEL_VERSION;
    if (ph == UPDATE_CHECK_AVAILABLE) {
        const char *latest = g_update_ui.result.latest_version[0]
                                 ? g_update_ui.result.latest_version
                                 : "new";
        const char *url = g_update_ui.result.release_url;
        if (url[0])
            snprintf(status, status_sz,
                     "Update available: Tessel %s - %s", latest, url);
        else
            snprintf(status, status_sz,
                     "Update available: Tessel %s - Settings > Check for updates",
                     latest);
        logf("update: Tessel %s is available (installed %s)", latest, current);
    } else if (manual) {
        if (ph == UPDATE_CHECK_UP_TO_DATE) {
            snprintf(status, status_sz, "Update check: Tessel %s is up to date",
                     current);
            logf("update: manual check up to date (%s)", current);
        } else if (ph == UPDATE_CHECK_CANCELLED) {
            snprintf(status, status_sz, "Update check cancelled.");
            logf("update: manual check cancelled");
        } else {
            snprintf(status, status_sz,
                     "Update check failed - check your connection.");
            logf("update: manual check failed");
        }
    } else if (ph == UPDATE_CHECK_UP_TO_DATE) {
        logf("update: quiet check up to date (%s)", current);
    } else {
        // Quiet startup failures/cancellations stay silent in the UI.
        g_update_ui.phase = UPDATE_CHECK_IDLE;
        memset(&g_update_ui.result, 0, sizeof(g_update_ui.result));
        logf("update: quiet check did not complete (silent)");
    }
}

static void launch_profile_now(bool offline, Input *in, FT_Face *face, Scene2D **scene_ptr,
                               LauncherUI *ui, char *status, size_t status_sz,
                               bool online_skins_checked = false,
                               bool online_skins_ok = false,
                               const char *online_skins_notice = NULL) {
    startup_timeline_mark("launch:prepare");
    McAccount acct;
    McLaunchSpec spec;
    char err[192] = "";
    const LaunchProfile *ap = profiles_active(&g_profiles);
    char launch_game_dir[256] = "/data/tessel/game";
    char launch_profile_name[CRASH_PROFILE_MAX] = "";
    char launch_profile_version[CRASH_VERSION_MAX] = "";
    char prev_crash[CRASH_NAME_MAX] = "";
    bool ok = true;
    bool options_failed = false;
    bool use_online_skins = false;
    if (!ap) {
        ok = false;
        snprintf(err, sizeof(err), "no launch profile selected");
    } else if (!profiles_game_dir(ap, launch_game_dir, sizeof(launch_game_dir))) {
        ok = false;
        snprintf(err, sizeof(err), "profile game folder invalid");
    }
    if (ok) {
        NativePreflight npf = native_preflight_version(ap->version);
        if (native_preflight_refused(npf)) {
            // Planned refusal, not a launch failure: do not open the crash
            // viewer, write a launch marker, or count a play.
            logf("play: refused %s: %s", ap->version, npf.detail);
            snprintf(status, status_sz, "%s", npf.status);
            return;
        }
        char ewarn[192];
        if (mc_version_experimental_warning(ap->version, ewarn, sizeof(ewarn))) {
            logf("play: %s", ewarn);
            snprintf(status, status_sz, "%s", ewarn);
        }
    }
    if (ok && !offline && auth_refresh_waiting()) {
        logf("play: waiting for sign-in refresh before online launch");
        snprintf(status, status_sz, "Play: refreshing sign-in, please wait...");
        return;
    }
    if (ok && offline && ap && ap->online_skins == 1) {
        if (!mc_version_id_supports_online_skins(ap->version)) {
            logf("play: online skins ignored for unsupported version %s",
                 ap->version);
        } else if (!online_skins_checked) {
            if (g_online_skins_checker.busy()) {
                snprintf(status, status_sz,
                         "Checking Mojang services for online skins...");
                return;
            }
            if (g_online_skins_checker.start(ap->version)) {
                g_online_skins_pending_launch = true;
                g_online_skins_pending_offline = offline;
                snprintf(g_online_skins_pending_version,
                         sizeof(g_online_skins_pending_version), "%s",
                         ap->version);
                snprintf(status, status_sz,
                         "Checking Mojang services for online skins...");
                logf("online skins: checking Mojang services for %s before launch",
                     ap->version);
                return;
            }
            logf("online skins: probe could not start for %s; keeping offline mode",
                 ap->version);
            online_skins_notice = ONLINE_SKINS_UNREACHABLE_NOTICE;
            snprintf(status, status_sz,
                     "Mojang services check failed - keeping offline mode.");
        } else {
            use_online_skins = online_skins_ok;
            if (!use_online_skins)
                logf("online skins: Mojang services unreachable; keeping --offlineDeveloperMode");
        }
    }
    if (ok) {
        stop_all_background_jobs();
        refresh_overrides(true, "launch");
    }
    if (ok && !offline) {
        ok = mc_account_load("/data/tessel/account.json", &acct, err, sizeof(err));
        if (ok) ok = prepare_launch(ap, &acct, false, false, &spec, err,
                                    sizeof(err), &options_failed);
    } else if (ok) {
        ok = auth_load_offline_profile(&acct);
        if (!ok && !err[0]) snprintf(err, sizeof(err), "offline profile not loaded");
        if (ok) ok = prepare_launch(ap, &acct, true, use_online_skins, &spec,
                                    err, sizeof(err), &options_failed);
    }
    if (!ok) {
        if (!err[0]) snprintf(err, sizeof(err), "launch failed");
        logf("play: %s", err);
        if (preflight_apply_error(err, status, status_sz) !=
            MC_PREFLIGHT_NONE) {
            mc_account_clear(&acct);
            return;
        }
        snprintf(status, status_sz, "Play: %s", err);
        g_crash_open_requested = true;
        snprintf(g_crash_pending_error, sizeof(g_crash_pending_error), "%s", err);
        snprintf(g_crash_pending_game_dir, sizeof(g_crash_pending_game_dir), "%s",
                 launch_game_dir);
        if (ap) {
            snprintf(launch_profile_name, sizeof(launch_profile_name), "%s", ap->name);
            snprintf(launch_profile_version, sizeof(launch_profile_version), "%s",
                     ap->version);
        }
        snprintf(g_crash_pending_profile, sizeof(g_crash_pending_profile), "%s",
                 launch_profile_name);
        snprintf(g_crash_pending_version, sizeof(g_crash_pending_version), "%s",
                 launch_profile_version);
        mc_account_clear(&acct);
        return;
    }
    snprintf(launch_profile_name, sizeof(launch_profile_name), "%s", ap->name);
    snprintf(launch_profile_version, sizeof(launch_profile_version), "%s", ap->version);
    int crash_count = 0;
    (void)crash_newest_report(launch_game_dir, prev_crash, sizeof(prev_crash),
                              &crash_count);
    char prev_hs_err[CRASH_HS_ERR_SNAPSHOT_MAX] = "";
    if (!crash_hs_err_snapshot("/data/tessel", prev_hs_err,
                               sizeof(prev_hs_err)))
        prev_hs_err[0] = '\0';
    {
        CrashLaunchMarker lm;
        memset(&lm, 0, sizeof(lm));
        lm.state = CRASH_LAUNCH_STARTED;
        snprintf(lm.profile, sizeof(lm.profile), "%s", launch_profile_name);
        snprintf(lm.version, sizeof(lm.version), "%s", launch_profile_version);
        snprintf(lm.game_dir, sizeof(lm.game_dir), "%s", launch_game_dir);
        snprintf(lm.prev_crash, sizeof(lm.prev_crash), "%s", prev_crash);
        snprintf(lm.prev_hs_err, sizeof(lm.prev_hs_err), "%s", prev_hs_err);
        if (!crash_marker_write(CRASH_MARKER_PATH, &lm))
            logf("crash: could not write launch marker");
    }
    logf("play: profile=%s version=%s gameDir=%s", ap->name, ap->version, launch_game_dir);
    startup_timeline_mark("launch:loading");
    in->stop();
    if (in->fd >= 0) {
        scePadClose(in->fd);
        in->fd = -1;
    }

    // Paint a full loading frame, take a small copy for the persistent scan-out,
    // then release Scene2D (192 MiB direct memory + video-out) before the JVM.
    (*scene_ptr)->SetActiveFrameBuffer(0);
    const char *launch_notice =
        options_failed ? OPTIONS_PATCH_NOTICE : NULL;
    ui->draw_loading(ap->name, ap->version, offline, launch_notice,
                     online_skins_notice);
    LoadingScreen loading;
    bool loading_frame_ready = false;
    if (loading.allocate(W, H)) {
        size_t copied = 0;
        loading_frame_ready = tessel_copy_active_framebuffer(
            *scene_ptr, loading.pixels(), loading.pixel_bytes(), &copied);
        if (!loading_frame_ready)
            logf("play: loading screen frame copy failed");
    } else {
        logf("play: loading screen buffer allocation failed");
    }
    tessel_text_cache_reset();
    FT_Done_Face(*face);
    delete *scene_ptr;
    *scene_ptr = NULL;

    if (loading_frame_ready && loading.present()) {
        loading.watch_for_game_display();
        logf("play: loading screen active, starting JVM");
    } else {
        if (loading_frame_ready)
            logf("play: loading screen present failed, starting JVM");
        loading.stop();
        logf("play: scene released, starting JVM");
    }

    // Count launches when handing off to the JVM (after all fallible profile,
    // account and install checks). The JVM relaunch path is one-shot and can
    // replace the process from a shutdown hook, so post-return bookkeeping
    // would miss 1.16.5 exits and abrupt closes. Save failure must not block
    // launching the game.
    {
        int active_idx = g_profiles.active;
        if (active_idx < 0 || active_idx >= g_profiles.count) active_idx = 0;
        ProfileStore next = g_profiles;
        uint64_t wall_seconds = 0;
        struct timespec wall_ts;
        if (clock_gettime(CLOCK_REALTIME, &wall_ts) == 0 && wall_ts.tv_sec > 0)
            wall_seconds = (uint64_t)wall_ts.tv_sec;
        profiles_record_launch(&next, active_idx, wall_seconds);
        if (profiles_save(PROFILE_CFG, &next)) {
            g_profiles = next;
            logf("play: recorded launch profile=%s count=%u",
                 g_profiles.items[active_idx].name,
                 g_profiles.items[active_idx].play_count);
        } else {
            logf("play: could not save launch stats for %s",
                 ap ? ap->name : "-");
        }
    }

    int jrc = run_jvm(&spec, launch_game_dir, err, sizeof(err));
    if (jrc != 0 && !err[0]) snprintf(err, sizeof(err), "Minecraft exited with an error");
    logf("play: %s", jrc == 0 ? "Minecraft returned" : err);
    loading.stop();
    mc_account_clear(&acct);
    if (jrc == 0) {
        (void)crash_marker_mark_normal_jvm_exit(CRASH_MARKER_PATH);
        if (!crash_marker_clear(CRASH_MARKER_PATH))
            logf("crash: could not clear launch marker");
    } else {
        CrashLaunchMarker lm;
        memset(&lm, 0, sizeof(lm));
        lm.state = CRASH_LAUNCH_FAILED;
        snprintf(lm.profile, sizeof(lm.profile), "%s", launch_profile_name);
        snprintf(lm.version, sizeof(lm.version), "%s", launch_profile_version);
        snprintf(lm.game_dir, sizeof(lm.game_dir), "%s", launch_game_dir);
        snprintf(lm.prev_crash, sizeof(lm.prev_crash), "%s", prev_crash);
        snprintf(lm.prev_hs_err, sizeof(lm.prev_hs_err), "%s", prev_hs_err);
        snprintf(lm.error, sizeof(lm.error), "%s", err);
        if (!crash_marker_write(CRASH_MARKER_PATH, &lm))
            logf("crash: could not write failed launch marker");
    }
    // Fresh-process relaunch (the JVM is one-shot); clean "exit" and _exit(0)
    // remain as fallbacks inside the helper.
    tessel_return_to_launcher_or_exit(jrc);
}

static bool start_client_download(const McVersion *v, bool auto_launch, bool offline);

static bool start_manifest_load(void) {
    if (g_manifest_active) return true;
    g_manifest_job.poll();
    if (g_manifest_job.active()) return false;
    g_manifest_job_ok = false;
    g_manifest_job_count = 0;
    g_manifest_job_err[0] = '\0';
    g_manifest_active = true;
    if (!g_manifest_job.start([](AsyncJob &job, uint64_t gen) {
            (void)job;
            (void)gen;
            int n = 0;
            char err[160] = "";
            int rc = versions_load(g_manifest_versions, MAX_LOADED_VERSIONS,
                                   &n, err, sizeof(err));
            g_manifest_job_ok = (rc == 0);
            g_manifest_job_count = n;
            snprintf(g_manifest_job_err, sizeof(g_manifest_job_err), "%s", err);
        })) {
        g_manifest_active = false;
        return false;
    }
    return true;
}

static void poll_manifest(char *status, size_t status_sz) {
    if (!g_manifest_active) return;
    g_manifest_job.poll();
    if (g_manifest_job.running()) return;
    g_manifest_active = false;
    if (!g_manifest_job_ok) {
        const char *e = g_manifest_job_err[0] ? g_manifest_job_err : "Network error";
        if (g_pending_manifest_play) {
            g_pending_manifest_play = false;
            g_fabric_after_install = false;
            g_fabric_then_launch = false;
            snprintf(status, status_sz, "Play: %s", e);
        } else {
            snprintf(status, status_sz, "Versions: %s", e);
        }
        return;
    }
    int n = g_manifest_job_count;
    if (n < 0) n = 0;
    if (n > MAX_LOADED_VERSIONS) n = MAX_LOADED_VERSIONS;
    g_manifest_version_count = n;
    for (int i = 0; i < n; i++) g_versions[i] = g_manifest_versions[i];
    g_version_count = n;
    g_versions_loaded = true;
    filter_versions_for_ui();
    if (g_pending_manifest_play) {
        char vid[64];
        snprintf(vid, sizeof(vid), "%s", g_pending_play_version);
        bool offline = g_pending_play_offline;
        g_pending_manifest_play = false;
        McVersion mv;
        int frc = find_manifest_version(vid, &mv);
        if (frc != 1) {
            snprintf(status, status_sz, "Play: version not found in Mojang manifest");
            return;
        }
        if (!start_client_download(&mv, true, offline)) {
            snprintf(status, status_sz, "Install in progress, please wait...");
            return;
        }
        snprintf(status, status_sz, "Downloading client.jar for %s...", vid);
        return;
    }
    snprintf(status, status_sz, "Loaded %d versions (snapshots %s)",
             g_version_count, g_show_snapshots ? "shown" : "hidden");
}

static bool start_client_download(const McVersion *v, bool auto_launch, bool offline) {
    if (!v) return false;
    g_download_job.poll();
    if (g_download_active || g_download_job.active() || install_busy() ||
        g_check_active) {
        return false;
    }
    g_download_version = *v;
    g_download_err[0] = '\0';
    g_download_rc = -1;
    g_download_auto_launch = auto_launch;
    g_download_offline = offline;
    g_download_active = true;
    logf("download version %s", v->id);
    if (!g_download_job.start([](AsyncJob &job, uint64_t gen) {
            (void)job;
            (void)gen;
            g_download_rc = client_download(&g_download_version, g_download_err,
                                            sizeof(g_download_err));
        })) {
        g_download_active = false;
        return false;
    }
    return true;
}

static void poll_download(char *status, size_t status_sz,
                          bool *auto_launch_pending, bool *auto_launch_offline) {
    if (!g_download_active) return;
    g_download_job.poll();
    if (g_download_job.running()) return;
    g_download_active = false;
    if (g_download_rc == MC_DOWNLOAD_UNSUPPORTED ||
        g_download_rc == MC_DOWNLOAD_MISSING_NATIVES) {
        const char *e = g_download_err[0] ? g_download_err : "version refused";
        logf("download: refused %s: %s", g_download_version.id, e);
        g_fabric_after_install = false;
        g_fabric_then_launch = false;
        g_pending_manifest_play = false;
        if (auto_launch_pending) *auto_launch_pending = false;
        snprintf(status, status_sz, "%s", e);
        return;
    }
    if (g_download_rc != 0) {
        const char *e = g_download_err[0] ? g_download_err : "download failed";
        logf("download error: %s", e);
        g_fabric_after_install = false;
        g_fabric_then_launch = false;
        snprintf(status, status_sz, "Download failed: %s", e);
        return;
    }
    {
        NativePreflight npf = native_preflight_version(g_download_version.id);
        if (native_preflight_refused(npf)) {
            logf("download: refused install %s: %s", g_download_version.id,
                 npf.detail);
            g_fabric_after_install = false;
            g_fabric_then_launch = false;
            if (auto_launch_pending) *auto_launch_pending = false;
            snprintf(status, status_sz, "%s", npf.status);
            return;
        }
    }
    int irc = install_begin(&g_download_version);
    InstallStatus tmp;
    install_snapshot(&tmp);
    if (irc == 0) {
        snprintf(status, status_sz, "%s",
                 tmp.message[0] ? tmp.message : "Installing...");
        if (g_download_auto_launch) {
            *auto_launch_pending = true;
            *auto_launch_offline = g_download_offline;
        }
    } else {
        snprintf(status, status_sz, "%s",
                 tmp.message[0] ? tmp.message : "Install failed to start.");
    }
}

static bool request_auto_install(const char *version_id, bool offline,
                                 char *status, size_t status_sz) {
    snprintf(status, status_sz, "Preparing Minecraft %s...", version_id);
    {
        NativePreflight npf = native_preflight_version(version_id);
        if (native_preflight_refused(npf)) {
            logf("play: refused auto install %s: %s", version_id, npf.detail);
            g_fabric_after_install = false;
            g_fabric_then_launch = false;
            snprintf(status, status_sz, "%s", npf.status);
            return false;
        }
    }
    if (!g_versions_loaded) {
        snprintf(g_pending_play_version, sizeof(g_pending_play_version),
                 "%s", version_id);
        g_pending_play_offline = offline;
        g_pending_manifest_play = true;
        if (!g_manifest_active) {
            if (!start_manifest_load()) {
                g_pending_manifest_play = false;
                snprintf(status, status_sz, "Play: could not start version list load");
                return false;
            }
        }
        return true;
    }
    McVersion mv;
    int frc = find_manifest_version(version_id, &mv);
    if (frc != 1) {
        snprintf(status, status_sz, "Play: %s",
                 frc < 0 ? "version list not loaded"
                         : "version not found in Mojang manifest");
        return false;
    }
    if (!start_client_download(&mv, true, offline)) {
        snprintf(status, status_sz, "Install in progress, please wait...");
        return false;
    }
    snprintf(status, status_sz, "Downloading client.jar for %s...", version_id);
    return true;
}

static bool start_install_check(const char *version, const char *profile,
                                bool is_fabric, const char *fabric_loader,
                                bool offline, bool for_fabric_install) {
    g_check_job.poll();
    if (g_check_job.active() || install_busy() || fabric_busy() ||
        fabric_api_busy() || modrinth_busy() || g_download_active)
        return false;
    snprintf(g_check_version, sizeof(g_check_version), "%s", version);
    snprintf(g_check_profile, sizeof(g_check_profile), "%s", profile);
    g_check_offline = offline;
    g_check_is_fabric = is_fabric;
    g_check_for_fabric_install = for_fabric_install;
    g_check_base_installed = false;
    g_check_fabric_ready = false;
    g_check_installed = false;
    g_check_native_state = NATIVE_PREFLIGHT_NEEDS_JSON;
    g_check_native_status[0] = '\0';
    g_check_native_detail[0] = '\0';
    g_check_active = true;
    std::string ver(version ? version : "");
    std::string floader((is_fabric && fabric_loader) ? fabric_loader : "");
    bool isfab = is_fabric;
    if (!g_check_job.start([ver, floader, isfab](AsyncJob &job, uint64_t gen) {
            (void)job;
            (void)gen;
            NativePreflight npf = native_preflight_version(ver.c_str());
            g_check_native_state = (int)npf.state;
            if (native_preflight_refused(npf)) {
                snprintf(g_check_native_status, sizeof(g_check_native_status), "%s",
                         npf.status);
                snprintf(g_check_native_detail, sizeof(g_check_native_detail), "%s",
                         npf.detail);
                g_check_base_installed = false;
                g_check_fabric_ready = false;
                g_check_installed = false;
                return;
            }
            bool base = mc_install_version_installed("/data/tessel", ver.c_str());
            bool fab_ok = true;
            if (isfab) {
                if (!base) {
                    fab_ok = false;
                } else {
                    char ferr[128] = "";
                    fab_ok = fabric_profile_ready(ver.c_str(), floader.c_str(),
                                                  ferr, sizeof(ferr));
                }
            }
            g_check_base_installed = base;
            g_check_fabric_ready = fab_ok;
            g_check_installed = base && fab_ok;
        })) {
        g_check_active = false;
        return false;
    }
    return true;
}

static bool begin_fabric_job(const char *version, const char *profile_name,
                             bool then_launch, bool offline, char *err,
                             size_t err_sz) {
    char ferr[160] = "";
    if (fabric_begin(version, profile_name, ferr, sizeof(ferr)) != 0) {
        if (err && err_sz)
            snprintf(err, err_sz, "Fabric: %s",
                     ferr[0] ? ferr : "could not start install");
        return false;
    }
    snprintf(g_fabric_target_version, sizeof(g_fabric_target_version), "%s",
             version);
    snprintf(g_fabric_target_profile, sizeof(g_fabric_target_profile), "%s",
             profile_name);
    g_fabric_then_launch = then_launch;
    g_fabric_launch_offline = offline;
    return true;
}

static void poll_online_skins(Input *in, FT_Face *face, Scene2D **scene_ptr,
                              LauncherUI *ui, char *status, size_t status_sz) {
    int t = g_online_skins_checker.tick();
    if (t == 1) {
        if (g_online_skins_pending_launch)
            snprintf(status, status_sz,
                     "Checking Mojang services for online skins...");
        return;
    }
    if (t != 2 || !g_online_skins_pending_launch) return;
    OnlineSkinsCheckPhase ph = g_online_skins_checker.phase();
    bool reachable = ph == ONLINE_SKINS_CHECK_REACHABLE;
    bool offline = g_online_skins_pending_offline;
    char checked_version[PROFILE_VERSION_MAX];
    snprintf(checked_version, sizeof(checked_version), "%s",
             g_online_skins_pending_version);
    g_online_skins_pending_launch = false;
    g_online_skins_pending_offline = false;
    g_online_skins_pending_version[0] = '\0';
    const LaunchProfile *ap = profiles_active(&g_profiles);
    bool same_profile = ap && ap->online_skins == 1 &&
                        strcmp(ap->version, checked_version) == 0;
    if (reachable) {
        logf("online skins: Mojang services reachable for %s", checked_version);
        snprintf(status, status_sz,
                 "Mojang services reachable - launching with online skins.");
    } else {
        logf("online skins: probe phase=%d for %s; keeping offline mode",
             (int)ph, checked_version);
        snprintf(status, status_sz,
                 "Mojang services unreachable - keeping offline mode.");
    }
    launch_profile_now(offline, in, face, scene_ptr, ui, status, status_sz,
                       same_profile, same_profile && reachable,
                       (!reachable && same_profile)
                           ? ONLINE_SKINS_UNREACHABLE_NOTICE : NULL);
}

static void poll_installed_check(Input *in, FT_Face *face, Scene2D **scene_ptr,
                                 LauncherUI *ui, char *status, size_t status_sz) {
    if (!g_check_active) return;
    g_check_job.poll();
    if (g_check_job.running()) return;
    g_check_active = false;
    bool installed = g_check_installed;
    bool offline = g_check_offline;
    bool is_fabric = g_check_is_fabric;
    bool base_installed = g_check_base_installed;
    bool for_fabric_install = g_check_for_fabric_install;
    int native_state = g_check_native_state;
    char native_status[160], native_detail[256];
    snprintf(native_status, sizeof(native_status), "%s", g_check_native_status);
    snprintf(native_detail, sizeof(native_detail), "%s", g_check_native_detail);
    char vid[64], prof[64];
    snprintf(vid, sizeof(vid), "%s", g_check_version);
    snprintf(prof, sizeof(prof), "%s", g_check_profile);
    if (native_state == NATIVE_PREFLIGHT_UNSUPPORTED ||
        native_state == NATIVE_PREFLIGHT_MISSING_FILES) {
        logf("play: refused %s: %s", vid, native_detail);
        g_fabric_after_install = false;
        g_fabric_then_launch = false;
        snprintf(status, status_sz, "%s", native_status);
        return;
    }
    if (for_fabric_install) {
        if (base_installed) {
            if (begin_fabric_job(vid, prof, false, false, status, status_sz)) {
                FabricStatus fs;
                fabric_snapshot(&fs);
                snprintf(status, status_sz, "%s", fs.message);
            }
            return;
        }
        logf("fabric: auto install vanilla %s first", vid);
        if (request_auto_install(vid, false, status, status_sz)) {
            snprintf(g_fabric_target_version, sizeof(g_fabric_target_version), "%s", vid);
            snprintf(g_fabric_target_profile, sizeof(g_fabric_target_profile), "%s", prof);
            g_fabric_after_install = true;
            g_fabric_then_launch = false;
            g_fabric_launch_offline = false;
        }
        return;
    }
    if (installed) {
        launch_profile_now(offline, in, face, scene_ptr, ui, status, status_sz);
        return;
    }
    if (is_fabric && base_installed) {
        if (begin_fabric_job(vid, prof, true, offline, status, status_sz)) {
            FabricStatus fs;
            fabric_snapshot(&fs);
            snprintf(status, status_sz, "%s", fs.message);
        }
        return;
    }
    logf("auto install for play: profile=%s version=%s", prof, vid);
    bool started = request_auto_install(vid, offline, status, status_sz);
    if (started && is_fabric) {
        snprintf(g_fabric_target_version, sizeof(g_fabric_target_version), "%s", vid);
        snprintf(g_fabric_target_profile, sizeof(g_fabric_target_profile), "%s", prof);
        g_fabric_after_install = true;
        g_fabric_then_launch = true;
        g_fabric_launch_offline = offline;
    }
}

static void start_play_flow(bool offline, Input *in, FT_Face *face,
                            Scene2D **scene_ptr, LauncherUI *ui,
                            char *status, size_t status_sz) {
    startup_timeline_mark("launch:request");
    const LaunchProfile *ap = profiles_active(&g_profiles);
    if (ap) {
        // Check the install marker/layout and Fabric files on a worker; the
        // result launches directly, installs Fabric, or enters the vanilla
        // auto-install path.
        if (start_install_check(ap->version, ap->name,
                                profiles_is_fabric(ap), ap->fabric_loader,
                                offline, false)) {
            snprintf(status, status_sz, "Preparing Minecraft %s...",
                     ap->version);
        } else {
            snprintf(status, status_sz, "Play: please wait...");
        }
    } else {
        launch_profile_now(offline, in, face, scene_ptr, ui, status, status_sz);
    }
    logf("play: start selected=%s", offline ? "offline" : "online");
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    log_init();
    startup_timeline_begin();
    startup_timeline_mark("launcher:init");
    // Detect prior launcher state before the sync calls below write/update
    // their version stamps (which would otherwise look like an existing
    // install on a fresh current-version launch).
    bool whats_new_prior = whats_new_prior_install("/data/tessel");
    startup_timeline_mark("init:natives_sync");
    {
        char nerr[192] = "";
        int nrc = natives_sync_bundle_ex("/app0/assets", "/data/tessel/natives",
                                         TESSEL_VERSION,
                                         TESSEL_NATIVES_PACKAGE_ID, nerr,
                                         sizeof(nerr));
        if (nrc < 0)
            logf("natives sync: %s", nerr[0] ? nerr : "failed");
        else if (nrc > 0)
            logf("natives sync: installed bundled native PRXs (version %s)", TESSEL_VERSION);
        else
            logf("natives sync: up to date (version %s)", TESSEL_VERSION);
    }
    startup_timeline_mark("init:runtime_sync");
    {
        char rerr[192] = "";
        int rrc = runtime_sync_bundle("/app0/assets/jre-runtime.bundle", "/data/tessel",
                                      TESSEL_VERSION, rerr, sizeof(rerr));
        if (rrc < 0)
            logf("runtime sync: %s", rerr[0] ? rerr : "failed");
        else if (rrc > 0)
            logf("runtime sync: installed bundled Java runtime (version %s)", TESSEL_VERSION);
        else
            logf("runtime sync: up to date (version %s)", TESSEL_VERSION);
    }
    configure_ps4_dns();
    startup_timeline_mark("init:auth");
    auth_init();
    AuthStatus auth_start;
    auth_snapshot(&auth_start);
    bool had_saved_account_at_start = auth_start.profile_name[0] != '\0';
    ControlSettings controls;
    controls_load("/data/tessel/controls.cfg", &controls);
    logf("controls: look=%d invert=%d sprint_toggle=%d swap_triggers=%d swap_face=%d deadzone=%d ime_chat_confirm=%d",
         controls.look_sensitivity, controls.invert_y, controls.sprint_toggle,
         controls.swap_triggers, controls.swap_face, controls.deadzone,
         controls.ime_chat_confirm);
    DiagnosticsSettings diagnostics;
    diagnostics_load("/data/tessel/diagnostics.cfg", &diagnostics);
    logf("diagnostics: verbose_logs=%d", diagnostics.verbose_logs);
    update_check_settings_defaults(&g_update_check_settings);
    if (update_check_settings_load(UPDATE_CHECK_CFG_PATH, &g_update_check_settings))
        logf("update: quiet_check=%d (loaded)",
             g_update_check_settings.quiet_check ? 1 : 0);
    else
        logf("update: quiet_check=%d (default)",
             g_update_check_settings.quiet_check ? 1 : 0);
    startup_timeline_mark("init:profiles");
    profiles_load(PROFILE_CFG, &g_profiles);
    profiles_sync_and_save();
    startup_timeline_mark("init:migrate");
    {
        static const char PERMS_STAMP[] =
            "/data/tessel/.tessel_profile_perms_version";
        char merr[192] = "";
        bool migrated = false;
        if (profiles_migrate_permissions("/data/tessel", &g_profiles,
                                         PERMS_STAMP, &migrated, merr,
                                         sizeof(merr))) {
            if (migrated)
                logf("profiles: migrated existing game folder permissions");
        } else {
            logf("profiles: permission migration incomplete: %s",
                 merr[0] ? merr : "unknown error");
        }
    }
    startup_timeline_mark("init:leftovers");
    {
        // Clean up hidden world staging folders left by an interrupted or
        // killed delete/restore/backup before any world listing can run.
        for (int i = 0; i < g_profiles.count; i++) {
            char gd[256] = "";
            if (!profiles_game_dir(&g_profiles.items[i], gd, sizeof(gd)))
                continue;
            int cleaned = worlds_cleanup_leftovers(gd, "/data/tessel/backups");
            if (cleaned > 0)
                logf("worlds: cleaned %d leftover staging folder(s) in %s",
                     cleaned, gd);
        }
    }
    startup_timeline_mark("init:verify");
    {
        const LaunchProfile *ap = profiles_active(&g_profiles);
        logf("profiles: count=%d active=%s version=%s", g_profiles.count,
             ap ? ap->name : "-", ap ? ap->version : "-");
        // Marker-valid fast path: schedule a full SHA-1 re-verification on a
        // background worker while the launcher UI is idle. Launch/teardown
        // cancels and joins it via stop_all_background_jobs().
        if (ap && mc_install_marker_check("/data/tessel", ap->version) ==
                      MC_INSTALL_MARKER_VALID) {
            if (mc_install_verify_start("/data/tessel", ap->version) == 0)
                logf("verify: background SHA-1 check started for %s", ap->version);
        }
    }
    refresh_overrides(true, "startup");
    startup_timeline_mark("init:crash");
    {
        CrashLaunchMarker cm;
        if (crash_marker_consume(CRASH_MARKER_PATH, &cm)) {
            AuthStatus ca;
            auth_snapshot(&ca);
            const LaunchProfile *ap = profiles_active(&g_profiles);
            char gd[256] = "";
            const char *prof = cm.profile;
            const char *ver = cm.version;
            if (crash_game_dir_valid(cm.game_dir)) {
                snprintf(gd, sizeof(gd), "%s", cm.game_dir);
            } else if (ap) {
                (void)profiles_game_dir(ap, gd, sizeof(gd));
            }
            if (!gd[0]) snprintf(gd, sizeof(gd), "/data/tessel/game");
            if (!prof[0] && ap) prof = ap->name;
            if (!ver[0] && ap) ver = ap->version;
            bool failed = cm.state == CRASH_LAUNCH_FAILED;
            McPreflightAction pa = failed
                ? mc_preflight_action_for_error(cm.error)
                : MC_PREFLIGHT_NONE;
            if (pa != MC_PREFLIGHT_NONE) {
                g_preflight_auto_open = true;
                (void)preflight_apply_error(cm.error, NULL, 0);
                logf("crash: previous preflight issue ignored: %s", cm.error);
            } else {
                crash_load_for_ui(gd, prof, ver, failed ? cm.error : NULL,
                                  cm.prev_crash, &ca, &g_crash_view,
                                  "/data/tessel", cm.prev_hs_err,
                                  cm.normal_jvm_exit != 0);
                if (failed || g_crash_view.has_crash_evidence) {
                    g_crash_auto_open = true;
                    logf("crash: previous launch %s; report ready (%d lines)",
                         failed ? "failed" : "left crash evidence",
                         g_crash_view.line_count);
                } else if (g_crash_view.clean_exit) {
                    logf("crash: previous launch exited cleanly; report not opened");
                } else {
                    logf("crash: previous unclean launch marker had no crash evidence");
                }
            }
        }
    }
    startup_timeline_mark("init:whats_new");
    whats_new_build_view(TESSEL_VERSION, &g_whats_new_view);
    bool whats_new_auto_open = false;
    {
        WhatsNewState wn_state;
        whats_new_state_load(WHATS_NEW_CFG, &wn_state);
        WhatsNewDecision wd = whats_new_decision(&wn_state, TESSEL_VERSION,
                                                 whats_new_prior);
        if (wd == WHATS_NEW_SEED) {
            if (whats_new_state_save(WHATS_NEW_CFG, TESSEL_VERSION))
                logf("whats_new: recorded seen version %s (prior=%d)",
                     TESSEL_VERSION, whats_new_prior ? 1 : 0);
            else
                logf("whats_new: could not save seen version %s", TESSEL_VERSION);
        } else if (wd == WHATS_NEW_SHOW) {
            if (g_crash_auto_open || g_preflight_auto_open) {
                // Crash report or preflight guidance takes priority; leave the
                // seen marker unwritten so What's new appears on the next
                // normal launcher start.
                logf("whats_new: deferred while crash report is open");
            } else {
                whats_new_auto_open = true;
                if (whats_new_state_save(WHATS_NEW_CFG, TESSEL_VERSION))
                    logf("whats_new: showing release notes for %s (previous=%s)",
                         TESSEL_VERSION,
                         wn_state.seen_known ? wn_state.last_seen_version : "none");
                else
                    logf("whats_new: showing release notes for %s; could not save seen version",
                         TESSEL_VERSION);
            }
        }
    }

    startup_timeline_mark("launcher:ui");
    Scene2D *scene = new Scene2D(W, H, 4);
    tessel_scene2d_prepare(scene, 2);  // sample ctor leaves count/index uninitialized
    if (!scene->Init(0xC000000, 2)) die("Scene2D init failed");
    scene->SetActiveFrameBuffer(0);

    FT_Face face;
    if (!scene->InitFont(&face, "/app0/assets/font.ttf", 44)) die("font init failed");
    LauncherUI ui(scene, face);
    rebuild_bug_report_url();
    // The backdrop is static: paint it once into both Scene2D frame buffers so
    // the per-frame path only redraws interactive panels and text.
    scene->SetActiveFrameBuffer(0);
    ui.render_backdrop();
    scene->SetActiveFrameBuffer(1);
    ui.render_backdrop();
    scene->SetActiveFrameBuffer(0);

    startup_timeline_mark("launcher:input");
    OrbisUserServiceInitializeParams up;
    up.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    sceUserServiceInitialize(&up);
    int uid = -1;
    sceUserServiceGetInitialUser(&uid);

    if (scePadInit() != 0) die("scePadInit failed");
    Input in;
    in.init();
    in.fd = scePadOpen(uid, 0, 0, NULL);
    if (in.fd < 0) {
        logf("scePadOpen failed: 0x%08x", in.fd);
        die("scePadOpen failed");
    }
    logf("pad open on user %d", uid);
    in.start();
    LauncherIme ime;
    update_check_start_quiet();
    startup_timeline_mark("launcher:loop");
    logf("entering loop");

    Page page = g_crash_auto_open ? P_CRASH_REPORT
               : (g_preflight_auto_open ? P_HOME
                  : (whats_new_auto_open ? P_WHATS_NEW : P_HOME));
    int sel = 0;
    int detail_idx = -1;
    int modrinth_profile_idx = -1;
    ModrinthProjectType modrinth_filter = MODRINTH_TYPE_MOD;
    int modrinth_mode = 0;
    char modrinth_query[MODRINTH_MAX_QUERY + 1] = "";
    char modrinth_confirm_version[32] = "";
    char modrinth_confirm_path[300] = "";
    int shot_list_sel = 0;
    int crash_scroll = 0;
    bool report_qr_open = false;
    int whats_new_scroll = 0;
    Page crash_return_page = P_HOME;
    int crash_return_sel = 0;
    Page whats_new_return_page = P_HOME;
    int whats_new_return_sel = 0;
    ImePurpose ime_purpose = IME_NONE;
    char status[256] = "D-pad or left stick to move, Cross to select, Circle to go back.";
    if (g_crash_auto_open)
        snprintf(status, sizeof(status), "Previous launch problem - crash report opened.");
    else if (g_preflight_auto_open || g_preflight_startup_status[0])
        snprintf(status, sizeof(status), "Play: %s",
                 g_preflight_startup_status[0]
                     ? g_preflight_startup_status
                     : "Check the selected account or profile.");
    else if (whats_new_auto_open)
        snprintf(status, sizeof(status), "What's new in Tessel %s opened.",
                 TESSEL_VERSION);
    bool auto_launch_pending = false;
    bool auto_launch_offline = false;
    bool play_waiting_refresh = false;
    AuthStatus auth_view;
    InstallStatus install_view;
    FabricStatus fabric_view;
    memset(&fabric_view, 0, sizeof(fabric_view));
    FabricApiStatus fabric_api_view;
    memset(&fabric_api_view, 0, sizeof(fabric_api_view));

    int frameID = 0;
    for (;;) {
        if (frameID < 3) logf("frame %d start", frameID);
        auth_tick();
        if (play_waiting_refresh) {
            if (page != P_HOME) {
                play_waiting_refresh = false;
            } else if (!auth_refresh_waiting()) {
                play_waiting_refresh = false;
                AuthStatus pa;
                auth_snapshot(&pa);
                int pdec = play_launch_decision(
                    &pa, false, had_saved_account_at_start);
                if (pdec == PLAY_DECISION_ASK_OFFLINE) {
                    page = P_PLAY_OFFLINE_CONFIRM;
                    sel = 0;
                    snprintf(status, sizeof(status),
                             "Couldn't sign in. Play offline?");
                    logf("play: sign-in/refresh failed; asking to play offline");
                } else if (pdec == PLAY_DECISION_ONLINE) {
                    start_play_flow(false, &in, &face, &scene, &ui, status,
                                    sizeof(status));
                }
            }
        }
        poll_update_check(status, sizeof(status));
        poll_modrinth(status, sizeof(status));
        poll_net_test(status, sizeof(status));
        poll_online_skins(&in, &face, &scene, &ui, status, sizeof(status));
        poll_manifest(status, sizeof(status));
        poll_download(status, sizeof(status), &auto_launch_pending, &auto_launch_offline);
        int itick = install_tick();
        if (itick != 0) {
            install_snapshot(&install_view);
            snprintf(status, sizeof(status), "%s", install_view.message);
            if (install_view.phase == INST_DONE) {
                int old_profile_count = g_profiles.count;
                profiles_clear_tombstone(&g_profiles, install_view.version_id);
                bool added = profiles_sync_and_save();
                if (page == P_PROFILES) {
                    // Keep the Back sentinel selected if installed profiles shifted its index.
                    if (sel == old_profile_count && g_profiles.count != old_profile_count)
                        sel = g_profiles.count;
                    if (sel > g_profiles.count) sel = g_profiles.count;
                    if (sel < 0) sel = 0;
                }
                int pi = profiles_find_version(&g_profiles, install_view.version_id);
                if (pi >= 0) {
                    profiles_set_active(&g_profiles, pi);
                    profiles_save(PROFILE_CFG, &g_profiles);
                }
                if (added) {
                    char combined[256];
                    snprintf(combined, sizeof(combined),
                             "%s Profile '%s' added.", status, install_view.version_id);
                    snprintf(status, sizeof(status), "%s", combined);
                }
                if (g_fabric_after_install) {
                    g_fabric_after_install = false;
                    auto_launch_pending = false;
                    char tv[64], tp[64];
                    snprintf(tv, sizeof(tv), "%s", g_fabric_target_version);
                    snprintf(tp, sizeof(tp), "%s", g_fabric_target_profile);
                    bool then_launch = g_fabric_then_launch;
                    bool launch_offline = g_fabric_launch_offline;
                    logf("fabric: vanilla install done; starting Fabric for %s", tv);
                    if (begin_fabric_job(tv, tp, then_launch, launch_offline,
                                         status, sizeof(status))) {
                        FabricStatus fs;
                        fabric_snapshot(&fs);
                        snprintf(status, sizeof(status), "%s", fs.message);
                    }
                } else if (auto_launch_pending) {
                    auto_launch_pending = false;
                    logf("auto launch after install: version=%s offline=%d",
                         install_view.version_id, auto_launch_offline ? 1 : 0);
                    launch_profile_now(auto_launch_offline, &in, &face, &scene, &ui,
                                       status, sizeof(status));
                }
            } else if (install_view.phase == INST_ERROR) {
                auto_launch_pending = false;
                g_fabric_after_install = false;
                g_fabric_then_launch = false;
            }
        }
        int ftick = fabric_tick();
        if (ftick != 0) {
            fabric_snapshot(&fabric_view);
            if (ftick == 2) {
                if (fabric_view.phase == FAB_DONE) {
                    bool added = false;
                    char fstatus[256];
                    if (profiles_upsert_ex(&g_profiles, g_fabric_target_profile,
                                           fabric_view.mc_version, "fabric",
                                           fabric_view.loader_version, &added)) {
                        int fpi = profiles_find_name(&g_profiles,
                                                     g_fabric_target_profile);
                        if (fpi >= 0) profiles_set_active(&g_profiles, fpi);
                        if (profiles_save(PROFILE_CFG, &g_profiles)) {
                            snprintf(fstatus, sizeof(fstatus),
                                     "Installed Fabric %s for Minecraft %s - profile active",
                                     fabric_view.loader_version,
                                     fabric_view.mc_version);
                        } else {
                            snprintf(fstatus, sizeof(fstatus),
                                     "Fabric installed, but failed to save profile");
                        }
                    } else {
                        snprintf(fstatus, sizeof(fstatus),
                                 "Fabric installed, but profile add failed");
                    }
                    snprintf(status, sizeof(status), "%s", fstatus);
                    logf("fabric: profile ready %s loader=%s added=%d",
                         g_fabric_target_profile, fabric_view.loader_version,
                         added ? 1 : 0);
                    if (g_fabric_then_launch) {
                        bool launch_offline = g_fabric_launch_offline;
                        g_fabric_then_launch = false;
                        launch_profile_now(launch_offline, &in, &face, &scene, &ui,
                                           status, sizeof(status));
                    }
                } else {
                    g_fabric_then_launch = false;
                    snprintf(status, sizeof(status), "%s",
                             fabric_view.message[0] ? fabric_view.message
                                                    : "Fabric install failed");
                }
            } else {
                snprintf(status, sizeof(status), "%s", fabric_view.message);
            }
        }
        int atick = fabric_api_tick();
        if (atick != 0) {
            fabric_api_snapshot(&fabric_api_view);
            if (atick == 2) {
                snprintf(status, sizeof(status), "%s",
                         fabric_api_view.message[0]
                             ? fabric_api_view.message
                             : "Fabric API install failed");
                logf("fabric api: final phase=%d", (int)fabric_api_view.phase);
            } else {
                snprintf(status, sizeof(status), "%s", fabric_api_view.message);
            }
        }
        {
            int vtick = mc_install_verify_tick();
            if (vtick == 2) {
                InstallVerifyStatus vst;
                mc_install_verify_snapshot(&vst);
                if (vst.phase == INSTALL_VERIFY_FAILED) {
                    snprintf(status, sizeof(status), "Verification failed: %s",
                             vst.message);
                    logf("verify: background check failed for %s: %s",
                         vst.version_id, vst.message);
                } else if (vst.phase == INSTALL_VERIFY_PASSED) {
                    logf("verify: background check passed for %s", vst.version_id);
                }
            }
        }
        poll_installed_check(&in, &face, &scene, &ui, status, sizeof(status));
        poll_screenshot_job();
        poll_world_job(status, sizeof(status), &page, &sel);
        world_manager_snapshot(&g_world_view);
        if (page == P_WORLDS && (sel < 0 || sel > g_worlds.count))
            sel = g_worlds.count > 0 ? g_worlds.count - 1 : 0;
        if (page == P_WORLD_BACKUPS && (sel < 0 || sel > g_world_backups.count))
            sel = g_world_backups.count > 0 ? g_world_backups.count - 1 : 0;
        bool ime_busy = ime.active();
        if (ime_busy) {
            if (ime.tick()) {
                if (ime_purpose == IME_OFFLINE_RENAME) {
                    if (ime.accepted()) {
                        char rerr[160] = "";
                        if (auth_offline_rename(ime.result(), rerr, sizeof(rerr))) {
                            auth_snapshot(&auth_view);
                            snprintf(status, sizeof(status), "Offline account renamed to %s",
                                     auth_view.offline_name);
                        } else {
                            snprintf(status, sizeof(status), "Rename failed: %s", rerr);
                        }
                    } else {
                        snprintf(status, sizeof(status), "Offline rename cancelled.");
                    }
                    logf("ime: offline rename closed: %s", status);
                } else if (ime_purpose == IME_PROFILE_RENAME) {
                    if (!ime.accepted()) {
                        snprintf(status, sizeof(status), "Profile rename cancelled.");
                        logf("ime: profile rename cancelled");
                    } else if (detail_idx >= 0 && detail_idx < g_profiles.count) {
                        LaunchProfile old_p = g_profiles.items[detail_idx];
                        ProfileStore next = g_profiles;
                        char rerr[160] = "";
                        if (strcmp(old_p.name, ime.result()) == 0) {
                            snprintf(status, sizeof(status), "Profile name unchanged.");
                        } else if (!profiles_rename(&next, detail_idx, ime.result(),
                                                    rerr, sizeof(rerr))) {
                            snprintf(status, sizeof(status), "Rename failed: %s", rerr);
                        } else if (!profiles_move_game_dir("/data/tessel", &old_p,
                                                           &next.items[detail_idx],
                                                           rerr, sizeof(rerr))) {
                            snprintf(status, sizeof(status), "Rename failed: %s", rerr);
                        } else if (!profiles_save(PROFILE_CFG, &next)) {
                            char berr[160] = "";
                            profiles_move_game_dir("/data/tessel", &next.items[detail_idx],
                                                   &old_p, berr, sizeof(berr));
                            snprintf(status, sizeof(status),
                                     "Rename failed: could not save launch_profiles.cfg");
                        } else {
                            g_profiles = next;
                            snprintf(status, sizeof(status), "Profile renamed to %s",
                                     g_profiles.items[detail_idx].name);
                            logf("profile renamed: %s -> %s (profile %d)", old_p.name,
                                 g_profiles.items[detail_idx].name, detail_idx);
                        }
                        logf("ime: profile rename closed: %s", status);
                    } else {
                        snprintf(status, sizeof(status), "Profile rename failed: profile missing");
                    }
                } else if (ime_purpose == IME_PROFILE_JVM) {
                    if (!ime.accepted()) {
                        snprintf(status, sizeof(status), "Extra JVM options unchanged.");
                        logf("ime: profile jvm options cancelled");
                    } else if (detail_idx >= 0 && detail_idx < g_profiles.count) {
                        char rerr[160] = "";
                        ProfileStore next = g_profiles;
                        if (!profiles_set_jvm_args(&next, detail_idx, ime.result(),
                                                   rerr, sizeof(rerr))) {
                            snprintf(status, sizeof(status), "JVM options: %s", rerr);
                        } else if (!profiles_save(PROFILE_CFG, &next)) {
                            snprintf(status, sizeof(status),
                                     "JVM options: failed to save launch_profiles.cfg");
                        } else {
                            g_profiles = next;
                            const LaunchProfile &pp = g_profiles.items[detail_idx];
                            if (pp.jvm_args[0])
                                snprintf(status, sizeof(status), "JVM options: %s", pp.jvm_args);
                            else
                                snprintf(status, sizeof(status), "Extra JVM options cleared.");
                            logf("profile jvm options: %s", pp.name);
                            refresh_overrides(false, NULL);
                        }
                        logf("ime: profile jvm options closed: %s", status);
                    } else {
                        snprintf(status, sizeof(status), "JVM options failed: profile missing");
                    }
                } else if (ime_purpose == IME_MODRINTH_SEARCH) {
                    if (!ime.accepted()) {
                        snprintf(status, sizeof(status), "Modrinth search cancelled.");
                        logf("ime: modrinth search cancelled");
                    } else {
                        snprintf(modrinth_query, sizeof(modrinth_query), "%s",
                                 ime.result());
                        if (modrinth_profile_idx < 0 ||
                            modrinth_profile_idx >= g_profiles.count) {
                            snprintf(status, sizeof(status),
                                     "Modrinth profile is missing");
                        } else {
                            const LaunchProfile &mp =
                                g_profiles.items[modrinth_profile_idx];
                            char aerr[160] = "";
                            bool isfab = profiles_is_fabric(&mp);
                            if (modrinth_search_begin(modrinth_filter, mp.name,
                                                      mp.version, isfab,
                                                      modrinth_query, aerr,
                                                      sizeof(aerr)) != 0) {
                                snprintf(status, sizeof(status), "Modrinth: %s",
                                         aerr[0] ? aerr : "could not start search");
                            } else {
                                modrinth_mode = 0;
                                modrinth_confirm_version[0] = '\0';
                                modrinth_confirm_path[0] = '\0';
                                modrinth_snapshot(&g_modrinth_view);
                                snprintf(status, sizeof(status), "%s",
                                         g_modrinth_view.message[0]
                                             ? g_modrinth_view.message
                                             : "Searching Modrinth...");
                            }
                        }
                        logf("ime: modrinth search closed: %s", status);
                    }
                }
                ime_purpose = IME_NONE;
                input_reset_after_dialog(&in);
            }
        } else {
        in.poll();
        if (report_qr_open) {
            if (in.cross || in.circle) {
                report_qr_open = false;
                logf("report qr: closed");
            }
            goto drawn;
        }
        if (page == P_VERSIONS && in.square) {
            g_show_snapshots = !g_show_snapshots;
            filter_versions_for_ui();
            sel = 0;
            snprintf(status, sizeof(status), "Versions: snapshots %s (%d shown)",
                     g_show_snapshots ? "shown" : "hidden", g_version_count);
            logf("versions: show_snapshots=%d count=%d",
                 g_show_snapshots ? 1 : 0, g_version_count);
            goto drawn;
        }

        if (g_world_job_active) {
            bool cancellable =
                g_world_view.op == WORLD_OP_SCAN_WORLDS ||
                g_world_view.op == WORLD_OP_SCAN_BACKUPS ||
                g_world_view.op == WORLD_OP_BACKUP ||
                (g_world_view.op == WORLD_OP_RESTORE &&
                 g_world_view.stage != WORLD_STAGE_SWAP) ||
                (g_world_view.op == WORLD_OP_DELETE &&
                 g_world_view.stage != WORLD_STAGE_DELETE);
            if (in.circle && cancellable) {
                world_manager_cancel();
                snprintf(status, sizeof(status), "Cancelling...");
            }
            goto drawn;
        }

        {
        int count = PAGE_NITEMS[page];
        if (page == P_VERSIONS)
            count = (g_version_count > 0 ? g_version_count : 0) + 1;
        else if (page == P_PROFILES)
            count = g_profiles.count + 1;
        else if (page == P_WORLDS)
            count = g_worlds.count + 1;
        else if (page == P_WORLD_BACKUPS)
            count = g_world_backups.count + 1;
        else if (page == P_SCREENSHOTS)
            count = g_shots.count + 1;
        else if (page == P_RESOURCE_PACKS)
            count = g_resource_packs.count + 1;
        else if (page == P_SCREENSHOT_VIEW)
            count = g_shots.count > 0 ? g_shots.count : 1;
        else if (page == P_PROFILE_DETAIL) {
            const LaunchProfile *sp =
                (detail_idx >= 0 && detail_idx < g_profiles.count)
                    ? &g_profiles.items[detail_idx] : NULL;
            count = profile_detail_row_count(sp);
        }
        else if (page == P_MODRINTH)
            count = modrinth_row_count(&g_modrinth_view, modrinth_filter,
                                       modrinth_mode);
        else if (page == P_PROFILE_SODIUM_IRIS) {
            const LaunchProfile *sp =
                (detail_idx >= 0 && detail_idx < g_profiles.count)
                    ? &g_profiles.items[detail_idx] : NULL;
            if (sodium_iris_profile_state(sp, NULL, 0) ==
                SODIUM_IRIS_SUPPORTED)
                count = (sp && sodium_iris_should_offer_ram_raise(sp->ram_mb))
                            ? 3 : 2;
            else
                count = 1;
        } else if (page == P_CONTROLS_BINDINGS) {
            int na = controls_action_count(g_controls_bind_profile);
            count = 1 + na + 2;
            if (sel < 0) sel = 0;
            if (sel >= count) sel = count - 1;
        }
        if (page == P_MODRINTH) {
            if (count < 1) count = 1;
            if (sel < 0) sel = 0;
            if (sel >= count) sel = count - 1;
        }
        if (page == P_PROFILE_SODIUM_IRIS) {
            if (sel < 0 || sel >= count) sel = 0;
        }
        char label[128];
        if (page == P_WHATS_NEW) {
            if (in.nav != 0) {
                whats_new_scroll = whats_new_scroll_clamp(
                    g_whats_new_view.line_count, WHATS_NEW_VISIBLE_LINES,
                    whats_new_scroll + in.nav);
            }
        } else if (page == P_CRASH_REPORT) {
            if (in.nav != 0) {
                crash_scroll = crash_scroll_clamp(g_crash_view.line_count,
                                                  CRASH_VISIBLE_LINES,
                                                  crash_scroll + in.nav);
            }
        } else if (in.nav != 0) {
            int nv = in.nav % count;
            sel = (sel + nv + count) % count;
            logf("select %s", item_label(page, sel, detail_idx, label,
                                         sizeof(label)));
            if (page == P_SCREENSHOTS) {
                shot_list_sel = sel;
                if (sel >= 0 && sel < g_shots.count)
                    screenshot_select(g_shots.names[sel]);
                else
                    screenshot_select(NULL);
            } else if (page == P_SCREENSHOT_VIEW && g_shots.count > 0) {
                if (sel >= 0 && sel < g_shots.count)
                    screenshot_select(g_shots.names[sel]);
            }
            if (page == P_MODRINTH) {
                modrinth_confirm_version[0] = '\0';
                modrinth_confirm_path[0] = '\0';
            }
        }
        if (in.circle && page != P_HOME) {
            if (page == P_WHATS_NEW) {
                page = (whats_new_return_page == P_WHATS_NEW)
                           ? P_HOME : whats_new_return_page;
                sel = whats_new_return_sel;
                whats_new_scroll = 0;
                logf("whats new closed");
            } else if (page == P_CRASH_REPORT) {
                page = crash_return_page == P_CRASH_REPORT ? P_HOME
                                                           : crash_return_page;
                sel = crash_return_sel;
                crash_scroll = 0;
                logf("back from crash report");
            } else if (page == P_ACCOUNTS) {
                auth_cancel();
            } else if (page == P_CONTROLS_BINDINGS) {
                page = P_CONTROLS;
                sel = CTRL_OPT_COUNT;
                logf("back to controls");
            } else if (page == P_CONTROLS) {
                page = P_SETTINGS;
                sel = 1;
                logf("back to settings");
            } else if (page == P_PROFILE_DETAIL) {
                page = P_PROFILES;
                sel = (detail_idx >= 0 && detail_idx < g_profiles.count) ? detail_idx : 0;
                logf("back to profiles");
            } else if (page == P_PROFILE_DELETE) {
                page = P_PROFILE_DETAIL;
                sel = 4;
                logf("delete cancelled");
            } else if (page == P_PROFILE_FABRIC_API) {
                if (fabric_api_busy() &&
                    fabric_api_phase_cancellable(fabric_api_view.phase)) {
                    fabric_api_cancel();
                    snprintf(status, sizeof(status),
                             "Cancelling Fabric API install...");
                    logf("fabric api: cancel requested");
                } else {
                    page = P_PROFILE_DETAIL;
                    sel = 7;
                    if (fabric_api_busy()) {
                        snprintf(status, sizeof(status),
                                 "Fabric API installation continues...");
                        logf("fabric api: back during final install");
                    } else {
                        snprintf(status, sizeof(status),
                                 "Fabric API install cancelled.");
                        logf("fabric api cancelled");
                    }
                }
            } else if (page == P_PROFILE_SODIUM_IRIS) {
                if (modrinth_busy() &&
                    modrinth_phase_cancellable(g_modrinth_view.phase)) {
                    if (modrinth_cancel()) {
                        snprintf(status, sizeof(status),
                                 "Cancelling Sodium + Iris install...");
                        logf("sodium+iris: cancel requested");
                    } else {
                        snprintf(status, sizeof(status),
                                 "Installing verified files - please wait...");
                    }
                } else if (modrinth_busy()) {
                    page = P_PROFILE_DETAIL;
                    sel = 11;
                    snprintf(status, sizeof(status),
                             "Sodium + Iris installation continues...");
                    logf("sodium+iris: back during final install");
                } else {
                    page = P_PROFILE_DETAIL;
                    sel = 11;
                    logf("sodium+iris: back to profile");
                }
            } else if (page == P_WORLDS) {
                page = P_PROFILE_DETAIL;
                sel = 5;
                logf("back to profile");
            } else if (page == P_WORLD_DETAIL) {
                page = P_WORLDS;
                int wi = world_find_folder_index(g_world_selected_folder);
                sel = wi >= 0 ? wi : 0;
                logf("back to worlds");
            } else if (page == P_WORLD_BACKUPS) {
                page = P_WORLD_DETAIL;
                sel = 1;
                logf("back to world");
            } else if (page == P_WORLD_RESTORE) {
                page = P_WORLD_BACKUPS;
                int bi = world_find_backup_index(g_world_selected_backup);
                sel = bi >= 0 ? bi : 0;
                logf("restore cancelled");
            } else if (page == P_WORLD_DELETE) {
                page = P_WORLD_DETAIL;
                sel = 2;
                logf("delete cancelled");
            } else if (page == P_SCREENSHOTS) {
                screenshot_leave_page();
                page = P_PROFILE_DETAIL;
                sel = 6;
                logf("back to profile");
            } else if (page == P_RESOURCE_PACKS) {
                page = P_PROFILE_DETAIL;
                sel = 8;
                logf("back to profile");
            } else if (page == P_SCREENSHOT_VIEW) {
                shot_list_sel = sel;
                page = P_SCREENSHOTS;
                logf("back to screenshots");
            } else if (page == P_SETTINGS_BACKUP) {
                page = P_SETTINGS;
                sel = 6;
                logf("back to settings");
            } else if (page == P_SETTINGS_IMPORT_CONFIRM) {
                page = P_SETTINGS_BACKUP;
                sel = 1;
                logf("back to settings backup");
            } else if (page == P_DISABLE_OVERRIDES_CONFIRM) {
                page = P_SETTINGS;
                sel = 10;
                logf("overrides disable cancelled");
            } else if (page == P_PLAY_OFFLINE_CONFIRM) {
                page = P_HOME;
                sel = 0;
                snprintf(status, sizeof(status), "Play cancelled.");
                logf("play: offline prompt cancelled");
            } else if (page == P_MODRINTH) {
                if (g_modrinth_view.phase ==
                    MODRINTH_PHASE_CONFIRM_REPLACE) {
                    modrinth_dismiss_replace_prompt();
                    modrinth_snapshot(&g_modrinth_view);
                    snprintf(status, sizeof(status),
                             "Replacement cancelled; existing files kept.");
                    logf("modrinth: replacement prompt dismissed");
                } else if (modrinth_busy() &&
                    modrinth_phase_cancellable(g_modrinth_view.phase)) {
                    if (modrinth_cancel()) {
                        snprintf(status, sizeof(status),
                                 "Cancelling Modrinth...");
                        logf("modrinth: cancel requested");
                    } else {
                        snprintf(status, sizeof(status),
                                 "Installing verified files - please wait...");
                    }
                } else {
                    modrinth_confirm_version[0] = '\0';
                    modrinth_confirm_path[0] = '\0';
                    page = P_PROFILE_DETAIL;
                    sel = 10;
                    if (modrinth_busy())
                        logf("modrinth: back during final install");
                    else
                        logf("modrinth: back to profile");
                }
            } else {
                page = P_HOME;
                sel = 0;
                logf("back to home");
            }
        } else if (in.cross) {
            if (page == P_MODRINTH) {
                if (modrinth_busy()) {
                    snprintf(status, sizeof(status),
                             modrinth_phase_cancellable(g_modrinth_view.phase)
                                 ? "Modrinth operation in progress - Circle cancels"
                                 : "Installing verified files - please wait...");
                    goto drawn;
                }
                if (g_modrinth_view.phase ==
                    MODRINTH_PHASE_CONFIRM_REPLACE) {
                    char aerr[160] = "";
                    if (modrinth_confirm_replace_begin(aerr,
                                                       sizeof(aerr)) != 0) {
                        snprintf(status, sizeof(status), "Modrinth: %s",
                                 aerr[0] ? aerr
                                         : "could not confirm replacement");
                        logf("modrinth: replace confirm failed: %s", status);
                    } else {
                        modrinth_confirm_version[0] = '\0';
                        modrinth_confirm_path[0] = '\0';
                        modrinth_snapshot(&g_modrinth_view);
                        snprintf(status, sizeof(status), "%s",
                                 g_modrinth_view.message[0]
                                     ? g_modrinth_view.message
                                     : "Replacing Tessel-installed files...");
                        logf("modrinth: replacement confirmed");
                    }
                    goto drawn;
                }
                if (modrinth_profile_idx < 0 ||
                    modrinth_profile_idx >= g_profiles.count) {
                    snprintf(status, sizeof(status),
                             "Modrinth profile is missing");
                    goto drawn;
                }
                const LaunchProfile &mp =
                    g_profiles.items[modrinth_profile_idx];
                bool isfab = profiles_is_fabric(&mp);
                int rc = (g_modrinth_view.filter == modrinth_filter)
                             ? g_modrinth_view.result_count : 0;
                int vc = (modrinth_mode == 1) ? g_modrinth_view.version_count
                                              : 0;
                int ic = (modrinth_mode == 2) ? g_modrinth_view.installed_count
                                              : 0;
                int back_row = modrinth_mode == 1
                                   ? 4 + vc
                                   : (modrinth_mode == 2 ? 3 + ic : 3 + rc);
                if (sel < 0) sel = 0;
                if (sel == back_row) {
                    modrinth_confirm_version[0] = '\0';
                    modrinth_confirm_path[0] = '\0';
                    page = P_PROFILE_DETAIL;
                    sel = 10;
                    snprintf(status, sizeof(status), "Modrinth closed.");
                    logf("modrinth: back to profile");
                    goto drawn;
                }
                if (sel == 0) {
                    modrinth_filter = (ModrinthProjectType)(
                        ((int)modrinth_filter + 1) % 3);
                    modrinth_mode = 0;
                    sel = 0;
                    modrinth_confirm_version[0] = '\0';
                    modrinth_confirm_path[0] = '\0';
                    if ((modrinth_filter == MODRINTH_TYPE_MOD ||
                         modrinth_filter == MODRINTH_TYPE_SHADER) &&
                        !isfab) {
                        snprintf(status, sizeof(status),
                                 "Modrinth filter: %s (Fabric profile required)",
                                 modrinth_type_label(modrinth_filter));
                    } else {
                        snprintf(status, sizeof(status),
                                 "Modrinth filter: %s",
                                 modrinth_type_label(modrinth_filter));
                    }
                    logf("modrinth: filter=%d", (int)modrinth_filter);
                    goto drawn;
                }
                if (sel == 1) {
                    uint32_t prev_buttons = input_stop_for_ime(&in);
                    bool opened = ime.open(
                        "Search Modrinth",
                        "Search Mods, shaders or resource packs",
                        modrinth_query, 48, uid);
                    if (!opened) {
                        snprintf(status, sizeof(status),
                                 "Search failed: could not open keyboard dialog");
                        input_restart_after_dialog(&in, prev_buttons);
                        logf("ime: modrinth search dialog failed");
                    } else {
                        ime_purpose = IME_MODRINTH_SEARCH;
                    }
                    goto drawn;
                }
                if (modrinth_mode == 0 && sel == 2) {
                    modrinth_mode = 2;
                    sel = 0;
                    modrinth_confirm_version[0] = '\0';
                    modrinth_confirm_path[0] = '\0';
                    snprintf(status, sizeof(status),
                             "Modrinth installed files (%d)",
                             g_modrinth_view.installed_count);
                    goto drawn;
                }
                if ((modrinth_mode == 1 || modrinth_mode == 2) && sel == 2) {
                    modrinth_mode = 0;
                    sel = 0;
                    modrinth_confirm_version[0] = '\0';
                    modrinth_confirm_path[0] = '\0';
                    snprintf(status, sizeof(status), "Back to Modrinth results.");
                    goto drawn;
                }
                if (modrinth_mode == 1 && sel == 3) {
                    modrinth_mode = 2;
                    sel = 0;
                    modrinth_confirm_version[0] = '\0';
                    modrinth_confirm_path[0] = '\0';
                    snprintf(status, sizeof(status),
                             "Modrinth installed files (%d)",
                             g_modrinth_view.installed_count);
                    goto drawn;
                }
                if (modrinth_mode == 0 && sel >= 3 && sel < 3 + rc) {
                    const ModrinthUiResult &res =
                        g_modrinth_view.results[sel - 3];
                    char aerr[160] = "";
                    if (modrinth_versions_begin(
                            res.project_id, res.slug, res.title,
                            modrinth_filter, mp.name, mp.version, isfab,
                            aerr, sizeof(aerr)) != 0) {
                        snprintf(status, sizeof(status), "Modrinth: %s",
                                 aerr[0] ? aerr : "could not load versions");
                        logf("modrinth: versions start failed: %s", status);
                    } else {
                        modrinth_mode = 1;
                        sel = 4;
                        modrinth_confirm_version[0] = '\0';
                        modrinth_confirm_path[0] = '\0';
                        modrinth_snapshot(&g_modrinth_view);
                        snprintf(status, sizeof(status), "%s",
                                 g_modrinth_view.message[0]
                                     ? g_modrinth_view.message
                                     : "Loading compatible versions...");
                    }
                    goto drawn;
                }
                if (modrinth_mode == 1 && sel >= 4 && sel < 4 + vc) {
                    const ModrinthUiVersion &ver =
                        g_modrinth_view.versions[sel - 4];
                    if (strcmp(modrinth_confirm_version, ver.version_id) == 0) {
                        char aerr[160] = "";
                        if (modrinth_install_begin(
                                g_modrinth_view.project_id,
                                g_modrinth_view.project_slug,
                                g_modrinth_view.project_title, ver.version_id,
                                modrinth_filter, mp.name, mp.version, isfab,
                                aerr, sizeof(aerr)) != 0) {
                            snprintf(status, sizeof(status), "Modrinth: %s",
                                     aerr[0] ? aerr
                                             : "could not start install");
                            logf("modrinth: install start failed: %s", status);
                        } else {
                            modrinth_confirm_version[0] = '\0';
                            modrinth_confirm_path[0] = '\0';
                            modrinth_snapshot(&g_modrinth_view);
                            snprintf(status, sizeof(status), "%s",
                                     g_modrinth_view.message[0]
                                         ? g_modrinth_view.message
                                         : "Preparing Modrinth install...");
                        }
                    } else {
                        snprintf(modrinth_confirm_version,
                                 sizeof(modrinth_confirm_version), "%s",
                                 ver.version_id);
                        modrinth_confirm_path[0] = '\0';
                        snprintf(status, sizeof(status),
                                 "Press Cross again to install %s (required dependencies included)",
                                 ver.version_number[0] ? ver.version_number
                                                       : ver.version_id);
                        logf("modrinth: install confirm version=%s",
                             ver.version_id);
                    }
                    goto drawn;
                }
                if (modrinth_mode == 2 && sel >= 3 && sel < 3 + ic) {
                    const ModrinthUiInstalled &ins =
                        g_modrinth_view.installed[sel - 3];
                    if (strcmp(modrinth_confirm_path, ins.relative_path) == 0) {
                        char aerr[160] = "";
                        if (modrinth_remove_begin(
                                mp.name, mp.version, isfab, ins.relative_path,
                                aerr, sizeof(aerr)) != 0) {
                            snprintf(status, sizeof(status), "Modrinth: %s",
                                     aerr[0] ? aerr
                                             : "could not start remove");
                            logf("modrinth: remove start failed: %s", status);
                        } else {
                            modrinth_confirm_version[0] = '\0';
                            modrinth_confirm_path[0] = '\0';
                            modrinth_snapshot(&g_modrinth_view);
                            snprintf(status, sizeof(status), "%s",
                                     g_modrinth_view.message[0]
                                         ? g_modrinth_view.message
                                         : "Verifying installed file...");
                        }
                    } else {
                        snprintf(modrinth_confirm_path,
                                 sizeof(modrinth_confirm_path), "%s",
                                 ins.relative_path);
                        modrinth_confirm_version[0] = '\0';
                        snprintf(status, sizeof(status),
                                 "Press Cross again to remove %s (Tessel-installed only)",
                                 ins.title[0] ? ins.title : ins.filename);
                        logf("modrinth: remove confirm path_len=%u",
                             (unsigned)strlen(ins.relative_path));
                    }
                    goto drawn;
                }
                goto drawn;
            }
            if (page == P_PROFILE_SODIUM_IRIS) {
                if (detail_idx < 0 || detail_idx >= g_profiles.count) {
                    page = P_PROFILES;
                    sel = 0;
                    goto drawn;
                }
                LaunchProfile &pp = g_profiles.items[detail_idx];
                char sreason[220] = "";
                SodiumIrisSupport sst =
                    sodium_iris_profile_state(&pp, sreason, sizeof(sreason));
                if (sst != SODIUM_IRIS_SUPPORTED) {
                    if (sel == 0) {
                        page = P_PROFILE_DETAIL;
                        sel = 11;
                        logf("sodium+iris: unsupported back to profile: %s",
                             sreason);
                        snprintf(status, sizeof(status), "%s", sreason);
                    } else {
                        snprintf(status, sizeof(status), "%s", sreason);
                    }
                    goto drawn;
                }
                bool offer_ram =
                    sodium_iris_should_offer_ram_raise(pp.ram_mb);
                bool do_install = (sel == 0) || (offer_ram && sel == 1);
                bool raise_ram = offer_ram && sel == 0;
                if (do_install) {
                    if (modrinth_busy()) {
                        snprintf(status, sizeof(status),
                                 modrinth_phase_cancellable(g_modrinth_view.phase)
                                     ? "Sodium + Iris install in progress - Circle cancels"
                                     : "Installing verified files - please wait...");
                        goto drawn;
                    }
                    bool switch_opengl =
                        sodium_iris_requires_opengl_backend(pp.version) &&
                        pp.graphics_backend != PROFILE_GRAPHICS_OPENGL;
                    if (raise_ram || switch_opengl) {
                        ProfileStore next = g_profiles;
                        if (raise_ram &&
                            (SODIUM_IRIS_RAM_MINIMUM < PROFILE_RAM_MIN ||
                             SODIUM_IRIS_RAM_MINIMUM > PROFILE_RAM_MAX ||
                             !profiles_set_ram(&next, detail_idx,
                                               SODIUM_IRIS_RAM_MINIMUM))) {
                            snprintf(status, sizeof(status),
                                     "Sodium + Iris: cannot raise profile memory");
                            logf("sodium+iris: RAM raise refused for %s",
                                 pp.name);
                            goto drawn;
                        }
                        if (switch_opengl &&
                            !profiles_set_graphics_backend(
                                &next, detail_idx, PROFILE_GRAPHICS_OPENGL)) {
                            snprintf(status, sizeof(status),
                                     "Sodium + Iris: could not set OpenGL backend");
                            logf("sodium+iris: could not set OpenGL backend for %s",
                                 pp.name);
                            goto drawn;
                        }
                        if (!profiles_save(PROFILE_CFG, &next)) {
                            snprintf(status, sizeof(status),
                                     "Sodium + Iris: could not save profile settings");
                            logf("sodium+iris: failed to save profile settings for %s",
                                 pp.name);
                            goto drawn;
                        }
                        g_profiles = next;
                        if (raise_ram)
                            logf("profile ram: %s -> %d MB (sodium+iris confirm)",
                                 g_profiles.items[detail_idx].name,
                                 SODIUM_IRIS_RAM_MINIMUM);
                        if (switch_opengl)
                            logf("profile graphics backend: %s -> opengl (sodium+iris confirm)",
                                 g_profiles.items[detail_idx].name);
                    }
                    char aerr[220] = "";
                    if (modrinth_sodium_iris_begin(
                            pp.name, pp.version, profiles_is_fabric(&pp),
                            aerr, sizeof(aerr)) != 0) {
                        snprintf(status, sizeof(status), "Sodium + Iris: %s",
                                 aerr[0] ? aerr : "could not start install");
                        logf("sodium+iris: start failed: %s", status);
                    } else {
                        modrinth_snapshot(&g_modrinth_view);
                        snprintf(status, sizeof(status), "%s",
                                 g_modrinth_view.message[0]
                                     ? g_modrinth_view.message
                                     : "Preparing Sodium + Iris install...");
                        logf("sodium+iris: started profile=%s mc=%s", pp.name,
                             pp.version);
                    }
                } else {
                    if (modrinth_busy() &&
                        modrinth_phase_cancellable(g_modrinth_view.phase)) {
                        if (modrinth_cancel()) {
                            snprintf(status, sizeof(status),
                                     "Cancelling Sodium + Iris install...");
                            logf("sodium+iris: cancel requested");
                        } else {
                            snprintf(status, sizeof(status),
                                     "Installing verified files - please wait...");
                        }
                    } else if (modrinth_busy()) {
                        page = P_PROFILE_DETAIL;
                        sel = 11;
                        snprintf(status, sizeof(status),
                                 "Sodium + Iris installation continues...");
                        logf("sodium+iris: back during final install");
                    } else {
                        page = P_PROFILE_DETAIL;
                        sel = 11;
                        snprintf(status, sizeof(status),
                                 "Sodium + Iris install cancelled.");
                        logf("sodium+iris: cancelled");
                    }
                }
                goto drawn;
            }
            if (page == P_PROFILE_FABRIC_API && fabric_api_busy()) {
                if (fabric_api_phase_cancellable(fabric_api_view.phase)) {
                    if (sel == 0) {
                        snprintf(status, sizeof(status),
                                 "Fabric API install in progress - Circle cancels");
                    } else {
                        fabric_api_cancel();
                        snprintf(status, sizeof(status),
                                 "Cancelling Fabric API install...");
                        logf("fabric api: cancel requested");
                    }
                } else if (sel == 0) {
                    snprintf(status, sizeof(status),
                             "Installing Fabric API - please wait...");
                } else {
                    page = P_PROFILE_DETAIL;
                    sel = 7;
                    snprintf(status, sizeof(status),
                             "Fabric API installation continues...");
                    logf("fabric api: back during final install");
                }
                goto drawn;
            }
            if (page == P_CRASH_REPORT) {
                report_qr_open = true;
                logf("report qr: opened (crash)");
                goto drawn;
            }
            if (page == P_WHATS_NEW) {
                page = (whats_new_return_page == P_WHATS_NEW)
                           ? P_HOME : whats_new_return_page;
                sel = whats_new_return_sel;
                whats_new_scroll = 0;
                logf("whats new closed");
                goto drawn;
            }
            if (install_busy() || g_download_active || g_check_active ||
                fabric_busy() || fabric_api_busy() || modrinth_busy()) {
                snprintf(status, sizeof(status), "Install in progress, please wait...");
                goto drawn;
            }
            if (page == P_VERSIONS && sel < g_version_count) {
                NativePreflight npf = native_preflight_version(g_versions[sel].id);
                if (native_preflight_refused(npf)) {
                    logf("versions: refused %s: %s", g_versions[sel].id,
                         npf.detail);
                    snprintf(status, sizeof(status), "%s", npf.status);
                    goto drawn;
                }
                if (!start_client_download(&g_versions[sel], false, false)) {
                    snprintf(status, sizeof(status), "Install in progress, please wait...");
                } else {
                    snprintf(status, sizeof(status), "Downloading client.jar for %s...",
                             g_versions[sel].id);
                }
                goto drawn;
            }
            if (page == P_PROFILES) {
                if (sel >= 0 && sel < g_profiles.count) {
                    detail_idx = sel;
                    page = P_PROFILE_DETAIL;
                    sel = 0;
                    logf("profile options: %s", g_profiles.items[detail_idx].name);
                    snprintf(status, sizeof(status), "Profile options: %s",
                             g_profiles.items[detail_idx].name);
                } else {
                    page = P_HOME;
                    sel = 0;
                    logf("back to home");
                }
                goto drawn;
            }
            if (page == P_PROFILE_DETAIL) {
                if (detail_idx < 0 || detail_idx >= g_profiles.count) {
                    page = P_PROFILES;
                    sel = 0;
                    goto drawn;
                }
                LaunchProfile &pp = g_profiles.items[detail_idx];
                int detail_item = profile_detail_row_item(sel, &pp);
                if (detail_item == 14) {
                    int np = profiles_next_performance((int)pp.performance);
                    ProfileStore next = g_profiles;
                    if (profiles_set_performance(&next, detail_idx, np) &&
                        profiles_save(PROFILE_CFG, &next)) {
                        g_profiles = next;
                        if (np == PROFILE_PERF_FAR)
                            snprintf(status, sizeof(status),
                                     "Profile performance: Far - can crash, especially on Vulkan versions.");
                        else
                            snprintf(status, sizeof(status),
                                     "Profile performance: %s",
                                     profiles_performance_label(np));
                        logf("profile performance: %s -> %s",
                             g_profiles.items[detail_idx].name,
                             profiles_performance_name(np));
                    } else {
                        snprintf(status, sizeof(status),
                                 "Failed to save profile performance setting");
                    }
                } else if (detail_item == 15) {
                    int nv = profiles_next_online_skins((int)pp.online_skins);
                    ProfileStore next = g_profiles;
                    if (profiles_set_online_skins(&next, detail_idx, nv) &&
                        profiles_save(PROFILE_CFG, &next)) {
                        g_profiles = next;
                        snprintf(status, sizeof(status),
                                 "Online skins (needs internet): %s",
                                 profiles_online_skins_label(nv));
                        logf("profile online skins: %s -> %s",
                             g_profiles.items[detail_idx].name,
                             profiles_online_skins_name(nv));
                    } else {
                        snprintf(status, sizeof(status),
                                 "Failed to save online skins setting");
                    }
                } else if (detail_item == 16) {
                    int nv = profiles_next_native_controller(
                        (int)pp.native_controller);
                    ProfileStore next = g_profiles;
                    if (profiles_set_native_controller(&next, detail_idx, nv) &&
                        profiles_save(PROFILE_CFG, &next)) {
                        g_profiles = next;
                        if (nv)
                            snprintf(status, sizeof(status),
                                     "Native controller (mods): On (Experimental) - requires a controller mod or the pad won't work in game.");
                        else
                            snprintf(status, sizeof(status),
                                     "Native controller (mods): Off");
                        logf("profile native controller: %s -> %s",
                             g_profiles.items[detail_idx].name,
                             profiles_native_controller_name(nv));
                    } else {
                        snprintf(status, sizeof(status),
                                 "Failed to save native controller setting");
                    }
                } else if (detail_item == 17) {
                    page = P_PROFILES;
                    sel = detail_idx;
                } else if (sel == 0) {
                    ProfileStore next = g_profiles;
                    if (profiles_set_active(&next, detail_idx) &&
                        profiles_save(PROFILE_CFG, &next)) {
                        g_profiles = next;
                        logf("profile active: %s -> version %s", pp.name, pp.version);
                        refresh_overrides(false, NULL);
                        snprintf(status, sizeof(status),
                                 "Active profile: %s (Minecraft %s)", pp.name, pp.version);
                    } else {
                        snprintf(status, sizeof(status),
                                 "Failed to save launch_profiles.cfg");
                    }
                } else if (sel == 1) {
                    int nv = next_ram_preset(pp.ram_mb);
                    ProfileStore next = g_profiles;
                    if (profiles_set_ram(&next, detail_idx, nv) &&
                        profiles_save(PROFILE_CFG, &next)) {
                        g_profiles = next;
                        snprintf(status, sizeof(status), "Profile memory: %d MB", nv);
                        logf("profile ram: %s -> %d MB", pp.name, nv);
                    } else {
                        snprintf(status, sizeof(status),
                                 "Failed to save profile memory setting");
                    }
                } else if (sel == 2 || sel == 3) {
                    bool is_rename = (sel == 3);
                    uint32_t prev_buttons = input_stop_for_ime(&in);
                    const char *cur = is_rename ? pp.name : pp.jvm_args;
                    logf("ime: opening profile %s dialog (profile=%s)",
                         is_rename ? "rename" : "jvm options", pp.name);
                    char shown[128];
                    snprintf(shown, sizeof(shown), "%s", cur);
                    bool opened;
                    if (is_rename) {
                        opened = ime.open("Profile name",
                                          "Profile name (same name on disk moves)", shown,
                                          PROFILE_NAME_MAX - 1, uid);
                    } else {
                        opened = ime.open("Extra JVM options",
                                          "Space-separated -XX options; empty = none", shown,
                                          PROFILE_JVM_ARGS_MAX - 1, uid);
                    }
                    if (!opened) {
                        snprintf(status, sizeof(status),
                                 is_rename ? "Rename failed: could not open keyboard dialog"
                                           : "JVM options failed: could not open keyboard dialog");
                        input_restart_after_dialog(&in, prev_buttons);
                    } else {
                        ime_purpose = is_rename ? IME_PROFILE_RENAME : IME_PROFILE_JVM;
                    }
                } else if (sel == 4) {
                    page = P_PROFILE_DELETE;
                    sel = 0;
                    logf("profile delete confirm: %s", pp.name);
                } else if (sel == 5) {
                    int wsel = 0;
                    world_open_profile(&pp, &wsel);
                    page = P_WORLDS;
                    sel = 0;
                    if (g_world_job_active)
                        snprintf(status, sizeof(status), "Scanning worlds...");
                    else
                        snprintf(status, sizeof(status),
                                 "Could not start world scan");
                    logf("worlds: open profile %s", pp.name);
                } else if (sel == 6) {
                    screenshot_open_profile(&pp, &sel);
                    shot_list_sel = sel;
                    page = P_SCREENSHOTS;
                    snprintf(status, sizeof(status), "Screenshots: %d found",
                             g_shots.count);
                } else if (sel == 7) {
                    if (!profiles_is_fabric(&pp)) {
                        snprintf(status, sizeof(status),
                                 "Fabric API requires a Fabric profile.");
                        logf("fabric api: refused for non-Fabric profile %s",
                             pp.name);
                    } else {
                        page = P_PROFILE_FABRIC_API;
                        sel = 0;
                        logf("fabric api confirm: %s (MC %s)", pp.name, pp.version);
                        snprintf(status, sizeof(status),
                                 "Install Fabric API for %s?", pp.name);
                    }
                } else if (sel == 8) {
                    resource_packs_open_profile(&pp, &sel);
                    page = P_RESOURCE_PACKS;
                    snprintf(status, sizeof(status), "Resource packs: %d found",
                             g_resource_packs.count);
                } else if (sel == 9) {
                    int nv = profiles_next_color((int)pp.color);
                    ProfileStore next = g_profiles;
                    if (profiles_set_color(&next, detail_idx, nv) &&
                        profiles_save(PROFILE_CFG, &next)) {
                        g_profiles = next;
                        snprintf(status, sizeof(status), "Profile color: %s",
                                 profiles_color_label(nv));
                        logf("profile color: %s -> %s",
                             g_profiles.items[detail_idx].name,
                             profiles_color_name(nv));
                    } else {
                        snprintf(status, sizeof(status),
                                 "Failed to save profile color setting");
                    }
                } else if (sel == 10) {
                    modrinth_profile_idx = detail_idx;
                    modrinth_filter = profiles_is_fabric(&pp)
                                          ? MODRINTH_TYPE_MOD
                                          : MODRINTH_TYPE_RESOURCEPACK;
                    modrinth_mode = 0;
                    modrinth_query[0] = '\0';
                    modrinth_confirm_version[0] = '\0';
                    modrinth_confirm_path[0] = '\0';
                    char aerr[160] = "";
                    if (modrinth_refresh_begin(pp.name, pp.version,
                                               profiles_is_fabric(&pp),
                                               modrinth_filter, aerr,
                                               sizeof(aerr)) != 0) {
                        snprintf(status, sizeof(status), "Modrinth: %s",
                                 aerr[0] ? aerr : "could not start browser");
                        logf("modrinth: open failed: %s", status);
                    } else {
                        page = P_MODRINTH;
                        sel = 0;
                        modrinth_snapshot(&g_modrinth_view);
                        snprintf(status, sizeof(status), "%s",
                                 g_modrinth_view.message[0]
                                     ? g_modrinth_view.message
                                     : "Loading installed Modrinth files...");
                        logf("modrinth: opened profile=%s mc=%s fabric=%d",
                             pp.name, pp.version,
                             profiles_is_fabric(&pp) ? 1 : 0);
                    }
                } else if (sel == 11) {
                    char sreason[220] = "";
                    SodiumIrisSupport sst =
                        sodium_iris_profile_state(&pp, sreason,
                                                  sizeof(sreason));
                    page = P_PROFILE_SODIUM_IRIS;
                    sel = 0;
                    snprintf(status, sizeof(status), "%s",
                             sst == SODIUM_IRIS_SUPPORTED
                                 ? "Sodium + Iris install (confirm)"
                                 : sreason);
                    logf("sodium+iris: open profile=%s mc=%s support=%d",
                         pp.name, pp.version, (int)sst);
                } else if (sel == 12) {
                    int nr = profiles_next_resolution(pp.resolution_h);
                    ProfileStore next = g_profiles;
                    if (profiles_set_resolution(&next, detail_idx, nr) &&
                        profiles_save(PROFILE_CFG, &next)) {
                        g_profiles = next;
                        snprintf(status, sizeof(status),
                                 "Profile resolution: %s",
                                 profiles_resolution_label(nr));
                        logf("profile resolution: %s -> %s", pp.name,
                             profiles_resolution_name(nr));
                    } else {
                        snprintf(status, sizeof(status),
                                 "Failed to save profile resolution setting");
                    }
                } else if (sel == 13 &&
                           profile_graphics_backend_available(&pp)) {
                    int nb = profiles_next_graphics_backend(
                        (int)pp.graphics_backend);
                    ProfileStore next = g_profiles;
                    if (profiles_set_graphics_backend(&next, detail_idx, nb) &&
                        profiles_save(PROFILE_CFG, &next)) {
                        g_profiles = next;
                        snprintf(status, sizeof(status),
                                 "Profile graphics backend: %s",
                                 profiles_graphics_backend_label(nb));
                        logf("profile graphics backend: %s -> %s",
                             g_profiles.items[detail_idx].name,
                             profiles_graphics_backend_name(nb));
                    } else {
                        snprintf(status, sizeof(status),
                                 "Failed to save profile graphics backend setting");
                    }
                } else {
                    page = P_PROFILES;
                    sel = detail_idx;
                }
                goto drawn;
            }
            if (page == P_PROFILE_FABRIC_API) {
                if (detail_idx < 0 || detail_idx >= g_profiles.count) {
                    page = P_PROFILES;
                    sel = 0;
                    goto drawn;
                }
                LaunchProfile &pp = g_profiles.items[detail_idx];
                if (sel == 0) {
                    if (!profiles_is_fabric(&pp)) {
                        snprintf(status, sizeof(status),
                                 "Fabric API requires a Fabric profile.");
                    } else {
                        char aerr[160] = "";
                        if (fabric_api_begin(pp.version, pp.name, aerr,
                                             sizeof(aerr)) != 0) {
                            snprintf(status, sizeof(status), "Fabric API: %s",
                                     aerr[0] ? aerr : "could not start install");
                        } else {
                            fabric_api_snapshot(&fabric_api_view);
                            snprintf(status, sizeof(status), "%s",
                                     fabric_api_view.message[0]
                                         ? fabric_api_view.message
                                         : "Fetching Fabric API version list...");
                        }
                    }
                } else {
                    page = P_PROFILE_DETAIL;
                    sel = 7;
                    logf("fabric api: back to profile");
                    snprintf(status, sizeof(status), "Fabric API install cancelled.");
                }
                goto drawn;
            }
            if (page == P_PROFILE_DELETE) {
                if (detail_idx < 0 || detail_idx >= g_profiles.count) {
                    page = P_PROFILES;
                    sel = 0;
                    goto drawn;
                }
                if (sel == 0) {
                    char dname[PROFILE_NAME_MAX];
                    snprintf(dname, sizeof(dname), "%s", g_profiles.items[detail_idx].name);
                    ProfileStore next = g_profiles;
                    if (!profiles_remove(&next, detail_idx)) {
                        snprintf(status, sizeof(status),
                                 "Cannot delete the last profile.");
                    } else if (!profiles_save(PROFILE_CFG, &next)) {
                        snprintf(status, sizeof(status),
                                 "Delete failed: could not save launch_profiles.cfg");
                    } else {
                        g_profiles = next;
                        int ai = g_profiles.active;
                        if (ai < 0 || ai >= g_profiles.count) ai = 0;
                        detail_idx = ai;
                        page = P_PROFILES;
                        sel = ai;
                        logf("profile deleted: %s (game folder kept)", dname);
                        snprintf(status, sizeof(status),
                                 "Deleted profile %s; game folder kept", dname);
                    }
                } else {
                    page = P_PROFILE_DETAIL;
                    sel = 4;
                }
                goto drawn;
            }
            if (page == P_WORLDS) {
                if (sel >= 0 && sel < g_worlds.count) {
                    char wname[WORLD_NAME_MAX];
                    snprintf(wname, sizeof(wname), "%s",
                             g_worlds.items[sel].display_name);
                    snprintf(g_world_selected_folder,
                             sizeof(g_world_selected_folder), "%s",
                             g_worlds.items[sel].folder);
                    g_world_selected_backup[0] = '\0';
                    page = P_WORLD_DETAIL;
                    sel = 0;
                    logf("world options: %s", g_world_selected_folder);
                    snprintf(status, sizeof(status), "World options: %s", wname);
                } else {
                    page = P_PROFILE_DETAIL;
                    sel = 5;
                }
                goto drawn;
            }
            if (page == P_WORLD_DETAIL) {
                int wi = world_find_folder_index(g_world_selected_folder);
                if (wi < 0) {
                    page = P_WORLDS;
                    sel = 0;
                    goto drawn;
                }
                if (sel == 0) {
                    if (world_manager_backup(g_world_game_dir,
                                             g_world_selected_folder,
                                             g_world_profile_name,
                                             "/data/tessel/backups") == 0) {
                        g_world_job_active = true;
                        world_manager_snapshot(&g_world_view);
                        snprintf(status, sizeof(status), "Backing up world...");
                        logf("worlds: backup start world=%s",
                             g_world_selected_folder);
                    } else {
                        snprintf(status, sizeof(status),
                                 "Could not start backup");
                    }
                } else if (sel == 1) {
                    if (world_manager_scan_backups("/data/tessel/backups",
                                                   g_world_selected_folder) == 0) {
                        g_world_job_active = true;
                        world_manager_snapshot(&g_world_view);
                        g_world_backups.count = 0;
                        page = P_WORLD_BACKUPS;
                        sel = 0;
                        snprintf(status, sizeof(status), "Loading backups...");
                        logf("worlds: backups scan start world=%s",
                             g_world_selected_folder);
                    } else {
                        snprintf(status, sizeof(status),
                                 "Could not start backup list");
                    }
                } else if (sel == 2) {
                    page = P_WORLD_DELETE;
                    sel = 0;
                    logf("world delete confirm: %s", g_world_selected_folder);
                } else {
                    page = P_WORLDS;
                    sel = wi;
                }
                goto drawn;
            }
            if (page == P_WORLD_BACKUPS) {
                if (sel >= 0 && sel < g_world_backups.count) {
                    snprintf(g_world_selected_backup,
                             sizeof(g_world_selected_backup), "%s",
                             g_world_backups.items[sel].id);
                    page = P_WORLD_RESTORE;
                    sel = 0;
                    logf("world restore confirm: %s backup=%s",
                         g_world_selected_folder, g_world_selected_backup);
                } else {
                    page = P_WORLD_DETAIL;
                    sel = 1;
                }
                goto drawn;
            }
            if (page == P_WORLD_RESTORE) {
                if (sel == 0) {
                    if (world_manager_restore(g_world_game_dir,
                                              g_world_selected_folder,
                                              g_world_profile_name,
                                              "/data/tessel/backups",
                                              g_world_selected_backup) == 0) {
                        g_world_job_active = true;
                        world_manager_snapshot(&g_world_view);
                        snprintf(status, sizeof(status), "Verifying backup...");
                        logf("worlds: restore start world=%s backup=%s",
                             g_world_selected_folder, g_world_selected_backup);
                    } else {
                        snprintf(status, sizeof(status),
                                 "Restore failed: could not start");
                    }
                } else {
                    page = P_WORLD_BACKUPS;
                    int bi = world_find_backup_index(g_world_selected_backup);
                    sel = bi >= 0 ? bi : 0;
                    logf("restore cancelled");
                }
                goto drawn;
            }
            if (page == P_WORLD_DELETE) {
                if (sel == 0) {
                    if (world_manager_delete(g_world_game_dir,
                                             g_world_selected_folder,
                                             g_world_profile_name,
                                             "/data/tessel/backups") == 0) {
                        g_world_job_active = true;
                        world_manager_snapshot(&g_world_view);
                        snprintf(status, sizeof(status),
                                 "Creating safety backup...");
                        logf("worlds: delete start world=%s",
                             g_world_selected_folder);
                    } else {
                        snprintf(status, sizeof(status),
                                 "Delete failed: could not start");
                    }
                } else {
                    page = P_WORLD_DETAIL;
                    sel = 2;
                    logf("delete cancelled");
                }
                goto drawn;
            }
            if (page == P_SCREENSHOTS) {
                if (sel >= 0 && sel < g_shots.count) {
                    shot_list_sel = sel;
                    page = P_SCREENSHOT_VIEW;
                    sel = shot_list_sel;
                    logf("screenshot view: %s", g_shots.names[sel]);
                } else {
                    screenshot_leave_page();
                    page = P_PROFILE_DETAIL;
                    sel = 6;
                }
                goto drawn;
            }
            if (page == P_SCREENSHOT_VIEW) {
                shot_list_sel = sel;
                page = P_SCREENSHOTS;
                goto drawn;
            }
            if (page == P_RESOURCE_PACKS) {
                if (detail_idx < 0 || detail_idx >= g_profiles.count) {
                    page = P_PROFILES;
                    sel = 0;
                    goto drawn;
                }
                if (sel >= 0 && sel < g_resource_packs.count) {
                    char pname[RESOURCE_PACK_NAME_MAX];
                    snprintf(pname, sizeof(pname), "%s",
                             g_resource_packs.items[sel].name);
                    bool enable = !g_resource_packs.items[sel].enabled;
                    char gd[256] = "/data/tessel/game";
                    char rerr[160] = "";
                    if (!profiles_game_dir(&g_profiles.items[detail_idx], gd,
                                           sizeof(gd))) {
                        snprintf(status, sizeof(status),
                                 "Resource packs: profile folder invalid");
                    } else if (!profile_perms_ensure_dir("/data/tessel", gd,
                                                         NULL, rerr,
                                                         sizeof(rerr))) {
                        snprintf(status, sizeof(status),
                                 "Resource packs: invalid profile folder: %s",
                                 rerr[0] ? rerr : "unsafe path");
                    } else if (!resource_packs_set_enabled(gd, pname, enable, rerr,
                                                           sizeof(rerr))) {
                        snprintf(status, sizeof(status),
                                 "Resource pack update failed: %s",
                                 rerr[0] ? rerr : "could not update options.txt");
                        logf("resourcepacks: toggle failed %s: %s", pname, status);
                    } else {
                        char lerr[160] = "";
                        int n = resource_packs_list(gd, &g_resource_packs, lerr,
                                                    sizeof(lerr));
                        if (sel > g_resource_packs.count) sel = g_resource_packs.count;
                        if (sel < 0) sel = 0;
                        snprintf(status, sizeof(status), "Resource pack %s: %s",
                                 pname, enable ? "enabled" : "disabled");
                        logf("resourcepacks: %s %s (%d packs)", pname,
                             enable ? "enabled" : "disabled", n);
                        if (lerr[0]) logf("resourcepacks: options warning: %s", lerr);
                    }
                } else {
                    page = P_PROFILE_DETAIL;
                    sel = 8;
                }
                goto drawn;
            }
            const LaunchProfile *dp =
                (detail_idx >= 0 && detail_idx < g_profiles.count)
                    ? &g_profiles.items[detail_idx] : NULL;
            int action_item = (page == P_PROFILE_DETAIL)
                                  ? profile_detail_row_item(sel, dp) : sel;
            Action a;
            if (page == P_CONTROLS_BINDINGS) {
                int na = controls_action_count(g_controls_bind_profile);
                if (sel == 0) a = A_CONTROLS_BIND_PROFILE_CYCLE;
                else if (sel >= 1 && sel <= na) a = A_CONTROLS_BIND_CYCLE;
                else if (sel == na + 1) a = A_CONTROLS_BIND_RESET;
                else a = A_BACK;
            } else {
                a = (page == P_VERSIONS) ? A_BACK
                  : (action_item >= 0 &&
                     action_item < PAGE_NITEMS[page])
                        ? PAGE_ITEMS[page][action_item].action : A_BACK;
            }
            logf("activate %s", item_label(page, sel, detail_idx, label,
                                           sizeof(label)));
            if (a == A_PLAY) {
                AuthStatus pa;
                auth_snapshot(&pa);
                int pdec = play_launch_decision(&pa, auth_refresh_waiting(),
                                                had_saved_account_at_start);
                if (pdec == PLAY_DECISION_WAIT_REFRESH) {
                    play_waiting_refresh = true;
                    snprintf(status, sizeof(status),
                             "Play: refreshing sign-in, please wait...");
                    logf("play: waiting for sign-in refresh before online launch");
                    goto drawn;
                }
                if (pdec == PLAY_DECISION_ASK_OFFLINE) {
                    page = P_PLAY_OFFLINE_CONFIRM;
                    sel = 0;
                    snprintf(status, sizeof(status),
                             "Couldn't sign in. Play offline?");
                    logf("play: sign-in/refresh failed; asking to play offline");
                    goto drawn;
                }
                play_waiting_refresh = false;
                bool offline = (pdec == PLAY_DECISION_OFFLINE);
                logf("play: Home Play mode=%s", offline ? "offline" : "online");
                start_play_flow(offline, &in, &face, &scene, &ui, status,
                                sizeof(status));
                goto drawn;
            } else switch (a) {
                case A_PLAY_OFFLINE_CONFIRM:
                    play_waiting_refresh = false;
                    page = P_HOME;
                    sel = 0;
                    logf("play: sign-in failed; user chose offline");
                    start_play_flow(true, &in, &face, &scene, &ui, status,
                                    sizeof(status));
                    break;
                case A_RENAME_OFFLINE: {
                    uint32_t prev_buttons = input_stop_for_ime(&in);
                    auth_snapshot(&auth_view);
                    const char *cur = auth_view.offline_name[0]
                        ? auth_view.offline_name : "OfflinePlayer";
                    logf("ime: opening offline rename dialog (current=%s)", cur);
                    if (!ime.open("Offline account name",
                                  "1-16 letters, numbers or _", cur, 16, uid)) {
                        snprintf(status, sizeof(status),
                                 "Rename failed: could not open keyboard dialog");
                        input_restart_after_dialog(&in, prev_buttons);
                    } else {
                        ime_purpose = IME_OFFLINE_RENAME;
                    }
                    break;
                }
                case A_OPEN_PROFILES:
                    profiles_sync_and_save();
                    page = P_PROFILES;
                    sel = (g_profiles.active >= 0 && g_profiles.active < g_profiles.count)
                        ? g_profiles.active : 0;
                    break;
                case A_OPEN_ACCOUNTS: page = P_ACCOUNTS; sel = 0; break;
                case A_OPEN_VERSIONS:
                    if (!g_versions_loaded && !g_manifest_active) {
                        snprintf(status, sizeof(status), "Loading version list...");
                        if (!start_manifest_load()) {
                            snprintf(status, sizeof(status),
                                     "Versions: could not start version list load");
                        }
                    }
                    if (g_versions_loaded) {
                        filter_versions_for_ui();
                        snprintf(status, sizeof(status),
                                 "Loaded %d versions (snapshots %s)",
                                 g_version_count,
                                 g_show_snapshots ? "shown" : "hidden");
                    }
                    page = P_VERSIONS;
                    sel = 0;
                    break;
                case A_OPEN_SETTINGS:
                    refresh_overrides(false, NULL);
                    page = P_SETTINGS;
                    sel = 0;
                    break;
                case A_OPEN_CONTROLS: page = P_CONTROLS; sel = 0; break;
                case A_OPEN_CONTROLS_BINDINGS:
                    page = P_CONTROLS_BINDINGS;
                    sel = 0;
                    g_controls_bind_profile = CTRL_PROFILE_MENU;
                    snprintf(status, sizeof(status),
                             "Button remapping: Menus profile");
                    logf("controls bindings: opened from controls");
                    break;
                case A_CONTROLS_BIND_PROFILE_CYCLE: {
                    int old_profile = g_controls_bind_profile;
                    int old_na = controls_action_count(old_profile);
                    g_controls_bind_profile =
                        old_profile == CTRL_PROFILE_MENU
                            ? CTRL_PROFILE_GAME : CTRL_PROFILE_MENU;
                    int na = controls_action_count(g_controls_bind_profile);
                    int n = 1 + na + 2;
                    if (sel == old_na + 2) sel = na + 2;      // stay on Back
                    else if (sel == old_na + 1) sel = na + 1; // stay on Reset
                    else if (sel >= n) sel = n - 1;
                    snprintf(status, sizeof(status), "Button remapping: %s profile",
                             g_controls_bind_profile == CTRL_PROFILE_MENU
                                 ? "Menus" : "In-game");
                    logf("controls bindings: profile=%d",
                         g_controls_bind_profile);
                    break;
                }
                case A_CONTROLS_BIND_CYCLE:
                    if (sel >= 1 &&
                        sel <= controls_action_count(g_controls_bind_profile)) {
                        int profile = g_controls_bind_profile;
                        int action = sel - 1;
                        int cur = controls_binding(&controls, profile, action);
                        int chosen = -1;
                        for (int step = 1; step <= CTRL_BTN_COUNT; step++) {
                            int cand = (cur + step) % CTRL_BTN_COUNT;
                            if (controls_binding_allowed(&controls, profile,
                                                         action, cand)) {
                                chosen = cand;
                                break;
                            }
                        }
                        if (chosen >= 0) {
                            ControlSettings old_controls = controls;
                            char berr[160] = "";
                            if (controls_set_binding(&controls, profile, action,
                                                     chosen, berr, sizeof(berr))) {
                                if (controls_save("/data/tessel/controls.cfg",
                                                  &controls)) {
                                    char cmsg[220] = "";
                                    if (controls_binding_conflict_desc(
                                            &controls, profile, cmsg,
                                            sizeof(cmsg))) {
                                        snprintf(status, sizeof(status),
                                                 "%s = %s (conflict: %s)",
                                                 controls_action_label(profile, action),
                                                 controls_button_name(chosen), cmsg);
                                    } else {
                                        snprintf(status, sizeof(status),
                                                 "%s = %s",
                                                 controls_action_label(profile, action),
                                                 controls_button_name(chosen));
                                    }
                                    logf("controls bindings: profile=%d action=%s button=%s",
                                         profile,
                                         controls_action_key(profile, action),
                                         controls_button_name(chosen));
                                } else {
                                    controls = old_controls;
                                    snprintf(status, sizeof(status),
                                             "Controls: failed to save controls.cfg");
                                }
                            } else {
                                snprintf(status, sizeof(status),
                                         "Button mapping blocked: %s", berr);
                            }
                        } else {
                            snprintf(status, sizeof(status),
                                     "No free button: move another action first");
                        }
                    }
                    break;
                case A_CONTROLS_BIND_RESET: {
                    ControlSettings old_controls = controls;
                    controls_reset_bindings(&controls);
                    if (controls_save("/data/tessel/controls.cfg", &controls)) {
                        snprintf(status, sizeof(status),
                                 "Button mappings reset to default");
                        logf("controls bindings: reset to default");
                    } else {
                        controls = old_controls;
                        snprintf(status, sizeof(status),
                                 "Controls: failed to save controls.cfg");
                    }
                    break;
                }
                case A_DISABLE_OVERRIDES:
                    page = P_DISABLE_OVERRIDES_CONFIRM;
                    sel = 0;
                    snprintf(status, sizeof(status),
                             "Confirm disabling runtime_env.cfg");
                    logf("overrides disable confirm opened");
                    break;
                case A_DISABLE_OVERRIDES_CONFIRM:
                    if (sel == 0) {
                        char derr[192] = "";
                        if (overrides_disable_runtime_env("/data/tessel", derr,
                                                          sizeof(derr))) {
                            refresh_overrides(false, NULL);
                            page = P_SETTINGS;
                            sel = 10;
                            snprintf(status, sizeof(status),
                                     "Renamed runtime_env.cfg to runtime_env.cfg.disabled");
                            logf("overrides: disabled runtime_env.cfg -> runtime_env.cfg.disabled");
                        } else {
                            page = P_SETTINGS;
                            sel = 10;
                            snprintf(status, sizeof(status), "Disable failed: %s",
                                     derr[0] ? derr : "could not rename file");
                            logf("overrides: disable failed: %s",
                                 derr[0] ? derr : "unknown error");
                        }
                    } else {
                        page = P_SETTINGS;
                        sel = 10;
                        snprintf(status, sizeof(status), "Disable cancelled.");
                        logf("overrides disable cancelled");
                    }
                    break;
                case A_OPEN_SETTINGS_BACKUP:
                    page = P_SETTINGS_BACKUP;
                    sel = 0;
                    break;
                case A_OPEN_WHATS_NEW:
                    whats_new_return_page = P_SETTINGS;
                    whats_new_return_sel = 7;
                    page = P_WHATS_NEW;
                    sel = 0;
                    whats_new_scroll = 0;
                    snprintf(status, sizeof(status), "What's new in Tessel %s",
                             TESSEL_VERSION);
                    logf("whats new opened from settings");
                    break;
                case A_EXPORT_SETTINGS: {
                    TesselSettingsBackup backup;
                    memset(&backup, 0, sizeof(backup));
                    backup.controls = controls;
                    backup.diagnostics = diagnostics;
                    backup.profiles = g_profiles;
                    char berr[192] = "";
                    if (settings_backup_write(SETTINGS_BACKUP_PATH, &backup,
                                              berr, sizeof(berr))) {
                        snprintf(status, sizeof(status),
                                 "Exported settings and %d profiles to %s",
                                 backup.profiles.count, SETTINGS_BACKUP_PATH);
                        logf("settings backup: exported %d profiles",
                             backup.profiles.count);
                    } else {
                        snprintf(status, sizeof(status), "Export failed: %s",
                                 berr[0] ? berr : "could not write backup file");
                        logf("settings backup: export failed: %s", berr);
                    }
                    break;
                }
                case A_IMPORT_SETTINGS:
                    page = P_SETTINGS_IMPORT_CONFIRM;
                    sel = 0;
                    break;
                case A_IMPORT_CONFIRM: {
                    TesselSettingsBackup backup;
                    char berr[192] = "";
                    bool ok = settings_backup_read(SETTINGS_BACKUP_PATH, &backup,
                                                   berr, sizeof(berr));
                    if (ok)
                        ok = settings_backup_apply(&backup,
                                                   "/data/tessel/controls.cfg",
                                                   "/data/tessel/diagnostics.cfg",
                                                   PROFILE_CFG,
                                                   berr, sizeof(berr));
                    if (ok) {
                        controls = backup.controls;
                        diagnostics = backup.diagnostics;
                        g_profiles = backup.profiles;
                        page = P_SETTINGS_BACKUP;
                        sel = 1;
                        snprintf(status, sizeof(status),
                                 "Imported settings and %d profiles from %s",
                                 backup.profiles.count, SETTINGS_BACKUP_PATH);
                        logf("settings backup: imported %d profiles",
                             backup.profiles.count);
                        refresh_overrides(false, NULL);
                    } else {
                        page = P_SETTINGS_BACKUP;
                        sel = 1;
                        snprintf(status, sizeof(status), "Import failed: %s",
                                 berr[0] ? berr : "could not apply backup");
                        logf("settings backup: import failed: %s", berr);
                    }
                    break;
                }
                case A_REPORT_BUG:
                    report_qr_open = true;
                    logf("report qr: opened (settings)");
                    break;
                case A_OPEN_CRASH_REPORT: {
                    refresh_overrides(false, NULL);
                    const LaunchProfile *ap = profiles_active(&g_profiles);
                    char gd[256] = "/data/tessel/game";
                    char pname[CRASH_PROFILE_MAX] = "";
                    char pver[CRASH_VERSION_MAX] = "";
                    if (ap && profiles_game_dir(ap, gd, sizeof(gd))) {
                        snprintf(pname, sizeof(pname), "%s", ap->name);
                        snprintf(pver, sizeof(pver), "%s", ap->version);
                    }
                    AuthStatus ca;
                    auth_snapshot(&ca);
                    crash_load_for_ui(gd, pname, pver, NULL, NULL, &ca,
                                      &g_crash_view);
                    crash_return_page = P_SETTINGS;
                    crash_return_sel = sel;
                    crash_scroll = 0;
                    report_qr_open = false;
                    page = P_CRASH_REPORT;
                    sel = 0;
                    snprintf(status, sizeof(status),
                             "Crash report: %d line(s)", g_crash_view.line_count);
                    logf("crash: opened report for profile=%s version=%s lines=%d",
                         pname, pver, g_crash_view.line_count);
                    break;
                }
                case A_INSTALL_FABRIC: {
                    const LaunchProfile *ap = profiles_active(&g_profiles);
                    char fver[64], fprof[64];
                    snprintf(fver, sizeof(fver), "%s",
                             (ap && ap->version[0]) ? ap->version : MC_VERSION_ID);
                    if (ap && profiles_is_fabric(ap))
                        snprintf(fprof, sizeof(fprof), "%s", ap->name);
                    else
                        snprintf(fprof, sizeof(fprof), "Fabric %s", fver);
                    if (start_install_check(fver, fprof, false, "", false, true)) {
                        snprintf(status, sizeof(status),
                                 "Checking Minecraft %s for Fabric...", fver);
                    } else {
                        snprintf(status, sizeof(status), "Fabric: could not start check");
                    }
                    break;
                }
                case A_DIAG_CYCLE:
                    diagnostics_cycle(&diagnostics);
                    if (diagnostics_save("/data/tessel/diagnostics.cfg", &diagnostics)) {
                        snprintf(status, sizeof(status), "Diagnostic logging: %s",
                                 diagnostics_value(&diagnostics));
                    } else {
                        snprintf(status, sizeof(status),
                                 "Diagnostic logging: failed to save diagnostics.cfg");
                    }
                    logf("diagnostics: verbose_logs=%d", diagnostics.verbose_logs);
                    break;
                case A_UPDATE_CHECK:
                    update_check_begin_manual(status, sizeof(status));
                    break;
                case A_UPDATE_QUIET_CYCLE: {
                    UpdateCheckSettings next;
                    if (update_check_settings_cycle(UPDATE_CHECK_CFG_PATH, &next)) {
                        g_update_check_settings = next;
                        snprintf(status, sizeof(status),
                                 "Quiet startup check: %s",
                                 next.quiet_check ? "On" : "Off");
                        logf("update: quiet_check=%d",
                             next.quiet_check ? 1 : 0);
                    } else {
                        snprintf(status, sizeof(status),
                                 "Update check settings: failed to save update_check.cfg");
                        logf("update: failed to save %s", UPDATE_CHECK_CFG_PATH);
                    }
                    break;
                }
                case A_CONTROL_CYCLE:
                    if (sel >= 0 && sel < CTRL_OPT_COUNT) {
                        controls_cycle(&controls, sel);
                        if (controls_save("/data/tessel/controls.cfg", &controls)) {
                            snprintf(status, sizeof(status), "Controls: %s = %s",
                                     controls_option_label(sel),
                                     controls_option_value(&controls, sel));
                        } else {
                            snprintf(status, sizeof(status), "Controls: failed to save controls.cfg");
                        }
                        logf("controls: look=%d invert=%d sprint_toggle=%d swap_triggers=%d swap_face=%d deadzone=%d ime_chat_confirm=%d mouse_keyboard=%d mouse_sensitivity=%d",
                             controls.look_sensitivity, controls.invert_y, controls.sprint_toggle,
                             controls.swap_triggers, controls.swap_face, controls.deadzone,
                             controls.ime_chat_confirm, controls.mouse_keyboard,
                             controls.mouse_sensitivity);
                    }
                    break;
                case A_SIGNIN: auth_begin(); break;
                case A_NETTEST: start_net_test(status, sizeof(status)); break;
                case A_BACK:
                    if (page == P_CONTROLS_BINDINGS) { page = P_CONTROLS; sel = CTRL_OPT_COUNT; }
                    else if (page == P_CONTROLS) { page = P_SETTINGS; sel = 1; }
                    else if (page == P_SETTINGS_BACKUP) { page = P_SETTINGS; sel = 6; }
                    else if (page == P_SETTINGS_IMPORT_CONFIRM) { page = P_SETTINGS_BACKUP; sel = 1; }
                    else if (page == P_DISABLE_OVERRIDES_CONFIRM) { page = P_SETTINGS; sel = 10; }
                    else if (page == P_PLAY_OFFLINE_CONFIRM) {
                        page = P_HOME; sel = 0;
                        snprintf(status, sizeof(status), "Play cancelled.");
                        logf("play: offline prompt cancelled");
                    }
                    else { page = P_HOME; sel = 0; }
                    break;
                default: break;
            }
        }
        }
        }

drawn:
        if (g_preflight_nav != PREFLIGHT_NAV_NONE) {
            if (g_preflight_nav == PREFLIGHT_NAV_OFFLINE_CONFIRM) {
                page = P_PLAY_OFFLINE_CONFIRM;
                sel = 0;
            } else if (g_preflight_nav == PREFLIGHT_NAV_ACCOUNTS_OFFLINE) {
                page = P_ACCOUNTS;
                sel = 1;
            } else if (g_preflight_nav == PREFLIGHT_NAV_PROFILES) {
                int pidx = g_profiles.active;
                if (pidx < 0 || pidx >= g_profiles.count) pidx = 0;
                detail_idx = -1;
                page = P_PROFILES;
                sel = pidx;
            } else if (g_preflight_nav == PREFLIGHT_NAV_SETTINGS_FABRIC) {
                page = P_SETTINGS;
                sel = 4;
            }
            logf("play: preflight guidance opened (page=%d sel=%d)",
                 (int)page, sel);
            g_preflight_nav = PREFLIGHT_NAV_NONE;
            g_preflight_auto_open = false;
            g_preflight_startup_status[0] = '\0';
        }
        if (g_crash_open_requested) {
            g_crash_open_requested = false;
            AuthStatus ca;
            auth_snapshot(&ca);
            char gd[256];
            snprintf(gd, sizeof(gd), "%s",
                     crash_safe_game_dir(g_crash_pending_game_dir)
                         ? g_crash_pending_game_dir : "/data/tessel/game");
            crash_load_for_ui(gd, g_crash_pending_profile,
                              g_crash_pending_version,
                              g_crash_pending_error[0]
                                  ? g_crash_pending_error : NULL,
                              NULL, &ca, &g_crash_view);
            if (page != P_CRASH_REPORT) {
                crash_return_page = page;
                crash_return_sel = sel;
            }
            page = P_CRASH_REPORT;
            sel = 0;
            crash_scroll = 0;
            report_qr_open = false;
            snprintf(status, sizeof(status),
                     "Play failed - crash report opened.");
            logf("crash: launch failure page opened (%d lines)",
                 g_crash_view.line_count);
        }
        auth_snapshot(&auth_view);
        install_snapshot(&install_view);
        fabric_snapshot(&fabric_view);
        fabric_api_snapshot(&fabric_api_view);
        char leftover_world_name[160] = "";
        char leftover_world_path[512] = "";
        int leftover_world_count = 0;
        const LaunchProfile *home_profile = profiles_active(&g_profiles);
        char home_gd[256];
        if (home_profile && profiles_game_dir(home_profile, home_gd,
                                              sizeof(home_gd))) {
            leftover_world_count = legacy4j_find_complete_current_world(
                home_gd, leftover_world_name, sizeof(leftover_world_name),
                leftover_world_path, sizeof(leftover_world_path));
        }
        UiModel model;
        model.page = page;
        model.sel = sel;
        model.frame = frameID;
        model.versions = g_versions;
        model.version_count = g_version_count;
        model.versions_loaded = g_versions_loaded;
        model.show_snapshots = g_show_snapshots;
        model.auth = &auth_view;
        model.install_busy = install_busy();
        model.install = &install_view;
        model.status = status;
        model.controls = &controls;
        model.controls_bind_profile = g_controls_bind_profile;
        model.profiles = &g_profiles;
        model.current_world_name = leftover_world_name;
        model.current_world_path = leftover_world_path;
        model.current_world_count = leftover_world_count;
        model.overrides = &g_overrides;
        model.diagnostics = &diagnostics;
        model.fabric = &fabric_view;
        model.fabric_api = &fabric_api_view;
        model.profile_index = detail_idx;
        model.resource_packs = &g_resource_packs;
        model.screenshots = &g_shots;
        model.screenshot_index = sel;
        model.screenshot_name =
            (sel >= 0 && sel < g_shots.count &&
             (page == P_SCREENSHOTS || page == P_SCREENSHOT_VIEW))
                ? g_shots.names[sel] : "";
        model.screenshot_rgba = g_shot_image.rgba;
        model.screenshot_w = g_shot_image.width;
        model.screenshot_h = g_shot_image.height;
        model.screenshot_loading = g_shot_loading;
        model.screenshot_msg = g_shot_msg;
        model.crash = &g_crash_view;
        model.report_qr_url = (page == P_CRASH_REPORT)
                                  ? g_crash_issue_url : g_bug_report_url;
        model.crash_scroll = crash_scroll;
        model.report_qr_open = report_qr_open;
        model.worlds = &g_worlds;
        model.backups = &g_world_backups;
        model.world_folder = g_world_selected_folder;
        model.backup_id = g_world_selected_backup;
        model.world_job = &g_world_view;
        model.world_busy = g_world_job_active || world_manager_busy();
        model.whats_new = &g_whats_new_view;
        model.whats_new_scroll = whats_new_scroll;
        model.update_check = &g_update_ui.result;
        model.update_check_phase = (int)g_update_ui.phase;
        model.update_check_busy = g_update_ui.busy ||
                                  g_update_checker.busy();
        model.update_check_manual = g_update_ui.manual;
        model.update_quiet_check = g_update_check_settings.quiet_check;
        model.modrinth = &g_modrinth_view;
        model.modrinth_filter = modrinth_filter;
        model.modrinth_mode = modrinth_mode;
        model.modrinth_busy = modrinth_busy();
        ui.draw_dynamic(model);

        scene->SubmitFlip(frameID);
        scene->FrameWait(frameID);
        scene->FrameBufferSwap();
        if (frameID < 3) logf("frame %d done", frameID);
        frameID++;
    }
}
