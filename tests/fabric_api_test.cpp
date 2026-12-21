#include "fabric_codec.h"
#include "http_policy.h"

#include <cassert>
#include <cstdio>
#include <cstring>

static void test_version_valid(void) {
    assert(fabric_api_version_valid("0.170.0+26.4.1", "26.4.1"));
    assert(fabric_api_version_valid("0.169.5+26.4.1", "26.4.1"));
    assert(fabric_api_version_valid("1.2.3+build", "build"));
    assert(fabric_api_version_valid("0.1+26.4.1", "26.4.1"));
    assert(!fabric_api_version_valid("0.170.0+26.4", "26.4.1"));
    assert(!fabric_api_version_valid("0.170.0+26.4.1", "26.4"));
    assert(!fabric_api_version_valid("0.170.0+26.4.1.0", "26.4.1"));
    assert(!fabric_api_version_valid("0.170.0+26.4.1+extra", "26.4.1"));
    assert(!fabric_api_version_valid("0.170.0+26.4.1", "26.4.1+extra"));
    assert(!fabric_api_version_valid(".0.170+26.4.1", "26.4.1"));
    assert(!fabric_api_version_valid("0.170.0++26.4.1", "26.4.1"));
    assert(!fabric_api_version_valid("0..1+26.4.1", "26.4.1"));
    assert(!fabric_api_version_valid("0.1.+26.4.1", "26.4.1"));
    assert(!fabric_api_version_valid("0.1-pre+26.4.1", "26.4.1"));
    assert(!fabric_api_version_valid("../x+26.4.1", "26.4.1"));
    assert(!fabric_api_version_valid("0.1/2+26.4.1", "26.4.1"));
    assert(!fabric_api_version_valid("0.1+../26.4.1", "26.4.1"));
    assert(!fabric_api_version_valid("", "26.4.1"));
    assert(!fabric_api_version_valid(NULL, "26.4.1"));
    assert(!fabric_api_version_valid("0.1+26.4.1", NULL));
    assert(!fabric_api_version_valid("0.1+26.4.1", ""));
    char longver[FABRIC_API_VERSION_MAX + 8];
    memset(longver, '1', sizeof(longver) - 1);
    longver[sizeof(longver) - 1] = '\0';
    assert(!fabric_api_version_valid(longver, "26.4.1"));
}

static void test_version_pick(void) {
    const char *meta =
        "<metadata><versioning><versions>"
        "<version>0.169.3+26.4</version>"
        "<version>0.170.0+26.3</version>"
        "<version>0.169.4+26.4.1</version>"
        "<version>0.92.13+1.20.1</version>"
        "<version>0.169.5+26.4.1</version>"
        "<version>0.170.0+26.4</version>"
        "<version>0.169.3+26.4.1</version>"
        "<version> 0.170.0+26.4.1 </version>"
        "<version>0.171.0-pre+26.4.1</version>"
        "</versions></versioning></metadata>";
    char v[FABRIC_API_VERSION_MAX];
    assert(fabric_api_version_pick(meta, "26.4.1", v, sizeof(v)));
    assert(strcmp(v, "0.170.0+26.4.1") == 0);
    // Order independence: reversed listing still selects max.
    const char *rev =
        "<metadata><versions>"
        "<version>0.170.0+26.4.1</version>"
        "<version>0.169.5+26.4.1</version>"
        "<version>0.169.4+26.4.1</version>"
        "</versions></metadata>";
    assert(fabric_api_version_pick(rev, "26.4.1", v, sizeof(v)));
    assert(strcmp(v, "0.170.0+26.4.1") == 0);
    // Numeric not lexical comparison.
    const char *num =
        "<versions><version>0.99.0+26.4.1</version>"
        "<version>0.100.0+26.4.1</version></versions>";
    assert(fabric_api_version_pick(num, "26.4.1", v, sizeof(v)));
    assert(strcmp(v, "0.100.0+26.4.1") == 0);
    // Huge components still order deterministically without overflow.
    const char *huge =
        "<versions><version>0.999999999999999999999999+26.4.1</version>"
        "<version>0.999999999999999999999998+26.4.1</version></versions>";
    assert(fabric_api_version_pick(huge, "26.4.1", v, sizeof(v)));
    assert(strcmp(v, "0.999999999999999999999999+26.4.1") == 0);
    // Exact MC suffix only; 26.4 must not match 26.4.1.
    const char *no_exact =
        "<versions><version>0.170.0+26.4</version>"
        "<version>0.171.0+26.4.2</version></versions>";
    assert(!fabric_api_version_pick(no_exact, "26.4.1", v, sizeof(v)));
    assert(v[0] == '\0');
    assert(!fabric_api_version_pick("not xml", "26.4.1", v, sizeof(v)));
    assert(!fabric_api_version_pick("<version>broken", "26.4.1", v, sizeof(v)));
    assert(!fabric_api_version_pick(NULL, "26.4.1", v, sizeof(v)));
    assert(!fabric_api_version_pick(meta, NULL, v, sizeof(v)));
    assert(!fabric_api_version_pick(meta, "26.4.1", v, 8));
    assert(!fabric_api_version_pick(meta, "26.4.1", NULL, sizeof(v)));
    // Missing trailing zero components compare equal (0.1 == 0.1.0), and
    // non-zero longer version wins.
    const char *longer =
        "<versions><version>0.1+26.4.1</version>"
        "<version>0.1.0+26.4.1</version>"
        "<version>0.1.1+26.4.1</version></versions>";
    assert(fabric_api_version_pick(longer, "26.4.1", v, sizeof(v)));
    assert(strcmp(v, "0.1.1+26.4.1") == 0);
}

