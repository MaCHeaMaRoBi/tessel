#include "runtime_sync.h"

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

static void set_err(char *err, size_t err_sz, const char *msg) {
    if (err && err_sz) snprintf(err, err_sz, "%s", msg);
}

static bool read_stamp(const char *path, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return false;
    out[0] = '\0';
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char buf[128];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    if (n == 0) return false;
    buf[n] = '\0';
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r' ||
                     buf[n - 1] == ' ' || buf[n - 1] == '\t'))
        buf[--n] = '\0';
    snprintf(out, out_sz, "%s", buf);
    return out[0] != '\0';
}

static bool safe_rel_path(const char *p) {
    if (!p || !p[0] || p[0] == '/') return false;
    if (strchr(p, '\\') != NULL) return false;
    const char *s = p;
    while (*s) {
        const char *slash = strchr(s, '/');
        size_t n = slash ? (size_t)(slash - s) : strlen(s);
        if (n == 0 || (n == 1 && s[0] == '.') ||
            (n == 2 && s[0] == '.' && s[1] == '.'))
            return false;
        if (!slash) break;
        s = slash + 1;
    }
    return true;
}

static bool mkdir_parents(const char *file_path) {
    char dir[512];
    if (snprintf(dir, sizeof(dir), "%s", file_path) >= (int)sizeof(dir)) return false;
    char *slash = strrchr(dir, '/');
    if (!slash) return true;
    *slash = '\0';
    for (char *p = dir + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(dir, 0755) != 0 && errno != EEXIST) return false;
            *p = '/';
        }
    }
    if (mkdir(dir, 0755) != 0 && errno != EEXIST) return false;
    return true;
}

static bool ensure_jvm_extra(const char *dst_root, char *err, size_t err_sz) {
    char path[512];
    if (snprintf(path, sizeof(path), "%s/jvm_extra.txt", dst_root) >= (int)sizeof(path)) {
        set_err(err, err_sz, "jvm_extra path too long");
        return false;
    }
    if (access(path, F_OK) == 0) return true;
    FILE *f = fopen(path, "wb");
    if (!f) {
        set_err(err, err_sz, "could not write /data/tessel/jvm_extra.txt");
        return false;
    }
    static const char line[] = "--patch-module=jdk.net=/data/tessel/jdkpatch\n";
    bool ok = fwrite(line, 1, sizeof(line) - 1, f) == sizeof(line) - 1 && fflush(f) == 0;
    if (fclose(f) != 0) ok = false;
    if (!ok) {
        unlink(path);
        set_err(err, err_sz, "could not write /data/tessel/jvm_extra.txt");
        return false;
    }
    return true;
}

static const char *const CRITICAL_FILES[] = {
    "jre/25/lib/server/libjvm.prx",
    "jre/25/lib/modules",
    "jdkpatch/jdk/net/BsdSocketOptions.class",
};

static bool critical_present(const char *dst_root) {
    int count = (int)(sizeof(CRITICAL_FILES) / sizeof(CRITICAL_FILES[0]));
    for (int i = 0; i < count; i++) {
        char p[512];
        snprintf(p, sizeof(p), "%s/%s", dst_root, CRITICAL_FILES[i]);
        struct stat st;
        if (stat(p, &st) != 0 || !S_ISREG(st.st_mode)) return false;
    }
    return true;
}

static bool copy_exact(FILE *in, FILE *out, uint64_t size) {
    char buf[64 * 1024];
    uint64_t left = size;
    while (left > 0) {
        size_t want = left > sizeof(buf) ? sizeof(buf) : (size_t)left;
        size_t n = fread(buf, 1, want, in);
        if (n == 0) return false;
        if (fwrite(buf, 1, n, out) != n) return false;
        left -= n;
    }
    return true;
}

