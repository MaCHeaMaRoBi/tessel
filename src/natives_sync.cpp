#include "natives_sync.h"
#include "fs_util.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

struct NativeFileMap {
    const char *src;
    const char *dst;
    bool probe; // set-specific asset used to detect an optional set's presence
};

static const NativeFileMap MODERN_FILES[] = {
    {"libSDL3.so", "libSDL3.so", false},
    {"libvulkan.so.1", "libvulkan.so.1", false},
    {"liblwjgl.so", "liblwjgl.so", false},
    {"liblwjgl_vma.so", "liblwjgl_vma.so", false},
    {"liblwjgl_opengl.so", "liblwjgl_opengl.so", false},
    {"liblwjgl_stb.so", "liblwjgl_stb.so", false},
    {"libopenal.so", "libopenal.so", false},
    {"libfreetype.so", "libfreetype.so", false},
    {"libshaderc.so", "libshaderc.so", false},
    {"libspirv-cross.so", "libspirv-cross.so", false},
    {"libjnidispatch.so", "libjnidispatch.so", false},
    {"libGL.so.1", "libGL.so.1", false},
};

// Legacy LWJGL 3.2.2 (Minecraft 1.16.5 era) native set. Same source assets
// copied under matching library names into a separate directory selected by
// the launcher from the version JSON.
static const NativeFileMap LEGACY_322_FILES[] = {
    {"liblwjgl322.so", "liblwjgl.so", false},
    {"liblwjgl_opengl322.so", "liblwjgl_opengl.so", false},
    {"liblwjgl_stb322.so", "liblwjgl_stb.so", false},
    {"liblwjgl_tinyfd322.so", "liblwjgl_tinyfd.so", false},
    {"libglfw322.so", "libglfw.so", false},
    {"libGL.so.1", "libGL.so.1", false},
    {"libopenal.so", "libopenal.so", false},
    {"libjnidispatch.so", "libjnidispatch.so", false},
};

// Experimental GLFW families. Probe entries are the version-specific core
// assets; shared assets (glfw shim, GL/OpenAL/JNA, freetype) do not make a set
// look present on an older tree that only has the modern/3.2.2 assets staged.
static const NativeFileMap GLFW_316_FILES[] = {
    {"liblwjgl316.so", "liblwjgl.so", true},
    {"liblwjgl_opengl316.so", "liblwjgl_opengl.so", true},
    {"liblwjgl_stb316.so", "liblwjgl_stb.so", true},
    {"libglfw322.so", "libglfw.so", false},
    {"libGL.so.1", "libGL.so.1", false},
    {"libopenal.so", "libopenal.so", false},
    {"libjnidispatch.so", "libjnidispatch.so", false},
};

static const NativeFileMap GLFW_321_FILES[] = {
    {"liblwjgl321.so", "liblwjgl.so", true},
    {"liblwjgl_opengl321.so", "liblwjgl_opengl.so", true},
    {"liblwjgl_stb321.so", "liblwjgl_stb.so", true},
    {"libglfw322.so", "libglfw.so", false},
    {"libGL.so.1", "libGL.so.1", false},
    {"libopenal.so", "libopenal.so", false},
    {"libjnidispatch.so", "libjnidispatch.so", false},
};

static const NativeFileMap GLFW_331_FILES[] = {
    {"liblwjgl331.so", "liblwjgl.so", true},
    {"liblwjgl_opengl331.so", "liblwjgl_opengl.so", true},
    {"liblwjgl_stb331.so", "liblwjgl_stb.so", true},
    {"libglfw340.so", "libglfw.so", false},
    {"liblwjgl_tinyfd33.so", "liblwjgl_tinyfd.so", false},
    {"libGL.so.1", "libGL.so.1", false},
    {"libopenal.so", "libopenal.so", false},
    {"libjnidispatch.so", "libjnidispatch.so", false},
};

static const NativeFileMap GLFW_332_FILES[] = {
    {"liblwjgl332.so", "liblwjgl.so", true},
    {"liblwjgl_opengl332.so", "liblwjgl_opengl.so", true},
    {"liblwjgl_stb332.so", "liblwjgl_stb.so", true},
    {"libglfw340.so", "libglfw.so", false},
    {"liblwjgl_tinyfd33.so", "liblwjgl_tinyfd.so", false},
    {"libfreetype.so", "libfreetype.so", false},
    {"libGL.so.1", "libGL.so.1", false},
    {"libopenal.so", "libopenal.so", false},
    {"libjnidispatch.so", "libjnidispatch.so", false},
};

