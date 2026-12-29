#include "http.h"
#include "log.h"
#include "mc_install.h"
#include "profile_perms.h"
#include "mc_version.h"
#include "profiles.h"
#include "sha1.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

// mc_install.cpp is linked for marker/layout verification helpers; HTTP is
// stubbed for the corrupt-partial retry test.
static int g_http_mode = 0;  // 0 fail, 1 good, 2 corrupt once then good, 3 always corrupt
static int g_http_calls = 0;
static const char *g_http_good = "verified-payload";
static size_t g_http_good_len = 16;
static void write_raw(const char *path, const char *data, size_t len);

int http_get(const char *url, const char *out_path, int *status, size_t *bytes, int *err) {
    (void)url;
    g_http_calls++;
    if (g_http_mode == 0) return -1;
    bool good = (g_http_mode == 1) ||
                (g_http_mode == 2 && g_http_calls > 1);
    char buf[64];
    assert(g_http_good_len <= sizeof(buf));
    memcpy(buf, g_http_good, g_http_good_len);
    if (!good) buf[0] = (buf[0] == 'X') ? 'Y' : 'X';
    write_raw(out_path, buf, g_http_good_len);
    if (status) *status = 200;
    if (bytes) *bytes = g_http_good_len;
    if (err) *err = 0;
    return 0;
}
void logf(const char *fmt, ...) { (void)fmt; }

static const char *ROOT = "/tmp/tessel_install_marker_test";
static char HEX1[41];
static char HEX2[41];
static char CLIENT_SHA[41];
static char LIB_SHA[41];
static char LOG_SHA[41];
static size_t g_lib_len = 3;
static char g_lib_fill = 'L';

static void clean_root(void) {
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", ROOT);
    assert(system(cmd) == 0);
}

static void clean_path(const char *path) {
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", path);
    assert(system(cmd) == 0);
}

static void mkdir_p(const char *path) {
    char buf[512];
    int n = snprintf(buf, sizeof(buf), "%s", path);
    assert(n > 0 && (size_t)n < sizeof(buf));
    for (char *p = buf + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(buf, 0755);
            *p = '/';
        }
    }
    mkdir(buf, 0755);
}

static void write_raw(const char *path, const char *data, size_t len) {
    char dir[512];
    int n = snprintf(dir, sizeof(dir), "%s", path);
    assert(n > 0 && (size_t)n < sizeof(dir));
    char *slash = strrchr(dir, '/');
    assert(slash != NULL);
    *slash = '\0';
    mkdir_p(dir);
    FILE *f = fopen(path, "wb");
    assert(f != NULL);
    if (len > 0) assert(fwrite(data, 1, len, f) == len);
    assert(fclose(f) == 0);
}

static void write_bytes(const char *path, const char *data, size_t len) {
    write_raw(path, data, len);
}

static void write_sized(const char *path, size_t len, char fill) {
    char buf[128];
    assert(len <= sizeof(buf));
    memset(buf, fill, len);
    write_bytes(path, buf, len);
}

static void write_repeated(const char *path, size_t len, char fill) {
    char dir[512];
    int n = snprintf(dir, sizeof(dir), "%s", path);
    assert(n > 0 && (size_t)n < sizeof(dir));
    char *slash = strrchr(dir, '/');
    assert(slash != NULL);
    *slash = '\0';
    mkdir_p(dir);
    FILE *f = fopen(path, "wb");
    assert(f != NULL);
    char buf[4096];
    memset(buf, fill, sizeof(buf));
    size_t left = len;
    while (left > 0) {
        size_t chunk = left < sizeof(buf) ? left : sizeof(buf);
        assert(fwrite(buf, 1, chunk, f) == chunk);
        left -= chunk;
    }
    assert(fclose(f) == 0);
}

static void write_str(const char *path, const char *s) {
    write_bytes(path, s, strlen(s));
}

static void path_for(char *out, size_t sz, const char *suffix) {
    int n = snprintf(out, sz, "%s/%s", ROOT, suffix);
    assert(n > 0 && (size_t)n < sz);
}

static void digest_hex(const uint8_t d[20], char out[41]) {
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 20; i++) {
        out[i * 2] = hex[d[i] >> 4];
        out[i * 2 + 1] = hex[d[i] & 15];
    }
    out[40] = '\0';
}

static void sha1_hex_bytes(const void *data, size_t len, char out[41]) {
    Sha1 c;
    sha1_init(&c);
    sha1_update(&c, data, len);
    uint8_t d[20];
    sha1_final(&c, d);
    digest_hex(d, out);
}

static void sha1_hex_repeated(size_t len, char fill, char out[41]) {
    Sha1 c;
    sha1_init(&c);
    char buf[4096];
    memset(buf, fill, sizeof(buf));
    size_t left = len;
    while (left > 0) {
        size_t chunk = left < sizeof(buf) ? left : sizeof(buf);
        sha1_update(&c, buf, chunk);
        left -= chunk;
    }
    uint8_t d[20];
    sha1_final(&c, d);
    digest_hex(d, out);
}

