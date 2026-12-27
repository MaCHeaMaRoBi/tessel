#include "modrinth_codec.h"
#include "http_policy.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>

#include "cJSON.h"

static bool ascii_lower_eq(char a, char b) {
    if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
    if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
    return a == b;
}

static bool ends_with_ci(const char *s, const char *suffix) {
    if (!s || !suffix) return false;
    size_t n = strlen(s), m = strlen(suffix);
    if (n < m) return false;
    for (size_t i = 0; i < m; i++)
        if (!ascii_lower_eq(s[n - m + i], suffix[i])) return false;
    return true;
}

static void copy_trunc(char *dst, size_t dst_sz, const char *src) {
    if (!dst || dst_sz == 0) return;
    if (!src) src = "";
    size_t n = strlen(src);
    if (n >= dst_sz) {
        n = dst_sz - 1;
        // Avoid cutting a UTF-8 sequence in the middle where possible.
        while (n > 0 && ((unsigned char)src[n] & 0xC0) == 0x80) n--;
    }
    memcpy(dst, src, n);
    dst[n] = '\0';
}

bool modrinth_type_valid(ModrinthProjectType type) {
    return type == MODRINTH_TYPE_MOD || type == MODRINTH_TYPE_SHADER ||
           type == MODRINTH_TYPE_RESOURCEPACK;
}

const char *modrinth_type_api_name(ModrinthProjectType type) {
    switch (type) {
    case MODRINTH_TYPE_MOD: return "mod";
    case MODRINTH_TYPE_SHADER: return "shader";
    case MODRINTH_TYPE_RESOURCEPACK: return "resourcepack";
    default: return "";
    }
}

const char *modrinth_type_dir(ModrinthProjectType type) {
    switch (type) {
    case MODRINTH_TYPE_MOD: return "mods";
    case MODRINTH_TYPE_SHADER: return "shaderpacks";
    case MODRINTH_TYPE_RESOURCEPACK: return "resourcepacks";
    default: return "";
    }
}

const char *modrinth_type_label(ModrinthProjectType type) {
    switch (type) {
    case MODRINTH_TYPE_MOD: return "Mods";
    case MODRINTH_TYPE_SHADER: return "Shaders";
    case MODRINTH_TYPE_RESOURCEPACK: return "Resource packs";
    default: return "";
    }
}

bool modrinth_type_from_label(const char *label, ModrinthProjectType *out) {
    if (!label || !out) return false;
    if (strcmp(label, "mods") == 0 || strcmp(label, "mod") == 0) {
        *out = MODRINTH_TYPE_MOD;
        return true;
    }
    if (strcmp(label, "shader") == 0 || strcmp(label, "shaders") == 0) {
        *out = MODRINTH_TYPE_SHADER;
        return true;
    }
    if (strcmp(label, "resourcepack") == 0 ||
        strcmp(label, "resourcepacks") == 0 ||
        strcmp(label, "resource_pack") == 0) {
        *out = MODRINTH_TYPE_RESOURCEPACK;
        return true;
    }
    return false;
}

bool modrinth_id_valid(const char *id) {
    if (!id || !id[0]) return false;
    size_t n = strlen(id);
    if (n >= 32) return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)id[i];
        bool ok = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
                  (c >= 'a' && c <= 'z') || c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

bool modrinth_hex_valid(const char *hex, size_t len) {
    if (!hex || strlen(hex) != len) return false;
    for (size_t i = 0; i < len; i++) {
        char c = hex[i];
        bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                  (c >= 'A' && c <= 'F');
        if (!ok) return false;
    }
    return true;
}

bool modrinth_safe_filename(const char *name, ModrinthProjectType type) {
    if (!name || !modrinth_type_valid(type)) return false;
    size_t n = strlen(name);
    if (n == 0 || n >= 192) return false;
    if (name[0] == '.' || name[0] == ' ' || name[n - 1] == ' ') return false;
    if (strstr(name, "..") != NULL) return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x20 || c >= 0x7f) return false;
        if (strchr("/\\:*?\"<>|", (int)c) != NULL) return false;
    }
    if (type == MODRINTH_TYPE_MOD) return ends_with_ci(name, ".jar");
    return ends_with_ci(name, ".zip");
}

enum ModrinthEnvironmentClass {
    MR_ENV_CLIENT_OK = 0,
    MR_ENV_SERVER_ONLY,
    MR_ENV_UNKNOWN,
};

static ModrinthEnvironmentClass modrinth_environment_classify(const char *env) {
    if (!env || !env[0]) return MR_ENV_UNKNOWN;
    static const char *const SERVER_ONLY[] = {
        "server_only", "dedicated_server_only", "server_only_client_optional",
        "unsupported", "server_side_only",
    };
    for (size_t i = 0; i < sizeof(SERVER_ONLY) / sizeof(SERVER_ONLY[0]); i++)
        if (strcmp(env, SERVER_ONLY[i]) == 0) return MR_ENV_SERVER_ONLY;
    static const char *const CLIENT_OK[] = {
        "client_only",
        "client_and_server",
        "client_only_server_optional",
        "client_only_server_unsupported",
        "singleplayer_only",
        "client_or_server",
        "client_or_server_prefers_both",
        "unknown",
        "required",
        "optional",
    };
    for (size_t i = 0; i < sizeof(CLIENT_OK) / sizeof(CLIENT_OK[0]); i++)
        if (strcmp(env, CLIENT_OK[i]) == 0) return MR_ENV_CLIENT_OK;
    return MR_ENV_UNKNOWN;
}

