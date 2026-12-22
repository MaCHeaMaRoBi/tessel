#include "update_checker.h"
#include "http.h"

#include <atomic>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

void logf(const char *fmt, ...) { (void)fmt; }

enum MockMode {
    MOCK_OK = 0,
    MOCK_NET_FAIL,
    MOCK_HTTP_404,
    MOCK_TOO_BIG,
    MOCK_BAD_JSON,
    MOCK_BLOCK_OK
};

static std::mutex g_mock_mu;
static std::condition_variable g_mock_cv;
static MockMode g_mode = MOCK_OK;
static std::string g_body;
static bool g_block_entered = false;
static bool g_block_release = false;
static int g_calls = 0;
static std::string g_last_url;
static bool g_bad_request_shape = false;

static void mock_reset(MockMode mode, const std::string &body) {
    std::lock_guard<std::mutex> lk(g_mock_mu);
    g_mode = mode;
    g_body = body;
    g_block_entered = false;
    g_block_release = false;
    g_calls = 0;
    g_last_url.clear();
    g_bad_request_shape = false;
}

static void mock_release_block(void) {
    std::lock_guard<std::mutex> lk(g_mock_mu);
    g_block_release = true;
    g_mock_cv.notify_all();
}

static void mock_wait_entered(void) {
    std::unique_lock<std::mutex> lk(g_mock_mu);
    bool ok = g_mock_cv.wait_for(lk, std::chrono::seconds(5),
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

int http_request(bool post, const char *url, const char *body,
                 const char *const *headers, int nheaders, char **out_body,
                 size_t *out_bytes, int *status, int *err) {
    std::string body_copy;
    {
        std::unique_lock<std::mutex> lk(g_mock_mu);
        g_calls++;
        g_last_url = url ? url : "";
        if (post || body != NULL || headers != NULL || nheaders != 0)
            g_bad_request_shape = true;
        if (out_body) *out_body = NULL;
        if (out_bytes) *out_bytes = 0;
        if (status) *status = 0;
        if (err) *err = 0;
        body_copy = g_body;
        if (g_mode == MOCK_BLOCK_OK) {
            g_block_entered = true;
            g_mock_cv.notify_all();
            g_mock_cv.wait(lk, [] { return g_block_release; });
        }
        MockMode mode = g_mode;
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
        if (mode == MOCK_TOO_BIG) {
            std::string big = body_copy;
            if (big.size() <= UPDATE_CHECK_MAX_RESPONSE_BYTES)
                big.resize((size_t)UPDATE_CHECK_MAX_RESPONSE_BYTES + 1, ' ');
            if (status) *status = 200;
            if (out_body) *out_body = dup_string(big);
            if (out_bytes) *out_bytes = big.size();
            return 0;
        }
        if (mode == MOCK_BAD_JSON) {
            if (status) *status = 200;
            if (out_body) *out_body = dup_string("{broken");
            if (out_bytes) *out_bytes = 7;
            return 0;
        }
        if (status) *status = 200;
        if (out_body) *out_body = dup_string(body_copy);
        if (out_bytes) *out_bytes = body_copy.size();
        return 0;
    }
}

static void write_file(const char *path, const char *data) {
    FILE *f = fopen(path, "wb");
    assert(f);
    if (data && *data) assert(fwrite(data, 1, strlen(data), f) == strlen(data));
    assert(fclose(f) == 0);
}

static std::string read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    assert(f);
    std::string out;
    char buf[256];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    assert(!ferror(f));
    fclose(f);
    return out;
}

static int dir_count(const char *dir) {
    DIR *d = opendir(dir);
    assert(d != NULL);
    int count = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        count++;
    }
    closedir(d);
    return count;
}

