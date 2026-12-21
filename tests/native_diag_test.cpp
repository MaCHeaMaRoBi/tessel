// Host self-check for the shared native diagnostics.cfg parser
// (native/src/tessel_diag.h). Semantics must match the launcher parser in
// src/diagnostics.cpp for files within the 511-byte native read window.
#define TESSEL_DIAG_HOST_TEST
#include "tessel_diag.h"
#include "diagnostics.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>

int main() {
    assert(tessel_diag_parse_verbose_logs("", 0) == 0);
    assert(tessel_diag_parse_verbose_logs(NULL, 10) == 0);
    assert(tessel_diag_parse_verbose_logs("verbose_logs=1\n", 15) == 1);
    assert(tessel_diag_parse_verbose_logs("verbose_logs=0\n", 15) == 0);
    assert(tessel_diag_parse_verbose_logs("other=1\n", 8) == 0);

    char root[] = "/tmp/tessel_native_diag_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char path[512];
    snprintf(path, sizeof(path), "%s/diagnostics.cfg", root);

    auto check_parity = [&](const char *raw, size_t n, int expected) {
        FILE *f = fopen(path, "wb");
        assert(f != NULL);
        assert(fwrite(raw, 1, n, f) == n);
        assert(fclose(f) == 0);
        DiagnosticsSettings loaded;
        (void)diagnostics_load(path, &loaded);
        int native = tessel_diag_parse_verbose_logs(raw, n);
        assert(loaded.verbose_logs == expected);
        assert(native == expected);
    };

    struct Fixture {
        const char *text;
        int expected;
    };
    const Fixture fixtures[] = {
        {"verbose_logs=1\n", 1},
        {"verbose_logs=0\n", 0},
        {"enabled=1\n", 1},
        {"enabled=0\n", 0},
        {"enabled=yes\n", 1},
        {"enabled=TrUe\n", 1},
        {"enabled=YeS\n", 1},
        {"enabled =\tTrUe \r\n", 1},
        {"  verbose_logs = true \r\n", 1},
        {"verbose_logs=On\n", 1},
        {"verbose_logs=yes", 1},
        {"verbose_logs=TrUe\n", 1},
        {"verbose_logs=oFf\n", 0},
        {"verbose_logs=no\n", 0},
        {"verbose_logs=false\n", 0},
        {"verbose_logs=1x\n", 0},
        {"verbose_logs=yesplease\n", 0},
        {"verbose_logs=0\nverbose_logs=1\n", 1},
        {"verbose_logs=1\nverbose_logs=0\n", 0},
        {"enabled=1\nverbose_logs=0\n", 0},
        {"verbose_logs=1\nenabled=off\n", 0},
        {"enabled=1\nother=0\n", 1},
        {"other=1\n", 0},
        {"# comment\n", 0},
        {"verbose_logs\n", 0},
        {"=1\n", 0},
        {"verbose_logs=0 \n", 0},
    };
    for (const Fixture &fx : fixtures) {
        size_t n = strlen(fx.text);
        check_parity(fx.text, n, fx.expected);
    }

    // Lines longer than fgets' 255-byte chunk: the launcher splits them into
    // independent chunks, so the native parser must do the same.
    std::string split_line(254, ' ');
    split_line += "verbose_logs=1\n";
    check_parity(split_line.data(), split_line.size(), 0);
    std::string long_line(260, ' ');
    long_line += "verbose_logs=1";
    check_parity(long_line.data(), long_line.size(), 1);

    // Config larger than the shim's 512-byte read window: first 511 bytes only.
    char big[600];
    memset(big, '#', sizeof(big));
    big[510] = '\n';
    memcpy(big + 511, "verbose_logs=1\n", 15);
    assert(tessel_diag_parse_verbose_logs(big, sizeof(big)) == 0);

    // End-to-end parity for files written by the launcher: both parsers must
    // agree on diagnostics_save()'s emitted `verbose_logs=0/1` files.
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
