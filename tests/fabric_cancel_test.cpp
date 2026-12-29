#include "fabric.h"
#include "fabric_api.h"
#include "fabric_codec.h"
#include "profile_perms.h"
#include "profiles.h"
#include "sha1.h"

#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

// Host test for Round 15 cancel-safety of Fabric loader and Fabric API
// downloads. HTTP and profile paths are stubbed so no network or /data files
// are touched.
static const char *ROOT = "/tmp/tessel_fabric_cancel_test";
static const char *GAME = "/tmp/tessel_fabric_cancel_test/game";
static bool g_cancel_inside_get = false;
static bool g_cancel_api_inside_get = false;
static bool g_cancel_get_called = false;
static bool g_api_cancel_get_called = false;
static const char *LIB1 = "fabric-lib-one";
static const char *LIB2 = "fabric-lib-two";
static const char *API_JAR = "fabric-api-jar-payload";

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
bool profile_perms_ensure_dir(const char *data_root, const char *game_dir,
                              const char *rel, char *err, size_t err_sz) {
    (void)data_root;
    (void)err;
    (void)err_sz;
    char path[512];
    if (rel && rel[0])
        snprintf(path, sizeof(path), "%s/%s", game_dir, rel);
    else
        snprintf(path, sizeof(path), "%s", game_dir);
    char cmd[600];
    snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", path);
    return system(cmd) == 0;
}
bool profile_perms_prepare_file(const char *data_root, const char *game_dir,
                                const char *rel, char *out, size_t out_sz,
                                char *err, size_t err_sz) {
    (void)data_root;
    (void)err;
    (void)err_sz;
    int n = snprintf(out, out_sz, "%s/%s", game_dir, rel);
    if (n <= 0 || (size_t)n >= out_sz) return false;
    char dir[600];
    snprintf(dir, sizeof(dir), "%s", out);
    char *slash = strrchr(dir, '/');
    if (slash) {
        *slash = '\0';
        char cmd[700];
        snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", dir);
        if (system(cmd) != 0) return false;
    }
    return true;
}
bool profile_perms_path_within(const char *root, const char *path) {
    (void)root;
    (void)path;
    return true;
}
bool profile_perms_ensure_dir_under(const char *root, const char *path,
                                    unsigned mode, bool create_missing,
                                    bool chmod_existing, char *err, size_t err_sz) {
    (void)root;
    (void)mode;
    (void)create_missing;
    (void)chmod_existing;
    (void)err;
    (void)err_sz;
    char cmd[700];
    snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", path);
    return system(cmd) == 0;
}

static std::string sha1_of(const char *data) {
    Sha1 c;
    sha1_init(&c);
    sha1_update(&c, data, strlen(data));
    uint8_t d[20];
    sha1_final(&c, d);
    static const char hex[] = "0123456789abcdef";
    char out[41];
    for (int i = 0; i < 20; i++) {
        out[i * 2] = hex[d[i] >> 4];
        out[i * 2 + 1] = hex[d[i] & 15];
    }
    out[40] = '\0';
    return out;
}

