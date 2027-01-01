#include "modrinth.h"
#include "async_job.h"
#include "fs_util.h"
#include "http.h"
#include "http_policy.h"
#include "log.h"
#include "modrinth_codec.h"
#include "modrinth_manifest.h"
#include "profiles.h"
#include "profile_perms.h"
#include "sodium_iris.h"

#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <mutex>
#include <sys/stat.h>
#include <unistd.h>

enum ModrinthOp {
    MR_OP_NONE = 0,
    MR_OP_REFRESH,
    MR_OP_SEARCH,
    MR_OP_VERSIONS,
    MR_OP_INSTALL,
    MR_OP_REMOVE,
    MR_OP_SODIUM_IRIS,
};

struct ModrinthJobCtx {
    ModrinthOp op;
    ModrinthProjectType filter;
    char profile_name[MODRINTH_UI_PROFILE_MAX];
    char mc_version[MODRINTH_UI_MC_MAX];
    bool is_fabric;
    char query[MODRINTH_MAX_QUERY + 1];
    char project_id[32];
    char slug[64];
    char title[128];
    char version_id[32];
    char relative_path[300];
    bool allow_replace;
    HttpRateLimit rate_limit;
};

enum Wr {
    WR_OK = 0,
    WR_ERROR = 1,
    WR_CANCELLED = 2,
    WR_CONFIRM_REPLACE = 3,
};

struct FetchCtx {
    AsyncJob *job;
    uint64_t gen;
    ModrinthJobCtx *mctx;
};

struct CancelCtx {
    AsyncJob *job;
    uint64_t gen;
};

static ModrinthSnapshot g_work;
static std::mutex g_mu;
static ModrinthSnapshot g_pub;
static bool g_event_pending = false;
static AsyncJob g_job;
static ModrinthJobCtx g_pending_replace;
static bool g_pending_replace_valid = false;


#ifdef TESSEL_HOST_TEST
extern "C" void modrinth_host_test_after_commit_begin(void);
#endif

static bool cancelled(AsyncJob &job, uint64_t gen) {
    return job.cancelled() || !job.current(gen);
}

static bool cancel_cb(void *p) {
    CancelCtx *c = (CancelCtx *)p;
    if (!c || !c->job) return false;
    return cancelled(*c->job, c->gen);
}

static void set_err(char *err, size_t err_sz, const char *msg) {
    if (err && err_sz) snprintf(err, err_sz, "%s", msg ? msg : "");
}

static void copy_bounded(char *dst, size_t dst_sz, const char *src) {
    if (!dst || dst_sz == 0) return;
    if (!src) src = "";
    size_t n = strlen(src);
    if (n >= dst_sz) n = dst_sz - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static void publish_progress(void) {
    std::lock_guard<std::mutex> lk(g_mu);
    g_pub = g_work;
}

static void publish_final(void) {
    std::lock_guard<std::mutex> lk(g_mu);
    g_pub = g_work;
    g_event_pending = true;
}

static void set_work_message(const char *fmt, ...)
    __attribute__((format(printf, 1, 2)));
static void set_work_message(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_work.message, sizeof(g_work.message), fmt, ap);
    va_end(ap);
}

static bool profile_game_dir_for(const char *profile_name, const char *mc_version,
                                 char *out, size_t out_sz) {
    LaunchProfile lp;
    memset(&lp, 0, sizeof(lp));
    copy_bounded(lp.name, sizeof(lp.name), profile_name);
    copy_bounded(lp.version, sizeof(lp.version), mc_version);
    return profiles_game_dir(&lp, out, out_sz);
}

static bool path_is_existing_dir(const char *path, bool *is_dir) {
    if (is_dir) *is_dir = false;
    unsigned short mode = 0;
    if (!tessel_lstat_mode(path, &mode)) {
        if (errno == ENOENT) return true;
        return false;
    }
    if (is_dir) *is_dir = S_ISDIR((mode_t)mode) != 0;
    return true;
}

