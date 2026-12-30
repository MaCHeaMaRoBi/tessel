#include "profile_perms.h"
#include "fs_util.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

const size_t kMaxPath = 1024;

void set_err(char *err, size_t err_sz, const char *msg) {
    if (err && err_sz) snprintf(err, err_sz, "%s", msg ? msg : "");
}

// Normalizes an absolute path: trims trailing slashes (except "/") and rejects
// empty, overlong, non-absolute, duplicated-slash or dot component paths.
bool clean_abs(const char *in, char *out, size_t out_sz) {
    if (!in || !in[0] || in[0] != '/' || !out || out_sz == 0) return false;
    size_t n = strlen(in);
    if (n >= kMaxPath) return false;
    while (n > 1 && in[n - 1] == '/') n--;
    if (n >= out_sz) return false;
    memcpy(out, in, n);
    out[n] = '\0';
    size_t i = 0;
    while (i < n) {
        if (out[i] != '/') return false;
        i++;
        if (i >= n) {
            // "/" alone is acceptable only when it is the whole root;
            // callers never target "/" as a profile path.
            return n == 1;
        }
        size_t start = i;
        while (i < n && out[i] != '/') {
            unsigned char c = (unsigned char)out[i];
            if (c < 0x20 || c == 0x7f || c == '\\') return false;
            i++;
        }
        size_t len = i - start;
        if (len == 0) return false;
        if (len == 1 && out[start] == '.') return false;
        if (len == 2 && out[start] == '.' && out[start + 1] == '.')
            return false;
    }
    return true;
}

bool rel_components_safe(const char *rel, bool allow_empty) {
    if (!rel) return false;
    size_t n = strlen(rel);
    if (n == 0) return allow_empty;
    if (n >= kMaxPath || rel[0] == '/' || rel[n - 1] == '/') return false;
    size_t i = 0;
    while (i < n) {
        size_t start = i;
        while (i < n && rel[i] != '/') {
            unsigned char c = (unsigned char)rel[i];
            if (c < 0x20 || c == 0x7f || c == '\\') return false;
            i++;
        }
        size_t len = i - start;
        if (len == 0) return false;
        if (len == 1 && rel[start] == '.') return false;
        if (len == 2 && rel[start] == '.' && rel[start + 1] == '.')
            return false;
        if (i < n) i++;
    }
    return true;
}

bool safe_profile_component(const char *name) {
    if (!name || !name[0]) return false;
    size_t n = strlen(name);
    if (n >= 128 || name[0] == '.') return false;
    if (n == 1 && name[0] == '.') return false;
    if (n == 2 && name[0] == '.' && name[1] == '.') return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)name[i];
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

bool lstat_is_dir(const char *path, bool *exists) {
    if (exists) *exists = false;
    unsigned short mode = 0;
    if (!tessel_lstat_mode(path, &mode)) {
        if (errno == ENOENT) return true; // missing is allowed
        return false;
    }
    if (exists) *exists = true;
    return S_ISDIR((mode_t)mode) != 0;
}

bool chmod_dir_nofollow(const char *path, unsigned mode) {
    // Profile directories are frequently already 0777 (for example folders
    // created by the launcher or FTP); avoid an unnecessary open/fchmod.
    unsigned short cur = 0;
    if (tessel_lstat_mode(path, &cur) &&
        (cur & 0777u) == (mode & 0777u))
        return true;
    int flags = O_RDONLY;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
#ifdef O_DIRECTORY
    flags |= O_DIRECTORY;
#endif
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
    int fd = open(path, flags);
    if (fd < 0) return false;
    bool ok = fchmod(fd, (mode_t)mode) == 0;
    int saved = errno;
    if (close(fd) != 0 && ok) {
        ok = false;
        saved = errno;
    }
    errno = saved;
    return ok;
}

