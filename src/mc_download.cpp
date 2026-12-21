#include "mc_download.h"
#include "http.h"
#include "log.h"
#include "mc_install.h"
#include "sha1.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

static const char *URL_MANIFEST =
    "https://piston-meta.mojang.com/mc/game/version_manifest_v2.json";
static const char *VERSIONS_DIR = "/data/tessel/versions";

static void set_err(char *err, size_t sz, const char *msg) {
    if (err && sz) snprintf(err, sz, "%s", msg);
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

    mkdir(VERSIONS_DIR, 0777);
    char dir[320], json_path[384], json_tmp[384], jar_tmp[384], jar_path[384];
    int n1 = snprintf(dir, sizeof(dir), "%s/%s", VERSIONS_DIR, v->id);
    int n2 = snprintf(json_path, sizeof(json_path), "%s/%s.json", dir, v->id);
    int n3 = snprintf(json_tmp, sizeof(json_tmp), "%s/%s.json.tmp", dir, v->id);
    int n4 = snprintf(jar_tmp, sizeof(jar_tmp), "%s/client.jar.tmp", dir);
    int n5 = snprintf(jar_path, sizeof(jar_path), "%s/client.jar", dir);
    if (n1 < 0 || (size_t)n1 >= sizeof(dir) ||
        n2 < 0 || (size_t)n2 >= sizeof(json_path) ||
        n3 < 0 || (size_t)n3 >= sizeof(json_tmp) ||
        n4 < 0 || (size_t)n4 >= sizeof(jar_tmp) ||
        n5 < 0 || (size_t)n5 >= sizeof(jar_path)) {
        free(resp);
        set_err(err, err_sz, "Version path too long");
        return -1;
    }
    if (mkdir(dir, 0777) != 0) {
        // Already exists is fine; a real problem shows up when writing below.
    }

    // The version is being rewritten; an old completion marker must not make
    // this partial reinstall look complete if writing/downloading fails.
    mc_install_marker_remove("/data/tessel", v->id);

    FILE *jf = fopen(json_tmp, "wb");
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

    logf("downloading %s client.jar (%lld bytes)", v->id, client.size);
    size_t bytes = 0;
    rc = http_get(client.url, jar_tmp, &st, &bytes, &neterr);
    if (rc != 0) {
        logf("client.jar download failed http=%d err=0x%08x", st, (unsigned)neterr);
        unlink(jar_tmp);
        set_err(err, err_sz, st ? "client.jar HTTP error" : "Network error");
        return -1;
    }
    if ((long long)bytes != client.size) {
        logf("client.jar size mismatch: got %u expected %lld", (unsigned)bytes, client.size);
        unlink(jar_tmp);
        set_err(err, err_sz, "client.jar size mismatch");
        return -1;
    }

    uint8_t digest[20];
    long long fsize = 0;
    if (!file_sha1(jar_tmp, digest, &fsize) || fsize != client.size ||
        !sha1_hex_equal(client.sha1, digest)) {
        logf("client.jar sha1 mismatch for %s", v->id);
        unlink(jar_tmp);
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
