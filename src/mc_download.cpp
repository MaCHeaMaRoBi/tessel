#include "mc_download.h"
#include "http.h"
#include "http_policy.h"
#include "fs_util.h"
#include "log.h"
#include "mc_install.h"
#include "natives_sync.h"
#include "sha1.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static const char *URL_MANIFEST =
    "https://piston-meta.mojang.com/mc/game/version_manifest_v2.json";
static const char *VERSIONS_DIR = "/data/tessel/versions";

static void set_err(char *err, size_t sz, const char *msg) {
    if (err && sz) snprintf(err, sz, "%s", msg);
}

static void sweep_temp_dir(const char *dir, int depth) {
    if (depth > 8) return;
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        char path[512];
        int n = snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        if (n <= 0 || (size_t)n >= sizeof(path)) continue;
        // stat mode is safe (low 16 bits); never read st_mtime/st_size here.
        if (tessel_is_dir(path)) {
            sweep_temp_dir(path, depth + 1);
        } else if (tessel_is_regular(path) &&
                   http_temp_name_is_sweepable(e->d_name)) {
            if (unlink(path) == 0) logf("swept orphan temp file %s", path);
        }
    }
    closedir(d);
}

static bool file_sha1(const char *path, uint8_t out[20], long long *size) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    Sha1 ctx;
    sha1_init(&ctx);
    unsigned char buf[16 * 1024];
    long long total = 0;
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        sha1_update(&ctx, buf, n);
        total += (long long)n;
    }
    bool ok = !ferror(f);
    fclose(f);
    if (!ok) return false;
    sha1_final(&ctx, out);
    if (size) *size = total;
    return true;
}

int versions_load(McVersion *out, int max, int *count, char *err, size_t err_sz) {
    char *resp = NULL;
    int st = 0, neterr = 0;
    if (!http_url_mojang_allowed(URL_MANIFEST)) {
        set_err(err, err_sz, "Blocked manifest URL");
        return -1;
    }
    int rc = http_request(false, URL_MANIFEST, NULL, NULL, 0, &resp, NULL, &st, &neterr);
    if (rc != 0) {
        logf("manifest fetch failed http=%d err=0x%08x", st, (unsigned)neterr);
        free(resp);
        set_err(err, err_sz, st ? "Mojang manifest HTTP error" : "Network error");
        return -1;
    }
    bool ok = manifest_parse(resp, out, max, count);
    free(resp);
    if (!ok) {
        set_err(err, err_sz, "Unexpected manifest response");
        return -1;
    }
    return 0;
}

