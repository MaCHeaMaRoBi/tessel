#include "fabric.h"
#include "async_job.h"
#include "fs_util.h"
#include "http.h"
#include "http_policy.h"
#include "log.h"
#include "mc_version.h"
#include "profiles.h"
#include "profile_perms.h"
#include "sha1.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

#ifndef TESSEL_FABRIC_ROOT
#define TESSEL_FABRIC_ROOT "/data/tessel/fabric"
#endif
#define FABRIC_ROOT TESSEL_FABRIC_ROOT

static FabricStatus g_st;             // worker-owned while active
static std::mutex g_st_mu;            // protects g_pub_st and g_event_pending
static FabricStatus g_pub_st;         // snapshot for the UI thread
static bool g_fab_event_pending = false;
static AsyncJob g_fabric_job;
static FabricProfile g_profile;       // worker-owned parsed profile
static int g_lib_index = 0;
static bool g_lib_staged[FABRIC_MAX_LIBS];
static bool g_lib_committed[FABRIC_MAX_LIBS];
static std::string g_stage_dir;       // worker-owned hidden staging folder
static std::string g_profile_json;    // worker-owned profile JSON text
#ifdef TESSEL_HOST_TEST
extern "C" void fabric_host_test_after_commit_begin(void);
#endif

static void set_err(char *err, size_t sz, const char *msg) {
    if (err && sz) snprintf(err, sz, "%s", msg);
}

static bool mkdir_ok(const char *path) {
    return mkdir(path, 0755) == 0 || errno == EEXIST;
}

static bool mkdir_parents(const char *file_path) {
    char dir[700];
    if (snprintf(dir, sizeof(dir), "%s", file_path) >= (int)sizeof(dir))
        return false;
    char *slash = strrchr(dir, '/');
    if (!slash) return true;
    *slash = '\0';
    for (char *p = dir + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (!mkdir_ok(dir)) return false;
            *p = '/';
        }
    }
    return mkdir_ok(dir);
}

static void fsync_parent_dir(const char *path) {
    char dir[700];
    if (snprintf(dir, sizeof(dir), "%s", path) >= (int)sizeof(dir)) return;
    char *slash = strrchr(dir, '/');
    if (!slash || slash == dir) return;
    *slash = '\0';
    int dfd = open(dir, O_RDONLY);
    if (dfd >= 0) {
        fsync(dfd);
        close(dfd);
    }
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
    g_fab_event_pending = true;
}

static void fail(const char *msg) {
    g_st.phase = FAB_ERROR;
    set_msg(msg);
    logf("fabric error: %s", msg);
}

static bool profile_name_ok(const char *name) {
    if (!name || !name[0]) return false;
    size_t n = strlen(name);
    if (n >= PROFILE_NAME_MAX) return false;
    if (name[0] == ' ' || name[n - 1] == ' ') return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x20 || c == 0x7f || c == '|' || c == '/' || c == '\\')
            return false;
    }
    return true;
}

static bool file_sha1_ok(const char *path, const char *hex, long long size,
                         long long *actual_out) {
    if (actual_out) *actual_out = 0;
    if (!hex || strlen(hex) != 40) return false;
    if (!tessel_is_regular(path)) return false;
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
        if (total < 0 || (unsigned long long)total >
                             TESSEL_HTTP_MAX_DOWNLOAD_BYTES) {
            fclose(f);
            return false;
        }
    }
    bool read_ok = !ferror(f);
    fclose(f);
    if (actual_out) *actual_out = total;
    if (!read_ok || total <= 0) return false;
    if ((unsigned long long)total > TESSEL_HTTP_MAX_DOWNLOAD_BYTES) return false;
    if (size > 0 && total != size) return false;
    uint8_t digest[20];
    sha1_final(&ctx, digest);
    return sha1_hex_equal(hex, digest);
}

