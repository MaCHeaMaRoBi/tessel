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
    test_content_range();
    test_resume_decisions();
    test_sizes_and_failure();
    test_temp_policy();
    std::printf("http_policy_test: ok\n");
    return 0;
}
