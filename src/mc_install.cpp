#include "mc_install.h"
#include "async_job.h"
#include "fs_util.h"
#include "http.h"
#include "http_policy.h"
#include "log.h"
#include "profile_perms.h"
#include "sha1.h"

#include <atomic>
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
#include <vector>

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
static bool g_ai_virtual = false;
static std::vector<McVirtualAsset> g_virtual_assets;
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

// Background full-verification job state (single worker, UI snapshots).
static AsyncJob g_verify_job;
static InstallVerifyStatus g_pub_vst;
static std::mutex g_vst_mu;
static bool g_verify_event_pending = false;
static char g_vroot[512];
static char g_vid[64];
// Bumped on every marker write/remove so a stale background verifier cannot
// remove a marker written or replaced after it began.
static std::atomic<uint64_t> g_marker_epoch{0};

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
static std::mutex g_cache_mu;

static int neg_cache_find_locked(const char *data_root, const char *version_id) {
    for (int i = 0; i < g_neg_cache_count; i++) {
        if (strcmp(g_neg_cache[i].root, data_root) == 0 &&
            strcmp(g_neg_cache[i].id, version_id) == 0)
            return i;
    }
    return -1;
}

static int neg_cache_find(const char *data_root, const char *version_id) {
    if (!data_root || !version_id) return -1;
    std::lock_guard<std::mutex> lk(g_cache_mu);
    return neg_cache_find_locked(data_root, version_id);
}

static void neg_cache_clear(const char *data_root, const char *version_id) {
    if (!data_root || !version_id) return;
    std::lock_guard<std::mutex> lk(g_cache_mu);
    int i = neg_cache_find_locked(data_root, version_id);
    if (i < 0) return;
    g_neg_cache[i] = g_neg_cache[g_neg_cache_count - 1];
    g_neg_cache_count--;
}

static void neg_cache_add(const char *data_root, const char *version_id) {
    if (!data_root || !version_id || !version_id[0] ||
        strlen(data_root) >= sizeof(g_neg_cache[0].root) ||
        strlen(version_id) >= sizeof(g_neg_cache[0].id))
        return;
    std::lock_guard<std::mutex> lk(g_cache_mu);
    if (neg_cache_find_locked(data_root, version_id) >= 0) return;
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
static int install_step(AsyncJob &job, uint64_t gen);
static void install_worker(AsyncJob &job, uint64_t gen);
static void verify_worker(AsyncJob &job, uint64_t gen);
static bool virtual_copy_asset(const char *data_root, const char *index_id,
                               const McVirtualAsset *a, char *err,
                               size_t err_sz);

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
    unsigned short mode = tessel_stat_mode_bits(&st);
    if (!S_ISREG((mode_t)mode)) return MC_INSTALL_MARKER_CORRUPT;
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
    g_marker_epoch.fetch_add(1, std::memory_order_acq_rel);
    fsync_parent_dir(path);
    neg_cache_clear(data_root, version_id);
    return true;
}

void mc_install_marker_remove(const char *data_root, const char *version_id) {
    char path[640], tmp[648];
    if (install_marker_path(data_root, version_id, path, sizeof(path))) {
        unlink(path);
        int tn = snprintf(tmp, sizeof(tmp), "%s.tmp", path);
        if (tn > 0 && (size_t)tn < sizeof(tmp)) unlink(tmp);
        g_marker_epoch.fetch_add(1, std::memory_order_acq_rel);
        neg_cache_clear(data_root, version_id);
    }
}

struct VerifyHook {
    bool (*cancelled)(void *ctx);
    void (*progress)(void *ctx, int done, int total, const char *what);
    void *ctx;
};

static bool verify_hook_cancelled(const VerifyHook *hook) {
    return hook && hook->cancelled && hook->cancelled(hook->ctx);
}

static void verify_hook_progress(const VerifyHook *hook, int done, int total,
                                 const char *what) {
    if (hook && hook->progress) hook->progress(hook->ctx, done, total, what);
}

static void verify_set_err(char *err, size_t err_sz, const char *what,
                           const char *reason) {
    if (!err || err_sz == 0) return;
    if (what && what[0]) snprintf(err, err_sz, "%s: %s", what, reason);
    else snprintf(err, err_sz, "%s", reason);
}

static bool verify_file_sha1_size(const char *version_id, const char *what,
                                  const char *path, const char *expected_sha1,
                                  long long expected_size, const VerifyHook *hook,
                                  char *err, size_t err_sz, bool *cancelled) {
    const char *vid = (version_id && version_id[0]) ? version_id : "?";
    if (cancelled) *cancelled = false;
    if (verify_hook_cancelled(hook)) {
        if (cancelled) *cancelled = true;
        return false;
    }
    if (!tessel_is_regular(path)) {
        logf("verify %s: %s missing or not a regular file: %s", vid, what, path);
        verify_set_err(err, err_sz, what, "missing or not a regular file");
        return false;
    }
    errno = 0;
    FILE *f = fopen(path, "rb");
    if (!f) {
        char reason[128];
        snprintf(reason, sizeof(reason), "open failed error=%d (%s)", errno,
                 strerror(errno));
        logf("verify %s: %s %s: %s", vid, what, reason, path);
        verify_set_err(err, err_sz, what, reason);
        return false;
    }
    Sha1 ctx;
    sha1_init(&ctx);
    unsigned char buf[16 * 1024];
    long long total = 0;
    bool read_err = false;
    bool was_cancelled = false;
    for (;;) {
        if (verify_hook_cancelled(hook)) {
            was_cancelled = true;
            break;
        }
        size_t n = fread(buf, 1, sizeof(buf), f);
        if (n == 0) {
            if (ferror(f)) read_err = true;
            break;
        }
        sha1_update(&ctx, buf, n);
        total += (long long)n;
    }
    fclose(f);
    if (was_cancelled) {
        logf("verify %s: cancelled while checking %s: %s", vid, what, path);
        if (cancelled) *cancelled = true;
        return false;
    }
    if (read_err) {
        logf("verify %s: %s read error: %s", vid, what, path);
        verify_set_err(err, err_sz, what, "read error");
        return false;
    }
    if (total != expected_size) {
        char reason[128];
        snprintf(reason, sizeof(reason), "size mismatch got=%lld expected=%lld",
                 total, expected_size);
        logf("verify %s: %s %s: %s", vid, what, reason, path);
        verify_set_err(err, err_sz, what, reason);
        return false;
    }
    uint8_t digest[20];
    sha1_final(&ctx, digest);
    if (!sha1_hex_equal(expected_sha1, digest)) {
        logf("verify %s: %s sha1 mismatch: %s", vid, what, path);
        verify_set_err(err, err_sz, what, "sha1 mismatch");
        return false;
    }
    return true;
}