static int http_get_json(const char *url, char **out, char *err, size_t err_sz) {
    *out = NULL;
    if (!url || !http_url_fabric_allowed(url)) {
        set_err(err, err_sz, "Blocked Fabric URL");
        return -1;
    }
    int st = 0, neterr = 0;
    size_t bytes = 0;
    int rc = http_request(false, url, NULL, NULL, 0, out, &bytes, &st, &neterr);
    if (rc != 0) {
        logf("fabric fetch failed http=%d err=0x%08x url=%s", st,
             (unsigned)neterr, url);
        free(*out);
        *out = NULL;
        set_err(err, err_sz, st ? "Fabric server HTTP error" : "Network error");
        return -1;
    }
    return 0;
}

static bool fetch_sidecar_sha1(const char *url, char *out, size_t out_sz,
                               char *err, size_t err_sz) {
    char side[600];
    int n = snprintf(side, sizeof(side), "%s.sha1", url);
    if (n <= 0 || (size_t)n >= sizeof(side)) {
        set_err(err, err_sz, "Fabric URL too long");
        return false;
    }
    if (!http_url_download_allowed(side)) {
        set_err(err, err_sz, "Blocked Fabric URL");
        return false;
    }
    char *resp = NULL;
    size_t bytes = 0;
    int st = 0, neterr = 0;
    int rc = http_request(false, side, NULL, NULL, 0, &resp, &bytes, &st, &neterr);
    if (rc != 0) {
        logf("fabric sidecar failed http=%d err=0x%08x url=%s", st,
             (unsigned)neterr, side);
        free(resp);
        set_err(err, err_sz, st ? "Fabric server HTTP error" : "Network error");
        return false;
    }
    bool ok = fabric_sha1_from_sidecar(resp, out, out_sz);
    free(resp);
    if (!ok) set_err(err, err_sz, "Fabric library checksum missing");
    return ok;
}

static bool fabric_aborted(AsyncJob &job, uint64_t gen) {
    return job.cancelled() || !job.current(gen);
}

static bool stage_file_path(int index, char *out, size_t out_sz) {
    if (g_stage_dir.empty() || !out || out_sz == 0) return false;
    int n = snprintf(out, out_sz, "%s/lib-%d.part", g_stage_dir.c_str(), index);
    return n > 0 && (size_t)n < out_sz;
}

static void cleanup_stage_files(void) {
    for (int i = 0; i < g_profile.n_libs && i < FABRIC_MAX_LIBS; i++) {
        if (g_lib_staged[i]) {
            char sp[700];
            if (stage_file_path(i, sp, sizeof(sp))) unlink(sp);
            g_lib_staged[i] = false;
        }
        g_lib_committed[i] = false;
    }
    if (!g_stage_dir.empty()) {
        rmdir(g_stage_dir.c_str());
        g_stage_dir.clear();
    }
}

static bool make_stage_dir(char *err, size_t err_sz) {
    if (!g_stage_dir.empty()) return true;
    char profile_path[512];
    if (snprintf(profile_path, sizeof(profile_path), FABRIC_ROOT "/%s/%s/profile.json",
                 g_st.mc_version, g_st.loader_version) >= (int)sizeof(profile_path)) {
        set_err(err, err_sz, "Fabric profile path too long");
        return false;
    }
    if (!mkdir_parents(profile_path)) {
        set_err(err, err_sz, "Could not create Fabric folder");
        return false;
    }
    static unsigned stage_seq = 0;
    char stage[600];
    if (snprintf(stage, sizeof(stage), FABRIC_ROOT "/%s/%s/.tessel-stage-%ld-%u",
                 g_st.mc_version, g_st.loader_version, (long)getpid(),
                 ++stage_seq) >= (int)sizeof(stage)) {
        set_err(err, err_sz, "Fabric staging path too long");
        return false;
    }
    if (mkdir(stage, 0755) != 0) {
        set_err(err, err_sz, "Could not create Fabric staging folder");
        return false;
    }
    g_stage_dir = stage;
    return true;
}

