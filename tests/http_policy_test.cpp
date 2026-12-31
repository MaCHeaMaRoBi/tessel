#include "http_policy.h"

#include <cassert>
#include <cstdio>
#include <cstring>

static void test_urls(void) {
    char host[128];
    int port = -1;

    assert(http_url_parse("https://piston-meta.mojang.com/mc/game/v.json", host,
                          sizeof(host), &port));
    assert(strcmp(host, "piston-meta.mojang.com") == 0);
    assert(port == 443);
    assert(http_url_mojang_allowed(
        "https://piston-meta.mojang.com/mc/game/version_manifest_v2.json"));
    assert(http_url_mojang_allowed("HTTPS://PISTON-META.MOJANG.COM/x"));
    assert(http_url_mojang_allowed(
        "https://piston-data.mojang.com/v1/objects/abc/client.jar"));
    assert(http_url_mojang_allowed("https://launchermeta.mojang.com/x"));
    assert(http_url_mojang_allowed("https://launcher.mojang.com/x"));
    assert(http_url_mojang_allowed(
        "https://libraries.minecraft.net/com/example/a.jar"));
    assert(http_url_mojang_allowed(
        "https://resources.download.minecraft.net/aa/aabb"));
    assert(http_url_mojang_allowed("https://piston-meta.mojang.com:443/x"));
    assert(http_url_parse("https://piston-meta.mojang.com:8443/x", host,
                          sizeof(host), &port));
    assert(port == 8443);
    assert(!http_url_mojang_allowed("https://piston-meta.mojang.com:8443/x"));

    assert(!http_url_mojang_allowed("http://piston-meta.mojang.com/x"));
    assert(!http_url_mojang_allowed(""));
    assert(!http_url_mojang_allowed("https://"));
    assert(!http_url_mojang_allowed("https:///x"));
    assert(!http_url_mojang_allowed(
        "https://user@piston-meta.mojang.com/x"));
    assert(!http_url_mojang_allowed(
        "https://piston-meta.mojang.com@evil.example/x"));
    assert(!http_url_mojang_allowed(
        "https://piston-meta.mojang.com.evil.example/x"));
    assert(!http_url_mojang_allowed(
        "https://evil-piston-meta.mojang.com/x"));
    assert(!http_url_mojang_allowed(
        "https://piston-meta.mojang.com./x"));
    assert(!http_url_mojang_allowed(
        "https://.piston-meta.mojang.com/x"));
    assert(!http_url_mojang_allowed(
        "https://piston-meta..mojang.com/x"));
    assert(!http_url_mojang_allowed(
        "https://piston_meta.mojang.com/x"));
    assert(!http_url_mojang_allowed("https://piston-meta.mojang.com%2e.evil/x"));
    assert(!http_url_mojang_allowed("https://127.0.0.1/x"));
    assert(!http_url_mojang_allowed("https://1.2.3.4/x"));
    assert(!http_url_mojang_allowed("https://[::1]/x"));
    assert(!http_url_mojang_allowed("https://piston-meta.mojang.com:0/x"));
    assert(!http_url_mojang_allowed("https://piston-meta.mojang.com:/x"));
    assert(!http_url_mojang_allowed("https://piston-meta.mojang.com:65536/x"));
    assert(!http_url_mojang_allowed("https://piston-meta.mojang.com:99999/x"));
    assert(!http_url_mojang_allowed("https://piston-meta.mojang.com/a b"));
    assert(!http_url_mojang_allowed("https://piston-meta.mojang.com\\@evil/x"));
    assert(http_url_mojang_allowed("https://piston-meta.mojang.com"));
    assert(http_url_mojang_allowed("https://piston-meta.mojang.com?x=1"));
    assert(!http_url_parse("https://piston-meta.mojang.com/x", host, 8, &port));
    assert(!http_mojang_host_allowed("evil.com"));
    assert(!http_mojang_host_allowed(NULL));

    // Fabric official servers: exact HTTPS allowlist, same strict parser.
    assert(http_fabric_host_allowed("meta.fabricmc.net"));
    assert(http_fabric_host_allowed("MAVEN.FABRICMC.NET"));
    assert(http_url_fabric_allowed(
        "https://meta.fabricmc.net/v2/versions/loader/26.4.1"));
    assert(http_url_fabric_allowed(
        "https://maven.fabricmc.net/net/fabricmc/fabric-loader/0.20.1/fabric-loader-0.20.1.jar"));
    assert(http_url_fabric_allowed("https://meta.fabricmc.net:443/x"));
    assert(http_url_download_allowed(
        "https://meta.fabricmc.net/v2/versions/loader/26.4.1"));
    assert(http_url_download_allowed(
        "https://libraries.minecraft.net/a/b.jar"));
    assert(!http_url_mojang_allowed("https://meta.fabricmc.net/x"));
    assert(!http_url_fabric_allowed(
        "https://piston-meta.mojang.com/mc/game/version_manifest_v2.json"));

    const char *bad_fabric[] = {
        "http://meta.fabricmc.net/x",
        "https://meta.fabricmc.net:8443/x",
        "https://user@meta.fabricmc.net/x",
        "https://meta.fabricmc.net@evil.example/x",
        "https://meta.fabricmc.net.evil.example/x",
        "https://evil-meta.fabricmc.net/x",
        "https://meta.fabricmc.net./x",
        "https://.meta.fabricmc.net/x",
        "https://meta..fabricmc.net/x",
        "https://fabricmc.net/x",
        "https://maven.fabricmc.net.evil/x",
        "https://maven_fabricmc.net/x",
        "https://cdn.modrinth.com/data/x.jar",
        "https://127.0.0.1/x",
        "https://[::1]/x",
        "https://meta.fabricmc.net:0/x",
        "https://meta.fabricmc.net:/x",
        "https://meta.fabricmc.net/a b",
        "https://meta.fabricmc.net\\@evil/x",
        "",
        "https://",
    };
    for (size_t i = 0; i < sizeof(bad_fabric) / sizeof(bad_fabric[0]); i++) {
        assert(!http_url_fabric_allowed(bad_fabric[i]));
        assert(!http_url_download_allowed(bad_fabric[i]));
    }
    assert(!http_fabric_host_allowed("mojang.com"));
    assert(!http_fabric_host_allowed(NULL));
    assert(http_download_host_allowed("meta.fabricmc.net"));
    assert(http_download_host_allowed("maven.fabricmc.net"));
    assert(http_download_host_allowed("piston-meta.mojang.com"));
    assert(!http_download_host_allowed("cdn.modrinth.com"));
    assert(!http_download_host_allowed(NULL));
}