// Caller must hold g_verify_mu (uses the shared BSS verification workspace).
static bool verify_required_files_locked(const char *data_root, const char *version_id,
                                         const VerifyHook *hook, char *err,
                                         size_t err_sz, bool *cancelled) {
    const char *vid = (version_id && version_id[0]) ? version_id : "?";
    if (err && err_sz) err[0] = '\0';
    if (cancelled) *cancelled = false;
    if (verify_hook_cancelled(hook)) {
        if (cancelled) *cancelled = true;
        return false;
    }
    char dir[512], json_path[640], jar_path[640];
    if (!version_dir_path(data_root, version_id, dir, sizeof(dir))) {
        logf("verify %s: invalid data root or version id", vid);
        verify_set_err(err, err_sz, "version", "invalid data root or version id");
        return false;
    }
    int jn = snprintf(json_path, sizeof(json_path), "%s/%s.json", dir, version_id);
    int kn = snprintf(jar_path, sizeof(jar_path), "%s/client.jar", dir);
    if (jn <= 0 || (size_t)jn >= sizeof(json_path) ||
        kn <= 0 || (size_t)kn >= sizeof(jar_path)) {
        logf("verify %s: version path too long: %s", vid, dir);
        verify_set_err(err, err_sz, "version", "path too long");
        return false;
    }
    if (!tessel_is_regular(json_path)) {
        logf("verify %s: version JSON missing or not regular: %s", vid, json_path);
        verify_set_err(err, err_sz, "version JSON", "missing or not a regular file");
        return false;
    }
    char *json = NULL;
    if (!read_text_file(json_path, &json)) {
        logf("verify %s: version JSON read failed: %s", vid, json_path);
        verify_set_err(err, err_sz, "version JSON", "read failed");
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
        logf("verify %s: version JSON client parse failed: %s", vid, json_path);
        verify_set_err(err, err_sz, "version JSON client", "parse failed");
        return false;
    }
    if (!plan_ok) {
        logf("verify %s: version JSON plan parse failed: %s", vid, json_path);
        verify_set_err(err, err_sz, "version JSON plan", "parse failed");
        return false;
    }

    char ai_path[640];
    int an = snprintf(ai_path, sizeof(ai_path), "%s/assets/indexes/%s.json",
                      data_root, ai.id);
    if (an <= 0 || (size_t)an >= sizeof(ai_path)) {
        logf("verify %s: asset index path too long", vid);
        verify_set_err(err, err_sz, "asset index", "path too long");
        return false;
    }
    char what[320];
    snprintf(what, sizeof(what), "asset index %s.json", ai.id);
    if (!verify_file_sha1_size(version_id, what, ai_path, ai.sha1, ai.size, hook,
                               err, err_sz, cancelled))
        return false;
    char *idx = NULL;
    if (!read_text_file(ai_path, &idx)) {
        logf("verify %s: asset index read failed: %s", vid, ai_path);
        verify_set_err(err, err_sz, what, "asset index read failed");
        return false;
    }
    int nassets = 0;
    bool idx_ok = asset_index_parse(idx, g_verify_assets, MAX_ASSETS, &nassets);
    bool virtual_assets = false;
    std::vector<McVirtualAsset> virtual_entries;
    if (idx_ok && !version_asset_index_virtual(idx, &virtual_assets))
        idx_ok = false;
    if (idx_ok && virtual_assets) {
        virtual_entries.resize((size_t)MAX_ASSETS);
        int nvirt = 0;
        if (!asset_index_virtual_entries_parse(idx, virtual_entries.data(),
                                               MAX_ASSETS, &nvirt,
                                               &virtual_assets)) {
            idx_ok = false;
        } else {
            virtual_entries.resize((size_t)nvirt);
        }
    }
    free(idx);
    if (!idx_ok) {
        logf("verify %s: asset index parse failed: %s", vid, ai_path);
        verify_set_err(err, err_sz, what, "asset index parse failed");
        return false;
    }

    int nvirt = (int)virtual_entries.size();
    int total = 1 + 1 + (has_log ? 1 : 0) + nlibs + nassets + nvirt;
    int done = 1;
    verify_hook_progress(hook, done, total, "asset index");
    if (verify_hook_cancelled(hook)) {
        if (cancelled) *cancelled = true;
        return false;
    }
    if (!verify_file_sha1_size(version_id, "client.jar", jar_path, client.sha1,
                               client.size, hook, err, err_sz, cancelled))
        return false;
    done++;
    verify_hook_progress(hook, done, total, "client.jar");
    if (verify_hook_cancelled(hook)) {
        if (cancelled) *cancelled = true;
        return false;
    }

    if (has_log) {
        char path[640];
        int n = snprintf(path, sizeof(path), "%s/assets/log_configs/%s",
                         data_root, log.id);
        if (n <= 0 || (size_t)n >= sizeof(path)) {
            logf("verify %s: log config path too long", vid);
            verify_set_err(err, err_sz, "log config", "path too long");
            return false;
        }
        snprintf(what, sizeof(what), "log config %s", log.id);
        if (!verify_file_sha1_size(version_id, what, path, log.sha1, log.size, hook,
                                   err, err_sz, cancelled))
            return false;
        done++;
        verify_hook_progress(hook, done, total, what);
        if (verify_hook_cancelled(hook)) {
            if (cancelled) *cancelled = true;
            return false;
        }
    }

    for (int i = 0; i < nlibs; i++) {
        char path[640];
        int n = snprintf(path, sizeof(path), "%s/libraries/%s",
                         data_root, g_verify_libs[i].path);
        if (n <= 0 || (size_t)n >= sizeof(path)) {
            logf("verify %s: library %d path too long", vid, i);
            verify_set_err(err, err_sz, "library", "path too long");
            return false;
        }
        snprintf(what, sizeof(what), "library %s", g_verify_libs[i].path);
        if (!verify_file_sha1_size(version_id, what, path, g_verify_libs[i].sha1,
                                   g_verify_libs[i].size, hook, err, err_sz, cancelled))
            return false;
        done++;
        verify_hook_progress(hook, done, total, what);
        if (verify_hook_cancelled(hook)) {
            if (cancelled) *cancelled = true;
            return false;
        }
    }

    for (int i = 0; i < nassets; i++) {
        char path[640];
        int n = snprintf(path, sizeof(path), "%s/assets/objects/%.2s/%s",
                         data_root, g_verify_assets[i].hash, g_verify_assets[i].hash);
        if (n <= 0 || (size_t)n >= sizeof(path)) {
            logf("verify %s: asset %d path too long", vid, i);
            verify_set_err(err, err_sz, "asset", "path too long");
            return false;
        }
        snprintf(what, sizeof(what), "asset %s", g_verify_assets[i].hash);
        if (!verify_file_sha1_size(version_id, what, path, g_verify_assets[i].hash,
                                   g_verify_assets[i].size, hook, err, err_sz, cancelled))
            return false;
        done++;
        verify_hook_progress(hook, done, total, what);
        if (verify_hook_cancelled(hook)) {
            if (cancelled) *cancelled = true;
            return false;
        }
    }

    if (virtual_assets) {
        for (int i = 0; i < nvirt; i++) {
            char path[1024];
            if (!mc_install_virtual_asset_path(data_root, ai.id,
                                               virtual_entries[i].key, path,
                                               sizeof(path))) {
                logf("verify %s: virtual asset path invalid: %s", vid,
                     virtual_entries[i].key);
                verify_set_err(err, err_sz, "virtual asset", "path invalid");
                return false;
            }
            snprintf(what, sizeof(what), "virtual asset %.200s",
                     virtual_entries[i].key);
            if (!verify_file_sha1_size(version_id, what, path,
                                       virtual_entries[i].hash,
                                       virtual_entries[i].size, hook, err,
                                       err_sz, cancelled))
                return false;
            done++;
            verify_hook_progress(hook, done, total, what);
            if (verify_hook_cancelled(hook)) {
                if (cancelled) *cancelled = true;
                return false;
            }
        }
    }
    return true;
}

