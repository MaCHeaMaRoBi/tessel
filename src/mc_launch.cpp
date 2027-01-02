#include "mc_launch.h"
#include "fs_util.h"
#include "mc_version.h"
#include "profiles.h"
#include "cJSON.h"

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <new>
#include <vector>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef TESSEL_VERSION
#define TESSEL_VERSION "1.29"
#endif

static bool version_id_is_262(const char *version_id);

static void set_err(char *err, size_t sz, const char *msg) {
    if (!err || sz == 0) return;
    int n = snprintf(err, sz, "%s", msg ? msg : "");
    if (n < 0 || (size_t)n >= sz) {
        if (sz > 4) {
            memcpy(err + sz - 4, "...", 4);
        } else {
            err[sz - 1] = '\0';
        }
    }
}

static void set_err_errno(char *err, size_t sz, const char *what, int e) {
    char detail[256];
    int n = snprintf(detail, sizeof(detail), "%s: %s", what,
                     strerror(e ? e : EIO));
    if (n < 0 || (size_t)n >= sizeof(detail)) {
        if (sizeof(detail) > 4) memcpy(detail + sizeof(detail) - 4, "...", 4);
        else detail[0] = '\0';
    }
    set_err(err, sz, detail);
}

static bool text_ok(const char *s) {
    if (!s) return false;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p < 0x20 || *p == 0x7f) return false;
    }
    return true;
}

static bool json_req(const cJSON *root, const char *key, char *out, size_t sz) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(root, key);
    if (!cJSON_IsString(v) || !v->valuestring || v->valuestring[0] == '\0') return false;
    size_t n = strlen(v->valuestring);
    if (n >= sz || !text_ok(v->valuestring)) return false;
    memcpy(out, v->valuestring, n + 1);
    return true;
}

static bool json_opt(const cJSON *root, const char *key, char *out, size_t sz) {
    out[0] = '\0';
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(root, key);
    if (!v || cJSON_IsNull(v)) return true;
    if (!cJSON_IsString(v) || !v->valuestring) return false;
    size_t n = strlen(v->valuestring);
    if (n >= sz || !text_ok(v->valuestring)) return false;
    memcpy(out, v->valuestring, n + 1);
    return true;
}

bool mc_account_parse(const char *json, McAccount *out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    if (!json) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return false;
    }
    bool ok = json_req(root, "name", out->name, sizeof(out->name)) &&
              json_req(root, "id", out->id, sizeof(out->id)) &&
              json_req(root, "mc_access_token", out->access_token, sizeof(out->access_token)) &&
              json_opt(root, "xuid", out->xuid, sizeof(out->xuid)) &&
              json_opt(root, "clientId", out->client_id, sizeof(out->client_id));
    cJSON_Delete(root);
    if (!ok) {
        mc_account_clear(out);
        return false;
    }
    return true;
}

bool mc_account_load(const char *path, McAccount *out, char *err, size_t err_sz) {
    if (!out) {
        set_err(err, err_sz, "account output missing");
        return false;
    }
    memset(out, 0, sizeof(*out));
    if (!path || !path[0]) {
        set_err(err, err_sz, "account.json path missing");
        return false;
    }
    FILE *f = fopen(path, "rb");
    if (!f) {
        set_err(err, err_sz, "no saved account; sign in first");
        return false;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        set_err(err, err_sz, "account.json unreadable");
        return false;
    }
    long sz = ftell(f);
    if (sz <= 0 || sz > 1024 * 1024) {
        fclose(f);
        set_err(err, err_sz, "account.json unreadable");
        return false;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        set_err(err, err_sz, "account.json unreadable");
        return false;
    }
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        set_err(err, err_sz, "out of memory reading account.json");
        return false;
    }
    size_t n = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[n] = '\0';
    bool ok = (n == (size_t)sz) && mc_account_parse(buf, out);
    memset(buf, 0, (size_t)sz + 1);
    free(buf);
    if (!ok) {
        set_err(err, err_sz, "account.json invalid; sign in again");
        return false;
    }
    return true;
}

void mc_account_clear(McAccount *a) {
    if (a) memset(a, 0, sizeof(*a));
}

static bool preflight_contains(const char *s, const char *needle) {
    return s && needle && strstr(s, needle) != NULL;
}

McPreflightAction mc_preflight_action_for_error(const char *error) {
    if (!error || !error[0]) return MC_PREFLIGHT_NONE;
    if (preflight_contains(error, "no saved account") ||
        preflight_contains(error, "account.json unreadable") ||
        preflight_contains(error, "account.json invalid") ||
        preflight_contains(error, "account.json path missing"))
        return MC_PREFLIGHT_ACCOUNT;
    if (preflight_contains(error, "offline profile not loaded"))
        return MC_PREFLIGHT_OFFLINE_ACCOUNT;
    if (preflight_contains(error, "no launch profile selected") ||
        preflight_contains(error, "profile game folder") ||
        preflight_contains(error, "could not create profile"))
        return MC_PREFLIGHT_PROFILE;
    if (preflight_contains(error, "Fabric "))
        return MC_PREFLIGHT_FABRIC;
    if (preflight_contains(error, "libraries directory missing") ||
        preflight_contains(error, "client.jar missing") ||
        preflight_contains(error, "missing library:") ||
        preflight_contains(error, "no library jars") ||
        preflight_contains(error, "version JSON") ||
        preflight_contains(error, "version asset index") ||
        preflight_contains(error, "asset index missing") ||
        preflight_contains(error, "asset index invalid") ||
        preflight_contains(error, "assets directory missing") ||
        preflight_contains(error, "version launch metadata") ||
        preflight_contains(error, "native files are missing") ||
        preflight_contains(error, "could not prepare legacy resources"))
        return MC_PREFLIGHT_INSTALL;
    return MC_PREFLIGHT_NONE;
}

const char *mc_preflight_status_message(McPreflightAction action) {
    switch (action) {
    case MC_PREFLIGHT_ACCOUNT:
        return "Saved account unavailable - choose Play offline.";
    case MC_PREFLIGHT_OFFLINE_ACCOUNT:
        return "Offline account unavailable - open Accounts and rename it, then try Play.";
    case MC_PREFLIGHT_PROFILE:
        return "No valid launch profile - select one in Profiles.";
    case MC_PREFLIGHT_FABRIC:
        return "Fabric install incomplete - reinstall Fabric in Settings.";
    case MC_PREFLIGHT_INSTALL:
        return "Game files incomplete - reinstall this version, then try Play.";
    default:
        return "";
    }
}

static bool ends_with(const char *s, const char *suffix) {
    size_t n = strlen(s), m = strlen(suffix);
    return n >= m && strcmp(s + n - m, suffix) == 0;
}

static bool is_native_jar(const char *base) {
    return ends_with(base, ".jar") && strstr(base, "-natives-") != NULL;
}

static void scan_jars(const std::string &dir, int depth, std::vector<std::string> &jars) {
    if (depth > 16) return;
    DIR *d = opendir(dir.c_str());
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        std::string full = dir + "/" + e->d_name;
        unsigned char type = e->d_type;
        if (type == DT_UNKNOWN) {
            unsigned short mode = 0;
            if (!tessel_lstat_mode(full.c_str(), &mode)) continue;
            if (S_ISDIR((mode_t)mode)) type = DT_DIR;
            else if (S_ISREG((mode_t)mode)) type = DT_REG;
        }
        if (type == DT_DIR) {
            scan_jars(full, depth + 1, jars);
        } else if (type == DT_REG) {
            if (ends_with(e->d_name, ".jar") && !is_native_jar(e->d_name)) {
                jars.push_back(full);
            }
        }
    }
    closedir(d);
}

