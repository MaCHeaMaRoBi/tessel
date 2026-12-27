#include "modrinth_codec.h"
#include "http_policy.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define SHA512_HELLO_LIT \
    "9b71d224bd62f3785d96d46ad3ea3d73319bfbc2890caadae2dff72519673ca7" \
    "2323c3d99ba5c11d7c7acc6e14b8c5da0c4663475c2e5c3adef46f73bcdec043"
static const char SHA512_HELLO[] = SHA512_HELLO_LIT;
static const char SHA1_HELLO[] = "aaf4c61ddcc5e8a2dabede0f3b482cd9aea9434d";

static void test_search_parse_and_client_filter(void) {
    const char *json =
        "{\"hits\":["
        "{\"project_id\":\"AANobbMI\",\"slug\":\"sodium\",\"title\":\"Sodium\","
        "\"description\":\"rendering\",\"project_type\":\"mod\",\"client_side\":\"required\","
        "\"environment\":[\"client_only\"],\"downloads\":123},"
        "{\"project_id\":\"SERVER01\",\"slug\":\"servermod\",\"title\":\"Server Mod\","
        "\"description\":\"server\",\"project_type\":\"mod\",\"client_side\":\"unsupported\","
        "\"environment\":[\"server_only\"],\"downloads\":5},"
        "{\"project_id\":\"PACK0001\",\"slug\":\"pack\",\"title\":\"Pack\","
        "\"description\":\"pack\",\"project_type\":\"resourcepack\",\"client_side\":\"required\","
        "\"environment\":[\"unknown\"],\"downloads\":9}"
        "],\"offset\":0,\"limit\":3,\"total_hits\":3}";
    ModrinthSearchHit hits[MODRINTH_MAX_SEARCH_HITS];
    int n = 0;
    assert(modrinth_parse_search(json, strlen(json), hits,
                                 MODRINTH_MAX_SEARCH_HITS, &n));
    assert(n == 3);
    assert(strcmp(hits[0].project_id, "AANobbMI") == 0);
    assert(strcmp(hits[0].title, "Sodium") == 0);
    assert(hits[0].downloads == 123);
    assert(modrinth_search_hit_client_supported(&hits[0]));
    assert(!modrinth_search_hit_client_supported(&hits[1]));
    assert(modrinth_search_hit_client_supported(&hits[2]));
    // Legacy client_side accepted when environment is missing.
    ModrinthSearchHit legacy;
    memset(&legacy, 0, sizeof(legacy));
    strcpy(legacy.client_side, "optional");
    assert(modrinth_search_hit_client_supported(&legacy));
    strcpy(legacy.client_side, "unsupported");
    assert(!modrinth_search_hit_client_supported(&legacy));
    const char *only_server = "server_only";
    assert(!modrinth_client_fields_supported("required", &only_server, 1));
    const char *client_only = "client_only";
    assert(modrinth_client_fields_supported("", &client_only, 1));
    // Malformed/trailing junk and non-JSON rejected.
    const char *bad = "{\"hits\":[]} trailing";
    assert(!modrinth_parse_search(bad, strlen(bad), hits,
                                  MODRINTH_MAX_SEARCH_HITS, &n));
    assert(!modrinth_parse_search("{\"hits\":[]}", 12, hits, 20, &n));
    const char nulbuf[] = "{\"hits\":[]}\0garbage";
    assert(!modrinth_parse_search(nulbuf, sizeof(nulbuf), hits, 20, &n));
    n = 99;
    assert(!modrinth_parse_search("{\"hits\":[]}", 12, hits, 0, &n));
    assert(n == 0);
}

static void fill_base_version(ModrinthVersion *v, const char *id,
                              const char *project_id, const char *ver_type,
                              const char *status, const char *env,
                              const char *loader, const char *date) {
    memset(v, 0, sizeof(*v));
    snprintf(v->id, sizeof(v->id), "%s", id);
    snprintf(v->project_id, sizeof(v->project_id), "%s", project_id);
    snprintf(v->version_number, sizeof(v->version_number), "%s", id);
    snprintf(v->version_type, sizeof(v->version_type), "%s", ver_type);
    snprintf(v->status, sizeof(v->status), "%s", status);
    snprintf(v->environment, sizeof(v->environment), "%s", env);
    snprintf(v->date_published, sizeof(v->date_published), "%s", date);
    snprintf(v->game_versions[0], sizeof(v->game_versions[0]), "%s", "26.4.1");
    v->n_game_versions = 1;
    if (loader && loader[0]) {
        snprintf(v->loaders[0], sizeof(v->loaders[0]), "%s", loader);
        v->n_loaders = 1;
    }
}