static void test_versions(void) {
    assert(update_version_valid("1.12"));
    assert(update_version_valid("1.09"));
    assert(update_version_valid("2.00"));
    assert(update_version_valid("1.12.0"));
    assert(update_version_valid("1.12.3"));
    assert(update_version_valid("0.1"));
    assert(update_version_valid("999999.999999.999999"));
    assert(!update_version_valid(NULL));
    assert(!update_version_valid(""));
    assert(!update_version_valid("1"));
    assert(!update_version_valid("1."));
    assert(!update_version_valid(".12"));
    assert(!update_version_valid("1..12"));
    assert(!update_version_valid("1.12."));
    assert(!update_version_valid("1.12.3.4"));
    assert(!update_version_valid("v1.12"));
    assert(!update_version_valid("1.12\n"));
    assert(!update_version_valid("1.12 "));
    assert(!update_version_valid("1.12-beta"));
    assert(!update_version_valid("1.12.0-rc1"));
    assert(!update_version_valid("1.12.0+build"));
    assert(!update_version_valid("1.x"));
    assert(!update_version_valid("-1.12"));
    assert(!update_version_valid("1000000.1"));
    char longver[UPDATE_CHECK_VERSION_MAX + 8];
    memset(longver, '9', sizeof(longver) - 1);
    longver[sizeof(longver) - 1] = '\0';
    assert(!update_version_valid(longver));

    char out[UPDATE_CHECK_VERSION_MAX];
    assert(update_tag_normalize("v1.12", out, sizeof(out)));
    assert(strcmp(out, "1.12") == 0);
    assert(update_tag_normalize("V2.0.1", out, sizeof(out)));
    assert(strcmp(out, "2.0.1") == 0);
    assert(update_tag_normalize("1.12", out, sizeof(out)));
    assert(strcmp(out, "1.12") == 0);
    assert(!update_tag_normalize("vv1.12", out, sizeof(out)));
    assert(!update_tag_normalize("v1.12-beta", out, sizeof(out)));
    assert(!update_tag_normalize("latest", out, sizeof(out)));
    assert(!update_tag_normalize("v", out, sizeof(out)));
    assert(!update_tag_normalize("", out, sizeof(out)));
    assert(!update_tag_normalize(NULL, out, sizeof(out)));
    char tiny[3];
    assert(!update_tag_normalize("v1.12", tiny, sizeof(tiny)));

    assert(update_version_compare("1.09", "1.10") < 0);
    assert(update_version_compare("1.10", "1.11") < 0);
    assert(update_version_compare("1.11", "1.12") < 0);
    assert(update_version_compare("1.12", "1.12") == 0);
    assert(update_version_compare("1.12", "1.12.0") == 0);
    assert(update_version_compare("1.12.1", "1.12") > 0);
    assert(update_version_compare("1.13", "1.12") > 0);
    assert(update_version_compare("2.00", "1.99") > 0);
    assert(update_version_compare("0.9", "0.10") < 0);
    assert(update_version_compare("bad", "1.12") < 0);
    assert(update_version_compare("1.12", "bad") > 0);
    assert(update_version_compare("bad", "bad2") == 0);
    assert(update_version_compare(NULL, "1.12") < 0);
}

static std::string release_json(const char *tag, const char *url) {
    std::string s = "{\"tag_name\":\"";
    s += tag;
    s += "\",\"name\":\"Tessel release\",\"draft\":false,"
         "\"prerelease\":false,\"html_url\":\"";
    s += url;
    s += "\",\"assets\":[{\"name\":\"x\"}]}";
    return s;
}