static void set_lib_fixture(size_t len, char fill) {
    g_lib_len = len;
    g_lib_fill = fill;
    sha1_hex_repeated(len, fill, LIB_SHA);
}

static void init_fixture_hashes(void) {
    sha1_hex_bytes("AAAA", 4, HEX1);
    sha1_hex_bytes("BBBBBBB", 7, HEX2);
    sha1_hex_repeated(5, 'J', CLIENT_SHA);
    set_lib_fixture(3, 'L');
    sha1_hex_repeated(6, 'C', LOG_SHA);
}

static size_t asset_index_json_ex(char *out, size_t sz, bool virtual_assets) {
    int n = snprintf(out, sz,
        "{%s\"objects\":{"
        "\"asset/one\":{\"size\":4,\"hash\":\"%s\"},"
        "\"asset/two\":{\"size\":7,\"hash\":\"%s\"}"
        "}}", virtual_assets ? "\"virtual\":true," : "", HEX1, HEX2);
    assert(n > 0 && (size_t)n < sz);
    return (size_t)n;
}

static size_t asset_index_json(char *out, size_t sz) {
    return asset_index_json_ex(out, sz, false);
}

static size_t version_json(const char *id, char *out, size_t sz, size_t ai_size,
                           const char *ai_sha) {
    int n = snprintf(out, sz,
        "{\"id\":\"%s\","
        "\"downloads\":{\"client\":{\"url\":\"https://example.invalid/client.jar\","
        "\"sha1\":\"%s\",\"size\":5}},"
        "\"assetIndex\":{\"id\":\"test-index\",\"url\":\"https://example.invalid/index.json\","
        "\"sha1\":\"%s\",\"size\":%llu},"
        "\"libraries\":[{\"name\":\"example:lib:1\",\"downloads\":{\"artifact\":{"
        "\"path\":\"com/example/lib.jar\",\"url\":\"https://example.invalid/lib.jar\","
        "\"sha1\":\"%s\",\"size\":%llu}}}],"
        "\"logging\":{\"client\":{\"file\":{\"id\":\"client-test.xml\","
        "\"url\":\"https://example.invalid/client-test.xml\",\"sha1\":\"%s\",\"size\":6}}}}",
        id, CLIENT_SHA, ai_sha, (unsigned long long)ai_size, LIB_SHA,
        (unsigned long long)g_lib_len, LOG_SHA);
    assert(n > 0 && (size_t)n < sz);
    return (size_t)n;
}

// Creates the full required-file layout with no completion marker.
static void create_full_layout_ex(const char *id, bool virtual_assets) {
    char idx[1024], vjson[2048], p[512], rel[256], idx_sha[41];
    size_t idx_len = asset_index_json_ex(idx, sizeof(idx), virtual_assets);
    sha1_hex_bytes(idx, idx_len, idx_sha);
    size_t vj_len = version_json(id, vjson, sizeof(vjson), idx_len, idx_sha);
    assert(vj_len > 0);

    snprintf(rel, sizeof(rel), "versions/%s/%s.json", id, id); path_for(p, sizeof(p), rel); write_str(p, vjson);
    snprintf(rel, sizeof(rel), "versions/%s/client.jar", id); path_for(p, sizeof(p), rel); write_repeated(p, 5, 'J');
    path_for(p, sizeof(p), "libraries/com/example/lib.jar"); write_repeated(p, g_lib_len, g_lib_fill);
    path_for(p, sizeof(p), "assets/indexes/test-index.json"); write_str(p, idx);
    snprintf(rel, sizeof(rel), "assets/objects/%.2s/%s", HEX1, HEX1);
    path_for(p, sizeof(p), rel); write_repeated(p, 4, 'A');
    snprintf(rel, sizeof(rel), "assets/objects/%.2s/%s", HEX2, HEX2);
    path_for(p, sizeof(p), rel); write_repeated(p, 7, 'B');
    path_for(p, sizeof(p), "assets/log_configs/client-test.xml"); write_repeated(p, 6, 'C');
}

static void create_full_layout(const char *id) {
    create_full_layout_ex(id, false);
}

// Creates only the version JSON + client.jar (as client_download leaves after
// an interrupted install before libraries/assets are complete).
static void create_interrupted_layout(const char *id) {
    char idx[1024], vjson[2048], p[512], rel[256], idx_sha[41];
    size_t idx_len = asset_index_json(idx, sizeof(idx));
    sha1_hex_bytes(idx, idx_len, idx_sha);
    size_t vj_len = version_json(id, vjson, sizeof(vjson), idx_len, idx_sha);
    assert(vj_len > 0);
    snprintf(rel, sizeof(rel), "versions/%s/%s.json", id, id); path_for(p, sizeof(p), rel); write_str(p, vjson);
    snprintf(rel, sizeof(rel), "versions/%s/client.jar", id); path_for(p, sizeof(p), rel); write_repeated(p, 5, 'J');
}