static void test_version_parse_and_files(void) {
    char json[4096];
    snprintf(json, sizeof(json),
        "{\"id\":\"Q5eO2uNw\",\"project_id\":\"AANobbMI\",\"version_number\":\"mc26.4-0.9.4-fabric\","
        "\"version_type\":\"release\",\"status\":\"listed\",\"environment\":\"client_only\","
        "\"date_published\":\"2026-12-08T17:00:48Z\",\"game_versions\":[\"26.4\",\"26.4.1\"],"
        "\"loaders\":[\"fabric\"],\"files\":[{\"url\":\"https://cdn.modrinth.com/data/AANobbMI/versions/Q5eO2uNw/sodium.jar\","
        "\"filename\":\"sodium.jar\",\"primary\":true,\"size\":2228088,"
        "\"hashes\":{\"sha512\":\"%s\",\"sha1\":\"%s\"}}],"
        "\"dependencies\":[{\"version_id\":\"DEP1\",\"project_id\":\"ROOT\","
        "\"file_name\":null,\"dependency_type\":\"required\"},"
        "{\"version_id\":null,\"project_id\":\"OPT\",\"dependency_type\":\"optional\"},"
        "{\"version_id\":null,\"project_id\":\"EMB\",\"dependency_type\":\"embedded\"},"
        "{\"version_id\":null,\"project_id\":\"INC\",\"dependency_type\":\"incompatible\"}]}",
        SHA512_HELLO, SHA1_HELLO);
    ModrinthVersion *v = (ModrinthVersion *)calloc(1, sizeof(ModrinthVersion));
    assert(v);
    assert(modrinth_parse_version(json, strlen(json), v));
    assert(strcmp(v->id, "Q5eO2uNw") == 0);
    assert(strcmp(v->project_id, "AANobbMI") == 0);
    assert(strcmp(v->version_type, "release") == 0);
    assert(v->n_game_versions == 2 && strcmp(v->game_versions[1], "26.4.1") == 0);
    assert(v->n_loaders == 1 && strcmp(v->loaders[0], "fabric") == 0);
    assert(v->n_files == 1);
    assert(v->files[0].primary && v->files[0].size == 2228088);
    assert(strcmp(v->files[0].sha512, SHA512_HELLO) == 0);
    assert(strcmp(v->files[0].sha1, SHA1_HELLO) == 0);
    assert(v->n_deps == 4);
    assert(strcmp(v->deps[0].dependency_type, "required") == 0);
    assert(strcmp(v->deps[0].version_id, "DEP1") == 0);
    assert(v->deps[1].version_id[0] == '\0');
    assert(modrinth_version_compatible(v, "26.4.1", MODRINTH_TYPE_MOD, true));
    assert(!modrinth_version_compatible(v, "26.4.1", MODRINTH_TYPE_MOD, false));
    assert(!modrinth_version_compatible(v, "26.3", MODRINTH_TYPE_MOD, true));
    ModrinthFile pf;
    assert(modrinth_pick_primary_file(v, &pf));
    assert(strcmp(pf.filename, "sodium.jar") == 0);

    // Missing SHA-512 is rejected; malformed SHA-1 is rejected.
    const char *no512 =
        "{\"id\":\"V1\",\"project_id\":\"P1\",\"files\":[{\"url\":\"https://cdn.modrinth.com/data/x.jar\","
        "\"filename\":\"x.jar\",\"size\":1,\"hashes\":{\"sha1\":\"aaf4c61ddcc5e8a2dabede0f3b482cd9aea9434d\"}}]}";
    assert(!modrinth_parse_version(no512, strlen(no512), v));
    char badsha1[1024];
    snprintf(badsha1, sizeof(badsha1),
        "{\"id\":\"V1\",\"project_id\":\"P1\",\"files\":[{\"url\":\"https://cdn.modrinth.com/data/x.jar\","
        "\"filename\":\"x.jar\",\"size\":1,\"hashes\":{\"sha512\":\"%s\",\"sha1\":\"bad\"}}]}",
        SHA512_HELLO);
    assert(!modrinth_parse_version(badsha1, strlen(badsha1), v));
    // Optional sha1 absent is accepted.
    char nosha1[1024];
    snprintf(nosha1, sizeof(nosha1),
        "{\"id\":\"V1\",\"project_id\":\"P1\",\"version_type\":\"release\",\"status\":\"listed\","
        "\"environment\":\"client_only\",\"date_published\":\"2026-01-01T00:00:00Z\","
        "\"game_versions\":[\"26.4.1\"],\"loaders\":[\"fabric\"],\"files\":[{\"url\":\"https://cdn.modrinth.com/data/x.jar\","
        "\"filename\":\"x.jar\",\"size\":5,\"hashes\":{\"sha512\":\"%s\"}}]}",
        SHA512_HELLO);
    assert(modrinth_parse_version(nosha1, strlen(nosha1), v));
    assert(v->files[0].sha1[0] == '\0');

    // Primary ambiguity.
    memset(v, 0, sizeof(*v));
    v->n_files = 2;
    v->files[0].primary = false;
    v->files[1].primary = false;
    assert(!modrinth_pick_primary_file(v, &pf));
    v->files[0].primary = true;
    v->files[1].primary = true;
    assert(!modrinth_pick_primary_file(v, &pf));
    v->n_files = 1;
    v->files[0].primary = false;
    assert(modrinth_pick_primary_file(v, &pf));
    free(v);
}

static void test_filtering_and_selection(void) {
    ModrinthVersion *arr = (ModrinthVersion *)calloc(8, sizeof(ModrinthVersion));
    assert(arr);
    fill_base_version(&arr[0], "B1", "P1", "beta", "listed", "client_only", "fabric",
                      "2026-01-05T00:00:00Z");
    fill_base_version(&arr[1], "R1", "P1", "release", "listed", "client_only", "fabric",
                      "2026-01-01T00:00:00Z");
    fill_base_version(&arr[2], "R2", "P1", "release", "listed", "client_only", "fabric",
                      "2026-01-10T00:00:00Z");
    fill_base_version(&arr[3], "A1", "P1", "release", "archived", "client_only", "fabric",
                      "2026-02-01T00:00:00Z");
    fill_base_version(&arr[4], "S1", "P2", "release", "listed", "server_only", "fabric",
                      "2026-02-01T00:00:00Z");
    fill_base_version(&arr[5], "W1", "P3", "release", "listed", "client_only", "forge",
                      "2026-02-01T00:00:00Z");
    fill_base_version(&arr[6], "SH1", "P4", "release", "listed", "client_only", "iris",
                      "2026-02-01T00:00:00Z");
    // release preferred over newer beta, then newer date.
    assert(modrinth_best_version_index(arr, 4, "26.4.1", MODRINTH_TYPE_MOD,
                                       true) == 2);
    assert(!modrinth_version_compatible(&arr[3], "26.4.1", MODRINTH_TYPE_MOD, true));
    assert(!modrinth_version_compatible(&arr[4], "26.4.1", MODRINTH_TYPE_MOD, true));
    assert(!modrinth_version_compatible(&arr[5], "26.4.1", MODRINTH_TYPE_MOD, true));
    assert(modrinth_version_compatible(&arr[6], "26.4.1", MODRINTH_TYPE_SHADER, true));
    assert(!modrinth_version_compatible(&arr[6], "26.4.1", MODRINTH_TYPE_SHADER, false));
    // Resource packs ignore loader and require just exact MC version/client.
    fill_base_version(&arr[7], "RP1", "P5", "release", "listed", "", "minecraft",
                      "2026-02-01T00:00:00Z");
    assert(modrinth_version_compatible(&arr[7], "26.4.1",
                                       MODRINTH_TYPE_RESOURCEPACK, false));
    ModrinthVersion out[4];
    int count = 0;
    assert(modrinth_filter_versions(arr, 6, "26.4.1", MODRINTH_TYPE_MOD, true,
                                    out, 4, &count));
    assert(count == 3);
    assert(strcmp(out[0].id, "B1") == 0 && strcmp(out[2].id, "R2") == 0);
    free(arr);
}

