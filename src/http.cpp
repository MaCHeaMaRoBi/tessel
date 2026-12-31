#include "http.h"
#include "http_policy.h"
#include "log.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <orbis/Http.h>
#include <orbis/Ssl.h>
#include <orbis/Net.h>
#include <orbis/Sysmodule.h>

#define NET_POOLSIZE (4 * 1024)
// Sony's SSL pool needs at least 256 KiB per connection plus ~4 KiB/cert.
#define TESSEL_SSL_POOLSIZE (1024 * 1024U)
#define TESSEL_HTTP_POOLSIZE (512 * 1024U)
// Descriptive User-Agent required by the Modrinth public API (also used for
// the launcher's other HTTP requests). TESSEL_VERSION comes from the Makefile.
static const char *http_user_agent(void) {
    static char ua[160];
    static bool ready = false;
    if (!ready) {
        if (!http_user_agent_build(TESSEL_VERSION, ua, sizeof(ua)))
            snprintf(ua, sizeof(ua),
                     "MaCHeaMaRoBi/tessel/%s (Tessel PS4 launcher)",
                     TESSEL_VERSION);
        ready = true;
    }
    return ua;
}
// libSceHttp header modes (not named in the OpenOrbis headers).
#define HTTP_HEADER_OVERWRITE 0
#define HTTP_HEADER_ADD 1

static const size_t MAX_RESPONSE = 4 * 1024 * 1024;

// Per-operation libSceHttp timeouts (microseconds).
static const uint32_t HTTP_TIMEOUT_RESOLVE_US = 5 * 1000 * 1000;
static const uint32_t HTTP_TIMEOUT_CONNECT_US = 10 * 1000 * 1000;
static const uint32_t HTTP_TIMEOUT_SEND_US = 15 * 1000 * 1000;
static const uint32_t HTTP_TIMEOUT_RECV_US = 30 * 1000 * 1000;

struct HttpTimeouts {
    uint32_t resolve_us;
    uint32_t connect_us;
    uint32_t send_us;
    uint32_t recv_us;
};

// libSceHttp/libSceNet and the keep-alive/template state below are not
// re-entrant or safe for concurrent requests. Serialize every public HTTP
// entry point; recursive so http_get/http_request may call http_init while
// holding the lock. Workers still keep the UI thread off blocking calls.
static std::recursive_mutex g_http_mutex;

static int g_net_mem = -1;
static int g_ssl_ctx = -1;
static int g_http_ctx = -1;
static bool g_net_inited = false;
static bool g_ready = false;
// Keep-alive cache for sequential file downloads from the same host.
static int g_ka_tpl = -1, g_ka_conn = -1;
static char g_ka_host[128];

typedef int32_t (*SceHttpTimeoutFn)(int32_t, uint32_t);
typedef int32_t (*SceHttpRedirectFn)(int32_t, int32_t);

static void ka_drop(void) {
    if (g_ka_conn >= 0) sceHttpDeleteConnection(g_ka_conn);
    if (g_ka_tpl >= 0) sceHttpDeleteTemplate(g_ka_tpl);
    g_ka_conn = g_ka_tpl = -1;
    g_ka_host[0] = '\0';
}

static void http_cleanup(void) {
    ka_drop();
    if (g_http_ctx >= 0) { sceHttpTerm(g_http_ctx); g_http_ctx = -1; }
    if (g_ssl_ctx >= 0) { sceSslTerm(); g_ssl_ctx = -1; }
    if (g_net_mem >= 0) { sceNetPoolDestroy(g_net_mem); g_net_mem = -1; }
    if (g_net_inited) { sceNetTerm(); g_net_inited = false; }
    g_ready = false;
}

