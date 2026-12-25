#include "modrinth_codec.h"
#include "http_policy.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static const char SHA512_HELLO[] =
    "9b71d224bd62f3785d96d46ad3ea3d73319bfbc2890caadae2dff72519673ca7"
    "2323c3d99ba5c11d7c7acc6e14b8c5da0c4663475c2e5c3adef46f73bcdec043";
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

int main(void) {
    test_search_parse_and_client_filter();
    test_version_parse_and_files();
    test_filtering_and_selection();
    test_urls_and_filenames();
    test_dependency_resolver();
    test_pinned_helpers();
    printf("modrinth_codec_test: ok\n");
    return 0;
}
