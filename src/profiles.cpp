#include "profiles.h"
#include "fabric_codec.h"
#include "fs_util.h"
#include "mc_install.h"
#include "mc_version.h"
#include "profile_perms.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <vector>

static char *trim_line(char *s) {
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' ||
                     s[n - 1] == '\r' || s[n - 1] == '\n'))
        s[--n] = '\0';
    return s;
}

bool profiles_valid_name(const char *name) {
    if (!name || !name[0]) return false;
    size_t n = strlen(name);
    if (n >= PROFILE_NAME_MAX) return false;
    if (name[0] == ' ' || name[n - 1] == ' ') return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x20 || c == 0x7f || c == '|' || c == '/' || c == '\\') return false;
    }
    return true;
}

static bool valid_name(const char *name) {
    return profiles_valid_name(name);
}

bool profiles_valid_version(const char *version) {
    if (!version || !version[0]) return false;
    size_t n = strlen(version);
    if (n >= PROFILE_VERSION_MAX) return false;
    if (version[0] == '.' || version[0] == ' ' || version[n - 1] == ' ')
        return false;
    for (size_t i = 0; i < n; i++) {
        char c = version[i];
        // Match the manifest identifier charset accepted by mc_id_valid:
        // real Mojang snapshots include spaces ("1.14 Pre-Release 1",
        // "3D Shareware v1.34") and '+' can appear in test/odd IDs. Reject
        // ".." so the value stays safe as a path component.
        if (c == '.' && i + 1 < n && version[i + 1] == '.') return false;
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '.' || c == '_' ||
                  c == '-' || c == '+' || c == ' ';
        if (!ok) return false;
    }
    return true;
}

bool profiles_valid_ram(int ram_mb) {
    return ram_mb >= PROFILE_RAM_MIN && ram_mb <= PROFILE_RAM_MAX;
}

bool profiles_valid_jvm_args(const char *args) {
    return tessel_jvm_args_parse(args, NULL, NULL, 0);
}

bool profiles_valid_resolution(int height) {
    return height == 1080 || height == 720;
}

int profiles_resolution_width(int height) {
    return height == 720 ? 1280 : 1920;
}

const char *profiles_resolution_name(int height) {
    return height == 720 ? "720p" : "1080p";
}

const char *profiles_resolution_label(int height) {
    return height == 720 ? "1280x720 (720p)" : "1920x1080 (1080p)";
}

int profiles_resolution_from_name(const char *name) {
    if (!name) return -1;
    if (strcmp(name, "720p") == 0 || strcmp(name, "1280x720") == 0) return 720;
    if (strcmp(name, "1080p") == 0 || strcmp(name, "1920x1080") == 0) return 1080;
    return -1;
}

int profiles_next_resolution(int current) {
    return current == 1080 ? 720 : 1080;
}

bool profiles_valid_loader_pair(const char *loader, const char *fabric_loader) {
    if (!loader || !loader[0] || strcmp(loader, "vanilla") == 0) return true;
    if (strcmp(loader, "fabric") != 0) return false;
    return fabric_loader &&
           fabric_loader_version_valid(fabric_loader, PROFILE_FABRIC_LOADER_MAX);
}

static bool valid_loader_pair(const char *loader, const char *fabric_loader) {
    return profiles_valid_loader_pair(loader, fabric_loader);
}

static bool parse_uint64_strict(const char *s, uint64_t max, uint64_t *out) {
    if (!s || !s[0] || !out) return false;
    uint64_t v = 0;
    for (const char *p = s; *p; p++) {
        if (*p < '0' || *p > '9') return false;
        unsigned digit = (unsigned)(*p - '0');
        if (v > (max - digit) / 10) return false;
        v = v * 10 + digit;
    }
    *out = v;
    return true;
}

void profiles_record_launch(ProfileStore *s, int index, uint64_t wall_seconds) {
    if (!s || index < 0 || index >= s->count) return;
    LaunchProfile &p = s->items[index];
    if (p.play_count < PROFILE_PLAY_COUNT_MAX) p.play_count++;
    if (wall_seconds > 0) {
        p.last_played = wall_seconds > PROFILE_LAST_PLAYED_MAX
                            ? PROFILE_LAST_PLAYED_MAX : wall_seconds;
    }
}

void profiles_format_last_played(uint64_t unix_seconds, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    if (unix_seconds == 0 || unix_seconds > PROFILE_LAST_PLAYED_MAX) {
        snprintf(out, out_sz, "Never");
        return;
    }
    uint64_t days = unix_seconds / 86400ull;
    unsigned rem = (unsigned)(unix_seconds % 86400ull);
    // Howard Hinnant civil_from_days, proleptic Gregorian calendar.
    int64_t z = (int64_t)days + 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t y = (int64_t)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned d = doy - (153 * mp + 2) / 5 + 1;
    unsigned m = mp < 10 ? mp + 3 : mp - 9;
    y += (m <= 2);
    snprintf(out, out_sz, "%04lld-%02u-%02u %02u:%02u UTC",
             (long long)y, m, d, rem / 3600u, (rem % 3600u) / 60u);
}

static const char *const PROFILE_COLOR_NAMES[PROFILE_COLOR_COUNT] = {
    "blue", "teal", "green", "amber", "orange", "pink", "purple", "gray"
};
static const char *const PROFILE_COLOR_LABELS[PROFILE_COLOR_COUNT] = {
    "Blue", "Teal", "Green", "Amber", "Orange", "Pink", "Purple", "Gray"
};

bool profiles_valid_color(int color_id) {
    return color_id >= 0 && color_id < PROFILE_COLOR_COUNT;
}

const char *profiles_color_name(int color_id) {
    return profiles_valid_color(color_id) ? PROFILE_COLOR_NAMES[color_id] : "";
}

