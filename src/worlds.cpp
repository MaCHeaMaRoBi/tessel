#include "worlds.h"
#include "fs_util.h"

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <functional>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

void set_err(char *err, size_t err_sz, const char *fmt, ...) {
    if (!err || err_sz == 0) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, err_sz, fmt, ap);
    va_end(ap);
}

bool lstat_mode(const char *path, struct stat *st, unsigned short *mode) {
    (void)st;
    return tessel_lstat_mode(path, mode);
}

bool real_dir(const char *path) {
    struct stat st;
    unsigned short mode = 0;
    return lstat_mode(path, &st, &mode) && S_ISDIR((mode_t)mode);
}

bool join2(char *out, size_t out_sz, const char *a, const char *b) {
    if (!out || out_sz == 0 || !a || !b) return false;
    int n = snprintf(out, out_sz, "%s/%s", a, b);
    return n > 0 && (size_t)n < out_sz;
}

bool add_metric(long long *total, long long add) {
    if (!total || add < 0) return false;
    if (*total > LLONG_MAX - add) {
        *total = LLONG_MAX;
        return true;
    }
    *total += add;
    return true;
}

// Measures regular files under root without following symlinks. Sizes use
// tessel_file_size (seek/tell) because PS4 struct stat st_size is unreliable.
void measure_tree(const char *root, long long *bytes, long long *files, int depth) {
    if (!root || !bytes || !files || depth > 32) return;
    DIR *d = opendir(root);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        char full[1024];
        if (!join2(full, sizeof(full), root, e->d_name)) continue;
        struct stat st;
        unsigned short mode = 0;
        if (!lstat_mode(full, &st, &mode)) continue;
        if (S_ISDIR((mode_t)mode)) {
            measure_tree(full, bytes, files, depth + 1);
        } else if (S_ISREG((mode_t)mode)) {
            long long sz = 0;
            if (tessel_file_size(full, &sz) && sz >= 0) add_metric(bytes, sz);
            add_metric(files, 1);
        }
    }
    closedir(d);
}

// Recursively remove a path we own (staging/old folders) without following
// symlinks. Best-effort cleanup helper.
bool remove_tree(const char *path, int depth) {
    if (!path || depth > 32) return false;
    struct stat st;
    unsigned short mode = 0;
    if (!lstat_mode(path, &st, &mode)) return errno == ENOENT;
    if (!S_ISDIR((mode_t)mode)) return unlink(path) == 0;
    DIR *d = opendir(path);
    if (!d) return false;
    bool ok = true;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        char full[1024];
        if (!join2(full, sizeof(full), path, e->d_name)) {
            ok = false;
            continue;
        }
        if (!remove_tree(full, depth + 1)) ok = false;
    }
    closedir(d);
    if (rmdir(path) != 0) ok = false;
    return ok;
}

void fsync_dir_best(const char *path) {
    if (!path || !path[0]) return;
    int flags = O_RDONLY;
#ifdef O_DIRECTORY
    flags |= O_DIRECTORY;
#endif
    int fd = open(path, flags);
    if (fd >= 0) {
        (void)fsync(fd);
        close(fd);
    }
}