static const NativeFileMap GLFW_333_FILES[] = {
    {"liblwjgl333.so", "liblwjgl.so", true},
    {"liblwjgl_opengl333.so", "liblwjgl_opengl.so", true},
    {"liblwjgl_stb333.so", "liblwjgl_stb.so", true},
    {"libglfw340.so", "libglfw.so", false},
    {"liblwjgl_tinyfd33.so", "liblwjgl_tinyfd.so", false},
    {"libfreetype.so", "libfreetype.so", false},
    {"libGL.so.1", "libGL.so.1", false},
    {"libopenal.so", "libopenal.so", false},
    {"libjnidispatch.so", "libjnidispatch.so", false},
};

// The GLFW 3.4.1 / 26.1 and 26.2 native set intentionally shares the
// already-confirmed Vulkan/VMA/shaderc/spirv-cross PRXs; 26.1 uses OpenGL
// while 26.2 uses the Vulkan backend over the same set directory.
static const NativeFileMap GLFW_341_FILES[] = {
    {"liblwjgl341.so", "liblwjgl.so", true},
    {"liblwjgl_opengl341.so", "liblwjgl_opengl.so", true},
    {"liblwjgl_stb341.so", "liblwjgl_stb.so", true},
    {"libglfw341.so", "libglfw.so", false},
    {"liblwjgl_tinyfd33.so", "liblwjgl_tinyfd.so", false},
    {"libfreetype.so", "libfreetype.so", false},
    {"libGL.so.1", "libGL.so.1", false},
    {"libopenal341.so", "libopenal.so", false},
    {"libjnidispatch.so", "libjnidispatch.so", false},
    {"libvulkan.so.1", "libvulkan.so.1", false},
    {"liblwjgl_vma.so", "liblwjgl_vma.so", false},
    {"libshaderc.so", "libshaderc.so", false},
    {"libspirv-cross.so", "libspirv-cross.so", false},
};

// Legacy LWJGL 2 (1.6.4-1.12.2) set: our owned bridge PRX is staged as
// liblwjgl2.so and copied under both LWJGL 2 Linux library names plus the
// compat classpath jar. Reuses shared OpenAL and JNA; modern SDL3 is loaded
// from /data/tessel/natives/libSDL3.so by the bridge itself.
static const NativeFileMap LWJGL2_FILES[] = {
    {"liblwjgl2.so", "liblwjgl64.so", true},
    {"liblwjgl2.so", "liblwjgl.so", false},
    {"tessel-lwjgl2-compat.jar", "tessel-lwjgl2-compat.jar", true},
    {"libopenal.so", "libopenal.so", false},
    {"libjnidispatch.so", "libjnidispatch.so", false},
};

struct NativeSet {
    McNativePlan plan;
    bool required;
    const NativeFileMap *files;
    int n_files;
};

#define FILE_COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
static const NativeSet NATIVE_SETS[] = {
    {MC_NATIVE_MODERN_SDL, true, MODERN_FILES, FILE_COUNT(MODERN_FILES)},
    {MC_NATIVE_LEGACY_322, true, LEGACY_322_FILES, FILE_COUNT(LEGACY_322_FILES)},
    {MC_NATIVE_GLFW_316, false, GLFW_316_FILES, FILE_COUNT(GLFW_316_FILES)},
    {MC_NATIVE_GLFW_321, false, GLFW_321_FILES, FILE_COUNT(GLFW_321_FILES)},
    {MC_NATIVE_GLFW_331, false, GLFW_331_FILES, FILE_COUNT(GLFW_331_FILES)},
    {MC_NATIVE_GLFW_332, false, GLFW_332_FILES, FILE_COUNT(GLFW_332_FILES)},
    {MC_NATIVE_GLFW_333, false, GLFW_333_FILES, FILE_COUNT(GLFW_333_FILES)},
    {MC_NATIVE_GLFW_341, false, GLFW_341_FILES, FILE_COUNT(GLFW_341_FILES)},
    {MC_NATIVE_LWJGL2, false, LWJGL2_FILES, FILE_COUNT(LWJGL2_FILES)},
};
#undef FILE_COUNT