bool mc_classpath_build(const char *libs_dir, const char *client_jar,
                        std::string *out, char *err, size_t err_sz) {
    if (!out) {
        set_err(err, err_sz, "classpath output missing");
        return false;
    }
    out->clear();
    if (!libs_dir || !client_jar) {
        set_err(err, err_sz, "classpath inputs missing");
        return false;
    }
    DIR *root = opendir(libs_dir);
    if (!root) {
        set_err(err, err_sz, "libraries directory missing");
        return false;
    }
    closedir(root);

    if (!tessel_is_regular(client_jar)) {
        set_err(err, err_sz, "client.jar missing for this version");
        return false;
    }

    std::vector<std::string> jars;
    scan_jars(libs_dir, 0, jars);
    if (jars.empty()) {
        set_err(err, err_sz, "no library jars installed");
        return false;
    }
    std::sort(jars.begin(), jars.end());
    // Put the game client jar first: Main and most Minecraft classes live
    // there, so avoiding a scan/open of every library jar before finding Main
    // cuts vanilla class lookup time noticeably on the PS4's storage/JVM.
    out->append(client_jar);
    for (size_t i = 0; i < jars.size(); i++) {
        out->push_back(':');
        out->append(jars[i]);
    }
    return true;
}

static bool read_small_text(const char *path, std::string *out) {
    out->clear();
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return false; }
    long sz = ftell(f);
    if (sz <= 0 || sz > 4 * 1024 * 1024) { fclose(f); return false; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return false; }
    out->resize((size_t)sz);
    size_t n = fread(&(*out)[0], 1, (size_t)sz, f);
    fclose(f);
    if (n != (size_t)sz) { out->clear(); return false; }
    return true;
}

bool mc_classpath_build_version(const char *libs_dir, const char *version_json_path,
                                const char *client_jar, std::string *out,
                                char *err, size_t err_sz) {
    if (!out) {
        set_err(err, err_sz, "classpath output missing");
        return false;
    }
    out->clear();
    if (!libs_dir || !version_json_path || !client_jar) {
        set_err(err, err_sz, "classpath inputs missing");
        return false;
    }
    DIR *root = opendir(libs_dir);
    if (!root) {
        set_err(err, err_sz, "libraries directory missing");
        return false;
    }
    closedir(root);

    std::string json;
    if (!read_small_text(version_json_path, &json)) {
        set_err(err, err_sz, "version JSON missing");
        return false;
    }

    if (!tessel_is_regular(client_jar)) {
        set_err(err, err_sz, "client.jar missing for this version");
        return false;
    }

    const int max_libs = 512;
    std::vector<McLibrary> libs((size_t)max_libs);
    int nlibs = 0;
    McAssetIndex ai;
    McLogConfig log;
    bool has_log = false;
    if (!version_plan_parse(json.c_str(), libs.data(), max_libs, &nlibs,
                            &ai, &log, &has_log)) {
        set_err(err, err_sz, "version JSON invalid");
        return false;
    }
    if (nlibs <= 0) {
        set_err(err, err_sz, "no library jars listed");
        return false;
    }

    std::vector<std::string> seen;
    seen.reserve((size_t)nlibs);
    for (int i = 0; i < nlibs; i++) {
        // LWJGL 3.3+ version JSONs list per-platform native jars as separate
        // libraries. Never put those jars on the classpath: LWJGL's
        // Library.loadSystem prefers an embedded native resource and would
        // extract the Linux ELF from the jar instead of loading our PS4 PRX
        // from org.lwjgl.librarypath (failing with sceKernelLoadStartModule).
        const char *base = strrchr(libs[i].path, '/');
        base = base ? base + 1 : libs[i].path;
        if (is_native_jar(base)) continue;
        std::string full = std::string(libs_dir) + "/" + libs[i].path;
        bool dup = false;
        for (size_t j = 0; j < seen.size(); j++) {
            if (seen[j] == full) { dup = true; break; }
        }
        if (dup) continue;
        if (!tessel_is_regular(full.c_str())) {
            char msg[192];
            snprintf(msg, sizeof(msg), "missing library: %.140s", libs[i].path);
            set_err(err, err_sz, msg);
            return false;
        }
        seen.push_back(full);
    }
    if (seen.empty()) {
        set_err(err, err_sz, "no library jars installed");
        return false;
    }
    // Put the game client jar first so Main/Minecraft class lookup does not
    // open and scan every library jar first (especially noticeable on PS4).
    out->append(client_jar);
    for (size_t i = 0; i < seen.size(); i++) {
        out->push_back(':');
        out->append(seen[i]);
    }
    return true;
}

static void add_pair(std::vector<std::string> &args, const char *key, const char *val) {
    args.push_back(key);
    args.push_back(val ? val : "");
}

// ---------- LWJGL 2 sealed-jar unsealing (derived copy) ----------