static void test_update_allowlist(void) {
    assert(http_update_host_allowed("api.github.com"));
    assert(http_update_host_allowed("API.GITHUB.COM"));
    assert(!http_update_host_allowed("github.com"));
    assert(!http_update_host_allowed("api.github.com.evil.example"));
    assert(!http_update_host_allowed("evil-api.github.com"));
    assert(!http_update_host_allowed("api.github.com."));
    assert(!http_update_host_allowed(NULL));

    assert(http_url_update_allowed(TESSEL_UPDATE_API_URL));
    assert(http_url_update_allowed(
        "HTTPS://API.GITHUB.COM/repos/MaCHeaMaRoBi/tessel/releases/latest"));
    // Owner/repo casing is accepted (GitHub paths are case-insensitive).
    assert(http_url_update_allowed(
        "https://api.github.com/repos/macheamarobi/TESSEL/releases/latest"));
    assert(http_url_update_allowed(
        "https://api.github.com/repos/MACHeaMaRoBi/tessel/releases/latest"));
    assert(http_url_update_allowed(
        "https://api.github.com:443/repos/MaCHeaMaRoBi/tessel/releases/latest"));

    const char *bad_update[] = {
        "http://api.github.com/repos/MaCHeaMaRoBi/tessel/releases/latest",
        "https://api.github.com:8443/repos/MaCHeaMaRoBi/tessel/releases/latest",
        "https://user@api.github.com/repos/MaCHeaMaRoBi/tessel/releases/latest",
        "https://api.github.com@evil.example/repos/MaCHeaMaRoBi/tessel/releases/latest",
        "https://api.github.com.evil.example/repos/MaCHeaMaRoBi/tessel/releases/latest",
        "https://api.github.com./repos/MaCHeaMaRoBi/tessel/releases/latest",
        "https://api.github.com/repos/other/tessel/releases/latest",
        "https://api.github.com/repos/MCHeaMaRoBi/tessel/releases/latest",
        "https://api.github.com/repos/MaCHeaMaRoBi/other/releases/latest",
        "https://api.github.com/repos/MaCHeaMaRoBi/tessel/releases/tag/v1.12",
        "https://api.github.com/repos/MaCHeaMaRoBi/tessel/releases/latest/",
        "https://api.github.com/repos/MaCHeaMaRoBi/tessel/releases/latest?x=1",
        "https://api.github.com/repos/MaCHeaMaRoBi/tessel/releases/latest#x",
        "https://api.github.com/repos/MaCHeaMaRoBi/../tessel/releases/latest",
        "https://127.0.0.1/repos/MaCHeaMaRoBi/tessel/releases/latest",
        "https://[::1]/repos/MaCHeaMaRoBi/tessel/releases/latest",
        "https://api.github.com",
        "",
        NULL,
    };
    for (size_t i = 0; i < sizeof(bad_update) / sizeof(bad_update[0]); i++) {
        assert(!http_url_update_allowed(bad_update[i]));
    }
    // Update API host is not part of the download allowlist.
    assert(!http_download_host_allowed("api.github.com"));
    assert(!http_url_download_allowed(TESSEL_UPDATE_API_URL));
    assert(!http_url_mojang_allowed(TESSEL_UPDATE_API_URL));
    assert(!http_url_fabric_allowed(TESSEL_UPDATE_API_URL));

    assert(http_url_github_release_allowed(
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.12",
        "MaCHeaMaRoBi", "tessel"));
    assert(http_url_github_release_allowed(
        "HTTPS://GITHUB.COM/macheamarobi/TESSEL/releases/tag/v1.12.1",
        "MaCHeaMaRoBi", "tessel"));
    assert(http_url_github_release_allowed(
        "https://github.com:443/MaCHeaMaRoBi/tessel/releases/tag/v1.12",
        "MaCHeaMaRoBi", "tessel"));

    const char *bad_release[] = {
        "http://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.12",
        "https://github.com:8443/MaCHeaMaRoBi/tessel/releases/tag/v1.12",
        "https://user@github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.12",
        "https://github.com@evil.example/MaCHeaMaRoBi/tessel/releases/tag/v1.12",
        "https://github.com.evil.example/MaCHeaMaRoBi/tessel/releases/tag/v1.12",
        "https://evil-github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.12",
        "https://github.com/other/tessel/releases/tag/v1.12",
        "https://github.com/MaCHeaMaRoBi/other/releases/tag/v1.12",
        "https://github.com/MaCHeaMaRoBi/tessel/releases",
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/",
        "https://github.com/MaCHeaMaRoBi/tessel/releases/latest",
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.12?x=1",
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.12#x",
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/../x",
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/..",
        "https://raw.githubusercontent.com/MaCHeaMaRoBi/tessel/releases/tag/v1.12",
        "https://127.0.0.1/MaCHeaMaRoBi/tessel/releases/tag/v1.12",
        "",
        NULL,
    };
    for (size_t i = 0; i < sizeof(bad_release) / sizeof(bad_release[0]); i++) {
        assert(!http_url_github_release_allowed(bad_release[i],
                                                "MaCHeaMaRoBi", "tessel"));
    }
    assert(!http_url_github_release_allowed(
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.12", NULL,
        "tessel"));
    assert(!http_url_github_release_allowed(
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.12",
        "MaCHeaMaRoBi", ""));
    assert(!http_url_github_release_allowed(
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.12",
        "MaCHeaMaRoBi/x", "tessel"));
    assert(!http_url_github_release_allowed(
        "https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.12", ".bad",
        "tessel"));
}

