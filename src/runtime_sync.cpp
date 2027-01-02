#include "runtime_sync.h"
#include "fs_util.h"

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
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

static bool ensure_tmp_dirs(const char *dst_root, char *err, size_t err_sz) {
    static const char *const DIRS[] = {"tmp", "tmp/jna", "tmp/lwjgl", "tmp/netty"};
    int count = (int)(sizeof(DIRS) / sizeof(DIRS[0]));
    for (int i = 0; i < count; i++) {
        char p[512];
        if (snprintf(p, sizeof(p), "%s/%s", dst_root, DIRS[i]) >= (int)sizeof(p)) {
            set_err(err, err_sz, "tmp directory path too long");
            return false;
        }
        if (mkdir(p, 0700) != 0) {
            if (errno != EEXIST) {
                set_err(err, err_sz, "could not create /data/tessel/tmp");
                return false;
            }
            // Tighten temp directories created by older launcher versions;
            // ownership is left untouched.
            (void)chmod(p, 0700);
        }
    }
    return true;
}

static bool ensure_jvm_extra(const char *dst_root, char *err, size_t err_sz) {
    char path[512];
    if (snprintf(path, sizeof(path), "%s/jvm_extra.txt", dst_root) >= (int)sizeof(path)) {
        set_err(err, err_sz, "jvm_extra path too long");
        return false;
    }
    static const char required_jdknet[] = "--patch-module=jdk.net=/data/tessel/jdkpatch";
    static const char required_java_base[] = "--patch-module=java.base=/data/tessel/jdkpatch/base";
    static const char jdknet_prefix[] = "--patch-module=jdk.net";
    static const char java_base_prefix[] = "--patch-module=java.base";
    bool have_jdknet = false;
    bool have_java_base = false;
    bool removed_bad = false;
    std::string out;
    FILE *f = fopen(path, "rb");
    if (f) {
        char line[1024];
        while (fgets(line, sizeof(line), f)) {
            size_t raw_len = strlen(line);
            std::string raw(line, raw_len);
            char *s = line;
            while (*s == ' ' || *s == '\t') s++;
            size_t n = strlen(s);
            while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' ||
                             s[n - 1] == '\r' || s[n - 1] == '\n'))
                s[--n] = '\0';
            if (strcmp(s, required_jdknet) == 0) {
                have_jdknet = true;
                out += raw;
            } else if (strcmp(s, required_java_base) == 0) {
                have_java_base = true;
                out += raw;
            } else if ((strncmp(s, jdknet_prefix, sizeof(jdknet_prefix) - 1) == 0 &&
                        (s[sizeof(jdknet_prefix) - 1] == '\0' ||
                         s[sizeof(jdknet_prefix) - 1] == '=')) ||
                       (strncmp(s, java_base_prefix, sizeof(java_base_prefix) - 1) == 0 &&
                        (s[sizeof(java_base_prefix) - 1] == '\0' ||
                         s[sizeof(java_base_prefix) - 1] == '='))) {
                // Drop malformed/stale patch-module lines; re-add required below.
                removed_bad = true;
            } else {
                out += raw;
            }
        }
        bool read_err = ferror(f) != 0;
        fclose(f);
        if (read_err) {
            set_err(err, err_sz, "could not read /data/tessel/jvm_extra.txt");
            return false;
        }
        if (have_jdknet && have_java_base && !removed_bad) return true;
    }
    if (!have_jdknet) {
        if (!out.empty() && out[out.size() - 1] != '\n') out.push_back('\n');
        out += required_jdknet;
        out.push_back('\n');
    }
    if (!have_java_base) {
        if (!out.empty() && out[out.size() - 1] != '\n') out.push_back('\n');
        out += required_java_base;
        out.push_back('\n');
    }
    char tmp[560];
    int tfd = tessel_open_atomic_temp(path, tmp, sizeof(tmp), 0644);
    if (tfd < 0) {
        set_err(err, err_sz, "could not write /data/tessel/jvm_extra.txt");
        return false;
    }
    FILE *wf = fdopen(tfd, "wb");
    if (!wf) {
        close(tfd);
        unlink(tmp);
        set_err(err, err_sz, "could not write /data/tessel/jvm_extra.txt");
        return false;
    }
    bool ok = out.empty() || fwrite(out.data(), 1, out.size(), wf) == out.size();
    if (fflush(wf) != 0) ok = false;
    if (fclose(wf) != 0) ok = false;
    if (!ok || rename(tmp, path) != 0) {
        unlink(tmp);
        set_err(err, err_sz, "could not write /data/tessel/jvm_extra.txt");
        return false;
    }
    return true;
}

