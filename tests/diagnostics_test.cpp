#include "diagnostics.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

static int dir_entry_count(const char *dir, const char *only_name) {
    DIR *d = opendir(dir);
    assert(d != NULL);
    int count = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        if (only_name) assert(strcmp(e->d_name, only_name) == 0);
        count++;
    }
    closedir(d);
    return count;
}

static void assert_only_file(const char *dir, const char *name) {
    assert(dir_entry_count(dir, name) == 1);
}

int main(void) {
    char root[] = "/tmp/tessel_diagnostics_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char path[512];
    snprintf(path, sizeof(path), "%s/diagnostics.cfg", root);
    remove(path);
    DiagnosticsSettings d;
    diagnostics_load(path, &d);
    assert(d.verbose_logs == 0);
    assert(std::strcmp(diagnostics_value(&d), "Off") == 0);

    diagnostics_cycle(&d);
    assert(d.verbose_logs == 1);
    assert(std::strcmp(diagnostics_value(&d), "On") == 0);
    assert(diagnostics_save(path, &d));
    struct stat dst;
    assert(stat(path, &dst) == 0 && (dst.st_mode & 0777) == 0644);
    assert_only_file(root, "diagnostics.cfg");

    DiagnosticsSettings r;
    assert(diagnostics_load(path, &r));
    assert(r.verbose_logs == 1);
    diagnostics_cycle(&r);
    assert(r.verbose_logs == 0);
    assert(diagnostics_save(path, &r));
    assert(diagnostics_load(path, &r));
    assert(r.verbose_logs == 0);

    FILE *f = fopen(path, "wb");
    assert(f);
    fputs("verbose_logs=on\n", f);
    fclose(f);
    assert(diagnostics_load(path, &r) && r.verbose_logs == 1);

    // Whitespace/CRLF and documented aliases.
    f = fopen(path, "wb");
    assert(f);
    fputs("  verbose_logs = true \r\n", f);
    fclose(f);
    assert(diagnostics_load(path, &r) && r.verbose_logs == 1);
    f = fopen(path, "wb");
    assert(f);
    fputs("enabled=yes\n", f);
    fclose(f);
    assert(diagnostics_load(path, &r) && r.verbose_logs == 1);
    f = fopen(path, "wb");
    assert(f);
    fputs("enabled=0\n", f);
    fclose(f);
    assert(diagnostics_load(path, &r) && r.verbose_logs == 0);

    // Boolean aliases are case-insensitive.
    f = fopen(path, "wb");
    assert(f);
    fputs("verbose_logs=On\n", f);
    fclose(f);
    assert(diagnostics_load(path, &r) && r.verbose_logs == 1);
    f = fopen(path, "wb");
    assert(f);
    fputs("enabled=TrUe\n", f);
    fclose(f);
    assert(diagnostics_load(path, &r) && r.verbose_logs == 1);
    f = fopen(path, "wb");
    assert(f);
    fputs("enabled=YeS\n", f);
    fclose(f);
    assert(diagnostics_load(path, &r) && r.verbose_logs == 1);
    f = fopen(path, "wb");
    assert(f);
    fputs("verbose_logs=oFf\n", f);
    fclose(f);
    assert(diagnostics_load(path, &r) && r.verbose_logs == 0);

    // Null argument handling.
    diagnostics_defaults(NULL);
    diagnostics_cycle(NULL);
    assert(!diagnostics_load(NULL, &r));
    assert(!diagnostics_load(path, NULL));
    assert(!diagnostics_load("", &r));
    assert(!diagnostics_save(NULL, &r));
    assert(!diagnostics_save(path, NULL));
    assert(!diagnostics_save("", &r));
    assert(std::strcmp(diagnostics_value(NULL), "Off") == 0);

    // Failed save to a missing directory leaves no temp file behind.
    char missing[560];
    snprintf(missing, sizeof(missing), "%s/no_such_dir/diagnostics.cfg", root);
    assert(!diagnostics_save(missing, &r));
    assert_only_file(root, "diagnostics.cfg");

    remove(path);
    assert(dir_entry_count(root, NULL) == 0);
    rmdir(root);
    std::printf("diagnostics self-check OK\n");
    return 0;
}
