#include "fabric_codec.h"
#include "http_policy.h"

#include <cstdio>
#include <cstring>
#include "cJSON.h"

bool fabric_safe_rel_path(const char *p) {
    if (!p || !p[0] || p[0] == '/') return false;
    for (const unsigned char *q = (const unsigned char *)p; *q; q++) {
        if (*q < 0x20 || *q >= 0x7f) return false;
        if (*q == '\\') return false;
    }
    const char *s = p;
    while (*s) {
        const char *slash = strchr(s, '/');
        size_t n = slash ? (size_t)(slash - s) : strlen(s);
        if (n == 0 || (n == 1 && s[0] == '.') ||
            (n == 2 && s[0] == '.' && s[1] == '.'))
            return false;
        if (!slash) break;
        s = slash + 1;
    }
    return true;
}

bool fabric_loader_version_valid(const char *s, size_t max_field_size) {
    if (!s || !s[0] || max_field_size < 2) return false;
    size_t n = strlen(s);
    if (n >= max_field_size) return false;
    if (s[0] == '.') return false;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '.' || c == '_' ||
                  c == '-' || c == '+';
        if (!ok) return false;
    }
    return true;
}

static bool maven_part_ok(const char *s, size_t n) {
    if (n == 0) return false;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-' ||
                  c == '+';
        if (!ok) return false;
    }
    return true;
}

bool fabric_maven_path(const char *name, char *out, size_t out_sz) {
    if (!name || !out || out_sz == 0) return false;
    out[0] = '\0';
    const char *c1 = strchr(name, ':');
    if (!c1) return false;
    const char *c2 = strchr(c1 + 1, ':');
    if (!c2) return false;
    const char *c3 = strchr(c2 + 1, ':');
    const char *group = name;
    size_t gl = (size_t)(c1 - name);
    const char *artifact = c1 + 1;
    size_t al = (size_t)(c2 - artifact);
    const char *version = c2 + 1;
    size_t vl = (size_t)((c3 ? c3 : name + strlen(name)) - version);
    const char *classifier = c3 ? c3 + 1 : NULL;
    size_t cl = classifier ? strlen(classifier) : 0;
    if (!maven_part_ok(group, gl) || !maven_part_ok(artifact, al) ||
        !maven_part_ok(version, vl) ||
        (classifier && !maven_part_ok(classifier, cl)))
        return false;

    char group_path[192];
    size_t go = 0;
    for (size_t i = 0; i < gl; i++) {
        if (go + 1 >= sizeof(group_path)) return false;
        group_path[go++] = group[i] == '.' ? '/' : group[i];
    }
    group_path[go] = '\0';
    int n = classifier
        ? snprintf(out, out_sz, "%s/%.*s/%.*s/%.*s-%.*s-%s.jar",
                   group_path, (int)al, artifact, (int)vl, version,
                   (int)al, artifact, (int)vl, version, classifier)
        : snprintf(out, out_sz, "%s/%.*s/%.*s/%.*s-%.*s.jar",
                   group_path, (int)al, artifact, (int)vl, version,
                   (int)al, artifact, (int)vl, version);
    return n > 0 && (size_t)n < out_sz && fabric_safe_rel_path(out);
}

static bool json_str(const cJSON *obj, const char *key, char *out, size_t sz) {
    if (!obj || !out || sz == 0) return false;
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!cJSON_IsString(v) || !v->valuestring || !v->valuestring[0]) return false;
    size_t n = strlen(v->valuestring);
    if (n >= sz) return false;
    memcpy(out, v->valuestring, n + 1);
    return true;
}

static bool is_hex40(const char *s, size_t n) {
    if (!s || n != 40) return false;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                  (c >= 'A' && c <= 'F');
        if (!ok) return false;
    }
    return true;
}