const char *profiles_color_label(int color_id) {
    return profiles_valid_color(color_id) ? PROFILE_COLOR_LABELS[color_id]
                                          : PROFILE_COLOR_LABELS[0];
}

int profiles_color_from_name(const char *name) {
    if (!name || !name[0]) return -1;
    for (int i = 0; i < PROFILE_COLOR_COUNT; i++) {
        if (strcmp(name, PROFILE_COLOR_NAMES[i]) == 0) return i;
    }
    return -1;
}

int profiles_next_color(int current) {
    if (!profiles_valid_color(current)) return PROFILE_COLOR_BLUE;
    return (current + 1) % PROFILE_COLOR_COUNT;
}

bool profiles_set_color(ProfileStore *s, int index, int color_id) {
    if (!s || index < 0 || index >= s->count || !profiles_valid_color(color_id))
        return false;
    s->items[index].color = (unsigned char)color_id;
    return true;
}

static const char *const PROFILE_GRAPHICS_NAMES[2] = {"vulkan", "opengl"};
static const char *const PROFILE_GRAPHICS_LABELS[2] = {
    "Vulkan", "OpenGL (Experimental)"
};

bool profiles_valid_graphics_backend(int backend) {
    return backend == PROFILE_GRAPHICS_VULKAN ||
           backend == PROFILE_GRAPHICS_OPENGL;
}

const char *profiles_graphics_backend_name(int backend) {
    return profiles_valid_graphics_backend(backend)
               ? PROFILE_GRAPHICS_NAMES[backend] : "";
}

const char *profiles_graphics_backend_label(int backend) {
    return profiles_valid_graphics_backend(backend)
               ? PROFILE_GRAPHICS_LABELS[backend] : PROFILE_GRAPHICS_LABELS[0];
}

int profiles_graphics_backend_from_name(const char *name) {
    if (!name || !name[0]) return -1;
    for (int i = 0; i < 2; i++) {
        if (strcmp(name, PROFILE_GRAPHICS_NAMES[i]) == 0) return i;
    }
    return -1;
}

int profiles_next_graphics_backend(int current) {
    return current == PROFILE_GRAPHICS_OPENGL ? PROFILE_GRAPHICS_VULKAN
                                              : PROFILE_GRAPHICS_OPENGL;
}

bool profiles_set_graphics_backend(ProfileStore *s, int index, int backend) {
    if (!s || index < 0 || index >= s->count ||
        !profiles_valid_graphics_backend(backend))
        return false;
    s->items[index].graphics_backend = (unsigned char)backend;
    return true;
}

static const char *const PROFILE_PERF_NAMES[4] = {
    "balanced", "low", "far", "keep"
};
static const char *const PROFILE_PERF_LABELS[4] = {
    "Balanced", "Low", "Far", "Keep my own"
};

bool profiles_valid_performance(int performance) {
    return performance >= PROFILE_PERF_BALANCED &&
           performance <= PROFILE_PERF_KEEP;
}

const char *profiles_performance_name(int performance) {
    return profiles_valid_performance(performance)
               ? PROFILE_PERF_NAMES[performance] : PROFILE_PERF_NAMES[0];
}

const char *profiles_performance_label(int performance) {
    return profiles_valid_performance(performance)
               ? PROFILE_PERF_LABELS[performance] : PROFILE_PERF_LABELS[0];
}

int profiles_performance_from_name(const char *name) {
    if (!name || !name[0]) return -1;
    for (int i = 0; i < 4; i++) {
        if (strcmp(name, PROFILE_PERF_NAMES[i]) == 0) return i;
    }
    return -1;
}

int profiles_next_performance(int current) {
    if (!profiles_valid_performance(current))
        return PROFILE_PERF_BALANCED;
    // Presentation order: Low, Balanced, Far, Keep my own.
    switch (current) {
    case PROFILE_PERF_LOW: return PROFILE_PERF_BALANCED;
    case PROFILE_PERF_BALANCED: return PROFILE_PERF_FAR;
    case PROFILE_PERF_FAR: return PROFILE_PERF_KEEP;
    case PROFILE_PERF_KEEP: return PROFILE_PERF_LOW;
    default: return PROFILE_PERF_BALANCED;
    }
}

bool profiles_set_performance(ProfileStore *s, int index, int performance) {
    if (!s || index < 0 || index >= s->count ||
        !profiles_valid_performance(performance))
        return false;
    s->items[index].performance = (unsigned char)performance;
    return true;
}

static const char *const PROFILE_ONLINE_SKINS_NAMES[2] = {"off", "on"};
static const char *const PROFILE_ONLINE_SKINS_LABELS[2] = {"Off", "On"};

bool profiles_valid_online_skins(int enabled) {
    return enabled == 0 || enabled == 1;
}

const char *profiles_online_skins_name(int enabled) {
    return profiles_valid_online_skins(enabled)
               ? PROFILE_ONLINE_SKINS_NAMES[enabled] : "";
}

const char *profiles_online_skins_label(int enabled) {
    return profiles_valid_online_skins(enabled)
               ? PROFILE_ONLINE_SKINS_LABELS[enabled]
               : PROFILE_ONLINE_SKINS_LABELS[0];
}

int profiles_online_skins_from_name(const char *name) {
    if (!name || !name[0]) return -1;
    for (int i = 0; i < 2; i++) {
        if (strcmp(name, PROFILE_ONLINE_SKINS_NAMES[i]) == 0) return i;
    }
    return -1;
}

int profiles_next_online_skins(int current) {
    if (!profiles_valid_online_skins(current)) return 0;
    return current ? 0 : 1;
}