// Fixed per-set working arrays in natives_sync_bundle() must stay at least as
// large as NATIVE_SETS. Keep headroom for future native families.
static const int kNativeSetCapacity = 16;
static_assert(sizeof(NATIVE_SETS) / sizeof(NATIVE_SETS[0]) <=
                  (size_t)kNativeSetCapacity,
              "bump kNativeSetCapacity in natives_sync.cpp");

static const NativeSet *set_for_plan(McNativePlan plan) {
    for (size_t i = 0; i < sizeof(NATIVE_SETS) / sizeof(NATIVE_SETS[0]); i++)
        if (NATIVE_SETS[i].plan == plan) return &NATIVE_SETS[i];
    return NULL;
}

static void set_err(char *err, size_t err_sz, const char *msg) {
    if (err && err_sz) snprintf(err, err_sz, "%s", msg);
}

static void set_missing_source_err(char *err, size_t err_sz, const char *src) {
    char msg[192];
    snprintf(msg, sizeof(msg), "bundled native missing: %.150s", src);
    set_err(err, err_sz, msg);
}

static bool read_stamp(const char *path, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return false;
    out[0] = '\0';
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char buf[128];
    bool got = fgets(buf, sizeof(buf), f) != NULL;
    fclose(f);
    if (!got) return false;
    size_t n = strlen(buf);
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r' ||
                     buf[n - 1] == ' ' || buf[n - 1] == '\t'))
        buf[--n] = '\0';
    if (n == 0) return false;
    snprintf(out, out_sz, "%s", buf);
    return out[0] != '\0';
}

static bool copy_file(const char *src, const char *dst, char *err, size_t err_sz) {
    char tmp[560];
    FILE *in = fopen(src, "rb");
    if (!in) {
        set_missing_source_err(err, err_sz, src);
        return false;
    }
    int ofd = tessel_open_atomic_temp(dst, tmp, sizeof(tmp), 0755);
    if (ofd < 0) {
        fclose(in);
        set_err(err, err_sz, "could not write /data/tessel/natives (storage full?)");
        return false;
    }
    FILE *out = fdopen(ofd, "wb");
    if (!out) {
        close(ofd);
        unlink(tmp);
        fclose(in);
        set_err(err, err_sz, "could not write /data/tessel/natives (storage full?)");
        return false;
    }
    bool ok = true;
    char buf[64 * 1024];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) { ok = false; break; }
    }
    if (ferror(in)) ok = false;
    if (fflush(out) != 0) ok = false;
    if (fclose(out) != 0) ok = false;
    fclose(in);
    if (!ok || rename(tmp, dst) != 0) {
        unlink(tmp);
        set_err(err, err_sz, "failed writing a native library; storage full?");
        return false;
    }
    return true;
}

static bool mkdir_ok(const char *path) {
    if (mkdir(path, 0755) == 0 || errno == EEXIST) return true;
    return false;
}

// Creates the parent and target directory for a native set directory path.
static bool ensure_set_dir(const char *dir, char *err, size_t err_sz) {
    char parent[512];
    int n = snprintf(parent, sizeof(parent), "%s", dir);
    if (n < 0 || (size_t)n >= sizeof(parent)) {
        set_err(err, err_sz, "native destination path too long");
        return false;
    }
    char *slash = strrchr(parent, '/');
    if (slash && slash != parent) {
        *slash = '\0';
        if (!mkdir_ok(parent)) {
            char msg[160];
            snprintf(msg, sizeof(msg), "could not create %.120s", parent);
            set_err(err, err_sz, msg);
            return false;
        }
    }
    if (!mkdir_ok(dir)) {
        char msg[160];
        snprintf(msg, sizeof(msg), "could not create %.120s", dir);
        set_err(err, err_sz, msg);
        return false;
    }
    return true;
}

static bool dest_file_present(const char *dir, const char *name) {
    char path[512];
    if (snprintf(path, sizeof(path), "%s/%s", dir, name) >= (int)sizeof(path))
        return false;
    return tessel_is_regular(path);
}

