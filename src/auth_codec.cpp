#include "auth_codec.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "cJSON.h"

static bool json_str(const cJSON *root, const char *key, char *out, size_t sz) {
    if (!root || !out || sz == 0) return false;
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(root, key);
    if (!cJSON_IsString(v) || !v->valuestring || v->valuestring[0] == '\0') return false;
    size_t len = strlen(v->valuestring);
    if (len >= sz) return false;
    memcpy(out, v->valuestring, len + 1);
    return true;
}

bool cfg_get_client_id(const char *cfg, char *out, size_t sz) {
    if (!cfg || !out || sz == 0) return false;
    out[0] = '\0';
    const char *p = cfg;
    while (*p) {
        const char *eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        while (len && (*p == ' ' || *p == '\t')) { p++; len--; }
        while (len && (p[len - 1] == '\r' || p[len - 1] == ' ' || p[len - 1] == '\t')) len--;
        if (len > 9 && strncmp(p, "client_id", 9) == 0) {
            size_t k = 9;
            while (k < len && (p[k] == ' ' || p[k] == '\t')) k++;
            if (k >= len || p[k] != '=') return false;
            k++;
            while (k < len && (p[k] == ' ' || p[k] == '\t')) k++;
            size_t end = len;
            while (end > k && (p[end - 1] == ' ' || p[end - 1] == '"')) end--;
            if (k < end && p[k] == '"') k++;
            size_t vlen = end > k ? end - k : 0;
            if (vlen == 0 || vlen >= sz) return false;
            for (size_t i = 0; i < vlen; i++) {
                if (p[k + i] <= ' ' || p[k + i] == '"') return false;
            }
            memcpy(out, p + k, vlen);
            out[vlen] = '\0';
            return true;
        }
        if (!eol) break;
        p = eol + 1;
    }
    return false;
}

static void append_encoded(char *buf, size_t sz, const char *val) {
    static const char hex[] = "0123456789ABCDEF";
    size_t o = strlen(buf);
    for (const unsigned char *p = (const unsigned char *)val; *p && o + 4 < sz; p++) {
        unsigned char c = *p;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            buf[o++] = (char)c;
        } else {
            buf[o++] = '%';
            buf[o++] = hex[c >> 4];
            buf[o++] = hex[c & 15];
        }
    }
    buf[o] = '\0';
}

void form_add(char *buf, size_t sz, const char *key, const char *val) {
    size_t o = strlen(buf);
    if (o && o + 1 < sz) {
        buf[o++] = '&';
        buf[o] = '\0';
    }
    // keys used here are fixed literal names, no encoding needed
    o = strlen(buf);
    if (o + strlen(key) + 2 < sz) {
        snprintf(buf + o, sz - o, "%s=", key);
    }
    append_encoded(buf, sz, val);
}

bool dc_parse(const char *json, AuthDeviceCode *out) {
    if (!json || !out) return false;
    memset(out, 0, sizeof(*out));
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    bool ok = json_str(root, "device_code", out->device_code, sizeof(out->device_code)) &&
              json_str(root, "user_code", out->user_code, sizeof(out->user_code)) &&
              json_str(root, "verification_uri", out->verify_uri, sizeof(out->verify_uri));
    const cJSON *iv = cJSON_GetObjectItemCaseSensitive(root, "interval");
    const cJSON *ex = cJSON_GetObjectItemCaseSensitive(root, "expires_in");
    out->interval = (cJSON_IsNumber(iv) && iv->valueint > 0) ? iv->valueint : 5;
    if (out->interval < 2) out->interval = 2;
    out->expires_in = (cJSON_IsNumber(ex) && ex->valueint > 0) ? ex->valueint : 900;
    cJSON_Delete(root);
    return ok;
}

bool oauth_token_parse(const char *json, char *access, size_t asz,
                       char *refresh, size_t rsz, int *expires_in) {
    if (!json) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    bool ok = json_str(root, "access_token", access, asz) &&
              json_str(root, "refresh_token", refresh, rsz);
    const cJSON *ex = cJSON_GetObjectItemCaseSensitive(root, "expires_in");
    if (expires_in) *expires_in = cJSON_IsNumber(ex) ? ex->valueint : 0;
    cJSON_Delete(root);
    return ok;
}

bool oauth_error_parse(const char *json, char *code, size_t csz) {
    if (!code || csz == 0) return false;
    code[0] = '\0';
    if (!json) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    bool ok = json_str(root, "error", code, csz);
    cJSON_Delete(root);
    return ok;
}

static char *print_json(cJSON *root) {
    if (!root) return NULL;
    char *s = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    return s;
}

