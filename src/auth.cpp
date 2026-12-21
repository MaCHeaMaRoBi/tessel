#include "auth.h"
#include "auth_codec.h"
#include "http.h"
#include "log.h"
#include "cJSON.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#define SETTINGS_PATH "/data/tessel/settings.cfg"
#define ACCOUNT_PATH "/data/tessel/account.json"
#define ACCOUNT_TMP_PATH "/data/tessel/account.json.tmp"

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

static void auth_offline_init_state(void);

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

static void zero_secrets(void) {
    wipe_mem(g_ms_access, sizeof(g_ms_access));
    wipe_mem(g_ms_refresh, sizeof(g_ms_refresh));
    wipe_mem(g_xbl_token, sizeof(g_xbl_token));
    wipe_mem(g_xsts_token, sizeof(g_xsts_token));
    wipe_mem(g_uhs, sizeof(g_uhs));
    wipe_mem(g_mc_access, sizeof(g_mc_access));
    wipe_mem(&g_dc, sizeof(g_dc));
    wipe_mem(g_form, sizeof(g_form));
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
    if (mc_profile_parse(buf, g_st.profile_name, sizeof(g_st.profile_name),
                         g_st.profile_id, sizeof(g_st.profile_id))) {
        logf("saved account loaded: %s", g_st.profile_name);
    } else {
        logf("saved account unreadable (parse)");
    }
    wipe_mem(buf, (size_t)sz + 1);
    free(buf);
}