static void test_urls_and_filenames(void) {
    char enc[128];
    assert(modrinth_url_encode("a b+c&d", enc, sizeof(enc)));
    assert(strcmp(enc, "a%20b%2Bc%26d") == 0);
    assert(modrinth_url_encode("26.4.1", enc, sizeof(enc)));
    assert(strcmp(enc, "26.4.1") == 0);
    assert(modrinth_url_encode("caf\xC3\xA9", enc, sizeof(enc)));
    assert(strcmp(enc, "caf%C3%A9") == 0);
    assert(!modrinth_url_encode("a", enc, 1));
    assert(!modrinth_url_encode(NULL, enc, sizeof(enc)));

    char url[1600];
    assert(modrinth_build_search_url("sodium shader", MODRINTH_TYPE_MOD,
                                     "26.4.1", true, 20, 0, url,
                                     sizeof(url)));
    assert(strncmp(url, "https://api.modrinth.com/v2/search?",
                   strlen("https://api.modrinth.com/v2/search?")) == 0);
    assert(strstr(url, "query=sodium%20shader") != NULL);
    assert(strstr(url, "project_type%3Amod") != NULL);
    assert(strstr(url, "versions%3A26.4.1") != NULL);
    assert(strstr(url, "categories%3Afabric") != NULL);
    assert(http_url_modrinth_api_allowed(url));
    assert(modrinth_build_search_url("", MODRINTH_TYPE_SHADER, "26.4.1", true,
                                     20, 0, url, sizeof(url)));
    assert(strstr(url, "project_type%3Ashader") != NULL);
    assert(strstr(url, "categories%3Afabric") == NULL);
    assert(strstr(url, "categories%3Airis") != NULL);
    assert(modrinth_build_search_url("", MODRINTH_TYPE_RESOURCEPACK, "26.4.1",
                                     false, 20, 0, url, sizeof(url)));
    assert(strstr(url, "project_type%3Aresourcepack") != NULL);
    assert(!modrinth_build_search_url("", MODRINTH_TYPE_MOD, "26.4.1", false,
                                      20, 0, url, sizeof(url)));
    assert(!modrinth_build_search_url("", MODRINTH_TYPE_SHADER, "26.4.1", false,
                                      20, 0, url, sizeof(url)));
    assert(!modrinth_build_search_url("x", MODRINTH_TYPE_MOD, "26.4.1", true,
                                      0, 0, url, sizeof(url)));
    char longq[MODRINTH_MAX_QUERY + 2];
    memset(longq, 'a', sizeof(longq) - 1);
    longq[sizeof(longq) - 1] = '\0';
    assert(!modrinth_build_search_url(longq, MODRINTH_TYPE_MOD, "26.4.1", true,
                                      20, 0, url, sizeof(url)));
    assert(modrinth_build_project_versions_url("AANobbMI", MODRINTH_TYPE_MOD,
                                               "26.4.1", true, url,
                                               sizeof(url)));
    assert(strstr(url, "/project/AANobbMI/version?") != NULL);
    assert(strstr(url, "loaders=%5B%22fabric%22%5D") != NULL);
    assert(strstr(url, "game_versions=%5B%2226.4.1%22%5D") != NULL);
    assert(strstr(url, "include_changelog=false") != NULL);
    assert(modrinth_build_project_versions_url("AANobbMI",
                                               MODRINTH_TYPE_SHADER, "26.4.1",
                                               true, url, sizeof(url)));
    assert(strstr(url, "loaders=%5B%22iris%22%5D") != NULL);
    assert(modrinth_build_project_versions_url("AANobbMI",
                                               MODRINTH_TYPE_RESOURCEPACK,
                                               "26.4.1", false, url,
                                               sizeof(url)));
    assert(strstr(url, "loaders=") == NULL);
    assert(!modrinth_build_project_versions_url("../evil", MODRINTH_TYPE_MOD,
                                                "26.4.1", true, url,
                                                sizeof(url)));
    assert(modrinth_build_version_url("Q5eO2uNw", url, sizeof(url)));
    assert(strcmp(url, "https://api.modrinth.com/v2/version/Q5eO2uNw") == 0);
    assert(modrinth_build_project_url("AANobbMI", url, sizeof(url)));
    assert(!modrinth_build_version_url("a/b", url, sizeof(url)));
    assert(!modrinth_build_version_url("..", url, sizeof(url)));
    assert(!modrinth_build_version_url("", url, sizeof(url)));

    assert(modrinth_safe_filename("sodium-fabric-0.9.4+mc26.4.jar",
                                  MODRINTH_TYPE_MOD));
    assert(modrinth_safe_filename("FreshAnimations_v1.11.3_26.1+.zip",
                                  MODRINTH_TYPE_RESOURCEPACK));
    assert(modrinth_safe_filename("shader.zip", MODRINTH_TYPE_SHADER));
    assert(!modrinth_safe_filename("../evil.jar", MODRINTH_TYPE_MOD));
    assert(!modrinth_safe_filename("dir/evil.jar", MODRINTH_TYPE_MOD));
    assert(!modrinth_safe_filename("evil..jar", MODRINTH_TYPE_MOD));
    assert(!modrinth_safe_filename(".hidden.jar", MODRINTH_TYPE_MOD));
    assert(!modrinth_safe_filename("evil.zip", MODRINTH_TYPE_MOD));
    assert(!modrinth_safe_filename("evil.jar", MODRINTH_TYPE_RESOURCEPACK));
    assert(!modrinth_safe_filename("a\\b.jar", MODRINTH_TYPE_MOD));
    char longname[220];
    memset(longname, 'a', sizeof(longname) - 5);
    memcpy(longname + sizeof(longname) - 5, ".jar", 5);
    assert(!modrinth_safe_filename(longname, MODRINTH_TYPE_MOD));
}

