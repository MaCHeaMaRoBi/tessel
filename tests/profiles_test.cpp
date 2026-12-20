#include "profiles.h"
#include "mc_version.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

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
    assert(profiles_save(cfg, &s));

    ProfileStore r;
    assert(profiles_load(cfg, &r));
    assert(r.count == 3);
    assert(r.active == 2);
    assert(strcmp(r.items[1].name, "1.16.5") == 0);
    assert(strcmp(r.items[1].version, "1.16.5") == 0);
    assert(strcmp(profiles_active(&r)->name, "My World") == 0);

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

    printf("profiles_test OK\n");
    return 0;
}
