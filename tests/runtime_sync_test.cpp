#include "runtime_sync.h"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

static void mkdir_p(const char *p) {
    char b[256]; snprintf(b, sizeof(b), "%s", p);
    for (char *q = b + 1; *q; q++) if (*q == '/') { *q = 0; mkdir(b, 0755); *q = '/'; }
    mkdir(b, 0755);
}
static void add_entry(FILE *f, const char *path, const char *data) {
    uint32_t pl = (uint32_t)strlen(path);
    uint64_t sz = (uint64_t)strlen(data);
    uint8_t h[12];
    for (int i = 0; i < 4; i++) h[i] = (uint8_t)(pl >> (8 * i));
    for (int i = 0; i < 8; i++) h[4 + i] = (uint8_t)(sz >> (8 * i));
    fwrite(h, 1, 12, f); fwrite(path, 1, pl, f); fwrite(data, 1, (size_t)sz, f);
}
static bool file_is(const char *p, const char *s) {
    FILE *f = fopen(p, "rb"); if (!f) return false;
    char b[64] = {0}; size_t n = fread(b, 1, sizeof(b) - 1, f); fclose(f);
    b[n] = 0; return strcmp(b, s) == 0;
}

int main(void) {
    const char *root = "/tmp/tessel_runtime_sync_test";
    char cmd[256]; snprintf(cmd, sizeof(cmd), "rm -rf %s", root); assert(system(cmd) == 0);
    char bundle[200], dst[200];
    snprintf(bundle, sizeof(bundle), "%s/runtime.bundle", root);
    snprintf(dst, sizeof(dst), "%s/data", root);
    mkdir_p(root);
    FILE *f = fopen(bundle, "wb"); assert(f);
    fwrite("TESSELB1", 1, 8, f);
    add_entry(f, "jre/25/lib/server/libjvm.prx", "jvm");
    add_entry(f, "jre/25/lib/modules", "mods");
    add_entry(f, "jdkpatch/jdk/net/BsdSocketOptions.class", "patch");
    fclose(f);
    char err[160] = "";
    assert(runtime_sync_bundle(bundle, dst, "1.06", err, sizeof(err)) == 1);
    char p[300];
    snprintf(p, sizeof(p), "%s/jre/25/lib/server/libjvm.prx", dst); assert(file_is(p, "jvm"));
    snprintf(p, sizeof(p), "%s/jre/25/lib/modules", dst); assert(file_is(p, "mods"));
    snprintf(p, sizeof(p), "%s/jvm_extra.txt", dst); assert(file_is(p, "--patch-module=jdk.net=/data/tessel/jdkpatch\n"));
    assert(runtime_sync_bundle(bundle, dst, "1.06", err, sizeof(err)) == 0);
    // Missing critical file causes re-extraction.
    snprintf(p, sizeof(p), "%s/jdkpatch/jdk/net/BsdSocketOptions.class", dst); remove(p);
    assert(runtime_sync_bundle(bundle, dst, "1.06", err, sizeof(err)) == 1);
    // New version extracts again.
    assert(runtime_sync_bundle(bundle, dst, "1.07", err, sizeof(err)) == 1);
    // Bad magic rejected.
    FILE *bad = fopen(bundle, "wb"); assert(bad); fwrite("BADMAGIC", 1, 8, bad); fclose(bad);
    assert(runtime_sync_bundle(bundle, dst, "1.08", err, sizeof(err)) == -1);
    printf("runtime_sync_test OK\n");
    return 0;
}