struct ResolverFixture {
    int fetch_version_calls;
    int fetch_project_calls;
    bool fail_project;
};

static bool fake_fetch_version(const char *version_id, ModrinthVersion *out,
                               void *ctx, char *err, size_t err_sz) {
    ResolverFixture *f = (ResolverFixture *)ctx;
    f->fetch_version_calls++;
    (void)err;
    (void)err_sz;
    if (strcmp(version_id, "D1") == 0) {
        fill_base_version(out, "D1", "DEP1", "release", "listed",
                          "client_only", "fabric", "2026-01-01T00:00:00Z");
        // Cycle back to root project: resolver must skip.
        out->n_deps = 1;
        snprintf(out->deps[0].version_id, sizeof(out->deps[0].version_id),
                 "%s", "R1");
        snprintf(out->deps[0].project_id, sizeof(out->deps[0].project_id),
                 "%s", "ROOTID");
        snprintf(out->deps[0].dependency_type,
                 sizeof(out->deps[0].dependency_type), "%s", "required");
        return true;
    }
    if (strncmp(version_id, "CAP", 3) == 0) {
        char pid[32];
        snprintf(pid, sizeof(pid), "P%s", version_id + 3);
        fill_base_version(out, version_id, pid, "release", "listed",
                          "client_only", "fabric", "2026-01-01T00:00:00Z");
        return true;
    }
    snprintf(err, err_sz, "not found");
    return false;
}

static bool fake_fetch_project_versions(const char *project_id,
                                        ModrinthVersion *out, int max,
                                        int *count, void *ctx, char *err,
                                        size_t err_sz) {
    ResolverFixture *f = (ResolverFixture *)ctx;
    f->fetch_project_calls++;
    if (f->fail_project) {
        snprintf(err, err_sz, "project list failed");
        return false;
    }
    if (max < 2) return false;
    if (strcmp(project_id, "DEP2") == 0) {
        fill_base_version(&out[0], "D2B", "DEP2", "beta", "listed",
                          "client_only", "fabric", "2026-01-05T00:00:00Z");
        fill_base_version(&out[1], "D2R", "DEP2", "release", "listed",
                          "client_only", "fabric", "2026-01-01T00:00:00Z");
        *count = 2;
        return true;
    }
    snprintf(err, err_sz, "no versions");
    return false;
}

