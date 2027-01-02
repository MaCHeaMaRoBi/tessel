#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "sha1.h"
#include "mc_version.h"

static void hex_of(const char *s, char out[41]) {
    Sha1 c;
    uint8_t d[20];
    sha1_init(&c);
    sha1_update(&c, s, strlen(s));
    sha1_final(&c, d);
    static const char hx[] = "0123456789abcdef";
    for (int i = 0; i < 20; i++) {
        out[i * 2] = hx[d[i] >> 4];
        out[i * 2 + 1] = hx[d[i] & 15];
    }
    out[40] = '\0';
}

int main(void) {
    char hex[41];
    uint8_t d[20];
    Sha1 c;
    sha1_init(&c);
    sha1_final(&c, d);
    assert(sha1_hex_equal("DA39A3EE5E6B4B0D3255BFEF95601890AFD80709", d));

    hex_of("abc", hex);
    assert(strcmp(hex, "a9993e364706816aba3e25717850c26c9cd0d89d") == 0);
    Sha1 c2;
    sha1_init(&c2);
    sha1_update(&c2, "a", 1);
    sha1_update(&c2, "bc", 2);
    sha1_final(&c2, d);
    assert(sha1_hex_equal(hex, d));
    // 1M 'a' vector exercises multi-block hashing
    sha1_init(&c);
    for (int i = 0; i < 1000000; i++) sha1_update(&c, "a", 1);
    sha1_final(&c, d);
    assert(sha1_hex_equal("34aa973cd4c4daa4f61eeb2bdbad27316534016f", d));
    assert(!sha1_hex_equal("a9993e364706816aba3e25717850c26c9cd0d89e", d));
    assert(!sha1_hex_equal("short", d));

    const char *manifest =
        "{\"latest\":{\"release\":\"1.21.4\"},\"versions\":["
        "{\"id\":\"1.21.4\",\"type\":\"release\",\"url\":\"https://piston-meta.mojang.com/v1/a.json\"},"
        "{\"id\":\"snapshot-x\",\"type\":\"snapshot\",\"url\":\"https://piston-meta.mojang.com/v1/b.json\"},"
        "{\"id\":\"bad\"}]}";
    McVersion v[4];
    int n = 0;
    assert(manifest_parse(manifest, v, 4, &n));
    assert(n == 2);
    assert(strcmp(v[0].id, "1.21.4") == 0 && strcmp(v[0].type, "release") == 0);
    assert(strcmp(v[1].id, "snapshot-x") == 0);
    assert(!manifest_parse("not json", v, 4, &n));
    assert(!manifest_parse("{\"versions\":[]}", v, 4, &n));
    assert(manifest_parse(manifest, v, 1, &n) && n == 1);

    const char *vjson =
        "{\"id\":\"1.21.4\",\"downloads\":{\"client\":{"
        "\"sha1\":\"a9993e364706816aba3e25717850c26c9cd0d89d\",\"size\":12345,"
        "\"url\":\"https://piston-data.mojang.com/v1/client.jar\"}}}";
    McClientFile cl;
    assert(version_client_parse(vjson, &cl));
    assert(strcmp(cl.url, "https://piston-data.mojang.com/v1/client.jar") == 0);
    assert(strcmp(cl.sha1, "a9993e364706816aba3e25717850c26c9cd0d89d") == 0 && cl.size == 12345);
    assert(!version_client_parse("{\"downloads\":{\"client\":{\"url\":\"u\",\"sha1\":\"abc123\",\"size\":1}}}", &cl));
    assert(!version_client_parse("{\"downloads\":{}}", &cl));
    assert(!version_client_parse("{\"downloads\":{\"client\":{\"url\":\"u\",\"sha1\":\"s\",\"size\":0}}}", &cl));

    const char *sha = "a9993e364706816aba3e25717850c26c9cd0d89d";
    char plan[2048];
    snprintf(plan, sizeof(plan),
        "{\"assetIndex\":{\"id\":\"36\",\"url\":\"https://x/36.json\",\"sha1\":\"%s\",\"size\":100},"
        "\"logging\":{\"client\":{\"file\":{\"id\":\"client.xml\",\"url\":\"https://x/c.xml\",\"sha1\":\"%s\",\"size\":7}}},"
        "\"libraries\":["
        "{\"name\":\"a\",\"downloads\":{\"artifact\":{\"path\":\"a/a.jar\",\"url\":\"https://x/a.jar\",\"sha1\":\"%s\",\"size\":1}}},"
        "{\"name\":\"osx\",\"rules\":[{\"action\":\"allow\",\"os\":{\"name\":\"osx\"}}],\"downloads\":{\"artifact\":{\"path\":\"osx/o.jar\",\"url\":\"https://x/o.jar\",\"sha1\":\"%s\",\"size\":2}}},"
        "{\"name\":\"win\",\"rules\":[{\"action\":\"allow\",\"os\":{\"name\":\"windows\"}}],\"downloads\":{\"artifact\":{\"path\":\"win/w.jar\",\"url\":\"https://x/w.jar\",\"sha1\":\"%s\",\"size\":3}}},"
        "{\"name\":\"linux\",\"rules\":[{\"action\":\"allow\",\"os\":{\"name\":\"linux\"}}],\"downloads\":{\"artifact\":{\"path\":\"lin/l.jar\",\"url\":\"https://x/l.jar\",\"sha1\":\"%s\",\"size\":4}}}"
        "]}", sha, sha, sha, sha, sha, sha);
    McLibrary libs[8];
    int nl = 0;
    McAssetIndex ai;
    McLogConfig lc;
    bool has_log = false;
    assert(version_plan_parse(plan, libs, 8, &nl, &ai, &lc, &has_log));
    assert(nl == 2);
    assert(strcmp(libs[0].path, "a/a.jar") == 0 && libs[0].size == 1);
    assert(strcmp(libs[1].path, "lin/l.jar") == 0 && libs[1].size == 4);
    assert(strcmp(ai.id, "36") == 0 && ai.size == 100);
    assert(has_log && strcmp(lc.id, "client.xml") == 0 && strcmp(lc.sha1, sha) == 0);
    char ai_id[16];
    assert(version_asset_index_id(plan, ai_id, sizeof(ai_id)));
    assert(strcmp(ai_id, "36") == 0);
    assert(!version_asset_index_id("{\"libraries\":[]}", ai_id, sizeof(ai_id)));
    char lwjgl_ver[32];
    assert(!version_lwjgl_version(plan, lwjgl_ver, sizeof(lwjgl_ver)));
    const char *lwjgl_plan =
        "{\"libraries\":["
        "{\"name\":\"org.lwjgl:lwjgl:3.2.1\",\"rules\":[{\"action\":\"allow\",\"os\":{\"name\":\"osx\"}}]},"
        "{\"name\":\"org.lwjgl:lwjgl:3.2.2\",\"rules\":[{\"action\":\"allow\"},{\"action\":\"disallow\",\"os\":{\"name\":\"osx\"}}]},"
        "{\"name\":\"org.lwjgl:lwjgl:3.4.3-mojang\"}]}";
    assert(version_lwjgl_version(lwjgl_plan, lwjgl_ver, sizeof(lwjgl_ver)));
    assert(strcmp(lwjgl_ver, "3.2.2") == 0);
    assert(!version_lwjgl_version("{\"libraries\":[]}", lwjgl_ver, sizeof(lwjgl_ver)));
    // max_libs overflow is an error
    assert(!version_plan_parse(plan, libs, 1, &nl, &ai, &lc, &has_log));
    // missing assetIndex is an error
    assert(!version_plan_parse("{\"libraries\":[]}", libs, 8, &nl, &ai, &lc, &has_log));
    // traversal path rejected
    char bad[512];
    snprintf(bad, sizeof(bad),
        "{\"assetIndex\":{\"id\":\"36\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1},"
        "\"libraries\":[{\"downloads\":{\"artifact\":{\"path\":\"../evil.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}}]}",
        sha, sha);
    assert(!version_plan_parse(bad, libs, 8, &nl, &ai, &lc, &has_log));

    char idx[1024];
    snprintf(idx, sizeof(idx),
        "{\"objects\":{\"icons/icon.png\":{\"size\":123,\"hash\":\"%s\"},"
        "\"sounds/a.ogg\":{\"size\":4,\"hash\":\"b9993e364706816aba3e25717850c26c9cd0d89d\"}}}", sha);
    McAssetObject objs[4];
    int no = 0;
    assert(asset_index_parse(idx, objs, 4, &no));
    assert(no == 2);
    assert(strcmp(objs[0].hash, sha) == 0 && objs[0].size == 123);
    assert(!asset_index_parse("{\"objects\":{\"x\":{\"hash\":\"short\",\"size\":1}}}", objs, 4, &no));
    assert(!asset_index_parse("{\"objects\":{\"x\":{\"hash\":\"a9993e364706816aba3e25717850c26c9cd0d89d\",\"size\":0}}}", objs, 4, &no));
    assert(!asset_index_parse("{\"objects\":{}}", objs, 4, &no));

    // Malformed JSON, NULL inputs and count reset on failure.
    int nreset = 7;
    assert(!manifest_parse(NULL, v, 4, &nreset));
    assert(nreset == 0);
    nreset = 7;
    assert(!manifest_parse("not json", v, 4, &nreset));
    assert(nreset == 0);
    assert(!manifest_parse("[]", v, 4, &nreset));
    assert(!manifest_parse(manifest, NULL, 4, &nreset));
    assert(!manifest_parse(manifest, v, 0, &nreset));
    McClientFile cl2;
    assert(!version_client_parse(NULL, &cl2));
    assert(!version_client_parse("not json", &cl2));
    assert(!version_client_parse(vjson, NULL));
    assert(!version_client_parse("[]", &cl2));

    // Rules: last matching rule wins; features/arch rules don't match Linux x86_64.
    char rules_plan[2048];
    snprintf(rules_plan, sizeof(rules_plan),
        "{\"assetIndex\":{\"id\":\"36\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1},"
        "\"libraries\":["
        "{\"name\":\"plain\",\"downloads\":{\"artifact\":{\"path\":\"plain.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}},"
        "{\"name\":\"disallow-linux\",\"rules\":[{\"action\":\"allow\"},{\"action\":\"disallow\",\"os\":{\"name\":\"linux\"}}],"
        "\"downloads\":{\"artifact\":{\"path\":\"dis.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}},"
        "{\"name\":\"features\",\"rules\":[{\"action\":\"allow\",\"features\":{\"is_demo_user\":true}}],"
        "\"downloads\":{\"artifact\":{\"path\":\"feat.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}},"
        "{\"name\":\"bad-arch\",\"rules\":[{\"action\":\"allow\",\"os\":{\"name\":\"linux\",\"arch\":\"arm64\"}}],"
        "\"downloads\":{\"artifact\":{\"path\":\"arm.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}},"
        "{\"name\":\"linux-ok\",\"rules\":[{\"action\":\"allow\",\"os\":{\"name\":\"linux\",\"arch\":\"x86_64\"}}],"
        "\"downloads\":{\"artifact\":{\"path\":\"ok.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}}"
        "]}", sha, sha, sha, sha, sha, sha);
    assert(version_plan_parse(rules_plan, libs, 8, &nl, &ai, &lc, &has_log));
    assert(nl == 2);
    assert(strcmp(libs[0].path, "plain.jar") == 0);
    assert(strcmp(libs[1].path, "ok.jar") == 0);

    // Empty libraries plan is valid; absent logging yields has_log=false.
    char empty_plan[512];
    snprintf(empty_plan, sizeof(empty_plan),
        "{\"assetIndex\":{\"id\":\"36\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1},\"libraries\":[]}", sha);
    has_log = true;
    assert(version_plan_parse(empty_plan, libs, 8, &nl, &ai, &lc, &has_log));
    assert(nl == 0 && !has_log);
    assert(lc.id[0] == '\0');

    // Unsafe library paths and negative sizes are rejected.
    char unsafe_plan[512];
    snprintf(unsafe_plan, sizeof(unsafe_plan),
        "{\"assetIndex\":{\"id\":\"36\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1},"
        "\"libraries\":[{\"downloads\":{\"artifact\":{\"path\":\"/abs.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}}]}",
        sha, sha);
    assert(!version_plan_parse(unsafe_plan, libs, 8, &nl, &ai, &lc, &has_log));
    snprintf(unsafe_plan, sizeof(unsafe_plan),
        "{\"assetIndex\":{\"id\":\"36\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1},"
        "\"libraries\":[{\"downloads\":{\"artifact\":{\"path\":\"a\\\\b.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}}]}",
        sha, sha);
    assert(!version_plan_parse(unsafe_plan, libs, 8, &nl, &ai, &lc, &has_log));
    snprintf(unsafe_plan, sizeof(unsafe_plan),
        "{\"assetIndex\":{\"id\":\"36\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1},"
        "\"libraries\":[{\"downloads\":{\"artifact\":{\"path\":\"neg.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":-1}}}]}",
        sha, sha);
    assert(!version_plan_parse(unsafe_plan, libs, 8, &nl, &ai, &lc, &has_log));

    // Asset index overflow and malformed roots are rejected.
    McAssetObject one[1];
    int no1 = 0;
    assert(!asset_index_parse(idx, one, 1, &no1));
    assert(!asset_index_parse(NULL, objs, 4, &no));
    assert(!asset_index_parse(idx, objs, 0, &no));
    assert(!asset_index_parse("{\"objects\":[]}", objs, 4, &no));

    // LWJGL without rules is accepted; too-small output buffer is rejected.
    char small_ver[3];
    assert(!version_lwjgl_version(
        "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.3.3\"}]}",
        small_ver, sizeof(small_ver)));
    assert(version_lwjgl_version(
        "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.3.3\"}]}",
        lwjgl_ver, sizeof(lwjgl_ver)));
    assert(strcmp(lwjgl_ver, "3.3.3") == 0);
    assert(!version_lwjgl_version(NULL, lwjgl_ver, sizeof(lwjgl_ver)));

    // Identifier validation and unsafe ids rejected by plan/manifest parsing.
    assert(mc_id_valid("26.4.1", 64));
    assert(mc_id_valid("1.20.1-pre1", 64));
    assert(mc_id_valid("snapshot-24w01a", 64));
    assert(!mc_id_valid(NULL, 64));
    assert(!mc_id_valid("", 64));
    assert(!mc_id_valid("x", 1));
    assert(!mc_id_valid(".hidden", 64));
    assert(!mc_id_valid("a..b", 64));
    assert(!mc_id_valid("a/b", 64));
    assert(!mc_id_valid("a\\b", 64));
    assert(!mc_id_valid("a\tb", 64));
    assert(!mc_id_valid("caf\xC3\xA9", 64));
    // Odd but allowed identifier characters (space, plus, single/trailing dot).
    assert(mc_id_valid("1.20.1 Pre-Release+1", 64));
    assert(mc_id_valid("snapshot 24w01a+test", 64));
    assert(mc_id_valid("a.b.", 64));
    assert(!mc_id_valid("a..", 64));
    assert(!mc_id_valid("...", 64));
    assert(!mc_id_valid("a\x1f" "b", 64));
    assert(!mc_id_valid("a\x7f" "b", 64));
    assert(!mc_id_valid("a!b", 64));
    assert(!mc_id_valid("a@b", 64));
    assert(!mc_id_valid("a:b", 64));
    assert(!mc_id_valid("a,b", 64));
    char id63[65];
    memset(id63, 'x', 63); id63[63] = '\0';
    assert(mc_id_valid(id63, 64));
    memset(id63, 'x', 64); id63[64] = '\0';
    assert(!mc_id_valid(id63, 64));

    char bad_ai_id[16];
    strcpy(bad_ai_id, "STALE");
    assert(!version_asset_index_id("{\"assetIndex\":{\"id\":\"../evil\"}}", bad_ai_id, sizeof(bad_ai_id)));
    assert(bad_ai_id[0] == '\0');
    char bad_plan[1024];
    snprintf(bad_plan, sizeof(bad_plan),
        "{\"assetIndex\":{\"id\":\"../evil\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1},\"libraries\":[]}", sha);
    assert(!version_plan_parse(bad_plan, libs, 8, &nl, &ai, &lc, &has_log));
    snprintf(bad_plan, sizeof(bad_plan),
        "{\"assetIndex\":{\"id\":\"a/b\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1},\"libraries\":[]}", sha);
    assert(!version_plan_parse(bad_plan, libs, 8, &nl, &ai, &lc, &has_log));

    // Manifest v2 optional sha1/size parsing.
    char nonhex[41];
    memset(nonhex, 'g', 40); nonhex[40] = '\0';
    char manifest2[2048];
    snprintf(manifest2, sizeof(manifest2),
        "{\"versions\":["
        "{\"id\":\"1.20\",\"type\":\"release\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":123},"
        "{\"id\":\"1.21\",\"type\":\"release\",\"url\":\"u\"},"
        "{\"id\":\"bad-sha\",\"type\":\"release\",\"url\":\"u\",\"sha1\":\"short\"},"
        "{\"id\":\"bad-sha2\",\"type\":\"release\",\"url\":\"u\",\"sha1\":\"%s\"},"
        "{\"id\":\"bad-sha-type\",\"type\":\"release\",\"url\":\"u\",\"sha1\":123},"
        "{\"id\":\"bad-size\",\"type\":\"release\",\"url\":\"u\",\"size\":1.5},"
        "{\"id\":\"bad-size2\",\"type\":\"release\",\"url\":\"u\",\"size\":0},"
        "{\"id\":\"../evil\",\"type\":\"release\",\"url\":\"u\"},"
        "{\"id\":\".hidden\",\"type\":\"release\",\"url\":\"u\"},"
        "{\"id\":\"a/b\",\"type\":\"release\",\"url\":\"u\"}"
        "]}", sha, nonhex);
    McVersion mv[8];
    int mn = 0;
    assert(manifest_parse(manifest2, mv, 8, &mn));
    assert(mn == 2);
    assert(strcmp(mv[0].id, "1.20") == 0 && strcmp(mv[0].sha1, sha) == 0 && mv[0].size == 123);
    assert(strcmp(mv[1].id, "1.21") == 0 && mv[1].sha1[0] == '\0' && mv[1].size == 0);

    // Fractional/zero/negative/overflow/string sizes rejected everywhere.
    const char *bad_sizes[] = {"1.5", "0", "-1", "1e30", "4294967297", "\"12\""};
    for (size_t i = 0; i < sizeof(bad_sizes)/sizeof(bad_sizes[0]); i++) {
        snprintf(bad_plan, sizeof(bad_plan),
            "{\"downloads\":{\"client\":{\"url\":\"u\",\"sha1\":\"%s\",\"size\":%s}}}",
            sha, bad_sizes[i]);
        assert(!version_client_parse(bad_plan, &cl2));
        snprintf(bad_plan, sizeof(bad_plan),
            "{\"assetIndex\":{\"id\":\"36\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":%s},\"libraries\":[]}",
            sha, bad_sizes[i]);
        assert(!version_plan_parse(bad_plan, libs, 8, &nl, &ai, &lc, &has_log));
        snprintf(bad_plan, sizeof(bad_plan),
            "{\"assetIndex\":{\"id\":\"36\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1},"
            "\"libraries\":[{\"downloads\":{\"artifact\":{\"path\":\"a.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":%s}}}]}",
            sha, sha, bad_sizes[i]);
        assert(!version_plan_parse(bad_plan, libs, 8, &nl, &ai, &lc, &has_log));
        char aj[1024];
        snprintf(aj, sizeof(aj), "{\"objects\":{\"x\":{\"hash\":\"%s\",\"size\":%s}}}", sha, bad_sizes[i]);
        assert(!asset_index_parse(aj, objs, 4, &no));
    }

    // Malformed/non-array rules are rejected conservatively.
    char bad_rules_plan[2048];
    snprintf(bad_rules_plan, sizeof(bad_rules_plan),
        "{\"assetIndex\":{\"id\":\"36\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1},"
        "\"libraries\":["
        "{\"downloads\":{\"artifact\":{\"path\":\"plain.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}},"
        "{\"rules\":\"not-array\",\"downloads\":{\"artifact\":{\"path\":\"r1.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}},"
        "{\"rules\":[{\"action\":\"allow\",\"os\":\"linux\"}],\"downloads\":{\"artifact\":{\"path\":\"r2.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}},"
        "{\"rules\":[{\"action\":\"allow\",\"os\":{\"name\":\"linux\",\"arch\":7}}],\"downloads\":{\"artifact\":{\"path\":\"r3.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}},"
        "{\"rules\":[\"not-object\"],\"downloads\":{\"artifact\":{\"path\":\"r4.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}},"
        "{\"rules\":[{\"action\":7}],\"downloads\":{\"artifact\":{\"path\":\"r5.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}}"
        "]}", sha, sha, sha, sha, sha, sha, sha);
    assert(version_plan_parse(bad_rules_plan, libs, 8, &nl, &ai, &lc, &has_log));
    assert(nl == 1 && strcmp(libs[0].path, "plain.jar") == 0);

    // Asset index keys with control chars or overlong names are rejected.
    char idx_bad[1024];
    snprintf(idx_bad, sizeof(idx_bad),
        "{\"objects\":{\"\\u0001\":{\"hash\":\"%s\",\"size\":1}}}", sha);
    assert(!asset_index_parse(idx_bad, objs, 4, &no));
    char key512[513];
    memset(key512, 'a', 512); key512[512] = '\0';
    snprintf(idx_bad, sizeof(idx_bad), "{\"objects\":{\"%s\":{\"hash\":\"%s\",\"size\":1}}}", key512, sha);
    assert(!asset_index_parse(idx_bad, objs, 4, &no));

    // Additional safe-path edge cases: '..' substring, control and non-ASCII.
    snprintf(bad_plan, sizeof(bad_plan),
        "{\"assetIndex\":{\"id\":\"36\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1},"
        "\"libraries\":[{\"downloads\":{\"artifact\":{\"path\":\"foo..bar.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}}]}",
        sha, sha);
    assert(!version_plan_parse(bad_plan, libs, 8, &nl, &ai, &lc, &has_log));
    snprintf(bad_plan, sizeof(bad_plan),
        "{\"assetIndex\":{\"id\":\"36\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1},"
        "\"libraries\":[{\"downloads\":{\"artifact\":{\"path\":\"bad\\u0001.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}}]}",
        sha, sha);
    assert(!version_plan_parse(bad_plan, libs, 8, &nl, &ai, &lc, &has_log));
    snprintf(bad_plan, sizeof(bad_plan),
        "{\"assetIndex\":{\"id\":\"36\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1},"
        "\"libraries\":[{\"downloads\":{\"artifact\":{\"path\":\"caf\\u00e9.jar\",\"url\":\"u\",\"sha1\":\"%s\",\"size\":1}}}]}",
        sha, sha);
    assert(!version_plan_parse(bad_plan, libs, 8, &nl, &ai, &lc, &has_log));

    // Native plan classification: exact metadata-driven GLFW families, SDL
    // modern, legacy 3.2.2, ambiguous/unsupported cases and status wording.
    {
        McNativeClassification ci;
        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.1.6\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.1.6\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_GLFW_316);
        assert(strcmp(ci.windowing, "glfw") == 0);
        assert(strcmp(mc_native_plan_name(ci.plan), "glfw-3.1.6") == 0);
        assert(strcmp(mc_native_plan_label(ci.plan), "GLFW 3.1.6") == 0);
        assert(mc_native_plan_supported(ci.plan));

        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.2.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.2.1\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_GLFW_321);
        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.3.2\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.3.2\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_GLFW_332);
        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.3.3\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.3.3\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_GLFW_333);
        // Extract LWJGL 3.4.1 + GLFW: GLFW 3.4.1 set (26.1 without Vulkan).
        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.4.1\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_GLFW_341);
        assert(strcmp(ci.windowing, "glfw") == 0);
        assert(strcmp(mc_native_plan_name(ci.plan), "glfw-3.4.1") == 0);
        assert(strcmp(mc_native_plan_label(ci.plan), "GLFW 3.4.1") == 0);
        assert(mc_native_plan_supported(ci.plan));
        // lwjgl-vulkan is accepted for the 26.2 family (Stage B) and stays
        // unsupported for 26.3 snapshots or unidentified metadata.
        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-vulkan:3.4.1\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_UNSUPPORTED_GLFW);
        assert(!mc_native_plan_supported(ci.plan));
        assert(version_native_classify(
            "{\"id\":\"26.2\",\"libraries\":["
            "{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-vulkan:3.4.1\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_GLFW_341);
        assert(mc_native_plan_supported(ci.plan));
        assert(version_native_classify(
            "{\"id\":\"26.2-snapshot-1\",\"libraries\":["
            "{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-vulkan:3.4.1\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_GLFW_341);
        assert(version_native_classify(
            "{\"id\":\"26.3-snapshot-1\",\"libraries\":["
            "{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-vulkan:3.4.1\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_GLFW_341);
        assert(mc_native_plan_supported(ci.plan));
        assert(version_native_classify(
            "{\"id\":\"26.3-snapshot-2\",\"libraries\":["
            "{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-vulkan:3.4.1\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_GLFW_341);
        assert(version_native_classify(
            "{\"id\":\"26.3-snapshot-3\",\"libraries\":["
            "{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-vulkan:3.4.1\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_GLFW_341);
        assert(!mc_version_id_uses_glfw341_vulkan("26.3-snapshot-4"));
        assert(mc_version_id_uses_glfw341_vulkan("26.3-snapshot-1"));
        assert(mc_version_id_uses_glfw341_vulkan("26.3-snapshot-2"));
        assert(mc_version_id_uses_glfw341_vulkan("26.3-snapshot-3"));
        assert(!mc_version_id_uses_glfw341_vulkan("26.3"));
        // The Vulkan launch argument is also required by the 26.3 Modern SDL
        // family (crash-reset loop), but never by 26.1/26.4.x.
        assert(mc_version_id_requires_vulkan_launch_arg("26.2"));
        assert(mc_version_id_requires_vulkan_launch_arg("26.2-snapshot-1"));
        assert(mc_version_id_requires_vulkan_launch_arg("26.3-snapshot-1"));
        assert(mc_version_id_requires_vulkan_launch_arg("26.3-snapshot-3"));
        assert(mc_version_id_requires_vulkan_launch_arg("26.3-snapshot-4"));
        assert(mc_version_id_requires_vulkan_launch_arg("26.3-snapshot-10"));
        assert(mc_version_id_requires_vulkan_launch_arg("26.3-pre-1"));
        assert(mc_version_id_requires_vulkan_launch_arg("26.3-rc-1"));
        assert(mc_version_id_requires_vulkan_launch_arg("26.3"));
        assert(mc_version_id_requires_vulkan_launch_arg("26.3.1"));
        assert(!mc_version_id_requires_vulkan_launch_arg("26.1"));
        assert(!mc_version_id_requires_vulkan_launch_arg("26.4"));
        assert(!mc_version_id_requires_vulkan_launch_arg("26.4.1"));
        assert(!mc_version_id_requires_vulkan_launch_arg("26.3x"));
        assert(!mc_version_id_requires_vulkan_launch_arg(""));
        assert(!mc_version_id_requires_vulkan_launch_arg(NULL));
        // Stage B: only exact 26.4.1 can opt into the Experimental
        // OpenGL backend; every other version keeps its existing default.
        assert(mc_version_id_opengl_backend_viable("26.4.1"));
        assert(!mc_version_id_opengl_backend_viable("26.4"));
        assert(!mc_version_id_opengl_backend_viable("26.4.2"));
        assert(!mc_version_id_opengl_backend_viable("26.4.1-snapshot-1"));
        assert(!mc_version_id_opengl_backend_viable("26.3"));
        assert(!mc_version_id_opengl_backend_viable("26.1"));
        assert(!mc_version_id_opengl_backend_viable("1.21.11"));
        assert(!mc_version_id_opengl_backend_viable("1.20.1"));
        assert(!mc_version_id_opengl_backend_viable(""));
        assert(!mc_version_id_opengl_backend_viable(NULL));
        // Native controller (mods) is limited to the first target, exact 1.21.11.
        assert(mc_version_id_supports_native_controller("1.21.11"));
        assert(!mc_version_id_supports_native_controller("1.21.1"));
        assert(!mc_version_id_supports_native_controller("1.21.10"));
        assert(!mc_version_id_supports_native_controller("1.21.11-rc1"));
        assert(!mc_version_id_supports_native_controller("26.1"));
        assert(!mc_version_id_supports_native_controller("26.4.1"));
        assert(!mc_version_id_supports_native_controller("1.20.1"));
        assert(!mc_version_id_supports_native_controller(""));
        assert(!mc_version_id_supports_native_controller(NULL));

        // Online skins offline support is limited to checked exact versions.
        assert(mc_version_id_supports_online_skins("1.21.11"));
        assert(mc_version_id_supports_online_skins("26.4.1"));
        assert(!mc_version_id_supports_online_skins("26.4"));
        assert(!mc_version_id_supports_online_skins("26.4.2"));
        assert(!mc_version_id_supports_online_skins("26.3"));
        assert(!mc_version_id_supports_online_skins("1.21.1"));
        assert(!mc_version_id_supports_online_skins("1.21.11-rc1"));
        assert(!mc_version_id_supports_online_skins(""));
        assert(!mc_version_id_supports_online_skins(NULL));
        // Non-matching lwjgl-vulkan rules are ignored for Linux x86_64.
        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-vulkan:3.4.1\","
            "\"rules\":[{\"action\":\"allow\",\"os\":{\"name\":\"osx\"}}]}]}",
            &ci));
        assert(ci.plan == MC_NATIVE_GLFW_341);
        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.3.6\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.3.6\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_UNSUPPORTED_GLFW);
        assert(!mc_native_plan_supported(ci.plan));
        // Rules disallow the windowing module on Linux -> unknown, not mapped.
        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.3.3\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.3.3\","
            "\"rules\":[{\"action\":\"allow\",\"os\":{\"name\":\"osx\"}}]}]}", &ci));
        assert(ci.plan == MC_NATIVE_UNSUPPORTED_UNKNOWN);
        // Both windowing modules -> ambiguous -> unsupported.
        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-sdl:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.4.1\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_UNSUPPORTED_UNKNOWN);
        assert(strcmp(ci.windowing, "both") == 0);
        char msg[192] = "";
        mc_native_unsupported_status("26.1", &ci, msg, sizeof(msg));
        assert(strstr(msg, "not supported yet") != NULL);
        assert(strstr(msg, "26.1") != NULL);

        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-sdl:3.4.1\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_MODERN_SDL);
        assert(strcmp(ci.windowing, "sdl") == 0);
        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.2.2\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.2.2\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_LEGACY_322);
        // LWJGL 2 classification: numeric 1.6.4-1.12.2 + 2.9.x only.
        assert(version_native_classify(
            "{\"id\":\"1.12.2\",\"libraries\":["
            "{\"name\":\"org.lwjgl.lwjgl:lwjgl:2.9.4-nightly-20150209\"},"
            "{\"name\":\"org.lwjgl.lwjgl:lwjgl_util:2.9.4-nightly-20150209\"}]}",
            &ci));
        assert(ci.plan == MC_NATIVE_LWJGL2);
        assert(strcmp(mc_native_plan_name(ci.plan), "lwjgl2-2.9.x") == 0);
        assert(strcmp(mc_native_plan_set_id(ci.plan), "lwjgl2-2.9.x") == 0);
        assert(strcmp(mc_native_plan_label(ci.plan), "LWJGL 2.9.x") == 0);
        assert(mc_native_plan_supported(ci.plan));
        char l2dir[128] = "";
        assert(mc_native_plan_dir(ci.plan, "/data/tessel/natives", l2dir,
                                  sizeof(l2dir)));
        assert(strcmp(l2dir, "/data/tessel/natives-lwjgl/2.9.x") == 0);
        assert(version_native_classify(
            "{\"id\":\"1.6.4\",\"libraries\":["
            "{\"name\":\"org.lwjgl.lwjgl:lwjgl:2.9.1-nightly-20130708-debug3\"}]}",
            &ci));
        assert(ci.plan == MC_NATIVE_LWJGL2);
        for (const char *id : {"1.8", "1.8.9", "1.9.4", "1.10.2",
                               "1.11.2", "1.12", "1.12.2"}) {
            char l2json[256];
            snprintf(l2json, sizeof(l2json),
                     "{\"id\":\"%s\",\"libraries\":["
                     "{\"name\":\"org.lwjgl.lwjgl:lwjgl:2.9.4-nightly-20150209\"}]}",
                     id);
            assert(version_native_classify(l2json, &ci));
            assert(ci.plan == MC_NATIVE_LWJGL2);
        }
        // Exact pre-1.6 release IDs (1.0-1.5.2) use the legacy LWJGL 2.9.x
        // path; tested releases are Confirmed and the others Experimental;
        // snapshots/pre-releases/1.6.1/1.6.2 stay unsupported.
        static const char *const PRE_1_6[] = {
            "1.0", "1.1", "1.2.1", "1.2.2", "1.2.3", "1.2.4", "1.2.5",
            "1.3.1", "1.3.2", "1.4.2", "1.4.4", "1.4.5", "1.4.6", "1.4.7",
            "1.5.1", "1.5.2",
        };
        for (size_t i = 0; i < sizeof(PRE_1_6) / sizeof(PRE_1_6[0]); i++) {
            char l2json[256];
            snprintf(l2json, sizeof(l2json),
                     "{\"id\":\"%s\",\"libraries\":["
                     "{\"name\":\"org.lwjgl.lwjgl:lwjgl:2.9.0\"}]}",
                     PRE_1_6[i]);
            assert(version_native_classify(l2json, &ci));
            assert(ci.plan == MC_NATIVE_LWJGL2);
            assert(mc_version_is_pre_1_6_release(PRE_1_6[i]));
            assert(mc_version_id_plan_estimate(PRE_1_6[i], "release") ==
                   MC_NATIVE_LWJGL2);
            assert(mc_version_status_for_id(PRE_1_6[i], "release") ==
                   (mc_version_is_confirmed(PRE_1_6[i])
                        ? MC_VERSION_STATUS_CONFIRMED
                        : MC_VERSION_STATUS_EXPERIMENTAL));
        }
        assert(!mc_version_is_pre_1_6_release("1.5"));
        assert(!mc_version_is_pre_1_6_release("1.5-snapshot"));
        assert(!mc_version_is_pre_1_6_release("1.6.1"));
        const char *l2_refused[] = {
            "1.6.1", "1.6.2", "1.5", "1.5.2-pre1", "1.12.2-pre1",
            "1.12.2-rc1", "1.13.2", "1.7.10-pre1",
        };
        for (size_t i = 0; i < sizeof(l2_refused) / sizeof(l2_refused[0]); i++) {
            char l2json[256];
            snprintf(l2json, sizeof(l2json),
                     "{\"id\":\"%s\",\"libraries\":["
                     "{\"name\":\"org.lwjgl.lwjgl:lwjgl:2.9.4-nightly-20150209\"}]}",
                     l2_refused[i]);
            assert(version_native_classify(l2json, &ci));
            assert(ci.plan == MC_NATIVE_UNSUPPORTED_LWJGL2);
            assert(!mc_native_plan_supported(ci.plan));
        }
        assert(version_native_classify(
            "{\"id\":\"1.12.2\",\"libraries\":["
            "{\"name\":\"org.lwjgl.lwjgl:lwjgl:2.8.5\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_UNSUPPORTED_LWJGL2);
        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl.lwjgl:lwjgl:2.9.4\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_UNSUPPORTED_LWJGL2);
        // LWJGL 2 coordinates are not mapped when a LWJGL 3 entry is present.
        assert(version_native_classify(
            "{\"id\":\"1.12.2\",\"libraries\":["
            "{\"name\":\"org.lwjgl:lwjgl:3.3.3\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.3.3\"},"
            "{\"name\":\"org.lwjgl.lwjgl:lwjgl:2.9.4\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_GLFW_333);
        assert(!mc_native_plan_supported(MC_NATIVE_UNSUPPORTED_GLFW));
        assert(!mc_native_plan_supported(MC_NATIVE_UNSUPPORTED_LWJGL2));
        assert(!mc_native_plan_supported(MC_NATIVE_UNSUPPORTED_UNKNOWN));
    }

    // Legacy launch metadata and virtual asset index parsing helpers.
    {
        McLaunchMetadata meta;
        const char *meta_json =
            "{\"mainClass\":\"net.minecraft.client.main.Main\","
            "\"minecraftArguments\":\"--username ${auth_player_name} --session ${auth_session} --version ${version_name} --gameDir ${game_directory} --assetsDir ${game_assets}\","
            "\"id\":\"1.6.4\"}";
        assert(version_launch_metadata_parse(meta_json, &meta));
        assert(strcmp(meta.main_class, "net.minecraft.client.main.Main") == 0);
        assert(strstr(meta.minecraft_arguments, "${auth_session}") != NULL);
        assert(!version_launch_metadata_parse(NULL, &meta));
        assert(!version_launch_metadata_parse("not json", &meta));
        assert(!version_launch_metadata_parse("[]", &meta));
        assert(!version_launch_metadata_parse(meta_json, NULL));
        assert(!version_launch_metadata_parse(
            "{\"mainClass\":\"net.minecraft.Main\"}", &meta));
        assert(!version_launch_metadata_parse(
            "{\"minecraftArguments\":\"--x\"}", &meta));
        assert(!version_launch_metadata_parse(
            "{\"mainClass\":7,\"minecraftArguments\":\"--x\"}", &meta));
        assert(!version_launch_metadata_parse(
            "{\"mainClass\":\"net.minecraft.Main\",\"minecraftArguments\":\"\"}",
            &meta));
        assert(!version_launch_metadata_parse(
            "{\"mainClass\":\"net.minecraft.Main;ev\",\"minecraftArguments\":\"--x\"}",
            &meta));
        assert(!version_launch_metadata_parse(
            "{\"mainClass\":\"net.minecraft.Main\",\"minecraftArguments\":\"--x\\u0001\"}",
            &meta));

        bool virt = true;
        assert(version_asset_index_virtual("{\"objects\":{}}", &virt));
        assert(!virt);
        assert(version_asset_index_virtual(
            "{\"virtual\":true,\"map_to_resources\":false,\"objects\":{}}",
            &virt));
        assert(virt);
        assert(version_asset_index_virtual(
            "{\"virtual\":false,\"objects\":{}}", &virt));
        assert(!virt);
        assert(version_asset_index_virtual(
            "{\"map_to_resources\":true,\"objects\":{}}", &virt));
        assert(virt);
        assert(version_asset_index_virtual(
            "{\"virtual\":false,\"map_to_resources\":true,\"objects\":{}}",
            &virt));
        assert(virt);
        assert(version_asset_index_virtual(
            "{\"map_to_resources\":false,\"objects\":{}}", &virt));
        assert(!virt);
        assert(!version_asset_index_virtual("not json", &virt));
        assert(!version_asset_index_virtual(NULL, &virt));
        assert(!version_asset_index_virtual("{\"virtual\":\"yes\"}", &virt));
        assert(!version_asset_index_virtual("{\"objects\":{}}", NULL));

        char vjson[1024];
        snprintf(vjson, sizeof(vjson),
            "{\"virtual\":true,\"objects\":{"
            "\"lang/en_US.lang\":{\"hash\":\"%s\",\"size\":4},"
            "\"sounds/a.ogg\":{\"hash\":\"b9993e364706816aba3e25717850c26c9cd0d89d\",\"size\":7}}}",
            sha);
        McVirtualAsset va[8];
        int nv = 0;
        assert(asset_index_virtual_entries_parse(vjson, va, 8, &nv, &virt));
        assert(virt && nv == 2);
        assert(strcmp(va[0].key, "lang/en_US.lang") == 0 &&
               strcmp(va[0].hash, sha) == 0 && va[0].size == 4);
        assert(strcmp(va[1].key, "sounds/a.ogg") == 0 && va[1].size == 7);
        assert(!asset_index_virtual_entries_parse(vjson, va, 1, &nv, &virt));
        assert(!asset_index_virtual_entries_parse(NULL, va, 8, &nv, &virt));
        const char *mjson =
            "{\"map_to_resources\":true,\"objects\":{"
            "\"streaming/where are we now.mus\":{\"hash\":\"b9993e364706816aba3e25717850c26c9cd0d89d\",\"size\":7}}}";
        assert(asset_index_virtual_entries_parse(mjson, va, 8, &nv, &virt));
        assert(virt && nv == 1);
        assert(strcmp(va[0].key, "streaming/where are we now.mus") == 0);
        assert(mc_asset_key_valid("lang/en_US.lang"));
        assert(mc_asset_key_valid("sounds/foo.ogg"));
        assert(!mc_asset_key_valid(NULL));
        assert(!mc_asset_key_valid(""));
        assert(!mc_asset_key_valid("/abs/file"));
        assert(!mc_asset_key_valid("../escape"));
        assert(!mc_asset_key_valid("a/../escape"));
        assert(!mc_asset_key_valid("a//b"));
        assert(!mc_asset_key_valid("a/"));
        assert(!mc_asset_key_valid("a\\b"));
        assert(!mc_asset_key_valid("a:b"));
        assert(mc_asset_key_valid("a b"));
        assert(mc_asset_key_valid("streaming/where are we now.mus"));
        assert(mc_asset_key_valid("sound3/random/wood click.ogg"));
        assert(!mc_asset_key_valid("./a"));
        assert(!mc_asset_key_valid("a b/../x"));
        const char *bad_keys[] = {
            "../escape", "/abs/file", "a/../../x", "a//b", "a\\b", "a:b",
            "./a", "a\tb"
        };
        for (size_t i = 0; i < sizeof(bad_keys) / sizeof(bad_keys[0]); i++) {
            char badv[512];
            snprintf(badv, sizeof(badv),
                     "{\"virtual\":true,\"objects\":{\"%s\":{\"hash\":\"%s\",\"size\":1}}}",
                     bad_keys[i], sha);
            assert(!asset_index_virtual_entries_parse(badv, va, 8, &nv, &virt));
        }
    }

    // Authoritative hardware-confirmed list, version status classification,
    // labels and one-line experimental warning.
    {
        static const char *const want_confirmed[] = {
            "26.4.1", "26.3", "1.16.5", "1.13.2",
            "1.14.2", "1.20.1", "1.20.4", "1.21.11",
            "24w03a", "1.20.5", "1.18.2", "1.19.4",
            "1.14 Pre-Release 3", "1.14.3-pre1", "26.1-snapshot-7",
            "26.1", "26.2", "1.12.2", "1.7.10", "1.6.4",
            "1.5.2", "1.4.7", "1.3.2", "1.2.5", "1.1", "1.0",
            "26.3-snapshot-1", "26.3-snapshot-2", "26.3-snapshot-3",
        };
        assert(MC_CONFIRMED_VERSION_COUNT ==
               sizeof(want_confirmed) / sizeof(want_confirmed[0]));
        for (size_t i = 0; i < MC_CONFIRMED_VERSION_COUNT; i++) {
            assert(strcmp(MC_CONFIRMED_VERSIONS[i], want_confirmed[i]) == 0);
            assert(mc_version_is_confirmed(want_confirmed[i]));
            assert(mc_version_status_for_id(want_confirmed[i], "release") ==
                   MC_VERSION_STATUS_CONFIRMED);
            assert(mc_version_status_for_id(want_confirmed[i], NULL) ==
                   MC_VERSION_STATUS_CONFIRMED);
        }
        assert(!mc_version_is_confirmed("26.4"));
        assert(!mc_version_is_confirmed("26.4.1-rc-4"));
        assert(!mc_version_is_confirmed("1.21.4"));
        assert(!mc_version_is_confirmed("1.14.4"));
        assert(!mc_version_is_confirmed(NULL));
        assert(!mc_version_is_confirmed(""));

        // Versions page hides snapshots by default; Square toggle shows all.
        assert(!mc_version_visible_for_ui("snapshot", false));
        assert(mc_version_visible_for_ui("snapshot", true));
        assert(mc_version_visible_for_ui("release", false));
        assert(mc_version_visible_for_ui("release", true));
        assert(mc_version_visible_for_ui("old_alpha", false));
        assert(mc_version_visible_for_ui(NULL, false));
        assert(mc_version_visible_for_ui(NULL, true));

        assert(strcmp(mc_version_status_label(MC_VERSION_STATUS_CONFIRMED),
                      "Confirmed") == 0);
        assert(strcmp(mc_version_status_label(MC_VERSION_STATUS_EXPERIMENTAL),
                      "Experimental") == 0);
        assert(strcmp(mc_version_status_label(
                          MC_VERSION_STATUS_NOT_SUPPORTED),
                      "Not supported yet") == 0);

        // Confirmed versions also map to their expected native families by id.
        struct PlanCase { const char *id; const char *type; McNativePlan plan; };
        static const PlanCase P[] = {
            {"26.4.1", "release", MC_NATIVE_MODERN_SDL},
            {"26.3", "release", MC_NATIVE_MODERN_SDL},
            {"1.16.5", "release", MC_NATIVE_LEGACY_322},
            {"1.13.2", "release", MC_NATIVE_GLFW_316},
            {"1.14.2", "release", MC_NATIVE_GLFW_321},
            {"1.20.1", "release", MC_NATIVE_GLFW_331},
            {"1.20.4", "release", MC_NATIVE_GLFW_332},
            {"1.21.11", "release", MC_NATIVE_GLFW_333},
            // Mapped but untested -> Experimental.
            {"1.13", "release", MC_NATIVE_GLFW_316},
            {"1.13-pre4", "snapshot", MC_NATIVE_GLFW_316},
            {"1.13.1", "release", MC_NATIVE_GLFW_316},
            {"1.14 Pre-Release 1", "snapshot", MC_NATIVE_GLFW_321},
            {"1.14 Pre-Release 5", "snapshot", MC_NATIVE_GLFW_316},
            {"1.14", "release", MC_NATIVE_GLFW_321},
            {"1.14.3-pre1", "snapshot", MC_NATIVE_GLFW_321},
            {"1.14.3-pre2", "snapshot", MC_NATIVE_LEGACY_322},
            {"1.14.4", "release", MC_NATIVE_LEGACY_322},
            {"1.15.2", "release", MC_NATIVE_LEGACY_322},
            {"1.16", "release", MC_NATIVE_LEGACY_322},
            {"1.17.1", "release", MC_NATIVE_LEGACY_322},
            {"1.18.2", "release", MC_NATIVE_LEGACY_322},
            {"1.19.4", "release", MC_NATIVE_GLFW_331},
            {"1.20.2", "release", MC_NATIVE_GLFW_332},
            {"1.20.5", "release", MC_NATIVE_GLFW_333},
            {"1.21.4", "release", MC_NATIVE_GLFW_333},
            {"1.21.11-rc1", "snapshot", MC_NATIVE_GLFW_333},
            {"19w02a", "snapshot", MC_NATIVE_GLFW_316},
            {"19w06a", "snapshot", MC_NATIVE_GLFW_321},
            {"19w34a", "snapshot", MC_NATIVE_LEGACY_322},
            {"18w30a", "snapshot", MC_NATIVE_GLFW_316},
            {"20w14infinite", "snapshot", MC_NATIVE_LEGACY_322},
            {"21w03a", "snapshot", MC_NATIVE_LEGACY_322},
            {"22w15a", "snapshot", MC_NATIVE_LEGACY_322},
            {"22w13oneblockatatime", "snapshot", MC_NATIVE_LEGACY_322},
            {"22w16a", "snapshot", MC_NATIVE_GLFW_331},
            {"23w13a_or_b", "snapshot", MC_NATIVE_GLFW_331},
            {"23w33a", "snapshot", MC_NATIVE_GLFW_331},
            {"23w35a", "snapshot", MC_NATIVE_GLFW_332},
            {"24w14potato", "snapshot", MC_NATIVE_GLFW_332},
            {"24w14a", "snapshot", MC_NATIVE_GLFW_333},
            {"24w18a", "snapshot", MC_NATIVE_GLFW_333},
            {"25w02a", "snapshot", MC_NATIVE_GLFW_333},
            {"25w14craftmine", "snapshot", MC_NATIVE_GLFW_333},
            {"25w42a", "snapshot", MC_NATIVE_GLFW_333},
            {"25w44a", "snapshot", MC_NATIVE_GLFW_333},
            {"26.1-snapshot-1", "snapshot", MC_NATIVE_GLFW_333},
            {"26.1-snapshot-7", "snapshot", MC_NATIVE_GLFW_333},
            {"26.1-snapshot-8", "snapshot", MC_NATIVE_GLFW_341},
            {"26.1-snapshot-11", "snapshot", MC_NATIVE_GLFW_341},
            {"26.1", "release", MC_NATIVE_GLFW_341},
            {"26.1.1", "release", MC_NATIVE_GLFW_341},
            {"26.1.2", "release", MC_NATIVE_GLFW_341},
            {"26w14a", "snapshot", MC_NATIVE_GLFW_341},
            {"26.2-snapshot-1", "snapshot", MC_NATIVE_GLFW_341},
            {"26.2-pre-1", "snapshot", MC_NATIVE_GLFW_341},
            {"26.2", "release", MC_NATIVE_GLFW_341},
            {"26.2.1", "release", MC_NATIVE_GLFW_341},
            {"26.3-snapshot-1", "snapshot", MC_NATIVE_GLFW_341},
            {"26.3-snapshot-2", "snapshot", MC_NATIVE_GLFW_341},
            {"26.3-snapshot-3", "snapshot", MC_NATIVE_GLFW_341},
            {"26.3-snapshot-4", "snapshot", MC_NATIVE_MODERN_SDL},
            {"26.3-snapshot-10", "snapshot", MC_NATIVE_MODERN_SDL},
            {"26.3-pre-1", "snapshot", MC_NATIVE_MODERN_SDL},
            {"26.3-rc-1", "snapshot", MC_NATIVE_MODERN_SDL},
            {"26.4", "release", MC_NATIVE_MODERN_SDL},
            {"26.4-pre-1", "snapshot", MC_NATIVE_MODERN_SDL},
            {"26.4.1-rc-4", "snapshot", MC_NATIVE_MODERN_SDL},
            {"3D Shareware v1.34", "snapshot", MC_NATIVE_GLFW_321},
            // Unsupported families -> Not supported yet.
            {"1.12.2", "release", MC_NATIVE_LWJGL2},
            {"1.7.10", "release", MC_NATIVE_LWJGL2},
            {"1.6.4", "release", MC_NATIVE_LWJGL2},
            {"1.8", "release", MC_NATIVE_LWJGL2},
            {"1.9.4", "release", MC_NATIVE_LWJGL2},
            {"1.10.2", "release", MC_NATIVE_LWJGL2},
            {"1.11.2", "release", MC_NATIVE_LWJGL2},
            {"1.12", "release", MC_NATIVE_LWJGL2},
            {"1.6.1", "release", MC_NATIVE_UNSUPPORTED_LWJGL2},
            {"1.6.2", "release", MC_NATIVE_UNSUPPORTED_LWJGL2},
            {"1.12.2-pre1", "snapshot", MC_NATIVE_UNSUPPORTED_LWJGL2},
            {"1.5.2", "release", MC_NATIVE_LWJGL2},
            {"1.5", "snapshot", MC_NATIVE_UNSUPPORTED_LWJGL2},
            {"b1.7.3", "old_beta", MC_NATIVE_UNSUPPORTED_LWJGL2},
            {"a1.2.6", "old_alpha", MC_NATIVE_UNSUPPORTED_LWJGL2},
            {"rd-132211", "old_alpha", MC_NATIVE_UNSUPPORTED_LWJGL2},
            {"13w16a", "snapshot", MC_NATIVE_UNSUPPORTED_LWJGL2},
            {"17w43a", "snapshot", MC_NATIVE_UNSUPPORTED_GLFW},
            {"18w01a", "snapshot", MC_NATIVE_UNSUPPORTED_GLFW},
            {"18w22c", "snapshot", MC_NATIVE_UNSUPPORTED_GLFW},
            {"1.13-pre1", "snapshot", MC_NATIVE_UNSUPPORTED_GLFW},
            {"1.13-pre2", "snapshot", MC_NATIVE_UNSUPPORTED_GLFW},
            {"1.13-pre3", "snapshot", MC_NATIVE_UNSUPPORTED_GLFW},
            {"25w43a", "snapshot", MC_NATIVE_UNSUPPORTED_GLFW},
            // Unknown/ambiguous/future IDs are never claimed as mapped.
            {"26.5", "release", MC_NATIVE_UNSUPPORTED_UNKNOWN},
            {"26.2.9", "release", MC_NATIVE_UNSUPPORTED_UNKNOWN},
            {"1.22", "release", MC_NATIVE_UNSUPPORTED_UNKNOWN},
            {"18w23a", "snapshot", MC_NATIVE_UNSUPPORTED_UNKNOWN},
            {"19w20a", "snapshot", MC_NATIVE_UNSUPPORTED_UNKNOWN},
            {"weird", "snapshot", MC_NATIVE_UNSUPPORTED_UNKNOWN},
        };
        for (size_t i = 0; i < sizeof(P) / sizeof(P[0]); i++) {
            assert(mc_version_id_plan_estimate(P[i].id, P[i].type) ==
                   P[i].plan);
            McVersionStatus st = mc_version_status_for_id(P[i].id, P[i].type);
            McVersionStatus want =
                mc_version_is_confirmed(P[i].id)
                    ? MC_VERSION_STATUS_CONFIRMED
                    : (mc_native_plan_supported(P[i].plan)
                           ? MC_VERSION_STATUS_EXPERIMENTAL
                           : MC_VERSION_STATUS_NOT_SUPPORTED);
            assert(st == want);
        }
        assert(mc_version_status_for_id(NULL, NULL) ==
               MC_VERSION_STATUS_NOT_SUPPORTED);
        assert(mc_version_status_for_id("", "release") ==
               MC_VERSION_STATUS_NOT_SUPPORTED);
        assert(mc_version_status_from_plan("1.20.1",
                                           MC_NATIVE_UNSUPPORTED_GLFW) ==
               MC_VERSION_STATUS_NOT_SUPPORTED);
        assert(mc_version_status_from_plan("1.14.4", MC_NATIVE_GLFW_333) ==
               MC_VERSION_STATUS_EXPERIMENTAL);
        assert(mc_version_status_from_plan("1.20.1", MC_NATIVE_GLFW_331) ==
               MC_VERSION_STATUS_CONFIRMED);

        // 26.1 and 26.2 are mapped to the GLFW 3.4.1 set and confirmed.
        char wmsg[192] = "stale";
        assert(mc_version_is_confirmed("26.1"));
        assert(mc_version_status_for_id("26.1", "release") ==
               MC_VERSION_STATUS_CONFIRMED);
        assert(!mc_version_experimental_warning("26.1", wmsg, sizeof(wmsg)));
        assert(wmsg[0] == '\0');
        strcpy(wmsg, "stale");
        assert(mc_version_is_confirmed("26.2"));
        assert(mc_version_status_for_id("26.2", "release") ==
               MC_VERSION_STATUS_CONFIRMED);
        assert(!mc_version_experimental_warning("26.2", wmsg, sizeof(wmsg)));
        assert(wmsg[0] == '\0');
        for (const char *id : {"26.3-snapshot-1", "26.3-snapshot-2",
                               "26.3-snapshot-3"}) {
            strcpy(wmsg, "stale");
            assert(mc_version_is_confirmed(id));
            assert(mc_version_status_for_id(id, "snapshot") ==
                   MC_VERSION_STATUS_CONFIRMED);
            assert(!mc_version_experimental_warning(id, wmsg, sizeof(wmsg)));
            assert(wmsg[0] == '\0');
        }
        // 26.1/26.2 snapshots and point releases remain Experimental.
        assert(!mc_version_is_confirmed("26.1-snapshot-11"));
        assert(mc_version_status_for_id("26.1-snapshot-11", "snapshot") ==
               MC_VERSION_STATUS_EXPERIMENTAL);
        assert(!mc_version_is_confirmed("26.2-snapshot-1"));
        assert(mc_version_status_for_id("26.2-snapshot-1", "snapshot") ==
               MC_VERSION_STATUS_EXPERIMENTAL);
        // Tested LWJGL 2 releases are Confirmed; sibling releases stay
        // Experimental until individually tested.
        for (const char *id : {"1.12.2", "1.7.10", "1.6.4", "1.5.2",
                               "1.4.7", "1.3.2", "1.2.5", "1.1", "1.0"}) {
            assert(mc_version_is_confirmed(id));
            assert(mc_version_status_for_id(id, "release") ==
                   MC_VERSION_STATUS_CONFIRMED);
            assert(!mc_version_experimental_warning(id, wmsg, sizeof(wmsg)));
        }
        assert(!mc_version_is_confirmed("1.5.1"));
        assert(mc_version_status_for_id("1.5.1", "release") ==
               MC_VERSION_STATUS_EXPERIMENTAL);
        assert(!mc_version_is_confirmed("1.8.9"));
        assert(mc_version_status_for_id("1.8.9", "release") ==
               MC_VERSION_STATUS_EXPERIMENTAL);
        assert(mc_version_experimental_warning("1.8.9", wmsg, sizeof(wmsg)));

        strcpy(wmsg, "stale");
        assert(mc_version_experimental_warning("1.21.4", wmsg,
                                               sizeof(wmsg)));
        assert(strncmp(wmsg, "Experimental:", 13) == 0);
        assert(strstr(wmsg, "1.21.4") != NULL);
        assert(strstr(wmsg, "not hardware-confirmed") != NULL);
        assert(strchr(wmsg, '\n') == NULL);
        assert(strlen(wmsg) < 150);
        strcpy(wmsg, "stale");
        assert(!mc_version_experimental_warning("1.20.1", wmsg,
                                                sizeof(wmsg)));
        assert(wmsg[0] == '\0');
        strcpy(wmsg, "stale");
        assert(!mc_version_experimental_warning("25w43a", wmsg,
                                                sizeof(wmsg)));
        assert(wmsg[0] == '\0');
        assert(!mc_version_experimental_warning(NULL, wmsg, sizeof(wmsg)));
        assert(!mc_version_experimental_warning("1.21.4", NULL, 0));
        assert(!mc_version_experimental_warning("1.21.4", wmsg, 0));
    }

    // LWJGL 3 plans follow the per-profile launch resolution; LWJGL 2 and
    // unsupported families stay on their existing fixed path.
    assert(mc_native_plan_uses_lwjgl3(MC_NATIVE_LEGACY_322));
    assert(mc_native_plan_uses_lwjgl3(MC_NATIVE_MODERN_SDL));
    assert(mc_native_plan_uses_lwjgl3(MC_NATIVE_GLFW_316));
    assert(mc_native_plan_uses_lwjgl3(MC_NATIVE_GLFW_321));
    assert(mc_native_plan_uses_lwjgl3(MC_NATIVE_GLFW_331));
    assert(mc_native_plan_uses_lwjgl3(MC_NATIVE_GLFW_332));
    assert(mc_native_plan_uses_lwjgl3(MC_NATIVE_GLFW_333));
    assert(mc_native_plan_uses_lwjgl3(MC_NATIVE_GLFW_341));
    assert(!mc_native_plan_uses_lwjgl3(MC_NATIVE_LWJGL2));
    assert(!mc_native_plan_uses_lwjgl3(MC_NATIVE_UNSUPPORTED_LWJGL2));
    assert(!mc_native_plan_uses_lwjgl3(MC_NATIVE_UNSUPPORTED_GLFW));
    assert(!mc_native_plan_uses_lwjgl3(MC_NATIVE_UNSUPPORTED_UNKNOWN));

    // The Resolution profile row is hidden for LWJGL 2/pre-1.6 versions
    // (plan estimate used by launcher_ui.h) and shown for LWJGL 3 versions.
    const char *const no_resolution[] = {
        "1.5.2", "1.4.7", "1.6.4", "1.7.10", "1.12.2",
    };
    for (size_t i = 0; i < sizeof(no_resolution) / sizeof(no_resolution[0]);
         i++) {
        assert(!mc_native_plan_uses_lwjgl3(
            mc_version_id_plan_estimate(no_resolution[i], NULL)));
    }
    const char *const has_resolution[] = {
        "1.13.2", "1.16.5", "1.20.1", "1.21.11", "26.1", "26.4.1",
    };
    for (size_t i = 0; i < sizeof(has_resolution) / sizeof(has_resolution[0]);
         i++) {
        assert(mc_native_plan_uses_lwjgl3(
            mc_version_id_plan_estimate(has_resolution[i], NULL)));
    }

    printf("mc_version_test OK\n");
    return 0;
}
