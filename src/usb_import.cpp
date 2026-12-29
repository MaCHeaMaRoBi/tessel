#include "usb_import.h"
#include "disk_space.h"
#include "fs_util.h"
#include "profile_perms.h"

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstdarg>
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

struct PathProbe {
    bool exists;
    unsigned short mode;
    int err;
};

PathProbe probe_path(const char *path) {
    PathProbe p = {false, 0, 0};
    if (!path || !path[0]) {
        p.err = EINVAL;
        return p;
    }
    errno = 0;
    unsigned short mode = 0;
    bool ok = lstat_mode(path, &mode);
    p.exists = ok;
    p.mode = mode;
    if (!ok) p.err = errno ? errno : EIO;
    return p;
}

void append_text(char *out, size_t out_sz, size_t *len, const char *text) {
    if (!out || out_sz == 0 || !len || !text || *len >= out_sz) return;
    size_t avail = out_sz - *len;
    int n = snprintf(out + *len, avail, "%s", text);
    if (n < 0) return;
    if ((size_t)n >= avail)
        *len = out_sz - 1;
    else
        *len += (size_t)n;
}

bool join2(char *out, size_t out_sz, const char *a, const char *b) {
    if (!out || out_sz == 0 || !a || !b) return false;
    int n = snprintf(out, out_sz, "%s/%s", a, b);
    return n > 0 && (size_t)n < out_sz;
}

bool add_bytes(long long *total, long long add) {
    if (!total || add < 0) return false;
    if (*total > LLONG_MAX - add) {
        *total = LLONG_MAX;
        return true;
    }
    *total += add;
    return true;
}

long long plus_reserve(long long bytes) {
    if (bytes < 0) bytes = 0;
    if (bytes > LLONG_MAX - USB_IMPORT_RESERVE_BYTES) return LLONG_MAX;
    return bytes + USB_IMPORT_RESERVE_BYTES;
}

