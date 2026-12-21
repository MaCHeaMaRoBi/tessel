#include "mc_install.h"
#include "async_job.h"
#include "fs_util.h"
#include "http.h"
#include "http_policy.h"
#include "log.h"
#include "sha1.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <mutex>
#include <sys/stat.h>
#include <thread>
#include <time.h>
#include <unistd.h>

#define MC_ROOT "/data/tessel"
#define MAX_LIBS 256
#define MAX_ASSETS 8192

static InstallStatus g_st;          // owned by the install worker while active
static std::mutex g_st_mu;          // protects g_pub_st and g_event_pending
static InstallStatus g_pub_st;      // snapshot published for the UI thread
static bool g_event_pending = false;
static AsyncJob g_install_job;
static McLibrary g_libs[MAX_LIBS];
static int g_nlibs = 0;
static McAssetIndex g_ai;
static McLogConfig g_log;
static bool g_has_log = false;
static McAssetObject g_assets[MAX_ASSETS];
// Verification workspace kept in BSS: a 145 KiB McLibrary array on the main
// thread stack was too large for the console runtime. The UI may check an
// installed layout while the install worker verifies its result, so access is
// serialized with a recursive mutex.
static std::recursive_mutex g_verify_mu;
static McLibrary g_verify_libs[MAX_LIBS];
static McAssetObject g_verify_assets[MAX_ASSETS];
static int g_nassets = 0;
static int g_cur = 0;
static bool g_index_parsed = false;
static bool g_index_done = false;
static bool g_log_done = false;

// Negative legacy-migration results cached per session. Keyed by data root and
// version id so a failed check in one root cannot poison another (the launcher
// is single-threaded and uses a fixed BSS table).
#define MC_NEG_CACHE_MAX 8
struct NegMigrationEntry {
    char root[256];
    char id[64];
};
static NegMigrationEntry g_neg_cache[MC_NEG_CACHE_MAX];
static int g_neg_cache_count = 0;

static int neg_cache_find(const char *data_root, const char *version_id) {
    for (int i = 0; i < g_neg_cache_count; i++) {
        if (strcmp(g_neg_cache[i].root, data_root) == 0 &&
            strcmp(g_neg_cache[i].id, version_id) == 0)
            return i;
    }
    return -1;
}

static void neg_cache_clear(const char *data_root, const char *version_id) {
    int i = neg_cache_find(data_root, version_id);
    if (i < 0) return;
    g_neg_cache[i] = g_neg_cache[g_neg_cache_count - 1];
    g_neg_cache_count--;
}

static void neg_cache_add(const char *data_root, const char *version_id) {
    if (!data_root || !version_id || !version_id[0] ||
        strlen(data_root) >= sizeof(g_neg_cache[0].root) ||
        strlen(version_id) >= sizeof(g_neg_cache[0].id))
        return;
    if (neg_cache_find(data_root, version_id) >= 0) return;
    if (g_neg_cache_count >= MC_NEG_CACHE_MAX) {
        // Drop the oldest entry (table is tiny and linear).
        memmove(&g_neg_cache[0], &g_neg_cache[1],
                (MC_NEG_CACHE_MAX - 1) * sizeof(g_neg_cache[0]));
        g_neg_cache_count = MC_NEG_CACHE_MAX - 1;
    }
    NegMigrationEntry *e = &g_neg_cache[g_neg_cache_count++];
    snprintf(e->root, sizeof(e->root), "%s", data_root);
    snprintf(e->id, sizeof(e->id), "%s", version_id);
}

static bool read_text_file(const char *path, char **out);
static int install_step(void);
static void install_worker(AsyncJob &job, uint64_t gen);

// Do not use struct stat's st_size here: the OpenOrbis headers' struct stat
// layout does not match the PS4 libc stat ABI (st_size reads st_blocks), so
// sizes are measured by seeking the opened file instead.
static bool file_size_bytes(const char *path, long long *out) {
    if (!path || !out) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    bool ok = fseek(f, 0, SEEK_END) == 0;
    long sz = ok ? ftell(f) : -1;
    if (fclose(f) != 0) ok = false;
    if (!ok || sz < 0) return false;
    *out = (long long)sz;
    return true;
}