static bool save_account(const char *mc_access, const char *refresh) {
    cJSON *root = cJSON_CreateObject();
    if (!root) return false;
    cJSON_AddStringToObject(root, "name", g_st.profile_name);
    cJSON_AddStringToObject(root, "id", g_st.profile_id);
    cJSON_AddStringToObject(root, "mc_access_token", mc_access);
    cJSON_AddStringToObject(root, "refresh_token", refresh);
    char *s = cJSON_PrintUnformatted(root);
    wipe_json_strings(root);
    cJSON_Delete(root);
    if (!s) return false;

    int flags = O_WRONLY | O_CREAT | O_TRUNC;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    int fd = open(ACCOUNT_TMP_PATH, flags, 0600);
    if (fd < 0) {
        free_secret(s);
        return false;
    }
    if (fchmod(fd, 0600) != 0) {
        close(fd);
        unlink(ACCOUNT_TMP_PATH);
        free_secret(s);
        return false;
    }
    size_t len = strlen(s), off = 0;
    bool ok = true;
    while (off < len) {
        ssize_t w = write(fd, s + off, len - off);
        if (w <= 0) { ok = false; break; }
        off += (size_t)w;
    }
    if (close(fd) != 0) ok = false;
    wipe_mem(s, len);
    free(s);
    if (!ok) {
        unlink(ACCOUNT_TMP_PATH);
        return false;
    }
    if (rename(ACCOUNT_TMP_PATH, ACCOUNT_PATH) != 0) {
        unlink(ACCOUNT_TMP_PATH);
        return false;
    }
    chmod(ACCOUNT_PATH, 0600);
    return true;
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

static void finish_signin(void) {
    char *resp = NULL;
    char *req = NULL;
    int st = 0, err = 0;
    int rc;
    long long xerr = 0;
    bool ok;

    // 1. Xbox Live authentication.
    req = xbl_request_body(g_ms_access);
    if (!req) { set_error("Out of memory."); return; }
    rc = call_api(true, URL_XBL, req, "application/json", NULL, &resp, &st, &err);
    free_secret(req);
    if (rc != 0) {
        logf("xbl auth failed http=%d err=0x%08x", st, (unsigned)err);
        free_secret(resp);
        set_error("Xbox Live sign-in failed (network).");
        return;
    }
    ok = jwt_response_parse(resp, g_xbl_token, sizeof(g_xbl_token),
                            g_uhs, sizeof(g_uhs), &xerr);
    free_secret(resp);
    resp = NULL;
    if (!ok) { set_error("Xbox Live returned an unexpected response."); return; }
    logf("xbl auth ok");

    // 2. XSTS authorization (Minecraft relying party).
    req = xsts_request_body(g_xbl_token);
    if (!req) { set_error("Out of memory."); return; }
    rc = call_api(true, URL_XSTS, req, "application/json", NULL, &resp, &st, &err);
    free_secret(req);
    if (rc != 0) {
        long long xe = 0;
        if (resp) jwt_response_parse(resp, NULL, 0, NULL, 0, &xe);
        logf("xsts failed http=%d xerr=%lld", st, xe);
        free_secret(resp);
        if (xe == 2148916233LL) set_error("No Xbox profile. Create one at xbox.com, then retry.");
        else if (xe == 2148916235LL) set_error("Xbox Live is not available in this region.");
        else if (xe == 2148916238LL) set_error("Child account: an adult must add it to a family.");
        else set_error("Xbox security token request failed.");
        return;
    }
    ok = jwt_response_parse(resp, g_xsts_token, sizeof(g_xsts_token),
                            g_uhs, sizeof(g_uhs), &xerr);
    free_secret(resp);
    resp = NULL;
    if (!ok) { set_error("XSTS returned an unexpected response."); return; }
    logf("xsts ok");

    // 3. Minecraft services login.
    req = mc_login_body(g_uhs, g_xsts_token);
    if (!req) { set_error("Out of memory."); return; }
    rc = call_api(true, URL_MC_LOGIN, req, "application/json", NULL, &resp, &st, &err);
    free_secret(req);
    if (rc != 0) {
        logf("mc login failed http=%d err=0x%08x", st, (unsigned)err);
        free_secret(resp);
        set_error("Minecraft login failed.");
        return;
    }
    ok = mc_token_parse(resp, g_mc_access, sizeof(g_mc_access));
    free_secret(resp);
    resp = NULL;
    if (!ok) { set_error("Minecraft login returned an unexpected response."); return; }
    logf("mc login ok");

    // 4. Ownership check (entitlements).
    rc = call_api(false, URL_MC_ENTITLEMENTS, NULL, NULL, g_mc_access, &resp, &st, &err);
    if (rc != 0) {
        logf("mc entitlements failed http=%d err=0x%08x", st, (unsigned)err);
        free_secret(resp);
        set_error(st == 401 ? "Minecraft rejected the login token."
                            : "Could not check Minecraft ownership.");
        return;
    }
    ok = mc_owns_game(resp);
    free_secret(resp);
    resp = NULL;
    if (!ok) {
        set_error("This Microsoft account does not own Minecraft: Java Edition.");
        return;
    }
    logf("entitlements: java edition owned");

    // 5. Profile (also proves the account has a Java username).
    rc = call_api(false, URL_MC_PROFILE, NULL, NULL, g_mc_access, &resp, &st, &err);
    if (rc != 0) {
        logf("mc profile failed http=%d err=0x%08x", st, (unsigned)err);
        free_secret(resp);
        set_error(st == 404 ? "No Minecraft Java profile. Pick a username at minecraft.net."
                            : "Could not read the Minecraft profile.");
        return;
    }
    ok = mc_profile_parse(resp, g_st.profile_name, sizeof(g_st.profile_name),
                          g_st.profile_id, sizeof(g_st.profile_id));
    free_secret(resp);
    resp = NULL;
    if (!ok) { set_error("Minecraft profile response was unexpected."); return; }

    // 6. Persist tokens (0600, temp+rename) and finish.
    if (!save_account(g_mc_access, g_ms_refresh)) {
        set_error("Signed in, but could not save /data/tessel/account.json.");
        return;
    }
    logf("account saved for %s", g_st.profile_name);
    zero_secrets();
    clear_code_display();

    g_st.state = AUTH_DONE;
    g_st.message[0] = '\0';
    logf("signed in as %s", g_st.profile_name);
}

void auth_init(void) {
    memset(&g_st, 0, sizeof(g_st));
    memset(&g_dc, 0, sizeof(g_dc));
    memset(g_client_id, 0, sizeof(g_client_id));
    g_st.state = AUTH_IDLE;
    zero_secrets();
    auth_offline_init_state();
    load_settings();
    load_account();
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
            g_dc.interval += 5;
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
