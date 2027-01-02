#include "settings_backup.h"
#include "fs_util.h"
#include "mc_version.h"

#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

static void set_error(char *err, size_t err_sz, const char *msg) {
    if (err && err_sz) snprintf(err, err_sz, "%s", msg ? msg : "error");
}

static char *trim_in_place(char *s) {
    if (!s) return s;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' ||
                     s[n - 1] == '\r' || s[n - 1] == '\n'))
        s[--n] = '\0';
    return s;
}

static std::string trim_copy(const std::string &s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' ||
                     s[a] == '\n')) a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' ||
                     s[b - 1] == '\r' || s[b - 1] == '\n')) b--;
    return s.substr(a, b - a);
}

static bool parse_uint64_strict(const std::string &s, uint64_t max, uint64_t *out) {
    if (s.empty() || !out) return false;
    uint64_t v = 0;
    for (size_t i = 0; i < s.size(); i++) {
        char c = s[i];
        if (c < '0' || c > '9') return false;
        unsigned digit = (unsigned)(c - '0');
        if (v > (max - digit) / 10) return false;
        v = v * 10 + digit;
    }
    *out = v;
    return true;
}

static bool eq_nocase(const std::string &a, const char *b) {
    size_t i = 0;
    for (; i < a.size() && b[i]; i++) {
        unsigned char ca = (unsigned char)a[i];
        unsigned char cb = (unsigned char)b[i];
        if (ca >= 'A' && ca <= 'Z') ca = (unsigned char)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = (unsigned char)(cb - 'A' + 'a');
        if (ca != cb) return false;
    }
    return i == a.size() && b[i] == '\0';
}

static bool parse_bool01(const std::string &v, int *out) {
    if (!out) return false;
    if (v == "0" || eq_nocase(v, "off") || eq_nocase(v, "false") ||
        eq_nocase(v, "no")) {
        *out = 0;
        return true;
    }
    if (v == "1" || eq_nocase(v, "on") || eq_nocase(v, "true") ||
        eq_nocase(v, "yes")) {
        *out = 1;
        return true;
    }
    return false;
}

static bool parse_tristate(const std::string &v, const char *lo, const char *hi,
                           int *out) {
    if (!out) return false;
    if (v == "0" || v == lo) { *out = 0; return true; }
    if (v == "1" || v == "normal") { *out = 1; return true; }
    if (v == "2" || v == hi) { *out = 2; return true; }
    return false;
}

void settings_backup_defaults(TesselSettingsBackup *b) {
    if (!b) return;
    memset(b, 0, sizeof(*b));
    controls_defaults(&b->controls);
    diagnostics_defaults(&b->diagnostics);
    profiles_defaults(&b->profiles);
}

static void appendf(std::string &s, const char *fmt, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    s.append(buf);
}

