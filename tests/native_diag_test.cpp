// Host self-check for the shared native diagnostics.cfg parser
// (native/src/tessel_diag.h). Mirrors SDL/Vulkan/GL shim semantics.
#define TESSEL_DIAG_HOST_TEST
#include "tessel_diag.h"
#include "diagnostics.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

int main() {
    assert(tessel_diag_parse_verbose_logs("verbose_logs=1\n", 15) == 1);
    assert(tessel_diag_parse_verbose_logs("verbose_logs=0\n", 15) == 0);
    assert(tessel_diag_parse_verbose_logs("", 0) == 0);
    assert(tessel_diag_parse_verbose_logs(NULL, 10) == 0);
    assert(tessel_diag_parse_verbose_logs("other=1\n", 8) == 0);
    assert(tessel_diag_parse_verbose_logs("enabled=1\n", 10) == 0);
    assert(tessel_diag_parse_verbose_logs("  verbose_logs = on \r\n", 21) == 1);
    assert(tessel_diag_parse_verbose_logs("verbose_logs=yes", 15) == 1);
    assert(tessel_diag_parse_verbose_logs("verbose_logs=TrUe\n", 17) == 1);
    // Matches the existing shims' prefix check: only 1/o/O/t/T/y/Y enables;
    // the launcher writes 0/1, so "off"/"false" are not emitted by the UI.
    assert(tessel_diag_parse_verbose_logs("verbose_logs=no\n", 16) == 0);
    assert(tessel_diag_parse_verbose_logs("verbose_logs=false\n", 18) == 0);
    assert(tessel_diag_parse_verbose_logs("verbose_logs=0\nverbose_logs=1\n", 30) == 1);

    // Config larger than the shim's 512-byte read window: first 511 bytes only.
    char big[600];
    memset(big, '#', sizeof(big));
    big[510] = '\n';
    memcpy(big + 511, "verbose_logs=1\n", 15);
    assert(tessel_diag_parse_verbose_logs(big, sizeof(big)) == 0);

    // End-to-end parity for files written by the launcher: both parsers must
    // agree on diagnostics_save()'s emitted `verbose_logs=0/1` files.
    char root[] = "/tmp/tessel_native_diag_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char path[512];
    snprintf(path, sizeof(path), "%s/diagnostics.cfg", root);
    for (int on = 0; on <= 1; on++) {
        DiagnosticsSettings d;
        d.verbose_logs = on;
        assert(diagnostics_save(path, &d));
        DiagnosticsSettings loaded;
        assert(diagnostics_load(path, &loaded));
        assert(loaded.verbose_logs == on);
        FILE *f = fopen(path, "rb");
        assert(f != NULL);
        char raw[128];
        size_t n = fread(raw, 1, sizeof(raw), f);
        assert(fclose(f) == 0);
        assert(tessel_diag_parse_verbose_logs(raw, n) == on);
    }
    remove(path);
    rmdir(root);

    std::printf("native_diag_test OK\n");
    return 0;
}