bool valid_utf8(const unsigned char *s, size_t n) {
    size_t i = 0;
    while (i < n) {
        unsigned char c = s[i];
        if (c < 0x80) {
            i++;
        } else if (c >= 0xC2 && c <= 0xDF) {
            if (i + 1 >= n || (s[i + 1] & 0xC0) != 0x80) return false;
            i += 2;
        } else if (c >= 0xE0 && c <= 0xEF) {
            if (i + 2 >= n || (s[i + 1] & 0xC0) != 0x80 ||
                (s[i + 2] & 0xC0) != 0x80)
                return false;
            unsigned cp = ((unsigned)(c & 0x0F) << 12) |
                          ((unsigned)(s[i + 1] & 0x3F) << 6) |
                          (unsigned)(s[i + 2] & 0x3F);
            if (cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF)) return false;
            i += 3;
        } else if (c >= 0xF0 && c <= 0xF4) {
            if (i + 3 >= n || (s[i + 1] & 0xC0) != 0x80 ||
                (s[i + 2] & 0xC0) != 0x80 || (s[i + 3] & 0xC0) != 0x80)
                return false;
            unsigned cp = ((unsigned)(c & 0x07) << 18) |
                          ((unsigned)(s[i + 1] & 0x3F) << 12) |
                          ((unsigned)(s[i + 2] & 0x3F) << 6) |
                          (unsigned)(s[i + 3] & 0x3F);
            if (cp < 0x10000 || cp > 0x10FFFF) return false;
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

bool file_size_nofollow(const char *path, long long *out) {
    if (!path || !out) return false;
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
    int fd = open(path, flags);
    if (fd < 0) return false;
    struct stat st;
    if (fstat(fd, &st) != 0 ||
        !S_ISREG((mode_t)tessel_stat_mode_bits(&st))) {
        close(fd);
        return false;
    }
    FILE *f = fdopen(fd, "rb");
    if (!f) {
        close(fd);
        return false;
    }
    bool ok = fseek(f, 0, SEEK_END) == 0;
    long sz = ok ? ftell(f) : -1L;
    if (fclose(f) != 0) ok = false;
    if (!ok || sz < 0) return false;
    *out = (long long)sz;
    return true;
}

std::vector<std::string> list_sorted(const char *dir) {
    std::vector<std::string> names;
    DIR *d = opendir(dir);
    if (!d) return names;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        names.push_back(e->d_name);
    }
    closedir(d);
    std::sort(names.begin(), names.end());
    return names;
}

bool remove_tree(const std::string &path, int depth) {
    if (depth > USB_IMPORT_MAX_DEPTH + 2) return false;
    unsigned short mode = 0;
    if (!lstat_mode(path.c_str(), &mode)) return errno == ENOENT;
    if (!S_ISDIR((mode_t)mode)) return unlink(path.c_str()) == 0;
    DIR *d = opendir(path.c_str());
    if (!d) return false;
    bool ok = true;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        std::string full = path + "/" + e->d_name;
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

bool cancelled(const UsbImportCancelFn fn, void *ctx) {
    return fn && fn(ctx);
}

void report(UsbImportProgress *prog, UsbImportProgressFn fn, void *ctx) {
    if (prog && fn) fn(ctx, prog);
}

struct TreeMeasure {
    long long bytes;
    long long files;
};

bool measure_tree_rec(const char *root, int depth, TreeMeasure *out,
                      UsbImportCancelFn cancel, void *cancel_ctx, char *err,
                      size_t err_sz) {
    if (depth > USB_IMPORT_MAX_DEPTH) {
        set_err(err, err_sz, "folder is too deep");
        return false;
    }
    if (cancelled(cancel, cancel_ctx)) {
        set_err(err, err_sz, "cancelled");
        return false;
    }
    DIR *d = opendir(root);
    if (!d) {
        set_err(err, err_sz, "could not open folder");
        return false;
    }
    std::vector<std::string> names;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        if (e->d_name[0] == '.') continue; // skip hidden entries, never follow
        names.push_back(e->d_name);
    }
    closedir(d);
    std::sort(names.begin(), names.end());
    for (size_t i = 0; i < names.size(); i++) {
        const std::string &name = names[i];
        if (!usb_import_valid_name(name.c_str())) {
            set_err(err, err_sz, "unsupported file name inside folder");
            return false;
        }
        std::string full = std::string(root) + "/" + name;
        if (full.size() >= 1024) {
            set_err(err, err_sz, "file path too long");
            return false;
        }
        unsigned short mode = 0;
        if (!lstat_mode(full.c_str(), &mode)) {
            set_err(err, err_sz, "could not inspect folder contents");
            return false;
        }
        if (S_ISLNK((mode_t)mode)) {
            set_err(err, err_sz, "folder contains a symlink");
            return false;
        }
        if (S_ISDIR((mode_t)mode)) {
            if (!measure_tree_rec(full.c_str(), depth + 1, out, cancel,
                                  cancel_ctx, err, err_sz))
                return false;
        } else if (S_ISREG((mode_t)mode)) {
            if (out->files >= USB_IMPORT_MAX_FILES) {
                set_err(err, err_sz, "folder has too many files");
                return false;
            }
            long long sz = 0;
            if (!file_size_nofollow(full.c_str(), &sz)) {
                set_err(err, err_sz, "could not measure file");
                return false;
            }
            add_bytes(&out->bytes, sz);
            out->files++;
        } else {
            set_err(err, err_sz, "folder contains a non-regular file");
            return false;
        }
    }
    return true;
}

uint16_t rd16(const unsigned char *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
uint32_t rd32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

bool read_at(FILE *f, long long off, unsigned char *buf, size_t n) {
    if (off < 0) return false;
    if (fseek(f, (long)off, SEEK_SET) != 0) return false;
    return fread(buf, 1, n, f) == n;
}

bool valid_zip_entry_name(const unsigned char *p, size_t n) {
    if (!p || n == 0 || n > 1024) return false;
    if (p[0] == '/' || p[n - 1] == '\\') return false;
    if (!valid_utf8(p, n)) return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = p[i];
        if (c < 0x20 || c == 0x7f || c == '\\' || c == 0) return false;
    }
    size_t start = 0;
    for (size_t i = 0; i <= n; i++) {
        if (i == n || p[i] == '/') {
            size_t clen = i - start;
            if (clen == 0) {
                if (i == n && i > 0 && p[i - 1] == '/') return true; // dir
                return false;
            }
            if (clen == 1 && p[start] == '.') return false;
            if (clen == 2 && p[start] == '.' && p[start + 1] == '.')
                return false;
            start = i + 1;
        }
    }
    return true;
}

bool validate_zip_fd(FILE *f, long long size, char *err, size_t err_sz) {
    if (size < 22) {
        set_err(err, err_sz, "zip is truncated or empty");
        return false;
    }
    const long long max_tail = 65557;
    long long tail_len = size < max_tail ? size : max_tail;
    long long tail_off = size - tail_len;
    std::vector<unsigned char> tail((size_t)tail_len);
    if (!read_at(f, tail_off, tail.data(), tail.size())) {
        set_err(err, err_sz, "could not read zip directory");
        return false;
    }
    long long eocd = -1;
    for (long long i = tail_len - 22; i >= 0; i--) {
        const unsigned char *p = tail.data() + (size_t)i;
        if (p[0] == 'P' && p[1] == 'K' && p[2] == 5 && p[3] == 6) {
            eocd = tail_off + i;
            break;
        }
    }
    if (eocd < 0) {
        set_err(err, err_sz, "not a valid zip file");
        return false;
    }
    unsigned char h[22];
    if (!read_at(f, eocd, h, sizeof(h))) {
        set_err(err, err_sz, "could not read zip directory");
        return false;
    }
    uint16_t disk = rd16(h + 4), cd_disk = rd16(h + 6);
    uint16_t entries_disk = rd16(h + 8), entries_total = rd16(h + 10);
    uint32_t cd_size = rd32(h + 12), cd_off = rd32(h + 16);
    uint16_t comment_len = rd16(h + 20);
    if (disk != 0 || cd_disk != 0 || entries_disk != entries_total) {
        set_err(err, err_sz, "multi-disk zip files are not supported");
        return false;
    }
    if (entries_total == 0 || entries_total > USB_IMPORT_MAX_ZIP_ENTRIES) {
        set_err(err, err_sz, "zip has an invalid entry count");
        return false;
    }
    if (entries_total == 0xFFFFu || cd_size == 0xFFFFFFFFu ||
        cd_off == 0xFFFFFFFFu) {
        set_err(err, err_sz, "zip64 archives are not supported");
        return false;
    }
    if (eocd + 22 + comment_len != size) {
        set_err(err, err_sz, "zip has trailing or truncated data");
        return false;
    }
    if ((long long)cd_off + (long long)cd_size > eocd ||
        cd_size == 0 || cd_size > USB_IMPORT_MAX_ZIP_CD_BYTES) {
        set_err(err, err_sz, "zip central directory is invalid");
        return false;
    }
    std::vector<unsigned char> cd(cd_size);
    if (!read_at(f, (long long)cd_off, cd.data(), cd.size())) {
        set_err(err, err_sz, "could not read zip directory");
        return false;
    }
    size_t pos = 0;
    for (unsigned entry = 0; entry < entries_total; entry++) {
        if (pos + 46 > cd.size()) {
            set_err(err, err_sz, "zip central directory is truncated");
            return false;
        }
        const unsigned char *p = cd.data() + pos;
        if (p[0] != 'P' || p[1] != 'K' || p[2] != 1 || p[3] != 2) {
            set_err(err, err_sz, "zip central directory is corrupt");
            return false;
        }
        uint16_t flags = rd16(p + 8);
        uint16_t name_len = rd16(p + 28);
        uint16_t extra_len = rd16(p + 30);
        uint16_t comment = rd16(p + 32);
        uint32_t local_off = rd32(p + 42);
        size_t rec_len = 46u + (size_t)name_len + (size_t)extra_len +
                         (size_t)comment;
        if (rec_len > cd.size() - pos || name_len == 0 ||
            (flags & 1u) != 0 ||
            !valid_zip_entry_name(p + 46, (size_t)name_len)) {
            set_err(err, err_sz, "zip has an unsafe or corrupt entry");
            return false;
        }
        if ((long long)local_off + 30 > size) {
            set_err(err, err_sz, "zip entry is out of bounds");
            return false;
        }
        unsigned char lh[30];
        if (!read_at(f, (long long)local_off, lh, sizeof(lh)) ||
            lh[0] != 'P' || lh[1] != 'K' || lh[2] != 3 || lh[3] != 4) {
            set_err(err, err_sz, "zip local file header is corrupt");
            return false;
        }
        uint16_t lname = rd16(lh + 26), lextra = rd16(lh + 28);
        if (lname != name_len ||
            (long long)local_off + 30 + (long long)lname + lextra > size) {
            set_err(err, err_sz, "zip local file header is out of bounds");
            return false;
        }
        std::vector<unsigned char> lnamebuf(name_len);
        if (!read_at(f, (long long)local_off + 30, lnamebuf.data(),
                     lnamebuf.size()) ||
            memcmp(lnamebuf.data(), p + 46, name_len) != 0) {
            set_err(err, err_sz, "zip local filename does not match");
            return false;
        }
        pos += rec_len;
    }
    if (pos != cd.size()) {
        set_err(err, err_sz, "zip central directory size mismatch");
        return false;
    }
    return true;
}

bool validate_zip_file(const char *path, long long size, char *err,
                       size_t err_sz) {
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
    int fd = open(path, flags);
    if (fd < 0) {
        set_err(err, err_sz, "zip file unreadable");
        return false;
    }
    struct stat st;
    if (fstat(fd, &st) != 0 ||
        !S_ISREG((mode_t)tessel_stat_mode_bits(&st))) {
        close(fd);
        set_err(err, err_sz, "zip is not a regular file");
        return false;
    }
    FILE *f = fdopen(fd, "rb");
    if (!f) {
        close(fd);
        set_err(err, err_sz, "zip file unreadable");
        return false;
    }
    bool ok = validate_zip_fd(f, size, err, err_sz);
    if (fclose(f) != 0 && ok) {
        set_err(err, err_sz, "zip read failed");
        ok = false;
    }
    return ok;
}

std::string safe_display(const char *name) {
    std::string out;
    if (!name) return "?";
    for (size_t i = 0; name[i] && i < 48; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c >= 0x20 && c < 0x7f) out.push_back((char)c);
        else out.push_back('?');
    }
    if (!out.empty()) return out;
    return "?";
}