// OpenOrbis declares sceHttpSetRecvTimeOut/sceHttpSetAutoRedirect as void()
// stubs, but libSceHttp exports the real functions. Call them through typed
// pointers matching the PS4 ABI.
static int configure_template(int tpl, const HttpTimeouts *to) {
    uint32_t resolve_us = to ? to->resolve_us : HTTP_TIMEOUT_RESOLVE_US;
    uint32_t connect_us = to ? to->connect_us : HTTP_TIMEOUT_CONNECT_US;
    uint32_t send_us = to ? to->send_us : HTTP_TIMEOUT_SEND_US;
    uint32_t recv_us = to ? to->recv_us : HTTP_TIMEOUT_RECV_US;
    int32_t rc;
    if ((rc = sceHttpSetResolveTimeOut(tpl, resolve_us)) < 0)
        return rc;
    if ((rc = sceHttpSetConnectTimeOut(tpl, connect_us)) < 0)
        return rc;
    if ((rc = sceHttpSetSendTimeOut(tpl, send_us)) < 0)
        return rc;
    SceHttpTimeoutFn recv =
        reinterpret_cast<SceHttpTimeoutFn>(sceHttpSetRecvTimeOut);
    if (!recv) return HTTP_ERR_IO;
    if ((rc = recv(tpl, recv_us)) < 0) return rc;
    // Never follow redirects automatically: a 3xx must fail so an allowlisted
    // URL cannot bounce the request to another host.
    SceHttpRedirectFn redirect =
        reinterpret_cast<SceHttpRedirectFn>(sceHttpSetAutoRedirect);
    if (!redirect) return HTTP_ERR_IO;
    if ((rc = redirect(tpl, 0)) < 0) return rc;
    return 0;
}

static bool is_tchar(unsigned char c) {
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
        return true;
    switch (c) {
        case '!': case '#': case '$': case '%': case '&': case '\'': case '*':
        case '+': case '-': case '.': case '^': case '_': case '`': case '|': case '~':
            return true;
        default:
            return false;
    }
}

static bool header_name_valid(const char *s, size_t n) {
    if (!s || n == 0 || n >= 64) return false;
    for (size_t i = 0; i < n; i++)
        if (!is_tchar((unsigned char)s[i])) return false;
    return true;
}

static bool header_value_valid(const char *s) {
    if (!s) return false;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p < 0x20 || *p == 0x7f) return false;
    }
    return true;
}

static size_t existing_file_size(const char *path) {
    if (!path) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    bool ok = fseek(f, 0, SEEK_END) == 0;
    long sz = ok ? ftell(f) : -1;
    fclose(f);
    if (!ok || sz <= 0) return 0;
    return (size_t)sz;
}

static bool response_header_get(int req, const char *name, char *out,
                                size_t out_sz) {
    if (!name || !out || out_sz == 0) return false;
    out[0] = '\0';
    char *headers = NULL;
    size_t header_size = 0;
    int32_t rc = sceHttpGetAllResponseHeaders(req, &headers, &header_size);
    if (rc < 0 || !headers || header_size == 0) return false;
    // The pointer is owned by libSceHttp's request buffer; copy the value out
    // before the request is deleted (do not free it).
    size_t name_len = strlen(name);
    const char *p = headers;
    const char *end = headers + header_size;
    while (p < end) {
        const char *line = p;
        const char *nl = (const char *)memchr(p, '\n', (size_t)(end - p));
        const char *line_end = nl ? nl : end;
        p = nl ? nl + 1 : end;
        const char *colon = (const char *)memchr(line, ':', (size_t)(line_end - line));
        if (!colon) continue;
        size_t nlen = (size_t)(colon - line);
        while (nlen > 0 && (line[nlen - 1] == ' ' || line[nlen - 1] == '\t'))
            nlen--;
        if (nlen != name_len || strncasecmp(line, name, nlen) != 0) continue;
        const char *v = colon + 1;
        while (v < line_end && (*v == ' ' || *v == '\t')) v++;
        const char *ve = line_end;
        while (ve > v && (ve[-1] == '\r' || ve[-1] == ' ' || ve[-1] == '\t'))
            ve--;
        size_t vlen = (size_t)(ve - v);
        if (vlen + 1 > out_sz) return false;
        memcpy(out, v, vlen);
        out[vlen] = '\0';
        return true;
    }
    return false;
}

