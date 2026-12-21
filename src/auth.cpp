#include "auth.h"
#include "auth_codec.h"
#include "auth_refresh.h"
#include "http.h"
#include "log.h"
#include "cJSON.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define SETTINGS_PATH "/data/tessel/settings.cfg"
#define ACCOUNT_PATH "/data/tessel/account.json"

static const char *URL_DEVICECODE = "https://login.microsoftonline.com/consumers/oauth2/v2.0/devicecode";
static const char *URL_TOKEN = "https://login.microsoftonline.com/consumers/oauth2/v2.0/token";
static const char *URL_XBL = "https://user.auth.xboxlive.com/user/authenticate";
static const char *URL_XSTS = "https://xsts.auth.xboxlive.com/xsts/authorize";
static const char *URL_MC_LOGIN = "https://api.minecraftservices.com/authentication/login_with_xbox";
static const char *URL_MC_ENTITLEMENTS = "https://api.minecraftservices.com/entitlements/mcstore";
static const char *URL_MC_PROFILE = "https://api.minecraftservices.com/minecraft/profile";

// Frame-based timing (the render loop is vsynced at ~60 fps).
static const int FRAMES_PER_SECOND = 60;

static AuthStatus g_st;
static char g_client_id[128];
static AuthDeviceCode g_dc;
static int g_frame = 0;
static int g_poll_at = 0;
static int g_expire_at = 0;
static int g_net_failures = 0;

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