static void set_msg(const char *msg) {
    snprintf(g_st.message, sizeof(g_st.message), "%s", msg);
}

static void publish_status(void) {
    std::lock_guard<std::mutex> lk(g_st_mu);
    g_pub_st = g_st;
}

static void publish_final_event(void) {
    std::lock_guard<std::mutex> lk(g_st_mu);
    g_pub_st = g_st;
    g_event_pending = true;
}

static void fail(const char *msg) {
    g_st.phase = INST_ERROR;
    set_msg(msg);
    logf("install error: %s", msg);
}

static bool version_dir_path(const char *data_root, const char *version_id,
                             char *dir, size_t dir_sz) {
    if (!data_root || !data_root[0] || !version_id ||
        !mc_id_valid(version_id, 64))
        return false;
    int n = snprintf(dir, dir_sz, "%s/versions/%s", data_root, version_id);
    return n > 0 && (size_t)n < dir_sz;
}

static bool install_marker_path(const char *data_root, const char *version_id,
                                char *path, size_t path_sz) {
    char dir[512];
    if (!version_dir_path(data_root, version_id, dir, sizeof(dir))) return false;
    int n = snprintf(path, path_sz, "%s/%s", dir, MC_INSTALL_MARKER_NAME);
    return n > 0 && (size_t)n < path_sz;
}

static int install_marker_expected(const char *version_id, char *out, size_t out_sz) {
    int n = snprintf(out, out_sz, "TESSEL_INSTALL_V1\n%s\n", version_id);
    return (n > 0 && (size_t)n < out_sz) ? n : -1;
}

McInstallMarkerState mc_install_marker_check(const char *data_root, const char *version_id) {
    char path[640], expected[256];
    if (!install_marker_path(data_root, version_id, path, sizeof(path)))
        return MC_INSTALL_MARKER_CORRUPT;
    struct stat st;
    if (stat(path, &st) != 0) return MC_INSTALL_MARKER_MISSING;
    if (!S_ISREG(st.st_mode)) return MC_INSTALL_MARKER_CORRUPT;
    int elen = install_marker_expected(version_id, expected, sizeof(expected));
    long long actual = 0;
    if (elen < 0 || !file_size_bytes(path, &actual) || actual != elen)
        return MC_INSTALL_MARKER_CORRUPT;
    FILE *f = fopen(path, "rb");
    if (!f) return MC_INSTALL_MARKER_CORRUPT;
    char buf[256];
    size_t n = fread(buf, 1, sizeof(buf), f);
    bool read_err = ferror(f) != 0;
    fclose(f);
    if (read_err || n != (size_t)elen || memcmp(buf, expected, (size_t)elen) != 0)
        return MC_INSTALL_MARKER_CORRUPT;
    return MC_INSTALL_MARKER_VALID;
}

static void fsync_parent_dir(const char *path) {
    char dir[640];
    int n = snprintf(dir, sizeof(dir), "%s", path);
    if (n <= 0 || (size_t)n >= sizeof(dir)) return;
    char *slash = strrchr(dir, '/');
    if (!slash) return;
    *slash = '\0';
    if (!dir[0]) return;
    int flags = O_RDONLY;
#ifdef O_DIRECTORY
    flags |= O_DIRECTORY;
#endif
    int fd = open(dir, flags);
    if (fd < 0) return;
    // Best effort: some filesystems do not support directory fsync.
    (void)fsync(fd);
    close(fd);
}

bool mc_install_marker_write(const char *data_root, const char *version_id) {
    std::lock_guard<std::recursive_mutex> verify_lock(g_verify_mu);
    char path[640], tmp[704], expected[256];
    if (!install_marker_path(data_root, version_id, path, sizeof(path))) return false;
    int elen = install_marker_expected(version_id, expected, sizeof(expected));
    if (elen < 0) return false;
    int fd = tessel_open_atomic_temp(path, tmp, sizeof(tmp), 0644);
    if (fd < 0) return false;
    FILE *f = fdopen(fd, "wb");
    if (!f) {
        close(fd);
        unlink(tmp);
        return false;
    }
    bool ok = fwrite(expected, 1, (size_t)elen, f) == (size_t)elen;
    if (fflush(f) != 0) ok = false;
    if (ok && fsync(fileno(f)) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok || rename(tmp, path) != 0) {
        unlink(tmp);
        return false;
    }
    fsync_parent_dir(path);
    neg_cache_clear(data_root, version_id);
    return true;
}

