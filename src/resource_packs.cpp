#include "resource_packs.h"
#include "fs_util.h"
#include "cJSON.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

static const size_t kMaxOptionsBytes = 4 * 1024 * 1024;
static const size_t kMaxListScan = 1024;

static void set_err(char *err, size_t sz, const char *msg) {
    if (err && sz) snprintf(err, sz, "%s", msg ? msg : "");
}

static bool ends_with_zip(const char *name) {
    if (!name) return false;
    size_t n = strlen(name);
    if (n <= 4) return false;
    const char *ext = name + n - 4;
    return ext[0] == '.' && ext[1] == 'z' && ext[2] == 'i' && ext[3] == 'p';
}

bool resource_packs_valid_name(const char *name) {
    if (!name || !name[0]) return false;
    size_t n = strlen(name);
    if (n >= RESOURCE_PACK_NAME_MAX) return false;
    if (name[0] == '.') return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x20 || c == 0x7f || c == '/' || c == '\\') return false;
    }
    return true;
}

bool resource_packs_path(const char *game_dir, const char *name, char *out,
                         size_t out_sz) {
    if (!game_dir || !game_dir[0] || !resource_packs_valid_name(name) || !out ||
        out_sz == 0)
        return false;
    int n = snprintf(out, out_sz, "%s/resourcepacks/%s", game_dir, name);
    return n > 0 && (size_t)n < out_sz;
}

// Validates one direct child of <game_dir>/resourcepacks without following
// PS4-safe low-16-bit mode mask. Accepts a directory with a regular (non
// symlink) pack.mcmeta, or a regular lowercase .zip file.
static bool valid_pack_child(const char *game_dir, const char *name,
                             bool *is_zip_out) {
    if (is_zip_out) *is_zip_out = false;
    if (!game_dir || !game_dir[0] || !resource_packs_valid_name(name))
        return false;
    char full[1024];
    if (!resource_packs_path(game_dir, name, full, sizeof(full))) return false;
    unsigned short mode = 0;
    if (!tessel_lstat_mode(full, &mode)) return false;
    if (S_ISLNK((mode_t)mode)) return false;
    if (S_ISDIR((mode_t)mode)) {
        char meta[1200];
        int n = snprintf(meta, sizeof(meta), "%s/pack.mcmeta", full);
        if (n <= 0 || (size_t)n >= sizeof(meta)) return false;
        unsigned short mmode = 0;
        if (!tessel_lstat_mode(meta, &mmode)) return false;
        if (!S_ISREG((mode_t)mmode)) return false;
        if (is_zip_out) *is_zip_out = false;
        return true;
    }
    if (S_ISREG((mode_t)mode) && ends_with_zip(name)) {
        if (is_zip_out) *is_zip_out = true;
        return true;
    }
    return false;
}

struct OptionsLine {
    std::string text; // line content without newline bytes
    std::string eol;  // "", "\n" or "\r\n"
};

static std::vector<OptionsLine> split_lines(const std::string &data) {
    std::vector<OptionsLine> lines;
    size_t pos = 0;
    while (pos < data.size()) {
        size_t nl = data.find('\n', pos);
        OptionsLine line;
        if (nl == std::string::npos) {
            line.text = data.substr(pos);
            line.eol.clear();
            pos = data.size();
        } else {
            if (nl > pos && data[nl - 1] == '\r') {
                line.text = data.substr(pos, nl - pos - 1);
                line.eol = "\r\n";
            } else {
                line.text = data.substr(pos, nl - pos);
                line.eol = "\n";
            }
            pos = nl + 1;
        }
        lines.push_back(line);
    }
    return lines;
}

static int find_last_resource_packs_line(const std::vector<OptionsLine> &lines) {
    static const char kKey[] = "resourcePacks";
    const size_t kKeyLen = sizeof(kKey) - 1;
    int found = -1;
    for (size_t i = 0; i < lines.size(); i++) {
        const std::string &t = lines[i].text;
        size_t colon = t.find(':');
        if (colon == kKeyLen &&
            t.compare(0, kKeyLen, kKey, kKeyLen) == 0)
            found = (int)i;
    }
    return found;
}