bool profiles_set_online_skins(ProfileStore *s, int index, int enabled) {
    if (!s || index < 0 || index >= s->count ||
        !profiles_valid_online_skins(enabled))
        return false;
    s->items[index].online_skins = (unsigned char)enabled;
    return true;
}

static const char *const PROFILE_NATIVE_CONTROLLER_NAMES[2] = {"off", "on"};
static const char *const PROFILE_NATIVE_CONTROLLER_LABELS[2] = {"Off", "On"};

bool profiles_valid_native_controller(int enabled) {
    return enabled == 0 || enabled == 1;
}

const char *profiles_native_controller_name(int enabled) {
    return profiles_valid_native_controller(enabled)
               ? PROFILE_NATIVE_CONTROLLER_NAMES[enabled] : "";
}

const char *profiles_native_controller_label(int enabled) {
    return profiles_valid_native_controller(enabled)
               ? PROFILE_NATIVE_CONTROLLER_LABELS[enabled]
               : PROFILE_NATIVE_CONTROLLER_LABELS[0];
}

int profiles_native_controller_from_name(const char *name) {
    if (!name || !name[0]) return -1;
    for (int i = 0; i < 2; i++) {
        if (strcmp(name, PROFILE_NATIVE_CONTROLLER_NAMES[i]) == 0) return i;
    }
    return -1;
}

int profiles_next_native_controller(int current) {
    if (!profiles_valid_native_controller(current)) return 0;
    return current ? 0 : 1;
}

bool profiles_set_native_controller(ProfileStore *s, int index, int enabled) {
    if (!s || index < 0 || index >= s->count ||
        !profiles_valid_native_controller(enabled))
        return false;
    s->items[index].native_controller = (unsigned char)enabled;
    return true;
}

void profiles_defaults(ProfileStore *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    snprintf(s->items[0].name, sizeof(s->items[0].name), "%s", MC_VERSION_ID);
    snprintf(s->items[0].version, sizeof(s->items[0].version), "%s", MC_VERSION_ID);
    snprintf(s->items[0].loader, sizeof(s->items[0].loader), "vanilla");
    s->items[0].ram_mb = PROFILE_RAM_DEFAULT;
    s->items[0].resolution_h = PROFILE_RESOLUTION_DEFAULT;
    s->items[0].color = PROFILE_COLOR_BLUE;
    s->items[0].graphics_backend = PROFILE_GRAPHICS_VULKAN;
    s->items[0].performance = PROFILE_PERF_BALANCED;
    s->items[0].online_skins = 0;
    s->items[0].native_controller = 0;
    s->count = 1;
    s->active = 0;
}

int profiles_find_name(const ProfileStore *s, const char *name) {
    if (!s || !name) return -1;
    for (int i = 0; i < s->count; i++) {
        if (strcmp(s->items[i].name, name) == 0) return i;
    }
    return -1;
}

int profiles_find_version(const ProfileStore *s, const char *version) {
    if (!s || !version) return -1;
    for (int i = 0; i < s->count; i++) {
        if (strcmp(s->items[i].version, version) == 0) return i;
    }
    return -1;
}

bool profiles_add_ex(ProfileStore *s, const char *name, const char *version,
                     const char *loader, const char *fabric_loader) {
    if (!s || !valid_name(name) || !profiles_valid_version(version)) return false;
    const char *ld = (loader && loader[0]) ? loader : "vanilla";
    if (!valid_loader_pair(ld, fabric_loader)) return false;
    if (profiles_find_name(s, name) >= 0) return false;
    if (s->count >= MAX_LAUNCH_PROFILES) return false;
    LaunchProfile &p = s->items[s->count];
    memset(&p, 0, sizeof(p));
    snprintf(p.name, sizeof(p.name), "%s", name);
    snprintf(p.version, sizeof(p.version), "%s", version);
    snprintf(p.loader, sizeof(p.loader), "%s", ld);
    if (strcmp(ld, "fabric") == 0)
        snprintf(p.fabric_loader, sizeof(p.fabric_loader), "%s",
                 fabric_loader ? fabric_loader : "");
    p.ram_mb = PROFILE_RAM_DEFAULT;
    p.resolution_h = PROFILE_RESOLUTION_DEFAULT;
    p.color = PROFILE_COLOR_BLUE;
    p.graphics_backend = PROFILE_GRAPHICS_VULKAN;
    p.performance = PROFILE_PERF_BALANCED;
    p.online_skins = 0;
    p.native_controller = 0;
    s->count++;
    if (s->active < 0 || s->active >= s->count) s->active = 0;
    profiles_clear_tombstone(s, version);
    return true;
}

bool profiles_add(ProfileStore *s, const char *name, const char *version) {
    return profiles_add_ex(s, name, version, "vanilla", "");
}

bool profiles_upsert_ex(ProfileStore *s, const char *name, const char *version,
                        const char *loader, const char *fabric_loader, bool *added) {
    if (added) *added = false;
    if (!s || !valid_name(name) || !profiles_valid_version(version)) return false;
    const char *ld = (loader && loader[0]) ? loader : "vanilla";
    if (!valid_loader_pair(ld, fabric_loader)) return false;
    int i = profiles_find_name(s, name);
    if (i < 0) {
        if (!profiles_add_ex(s, name, version, ld, fabric_loader)) return false;
        if (added) *added = true;
        return true;
    }
    LaunchProfile &p = s->items[i];
    bool version_changed = strcmp(p.version, version) != 0;
    memset(p.loader, 0, sizeof(p.loader));
    memset(p.fabric_loader, 0, sizeof(p.fabric_loader));
    snprintf(p.version, sizeof(p.version), "%s", version);
    snprintf(p.loader, sizeof(p.loader), "%s", ld);
    if (strcmp(ld, "fabric") == 0)
        snprintf(p.fabric_loader, sizeof(p.fabric_loader), "%s",
                 fabric_loader ? fabric_loader : "");
    if (version_changed) p.native_controller = 0;
    if (!profiles_valid_resolution(p.resolution_h))
        p.resolution_h = PROFILE_RESOLUTION_DEFAULT;
    if (!profiles_valid_color((int)p.color)) p.color = PROFILE_COLOR_BLUE;
    if (!profiles_valid_graphics_backend((int)p.graphics_backend))
        p.graphics_backend = PROFILE_GRAPHICS_VULKAN;
    if (!profiles_valid_performance((int)p.performance))
        p.performance = PROFILE_PERF_BALANCED;
    if (!profiles_valid_online_skins((int)p.online_skins))
        p.online_skins = 0;
    if (!profiles_valid_native_controller((int)p.native_controller) ||
        !mc_version_id_supports_native_controller(p.version))
        p.native_controller = 0;
    profiles_clear_tombstone(s, version);
    return true;
}

