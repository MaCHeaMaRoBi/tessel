#include "diagnostics.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>

int main(void) {
    const char *path = "/tmp/tessel_diagnostics_test.cfg";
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
    remove(path);
    std::printf("diagnostics self-check OK\n");
    return 0;
}