bool write_all_fd(int fd, const char *data, size_t len) {
    size_t off = 0;
    while (off < len) {
        ssize_t w = write(fd, data + off, len - off);
        if (w < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (w == 0) return false;
        off += (size_t)w;
    }
    return true;
}

bool read_file_small(const char *path, char *out, size_t cap, size_t *out_len) {
    if (!path || !out || cap == 0) return false;
    struct stat st;
    unsigned short mode = 0;
    if (!lstat_mode(path, &st, &mode) || !S_ISREG((mode_t)mode)) return false;
    long long sz = 0;
    if (!tessel_file_size(path, &sz) || sz <= 0 ||
        (unsigned long long)sz >= (unsigned long long)cap)
        return false;
    int flags = O_RDONLY;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    int fd = open(path, flags);
    if (fd < 0) return false;
    size_t got = 0;
    bool ok = true;
    while (got < (size_t)sz) {
        ssize_t r = read(fd, out + got, (size_t)sz - got);
        if (r < 0) {
            if (errno == EINTR) continue;
            ok = false;
            break;
        }
        if (r == 0) {
            ok = false;
            break;
        }
        got += (size_t)r;
    }
    if (close(fd) != 0) ok = false;
    if (!ok) return false;
    out[got] = '\0';
    if (out_len) *out_len = got;
    return true;
}

bool ensure_real_dir(const char *path) {
    if (mkdir(path, 0755) != 0 && errno != EEXIST) return false;
    chmod(path, 0755);
    return real_dir(path);
}

bool copy_file_no_follow(const char *src, const char *dst,
                         WorldProgress *prog, WorldProgressFn progress,
                         void *progress_ctx, WorldCancelFn cancelled,
                         void *cancel_ctx, char *err, size_t err_sz) {
    if (cancelled && cancelled(cancel_ctx)) {
        set_err(err, err_sz, "cancelled");
        return false;
    }
    int sflags = O_RDONLY;
#ifdef O_NOFOLLOW
    sflags |= O_NOFOLLOW;
#endif
    int sfd = open(src, sflags);
    if (sfd < 0) {
        set_err(err, err_sz, "could not open source file");
        return false;
    }
    int dflags = O_WRONLY | O_CREAT | O_EXCL;
#ifdef O_NOFOLLOW
    dflags |= O_NOFOLLOW;
#endif
    int dfd = open(dst, dflags, 0644);
    if (dfd < 0) {
        close(sfd);
        set_err(err, err_sz, "could not create backup file");
        return false;
    }
    if (fchmod(dfd, 0644) != 0) {
        close(sfd);
        close(dfd);
        unlink(dst);
        set_err(err, err_sz, "could not set backup file mode");
        return false;
    }
    // This runs on an AsyncJob worker whose PS4 stack is ~64 KiB; a 64 KiB
    // local buffer here overflowed the stack and crashed the launcher on the
    // first copied file. Keep the copy buffer on the heap.
    const size_t copy_buf_bytes = 64 * 1024;
    unsigned char *buf = (unsigned char *)malloc(copy_buf_bytes);
    if (!buf) {
        close(sfd);
        close(dfd);
        unlink(dst);
        set_err(err, err_sz, "out of memory while copying world");
        return false;
    }
    bool ok = true;
    for (;;) {
        ssize_t r = read(sfd, buf, copy_buf_bytes);
        if (r < 0) {
            if (errno == EINTR) continue;
            ok = false;
            set_err(err, err_sz, "read failed while copying world");
            break;
        }
        if (r == 0) break;
        if (cancelled && cancelled(cancel_ctx)) {
            ok = false;
            set_err(err, err_sz, "cancelled");
            break;
        }
        size_t off = 0;
        while (off < (size_t)r) {
            ssize_t w = write(dfd, buf + off, (size_t)r - off);
            if (w < 0) {
                if (errno == EINTR) continue;
                ok = false;
                set_err(err, err_sz, "write failed while copying world");
                break;
            }
            if (w == 0) {
                ok = false;
                set_err(err, err_sz, "short write while copying world");
                break;
            }
            off += (size_t)w;
        }
        if (!ok) break;
        prog->done_bytes += r;
        if (progress) progress(progress_ctx, prog);
        if (cancelled && cancelled(cancel_ctx)) {
            ok = false;
            set_err(err, err_sz, "cancelled");
            break;
        }
    }
    if (ok && fsync(dfd) != 0) {
        ok = false;
        set_err(err, err_sz, "fsync failed while copying world");
    }
    if (close(dfd) != 0) {
        if (ok) set_err(err, err_sz, "close failed while copying world");
        ok = false;
    }
    if (close(sfd) != 0) {
        if (ok) set_err(err, err_sz, "close failed on source file");
        ok = false;
    }
    free(buf);
    if (!ok) unlink(dst);
    if (ok) {
        prog->done_files++;
        if (progress) progress(progress_ctx, prog);
    }
    return ok;
}

bool copy_tree(const char *src, const char *dst, WorldProgress *prog,
               WorldProgressFn progress, void *progress_ctx,
               WorldCancelFn cancelled, void *cancel_ctx,
               char *err, size_t err_sz, int depth) {
    if (!src || !dst || depth > 32) {
        set_err(err, err_sz, "world folder is too deep");
        return false;
    }
    if (cancelled && cancelled(cancel_ctx)) {
        set_err(err, err_sz, "cancelled");
        return false;
    }
    if (!ensure_real_dir(dst)) {
        set_err(err, err_sz, "could not create destination folder");
        return false;
    }
    DIR *d = opendir(src);
    if (!d) {
        set_err(err, err_sz, "could not open source folder");
        return false;
    }
    bool ok = true;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        char sp[1024], dp[1024];
        if (!join2(sp, sizeof(sp), src, e->d_name) ||
            !join2(dp, sizeof(dp), dst, e->d_name)) {
            set_err(err, err_sz, "world path is too long");
            ok = false;
            break;
        }
        struct stat st;
        unsigned short mode = 0;
        if (!lstat_mode(sp, &st, &mode)) continue;
        if (S_ISDIR((mode_t)mode)) {
            if (!copy_tree(sp, dp, prog, progress, progress_ctx, cancelled,
                           cancel_ctx, err, err_sz, depth + 1)) {
                ok = false;
                break;
            }
        } else if (S_ISREG((mode_t)mode)) {
            if (!copy_file_no_follow(sp, dp, prog, progress, progress_ctx,
                                     cancelled, cancel_ctx, err, err_sz)) {
                ok = false;
                break;
            }
        }
        // Symlinks and special files are intentionally skipped, never followed.
    }
    closedir(d);
    return ok;
}