static void fsync_parent_dir(const char *path) {
    char dir[900];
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

static void sleep_seconds(AsyncJob &job, uint64_t gen,
                          unsigned long long seconds) {
    if (seconds == 0) seconds = 1;
    if (seconds > 120) seconds = 120;
    job.sleep_ms(gen, (int)(seconds * 1000ULL));
}

static bool modrinth_api_get(AsyncJob &job, uint64_t gen, ModrinthJobCtx *ctx,
                             const char *url, char **out_body, size_t *out_len,
                             char *err, size_t err_sz) {
    if (out_body) *out_body = NULL;
    if (out_len) *out_len = 0;
    if (!url || !http_url_modrinth_api_allowed(url)) {
        set_err(err, err_sz, "Blocked Modrinth API URL");
        return false;
    }
    for (int attempt = 0; attempt < 4; attempt++) {
        if (cancelled(job, gen)) {
            set_err(err, err_sz, "Cancelled");
            return false;
        }
        if (ctx->rate_limit.has_remaining && ctx->rate_limit.remaining == 0 &&
            ctx->rate_limit.has_reset) {
            unsigned long long wait_s = ctx->rate_limit.reset_seconds;
            if (wait_s > 120) wait_s = 120;
            if (wait_s == 0) wait_s = 1;
            logf("modrinth rate limit wait %llu s", wait_s);
            sleep_seconds(job, gen, wait_s);
            if (cancelled(job, gen)) {
                set_err(err, err_sz, "Cancelled");
                return false;
            }
        }
        char *body = NULL;
        size_t len = 0;
        int status = 0, neterr = 0;
        HttpRateLimit rl;
        unsigned long long retry_after = 0;
        http_rate_limit_reset(&rl);
        int rc = http_modrinth_request(url, &body, &len, &status, &neterr,
                                       &rl, &retry_after);
        ctx->rate_limit = rl;
        if (cancelled(job, gen)) {
            free(body);
            set_err(err, err_sz, "Cancelled");
            return false;
        }
        if (rc == 0 && status == 200 && body) {
            if (out_body) *out_body = body;
            else free(body);
            if (out_len) *out_len = len;
            return true;
        }
        unsigned long long wait_s = 0;
        bool rate_limited = (status == 429) ||
                            (rl.has_remaining && rl.remaining == 0 &&
                             status != 200);
        if (rate_limited) {
            if (retry_after > 0) wait_s = retry_after;
            else if (rl.has_reset) wait_s = rl.reset_seconds;
            else wait_s = 1;
        }
        free(body);
        if (rate_limited && attempt < 3) {
            logf("modrinth rate limited status=%d wait=%llu s", status, wait_s);
            // Avoid sleeping twice on the next loop iteration.
            ctx->rate_limit.has_remaining = false;
            sleep_seconds(job, gen, wait_s);
            if (cancelled(job, gen)) {
                set_err(err, err_sz, "Cancelled");
                return false;
            }
            continue;
        }
        if (neterr == HTTP_ERR_POLICY) {
            set_err(err, err_sz, "Blocked Modrinth API URL");
        } else if (status == 429) {
            set_err(err, err_sz, "Modrinth rate limit reached; try again later");
        } else if (status > 0) {
            char msg[160];
            snprintf(msg, sizeof(msg), "Modrinth server HTTP %d", status);
            set_err(err, err_sz, msg);
        } else {
            set_err(err, err_sz, "Network error contacting Modrinth");
        }
        logf("modrinth api: request failed status=%d err=0x%08x",
             status, (unsigned)neterr);
        return false;
    }
    set_err(err, err_sz, "Modrinth rate limit reached; try again later");
    return false;
}

static void fill_installed(ModrinthSnapshot *snap, const ModrinthManifest *m) {
    snap->installed_count = 0;
    if (!m) return;
    for (int i = 0; i < m->count && i < MODRINTH_UI_MAX_INSTALLED; i++) {
        const ModrinthManifestEntry &e = m->entries[i];
        ModrinthUiInstalled &d = snap->installed[snap->installed_count++];
        memset(&d, 0, sizeof(d));
        copy_bounded(d.type, sizeof(d.type), e.type);
        copy_bounded(d.project_id, sizeof(d.project_id), e.project_id);
        copy_bounded(d.title, sizeof(d.title),
                     e.title[0] ? e.title : e.filename);
        copy_bounded(d.version_number, sizeof(d.version_number),
                     e.version_number);
        copy_bounded(d.filename, sizeof(d.filename), e.filename);
        copy_bounded(d.relative_path, sizeof(d.relative_path),
                     e.relative_path);
    }
}

static Wr download_verified(AsyncJob &job, uint64_t gen,
                            ModrinthProjectType type, const ModrinthFile *f,
                            const char *part, char *err, size_t err_sz) {
    if (!f || !modrinth_safe_filename(f->filename, type) ||
        !http_url_modrinth_download_allowed(f->url)) {
        set_err(err, err_sz, "Blocked or invalid Modrinth download file");
        return WR_ERROR;
    }
    for (int attempt = 0; attempt < 3; attempt++) {
        if (cancelled(job, gen)) {
            unlink(part);
            set_err(err, err_sz, "Cancelled");
            return WR_CANCELLED;
        }
        int status = 0, neterr = 0;
        size_t bytes = 0;
        HttpRateLimit rl;
        unsigned long long retry_after = 0;
        http_rate_limit_reset(&rl);
        int rc = http_modrinth_get(f->url, part, &status, &bytes, &neterr,
                                   &rl, &retry_after);
        if (cancelled(job, gen)) {
            unlink(part);
            set_err(err, err_sz, "Cancelled");
            return WR_CANCELLED;
        }
        if (rc == 0 && status >= 200 && status < 300 && bytes > 0 &&
            bytes <= TESSEL_HTTP_MAX_DOWNLOAD_BYTES) {
            break;
        }
        if ((status == 429 || status == 408 || status >= 500) && attempt < 2) {
            unsigned long long wait_s = retry_after;
            if (wait_s == 0 && rl.has_reset) wait_s = rl.reset_seconds;
            if (wait_s == 0) wait_s = 1;
            logf("modrinth download retry status=%d wait=%llu s", status, wait_s);
            sleep_seconds(job, gen, wait_s);
            if (cancelled(job, gen)) {
                unlink(part);
                set_err(err, err_sz, "Cancelled");
                return WR_CANCELLED;
            }
            continue;
        }
        unlink(part);
        if (status > 0) {
            char msg[160];
            snprintf(msg, sizeof(msg), "Modrinth download failed: HTTP %d",
                     status);
            set_err(err, err_sz, msg);
        } else if (neterr == HTTP_ERR_POLICY) {
            set_err(err, err_sz, "Blocked Modrinth download URL");
        } else {
            set_err(err, err_sz, "Modrinth download failed: network error");
        }
        logf("modrinth download: failed status=%d err=0x%08x", status,
             (unsigned)neterr);
        return WR_ERROR;
    }
    g_work.phase = MODRINTH_PHASE_VERIFYING;
    set_work_message("Verifying %s...", f->filename);
    publish_progress();
    CancelCtx cc = {&job, gen};
    char verr[160] = "";
    long long actual = 0;
    if (!modrinth_file_verify(part, f->sha512, f->sha1, f->size, &actual,
                              cancel_cb, &cc, verr, sizeof(verr))) {
        unlink(part);
        if (cancelled(job, gen)) {
            set_err(err, err_sz, "Cancelled");
            return WR_CANCELLED;
        }
        char fmsg[240];
        snprintf(fmsg, sizeof(fmsg),
                 "Hash/size verification failed for %.80s: %s", f->filename,
                 verr[0] ? verr : "verification failed");
        set_err(err, err_sz, fmsg);
        logf("modrinth verify failed: %s (%s)", f->filename,
             verr[0] ? verr : "verification failed");
        return WR_ERROR;
    }
    return WR_OK;
}

static Wr do_refresh(ModrinthJobCtx *ctx, AsyncJob &job, uint64_t gen,
                     char *err, size_t err_sz) {
    (void)job;
    (void)gen;
    char gd[512];
    if (!profile_game_dir_for(ctx->profile_name, ctx->mc_version, gd,
                              sizeof(gd))) {
        set_err(err, err_sz, "Profile game folder path invalid");
        return WR_ERROR;
    }
    bool is_dir = false;
    if (!path_is_existing_dir(gd, &is_dir)) {
        set_err(err, err_sz, "Could not inspect profile folder");
        return WR_ERROR;
    }
    if (!is_dir) {
        g_work.installed_count = 0;
        g_work.phase = MODRINTH_PHASE_REFRESHED;
        set_work_message("No installed Modrinth files");
        return WR_OK;
    }
    char mpath[700];
    if (!modrinth_manifest_path(gd, mpath, sizeof(mpath))) {
        set_err(err, err_sz, "Profile folder path too long");
        return WR_ERROR;
    }
    ModrinthManifest *manifest =
        (ModrinthManifest *)calloc(1, sizeof(ModrinthManifest));
    if (!manifest) {
        set_err(err, err_sz, "Out of memory loading Modrinth manifest");
        return WR_ERROR;
    }
    bool exists = false;
    char merr[160] = "";
    if (!modrinth_manifest_load_file(mpath, manifest, &exists, merr,
                                     sizeof(merr))) {
        free(manifest);
        set_err(err, err_sz,
                merr[0] ? merr : "Could not load Modrinth manifest");
        return WR_ERROR;
    }
    fill_installed(&g_work, manifest);
    int n = manifest->count;
    free(manifest);
    g_work.phase = MODRINTH_PHASE_REFRESHED;
    if (n > 0) set_work_message("Installed Modrinth files: %d", n);
    else set_work_message("No installed Modrinth files");
    return WR_OK;
}

static Wr do_search(ModrinthJobCtx *ctx, AsyncJob &job, uint64_t gen,
                    char *err, size_t err_sz) {
    char url[1600];
    if (!modrinth_build_search_url(ctx->query, ctx->filter, ctx->mc_version,
                                   ctx->is_fabric, MODRINTH_UI_MAX_RESULTS, 0,
                                   url, sizeof(url))) {
        set_err(err, err_sz,
                "Mods and Shaders require a Fabric profile with a valid Minecraft version");
        return WR_ERROR;
    }
    char *body = NULL;
    size_t len = 0;
    if (!modrinth_api_get(job, gen, ctx, url, &body, &len, err, err_sz))
        return cancelled(job, gen) ? WR_CANCELLED : WR_ERROR;
    ModrinthSearchHit *hits = (ModrinthSearchHit *)calloc(
        MODRINTH_MAX_SEARCH_HITS, sizeof(ModrinthSearchHit));
    if (!hits) {
        free(body);
        set_err(err, err_sz, "Out of memory parsing search results");
        return WR_ERROR;
    }
    int n = 0;
    bool ok = modrinth_parse_search(body, len, hits, MODRINTH_MAX_SEARCH_HITS,
                                    &n);
    free(body);
    if (!ok) {
        free(hits);
        set_err(err, err_sz, "Invalid Modrinth search response");
        return WR_ERROR;
    }
    g_work.result_count = 0;
    for (int i = 0; i < n && g_work.result_count < MODRINTH_UI_MAX_RESULTS;
         i++) {
        if (!modrinth_search_hit_client_supported(&hits[i])) continue;
        if (hits[i].project_type[0] &&
            strcmp(hits[i].project_type,
                   modrinth_type_api_name(ctx->filter)) != 0)
            continue;
        ModrinthUiResult &r = g_work.results[g_work.result_count++];
        memset(&r, 0, sizeof(r));
        copy_bounded(r.project_id, sizeof(r.project_id), hits[i].project_id);
        copy_bounded(r.slug, sizeof(r.slug), hits[i].slug);
        copy_bounded(r.title, sizeof(r.title), hits[i].title);
        copy_bounded(r.description, sizeof(r.description),
                     hits[i].description);
        copy_bounded(r.project_type, sizeof(r.project_type),
                     hits[i].project_type);
        r.downloads = hits[i].downloads;
    }
    free(hits);
    g_work.phase = MODRINTH_PHASE_RESULTS;
    if (g_work.result_count > 0)
        set_work_message("Found %d client-side project%s", g_work.result_count,
                         g_work.result_count == 1 ? "" : "s");
    else
        set_work_message("No client-side Modrinth projects found");
    return WR_OK;
}

static Wr do_versions(ModrinthJobCtx *ctx, AsyncJob &job, uint64_t gen,
                      char *err, size_t err_sz) {
    char url[1200];
    if (!modrinth_build_project_versions_url(ctx->project_id, ctx->filter,
                                             ctx->mc_version, ctx->is_fabric,
                                             url, sizeof(url))) {
        set_err(err, err_sz, "Could not build Modrinth version list URL");
        return WR_ERROR;
    }
    char *body = NULL;
    size_t len = 0;
    if (!modrinth_api_get(job, gen, ctx, url, &body, &len, err, err_sz))
        return cancelled(job, gen) ? WR_CANCELLED : WR_ERROR;
    ModrinthVersion *arr = (ModrinthVersion *)calloc(
        MODRINTH_MAX_VERSIONS, sizeof(ModrinthVersion));
    if (!arr) {
        free(body);
        set_err(err, err_sz, "Out of memory parsing version list");
        return WR_ERROR;
    }
    int n = 0;
    bool ok = modrinth_parse_versions(body, len, arr, MODRINTH_MAX_VERSIONS,
                                      &n);
    free(body);
    if (!ok) {
        free(arr);
        set_err(err, err_sz, "Invalid Modrinth version list response");
        return WR_ERROR;
    }
    g_work.version_count = 0;
    for (int i = 0; i < n && g_work.version_count < MODRINTH_UI_MAX_VERSIONS;
         i++) {
        char reason[180] = "";
        if (!modrinth_version_check_compatible(&arr[i], ctx->mc_version,
                                               ctx->filter, ctx->is_fabric,
                                               reason, sizeof(reason))) {
            if (strstr(reason, "environment") != NULL)
                logf("modrinth: rejected version %s (%s) for MC %s: %s",
                     arr[i].project_id, arr[i].id, ctx->mc_version, reason);
            continue;
        }
        ModrinthFile pf;
        bool have_file = modrinth_pick_primary_file(&arr[i], &pf);
        ModrinthUiVersion &v = g_work.versions[g_work.version_count++];
        memset(&v, 0, sizeof(v));
        copy_bounded(v.version_id, sizeof(v.version_id), arr[i].id);
        copy_bounded(v.version_number, sizeof(v.version_number),
                     arr[i].version_number[0] ? arr[i].version_number
                                              : arr[i].id);
        copy_bounded(v.version_type, sizeof(v.version_type),
                     arr[i].version_type);
        copy_bounded(v.date_published, sizeof(v.date_published),
                     arr[i].date_published);
        if (have_file) {
            copy_bounded(v.filename, sizeof(v.filename), pf.filename);
            v.size = pf.size;
        }
    }
    free(arr);
    g_work.phase = MODRINTH_PHASE_VERSIONS_READY;
    if (g_work.version_count > 0)
        set_work_message("%d compatible version%s for Minecraft %s",
                         g_work.version_count,
                         g_work.version_count == 1 ? "" : "s",
                         ctx->mc_version);
    else
        set_work_message("No compatible versions for this profile");
    return WR_OK;
}

static bool fetch_version_cb(const char *version_id, ModrinthVersion *out,
                             void *vctx, char *err, size_t err_sz) {
    FetchCtx *fc = (FetchCtx *)vctx;
    if (!fc || !fc->job || !fc->mctx || !out) {
        set_err(err, err_sz, "Invalid version fetch context");
        return false;
    }
    if (cancelled(*fc->job, fc->gen)) {
        set_err(err, err_sz, "Cancelled");
        return false;
    }
    char url[512];
    if (!modrinth_build_version_url(version_id, url, sizeof(url))) {
        set_err(err, err_sz, "Invalid Modrinth version ID");
        return false;
    }
    char *body = NULL;
    size_t len = 0;
    if (!modrinth_api_get(*fc->job, fc->gen, fc->mctx, url, &body, &len, err,
                          err_sz))
        return false;
    bool ok = modrinth_parse_version(body, len, out);
    free(body);
    if (!ok) {
        set_err(err, err_sz,
                "Invalid Modrinth version response (malformed or overlong field)");
        logf("modrinth: invalid version response id=%s (malformed or overlong field)",
             version_id);
        return false;
    }
    if (out->environment[0] &&
        !modrinth_environment_client_supported(out->environment)) {
        logf("modrinth: environment value '%s' is not client-supported (version %s project %s)",
             out->environment, out->id, out->project_id);
    }
    return true;
}

static bool fetch_project_versions_cb(const char *project_id,
                                      ModrinthVersion *out, int max,
                                      int *count, void *vctx, char *err,
                                      size_t err_sz) {
    FetchCtx *fc = (FetchCtx *)vctx;
    if (!fc || !fc->job || !fc->mctx || !out || !count || max <= 0) {
        set_err(err, err_sz, "Invalid project version fetch context");
        return false;
    }
    if (count) *count = 0;
    if (cancelled(*fc->job, fc->gen)) {
        set_err(err, err_sz, "Cancelled");
        return false;
    }
    ModrinthProjectType dep_type =
        fc->mctx->filter == MODRINTH_TYPE_RESOURCEPACK
            ? MODRINTH_TYPE_RESOURCEPACK
            : MODRINTH_TYPE_MOD;
    char url[1200];
    if (!modrinth_build_project_versions_url(project_id, dep_type,
                                             fc->mctx->mc_version,
                                             fc->mctx->is_fabric, url,
                                             sizeof(url))) {
        set_err(err, err_sz, "Invalid Modrinth project ID");
        return false;
    }
    char *body = NULL;
    size_t len = 0;
    if (!modrinth_api_get(*fc->job, fc->gen, fc->mctx, url, &body, &len, err,
                          err_sz))
        return false;
    bool ok = modrinth_parse_versions(body, len, out, max, count);
    free(body);
    if (!ok) set_err(err, err_sz, "Invalid Modrinth version list response");
    return ok;
}

struct InstallPlanItem {
    ModrinthProjectType type;
    ModrinthVersion version;
    ModrinthFile file;
    char slug[64];
    char title[128];
    char relative_path[300];
    char dir_path[700];
    char target[1000];
    char part[1030];
    bool already;
    bool committed;
    bool adopt_user_file;
    bool replace_existing_target;
    bool replace_old_file;
    bool backup_moved;
    char replace_old_path[1100];
    char backup_path[1150];
};

static int plan_find_path(const InstallPlanItem *plan, int n,
                          const char *relative_path) {
    for (int i = 0; i < n; i++)
        if (strcmp(plan[i].relative_path, relative_path) == 0) return i;
    return -1;
}

static bool fetch_pinned_version_cb(const char *version_id,
                                    const char *project_id,
                                    const char *version_number,
                                    AsyncJob &job, uint64_t gen,
                                    FetchCtx *fc, ModrinthVersion *out,
                                    char *err, size_t err_sz) {
    if (!fc || !out) {
        set_err(err, err_sz, "Invalid pinned version fetch context");
        return false;
    }
    if (!fetch_version_cb(version_id, out, fc, err, err_sz)) return false;
    if (cancelled(job, gen)) {
        set_err(err, err_sz, "Cancelled");
        return false;
    }
    char reason[180] = "";
    if (!modrinth_version_check_pin(out, project_id, version_id,
                                    version_number, fc->mctx->mc_version,
                                    reason, sizeof(reason))) {
        char msg[200];
        snprintf(msg, sizeof(msg),
                 "Pinned Modrinth check failed for %s (%s): %s", project_id,
                 version_id,
                 reason[0] ? reason : "validation failed");
        set_err(err, err_sz, msg);
        logf("modrinth sodium+iris: pinned validation failed project=%s version=%s reason=%s got=%s/%s/%s mc=%s env=%s loaders=%s size=%lld",
             project_id, version_id,
             reason[0] ? reason : "validation failed", out->id,
             out->project_id, out->version_number, fc->mctx->mc_version,
             out->environment[0] ? out->environment : "(empty)",
             out->n_loaders > 0 ? out->loaders[0] : "(none)",
             out->n_files > 0 ? out->files[0].size : 0LL);
        return false;
    }
    return true;
}

static void pinned_source_meta(const char *project_id, char *slug,
                               size_t slug_sz, char *title, size_t title_sz) {
    if (slug && slug_sz) slug[0] = '\0';
    if (title && title_sz) title[0] = '\0';
    if (project_id &&
        strcmp(project_id, SODIUM_IRIS_FABRIC_API_PROJECT_ID) == 0) {
        copy_bounded(slug, slug_sz, SODIUM_IRIS_FABRIC_API_SLUG);
        copy_bounded(title, title_sz, SODIUM_IRIS_FABRIC_API_TITLE);
    } else if (project_id &&
               strcmp(project_id, SODIUM_IRIS_SODIUM_PROJECT_ID) == 0) {
        copy_bounded(slug, slug_sz, SODIUM_IRIS_SODIUM_SLUG);
        copy_bounded(title, title_sz, SODIUM_IRIS_SODIUM_TITLE);
    } else if (project_id &&
               strcmp(project_id, SODIUM_IRIS_IRIS_PROJECT_ID) == 0) {
        copy_bounded(slug, slug_sz, SODIUM_IRIS_IRIS_SLUG);
        copy_bounded(title, title_sz, SODIUM_IRIS_IRIS_TITLE);
    }
}

// Returns the number of Fabric API jars already present in mods_dir (0, 1 or
// more than 1). Existing files are never removed or overwritten; a single
// existing Fabric API jar (for example from Profiles -> Install Fabric API) is
// kept and the pinned one-tap install skips downloading another Fabric API.
static int existing_fabric_api_jar_count(const char *mods_dir,
                                         char *first_name,
                                         size_t first_name_sz, char *err,
                                         size_t err_sz) {
    if (first_name && first_name_sz) first_name[0] = '\0';
    DIR *d = opendir(mods_dir);
    if (!d) {
        set_err(err, err_sz, "Could not read profile mods folder");
        return -1;
    }
    int count = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!e->d_name[0] || strcmp(e->d_name, ".") == 0 ||
            strcmp(e->d_name, "..") == 0)
            continue;
        if (sodium_iris_jar_kind(e->d_name) != SODIUM_IRIS_JAR_FABRIC_API)
            continue;
        char full[900];
        if (snprintf(full, sizeof(full), "%s/%s", mods_dir, e->d_name) >=
            (int)sizeof(full))
            continue;
        unsigned short mode = 0;
        if (tessel_lstat_mode(full, &mode) && S_ISDIR((mode_t)mode))
            continue;
        if (count == 0 && first_name && first_name_sz) {
            snprintf(first_name, first_name_sz, "%s", e->d_name);
        }
        count++;
    }
    closedir(d);
    return count;
}

