#include "modrinth_manifest.h"
#include "modrinth_codec.h"
#include "http_policy.h"
#include "fs_util.h"
#include "cJSON.h"

#include <cassert>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

static const char SHA512_HELLO[] =
    "9b71d224bd62f3785d96d46ad3ea3d73319bfbc2890caadae2dff72519673ca7"
    "2323c3d99ba5c11d7c7acc6e14b8c5da0c4663475c2e5c3adef46f73bcdec043";
static const char SHA1_HELLO[] = "aaf4c61ddcc5e8a2dabede0f3b482cd9aea9434d";

static void make_entry(ModrinthManifestEntry *e, const char *type,
                       const char *filename, const char *rel) {
    memset(e, 0, sizeof(*e));
    snprintf(e->type, sizeof(e->type), "%s", type);
    snprintf(e->project_id, sizeof(e->project_id), "%s", "AANobbMI");
    snprintf(e->slug, sizeof(e->slug), "%s", "sodium");
    snprintf(e->title, sizeof(e->title), "%s", "Sodium");
    snprintf(e->version_id, sizeof(e->version_id), "%s", "Q5eO2uNw");
    snprintf(e->version_number, sizeof(e->version_number), "%s",
             "mc26.4-0.9.4-fabric");
    snprintf(e->filename, sizeof(e->filename), "%s", filename);
    snprintf(e->relative_path, sizeof(e->relative_path), "%s", rel);
    snprintf(e->sha512, sizeof(e->sha512), "%s", SHA512_HELLO);
    snprintf(e->sha1, sizeof(e->sha1), "%s", SHA1_HELLO);
    e->size = 5;
    e->installed_utc = 1700000000;
}

static void write_file(const char *path, const char *data) {
    FILE *f = fopen(path, "wb");
    assert(f);
    size_t n = strlen(data);
    assert(fwrite(data, 1, n, f) == n);
    assert(fclose(f) == 0);
}

static bool cancel_true(void *ctx) {
    (void)ctx;
    return true;
}

