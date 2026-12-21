#include "fs_util.h"

#include <cassert>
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

    // Unique atomic temp helper: distinct names, exact modes, real data.
    char cfg[512], tmp1[512], tmp2[512];
    snprintf(cfg, sizeof(cfg), "%s/settings.cfg", root);
    int fd1 = tessel_open_atomic_temp(cfg, tmp1, sizeof(tmp1), 0600);
    assert(fd1 >= 0);
    assert(strcmp(tmp1, cfg) != 0);
    assert(strstr(tmp1, "/settings.cfg.tmp.") != NULL);
    assert(write(fd1, "a", 1) == 1);
    assert(close(fd1) == 0);
    unsigned short tmode = 0;
    assert(tessel_stat_mode(tmp1, &tmode) && (tmode & 0777) == 0600);
    int fd2 = tessel_open_atomic_temp(cfg, tmp2, sizeof(tmp2), 0644);
    assert(fd2 >= 0);
    assert(strcmp(tmp2, tmp1) != 0);
    assert(close(fd2) == 0);
    assert(tessel_stat_mode(tmp2, &tmode) && (tmode & 0777) == 0644);
    assert(rename(tmp1, cfg) == 0);
    assert(tessel_is_regular(cfg));
    unlink(cfg);
    unlink(tmp2);

    // Cleanup.
    snprintf(path, sizeof(path), "%s/empty.bin", root); unlink(path);
    snprintf(path, sizeof(path), "%s/small.bin", root); unlink(path);
    snprintf(path, sizeof(path), "%s/large.bin", root); unlink(path);
    snprintf(path, sizeof(path), "%s/exec.bin", root); unlink(path);
    snprintf(path, sizeof(path), "%s/dir", root); rmdir(path);
    rmdir(root);

    printf("fs_util_test OK\n");
    return 0;
}