bool is_unreserved(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
}

int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

void civil_from_days(long long z, long long *y, unsigned *m, unsigned *d) {
    z += 719468;
    long long era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long yy = (long long)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1;
    *m = mp < 10 ? mp + 3 : mp - 9;
    *y = yy + (*m <= 2 ? 1 : 0);
}

void split_unix_time(long long unix_seconds, long long *year, unsigned *month,
                     unsigned *day, unsigned *hour, unsigned *minute,
                     unsigned *second) {
    if (unix_seconds < 0) unix_seconds = 0;
    // Clamp to 9999-12-31 23:59:59 to keep fixed-width formatting sane.
    if (unix_seconds > 253402300799LL) unix_seconds = 253402300799LL;
    long long days = unix_seconds / 86400;
    long long rem = unix_seconds % 86400;
    civil_from_days(days, year, month, day);
    *hour = (unsigned)(rem / 3600);
    rem %= 3600;
    *minute = (unsigned)(rem / 60);
    *second = (unsigned)(rem % 60);
}

struct ManifestInfo {
    char world[WORLD_FOLDER_MAX];
    char display[WORLD_LEVEL_NAME_MAX];
    char profile[WORLD_BACKUP_PROFILE_MAX];
    long long created;
    long long bytes;
    long long files;
};

bool parse_manifest_file(const char *backup_dir, ManifestInfo *out) {
    if (!backup_dir || !out) return false;
    memset(out, 0, sizeof(*out));
    char path[1024];
    if (!join2(path, sizeof(path), backup_dir, "manifest.txt")) return false;
    char buf[WORLD_BACKUP_MANIFEST_MAX];
    size_t len = 0;
    if (!read_file_small(path, buf, sizeof(buf), &len)) return false;
    bool have_version = false, have_world = false, have_created = false;
    bool have_bytes = false;
    long long created = 0, bytes = 0;
    char *save = NULL;
    for (char *line = strtok_r(buf, "\n", &save); line;
         line = strtok_r(NULL, "\n", &save)) {
        size_t n = strlen(line);
        while (n > 0 && line[n - 1] == '\r') line[--n] = '\0';
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char *key = line;
        const char *val = eq + 1;
        if (strcmp(key, "version") == 0) {
            if (strcmp(val, "1") == 0) have_version = true;
        } else if (strcmp(key, "world") == 0) {
            if (!worlds_manifest_decode(val, out->world, sizeof(out->world)) ||
                !worlds_valid_folder_name(out->world))
                return false;
            have_world = true;
        } else if (strcmp(key, "display") == 0) {
            if (!worlds_manifest_decode(val, out->display, sizeof(out->display)))
                return false;
        } else if (strcmp(key, "profile") == 0) {
            if (!worlds_manifest_decode(val, out->profile, sizeof(out->profile)))
                return false;
        } else if (strcmp(key, "created") == 0) {
            char *end = NULL;
            created = strtoll(val, &end, 10);
            if (!end || *end != '\0' || created < 0) return false;
            have_created = true;
        } else if (strcmp(key, "bytes") == 0) {
            char *end = NULL;
            bytes = strtoll(val, &end, 10);
            if (!end || *end != '\0' || bytes < 0) return false;
            have_bytes = true;
        }
    }
    if (!have_version || !have_world || !have_created || !have_bytes) return false;
    out->created = created;
    out->bytes = bytes;
    return true;
}

bool choice_id_path(const char *backup_root, long long now_unix, int suffix,
                    char *id, size_t id_sz, char *dir, size_t dir_sz) {
    char base[32];
    if (!worlds_format_utc_timestamp(now_unix, base, sizeof(base))) return false;
    int n;
    if (suffix <= 0) n = snprintf(id, id_sz, "%s", base);
    else n = snprintf(id, id_sz, "%s-%02d", base, suffix);
    if (n <= 0 || (size_t)n >= id_sz) return false;
    if (!worlds_valid_backup_id(id)) return false;
    return join2(dir, dir_sz, backup_root, id);
}

bool staging_path(const char *parent, const char *tag, char *out, size_t out_sz,
                  unsigned *seq) {
    for (int tries = 0; tries < 64; tries++) {
        unsigned n = __atomic_add_fetch(seq, 1u, __ATOMIC_RELAXED);
        int w = snprintf(out, out_sz, "%s/.tessel-%s-%ld-%u", parent, tag,
                         (long)getpid(), n);
        if (w <= 0 || (size_t)w >= out_sz) return false;
        if (mkdir(out, 0755) == 0) {
            chmod(out, 0755);
            return true;
        }
        if (errno != EEXIST) return false;
    }
    return false;
}

} // namespace