bool modrinth_environment_client_supported(const char *env) {
    return modrinth_environment_classify(env) == MR_ENV_CLIENT_OK;
}

bool modrinth_client_fields_supported(const char *client_side,
                                      const char *const *envs, int nenvs) {
    bool has_server_only = false;
    bool has_client_or_unknown = false;
    if (envs && nenvs > 0) {
        for (int i = 0; i < nenvs; i++) {
            const char *e = envs[i];
            if (!e || !e[0]) continue;
            bool server = strcmp(e, "server_only") == 0 ||
                          strcmp(e, "dedicated_server_only") == 0 ||
                          strcmp(e, "server_only_client_optional") == 0 ||
                          strcmp(e, "unsupported") == 0 ||
                          strcmp(e, "server_side_only") == 0;
            if (server) has_server_only = true;
            else if (modrinth_environment_client_supported(e))
                has_client_or_unknown = true;
        }
    }
    if (has_client_or_unknown) return true;
    if (client_side && client_side[0]) {
        if (strcmp(client_side, "unsupported") == 0 ||
            strcmp(client_side, "server_only") == 0 ||
            strcmp(client_side, "server_side_only") == 0)
            return false;
        if (strcmp(client_side, "required") == 0 ||
            strcmp(client_side, "optional") == 0)
            return !has_server_only;
    }
    return false;
}

bool modrinth_search_hit_client_supported(const ModrinthSearchHit *hit) {
    if (!hit) return false;
    const char *envs[MODRINTH_MAX_ENVIRONMENTS];
    for (int i = 0; i < hit->n_environments && i < MODRINTH_MAX_ENVIRONMENTS;
         i++)
        envs[i] = hit->environment[i];
    return modrinth_client_fields_supported(hit->client_side, envs,
                                            hit->n_environments);
}

static cJSON *parse_json_strict(const char *json, size_t json_len) {
    if (!json || json_len == 0 || json_len > MODRINTH_MAX_JSON_BYTES)
        return NULL;
    if (memchr(json, '\0', json_len) != NULL) return NULL;
    const char *end = NULL;
    cJSON *root = cJSON_ParseWithLengthOpts(json, json_len, &end, 0);
    if (!root) return NULL;
    const char *limit = json + json_len;
    if (!end || end > limit) {
        cJSON_Delete(root);
        return NULL;
    }
    while (end < limit &&
           (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n'))
        end++;
    if (end != limit) {
        cJSON_Delete(root);
        return NULL;
    }
    return root;
}

static bool json_req_string(const cJSON *obj, const char *key, char *out,
                            size_t out_sz, bool allow_empty) {
    if (!obj || !key || !out || out_sz == 0) return false;
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!cJSON_IsString(v) || !v->valuestring) return false;
    size_t n = strlen(v->valuestring);
    if (n >= out_sz) return false;
    if (!allow_empty && n == 0) return false;
    memcpy(out, v->valuestring, n + 1);
    return true;
}

static bool json_opt_string(const cJSON *obj, const char *key, char *out,
                            size_t out_sz) {
    if (!obj || !key || !out || out_sz == 0) return false;
    out[0] = '\0';
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!v || cJSON_IsNull(v)) return true;
    if (!cJSON_IsString(v) || !v->valuestring) return false;
    copy_trunc(out, out_sz, v->valuestring);
    return true;
}

// Optional string for values that are later compared or allowlisted: never
// truncate. Missing/null is allowed as empty; overlong values fail the parse
// loudly; display-only text continues to use json_opt_string().
static bool json_opt_string_exact(const cJSON *obj, const char *key, char *out,
                                  size_t out_sz) {
    if (!obj || !key || !out || out_sz == 0) return false;
    out[0] = '\0';
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!v || cJSON_IsNull(v)) return true;
    if (!cJSON_IsString(v) || !v->valuestring) return false;
    size_t n = strlen(v->valuestring);
    if (n >= out_sz) return false;
    memcpy(out, v->valuestring, n + 1);
    return true;
}

static bool parse_search_hit(const cJSON *it, ModrinthSearchHit *out) {
    if (!it || !cJSON_IsObject(it) || !out) return false;
    memset(out, 0, sizeof(*out));
    if (!json_req_string(it, "project_id", out->project_id,
                         sizeof(out->project_id), false) ||
        !modrinth_id_valid(out->project_id))
        return false;
    if (!json_opt_string(it, "slug", out->slug, sizeof(out->slug)))
        return false;
    if (!out->slug[0]) snprintf(out->slug, sizeof(out->slug), "%s",
                               out->project_id);
    if (!json_opt_string(it, "title", out->title, sizeof(out->title)))
        return false;
    if (!json_opt_string(it, "description", out->description,
                         sizeof(out->description)))
        return false;
    if (!json_opt_string_exact(it, "project_type", out->project_type,
                               sizeof(out->project_type)))
        return false;
    if (!json_opt_string_exact(it, "client_side", out->client_side,
                               sizeof(out->client_side)))
        return false;
    const cJSON *env = cJSON_GetObjectItemCaseSensitive(it, "environment");
    if (env && !cJSON_IsNull(env)) {
        if (cJSON_IsArray(env)) {
            const cJSON *e = NULL;
            cJSON_ArrayForEach(e, env) {
                if (!cJSON_IsString(e) || !e->valuestring) continue;
                if (out->n_environments >= MODRINTH_MAX_ENVIRONMENTS)
                    return false;
                size_t n = strlen(e->valuestring);
                if (n >= sizeof(out->environment[0])) return false;
                memcpy(out->environment[out->n_environments++],
                       e->valuestring, n + 1);
            }
        } else if (cJSON_IsString(env) && env->valuestring) {
            size_t n = strlen(env->valuestring);
            if (n >= sizeof(out->environment[0])) return false;
            memcpy(out->environment[0], env->valuestring, n + 1);
            out->n_environments = 1;
        } else {
            return false;
        }
    }
    const cJSON *dl = cJSON_GetObjectItemCaseSensitive(it, "downloads");
    if (dl && cJSON_IsNumber(dl) && dl->valuedouble >= 0) {
        double d = dl->valuedouble;
        if (d <= (double)0xffffffffffffffffULL && (double)(long long)d == d)
            out->downloads = (unsigned long long)d;
    }
    return true;
}

