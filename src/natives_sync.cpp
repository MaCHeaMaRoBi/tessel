#include "natives_sync.h"
#include "fs_util.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

static const char *const NATIVE_FILES[] = {
    "libSDL3.so",
    "libvulkan.so.1",
    "liblwjgl.so",
    "liblwjgl_vma.so",
    "liblwjgl_opengl.so",
    "liblwjgl_stb.so",
    "libopenal.so",
    "libfreetype.so",
    "libshaderc.so",
    "libspirv-cross.so",
    "libjnidispatch.so",
    "libGL.so.1",
};

// Legacy LWJGL 3.2.2 (Minecraft 1.16.5 era) native set. Same source assets
// copied under matching library names into a separate directory selected by
// the launcher from the version JSON.
static const char *const LEGACY_322_FILES[][2] = {
    {"liblwjgl322.so", "liblwjgl.so"},
    {"liblwjgl_opengl322.so", "liblwjgl_opengl.so"},
    {"liblwjgl_stb322.so", "liblwjgl_stb.so"},
    {"liblwjgl_tinyfd322.so", "liblwjgl_tinyfd.so"},
    {"libglfw322.so", "libglfw.so"},
    {"libGL.so.1", "libGL.so.1"},
    {"libopenal.so", "libopenal.so"},
    {"libjnidispatch.so", "libjnidispatch.so"},
};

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

static bool copy_file(const char *src, const char *dst, char *err, size_t err_sz) {
    char tmp[560];
    FILE *in = fopen(src, "rb");
    if (!in) {
        char msg[160];
        snprintf(msg, sizeof(msg), "bundled native missing: %.110s", src);
        set_err(err, err_sz, msg);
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

int natives_sync_bundle(const char *src_dir, const char *dst_dir,
                        const char *version, char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!src_dir || !dst_dir || !version || !version[0]) {
        set_err(err, err_sz, "natives sync inputs missing");
        return -1;
    }
    if (mkdir(dst_dir, 0755) != 0 && errno != EEXIST) {
        set_err(err, err_sz, "could not create /data/tessel/natives");
        return -1;
    }

    char stamp_path[512];
    if (snprintf(stamp_path, sizeof(stamp_path), "%s/.tessel_natives_version", dst_dir)
        >= (int)sizeof(stamp_path)) {
        set_err(err, err_sz, "natives stamp path too long");
        return -1;
    }

    char have[64];
    bool up_to_date = read_stamp(stamp_path, have, sizeof(have)) &&
                      strcmp(have, version) == 0;
    if (up_to_date) {
        int count = (int)(sizeof(NATIVE_FILES) / sizeof(NATIVE_FILES[0]));
        for (int i = 0; i < count; i++) {
            char dst[512];
            if (snprintf(dst, sizeof(dst), "%s/%s", dst_dir, NATIVE_FILES[i]) >= (int)sizeof(dst)) {
                up_to_date = false;
                break;
            }
            struct stat st;
            if (stat(dst, &st) != 0 || !S_ISREG(st.st_mode)) {
                up_to_date = false;
                break;
            }
        }
        if (up_to_date) {
            int lcount = (int)(sizeof(LEGACY_322_FILES) / sizeof(LEGACY_322_FILES[0]));
            for (int i = 0; i < lcount; i++) {
                char dst[512];
                if (snprintf(dst, sizeof(dst), "%s-lwjgl/3.2.2/%s", dst_dir,
                             LEGACY_322_FILES[i][1]) >= (int)sizeof(dst)) {
                    up_to_date = false;
                    break;
                }
                struct stat st;
                if (stat(dst, &st) != 0 || !S_ISREG(st.st_mode)) {
                    up_to_date = false;
                    break;
                }
            }
        }
        if (up_to_date) return 0;
    }

    int count = (int)(sizeof(NATIVE_FILES) / sizeof(NATIVE_FILES[0]));
    for (int i = 0; i < count; i++) {
        char src[512], dst[512];
        if (snprintf(src, sizeof(src), "%s/%s", src_dir, NATIVE_FILES[i]) >= (int)sizeof(src) ||
            snprintf(dst, sizeof(dst), "%s/%s", dst_dir, NATIVE_FILES[i]) >= (int)sizeof(dst)) {
            set_err(err, err_sz, "native path too long");
            return -1;
        }
        if (!copy_file(src, dst, err, err_sz)) return -1;
    }

    char legacy_parent[512], legacy_dir[512];
    if (snprintf(legacy_parent, sizeof(legacy_parent), "%s-lwjgl", dst_dir) >=
            (int)sizeof(legacy_parent) ||
        snprintf(legacy_dir, sizeof(legacy_dir), "%s-lwjgl/3.2.2", dst_dir) >=
            (int)sizeof(legacy_dir)) {
        set_err(err, err_sz, "legacy native destination path too long");
        return -1;
    }
    if (mkdir(legacy_parent, 0755) != 0 && errno != EEXIST) {
        set_err(err, err_sz, "could not create /data/tessel/natives-lwjgl");
        return -1;
    }
    if (mkdir(legacy_dir, 0755) != 0 && errno != EEXIST) {
        set_err(err, err_sz, "could not create /data/tessel/natives-lwjgl/3.2.2");
        return -1;
    }
    int lcount = (int)(sizeof(LEGACY_322_FILES) / sizeof(LEGACY_322_FILES[0]));
    for (int i = 0; i < lcount; i++) {
        char src[512], dst[512];
        if (snprintf(src, sizeof(src), "%s/%s", src_dir, LEGACY_322_FILES[i][0]) >= (int)sizeof(src) ||
            snprintf(dst, sizeof(dst), "%s/%s", legacy_dir, LEGACY_322_FILES[i][1]) >= (int)sizeof(dst)) {
            set_err(err, err_sz, "legacy native path too long");
            return -1;
        }
        if (!copy_file(src, dst, err, err_sz)) return -1;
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