static bool only_whitespace(const std::string &s) {
    for (size_t i = 0; i < s.size(); i++) {
        char c = s[i];
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') return false;
    }
    return true;
}

static bool parse_pack_list_json(const std::string &value,
                                 std::vector<std::string> *ids, char *err,
                                 size_t err_sz) {
    ids->clear();
    if (only_whitespace(value)) return true;
    const char *end = NULL;
    cJSON *root = cJSON_ParseWithOpts(value.c_str(), &end, 1);
    if (!root) {
        set_err(err, err_sz, "options.txt resourcePacks value is not valid JSON");
        return false;
    }
    if (!cJSON_IsArray(root)) {
        cJSON_Delete(root);
        set_err(err, err_sz, "options.txt resourcePacks value is not a list");
        return false;
    }
    for (const cJSON *it = root->child; it; it = it->next) {
        if (!cJSON_IsString(it) || !it->valuestring) {
            cJSON_Delete(root);
            set_err(err, err_sz,
                    "options.txt resourcePacks list contains a non-string");
            return false;
        }
        ids->push_back(it->valuestring);
    }
    cJSON_Delete(root);
    return true;
}

static bool format_pack_list_json(const std::vector<std::string> &ids,
                                  std::string *out, char *err, size_t err_sz) {
    cJSON *arr = cJSON_CreateArray();
    if (!arr) {
        set_err(err, err_sz, "out of memory formatting resourcePacks");
        return false;
    }
    for (size_t i = 0; i < ids.size(); i++) {
        cJSON *s = cJSON_CreateString(ids[i].c_str());
        if (!s) {
            cJSON_Delete(arr);
            set_err(err, err_sz, "out of memory formatting resourcePacks");
            return false;
        }
        cJSON_AddItemToArray(arr, s);
    }
    char *text = cJSON_PrintUnformatted(arr);
    cJSON_Delete(arr);
    if (!text) {
        set_err(err, err_sz, "out of memory formatting resourcePacks");
        return false;
    }
    out->assign(text);
    cJSON_free(text);
    return true;
}

// Reads options.txt without following symlinks and without trusting PS4
// st_size. Missing file succeeds with *exists=false.
static bool read_options_raw(const char *path, bool *exists, std::string *data,
                             char *err, size_t err_sz) {
    *exists = false;
    data->clear();
    unsigned short mode = 0;
    if (!tessel_lstat_mode(path, &mode)) {
        if (errno == ENOENT) return true;
        set_err(err, err_sz, "options.txt unreadable");
        return false;
    }
    if (S_ISLNK((mode_t)mode) || !S_ISREG((mode_t)mode)) {
        set_err(err, err_sz, "options.txt is not a regular file");
        return false;
    }
    int flags = O_RDONLY;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    int fd = open(path, flags);
    if (fd < 0) {
        if (errno == ENOENT) return true;
        set_err(err, err_sz, "options.txt unreadable");
        return false;
    }
    struct stat fst;
    if (fstat(fd, &fst) != 0 ||
        !S_ISREG((mode_t)tessel_stat_mode_bits(&fst))) {
        close(fd);
        set_err(err, err_sz, "options.txt is not a regular file");
        return false;
    }
    char buf[4096];
    bool ok = true;
    for (;;) {
        ssize_t n = read(fd, buf, sizeof(buf));
        if (n < 0) {
            if (errno == EINTR) continue;
            ok = false;
            break;
        }
        if (n == 0) break;
        if (data->size() + (size_t)n > kMaxOptionsBytes) {
            set_err(err, err_sz, "options.txt unreadable or too large");
            ok = false;
            break;
        }
        data->append(buf, (size_t)n);
    }
    close(fd);
    if (!ok) {
        if (err && err_sz && !err[0])
            set_err(err, err_sz, "options.txt unreadable");
        return false;
    }
    *exists = true;
    return true;
}

