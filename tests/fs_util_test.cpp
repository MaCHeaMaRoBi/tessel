#include "fs_util.h"

#include <cassert>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

static void write_file(const char *path, size_t size) {
    FILE *f = fopen(path, "wb");
    assert(f != NULL);
    for (size_t i = 0; i < size; i++) assert(fputc((int)('a' + (i % 26)), f) != EOF);
    assert(fclose(f) == 0);
}

int main(void) {
    char root[] = "/tmp/tessel_fs_util_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char path[512];
    long long size = -1;
    unsigned short mode = 0;

    // Missing path.
    snprintf(path, sizeof(path), "%s/missing.bin", root);
    assert(!tessel_file_size(path, &size));
    assert(!tessel_stat_mode(path, &mode));
    assert(!tessel_is_regular(path));
    assert(!tessel_is_dir(path));
    assert(!tessel_file_size(NULL, &size));
    assert(!tessel_file_size(path, NULL));

    // Empty regular file.
    snprintf(path, sizeof(path), "%s/empty.bin", root);
    write_file(path, 0);
    assert(tessel_file_size(path, &size) && size == 0);
    assert(tessel_is_regular(path));
    assert(!tessel_is_dir(path));
    assert(tessel_stat_mode(path, &mode) && S_ISREG((mode_t)mode));

    // Nonempty regular file.
    snprintf(path, sizeof(path), "%s/small.bin", root);
    write_file(path, 5);
    assert(tessel_file_size(path, &size) && size == 5);

    // >4 KiB file: catches st_size/st_blocks confusion on PS4 (blocks differ
    // from byte size for anything larger than an allocation block).
    snprintf(path, sizeof(path), "%s/large.bin", root);
    write_file(path, 10000);
    assert(tessel_file_size(path, &size) && size == 10000);

    // Permission bits plus analyzer-friendly masked mode check.
    snprintf(path, sizeof(path), "%s/exec.bin", root);
    write_file(path, 1);
    assert(chmod(path, 0755) == 0);
    assert(tessel_stat_mode(path, &mode));
    assert((mode & 0777) == 0755);
    assert(tessel_is_regular(path));

    // Directory is rejected by the size helper and recognized by mode helpers.
    snprintf(path, sizeof(path), "%s/dir", root);
    assert(mkdir(path, 0755) == 0);
    assert(!tessel_file_size(path, &size));
    assert(tessel_is_dir(path));
    assert(!tessel_is_regular(path));

    // Non-regular file is rejected by both mode and size helpers.
    snprintf(path, sizeof(path), "%s/fifo", root);
    assert(mkfifo(path, 0600) == 0);
    assert(!tessel_file_size(path, &size));
    assert(!tessel_is_regular(path));
    assert(!tessel_is_dir(path));

    // Non-following mode helper: missing, file, dir, and symlinks (including
    // dangling links) are classified without following the final symlink.
    unsigned short lmode = 0;
    snprintf(path, sizeof(path), "%s/missing-link-target", root);
    errno = 0;
    assert(!tessel_lstat_mode(path, &lmode));
    snprintf(path, sizeof(path), "%s/small.bin", root);
    assert(tessel_lstat_mode(path, &lmode) && S_ISREG((mode_t)lmode));
    snprintf(path, sizeof(path), "%s/dir", root);
    assert(tessel_lstat_mode(path, &lmode) && S_ISDIR((mode_t)lmode));
    char link_file[512], link_dir[512], link_bad[512];
    snprintf(link_file, sizeof(link_file), "%s/link-file", root);
    snprintf(link_dir, sizeof(link_dir), "%s/link-dir", root);
    snprintf(link_bad, sizeof(link_bad), "%s/link-bad", root);
    snprintf(path, sizeof(path), "%s/small.bin", root);
    assert(symlink(path, link_file) == 0);
    assert(tessel_lstat_mode(link_file, &lmode) && S_ISLNK((mode_t)lmode));
    snprintf(path, sizeof(path), "%s/dir", root);
    assert(symlink(path, link_dir) == 0);
    assert(tessel_lstat_mode(link_dir, &lmode) && S_ISLNK((mode_t)lmode));
    snprintf(path, sizeof(path), "%s/no-such-target", root);
    assert(symlink(path, link_bad) == 0);
    assert(tessel_lstat_mode(link_bad, &lmode) && S_ISLNK((mode_t)lmode));

    // Synthesized PS4 stat mode word: upper 16 bits may contain nlink garbage
    // from the kernel's 2-byte st_mode; only the low 16 bits are meaningful.
    struct stat fake;
    memset(&fake, 0, sizeof(fake));
    fake.st_mode = (mode_t)((1u << 16) | 0100755u);
    assert(tessel_stat_mode_bits(&fake) == 0100755u);
    assert(S_ISREG((mode_t)tessel_stat_mode_bits(&fake)));
    fake.st_mode = (mode_t)((7u << 16) | 0040600u);
    assert(tessel_stat_mode_bits(&fake) == 0040600u);
    assert(tessel_stat_mode_bits(NULL) == 0);

    // Unique atomic temp helper: distinct names, exact modes, real data.
    char cfg[512], tmp1[512], tmp2[512], tmp3[512];
    snprintf(cfg, sizeof(cfg), "%s/settings.cfg", root);
    int fd1 = tessel_open_atomic_temp(cfg, tmp1, sizeof(tmp1), 0600);
    assert(fd1 >= 0);
    assert(strcmp(tmp1, cfg) != 0);
    assert(strstr(tmp1, "/settings.cfg.tmp.") != NULL);
    assert(write(fd1, "a", 1) == 1);
    assert(close(fd1) == 0);
    unsigned short tmode = 0;
    assert(tessel_stat_mode(tmp1, &tmode) && (tmode & 0777) == 0600);

    // Mode is enforced with fchmod independently of a restrictive umask.
    mode_t old_umask = umask(0777);
    int fd2 = tessel_open_atomic_temp(cfg, tmp2, sizeof(tmp2), 0644);
    umask(old_umask);
    assert(fd2 >= 0);
    assert(strcmp(tmp2, tmp1) != 0);
    assert(close(fd2) == 0);
    assert(tessel_stat_mode(tmp2, &tmode) && (tmode & 0777) == 0644);

    // O_EXCL collision: pre-create the next predicted temp name; the helper
    // must skip it without truncating/overwriting the existing file.
    const char *marker = strstr(tmp2, ".tmp.");
    assert(marker != NULL);
    long tpid = 0;
    unsigned tseq = 0;
    assert(sscanf(marker, ".tmp.%ld.%u", &tpid, &tseq) == 2);
    char coll[600];
    snprintf(coll, sizeof(coll), "%s.tmp.%ld.%u", cfg, tpid, tseq + 1);
    FILE *cf = fopen(coll, "wb");
    assert(cf != NULL);
    assert(fputs("sentinel", cf) > 0);
    assert(fclose(cf) == 0);
    int fd3 = tessel_open_atomic_temp(cfg, tmp3, sizeof(tmp3), 0600);
    assert(fd3 >= 0);
    assert(strcmp(tmp3, coll) != 0);
    assert(write(fd3, "b", 1) == 1);
    assert(close(fd3) == 0);
    assert(tessel_stat_mode(tmp3, &tmode) && (tmode & 0777) == 0600);
    FILE *cr = fopen(coll, "rb");
    assert(cr != NULL);
    char got[16] = {0};
    assert(fread(got, 1, sizeof(got) - 1, cr) == 8);
    assert(fclose(cr) == 0);
    assert(strcmp(got, "sentinel") == 0);
    unlink(coll);

    assert(rename(tmp1, cfg) == 0);
    assert(tessel_is_regular(cfg));
    unlink(cfg);
    unlink(tmp2);
    unlink(tmp3);

    // Invalid arguments and unwritable/tiny destinations fail cleanly.
    errno = 0;
    assert(tessel_open_atomic_temp(NULL, tmp1, sizeof(tmp1), 0600) == -1 && errno == EINVAL);
    errno = 0;
    assert(tessel_open_atomic_temp("", tmp1, sizeof(tmp1), 0600) == -1 && errno == EINVAL);
    errno = 0;
    assert(tessel_open_atomic_temp(cfg, NULL, 16, 0600) == -1 && errno == EINVAL);
    errno = 0;
    assert(tessel_open_atomic_temp(cfg, tmp1, 0, 0600) == -1 && errno == EINVAL);
    errno = 0;
    assert(tessel_open_atomic_temp(cfg, tmp1, 8, 0600) == -1 && errno == ENAMETOOLONG);
    snprintf(path, sizeof(path), "%s/missingdir/file.cfg", root);
    errno = 0;
    assert(tessel_open_atomic_temp(path, tmp1, sizeof(tmp1), 0600) == -1 && errno == ENOENT);

    // Cleanup.
    snprintf(path, sizeof(path), "%s/empty.bin", root); unlink(path);
    snprintf(path, sizeof(path), "%s/small.bin", root); unlink(path);
    snprintf(path, sizeof(path), "%s/large.bin", root); unlink(path);
    snprintf(path, sizeof(path), "%s/exec.bin", root); unlink(path);
    unlink(link_file); unlink(link_dir); unlink(link_bad);
    snprintf(path, sizeof(path), "%s/fifo", root); unlink(path);
    snprintf(path, sizeof(path), "%s/dir", root); rmdir(path);
    rmdir(root);

    printf("fs_util_test OK\n");
    return 0;
}
