#pragma once

#include <stddef.h>

// Free-space query helpers.
//
// On PS4 the OpenOrbis libc statvfs()/statfs() wrappers are not usable: the
// statvfs() object does not translate the result into the caller's struct, the
// header struct layout is larger than the FreeBSD-9 statfs layout returned by
// the Orbis kernel, and libc syscall() is an ENOSYS stub. tessel_disk_free_bytes
// therefore talks to the Orbis kernel with the raw syscall instruction
// (fstatfs 397, getfsstat 395, statfs 396 fallbacks) and parses the documented
// 472-byte FreeBSD-9 statfs layout. The parser is pure so it can be host-tested.
//
// On host builds (TESSEL_HOST_TEST) tessel_disk_free_bytes uses POSIX statvfs.

#define TESSEL_PS4_STATFS_SIZE 472u
#define TESSEL_PS4_STATFS_BSIZE_OFF 16u
#define TESSEL_PS4_STATFS_BLOCKS_OFF 32u
#define TESSEL_PS4_STATFS_BAVAIL_OFF 48u
#define TESSEL_PS4_STATFS_FSTYPENAME_OFF 280u
#define TESSEL_PS4_STATFS_MNTONNAME_OFF 384u
#define TESSEL_PS4_STATFS_MNTONNAME_LEN 88u

// Parses a 472-byte PS4/FreeBSD-9 statfs buffer (f_bsize@16, f_blocks@32,
// f_bavail@48; all 64-bit little-endian) into free bytes. Rejects short/invalid
// buffers and saturates at LLONG_MAX on overflow.
bool tessel_parse_ps4_statfs(const unsigned char *buf, size_t len,
                             long long *free_bytes);

// Queries free bytes for the filesystem containing `path`. Returns false when
// no reliable free-space source is available (caller decides how to warn).
bool tessel_disk_free_bytes(const char *path, long long *out);