static bool verify_required_files_hooked(const char *data_root, const char *version_id,
                                         const VerifyHook *hook, char *err,
                                         size_t err_sz, bool *cancelled) {
    if (verify_hook_cancelled(hook)) {
        if (cancelled) *cancelled = true;
        return false;
    }
    std::lock_guard<std::recursive_mutex> verify_lock(g_verify_mu);
    return verify_required_files_locked(data_root, version_id, hook, err, err_sz,
                                        cancelled);
}

bool mc_install_required_files_ok(const char *data_root, const char *version_id) {
    char err[256] = "";
    bool cancelled = false;
    return verify_required_files_hooked(data_root, version_id, NULL, err,
                                        sizeof(err), &cancelled);
}

bool mc_install_verify_and_mark(const char *data_root, const char *version_id) {
    char err[256] = "";
    bool cancelled = false;
    if (!verify_required_files_hooked(data_root, version_id, NULL, err,
                                      sizeof(err), &cancelled))
        return false;
    if (!mc_install_marker_write(data_root, version_id)) {
        logf("install: could not write install marker for %s",
             version_id ? version_id : "?");
        return false;
    }
    return true;
}

bool mc_install_version_installed(const char *data_root, const char *version_id) {
    if (!data_root || !data_root[0] || !version_id || !mc_id_valid(version_id, 64))
        return false;
    // Marker-valid fast path: return immediately without hashing or taking the
    // verification workspace lock (background verification is scheduled by the
    // caller/worker).
    McInstallMarkerState state = mc_install_marker_check(data_root, version_id);
    if (state == MC_INSTALL_MARKER_VALID) return true;
    if (state == MC_INSTALL_MARKER_CORRUPT) return false;

    // Missing marker: serialized legacy-layout migration (expected on a worker).
    std::lock_guard<std::recursive_mutex> verify_lock(g_verify_mu);
    state = mc_install_marker_check(data_root, version_id);
    if (state == MC_INSTALL_MARKER_VALID) return true;
    if (state == MC_INSTALL_MARKER_CORRUPT) return false;
    if (neg_cache_find(data_root, version_id) >= 0) return false;
    char err[256] = "";
    bool cancelled = false;
    if (!verify_required_files_hooked(data_root, version_id, NULL, err,
                                      sizeof(err), &cancelled)) {
        neg_cache_add(data_root, version_id);
        logf("install: legacy migration verification failed for %s: %s (cached for session)",
             version_id, err[0] ? err : "verification failed");
        return false;
    }
    if (!mc_install_marker_write(data_root, version_id)) return false;
    logf("install: migrated legacy install marker for %s", version_id);
    return true;
}

static void publish_verify_status(const InstallVerifyStatus *st) {
    std::lock_guard<std::mutex> lk(g_vst_mu);
    g_pub_vst = *st;
}

static void publish_verify_final(const InstallVerifyStatus *st) {
    std::lock_guard<std::mutex> lk(g_vst_mu);
    g_pub_vst = *st;
    g_verify_event_pending = true;
}

struct BgVerifyCtx {
    AsyncJob *job;
    uint64_t gen;
    InstallVerifyStatus *st;
};

static bool bg_verify_cancelled(void *p) {
    BgVerifyCtx *c = static_cast<BgVerifyCtx *>(p);
    return c->job->cancelled() || !c->job->current(c->gen);
}

