#include "modrinth.h"
#include "modrinth_codec.h"
#include "modrinth_manifest.h"
#include "http_policy.h"
#include "profiles.h"
#include "profile_perms.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

static const char *ROOT = "/tmp/tessel_modrinth_install_test";
static char GAME[512];
static int g_downloads = 0;

static const char SHA512_HELLO[] =
    "9b71d224bd62f3785d96d46ad3ea3d73319bfbc2890caadae2dff72519673ca7"
    "2323c3d99ba5c11d7c7acc6e14b8c5da0c4663475c2e5c3adef46f73bcdec043";
static const char SHA1_HELLO[] = "aaf4c61ddcc5e8a2dabede0f3b482cd9aea9434d";

static const char *BOP_ID = "TbVCBwPK";
static const char *BOP_PROJECT = "HXF82T3G";
static const char *BOP_FILE =
    "BiomesOPlenty-fabric-26.4.1-26.3.0.0.34.jar";
static const char *FAPI_ID = "PBs6hru1";
static const char *FAPI_OLD_ID = "FAPI0OLD";
static const char *FAPI_PROJECT = "P7dR8mSH";
static const char *FAPI_FILE = "fabric-api-0.170.1+26.4.1.jar";
static const char *FAPI_OLD_FILE = "fabric-api-0.170.0+26.4.1.jar";
static const char *BOP_EXACT_ID = "B0PEXACT";

void logf(const char *fmt, ...) { (void)fmt; }

bool profiles_game_dir(const LaunchProfile *p, char *out, size_t out_sz) {
    (void)p;
    int n = snprintf(out, out_sz, "%s", GAME);
    return n > 0 && (size_t)n < out_sz;
}
bool profiles_valid_name(const char *name) {
    return name && name[0] && strlen(name) < 64;
}
bool profiles_valid_version(const char *v) {
    return v && v[0] && strlen(v) < 64;
}
bool profile_perms_path_within(const char *root, const char *path) {
    (void)root;
    (void)path;
    return true;
}
static bool mkdir_path(const char *path) {
    char cmd[900];
    snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", path);
    return system(cmd) == 0;
}
bool profile_perms_ensure_dir(const char *data_root, const char *game_dir,
                              const char *rel, char *err, size_t err_sz) {
    (void)data_root;
    (void)err;
    (void)err_sz;
    char path[900];
    if (rel && rel[0])
        snprintf(path, sizeof(path), "%s/%s", game_dir, rel);
    else
        snprintf(path, sizeof(path), "%s", game_dir);
    return mkdir_path(path);
}
bool profile_perms_prepare_file(const char *data_root, const char *game_dir,
                                const char *rel, char *out, size_t out_sz,
                                char *err, size_t err_sz) {
    (void)data_root;
    (void)err;
    (void)err_sz;
    int n = snprintf(out, out_sz, "%s/%s", game_dir, rel);
    return n > 0 && (size_t)n < out_sz;
}
bool profile_perms_ensure_dir_under(const char *root, const char *path,
                                    unsigned mode, bool create_missing,
                                    bool chmod_existing, char *err,
                                    size_t err_sz) {
    (void)root;
    (void)mode;
    (void)create_missing;
    (void)chmod_existing;
    (void)err;
    (void)err_sz;
    return mkdir_path(path);
}
bool profile_perms_chmod_file_under(const char *root, const char *path,
                                    unsigned mode, char *err, size_t err_sz) {
    (void)root;
    (void)path;
    (void)mode;
    (void)err;
    (void)err_sz;
    return true;
}

extern "C" void modrinth_host_test_after_commit_begin(void) {}

static void write_file(const char *path, const char *data) {
    FILE *f = fopen(path, "wb");
    assert(f);
    size_t n = strlen(data);
    assert(fwrite(data, 1, n, f) == n);
    assert(fclose(f) == 0);
}

static std::string read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return "";
    std::string s;
    char buf[256];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) s.append(buf, n);
    fclose(f);
    return s;
}

static bool file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0;
}

