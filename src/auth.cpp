#include "auth.h"
#include "async_job.h"
#include "auth_codec.h"
#include "auth_refresh.h"
#include "fs_util.h"
#include "http.h"
#include "log.h"
#include "cJSON.h"

#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#ifndef TESSEL_AUTH_SETTINGS_PATH
#define TESSEL_AUTH_SETTINGS_PATH "/data/tessel/settings.cfg"
#endif
#ifndef TESSEL_AUTH_ACCOUNT_PATH
#define TESSEL_AUTH_ACCOUNT_PATH "/data/tessel/account.json"
#endif
#define SETTINGS_PATH TESSEL_AUTH_SETTINGS_PATH
#define ACCOUNT_PATH TESSEL_AUTH_ACCOUNT_PATH

#ifdef TESSEL_HOST_TEST
extern "C" void auth_host_test_before_save(void);
#endif

static const char *URL_DEVICECODE = "https://login.microsoftonline.com/consumers/oauth2/v2.0/devicecode";
static const char *URL_TOKEN = "https://login.microsoftonline.com/consumers/oauth2/v2.0/token";
static const char *URL_XBL = "https://user.auth.xboxlive.com/user/authenticate";
static const char *URL_XSTS = "https://xsts.auth.xboxlive.com/xsts/authorize";
static const char *URL_MC_LOGIN = "https://api.minecraftservices.com/authentication/login_with_xbox";
static const char *URL_MC_ENTITLEMENTS = "https://api.minecraftservices.com/entitlements/mcstore";
static const char *URL_MC_PROFILE = "https://api.minecraftservices.com/minecraft/profile";

static AuthStatus g_st;
// g_st_mu protects g_st, refresh scheduling, expiry metadata and generations;
// g_ops_mu serializes auth worker secret/form/buffer access. UI code never
// holds g_ops_mu (it only takes g_st_mu briefly).
static std::mutex g_st_mu;
static std::mutex g_ops_mu;
static AsyncJob g_signin_job;
static AsyncJob g_refresh_job;
static uint64_t g_auth_gen = 0;       // guarded by g_st_mu
static bool g_signin_pending = false; // guarded by g_st_mu
static uint64_t g_signin_pending_gen = 0;

static char g_client_id[128];
static AuthDeviceCode g_dc;

static char g_ms_access[8192];
static char g_ms_refresh[8192];
static char g_xbl_token[8192];
static char g_xsts_token[8192];
static char g_uhs[256];
static char g_mc_access[8192];

static char g_form[8192];

// Persisted Microsoft token expiry estimate (wall-clock seconds) and lifetime;
// the in-process refresh schedule uses monotonic deadlines only.
static uint64_t g_ms_expires_at = 0;
static int g_ms_expires_in = 0;
static AuthRefreshState g_refresh;
static unsigned g_tmp_seq = 0;

static void auth_offline_init_state(void);

static uint64_t auth_mono_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (uint64_t)ts.tv_sec * 1000ull + (uint64_t)ts.tv_nsec / 1000000ull;
}

static uint64_t auth_wall_s(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_REALTIME, &ts) != 0) return 0;
    return ts.tv_sec > 0 ? (uint64_t)ts.tv_sec : 0;
}

static void wipe_mem(void *ptr, size_t n) {
    if (!ptr) return;
    volatile unsigned char *p = (volatile unsigned char *)ptr;
    while (n--) *p++ = 0;
}

static void free_secret(char *p) {
    if (!p) return;
    wipe_mem(p, strlen(p));
    free(p);
}

// Clear string values in a cJSON tree before deleting it so token copies do
// not remain in freed heap memory.
static void wipe_json_strings(cJSON *item) {
    for (; item; item = item->next) {
        if (item->valuestring) wipe_mem(item->valuestring, strlen(item->valuestring) + 1);
        if (item->child) wipe_json_strings(item->child);
    }
}

// g_st_mu must be held by callers of *_locked helpers.
static void clear_code_display_locked(void) {
    wipe_mem(g_st.user_code, sizeof(g_st.user_code));
    wipe_mem(g_st.verify_uri, sizeof(g_st.verify_uri));
}

static bool auth_gen_current_locked(uint64_t gen) {
    return gen != 0 && g_auth_gen == gen;
}

static bool auth_job_ok(uint64_t auth_gen, AsyncJob *job, uint64_t job_gen) {
    if (job && (job->cancelled() || !job->current(job_gen))) return false;
    std::lock_guard<std::mutex> lk(g_st_mu);
    return auth_gen_current_locked(auth_gen);
}

static bool auth_aborted(uint64_t auth_gen, AsyncJob *job, uint64_t job_gen) {
    if (job && (job->cancelled() || !job->current(job_gen))) return true;
    std::lock_guard<std::mutex> lk(g_st_mu);
    return !auth_gen_current_locked(auth_gen);
}

// Publish an error only if this worker generation is still current. Returns
// true when the status was updated.
static bool publish_auth_error(uint64_t auth_gen, AsyncJob *job, uint64_t job_gen,
                               const char *msg) {
    bool current = false;
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        if (auth_gen_current_locked(auth_gen) &&
            !(job && (job->cancelled() || !job->current(job_gen)))) {
            g_st.state = AUTH_ERROR;
            snprintf(g_st.message, sizeof(g_st.message), "%s", msg);
            clear_code_display_locked();
            current = true;
        }
    }
    if (current) logf("auth error: %s", msg);
    return current;
}

static void zero_transient_secrets(void) {
    wipe_mem(g_ms_access, sizeof(g_ms_access));
    wipe_mem(g_xbl_token, sizeof(g_xbl_token));
    wipe_mem(g_xsts_token, sizeof(g_xsts_token));
    wipe_mem(g_uhs, sizeof(g_uhs));
    wipe_mem(g_mc_access, sizeof(g_mc_access));
    wipe_mem(&g_dc, sizeof(g_dc));
    wipe_mem(g_form, sizeof(g_form));
}

static void zero_secrets(void) {
    wipe_mem(g_ms_refresh, sizeof(g_ms_refresh));
    zero_transient_secrets();
}

static void load_settings(void) {
    FILE *f = fopen(SETTINGS_PATH, "rb");
    if (!f) {
        logf("settings.cfg missing (client_id not configured)");
        return;
    }
    char buf[4096];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = '\0';
    if (cfg_get_client_id(buf, g_client_id, sizeof(g_client_id))) {
        logf("settings: client_id loaded");
    } else {
        logf("settings: no valid client_id entry");
    }
    wipe_mem(buf, sizeof(buf));
}

static void ensure_account_mode(void) {
    unsigned short mode = 0;
    if (!tessel_lstat_mode(ACCOUNT_PATH, &mode) || !S_ISREG((mode_t)mode)) return;
    if ((mode & 07777) != 0600 && chmod(ACCOUNT_PATH, 0600) == 0)
        logf("saved account permissions tightened to 0600");
}

static bool json_copy_str(const cJSON *root, const char *key, char *out, size_t sz) {
    if (!root || !out || sz == 0) return false;
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(root, key);
    if (!cJSON_IsString(v) || !v->valuestring || v->valuestring[0] == '\0') return false;
    size_t len = strlen(v->valuestring);
    if (len >= sz) return false;
    memcpy(out, v->valuestring, len + 1);
    return true;
}