// Refuses to install beside an existing user jar of Sodium, Iris or Fabric API
// under any filename other than the pinned destination. Existing files are
// never deleted or overwritten. When the caller is intentionally keeping an
// already-installed Fabric API jar (installed from the profile page), that one
// managed Fabric API jar is allowed instead of being reported as a conflict.
static bool pinned_jar_conflict_check(const char *mods_dir,
                                      const InstallPlanItem *plan,
                                      int plan_count,
                                      bool keep_existing_fabric_api,
                                      char *err, size_t err_sz) {
    DIR *d = opendir(mods_dir);
    if (!d) {
        set_err(err, err_sz, "Could not read profile mods folder");
        return false;
    }
    bool ok = true;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!e->d_name[0] || strcmp(e->d_name, ".") == 0 ||
            strcmp(e->d_name, "..") == 0)
            continue;
        SodiumIrisJarKind kind = sodium_iris_jar_kind(e->d_name);
        if (kind == SODIUM_IRIS_JAR_NONE) continue;
        if (kind == SODIUM_IRIS_JAR_FABRIC_API && keep_existing_fabric_api)
            continue;
        char full[900];
        if (snprintf(full, sizeof(full), "%s/%s", mods_dir, e->d_name) >=
            (int)sizeof(full)) {
            set_err(err, err_sz, "Profile mods folder path too long");
            ok = false;
            break;
        }
        unsigned short mode = 0;
        if (tessel_lstat_mode(full, &mode) && S_ISDIR((mode_t)mode))
            continue;
        bool planned = false;
        for (int i = 0; i < plan_count; i++) {
            if (strcmp(plan[i].file.filename, e->d_name) == 0) {
                planned = true;
                break;
            }
        }
        if (planned) continue;
        char msg[240];
        snprintf(msg, sizeof(msg),
                 "Another %s jar is already in mods: %.100s. Remove it first.",
                 sodium_iris_jar_kind_label(kind), e->d_name);
        set_err(err, err_sz, msg);
        logf("modrinth sodium+iris: conflict mods/%s kind=%s",
             e->d_name, sodium_iris_jar_kind_label(kind));
        ok = false;
        break;
    }
    closedir(d);
    return ok;
}

static SodiumIrisJarKind managed_jar_kind_for_project(
    const char *project_id) {
    if (!project_id) return SODIUM_IRIS_JAR_NONE;
    if (strcmp(project_id, SODIUM_IRIS_FABRIC_API_PROJECT_ID) == 0)
        return SODIUM_IRIS_JAR_FABRIC_API;
    if (strcmp(project_id, SODIUM_IRIS_SODIUM_PROJECT_ID) == 0)
        return SODIUM_IRIS_JAR_SODIUM;
    if (strcmp(project_id, SODIUM_IRIS_IRIS_PROJECT_ID) == 0)
        return SODIUM_IRIS_JAR_IRIS;
    return SODIUM_IRIS_JAR_NONE;
}

// Best-effort mod-family prefix: filename text up to the first '-'/'_' token
// that starts with a digit. Examples: "fabric-api-0.170.1+26.4.1.jar" ->
// "fabric-api-", "BiomesOPlenty-fabric-26.4.1-26.3.0.0.34.jar" ->
// "BiomesOPlenty-fabric-". Used only to ask about an existing different
// filename in the same profile instead of silently adding a duplicate.
static bool modrinth_filename_family(const char *filename, char *out,
                                     size_t out_sz) {
    if (!filename || !filename[0] || !out || out_sz < 2) return false;
    size_t n = strlen(filename);
    for (size_t i = 0; i < n;) {
        size_t start = i;
        while (i < n && filename[i] != '-' && filename[i] != '_') i++;
        size_t toklen = i - start;
        if (toklen > 0 && filename[start] >= '0' &&
            filename[start] <= '9') {
            if (start < 3 || start >= out_sz) return false;
            memcpy(out, filename, start);
            out[start] = '\0';
            return true;
        }
        if (i < n) i++;
    }
    return false;
}

static bool plan_has_filename(const InstallPlanItem *plan, int plan_count,
                              const char *filename) {
    for (int i = 0; i < plan_count; i++)
        if (strcmp(plan[i].file.filename, filename) == 0) return true;
    return false;
}

static void add_work_note(const char *fmt, ...)
    __attribute__((format(printf, 1, 2)));
static void add_work_note(const char *fmt, ...) {
    if (g_work.warning_count >= MODRINTH_UI_WARNINGS) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_work.warnings[g_work.warning_count],
              sizeof(g_work.warnings[g_work.warning_count]), fmt, ap);
    va_end(ap);
    g_work.warning_count++;
}

static bool dependency_requires_exact_version(const ModrinthResolvedSet *set,
                                               const ModrinthVersion *target) {
    if (!set || !target || !target->project_id[0]) return false;
    for (int i = 0; i < set->count; i++) {
        const ModrinthVersion &v = set->items[i];
        for (int d = 0; d < v.n_deps; d++) {
            const ModrinthDependency &dep = v.deps[d];
            if (strcmp(dep.dependency_type, "required") != 0) continue;
            if (!dep.version_id[0]) continue;
            if (dep.project_id[0]) {
                if (strcmp(dep.project_id, target->project_id) == 0)
                    return true;
            } else if (strcmp(dep.version_id, target->id) == 0) {
                return true;
            }
        }
    }
    return false;
}

static int manifest_find_project(const ModrinthManifest *manifest,
                                 const char *type_api,
                                 const char *project_id) {
    if (!manifest || !type_api || !project_id) return -1;
    for (int i = 0; i < manifest->count; i++) {
        if (strcmp(manifest->entries[i].type, type_api) == 0 &&
            strcmp(manifest->entries[i].project_id, project_id) == 0)
            return i;
    }
    return -1;
}

static int manifest_find_other_project_entry(
    const ModrinthManifest *manifest, const char *type_api,
    const char *project_id, const char *relative_path) {
    if (!manifest || !type_api || !project_id || !relative_path) return -1;
    for (int i = 0; i < manifest->count; i++) {
        if (strcmp(manifest->entries[i].type, type_api) == 0 &&
            strcmp(manifest->entries[i].project_id, project_id) == 0 &&
            strcmp(manifest->entries[i].relative_path, relative_path) != 0)
            return i;
    }
    return -1;
}

static bool manifest_entry_path(const char *game_dir,
                                const ModrinthManifestEntry *e, char *out,
                                size_t out_sz) {
    if (!game_dir || !e || !out || out_sz == 0) return false;
    ModrinthProjectType type;
    if (!modrinth_type_from_label(e->type, &type)) return false;
    char dir[700];
    char derr[160] = "";
    if (!modrinth_game_subdir(game_dir, modrinth_type_dir(type), false, dir,
                              sizeof(dir), derr, sizeof(derr)))
        return false;
    int n = snprintf(out, out_sz, "%s/%s", dir, e->filename);
    return n > 0 && (size_t)n < out_sz;
}

static bool manifest_entry_file_regular(const char *game_dir,
                                        const ModrinthManifestEntry *e,
                                        char *path, size_t path_sz,
                                        bool *exists) {
    if (exists) *exists = false;
    if (!path || path_sz == 0) return false;
    path[0] = '\0';
    if (!manifest_entry_path(game_dir, e, path, path_sz)) return false;
    unsigned short mode = 0;
    if (!tessel_lstat_mode(path, &mode)) return errno == ENOENT;
    if (!S_ISREG((mode_t)mode)) return false;
    if (exists) *exists = true;
    return true;
}

static Wr ask_replace_tessel_file(const char *old_name, const char *new_name,
                                  const char *project, char *err,
                                  size_t err_sz) {
    char msg[256];
    if (old_name && new_name && strcmp(old_name, new_name) != 0) {
        snprintf(msg, sizeof(msg),
                 "Newer %s required: replace Tessel-installed %.90s with %.90s? Press Cross to replace or Circle to cancel.",
                 project && project[0] ? project : "file", old_name, new_name);
    } else {
        snprintf(msg, sizeof(msg),
                 "Newer %s required: replace Tessel-installed %.120s? Press Cross to replace or Circle to cancel.",
                 project && project[0] ? project : "file",
                 old_name ? old_name : "file");
    }
    set_err(err, err_sz, msg);
    return WR_CONFIRM_REPLACE;
}

static bool plan_is_scheduled_old_replacement(const InstallPlanItem *plan,
                                              int plan_count,
                                              const char *full_path) {
    if (!full_path) return false;
    for (int i = 0; i < plan_count; i++) {
        if (plan[i].replace_old_file &&
            strcmp(plan[i].replace_old_path, full_path) == 0)
            return true;
    }
    return false;
}

