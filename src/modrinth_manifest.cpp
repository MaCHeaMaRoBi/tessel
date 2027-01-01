#include "modrinth_manifest.h"
#include "modrinth_codec.h"
#include "fs_util.h"
#include "profile_perms.h"
#include "http_policy.h"
#include "sha1.h"
#include "sha512.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include "cJSON.h"

static void set_err(char *err, size_t err_sz, const char *msg) {
    if (err && err_sz) snprintf(err, err_sz, "%s", msg ? msg : "");
}

static bool text_clean(const char *s, size_t max_len) {
    if (!s) return false;
    size_t n = strlen(s);
    if (n >= max_len) return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20 || c == 0x7f) return false;
    }
    return true;
}

void modrinth_manifest_init(ModrinthManifest *m) {
    if (m) memset(m, 0, sizeof(*m));
}

static bool type_matches_dir(ModrinthProjectType type,
                             const char *relative_path, const char *filename) {
    const char *dir = modrinth_type_dir(type);
    if (!dir || !dir[0] || !relative_path || !filename) return false;
    char expected[300];
    int n = snprintf(expected, sizeof(expected), "%s/%s", dir, filename);
    return n > 0 && (size_t)n < sizeof(expected) &&
           strcmp(expected, relative_path) == 0;
}

bool modrinth_manifest_entry_validate(const ModrinthManifestEntry *e) {
    if (!e) return false;
    ModrinthProjectType type;
    if (!modrinth_type_from_label(e->type, &type)) return false;
    // Strict API names: accept only exact serialized type strings.
    if (strcmp(e->type, modrinth_type_api_name(type)) != 0) return false;
    if (!modrinth_id_valid(e->project_id) ||
        !modrinth_id_valid(e->version_id))
        return false;
    if (!text_clean(e->slug, sizeof(e->slug)) ||
        !text_clean(e->title, sizeof(e->title)) ||
        !text_clean(e->version_number, sizeof(e->version_number)) ||
        !e->version_number[0])
        return false;
    if (!modrinth_safe_filename(e->filename, type)) return false;
    if (!type_matches_dir(type, e->relative_path, e->filename)) return false;
    if (!modrinth_hex_valid(e->sha512, 128)) return false;
    if (e->sha1[0] && !modrinth_hex_valid(e->sha1, 40)) return false;
    if (e->size <= 0 ||
        (unsigned long long)e->size > TESSEL_HTTP_MAX_DOWNLOAD_BYTES)
        return false;
    if (e->installed_utc < 0) return false;
    return true;
}

bool modrinth_manifest_validate(const ModrinthManifest *m) {
    if (!m || m->count < 0 || m->count > MODRINTH_MANIFEST_MAX_FILES)
        return false;
    for (int i = 0; i < m->count; i++) {
        if (!modrinth_manifest_entry_validate(&m->entries[i])) return false;
        for (int j = 0; j < i; j++) {
            if (strcmp(m->entries[i].relative_path,
                       m->entries[j].relative_path) == 0)
                return false;
        }
    }
    return true;
}

int modrinth_manifest_find(const ModrinthManifest *m,
                           const char *relative_path) {
    if (!m || !relative_path) return -1;
    for (int i = 0; i < m->count; i++)
        if (strcmp(m->entries[i].relative_path, relative_path) == 0) return i;
    return -1;
}

bool modrinth_manifest_upsert(ModrinthManifest *m,
                              const ModrinthManifestEntry *e) {
    if (!m || !e || !modrinth_manifest_entry_validate(e)) return false;
    int idx = modrinth_manifest_find(m, e->relative_path);
    if (idx >= 0) {
        m->entries[idx] = *e;
        return modrinth_manifest_validate(m);
    }
    if (m->count >= MODRINTH_MANIFEST_MAX_FILES) return false;
    m->entries[m->count++] = *e;
    return modrinth_manifest_validate(m);
}

