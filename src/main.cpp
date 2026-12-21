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

#include "graphics.h"
#include "launcher_ui.h"
#include "loading_screen.h"
#include "text_render.h"
#include <cstdlib>
#include "log.h"
#include "http.h"
#include "auth.h"
#include "mc_version.h"
#include "mc_download.h"
#include "mc_install.h"
#include "mc_launch.h"
#include "jvm_runner.h"
#include "controls.h"
#include "profiles.h"
#include "diagnostics.h"
#include "launcher_ime.h"
#include "natives_sync.h"
#include "runtime_sync.h"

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

static bool mkdir_ok(const char *path) {
    if (mkdir(path, 0755) == 0 || errno == EEXIST) return true;
    logf("mkdir %s failed errno=%d", path, errno);
    return false;
}

static const int MAX_LOADED_VERSIONS = 1200;
static McVersion g_versions[MAX_LOADED_VERSIONS];          // UI view (snapshots optionally hidden)
static McVersion g_manifest_versions[MAX_LOADED_VERSIONS]; // full manifest for profile lookups
static int g_version_count = 0;
static int g_manifest_version_count = 0;
static bool g_versions_loaded = false;
static bool g_versions_filtered = false;

static int load_manifest_versions(char *err, size_t err_sz) {
    int n = 0;
    if (versions_load(g_manifest_versions, MAX_LOADED_VERSIONS, &n, err, err_sz) != 0)
        return -1;
    if (n < 0) n = 0;
    if (n > MAX_LOADED_VERSIONS) n = MAX_LOADED_VERSIONS;
    g_manifest_version_count = n;
    for (int i = 0; i < n; i++) g_versions[i] = g_manifest_versions[i];
    g_version_count = n;
    g_versions_loaded = true;
    g_versions_filtered = false;
    return 0;
}

static void filter_versions_for_ui(void) {
    if (g_versions_filtered) return;
    int kept = 0;
    for (int i = 0; i < g_manifest_version_count && kept < MAX_LOADED_VERSIONS; i++) {
        if (strcmp(g_manifest_versions[i].type, "snapshot") != 0)
            g_versions[kept++] = g_manifest_versions[i];
    }
    g_version_count = kept;
    g_versions_filtered = true;
}

static int find_manifest_version(const char *id, McVersion *out, char *err, size_t err_sz) {
    if (!g_versions_loaded) {
        if (load_manifest_versions(err, err_sz) != 0)
            return -1;
    }
    for (int i = 0; i < g_manifest_version_count; i++) {
        if (strcmp(g_manifest_versions[i].id, id) == 0) { *out = g_manifest_versions[i]; return 1; }
    }
    return 0;
}

static bool version_files_present(const char *version_id) {
    char json[384], jar[384];
    snprintf(json, sizeof(json), "/data/tessel/versions/%s/%s.json", version_id, version_id);
    snprintf(jar, sizeof(jar), "/data/tessel/versions/%s/client.jar", version_id);
    struct stat st;
    return stat(json, &st) == 0 && S_ISREG(st.st_mode) &&
           stat(jar, &st) == 0 && S_ISREG(st.st_mode);
}

static const char PROFILE_CFG[] = "/data/tessel/launch_profiles.cfg";
static ProfileStore g_profiles;

static bool profiles_sync_and_save(void) {
    bool changed = profiles_sync_installed(&g_profiles, "/data/tessel/versions");
    if (changed) profiles_save(PROFILE_CFG, &g_profiles);
    return changed;
}