static void test_validation_roundtrip(void) {
    ModrinthManifest *m =
        (ModrinthManifest *)calloc(1, sizeof(ModrinthManifest));
    assert(m);
    modrinth_manifest_init(m);
    ModrinthManifestEntry e;
    make_entry(&e, "mod", "sodium.jar", "mods/sodium.jar");
    assert(modrinth_manifest_entry_validate(&e));
    assert(modrinth_manifest_upsert(m, &e));
    assert(m->count == 1);

    // Invalid entries: traversal, wrong subdir/type, bad hashes/sizes/types.
    ModrinthManifestEntry bad = e;
    snprintf(bad.relative_path, sizeof(bad.relative_path), "%s",
             "mods/../evil.jar");
    assert(!modrinth_manifest_entry_validate(&bad));
    bad = e;
    snprintf(bad.relative_path, sizeof(bad.relative_path), "%s",
             "shaderpacks/sodium.jar");
    assert(!modrinth_manifest_entry_validate(&bad));
    bad = e;
    snprintf(bad.filename, sizeof(bad.filename), "%s", "../evil.jar");
    assert(!modrinth_manifest_entry_validate(&bad));
    bad = e;
    snprintf(bad.type, sizeof(bad.type), "%s", "modpack");
    assert(!modrinth_manifest_entry_validate(&bad));
    bad = e;
    snprintf(bad.type, sizeof(bad.type), "%s", "modxx");
    assert(!modrinth_manifest_entry_validate(&bad));
    bad = e;
    bad.sha512[0] = '\0';
    assert(!modrinth_manifest_entry_validate(&bad));
    bad = e;
    snprintf(bad.sha1, sizeof(bad.sha1), "%s", "abcdef");
    assert(!modrinth_manifest_entry_validate(&bad));
    bad = e;
    bad.size = 0;
    assert(!modrinth_manifest_entry_validate(&bad));
    bad = e;
    bad.size = (long long)TESSEL_HTTP_MAX_DOWNLOAD_BYTES + 1;
    assert(!modrinth_manifest_entry_validate(&bad));
    bad = e;
    bad.installed_utc = -1;
    assert(!modrinth_manifest_entry_validate(&bad));
    bad = e;
    snprintf(bad.filename, sizeof(bad.filename), "%s", "sodium.zip");
    snprintf(bad.relative_path, sizeof(bad.relative_path), "%s",
             "mods/sodium.zip");
    assert(!modrinth_manifest_entry_validate(&bad));
    // Optional sha1 and empty slug/title allowed.
    bad = e;
    bad.sha1[0] = '\0';
    bad.slug[0] = '\0';
    assert(modrinth_manifest_entry_validate(&bad));
    // Duplicate relative path rejected.
    assert(modrinth_manifest_upsert(m, &e));
    assert(m->count == 1);
    ModrinthManifestEntry adopted = e;
    adopted.user_file = true;
    snprintf(adopted.filename, sizeof(adopted.filename), "%s", "adopted.jar");
    snprintf(adopted.relative_path, sizeof(adopted.relative_path), "%s",
             "mods/adopted.jar");
    assert(modrinth_manifest_upsert(m, &adopted));
    assert(m->count == 2);
    assert(modrinth_manifest_upsert(m, &adopted));
    assert(m->count == 2);
    assert(modrinth_manifest_remove_at(m, 1));
    assert(m->count == 1);
    ModrinthManifestEntry second = e;
    snprintf(second.filename, sizeof(second.filename), "%s", "other.jar");
    snprintf(second.relative_path, sizeof(second.relative_path), "%s",
             "mods/other.jar");
    assert(modrinth_manifest_upsert(m, &second));
    assert(m->count == 2);
    second.relative_path[0] = '\0';
    assert(!modrinth_manifest_upsert(m, &second));
    assert(m->count == 2);
    assert(modrinth_manifest_find(m, "mods/sodium.jar") == 0);
    adopted.user_file = true;
    assert(modrinth_manifest_upsert(m, &adopted));
    assert(m->count == 3);

    char *json = NULL;
    size_t len = 0;
    assert(modrinth_manifest_serialize(m, &json, &len));
    assert(json && len > 0);
    ModrinthManifest *parsed =
        (ModrinthManifest *)calloc(1, sizeof(ModrinthManifest));
    assert(parsed);
    assert(modrinth_manifest_parse(json, len, parsed));
    assert(parsed->count == 3);
    assert(strcmp(parsed->entries[0].sha512, SHA512_HELLO) == 0);
    assert(strcmp(parsed->entries[0].sha1, SHA1_HELLO) == 0);
    assert(parsed->entries[0].size == 5);
    assert(strcmp(parsed->entries[1].filename, "other.jar") == 0);
    assert(!parsed->entries[1].user_file);
    assert(strcmp(parsed->entries[2].filename, "adopted.jar") == 0);
    assert(parsed->entries[2].user_file);
    // Malformed/trailing/embedded NUL/unknown version/traversal rejected.
    assert(!modrinth_manifest_parse(json, len - 1, parsed));
    char *trailing = (char *)malloc(len + 8);
    assert(trailing);
    memcpy(trailing, json, len);
    memcpy(trailing + len, " junk", 6);
    assert(!modrinth_manifest_parse(trailing, len + 5, parsed));
    free(trailing);
    const char nulbuf[] = "{\"version\":1,\"files\":[]}\0x";
    assert(!modrinth_manifest_parse(nulbuf, sizeof(nulbuf), parsed));
    const char *bad_version =
        "{\"version\":2,\"files\":[]}";
    assert(!modrinth_manifest_parse(bad_version, strlen(bad_version), parsed));
    const char *traversal =
        "{\"version\":1,\"files\":[{\"type\":\"mod\",\"project_id\":\"AANobbMI\","
        "\"version_id\":\"Q5eO2uNw\",\"version_number\":\"1\","
        "\"relative_path\":\"mods/../evil.jar\",\"filename\":\"evil.jar\","
        "\"sha512\":\"" "9b71d224bd62f3785d96d46ad3ea3d73319bfbc2890caadae2dff72519673ca72323c3d99ba5c11d7c7acc6e14b8c5da0c4663475c2e5c3adef46f73bcdec043" "\","
        "\"size\":5}]}";
    assert(!modrinth_manifest_parse(traversal, strlen(traversal), parsed));
    // Missing sha1 accepted and empty manifest allowed.
    const char *nosha1 =
        "{\"version\":1,\"files\":[{\"type\":\"shader\",\"project_id\":\"HVnmMxH1\","
        "\"version_id\":\"fokAwHpM\",\"version_number\":\"r5\","
        "\"relative_path\":\"shaderpacks/pack.zip\",\"filename\":\"pack.zip\","
        "\"sha512\":\"" "9b71d224bd62f3785d96d46ad3ea3d73319bfbc2890caadae2dff72519673ca72323c3d99ba5c11d7c7acc6e14b8c5da0c4663475c2e5c3adef46f73bcdec043" "\","
        "\"size\":5}]}";
    assert(modrinth_manifest_parse(nosha1, strlen(nosha1), parsed));
    assert(parsed->count == 1 && parsed->entries[0].sha1[0] == '\0');
    const char *empty = "{\"version\":1,\"files\":[]}";
    assert(modrinth_manifest_parse(empty, strlen(empty), parsed));
    assert(parsed->count == 0);
    cJSON_free(json);
    free(parsed);
    free(m);
}

