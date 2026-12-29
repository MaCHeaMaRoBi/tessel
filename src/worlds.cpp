#include "worlds.h"
#include "fs_util.h"
#include "profile_perms.h"
#include "sha1.h"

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

bool lstat_mode(const char *path, unsigned short *mode) {
    return tessel_lstat_mode(path, mode);
}

bool real_dir(const char *path) {
    unsigned short mode = 0;
    return lstat_mode(path, &mode) && S_ISDIR((mode_t)mode);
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

long long metric_plus(long long a, long long b) {
    if (a < 0) a = 0;
    if (b < 0) b = 0;
    if (a > LLONG_MAX - b) return LLONG_MAX;
    return a + b;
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
        std::string full(root);
        full += '/';
        full += e->d_name;
        if (full.size() >= 1024) continue;
        unsigned short mode = 0;
        if (!lstat_mode(full.c_str(), &mode)) continue;
        if (S_ISDIR((mode_t)mode)) {
            measure_tree(full.c_str(), bytes, files, depth + 1);
        } else if (S_ISREG((mode_t)mode)) {
            long long sz = 0;
            if (tessel_file_size(full.c_str(), &sz) && sz >= 0) add_metric(bytes, sz);
            add_metric(files, 1);
        }
    }
    closedir(d);
}

// Recursively remove a path we own (staging/old folders) without following
// symlinks. Best-effort cleanup helper.
bool remove_tree(const std::string &path, int depth) {
    if (depth > 32) return false;
    unsigned short mode = 0;
    if (!lstat_mode(path.c_str(), &mode)) return errno == ENOENT;
    if (!S_ISDIR((mode_t)mode)) return unlink(path.c_str()) == 0;
    DIR *d = opendir(path.c_str());
    if (!d) return false;
    bool ok = true;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        std::string full(path);
        full += '/';
        full += e->d_name;
        if (full.size() >= 1024 || !remove_tree(full, depth + 1)) ok = false;
    }
    closedir(d);
    if (rmdir(path.c_str()) != 0) ok = false;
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
    unsigned short mode = 0;
    if (!lstat_mode(path, &mode) || !S_ISREG((mode_t)mode)) return false;
    long long sz = 0;
    if (!tessel_file_size(path, &sz) || sz <= 0 ||
        (unsigned long long)sz >= (unsigned long long)cap)
        return false;
    int flags = O_RDONLY;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
#ifdef O_NONBLOCK
    flags |= O_NONBLOCK;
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

bool set_dir_mode_nofollow(const char *path, unsigned mode) {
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
    if (close(fd) != 0) ok = false;
    return ok;
}

bool ensure_real_dir_mode(const char *path, unsigned mode) {
    if (!path || !path[0]) return false;
    unsigned short mode_bits = 0;
    if (!lstat_mode(path, &mode_bits)) {
        if (errno != ENOENT) return false;
        if (mkdir(path, (mode_t)mode) != 0 && errno != EEXIST) return false;
        if (!lstat_mode(path, &mode_bits)) return false;
    }
    if (!S_ISDIR((mode_t)mode_bits)) return false; // rejects symlinks
    if (!set_dir_mode_nofollow(path, mode)) return false;
    return real_dir(path);
}