static void clear_code_display(void) {
    wipe_mem(g_st.user_code, sizeof(g_st.user_code));
    wipe_mem(g_st.verify_uri, sizeof(g_st.verify_uri));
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

static void set_error(const char *msg) {
    g_st.state = AUTH_ERROR;
    snprintf(g_st.message, sizeof(g_st.message), "%s", msg);
    logf("auth error: %s", msg);
    clear_code_display();
    zero_secrets();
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
    struct stat st;
    if (lstat(ACCOUNT_PATH, &st) != 0 || !S_ISREG(st.st_mode)) return;
    if ((st.st_mode & 07777) != 0600 && chmod(ACCOUNT_PATH, 0600) == 0)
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
    struct stat st;
    if (lstat(ACCOUNT_PATH, &st) == 0 && !S_ISREG(st.st_mode)) {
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

static bool save_account(const char *mc_access, const char *refresh,
                         uint64_t ms_expires_at, int ms_expires_in) {
    cJSON *root = cJSON_CreateObject();
    if (!root) return false;
    cJSON_AddStringToObject(root, "name", g_st.profile_name);
    cJSON_AddStringToObject(root, "id", g_st.profile_id);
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
// g_ms_access. On success fills g_mc_access and profile name/id. Does not log
// or expose tokens.
static bool run_mc_chain(char *err, size_t err_sz) {
    char *resp = NULL;
    char *req = NULL;
    int st = 0, net_err = 0;
    int rc;
    long long xerr = 0;
    bool ok;

    // 1. Xbox Live authentication.
    req = xbl_request_body(g_ms_access);
    if (!req) { chain_fail(err, err_sz, "Out of memory."); return false; }
    rc = call_api(true, URL_XBL, req, "application/json", NULL, &resp, &st, &net_err);
    free_secret(req);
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
    req = xsts_request_body(g_xbl_token);
    if (!req) { chain_fail(err, err_sz, "Out of memory."); return false; }
    rc = call_api(true, URL_XSTS, req, "application/json", NULL, &resp, &st, &net_err);
    free_secret(req);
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
    req = mc_login_body(g_uhs, g_xsts_token);
    if (!req) { chain_fail(err, err_sz, "Out of memory."); return false; }
    rc = call_api(true, URL_MC_LOGIN, req, "application/json", NULL, &resp, &st, &net_err);
    free_secret(req);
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
    rc = call_api(false, URL_MC_ENTITLEMENTS, NULL, NULL, g_mc_access, &resp, &st, &net_err);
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
    rc = call_api(false, URL_MC_PROFILE, NULL, NULL, g_mc_access, &resp, &st, &net_err);
    if (rc != 0) {
        logf("mc profile failed http=%d err=0x%08x", st, (unsigned)net_err);
        free_secret(resp);
        chain_fail(err, err_sz,
                   st == 404 ? "No Minecraft Java profile. Pick a username at minecraft.net."
                             : "Could not read the Minecraft profile.");
        return false;
    }
    ok = mc_profile_parse(resp, g_st.profile_name, sizeof(g_st.profile_name),
                          g_st.profile_id, sizeof(g_st.profile_id));
    free_secret(resp);
    resp = NULL;
    if (!ok) {
        chain_fail(err, err_sz, "Minecraft profile response was unexpected.");
        return false;
    }
    return true;
}

static void finish_signin(void) {
    char err[256] = "";
    if (!run_mc_chain(err, sizeof(err))) {
        set_error(err[0] ? err : "Sign-in failed.");
        return;
    }
    // 6. Persist tokens (0600, unique temp+fsync+rename) and finish.
    if (!save_account(g_mc_access, g_ms_refresh, g_ms_expires_at, g_ms_expires_in)) {
        set_error("Signed in, but could not save /data/tessel/account.json.");
        return;
    }
    logf("account saved for %s", g_st.profile_name);
    zero_transient_secrets();
    clear_code_display();

    g_st.state = AUTH_DONE;
    g_st.message[0] = '\0';
    uint64_t exp_s = g_ms_expires_in > 0 ? (uint64_t)g_ms_expires_in : 0;
    auth_refresh_on_success(&g_refresh, auth_mono_ms(), exp_s,
                            auth_refresh_default_config());
    logf("signed in as %s", g_st.profile_name);
}

void auth_init(void) {
    memset(&g_st, 0, sizeof(g_st));
    memset(&g_dc, 0, sizeof(g_dc));
    memset(g_client_id, 0, sizeof(g_client_id));
    memset(&g_refresh, 0, sizeof(g_refresh));
    g_ms_expires_at = 0;
    g_ms_expires_in = 0;
    g_st.state = AUTH_IDLE;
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

void auth_begin(void) {
    logf("auth_begin state=%d", (int)g_st.state);
    if (g_st.state == AUTH_WAITING) return;
    clear_code_display();
    g_st.message[0] = '\0';
    zero_secrets();
    g_ms_expires_at = 0;
    g_ms_expires_in = 0;
    memset(&g_refresh, 0, sizeof(g_refresh));
    if (!g_client_id[0]) {
        set_error("Missing client_id in /data/tessel/settings.cfg");
        return;
    }

    wipe_mem(g_form, sizeof(g_form));
    form_add(g_form, sizeof(g_form), "client_id", g_client_id);
    form_add(g_form, sizeof(g_form), "scope", "XboxLive.signin offline_access");

    char *resp = NULL;
    int st = 0, err = 0;
    logf("requesting device code");
    int rc = call_api(true, URL_DEVICECODE, g_form, "application/x-www-form-urlencoded",
                      NULL, &resp, &st, &err);
    wipe_mem(g_form, sizeof(g_form));
    if (rc != 0) {
        logf("devicecode failed http=%d err=0x%08x", st, (unsigned)err);
        free_secret(resp);
        set_error("Could not reach Microsoft sign-in.");
        return;
    }
    bool ok = dc_parse(resp, &g_dc);
    free_secret(resp);
    if (!ok) {
        set_error("Microsoft returned an unexpected device-code response.");
        return;
    }

    snprintf(g_st.user_code, sizeof(g_st.user_code), "%s", g_dc.user_code);
    snprintf(g_st.verify_uri, sizeof(g_st.verify_uri), "%s", g_dc.verify_uri);
    snprintf(g_st.message, sizeof(g_st.message), "Waiting for you to finish in a browser. Circle cancels.");
    g_st.state = AUTH_WAITING;
    g_frame = 0;
    g_poll_at = g_dc.interval * FRAMES_PER_SECOND;
    g_expire_at = g_dc.expires_in * FRAMES_PER_SECOND;
    g_net_failures = 0;
    logf("device code ready (interval=%ds, expires=%ds)", g_dc.interval, g_dc.expires_in);
}

void auth_cancel(void) {
    if (g_st.state != AUTH_WAITING) return;
    g_st.state = AUTH_IDLE;
    clear_code_display();
    snprintf(g_st.message, sizeof(g_st.message), "Sign-in cancelled.");
    zero_secrets();
    logf("sign-in cancelled");
}

void auth_tick(void) {
    auth_refresh_tick(&g_refresh, auth_mono_ms());
    if (g_st.state != AUTH_WAITING) return;

    g_frame++;
    if (g_frame < g_poll_at) return;
    if (g_frame > g_expire_at) {
        set_error("Sign-in code expired. Start again.");
        return;
    }

    logf("token poll");
    wipe_mem(g_form, sizeof(g_form));
    form_add(g_form, sizeof(g_form), "grant_type", "urn:ietf:params:oauth:grant-type:device_code");
    form_add(g_form, sizeof(g_form), "client_id", g_client_id);
    form_add(g_form, sizeof(g_form), "device_code", g_dc.device_code);

    char *resp = NULL;
    int st = 0, err = 0;
    int rc = call_api(true, URL_TOKEN, g_form, "application/x-www-form-urlencoded",
                      NULL, &resp, &st, &err);
    wipe_mem(g_form, sizeof(g_form));

    if (rc == 0) {
        int expires = 0;
        bool ok = oauth_token_parse(resp, g_ms_access, sizeof(g_ms_access),
                                    g_ms_refresh, sizeof(g_ms_refresh), &expires);
        free_secret(resp);
        if (!ok) {
            set_error("Microsoft returned an unexpected token response.");
            return;
        }
        g_ms_expires_in = expires > 0 ? expires : 0;
        g_ms_expires_at = auth_wall_s() + (uint64_t)g_ms_expires_in;
        logf("microsoft token ok");
        finish_signin();
        return;
    }

    if (st == 400) {
        char ecode[64];
        oauth_error_parse(resp, ecode, sizeof(ecode));
        free_secret(resp);
        if (strcmp(ecode, "authorization_pending") == 0) {
            logf("sign-in pending");
        } else if (strcmp(ecode, "slow_down") == 0) {
            g_dc.interval = auth_slow_down_interval_s(g_dc.interval, 5);
            logf("sign-in slow_down, interval=%ds", g_dc.interval);
        } else if (strcmp(ecode, "expired_token") == 0) {
            set_error("Sign-in code expired. Start again.");
            return;
        } else if (strcmp(ecode, "authorization_declined") == 0 ||
                   strcmp(ecode, "access_denied") == 0) {
            set_error("Sign-in was declined on the web page.");
            return;
        } else {
            char msg[160];
            snprintf(msg, sizeof(msg), "Microsoft sign-in error: %s", ecode[0] ? ecode : "unknown");
            set_error(msg);
            return;
        }
    } else if (st == 0) {
        free_secret(resp);
        g_net_failures++;
        logf("sign-in poll network error 0x%08x (%d)", (unsigned)err, g_net_failures);
        if (g_net_failures >= 5) {
            set_error("Network error while waiting for sign-in.");
            return;
        }
    } else {
        free_secret(resp);
        char msg[96];
        snprintf(msg, sizeof(msg), "Microsoft sign-in failed (HTTP %d).", st);
        set_error(msg);
        return;
    }
    g_poll_at = g_frame + g_dc.interval * FRAMES_PER_SECOND;
}

static void on_refresh_failure(AuthFailureClass fail) {
    AuthRefreshConfig cfg = auth_refresh_default_config();
    auth_refresh_on_failure(&g_refresh, auth_mono_ms(), fail, 5000, cfg);
    if (auth_refresh_should_wipe(fail)) {
        zero_secrets();
        g_ms_expires_at = 0;
        g_ms_expires_in = 0;
        if (unlink(ACCOUNT_PATH) == 0)
            logf("saved account cleared (sign-in required)");
        wipe_mem(g_st.profile_name, sizeof(g_st.profile_name));
        wipe_mem(g_st.profile_id, sizeof(g_st.profile_id));
        clear_code_display();
        g_st.state = AUTH_ERROR;
        snprintf(g_st.message, sizeof(g_st.message), "Sign-in expired. Sign in again.");
        logf("token refresh rejected: sign-in required");
    } else if (g_refresh.phase == AUTH_REFRESH_FAILED) {
        // Preserve the old saved account and refresh token on transient failures.
        g_st.state = AUTH_ERROR;
        snprintf(g_st.message, sizeof(g_st.message),
                 "Could not refresh sign-in. Check network and try again.");
        logf("token refresh failed after retries; saved account preserved");
    } else {
        if (g_st.state != AUTH_WAITING)
            snprintf(g_st.message, sizeof(g_st.message),
                     "Could not refresh sign-in; retrying...");
        logf("token refresh failed; retry %d scheduled", g_refresh.attempt);
    }
}

bool auth_refresh_pending(void) {
    auth_refresh_tick(&g_refresh, auth_mono_ms());
    return g_refresh.phase == AUTH_REFRESH_DUE;
}

bool auth_refresh_step(void) {
    AuthRefreshConfig cfg = auth_refresh_default_config();
    if (!auth_refresh_begin(&g_refresh)) return false;
    if (!g_client_id[0] || !g_ms_refresh[0]) {
        logf("token refresh unavailable (missing client_id or refresh token)");
        on_refresh_failure(AUTH_FAIL_FATAL);
        return false;
    }

    wipe_mem(g_form, sizeof(g_form));
    form_add(g_form, sizeof(g_form), "grant_type", "refresh_token");
    form_add(g_form, sizeof(g_form), "client_id", g_client_id);
    form_add(g_form, sizeof(g_form), "refresh_token", g_ms_refresh);
    form_add(g_form, sizeof(g_form), "scope", "XboxLive.signin offline_access");

    char *resp = NULL;
    int st = 0, err = 0;
    int rc = call_api(true, URL_TOKEN, g_form, "application/x-www-form-urlencoded",
                      NULL, &resp, &st, &err);
    wipe_mem(g_form, sizeof(g_form));

    if (rc == 0) {
        char new_access[sizeof(g_ms_access)];
        char new_refresh[sizeof(g_ms_refresh)];
        wipe_mem(new_access, sizeof(new_access));
        wipe_mem(new_refresh, sizeof(new_refresh));
        int expires = 0;
        bool ok = oauth_token_parse(resp, new_access, sizeof(new_access),
                                    new_refresh, sizeof(new_refresh), &expires);
        free_secret(resp);
        resp = NULL;
        if (!ok) {
            wipe_mem(new_access, sizeof(new_access));
            wipe_mem(new_refresh, sizeof(new_refresh));
            logf("token refresh parse failed");
            on_refresh_failure(AUTH_FAIL_RETRY);
            return false;
        }
        wipe_mem(g_ms_access, sizeof(g_ms_access));
        wipe_mem(g_ms_refresh, sizeof(g_ms_refresh));
        memcpy(g_ms_access, new_access, sizeof(g_ms_access));
        memcpy(g_ms_refresh, new_refresh, sizeof(g_ms_refresh));
        wipe_mem(new_access, sizeof(new_access));
        wipe_mem(new_refresh, sizeof(new_refresh));

        int exp_s = expires > 0 ? expires : 0;
        uint64_t issued_wall = auth_wall_s();
        uint64_t exp_at = issued_wall + (uint64_t)exp_s;
        logf("microsoft token refreshed (expires=%ds)", exp_s);

        char cerr[256] = "";
        if (!run_mc_chain(cerr, sizeof(cerr))) {
            logf("token refresh chain failed: %s", cerr);
            zero_transient_secrets();
            on_refresh_failure(AUTH_FAIL_RETRY);
            return false;
        }
        if (!save_account(g_mc_access, g_ms_refresh, exp_at, exp_s)) {
            logf("token refresh save failed");
            zero_transient_secrets();
            on_refresh_failure(AUTH_FAIL_RETRY);
            return false;
        }
        g_ms_expires_at = exp_at;
        g_ms_expires_in = exp_s;
        zero_transient_secrets();
        clear_code_display();
        g_st.state = AUTH_DONE;
        g_st.message[0] = '\0';
        auth_refresh_on_success(&g_refresh, auth_mono_ms(), (uint64_t)exp_s, cfg);
        logf("account refreshed for %s", g_st.profile_name);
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
    on_refresh_failure(fail);
    return false;
}

const AuthStatus *auth_status(void) {
    return &g_st;
}

// Offline account mode
static const char DEFAULT_OFFLINE_PROFILE_NAME[] = "OfflinePlayer";
static const char DEFAULT_OFFLINE_UUID[] = "06d83ff4-0129-4a4b-b97c-5c0e8f7d1234";
static const char OFFLINE_PROFILE_PATH[] = "/data/tessel/profiles/default_offline.json";
static const char OFFLINE_PROFILE_TMP_PATH[] = "/data/tessel/profiles/default_offline.json.tmp";

static bool g_offline_mode = false;
static char g_offline_name[64] = "OfflinePlayer";
static char g_offline_id[64] = "06d83ff4-0129-4a4b-b97c-5c0e8f7d1234";
static bool g_offline_initialized = true;

static bool write_offline_profile(const char *name, const char *id) {
    mkdir("/data/tessel/profiles", 0755);
    cJSON *root = cJSON_CreateObject();
    if (!root) return false;
    cJSON_AddStringToObject(root, "name", name);
    cJSON_AddStringToObject(root, "id", id);
    cJSON_AddStringToObject(root, "userType", "offline");
    cJSON_AddStringToObject(root, "accessToken", "");
    char *s = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!s) return false;

    int fd = open(OFFLINE_PROFILE_TMP_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        free(s);
        return false;
    }
    fchmod(fd, 0644);
    size_t len = strlen(s), off = 0;
    bool ok = true;
    while (off < len) {
        ssize_t w = write(fd, s + off, len - off);
        if (w <= 0) { ok = false; break; }
        off += (size_t)w;
    }
    close(fd);
    free(s);
    if (!ok) {
        unlink(OFFLINE_PROFILE_TMP_PATH);
        return false;
    }
    if (rename(OFFLINE_PROFILE_TMP_PATH, OFFLINE_PROFILE_PATH) != 0) {
        unlink(OFFLINE_PROFILE_TMP_PATH);
        return false;
    }
    return true;
}

// Create the default offline profile if it doesn't exist
static bool create_default_offline_profile(void) {
    return write_offline_profile(DEFAULT_OFFLINE_PROFILE_NAME, DEFAULT_OFFLINE_UUID);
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
    if (!id[0]) snprintf(id, sizeof(id), "%s", DEFAULT_OFFLINE_UUID);
    if (!write_offline_profile(clean, id)) {
        if (err && err_sz) snprintf(err, err_sz, "Could not save offline profile.");
        return false;
    }
    snprintf(g_offline_name, sizeof(g_offline_name), "%s", clean);
    snprintf(g_offline_id, sizeof(g_offline_id), "%s", id);
    snprintf(g_st.offline_name, sizeof(g_st.offline_name), "%s", clean);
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