static uint16_t zip_rd16(const unsigned char *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t zip_rd32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void zip_wr16(unsigned char *p, uint16_t v) {
    p[0] = (unsigned char)(v & 0xffu);
    p[1] = (unsigned char)((v >> 8) & 0xffu);
}

static void zip_wr32(unsigned char *p, uint32_t v) {
    p[0] = (unsigned char)(v & 0xffu);
    p[1] = (unsigned char)((v >> 8) & 0xffu);
    p[2] = (unsigned char)((v >> 16) & 0xffu);
    p[3] = (unsigned char)((v >> 24) & 0xffu);
}

static uint32_t zip_crc32(const unsigned char *p, size_t n) {
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < n; i++) {
        crc ^= p[i];
        for (int k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

static bool ascii_ieq(const std::string &a, const char *b) {
    size_t n = strlen(b);
    if (a.size() != n) return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char ca = (unsigned char)a[i], cb = (unsigned char)b[i];
        if (ca >= 'A' && ca <= 'Z') ca = (unsigned char)(ca + 32);
        if (cb >= 'A' && cb <= 'Z') cb = (unsigned char)(cb + 32);
        if (ca != cb) return false;
    }
    return true;
}

struct ZipEntryInfo {
    size_t ce_off;
    uint16_t flags;
    uint16_t method;
    uint16_t nlen;
    uint16_t elen;
    uint16_t clen;
    uint32_t crc;
    uint32_t csize;
    uint32_t usize;
    uint32_t loff;
    std::string name;
};

static bool read_whole_file(const char *path, std::vector<unsigned char> *out,
                            char *err, size_t err_sz) {
    long long sz = 0;
    if (!tessel_file_size(path, &sz) || sz < 0 || sz > 64 * 1024 * 1024) {
        set_err(err, err_sz, "LWJGL 2 jar unreadable");
        return false;
    }
    FILE *f = fopen(path, "rb");
    if (!f) {
        set_err(err, err_sz, "LWJGL 2 jar unreadable");
        return false;
    }
    out->resize((size_t)sz);
    size_t got = sz ? fread(&(*out)[0], 1, (size_t)sz, f) : 0;
    bool ok = !ferror(f) && got == (size_t)sz;
    fclose(f);
    if (!ok) {
        set_err(err, err_sz, "LWJGL 2 jar unreadable");
        return false;
    }
    return true;
}

static bool parse_zip_entries(const std::vector<unsigned char> &buf,
                              std::vector<ZipEntryInfo> *entries,
                              char *err, size_t err_sz) {
    set_err(err, err_sz, "LWJGL 2 jar layout invalid");
    if (buf.size() < 22) return false;
    size_t max_back = buf.size() < 65557 ? buf.size() : 65557;
    size_t eocd = (size_t)-1;
    for (size_t back = 22; back <= max_back; back++) {
        size_t pos = buf.size() - back;
        if (zip_rd32(&buf[pos]) == 0x06054b50u) {
            uint16_t clen = zip_rd16(&buf[pos + 20]);
            if (pos + 22u + clen == buf.size()) { eocd = pos; break; }
        }
    }
    if (eocd == (size_t)-1) return false;
    uint16_t disk = zip_rd16(&buf[eocd + 4]);
    uint16_t cd_disk = zip_rd16(&buf[eocd + 6]);
    uint16_t n_disk = zip_rd16(&buf[eocd + 8]);
    uint16_t n_total = zip_rd16(&buf[eocd + 10]);
    uint32_t cd_size = zip_rd32(&buf[eocd + 12]);
    uint32_t cd_off = zip_rd32(&buf[eocd + 16]);
    if (disk != 0 || cd_disk != 0 || n_disk != n_total) return false;
    if (cd_off == 0xffffffffu || cd_size == 0xffffffffu) return false;
    if ((size_t)cd_off + (size_t)cd_size > eocd) return false;
    entries->clear();
    entries->reserve(n_total);
    size_t p = cd_off;
    for (uint16_t i = 0; i < n_total; i++) {
        if (p + 46 > buf.size() || zip_rd32(&buf[p]) != 0x02014b50u)
            return false;
        ZipEntryInfo e;
        e.ce_off = p;
        e.flags = zip_rd16(&buf[p + 8]);
        e.method = zip_rd16(&buf[p + 10]);
        e.crc = zip_rd32(&buf[p + 16]);
        e.csize = zip_rd32(&buf[p + 20]);
        e.usize = zip_rd32(&buf[p + 24]);
        e.nlen = zip_rd16(&buf[p + 28]);
        e.elen = zip_rd16(&buf[p + 30]);
        e.clen = zip_rd16(&buf[p + 32]);
        e.loff = zip_rd32(&buf[p + 42]);
        size_t rec = 46u + e.nlen + e.elen + e.clen;
        if (p + rec > buf.size()) return false;
        e.name.assign((const char *)&buf[p + 46], e.nlen);
        if (e.flags & 0x0001u) return false; // encrypted
        if (e.csize == 0xffffffffu || e.usize == 0xffffffffu ||
            e.loff == 0xffffffffu)
            return false;
        entries->push_back(e);
        p += rec;
    }
    return p == (size_t)cd_off + (size_t)cd_size;
}

static bool write_derived_jar(const std::vector<unsigned char> &in,
                              const std::vector<ZipEntryInfo> &entries,
                              size_t manifest_idx, const char *dst,
                              char *err, size_t err_sz) {
    static const unsigned char kManifest[] =
        "Manifest-Version: 1.0\r\n\r\n";
    const size_t kManifestLen = sizeof(kManifest) - 1;
    const uint32_t kManifestCrc =
        zip_crc32(kManifest, kManifestLen);
    const uint16_t manifest_nlen = (uint16_t)entries[manifest_idx].nlen;
    std::vector<unsigned char> out;
    out.reserve(in.size() + 128);
    std::vector<uint32_t> offsets(entries.size(), 0);
    for (size_t i = 0; i < entries.size(); i++) {
        const ZipEntryInfo &e = entries[i];
        if (e.flags & 0x0008u) {
            set_err(err, err_sz, "LWJGL 2 jar uses data descriptors");
            return false;
        }
        if ((size_t)e.loff + 30u > in.size() ||
            zip_rd32(&in[e.loff]) != 0x04034b50u) {
            set_err(err, err_sz, "LWJGL 2 jar layout invalid");
            return false;
        }
        uint16_t ln = zip_rd16(&in[e.loff + 26]);
        uint16_t le = zip_rd16(&in[e.loff + 28]);
        size_t span = 30u + ln + le + e.csize;
        if ((size_t)e.loff + span > in.size()) {
            set_err(err, err_sz, "LWJGL 2 jar layout invalid");
            return false;
        }
        offsets[i] = (uint32_t)out.size();
        if (i == manifest_idx) {
            unsigned char lh[30];
            memset(lh, 0, sizeof(lh));
            zip_wr32(lh, 0x04034b50u);
            zip_wr16(lh + 4, zip_rd16(&in[e.loff + 4]));
            zip_wr16(lh + 6, 0);
            zip_wr16(lh + 8, 0); // stored
            memcpy(lh + 10, &in[e.loff + 10], 4); // time + date
            zip_wr32(lh + 14, kManifestCrc);
            zip_wr32(lh + 18, (uint32_t)kManifestLen);
            zip_wr32(lh + 22, (uint32_t)kManifestLen);
            zip_wr16(lh + 26, manifest_nlen);
            zip_wr16(lh + 28, 0);
            out.insert(out.end(), lh, lh + 30);
            out.insert(out.end(), (const unsigned char *)e.name.data(),
                       (const unsigned char *)e.name.data() + e.nlen);
            out.insert(out.end(), kManifest, kManifest + kManifestLen);
        } else {
            out.insert(out.end(), in.begin() + e.loff,
                       in.begin() + e.loff + span);
        }
    }
    if (entries.size() > 65535 || out.size() > 0xffffffffu - 65536u) {
        set_err(err, err_sz, "LWJGL 2 jar too large");
        return false;
    }
    uint32_t cd_off = (uint32_t)out.size();
    for (size_t i = 0; i < entries.size(); i++) {
        const ZipEntryInfo &e = entries[i];
        const unsigned char *src = &in[e.ce_off];
        size_t rec = 46u + e.nlen + e.elen + e.clen;
        if (i == manifest_idx) {
            unsigned char ch[46];
            memcpy(ch, src, 46);
            zip_wr16(ch + 8, 0);
            zip_wr16(ch + 10, 0); // stored
            zip_wr32(ch + 16, kManifestCrc);
            zip_wr32(ch + 20, (uint32_t)kManifestLen);
            zip_wr32(ch + 24, (uint32_t)kManifestLen);
            zip_wr16(ch + 30, 0);
            zip_wr16(ch + 32, 0);
            zip_wr32(ch + 42, offsets[i]);
            out.insert(out.end(), ch, ch + 46);
            out.insert(out.end(), (const unsigned char *)e.name.data(),
                       (const unsigned char *)e.name.data() + e.nlen);
        } else {
            unsigned char hdr[46];
            memcpy(hdr, src, 46);
            zip_wr32(hdr + 42, offsets[i]);
            out.insert(out.end(), hdr, hdr + 46);
            out.insert(out.end(), src + 46, src + rec);
        }
    }
    uint32_t cd_size = (uint32_t)out.size() - cd_off;
    unsigned char eo[22];
    memset(eo, 0, sizeof(eo));
    zip_wr32(eo, 0x06054b50u);
    zip_wr16(eo + 8, (uint16_t)entries.size());
    zip_wr16(eo + 10, (uint16_t)entries.size());
    zip_wr32(eo + 12, cd_size);
    zip_wr32(eo + 16, cd_off);
    out.insert(out.end(), eo, eo + 22);

    char tmp[600];
    int fd = tessel_open_atomic_temp(dst, tmp, sizeof(tmp), 0644);
    if (fd < 0) {
        set_err(err, err_sz, "LWJGL 2 classpath cache cannot write");
        return false;
    }
    size_t off = 0;
    bool ok = true;
    while (off < out.size()) {
        ssize_t n = write(fd, &out[off], out.size() - off);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            ok = false;
            break;
        }
        off += (size_t)n;
    }
    if (close(fd) != 0) ok = false;
    if (!ok) {
        unlink(tmp);
        set_err(err, err_sz, "LWJGL 2 classpath cache write failed");
        return false;
    }
    if (rename(tmp, dst) != 0) {
        unlink(tmp);
        set_err(err, err_sz, "LWJGL 2 classpath cache rename failed");
        return false;
    }
    return true;
}

static bool unseal_one_jar(const char *src, const char *tmp_dir,
                           std::string *out_path, bool *rewrote,
                           char *err, size_t err_sz) {
    *rewrote = false;
    std::vector<unsigned char> buf;
    if (!read_whole_file(src, &buf, err, err_sz)) return false;
    std::vector<ZipEntryInfo> entries;
    if (!parse_zip_entries(buf, &entries, err, err_sz)) return false;
    bool has_sys = false, has_manifest = false;
    size_t manifest_idx = 0;
    for (size_t i = 0; i < entries.size(); i++) {
        if (entries[i].name == "org/lwjgl/Sys.class") has_sys = true;
        if (ascii_ieq(entries[i].name, "META-INF/MANIFEST.MF")) {
            has_manifest = true;
            manifest_idx = i;
        }
    }
    if (!has_sys || !has_manifest) return true;

    char cache_dir[512];
    int n = snprintf(cache_dir, sizeof(cache_dir), "%s/lwjgl2-unsealed", tmp_dir);
    if (n <= 0 || (size_t)n >= sizeof(cache_dir)) {
        set_err(err, err_sz, "LWJGL 2 cache path too long");
        return false;
    }
    if (mkdir(cache_dir, 0755) != 0 && errno != EEXIST) {
        set_err(err, err_sz, "LWJGL 2 cache directory failed");
        return false;
    }
    uint64_t h = 1469598103934665603ULL;
    for (const unsigned char *p = (const unsigned char *)src; *p; p++) {
        h ^= (uint64_t)*p;
        h *= 1099511628211ULL;
    }
    const char *base = strrchr(src, '/');
    base = base ? base + 1 : src;
    char name[160];
    snprintf(name, sizeof(name), "%016llx-%s", (unsigned long long)h, base);
    char dst[768];
    n = snprintf(dst, sizeof(dst), "%s/%s", cache_dir, name);
    if (n <= 0 || (size_t)n >= sizeof(dst)) {
        set_err(err, err_sz, "LWJGL 2 cache path too long");
        return false;
    }
    if (!write_derived_jar(buf, entries, manifest_idx, dst, err, err_sz))
        return false;
    *out_path = dst;
    *rewrote = true;
    return true;
}

bool mc_lwjgl2_unseal_classpath(const char *classpath, const char *tmp_dir,
                                std::string *out, char *err,
                                size_t err_sz) {
    if (out) out->clear();
    if (!classpath || !tmp_dir || !out) {
        set_err(err, err_sz, "LWJGL 2 classpath inputs missing");
        return false;
    }
    if (err && err_sz) err[0] = '\0';
    std::string result;
    const char *p = classpath;
    while (true) {
        const char *colon = strchr(p, ':');
        size_t len = colon ? (size_t)(colon - p) : strlen(p);
        std::string item(p, len);
        size_t slash = item.rfind('/');
        const char *base = item.c_str() + (slash == std::string::npos ? 0 : slash + 1);
        if (len >= 4 && item.compare(len - 4, 4, ".jar") == 0 &&
            strncmp(base, "lwjgl-", 6) == 0) {
            std::string derived;
            bool rewrote = false;
            if (!unseal_one_jar(item.c_str(), tmp_dir, &derived, &rewrote,
                                err, err_sz))
                return false;
            if (rewrote) item = derived;
        }
        if (!result.empty()) result.push_back(':');
        result.append(item);
        if (!colon) break;
        p = colon + 1;
    }
    *out = result;
    return true;
}

bool mc_launch_parse_jvm_args(const char *args, std::vector<std::string> *out,
                              char *err, size_t err_sz) {
    return tessel_jvm_args_parse(args, out, err, err_sz);
}

void mc_launch_spec(const McAccount *acct, const char *version_id,
                    const char *asset_index, const char *classpath,
                    const char *game_dir, const char *assets_dir,
                    const char *natives_dir, const char *tmp_dir,
                    McLaunchSpec *out, bool offline_mode,
                    int ram_mb, const char *profile_jvm_args,
                    int graphics_backend, int online_skins) {
    if (!acct || !out) return;
    out->main_class = "net.minecraft.client.main.Main";
    out->jvm_opts.clear();
    out->game_args.clear();

    std::vector<std::string> &o = out->jvm_opts;
    o.push_back("-Dos.name=FreeBSD");
    // The Orbis direct-memory pool (~4.6 GiB) backs the Java heap, compressed
    // class space, thread stacks, native allocations and Mesa's GPU arena and
    // GARLIC buffers alike. The Orbis JDK's heap and class-space reservations
    // fall back to full physical direct-memory mappings when plain PROT_NONE
    // reservations are refused, so keep them modest: 768M default heap + 64m
    // class space plus the 384m code cache leaves flexible budget for
    // metaspace and direct headroom for the game (512m code cache failed to
    // create the VM on Orbis). The 1024M default tried in
    // 1.14 exhausted direct memory on fresh consoles (VK out-of-memory at
    // descriptor-pool creation), so 768M is the hardware-validated default.
    int heap_mb = (ram_mb >= PROFILE_RAM_MIN && ram_mb <= PROFILE_RAM_MAX)
                   ? ram_mb : PROFILE_RAM_DEFAULT;
    o.push_back(std::string("-Xmx") + std::to_string(heap_mb) + "M");
    o.push_back("-XX:CompressedClassSpaceSize=64m");
    o.push_back("-XX:ReservedCodeCacheSize=384m");
    // Delay C2 tier-4 compiles during startup to reduce JIT contention on the
    // PS4's 6 slow cores; C2 still compiles hot methods for in-game speed.
    o.push_back("-XX:Tier4InvocationThreshold=10000");
    o.push_back("-XX:Tier4BackEdgeThreshold=80000");
    o.push_back("-XX:Tier4CompileThreshold=30000");
    o.push_back("-XX:Tier4MinInvocationThreshold=1200");
    // Raise the metadata threshold above the steady-state live metaspace
    // (~150 MiB) so loading doesn't trigger repeated 100-400 ms full GCs.
    o.push_back("-XX:MetaspaceSize=192m");
    // Minecraft creates availableProcessors-1 = 5 background workers; leave
    // more of the 6 PS4 cores for the render and integrated-server threads.
    o.push_back("-Dmax.bg.threads=3");
    // Per-profile extra options go here, before launcher-required classpath and
    // native library path options so they cannot break launch plumbing.
    if (profile_jvm_args && profile_jvm_args[0]) {
        std::vector<std::string> extra;
        if (mc_launch_parse_jvm_args(profile_jvm_args, &extra, NULL, 0))
            for (size_t i = 0; i < extra.size(); i++) o.push_back(extra[i]);
    }
    o.push_back(std::string("-Djava.class.path=") + (classpath ? classpath : ""));
    o.push_back(std::string("-Djava.library.path=") + (natives_dir ? natives_dir : ""));
    o.push_back(std::string("-Djna.boot.library.path=") + (natives_dir ? natives_dir : ""));
    o.push_back(std::string("-Djna.library.path=") + (natives_dir ? natives_dir : ""));
    o.push_back(std::string("-Dorg.lwjgl.librarypath=") + (natives_dir ? natives_dir : ""));
    o.push_back("-Dorg.lwjgl.system.allocator=system");
    o.push_back(std::string("-Djna.tmpdir=") + (tmp_dir ? tmp_dir : "") + "/jna");
    o.push_back(std::string("-Dorg.lwjgl.system.SharedLibraryExtractPath=") +
                (tmp_dir ? tmp_dir : "") + "/lwjgl");
    o.push_back(std::string("-Dio.netty.native.workdir=") + (tmp_dir ? tmp_dir : "") + "/netty");
    o.push_back("-XX:StackShadowPages=32");
    // Keep GC diagnostics small; the verbose os/mapping log periodically dumps
    // 1000+ mappings synchronously and causes a frame hitch on PS4.
    o.push_back("-Xlog:gc*:file=/data/tessel/gc.log::filecount=2,filesize=4m");
    o.push_back("--sun-misc-unsafe-memory-access=allow");
    o.push_back("--enable-native-access=ALL-UNNAMED");
    o.push_back("--add-exports=java.base/jdk.internal.misc=ALL-UNNAMED");
    o.push_back("-Dminecraft.launcher.brand=tessel");
    o.push_back(std::string("-Dminecraft.launcher.version=") + TESSEL_VERSION);

    std::vector<std::string> &g = out->game_args;
    add_pair(g, "--username", acct->name);
    add_pair(g, "--version", version_id ? version_id : "");
    add_pair(g, "--gameDir", game_dir ? game_dir : "");
    add_pair(g, "--assetsDir", assets_dir ? assets_dir : "");
    add_pair(g, "--assetIndex", asset_index ? asset_index : "");
    add_pair(g, "--uuid", acct->id);
    // Main requires --accessToken even offline; "0" is the conventional dummy.
    add_pair(g, "--accessToken",
             acct->access_token[0] ? acct->access_token : "0");
    add_pair(g, "--versionType", offline_mode ? "offline" : "release");
    // Offline mode must not touch the services API: without this, Minecraft
    // blocks the render thread on the discovery-service fetch and black-screens.
    // The opt-in online-skins path (caller already checked Mojang reachability)
    // omits it only on versions whose offline Services key loading was checked.
    bool omit_offline_developer_mode =
        offline_mode && online_skins == 1 &&
        mc_version_id_supports_online_skins(version_id);
    if (offline_mode && !omit_offline_developer_mode)
        g.push_back("--offlineDeveloperMode");
    if (acct->client_id[0]) add_pair(g, "--clientId", acct->client_id);
    if (acct->xuid[0]) add_pair(g, "--xuid", acct->xuid);
    add_pair(g, "--width", "1920");
    add_pair(g, "--height", "1080");
    // 26.2 and the 26.3 family reset launcher-written preferredGraphicsBackend
    // to "default" (OpenGL first) when options.txt has no version or after an
    // unclean startup. Their --graphicsBackend launch argument overrides the
    // in-game setting and keeps them on Vulkan; 26.1/26.4.x are unchanged.
    if (mc_version_id_requires_vulkan_launch_arg(version_id))
        add_pair(g, "--graphicsBackend", "vulkan");
    else if (graphics_backend == PROFILE_GRAPHICS_OPENGL &&
             mc_version_id_opengl_backend_viable(version_id))
        add_pair(g, "--graphicsBackend", "opengl");
}

bool mc_launch_apply_resolution(McLaunchSpec *out, int width, int height) {
    if (!out || width <= 0 || height <= 0) return false;
    const std::string warg = std::to_string(width);
    const std::string harg = std::to_string(height);
    std::vector<std::string> args;
    args.reserve(out->game_args.size() + 4);
    bool have_width = false, have_height = false;
    for (size_t i = 0; i < out->game_args.size();) {
        const std::string &a = out->game_args[i];
        if (a == "--width" && i + 1 < out->game_args.size()) {
            args.push_back("--width");
            args.push_back(warg);
            have_width = true;
            i += 2;
        } else if (a.compare(0, 8, "--width=") == 0) {
            args.push_back(std::string("--width=") + warg);
            have_width = true;
            i++;
        } else if (a == "--height" && i + 1 < out->game_args.size()) {
            args.push_back("--height");
            args.push_back(harg);
            have_height = true;
            i += 2;
        } else if (a.compare(0, 9, "--height=") == 0) {
            args.push_back(std::string("--height=") + harg);
            have_height = true;
            i++;
        } else {
            args.push_back(a);
            i++;
        }
    }
    if (!have_width) {
        args.push_back("--width");
        args.push_back(warg);
    }
    if (!have_height) {
        args.push_back("--height");
        args.push_back(harg);
    }
    out->game_args.swap(args);
    return true;
}

bool mc_launch_assets_dir(const char *assets_root, const char *asset_index_id,
                          bool virtual_assets, char *out, size_t out_sz) {
    if (out && out_sz) out[0] = '\0';
    if (!out || out_sz == 0 || !assets_root || !assets_root[0]) return false;
    int n;
    if (virtual_assets) {
        if (!asset_index_id || !mc_id_valid(asset_index_id, 64)) return false;
        n = snprintf(out, out_sz, "%s/virtual/%s", assets_root, asset_index_id);
    } else {
        n = snprintf(out, out_sz, "%s", assets_root);
    }
    if (n <= 0 || (size_t)n >= out_sz) {
        out[0] = '\0';
        return false;
    }
    return true;
}

static bool legacy_placeholder_value(const char *name, const McAccount *acct,
                                     const char *version_id,
                                     const char *asset_index,
                                     const char *game_dir,
                                     const char *assets_dir,
                                     bool offline_mode,
                                     const std::string &session,
                                     const std::string &access_token,
                                     std::string *value) {
    if (strcmp(name, "auth_player_name") == 0) {
        *value = acct->name;
    } else if (strcmp(name, "version_name") == 0) {
        *value = version_id ? version_id : "";
    } else if (strcmp(name, "game_directory") == 0) {
        *value = game_dir ? game_dir : "";
    } else if (strcmp(name, "assets_root") == 0 ||
               strcmp(name, "game_assets") == 0) {
        *value = assets_dir ? assets_dir : "";
    } else if (strcmp(name, "assets_index_name") == 0) {
        *value = asset_index ? asset_index : "";
    } else if (strcmp(name, "auth_uuid") == 0) {
        *value = acct->id;
    } else if (strcmp(name, "auth_access_token") == 0) {
        *value = access_token;
    } else if (strcmp(name, "auth_session") == 0) {
        *value = session;
    } else if (strcmp(name, "user_properties") == 0) {
        *value = "{}";
    } else if (strcmp(name, "user_type") == 0) {
        *value = "legacy";
    } else if (strcmp(name, "version_type") == 0) {
        *value = offline_mode ? "offline" : "release";
    } else {
        return false;
    }
    return true;
}

static bool expand_legacy_token(const char *tok, const McAccount *acct,
                                const char *version_id,
                                const char *asset_index,
                                const char *game_dir, const char *assets_dir,
                                bool offline_mode, const std::string &session,
                                const std::string &access_token,
                                std::string *out, char *err, size_t err_sz) {
    out->clear();
    for (const char *p = tok; *p;) {
        if (p[0] == '$' && p[1] == '{') {
            const char *q = p + 2;
            const char *end = strchr(q, '}');
            if (!end) {
                set_err(err, err_sz, "unterminated launch argument placeholder");
                return false;
            }
            size_t n = (size_t)(end - q);
            if (n == 0 || n >= 64) {
                set_err(err, err_sz, "invalid launch argument placeholder");
                return false;
            }
            char name[64];
            memcpy(name, q, n);
            name[n] = '\0';
            std::string value;
            if (!legacy_placeholder_value(name, acct, version_id, asset_index,
                                          game_dir, assets_dir, offline_mode,
                                          session, access_token, &value)) {
                set_err(err, err_sz, "unsupported launch argument placeholder");
                return false;
            }
            out->append(value);
            p = end + 1;
        } else {
            out->push_back(*p++);
        }
        if (out->size() > 16384) {
            set_err(err, err_sz, "launch argument too long");
            return false;
        }
    }
    return true;
}

bool mc_launch_spec_lwjgl2(const McAccount *acct, const char *version_id,
                           const char *asset_index, const char *classpath,
                           const char *game_dir, const char *assets_dir,
                           const char *natives_dir, const char *tmp_dir,
                           const McLaunchMetadata *meta, McLaunchSpec *out,
                           bool offline_mode, int ram_mb,
                           const char *profile_jvm_args, char *err,
                           size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!acct || !out || !meta || !meta->main_class[0] ||
        !meta->minecraft_arguments[0]) {
        set_err(err, err_sz, "launch metadata missing");
        return false;
    }
    out->main_class = meta->main_class;
    if (mc_version_is_pre_1_6_release(version_id))
        out->main_class = "org.tessel.compat.LegacyLaunch";
    out->jvm_opts.clear();
    out->game_args.clear();

    std::vector<std::string> &o = out->jvm_opts;
    o.push_back("-Dos.name=FreeBSD");
    int heap_mb = (ram_mb >= PROFILE_RAM_MIN && ram_mb <= PROFILE_RAM_MAX)
                   ? ram_mb : PROFILE_RAM_DEFAULT;
    o.push_back(std::string("-Xmx") + std::to_string(heap_mb) + "M");
    o.push_back("-XX:CompressedClassSpaceSize=64m");
    o.push_back("-XX:ReservedCodeCacheSize=384m");
    // Delay C2 tier-4 compiles during startup to reduce JIT contention on the
    // PS4's 6 slow cores; C2 still compiles hot methods for in-game speed.
    o.push_back("-XX:Tier4InvocationThreshold=10000");
    o.push_back("-XX:Tier4BackEdgeThreshold=80000");
    o.push_back("-XX:Tier4CompileThreshold=30000");
    o.push_back("-XX:Tier4MinInvocationThreshold=1200");
    o.push_back("-XX:MetaspaceSize=192m");
    o.push_back("-Dmax.bg.threads=3");
    if (profile_jvm_args && profile_jvm_args[0]) {
        std::vector<std::string> extra;
        if (mc_launch_parse_jvm_args(profile_jvm_args, &extra, NULL, 0))
            for (size_t i = 0; i < extra.size(); i++) o.push_back(extra[i]);
    }
    const char *nd = natives_dir ? natives_dir : "";
    std::string full_cp = std::string(nd) + "/tessel-lwjgl2-compat.jar";
    if (classpath && classpath[0]) {
        full_cp.push_back(':');
        full_cp.append(classpath);
    }
    o.push_back(std::string("-Djava.class.path=") + full_cp);
    o.push_back(std::string("-Djava.library.path=") + nd);
    o.push_back(std::string("-Djna.boot.library.path=") + nd);
    o.push_back(std::string("-Djna.library.path=") + nd);
    o.push_back(std::string("-Dorg.lwjgl.librarypath=") + nd);
    o.push_back(std::string("-Djna.tmpdir=") + (tmp_dir ? tmp_dir : "") + "/jna");
    o.push_back(std::string("-Dio.netty.native.workdir=") +
                (tmp_dir ? tmp_dir : "") + "/netty");
    o.push_back("-XX:StackShadowPages=32");
    o.push_back("-Xlog:gc*:file=/data/tessel/gc.log::filecount=2,filesize=4m");
    o.push_back("--sun-misc-unsafe-memory-access=allow");
    o.push_back("--enable-native-access=ALL-UNNAMED");
    o.push_back("--add-exports=java.base/jdk.internal.misc=ALL-UNNAMED");
    o.push_back("--add-opens=java.base/java.nio=ALL-UNNAMED");
    o.push_back("--add-exports=java.desktop/sun.java2d=ALL-UNNAMED");
    if (mc_version_is_pre_1_6_release(version_id))
        o.push_back("--patch-module=java.desktop=/data/tessel/jdkpatch/desktop");
    o.push_back("-Djava.awt.headless=false");
    o.push_back("-Dorbis.awt.toolkit=org.tessel.compat.TesselToolkit");
    o.push_back("-Dorbis.awt.graphicsenv=org.tessel.compat.TesselGraphicsEnvironment");
    o.push_back("-Dminecraft.launcher.brand=tessel");
    o.push_back(std::string("-Dminecraft.launcher.version=") + TESSEL_VERSION);

    std::string access_token = offline_mode
        ? std::string("0")
        : (acct->access_token[0] ? std::string(acct->access_token)
                                 : std::string("0"));
    std::string session;
    if (offline_mode || mc_version_is_pre_1_6_release(version_id)) {
        // Pre-1.6 clients expect the dead legacy session protocol; never pass
        // a modern Microsoft token to those HTTP endpoints. Offline single-
        // player works with the opaque "0" session id.
        session = "0";
    } else if (acct->access_token[0]) {
        session = "token:" + access_token + ":" + acct->id;
    } else {
        session = "0";
    }

    std::vector<std::string> &g = out->game_args;
    const char *p = meta->minecraft_arguments;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
        if (!*p) break;
        const char *start = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') p++;
        size_t len = (size_t)(p - start);
        if (len > 8192) {
            set_err(err, err_sz, "launch argument template too long");
            return false;
        }
        char tok[8193];
        memcpy(tok, start, len);
        tok[len] = '\0';
        std::string expanded;
        if (!expand_legacy_token(tok, acct, version_id, asset_index, game_dir,
                                 assets_dir, offline_mode, session,
                                 access_token, &expanded, err, err_sz))
            return false;
        g.push_back(expanded);
        if (g.size() > 512) {
            set_err(err, err_sz, "too many launch arguments");
            return false;
        }
    }
    if (g.empty()) {
        set_err(err, err_sz, "empty minecraftArguments");
        return false;
    }
    bool have_width = false, have_height = false;
    for (size_t i = 0; i < g.size(); i++) {
        if (g[i] == "--width" || strncmp(g[i].c_str(), "--width=", 8) == 0)
            have_width = true;
        if (g[i] == "--height" || strncmp(g[i].c_str(), "--height=", 9) == 0)
            have_height = true;
    }
    if (!have_width) add_pair(g, "--width", "1920");
    if (!have_height) add_pair(g, "--height", "1080");
    return true;
}