static void capture_modrinth_headers(int req, HttpRateLimit *rate_limit,
                                   unsigned long long *retry_after) {
    if (retry_after) *retry_after = 0;
    if (!rate_limit && !retry_after) return;
    char buf[128];
    if (response_header_get(req, "Retry-After", buf, sizeof(buf))) {
        unsigned long long sec = 0;
        if (http_retry_after_parse(buf, &sec)) {
            if (retry_after) *retry_after = sec;
        }
    }
    if (!rate_limit) return;
    if (response_header_get(req, "X-Ratelimit-Limit", buf, sizeof(buf)))
        http_rate_limit_header(rate_limit, "X-Ratelimit-Limit", buf);
    if (response_header_get(req, "X-Ratelimit-Remaining", buf, sizeof(buf)))
        http_rate_limit_header(rate_limit, "X-Ratelimit-Remaining", buf);
    if (response_header_get(req, "X-Ratelimit-Reset", buf, sizeof(buf)))
        http_rate_limit_header(rate_limit, "X-Ratelimit-Reset", buf);
}

int http_init(void) {
    std::lock_guard<std::recursive_mutex> lock(g_http_mutex);
    if (g_ready) return 0;
    int rc;

    if ((rc = sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET)) < 0) return rc;
    if ((rc = sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_HTTP)) < 0) return rc;
    if ((rc = sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SSL)) < 0) return rc;
    if ((rc = sceNetInit()) < 0) return rc;
    g_net_inited = true;
    if ((rc = sceNetPoolCreate("tessel", NET_POOLSIZE, 0)) < 0) { http_cleanup(); return rc; }
    g_net_mem = rc;
    if ((rc = sceSslInit(TESSEL_SSL_POOLSIZE)) < 0) { http_cleanup(); return rc; }
    g_ssl_ctx = rc;
    if ((rc = sceHttpInit(g_net_mem, g_ssl_ctx, TESSEL_HTTP_POOLSIZE)) < 0) { http_cleanup(); return rc; }
    g_http_ctx = rc;

    g_ready = true;
    return 0;
}

void http_shutdown(void) {
    std::lock_guard<std::recursive_mutex> lock(g_http_mutex);
    http_cleanup();
}