static void load_account(void) {
    unsigned short mode = 0;
    if (tessel_lstat_mode(ACCOUNT_PATH, &mode) && !S_ISREG((mode_t)mode)) {
        logf("saved account unreadable (not regular)");
        return;
    }
    ensure_account_mode();
    FILE *f = fopen(ACCOUNT_PATH, "rb");
    if (!f) {
        logf("no saved account");
        return;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 1024 * 1024) {
        fclose(f);
        logf("saved account unreadable (size)");
        return;
    }
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        return;
    }
    size_t n = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[n] = '\0';
    cJSON *root = cJSON_Parse(buf);
    if (!root || !cJSON_IsObject(root)) {
        logf("saved account unreadable (parse)");
        if (root) cJSON_Delete(root);
    } else {
        char name[64] = "", id[64] = "";
        if (json_copy_str(root, "name", name, sizeof(name)) &&
            json_copy_str(root, "id", id, sizeof(id))) {
            snprintf(g_st.profile_name, sizeof(g_st.profile_name), "%s", name);
            snprintf(g_st.profile_id, sizeof(g_st.profile_id), "%s", id);
            logf("saved account loaded: %s", g_st.profile_name);
        } else {
            logf("saved account unreadable (parse)");
        }
        const cJSON *rt = cJSON_GetObjectItemCaseSensitive(root, "refresh_token");
        if (cJSON_IsString(rt) && rt->valuestring && rt->valuestring[0]) {
            size_t rlen = strlen(rt->valuestring);
            if (rlen < sizeof(g_ms_refresh))
                memcpy(g_ms_refresh, rt->valuestring, rlen + 1);
            else
                logf("saved refresh token invalid (length)");
        }
        const cJSON *exat = cJSON_GetObjectItemCaseSensitive(root, "ms_expires_at");
        if (cJSON_IsNumber(exat) && exat->valuedouble > 0)
            g_ms_expires_at = (uint64_t)exat->valuedouble;
        const cJSON *exin = cJSON_GetObjectItemCaseSensitive(root, "ms_expires_in");
        if (cJSON_IsNumber(exin) && exin->valueint > 0)
            g_ms_expires_in = exin->valueint;
        wipe_json_strings(root);
        cJSON_Delete(root);
    }
    wipe_mem(buf, (size_t)sz + 1);
    free(buf);
}

// Atomically replace account.json from a unique 0600 temp file in the same
// directory: O_EXCL|O_NOFOLLOW, pre-write fchmod(0600), fsync, rename, dir sync.
static bool write_account_file(const char *data, size_t len) {
    char tmp[256];
    int fd = -1;
    for (int tries = 0; tries < 8 && fd < 0; tries++) {
        int n = snprintf(tmp, sizeof(tmp), "%s.tmp.%ld.%u", ACCOUNT_PATH,
                         (long)getpid(), g_tmp_seq++);
        if (n < 0 || (size_t)n >= sizeof(tmp)) return false;
        int flags = O_WRONLY | O_CREAT | O_EXCL;
#ifdef O_NOFOLLOW
        flags |= O_NOFOLLOW;
#endif
        fd = open(tmp, flags, 0600);
        if (fd < 0 && errno != EEXIST) return false;
    }
    if (fd < 0) return false;
    if (fchmod(fd, 0600) != 0) {
        close(fd);
        unlink(tmp);
        return false;
    }
    size_t off = 0;
    bool ok = true;
    while (off < len) {
        ssize_t w = write(fd, data + off, len - off);
        if (w <= 0) {
            if (w < 0 && errno == EINTR) continue;
            ok = false;
            break;
        }
        off += (size_t)w;
    }
    if (ok && fsync(fd) != 0) ok = false;
    if (close(fd) != 0) ok = false;
    if (!ok) {
        unlink(tmp);
        return false;
    }
    if (rename(tmp, ACCOUNT_PATH) != 0) {
        unlink(tmp);
        return false;
    }
    chmod(ACCOUNT_PATH, 0600);
#ifdef O_DIRECTORY
    int dfd = open("/data/tessel", O_RDONLY | O_DIRECTORY);
#else
    int dfd = open("/data/tessel", O_RDONLY);
#endif
    if (dfd >= 0) {
        fsync(dfd);
        close(dfd);
    }
    return true;
}

static bool save_account(const char *name, const char *id,
                         const char *mc_access, const char *refresh,
                         uint64_t ms_expires_at, int ms_expires_in) {
    cJSON *root = cJSON_CreateObject();
    if (!root) return false;
    cJSON_AddStringToObject(root, "name", name);
    cJSON_AddStringToObject(root, "id", id);
    cJSON_AddStringToObject(root, "mc_access_token", mc_access);
    cJSON_AddStringToObject(root, "refresh_token", refresh);
    cJSON_AddNumberToObject(root, "ms_expires_at", (double)ms_expires_at);
    cJSON_AddNumberToObject(root, "ms_expires_in", (double)ms_expires_in);
    char *s = cJSON_PrintUnformatted(root);
    wipe_json_strings(root);
    cJSON_Delete(root);
    if (!s) return false;
    size_t len = strlen(s);
    bool ok = write_account_file(s, len);
    wipe_mem(s, len);
    free(s);
    return ok;
}

// One HTTPS call. Never logs URL query/body/headers (tokens live there).
static int call_api(bool post, const char *url, const char *body,
                    const char *content_type, const char *bearer,
                    char **resp, int *status, int *err) {
    static char hdr0[160];
    static char hdr1[8256];
    const char *hdrs[2];
    int nh = 0;
    if (content_type) {
        int n = snprintf(hdr0, sizeof(hdr0), "Content-Type: %s", content_type);
        if (n < 0 || (size_t)n >= sizeof(hdr0)) {
            if (status) *status = 0;
            if (err) *err = -1;
            return -1;
        }
        hdrs[nh++] = hdr0;
    }
    if (bearer) {
        for (const unsigned char *p = (const unsigned char *)bearer; *p; p++) {
            if (*p < 0x20 || *p == 0x7f) {
                wipe_mem(hdr1, sizeof(hdr1));
                if (status) *status = 0;
                if (err) *err = -1;
                return -1;
            }
        }
        int n = snprintf(hdr1, sizeof(hdr1), "Authorization: Bearer %s", bearer);
        if (n < 0 || (size_t)n >= sizeof(hdr1)) {
            wipe_mem(hdr1, sizeof(hdr1));
            if (status) *status = 0;
            if (err) *err = -1;
            return -1;
        }
        hdrs[nh++] = hdr1;
    }
    int rc = http_request(post, url, body, hdrs, nh, resp, NULL, status, err);
    if (bearer) wipe_mem(hdr1, sizeof(hdr1));
    return rc;
}

static void chain_fail(char *err, size_t err_sz, const char *msg) {
    if (err && err_sz) snprintf(err, err_sz, "%s", msg);
}