// Downloads one library into the hidden staging folder, verifying SHA-1 and
// size there. Nothing is moved into the final libs/ path until every library
// has verified and the non-cancelable FAB_INSTALLING commit begins.
// Returns: 0 ok, 1 error, 2 cancelled.
static int stage_library_download(AsyncJob &job, uint64_t gen, int index,
                                  const char *url, const char *dest,
                                  const char *sha1_hex, long long size,
                                  bool *staged_out, char *err, size_t err_sz) {
    if (staged_out) *staged_out = false;
    if (fabric_aborted(job, gen)) return 2;
    if (!url || !http_url_download_allowed(url)) {
        set_err(err, err_sz, "Blocked Fabric download URL");
        return 1;
    }
    if (size > 0 &&
        !http_download_expected_size_ok((unsigned long long)size,
                                        TESSEL_HTTP_MAX_DOWNLOAD_BYTES)) {
        set_err(err, err_sz, "Fabric download size out of range");
        return 1;
    }
    char expected[41] = "";
    if (sha1_hex && strlen(sha1_hex) == 40) {
        snprintf(expected, sizeof(expected), "%s", sha1_hex);
    } else if (!fetch_sidecar_sha1(url, expected, sizeof(expected), err, err_sz)) {
        if (fabric_aborted(job, gen)) return 2;
        return 1;
    }
    if (fabric_aborted(job, gen)) return 2;
    if (file_sha1_ok(dest, expected, size, NULL)) return 0;

    char stage_file[700];
    if (!make_stage_dir(err, err_sz) ||
        !stage_file_path(index, stage_file, sizeof(stage_file))) {
        if (!err || !err[0]) set_err(err, err_sz, "Fabric staging path too long");
        return 1;
    }
    unlink(stage_file);
    int st = 0, neterr = 0;
    size_t bytes = 0;
    int rc = http_get(url, stage_file, &st, &bytes, &neterr);
    if (fabric_aborted(job, gen)) {
        unlink(stage_file);
        return 2;
    }
    if (rc != 0) {
        logf("fabric download failed http=%d err=0x%08x url=%s", st,
             (unsigned)neterr, url);
        unlink(stage_file);
        set_err(err, err_sz, st ? "Fabric download HTTP error" : "Network error");
        return 1;
    }
    if (size > 0) {
        if (!http_download_complete_size_ok((unsigned long long)bytes,
                                            (unsigned long long)size,
                                            TESSEL_HTTP_MAX_DOWNLOAD_BYTES)) {
            unlink(stage_file);
            set_err(err, err_sz, "Fabric download size mismatch");
            return 1;
        }
    } else if (bytes == 0 ||
               !http_size_within_limit((unsigned long long)bytes,
                                       TESSEL_HTTP_MAX_DOWNLOAD_BYTES)) {
        unlink(stage_file);
        set_err(err, err_sz, "Fabric download size invalid");
        return 1;
    }
    if (!file_sha1_ok(stage_file, expected, size, NULL)) {
        unlink(stage_file);
        set_err(err, err_sz, "Fabric download SHA-1 mismatch");
        return 1;
    }
    if (fabric_aborted(job, gen)) {
        unlink(stage_file);
        return 2;
    }
    if (staged_out) *staged_out = true;
    return 0;
}

static bool write_text_atomic(const char *path, const char *data, size_t len,
                              char *err, size_t err_sz) {
    if (!mkdir_parents(path)) {
        set_err(err, err_sz, "Could not create Fabric folder");
        return false;
    }
    char tmp[700];
    int fd = tessel_open_atomic_temp(path, tmp, sizeof(tmp), 0644);
    if (fd < 0) {
        set_err(err, err_sz, "Could not create Fabric profile temp file");
        return false;
    }
    bool ok = true;
    size_t off = 0;
    while (off < len) {
        ssize_t w = write(fd, data + off, len - off);
        if (w < 0) {
            if (errno == EINTR) continue;
            ok = false;
            break;
        }
        if (w == 0) { ok = false; break; }
        off += (size_t)w;
    }
    if (ok && fsync(fd) != 0) ok = false;
    if (close(fd) != 0) ok = false;
    if (!ok || rename(tmp, path) != 0) {
        unlink(tmp);
        set_err(err, err_sz, "Could not save Fabric profile JSON");
        return false;
    }
    fsync_parent_dir(path);
    return true;
}