static void marker_path_for(const char *id, char *out, size_t sz) {
    char rel[256];
    snprintf(rel, sizeof(rel), "versions/%s/%s", id, MC_INSTALL_MARKER_NAME);
    path_for(out, sz, rel);
}

static bool file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0;
}

static bool file_content_equals(const char *path, const char *want, size_t n) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char buf[64];
    size_t got = fread(buf, 1, sizeof(buf), f);
    fclose(f);
    return got == n && memcmp(buf, want, n) == 0;
}

static void corrupt_file_same_size(const char *path) {
    FILE *f = fopen(path, "r+b");
    assert(f != NULL);
    int c = fgetc(f);
    assert(c != EOF);
    assert(fseek(f, 0, SEEK_SET) == 0);
    assert(fputc(c == 'X' ? 'Y' : 'X', f) != EOF);
    assert(fclose(f) == 0);
}

static void wait_verify_done(void) {
    for (int i = 0; i < 200000; i++) {
        int rc = mc_install_verify_tick();
        if (rc == 2) return;
        assert(rc == 1);
        usleep(1000);
    }
    assert(!"verify did not finish");
}

static void test_http_retry(void) {
    char p[512];
    path_for(p, sizeof(p), "retry/file.bin");
    char sha[41];
    sha1_hex_bytes(g_http_good, g_http_good_len, sha);
    const char *url = "https://libraries.minecraft.net/test-retry.bin";

    // Existing same-size corrupt destination is replaced.
    write_bytes(p, "corrupt-payload!", g_http_good_len);
    g_http_mode = 1;
    g_http_calls = 0;
    assert(mc_install_ensure_file(p, url, sha, (long long)g_http_good_len));
    assert(g_http_calls == 1);
    char got[64] = {0};
    FILE *f = fopen(p, "rb");
    assert(f != NULL && fread(got, 1, g_http_good_len, f) == g_http_good_len);
    fclose(f);
    assert(memcmp(got, g_http_good, g_http_good_len) == 0);

    // Corrupt .part on the first attempt triggers one fresh retry.
    path_for(p, sizeof(p), "retry/file2.bin");
    g_http_mode = 2;
    g_http_calls = 0;
    assert(mc_install_ensure_file(p, url, sha, (long long)g_http_good_len));
    assert(g_http_calls == 2);
    assert(file_exists(p));
    char part[560];
    assert(snprintf(part, sizeof(part), "%s.part", p) > 0);
    assert(!file_exists(part));

    // Persistent SHA mismatch fails after one retry and leaves no output.
    path_for(p, sizeof(p), "retry/file3.bin");
    g_http_mode = 3;
    g_http_calls = 0;
    assert(!mc_install_ensure_file(p, url, sha, (long long)g_http_good_len));
    assert(g_http_calls == 2);
    assert(!file_exists(p));
    assert(snprintf(part, sizeof(part), "%s.part", p) > 0);
    assert(!file_exists(part));
    g_http_mode = 0;
}

