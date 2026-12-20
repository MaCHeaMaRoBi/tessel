#include "mc_version.h"

#include <cstring>
#include "cJSON.h"

static bool json_str(const cJSON *obj, const char *key, char *out, size_t sz) {
    if (!obj || !out || sz == 0) return false;
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!cJSON_IsString(v) || !v->valuestring || v->valuestring[0] == '\0') return false;
    size_t len = strlen(v->valuestring);
    if (len >= sz) return false;
    memcpy(out, v->valuestring, len + 1);
    return true;
}

static bool json_size(const cJSON *obj, const char *key, long long *out) {
    if (!obj || !out) return false;
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!cJSON_IsNumber(v) || v->valuedouble <= 0) return false;
    *out = (long long)v->valuedouble;
    return true;
}

static bool is_hex40(const char *s, size_t n) {
    if (!s || n != 40) return false;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        if (!ok) return false;
    }
    return true;
}

static bool safe_rel_path(const char *p) {
    if (!p || !p[0] || p[0] == '/') return false;
    const char *s = p;
    while (*s) {
        if (s[0] == '.' && s[1] == '.') return false;
        if (*s == '\\') return false;
        s++;
    }
    return true;
}

bool manifest_parse(const char *json, McVersion *out, int max, int *count) {
    if (count) *count = 0;
    if (!json || !out || max <= 0) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    bool ok = false;
    const cJSON *versions = cJSON_GetObjectItemCaseSensitive(root, "versions");
    if (cJSON_IsArray(versions)) {
        int n = 0;
        const cJSON *it = NULL;
        cJSON_ArrayForEach(it, versions) {
            if (n >= max) break;
            McVersion v;
            memset(&v, 0, sizeof(v));
            if (!json_str(it, "id", v.id, sizeof(v.id)) ||
                !json_str(it, "type", v.type, sizeof(v.type)) ||
                !json_str(it, "url", v.url, sizeof(v.url))) {
                continue;
            }
            out[n++] = v;
        }
        if (count) *count = n;
        ok = n > 0;
    }
    cJSON_Delete(root);
    return ok;
}

bool version_client_parse(const char *json, McClientFile *out) {
    if (!json || !out) return false;
    memset(out, 0, sizeof(*out));
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    bool ok = false;
    const cJSON *downloads = cJSON_GetObjectItemCaseSensitive(root, "downloads");
    const cJSON *client = downloads ? cJSON_GetObjectItemCaseSensitive(downloads, "client") : NULL;
    if (cJSON_IsObject(client)) {
        ok = json_str(client, "url", out->url, sizeof(out->url)) &&
             json_str(client, "sha1", out->sha1, sizeof(out->sha1)) &&
             is_hex40(out->sha1, strlen(out->sha1)) &&
             json_size(client, "size", &out->size);
    }
    cJSON_Delete(root);
    return ok;
}

bool version_asset_index_id(const char *json, char *out, size_t sz) {
    if (!json || !out || sz == 0) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    const cJSON *ai = cJSON_GetObjectItemCaseSensitive(root, "assetIndex");
    bool ok = cJSON_IsObject(ai) && json_str(ai, "id", out, sz);
    cJSON_Delete(root);
    return ok;
}

// Minecraft launcher rule evaluation for a Linux x86_64 target. Rules are
// applied in order; the last matching rule's action wins.
static bool rules_allow(const cJSON *rules) {
    if (!rules) return true;
    if (!cJSON_IsArray(rules)) return true;
    bool allow = false;
    const cJSON *r = NULL;
    cJSON_ArrayForEach(r, rules) {
        bool match = true;
        const cJSON *os = cJSON_GetObjectItemCaseSensitive(r, "os");
        if (cJSON_IsObject(os)) {
            const cJSON *name = cJSON_GetObjectItemCaseSensitive(os, "name");
            if (cJSON_IsString(name) && strcmp(name->valuestring, "linux") != 0) match = false;
            const cJSON *arch = cJSON_GetObjectItemCaseSensitive(os, "arch");
            if (cJSON_IsString(arch) && strcmp(arch->valuestring, "x86_64") != 0 &&
                strcmp(arch->valuestring, "amd64") != 0) match = false;
            if (cJSON_GetObjectItemCaseSensitive(os, "versionRange")) match = false;
        }
        if (cJSON_GetObjectItemCaseSensitive(r, "features")) match = false;
        if (!match) continue;
        const cJSON *act = cJSON_GetObjectItemCaseSensitive(r, "action");
        allow = cJSON_IsString(act) && strcmp(act->valuestring, "allow") == 0;
    }
    return allow;
}