static bool read_text(const char *path, size_t max_bytes, char **out) {
    *out = NULL;
    if (!tessel_is_regular(path)) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || (size_t)sz > max_bytes) { fclose(f); return false; }
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return false; }
    size_t n = fread(buf, 1, (size_t)sz, f);
    bool read_ok = !ferror(f);
    fclose(f);
    if (!read_ok || n != (size_t)sz) { free(buf); return false; }
    buf[n] = '\0';
    *out = buf;
    return true;
}

bool fabric_library_full_path(const char *mc_version, const char *loader,
                              const char *rel_path, char *out, size_t out_sz) {
    if (!mc_version || !loader || !rel_path || !out || out_sz == 0) return false;
    if (!mc_id_valid(mc_version, 64) ||
        !fabric_loader_version_valid(loader, PROFILE_FABRIC_LOADER_MAX) ||
        !fabric_safe_rel_path(rel_path))
        return false;
    int n = snprintf(out, out_sz, FABRIC_ROOT "/%s/%s/libs/%s",
                     mc_version, loader, rel_path);
    return n > 0 && (size_t)n < out_sz;
}

bool fabric_load_profile(const char *mc_version, const char *loader,
                         FabricProfile *out, char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!mc_version || !loader || !out) {
        set_err(err, err_sz, "Fabric profile inputs missing");
        return false;
    }
    if (!mc_id_valid(mc_version, 64) ||
        !fabric_loader_version_valid(loader, PROFILE_FABRIC_LOADER_MAX)) {
        set_err(err, err_sz, "Fabric profile id invalid");
        return false;
    }
    char path[512];
    if (snprintf(path, sizeof(path), FABRIC_ROOT "/%s/%s/profile.json",
                 mc_version, loader) >= (int)sizeof(path)) {
        set_err(err, err_sz, "Fabric profile path too long");
        return false;
    }
    char *json = NULL;
    if (!read_text(path, 1024 * 1024, &json)) {
        set_err(err, err_sz, "Fabric profile missing; reinstall Fabric");
        return false;
    }
    bool ok = fabric_profile_parse(json, out);
    free(json);
    if (!ok) {
        set_err(err, err_sz, "Fabric profile JSON invalid");
        return false;
    }
    if (strcmp(out->inherits_from, mc_version) != 0) {
        set_err(err, err_sz, "Fabric profile targets another Minecraft version");
        return false;
    }
    return true;
}

bool fabric_profile_ready(const char *mc_version, const char *loader,
                          char *err, size_t err_sz) {
    // This runs on an AsyncJob worker. PS4 worker threads have 64 KiB
    // stacks by default, while FabricProfile is ~57 KiB (64 library slots);
    // keeping it on the stack overflowed the worker during offline Play checks.
    FabricProfile *profile =
        (FabricProfile *)calloc(1, sizeof(FabricProfile));
    if (!profile) {
        set_err(err, err_sz, "Fabric profile out of memory");
        return false;
    }
    bool ok = fabric_load_profile(mc_version, loader, profile, err, err_sz);
    for (int i = 0; ok && i < profile->n_libs; i++) {
        char fp[700];
        if (!fabric_library_full_path(mc_version, loader, profile->libs[i].path,
                                      fp, sizeof(fp))) {
            set_err(err, err_sz, "Fabric library path invalid");
            ok = false;
            break;
        }
        long long actual = 0;
        if (!tessel_is_regular(fp) || !tessel_file_size(fp, &actual)) {
            set_err(err, err_sz, "Fabric library missing; reinstall Fabric");
            ok = false;
            break;
        }
        if (profile->libs[i].sha1[0]) {
            if (!file_sha1_ok(fp, profile->libs[i].sha1, profile->libs[i].size,
                              NULL)) {
                set_err(err, err_sz,
                        "Fabric library checksum mismatch; reinstall Fabric");
                ok = false;
                break;
            }
        } else if (profile->libs[i].size > 0 &&
                   actual != profile->libs[i].size) {
            set_err(err, err_sz, "Fabric library incomplete; reinstall Fabric");
            ok = false;
            break;
        }
    }
    free(profile);
    return ok;
}