int runtime_sync_bundle(const char *bundle_path, const char *dst_root,
                        const char *version, char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!bundle_path || !dst_root || !version || !version[0]) {
        set_err(err, err_sz, "runtime sync inputs missing");
        return -1;
    }
    if (mkdir(dst_root, 0755) != 0 && errno != EEXIST) {
        set_err(err, err_sz, "could not create /data/tessel");
        return -1;
    }

    char stamp_path[512];
    if (snprintf(stamp_path, sizeof(stamp_path), "%s/.tessel_runtime_version", dst_root)
        >= (int)sizeof(stamp_path)) {
        set_err(err, err_sz, "runtime stamp path too long");
        return -1;
    }
    char have[64];
    if (read_stamp(stamp_path, have, sizeof(have)) &&
        strcmp(have, version) == 0 && critical_present(dst_root)) {
        if (!ensure_jvm_extra(dst_root, err, err_sz)) return -1;
        return 0;
    }

    FILE *bin = fopen(bundle_path, "rb");
    if (!bin) {
        set_err(err, err_sz, "bundled runtime missing from package");
        return -1;
    }
    char magic[8];
    if (fread(magic, 1, 8, bin) != 8 || memcmp(magic, "TESSELB1", 8) != 0) {
        fclose(bin);
        set_err(err, err_sz, "runtime bundle is invalid");
        return -1;
    }

    uint8_t hdr[12];
    while (fread(hdr, 1, sizeof(hdr), bin) == sizeof(hdr)) {
        uint32_t path_len = (uint32_t)hdr[0] | ((uint32_t)hdr[1] << 8) |
                            ((uint32_t)hdr[2] << 16) | ((uint32_t)hdr[3] << 24);
        uint64_t size = 0;
        for (int i = 0; i < 8; i++)
            size |= (uint64_t)hdr[4 + i] << (8 * i);
        if (path_len == 0 || path_len >= 384 || size > (uint64_t)512 * 1024 * 1024) {
            fclose(bin);
            set_err(err, err_sz, "runtime bundle is corrupt");
            return -1;
        }
        char rel[384];
        if (fread(rel, 1, path_len, bin) != path_len) {
            fclose(bin);
            set_err(err, err_sz, "runtime bundle is truncated");
            return -1;
        }
        rel[path_len] = '\0';
        if (!safe_rel_path(rel)) {
            fclose(bin);
            set_err(err, err_sz, "runtime bundle has an unsafe path");
            return -1;
        }
        char full[600];
        if (snprintf(full, sizeof(full), "%s/%s", dst_root, rel) >= (int)sizeof(full)) {
            fclose(bin);
            set_err(err, err_sz, "runtime destination path too long");
            return -1;
        }
        if (!mkdir_parents(full)) {
            fclose(bin);
            set_err(err, err_sz, "could not create runtime directories");
            return -1;
        }
        FILE *out = fopen(full, "wb");
        if (!out) {
            fclose(bin);
            set_err(err, err_sz, "could not write runtime file (storage full?)");
            return -1;
        }
        bool ok = copy_exact(bin, out, size);
        if (fflush(out) != 0) ok = false;
        if (fclose(out) != 0) ok = false;
        if (!ok) {
            fclose(bin);
            unlink(full);
            set_err(err, err_sz, "failed extracting runtime (storage full?)");
            return -1;
        }
        chmod(full, 0755);
    }
    bool bad_tail = ferror(bin) != 0;
    fclose(bin);
    if (bad_tail) {
        set_err(err, err_sz, "runtime bundle read error");
        return -1;
    }
    if (!critical_present(dst_root)) {
        set_err(err, err_sz, "runtime bundle missing required files");
        return -1;
    }
    if (!ensure_jvm_extra(dst_root, err, err_sz)) return -1;

    char stamp_tmp[520];
    if (snprintf(stamp_tmp, sizeof(stamp_tmp), "%s.tmp", stamp_path) >= (int)sizeof(stamp_tmp)) {
        set_err(err, err_sz, "runtime stamp path too long");
        return -1;
    }
    FILE *sf = fopen(stamp_tmp, "wb");
    if (!sf) {
        set_err(err, err_sz, "could not write runtime version stamp");
        return -1;
    }
    bool ok = fprintf(sf, "%s\n", version) > 0 && fflush(sf) == 0;
    if (fclose(sf) != 0 || !ok || rename(stamp_tmp, stamp_path) != 0) {
        unlink(stamp_tmp);
        set_err(err, err_sz, "could not finalize runtime version stamp");
        return -1;
    }
    return 1;
}