static void bg_verify_progress(void *p, int done, int total, const char *what) {
    BgVerifyCtx *c = static_cast<BgVerifyCtx *>(p);
    c->st->done = done;
    c->st->total = total;
    if (what && what[0])
        snprintf(c->st->message, sizeof(c->st->message),
                 "Verifying %s: %d/%d (%s)", c->st->version_id, done, total, what);
    else
        snprintf(c->st->message, sizeof(c->st->message),
                 "Verifying %s: %d/%d", c->st->version_id, done, total);
    publish_verify_status(c->st);
}

// Worker: full SHA-1 verification. A VALID marker is re-verified in the
// background and invalidated only on failure when still current; a MISSING
// marker is legacy-migrated (marker written only after a full pass).
static void verify_worker(AsyncJob &job, uint64_t gen) {
    char root[512], id[64];
    snprintf(root, sizeof(root), "%s", g_vroot);
    snprintf(id, sizeof(id), "%s", g_vid);
    uint64_t start_epoch = g_marker_epoch.load(std::memory_order_acquire);
    McInstallMarkerState mstate = mc_install_marker_check(root, id);

    InstallVerifyStatus st;
    memset(&st, 0, sizeof(st));
    st.phase = INSTALL_VERIFY_RUNNING;
    snprintf(st.version_id, sizeof(st.version_id), "%s", id);
    snprintf(st.message, sizeof(st.message), "Verifying installed files...");
    publish_verify_status(&st);

    if (mstate == MC_INSTALL_MARKER_CORRUPT) {
        logf("verify %s: marker is corrupt; refusing background verification", id);
        st.phase = INSTALL_VERIFY_FAILED;
        snprintf(st.message, sizeof(st.message), "Install marker is corrupt.");
        publish_verify_final(&st);
        return;
    }
    if (mstate == MC_INSTALL_MARKER_MISSING && neg_cache_find(root, id) >= 0) {
        st.phase = INSTALL_VERIFY_FAILED;
        snprintf(st.message, sizeof(st.message),
                 "Legacy verification previously failed (cached).");
        publish_verify_final(&st);
        return;
    }

    BgVerifyCtx ctx;
    ctx.job = &job;
    ctx.gen = gen;
    ctx.st = &st;
    VerifyHook hook;
    hook.cancelled = bg_verify_cancelled;
    hook.progress = bg_verify_progress;
    hook.ctx = &ctx;

    char err[256] = "";
    bool cancelled = false;
    bool ok = verify_required_files_hooked(root, id, &hook, err, sizeof(err),
                                           &cancelled);
    bool current = !cancelled && job.current(gen) && !job.cancelled();
    if (!current || cancelled) {
        st.phase = INSTALL_VERIFY_CANCELLED;
        snprintf(st.message, sizeof(st.message), "Verification cancelled.");
        publish_verify_final(&st);
        return;
    }
    bool install_active = install_busy() || g_install_job.running();
    bool epoch_same = g_marker_epoch.load(std::memory_order_acquire) == start_epoch;

    if (!ok) {
        if (!epoch_same || install_active) {
            logf("verify %s: stale failure ignored (marker epoch changed or install active): %s",
                 id, err[0] ? err : "verification failed");
            st.phase = INSTALL_VERIFY_CANCELLED;
            snprintf(st.message, sizeof(st.message), "Verification superseded.");
            publish_verify_final(&st);
            return;
        }
        if (mstate == MC_INSTALL_MARKER_VALID) {
            if (mc_install_marker_check(root, id) == MC_INSTALL_MARKER_VALID) {
                mc_install_marker_remove(root, id);
                logf("verify %s: background verification failed; marker removed: %s",
                     id, err[0] ? err : "verification failed");
            } else {
                logf("verify %s: marker changed during verification; leaving it unchanged",
                     id);
            }
        } else if (mstate == MC_INSTALL_MARKER_MISSING) {
            neg_cache_add(root, id);
            logf("verify %s: legacy migration verification failed: %s (cached for session)",
                 id, err[0] ? err : "verification failed");
        }
        st.phase = INSTALL_VERIFY_FAILED;
        snprintf(st.message, sizeof(st.message), "Verification failed: %.200s",
                 err[0] ? err : "required file check failed");
        publish_verify_final(&st);
        return;
    }

    if (!epoch_same) {
        logf("verify %s: verification result superseded; leaving marker state unchanged",
             id);
        st.phase = INSTALL_VERIFY_CANCELLED;
        snprintf(st.message, sizeof(st.message), "Verification superseded.");
        publish_verify_final(&st);
        return;
    }
    if (mstate == MC_INSTALL_MARKER_MISSING) {
        if (install_busy() || g_install_job.running()) {
            logf("verify %s: legacy migration superseded by install", id);
            st.phase = INSTALL_VERIFY_CANCELLED;
            snprintf(st.message, sizeof(st.message), "Verification superseded.");
            publish_verify_final(&st);
            return;
        }
        if (mc_install_marker_check(root, id) != MC_INSTALL_MARKER_MISSING) {
            logf("verify %s: marker appeared during legacy verification; leaving it unchanged",
                 id);
            st.phase = INSTALL_VERIFY_CANCELLED;
            snprintf(st.message, sizeof(st.message), "Verification superseded.");
            publish_verify_final(&st);
            return;
        }
        if (!mc_install_marker_write(root, id)) {
            logf("verify %s: could not write migrated install marker", id);
            st.phase = INSTALL_VERIFY_FAILED;
            snprintf(st.message, sizeof(st.message),
                     "Could not write install marker.");
            publish_verify_final(&st);
            return;
        }
        logf("verify %s: legacy migration verified by SHA-1; marker written", id);
    } else {
        logf("verify %s: background SHA-1 verification passed (%d files)", id,
             st.done);
    }
    st.phase = INSTALL_VERIFY_PASSED;
    if (st.total > 0) st.done = st.total;
    snprintf(st.message, sizeof(st.message), "Verification passed.");
    publish_verify_final(&st);
}