// Finds an existing regular file in dir that appears to be another version of
// the planned mod/dependency under a different filename. Never deletes or
// overwrites anything; caller only reports the named conflict.
static bool find_other_mod_version_file(const InstallPlanItem *plan,
                                        int plan_count,
                                        const InstallPlanItem *item,
                                        char *other, size_t other_sz) {
    if (!item || !other || other_sz == 0) return false;
    other[0] = '\0';
    SodiumIrisJarKind known =
        managed_jar_kind_for_project(item->version.project_id);
    char planned_family[256] = "";
    bool have_family = false;
    if (known == SODIUM_IRIS_JAR_NONE) {
        have_family = modrinth_filename_family(item->file.filename,
                                                planned_family,
                                                sizeof(planned_family));
    }
    DIR *d = opendir(item->dir_path);
    if (!d) return false;
    bool found = false;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!e->d_name[0] || strcmp(e->d_name, ".") == 0 ||
            strcmp(e->d_name, "..") == 0)
            continue;
        if (strcmp(e->d_name, item->file.filename) == 0) continue;
        if (plan_has_filename(plan, plan_count, e->d_name)) continue;
        char full[1100];
        if (snprintf(full, sizeof(full), "%s/%s", item->dir_path,
                     e->d_name) >= (int)sizeof(full))
            continue;
        unsigned short mode = 0;
        if (!tessel_lstat_mode(full, &mode) ||
            !S_ISREG((mode_t)mode))
            continue;
        if (plan_is_scheduled_old_replacement(plan, plan_count, full))
            continue;
        bool match = false;
        if (known != SODIUM_IRIS_JAR_NONE) {
            match = sodium_iris_jar_kind(e->d_name) == known;
        } else if (have_family) {
            char family[256] = "";
            if (modrinth_filename_family(e->d_name, family,
                                         sizeof(family)) &&
                strcmp(family, planned_family) == 0)
                match = true;
        }
        if (match) {
            copy_bounded(other, other_sz, e->d_name);
            found = true;
            break;
        }
    }
    closedir(d);
    return found;
}

static bool fill_manifest_entry_from_plan(const InstallPlanItem *it,
                                          long long installed_utc,
                                          ModrinthManifestEntry *e) {
    if (!it || !e) return false;
    memset(e, 0, sizeof(*e));
    copy_bounded(e->type, sizeof(e->type),
                 modrinth_type_api_name(it->type));
    copy_bounded(e->project_id, sizeof(e->project_id),
                 it->version.project_id);
    copy_bounded(e->slug, sizeof(e->slug), it->slug);
    copy_bounded(e->title, sizeof(e->title),
                 it->title[0] ? it->title : it->version.project_id);
    copy_bounded(e->version_id, sizeof(e->version_id), it->version.id);
    copy_bounded(e->version_number, sizeof(e->version_number),
                 it->version.version_number[0] ? it->version.version_number
                                               : it->version.id);
    copy_bounded(e->relative_path, sizeof(e->relative_path),
                 it->relative_path);
    copy_bounded(e->filename, sizeof(e->filename), it->file.filename);
    copy_bounded(e->sha512, sizeof(e->sha512), it->file.sha512);
    copy_bounded(e->sha1, sizeof(e->sha1), it->file.sha1);
    e->size = it->file.size;
    e->installed_utc = installed_utc;
    e->user_file = it->adopt_user_file;
    return modrinth_manifest_entry_validate(e);
}

static void rollback_plan_files(InstallPlanItem *plan, int plan_count) {
    if (!plan) return;
    for (int i = 0; i < plan_count; i++) {
        InstallPlanItem &it = plan[i];
        if (it.committed) {
            unlink(it.target);
            it.committed = false;
        }
        if (it.backup_moved) {
            if (rename(it.backup_path, it.target) != 0)
                unlink(it.backup_path);
            it.backup_moved = false;
        }
        if (!it.already) unlink(it.part);
    }
}

