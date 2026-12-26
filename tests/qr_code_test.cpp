#include "qr_code.h"
#include "auth.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>

static bool is_finder(const unsigned char *m, int dim, int fx, int fy) {
    for (int dy = 0; dy < 7; dy++) {
        for (int dx = 0; dx < 7; dx++) {
            bool dark = dx == 0 || dx == 6 || dy == 0 || dy == 6 ||
                        (dx >= 2 && dx <= 4 && dy >= 2 && dy <= 4);
            if ((m[(fy + dy) * dim + fx + dx] != 0) != dark) return false;
        }
    }
    return true;
}

static void self_check(const char *url, int expect_version) {
    unsigned char m[QR_CODE_MAX_DIM * QR_CODE_MAX_DIM];
    int mask = -1;
    int dim = qr_encode_byte_l(url, m, sizeof(m), &mask);
    assert(dim == 17 + 4 * expect_version);
    assert(mask >= 0 && mask < 8);
    assert(is_finder(m, dim, 0, 0));
    assert(is_finder(m, dim, dim - 7, 0));
    assert(is_finder(m, dim, 0, dim - 7));
    // Timing patterns alternate starting dark at even coordinates.
    for (int i = 8; i < dim - 8; i++) {
        assert(m[6 * dim + i] == ((i % 2) == 0 ? 1 : 0));
        assert(m[i * dim + 6] == ((i % 2) == 0 ? 1 : 0));
    }
    // Dark module is always set.
    assert(m[(dim - 8) * dim + 8] == 1);
    // Separators around the finders are light.
    for (int i = 0; i < 8; i++) {
        assert(m[7 * dim + i] == 0);
        assert(m[i * dim + 7] == 0);
        assert(m[7 * dim + dim - 1 - i] == 0);
        assert(m[i * dim + dim - 8] == 0);
        assert(m[(dim - 8) * dim + i] == 0);
        assert(m[(dim - 1 - i) * dim + 7] == 0);
    }
}


// The Microsoft device-code login QR must carry only the public device-login
// URL. Account/token/message fields stay in AuthStatus for display/log/flow
// logic but are never selected as QR input.
static void test_microsoft_signin_qr_privacy() {
    FILE *f = fopen("src/launcher_ui.h", "rb");
    assert(f != NULL);
    std::string src;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) src.append(buf, n);
    assert(fclose(f) == 0);
    size_t start = src.find("if (state == AUTH_WAITING && as) {");
    assert(start != std::string::npos);
    size_t end = src.find("return;", start);
    assert(end != std::string::npos && end > start);
    std::string block = src.substr(start, end - start);
    assert(block.find("qr_side_for(as->verify_uri,") != std::string::npos);
    assert(block.find("draw_qr_centered(as->verify_uri,") != std::string::npos);
    const char *other_fields[] = {"user_code", "message", "profile_name",
                                  "profile_id", "offline_name"};
    for (size_t i = 0; i < sizeof(other_fields) / sizeof(other_fields[0]); i++) {
        std::string a = std::string("qr_side_for(as->") + other_fields[i];
        std::string b = std::string("draw_qr_centered(as->") + other_fields[i];
        assert(block.find(a) == std::string::npos);
        assert(block.find(b) == std::string::npos);
    }

    AuthStatus as;
    memset(&as, 0, sizeof(as));
    as.state = AUTH_WAITING;
    snprintf(as.verify_uri, sizeof(as.verify_uri),
             "https://www.microsoft.com/link");
    snprintf(as.user_code, sizeof(as.user_code), "ABCD-EFGH");
    snprintf(as.profile_name, sizeof(as.profile_name), "SecretPlayer");
    snprintf(as.profile_id, sizeof(as.profile_id), "profile-id-xyz");
    snprintf(as.message, sizeof(as.message),
             "refresh_token=secretrefresh client_id=secretclient");
    const char *qr_payload = as.verify_uri;
    assert(strcmp(qr_payload, "https://www.microsoft.com/link") == 0);
    const char *forbidden[] = {
        "refresh_token", "client_id", "secretrefresh", "secretclient",
        "SecretPlayer", "profile-id-xyz", "account.json", "settings.cfg",
        "ABCD-EFGH",
    };
    for (size_t i = 0; i < sizeof(forbidden) / sizeof(forbidden[0]); i++) {
        assert(strstr(qr_payload, forbidden[i]) == NULL);
    }
    unsigned char m[QR_CODE_MAX_DIM * QR_CODE_MAX_DIM];
    int dim = qr_encode_byte_l(qr_payload, m, sizeof(m), NULL);
    assert(dim == 25); // version 2, fits in the 330 px sign-in card
}

int main() {
    self_check("https://github.com/MaCHeaMaRoBi/tessel/issues/new", 3);
    test_microsoft_signin_qr_privacy();
    self_check("HELLO", 1);
    self_check("01234567890123456789012345678901", 2); // 32 bytes -> v2
    self_check("012345678901234567890123456789012345678901234567890123" // 54 -> v4
               "01",
               4);
    // Large prefilled GitHub issue URLs fit versions above the old v4 limit.
    std::string long_url(QR_CODE_MAX_BYTES, 'A');
    unsigned char big[QR_CODE_MAX_DIM * QR_CODE_MAX_DIM];
    int big_dim = qr_encode_byte_l(long_url.c_str(), big, sizeof(big), NULL);
    assert(big_dim == 141); // version 31, level L
    long_url.resize(1000);
    big_dim = qr_encode_byte_l(long_url.c_str(), big, sizeof(big), NULL);
    assert(big_dim == 105); // version 22

    unsigned char m[QR_CODE_MAX_DIM * QR_CODE_MAX_DIM];
    assert(qr_encode_byte_l(NULL, m, sizeof(m), NULL) == 0);
    assert(qr_encode_byte_l("", m, sizeof(m), NULL) == 0);
    char too_long[QR_CODE_MAX_BYTES + 2];
    memset(too_long, 'A', QR_CODE_MAX_BYTES + 1);
    too_long[QR_CODE_MAX_BYTES + 1] = '\0';
    assert(qr_encode_byte_l(too_long, m, sizeof(m), NULL) == 0);
    assert(qr_encode_byte_l("x", m, 10, NULL) == 0);

    // Optional development aid: QR_DUMP_PBM=path writes the crash-page URL's
    // module matrix as a binary PBM for external scanner validation.
    const char *pbm_path = getenv("QR_DUMP_PBM");
    if (pbm_path && *pbm_path) {
        int dim = qr_encode_byte_l("https://github.com/MaCHeaMaRoBi/tessel/issues/new",
                                   m, sizeof(m), NULL);
        assert(dim > 0);
        const int quiet = 4;
        const int px = 8;
        int side = (dim + quiet * 2) * px;
        FILE *f = fopen(pbm_path, "wb");
        assert(f);
        fprintf(f, "P4\n%d %d\n", side, side);
        for (int y = 0; y < side; y++) {
            unsigned char row[600];
            memset(row, 0, sizeof(row));
            int my = y / px - quiet;
            for (int x = 0; x < side; x++) {
                int mx = x / px - quiet;
                bool dark = mx >= 0 && my >= 0 && mx < dim && my < dim &&
                            m[my * dim + mx] != 0;
                if (dark) row[x >> 3] |= (unsigned char)(1u << (7 - (x & 7)));
            }
            assert(fwrite(row, 1, (size_t)((side + 7) / 8), f) ==
                   (size_t)((side + 7) / 8));
        }
        assert(fclose(f) == 0);
    }
    std::printf("qr code self-check OK\n");
    return 0;
}