// Runs XBL -> XSTS -> Minecraft login -> entitlements -> profile using
// g_ms_access. On success fills out_name/out_id and g_mc_access. Does not log
// or expose tokens. Caller holds g_ops_mu.
static bool run_mc_chain(char *err, size_t err_sz,
                         char *out_name, size_t name_sz,
                         char *out_id, size_t id_sz,
                         uint64_t auth_gen, AsyncJob *job, uint64_t job_gen,
                         bool *aborted) {
    if (aborted) *aborted = false;
    if (out_name && name_sz) out_name[0] = '\0';
    if (out_id && id_sz) out_id[0] = '\0';
    char *resp = NULL;
    char *req = NULL;
    int st = 0, net_err = 0;
    int rc;
    long long xerr = 0;
    bool ok;

    // 1. Xbox Live authentication.
    if (auth_aborted(auth_gen, job, job_gen)) { if (aborted) *aborted = true; return false; }
    req = xbl_request_body(g_ms_access);
    if (!req) { chain_fail(err, err_sz, "Out of memory."); return false; }
    rc = call_api(true, URL_XBL, req, "application/json", NULL, &resp, &st, &net_err);
    free_secret(req);
    if (auth_aborted(auth_gen, job, job_gen)) {
        free_secret(resp);
        if (aborted) *aborted = true;
        return false;
    }
    if (rc != 0) {
        logf("xbl auth failed http=%d err=0x%08x", st, (unsigned)net_err);
        free_secret(resp);
        chain_fail(err, err_sz, "Xbox Live sign-in failed (network).");
        return false;
    }
    ok = jwt_response_parse(resp, g_xbl_token, sizeof(g_xbl_token),
                            g_uhs, sizeof(g_uhs), &xerr);
    free_secret(resp);
    resp = NULL;
    if (!ok) {
        chain_fail(err, err_sz, "Xbox Live returned an unexpected response.");
        return false;
    }
    logf("xbl auth ok");

    // 2. XSTS authorization (Minecraft relying party).
    if (auth_aborted(auth_gen, job, job_gen)) { if (aborted) *aborted = true; return false; }
    req = xsts_request_body(g_xbl_token);
    if (!req) { chain_fail(err, err_sz, "Out of memory."); return false; }
    rc = call_api(true, URL_XSTS, req, "application/json", NULL, &resp, &st, &net_err);
    free_secret(req);
    if (auth_aborted(auth_gen, job, job_gen)) {
        free_secret(resp);
        if (aborted) *aborted = true;
        return false;
    }
    if (rc != 0) {
        long long xe = 0;
        if (resp) jwt_response_parse(resp, NULL, 0, NULL, 0, &xe);
        logf("xsts failed http=%d xerr=%lld", st, xe);
        free_secret(resp);
        if (xe == 2148916233LL) chain_fail(err, err_sz, "No Xbox profile. Create one at xbox.com, then retry.");
        else if (xe == 2148916235LL) chain_fail(err, err_sz, "Xbox Live is not available in this region.");
        else if (xe == 2148916238LL) chain_fail(err, err_sz, "Child account: an adult must add it to a family.");
        else chain_fail(err, err_sz, "Xbox security token request failed.");
        return false;
    }
    ok = jwt_response_parse(resp, g_xsts_token, sizeof(g_xsts_token),
                            g_uhs, sizeof(g_uhs), &xerr);
    free_secret(resp);
    resp = NULL;
    if (!ok) {
        chain_fail(err, err_sz, "XSTS returned an unexpected response.");
        return false;
    }
    logf("xsts ok");

    // 3. Minecraft services login.
    if (auth_aborted(auth_gen, job, job_gen)) { if (aborted) *aborted = true; return false; }
    req = mc_login_body(g_uhs, g_xsts_token);
    if (!req) { chain_fail(err, err_sz, "Out of memory."); return false; }
    rc = call_api(true, URL_MC_LOGIN, req, "application/json", NULL, &resp, &st, &net_err);
    free_secret(req);
    if (auth_aborted(auth_gen, job, job_gen)) {
        free_secret(resp);
        if (aborted) *aborted = true;
        return false;
    }
    if (rc != 0) {
        logf("mc login failed http=%d err=0x%08x", st, (unsigned)net_err);
        free_secret(resp);
        chain_fail(err, err_sz, "Minecraft login failed.");
        return false;
    }
    ok = mc_token_parse(resp, g_mc_access, sizeof(g_mc_access));
    free_secret(resp);
    resp = NULL;
    if (!ok) {
        chain_fail(err, err_sz, "Minecraft login returned an unexpected response.");
        return false;
    }
    logf("mc login ok");

    // 4. Ownership check (entitlements).
    if (auth_aborted(auth_gen, job, job_gen)) { if (aborted) *aborted = true; return false; }
    rc = call_api(false, URL_MC_ENTITLEMENTS, NULL, NULL, g_mc_access, &resp, &st, &net_err);
    if (auth_aborted(auth_gen, job, job_gen)) {
        free_secret(resp);
        if (aborted) *aborted = true;
        return false;
    }
    if (rc != 0) {
        logf("mc entitlements failed http=%d err=0x%08x", st, (unsigned)net_err);
        free_secret(resp);
        chain_fail(err, err_sz, st == 401 ? "Minecraft rejected the login token."
                                          : "Could not check Minecraft ownership.");
        return false;
    }
    ok = mc_owns_game(resp);
    free_secret(resp);
    resp = NULL;
    if (!ok) {
        chain_fail(err, err_sz, "This Microsoft account does not own Minecraft: Java Edition.");
        return false;
    }
    logf("entitlements: java edition owned");

    // 5. Profile (also proves the account has a Java username).
    if (auth_aborted(auth_gen, job, job_gen)) { if (aborted) *aborted = true; return false; }
    rc = call_api(false, URL_MC_PROFILE, NULL, NULL, g_mc_access, &resp, &st, &net_err);
    if (auth_aborted(auth_gen, job, job_gen)) {
        free_secret(resp);
        if (aborted) *aborted = true;
        return false;
    }
    if (rc != 0) {
        logf("mc profile failed http=%d err=0x%08x", st, (unsigned)net_err);
        free_secret(resp);
        chain_fail(err, err_sz,
                   st == 404 ? "No Minecraft Java profile. Pick a username at minecraft.net."
                             : "Could not read the Minecraft profile.");
        return false;
    }
    ok = mc_profile_parse(resp, out_name, name_sz, out_id, id_sz);
    free_secret(resp);
    resp = NULL;
    if (!ok) {
        chain_fail(err, err_sz, "Minecraft profile response was unexpected.");
        return false;
    }
    return true;
}

