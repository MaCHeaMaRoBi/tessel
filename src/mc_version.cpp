#include "mc_version.h"

#include <cstdio>
#include <cstring>
#include "cJSON.h"

static const char *const PRE_1_6_RELEASES[] = {
    "1.0", "1.1", "1.2.1", "1.2.2", "1.2.3", "1.2.4", "1.2.5",
    "1.3.1", "1.3.2", "1.4.2", "1.4.4", "1.4.5", "1.4.6", "1.4.7",
    "1.5.1", "1.5.2",
};

bool mc_version_is_pre_1_6_release(const char *version_id) {
    if (!version_id || !version_id[0]) return false;
    for (size_t i = 0; i < sizeof(PRE_1_6_RELEASES) /
                               sizeof(PRE_1_6_RELEASES[0]); i++)
        if (strcmp(version_id, PRE_1_6_RELEASES[i]) == 0) return true;
    return false;
}

static bool lwjgl2_release_id_supported(const char *id);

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

// Minecraft 26.2 is the LWJGL 3.4.1 GLFW family that requires Vulkan
// (GLFWVulkan); 26.3-snapshot-1..3 use the same metadata modules and become
// Experimental on the same 3.4.1 set. Later 26.3 snapshots moved to Modern SDL.
bool mc_version_id_uses_glfw341_vulkan(const char *id) {
    if (!id || !id[0]) return false;
    if (strncmp(id, "26.2", 4) == 0) {
        char c = id[4];
        if (c == '\0' || c == '-' || c == '.') return true;
    }
    return strcmp(id, "26.3-snapshot-1") == 0 ||
           strcmp(id, "26.3-snapshot-2") == 0 ||
           strcmp(id, "26.3-snapshot-3") == 0;
}

bool mc_version_id_requires_vulkan_launch_arg(const char *id) {
    if (mc_version_id_uses_glfw341_vulkan(id)) return true;
    if (!id || strncmp(id, "26.3", 4) != 0) return false;
    char c = id[4];
    return c == '\0' || c == '-' || c == '.';
}

bool mc_version_id_opengl_backend_viable(const char *id) {
    return id && strcmp(id, "26.4.1") == 0;
}

bool mc_version_id_supports_online_skins(const char *id) {
    return id && (strcmp(id, "1.21.11") == 0 || strcmp(id, "26.4.1") == 0);
}

bool mc_version_id_supports_native_controller(const char *id) {
    return id && strcmp(id, "1.21.11") == 0;
}

bool version_native_classify(const char *json, McNativeClassification *out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    out->plan = MC_NATIVE_UNSUPPORTED_UNKNOWN;
    if (!json) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;

    const cJSON *id_item = cJSON_GetObjectItemCaseSensitive(root, "id");
    const char *version_id =
        cJSON_IsString(id_item) ? id_item->valuestring : NULL;

    static const char CORE[] = "org.lwjgl:lwjgl:";
    static const char GLFW[] = "org.lwjgl:lwjgl-glfw:";
    static const char SDL[] = "org.lwjgl:lwjgl-sdl:";
    static const char VULKAN[] = "org.lwjgl:lwjgl-vulkan:";
    static const char LEGACY2[] = "org.lwjgl.lwjgl:lwjgl:";
    const size_t core_len = sizeof(CORE) - 1;
    const size_t glfw_len = sizeof(GLFW) - 1;
    const size_t sdl_len = sizeof(SDL) - 1;
    const size_t vulkan_len = sizeof(VULKAN) - 1;
    const size_t legacy2_len = sizeof(LEGACY2) - 1;

    bool have_lwjgl = false;
    bool have_glfw = false;
    bool have_sdl = false;
    bool have_lwjgl_vulkan = false;
    bool have_lwjgl2 = false;
    bool have_lwjgl2_29 = false;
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
            } else if (strncmp(n, VULKAN, vulkan_len) == 0) {
                have_lwjgl_vulkan = true;
            } else if (strncmp(n, LEGACY2, legacy2_len) == 0) {
                have_lwjgl2 = true;
                const char *lver = n + legacy2_len;
                if (strncmp(lver, "2.9.", 4) == 0)
                    have_lwjgl2_29 = true;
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
        // Legacy LWJGL 2 coordinates are supported only for the numeric
        // 1.6.4-1.12.2 release range with a 2.9.x core. Other LWJGL 2 metadata
        // (1.6.1/1.6.2 and earlier, snapshots, pre-releases) stays refused.
        if (have_lwjgl2_29 &&
            (lwjgl2_release_id_supported(version_id) ||
             mc_version_is_pre_1_6_release(version_id)))
            out->plan = MC_NATIVE_LWJGL2;
        else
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
        else if (strcmp(out->lwjgl_version, "3.4.1") == 0 &&
                 (!have_lwjgl_vulkan || mc_version_id_uses_glfw341_vulkan(version_id)))
            out->plan = MC_NATIVE_GLFW_341;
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
        case MC_NATIVE_GLFW_341:
        case MC_NATIVE_LWJGL2:
            return true;
        default:
            return false;
    }
}