bool settings_backup_encode(const TesselSettingsBackup *b, char *out,
                            size_t out_sz, char *err, size_t err_sz) {
    if (!b || !out || out_sz == 0) {
        set_error(err, err_sz, "invalid arguments");
        return false;
    }
    if (b->profiles.count <= 0 || b->profiles.count > MAX_LAUNCH_PROFILES) {
        set_error(err, err_sz, "invalid profile count");
        return false;
    }
    static const char *look_names[] = {"low", "normal", "high"};
    static const char *dz_names[] = {"small", "normal", "large"};
    int look_i = b->controls.look_sensitivity < 0
                     ? 0 : (b->controls.look_sensitivity > 2
                                ? 2 : b->controls.look_sensitivity);
    int dz_i = b->controls.deadzone < 0
                   ? 0 : (b->controls.deadzone > 2 ? 2 : b->controls.deadzone);
    int ms_i = b->controls.mouse_sensitivity < 0
                   ? 0 : (b->controls.mouse_sensitivity > 2
                              ? 2 : b->controls.mouse_sensitivity);

    std::string s;
    s.reserve(1024);
    s.append("tessel_settings=1\n");
    appendf(s, "controls.look_sensitivity=%s\n", look_names[look_i]);
    appendf(s, "controls.invert_y=%d\n", b->controls.invert_y ? 1 : 0);
    appendf(s, "controls.sprint_toggle=%d\n", b->controls.sprint_toggle ? 1 : 0);
    appendf(s, "controls.swap_triggers=%d\n", b->controls.swap_triggers ? 1 : 0);
    appendf(s, "controls.swap_face=%d\n", b->controls.swap_face ? 1 : 0);
    appendf(s, "controls.deadzone=%s\n", dz_names[dz_i]);
    appendf(s, "controls.ime_chat_confirm=%d\n",
            b->controls.ime_chat_confirm ? 1 : 0);
    appendf(s, "controls.mouse_keyboard=%d\n",
            b->controls.mouse_keyboard ? 1 : 0);
    appendf(s, "controls.mouse_sensitivity=%s\n", look_names[ms_i]);
    ControlSettings safe_controls = b->controls;
    controls_sanitize_bindings(&safe_controls);
    for (int profile = 0; profile < CTRL_PROFILE_COUNT; profile++) {
        int n = controls_action_count(profile);
        const int *arr = profile == CTRL_PROFILE_MENU
                             ? safe_controls.menu_bind
                             : safe_controls.game_bind;
        for (int a = 0; a < n; a++) {
            int btn = arr ? arr[a] : CTRL_BIND_DEFAULT;
            if (btn < 0 || btn >= CTRL_BTN_COUNT) continue;
            appendf(s, "controls.bind.%s=%s\n",
                    controls_action_key(profile, a),
                    controls_button_name(btn));
        }
    }
    appendf(s, "diagnostics.verbose_logs=%d\n",
            b->diagnostics.verbose_logs ? 1 : 0);

    int active = (b->profiles.active >= 0 && b->profiles.active < b->profiles.count)
                     ? b->profiles.active : 0;
    appendf(s, "profiles.active=%s\n", b->profiles.items[active].name);

    for (int i = 0; i < b->profiles.count; i++) {
        const LaunchProfile &p = b->profiles.items[i];
        if (!profiles_valid_name(p.name) || !profiles_valid_version(p.version) ||
            !profiles_valid_loader_pair(p.loader, p.fabric_loader)) {
            set_error(err, err_sz, "invalid profile entry");
            return false;
        }
        if (strcmp(p.loader, "fabric") == 0)
            appendf(s, "profile=%s|%s|fabric|%s\n", p.name, p.version,
                    p.fabric_loader);
        else
            appendf(s, "profile=%s|%s\n", p.name, p.version);
    }
    for (int i = 0; i < b->profiles.count; i++) {
        const LaunchProfile &p = b->profiles.items[i];
        if (!profiles_valid_ram(p.ram_mb)) {
            set_error(err, err_sz, "invalid profile RAM setting");
            return false;
        }
        if (!profiles_valid_resolution(p.resolution_h)) {
            set_error(err, err_sz, "invalid profile resolution");
            return false;
        }
        if (!profiles_valid_color((int)p.color)) {
            set_error(err, err_sz, "invalid profile color");
            return false;
        }
        if (!profiles_valid_graphics_backend((int)p.graphics_backend)) {
            set_error(err, err_sz, "invalid profile graphics backend");
            return false;
        }
        if (!profiles_valid_performance((int)p.performance)) {
            set_error(err, err_sz, "invalid profile performance preset");
            return false;
        }
        if (!profiles_valid_online_skins((int)p.online_skins)) {
            set_error(err, err_sz, "invalid profile online skins setting");
            return false;
        }
        if (!profiles_valid_native_controller((int)p.native_controller) ||
            (p.native_controller &&
             !mc_version_id_supports_native_controller(p.version))) {
            set_error(err, err_sz, "invalid profile native controller setting");
            return false;
        }
        if (p.ram_mb != PROFILE_RAM_DEFAULT)
            appendf(s, "profile.ram=%s|%d\n", p.name, p.ram_mb);
        if (p.resolution_h != PROFILE_RESOLUTION_DEFAULT)
            appendf(s, "profile.resolution=%s|%s\n", p.name,
                    profiles_resolution_name(p.resolution_h));
        if (p.graphics_backend != PROFILE_GRAPHICS_VULKAN)
            appendf(s, "profile.graphics=%s|%s\n", p.name,
                    profiles_graphics_backend_name((int)p.graphics_backend));
        if (p.performance != PROFILE_PERF_BALANCED)
            appendf(s, "profile.performance=%s|%s\n", p.name,
                    profiles_performance_name((int)p.performance));
        if (p.online_skins)
            appendf(s, "profile.online_skins=%s|%s\n", p.name,
                    profiles_online_skins_name((int)p.online_skins));
        if (p.native_controller &&
            mc_version_id_supports_native_controller(p.version))
            appendf(s, "profile.native_controller=%s|%s\n", p.name,
                    profiles_native_controller_name((int)p.native_controller));
        if (p.jvm_args[0]) {
            if (!profiles_valid_jvm_args(p.jvm_args)) {
                set_error(err, err_sz, "invalid profile JVM options");
                return false;
            }
            appendf(s, "profile.jvm_args=%s|%s\n", p.name, p.jvm_args);
        }
        if (p.color != PROFILE_COLOR_BLUE)
            appendf(s, "profile.color=%s|%s\n", p.name,
                    profiles_color_name((int)p.color));
        if (p.play_count > 0) {
            unsigned int pc = p.play_count > PROFILE_PLAY_COUNT_MAX
                                  ? PROFILE_PLAY_COUNT_MAX : p.play_count;
            appendf(s, "profile.play_count=%s|%u\n", p.name, pc);
        }
        if (p.last_played > 0) {
            uint64_t lp = p.last_played > PROFILE_LAST_PLAYED_MAX
                              ? PROFILE_LAST_PLAYED_MAX : p.last_played;
            appendf(s, "profile.last_played=%s|%llu\n", p.name,
                    (unsigned long long)lp);
        }
    }
    for (int i = 0; i < b->profiles.tombstone_count; i++) {
        const char *ver = b->profiles.tombstones[i];
        if (!profiles_valid_version(ver)) {
            set_error(err, err_sz, "invalid profile tombstone");
            return false;
        }
        appendf(s, "noauto=%s\n", ver);
    }
    if (s.size() >= SETTINGS_BACKUP_MAX_TEXT || s.size() >= out_sz) {
        set_error(err, err_sz, "backup data too large");
        return false;
    }
    memcpy(out, s.data(), s.size());
    out[s.size()] = '\0';
    return true;
}

