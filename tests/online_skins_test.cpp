#include "online_skins.h"
#include "http.h"
#include "http_policy.h"
#include "mc_version.h"

#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <unistd.h>

enum MockMode {
    MOCK_OK = 0,
    MOCK_NET_FAIL,
    MOCK_HTTP_404,
    MOCK_BAD_BODY,
    MOCK_TOO_BIG,
    MOCK_BLOCK_OK
};

static std::mutex g_mu;
static std::condition_variable g_cv;
static MockMode g_mode = MOCK_OK;
static std::string g_body = "{\"ok\":true}";
static bool g_block_entered = false;
static bool g_block_release = false;
static int g_calls = 0;
static std::string g_last_url;
static int g_last_timeout = 0;

static void mock_reset(MockMode mode, const char *body) {
    std::lock_guard<std::mutex> lk(g_mu);
    g_mode = mode;
    g_body = body ? body : "";
    g_block_entered = false;
    g_block_release = false;
    g_calls = 0;
    g_last_url.clear();
    g_last_timeout = 0;
}

static void mock_release_block(void) {
    std::lock_guard<std::mutex> lk(g_mu);
    g_block_release = true;
    g_cv.notify_all();
}

static void mock_wait_entered(void) {
    std::unique_lock<std::mutex> lk(g_mu);
    bool ok = g_cv.wait_for(lk, std::chrono::seconds(5),
                            [] { return g_block_entered; });
    assert(ok);
}

static char *dup_string(const std::string &s) {
    char *p = (char *)malloc(s.size() + 1);
    assert(p != NULL);
    memcpy(p, s.data(), s.size());
    p[s.size()] = '\0';
    return p;
}

int http_services_probe_get(const char *url, int timeout_ms, char **out_body,
                            size_t *out_bytes, int *status, int *err) {
    std::string body_copy;
    {
        std::unique_lock<std::mutex> lk(g_mu);
        g_calls++;
        g_last_url = url ? url : "";
        g_last_timeout = timeout_ms;
        if (out_body) *out_body = NULL;
        if (out_bytes) *out_bytes = 0;
        if (status) *status = 0;
        if (err) *err = 0;
        body_copy = g_body;
        int mode = g_mode;
        if (mode == MOCK_BLOCK_OK) {
            g_block_entered = true;
            g_cv.notify_all();
            g_cv.wait(lk, [] { return g_block_release; });
        }
        if (mode == MOCK_NET_FAIL) {
            if (err) *err = -1;
            return -1;
        }
        if (mode == MOCK_HTTP_404) {
            if (status) *status = 404;
            if (out_body) *out_body = dup_string(body_copy);
            if (out_bytes) *out_bytes = body_copy.size();
            return -1;
        }
        if (mode == MOCK_BAD_BODY) {
            if (status) *status = 200;
            if (out_body) *out_body = dup_string(body_copy);
            if (out_bytes) *out_bytes = body_copy.size();
            return 0;
        }
        if (mode == MOCK_TOO_BIG) {
            std::string big(ONLINE_SKINS_PROBE_MAX_BYTES + 1, 'x');
            if (status) *status = 200;
            if (out_body) *out_body = dup_string(big);
            if (out_bytes) *out_bytes = big.size();
            return 0;
        }
        if (status) *status = 200;
        if (out_body) *out_body = dup_string(body_copy);
        if (out_bytes) *out_bytes = body_copy.size();
        return 0;
    }
}

static OnlineSkinsCheckPhase wait_final(OnlineSkinsChecker &checker) {
    for (int i = 0; i < 2000; i++) {
        int t = checker.tick();
        if (t == 2) return checker.phase();
        assert(t == 0 || t == 1);
        usleep(2000);
    }
    assert(false && "online skins checker timed out");
    return ONLINE_SKINS_CHECK_IDLE;
}