bool ends_with_ci(const char *name, const char *sfx) {
    size_t n = strlen(name), s = strlen(sfx);
    if (n <= s) return false;
    for (size_t i = 0; i < s; i++) {
        unsigned char a = (unsigned char)name[n - s + i];
        unsigned char b = (unsigned char)sfx[i];
        if (a >= 'A' && a <= 'Z') a = (unsigned char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = (unsigned char)(b - 'A' + 'a');
        if (a != b) return false;
    }
    return true;
}

bool path_exists(const char *path) {
    unsigned short mode = 0;
    if (lstat_mode(path, &mode)) return true;
    return errno != ENOENT;
}

const char *usb_kind_source_dir(int kind) {
    switch (kind) {
    case USB_IMPORT_KIND_MOD: return "mods";
    case USB_IMPORT_KIND_RESOURCEPACK: return "resourcepacks";
    case USB_IMPORT_KIND_SHADERPACK: return "shaderpacks";
    case USB_IMPORT_KIND_WORLD: return "worlds";
    default: return "";
    }
}

bool dest_path_for(const char *game_dir, int kind, const char *name,
                   char *out, size_t out_sz) {
    char parent[1024];
    if (!game_dir || !name || !usb_import_valid_name(name)) return false;
    if (!join2(parent, sizeof(parent), game_dir,
               usb_import_kind_dir(kind)))
        return false;
    if (!join2(out, out_sz, parent, name)) return false;
    return profile_perms_path_within(game_dir, out);
}

void add_item(UsbImportPlan *plan, int kind, const char *name, bool is_dir,
              bool valid, bool conflict, long long bytes, long long files,
              const char *error) {
    if (plan->count >= USB_IMPORT_MAX_ITEMS) {
        if (!plan->warning[0])
            snprintf(plan->warning, sizeof(plan->warning),
                     "Only the first %d items are shown", USB_IMPORT_MAX_ITEMS);
        return;
    }
    UsbImportItem &it = plan->items[plan->count++];
    memset(&it, 0, sizeof(it));
    snprintf(it.name, sizeof(it.name), "%s", name ? name : "?");
    it.kind = (unsigned char)kind;
    it.is_dir = is_dir;
    it.valid = valid;
    it.conflict = conflict;
    it.size_bytes = bytes;
    it.file_count = files;
    if (error) snprintf(it.error, sizeof(it.error), "%s", error);
    if (valid) plan->valid_count++;
    else plan->invalid_count++;
}

bool scan_category(UsbImportPlan *plan, int kind, UsbImportProgress *prog,
                   UsbImportProgressFn progress, void *progress_ctx,
                   UsbImportCancelFn cancel, void *cancel_ctx, char *err,
                   size_t err_sz) {
    char catdir[1024];
    if (!join2(catdir, sizeof(catdir), plan->usb_root,
               usb_kind_source_dir(kind)))
        return true;
    unsigned short cat_mode = 0;
    if (!lstat_mode(catdir, &cat_mode)) return true;
    if (S_ISLNK((mode_t)cat_mode) || !S_ISDIR((mode_t)cat_mode)) {
        if (!plan->warning[0])
            snprintf(plan->warning, sizeof(plan->warning),
                     "Skipped %s: not a real folder",
                     usb_kind_source_dir(kind));
        return true;
    }
    std::vector<std::string> names = list_sorted(catdir);
    for (size_t i = 0; i < names.size(); i++) {
        if (cancelled(cancel, cancel_ctx)) {
            set_err(err, err_sz, "cancelled");
            return false;
        }
        const std::string &name = names[i];
        if (name.empty() || name[0] == '.') continue; // hidden/system noise
        if (plan->count >= USB_IMPORT_MAX_ITEMS) {
            if (!plan->warning[0])
                snprintf(plan->warning, sizeof(plan->warning),
                         "Only the first %d items are shown",
                         USB_IMPORT_MAX_ITEMS);
            break;
        }
        if (!usb_import_valid_name(name.c_str())) {
            std::string disp = safe_display(name.c_str());
            add_item(plan, kind, disp.c_str(), false, false, false, 0, 0,
                     "unsafe file name skipped");
            continue;
        }
        std::string src = std::string(catdir) + "/" + name;
        if (src.size() >= 1024) {
            add_item(plan, kind, name.c_str(), false, false, false, 0, 0,
                     "path too long");
            continue;
        }
        unsigned short mode = 0;
        if (!lstat_mode(src.c_str(), &mode)) {
            add_item(plan, kind, name.c_str(), false, false, false, 0, 0,
                     "could not inspect entry");
            continue;
        }
        bool is_dir = S_ISDIR((mode_t)mode);
        bool is_reg = S_ISREG((mode_t)mode);
        bool is_link = S_ISLNK((mode_t)mode);
        char ierr[96] = "";
        bool candidate = false;
        bool valid = false;
        long long bytes = 0, files = 0;
        char target[1024];
        if (kind == USB_IMPORT_KIND_MOD) {
            candidate = (is_reg && ends_with_ci(name.c_str(), ".jar")) ||
                        (is_link && ends_with_ci(name.c_str(), ".jar"));
            if (candidate) {
                if (is_link) {
                    snprintf(ierr, sizeof(ierr), "symlink skipped");
                } else if (!file_size_nofollow(src.c_str(), &bytes)) {
                    snprintf(ierr, sizeof(ierr), "could not measure file");
                } else if (!validate_zip_file(src.c_str(), bytes, ierr,
                                              sizeof(ierr))) {
                    // ierr set by zip validator
                } else {
                    files = 1;
                    valid = true;
                }
            }
        } else if (kind == USB_IMPORT_KIND_RESOURCEPACK ||
                   kind == USB_IMPORT_KIND_SHADERPACK) {
            bool zipfile = (is_reg || is_link) &&
                           ends_with_ci(name.c_str(), ".zip");
            candidate = zipfile || is_dir || is_link;
            if (is_link) {
                snprintf(ierr, sizeof(ierr), "symlink skipped");
            } else if (zipfile) {
                if (!file_size_nofollow(src.c_str(), &bytes)) {
                    snprintf(ierr, sizeof(ierr), "could not measure zip");
                } else if (!validate_zip_file(src.c_str(), bytes, ierr,
                                              sizeof(ierr))) {
                    // ierr set
                } else {
                    files = 1;
                    valid = true;
                }
            } else if (is_dir) {
                if (kind == USB_IMPORT_KIND_RESOURCEPACK) {
                    char meta[1200];
                    if (!join2(meta, sizeof(meta), src.c_str(), "pack.mcmeta")) {
                        snprintf(ierr, sizeof(ierr), "path too long");
                    } else {
                        unsigned short mm = 0;
                        if (!lstat_mode(meta, &mm) || !S_ISREG((mode_t)mm)) {
                            snprintf(ierr, sizeof(ierr),
                                     "missing pack.mcmeta");
                        }
                    }
                } else {
                    char shaders[1200];
                    if (!join2(shaders, sizeof(shaders), src.c_str(),
                               "shaders")) {
                        snprintf(ierr, sizeof(ierr), "path too long");
                    } else if (!real_dir(shaders)) {
                        snprintf(ierr, sizeof(ierr), "missing shaders folder");
                    }
                }
                if (!ierr[0]) {
                    TreeMeasure tm = {0, 0};
                    if (!measure_tree_rec(src.c_str(), 0, &tm, cancel,
                                          cancel_ctx, ierr, sizeof(ierr))) {
                        // ierr set
                    } else {
                        bytes = tm.bytes;
                        files = tm.files;
                        valid = true;
                    }
                }
            } else {
                candidate = false;
            }
        } else if (kind == USB_IMPORT_KIND_WORLD) {
            candidate = is_dir || is_link;
            if (is_link) {
                snprintf(ierr, sizeof(ierr), "symlink skipped");
            } else if (is_dir) {
                char level[1200];
                if (!join2(level, sizeof(level), src.c_str(), "level.dat")) {
                    snprintf(ierr, sizeof(ierr), "path too long");
                } else {
                    unsigned short lm = 0;
                    if (!lstat_mode(level, &lm) || !S_ISREG((mode_t)lm))
                        snprintf(ierr, sizeof(ierr), "missing level.dat");
                }
                if (!ierr[0]) {
                    TreeMeasure tm = {0, 0};
                    if (!measure_tree_rec(src.c_str(), 0, &tm, cancel,
                                          cancel_ctx, ierr, sizeof(ierr))) {
                        // ierr set
                    } else {
                        bytes = tm.bytes;
                        files = tm.files;
                        valid = true;
                    }
                }
            } else {
                candidate = false;
            }
        }
        if (!candidate) continue;
        bool conflict = false;
        if (valid && dest_path_for(plan->game_dir, kind, name.c_str(), target,
                                   sizeof(target))) {
            conflict = path_exists(target);
        }
        add_item(plan, kind, name.c_str(), is_dir, valid, conflict, bytes,
                 files, valid ? "" : (ierr[0] ? ierr : "skipped"));
        if (valid) {
            add_bytes(&plan->total_bytes, bytes);
            add_bytes(&plan->total_files, files);
            if (conflict) plan->conflict_count++;
        }
        prog->done_items++;
        prog->done_bytes = plan->total_bytes;
        prog->done_files = plan->total_files;
        snprintf(prog->item, sizeof(prog->item), "%s", name.c_str());
        report(prog, progress, progress_ctx);
    }
    return true;
}

} // namespace

