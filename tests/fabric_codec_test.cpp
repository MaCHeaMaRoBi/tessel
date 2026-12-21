#include "fabric_codec.h"

#include <cassert>
#include <cstdio>
#include <cstring>

static void test_paths_and_ids(void) {
    char p[256];
    assert(fabric_maven_path("org.ow2.asm:asm:9.10.1", p, sizeof(p)));
    assert(strcmp(p, "org/ow2/asm/asm/9.10.1/asm-9.10.1.jar") == 0);
    assert(fabric_maven_path("net.fabricmc:sponge-mixin:0.17.5+mixin.0.8.7", p, sizeof(p)));
    assert(strcmp(p, "net/fabricmc/sponge-mixin/0.17.5+mixin.0.8.7/sponge-mixin-0.17.5+mixin.0.8.7.jar") == 0);
    assert(fabric_maven_path("group:art:1.0:linux-x86_64", p, sizeof(p)));
    assert(strcmp(p, "group/art/1.0/art-1.0-linux-x86_64.jar") == 0);
    assert(!fabric_maven_path("bad:../x:1", p, sizeof(p)));
    assert(!fabric_maven_path("bad:../x:1:extra", p, sizeof(p)));
    assert(!fabric_maven_path("bad:x:1:../class", p, sizeof(p)));
    assert(!fabric_maven_path("onlyone", p, sizeof(p)));
    assert(!fabric_maven_path("a:b", p, sizeof(p)));
    assert(!fabric_maven_path("", p, sizeof(p)));
    assert(!fabric_maven_path(NULL, p, sizeof(p)));
    assert(!fabric_maven_path("a:b:1", p, 8));
    assert(!fabric_maven_path("a:b:1", NULL, sizeof(p)));

    assert(fabric_safe_rel_path("a/b.jar"));
    assert(!fabric_safe_rel_path("../a.jar"));
    assert(!fabric_safe_rel_path("/abs.jar"));
    assert(!fabric_safe_rel_path("a//b.jar"));
    assert(!fabric_safe_rel_path("a/./b.jar"));
    assert(!fabric_safe_rel_path("a/../b.jar"));
    assert(!fabric_safe_rel_path("a\\b.jar"));
    assert(!fabric_safe_rel_path("a/\x01b.jar"));
    assert(!fabric_safe_rel_path("a/\xc3\xa9.jar"));
    assert(!fabric_safe_rel_path(""));
    assert(!fabric_safe_rel_path(NULL));

    assert(fabric_loader_version_valid("0.20.1", 32));
    assert(fabric_loader_version_valid("0.16.0+build.1", 32));
    assert(!fabric_loader_version_valid("", 32));
    assert(!fabric_loader_version_valid(".hidden", 32));
    assert(!fabric_loader_version_valid("../x", 32));
    assert(!fabric_loader_version_valid("0.20 1", 32));
    assert(!fabric_loader_version_valid("012345678901234567890123456789012", 32));
}

static void test_loader_pick(void) {
    const char *list =
        "[{\"loader\":{\"version\":\"0.20.2\",\"stable\":false}},"
        " {\"loader\":{\"version\":\"0.20.1\",\"stable\":true}},"
        " {\"loader\":{\"version\":\"0.19.0\",\"stable\":true}}]";
    char lv[64];
    assert(fabric_loader_pick(list, lv, sizeof(lv)) && strcmp(lv, "0.20.1") == 0);
    char lv2[64];
    assert(fabric_loader_pick("[{\"loader\":{\"version\":\"1.2.3\",\"stable\":false}}]", lv2, sizeof(lv2)));
    assert(strcmp(lv2, "1.2.3") == 0);
    assert(!fabric_loader_pick("[]", lv, sizeof(lv)));
    assert(!fabric_loader_pick("[{\"loader\":{\"version\":\"../bad\",\"stable\":true}}]", lv, sizeof(lv)));
    assert(!fabric_loader_pick("{}", lv, sizeof(lv)));
    assert(!fabric_loader_pick(NULL, lv, sizeof(lv)));
    assert(!fabric_loader_pick(list, lv, 4));
}

static void test_sidecar(void) {
    char sha[41];
    assert(fabric_sha1_from_sidecar(
        "  a9993e364706816aba3e25717850c26c9cd0d89d\n", sha, sizeof(sha)));
    assert(strcmp(sha, "a9993e364706816aba3e25717850c26c9cd0d89d") == 0);
    assert(fabric_sha1_from_sidecar(
        "A9993E364706816ABA3E25717850C26C9CD0D89D  jar-1.0.jar\n", sha,
        sizeof(sha)));
    assert(strcmp(sha, "A9993E364706816ABA3E25717850C26C9CD0D89D") == 0);
    assert(!fabric_sha1_from_sidecar("1234", sha, sizeof(sha)));
    assert(!fabric_sha1_from_sidecar(
        "z9993e364706816aba3e25717850c26c9cd0d89d", sha, sizeof(sha)));
    assert(!fabric_sha1_from_sidecar(
        "a9993e364706816aba3e25717850c26c9cd0d89dx", sha, sizeof(sha)));
    assert(!fabric_sha1_from_sidecar(NULL, sha, sizeof(sha)));
    assert(!fabric_sha1_from_sidecar(
        "a9993e364706816aba3e25717850c26c9cd0d89d", sha, 40));
}

