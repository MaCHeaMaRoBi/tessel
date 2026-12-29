#include "auth.h"
#include "mc_launch.h"

#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

// Host test for Round 15 auth persistence safety: a cancelled sign-in or token
// refresh must never write the account file. Paths are redirected to /tmp and
// HTTP/auth statuses are stubbed.
static const char *ROOT = "/tmp/tessel_auth_commit_test";
static const char *SETTINGS = "/tmp/tessel_auth_commit_test/settings.cfg";
static const char *ACCOUNT = "/tmp/tessel_auth_commit_test/account.json";
static std::atomic<int> g_hook_calls{0};
static std::atomic<int> g_cancel_mode{0}; // 1 sign-in cancel, 2 refresh supersede

void logf(const char *fmt, ...) { (void)fmt; }

void mc_account_clear(McAccount *a) {
    if (a) memset(a, 0, sizeof(*a));
}

extern "C" void auth_host_test_before_save(void) {
    g_hook_calls.fetch_add(1);
    int mode = g_cancel_mode.exchange(0);
    if (mode == 1) auth_cancel();
    else if (mode == 2) auth_begin();
}

static void mkdir_p(const char *p) {
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", p);
    assert(system(cmd) == 0);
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

int http_request(bool post, const char *url, const char *body,
                 const char *const *headers, int nheaders,
                 char **out_body, size_t *out_bytes, int *status, int *err) {
    (void)post;
    (void)headers;
    (void)nheaders;
    if (out_body) *out_body = NULL;
    if (out_bytes) *out_bytes = 0;
    if (status) *status = 200;
    if (err) *err = 0;
    const char *resp = NULL;
    if (strstr(url, "devicecode") != NULL) {
        resp = "{\"device_code\":\"DEV\",\"user_code\":\"ABCD\","
               "\"verification_uri\":\"https://www.microsoft.com/link\","
               "\"expires_in\":900,\"interval\":2,\"message\":\"hi\"}";
    } else if (strstr(url, "oauth2/v2.0/token") != NULL) {
        if (body && strstr(body, "refresh_token") != NULL &&
            strstr(body, "grant_type=refresh_token") != NULL) {
            resp = "{\"access_token\":\"NEWMS\",\"refresh_token\":\"NEWRT\","
                   "\"expires_in\":3600}";
        } else {
            resp = "{\"access_token\":\"MSAT\",\"refresh_token\":\"RT1\","
                   "\"expires_in\":3600}";
        }
    } else if (strstr(url, "user.auth.xboxlive.com") != NULL) {
        resp = "{\"Token\":\"XBL\",\"DisplayClaims\":{\"xui\":[{\"uhs\":\"UH1\"}]}}";
    } else if (strstr(url, "xsts.auth.xboxlive.com") != NULL) {
        resp = "{\"Token\":\"XSTS\",\"DisplayClaims\":{\"xui\":[{\"uhs\":\"UH1\"}]}}";
    } else if (strstr(url, "login_with_xbox") != NULL) {
        resp = "{\"access_token\":\"MCAT\"}";
    } else if (strstr(url, "entitlements/mcstore") != NULL) {
        resp = "{\"items\":[{\"name\":\"game_minecraft\"}]}";
    } else if (strstr(url, "minecraft/profile") != NULL) {
        resp = "{\"id\":\"PID\",\"name\":\"Steve\"}";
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

static bool wait_hook(int want, int timeout_ms) {
    for (int i = 0; i < timeout_ms; i++) {
        if (g_hook_calls.load() >= want) return true;
        usleep(1000);
    }
    return false;
}

int main(void) {
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", ROOT);
    assert(system(cmd) == 0);
    mkdir_p(ROOT);
    write_file(SETTINGS,
               "client_id=11111111-2222-3333-4444-555555555555\n");

    // 1. Cancel sign-in right before the account would be saved: no
    // account.json may be created.
    g_hook_calls.store(0);
    g_cancel_mode.store(1);
    auth_init();
    auth_begin();
    auth_tick(); // starts the sign-in worker
    assert(wait_hook(1, 6000));
    auth_shutdown(); // join worker
    assert(!file_exists(ACCOUNT));

    // 2. Cancel/supersede a token refresh right before the account save: the
    // existing account file must keep the old tokens, never the new ones.
    write_file(ACCOUNT,
               "{\"name\":\"Steve\",\"id\":\"PID\","
               "\"mc_access_token\":\"OLDMC\",\"refresh_token\":\"OLDREFRESH\","
               "\"ms_expires_at\":1,\"ms_expires_in\":3600}");
    g_hook_calls.store(0);
    g_cancel_mode.store(2);
    auth_init(); // expired refresh token -> refresh DUE
    auth_tick(); // starts the refresh worker
    assert(wait_hook(1, 6000));
    auth_shutdown(); // join worker
    std::string acc = read_file(ACCOUNT);
    assert(acc.find("OLDREFRESH") != std::string::npos);
    assert(acc.find("NEWRT") == std::string::npos);

    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", ROOT);
    assert(system(cmd) == 0);
    std::printf("auth_commit_test OK\n");
    return 0;
}