bool settings_backup_decode(const char *text, TesselSettingsBackup *out,
                            char *err, size_t err_sz) {
    if (!text || !out) {
        set_error(err, err_sz, "invalid arguments");
        return false;
    }
    if (strlen(text) > SETTINGS_BACKUP_MAX_TEXT) {
        set_error(err, err_sz, "backup data too large");
        return false;
    }

    TesselSettingsBackup parsed;
    memset(parsed.profiles.items, 0, sizeof(parsed.profiles.items));
    controls_defaults(&parsed.controls);
    diagnostics_defaults(&parsed.diagnostics);
    memset(&parsed.profiles, 0, sizeof(parsed.profiles));
    parsed.profiles.active = -1;

    struct Keyed {
        std::string name;
        std::string value;
        int line;
    };
    std::vector<Keyed> ram_lines, resolution_lines, jvm_lines, play_lines,
        last_lines, color_lines, graphics_lines, performance_lines,
        online_skins_lines, native_controller_lines;
    std::string active_name;
    bool saw_header = false;
    bool saw_any = false;

    const char *cursor = text;
    int line_no = 0;
    while (*cursor) {
        line_no++;
        const char *nl = strchr(cursor, '\n');
        size_t len = nl ? (size_t)(nl - cursor) : strlen(cursor);
        if (len > SETTINGS_BACKUP_MAX_LINE) {
            char m[96];
            snprintf(m, sizeof(m), "line %d: line too long", line_no);
            set_error(err, err_sz, m);
            return false;
        }
        char line[SETTINGS_BACKUP_MAX_LINE + 1];
        memcpy(line, cursor, len);
        line[len] = '\0';
        if (len > 0 && line[len - 1] == '\r') line[--len] = '\0';
        cursor = nl ? nl + 1 : cursor + len;

        char *eq = strchr(line, '=');
        char *raw_line_start = line;
        while (*raw_line_start == ' ' || *raw_line_start == '\t')
            raw_line_start++;
        if (!*raw_line_start) continue;
        if (!eq) {
            char m[96];
            snprintf(m, sizeof(m), "line %d: expected key=value", line_no);
            set_error(err, err_sz, m);
            return false;
        }
        *eq = '\0';
        std::string key = trim_in_place(line);
        std::string val = trim_in_place(eq + 1);
        if (key.empty()) {
            char m[96];
            snprintf(m, sizeof(m), "line %d: empty key", line_no);
            set_error(err, err_sz, m);
            return false;
        }
        if (!saw_any) {
            saw_any = true;
            if (key != "tessel_settings") {
                set_error(err, err_sz, "missing tessel_settings header");
                return false;
            }
        }
        if (key == "tessel_settings") {
            if (saw_header) {
                char m[96];
                snprintf(m, sizeof(m), "line %d: duplicate header", line_no);
                set_error(err, err_sz, m);
                return false;
            }
            if (val != "1") {
                char m[120];
                snprintf(m, sizeof(m), "line %d: unsupported backup version", line_no);
                set_error(err, err_sz, m);
                return false;
            }
            saw_header = true;
            continue;
        }

        auto line_error = [&](const char *what) -> bool {
            char m[192];
            snprintf(m, sizeof(m), "line %d: %s", line_no, what);
            set_error(err, err_sz, m);
            return false;
        };

        if (key == "controls.look_sensitivity") {
            int v;
            if (!parse_tristate(val, "low", "high", &v))
                return line_error("invalid look_sensitivity");
            parsed.controls.look_sensitivity = v;
        } else if (key == "controls.invert_y" ||
                   key == "controls.sprint_toggle" ||
                   key == "controls.swap_triggers" ||
                   key == "controls.swap_face" ||
                   key == "controls.ime_chat_confirm" ||
                   key == "controls.mouse_keyboard") {
            int v;
            if (!parse_bool01(val, &v)) return line_error("invalid boolean");
            if (key == "controls.invert_y") parsed.controls.invert_y = v;
            else if (key == "controls.sprint_toggle")
                parsed.controls.sprint_toggle = v;
            else if (key == "controls.swap_triggers")
                parsed.controls.swap_triggers = v;
            else if (key == "controls.swap_face")
                parsed.controls.swap_face = v;
            else if (key == "controls.mouse_keyboard")
                parsed.controls.mouse_keyboard = v;
            else
                parsed.controls.ime_chat_confirm = v;
        } else if (key == "controls.mouse_sensitivity") {
            int v;
            if (!parse_tristate(val, "low", "high", &v))
                return line_error("invalid mouse_sensitivity");
            parsed.controls.mouse_sensitivity = v;
        } else if (key == "controls.deadzone") {
            int v;
            if (!parse_tristate(val, "small", "large", &v))
                return line_error("invalid deadzone");
            parsed.controls.deadzone = v;
        } else if (key.compare(0, 14, "controls.bind.") == 0) {
            const char *akey = key.c_str() + 14;
            bool matched = false;
            for (int profile = 0; profile < CTRL_PROFILE_COUNT && !matched;
                 profile++) {
                int n = controls_action_count(profile);
                int *arr = profile == CTRL_PROFILE_MENU
                               ? parsed.controls.menu_bind
                               : parsed.controls.game_bind;
                for (int a = 0; a < n; a++) {
                    if (strcmp(akey, controls_action_key(profile, a)) != 0)
                        continue;
                    matched = true;
                    int btn = controls_button_from_name(val.c_str());
                    if (btn < 0)
                        return line_error("invalid controller button");
                    arr[a] = btn;
                    break;
                }
            }
            if (!matched) {
                // Unknown binding keys are ignored for forward compatibility.
            }
        } else if (key == "diagnostics.verbose_logs") {
            int v;
            if (!parse_bool01(val, &v)) return line_error("invalid verbose_logs");
            parsed.diagnostics.verbose_logs = v;
        } else if (key == "profiles.active") {
            if (!profiles_valid_name(val.c_str()))
                return line_error("invalid active profile name");
            active_name = val;
        } else if (key == "profile") {
            std::vector<std::string> parts;
            size_t start = 0;
            for (;;) {
                size_t bar = val.find('|', start);
                if (bar == std::string::npos) {
                    parts.push_back(trim_copy(val.substr(start)));
                    break;
                }
                parts.push_back(trim_copy(val.substr(start, bar - start)));
                start = bar + 1;
                if (parts.size() >= 5) break;
            }
            if (parts.size() != 2 && parts.size() != 4)
                return line_error("profile must be name|version or name|version|fabric|loader");
            const std::string &name = parts[0];
            const std::string &version = parts[1];
            const char *loader = parts.size() == 4 ? parts[2].c_str() : "vanilla";
            const char *fabric_loader = parts.size() == 4 ? parts[3].c_str() : "";
            if (parts.size() == 4 && (!parts[2][0] || !parts[3][0]))
                return line_error("invalid loader fields");
            if (!profiles_valid_name(name.c_str()) ||
                !profiles_valid_version(version.c_str()) ||
                !profiles_valid_loader_pair(loader, fabric_loader))
                return line_error("invalid profile entry");
            if (profiles_find_name(&parsed.profiles, name.c_str()) >= 0)
                return line_error("duplicate profile name");
            if (parsed.profiles.count >= MAX_LAUNCH_PROFILES)
                return line_error("too many profiles");
            LaunchProfile &p = parsed.profiles.items[parsed.profiles.count++];
            memset(&p, 0, sizeof(p));
            snprintf(p.name, sizeof(p.name), "%s", name.c_str());
            snprintf(p.version, sizeof(p.version), "%s", version.c_str());
            snprintf(p.loader, sizeof(p.loader), "%s", loader);
            if (strcmp(loader, "fabric") == 0)
                snprintf(p.fabric_loader, sizeof(p.fabric_loader), "%s",
                         fabric_loader);
            p.ram_mb = PROFILE_RAM_DEFAULT;
            p.resolution_h = PROFILE_RESOLUTION_DEFAULT;
            p.color = PROFILE_COLOR_BLUE;
            p.graphics_backend = PROFILE_GRAPHICS_VULKAN;
            p.performance = PROFILE_PERF_BALANCED;
            p.online_skins = 0;
            p.native_controller = 0;
        } else if (key == "profile.ram" || key == "profile.resolution" ||
                   key == "profile.jvm_args" ||
                   key == "profile.play_count" ||
                   key == "profile.last_played" ||
                   key == "profile.color" ||
                   key == "profile.graphics" ||
                   key == "profile.performance" ||
                   key == "profile.online_skins" ||
                   key == "profile.native_controller") {
            size_t bar = val.find('|');
            if (bar == std::string::npos)
                return line_error("malformed profile setting");
            std::string name = trim_copy(val.substr(0, bar));
            std::string value = trim_copy(val.substr(bar + 1));
            if (!profiles_valid_name(name.c_str()))
                return line_error("invalid profile name");
            Keyed k;
            k.name = name;
            k.value = value;
            k.line = line_no;
            if (key == "profile.ram") ram_lines.push_back(k);
            else if (key == "profile.resolution")
                resolution_lines.push_back(k);
            else if (key == "profile.jvm_args") jvm_lines.push_back(k);
            else if (key == "profile.play_count") play_lines.push_back(k);
            else if (key == "profile.last_played") last_lines.push_back(k);
            else if (key == "profile.color") color_lines.push_back(k);
            else if (key == "profile.graphics") graphics_lines.push_back(k);
            else if (key == "profile.performance") performance_lines.push_back(k);
            else if (key == "profile.online_skins") online_skins_lines.push_back(k);
            else native_controller_lines.push_back(k);
        } else if (key == "noauto") {
            if (!profiles_valid_version(val.c_str()))
                return line_error("invalid noauto version");
            if (profiles_is_tombstoned(&parsed.profiles, val.c_str()))
                return line_error("duplicate noauto version");
            if (parsed.profiles.tombstone_count >= MAX_PROFILE_TOMBSTONES)
                return line_error("too many noauto entries");
            snprintf(parsed.profiles.tombstones[parsed.profiles.tombstone_count++],
                     PROFILE_VERSION_MAX, "%s", val.c_str());
        } else {
            // Unknown keys are ignored for forward compatibility and are never
            // applied (strict allowlist).
        }
    }

    if (!saw_header) {
        set_error(err, err_sz, "missing tessel_settings header");
        return false;
    }
    if (parsed.profiles.count <= 0) {
        set_error(err, err_sz, "backup contains no profiles");
        return false;
    }

    auto apply_keyed_error = [&](const Keyed &k, const char *what) -> bool {
        char m[192];
        snprintf(m, sizeof(m), "line %d: %s", k.line, what);
        set_error(err, err_sz, m);
        return false;
    };
    for (size_t i = 0; i < ram_lines.size(); i++) {
        const Keyed &k = ram_lines[i];
        int pi = profiles_find_name(&parsed.profiles, k.name.c_str());
        if (pi < 0) {
            if (!apply_keyed_error(k, "ram setting for unknown profile")) return false;
            continue;
        }
        uint64_t v = 0;
        if (!parse_uint64_strict(k.value, (uint64_t)PROFILE_RAM_MAX, &v) ||
            !profiles_valid_ram((int)v)) {
            if (!apply_keyed_error(k, "invalid profile RAM")) return false;
            continue;
        }
        parsed.profiles.items[pi].ram_mb = (int)v;
    }
    for (size_t i = 0; i < resolution_lines.size(); i++) {
        const Keyed &k = resolution_lines[i];
        int pi = profiles_find_name(&parsed.profiles, k.name.c_str());
        if (pi < 0) {
            if (!apply_keyed_error(k, "resolution setting for unknown profile"))
                return false;
            continue;
        }
        int rh = profiles_resolution_from_name(k.value.c_str());
        if (!profiles_valid_resolution(rh)) {
            if (!apply_keyed_error(k, "invalid profile resolution")) return false;
            continue;
        }
        parsed.profiles.items[pi].resolution_h = rh;
    }
    for (size_t i = 0; i < jvm_lines.size(); i++) {
        const Keyed &k = jvm_lines[i];
        int pi = profiles_find_name(&parsed.profiles, k.name.c_str());
        if (pi < 0) {
            if (!apply_keyed_error(k, "jvm_args setting for unknown profile")) return false;
            continue;
        }
        if (!profiles_valid_jvm_args(k.value.c_str())) {
            if (!apply_keyed_error(k, "invalid profile JVM options")) return false;
            continue;
        }
        snprintf(parsed.profiles.items[pi].jvm_args,
                 sizeof(parsed.profiles.items[pi].jvm_args), "%s",
                 k.value.c_str());
    }
    for (size_t i = 0; i < play_lines.size(); i++) {
        const Keyed &k = play_lines[i];
        int pi = profiles_find_name(&parsed.profiles, k.name.c_str());
        if (pi < 0) {
            if (!apply_keyed_error(k, "play_count for unknown profile")) return false;
            continue;
        }
        uint64_t v = 0;
        if (!parse_uint64_strict(k.value, PROFILE_PLAY_COUNT_MAX, &v)) {
            if (!apply_keyed_error(k, "invalid play_count")) return false;
            continue;
        }
        parsed.profiles.items[pi].play_count = (unsigned int)v;
    }
    for (size_t i = 0; i < last_lines.size(); i++) {
        const Keyed &k = last_lines[i];
        int pi = profiles_find_name(&parsed.profiles, k.name.c_str());
        if (pi < 0) {
            if (!apply_keyed_error(k, "last_played for unknown profile")) return false;
            continue;
        }
        uint64_t v = 0;
        if (!parse_uint64_strict(k.value, PROFILE_LAST_PLAYED_MAX, &v)) {
            if (!apply_keyed_error(k, "invalid last_played")) return false;
            continue;
        }
        parsed.profiles.items[pi].last_played = v;
    }
    for (size_t i = 0; i < color_lines.size(); i++) {
        const Keyed &k = color_lines[i];
        int pi = profiles_find_name(&parsed.profiles, k.name.c_str());
        if (pi < 0) {
            if (!apply_keyed_error(k, "color for unknown profile")) return false;
            continue;
        }
        int cid = profiles_color_from_name(k.value.c_str());
        if (!profiles_valid_color(cid)) {
            if (!apply_keyed_error(k, "invalid profile color")) return false;
            continue;
        }
        parsed.profiles.items[pi].color = (unsigned char)cid;
    }
    for (size_t i = 0; i < graphics_lines.size(); i++) {
        const Keyed &k = graphics_lines[i];
        int pi = profiles_find_name(&parsed.profiles, k.name.c_str());
        if (pi < 0) {
            if (!apply_keyed_error(k, "graphics setting for unknown profile"))
                return false;
            continue;
        }
        int backend = profiles_graphics_backend_from_name(k.value.c_str());
        if (!profiles_valid_graphics_backend(backend)) {
            if (!apply_keyed_error(k, "invalid profile graphics backend"))
                return false;
            continue;
        }
        parsed.profiles.items[pi].graphics_backend = (unsigned char)backend;
    }
    for (size_t i = 0; i < performance_lines.size(); i++) {
        const Keyed &k = performance_lines[i];
        int pi = profiles_find_name(&parsed.profiles, k.name.c_str());
        if (pi < 0) {
            if (!apply_keyed_error(k, "performance setting for unknown profile"))
                return false;
            continue;
        }
        int perf = profiles_performance_from_name(k.value.c_str());
        if (!profiles_valid_performance(perf)) {
            if (!apply_keyed_error(k, "invalid profile performance preset"))
                return false;
            continue;
        }
        parsed.profiles.items[pi].performance = (unsigned char)perf;
    }
    for (size_t i = 0; i < online_skins_lines.size(); i++) {
        const Keyed &k = online_skins_lines[i];
        int pi = profiles_find_name(&parsed.profiles, k.name.c_str());
        if (pi < 0) {
            if (!apply_keyed_error(k, "online skins setting for unknown profile"))
                return false;
            continue;
        }
        int enabled = profiles_online_skins_from_name(k.value.c_str());
        if (!profiles_valid_online_skins(enabled)) {
            if (!apply_keyed_error(k, "invalid profile online skins setting"))
                return false;
            continue;
        }
        parsed.profiles.items[pi].online_skins = (unsigned char)enabled;
    }
    for (size_t i = 0; i < native_controller_lines.size(); i++) {
        const Keyed &k = native_controller_lines[i];
        int pi = profiles_find_name(&parsed.profiles, k.name.c_str());
        if (pi < 0) {
            if (!apply_keyed_error(k, "native controller setting for unknown profile"))
                return false;
            continue;
        }
        int enabled = profiles_native_controller_from_name(k.value.c_str());
        if (!profiles_valid_native_controller(enabled)) {
            if (!apply_keyed_error(k, "invalid profile native controller setting"))
                return false;
            continue;
        }
        if (!mc_version_id_supports_native_controller(
                parsed.profiles.items[pi].version)) {
            if (!apply_keyed_error(k, "native controller setting for unsupported version"))
                return false;
            continue;
        }
        parsed.profiles.items[pi].native_controller = (unsigned char)enabled;
    }
    parsed.profiles.active = 0;
    if (!active_name.empty()) {
        int ai = profiles_find_name(&parsed.profiles, active_name.c_str());
        if (ai < 0) {
            set_error(err, err_sz, "active profile not found in backup");
            return false;
        }
        parsed.profiles.active = ai;
    }
    controls_sanitize_bindings(&parsed.controls);
    *out = parsed;
    return true;
}

