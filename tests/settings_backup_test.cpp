#include "settings_backup.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

// settings_backup links profiles.cpp, which pulls mc_install.cpp marker/HTTP
// symbols even though these tests never use the network.
int http_get(const char *url, const char *out_path, int *status, size_t *bytes, int *err) {
    (void)url; (void)out_path; (void)status; (void)bytes; (void)err;
    return -1;
}
void logf(const char *fmt, ...) { (void)fmt; }

static void write_file(const char *path, const char *data) {
    FILE *f = fopen(path, "wb");
    assert(f);
    fwrite(data, 1, strlen(data), f);
    fclose(f);
}

static std::string read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    assert(f);
    std::string out;
    char buf[1024];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    fclose(f);
    return out;
}

static int dir_count(const char *dir) {
    DIR *d = opendir(dir);
    assert(d != NULL);
    int count = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        count++;
    }
    closedir(d);
    return count;
}

static bool contains(const std::string &haystack, const char *needle) {
    return haystack.find(needle) != std::string::npos;
}

static std::vector<std::string> keys_of(const char *text) {
    std::vector<std::string> keys;
    const char *p = text;
    while (*p) {
        const char *nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        if (len > 0) {
            const char *eq = (const char *)memchr(p, '=', len);
            assert(eq);
            keys.push_back(std::string(p, (size_t)(eq - p)));
        }
        if (!nl) break;
        p = nl + 1;
    }
    return keys;
}

static TesselSettingsBackup make_bundle(void) {
    TesselSettingsBackup b;
    settings_backup_defaults(&b);
    b.controls.look_sensitivity = 2;
    b.controls.invert_y = 1;
    b.controls.sprint_toggle = 1;
    b.controls.swap_triggers = 1;
    b.controls.swap_face = 1;
    b.controls.deadzone = 0;
    b.controls.ime_chat_confirm = 1;
    b.controls.mouse_keyboard = 1;
    b.controls.mouse_sensitivity = 2;
    char berr_bind[160] = "";
    assert(controls_set_binding(&b.controls, CTRL_PROFILE_MENU,
                                CTRL_MENU_INVENTORY, CTRL_BTN_R1,
                                berr_bind, sizeof(berr_bind)));
    assert(controls_set_binding(&b.controls, CTRL_PROFILE_GAME,
                                CTRL_GAME_JUMP, CTRL_BTN_L3,
                                berr_bind, sizeof(berr_bind)));
    b.diagnostics.verbose_logs = 1;

    ProfileStore &ps = b.profiles;
    profiles_defaults(&ps);
    ps.count = 0;
    ps.active = -1;
    assert(profiles_add(&ps, "Main", "1.21.11"));
    assert(profiles_add_ex(&ps, "Fabric Pack", "1.20.1", "fabric", "0.20.1"));
    assert(profiles_add(&ps, "Legacy", "1.16.5"));
    assert(profiles_set_active(&ps, 1));
    assert(profiles_set_ram(&ps, 1, 1280));
    assert(profiles_set_resolution(&ps, 2, 720));
    assert(profiles_set_graphics_backend(&ps, 0, PROFILE_GRAPHICS_OPENGL));
    assert(profiles_set_performance(&ps, 1, PROFILE_PERF_FAR));
    assert(profiles_set_online_skins(&ps, 0, 1));
    assert(profiles_set_native_controller(&ps, 0, 1));
    assert(profiles_set_color(&ps, 1, PROFILE_COLOR_TEAL));
    assert(profiles_set_color(&ps, 2, PROFILE_COLOR_AMBER));
    char rerr[160] = "";
    assert(profiles_set_jvm_args(&ps, 1, "-XX:+UseSerialGC -Dfoo=bar",
                                 rerr, sizeof(rerr)));
    assert(profiles_set_jvm_args(&ps, 2, "-XX:+UseSerialGC", rerr, sizeof(rerr)));
    profiles_record_launch(&ps, 0, 1970);
    profiles_record_launch(&ps, 1, 1797863400ull);
    profiles_record_launch(&ps, 1, 1797863401ull);
    ps.items[2].play_count = PROFILE_PLAY_COUNT_MAX;
    ps.items[2].last_played = PROFILE_LAST_PLAYED_MAX;
    assert(profiles_add_tombstone(&ps, "1.18.2"));
    return b;
}