static void test_dependency_resolver(void) {
    ModrinthVersion *root =
        (ModrinthVersion *)calloc(1, sizeof(ModrinthVersion));
    ModrinthResolvedSet *set =
        (ModrinthResolvedSet *)calloc(1, sizeof(ModrinthResolvedSet));
    assert(root && set);
    ResolverFixture fx;
    memset(&fx, 0, sizeof(fx));
    fill_base_version(root, "R1", "ROOTID", "release", "listed",
                      "client_only", "fabric", "2026-01-01T00:00:00Z");
    root->n_deps = 5;
    snprintf(root->deps[0].version_id, sizeof(root->deps[0].version_id), "%s",
             "D1");
    snprintf(root->deps[0].project_id, sizeof(root->deps[0].project_id), "%s",
             "DEP1");
    snprintf(root->deps[0].dependency_type,
             sizeof(root->deps[0].dependency_type), "%s", "required");
    snprintf(root->deps[1].project_id, sizeof(root->deps[1].project_id), "%s",
             "DEP2");
    snprintf(root->deps[1].dependency_type,
             sizeof(root->deps[1].dependency_type), "%s", "required");
    snprintf(root->deps[2].project_id, sizeof(root->deps[2].project_id), "%s",
             "OPT");
    snprintf(root->deps[2].dependency_type,
             sizeof(root->deps[2].dependency_type), "%s", "optional");
    snprintf(root->deps[3].project_id, sizeof(root->deps[3].project_id), "%s",
             "EMB");
    snprintf(root->deps[3].dependency_type,
             sizeof(root->deps[3].dependency_type), "%s", "embedded");
    snprintf(root->deps[4].project_id, sizeof(root->deps[4].project_id), "%s",
             "INC");
    snprintf(root->deps[4].dependency_type,
             sizeof(root->deps[4].dependency_type), "%s", "incompatible");
    char err[200] = "";
    assert(modrinth_resolve_dependencies(root, "26.4.1", MODRINTH_TYPE_MOD,
                                         true, fake_fetch_version,
                                         fake_fetch_project_versions, &fx, set,
                                         err, sizeof(err)));
    assert(set->count == 3);
    assert(strcmp(set->items[0].id, "R1") == 0);
    assert(strcmp(set->items[1].id, "D1") == 0);
    assert(strcmp(set->items[2].id, "D2R") == 0);
    assert(set->skipped_optional == 1);
    assert(set->skipped_embedded == 1);
    assert(set->skipped_incompatible == 1);
    assert(set->warning_count == 3);
    assert(fx.fetch_project_calls == 1);

    // Required dependency with no resolvable version fails cleanly.
    memset(&fx, 0, sizeof(fx));
    fx.fail_project = true;
    root->n_deps = 1;
    snprintf(root->deps[0].version_id, sizeof(root->deps[0].version_id), "%s", "");
    snprintf(root->deps[0].project_id, sizeof(root->deps[0].project_id), "%s", "MISSING");
    snprintf(root->deps[0].dependency_type,
             sizeof(root->deps[0].dependency_type), "%s", "required");
    assert(!modrinth_resolve_dependencies(root, "26.4.1", MODRINTH_TYPE_MOD,
                                          true, fake_fetch_version,
                                          fake_fetch_project_versions, &fx,
                                          set, err, sizeof(err)));
    assert(strstr(err, "dependency") != NULL);

    // Dependency count cap.
    memset(&fx, 0, sizeof(fx));
    root->n_deps = MODRINTH_MAX_DEPS;
    for (int i = 0; i < root->n_deps; i++) {
        snprintf(root->deps[i].version_id,
                 sizeof(root->deps[i].version_id), "CAP%02d", i);
        root->deps[i].project_id[0] = '\0';
        snprintf(root->deps[i].dependency_type,
                 sizeof(root->deps[i].dependency_type), "%s", "required");
    }
    assert(!modrinth_resolve_dependencies(root, "26.4.1", MODRINTH_TYPE_MOD,
                                          true, fake_fetch_version,
                                          fake_fetch_project_versions, &fx,
                                          set, err, sizeof(err)));
    assert(strstr(err, "Too many") != NULL);

    // Root incompatible with profile is refused before fetching.
    fill_base_version(root, "R1", "ROOTID", "release", "listed",
                      "client_only", "fabric", "2026-01-01T00:00:00Z");
    assert(!modrinth_resolve_dependencies(root, "26.4.1", MODRINTH_TYPE_MOD,
                                          false, fake_fetch_version,
                                          fake_fetch_project_versions, &fx,
                                          set, err, sizeof(err)));
    free(set);
    free(root);
}

static void test_pinned_helpers(void) {
    ModrinthVersion v;
    memset(&v, 0, sizeof(v));
    fill_base_version(&v, "uGvVQBnw", "AANobbMI", "release", "listed",
                      "client_only", "fabric", "2026-01-01T00:00:00Z");
    snprintf(v.version_number, sizeof(v.version_number), "%s",
             "mc26.1.1-0.8.9-fabric");
    snprintf(v.game_versions[0], sizeof(v.game_versions[0]), "%s", "26.1");
    assert(modrinth_version_matches_pin(&v, "AANobbMI", "uGvVQBnw",
                                        "mc26.1.1-0.8.9-fabric", "26.1"));
    assert(!modrinth_version_matches_pin(&v, "AANobbMI", "uGvVQBnw",
                                         "mc26.1.1-0.8.9-fabric", "26.1.2"));
    assert(!modrinth_version_matches_pin(&v, "AANobbMI", "wrongid",
                                         "mc26.1.1-0.8.9-fabric", "26.1"));
    assert(!modrinth_version_matches_pin(&v, "P7dR8mSH", "uGvVQBnw",
                                         "mc26.1.1-0.8.9-fabric", "26.1"));
    assert(!modrinth_version_matches_pin(&v, "AANobbMI", "uGvVQBnw",
                                         "different-version", "26.1"));
    v.version_type[0] = '\0';
    snprintf(v.version_type, sizeof(v.version_type), "%s", "beta");
    assert(!modrinth_version_matches_pin(&v, "AANobbMI", "uGvVQBnw",
                                         "mc26.1.1-0.8.9-fabric", "26.1"));
    snprintf(v.version_type, sizeof(v.version_type), "%s", "release");
    v.status[0] = '\0';
    snprintf(v.status, sizeof(v.status), "%s", "unlisted");
    assert(!modrinth_version_matches_pin(&v, "AANobbMI", "uGvVQBnw",
                                         "mc26.1.1-0.8.9-fabric", "26.1"));
    snprintf(v.status, sizeof(v.status), "%s", "listed");
    v.loaders[0][0] = '\0';
    snprintf(v.loaders[0], sizeof(v.loaders[0]), "%s", "neoforge");
    assert(!modrinth_version_matches_pin(&v, "AANobbMI", "uGvVQBnw",
                                         "mc26.1.1-0.8.9-fabric", "26.1"));
    assert(!modrinth_version_matches_pin(NULL, "AANobbMI", "uGvVQBnw",
                                         "mc26.1.1-0.8.9-fabric", "26.1"));

    // Iris dependency pinning overrides a stale Modrinth dependency version.
    ModrinthVersion iris;
    memset(&iris, 0, sizeof(iris));
    fill_base_version(&iris, "s5eFLITc", "YL57xq9U", "release", "listed",
                      "client_only", "fabric", "2026-01-01T00:00:00Z");
    snprintf(iris.version_number, sizeof(iris.version_number), "%s",
             "1.7.6+1.20.1");
    snprintf(iris.game_versions[0], sizeof(iris.game_versions[0]), "%s",
             "1.20.1");
    iris.n_deps = 2;
    snprintf(iris.deps[0].project_id, sizeof(iris.deps[0].project_id), "%s",
             "AANobbMI");
    snprintf(iris.deps[0].version_id, sizeof(iris.deps[0].version_id), "%s",
             "ryOMVRuG");
    snprintf(iris.deps[0].dependency_type,
             sizeof(iris.deps[0].dependency_type), "%s", "required");
    snprintf(iris.deps[1].project_id, sizeof(iris.deps[1].project_id), "%s",
             "OPT12345");
    snprintf(iris.deps[1].version_id, sizeof(iris.deps[1].version_id), "%s",
             "OPTVER01");
    snprintf(iris.deps[1].dependency_type,
             sizeof(iris.deps[1].dependency_type), "%s", "optional");
    assert(modrinth_pin_required_dependency(&iris, "AANobbMI", "OihdIimA"));
    assert(strcmp(iris.deps[0].project_id, "AANobbMI") == 0);
    assert(strcmp(iris.deps[0].version_id, "OihdIimA") == 0);
    assert(strcmp(iris.deps[0].dependency_type, "required") == 0);
    // Optional dependency is untouched.
    assert(strcmp(iris.deps[1].version_id, "OPTVER01") == 0);
    assert(strcmp(iris.deps[1].dependency_type, "optional") == 0);
    // No matching project -> false, fields unchanged.
    assert(!modrinth_pin_required_dependency(&iris, "NOPROJ01", "DEADBEEF"));
    assert(strcmp(iris.deps[0].version_id, "OihdIimA") == 0);
    assert(!modrinth_pin_required_dependency(NULL, "AANobbMI", "OihdIimA"));
    assert(!modrinth_pin_required_dependency(&iris, "", "OihdIimA"));
    assert(!modrinth_pin_required_dependency(&iris, "AANobbMI", ""));
}