bool modrinth_manifest_remove_at(ModrinthManifest *m, int index) {
    if (!m || index < 0 || index >= m->count) return false;
    for (int i = index; i + 1 < m->count; i++)
        m->entries[i] = m->entries[i + 1];
    m->count--;
    memset(&m->entries[m->count], 0, sizeof(m->entries[m->count]));
    return true;
}

static cJSON *parse_json_strict(const char *json, size_t json_len) {
    if (!json || json_len == 0 || json_len > MODRINTH_MANIFEST_MAX_BYTES)
        return NULL;
    if (memchr(json, '\0', json_len) != NULL) return NULL;
    const char *end = NULL;
    cJSON *root = cJSON_ParseWithLengthOpts(json, json_len, &end, 0);
    if (!root) return NULL;
    const char *limit = json + json_len;
    if (!end || end > limit) {
        cJSON_Delete(root);
        return NULL;
    }
    while (end < limit &&
           (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n'))
        end++;
    if (end != limit) {
        cJSON_Delete(root);
        return NULL;
    }
    return root;
}

static bool json_req_str(const cJSON *obj, const char *key, char *out,
                         size_t out_sz) {
    if (!obj || !key || !out || out_sz == 0) return false;
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!cJSON_IsString(v) || !v->valuestring) return false;
    size_t n = strlen(v->valuestring);
    if (n >= out_sz) return false;
    memcpy(out, v->valuestring, n + 1);
    return true;
}

static bool json_opt_str(const cJSON *obj, const char *key, char *out,
                         size_t out_sz) {
    if (!obj || !key || !out || out_sz == 0) return false;
    out[0] = '\0';
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!v || cJSON_IsNull(v)) return true;
    if (!cJSON_IsString(v) || !v->valuestring) return false;
    size_t n = strlen(v->valuestring);
    if (n >= out_sz) return false;
    memcpy(out, v->valuestring, n + 1);
    return true;
}

static bool json_int64(const cJSON *obj, const char *key, long long min,
                       long long max, long long *out) {
    if (!obj || !key || !out) return false;
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!cJSON_IsNumber(v)) return false;
    double d = v->valuedouble;
    if (!(d >= (double)min) || d > (double)max ||
        (double)(long long)d != d)
        return false;
    *out = (long long)d;
    return true;
}

bool modrinth_manifest_parse(const char *json, size_t json_len,
                             ModrinthManifest *out) {
    if (!out) return false;
    modrinth_manifest_init(out);
    cJSON *root = parse_json_strict(json, json_len);
    if (!root || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return false;
    }
    long long ver = 0;
    if (!json_int64(root, "version", 1, 1, &ver)) {
        cJSON_Delete(root);
        return false;
    }
    const cJSON *files = cJSON_GetObjectItemCaseSensitive(root, "files");
    if (!cJSON_IsArray(files)) {
        cJSON_Delete(root);
        return false;
    }
    int n = 0;
    const cJSON *it = NULL;
    cJSON_ArrayForEach(it, files) {
        if (n >= MODRINTH_MANIFEST_MAX_FILES || !cJSON_IsObject(it)) {
            cJSON_Delete(root);
            modrinth_manifest_init(out);
            return false;
        }
        ModrinthManifestEntry e;
        memset(&e, 0, sizeof(e));
        bool ok = json_req_str(it, "type", e.type, sizeof(e.type)) &&
                  json_req_str(it, "project_id", e.project_id,
                               sizeof(e.project_id)) &&
                  json_opt_str(it, "slug", e.slug, sizeof(e.slug)) &&
                  json_opt_str(it, "title", e.title, sizeof(e.title)) &&
                  json_req_str(it, "version_id", e.version_id,
                               sizeof(e.version_id)) &&
                  json_req_str(it, "version_number", e.version_number,
                               sizeof(e.version_number)) &&
                  json_req_str(it, "relative_path", e.relative_path,
                               sizeof(e.relative_path)) &&
                  json_req_str(it, "filename", e.filename, sizeof(e.filename)) &&
                  json_req_str(it, "sha512", e.sha512, sizeof(e.sha512)) &&
                  json_opt_str(it, "sha1", e.sha1, sizeof(e.sha1)) &&
                  json_int64(it, "size", 1,
                             (long long)TESSEL_HTTP_MAX_DOWNLOAD_BYTES,
                             &e.size);
        if (ok) {
            const cJSON *iu = cJSON_GetObjectItemCaseSensitive(it,
                                                               "installed_utc");
            if (iu && !cJSON_IsNull(iu) &&
                !json_int64(it, "installed_utc", 0, 0x7fffffffffffffffLL,
                            &e.installed_utc))
                ok = false;
        }
        if (ok) {
            const cJSON *uf = cJSON_GetObjectItemCaseSensitive(it,
                                                               "user_file");
            if (uf && !cJSON_IsNull(uf)) {
                if (!cJSON_IsBool(uf))
                    ok = false;
                else
                    e.user_file = cJSON_IsTrue(uf);
            }
        }
        if (!ok || !modrinth_manifest_entry_validate(&e)) {
            cJSON_Delete(root);
            modrinth_manifest_init(out);
            return false;
        }
        out->entries[n++] = e;
    }
    cJSON_Delete(root);
    out->count = n;
    if (!modrinth_manifest_validate(out)) {
        modrinth_manifest_init(out);
        return false;
    }
    return true;
}

