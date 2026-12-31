#pragma once

#include <cstddef>

struct HttpRateLimit;

// Thin wrapper over the system HTTP/SSL modules (libSceHttp).
int http_init(void);
void http_shutdown(void);

// GET `url`. The body is written to `out_path` when non-NULL.
// `out_mode` is the exact permission mode used for an output file (the 3-arg
// wrapper http_get uses 0644 for launcher install assets).
// Returns 0 on a 2xx response with a clean read, -1 otherwise.
// `status` gets the HTTP status (0 if none), `bytes` the body length,
// `err` the first negative Sce return code (0 if none).
int http_get_mode(const char *url, const char *out_path, unsigned out_mode,
                  int *status, size_t *bytes, int *err);
int http_get(const char *url, const char *out_path, int *status, size_t *bytes, int *err);

// GET or POST `url`, buffering the response body (also on non-2xx, since OAuth
// errors arrive as 400 + JSON). `headers` are "Name: value" strings.
// On 2xx: returns 0 and stores a malloc'd NUL-terminated body in *out_body
// (caller frees). On any HTTP response, *status is set to the HTTP code.
int http_request(bool post, const char *url, const char *body,
                 const char *const *headers, int nheaders,
                 char **out_body, size_t *out_bytes, int *status, int *err);

// Short unauthenticated HTTPS GET for the exact Mojang Services reachability
// probe URLs (http_url_services_probe_allowed). Uses at most timeout_ms
// (clamped to 1..10 s) per operation, sends no auth headers, buffers a small
// response and returns 0 only on a clean 2xx read.
int http_services_probe_get(const char *url, int timeout_ms, char **out_body,
                            size_t *out_bytes, int *status, int *err);

// Modrinth-scoped GET helpers. They enforce the separate Modrinth API/CDN
// allowlist internally (never the Mojang/Fabric download allowlist), send the
// descriptive Tessel User-Agent, keep automatic redirects disabled, and copy
// rate-limit/Retry-After response headers when requested.
int http_modrinth_request(const char *url, char **out_body, size_t *out_bytes,
                          int *status, int *err, HttpRateLimit *rate_limit,
                          unsigned long long *retry_after);
int http_modrinth_get(const char *url, const char *out_path, int *status,
                      size_t *bytes, int *err, HttpRateLimit *rate_limit,
                      unsigned long long *retry_after);
