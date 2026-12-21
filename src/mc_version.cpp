#include "mc_version.h"

#include <cstdio>
#include <cstring>
#include "cJSON.h"

bool mc_id_valid(const char *id, size_t max_field_size) {
    if (!id || max_field_size < 2) return false;
    size_t n = 0;
    while (n < max_field_size && id[n] != '\0') n++;
    if (n == 0 || n >= max_field_size) return false;
    if (id[0] == '.') return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)id[i];
        if (c < 0x20 || c >= 0x7f) return false;
        if (c == '/' || c == '\\') return false;
        if (c == '.' && i + 1 < n && id[i + 1] == '.') return false;
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-' ||
                  c == '+' || c == ' ';
        if (!ok) return false;
    }
    return true;
}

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
    if (!cJSON_IsNumber(v)) return false;
    double d = v->valuedouble;
    // Reject NaN, infinities, negatives, fractions and absurd sizes before
    // casting to an integer type.
    if (!(d >= 1.0) || d > 4294967296.0) return false; // 4 GiB sanity cap
    long long n = (long long)d;
    if ((double)n != d) return false;
    *out = n;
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
        unsigned char c = (unsigned char)*s;
        if (c < 0x20 || c >= 0x7f) return false;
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
                !mc_id_valid(v.id, sizeof(v.id)) ||
                !json_str(it, "type", v.type, sizeof(v.type)) ||
                !json_str(it, "url", v.url, sizeof(v.url))) {
                continue;
            }
            // Manifest v2 entries carry the version JSON SHA-1 (and sometimes
            // size); missing optional fields are tolerated for older formats.
            const cJSON *sha = cJSON_GetObjectItemCaseSensitive(it, "sha1");
            if (sha &&
                (!json_str(it, "sha1", v.sha1, sizeof(v.sha1)) ||
                 !is_hex40(v.sha1, strlen(v.sha1)))) {
                continue;
            }
            const cJSON *sz = cJSON_GetObjectItemCaseSensitive(it, "size");
            if (sz && !json_size(it, "size", &v.size)) continue;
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
    out[0] = '\0';
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    const cJSON *ai = cJSON_GetObjectItemCaseSensitive(root, "assetIndex");
    bool ok = cJSON_IsObject(ai) && json_str(ai, "id", out, sz);
    if (ok && !mc_id_valid(out, sz < 64 ? sz : 64)) ok = false;
    if (!ok) out[0] = '\0';
    cJSON_Delete(root);
    return ok;
}