int mc_install_verify_start(const char *data_root, const char *version_id) {
    if (!data_root || !data_root[0] || !version_id || !mc_id_valid(version_id, 64))
        return -1;
    g_verify_job.poll();
    if (g_verify_job.active() || g_verify_job.running()) return -1;
    if (install_busy() || g_install_job.running() || g_install_job.active())
        return -1;
    int rn = snprintf(g_vroot, sizeof(g_vroot), "%s", data_root);
    if (rn <= 0 || (size_t)rn >= sizeof(g_vroot)) return -1;
    snprintf(g_vid, sizeof(g_vid), "%s", version_id);

    InstallVerifyStatus st;
    memset(&st, 0, sizeof(st));
    st.phase = INSTALL_VERIFY_RUNNING;
    snprintf(st.version_id, sizeof(st.version_id), "%s", version_id);
    snprintf(st.message, sizeof(st.message), "Verifying installed files...");
    {
        std::lock_guard<std::mutex> lk(g_vst_mu);
        g_pub_vst = st;
        g_verify_event_pending = false;
    }
    if (!g_verify_job.start([](AsyncJob &job, uint64_t gen) {
            verify_worker(job, gen);
        })) {
        st.phase = INSTALL_VERIFY_FAILED;
        snprintf(st.message, sizeof(st.message), "Could not start verify worker.");
        publish_verify_final(&st);
        logf("verify %s: could not start background worker", version_id);
        return -1;
    }
    return 0;
}

int mc_install_verify_tick(void) {
    g_verify_job.poll();
    bool running = g_verify_job.running();
    bool active = g_verify_job.active();
    bool final_event = false;
    {
        std::lock_guard<std::mutex> lk(g_vst_mu);
        if (!running && g_verify_event_pending) {
            g_verify_event_pending = false;
            final_event = true;
        }
    }
    if (final_event) return 2;
    if (running || active) return 1;
    return 0;
}

void mc_install_verify_snapshot(InstallVerifyStatus *out) {
    if (!out) return;
    std::lock_guard<std::mutex> lk(g_vst_mu);
    *out = g_pub_vst;
}

void mc_install_verify_cancel(void) {
    g_verify_job.cancel();
}

void mc_install_verify_stop(void) {
    g_verify_job.stop();
}

bool mc_install_verify_running(void) {
    return g_verify_job.running() || g_verify_job.active();
}

bool mc_install_verify_running_for(const char *version_id) {
    if (!version_id || !version_id[0]) return false;
    if (!mc_install_verify_running()) return false;
    std::lock_guard<std::mutex> lk(g_vst_mu);
    return g_pub_vst.phase == INSTALL_VERIFY_RUNNING &&
           strcmp(g_pub_vst.version_id, version_id) == 0;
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

bool mc_install_virtual_dir(const char *data_root, const char *index_id,
                            char *out, size_t out_sz) {
    if (out && out_sz) out[0] = '\0';
    if (!data_root || !data_root[0] || !index_id || !out || out_sz == 0 ||
        !mc_id_valid(index_id, 64))
        return false;
    int n = snprintf(out, out_sz, "%s/assets/virtual/%s", data_root, index_id);
    if (n <= 0 || (size_t)n >= out_sz) {
        out[0] = '\0';
        return false;
    }
    return true;
}

bool mc_install_virtual_asset_path(const char *data_root, const char *index_id,
                                   const char *key, char *out, size_t out_sz) {
    if (out && out_sz) out[0] = '\0';
    if (!mc_asset_key_valid(key) || !out || out_sz == 0) return false;
    char dir[700];
    if (!mc_install_virtual_dir(data_root, index_id, dir, sizeof(dir)))
        return false;
    int n = snprintf(out, out_sz, "%s/%s", dir, key);
    if (n <= 0 || (size_t)n >= out_sz) {
        out[0] = '\0';
        return false;
    }
    return true;
}

static bool mkdir_one_ok(const char *path) {
    if (mkdir(path, 0755) == 0) return true;
    return errno == EEXIST && tessel_is_dir(path);
}

static bool mkdir_path_ok(const char *path) {
    if (!path || !path[0]) return false;
    char buf[1024];
    int n = snprintf(buf, sizeof(buf), "%s", path);
    if (n <= 0 || (size_t)n >= sizeof(buf)) return false;
    for (char *p = buf + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (!mkdir_one_ok(buf)) return false;
            *p = '/';
        }
    }
    return mkdir_one_ok(buf);
}

static bool mkdir_parents_ok(const char *file_path) {
    if (!file_path || !file_path[0]) return false;
    char dir[1024];
    int n = snprintf(dir, sizeof(dir), "%s", file_path);
    if (n <= 0 || (size_t)n >= sizeof(dir)) return false;
    char *slash = strrchr(dir, '/');
    if (!slash) return false;
    if (slash == dir) return true;
    *slash = '\0';
    return mkdir_path_ok(dir);
}