bool fabric_profile_parse(const char *json, FabricProfile *out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    if (!json) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return false;
    }
    bool ok = json_str(root, "id", out->id, sizeof(out->id)) &&
              json_str(root, "inheritsFrom", out->inherits_from,
                       sizeof(out->inherits_from)) &&
              json_str(root, "mainClass", out->main_class,
                       sizeof(out->main_class));
    if (ok) {
        const cJSON *args = cJSON_GetObjectItemCaseSensitive(root, "arguments");
        const cJSON *jvm = args ? cJSON_GetObjectItemCaseSensitive(args, "jvm") : NULL;
        if (jvm && !cJSON_IsArray(jvm)) {
            ok = false;
        } else if (cJSON_IsArray(jvm)) {
            const cJSON *a = NULL;
            cJSON_ArrayForEach(a, jvm) {
                if (!cJSON_IsString(a) || !a->valuestring) continue;
                if (out->n_jvm_args >= FABRIC_MAX_JVM_ARGS) { ok = false; break; }
                if (strlen(a->valuestring) >= sizeof(out->jvm_args[0])) {
                    ok = false;
                    break;
                }
                snprintf(out->jvm_args[out->n_jvm_args],
                         sizeof(out->jvm_args[out->n_jvm_args]), "%s",
                         a->valuestring);
                out->n_jvm_args++;
            }
        }
    }
    if (ok) {
        const cJSON *libs = cJSON_GetObjectItemCaseSensitive(root, "libraries");
        if (!cJSON_IsArray(libs)) {
            ok = false;
        } else {
            const cJSON *it = NULL;
            cJSON_ArrayForEach(it, libs) {
                if (!cJSON_IsObject(it)) { ok = false; break; }
                if (out->n_libs >= FABRIC_MAX_LIBS) { ok = false; break; }
                char name[256], base[256], path[256];
                if (!json_str(it, "name", name, sizeof(name)) ||
                    !fabric_maven_path(name, path, sizeof(path))) {
                    ok = false;
                    break;
                }
                if (!json_str(it, "url", base, sizeof(base)))
                    snprintf(base, sizeof(base), "https://maven.fabricmc.net/");
                FabricLibrary &l = out->libs[out->n_libs];
                memset(&l, 0, sizeof(l));
                snprintf(l.path, sizeof(l.path), "%s", path);
                size_t bl = strlen(base);
                int un = snprintf(l.url, sizeof(l.url), "%s%s%s", base,
                                  (bl && base[bl - 1] == '/') ? "" : "/", path);
                if (un <= 0 || (size_t)un >= sizeof(l.url) ||
                    !fabric_safe_rel_path(l.path) ||
                    !http_url_download_allowed(l.url)) {
                    ok = false;
                    break;
                }
                const cJSON *s1 = cJSON_GetObjectItemCaseSensitive(it, "sha1");
                if (s1 && !cJSON_IsNull(s1)) {
                    if (!cJSON_IsString(s1) || !s1->valuestring ||
                        !is_hex40(s1->valuestring, strlen(s1->valuestring))) {
                        ok = false;
                        break;
                    }
                    snprintf(l.sha1, sizeof(l.sha1), "%s", s1->valuestring);
                }
                const cJSON *sz = cJSON_GetObjectItemCaseSensitive(it, "size");
                if (sz && !cJSON_IsNull(sz)) {
                    if (!cJSON_IsNumber(sz)) { ok = false; break; }
                    double d = sz->valuedouble;
                    if (!(d >= 1.0) ||
                        d > (double)TESSEL_HTTP_MAX_DOWNLOAD_BYTES ||
                        (double)(long long)d != d) {
                        ok = false;
                        break;
                    }
                    l.size = (long long)d;
                }
                out->n_libs++;
            }
        }
    }
    cJSON_Delete(root);
    if (!ok) {
        memset(out, 0, sizeof(*out));
        return false;
    }
    return out->n_libs > 0;
}