static int count_dir_entries(const char *path) {
    char cmd[900];
    snprintf(cmd, sizeof(cmd),
             "find '%s' -mindepth 1 -maxdepth 1 -printf . | wc -c", path);
    FILE *p = popen(cmd, "r");
    if (!p) return -1;
    int n = 0;
    if (fscanf(p, "%d", &n) != 1) n = -1;
    pclose(p);
    return n;
}

static void json_escape(char *out, size_t out_sz, const char *in) {
    size_t n = 0;
    for (; in && *in && n + 2 < out_sz; in++) {
        if (*in == '\\' || *in == '"') {
            if (n + 3 >= out_sz) break;
            out[n++] = '\\';
        }
        out[n++] = *in;
    }
    out[n] = '\0';
}

static void version_json(char *out, size_t out_sz, const char *id,
                         const char *project_id, const char *version_number,
                         const char *environment, const char *date,
                         const char *filename, const char *dep_project,
                         const char *dep_version) {
    char fesc[256], veresc[128];
    json_escape(fesc, sizeof(fesc), filename);
    json_escape(veresc, sizeof(veresc), version_number);
    char deps[512] = "[]";
    if (dep_project && dep_project[0]) {
        if (dep_version && dep_version[0]) {
            snprintf(deps, sizeof(deps),
                     "[{\"version_id\":\"%s\",\"project_id\":\"%s\","
                     "\"file_name\":null,\"dependency_type\":\"required\"}]",
                     dep_version, dep_project);
        } else {
            snprintf(deps, sizeof(deps),
                     "[{\"version_id\":null,\"project_id\":\"%s\","
                     "\"file_name\":null,\"dependency_type\":\"required\"}]",
                     dep_project);
        }
    }
    snprintf(out, out_sz,
             "{\"id\":\"%s\",\"project_id\":\"%s\",\"version_number\":\"%s\","
             "\"version_type\":\"release\",\"status\":\"listed\","
             "\"environment\":\"%s\",\"date_published\":\"%s\","
             "\"game_versions\":[\"26.4.1\"],\"loaders\":[\"fabric\"],"
             "\"files\":[{\"url\":\"https://cdn.modrinth.com/data/%s/versions/%s/%s\","
             "\"filename\":\"%s\",\"primary\":true,\"size\":5,"
             "\"hashes\":{\"sha512\":\"%s\",\"sha1\":\"%s\"}}],"
             "\"dependencies\":%s}",
             id, project_id, veresc, environment, date, project_id, id, fesc,
             fesc, SHA512_HELLO, SHA1_HELLO, deps);
}

int http_modrinth_request(const char *url, char **out_body, size_t *out_bytes,
                          int *status, int *err, HttpRateLimit *rate_limit,
                          unsigned long long *retry_after) {
    (void)rate_limit;
    (void)retry_after;
    if (status) *status = 200;
    if (err) *err = 0;
    char json[4096];
    char bop[2048], bop_exact[2048], fapi[2048], fapi_old[2048];
    version_json(bop, sizeof(bop), BOP_ID, BOP_PROJECT, "26.3.0.0.34",
                 "client_and_server", "2026-12-27T22:12:48Z", BOP_FILE,
                 FAPI_PROJECT, NULL);
    version_json(bop_exact, sizeof(bop_exact), BOP_EXACT_ID, BOP_PROJECT,
                 "26.3.0.0.35", "client_and_server",
                 "2026-12-28T00:00:00Z", BOP_FILE, FAPI_PROJECT, FAPI_ID);
    version_json(fapi, sizeof(fapi), FAPI_ID, FAPI_PROJECT, "0.170.1+26.4.1",
                 "client_or_server_prefers_both",
                 "2026-12-22T14:27:32Z", FAPI_FILE, NULL, NULL);
    version_json(fapi_old, sizeof(fapi_old), FAPI_OLD_ID, FAPI_PROJECT,
                 "0.170.0+26.4.1", "client_or_server_prefers_both",
                 "2026-12-18T10:57:32Z", FAPI_OLD_FILE, NULL, NULL);
    if (strstr(url, "/version/") != NULL && strstr(url, BOP_EXACT_ID)) {
        snprintf(json, sizeof(json), "%s", bop_exact);
    } else if (strstr(url, "/version/") != NULL && strstr(url, BOP_ID)) {
        snprintf(json, sizeof(json), "%s", bop);
    } else if (strstr(url, "/version/") != NULL && strstr(url, FAPI_OLD_ID)) {
        snprintf(json, sizeof(json), "%s", fapi_old);
    } else if (strstr(url, "/version/") != NULL && strstr(url, FAPI_ID)) {
        snprintf(json, sizeof(json), "%s", fapi);
    } else if (strstr(url, "/project/") != NULL &&
               strstr(url, FAPI_PROJECT)) {
        snprintf(json, sizeof(json), "[%s]", fapi);
    } else {
        return -1;
    }
    size_t n = strlen(json);
    *out_body = (char *)malloc(n + 1);
    assert(*out_body);
    memcpy(*out_body, json, n + 1);
    if (out_bytes) *out_bytes = n;
    return 0;
}