static Wr do_install(ModrinthJobCtx *ctx, AsyncJob &job, uint64_t gen,
                     char *err, size_t err_sz) {
    Wr result = WR_ERROR;
    ModrinthVersion *root =
        (ModrinthVersion *)calloc(1, sizeof(ModrinthVersion));
    ModrinthVersion *pin_api =
        (ModrinthVersion *)calloc(1, sizeof(ModrinthVersion));
    ModrinthVersion *pin_sodium =
        (ModrinthVersion *)calloc(1, sizeof(ModrinthVersion));
    ModrinthVersion *pin_iris =
        (ModrinthVersion *)calloc(1, sizeof(ModrinthVersion));
    ModrinthVersion *combined = (ModrinthVersion *)calloc(
        MODRINTH_MAX_RESOLVED_VERSIONS + 2, sizeof(ModrinthVersion));
    ModrinthProjectType *combined_types = (ModrinthProjectType *)calloc(
        MODRINTH_MAX_RESOLVED_VERSIONS + 2, sizeof(ModrinthProjectType));
    ModrinthResolvedSet *set =
        (ModrinthResolvedSet *)calloc(1, sizeof(ModrinthResolvedSet));
    ModrinthManifest *manifest =
        (ModrinthManifest *)calloc(1, sizeof(ModrinthManifest));
    InstallPlanItem *plan = (InstallPlanItem *)calloc(
        MODRINTH_MAX_RESOLVED_VERSIONS + 2, sizeof(InstallPlanItem));
    const ModrinthVersion *install_versions = NULL;
    const ModrinthProjectType *install_types = NULL;
    int install_count = 0;
    const SodiumIrisPinned *pin = NULL;
    bool pinned = (ctx->op == MR_OP_SODIUM_IRIS);
    char mods_dir[700] = "";
    char shader_dir[700] = "";
    char gd[512];
    char mpath[700];
    char merr[160];
    bool manifest_exists = false;
    bool keep_existing_fabric_api = false;
    char existing_fabric_api[256] = "";
    int plan_count = 0;
    int to_download = 0;
    int new_manifest_entries = 0;
    int existing_manifest_entries = 0;
    unsigned long long total_bytes = 0;
    int downloaded_count = 0;
    bool commit_cancelled = false;
    time_t now = 0;
    long long installed_utc = 0;
    FetchCtx fc;
    if (!root || !set || !manifest || !plan ||
        (pinned && (!pin_api || !pin_sodium || !pin_iris || !combined ||
                    !combined_types))) {
        set_err(err, err_sz, "Out of memory preparing Modrinth install");
        goto cleanup;
    }
    if (cancelled(job, gen)) {
        result = WR_CANCELLED;
        set_err(err, err_sz, "Cancelled");
        goto cleanup;
    }
    g_work.phase = MODRINTH_PHASE_RESOLVING;
    fc.job = &job;
    fc.gen = gen;
    fc.mctx = ctx;
    if (pinned) {
        if (!ctx->is_fabric) {
            set_err(err, err_sz, "Sodium + Iris requires a Fabric profile");
            goto cleanup;
        }
        pin = sodium_iris_pin(ctx->mc_version);
        if (!pin) {
            set_err(err, err_sz,
                    "Not supported: no pinned Sodium + Iris build for this Minecraft version");
            goto cleanup;
        }
        set_work_message("Verifying pinned Fabric API, Sodium and Iris...");
        publish_progress();
        if (!fetch_pinned_version_cb(pin->fabric_api_version_id,
                                     SODIUM_IRIS_FABRIC_API_PROJECT_ID,
                                     pin->fabric_api_version_number, job, gen,
                                     &fc, pin_api, err, err_sz) ||
            !fetch_pinned_version_cb(pin->sodium_version_id,
                                     SODIUM_IRIS_SODIUM_PROJECT_ID,
                                     pin->sodium_version_number, job, gen, &fc,
                                     pin_sodium, err, err_sz) ||
            !fetch_pinned_version_cb(pin->iris_version_id,
                                     SODIUM_IRIS_IRIS_PROJECT_ID,
                                     pin->iris_version_number, job, gen, &fc,
                                     pin_iris, err, err_sz)) {
            result = cancelled(job, gen) ? WR_CANCELLED : WR_ERROR;
            goto cleanup;
        }
        if (cancelled(job, gen)) {
            result = WR_CANCELLED;
            set_err(err, err_sz, "Cancelled");
            goto cleanup;
        }
        // Resolve Iris's required Sodium dependency through the existing
        // installer, pinned to the audited Sodium version so stale Modrinth
        // dependency pins (e.g. 1.20.1) cannot install a different Sodium.
        (void)modrinth_pin_required_dependency(
            pin_iris, SODIUM_IRIS_SODIUM_PROJECT_ID, pin->sodium_version_id);
        if (pin_iris->n_deps > 0) {
            set_work_message("Resolving required dependencies...");
            publish_progress();
        }
        if (!modrinth_resolve_dependencies(
                pin_iris, ctx->mc_version, MODRINTH_TYPE_MOD, true,
                fetch_version_cb, fetch_project_versions_cb, &fc, set, err,
                err_sz)) {
            result = cancelled(job, gen) ? WR_CANCELLED : WR_ERROR;
            goto cleanup;
        }
        bool have_sodium = false;
        bool have_iris = false;
        combined_types[0] = MODRINTH_TYPE_MOD;
        combined[0] = *pin_api;
        install_count = 1;
        for (int i = 0; i < set->count; i++) {
            const ModrinthVersion *v = &set->items[i];
            if (strcmp(v->project_id, SODIUM_IRIS_FABRIC_API_PROJECT_ID) == 0)
                continue; // already first
            if (strcmp(v->project_id, SODIUM_IRIS_SODIUM_PROJECT_ID) == 0) {
                if (strcmp(v->id, pin->sodium_version_id) != 0 ||
                    strcmp(v->version_number, pin->sodium_version_number) != 0) {
                    set_err(err, err_sz,
                            "Dependency resolver selected an unexpected Sodium version");
                    goto cleanup;
                }
                if (have_sodium) continue;
                have_sodium = true;
            } else if (strcmp(v->project_id,
                              SODIUM_IRIS_IRIS_PROJECT_ID) == 0) {
                if (strcmp(v->id, pin->iris_version_id) != 0 ||
                    strcmp(v->version_number, pin->iris_version_number) != 0) {
                    set_err(err, err_sz,
                            "Dependency resolver selected an unexpected Iris version");
                    goto cleanup;
                }
                if (have_iris) continue;
                have_iris = true;
            }
            if (install_count >= MODRINTH_MAX_RESOLVED_VERSIONS) {
                set_err(err, err_sz, "Too many files for pinned install");
                goto cleanup;
            }
            combined[install_count] = *v;
            combined_types[install_count] = MODRINTH_TYPE_MOD;
            install_count++;
        }
        if (!have_iris) {
            if (install_count >= MODRINTH_MAX_RESOLVED_VERSIONS) {
                set_err(err, err_sz, "Too many files for pinned install");
                goto cleanup;
            }
            combined[install_count] = *pin_iris;
            combined_types[install_count] = MODRINTH_TYPE_MOD;
            install_count++;
        }
        if (!have_sodium) {
            if (install_count >= MODRINTH_MAX_RESOLVED_VERSIONS) {
                set_err(err, err_sz, "Too many files for pinned install");
                goto cleanup;
            }
            combined[install_count] = *pin_sodium;
            combined_types[install_count] = MODRINTH_TYPE_MOD;
            install_count++;
        }
        install_versions = combined;
        install_types = combined_types;
        copy_bounded(g_work.version_number, sizeof(g_work.version_number),
                     pin->iris_display);
    } else {
        set_work_message("Fetching version details...");
        publish_progress();
        if (!fetch_version_cb(ctx->version_id, root, &fc, err, err_sz)) {
            result = cancelled(job, gen) ? WR_CANCELLED : WR_ERROR;
            goto cleanup;
        }
        if (cancelled(job, gen)) {
            result = WR_CANCELLED;
            set_err(err, err_sz, "Cancelled");
            goto cleanup;
        }
        if (ctx->project_id[0] &&
            strcmp(root->project_id, ctx->project_id) != 0) {
            set_err(err, err_sz, "Version does not belong to selected project");
            goto cleanup;
        }
        char reason[180] = "";
        if (!modrinth_version_check_compatible(root, ctx->mc_version,
                                               ctx->filter, ctx->is_fabric,
                                               reason, sizeof(reason))) {
            char msg[200];
            snprintf(msg, sizeof(msg),
                     "Selected version is not compatible: %s",
                     reason[0] ? reason : "validation failed");
            set_err(err, err_sz, msg);
            logf("modrinth: install version rejected project=%s version=%s mc=%s reason=%s",
                 ctx->project_id, ctx->version_id, ctx->mc_version,
                 reason[0] ? reason : "validation failed");
            goto cleanup;
        }
        copy_bounded(g_work.version_number, sizeof(g_work.version_number),
                     root->version_number[0] ? root->version_number : root->id);
        if (root->n_deps > 0) {
            set_work_message("Resolving required dependencies...");
            publish_progress();
        }
        if (!modrinth_resolve_dependencies(root, ctx->mc_version, ctx->filter,
                                           ctx->is_fabric, fetch_version_cb,
                                           fetch_project_versions_cb, &fc,
                                           set, err, err_sz)) {
            result = cancelled(job, gen) ? WR_CANCELLED : WR_ERROR;
            goto cleanup;
        }
        install_versions = set->items;
        install_types = set->types;
        install_count = set->count;
    }
    g_work.warning_count =
        set->warning_count < MODRINTH_UI_WARNINGS
            ? set->warning_count
            : MODRINTH_UI_WARNINGS;
    for (int w = 0; w < g_work.warning_count; w++)
        copy_bounded(g_work.warnings[w], sizeof(g_work.warnings[w]),
                     set->warnings[w]);
    if (cancelled(job, gen)) {
        result = WR_CANCELLED;
        set_err(err, err_sz, "Cancelled");
        goto cleanup;
    }
    if (!profile_game_dir_for(ctx->profile_name, ctx->mc_version, gd,
                              sizeof(gd))) {
        set_err(err, err_sz, "Profile game folder path invalid");
        goto cleanup;
    }
    if (!profile_perms_ensure_dir("/data/tessel", gd, NULL, err, err_sz))
        goto cleanup;
    if (pinned) {
        if (!modrinth_game_subdir(gd, "shaderpacks", true, shader_dir,
                                  sizeof(shader_dir), err, err_sz))
            goto cleanup;
        if (!modrinth_game_subdir(gd, "mods", true, mods_dir,
                                  sizeof(mods_dir), err, err_sz))
            goto cleanup;
        int existing_api = existing_fabric_api_jar_count(
            mods_dir, existing_fabric_api, sizeof(existing_fabric_api), err,
            err_sz);
        if (existing_api < 0) goto cleanup;
        if (existing_api > 1) {
            set_err(err, err_sz,
                    "Multiple Fabric API jars are already in mods; keep only one.");
            logf("modrinth sodium+iris: multiple existing Fabric API jars in mods (%d)",
                 existing_api);
            goto cleanup;
        }
        if (existing_api == 1) {
            keep_existing_fabric_api = true;
            logf("modrinth sodium+iris: keeping existing Fabric API mods/%s",
                 existing_fabric_api);
        }
    }
    if (!modrinth_manifest_path(gd, mpath, sizeof(mpath))) {
        set_err(err, err_sz, "Profile folder path too long");
        goto cleanup;
    }
    manifest_exists = false;
    merr[0] = '\0';
    if (!modrinth_manifest_load_file(mpath, manifest, &manifest_exists, merr,
                                     sizeof(merr))) {
        set_err(err, err_sz,
                merr[0] ? merr : "Could not load Modrinth manifest");
        goto cleanup;
    }
    (void)manifest_exists;

    // For a required dependency without an exact version, keep an already
    // installed compatible Tessel-installed version instead of downloading
    // the newest one. User-added files are never auto-managed.
    if (!pinned) {
        for (int i = 1; i < install_count; i++) {
            if (cancelled(job, gen)) {
                result = WR_CANCELLED;
                set_err(err, err_sz, "Cancelled");
                goto cleanup;
            }
            ModrinthVersion *selected = &set->items[i];
            if (dependency_requires_exact_version(set, selected)) continue;
            ModrinthProjectType dtype = set->types[i];
            int mi = manifest_find_project(manifest,
                                           modrinth_type_api_name(dtype),
                                           selected->project_id);
            if (mi < 0) continue;
            const ModrinthManifestEntry me = manifest->entries[mi];
            if (me.user_file) continue;
            if (strcmp(me.version_id, selected->id) == 0) continue;
            char existing_path[1100] = "";
            bool existing_exists = false;
            if (!manifest_entry_file_regular(gd, &me, existing_path,
                                             sizeof(existing_path),
                                             &existing_exists) ||
                !existing_exists)
                continue;
            ModrinthVersion cand;
            memset(&cand, 0, sizeof(cand));
            char ferr[160] = "";
            if (!fetch_version_cb(me.version_id, &cand, &fc, ferr,
                                  sizeof(ferr))) {
                logf("modrinth: could not verify existing dependency %s version=%s: %s",
                     me.project_id, me.version_id,
                     ferr[0] ? ferr : "fetch failed");
                continue;
            }
            if (strcmp(cand.project_id, selected->project_id) != 0) continue;
            if (!modrinth_version_compatible(&cand, ctx->mc_version, dtype,
                                             ctx->is_fabric))
                continue;
            if (cand.environment[0] &&
                !modrinth_environment_client_supported(cand.environment))
                continue;
            ModrinthFile cf;
            if (!modrinth_pick_primary_file(&cand, &cf) ||
                strcmp(cf.filename, me.filename) != 0 ||
                strcmp(cf.sha512, me.sha512) != 0 || cf.size != me.size ||
                (me.sha1[0] && strcmp(cf.sha1, me.sha1) != 0))
                continue;
            *selected = cand;
            const char *label = me.title[0] ? me.title : me.filename;
            add_work_note("Kept existing %s %s (compatible).", label,
                          me.version_number);
            logf("modrinth: keeping existing %s file=%s version=%s for unpinned dependency of %s",
                 label, me.filename, me.version_number,
                 ctx->title[0] ? ctx->title : ctx->slug);
        }
    }

    // Preflight every file before downloading anything. An identical existing
    // file (same SHA-512/size) counts as already installed and is adopted as a
    // user-owned entry (never deleted). A different version at the same path,
    // or the same project/dependency under another filename, is refused with
    // the conflicting filename named so the user can remove/rename it first.
    existing_manifest_entries = manifest->count;
    for (int i = 0; i < install_count; i++) {
        if (cancelled(job, gen)) {
            result = WR_CANCELLED;
            set_err(err, err_sz, "Cancelled");
            goto cleanup;
        }
        const ModrinthVersion *v = &install_versions[i];
        if (pinned && keep_existing_fabric_api &&
            strcmp(v->project_id, SODIUM_IRIS_FABRIC_API_PROJECT_ID) == 0) {
            continue;
        }
        ModrinthProjectType type = install_types[i];
        ModrinthFile pf;
        if (!modrinth_pick_primary_file(v, &pf)) {
            set_err(err, err_sz,
                    "Selected version has no unambiguous primary file");
            goto cleanup;
        }
        if (!modrinth_safe_filename(pf.filename, type) ||
            !http_url_modrinth_download_allowed(pf.url) ||
            !modrinth_hex_valid(pf.sha512, 128) || pf.size <= 0 ||
            (unsigned long long)pf.size > TESSEL_HTTP_MAX_DOWNLOAD_BYTES) {
            set_err(err, err_sz, "Modrinth file metadata failed validation");
            goto cleanup;
        }
        InstallPlanItem &it = plan[plan_count];
        memset(&it, 0, sizeof(it));
        it.type = type;
        it.version = *v;
        it.file = pf;
        if (pinned) {
            pinned_source_meta(v->project_id, it.slug, sizeof(it.slug),
                               it.title, sizeof(it.title));
        } else {
            bool is_root = v->id[0] &&
                           strcmp(v->id, ctx->version_id) == 0;
            copy_bounded(it.slug, sizeof(it.slug),
                         is_root ? ctx->slug : "");
            copy_bounded(it.title, sizeof(it.title),
                         is_root && ctx->title[0] ? ctx->title : "");
        }
        if (snprintf(it.relative_path, sizeof(it.relative_path), "%s/%s",
                     modrinth_type_dir(type), pf.filename) >=
            (int)sizeof(it.relative_path)) {
            set_err(err, err_sz, "Modrinth destination filename too long");
            goto cleanup;
        }
        if (plan_find_path(plan, plan_count, it.relative_path) >= 0) {
            set_err(err, err_sz, "Multiple projects use the same filename");
            goto cleanup;
        }
        char derr[160] = "";
        if (!modrinth_game_subdir(gd, modrinth_type_dir(type), true,
                                  it.dir_path, sizeof(it.dir_path), derr,
                                  sizeof(derr))) {
            set_err(err, err_sz,
                    derr[0] ? derr : "Could not create profile subfolder");
            goto cleanup;
        }
        if (snprintf(it.target, sizeof(it.target), "%s/%s", it.dir_path,
                     pf.filename) >= (int)sizeof(it.target) ||
            !http_part_path(it.target, it.part, sizeof(it.part))) {
            set_err(err, err_sz, "Modrinth destination path too long");
            goto cleanup;
        }
        // Another version of the same project is tracked under a different
        // filename. Only a Tessel-installed file may be replaced and only
        // after an explicit confirmation; user-added files stay untouched.
        int other_mi = manifest_find_other_project_entry(
            manifest, modrinth_type_api_name(type), v->project_id,
            it.relative_path);
        if (other_mi >= 0) {
            ModrinthManifestEntry other = manifest->entries[other_mi];
            if (other.user_file) {
                char msg[240];
                snprintf(msg, sizeof(msg),
                         "Different version already installed: %.160s. Please remove or rename it first.",
                         other.filename);
                set_err(err, err_sz, msg);
                logf("modrinth: conflict profile=%s existing=%s planned=%s reason=user-added",
                     ctx->profile_name, other.filename, pf.filename);
                goto cleanup;
            }
            char old_path[1100] = "";
            bool old_exists = false;
            if (!manifest_entry_file_regular(gd, &other, old_path,
                                             sizeof(old_path), &old_exists)) {
                char msg[240];
                snprintf(msg, sizeof(msg),
                         "Existing Tessel-installed %.160s cannot be inspected. Please remove or rename it first.",
                         other.filename);
                set_err(err, err_sz, msg);
                goto cleanup;
            }
            if (old_exists) {
                long long actual = 0;
                CancelCtx cc = {&job, gen};
                char verr[160] = "";
                if (!modrinth_file_verify(old_path, other.sha512, other.sha1,
                                          other.size, &actual, cancel_cb, &cc,
                                          verr, sizeof(verr))) {
                    if (cancelled(job, gen)) {
                        result = WR_CANCELLED;
                        set_err(err, err_sz, "Cancelled");
                    } else {
                        char msg[240];
                        snprintf(msg, sizeof(msg),
                                 "Installed %.160s was modified. Please remove or rename it first.",
                                 other.filename);
                        set_err(err, err_sz, msg);
                        logf("modrinth: conflict profile=%s existing=%s planned=%s reason=modified-old",
                             ctx->profile_name, other.filename, pf.filename);
                    }
                    goto cleanup;
                }
                if (!ctx->allow_replace) {
                    result = ask_replace_tessel_file(
                        other.filename, pf.filename,
                        other.title[0] ? other.title : v->project_id, err,
                        err_sz);
                    goto cleanup;
                }
                it.replace_old_file = true;
                snprintf(it.replace_old_path, sizeof(it.replace_old_path),
                         "%s", old_path);
            }
            if (!modrinth_manifest_remove_at(manifest, other_mi)) {
                set_err(err, err_sz, "Could not update Modrinth manifest");
                goto cleanup;
            }
            existing_manifest_entries--;
        }
        int mi = modrinth_manifest_find(manifest, it.relative_path);
        bool target_exists = false;
        unsigned short tmode = 0;
        if (tessel_lstat_mode(it.target, &tmode)) {
            if (!S_ISREG((mode_t)tmode)) {
                set_err(err, err_sz,
                        "Destination is not a regular file; refusing to overwrite");
                goto cleanup;
            }
            target_exists = true;
        } else if (errno != ENOENT) {
            set_err(err, err_sz, "Could not inspect destination file");
            goto cleanup;
        }
        if (mi >= 0) {
            const ModrinthManifestEntry &me = manifest->entries[mi];
            bool same = strcmp(me.sha512, pf.sha512) == 0 &&
                        me.size == pf.size &&
                        strcmp(me.type, modrinth_type_api_name(type)) == 0 &&
                        (!pf.sha1[0] || strcmp(me.sha1, pf.sha1) == 0);
            if (!target_exists) {
                it.already = false;
                to_download++;
                // Existing manifest entry at the same path will be replaced;
                // no new manifest slot is needed.
                existing_manifest_entries--;
            } else if (!same) {
                if (me.user_file) {
                    char msg[240];
                    snprintf(msg, sizeof(msg),
                             "Different version already installed: %.160s. Please remove or rename it first.",
                             pf.filename);
                    set_err(err, err_sz, msg);
                    logf("modrinth: conflict profile=%s existing=%s planned=%s reason=user-added",
                         ctx->profile_name, pf.filename, pf.filename);
                    goto cleanup;
                }
                long long actual = 0;
                CancelCtx cc = {&job, gen};
                char verr[160] = "";
                if (!modrinth_file_verify(it.target, me.sha512, me.sha1,
                                          me.size, &actual, cancel_cb, &cc,
                                          verr, sizeof(verr))) {
                    if (cancelled(job, gen)) {
                        result = WR_CANCELLED;
                        set_err(err, err_sz, "Cancelled");
                    } else {
                        char msg[240];
                        snprintf(msg, sizeof(msg),
                                 "Installed %.160s was modified. Please remove or rename it first.",
                                 pf.filename);
                        set_err(err, err_sz, msg);
                        logf("modrinth: conflict profile=%s existing=%s planned=%s reason=modified",
                             ctx->profile_name, pf.filename, pf.filename);
                    }
                    goto cleanup;
                }
                if (!ctx->allow_replace) {
                    result = ask_replace_tessel_file(
                        pf.filename, pf.filename,
                        me.title[0] ? me.title : v->project_id, err, err_sz);
                    goto cleanup;
                }
                if (snprintf(it.backup_path, sizeof(it.backup_path),
                             "%s.tessel-old", it.target) >=
                    (int)sizeof(it.backup_path)) {
                    set_err(err, err_sz,
                            "Modrinth replacement backup path too long");
                    goto cleanup;
                }
                unsigned short bmode = 0;
                if (tessel_lstat_mode(it.backup_path, &bmode)) {
                    set_err(err, err_sz,
                            "Replacement backup file already exists");
                    goto cleanup;
                }
                it.replace_existing_target = true;
                it.already = false;
                to_download++;
                existing_manifest_entries--;
            } else {
                long long actual = 0;
                CancelCtx cc = {&job, gen};
                char verr[160] = "";
                if (!modrinth_file_verify(it.target, me.sha512, me.sha1,
                                          me.size, &actual, cancel_cb, &cc,
                                          verr, sizeof(verr))) {
                    if (cancelled(job, gen)) {
                        result = WR_CANCELLED;
                        set_err(err, err_sz, "Cancelled");
                    } else {
                        char msg[240];
                        snprintf(msg, sizeof(msg),
                                 "Installed %.160s was modified. Please remove or rename it first.",
                                 pf.filename);
                        set_err(err, err_sz, msg);
                        logf("modrinth: conflict profile=%s existing=%s planned=%s reason=modified",
                             ctx->profile_name, pf.filename, pf.filename);
                    }
                    goto cleanup;
                }
                it.already = true;
            }
        } else {
            if (target_exists) {
                long long actual = 0;
                CancelCtx cc = {&job, gen};
                char verr[160] = "";
                bool identical = modrinth_file_verify(
                    it.target, pf.sha512, pf.sha1, pf.size, &actual,
                    cancel_cb, &cc, verr, sizeof(verr));
                if (cancelled(job, gen)) {
                    result = WR_CANCELLED;
                    set_err(err, err_sz, "Cancelled");
                    goto cleanup;
                }
                if (!identical) {
                    char msg[240];
                    snprintf(msg, sizeof(msg),
                             "Different version already in profile: %.160s. Please remove or rename it first.",
                             pf.filename);
                    set_err(err, err_sz, msg);
                    logf("modrinth: conflict profile=%s existing=%s planned=%s reason=unmanaged-file",
                         ctx->profile_name, pf.filename, pf.filename);
                    goto cleanup;
                }
                // Identical pre-existing file: reuse it and remember that the
                // user supplied it so removal never unlinks it.
                it.already = true;
                it.adopt_user_file = true;
                new_manifest_entries++;
            } else {
                it.already = false;
                to_download++;
                new_manifest_entries++;
            }
        }
        if (!it.already) total_bytes += (unsigned long long)pf.size;
        plan_count++;
    }
    (void)existing_manifest_entries;
    if (!pinned) {
        for (int i = 0; i < plan_count; i++) {
            char other[192] = "";
            if (find_other_mod_version_file(plan, plan_count, &plan[i], other,
                                            sizeof(other))) {
                char msg[240];
                snprintf(msg, sizeof(msg),
                         "Different version already in profile: %.160s. Please remove or rename it first.",
                         other);
                set_err(err, err_sz, msg);
                logf("modrinth: conflict profile=%s existing=%s planned=%s reason=other-filename",
                     ctx->profile_name, other, plan[i].file.filename);
                goto cleanup;
            }
        }
    }
    if (pinned &&
        !pinned_jar_conflict_check(mods_dir, plan, plan_count,
                                   keep_existing_fabric_api, err, err_sz))
        goto cleanup;
    if (manifest->count + new_manifest_entries >
        MODRINTH_MANIFEST_MAX_FILES) {
        set_err(err, err_sz, "Installed-files manifest limit reached");
        goto cleanup;
    }
    if (to_download == 0) {
        bool manifest_changed = false;
        now = time(NULL);
        installed_utc = now > 0 ? (long long)now : 0;
        for (int i = 0; i < plan_count; i++) {
            InstallPlanItem &it = plan[i];
            if (!it.adopt_user_file) continue;
            ModrinthManifestEntry e;
            if (!fill_manifest_entry_from_plan(&it, installed_utc, &e) ||
                !modrinth_manifest_upsert(manifest, &e)) {
                set_err(err, err_sz, "Could not update Modrinth manifest");
                goto cleanup;
            }
            manifest_changed = true;
        }
        if (manifest_changed &&
            !modrinth_manifest_save_file(mpath, manifest, err, err_sz))
            goto cleanup;
        fill_installed(&g_work, manifest);
        g_work.phase = MODRINTH_PHASE_INSTALLED;
        if (pinned && pin) {
            if (keep_existing_fabric_api)
                set_work_message("Already installed: Sodium %s, Iris %s (kept existing Fabric API).",
                                 pin->sodium_display, pin->iris_display);
            else
                set_work_message("Already installed: Fabric API %s, Sodium %s, Iris %s.",
                                 pin->fabric_api_display, pin->sodium_display,
                                 pin->iris_display);
        } else {
            set_work_message("Already installed: %s %s",
                             ctx->title[0] ? ctx->title : ctx->slug,
                             g_work.version_number);
        }
        result = WR_OK;
        goto cleanup;
    }

    g_work.files_total = to_download;
    g_work.files_done = 0;
    g_work.bytes_total = total_bytes;
    g_work.bytes_done = 0;
    g_work.phase = MODRINTH_PHASE_DOWNLOADING;
    set_work_message("Downloading %d file%s...", to_download,
                     to_download == 1 ? "" : "s");
    publish_progress();

    for (int i = 0; i < plan_count; i++) {
        InstallPlanItem &it = plan[i];
        if (it.already) continue;
        if (cancelled(job, gen)) {
            result = WR_CANCELLED;
            set_err(err, err_sz, "Cancelled");
            goto cleanup_parts;
        }
        g_work.phase = MODRINTH_PHASE_DOWNLOADING;
        set_work_message("Downloading %d/%d: %s", downloaded_count + 1,
                         to_download, it.file.filename);
        publish_progress();
        Wr dr = download_verified(job, gen, it.type, &it.file, it.part, err,
                                  err_sz);
        if (dr != WR_OK) {
            result = dr;
            goto cleanup_parts;
        }
        downloaded_count++;
        g_work.files_done = downloaded_count;
        if ((unsigned long long)it.file.size <=
            g_work.bytes_total - g_work.bytes_done)
            g_work.bytes_done += (unsigned long long)it.file.size;
        publish_progress();
    }
    // Atomic cancel/commit gate: either cancel wins while still downloading
    // (all .part files are removed), or the COMMITTING phase is published and
    // cancellation is no longer offered/accepted for the rest of the commit.
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (cancelled(job, gen)) {
            commit_cancelled = true;
        } else {
            g_work.phase = MODRINTH_PHASE_COMMITTING;
            set_work_message("Installing verified files...");
            g_pub = g_work;
        }
    }
    if (commit_cancelled) {
        result = WR_CANCELLED;
        set_err(err, err_sz, "Cancelled");
        goto cleanup_parts;
    }