static bool ensure_mods_folder(void) {
    LaunchProfile p;
    memset(&p, 0, sizeof(p));
    snprintf(p.name, sizeof(p.name), "%s", g_st.profile_name);
    snprintf(p.version, sizeof(p.version), "%s", g_st.mc_version);
    snprintf(p.loader, sizeof(p.loader), "fabric");
    snprintf(p.fabric_loader, sizeof(p.fabric_loader), "%s",
             g_st.loader_version);
    char gd[256];
    if (!profiles_game_dir(&p, gd, sizeof(gd))) return false;
    char perr[160] = "";
    if (!profile_perms_ensure_dir("/data/tessel", gd, NULL, perr,
                                  sizeof(perr)) ||
        !profile_perms_ensure_dir("/data/tessel", gd, "mods", perr,
                                  sizeof(perr))) {
        logf("fabric: mods folder error: %s",
             perr[0] ? perr : "profile path invalid");
        return false;
    }
    return true;
}

static void rollback_committed_libs(void) {
    for (int i = 0; i < g_profile.n_libs && i < FABRIC_MAX_LIBS; i++) {
        if (g_lib_committed[i]) {
            char dest[700];
            if (fabric_library_full_path(g_st.mc_version, g_st.loader_version,
                                         g_profile.libs[i].path, dest,
                                         sizeof(dest)))
                unlink(dest);
            g_lib_committed[i] = false;
        }
    }
    cleanup_stage_files();
}