bool worlds_valid_backup_id(const char *id) {
    if (!id) return false;
    size_t n = strlen(id);
    if (n != 15 && n != 18) return false;
    for (size_t i = 0; i < 15; i++) {
        if (i == 8) {
            if (id[i] != '-') return false;
        } else if (!(id[i] >= '0' && id[i] <= '9')) {
            return false;
        }
    }
    if (n == 18) {
        if (id[15] != '-') return false;
        if (!(id[16] >= '0' && id[16] <= '9') ||
            !(id[17] >= '0' && id[17] <= '9'))
            return false;
    }
    return true;
}

bool worlds_valid_folder_name(const char *name) {
    if (!name || !name[0]) return false;
    size_t n = strlen(name);
    if (n >= WORLD_FOLDER_MAX || n == 0) return false;
    if (name[0] == '.') return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x20 || c == 0x7f || c == '/' || c == '\\') return false;
    }
    return true;
}

bool worlds_saves_dir(const char *game_dir, char *out, size_t out_sz) {
    if (!game_dir || !game_dir[0] || !out || out_sz == 0) return false;
    return join2(out, out_sz, game_dir, "saves");
}

bool worlds_world_dir(const char *game_dir, const char *folder, char *out,
                      size_t out_sz) {
    if (!worlds_valid_folder_name(folder)) return false;
    char saves[1024];
    if (!worlds_saves_dir(game_dir, saves, sizeof(saves))) return false;
    return join2(out, out_sz, saves, folder);
}

bool worlds_backup_root_default(char *out, size_t out_sz) {
    if (!out || out_sz == 0) return false;
    int n = snprintf(out, out_sz, "/data/tessel/backups");
    return n > 0 && (size_t)n < out_sz;
}

bool worlds_backup_dir(const char *backup_root, const char *id, char *out,
                       size_t out_sz) {
    if (!backup_root || !backup_root[0] || !worlds_valid_backup_id(id) ||
        !out || out_sz == 0)
        return false;
    return join2(out, out_sz, backup_root, id);
}

void worlds_manifest_encode(const char *in, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    out[0] = '\0';
    if (!in) return;
    size_t o = 0;
    static const char hex[] = "0123456789ABCDEF";
    for (size_t i = 0; in[i]; i++) {
        unsigned char c = (unsigned char)in[i];
        if (is_unreserved(c)) {
            if (o + 1 >= out_sz) break;
            out[o++] = (char)c;
        } else {
            if (o + 3 >= out_sz) break;
            out[o++] = '%';
            out[o++] = hex[c >> 4];
            out[o++] = hex[c & 15];
        }
    }
    out[o] = '\0';
}

bool worlds_manifest_decode(const char *in, char *out, size_t out_sz) {
    if (!in || !out || out_sz == 0) return false;
    size_t o = 0;
    for (size_t i = 0; in[i]; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c == '%') {
            int hi = hex_val(in[i + 1]);
            int lo = hi >= 0 ? hex_val(in[i + 2]) : -1;
            if (hi < 0 || lo < 0) {
                out[0] = '\0';
                return false;
            }
            c = (unsigned char)((hi << 4) | lo);
            if (c == 0) {
                out[0] = '\0';
                return false;
            }
            i += 2;
        }
        if (o + 1 >= out_sz) {
            out[0] = '\0';
            return false;
        }
        out[o++] = (char)c;
    }
    out[o] = '\0';
    return true;
}

bool worlds_format_utc_timestamp(long long unix_seconds, char *out, size_t out_sz) {
    if (!out || out_sz < 16) return false;
    long long year = 0;
    unsigned month = 0, day = 0, hour = 0, minute = 0, second = 0;
    split_unix_time(unix_seconds, &year, &month, &day, &hour, &minute, &second);
    int n = snprintf(out, out_sz, "%04lld%02u%02u-%02u%02u%02u", year, month,
                     day, hour, minute, second);
    return n == 15 && (size_t)n < out_sz;
}

void worlds_format_utc_datetime(long long unix_seconds, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    if (unix_seconds <= 0) {
        snprintf(out, out_sz, "Unknown");
        return;
    }
    long long year = 0;
    unsigned month = 0, day = 0, hour = 0, minute = 0, second = 0;
    split_unix_time(unix_seconds, &year, &month, &day, &hour, &minute, &second);
    snprintf(out, out_sz, "%04lld-%02u-%02u %02u:%02u", year, month, day, hour,
             minute);
}