// Caller holds g_ops_mu and has just fetched a Microsoft token.
static void finish_signin(uint64_t auth_gen, AsyncJob *job, uint64_t job_gen,
                          uint64_t ms_expires_at, int ms_expires_in) {
    char err[256] = "";
    char name[64] = "";
    char id[64] = "";
    bool aborted = false;
    if (!run_mc_chain(err, sizeof(err), name, sizeof(name), id, sizeof(id),
                      auth_gen, job, job_gen, &aborted)) {
        if (aborted) {
            zero_secrets();
            return;
        }
        publish_auth_error(auth_gen, job, job_gen,
                           err[0] ? err : "Sign-in failed.");
        zero_secrets();
        return;
    }
    if (auth_aborted(auth_gen, job, job_gen)) {
        zero_secrets();
        return;
    }
#ifdef TESSEL_HOST_TEST
    auth_host_test_before_save();
#endif
    // 6. Persist tokens (0600, unique temp+fsync+rename) and finish. The
    // generation/cancel check and the save+state commit run under g_st_mu so
    // auth_cancel()/auth_begin()/auth_shutdown() cannot interleave: a
    // cancelled sign-in never writes account.json and a completed save is
    // published atomically before any cancel can be accepted.
    bool aborted_now = false;
    bool save_failed = false;
    bool current = false;
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        if (!auth_gen_current_locked(auth_gen) ||
            (job && (job->cancelled() || !job->current(job_gen)))) {
            aborted_now = true;
        } else if (!save_account(name, id, g_mc_access, g_ms_refresh,
                                 ms_expires_at, ms_expires_in)) {
            save_failed = true;
            g_st.state = AUTH_ERROR;
            snprintf(g_st.message, sizeof(g_st.message),
                     "Signed in, but could not save /data/tessel/account.json.");
            clear_code_display_locked();
        } else {
            snprintf(g_st.profile_name, sizeof(g_st.profile_name), "%s", name);
            snprintf(g_st.profile_id, sizeof(g_st.profile_id), "%s", id);
            g_ms_expires_at = ms_expires_at;
            g_ms_expires_in = ms_expires_in;
            g_st.state = AUTH_DONE;
            g_st.message[0] = '\0';
            clear_code_display_locked();
            uint64_t exp_s = ms_expires_in > 0 ? (uint64_t)ms_expires_in : 0;
            auth_refresh_on_success(&g_refresh, auth_mono_ms(), exp_s,
                                    auth_refresh_default_config());
            current = true;
        }
    }
    if (aborted_now) {
        zero_secrets();
        return;
    }
    if (save_failed) {
        logf("auth error: Signed in, but could not save /data/tessel/account.json.");
        zero_secrets();
        return;
    }
    logf("account saved for %s", name);
    if (!current) {
        zero_secrets();
        return;
    }
    zero_transient_secrets();
    logf("signed in as %s", name);
}

void auth_init(void) {
    memset(&g_st, 0, sizeof(g_st));
    memset(&g_dc, 0, sizeof(g_dc));
    memset(g_client_id, 0, sizeof(g_client_id));
    memset(&g_refresh, 0, sizeof(g_refresh));
    g_ms_expires_at = 0;
    g_ms_expires_in = 0;
    g_st.state = AUTH_IDLE;
    // Generation 0 is reserved as "never current"; start at 1 so a saved
    // account's startup refresh can pass the generation gates before any
    // interactive sign-in call increments it.
    g_auth_gen = 1;
    g_signin_pending = false;
    g_signin_pending_gen = 0;
    zero_secrets();
    auth_offline_init_state();
    load_settings();
    load_account();
    auth_refresh_init(&g_refresh, auth_mono_ms(), g_ms_refresh[0] != '\0',
                      auth_wall_s(), g_ms_expires_at,
                      g_ms_expires_in > 0 ? (uint64_t)g_ms_expires_in : 0);
    if (g_refresh.phase == AUTH_REFRESH_DUE)
        logf("saved account token refresh due");
}

bool auth_has_client_id(void) {
    return g_client_id[0] != '\0';
}

static void signin_worker(AsyncJob &job, uint64_t job_gen, uint64_t auth_gen);
static void refresh_worker(AsyncJob &job, uint64_t job_gen, uint64_t auth_gen);

void auth_begin(void) {
    bool log_missing = false;
    int state_for_log = 0;
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        state_for_log = (int)g_st.state;
        if (g_st.state == AUTH_WAITING) {
            logf("auth_begin state=%d", state_for_log);
            return;
        }
        logf("auth_begin state=%d", state_for_log);
        g_auth_gen++;
        clear_code_display_locked();
        g_st.message[0] = '\0';
        g_ms_expires_at = 0;
        g_ms_expires_in = 0;
        memset(&g_refresh, 0, sizeof(g_refresh));
        g_signin_pending = false;
        if (!g_client_id[0]) {
            g_st.state = AUTH_ERROR;
            snprintf(g_st.message, sizeof(g_st.message),
                     "Missing client_id in /data/tessel/settings.cfg");
            log_missing = true;
            logf("auth error: Missing client_id in /data/tessel/settings.cfg");
        } else {
            g_st.state = AUTH_WAITING;
            snprintf(g_st.message, sizeof(g_st.message), "Requesting device code...");
            g_signin_pending = true;
            g_signin_pending_gen = g_auth_gen;
        }
    }
    // Invalidate any previous auth worker (refresh or cancelled sign-in); its
    // generation no longer matches and stale results are discarded.
    g_refresh_job.cancel();
    g_signin_job.cancel();
    if (log_missing && !g_signin_job.active() && !g_refresh_job.active()) {
        std::lock_guard<std::mutex> ops(g_ops_mu);
        zero_secrets();
    }
}

void auth_cancel(void) {
    bool was_waiting = false;
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        if (g_st.state != AUTH_WAITING) return;
        g_auth_gen++;
        g_st.state = AUTH_IDLE;
        clear_code_display_locked();
        snprintf(g_st.message, sizeof(g_st.message), "Sign-in cancelled.");
        g_signin_pending = false;
        was_waiting = true;
    }
    g_signin_job.cancel();
    // Only wipe directly when no auth worker can still be using the secret
    // buffers; a running worker wipes them on its abort path.
    if (!g_signin_job.active() && !g_refresh_job.active()) {
        std::lock_guard<std::mutex> ops(g_ops_mu);
        zero_secrets();
    }
    if (was_waiting) logf("sign-in cancelled");
}

void auth_tick(void) {
    g_signin_job.poll();
    g_refresh_job.poll();

    // Start a requested sign-in once any previous worker thread has finished.
    uint64_t auth_gen = 0;
    bool pending = false;
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        if (g_signin_pending && g_st.state == AUTH_WAITING) {
            pending = true;
            auth_gen = g_signin_pending_gen;
        }
    }
    if (pending && !g_signin_job.active()) {
        if (g_signin_job.start([auth_gen](AsyncJob &job, uint64_t job_gen) {
                signin_worker(job, job_gen, auth_gen);
            })) {
            std::lock_guard<std::mutex> lk(g_st_mu);
            if (g_signin_pending && g_signin_pending_gen == auth_gen)
                g_signin_pending = false;
        }
    }

    // Refresh scheduling: never overlap sign-in; refresh runs on its own
    // worker and publishes results through generation-gated commits.
    bool signin_busy = false;
    bool refresh_due = false;
    uint64_t refresh_gen = 0;
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        auth_refresh_tick(&g_refresh, auth_mono_ms());
        signin_busy = g_signin_pending || g_st.state == AUTH_WAITING ||
                      g_signin_job.active();
        if (!signin_busy && g_refresh.phase == AUTH_REFRESH_DUE) {
            refresh_due = true;
            refresh_gen = g_auth_gen;
        }
    }
    if (signin_busy || g_refresh_job.active() || !refresh_due) return;
    g_refresh_job.start([refresh_gen](AsyncJob &job, uint64_t job_gen) {
        refresh_worker(job, job_gen, refresh_gen);
    });
}

