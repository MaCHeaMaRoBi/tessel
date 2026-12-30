// Host-side launcher UI workload used by tools/profile_launcher.sh.
//
// Draws the real launcher pages with the same LauncherUI drawing code as the
// PS4 build, using a deterministic synthetic UI model (no real profile files,
// credentials or network). Built with debug symbols and frame pointers so
// gprofng can capture call stacks into a flamegraph.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <chrono>

#include <ft2build.h>
#include FT_FREETYPE_H

#include "preview_scene2d.h"
#include "launcher_ui.h"

static LaunchProfile make_profile(const char *name, const char *version,
                                  const char *loader, const char *floader,
                                  int ram, int color, unsigned plays,
                                  unsigned long long last_played,
                                  int backend = PROFILE_GRAPHICS_VULKAN) {
    LaunchProfile p;
    memset(&p, 0, sizeof(p));
    snprintf(p.name, sizeof(p.name), "%s", name);
    snprintf(p.version, sizeof(p.version), "%s", version);
    snprintf(p.loader, sizeof(p.loader), "%s", loader);
    if (floader) snprintf(p.fabric_loader, sizeof(p.fabric_loader), "%s", floader);
    p.ram_mb = ram;
    p.resolution_h = PROFILE_RESOLUTION_DEFAULT;
    p.last_played = last_played;
    p.play_count = plays;
    p.color = (unsigned char)color;
    p.graphics_backend = (unsigned char)backend;
    return p;
}

