#include "http_policy.h"

#include <cstdio>
#include <cstring>
#include <strings.h>

static bool ascii_alpha(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

static bool ascii_digit(unsigned char c) { return c >= '0' && c <= '9'; }

static char ascii_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

static bool host_char_ok(unsigned char c) {
    return ascii_alpha(c) || ascii_digit(c) || c == '-' || c == '.';
}

static bool host_is_ip_literal(const char *host) {
    if (!host || !host[0]) return false;
    // Bracketed IPv6 is already rejected by the parser. Reject dotted-quad
    // IPv4 literals and all-numeric labels so only DNS names reach the list.
    bool all_digits_or_dots = true;
    bool has_dot = false;
    for (const char *p = host; *p; p++) {
        if (*p == '.') has_dot = true;
        else if (!ascii_digit((unsigned char)*p)) all_digits_or_dots = false;
    }
    if (all_digits_or_dots) return true;
    // Also reject purely numeric last labels, e.g. 0x7f.0.0.1 style lookalikes
    // with numeric components (they are not in the allowlist anyway).
    if (has_dot) {
        const char *last = strrchr(host, '.');
        if (last && last[1]) {
            bool numeric = true;
            for (const char *p = last + 1; *p; p++)
                if (!ascii_digit((unsigned char)*p)) { numeric = false; break; }
            if (numeric) return true;
        }
    }
    return false;
}

bool http_url_parse(const char *url, char *host, size_t host_sz, int *port) {
    if (host && host_sz) host[0] = '\0';
    if (port) *port = 0;
    if (!url || !host || host_sz < 2) return false;

    static const char scheme[] = "https://";
    for (size_t i = 0; i < sizeof(scheme) - 1; i++) {
        unsigned char c = (unsigned char)url[i];
        if (!c || ascii_lower((char)c) != scheme[i]) return false;
    }
    for (const unsigned char *q = (const unsigned char *)url; *q; q++) {
        if (*q <= 0x20 || *q >= 0x7f || *q == '\\') return false;
    }
    const char *p = url + sizeof(scheme) - 1;
    if (!*p) return false;

    const char *auth = p;
    while (*p && *p != '/' && *p != '?' && *p != '#') {
        unsigned char c = (unsigned char)*p;
        if (c <= 0x20 || c >= 0x7f || c == '@' || c == '\\' || c == '[' || c == ']')
            return false;
        p++;
    }
    size_t alen = (size_t)(p - auth);
    if (alen == 0) return false;

    const char *host_start = auth;
    size_t host_len = alen;
    int parsed_port = 0;
    const char *colon = NULL;
    for (const char *q = auth; q < p; q++) {
        if (*q == ':') {
            if (colon) return false; // more than one colon (IPv6 or bad port)
            colon = q;
        }
    }
    if (colon) {
        host_len = (size_t)(colon - auth);
        const char *ps = colon + 1;
        if (ps >= p) return false;
        long v = 0;
        for (const char *q = ps; q < p; q++) {
            if (!ascii_digit((unsigned char)*q)) return false;
            v = v * 10 + (*q - '0');
            if (v > 65535) return false;
        }
        if (v <= 0) return false;
        parsed_port = (int)v;
    }
    if (host_len == 0 || host_len >= 128 || host_len >= host_sz) return false;
    // Reject leading/trailing dots, empty labels and non-DNS characters.
    if (host_start[0] == '.' || host_start[host_len - 1] == '.') return false;
    bool prev_dot = false;
    for (size_t i = 0; i < host_len; i++) {
        unsigned char c = (unsigned char)host_start[i];
        if (!host_char_ok(c)) return false;
        if (c == '.') {
            if (prev_dot) return false;
            prev_dot = true;
        } else {
            prev_dot = false;
        }
        host[i] = ascii_lower((char)c);
    }
    host[host_len] = '\0';
    if (host_is_ip_literal(host)) return false;

    if (port) *port = parsed_port ? parsed_port : 443;
    return true;
}

static bool host_in_list(const char *host, const char *const *list, size_t n) {
    if (!host || !host[0]) return false;
    for (size_t i = 0; i < n; i++) {
        if (strcasecmp(host, list[i]) == 0) return true;
    }
    return false;
}

bool http_mojang_host_allowed(const char *host) {
    static const char *const ALLOWED[] = {
        "piston-meta.mojang.com",
        "piston-data.mojang.com",
        "launchermeta.mojang.com",
        "launcher.mojang.com",
        "libraries.minecraft.net",
        "resources.download.minecraft.net",
    };
    return host_in_list(host, ALLOWED, sizeof(ALLOWED) / sizeof(ALLOWED[0]));
}

bool http_fabric_host_allowed(const char *host) {
    static const char *const ALLOWED[] = {
        "meta.fabricmc.net",
        "maven.fabricmc.net",
    };
    return host_in_list(host, ALLOWED, sizeof(ALLOWED) / sizeof(ALLOWED[0]));
}

bool http_download_host_allowed(const char *host) {
    return http_mojang_host_allowed(host) || http_fabric_host_allowed(host);
}

static bool url_allowed_for(const char *url,
                            bool (*host_allowed)(const char *)) {
    char host[128];
    int port = 0;
    if (!http_url_parse(url, host, sizeof(host), &port)) return false;
    if (port != 443) return false;
    return host_allowed(host);
}

bool http_modrinth_api_host_allowed(const char *host) {
    static const char *const ALLOWED[] = {TESSEL_MODRINTH_API_HOST};
    return host_in_list(host, ALLOWED, sizeof(ALLOWED) / sizeof(ALLOWED[0]));
}

bool http_modrinth_cdn_host_allowed(const char *host) {
    static const char *const ALLOWED[] = {TESSEL_MODRINTH_CDN_HOST};
    return host_in_list(host, ALLOWED, sizeof(ALLOWED) / sizeof(ALLOWED[0]));
}

static const char *url_path_part(const char *url) {
    if (!url) return NULL;
    const char *p = strstr(url, "://");
    if (!p) return NULL;
    p += 3;
    while (*p && *p != '/' && *p != '?' && *p != '#') p++;
    return p;
}

static bool url_path_prefix_safe(const char *url, const char *prefix) {
    const char *path = url_path_part(url);
    if (!path || path[0] != '/') return false;
    size_t plen = strlen(prefix);
    if (strncmp(path, prefix, plen) != 0) return false;
    const char *end = strchr(path, '?');
    if (!end) end = strchr(path, '#');
    if (!end) end = path + strlen(path);
    for (const char *p = path; p < end; p++) {
        if (p + 1 < end && p[0] == '.' && p[1] == '.') return false;
        if (p + 4 <= end && p[0] == '%' && p[1] == '2' &&
            (p[2] == 'e' || p[2] == 'E')) {
            // Reject percent-encoded dot segments such as %2e%2e.
            if (p + 6 <= end && p[3] == '%' && p[4] == '2' &&
                (p[5] == 'e' || p[5] == 'E'))
                return false;
            if (p + 4 < end && p[3] == '.' && p[4] == '.') return false;
        }
    }
    return true;
}

bool http_url_modrinth_api_allowed(const char *url) {
    char host[128];
    int port = 0;
    if (!http_url_parse(url, host, sizeof(host), &port)) return false;
    if (port != 443) return false;
    if (!http_modrinth_api_host_allowed(host)) return false;
    return url_path_prefix_safe(url, "/v2/");
}

bool http_url_modrinth_download_allowed(const char *url) {
    char host[128];
    int port = 0;
    if (!http_url_parse(url, host, sizeof(host), &port)) return false;
    if (port != 443) return false;
    if (!http_modrinth_cdn_host_allowed(host)) return false;
    return url_path_prefix_safe(url, "/data/");
}

static bool services_probe_url_exact(const char *url, const char *host,
                                     const char *path) {
    char parsed_host[128];
    int port = 0;
    if (!http_url_parse(url, parsed_host, sizeof(parsed_host), &port))
        return false;
    if (port != 443) return false;
    if (strcasecmp(parsed_host, host) != 0) return false;
    const char *p = url_path_part(url);
    return p && strcmp(p, path) == 0;
}

bool http_url_services_probe_allowed(const char *url) {
    if (!url) return false;
    return services_probe_url_exact(
               url, "api.minecraftservices.com", "/publickeys") ||
           services_probe_url_exact(
               url, "discovery.minecraftservices.com", "/minecraft/client");
}

bool http_user_agent_build(const char *version, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return false;
    out[0] = '\0';
    if (!version || !version[0]) return false;
    size_t vn = strlen(version);
    if (vn > 48) return false;
    for (size_t i = 0; i < vn; i++) {
        unsigned char c = (unsigned char)version[i];
        if (!(ascii_alpha(c) || ascii_digit(c) || c == '.' || c == '-' ||
              c == '_' || c == '+'))
            return false;
    }
    int n = snprintf(out, out_sz,
                     "MaCHeaMaRoBi/tessel/%s (Tessel PS4 launcher)", version);
    return n > 0 && (size_t)n < out_sz;
}

void http_rate_limit_reset(HttpRateLimit *rl) {
    if (!rl) return;
    memset(rl, 0, sizeof(*rl));
}

static bool parse_decimal_header(const char *value, unsigned long long *out) {
    if (!value || !out) return false;
    while (*value == ' ' || *value == '\t') value++;
    if (*value < '0' || *value > '9') return false;
    unsigned long long v = 0;
    while (*value >= '0' && *value <= '9') {
        unsigned d = (unsigned)(*value - '0');
        if (v > (0xffffffffffffffffULL - d) / 10ULL) return false;
        v = v * 10ULL + d;
        value++;
    }
    while (*value == ' ' || *value == '\t' || *value == '\r' ||
           *value == '\n')
        value++;
    if (*value != '\0') return false;
    *out = v;
    return true;
}

void http_rate_limit_header(HttpRateLimit *rl, const char *name,
                            const char *value) {
    if (!rl || !name || !value) return;
    unsigned long long v = 0;
    if (!parse_decimal_header(value, &v)) return;
    // Clamp to a sane window (60 days) so malformed/hostile headers cannot
    // overflow later millisecond calculations.
    const unsigned long long kMax = 60ULL * 24ULL * 60ULL * 60ULL;
    if (v > kMax) v = kMax;
    if (strcasecmp(name, "X-Ratelimit-Limit") == 0) {
        rl->has_limit = true;
        rl->limit = v;
    } else if (strcasecmp(name, "X-Ratelimit-Remaining") == 0) {
        rl->has_remaining = true;
        rl->remaining = v;
    } else if (strcasecmp(name, "X-Ratelimit-Reset") == 0) {
        rl->has_reset = true;
        rl->reset_seconds = v;
    }
}

bool http_retry_after_parse(const char *value,
                            unsigned long long *out_seconds) {
    if (!out_seconds) return false;
    unsigned long long v = 0;
    if (!parse_decimal_header(value, &v)) return false;
    const unsigned long long kMax = 24ULL * 60ULL * 60ULL;
    if (v > kMax) v = kMax;
    *out_seconds = v;
    return true;
}

bool http_url_mojang_allowed(const char *url) {
    return url_allowed_for(url, http_mojang_host_allowed);
}

bool http_url_fabric_allowed(const char *url) {
    return url_allowed_for(url, http_fabric_host_allowed);
}

bool http_url_download_allowed(const char *url) {
    return url_allowed_for(url, http_download_host_allowed);
}

bool http_update_host_allowed(const char *host) {
    static const char *const ALLOWED[] = {"api.github.com"};
    return host_in_list(host, ALLOWED, sizeof(ALLOWED) / sizeof(ALLOWED[0]));
}

bool http_url_update_allowed(const char *url) {
    char host[128];
    int port = 0;
    if (!http_url_parse(url, host, sizeof(host), &port)) return false;
    if (port != 443) return false;
    if (!http_update_host_allowed(host)) return false;
    const char *path = url_path_part(url);
    if (!path || path[0] != '/') return false;
    char expected[192];
    int n = snprintf(expected, sizeof(expected), "/repos/%s/%s/releases/latest",
                     TESSEL_UPDATE_REPO_OWNER, TESSEL_UPDATE_REPO_NAME);
    if (n <= 0 || (size_t)n >= sizeof(expected)) return false;
    // Exact path: case-insensitive owner/repo, no trailing slash/query/fragment.
    return strlen(path) == (size_t)n &&
           strncasecmp(path, expected, (size_t)n) == 0;
}

static bool repo_token_ok(const char *s) {
    if (!s || !s[0]) return false;
    size_t n = strlen(s);
    if (n >= 64) return false;
    if (s[0] == '.') return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (!(ascii_alpha(c) || ascii_digit(c) || c == '-' || c == '_' ||
              c == '.'))
            return false;
    }
    return true;
}