// Worker for the device-code sign-in flow. Caller owns g_ops_mu via entry;
// network polling sleeps are interruptible so cancel/teardown/shutdown wakes
// quickly. Stale generations wipe secrets and never publish status.
static void signin_worker(AsyncJob &job, uint64_t job_gen, uint64_t auth_gen) {
    std::lock_guard<std::mutex> ops_lock(g_ops_mu);
    if (auth_job_ok(auth_gen, &job, job_gen) == false) {
        zero_secrets();
        return;
    }
    zero_secrets(); // clears previous transient/refresh/device-code state

    wipe_mem(g_form, sizeof(g_form));
    form_add(g_form, sizeof(g_form), "client_id", g_client_id);
    form_add(g_form, sizeof(g_form), "scope", "XboxLive.signin offline_access");

    char *resp = NULL;
    int st = 0, err = 0;
    logf("requesting device code");
    int rc = call_api(true, URL_DEVICECODE, g_form,
                      "application/x-www-form-urlencoded", NULL, &resp, &st, &err);
    wipe_mem(g_form, sizeof(g_form));
    if (auth_aborted(auth_gen, &job, job_gen)) {
        free_secret(resp);
        zero_secrets();
        return;
    }
    if (rc != 0) {
        logf("devicecode failed http=%d err=0x%08x", st, (unsigned)err);
        free_secret(resp);
        publish_auth_error(auth_gen, &job, job_gen,
                           "Could not reach Microsoft sign-in.");
        zero_secrets();
        return;
    }
    bool ok = dc_parse(resp, &g_dc);
    free_secret(resp);
    resp = NULL;
    if (!ok) {
        publish_auth_error(auth_gen, &job, job_gen,
                           "Microsoft returned an unexpected device-code response.");
        zero_secrets();
        return;
    }
    if (auth_aborted(auth_gen, &job, job_gen)) {
        zero_secrets();
        return;
    }
    bool published = false;
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        if (auth_gen_current_locked(auth_gen) &&
            !job.cancelled() && job.current(job_gen)) {
            snprintf(g_st.user_code, sizeof(g_st.user_code), "%s", g_dc.user_code);
            snprintf(g_st.verify_uri, sizeof(g_st.verify_uri), "%s", g_dc.verify_uri);
            snprintf(g_st.message, sizeof(g_st.message),
                     "Waiting for you to finish in a browser. Circle cancels.");
            g_st.state = AUTH_WAITING;
            published = true;
        }
    }
    if (!published) {
        zero_secrets();
        return;
    }
    logf("device code ready (interval=%ds, expires=%ds)",
         g_dc.interval, g_dc.expires_in);

    int interval = auth_poll_interval_s(g_dc.interval);
    uint64_t started = auth_mono_ms();
    uint64_t expire_at = g_dc.expires_in > 0
        ? started + (uint64_t)g_dc.expires_in * 1000ull : 0;
    uint64_t poll_at = started + (uint64_t)interval * 1000ull;
    int net_failures = 0;

    for (;;) {
        for (;;) {
            if (auth_aborted(auth_gen, &job, job_gen)) {
                zero_secrets();
                return;
            }
            uint64_t now = auth_mono_ms();
            if (now >= poll_at) break;
            uint64_t remain = poll_at - now;
            int wait_ms = remain > 100 ? 100 : (int)remain;
            if (job.sleep_ms(job_gen, wait_ms)) {
                zero_secrets();
                return;
            }
        }
        uint64_t now = auth_mono_ms();
        if (expire_at && now > expire_at) {
            publish_auth_error(auth_gen, &job, job_gen,
                               "Sign-in code expired. Start again.");
            zero_secrets();
            return;
        }

        logf("token poll");
        wipe_mem(g_form, sizeof(g_form));
        form_add(g_form, sizeof(g_form), "grant_type",
                 "urn:ietf:params:oauth:grant-type:device_code");
        form_add(g_form, sizeof(g_form), "client_id", g_client_id);
        form_add(g_form, sizeof(g_form), "device_code", g_dc.device_code);

        resp = NULL;
        st = 0;
        err = 0;
        rc = call_api(true, URL_TOKEN, g_form,
                      "application/x-www-form-urlencoded", NULL, &resp, &st, &err);
        wipe_mem(g_form, sizeof(g_form));
        if (auth_aborted(auth_gen, &job, job_gen)) {
            free_secret(resp);
            zero_secrets();
            return;
        }

        if (rc == 0) {
            int expires = 0;
            bool tok_ok = oauth_token_parse(resp, g_ms_access, sizeof(g_ms_access),
                                            g_ms_refresh, sizeof(g_ms_refresh),
                                            &expires);
            free_secret(resp);
            if (!tok_ok) {
                publish_auth_error(auth_gen, &job, job_gen,
                                   "Microsoft returned an unexpected token response.");
                zero_secrets();
                return;
            }
            int exp_in = expires > 0 ? expires : 0;
            uint64_t exp_at = auth_wall_s() + (uint64_t)exp_in;
            logf("microsoft token ok");
            finish_signin(auth_gen, &job, job_gen, exp_at, exp_in);
            return;
        }

        if (st == 400) {
            char ecode[64];
            oauth_error_parse(resp, ecode, sizeof(ecode));
            free_secret(resp);
            if (strcmp(ecode, "authorization_pending") == 0) {
                logf("sign-in pending");
            } else if (strcmp(ecode, "slow_down") == 0) {
                interval = auth_slow_down_interval_s(interval, 5);
                logf("sign-in slow_down, interval=%ds", interval);
            } else if (strcmp(ecode, "expired_token") == 0) {
                publish_auth_error(auth_gen, &job, job_gen,
                                   "Sign-in code expired. Start again.");
                zero_secrets();
                return;
            } else if (strcmp(ecode, "authorization_declined") == 0 ||
                       strcmp(ecode, "access_denied") == 0) {
                publish_auth_error(auth_gen, &job, job_gen,
                                   "Sign-in was declined on the web page.");
                zero_secrets();
                return;
            } else {
                char msg[160];
                snprintf(msg, sizeof(msg), "Microsoft sign-in error: %s",
                         ecode[0] ? ecode : "unknown");
                publish_auth_error(auth_gen, &job, job_gen, msg);
                zero_secrets();
                return;
            }
        } else if (st == 0) {
            free_secret(resp);
            net_failures++;
            logf("sign-in poll network error 0x%08x (%d)",
                 (unsigned)err, net_failures);
            if (net_failures >= 5) {
                publish_auth_error(auth_gen, &job, job_gen,
                                   "Network error while waiting for sign-in.");
                zero_secrets();
                return;
            }
        } else {
            free_secret(resp);
            char msg[96];
            snprintf(msg, sizeof(msg), "Microsoft sign-in failed (HTTP %d).", st);
            publish_auth_error(auth_gen, &job, job_gen, msg);
            zero_secrets();
            return;
        }
        poll_at = auth_mono_ms() + (uint64_t)auth_poll_interval_s(interval) * 1000ull;
    }
}