int worlds_list(const char *game_dir, WorldList *out) {
    if (out) {
        out->count = 0;
        memset(out->items, 0, sizeof(out->items));
    }
    if (!game_dir || !game_dir[0] || !out) return 0;
    char saves[1024];
    if (!worlds_saves_dir(game_dir, saves, sizeof(saves))) return 0;
    if (!real_dir(saves)) return 0;
    DIR *d = opendir(saves);
    if (!d) return 0;
    std::vector<WorldEntry> found;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (!worlds_valid_folder_name(e->d_name)) continue;
        char full[1024];
        if (!join2(full, sizeof(full), saves, e->d_name)) continue;
        struct stat st;
        unsigned short mode = 0;
        if (!lstat_mode(full, &st, &mode) || !S_ISDIR((mode_t)mode)) continue;
        WorldEntry ent;
        memset(&ent, 0, sizeof(ent));
        snprintf(ent.folder, sizeof(ent.folder), "%s", e->d_name);
        WorldLevelMeta meta;
        bool meta_ok = world_level_read(full, &meta);
        if (meta_ok && meta.has_name)
            snprintf(ent.display_name, sizeof(ent.display_name), "%s", meta.name);
        else
            snprintf(ent.display_name, sizeof(ent.display_name), "%s", e->d_name);
        if (meta_ok && meta.has_last_played)
            ent.last_played_ms = meta.last_played_ms;
        measure_tree(full, &ent.size_bytes, &ent.file_count, 0);
        found.push_back(ent);
        if (found.size() >= 1024) break;
    }
    closedir(d);
    std::sort(found.begin(), found.end(),
              [](const WorldEntry &a, const WorldEntry &b) {
                  bool ak = a.last_played_ms > 0;
                  bool bk = b.last_played_ms > 0;
                  if (ak != bk) return ak;
                  if (ak && a.last_played_ms != b.last_played_ms)
                      return a.last_played_ms > b.last_played_ms;
                  return strcmp(a.folder, b.folder) < 0;
              });
    int n = (int)found.size();
    if (n > MAX_WORLDS) n = MAX_WORLDS;
    for (int i = 0; i < n; i++) {
        if (strlen(found[(size_t)i].folder) >= WORLD_FOLDER_MAX) continue;
        out->items[out->count++] = found[(size_t)i];
    }
    return out->count;
}

int worlds_list_backups(const char *backup_root, const char *world_folder,
                        WorldBackupList *out) {
    if (out) {
        out->count = 0;
        memset(out->items, 0, sizeof(out->items));
    }
    if (!backup_root || !backup_root[0] ||
        !worlds_valid_folder_name(world_folder) || !out)
        return 0;
    if (!real_dir(backup_root)) return 0;
    DIR *d = opendir(backup_root);
    if (!d) return 0;
    std::vector<WorldBackup> found;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (!worlds_valid_backup_id(e->d_name)) continue;
        char dir[1024];
        if (!join2(dir, sizeof(dir), backup_root, e->d_name)) continue;
        if (!real_dir(dir)) continue;
        char payload[1024];
        if (!join2(payload, sizeof(payload), dir, "world")) continue;
        if (!real_dir(payload)) continue;
        ManifestInfo info;
        if (!parse_manifest_file(dir, &info)) continue;
        if (strcmp(info.world, world_folder) != 0) continue;
        WorldBackup b;
        memset(&b, 0, sizeof(b));
        snprintf(b.id, sizeof(b.id), "%s", e->d_name);
        snprintf(b.world_folder, sizeof(b.world_folder), "%s", info.world);
        snprintf(b.profile, sizeof(b.profile), "%s", info.profile);
        snprintf(b.display_name, sizeof(b.display_name), "%s", info.display);
        b.created_unix = info.created;
        b.size_bytes = info.bytes;
        found.push_back(b);
    }
    closedir(d);
    std::sort(found.begin(), found.end(),
              [](const WorldBackup &a, const WorldBackup &b) {
                  return strcmp(a.id, b.id) > 0;
              });
    int n = (int)found.size();
    if (n > MAX_WORLD_BACKUPS) n = MAX_WORLD_BACKUPS;
    for (int i = 0; i < n; i++) out->items[out->count++] = found[(size_t)i];
    return out->count;
}