bool ensure_real_dir(const char *path) {
    return ensure_real_dir_mode(path, 0755);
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

bool is_hex40(const std::string &s) {
    if (s.size() != 40) return false;
    for (size_t i = 0; i < 40; i++)
        if (hex_val(s[i]) < 0) return false;
    return true;
}

bool parse_hex20(const char *hex, unsigned char out[20]) {
    if (!hex || strlen(hex) < 40) return false;
    for (int i = 0; i < 20; i++) {
        int hi = hex_val(hex[i * 2]);
        int lo = hex_val(hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = (unsigned char)((hi << 4) | lo);
    }
    return true;
}

void digest_hex(const uint8_t digest[20], char out[41]) {
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 20; i++) {
        out[i * 2] = hex[digest[i] >> 4];
        out[i * 2 + 1] = hex[digest[i] & 15];
    }
    out[40] = '\0';
}

bool valid_rel_path(const char *p) {
    if (!p || !p[0]) return false;
    size_t n = strlen(p);
    if (n >= WORLD_BACKUP_REL_PATH_MAX) return false;
    if (p[0] == '/' || p[n - 1] == '/') return false;
    size_t comp_start = 0;
    for (size_t i = 0; i <= n; i++) {
        unsigned char c = (unsigned char)p[i];
        if (i < n && (c < 0x20 || c == 0x7f || c == '\\')) return false;
        if (i == n || c == '/') {
            size_t clen = i - comp_start;
            if (clen == 0) return false;
            if (clen == 1 && p[comp_start] == '.') return false;
            if (clen == 2 && p[comp_start] == '.' && p[comp_start + 1] == '.')
                return false;
            comp_start = i + 1;
        }
    }
    return true;
}

bool encode_rel_key(const std::string &raw, std::string *key) {
    if (!key || !valid_rel_path(raw.c_str())) return false;
    size_t cap = raw.size() * 3 + 1;
    std::vector<char> buf(cap);
    worlds_manifest_encode(raw.c_str(), buf.data(), buf.size());
    size_t n = strlen(buf.data());
    if (n == 0 || n >= WORLD_BACKUP_LINE_MAX) return false;
    key->assign(buf.data(), n);
    return true;
}

struct ManifestInfo {
    char world[WORLD_FOLDER_MAX];
    char display[WORLD_LEVEL_NAME_MAX];
    char profile[WORLD_BACKUP_PROFILE_MAX];
    long long created;
    long long bytes;
    long long files;
    int manifest_version;
    bool has_hashes;
    int origin;
    char tree_sha1[41];
};

bool parse_manifest_file(const char *backup_dir, ManifestInfo *out) {
    if (!backup_dir || !out) return false;
    memset(out, 0, sizeof(*out));
    char path[1024];
    if (!join2(path, sizeof(path), backup_dir, "manifest.txt")) return false;
    std::vector<char> buf(WORLD_BACKUP_MANIFEST_MAX);
    size_t len = 0;
    if (!read_file_small(path, buf.data(), buf.size(), &len)) return false;
    bool have_version = false, have_world = false, have_created = false;
    bool have_bytes = false, have_files = false, have_tree = false;
    bool seen_display = false, seen_profile = false, seen_origin = false;
    long long created = 0, bytes = 0, files = 0;
    int version = 0;
    int origin = WORLD_BACKUP_ORIGIN_MANUAL;
    char tree[41] = "";
    char *save = NULL;
    for (char *line = strtok_r(buf.data(), "\n", &save); line;
         line = strtok_r(NULL, "\n", &save)) {
        size_t n = strlen(line);
        while (n > 0 && line[n - 1] == '\r') line[--n] = '\0';
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char *key = line;
        const char *val = eq + 1;
        if (strcmp(key, "version") == 0) {
            if (have_version) return false;
            if (strcmp(val, "1") == 0) version = 1;
            else if (strcmp(val, "2") == 0) version = 2;
            else return false;
            have_version = true;
        } else if (strcmp(key, "world") == 0) {
            if (have_world) return false;
            if (!worlds_manifest_decode(val, out->world, sizeof(out->world)) ||
                !worlds_valid_folder_name(out->world))
                return false;
            have_world = true;
        } else if (strcmp(key, "display") == 0) {
            if (seen_display) return false;
            if (!worlds_manifest_decode(val, out->display, sizeof(out->display)))
                return false;
            seen_display = true;
        } else if (strcmp(key, "profile") == 0) {
            if (seen_profile) return false;
            if (!worlds_manifest_decode(val, out->profile, sizeof(out->profile)))
                return false;
            seen_profile = true;
        } else if (strcmp(key, "created") == 0) {
            if (have_created) return false;
            char *end = NULL;
            created = strtoll(val, &end, 10);
            if (!end || *end != '\0' || created < 0) return false;
            have_created = true;
        } else if (strcmp(key, "bytes") == 0) {
            if (have_bytes) return false;
            char *end = NULL;
            bytes = strtoll(val, &end, 10);
            if (!end || *end != '\0' || bytes < 0) return false;
            have_bytes = true;
        } else if (strcmp(key, "files") == 0) {
            if (have_files) return false;
            char *end = NULL;
            files = strtoll(val, &end, 10);
            if (!end || *end != '\0' || files < 0) return false;
            have_files = true;
        } else if (strcmp(key, "tree_sha1") == 0) {
            if (have_tree) return false;
            std::string ts(val);
            if (!is_hex40(ts)) return false;
            snprintf(tree, sizeof(tree), "%s", val);
            have_tree = true;
        } else if (strcmp(key, "origin") == 0) {
            if (seen_origin) return false;
            if (strcmp(val, "manual") == 0)
                origin = WORLD_BACKUP_ORIGIN_MANUAL;
            else if (strcmp(val, "safety-restore") == 0)
                origin = WORLD_BACKUP_ORIGIN_SAFETY_RESTORE;
            else if (strcmp(val, "safety-delete") == 0)
                origin = WORLD_BACKUP_ORIGIN_SAFETY_DELETE;
            else
                return false;
            seen_origin = true;
        }
    }
    if (!have_version || !have_world || !have_created || !have_bytes) return false;
    if (version == 2) {
        if (!have_tree || !have_files || files > WORLD_BACKUP_MAX_FILES) return false;
    }
    out->created = created;
    out->bytes = bytes;
    out->files = have_files ? files : 0;
    out->manifest_version = version;
    out->has_hashes = version >= 2;
    out->origin = origin;
    snprintf(out->tree_sha1, sizeof(out->tree_sha1), "%s", tree);
    return true;
}

bool sidecar_quick_valid(const char *backup_dir) {
    char path[1024];
    if (!join2(path, sizeof(path), backup_dir, WORLD_BACKUP_FILES_NAME)) return false;
    unsigned short mode = 0;
    if (!lstat_mode(path, &mode) || !S_ISREG((mode_t)mode)) return false;
    long long sz = 0;
    if (!tessel_file_size(path, &sz) || sz <= 0 ||
        (unsigned long long)sz > WORLD_BACKUP_SIDECAR_MAX)
        return false;
    const size_t hlen = strlen(WORLD_BACKUP_FILES_HEADER) + 1;
    if ((unsigned long long)sz < hlen) return false;
    int flags = O_RDONLY;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
#ifdef O_NONBLOCK
    flags |= O_NONBLOCK;
#endif
    int fd = open(path, flags);
    if (fd < 0) return false;
    std::vector<char> buf(hlen);
    size_t got = 0;
    bool ok = true;
    while (got < hlen) {
        ssize_t r = read(fd, buf.data() + got, hlen - got);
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
    const char *want = WORLD_BACKUP_FILES_HEADER "\n";
    return memcmp(buf.data(), want, hlen) == 0;
}

struct ManifestEntry {
    std::string key; // canonical URL-encoded relative path
    unsigned char digest[20];
    long long size;
};

bool parse_sidecar(const char *backup_dir, const ManifestInfo &info,
                   std::vector<ManifestEntry> *entries,
                   char *err, size_t err_sz) {
    entries->clear();
    char path[1024];
    if (!join2(path, sizeof(path), backup_dir, WORLD_BACKUP_FILES_NAME)) {
        set_err(err, err_sz, "backup hash manifest is missing or invalid");
        return false;
    }
    unsigned short mode = 0;
    if (!lstat_mode(path, &mode) || !S_ISREG((mode_t)mode)) {
        set_err(err, err_sz, "backup hash manifest is missing or invalid");
        return false;
    }
    long long fsz = 0;
    if (!tessel_file_size(path, &fsz) || fsz <= 0 ||
        (unsigned long long)fsz > WORLD_BACKUP_SIDECAR_MAX) {
        set_err(err, err_sz, "backup hash manifest is missing or invalid");
        return false;
    }
    int flags = O_RDONLY;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
#ifdef O_NONBLOCK
    flags |= O_NONBLOCK;
#endif
    int fd = open(path, flags);
    if (fd < 0) {
        set_err(err, err_sz, "backup hash manifest is missing or invalid");
        return false;
    }
    Sha1 sh;
    sha1_init(&sh);
    std::vector<char> chunk(8192);
    std::string line;
    line.reserve(256);
    bool saw_header = false;
    bool ok = true;
    long long total_bytes = 0;
    auto corrupt = [&]() {
        ok = false;
    };
    auto handle_line = [&]() -> bool {
        if (line.empty()) return false;
        for (char c : line)
            if (c == '\r' || c == '\0') return false;
        if (!saw_header) {
            if (line != WORLD_BACKUP_FILES_HEADER) return false;
            saw_header = true;
            line.clear();
            return true;
        }
        if (line.size() > WORLD_BACKUP_LINE_MAX || line.size() < 44)
            return false;
        if (!is_hex40(line.substr(0, 40))) return false;
        if (line[40] != ' ') return false;
        size_t sp2 = line.find(' ', 41);
        if (sp2 == std::string::npos || sp2 == 41 || sp2 + 1 >= line.size())
            return false;
        std::string size_tok = line.substr(41, sp2 - 41);
        long long sz = 0;
        for (char c : size_tok) {
            if (c < '0' || c > '9') return false;
            int d = c - '0';
            if (sz > (LLONG_MAX - d) / 10) return false;
            sz = sz * 10 + d;
        }
        std::string key = line.substr(sp2 + 1);
        if (key.size() >= WORLD_BACKUP_LINE_MAX) return false;
        std::vector<char> dec(key.size() + 1);
        if (!worlds_manifest_decode(key.c_str(), dec.data(), dec.size()))
            return false;
        if (!valid_rel_path(dec.data())) return false;
        std::string canon;
        if (!encode_rel_key(dec.data(), &canon) || canon != key) return false;
        ManifestEntry ent;
        ent.key = key;
        ent.size = sz;
        if (!parse_hex20(line.c_str(), ent.digest)) return false;
        if (!entries->empty() && !(entries->back().key < ent.key)) return false;
        if ((long long)entries->size() >= WORLD_BACKUP_MAX_FILES) return false;
        if (!add_metric(&total_bytes, sz)) return false;
        entries->push_back(std::move(ent));
        line.clear();
        return true;
    };
    while (ok) {
        ssize_t r = read(fd, chunk.data(), chunk.size());
        if (r < 0) {
            if (errno == EINTR) continue;
            corrupt();
            break;
        }
        if (r == 0) break;
        sha1_update(&sh, chunk.data(), (size_t)r);
        for (ssize_t i = 0; i < r && ok; i++) {
            char c = chunk[(size_t)i];
            if (c == '\n') {
                if (!handle_line()) corrupt();
            } else {
                if (line.size() >= WORLD_BACKUP_LINE_MAX) {
                    corrupt();
                    break;
                }
                line.push_back(c);
            }
        }
    }
    if (close(fd) != 0) ok = false;
    if (ok && !line.empty()) ok = false; // final newline required
    if (ok && !saw_header) ok = false;
    if (ok) {
        uint8_t digest[20];
        sha1_final(&sh, digest);
        if (!sha1_hex_equal(info.tree_sha1, digest)) ok = false;
        if ((long long)entries->size() != info.files) ok = false;
        if (total_bytes != info.bytes) ok = false;
    }
    if (!ok) {
        entries->clear();
        set_err(err, err_sz, "backup hash manifest is corrupt");
        return false;
    }
    return true;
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

bool choice_id_path(const char *backup_root, long long now_unix, int suffix,
                    std::string *id_out, std::string *dir_out) {
    char base[32];
    if (!worlds_format_utc_timestamp(now_unix, base, sizeof(base))) return false;
    char id[WORLD_BACKUP_ID_MAX];
    int n;
    if (suffix <= 0) n = snprintf(id, sizeof(id), "%s", base);
    else n = snprintf(id, sizeof(id), "%s-%02d", base, suffix);
    if (n <= 0 || (size_t)n >= sizeof(id)) return false;
    if (!worlds_valid_backup_id(id)) return false;
    if (id_out) id_out->assign(id, (size_t)n);
    if (dir_out) {
        dir_out->assign(backup_root);
        dir_out->push_back('/');
        dir_out->append(id, (size_t)n);
    }
    return true;
}

bool staging_path(const char *parent, const char *tag, std::string *out,
                  unsigned *seq, unsigned mode) {
    for (int tries = 0; tries < 64; tries++) {
        unsigned n = __atomic_add_fetch(seq, 1u, __ATOMIC_RELAXED);
        char tail[96];
        int w = snprintf(tail, sizeof(tail), "/.tessel-%s-%ld-%u", tag,
                         (long)getpid(), n);
        if (w <= 0 || (size_t)w >= sizeof(tail)) return false;
        std::string candidate(parent);
        candidate += tail;
        if (mkdir(candidate.c_str(), (mode_t)mode) == 0) {
            if (!set_dir_mode_nofollow(candidate.c_str(), mode)) {
                (void)rmdir(candidate.c_str());
                return false;
            }
            if (out) *out = candidate;
            return true;
        }
        if (errno != EEXIST) return false;
    }
    return false;
}

const char *origin_name(int origin) {
    if (origin == WORLD_BACKUP_ORIGIN_SAFETY_RESTORE) return "safety-restore";
    if (origin == WORLD_BACKUP_ORIGIN_SAFETY_DELETE) return "safety-delete";
    return "manual";
}

void set_progress_stage(WorldProgress *prog, WorldProgressFn progress,
                        void *progress_ctx, int stage) {
    if (!prog) return;
    prog->stage = stage;
    if (progress) progress(progress_ctx, prog);
}

bool write_exclusive_file(const char *path, const char *data, size_t len,
                          const char *errmsg, char *err, size_t err_sz) {
    int flags = O_WRONLY | O_CREAT | O_EXCL;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    int fd = open(path, flags, 0644);
    if (fd < 0) {
        set_err(err, err_sz, "%s", errmsg);
        return false;
    }
    bool ok = fchmod(fd, 0644) == 0 && write_all_fd(fd, data, len) &&
              fsync(fd) == 0;
    if (close(fd) != 0) ok = false;
    if (!ok) {
        unlink(path);
        set_err(err, err_sz, "%s", errmsg);
    }
    return ok;
}

bool write_sidecar(const char *backup_dir, std::vector<ManifestEntry> *entries,
                   char tree_hex[41], char *err, size_t err_sz) {
    char path[1024];
    if (!join2(path, sizeof(path), backup_dir, WORLD_BACKUP_FILES_NAME)) {
        set_err(err, err_sz, "backup hash manifest path too long");
        return false;
    }
    std::sort(entries->begin(), entries->end(),
              [](const ManifestEntry &a, const ManifestEntry &b) {
                  return a.key < b.key;
              });
    for (size_t i = 0; i < entries->size(); i++) {
        if (i > 0 && !(entries->at(i - 1).key < entries->at(i).key)) {
            set_err(err, err_sz, "backup hash manifest has duplicate paths");
            return false;
        }
    }
    int flags = O_WRONLY | O_CREAT | O_EXCL;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    int fd = open(path, flags, 0644);
    if (fd < 0) {
        set_err(err, err_sz, "could not write backup hash manifest");
        return false;
    }
    Sha1 sh;
    sha1_init(&sh);
    bool ok = fchmod(fd, 0644) == 0;
    const char *header = WORLD_BACKUP_FILES_HEADER "\n";
    size_t hlen = strlen(header);
    if (ok) {
        ok = write_all_fd(fd, header, hlen);
        if (ok) sha1_update(&sh, header, hlen);
    }
    for (size_t i = 0; ok && i < entries->size(); i++) {
        char hex[41];
        digest_hex(entries->at(i).digest, hex);
        char sbuf[32];
        int sn = snprintf(sbuf, sizeof(sbuf), "%lld", entries->at(i).size);
        if (sn <= 0 || (size_t)sn >= sizeof(sbuf)) {
            ok = false;
            break;
        }
        std::string line;
        line.reserve(40 + 1 + (size_t)sn + 1 + entries->at(i).key.size() + 1);
        line.append(hex, 40);
        line.push_back(' ');
        line.append(sbuf, (size_t)sn);
        line.push_back(' ');
        line += entries->at(i).key;
        line.push_back('\n');
        if (line.size() > WORLD_BACKUP_LINE_MAX ||
            !write_all_fd(fd, line.data(), line.size())) {
            ok = false;
            break;
        }
        sha1_update(&sh, line.data(), line.size());
    }
    if (ok && fsync(fd) != 0) ok = false;
    if (close(fd) != 0) ok = false;
    if (!ok) {
        unlink(path);
        set_err(err, err_sz, "could not persist backup hash manifest");
        return false;
    }
    uint8_t digest[20];
    sha1_final(&sh, digest);
    digest_hex(digest, tree_hex);
    return true;
}

struct CopyCtx {
    WorldProgress *prog;
    WorldProgressFn progress;
    void *progress_ctx;
    WorldCancelFn cancelled;
    void *cancel_ctx;
    unsigned char *copy_buf;
    size_t copy_buf_bytes;
    bool collect_hashes;
    bool reject_nonregular;
    std::vector<ManifestEntry> *entries;
    const char *copy_root;
    unsigned dir_mode;
    unsigned file_mode;
};

bool copy_file_no_follow(const std::string &src, const std::string &dst,
                         const std::string &rel, CopyCtx *ctx,
                         char *err, size_t err_sz) {
    if (ctx->cancelled && ctx->cancelled(ctx->cancel_ctx)) {
        set_err(err, err_sz, "cancelled");
        return false;
    }
    int sflags = O_RDONLY;
#ifdef O_NOFOLLOW
    sflags |= O_NOFOLLOW;
#endif
#ifdef O_NONBLOCK
    sflags |= O_NONBLOCK;
#endif
    int sfd = open(src.c_str(), sflags);
    if (sfd < 0) {
        set_err(err, err_sz, "could not open source file");
        return false;
    }
    int dflags = O_WRONLY | O_CREAT | O_EXCL;
#ifdef O_NOFOLLOW
    dflags |= O_NOFOLLOW;
#endif
    int dfd = open(dst.c_str(), dflags, (mode_t)ctx->file_mode);
    if (dfd < 0) {
        close(sfd);
        set_err(err, err_sz, "could not create backup file");
        return false;
    }
    if (fchmod(dfd, (mode_t)ctx->file_mode) != 0) {
        close(sfd);
        close(dfd);
        unlink(dst.c_str());
        set_err(err, err_sz, "could not set backup file mode");
        return false;
    }
    Sha1 sh;
    if (ctx->collect_hashes) sha1_init(&sh);
    long long total = 0;
    bool ok = true;
    for (;;) {
        if (ctx->cancelled && ctx->cancelled(ctx->cancel_ctx)) {
            ok = false;
            set_err(err, err_sz, "cancelled");
            break;
        }
        ssize_t r = read(sfd, ctx->copy_buf, ctx->copy_buf_bytes);
        if (r < 0) {
            if (errno == EINTR) continue;
            ok = false;
            set_err(err, err_sz, "read failed while copying world");
            break;
        }
        if (r == 0) break;
        if (ctx->cancelled && ctx->cancelled(ctx->cancel_ctx)) {
            ok = false;
            set_err(err, err_sz, "cancelled");
            break;
        }
        size_t off = 0;
        while (off < (size_t)r) {
            ssize_t w = write(dfd, ctx->copy_buf + off, (size_t)r - off);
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
        if (ctx->collect_hashes) sha1_update(&sh, ctx->copy_buf, (size_t)r);
        total += r;
        ctx->prog->done_bytes += r;
        if (ctx->progress) ctx->progress(ctx->progress_ctx, ctx->prog);
        if (ctx->cancelled && ctx->cancelled(ctx->cancel_ctx)) {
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
    if (!ok) {
        unlink(dst.c_str());
        return false;
    }
    if (ctx->collect_hashes) {
        std::string key;
        if (!encode_rel_key(rel, &key)) {
            unlink(dst.c_str());
            set_err(err, err_sz, "world contains an unsupported file name");
            return false;
        }
        if ((long long)ctx->entries->size() >= WORLD_BACKUP_MAX_FILES) {
            unlink(dst.c_str());
            set_err(err, err_sz, "world has too many files for a backup");
            return false;
        }
        ManifestEntry ent;
        ent.key = key;
        ent.size = total;
        sha1_final(&sh, ent.digest);
        ctx->entries->push_back(std::move(ent));
    }
    ctx->prog->done_files++;
    if (ctx->progress) ctx->progress(ctx->progress_ctx, ctx->prog);
    return true;
}

bool copy_tree(const std::string &src, const std::string &dst,
               const std::string &rel, CopyCtx *ctx,
               char *err, size_t err_sz, int depth) {
    if (depth > 32) {
        set_err(err, err_sz, "world folder is too deep");
        return false;
    }
    if (ctx->cancelled && ctx->cancelled(ctx->cancel_ctx)) {
        set_err(err, err_sz, "cancelled");
        return false;
    }
    if (!ctx->copy_root || !ctx->dir_mode || !ctx->file_mode) {
        set_err(err, err_sz, "copy mode policy missing");
        return false;
    }
    if (!profile_perms_ensure_dir_under(ctx->copy_root, dst.c_str(),
                                        ctx->dir_mode, true, true, err,
                                        err_sz)) {
        set_err(err, err_sz, "could not create destination folder");
        return false;
    }
    DIR *d = opendir(src.c_str());
    if (!d) {
        set_err(err, err_sz, "could not open source folder");
        return false;
    }
    bool ok = true;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        std::string sp(src);
        sp += '/';
        sp += e->d_name;
        std::string dp(dst);
        dp += '/';
        dp += e->d_name;
        if (sp.size() >= 1024 || dp.size() >= 1024) {
            set_err(err, err_sz, "world path is too long");
            ok = false;
            break;
        }
        std::string child_rel = rel;
        if (!child_rel.empty()) child_rel += '/';
        child_rel += e->d_name;
        unsigned short mode = 0;
        if (!lstat_mode(sp.c_str(), &mode)) {
            set_err(err, err_sz, "could not inspect world file");
            ok = false;
            break;
        }
        if (S_ISDIR((mode_t)mode)) {
            if (!copy_tree(sp, dp, child_rel, ctx, err, err_sz, depth + 1)) {
                ok = false;
                break;
            }
        } else if (S_ISREG((mode_t)mode)) {
            if (!copy_file_no_follow(sp, dp, child_rel, ctx, err, err_sz)) {
                ok = false;
                break;
            }
        } else if (ctx->reject_nonregular) {
            set_err(err, err_sz, "backup contains a symlink or non-regular file");
            ok = false;
            break;
        }
        // Symlinks and special files are intentionally skipped on backup,
        // never followed.
    }
    closedir(d);
    return ok;
}

bool compare_manifest_entries(const std::vector<ManifestEntry> &got,
                              const std::vector<ManifestEntry> &expected,
                              char *err, size_t err_sz) {
    if (got.size() != expected.size()) {
        set_err(err, err_sz, "backup verification failed: file count mismatch");
        return false;
    }
    for (size_t i = 0; i < expected.size(); i++) {
        if (got[i].key != expected[i].key) {
            set_err(err, err_sz, "backup verification failed: file list mismatch");
            return false;
        }
        if (got[i].size != expected[i].size) {
            set_err(err, err_sz, "backup verification failed: size mismatch");
            return false;
        }
        if (memcmp(got[i].digest, expected[i].digest, 20) != 0) {
            set_err(err, err_sz, "backup verification failed: checksum mismatch");
            return false;
        }
    }
    return true;
}

bool create_backup_internal(const char *game_dir, const char *world_folder,
                            const char *profile_name, const char *backup_root,
                            long long now_unix, int origin,
                            WorldFreeSpaceFn space_fn,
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
        long long need_disp = metric_plus(total_bytes, WORLD_BACKUP_RESERVE_BYTES);
        set_err(err, err_sz,
                "not enough free space: need %lld MB, free %lld MB",
                need_disp / (1024 * 1024), free_b / (1024 * 1024));
        return false;
    }
    WorldProgress prog;
    memset(&prog, 0, sizeof(prog));
    prog.total_bytes = total_bytes;
    prog.total_files = total_files;
    int measure_stage = origin == WORLD_BACKUP_ORIGIN_MANUAL
                            ? WORLD_STAGE_MEASURE
                            : WORLD_STAGE_SAFETY_BACKUP;
    set_progress_stage(&prog, progress, progress_ctx, measure_stage);
    if (cancelled && cancelled(cancel_ctx)) {
        set_err(err, err_sz, "cancelled");
        return false;
    }

    static unsigned seq = 0;
    std::string staging;
    if (!staging_path(backup_root, "backup", &staging, &seq, 0755)) {
        set_err(err, err_sz, "could not create backup staging folder");
        return false;
    }
    std::string staging_world = staging + "/world";
    unsigned char *copy_buf = (unsigned char *)malloc(64 * 1024);
    if (!copy_buf) {
        remove_tree(staging, 0);
        set_err(err, err_sz, "out of memory while copying world");
        return false;
    }
    std::vector<ManifestEntry> entries;
    CopyCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.prog = &prog;
    ctx.progress = progress;
    ctx.progress_ctx = progress_ctx;
    ctx.cancelled = cancelled;
    ctx.cancel_ctx = cancel_ctx;
    ctx.copy_buf = copy_buf;
    ctx.copy_buf_bytes = 64 * 1024;
    ctx.collect_hashes = true;
    ctx.reject_nonregular = false;
    ctx.entries = &entries;
    ctx.copy_root = staging.c_str();
    ctx.dir_mode = 0755;
    ctx.file_mode = 0644;
    bool ok = true;
    int copy_stage = origin == WORLD_BACKUP_ORIGIN_MANUAL
                         ? WORLD_STAGE_COPY
                         : WORLD_STAGE_SAFETY_BACKUP;
    prog.done_bytes = 0;
    prog.done_files = 0;
    set_progress_stage(&prog, progress, progress_ctx, copy_stage);
    if (ok) ok = copy_tree(world_path, staging_world, "", &ctx, err, err_sz, 0);
    free(copy_buf);
    if (ok) {
        char tree_hex[41] = "";
        if (!write_sidecar(staging.c_str(), &entries, tree_hex, err, err_sz)) {
            ok = false;
        } else {
            char manifest_path[1024];
            if (!join2(manifest_path, sizeof(manifest_path), staging.c_str(),
                       "manifest.txt")) {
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
                long long actual_bytes = 0;
                for (size_t i = 0; i < entries.size(); i++)
                    add_metric(&actual_bytes, entries[i].size);
                long long actual_files = (long long)entries.size();
                std::vector<char> manifest(WORLD_BACKUP_MANIFEST_MAX);
                int mn = snprintf(
                    manifest.data(), manifest.size(),
                    "version=2\nworld=%s\ndisplay=%s\nprofile=%s\ncreated=%lld\n"
                    "bytes=%lld\nfiles=%lld\ntree_sha1=%s\norigin=%s\n",
                    eworld, edisplay, eprofile, now_unix, actual_bytes,
                    actual_files, tree_hex, origin_name(origin));
                if (mn <= 0 || (size_t)mn >= manifest.size()) {
                    set_err(err, err_sz, "backup manifest too large");
                    ok = false;
                } else if (!write_exclusive_file(
                               manifest_path, manifest.data(), (size_t)mn,
                               "could not persist backup manifest", err, err_sz)) {
                    ok = false;
                } else {
                    fsync_dir_best(staging.c_str());
                }
            }
        }
    }
    if (!ok) {
        remove_tree(staging, 0);
        return false;
    }
    if (cancelled && cancelled(cancel_ctx)) {
        remove_tree(staging, 0);
        set_err(err, err_sz, "cancelled");
        return false;
    }
    // Claim a unique timestamped final directory (atomic rename on same fs).
    bool moved = false;
    std::string final_id, final_dir;
    for (int suffix = 0; suffix <= 99 && !moved; suffix++) {
        std::string id, dir;
        if (!choice_id_path(backup_root, now_unix, suffix, &id, &dir))
            continue;
        unsigned short mode = 0;
        if (tessel_lstat_mode(dir.c_str(), &mode)) continue;
        if (rename(staging.c_str(), dir.c_str()) == 0) {
            final_id = id;
            final_dir = dir;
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
    snprintf(backup_id_out, id_sz, "%s", final_id.c_str());
    fsync_dir_best(backup_root);
    return true;
}

WorldFreeSpaceResult restore_preflight(const char *saves,
                                       const char *backup_root,
                                       long long need_bytes,
                                       WorldFreeSpaceFn space_fn,
                                       long long *free_out) {
    if (free_out) *free_out = -1;
    if (!saves || !saves[0] || !backup_root || !backup_root[0] ||
        need_bytes < 0 || !space_fn)
        return WORLD_SPACE_UNKNOWN;
    long long fa = 0, fb = 0;
    if (!space_fn(saves, &fa) || fa < 0) return WORLD_SPACE_UNKNOWN;
    if (!space_fn(backup_root, &fb) || fb < 0) return WORLD_SPACE_UNKNOWN;
    long long free_b = fa < fb ? fa : fb;
    if (free_out) *free_out = free_b;
    long long need = metric_plus(need_bytes, WORLD_BACKUP_RESERVE_BYTES);
    if (need == LLONG_MAX || free_b < need) return WORLD_SPACE_INSUFFICIENT;
    return WORLD_SPACE_OK;
}

bool delete_tree_rec(const std::string &path, WorldProgress *prog,
                     WorldProgressFn progress, void *progress_ctx,
                     WorldCancelFn cancelled, void *cancel_ctx,
                     char *err, size_t err_sz, int depth) {
    if (depth > 32) {
        set_err(err, err_sz, "world folder is too deep");
        return false;
    }
    if (cancelled && cancelled(cancel_ctx)) {
        set_err(err, err_sz, "cancelled");
        return false;
    }
    unsigned short mode = 0;
    if (!lstat_mode(path.c_str(), &mode)) return errno == ENOENT;
    if (!S_ISDIR((mode_t)mode)) {
        long long fsz = 0;
        if (S_ISREG((mode_t)mode) && tessel_file_size(path.c_str(), &fsz) &&
            fsz > 0)
            add_metric(&prog->done_bytes, fsz);
        if (unlink(path.c_str()) != 0 && errno != ENOENT) {
            set_err(err, err_sz, "could not delete world file");
            return false;
        }
        prog->done_files++;
        if (progress) progress(progress_ctx, prog);
        return true;
    }
    DIR *d = opendir(path.c_str());
    if (!d) {
        set_err(err, err_sz, "could not open world folder");
        return false;
    }
    bool ok = true;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        std::string full(path);
        full += '/';
        full += e->d_name;
        if (full.size() >= 1024 ||
            !delete_tree_rec(full, prog, progress, progress_ctx, cancelled,
                             cancel_ctx, err, err_sz, depth + 1)) {
            ok = false;
            break;
        }
    }
    closedir(d);
    if (ok && rmdir(path.c_str()) != 0) {
        set_err(err, err_sz, "could not delete world folder");
        ok = false;
    }
    return ok;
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
            if (!in[i + 1] || !in[i + 2]) {
                out[0] = '\0';
                return false;
            }
            int hi = hex_val(in[i + 1]);
            int lo = hex_val(in[i + 2]);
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
        std::string full(saves);
        full += '/';
        full += e->d_name;
        if (full.size() >= 1024) continue;
        unsigned short mode = 0;
        if (!lstat_mode(full.c_str(), &mode) || !S_ISDIR((mode_t)mode)) continue;
        WorldEntry ent;
        memset(&ent, 0, sizeof(ent));
        snprintf(ent.folder, sizeof(ent.folder), "%s", e->d_name);
        WorldLevelMeta meta;
        bool meta_ok = world_level_read(full.c_str(), &meta);
        if (meta_ok && meta.has_name)
            snprintf(ent.display_name, sizeof(ent.display_name), "%s", meta.name);
        else
            snprintf(ent.display_name, sizeof(ent.display_name), "%s", e->d_name);
        if (meta_ok && meta.has_last_played)
            ent.last_played_ms = meta.last_played_ms;
        measure_tree(full.c_str(), &ent.size_bytes, &ent.file_count, 0);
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
        if (info.manifest_version >= 2 && !sidecar_quick_valid(dir)) continue;
        if (strcmp(info.world, world_folder) != 0) continue;
        WorldBackup b;
        memset(&b, 0, sizeof(b));
        snprintf(b.id, sizeof(b.id), "%s", e->d_name);
        snprintf(b.world_folder, sizeof(b.world_folder), "%s", info.world);
        snprintf(b.profile, sizeof(b.profile), "%s", info.profile);
        snprintf(b.display_name, sizeof(b.display_name), "%s", info.display);
        b.created_unix = info.created;
        b.size_bytes = info.bytes;
        b.manifest_version = info.manifest_version;
        b.has_hashes = info.has_hashes;
        b.legacy = !info.has_hashes;
        b.origin = info.origin;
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
    long long need = metric_plus(need_bytes, WORLD_BACKUP_RESERVE_BYTES);
    if (need == LLONG_MAX || free_b < need) return WORLD_SPACE_INSUFFICIENT;
    return WORLD_SPACE_OK;
}

bool worlds_backup_create(const char *game_dir, const char *world_folder,
                          const char *profile_name, const char *backup_root,
                          long long now_unix, WorldFreeSpaceFn space_fn,
                          char *backup_id_out, size_t id_sz,
                          char *err, size_t err_sz,
                          WorldProgressFn progress, void *progress_ctx,
                          WorldCancelFn cancelled, void *cancel_ctx) {
    return create_backup_internal(
        game_dir, world_folder, profile_name, backup_root, now_unix,
        WORLD_BACKUP_ORIGIN_MANUAL, space_fn, backup_id_out, id_sz, err, err_sz,
        progress, progress_ctx, cancelled, cancel_ctx);
}

bool worlds_backup_restore(const char *game_dir, const char *world_folder,
                           const char *profile_name,
                           const char *backup_root, const char *backup_id,
                           long long now_unix, WorldFreeSpaceFn space_fn,
                           char *safety_backup_id_out, size_t safety_id_sz,
                           bool *legacy_unverified_out,
                           char *err, size_t err_sz,
                           WorldProgressFn progress, void *progress_ctx,
                           WorldCancelFn cancelled, void *cancel_ctx) {
    if (safety_backup_id_out && safety_id_sz) safety_backup_id_out[0] = '\0';
    if (legacy_unverified_out) *legacy_unverified_out = false;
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
    if (!parse_manifest_file(backup_dir, &info)) {
        set_err(err, err_sz, "backup manifest is missing or corrupt");
        return false;
    }
    if (strcmp(info.world, world_folder) != 0) {
        set_err(err, err_sz, "backup does not match this world");
        return false;
    }
    char payload[1024];
    if (!join2(payload, sizeof(payload), backup_dir, "world") || !real_dir(payload)) {
        set_err(err, err_sz, "backup payload missing");
        return false;
    }
    bool legacy = info.manifest_version < 2 || !info.has_hashes;
    std::vector<ManifestEntry> expected_entries;
    if (!legacy) {
        if (!parse_sidecar(backup_dir, info, &expected_entries, err, err_sz))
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
        if (errno != ENOENT || !ensure_real_dir_mode(saves, PROFILE_GAME_DIR_MODE)) {
            set_err(err, err_sz, "could not create saves folder");
            return false;
        }
    } else if (!S_ISDIR((mode_t)smode)) {
        set_err(err, err_sz, "saves path is not a directory");
        return false;
    } else if (!ensure_real_dir_mode(saves, PROFILE_GAME_DIR_MODE)) {
        set_err(err, err_sz, "could not set saves folder permissions");
        return false;
    }
    unsigned short tmode = 0;
    bool existed = false;
    if (tessel_lstat_mode(target, &tmode)) {
        if (!S_ISDIR((mode_t)tmode)) {
            set_err(err, err_sz, "existing world path is not a directory");
            return false;
        }
        existed = true;
    } else if (errno != ENOENT) {
        set_err(err, err_sz, "could not inspect world folder");
        return false;
    }
    long long payload_bytes = 0, payload_files = 0;
    measure_tree(payload, &payload_bytes, &payload_files, 0);
    long long target_bytes = 0, target_files = 0;
    if (existed) measure_tree(target, &target_bytes, &target_files, 0);
    long long need_bytes = metric_plus(payload_bytes, existed ? target_bytes : 0);
    long long free_b = -1;
    WorldFreeSpaceResult sr =
        restore_preflight(saves, backup_root, need_bytes, space_fn, &free_b);
    if (sr == WORLD_SPACE_INSUFFICIENT) {
        long long need_disp = metric_plus(need_bytes, WORLD_BACKUP_RESERVE_BYTES);
        set_err(err, err_sz,
                "not enough free space to restore (including safety backup): "
                "need %lld MB, free %lld MB",
                need_disp / (1024 * 1024), free_b / (1024 * 1024));
        return false;
    }
    WorldProgress prog;
    memset(&prog, 0, sizeof(prog));
    prog.total_bytes = payload_bytes;
    prog.total_files = payload_files;
    set_progress_stage(&prog, progress, progress_ctx,
                       legacy ? WORLD_STAGE_COPY : WORLD_STAGE_VERIFY);
    if (cancelled && cancelled(cancel_ctx)) {
        set_err(err, err_sz, "cancelled");
        return false;
    }
    static unsigned seq = 0;
    std::string opdir, staging;
    if (!staging_path(saves, "restore", &opdir, &seq,
                      PROFILE_GAME_DIR_MODE)) {
        set_err(err, err_sz, "could not create restore staging folder");
        return false;
    }
    staging = opdir + "/world";
    if (!ensure_real_dir_mode(staging.c_str(), PROFILE_GAME_DIR_MODE)) {
        remove_tree(opdir, 0);
        set_err(err, err_sz, "could not create restore staging folder");
        return false;
    }
    {
        char meta_path[1024], enc_world[WORLD_FOLDER_MAX * 3 + 8];
        worlds_manifest_encode(world_folder, enc_world, sizeof(enc_world));
        if (!join2(meta_path, sizeof(meta_path), opdir.c_str(), "target") ||
            !write_exclusive_file(meta_path, enc_world, strlen(enc_world),
                                  "could not write restore target",
                                  err, err_sz)) {
            remove_tree(opdir, 0);
            return false;
        }
        fsync_dir_best(opdir.c_str());
    }
    unsigned char *copy_buf = (unsigned char *)malloc(64 * 1024);
    if (!copy_buf) {
        remove_tree(opdir, 0);
        set_err(err, err_sz, "out of memory while copying world");
        return false;
    }
    std::vector<ManifestEntry> got_entries;
    CopyCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.prog = &prog;
    ctx.progress = progress;
    ctx.progress_ctx = progress_ctx;
    ctx.cancelled = cancelled;
    ctx.cancel_ctx = cancel_ctx;
    ctx.copy_buf = copy_buf;
    ctx.copy_buf_bytes = 64 * 1024;
    ctx.collect_hashes = !legacy;
    ctx.reject_nonregular = true;
    ctx.entries = &got_entries;
    ctx.copy_root = staging.c_str();
    ctx.dir_mode = PROFILE_GAME_DIR_MODE;
    ctx.file_mode = PROFILE_GAME_FILE_MODE;
    bool ok = copy_tree(payload, staging, "", &ctx, err, err_sz, 0);
    free(copy_buf);
    if (ok && !legacy) {
        std::sort(got_entries.begin(), got_entries.end(),
                  [](const ManifestEntry &a, const ManifestEntry &b) {
                      return a.key < b.key;
                  });
        if (!compare_manifest_entries(got_entries, expected_entries, err, err_sz))
            ok = false;
    }
    if (!ok) {
        remove_tree(opdir, 0);
        return false;
    }
    if (cancelled && cancelled(cancel_ctx)) {
        remove_tree(opdir, 0);
        set_err(err, err_sz, "cancelled");
        return false;
    }
    char safety_id[WORLD_BACKUP_ID_MAX] = "";
    if (existed) {
        char berr[192] = "";
        char bid[WORLD_BACKUP_ID_MAX] = "";
        bool bok = create_backup_internal(
            game_dir, world_folder, profile_name, backup_root, now_unix,
            WORLD_BACKUP_ORIGIN_SAFETY_RESTORE, space_fn, bid, sizeof(bid),
            berr, sizeof(berr), progress, progress_ctx, cancelled, cancel_ctx);
        if (!bok) {
            remove_tree(opdir, 0);
            if (strcmp(berr, "cancelled") == 0)
                set_err(err, err_sz, "cancelled");
            else
                set_err(err, err_sz, "safety backup failed: %s",
                        berr[0] ? berr : "unknown error");
            return false;
        }
        snprintf(safety_id, sizeof(safety_id), "%s", bid);
        if (safety_backup_id_out && safety_id_sz)
            snprintf(safety_backup_id_out, safety_id_sz, "%s", safety_id);
    }
    if (cancelled && cancelled(cancel_ctx)) {
        remove_tree(opdir, 0);
        set_err(err, err_sz, "cancelled");
        return false;
    }
    // Critical swap section: check cancellation once, then complete the swap
    // without interruption. Existing data is restored on rename failure. All
    // hidden pieces live under opdir so startup cleanup can recover safely.
    set_progress_stage(&prog, progress, progress_ctx, WORLD_STAGE_SWAP);
    std::string old = opdir + "/old";
    bool existed_swap = existed;
    if (existed_swap) {
        if (rename(target, old.c_str()) != 0) {
            set_err(err, err_sz, "could not move existing world aside");
            remove_tree(opdir, 0);
            return false;
        }
    }
    if (rename(staging.c_str(), target) != 0) {
        set_err(err, err_sz, "could not move restored world into place");
        if (existed_swap) rename(old.c_str(), target);
        remove_tree(opdir, 0);
        return false;
    }
    if (existed_swap) remove_tree(old, 0);
    fsync_dir_best(saves);
    remove_tree(opdir, 0);
    fsync_dir_best(saves);
    if (legacy_unverified_out) *legacy_unverified_out = legacy;
    return true;
}

bool worlds_delete(const char *game_dir, const char *world_folder,
                   const char *profile_name, const char *backup_root,
                   long long now_unix, WorldFreeSpaceFn space_fn,
                   char *safety_backup_id_out, size_t safety_id_sz,
                   char *err, size_t err_sz,
                   WorldProgressFn progress, void *progress_ctx,
                   WorldCancelFn cancelled, void *cancel_ctx) {
    if (safety_backup_id_out && safety_id_sz) safety_backup_id_out[0] = '\0';
    if (!game_dir || !game_dir[0] || !backup_root || !backup_root[0] ||
        !worlds_valid_folder_name(world_folder)) {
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
    if (!ensure_real_dir(backup_root)) {
        set_err(err, err_sz, "could not create backup folder");
        return false;
    }
    long long total_bytes = 0, total_files = 0;
    measure_tree(target, &total_bytes, &total_files, 0);
    long long free_b = -1;
    WorldFreeSpaceResult sr =
        worlds_backup_preflight(backup_root, total_bytes, space_fn, &free_b);
    if (sr == WORLD_SPACE_INSUFFICIENT) {
        long long need_disp = metric_plus(total_bytes, WORLD_BACKUP_RESERVE_BYTES);
        set_err(err, err_sz,
                "not enough free space for safety backup: need %lld MB, "
                "free %lld MB",
                need_disp / (1024 * 1024), free_b / (1024 * 1024));
        return false;
    }
    WorldProgress prog;
    memset(&prog, 0, sizeof(prog));
    prog.total_bytes = total_bytes;
    prog.total_files = total_files;
    char safety_id[WORLD_BACKUP_ID_MAX] = "";
    char berr[192] = "";
    char bid[WORLD_BACKUP_ID_MAX] = "";
    bool bok = create_backup_internal(
        game_dir, world_folder, profile_name, backup_root, now_unix,
        WORLD_BACKUP_ORIGIN_SAFETY_DELETE, space_fn, bid, sizeof(bid),
        berr, sizeof(berr), progress, progress_ctx, cancelled, cancel_ctx);
    if (!bok) {
        if (strcmp(berr, "cancelled") == 0)
            set_err(err, err_sz, "cancelled");
        else
            set_err(err, err_sz, "safety backup failed: %s",
                    berr[0] ? berr : "unknown error");
        return false;
    }
    snprintf(safety_id, sizeof(safety_id), "%s", bid);
    if (safety_backup_id_out && safety_id_sz)
        snprintf(safety_backup_id_out, safety_id_sz, "%s", safety_id);
    if (cancelled && cancelled(cancel_ctx)) {
        set_err(err, err_sz, "cancelled");
        return false;
    }
    // Commit the delete with one atomic rename out of saves/. From this
    // point on cancellation is no longer allowed: finish removing the hidden
    // folder without cancel checks, and let startup cleanup handle crashes.
    static unsigned del_seq = 0;
    std::string trash;
    if (!staging_path(saves, "delete", &trash, &del_seq,
                      PROFILE_GAME_DIR_MODE)) {
        set_err(err, err_sz, "could not create delete staging folder");
        return false;
    }
    if (rmdir(trash.c_str()) != 0) {
        remove_tree(trash, 0);
        set_err(err, err_sz, "could not prepare delete staging folder");
        return false;
    }
    if (rename(target, trash.c_str()) != 0) {
        set_err(err, err_sz, "could not move world aside for deletion");
        return false;
    }
    fsync_dir_best(saves);
    memset(&prog, 0, sizeof(prog));
    prog.total_bytes = total_bytes;
    prog.total_files = total_files;
    set_progress_stage(&prog, progress, progress_ctx, WORLD_STAGE_DELETE);
    if (!delete_tree_rec(trash, &prog, progress, progress_ctx, NULL, NULL,
                         err, err_sz, 0)) {
        if (!err || !err[0]) set_err(err, err_sz, "could not delete world folder");
        return false;
    }
    fsync_dir_best(saves);
    return true;
}

int worlds_cleanup_leftovers(const char *game_dir, const char *backup_root) {
    int cleaned = 0;
    char saves[1024];
    if (game_dir && game_dir[0] &&
        worlds_saves_dir(game_dir, saves, sizeof(saves)) && real_dir(saves)) {
        DIR *d = opendir(saves);
        if (d) {
            struct dirent *e;
            while ((e = readdir(d)) != NULL) {
                bool is_restore = strncmp(e->d_name, ".tessel-restore-", 16) == 0;
                bool is_delete = strncmp(e->d_name, ".tessel-delete-", 15) == 0;
                if (!is_restore && !is_delete) continue;
                char full[1024];
                if (!join2(full, sizeof(full), saves, e->d_name)) continue;
                unsigned short mode = 0;
                if (!lstat_mode(full, &mode) || !S_ISDIR((mode_t)mode)) continue;
                if (is_delete) {
                    if (remove_tree(full, 0)) cleaned++;
                    continue;
                }
                char meta_path[1024], meta_buf[WORLD_FOLDER_MAX * 3 + 8];
                size_t meta_len = 0;
                char folder[WORLD_FOLDER_MAX] = "";
                bool have_target =
                    join2(meta_path, sizeof(meta_path), full, "target") &&
                    read_file_small(meta_path, meta_buf, sizeof(meta_buf),
                                    &meta_len) &&
                    worlds_manifest_decode(meta_buf, folder, sizeof(folder)) &&
                    worlds_valid_folder_name(folder);
                char target[1024] = "";
                if (!have_target ||
                    !worlds_world_dir(game_dir, folder, target, sizeof(target))) {
                    char oldp[1024];
                    unsigned short omode = 0;
                    bool has_old = join2(oldp, sizeof(oldp), full, "old") &&
                                   lstat_mode(oldp, &omode) &&
                                   S_ISDIR((mode_t)omode);
                    if (!has_old && remove_tree(full, 0)) cleaned++;
                    continue;
                }
                unsigned short tmode = 0;
                if (lstat_mode(target, &tmode)) {
                    if (remove_tree(full, 0)) cleaned++;
                    continue;
                }
                char oldp[1024];
                unsigned short omode = 0;
                bool has_old = join2(oldp, sizeof(oldp), full, "old") &&
                               lstat_mode(oldp, &omode) &&
                               S_ISDIR((mode_t)omode);
                bool recovered = false;
                if (has_old && rename(oldp, target) == 0) {
                    fsync_dir_best(saves);
                    recovered = true;
                }
                if ((recovered || !has_old) && remove_tree(full, 0))
                    cleaned++;
            }
            closedir(d);
        }
    }
    if (backup_root && backup_root[0] && real_dir(backup_root)) {
        DIR *d = opendir(backup_root);
        if (d) {
            struct dirent *e;
            while ((e = readdir(d)) != NULL) {
                if (strncmp(e->d_name, ".tessel-backup-", 15) != 0) continue;
                char full[1024];
                if (!join2(full, sizeof(full), backup_root, e->d_name)) continue;
                unsigned short mode = 0;
                if (!lstat_mode(full, &mode) || !S_ISDIR((mode_t)mode)) continue;
                if (remove_tree(full, 0)) {
                    fsync_dir_best(backup_root);
                    cleaned++;
                }
            }
            closedir(d);
        }
    }
    return cleaned;
}