static int fabric_step(AsyncJob &job, uint64_t gen) {
    char err[160] = "";
    if (fabric_aborted(job, gen)) return 3;
    if (g_st.phase == FAB_LOADER) {
        char url[320], *resp = NULL;
        snprintf(url, sizeof(url),
                 "https://meta.fabricmc.net/v2/versions/loader/%s",
                 g_st.mc_version);
        if (http_get_json(url, &resp, err, sizeof(err)) != 0) {
            if (fabric_aborted(job, gen)) {
                free(resp);
                return 3;
            }
            fail(err[0] ? err : "could not fetch Fabric loader list");
            return 2;
        }
        if (fabric_aborted(job, gen)) {
            free(resp);
            return 3;
        }
        char loader[PROFILE_FABRIC_LOADER_MAX];
        bool picked = fabric_loader_pick(resp, loader, sizeof(loader));
        free(resp);
        if (!picked) {
            fail("no Fabric loader for this Minecraft version");
            return 2;
        }
        snprintf(g_st.loader_version, sizeof(g_st.loader_version), "%s", loader);
        logf("fabric: picked loader %s for MC %s", g_st.loader_version,
             g_st.mc_version);
        g_st.phase = FAB_PROFILE;
        char msg[200];
        snprintf(msg, sizeof(msg), "Fetching Fabric %s profile...",
                 g_st.loader_version);
        set_msg(msg);
        return 1;
    }
    if (g_st.phase == FAB_PROFILE) {
        char url[352], *resp = NULL;
        snprintf(url, sizeof(url),
                 "https://meta.fabricmc.net/v2/versions/loader/%s/%s/profile/json",
                 g_st.mc_version, g_st.loader_version);
        if (http_get_json(url, &resp, err, sizeof(err)) != 0) {
            if (fabric_aborted(job, gen)) {
                free(resp);
                return 3;
            }
            fail(err[0] ? err : "could not fetch Fabric profile");
            return 2;
        }
        if (fabric_aborted(job, gen)) {
            free(resp);
            return 3;
        }
        if (!fabric_profile_parse(resp, &g_profile)) {
            free(resp);
            fail("unexpected Fabric profile JSON");
            return 2;
        }
        if (strcmp(g_profile.inherits_from, g_st.mc_version) != 0) {
            free(resp);
            fail("Fabric profile targets another Minecraft version");
            return 2;
        }
        g_profile_json.assign(resp);
        free(resp);
        g_st.total = g_profile.n_libs;
        g_st.done = 0;
        g_lib_index = 0;
        g_st.phase = FAB_LIBS;
        char msg[200];
        snprintf(msg, sizeof(msg), "Downloading Fabric libraries 0/%d...",
                 g_profile.n_libs);
        set_msg(msg);
        return 1;
    }
    if (g_st.phase == FAB_LIBS) {
        if (g_lib_index >= g_profile.n_libs) {
            bool commit_ok = false;
            {
                std::lock_guard<std::mutex> lk(g_st_mu);
                if (!fabric_aborted(job, gen)) {
                    g_st.phase = FAB_INSTALLING;
                    set_msg("Installing Fabric...");
                    g_pub_st = g_st;
                    commit_ok = true;
                }
            }
            if (!commit_ok) return 3;
#ifdef TESSEL_HOST_TEST
            fabric_host_test_after_commit_begin();
#endif
            // Non-cancelable final install: move every verified staged file to
            // its final path, create the profile mods folder, then write the
            // profile JSON marker last. Roll back new files on error.
            for (int i = 0; i < g_profile.n_libs; i++) {
                if (!g_lib_staged[i]) continue;
                char dest[700], sp[700];
                if (!fabric_library_full_path(g_st.mc_version,
                                              g_st.loader_version,
                                              g_profile.libs[i].path, dest,
                                              sizeof(dest)) ||
                    !stage_file_path(i, sp, sizeof(sp)) ||
                    !mkdir_parents(dest) || rename(sp, dest) != 0) {
                    rollback_committed_libs();
                    fail("could not finalize Fabric library");
                    return 2;
                }
                g_lib_committed[i] = true;
                fsync_parent_dir(dest);
            }
            if (!ensure_mods_folder()) {
                rollback_committed_libs();
                fail("could not create profile mods folder");
                return 2;
            }
            char profile_path[512];
            if (snprintf(profile_path, sizeof(profile_path),
                         FABRIC_ROOT "/%s/%s/profile.json",
                         g_st.mc_version, g_st.loader_version) >=
                    (int)sizeof(profile_path) ||
                !write_text_atomic(profile_path, g_profile_json.data(),
                                   g_profile_json.size(), err, sizeof(err))) {
                rollback_committed_libs();
                fail(err[0] ? err : "could not save Fabric profile JSON");
                return 2;
            }
            cleanup_stage_files();
            g_profile_json.clear();
            g_st.phase = FAB_DONE;
            char msg[200];
            snprintf(msg, sizeof(msg), "Installed Fabric %s for Minecraft %s.",
                     g_st.loader_version, g_st.mc_version);
            set_msg(msg);
            logf("fabric: ready loader=%s profile=%s", g_st.loader_version,
                 g_st.profile_name);
            return 2;
        }
        const FabricLibrary &lib = g_profile.libs[g_lib_index];
        char dest[700], failmsg[220];
        if (!fabric_library_full_path(g_st.mc_version, g_st.loader_version,
                                      lib.path, dest, sizeof(dest))) {
            fail("Fabric library path invalid");
            return 2;
        }
        bool staged = false;
        int dr = stage_library_download(job, gen, g_lib_index, lib.url, dest,
                                        lib.sha1, lib.size, &staged, err,
                                        sizeof(err));
        if (dr == 2) return 3;
        if (dr != 0) {
            snprintf(failmsg, sizeof(failmsg),
                     "Fabric library download failed: %.120s",
                     err[0] ? err : lib.path);
            fail(failmsg);
            return 2;
        }
        g_lib_staged[g_lib_index] = staged;
        g_lib_index++;
        g_st.done = g_lib_index;
        char msg[200];
        snprintf(msg, sizeof(msg), "Downloading Fabric libraries %d/%d...",
                 g_lib_index, g_profile.n_libs);
        set_msg(msg);
        return 1;
    }
    return 0;
}