bool modrinth_parse_search(const char *json, size_t json_len,
                           ModrinthSearchHit *out, int max, int *count) {
    if (count) *count = 0;
    if (!json || !out || max <= 0 || !count || max > MODRINTH_MAX_SEARCH_HITS)
        return false;
    cJSON *root = parse_json_strict(json, json_len);
    if (!root || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return false;
    }
    const cJSON *hits = cJSON_GetObjectItemCaseSensitive(root, "hits");
    if (!cJSON_IsArray(hits)) {
        cJSON_Delete(root);
        return false;
    }
    int n = 0;
    const cJSON *it = NULL;
    cJSON_ArrayForEach(it, hits) {
        if (n >= max) {
            cJSON_Delete(root);
            return false;
        }
        if (!parse_search_hit(it, &out[n])) {
            cJSON_Delete(root);
            return false;
        }
        n++;
    }
    cJSON_Delete(root);
    *count = n;
    return true;
}

static bool parse_file(const cJSON *it, ModrinthFile *out) {
    if (!it || !cJSON_IsObject(it) || !out) return false;
    memset(out, 0, sizeof(*out));
    if (!json_req_string(it, "url", out->url, sizeof(out->url), false) ||
        !json_req_string(it, "filename", out->filename, sizeof(out->filename),
                         false))
        return false;
    const cJSON *hashes = cJSON_GetObjectItemCaseSensitive(it, "hashes");
    if (!cJSON_IsObject(hashes)) return false;
    if (!json_req_string(hashes, "sha512", out->sha512, sizeof(out->sha512),
                         false) ||
        !modrinth_hex_valid(out->sha512, 128))
        return false;
    const cJSON *s1 = cJSON_GetObjectItemCaseSensitive(hashes, "sha1");
    if (s1 && !cJSON_IsNull(s1)) {
        if (!cJSON_IsString(s1) || !s1->valuestring ||
            !modrinth_hex_valid(s1->valuestring, 40))
            return false;
        memcpy(out->sha1, s1->valuestring, 41);
    }
    const cJSON *sz = cJSON_GetObjectItemCaseSensitive(it, "size");
    if (!cJSON_IsNumber(sz)) return false;
    double d = sz->valuedouble;
    if (!(d >= 1.0) || d > (double)TESSEL_HTTP_MAX_DOWNLOAD_BYTES ||
        (double)(long long)d != d)
        return false;
    out->size = (long long)d;
    const cJSON *pri = cJSON_GetObjectItemCaseSensitive(it, "primary");
    if (pri && !cJSON_IsNull(pri)) {
        if (!cJSON_IsBool(pri)) return false;
        out->primary = cJSON_IsTrue(pri);
    }
    return true;
}

static bool parse_dependency(const cJSON *it, ModrinthDependency *out) {
    if (!it || !cJSON_IsObject(it) || !out) return false;
    memset(out, 0, sizeof(*out));
    const cJSON *vid = cJSON_GetObjectItemCaseSensitive(it, "version_id");
    if (vid && !cJSON_IsNull(vid)) {
        if (!cJSON_IsString(vid) || !vid->valuestring ||
            strlen(vid->valuestring) >= sizeof(out->version_id))
            return false;
        if (vid->valuestring[0]) {
            memcpy(out->version_id, vid->valuestring,
                   strlen(vid->valuestring) + 1);
            if (!modrinth_id_valid(out->version_id)) return false;
        }
    }
    const cJSON *pid = cJSON_GetObjectItemCaseSensitive(it, "project_id");
    if (pid && !cJSON_IsNull(pid)) {
        if (!cJSON_IsString(pid) || !pid->valuestring ||
            strlen(pid->valuestring) >= sizeof(out->project_id))
            return false;
        if (pid->valuestring[0]) {
            memcpy(out->project_id, pid->valuestring,
                   strlen(pid->valuestring) + 1);
            if (!modrinth_id_valid(out->project_id)) return false;
        }
    }
    if (!json_req_string(it, "dependency_type", out->dependency_type,
                         sizeof(out->dependency_type), false))
        return false;
    return true;
}