int main(void) {
    // Exact checked versions only.
    assert(mc_version_id_supports_online_skins("1.21.11"));
    assert(mc_version_id_supports_online_skins("26.4.1"));
    assert(!mc_version_id_supports_online_skins("26.4"));
    assert(!mc_version_id_supports_online_skins("26.4.2"));
    assert(!mc_version_id_supports_online_skins("26.3"));
    assert(!mc_version_id_supports_online_skins("1.21.1"));
    assert(!mc_version_id_supports_online_skins("1.21.10"));
    assert(!mc_version_id_supports_online_skins("1.21.11-rc1"));
    assert(!mc_version_id_supports_online_skins(""));
    assert(!mc_version_id_supports_online_skins(NULL));

    assert(strcmp(online_skins_probe_url("1.21.11"),
                  TESSEL_SERVICES_PUBLIC_KEYS_URL) == 0);
    assert(strcmp(online_skins_probe_url("26.4.1"),
                  TESSEL_SERVICES_DISCOVERY_URL) == 0);
    assert(online_skins_probe_url("26.4") == NULL);
    assert(online_skins_probe_url("1.21.1") == NULL);
    assert(online_skins_probe_url(NULL) == NULL);
    assert(http_url_services_probe_allowed(TESSEL_SERVICES_PUBLIC_KEYS_URL));
    assert(http_url_services_probe_allowed(TESSEL_SERVICES_DISCOVERY_URL));

    OnlineSkinsChecker checker;
    assert(checker.phase() == ONLINE_SKINS_CHECK_IDLE);
    assert(!checker.busy());
    assert(checker.tick() == 0);

    // Unsupported versions never perform network I/O.
    mock_reset(MOCK_OK, "{\"ok\":true}");
    assert(!checker.start("26.4"));
    assert(!checker.start(NULL));
    assert(!checker.start(""));
    assert(g_calls == 0);
    assert(!checker.busy());

    // 1.21.11 checks publickeys with a short timeout and no auth token.
    assert(checker.start("1.21.11"));
    assert(checker.busy());
    assert(!checker.start("26.4.1")); // one worker at a time
    assert(wait_final(checker) == ONLINE_SKINS_CHECK_REACHABLE);
    assert(g_calls == 1);
    assert(g_last_url == TESSEL_SERVICES_PUBLIC_KEYS_URL);
    assert(g_last_timeout == ONLINE_SKINS_PROBE_TIMEOUT_MS);
    assert(!checker.busy());
    assert(checker.tick() == 0);

    // 26.4.1 checks the discovery endpoint; restart works after terminal.
    mock_reset(MOCK_OK, "{\n  \"environment\": \"prod\"\n}");
    assert(checker.start("26.4.1"));
    assert(wait_final(checker) == ONLINE_SKINS_CHECK_REACHABLE);
    assert(g_last_url == TESSEL_SERVICES_DISCOVERY_URL);

    // Every failure detail keeps the safe fallback classification.
    const MockMode failures[] = {
        MOCK_NET_FAIL, MOCK_HTTP_404, MOCK_BAD_BODY, MOCK_TOO_BIG
    };
    for (size_t i = 0; i < sizeof(failures) / sizeof(failures[0]); i++) {
        mock_reset(failures[i],
                   failures[i] == MOCK_BAD_BODY ? "<html>no</html>" : "{}");
        assert(checker.start("1.21.11"));
        assert(wait_final(checker) == ONLINE_SKINS_CHECK_UNREACHABLE);
    }
    mock_reset(MOCK_OK, "");
    assert(checker.start("1.21.11"));
    assert(wait_final(checker) == ONLINE_SKINS_CHECK_UNREACHABLE);

    // Cancel discards an in-flight result even when the HTTP call returns OK.
    mock_reset(MOCK_BLOCK_OK, "{\"ok\":true}");
    assert(checker.start("1.21.11"));
    mock_wait_entered();
    checker.cancel();
    mock_release_block();
    assert(wait_final(checker) == ONLINE_SKINS_CHECK_CANCELLED);

    checker.stop();
    assert(!checker.busy());
    assert(checker.phase() == ONLINE_SKINS_CHECK_IDLE);
    assert(checker.tick() == 0);

    // Stop on an idle/finished checker is safe.
    mock_reset(MOCK_OK, "{\"ok\":true}");
    assert(checker.start("26.4.1"));
    assert(wait_final(checker) == ONLINE_SKINS_CHECK_REACHABLE);
    checker.stop();
    assert(checker.phase() == ONLINE_SKINS_CHECK_IDLE);

    std::printf("online_skins_test OK\n");
    return 0;
}