bool modrinth_manifest_serialize(const ModrinthManifest *m, char **out,
                                 size_t *out_len) {
    if (out) *out = NULL;
    if (out_len) *out_len = 0;
    if (!m || !out || !modrinth_manifest_validate(m)) return false;
    cJSON *root = cJSON_CreateObject();
    if (!root) return false;
    cJSON_AddNumberToObject(root, "version", MODRINTH_MANIFEST_VERSION);
    cJSON *files = cJSON_AddArrayToObject(root, "files");
    if (!files) {
        cJSON_Delete(root);
        return false;
    }
    for (int i = 0; i < m->count; i++) {
        const ModrinthManifestEntry &e = m->entries[i];
        cJSON *o = cJSON_CreateObject();
        if (!o) {
            cJSON_Delete(root);
            return false;
        }
        cJSON_AddStringToObject(o, "type", e.type);
        cJSON_AddStringToObject(o, "project_id", e.project_id);
        cJSON_AddStringToObject(o, "slug", e.slug);
        cJSON_AddStringToObject(o, "title", e.title);
        cJSON_AddStringToObject(o, "version_id", e.version_id);
        cJSON_AddStringToObject(o, "version_number", e.version_number);
        cJSON_AddStringToObject(o, "relative_path", e.relative_path);
        cJSON_AddStringToObject(o, "filename", e.filename);
        cJSON_AddStringToObject(o, "sha512", e.sha512);
        if (e.sha1[0]) cJSON_AddStringToObject(o, "sha1", e.sha1);
        cJSON_AddNumberToObject(o, "size", (double)e.size);
        cJSON_AddNumberToObject(o, "installed_utc", (double)e.installed_utc);
        if (e.user_file) cJSON_AddBoolToObject(o, "user_file", true);
        cJSON_AddItemToArray(files, o);
    }
    char *txt = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!txt) return false;
    size_t len = strlen(txt);
    if (len == 0 || len > MODRINTH_MANIFEST_MAX_BYTES) {
        cJSON_free(txt);
        return false;
    }
    *out = txt;
    if (out_len) *out_len = len;
    return true;
}

bool modrinth_manifest_path(const char *game_dir, char *out, size_t out_sz) {
    if (!game_dir || !game_dir[0] || !out || out_sz == 0) return false;
    int n = snprintf(out, out_sz, "%s/%s", game_dir, MODRINTH_MANIFEST_NAME);
    return n > 0 && (size_t)n < out_sz;
}

static void fsync_parent_dir(const char *path) {
    char dir[600];
    if (snprintf(dir, sizeof(dir), "%s", path) >= (int)sizeof(dir)) return;
    char *slash = strrchr(dir, '/');
    if (!slash || slash == dir) return;
    *slash = '\0';
    int dfd = open(dir, O_RDONLY);
    if (dfd >= 0) {
        fsync(dfd);
        close(dfd);
    }
}