bool modrinth_parse_version(const char *json, size_t json_len,
                            ModrinthVersion *out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    cJSON *root = parse_json_strict(json, json_len);
    if (!root || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return false;
    }
    bool ok = json_req_string(root, "id", out->id, sizeof(out->id), false) &&
              modrinth_id_valid(out->id) &&
              json_req_string(root, "project_id", out->project_id,
                              sizeof(out->project_id), false) &&
              modrinth_id_valid(out->project_id) &&
              json_opt_string_exact(root, "version_number",
                                    out->version_number,
                                    sizeof(out->version_number)) &&
              json_opt_string_exact(root, "version_type", out->version_type,
                                    sizeof(out->version_type)) &&
              json_opt_string_exact(root, "status", out->status,
                                    sizeof(out->status)) &&
              json_opt_string_exact(root, "date_published",
                                    out->date_published,
                                    sizeof(out->date_published)) &&
              json_opt_string_exact(root, "environment", out->environment,
                                    sizeof(out->environment));
    if (ok) {
        const cJSON *gv = cJSON_GetObjectItemCaseSensitive(root, "game_versions");
        if (!cJSON_IsArray(gv)) {
            ok = false;
        } else {
            const cJSON *e = NULL;
            cJSON_ArrayForEach(e, gv) {
                if (!cJSON_IsString(e) || !e->valuestring) {
                    ok = false;
                    break;
                }
                if (out->n_game_versions >= MODRINTH_MAX_GAME_VERSIONS) {
                    ok = false;
                    break;
                }
                size_t n = strlen(e->valuestring);
                if (n >= sizeof(out->game_versions[0])) {
                    ok = false;
                    break;
                }
                memcpy(out->game_versions[out->n_game_versions++],
                       e->valuestring, n + 1);
            }
        }
    }
    if (ok) {
        const cJSON *ld = cJSON_GetObjectItemCaseSensitive(root, "loaders");
        if (!cJSON_IsArray(ld)) {
            ok = false;
        } else {
            const cJSON *e = NULL;
            cJSON_ArrayForEach(e, ld) {
                if (!cJSON_IsString(e) || !e->valuestring) {
                    ok = false;
                    break;
                }
                if (out->n_loaders >= MODRINTH_MAX_LOADERS) {
                    ok = false;
                    break;
                }
                size_t n = strlen(e->valuestring);
                if (n >= sizeof(out->loaders[0])) {
                    ok = false;
                    break;
                }
                memcpy(out->loaders[out->n_loaders++], e->valuestring, n + 1);
            }
        }
    }
    if (ok) {
        const cJSON *files = cJSON_GetObjectItemCaseSensitive(root, "files");
        if (!cJSON_IsArray(files)) {
            ok = false;
        } else {
            const cJSON *e = NULL;
            cJSON_ArrayForEach(e, files) {
                if (out->n_files >= MODRINTH_MAX_FILES ||
                    !parse_file(e, &out->files[out->n_files])) {
                    ok = false;
                    break;
                }
                out->n_files++;
            }
        }
    }
    if (ok) {
        const cJSON *deps = cJSON_GetObjectItemCaseSensitive(root,
                                                              "dependencies");
        if (deps && !cJSON_IsNull(deps)) {
            if (!cJSON_IsArray(deps)) {
                ok = false;
            } else {
                const cJSON *e = NULL;
                cJSON_ArrayForEach(e, deps) {
                    if (out->n_deps >= MODRINTH_MAX_DEPS ||
                        !parse_dependency(e, &out->deps[out->n_deps])) {
                        ok = false;
                        break;
                    }
                    out->n_deps++;
                }
            }
        }
    }
    cJSON_Delete(root);
    if (!ok) {
        memset(out, 0, sizeof(*out));
        return false;
    }
    return true;
}

bool modrinth_parse_versions(const char *json, size_t json_len,
                             ModrinthVersion *out, int max, int *count) {
    if (count) *count = 0;
    if (!json || !out || !count || max <= 0 ||
        max > MODRINTH_MAX_VERSIONS)
        return false;
    cJSON *root = parse_json_strict(json, json_len);
    if (!root || !cJSON_IsArray(root)) {
        cJSON_Delete(root);
        return false;
    }
    // Parse each array element as an object; cJSON stringifying per-element is
    // wasteful, so validate/parse from the cJSON tree using the same logic via
    // a small in-memory print for each element.
    int n = 0;
    const cJSON *it = NULL;
    cJSON_ArrayForEach(it, root) {
        if (n >= max) {
            cJSON_Delete(root);
            return false;
        }
        char *txt = cJSON_PrintUnformatted(it);
        if (!txt) {
            cJSON_Delete(root);
            return false;
        }
        size_t tl = strlen(txt);
        bool ok = modrinth_parse_version(txt, tl, &out[n]);
        cJSON_free(txt);
        if (!ok) {
            cJSON_Delete(root);
            return false;
        }
        n++;
    }
    cJSON_Delete(root);
    *count = n;
    return true;
}

static void set_reason(char *reason, size_t reason_sz, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));
static void set_reason(char *reason, size_t reason_sz, const char *fmt, ...) {
    if (!reason || reason_sz == 0) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(reason, reason_sz, fmt, ap);
    va_end(ap);
}