const char *usb_import_kind_label(int kind) {
    switch (kind) {
    case USB_IMPORT_KIND_MOD: return "Mod";
    case USB_IMPORT_KIND_RESOURCEPACK: return "Resource pack";
    case USB_IMPORT_KIND_SHADERPACK: return "Shader pack";
    case USB_IMPORT_KIND_WORLD: return "World";
    default: return "Item";
    }
}

const char *usb_import_kind_dir(int kind) {
    switch (kind) {
    case USB_IMPORT_KIND_MOD: return "mods";
    case USB_IMPORT_KIND_RESOURCEPACK: return "resourcepacks";
    case USB_IMPORT_KIND_SHADERPACK: return "shaderpacks";
    case USB_IMPORT_KIND_WORLD: return "saves";
    default: return "";
    }
}

bool usb_import_valid_name(const char *name) {
    if (!name || !name[0]) return false;
    size_t n = strlen(name);
    if (n >= USB_IMPORT_NAME_MAX) return false;
    if (name[0] == '.') return false;
    if (!valid_utf8((const unsigned char *)name, n)) return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x20 || c == 0x7f || c == '/' || c == '\\') return false;
    }
    return true;
}

const char *usb_import_errno_name(int err) {
    switch (err) {
    case 0: return "OK";
    case ENOENT: return "ENOENT";
    case EACCES: return "EACCES";
    case EPERM: return "EPERM";
    case ENOTDIR: return "ENOTDIR";
    case EINVAL: return "EINVAL";
    case EIO: return "EIO";
    case EBUSY: return "EBUSY";
#ifdef ELOOP
    case ELOOP: return "ELOOP";
#endif
#ifdef ENAMETOOLONG
    case ENAMETOOLONG: return "ENAMETOOLONG";
#endif
#ifdef ENODEV
    case ENODEV: return "ENODEV";
#endif
#ifdef ENXIO
    case ENXIO: return "ENXIO";
#endif
#ifdef EMFILE
    case EMFILE: return "EMFILE";
#endif
#ifdef ENFILE
    case ENFILE: return "ENFILE";
#endif
    default: return "ERR";
    }
}

bool usb_import_discover_ex(const char *const *mounts, int mount_count,
                            UsbDiscovery *out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    out->mnt_errno = -1;
    if (!mounts || mount_count <= 0) return false;
    int n = mount_count;
    if (n > USB_IMPORT_MAX_MOUNTS) n = USB_IMPORT_MAX_MOUNTS;
    for (int i = 0; i < n; i++) {
        UsbMountCheck &c = out->checks[i];
        out->check_count = i + 1;
        const char *mount = mounts[i];
        if (!mount || !mount[0]) {
            c.mount_errno = EINVAL;
            c.tessel_errno = EINVAL;
            continue;
        }
        if (snprintf(c.mount, sizeof(c.mount), "%s", mount) >=
                (int)sizeof(c.mount) ||
            !join2(c.tessel, sizeof(c.tessel), mount, "tessel")) {
            c.mount_errno = EINVAL;
            c.tessel_errno = EINVAL;
            continue;
        }
        PathProbe mp = probe_path(c.mount);
        c.mount_exists = mp.exists;
        c.mount_errno = mp.err;
        if (mp.exists) {
            c.mount_is_dir = S_ISDIR((mode_t)mp.mode) != 0;
            c.mount_is_symlink = S_ISLNK((mode_t)mp.mode) != 0;
        }
        PathProbe tp = probe_path(c.tessel);
        c.tessel_exists = tp.exists;
        c.tessel_errno = tp.err;
        if (tp.exists) {
            c.tessel_is_dir = S_ISDIR((mode_t)tp.mode) != 0;
            c.tessel_is_symlink = S_ISLNK((mode_t)tp.mode) != 0;
        }
        if (!out->found && c.tessel_exists && c.tessel_is_dir &&
            !c.tessel_is_symlink) {
            if (snprintf(out->root, sizeof(out->root), "%s", c.tessel) <
                (int)sizeof(out->root)) {
                out->found = true;
            } else {
                out->root[0] = '\0';
            }
        }
    }
    return out->found;
}

