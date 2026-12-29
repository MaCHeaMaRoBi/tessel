#include "fabric_api.h"
#include "async_job.h"
#include "fabric.h"
#include "fs_util.h"
#include "http.h"
#include "http_policy.h"
#include "log.h"
#include "mc_version.h"
#include "profiles.h"
#include "profile_perms.h"
#include "sha1.h"

#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <mutex>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

static FabricApiStatus g_st;          // worker-owned while active
static std::mutex g_st_mu;            // protects g_pub_st and g_event_pending
static FabricApiStatus g_pub_st;      // snapshot for the UI thread
static bool g_api_event_pending = false;
static AsyncJob g_fabric_api_job;
#ifdef TESSEL_HOST_TEST
extern "C" void fabric_api_host_test_after_commit_begin(void);
#endif

static void set_err(char *err, size_t sz, const char *msg) {
    if (err && sz) snprintf(err, sz, "%s", msg);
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

static void set_msgf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void set_msgf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_st.message, sizeof(g_st.message), fmt, ap);
    va_end(ap);
}

static void publish_status(void) {
    std::lock_guard<std::mutex> lk(g_st_mu);
    g_pub_st = g_st;
}

static void publish_final_event(void) {
    std::lock_guard<std::mutex> lk(g_st_mu);
    g_pub_st = g_st;
    g_api_event_pending = true;
}

static void fail(const char *msg) {
    g_st.phase = FAB_API_ERROR;
    set_msg(msg);
    logf("fabric api error: %s", msg);
}

static void failf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void failf(const char *fmt, ...) {
    char msg[220];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    fail(msg);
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

static bool api_cancelled(AsyncJob &job, uint64_t gen) {
    return job.cancelled() || !job.current(gen);
}

static bool file_sha1_ok(const char *path, const char *hex) {
    if (!hex || strlen(hex) != 40) return false;
    if (!tessel_is_regular(path)) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    Sha1 ctx;
    sha1_init(&ctx);
    unsigned char buf[8 * 1024];
    long long total = 0;
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        sha1_update(&ctx, buf, n);
        total += (long long)n;
        if (total < 0 ||
            (unsigned long long)total > TESSEL_HTTP_MAX_DOWNLOAD_BYTES) {
            fclose(f);
            return false;
        }
    }
    bool read_ok = !ferror(f);
    fclose(f);
    if (!read_ok || total <= 0) return false;
    if ((unsigned long long)total > TESSEL_HTTP_MAX_DOWNLOAD_BYTES) return false;
    uint8_t digest[20];
    sha1_final(&ctx, digest);
    return sha1_hex_equal(hex, digest);
}

// Fetches a small text resource from the Fabric allowlist into a malloc'd
// NUL-terminated buffer. `fabric_only` selects meta/maven-only hosts for
// metadata; jar/sidecar checks use the broader download allowlist check.
static bool fetch_text(const char *url, bool fabric_only, char **out,
                       char *err, size_t err_sz) {
    *out = NULL;
    if (!url || !(fabric_only ? http_url_fabric_allowed(url)
                              : http_url_download_allowed(url))) {
        set_err(err, err_sz, "Blocked Fabric URL");
        return false;
    }
    int st = 0, neterr = 0;
    size_t bytes = 0;
    int rc = http_request(false, url, NULL, NULL, 0, out, &bytes, &st, &neterr);
    if (rc != 0) {
        logf("fabric api fetch failed http=%d err=0x%08x url=%s", st,
             (unsigned)neterr, url);
        free(*out);
        *out = NULL;
        set_err(err, err_sz,
                st ? "Fabric API server HTTP error" : "Network error");
        return false;
    }
    return true;
}

// Scans mods_dir for another fabric-api-*.jar. Returns 0 when none, 1 when a
// conflicting jar was found (name copied to `other`), -1 when the folder
// cannot be opened.
static int scan_other_api_jar(const char *mods_dir, const char *dest_name,
                              char *other, size_t other_sz) {
    DIR *d = opendir(mods_dir);
    if (!d) return -1;
    int found = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        if (!fabric_api_is_api_jar_name(e->d_name)) continue;
        if (strcmp(e->d_name, dest_name) == 0) continue;
        if (!found) {
            snprintf(other, other_sz, "%s", e->d_name);
            found = 1;
        }
    }
    closedir(d);
    return found;
}

static bool is_existing_regular(const char *path, bool *exists) {
    *exists = false;
    unsigned short mode = 0;
    if (!tessel_lstat_mode(path, &mode)) return errno == ENOENT;
    *exists = true;
    return S_ISREG((mode_t)mode);
}