static bool write_atomic_bytes(const char *path, const char *data, size_t len,
                               char *err, size_t err_sz) {
    if (!path || !path[0] || !data) {
        set_error(err, err_sz, "invalid file path");
        return false;
    }
    char tmp[560];
    int tfd = tessel_open_atomic_temp(path, tmp, sizeof(tmp), 0644);
    if (tfd < 0) {
        set_error(err, err_sz, "could not create backup temp file");
        return false;
    }
    FILE *f = fdopen(tfd, "wb");
    if (!f) {
        close(tfd);
        unlink(tmp);
        set_error(err, err_sz, "could not open backup temp file");
        return false;
    }
    bool ok = fwrite(data, 1, len, f) == len;
    if (ok && fflush(f) != 0) ok = false;
    if (ok && fsync(fileno(f)) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok || rename(tmp, path) != 0) {
        unlink(tmp);
        set_error(err, err_sz, "could not write backup file");
        return false;
    }
    return true;
}

bool settings_backup_write(const char *path, const TesselSettingsBackup *b,
                           char *err, size_t err_sz) {
    std::vector<char> buf(SETTINGS_BACKUP_MAX_TEXT);
    if (!settings_backup_encode(b, buf.data(), buf.size(), err, err_sz))
        return false;
    return write_atomic_bytes(path, buf.data(), strlen(buf.data()), err, err_sz);
}