// Fast clouds/filtering with a console-friendly view/server distance.  "custom" is
// required: with graphicsPreset set to "fancy", Options.load re-applies the
// preset and overwrites renderDistance/simulationDistance back to 16/12.
static const char *const PERF_OPTIONS[][2] = {
    // Prefer Vulkan directly: trying OpenGL first (or the game's crash
    // fallback to "opengl") makes libSDL3 initialize its own embedded RADV
    // copy, which allocates a second 1024 MiB direct-memory arena that stays
    // mapped after the OpenGL backend fails and is rejected.
    {"preferredGraphicsBackend", "\"vulkan\""},
    {"graphicsPreset", "\"custom\""},
    {"renderDistance", "6"},
    {"simulationDistance", "5"},
    {"prioritizeChunkUpdates", "0"},
    {"chunkSectionFadeInTime", "0.0"},
    {"inactivityFpsLimit", "\"minimized\""},
    {"enableVsync", "true"},
    {"maxFps", "60"},
    {"glDebugVerbosity", "0"},
    {"ao", "true"},
    {"biomeBlendRadius", "0"},
    {"cutoutLeaves", "true"},
    {"entityDistanceScaling", "1.0"},
    {"entityShadows", "true"},
    {"improvedFog", "true"},
    {"improvedTransparency", "false"},
    {"mipmapLevels", "4"},
    {"particles", "0"},
    {"renderClouds", "\"fast\""},
    {"cloudRange", "64"},
    {"textureFiltering", "2"},
    {"vignette", "false"},
    {"weatherRadius", "10"},
    {"maxAnisotropyBit", "1"},
};