bool modrinth_game_subdir(const char *game_dir, const char *subdir, bool create,
                          char *out, size_t out_sz, char *err,
                          size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!game_dir || !game_dir[0] || !subdir || !subdir[0] || !out ||
        out_sz == 0) {
        set_err(err, err_sz, "Invalid profile folder path");
        return false;
    }
    unsigned short mode = 0;
    if (!tessel_lstat_mode(game_dir, &mode) || !S_ISDIR((mode_t)mode)) {
        set_err(err, err_sz, "Profile folder is not a regular directory");
        return false;
    }
    int n = snprintf(out, out_sz, "%s/%s", game_dir, subdir);
    if (n <= 0 || (size_t)n >= out_sz ||
        !profile_perms_path_within(game_dir, out)) {
        set_err(err, err_sz, "Profile folder path invalid or too long");
        return false;
    }
    if (create) {
        /* Launcher-created mods/shaderpacks/resourcepacks folders are 0777
         * and path-validated without following symlinks. */
        return profile_perms_ensure_dir_under(
            game_dir, out, PROFILE_GAME_DIR_MODE, true, true, err, err_sz);
    }
    if (!tessel_lstat_mode(out, &mode)) {
        if (errno == ENOENT) return true;
        set_err(err, err_sz, "Profile subfolder unavailable");
        return false;
    }
    if (!S_ISDIR((mode_t)mode)) {
        set_err(err, err_sz, "Profile subfolder is not a regular directory");
        return false;
    }
    return true;
}

bool modrinth_manifest_load_file(const char *path, ModrinthManifest *out,
                                 bool *exists, char *err, size_t err_sz) {
    if (exists) *exists = false;
    if (err && err_sz) err[0] = '\0';
    if (!path || !out) {
        set_err(err, err_sz, "Invalid manifest path");
        return false;
    }
    modrinth_manifest_init(out);
    unsigned short mode = 0;
    if (!tessel_lstat_mode(path, &mode)) {
        if (errno == ENOENT) return true;
        set_err(err, err_sz, "Could not inspect Modrinth manifest");
        return false;
    }
    if (!S_ISREG((mode_t)mode)) {
        set_err(err, err_sz, "Modrinth manifest is not a regular file");
        return false;
    }
    int flags = O_RDONLY;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
    int fd = open(path, flags);
    if (fd < 0) {
        set_err(err, err_sz, "Could not open Modrinth manifest");
        return false;
    }
    char *buf = (char *)malloc(MODRINTH_MANIFEST_MAX_BYTES + 1);
    if (!buf) {
        close(fd);
        set_err(err, err_sz, "Out of memory reading Modrinth manifest");
        return false;
    }
    size_t len = 0;
    bool read_ok = true;
    for (;;) {
        char chunk[4096];
        ssize_t n = read(fd, chunk, sizeof(chunk));
        if (n < 0) {
            if (errno == EINTR) continue;
            read_ok = false;
            break;
        }
        if (n == 0) break;
        if (len + (size_t)n > MODRINTH_MANIFEST_MAX_BYTES) {
            read_ok = false;
            break;
        }
        memcpy(buf + len, chunk, (size_t)n);
        len += (size_t)n;
    }
    close(fd);
    if (!read_ok) {
        free(buf);
        set_err(err, err_sz, "Modrinth manifest too large or unreadable");
        return false;
    }
    buf[len] = '\0';
    bool ok = modrinth_manifest_parse(buf, len, out);
    free(buf);
    if (!ok) {
        set_err(err, err_sz, "Modrinth manifest is malformed");
        return false;
    }
    if (exists) *exists = true;
    return true;
}