bool usb_import_discover(const char *const *mounts, int mount_count,
                         char *out, size_t out_sz) {
    if (!out || out_sz == 0) return false;
    out[0] = '\0';
    UsbDiscovery disc;
    if (!usb_import_discover_ex(mounts, mount_count, &disc) || !disc.found)
        return false;
    if (snprintf(out, out_sz, "%s", disc.root) >= (int)out_sz) {
        out[0] = '\0';
        return false;
    }
    return true;
}

bool usb_import_find_usb_ex(UsbDiscovery *out) {
    static const char *const mounts[USB_IMPORT_MAX_MOUNTS] = {
        "/mnt/usb0", "/mnt/usb1", "/mnt/usb2", "/mnt/usb3",
        "/mnt/usb4", "/mnt/usb5", "/mnt/usb6", "/mnt/usb7",
    };
    if (!out) return false;
    bool found = usb_import_discover_ex(
        mounts, (int)(sizeof(mounts) / sizeof(mounts[0])), out);
    PathProbe mp = probe_path("/mnt");
    out->mnt_exists = mp.exists;
    out->mnt_errno = mp.err;
    out->mnt_is_dir = mp.exists && S_ISDIR((mode_t)mp.mode) != 0;
    return found;
}

bool usb_import_find_usb(char *out, size_t out_sz) {
    if (!out || out_sz == 0) return false;
    out[0] = '\0';
    UsbDiscovery disc;
    if (!usb_import_find_usb_ex(&disc) || !disc.found) return false;
    if (snprintf(out, out_sz, "%s", disc.root) >= (int)out_sz) {
        out[0] = '\0';
        return false;
    }
    return true;
}

void usb_import_format_not_found(const UsbDiscovery *disc, char *out,
                                 size_t out_sz) {
    if (!out || out_sz == 0) return;
    out[0] = '\0';
    if (!disc) {
        snprintf(out, out_sz,
                 "No USB stick with a tessel/ folder was found (no paths checked).");
        return;
    }
    size_t len = 0;
    append_text(out, out_sz, &len,
                "No USB stick with a tessel/ folder was found. Checked ");
    bool fixed_range = disc->check_count == USB_IMPORT_MAX_MOUNTS &&
                       strcmp(disc->checks[0].mount, "/mnt/usb0") == 0 &&
                       strcmp(disc->checks[7].mount, "/mnt/usb7") == 0;
    if (fixed_range) {
        append_text(out, out_sz, &len, "/mnt/usb0..7/tessel");
    } else if (disc->check_count == 1 && disc->checks[0].tessel[0]) {
        append_text(out, out_sz, &len, disc->checks[0].tessel);
    } else if (disc->check_count > 1) {
        char range[320];
        snprintf(range, sizeof(range), "%s/tessel .. %s/tessel",
                 disc->checks[0].mount,
                 disc->checks[disc->check_count - 1].mount);
        append_text(out, out_sz, &len, range);
    } else {
        append_text(out, out_sz, &len, "(no mount paths)");
    }
    append_text(out, out_sz, &len, "; ");
    char tmp[128];
    if (disc->mnt_errno >= 0) {
        if (disc->mnt_exists)
            append_text(out, out_sz, &len, "/mnt=visible, ");
        else {
            snprintf(tmp, sizeof(tmp), "/mnt=%s(%d), ",
                     usb_import_errno_name(disc->mnt_errno), disc->mnt_errno);
            append_text(out, out_sz, &len, tmp);
        }
    }
    if (disc->check_count <= 0) {
        append_text(out, out_sz, &len, "no mounts checked.");
        return;
    }
    bool all_same = true;
    const UsbMountCheck &first = disc->checks[0];
    for (int i = 1; i < disc->check_count; i++) {
        const UsbMountCheck &c = disc->checks[i];
        if (c.tessel_exists != first.tessel_exists ||
            c.tessel_errno != first.tessel_errno ||
            c.tessel_is_dir != first.tessel_is_dir ||
            c.tessel_is_symlink != first.tessel_is_symlink ||
            c.mount_exists != first.mount_exists ||
            c.mount_errno != first.mount_errno) {
            all_same = false;
            break;
        }
    }
    if (all_same && !first.tessel_exists) {
        snprintf(tmp, sizeof(tmp), "all tessel/ checks=%s(%d).",
                 usb_import_errno_name(first.tessel_errno),
                 first.tessel_errno);
        append_text(out, out_sz, &len, tmp);
    } else if (all_same && first.tessel_is_symlink) {
        append_text(out, out_sz, &len, "all tessel/ paths are symlinks.");
    } else if (all_same && first.tessel_exists && !first.tessel_is_dir) {
        append_text(out, out_sz, &len, "all tessel/ paths are not folders.");
    } else if (all_same && first.tessel_is_dir) {
        append_text(out, out_sz, &len, "found.");
    } else {
        for (int i = 0; i < disc->check_count; i++) {
            const UsbMountCheck &c = disc->checks[i];
            const char *base = strrchr(c.mount, '/');
            base = base ? base + 1 : c.mount;
            if (i > 0) append_text(out, out_sz, &len, ", ");
            if (c.tessel_exists) {
                if (c.tessel_is_symlink)
                    snprintf(tmp, sizeof(tmp), "%s/tessel=symlink", base);
                else if (!c.tessel_is_dir)
                    snprintf(tmp, sizeof(tmp), "%s/tessel=not-folder", base);
                else
                    snprintf(tmp, sizeof(tmp), "%s/tessel=dir", base);
            } else if (c.mount_exists) {
                snprintf(tmp, sizeof(tmp), "%s/tessel=%s(%d)", base,
                         usb_import_errno_name(c.tessel_errno),
                         c.tessel_errno);
            } else {
                snprintf(tmp, sizeof(tmp), "%s=%s(%d)/tessel=%s(%d)", base,
                         usb_import_errno_name(c.mount_errno),
                         c.mount_errno,
                         usb_import_errno_name(c.tessel_errno),
                         c.tessel_errno);
            }
            append_text(out, out_sz, &len, tmp);
        }
        append_text(out, out_sz, &len, ".");
    }
    if (disc->mnt_errno >= 0 && !disc->mnt_exists && !first.mount_exists) {
        bool no_mounts = true;
        for (int i = 0; i < disc->check_count; i++) {
            if (disc->checks[i].mount_exists) {
                no_mounts = false;
                break;
            }
        }
        if (no_mounts)
            append_text(out, out_sz, &len,
                        " /mnt is not visible to the app sandbox.");
    }
}

bool usb_import_validate_zip(const char *path, long long size, char *err,
                             size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!path || !path[0]) {
        set_err(err, err_sz, "zip path missing");
        return false;
    }
    unsigned short mode = 0;
    if (!lstat_mode(path, &mode)) {
        set_err(err, err_sz, "zip file missing");
        return false;
    }
    if (S_ISLNK((mode_t)mode) || !S_ISREG((mode_t)mode)) {
        set_err(err, err_sz, "zip is not a regular file");
        return false;
    }
    long long measured = 0;
    if (!file_size_nofollow(path, &measured)) {
        set_err(err, err_sz, "zip is not a regular file");
        return false;
    }
    if (size > 0 && measured != size) {
        // Use the measured size; a mismatch just means the caller's scan was
        // stale. Validation still runs against the current regular file.
    }
    return validate_zip_file(path, measured, err, err_sz);
}