bool fabric_loader_pick(const char *json, char *out, size_t out_sz) {
    if (!json || !out || out_sz == 0) return false;
    out[0] = '\0';
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    bool ok = false;
    if (cJSON_IsArray(root)) {
        char first[64] = "";
        const cJSON *it = NULL;
        cJSON_ArrayForEach(it, root) {
            if (!cJSON_IsObject(it)) continue;
            const cJSON *loader = cJSON_GetObjectItemCaseSensitive(it, "loader");
            char ver[64];
            if (!loader || !json_str(loader, "version", ver, sizeof(ver))) continue;
            if (!fabric_loader_version_valid(ver, sizeof(ver))) continue;
            if (!first[0]) snprintf(first, sizeof(first), "%s", ver);
            const cJSON *stable = cJSON_GetObjectItemCaseSensitive(loader, "stable");
            if (cJSON_IsTrue(stable)) {
                int n = snprintf(out, out_sz, "%s", ver);
                ok = n > 0 && (size_t)n < out_sz;
                break;
            }
        }
        if (!ok && first[0]) {
            int n = snprintf(out, out_sz, "%s", first);
            ok = n > 0 && (size_t)n < out_sz;
        }
    }
    cJSON_Delete(root);
    if (!ok) out[0] = '\0';
    return ok;
}

bool fabric_sha1_from_sidecar(const char *text, char *out, size_t out_sz) {
    if (!text || !out || out_sz < 41) return false;
    out[0] = '\0';
    const char *p = text;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (!is_hex40(p, strlen(p) >= 40 ? 40 : strlen(p))) return false;
    // After the digest allow only end, whitespace or a whitespace-separated
    // filename (some mirrors use sha1sum-style "hash  filename").
    const char *rest = p + 40;
    if (*rest && *rest != ' ' && *rest != '\t' && *rest != '\r' && *rest != '\n')
        return false;
    memcpy(out, p, 40);
    out[40] = '\0';
    return true;
}

static bool api_mc_version_ok(const char *mc) {
    if (!mc || !mc[0]) return false;
    size_t n = strlen(mc);
    if (n >= FABRIC_API_VERSION_MAX) return false;
    if (mc[0] == '.' || strchr(mc, '+')) return false;
    return maven_part_ok(mc, n);
}

static bool api_numeric_prefix_ok(const char *s, size_t n) {
    if (n == 0) return false;
    bool saw_digit = false;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        if (c == '.') {
            if (!saw_digit) return false;
            saw_digit = false;
        } else if (c >= '0' && c <= '9') {
            saw_digit = true;
        } else {
            return false;
        }
    }
    return saw_digit;
}

// Shape check for a version string usable in URLs/filenames: numeric dotted
// prefix + '+' + non-empty Maven-safe suffix, exactly one '+'.
static bool api_version_shape_ok(const char *version) {
    if (!version || !version[0]) return false;
    size_t n = strlen(version);
    if (n >= FABRIC_API_VERSION_MAX || version[0] == '.') return false;
    if (!maven_part_ok(version, n)) return false;
    const char *plus = strchr(version, '+');
    if (!plus || plus == version || strchr(plus + 1, '+')) return false;
    size_t plen = (size_t)(plus - version);
    if (!api_numeric_prefix_ok(version, plen)) return false;
    const char *suffix = plus + 1;
    size_t slen = n - plen - 1;
    if (slen == 0 || suffix[0] == '.') return false;
    return maven_part_ok(suffix, slen);
}

bool fabric_api_version_valid(const char *version, const char *mc_version) {
    if (!api_version_shape_ok(version) || !api_mc_version_ok(mc_version))
        return false;
    const char *plus = strchr(version, '+');
    if (!plus) return false;
    return strcmp(plus + 1, mc_version) == 0;
}

static int api_version_cmp(const char *a, const char *b) {
    const char *pa = strchr(a, '+');
    const char *pb = strchr(b, '+');
    size_t alen = pa ? (size_t)(pa - a) : strlen(a);
    size_t blen = pb ? (size_t)(pb - b) : strlen(b);
    size_t ia = 0, ib = 0;
    while (ia < alen || ib < blen) {
        unsigned long long va = 0, vb = 0;
        while (ia < alen && a[ia] != '.') {
            unsigned d = (unsigned)(a[ia] - '0');
            if (va > (0xffffffffffffffffULL - d) / 10ULL)
                va = 0xffffffffffffffffULL;
            else
                va = va * 10ULL + d;
            ia++;
        }
        if (ia < alen && a[ia] == '.') ia++;
        while (ib < blen && b[ib] != '.') {
            unsigned d = (unsigned)(b[ib] - '0');
            if (vb > (0xffffffffffffffffULL - d) / 10ULL)
                vb = 0xffffffffffffffffULL;
            else
                vb = vb * 10ULL + d;
            ib++;
        }
        if (ib < blen && b[ib] == '.') ib++;
        if (va < vb) return -1;
        if (va > vb) return 1;
    }
    return 0;
}