int main(void) {
    char root[] = "/tmp/tessel_settings_backup_test_XXXXXX";
    assert(mkdtemp(root) != NULL);

    TesselSettingsBackup b = make_bundle();
    char text[SETTINGS_BACKUP_MAX_TEXT];
    char err[192] = "";
    assert(settings_backup_encode(&b, text, sizeof(text), err, sizeof(err)));
    std::string encoded(text);

    // Exact allowlist: no sensitive keys and only expected setting keys.
    static const char *allowed[] = {
        "tessel_settings",
        "controls.look_sensitivity", "controls.invert_y",
        "controls.sprint_toggle", "controls.swap_triggers",
        "controls.swap_face", "controls.deadzone", "controls.ime_chat_confirm",
        "controls.mouse_keyboard", "controls.mouse_sensitivity",
        "diagnostics.verbose_logs", "profiles.active", "profile",
        "profile.ram", "profile.resolution", "profile.jvm_args",
        "profile.play_count", "profile.last_played", "profile.color",
        "profile.graphics", "profile.performance", "profile.online_skins",
        "profile.native_controller", "noauto",
        "controls.bind.menu_inventory", "controls.bind.game_jump"
    };
    std::vector<std::string> keys = keys_of(text);
    assert(!keys.empty());
    for (size_t i = 0; i < keys.size(); i++) {
        bool ok = false;
        for (size_t j = 0; j < sizeof(allowed) / sizeof(allowed[0]); j++)
            if (keys[i] == allowed[j]) ok = true;
        assert(ok);
    }
    assert(contains(encoded, "tessel_settings=1\n"));
    assert(contains(encoded, "controls.look_sensitivity=high\n"));
    assert(contains(encoded, "controls.deadzone=small\n"));
    assert(contains(encoded, "controls.ime_chat_confirm=1\n"));
    assert(contains(encoded, "controls.mouse_keyboard=1\n"));
    assert(contains(encoded, "controls.mouse_sensitivity=high\n"));
    assert(contains(encoded, "controls.bind.menu_inventory=r1\n"));
    assert(contains(encoded, "controls.bind.game_jump=l3\n"));
    assert(contains(encoded, "diagnostics.verbose_logs=1\n"));
    assert(contains(encoded, "profile=Fabric Pack|1.20.1|fabric|0.20.1\n"));
    assert(contains(encoded, "profile.ram=Fabric Pack|1280\n"));
    assert(contains(encoded, "profile.resolution=Legacy|720p\n"));
    assert(!contains(encoded, "profile.resolution=Main|"));
    assert(!contains(encoded, "profile.resolution=Fabric Pack|"));
    assert(contains(encoded, "profile.jvm_args=Fabric Pack|-XX:+UseSerialGC -Dfoo=bar\n"));
    assert(contains(encoded, "profile.play_count=Fabric Pack|2\n"));
    assert(contains(encoded, "profile.last_played=Fabric Pack|1797863401\n"));
    assert(contains(encoded, "profile.color=Fabric Pack|teal\n"));
    assert(contains(encoded, "profile.color=Legacy|amber\n"));
    assert(!contains(encoded, "profile.color=Main|"));
    assert(contains(encoded, "profile.graphics=Main|opengl\n"));
    assert(!contains(encoded, "profile.graphics=Fabric Pack|"));
    assert(!contains(encoded, "profile.graphics=Legacy|"));
    assert(contains(encoded, "profile.performance=Fabric Pack|far\n"));
    assert(!contains(encoded, "profile.performance=Main|"));
    assert(!contains(encoded, "profile.performance=Legacy|"));
    assert(contains(encoded, "profile.online_skins=Main|on\n"));
    assert(!contains(encoded, "profile.online_skins=Fabric Pack|"));
    assert(!contains(encoded, "profile.online_skins=Legacy|"));
    assert(contains(encoded, "profile.native_controller=Main|on\n"));
    assert(!contains(encoded, "profile.native_controller=Fabric Pack|"));
    assert(!contains(encoded, "profile.native_controller=Legacy|"));
    assert(contains(encoded, "noauto=1.18.2\n"));
    static const char *forbidden[] = {
        "client_id", "refresh_token", "accessToken", "mc_access_token",
        "access_token", "settings.cfg", "account.json", "userType"
    };
    for (size_t i = 0; i < sizeof(forbidden) / sizeof(forbidden[0]); i++)
        assert(!contains(encoded, forbidden[i]));

    // Roundtrip.
    TesselSettingsBackup r;
    memset(&r, 0x5a, sizeof(r));
    assert(settings_backup_decode(text, &r, err, sizeof(err)));
    assert(r.controls.look_sensitivity == 2 && r.controls.invert_y == 1 &&
           r.controls.sprint_toggle == 1 && r.controls.swap_triggers == 1 &&
           r.controls.swap_face == 1 && r.controls.deadzone == 0);
    assert(r.controls.ime_chat_confirm == 1);
    assert(r.controls.mouse_keyboard == 1 && r.controls.mouse_sensitivity == 2);
    assert(controls_binding(&r.controls, CTRL_PROFILE_MENU,
                            CTRL_MENU_INVENTORY) == CTRL_BTN_R1);
    assert(controls_binding(&r.controls, CTRL_PROFILE_GAME,
                            CTRL_GAME_JUMP) == CTRL_BTN_L3);
    assert(r.diagnostics.verbose_logs == 1);
    assert(r.profiles.count == 3 && r.profiles.active == 1);
    assert(strcmp(r.profiles.items[0].name, "Main") == 0);
    assert(r.profiles.items[0].color == PROFILE_COLOR_BLUE);
    assert(r.profiles.items[0].play_count == 1 &&
           r.profiles.items[0].last_played == 1970);
    assert(strcmp(r.profiles.items[1].name, "Fabric Pack") == 0);
    assert(profiles_is_fabric(&r.profiles.items[1]));
    assert(strcmp(r.profiles.items[1].fabric_loader, "0.20.1") == 0);
    assert(r.profiles.items[1].ram_mb == 1280);
    assert(r.profiles.items[1].color == PROFILE_COLOR_TEAL);
    assert(strcmp(r.profiles.items[1].jvm_args,
                  "-XX:+UseSerialGC -Dfoo=bar") == 0);
    assert(r.profiles.items[1].play_count == 2 &&
           r.profiles.items[1].last_played == 1797863401ull);
    assert(r.profiles.items[2].ram_mb == PROFILE_RAM_DEFAULT);
    assert(r.profiles.items[2].resolution_h == 720);
    assert(r.profiles.items[0].resolution_h == PROFILE_RESOLUTION_DEFAULT);
    assert(r.profiles.items[1].resolution_h == PROFILE_RESOLUTION_DEFAULT);
    assert(r.profiles.items[2].color == PROFILE_COLOR_AMBER);
    assert(r.profiles.items[0].graphics_backend == PROFILE_GRAPHICS_OPENGL);
    assert(r.profiles.items[1].graphics_backend == PROFILE_GRAPHICS_VULKAN);
    assert(r.profiles.items[2].graphics_backend == PROFILE_GRAPHICS_VULKAN);
    assert(r.profiles.items[0].performance == PROFILE_PERF_BALANCED);
    assert(r.profiles.items[1].performance == PROFILE_PERF_FAR);
    assert(r.profiles.items[2].performance == PROFILE_PERF_BALANCED);
    assert(r.profiles.items[0].online_skins == 1);
    assert(r.profiles.items[1].online_skins == 0);
    assert(r.profiles.items[2].online_skins == 0);
    assert(r.profiles.items[0].native_controller == 1);
    assert(r.profiles.items[1].native_controller == 0);
    assert(r.profiles.items[2].native_controller == 0);
    assert(r.profiles.items[2].play_count == PROFILE_PLAY_COUNT_MAX &&
           r.profiles.items[2].last_played == PROFILE_LAST_PLAYED_MAX);
    assert(r.profiles.tombstone_count == 1 &&
           strcmp(r.profiles.tombstones[0], "1.18.2") == 0);

    // Encode rejects invalid in-memory profile data instead of writing it.
    {
        TesselSettingsBackup bad = b;
        bad.profiles.count = 0;
        assert(!settings_backup_encode(&bad, text, SETTINGS_BACKUP_MAX_TEXT, err, sizeof(err)));
        assert(!settings_backup_encode(&b, text, 16, err, sizeof(err)));
        assert(!settings_backup_encode(NULL, text, sizeof(text), err, sizeof(err)));
        assert(!settings_backup_encode(&b, NULL, sizeof(text), err, sizeof(err)));
        TesselSettingsBackup bad2 = b;
        bad2.profiles.items[0].ram_mb = 4096;
        assert(!settings_backup_encode(&bad2, text, SETTINGS_BACKUP_MAX_TEXT, err, sizeof(err)));
        TesselSettingsBackup bad3 = b;
        snprintf(bad3.profiles.items[0].jvm_args,
                 sizeof(bad3.profiles.items[0].jvm_args), "-Xmx2048M");
        assert(!settings_backup_encode(&bad3, text, SETTINGS_BACKUP_MAX_TEXT, err, sizeof(err)));
        TesselSettingsBackup bad4 = b;
        bad4.profiles.items[0].color = 99;
        assert(!settings_backup_encode(&bad4, text, SETTINGS_BACKUP_MAX_TEXT, err, sizeof(err)));
        TesselSettingsBackup bad5 = b;
        bad5.profiles.items[0].resolution_h = 900;
        assert(!settings_backup_encode(&bad5, text, SETTINGS_BACKUP_MAX_TEXT, err, sizeof(err)));
        TesselSettingsBackup bad6 = b;
        bad6.profiles.items[0].performance = 99;
        assert(!settings_backup_encode(&bad6, text, SETTINGS_BACKUP_MAX_TEXT, err, sizeof(err)));
        TesselSettingsBackup bad7 = b;
        bad7.profiles.items[0].online_skins = 99;
        assert(!settings_backup_encode(&bad7, text, SETTINGS_BACKUP_MAX_TEXT, err, sizeof(err)));
        TesselSettingsBackup bad8 = b;
        bad8.profiles.items[0].native_controller = 99;
        assert(!settings_backup_encode(&bad8, text, SETTINGS_BACKUP_MAX_TEXT, err, sizeof(err)));
        TesselSettingsBackup bad9 = b;
        bad9.profiles.items[1].native_controller = 1;
        assert(!settings_backup_encode(&bad9, text, SETTINGS_BACKUP_MAX_TEXT, err, sizeof(err)));
        // Restore canonical encoded text for later tests.
        assert(settings_backup_encode(&b, text, sizeof(text), err, sizeof(err)));
    }

    // Forward compatibility: unknown keys (including secret-looking keys) are
    // ignored, omitted optional keys get defaults, active defaults to first.
    {
        const char *compat =
            "tessel_settings=1\n"
            "client_id=do-not-import\n"
            "account.refresh_token=do-not-import\n"
            "future.feature=1\n"
            "profile=One|1.20.1\n"
            "profile=Two|1.20.1|fabric|0.20.2\n";
        TesselSettingsBackup c;
        assert(settings_backup_decode(compat, &c, err, sizeof(err)));
        assert(c.controls.look_sensitivity == 1 && c.controls.invert_y == 0 &&
               c.controls.deadzone == 1);
        assert(c.controls.ime_chat_confirm == 0);
        assert(c.controls.mouse_keyboard == 0 && c.controls.mouse_sensitivity == 1);
        assert(c.diagnostics.verbose_logs == 0);
        assert(c.profiles.count == 2 && c.profiles.active == 0);
        assert(c.profiles.items[0].ram_mb == PROFILE_RAM_DEFAULT);
        assert(c.profiles.items[0].resolution_h == PROFILE_RESOLUTION_DEFAULT);
        assert(c.profiles.items[0].color == PROFILE_COLOR_BLUE);
        assert(c.profiles.items[1].color == PROFILE_COLOR_BLUE);
        assert(c.profiles.items[0].online_skins == 0);
        assert(c.profiles.items[1].online_skins == 0);
        assert(c.profiles.items[0].native_controller == 0);
        assert(c.profiles.items[1].native_controller == 0);
        assert(c.profiles.items[0].play_count == 0 &&
               c.profiles.items[0].last_played == 0);
        assert(profiles_is_fabric(&c.profiles.items[1]));
        char out2[SETTINGS_BACKUP_MAX_TEXT];
        assert(settings_backup_encode(&c, out2, sizeof(out2), err, sizeof(err)));
        std::string e2(out2);
        assert(!contains(e2, "do-not-import"));
        assert(!contains(e2, "client_id"));
        assert(!contains(e2, "future.feature"));
    }

    // Validation rejections.
    {
        const char *bad_cases[] = {
            "",
            "controls.invert_y=1\nprofile=One|1.20.1\n",
            "tessel_settings=2\nprofile=One|1.20.1\n",
            "tessel_settings=1\ntessel_settings=1\nprofile=One|1.20.1\n",
            "tessel_settings=1\nmalformed\nprofile=One|1.20.1\n",
            "tessel_settings=1\n=value\nprofile=One|1.20.1\n",
            "tessel_settings=1\ncontrols.invert_y=maybe\nprofile=One|1.20.1\n",
            "tessel_settings=1\ncontrols.look_sensitivity=ultra\nprofile=One|1.20.1\n",
            "tessel_settings=1\ncontrols.deadzone=huge\nprofile=One|1.20.1\n",
            "tessel_settings=1\ncontrols.ime_chat_confirm=maybe\nprofile=One|1.20.1\n",
            "tessel_settings=1\ncontrols.mouse_keyboard=maybe\nprofile=One|1.20.1\n",
            "tessel_settings=1\ncontrols.mouse_sensitivity=ultra\nprofile=One|1.20.1\n",
            "tessel_settings=1\ncontrols.bind.menu_inventory=bogus\nprofile=One|1.20.1\n",
            "tessel_settings=1\ndiagnostics.verbose_logs=2\nprofile=One|1.20.1\n",
            "tessel_settings=1\nprofile=One\n",
            "tessel_settings=1\nprofile=One|1.20.1|fabric|\n",
            "tessel_settings=1\nprofile=Bad/Name|1.20.1\n",
            "tessel_settings=1\nprofile=One|../x\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile=One|1.20.1\n",
            "tessel_settings=1\nprofile=One|1.20.1|quilt|1.0\n",
            "tessel_settings=1\nprofile=One|1.20.1\ntessel_settings=1\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.ram=One|4096\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.ram=One|abc\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.jvm_args=One|-Xmx2G\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.play_count=One|-1\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.play_count=One|1000000001\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.last_played=One|253402300800\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.last_played=One|abc\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.color=One|neon\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.resolution=One|900p\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.resolution=One\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.resolution=Missing|720p\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.resolution=Bad/Name|720p\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.color=One|Teal\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.color=One\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.color=Missing|blue\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.color=Bad/Name|blue\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.graphics=One|metal\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.graphics=One\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.graphics=Missing|opengl\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.graphics=Bad/Name|opengl\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.performance=One|ultra\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.performance=One\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.performance=Missing|far\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.performance=Bad/Name|low\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.online_skins=One|true\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.online_skins=One\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.online_skins=Missing|on\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.online_skins=Bad/Name|on\n",
            "tessel_settings=1\nprofile=One|1.21.11\nprofile.native_controller=One|true\n",
            "tessel_settings=1\nprofile=One|1.21.11\nprofile.native_controller=One\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.native_controller=One|on\n",
            "tessel_settings=1\nprofile=One|1.21.11\nprofile.native_controller=Missing|on\n",
            "tessel_settings=1\nprofile=One|1.21.11\nprofile.native_controller=Bad/Name|on\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.ram=Missing|512\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.ram=One\n",
            "tessel_settings=1\nprofile=One|1.20.1\nprofile.ram=Bad/Name|512\n",
            "tessel_settings=1\nprofile=One|1.20.1\nnoauto=../x\n",
            "tessel_settings=1\nprofile=One|1.20.1\nnoauto=1.20.1\nnoauto=1.20.1\n",
            "tessel_settings=1\nprofiles.active=Missing\nprofile=One|1.20.1\n",
            "tessel_settings=1\n"
        };
        for (size_t i = 0; i < sizeof(bad_cases) / sizeof(bad_cases[0]); i++) {
            TesselSettingsBackup tmp;
            char berr[192] = "";
            if (settings_backup_decode(bad_cases[i], &tmp, berr, sizeof(berr)))
                fprintf(stderr, "unexpected decode success at case %zu: %s\n", i, bad_cases[i]);
            assert(!settings_backup_decode(bad_cases[i], &tmp, berr, sizeof(berr)));
            assert(berr[0] != '\0');
            assert(strstr(berr, "line ") != NULL || strstr(berr, "header") != NULL ||
                   strstr(berr, "profiles") != NULL || strstr(berr, "active") != NULL);
        }
        // Too many profiles.
        std::string many = "tessel_settings=1\n";
        for (int i = 0; i < MAX_LAUNCH_PROFILES + 1; i++) {
            char line[96];
            snprintf(line, sizeof(line), "profile=P%d|1.20.1\n", i);
            many += line;
        }
        TesselSettingsBackup tmp;
        assert(!settings_backup_decode(many.c_str(), &tmp, err, sizeof(err)));
        // Too many tombstones.
        std::string tomb = "tessel_settings=1\nprofile=One|1.20.1\n";
        for (int i = 0; i < MAX_PROFILE_TOMBSTONES + 1; i++) {
            char line[96];
            snprintf(line, sizeof(line), "noauto=1.%d\n", i);
            tomb += line;
        }
        assert(!settings_backup_decode(tomb.c_str(), &tmp, err, sizeof(err)));
        // Oversized line and oversized text.
        std::string longline = "tessel_settings=1\n";
        longline.append(SETTINGS_BACKUP_MAX_LINE + 1, 'x');
        longline += "=1\nprofile=One|1.20.1\n";
        assert(!settings_backup_decode(longline.c_str(), &tmp, err, sizeof(err)));
        std::string huge(SETTINGS_BACKUP_MAX_TEXT + 1, 'a');
        assert(!settings_backup_decode(huge.c_str(), &tmp, err, sizeof(err)));
        assert(!settings_backup_decode(NULL, &tmp, err, sizeof(err)));
        assert(!settings_backup_decode(text, NULL, err, sizeof(err)));
    }

    // Whitespace/CRLF tolerated for canonical keys.
    {
        const char *ws =
            " tessel_settings = 1 \r\n"
            " controls.look_sensitivity = low \r\n"
            " controls.invert_y = on \r\n"
            " controls.ime_chat_confirm = on \r\n"
            " controls.mouse_keyboard = on \r\n"
            " controls.mouse_sensitivity = low \r\n"
            " diagnostics.verbose_logs = yes \r\n"
            " profiles.active = Two \r\n"
            " profile = One | 1.20.1 \r\n"
            " profile = Two | 1.21.11 | fabric | 0.20.2 \r\n"
            " profile.ram = Two | 1024 \r\n"
            " profile.color = Two | pink \r\n"
            " profile.resolution = Two | 720p \r\n"
            " profile.graphics = Two | opengl \r\n"
            " profile.online_skins = Two | on \r\n"
            " profile.native_controller = Two | on \r\n";
        TesselSettingsBackup w;
        assert(settings_backup_decode(ws, &w, err, sizeof(err)));
        assert(w.controls.look_sensitivity == 0 && w.controls.invert_y == 1);
        assert(w.controls.sprint_toggle == 0);
        assert(w.controls.ime_chat_confirm == 1);
        assert(w.controls.mouse_keyboard == 1 && w.controls.mouse_sensitivity == 0);
        assert(controls_binding(&w.controls, CTRL_PROFILE_MENU,
                                CTRL_MENU_INVENTORY) == CTRL_BTN_TRIANGLE);
        assert(controls_binding(&w.controls, CTRL_PROFILE_GAME,
                                CTRL_GAME_JUMP) == CTRL_BTN_CROSS);
        assert(w.diagnostics.verbose_logs == 1);
        assert(w.profiles.active == 1 && w.profiles.items[1].ram_mb == 1024);
        assert(w.profiles.items[0].color == PROFILE_COLOR_BLUE);
        assert(w.profiles.items[1].color == PROFILE_COLOR_PINK);
        assert(w.profiles.items[1].resolution_h == 720);
        assert(w.profiles.items[0].resolution_h == PROFILE_RESOLUTION_DEFAULT);
        assert(w.profiles.items[1].graphics_backend == PROFILE_GRAPHICS_OPENGL);
        assert(w.profiles.items[0].graphics_backend == PROFILE_GRAPHICS_VULKAN);
        assert(w.profiles.items[1].online_skins == 1);
        assert(w.profiles.items[0].online_skins == 0);
        assert(w.profiles.items[1].native_controller == 1);
        assert(w.profiles.items[0].native_controller == 0);
    }

    // Atomic backup file write/read, mode and no leftover temp files.
    char backup_path[512];
    snprintf(backup_path, sizeof(backup_path), "%s/settings_backup.cfg", root);
    // Decoy sensitive files in the same directory must never be included.
    char decoy[512];
    snprintf(decoy, sizeof(decoy), "%s/settings.cfg", root);
    write_file(decoy, "client_id=SUPER-SECRET-CLIENT-ID\n");
    snprintf(decoy, sizeof(decoy), "%s/account.json", root);
    write_file(decoy, "{\"mc_access_token\":\"SECRET-ACCESS\",\"refresh_token\":\"SECRET-REFRESH\"}\n");
    snprintf(decoy, sizeof(decoy), "%s/default_offline.json", root);
    write_file(decoy, "{\"name\":\"SecretOffline\",\"id\":\"SECRET-OFFLINE\"}\n");

    assert(settings_backup_write(backup_path, &b, err, sizeof(err)));
    struct stat bst;
    assert(stat(backup_path, &bst) == 0 && ((bst.st_mode & 0777) == 0644));
    assert(dir_count(root) == 4); // backup + 3 decoys, no temp files
    std::string backup_text = read_file(backup_path);
    assert(contains(backup_text, "tessel_settings=1\n"));
    static const char *secret_sentinels[] = {
        "SUPER-SECRET-CLIENT-ID", "SECRET-ACCESS", "SECRET-REFRESH",
        "SecretOffline", "SECRET-OFFLINE", "client_id", "refresh_token",
        "mc_access_token"
    };
    for (size_t i = 0; i < sizeof(secret_sentinels) / sizeof(secret_sentinels[0]); i++)
        assert(!contains(backup_text, secret_sentinels[i]));

    TesselSettingsBackup loaded;
    assert(settings_backup_read(backup_path, &loaded, err, sizeof(err)));
    assert(loaded.profiles.count == 3 && loaded.profiles.active == 1);
    assert(loaded.controls.deadzone == 0 && loaded.controls.ime_chat_confirm == 1 &&
           loaded.controls.mouse_keyboard == 1 &&
           loaded.controls.mouse_sensitivity == 2 &&
           loaded.diagnostics.verbose_logs == 1);
    // Overwrite existing backup atomically.
    TesselSettingsBackup b2;
    settings_backup_defaults(&b2);
    assert(settings_backup_write(backup_path, &b2, err, sizeof(err)));
    assert(settings_backup_read(backup_path, &loaded, err, sizeof(err)));
    assert(loaded.profiles.count == 1);

    // Write failure to a missing directory leaves no temp files.
    char missing[600];
    snprintf(missing, sizeof(missing), "%s/no_such_dir/settings_backup.cfg", root);
    char berr[192] = "";
    assert(!settings_backup_write(missing, &b, berr, sizeof(berr)));
    assert(berr[0] != '\0');

    // Read errors.
    char missing_read[600];
    snprintf(missing_read, sizeof(missing_read), "%s/nope.cfg", root);
    assert(!settings_backup_read(missing_read, &loaded, berr, sizeof(berr)));
    char empty_path[512];
    snprintf(empty_path, sizeof(empty_path), "%s/empty.cfg", root);
    write_file(empty_path, "");
    assert(!settings_backup_read(empty_path, &loaded, berr, sizeof(berr)));
    char nul_path[512];
    snprintf(nul_path, sizeof(nul_path), "%s/nul.cfg", root);
    {
        FILE *nf = fopen(nul_path, "wb");
        assert(nf);
        const char data[] = "tessel_settings=1\0profile=One|1.20.1\n";
        fwrite(data, 1, sizeof(data) - 1, nf);
        fclose(nf);
    }
    assert(!settings_backup_read(nul_path, &loaded, berr, sizeof(berr)));
    char big_path[512];
    snprintf(big_path, sizeof(big_path), "%s/big.cfg", root);
    {
        FILE *bf = fopen(big_path, "wb");
        assert(bf);
        std::string big(SETTINGS_BACKUP_MAX_TEXT + 1, 'x');
        fwrite(big.data(), 1, big.size(), bf);
        fclose(bf);
    }
    assert(!settings_backup_read(big_path, &loaded, berr, sizeof(berr)));
    assert(!settings_backup_read(root, &loaded, berr, sizeof(berr)));
    assert(!settings_backup_read(NULL, &loaded, berr, sizeof(berr)));
    assert(!settings_backup_read(backup_path, NULL, berr, sizeof(berr)));
    remove(empty_path);
    remove(nul_path);
    remove(big_path);
    remove(backup_path);
    remove(decoy);

    // Apply success to three explicit config paths.
    char dir[512];
    snprintf(dir, sizeof(dir), "%s/apply", root);
    assert(mkdir(dir, 0755) == 0);
    char cpath[600], dpath[600], ppath[600];
    snprintf(cpath, sizeof(cpath), "%s/controls.cfg", dir);
    snprintf(dpath, sizeof(dpath), "%s/diagnostics.cfg", dir);
    snprintf(ppath, sizeof(ppath), "%s/launch_profiles.cfg", dir);
    ControlSettings oldc;
    controls_defaults(&oldc);
    assert(controls_save(cpath, &oldc));
    DiagnosticsSettings oldd;
    diagnostics_defaults(&oldd);
    assert(diagnostics_save(dpath, &oldd));
    ProfileStore oldp;
    profiles_defaults(&oldp);
    assert(profiles_save(ppath, &oldp));

    assert(settings_backup_apply(&b, cpath, dpath, ppath, berr, sizeof(berr)));
    ControlSettings nc;
    DiagnosticsSettings nd;
    ProfileStore np;
    assert(controls_load(cpath, &nc));
    assert(diagnostics_load(dpath, &nd));
    assert(profiles_load(ppath, &np));
    assert(nc.look_sensitivity == 2 && nc.invert_y == 1 && nc.deadzone == 0);
    assert(nc.ime_chat_confirm == 1);
    assert(nc.mouse_keyboard == 1 && nc.mouse_sensitivity == 2);
    assert(controls_binding(&nc, CTRL_PROFILE_MENU, CTRL_MENU_INVENTORY) == CTRL_BTN_R1);
    assert(controls_binding(&nc, CTRL_PROFILE_GAME, CTRL_GAME_JUMP) == CTRL_BTN_L3);
    assert(nd.verbose_logs == 1);
    assert(np.count == 3 && np.active == 1);
    assert(np.items[0].color == PROFILE_COLOR_BLUE);
    assert(np.items[1].color == PROFILE_COLOR_TEAL);
    assert(np.items[2].color == PROFILE_COLOR_AMBER);
    assert(np.items[1].ram_mb == 1280);
    assert(strcmp(np.items[1].jvm_args, "-XX:+UseSerialGC -Dfoo=bar") == 0);
    assert(np.items[1].play_count == 2 &&
           np.items[1].last_played == 1797863401ull);
    assert(np.tombstone_count == 1);
    assert(dir_count(dir) == 3); // no temp leftovers

    // Apply rollback: force profiles_save failure after controls/diagnostics
    // were written; old contents must be restored and no temp files remain.
    TesselSettingsBackup badapply = b;
    badapply.controls.look_sensitivity = 0;
    badapply.diagnostics.verbose_logs = 0;
    badapply.profiles.count = 0; // profiles_save rejects this
    assert(!settings_backup_apply(&badapply, cpath, dpath, ppath, berr, sizeof(berr)));
    assert(berr[0] != '\0');
    assert(controls_load(cpath, &nc) && nc.look_sensitivity == 2 &&
           nc.ime_chat_confirm == 1);
    assert(diagnostics_load(dpath, &nd) && nd.verbose_logs == 1);
    assert(profiles_load(ppath, &np) && np.count == 3 && np.active == 1);
    assert(np.items[1].color == PROFILE_COLOR_TEAL);
    assert(np.items[2].color == PROFILE_COLOR_AMBER);
    assert(dir_count(dir) == 3);

    // Rollback when the original files did not exist removes newly written ones.
    char dir2[512];
    snprintf(dir2, sizeof(dir2), "%s/apply_missing", root);
    assert(mkdir(dir2, 0755) == 0);
    char cpath2[600], dpath2[600], ppath2[600];
    snprintf(cpath2, sizeof(cpath2), "%s/controls.cfg", dir2);
    snprintf(dpath2, sizeof(dpath2), "%s/diagnostics.cfg", dir2);
    snprintf(ppath2, sizeof(ppath2), "%s/launch_profiles.cfg", dir2);
    assert(!settings_backup_apply(&badapply, cpath2, dpath2, ppath2, berr, sizeof(berr)));
    assert(access(cpath2, F_OK) != 0);
    assert(access(dpath2, F_OK) != 0);
    assert(access(ppath2, F_OK) != 0);
    assert(dir_count(dir2) == 0);
    // Invalid arguments.
    assert(!settings_backup_apply(NULL, cpath, dpath, ppath, berr, sizeof(berr)));
    assert(!settings_backup_apply(&b, NULL, dpath, ppath, berr, sizeof(berr)));
    rmdir(dir2);
    remove(cpath);
    remove(dpath);
    remove(ppath);
    rmdir(dir);
    rmdir(root);
    std::printf("settings_backup self-check OK\n");
    return 0;
}
