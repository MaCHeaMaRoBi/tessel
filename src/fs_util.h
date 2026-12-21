#ifndef TESSEL_FS_UTIL_H
#define TESSEL_FS_UTIL_H

// Safe file-size and stat-mode helpers for the OpenOrbis/PS4 ABI.
//
// The OpenOrbis <sys/stat.h> declaration does not match the layout the PS4
// kernel writes: mode_t is 4 bytes instead of 2, so sizeof(struct stat) is 128
// instead of 120 and every field after st_mode is shifted. In particular:
//
//  * The caller's st_size is at offset 0x50, where the kernel writes st_blocks.
//    On console a 64 KiB file can report st_size = 128. Never read st_size;
//    measure size by seeking the opened file (fseek/ftell) instead.
//  * The caller's st_mode is 4 bytes at offset 8. The kernel writes the 2-byte
//    file type/permission bits at offset 8 and 2-byte st_nlink right behind it,
//    so the 32-bit read can contain st_nlink in its upper 16 bits (e.g.
//    0o300755 for a 0755 file with nlink=1). The low 16 bits are the valid
//    mode; mask them before any mode test.

#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

static inline unsigned short tessel_stat_mode_bits(const struct stat *st) {
    if (!st) return 0;
    return (unsigned short)(st->st_mode & 0xFFFFu);
}

// Returns true and the masked low-16-bit mode if stat() succeeds.
static inline bool tessel_stat_mode(const char *path, unsigned short *out) {
    if (!path || !out) return false;
    struct stat st;
    if (stat(path, &st) != 0) return false;
    *out = tessel_stat_mode_bits(&st);
    return true;
}

// OpenOrbis libc's lstat() forwards to a stub fstatat() that always fails
// with ENOSYS on PS4. Emulate lstat classification (without following final
// symlinks) using open(O_NOFOLLOW) for symlink detection and stat() for the
// mode bits, which is the kernel path that works on console.
static inline bool tessel_lstat_mode(const char *path, unsigned short *out) {
    if (!path || !path[0] || !out) {
        errno = EINVAL;
        return false;
    }
    int flags = O_RDONLY | O_NONBLOCK;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
    int fd = open(path, flags);
    if (fd >= 0) {
        close(fd);
    } else if (errno == ELOOP ||
#ifdef EMLINK
               errno == EMLINK ||
#endif
               false) {
        *out = S_IFLNK;
        return true;
    } else if (errno == ENOENT) {
        return false;
    }
    struct stat st;
    if (stat(path, &st) != 0) return false;
    *out = tessel_stat_mode_bits(&st);
    return true;
}

static inline bool tessel_is_regular(const char *path) {
    unsigned short mode = 0;
    return tessel_stat_mode(path, &mode) && S_ISREG((mode_t)mode);
}

static inline bool tessel_is_dir(const char *path) {
    unsigned short mode = 0;
    return tessel_stat_mode(path, &mode) && S_ISDIR((mode_t)mode);
}

// Measures a regular file's size via seek/tell because st_size is unreliable on
// PS4 (see the ABI note above). Rejects missing paths, non-regular files and
// opened-seek failures; a zero-length regular file succeeds with *out = 0.
static inline bool tessel_file_size(const char *path, long long *out) {
    if (!path || !out) return false;
    if (!tessel_is_regular(path)) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    bool ok = fseek(f, 0, SEEK_END) == 0;
    long sz = ok ? ftell(f) : -1L;
    if (fclose(f) != 0) ok = false;
    if (!ok || sz < 0) return false;
    *out = (long long)sz;
    return true;
}

// Creates a unique temp file next to final_path using O_CREAT|O_EXCL and
// fchmod(mode) before any data is written. The caller must close the fd and
// unlink/rename tmp_out; returns -1 on failure (errno preserved).
static inline int tessel_open_atomic_temp(const char *final_path, char *tmp_out,
                                          size_t tmp_sz, unsigned mode) {
    if (!final_path || !final_path[0] || !tmp_out || tmp_sz == 0) {
        errno = EINVAL;
        return -1;
    }
    static unsigned seq = 0;
    for (int tries = 0; tries < 32; tries++) {
        unsigned n = __atomic_add_fetch(&seq, 1u, __ATOMIC_RELAXED);
        int len = snprintf(tmp_out, tmp_sz, "%s.tmp.%ld.%u", final_path,
                           (long)getpid(), n);
        if (len < 0 || (size_t)len >= tmp_sz) {
            errno = ENAMETOOLONG;
            return -1;
        }
        int flags = O_WRONLY | O_CREAT | O_EXCL;
#ifdef O_NOFOLLOW
        flags |= O_NOFOLLOW;
#endif
        int fd = open(tmp_out, flags, (mode_t)mode);
        if (fd >= 0) {
            if (fchmod(fd, (mode_t)mode) != 0) {
                int saved = errno;
                close(fd);
                unlink(tmp_out);
                errno = saved;
                return -1;
            }
            return fd;
        }
        if (errno != EEXIST) return -1;
    }
    errno = EEXIST;
    return -1;
}

#endif