static void fabric_api_worker(AsyncJob &job, uint64_t gen) {
    publish_status();
    char err[160] = "";
    char version[FABRIC_API_VERSION_MAX] = "";
    char jar_url[512] = "", sha_url[512] = "";
    char target_name[128] = "";
    char mods_dir[320] = "", dest[420] = "", part[440] = "";
    char expected[41] = "";
    char *body = NULL;
    bool dest_exists = false;

    g_st.phase = FAB_API_METADATA;
    set_msg("Fetching Fabric API version list...");
    publish_status();
    if (api_cancelled(job, gen)) goto cancelled;
    if (!fetch_text(FABRIC_API_METADATA_URL, true, &body, err, sizeof(err))) {
        if (api_cancelled(job, gen)) goto cancelled;
        failf("Could not fetch Fabric API version list: %s",
              err[0] ? err : "network error");
        goto finished;
    }
    if (api_cancelled(job, gen)) goto cancelled;
    if (!fabric_api_version_pick(body, g_st.mc_version, version,
                                 sizeof(version))) {
        free(body);
        body = NULL;
        failf("No official Fabric API build for Minecraft %s.",
              g_st.mc_version);
        goto finished;
    }
    free(body);
    body = NULL;
    snprintf(g_st.version, sizeof(g_st.version), "%s", version);
    logf("fabric api: picked %s for MC %s", version, g_st.mc_version);
    if (api_cancelled(job, gen)) goto cancelled;
    if (!fabric_api_urls(version, jar_url, sizeof(jar_url), sha_url,
                         sizeof(sha_url)) ||
        !fabric_api_mod_filename(version, target_name, sizeof(target_name))) {
        fail("Fabric API artifact URL blocked or invalid.");
        goto finished;
    }

    g_st.phase = FAB_API_CHECKSUM;
    set_msgf("Fetching Fabric API %s checksum...", version);
    publish_status();
    if (api_cancelled(job, gen)) goto cancelled;
    if (!fetch_text(sha_url, false, &body, err, sizeof(err))) {
        if (api_cancelled(job, gen)) goto cancelled;
        failf("Fabric API checksum unavailable: %s",
              err[0] ? err : "network error");
        goto finished;
    }
    if (api_cancelled(job, gen)) goto cancelled;
    if (!fabric_sha1_from_sidecar(body, expected, sizeof(expected))) {
        free(body);
        body = NULL;
        fail("Fabric API checksum unavailable: invalid SHA-1 sidecar.");
        goto finished;
    }
    free(body);
    body = NULL;
    if (!http_url_download_allowed(jar_url) ||
        !http_url_download_allowed(sha_url)) {
        fail("Blocked Fabric download URL");
        goto finished;
    }
    if (api_cancelled(job, gen)) goto cancelled;

    // Resolve <profile_game_dir>/mods for this profile/version and validate
    // the launcher-created jar destination through the path-safe helper.
    {
        LaunchProfile lp;
        memset(&lp, 0, sizeof(lp));
        snprintf(lp.name, sizeof(lp.name), "%s", g_st.profile_name);
        snprintf(lp.version, sizeof(lp.version), "%s", g_st.mc_version);
        snprintf(lp.loader, sizeof(lp.loader), "fabric");
        char game_dir[256] = "";
        char rel[384] = "";
        if (!profiles_game_dir(&lp, game_dir, sizeof(game_dir)) ||
            snprintf(mods_dir, sizeof(mods_dir), "%s/mods", game_dir) >=
                (int)sizeof(mods_dir) ||
            snprintf(rel, sizeof(rel), "mods/%s", target_name) >=
                (int)sizeof(rel)) {
            fail("Fabric API destination path too long");
            goto finished;
        }
        char perr[160] = "";
        if (!profile_perms_prepare_file("/data/tessel", game_dir, rel, dest,
                                        sizeof(dest), perr, sizeof(perr))) {
            fail(perr[0] ? perr : "Could not create Fabric mods folder");
            goto finished;
        }
        if (!http_part_path(dest, part, sizeof(part))) {
            fail("Fabric API destination path too long");
            goto finished;
        }
    }
    if (!is_existing_regular(dest, &dest_exists)) {
        fail("Fabric API destination is not a regular file");
        goto finished;
    }
    {
        char other[128] = "";
        int conflict = scan_other_api_jar(mods_dir, target_name, other,
                                          sizeof(other));
        if (conflict < 0) {
            fail("Could not read Fabric mods folder");
            goto finished;
        }
        if (conflict > 0) {
            failf("Another Fabric API jar is present in mods: %.90s. Remove it first.",
                  other);
            goto finished;
        }
    }
    if (dest_exists) {
        if (file_sha1_ok(dest, expected)) {
            g_st.phase = FAB_API_DONE;
            set_msgf("Fabric API %s already installed for Minecraft %s.",
                     version, g_st.mc_version);
            logf("fabric api: already installed mc=%s version=%s path=%s",
                 g_st.mc_version, version, dest);
            goto finished;
        }
        failf("Existing %.90s does not match the official SHA-1; remove it first.",
              target_name);
        goto finished;
    }
    if (api_cancelled(job, gen)) goto cancelled;

    g_st.phase = FAB_API_DOWNLOAD;
    set_msgf("Downloading Fabric API %s...", version);
    publish_status();
    {
        int st = 0, neterr = 0;
        size_t bytes = 0;
        int rc = http_get_mode(jar_url, part, PROFILE_GAME_FILE_MODE, &st,
                               &bytes, &neterr);
        if (api_cancelled(job, gen)) goto cancelled;
        if (rc != 0) {
            logf("fabric api download failed http=%d err=0x%08x url=%s", st,
                 (unsigned)neterr, jar_url);
            unlink(part);
            failf("Fabric API download failed: %s",
                  st ? "Fabric API server HTTP error" : "Network error");
            goto finished;
        }
        if (bytes == 0 ||
            !http_size_within_limit((unsigned long long)bytes,
                                    TESSEL_HTTP_MAX_DOWNLOAD_BYTES)) {
            unlink(part);
            fail("Fabric API download size invalid");
            goto finished;
        }
    }
    if (api_cancelled(job, gen)) goto cancelled;
    if (!file_sha1_ok(part, expected)) {
        unlink(part);
        fail("Fabric API download SHA-1 mismatch");
        goto finished;
    }
    {
        // Atomic cancel/install gate: cancel wins before the final install
        // step (and the .part file is removed); otherwise INSTALLING is
        // published and cancellation is no longer offered or accepted.
        bool commit_ok = false;
        {
            std::lock_guard<std::mutex> lk(g_st_mu);
            if (!api_cancelled(job, gen)) {
                g_st.phase = FAB_API_INSTALLING;
                set_msgf("Installing Fabric API %s...", version);
                g_pub_st = g_st;
                commit_ok = true;
            }
        }
        if (!commit_ok) goto cancelled;
#ifdef TESSEL_HOST_TEST
        fabric_api_host_test_after_commit_begin();
#endif
        if (rename(part, dest) != 0) {
            unlink(part);
            fail("Could not finalize Fabric API jar");
            goto finished;
        }
    }
    fsync_parent_dir(dest);
    g_st.phase = FAB_API_DONE;
    set_msgf("Installed Fabric API %s for Minecraft %s.", version,
             g_st.mc_version);
    logf("fabric api: installed mc=%s version=%s path=%s", g_st.mc_version,
         version, dest);
    goto finished;

cancelled:
    free(body);
    body = NULL;
    if (part[0]) unlink(part);
    g_st.phase = FAB_API_IDLE;
    set_msg("Fabric API install cancelled.");
    logf("fabric api cancelled %s", g_st.mc_version);
    publish_final_event();
    return;

finished:
    free(body);
    publish_final_event();
}