static void test_urls_and_names(void) {
    char jar[512], sha[512], name[128];
    assert(http_url_fabric_allowed(FABRIC_API_METADATA_URL));
    assert(strcmp(FABRIC_API_METADATA_URL,
                  "https://maven.fabricmc.net/net/fabricmc/fabric-api/"
                  "fabric-api/maven-metadata.xml") == 0);
    assert(fabric_api_urls("0.170.0+26.4.1", jar, sizeof(jar), sha, sizeof(sha)));
    assert(strcmp(jar,
                  "https://maven.fabricmc.net/net/fabricmc/fabric-api/fabric-api/"
                  "0.170.0+26.4.1/fabric-api-0.170.0+26.4.1.jar") == 0);
    assert(strcmp(sha,
                  "https://maven.fabricmc.net/net/fabricmc/fabric-api/fabric-api/"
                  "0.170.0+26.4.1/fabric-api-0.170.0+26.4.1.jar.sha1") == 0);
    assert(http_url_download_allowed(jar));
    assert(http_url_download_allowed(sha));
    assert(fabric_api_mod_filename("0.170.0+26.4.1", name, sizeof(name)));
    assert(strcmp(name, "fabric-api-0.170.0+26.4.1.jar") == 0);
    assert(!fabric_api_urls("../evil+26.4.1", jar, sizeof(jar), sha, sizeof(sha)));
    assert(!fabric_api_urls("0.170.0+26.4.1", jar, 16, sha, sizeof(sha)));
    assert(!fabric_api_urls("0.170.0+26.4.1", jar, sizeof(jar), sha, 8));
    assert(!fabric_api_urls(NULL, jar, sizeof(jar), sha, sizeof(sha)));
    assert(!fabric_api_mod_filename("a/b+26.4.1", name, sizeof(name)));
    assert(!fabric_api_mod_filename("0.170.0+26.4.1", name, 12));
    assert(!fabric_api_mod_filename(NULL, name, sizeof(name)));

    assert(fabric_api_is_api_jar_name("fabric-api-0.170.0+26.4.1.jar"));
    assert(!fabric_api_is_api_jar_name("fabric-api-.jar"));
    assert(!fabric_api_is_api_jar_name("fabric-api-0.170.0+26.4.1.jar.part"));
    assert(!fabric_api_is_api_jar_name("sodium.jar"));
    assert(!fabric_api_is_api_jar_name("fabric-api-notes.txt"));
    assert(!fabric_api_is_api_jar_name("dir/fabric-api-1+26.4.1.jar"));
    assert(!fabric_api_is_api_jar_name(NULL));
}

int main(void) {
    test_version_valid();
    test_version_pick();
    test_urls_and_names();
    printf("fabric_api self-check OK\n");
    return 0;
}