bool modrinth_manifest_save_file(const char *path, const ModrinthManifest *m,
                                 char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!path || !path[0] || !m || !modrinth_manifest_validate(m)) {
        set_err(err, err_sz, "Invalid Modrinth manifest");
        return false;
    }
    unsigned short mode = 0;
    if (tessel_lstat_mode(path, &mode)) {
        if (!S_ISREG((mode_t)mode)) {
            set_err(err, err_sz, "Modrinth manifest path is not a regular file");
            return false;
        }
    } else if (errno != ENOENT) {
        set_err(err, err_sz, "Could not inspect Modrinth manifest");
        return false;
    }
    char *txt = NULL;
    size_t len = 0;
    if (!modrinth_manifest_serialize(m, &txt, &len) || !txt) {
        set_err(err, err_sz, "Could not serialize Modrinth manifest");
        return false;
    }
    char tmp[600];
    int fd = tessel_open_atomic_temp(path, tmp, sizeof(tmp),
                                     PROFILE_GAME_FILE_MODE);
    if (fd < 0) {
        cJSON_free(txt);
        set_err(err, err_sz, "Could not create Modrinth manifest temp file");
        return false;
    }
    size_t off = 0;
    bool ok = true;
    while (off < len) {
        ssize_t n = write(fd, txt + off, len - off);
        if (n < 0) {
            if (errno == EINTR) continue;
            ok = false;
            break;
        }
        off += (size_t)n;
    }
    cJSON_free(txt);
    if (ok && fsync(fd) != 0) ok = false;
    if (close(fd) != 0) ok = false;
    if (!ok || rename(tmp, path) != 0) {
        unlink(tmp);
        set_err(err, err_sz, "Could not write Modrinth manifest");
        return false;
    }
    fsync_parent_dir(path);
    return true;
}

bool modrinth_file_verify(const char *path, const char *want_sha512,
                          const char *want_sha1, long long want_size,
                          long long *actual_size, ModrinthCancelFn cancel,
                          void *cancel_ctx, char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (actual_size) *actual_size = 0;
    if (!path || !want_sha512 || !modrinth_hex_valid(want_sha512, 128) ||
        (want_sha1 && want_sha1[0] && !modrinth_hex_valid(want_sha1, 40)) ||
        want_size <= 0 ||
        (unsigned long long)want_size > TESSEL_HTTP_MAX_DOWNLOAD_BYTES) {
        set_err(err, err_sz, "Invalid file verification arguments");
        return false;
    }
    unsigned short mode = 0;
    if (!tessel_lstat_mode(path, &mode) || !S_ISREG((mode_t)mode)) {
        set_err(err, err_sz, "File is missing or not a regular file");
        return false;
    }
    int flags = O_RDONLY;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
    int fd = open(path, flags);
    if (fd < 0) {
        set_err(err, err_sz, "Could not open file for verification");
        return false;
    }
    unsigned char *buf = (unsigned char *)malloc(16 * 1024);
    if (!buf) {
        close(fd);
        set_err(err, err_sz, "Out of memory verifying file");
        return false;
    }
    Sha512 s512;
    Sha1 s1;
    sha512_init(&s512);
    sha1_init(&s1);
    long long total = 0;
    bool ok = true;
    for (;;) {
        if (cancel && cancel(cancel_ctx)) {
            set_err(err, err_sz, "Cancelled");
            ok = false;
            break;
        }
        ssize_t n = read(fd, buf, 16 * 1024);
        if (n < 0) {
            if (errno == EINTR) continue;
            set_err(err, err_sz, "Could not read file for verification");
            ok = false;
            break;
        }
        if (n == 0) break;
        total += (long long)n;
        if (total < 0 ||
            (unsigned long long)total > TESSEL_HTTP_MAX_DOWNLOAD_BYTES) {
            set_err(err, err_sz, "File exceeds download size limit");
            ok = false;
            break;
        }
        sha512_update(&s512, buf, (size_t)n);
        sha1_update(&s1, buf, (size_t)n);
    }
    free(buf);
    close(fd);
    if (!ok) return false;
    if (total != want_size) {
        set_err(err, err_sz, "File size does not match API metadata");
        return false;
    }
    uint8_t d512[64], d1[20];
    sha512_final(&s512, d512);
    sha1_final(&s1, d1);
    if (!sha512_hex_equal(want_sha512, d512)) {
        set_err(err, err_sz, "SHA-512 digest mismatch");
        return false;
    }
    if (want_sha1 && want_sha1[0] && !sha1_hex_equal(want_sha1, d1)) {
        set_err(err, err_sz, "SHA-1 digest mismatch");
        return false;
    }
    if (actual_size) *actual_size = total;
    return true;
}