#ifdef TESSEL_HOST_TEST
    modrinth_host_test_after_commit_begin();
#endif

    for (int i = 0; i < plan_count; i++) {
        InstallPlanItem &it = plan[i];
        if (it.already) continue;
        if (it.replace_existing_target) {
            if (rename(it.target, it.backup_path) != 0) {
                set_err(err, err_sz, "Could not prepare replacement backup");
                goto rollback_commit;
            }
            it.backup_moved = true;
        }
        if (rename(it.part, it.target) != 0) {
            set_err(err, err_sz, "Could not finalize verified file");
            goto rollback_commit;
        }
        it.committed = true;
    }
    for (int i = 0; i < plan_count; i++) {
        if (!plan[i].already) fsync_parent_dir(plan[i].dir_path);
    }

    now = time(NULL);
    installed_utc = now > 0 ? (long long)now : 0;
    for (int i = 0; i < plan_count; i++) {
        InstallPlanItem &it = plan[i];
        if (it.already && !it.adopt_user_file) continue;
        ModrinthManifestEntry e;
        if (!fill_manifest_entry_from_plan(&it, installed_utc, &e) ||
            !modrinth_manifest_upsert(manifest, &e)) {
            set_err(err, err_sz, "Could not update Modrinth manifest");
            goto rollback_manifest;
        }
    }
    if (!modrinth_manifest_save_file(mpath, manifest, err, err_sz))
        goto rollback_manifest;
    for (int i = 0; i < plan_count; i++) {
        InstallPlanItem &it = plan[i];
        if (it.backup_moved) {
            if (unlink(it.backup_path) != 0)
                logf("modrinth: could not remove replacement backup %s",
                     it.backup_path);
            it.backup_moved = false;
        }
        if (it.replace_old_file) {
            if (unlink(it.replace_old_path) != 0)
                logf("modrinth: could not remove replaced Tessel file %s",
                     it.replace_old_path);
            else
                fsync_parent_dir(it.replace_old_path);
            it.replace_old_file = false;
        }
    }
    fill_installed(&g_work, manifest);
    g_work.phase = MODRINTH_PHASE_INSTALLED;
    if (pinned && pin) {
        if (keep_existing_fabric_api) {
            set_work_message("Installed Sodium %s, Iris %s (kept existing Fabric API).",
                             pin->sodium_display, pin->iris_display);
            logf("modrinth: sodium+iris installed profile=%s mc=%s files=%d warnings=%d kept_fabric_api=%.80s",
                 ctx->profile_name, ctx->mc_version, to_download,
                 g_work.warning_count, existing_fabric_api);
        } else {
            set_work_message("Installed Fabric API %s, Sodium %s, Iris %s.",
                             pin->fabric_api_display, pin->sodium_display,
                             pin->iris_display);
            logf("modrinth: sodium+iris installed profile=%s mc=%s files=%d warnings=%d",
                 ctx->profile_name, ctx->mc_version, to_download,
                 g_work.warning_count);
        }
    } else {
        set_work_message("Installed %s %s%s",
                         ctx->title[0] ? ctx->title
                                       : (ctx->slug[0] ? ctx->slug : "Modrinth project"),
                         g_work.version_number,
                         set->count > 1 ? " (+required dependencies)" : "");
        logf("modrinth: installed project=%s version=%s files=%d warnings=%d",
             ctx->project_id, ctx->version_id, to_download,
             g_work.warning_count);
    }
    result = WR_OK;
    goto cleanup;