// Every native set is verified by size and direct content compare on a
// same-version sync too, so a same-version package reinstall replaces stale
// installed PRXs in required and optional sets alike (for example a rebuilt
// libSDL3, libglfw, or libfreetype hotfix shipped without bumping the package
// version). Direct compare avoids computing two software SHA-1 digests for
// every ~100 MiB of native libraries on the slow PS4 CPU.
static bool same_file_content(const char *src, const char *dst) {
    long long ss = 0, ds = 0;
    if (!tessel_file_size(src, &ss) || !tessel_file_size(dst, &ds)) return false;
    if (ss != ds) return false;
    FILE *a = fopen(src, "rb");
    if (!a) return false;
    FILE *b = fopen(dst, "rb");
    if (!b) {
        fclose(a);
        return false;
    }
    char ba[64 * 1024], bb[64 * 1024];
    bool same = true;
    for (;;) {
        size_t na = fread(ba, 1, sizeof(ba), a);
        size_t nb = fread(bb, 1, sizeof(bb), b);
        if (na != nb || (na && memcmp(ba, bb, na) != 0)) {
            same = false;
            break;
        }
        if (na == 0) {
            same = ferror(a) == 0 && ferror(b) == 0;
            break;
        }
    }
    fclose(a);
    fclose(b);
    return same;
}

static bool set_file_path(const NativeSet *set, const NativeFileMap *file,
                          const char *dst_dir, char *out, size_t out_sz) {
    char set_dir[512];
    if (!mc_native_plan_dir(set->plan, dst_dir, set_dir, sizeof(set_dir)))
        return false;
    int n = snprintf(out, out_sz, "%s/%s", set_dir, file->dst);
    return n > 0 && (size_t)n < out_sz;
}

static bool read_text_file(const char *path, std::string &out, size_t max_len) {
    out.clear();
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char buf[4096];
    bool ok = true;
    for (;;) {
        size_t n = fread(buf, 1, sizeof(buf), f);
        if (n) out.append(buf, n);
        if (out.size() > max_len) {
            ok = false;
            break;
        }
        if (n < sizeof(buf)) {
            if (ferror(f)) ok = false;
            break;
        }
    }
    fclose(f);
    return ok;
}

// Fast steady-state path: the package build embeds a fingerprint of all
// bundled native assets in the launcher. A matching stamp (version + package
// id + destination file sizes) proves the installed native sets already came
// from this exact package build without reading ~300 MiB of PRXs every launch.
// A rebuilt same-version package gets a new package id and falls back to full
// content verification, so stale-PRX hotfix repair is preserved.
static bool manifest_fast_path(const char *stamp_path, const char *version,
                               const char *package_id, const char *dst_dir,
                               const int *state, int n_sets) {
    std::string body;
    if (!read_text_file(stamp_path, body, 65536)) return false;
    size_t nl = body.find('\n');
    if (nl == std::string::npos) return false;
    if (body.compare(0, nl, version) != 0 || nl != strlen(version))
        return false;
    std::string pkg_line = std::string("package=") + package_id + "\n";
    if (body.compare(nl + 1, pkg_line.size(), pkg_line) != 0) return false;
    for (int i = 0; i < n_sets; i++) {
        if (state[i] <= 0) continue;
        const NativeSet *set = &NATIVE_SETS[i];
        for (int k = 0; k < set->n_files; k++) {
            char path[512];
            if (!set_file_path(set, &set->files[k], dst_dir, path,
                               sizeof(path)))
                return false;
            long long size = 0;
            if (!tessel_file_size(path, &size)) return false;
            char line[64];
            int ln = snprintf(line, sizeof(line), "\nfile=%lld ", size);
            if (ln <= 0 || (size_t)ln >= sizeof(line)) return false;
            std::string needle(line);
            needle += path;
            needle.push_back('\n');
            if (body.find(needle) == std::string::npos) return false;
        }
    }
    return true;
}

static bool write_manifest_stamp(const char *stamp_path, const char *version,
                                 const char *package_id, const char *dst_dir,
                                 const int *state, int n_sets, char *err,
                                 size_t err_sz) {
    std::string body = std::string(version) + "\npackage=" + package_id + "\n";
    for (int i = 0; i < n_sets; i++) {
        if (state[i] <= 0) continue;
        const NativeSet *set = &NATIVE_SETS[i];
        for (int k = 0; k < set->n_files; k++) {
            char path[512];
            if (!set_file_path(set, &set->files[k], dst_dir, path,
                               sizeof(path))) {
                set_err(err, err_sz, "native destination path too long");
                return false;
            }
            long long size = 0;
            if (!tessel_file_size(path, &size)) {
                set_err(err, err_sz, "could not record native file size");
                return false;
            }
            char line[64];
            int ln = snprintf(line, sizeof(line), "file=%lld ", size);
            if (ln <= 0 || (size_t)ln >= sizeof(line)) {
                set_err(err, err_sz, "could not record native file size");
                return false;
            }
            body += line;
            body += path;
            body.push_back('\n');
        }
    }
    char stamp_tmp[560];
    int sfd = tessel_open_atomic_temp(stamp_path, stamp_tmp, sizeof(stamp_tmp),
                                      0644);
    if (sfd < 0) {
        set_err(err, err_sz, "could not write natives version stamp");
        return false;
    }
    FILE *sf = fdopen(sfd, "wb");
    if (!sf) {
        close(sfd);
        unlink(stamp_tmp);
        set_err(err, err_sz, "could not write natives version stamp");
        return false;
    }
    bool ok = fwrite(body.data(), 1, body.size(), sf) == body.size() &&
              fflush(sf) == 0;
    if (fclose(sf) != 0) ok = false;
    if (!ok || rename(stamp_tmp, stamp_path) != 0) {
        unlink(stamp_tmp);
        set_err(err, err_sz, "could not finalize natives version stamp");
        return false;
    }
    return true;
}