static bool modrinth_version_check_matches(const ModrinthVersion *v,
                                           const char *mc_version,
                                           ModrinthProjectType type,
                                           bool is_fabric, char *reason,
                                           size_t reason_sz) {
    if (reason && reason_sz) reason[0] = '\0';
    if (!v || !mc_version || !mc_version[0] || !modrinth_type_valid(type)) {
        set_reason(reason, reason_sz, "invalid version or profile data");
        return false;
    }
    if (strcmp(v->status, "listed") != 0) {
        set_reason(reason, reason_sz,
                   "status is \"%s\" (expected \"listed\")",
                   v->status[0] ? v->status : "(empty)");
        return false;
    }
    bool mc_ok = false;
    for (int i = 0; i < v->n_game_versions; i++)
        if (strcmp(v->game_versions[i], mc_version) == 0) mc_ok = true;
    if (!mc_ok) {
        set_reason(reason, reason_sz,
                   "game version \"%s\" is not listed for this version",
                   mc_version);
        return false;
    }
    if (type == MODRINTH_TYPE_MOD || type == MODRINTH_TYPE_SHADER) {
        if (!is_fabric) {
            set_reason(reason, reason_sz,
                       "profile is not Fabric (mods/shaders require Fabric)");
            return false;
        }
        const char *want =
            type == MODRINTH_TYPE_MOD ? "fabric" : "iris";
        bool loader_ok = false;
        for (int i = 0; i < v->n_loaders; i++)
            if (strcmp(v->loaders[i], want) == 0) loader_ok = true;
        if (!loader_ok) {
            set_reason(reason, reason_sz,
                       "loader does not include \"%s\"", want);
            return false;
        }
    }
    // Resource packs are selected by Minecraft version only; API reports
    // loaders ["minecraft"].
    return true;
}

bool modrinth_version_matches(const ModrinthVersion *v, const char *mc_version,
                              ModrinthProjectType type, bool is_fabric) {
    return modrinth_version_check_matches(v, mc_version, type, is_fabric,
                                          NULL, 0);
}

bool modrinth_version_check_compatible(const ModrinthVersion *v,
                                       const char *mc_version,
                                       ModrinthProjectType type,
                                       bool is_fabric, char *reason,
                                       size_t reason_sz) {
    if (!modrinth_version_check_matches(v, mc_version, type, is_fabric,
                                        reason, reason_sz))
        return false;
    if (v->environment[0]) {
        ModrinthEnvironmentClass env =
            modrinth_environment_classify(v->environment);
        if (env == MR_ENV_SERVER_ONLY) {
            set_reason(reason, reason_sz,
                       "environment \"%s\" is server-only",
                       v->environment);
            return false;
        }
        if (env != MR_ENV_CLIENT_OK) {
            set_reason(reason, reason_sz,
                       "environment value \"%s\" is unknown or not "
                       "client-compatible",
                       v->environment);
            return false;
        }
    }
    return true;
}

bool modrinth_version_compatible(const ModrinthVersion *v,
                                 const char *mc_version,
                                 ModrinthProjectType type, bool is_fabric) {
    return modrinth_version_check_compatible(v, mc_version, type, is_fabric,
                                             NULL, 0);
}

bool modrinth_version_check_pin(const ModrinthVersion *v,
                                const char *project_id,
                                const char *version_id,
                                const char *version_number,
                                const char *mc_version, char *reason,
                                size_t reason_sz) {
    if (reason && reason_sz) reason[0] = '\0';
    if (!v || !project_id || !version_id || !version_number || !mc_version) {
        set_reason(reason, reason_sz, "invalid pinned version arguments");
        return false;
    }
    if (!modrinth_id_valid(project_id) || !modrinth_id_valid(version_id)) {
        set_reason(reason, reason_sz, "invalid pinned project or version id");
        return false;
    }
    if (strcmp(v->id, version_id) != 0) {
        set_reason(reason, reason_sz,
                   "version id mismatch (expected \"%s\", got \"%s\")",
                   version_id, v->id[0] ? v->id : "(empty)");
        return false;
    }
    if (strcmp(v->project_id, project_id) != 0) {
        set_reason(reason, reason_sz,
                   "project id mismatch (expected \"%s\", got \"%s\")",
                   project_id,
                   v->project_id[0] ? v->project_id : "(empty)");
        return false;
    }
    if (strcmp(v->version_number, version_number) != 0) {
        set_reason(reason, reason_sz,
                   "version number mismatch (expected \"%s\", got \"%s\")",
                   version_number,
                   v->version_number[0] ? v->version_number : "(empty)");
        return false;
    }
    if (strcmp(v->version_type, "release") != 0) {
        set_reason(reason, reason_sz,
                   "version type is \"%s\" (expected \"release\")",
                   v->version_type[0] ? v->version_type : "(empty)");
        return false;
    }
    return modrinth_version_check_compatible(v, mc_version, MODRINTH_TYPE_MOD,
                                             true, reason, reason_sz);
}

bool modrinth_version_matches_pin(const ModrinthVersion *v,
                                  const char *project_id,
                                  const char *version_id,
                                  const char *version_number,
                                  const char *mc_version) {
    return modrinth_version_check_pin(v, project_id, version_id,
                                      version_number, mc_version, NULL, 0);
}

bool modrinth_pin_required_dependency(ModrinthVersion *v,
                                      const char *project_id,
                                      const char *version_id) {
    if (!v || !modrinth_id_valid(project_id) || !modrinth_id_valid(version_id))
        return false;
    bool changed = false;
    for (int i = 0; i < v->n_deps; i++) {
        ModrinthDependency &dep = v->deps[i];
        if (strcmp(dep.dependency_type, "required") != 0) continue;
        if (!dep.project_id[0] || strcmp(dep.project_id, project_id) != 0)
            continue;
        snprintf(dep.project_id, sizeof(dep.project_id), "%s", project_id);
        snprintf(dep.version_id, sizeof(dep.version_id), "%s", version_id);
        snprintf(dep.dependency_type, sizeof(dep.dependency_type), "%s",
                 "required");
        changed = true;
    }
    return changed;
}