void mc_install_marker_remove(const char *data_root, const char *version_id) {
    std::lock_guard<std::recursive_mutex> verify_lock(g_verify_mu);
    char path[640], tmp[648];
    if (install_marker_path(data_root, version_id, path, sizeof(path))) {
        unlink(path);
        int tn = snprintf(tmp, sizeof(tmp), "%s.tmp", path);
        if (tn > 0 && (size_t)tn < sizeof(tmp)) unlink(tmp);
        neg_cache_clear(data_root, version_id);
    }
}

static bool verify_regular_file(const char *version_id, const char *what,
                                const char *path, long long expected) {
    struct stat st;
    errno = 0;
    if (stat(path, &st) != 0) {
        logf("verify %s: %s stat failed error=%d (%s): %s", version_id, what,
             errno, strerror(errno), path);
        return false;
    }
    if (!S_ISREG(st.st_mode)) {
        logf("verify %s: %s is not a regular file: %s", version_id, what, path);
        return false;
    }
    errno = 0;
    FILE *f = fopen(path, "rb");
    if (!f) {
        logf("verify %s: %s open failed error=%d (%s): %s", version_id, what,
             errno, strerror(errno), path);
        return false;
    }
    errno = 0;
    bool seek_ok = fseek(f, 0, SEEK_END) == 0;
    long size = seek_ok ? ftell(f) : -1;
    int saved_errno = errno;
    fclose(f);
    if (!seek_ok || size < 0) {
        logf("verify %s: %s size query failed error=%d (%s): %s", version_id, what,
             saved_errno, strerror(saved_errno), path);
        return false;
    }
    if ((long long)size != expected) {
        logf("verify %s: %s size mismatch got=%lld expected=%lld: %s",
             version_id, what, (long long)size, expected, path);
        return false;
    }
    return true;
}

bool mc_install_required_files_ok(const char *data_root, const char *version_id) {
    std::lock_guard<std::recursive_mutex> verify_lock(g_verify_mu);
    char dir[512], json_path[640], jar_path[640];
    if (!version_dir_path(data_root, version_id, dir, sizeof(dir))) {
        logf("verify %s: invalid data root or version id", version_id ? version_id : "(null)");
        return false;
    }
    int jn = snprintf(json_path, sizeof(json_path), "%s/%s.json", dir, version_id);
    int kn = snprintf(jar_path, sizeof(jar_path), "%s/client.jar", dir);
    if (jn <= 0 || (size_t)jn >= sizeof(json_path) ||
        kn <= 0 || (size_t)kn >= sizeof(jar_path)) {
        logf("verify %s: version path too long: %s", version_id, dir);
        return false;
    }
    struct stat st;
    errno = 0;
    if (stat(json_path, &st) != 0) {
        logf("verify %s: version JSON stat failed error=%d (%s): %s",
             version_id, errno, strerror(errno), json_path);
        return false;
    }
    if (!S_ISREG(st.st_mode)) {
        logf("verify %s: version JSON is not a regular file: %s", version_id, json_path);
        return false;
    }
    char *json = NULL;
    if (!read_text_file(json_path, &json)) {
        logf("verify %s: version JSON read failed: %s", version_id, json_path);
        return false;
    }
    McClientFile client;
    bool client_ok = version_client_parse(json, &client);
    int nlibs = 0;
    McAssetIndex ai;
    McLogConfig log;
    bool has_log = false;
    bool plan_ok = version_plan_parse(json, g_verify_libs, MAX_LIBS, &nlibs,
                                      &ai, &log, &has_log);
    free(json);
    if (!client_ok) {
        logf("verify %s: version JSON client parse failed", version_id);
        return false;
    }
    if (!plan_ok) {
        logf("verify %s: version JSON plan parse failed", version_id);
        return false;
    }
    if (!verify_regular_file(version_id, "client.jar", jar_path, client.size))
        return false;

    for (int i = 0; i < nlibs; i++) {
        char path[640];
        int n = snprintf(path, sizeof(path), "%s/libraries/%s",
                         data_root, g_verify_libs[i].path);
        if (n <= 0 || (size_t)n >= sizeof(path)) {
            logf("verify %s: library %d path too long", version_id, i);
            return false;
        }
        if (!verify_regular_file(version_id, "library", path, g_verify_libs[i].size))
            return false;
    }

    char ai_path[640];
    int an = snprintf(ai_path, sizeof(ai_path), "%s/assets/indexes/%s.json",
                      data_root, ai.id);
    if (an <= 0 || (size_t)an >= sizeof(ai_path)) {
        logf("verify %s: asset index path too long", version_id);
        return false;
    }
    if (!verify_regular_file(version_id, "asset index", ai_path, ai.size))
        return false;
    char *idx = NULL;
    if (!read_text_file(ai_path, &idx)) {
        logf("verify %s: asset index read failed: %s", version_id, ai_path);
        return false;
    }
    int nassets = 0;
    bool idx_ok = asset_index_parse(idx, g_verify_assets, MAX_ASSETS, &nassets);
    free(idx);
    if (!idx_ok) {
        logf("verify %s: asset index parse failed: %s", version_id, ai_path);
        return false;
    }
    for (int i = 0; i < nassets; i++) {
        char path[640];
        int n = snprintf(path, sizeof(path), "%s/assets/objects/%.2s/%s",
                         data_root, g_verify_assets[i].hash, g_verify_assets[i].hash);
        if (n <= 0 || (size_t)n >= sizeof(path)) {
            logf("verify %s: asset %d path too long", version_id, i);
            return false;
        }
        if (!verify_regular_file(version_id, "asset", path, g_verify_assets[i].size))
            return false;
    }

    if (has_log) {
        char path[640];
        int n = snprintf(path, sizeof(path), "%s/assets/log_configs/%s",
                         data_root, log.id);
        if (n <= 0 || (size_t)n >= sizeof(path)) {
            logf("verify %s: log config path too long", version_id);
            return false;
        }
        if (!verify_regular_file(version_id, "log config", path, log.size))
            return false;
    }
    return true;
}