// Minecraft launcher rule evaluation for a Linux x86_64 target. Rules are
// applied in order; the last matching rule's action wins.
static bool rules_allow(const cJSON *rules) {
    if (!rules) return true;
    if (!cJSON_IsArray(rules)) return false;
    bool allow = false;
    const cJSON *r = NULL;
    cJSON_ArrayForEach(r, rules) {
        if (!cJSON_IsObject(r)) return false;
        bool match = true;
        const cJSON *os = cJSON_GetObjectItemCaseSensitive(r, "os");
        if (os) {
            if (!cJSON_IsObject(os)) return false;
            const cJSON *name = cJSON_GetObjectItemCaseSensitive(os, "name");
            if (name) {
                if (!cJSON_IsString(name) || !name->valuestring) return false;
                if (strcmp(name->valuestring, "linux") != 0) match = false;
            }
            const cJSON *arch = cJSON_GetObjectItemCaseSensitive(os, "arch");
            if (arch) {
                if (!cJSON_IsString(arch) || !arch->valuestring) return false;
                if (strcmp(arch->valuestring, "x86_64") != 0 &&
                    strcmp(arch->valuestring, "amd64") != 0) match = false;
            }
            // OS version ranges cannot be evaluated on Orbis; skip such rules
            // conservatively.
            if (cJSON_GetObjectItemCaseSensitive(os, "versionRange")) match = false;
        }
        if (cJSON_GetObjectItemCaseSensitive(r, "features")) match = false;
        if (!match) continue;
        const cJSON *act = cJSON_GetObjectItemCaseSensitive(r, "action");
        if (!cJSON_IsString(act) || !act->valuestring) return false;
        allow = strcmp(act->valuestring, "allow") == 0;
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

static bool has_library_prefix(const cJSON *root, const char *prefix, bool require_rules_allow) {
    const cJSON *libs = cJSON_GetObjectItemCaseSensitive(root, "libraries");
    if (!cJSON_IsArray(libs)) return false;
    size_t plen = strlen(prefix);
    const cJSON *it = NULL;
    cJSON_ArrayForEach(it, libs) {
        const cJSON *name = cJSON_GetObjectItemCaseSensitive(it, "name");
        if (!cJSON_IsString(name) || !name->valuestring) continue;
        if (strncmp(name->valuestring, prefix, plen) != 0) continue;
        if (require_rules_allow &&
            !rules_allow(cJSON_GetObjectItemCaseSensitive(it, "rules")))
            continue;
        return true;
    }
    return false;
}

bool version_native_classify(const char *json, McNativeClassification *out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    out->plan = MC_NATIVE_UNSUPPORTED_UNKNOWN;
    if (!json) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;

    static const char CORE[] = "org.lwjgl:lwjgl:";
    static const char GLFW[] = "org.lwjgl:lwjgl-glfw:";
    static const char SDL[] = "org.lwjgl:lwjgl-sdl:";
    static const char LEGACY2[] = "org.lwjgl.lwjgl:lwjgl:";
    const size_t core_len = sizeof(CORE) - 1;
    const size_t glfw_len = sizeof(GLFW) - 1;
    const size_t sdl_len = sizeof(SDL) - 1;
    const size_t legacy2_len = sizeof(LEGACY2) - 1;

    bool have_lwjgl = false;
    bool have_glfw = false;
    bool have_sdl = false;
    bool have_lwjgl2 = false;
    const cJSON *libs = cJSON_GetObjectItemCaseSensitive(root, "libraries");
    if (cJSON_IsArray(libs)) {
        const cJSON *it = NULL;
        cJSON_ArrayForEach(it, libs) {
            const cJSON *name = cJSON_GetObjectItemCaseSensitive(it, "name");
            if (!cJSON_IsString(name) || !name->valuestring) continue;
            if (!rules_allow(cJSON_GetObjectItemCaseSensitive(it, "rules"))) continue;
            const char *n = name->valuestring;
            if (!have_lwjgl && strncmp(n, CORE, core_len) == 0) {
                const char *ver = n + core_len;
                size_t len = strcspn(ver, ":");
                if (len > 0 && len < sizeof(out->lwjgl_version)) {
                    memcpy(out->lwjgl_version, ver, len);
                    out->lwjgl_version[len] = '\0';
                    have_lwjgl = true;
                }
            } else if (strncmp(n, GLFW, glfw_len) == 0) {
                have_glfw = true;
            } else if (strncmp(n, SDL, sdl_len) == 0) {
                have_sdl = true;
            } else if (strncmp(n, LEGACY2, legacy2_len) == 0) {
                have_lwjgl2 = true;
            }
        }
    }

    if (have_sdl && have_glfw)
        snprintf(out->windowing, sizeof(out->windowing), "both");
    else if (have_glfw)
        snprintf(out->windowing, sizeof(out->windowing), "glfw");
    else if (have_sdl)
        snprintf(out->windowing, sizeof(out->windowing), "sdl");

    if (!have_lwjgl) {
        // Keep the historical behavior when no org.lwjgl:lwjgl 3 entry is
        // present: report LWJGL 2 if its legacy coordinates appear.
        out->plan = (have_lwjgl2 || has_library_prefix(root, LEGACY2, true))
                        ? MC_NATIVE_UNSUPPORTED_LWJGL2
                        : MC_NATIVE_UNSUPPORTED_UNKNOWN;
    } else if (have_sdl && have_glfw) {
        out->plan = MC_NATIVE_UNSUPPORTED_UNKNOWN;
    } else if (strcmp(out->lwjgl_version, "3.2.2") == 0) {
        out->plan = MC_NATIVE_LEGACY_322;
    } else if (have_sdl && strncmp(out->lwjgl_version, "3.4.", 4) == 0) {
        out->plan = MC_NATIVE_MODERN_SDL;
    } else if (have_glfw) {
        if (strcmp(out->lwjgl_version, "3.1.6") == 0)
            out->plan = MC_NATIVE_GLFW_316;
        else if (strcmp(out->lwjgl_version, "3.2.1") == 0)
            out->plan = MC_NATIVE_GLFW_321;
        else if (strcmp(out->lwjgl_version, "3.3.1") == 0)
            out->plan = MC_NATIVE_GLFW_331;
        else if (strcmp(out->lwjgl_version, "3.3.2") == 0)
            out->plan = MC_NATIVE_GLFW_332;
        else if (strcmp(out->lwjgl_version, "3.3.3") == 0)
            out->plan = MC_NATIVE_GLFW_333;
        else
            out->plan = MC_NATIVE_UNSUPPORTED_GLFW;
    } else {
        out->plan = MC_NATIVE_UNSUPPORTED_UNKNOWN;
    }
    cJSON_Delete(root);
    return true;
}

McNativePlan version_native_plan(const char *json) {
    McNativeClassification info;
    if (!version_native_classify(json, &info))
        return MC_NATIVE_UNSUPPORTED_UNKNOWN;
    return info.plan;
}

bool mc_native_plan_supported(McNativePlan plan) {
    switch (plan) {
        case MC_NATIVE_LEGACY_322:
        case MC_NATIVE_MODERN_SDL:
        case MC_NATIVE_GLFW_316:
        case MC_NATIVE_GLFW_321:
        case MC_NATIVE_GLFW_331:
        case MC_NATIVE_GLFW_332:
        case MC_NATIVE_GLFW_333:
            return true;
        default:
            return false;
    }
}

const char *mc_native_plan_name(McNativePlan plan) {
    switch (plan) {
        case MC_NATIVE_LEGACY_322: return "legacy-3.2.2";
        case MC_NATIVE_MODERN_SDL: return "modern-sdl";
        case MC_NATIVE_GLFW_316: return "glfw-3.1.6";
        case MC_NATIVE_GLFW_321: return "glfw-3.2.1";
        case MC_NATIVE_GLFW_331: return "glfw-3.3.1";
        case MC_NATIVE_GLFW_332: return "glfw-3.3.2";
        case MC_NATIVE_GLFW_333: return "glfw-3.3.3";
        case MC_NATIVE_UNSUPPORTED_LWJGL2: return "unsupported-lwjgl2";
        case MC_NATIVE_UNSUPPORTED_GLFW: return "unsupported-glfw";
        default: return "unsupported-unknown";
    }
}

const char *mc_native_plan_set_id(McNativePlan plan) {
    return mc_native_plan_name(plan);
}

const char *mc_native_plan_label(McNativePlan plan) {
    switch (plan) {
        case MC_NATIVE_LEGACY_322: return "GLFW 3.2.2";
        case MC_NATIVE_MODERN_SDL: return "SDL3 modern";
        case MC_NATIVE_GLFW_316: return "GLFW 3.1.6";
        case MC_NATIVE_GLFW_321: return "GLFW 3.2.1";
        case MC_NATIVE_GLFW_331: return "GLFW 3.3.1";
        case MC_NATIVE_GLFW_332: return "GLFW 3.3.2";
        case MC_NATIVE_GLFW_333: return "GLFW 3.3.3";
        case MC_NATIVE_UNSUPPORTED_LWJGL2: return "LWJGL 2 (unsupported)";
        case MC_NATIVE_UNSUPPORTED_GLFW: return "GLFW (unsupported)";
        default: return "unknown (unsupported)";
    }
}

bool mc_native_plan_dir(McNativePlan plan, const char *natives_root,
                        char *out, size_t out_sz) {
    if (out && out_sz) out[0] = '\0';
    if (!out || out_sz == 0 || !natives_root || !natives_root[0]) return false;
    const char *suffix = NULL;
    switch (plan) {
        case MC_NATIVE_MODERN_SDL: suffix = ""; break;
        case MC_NATIVE_LEGACY_322: suffix = "-lwjgl/3.2.2"; break;
        case MC_NATIVE_GLFW_316: suffix = "-lwjgl/3.1.6"; break;
        case MC_NATIVE_GLFW_321: suffix = "-lwjgl/3.2.1"; break;
        case MC_NATIVE_GLFW_331: suffix = "-lwjgl/3.3.1"; break;
        case MC_NATIVE_GLFW_332: suffix = "-lwjgl/3.3.2"; break;
        case MC_NATIVE_GLFW_333: suffix = "-lwjgl/3.3.3"; break;
        default: return false;
    }
    int n = snprintf(out, out_sz, "%s%s", natives_root, suffix);
    if (n < 0 || (size_t)n >= out_sz) {
        out[0] = '\0';
        return false;
    }
    return true;
}

void mc_native_unsupported_status(const char *version_id,
                                  const McNativeClassification *info,
                                  char *out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    const char *vid = (version_id && version_id[0]) ? version_id : "This version";
    if (!info) {
        snprintf(out, out_sz, "Minecraft %s is not supported yet (unknown LWJGL)", vid);
        return;
    }
    switch (info->plan) {
        case MC_NATIVE_UNSUPPORTED_LWJGL2:
            snprintf(out, out_sz, "Minecraft %s is not supported yet (LWJGL 2)", vid);
            return;
        case MC_NATIVE_UNSUPPORTED_GLFW:
            if (info->lwjgl_version[0])
                snprintf(out, out_sz,
                         "Minecraft %s is not supported yet (LWJGL %s GLFW)",
                         vid, info->lwjgl_version);
            else
                snprintf(out, out_sz, "Minecraft %s is not supported yet (GLFW)", vid);
            return;
        default:
            if (info->lwjgl_version[0])
                snprintf(out, out_sz, "Minecraft %s is not supported yet (LWJGL %s)",
                         vid, info->lwjgl_version);
            else
                snprintf(out, out_sz,
                         "Minecraft %s is not supported yet (unknown LWJGL)", vid);
            return;
    }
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
        mc_id_valid(ai->id, sizeof(ai->id)) &&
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
            const char *key = it ? it->string : NULL;
            if (!key || !key[0] || strlen(key) >= 512) { bad = true; break; }
            for (const char *k = key; *k; k++) {
                unsigned char kc = (unsigned char)*k;
                if (kc < 0x20 || kc == 0x7f) { bad = true; break; }
            }
            if (bad) break;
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