bool http_url_github_release_allowed(const char *url, const char *owner,
                                     const char *repo) {
    if (!repo_token_ok(owner) || !repo_token_ok(repo)) return false;
    char host[128];
    int port = 0;
    if (!http_url_parse(url, host, sizeof(host), &port)) return false;
    if (port != 443) return false;
    if (strcasecmp(host, "github.com") != 0) return false;
    const char *path = url_path_part(url);
    if (!path || path[0] != '/') return false;
    char prefix[192];
    int n = snprintf(prefix, sizeof(prefix), "/%s/%s/releases/tag/", owner,
                     repo);
    if (n <= 0 || (size_t)n >= sizeof(prefix)) return false;
    if (strncasecmp(path, prefix, (size_t)n) != 0) return false;
    const char *suffix = path + (size_t)n;
    if (!suffix[0]) return false;
    if (strchr(suffix, '?') || strchr(suffix, '#')) return false;
    if (strstr(suffix, "..") != NULL) return false;
    return true;
}

bool http_content_range_parse(const char *value, unsigned long long *start,
                              unsigned long long *end,
                              unsigned long long *total) {
    if (!value || !start || !end || !total) return false;
    const char *p = value;
    while (*p == ' ' || *p == '\t') p++;
    static const char unit[] = "bytes";
    for (size_t i = 0; i < sizeof(unit) - 1; i++) {
        if (ascii_lower(*p) != unit[i]) return false;
        p++;
    }
    if (*p != ' ' && *p != '\t') return false;
    while (*p == ' ' || *p == '\t') p++;

    unsigned long long a = 0, b = 0, t = 0;
    if (!ascii_digit((unsigned char)*p)) return false;
    while (ascii_digit((unsigned char)*p)) {
        unsigned d = (unsigned)(*p - '0');
        if (a > (0xffffffffffffffffULL - d) / 10ULL) return false;
        a = a * 10ULL + d;
        p++;
    }
    if (*p++ != '-') return false;
    if (!ascii_digit((unsigned char)*p)) return false;
    while (ascii_digit((unsigned char)*p)) {
        unsigned d = (unsigned)(*p - '0');
        if (b > (0xffffffffffffffffULL - d) / 10ULL) return false;
        b = b * 10ULL + d;
        p++;
    }
    if (*p++ != '/') return false;
    if (!ascii_digit((unsigned char)*p)) return false; // reject wildcard total
    while (ascii_digit((unsigned char)*p)) {
        unsigned d = (unsigned)(*p - '0');
        if (t > (0xffffffffffffffffULL - d) / 10ULL) return false;
        t = t * 10ULL + d;
        p++;
    }
    while (*p == ' ' || *p == '\t') p++;
    if (*p != '\0') return false;
    if (b < a) return false;
    if (t == 0 || t <= b) return false;
    *start = a;
    *end = b;
    *total = t;
    return true;
}