static void test_services_probe_allowlist(void) {
    assert(http_url_services_probe_allowed(TESSEL_SERVICES_PUBLIC_KEYS_URL));
    assert(http_url_services_probe_allowed(TESSEL_SERVICES_DISCOVERY_URL));
    assert(http_url_services_probe_allowed(
        "HTTPS://API.MINECRAFTSERVICES.COM/publickeys"));
    assert(http_url_services_probe_allowed(
        "https://discovery.minecraftservices.com:443/minecraft/client"));
    // Probe hosts must never widen the download/update allowlists.
    assert(!http_url_download_allowed(TESSEL_SERVICES_PUBLIC_KEYS_URL));
    assert(!http_url_download_allowed(TESSEL_SERVICES_DISCOVERY_URL));
    assert(!http_url_mojang_allowed(TESSEL_SERVICES_PUBLIC_KEYS_URL));
    assert(!http_url_update_allowed(TESSEL_SERVICES_PUBLIC_KEYS_URL));
    const char *bad_probe[] = {
        "http://api.minecraftservices.com/publickeys",
        "https://api.minecraftservices.com:8443/publickeys",
        "https://user@api.minecraftservices.com/publickeys",
        "https://api.minecraftservices.com@evil.example/publickeys",
        "https://api.minecraftservices.com.evil.example/publickeys",
        "https://api.minecraftservices.com/publickeys?x=1",
        "https://api.minecraftservices.com/publickeys#x",
        "https://api.minecraftservices.com/",
        "https://api.minecraftservices.com/player/attributes",
        "https://discovery.minecraftservices.com/minecraft/other",
        "https://discovery.microsoft.com/minecraft/client",
        "https://api.minecraftservices.com/minecraft/client",
        "https://discovery.minecraftservices.com/publickeys",
        "http://discovery.minecraftservices.com/minecraft/client",
        "https://127.0.0.1/publickeys",
        "",
        NULL,
    };
    for (size_t i = 0; i < sizeof(bad_probe) / sizeof(bad_probe[0]); i++) {
        assert(!http_url_services_probe_allowed(bad_probe[i]));
    }
}