bool mc_install_version_installed(const char *data_root, const char *version_id) {
    std::lock_guard<std::recursive_mutex> verify_lock(g_verify_mu);
    if (!data_root || !data_root[0] || !version_id || !mc_id_valid(version_id, 64))
        return false;
    McInstallMarkerState state = mc_install_marker_check(data_root, version_id);
    if (state == MC_INSTALL_MARKER_VALID) return true;
    if (state == MC_INSTALL_MARKER_CORRUPT) return false;
    if (neg_cache_find(data_root, version_id) >= 0) return false;
    if (!mc_install_required_files_ok(data_root, version_id)) {
        neg_cache_add(data_root, version_id);
        logf("install: legacy migration verification failed for %s (cached for session)",
             version_id);
        return false;
    }
    if (!mc_install_marker_write(data_root, version_id)) return false;
    logf("install: migrated legacy install marker for %s", version_id);
    return true;
}

static bool file_sha1_ok(const char *path, const char *hex, long long size) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    Sha1 ctx;
    sha1_init(&ctx);
    unsigned char buf[16 * 1024];
    long long total = 0;
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        sha1_update(&ctx, buf, n);
        total += (long long)n;
    }
    bool read_ok = !ferror(f);
    fclose(f);
    if (!read_ok || total != size) return false;
    uint8_t digest[20];
    sha1_final(&ctx, digest);
    return sha1_hex_equal(hex, digest);
}

static void mkdir_parents(const char *file_path) {
    char dir[640];
    int n = snprintf(dir, sizeof(dir), "%s", file_path);
    if (n < 0 || (size_t)n >= sizeof(dir)) return;
    char *slash = strrchr(dir, '/');
    if (!slash) return;
    *slash = '\0';
    for (char *p = dir + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(dir, 0755);
            *p = '/';
        }
    }
    mkdir(dir, 0755);
}

static void sweep_temp_dir(const char *dir, int depth) {
    if (depth > 8) return;
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    time_t now = time(NULL);
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        char path[640];
        int n = snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        if (n <= 0 || (size_t)n >= sizeof(path)) continue;
        struct stat st;
        if (stat(path, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            sweep_temp_dir(path, depth + 1);
        } else if (S_ISREG(st.st_mode) &&
                   http_temp_name_is_sweepable(e->d_name) &&
                   http_temp_is_stale((long long)now, (long long)st.st_mtime,
                                      TESSEL_HTTP_TEMP_MAX_AGE_SEC)) {
            if (unlink(path) == 0) logf("swept stale temp file %s", path);
        }
    }
    closedir(d);
}