// Caller holds g_ops_mu; applies a refresh failure only when the generation is
// still current.
static void on_refresh_failure_gated(uint64_t auth_gen, AsyncJob *job,
                                     uint64_t job_gen, AuthFailureClass fail) {
    AuthRefreshConfig cfg = auth_refresh_default_config();
    bool wipe = false;
    bool failed = false;
    bool retrying = false;
    int attempt = 0;
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        if (!auth_gen_current_locked(auth_gen) ||
            (job && (job->cancelled() || !job->current(job_gen))))
            return;
        auth_refresh_on_failure(&g_refresh, auth_mono_ms(), fail, 5000, cfg);
        if (auth_refresh_should_wipe(fail)) {
            zero_secrets();
            g_ms_expires_at = 0;
            g_ms_expires_in = 0;
            wipe_mem(g_st.profile_name, sizeof(g_st.profile_name));
            wipe_mem(g_st.profile_id, sizeof(g_st.profile_id));
            clear_code_display_locked();
            g_st.state = AUTH_ERROR;
            snprintf(g_st.message, sizeof(g_st.message),
                     "Sign-in expired. Sign in again.");
            wipe = true;
        } else if (g_refresh.phase == AUTH_REFRESH_FAILED) {
            // Preserve the old saved account and refresh token on transient failures.
            g_st.state = AUTH_ERROR;
            snprintf(g_st.message, sizeof(g_st.message),
                     "Could not refresh sign-in. Check network and try again.");
            failed = true;
        } else {
            if (g_st.state != AUTH_WAITING)
                snprintf(g_st.message, sizeof(g_st.message),
                         "Could not refresh sign-in; retrying...");
            retrying = true;
            attempt = g_refresh.attempt;
        }
    }
    if (wipe) {
        if (unlink(ACCOUNT_PATH) == 0)
            logf("saved account cleared (sign-in required)");
        logf("token refresh rejected: sign-in required");
    } else if (failed) {
        logf("token refresh failed after retries; saved account preserved");
    } else if (retrying) {
        logf("token refresh failed; retry %d scheduled", attempt);
    }
}

// Performs one refresh attempt after the state has been claimed IN_FLIGHT.
// Caller holds g_ops_mu.
static bool refresh_after_claim(uint64_t auth_gen, AsyncJob *job, uint64_t job_gen) {
    AuthRefreshConfig cfg = auth_refresh_default_config();
    if (!g_client_id[0] || !g_ms_refresh[0]) {
        logf("token refresh unavailable (missing client_id or refresh token)");
        on_refresh_failure_gated(auth_gen, job, job_gen, AUTH_FAIL_FATAL);
        return false;
    }

    wipe_mem(g_form, sizeof(g_form));
    form_add(g_form, sizeof(g_form), "grant_type", "refresh_token");
    form_add(g_form, sizeof(g_form), "client_id", g_client_id);
    form_add(g_form, sizeof(g_form), "refresh_token", g_ms_refresh);
    form_add(g_form, sizeof(g_form), "scope", "XboxLive.signin offline_access");

    char *resp = NULL;
    int st = 0, err = 0;
    int rc = call_api(true, URL_TOKEN, g_form,
                      "application/x-www-form-urlencoded", NULL, &resp, &st, &err);
    wipe_mem(g_form, sizeof(g_form));
    if (auth_aborted(auth_gen, job, job_gen)) {
        free_secret(resp);
        zero_secrets();
        return false;
    }

    if (rc == 0) {
        char *new_access = (char *)malloc(sizeof(g_ms_access));
        char *new_refresh = (char *)malloc(sizeof(g_ms_refresh));
        if (!new_access || !new_refresh) {
            free(new_access);
            free(new_refresh);
            free_secret(resp);
            logf("token refresh parse failed");
            on_refresh_failure_gated(auth_gen, job, job_gen, AUTH_FAIL_RETRY);
            return false;
        }
        wipe_mem(new_access, sizeof(g_ms_access));
        wipe_mem(new_refresh, sizeof(g_ms_refresh));
        int expires = 0;
        bool ok = oauth_token_parse(resp, new_access, sizeof(g_ms_access),
                                    new_refresh, sizeof(g_ms_refresh), &expires);
        free_secret(resp);
        resp = NULL;
        if (!ok) {
            wipe_mem(new_access, sizeof(g_ms_access));
            wipe_mem(new_refresh, sizeof(g_ms_refresh));
            free(new_access);
            free(new_refresh);
            logf("token refresh parse failed");
            on_refresh_failure_gated(auth_gen, job, job_gen, AUTH_FAIL_RETRY);
            return false;
        }
        wipe_mem(g_ms_access, sizeof(g_ms_access));
        wipe_mem(g_ms_refresh, sizeof(g_ms_refresh));
        memcpy(g_ms_access, new_access, sizeof(g_ms_access));
        memcpy(g_ms_refresh, new_refresh, sizeof(g_ms_refresh));
        wipe_mem(new_access, sizeof(g_ms_access));
        wipe_mem(new_refresh, sizeof(g_ms_refresh));
        free(new_access);
        free(new_refresh);

        int exp_s = expires > 0 ? expires : 0;
        uint64_t exp_at = auth_wall_s() + (uint64_t)exp_s;
        logf("microsoft token refreshed (expires=%ds)", exp_s);

        char cerr[256] = "";
        char name[64] = "";
        char id[64] = "";
        bool aborted = false;
        if (!run_mc_chain(cerr, sizeof(cerr), name, sizeof(name), id, sizeof(id),
                          auth_gen, job, job_gen, &aborted)) {
            if (aborted) {
                zero_secrets();
                return false;
            }
            logf("token refresh chain failed: %s", cerr);
            zero_transient_secrets();
            on_refresh_failure_gated(auth_gen, job, job_gen, AUTH_FAIL_RETRY);
            return false;
        }
        if (auth_aborted(auth_gen, job, job_gen)) {
            zero_secrets();
            return false;
        }
#ifdef TESSEL_HOST_TEST
        auth_host_test_before_save();
#endif
        // Same atomic generation check + save + status commit as sign-in: a
        // cancelled or superseded refresh must never persist new tokens.
        bool aborted_now = false;
        bool save_failed = false;
        bool current = false;
        {
            std::lock_guard<std::mutex> lk(g_st_mu);
            if (!auth_gen_current_locked(auth_gen) ||
                (job && (job->cancelled() || !job->current(job_gen)))) {
                aborted_now = true;
            } else if (!save_account(name, id, g_mc_access, g_ms_refresh,
                                     exp_at, exp_s)) {
                save_failed = true;
            } else {
                snprintf(g_st.profile_name, sizeof(g_st.profile_name), "%s", name);
                snprintf(g_st.profile_id, sizeof(g_st.profile_id), "%s", id);
                g_ms_expires_at = exp_at;
                g_ms_expires_in = exp_s;
                clear_code_display_locked();
                g_st.state = AUTH_DONE;
                g_st.message[0] = '\0';
                auth_refresh_on_success(&g_refresh, auth_mono_ms(),
                                        (uint64_t)exp_s, cfg);
                current = true;
            }
        }
        if (aborted_now) {
            zero_secrets();
            return false;
        }
        if (save_failed) {
            logf("token refresh save failed");
            zero_transient_secrets();
            on_refresh_failure_gated(auth_gen, job, job_gen, AUTH_FAIL_RETRY);
            return false;
        }
        if (!current) {
            zero_secrets();
            return false;
        }
        zero_transient_secrets();
        logf("account refreshed for %s", name);
        return true;
    }

    AuthFailureClass fail;
    if (st == 400 && resp) {
        char ecode[64];
        oauth_error_parse(resp, ecode, sizeof(ecode));
        fail = auth_classify_http(st, ecode);
        logf("token refresh failed http=%d error=%s", st,
             ecode[0] ? ecode : "unknown");
        wipe_mem(ecode, sizeof(ecode));
    } else {
        fail = auth_classify_http(st, NULL);
        logf("token refresh failed http=%d err=0x%08x", st, (unsigned)err);
    }
    free_secret(resp);
    on_refresh_failure_gated(auth_gen, job, job_gen, fail);
    return false;
}

