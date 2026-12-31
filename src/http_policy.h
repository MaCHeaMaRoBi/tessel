#pragma once

#include <cstddef>

// Pure, host-testable HTTP download policy helpers.

// Hard cap for a single downloaded file (client.jar, library, asset, etc.).
#define TESSEL_HTTP_MAX_DOWNLOAD_BYTES (256ULL * 1024ULL * 1024ULL)

// Custom negative error codes returned through http_get()'s `err` out-param.
// Real libSceHttp errors are negative values returned by the library.
#define HTTP_ERR_IO (-2)
#define HTTP_ERR_POLICY (-4)
#define HTTP_ERR_SIZE (-5)
#define HTTP_ERR_LIMIT (-6)
#define HTTP_ERR_RANGE (-7)

// Parses an HTTPS URL into lowercase host and port (0 when omitted).
// Rejects userinfo, non-HTTPS schemes, bracketed IPv6, malformed ports,
// control/whitespace characters and invalid hostname characters.
bool http_url_parse(const char *url, char *host, size_t host_sz, int *port);

// Exact case-insensitive Mojang download host allowlist.
bool http_mojang_host_allowed(const char *host);

// Parses and validates a URL against the HTTPS Mojang host allowlist.
// Rejects IPv4/IPv6 literals, userinfo and non-default ports.
bool http_url_mojang_allowed(const char *url);

// Exact case-insensitive Fabric official server allowlist
// (meta.fabricmc.net for metadata/profiles, maven.fabricmc.net for libraries).
bool http_fabric_host_allowed(const char *host);
bool http_url_fabric_allowed(const char *url);

// Combined launcher download allowlist (Mojang + Fabric official servers).
bool http_download_host_allowed(const char *host);
bool http_url_download_allowed(const char *url);

// Separate Modrinth public API/CDN allowlist. Deliberately independent of the
// installer/download allowlist: Modrinth browsing/install may only use exact
// api.modrinth.com (API JSON, /v2/) and cdn.modrinth.com (verified files,
// /data/) over HTTPS port 443. No Mojang/Fabric/update policy is widened.
#define TESSEL_MODRINTH_API_HOST "api.modrinth.com"
#define TESSEL_MODRINTH_CDN_HOST "cdn.modrinth.com"
bool http_modrinth_api_host_allowed(const char *host);
bool http_modrinth_cdn_host_allowed(const char *host);
bool http_url_modrinth_api_allowed(const char *url);
bool http_url_modrinth_download_allowed(const char *url);

#ifndef TESSEL_VERSION
#error "TESSEL_VERSION must be defined by the build (Makefile -DTESSEL_VERSION=...)"
#endif

// Builds the descriptive User-Agent sent by HTTP requests:
// "MaCHeaMaRoBi/tessel/<version> (Tessel PS4 launcher)".
bool http_user_agent_build(const char *version, char *out, size_t out_sz);

// Parsed Modrinth rate-limit response headers.
struct HttpRateLimit {
    bool has_limit;
    bool has_remaining;
    bool has_reset;
    unsigned long long limit;
    unsigned long long remaining;
    unsigned long long reset_seconds;
};

void http_rate_limit_reset(HttpRateLimit *rl);
// Applies one response header (case-insensitive name, decimal value) to `rl`.
// Malformed/unknown headers are ignored; parsed values are bounded.
void http_rate_limit_header(HttpRateLimit *rl, const char *name,
                            const char *value);
// Parses Retry-After as non-negative integer seconds (HTTP-date forms are
// rejected so callers fall back to X-Ratelimit-Reset).
bool http_retry_after_parse(const char *value,
                            unsigned long long *out_seconds);

// Online-skins reachability probes: two exact official Mojang Services
// endpoints over HTTPS port 443 with no auth token. Deliberately separate from
// the download allowlist so probing never widens what downloads may fetch.
#define TESSEL_SERVICES_PUBLIC_KEYS_URL \
    "https://api.minecraftservices.com/publickeys"
#define TESSEL_SERVICES_DISCOVERY_URL \
    "https://discovery.minecraftservices.com/minecraft/client"
bool http_url_services_probe_allowed(const char *url);

// Update-checker allowlist. Deliberately separate from the download allowlist
// so GitHub API access never widens what the installer/downloader may fetch.
// Exact case-insensitive host api.github.com on HTTPS port 443, and the exact
// latest-release API path for the configured repository (owner/repo compare
// case-insensitively, matching GitHub URL semantics).
#define TESSEL_UPDATE_REPO_OWNER "MaCHeaMaRoBi"
#define TESSEL_UPDATE_REPO_NAME "tessel"
#define TESSEL_UPDATE_API_URL \
    "https://api.github.com/repos/MaCHeaMaRoBi/tessel/releases/latest"
bool http_update_host_allowed(const char *host);
bool http_url_update_allowed(const char *url);

// True when `url` is a GitHub release page URL for the exact configured
// owner/repo: https://github.com/<owner>/<repo>/releases/tag/<tag>.
// Host and owner/repo are case-insensitive; ports other than 443, userinfo,
// query/fragment, path traversal and non-GitHub hosts are rejected.
bool http_url_github_release_allowed(const char *url, const char *owner,
                                     const char *repo);

// Parses `bytes <start>-<end>/<total>`. Wildcard (`/*`) totals are rejected
// because resumable downloads must know the complete file size.
bool http_content_range_parse(const char *value, unsigned long long *start,
                              unsigned long long *end,
                              unsigned long long *total);

enum HttpTransferAction {
    HTTP_TRANSFER_REJECT = 0,
    HTTP_TRANSFER_FRESH,   // 200: truncate/create and write from offset 0
    HTTP_TRANSFER_APPEND,  // validated 206: append at existing_size
    HTTP_TRANSFER_RESTART, // 416: discard temp and retry without Range
};

// Decides how to handle a download response given the current .part size.
// `expected_total` is 0 when the caller does not know the expected size.
HttpTransferAction http_download_resume_decision(
    unsigned long long existing_size, int status, const char *content_range,
    unsigned long long expected_total, bool have_content_length,
    unsigned long long content_length);

// True when a single file size is within the hard download cap.
bool http_size_within_limit(unsigned long long bytes, unsigned long long limit);

// True when the caller-declared expected size is usable (non-zero, <= limit).
bool http_download_expected_size_ok(unsigned long long expected,
                                    unsigned long long limit);

// True when the completed file matches the expected size and hard cap.
bool http_download_complete_size_ok(unsigned long long actual,
                                    unsigned long long expected,
                                    unsigned long long limit);

// True when a failed download's .part file should be kept for a later resume.
bool http_failure_keeps_part(int status, int err);

// Builds `<final_path>.part`; false on buffer overflow or invalid input.
bool http_part_path(const char *final_path, char *out, size_t out_sz);

// True when a directory entry is an orphaned atomic temp file that can be
// swept safely on download/install start (legacy .tmp or unique
// .tmp.<pid>.<seq> name). Resumable .part files are deliberately kept.
// PS4 struct stat mtime is not reliable under the OpenOrbis header ABI, so
// sweep decisions must not depend on timestamps.
bool http_temp_name_is_sweepable(const char *name);