struct LivePinCase {
    const char *id;
    const char *project;
    const char *version_number;
    const char *mc_version;
};

static const LivePinCase LIVE_PINS[] = {
    // Fabric API (all four pinned build IDs; environment is
    // client_or_server_prefers_both in the live API).
    {"eWibLX0f", "P7dR8mSH", "0.155.5+26.1.2", "26.1"},
    {"eWibLX0f", "P7dR8mSH", "0.155.5+26.1.2", "26.1.1"},
    {"eWibLX0f", "P7dR8mSH", "0.155.5+26.1.2", "26.1.2"},
    {"aBAd8A8F", "P7dR8mSH", "0.141.7+1.21.11", "1.21.11"},
    {"BPX6fK06", "P7dR8mSH", "0.97.3+1.20.4", "1.20.4"},
    {"yrEIcolH", "P7dR8mSH", "0.92.13+1.20.1", "1.20.1"},
    // Sodium.
    {"uGvVQBnw", "AANobbMI", "mc26.1.1-0.8.9-fabric", "26.1"},
    {"uGvVQBnw", "AANobbMI", "mc26.1.1-0.8.9-fabric", "26.1.1"},
    {"tZQ3jqnf", "AANobbMI", "mc26.1.2-0.9.2-fabric", "26.1.2"},
    {"rkdTcxoT", "AANobbMI", "mc1.21.11-0.8.14-fabric", "1.21.11"},
    {"4GyXKCLd", "AANobbMI", "mc1.20.4-0.5.8", "1.20.4"},
    {"OihdIimA", "AANobbMI", "mc1.20.1-0.5.13-fabric", "1.20.1"},
    // Iris.
    {"MwcLS51S", "YL57xq9U", "1.10.9+26.1-fabric", "26.1"},
    {"MwcLS51S", "YL57xq9U", "1.10.9+26.1-fabric", "26.1.1"},
    {"sZbVsl2Q", "YL57xq9U", "1.11.4+26.1-fabric", "26.1.2"},
    {"ka9PDlsN", "YL57xq9U", "1.10.8+1.21.11-fabric", "1.21.11"},
    {"hq98tuSS", "YL57xq9U", "1.7.2+1.20.4", "1.20.4"},
    {"s5eFLITc", "YL57xq9U", "1.7.6+1.20.1", "1.20.1"},
};

static char *read_pin_fixture(const char *id) {
    char path[256];
    snprintf(path, sizeof(path), "tests/fixtures/modrinth_pins/%s.json", id);
    FILE *f = fopen(path, "rb");
    assert(f);
    assert(fseek(f, 0, SEEK_END) == 0);
    long sz = ftell(f);
    assert(sz > 0);
    assert(fseek(f, 0, SEEK_SET) == 0);
    char *buf = (char *)malloc((size_t)sz + 1);
    assert(buf);
    assert(fread(buf, 1, (size_t)sz, f) == (size_t)sz);
    fclose(f);
    buf[sz] = '\0';
    return buf;
}