static int http_get_impl(const char *url, const char *out_path, int *status,
                         size_t *bytes, int *err, bool modrinth_scope,
                         HttpRateLimit *rate_limit,
                         unsigned long long *retry_after,
                         unsigned out_mode) {
    std::lock_guard<std::recursive_mutex> lock(g_http_mutex);
    unsigned file_mode = out_mode ? (out_mode & 0777u) : 0644u;
    if (status) *status = 0;
    if (bytes) *bytes = 0;
    if (err) *err = 0;

    if (!url || !(modrinth_scope ? http_url_modrinth_download_allowed(url)
                                 : http_url_download_allowed(url))) {
        if (err) *err = HTTP_ERR_POLICY;
        if (out_path) unlink(out_path);
        return -1;
    }

    if (!g_ready) {
        int irc = http_init();
        if (irc != 0) { if (err) *err = irc; return -1; }
    }

    int tpl = -1, conn = -1, req = -1, rc;
    int result = -1;
    int32_t code = 0;
    int local_err = 0;
    size_t total = 0;
    FILE *out = NULL;
    bool rented_ka = false;
    static uint8_t buf[64 * 1024];

    char host[128];
    int port = 0;
    if (!http_url_parse(url, host, sizeof(host), &port)) {
        if (err) *err = HTTP_ERR_POLICY;
        return -1;
    }
    if (strcmp(host, g_ka_host) != 0) ka_drop();

    size_t existing_size = existing_file_size(out_path);
    if (existing_size > (size_t)TESSEL_HTTP_MAX_DOWNLOAD_BYTES) existing_size = 0;
    bool use_range = existing_size > 0;
    bool retried_fresh = false;

    for (;;) {
        bool ka = strcmp(host, g_ka_host) == 0 && g_ka_conn >= 0;
        rented_ka = ka;
        // No TLS callback is installed: certificate verification stays on the system default.
        if (ka) {
            tpl = g_ka_tpl;
            conn = g_ka_conn;
        } else {
            tpl = sceHttpCreateTemplate(g_http_ctx, http_user_agent(), ORBIS_HTTP_VERSION_1_1, 1);
            if (tpl < 0) { local_err = tpl; goto done; }
            rc = configure_template(tpl, NULL);
            if (rc < 0) {
                sceHttpDeleteTemplate(tpl);
                tpl = -1;
                local_err = rc;
                goto done;
            }

            conn = sceHttpCreateConnectionWithURL(tpl, url, true);
            if (conn < 0) {
                sceHttpDeleteTemplate(tpl);
                tpl = -1;
                local_err = conn;
                goto done;
            }
            g_ka_tpl = tpl;
            g_ka_conn = conn;
            snprintf(g_ka_host, sizeof(g_ka_host), "%s", host);
            rented_ka = true;
        }

        req = sceHttpCreateRequestWithURL(conn, ORBIS_METHOD_GET, url, 0);
        if (req < 0) { local_err = req; goto done; }

        if (sceHttpAddRequestHeader(req, "Accept-Encoding", "identity",
                                    HTTP_HEADER_OVERWRITE) < 0) {
            local_err = HTTP_ERR_IO;
            goto done;
        }
        if (use_range) {
            char range[64];
            int rn = snprintf(range, sizeof(range), "bytes=%llu-",
                              (unsigned long long)existing_size);
            if (rn <= 0 || (size_t)rn >= sizeof(range) ||
                sceHttpAddRequestHeader(req, "Range", range,
                                        HTTP_HEADER_OVERWRITE) < 0) {
                local_err = HTTP_ERR_IO;
                goto done;
            }
        }

        rc = sceHttpSendRequest(req, NULL, 0);
        if (rc < 0) { local_err = rc; goto done; }

        if ((rc = sceHttpGetStatusCode(req, &code)) < 0) {
            local_err = rc;
            goto done;
        }
        if (status) *status = code;
        if (rate_limit || retry_after)
            capture_modrinth_headers(req, rate_limit, retry_after);

        // A stale .part may be longer than the remote file: discard it and
        // retry once without Range.
        if (code == 416 && use_range && !retried_fresh) {
            retried_fresh = true;
            sceHttpDeleteRequest(req);
            req = -1;
            if (rented_ka) {
                ka_drop();
            } else {
                if (conn >= 0) sceHttpDeleteConnection(conn);
                if (tpl >= 0) sceHttpDeleteTemplate(tpl);
            }
            tpl = conn = -1;
            rented_ka = false;
            if (out_path) unlink(out_path);
            existing_size = 0;
            use_range = false;
            total = 0;
            code = 0;
            if (status) *status = 0;
            continue;
        }

        int32_t cl_type = 0;
        size_t content_length = 0;
        int32_t clrc = sceHttpGetResponseContentLength(req, &cl_type, &content_length);
        bool have_cl = clrc >= 0 && cl_type == ORBIS_HTTP_CONTENTLEN_EXIST;

        char cr_buf[160];
        bool have_cr = false;
        if (code == 206) {
            have_cr = response_header_get(req, "Content-Range", cr_buf, sizeof(cr_buf));
        }

        HttpTransferAction action = http_download_resume_decision(
            (unsigned long long)existing_size, (int)code,
            have_cr ? cr_buf : NULL, 0, have_cl,
            (unsigned long long)content_length);
        if (action == HTTP_TRANSFER_REJECT || action == HTTP_TRANSFER_RESTART) {
            if (code == 206 || code == 416)
                local_err = HTTP_ERR_RANGE;
            else
                local_err = 0; // surface non-2xx HTTP status to the caller
            goto done;
        }

        if (have_cl &&
            !http_size_within_limit((unsigned long long)content_length,
                                    TESSEL_HTTP_MAX_DOWNLOAD_BYTES)) {
            local_err = HTTP_ERR_LIMIT;
            goto done;
        }
        if (have_cl && action == HTTP_TRANSFER_APPEND &&
            existing_size >
                TESSEL_HTTP_MAX_DOWNLOAD_BYTES - (unsigned long long)content_length) {
            local_err = HTTP_ERR_LIMIT;
            goto done;
        }

        unsigned long long cr_total = 0;
        if (action == HTTP_TRANSFER_APPEND) {
            unsigned long long cr_start = 0, cr_end = 0;
            if (!http_content_range_parse(cr_buf, &cr_start, &cr_end,
                                          &cr_total)) {
                local_err = HTTP_ERR_RANGE;
                goto done;
            }
        }

        if (out_path) {
            bool append = action == HTTP_TRANSFER_APPEND;
            int flags = O_WRONLY | O_CREAT | (append ? O_APPEND : O_TRUNC);
#ifdef O_NOFOLLOW
            flags |= O_NOFOLLOW;
#endif
            int ofd = open(out_path, flags, (mode_t)file_mode);
            if (ofd < 0) { local_err = HTTP_ERR_IO; goto done; }
            if (fchmod(ofd, (mode_t)file_mode) != 0) {
                close(ofd);
                local_err = HTTP_ERR_IO;
                goto done;
            }
            out = fdopen(ofd, append ? "ab" : "wb");
            if (!out) { close(ofd); local_err = HTTP_ERR_IO; goto done; }
            total = append ? existing_size : 0;
        } else {
            total = 0;
        }
        unsigned long long base =
            action == HTTP_TRANSFER_APPEND ? (unsigned long long)existing_size : 0;

        for (;;) {
            int n = sceHttpReadData(req, buf, sizeof(buf));
            if (n < 0) { local_err = n; break; }
            if (n == 0) break;
            size_t un = (size_t)n;
            if ((unsigned long long)un > TESSEL_HTTP_MAX_DOWNLOAD_BYTES ||
                (unsigned long long)total >
                    TESSEL_HTTP_MAX_DOWNLOAD_BYTES - (unsigned long long)un) {
                local_err = HTTP_ERR_LIMIT;
                break;
            }
            if (out && fwrite(buf, 1, un, out) != un) {
                local_err = HTTP_ERR_IO;
                break;
            }
            total += un;
        }

        if (local_err == 0) {
            if (have_cl && (unsigned long long)total !=
                               base + (unsigned long long)content_length) {
                local_err = HTTP_ERR_SIZE; // truncated body; keep .part
            } else if (action == HTTP_TRANSFER_APPEND &&
                       (unsigned long long)total != cr_total) {
                local_err = HTTP_ERR_SIZE;
            }
        }
        break;
    }

done:
    if (out) {
        if (fclose(out) != 0 && local_err == 0) local_err = HTTP_ERR_IO;
        out = NULL;
    }
    if (bytes) *bytes = total;
    if (local_err == 0 && code >= 200 && code < 300) result = 0;
    if (err) *err = local_err;
    if (out_path && result != 0 &&
        !http_failure_keeps_part((int)code, local_err)) {
        unlink(out_path);
    }
    if (req >= 0) sceHttpDeleteRequest(req);
    if (rented_ka) {
        // A failed request may have left the socket dirty; reconnect next time.
        if (result != 0) ka_drop();
    } else {
        if (conn >= 0) sceHttpDeleteConnection(conn);
        if (tpl >= 0) sceHttpDeleteTemplate(tpl);
    }
    return result;
}