int http_modrinth_get(const char *url, const char *out_path, int *status,
                      size_t *bytes, int *err, HttpRateLimit *rate_limit,
                      unsigned long long *retry_after) {
    (void)url;
    (void)rate_limit;
    (void)retry_after;
    g_downloads++;
    FILE *f = fopen(out_path, "wb");
    if (!f) return -1;
    assert(fwrite("hello", 1, 5, f) == 5);
    assert(fclose(f) == 0);
    if (status) *status = 200;
    if (bytes) *bytes = 5;
    if (err) *err = 0;
    return 0;
}

static void reset_profile(void) {
    modrinth_stop();
    char cmd[900];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", ROOT);
    assert(system(cmd) == 0);
    snprintf(GAME, sizeof(GAME), "%s/game", ROOT);
    assert(mkdir_path(ROOT));
    assert(mkdir_path(GAME));
    char mods[700];
    snprintf(mods, sizeof(mods), "%s/mods", GAME);
    assert(mkdir_path(mods));
    g_downloads = 0;
}

static void wait_modrinth(void) {
    for (int i = 0; i < 5000; i++) {
        int t = modrinth_tick();
        if (t == 2) return;
        usleep(1000);
    }
    assert(!"modrinth job timed out");
}

static ModrinthSnapshot run_install_version(const char *version_id, char *err,
                                            size_t err_sz) {
    assert(modrinth_install_begin(BOP_PROJECT, "biomes-o-plenty",
                                  "Biomes O' Plenty", version_id,
                                  MODRINTH_TYPE_MOD, "TestProfile", "26.4.1",
                                  true, err, err_sz) == 0);
    wait_modrinth();
    ModrinthSnapshot snap;
    modrinth_snapshot(&snap);
    return snap;
}

static ModrinthSnapshot run_install(char *err, size_t err_sz) {
    return run_install_version(BOP_ID, err, err_sz);
}

static void load_manifest(ModrinthManifest *m) {
    char mpath[700];
    snprintf(mpath, sizeof(mpath), "%s/%s", GAME, MODRINTH_MANIFEST_NAME);
    bool exists = false;
    char err[160] = "";
    assert(modrinth_manifest_load_file(mpath, m, &exists, err, sizeof(err)));
    assert(exists);
}

