#include <cassert>
#include <cstdio>
#include <cstring>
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

    printf("mc_version_test OK\n");
    return 0;
}
