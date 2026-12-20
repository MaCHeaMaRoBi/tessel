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
#include <sys/stat.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <orbis/SystemService.h>

#include "graphics.h"
#include "launcher_ui.h"
#include <cstdlib>
#include "log.h"
#include "http.h"
#include "auth.h"
#include "mc_version.h"
#include "mc_download.h"
#include "mc_install.h"
#include "mc_launch.h"
#include "jvm_runner.h"

static const int W = 1920;
static const int H = 1080;

// _common/log.h declares this; every sample defines it once.
std::stringstream debugLogStream;

static const uint8_t STICK_DEADZONE = 56;   // stick.y is uint8_t centred on 128
static const int STICK_REPEAT_FRAMES = 13;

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
static McVersion g_versions[MAX_LOADED_VERSIONS];
static int g_version_count = 0;
static bool g_versions_loaded = false;

static const char *item_label(Page page, int i, char *buf, size_t sz) {
    if (page == P_VERSIONS) {
        if (i < g_version_count) {
            snprintf(buf, sz, "%s  (%s)", g_versions[i].id, g_versions[i].type);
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
    int stickTimer;
    int nav;
    bool cross;
    bool circle;

    void init() {
        fd = -1;
        memset(&d, 0, sizeof(d));
        prev = 0;
        stickTimer = 99;
        nav = 0;
        cross = circle = false;
    }

    void poll() {
        nav = 0;
        cross = circle = false;
        if (fd < 0) return;
        if (scePadReadState(fd, &d) < 0) return;

        uint32_t pressed = d.buttons & ~prev;
        prev = d.buttons;

        if (pressed & ORBIS_PAD_BUTTON_UP) nav = -1;
        if (pressed & ORBIS_PAD_BUTTON_DOWN) nav = 1;

        if (nav == 0) {
            int y = (int)d.leftStick.y - 128;
            if (y < -(int)STICK_DEADZONE || y > (int)STICK_DEADZONE) {
                if (++stickTimer > STICK_REPEAT_FRAMES) {
                    nav = (y < 0) ? -1 : 1;
                    stickTimer = 0;
                }
            } else {
                stickTimer = 99;
            }
        } else {
            stickTimer = 99;
        }

        cross = (pressed & ORBIS_PAD_BUTTON_CROSS) != 0;
        circle = (pressed & ORBIS_PAD_BUTTON_CIRCLE) != 0;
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

// Reads assetIndex.id from /data/tessel/versions/<id>/<id>.json.
static bool read_asset_index(const char *version_id, char *out, size_t sz) {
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
    bool ok = version_asset_index_id(buf, out, sz);
    free(buf);
    return ok;
}

static bool prepare_launch(const McAccount *acct, bool offline, McLaunchSpec *spec,
                           char *err, size_t err_sz) {
    const char *version_id = MC_VERSION_ID;
    const char *libs_dir = "/data/tessel/libraries";
    const char *game_dir = "/data/tessel/game";
    const char *assets_dir = "/data/tessel/assets";
    const char *natives_dir = "/data/tessel/natives";
    const char *tmp_dir = "/data/tessel/tmp";

    char client_jar[384];
    snprintf(client_jar, sizeof(client_jar), "/data/tessel/versions/%s/client.jar", version_id);
    std::string cp_str;
    if (!mc_classpath_build(libs_dir, client_jar, &cp_str, err, err_sz))
        return false;

    char ai_buf[64];
    const char *asset_index = read_asset_index(version_id, ai_buf, sizeof(ai_buf)) ? ai_buf : NULL;
    mkdir_ok(game_dir);
    char logs_dir[256];
    snprintf(logs_dir, sizeof(logs_dir), "%s/logs", game_dir);
    mkdir_ok(logs_dir);
    char opt_path[256];
    snprintf(opt_path, sizeof(opt_path), "%s/options.txt", game_dir);
    char opt_err[128] = "";
    if (!mc_options_apply_perf(opt_path, opt_err, sizeof(opt_err)))
        logf("options patch: %s", opt_err);
    mc_launch_spec(acct, version_id, asset_index, cp_str.c_str(),
                   game_dir, assets_dir, natives_dir, tmp_dir, spec, offline);
    return true;
}

static int run_jvm(const McLaunchSpec *spec, char *err, size_t err_sz) {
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

    return jvm_run("/data/tessel/jre/25", "/data/tessel/game", "/data/tessel/tmp",
                   "net.minecraft.client.main.Main",
                   jvm_opts.data(), (int)jvm_opts.size(),
                   jargv.data(), (int)jargv.size(), err, (int)err_sz);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    log_init();
    auth_init();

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
    logf("entering loop");

    Page page = P_HOME;
    int sel = 0;
    char status[256] = "D-pad or left stick to move, Cross to select, Circle to go back.";

    int frameID = 0;
    for (;;) {
        if (frameID < 3) logf("frame %d start", frameID);
        auth_tick();
        int itick = install_tick();
        if (itick != 0) {
            snprintf(status, sizeof(status), "%s", install_status()->message);
        }
        in.poll();

        const int count = (page == P_VERSIONS)
            ? (g_version_count > 0 ? g_version_count : 0) + 1
            : PAGE_NITEMS[page];
        char label[128];
        if (in.nav != 0) {
            sel = (sel + in.nav + count) % count;
            logf("select %s", item_label(page, sel, label, sizeof(label)));
        }
        if (in.circle && page != P_HOME) {
            if (page == P_ACCOUNTS) auth_cancel();
            page = P_HOME;
            sel = 0;
            logf("back to home");
        }
        if (in.cross) {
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
            Action a = (page == P_VERSIONS) ? A_BACK : PAGE_ITEMS[page][sel].action;
            logf("activate %s", item_label(page, sel, label, sizeof(label)));
            if (a == A_PLAY || a == A_OFFLINE) {
                McAccount acct;
                McLaunchSpec spec;
                char err[192] = "";
                bool ok = (a == A_PLAY)
                    ? mc_account_load("/data/tessel/account.json", &acct, err, sizeof(err))
                    : auth_load_offline_profile(&acct);
                if (ok && !err[0]) {
                    if (!prepare_launch(&acct, a == A_OFFLINE, &spec, err, sizeof(err))) ok = false;
                } else if (!ok && !err[0]) {
                    snprintf(err, sizeof(err), "offline profile not loaded");
                }
                if (!ok) {
                    logf("play: %s", err);
                    snprintf(status, sizeof(status), "Play: %s", err);
                    mc_account_clear(&acct);
                } else {
                    logf("play: scene released, starting JVM");
                    if (in.fd >= 0) {
                        scePadClose(in.fd);
                        in.fd = -1;
                    }
                    FT_Done_Face(face);
                    delete scene;
                    scene = NULL;

                    int jrc = run_jvm(&spec, err, sizeof(err));
                    logf("play: %s", jrc == 0 ? "Minecraft returned" : err);
                    mc_account_clear(&acct);
                    // Ask the system service to close the application cleanly.
                    // Returning from main / JVM System.exit can hit an Orbis
                    // exit path that the console reports as CE-34878-0, and the
                    // JVM shutdown watchdog would otherwise fire after ~15 s.
                    logf("app: requesting clean system exit");
                    for (int attempt = 0; attempt < 5; attempt++) {
                        int32_t erc = sceSystemServiceLoadExec("exit", NULL);
                        logf("app: SceSystemServiceLoadExec rc=%d", (int)erc);
                        if (erc == 0) break;
                        sceKernelSleep(60);
                    }
                    for (;;) sceKernelSleep(300);
                }
            } else switch (a) {
                case A_OPEN_ACCOUNTS: page = P_ACCOUNTS; sel = 0; break;
                case A_OPEN_VERSIONS:
                    if (!g_versions_loaded) {
                        char verr[160];
                        snprintf(status, sizeof(status), "Loading version list...");
                        if (versions_load(g_versions, MAX_LOADED_VERSIONS, &g_version_count,
                                          verr, sizeof(verr)) == 0) {
                            g_versions_loaded = true;
                            snprintf(status, sizeof(status), "Loaded %d versions", g_version_count);
                        } else {
                            snprintf(status, sizeof(status), "Versions: %s", verr);
                        }
                    }
                    page = P_VERSIONS;
                    sel = 0;
                    break;
                case A_OPEN_SETTINGS: page = P_SETTINGS; sel = 0; break;
                case A_SIGNIN: auth_begin(); break;
                case A_NETTEST: net_test(status, sizeof(status)); break;
                case A_BACK: page = P_HOME; sel = 0; break;
                default: break;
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
        ui.draw_dynamic(model);

        scene->SubmitFlip(frameID);
        scene->FrameWait(frameID);
        scene->FrameBufferSwap();
        if (frameID < 3) logf("frame %d done", frameID);
        frameID++;
    }
}