bool usb_import_scan(const char *usb_tessel_root, const char *game_dir,
                     UsbImportPlan *out, char *err, size_t err_sz,
                     UsbImportProgressFn progress, void *progress_ctx,
                     UsbImportCancelFn cancel, void *cancel_ctx) {
    if (err && err_sz) err[0] = '\0';
    if (!out) {
        set_err(err, err_sz, "invalid scan output");
        return false;
    }
    memset(out, 0, sizeof(*out));
    out->free_bytes = -1;
    out->space_ok = true;
    if (!usb_tessel_root || !usb_tessel_root[0] || !game_dir ||
        !game_dir[0]) {
        set_err(err, err_sz, "USB or profile path missing");
        return false;
    }
    if (snprintf(out->usb_root, sizeof(out->usb_root), "%s", usb_tessel_root) >=
            (int)sizeof(out->usb_root) ||
        snprintf(out->game_dir, sizeof(out->game_dir), "%s", game_dir) >=
            (int)sizeof(out->game_dir)) {
        set_err(err, err_sz, "USB or profile path too long");
        return false;
    }
    if (!real_dir(usb_tessel_root)) {
        set_err(err, err_sz, "tessel folder is missing or not a directory");
        return false;
    }
    if (!real_dir(game_dir)) {
        set_err(err, err_sz, "profile game folder is missing");
        return false;
    }
    UsbImportProgress prog;
    memset(&prog, 0, sizeof(prog));
    prog.stage = 0;
    for (int kind = 0; kind < USB_IMPORT_KIND_COUNT; kind++) {
        if (!scan_category(out, kind, &prog, progress, progress_ctx, cancel,
                           cancel_ctx, err, err_sz)) {
            snprintf(out->error, sizeof(out->error), "%s",
                     err && err[0] ? err : "scan failed");
            return false;
        }
    }
    if (out->valid_count > 0) {
        long long free_b = 0;
        if (tessel_disk_free_bytes(out->game_dir, &free_b)) {
            out->free_known = true;
            out->free_bytes = free_b;
            long long need = plus_reserve(out->total_bytes);
            out->space_ok = free_b >= need;
        } else {
            out->free_known = false;
            out->free_bytes = -1;
            out->space_ok = true;
        }
    }
    return true;
}