bool chmod_file_nofollow(const char *path, unsigned mode) {
    unsigned short smode = 0;
    if (!tessel_lstat_mode(path, &smode) || !S_ISREG((mode_t)smode)) return false;
    /* Files uploaded over FTP can be owned by another user (uid 0) and
     * already group/other writable; fchmod then fails with EPERM even though
     * the permission policy is already satisfied. Skip or accept those
     * instead of failing the whole profile migration on every launch. */
    if ((smode & 0777u) == (mode & 0777u)) return true;
    /* Orbis/PS4 can reject fchmod on a read-only fd for regular files
     * (profile migration previously stopped on servers.dat at 0600).
     * Open writable first; fall back to read-only for read-only files. */
    bool ok = false;
    int saved = EACCES;
    for (int attempt = 0; attempt < 2 && !ok; attempt++) {
        int flags = attempt == 0 ? O_WRONLY : O_RDONLY;
#ifdef O_NOFOLLOW
        flags |= O_NOFOLLOW;
#endif
#ifdef O_NONBLOCK
        flags |= O_NONBLOCK;
#endif
#ifdef O_CLOEXEC
        flags |= O_CLOEXEC;
#endif
        int fd = open(path, flags);
        if (fd < 0) {
            saved = errno;
            continue;
        }
        ok = fchmod(fd, (mode_t)mode) == 0;
        saved = errno;
        if (!ok && (saved == EPERM || saved == EACCES) &&
            (smode & (mode & 0777u)) == (mode & 0777u)) {
            ok = true;
            saved = 0;
        }
        if (close(fd) != 0 && ok) {
            ok = false;
            saved = errno;
        }
    }
    errno = saved;
    return ok;
}

bool ensure_chain_under(const char *root, const char *target, unsigned mode,
                        bool create_missing, bool chmod_existing, char *err,
                        size_t err_sz) {
    char rbuf[kMaxPath], tbuf[kMaxPath];
    if (!clean_abs(root, rbuf, sizeof(rbuf)) ||
        !clean_abs(target, tbuf, sizeof(tbuf)) ||
        !profile_perms_path_within(rbuf, tbuf)) {
        set_err(err, err_sz, "path outside root");
        return false;
    }
    unsigned short rmode = 0;
    if (!tessel_lstat_mode(rbuf, &rmode) || !S_ISDIR((mode_t)rmode)) {
        set_err(err, err_sz, "root is not a real directory");
        return false;
    }
    size_t rlen = strlen(rbuf);
    if (strcmp(rbuf, tbuf) == 0) {
        if (chmod_existing && !chmod_dir_nofollow(rbuf, mode)) {
            set_err(err, err_sz, "could not set directory mode");
            return false;
        }
        return true;
    }
    const char *rest = tbuf + rlen;
    if (*rest != '/') {
        set_err(err, err_sz, "path outside root");
        return false;
    }
    rest++;
    char cur[kMaxPath];
    if (rlen + 1 >= sizeof(cur)) {
        set_err(err, err_sz, "path too long");
        return false;
    }
    memcpy(cur, rbuf, rlen);
    size_t clen = rlen;
    while (*rest) {
        const char *slash = strchr(rest, '/');
        size_t clen_part = slash ? (size_t)(slash - rest) : strlen(rest);
        if (clen_part == 0 || clen + 1 + clen_part >= sizeof(cur)) {
            set_err(err, err_sz, "invalid directory path");
            return false;
        }
        cur[clen++] = '/';
        memcpy(cur + clen, rest, clen_part);
        clen += clen_part;
        cur[clen] = '\0';

        unsigned short smode = 0;
        if (tessel_lstat_mode(cur, &smode)) {
            if (!S_ISDIR((mode_t)smode)) {
                set_err(err, err_sz, "path component is not a real directory");
                return false;
            }
            if (chmod_existing && !chmod_dir_nofollow(cur, mode)) {
                set_err(err, err_sz, "could not set directory mode");
                return false;
            }
        } else {
            if (errno != ENOENT) {
                set_err(err, err_sz, "could not inspect directory");
                return false;
            }
            if (!create_missing) {
                set_err(err, err_sz, "directory missing");
                return false;
            }
            if (mkdir(cur, (mode_t)mode) != 0) {
                set_err(err, err_sz, "could not create directory");
                return false;
            }
            if (!chmod_dir_nofollow(cur, mode)) {
                (void)rmdir(cur);
                set_err(err, err_sz, "could not set new directory mode");
                return false;
            }
        }
        if (!slash) break;
        rest = slash + 1;
    }
    return true;
}