static void test_parse_and_decide(void) {
    const char *good_url =
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.13";
    std::string good = release_json("v1.13", good_url);
    UpdateReleaseInfo info;
    memset(&info, 0x5a, sizeof(info));
    assert(update_parse_release_json(good.c_str(), good.size(),
                                     UPDATE_CHECK_REPO_OWNER,
                                     UPDATE_CHECK_REPO_NAME, &info));
    assert(strcmp(info.tag, "v1.13") == 0);
    assert(strcmp(info.version, "1.13") == 0);
    assert(strcmp(info.release_url, good_url) == 0);

    // Trailing JSON whitespace is accepted.
    std::string ws = good + " \r\n\t";
    assert(update_parse_release_json(ws.c_str(), ws.size(),
                                     UPDATE_CHECK_REPO_OWNER,
                                     UPDATE_CHECK_REPO_NAME, &info));
    // Plain numeric tag also normalizes.
    std::string plain = release_json(
        "1.13.2", "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/1.13.2");
    assert(update_parse_release_json(plain.c_str(), plain.size(),
                                     UPDATE_CHECK_REPO_OWNER,
                                     UPDATE_CHECK_REPO_NAME, &info));
    assert(strcmp(info.tag, "1.13.2") == 0);
    assert(strcmp(info.version, "1.13.2") == 0);

    // Malformed/bounded inputs.
    assert(!update_parse_release_json(NULL, good.size(), "a", "b", &info));
    assert(!update_parse_release_json(good.c_str(), good.size(), "a", "b",
                                      NULL));
    assert(!update_parse_release_json(good.c_str(), 0, "a", "b", &info));
    const char *broken = "{\"tag_name\":\"v1.13\"";
    assert(!update_parse_release_json(broken, strlen(broken), "a", "b",
                                      &info));
    const char *arr = "[\"v1.13\"]";
    assert(!update_parse_release_json(arr, strlen(arr), "a", "b", &info));
    std::string garbage = good + "x";
    assert(!update_parse_release_json(garbage.c_str(), garbage.size(),
                                      UPDATE_CHECK_REPO_OWNER,
                                      UPDATE_CHECK_REPO_NAME, &info));
    std::string extra_obj = good + " {}";
    assert(!update_parse_release_json(extra_obj.c_str(), extra_obj.size(),
                                      UPDATE_CHECK_REPO_OWNER,
                                      UPDATE_CHECK_REPO_NAME, &info));
    std::string with_nul = good;
    with_nul.push_back('\0');
    assert(!update_parse_release_json(with_nul.c_str(), with_nul.size(),
                                      UPDATE_CHECK_REPO_OWNER,
                                      UPDATE_CHECK_REPO_NAME, &info));
    std::string big(UPDATE_CHECK_MAX_RESPONSE_BYTES + 1, ' ');
    assert(!update_parse_release_json(big.c_str(), big.size(),
                                      UPDATE_CHECK_REPO_OWNER,
                                      UPDATE_CHECK_REPO_NAME, &info));
    const char *empty_obj = "{}";
    assert(!update_parse_release_json(empty_obj, strlen(empty_obj), "a", "b",
                                      &info));
    const char *num_tag =
        "{\"tag_name\":13,\"html_url\":"
        "\"https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.13\"}";
    assert(!update_parse_release_json(num_tag, strlen(num_tag),
                                      UPDATE_CHECK_REPO_OWNER,
                                      UPDATE_CHECK_REPO_NAME, &info));
    const char *no_url = "{\"tag_name\":\"v1.13\"}";
    assert(!update_parse_release_json(no_url, strlen(no_url),
                                      UPDATE_CHECK_REPO_OWNER,
                                      UPDATE_CHECK_REPO_NAME, &info));
    const char *no_tag =
        "{\"html_url\":\"https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.13\"}";
    assert(!update_parse_release_json(no_tag, strlen(no_tag),
                                      UPDATE_CHECK_REPO_OWNER,
                                      UPDATE_CHECK_REPO_NAME, &info));
    const char *bad_tag_num =
        "{\"tag_name\":\"v1.x\",\"html_url\":"
        "\"https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.x\"}";
    assert(!update_parse_release_json(bad_tag_num, strlen(bad_tag_num),
                                      UPDATE_CHECK_REPO_OWNER,
                                      UPDATE_CHECK_REPO_NAME, &info));
    // Invalid release URLs are rejected even with a valid tag.
    const char *bad_urls[] = {
        "https://evil.example/MaCHeaMaRoBi/tessel/releases/tag/v1.13",
        "http://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.13",
        "https://github.com:8443/MaCHeaMaRoBi/tessel/releases/tag/v1.13",
        "https://user@github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.13",
        "https://github.com/other/tessel/releases/tag/v1.13",
        "https://github.com/MaCHeaMaRoBi/other/releases/tag/v1.13",
        "https://github.com/MaCHeaMaRoBi/tessel/releases/latest",
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/",
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/../v1.13",
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.13?x=1",
        "https://github.com.evil.example/MaCHeaMaRoBi/tessel/releases/tag/v1.13",
    };
    for (size_t i = 0; i < sizeof(bad_urls) / sizeof(bad_urls[0]); i++) {
        std::string bad = release_json("v1.13", bad_urls[i]);
        assert(!update_parse_release_json(bad.c_str(), bad.size(),
                                          UPDATE_CHECK_REPO_OWNER,
                                          UPDATE_CHECK_REPO_NAME, &info));
    }
    // Wrong configured repo rejects an otherwise valid GitHub URL.
    assert(!update_parse_release_json(good.c_str(), good.size(),
                                      "other", UPDATE_CHECK_REPO_NAME, &info));

    // Decision helper.
    UpdateReleaseInfo rel;
    memset(&rel, 0, sizeof(rel));
    assert(update_decide("1.12", &rel) == UPDATE_CHECK_DECISION_NONE);
    assert(update_decide("bad", &rel) == UPDATE_CHECK_DECISION_NONE);
    snprintf(rel.version, sizeof(rel.version), "1.13");
    assert(update_decide("1.12", &rel) == UPDATE_CHECK_DECISION_AVAILABLE);
    assert(update_decide(NULL, &rel) == UPDATE_CHECK_DECISION_NONE);
    snprintf(rel.version, sizeof(rel.version), "1.12");
    assert(update_decide("1.12", &rel) == UPDATE_CHECK_DECISION_UP_TO_DATE);
    assert(update_decide("1.12.0", &rel) ==
           UPDATE_CHECK_DECISION_UP_TO_DATE);
    snprintf(rel.version, sizeof(rel.version), "1.11");
    assert(update_decide("1.12", &rel) == UPDATE_CHECK_DECISION_UP_TO_DATE);
    snprintf(rel.version, sizeof(rel.version), "1.12.1");
    assert(update_decide("1.12", &rel) == UPDATE_CHECK_DECISION_AVAILABLE);
}