namespace {

bool copy_file_nofollow(const std::string &src, const std::string &dst,
                        UsbImportProgress *prog, UsbImportProgressFn progress,
                        void *progress_ctx, UsbImportCancelFn cancel,
                        void *cancel_ctx, char *err, size_t err_sz) {
    if (cancelled(cancel, cancel_ctx)) {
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
#ifdef O_CLOEXEC
    sflags |= O_CLOEXEC;
#endif
    int sfd = open(src.c_str(), sflags);
    if (sfd < 0) {
        set_err(err, err_sz, "could not open source file");
        return false;
    }
    struct stat sst;
    if (fstat(sfd, &sst) != 0 ||
        !S_ISREG((mode_t)tessel_stat_mode_bits(&sst))) {
        close(sfd);
        set_err(err, err_sz, "source is not a regular file");
        return false;
    }
    int dflags = O_WRONLY | O_CREAT | O_EXCL;
#ifdef O_NOFOLLOW
    dflags |= O_NOFOLLOW;
#endif
#ifdef O_CLOEXEC
    dflags |= O_CLOEXEC;
#endif
    int dfd = open(dst.c_str(), dflags, PROFILE_GAME_FILE_MODE);
    if (dfd < 0) {
        close(sfd);
        set_err(err, err_sz, "could not create staging file");
        return false;
    }
    if (fchmod(dfd, PROFILE_GAME_FILE_MODE) != 0) {
        close(sfd);
        close(dfd);
        unlink(dst.c_str());
        set_err(err, err_sz, "could not set staging file mode");
        return false;
    }
    unsigned char buf[64 * 1024];
    bool ok = true;
    for (;;) {
        if (cancelled(cancel, cancel_ctx)) {
            set_err(err, err_sz, "cancelled");
            ok = false;
            break;
        }
        ssize_t r = read(sfd, buf, sizeof(buf));
        if (r < 0) {
            if (errno == EINTR) continue;
            set_err(err, err_sz, "read failed while copying from USB");
            ok = false;
            break;
        }
        if (r == 0) break;
        size_t off = 0;
        while (off < (size_t)r) {
            ssize_t w = write(dfd, buf + off, (size_t)r - off);
            if (w < 0) {
                if (errno == EINTR) continue;
                set_err(err, err_sz, "write failed while copying (disk full?)");
                ok = false;
                break;
            }
            if (w == 0) {
                set_err(err, err_sz, "short write while copying");
                ok = false;
                break;
            }
            off += (size_t)w;
        }
        if (!ok) break;
        prog->done_bytes += r;
        if (progress) progress(progress_ctx, prog);
    }
    if (ok && fsync(dfd) != 0) {
        set_err(err, err_sz, "fsync failed while copying");
        ok = false;
    }
    if (close(dfd) != 0 && ok) {
        set_err(err, err_sz, "close failed while copying");
        ok = false;
    }
    if (close(sfd) != 0 && ok) {
        set_err(err, err_sz, "close failed on USB source");
        ok = false;
    }
    if (!ok) {
        unlink(dst.c_str());
        return false;
    }
    prog->done_files++;
    if (progress) progress(progress_ctx, prog);
    return true;
}

bool copy_tree_nofollow(const std::string &src, const std::string &dst,
                        int depth, UsbImportProgress *prog,
                        UsbImportProgressFn progress, void *progress_ctx,
                        UsbImportCancelFn cancel, void *cancel_ctx, char *err,
                        size_t err_sz) {
    if (depth > USB_IMPORT_MAX_DEPTH) {
        set_err(err, err_sz, "folder is too deep");
        return false;
    }
    if (cancelled(cancel, cancel_ctx)) {
        set_err(err, err_sz, "cancelled");
        return false;
    }
    if (mkdir(dst.c_str(), PROFILE_GAME_DIR_MODE) != 0 && errno != EEXIST) {
        set_err(err, err_sz, "could not create staging folder");
        return false;
    }
    unsigned short dmode = 0;
    if (!lstat_mode(dst.c_str(), &dmode) || !S_ISDIR((mode_t)dmode) ||
        !set_dir_mode_nofollow(dst.c_str(), PROFILE_GAME_DIR_MODE)) {
        set_err(err, err_sz, "staging folder is unsafe");
        return false;
    }
    std::vector<std::string> names;
    DIR *d = opendir(src.c_str());
    if (!d) {
        set_err(err, err_sz, "could not open source folder");
        return false;
    }
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        if (e->d_name[0] == '.') continue;
        names.push_back(e->d_name);
    }
    closedir(d);
    std::sort(names.begin(), names.end());
    for (size_t i = 0; i < names.size(); i++) {
        const std::string &name = names[i];
        if (!usb_import_valid_name(name.c_str())) {
            set_err(err, err_sz, "unsupported file name inside folder");
            return false;
        }
        std::string sp = src + "/" + name;
        std::string dp = dst + "/" + name;
        if (sp.size() >= 1024 || dp.size() >= 1024) {
            set_err(err, err_sz, "path too long");
            return false;
        }
        unsigned short mode = 0;
        if (!lstat_mode(sp.c_str(), &mode)) {
            set_err(err, err_sz, "could not inspect source entry");
            return false;
        }
        if (S_ISLNK((mode_t)mode)) {
            set_err(err, err_sz, "folder contains a symlink");
            return false;
        }
        if (S_ISDIR((mode_t)mode)) {
            if (!copy_tree_nofollow(sp, dp, depth + 1, prog, progress,
                                    progress_ctx, cancel, cancel_ctx, err,
                                    err_sz))
                return false;
        } else if (S_ISREG((mode_t)mode)) {
            if (!copy_file_nofollow(sp, dp, prog, progress, progress_ctx,
                                    cancel, cancel_ctx, err, err_sz))
                return false;
        } else {
            set_err(err, err_sz, "folder contains a non-regular file");
            return false;
        }
    }
    return true;
}

bool recheck_item_source(const UsbImportPlan *plan, const UsbImportItem &it,
                         char *err, size_t err_sz) {
    char src_base[1200];
    char src[1200];
    if (!join2(src_base, sizeof(src_base), plan->usb_root,
               usb_kind_source_dir(it.kind)) ||
        !join2(src, sizeof(src), src_base, it.name)) {
        set_err(err, err_sz, "source path too long");
        return false;
    }
    unsigned short mode = 0;
    if (!lstat_mode(src, &mode) || S_ISLNK((mode_t)mode)) {
        set_err(err, err_sz, "source disappeared or became a symlink");
        return false;
    }
    if (it.is_dir) {
        if (!S_ISDIR((mode_t)mode)) {
            set_err(err, err_sz, "source folder changed type");
            return false;
        }
        return true;
    }
    if (!S_ISREG((mode_t)mode)) {
        set_err(err, err_sz, "source file changed type");
        return false;
    }
    long long sz = 0;
    if (!file_size_nofollow(src, &sz)) {
        set_err(err, err_sz, "source file unreadable");
        return false;
    }
    if ((it.kind == USB_IMPORT_KIND_MOD ||
         it.kind == USB_IMPORT_KIND_RESOURCEPACK ||
         it.kind == USB_IMPORT_KIND_SHADERPACK) &&
        !validate_zip_file(src, sz, err, err_sz))
        return false;
    return true;
}

bool make_staging_root(const char *game_dir, std::string *out, char *err,
                       size_t err_sz) {
    static unsigned seq = 0;
    for (int tries = 0; tries < 64; tries++) {
        unsigned n = __atomic_add_fetch(&seq, 1u, __ATOMIC_RELAXED);
        char cand[1024];
        int w = snprintf(cand, sizeof(cand), "%s/.tessel-import-%ld-%u",
                         game_dir, (long)getpid(), n);
        if (w <= 0 || (size_t)w >= sizeof(cand) ||
            !profile_perms_path_within(game_dir, cand)) {
            set_err(err, err_sz, "staging path is unsafe");
            return false;
        }
        unsigned short m = 0;
        if (lstat_mode(cand, &m)) continue;
        if (mkdir(cand, PROFILE_GAME_DIR_MODE) != 0) {
            if (errno == EEXIST) continue;
            set_err(err, err_sz, "could not create staging folder");
            return false;
        }
        if (!profile_perms_ensure_dir_under(game_dir, cand,
                                            PROFILE_GAME_DIR_MODE, true, true,
                                            err, err_sz))
            return false;
        *out = cand;
        return true;
    }
    set_err(err, err_sz, "could not allocate unique staging folder");
    return false;
}

bool make_backup_path(const char *dest, std::string *out, char *err,
                      size_t err_sz) {
    std::string parent(dest);
    size_t slash = parent.find_last_of('/');
    if (slash == std::string::npos || slash == 0) {
        set_err(err, err_sz, "destination path invalid");
        return false;
    }
    parent.resize(slash);
    static unsigned seq = 0;
    for (int tries = 0; tries < 64; tries++) {
        unsigned n = __atomic_add_fetch(&seq, 1u, __ATOMIC_RELAXED);
        char cand[1024];
        int w = snprintf(cand, sizeof(cand), "%s/.tessel-import-old-%ld-%u",
                         parent.c_str(), (long)getpid(), n);
        if (w <= 0 || (size_t)w >= sizeof(cand)) {
            set_err(err, err_sz, "backup path too long");
            return false;
        }
        unsigned short m = 0;
        if (lstat_mode(cand, &m)) continue;
        *out = cand;
        return true;
    }
    set_err(err, err_sz, "could not allocate backup path");
    return false;
}

struct CommitEntry {
    char dest[1024];
    char backup[1024];
    bool had_backup;
    bool created;
};

void rollback_commits(std::vector<CommitEntry> *committed) {
    for (int i = (int)committed->size() - 1; i >= 0; i--) {
        const CommitEntry &c = (*committed)[(size_t)i];
        unsigned short m = 0;
        if (lstat_mode(c.dest, &m)) remove_tree(c.dest, 0);
        if (c.had_backup) {
            unsigned short bm = 0;
            if (lstat_mode(c.backup, &bm)) rename(c.backup, c.dest);
        }
    }
    committed->clear();
}

} // namespace