rollback_manifest:
    rollback_plan_files(plan, plan_count);
    if (result == WR_ERROR && err && err_sz && !err[0])
        set_err(err, err_sz, "Could not install Modrinth files");
    goto cleanup;

rollback_commit:
    rollback_plan_files(plan, plan_count);
    result = WR_ERROR;
    goto cleanup;

cleanup_parts:
    rollback_plan_files(plan, plan_count);
    if (result == WR_OK) result = WR_ERROR;
cleanup:
    free(root);
    free(pin_api);
    free(pin_sodium);
    free(pin_iris);
    free(combined);
    free(combined_types);
    free(set);
    free(manifest);
    free(plan);
    return result;
}

static Wr do_remove(ModrinthJobCtx *ctx, AsyncJob &job, uint64_t gen,
                    char *err, size_t err_sz) {
    (void)job;
    (void)gen;
    char gd[512];
    if (!profile_game_dir_for(ctx->profile_name, ctx->mc_version, gd,
                              sizeof(gd))) {
        set_err(err, err_sz, "Profile game folder path invalid");
        return WR_ERROR;
    }
    bool is_dir = false;
    if (!path_is_existing_dir(gd, &is_dir)) {
        set_err(err, err_sz, "Could not inspect profile folder");
        return WR_ERROR;
    }
    if (!is_dir) {
        set_err(err, err_sz, "Profile game folder is missing");
        return WR_ERROR;
    }
    char mpath[700];
    if (!modrinth_manifest_path(gd, mpath, sizeof(mpath))) {
        set_err(err, err_sz, "Profile folder path too long");
        return WR_ERROR;
    }
    ModrinthManifest *manifest =
        (ModrinthManifest *)calloc(1, sizeof(ModrinthManifest));
    if (!manifest) {
        set_err(err, err_sz, "Out of memory loading Modrinth manifest");
        return WR_ERROR;
    }
    bool exists = false;
    char merr[160] = "";
    if (!modrinth_manifest_load_file(mpath, manifest, &exists, merr,
                                     sizeof(merr))) {
        free(manifest);
        set_err(err, err_sz,
                merr[0] ? merr : "Could not load Modrinth manifest");
        return WR_ERROR;
    }
    if (!exists) {
        free(manifest);
        set_err(err, err_sz, "No installed Modrinth manifest found");
        return WR_ERROR;
    }
    int idx = modrinth_manifest_find(manifest, ctx->relative_path);
    if (idx < 0) {
        free(manifest);
        set_err(err, err_sz, "Installed entry is not owned by Tessel");
        return WR_ERROR;
    }
    char title[128];
    copy_bounded(title, sizeof(title),
                 manifest->entries[idx].title[0]
                     ? manifest->entries[idx].title
                     : manifest->entries[idx].filename);
    CancelCtx cc = {&job, gen};
    char rerr[160] = "";
    if (!modrinth_remove_manifest_entry(gd, manifest, idx, cancel_cb, &cc,
                                        rerr, sizeof(rerr))) {
        free(manifest);
        if (cancelled(job, gen)) {
            set_err(err, err_sz, "Cancelled");
            return WR_CANCELLED;
        }
        set_err(err, err_sz,
                rerr[0] ? rerr : "Could not remove installed file");
        return WR_ERROR;
    }
    fill_installed(&g_work, manifest);
    free(manifest);
    g_work.phase = MODRINTH_PHASE_REMOVED;
    set_work_message("Removed %s", title);
    return WR_OK;
}

static void modrinth_worker(ModrinthJobCtx *ctx, AsyncJob &job, uint64_t gen) {
    char err[256] = "";
    Wr r = WR_ERROR;
    switch (ctx->op) {
    case MR_OP_REFRESH: r = do_refresh(ctx, job, gen, err, sizeof(err)); break;
    case MR_OP_SEARCH: r = do_search(ctx, job, gen, err, sizeof(err)); break;
    case MR_OP_VERSIONS: r = do_versions(ctx, job, gen, err, sizeof(err)); break;
    case MR_OP_INSTALL: r = do_install(ctx, job, gen, err, sizeof(err)); break;
    case MR_OP_REMOVE: r = do_remove(ctx, job, gen, err, sizeof(err)); break;
    case MR_OP_SODIUM_IRIS:
        r = do_install(ctx, job, gen, err, sizeof(err));
        break;
    default: set_err(err, sizeof(err), "Unknown Modrinth operation"); break;
    }
    if (r == WR_CANCELLED) {
        g_work.phase = MODRINTH_PHASE_CANCELLED;
        copy_bounded(g_work.message, sizeof(g_work.message),
                     "Modrinth operation cancelled.");
        logf("modrinth: cancelled op=%d profile=%s", (int)ctx->op,
             ctx->profile_name);
    } else if (r == WR_CONFIRM_REPLACE) {
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_pending_replace = *ctx;
            g_pending_replace_valid = true;
            g_work.phase = MODRINTH_PHASE_CONFIRM_REPLACE;
            copy_bounded(g_work.message, sizeof(g_work.message),
                         err[0] ? err : "Confirm replacing Tessel-installed files?");
        }
        logf("modrinth: confirm replace op=%d profile=%s: %s", (int)ctx->op,
             ctx->profile_name, err[0] ? err : "replacement required");
    } else if (r != WR_OK) {
        g_work.phase = MODRINTH_PHASE_ERROR;
        copy_bounded(g_work.message, sizeof(g_work.message),
                     err[0] ? err : "Modrinth operation failed");
        logf("modrinth: error op=%d profile=%s: %s", (int)ctx->op,
             ctx->profile_name, g_work.message);
    }
    publish_final();
}

static ModrinthSnapshot g_init_snap;

static void prepare_snapshot(ModrinthProjectType filter,
                             const char *profile_name, const char *mc_version,
                             bool is_fabric, const char *query,
                             ModrinthPhase phase, const char *message) {
    memset(&g_init_snap, 0, sizeof(g_init_snap));
    g_init_snap.phase = phase;
    g_init_snap.filter = filter;
    g_init_snap.is_fabric = is_fabric;
    copy_bounded(g_init_snap.profile_name, sizeof(g_init_snap.profile_name),
                 profile_name);
    copy_bounded(g_init_snap.mc_version, sizeof(g_init_snap.mc_version),
                 mc_version);
    copy_bounded(g_init_snap.query, sizeof(g_init_snap.query),
                 query ? query : "");
    copy_bounded(g_init_snap.message, sizeof(g_init_snap.message),
                 message ? message : "");
}

static int begin_common(ModrinthJobCtx *ctx, ModrinthOp op,
                        const ModrinthSnapshot *empty_work, char *err,
                        size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!ctx || modrinth_busy()) {
        set_err(err, err_sz, "Modrinth operation already in progress");
        if (ctx) free(ctx);
        return -1;
    }
    ctx->op = op;
    ctx->rate_limit.has_limit = ctx->rate_limit.has_remaining =
        ctx->rate_limit.has_reset = false;
    ctx->rate_limit.limit = ctx->rate_limit.remaining =
        ctx->rate_limit.reset_seconds = 0;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_pending_replace_valid = false;
        g_work = *empty_work;
        // Preserve lists that remain relevant across operations so the UI can
        // switch between results/versions/installed without losing data.
        if (op != MR_OP_REFRESH) {
            g_work.installed_count = g_pub.installed_count;
            memcpy(g_work.installed, g_pub.installed, sizeof(g_work.installed));
        }
        if (op != MR_OP_REFRESH && op != MR_OP_SEARCH) {
            g_work.result_count = g_pub.result_count;
            memcpy(g_work.results, g_pub.results, sizeof(g_work.results));
        }
        if (op == MR_OP_INSTALL || op == MR_OP_REMOVE) {
            g_work.version_count = g_pub.version_count;
            memcpy(g_work.versions, g_pub.versions, sizeof(g_work.versions));
        }
        g_pub = g_work;
        g_event_pending = false;
    }
    if (!g_job.start([ctx](AsyncJob &job, uint64_t gen) {
            modrinth_worker(ctx, job, gen);
            free(ctx);
        })) {
        set_err(err, err_sz, "Could not start Modrinth background job");
        free(ctx);
        return -1;
    }
    return 0;
}

static bool valid_profile_mc(const char *profile_name, const char *mc_version) {
    return profile_name && profiles_valid_name(profile_name) && mc_version &&
           profiles_valid_version(mc_version);
}

int modrinth_refresh_begin(const char *profile_name, const char *mc_version,
                           bool is_fabric, ModrinthProjectType filter,
                           char *err, size_t err_sz) {
    if (!valid_profile_mc(profile_name, mc_version) ||
        !modrinth_type_valid(filter)) {
        set_err(err, err_sz, "Invalid profile or filter for Modrinth");
        return -1;
    }
    ModrinthJobCtx *ctx = (ModrinthJobCtx *)calloc(1, sizeof(ModrinthJobCtx));
    if (!ctx) {
        set_err(err, err_sz, "Out of memory starting Modrinth refresh");
        return -1;
    }
    ctx->filter = filter;
    ctx->is_fabric = is_fabric;
    copy_bounded(ctx->profile_name, sizeof(ctx->profile_name), profile_name);
    copy_bounded(ctx->mc_version, sizeof(ctx->mc_version), mc_version);
    prepare_snapshot(filter, profile_name, mc_version, is_fabric, "",
                     MODRINTH_PHASE_REFRESHING,
                     "Loading installed Modrinth files...");
    logf("modrinth: refresh profile=%s mc=%s", profile_name, mc_version);
    return begin_common(ctx, MR_OP_REFRESH, &g_init_snap, err, err_sz);
}

int modrinth_search_begin(ModrinthProjectType filter, const char *profile_name,
                          const char *mc_version, bool is_fabric,
                          const char *query, char *err, size_t err_sz) {
    if (!valid_profile_mc(profile_name, mc_version) ||
        !modrinth_type_valid(filter) || !query) {
        set_err(err, err_sz, "Invalid Modrinth search request");
        return -1;
    }
    if ((filter == MODRINTH_TYPE_MOD || filter == MODRINTH_TYPE_SHADER) &&
        !is_fabric) {
        set_err(err, err_sz, "Mods and Shaders require a Fabric profile");
        return -1;
    }
    if (strlen(query) > MODRINTH_MAX_QUERY) {
        set_err(err, err_sz, "Search text is too long");
        return -1;
    }
    ModrinthJobCtx *ctx = (ModrinthJobCtx *)calloc(1, sizeof(ModrinthJobCtx));
    if (!ctx) {
        set_err(err, err_sz, "Out of memory starting Modrinth search");
        return -1;
    }
    ctx->filter = filter;
    ctx->is_fabric = is_fabric;
    copy_bounded(ctx->profile_name, sizeof(ctx->profile_name), profile_name);
    copy_bounded(ctx->mc_version, sizeof(ctx->mc_version), mc_version);
    copy_bounded(ctx->query, sizeof(ctx->query), query);
    prepare_snapshot(filter, profile_name, mc_version, is_fabric, query,
                     MODRINTH_PHASE_SEARCHING, "Searching Modrinth...");
    logf("modrinth: search filter=%d mc=%s fabric=%d query_len=%u",
         (int)filter, mc_version, is_fabric ? 1 : 0, (unsigned)strlen(query));
    return begin_common(ctx, MR_OP_SEARCH, &g_init_snap, err, err_sz);
}