bool profiles_is_fabric(const LaunchProfile *p) {
    return p && strcmp(p->loader, "fabric") == 0 && p->fabric_loader[0] != '\0';
}

bool profiles_set_active(ProfileStore *s, int index) {
    if (!s || index < 0 || index >= s->count) return false;
    s->active = index;
    return true;
}

bool profiles_set_active_name(ProfileStore *s, const char *name) {
    int i = profiles_find_name(s, name);
    if (i < 0) return false;
    s->active = i;
    return true;
}

const LaunchProfile *profiles_active(const ProfileStore *s) {
    if (!s || s->count <= 0) return NULL;
    int i = s->active;
    if (i < 0 || i >= s->count) i = 0;
    return &s->items[i];
}

bool profiles_load(const char *path, ProfileStore *s) {
    if (!s) return false;
    profiles_defaults(s);
    if (!path || !path[0]) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;

    ProfileStore parsed;
    memset(&parsed, 0, sizeof(parsed));
    parsed.active = -1;
    char active_name[PROFILE_NAME_MAX] = "";
    char line[512];
    bool saw_profile = false;
    struct Setting { char name[PROFILE_NAME_MAX]; char value[PROFILE_JVM_ARGS_MAX * 2]; };
    std::vector<Setting> ram_lines;
    std::vector<Setting> resolution_lines;
    std::vector<Setting> jvm_lines;
    std::vector<Setting> play_count_lines;
    std::vector<Setting> last_played_lines;
    std::vector<Setting> color_lines;
    std::vector<Setting> graphics_lines;
    std::vector<Setting> performance_lines;
    std::vector<Setting> online_skins_lines;
    std::vector<Setting> native_controller_lines;
    while (fgets(line, sizeof(line), f)) {
        char *nl = strpbrk(line, "\r\n");
        if (nl) *nl = '\0';
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = trim_line(line);
        char *val = trim_line(eq + 1);
        if (strcmp(key, "active") == 0) {
            if (valid_name(val))
                snprintf(active_name, sizeof(active_name), "%s", val);
        } else if (strcmp(key, "profile") == 0) {
            char *parts[4];
            int np = 0;
            char *cursor = val;
            while (np < 4) {
                parts[np++] = cursor;
                char *bar = strchr(cursor, '|');
                if (!bar) break;
                *bar = '\0';
                cursor = bar + 1;
            }
            if (np < 2) continue;
            char *name = trim_line(parts[0]);
            char *version = trim_line(parts[1]);
            const char *loader = "vanilla";
            const char *fabric_loader = "";
            if (np >= 3) {
                loader = trim_line(parts[2]);
                if (!loader[0]) loader = "vanilla";
            }
            if (np >= 4) fabric_loader = trim_line(parts[3]);
            if (!valid_name(name) || !profiles_valid_version(version)) continue;
            if (!valid_loader_pair(loader, fabric_loader)) continue;
            if (profiles_find_name(&parsed, name) >= 0) continue;
            if (parsed.count >= MAX_LAUNCH_PROFILES) continue;
            LaunchProfile &p = parsed.items[parsed.count++];
            memset(&p, 0, sizeof(p));
            snprintf(p.name, sizeof(p.name), "%s", name);
            snprintf(p.version, sizeof(p.version), "%s", version);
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
            saw_profile = true;
        } else if (strcmp(key, "noauto") == 0) {
            if (profiles_valid_version(val)) {
                bool dup = false;
                for (int i = 0; i < parsed.tombstone_count; i++)
                    if (strcmp(parsed.tombstones[i], val) == 0) dup = true;
                if (!dup && parsed.tombstone_count < MAX_PROFILE_TOMBSTONES)
                    snprintf(parsed.tombstones[parsed.tombstone_count++],
                             PROFILE_VERSION_MAX, "%s", val);
            }
        } else if (strcmp(key, "ram") == 0 || strcmp(key, "resolution") == 0 ||
                   strcmp(key, "jvm_args") == 0 ||
                   strcmp(key, "play_count") == 0 ||
                   strcmp(key, "last_played") == 0 ||
                   strcmp(key, "color") == 0 ||
                   strcmp(key, "graphics") == 0 ||
                   strcmp(key, "performance") == 0 ||
                   strcmp(key, "online_skins") == 0 ||
                   strcmp(key, "native_controller") == 0) {
            char *bar = strchr(val, '|');
            if (!bar) continue;
            *bar = '\0';
            char *name = trim_line(val);
            char *setting = trim_line(bar + 1);
            if (!valid_name(name)) continue;
            Setting st;
            memset(&st, 0, sizeof(st));
            snprintf(st.name, sizeof(st.name), "%s", name);
            snprintf(st.value, sizeof(st.value), "%s", setting);
            if (strcmp(key, "ram") == 0) ram_lines.push_back(st);
            else if (strcmp(key, "resolution") == 0)
                resolution_lines.push_back(st);
            else if (strcmp(key, "jvm_args") == 0) jvm_lines.push_back(st);
            else if (strcmp(key, "play_count") == 0) play_count_lines.push_back(st);
            else if (strcmp(key, "last_played") == 0) last_played_lines.push_back(st);
            else if (strcmp(key, "color") == 0) color_lines.push_back(st);
            else if (strcmp(key, "graphics") == 0) graphics_lines.push_back(st);
            else if (strcmp(key, "performance") == 0) performance_lines.push_back(st);
            else if (strcmp(key, "online_skins") == 0) online_skins_lines.push_back(st);
            else native_controller_lines.push_back(st);
        }
    }
    fclose(f);

    if (!saw_profile) {
        profiles_defaults(s);
        return false;
    }
    // Apply keyed settings after all profile lines were parsed so line order
    // does not matter; invalid values leave the profile defaults intact.
    for (size_t i = 0; i < ram_lines.size(); i++) {
        int pi = profiles_find_name(&parsed, ram_lines[i].name);
        if (pi < 0) continue;
        char *endp = NULL;
        long v = strtol(ram_lines[i].value, &endp, 10);
        if (endp && *endp == '\0' && v >= PROFILE_RAM_MIN && v <= PROFILE_RAM_MAX)
            parsed.items[pi].ram_mb = (int)v;
    }
    for (size_t i = 0; i < resolution_lines.size(); i++) {
        int pi = profiles_find_name(&parsed, resolution_lines[i].name);
        if (pi < 0) continue;
        int h = profiles_resolution_from_name(resolution_lines[i].value);
        if (profiles_valid_resolution(h))
            parsed.items[pi].resolution_h = h;
    }
    for (size_t i = 0; i < jvm_lines.size(); i++) {
        int pi = profiles_find_name(&parsed, jvm_lines[i].name);
        if (pi < 0) continue;
        if (profiles_valid_jvm_args(jvm_lines[i].value))
            snprintf(parsed.items[pi].jvm_args, sizeof(parsed.items[pi].jvm_args),
                     "%s", jvm_lines[i].value);
    }
    for (size_t i = 0; i < play_count_lines.size(); i++) {
        int pi = profiles_find_name(&parsed, play_count_lines[i].name);
        if (pi < 0) continue;
        uint64_t v = 0;
        if (parse_uint64_strict(play_count_lines[i].value,
                                PROFILE_PLAY_COUNT_MAX, &v))
            parsed.items[pi].play_count = (unsigned int)v;
    }
    for (size_t i = 0; i < last_played_lines.size(); i++) {
        int pi = profiles_find_name(&parsed, last_played_lines[i].name);
        if (pi < 0) continue;
        uint64_t v = 0;
        if (parse_uint64_strict(last_played_lines[i].value,
                                PROFILE_LAST_PLAYED_MAX, &v))
            parsed.items[pi].last_played = v;
    }
    for (size_t i = 0; i < color_lines.size(); i++) {
        int pi = profiles_find_name(&parsed, color_lines[i].name);
        if (pi < 0) continue;
        int cid = profiles_color_from_name(color_lines[i].value);
        if (profiles_valid_color(cid))
            parsed.items[pi].color = (unsigned char)cid;
    }
    for (size_t i = 0; i < graphics_lines.size(); i++) {
        int pi = profiles_find_name(&parsed, graphics_lines[i].name);
        if (pi < 0) continue;
        int backend = profiles_graphics_backend_from_name(graphics_lines[i].value);
        if (profiles_valid_graphics_backend(backend))
            parsed.items[pi].graphics_backend = (unsigned char)backend;
    }
    for (size_t i = 0; i < performance_lines.size(); i++) {
        int pi = profiles_find_name(&parsed, performance_lines[i].name);
        if (pi < 0) continue;
        int perf = profiles_performance_from_name(performance_lines[i].value);
        // Invalid saved values are ignored and leave the default Balanced.
        if (profiles_valid_performance(perf))
            parsed.items[pi].performance = (unsigned char)perf;
    }
    for (size_t i = 0; i < online_skins_lines.size(); i++) {
        int pi = profiles_find_name(&parsed, online_skins_lines[i].name);
        if (pi < 0) continue;
        int enabled = profiles_online_skins_from_name(online_skins_lines[i].value);
        // Invalid saved values are ignored and leave the default Off.
        if (profiles_valid_online_skins(enabled))
            parsed.items[pi].online_skins = (unsigned char)enabled;
    }
    for (size_t i = 0; i < native_controller_lines.size(); i++) {
        int pi = profiles_find_name(&parsed, native_controller_lines[i].name);
        if (pi < 0) continue;
        int enabled = profiles_native_controller_from_name(
            native_controller_lines[i].value);
        // Invalid saved values or other versions are ignored (default Off).
        if (profiles_valid_native_controller(enabled) &&
            mc_version_id_supports_native_controller(
                parsed.items[pi].version))
            parsed.items[pi].native_controller = (unsigned char)enabled;
    }
    parsed.active = 0;
    if (active_name[0]) {
        int ai = profiles_find_name(&parsed, active_name);
        if (ai >= 0) parsed.active = ai;
    }
    *s = parsed;
    return true;
}