static void refresh_worker(AsyncJob &job, uint64_t job_gen, uint64_t auth_gen) {
    std::lock_guard<std::mutex> ops_lock(g_ops_mu);
    bool claimed = false;
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        if (auth_gen_current_locked(auth_gen) &&
            !job.cancelled() && job.current(job_gen) &&
            g_st.state != AUTH_WAITING && !g_signin_pending) {
            claimed = auth_refresh_begin(&g_refresh);
        }
    }
    if (!claimed) {
        if (auth_aborted(auth_gen, &job, job_gen)) zero_secrets();
        return;
    }
    refresh_after_claim(auth_gen, &job, job_gen);
}

bool auth_refresh_pending(void) {
    std::lock_guard<std::mutex> lk(g_st_mu);
    auth_refresh_tick(&g_refresh, auth_mono_ms());
    return g_refresh.phase == AUTH_REFRESH_DUE;
}

bool auth_refresh_waiting(void) {
    std::lock_guard<std::mutex> lk(g_st_mu);
    auth_refresh_tick(&g_refresh, auth_mono_ms());
    if (g_refresh.phase == AUTH_REFRESH_DUE || g_refresh.phase == AUTH_REFRESH_IN_FLIGHT)
        return true;
    return g_refresh_job.active();
}

bool auth_refresh_step(void) {
    std::lock_guard<std::mutex> ops_lock(g_ops_mu);
    uint64_t auth_gen = 0;
    bool claimed = false;
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        auth_gen = g_auth_gen;
        if (g_st.state == AUTH_WAITING || g_signin_pending) return false;
        claimed = auth_refresh_begin(&g_refresh);
    }
    if (!claimed) return false;
    return refresh_after_claim(auth_gen, NULL, 0);
}

void auth_shutdown(void) {
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        g_auth_gen++;
        g_signin_pending = false;
        if (g_st.state == AUTH_WAITING) {
            g_st.state = AUTH_IDLE;
            clear_code_display_locked();
            snprintf(g_st.message, sizeof(g_st.message), "Sign-in cancelled.");
        }
    }
    g_signin_job.stop();
    g_refresh_job.stop();
    {
        std::lock_guard<std::mutex> ops(g_ops_mu);
        zero_secrets();
    }
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        // Tokens were cleared from memory; a later process relaunch reloads
        // account.json and reschedules refresh from persisted expiry.
        g_refresh.phase = AUTH_REFRESH_IDLE;
        g_refresh.sign_in_required = false;
        g_refresh.attempt = 0;
    }
}

void auth_snapshot(AuthStatus *out) {
    if (!out) return;
    std::lock_guard<std::mutex> lk(g_st_mu);
    *out = g_st;
}

// Legacy pointer accessor for UI-thread callers; the returned pointer is a
// snapshot refreshed on each call and must not be retained across threads.
const AuthStatus *auth_status(void) {
    static AuthStatus snapshot;
    auth_snapshot(&snapshot);
    return &snapshot;
}

// Offline account mode
static const char DEFAULT_OFFLINE_PROFILE_NAME[] = "OfflinePlayer";
#ifndef TESSEL_AUTH_OFFLINE_DIR
#define TESSEL_AUTH_OFFLINE_DIR "/data/tessel/profiles"
#endif
#ifndef TESSEL_AUTH_OFFLINE_PROFILE_PATH
#define TESSEL_AUTH_OFFLINE_PROFILE_PATH "/data/tessel/profiles/default_offline.json"
#endif
static const char OFFLINE_PROFILE_DIR[] = TESSEL_AUTH_OFFLINE_DIR;
static const char OFFLINE_PROFILE_PATH[] = TESSEL_AUTH_OFFLINE_PROFILE_PATH;

static bool g_offline_mode = false;
static char g_offline_name[64] = "OfflinePlayer";
static char g_offline_id[64] = "";
static bool g_offline_initialized = true;

static uint64_t offline_entropy_mix(uint64_t *state) {
    *state += 0x9e3779b97f4a7c15ULL;
    uint64_t z = *state;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

// Read from /dev/urandom; if unavailable, fill from clock/pid/address/counter
// mixed with splitmix64 so fresh profiles still differ across consoles/runs.
static void fill_offline_entropy(unsigned char *out, size_t n) {
    if (!out || n == 0) return;
    size_t got = 0;
    int flags = O_RDONLY;
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
    int fd = open("/dev/urandom", flags);
    if (fd >= 0) {
        while (got < n) {
            ssize_t r = read(fd, out + got, n - got);
            if (r > 0) {
                got += (size_t)r;
                continue;
            }
            if (r < 0 && errno == EINTR) continue;
            break;
        }
        close(fd);
    }
    if (got >= n) return;
    static uint64_t counter = 0;
    uint64_t seq = __atomic_add_fetch(&counter, 1ULL, __ATOMIC_RELAXED);
    struct timespec rt = {0, 0};
    struct timespec mt = {0, 0};
    clock_gettime(CLOCK_REALTIME, &rt);
    clock_gettime(CLOCK_MONOTONIC, &mt);
    uintptr_t addr = (uintptr_t)&seq;
    uint64_t state =
        ((uint64_t)rt.tv_sec * 0x9e3779b97f4a7c15ULL) ^
        (uint64_t)rt.tv_nsec ^
        ((uint64_t)mt.tv_sec << 17) ^
        ((uint64_t)mt.tv_nsec << 7) ^
        ((uint64_t)getpid() << 32) ^
        (uint64_t)addr ^ seq;
    if (state == 0) state = 0x243f6a8885a308d3ULL;
    for (; got < n; got++)
        out[got] = (unsigned char)(offline_entropy_mix(&state) & 0xff);
}

static void generate_offline_name(char *name, size_t nsz) {
    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_";
    const char prefix[] = "Player_";
    char buf[17];
    const size_t plen = sizeof(prefix) - 1;
    const size_t total = 16;
    memcpy(buf, prefix, plen);
    size_t filled = plen;
    while (filled < total) {
        unsigned char rnd[16];
        fill_offline_entropy(rnd, sizeof(rnd));
        for (size_t i = 0; i < sizeof(rnd) && filled < total; i++) {
            if (rnd[i] >= 252) continue; // 63*4 = 252, unbiased mod 63
            buf[filled++] = alphabet[rnd[i] % 63];
        }
    }
    buf[total] = '\0';
    if (name && nsz) snprintf(name, nsz, "%s", buf);
}

static void generate_offline_uuid(char *id, size_t isz) {
    unsigned char b[16];
    fill_offline_entropy(b, sizeof(b));
    b[6] = (unsigned char)((b[6] & 0x0f) | 0x40); // RFC 4122 version 4
    b[8] = (unsigned char)((b[8] & 0x3f) | 0x80); // RFC 4122 variant
    if (!id || isz == 0) return;
    snprintf(id, isz,
             "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
             b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7],
             b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]);
}