static void test_modrinth_policy_and_headers(void) {
    // Separate Modrinth API/CDN allowlist only.
    assert(http_modrinth_api_host_allowed("api.modrinth.com"));
    assert(http_modrinth_api_host_allowed("API.MODRINTH.COM"));
    assert(http_modrinth_cdn_host_allowed("cdn.modrinth.com"));
    assert(!http_modrinth_api_host_allowed("cdn.modrinth.com"));
    assert(!http_modrinth_cdn_host_allowed("api.modrinth.com"));
    assert(!http_modrinth_api_host_allowed("api.modrinth.com.evil.example"));
    assert(!http_modrinth_api_host_allowed("evil-api.modrinth.com"));
    assert(!http_modrinth_api_host_allowed("api.modrinth.com."));
    assert(!http_modrinth_api_host_allowed("api.modrinth.com%2e.evil"));
    assert(!http_modrinth_api_host_allowed(NULL));

    assert(http_url_modrinth_api_allowed(
        "https://api.modrinth.com/v2/search?query=&facets=abc"));
    assert(http_url_modrinth_api_allowed(
        "https://api.modrinth.com/v2/project/AANobbMI/version?game_versions=%5B%2226.4.1%22%5D"));
    assert(http_url_modrinth_api_allowed(
        "HTTPS://API.MODRINTH.COM:443/v2/version/PBs6hru1"));
    assert(http_url_modrinth_download_allowed(
        "https://cdn.modrinth.com/data/AANobbMI/versions/Q5eO2uNw/sodium.jar"));
    // Existing download allowlist must stay narrow (not widened).
    assert(!http_url_download_allowed(
        "https://api.modrinth.com/v2/search?query=sodium"));
    assert(!http_url_download_allowed(
        "https://cdn.modrinth.com/data/AANobbMI/versions/Q5eO2uNw/sodium.jar"));
    assert(!http_download_host_allowed("api.modrinth.com"));
    assert(!http_download_host_allowed("cdn.modrinth.com"));
    assert(!http_url_modrinth_api_allowed(
        "https://cdn.modrinth.com/v2/search"));
    assert(!http_url_modrinth_download_allowed(
        "https://api.modrinth.com/data/x.jar"));

    const char *bad_modrinth[] = {
        "http://api.modrinth.com/v2/search",
        "https://api.modrinth.com:8443/v2/search",
        "https://user@api.modrinth.com/v2/search",
        "https://api.modrinth.com@evil.example/v2/search",
        "https://api.modrinth.com.evil.example/v2/search",
        "https://api.modrinth.com./v2/search",
        "https://api.modrinth.com/v1/search",
        "https://api.modrinth.com/",
        "https://api.modrinth.com/v2/../v1/search",
        "https://api.modrinth.com/v2/%2e%2e/secret",
        "https://api.modrinth.com/v2/%2e%2e",
        "https://127.0.0.1/v2/search",
        "https://[::1]/v2/search",
        "https://api.modrinth.com/v2/search?x=a b",
        "https://api.modrinth.com/v2/search\\@evil",
        "https://cdn.modrinth.com/other/file.jar",
        "https://cdn.modrinth.com/data/../secret",
        "https://modrinth.com/mod/sodium",
        "",
        NULL,
    };
    for (size_t i = 0; i < sizeof(bad_modrinth) / sizeof(bad_modrinth[0]); i++) {
        assert(!http_url_modrinth_api_allowed(bad_modrinth[i]));
        assert(!http_url_modrinth_download_allowed(bad_modrinth[i]));
    }

    // Descriptive User-Agent builder.
    char ua[160];
    assert(http_user_agent_build("1.14", ua, sizeof(ua)));
    assert(strstr(ua, "tessel/1.14") != NULL);
    assert(strstr(ua, "MaCHeaMaRoBi") != NULL);
    assert(!http_user_agent_build("", ua, sizeof(ua)));
    assert(!http_user_agent_build("1.14 bad", ua, sizeof(ua)));
    assert(!http_user_agent_build(NULL, ua, sizeof(ua)));
    assert(!http_user_agent_build("1.14", ua, 8));

    // Rate-limit and Retry-After header parsing.
    HttpRateLimit rl;
    http_rate_limit_reset(&rl);
    http_rate_limit_header(&rl, "X-Ratelimit-Limit", "300");
    http_rate_limit_header(&rl, "x-ratelimit-remaining", " 17 ");
    http_rate_limit_header(&rl, "X-Ratelimit-Reset", "42");
    assert(rl.has_limit && rl.limit == 300);
    assert(rl.has_remaining && rl.remaining == 17);
    assert(rl.has_reset && rl.reset_seconds == 42);
    http_rate_limit_header(&rl, "X-Ratelimit-Remaining", "bad");
    http_rate_limit_header(&rl, "X-Ratelimit-Remaining", "-5");
    http_rate_limit_header(&rl, "X-Ratelimit-Remaining", "99999999999999999999999");
    assert(rl.remaining == 17);
    http_rate_limit_header(&rl, "X-Ratelimit-Reset", "999999999999999");
    assert(rl.reset_seconds <= 60ULL * 24ULL * 60ULL * 60ULL);
    http_rate_limit_header(NULL, "X-Ratelimit-Limit", "1");
    http_rate_limit_header(&rl, NULL, "1");
    unsigned long long sec = 99;
    assert(http_retry_after_parse(" 12 ", &sec) && sec == 12);
    assert(http_retry_after_parse("0", &sec) && sec == 0);
    assert(!http_retry_after_parse("-1", &sec));
    assert(!http_retry_after_parse("Wed, 21 Oct 2015 07:28:00 GMT", &sec));
    assert(!http_retry_after_parse("999999999999999999999", &sec));
    assert(http_retry_after_parse("999999999", &sec) &&
           sec == 24ULL * 60ULL * 60ULL);
    assert(!http_retry_after_parse(NULL, &sec));
    assert(!http_retry_after_parse("5", NULL));
}

