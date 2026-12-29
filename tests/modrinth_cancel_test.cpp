#include "modrinth.h"
#include "modrinth_codec.h"
#include "http_policy.h"
#include "profiles.h"
#include "profile_perms.h"

#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

static const char *ROOT = "/tmp/tessel_modrinth_cancel_test";
static const char *GAME = "/tmp/tessel_modrinth_cancel_test/game";
static const char SHA512_HELLO[] =
    "9b71d224bd62f3785d96d46ad3ea3d73319bfbc2890caadae2dff72519673ca7"
    "2323c3d99ba5c11d7c7acc6e14b8c5da0c4663475c2e5c3adef46f73bcdec043";
static const char SHA1_HELLO[] = "aaf4c61ddcc5e8a2dabede0f3b482cd9aea9434d";
static bool g_cancel_in_download = false;
static std::atomic<bool> g_commit_entered{false};
static std::atomic<bool> g_commit_release{false};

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
    char cmd[700];
    snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", path);
    return system(cmd) == 0;
}
bool profile_perms_ensure_dir(const char *data_root, const char *game_dir,
                              const char *rel, char *err, size_t err_sz) {
    (void)data_root;
    (void)err;
    (void)err_sz;
    char path[600];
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

extern "C" void modrinth_host_test_after_commit_begin(void) {
    g_commit_entered.store(true);
    while (!g_commit_release.load()) usleep(1000);
}

int http_modrinth_request(const char *url, char **out_body, size_t *out_bytes,
                          int *status, int *err, HttpRateLimit *rate_limit,
                          unsigned long long *retry_after) {
    (void)rate_limit;
    (void)retry_after;
    if (status) *status = 200;
    if (err) *err = 0;
    char json[2048];
    if (strstr(url, "/version/VER1") != NULL) {
        snprintf(json, sizeof(json),
            "{\"id\":\"VER1\",\"project_id\":\"PROJ1\","
            "\"version_number\":\"1.0\",\"version_type\":\"release\","
            "\"status\":\"listed\",\"environment\":\"client_only\","
            "\"date_published\":\"2026-01-01T00:00:00Z\","
            "\"game_versions\":[\"26.4.1\"],\"loaders\":[\"fabric\"],"
            "\"files\":[{\"url\":\"https://cdn.modrinth.com/data/PROJ1/versions/VER1/mod.jar\","
            "\"filename\":\"mod.jar\",\"primary\":true,\"size\":5,"
            "\"hashes\":{\"sha512\":\"%s\",\"sha1\":\"%s\"}}],"
            "\"dependencies\":[]}",
            SHA512_HELLO, SHA1_HELLO);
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
    FILE *f = fopen(out_path, "wb");
    if (!f) return -1;
    assert(fwrite("hello", 1, 5, f) == 5);
    assert(fclose(f) == 0);
    if (status) *status = 200;
    if (bytes) *bytes = 5;
    if (err) *err = 0;
    if (g_cancel_in_download) modrinth_cancel();
    return 0;
}

static bool file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0;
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

static void wait_modrinth(void) {
    for (int i = 0; i < 5000; i++) {
        int t = modrinth_tick();
        if (t == 2) return;
        usleep(1000);
    }
    assert(!"modrinth job timed out");
}

int main(void) {
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", ROOT);
    assert(system(cmd) == 0);
    mkdir_path(GAME);
    char err[160] = "";
    char jar[600];
    snprintf(jar, sizeof(jar), "%s/mods/mod.jar", GAME);
    char part[620];
    snprintf(part, sizeof(part), "%s.part", jar);

    // 1. Cancel during the file download: no installed jar, no .part leftover.
    g_cancel_in_download = true;
    assert(modrinth_install_begin("PROJ1", "proj", "Proj", "VER1",
                                  MODRINTH_TYPE_MOD, "TestProfile", "26.4.1",
                                  true, err, sizeof(err)) == 0);
    wait_modrinth();
    ModrinthSnapshot snap;
    modrinth_snapshot(&snap);
    assert(snap.phase == MODRINTH_PHASE_CANCELLED);
    assert(!file_exists(jar));
    assert(!file_exists(part));
    assert(system("find '/tmp/tessel_modrinth_cancel_test/game' -name '*.part' | grep -q .") != 0);
    modrinth_stop();

    // 2. Final commit is non-cancelable: cancel is refused while COMMITTING
    // and the verified file is installed whole.
    g_cancel_in_download = false;
    g_commit_entered.store(false);
    g_commit_release.store(false);
    assert(modrinth_install_begin("PROJ1", "proj", "Proj", "VER1",
                                  MODRINTH_TYPE_MOD, "TestProfile", "26.4.1",
                                  true, err, sizeof(err)) == 0);
    for (int i = 0; i < 5000 && !g_commit_entered.load(); i++) usleep(1000);
    assert(g_commit_entered.load());
    modrinth_snapshot(&snap);
    assert(snap.phase == MODRINTH_PHASE_COMMITTING);
    assert(!modrinth_phase_cancellable(snap.phase));
    assert(!modrinth_cancel());
    g_commit_release.store(true);
    wait_modrinth();
    modrinth_snapshot(&snap);
    assert(snap.phase == MODRINTH_PHASE_INSTALLED);
    assert(read_file(jar) == "hello");
    assert(!file_exists(part));
    assert(file_exists("/tmp/tessel_modrinth_cancel_test/game/.tessel-modrinth.json"));
    modrinth_stop();

    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", ROOT);
    assert(system(cmd) == 0);
    std::printf("modrinth_cancel_test OK\n");
    return 0;
}
