#include "qr_code.h"

#include <stdint.h>
#include <string.h>

namespace {

// Error correction level L block structure for QR versions 1-32.
// Index 0 is unused. Values are the QR specification's EC codewords per
// block and number of RS blocks. Level L never exceeds 30 EC codewords per
// block; version 32 dim is 145 (well below the spec's version 40 dim 177).
const int kEccPerBlock[QR_CODE_MAX_VERSION + 1] = {
    0, 7, 10, 15, 20, 26, 18, 20, 24, 30, 18, 20, 24, 26, 30, 22, 24,
    28, 30, 28, 28, 28, 28, 30, 30, 26, 28, 30, 30, 30, 30, 30, 30,
};
const int kBlocks[QR_CODE_MAX_VERSION + 1] = {
    0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 4, 6, 6,
    6, 6, 7, 8, 8, 9, 9, 10, 12, 12, 12, 13, 14, 15, 16, 17,
};

const int kMaxDataCw = 2000;
const int kMaxCodeWords = 2600;
const int kMaxBlocks = 32;
const int kMaxEcc = 32;
const int kMaxBlockData = 160;
const int kMaxAlign = 8;

uint8_t g_gf_exp[512];
uint8_t g_gf_log[256];
bool g_gf_ready;

void gf_init() {
    if (g_gf_ready) return;
    unsigned x = 1;
    for (int i = 0; i < 255; i++) {
        g_gf_exp[i] = (uint8_t)x;
        g_gf_log[x] = (uint8_t)i;
        x <<= 1;
        if (x & 0x100u) x ^= 0x11Du;
    }
    for (int i = 255; i < 512; i++) g_gf_exp[i] = g_gf_exp[i - 255];
    g_gf_ready = true;
}

uint8_t gf_mul(uint8_t a, uint8_t b) {
    if (a == 0 || b == 0) return 0;
    return g_gf_exp[g_gf_log[a] + g_gf_log[b]];
}

// Computes `ec_len` Reed-Solomon parity bytes for `data`.
void rs_parity(const uint8_t *data, int data_len, int ec_len, uint8_t *parity) {
    // Generator polynomial (low-to-high while building, then reversed).
    uint8_t low[kMaxEcc + 2];
    memset(low, 0, sizeof(low));
    low[0] = 1;
    int deg = 0;
    for (int i = 0; i < ec_len; i++) {
        uint8_t r = g_gf_exp[i];
        uint8_t next[kMaxEcc + 2];
        memset(next, 0, sizeof(next));
        for (int j = 0; j <= deg; j++) {
            next[j] ^= gf_mul(low[j], r);
            next[j + 1] ^= low[j];
        }
        memcpy(low, next, sizeof(low));
        deg++;
    }
    uint8_t gen[kMaxEcc + 2]; // high-to-low, gen[0] == 1
    for (int i = 0; i <= ec_len; i++) gen[i] = low[ec_len - i];

    uint8_t rem[kMaxEcc];
    memset(rem, 0, sizeof(rem));
    for (int i = 0; i < data_len; i++) {
        uint8_t factor = data[i] ^ rem[0];
        if (ec_len > 1) memmove(rem, rem + 1, (size_t)(ec_len - 1));
        rem[ec_len - 1] = 0;
        if (factor) {
            for (int j = 0; j < ec_len; j++)
                rem[j] ^= gf_mul(gen[j + 1], factor);
        }
    }
    memcpy(parity, rem, (size_t)ec_len);
}

bool qr_mask_bit(int mask, int x, int y) {
    switch (mask) {
    case 0: return ((x + y) % 2) == 0;
    case 1: return (y % 2) == 0;
    case 2: return (x % 3) == 0;
    case 3: return ((x + y) % 3) == 0;
    case 4: return ((x / 3 + y / 2) % 2) == 0;
    case 5: return ((x * y) % 2 + (x * y) % 3) == 0;
    case 6: return (((x * y) % 2 + (x * y) % 3) % 2) == 0;
    case 7: return (((x + y) % 2 + (x * y) % 3) % 2) == 0;
    default: return false;
    }
}

int raw_modules_for_version(int ver) {
    int result = (16 * ver + 128) * ver + 64;
    if (ver >= 2) {
        int num_align = ver / 7 + 2;
        result -= (25 * num_align - 10) * num_align - 55;
        if (ver >= 7) result -= 36;
    }
    return result;
}

int raw_codewords_for_version(int ver) {
    return raw_modules_for_version(ver) / 8;
}

int data_codewords_for_version(int ver) {
    return raw_codewords_for_version(ver) - kEccPerBlock[ver] * kBlocks[ver];
}

int alignment_positions(int version, int *out) {
    if (version == 1) return 0;
    int dim = 17 + 4 * version;
    int count = version / 7 + 2;
    if (count > kMaxAlign) return 0;
    int step = (version == 32)
        ? 26
        : ((version * 4 + count * 2 + 1) / (count * 2 - 2)) * 2;
    out[0] = 6;
    int n = 1;
    for (int i = 0, pos = dim - 7; i < count - 1; i++, pos -= step) {
        for (int j = n; j > 1; j--) out[j] = out[j - 1];
        out[1] = pos;
        n++;
    }
    return n;
}

void reserve_format(int dim, uint8_t *out, uint8_t *func) {
    auto set = [&](int x, int y, uint8_t v) {
        out[y * dim + x] = v;
        func[y * dim + x] = 1;
    };
    for (int i = 0; i <= 5; i++) set(8, i, 0);
    set(8, 7, 0);
    set(8, 8, 0);
    set(7, 8, 0);
    for (int i = 9; i < 15; i++) set(14 - i, 8, 0);
    for (int i = 0; i < 8; i++) set(dim - 1 - i, 8, 0);
    for (int i = 8; i < 15; i++) set(8, dim - 15 + i, 0);
    set(8, dim - 8, 1); // dark module
}

void write_format_bits(int dim, int mask, uint8_t *out) {
    auto set = [&](int x, int y, int v) {
        out[y * dim + x] = (uint8_t)(v ? 1 : 0);
    };
    const int data = (1 << 3) | mask; // EC level L = 01
    int rem = data;
    for (int i = 0; i < 10; i++)
        rem = (rem << 1) ^ ((rem & 0x200) ? 0x537 : 0);
    const int bits = (((data << 10) | (rem & 0x3FF)) ^ 0x5412) & 0x7FFF;

    for (int i = 0; i <= 5; i++) set(8, i, (bits >> i) & 1);
    set(8, 7, (bits >> 6) & 1);
    set(8, 8, (bits >> 7) & 1);
    set(7, 8, (bits >> 8) & 1);
    for (int i = 9; i < 15; i++) set(14 - i, 8, (bits >> i) & 1);

    for (int i = 0; i < 8; i++) set(dim - 1 - i, 8, (bits >> i) & 1);
    for (int i = 8; i < 15; i++) set(8, dim - 15 + i, (bits >> i) & 1);
    set(8, dim - 8, 1);
}

void draw_version_bits(int version, int dim, uint8_t *out, uint8_t *func) {
    int rem = version;
    for (int i = 0; i < 12; i++)
        rem = (rem << 1) ^ ((rem >> 11) * 0x1F25);
    int bits = (version << 12) | rem;
    auto set = [&](int x, int y, uint8_t v) {
        out[y * dim + x] = v ? 1 : 0;
        func[y * dim + x] = 1;
    };
    for (int i = 0; i < 18; i++) {
        uint8_t bit = (uint8_t)((bits >> i) & 1);
        int a = dim - 11 + i % 3;
        int b = i / 3;
        set(a, b, bit);
        set(b, a, bit);
    }
}

void build_symbol(int version, int mask, const uint8_t *codewords,
                  int codeword_count, uint8_t *out) {
    const int dim = 17 + 4 * version;
    memset(out, 0, (size_t)(dim * dim));
    uint8_t func[QR_CODE_MAX_DIM * QR_CODE_MAX_DIM];
    memset(func, 0, sizeof(func));
    auto set_func = [&](int x, int y, uint8_t v) {
        out[y * dim + x] = v ? 1 : 0;
        func[y * dim + x] = 1;
    };

    // Finder patterns plus their white separators.
    static const int kFinder[3][2] = {{0, 0}, {1, 0}, {0, 1}};
    for (int k = 0; k < 3; k++) {
        int fx = kFinder[k][0] ? dim - 7 : 0;
        int fy = kFinder[k][1] ? dim - 7 : 0;
        for (int y = fy - 1; y <= fy + 7; y++) {
            for (int x = fx - 1; x <= fx + 7; x++) {
                if (x < 0 || y < 0 || x >= dim || y >= dim) continue;
                set_func(x, y, 0);
            }
        }
        for (int dy = 0; dy < 7; dy++) {
            for (int dx = 0; dx < 7; dx++) {
                bool dark = dx == 0 || dx == 6 || dy == 0 || dy == 6 ||
                            (dx >= 2 && dx <= 4 && dy >= 2 && dy <= 4);
                set_func(fx + dx, fy + dy, dark ? 1 : 0);
            }
        }
    }

    // Timing patterns.
    for (int i = 8; i < dim - 8; i++) {
        uint8_t v = (i % 2) == 0 ? 1 : 0;
        set_func(i, 6, v);
        set_func(6, i, v);
    }

    // Alignment patterns (skip the three finder corners).
    int pos[kMaxAlign];
    int npos = alignment_positions(version, pos);
    for (int i = 0; i < npos; i++) {
        for (int j = 0; j < npos; j++) {
            if ((i == 0 && j == 0) ||
                (i == 0 && j == npos - 1) ||
                (i == npos - 1 && j == 0))
                continue;
            int cx = pos[i];
            int cy = pos[j];
            for (int dy = -2; dy <= 2; dy++) {
                for (int dx = -2; dx <= 2; dx++) {
                    bool dark = dx == -2 || dx == 2 || dy == -2 || dy == 2 ||
                                (dx == 0 && dy == 0);
                    set_func(cx + dx, cy + dy, dark ? 1 : 0);
                }
            }
        }
    }

    reserve_format(dim, out, func);
    if (version >= 7) draw_version_bits(version, dim, out, func);

    // Data and error correction bits in the two-column zigzag.
    const int total_bits = codeword_count * 8;
    int bit_idx = 0;
    bool upward = true;
    for (int x = dim - 1; x >= 1; x -= 2) {
        if (x == 6) x--;
        for (int i = 0; i < dim; i++) {
            int y = upward ? (dim - 1 - i) : i;
            for (int dx = 0; dx < 2; dx++) {
                int xx = x - dx;
                if (func[y * dim + xx]) continue;
                uint8_t bit = 0;
                if (bit_idx < total_bits) {
                    bit = (uint8_t)((codewords[bit_idx >> 3] >>
                                     (7 - (bit_idx & 7))) & 1);
                    bit_idx++;
                }
                if (qr_mask_bit(mask, xx, y)) bit ^= 1;
                out[y * dim + xx] = bit;
            }
        }
        upward = !upward;
    }

    write_format_bits(dim, mask, out);
}

int penalty_score(const uint8_t *m, int dim) {
    int penalty = 0;
    // Rule 1: runs of five or more same-coloured modules.
    for (int y = 0; y < dim; y++) {
        int run = 1;
        for (int x = 1; x < dim; x++) {
            if (m[y * dim + x] == m[y * dim + x - 1]) {
                run++;
            } else {
                if (run >= 5) penalty += 3 + (run - 5);
                run = 1;
            }
        }
        if (run >= 5) penalty += 3 + (run - 5);
    }
    for (int x = 0; x < dim; x++) {
        int run = 1;
        for (int y = 1; y < dim; y++) {
            if (m[y * dim + x] == m[(y - 1) * dim + x]) {
                run++;
            } else {
                if (run >= 5) penalty += 3 + (run - 5);
                run = 1;
            }
        }
        if (run >= 5) penalty += 3 + (run - 5);
    }
    // Rule 2: 2x2 blocks of the same colour.
    for (int y = 0; y + 1 < dim; y++) {
        for (int x = 0; x + 1 < dim; x++) {
            uint8_t v = m[y * dim + x];
            if (m[y * dim + x + 1] == v && m[(y + 1) * dim + x] == v &&
                m[(y + 1) * dim + x + 1] == v)
                penalty += 3;
        }
    }
    // Rule 3: finder-like 1:1:3:1:1 patterns with four light modules.
    static const uint8_t p1[11] = {1, 0, 1, 1, 1, 0, 1, 0, 0, 0, 0};
    static const uint8_t p2[11] = {0, 0, 0, 0, 1, 0, 1, 1, 1, 0, 1};
    for (int y = 0; y < dim; y++) {
        for (int x = 0; x + 11 <= dim; x++) {
            bool m1 = true, m2 = true;
            for (int i = 0; i < 11; i++) {
                uint8_t v = m[y * dim + x + i];
                if (v != p1[i]) m1 = false;
                if (v != p2[i]) m2 = false;
            }
            if (m1) penalty += 40;
            if (m2) penalty += 40;
        }
    }
    for (int x = 0; x < dim; x++) {
        for (int y = 0; y + 11 <= dim; y++) {
            bool m1 = true, m2 = true;
            for (int i = 0; i < 11; i++) {
                uint8_t v = m[(y + i) * dim + x];
                if (v != p1[i]) m1 = false;
                if (v != p2[i]) m2 = false;
            }
            if (m1) penalty += 40;
            if (m2) penalty += 40;
        }
    }
    // Rule 4: balance of dark and light modules.
    int dark = 0;
    for (int i = 0; i < dim * dim; i++) dark += m[i] ? 1 : 0;
    int percent = dark * 100 / (dim * dim);
    int diff = percent > 50 ? percent - 50 : 50 - percent;
    penalty += (diff / 5) * 10;
    return penalty;
}

} // namespace