bool ensure_games_parent(const char *data_root, char *games_out,
                         size_t games_out_sz, char *err, size_t err_sz) {
    char rbuf[kMaxPath];
    if (!clean_abs(data_root, rbuf, sizeof(rbuf))) {
        set_err(err, err_sz, "invalid data root");
        return false;
    }
    int n = snprintf(games_out, games_out_sz, "%s/games", rbuf);
    if (n <= 0 || (size_t)n >= games_out_sz) {
        set_err(err, err_sz, "path too long");
        return false;
    }
    unsigned short smode = 0;
    if (tessel_lstat_mode(games_out, &smode)) {
        if (!S_ISDIR((mode_t)smode)) {
            set_err(err, err_sz, "games parent is not a real directory");
            return false;
        }
        return true;
    }
    if (errno != ENOENT) {
        set_err(err, err_sz, "could not inspect games parent");
        return false;
    }
    if (mkdir(games_out, 0755) != 0) {
        set_err(err, err_sz, "could not create games parent");
        return false;
    }
    if (!chmod_dir_nofollow(games_out, 0755)) {
        (void)rmdir(games_out);
        set_err(err, err_sz, "could not set games parent mode");
        return false;
    }
    return true;
}

bool migrate_dir(const char *path, bool chmod_files, int depth, char *err,
                 size_t err_sz) {
    if (depth > 32) {
        set_err(err, err_sz, "game folder too deep");
        return false;
    }
    unsigned short smode = 0;
    if (!tessel_lstat_mode(path, &smode) || !S_ISDIR((mode_t)smode)) {
        set_err(err, err_sz, "migration target is not a real directory");
        return false;
    }
    if (!chmod_dir_nofollow(path, PROFILE_GAME_DIR_MODE)) {
        set_err(err, err_sz, "could not set game folder mode");
        return false;
    }
    DIR *d = opendir(path);
    if (!d) {
        set_err(err, err_sz, "could not open game folder");
        return false;
    }
    bool ok = true;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        char child[kMaxPath];
        int n = snprintf(child, sizeof(child), "%s/%s", path, e->d_name);
        if (n <= 0 || (size_t)n >= sizeof(child)) {
            set_err(err, err_sz, "game folder path too long");
            ok = false;
            break;
        }
        unsigned short cmode = 0;
        if (!tessel_lstat_mode(child, &cmode)) {
            if (errno == ENOENT) continue;
            set_err(err, err_sz, "could not inspect game folder entry");
            ok = false;
            break;
        }
        if (S_ISDIR((mode_t)cmode)) {
            if (!migrate_dir(child, chmod_files, depth + 1, err, err_sz)) {
                ok = false;
                break;
            }
        } else if (S_ISREG((mode_t)cmode)) {
            if (chmod_files && !chmod_file_nofollow(child, PROFILE_GAME_FILE_MODE)) {
                set_err(err, err_sz, "could not set game file mode");
                ok = false;
                break;
            }
        }
        // Symlinks and special files are deliberately skipped, never followed.
    }
    closedir(d);
    return ok;
}

} // namespace

bool profile_perms_rel_safe(const char *rel) {
    return rel_components_safe(rel, false);
}

bool profile_perms_path_within(const char *root, const char *path) {
    char rbuf[kMaxPath], pbuf[kMaxPath];
    if (!clean_abs(root, rbuf, sizeof(rbuf)) ||
        !clean_abs(path, pbuf, sizeof(pbuf)))
        return false;
    size_t rlen = strlen(rbuf);
    if (strcmp(rbuf, pbuf) == 0) return true;
    return strlen(pbuf) > rlen && strncmp(rbuf, pbuf, rlen) == 0 &&
           pbuf[rlen] == '/';
}