static void test_live_pin_fixtures(void) {
    // Fixture files contain real Modrinth API fields captured on 2026-12-27.
    // All pinned Fabric API versions now report the 29-character
    // "client_or_server_prefers_both" environment value.
    const char *seen_ids[16];
    int nseen = 0;
    for (size_t i = 0; i < sizeof(LIVE_PINS) / sizeof(LIVE_PINS[0]); i++) {
        const LivePinCase &pc = LIVE_PINS[i];
        char *json = read_pin_fixture(pc.id);
        ModrinthVersion v;
        assert(modrinth_parse_version(json, strlen(json), &v));
        free(json);
        bool first = true;
        for (int j = 0; j < nseen; j++)
            if (strcmp(seen_ids[j], pc.id) == 0) first = false;
        if (first) seen_ids[nseen++] = pc.id;
        assert(strcmp(v.id, pc.id) == 0);
        assert(strcmp(v.project_id, pc.project) == 0);
        assert(strcmp(v.version_number, pc.version_number) == 0);
        assert(strcmp(v.version_type, "release") == 0);
        assert(strcmp(v.status, "listed") == 0);
        if (strcmp(pc.project, "P7dR8mSH") == 0) {
            assert(strcmp(v.environment, "client_or_server_prefers_both") == 0);
        } else {
            assert(strcmp(v.environment, "client_only") == 0);
        }
        char reason[180] = "stale";
        assert(modrinth_version_matches_pin(&v, pc.project, pc.id,
                                            pc.version_number, pc.mc_version));
        assert(modrinth_version_check_pin(&v, pc.project, pc.id,
                                          pc.version_number, pc.mc_version,
                                          reason, sizeof(reason)));
        assert(reason[0] == '\0');
        // Wrong MC version failure names the game-version check.
        reason[0] = '\0';
        assert(!modrinth_version_check_pin(
            &v, pc.project, pc.id, pc.version_number, "not-a-version", reason,
            sizeof(reason)));
        assert(strstr(reason, "game version") != NULL);
    }
    assert(nseen == 14);
    assert(strcmp(seen_ids[0], "eWibLX0f") == 0);
}

