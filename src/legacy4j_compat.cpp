#include "legacy4j_compat.h"

#include "profile_perms.h"
#include "fs_util.h"
#include "cJSON.h"

#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

const size_t kMaxPath = 1200;
const long long kMaxConfigBytes = 512 * 1024;
const char kConfigRel[] = "config/legacy/client_options.json";

void set_err(char *err, size_t err_sz, const char *msg) {
    if (err && err_sz) snprintf(err, err_sz, "%s", msg ? msg : "");
}

bool ci_contains(const char *hay, const char *needle) {
    if (!hay || !needle || !needle[0]) return false;
    for (const char *p = hay; *p; p++) {
        const char *a = p;
        const char *b = needle;
        while (*a && *b &&
               std::tolower((unsigned char)*a) ==
                   std::tolower((unsigned char)*b)) {
            a++;
            b++;
        }
        if (!*b) return true;
    }
    return false;
}

bool ci_ends_with(const char *s, const char *suffix) {
    size_t n = strlen(s), m = strlen(suffix);
    if (m > n) return false;
    return ci_contains(s + n - m, suffix) &&
           strlen(s + n - m) == m;
}

void fsync_parent_dir(const char *path) {
    char dir[kMaxPath];
    int n = snprintf(dir, sizeof(dir), "%s", path);
    if (n <= 0 || (size_t)n >= sizeof(dir)) return;
    char *slash = strrchr(dir, '/');
    if (!slash || slash == dir) return;
    *slash = '\0';
    int flags = O_RDONLY;
#ifdef O_DIRECTORY
    flags |= O_DIRECTORY;
#endif
    int fd = open(dir, flags);
    if (fd < 0) return;
    (void)fsync(fd);
    close(fd);
}

bool atomic_write_file(const char *path, const char *data, size_t len) {
    char tmp[kMaxPath];
    int fd = tessel_open_atomic_temp(path, tmp, sizeof(tmp),
                                     PROFILE_GAME_FILE_MODE);
    if (fd < 0) return false;
    FILE *f = fdopen(fd, "wb");
    if (!f) {
        close(fd);
        unlink(tmp);
        return false;
    }
    bool ok = (len == 0) || (fwrite(data, 1, len, f) == len);
    if (ok && fflush(f) != 0) ok = false;
    if (ok && fsync(fileno(f)) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok || rename(tmp, path) != 0) {
        unlink(tmp);
        return false;
    }
    fsync_parent_dir(path);
    return true;
}

} // namespace