HttpTransferAction http_download_resume_decision(
    unsigned long long existing_size, int status, const char *content_range,
    unsigned long long expected_total, bool have_content_length,
    unsigned long long content_length) {
    if (status == 200) {
        if (expected_total > 0 && have_content_length &&
            content_length != expected_total)
            return HTTP_TRANSFER_REJECT;
        return HTTP_TRANSFER_FRESH;
    }
    if (status == 206) {
        if (existing_size == 0) return HTTP_TRANSFER_REJECT;
        unsigned long long start = 0, end = 0, total = 0;
        if (!http_content_range_parse(content_range, &start, &end, &total))
            return HTTP_TRANSFER_REJECT;
        if (start != existing_size) return HTTP_TRANSFER_REJECT;
        if (expected_total > 0 && total != expected_total)
            return HTTP_TRANSFER_REJECT;
        if (have_content_length &&
            content_length != (end - start + 1ULL))
            return HTTP_TRANSFER_REJECT;
        return HTTP_TRANSFER_APPEND;
    }
    if (status == 416) {
        return existing_size > 0 ? HTTP_TRANSFER_RESTART
                                 : HTTP_TRANSFER_REJECT;
    }
    return HTTP_TRANSFER_REJECT;
}

bool http_size_within_limit(unsigned long long bytes, unsigned long long limit) {
    return limit > 0 && bytes <= limit;
}