static void test_content_range(void) {
    unsigned long long s = 0, e = 0, t = 0;
    assert(http_content_range_parse("bytes 100-199/1000", &s, &e, &t));
    assert(s == 100 && e == 199 && t == 1000);
    assert(http_content_range_parse(" bytes\t0-0/1 ", &s, &e, &t));
    assert(s == 0 && e == 0 && t == 1);
    assert(!http_content_range_parse("bytes 100-99/1000", &s, &e, &t));
    assert(!http_content_range_parse("bytes 0-1000/1000", &s, &e, &t));
    assert(http_content_range_parse("bytes 0-9/10", &s, &e, &t));
    assert(!http_content_range_parse("bytes 0-9/*", &s, &e, &t));
    assert(!http_content_range_parse("items 0-9/10", &s, &e, &t));
    assert(!http_content_range_parse("bytes 0-/10", &s, &e, &t));
    assert(!http_content_range_parse("bytes 10-20/30x", &s, &e, &t));
    assert(!http_content_range_parse("bytes 0-9/0", &s, &e, &t));
    assert(!http_content_range_parse(
        "bytes 0-18446744073709551615/18446744073709551615", &s, &e, &t));
    assert(!http_content_range_parse(
        "bytes 0-1/999999999999999999999999999", &s, &e, &t));
    assert(!http_content_range_parse(NULL, &s, &e, &t));
}