bool profile_perms_game_root_valid(const char *data_root, const char *game_dir) {
    char rbuf[kMaxPath], gbuf[kMaxPath];
    if (!clean_abs(data_root, rbuf, sizeof(rbuf)) ||
        !clean_abs(game_dir, gbuf, sizeof(gbuf)))
        return false;
    if (!profile_perms_path_within(rbuf, gbuf)) return false;
    size_t rlen = strlen(rbuf);
    const char *rel = gbuf + rlen;
    if (*rel != '/') return false;
    rel++;
    bool exists = false;
    if (!lstat_is_dir(rbuf, &exists) || !exists) return false;

    if (strcmp(rel, "game") == 0) {
        char g[kMaxPath];
        int n = snprintf(g, sizeof(g), "%s/game", rbuf);
        if (n <= 0 || (size_t)n >= sizeof(g)) return false;
        return lstat_is_dir(g, NULL);
    }
    if (strncmp(rel, "games/", 6) != 0) return false;
    const char *name = rel + 6;
    if (!safe_profile_component(name)) return false;
    char games[kMaxPath], g[kMaxPath];
    int gn = snprintf(games, sizeof(games), "%s/games", rbuf);
    int n = snprintf(g, sizeof(g), "%s/games/%s", rbuf, name);
    if (gn <= 0 || (size_t)gn >= sizeof(games) || n <= 0 ||
        (size_t)n >= sizeof(g))
        return false;
    if (!lstat_is_dir(games, NULL)) return false;
    return lstat_is_dir(g, NULL);
}

bool profile_perms_ensure_dir_under(const char *root, const char *path,
                                    unsigned mode, bool create_missing,
                                    bool chmod_existing, char *err,
                                    size_t err_sz) {
    if (!root || !root[0] || !path || !path[0]) {
        set_err(err, err_sz, "invalid directory path");
        return false;
    }
    if (!profile_perms_path_within(root, path)) {
        set_err(err, err_sz, "path outside root");
        return false;
    }
    return ensure_chain_under(root, path, mode, create_missing, chmod_existing,
                              err, err_sz);
}

bool profile_perms_chmod_file_under(const char *root, const char *path,
                                    unsigned mode, char *err, size_t err_sz) {
    char rbuf[kMaxPath], pbuf[kMaxPath];
    if (!clean_abs(root, rbuf, sizeof(rbuf)) ||
        !clean_abs(path, pbuf, sizeof(pbuf)) ||
        !profile_perms_path_within(rbuf, pbuf) ||
        strcmp(rbuf, pbuf) == 0) {
        set_err(err, err_sz, "file path outside root");
        return false;
    }
    unsigned short rmode = 0;
    if (!tessel_lstat_mode(rbuf, &rmode) || !S_ISDIR((mode_t)rmode)) {
        set_err(err, err_sz, "root is not a real directory");
        return false;
    }
    size_t rlen = strlen(rbuf);
    char cur[kMaxPath];
    memcpy(cur, rbuf, rlen);
    cur[rlen] = '\0';
    const char *rest = pbuf + rlen + 1;
    while (*rest) {
        const char *slash = strchr(rest, '/');
        size_t part = slash ? (size_t)(slash - rest) : strlen(rest);
        size_t clen = strlen(cur);
        if (part == 0 || clen + 1 + part >= sizeof(cur)) {
            set_err(err, err_sz, "file path too long");
            return false;
        }
        cur[clen++] = '/';
        memcpy(cur + clen, rest, part);
        clen += part;
        cur[clen] = '\0';
        unsigned short smode = 0;
        if (!tessel_lstat_mode(cur, &smode)) {
            set_err(err, err_sz, "file path component missing");
            return false;
        }
        if (slash) {
            if (!S_ISDIR((mode_t)smode)) {
                set_err(err, err_sz, "parent is not a real directory");
                return false;
            }
        } else if (!S_ISREG((mode_t)smode)) {
            set_err(err, err_sz, "target is not a regular file");
            return false;
        }
        if (!slash) break;
        rest = slash + 1;
    }
    if (!chmod_file_nofollow(cur, mode)) {
        set_err(err, err_sz, "could not set file mode");
        return false;
    }
    return true;
}