static void sweep_install_temps(void) {
    sweep_temp_dir(MC_ROOT "/versions", 0);
    sweep_temp_dir(MC_ROOT "/assets", 0);
    sweep_temp_dir(MC_ROOT "/libraries", 0);
}

// Ensures path exists with the expected size and SHA-1, downloading from url
// into path.part first when needed. Returns false and logs on failure.
static bool ensure_file(const char *path, const char *url, const char *sha1, long long size) {
    if (file_sha1_ok(path, sha1, size)) return true;

    char tmp[560];
    if (!http_part_path(path, tmp, sizeof(tmp))) {
        logf("install path too long: %s", path);
        return false;
    }
    if (!http_url_mojang_allowed(url)) {
        logf("blocked download url");
        unlink(tmp);
        return false;
    }
    if (!http_download_expected_size_ok((unsigned long long)size,
                                        TESSEL_HTTP_MAX_DOWNLOAD_BYTES)) {
        logf("download size out of range: %lld", size);
        unlink(tmp);
        return false;
    }
    mkdir_parents(tmp);

    int st = 0, err = 0;
    size_t bytes = 0;
    int rc = http_get(url, tmp, &st, &bytes, &err);
    if (rc != 0) {
        logf("download failed http=%d err=0x%08x", st, (unsigned)err);
        if (!http_failure_keeps_part(st, err)) unlink(tmp);
        return false;
    }
    if (!http_download_complete_size_ok((unsigned long long)bytes,
                                        (unsigned long long)size,
                                        TESSEL_HTTP_MAX_DOWNLOAD_BYTES)) {
        logf("size mismatch: got %u expected %lld", (unsigned)bytes, size);
        unlink(tmp);
        return false;
    }
    if (!file_sha1_ok(tmp, sha1, size)) {
        logf("sha1 mismatch");
        unlink(tmp);
        return false;
    }
    if (rename(tmp, path) != 0) {
        unlink(tmp);
        logf("rename failed");
        return false;
    }
    return true;
}

static bool read_text_file(const char *path, char **out) {
    *out = NULL;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return false;
    }
    long sz = ftell(f);
    if (sz <= 0 || sz > 4 * 1024 * 1024 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return false;
    }
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        return false;
    }
    size_t n = fread(buf, 1, (size_t)sz, f);
    bool read_ok = !ferror(f);
    fclose(f);
    if (!read_ok || n != (size_t)sz) {
        free(buf);
        return false;
    }
    buf[n] = '\0';
    *out = buf;
    return true;
}

static void update_progress(void) {
    const char *phase = "";
    switch (g_st.phase) {
        case INST_INDEX: phase = "asset index"; break;
        case INST_LOG_CONFIG: phase = "log config"; break;
        case INST_LIBRARIES: phase = "libraries"; break;
        case INST_ASSETS: phase = "assets"; break;
        default: return;
    }
    snprintf(g_st.message, sizeof(g_st.message), "Installing %s: %d/%d (%s)",
             g_st.version_id, g_st.done, g_st.total, phase);
}