int qr_encode_byte_l(const char *text, unsigned char *modules, size_t cap,
                     int *mask_out) {
    if (!text || !modules) return 0;
    size_t len = strlen(text);
    if (len == 0 || len > QR_CODE_MAX_BYTES) return 0;

    int version = 0;
    for (int v = 1; v <= QR_CODE_MAX_VERSION; v++) {
        int count_bits = v <= 9 ? 8 : 16;
        int need = 4 + count_bits + (int)len * 8;
        if (need <= data_codewords_for_version(v) * 8) {
            version = v;
            break;
        }
    }
    if (version == 0) return 0;
    const int dim = 17 + 4 * version;
    if (cap < (size_t)(dim * dim)) return 0;

    gf_init();
    const int data_total = data_codewords_for_version(version);
    uint8_t data_cw[kMaxDataCw];
    memset(data_cw, 0, sizeof(data_cw));
    int bit_pos = 0;
    auto append_bits = [&](unsigned value, int count) {
        for (int i = count - 1; i >= 0; i--) {
            if ((value >> i) & 1u)
                data_cw[bit_pos >> 3] |= (uint8_t)(1u << (7 - (bit_pos & 7)));
            bit_pos++;
        }
    };
    append_bits(0x4, 4); // byte mode
    append_bits((unsigned)len, version <= 9 ? 8 : 16);
    for (size_t i = 0; i < len; i++)
        append_bits((unsigned char)text[i], 8);

    int total_data_bits = data_total * 8;
    int term = total_data_bits - bit_pos;
    if (term > 4) term = 4;
    bit_pos += term;
    bit_pos = (bit_pos + 7) & ~7;
    bool pad_ec = true;
    for (int p = bit_pos / 8; p < data_total; p++) {
        data_cw[p] = pad_ec ? 0xEC : 0x11;
        pad_ec = !pad_ec;
    }

    const int raw = raw_codewords_for_version(version);
    const int num_blocks = kBlocks[version];
    const int ecc_len = kEccPerBlock[version];
    if (num_blocks > kMaxBlocks || ecc_len > kMaxEcc) return 0;
    const int num_short_blocks = num_blocks - raw % num_blocks;
    const int short_block_len = raw / num_blocks;
    const int short_data_len = short_block_len - ecc_len;
    if (short_data_len < 0 || short_data_len > kMaxBlockData) return 0;

    uint8_t block_data[kMaxBlocks][kMaxBlockData];
    uint8_t block_ecc[kMaxBlocks][kMaxEcc];
    memset(block_data, 0, sizeof(block_data));
    memset(block_ecc, 0, sizeof(block_ecc));
    int data_pos = 0;
    for (int b = 0; b < num_blocks; b++) {
        int dat_len = short_data_len + (b < num_short_blocks ? 0 : 1);
        if (dat_len > kMaxBlockData || data_pos + dat_len > data_total)
            return 0;
        memcpy(block_data[b], data_cw + data_pos, (size_t)dat_len);
        data_pos += dat_len;
        rs_parity(block_data[b], dat_len, ecc_len, block_ecc[b]);
    }
    if (data_pos != data_total) return 0;

    uint8_t codewords[kMaxCodeWords];
    memset(codewords, 0, sizeof(codewords));
    int cw = 0;
    int max_data_len = short_data_len +
                       (num_blocks > num_short_blocks ? 1 : 0);
    for (int i = 0; i < max_data_len; i++) {
        for (int b = 0; b < num_blocks; b++) {
            int dat_len = short_data_len + (b < num_short_blocks ? 0 : 1);
            if (i < dat_len) {
                if (cw >= kMaxCodeWords) return 0;
                codewords[cw++] = block_data[b][i];
            }
        }
    }
    for (int i = 0; i < ecc_len; i++) {
        for (int b = 0; b < num_blocks; b++) {
            if (cw >= kMaxCodeWords) return 0;
            codewords[cw++] = block_ecc[b][i];
        }
    }
    if (cw != raw) return 0;

    uint8_t candidate[QR_CODE_MAX_DIM * QR_CODE_MAX_DIM];
    uint8_t best[QR_CODE_MAX_DIM * QR_CODE_MAX_DIM];
    int best_mask = 0;
    int best_penalty = -1;
    for (int mask = 0; mask < 8; mask++) {
        build_symbol(version, mask, codewords, cw, candidate);
        int score = penalty_score(candidate, dim);
        if (best_penalty < 0 || score < best_penalty) {
            best_penalty = score;
            best_mask = mask;
            memcpy(best, candidate, (size_t)(dim * dim));
        }
    }
    memcpy(modules, best, (size_t)(dim * dim));
    if (mask_out) *mask_out = best_mask;
    return dim;
}