static bool version_id_is_262(const char *version_id) {
    return mc_version_id_uses_glfw341_vulkan(version_id);
}

// Legacy Minecraft 1.0-1.5.2 uses old option keys (viewDistance/fpsLimit/
// fancyGraphics/enableVsync/ao/particles) instead of the modern names.
static const char *const LEGACY_PERF_OPTIONS[][2] = {
    {"viewDistance", "2"},
    {"fpsLimit", "60"},
    {"fancyGraphics", "true"},
    {"enableVsync", "true"},
    {"ao", "true"},
    {"particles", "2"},
    {"snooperEnabled", "false"},
};

static bool plan_prefers_opengl(McNativePlan plan, const char *version_id) {
    switch (plan) {
        case MC_NATIVE_LWJGL2:
            return true;
        case MC_NATIVE_GLFW_316:
        case MC_NATIVE_GLFW_321:
        case MC_NATIVE_GLFW_331:
        case MC_NATIVE_GLFW_332:
        case MC_NATIVE_GLFW_333:
            return true;
        case MC_NATIVE_GLFW_341:
            // 26.2 is the Vulkan GLFWVulkan client; 26.1 (and the default
            // when no version id is supplied) stays on the OpenGL path.
            return !version_id_is_262(version_id);
        default:
            return false;
    }
}