// Determines whether an optional set is present (all probe assets exist),
// absent (no probe assets exist), or partial (some probe assets exist).
// Active sets must have every mapped source asset present.
static int set_source_state(const NativeSet *set, const char *src_dir,
                            char *err, size_t err_sz) {
    int probes = 0;
    int present = 0;
    const char *first_missing_probe = NULL;
    for (int i = 0; i < set->n_files; i++) {
        if (!set->files[i].probe) continue;
        probes++;
        char path[512];
        if (snprintf(path, sizeof(path), "%s/%s", src_dir, set->files[i].src) >=
            (int)sizeof(path)) {
            set_err(err, err_sz, "native source path too long");
            return -1;
        }
        if (tessel_is_regular(path)) {
            present++;
        } else if (!first_missing_probe) {
            first_missing_probe = set->files[i].src;
        }
    }
    if (!set->required) {
        if (present == 0) return 0; // absent optional set: skip cleanly
        if (present < probes) {
            char path[512];
            snprintf(path, sizeof(path), "%s/%s", src_dir,
                     first_missing_probe ? first_missing_probe : "?");
            set_missing_source_err(err, err_sz, path);
            return -1;
        }
    }
    // Required set, or an optional set with all probe assets staged: every
    // mapped source asset (including shared libraries) must be present.
    for (int i = 0; i < set->n_files; i++) {
        char path[512];
        if (snprintf(path, sizeof(path), "%s/%s", src_dir, set->files[i].src) >=
            (int)sizeof(path)) {
            set_err(err, err_sz, "native source path too long");
            return -1;
        }
        if (!tessel_is_regular(path)) {
            set_missing_source_err(err, err_sz, path);
            return -1;
        }
    }
    return 1;
}