int client_download(const McVersion *v, char *err, size_t err_sz) {
    if (!v || !mc_id_valid(v->id, sizeof(v->id))) {
        set_err(err, err_sz, "Invalid version id");
        return -1;
    }
    if (!http_url_mojang_allowed(v->url)) {
        logf("blocked version json url for %s", v->id);
        set_err(err, err_sz, "Blocked version URL");
        return -1;
    }

    sweep_temp_dir(VERSIONS_DIR, 0);

    char *resp = NULL;
    size_t resp_len = 0;
    int st = 0, neterr = 0;
    int rc = http_request(false, v->url, NULL, NULL, 0, &resp, &resp_len, &st, &neterr);
    if (rc != 0) {
        logf("version json failed http=%d err=0x%08x url=%s", st, (unsigned)neterr, v->url);
        free(resp);
        set_err(err, err_sz, st ? "Version JSON HTTP error" : "Network error");
        return -1;
    }
    if (!resp) {
        set_err(err, err_sz, "Unexpected version JSON");
        return -1;
    }
    if (v->sha1[0]) {
        uint8_t digest[20];
        Sha1 ctx;
        sha1_init(&ctx);
        sha1_update(&ctx, resp, resp_len);
        sha1_final(&ctx, digest);
        if (!sha1_hex_equal(v->sha1, digest)) {
            logf("version json sha1 mismatch for %s", v->id);
            free(resp);
            set_err(err, err_sz, "Version JSON SHA-1 mismatch");
            return -1;
        }
    }
    if (v->size > 0 && (long long)resp_len != v->size) {
        logf("version json size mismatch for %s: got %u expected %lld",
             v->id, (unsigned)resp_len, v->size);
        free(resp);
        set_err(err, err_sz, "Version JSON size mismatch");
        return -1;
    }
    McClientFile client;
    bool ok = version_client_parse(resp, &client);
    if (!ok) {
        free(resp);
        set_err(err, err_sz, "Unexpected version JSON");
        return -1;
    }

    mkdir(VERSIONS_DIR, 0755);
    char dir[320], json_path[384], json_tmp[400], jar_tmp[400], jar_path[384];
    int n1 = snprintf(dir, sizeof(dir), "%s/%s", VERSIONS_DIR, v->id);
    int n2 = snprintf(json_path, sizeof(json_path), "%s/%s.json", dir, v->id);
    int n5 = snprintf(jar_path, sizeof(jar_path), "%s/client.jar", dir);
    if (n1 < 0 || (size_t)n1 >= sizeof(dir) ||
        n2 < 0 || (size_t)n2 >= sizeof(json_path) ||
        n5 < 0 || (size_t)n5 >= sizeof(jar_path) ||
        !http_part_path(json_path, json_tmp, sizeof(json_tmp)) ||
        !http_part_path(jar_path, jar_tmp, sizeof(jar_tmp))) {
        free(resp);
        set_err(err, err_sz, "Version path too long");
        return -1;
    }
    if (mkdir(dir, 0755) != 0) {
        // Already exists is fine; a real problem shows up when writing below.
    }

    // The version is being rewritten; an old completion marker must not make
    // this partial reinstall look complete if writing/downloading fails.
    mc_install_marker_remove("/data/tessel", v->id);

    FILE *jf = NULL;
    {
        int flags = O_WRONLY | O_CREAT | O_TRUNC;
#ifdef O_NOFOLLOW
        flags |= O_NOFOLLOW;
#endif
        int jfd = open(json_tmp, flags, 0644);
        if (jfd >= 0) {
            if (fchmod(jfd, 0644) == 0) jf = fdopen(jfd, "wb");
            if (!jf) close(jfd);
        }
    }
    bool wrote = false;
    if (jf) {
        wrote = resp_len > 0 &&
                fwrite(resp, 1, resp_len, jf) == resp_len &&
                fflush(jf) == 0 && !ferror(jf);
        if (fclose(jf) != 0) wrote = false;
    }
    if (!wrote || rename(json_tmp, json_path) != 0) {
        unlink(json_tmp);
        free(resp);
        set_err(err, err_sz, "Could not save version JSON");
        return -1;
    }
    {
        McNativeClassification info;
        if (!version_native_classify(resp, &info) ||
            !mc_native_plan_supported(info.plan)) {
            mc_native_unsupported_status(v->id, &info, err, err_sz);
            logf("download: refused %s: plan=%s lwjgl=%.60s window=%s: %s",
                 v->id, mc_native_plan_name(info.plan), info.lwjgl_version,
                 info.windowing, (err && err_sz) ? err : "");
            free(resp);
            return MC_DOWNLOAD_UNSUPPORTED;
        }
        char ndir[256] = "", missing[128] = "";
        if (!mc_native_plan_dir(info.plan, "/data/tessel/natives", ndir,
                                sizeof(ndir)) ||
            !natives_set_ready("/data/tessel/natives", info.plan, missing,
                               sizeof(missing))) {
            if (err && err_sz)
                snprintf(err, err_sz,
                         "Minecraft %.60s native files are missing - reinstall package",
                         v->id);
            logf("download: %s missing native files plan=%s dir=%.120s file=%.80s",
                 v->id, mc_native_plan_name(info.plan), ndir,
                 missing[0] ? missing : "?");
            free(resp);
            return MC_DOWNLOAD_MISSING_NATIVES;
        }
    }
    free(resp);

    {
        uint8_t have[20];
        long long have_size = 0;
        if (file_sha1(jar_path, have, &have_size) && have_size == client.size &&
            sha1_hex_equal(client.sha1, have)) {
            logf("client.jar already verified for %s", v->id);
            return 0;
        }
    }

    if (!http_url_mojang_allowed(client.url)) {
        logf("blocked client.jar url for %s", v->id);
        unlink(jar_tmp);
        set_err(err, err_sz, "Blocked download URL");
        return -1;
    }
    if (!http_download_expected_size_ok((unsigned long long)client.size,
                                        TESSEL_HTTP_MAX_DOWNLOAD_BYTES)) {
        logf("client.jar size out of range for %s: %lld", v->id, client.size);
        unlink(jar_tmp);
        set_err(err, err_sz, "Download size out of range");
        return -1;
    }

    logf("downloading %s client.jar (%lld bytes)", v->id, client.size);
    long long fsize = 0;
    for (int attempt = 0; attempt < 2; attempt++) {
        size_t bytes = 0;
        rc = http_get(client.url, jar_tmp, &st, &bytes, &neterr);
        if (rc != 0) {
            logf("client.jar download failed http=%d err=0x%08x", st, (unsigned)neterr);
            if (!http_failure_keeps_part(st, neterr)) unlink(jar_tmp);
            set_err(err, err_sz, st ? "client.jar HTTP error" : "Network error");
            return -1;
        }
        if (!http_download_complete_size_ok((unsigned long long)bytes,
                                            (unsigned long long)client.size,
                                            TESSEL_HTTP_MAX_DOWNLOAD_BYTES)) {
            logf("client.jar size mismatch: got %u expected %lld",
                 (unsigned)bytes, client.size);
            unlink(jar_tmp);
            set_err(err, err_sz, "client.jar size mismatch");
            return -1;
        }

        uint8_t digest[20];
        fsize = 0;
        if (!file_sha1(jar_tmp, digest, &fsize) || fsize != client.size ||
            !sha1_hex_equal(client.sha1, digest)) {
            logf("client.jar sha1 mismatch for %s (attempt %d)", v->id, attempt + 1);
            unlink(jar_tmp);
            if (attempt == 0) {
                logf("retrying fresh client.jar download for %s", v->id);
                continue;
            }
            set_err(err, err_sz, "client.jar SHA-1 mismatch");
            return -1;
        }
        if (rename(jar_tmp, jar_path) != 0) {
            unlink(jar_tmp);
            set_err(err, err_sz, "Could not finalize client.jar");
            return -1;
        }
        logf("client.jar verified for %s (%lld bytes)", v->id, fsize);
        return 0;
    }
    set_err(err, err_sz, "client.jar SHA-1 mismatch");
    return -1;
}