int main(int argc, char **argv) {
    const char *font = "assets/font.ttf";
    double seconds = 3.0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--font") == 0 && i + 1 < argc) {
            font = argv[++i];
        } else if (strcmp(argv[i], "--seconds") == 0 && i + 1 < argc) {
            seconds = atof(argv[++i]);
            if (seconds < 0.1) seconds = 0.1;
        } else {
            fprintf(stderr, "usage: %s [--seconds N] [--font PATH]\n", argv[0]);
            return 2;
        }
    }

    FT_Library lib;
    if (FT_Init_FreeType(&lib)) {
        fprintf(stderr, "FT init failed\n");
        return 1;
    }
    FT_Face face;
    if (FT_New_Face(lib, font, 0, &face)) {
        fprintf(stderr, "font load failed: %s\n", font);
        FT_Done_FreeType(lib);
        return 1;
    }
    FT_Select_Charmap(face, FT_ENCODING_UNICODE);

    Scene2D scene(1920, 1080);
    LauncherUI ui(&scene, face);

    ProfileStore store;
    memset(&store, 0, sizeof(store));
    store.items[0] = make_profile("Survival", "26.4.1", "fabric", "0.16.10",
                                  1280, PROFILE_COLOR_GREEN, 12, 1765900000ull);
    store.items[1] = make_profile("Shaders", "1.20.1", "fabric", "0.16.10",
                                  1024, PROFILE_COLOR_TEAL, 7, 1765800000ull);
    store.items[2] = make_profile("Vanilla", "26.4.1", "vanilla", "", 768,
                                  PROFILE_COLOR_BLUE, 3, 1765600000ull);
    store.items[3] = make_profile("Classic", "1.12.2", "vanilla", "", 768,
                                  PROFILE_COLOR_AMBER, 0, 0);
    store.count = 4;
    store.active = 0;

    ControlSettings controls;
    controls_defaults(&controls);
    controls.look_sensitivity = 1;
    DiagnosticsSettings diag;
    diag.verbose_logs = 0;

    AuthStatus auth;
    memset(&auth, 0, sizeof(auth));
    auth.state = AUTH_IDLE;
    snprintf(auth.offline_name, sizeof(auth.offline_name), "Player");
    AuthStatus auth_fail = auth;
    auth_fail.state = AUTH_ERROR;
    snprintf(auth_fail.message, sizeof(auth_fail.message),
             "Could not refresh sign-in. Check network and try again.");

    WhatsNewView wn;
    memset(&wn, 0, sizeof(wn));
    whats_new_build_view("1.25", &wn);

    McVersion versions[5];
    memset(versions, 0, sizeof(versions));
    const char *vids[5] = {"26.4.1", "26.3", "1.21.11", "1.20.1", "1.16.5"};
    for (int i = 0; i < 5; i++) {
        snprintf(versions[i].id, sizeof(versions[i].id), "%s", vids[i]);
        snprintf(versions[i].type, sizeof(versions[i].type), "release");
    }

    WorldList worlds;
    memset(&worlds, 0, sizeof(worlds));
    worlds.count = 3;
    snprintf(worlds.items[0].folder, sizeof(worlds.items[0].folder), "SurvivalWorld");
    snprintf(worlds.items[0].display_name, sizeof(worlds.items[0].display_name),
             "Survival World");
    worlds.items[0].size_bytes = 148 * 1024 * 1024;
    worlds.items[0].last_played_ms = 1765900000000ull;
    snprintf(worlds.items[1].folder, sizeof(worlds.items[1].folder), "CreativeBuild");
    snprintf(worlds.items[1].display_name, sizeof(worlds.items[1].display_name),
             "Creative Build");
    worlds.items[1].size_bytes = 72 * 1024 * 1024;
    worlds.items[1].last_played_ms = 1765800000000ull;
    snprintf(worlds.items[2].folder, sizeof(worlds.items[2].folder), "HardcoreRun");
    snprintf(worlds.items[2].display_name, sizeof(worlds.items[2].display_name),
             "Hardcore Run");
    worlds.items[2].size_bytes = 31 * 1024 * 1024;
    worlds.items[2].last_played_ms = 1765700000000ull;

    WorldBackupList backups;
    memset(&backups, 0, sizeof(backups));
    backups.count = 2;
    snprintf(backups.items[0].id, sizeof(backups.items[0].id), "20261228-183000");
    snprintf(backups.items[0].world_folder, sizeof(backups.items[0].world_folder),
             "SurvivalWorld");
    snprintf(backups.items[0].profile, sizeof(backups.items[0].profile), "Survival");
    backups.items[0].created_unix = 1798482600;
    backups.items[0].size_bytes = 148 * 1024 * 1024;
    snprintf(backups.items[1].id, sizeof(backups.items[1].id), "20261227-094500");
    snprintf(backups.items[1].world_folder, sizeof(backups.items[1].world_folder),
             "SurvivalWorld");
    snprintf(backups.items[1].profile, sizeof(backups.items[1].profile), "Survival");
    backups.items[1].created_unix = 1798364700;
    backups.items[1].size_bytes = 145 * 1024 * 1024;

    ScreenshotList shots;
    memset(&shots, 0, sizeof(shots));
    shots.count = 3;
    snprintf(shots.names[0], sizeof(shots.names[0]), "2026-12-29_18.20.11.png");
    snprintf(shots.names[1], sizeof(shots.names[1]), "2026-12-28_21.04.52.png");
    snprintf(shots.names[2], sizeof(shots.names[2]), "2026-12-27_15.33.08.png");

    ResourcePackList packs;
    memset(&packs, 0, sizeof(packs));
    packs.count = 3;
    snprintf(packs.items[0].name, sizeof(packs.items[0].name),
             "Fast Better Grass.zip");
    packs.items[0].is_zip = true;
    packs.items[0].enabled = true;
    snprintf(packs.items[1].name, sizeof(packs.items[1].name), "Fullbright.zip");
    packs.items[1].is_zip = true;
    packs.items[1].enabled = true;
    snprintf(packs.items[2].name, sizeof(packs.items[2].name), "Bare Bones");
    packs.items[2].enabled = false;

    ModrinthSnapshot mod;
    memset(&mod, 0, sizeof(mod));
    mod.phase = MODRINTH_PHASE_RESULTS;
    mod.filter = MODRINTH_TYPE_MOD;
    snprintf(mod.profile_name, sizeof(mod.profile_name), "Survival");
    snprintf(mod.mc_version, sizeof(mod.mc_version), "26.4.1");
    mod.is_fabric = true;
    snprintf(mod.query, sizeof(mod.query), "sodium");
    snprintf(mod.message, sizeof(mod.message),
             "Found 4 matching mods for Minecraft 26.4.1.");
    mod.result_count = 4;
    struct ModRow {
        const char *id, *slug, *title, *desc;
        unsigned long long dl;
    };
    ModRow rows[] = {
        {"AANobbMI", "sodium", "Sodium",
         "Modern rendering engine and performance optimizations", 47200000ull},
        {"YL57xq9U", "iris", "Iris Shaders",
         "A modern shader pack loader for Minecraft", 19300000ull},
        {"P7dR8mSH", "fabric-api", "Fabric API",
         "Lightweight and modular API for Fabric mods", 88000000ull},
        {"gvQqBUqZ", "lithium", "Lithium",
         "No-compromises game logic and performance optimizations", 24100000ull},
    };
    for (int i = 0; i < 4; i++) {
        snprintf(mod.results[i].project_id, sizeof(mod.results[i].project_id),
                 "%s", rows[i].id);
        snprintf(mod.results[i].slug, sizeof(mod.results[i].slug), "%s",
                 rows[i].slug);
        snprintf(mod.results[i].title, sizeof(mod.results[i].title), "%s",
                 rows[i].title);
        snprintf(mod.results[i].description, sizeof(mod.results[i].description),
                 "%s", rows[i].desc);
        snprintf(mod.results[i].project_type,
                 sizeof(mod.results[i].project_type), "mod");
        mod.results[i].downloads = rows[i].dl;
    }

    AdvancedOverrides ov;
    ov.runtime_env = true;
    ov.runtime_keys.push_back("ORBIS_MEM_CENSUS");

    UiModel base;
    memset(&base, 0, sizeof(base));
    base.frame = 0;
    base.auth = &auth;
    base.controls = &controls;
    base.profiles = &store;
    base.diagnostics = &diag;
    base.whats_new = &wn;
    base.whats_new_scroll = 0;
    base.update_quiet_check = true;
    base.versions = versions;
    base.version_count = 5;
    base.versions_loaded = true;
    base.worlds = &worlds;
    base.backups = &backups;
    base.world_folder = worlds.items[0].folder;
    base.backup_id = backups.items[0].id;
    base.screenshots = &shots;
    base.screenshot_name = shots.names[0];
    base.resource_packs = &packs;
    base.modrinth = &mod;
    base.modrinth_filter = MODRINTH_TYPE_MOD;
    base.modrinth_mode = 0;
    base.screenshot_msg = "Preview";

    std::vector<UiModel> pages;
    auto add_page = [&](Page page, int sel, int prof) {
        UiModel m = base;
        m.page = page;
        m.sel = sel;
        m.profile_index = prof;
        m.status = "Preview";
        pages.push_back(m);
    };
    add_page(P_HOME, 0, 0);
    add_page(P_PROFILE_DETAIL, 1, 0);
    add_page(P_SETTINGS, 0, 0);
    add_page(P_CONTROLS, 0, 0);
    add_page(P_ACCOUNTS, 0, 0);
    add_page(P_VERSIONS, 0, 0);
    add_page(P_PROFILES, 0, 0);
    add_page(P_WORLDS, 0, 0);
    add_page(P_WORLD_DETAIL, 0, 0);
    add_page(P_WORLD_BACKUPS, 0, 0);
    add_page(P_SCREENSHOTS, 0, 0);
    add_page(P_RESOURCE_PACKS, 0, 0);
    add_page(P_MODRINTH, 3, 0);
    add_page(P_SETTINGS_BACKUP, 0, 0);
    add_page(P_SETTINGS_IMPORT_CONFIRM, 0, 0);
    {
        UiModel m = base;
        m.page = P_DISABLE_OVERRIDES_CONFIRM;
        m.sel = 0;
        m.overrides = &ov;
        m.status = "Preview";
        pages.push_back(m);
    }
    add_page(P_PROFILE_SODIUM_IRIS, 0, 0);
    add_page(P_PROFILE_DELETE, 0, 0);
    add_page(P_PROFILE_FABRIC_API, 0, 0);
    {
        UiModel m = base;
        m.page = P_PLAY_OFFLINE_CONFIRM;
        m.sel = 0;
        m.auth = &auth_fail;
        m.status = "Couldn't sign in. Play offline?";
        pages.push_back(m);
    }

    // PS4 paints the backdrop once per frame buffer and calls draw_dynamic()
    // for each interactive frame; match that steady-state path.
    ui.render_backdrop();

    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    unsigned long long frames = 0;
    size_t page = 0;
    for (;;) {
        double elapsed = std::chrono::duration<double>(Clock::now() - start).count();
        if (elapsed >= seconds) break;
        UiModel m = pages[page % pages.size()];
        m.frame = (int)frames;
        ui.draw_dynamic(m);
        frames++;
        page++;
    }
    const double elapsed =
        std::chrono::duration<double>(Clock::now() - start).count();
    const double ms_per_frame = frames ? elapsed * 1000.0 / (double)frames : 0.0;
    printf("launcher_profile frames=%llu pages=%zu seconds=%.3f ms_per_frame=%.3f\n",
           frames, pages.size(), elapsed, ms_per_frame);

    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    return 0;
}

// Symbols normally provided by modules not linked into this UI-only profile
// harness; the launcher pages under profile never call into their workers.
McInstallMarkerState mc_install_marker_check(const char *, const char *) {
    return MC_INSTALL_MARKER_VALID;
}
bool modrinth_phase_cancellable(ModrinthPhase phase) {
    return phase != MODRINTH_PHASE_COMMITTING;
}
bool tessel_blit_rgba_scaled(Scene2D *, const unsigned char *, int, int, int,
                             int, int, int) {
    return false;
}
bool world_level_read(const char *, WorldLevelMeta *) {
    return false;
}
void worlds_format_utc_datetime(long long, char *out, size_t out_sz) {
    if (out && out_sz) snprintf(out, out_sz, "Recently");
}
int crash_scroll_clamp(int, int, int) { return 0; }
bool crash_latest_log_path(const char *, char *out, size_t out_sz) {
    if (out && out_sz) out[0] = '\0';
    return false;
}