static int perf_option_count(bool legacy) {
    return (int)(sizeof(PERF_OPTIONS) / sizeof(PERF_OPTIONS[0])) +
           (legacy ? (int)(sizeof(LEGACY_PERF_OPTIONS) /
                           sizeof(LEGACY_PERF_OPTIONS[0])) : 0);
}

static const char *perf_option_key(int i, bool legacy) {
    int base = (int)(sizeof(PERF_OPTIONS) / sizeof(PERF_OPTIONS[0]));
    if (i < base) return PERF_OPTIONS[i][0];
    if (legacy && i - base < (int)(sizeof(LEGACY_PERF_OPTIONS) /
                                   sizeof(LEGACY_PERF_OPTIONS[0])))
        return LEGACY_PERF_OPTIONS[i - base][0];
    return "";
}

static int perf_clamp_preset(int performance_preset) {
    if (performance_preset < PROFILE_PERF_BALANCED ||
        performance_preset > PROFILE_PERF_KEEP)
        return PROFILE_PERF_BALANCED;
    return performance_preset;
}

static bool perf_key_is_distance(const char *key) {
    return key && (strcmp(key, "renderDistance") == 0 ||
                   strcmp(key, "simulationDistance") == 0 ||
                   strcmp(key, "viewDistance") == 0);
}