static bool load_selection(const std::vector<OptionsLine> &lines,
                           bool *has_line, int *line_index,
                           std::vector<std::string> *ids, char *err,
                           size_t err_sz) {
    *has_line = false;
    *line_index = -1;
    ids->clear();
    int idx = find_last_resource_packs_line(lines);
    if (idx < 0) return true;
    size_t colon = lines[(size_t)idx].text.find(':');
    if (colon == std::string::npos) return true;
    std::string value = lines[(size_t)idx].text.substr(colon + 1);
    if (!parse_pack_list_json(value, ids, err, err_sz)) return false;
    *has_line = true;
    *line_index = idx;
    return true;
}

static bool is_builtin_pack_id(const std::string &id) {
    return id == "vanilla" || id == "fabric" || id == "programmer_art" ||
           id == "high_contrast";
}

static bool pack_id_matches(const std::string &id, const std::string &name,
                            const std::string &canonical) {
    if (id == canonical) return true;
    if (!is_builtin_pack_id(name) && id == name) return true;
    return false;
}

static const char *preferred_eol(const std::vector<OptionsLine> &lines) {
    for (size_t i = 0; i < lines.size(); i++) {
        if (lines[i].eol == "\r\n") return "\r\n";
    }
    return "\n";
}

static void fsync_parent_dir(const char *path) {
    char dir[1200];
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

static bool atomic_write_bytes(const char *path, const char *data, size_t len) {
    char tmp[1200];
    int fd = tessel_open_atomic_temp(path, tmp, sizeof(tmp), 0666);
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

static bool load_options_ids_for_list(const char *game_dir,
                                      std::vector<std::string> *ids,
                                      char *err, size_t err_sz) {
    ids->clear();
    char opts[1024];
    int n = snprintf(opts, sizeof(opts), "%s/options.txt", game_dir);
    if (n <= 0 || (size_t)n >= sizeof(opts)) {
        set_err(err, err_sz, "options.txt path too long");
        return false;
    }
    bool exists = false;
    std::string data;
    if (!read_options_raw(opts, &exists, &data, err, err_sz)) return false;
    if (!exists) return true;
    std::vector<OptionsLine> lines = split_lines(data);
    bool has_line = false;
    int line_idx = -1;
    std::vector<std::string> parsed;
    if (!load_selection(lines, &has_line, &line_idx, &parsed, err, err_sz))
        return false;
    ids->swap(parsed);
    return true;
}

int resource_packs_list(const char *game_dir, ResourcePackList *out, char *err,
                        size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (out) {
        memset(out, 0, sizeof(*out));
    }
    if (!game_dir || !game_dir[0] || !out) return 0;
    char dir[1024];
    int dn = snprintf(dir, sizeof(dir), "%s/resourcepacks", game_dir);
    if (dn <= 0 || (size_t)dn >= sizeof(dir)) return 0;
    DIR *d = opendir(dir);
    if (!d) return 0;

    struct Found {
        std::string name;
        bool is_zip;
    };
    std::vector<Found> found;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        if (!resource_packs_valid_name(e->d_name)) continue;
        bool is_zip = false;
        if (!valid_pack_child(game_dir, e->d_name, &is_zip)) continue;
        if (found.size() < kMaxListScan) {
            Found f;
            f.name = e->d_name;
            f.is_zip = is_zip;
            found.push_back(f);
        }
    }
    closedir(d);

    std::sort(found.begin(), found.end(),
              [](const Found &a, const Found &b) { return a.name < b.name; });
    int count = (int)found.size();
    if (count > MAX_RESOURCE_PACKS) count = MAX_RESOURCE_PACKS;
    for (int i = 0; i < count; i++) {
        if (found[(size_t)i].name.size() >= RESOURCE_PACK_NAME_MAX) continue;
        ResourcePackEntry &ent = out->items[out->count++];
        snprintf(ent.name, sizeof(ent.name), "%s",
                 found[(size_t)i].name.c_str());
        ent.is_zip = found[(size_t)i].is_zip;
        ent.enabled = false;
    }

    if (out->count > 0) {
        std::vector<std::string> ids;
        if (load_options_ids_for_list(game_dir, &ids, err, err_sz)) {
            for (int i = 0; i < out->count; i++) {
                std::string name = out->items[i].name;
                std::string canonical = "file/" + name;
                bool enabled = false;
                for (size_t j = 0; j < ids.size(); j++) {
                    if (pack_id_matches(ids[j], name, canonical)) {
                        enabled = true;
                        break;
                    }
                }
                out->items[i].enabled = enabled;
            }
        }
    }
    return out->count;
}

bool resource_packs_set_enabled(const char *game_dir, const char *pack_name,
                                bool enable, char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!game_dir || !game_dir[0] ||
        !resource_packs_valid_name(pack_name)) {
        set_err(err, err_sz, "invalid resource pack name");
        return false;
    }
    unsigned short gmode = 0;
    if (!tessel_lstat_mode(game_dir, &gmode) ||
        S_ISLNK((mode_t)gmode) || !S_ISDIR((mode_t)gmode)) {
        set_err(err, err_sz, "profile game folder is not a real directory");
        return false;
    }
    bool is_zip = false;
    if (!valid_pack_child(game_dir, pack_name, &is_zip)) {
        set_err(err, err_sz, "resource pack not found");
        return false;
    }
    char opts[1024];
    int on = snprintf(opts, sizeof(opts), "%s/options.txt", game_dir);
    if (on <= 0 || (size_t)on >= sizeof(opts)) {
        set_err(err, err_sz, "options.txt path too long");
        return false;
    }
    bool exists = false;
    std::string data;
    if (!read_options_raw(opts, &exists, &data, err, err_sz)) return false;

    std::vector<OptionsLine> lines = split_lines(data);
    bool has_line = false;
    int line_idx = -1;
    std::vector<std::string> ids;
    if (exists &&
        !load_selection(lines, &has_line, &line_idx, &ids, err, err_sz))
        return false;

    std::string canonical = "file/";
    canonical += pack_name;
    bool changed = false;
    if (enable) {
        bool already = false;
        for (size_t i = 0; i < ids.size(); i++) {
            if (pack_id_matches(ids[i], pack_name, canonical)) {
                already = true;
                break;
            }
        }
        if (!already) {
            if (!exists) ids.push_back("vanilla");
            ids.push_back(canonical);
            changed = true;
        }
    } else {
        std::vector<std::string> kept;
        kept.reserve(ids.size());
        for (size_t i = 0; i < ids.size(); i++) {
            if (pack_id_matches(ids[i], pack_name, canonical))
                changed = true;
            else
                kept.push_back(ids[i]);
        }
        if (changed) ids.swap(kept);
    }
    if (!changed) return true;

    std::string json;
    if (!format_pack_list_json(ids, &json, err, err_sz)) return false;
    std::string line_text = "resourcePacks:";
    line_text += json;

    if (exists) {
        if (has_line) {
            lines[(size_t)line_idx].text = line_text;
        } else {
            const char *eol = preferred_eol(lines);
            if (!lines.empty() && lines.back().eol.empty())
                lines.back().eol = eol;
            OptionsLine nl;
            nl.text = line_text;
            nl.eol = eol;
            lines.push_back(nl);
        }
    } else {
        OptionsLine nl;
        nl.text = line_text;
        nl.eol = "\n";
        lines.push_back(nl);
    }

    std::string out;
    size_t total = 0;
    for (size_t i = 0; i < lines.size(); i++)
        total += lines[i].text.size() + lines[i].eol.size();
    out.reserve(total);
    for (size_t i = 0; i < lines.size(); i++) {
        out += lines[i].text;
        out += lines[i].eol;
    }
    if (out == data) return true;

    if (exists) {
        std::string backup = std::string(opts) + ".bak";
        if (!atomic_write_bytes(backup.c_str(), data.data(), data.size())) {
            set_err(err, err_sz, "could not write options.txt.bak");
            return false;
        }
    }
    if (!atomic_write_bytes(opts, out.data(), out.size())) {
        set_err(err, err_sz, "could not write options.txt");
        return false;
    }
    return true;
}