static void finish_fabric_cancel(void) {
    cleanup_stage_files();
    g_profile_json.clear();
    g_st.phase = FAB_IDLE;
    set_msg("Fabric install cancelled.");
    publish_final_event();
    logf("fabric cancelled %s", g_st.mc_version);
}

static void fabric_worker(AsyncJob &job, uint64_t gen) {
    publish_status();
    for (;;) {
        if (fabric_aborted(job, gen)) {
            finish_fabric_cancel();
            return;
        }
        int rc = fabric_step(job, gen);
        if (rc == 3) {
            finish_fabric_cancel();
            return;
        }
        if (rc == 2) {
            if (g_st.phase != FAB_DONE) {
                cleanup_stage_files();
                g_profile_json.clear();
            }
            publish_final_event();
            return;
        }
        if (fabric_aborted(job, gen)) {
            finish_fabric_cancel();
            return;
        }
        publish_status();
        if (rc == 0) return;
        std::this_thread::yield();
    }
}

int fabric_begin(const char *mc_version, const char *profile_name,
                 char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    g_fabric_job.poll();
    if (fabric_busy() || g_fabric_job.active()) {
        set_err(err, err_sz, "Fabric install already in progress");
        return -1;
    }
    if (!mc_version || !mc_id_valid(mc_version, 64)) {
        set_err(err, err_sz, "Fabric Minecraft version invalid");
        return -1;
    }
    if (!profile_name_ok(profile_name)) {
        set_err(err, err_sz, "Fabric profile name invalid");
        return -1;
    }
    memset(&g_st, 0, sizeof(g_st));
    memset(&g_profile, 0, sizeof(g_profile));
    memset(g_lib_staged, 0, sizeof(g_lib_staged));
    memset(g_lib_committed, 0, sizeof(g_lib_committed));
    g_stage_dir.clear();
    g_profile_json.clear();
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        g_fab_event_pending = false;
    }
    snprintf(g_st.mc_version, sizeof(g_st.mc_version), "%s", mc_version);
    snprintf(g_st.profile_name, sizeof(g_st.profile_name), "%s", profile_name);
    g_st.phase = FAB_LOADER;
    set_msg("Fetching Fabric loader list...");
    g_lib_index = 0;
    publish_status();
    if (!g_fabric_job.start([](AsyncJob &job, uint64_t gen) {
            fabric_worker(job, gen);
        })) {
        fail("Could not start Fabric install worker.");
        publish_status();
        return -1;
    }
    logf("fabric: start MC %s profile %s", mc_version, profile_name);
    return 0;
}

int fabric_tick(void) {
    g_fabric_job.poll();
    bool running = g_fabric_job.running();
    bool final_event = false;
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        if (!running && g_fab_event_pending) {
            g_fab_event_pending = false;
            final_event = true;
        }
    }
    if (final_event) return 2;
    if (running) return 1;
    if (fabric_busy()) return 1;
    return 0;
}

void fabric_cancel(void) {
    std::lock_guard<std::mutex> lk(g_st_mu);
    if (!fabric_phase_cancellable(g_pub_st.phase)) return;
    g_fabric_job.cancel();
}

void fabric_stop(void) {
    g_fabric_job.stop();
    cleanup_stage_files();
    g_profile_json.clear();
    std::lock_guard<std::mutex> lk(g_st_mu);
    g_fab_event_pending = false;
    g_pub_st.phase = FAB_IDLE;
}

bool fabric_busy(void) {
    std::lock_guard<std::mutex> lk(g_st_mu);
    return g_pub_st.phase == FAB_LOADER || g_pub_st.phase == FAB_PROFILE ||
           g_pub_st.phase == FAB_LIBS || g_pub_st.phase == FAB_INSTALLING;
}

void fabric_snapshot(FabricStatus *out) {
    if (!out) return;
    std::lock_guard<std::mutex> lk(g_st_mu);
    *out = g_pub_st;
}