static void test_settings(void) {
    UpdateCheckSettings s;
    memset(&s, 0, sizeof(s));
    update_check_settings_defaults(&s);
    assert(s.quiet_check);
    update_check_settings_defaults(NULL);

    char root[] = "/tmp/tessel_update_checker_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char cfg[512];
    snprintf(cfg, sizeof(cfg), "%s/update_check.cfg", root);

    // Missing/corrupt falls back to default enabled and returns false.
    s.quiet_check = false;
    assert(!update_check_settings_load(cfg, &s));
    assert(s.quiet_check);
    assert(!update_check_settings_load(NULL, &s));
    assert(s.quiet_check);
    assert(!update_check_settings_load(cfg, NULL));

    // Save atomic 0644, no temp leftovers, round-trippable.
    s.quiet_check = false;
    assert(update_check_settings_save(cfg, &s));
    struct stat stt;
    assert(stat(cfg, &stt) == 0 && ((stt.st_mode & 0777) == 0644));
    assert(read_file(cfg) == "quiet_check=0\n");
    assert(dir_count(root) == 1);
    s.quiet_check = true;
    assert(update_check_settings_load(cfg, &s));
    assert(!s.quiet_check); // loaded 0
    s.quiet_check = true;
    assert(update_check_settings_save(cfg, &s));
    assert(read_file(cfg) == "quiet_check=1\n");
    assert(update_check_settings_load(cfg, &s));
    assert(s.quiet_check);

    // Whitespace/CRLF, unknown keys, invalid values, last valid line wins.
    write_file(cfg,
               "other=1\r\n"
               "quiet_check = 0 \r\n"
               "quiet_check=maybe\r\n"
               "quiet_check = 1\r\n");
    assert(update_check_settings_load(cfg, &s));
    assert(s.quiet_check);
    write_file(cfg, "quiet_check=1\nquiet_check=0\nquiet_check=bad\n");
    assert(update_check_settings_load(cfg, &s));
    assert(!s.quiet_check);
    s.quiet_check = true;
    write_file(cfg, "quiet_check=maybe\n");
    assert(!update_check_settings_load(cfg, &s));
    assert(s.quiet_check); // default enabled
    s.quiet_check = false;
    write_file(cfg, "other=1\n");
    assert(!update_check_settings_load(cfg, &s));
    assert(s.quiet_check);
    write_file(cfg, "");
    assert(!update_check_settings_load(cfg, &s));
    assert(s.quiet_check);

    // Oversized and NUL-containing configs rejected.
    std::string big(UPDATE_CHECK_CFG_MAX_BYTES + 1, 'x');
    write_file(cfg, big.c_str());
    assert(!update_check_settings_load(cfg, &s));
    {
        FILE *nf = fopen(cfg, "wb");
        assert(nf);
        const char data[] = "quiet_check=0\0extra\n";
        assert(fwrite(data, 1, sizeof(data) - 1, nf) == sizeof(data) - 1);
        fclose(nf);
    }
    assert(!update_check_settings_load(cfg, &s));
    assert(s.quiet_check);

    // Non-regular/symlink rejected on load; save replaces a symlink path
    // atomically without following it.
    char sub[600];
    snprintf(sub, sizeof(sub), "%s/sub", root);
    assert(mkdir(sub, 0755) == 0);
    assert(!update_check_settings_load(sub, &s));
    assert(s.quiet_check);
    char target[600], link[600];
    snprintf(target, sizeof(target), "%s/target.cfg", root);
    snprintf(link, sizeof(link), "%s/link.cfg", root);
    write_file(target, "quiet_check=0\n");
    assert(symlink(target, link) == 0);
    assert(!update_check_settings_load(link, &s));
    assert(s.quiet_check);
    s.quiet_check = false;
    assert(update_check_settings_save(link, &s));
    assert(read_file(target) == "quiet_check=0\n");
    assert(read_file(link) == "quiet_check=0\n");
    s.quiet_check = true;
    assert(update_check_settings_save(link, &s));
    assert(read_file(target) == "quiet_check=0\n");
    assert(read_file(link) == "quiet_check=1\n");
    assert(update_check_settings_load(link, &s));
    assert(s.quiet_check); // valid regular target after replacement

    // Cycle on missing file starts from default enabled -> disabled.
    char cyc[512];
    snprintf(cyc, sizeof(cyc), "%s/cycle.cfg", root);
    UpdateCheckSettings out;
    memset(&out, 0, sizeof(out));
    assert(update_check_settings_cycle(cyc, &out));
    assert(!out.quiet_check);
    assert(read_file(cyc) == "quiet_check=0\n");
    assert(update_check_settings_cycle(cyc, &out));
    assert(out.quiet_check);
    assert(read_file(cyc) == "quiet_check=1\n");
    assert(update_check_settings_cycle(cyc, &out));
    assert(!out.quiet_check);
    assert(update_check_settings_load(cyc, &s) && !s.quiet_check);
    assert(update_check_settings_cycle(cyc, NULL));
    assert(update_check_settings_load(cyc, &s) && s.quiet_check);

    // Save failures: invalid args/missing directory leave nothing behind.
    assert(!update_check_settings_save(NULL, &s));
    assert(!update_check_settings_save(cfg, NULL));
    char missing[700];
    snprintf(missing, sizeof(missing), "%s/no_such_dir/update_check.cfg", root);
    assert(!update_check_settings_save(missing, &s));
    assert(!update_check_settings_cycle(missing, &out));

    remove(cyc);
    remove(link);
    remove(target);
    rmdir(sub);
    remove(cfg);
    rmdir(root);
}