bool http_download_expected_size_ok(unsigned long long expected,
                                    unsigned long long limit) {
    return expected > 0 && limit > 0 && expected <= limit;
}

bool http_download_complete_size_ok(unsigned long long actual,
                                    unsigned long long expected,
                                    unsigned long long limit) {
    if (!http_size_within_limit(actual, limit)) return false;
    if (expected == 0) return false;
    return actual == expected;
}

bool http_failure_keeps_part(int status, int err) {
    if (err == HTTP_ERR_POLICY || err == HTTP_ERR_LIMIT ||
        err == HTTP_ERR_RANGE || err == HTTP_ERR_IO)
        return false;
    if (err == HTTP_ERR_SIZE) return true;
    if (status == 0) return true;
    if (status == 408 || status == 429 || status >= 500) return true;
    if (status == 200 || status == 206) return true;
    return false;
}

bool http_part_path(const char *final_path, char *out, size_t out_sz) {
    if (!final_path || !final_path[0] || !out || out_sz == 0) return false;
    int n = snprintf(out, out_sz, "%s.part", final_path);
    return n > 0 && (size_t)n < out_sz;
}

bool http_temp_name_is_sweepable(const char *name) {
    if (!name) return false;
    size_t n = strlen(name);
    if (n > 4 && strcmp(name + n - 4, ".tmp") == 0) return true; // legacy temp
    if (strstr(name, ".tmp.") != NULL) return true; // unique atomic temp
    // .part is a resumable download and must survive a restart.
    return false;
}