static const char *const CRITICAL_FILES[] = {
    "jre/25/lib/server/libjvm.prx",
    "jre/25/lib/modules",
    "jdkpatch/jdk/net/BsdSocketOptions.class",
    "jdkpatch/base/sun/net/dns/ResolverConfigurationImpl.class",
    "jdkpatch/base/java/net/MulticastSocket.class",
    "jdkpatch/desktop/sun/font/PlatformFontInfo.class",
};

static bool copy_dns_token(const char *in, char *out, size_t out_sz) {
    if (!in || !out || out_sz == 0) return false;
    while (*in == ' ' || *in == '\t') in++;
    size_t n = strcspn(in, " \t\r\n");
    if (n == 0 || n >= out_sz || n > 63) return false;
    bool has_sep = false;
    for (size_t i = 0; i < n; i++) {
        char c = in[i];
        bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                  (c >= 'A' && c <= 'F') || c == '.' || c == ':';
        if (!ok) return false;
        if (c == '.' || c == ':') has_sep = true;
    }
    if (!has_sep) return false;
    memcpy(out, in, n);
    out[n] = '\0';
    if (strcmp(out, "0.0.0.0") == 0 || strcmp(out, "::") == 0) return false;
    return true;
}

bool runtime_sync_write_dns_config(const char *path, const char *primary,
                                   const char *secondary, char *err,
                                   size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!path || !path[0]) {
        set_err(err, err_sz, "DNS config path missing");
        return false;
    }
    char p[64] = "", s[64] = "";
    bool have_p = copy_dns_token(primary, p, sizeof(p));
    bool have_s = copy_dns_token(secondary, s, sizeof(s));
    if (have_s && have_p && strcmp(p, s) == 0) have_s = false;
    if (!have_p && !have_s) {
        if (unlink(path) != 0 && errno != ENOENT) {
            set_err(err, err_sz, "could not clear DNS config");
            return false;
        }
        return true;
    }
    std::string body;
    if (have_p) body += std::string("nameserver ") + p + "\n";
    if (have_s) body += std::string("nameserver ") + s + "\n";
    char tmp[600];
    int fd = tessel_open_atomic_temp(path, tmp, sizeof(tmp), 0644);
    if (fd < 0) {
        set_err(err, err_sz, "could not write DNS config");
        return false;
    }
    FILE *wf = fdopen(fd, "wb");
    if (!wf) {
        close(fd);
        unlink(tmp);
        set_err(err, err_sz, "could not write DNS config");
        return false;
    }
    bool ok = fwrite(body.data(), 1, body.size(), wf) == body.size();
    if (fflush(wf) != 0) ok = false;
    if (fclose(wf) != 0) ok = false;
    if (!ok || rename(tmp, path) != 0) {
        unlink(tmp);
        set_err(err, err_sz, "could not write DNS config");
        return false;
    }
    return true;
}

static bool critical_present(const char *dst_root) {
    int count = (int)(sizeof(CRITICAL_FILES) / sizeof(CRITICAL_FILES[0]));
    for (int i = 0; i < count; i++) {
        char p[512];
        if (snprintf(p, sizeof(p), "%s/%s", dst_root, CRITICAL_FILES[i]) >= (int)sizeof(p))
            return false;
        long long size = 0;
        if (!tessel_file_size(p, &size) || size <= 0) return false;
    }
    return true;
}