int modrinth_best_version_index(const ModrinthVersion *versions, int count,
                                const char *mc_version,
                                ModrinthProjectType type, bool is_fabric) {
    if (!versions || count <= 0) return -1;
    int best = -1;
    int best_rank = -1;
    for (int i = 0; i < count; i++) {
        if (!modrinth_version_compatible(&versions[i], mc_version, type,
                                         is_fabric))
            continue;
        int rank = 0;
        if (strcmp(versions[i].version_type, "release") == 0) rank = 2;
        else if (strcmp(versions[i].version_type, "beta") == 0) rank = 1;
        if (best < 0 || rank > best_rank) {
            best = i;
            best_rank = rank;
        } else if (rank == best_rank &&
                   strcmp(versions[i].date_published,
                          versions[best].date_published) > 0) {
            best = i;
            best_rank = rank;
        }
    }
    return best;
}

bool modrinth_filter_versions(const ModrinthVersion *in, int in_count,
                              const char *mc_version,
                              ModrinthProjectType type, bool is_fabric,
                              ModrinthVersion *out, int max, int *count) {
    if (count) *count = 0;
    if (!in || !out || !count || in_count < 0 || max <= 0) return false;
    int n = 0;
    for (int i = 0; i < in_count; i++) {
        if (!modrinth_version_compatible(&in[i], mc_version, type, is_fabric))
            continue;
        if (n >= max) return false;
        out[n++] = in[i];
    }
    *count = n;
    return true;
}

bool modrinth_pick_primary_file(const ModrinthVersion *v, ModrinthFile *out) {
    if (!v || !out || v->n_files <= 0) return false;
    int primary = 0;
    int idx = -1;
    for (int i = 0; i < v->n_files; i++) {
        if (v->files[i].primary) {
            primary++;
            idx = i;
        }
    }
    if (primary > 1) return false;
    if (primary == 0) {
        if (v->n_files != 1) return false;
        idx = 0;
    }
    *out = v->files[idx];
    return true;
}

static bool append_buf(char *out, size_t out_sz, size_t *used,
                       const char *s) {
    if (!out || !used || !s) return false;
    size_t n = strlen(s);
    if (*used >= out_sz || n >= out_sz - *used) return false;
    memcpy(out + *used, s, n);
    *used += n;
    out[*used] = '\0';
    return true;
}

bool modrinth_url_encode(const char *in, char *out, size_t out_sz) {
    if (!in || !out || out_sz == 0) return false;
    out[0] = '\0';
    static const char hex[] = "0123456789ABCDEF";
    size_t o = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p; p++) {
        unsigned char c = *p;
        bool unreserved = (c >= 'A' && c <= 'Z') ||
                          (c >= 'a' && c <= 'z') ||
                          (c >= '0' && c <= '9') || c == '-' || c == '_' ||
                          c == '.' || c == '~';
        if (unreserved) {
            if (o + 1 >= out_sz) return false;
            out[o++] = (char)c;
        } else {
            if (o + 3 >= out_sz) return false;
            out[o++] = '%';
            out[o++] = hex[c >> 4];
            out[o++] = hex[c & 0x0f];
        }
    }
    out[o] = '\0';
    return true;
}

static bool json_string_field(const char *in, char *out, size_t out_sz) {
    if (!in || !out || out_sz == 0) return false;
    size_t o = 0;
    if (o + 1 >= out_sz) return false;
    out[o++] = '"';
    for (const unsigned char *p = (const unsigned char *)in; *p; p++) {
        unsigned char c = *p;
        if (c == '"' || c == '\\') {
            if (o + 2 >= out_sz) return false;
            out[o++] = '\\';
            out[o++] = (char)c;
        } else if (c < 0x20) {
            if (o + 6 >= out_sz) return false;
            int n = snprintf(out + o, out_sz - o, "\\u%04x", (unsigned)c);
            if (n != 6) return false;
            o += 6;
        } else {
            if (o + 1 >= out_sz) return false;
            out[o++] = (char)c;
        }
    }
    if (o + 1 >= out_sz) return false;
    out[o++] = '"';
    out[o] = '\0';
    return true;
}

static bool validate_mc_version(const char *mc_version) {
    if (!mc_version || !mc_version[0] || strlen(mc_version) >= 64)
        return false;
    for (const unsigned char *p = (const unsigned char *)mc_version; *p; p++) {
        unsigned char c = *p;
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '.' || c == '_' ||
                  c == '-' || c == '+' || c == ' ';
        if (!ok) return false;
    }
    return true;
}