static bool virtual_copy_asset(const char *data_root, const char *index_id,
                               const McVirtualAsset *a, char *err,
                               size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!data_root || !index_id || !a) return false;
    char src[1024], dst[1024], tmp[1056];
    int sn = snprintf(src, sizeof(src), "%s/assets/objects/%.2s/%s",
                      data_root, a->hash, a->hash);
    if (sn <= 0 || (size_t)sn >= sizeof(src) ||
        !mc_install_virtual_asset_path(data_root, index_id, a->key, dst,
                                       sizeof(dst))) {
        if (err && err_sz) snprintf(err, err_sz, "virtual asset path invalid");
        return false;
    }
    long long src_size = 0;
    if (!tessel_is_regular(src) || !tessel_file_size(src, &src_size) ||
        src_size != a->size || !file_sha1_ok(src, a->hash, a->size)) {
        if (err && err_sz)
            snprintf(err, err_sz, "virtual asset source invalid: %.120s",
                     a->key);
        return false;
    }
    if (!mkdir_parents_ok(dst)) {
        if (err && err_sz)
            snprintf(err, err_sz, "could not create virtual asset folder for %.120s",
                     a->key);
        return false;
    }
    int tfd = tessel_open_atomic_temp(dst, tmp, sizeof(tmp), 0644);
    if (tfd < 0) {
        if (err && err_sz)
            snprintf(err, err_sz, "could not write virtual asset: %.120s",
                     a->key);
        return false;
    }
    FILE *in = fopen(src, "rb");
    FILE *out = fdopen(tfd, "wb");
    if (!in || !out) {
        if (in) fclose(in);
        if (out) fclose(out); else close(tfd);
        unlink(tmp);
        if (err && err_sz)
            snprintf(err, err_sz, "could not copy virtual asset: %.120s",
                     a->key);
        return false;
    }
    bool ok = true;
    long long copied = 0;
    /* This runs on the install worker thread, whose PS4 stack is small;
     * keep the 64 KiB copy buffer on the heap rather than in the frame. */
    const size_t kBufSize = 64 * 1024;
    char *buf = (char *)malloc(kBufSize);
    if (!buf) {
        fclose(in);
        fclose(out);
        unlink(tmp);
        if (err && err_sz) snprintf(err, err_sz, "out of memory copying virtual asset");
        return false;
    }
    size_t nread;
    while ((nread = fread(buf, 1, kBufSize, in)) > 0) {
        if (fwrite(buf, 1, nread, out) != nread) {
            ok = false;
            break;
        }
        copied += (long long)nread;
    }
    free(buf);
    if (ferror(in)) ok = false;
    if (fflush(out) != 0) ok = false;
    if (fclose(out) != 0) ok = false;
    fclose(in);
    if (!ok || copied != a->size || rename(tmp, dst) != 0) {
        unlink(tmp);
        if (err && err_sz)
            snprintf(err, err_sz, "could not finalize virtual asset: %.120s",
                     a->key);
        return false;
    }
    return true;
}

bool mc_install_virtual_assets_materialize(const char *data_root,
                                           const char *index_id,
                                           const char *index_json,
                                           char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!data_root || !data_root[0] || !index_id || !index_json) {
        if (err && err_sz) snprintf(err, err_sz, "virtual asset inputs missing");
        return false;
    }
    std::vector<McVirtualAsset> entries((size_t)MAX_ASSETS);
    int count = 0;
    bool virt = false;
    if (!asset_index_virtual_entries_parse(index_json, entries.data(),
                                           MAX_ASSETS, &count, &virt)) {
        if (err && err_sz) snprintf(err, err_sz, "asset index parse failed");
        return false;
    }
    if (!virt) return true;
    char dir[700];
    if (!mc_install_virtual_dir(data_root, index_id, dir, sizeof(dir))) {
        if (err && err_sz) snprintf(err, err_sz, "virtual asset path invalid");
        return false;
    }
    if (!mkdir_path_ok(dir)) {
        if (err && err_sz)
            snprintf(err, err_sz, "could not create virtual assets folder");
        return false;
    }
    for (int i = 0; i < count; i++) {
        if (!virtual_copy_asset(data_root, index_id, &entries[(size_t)i],
                                err, err_sz))
            return false;
    }
    return true;
}

bool mc_install_virtual_assets_verify(const char *data_root,
                                      const char *index_id,
                                      const char *index_json,
                                      char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!data_root || !data_root[0] || !index_id || !index_json) {
        if (err && err_sz) snprintf(err, err_sz, "virtual asset inputs missing");
        return false;
    }
    std::vector<McVirtualAsset> entries((size_t)MAX_ASSETS);
    int count = 0;
    bool virt = false;
    if (!asset_index_virtual_entries_parse(index_json, entries.data(),
                                           MAX_ASSETS, &count, &virt)) {
        if (err && err_sz) snprintf(err, err_sz, "asset index parse failed");
        return false;
    }
    if (!virt) return true;
    for (int i = 0; i < count; i++) {
        char path[1024];
        if (!mc_install_virtual_asset_path(data_root, index_id,
                                           entries[(size_t)i].key, path,
                                           sizeof(path))) {
            if (err && err_sz)
                snprintf(err, err_sz, "virtual asset path invalid: %.120s",
                         entries[(size_t)i].key);
            return false;
        }
        long long actual = 0;
        if (!tessel_is_regular(path) || !tessel_file_size(path, &actual) ||
            actual != entries[(size_t)i].size ||
            !file_sha1_ok(path, entries[(size_t)i].hash,
                          entries[(size_t)i].size)) {
            if (err && err_sz)
                snprintf(err, err_sz, "virtual asset mismatch: %.120s",
                         entries[(size_t)i].key);
            return false;
        }
    }
    return true;
}