bool profiles_save(const char *path, const ProfileStore *s) {
    if (!path || !path[0] || !s || s->count <= 0) return false;
    char tmp[560];
    int tfd = tessel_open_atomic_temp(path, tmp, sizeof(tmp), 0644);
    if (tfd < 0) return false;
    FILE *f = fdopen(tfd, "wb");
    if (!f) {
        close(tfd);
        unlink(tmp);
        return false;
    }
    int ai = (s->active >= 0 && s->active < s->count) ? s->active : 0;
    bool ok = fprintf(f, "active=%s\n", s->items[ai].name) > 0;
    for (int i = 0; ok && i < s->count; i++) {
        const LaunchProfile &p = s->items[i];
        if (strcmp(p.loader, "fabric") == 0 && p.fabric_loader[0])
            ok = fprintf(f, "profile=%s|%s|fabric|%s\n",
                         p.name, p.version, p.fabric_loader) > 0;
        else
            ok = fprintf(f, "profile=%s|%s\n", p.name, p.version) > 0;
    }
    for (int i = 0; ok && i < s->count; i++) {
        const LaunchProfile &p = s->items[i];
        if (profiles_valid_ram(p.ram_mb) && p.ram_mb != PROFILE_RAM_DEFAULT)
            ok = fprintf(f, "ram=%s|%d\n", p.name, p.ram_mb) > 0;
        if (ok && profiles_valid_resolution(p.resolution_h) &&
            p.resolution_h != PROFILE_RESOLUTION_DEFAULT)
            ok = fprintf(f, "resolution=%s|%s\n", p.name,
                         profiles_resolution_name(p.resolution_h)) > 0;
        if (ok && profiles_valid_graphics_backend((int)p.graphics_backend) &&
            p.graphics_backend != PROFILE_GRAPHICS_VULKAN)
            ok = fprintf(f, "graphics=%s|%s\n", p.name,
                         profiles_graphics_backend_name((int)p.graphics_backend)) > 0;
        if (ok && profiles_valid_performance((int)p.performance) &&
            p.performance != PROFILE_PERF_BALANCED)
            ok = fprintf(f, "performance=%s|%s\n", p.name,
                         profiles_performance_name((int)p.performance)) > 0;
        if (ok && profiles_valid_online_skins((int)p.online_skins) &&
            p.online_skins != 0)
            ok = fprintf(f, "online_skins=%s|%s\n", p.name,
                         profiles_online_skins_name((int)p.online_skins)) > 0;
        if (ok && profiles_valid_native_controller((int)p.native_controller) &&
            p.native_controller != 0 &&
            mc_version_id_supports_native_controller(p.version))
            ok = fprintf(f, "native_controller=%s|%s\n", p.name,
                         profiles_native_controller_name(
                             (int)p.native_controller)) > 0;
        if (ok && p.jvm_args[0] && profiles_valid_jvm_args(p.jvm_args))
            ok = fprintf(f, "jvm_args=%s|%s\n", p.name, p.jvm_args) > 0;
        if (ok && profiles_valid_color((int)p.color) &&
            p.color != PROFILE_COLOR_BLUE)
            ok = fprintf(f, "color=%s|%s\n", p.name,
                         profiles_color_name((int)p.color)) > 0;
    }
    for (int i = 0; ok && i < s->count; i++) {
        const LaunchProfile &p = s->items[i];
        if (p.play_count > 0)
            ok = fprintf(f, "play_count=%s|%u\n", p.name,
                         p.play_count > PROFILE_PLAY_COUNT_MAX
                             ? PROFILE_PLAY_COUNT_MAX : p.play_count) > 0;
        if (ok && p.last_played > 0 && p.last_played <= PROFILE_LAST_PLAYED_MAX)
            ok = fprintf(f, "last_played=%s|%llu\n", p.name,
                         (unsigned long long)p.last_played) > 0;
    }
    for (int i = 0; ok && i < s->tombstone_count; i++) {
        if (profiles_valid_version(s->tombstones[i]))
            ok = fprintf(f, "noauto=%s\n", s->tombstones[i]) > 0;
    }
    if (fflush(f) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok || rename(tmp, path) != 0) {
        remove(tmp);
        return false;
    }
    return true;
}