char *xbl_request_body(const char *ms_access_token) {
    cJSON *root = cJSON_CreateObject();
    if (!root) return NULL;
    cJSON *props = cJSON_AddObjectToObject(root, "Properties");
    cJSON_AddStringToObject(props, "AuthMethod", "RPS");
    cJSON_AddStringToObject(props, "SiteName", "user.auth.xboxlive.com");
    size_t n = strlen(ms_access_token) + 3;
    char *ticket = (char *)malloc(n);
    if (!ticket) { cJSON_Delete(root); return NULL; }
    snprintf(ticket, n, "d=%s", ms_access_token);
    cJSON_AddStringToObject(props, "RpsTicket", ticket);
    free(ticket);
    cJSON_AddStringToObject(root, "RelyingParty", "http://auth.xboxlive.com");
    cJSON_AddStringToObject(root, "TokenType", "JWT");
    return print_json(root);
}

char *xsts_request_body(const char *xbl_token) {
    cJSON *root = cJSON_CreateObject();
    if (!root) return NULL;
    cJSON *props = cJSON_AddObjectToObject(root, "Properties");
    cJSON_AddStringToObject(props, "SandboxId", "RETAIL");
    cJSON *tokens = cJSON_AddArrayToObject(props, "UserTokens");
    cJSON_AddItemToArray(tokens, cJSON_CreateString(xbl_token));
    cJSON_AddStringToObject(root, "RelyingParty", "rp://api.minecraftservices.com/");
    cJSON_AddStringToObject(root, "TokenType", "JWT");
    return print_json(root);
}

char *mc_login_body(const char *uhs, const char *xsts_token) {
    cJSON *root = cJSON_CreateObject();
    if (!root) return NULL;
    size_t n = strlen(uhs) + strlen(xsts_token) + 16;
    char *ident = (char *)malloc(n);
    if (!ident) { cJSON_Delete(root); return NULL; }
    snprintf(ident, n, "XBL3.0 x=%s;%s", uhs, xsts_token);
    cJSON_AddStringToObject(root, "identityToken", ident);
    free(ident);
    return print_json(root);
}

bool jwt_response_parse(const char *json, char *token, size_t tsz,
                        char *uhs, size_t usz, long long *xerr) {
    if (xerr) *xerr = 0;
    if (token && tsz) token[0] = '\0';
    if (uhs && usz) uhs[0] = '\0';
    if (!json) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    bool ok = json_str(root, "Token", token, tsz);
    const cJSON *claims = cJSON_GetObjectItemCaseSensitive(root, "DisplayClaims");
    const cJSON *xui = claims ? cJSON_GetObjectItemCaseSensitive(claims, "xui") : NULL;
    const cJSON *first = cJSON_IsArray(xui) ? cJSON_GetArrayItem(xui, 0) : NULL;
    if (first) ok = ok && json_str(first, "uhs", uhs, usz);
    const cJSON *xe = cJSON_GetObjectItemCaseSensitive(root, "XErr");
    if (xerr && cJSON_IsNumber(xe)) *xerr = (long long)xe->valuedouble;
    cJSON_Delete(root);
    return ok;
}

bool mc_token_parse(const char *json, char *access, size_t sz) {
    if (!json) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    bool ok = json_str(root, "access_token", access, sz);
    cJSON_Delete(root);
    return ok;
}

bool mc_owns_game(const char *json) {
    if (!json) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    bool owns = false;
    const cJSON *items = cJSON_GetObjectItemCaseSensitive(root, "items");
    if (cJSON_IsArray(items)) {
        const cJSON *it = NULL;
        cJSON_ArrayForEach(it, items) {
            const cJSON *name = cJSON_GetObjectItemCaseSensitive(it, "name");
            if (!cJSON_IsString(name) || !name->valuestring) continue;
            if (strcmp(name->valuestring, "game_minecraft") == 0 ||
                strcmp(name->valuestring, "product_minecraft") == 0) {
                owns = true;
                break;
            }
        }
    }
    cJSON_Delete(root);
    return owns;
}

bool mc_profile_parse(const char *json, char *name, size_t nsz,
                      char *id, size_t isz) {
    if (!json) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    bool ok = json_str(root, "name", name, nsz) &&
              json_str(root, "id", id, isz);
    cJSON_Delete(root);
    return ok;
}

bool offline_name_valid(const char *name) {
    if (!name) return false;
    size_t n = 0;
    for (const char *p = name; *p; p++, n++) {
        unsigned char c = (unsigned char)*p;
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '_';
        if (!ok) return false;
        if (n >= 16) return false;
    }
    return n >= 1;
}