bool settings_backup_read(const char *path, TesselSettingsBackup *out,
                          char *err, size_t err_sz) {
    if (!out || !path || !path[0]) {
        set_error(err, err_sz, "invalid backup path");
        return false;
    }
    unsigned short mode = 0;
    if (!tessel_lstat_mode(path, &mode)) {
        set_error(err, err_sz, "backup file not found");
        return false;
    }
    if (!S_ISREG((mode_t)mode)) {
        set_error(err, err_sz, "backup file is not a regular file");
        return false;
    }
    long long sz = 0;
    if (!tessel_file_size(path, &sz)) {
        set_error(err, err_sz, "could not read backup file");
        return false;
    }
    if (sz <= 0) {
        set_error(err, err_sz, "backup file is empty");
        return false;
    }
    if (sz > (long long)SETTINGS_BACKUP_MAX_TEXT) {
        set_error(err, err_sz, "backup file is too large");
        return false;
    }
    FILE *f = fopen(path, "rb");
    if (!f) {
        set_error(err, err_sz, "could not open backup file");
        return false;
    }
    std::string data((size_t)sz + 1, '\0');
    size_t n = fread(&data[0], 1, (size_t)sz, f);
    fclose(f);
    if (n != (size_t)sz) {
        set_error(err, err_sz, "could not read backup file");
        return false;
    }
    data[n] = '\0';
    if (strlen(data.c_str()) != n) {
        set_error(err, err_sz, "backup file contains NUL byte");
        return false;
    }
    return settings_backup_decode(data.c_str(), out, err, err_sz);
}