static void test_filesystem_safety(void) {
    char tmpl[] = "/tmp/tessel-modrinth-test-XXXXXX";
    char *base = mkdtemp(tmpl);
    assert(base);
    char game[512], mods[512], manifest_path[600], owned[700], user[700];
    char linkpath[700], dirpath[700], missing[700], other[700];
    snprintf(game, sizeof(game), "%s/game", base);
    snprintf(mods, sizeof(mods), "%s/mods", game);
    snprintf(manifest_path, sizeof(manifest_path), "%s/%s", game,
             MODRINTH_MANIFEST_NAME);
    snprintf(owned, sizeof(owned), "%s/owned.jar", mods);
    snprintf(user, sizeof(user), "%s/user.jar", mods);
    snprintf(linkpath, sizeof(linkpath), "%s/link.jar", mods);
    snprintf(dirpath, sizeof(dirpath), "%s/dir.jar", mods);
    snprintf(missing, sizeof(missing), "%s/missing.jar", mods);
    snprintf(other, sizeof(other), "%s/other.json", base);
    assert(mkdir(game, 0755) == 0);
    assert(mkdir(mods, 0755) == 0);
    write_file(owned, "hello");
    write_file(user, "user");

    ModrinthManifest *m =
        (ModrinthManifest *)calloc(1, sizeof(ModrinthManifest));
    assert(m);
    modrinth_manifest_init(m);
    ModrinthManifestEntry e;
    make_entry(&e, "mod", "owned.jar", "mods/owned.jar");
    assert(modrinth_manifest_upsert(m, &e));
    // Missing manifest loads as empty with exists=false.
    ModrinthManifest *loaded =
        (ModrinthManifest *)calloc(1, sizeof(ModrinthManifest));
    assert(loaded);
    bool exists = true;
    char err[160] = "";
    assert(modrinth_manifest_load_file(manifest_path, loaded, &exists, err,
                                       sizeof(err)));
    assert(!exists && loaded->count == 0);
    assert(modrinth_manifest_save_file(manifest_path, m, err, sizeof(err)));
    {
        unsigned short mmode = 0;
        assert(tessel_lstat_mode(manifest_path, &mmode) &&
               (mmode & 0777) == 0666);
    }
    exists = false;
    assert(modrinth_manifest_load_file(manifest_path, loaded, &exists, err,
                                       sizeof(err)));
    assert(exists && loaded->count == 1);

    long long actual = 0;
    assert(modrinth_file_verify(owned, SHA512_HELLO, SHA1_HELLO, 5, &actual,
                                NULL, NULL, err, sizeof(err)));
    assert(actual == 5);
    assert(modrinth_file_verify(owned, SHA512_HELLO, NULL, 5, &actual, NULL,
                                NULL, err, sizeof(err)));
    assert(modrinth_file_verify(owned, SHA512_HELLO, SHA1_HELLO, 5, &actual,
                                cancel_true, NULL, err, sizeof(err)) == false);
    assert(!modrinth_file_verify(owned, SHA512_HELLO, SHA1_HELLO, 4, &actual,
                                 NULL, NULL, err, sizeof(err)));
    assert(!modrinth_file_verify(owned, SHA512_HELLO, SHA1_HELLO, 6, &actual,
                                 NULL, NULL, err, sizeof(err)));
    char badhash[129];
    memset(badhash, '0', 128);
    badhash[128] = '\0';
    assert(!modrinth_file_verify(owned, badhash, SHA1_HELLO, 5, &actual, NULL,
                                 NULL, err, sizeof(err)));
    assert(!modrinth_file_verify(owned, SHA512_HELLO, "0000000000000000000000000000000000000000",
                                 5, &actual, NULL, NULL, err, sizeof(err)));

    // Modified owned file: removal must refuse and leave the file intact.
    write_file(owned, "world");
    assert(!modrinth_remove_manifest_entry(game, loaded, 0, NULL, NULL, err,
                                           sizeof(err)));
    unsigned short mode = 0;
    assert(tessel_lstat_mode(owned, &mode) && S_ISREG((mode_t)mode));
    assert(loaded->count == 1);
    write_file(owned, "hello");

    // Symlink target: refuse and leave symlink + target intact.
    assert(symlink(owned, linkpath) == 0);
    ModrinthManifestEntry link_e;
    make_entry(&link_e, "mod", "link.jar", "mods/link.jar");
    assert(modrinth_manifest_upsert(loaded, &link_e));
    int link_idx = modrinth_manifest_find(loaded, "mods/link.jar");
    assert(link_idx >= 0);
    assert(!modrinth_remove_manifest_entry(game, loaded, link_idx, NULL, NULL,
                                           err, sizeof(err)));
    assert(tessel_lstat_mode(owned, &mode) && S_ISREG((mode_t)mode));
    assert(tessel_lstat_mode(linkpath, &mode) && S_ISLNK((mode_t)mode));
    assert(modrinth_manifest_remove_at(loaded, link_idx));
    unlink(linkpath);

    // Directory at destination: refuse and leave directory intact.
    assert(mkdir(dirpath, 0755) == 0);
    ModrinthManifestEntry dir_e;
    make_entry(&dir_e, "mod", "dir.jar", "mods/dir.jar");
    assert(modrinth_manifest_upsert(loaded, &dir_e));
    int dir_idx = modrinth_manifest_find(loaded, "mods/dir.jar");
    assert(dir_idx >= 0);
    assert(!modrinth_remove_manifest_entry(game, loaded, dir_idx, NULL, NULL,
                                           err, sizeof(err)));
    assert(tessel_lstat_mode(dirpath, &mode) && S_ISDIR((mode_t)mode));
    assert(modrinth_manifest_remove_at(loaded, dir_idx));
    rmdir(dirpath);

    // Profile subfolder creation uses 0777 and rejects traversal/symlinks.
    {
        char sub[512] = "";
        char serr[160] = "";
        char newsub[256];
        snprintf(newsub, sizeof(newsub), "%s/shaderpacks_perm_test", game);
        assert(modrinth_game_subdir(game, "shaderpacks_perm_test", true, sub,
                                    sizeof(sub), serr, sizeof(serr)));
        unsigned short dirmode = 0;
        assert(tessel_lstat_mode(sub, &dirmode) &&
               S_ISDIR((mode_t)dirmode) && (dirmode & 0777) == 0777);
        char badsub[512] = "";
        assert(!modrinth_game_subdir(game, "../escape", true, badsub,
                                     sizeof(badsub), serr, sizeof(serr)));
        rmdir(newsub);
    }

    // Manifest file itself symlinked: load/save reject.
    assert(symlink(owned, other) == 0);
    unlink(manifest_path);
    assert(symlink(other, manifest_path) == 0);
    ModrinthManifest *tmp =
        (ModrinthManifest *)calloc(1, sizeof(ModrinthManifest));
    assert(tmp);
    assert(!modrinth_manifest_load_file(manifest_path, tmp, &exists, err,
                                        sizeof(err)));
    assert(!modrinth_manifest_save_file(manifest_path, m, err, sizeof(err)));
    assert(loaded->count == 1);
    unlink(manifest_path);
    unlink(other);
    // Restore valid manifest and successfully remove owned file.
    assert(modrinth_manifest_save_file(manifest_path, loaded, err,
                                       sizeof(err)));
    assert(modrinth_remove_manifest_entry(game, loaded, 0, NULL, NULL, err,
                                          sizeof(err)));
    assert(tessel_lstat_mode(owned, &mode) == false);
    assert(loaded->count == 0);
    assert(modrinth_manifest_load_file(manifest_path, tmp, &exists, err,
                                       sizeof(err)));
    assert(exists && tmp->count == 0);
    // Unowned user file untouched.
    assert(tessel_lstat_mode(user, &mode) && S_ISREG((mode_t)mode));

    // Adopted user_file manifest entry: removing forgets it but never unlinks
    // the user's file.
    ModrinthManifestEntry user_e;
    make_entry(&user_e, "mod", "user.jar", "mods/user.jar");
    user_e.user_file = true;
    assert(modrinth_manifest_upsert(loaded, &user_e));
    int user_idx = modrinth_manifest_find(loaded, "mods/user.jar");
    assert(user_idx >= 0);
    assert(modrinth_remove_manifest_entry(game, loaded, user_idx, NULL, NULL,
                                          err, sizeof(err)));
    assert(loaded->count == 0);
    assert(tessel_lstat_mode(user, &mode) && S_ISREG((mode_t)mode));
    assert(remove(user) == 0);
    write_file(user, "user");

    // Missing manifest-owned file: prunes entry without deleting anything else.
    ModrinthManifestEntry miss_e;
    make_entry(&miss_e, "mod", "missing.jar", "mods/missing.jar");
    assert(modrinth_manifest_upsert(loaded, &miss_e));
    int miss_idx = modrinth_manifest_find(loaded, "mods/missing.jar");
    assert(miss_idx >= 0);
    assert(modrinth_remove_manifest_entry(game, loaded, miss_idx, NULL, NULL,
                                          err, sizeof(err)));
    assert(loaded->count == 0);
    assert(tessel_lstat_mode(user, &mode) && S_ISREG((mode_t)mode));

    // Invalid manifest struct with traversal is refused before filesystem ops.
    ModrinthManifestEntry bad = e;
    snprintf(bad.relative_path, sizeof(bad.relative_path), "%s",
             "mods/../../evil.jar");
    memset(loaded, 0, sizeof(*loaded));
    loaded->count = 1;
    loaded->entries[0] = bad;
    assert(!modrinth_remove_manifest_entry(game, loaded, 0, NULL, NULL, err,
                                           sizeof(err)));
    assert(tessel_lstat_mode(owned, &mode) == false);

    (void)missing;
    unlink(user);
    unlink(owned);
    unlink(manifest_path);
    free(tmp);
    free(loaded);
    free(m);
    rmdir(mods);
    rmdir(game);
    rmdir(base);
}

int main(void) {
    test_validation_roundtrip();
    test_filesystem_safety();
    printf("modrinth_manifest_test: ok\n");
    return 0;
}
