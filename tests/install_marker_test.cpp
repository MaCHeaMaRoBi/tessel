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

// mc_install.cpp is linked for marker/layout helpers; network paths are not
// exercised here.
int http_get(const char *url, const char *out_path, int *status, size_t *bytes, int *err) {
    (void)url; (void)out_path; (void)status; (void)bytes; (void)err;
    return -1;
}
void logf(const char *fmt, ...) { (void)fmt; }

static const char *ROOT = "/tmp/tessel_install_marker_test";
static const char *HEX1 = "a9993e364706816aba3e25717850c26c9cd0d89d";
static const char *HEX2 = "b9993e364706816aba3e25717850c26c9cd0d89d";

static void clean_root(void) {
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", ROOT);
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

static void write_bytes(const char *path, const char *data, size_t len) {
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

static void write_sized(const char *path, size_t len, char fill) {
    char buf[128];
    assert(len <= sizeof(buf));
    memset(buf, fill, len);
    write_bytes(path, buf, len);
}

static void write_str(const char *path, const char *s) {
    write_bytes(path, s, strlen(s));
}

static void path_for(char *out, size_t sz, const char *suffix) {
    int n = snprintf(out, sz, "%s/%s", ROOT, suffix);
    assert(n > 0 && (size_t)n < sz);
}

static size_t asset_index_json(char *out, size_t sz) {
    int n = snprintf(out, sz,
        "{\"objects\":{"
        "\"asset/one\":{\"size\":4,\"hash\":\"%s\"},"
        "\"asset/two\":{\"size\":7,\"hash\":\"%s\"}"
        "}}", HEX1, HEX2);
    assert(n > 0 && (size_t)n < sz);
    return (size_t)n;
}

static size_t version_json(const char *id, char *out, size_t sz, size_t ai_size) {
    int n = snprintf(out, sz,
        "{\"id\":\"%s\","
        "\"downloads\":{\"client\":{\"url\":\"https://example.invalid/client.jar\","
        "\"sha1\":\"%s\",\"size\":5}},"
        "\"assetIndex\":{\"id\":\"test-index\",\"url\":\"https://example.invalid/index.json\","
        "\"sha1\":\"%s\",\"size\":%llu},"
        "\"libraries\":[{\"name\":\"example:lib:1\",\"downloads\":{\"artifact\":{"
        "\"path\":\"com/example/lib.jar\",\"url\":\"https://example.invalid/lib.jar\","
        "\"sha1\":\"%s\",\"size\":3}}}],"
        "\"logging\":{\"client\":{\"file\":{\"id\":\"client-test.xml\","
        "\"url\":\"https://example.invalid/client-test.xml\",\"sha1\":\"%s\",\"size\":6}}}}",
        id, HEX1, HEX2, (unsigned long long)ai_size, HEX1, HEX2);
    assert(n > 0 && (size_t)n < sz);
    return (size_t)n;
}

// Creates the full required-file layout with no completion marker.
static void create_full_layout(const char *id) {
    char idx[1024], vjson[2048], p[512], rel[256];
    size_t idx_len = asset_index_json(idx, sizeof(idx));
    size_t vj_len = version_json(id, vjson, sizeof(vjson), idx_len);
    assert(vj_len > 0);

    snprintf(rel, sizeof(rel), "versions/%s/%s.json", id, id); path_for(p, sizeof(p), rel); write_str(p, vjson);
    snprintf(rel, sizeof(rel), "versions/%s/client.jar", id); path_for(p, sizeof(p), rel); write_sized(p, 5, 'J');
    path_for(p, sizeof(p), "libraries/com/example/lib.jar"); write_sized(p, 3, 'L');
    path_for(p, sizeof(p), "assets/indexes/test-index.json"); write_str(p, idx);
    snprintf(rel, sizeof(rel), "assets/objects/%.2s/%s", HEX1, HEX1);
    path_for(p, sizeof(p), rel); write_sized(p, 4, 'A');
    snprintf(rel, sizeof(rel), "assets/objects/%.2s/%s", HEX2, HEX2);
    path_for(p, sizeof(p), rel); write_sized(p, 7, 'B');
    path_for(p, sizeof(p), "assets/log_configs/client-test.xml"); write_sized(p, 6, 'C');
}

// Creates only the version JSON + client.jar (as client_download leaves after
// an interrupted install before libraries/assets are complete).
static void create_interrupted_layout(const char *id) {
    char idx[1024], vjson[2048], p[512], rel[256];
    size_t idx_len = asset_index_json(idx, sizeof(idx));
    size_t vj_len = version_json(id, vjson, sizeof(vjson), idx_len);
    assert(vj_len > 0);
    snprintf(rel, sizeof(rel), "versions/%s/%s.json", id, id); path_for(p, sizeof(p), rel); write_str(p, vjson);
    snprintf(rel, sizeof(rel), "versions/%s/client.jar", id); path_for(p, sizeof(p), rel); write_sized(p, 5, 'J');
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

int main(void) {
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
    snprintf(rel, sizeof(rel), "assets/objects/b9/%s", HEX2);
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

    // 2. Legacy-layout migration: complete pre-marker install gets verified by
    // size checks and atomically marked rather than re-downloading.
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
    snprintf(rel, sizeof(rel), "assets/objects/b9/%s", HEX2);
    path_for(p, sizeof(p), rel);
    unlink(p);
    assert(!mc_install_version_installed(ROOT, cached));
    write_sized(p, 7, 'B');
    assert(!mc_install_version_installed(ROOT, cached));
    marker_path_for(cached, p, sizeof(p));
    assert(!file_exists(p));

    const char *main_root = ROOT;
    const char *other_root = "/tmp/tessel_install_marker_test_other";
    char other_cmd[128];
    snprintf(other_cmd, sizeof(other_cmd), "rm -rf %s", other_root);
    assert(system(other_cmd) == 0);
    ROOT = other_root;
    mkdir_p(ROOT);
    create_full_layout(cached);
    assert(mc_install_version_installed(ROOT, cached));
    assert(mc_install_marker_check(ROOT, cached) == MC_INSTALL_MARKER_VALID);
    assert(system(other_cmd) == 0);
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

    clean_root();
    printf("install_marker_test OK\n");
    return 0;
}