struct RawFileSnapshot {
    bool existed;
    std::string bytes;
};

static bool snapshot_file(const char *path, RawFileSnapshot *snap, char *err,
                          size_t err_sz) {
    snap->existed = false;
    snap->bytes.clear();
    unsigned short mode = 0;
    if (!tessel_lstat_mode(path, &mode)) {
        if (errno == ENOENT) return true;
        set_error(err, err_sz, "could not inspect existing settings file");
        return false;
    }
    if (!S_ISREG((mode_t)mode)) {
        set_error(err, err_sz, "existing settings path is not a regular file");
        return false;
    }
    long long sz = 0;
    if (!tessel_file_size(path, &sz) || sz < 0 || sz > 1024 * 1024) {
        set_error(err, err_sz, "could not read existing settings file");
        return false;
    }
    FILE *f = fopen(path, "rb");
    if (!f) {
        set_error(err, err_sz, "could not open existing settings file");
        return false;
    }
    snap->bytes.resize((size_t)sz);
    size_t n = sz > 0 ? fread(&snap->bytes[0], 1, (size_t)sz, f) : 0;
    fclose(f);
    if (n != (size_t)sz) {
        set_error(err, err_sz, "could not read existing settings file");
        return false;
    }
    snap->existed = true;
    return true;
}

