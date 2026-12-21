// Host self-check for the shared native diagnostics.cfg parser
// (native/src/tessel_diag.h). Mirrors SDL/Vulkan/GL shim semantics.
#define TESSEL_DIAG_HOST_TEST
#include "tessel_diag.h"

#include <cassert>
#include <cstdio>
#include <cstring>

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

    std::printf("native_diag_test OK\n");
    return 0;
}
