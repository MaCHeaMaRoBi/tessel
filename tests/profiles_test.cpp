#include "profiles.h"
#include "profile_perms.h"
#include "http.h"
#include "log.h"
#include "mc_install.h"
#include "mc_version.h"
#include "fs_util.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>
#include <string>

// mc_install.cpp is linked for the install-marker helpers; its network/log
// paths are unused by these tests.
int http_get(const char *url, const char *out_path, int *status, size_t *bytes, int *err) {
    (void)url; (void)out_path; (void)status; (void)bytes; (void)err;
    return -1;
}
void logf(const char *fmt, ...) { (void)fmt; }

static const char *ROOT = "/tmp/tessel_profiles_test";

static void mkdir_p(const char *p) {
    char buf[256];
    snprintf(buf, sizeof(buf), "%s", p);
    for (char *q = buf + 1; *q; q++) {
        if (*q == '/') {
            *q = '\0';
            mkdir(buf, 0755);
            *q = '/';
        }
    }
    mkdir(buf, 0755);
}

static void write_file(const char *path, const char *data) {
    FILE *f = fopen(path, "wb");
    assert(f);
    fwrite(data, 1, strlen(data), f);
    fclose(f);
}

int main(void) {
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", ROOT);
    assert(system(cmd) == 0);
    mkdir_p(ROOT);

    char cfg[256];
    snprintf(cfg, sizeof(cfg), "%s/launch_profiles.cfg", ROOT);
    remove(cfg);

    ProfileStore s;
    profiles_defaults(&s);
    assert(s.count == 1 && s.active == 0);
    assert(strcmp(s.items[0].name, MC_VERSION_ID) == 0);
    assert(strcmp(s.items[0].version, MC_VERSION_ID) == 0);
    const LaunchProfile *ap = profiles_active(&s);
    assert(ap && strcmp(ap->name, MC_VERSION_ID) == 0);

    // Missing config falls back to the default profile.
    assert(!profiles_load(cfg, &s));
    assert(s.count == 1 && s.active == 0);
    assert(strcmp(s.items[0].version, MC_VERSION_ID) == 0);

    // Default profile keeps the legacy game folder; other profiles are separate.
    char gd[256];
    assert(profiles_game_dir(&s.items[0], gd, sizeof(gd)));
    assert(strcmp(gd, "/data/tessel/game") == 0);

    // Sync adds profiles only for directories with both version JSON and client.jar.
    char versions[256];
    snprintf(versions, sizeof(versions), "%s/versions", ROOT);
    char d1[320], d2[320], d3[320], p[384];
    snprintf(d1, sizeof(d1), "%s/26.4.1", versions);
    snprintf(d2, sizeof(d2), "%s/1.16.5", versions);
    snprintf(d3, sizeof(d3), "%s/incomplete", versions);
    mkdir_p(d1); mkdir_p(d2); mkdir_p(d3);
    snprintf(p, sizeof(p), "%s/26.4.1.json", d1); write_file(p, "{}");
    snprintf(p, sizeof(p), "%s/client.jar", d1); write_file(p, "x");
    snprintf(p, sizeof(p), "%s/1.16.5.json", d2); write_file(p, "{}");
    snprintf(p, sizeof(p), "%s/client.jar", d2); write_file(p, "x");
    snprintf(p, sizeof(p), "%s/incomplete.json", d3); write_file(p, "{}");
    // A valid completion marker marks the two working versions as installed;
    // the incomplete directory has neither marker nor a valid layout.
    assert(mc_install_marker_write(ROOT, "26.4.1"));
    assert(mc_install_marker_write(ROOT, "1.16.5"));

    assert(profiles_sync_installed(&s, versions));
    assert(s.count == 2 && s.active == 0);
    assert(profiles_find_version(&s, "1.16.5") == 1);
    assert(profiles_find_name(&s, "1.16.5") == 1);
    assert(profiles_find_version(&s, "incomplete") == -1);
    assert(!profiles_sync_installed(&s, versions)); // already synced, no change

    // Profile add validation and custom names.
    assert(!profiles_add(&s, "1.16.5", "1.16.5"));     // duplicate name
    assert(!profiles_add(&s, "bad|name", "1.16.5"));   // separator
    assert(!profiles_add(&s, "bad/name", "1.16.5"));
    assert(!profiles_add(&s, "Bad Version", "../x"));  // unsafe version
    assert(profiles_add(&s, "My World", "1.16.5"));

    // Non-default game dirs are sanitized and separated.
    LaunchProfile other;
    snprintf(other.name, sizeof(other.name), "My World");
    snprintf(other.version, sizeof(other.version), "1.16.5");
    assert(profiles_game_dir(&other, gd, sizeof(gd)));
    assert(strcmp(gd, "/data/tessel/games/My_World") == 0);
    assert(profiles_game_dir(&s.items[1], gd, sizeof(gd)));
    assert(strcmp(gd, "/data/tessel/games/1.16.5") == 0);
    // Pre-1.6 profiles use the same per-profile game-folder mapping.
    LaunchProfile oldp;
    memset(&oldp, 0, sizeof(oldp));
    snprintf(oldp.name, sizeof(oldp.name), "Legacy 1.5.2");
    snprintf(oldp.version, sizeof(oldp.version), "1.5.2");
    assert(profiles_game_dir(&oldp, gd, sizeof(gd)));
    assert(strcmp(gd, "/data/tessel/games/Legacy_1.5.2") == 0);

    // Selecting/saving/reloading preserves profiles and active selection.
    assert(profiles_set_active(&s, 1));
    assert(profiles_active(&s) == &s.items[1]);
    assert(profiles_set_active_name(&s, "My World"));
    assert(profiles_active(&s)->version[0]);
    assert(strcmp(profiles_active(&s)->name, "My World") == 0);
    assert(strcmp(s.items[0].loader, "vanilla") == 0);
    assert(!profiles_is_fabric(&s.items[0]));
    assert(!profiles_is_fabric(NULL));

    // Fabric profile fields, validation and upsert.
    assert(profiles_add_ex(&s, "Fabric 26.4.1", "26.4.1", "fabric", "0.20.1"));
    assert(profiles_is_fabric(&s.items[3]));
    assert(strcmp(s.items[3].loader, "fabric") == 0);
    assert(strcmp(s.items[3].fabric_loader, "0.20.1") == 0);
    assert(!profiles_add_ex(&s, "Bad Fabric", "26.4.1", "fabric", ""));
    assert(!profiles_add_ex(&s, "Bad Loader", "26.4.1", "quilt", "1.0"));
    assert(!profiles_add_ex(&s, "Bad Fabric Ver", "26.4.1", "fabric", "../x"));
    assert(!profiles_add_ex(&s, "Fabric 26.4.1", "26.4.1", "fabric", "0.20.1"));
    bool added = true;
    assert(profiles_upsert_ex(&s, "Fabric 26.4.1", "26.4.1", "fabric", "0.20.2", &added));
    assert(!added && strcmp(s.items[3].fabric_loader, "0.20.2") == 0);
    assert(profiles_upsert_ex(&s, "Fabric Extra", "1.16.5", "fabric", "0.20.2", &added));
    assert(added && profiles_is_fabric(&s.items[4]));
    // Upsert back to vanilla clears loader fields.
    assert(profiles_upsert_ex(&s, "Fabric Extra", "1.16.5", "vanilla", "", NULL));
    assert(!profiles_is_fabric(&s.items[4]) && s.items[4].fabric_loader[0] == '\0');
    // Remove the extra profile so the saved roundtrip count stays predictable.
    s.count = 4;
    assert(profiles_save(cfg, &s));

    ProfileStore r;
    assert(profiles_load(cfg, &r));
    assert(r.count == 4);
    assert(r.active == 2);
    assert(strcmp(r.items[1].name, "1.16.5") == 0);
    assert(strcmp(r.items[1].version, "1.16.5") == 0);
    assert(strcmp(profiles_active(&r)->name, "My World") == 0);
    assert(strcmp(r.items[0].loader, "vanilla") == 0);
    assert(strcmp(r.items[3].loader, "fabric") == 0);
    assert(strcmp(r.items[3].fabric_loader, "0.20.2") == 0);
    assert(profiles_game_dir(&r.items[3], gd, sizeof(gd)));
    assert(strcmp(gd, "/data/tessel/games/Fabric_26.4.1") == 0);

    // Unknown active name falls back to first profile; invalid/duplicate lines ignored.
    char badcfg[256];
    snprintf(badcfg, sizeof(badcfg), "%s/bad_profiles.cfg", ROOT);
    write_file(badcfg,
        "active=missing\n"
        "profile=ok|26.4.1\n"
        "profile=ok|1.16.5\n"
        "profile=bad|../evil\n"
        "profile=bad|1.20\n"
        "profile=good|1.20.1\n");
    assert(profiles_load(badcfg, &r));
    assert(r.count == 3);
    assert(r.active == 0);
    assert(strcmp(r.items[0].name, "ok") == 0 && strcmp(r.items[0].version, "26.4.1") == 0);
    assert(strcmp(r.items[1].name, "bad") == 0 && strcmp(r.items[1].version, "1.20") == 0);
    assert(strcmp(r.items[2].name, "good") == 0);
    assert(!profiles_save(badcfg, NULL));

    // Null arguments and invalid indices/buffers.
    profiles_defaults(NULL);
    assert(!profiles_add(NULL, "x", "1.20"));
    assert(profiles_find_name(NULL, "x") == -1);
    assert(profiles_find_version(NULL, "1.20") == -1);
    assert(!profiles_set_active(NULL, 0));
    assert(!profiles_set_active(&r, -1));
    assert(!profiles_set_active(&r, 999));
    assert(profiles_active(NULL) == NULL);
    assert(!profiles_game_dir(NULL, gd, sizeof(gd)));
    char tiny[5];
    assert(!profiles_game_dir(&r.items[1], tiny, sizeof(tiny)));
    assert(!profiles_save(NULL, &r));
    assert(!profiles_save("", &r));

    // Version/name validation boundaries and profile cap.
    assert(!profiles_valid_version(NULL));
    assert(!profiles_valid_version(""));
    assert(!profiles_valid_version(".hidden"));
    assert(!profiles_valid_version("bad/version"));
    assert(!profiles_valid_version("bad|version"));
    assert(!profiles_valid_version("bad..version"));
    assert(!profiles_valid_version(" leading"));
    assert(!profiles_valid_version("trailing "));
    assert(!profiles_valid_version("bad\tversion"));
    assert(!profiles_valid_version("bad\\version"));
    // Real manifest IDs contain internal spaces and odd IDs may contain '+'.
    assert(profiles_valid_version("3D Shareware v1.34"));
    assert(profiles_valid_version("1.14 Pre-Release 1"));
    assert(profiles_valid_version("1.20.1 Pre-Release+1"));
    char v63[65], v64[66];
    memset(v63, 'a', 63); v63[63] = '\0';
    memset(v64, 'a', 64); v64[64] = '\0';
    assert(profiles_valid_version(v63));
    assert(!profiles_valid_version(v64));
    ProfileStore full;
    profiles_defaults(&full);
    char long_name[65];
    memset(long_name, 'n', 63); long_name[63] = '\0';
    assert(profiles_add(&full, long_name, "1.20.1"));
    long_name[63] = 'n'; long_name[64] = '\0';
    assert(!profiles_add(&full, long_name, "1.20.1"));
    ProfileStore cap;
    profiles_defaults(&cap);
    for (int i = 0; i < MAX_LAUNCH_PROFILES - 1; i++) {
        char nm[32];
        snprintf(nm, sizeof(nm), "p%d", i);
        assert(profiles_add(&cap, nm, "1.20.1"));
    }
    assert(cap.count == MAX_LAUNCH_PROFILES);
    assert(!profiles_add(&cap, "overflow", "1.20.1"));

    // Real manifest version IDs with spaces work end-to-end in profiles, and
    // Fabric loader versions with '+' (accepted by fabric_codec) persist.
    {
        ProfileStore sp;
        profiles_defaults(&sp);
        assert(profiles_add(&sp, "3D Shareware v1.34", "3D Shareware v1.34"));
        assert(strcmp(sp.items[1].version, "3D Shareware v1.34") == 0);
        assert(profiles_game_dir(&sp.items[1], gd, sizeof(gd)));
        assert(strcmp(gd, "/data/tessel/games/3D_Shareware_v1.34") == 0);
        assert(profiles_add_ex(&sp, "Fabric Plus", "1.16.5", "fabric",
                               "0.16.0+build.1"));
        assert(profiles_is_fabric(&sp.items[2]));
        assert(strcmp(sp.items[2].fabric_loader, "0.16.0+build.1") == 0);
        assert(!profiles_add_ex(&sp, "Bad Loader Space", "1.16.5", "fabric",
                                "0.20 1"));
        assert(!profiles_add_ex(&sp, "Bad Loader Bar", "1.16.5", "fabric",
                                "0.20.1|1"));
        char spcfg[256];
        snprintf(spcfg, sizeof(spcfg), "%s/space_profiles.cfg", ROOT);
        assert(profiles_save(spcfg, &sp));
        ProfileStore sr;
        assert(profiles_load(spcfg, &sr));
        assert(sr.count == 3 && sr.active == 0);
        assert(strcmp(sr.items[1].version, "3D Shareware v1.34") == 0);
        assert(profiles_is_fabric(&sr.items[2]) &&
               strcmp(sr.items[2].fabric_loader, "0.16.0+build.1") == 0);

        // Auto-sync picks up an installed real space-ID version and does not
        // drop it during the validation pass.
        const char *root2 = "/tmp/tessel_profiles_test/sync_space";
        char r2cmd[256];
        snprintf(r2cmd, sizeof(r2cmd), "rm -rf %s", root2);
        assert(system(r2cmd) == 0);
        char r2dir[384], r2file[512], r2versions[384];
        snprintf(r2dir, sizeof(r2dir), "%s/versions/3D Shareware v1.34", root2);
        snprintf(r2versions, sizeof(r2versions), "%s/versions", root2);
        mkdir_p(r2dir);
        snprintf(r2file, sizeof(r2file), "%s/3D Shareware v1.34.json", r2dir);
        write_file(r2file, "{}");
        snprintf(r2file, sizeof(r2file), "%s/client.jar", r2dir);
        write_file(r2file, "x");
        assert(mc_install_marker_write(root2, "3D Shareware v1.34"));
        ProfileStore ss;
        profiles_defaults(&ss);
        assert(profiles_sync_installed(&ss, r2versions));
        assert(profiles_find_version(&ss, "3D Shareware v1.34") >= 0);
    }

    // Config with no profile lines falls back to defaults.
    const char *emptycfg = "/tmp/tessel_profiles_test/empty_profiles.cfg";
    write_file(emptycfg, "active=foo\n# comment\n");
    assert(!profiles_load(emptycfg, &r));
    assert(r.count == 1 && r.active == 0);
    assert(strcmp(r.items[0].version, MC_VERSION_ID) == 0);

    // Whitespace/CRLF trimming in profile entries.
    const char *wscfg = "/tmp/tessel_profiles_test/ws_profiles.cfg";
    write_file(wscfg, " active = ok \r\n profile = ok | 1.20.1 \r\n");
    assert(profiles_load(wscfg, &r));
    assert(r.count == 1 && r.active == 0);
    assert(strcmp(r.items[0].name, "ok") == 0);
    assert(strcmp(r.items[0].version, "1.20.1") == 0);
    assert(strcmp(r.items[0].loader, "vanilla") == 0);

    // Backwards-compatible config: old name|version lines remain vanilla;
    // Fabric entries persist name|version|loader|fabric_version; malformed
    // Fabric pairs are ignored.
    const char *fcfg = "/tmp/tessel_profiles_test/fabric_profiles.cfg";
    write_file(fcfg,
        "active=fab\n"
        "profile=legacy|1.20.1\n"
        "profile=fab|26.4.1|fabric|0.20.1\n"
        "profile=badfab|26.4.1|fabric|../x\n"
        "profile=badloader|26.4.1|quilt|1.0\n"
        "profile=fabempty|26.4.1|fabric|\n");
    assert(profiles_load(fcfg, &r));
    assert(r.count == 2 && r.active == 1);
    assert(strcmp(r.items[0].name, "legacy") == 0);
    assert(strcmp(r.items[0].loader, "vanilla") == 0 && r.items[0].fabric_loader[0] == '\0');
    assert(strcmp(r.items[1].name, "fab") == 0);
    assert(profiles_is_fabric(&r.items[1]));
    assert(strcmp(r.items[1].fabric_loader, "0.20.1") == 0);
    // Saving preserves legacy 2-field lines and Fabric 4-field lines.
    char fout[256];
    snprintf(fout, sizeof(fout), "%s/fabric_profiles_saved.cfg", ROOT);
    assert(profiles_save(fout, &r));
    char fbuf[1024];
    FILE *ff = fopen(fout, "rb");
    assert(ff);
    size_t fn = fread(fbuf, 1, sizeof(fbuf) - 1, ff);
    fclose(ff);
    fbuf[fn] = '\0';
    assert(strstr(fbuf, "profile=legacy|1.20.1\n") != NULL);
    assert(strstr(fbuf, "profile=fab|26.4.1|fabric|0.20.1\n") != NULL);
    assert(strstr(fbuf, "graphics=") == NULL); // default Vulkan adds no line
    ProfileStore r2;
    assert(profiles_load(fout, &r2));
    assert(r2.count == 2 && r2.active == 1 && profiles_is_fabric(&r2.items[1]));

    // Per-profile RAM/JVM settings: validation, persistence, backward
    // compatibility (old 2/4-field lines default to 768M/no extra args), and
    // Fabric field preservation.
    {
        ProfileStore t;
        profiles_load(cfg, &t);
        t.count = 4;
        assert(t.items[0].ram_mb == PROFILE_RAM_DEFAULT);
        assert(t.items[0].resolution_h == PROFILE_RESOLUTION_DEFAULT);
        assert(t.items[0].graphics_backend == PROFILE_GRAPHICS_VULKAN);
        assert(t.items[0].jvm_args[0] == '\0');
        assert(strcmp(profiles_resolution_name(1080), "1080p") == 0);
        assert(strcmp(profiles_resolution_name(720), "720p") == 0);
        assert(strcmp(profiles_resolution_label(720), "1280x720 (720p)") == 0);
        assert(strcmp(profiles_resolution_label(1080), "1920x1080 (1080p)") == 0);
        assert(profiles_resolution_width(720) == 1280);
        assert(profiles_resolution_width(1080) == 1920);
        assert(profiles_resolution_from_name("720p") == 720);
        assert(profiles_resolution_from_name("1080p") == 1080);
        assert(profiles_resolution_from_name("1280x720") == 720);
        assert(profiles_resolution_from_name("1920x1080") == 1080);
        assert(profiles_resolution_from_name("bogus") == -1);
        assert(profiles_valid_resolution(720) && profiles_valid_resolution(1080));
        assert(!profiles_valid_resolution(480) && !profiles_valid_resolution(0));
        assert(profiles_next_resolution(1080) == 720);
        assert(profiles_next_resolution(720) == 1080);
        assert(!profiles_valid_ram(PROFILE_RAM_MIN - 1));
        assert(profiles_valid_ram(PROFILE_RAM_MIN));
        assert(profiles_valid_ram(PROFILE_RAM_MAX));
        assert(!profiles_valid_ram(PROFILE_RAM_MAX + 1));
        assert(profiles_valid_jvm_args(""));
        assert(profiles_valid_jvm_args("-XX:+UseSerialGC -Dfoo=bar"));
        assert(!profiles_valid_jvm_args("foo"));
        assert(!profiles_valid_jvm_args("-Xmx1024M"));
        assert(!profiles_valid_jvm_args("-Xms64M"));
        assert(!profiles_valid_jvm_args("-Djava.class.path=/x"));
        assert(!profiles_valid_jvm_args("-Djava.library.path=/x"));
        assert(!profiles_valid_jvm_args("-Dos.name=Linux"));
        assert(!profiles_valid_jvm_args("-cp"));
        assert(!profiles_valid_jvm_args("--patch-module=x"));
        assert(!profiles_valid_jvm_args("-Dfoo=bar|bad"));
        assert(!profiles_valid_jvm_args("-Dfoo=bar\n-Xmx1M"));
        char toolong[PROFILE_JVM_ARGS_MAX + 8];
        memset(toolong, 'a', sizeof(toolong) - 1);
        toolong[0] = '-';
        toolong[sizeof(toolong) - 1] = '\0';
        assert(!profiles_valid_jvm_args(toolong));

        assert(profiles_set_ram(&t, 1, 1024));
        assert(!profiles_set_ram(&t, 1, 2048));
        assert(profiles_set_resolution(&t, 1, 720));
        assert(!profiles_set_resolution(&t, 1, 900));
        assert(!profiles_set_resolution(&t, 99, 720));
        assert(!profiles_set_resolution(NULL, 0, 720));
        char rerr[160] = "";
        assert(profiles_set_jvm_args(&t, 1, "-XX:+UseSerialGC -Dfoo=bar",
                                     rerr, sizeof(rerr)));
        assert(!profiles_set_jvm_args(&t, 1, "-Xmx2048M", rerr, sizeof(rerr)));
        assert(strstr(rerr, "reserved") != NULL);
        // Fabric profile keeps loader/fabric_loader when settings are added.
        assert(profiles_set_ram(&t, 3, 1280));
        assert(profiles_set_resolution(&t, 3, 720));
        assert(profiles_set_jvm_args(&t, 3, "-XX:+UseSerialGC", rerr, sizeof(rerr)));
        assert(profiles_is_fabric(&t.items[3]));
        assert(strcmp(t.items[3].fabric_loader, "0.20.2") == 0);
        char scfg[256];
        snprintf(scfg, sizeof(scfg), "%s/settings_profiles.cfg", ROOT);
        assert(profiles_save(scfg, &t));
        ProfileStore tr;
        assert(profiles_load(scfg, &tr));
        assert(tr.items[1].ram_mb == 1024);
        assert(tr.items[1].resolution_h == 720);
        assert(strcmp(tr.items[1].jvm_args, "-XX:+UseSerialGC -Dfoo=bar") == 0);
        assert(tr.items[3].ram_mb == 1280);
        assert(tr.items[3].resolution_h == 720);
        assert(tr.items[0].resolution_h == PROFILE_RESOLUTION_DEFAULT);
        // Graphics backend defaults to Vulkan and persists only non-default
        // OpenGL; default saves stay byte-identical (no graphics= line).
        assert(tr.items[0].graphics_backend == PROFILE_GRAPHICS_VULKAN);
        assert(tr.items[3].graphics_backend == PROFILE_GRAPHICS_VULKAN);
        assert(strcmp(profiles_graphics_backend_name(PROFILE_GRAPHICS_VULKAN),
                      "vulkan") == 0);
        assert(strcmp(profiles_graphics_backend_name(PROFILE_GRAPHICS_OPENGL),
                      "opengl") == 0);
        assert(strcmp(profiles_graphics_backend_label(PROFILE_GRAPHICS_VULKAN),
                      "Vulkan") == 0);
        assert(strcmp(profiles_graphics_backend_label(PROFILE_GRAPHICS_OPENGL),
                      "OpenGL (Experimental)") == 0);
        assert(profiles_valid_graphics_backend(PROFILE_GRAPHICS_VULKAN));
        assert(profiles_valid_graphics_backend(PROFILE_GRAPHICS_OPENGL));
        assert(!profiles_valid_graphics_backend(-1));
        assert(!profiles_valid_graphics_backend(2));
        assert(profiles_graphics_backend_from_name("vulkan") ==
               PROFILE_GRAPHICS_VULKAN);
        assert(profiles_graphics_backend_from_name("opengl") ==
               PROFILE_GRAPHICS_OPENGL);
        assert(profiles_graphics_backend_from_name("OpenGL") == -1);
        assert(profiles_graphics_backend_from_name("") == -1);
        assert(profiles_graphics_backend_from_name(NULL) == -1);
        assert(profiles_next_graphics_backend(PROFILE_GRAPHICS_VULKAN) ==
               PROFILE_GRAPHICS_OPENGL);
        assert(profiles_next_graphics_backend(PROFILE_GRAPHICS_OPENGL) ==
               PROFILE_GRAPHICS_VULKAN);
        assert(profiles_set_graphics_backend(&t, 3, PROFILE_GRAPHICS_OPENGL));
        assert(!profiles_set_graphics_backend(&t, 3, 2));
        assert(!profiles_set_graphics_backend(&t, 99, PROFILE_GRAPHICS_OPENGL));
        assert(!profiles_set_graphics_backend(NULL, 0, PROFILE_GRAPHICS_OPENGL));
        assert(profiles_save(scfg, &t));
        ProfileStore tg;
        assert(profiles_load(scfg, &tg));
        assert(tg.items[3].graphics_backend == PROFILE_GRAPHICS_OPENGL);
        assert(tg.items[1].graphics_backend == PROFILE_GRAPHICS_VULKAN);
        char tgtext[4096];
        FILE *tgf = fopen(scfg, "rb");
        assert(tgf);
        size_t tgn = fread(tgtext, 1, sizeof(tgtext) - 1, tgf);
        fclose(tgf);
        tgtext[tgn] = '\0';
        assert(strstr(tgtext, "graphics=Fabric 26.4.1|opengl\n") != NULL);
        assert(strstr(tgtext, "graphics=1.16.5|") == NULL);
        assert(strstr(tgtext, "graphics=legacy|") == NULL);
        // Unknown/invalid graphics values are ignored on load.
        char gcfg[256];
        snprintf(gcfg, sizeof(gcfg), "%s/graphics_invalid.cfg", ROOT);
        write_file(gcfg,
            "profile=one|26.4.1\n"
            "graphics=one|vulkan\n"
            "graphics=one|metal\n"
            "graphics=one|opengl\n"
            "graphics=missing|opengl\n");
        ProfileStore gi;
        assert(profiles_load(gcfg, &gi));
        assert(gi.count == 1 &&
               gi.items[0].graphics_backend == PROFILE_GRAPHICS_OPENGL);
        write_file(gcfg,
            "profile=one|26.4.1\n"
            "graphics=one|metal\n");
        assert(profiles_load(gcfg, &gi));
        assert(gi.items[0].graphics_backend == PROFILE_GRAPHICS_VULKAN);
        // Per-profile performance presets persist only non-default presets.
        assert(strcmp(profiles_performance_name(PROFILE_PERF_BALANCED),
                      "balanced") == 0);
        assert(strcmp(profiles_performance_name(PROFILE_PERF_LOW), "low") == 0);
        assert(strcmp(profiles_performance_name(PROFILE_PERF_FAR), "far") == 0);
        assert(strcmp(profiles_performance_name(PROFILE_PERF_KEEP), "keep") == 0);
        assert(strcmp(profiles_performance_label(PROFILE_PERF_BALANCED),
                      "Balanced") == 0);
        assert(strcmp(profiles_performance_label(PROFILE_PERF_LOW), "Low") == 0);
        assert(strcmp(profiles_performance_label(PROFILE_PERF_FAR), "Far") == 0);
        assert(strcmp(profiles_performance_label(PROFILE_PERF_KEEP),
                      "Keep my own") == 0);
        assert(profiles_performance_from_name("low") == PROFILE_PERF_LOW);
        assert(profiles_performance_from_name("balanced") ==
               PROFILE_PERF_BALANCED);
        assert(profiles_performance_from_name("far") == PROFILE_PERF_FAR);
        assert(profiles_performance_from_name("keep") == PROFILE_PERF_KEEP);
        assert(profiles_performance_from_name("high") == -1);
        assert(profiles_performance_from_name(NULL) == -1);
        assert(profiles_valid_performance(PROFILE_PERF_KEEP));
        assert(!profiles_valid_performance(-1));
        assert(!profiles_valid_performance(4));
        assert(profiles_performance_label(99) != NULL &&
               strcmp(profiles_performance_label(99), "Balanced") == 0);
        assert(profiles_next_performance(PROFILE_PERF_LOW) ==
               PROFILE_PERF_BALANCED);
        assert(profiles_next_performance(PROFILE_PERF_BALANCED) ==
               PROFILE_PERF_FAR);
        assert(profiles_next_performance(PROFILE_PERF_FAR) ==
               PROFILE_PERF_KEEP);
        assert(profiles_next_performance(PROFILE_PERF_KEEP) ==
               PROFILE_PERF_LOW);
        assert(profiles_next_performance(99) == PROFILE_PERF_BALANCED);
        ProfileStore pf;
        profiles_defaults(&pf);
        assert(pf.items[0].performance == PROFILE_PERF_BALANCED);
        assert(profiles_set_performance(&pf, 0, PROFILE_PERF_FAR));
        assert(!profiles_set_performance(&pf, 0, 5));
        assert(profiles_add(&pf, "Perf", "1.20.1"));
        assert(pf.items[1].performance == PROFILE_PERF_BALANCED);
        assert(profiles_set_performance(&pf, 1, PROFILE_PERF_KEEP));
        char pfcfg[256];
        snprintf(pfcfg, sizeof(pfcfg), "%s/perf_profiles.cfg", ROOT);
        assert(profiles_save(pfcfg, &pf));
        char pfbuf[4096];
        FILE *pff = fopen(pfcfg, "rb");
        assert(pff);
        size_t pfn = fread(pfbuf, 1, sizeof(pfbuf) - 1, pff);
        fclose(pff);
        pfbuf[pfn] = '\0';
        assert(strstr(pfbuf, "performance=26.4.1|far\n") != NULL);
        assert(strstr(pfbuf, "performance=Perf|keep\n") != NULL);
        ProfileStore pfr;
        assert(profiles_load(pfcfg, &pfr));
        assert(pfr.items[0].performance == PROFILE_PERF_FAR);
        assert(pfr.items[1].performance == PROFILE_PERF_KEEP);
        // Invalid/old saved values never crash and fall back to Balanced.
        write_file(pfcfg,
            "profile=old|1.20.1\n"
            "profile=bad|1.20.1\n"
            "performance=old|balanced\n"
            "performance=bad|ultra\n"
            "performance=missing|far\n");
        assert(profiles_load(pfcfg, &pfr));
        assert(pfr.items[0].performance == PROFILE_PERF_BALANCED);
        assert(pfr.items[1].performance == PROFILE_PERF_BALANCED);
        assert(profiles_save(pfcfg, &pfr));
        pff = fopen(pfcfg, "rb");
        assert(pff);
        pfn = fread(pfbuf, 1, sizeof(pfbuf) - 1, pff);
        fclose(pff);
        pfbuf[pfn] = '\0';
        assert(strstr(pfbuf, "performance=") == NULL);
        // Upsert preserves valid preset and repairs invalid in-memory values.
        pfr.items[0].performance = PROFILE_PERF_LOW;
        assert(profiles_upsert_ex(&pfr, "old", "1.20.1", "fabric", "0.20.1", NULL));
        assert(pfr.items[0].performance == PROFILE_PERF_LOW);
        pfr.items[0].performance = 99;
        assert(profiles_upsert_ex(&pfr, "old", "1.20.1", "vanilla", "", NULL));
        assert(pfr.items[0].performance == PROFILE_PERF_BALANCED);
        assert(profiles_is_fabric(&tr.items[3]) &&
               strcmp(tr.items[3].fabric_loader, "0.20.2") == 0);
        assert(strcmp(tr.items[3].jvm_args, "-XX:+UseSerialGC") == 0);
        char scfg_text[4096];
        FILE *sfr = fopen(scfg, "rb");
        assert(sfr);
        size_t sfn = fread(scfg_text, 1, sizeof(scfg_text) - 1, sfr);
        fclose(sfr);
        scfg_text[sfn] = '\0';
        assert(strstr(scfg_text, "resolution=1.16.5|720p\n") != NULL);
        assert(strstr(scfg_text, "resolution=26.4.1|") == NULL);
        // Fabric loader upsert/refresh preserves per-profile RAM/JVM settings.
        bool fups = false;
        assert(profiles_upsert_ex(&tr, "Fabric 26.4.1", "26.4.1", "fabric",
                                  "0.20.3", &fups));
        assert(!fups && tr.items[3].ram_mb == 1280);
        assert(tr.items[3].resolution_h == 720);
        assert(strcmp(tr.items[3].jvm_args, "-XX:+UseSerialGC") == 0);
        assert(strcmp(tr.items[3].fabric_loader, "0.20.3") == 0);
        // Legacy file with no settings lines still loads defaults.
        ProfileStore oldp;
        assert(profiles_load(cfg, &oldp));
        assert(oldp.items[0].ram_mb == PROFILE_RAM_DEFAULT &&
               oldp.items[0].resolution_h == PROFILE_RESOLUTION_DEFAULT &&
               oldp.items[0].graphics_backend == PROFILE_GRAPHICS_VULKAN &&
               oldp.items[0].jvm_args[0] == '\0');
        // Settings lines may precede profile lines; invalid/orphan lines ignored.
        char setcfg[256];
        snprintf(setcfg, sizeof(setcfg), "%s/settings_order.cfg", ROOT);
        write_file(setcfg,
            "ram=one|9999\n"
            "resolution=one|999p\n"
            "jvm_args=one|-Xmx2048M\n"
            "active=one\n"
            "profile=one|1.20.1\n"
            "ram=one|1024\n"
            "resolution=one|720p\n"
            "jvm_args=one|-XX:+UseSerialGC\n"
            "ram=missing|512\n"
            "resolution=missing|720p\n");
        ProfileStore so;
        assert(profiles_load(setcfg, &so));
        assert(so.count == 1 && so.items[0].ram_mb == 1024);
        assert(so.items[0].resolution_h == 720);
        assert(strcmp(so.items[0].jvm_args, "-XX:+UseSerialGC") == 0);

        // Rename validation, active-name update and metadata preservation.
        ProfileStore rn;
        profiles_load(scfg, &rn);
        rn.count = 4;
        assert(profiles_set_active(&rn, 1));
        assert(!profiles_rename(&rn, 1, "Fabric 26.4.1", rerr, sizeof(rerr)));
        assert(!profiles_rename(&rn, 1, "bad/name", rerr, sizeof(rerr)));
        assert(profiles_rename(&rn, 1, "Renamed", rerr, sizeof(rerr)));
        assert(strcmp(rn.items[1].name, "Renamed") == 0);
        assert(strcmp(rn.items[1].version, "1.16.5") == 0);
        assert(rn.items[1].ram_mb == 1024);
        assert(strcmp(rn.items[1].jvm_args, "-XX:+UseSerialGC -Dfoo=bar") == 0);
        assert(profiles_rename(&rn, 3, "Fabric Renamed", rerr, sizeof(rerr)));
        assert(profiles_is_fabric(&rn.items[3]) &&
               strcmp(rn.items[3].fabric_loader, "0.20.2") == 0);

        // Safe game-folder move on rename (temp data root).
        char mroot[256];
        snprintf(mroot, sizeof(mroot), "%s/move_root", ROOT);
        mkdir_p(mroot);
        char mgames[320], mold[384], mnew[384], mfile[448], msnap[448];
        snprintf(mgames, sizeof(mgames), "%s/games", mroot);
        mkdir_p(mgames);
        LaunchProfile pold, pnew;
        memset(&pold, 0, sizeof(pold));
        memset(&pnew, 0, sizeof(pnew));
        snprintf(pold.name, sizeof(pold.name), "Old Name");
        snprintf(pnew.name, sizeof(pnew.name), "New Name");
        snprintf(pold.version, sizeof(pold.version), "1.20.1");
        snprintf(pnew.version, sizeof(pnew.version), "1.20.1");
        assert(profiles_game_dir_in(mroot, &pold, mold, sizeof(mold)));
        assert(profiles_game_dir_in(mroot, &pnew, mnew, sizeof(mnew)));
        mkdir_p(mold);
        mkdir_p((std::string(mold) + "/screenshots").c_str());
        snprintf(mfile, sizeof(mfile), "%s/screenshots/world.png", mold);
        write_file(mfile, "png-data");
        assert(profiles_move_game_dir(mroot, &pold, &pnew, rerr, sizeof(rerr)));
        snprintf(msnap, sizeof(msnap), "%s/screenshots/world.png", mnew);
        FILE *mf = fopen(msnap, "rb");
        assert(mf);
        fclose(mf);
        assert(access(mold, F_OK) != 0);
        // Existing destination folder blocks a move instead of merging data.
        unsigned short moved_mode = 0;
        assert(tessel_lstat_mode(mnew, &moved_mode) &&
               S_ISDIR((mode_t)moved_mode));
        assert((moved_mode & 0777) == 0777);
        mkdir_p(mold);
        assert(!profiles_move_game_dir(mroot, &pold, &pnew, rerr, sizeof(rerr)));
        assert(access(mold, F_OK) == 0);
        // Default->named move creates the games parent directory.
        char droot[256];
        snprintf(droot, sizeof(droot), "%s/default_root", ROOT);
        mkdir_p(droot);
        mkdir_p((std::string(droot) + "/game").c_str());
        LaunchProfile dold, dnew;
        memset(&dold, 0, sizeof(dold));
        memset(&dnew, 0, sizeof(dnew));
        snprintf(dold.name, sizeof(dold.name), "%s", MC_VERSION_ID);
        snprintf(dold.version, sizeof(dold.version), "%s", MC_VERSION_ID);
        snprintf(dnew.name, sizeof(dnew.name), "RenamedDefault");
        snprintf(dnew.version, sizeof(dnew.version), "%s", MC_VERSION_ID);
        assert(profiles_move_game_dir(droot, &dold, &dnew, rerr, sizeof(rerr)));
        char dnewdir[384];
        assert(profiles_game_dir_in(droot, &dnew, dnewdir, sizeof(dnewdir)));
        assert(access(dnewdir, F_OK) == 0);

        // One-time permission migration over existing profile game folders:
        // dirs 0777, files 0666, symlinks skipped, stamp written once.
        char mig_root[256];
        snprintf(mig_root, sizeof(mig_root), "%s/perm_root", ROOT);
        mkdir_p(mig_root);
        char mig_game[320], mig_dir[384], mig_file[448], mig_named[384],
            mig_named_dir[448], mig_named_file[512], mig_ext[384],
            mig_ext_file[448], mig_stamp[384];
        snprintf(mig_game, sizeof(mig_game), "%s/game", mig_root);
        snprintf(mig_dir, sizeof(mig_dir), "%s/saves", mig_game);
        snprintf(mig_file, sizeof(mig_file), "%s/options.txt", mig_game);
        snprintf(mig_named, sizeof(mig_named), "%s/games/Migrate_Me", mig_root);
        snprintf(mig_named_dir, sizeof(mig_named_dir), "%s/mods", mig_named);
        snprintf(mig_named_file, sizeof(mig_named_file), "%s/mod.jar", mig_named_dir);
        snprintf(mig_ext, sizeof(mig_ext), "%s/perm_ext", ROOT);
        snprintf(mig_ext_file, sizeof(mig_ext_file), "%s/outside.txt", mig_ext);
        snprintf(mig_stamp, sizeof(mig_stamp), "%s/.tessel_profile_perms_version",
                 mig_root);
        mkdir_p(mig_game);
        chmod(mig_game, 0755);
        mkdir_p(mig_dir);
        chmod(mig_dir, 0750);
        write_file(mig_file, "opt");
        chmod(mig_file, 0600);
        mkdir_p(mig_named_dir);
        chmod(mig_named_dir, 0755);
        write_file(mig_named_file, "jar");
        chmod(mig_named_file, 0600);
        mkdir_p(mig_ext);
        chmod(mig_ext, 0755);
        write_file(mig_ext_file, "outside");
        chmod(mig_ext_file, 0644);
        char mig_link[512];
        snprintf(mig_link, sizeof(mig_link), "%s/link.txt", mig_game);
        assert(symlink(mig_ext_file, mig_link) == 0);
        ProfileStore mig_s;
        profiles_defaults(&mig_s);
        assert(profiles_add(&mig_s, "Migrate Me", "1.20.1"));
        bool migrated = false;
        assert(profiles_migrate_permissions(mig_root, &mig_s, mig_stamp,
                                            &migrated, rerr, sizeof(rerr)));
        assert(migrated);
        unsigned short pm = 0;
        assert(tessel_lstat_mode(mig_game, &pm) && (pm & 0777) == 0777);
        assert(tessel_lstat_mode(mig_dir, &pm) && (pm & 0777) == 0777);
        assert(tessel_lstat_mode(mig_file, &pm) && (pm & 0777) == 0666);
        assert(tessel_lstat_mode(mig_named, &pm) && (pm & 0777) == 0777);
        assert(tessel_lstat_mode(mig_named_dir, &pm) && (pm & 0777) == 0777);
        assert(tessel_lstat_mode(mig_named_file, &pm) && (pm & 0777) == 0666);
        assert(tessel_lstat_mode(mig_ext_file, &pm) && (pm & 0777) == 0644);
        assert(tessel_lstat_mode(mig_stamp, &pm) && (pm & 0777) == 0644);
        // Second run sees the stamp and is a no-op.
        assert(profiles_migrate_permissions(mig_root, &mig_s, mig_stamp,
                                            &migrated, rerr, sizeof(rerr)));
        assert(!migrated);
        // Failed migration (symlinked profile folder) does not write a stamp.
        char bad_root[256], bad_stamp[384], bad_games[320], bad_link[384];
        snprintf(bad_root, sizeof(bad_root), "%s/perm_bad_root", ROOT);
        snprintf(bad_stamp, sizeof(bad_stamp), "%s/stamp", bad_root);
        snprintf(bad_games, sizeof(bad_games), "%s/games", bad_root);
        snprintf(bad_link, sizeof(bad_link), "%s/BadProfile", bad_games);
        mkdir_p(bad_root);
        mkdir_p(bad_games);
        assert(symlink(mig_ext, bad_link) == 0);
        ProfileStore bad_s;
        profiles_defaults(&bad_s);
        assert(profiles_add(&bad_s, "BadProfile", "1.20.1"));
        assert(!profiles_migrate_permissions(bad_root, &bad_s, bad_stamp,
                                             &migrated, rerr, sizeof(rerr)));
        assert(!migrated);
        assert(access(bad_stamp, F_OK) != 0);

        // Delete: active fallback, last-profile protection, tombstone prevents
        // auto re-add, and explicit upsert/clear re-enables auto sync.
        ProfileStore del;
        profiles_defaults(&del);
        assert(profiles_add_ex(&del, "Fab", "1.16.5", "fabric", "0.20.2"));
        assert(profiles_set_active(&del, 1));
        assert(!profiles_remove(&del, 5));
        assert(del.count == 2);
        assert(profiles_remove(&del, 1));
        assert(del.count == 1 && del.active == 0);
        assert(profiles_is_tombstoned(&del, "1.16.5"));
        char dcfg[256];
        snprintf(dcfg, sizeof(dcfg), "%s/delete_profiles.cfg", ROOT);
        assert(profiles_save(dcfg, &del));
        ProfileStore dr;
        assert(profiles_load(dcfg, &dr));
        assert(profiles_is_tombstoned(&dr, "1.16.5"));
        assert(!profiles_sync_installed(&dr, versions));
        assert(profiles_find_version(&dr, "1.16.5") == -1);
        bool ups = false;
        assert(profiles_upsert_ex(&dr, "Fab", "1.16.5", "fabric", "0.20.2", &ups));
        assert(ups && !profiles_is_tombstoned(&dr, "1.16.5"));
        assert(dr.count == 2);
        ProfileStore lone;
        profiles_defaults(&lone);
        assert(!profiles_remove(&lone, 0)); // never delete the last profile
        // Removing a non-active profile keeps active selection valid.
        ProfileStore del2;
        profiles_defaults(&del2);
        assert(profiles_add(&del2, "Two", "1.20.1"));
        assert(profiles_set_active(&del2, 1));
        assert(profiles_remove(&del2, 0));
        assert(del2.count == 1 && del2.active == 0);
        assert(strcmp(del2.items[0].name, "Two") == 0);
        assert(!profiles_remove(&del2, 0));
    }

    // Last played / play count: defaults, launch recording, validation,
    // saturation, persistence compatibility, and rename/upsert preservation.
    {
        ProfileStore st;
        profiles_defaults(&st);
        assert(st.items[0].play_count == 0 && st.items[0].last_played == 0);

        profiles_record_launch(&st, 0, 1797863400ull);
        assert(st.items[0].play_count == 1);
        assert(st.items[0].last_played == 1797863400ull);
        profiles_record_launch(&st, 0, 0); // no timestamp update
        assert(st.items[0].play_count == 2);
        assert(st.items[0].last_played == 1797863400ull);
        profiles_record_launch(&st, -1, 1);
        profiles_record_launch(&st, 99, 1);
        profiles_record_launch(NULL, 0, 1);
        assert(st.items[0].play_count == 2);

        st.items[0].play_count = PROFILE_PLAY_COUNT_MAX;
        profiles_record_launch(&st, 0, 1970); // saturates at max
        assert(st.items[0].play_count == PROFILE_PLAY_COUNT_MAX);

        char when[64];
        profiles_format_last_played(0, when, sizeof(when));
        assert(strcmp(when, "Never") == 0);
        profiles_format_last_played(PROFILE_LAST_PLAYED_MAX + 1, when, sizeof(when));
        assert(strcmp(when, "Never") == 0);
        profiles_format_last_played(1970, when, sizeof(when));
        assert(strcmp(when, "1970-01-01 00:32 UTC") == 0);
        profiles_format_last_played(951827696ull, when, sizeof(when));
        assert(strcmp(when, "2000-02-29 12:34 UTC") == 0);
        profiles_format_last_played(1797863400ull, when, sizeof(when));
        assert(strcmp(when, "2026-12-21 14:30 UTC") == 0);
        profiles_format_last_played(PROFILE_LAST_PLAYED_MAX, when, sizeof(when));
        assert(strcmp(when, "9999-12-31 23:59 UTC") == 0);
        profiles_format_last_played(0, NULL, 0);
        char tiny_when[3];
        profiles_format_last_played(1797863400ull, tiny_when, sizeof(tiny_when));
        assert(tiny_when[2] == '\0');

        ProfileStore st2;
        profiles_defaults(&st2);
        assert(profiles_add(&st2, "Stats Profile", "1.20.1"));
        assert(profiles_set_active(&st2, 1));
        profiles_record_launch(&st2, 0, 1970);
        profiles_record_launch(&st2, 1, 1797863400ull);
        profiles_record_launch(&st2, 1, 1797863401ull);
        char stcfg[256];
        snprintf(stcfg, sizeof(stcfg), "%s/stats_profiles.cfg", ROOT);
        assert(profiles_save(stcfg, &st2));
        char stbuf[2048];
        FILE *sf = fopen(stcfg, "rb");
        assert(sf);
        size_t sn = fread(stbuf, 1, sizeof(stbuf) - 1, sf);
        fclose(sf);
        stbuf[sn] = '\0';
        assert(strstr(stbuf, "play_count=Stats Profile|2\n") != NULL);
        assert(strstr(stbuf, "last_played=Stats Profile|1797863401\n") != NULL);
        assert(strstr(stbuf, "play_count=26.4.1|1\n") != NULL);

        ProfileStore str;
        assert(profiles_load(stcfg, &str));
        assert(str.items[0].play_count == 1 && str.items[0].last_played == 1970);
        assert(str.items[1].play_count == 2 &&
               str.items[1].last_played == 1797863401ull);
        assert(str.active == 1);
        bool stups = false;
        assert(profiles_upsert_ex(&str, "Stats Profile", "1.20.1", "vanilla", "",
                                  &stups));
        assert(str.items[1].play_count == 2 &&
               str.items[1].last_played == 1797863401ull);
        char rerr2[160];
        assert(profiles_rename(&str, 1, "Stats Renamed", rerr2, sizeof(rerr2)));
        assert(str.items[1].play_count == 2 &&
               str.items[1].last_played == 1797863401ull);

        // Old config without stats lines loads zero defaults; malformed values
        // are ignored; keyed lines can precede profile lines.
        const char *oldstats = "/tmp/tessel_profiles_test/old_stats.cfg";
        write_file(oldstats,
            "play_count=one|7\n"
            "last_played=one|12345\n"
            "active=one\n"
            "profile=one|1.20.1\n"
            "play_count=one|notanumber\n"
            "last_played=one|99999999999999999999\n"
            "play_count=missing|5\n");
        ProfileStore oldst;
        assert(profiles_load(oldstats, &oldst));
        assert(oldst.count == 1 && oldst.items[0].play_count == 7 &&
               oldst.items[0].last_played == 12345);

        const char *noldt = "/tmp/tessel_profiles_test/no_stats.cfg";
        write_file(noldt, "active=one\nprofile=one|1.20.1\n");
        ProfileStore nost;
        assert(profiles_load(noldt, &nost));
        assert(nost.items[0].play_count == 0 && nost.items[0].last_played == 0);

        // Invalid stats values in a fresh store keep zero defaults.
        const char *badst = "/tmp/tessel_profiles_test/bad_stats.cfg";
        write_file(badst,
            "active=one\nprofile=one|1.20.1\n"
            "play_count=one|-1\nlast_played=one|18446744073709551616\n");
        ProfileStore badst_r;
        assert(profiles_load(badst, &badst_r));
        assert(badst_r.items[0].play_count == 0 &&
               badst_r.items[0].last_played == 0);

        // Removing a profile drops its stats with the entry.
        ProfileStore remst;
        profiles_defaults(&remst);
        assert(profiles_add(&remst, "Keep", "1.20.1"));
        assert(profiles_add(&remst, "Drop", "1.19.4"));
        profiles_record_launch(&remst, 1, 1970);
        profiles_record_launch(&remst, 2, 1971);
        assert(profiles_remove(&remst, 2));
        assert(remst.count == 2 && remst.items[1].play_count == 1 &&
               remst.items[1].last_played == 1970);

        // Public validation wrappers match config behavior.
        assert(profiles_valid_name("ok") && !profiles_valid_name("bad/name"));
        assert(profiles_valid_loader_pair("vanilla", ""));
        assert(profiles_valid_loader_pair("fabric", "0.20.1"));
        assert(!profiles_valid_loader_pair("fabric", ""));
        assert(!profiles_valid_loader_pair("quilt", "1.0"));
    }

    // Profile accent colors: palette API, defaults, persistence, backward
    // compatibility, rename/delete/upsert preservation.
    {
        assert(PROFILE_COLOR_COUNT == 8);
        assert(strcmp(profiles_color_name(PROFILE_COLOR_BLUE), "blue") == 0);
        assert(strcmp(profiles_color_name(PROFILE_COLOR_TEAL), "teal") == 0);
        assert(strcmp(profiles_color_name(PROFILE_COLOR_GRAY), "gray") == 0);
        assert(strcmp(profiles_color_name(-1), "") == 0);
        assert(strcmp(profiles_color_name(PROFILE_COLOR_COUNT), "") == 0);
        assert(strcmp(profiles_color_label(PROFILE_COLOR_BLUE), "Blue") == 0);
        assert(strcmp(profiles_color_label(PROFILE_COLOR_AMBER), "Amber") == 0);
        assert(strcmp(profiles_color_label(99), "Blue") == 0);
        assert(profiles_color_from_name("teal") == PROFILE_COLOR_TEAL);
        assert(profiles_color_from_name("blue") == PROFILE_COLOR_BLUE);
        assert(profiles_color_from_name("gray") == PROFILE_COLOR_GRAY);
        assert(profiles_color_from_name("Teal") == -1);
        assert(profiles_color_from_name("red") == -1);
        assert(profiles_color_from_name("") == -1);
        assert(profiles_color_from_name(NULL) == -1);
        assert(profiles_valid_color(0) && profiles_valid_color(7));
        assert(!profiles_valid_color(-1) && !profiles_valid_color(8));
        assert(profiles_next_color(PROFILE_COLOR_BLUE) == PROFILE_COLOR_TEAL);
        assert(profiles_next_color(PROFILE_COLOR_GRAY) == PROFILE_COLOR_BLUE);
        assert(profiles_next_color(99) == PROFILE_COLOR_BLUE);

        char croot[] = "/tmp/tessel_profiles_color_XXXXXX";
        assert(mkdtemp(croot) != NULL);
        char ccfg[512];
        snprintf(ccfg, sizeof(ccfg), "%s/color_profiles.cfg", croot);

        ProfileStore cs;
        profiles_defaults(&cs);
        assert(cs.items[0].color == PROFILE_COLOR_BLUE);
        assert(profiles_add(&cs, "Teal One", "1.20.1"));
        assert(cs.items[1].color == PROFILE_COLOR_BLUE);
        assert(profiles_set_color(&cs, 1, PROFILE_COLOR_TEAL));
        assert(!profiles_set_color(&cs, 1, -1));
        assert(!profiles_set_color(&cs, 1, PROFILE_COLOR_COUNT));
        assert(!profiles_set_color(&cs, 9, PROFILE_COLOR_TEAL));
        assert(!profiles_set_color(NULL, 0, PROFILE_COLOR_TEAL));
        assert(profiles_add_ex(&cs, "Fab Color", "1.20.1", "fabric", "0.20.1"));
        assert(profiles_set_color(&cs, 2, PROFILE_COLOR_GRAY));
        assert(profiles_save(ccfg, &cs));
        char cbuf[4096];
        FILE *cf = fopen(ccfg, "rb");
        assert(cf);
        size_t cn = fread(cbuf, 1, sizeof(cbuf) - 1, cf);
        fclose(cf);
        cbuf[cn] = '\0';
        assert(strstr(cbuf, "color=Teal One|teal\n") != NULL);
        assert(strstr(cbuf, "color=Fab Color|gray\n") != NULL);
        // Default Blue is omitted from the config.
        assert(strstr(cbuf, "color=26.4.1|") == NULL);

        ProfileStore cl;
        assert(profiles_load(ccfg, &cl));
        assert(cl.count == 3);
        assert(cl.items[0].color == PROFILE_COLOR_BLUE);
        assert(cl.items[1].color == PROFILE_COLOR_TEAL);
        assert(cl.items[2].color == PROFILE_COLOR_GRAY);

        // Rename preserves color; upsert preserves existing color and defaults
        // newly added profiles to Blue; remove shifts colors with profiles.
        char cerr[160] = "";
        assert(profiles_rename(&cl, 1, "Renamed Teal", cerr, sizeof(cerr)));
        assert(cl.items[1].color == PROFILE_COLOR_TEAL);
        bool cadded = false;
        assert(profiles_upsert_ex(&cl, "Renamed Teal", "1.20.1", "vanilla", "",
                                  &cadded));
        assert(!cadded && cl.items[1].color == PROFILE_COLOR_TEAL);
        assert(profiles_upsert_ex(&cl, "Fresh Profile", "1.19.4", "vanilla", "",
                                  &cadded));
        assert(cadded && cl.items[3].color == PROFILE_COLOR_BLUE);
        assert(profiles_add(&cl, "Drop Color", "1.19.4"));
        assert(profiles_set_color(&cl, 4, PROFILE_COLOR_PURPLE));
        assert(profiles_remove(&cl, 4));
        assert(profiles_rename(&cl, 2, "Renamed Gray", cerr, sizeof(cerr)));
        assert(cl.items[2].color == PROFILE_COLOR_GRAY);
        char ccfg2[512];
        snprintf(ccfg2, sizeof(ccfg2), "%s/color_profiles2.cfg", croot);
        assert(profiles_save(ccfg2, &cl));
        FILE *cf2 = fopen(ccfg2, "rb");
        assert(cf2);
        size_t cn2 = fread(cbuf, 1, sizeof(cbuf) - 1, cf2);
        fclose(cf2);
        cbuf[cn2] = '\0';
        assert(strstr(cbuf, "color=Renamed Teal|teal\n") != NULL);
        assert(strstr(cbuf, "color=Renamed Gray|gray\n") != NULL);

        // Old configs without color lines default to Blue; keyed lines may
        // appear before profile lines, whitespace/CRLF is tolerated, invalid
        // tokens/orphans are ignored, and the last valid color wins.
        char cold[512];
        snprintf(cold, sizeof(cold), "%s/color_old.cfg", croot);
        write_file(cold, "active=legacy\nprofile=legacy|1.20.1\n");
        ProfileStore co;
        assert(profiles_load(cold, &co));
        assert(co.count == 1 && co.items[0].color == PROFILE_COLOR_BLUE);
        char cmix[512];
        snprintf(cmix, sizeof(cmix), "%s/color_mix.cfg", croot);
        write_file(cmix,
                   "color=two|amber\r\n"
                   "color=one|invalid\r\n"
                   "color=missing|teal\r\n"
                   "active=one\r\n"
                   "profile=one|1.20.1\r\n"
                   "profile=two|1.20.1\r\n"
                   "color=two|pink\r\n"
                   "color=two|PINK\r\n"
                   "color=two|purple\r\n");
        ProfileStore cm;
        assert(profiles_load(cmix, &cm));
        assert(cm.count == 2);
        assert(cm.items[0].color == PROFILE_COLOR_BLUE);
        assert(cm.items[1].color == PROFILE_COLOR_PURPLE);
        // Invalid color in memory is skipped on save, never written.
        ProfileStore cbad;
        profiles_load(cold, &cbad);
        cbad.items[0].color = 99;
        char cbadcfg[512];
        snprintf(cbadcfg, sizeof(cbadcfg), "%s/color_bad.cfg", croot);
        assert(profiles_save(cbadcfg, &cbad));
        FILE *cf3 = fopen(cbadcfg, "rb");
        assert(cf3);
        size_t cn3 = fread(cbuf, 1, sizeof(cbuf) - 1, cf3);
        fclose(cf3);
        cbuf[cn3] = '\0';
        assert(strstr(cbuf, "color=") == NULL);

        remove(ccfg);
        remove(ccfg2);
        remove(cold);
        remove(cmix);
        remove(cbadcfg);
        rmdir(croot);
    }

    // Per-profile Online skins (needs internet) setting: off by default,
    // non-default-only persistence, strict tokens, last valid line wins.
    {
        assert(strcmp(profiles_online_skins_name(0), "off") == 0);
        assert(strcmp(profiles_online_skins_name(1), "on") == 0);
        assert(strcmp(profiles_online_skins_name(-1), "") == 0);
        assert(strcmp(profiles_online_skins_name(2), "") == 0);
        assert(strcmp(profiles_online_skins_label(0), "Off") == 0);
        assert(strcmp(profiles_online_skins_label(1), "On") == 0);
        assert(strcmp(profiles_online_skins_label(99), "Off") == 0);
        assert(profiles_online_skins_from_name("off") == 0);
        assert(profiles_online_skins_from_name("on") == 1);
        assert(profiles_online_skins_from_name("true") == -1);
        assert(profiles_online_skins_from_name("") == -1);
        assert(profiles_online_skins_from_name(NULL) == -1);
        assert(profiles_valid_online_skins(0) && profiles_valid_online_skins(1));
        assert(!profiles_valid_online_skins(-1) &&
               !profiles_valid_online_skins(2));
        assert(profiles_next_online_skins(0) == 1);
        assert(profiles_next_online_skins(1) == 0);
        assert(profiles_next_online_skins(99) == 0);

        ProfileStore os;
        profiles_defaults(&os);
        assert(os.items[0].online_skins == 0);
        assert(profiles_add(&os, "Online 1.21.11", "1.21.11"));
        assert(os.items[1].online_skins == 0);
        assert(profiles_set_online_skins(&os, 1, 1));
        assert(os.items[1].online_skins == 1);
        assert(!profiles_set_online_skins(&os, 1, 2));
        assert(!profiles_set_online_skins(&os, 99, 1));
        assert(!profiles_set_online_skins(NULL, 0, 1));
        char oscfg[256];
        snprintf(oscfg, sizeof(oscfg), "%s/online_profiles.cfg", ROOT);
        assert(profiles_save(oscfg, &os));
        char osbuf[4096];
        FILE *osf = fopen(oscfg, "rb");
        assert(osf);
        size_t osn = fread(osbuf, 1, sizeof(osbuf) - 1, osf);
        fclose(osf);
        osbuf[osn] = '\0';
        assert(strstr(osbuf, "online_skins=Online 1.21.11|on\n") != NULL);
        assert(strstr(osbuf, "online_skins=26.4.1|") == NULL);
        ProfileStore osr;
        assert(profiles_load(oscfg, &osr));
        assert(osr.count == 2);
        assert(osr.items[0].online_skins == 0);
        assert(osr.items[1].online_skins == 1);
        // Upsert preserves the valid setting and repairs invalid memory values.
        osr.items[1].online_skins = 1;
        assert(profiles_upsert_ex(&osr, "Online 1.21.11", "1.21.11", "fabric",
                                  "0.20.1", NULL));
        assert(osr.items[1].online_skins == 1);
        osr.items[1].online_skins = 99;
        assert(profiles_upsert_ex(&osr, "Online 1.21.11", "1.21.11", "vanilla",
                                  "", NULL));
        assert(osr.items[1].online_skins == 0);
        // Invalid tokens are ignored (safe default Off); last valid line wins.
        char osmix[256];
        snprintf(osmix, sizeof(osmix), "%s/online_mix.cfg", ROOT);
        write_file(osmix,
            "online_skins=one|on\n"
            "online_skins=one|true\n"
            "online_skins=missing|on\n"
            "active=one\n"
            "profile=one|1.21.11\n"
            "online_skins=one|off\n"
            "online_skins=one|on\n"
            "online_skins=one|bad\n");
        ProfileStore osm;
        assert(profiles_load(osmix, &osm));
        assert(osm.count == 1 && osm.items[0].online_skins == 1);
        write_file(osmix, "active=one\nprofile=one|26.4.1\nonline_skins=one|true\n");
        assert(profiles_load(osmix, &osm));
        assert(osm.items[0].online_skins == 0);
        // Default-off saves stay byte-identical (no online_skins line).
        ProfileStore ooff;
        profiles_defaults(&ooff);
        assert(profiles_save(osmix, &ooff));
        osf = fopen(osmix, "rb");
        assert(osf);
        osn = fread(osbuf, 1, sizeof(osbuf) - 1, osf);
        fclose(osf);
        osbuf[osn] = '\0';
        assert(strstr(osbuf, "online_skins=") == NULL);
    }

    // Per-profile Native controller (mods): Experimental, off by default,
    // exact 1.21.11 only, non-default-only persistence, invalid/other-version
    // values ignored, and changing profile version clears it.
    {
        assert(strcmp(profiles_native_controller_name(0), "off") == 0);
        assert(strcmp(profiles_native_controller_name(1), "on") == 0);
        assert(strcmp(profiles_native_controller_name(-1), "") == 0);
        assert(strcmp(profiles_native_controller_name(2), "") == 0);
        assert(strcmp(profiles_native_controller_label(0), "Off") == 0);
        assert(strcmp(profiles_native_controller_label(1), "On") == 0);
        assert(strcmp(profiles_native_controller_label(99), "Off") == 0);
        assert(profiles_native_controller_from_name("off") == 0);
        assert(profiles_native_controller_from_name("on") == 1);
        assert(profiles_native_controller_from_name("true") == -1);
        assert(profiles_native_controller_from_name("") == -1);
        assert(profiles_native_controller_from_name(NULL) == -1);
        assert(profiles_valid_native_controller(0) &&
               profiles_valid_native_controller(1));
        assert(!profiles_valid_native_controller(-1) &&
               !profiles_valid_native_controller(2));
        assert(profiles_next_native_controller(0) == 1);
        assert(profiles_next_native_controller(1) == 0);
        assert(profiles_next_native_controller(99) == 0);

        ProfileStore nc;
        profiles_defaults(&nc);
        assert(nc.items[0].native_controller == 0);
        assert(profiles_add(&nc, "Modded 1.21.11", "1.21.11"));
        assert(profiles_add_ex(&nc, "Modded 26.4.1", "26.4.1", "fabric",
                               "0.20.1"));
        assert(nc.items[1].native_controller == 0);
        assert(nc.items[2].native_controller == 0);
        assert(profiles_set_native_controller(&nc, 1, 1));
        assert(nc.items[1].native_controller == 1);
        assert(!profiles_set_native_controller(&nc, 1, 2));
        assert(!profiles_set_native_controller(&nc, 99, 1));
        assert(!profiles_set_native_controller(NULL, 0, 1));
        char nccfg[512];
        snprintf(nccfg, sizeof(nccfg), "%s/native_profiles.cfg", ROOT);
        assert(profiles_save(nccfg, &nc));
        char ncbuf[4096];
        FILE *ncf = fopen(nccfg, "rb");
        assert(ncf);
        size_t ncn = fread(ncbuf, 1, sizeof(ncbuf) - 1, ncf);
        fclose(ncf);
        ncbuf[ncn] = '\0';
        assert(strstr(ncbuf, "native_controller=Modded 1.21.11|on\n") != NULL);
        assert(strstr(ncbuf, "native_controller=Modded 26.4.1|") == NULL);
        assert(strstr(ncbuf, "native_controller=26.4.1|") == NULL);
        ProfileStore ncr;
        assert(profiles_load(nccfg, &ncr));
        assert(ncr.count == 3);
        assert(ncr.items[0].native_controller == 0);
        assert(ncr.items[1].native_controller == 1);
        assert(ncr.items[2].native_controller == 0);
        // Same-version upsert preserves the setting; version change clears it.
        assert(profiles_upsert_ex(&ncr, "Modded 1.21.11", "1.21.11", "fabric",
                                  "0.20.1", NULL));
        assert(ncr.items[1].native_controller == 1);
        assert(profiles_upsert_ex(&ncr, "Modded 1.21.11", "1.21.10", "fabric",
                                  "0.20.1", NULL));
        assert(ncr.items[1].native_controller == 0);
        ncr.items[1].native_controller = 99;
        assert(profiles_upsert_ex(&ncr, "Modded 1.21.11", "1.21.10", "fabric",
                                  "0.20.1", NULL));
        assert(ncr.items[1].native_controller == 0);

        // Saved valid on for unsupported version is ignored; invalid token
        // ignored; last valid line wins.
        char ncmix[512];
        snprintf(ncmix, sizeof(ncmix), "%s/native_mix.cfg", ROOT);
        write_file(ncmix,
            "active=one\n"
            "profile=one|1.21.11\n"
            "profile=two|26.4.1\n"
            "native_controller=one|true\n"
            "native_controller=one|on\n"
            "native_controller=one|bad\n"
            "native_controller=two|on\n");
        ProfileStore ncm;
        assert(profiles_load(ncmix, &ncm));
        assert(ncm.count == 2);
        assert(ncm.items[0].native_controller == 1);
        assert(ncm.items[1].native_controller == 0);
        write_file(ncmix,
            "active=one\nprofile=one|1.21.11\nnative_controller=one|on\n"
            "native_controller=one|off\n");
        assert(profiles_load(ncmix, &ncm));
        assert(ncm.items[0].native_controller == 0);
        // Default-off saves stay byte-identical (no native_controller line).
        ProfileStore ncoff;
        profiles_defaults(&ncoff);
        assert(profiles_save(ncmix, &ncoff));
        ncf = fopen(ncmix, "rb");
        assert(ncf);
        ncn = fread(ncbuf, 1, sizeof(ncbuf) - 1, ncf);
        fclose(ncf);
        ncbuf[ncn] = '\0';
        assert(strstr(ncbuf, "native_controller=") == NULL);
        // Inconsistent in-memory on for a non-1.21.11 profile is not saved.
        ProfileStore ncunsupported;
        profiles_defaults(&ncunsupported);
        ncunsupported.items[0].native_controller = 1;
        assert(profiles_save(ncmix, &ncunsupported));
        ncf = fopen(ncmix, "rb");
        assert(ncf);
        ncn = fread(ncbuf, 1, sizeof(ncbuf) - 1, ncf);
        fclose(ncf);
        ncbuf[ncn] = '\0';
        assert(strstr(ncbuf, "native_controller=") == NULL);
        remove(nccfg);
        remove(ncmix);
    }

    printf("profiles_test OK\n");
    return 0;
}