static void restore_snapshot(const char *path, const RawFileSnapshot &snap) {
    if (snap.existed) {
        char ignored[16];
        const char *data = snap.bytes.empty() ? "" : snap.bytes.data();
        write_atomic_bytes(path, data, snap.bytes.size(), ignored, sizeof(ignored));
    } else {
        unlink(path);
    }
}

bool settings_backup_apply(const TesselSettingsBackup *b,
                           const char *controls_path,
                           const char *diagnostics_path,
                           const char *profiles_path,
                           char *err, size_t err_sz) {
    if (!b || !controls_path || !diagnostics_path || !profiles_path) {
        set_error(err, err_sz, "invalid arguments");
        return false;
    }
    RawFileSnapshot old_controls, old_diagnostics, old_profiles;
    if (!snapshot_file(controls_path, &old_controls, err, err_sz)) return false;
    if (!snapshot_file(diagnostics_path, &old_diagnostics, err, err_sz))
        return false;
    if (!snapshot_file(profiles_path, &old_profiles, err, err_sz)) return false;

    if (!controls_save(controls_path, &b->controls)) {
        set_error(err, err_sz, "could not save controls.cfg");
        return false;
    }
    if (!diagnostics_save(diagnostics_path, &b->diagnostics)) {
        restore_snapshot(controls_path, old_controls);
        set_error(err, err_sz, "could not save diagnostics.cfg");
        return false;
    }
    if (!profiles_save(profiles_path, &b->profiles)) {
        restore_snapshot(diagnostics_path, old_diagnostics);
        restore_snapshot(controls_path, old_controls);
        set_error(err, err_sz, "could not save launch_profiles.cfg");
        return false;
    }
    return true;
}