bool profile_perms_ensure_dir(const char *data_root, const char *game_dir,
                              const char *rel, char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    char rbuf[kMaxPath], gbuf[kMaxPath];
    if (!clean_abs(data_root, rbuf, sizeof(rbuf)) ||
        !clean_abs(game_dir, gbuf, sizeof(gbuf)) ||
        !profile_perms_game_root_valid(rbuf, gbuf)) {
        set_err(err, err_sz, "invalid profile game folder");
        return false;
    }
    if (rel && rel[0] && !profile_perms_rel_safe(rel)) {
        set_err(err, err_sz, "invalid profile relative path");
        return false;
    }
    size_t rlen = strlen(rbuf);
    const char *sub = gbuf + rlen + 1;
    if (strcmp(sub, "game") == 0) {
        if (!ensure_chain_under(rbuf, gbuf, PROFILE_GAME_DIR_MODE, true, true,
                                err, err_sz))
            return false;
    } else {
        char games[kMaxPath];
        if (!ensure_games_parent(rbuf, games, sizeof(games), err, err_sz))
            return false;
        if (!ensure_chain_under(games, gbuf, PROFILE_GAME_DIR_MODE, true, true,
                                err, err_sz))
            return false;
    }
    if (rel && rel[0]) {
        char target[kMaxPath];
        int n = snprintf(target, sizeof(target), "%s/%s", gbuf, rel);
        if (n <= 0 || (size_t)n >= sizeof(target)) {
            set_err(err, err_sz, "profile path too long");
            return false;
        }
        if (!ensure_chain_under(gbuf, target, PROFILE_GAME_DIR_MODE, true, true,
                                err, err_sz))
            return false;
    }
    return true;
}

bool profile_perms_prepare_file(const char *data_root, const char *game_dir,
                                const char *rel, char *out, size_t out_sz,
                                char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!rel || !rel[0] || !profile_perms_rel_safe(rel) || !out || out_sz == 0) {
        set_err(err, err_sz, "invalid profile file path");
        return false;
    }
    if (!profile_perms_ensure_dir(data_root, game_dir, NULL, err, err_sz))
        return false;
    char gbuf[kMaxPath];
    if (!clean_abs(game_dir, gbuf, sizeof(gbuf))) {
        set_err(err, err_sz, "invalid profile game folder");
        return false;
    }
    const char *slash = strrchr(rel, '/');
    if (slash) {
        char parent_rel[kMaxPath];
        size_t plen = (size_t)(slash - rel);
        if (plen == 0 || plen >= sizeof(parent_rel)) {
            set_err(err, err_sz, "invalid profile file parent");
            return false;
        }
        memcpy(parent_rel, rel, plen);
        parent_rel[plen] = '\0';
        if (!profile_perms_ensure_dir(data_root, game_dir, parent_rel, err,
                                      err_sz))
            return false;
    }
    char full[kMaxPath];
    int n = snprintf(full, sizeof(full), "%s/%s", gbuf, rel);
    if (n <= 0 || (size_t)n >= sizeof(full) || (size_t)n >= out_sz) {
        set_err(err, err_sz, "profile file path too long");
        return false;
    }
    unsigned short smode = 0;
    if (tessel_lstat_mode(full, &smode)) {
        if (!S_ISREG((mode_t)smode)) {
            set_err(err, err_sz, "profile file path is not a regular file");
            return false;
        }
        if (!chmod_file_nofollow(full, PROFILE_GAME_FILE_MODE)) {
            set_err(err, err_sz, "could not set profile file mode");
            return false;
        }
    } else if (errno != ENOENT) {
        set_err(err, err_sz, "could not inspect profile file path");
        return false;
    }
    memcpy(out, full, (size_t)n + 1);
    return true;
}