int http_get_mode(const char *url, const char *out_path, unsigned out_mode,
                  int *status, size_t *bytes, int *err) {
    return http_get_impl(url, out_path, status, bytes, err, false, NULL, NULL,
                         out_mode);
}

int http_get(const char *url, const char *out_path, int *status, size_t *bytes,
             int *err) {
    return http_get_impl(url, out_path, status, bytes, err, false, NULL, NULL,
                         0644);
}

int http_modrinth_get(const char *url, const char *out_path, int *status,
                      size_t *bytes, int *err, HttpRateLimit *rate_limit,
                      unsigned long long *retry_after) {
    if (rate_limit) http_rate_limit_reset(rate_limit);
    if (retry_after) *retry_after = 0;
    if (!url || !http_url_modrinth_download_allowed(url)) {
        if (status) *status = 0;
        if (bytes) *bytes = 0;
        if (err) *err = HTTP_ERR_POLICY;
        if (out_path) unlink(out_path);
        return -1;
    }
    return http_get_impl(url, out_path, status, bytes, err, true, rate_limit,
                         retry_after, 0666);
}

static int http_request_impl(bool post, const char *url, const char *body,
                             const char *const *headers, int nheaders,
                             char **out_body, size_t *out_bytes, int *status,
                             int *err, const HttpTimeouts *timeouts,
                             bool modrinth_scope,
                             HttpRateLimit *rate_limit,
                             unsigned long long *retry_after) {
    std::lock_guard<std::recursive_mutex> lock(g_http_mutex);
    if (out_body) *out_body = NULL;
    if (out_bytes) *out_bytes = 0;
    if (status) *status = 0;
    int local_err = 0;
    if (modrinth_scope &&
        (!url || !http_url_modrinth_api_allowed(url))) {
        if (err) *err = HTTP_ERR_POLICY;
        return -1;
    }

    if (!g_ready) {
        int irc = http_init();
        if (irc != 0) { if (err) *err = irc; return -1; }
    }

    int tpl = -1, conn = -1, req = -1, rc;
    int result = -1;
    int32_t code = 0;
    char *acc = NULL;
    size_t len = 0, cap = 0;
    size_t blen = (post && body) ? strlen(body) : 0;
    static uint8_t rbuf[16 * 1024];

    tpl = sceHttpCreateTemplate(g_http_ctx, http_user_agent(), ORBIS_HTTP_VERSION_1_1, 1);
    if (tpl < 0) { logf("http template failed 0x%08x", (unsigned)tpl); local_err = tpl; goto done; }
    rc = configure_template(tpl, timeouts);
    if (rc < 0) {
        logf("http template config failed 0x%08x", (unsigned)rc);
        local_err = rc;
        goto done;
    }

    conn = sceHttpCreateConnectionWithURL(tpl, url, true);
    if (conn < 0) { logf("http connection failed 0x%08x", (unsigned)conn); local_err = conn; goto done; }

    req = sceHttpCreateRequestWithURL(conn, post ? ORBIS_METHOD_POST : ORBIS_METHOD_GET,
                                      url, (uint64_t)blen);
    if (req < 0) { logf("http request failed 0x%08x", (unsigned)req); local_err = req; goto done; }

    for (int i = 0; i < nheaders; i++) {
        if (!headers || !headers[i]) { local_err = -1; goto done; }
        if (!header_value_valid(headers[i])) { local_err = -1; goto done; }
        const char *colon = strchr(headers[i], ':');
        if (!colon) continue;
        size_t nlen = (size_t)(colon - headers[i]);
        if (nlen == 0 || nlen >= 64) continue;
        if (!header_name_valid(headers[i], nlen)) { local_err = -1; goto done; }
        char name[64];
        memcpy(name, headers[i], nlen);
        name[nlen] = '\0';
        const char *val = colon + 1;
        while (*val == ' ') val++;
        if (!header_value_valid(val)) { local_err = -1; goto done; }
        rc = sceHttpAddRequestHeader(req, name, val, HTTP_HEADER_OVERWRITE);
        if (rc < 0) { local_err = rc; goto done; }
    }

    rc = sceHttpSendRequest(req, post ? body : NULL, blen);
    if (rc < 0) { logf("http send failed 0x%08x", (unsigned)rc); local_err = rc; goto done; }

    if ((rc = sceHttpGetStatusCode(req, &code)) < 0) { logf("http status failed 0x%08x", (unsigned)rc); local_err = rc; goto done; }
    if (status) *status = code;
    if (rate_limit || retry_after)
        capture_modrinth_headers(req, rate_limit, retry_after);

    // Auto-redirect is disabled; never consume a redirect body.
    if (code >= 300 && code < 400) goto done;

    for (;;) {
        int n = sceHttpReadData(req, rbuf, sizeof(rbuf));
        if (n < 0) { local_err = n; break; }
        if (n == 0) break;
        if ((size_t)n > MAX_RESPONSE - len) { local_err = -3; break; }
        size_t need = len + (size_t)n + 1;
        if (need > cap) {
            size_t ncap = cap ? cap * 2 : 4096;
            while (ncap < need) ncap *= 2;
            if (ncap > MAX_RESPONSE + 1) ncap = MAX_RESPONSE + 1;
            char *nacc = (char *)realloc(acc, ncap);
            if (!nacc) { local_err = -2; break; }
            acc = nacc;
            cap = ncap;
        }
        memcpy(acc + len, rbuf, (size_t)n);
        len += (size_t)n;
    }
    if (acc) acc[len] = '\0';
    else {
        acc = (char *)malloc(1);
        if (acc) acc[0] = '\0';
    }
    if (out_body) *out_body = acc; else free(acc);
    acc = NULL;
    if (out_bytes) *out_bytes = len;

    if (err) *err = local_err;
    if (local_err == 0 && code >= 200 && code < 300) result = 0;

done:
    if (err) *err = local_err;
    free(acc);
    if (req >= 0) sceHttpDeleteRequest(req);
    if (conn >= 0) sceHttpDeleteConnection(conn);
    if (tpl >= 0) sceHttpDeleteTemplate(tpl);
    return result;
}