static const char *item_label(Page page, int i, char *buf, size_t sz) {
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

    // Raw state from the polling thread.
    int raw_nav;
    bool raw_cross;
    bool raw_circle;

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
        cross = circle = false;
        raw_nav = 0;
        raw_cross = raw_circle = false;
        qh = qn = 0;
        stop_flag.store(false);
    }

    void poll_once() {
        raw_nav = 0;
        raw_cross = raw_circle = false;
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
    }

    void run() {
        while (!stop_flag.load(std::memory_order_relaxed)) {
            poll_once();
            if (raw_nav != 0 || raw_cross || raw_circle) {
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
        cross = circle = false;
        std::lock_guard<std::mutex> lk(qlock);
        while (qn > 0) {
            int e = q[qh];
            qh = (qh + 1) % QN;
            qn--;
            if (e == -1 || e == 1) nav += e;
            else if (e == 2) cross = true;
            else if (e == 3) circle = true;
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

static void net_test(char *status, size_t status_sz) {
    static const char *URL = "https://piston-meta.mojang.com/mc/game/version_manifest_v2.json";
    int st = 0, err = 0;
    size_t bytes = 0;

    snprintf(status, status_sz, "Testing network...");
    logf("net test -> %s", URL);

    int rc = http_get(URL, "/data/tessel/net_test.json", &st, &bytes, &err);
    if (rc == 0) {
        snprintf(status, status_sz, "Network OK - HTTP %d, %u bytes", st, (unsigned)bytes);
    } else {
        snprintf(status, status_sz, "Network FAIL - HTTP %d, err 0x%08x, %u bytes",
                 st, (unsigned)err, (unsigned)bytes);
    }
    logf("net test rc=%d %s", rc, status);
}

// Reads assetIndex.id or LWJGL version from
// /data/tessel/versions/<id>/<id>.json.
static bool read_version_json_field(const char *version_id, bool want_lwjgl,
                                    char *out, size_t sz) {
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
    char *buf = (char *)malloc((size_t)n + 1);
    if (!buf) {
        fclose(f);
        return false;
    }
    size_t got = fread(buf, 1, (size_t)n, f);
    fclose(f);
    buf[got] = '\0';
    bool ok = want_lwjgl ? version_lwjgl_version(buf, out, sz)
                         : version_asset_index_id(buf, out, sz);
    free(buf);
    return ok;
}

static bool read_asset_index(const char *version_id, char *out, size_t sz) {
    return read_version_json_field(version_id, false, out, sz);
}

static bool read_lwjgl_version(const char *version_id, char *out, size_t sz) {
    return read_version_json_field(version_id, true, out, sz);
}

// Picks the native library directory for a version. Modern 26.x uses the main
// package set; legacy LWJGL 3.2.2 clients (1.14-1.16.5 era) use their own
// compatible PRX set synced by natives_sync_bundle().
static const char *select_natives_dir(const char *version_id) {
    char lwjgl[64] = "";
    if (read_lwjgl_version(version_id, lwjgl, sizeof(lwjgl))) {
        if (strcmp(lwjgl, "3.2.2") == 0) return "/data/tessel/natives-lwjgl/3.2.2";
        logf("play: lwjgl %s for %s uses main native set", lwjgl, version_id);
    }
    return "/data/tessel/natives";
}

static bool prepare_launch(const LaunchProfile *profile, const McAccount *acct,
                           bool offline, McLaunchSpec *spec, char *err, size_t err_sz) {
    if (!profile || !profile->version[0]) {
        snprintf(err, err_sz, "no launch profile selected");
        return false;
    }
    const char *version_id = profile->version;
    const char *libs_dir = "/data/tessel/libraries";
    const char *assets_dir = "/data/tessel/assets";
    const char *natives_dir = select_natives_dir(version_id);
    const char *tmp_dir = "/data/tessel/tmp";
    logf("play: %s natives dir %s", version_id, natives_dir);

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

    char ai_buf[64];
    const char *asset_index = read_asset_index(version_id, ai_buf, sizeof(ai_buf)) ? ai_buf : NULL;
    if (strncmp(game_dir, "/data/tessel/games/", 19) == 0) {
        if (!mkdir_ok("/data/tessel/games")) {
            snprintf(err, err_sz, "could not create profile game folder");
            return false;
        }
    }
    if (!mkdir_ok(game_dir)) {
        snprintf(err, err_sz, "could not create profile game folder");
        return false;
    }
    char logs_dir[256];
    snprintf(logs_dir, sizeof(logs_dir), "%s/logs", game_dir);
    mkdir_ok(logs_dir);
    char opt_path[320];
    snprintf(opt_path, sizeof(opt_path), "%s/options.txt", game_dir);
    char opt_err[128] = "";
    if (!mc_options_apply_perf(opt_path, opt_err, sizeof(opt_err)))
        logf("options patch: %s", opt_err);
    mc_launch_spec(acct, version_id, asset_index, cp_str.c_str(),
                   game_dir, assets_dir, natives_dir, tmp_dir, spec, offline);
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

    return jvm_run("/data/tessel/jre/25", game_dir, "/data/tessel/tmp",
                   "net.minecraft.client.main.Main",
                   jvm_opts.data(), (int)jvm_opts.size(),
                   jargv.data(), (int)jargv.size(), err, (int)err_sz);
}

static void launch_profile_now(bool offline, Input *in, FT_Face *face, Scene2D **scene_ptr,
                               LauncherUI *ui, char *status, size_t status_sz) {
    McAccount acct;
    McLaunchSpec spec;
    char err[192] = "";
    const LaunchProfile *ap = profiles_active(&g_profiles);
    char launch_game_dir[256] = "/data/tessel/game";
    bool ok = true;
    if (!ap) {
        ok = false;
        snprintf(err, sizeof(err), "no launch profile selected");
    } else if (!profiles_game_dir(ap, launch_game_dir, sizeof(launch_game_dir))) {
        ok = false;
        snprintf(err, sizeof(err), "profile game folder invalid");
    } else if (!offline) {
        ok = mc_account_load("/data/tessel/account.json", &acct, err, sizeof(err));
        if (ok) ok = prepare_launch(ap, &acct, false, &spec, err, sizeof(err));
    } else {
        ok = auth_load_offline_profile(&acct);
        if (!ok && !err[0]) snprintf(err, sizeof(err), "offline profile not loaded");
        if (ok) ok = prepare_launch(ap, &acct, true, &spec, err, sizeof(err));
    }
    if (!ok) {
        logf("play: %s", err);
        snprintf(status, status_sz, "Play: %s", err);
        mc_account_clear(&acct);
        return;
    }
    logf("play: profile=%s version=%s gameDir=%s", ap->name, ap->version, launch_game_dir);
    in->stop();
    if (in->fd >= 0) {
        scePadClose(in->fd);
        in->fd = -1;
    }

    // Paint a full loading frame, take a small copy for the persistent scan-out,
    // then release Scene2D (192 MiB direct memory + video-out) before the JVM.
    (*scene_ptr)->SetActiveFrameBuffer(0);
    ui->draw_loading(ap->name, ap->version, offline);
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

    int jrc = run_jvm(&spec, launch_game_dir, err, sizeof(err));
    logf("play: %s", jrc == 0 ? "Minecraft returned" : err);
    loading.stop();
    mc_account_clear(&acct);
    logf("app: requesting clean system exit");
    int32_t erc = sceSystemServiceLoadExec("exit", NULL);
    logf("app: SceSystemServiceLoadExec rc=%d", (int)erc);
    for (int attempt = 1; erc != 0 && attempt < 5; attempt++) {
        sceKernelUsleep(60000);
        erc = sceSystemServiceLoadExec("exit", NULL);
        logf("app: SceSystemServiceLoadExec retry %d rc=%d", attempt, (int)erc);
    }
    if (erc != 0) {
        logf("app: SceSystemServiceLoadExec still failed; terminating via _exit(0)");
        _exit(0);
    }
    for (;;) sceKernelUsleep(100000);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    log_init();
    {
        char nerr[192] = "";
        int nrc = natives_sync_bundle("/app0/assets", "/data/tessel/natives",
                                      TESSEL_VERSION, nerr, sizeof(nerr));
        if (nrc < 0)
            logf("natives sync: %s", nerr[0] ? nerr : "failed");
        else if (nrc > 0)
            logf("natives sync: installed bundled native PRXs (version %s)", TESSEL_VERSION);
        else
            logf("natives sync: up to date (version %s)", TESSEL_VERSION);
    }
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
    auth_init();
    ControlSettings controls;
    controls_load("/data/tessel/controls.cfg", &controls);
    logf("controls: look=%d invert=%d sprint_toggle=%d swap_triggers=%d swap_face=%d deadzone=%d",
         controls.look_sensitivity, controls.invert_y, controls.sprint_toggle,
         controls.swap_triggers, controls.swap_face, controls.deadzone);
    DiagnosticsSettings diagnostics;
    diagnostics_load("/data/tessel/diagnostics.cfg", &diagnostics);
    logf("diagnostics: verbose_logs=%d", diagnostics.verbose_logs);
    profiles_load(PROFILE_CFG, &g_profiles);
    profiles_sync_and_save();
    {
        const LaunchProfile *ap = profiles_active(&g_profiles);
        logf("profiles: count=%d active=%s version=%s", g_profiles.count,
             ap ? ap->name : "-", ap ? ap->version : "-");
    }

    Scene2D *scene = new Scene2D(W, H, 4);
    if (!scene->Init(0xC000000, 2)) die("Scene2D init failed");
    scene->SetActiveFrameBuffer(0);   // Scene2D leaves this uninitialized until first swap

    FT_Face face;
    if (!scene->InitFont(&face, "/app0/assets/font.ttf", 44)) die("font init failed");
    LauncherUI ui(scene, face);
    // The backdrop is static: paint it once into both Scene2D frame buffers so
    // the per-frame path only redraws interactive panels and text.
    scene->SetActiveFrameBuffer(0);
    ui.render_backdrop();
    scene->SetActiveFrameBuffer(1);
    ui.render_backdrop();
    scene->SetActiveFrameBuffer(0);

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
    logf("entering loop");

    Page page = P_HOME;
    int sel = 0;
    char status[256] = "D-pad or left stick to move, Cross to select, Circle to go back.";
    bool auto_launch_pending = false;
    bool auto_launch_offline = false;

    int frameID = 0;
    for (;;) {
        if (frameID < 3) logf("frame %d start", frameID);
        auth_tick();
        int itick = install_tick();
        if (itick != 0) {
            snprintf(status, sizeof(status), "%s", install_status()->message);
            if (install_status()->phase == INST_DONE) {
                int old_profile_count = g_profiles.count;
                bool added = profiles_sync_and_save();
                if (page == P_PROFILES) {
                    // Keep the Back sentinel selected if installed profiles shifted its index.
                    if (sel == old_profile_count && g_profiles.count != old_profile_count)
                        sel = g_profiles.count;
                    if (sel > g_profiles.count) sel = g_profiles.count;
                    if (sel < 0) sel = 0;
                }
                const InstallStatus *isd = install_status();
                int pi = profiles_find_version(&g_profiles, isd->version_id);
                if (pi >= 0) {
                    profiles_set_active(&g_profiles, pi);
                    profiles_save(PROFILE_CFG, &g_profiles);
                }
                if (added) {
                    char combined[256];
                    snprintf(combined, sizeof(combined),
                             "%s Profile '%s' added.", status, isd->version_id);
                    snprintf(status, sizeof(status), "%s", combined);
                }
                if (auto_launch_pending) {
                    auto_launch_pending = false;
                    logf("auto launch after install: version=%s offline=%d",
                         isd->version_id, auto_launch_offline ? 1 : 0);
                    launch_profile_now(auto_launch_offline, &in, &face, &scene, &ui,
                                       status, sizeof(status));
                }
            } else if (install_status()->phase == INST_ERROR) {
                auto_launch_pending = false;
            }
        }
        bool ime_busy = ime.active();
        if (ime_busy) {
            if (ime.tick()) {
                if (ime.accepted()) {
                    char rerr[160] = "";
                    if (auth_offline_rename(ime.result(), rerr, sizeof(rerr))) {
                        snprintf(status, sizeof(status), "Offline account renamed to %s",
                                 auth_status()->offline_name);
                    } else {
                        snprintf(status, sizeof(status), "Rename failed: %s", rerr);
                    }
                } else {
                    snprintf(status, sizeof(status), "Offline rename cancelled.");
                }
                logf("ime: offline rename closed: %s", status);
                OrbisPadData pd;
                memset(&pd, 0, sizeof(pd));
                if (in.fd >= 0 && scePadReadState(in.fd, &pd) < 0)
                    memset(&pd, 0, sizeof(pd));
                in.prev = pd.buttons;
                in.qh = in.qn = 0;
                in.nav = 0;
                in.cross = in.circle = false;
                in.stickDir = 0;
                in.stickNextMs = 0;
                in.stick_y.store(128);
                in.start();
            }
        } else {
        in.poll();

        const int count = (page == P_VERSIONS)
            ? (g_version_count > 0 ? g_version_count : 0) + 1
            : (page == P_PROFILES) ? (g_profiles.count + 1)
            : PAGE_NITEMS[page];
        char label[128];
        if (in.nav != 0) {
            int nv = in.nav % count;
            sel = (sel + nv + count) % count;
            logf("select %s", item_label(page, sel, label, sizeof(label)));
        }
        if (in.circle && page != P_HOME) {
            if (page == P_ACCOUNTS) auth_cancel();
            if (page == P_CONTROLS) {
                page = P_SETTINGS;
                sel = 1;
                logf("back to settings");
            } else {
                page = P_HOME;
                sel = 0;
                logf("back to home");
            }
        } else if (in.cross) {
            if (install_busy()) {
                snprintf(status, sizeof(status), "Install in progress, please wait...");
                goto drawn;
            }
            if (page == P_VERSIONS && sel < g_version_count) {
                char err[160];
                logf("download version %s", g_versions[sel].id);
                snprintf(status, sizeof(status), "Downloading client.jar for %s...", g_versions[sel].id);
                int drc = client_download(&g_versions[sel], err, sizeof(err));
                if (drc == 0) {
                    install_begin(&g_versions[sel]);
                    snprintf(status, sizeof(status), "%s", install_status()->message);
                } else {
                    logf("download error: %s", err);
                    snprintf(status, sizeof(status), "Download failed: %s", err);
                }
                goto drawn;
            }
            if (page == P_PROFILES) {
                if (sel >= 0 && sel < g_profiles.count) {
                    if (profiles_set_active(&g_profiles, sel) &&
                        profiles_save(PROFILE_CFG, &g_profiles)) {
                        const LaunchProfile *pp = &g_profiles.items[sel];
                        logf("profile active: %s -> version %s", pp->name, pp->version);
                        snprintf(status, sizeof(status),
                                 "Active profile: %s (Minecraft %s)", pp->name, pp->version);
                    } else {
                        snprintf(status, sizeof(status),
                                 "Failed to save launch_profiles.cfg");
                    }
                } else {
                    page = P_HOME;
                    sel = 0;
                    logf("back to home");
                }
                goto drawn;
            }
            Action a = (page == P_VERSIONS) ? A_BACK : PAGE_ITEMS[page][sel].action;
            logf("activate %s", item_label(page, sel, label, sizeof(label)));
            if (a == A_PLAY || a == A_OFFLINE) {
                const LaunchProfile *ap = profiles_active(&g_profiles);
                if (ap && !version_files_present(ap->version)) {
                    McVersion mv;
                    char verr[160] = "";
                    logf("auto install for play: profile=%s version=%s",
                         ap->name, ap->version);
                    snprintf(status, sizeof(status), "Preparing Minecraft %s...", ap->version);
                    int frc = find_manifest_version(ap->version, &mv, verr, sizeof(verr));
                    if (frc != 1) {
                        snprintf(status, sizeof(status), "Play: %s",
                                 frc < 0 ? verr : "version not found in Mojang manifest");
                    } else {
                        int drc = client_download(&mv, verr, sizeof(verr));
                        if (drc != 0) {
                            snprintf(status, sizeof(status), "Download failed: %s", verr);
                        } else if (install_begin(&mv) != 0) {
                            snprintf(status, sizeof(status), "%s", install_status()->message);
                        } else {
                            auto_launch_pending = true;
                            auto_launch_offline = (a == A_OFFLINE);
                            snprintf(status, sizeof(status), "%s",
                                     install_status()->message);
                        }
                    }
                    goto drawn;
                }
                launch_profile_now(a == A_OFFLINE, &in, &face, &scene, &ui,
                                   status, sizeof(status));
            } else switch (a) {
                case A_RENAME_OFFLINE: {
                    in.stop();
                    OrbisPadData pd;
                    memset(&pd, 0, sizeof(pd));
                    if (in.fd >= 0) {
                        for (int tries = 0; tries < 120; tries++) {
                            if (scePadReadState(in.fd, &pd) < 0) {
                                memset(&pd, 0, sizeof(pd));
                                break;
                            }
                            uint32_t mask = ORBIS_PAD_BUTTON_CROSS | ORBIS_PAD_BUTTON_CIRCLE |
                                            ORBIS_PAD_BUTTON_UP | ORBIS_PAD_BUTTON_DOWN;
                            if ((pd.buttons & mask) == 0) break;
                            sceKernelUsleep(10000);
                        }
                    }
                    const AuthStatus *as = auth_status();
                    const char *cur = (as && as->offline_name[0])
                        ? as->offline_name : "OfflinePlayer";
                    logf("ime: opening offline rename dialog (current=%s)", cur);
                    if (!ime.open("Offline account name",
                                  "1-16 letters, numbers or _", cur, 16, uid)) {
                        snprintf(status, sizeof(status),
                                 "Rename failed: could not open keyboard dialog");
                        in.prev = pd.buttons;
                        in.qh = in.qn = 0;
                        in.stickDir = 0;
                        in.stickNextMs = 0;
                        in.stick_y.store(128);
                        in.start();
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
                    if (!g_versions_loaded) {
                        char verr[160];
                        snprintf(status, sizeof(status), "Loading version list...");
                        if (load_manifest_versions(verr, sizeof(verr)) != 0) {
                            snprintf(status, sizeof(status), "Versions: %s", verr);
                        }
                    }
                    if (g_versions_loaded) {
                        filter_versions_for_ui();
                        snprintf(status, sizeof(status), "Loaded %d versions (snapshots hidden)",
                                 g_version_count);
                    }
                    page = P_VERSIONS;
                    sel = 0;
                    break;
                case A_OPEN_SETTINGS: page = P_SETTINGS; sel = 0; break;
                case A_OPEN_CONTROLS: page = P_CONTROLS; sel = 0; break;
                case A_REPORT_BUG: {
                    logf("bug report: opening %s", BUG_REPORT_URL);
                    int32_t b_rc = tessel_launch_web_browser(BUG_REPORT_URL, NULL);
                    logf("bug report: LaunchWebBrowser rc=0x%08x", (unsigned)b_rc);
                    if (b_rc == 0)
                        snprintf(status, sizeof(status), "Opened GitHub bug report page");
                    else
                        snprintf(status, sizeof(status),
                                 "Could not open browser; visit github.com/MaCHeaMaRoBi/tessel/issues/new");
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
                        logf("controls: look=%d invert=%d sprint_toggle=%d swap_triggers=%d swap_face=%d deadzone=%d",
                             controls.look_sensitivity, controls.invert_y, controls.sprint_toggle,
                             controls.swap_triggers, controls.swap_face, controls.deadzone);
                    }
                    break;
                case A_SIGNIN: auth_begin(); break;
                case A_NETTEST: net_test(status, sizeof(status)); break;
                case A_BACK:
                    if (page == P_CONTROLS) { page = P_SETTINGS; sel = 1; }
                    else { page = P_HOME; sel = 0; }
                    break;
                default: break;
            }
        }
        }

drawn:
        UiModel model;
        model.page = page;
        model.sel = sel;
        model.frame = frameID;
        model.versions = g_versions;
        model.version_count = g_version_count;
        model.versions_loaded = g_versions_loaded;
        model.auth = auth_status();
        model.install_busy = install_busy();
        model.install = install_status();
        model.status = status;
        model.controls = &controls;
        model.profiles = &g_profiles;
        model.diagnostics = &diagnostics;
        ui.draw_dynamic(model);

        scene->SubmitFlip(frameID);
        scene->FrameWait(frameID);
        scene->FrameBufferSwap();
        if (frameID < 3) logf("frame %d done", frameID);
        frameID++;
    }
}