int main(void) {
    init_fixture_hashes();
    clean_root();
    mkdir_p(ROOT);
    char p[512];

    // 1. Interrupted install: version JSON + client.jar exist, no marker, and
    // libraries/assets were never completed -> must not count as installed and
    // must not get a marker.
    const char *interrupted = "1.16.5";
    create_interrupted_layout(interrupted);
    assert(mc_install_marker_check(ROOT, interrupted) == MC_INSTALL_MARKER_MISSING);
    assert(!mc_install_version_installed(ROOT, interrupted));
    marker_path_for(interrupted, p, sizeof(p));
    assert(!file_exists(p));
    assert(mc_install_marker_check(ROOT, interrupted) == MC_INSTALL_MARKER_MISSING);

    // Partial layout with one library/asset missing must also fail migration.
    const char *partial = "26.4.1";
    create_full_layout(partial);
    char rel[256];
    snprintf(rel, sizeof(rel), "assets/objects/%.2s/%s", HEX2, HEX2);
    path_for(p, sizeof(p), rel);
    unlink(p);
    assert(!mc_install_version_installed(ROOT, partial));
    marker_path_for(partial, p, sizeof(p));
    assert(!file_exists(p));

    // Wrong file size in legacy layout must fail migration too.
    const char *mismatch = "size-mismatch";
    create_full_layout(mismatch);
    path_for(p, sizeof(p), "libraries/com/example/lib.jar");
    write_sized(p, 2, 'L');
    assert(!mc_install_required_files_ok(ROOT, mismatch));
    assert(!mc_install_version_installed(ROOT, mismatch));
    marker_path_for(mismatch, p, sizeof(p));
    assert(!file_exists(p));

    // Same-size wrong SHA-1 must fail for each managed file kind, and no
    // marker may be written.
    struct {
        const char *id;
        const char *path;
    } corrupt_cases[] = {
        { "sha-lib", "libraries/com/example/lib.jar" },
        { "sha-asset", "asset2" },
        { "sha-client", "versions/sha-client/client.jar" },
        { "sha-index", "assets/indexes/test-index.json" },
        { "sha-log", "assets/log_configs/client-test.xml" },
    };
    for (size_t i = 0; i < sizeof(corrupt_cases) / sizeof(corrupt_cases[0]); i++) {
        const char *id = corrupt_cases[i].id;
        create_full_layout(id);
        char bp[512];
        char relp[256];
        if (strcmp(id, "sha-asset") == 0)
            snprintf(relp, sizeof(relp), "assets/objects/%.2s/%s", HEX2, HEX2);
        else if (strcmp(id, "sha-client") == 0)
            snprintf(relp, sizeof(relp), "versions/%s/client.jar", id);
        else
            snprintf(relp, sizeof(relp), "%s", corrupt_cases[i].path);
        path_for(bp, sizeof(bp), relp);
        corrupt_file_same_size(bp);
        assert(!mc_install_required_files_ok(ROOT, id));
        assert(!mc_install_version_installed(ROOT, id));
        marker_path_for(id, p, sizeof(p));
        assert(!file_exists(p));
    }

    // 2. Legacy-layout migration: complete pre-marker install gets verified by
    // SHA-1 + size and atomically marked rather than re-downloading.
    const char *legacy = "legacy-1.16";
    create_full_layout(legacy);
    assert(mc_install_required_files_ok(ROOT, legacy));
    assert(mc_install_marker_check(ROOT, legacy) == MC_INSTALL_MARKER_MISSING);
    assert(mc_install_version_installed(ROOT, legacy));
    assert(mc_install_marker_check(ROOT, legacy) == MC_INSTALL_MARKER_VALID);
    marker_path_for(legacy, p, sizeof(p));
    assert(file_exists(p));
    char expected[256], got[256];
    int elen = snprintf(expected, sizeof(expected), "TESSEL_INSTALL_V1\n%s\n", legacy);
    FILE *mf = fopen(p, "rb");
    assert(mf != NULL);
    size_t n = fread(got, 1, sizeof(got), mf);
    assert(fclose(mf) == 0);
    assert((int)n == elen && memcmp(got, expected, (size_t)elen) == 0);
    // Second check uses the valid marker directly.
    assert(mc_install_version_installed(ROOT, legacy));

    // 3. Corrupt markers are never trusted and are not silently repaired.
    const char *corrupt = "corrupt-marker";
    create_full_layout(corrupt);
    marker_path_for(corrupt, p, sizeof(p));
    write_str(p, "garbage\n");
    assert(mc_install_marker_check(ROOT, corrupt) == MC_INSTALL_MARKER_CORRUPT);
    assert(!mc_install_version_installed(ROOT, corrupt));
    FILE *cf = fopen(p, "rb");
    assert(cf != NULL);
    char cbuf[32] = {0};
    size_t cn = fread(cbuf, 1, sizeof(cbuf) - 1, cf);
    assert(fclose(cf) == 0);
    assert(cn == strlen("garbage\n") && strcmp(cbuf, "garbage\n") == 0);

    // A truncated marker (valid prefix, missing id/newline) is also corrupt.
    write_str(p, "TESSEL_INSTALL_V1\n");
    assert(mc_install_marker_check(ROOT, corrupt) == MC_INSTALL_MARKER_CORRUPT);
    assert(!mc_install_version_installed(ROOT, corrupt));
    // A marker for a different version id is corrupt for this version.
    char other[256];
    int on = snprintf(other, sizeof(other), "TESSEL_INSTALL_V1\n%s\n", "other-version");
    assert(on > 0);
    write_bytes(p, other, (size_t)on);
    assert(mc_install_marker_check(ROOT, corrupt) == MC_INSTALL_MARKER_CORRUPT);
    assert(!mc_install_version_installed(ROOT, corrupt));

    // Explicit removal allows a complete legacy layout to migrate again.
    mc_install_marker_remove(ROOT, corrupt);
    assert(mc_install_marker_check(ROOT, corrupt) == MC_INSTALL_MARKER_MISSING);
    assert(mc_install_version_installed(ROOT, corrupt));
    assert(mc_install_marker_check(ROOT, corrupt) == MC_INSTALL_MARKER_VALID);

    // 4. Negative legacy-migration results are cached per session, keyed by
    // data root + version id. Restoring the missing file does not re-run the
    // scan in the same root, while the same id in another root still migrates.
    const char *cached = "cache-partial";
    create_full_layout(cached);
    snprintf(rel, sizeof(rel), "assets/objects/%.2s/%s", HEX2, HEX2);
    path_for(p, sizeof(p), rel);
    unlink(p);
    assert(!mc_install_version_installed(ROOT, cached));
    write_sized(p, 7, 'B');
    assert(!mc_install_version_installed(ROOT, cached));
    marker_path_for(cached, p, sizeof(p));
    assert(!file_exists(p));

    const char *main_root = ROOT;
    const char *other_root = "/tmp/tessel_install_marker_test_other";
    clean_path(other_root);
    ROOT = other_root;
    mkdir_p(ROOT);
    create_full_layout(cached);
    assert(mc_install_version_installed(ROOT, cached));
    assert(mc_install_marker_check(ROOT, cached) == MC_INSTALL_MARKER_VALID);
    clean_path(other_root);
    ROOT = main_root;

    // Explicit removal clears the cached failure so a later migration can run.
    mc_install_marker_remove(ROOT, cached);
    assert(mc_install_version_installed(ROOT, cached));
    assert(mc_install_marker_check(ROOT, cached) == MC_INSTALL_MARKER_VALID);

    // 5. Odd but valid version id round-trips through the marker format/path.
    const char *odd_id = "1.20.1 Pre-Release+1";
    char expected2[256];
    create_full_layout(odd_id);
    assert(mc_install_required_files_ok(ROOT, odd_id));
    assert(mc_install_marker_check(ROOT, odd_id) == MC_INSTALL_MARKER_MISSING);
    assert(mc_install_version_installed(ROOT, odd_id));
    assert(mc_install_marker_check(ROOT, odd_id) == MC_INSTALL_MARKER_VALID);
    marker_path_for(odd_id, p, sizeof(p));
    assert(file_exists(p));
    int oelen = snprintf(expected2, sizeof(expected2), "TESSEL_INSTALL_V1\n%s\n", odd_id);
    FILE *of = fopen(p, "rb");
    assert(of != NULL);
    char ogot[256];
    size_t odd_n = fread(ogot, 1, sizeof(ogot), of);
    assert(fclose(of) == 0);
    assert(oelen > 0 && (int)odd_n == oelen && memcmp(ogot, expected2, (size_t)oelen) == 0);

    // Invalid arguments must not create anything.
    assert(!mc_install_version_installed(NULL, legacy));
    assert(!mc_install_version_installed(ROOT, NULL));
    assert(!mc_install_version_installed(ROOT, "../escape"));
    assert(!mc_install_marker_write(ROOT, "../escape"));

    // Marker write uses a unique 0644 temp+rename and leaves no temp file.
    {
        const char *mode_id = "mode-check";
        create_full_layout(mode_id);
        assert(mc_install_marker_write(ROOT, mode_id));
        marker_path_for(mode_id, p, sizeof(p));
        struct stat st;
        assert(stat(p, &st) == 0 && (st.st_mode & 0777) == 0644);
    }

    // 6. Final verify-before-marker helper: corrupt SHA-1 blocks marker write;
    // fixing the file allows it.
    {
        const char *final_id = "final-verify";
        create_full_layout(final_id);
        char lp[512];
        path_for(lp, sizeof(lp), "libraries/com/example/lib.jar");
        corrupt_file_same_size(lp);
        assert(!mc_install_verify_and_mark(ROOT, final_id));
        marker_path_for(final_id, p, sizeof(p));
        assert(!file_exists(p));
        write_repeated(lp, g_lib_len, g_lib_fill);
        assert(mc_install_verify_and_mark(ROOT, final_id));
        assert(mc_install_marker_check(ROOT, final_id) == MC_INSTALL_MARKER_VALID);
    }

    // 7. Background verification fast path + invalidation on corruption.
    {
        const char *bg_ok = "bg-pass";
        create_full_layout(bg_ok);
        assert(mc_install_version_installed(ROOT, bg_ok));
        assert(mc_install_verify_start(ROOT, bg_ok) == 0);
        wait_verify_done();
        InstallVerifyStatus vs;
        mc_install_verify_snapshot(&vs);
        assert(vs.phase == INSTALL_VERIFY_PASSED);
        assert(mc_install_marker_check(ROOT, bg_ok) == MC_INSTALL_MARKER_VALID);

        const char *bg_bad = "bg-corrupt";
        create_full_layout(bg_bad);
        assert(mc_install_version_installed(ROOT, bg_bad));
        char lp[512];
        path_for(lp, sizeof(lp), "libraries/com/example/lib.jar");
        corrupt_file_same_size(lp);
        assert(mc_install_verify_start(ROOT, bg_bad) == 0);
        wait_verify_done();
        mc_install_verify_snapshot(&vs);
        assert(vs.phase == INSTALL_VERIFY_FAILED);
        assert(strstr(vs.message, "sha1 mismatch") != NULL);
        assert(strstr(vs.message, "com/example/lib.jar") != NULL);
        assert(mc_install_marker_check(ROOT, bg_bad) == MC_INSTALL_MARKER_MISSING);
        marker_path_for(bg_bad, p, sizeof(p));
        assert(!file_exists(p));
        // Next Play check fails verification and caches the failed migration;
        // explicit repair/marker removal clears the cache and re-verifies.
        assert(!mc_install_version_installed(ROOT, bg_bad));
        write_repeated(lp, g_lib_len, g_lib_fill);
        mc_install_marker_remove(ROOT, bg_bad);
        assert(mc_install_version_installed(ROOT, bg_bad));
        assert(mc_install_marker_check(ROOT, bg_bad) == MC_INSTALL_MARKER_VALID);
    }

    // 8. Background legacy migration (missing marker): SHA-1 pass writes the
    // marker only after the full pass; a corrupt file never gets a marker.
    {
        const char *bg_legacy_ok = "bg-legacy-pass";
        create_full_layout(bg_legacy_ok);
        assert(mc_install_verify_start(ROOT, bg_legacy_ok) == 0);
        wait_verify_done();
        InstallVerifyStatus vs;
        mc_install_verify_snapshot(&vs);
        assert(vs.phase == INSTALL_VERIFY_PASSED);
        assert(mc_install_marker_check(ROOT, bg_legacy_ok) == MC_INSTALL_MARKER_VALID);

        const char *bg_legacy_bad = "bg-legacy-bad";
        create_full_layout(bg_legacy_bad);
        char ap[512];
        snprintf(rel, sizeof(rel), "assets/objects/%.2s/%s", HEX2, HEX2);
        path_for(ap, sizeof(ap), rel);
        corrupt_file_same_size(ap);
        assert(mc_install_verify_start(ROOT, bg_legacy_bad) == 0);
        wait_verify_done();
        mc_install_verify_snapshot(&vs);
        assert(vs.phase == INSTALL_VERIFY_FAILED);
        assert(mc_install_marker_check(ROOT, bg_legacy_bad) == MC_INSTALL_MARKER_MISSING);
        marker_path_for(bg_legacy_bad, p, sizeof(p));
        assert(!file_exists(p));
    }

    // 9. Cancellation and marker-epoch safety with a large library file.
    {
        set_lib_fixture(32u * 1024u * 1024u, 0);
        const char *cancel_id = "bg-cancel";
        create_full_layout(cancel_id);
        assert(mc_install_marker_write(ROOT, cancel_id));
        assert(mc_install_verify_start(ROOT, cancel_id) == 0);
        assert(mc_install_verify_start(ROOT, cancel_id) == -1); // already active
        assert(mc_install_verify_running_for(cancel_id));
        assert(!mc_install_verify_running_for("some-other-version"));
        InstallVerifyStatus vs;
        for (int i = 0; i < 100000; i++) {
            int rc = mc_install_verify_tick();
            if (rc == 2) break;
            mc_install_verify_snapshot(&vs);
            if (vs.done >= 3) break;
            usleep(100);
        }
        mc_install_verify_cancel();
        wait_verify_done();
        mc_install_verify_snapshot(&vs);
        assert(vs.phase == INSTALL_VERIFY_CANCELLED);
        assert(mc_install_marker_check(ROOT, cancel_id) == MC_INSTALL_MARKER_VALID);

        // Epoch safety: corrupt a later asset, let verification progress into
        // the big library, then rewrite the marker (epoch bump). The stale
        // failure must not remove the new marker.
        const char *epoch_id = "bg-epoch";
        create_full_layout(epoch_id);
        char ap[512];
        snprintf(rel, sizeof(rel), "assets/objects/%.2s/%s", HEX2, HEX2);
        path_for(ap, sizeof(ap), rel);
        corrupt_file_same_size(ap);
        assert(mc_install_marker_write(ROOT, epoch_id));
        assert(mc_install_verify_start(ROOT, epoch_id) == 0);
        for (int i = 0; i < 100000; i++) {
            int rc = mc_install_verify_tick();
            if (rc == 2) break;
            mc_install_verify_snapshot(&vs);
            if (vs.done >= 3) break;
            usleep(100);
        }
        assert(mc_install_marker_write(ROOT, epoch_id)); // supersedes verifier
        wait_verify_done();
        mc_install_verify_snapshot(&vs);
        assert(vs.phase == INSTALL_VERIFY_CANCELLED);
        assert(mc_install_marker_check(ROOT, epoch_id) == MC_INSTALL_MARKER_VALID);

        // stop() also cancels/joins a running worker cleanly.
        assert(mc_install_verify_start(ROOT, cancel_id) == 0);
        mc_install_verify_stop();
        mc_install_verify_snapshot(&vs);
        assert(vs.phase == INSTALL_VERIFY_CANCELLED);
        assert(mc_install_marker_check(ROOT, cancel_id) == MC_INSTALL_MARKER_VALID);
        // Clear any pending final event from stop().
        while (mc_install_verify_tick() == 1) {}
        (void)mc_install_verify_tick();
        set_lib_fixture(3, 'L');
    }

    // 10. profiles_sync_installed fast path: marker-valid only on UI path; a
    // complete unmarked legacy layout is migrated only by the worker/Play check.
    {
        const char *save_root = ROOT;
        const char *proot = "/tmp/tessel_install_marker_profiles";
        clean_path(proot);
        ROOT = proot;
        mkdir_p(ROOT);
        const char *sync_id = "legacy-sync";
        create_full_layout(sync_id);
        char versions_dir[320];
        snprintf(versions_dir, sizeof(versions_dir), "%s/versions", proot);
        ProfileStore s;
        profiles_defaults(&s);
        assert(!profiles_sync_installed(&s, versions_dir));
        assert(profiles_find_version(&s, sync_id) < 0);
        assert(mc_install_marker_check(proot, sync_id) == MC_INSTALL_MARKER_MISSING);
        assert(mc_install_version_installed(proot, sync_id));
        assert(profiles_sync_installed(&s, versions_dir));
        assert(profiles_find_version(&s, sync_id) >= 0);
        clean_path(proot);
        ROOT = save_root;
    }

    // 11. Virtual asset index (Minecraft 1.6.4 legacy): missing materialized
    // tree blocks verification/migration; materialize copies object contents
    // to assets/virtual/<index>/<key> atomically; tampering a virtual file
    // fails verification; traversal keys/ids are rejected.
    {
        const char *vid = "virt-legacy";
        create_full_layout_ex(vid, true);
        char vidx[1024];
        size_t vidx_len = asset_index_json_ex(vidx, sizeof(vidx), true);
        assert(vidx_len > 0);
        char verr[256] = "";
        assert(!mc_install_required_files_ok(ROOT, vid));
        assert(!mc_install_version_installed(ROOT, vid));
        assert(!mc_install_verify_and_mark(ROOT, vid));
        marker_path_for(vid, p, sizeof(p));
        assert(!file_exists(p));
        // Unsafe materialize inputs are refused without creating anything.
        assert(!mc_install_virtual_assets_materialize(ROOT, "../escape", vidx,
                                                     verr, sizeof(verr)));
        assert(!mc_install_virtual_assets_materialize(ROOT, "test-index",
                                                     "{\"virtual\":true,\"objects\":{\"../evil\":{\"hash\":\"a9993e364706816aba3e25717850c26c9cd0d89d\",\"size\":4}}}",
                                                     verr, sizeof(verr)));
        assert(verr[0] != '\0');
        assert(!mc_install_virtual_assets_materialize(ROOT, "test-index",
                                                     "not json", verr,
                                                     sizeof(verr)));
        // Source object hash mismatch rejects the copy.
        {
            char bad[] = "{\"virtual\":true,\"objects\":{\"asset/one\":{\"hash\":\"b9993e364706816aba3e25717850c26c9cd0d89d\",\"size\":4}}}";
            assert(!mc_install_virtual_assets_materialize(ROOT, "test-index",
                                                         bad, verr,
                                                         sizeof(verr)));
            assert(verr[0] != '\0');
        }
        assert(mc_install_virtual_assets_materialize(ROOT, "test-index", vidx,
                                                     verr, sizeof(verr)));
        assert(verr[0] == '\0');
        assert(mc_install_virtual_assets_verify(ROOT, "test-index", vidx, verr,
                                                sizeof(verr)));
        assert(mc_install_required_files_ok(ROOT, vid));
        // Clear the session-negative migration cache (install_begin removes
        // the marker before repairing/reinstalling) and migrate.
        mc_install_marker_remove(ROOT, vid);
        assert(mc_install_version_installed(ROOT, vid));
        assert(mc_install_marker_check(ROOT, vid) == MC_INSTALL_MARKER_VALID);
        char vp[512];
        path_for(vp, sizeof(vp), "assets/virtual/test-index/asset/one");
        assert(file_exists(vp));
        FILE *vf = fopen(vp, "rb");
        assert(vf != NULL);
        char vbuf[16] = {0};
        assert(fread(vbuf, 1, 4, vf) == 4 && fclose(vf) == 0);
        assert(memcmp(vbuf, "AAAA", 4) == 0);
        path_for(vp, sizeof(vp), "assets/virtual/test-index/asset/two");
        assert(file_exists(vp));
        // Tampered virtual content fails verification and blocks marker write.
        corrupt_file_same_size(vp);
        assert(!mc_install_virtual_assets_verify(ROOT, "test-index", vidx, verr,
                                                 sizeof(verr)));
        assert(strstr(verr, "mismatch") != NULL);
        assert(!mc_install_required_files_ok(ROOT, vid));
        assert(!mc_install_verify_and_mark(ROOT, vid));
        // Re-materializing from the verified object repairs it.
        assert(mc_install_virtual_assets_materialize(ROOT, "test-index", vidx,
                                                     verr, sizeof(verr)));
        assert(mc_install_virtual_assets_verify(ROOT, "test-index", vidx, verr,
                                                sizeof(verr)));
        assert(mc_install_verify_and_mark(ROOT, vid));
        assert(mc_install_marker_check(ROOT, vid) == MC_INSTALL_MARKER_VALID);
        // Path helper rejects traversal/unsafe keys and accepts safe keys.
        char vpath[1024];
        assert(mc_install_virtual_asset_path(ROOT, "test-index", "asset/one",
                                             vpath, sizeof(vpath)));
        assert(strstr(vpath, "/assets/virtual/test-index/asset/one") != NULL);
        const char *badkeys[] = {"../escape", "/abs", "a/../../x", "a//b",
                                 "a\\b", "a:b", "a\tb"};
        for (size_t bi = 0; bi < sizeof(badkeys) / sizeof(badkeys[0]); bi++)
            assert(!mc_install_virtual_asset_path(ROOT, "test-index",
                                                  badkeys[bi], vpath,
                                                  sizeof(vpath)));
        char vdir[512] = "";
        assert(mc_install_virtual_dir(ROOT, "test-index", vdir, sizeof(vdir)));
        assert(strcmp(vdir, "/tmp/tessel_install_marker_test/assets/virtual/test-index") == 0);
        assert(!mc_install_virtual_dir(ROOT, "../bad", vdir, sizeof(vdir)));
        // Background verification failure invalidates a valid marker if the
        // virtual tree is corrupted.
        path_for(vp, sizeof(vp), "assets/virtual/test-index/asset/one");
        corrupt_file_same_size(vp);
        assert(mc_install_verify_start(ROOT, vid) == 0);
        wait_verify_done();
        InstallVerifyStatus vs;
        mc_install_verify_snapshot(&vs);
        assert(vs.phase == INSTALL_VERIFY_FAILED);
        assert(strstr(vs.message, "virtual asset") != NULL);
        assert(mc_install_marker_check(ROOT, vid) == MC_INSTALL_MARKER_MISSING);
        assert(mc_install_virtual_assets_materialize(ROOT, "test-index", vidx,
                                                     verr, sizeof(verr)));
        mc_install_marker_remove(ROOT, vid);
        assert(mc_install_version_installed(ROOT, vid));
    }

    // 11b. Pre-1.6 map_to_resources: space-containing keys materialize into
    // the shared virtual tree and copy into the profile's resources/ tree with
    // 0777/0666 permissions; stale/tampered files are replaced atomically.
    {
        const char *rid = "pre-1.6";
        char ridx[1024];
        snprintf(ridx, sizeof(ridx),
                 "{\"map_to_resources\":true,\"objects\":{"
                 "\"streaming/where are we now.mus\":{\"hash\":\"%s\",\"size\":4}}}",
                 HEX1);
        char verr[256] = "";
        assert(mc_install_virtual_assets_materialize(ROOT, rid, ridx, verr,
                                                     sizeof(verr)));
        assert(mc_install_virtual_assets_verify(ROOT, rid, ridx, verr,
                                                sizeof(verr)));
        char game_dir[512];
        snprintf(game_dir, sizeof(game_dir), "%s/game", ROOT);
        assert(profile_perms_ensure_dir(ROOT, game_dir, NULL, verr,
                                        sizeof(verr)));
        assert(mc_install_profile_resources_prepare(ROOT, game_dir, rid, ridx,
                                                    verr, sizeof(verr)));
        char resource[1024];
        snprintf(resource, sizeof(resource),
                 "%s/resources/streaming/where are we now.mus", game_dir);
        assert(file_exists(resource));
        assert(file_content_equals(resource, "AAAA", 4));
        struct stat rst;
        assert(stat(resource, &rst) == 0 && ((rst.st_mode & 0777) == 0666));
        corrupt_file_same_size(resource);
        assert(mc_install_profile_resources_prepare(ROOT, game_dir, rid, ridx,
                                                    verr, sizeof(verr)));
        assert(file_content_equals(resource, "AAAA", 4));
        char badidx[512];
        snprintf(badidx, sizeof(badidx),
                 "{\"map_to_resources\":true,\"objects\":{"
                 "\"../evil\":{\"hash\":\"%s\",\"size\":4}}}", HEX1);
        assert(!mc_install_profile_resources_prepare(ROOT, game_dir, rid,
                                                     badidx, verr,
                                                     sizeof(verr)));
    }

    // 12. Corrupt partial / download SHA-1 retry path.
    test_http_retry();

    clean_root();
    printf("install_marker_test OK\n");
    return 0;
}
