#include "disk_space.h"

#include <cerrno>
#include <climits>
#include <cstdint>
#include <cstring>

#ifdef TESSEL_HOST_TEST
#include <sys/statvfs.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>
#endif

static uint64_t read_le64(const unsigned char *p) {
    uint64_t v = 0;
    for (int i = 7; i >= 0; i--) v = (v << 8) | (uint64_t)p[i];
    return v;
}

bool tessel_parse_ps4_statfs(const unsigned char *buf, size_t len,
                             long long *free_bytes) {
    if (!buf || !free_bytes || len < TESSEL_PS4_STATFS_SIZE) return false;
    uint64_t bsize = read_le64(buf + TESSEL_PS4_STATFS_BSIZE_OFF);
    uint64_t blocks = read_le64(buf + TESSEL_PS4_STATFS_BLOCKS_OFF);
    int64_t bavail = (int64_t)read_le64(buf + TESSEL_PS4_STATFS_BAVAIL_OFF);
    if (bsize == 0 || blocks == 0) return false;
    // Reject clearly nonsensical block sizes rather than overflowing later.
    if (bsize > (1024ull * 1024ull * 1024ull)) return false;
    if (bavail < 0) bavail = 0;
    // A filesystem cannot have more available blocks than total blocks, but be
    // defensive against synthetic/corrupt values.
    if ((uint64_t)bavail > blocks) bavail = (int64_t)blocks;
    uint64_t avail = (uint64_t)bavail;
    if (avail == 0) {
        *free_bytes = 0;
        return true;
    }
    if (avail > (uint64_t)LLONG_MAX / bsize) {
        *free_bytes = LLONG_MAX;
        return true;
    }
    *free_bytes = (long long)(avail * bsize);
    return true;
}

#ifdef TESSEL_HOST_TEST

bool tessel_disk_free_bytes(const char *path, long long *out) {
    if (!path || !path[0] || !out) return false;
    struct statvfs sv;
    if (statvfs(path, &sv) != 0) return false;
    unsigned long long bsize = (unsigned long long)sv.f_frsize;
    if (bsize == 0) bsize = (unsigned long long)sv.f_bsize;
    if (bsize == 0 || sv.f_blocks == 0) return false;
    unsigned long long avail = (unsigned long long)sv.f_bavail;
    if (avail > (unsigned long long)LLONG_MAX / bsize) {
        *out = LLONG_MAX;
        return true;
    }
    *out = (long long)(avail * bsize);
    return true;
}

#else

// Raw PS4/FreeBSD syscall ABI: number in rax, args in rdi/rsi/rdx/r10/r8/r9,
// carry flag set on error (rax holds the error code).
static long ps4_syscall3(long number, long a1, long a2, long a3) {
    long ret = 0;
    unsigned char error = 0;
    __asm__ __volatile__(
        "syscall"
        : "=a"(ret), "=@ccc"(error)
        : "a"(number), "D"(a1), "S"(a2), "d"(a3)
        : "rcx", "r11", "memory");
    if (error) {
        if (ret > 0) return -ret;
        if (ret == 0) return -EPERM;
    }
    return ret;
}

static bool parse_mount_name(const unsigned char *entry, const char *want) {
    const char *name =
        (const char *)(entry + TESSEL_PS4_STATFS_MNTONNAME_OFF);
    size_t want_len = strlen(want);
    if (want_len >= TESSEL_PS4_STATFS_MNTONNAME_LEN) return false;
    // The field is fixed-size and may not be NUL terminated in corrupt data.
    size_t n = 0;
    while (n < TESSEL_PS4_STATFS_MNTONNAME_LEN && name[n] != '\0') n++;
    return n == want_len && memcmp(name, want, want_len) == 0;
}

bool tessel_disk_free_bytes(const char *path, long long *out) {
    if (!path || !path[0] || !out) return false;
    unsigned char buf[TESSEL_PS4_STATFS_SIZE];
    memset(buf, 0, sizeof(buf));

    int flags = O_RDONLY;
#ifdef O_DIRECTORY
    flags |= O_DIRECTORY;
#endif
    int fd = open(path, flags);
    if (fd >= 0) {
        memset(buf, 0, sizeof(buf));
        long r = ps4_syscall3(397, (long)fd, (long)buf, 0);
        close(fd);
        if (r >= 0 && tessel_parse_ps4_statfs(buf, sizeof(buf), out))
            return true;
    }

    // Direct statfs(path) is sometimes permitted where opening a directory is
    // not, and is cheap to try before the mount-list fallback.
    memset(buf, 0, sizeof(buf));
    long r = ps4_syscall3(396, (long)path, (long)buf, 0);
    if (r >= 0 && tessel_parse_ps4_statfs(buf, sizeof(buf), out)) return true;

    // getfsstat(buf, bufsize, MNT_NOWAIT=2): scan the mount list for the user
    // partition (/user, or /data) that backs /data/tessel.
    const int max_entries = 64;
    std::vector<unsigned char> all(
        (size_t)max_entries * TESSEL_PS4_STATFS_SIZE, 0);
    long n = ps4_syscall3(395, (long)all.data(), (long)all.size(), 2);
    if (n <= 0) return false;
    if (n > max_entries) n = max_entries;
    int pick = -1;
    for (long i = 0; i < n; i++) {
        const unsigned char *e = all.data() + (size_t)i * TESSEL_PS4_STATFS_SIZE;
        if (parse_mount_name(e, "/data") || parse_mount_name(e, "/user")) {
            pick = (int)i;
            if (parse_mount_name(e, "/data")) break;
        }
    }
    if (pick < 0) return false;
    const unsigned char *e =
        all.data() + (size_t)pick * TESSEL_PS4_STATFS_SIZE;
    return tessel_parse_ps4_statfs(e, TESSEL_PS4_STATFS_SIZE, out);
}

#endif