static void seed_fabric_manifest(const char *filename, long long size,
                                 const char *version_id,
                                 const char *version_number, bool user_file) {
    ModrinthManifest m;
    modrinth_manifest_init(&m);
    ModrinthManifestEntry e;
    memset(&e, 0, sizeof(e));
    snprintf(e.type, sizeof(e.type), "mod");
    snprintf(e.project_id, sizeof(e.project_id), "%s", FAPI_PROJECT);
    snprintf(e.slug, sizeof(e.slug), "fabric-api");
    snprintf(e.title, sizeof(e.title), "Fabric API");
    snprintf(e.version_id, sizeof(e.version_id), "%s", version_id);
    snprintf(e.version_number, sizeof(e.version_number), "%s",
             version_number);
    snprintf(e.filename, sizeof(e.filename), "%s", filename);
    snprintf(e.relative_path, sizeof(e.relative_path), "mods/%s", filename);
    snprintf(e.sha512, sizeof(e.sha512), "%s", SHA512_HELLO);
    snprintf(e.sha1, sizeof(e.sha1), "%s", SHA1_HELLO);
    e.size = size;
    e.installed_utc = 1700000000;
    e.user_file = user_file;
    assert(modrinth_manifest_upsert(&m, &e));
    char mpath[700], err[160] = "";
    snprintf(mpath, sizeof(mpath), "%s/%s", GAME, MODRINTH_MANIFEST_NAME);
    assert(modrinth_manifest_save_file(mpath, &m, err, sizeof(err)));
}

static void test_existing_identical_is_adopted(void) {
    reset_profile();
    char mods[700], fapi[1000], bop[1000], part[1040], manifest[800];
    snprintf(mods, sizeof(mods), "%s/mods", GAME);
    snprintf(fapi, sizeof(fapi), "%s/%s", mods, FAPI_FILE);
    snprintf(bop, sizeof(bop), "%s/%s", mods, BOP_FILE);
    snprintf(part, sizeof(part), "%s.part", bop);
    snprintf(manifest, sizeof(manifest), "%s/%s", GAME,
             MODRINTH_MANIFEST_NAME);
    // Pre-existing Fabric API installed outside Browse Modrinth (profile
    // Install Fabric API or user-added): identical SHA-512/size.
    write_file(fapi, "hello");
    char err[160] = "";
    ModrinthSnapshot snap = run_install(err, sizeof(err));
    assert(snap.phase == MODRINTH_PHASE_INSTALLED);
    assert(g_downloads == 1); // only BOP root; Fabric API already present
    assert(read_file(fapi) == "hello");
    assert(read_file(bop) == "hello");
    assert(!file_exists(part));
    ModrinthManifest m;
    load_manifest(&m);
    int fi = modrinth_manifest_find(&m, "mods/fabric-api-0.170.1+26.4.1.jar");
    int bi = modrinth_manifest_find(
        &m, "mods/BiomesOPlenty-fabric-26.4.1-26.3.0.0.34.jar");
    assert(fi >= 0 && bi >= 0);
    assert(m.entries[fi].user_file);
    assert(!m.entries[bi].user_file);
    // Removing the adopted entry must forget it without deleting the user's
    // file.
    assert(modrinth_remove_begin("TestProfile", "26.4.1", true,
                                 "mods/fabric-api-0.170.1+26.4.1.jar", err,
                                 sizeof(err)) == 0);
    wait_modrinth();
    modrinth_snapshot(&snap);
    assert(snap.phase == MODRINTH_PHASE_REMOVED);
    assert(file_exists(fapi));
    assert(read_file(fapi) == "hello");
    load_manifest(&m);
    assert(modrinth_manifest_find(&m, "mods/fabric-api-0.170.1+26.4.1.jar") <
           0);
    assert(modrinth_manifest_find(
               &m, "mods/BiomesOPlenty-fabric-26.4.1-26.3.0.0.34.jar") >= 0);
    modrinth_stop();
}

static void test_different_existing_file_asks(void) {
    reset_profile();
    char mods[700], fapi[1000], bop[1000];
    snprintf(mods, sizeof(mods), "%s/mods", GAME);
    snprintf(fapi, sizeof(fapi), "%s/%s", mods, FAPI_FILE);
    snprintf(bop, sizeof(bop), "%s/%s", mods, BOP_FILE);
    // Same filename but different content/hash: never overwrite or delete.
    write_file(fapi, "world");
    char err[160] = "";
    ModrinthSnapshot snap = run_install(err, sizeof(err));
    assert(snap.phase == MODRINTH_PHASE_ERROR);
    assert(strstr(snap.message, FAPI_FILE) != NULL);
    assert(strstr(snap.message, "remove or rename") != NULL);
    assert(g_downloads == 0);
    assert(read_file(fapi) == "world");
    assert(!file_exists(bop));
    assert(count_dir_entries(mods) == 1);
    modrinth_stop();
}