int modrinth_versions_begin(const char *project_id, const char *slug,
                            const char *title, ModrinthProjectType filter,
                            const char *profile_name, const char *mc_version,
                            bool is_fabric, char *err, size_t err_sz) {
    if (!valid_profile_mc(profile_name, mc_version) ||
        !modrinth_type_valid(filter) || !modrinth_id_valid(project_id)) {
        set_err(err, err_sz, "Invalid Modrinth version request");
        return -1;
    }
    if ((filter == MODRINTH_TYPE_MOD || filter == MODRINTH_TYPE_SHADER) &&
        !is_fabric) {
        set_err(err, err_sz, "Mods and Shaders require a Fabric profile");
        return -1;
    }
    ModrinthJobCtx *ctx = (ModrinthJobCtx *)calloc(1, sizeof(ModrinthJobCtx));
    if (!ctx) {
        set_err(err, err_sz, "Out of memory starting Modrinth version load");
        return -1;
    }
    ctx->filter = filter;
    ctx->is_fabric = is_fabric;
    copy_bounded(ctx->profile_name, sizeof(ctx->profile_name), profile_name);
    copy_bounded(ctx->mc_version, sizeof(ctx->mc_version), mc_version);
    copy_bounded(ctx->project_id, sizeof(ctx->project_id), project_id);
    copy_bounded(ctx->slug, sizeof(ctx->slug), slug ? slug : "");
    copy_bounded(ctx->title, sizeof(ctx->title), title ? title : "");
    prepare_snapshot(filter, profile_name, mc_version, is_fabric, "",
                     MODRINTH_PHASE_LOADING_VERSIONS,
                     "Loading compatible versions...");
    copy_bounded(g_init_snap.project_id, sizeof(g_init_snap.project_id),
                 project_id);
    copy_bounded(g_init_snap.project_slug, sizeof(g_init_snap.project_slug),
                 slug ? slug : "");
    copy_bounded(g_init_snap.project_title, sizeof(g_init_snap.project_title),
                 title ? title : project_id);
    logf("modrinth: versions project=%s mc=%s filter=%d", project_id,
         mc_version, (int)filter);
    return begin_common(ctx, MR_OP_VERSIONS, &g_init_snap, err, err_sz);
}

int modrinth_install_begin(const char *project_id, const char *slug,
                           const char *title, const char *version_id,
                           ModrinthProjectType filter,
                           const char *profile_name, const char *mc_version,
                           bool is_fabric, char *err, size_t err_sz) {
    if (!valid_profile_mc(profile_name, mc_version) ||
        !modrinth_type_valid(filter) || !modrinth_id_valid(project_id) ||
        !modrinth_id_valid(version_id)) {
        set_err(err, err_sz, "Invalid Modrinth install request");
        return -1;
    }
    if ((filter == MODRINTH_TYPE_MOD || filter == MODRINTH_TYPE_SHADER) &&
        !is_fabric) {
        set_err(err, err_sz, "Mods and Shaders require a Fabric profile");
        return -1;
    }
    ModrinthJobCtx *ctx = (ModrinthJobCtx *)calloc(1, sizeof(ModrinthJobCtx));
    if (!ctx) {
        set_err(err, err_sz, "Out of memory starting Modrinth install");
        return -1;
    }
    ctx->filter = filter;
    ctx->is_fabric = is_fabric;
    copy_bounded(ctx->profile_name, sizeof(ctx->profile_name), profile_name);
    copy_bounded(ctx->mc_version, sizeof(ctx->mc_version), mc_version);
    copy_bounded(ctx->project_id, sizeof(ctx->project_id), project_id);
    copy_bounded(ctx->slug, sizeof(ctx->slug), slug ? slug : "");
    copy_bounded(ctx->title, sizeof(ctx->title), title ? title : "");
    copy_bounded(ctx->version_id, sizeof(ctx->version_id), version_id);
    prepare_snapshot(filter, profile_name, mc_version, is_fabric, "",
                     MODRINTH_PHASE_RESOLVING,
                     "Preparing Modrinth install...");
    copy_bounded(g_init_snap.project_id, sizeof(g_init_snap.project_id),
                 project_id);
    copy_bounded(g_init_snap.project_slug, sizeof(g_init_snap.project_slug),
                 slug ? slug : "");
    copy_bounded(g_init_snap.project_title, sizeof(g_init_snap.project_title),
                 title ? title : project_id);
    copy_bounded(g_init_snap.version_id, sizeof(g_init_snap.version_id),
                 version_id);
    logf("modrinth: install project=%s version=%s profile=%s", project_id,
         version_id, profile_name);
    return begin_common(ctx, MR_OP_INSTALL, &g_init_snap, err, err_sz);
}

int modrinth_sodium_iris_begin(const char *profile_name, const char *mc_version,
                               bool is_fabric, char *err, size_t err_sz) {
    if (!valid_profile_mc(profile_name, mc_version)) {
        set_err(err, err_sz, "Invalid profile or Minecraft version");
        return -1;
    }
    char reason[220] = "";
    SodiumIrisSupport sup =
        sodium_iris_support(mc_version, is_fabric, reason, sizeof(reason));
    if (sup != SODIUM_IRIS_SUPPORTED) {
        set_err(err, err_sz,
                reason[0] ? reason : "Sodium + Iris is not supported here");
        return -1;
    }
    const SodiumIrisPinned *pin = sodium_iris_pin(mc_version);
    if (!pin) {
        set_err(err, err_sz, "No pinned Sodium + Iris versions found");
        return -1;
    }
    ModrinthJobCtx *ctx = (ModrinthJobCtx *)calloc(1, sizeof(ModrinthJobCtx));
    if (!ctx) {
        set_err(err, err_sz, "Out of memory starting Sodium + Iris install");
        return -1;
    }
    ctx->filter = MODRINTH_TYPE_MOD;
    ctx->is_fabric = true;
    copy_bounded(ctx->profile_name, sizeof(ctx->profile_name), profile_name);
    copy_bounded(ctx->mc_version, sizeof(ctx->mc_version), mc_version);
    prepare_snapshot(MODRINTH_TYPE_MOD, profile_name, mc_version, true, "",
                     MODRINTH_PHASE_RESOLVING,
                     "Verifying pinned Fabric API, Sodium and Iris...");
    g_init_snap.sodium_iris = true;
    copy_bounded(g_init_snap.project_title, sizeof(g_init_snap.project_title),
                 "Sodium + Iris");
    copy_bounded(g_init_snap.version_id, sizeof(g_init_snap.version_id),
                 pin->iris_version_id);
    logf("modrinth: sodium+iris begin profile=%s mc=%s api=%s sodium=%s iris=%s",
         profile_name, mc_version, pin->fabric_api_version_id,
         pin->sodium_version_id, pin->iris_version_id);
    return begin_common(ctx, MR_OP_SODIUM_IRIS, &g_init_snap, err, err_sz);
}

int modrinth_remove_begin(const char *profile_name, const char *mc_version,
                          bool is_fabric, const char *relative_path,
                          char *err, size_t err_sz) {
    if (!valid_profile_mc(profile_name, mc_version) || !relative_path ||
        !relative_path[0] || strlen(relative_path) >= 300) {
        set_err(err, err_sz, "Invalid Modrinth remove request");
        return -1;
    }
    ModrinthJobCtx *ctx = (ModrinthJobCtx *)calloc(1, sizeof(ModrinthJobCtx));
    if (!ctx) {
        set_err(err, err_sz, "Out of memory starting Modrinth remove");
        return -1;
    }
    ctx->filter = MODRINTH_TYPE_MOD;
    ctx->is_fabric = is_fabric;
    copy_bounded(ctx->profile_name, sizeof(ctx->profile_name), profile_name);
    copy_bounded(ctx->mc_version, sizeof(ctx->mc_version), mc_version);
    copy_bounded(ctx->relative_path, sizeof(ctx->relative_path),
                 relative_path);
    prepare_snapshot(MODRINTH_TYPE_MOD, profile_name, mc_version, is_fabric,
                     "", MODRINTH_PHASE_REMOVING,
                     "Verifying installed file before removal...");
    logf("modrinth: remove profile=%s path_len=%u", profile_name,
         (unsigned)strlen(relative_path));
    return begin_common(ctx, MR_OP_REMOVE, &g_init_snap, err, err_sz);
}

int modrinth_confirm_replace_begin(char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (modrinth_busy()) {
        set_err(err, err_sz, "Modrinth operation already in progress");
        return -1;
    }
    ModrinthJobCtx *ctx = (ModrinthJobCtx *)calloc(1, sizeof(ModrinthJobCtx));
    if (!ctx) {
        set_err(err, err_sz, "Out of memory confirming Modrinth replacement");
        return -1;
    }
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (!g_pending_replace_valid) {
            set_err(err, err_sz, "No Modrinth replacement is awaiting confirmation");
            free(ctx);
            return -1;
        }
        *ctx = g_pending_replace;
        g_pending_replace_valid = false;
    }
    ctx->allow_replace = true;
    prepare_snapshot(ctx->filter, ctx->profile_name, ctx->mc_version,
                     ctx->is_fabric, "", MODRINTH_PHASE_RESOLVING,
                     "Replacing Tessel-installed files and installing...");
    copy_bounded(g_init_snap.project_id, sizeof(g_init_snap.project_id),
                 ctx->project_id);
    copy_bounded(g_init_snap.project_slug, sizeof(g_init_snap.project_slug),
                 ctx->slug);
    copy_bounded(g_init_snap.project_title, sizeof(g_init_snap.project_title),
                 ctx->title);
    copy_bounded(g_init_snap.version_id, sizeof(g_init_snap.version_id),
                 ctx->version_id);
    logf("modrinth: confirmed replace project=%s version=%s profile=%s",
         ctx->project_id, ctx->version_id, ctx->profile_name);
    return begin_common(ctx, ctx->op, &g_init_snap, err, err_sz);
}

void modrinth_dismiss_replace_prompt(void) {
    std::lock_guard<std::mutex> lk(g_mu);
    g_pending_replace_valid = false;
    if (g_pub.phase == MODRINTH_PHASE_CONFIRM_REPLACE) {
        g_pub.phase = MODRINTH_PHASE_VERSIONS_READY;
        copy_bounded(g_pub.message, sizeof(g_pub.message),
                     "Replacement cancelled; existing files kept.");
    }
}

int modrinth_tick(void) {
    g_job.poll();
    if (g_job.active()) return 1;
    bool final_event = false;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (g_event_pending) {
            g_event_pending = false;
            final_event = true;
        }
    }
    return final_event ? 2 : 0;
}

bool modrinth_busy(void) {
    return g_job.running() || g_job.active();
}

void modrinth_snapshot(ModrinthSnapshot *out) {
    if (!out) return;
    std::lock_guard<std::mutex> lk(g_mu);
    *out = g_pub;
}

bool modrinth_phase_cancellable(ModrinthPhase phase) {
    return phase != MODRINTH_PHASE_COMMITTING;
}

bool modrinth_cancel(void) {
    std::lock_guard<std::mutex> lk(g_mu);
    if (!modrinth_phase_cancellable(g_pub.phase)) return false;
    g_job.cancel();
    return true;
}

void modrinth_stop(void) {
    g_job.stop();
    std::lock_guard<std::mutex> lk(g_mu);
    g_event_pending = false;
    g_pending_replace_valid = false;
    g_pub.phase = MODRINTH_PHASE_IDLE;
}
