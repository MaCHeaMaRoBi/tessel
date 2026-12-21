#include "mc_install.h"
#include "http.h"
#include "log.h"
#include "sha1.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define MC_ROOT "/data/tessel"
#define MAX_LIBS 256
#define MAX_ASSETS 8192

static InstallStatus g_st;
static McLibrary g_libs[MAX_LIBS];
static int g_nlibs = 0;
static McAssetIndex g_ai;
static McLogConfig g_log;
static bool g_has_log = false;
static McAssetObject g_assets[MAX_ASSETS];
static int g_nassets = 0;
static int g_cur = 0;
static bool g_index_parsed = false;
static bool g_index_done = false;
static bool g_log_done = false;

static bool read_text_file(const char *path, char **out);

static void set_msg(const char *msg) {
    snprintf(g_st.message, sizeof(g_st.message), "%s", msg);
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
    if (elen < 0 || st.st_size != (off_t)elen) return MC_INSTALL_MARKER_CORRUPT;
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

bool mc_install_marker_write(const char *data_root, const char *version_id) {
    char path[640], tmp[648], expected[256];
    if (!install_marker_path(data_root, version_id, path, sizeof(path))) return false;
    int elen = install_marker_expected(version_id, expected, sizeof(expected));
    if (elen < 0) return false;
    int tn = snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    if (tn <= 0 || (size_t)tn >= sizeof(tmp)) return false;
    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    bool ok = fwrite(expected, 1, (size_t)elen, f) == (size_t)elen;
    if (fflush(f) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok || rename(tmp, path) != 0) {
        unlink(tmp);
        return false;
    }
    return true;
}

void mc_install_marker_remove(const char *data_root, const char *version_id) {
    char path[640], tmp[648];
    if (install_marker_path(data_root, version_id, path, sizeof(path))) {
        unlink(path);
        int tn = snprintf(tmp, sizeof(tmp), "%s.tmp", path);
        if (tn > 0 && (size_t)tn < sizeof(tmp)) unlink(tmp);
    }
}

static bool regular_file_size(const char *path, long long expected) {
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) return false;
    return st.st_size == (off_t)expected;
}

bool mc_install_required_files_ok(const char *data_root, const char *version_id) {
    char dir[512], json_path[640], jar_path[640];
    if (!version_dir_path(data_root, version_id, dir, sizeof(dir))) return false;
    int jn = snprintf(json_path, sizeof(json_path), "%s/%s.json", dir, version_id);
    int kn = snprintf(jar_path, sizeof(jar_path), "%s/client.jar", dir);
    if (jn <= 0 || (size_t)jn >= sizeof(json_path) ||
        kn <= 0 || (size_t)kn >= sizeof(jar_path))
        return false;
    struct stat st;
    if (stat(json_path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0)
        return false;
    char *json = NULL;
    if (!read_text_file(json_path, &json)) return false;
    McClientFile client;
    bool client_ok = version_client_parse(json, &client);
    McLibrary libs[MAX_LIBS];
    int nlibs = 0;
    McAssetIndex ai;
    McLogConfig log;
    bool has_log = false;
    bool plan_ok = version_plan_parse(json, libs, MAX_LIBS, &nlibs, &ai, &log, &has_log);
    free(json);
    if (!client_ok || !plan_ok) return false;
    if (!regular_file_size(jar_path, client.size)) return false;

    for (int i = 0; i < nlibs; i++) {
        char path[640];
        int n = snprintf(path, sizeof(path), "%s/libraries/%s", data_root, libs[i].path);
        if (n <= 0 || (size_t)n >= sizeof(path) ||
            !regular_file_size(path, libs[i].size))
            return false;
    }

    char ai_path[640];
    int an = snprintf(ai_path, sizeof(ai_path), "%s/assets/indexes/%s.json",
                      data_root, ai.id);
    if (an <= 0 || (size_t)an >= sizeof(ai_path) ||
        !regular_file_size(ai_path, ai.size))
        return false;
    char *idx = NULL;
    if (!read_text_file(ai_path, &idx)) return false;
    McAssetObject *assets = (McAssetObject *)malloc(sizeof(McAssetObject) * MAX_ASSETS);
    if (!assets) {
        free(idx);
        return false;
    }
    int nassets = 0;
    bool idx_ok = asset_index_parse(idx, assets, MAX_ASSETS, &nassets);
    free(idx);
    if (!idx_ok) {
        free(assets);
        return false;
    }
    bool all_ok = true;
    for (int i = 0; i < nassets && all_ok; i++) {
        char path[640];
        int n = snprintf(path, sizeof(path), "%s/assets/objects/%.2s/%s",
                         data_root, assets[i].hash, assets[i].hash);
        if (n <= 0 || (size_t)n >= sizeof(path) ||
            !regular_file_size(path, assets[i].size))
            all_ok = false;
    }
    free(assets);
    if (!all_ok) return false;

    if (has_log) {
        char path[640];
        int n = snprintf(path, sizeof(path), "%s/assets/log_configs/%s",
                         data_root, log.id);
        if (n <= 0 || (size_t)n >= sizeof(path) ||
            !regular_file_size(path, log.size))
            return false;
    }
    return true;
}

bool mc_install_version_installed(const char *data_root, const char *version_id) {
    if (!data_root || !data_root[0] || !version_id || !mc_id_valid(version_id, 64))
        return false;
    McInstallMarkerState state = mc_install_marker_check(data_root, version_id);
    if (state == MC_INSTALL_MARKER_VALID) return true;
    if (state == MC_INSTALL_MARKER_CORRUPT) return false;
    if (!mc_install_required_files_ok(data_root, version_id)) return false;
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
            mkdir(dir, 0777);
            *p = '/';
        }
    }
    mkdir(dir, 0777);
}