static bool runtime_file_needs_exec(const char *rel) {
    size_t n = strlen(rel);
    if (n >= 4 && strcmp(rel + n - 4, ".prx") == 0) return true;
    if (n >= 3 && strcmp(rel + n - 3, ".so") == 0) return true;
    if (strstr(rel, ".so.") != NULL) return true;
    if (strstr(rel, "/bin/") != NULL) return true;
    if (strstr(rel, "jspawnhelper") != NULL) return true;
    return false;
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
    if (!ensure_tmp_dirs(dst_root, err, err_sz)) return -1;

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

    int ncrit = (int)(sizeof(CRITICAL_FILES) / sizeof(CRITICAL_FILES[0]));
    bool seen_critical[sizeof(CRITICAL_FILES) / sizeof(CRITICAL_FILES[0])] = {false};
    uint8_t hdr[12];
    for (;;) {
        size_t hn = fread(hdr, 1, sizeof(hdr), bin);
        if (hn == 0) {
            if (ferror(bin)) {
                fclose(bin);
                set_err(err, err_sz, "runtime bundle read error");
                return -1;
            }
            break;
        }
        if (hn != sizeof(hdr)) {
            bool rd_err = ferror(bin) != 0;
            fclose(bin);
            set_err(err, err_sz, rd_err ? "runtime bundle read error"
                                        : "runtime bundle is truncated");
            return -1;
        }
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
        size_t rel_n = fread(rel, 1, path_len, bin);
        if (rel_n != path_len) {
            bool rd_err = ferror(bin) != 0;
            fclose(bin);
            set_err(err, err_sz, rd_err ? "runtime bundle read error"
                                        : "runtime bundle is truncated");
            return -1;
        }
        rel[path_len] = '\0';
        if (!safe_rel_path(rel)) {
            fclose(bin);
            set_err(err, err_sz, "runtime bundle has an unsafe path");
            return -1;
        }
        for (int i = 0; i < ncrit; i++)
            if (strcmp(rel, CRITICAL_FILES[i]) == 0) seen_critical[i] = true;
        char full[600], tmp[656];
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
        // Extract to a unique temp file and rename so a failed/truncated
        // extraction never truncates or removes the previous runtime file.
        int ofd = tessel_open_atomic_temp(
            full, tmp, sizeof(tmp), runtime_file_needs_exec(rel) ? 0755 : 0644);
        if (ofd < 0) {
            fclose(bin);
            set_err(err, err_sz, "could not write runtime file (storage full?)");
            return -1;
        }
        FILE *out = fdopen(ofd, "wb");
        if (!out) {
            close(ofd);
            fclose(bin);
            unlink(tmp);
            set_err(err, err_sz, "could not write runtime file (storage full?)");
            return -1;
        }
        bool ok = copy_exact(bin, out, size);
        bool src_err = ferror(bin) != 0;
        if (fflush(out) != 0) ok = false;
        if (fclose(out) != 0) ok = false;
        if (!ok) {
            fclose(bin);
            unlink(tmp);
            set_err(err, err_sz, src_err ? "runtime bundle read error"
                                         : "failed extracting runtime (storage full?)");
            return -1;
        }
        if (rename(tmp, full) != 0) {
            fclose(bin);
            unlink(tmp);
            set_err(err, err_sz, "failed extracting runtime (storage full?)");
            return -1;
        }
    }
    fclose(bin);
    for (int i = 0; i < ncrit; i++) {
        if (!seen_critical[i]) {
            set_err(err, err_sz, "runtime bundle missing required files");
            return -1;
        }
    }
    if (!critical_present(dst_root)) {
        set_err(err, err_sz, "runtime bundle missing required files");
        return -1;
    }
    if (!ensure_jvm_extra(dst_root, err, err_sz)) return -1;

    char stamp_tmp[560];
    int sfd = tessel_open_atomic_temp(stamp_path, stamp_tmp, sizeof(stamp_tmp), 0644);
    if (sfd < 0) {
        set_err(err, err_sz, "could not write runtime version stamp");
        return -1;
    }
    FILE *sf = fdopen(sfd, "wb");
    if (!sf) {
        close(sfd);
        unlink(stamp_tmp);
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