static bool versions_dir_data_root(const char *versions_dir, char *out, size_t out_sz) {
    if (!versions_dir || !versions_dir[0] || !out || out_sz == 0) return false;
    size_t len = strlen(versions_dir);
    while (len > 1 && versions_dir[len - 1] == '/') len--;
    if (len == 0 || len >= 512) return false;
    char buf[512];
    memcpy(buf, versions_dir, len);
    buf[len] = '\0';
    char *slash = strrchr(buf, '/');
    if (!slash) {
        int n = snprintf(out, out_sz, ".");
        return n > 0 && (size_t)n < out_sz;
    }
    if (slash == buf) {
        int n = snprintf(out, out_sz, "/");
        return n > 0 && (size_t)n < out_sz;
    }
    *slash = '\0';
    int n = snprintf(out, out_sz, "%s", buf);
    return n > 0 && (size_t)n < out_sz;
}

bool profiles_sync_installed(ProfileStore *s, const char *versions_dir) {
    if (!s || !versions_dir || !versions_dir[0]) return false;
    char data_root[512];
    if (!versions_dir_data_root(versions_dir, data_root, sizeof(data_root))) return false;
    DIR *d = opendir(versions_dir);
    if (!d) return false;
    std::vector<std::string> ids;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        if (!profiles_valid_version(e->d_name)) continue;
        char dir[512];
        if (snprintf(dir, sizeof(dir), "%s/%s", versions_dir, e->d_name) >= (int)sizeof(dir))
            continue;
        unsigned short dir_mode = 0;
        if (tessel_lstat_mode(dir, &dir_mode) &&
            S_ISDIR((mode_t)dir_mode))
            ids.push_back(e->d_name);
    }
    closedir(d);
    std::sort(ids.begin(), ids.end());

    bool changed = false;
    for (size_t i = 0; i < ids.size(); i++) {
        const char *id = ids[i].c_str();
        // Marker-valid fast path only: never run full SHA-1 verification or
        // legacy migration on the UI thread. Missing-marker legacy installs are
        // verified/migrated on a worker (Play check or background verify).
        if (mc_install_marker_check(data_root, id) != MC_INSTALL_MARKER_VALID)
            continue;
        if (profiles_is_tombstoned(s, id)) continue;
        if (profiles_find_version(s, id) >= 0) continue;
        if (!profiles_add(s, id, id)) continue;
        changed = true;
    }
    if (s->count > 0 && (s->active < 0 || s->active >= s->count)) {
        s->active = 0;
        changed = true;
    }
    return changed;
}