static bool profile_resource_copy_file(const char *data_root,
                                       const char *game_dir,
                                       const char *rel,
                                       const char *src,
                                       const McVirtualAsset *a,
                                       char *err, size_t err_sz) {
    char dst[1200];
    char perr[160] = "";
    if (!profile_perms_prepare_file(data_root, game_dir, rel, dst,
                                    sizeof(dst), perr, sizeof(perr))) {
        if (err && err_sz)
            snprintf(err, err_sz, "profile resources path invalid: %.120s",
                     perr[0] ? perr : rel);
        return false;
    }
    unsigned short dmode = 0;
    if (tessel_lstat_mode(dst, &dmode)) {
        if (!S_ISREG((mode_t)dmode)) {
            if (err && err_sz)
                snprintf(err, err_sz, "profile resource is not a regular file: %.120s",
                         a->key);
            return false;
        }
        if (file_sha1_ok(dst, a->hash, a->size)) return true;
    } else if (errno != ENOENT) {
        if (err && err_sz)
            snprintf(err, err_sz, "could not inspect profile resource: %.120s",
                     a->key);
        return false;
    }
    long long src_size = 0;
    if (!tessel_is_regular(src) || !tessel_file_size(src, &src_size) ||
        src_size != a->size || !file_sha1_ok(src, a->hash, a->size)) {
        if (err && err_sz)
            snprintf(err, err_sz, "shared asset missing or invalid: %.120s",
                     a->key);
        return false;
    }
    char tmp[1260];
    int tfd = tessel_open_atomic_temp(dst, tmp, sizeof(tmp), PROFILE_GAME_FILE_MODE);
    if (tfd < 0) {
        if (err && err_sz)
            snprintf(err, err_sz, "could not create profile resource temp: %.120s",
                     a->key);
        return false;
    }
    FILE *in = fopen(src, "rb");
    FILE *out = fdopen(tfd, "wb");
    if (!in || !out) {
        if (in) fclose(in);
        if (out) fclose(out); else close(tfd);
        unlink(tmp);
        if (err && err_sz)
            snprintf(err, err_sz, "could not copy profile resource: %.120s",
                     a->key);
        return false;
    }
    const size_t kBufSize = 64 * 1024;
    char *buf = (char *)malloc(kBufSize);
    if (!buf) {
        fclose(in);
        fclose(out);
        unlink(tmp);
        if (err && err_sz) snprintf(err, err_sz, "out of memory copying resource");
        return false;
    }
    bool ok = true;
    long long copied = 0;
    size_t nread;
    while ((nread = fread(buf, 1, kBufSize, in)) > 0) {
        if (fwrite(buf, 1, nread, out) != nread) {
            ok = false;
            break;
        }
        copied += (long long)nread;
    }
    free(buf);
    if (ferror(in)) ok = false;
    if (fflush(out) != 0) ok = false;
    if (fclose(out) != 0) ok = false;
    fclose(in);
    if (!ok || copied != a->size || rename(tmp, dst) != 0) {
        unlink(tmp);
        if (err && err_sz)
            snprintf(err, err_sz, "could not finalize profile resource: %.120s",
                     a->key);
        return false;
    }
    if (!profile_perms_chmod_file_under(data_root, dst,
                                        PROFILE_GAME_FILE_MODE, perr,
                                        sizeof(perr))) {
        if (err && err_sz)
            snprintf(err, err_sz, "could not set profile resource mode: %.120s",
                     perr[0] ? perr : a->key);
        return false;
    }
    return true;
}

bool mc_install_profile_resources_prepare(const char *data_root,
                                          const char *game_dir,
                                          const char *index_id,
                                          const char *index_json,
                                          char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!data_root || !data_root[0] || !game_dir || !game_dir[0] ||
        !index_id || !index_json) {
        if (err && err_sz) snprintf(err, err_sz, "profile resource inputs missing");
        return false;
    }
    std::vector<McVirtualAsset> entries((size_t)MAX_ASSETS);
    int count = 0;
    bool virt = false;
    if (!asset_index_virtual_entries_parse(index_json, entries.data(),
                                           MAX_ASSETS, &count, &virt)) {
        if (err && err_sz) snprintf(err, err_sz, "asset index parse failed");
        return false;
    }
    if (!virt) return true;
    for (int i = 0; i < count; i++) {
        const McVirtualAsset *a = &entries[(size_t)i];
        char rel[320];
        int rn = snprintf(rel, sizeof(rel), "resources/%s", a->key);
        if (rn <= 0 || (size_t)rn >= sizeof(rel) ||
            !profile_perms_rel_safe(rel)) {
            if (err && err_sz)
                snprintf(err, err_sz, "profile resource key invalid: %.120s",
                         a->key);
            return false;
        }
        char src[1200];
        if (!mc_install_virtual_asset_path(data_root, index_id, a->key, src,
                                           sizeof(src))) {
            if (err && err_sz)
                snprintf(err, err_sz, "shared resource path invalid: %.120s",
                         a->key);
            return false;
        }
        if (!profile_resource_copy_file(data_root, game_dir, rel, src, a, err,
                                        err_sz))
            return false;
    }
    return true;
}


static void sweep_temp_dir(const char *dir, int depth) {
    if (depth > 8) return;
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        char path[640];
        int n = snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        if (n <= 0 || (size_t)n >= sizeof(path)) continue;
        // stat mode is safe (low 16 bits); never read st_mtime/st_size here.
        if (tessel_is_dir(path)) {
            sweep_temp_dir(path, depth + 1);
        } else if (tessel_is_regular(path) &&
                   http_temp_name_is_sweepable(e->d_name)) {
            if (unlink(path) == 0) logf("swept orphan temp file %s", path);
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
// into path.part first when needed. A SHA-1 mismatch on the completed download
// (including a stale/corrupt resumed partial) is discarded and retried once
// from scratch. Returns false and logs on failure.
bool mc_install_ensure_file(const char *path, const char *url, const char *sha1,
                            long long size) {
    if (!path || !path[0] || !url || !sha1) return false;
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

    for (int attempt = 0; attempt < 2; attempt++) {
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
            logf("sha1 mismatch: %s (attempt %d)", path, attempt + 1);
            unlink(tmp);
            if (attempt == 0) {
                logf("retrying fresh download: %s", path);
                continue;
            }
            return false;
        }
        if (rename(tmp, path) != 0) {
            unlink(tmp);
            logf("rename failed");
            return false;
        }
        return true;
    }
    return false;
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
        case INST_VIRTUAL: phase = "virtual assets"; break;
        case INST_VERIFY: phase = "verification"; break;
        default: return;
    }
    if (g_st.phase == INST_VERIFY)
        snprintf(g_st.message, sizeof(g_st.message), "Verifying %s: %d/%d (%s)",
                 g_st.version_id, g_st.done, g_st.total, phase);
    else
        snprintf(g_st.message, sizeof(g_st.message), "Installing %s: %d/%d (%s)",
                 g_st.version_id, g_st.done, g_st.total, phase);
}

struct InstallVerifyHookCtx {
    AsyncJob *job;
    uint64_t gen;
};

static bool install_verify_cancelled_cb(void *p) {
    InstallVerifyHookCtx *c = static_cast<InstallVerifyHookCtx *>(p);
    return c->job->cancelled() || !c->job->current(c->gen);
}