WorldFreeSpaceResult worlds_backup_preflight(const char *backup_root,
                                             long long need_bytes,
                                             WorldFreeSpaceFn space_fn,
                                             long long *free_out) {
    if (free_out) *free_out = -1;
    if (!backup_root || !backup_root[0] || need_bytes < 0) return WORLD_SPACE_UNKNOWN;
    if (!space_fn) return WORLD_SPACE_UNKNOWN;
    long long free_b = 0;
    if (!space_fn(backup_root, &free_b) || free_b < 0) return WORLD_SPACE_UNKNOWN;
    if (free_out) *free_out = free_b;
    long long reserve = WORLD_BACKUP_RESERVE_BYTES;
    long long need = need_bytes;
    if (need > LLONG_MAX - reserve) need = LLONG_MAX;
    else need += reserve;
    return free_b >= need ? WORLD_SPACE_OK : WORLD_SPACE_INSUFFICIENT;
}

bool worlds_backup_create(const char *game_dir, const char *world_folder,
                          const char *profile_name, const char *backup_root,
                          long long now_unix, WorldFreeSpaceFn space_fn,
                          char *backup_id_out, size_t id_sz,
                          char *err, size_t err_sz,
                          WorldProgressFn progress, void *progress_ctx,
                          WorldCancelFn cancelled, void *cancel_ctx) {
    if (backup_id_out && id_sz) backup_id_out[0] = '\0';
    if (!game_dir || !game_dir[0] || !backup_root || !backup_root[0] ||
        !worlds_valid_folder_name(world_folder) || !backup_id_out || id_sz == 0) {
        set_err(err, err_sz, "invalid world or backup path");
        return false;
    }
    if (now_unix < 0) now_unix = 0;
    char saves[1024], world_path[1024];
    if (!worlds_saves_dir(game_dir, saves, sizeof(saves)) ||
        !worlds_world_dir(game_dir, world_folder, world_path, sizeof(world_path)) ||
        !real_dir(saves) || !real_dir(world_path)) {
        set_err(err, err_sz, "world folder is missing or not a directory");
        return false;
    }
    if (!ensure_real_dir(backup_root)) {
        set_err(err, err_sz, "could not create backup folder");
        return false;
    }
    long long total_bytes = 0, total_files = 0;
    measure_tree(world_path, &total_bytes, &total_files, 0);
    long long free_b = -1;
    WorldFreeSpaceResult sr =
        worlds_backup_preflight(backup_root, total_bytes, space_fn, &free_b);
    if (sr == WORLD_SPACE_INSUFFICIENT) {
        long long need_disp = total_bytes > LLONG_MAX - WORLD_BACKUP_RESERVE_BYTES
                                  ? LLONG_MAX
                                  : total_bytes + WORLD_BACKUP_RESERVE_BYTES;
        set_err(err, err_sz,
                "not enough free space: need %lld MB, free %lld MB",
                need_disp / (1024 * 1024), free_b / (1024 * 1024));
        return false;
    }
    WorldProgress prog;
    memset(&prog, 0, sizeof(prog));
    prog.total_bytes = total_bytes;
    prog.total_files = total_files;
    if (progress) progress(progress_ctx, &prog);
    if (cancelled && cancelled(cancel_ctx)) {
        set_err(err, err_sz, "cancelled");
        return false;
    }

    static unsigned seq = 0;
    char staging[1024];
    if (!staging_path(backup_root, "backup", staging, sizeof(staging), &seq)) {
        set_err(err, err_sz, "could not create backup staging folder");
        return false;
    }
    char staging_world[1024];
    bool ok = join2(staging_world, sizeof(staging_world), staging, "world");
    if (!ok) set_err(err, err_sz, "backup staging path too long");
    if (ok)
        ok = copy_tree(world_path, staging_world, &prog, progress, progress_ctx,
                       cancelled, cancel_ctx, err, err_sz, 0);
    if (ok) {
        char manifest_path[1024];
        if (!join2(manifest_path, sizeof(manifest_path), staging, "manifest.txt")) {
            set_err(err, err_sz, "backup manifest path too long");
            ok = false;
        } else {
            char eworld[WORLD_FOLDER_MAX * 3 + 8];
            char edisplay[WORLD_NAME_MAX * 3 + 8];
            char eprofile[WORLD_BACKUP_PROFILE_MAX * 3 + 8];
            char display[WORLD_NAME_MAX] = "";
            WorldLevelMeta meta;
            if (world_level_read(world_path, &meta) && meta.has_name)
                snprintf(display, sizeof(display), "%s", meta.name);
            else
                snprintf(display, sizeof(display), "%s", world_folder);
            worlds_manifest_encode(world_folder, eworld, sizeof(eworld));
            worlds_manifest_encode(display, edisplay, sizeof(edisplay));
            worlds_manifest_encode(profile_name ? profile_name : "", eprofile,
                                   sizeof(eprofile));
            char manifest[2048];
            int mn = snprintf(
                manifest, sizeof(manifest),
                "version=1\nworld=%s\ndisplay=%s\nprofile=%s\ncreated=%lld\n"
                "bytes=%lld\nfiles=%lld\n",
                eworld, edisplay, eprofile, now_unix, total_bytes, total_files);
            if (mn <= 0 || (size_t)mn >= sizeof(manifest)) {
                set_err(err, err_sz, "backup manifest too large");
                ok = false;
            } else {
                int mflags = O_WRONLY | O_CREAT | O_EXCL;
#ifdef O_NOFOLLOW
                mflags |= O_NOFOLLOW;
#endif
                int fd = open(manifest_path, mflags, 0644);
                if (fd < 0) {
                    set_err(err, err_sz, "could not write backup manifest");
                    ok = false;
                } else {
                    bool wrote = fchmod(fd, 0644) == 0 &&
                                 write_all_fd(fd, manifest, (size_t)mn) &&
                                 fsync(fd) == 0;
                    if (close(fd) != 0) wrote = false;
                    if (!wrote) {
                        set_err(err, err_sz, "could not persist backup manifest");
                        ok = false;
                    }
                }
            }
        }
    }
    if (!ok) {
        remove_tree(staging, 0);
        return false;
    }
    // Claim a unique timestamped final directory (atomic rename on same fs).
    bool moved = false;
    for (int suffix = 0; suffix <= 99 && !moved; suffix++) {
        char id[WORLD_BACKUP_ID_MAX], final_dir[1024];
        if (!choice_id_path(backup_root, now_unix, suffix, id, sizeof(id),
                            final_dir, sizeof(final_dir)))
            continue;
        unsigned short mode = 0;
        if (tessel_lstat_mode(final_dir, &mode)) continue;
        if (rename(staging, final_dir) == 0) {
            snprintf(backup_id_out, id_sz, "%s", id);
            moved = true;
            break;
        }
        if (errno != EEXIST && errno != ENOTEMPTY) break;
    }
    if (!moved) {
        remove_tree(staging, 0);
        set_err(err, err_sz, "could not finalize backup folder");
        return false;
    }
    fsync_dir_best(backup_root);
    return true;
}