bool mc_native_plan_uses_lwjgl3(McNativePlan plan) {
    switch (plan) {
        case MC_NATIVE_LEGACY_322:
        case MC_NATIVE_MODERN_SDL:
        case MC_NATIVE_GLFW_316:
        case MC_NATIVE_GLFW_321:
        case MC_NATIVE_GLFW_331:
        case MC_NATIVE_GLFW_332:
        case MC_NATIVE_GLFW_333:
        case MC_NATIVE_GLFW_341:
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
        case MC_NATIVE_GLFW_341: return "glfw-3.4.1";
        case MC_NATIVE_LWJGL2: return "lwjgl2-2.9.x";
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
        case MC_NATIVE_GLFW_341: return "GLFW 3.4.1";
        case MC_NATIVE_LWJGL2: return "LWJGL 2.9.x";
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
        case MC_NATIVE_GLFW_341: suffix = "-lwjgl/3.4.1"; break;
        case MC_NATIVE_LWJGL2: suffix = "-lwjgl/2.9.x"; break;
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

// ---------------------------------------------------------------------------
// Hardware-confirmed version list and manifest-only status helpers.
// ---------------------------------------------------------------------------

// Single authoritative list matching README.md "Hardware-confirmed".
const char *const MC_CONFIRMED_VERSIONS[] = {
    "26.4.1",
    "26.3",
    "1.16.5",
    "1.13.2",
    "1.14.2",
    "1.20.1",
    "1.20.4",
    "1.21.11",
    "24w03a",
    "1.20.5",
    "1.18.2",
    "1.19.4",
    "1.14 Pre-Release 3",
    "1.14.3-pre1",
    "26.1-snapshot-7",
    "26.1",
    "26.2",
    "1.12.2",
    "1.7.10",
    "1.6.4",
    "1.5.2",
    "1.4.7",
    "1.3.2",
    "1.2.5",
    "1.1",
    "1.0",
    "26.3-snapshot-1",
    "26.3-snapshot-2",
    "26.3-snapshot-3",
};
const size_t MC_CONFIRMED_VERSION_COUNT =
    sizeof(MC_CONFIRMED_VERSIONS) / sizeof(MC_CONFIRMED_VERSIONS[0]);

bool mc_version_is_confirmed(const char *id) {
    if (!id || !id[0]) return false;
    for (size_t i = 0; i < MC_CONFIRMED_VERSION_COUNT; i++) {
        if (strcmp(id, MC_CONFIRMED_VERSIONS[i]) == 0) return true;
    }
    return false;
}

bool mc_version_visible_for_ui(const char *type, bool show_snapshots) {
    if (show_snapshots) return true;
    return !type || strcmp(type, "snapshot") != 0;
}

static char mc_ascii_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

// Finds the first integer following a case-insensitive tag inside a version
// suffix (e.g. "-pre4", " Pre-Release 3", "-rc-4", "-snapshot-10").
static bool suffix_tag_number(const char *suffix, const char *tag, int *out) {
    if (!suffix || !tag || !tag[0] || !out) return false;
    for (const char *p = suffix; *p; p++) {
        const char *a = p;
        const char *b = tag;
        while (*a && *b &&
               mc_ascii_lower(*a) == mc_ascii_lower(*b)) {
            a++;
            b++;
        }
        if (*b) continue;
        while (*a == ' ' || *a == '-' || *a == '_') a++;
        if (*a < '0' || *a > '9') continue;
        int v = 0;
        while (*a >= '0' && *a <= '9') {
            if (v < 100000) v = v * 10 + (*a - '0');
            a++;
        }
        *out = v;
        return true;
    }
    return false;
}

static bool suffix_pre_number(const char *suffix, int *out) {
    if (suffix_tag_number(suffix, "pre-release", out)) return true;
    return suffix_tag_number(suffix, "pre", out);
}

static bool parse_weekly_id(const char *id, int *year, int *week) {
    if (!id || !year || !week) return false;
    if (!(id[0] >= '0' && id[0] <= '9') ||
        !(id[1] >= '0' && id[1] <= '9') ||
        id[2] != 'w' ||
        !(id[3] >= '0' && id[3] <= '9') ||
        !(id[4] >= '0' && id[4] <= '9')) {
        return false;
    }
    *year = (id[0] - '0') * 10 + (id[1] - '0');
    *week = (id[3] - '0') * 10 + (id[4] - '0');
    return true;
}

static bool parse_dotted_version(const char *id, int *parts, int max_parts,
                                 int *nparts, const char **suffix) {
    if (!id || !id[0] || !parts || max_parts <= 0 || !nparts || !suffix)
        return false;
    if (id[0] < '0' || id[0] > '9') return false;
    const char *p = id;
    int n = 0;
    for (;;) {
        if (n >= max_parts) return false;
        int v = 0;
        int digits = 0;
        while (*p >= '0' && *p <= '9') {
            v = v * 10 + (*p - '0');
            p++;
            if (++digits > 6) return false;
        }
        if (digits == 0) return false;
        parts[n++] = v;
        if (*p == '.') {
            p++;
            if (*p < '0' || *p > '9') return false;
            continue;
        }
        break;
    }
    // Real Mojang release IDs continue with end, "-pre"/"-rc"/"-snapshot", or
    // " Pre-Release"; reject junk such as "3D Shareware".
    if (*p != '\0' && *p != '-' && *p != ' ') return false;
    *nparts = n;
    *suffix = p;
    return true;
}

// Numeric release IDs in the Stage 1 LWJGL 2 range 1.6.4-1.12.2. Point
// releases are allowed; pre-releases, snapshots and suffixes are not.
static bool lwjgl2_parts_supported(const int *p, int np, const char *suffix) {
    if (!p || np < 2 || np > 3 || p[0] != 1) return false;
    if (suffix && *suffix != '\0') return false;
    int minor = p[1];
    int patch = (np == 3) ? p[2] : 0;
    if (patch < 0) return false;
    if (minor == 6) return np == 3 && patch == 4;
    if (minor < 7 || minor > 12) return false;
    int max_patch = 10;
    if (minor == 8) max_patch = 9;
    else if (minor == 9) max_patch = 4;
    else if (minor >= 10) max_patch = 2;
    return patch <= max_patch;
}

static bool lwjgl2_release_id_supported(const char *id) {
    int parts[4], np = 0;
    const char *suffix = "";
    if (!parse_dotted_version(id, parts, 4, &np, &suffix)) return false;
    return lwjgl2_parts_supported(parts, np, suffix);
}

static McNativePlan plan_from_weekly_id(const char *id, int year, int week) {
    if (year <= 16) return MC_NATIVE_UNSUPPORTED_LWJGL2;
    if (year == 17)
        return week >= 43 ? MC_NATIVE_UNSUPPORTED_GLFW
                          : MC_NATIVE_UNSUPPORTED_LWJGL2;
    if (year == 18) {
        if (week <= 22) return MC_NATIVE_UNSUPPORTED_GLFW;  // LWJGL 3.1.2 era
        if (week < 30) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
        return MC_NATIVE_GLFW_316;
    }
    if (year == 19) {
        if (week < 6) return MC_NATIVE_GLFW_316;
        if (week <= 14) return MC_NATIVE_GLFW_321;
        if (week < 34) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
        return MC_NATIVE_LEGACY_322;
    }
    if (year == 20 || year == 21) return MC_NATIVE_LEGACY_322;
    if (year == 22)
        return week <= 15 ? MC_NATIVE_LEGACY_322 : MC_NATIVE_GLFW_331;
    if (year == 23) {
        if (week <= 33) return MC_NATIVE_GLFW_331;
        if (week == 34) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
        return MC_NATIVE_GLFW_332;
    }
    if (year == 24) {
        if (week < 14) return MC_NATIVE_GLFW_332;
        if (week > 14) return MC_NATIVE_GLFW_333;
        // 24w14potato is an April Fools snapshot based on 1.20.4; 24w14a
        // switched to the 1.20.5 LWJGL 3.3.3 set.
        if (strncmp(id, "24w14potato", 11) == 0) return MC_NATIVE_GLFW_332;
        return MC_NATIVE_GLFW_333;
    }
    if (year == 25) {
        // 25w43a is the only LWJGL 3.3.6 outlier; all other 25w* use 3.3.3.
        if (week == 43) return MC_NATIVE_UNSUPPORTED_GLFW;
        return MC_NATIVE_GLFW_333;
    }
    if (year == 26) {
        // 26w14a is the 26.1-era snapshot using the LWJGL 3.4.1 GLFW set.
        if (strcmp(id, "26w14a") == 0) return MC_NATIVE_GLFW_341;
        return MC_NATIVE_UNSUPPORTED_GLFW;
    }
    return MC_NATIVE_UNSUPPORTED_UNKNOWN;
}

static McNativePlan plan_from_dotted_id(const int *p, int np,
                                        const char *suffix) {
    if (np <= 0) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
    if (p[0] == 1) {
        if (np < 2) return MC_NATIVE_UNSUPPORTED_LWJGL2;
        if (np > 3) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
        int minor = p[1];
        int patch = np >= 3 ? p[2] : 0;
        if (minor < 13)
            return lwjgl2_parts_supported(p, np, suffix)
                       ? MC_NATIVE_LWJGL2
                       : MC_NATIVE_UNSUPPORTED_LWJGL2;
        if (minor > 21) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
        if (minor == 13) {
            if (patch >= 1 && patch <= 2) return MC_NATIVE_GLFW_316;
            if (patch > 2) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
            int pre = 0;
            if (suffix_pre_number(suffix, &pre) && pre <= 3)
                return MC_NATIVE_UNSUPPORTED_GLFW;  // old LWJGL 3.1.2 snapshots
            return MC_NATIVE_GLFW_316;
        }
        if (minor == 14) {
            if (patch >= 3) {
                if (patch > 4) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
                if (patch == 3) {
                    int pre = 0;
                    if (suffix_pre_number(suffix, &pre) && pre <= 1)
                        return MC_NATIVE_GLFW_321;
                }
                return MC_NATIVE_LEGACY_322;
            }
            if (patch == 0) {
                int pr = 0;
                if (suffix_tag_number(suffix, "pre-release", &pr) &&
                    pr >= 3 && pr <= 5)
                    return MC_NATIVE_GLFW_316;
            }
            return MC_NATIVE_GLFW_321;
        }
        if (minor == 15) {
            if (patch > 2) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
            return MC_NATIVE_LEGACY_322;
        }
        if (minor == 16) {
            if (patch > 5) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
            return MC_NATIVE_LEGACY_322;
        }
        if (minor == 17) {
            if (patch > 1) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
            return MC_NATIVE_LEGACY_322;
        }
        if (minor == 18) {
            if (patch > 2) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
            return MC_NATIVE_LEGACY_322;
        }
        if (minor == 19) {
            if (patch > 4) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
            return MC_NATIVE_GLFW_331;
        }
        if (minor == 20) {
            if (patch <= 1) return MC_NATIVE_GLFW_331;
            if (patch <= 4) return MC_NATIVE_GLFW_332;
            if (patch <= 6) return MC_NATIVE_GLFW_333;
            return MC_NATIVE_UNSUPPORTED_UNKNOWN;
        }
        if (minor == 21) {
            if (patch > 11) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
            return MC_NATIVE_GLFW_333;
        }
        return MC_NATIVE_UNSUPPORTED_UNKNOWN;
    }
    if (p[0] == 26) {
        if (np < 2 || np > 3) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
        int minor = p[1];
        int snap = 0;
        bool have_snap = suffix_tag_number(suffix, "snapshot", &snap);
        if (minor == 1) {
            if (np == 2 && have_snap) {
                if (snap >= 1 && snap <= 7) return MC_NATIVE_GLFW_333;
                if (snap >= 8) return MC_NATIVE_GLFW_341;
                return MC_NATIVE_UNSUPPORTED_UNKNOWN;
            }
            if (np == 3) {
                if (p[2] >= 1 && p[2] <= 2) return MC_NATIVE_GLFW_341;
                return MC_NATIVE_UNSUPPORTED_UNKNOWN;
            }
            return MC_NATIVE_GLFW_341;  // 26.1 release/pre/rc: 3.4.1 GLFW
        }
        if (minor == 2) {
            if (np == 2 && have_snap) {
                if (snap >= 1) return MC_NATIVE_GLFW_341;
                return MC_NATIVE_UNSUPPORTED_UNKNOWN;
            }
            if (np == 3) {
                if (p[2] >= 1 && p[2] <= 2) return MC_NATIVE_GLFW_341;
                return MC_NATIVE_UNSUPPORTED_UNKNOWN;
            }
            return MC_NATIVE_GLFW_341;  // 26.2 release/pre/rc: Vulkan GLFW 3.4.1
        }
        if (minor == 3) {
            if (np == 2 && have_snap) {
                if (snap >= 1 && snap <= 3) return MC_NATIVE_GLFW_341;
                if (snap >= 4) return MC_NATIVE_MODERN_SDL;
                return MC_NATIVE_UNSUPPORTED_UNKNOWN;
            }
            return MC_NATIVE_MODERN_SDL;
        }
        if (minor == 4) return MC_NATIVE_MODERN_SDL;
        return MC_NATIVE_UNSUPPORTED_UNKNOWN;
    }
    return MC_NATIVE_UNSUPPORTED_UNKNOWN;
}

McNativePlan mc_version_id_plan_estimate(const char *id, const char *type) {
    if (!id || !id[0]) return MC_NATIVE_UNSUPPORTED_UNKNOWN;
    if (type && (strcmp(type, "old_alpha") == 0 ||
                 strcmp(type, "old_beta") == 0 ||
                 strcmp(type, "old_beta_alpha") == 0)) {
        return MC_NATIVE_UNSUPPORTED_LWJGL2;
    }
    if (mc_version_is_pre_1_6_release(id)) return MC_NATIVE_LWJGL2;
    if (strcmp(id, "3D Shareware v1.34") == 0) return MC_NATIVE_GLFW_321;
    int year = 0, week = 0;
    if (parse_weekly_id(id, &year, &week))
        return plan_from_weekly_id(id, year, week);
    int parts[4];
    int np = 0;
    const char *suffix = "";
    if (parse_dotted_version(id, parts, 4, &np, &suffix))
        return plan_from_dotted_id(parts, np, suffix);
    // Early alpha/beta/classic IDs have no numeric release prefix.
    if (strncmp(id, "rd-", 3) == 0 || strncmp(id, "inf-", 4) == 0 ||
        ((id[0] == 'a' || id[0] == 'b' || id[0] == 'c') &&
         id[1] >= '0' && id[1] <= '9')) {
        return MC_NATIVE_UNSUPPORTED_LWJGL2;
    }
    return MC_NATIVE_UNSUPPORTED_UNKNOWN;
}

McVersionStatus mc_version_status_from_plan(const char *id, McNativePlan plan) {
    if (!mc_native_plan_supported(plan)) return MC_VERSION_STATUS_NOT_SUPPORTED;
    if (mc_version_is_confirmed(id)) return MC_VERSION_STATUS_CONFIRMED;
    return MC_VERSION_STATUS_EXPERIMENTAL;
}

McVersionStatus mc_version_status_for_id(const char *id, const char *type) {
    if (!id || !id[0]) return MC_VERSION_STATUS_NOT_SUPPORTED;
    McNativePlan plan = mc_version_id_plan_estimate(id, type);
    return mc_version_status_from_plan(id, plan);
}

const char *mc_version_status_label(McVersionStatus status) {
    switch (status) {
        case MC_VERSION_STATUS_CONFIRMED: return "Confirmed";
        case MC_VERSION_STATUS_EXPERIMENTAL: return "Experimental";
        case MC_VERSION_STATUS_NOT_SUPPORTED:
        default: return "Not supported yet";
    }
}

bool mc_version_experimental_warning(const char *version_id, char *out,
                                     size_t out_sz) {
    if (out && out_sz) out[0] = '\0';
    if (!out || out_sz == 0) return false;
    if (!version_id || !version_id[0]) return false;
    if (mc_version_status_for_id(version_id, NULL) !=
        MC_VERSION_STATUS_EXPERIMENTAL) {
        return false;
    }
    snprintf(out, out_sz,
             "Experimental: Minecraft %s is not hardware-confirmed on PS4.",
             version_id);
    return true;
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

bool version_launch_metadata_parse(const char *json, McLaunchMetadata *out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    if (!json) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return false;
    }
    bool ok = json_str(root, "mainClass", out->main_class,
                       sizeof(out->main_class)) &&
              json_str(root, "minecraftArguments", out->minecraft_arguments,
                       sizeof(out->minecraft_arguments));
    cJSON_Delete(root);
    if (!ok) {
        memset(out, 0, sizeof(*out));
        return false;
    }
    // mainClass must be a plain Java class name; minecraftArguments may
    // contain only printable ASCII and whitespace.
    for (const char *p = out->main_class; *p; p++) {
        unsigned char c = (unsigned char)*p;
        bool okc = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                   (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '$';
        if (!okc) {
            memset(out, 0, sizeof(*out));
            return false;
        }
    }
    for (const char *p = out->minecraft_arguments; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == '\0' || c == 0x7f ||
            (c < 0x20 && c != ' ' && c != '\t' && c != '\n' && c != '\r')) {
            memset(out, 0, sizeof(*out));
            return false;
        }
        if (c >= 0x80) {
            memset(out, 0, sizeof(*out));
            return false;
        }
    }
    return true;
}

bool version_asset_index_virtual(const char *json, bool *virtual_out) {
    if (virtual_out) *virtual_out = false;
    if (!json || !virtual_out) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return false;
    }
    bool ok = true;
    bool virt = false;
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(root, "virtual");
    if (v) {
        if (!cJSON_IsBool(v)) ok = false;
        else if (cJSON_IsTrue(v)) virt = true;
    }
    const cJSON *m = cJSON_GetObjectItemCaseSensitive(root, "map_to_resources");
    if (m) {
        if (!cJSON_IsBool(m)) ok = false;
        else if (cJSON_IsTrue(m)) virt = true;
    }
    cJSON_Delete(root);
    if (ok) *virtual_out = virt;
    return ok;
}

bool mc_asset_key_valid(const char *key) {
    if (!key || !key[0]) return false;
    size_t len = strlen(key);
    if (len >= 256) return false;
    const char *p = key;
    while (*p) {
        const char *seg = p;
        while (*p && *p != '/') p++;
        size_t slen = (size_t)(p - seg);
        if (slen == 0) return false;
        if (slen == 1 && seg[0] == '.') return false;
        if (slen == 2 && seg[0] == '.' && seg[1] == '.') return false;
        for (size_t i = 0; i < slen; i++) {
            unsigned char c = (unsigned char)seg[i];
            bool okc = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                       (c >= '0' && c <= '9') || c == '.' || c == '_' ||
                       c == '-' || c == '+' || c == ' ';
            if (!okc) return false;
        }
        if (*p == '/') {
            p++;
            if (!*p) return false;
        }
    }
    return true;
}

bool asset_index_virtual_entries_parse(const char *json, McVirtualAsset *out,
                                       int max, int *count,
                                       bool *virtual_out) {
    if (count) *count = 0;
    if (virtual_out) *virtual_out = false;
    if (!json || !out || !count || max <= 0) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return false;
    }
    bool virt = false;
    bool ok = true;
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(root, "virtual");
    if (v) {
        if (!cJSON_IsBool(v)) ok = false;
        else if (cJSON_IsTrue(v)) virt = true;
    }
    const cJSON *m = cJSON_GetObjectItemCaseSensitive(root, "map_to_resources");
    if (m) {
        if (!cJSON_IsBool(m)) ok = false;
        else if (cJSON_IsTrue(m)) virt = true;
    }
    const cJSON *objects = cJSON_GetObjectItemCaseSensitive(root, "objects");
    if (!cJSON_IsObject(objects)) ok = false;
    int n = 0;
    if (ok) {
        const cJSON *it = NULL;
        cJSON_ArrayForEach(it, objects) {
            const char *key = it ? it->string : NULL;
            if (!mc_asset_key_valid(key)) { ok = false; break; }
            McVirtualAsset a;
            memset(&a, 0, sizeof(a));
            if (!cJSON_IsObject(it) ||
                !json_str(it, "hash", a.hash, sizeof(a.hash)) ||
                !is_hex40(a.hash, strlen(a.hash)) ||
                !json_size(it, "size", &a.size)) {
                ok = false;
                break;
            }
            if (n >= max) { ok = false; break; }
            snprintf(a.key, sizeof(a.key), "%s", key);
            out[n++] = a;
        }
    }
    cJSON_Delete(root);
    if (!ok) return false;
    *count = n;
    if (virtual_out) *virtual_out = virt;
    return true;
}