static void test_older_fabric_api_kept(void) {
    reset_profile();
    char mods[700], oldf[1000], newf[1000], bop[1000];
    snprintf(mods, sizeof(mods), "%s/mods", GAME);
    snprintf(oldf, sizeof(oldf), "%s/%s", mods, FAPI_OLD_FILE);
    snprintf(newf, sizeof(newf), "%s/%s", mods, FAPI_FILE);
    snprintf(bop, sizeof(bop), "%s/%s", mods, BOP_FILE);
    // Older Tessel-installed Fabric API (0.170.0) is compatible with 26.4.1
    // and Fabric; BOP's unpinned Fabric API dependency keeps it and continues.
    write_file(oldf, "hello");
    seed_fabric_manifest(FAPI_OLD_FILE, 5, FAPI_OLD_ID, "0.170.0+26.4.1",
                         false);
    char err[160] = "";
    ModrinthSnapshot snap = run_install(err, sizeof(err));
    assert(snap.phase == MODRINTH_PHASE_INSTALLED);
    assert(g_downloads == 1); // only BOP root; old compatible Fabric API kept
    assert(read_file(oldf) == "hello");
    assert(!file_exists(newf));
    assert(read_file(bop) == "hello");
    bool saw_note = false;
    for (int i = 0; i < snap.warning_count; i++) {
        if (strstr(snap.warnings[i], "Kept existing Fabric API") != NULL &&
            strstr(snap.warnings[i], "0.170.0+26.4.1") != NULL)
            saw_note = true;
    }
    assert(saw_note);
    ModrinthManifest m;
    load_manifest(&m);
    int oldi = modrinth_manifest_find(&m, "mods/fabric-api-0.170.0+26.4.1.jar");
    int newi = modrinth_manifest_find(&m, "mods/fabric-api-0.170.1+26.4.1.jar");
    int bi = modrinth_manifest_find(
        &m, "mods/BiomesOPlenty-fabric-26.4.1-26.3.0.0.34.jar");
    assert(oldi >= 0 && newi < 0 && bi >= 0);
    assert(strcmp(m.entries[oldi].version_id, FAPI_OLD_ID) == 0);
    assert(!m.entries[oldi].user_file);
    assert(count_dir_entries(mods) == 2); // old Fabric API + BOP
    modrinth_stop();

    // A user-added (user_file) compatible older Fabric API is still refused
    // and named, never auto-kept/replaced by the installer.
    reset_profile();
    write_file(oldf, "hello");
    seed_fabric_manifest(FAPI_OLD_FILE, 5, FAPI_OLD_ID, "0.170.0+26.4.1",
                         true);
    snap = run_install(err, sizeof(err));
    assert(snap.phase == MODRINTH_PHASE_ERROR);
    assert(strstr(snap.message, FAPI_OLD_FILE) != NULL);
    assert(g_downloads == 0);
    assert(read_file(oldf) == "hello");
    assert(!file_exists(newf));
    assert(!file_exists(bop));
    modrinth_stop();
}

