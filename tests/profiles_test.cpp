#include "profiles.h"
#include "http.h"
#include "log.h"
#include "mc_install.h"
#include "mc_version.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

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
    assert(!profiles_valid_version("bad version"));
    assert(!profiles_valid_version("bad/version"));
    assert(!profiles_valid_version("bad|version"));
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
    ProfileStore r2;
    assert(profiles_load(fout, &r2));
    assert(r2.count == 2 && r2.active == 1 && profiles_is_fabric(&r2.items[1]));

    printf("profiles_test OK\n");
    return 0;
}
