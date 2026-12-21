#include "sha1.h"

#include <cstring>

static uint32_t rol(uint32_t v, int b) {
    return (v << b) | (v >> (32 - b));
}

static void sha1_block(Sha1 *c, const uint8_t *b) {
    uint32_t w[80];
    for (int i = 0; i < 16; i++) {
        w[i] = ((uint32_t)b[i * 4] << 24) | ((uint32_t)b[i * 4 + 1] << 16) |
               ((uint32_t)b[i * 4 + 2] << 8) | (uint32_t)b[i * 4 + 3];
    }
    for (int i = 16; i < 80; i++) {
        w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    }
    uint32_t a = c->h[0], b2 = c->h[1], c2 = c->h[2], d = c->h[3], e = c->h[4];
    for (int i = 0; i < 80; i++) {
        uint32_t f, k;
        if (i < 20) { f = (b2 & c2) | ((~b2) & d); k = 0x5A827999u; }
        else if (i < 40) { f = b2 ^ c2 ^ d; k = 0x6ED9EBA1u; }
        else if (i < 60) { f = (b2 & c2) | (b2 & d) | (c2 & d); k = 0x8F1BBCDCu; }
        else { f = b2 ^ c2 ^ d; k = 0xCA62C1D6u; }
        uint32_t t = rol(a, 5) + f + e + k + w[i];
        e = d; d = c2; c2 = rol(b2, 30); b2 = a; a = t;
    }
    c->h[0] += a; c->h[1] += b2; c->h[2] += c2; c->h[3] += d; c->h[4] += e;
}

void sha1_init(Sha1 *c) {
    c->h[0] = 0x67452301u;
    c->h[1] = 0xEFCDAB89u;
    c->h[2] = 0x98BADCFEu;
    c->h[3] = 0x10325476u;
    c->h[4] = 0xC3D2E1F0u;
    c->bits = 0;
    c->buf_len = 0;
}

void sha1_update(Sha1 *c, const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    c->bits += (uint64_t)len * 8;
    if (c->buf_len && len) {
        size_t need = 64 - c->buf_len;
        size_t take = len < need ? len : need;
        memcpy(c->buf + c->buf_len, p, take);
        c->buf_len += take;
        p += take;
        len -= take;
        if (c->buf_len == 64) {
            sha1_block(c, c->buf);
            c->buf_len = 0;
        }
    }
    while (len >= 64) {
        sha1_block(c, p);
        p += 64;
        len -= 64;
    }
    if (len) {
        memcpy(c->buf, p, len);
        c->buf_len = len;
    }
}

void sha1_final(Sha1 *c, uint8_t out[20]) {
    uint64_t bits = c->bits;
    size_t i = c->buf_len;
    c->buf[i++] = 0x80;
    if (i > 56) {
        memset(c->buf + i, 0, 64 - i);
        sha1_block(c, c->buf);
        i = 0;
    }
    memset(c->buf + i, 0, 56 - i);
    for (int j = 0; j < 8; j++) {
        c->buf[56 + j] = (uint8_t)(bits >> (56 - 8 * j));
    }
    sha1_block(c, c->buf);
    for (int j = 0; j < 5; j++) {
        out[j * 4] = (uint8_t)(c->h[j] >> 24);
        out[j * 4 + 1] = (uint8_t)(c->h[j] >> 16);
        out[j * 4 + 2] = (uint8_t)(c->h[j] >> 8);
        out[j * 4 + 3] = (uint8_t)c->h[j];
    }
}

static int hexval(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool sha1_hex_equal(const char *expected_hex, const uint8_t digest[20]) {
    if (!expected_hex || strlen(expected_hex) != 40) return false;
    for (int i = 0; i < 20; i++) {
        int hi = hexval(expected_hex[i * 2]);
        int lo = hexval(expected_hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) return false;
        if ((uint8_t)((hi << 4) | lo) != digest[i]) return false;
    }
    return true;
}