static void install_verify_progress_cb(void *p, int done, int total,
                                       const char *what) {
    (void)p;
    g_st.done = done;
    g_st.total = total;
    if (what && what[0])
        snprintf(g_st.message, sizeof(g_st.message), "Verifying %s: %d/%d (%s)",
                 g_st.version_id, done, total, what);
    else
        snprintf(g_st.message, sizeof(g_st.message), "Verifying %s: %d/%d",
                 g_st.version_id, done, total);
    publish_status();
}

int install_begin(const McVersion *v) {
    g_install_job.poll();
    if (install_busy() || g_install_job.active()) {
        logf("install_begin refused: install already in progress");
        return -1;
    }
    // A background re-verification must not race marker writes or the final
    // install verification workspace.
    mc_install_verify_stop();
    memset(&g_st, 0, sizeof(g_st));
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        g_event_pending = false;
    }
    g_nlibs = 0;
    g_nassets = 0;
    g_ai_virtual = false;
    g_virtual_assets.clear();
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

static int install_step(AsyncJob &job, uint64_t gen) {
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
        if (!mc_install_ensure_file(path, g_ai.url, g_ai.sha1, g_ai.size)) {
            fail("Asset index download failed.");
            return 2;
        }
        char *idx = NULL;
        if (!read_text_file(path, &idx)) {
            fail("Could not read the asset index.");
            return 2;
        }
        bool ok = asset_index_parse(idx, g_assets, MAX_ASSETS, &g_nassets);
        bool virtual_assets = false;
        if (ok && !version_asset_index_virtual(idx, &virtual_assets)) ok = false;
        g_ai_virtual = false;
        g_virtual_assets.clear();
        if (ok && virtual_assets) {
            g_virtual_assets.resize((size_t)MAX_ASSETS);
            int nvirt = 0;
            if (!asset_index_virtual_entries_parse(idx, g_virtual_assets.data(),
                                                   MAX_ASSETS, &nvirt,
                                                   &virtual_assets)) {
                ok = false;
            } else {
                g_virtual_assets.resize((size_t)nvirt);
                g_ai_virtual = true;
            }
        }
        free(idx);
        if (!ok) {
            fail("Unexpected asset index format.");
            return 2;
        }
        g_index_done = true;
        g_st.total = 1 + (g_has_log ? 1 : 0) + g_nlibs + g_nassets +
                     (g_ai_virtual ? (int)g_virtual_assets.size() : 0);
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
        if (!mc_install_ensure_file(path, g_log.url, g_log.sha1, g_log.size)) {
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
        if (!mc_install_ensure_file(path, lib->url, lib->sha1, lib->size)) {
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
            if (g_ai_virtual && !g_virtual_assets.empty()) {
                g_st.phase = INST_VIRTUAL;
                g_cur = 0;
                update_progress();
                return 1;
            }
            g_st.phase = INST_VERIFY;
            g_st.done = 0;
            g_st.total = 1 + 1 + (g_has_log ? 1 : 0) + g_nlibs + g_nassets +
                         (g_ai_virtual ? (int)g_virtual_assets.size() : 0);
            update_progress();
            return 1;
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
        if (!mc_install_ensure_file(path, url, a->hash, a->size)) {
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

    if (g_st.phase == INST_VIRTUAL) {
        if (g_cur >= (int)g_virtual_assets.size()) {
            g_st.phase = INST_VERIFY;
            g_st.done = 0;
            g_st.total = 1 + 1 + (g_has_log ? 1 : 0) + g_nlibs + g_nassets +
                         (int)g_virtual_assets.size();
            update_progress();
            return 1;
        }
        const McVirtualAsset *va = &g_virtual_assets[(size_t)g_cur];
        char verr[200] = "";
        if (!virtual_copy_asset(MC_ROOT, g_ai.id, va, verr, sizeof(verr))) {
            char msg[240];
            snprintf(msg, sizeof(msg), "Virtual asset failed: %.160s",
                     verr[0] ? verr : va->key);
            fail(msg);
            return 2;
        }
        g_cur++;
        g_st.done++;
        if (g_cur >= (int)g_virtual_assets.size()) {
            g_st.phase = INST_VERIFY;
            g_st.done = 0;
            g_st.total = 1 + 1 + (g_has_log ? 1 : 0) + g_nlibs + g_nassets +
                         (int)g_virtual_assets.size();
        }
        update_progress();
        return 1;
    }

    if (g_st.phase == INST_VERIFY) {
        InstallVerifyHookCtx ctx;
        ctx.job = &job;
        ctx.gen = gen;
        VerifyHook hook;
        hook.cancelled = install_verify_cancelled_cb;
        hook.progress = install_verify_progress_cb;
        hook.ctx = &ctx;
        char err[256] = "";
        bool cancelled = false;
        bool ok = verify_required_files_hooked(MC_ROOT, g_st.version_id, &hook, err,
                                               sizeof(err), &cancelled);
        if (cancelled || job.cancelled() || !job.current(gen)) return 1;
        if (!ok) {
            char msg[224];
            snprintf(msg, sizeof(msg), "Verification failed: %.180s",
                     err[0] ? err : "required file check failed");
            fail(msg);
            return 2;
        }
        if (!mc_install_marker_write(MC_ROOT, g_st.version_id)) {
            fail("Could not write install marker.");
            return 2;
        }
        g_st.phase = INST_DONE;
        if (g_st.total > 0) g_st.done = g_st.total;
        snprintf(g_st.message, sizeof(g_st.message),
                 "Installed %s (%d libraries, %d assets).",
                 g_st.version_id, g_nlibs, g_nassets);
        logf("install done %s: libs=%d assets=%d", g_st.version_id, g_nlibs, g_nassets);
        return 2;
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
        int rc = install_step(job, gen);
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
    mc_install_verify_stop();
}

bool install_busy(void) {
    std::lock_guard<std::mutex> lk(g_st_mu);
    return g_pub_st.phase == INST_INDEX || g_pub_st.phase == INST_LOG_CONFIG ||
           g_pub_st.phase == INST_LIBRARIES || g_pub_st.phase == INST_ASSETS ||
           g_pub_st.phase == INST_VIRTUAL || g_pub_st.phase == INST_VERIFY;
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