bool profiles_game_dir_in(const char *data_root, const LaunchProfile *p,
                          char *out, size_t out_sz) {
    if (!data_root || !data_root[0] || !p || !out || out_sz == 0) return false;
    char root[480];
    size_t rn = strlen(data_root);
    while (rn > 1 && data_root[rn - 1] == '/') rn--;
    if (rn == 0 || rn >= sizeof(root)) return false;
    memcpy(root, data_root, rn);
    root[rn] = '\0';
    if (strcmp(p->version, MC_VERSION_ID) == 0 && strcmp(p->name, MC_VERSION_ID) == 0) {
        int n = snprintf(out, out_sz, "%s/game", root);
        return n > 0 && (size_t)n < out_sz;
    }
    char safe[PROFILE_NAME_MAX];
    size_t n = 0;
    for (size_t i = 0; p->name[i] && n + 1 < sizeof(safe); i++) {
        unsigned char c = (unsigned char)p->name[i];
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
        if (ok && !(n == 0 && c == '.')) safe[n++] = (char)c;
        else safe[n++] = '_';
    }
    if (n == 0) snprintf(safe, sizeof(safe), "profile");
    else safe[n] = '\0';
    int w = snprintf(out, out_sz, "%s/games/%s", root, safe);
    return w > 0 && (size_t)w < out_sz;
}

bool profiles_game_dir(const LaunchProfile *p, char *out, size_t out_sz) {
    return profiles_game_dir_in("/data/tessel", p, out, out_sz);
}

bool profiles_set_ram(ProfileStore *s, int index, int ram_mb) {
    if (!s || index < 0 || index >= s->count || !profiles_valid_ram(ram_mb))
        return false;
    s->items[index].ram_mb = ram_mb;
    return true;
}

bool profiles_set_resolution(ProfileStore *s, int index, int height) {
    if (!s || index < 0 || index >= s->count ||
        !profiles_valid_resolution(height))
        return false;
    s->items[index].resolution_h = height;
    return true;
}

bool profiles_set_jvm_args(ProfileStore *s, int index, const char *args,
                           char *err, size_t err_sz) {
    if (!s || index < 0 || index >= s->count) {
        if (err && err_sz) snprintf(err, err_sz, "profile not found");
        return false;
    }
    if (!args) args = "";
    char clean[PROFILE_JVM_ARGS_MAX];
    while (*args == ' ' || *args == '\t') args++;
    size_t len = strlen(args);
    while (len > 0 && (args[len - 1] == ' ' || args[len - 1] == '\t')) len--;
    if (len >= sizeof(clean)) len = sizeof(clean) - 1;
    memcpy(clean, args, len);
    clean[len] = '\0';
    if (!tessel_jvm_args_parse(clean, NULL, err, err_sz)) return false;
    snprintf(s->items[index].jvm_args, sizeof(s->items[index].jvm_args), "%s", clean);
    return true;
}

bool profiles_rename(ProfileStore *s, int index, const char *new_name,
                     char *err, size_t err_sz) {
    if (!s || index < 0 || index >= s->count) {
        if (err && err_sz) snprintf(err, err_sz, "profile not found");
        return false;
    }
    if (!valid_name(new_name)) {
        if (err && err_sz) snprintf(err, err_sz, "invalid profile name");
        return false;
    }
    if (strcmp(s->items[index].name, new_name) == 0) return true;
    if (profiles_find_name(s, new_name) >= 0) {
        if (err && err_sz) snprintf(err, err_sz, "profile name already exists");
        return false;
    }
    snprintf(s->items[index].name, sizeof(s->items[index].name), "%s", new_name);
    return true;
}

bool profiles_add_tombstone(ProfileStore *s, const char *version) {
    if (!s || !profiles_valid_version(version)) return false;
    if (profiles_is_tombstoned(s, version)) return true;
    if (s->tombstone_count >= MAX_PROFILE_TOMBSTONES) return false;
    snprintf(s->tombstones[s->tombstone_count++], PROFILE_VERSION_MAX, "%s",
             version);
    return true;
}

bool profiles_is_tombstoned(const ProfileStore *s, const char *version) {
    if (!s || !version) return false;
    for (int i = 0; i < s->tombstone_count; i++)
        if (strcmp(s->tombstones[i], version) == 0) return true;
    return false;
}

bool profiles_clear_tombstone(ProfileStore *s, const char *version) {
    if (!s || !version) return false;
    for (int i = 0; i < s->tombstone_count; i++) {
        if (strcmp(s->tombstones[i], version) != 0) continue;
        for (int j = i; j + 1 < s->tombstone_count; j++)
            memcpy(s->tombstones[j], s->tombstones[j + 1], PROFILE_VERSION_MAX);
        if (s->tombstone_count > 0) s->tombstone_count--;
        memset(s->tombstones[s->tombstone_count], 0, PROFILE_VERSION_MAX);
        return true;
    }
    return false;
}