bool modrinth_remove_manifest_entry(const char *game_dir, ModrinthManifest *m,
                                    int index, ModrinthCancelFn cancel,
                                    void *cancel_ctx, char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!game_dir || !game_dir[0] || !m || index < 0 || index >= m->count) {
        set_err(err, err_sz, "Invalid manifest removal request");
        return false;
    }
    if (!modrinth_manifest_validate(m)) {
        set_err(err, err_sz, "Modrinth manifest is invalid");
        return false;
    }
    ModrinthManifestEntry e = m->entries[index];
    ModrinthProjectType type;
    if (!modrinth_type_from_label(e.type, &type) ||
        strcmp(e.type, modrinth_type_api_name(type)) != 0) {
        set_err(err, err_sz, "Unsupported manifest project type");
        return false;
    }
    if (!modrinth_safe_filename(e.filename, type)) {
        set_err(err, err_sz, "Unsafe manifest filename");
        return false;
    }
    char dir[600], target[900];
    if (!modrinth_game_subdir(game_dir, modrinth_type_dir(type), false, dir,
                              sizeof(dir), err, err_sz))
        return false;
    if (snprintf(target, sizeof(target), "%s/%s", dir, e.filename) >=
        (int)sizeof(target)) {
        set_err(err, err_sz, "Manifest file path too long");
        return false;
    }
    if (e.user_file) {
        // Adopted user-added file: only forget the manifest entry, never unlink.
        if (!modrinth_manifest_remove_at(m, index)) {
            set_err(err, err_sz, "Could not update manifest");
            return false;
        }
        char mpath[700];
        if (!modrinth_manifest_path(game_dir, mpath, sizeof(mpath)) ||
            !modrinth_manifest_save_file(mpath, m, err, err_sz))
            return false;
        return true;
    }
    unsigned short tmode = 0;
    bool target_exists = tessel_lstat_mode(target, &tmode);
    if (!target_exists) {
        if (errno != ENOENT) {
            set_err(err, err_sz, "Could not inspect installed file");
            return false;
        }
        // File already gone: only prune the manifest entry; never unlink.
        if (!modrinth_manifest_remove_at(m, index)) {
            set_err(err, err_sz, "Could not update manifest");
            return false;
        }
        char mpath[700];
        if (!modrinth_manifest_path(game_dir, mpath, sizeof(mpath)) ||
            !modrinth_manifest_save_file(mpath, m, err, err_sz))
            return false;
        return true;
    }
    if (!S_ISREG((mode_t)tmode)) {
        set_err(err, err_sz,
                "Refusing to remove non-regular or symlinked file");
        return false;
    }
    char verr[160] = "";
    long long actual = 0;
    if (!modrinth_file_verify(target, e.sha512, e.sha1, e.size, &actual,
                              cancel, cancel_ctx, verr, sizeof(verr))) {
        set_err(err, err_sz,
                verr[0] ? verr : "Installed file changed; refusing to remove");
        return false;
    }
    if (unlink(target) != 0) {
        set_err(err, err_sz, "Could not remove installed file");
        return false;
    }
    fsync_parent_dir(target);
    if (!modrinth_manifest_remove_at(m, index)) {
        set_err(err, err_sz, "Could not update manifest");
        return false;
    }
    char mpath[700];
    if (!modrinth_manifest_path(game_dir, mpath, sizeof(mpath)) ||
        !modrinth_manifest_save_file(mpath, m, err, err_sz)) {
        if (err && err_sz && !err[0])
            set_err(err, err_sz, "Could not save Modrinth manifest");
        return false;
    }
    return true;
}