bool worlds_backup_restore(const char *game_dir, const char *world_folder,
                           const char *backup_root, const char *backup_id,
                           WorldFreeSpaceFn space_fn,
                           char *err, size_t err_sz,
                           WorldProgressFn progress, void *progress_ctx,
                           WorldCancelFn cancelled, void *cancel_ctx) {
    if (!game_dir || !game_dir[0] || !backup_root || !backup_root[0] ||
        !worlds_valid_folder_name(world_folder) ||
        !worlds_valid_backup_id(backup_id)) {
        set_err(err, err_sz, "invalid restore request");
        return false;
    }
    char backup_dir[1024];
    if (!worlds_backup_dir(backup_root, backup_id, backup_dir, sizeof(backup_dir)) ||
        !real_dir(backup_dir)) {
        set_err(err, err_sz, "backup not found");
        return false;
    }
    ManifestInfo info;
    if (!parse_manifest_file(backup_dir, &info) ||
        strcmp(info.world, world_folder) != 0) {
        set_err(err, err_sz, "backup does not match this world");
        return false;
    }
    char payload[1024];
    if (!join2(payload, sizeof(payload), backup_dir, "world") || !real_dir(payload)) {
        set_err(err, err_sz, "backup payload missing");
        return false;
    }
    if (!real_dir(game_dir)) {
        set_err(err, err_sz, "profile game folder is missing");
        return false;
    }
    char saves[1024], target[1024];
    if (!worlds_saves_dir(game_dir, saves, sizeof(saves)) ||
        !worlds_world_dir(game_dir, world_folder, target, sizeof(target))) {
        set_err(err, err_sz, "world path invalid");
        return false;
    }
    unsigned short smode = 0;
    if (!tessel_lstat_mode(saves, &smode)) {
        if (errno != ENOENT || !ensure_real_dir(saves)) {
            set_err(err, err_sz, "could not create saves folder");
            return false;
        }
    } else if (!S_ISDIR((mode_t)smode)) {
        set_err(err, err_sz, "saves path is not a directory");
        return false;
    }
    unsigned short tmode = 0;
    if (tessel_lstat_mode(target, &tmode)) {
        if (!S_ISDIR((mode_t)tmode)) {
            set_err(err, err_sz, "existing world path is not a directory");
            return false;
        }
    } else if (errno != ENOENT) {
        set_err(err, err_sz, "could not inspect world folder");
        return false;
    }
    long long total_bytes = 0, total_files = 0;
    measure_tree(payload, &total_bytes, &total_files, 0);
    long long free_b = -1;
    WorldFreeSpaceResult sr =
        worlds_backup_preflight(saves, total_bytes, space_fn, &free_b);
    if (sr == WORLD_SPACE_INSUFFICIENT) {
        set_err(err, err_sz,
                "not enough free space to restore: need %lld MB, free %lld MB",
                (total_bytes + WORLD_BACKUP_RESERVE_BYTES) / (1024 * 1024),
                free_b / (1024 * 1024));
        return false;
    }
    WorldProgress prog;
    memset(&prog, 0, sizeof(prog));
    prog.total_bytes = total_bytes;
    prog.total_files = total_files;
    if (progress) progress(progress_ctx, &prog);
    static unsigned seq = 0;
    char staging[1024];
    if (!staging_path(saves, "restore", staging, sizeof(staging), &seq)) {
        set_err(err, err_sz, "could not create restore staging folder");
        return false;
    }
    if (!copy_tree(payload, staging, &prog, progress, progress_ctx, cancelled,
                   cancel_ctx, err, err_sz, 0)) {
        remove_tree(staging, 0);
        return false;
    }
    unsigned short exist_mode = 0;
    bool existed = tessel_lstat_mode(target, &exist_mode);
    char old[1024];
    old[0] = '\0';
    if (existed) {
        if (!staging_path(saves, "old", old, sizeof(old), &seq)) {
            set_err(err, err_sz, "could not create restore rollback folder");
            remove_tree(staging, 0);
            return false;
        }
        // staging_path creates a directory; rmdir it so rename can claim it.
        rmdir(old);
        if (rename(target, old) != 0) {
            set_err(err, err_sz, "could not move existing world aside");
            remove_tree(staging, 0);
            return false;
        }
    }
    if (rename(staging, target) != 0) {
        set_err(err, err_sz, "could not move restored world into place");
        if (existed) rename(old, target);
        remove_tree(staging, 0);
        return false;
    }
    if (existed) remove_tree(old, 0);
    fsync_dir_best(saves);
    return true;
}