static void test_resume_decisions(void) {
    assert(http_download_resume_decision(0, 200, NULL, 100, true, 100) ==
           HTTP_TRANSFER_FRESH);
    assert(http_download_resume_decision(50, 200, NULL, 100, true, 100) ==
           HTTP_TRANSFER_FRESH);
    assert(http_download_resume_decision(0, 200, NULL, 100, true, 99) ==
           HTTP_TRANSFER_REJECT);
    assert(http_download_resume_decision(50, 206, "bytes 50-99/100", 0, true,
                                         50) == HTTP_TRANSFER_APPEND);
    assert(http_download_resume_decision(50, 206, "bytes 50-99/100", 100, true,
                                         50) == HTTP_TRANSFER_APPEND);
    assert(http_download_resume_decision(0, 206, "bytes 0-99/100", 0, true,
                                         100) == HTTP_TRANSFER_REJECT);
    assert(http_download_resume_decision(50, 206, "bytes 40-99/100", 0, true,
                                         60) == HTTP_TRANSFER_REJECT);
    assert(http_download_resume_decision(50, 206, "bytes 50-99/100", 101, true,
                                         50) == HTTP_TRANSFER_REJECT);
    assert(http_download_resume_decision(50, 206, "bytes 50-99/100", 0, true,
                                         49) == HTTP_TRANSFER_REJECT);
    assert(http_download_resume_decision(50, 206, NULL, 0, true, 50) ==
           HTTP_TRANSFER_REJECT);
    assert(http_download_resume_decision(50, 206, "bytes 50-99/*", 0, false,
                                         0) == HTTP_TRANSFER_REJECT);
    assert(http_download_resume_decision(50, 416, NULL, 0, false, 0) ==
           HTTP_TRANSFER_RESTART);
    assert(http_download_resume_decision(0, 416, NULL, 0, false, 0) ==
           HTTP_TRANSFER_REJECT);
    assert(http_download_resume_decision(0, 302, NULL, 0, false, 0) ==
           HTTP_TRANSFER_REJECT);
    assert(http_download_resume_decision(0, 404, NULL, 0, false, 0) ==
           HTTP_TRANSFER_REJECT);
}

static void test_sizes_and_failure(void) {
    assert(http_size_within_limit(0, 10));
    assert(http_size_within_limit(10, 10));
    assert(!http_size_within_limit(11, 10));
    assert(!http_size_within_limit(1, 0));
    assert(http_download_expected_size_ok(100, TESSEL_HTTP_MAX_DOWNLOAD_BYTES));
    assert(!http_download_expected_size_ok(0, 100));
    assert(!http_download_expected_size_ok(101, 100));
    assert(http_download_complete_size_ok(100, 100, 100));
    assert(!http_download_complete_size_ok(99, 100, 100));
    assert(!http_download_complete_size_ok(100, 100, 99));
    assert(!http_download_complete_size_ok(100, 0, 100));

    assert(http_failure_keeps_part(0, -1234));
    assert(http_failure_keeps_part(0, 0));
    assert(http_failure_keeps_part(500, 0));
    assert(http_failure_keeps_part(408, 0));
    assert(http_failure_keeps_part(429, 0));
    assert(http_failure_keeps_part(200, HTTP_ERR_SIZE));
    assert(http_failure_keeps_part(206, -1234));
    assert(!http_failure_keeps_part(200, HTTP_ERR_IO));
    assert(!http_failure_keeps_part(404, 0));
    assert(!http_failure_keeps_part(403, 0));
    assert(!http_failure_keeps_part(200, HTTP_ERR_POLICY));
    assert(!http_failure_keeps_part(200, HTTP_ERR_LIMIT));
    assert(!http_failure_keeps_part(206, HTTP_ERR_RANGE));
}

static void test_temp_policy(void) {
    char out[64];
    assert(http_part_path("/data/tessel/client.jar", out, sizeof(out)));
    assert(strcmp(out, "/data/tessel/client.jar.part") == 0);
    assert(http_part_path("a", out, sizeof(out)));
    assert(strcmp(out, "a.part") == 0);
    assert(!http_part_path("/x", out, 6));
    assert(!http_part_path("", out, sizeof(out)));
    assert(!http_part_path(NULL, out, sizeof(out)));

    assert(!http_temp_name_is_sweepable("client.jar.part"));
    assert(!http_temp_name_is_sweepable("a.part"));
    assert(http_temp_name_is_sweepable("client.jar.tmp"));
    assert(http_temp_name_is_sweepable("abc.json.tmp"));
    assert(http_temp_name_is_sweepable("26.4.1.json.tmp.1234.7"));
    assert(!http_temp_name_is_sweepable("client.jar"));
    assert(!http_temp_name_is_sweepable(".part"));
    assert(!http_temp_name_is_sweepable(".tmp"));
    assert(!http_temp_name_is_sweepable("client.jar.partx"));
    assert(!http_temp_name_is_sweepable(NULL));
}

int main(void) {
    test_urls();
    test_update_allowlist();
    test_services_probe_allowlist();
    test_modrinth_policy_and_headers();
    test_content_range();
    test_resume_decisions();
    test_sizes_and_failure();
    test_temp_policy();
    std::printf("http_policy_test: ok\n");
    return 0;
}