int natives_sync_bundle_ex(const char *src_dir, const char *dst_dir,
                           const char *version, const char *package_id,
                           char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!src_dir || !dst_dir || !version || !version[0]) {
        set_err(err, err_sz, "natives sync inputs missing");
        return -1;
    }
    if (!mkdir_ok(dst_dir)) {
        set_err(err, err_sz, "could not create /data/tessel/natives");
        return -1;
    }

    char stamp_path[512];
    if (snprintf(stamp_path, sizeof(stamp_path), "%s/.tessel_natives_version", dst_dir)
        >= (int)sizeof(stamp_path)) {
        set_err(err, err_sz, "natives stamp path too long");
        return -1;
    }

    const int n_sets = (int)(sizeof(NATIVE_SETS) / sizeof(NATIVE_SETS[0]));
    int state[kNativeSetCapacity];
    bool needs_copy[kNativeSetCapacity];
    if (n_sets > kNativeSetCapacity) {
        set_err(err, err_sz, "native set table too large");
        return -1;
    }
    for (int i = 0; i < n_sets; i++) state[i] = 0;
    memset(needs_copy, 0, sizeof(needs_copy));

    // Validate every active set's source assets before touching destinations.
    for (int i = 0; i < n_sets; i++) {
        int s = set_source_state(&NATIVE_SETS[i], src_dir, err, err_sz);
        if (s < 0) return -1;
        state[i] = s;
    }

    const bool use_manifest = package_id && package_id[0];
    if (use_manifest &&
        manifest_fast_path(stamp_path, version, package_id, dst_dir, state,
                           n_sets))
        return 0;

    char have[64];
    bool version_changed = !(read_stamp(stamp_path, have, sizeof(have)) &&
                             strcmp(have, version) == 0);

    bool any_copy = false;
    for (int i = 0; i < n_sets; i++) {
        if (state[i] <= 0) continue;
        char set_dir[512];
        if (!mc_native_plan_dir(NATIVE_SETS[i].plan, dst_dir, set_dir,
                                sizeof(set_dir))) {
            set_err(err, err_sz, "native destination path too long");
            return -1;
        }
        bool need = version_changed;
        if (!need) {
            const NativeSet *set = &NATIVE_SETS[i];
            for (int k = 0; k < set->n_files; k++) {
                if (!dest_file_present(set_dir, set->files[k].dst)) {
                    need = true;
                    break;
                }
                char src[512], dst[512];
                if (snprintf(src, sizeof(src), "%s/%s", src_dir,
                             set->files[k].src) >= (int)sizeof(src) ||
                    snprintf(dst, sizeof(dst), "%s/%s", set_dir,
                             set->files[k].dst) >= (int)sizeof(dst)) {
                    set_err(err, err_sz, "native path too long");
                    return -1;
                }
                if (!same_file_content(src, dst)) {
                    need = true;
                    break;
                }
            }
        }
        needs_copy[i] = need;
        if (need) any_copy = true;
    }
    if (!any_copy) {
        if (use_manifest &&
            !write_manifest_stamp(stamp_path, version, package_id, dst_dir,
                                  state, n_sets, err, err_sz))
            return -1;
        return 0;
    }

    for (int i = 0; i < n_sets; i++) {
        if (state[i] <= 0 || !needs_copy[i]) continue;
        const NativeSet *set = &NATIVE_SETS[i];
        char set_dir[512];
        if (!mc_native_plan_dir(set->plan, dst_dir, set_dir, sizeof(set_dir))) {
            set_err(err, err_sz, "native destination path too long");
            return -1;
        }
        if (!ensure_set_dir(set_dir, err, err_sz)) return -1;
        for (int k = 0; k < set->n_files; k++) {
            char src[512], dst[512];
            if (snprintf(src, sizeof(src), "%s/%s", src_dir, set->files[k].src) >=
                    (int)sizeof(src) ||
                snprintf(dst, sizeof(dst), "%s/%s", set_dir, set->files[k].dst) >=
                    (int)sizeof(dst)) {
                set_err(err, err_sz, "native path too long");
                return -1;
            }
            if (!copy_file(src, dst, err, err_sz)) return -1;
        }
    }

    if (use_manifest) {
        if (!write_manifest_stamp(stamp_path, version, package_id, dst_dir,
                                  state, n_sets, err, err_sz))
            return -1;
        return 1;
    }
    char stamp_tmp[560];
    int sfd = tessel_open_atomic_temp(stamp_path, stamp_tmp, sizeof(stamp_tmp), 0644);
    if (sfd < 0) {
        set_err(err, err_sz, "could not write natives version stamp");
        return -1;
    }
    FILE *sf = fdopen(sfd, "wb");
    if (!sf) {
        close(sfd);
        unlink(stamp_tmp);
        set_err(err, err_sz, "could not write natives version stamp");
        return -1;
    }
    bool ok = fprintf(sf, "%s\n", version) > 0 && fflush(sf) == 0;
    if (fclose(sf) != 0 || !ok || rename(stamp_tmp, stamp_path) != 0) {
        unlink(stamp_tmp);
        set_err(err, err_sz, "could not finalize natives version stamp");
        return -1;
    }
    return 1;
}

int natives_sync_bundle(const char *src_dir, const char *dst_dir,
                        const char *version, char *err, size_t err_sz) {
    return natives_sync_bundle_ex(src_dir, dst_dir, version, NULL, err, err_sz);
}

bool natives_set_ready(const char *natives_root, McNativePlan plan,
                       char *missing, size_t missing_sz) {
    if (missing && missing_sz) missing[0] = '\0';
    if (!natives_root || !natives_root[0]) return false;
    const NativeSet *set = set_for_plan(plan);
    if (!set) return false;
    char set_dir[512];
    if (!mc_native_plan_dir(plan, natives_root, set_dir, sizeof(set_dir)))
        return false;
    for (int i = 0; i < set->n_files; i++) {
        if (!dest_file_present(set_dir, set->files[i].dst)) {
            if (missing && missing_sz)
                snprintf(missing, missing_sz, "%s", set->files[i].dst);
            return false;
        }
    }
    return true;
}
