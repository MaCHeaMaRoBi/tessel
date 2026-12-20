#include "diagnostics.h"

#include <cassert>
#include <cstdio>
#include <cstring>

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
    remove(path);
    std::printf("diagnostics self-check OK\n");
    return 0;
}