int install_begin(const McVersion *v) {
    g_install_job.poll();
    if (install_busy() || g_install_job.active()) {
        logf("install_begin refused: install already in progress");
        return -1;
    }
    memset(&g_st, 0, sizeof(g_st));
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        g_event_pending = false;
    }
    g_nlibs = 0;
    g_nassets = 0;
    g_cur = 0;
    g_index_parsed = false;
    g_index_done = false;
    g_log_done = false;
    memset(&g_ai, 0, sizeof(g_ai));
    memset(&g_log, 0, sizeof(g_log));
    g_has_log = false;
    if (!v) {
        fail("Invalid version.");
        publish_status();
        return -1;
    }
    if (!mc_id_valid(v->id, sizeof(g_st.version_id))) {
        fail("Invalid version id.");
        publish_status();
        return -1;
    }
    snprintf(g_st.version_id, sizeof(g_st.version_id), "%s", v->id);

    char json_path[384];
    int jn = snprintf(json_path, sizeof(json_path), MC_ROOT "/versions/%s/%s.json",
                      v->id, v->id);
    if (jn < 0 || (size_t)jn >= sizeof(json_path)) {
        fail("Version path too long.");
        publish_status();
        return -1;
    }
    char *json = NULL;
    if (!read_text_file(json_path, &json)) {
        fail("Version JSON not found. Download the version first.");
        publish_status();
        return -1;
    }
    bool ok = version_plan_parse(json, g_libs, MAX_LIBS, &g_nlibs, &g_ai, &g_log, &g_has_log);
    free(json);
    if (!ok) {
        fail("Could not parse the version JSON.");
        publish_status();
        return -1;
    }
    // Invalidate any prior completion marker before starting the job; the
    // marker is only written again after every required file is verified.
    mc_install_marker_remove(MC_ROOT, g_st.version_id);
    g_st.total = 1;
    g_st.phase = INST_INDEX;
    update_progress();
    publish_status();
    if (!g_install_job.start([](AsyncJob &job, uint64_t gen) {
            install_worker(job, gen);
        })) {
        fail("Could not start install worker.");
        publish_status();
        return -1;
    }
    logf("install start %s: %d libraries", v->id, g_nlibs);
    return 0;
}

static int install_step(void) {
    if (g_st.phase == INST_INDEX) {
        char dir[384], path[512];
        int dn = snprintf(dir, sizeof(dir), MC_ROOT "/assets/indexes");
        int pn = snprintf(path, sizeof(path), MC_ROOT "/assets/indexes/%s.json", g_ai.id);
        if (dn < 0 || (size_t)dn >= sizeof(dir) ||
            pn < 0 || (size_t)pn >= sizeof(path)) {
            fail("Asset index path too long.");
            return 2;
        }
        mkdir(dir, 0755);
        if (!ensure_file(path, g_ai.url, g_ai.sha1, g_ai.size)) {
            fail("Asset index download failed.");
            return 2;
        }
        char *idx = NULL;
        if (!read_text_file(path, &idx)) {
            fail("Could not read the asset index.");
            return 2;
        }
        bool ok = asset_index_parse(idx, g_assets, MAX_ASSETS, &g_nassets);
        free(idx);
        if (!ok) {
            fail("Unexpected asset index format.");
            return 2;
        }
        g_index_done = true;
        g_st.total = 1 + (g_has_log ? 1 : 0) + g_nlibs + g_nassets;
        g_st.done = 1;
        g_st.phase = g_has_log ? INST_LOG_CONFIG : INST_LIBRARIES;
        g_cur = 0;
        update_progress();
        return 1;
    }

    if (g_st.phase == INST_LOG_CONFIG) {
        char path[512];
        int pn = snprintf(path, sizeof(path), MC_ROOT "/assets/log_configs/%s", g_log.id);
        if (pn < 0 || (size_t)pn >= sizeof(path)) {
            fail("Log config path too long.");
            return 2;
        }
        if (!ensure_file(path, g_log.url, g_log.sha1, g_log.size)) {
            fail("Log config download failed.");
            return 2;
        }
        g_log_done = true;
        g_st.done++;
        g_st.phase = INST_LIBRARIES;
        g_cur = 0;
        update_progress();
        return 1;
    }

    if (g_st.phase == INST_LIBRARIES) {
        if (g_cur >= g_nlibs) {
            g_st.phase = INST_ASSETS;
            g_cur = 0;
            update_progress();
            return 1;
        }
        const McLibrary *lib = &g_libs[g_cur];
        char path[512];
        int n = snprintf(path, sizeof(path), MC_ROOT "/libraries/%s", lib->path);
        if (n < 0 || (size_t)n >= sizeof(path)) {
            fail("Library path too long.");
            return 2;
        }
        if (!ensure_file(path, lib->url, lib->sha1, lib->size)) {
            char msg[200];
            snprintf(msg, sizeof(msg), "Library download failed: %.140s", lib->path);
            fail(msg);
            return 2;
        }
        g_cur++;
        g_st.done++;
        if (g_cur >= g_nlibs) {
            g_st.phase = INST_ASSETS;
            g_cur = 0;
        }
        update_progress();
        return 1;
    }

    if (g_st.phase == INST_ASSETS) {
        if (g_cur >= g_nassets) {
            if (!mc_install_required_files_ok(MC_ROOT, g_st.version_id)) {
                fail("Required files are missing or invalid after install.");
                return 2;
            }
            if (!mc_install_marker_write(MC_ROOT, g_st.version_id)) {
                fail("Could not write install marker.");
                return 2;
            }
            g_st.phase = INST_DONE;
            snprintf(g_st.message, sizeof(g_st.message),
                     "Installed %s (%d libraries, %d assets).",
                     g_st.version_id, g_nlibs, g_nassets);
            logf("install done %s: libs=%d assets=%d", g_st.version_id, g_nlibs, g_nassets);
            return 2;
        }
        const McAssetObject *a = &g_assets[g_cur];
        char path[512];
        int pn = snprintf(path, sizeof(path), MC_ROOT "/assets/objects/%.2s/%s",
                          a->hash, a->hash);
        // Objects live at https://resources.download.minecraft.net/<2>/<hash>.
        char url[160];
        int un = snprintf(url, sizeof(url), "https://resources.download.minecraft.net/%.2s/%s",
                          a->hash, a->hash);
        if (pn < 0 || (size_t)pn >= sizeof(path) ||
            un < 0 || (size_t)un >= sizeof(url)) {
            fail("Asset path too long.");
            return 2;
        }
        if (!ensure_file(path, url, a->hash, a->size)) {
            char msg[200];
            snprintf(msg, sizeof(msg), "Asset download failed: %.40s", a->hash);
            fail(msg);
            return 2;
        }
        g_cur++;
        g_st.done++;
        update_progress();
        return 1;
    }

    return 0;
}