bool usb_import_copy(const UsbImportPlan *plan, bool overwrite_conflicts,
                     char *err, size_t err_sz,
                     UsbImportProgressFn progress, void *progress_ctx,
                     UsbImportCancelFn cancel, void *cancel_ctx) {
    if (err && err_sz) err[0] = '\0';
    if (!plan || !plan->usb_root[0] || !plan->game_dir[0]) {
        set_err(err, err_sz, "invalid import plan");
        return false;
    }
    if (!real_dir(plan->usb_root) || !real_dir(plan->game_dir)) {
        set_err(err, err_sz, "USB or profile folder is unavailable");
        return false;
    }
    int valid_items = 0;
    long long total_bytes = 0, total_files = 0;
    for (int i = 0; i < plan->count; i++) {
        const UsbImportItem &it = plan->items[i];
        if (!it.valid) continue;
        if (!usb_import_valid_name(it.name) ||
            it.kind >= USB_IMPORT_KIND_COUNT) {
            set_err(err, err_sz, "invalid item in import plan");
            return false;
        }
        char dest[1024];
        if (!dest_path_for(plan->game_dir, it.kind, it.name, dest,
                           sizeof(dest))) {
            set_err(err, err_sz, "unsafe destination path");
            return false;
        }
        if (path_exists(dest) && !overwrite_conflicts) {
            set_err(err, err_sz,
                    "existing items require overwrite confirmation");
            return false;
        }
        add_bytes(&total_bytes, it.size_bytes);
        add_bytes(&total_files, it.file_count);
        valid_items++;
    }
    if (valid_items == 0) {
        set_err(err, err_sz, "no valid items to copy");
        return false;
    }
    long long free_b = 0;
    if (tessel_disk_free_bytes(plan->game_dir, &free_b)) {
        long long need = plus_reserve(total_bytes);
        if (free_b < need) {
            set_err(err, err_sz,
                    "not enough free space: need %lld MB, free %lld MB",
                    need / (1024 * 1024), free_b / (1024 * 1024));
            return false;
        }
    }
    UsbImportProgress prog;
    memset(&prog, 0, sizeof(prog));
    prog.total_bytes = total_bytes;
    prog.total_files = total_files;
    prog.total_items = valid_items;
    prog.stage = 1;
    std::string stage;
    if (!make_staging_root(plan->game_dir, &stage, err, err_sz)) return false;
    bool ok = true;
    // Create destination category folders before copy; they are real 0777
    // profile folders and never part of the USB stick.
    const char *cats[USB_IMPORT_KIND_COUNT] = {
        "mods", "resourcepacks", "shaderpacks", "saves",
    };
    for (int k = 0; k < USB_IMPORT_KIND_COUNT && ok; k++) {
        char parent[1024];
        if (!join2(parent, sizeof(parent), plan->game_dir, cats[k])) {
            set_err(err, err_sz, "profile folder path too long");
            ok = false;
            break;
        }
        if (!profile_perms_ensure_dir_under(plan->game_dir, parent,
                                            PROFILE_GAME_DIR_MODE, true, true,
                                            err, err_sz))
            ok = false;
    }
    int item_seq = 0;
    for (int i = 0; i < plan->count && ok; i++) {
        const UsbImportItem &it = plan->items[i];
        if (!it.valid) continue;
        if (cancelled(cancel, cancel_ctx)) {
            set_err(err, err_sz, "cancelled");
            ok = false;
            break;
        }
        snprintf(prog.item, sizeof(prog.item), "%s", it.name);
        if (progress) progress(progress_ctx, &prog);
        if (!recheck_item_source(plan, it, err, err_sz)) {
            ok = false;
            break;
        }
        char src_base[1200];
        char src[1200];
        char stage_dir[1024];
        char payload[1024];
        int w = snprintf(stage_dir, sizeof(stage_dir), "%s/item-%d",
                         stage.c_str(), item_seq++);
        if (w <= 0 || (size_t)w >= sizeof(stage_dir) ||
            !join2(payload, sizeof(payload), stage_dir, "payload")) {
            set_err(err, err_sz, "staging path too long");
            ok = false;
            break;
        }
        if (!profile_perms_ensure_dir_under(plan->game_dir, stage_dir,
                                            PROFILE_GAME_DIR_MODE, true, true,
                                            err, err_sz) ||
            !join2(src_base, sizeof(src_base), plan->usb_root,
                   usb_kind_source_dir(it.kind)) ||
            !join2(src, sizeof(src), src_base, it.name)) {
            if (!err || !err[0])
                set_err(err, err_sz, "source path is invalid");
            ok = false;
            break;
        }
        if (it.is_dir) {
            ok = copy_tree_nofollow(src, payload, 0, &prog, progress,
                                    progress_ctx, cancel, cancel_ctx, err,
                                    err_sz);
        } else {
            ok = copy_file_nofollow(src, payload, &prog, progress,
                                    progress_ctx, cancel, cancel_ctx, err,
                                    err_sz);
        }
    }
    if (ok && cancelled(cancel, cancel_ctx)) {
        set_err(err, err_sz, "cancelled");
        ok = false;
    }
    if (!ok) {
        remove_tree(stage, 0);
        return false;
    }
    // Re-check conflicts immediately before the non-cancelable commit.
    for (int i = 0; i < plan->count; i++) {
        const UsbImportItem &it = plan->items[i];
        if (!it.valid) continue;
        char dest[1024];
        if (!dest_path_for(plan->game_dir, it.kind, it.name, dest,
                           sizeof(dest))) {
            set_err(err, err_sz, "unsafe destination path");
            ok = false;
            break;
        }
        if (path_exists(dest) && !overwrite_conflicts) {
            set_err(err, err_sz,
                    "existing items require overwrite confirmation");
            ok = false;
            break;
        }
    }
    if (!ok) {
        remove_tree(stage, 0);
        return false;
    }
    prog.stage = 2;
    if (progress) progress(progress_ctx, &prog);
    if (ok) {
        int seq = 0;
        std::vector<CommitEntry> done;
        for (int i = 0; i < plan->count && ok; i++) {
            const UsbImportItem &it = plan->items[i];
            if (!it.valid) continue;
            char stage_item[1024], payload[1024], dest[1024];
            int w = snprintf(stage_item, sizeof(stage_item), "%s/item-%d",
                             stage.c_str(), seq++);
            if (w <= 0 || (size_t)w >= sizeof(stage_item) ||
                !join2(payload, sizeof(payload), stage_item, "payload") ||
                !dest_path_for(plan->game_dir, it.kind, it.name, dest,
                               sizeof(dest))) {
                set_err(err, err_sz, "destination path invalid");
                ok = false;
                break;
            }
            CommitEntry ce;
            memset(&ce, 0, sizeof(ce));
            snprintf(ce.dest, sizeof(ce.dest), "%s", dest);
            unsigned short dm = 0;
            if (lstat_mode(dest, &dm)) {
                if (!overwrite_conflicts) {
                    set_err(err, err_sz,
                            "existing items require overwrite confirmation");
                    ok = false;
                    break;
                }
                std::string backup;
                if (!make_backup_path(dest, &backup, err, err_sz)) {
                    ok = false;
                    break;
                }
                if (rename(dest, backup.c_str()) != 0) {
                    set_err(err, err_sz, "could not move existing item aside");
                    ok = false;
                    break;
                }
                snprintf(ce.backup, sizeof(ce.backup), "%s", backup.c_str());
                ce.had_backup = true;
                if (rename(payload, dest) != 0) {
                    int saved = errno;
                    (void)rename(backup.c_str(), dest);
                    set_err(err, err_sz, "could not finalize imported item: %s",
                            strerror(saved));
                    ok = false;
                    break;
                }
                ce.created = true;
            } else {
                if (rename(payload, dest) != 0) {
                    set_err(err, err_sz, "could not finalize imported item");
                    ok = false;
                    break;
                }
                ce.created = true;
            }
            done.push_back(ce);
            prog.done_items++;
            if (progress) progress(progress_ctx, &prog);
        }
        if (!ok) {
            rollback_commits(&done);
        } else {
            for (size_t i = 0; i < done.size(); i++) {
                if (done[i].had_backup)
                    remove_tree(done[i].backup, 0);
                char parent[1024];
                snprintf(parent, sizeof(parent), "%s", done[i].dest);
                char *slash = strrchr(parent, '/');
                if (slash) {
                    *slash = '\0';
                    fsync_dir_best(parent);
                }
            }
        }
    }
    remove_tree(stage, 0);
    if (!ok) return false;
    prog.stage = 3;
    if (progress) progress(progress_ctx, &prog);
    return true;
}
