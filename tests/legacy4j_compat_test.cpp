#include "legacy4j_compat.h"
#include "profile_perms.h"
#include "fs_util.h"
#include "cJSON.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

static unsigned short mode_of(const char *path) {
    unsigned short mode = 0;
    assert(tessel_stat_mode(path, &mode));
    return mode & 0777u;
}

static void write_file(const char *path, const char *data) {
    FILE *f = fopen(path, "wb");
    assert(f);
    if (data && data[0])
        assert(fwrite(data, 1, strlen(data), f) == strlen(data));
    assert(fclose(f) == 0);
}

static std::string read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    assert(f);
    std::string out;
    char buf[512];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    fclose(f);
    return out;
}

static bool file_exists(const char *path) {
    return access(path, F_OK) == 0;
}

int main() {
    char root[] = "/tmp/tessel_legacy4j_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char data[600], game[700], mods[800], config_dir[900], config[1000];
    snprintf(data, sizeof(data), "%s/data", root);
    assert(mkdir(data, 0755) == 0);
    snprintf(game, sizeof(game), "%s/game", data);
    snprintf(mods, sizeof(mods), "%s/mods", game);
    snprintf(config_dir, sizeof(config_dir), "%s/config/legacy", game);
    snprintf(config, sizeof(config), "%s/client_options.json", config_dir);
    char err[192] = "";
    assert(profile_perms_ensure_dir(data, game, "mods", err, sizeof(err)));
    assert(profile_perms_ensure_dir(data, game, "saves", err, sizeof(err)));
    assert(profile_perms_ensure_dir(data, game, "current-world", err,
                                    sizeof(err)));

    // No Legacy4J jar: no config directory or file is created.
    assert(!legacy4j_installed(game));
    assert(legacy4j_disable_save_cache(data, game, err, sizeof(err)) ==
           LEGACY4J_SAVECACHE_NOT_INSTALLED);
    assert(!file_exists(config_dir));
    assert(!file_exists(config));

    // An unrelated mod jar does not trigger the Legacy4J compatibility path.
    char other_jar[900];
    snprintf(other_jar, sizeof(other_jar), "%s/Sodium-0.8.15.jar", mods);
    write_file(other_jar, "jar");
    assert(!legacy4j_installed(game));
    assert(legacy4j_disable_save_cache(data, game, err, sizeof(err)) ==
           LEGACY4J_SAVECACHE_NOT_INSTALLED);
    assert(!file_exists(config));

    // First launch with Legacy4J installed but no config yet: create a minimal
    // config with saveCache=false, preserving profile permission policy.
    char legacy_jar[900];
    snprintf(legacy_jar, sizeof(legacy_jar), "%s/Legacy4J-1.21.11-1.9.1-fabric.jar",
             mods);
    write_file(legacy_jar, "jar");
    assert(legacy4j_installed(game));
    assert(legacy4j_disable_save_cache(data, game, err, sizeof(err)) ==
           LEGACY4J_SAVECACHE_CREATED);
    assert(file_exists(config));
    assert(mode_of(config_dir) == 0777);
    assert(mode_of(config) == 0666);
    {
        std::string txt = read_file(config);
        cJSON *rootj = cJSON_Parse(txt.c_str());
        assert(rootj && cJSON_IsObject(rootj));
        cJSON *sc = cJSON_GetObjectItemCaseSensitive(rootj, "saveCache");
        assert(sc && cJSON_IsFalse(sc));
        cJSON_Delete(rootj);
    }
    // Second launch with saveCache already false leaves the file untouched.
    std::string first = read_file(config);
    assert(legacy4j_disable_save_cache(data, game, err, sizeof(err)) ==
           LEGACY4J_SAVECACHE_UNCHANGED);
    assert(read_file(config) == first);

    // Existing config with other settings: only saveCache changes to false,
    // every other setting and value is kept.
    const char *existing =
        "{\n"
        "  \"hudDistance\": 1.0,\n"
        "  \"controllerSensitivity\": 0.5,\n"
        "  \"leftStickDeadZone\": 0.25,\n"
        "  \"saveCache\": true,\n"
        "  \"displayHUD\": true,\n"
        "  \"shownText\": \"Legacy4J\",\n"
        "  \"nested\": {\"a\": 7, \"b\": [false, null, \"x\"]}\n"
        "}\n";
    write_file(config, existing);
    assert(legacy4j_disable_save_cache(data, game, err, sizeof(err)) ==
           LEGACY4J_SAVECACHE_UPDATED);
    {
        std::string txt = read_file(config);
        cJSON *rootj = cJSON_Parse(txt.c_str());
        assert(rootj && cJSON_IsObject(rootj));
        cJSON *sc = cJSON_GetObjectItemCaseSensitive(rootj, "saveCache");
        assert(sc && cJSON_IsFalse(sc));
        cJSON *hd = cJSON_GetObjectItemCaseSensitive(rootj, "hudDistance");
        assert(hd && cJSON_IsNumber(hd) && hd->valuedouble == 1.0);
        cJSON *cs = cJSON_GetObjectItemCaseSensitive(rootj, "controllerSensitivity");
        assert(cs && cJSON_IsNumber(cs) && cs->valuedouble == 0.5);
        cJSON *dz = cJSON_GetObjectItemCaseSensitive(rootj, "leftStickDeadZone");
        assert(dz && cJSON_IsNumber(dz) && dz->valuedouble == 0.25);
        cJSON *hud = cJSON_GetObjectItemCaseSensitive(rootj, "displayHUD");
        assert(hud && cJSON_IsTrue(hud));
        cJSON *st = cJSON_GetObjectItemCaseSensitive(rootj, "shownText");
        assert(st && cJSON_IsString(st) && strcmp(st->valuestring, "Legacy4J") == 0);
        cJSON *nested = cJSON_GetObjectItemCaseSensitive(rootj, "nested");
        assert(nested && cJSON_IsObject(nested));
        cJSON *na = cJSON_GetObjectItemCaseSensitive(nested, "a");
        assert(na && cJSON_IsNumber(na) && na->valueint == 7);
        cJSON *nb = cJSON_GetObjectItemCaseSensitive(nested, "b");
        assert(nb && cJSON_IsArray(nb) && cJSON_GetArraySize(nb) == 3);
        cJSON_Delete(rootj);
    }
    assert(mode_of(config) == 0666);
    std::string patched = read_file(config);
    assert(legacy4j_disable_save_cache(data, game, err, sizeof(err)) ==
           LEGACY4J_SAVECACHE_UNCHANGED);
    assert(read_file(config) == patched);

    // Existing config missing the key gets saveCache=false added.
    write_file(config, "{\"displayHUD\": true, \"hudScale\": 2}\n");
    assert(legacy4j_disable_save_cache(data, game, err, sizeof(err)) ==
           LEGACY4J_SAVECACHE_UPDATED);
    {
        std::string txt = read_file(config);
        cJSON *rootj = cJSON_Parse(txt.c_str());
        assert(rootj);
        cJSON *sc = cJSON_GetObjectItemCaseSensitive(rootj, "saveCache");
        assert(sc && cJSON_IsFalse(sc));
        cJSON *hud = cJSON_GetObjectItemCaseSensitive(rootj, "displayHUD");
        assert(hud && cJSON_IsTrue(hud));
        cJSON *hs = cJSON_GetObjectItemCaseSensitive(rootj, "hudScale");
        assert(hs && cJSON_IsNumber(hs) && hs->valueint == 2);
        cJSON_Delete(rootj);
    }

    // Invalid JSON is left untouched and reported as an error.
    const char *broken = "{\"saveCache\": true,";
    write_file(config, broken);
    assert(legacy4j_disable_save_cache(data, game, err, sizeof(err)) ==
           LEGACY4J_SAVECACHE_ERROR);
    assert(read_file(config) == broken);

    // With the mod removed, an existing saveCache=true file is not changed.
    write_file(config, "{\"saveCache\": true}\n");
    assert(remove(legacy_jar) == 0);
    assert(!legacy4j_installed(game));
    assert(legacy4j_disable_save_cache(data, game, err, sizeof(err)) ==
           LEGACY4J_SAVECACHE_NOT_INSTALLED);
    assert(read_file(config) == "{\"saveCache\": true}\n");

    // World folders are never touched by the config compatibility code.
    char saves_marker[900], cw_marker[900];
    snprintf(saves_marker, sizeof(saves_marker), "%s/marker.txt", game);
    snprintf(cw_marker, sizeof(cw_marker), "%s/current-world/marker.txt", game);
    write_file(saves_marker, "saves");
    write_file(cw_marker, "current-world");
    write_file(legacy_jar, "jar");
    write_file(config, "{\"saveCache\": true}\n");
    assert(legacy4j_disable_save_cache(data, game, err, sizeof(err)) ==
           LEGACY4J_SAVECACHE_UPDATED);
    assert(read_file(saves_marker) == "saves");
    assert(read_file(cw_marker) == "current-world");

    std::printf("legacy4j_compat_test OK\n");
    return 0;
}