int fabric_api_begin(const char *mc_version, const char *profile_name,
                     char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    g_fabric_api_job.poll();
    if (fabric_api_busy() || g_fabric_api_job.active() || fabric_busy()) {
        set_err(err, err_sz, "Fabric API install already in progress");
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
    LaunchProfile lp;
    memset(&lp, 0, sizeof(lp));
    snprintf(lp.name, sizeof(lp.name), "%s", profile_name);
    snprintf(lp.version, sizeof(lp.version), "%s", mc_version);
    char gd[256] = "";
    if (!profiles_game_dir(&lp, gd, sizeof(gd))) {
        set_err(err, err_sz, "Fabric profile game folder path invalid");
        return -1;
    }
    memset(&g_st, 0, sizeof(g_st));
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        g_api_event_pending = false;
    }
    snprintf(g_st.mc_version, sizeof(g_st.mc_version), "%s", mc_version);
    snprintf(g_st.profile_name, sizeof(g_st.profile_name), "%s", profile_name);
    g_st.phase = FAB_API_METADATA;
    set_msg("Fetching Fabric API version list...");
    publish_status();
    if (!g_fabric_api_job.start([](AsyncJob &job, uint64_t gen) {
            fabric_api_worker(job, gen);
        })) {
        fail("Could not start Fabric API install worker.");
        publish_status();
        return -1;
    }
    logf("fabric api: start MC %s profile %s", mc_version, profile_name);
    return 0;
}

int fabric_api_tick(void) {
    g_fabric_api_job.poll();
    bool running = g_fabric_api_job.running();
    bool final_event = false;
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        if (!running && g_api_event_pending) {
            g_api_event_pending = false;
            final_event = true;
        }
    }
    if (final_event) return 2;
    if (running) return 1;
    if (fabric_api_busy()) return 1;
    return 0;
}

void fabric_api_cancel(void) {
    std::lock_guard<std::mutex> lk(g_st_mu);
    if (!fabric_api_phase_cancellable(g_pub_st.phase)) return;
    g_fabric_api_job.cancel();
}

void fabric_api_stop(void) {
    g_fabric_api_job.stop();
    std::lock_guard<std::mutex> lk(g_st_mu);
    g_api_event_pending = false;
    g_pub_st.phase = FAB_API_IDLE;
}

bool fabric_api_busy(void) {
    std::lock_guard<std::mutex> lk(g_st_mu);
    return g_pub_st.phase == FAB_API_METADATA ||
           g_pub_st.phase == FAB_API_CHECKSUM ||
           g_pub_st.phase == FAB_API_DOWNLOAD ||
           g_pub_st.phase == FAB_API_INSTALLING;
}

void fabric_api_snapshot(FabricApiStatus *out) {
    if (!out) return;
    std::lock_guard<std::mutex> lk(g_st_mu);
    *out = g_pub_st;
}