bool profile_perms_migrate_root(const char *data_root, const char *game_dir,
                                bool chmod_files, char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    char gbuf[kMaxPath];
    if (!profile_perms_game_root_valid(data_root, game_dir) ||
        !clean_abs(game_dir, gbuf, sizeof(gbuf))) {
        set_err(err, err_sz, "invalid profile game folder");
        return false;
    }
    unsigned short smode = 0;
    if (!tessel_lstat_mode(gbuf, &smode)) {
        if (errno == ENOENT) return true;
        set_err(err, err_sz, "could not inspect profile game folder");
        return false;
    }
    if (!S_ISDIR((mode_t)smode)) {
        set_err(err, err_sz, "profile game folder is not a real directory");
        return false;
    }
    return migrate_dir(gbuf, chmod_files, 0, err, err_sz);
}

bool profile_perms_stamp_matches(const char *stamp_path, const char *version) {
    if (!stamp_path || !stamp_path[0] || !version || !version[0]) return false;
    unsigned short smode = 0;
    if (!tessel_lstat_mode(stamp_path, &smode) || !S_ISREG((mode_t)smode))
        return false;
    char expected[96];
    int en = snprintf(expected, sizeof(expected), "%s\n", version);
    if (en <= 0 || (size_t)en >= sizeof(expected)) return false;
    int flags = O_RDONLY;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
#ifdef O_NONBLOCK
    flags |= O_NONBLOCK;
#endif
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
    int fd = open(stamp_path, flags);
    if (fd < 0) return false;
    char buf[96];
    size_t got = 0;
    bool ok = true;
    while (got < sizeof(buf)) {
        ssize_t r = read(fd, buf + got, sizeof(buf) - got);
        if (r < 0) {
            if (errno == EINTR) continue;
            ok = false;
            break;
        }
        if (r == 0) break;
        got += (size_t)r;
    }
    close(fd);
    return ok && got == (size_t)en && memcmp(buf, expected, (size_t)en) == 0;
}

bool profile_perms_stamp_write(const char *stamp_path, const char *version) {
    if (!stamp_path || !stamp_path[0] || !version || !version[0]) return false;
    char content[96];
    int n = snprintf(content, sizeof(content), "%s\n", version);
    if (n <= 0 || (size_t)n >= sizeof(content)) return false;
    char tmp[kMaxPath];
    int fd = tessel_open_atomic_temp(stamp_path, tmp, sizeof(tmp), 0644);
    if (fd < 0) return false;
    bool ok = true;
    size_t off = 0;
    while (off < (size_t)n) {
        ssize_t w = write(fd, content + off, (size_t)n - off);
        if (w < 0) {
            if (errno == EINTR) continue;
            ok = false;
            break;
        }
        if (w == 0) {
            ok = false;
            break;
        }
        off += (size_t)w;
    }
    if (ok && fsync(fd) != 0) ok = false;
    if (close(fd) != 0) ok = false;
    if (!ok || rename(tmp, stamp_path) != 0) {
        unlink(tmp);
        return false;
    }
    // Best-effort parent directory fsync for the marker.
    char dir[kMaxPath];
    if (snprintf(dir, sizeof(dir), "%s", stamp_path) < (int)sizeof(dir)) {
        char *slash = strrchr(dir, '/');
        if (slash && slash != dir) {
            *slash = '\0';
            int flags = O_RDONLY;
#ifdef O_DIRECTORY
            flags |= O_DIRECTORY;
#endif
#ifdef O_CLOEXEC
            flags |= O_CLOEXEC;
#endif
            int dfd = open(dir, flags);
            if (dfd >= 0) {
                (void)fsync(dfd);
                close(dfd);
            }
        }
    }
    return true;
}