bool fabric_api_version_pick(const char *metadata_xml, const char *mc_version,
                             char *out, size_t out_sz) {
    if (!out || out_sz == 0) return false;
    out[0] = '\0';
    if (!metadata_xml || !api_mc_version_ok(mc_version)) return false;
    char best[FABRIC_API_VERSION_MAX] = "";
    const char *p = metadata_xml;
    while ((p = strstr(p, "<version>")) != NULL) {
        p += 9;
        const char *end = strstr(p, "</version>");
        if (!end) break;
        const char *s = p;
        while (s < end && (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n'))
            s++;
        const char *e = end;
        while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' ||
                         e[-1] == '\n'))
            e--;
        size_t len = (size_t)(e - s);
        if (len > 0 && len < sizeof(best)) {
            char cand[FABRIC_API_VERSION_MAX];
            memcpy(cand, s, len);
            cand[len] = '\0';
            if (fabric_api_version_valid(cand, mc_version) &&
                (!best[0] || api_version_cmp(cand, best) > 0))
                memcpy(best, cand, len + 1);
        }
        p = end + 10;
    }
    if (!best[0]) return false;
    size_t n = strlen(best);
    if (n >= out_sz) return false;
    memcpy(out, best, n + 1);
    return true;
}

bool fabric_api_urls(const char *version, char *jar_url, size_t jar_sz,
                     char *sha1_url, size_t sha1_sz) {
    if (jar_url && jar_sz) jar_url[0] = '\0';
    if (sha1_url && sha1_sz) sha1_url[0] = '\0';
    if (!jar_url || !sha1_url || !api_version_shape_ok(version)) return false;
    int n = snprintf(jar_url, jar_sz,
                     "https://maven.fabricmc.net/net/fabricmc/fabric-api/"
                     "fabric-api/%s/fabric-api-%s.jar",
                     version, version);
    if (n <= 0 || (size_t)n >= jar_sz) {
        jar_url[0] = '\0';
        return false;
    }
    int sn = snprintf(sha1_url, sha1_sz, "%s.sha1", jar_url);
    if (sn <= 0 || (size_t)sn >= sha1_sz) {
        jar_url[0] = '\0';
        sha1_url[0] = '\0';
        return false;
    }
    if (!http_url_download_allowed(jar_url) ||
        !http_url_download_allowed(sha1_url)) {
        jar_url[0] = '\0';
        sha1_url[0] = '\0';
        return false;
    }
    return true;
}

bool fabric_api_mod_filename(const char *version, char *out, size_t out_sz) {
    if (out && out_sz) out[0] = '\0';
    if (!out || !out_sz || !api_version_shape_ok(version)) return false;
    int n = snprintf(out, out_sz, "fabric-api-%s.jar", version);
    if (n <= 0 || (size_t)n >= out_sz || !fabric_safe_rel_path(out)) {
        out[0] = '\0';
        return false;
    }
    return true;
}

bool fabric_api_is_api_jar_name(const char *name) {
    if (!name) return false;
    size_t n = strlen(name);
    const char *prefix = "fabric-api-";
    const size_t plen = 11;
    if (n <= plen + 4) return false;
    if (strncmp(name, prefix, plen) != 0) return false;
    if (strcmp(name + n - 4, ".jar") != 0) return false;
    for (size_t i = 0; i < n; i++) {
        if (name[i] == '/' || name[i] == '\\') return false;
    }
    return true;
}
