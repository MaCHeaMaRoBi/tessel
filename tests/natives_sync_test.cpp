#include "natives_sync.h"
#include "mc_version.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

// Existing modern + legacy 3.2.2 sources (all present in an old tree).
static const char *OLD_NAMES[] = {
    "libSDL3.so", "libvulkan.so.1", "liblwjgl.so", "liblwjgl_vma.so",
    "liblwjgl_opengl.so", "liblwjgl_stb.so", "libopenal.so", "libfreetype.so",
    "libshaderc.so", "libspirv-cross.so", "libjnidispatch.so", "libGL.so.1",
    "liblwjgl322.so", "liblwjgl_opengl322.so", "liblwjgl_stb322.so",
    "liblwjgl_tinyfd322.so", "libglfw322.so",
};
// Version-specific assets for the six experimental GLFW families.
static const char *NEW_NAMES[] = {
    "liblwjgl316.so", "liblwjgl_opengl316.so", "liblwjgl_stb316.so",
    "liblwjgl321.so", "liblwjgl_opengl321.so", "liblwjgl_stb321.so",
    "liblwjgl331.so", "liblwjgl_opengl331.so", "liblwjgl_stb331.so",
    "liblwjgl332.so", "liblwjgl_opengl332.so", "liblwjgl_stb332.so",
    "liblwjgl333.so", "liblwjgl_opengl333.so", "liblwjgl_stb333.so",
    "liblwjgl341.so", "liblwjgl_opengl341.so", "liblwjgl_stb341.so",
    "libglfw340.so", "libglfw341.so", "liblwjgl_tinyfd33.so",
    "libopenal341.so",
};
static const char *OLD_MODERN[] = {
    "libSDL3.so", "libvulkan.so.1", "liblwjgl.so", "liblwjgl_vma.so",
    "liblwjgl_opengl.so", "liblwjgl_stb.so", "libopenal.so", "libfreetype.so",
    "libshaderc.so", "libspirv-cross.so", "libjnidispatch.so", "libGL.so.1",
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
static const char *SHARED3[][2] = {
    {"libGL.so.1", "libGL.so.1"},
    {"libopenal.so", "libopenal.so"},
    {"libjnidispatch.so", "libjnidispatch.so"},
};
static const char *GLFW_316[][2] = {
    {"liblwjgl316.so", "liblwjgl.so"},
    {"liblwjgl_opengl316.so", "liblwjgl_opengl.so"},
    {"liblwjgl_stb316.so", "liblwjgl_stb.so"},
    {"libglfw322.so", "libglfw.so"},
};
static const char *GLFW_321[][2] = {
    {"liblwjgl321.so", "liblwjgl.so"},
    {"liblwjgl_opengl321.so", "liblwjgl_opengl.so"},
    {"liblwjgl_stb321.so", "liblwjgl_stb.so"},
    {"libglfw322.so", "libglfw.so"},
};
static const char *GLFW_331[][2] = {
    {"liblwjgl331.so", "liblwjgl.so"},
    {"liblwjgl_opengl331.so", "liblwjgl_opengl.so"},
    {"liblwjgl_stb331.so", "liblwjgl_stb.so"},
    {"libglfw340.so", "libglfw.so"},
    {"liblwjgl_tinyfd33.so", "liblwjgl_tinyfd.so"},
};
static const char *GLFW_332[][2] = {
    {"liblwjgl332.so", "liblwjgl.so"},
    {"liblwjgl_opengl332.so", "liblwjgl_opengl.so"},
    {"liblwjgl_stb332.so", "liblwjgl_stb.so"},
    {"libglfw340.so", "libglfw.so"},
    {"liblwjgl_tinyfd33.so", "liblwjgl_tinyfd.so"},
    {"libfreetype.so", "libfreetype.so"},
};
static const char *GLFW_333[][2] = {
    {"liblwjgl333.so", "liblwjgl.so"},
    {"liblwjgl_opengl333.so", "liblwjgl_opengl.so"},
    {"liblwjgl_stb333.so", "liblwjgl_stb.so"},
    {"libglfw340.so", "libglfw.so"},
    {"liblwjgl_tinyfd33.so", "liblwjgl_tinyfd.so"},
    {"libfreetype.so", "libfreetype.so"},
};
static const char *GLFW_341[][2] = {
    {"liblwjgl341.so", "liblwjgl.so"},
    {"liblwjgl_opengl341.so", "liblwjgl_opengl.so"},
    {"liblwjgl_stb341.so", "liblwjgl_stb.so"},
    {"libglfw341.so", "libglfw.so"},
    {"liblwjgl_tinyfd33.so", "liblwjgl_tinyfd.so"},
    {"libfreetype.so", "libfreetype.so"},
    {"libopenal341.so", "libopenal.so"},
};
static const char *GLFW_341_SHARED[][2] = {
    {"libGL.so.1", "libGL.so.1"},
    {"libjnidispatch.so", "libjnidispatch.so"},
};
static const char *GLFW_341_VULKAN[][2] = {
    {"libvulkan.so.1", "libvulkan.so.1"},
    {"liblwjgl_vma.so", "liblwjgl_vma.so"},
    {"libshaderc.so", "libshaderc.so"},
    {"libspirv-cross.so", "libspirv-cross.so"},
};
static const char *LWJGL2_NAMES[] = {
    "liblwjgl2.so", "tessel-lwjgl2-compat.jar",
};
static const char *LWJGL2_PAIRS[][2] = {
    {"liblwjgl2.so", "liblwjgl64.so"},
    {"liblwjgl2.so", "liblwjgl.so"},
    {"tessel-lwjgl2-compat.jar", "tessel-lwjgl2-compat.jar"},
    {"libopenal.so", "libopenal.so"},
    {"libjnidispatch.so", "libjnidispatch.so"},
};

static void mkdir_p(const char *p) {
    char b[320]; snprintf(b, sizeof(b), "%s", p);
    for (char *q = b + 1; *q; q++) if (*q == '/') { *q = 0; mkdir(b, 0755); *q = '/'; }
    mkdir(b, 0755);
}
static void write_file(const char *p, const char *s) {
    FILE *f = fopen(p, "wb"); assert(f); fputs(s, f); fclose(f);
}
static bool file_is(const char *p, const char *s) {
    FILE *f = fopen(p, "rb"); if (!f) return false;
    char b[128] = {0}; size_t n = fread(b, 1, sizeof(b) - 1, f); fclose(f);
    b[n] = 0; return strcmp(b, s) == 0;
}
static bool path_exists(const char *p) {
    struct stat st;
    return stat(p, &st) == 0;
}
static void assert_mapping(const char *base, const char *rel_dir,
                           const char *pairs[][2], size_t count) {
    for (size_t i = 0; i < count; i++) {
        char p[560];
        snprintf(p, sizeof(p), "%s%s/%s", base, rel_dir, pairs[i][1]);
        assert(file_is(p, pairs[i][0]));
        struct stat st;
        assert(stat(p, &st) == 0 && (st.st_mode & 0111) != 0);
    }
}
static void write_named(const char *dir, const char *name) {
    char p[520];
    snprintf(p, sizeof(p), "%s/%s", dir, name);
    write_file(p, name);
}

int main(void) {
    char root_tmpl[] = "/tmp/tessel_natives_sync_test_XXXXXX";
    char *root = mkdtemp(root_tmpl);
    assert(root);
    char src[320], dst[320], p[520];
    snprintf(src, sizeof(src), "%s/old_src", root);
    snprintf(dst, sizeof(dst), "%s/old_dst", root);
    mkdir_p(src);
    for (size_t i = 0; i < sizeof(OLD_NAMES)/sizeof(OLD_NAMES[0]); i++)
        write_named(src, OLD_NAMES[i]);
    char err[192] = "";

    // Old tree (no experimental assets): existing modern + legacy sync works
    // exactly as before and creates no experimental directories.
    assert(natives_sync_bundle(src, dst, "1.05", err, sizeof(err)) == 1);
    for (size_t i = 0; i < sizeof(OLD_MODERN)/sizeof(OLD_MODERN[0]); i++) {
        snprintf(p, sizeof(p), "%s/%s", dst, OLD_MODERN[i]);
        assert(file_is(p, OLD_MODERN[i]));
    }
    assert_mapping(dst, "-lwjgl/3.2.2", LEGACY_PAIRS,
                   sizeof(LEGACY_PAIRS)/sizeof(LEGACY_PAIRS[0]));
    snprintf(p, sizeof(p), "%s-lwjgl/3.1.6", dst); assert(!path_exists(p));
    snprintf(p, sizeof(p), "%s-lwjgl/3.3.1", dst); assert(!path_exists(p));
    snprintf(p, sizeof(p), "%s-lwjgl/3.4.1", dst); assert(!path_exists(p));
    snprintf(p, sizeof(p), "%s-lwjgl/2.9.x", dst); assert(!path_exists(p));
    char missing[64] = "";
    assert(natives_set_ready(dst, MC_NATIVE_MODERN_SDL, missing, sizeof(missing)));
    assert(natives_set_ready(dst, MC_NATIVE_LEGACY_322, missing, sizeof(missing)));
    assert(!natives_set_ready(dst, MC_NATIVE_GLFW_333, missing, sizeof(missing)));
    assert(strcmp(missing, "liblwjgl.so") == 0);
    assert(!natives_set_ready(dst, MC_NATIVE_GLFW_341, missing, sizeof(missing)));
    assert(strcmp(missing, "liblwjgl.so") == 0);
    assert(!natives_set_ready(dst, MC_NATIVE_LWJGL2, missing, sizeof(missing)));
    assert(strcmp(missing, "liblwjgl64.so") == 0);
    assert(!natives_set_ready(dst, MC_NATIVE_UNSUPPORTED_GLFW, missing, sizeof(missing)));

    // Same version and all files present with matching content: skip.
    assert(natives_sync_bundle(src, dst, "1.05", err, sizeof(err)) == 0);

    // Same-version content mismatch in a required modern PRX is repaired.
    snprintf(p, sizeof(p), "%s/libSDL3.so", dst);
    write_file(p, "libSDL3.sX"); // same size, different content
    assert(natives_sync_bundle(src, dst, "1.05", err, sizeof(err)) == 1);
    assert(file_is(p, "libSDL3.so"));
    assert(natives_sync_bundle(src, dst, "1.05", err, sizeof(err)) == 0);

    // Same-version content mismatch in the required legacy 3.2.2 GLFW shim is
    // also repaired, not skipped by the version stamp.
    char legacy_glfw[520];
    snprintf(legacy_glfw, sizeof(legacy_glfw), "%s-lwjgl/3.2.2/libglfw.so", dst);
    write_file(legacy_glfw, "libglfw322.sX"); // same size, different content
    assert(natives_sync_bundle(src, dst, "1.05", err, sizeof(err)) == 1);
    assert(file_is(legacy_glfw, "libglfw322.so"));
    assert(natives_sync_bundle(src, dst, "1.05", err, sizeof(err)) == 0);

    // Missing modern and legacy files are repaired on the same version while
    // matching sets are left untouched.
    snprintf(p, sizeof(p), "%s/libSDL3.so", dst);
    remove(p);
    snprintf(p, sizeof(p), "%s-lwjgl/3.2.2/libGL.so.1", dst);
    remove(p);
    assert(natives_sync_bundle(src, dst, "1.05", err, sizeof(err)) == 1);
    snprintf(p, sizeof(p), "%s/libSDL3.so", dst);
    assert(file_is(p, "libSDL3.so"));
    snprintf(p, sizeof(p), "%s-lwjgl/3.2.2/libGL.so.1", dst);
    assert(file_is(p, "libGL.so.1"));
    assert(natives_sync_bundle(src, dst, "1.05", err, sizeof(err)) == 0);

    // Missing optional files/directories are preserved when no new assets are
    // staged; user-supplied files in an optional family directory stay intact.
    snprintf(p, sizeof(p), "%s-lwjgl/3.3.1", dst); mkdir_p(p);
    char userfile[520];
    snprintf(userfile, sizeof(userfile), "%s-lwjgl/3.3.1/liblwjgl.so", dst);
    write_file(userfile, "user-native");
    snprintf(p, sizeof(p), "%s-lwjgl/3.3.1/user-extra.txt", dst);
    write_file(p, "keep");
    char user_extra[520]; snprintf(user_extra, sizeof(user_extra), "%s", p);
    assert(natives_sync_bundle(src, dst, "1.06", err, sizeof(err)) == 1);
    assert(file_is(userfile, "user-native"));
    assert(file_is(user_extra, "keep"));

    // Partial optional set (some probes present) fails loudly without copying
    // anything or writing the stamp.
    char psrc[320], pdst[320];
    snprintf(psrc, sizeof(psrc), "%s/partial_src", root);
    snprintf(pdst, sizeof(pdst), "%s/partial_dst", root);
    mkdir_p(psrc);
    for (size_t i = 0; i < sizeof(OLD_NAMES)/sizeof(OLD_NAMES[0]); i++)
        write_named(psrc, OLD_NAMES[i]);
    write_named(psrc, "liblwjgl331.so"); // missing opengl331/stb331
    assert(natives_sync_bundle(psrc, pdst, "1.00", err, sizeof(err)) == -1);
    assert(strstr(err, "bundled native missing") != NULL);
    assert(strstr(err, "331") != NULL);
    snprintf(p, sizeof(p), "%s/libSDL3.so", pdst);
    assert(!path_exists(p));
    snprintf(p, sizeof(p), "%s/.tessel_natives_version", pdst);
    assert(!path_exists(p));

    // Partial LWJGL 2 set (probe asset present, compat jar missing) fails
    // loudly without copying or writing the stamp; adding the jar succeeds.
    {
        char l2src[320], l2dst[320];
        snprintf(l2src, sizeof(l2src), "%s/partial_l2_src", root);
        snprintf(l2dst, sizeof(l2dst), "%s/partial_l2_dst", root);
        mkdir_p(l2src);
        for (size_t i = 0; i < sizeof(OLD_NAMES) / sizeof(OLD_NAMES[0]); i++)
            write_named(l2src, OLD_NAMES[i]);
        write_named(l2src, "liblwjgl2.so");
        assert(natives_sync_bundle(l2src, l2dst, "1.00", err, sizeof(err)) == -1);
        assert(strstr(err, "bundled native missing") != NULL);
        assert(strstr(err, "tessel-lwjgl2-compat.jar") != NULL);
        snprintf(p, sizeof(p), "%s-lwjgl/2.9.x", l2dst);
        assert(!path_exists(p));
        snprintf(p, sizeof(p), "%s/.tessel_natives_version", l2dst);
        assert(!path_exists(p));
        write_named(l2src, "tessel-lwjgl2-compat.jar");
        assert(natives_sync_bundle(l2src, l2dst, "1.00", err, sizeof(err)) == 1);
        assert_mapping(l2dst, "-lwjgl/2.9.x", LWJGL2_PAIRS,
                       sizeof(LWJGL2_PAIRS) / sizeof(LWJGL2_PAIRS[0]));
        assert(natives_set_ready(l2dst, MC_NATIVE_LWJGL2, missing,
                                 sizeof(missing)));
        assert(natives_sync_bundle(l2src, l2dst, "1.00", err, sizeof(err)) == 0);
    }

    // All probes present but a shared asset missing also fails loudly.
    write_named(psrc, "liblwjgl_opengl331.so");
    write_named(psrc, "liblwjgl_stb331.so");
    assert(natives_sync_bundle(psrc, pdst, "1.00", err, sizeof(err)) == -1);
    assert(strstr(err, "bundled native missing") != NULL);
    assert(strstr(err, "libglfw340.so") != NULL);

    // Partial GLFW 3.4.1 set (some probes present) fails loudly without
    // copying anything or writing the stamp; complete probes with a missing
    // shared asset also fails loudly and names it.
    {
        char p341src[320], p341dst[320];
        snprintf(p341src, sizeof(p341src), "%s/partial341_src", root);
        snprintf(p341dst, sizeof(p341dst), "%s/partial341_dst", root);
        mkdir_p(p341src);
        for (size_t i = 0; i < sizeof(OLD_NAMES)/sizeof(OLD_NAMES[0]); i++)
            write_named(p341src, OLD_NAMES[i]);
        write_named(p341src, "liblwjgl341.so");
        assert(natives_sync_bundle(p341src, p341dst, "1.00", err, sizeof(err)) == -1);
        assert(strstr(err, "bundled native missing") != NULL);
        assert(strstr(err, "341") != NULL);
        snprintf(p, sizeof(p), "%s/libSDL3.so", p341dst);
        assert(!path_exists(p));
        snprintf(p, sizeof(p), "%s/.tessel_natives_version", p341dst);
        assert(!path_exists(p));
        write_named(p341src, "liblwjgl_opengl341.so");
        write_named(p341src, "liblwjgl_stb341.so");
        assert(natives_sync_bundle(p341src, p341dst, "1.00", err, sizeof(err)) == -1);
        assert(strstr(err, "bundled native missing") != NULL);
        assert(strstr(err, "libglfw341.so") != NULL);
        snprintf(p, sizeof(p), "%s-lwjgl/3.4.1", p341dst);
        assert(!path_exists(p));
    }

    // A lone shared new asset (no complete family probes) is skipped cleanly.
    char lone_dst[320];
    snprintf(lone_dst, sizeof(lone_dst), "%s/lone_dst", root);
    char lsrc[320];
    snprintf(lsrc, sizeof(lsrc), "%s/lone_src", root);
    mkdir_p(lsrc);
    for (size_t i = 0; i < sizeof(OLD_NAMES)/sizeof(OLD_NAMES[0]); i++)
        write_named(lsrc, OLD_NAMES[i]);
    write_named(lsrc, "libglfw340.so");
    write_named(lsrc, "libglfw341.so");
    assert(natives_sync_bundle(lsrc, lone_dst, "1.00", err, sizeof(err)) == 1);
    snprintf(p, sizeof(p), "%s-lwjgl/3.3.1", lone_dst);
    assert(!path_exists(p));
    snprintf(p, sizeof(p), "%s-lwjgl/3.4.1", lone_dst);
    assert(!path_exists(p));

    // Complete new asset bundle: map all five experimental sets plus modern
    // and legacy 3.2.2.
    char fsrc[320], fdst[320];
    snprintf(fsrc, sizeof(fsrc), "%s/full_src", root);
    snprintf(fdst, sizeof(fdst), "%s/full_dst", root);
    mkdir_p(fsrc);
    for (size_t i = 0; i < sizeof(OLD_NAMES)/sizeof(OLD_NAMES[0]); i++)
        write_named(fsrc, OLD_NAMES[i]);
    for (size_t i = 0; i < sizeof(NEW_NAMES)/sizeof(NEW_NAMES[0]); i++)
        write_named(fsrc, NEW_NAMES[i]);
    for (size_t i = 0; i < sizeof(LWJGL2_NAMES)/sizeof(LWJGL2_NAMES[0]); i++)
        write_named(fsrc, LWJGL2_NAMES[i]);
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 1);
    for (size_t i = 0; i < sizeof(OLD_MODERN)/sizeof(OLD_MODERN[0]); i++) {
        snprintf(p, sizeof(p), "%s/%s", fdst, OLD_MODERN[i]);
        assert(file_is(p, OLD_MODERN[i]));
    }
    assert_mapping(fdst, "-lwjgl/3.2.2", LEGACY_PAIRS,
                   sizeof(LEGACY_PAIRS)/sizeof(LEGACY_PAIRS[0]));
    assert_mapping(fdst, "-lwjgl/3.1.6", GLFW_316,
                   sizeof(GLFW_316)/sizeof(GLFW_316[0]));
    assert_mapping(fdst, "-lwjgl/3.1.6", SHARED3,
                   sizeof(SHARED3)/sizeof(SHARED3[0]));
    assert_mapping(fdst, "-lwjgl/3.2.1", GLFW_321,
                   sizeof(GLFW_321)/sizeof(GLFW_321[0]));
    assert_mapping(fdst, "-lwjgl/3.2.1", SHARED3,
                   sizeof(SHARED3)/sizeof(SHARED3[0]));
    assert_mapping(fdst, "-lwjgl/3.3.1", GLFW_331,
                   sizeof(GLFW_331)/sizeof(GLFW_331[0]));
    assert_mapping(fdst, "-lwjgl/3.3.1", SHARED3,
                   sizeof(SHARED3)/sizeof(SHARED3[0]));
    assert_mapping(fdst, "-lwjgl/3.3.2", GLFW_332,
                   sizeof(GLFW_332)/sizeof(GLFW_332[0]));
    assert_mapping(fdst, "-lwjgl/3.3.2", SHARED3,
                   sizeof(SHARED3)/sizeof(SHARED3[0]));
    assert_mapping(fdst, "-lwjgl/3.3.3", GLFW_333,
                   sizeof(GLFW_333)/sizeof(GLFW_333[0]));
    assert_mapping(fdst, "-lwjgl/3.3.3", SHARED3,
                   sizeof(SHARED3)/sizeof(SHARED3[0]));
    assert_mapping(fdst, "-lwjgl/3.4.1", GLFW_341,
                   sizeof(GLFW_341)/sizeof(GLFW_341[0]));
    assert_mapping(fdst, "-lwjgl/3.4.1", GLFW_341_SHARED,
                   sizeof(GLFW_341_SHARED)/sizeof(GLFW_341_SHARED[0]));
    assert_mapping(fdst, "-lwjgl/3.4.1", GLFW_341_VULKAN,
                   sizeof(GLFW_341_VULKAN)/sizeof(GLFW_341_VULKAN[0]));
    assert_mapping(fdst, "-lwjgl/2.9.x", LWJGL2_PAIRS,
                   sizeof(LWJGL2_PAIRS)/sizeof(LWJGL2_PAIRS[0]));
    const McNativePlan supported_plans[] = {
        MC_NATIVE_MODERN_SDL, MC_NATIVE_LEGACY_322, MC_NATIVE_GLFW_316,
        MC_NATIVE_GLFW_321, MC_NATIVE_GLFW_331, MC_NATIVE_GLFW_332,
        MC_NATIVE_GLFW_333, MC_NATIVE_GLFW_341, MC_NATIVE_LWJGL2,
    };
    for (size_t i = 0; i < sizeof(supported_plans)/sizeof(supported_plans[0]); i++)
        assert(natives_set_ready(fdst, supported_plans[i], missing, sizeof(missing)));

    // Same version + all mapped files (including optional sets) present: skip.
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 0);
    // A stale optional PRX with the same size but different content (e.g. a
    // hotfixed 3.1.6 core in a rebuilt package with the same version stamp)
    // is detected and repaired.
    snprintf(p, sizeof(p), "%s-lwjgl/3.1.6/liblwjgl.so", fdst);
    write_file(p, "liblwjgl316.sX");
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 1);
    assert(file_is(p, "liblwjgl316.so"));
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 0);
    // A stale GLFW 3.4.1 core PRX is also detected and repaired on the same
    // version.
    snprintf(p, sizeof(p), "%s-lwjgl/3.4.1/liblwjgl.so", fdst);
    write_file(p, "liblwjgl341.sX");
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 1);
    assert(file_is(p, "liblwjgl341.so"));
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 0);
    // Shared Vulkan/VMA/shaderc/spirv-cross mappings in the 3.4.1 set are also
    // content-verified and repaired on the same version.
    snprintf(p, sizeof(p), "%s-lwjgl/3.4.1/libspirv-cross.so", fdst);
    write_file(p, "libspirv-cross.sX");
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 1);
    assert(file_is(p, "libspirv-cross.so"));
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 0);
    // Same-version stale/tampered LWJGL 2 PRX and compat jar are detected and
    // repaired in the additive 2.9.x set.
    snprintf(p, sizeof(p), "%s-lwjgl/2.9.x/liblwjgl64.so", fdst);
    write_file(p, "liblwjgl2.sX");
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 1);
    assert(file_is(p, "liblwjgl2.so"));
    snprintf(p, sizeof(p), "%s-lwjgl/2.9.x/tessel-lwjgl2-compat.jar", fdst);
    write_file(p, "tessel-lwjgl2-compat.jaX");
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 1);
    assert(file_is(p, "tessel-lwjgl2-compat.jar"));
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 0);
    // A stale shared PRX with the same size but different content (e.g. a
    // rebuilt high-priority libopenal.so in a same-version package) is
    // detected and repaired in both required and experimental sets.
    char modern_openal[520], legacy_openal[520], glfw_openal[520];
    char glfw341_openal[520];
    snprintf(modern_openal, sizeof(modern_openal), "%s/libopenal.so", fdst);
    snprintf(legacy_openal, sizeof(legacy_openal), "%s-lwjgl/3.2.2/libopenal.so", fdst);
    snprintf(glfw_openal, sizeof(glfw_openal), "%s-lwjgl/3.3.1/libopenal.so", fdst);
    snprintf(glfw341_openal, sizeof(glfw341_openal), "%s-lwjgl/3.4.1/libopenal.so", fdst);
    write_file(modern_openal, "libopenal.sX");
    write_file(legacy_openal, "libopenal.sY");
    write_file(glfw_openal, "libopenal.sZ");
    write_file(glfw341_openal, "libopenal.sW");
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 1);
    assert(file_is(modern_openal, "libopenal.so"));
    assert(file_is(legacy_openal, "libopenal.so"));
    assert(file_is(glfw_openal, "libopenal.so"));
    assert(file_is(glfw341_openal, "libopenal341.so"));
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 0);
    // Large required modern and legacy PRXs are also content-verified on the
    // same version, so stale copies are replaced rather than stamp-skipped.
    snprintf(p, sizeof(p), "%s/libSDL3.so", fdst);
    write_file(p, "libSDL3.sX"); // same size, different content
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 1);
    assert(file_is(p, "libSDL3.so"));
    snprintf(p, sizeof(p), "%s-lwjgl/3.2.2/liblwjgl.so", fdst);
    write_file(p, "liblwjgl322.sX"); // same size, different content
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 1);
    assert(file_is(p, "liblwjgl322.so"));
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 0);

    // Extra user files inside a family directory are preserved while mapped
    // optional files are repaired.
    snprintf(p, sizeof(p), "%s-lwjgl/3.3.3/user-extra.txt", fdst);
    write_file(p, "keep-gfx");
    char keep_extra[520];
    snprintf(keep_extra, sizeof(keep_extra), "%s", p);
    snprintf(p, sizeof(p), "%s-lwjgl/3.3.3/libfreetype.so", fdst);
    remove(p);
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 1);
    assert(file_is(p, "libfreetype.so"));
    assert(file_is(keep_extra, "keep-gfx"));
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 0);

    // Missing mapped GLFW 3.4.1 file makes readiness fail with its basename
    // and is repaired by the same-version sync.
    snprintf(p, sizeof(p), "%s-lwjgl/3.4.1/liblwjgl_tinyfd.so", fdst);
    remove(p);
    assert(!natives_set_ready(fdst, MC_NATIVE_GLFW_341, missing, sizeof(missing)));
    assert(strcmp(missing, "liblwjgl_tinyfd.so") == 0);
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 1);
    assert(file_is(p, "liblwjgl_tinyfd33.so"));
    assert(natives_set_ready(fdst, MC_NATIVE_GLFW_341, missing, sizeof(missing)));
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 0);

    // Missing legacy file and stale modern file are both repaired.
    char modern_edit[520], legacy_edit[520];
    snprintf(modern_edit, sizeof(modern_edit), "%s/libSDL3.so", fdst);
    write_file(modern_edit, "modern-local");
    snprintf(legacy_edit, sizeof(legacy_edit), "%s-lwjgl/3.2.2/liblwjgl.so", fdst);
    write_file(legacy_edit, "legacy-local");
    snprintf(p, sizeof(p), "%s-lwjgl/3.2.2/libGL.so.1", fdst);
    remove(p);
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 1);
    assert(file_is(p, "libGL.so.1"));
    assert(file_is(modern_edit, "libSDL3.so"));
    assert(file_is(legacy_edit, "liblwjgl322.so"));
    assert(natives_sync_bundle(fsrc, fdst, "1.00", err, sizeof(err)) == 0);
    // New package version recopies active sets (existing behavior).
    assert(natives_sync_bundle(fsrc, fdst, "1.01", err, sizeof(err)) == 1);
    assert(file_is(modern_edit, "libSDL3.so"));
    assert(file_is(legacy_edit, "liblwjgl322.so"));
    assert(file_is(keep_extra, "keep-gfx"));

    // Build-fingerprint fast path (production API): the stamp records the
    // package id and destination sizes, so steady-state sync skips content
    // reads; a new package id, missing file, or changed size falls back to
    // verification and repair.
    {
        char mdst[320];
        snprintf(mdst, sizeof(mdst), "%s/manifest_dst", root);
        assert(natives_sync_bundle_ex(fsrc, mdst, "1.00", "pkgA", err,
                                      sizeof(err)) == 1);
        assert(natives_sync_bundle_ex(fsrc, mdst, "1.00", "pkgA", err,
                                      sizeof(err)) == 0);
        // Same-size destination content change is intentionally only caught
        // by a package-id change/full verification; a size change triggers it.
        snprintf(p, sizeof(p), "%s-lwjgl/3.4.1/liblwjgl.so", mdst);
        assert(file_is(p, "liblwjgl341.so"));
        write_file(p, "short");
        assert(natives_sync_bundle_ex(fsrc, mdst, "1.00", "pkgA", err,
                                      sizeof(err)) == 1);
        assert(file_is(p, "liblwjgl341.so"));
        assert(natives_sync_bundle_ex(fsrc, mdst, "1.00", "pkgA", err,
                                      sizeof(err)) == 0);
        // Missing destination file breaks fast path and is repaired.
        remove(p);
        assert(natives_sync_bundle_ex(fsrc, mdst, "1.00", "pkgA", err,
                                      sizeof(err)) == 1);
        assert(file_is(p, "liblwjgl341.so"));
        // New package id rewrites the stamp even when content already matches.
        assert(natives_sync_bundle_ex(fsrc, mdst, "1.00", "pkgB", err,
                                      sizeof(err)) == 0);
        assert(natives_sync_bundle_ex(fsrc, mdst, "1.00", "pkgB", err,
                                      sizeof(err)) == 0);
        // Same-size source change with a new package id (hotfix) is repaired.
        char msrc[320];
        snprintf(msrc, sizeof(msrc), "%s/libSDL3.so", fsrc);
        write_file(msrc, "libSDL3.sX");
        snprintf(p, sizeof(p), "%s/libSDL3.so", mdst);
        assert(natives_sync_bundle_ex(fsrc, mdst, "1.00", "pkgC", err,
                                      sizeof(err)) == 1);
        assert(file_is(p, "libSDL3.sX"));
        write_named(fsrc, "libSDL3.so");
    }

    // Invalid inputs and overlong paths fail cleanly.
    char e2[192] = "";
    assert(natives_sync_bundle(NULL, fdst, "1.07", e2, sizeof(e2)) == -1);
    assert(natives_sync_bundle(fsrc, NULL, "1.07", e2, sizeof(e2)) == -1);
    assert(natives_sync_bundle(fsrc, fdst, "", e2, sizeof(e2)) == -1);
    char long_src[700];
    memset(long_src, 'a', sizeof(long_src) - 1);
    long_src[sizeof(long_src) - 1] = '\0';
    assert(natives_sync_bundle(long_src, fdst, "1.09", e2, sizeof(e2)) == -1);
    assert(e2[0] != '\0');

    // Missing required source is an error and reports the missing file.
    snprintf(p, sizeof(p), "%s/libGL.so.1", fsrc); remove(p);
    assert(natives_sync_bundle(fsrc, fdst, "1.08", err, sizeof(err)) == -1);
    assert(strstr(err, "bundled native missing") != NULL);
    assert(strstr(err, "libGL.so.1") != NULL);

    char cmd[400];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", root);
    assert(system(cmd) == 0);
    printf("natives_sync_test OK\n");
    return 0;
}