static void test_profile(void) {
    const char *prof =
        "{\"id\":\"fabric-loader-0.20.1-26.4.1\",\"inheritsFrom\":\"26.4.1\","
        "\"mainClass\":\"net.fabricmc.loader.impl.launch.knot.KnotClient\","
        "\"arguments\":{\"game\":[],\"jvm\":[\"-XX:+UnlockDiagnosticVMOptions\",\"-DFabricMcEmu= net.minecraft.client.main.Main \"]},"
        "\"libraries\":["
        "{\"name\":\"org.ow2.asm:asm:9.10.1\",\"url\":\"https://maven.fabricmc.net/\",\"sha1\":\"ada2141c0cc52ee8f5c48cd5fa4ce0e794f22236\",\"size\":126151},"
        "{\"name\":\"net.fabricmc:fabric-loader:0.20.1\",\"url\":\"https://maven.fabricmc.net/\"},"
        "{\"name\":\"com.example:mojanglib:1.0\",\"url\":\"https://libraries.minecraft.net/\"}]}";
    FabricProfile f;
    assert(fabric_profile_parse(prof, &f));
    assert(strcmp(f.id, "fabric-loader-0.20.1-26.4.1") == 0);
    assert(strcmp(f.inherits_from, "26.4.1") == 0);
    assert(strcmp(f.main_class, "net.fabricmc.loader.impl.launch.knot.KnotClient") == 0);
    assert(f.n_jvm_args == 2);
    assert(strcmp(f.jvm_args[1], "-DFabricMcEmu= net.minecraft.client.main.Main ") == 0);
    assert(f.n_libs == 3);
    assert(strcmp(f.libs[0].path, "org/ow2/asm/asm/9.10.1/asm-9.10.1.jar") == 0);
    assert(strcmp(f.libs[0].url, "https://maven.fabricmc.net/org/ow2/asm/asm/9.10.1/asm-9.10.1.jar") == 0);
    assert(f.libs[0].size == 126151 && f.libs[0].sha1[0]);
    assert(f.libs[1].sha1[0] == '\0' && f.libs[1].size == 0);
    assert(strcmp(f.libs[1].url, "https://maven.fabricmc.net/net/fabricmc/fabric-loader/0.20.1/fabric-loader-0.20.1.jar") == 0);
    assert(strcmp(f.libs[2].url, "https://libraries.minecraft.net/com/example/mojanglib/1.0/mojanglib-1.0.jar") == 0);

    assert(!fabric_profile_parse("{}", &f));
    assert(!fabric_profile_parse(NULL, &f));
    assert(!fabric_profile_parse("[]", &f));
    assert(f.n_libs == 0 && f.main_class[0] == '\0');

    // Every library URL must pass the strict Fabric/Mojang HTTPS allowlist.
    const char *bad_urls[] = {
        "\"url\":\"https://evil.example/\"",
        "\"url\":\"http://maven.fabricmc.net/\"",
        "\"url\":\"https://maven.fabricmc.net:8443/\"",
        "\"url\":\"https://maven.fabricmc.net.evil.example/\"",
        "\"url\":\"https://user@maven.fabricmc.net/\"",
        "\"url\":\"https://cdn.modrinth.com/\"",
    };
    for (size_t i = 0; i < sizeof(bad_urls) / sizeof(bad_urls[0]); i++) {
        char buf[768];
        snprintf(buf, sizeof(buf),
                 "{\"id\":\"x\",\"inheritsFrom\":\"26.4.1\",\"mainClass\":\"M\","
                 "\"libraries\":[{\"name\":\"a:b:1\",%s}]}", bad_urls[i]);
        assert(!fabric_profile_parse(buf, &f));
    }

    // Invalid optional sha1/size fields reject the profile.
    const char *bad_fields[] = {
        "\"sha1\":\"xyz\"",
        "\"sha1\":\"ada2141c0cc52ee8f5c48cd5fa4ce0e794f22236x\"",
        "\"size\":0",
        "\"size\":-1",
        "\"size\":1.5",
        "\"size\":\"12\"",
    };
    for (size_t i = 0; i < sizeof(bad_fields) / sizeof(bad_fields[0]); i++) {
        char buf[512];
        snprintf(buf, sizeof(buf),
                 "{\"id\":\"x\",\"inheritsFrom\":\"26.4.1\",\"mainClass\":\"M\","
                 "\"libraries\":[{\"name\":\"a:b:1\",%s}]}", bad_fields[i]);
        assert(!fabric_profile_parse(buf, &f));
    }

    // Missing library list / bad argument array rejects.
    assert(!fabric_profile_parse(
        "{\"id\":\"x\",\"inheritsFrom\":\"26.4.1\",\"mainClass\":\"M\"}", &f));
    assert(!fabric_profile_parse(
        "{\"id\":\"x\",\"inheritsFrom\":\"26.4.1\",\"mainClass\":\"M\","
        "\"arguments\":{\"jvm\":\"-Xmx1G\"},"
        "\"libraries\":[{\"name\":\"a:b:1\"}]}", &f));
    assert(!fabric_profile_parse(
        "{\"id\":\"x\",\"inheritsFrom\":\"26.4.1\",\"mainClass\":\"M\","
        "\"libraries\":[{\"name\":\"../a:1\"}]}", &f));
}

int main(void) {
    test_paths_and_ids();
    test_loader_pick();
    test_sidecar();
    test_profile();
    printf("fabric_codec self-check OK\n");
    return 0;
}