bool worlds_delete(const char *game_dir, const char *world_folder,
                   char *err, size_t err_sz,
                   WorldProgressFn progress, void *progress_ctx,
                   WorldCancelFn cancelled, void *cancel_ctx) {
    if (!game_dir || !game_dir[0] || !worlds_valid_folder_name(world_folder)) {
        set_err(err, err_sz, "invalid world path");
        return false;
    }
    char saves[1024], target[1024];
    if (!worlds_saves_dir(game_dir, saves, sizeof(saves)) ||
        !worlds_world_dir(game_dir, world_folder, target, sizeof(target)) ||
        !real_dir(saves) || !real_dir(target)) {
        set_err(err, err_sz, "world folder is missing or not a directory");
        return false;
    }
    long long total_bytes = 0, total_files = 0;
    measure_tree(target, &total_bytes, &total_files, 0);
    WorldProgress prog;
    memset(&prog, 0, sizeof(prog));
    prog.total_bytes = total_bytes;
    prog.total_files = total_files;
    if (progress) progress(progress_ctx, &prog);

    struct DelCtx {
        WorldProgress *prog;
        WorldProgressFn progress;
        void *ctx;
        WorldCancelFn cancelled;
        void *cancel_ctx;
    } dc = {&prog, progress, progress_ctx, cancelled, cancel_ctx};

    std::function<bool(const char *, int)> remove_rec =
        [&](const char *path, int depth) -> bool {
            if (depth > 32) return false;
            if (dc.cancelled && dc.cancelled(dc.cancel_ctx)) {
                set_err(err, err_sz, "cancelled");
                return false;
            }
            struct stat st;
            unsigned short mode = 0;
            if (!lstat_mode(path, &st, &mode)) return errno == ENOENT;
            if (!S_ISDIR((mode_t)mode)) {
                long long fsz = 0;
                if (S_ISREG((mode_t)mode) && tessel_file_size(path, &fsz) && fsz > 0)
                    add_metric(&dc.prog->done_bytes, fsz);
                if (unlink(path) != 0 && errno != ENOENT) return false;
                if (dc.prog) {
                    dc.prog->done_files++;
                    if (dc.progress) dc.progress(dc.ctx, dc.prog);
                }
                return true;
            }
            DIR *d = opendir(path);
            if (!d) return false;
            bool ok = true;
            struct dirent *e;
            while ((e = readdir(d)) != NULL) {
                if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
                    continue;
                char full[1024];
                if (!join2(full, sizeof(full), path, e->d_name)) {
                    ok = false;
                    continue;
                }
                if (!remove_rec(full, depth + 1)) {
                    ok = false;
                    break;
                }
            }
            closedir(d);
            if (ok && rmdir(path) != 0) ok = false;
            return ok;
        };
    if (!remove_rec(target, 0)) {
        if (!err || !err[0]) set_err(err, err_sz, "could not delete world folder");
        return false;
    }
    fsync_dir_best(saves);
    return true;
}