static void test_newer_required_asks_and_replaces(void) {
    reset_profile();
    char mods[700], oldf[1000], newf[1000], bop[1000];
    snprintf(mods, sizeof(mods), "%s/mods", GAME);
    snprintf(oldf, sizeof(oldf), "%s/%s", mods, FAPI_OLD_FILE);
    snprintf(newf, sizeof(newf), "%s/%s", mods, FAPI_FILE);
    snprintf(bop, sizeof(bop), "%s/%s", mods, BOP_FILE);
    // Exact-version dependency requires the newer Fabric API. Tessel asks
    // before replacing its own older installed file.
    write_file(oldf, "hello");
    seed_fabric_manifest(FAPI_OLD_FILE, 5, FAPI_OLD_ID, "0.170.0+26.4.1",
                         false);
    char err[160] = "";
    ModrinthSnapshot snap =
        run_install_version(BOP_EXACT_ID, err, sizeof(err));
    assert(snap.phase == MODRINTH_PHASE_CONFIRM_REPLACE);
    assert(strstr(snap.message, FAPI_OLD_FILE) != NULL);
    assert(strstr(snap.message, FAPI_FILE) != NULL);
    assert(strstr(snap.message, "Tessel-installed") != NULL);
    assert(g_downloads == 0);
    assert(read_file(oldf) == "hello");
    assert(!file_exists(newf));
    assert(!file_exists(bop));
    err[0] = '\0';
    assert(modrinth_confirm_replace_begin(err, sizeof(err)) == 0);
    wait_modrinth();
    modrinth_snapshot(&snap);
    assert(snap.phase == MODRINTH_PHASE_INSTALLED);
    assert(g_downloads == 2); // newer Fabric API + BOP root
    assert(!file_exists(oldf));
    assert(read_file(newf) == "hello");
    assert(read_file(bop) == "hello");
    ModrinthManifest m;
    load_manifest(&m);
    assert(modrinth_manifest_find(&m, "mods/fabric-api-0.170.0+26.4.1.jar") <
           0);
    int newi = modrinth_manifest_find(&m, "mods/fabric-api-0.170.1+26.4.1.jar");
    assert(newi >= 0);
    assert(strcmp(m.entries[newi].version_id, FAPI_ID) == 0);
    assert(!m.entries[newi].user_file);
    assert(modrinth_manifest_find(
               &m, "mods/BiomesOPlenty-fabric-26.4.1-26.3.0.0.34.jar") >= 0);
    modrinth_stop();

    // The same exact-version requirement with a user-added old Fabric API
    // stays refused (named), not offered for replacement.
    reset_profile();
    write_file(oldf, "hello");
    seed_fabric_manifest(FAPI_OLD_FILE, 5, FAPI_OLD_ID, "0.170.0+26.4.1",
                         true);
    snap = run_install_version(BOP_EXACT_ID, err, sizeof(err));
    assert(snap.phase == MODRINTH_PHASE_ERROR);
    assert(strstr(snap.message, FAPI_OLD_FILE) != NULL);
    assert(strstr(snap.message, "remove or rename") != NULL);
    assert(g_downloads == 0);
    assert(read_file(oldf) == "hello");
    assert(!file_exists(newf));
    assert(!file_exists(bop));
    assert(modrinth_confirm_replace_begin(err, sizeof(err)) != 0);
    modrinth_stop();
}

static void test_untracked_other_version_asks(void) {
    reset_profile();
    char mods[700], oldf[1000], newf[1000], bop[1000];
    snprintf(mods, sizeof(mods), "%s/mods", GAME);
    snprintf(oldf, sizeof(oldf), "%s/%s", mods, FAPI_OLD_FILE);
    snprintf(newf, sizeof(newf), "%s/%s", mods, FAPI_FILE);
    snprintf(bop, sizeof(bop), "%s/%s", mods, BOP_FILE);
    // User-added different Fabric API version under another filename (no
    // manifest): do not silently add a duplicate.
    write_file(oldf, "hello");
    char err[160] = "";
    ModrinthSnapshot snap = run_install(err, sizeof(err));
    assert(snap.phase == MODRINTH_PHASE_ERROR);
    assert(strstr(snap.message, FAPI_OLD_FILE) != NULL);
    assert(strstr(snap.message, "remove or rename") != NULL);
    assert(g_downloads == 0);
    assert(read_file(oldf) == "hello");
    assert(!file_exists(newf));
    assert(!file_exists(bop));
    assert(count_dir_entries(mods) == 1);
    modrinth_stop();
}

int main(void) {
    test_existing_identical_is_adopted();
    test_different_existing_file_asks();
    test_older_fabric_api_kept();
    test_newer_required_asks_and_replaces();
    test_untracked_other_version_asks();
    modrinth_stop();
    char cmd[900];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", ROOT);
    assert(system(cmd) == 0);
    std::printf("modrinth_install_test OK\n");
    return 0;
}