bool profiles_remove(ProfileStore *s, int index) {
    if (!s || index < 0 || index >= s->count || s->count <= 1) return false;
    char version[PROFILE_VERSION_MAX];
    snprintf(version, sizeof(version), "%s", s->items[index].version);
    bool was_active = (s->active == index);
    for (int i = index; i + 1 < s->count; i++) s->items[i] = s->items[i + 1];
    s->count--;
    memset(&s->items[s->count], 0, sizeof(s->items[s->count]));
    if (was_active) s->active = index < s->count ? index : s->count - 1;
    else if (s->active > index) s->active--;
    if (s->active < 0) s->active = 0;
    // If this was the last profile for the version, remember the deletion so
    // profiles_sync_installed does not silently recreate it on next sync.
    if (profiles_find_version(s, version) < 0)
        profiles_add_tombstone(s, version);
    return true;
}

bool profiles_move_game_dir(const char *data_root, const LaunchProfile *old_p,
                            const LaunchProfile *new_p, char *err, size_t err_sz) {
    char old_dir[512], new_dir[512];
    if (!profiles_game_dir_in(data_root, old_p, old_dir, sizeof(old_dir)) ||
        !profiles_game_dir_in(data_root, new_p, new_dir, sizeof(new_dir))) {
        if (err && err_sz) snprintf(err, err_sz, "profile game folder path invalid");
        return false;
    }
    if (strcmp(old_dir, new_dir) == 0) return true;
    unsigned short smode = 0;
    if (!tessel_lstat_mode(old_dir, &smode)) return true; // nothing to move yet
    if (!S_ISDIR((mode_t)smode)) {
        if (err && err_sz) snprintf(err, err_sz, "profile game folder is not a directory");
        return false;
    }
    smode = 0;
    if (tessel_lstat_mode(new_dir, &smode)) {
        if (err && err_sz) snprintf(err, err_sz, "destination game folder already exists");
        return false;
    } else if (errno != ENOENT) {
        if (err && err_sz) snprintf(err, err_sz, "destination game folder path invalid");
        return false;
    }
    // Create the one-level parent (<root>/games) when moving between default
    // and named profile folders. Existing parent is validated as a real dir.
    char parent[512];
    snprintf(parent, sizeof(parent), "%s", new_dir);
    char *slash = strrchr(parent, '/');
    if (slash && slash != parent) {
        *slash = '\0';
        char perr[160] = "";
        if (!profile_perms_ensure_dir_under(data_root, parent, 0755, true,
                                            false, perr, sizeof(perr))) {
            if (err && err_sz)
                snprintf(err, err_sz, "profile parent folder invalid: %s",
                         perr[0] ? perr : "unsafe path");
            return false;
        }
    }
    if (rename(old_dir, new_dir) != 0) {
        if (err && err_sz) snprintf(err, err_sz, "could not move profile game folder");
        return false;
    }
    char merr[160] = "";
    if (!profile_perms_ensure_dir(data_root, new_dir, NULL, merr,
                                  sizeof(merr))) {
        // Restore the old location if tightening the moved folder fails.
        (void)rename(new_dir, old_dir);
        if (err && err_sz)
            snprintf(err, err_sz, "could not set profile game folder permissions");
        return false;
    }
    return true;
}

bool profiles_migrate_permissions(const char *data_root, const ProfileStore *s,
                                  const char *stamp_path, bool *migrated_out,
                                  char *err, size_t err_sz) {
    if (migrated_out) *migrated_out = false;
    if (err && err_sz) err[0] = '\0';
    if (!data_root || !data_root[0] || !s || !stamp_path || !stamp_path[0]) {
        if (err && err_sz) snprintf(err, err_sz, "permission migration inputs missing");
        return false;
    }
    if (profile_perms_stamp_matches(stamp_path, PROFILE_PERMS_STAMP_VERSION))
        return true;
    char root[480];
    size_t rn = strlen(data_root);
    while (rn > 1 && data_root[rn - 1] == '/') rn--;
    if (rn == 0 || rn >= sizeof(root)) {
        if (err && err_sz) snprintf(err, err_sz, "data root path invalid");
        return false;
    }
    memcpy(root, data_root, rn);
    root[rn] = '\0';
    char dirs[MAX_LAUNCH_PROFILES + 1][256];
    int ndirs = 0;
    int n = snprintf(dirs[ndirs], sizeof(dirs[ndirs]), "%s/game", root);
    if (n <= 0 || (size_t)n >= sizeof(dirs[ndirs])) {
        if (err && err_sz) snprintf(err, err_sz, "profile game folder path too long");
        return false;
    }
    ndirs++;
    for (int i = 0; i < s->count; i++) {
        char gd[256];
        if (!profiles_game_dir_in(root, &s->items[i], gd, sizeof(gd))) {
            if (err && err_sz) snprintf(err, err_sz, "profile game folder path invalid");
            return false;
        }
        bool dup = false;
        for (int j = 0; j < ndirs; j++) {
            if (strcmp(dirs[j], gd) == 0) {
                dup = true;
                break;
            }
        }
        if (dup) continue;
        if (ndirs >= MAX_LAUNCH_PROFILES + 1) break;
        snprintf(dirs[ndirs++], sizeof(dirs[0]), "%s", gd);
    }
    for (int i = 0; i < ndirs; i++) {
        char merr[160] = "";
        if (!profile_perms_migrate_root(data_root, dirs[i], true, merr,
                                        sizeof(merr))) {
            if (err && err_sz)
                snprintf(err, err_sz, "migration failed for %.180s: %s", dirs[i],
                         merr[0] ? merr : "permission error");
            return false;
        }
    }
    if (!profile_perms_stamp_write(stamp_path, PROFILE_PERMS_STAMP_VERSION)) {
        if (err && err_sz) snprintf(err, err_sz, "could not write migration stamp");
        return false;
    }
    if (migrated_out) *migrated_out = true;
    return true;
}