static const char *perf_option_value(int i, McNativePlan plan,
                                     const char *version_id, bool legacy,
                                     int graphics_backend,
                                     int performance_preset) {
    int base = (int)(sizeof(PERF_OPTIONS) / sizeof(PERF_OPTIONS[0]));
    int perf = perf_clamp_preset(performance_preset);
    if (legacy && i >= base) {
        const char *key = LEGACY_PERF_OPTIONS[i - base][0];
        if (strcmp(key, "viewDistance") == 0)
            return perf == PROFILE_PERF_FAR ? "1" : "2";
        return LEGACY_PERF_OPTIONS[i - base][1];
    }
    const char *key = PERF_OPTIONS[i][0];
    if (strcmp(key, "renderDistance") == 0) {
        if (perf == PROFILE_PERF_LOW) return "4";
        if (perf == PROFILE_PERF_FAR) return "10";
        return "6";
    }
    if (strcmp(key, "simulationDistance") == 0) {
        if (perf == PROFILE_PERF_LOW) return "3";
        if (perf == PROFILE_PERF_FAR) return "8";
        return "5";
    }
    if (strcmp(key, "preferredGraphicsBackend") == 0) {
        if (graphics_backend == PROFILE_GRAPHICS_OPENGL &&
            mc_version_id_opengl_backend_viable(version_id))
            return "\"opengl\"";
        return plan_prefers_opengl(plan, version_id) ? "\"opengl\""
                                                    : "\"vulkan\"";
    }
    return PERF_OPTIONS[i][1];
}

bool mc_options_perf_written(const char *version_id,
                             McOptionsPerfWritten *out,
                             int performance_preset) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    int perf = perf_clamp_preset(performance_preset);
    if (perf == PROFILE_PERF_KEEP) {
        out->render_key = "renderDistance";
        out->render_value = "kept";
        out->sim_key = "simulationDistance";
        out->sim_value = "kept";
        return true;
    }
    const bool legacy = mc_version_is_pre_1_6_release(version_id);
    const int nopts = perf_option_count(legacy);
    for (int i = 0; i < nopts; i++) {
        const char *key = perf_option_key(i, legacy);
        const char *val = perf_option_value(i, MC_NATIVE_MODERN_SDL,
                                            version_id, legacy, 0, perf);
        if (strcmp(key, "renderDistance") == 0) {
            out->render_key = key;
            out->render_value = val;
        } else if (strcmp(key, "simulationDistance") == 0) {
            out->sim_key = key;
            out->sim_value = val;
        }
    }
    return out->render_key != NULL && out->render_value != NULL &&
           out->sim_key != NULL && out->sim_value != NULL;
}