bool version_lwjgl_version(const char *json, char *out, size_t sz) {
    if (!json || !out || sz == 0) return false;
    out[0] = '\0';
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    bool ok = false;
    const cJSON *libs = cJSON_GetObjectItemCaseSensitive(root, "libraries");
    if (cJSON_IsArray(libs)) {
        const cJSON *it = NULL;
        cJSON_ArrayForEach(it, libs) {
            const cJSON *name = cJSON_GetObjectItemCaseSensitive(it, "name");
            if (!cJSON_IsString(name) || !name->valuestring) continue;
            if (strncmp(name->valuestring, "org.lwjgl:lwjgl:", 16) != 0) continue;
            if (!rules_allow(cJSON_GetObjectItemCaseSensitive(it, "rules"))) continue;
            const char *ver = name->valuestring + 16;
            size_t n = strcspn(ver, ":");
            if (n == 0 || n >= sz) continue;
            memcpy(out, ver, n);
            out[n] = '\0';
            ok = true;
            break;
        }
    }
    cJSON_Delete(root);
    return ok;
}

bool version_plan_parse(const char *json, McLibrary *libs, int max_libs, int *nlibs,
                        McAssetIndex *ai, McLogConfig *log, bool *has_log) {
    if (nlibs) *nlibs = 0;
    if (has_log) *has_log = false;
    if (!json || !libs || !nlibs || !ai || !log || !has_log || max_libs <= 0) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;

    memset(ai, 0, sizeof(*ai));
    memset(log, 0, sizeof(*log));
    bool ok = false;

    const cJSON *ai_obj = cJSON_GetObjectItemCaseSensitive(root, "assetIndex");
    bool ai_ok = cJSON_IsObject(ai_obj) &&
        json_str(ai_obj, "id", ai->id, sizeof(ai->id)) &&
        json_str(ai_obj, "url", ai->url, sizeof(ai->url)) &&
        json_str(ai_obj, "sha1", ai->sha1, sizeof(ai->sha1)) &&
        is_hex40(ai->sha1, strlen(ai->sha1)) &&
        json_size(ai_obj, "size", &ai->size);

    const cJSON *lib_array = cJSON_GetObjectItemCaseSensitive(root, "libraries");
    if (ai_ok && cJSON_IsArray(lib_array)) {
        int n = 0;
        bool libs_ok = true;
        const cJSON *it = NULL;
        cJSON_ArrayForEach(it, lib_array) {
            if (!rules_allow(cJSON_GetObjectItemCaseSensitive(it, "rules"))) continue;
            const cJSON *downloads = cJSON_GetObjectItemCaseSensitive(it, "downloads");
            const cJSON *artifact = downloads ? cJSON_GetObjectItemCaseSensitive(downloads, "artifact") : NULL;
            if (!cJSON_IsObject(artifact)) continue;
            if (n >= max_libs) { libs_ok = false; break; }
            McLibrary lib;
            memset(&lib, 0, sizeof(lib));
            if (!json_str(artifact, "path", lib.path, sizeof(lib.path)) ||
                !safe_rel_path(lib.path) ||
                !json_str(artifact, "url", lib.url, sizeof(lib.url)) ||
                !json_str(artifact, "sha1", lib.sha1, sizeof(lib.sha1)) ||
                !is_hex40(lib.sha1, strlen(lib.sha1)) ||
                !json_size(artifact, "size", &lib.size)) {
                libs_ok = false;
                break;
            }
            libs[n++] = lib;
        }
        if (libs_ok) {
            *nlibs = n;
            ok = true;
        }
    }

    if (ok) {
        const cJSON *logging = cJSON_GetObjectItemCaseSensitive(root, "logging");
        const cJSON *cli = logging ? cJSON_GetObjectItemCaseSensitive(logging, "client") : NULL;
        const cJSON *file = cli ? cJSON_GetObjectItemCaseSensitive(cli, "file") : NULL;
        if (cJSON_IsObject(file)) {
            McLogConfig lc;
            memset(&lc, 0, sizeof(lc));
            if (json_str(file, "id", lc.id, sizeof(lc.id)) &&
                safe_rel_path(lc.id) &&
                json_str(file, "url", lc.url, sizeof(lc.url)) &&
                json_str(file, "sha1", lc.sha1, sizeof(lc.sha1)) &&
                is_hex40(lc.sha1, strlen(lc.sha1)) &&
                json_size(file, "size", &lc.size)) {
                *log = lc;
                *has_log = true;
            }
        }
    }

    cJSON_Delete(root);
    return ok;
}

bool asset_index_parse(const char *json, McAssetObject *out, int max, int *count) {
    if (count) *count = 0;
    if (!json || !out || max <= 0) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    bool ok = false;
    const cJSON *objects = cJSON_GetObjectItemCaseSensitive(root, "objects");
    if (cJSON_IsObject(objects)) {
        int n = 0;
        bool bad = false;
        const cJSON *it = NULL;
        cJSON_ArrayForEach(it, objects) {
            // Keys are logical asset names; the content hash is in each value.
            McAssetObject a;
            memset(&a, 0, sizeof(a));
            if (!cJSON_IsObject(it) ||
                !json_str(it, "hash", a.hash, sizeof(a.hash)) ||
                !is_hex40(a.hash, strlen(a.hash)) ||
                !json_size(it, "size", &a.size)) { bad = true; break; }
            if (n >= max) { bad = true; break; }
            out[n++] = a;
        }
        if (!bad && n > 0) {
            *count = n;
            ok = true;
        }
    }
    cJSON_Delete(root);
    return ok;
}