bool legacy4j_installed(const char *game_dir) {
    if (!game_dir || !game_dir[0]) return false;
    char mods[kMaxPath];
    int n = snprintf(mods, sizeof(mods), "%s/mods", game_dir);
    if (n <= 0 || (size_t)n >= sizeof(mods)) return false;
    DIR *d = opendir(mods);
    if (!d) return false;
    bool found = false;
    struct dirent *e;
    while (!found && (e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        if (!ci_ends_with(e->d_name, ".jar")) continue;
        if (!ci_contains(e->d_name, "legacy4j")) continue;
        char path[kMaxPath];
        int pn = snprintf(path, sizeof(path), "%s/%s", mods, e->d_name);
        if (pn <= 0 || (size_t)pn >= sizeof(path)) continue;
        unsigned short mode = 0;
        if (tessel_lstat_mode(path, &mode) &&
            S_ISREG((mode_t)mode))
            found = true;
    }
    closedir(d);
    return found;
}

int legacy4j_disable_save_cache(const char *data_root, const char *game_dir,
                                char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!data_root || !data_root[0] || !game_dir || !game_dir[0]) {
        set_err(err, err_sz, "invalid profile path");
        return LEGACY4J_SAVECACHE_ERROR;
    }
    if (!legacy4j_installed(game_dir)) return LEGACY4J_SAVECACHE_NOT_INSTALLED;

    char path[kMaxPath];
    char perr[192] = "";
    if (!profile_perms_prepare_file(data_root, game_dir, kConfigRel, path,
                                    sizeof(path), perr, sizeof(perr))) {
        set_err(err, err_sz, perr[0] ? perr : "invalid Legacy4J config path");
        return LEGACY4J_SAVECACHE_ERROR;
    }

    bool exists = false;
    unsigned short mode = 0;
    if (tessel_lstat_mode(path, &mode)) {
        if (!S_ISREG((mode_t)mode)) {
            set_err(err, err_sz, "Legacy4J config is not a regular file");
            return LEGACY4J_SAVECACHE_ERROR;
        }
        exists = true;
    } else if (errno != ENOENT) {
        set_err(err, err_sz, "could not inspect Legacy4J config");
        return LEGACY4J_SAVECACHE_ERROR;
    }

    cJSON *root = NULL;
    bool created = !exists;
    if (created) {
        root = cJSON_CreateObject();
        if (!root || !cJSON_AddBoolToObject(root, "saveCache", 0)) {
            if (root) cJSON_Delete(root);
            set_err(err, err_sz, "out of memory preparing Legacy4J config");
            return LEGACY4J_SAVECACHE_ERROR;
        }
    } else {
        long long sz = 0;
        if (!tessel_file_size(path, &sz) || sz < 0 ||
            sz > kMaxConfigBytes) {
            set_err(err, err_sz, "Legacy4J config is unreadable or too large");
            return LEGACY4J_SAVECACHE_ERROR;
        }
        std::vector<char> buf((size_t)sz + 1, 0);
        FILE *f = fopen(path, "rb");
        if (!f) {
            set_err(err, err_sz, "could not open Legacy4J config");
            return LEGACY4J_SAVECACHE_ERROR;
        }
        bool ok = sz == 0 || fread(buf.data(), 1, (size_t)sz, f) == (size_t)sz;
        if (fclose(f) != 0) ok = false;
        if (!ok) {
            set_err(err, err_sz, "could not read Legacy4J config");
            return LEGACY4J_SAVECACHE_ERROR;
        }
        buf[(size_t)sz] = '\0';
        root = cJSON_ParseWithLength(buf.data(), (size_t)sz);
        if (!root || !cJSON_IsObject(root)) {
            if (root) cJSON_Delete(root);
            set_err(err, err_sz, "Legacy4J config is not a JSON object");
            return LEGACY4J_SAVECACHE_ERROR;
        }
        cJSON *item = cJSON_GetObjectItemCaseSensitive(root, "saveCache");
        if (item && cJSON_IsFalse(item)) {
            cJSON_Delete(root);
            return LEGACY4J_SAVECACHE_UNCHANGED;
        }
        if (item) {
            if (!cJSON_ReplaceItemInObjectCaseSensitive(
                    root, "saveCache", cJSON_CreateBool(0))) {
                cJSON_Delete(root);
                set_err(err, err_sz, "could not update saveCache setting");
                return LEGACY4J_SAVECACHE_ERROR;
            }
        } else if (!cJSON_AddBoolToObject(root, "saveCache", 0)) {
            cJSON_Delete(root);
            set_err(err, err_sz, "could not add saveCache setting");
            return LEGACY4J_SAVECACHE_ERROR;
        }
    }

    char *json = cJSON_Print(root);
    cJSON_Delete(root);
    if (!json) {
        set_err(err, err_sz, "could not serialize Legacy4J config");
        return LEGACY4J_SAVECACHE_ERROR;
    }
    std::string out(json);
    free(json);
    out.push_back('\n');
    if (!atomic_write_file(path, out.data(), out.size())) {
        set_err(err, err_sz, "could not write Legacy4J config");
        return LEGACY4J_SAVECACHE_ERROR;
    }
    return created ? LEGACY4J_SAVECACHE_CREATED : LEGACY4J_SAVECACHE_UPDATED;
}

int legacy4j_find_complete_current_world(const char *game_dir, char *name,
                                         size_t name_sz, char *path,
                                         size_t path_sz) {
    if (name && name_sz) name[0] = '\0';
    if (path && path_sz) path[0] = '\0';
    if (!game_dir || !game_dir[0]) return 0;
    char cw[kMaxPath];
    int n = snprintf(cw, sizeof(cw), "%s/current-world", game_dir);
    if (n <= 0 || (size_t)n >= sizeof(cw)) return 0;
    DIR *d = opendir(cw);
    if (!d) return 0;
    int count = 0;
    char best_name[256] = "";
    char best_path[kMaxPath] = "";
    bool have_best = false;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        size_t nl = strlen(e->d_name);
        if (nl == 0 || nl >= sizeof(best_name)) continue;
        char dir_path[kMaxPath];
        int pn = snprintf(dir_path, sizeof(dir_path), "%s/%s", cw, e->d_name);
        if (pn <= 0 || (size_t)pn >= sizeof(dir_path)) continue;
        unsigned short dmode = 0;
        if (!tessel_lstat_mode(dir_path, &dmode) ||
            !S_ISDIR((mode_t)dmode))
            continue;
        char level_path[kMaxPath];
        int ln = snprintf(level_path, sizeof(level_path), "%s/level.dat",
                          dir_path);
        if (ln <= 0 || (size_t)ln >= sizeof(level_path)) continue;
        unsigned short lmode = 0;
        if (!tessel_lstat_mode(level_path, &lmode) ||
            !S_ISREG((mode_t)lmode))
            continue;
        count++;
        if (!have_best || strcmp(e->d_name, best_name) < 0) {
            snprintf(best_name, sizeof(best_name), "%s", e->d_name);
            snprintf(best_path, sizeof(best_path), "%s", dir_path);
            have_best = true;
        }
    }
    closedir(d);
    if (count > 0 && have_best) {
        if (name && name_sz) snprintf(name, name_sz, "%s", best_name);
        if (path && path_sz) snprintf(path, path_sz, "%s", best_path);
    }
    return count;
}