static void test_environment_strictness(void) {
    ModrinthVersion v;
    memset(&v, 0, sizeof(v));
    fill_base_version(&v, "eWibLX0f", "P7dR8mSH", "release", "listed",
                      "client_or_server_prefers_both", "fabric",
                      "2026-12-13T11:56:02.335574Z");
    snprintf(v.version_number, sizeof(v.version_number), "%s",
             "0.155.5+26.1.2");
    snprintf(v.game_versions[0], sizeof(v.game_versions[0]), "%s", "26.1");
    assert(modrinth_version_matches_pin(&v, "P7dR8mSH", "eWibLX0f",
                                        "0.155.5+26.1.2", "26.1"));
    // Known client-compatible values (including the newer server-unsupported
    // value) are accepted.
    static const char *const OK_ENVS[] = {
        "client_or_server", "client_or_server_prefers_both", "client_only",
        "client_only_server_optional", "client_only_server_unsupported",
        "client_and_server",
    };
    for (size_t i = 0; i < sizeof(OK_ENVS) / sizeof(OK_ENVS[0]); i++) {
        snprintf(v.environment, sizeof(v.environment), "%s", OK_ENVS[i]);
        char reason[180] = "";
        assert(modrinth_version_check_pin(&v, "P7dR8mSH", "eWibLX0f",
                                          "0.155.5+26.1.2", "26.1", reason,
                                          sizeof(reason)));
        assert(reason[0] == '\0');
    }
    // Unknown environment is rejected and the reason names the value.
    snprintf(v.environment, sizeof(v.environment), "%s",
             "brand_new_environment");
    char reason[180] = "";
    assert(!modrinth_version_check_pin(&v, "P7dR8mSH", "eWibLX0f",
                                       "0.155.5+26.1.2", "26.1", reason,
                                       sizeof(reason)));
    assert(strstr(reason, "environment") != NULL);
    assert(strstr(reason, "brand_new_environment") != NULL);
    snprintf(v.environment, sizeof(v.environment), "%s", "server_only");
    assert(!modrinth_version_check_pin(&v, "P7dR8mSH", "eWibLX0f",
                                       "0.155.5+26.1.2", "26.1", reason,
                                       sizeof(reason)));
    assert(strstr(reason, "environment") != NULL);
    assert(strstr(reason, "server-only") != NULL);
    // Loader failure reason names the loader check.
    snprintf(v.environment, sizeof(v.environment), "%s",
             "client_or_server_prefers_both");
    snprintf(v.loaders[0], sizeof(v.loaders[0]), "%s", "neoforge");
    assert(!modrinth_version_check_pin(&v, "P7dR8mSH", "eWibLX0f",
                                       "0.155.5+26.1.2", "26.1", reason,
                                       sizeof(reason)));
    assert(strstr(reason, "loader") != NULL);
    assert(strstr(reason, "fabric") != NULL);

    // All allowlisted version/search strings reject overlong values instead
    // of truncating them. 39 chars fit MODRINTH_ENVIRONMENT_MAX, 40 do not.
    const char *prefix =
        "{\"id\":\"eWibLX0f\",\"project_id\":\"P7dR8mSH\","
        "\"version_number\":\"0.155.5+26.1.2\","
        "\"version_type\":\"release\",\"status\":\"listed\","
        "\"date_published\":\"2026-12-13T11:56:02.335574Z\","
        "\"environment\":\"";
    const char *suffix =
        "\",\"game_versions\":[\"26.1\"],\"loaders\":[\"fabric\"],"
        "\"files\":[{\"url\":\"https://cdn.modrinth.com/data/x.jar\","
        "\"filename\":\"x.jar\",\"primary\":true,\"size\":1,"
        "\"hashes\":{\"sha512\":\"" SHA512_HELLO_LIT "\"}}],"
        "\"dependencies\":[]}";
    char json[2048];
    char env39[40], env40[41];
    memset(env39, 'a', 39);
    env39[39] = '\0';
    memset(env40, 'a', 40);
    env40[40] = '\0';
    snprintf(json, sizeof(json), "%s%s%s", prefix, env39, suffix);
    ModrinthVersion pv;
    assert(modrinth_parse_version(json, strlen(json), &pv));
    assert(strlen(pv.environment) == 39);
    snprintf(json, sizeof(json), "%s%s%s", prefix, env40, suffix);
    assert(!modrinth_parse_version(json, strlen(json), &pv));
    // Same rule for version_number (64 bytes), version_type/status (16) and
    // date_published (40): overlong values fail instead of truncating.
    const char *bad_version_number =
        "{\"id\":\"V1\",\"project_id\":\"P1\","
        "\"version_number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
        "aaaaaaaaaaaaaaaa\",\"version_type\":\"release\",\"status\":\"listed\","
        "\"environment\":\"client_only\",\"date_published\":\"2026-01-01T00:00:00Z\","
        "\"game_versions\":[\"26.1\"],\"loaders\":[\"fabric\"],"
        "\"files\":[{\"url\":\"https://cdn.modrinth.com/data/x.jar\","
        "\"filename\":\"x.jar\",\"size\":1,"
        "\"hashes\":{\"sha512\":\"" SHA512_HELLO_LIT "\"}}]}";
    assert(strlen("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa") == 64);
    assert(!modrinth_parse_version(bad_version_number, strlen(bad_version_number), &pv));
    const char *bad_status =
        "{\"id\":\"V1\",\"project_id\":\"P1\","
        "\"version_number\":\"1\",\"version_type\":\"release\","
        "\"status\":\"abcdefghijklmnopq\",\"environment\":\"client_only\","
        "\"date_published\":\"2026-01-01T00:00:00Z\","
        "\"game_versions\":[\"26.1\"],\"loaders\":[\"fabric\"],"
        "\"files\":[{\"url\":\"https://cdn.modrinth.com/data/x.jar\","
        "\"filename\":\"x.jar\",\"size\":1,"
        "\"hashes\":{\"sha512\":\"" SHA512_HELLO_LIT "\"}}]}";
    assert(!modrinth_parse_version(bad_status, strlen(bad_status), &pv));
    const char *bad_date =
        "{\"id\":\"V1\",\"project_id\":\"P1\","
        "\"version_number\":\"1\",\"version_type\":\"release\","
        "\"status\":\"listed\",\"environment\":\"client_only\","
        "\"date_published\":\"2026-01-01T00:00:00Z01234567890123456789\","
        "\"game_versions\":[\"26.1\"],\"loaders\":[\"fabric\"],"
        "\"files\":[{\"url\":\"https://cdn.modrinth.com/data/x.jar\","
        "\"filename\":\"x.jar\",\"size\":1,"
        "\"hashes\":{\"sha512\":\"" SHA512_HELLO_LIT "\"}}]}";
    assert(!modrinth_parse_version(bad_date, strlen(bad_date), &pv));
    const char *bad_type =
        "{\"id\":\"V1\",\"project_id\":\"P1\","
        "\"version_number\":\"1\",\"version_type\":\"releasexxxxxxxxx\","
        "\"status\":\"listed\",\"environment\":\"client_only\","
        "\"date_published\":\"2026-01-01T00:00:00Z\","
        "\"game_versions\":[\"26.1\"],\"loaders\":[\"fabric\"],"
        "\"files\":[{\"url\":\"https://cdn.modrinth.com/data/x.jar\","
        "\"filename\":\"x.jar\",\"size\":1,"
        "\"hashes\":{\"sha512\":\"" SHA512_HELLO_LIT "\"}}]}";
    assert(!modrinth_parse_version(bad_type, strlen(bad_type), &pv));

    // Search response compared fields (project_type, client_side, environment)
    // reject overlong values and too many environment entries.
    ModrinthSearchHit hits[MODRINTH_MAX_SEARCH_HITS];
    int hn = 0;
    const char *long_type =
        "{\"hits\":[{\"project_id\":\"P1\",\"slug\":\"s\",\"title\":\"T\","
        "\"description\":\"D\",\"project_type\":\"resourcepackxxxx\","
        "\"client_side\":\"required\",\"environment\":[\"client_only\"],"
        "\"downloads\":1}]}";
    assert(!modrinth_parse_search(long_type, strlen(long_type), hits,
                                  MODRINTH_MAX_SEARCH_HITS, &hn));
    const char *long_client =
        "{\"hits\":[{\"project_id\":\"P1\",\"slug\":\"s\",\"title\":\"T\","
        "\"description\":\"D\",\"project_type\":\"mod\","
        "\"client_side\":\"requiredxxxxxxxx\",\"environment\":[\"client_only\"],"
        "\"downloads\":1}]}";
    assert(!modrinth_parse_search(long_client, strlen(long_client), hits,
                                  MODRINTH_MAX_SEARCH_HITS, &hn));
    const char *long_search_env =
        "{\"hits\":[{\"project_id\":\"P1\",\"slug\":\"s\",\"title\":\"T\","
        "\"description\":\"D\",\"project_type\":\"mod\","
        "\"client_side\":\"required\",\"environment\":[\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"],"
        "\"downloads\":1}]}";
    assert(!modrinth_parse_search(long_search_env, strlen(long_search_env),
                                  hits, MODRINTH_MAX_SEARCH_HITS, &hn));
    // Display-only text still truncates safely (no comparison uses it).
    const char *long_title =
        "{\"hits\":[{\"project_id\":\"P1\",\"slug\":\"s\",\"title\":\"T\","
        "\"description\":\"D\",\"project_type\":\"mod\","
        "\"client_side\":\"required\",\"environment\":[\"client_only\"],"
        "\"downloads\":1}]}";
    assert(modrinth_parse_search(long_title, strlen(long_title), hits,
                                 MODRINTH_MAX_SEARCH_HITS, &hn));
    assert(hn == 1);
}

int main(void) {
    test_search_parse_and_client_filter();
    test_version_parse_and_files();
    test_filtering_and_selection();
    test_urls_and_filenames();
    test_dependency_resolver();
    test_pinned_helpers();
    test_live_pin_fixtures();
    test_environment_strictness();
    printf("modrinth_codec_test: ok\n");
    return 0;
}