static void write_file(const char *path, const char *data) {
    FILE *f = fopen(path, "wb");
    assert(f);
    size_t n = strlen(data);
    if (n) assert(fwrite(data, 1, n, f) == n);
    assert(fclose(f) == 0);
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

static const char *FABRIC_PHASE_URL =
    "https://meta.fabricmc.net/v2/versions/loader/26.4.1";
static const char *FABRIC_PROFILE_URL =
    "https://meta.fabricmc.net/v2/versions/loader/26.4.1/0.20.1/profile/json";
static const char *API_META_URL =
    "https://maven.fabricmc.net/net/fabricmc/fabric-api/fabric-api/maven-metadata.xml";
static const char *API_JAR_URL =
    "https://maven.fabricmc.net/net/fabricmc/fabric-api/fabric-api/0.170.0+26.4.1/fabric-api-0.170.0+26.4.1.jar";
static const char *API_SHA_URL =
    "https://maven.fabricmc.net/net/fabricmc/fabric-api/fabric-api/0.170.0+26.4.1/fabric-api-0.170.0+26.4.1.jar.sha1";

static std::atomic<bool> g_fabric_commit_entered{false};
static std::atomic<bool> g_fabric_commit_release{false};
static std::atomic<bool> g_api_commit_entered{false};
static std::atomic<bool> g_api_commit_release{false};

extern "C" void fabric_host_test_after_commit_begin(void) {
    g_fabric_commit_entered.store(true);
    while (!g_fabric_commit_release.load()) usleep(1000);
}
extern "C" void fabric_api_host_test_after_commit_begin(void) {
    g_api_commit_entered.store(true);
    while (!g_api_commit_release.load()) usleep(1000);
}

static char g_profile_json[2048];

static void build_profile_json(void) {
    std::string s1 = sha1_of(LIB1);
    std::string s2 = sha1_of(LIB2);
    snprintf(g_profile_json, sizeof(g_profile_json),
        "{\"id\":\"fabric-loader-0.20.1-26.4.1\",\"inheritsFrom\":\"26.4.1\","
        "\"mainClass\":\"M\",\"libraries\":["
        "{\"name\":\"a:b:1\",\"url\":\"https://maven.fabricmc.net/\","
        "\"sha1\":\"%s\",\"size\":%zu},"
        "{\"name\":\"c:d:1\",\"url\":\"https://maven.fabricmc.net/\","
        "\"sha1\":\"%s\",\"size\":%zu}]}",
        s1.c_str(), strlen(LIB1), s2.c_str(), strlen(LIB2));
}

int http_request(bool post, const char *url, const char *body,
                 const char *const *headers, int nheaders,
                 char **out_body, size_t *out_bytes, int *status, int *err) {
    (void)post; (void)body; (void)headers; (void)nheaders;
    if (status) *status = 200;
    if (err) *err = 0;
    const char *resp = NULL;
    if (strcmp(url, FABRIC_PHASE_URL) == 0)
        resp = "[{\"loader\":{\"version\":\"0.20.1\",\"stable\":true}}]";
    else if (strcmp(url, FABRIC_PROFILE_URL) == 0)
        resp = g_profile_json;
    else if (strcmp(url, API_META_URL) == 0)
        resp = "<metadata><versions><version>0.170.0+26.4.1</version></versions></metadata>";
    else if (strcmp(url, API_SHA_URL) == 0) {
        static std::string sha;
        sha = sha1_of(API_JAR);
        resp = sha.c_str();
    }
    if (!resp) return -1;
    size_t n = strlen(resp);
    if (out_body) {
        *out_body = (char *)malloc(n + 1);
        assert(*out_body);
        memcpy(*out_body, resp, n + 1);
    }
    if (out_bytes) *out_bytes = n;
    return 0;
}

int http_get_mode(const char *url, const char *out_path, unsigned out_mode,
                  int *status, size_t *bytes, int *err) {
    (void)out_mode;
    if (status) *status = 200;
    if (err) *err = 0;
    std::string payload;
    if (strcmp(url, API_JAR_URL) == 0) {
        payload = API_JAR;
        g_api_cancel_get_called = true;
        if (g_cancel_api_inside_get) fabric_api_cancel();
    } else {
        return -1;
    }
    write_file(out_path, payload.c_str());
    if (bytes) *bytes = payload.size();
    return 0;
}

int http_get(const char *url, const char *out_path, int *status, size_t *bytes,
             int *err) {
    if (status) *status = 200;
    if (err) *err = 0;
    std::string payload;
    if (strcmp(url, "https://maven.fabricmc.net/a/b/1/b-1.jar") == 0) {
        payload = LIB1;
    } else if (strcmp(url, "https://maven.fabricmc.net/c/d/1/d-1.jar") == 0) {
        payload = LIB2;
        g_cancel_get_called = true;
        if (g_cancel_inside_get) fabric_cancel();
    } else {
        return -1;
    }
    write_file(out_path, payload.c_str());
    if (bytes) *bytes = payload.size();
    return 0;
}

static void mkdir_p(const char *p) {
    char cmd[600];
    snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", p);
    assert(system(cmd) == 0);
}

static void wait_fabric(int *final_phase) {
    for (int i = 0; i < 5000; i++) {
        int t = fabric_tick();
        if (t == 2) {
            FabricStatus st;
            fabric_snapshot(&st);
            *final_phase = st.phase;
            return;
        }
        usleep(1000);
    }
    assert(!"fabric job timed out");
}

static void wait_api(int *final_phase) {
    for (int i = 0; i < 5000; i++) {
        int t = fabric_api_tick();
        if (t == 2) {
            FabricApiStatus st;
            fabric_api_snapshot(&st);
            *final_phase = st.phase;
            return;
        }
        usleep(1000);
    }
    assert(!"fabric api job timed out");
}

int main(void) {
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", ROOT);
    assert(system(cmd) == 0);
    mkdir_p(GAME);
    mkdir_p("/tmp/tessel_fabric_cancel_test/fabric");
    build_profile_json();

    const char *fabric_root = "/tmp/tessel_fabric_cancel_test/fabric";
    char loader_dir[512], profile_path[600], lib1[700], lib2[700];
    snprintf(loader_dir, sizeof(loader_dir), "%s/26.4.1/0.20.1", fabric_root);
    snprintf(profile_path, sizeof(profile_path), "%s/profile.json", loader_dir);
    snprintf(lib1, sizeof(lib1), "%s/libs/a/b/1/b-1.jar", loader_dir);
    snprintf(lib2, sizeof(lib2), "%s/libs/c/d/1/d-1.jar", loader_dir);

    // 1. Cancel Fabric loader during the second library download: nothing may
    // be installed (not even the first library), no profile.json and no .part
    // or hidden staging files may remain.
    g_cancel_inside_get = true;
    g_cancel_get_called = false;
    char err[160] = "";
    assert(fabric_begin("26.4.1", "TestProfile", err, sizeof(err)) == 0);
    int phase = -1;
    wait_fabric(&phase);
    assert(phase == FAB_IDLE);
    assert(g_cancel_get_called);
    assert(!file_exists(lib1));
    assert(!file_exists(lib2));
    assert(!file_exists(profile_path));
    assert(!file_exists((std::string(lib1) + ".part").c_str()));
    assert(!file_exists((std::string(lib2) + ".part").c_str()));
    assert(!file_exists(loader_dir) ||
           system("find '/tmp/tessel_fabric_cancel_test/fabric' -name '*.part' -o -name '.tessel-*' | grep -q .") != 0);
    fabric_stop();

    // 2. Cancel Fabric API while its jar download is in flight: no jar and no
    // .part file may remain in the profile mods folder.
    char mods_dir[600], api_jar[700], api_part[720];
    snprintf(mods_dir, sizeof(mods_dir), "%s/mods", GAME);
    snprintf(api_jar, sizeof(api_jar), "%s/fabric-api-0.170.0+26.4.1.jar", mods_dir);
    snprintf(api_part, sizeof(api_part), "%s.part", api_jar);
    g_cancel_api_inside_get = true;
    g_api_cancel_get_called = false;
    assert(fabric_api_begin("26.4.1", "TestProfile", err, sizeof(err)) == 0);
    int api_phase = -1;
    wait_api(&api_phase);
    assert(api_phase == FAB_API_IDLE);
    assert(g_api_cancel_get_called);
    assert(!file_exists(api_jar));
    assert(!file_exists(api_part));
    assert(fabric_api_phase_cancellable(FAB_API_INSTALLING) == false);
    fabric_api_stop();

    // 3. A normal Fabric API install reaches the final install phase; cancel
    // is refused there and the jar is committed whole.
    g_cancel_api_inside_get = false;
    g_api_cancel_get_called = false;
    g_api_commit_entered.store(false);
    g_api_commit_release.store(false);
    assert(fabric_api_begin("26.4.1", "TestProfile", err, sizeof(err)) == 0);
    for (int i = 0; i < 5000 && !g_api_commit_entered.load(); i++) usleep(1000);
    assert(g_api_commit_entered.load());
    FabricApiStatus ast;
    fabric_api_snapshot(&ast);
    assert(ast.phase == FAB_API_INSTALLING);
    assert(!fabric_api_phase_cancellable(ast.phase));
    fabric_api_cancel(); // refused while final install is running
    g_api_commit_release.store(true);
    api_phase = -1;
    wait_api(&api_phase);
    assert(api_phase == FAB_API_DONE);
    assert(g_api_cancel_get_called);
    assert(read_file(api_jar) == API_JAR);
    assert(!file_exists(api_part));

    // 4. Normal Fabric loader install completes; cancel is refused once the
    // final FAB_INSTALLING commit starts, and all verified files land.
    g_cancel_inside_get = false;
    g_cancel_get_called = false;
    g_fabric_commit_entered.store(false);
    g_fabric_commit_release.store(false);
    assert(fabric_begin("26.4.1", "TestProfile", err, sizeof(err)) == 0);
    for (int i = 0; i < 5000 && !g_fabric_commit_entered.load(); i++) usleep(1000);
    assert(g_fabric_commit_entered.load());
    FabricStatus fst;
    fabric_snapshot(&fst);
    assert(fst.phase == FAB_INSTALLING);
    assert(!fabric_phase_cancellable(fst.phase));
    fabric_cancel(); // refused while final install is running
    g_fabric_commit_release.store(true);
    phase = -1;
    wait_fabric(&phase);
    assert(phase == FAB_DONE);
    assert(g_cancel_get_called);
    assert(read_file(lib1) == LIB1);
    assert(read_file(lib2) == LIB2);
    assert(file_exists(profile_path));
    assert(!file_exists((std::string(lib1) + ".part").c_str()));
    assert(!file_exists((std::string(lib2) + ".part").c_str()));
    assert(system("find '/tmp/tessel_fabric_cancel_test/fabric' -name '*.part' -o -name '.tessel-*' | grep -q .") != 0);

    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", ROOT);
    assert(system(cmd) == 0);
    std::printf("fabric_cancel_test OK\n");
    return 0;
}