bool modrinth_build_search_url(const char *query, ModrinthProjectType type,
                               const char *mc_version, bool is_fabric,
                               int limit, int offset, char *out,
                               size_t out_sz) {
    if (!out || out_sz == 0) return false;
    out[0] = '\0';
    if (!query || strlen(query) > MODRINTH_MAX_QUERY ||
        !modrinth_type_valid(type) || !validate_mc_version(mc_version))
        return false;
    if ((type == MODRINTH_TYPE_MOD || type == MODRINTH_TYPE_SHADER) &&
        !is_fabric)
        return false;
    if (limit < 1 || limit > 100 || offset < 0) return false;
    char qenc[MODRINTH_MAX_QUERY * 3 + 1];
    if (!modrinth_url_encode(query, qenc, sizeof(qenc))) return false;
    char facets_raw[512];
    const char *loader_facet = "";
    if (type == MODRINTH_TYPE_MOD) loader_facet = ",[\"categories:fabric\"]";
    else if (type == MODRINTH_TYPE_SHADER)
        loader_facet = ",[\"categories:iris\"]";
    int fn = snprintf(facets_raw, sizeof(facets_raw),
                      "[[\"project_type:%s\"],[\"versions:%s\"]%s]",
                      modrinth_type_api_name(type), mc_version, loader_facet);
    if (fn <= 0 || (size_t)fn >= sizeof(facets_raw)) return false;
    char fenc[sizeof(facets_raw) * 3];
    if (!modrinth_url_encode(facets_raw, fenc, sizeof(fenc))) return false;
    char suffix[128];
    int sn = snprintf(suffix, sizeof(suffix),
                      "&index=relevance&limit=%d&offset=%d", limit, offset);
    if (sn <= 0 || (size_t)sn >= sizeof(suffix)) return false;
    size_t used = 0;
    bool ok = append_buf(out, out_sz, &used, MODRINTH_API_BASE "/search?query=") &&
              append_buf(out, out_sz, &used, qenc) &&
              append_buf(out, out_sz, &used, "&facets=") &&
              append_buf(out, out_sz, &used, fenc) &&
              append_buf(out, out_sz, &used, suffix);
    return ok && http_url_modrinth_api_allowed(out);
}

bool modrinth_build_project_versions_url(const char *project_id,
                                         ModrinthProjectType type,
                                         const char *mc_version,
                                         bool is_fabric, char *out,
                                         size_t out_sz) {
    if (!out || out_sz == 0) return false;
    out[0] = '\0';
    if (!modrinth_id_valid(project_id) || !modrinth_type_valid(type) ||
        !validate_mc_version(mc_version))
        return false;
    if ((type == MODRINTH_TYPE_MOD || type == MODRINTH_TYPE_SHADER) &&
        !is_fabric)
        return false;
    char mc_escaped[160];
    if (!json_string_field(mc_version, mc_escaped, sizeof(mc_escaped)))
        return false;
    char gv_raw[192];
    int gn = snprintf(gv_raw, sizeof(gv_raw), "[%s]", mc_escaped);
    if (gn <= 0 || (size_t)gn >= sizeof(gv_raw)) return false;
    char gvenc[sizeof(gv_raw) * 3];
    if (!modrinth_url_encode(gv_raw, gvenc, sizeof(gvenc))) return false;
    char ldenc[128] = "";
    if (type == MODRINTH_TYPE_MOD || type == MODRINTH_TYPE_SHADER) {
        const char *ld_raw = type == MODRINTH_TYPE_MOD ? "[\"fabric\"]"
                                                       : "[\"iris\"]";
        if (!modrinth_url_encode(ld_raw, ldenc, sizeof(ldenc))) return false;
    }
    char prefix[256];
    int pn = snprintf(prefix, sizeof(prefix),
                      MODRINTH_API_BASE "/project/%s/version?", project_id);
    if (pn <= 0 || (size_t)pn >= sizeof(prefix)) return false;
    size_t used = 0;
    bool ok = append_buf(out, out_sz, &used, prefix) &&
              append_buf(out, out_sz, &used, "game_versions=") &&
              append_buf(out, out_sz, &used, gvenc);
    if (ok && ldenc[0]) {
        ok = append_buf(out, out_sz, &used, "&loaders=") &&
             append_buf(out, out_sz, &used, ldenc);
    }
    if (ok) ok = append_buf(out, out_sz, &used, "&include_changelog=false");
    return ok && http_url_modrinth_api_allowed(out);
}

bool modrinth_build_version_url(const char *version_id, char *out,
                                size_t out_sz) {
    if (!out || out_sz == 0) return false;
    out[0] = '\0';
    if (!modrinth_id_valid(version_id)) return false;
    int n = snprintf(out, out_sz, MODRINTH_API_BASE "/version/%s", version_id);
    return n > 0 && (size_t)n < out_sz && http_url_modrinth_api_allowed(out);
}

bool modrinth_build_project_url(const char *project_id, char *out,
                                size_t out_sz) {
    if (!out || out_sz == 0) return false;
    out[0] = '\0';
    if (!modrinth_id_valid(project_id)) return false;
    int n = snprintf(out, out_sz, MODRINTH_API_BASE "/project/%s", project_id);
    return n > 0 && (size_t)n < out_sz && http_url_modrinth_api_allowed(out);
}

static void add_warning(ModrinthResolvedSet *out, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));
static void add_warning(ModrinthResolvedSet *out, const char *fmt, ...) {
    if (!out || out->warning_count >= MODRINTH_MAX_WARNINGS) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(out->warnings[out->warning_count], MODRINTH_WARNING_LEN, fmt, ap);
    va_end(ap);
    out->warning_count++;
}

static bool resolved_has_project(const ModrinthResolvedSet *out,
                                 const char *project_id) {
    if (!out || !project_id || !project_id[0]) return false;
    for (int i = 0; i < out->count; i++)
        if (strcmp(out->items[i].project_id, project_id) == 0) return true;
    return false;
}

static void set_err(char *err, size_t err_sz, const char *msg) {
    if (err && err_sz) snprintf(err, err_sz, "%s", msg ? msg : "");
}

