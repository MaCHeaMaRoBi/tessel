#include "profiles.h"
#include "fs_util.h"
#include "mc_install.h"
#include "mc_version.h"

#include <algorithm>
#include <cstdio>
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

static bool valid_name(const char *name) {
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

bool profiles_valid_version(const char *version) {
    if (!version || !version[0]) return false;
    size_t n = strlen(version);
    if (n >= PROFILE_VERSION_MAX) return false;
    if (version[0] == '.') return false;
    for (size_t i = 0; i < n; i++) {
        char c = version[i];
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

static bool valid_loader_pair(const char *loader, const char *fabric_loader) {
    if (!loader || !loader[0] || strcmp(loader, "vanilla") == 0) return true;
    if (strcmp(loader, "fabric") != 0) return false;
    return fabric_loader && fabric_loader[0] &&
           strlen(fabric_loader) < PROFILE_FABRIC_LOADER_MAX &&
           profiles_valid_version(fabric_loader);
}

void profiles_defaults(ProfileStore *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    snprintf(s->items[0].name, sizeof(s->items[0].name), "%s", MC_VERSION_ID);
    snprintf(s->items[0].version, sizeof(s->items[0].version), "%s", MC_VERSION_ID);
    snprintf(s->items[0].loader, sizeof(s->items[0].loader), "vanilla");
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
    s->count++;
    if (s->active < 0 || s->active >= s->count) s->active = 0;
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
    memset(p.loader, 0, sizeof(p.loader));
    memset(p.fabric_loader, 0, sizeof(p.fabric_loader));
    snprintf(p.version, sizeof(p.version), "%s", version);
    snprintf(p.loader, sizeof(p.loader), "%s", ld);
    if (strcmp(ld, "fabric") == 0)
        snprintf(p.fabric_loader, sizeof(p.fabric_loader), "%s",
                 fabric_loader ? fabric_loader : "");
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
            saw_profile = true;
        }
    }
    fclose(f);

    if (!saw_profile) {
        profiles_defaults(s);
        return false;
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
        struct stat st;
        if (stat(dir, &st) == 0 && S_ISDIR(st.st_mode)) ids.push_back(e->d_name);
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

bool profiles_game_dir(const LaunchProfile *p, char *out, size_t out_sz) {
    if (!p || !out || out_sz == 0) return false;
    if (strcmp(p->version, MC_VERSION_ID) == 0 && strcmp(p->name, MC_VERSION_ID) == 0) {
        int n = snprintf(out, out_sz, "/data/tessel/game");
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
    int w = snprintf(out, out_sz, "/data/tessel/games/%s", safe);
    return w > 0 && (size_t)w < out_sz;
}