static UpdateCheckPhase wait_final(UpdateChecker &checker) {
    for (int i = 0; i < 2000; i++) {
        int t = checker.tick();
        if (t == 2) return checker.phase();
        assert(t == 0 || t == 1);
        usleep(2000);
    }
    assert(false && "update checker timed out");
    return UPDATE_CHECK_IDLE;
}

static void test_checker_states(void) {
    const char *url1313 =
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.13";
    const char *url1212 =
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.12";

    UpdateChecker checker;
    UpdateCheckResult res;
    memset(&res, 0x5a, sizeof(res));
    checker.snapshot(&res);
    assert(res.update_available == false && res.decision == 0);
    assert(res.current_version[0] == '\0');
    assert(checker.phase() == UPDATE_CHECK_IDLE);
    assert(!checker.busy());
    assert(checker.tick() == 0);
    checker.snapshot(NULL);

    // Invalid installed version fails fast without network I/O.
    mock_reset(MOCK_OK, release_json("v1.13", url1313));
    assert(!checker.start("bad"));
    assert(g_calls == 0);
    assert(!checker.start(NULL));
    assert(g_calls == 0);
    assert(checker.phase() == UPDATE_CHECK_IDLE);

    // Update available.
    assert(checker.start("1.12"));
    assert(wait_final(checker) == UPDATE_CHECK_AVAILABLE);
    assert(checker.phase() == UPDATE_CHECK_AVAILABLE);
    checker.snapshot(&res);
    assert(res.decision == UPDATE_CHECK_DECISION_AVAILABLE);
    assert(res.update_available);
    assert(strcmp(res.current_version, "1.12") == 0);
    assert(strcmp(res.latest_tag, "v1.13") == 0);
    assert(strcmp(res.latest_version, "1.13") == 0);
    assert(strcmp(res.release_url, url1313) == 0);
    assert(g_calls == 1);
    assert(g_last_url == UPDATE_CHECK_API_URL);
    assert(!g_bad_request_shape);
    // Terminal event is reported once; snapshot persists.
    assert(checker.tick() == 0);
    checker.snapshot(&res);
    assert(res.update_available);

    // Up to date (equal and older releases).
    mock_reset(MOCK_OK, release_json("v1.12", url1212));
    assert(checker.start("1.12"));
    assert(wait_final(checker) == UPDATE_CHECK_UP_TO_DATE);
    checker.snapshot(&res);
    assert(res.decision == UPDATE_CHECK_DECISION_UP_TO_DATE);
    assert(!res.update_available);
    assert(strcmp(res.latest_version, "1.12") == 0);
    assert(strcmp(res.release_url, url1212) == 0);
    assert(checker.tick() == 0);

    mock_reset(MOCK_OK, release_json("v1.11", url1212));
    assert(checker.start("1.12"));
    assert(wait_final(checker) == UPDATE_CHECK_UP_TO_DATE);
    checker.snapshot(&res);
    assert(!res.update_available);
    assert(res.decision == UPDATE_CHECK_DECISION_UP_TO_DATE);

    // Silent failures: offline, non-200, oversized response, bad JSON.
    const MockMode fail_modes[] = {MOCK_NET_FAIL, MOCK_HTTP_404, MOCK_TOO_BIG,
                                   MOCK_BAD_JSON};
    for (size_t i = 0; i < sizeof(fail_modes) / sizeof(fail_modes[0]); i++) {
        mock_reset(fail_modes[i], release_json("v1.13", url1313));
        assert(checker.start("1.12"));
        assert(wait_final(checker) == UPDATE_CHECK_FAILED);
        checker.snapshot(&res);
        assert(res.decision == UPDATE_CHECK_DECISION_NONE);
        assert(!res.update_available);
        assert(res.latest_version[0] == '\0');
        assert(res.release_url[0] == '\0');
        assert(strcmp(res.current_version, "1.12") == 0);
        assert(checker.tick() == 0);
    }

    // Busy start is rejected without disturbing the active check; cancel
    // discards the in-flight response and publishes CANCELLED.
    mock_reset(MOCK_BLOCK_OK, release_json("v1.13", url1313));
    assert(checker.start("1.12"));
    mock_wait_entered();
    assert(checker.busy());
    assert(checker.tick() == 1);
    assert(!checker.start("1.12")); // one job at a time
    assert(checker.phase() == UPDATE_CHECK_RUNNING);
    checker.cancel();
    assert(checker.tick() == 1);
    mock_release_block();
    assert(wait_final(checker) == UPDATE_CHECK_CANCELLED);
    assert(checker.phase() == UPDATE_CHECK_CANCELLED);
    checker.snapshot(&res);
    assert(res.decision == UPDATE_CHECK_DECISION_NONE);
    assert(!res.update_available);
    assert(res.latest_tag[0] == '\0');
    assert(res.latest_version[0] == '\0');
    assert(res.release_url[0] == '\0');
    assert(strcmp(res.current_version, "1.12") == 0);
    assert(checker.tick() == 0);
    assert(!checker.busy());

    // Restart works after cancellation.
    mock_reset(MOCK_OK, release_json("v1.13", url1313));
    assert(checker.start("1.12"));
    assert(wait_final(checker) == UPDATE_CHECK_AVAILABLE);

    // stop() during an in-flight request cancels/joins and resets to idle.
    mock_reset(MOCK_BLOCK_OK, release_json("v1.13", url1313));
    assert(checker.start("1.12"));
    mock_wait_entered();
    std::thread releaser([] {
        usleep(20000);
        mock_release_block();
    });
    checker.stop();
    releaser.join();
    assert(!checker.busy());
    assert(checker.phase() == UPDATE_CHECK_IDLE);
    assert(checker.tick() == 0);
    checker.snapshot(&res);
    assert(res.current_version[0] == '\0');
    assert(res.decision == UPDATE_CHECK_DECISION_NONE);
    assert(!res.update_available);

    // Checker is reusable after stop().
    mock_reset(MOCK_OK, release_json("v1.13", url1313));
    assert(checker.start("1.12"));
    assert(wait_final(checker) == UPDATE_CHECK_AVAILABLE);
    checker.stop();
    assert(checker.phase() == UPDATE_CHECK_IDLE);
}

int main(void) {
    test_versions();
    test_parse_and_decide();
    test_settings();
    test_checker_states();
    std::printf("update_checker self-check OK\n");
    return 0;
}