bool modrinth_resolve_dependencies(
    const ModrinthVersion *root, const char *mc_version,
    ModrinthProjectType root_type, bool is_fabric,
    ModrinthFetchVersionFn fetch_version,
    ModrinthFetchProjectVersionsFn fetch_project_versions, void *ctx,
    ModrinthResolvedSet *out, char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!root || !mc_version || !out || !fetch_version ||
        !fetch_project_versions || !modrinth_type_valid(root_type)) {
        set_err(err, err_sz, "Invalid dependency resolver arguments");
        return false;
    }
    memset(out, 0, sizeof(*out));
    if (!modrinth_version_compatible(root, mc_version, root_type, is_fabric)) {
        set_err(err, err_sz,
                "Selected version is not compatible with this profile");
        return false;
    }
    out->items[0] = *root;
    out->types[0] = root_type;
    out->count = 1;

    ModrinthProjectType dep_type =
        root_type == MODRINTH_TYPE_RESOURCEPACK
            ? MODRINTH_TYPE_RESOURCEPACK
            : MODRINTH_TYPE_MOD;
    ModrinthVersion *cand =
        (ModrinthVersion *)calloc(1, sizeof(ModrinthVersion));
    ModrinthVersion *arr = (ModrinthVersion *)calloc(
        MODRINTH_MAX_VERSIONS, sizeof(ModrinthVersion));
    if (!cand || !arr) {
        free(cand);
        free(arr);
        set_err(err, err_sz, "Out of memory resolving dependencies");
        return false;
    }

    bool ok = true;
    for (int i = 0; i < out->count && ok; i++) {
        ModrinthVersion current = out->items[i];
        for (int d = 0; d < current.n_deps && ok; d++) {
            const ModrinthDependency &dep = current.deps[d];
            const char *dep_label = dep.project_id[0]
                                        ? dep.project_id
                                        : (dep.version_id[0] ? dep.version_id
                                                             : "(unknown)");
            if (strcmp(dep.dependency_type, "optional") == 0) {
                out->skipped_optional++;
                add_warning(out, "Ignored optional dependency %s", dep_label);
                continue;
            }
            if (strcmp(dep.dependency_type, "embedded") == 0) {
                out->skipped_embedded++;
                add_warning(out, "Ignored embedded dependency %s", dep_label);
                continue;
            }
            if (strcmp(dep.dependency_type, "incompatible") == 0) {
                out->skipped_incompatible++;
                add_warning(out, "Ignored incompatible dependency marker %s",
                            dep_label);
                continue;
            }
            if (strcmp(dep.dependency_type, "required") != 0) {
                add_warning(out, "Ignored unknown dependency type %s",
                            dep.dependency_type);
                continue;
            }
            if (!dep.version_id[0] && !dep.project_id[0]) {
                ok = false;
                set_err(err, err_sz, "Required dependency has no target");
                break;
            }
            if (dep.project_id[0] &&
                resolved_has_project(out, dep.project_id))
                continue;
            bool already_pinned = false;
            if (dep.version_id[0]) {
                for (int k = 0; k < out->count; k++) {
                    if (strcmp(out->items[k].id, dep.version_id) == 0)
                        already_pinned = true;
                }
            }
            if (already_pinned) continue;

            bool resolved = false;
            if (dep.version_id[0]) {
                memset(cand, 0, sizeof(*cand));
                char ferr[160] = "";
                if (fetch_version(dep.version_id, cand, ctx, ferr,
                                  sizeof(ferr))) {
                    bool project_ok = !dep.project_id[0] ||
                                      strcmp(cand->project_id,
                                             dep.project_id) == 0;
                    bool compatible = modrinth_version_compatible(
                        cand, mc_version, dep_type, is_fabric);
                    bool client_ok = !cand->environment[0] ||
                                     modrinth_environment_client_supported(
                                         cand->environment);
                    if (project_ok && compatible && client_ok) {
                        if (!resolved_has_project(out, cand->project_id)) {
                            if (out->count >= MODRINTH_MAX_RESOLVED_VERSIONS) {
                                ok = false;
                                set_err(err, err_sz,
                                        "Too many required dependencies (limit 12)");
                                break;
                            }
                            out->items[out->count] = *cand;
                            out->types[out->count] = dep_type;
                            out->count++;
                        }
                        resolved = true;
                    }
                }
            }
            if (!resolved && dep.project_id[0]) {
                memset(cand, 0, sizeof(*cand));
                int n = 0;
                char ferr[160] = "";
                if (!fetch_project_versions(dep.project_id, arr,
                                            MODRINTH_MAX_VERSIONS, &n, ctx,
                                            ferr, sizeof(ferr))) {
                    ok = false;
                    char msg[180];
                    snprintf(msg, sizeof(msg),
                             "Could not list required dependency versions%s%s",
                             ferr[0] ? ": " : "", ferr[0] ? ferr : "");
                    set_err(err, err_sz, msg);
                    break;
                }
                int bi = modrinth_best_version_index(arr, n, mc_version,
                                                     dep_type, is_fabric);
                if (bi < 0) {
                    ok = false;
                    set_err(err, err_sz,
                            "No compatible version for required dependency");
                    break;
                }
                if (!resolved_has_project(out, arr[bi].project_id)) {
                    if (out->count >= MODRINTH_MAX_RESOLVED_VERSIONS) {
                        ok = false;
                        set_err(err, err_sz,
                                "Too many required dependencies (limit 12)");
                        break;
                    }
                    out->items[out->count] = arr[bi];
                    out->types[out->count] = dep_type;
                    out->count++;
                }
                resolved = true;
            }
            if (!resolved) {
                ok = false;
                set_err(err, err_sz, "Could not resolve required dependency");
                break;
            }
        }
    }
    free(cand);
    free(arr);
    return ok;
}