// Ensures path exists with the expected size and SHA-1, downloading from url
// into path.tmp first when needed. Returns false and logs on failure.
static bool ensure_file(const char *path, const char *url, const char *sha1, long long size) {
    if (file_sha1_ok(path, sha1, size)) return true;

    char tmp[560];
    int n = snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    if (n < 0 || (size_t)n >= sizeof(tmp)) {
        logf("install path too long: %s", path);
        return false;
    }
    mkdir_parents(tmp);

    int st = 0, err = 0;
    size_t bytes = 0;
    int rc = http_get(url, tmp, &st, &bytes, &err);
    if (rc != 0) {
        logf("download failed http=%d err=0x%08x", st, (unsigned)err);
        unlink(tmp);
        return false;
    }
    if ((long long)bytes != size) {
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
    if (install_busy()) {
        logf("install_begin refused: install already in progress");
        return -1;
    }
    memset(&g_st, 0, sizeof(g_st));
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
        return -1;
    }
    if (!mc_id_valid(v->id, sizeof(g_st.version_id))) {
        fail("Invalid version id.");
        return -1;
    }
    snprintf(g_st.version_id, sizeof(g_st.version_id), "%s", v->id);

    char json_path[384];
    int jn = snprintf(json_path, sizeof(json_path), MC_ROOT "/versions/%s/%s.json",
                      v->id, v->id);
    if (jn < 0 || (size_t)jn >= sizeof(json_path)) {
        fail("Version path too long.");
        return -1;
    }
    char *json = NULL;
    if (!read_text_file(json_path, &json)) {
        fail("Version JSON not found. Download the version first.");
        return -1;
    }
    bool ok = version_plan_parse(json, g_libs, MAX_LIBS, &g_nlibs, &g_ai, &g_log, &g_has_log);
    free(json);
    if (!ok) {
        fail("Could not parse the version JSON.");
        return -1;
    }
    // Invalidate any prior completion marker before starting the job; the
    // marker is only written again after every required file is verified.
    mc_install_marker_remove(MC_ROOT, g_st.version_id);
    g_st.total = 1;
    g_st.phase = INST_INDEX;
    update_progress();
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
        mkdir(dir, 0777);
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

// Runs steps for up to ~100 ms per frame so the UI keeps rendering while
// thousands of small assets download over one keep-alive connection.
int install_tick(void) {
    if (!install_busy()) return 0;
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < 32; i++) {
        int rc = install_step();
        if (rc == 2) return 2;
        if (rc == 0) break;
        clock_gettime(CLOCK_MONOTONIC, &t1);
        long ms = (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000;
        if (ms >= 100) break;
    }
    return install_busy() ? 1 : 0;
}

bool install_busy(void) {
    return g_st.phase == INST_INDEX || g_st.phase == INST_LOG_CONFIG ||
           g_st.phase == INST_LIBRARIES || g_st.phase == INST_ASSETS;
}

const InstallStatus *install_status(void) {
    return &g_st;
}
