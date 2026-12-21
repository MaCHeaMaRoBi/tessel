#include "http.h"
#include "log.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <orbis/Http.h>
#include <orbis/Ssl.h>
#include <orbis/Net.h>
#include <orbis/Sysmodule.h>

#define NET_POOLSIZE (4 * 1024)
// Sony's SSL pool needs at least 256 KiB per connection plus ~4 KiB/cert.
#define TESSEL_SSL_POOLSIZE (1024 * 1024U)
#define TESSEL_HTTP_POOLSIZE (512 * 1024U)
#define USER_AGENT "tessel/0.1"
// libSceHttp header modes (not named in the OpenOrbis headers).
#define HTTP_HEADER_OVERWRITE 0
#define HTTP_HEADER_ADD 1

static const size_t MAX_RESPONSE = 4 * 1024 * 1024;

static int g_net_mem = -1;
static int g_ssl_ctx = -1;
static int g_http_ctx = -1;
static bool g_net_inited = false;
static bool g_ready = false;
// Keep-alive cache for sequential file downloads from the same host.
static int g_ka_tpl = -1, g_ka_conn = -1;
static char g_ka_host[128];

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

static bool url_host(const char *url, char *out, size_t sz) {
    const char *p = strstr(url, "://");
    if (!p) return false;
    p += 3;
    size_t n = 0;
    while (p[n] && p[n] != '/' && n + 1 < sz) { out[n] = p[n]; n++; }
    out[n] = '\0';
    return n > 0;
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

int http_init(void) {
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
    http_cleanup();
}

int http_get(const char *url, const char *out_path, int *status, size_t *bytes, int *err) {
    *status = 0;
    *bytes = 0;
    *err = 0;

    if (!g_ready) {
        int irc = http_init();
        if (irc != 0) { *err = irc; return -1; }
    }

    int tpl = -1, conn = -1, req = -1, rc;
    int result = -1;
    int32_t code = 0;
    size_t total = 0;
    FILE *out = NULL;
    bool out_created = false;
    static uint8_t buf[64 * 1024];

    char host[128];
    bool ka = url_host(url, host, sizeof(host));
    if (ka && strcmp(host, g_ka_host) != 0) ka_drop();
    bool using_ka = ka && g_ka_conn >= 0;

    // No TLS callback is installed: certificate verification stays on the system default.
    if (using_ka) {
        tpl = g_ka_tpl;
        conn = g_ka_conn;
    } else {
        tpl = sceHttpCreateTemplate(g_http_ctx, USER_AGENT, ORBIS_HTTP_VERSION_1_1, 1);
        if (tpl < 0) { *err = tpl; goto done; }

        conn = sceHttpCreateConnectionWithURL(tpl, url, true);
        if (conn < 0) { *err = conn; goto done; }
        if (ka) {
            g_ka_tpl = tpl;
            g_ka_conn = conn;
            snprintf(g_ka_host, sizeof(g_ka_host), "%s", host);
            using_ka = true;
        }
    }

    req = sceHttpCreateRequestWithURL(conn, ORBIS_METHOD_GET, url, 0);
    if (req < 0) { *err = req; goto done; }

    rc = sceHttpSendRequest(req, NULL, 0);
    if (rc < 0) { *err = rc; goto done; }

    if ((rc = sceHttpGetStatusCode(req, &code)) < 0) { *err = rc; goto done; }
    *status = code;

    if (out_path) {
        out = fopen(out_path, "wb");
        if (!out) { *err = -1; goto done; }
        out_created = true;
    }

    for (;;) {
        int n = sceHttpReadData(req, buf, sizeof(buf));
        if (n < 0) { *err = n; break; }
        if (n == 0) break;
        if (out && fwrite(buf, 1, (size_t)n, out) != (size_t)n) { *err = -2; break; }
        total += (size_t)n;
    }

done:
    if (out) {
        if (fclose(out) != 0 && *err == 0) *err = -2;
        out = NULL;
    }
    *bytes = total;
    if (*err == 0 && code >= 200 && code < 300) result = 0;
    if (out_created && result != 0 && out_path) unlink(out_path);
    if (req >= 0) sceHttpDeleteRequest(req);
    if (using_ka) {
        // A failed request may have left the socket dirty; reconnect next time.
        if (result != 0) ka_drop();
    } else {
        if (conn >= 0) sceHttpDeleteConnection(conn);
        if (tpl >= 0) sceHttpDeleteTemplate(tpl);
    }
    return result;
}

int http_request(bool post, const char *url, const char *body,
                 const char *const *headers, int nheaders,
                 char **out_body, size_t *out_bytes, int *status, int *err) {
    if (out_body) *out_body = NULL;
    if (out_bytes) *out_bytes = 0;
    if (status) *status = 0;
    int local_err = 0;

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

    tpl = sceHttpCreateTemplate(g_http_ctx, USER_AGENT, ORBIS_HTTP_VERSION_1_1, 1);
    if (tpl < 0) { logf("http template failed 0x%08x", (unsigned)tpl); local_err = tpl; goto done; }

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
