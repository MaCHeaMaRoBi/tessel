#include "natives_sync.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

static const char *NAMES[] = {
    "libSDL3.so", "libvulkan.so.1", "liblwjgl.so", "liblwjgl_vma.so",
    "liblwjgl_opengl.so", "liblwjgl_stb.so", "libopenal.so", "libfreetype.so",
    "libshaderc.so", "libspirv-cross.so", "libjnidispatch.so", "libGL.so.1",
    "liblwjgl322.so", "liblwjgl_opengl322.so", "liblwjgl_stb322.so",
    "liblwjgl_tinyfd322.so", "libglfw322.so",
};
static const char *LEGACY_PAIRS[][2] = {
    {"liblwjgl322.so", "liblwjgl.so"},
    {"liblwjgl_opengl322.so", "liblwjgl_opengl.so"},
    {"liblwjgl_stb322.so", "liblwjgl_stb.so"},
    {"liblwjgl_tinyfd322.so", "liblwjgl_tinyfd.so"},
    {"libglfw322.so", "libglfw.so"},
    {"libGL.so.1", "libGL.so.1"},
    {"libopenal.so", "libopenal.so"},
    {"libjnidispatch.so", "libjnidispatch.so"},
};

static void mkdir_p(const char *p) {
    char b[256]; snprintf(b, sizeof(b), "%s", p);
    for (char *q = b + 1; *q; q++) if (*q == '/') { *q = 0; mkdir(b, 0755); *q = '/'; }
    mkdir(b, 0755);
}
static void write_file(const char *p, const char *s) {
    FILE *f = fopen(p, "wb"); assert(f); fputs(s, f); fclose(f);
}
static bool file_is(const char *p, const char *s) {
    FILE *f = fopen(p, "rb"); if (!f) return false;
    char b[64] = {0}; size_t n = fread(b, 1, sizeof(b) - 1, f); fclose(f);
    b[n] = 0; return strcmp(b, s) == 0;
}

int main(void) {
    const char *root = "/tmp/tessel_natives_sync_test";
    char cmd[256]; snprintf(cmd, sizeof(cmd), "rm -rf %s", root); assert(system(cmd) == 0);
    char src[200], dst[200], p[300];
    snprintf(src, sizeof(src), "%s/src", root);
    snprintf(dst, sizeof(dst), "%s/dst", root);
    mkdir_p(src);
    for (size_t i = 0; i < sizeof(NAMES)/sizeof(NAMES[0]); i++) {
        snprintf(p, sizeof(p), "%s/%s", src, NAMES[i]); write_file(p, "one");
    }
    char err[160] = "";
    assert(natives_sync_bundle(src, dst, "1.05", err, sizeof(err)) == 1);
    snprintf(p, sizeof(p), "%s/libSDL3.so", dst); assert(file_is(p, "one"));
    // Same version and all files present: skip (does not overwrite).
    write_file(p, "changed"); // simulate local edit in dst
    assert(natives_sync_bundle(src, dst, "1.05", err, sizeof(err)) == 0);
    assert(file_is(p, "changed"));
    // Missing destination triggers a recopy.
    remove(p);
    assert(natives_sync_bundle(src, dst, "1.05", err, sizeof(err)) == 1);
    assert(file_is(p, "one"));
    // New version recopies every modern and legacy destination name.
    assert(natives_sync_bundle(src, dst, "1.06", err, sizeof(err)) == 1);
    snprintf(p, sizeof(p), "%s-lwjgl/3.2.2/libglfw.so", dst); assert(file_is(p, "one"));
    snprintf(p, sizeof(p), "%s-lwjgl/3.2.2/libGL.so.1", dst); assert(file_is(p, "one"));
    for (size_t i = 0; i < sizeof(LEGACY_PAIRS)/sizeof(LEGACY_PAIRS[0]); i++) {
        char legacy[256];
        snprintf(legacy, sizeof(legacy), "%s-lwjgl/3.2.2/%s", dst, LEGACY_PAIRS[i][1]);
        assert(file_is(legacy, "one"));
        struct stat lst;
        assert(stat(legacy, &lst) == 0 && (lst.st_mode & 0111) != 0);
    }
    struct stat mst;
    snprintf(p, sizeof(p), "%s/libSDL3.so", dst);
    assert(stat(p, &mst) == 0 && (mst.st_mode & 0111) != 0);
    // Missing legacy file triggers a recopy.
    snprintf(p, sizeof(p), "%s-lwjgl/3.2.2/libGL.so.1", dst); remove(p);
    assert(natives_sync_bundle(src, dst, "1.06", err, sizeof(err)) == 1);
    assert(file_is(p, "one"));

    // Invalid inputs and overlong paths fail cleanly.
    char e2[160] = "";
    assert(natives_sync_bundle(NULL, dst, "1.07", e2, sizeof(e2)) == -1);
    assert(natives_sync_bundle(src, NULL, "1.07", e2, sizeof(e2)) == -1);
    assert(natives_sync_bundle(src, dst, "", e2, sizeof(e2)) == -1);
    char long_src[600];
    memset(long_src, 'a', sizeof(long_src) - 1);
    long_src[sizeof(long_src) - 1] = '\0';
    assert(natives_sync_bundle(long_src, dst, "1.09", e2, sizeof(e2)) == -1);
    assert(e2[0] != '\0');

    // Missing source is an error and reports the missing file.
    snprintf(p, sizeof(p), "%s/libGL.so.1", src); remove(p);
    assert(natives_sync_bundle(src, dst, "1.07", err, sizeof(err)) == -1);
    assert(strstr(err, "bundled native missing") != NULL);
    printf("natives_sync_test OK\n");
    return 0;
}