// Worker thread: runs install steps back-to-back without blocking the UI.
// Progress is published through g_pub_st (snapshot) after each file/phase.
static void install_worker(AsyncJob &job, uint64_t gen) {
    // Sweep stale partial files off the UI thread before downloading.
    sweep_install_temps();
    publish_status();

    for (;;) {
        if (job.cancelled() || !job.current(gen)) {
            g_st.phase = INST_IDLE;
            snprintf(g_st.message, sizeof(g_st.message), "Install cancelled.");
            publish_status();
            logf("install cancelled %s", g_st.version_id);
            return;
        }
        int rc = install_step();
        bool cancelled = job.cancelled() || !job.current(gen);
        if (cancelled) {
            g_st.phase = INST_IDLE;
            snprintf(g_st.message, sizeof(g_st.message), "Install cancelled.");
            publish_status();
            logf("install cancelled %s", g_st.version_id);
            return;
        }
        if (rc == 2) {
            publish_final_event();
            return;
        }
        publish_status();
        if (rc == 0) return;
        // Give the UI thread a scheduling opportunity between small files.
        std::this_thread::yield();
    }
}

// Per-frame poll (UI thread). Returns 1 while an install is active, 2 once on
// the transition to done/error, 0 when idle or already reported.
int install_tick(void) {
    g_install_job.poll();
    bool running = g_install_job.running();
    bool final_event = false;
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        if (!running && g_event_pending) {
            g_event_pending = false;
            final_event = true;
        }
    }
    if (final_event) return 2;
    if (running) return 1;
    if (install_busy()) return 1;
    return 0;
}

void install_cancel(void) {
    g_install_job.cancel();
}

void install_stop(void) {
    g_install_job.stop();
}

bool install_busy(void) {
    std::lock_guard<std::mutex> lk(g_st_mu);
    return g_pub_st.phase == INST_INDEX || g_pub_st.phase == INST_LOG_CONFIG ||
           g_pub_st.phase == INST_LIBRARIES || g_pub_st.phase == INST_ASSETS;
}

void install_snapshot(InstallStatus *out) {
    if (!out) return;
    std::lock_guard<std::mutex> lk(g_st_mu);
    *out = g_pub_st;
}

// Legacy pointer accessor for UI-thread callers; the returned pointer is a
// snapshot refreshed on each call and must not be retained across threads.
const InstallStatus *install_status(void) {
    static InstallStatus snapshot;
    install_snapshot(&snapshot);
    return &snapshot;
}