static bool write_offline_profile(const char *name, const char *id) {
    mkdir(OFFLINE_PROFILE_DIR, 0755);
    cJSON *root = cJSON_CreateObject();
    if (!root) return false;
    cJSON_AddStringToObject(root, "name", name);
    cJSON_AddStringToObject(root, "id", id);
    cJSON_AddStringToObject(root, "userType", "offline");
    cJSON_AddStringToObject(root, "accessToken", "");
    char *s = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!s) return false;

    char tmp[300];
    int fd = tessel_open_atomic_temp(OFFLINE_PROFILE_PATH, tmp, sizeof(tmp), 0644);
    if (fd < 0) {
        free(s);
        return false;
    }
    size_t len = strlen(s), off = 0;
    bool ok = true;
    while (off < len) {
        ssize_t w = write(fd, s + off, len - off);
        if (w <= 0) {
            if (w < 0 && errno == EINTR) continue;
            ok = false;
            break;
        }
        off += (size_t)w;
    }
    if (ok && fsync(fd) != 0) ok = false;
    if (close(fd) != 0) ok = false;
    free(s);
    if (!ok) {
        unlink(tmp);
        return false;
    }
    if (rename(tmp, OFFLINE_PROFILE_PATH) != 0) {
        unlink(tmp);
        return false;
    }
    return true;
}

// Create a fresh unique offline profile only when none exists.
static bool create_default_offline_profile(void) {
    struct stat st;
    if (stat(OFFLINE_PROFILE_PATH, &st) == 0) return true; // never rewrite existing
    char name[64] = "";
    char id[64] = "";
    generate_offline_name(name, sizeof(name));
    generate_offline_uuid(id, sizeof(id));
    return write_offline_profile(name, id);
}

// Reads name/id/userType from the saved offline profile without changing mode.
static bool read_offline_profile(char *name, size_t nsz, char *id, size_t isz) {
    if (name && nsz) name[0] = '\0';
    if (id && isz) id[0] = '\0';
    FILE *f = fopen(OFFLINE_PROFILE_PATH, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 1024) { fclose(f); return false; }
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return false; }
    size_t n = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    if (n != (size_t)sz) { free(buf); return false; }
    buf[n] = '\0';
    bool ok = false;
    cJSON *root = cJSON_Parse(buf);
    if (root) {
        cJSON *type = cJSON_GetObjectItem(root, "userType");
        cJSON *nm = cJSON_GetObjectItem(root, "name");
        cJSON *pid = cJSON_GetObjectItem(root, "id");
        if (cJSON_IsString(type) && strcmp(type->valuestring, "offline") == 0 &&
            cJSON_IsString(nm) && nm->valuestring[0]) {
            if (name && nsz) snprintf(name, nsz, "%s", nm->valuestring);
            if (id && isz && cJSON_IsString(pid) && pid->valuestring[0])
                snprintf(id, isz, "%s", pid->valuestring);
            ok = true;
        }
        cJSON_Delete(root);
    }
    free(buf);
    return ok;
}

static void auth_offline_init_state(void) {
    snprintf(g_st.offline_name, sizeof(g_st.offline_name), "%s", DEFAULT_OFFLINE_PROFILE_NAME);
    snprintf(g_offline_name, sizeof(g_offline_name), "%s", DEFAULT_OFFLINE_PROFILE_NAME);
    char name[64] = "";
    char id[64] = "";
    if (read_offline_profile(name, sizeof(name), id, sizeof(id)) && name[0]) {
        snprintf(g_st.offline_name, sizeof(g_st.offline_name), "%s", name);
        snprintf(g_offline_name, sizeof(g_offline_name), "%s", name);
        if (id[0]) snprintf(g_offline_id, sizeof(g_offline_id), "%s", id);
    }
}

bool auth_offline_rename(const char *name, char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!name) {
        if (err && err_sz) snprintf(err, err_sz, "Name cannot be empty.");
        return false;
    }
    char clean[64];
    const char *s = name;
    while (*s == ' ' || *s == '\t') s++;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t')) n--;
    if (n == 0) {
        if (err && err_sz) snprintf(err, err_sz, "Name cannot be empty.");
        return false;
    }
    if (n >= sizeof(clean)) {
        if (err && err_sz) snprintf(err, err_sz, "Use 1-16 letters, numbers or underscores.");
        return false;
    }
    memcpy(clean, s, n);
    clean[n] = '\0';
    if (!offline_name_valid(clean)) {
        if (err && err_sz) snprintf(err, err_sz, "Use 1-16 letters, numbers or underscores.");
        return false;
    }
    char id[64] = "";
    char old_name[64] = "";
    read_offline_profile(old_name, sizeof(old_name), id, sizeof(id));
    if (!id[0]) generate_offline_uuid(id, sizeof(id));
    if (!write_offline_profile(clean, id)) {
        if (err && err_sz) snprintf(err, err_sz, "Could not save offline profile.");
        return false;
    }
    snprintf(g_offline_name, sizeof(g_offline_name), "%s", clean);
    snprintf(g_offline_id, sizeof(g_offline_id), "%s", id);
    {
        std::lock_guard<std::mutex> lk(g_st_mu);
        snprintf(g_st.offline_name, sizeof(g_st.offline_name), "%s", clean);
    }
    logf("offline profile renamed to %s", clean);
    return true;
}

// Try to load offline profile from file or create default
bool auth_load_offline_profile(McAccount *out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    FILE *f = fopen(OFFLINE_PROFILE_PATH, "rb");
    if (!f) {
        // Profile doesn't exist, create it
        if (!create_default_offline_profile()) {
            return false;
        }
        f = fopen(OFFLINE_PROFILE_PATH, "rb");
        if (!f) return false;
    }
    
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    
    if (sz <= 0 || sz > 1024) {
        fclose(f);
        return false;
    }
    
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        return false;
    }
    size_t n = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[n] = '\0';
    
    bool ok = false;
    if (mc_profile_parse(buf, out->name, sizeof(out->name),
                         out->id, sizeof(out->id))) {
        // Check for offline fields
        cJSON *root = cJSON_Parse(buf);
        if (root) {
            cJSON *type = cJSON_GetObjectItem(root, "userType");
            if (type && cJSON_IsString(type) && strcmp(type->valuestring, "offline") == 0) {
                g_offline_mode = true;
                ok = true;
            }
            cJSON_Delete(root);
        }
    }
    if (ok) {
        snprintf(g_offline_name, sizeof(g_offline_name), "%s", out->name);
        snprintf(g_offline_id, sizeof(g_offline_id), "%s", out->id);
        std::lock_guard<std::mutex> lk(g_st_mu);
        snprintf(g_st.offline_name, sizeof(g_st.offline_name), "%s", out->name);
    } else {
        mc_account_clear(out);
    }
    memset(buf, 0, (size_t)sz + 1);
    free(buf);
    return ok;
}

void auth_begin_offline(void) {
    logf("auth_begin_offline");
    g_offline_mode = true;
    McAccount acct;
    if (auth_load_offline_profile(&acct)) {
        logf("offline mode initialized");
        g_offline_initialized = true;
    } else {
        logf("offline mode init failed");
        g_offline_initialized = false;
    }
    mc_account_clear(&acct);
}

bool auth_is_offline(void) {
    return g_offline_mode;
}