bool mc_options_apply_perf(const char *path, char *err, size_t err_sz,
                           McNativePlan plan, const char *version_id,
                           int graphics_backend,
                           int performance_preset) {
    const int perf = perf_clamp_preset(performance_preset);
    if (!path || !path[0]) {
        set_err(err, err_sz, "options path missing");
        return false;
    }
    FILE *f = NULL;
    {
        unsigned short pmode = 0;
        if (tessel_lstat_mode(path, &pmode)) {
            if (!S_ISREG((mode_t)pmode)) {
                set_err(err, err_sz, "options.txt is not a regular file");
                return false;
            }
            // A read-only options.txt must not be silently replaced by rename
            // (on Unix rename only checks the directory). Report it instead.
            if ((pmode & 0222u) == 0) {
                set_err(err, err_sz, "options.txt is read-only");
                return false;
            }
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
                set_err_errno(err, err_sz, "options.txt open failed", errno);
                return false;
            }
            f = fdopen(fd, "rb");
            if (!f) {
                int saved = errno;
                close(fd);
                set_err_errno(err, err_sz, "options.txt open failed", saved);
                return false;
            }
        } else if (errno != ENOENT) {
            int saved = errno;
            set_err_errno(err, err_sz, "options.txt unreadable", saved);
            return false;
        }
    }
    const size_t kMaxOptions = 4 * 1024 * 1024;
    try {
        std::string data;
        bool read_ok = true;
        int read_errno = 0;
        if (f) {
            if (fseek(f, 0, SEEK_END) == 0) {
                long fsz = ftell(f);
                if (fsz < 0) {
                    int saved = errno;
                    fclose(f);
                    f = NULL;
                    set_err_errno(err, err_sz, "options.txt size check failed",
                                  saved);
                    return false;
                }
                if ((size_t)fsz > kMaxOptions) {
                    fclose(f);
                    f = NULL;
                    set_err(err, err_sz,
                            "options.txt too large (over 4 MiB)");
                    return false;
                }
                if (fseek(f, 0, SEEK_SET) != 0) {
                    int saved = errno;
                    fclose(f);
                    f = NULL;
                    set_err_errno(err, err_sz, "options.txt read failed",
                                  saved);
                    return false;
                }
                if (fsz > 0) {
                    data.resize((size_t)fsz);
                    size_t got = fread(&data[0], 1, (size_t)fsz, f);
                    read_ok = (got == (size_t)fsz) && !ferror(f);
                    if (!read_ok) read_errno = errno ? errno : EIO;
                }
            } else {
                // Non-seekable input: stream with a hard cap before buffering.
                char chunk[4096];
                size_t n;
                while ((n = fread(chunk, 1, sizeof(chunk), f)) > 0) {
                    if (data.size() + n > kMaxOptions) {
                        fclose(f);
                        f = NULL;
                        set_err(err, err_sz,
                                "options.txt too large (over 4 MiB)");
                        return false;
                    }
                    data.append(chunk, n);
                }
                read_ok = !ferror(f);
                if (!read_ok) read_errno = errno ? errno : EIO;
            }
            if (fclose(f) != 0 && read_ok) {
                read_ok = false;
                read_errno = errno ? errno : EIO;
            }
            f = NULL;
            if (!read_ok) {
                set_err_errno(err, err_sz, "options.txt read failed",
                              read_errno);
                return false;
            }
        }
        // If options.txt does not exist yet (new profile/version), fall
        // through with empty `data` and write our console-friendly defaults
        // now. Letting the game create it first uses defaults such as 12-16
        // chunk view distance, fancy graphics and 120 FPS cap, which makes
        // first launch/world generation very slow on PS4 (notably 1.18.2).

        const bool legacy_options = mc_version_is_pre_1_6_release(version_id);
        const int nopts = perf_option_count(legacy_options);
        std::vector<bool> seen((size_t)nopts, false);
        std::string out;
        out.reserve(data.size() + 512);
        size_t pos = 0;
        while (pos < data.size()) {
            size_t nl = data.find('\n', pos);
            bool had_nl = nl != std::string::npos;
            size_t end = had_nl ? nl : data.size();
            std::string line = data.substr(pos, end - pos);
            pos = had_nl ? nl + 1 : data.size();
            size_t colon = line.find(':');
            if (colon != std::string::npos && colon > 0) {
                std::string key = line.substr(0, colon);
                for (int i = 0; i < nopts; i++) {
                    if (key == perf_option_key(i, legacy_options)) {
                        if (perf == PROFILE_PERF_KEEP &&
                            perf_key_is_distance(key.c_str())) {
                            // Keep my own: preserve the user's distance lines
                            // (and any duplicates) and don't add missing ones.
                            seen[(size_t)i] = true;
                            break;
                        }
                        line = key;
                        line.push_back(':');
                        line += perf_option_value(i, plan, version_id,
                                                  legacy_options,
                                                  graphics_backend, perf);
                        seen[(size_t)i] = true;
                        break;
                    }
                }
            }
            out += line;
            if (had_nl || pos <= data.size()) out.push_back('\n');
        }
        for (int i = 0; i < nopts; i++) {
            if (!seen[(size_t)i]) {
                const char *key = perf_option_key(i, legacy_options);
                if (perf == PROFILE_PERF_KEEP && perf_key_is_distance(key)) {
                    continue;
                }
                out += key;
                out.push_back(':');
                out += perf_option_value(i, plan, version_id, legacy_options,
                                         graphics_backend, perf);
                out.push_back('\n');
            }
        }

        char tmp[560];
        int tfd = tessel_open_atomic_temp(path, tmp, sizeof(tmp), 0666);
        if (tfd < 0) {
            int saved = errno;
            set_err_errno(err, err_sz, "options temp file unwritable", saved);
            return false;
        }
        FILE *wf = fdopen(tfd, "wb");
        if (!wf) {
            int saved = errno;
            close(tfd);
            unlink(tmp);
            set_err_errno(err, err_sz, "options temp file unwritable", saved);
            return false;
        }
        int write_errno = 0;
        bool write_ok = fwrite(out.data(), 1, out.size(), wf) == out.size();
        if (!write_ok) write_errno = errno ? errno : EIO;
        if (write_ok && fflush(wf) != 0) {
            write_ok = false;
            write_errno = errno ? errno : EIO;
        }
        if (fclose(wf) != 0 && write_ok) {
            write_ok = false;
            write_errno = errno ? errno : EIO;
        }
        if (!write_ok) {
            unlink(tmp);
            set_err_errno(err, err_sz, "options.txt write failed", write_errno);
            return false;
        }
        if (rename(tmp, path) != 0) {
            int saved = errno;
            unlink(tmp);
            set_err_errno(err, err_sz, "options.txt rename failed", saved);
            return false;
        }
        return true;
    } catch (const std::bad_alloc &) {
        if (f) fclose(f);
        set_err(err, err_sz, "options.txt out of memory");
        return false;
    } catch (...) {
        if (f) fclose(f);
        set_err(err, err_sz, "options.txt out of memory");
        return false;
    }
}