int http_request(bool post, const char *url, const char *body,
                 const char *const *headers, int nheaders,
                 char **out_body, size_t *out_bytes, int *status, int *err) {
    return http_request_impl(post, url, body, headers, nheaders, out_body,
                             out_bytes, status, err, NULL, false, NULL, NULL);
}

int http_services_probe_get(const char *url, int timeout_ms, char **out_body,
                            size_t *out_bytes, int *status, int *err) {
    if (out_body) *out_body = NULL;
    if (out_bytes) *out_bytes = 0;
    if (status) *status = 0;
    if (err) *err = 0;
    if (!http_url_services_probe_allowed(url)) {
        if (err) *err = HTTP_ERR_POLICY;
        return -1;
    }
    if (timeout_ms <= 0) timeout_ms = 5000;
    if (timeout_ms < 1000) timeout_ms = 1000;
    if (timeout_ms > 10000) timeout_ms = 10000;
    HttpTimeouts to;
    to.resolve_us = to.connect_us = to.send_us = to.recv_us =
        (uint32_t)timeout_ms * 1000u;
    return http_request_impl(false, url, NULL, NULL, 0, out_body, out_bytes,
                             status, err, &to, false, NULL, NULL);
}

int http_modrinth_request(const char *url, char **out_body, size_t *out_bytes,
                          int *status, int *err, HttpRateLimit *rate_limit,
                          unsigned long long *retry_after) {
    if (rate_limit) http_rate_limit_reset(rate_limit);
    if (retry_after) *retry_after = 0;
    if (!url || !http_url_modrinth_api_allowed(url)) {
        if (out_body) *out_body = NULL;
        if (out_bytes) *out_bytes = 0;
        if (status) *status = 0;
        if (err) *err = HTTP_ERR_POLICY;
        return -1;
    }
    return http_request_impl(false, url, NULL, NULL, 0, out_body, out_bytes,
                             status, err, NULL, true, rate_limit, retry_after);
}
