#include "sha512.h"

#include <cassert>
#include <cstdio>
#include <cstring>

static void digest_hex(const uint8_t d[64], char out[129]) {
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 64; i++) {
        out[i * 2] = hex[d[i] >> 4];
        out[i * 2 + 1] = hex[d[i] & 0x0f];
    }
    out[128] = '\0';
}

static void hash_text(const char *s, char out[129]) {
    Sha512 c;
    sha512_init(&c);
    sha512_update(&c, s, strlen(s));
    uint8_t d[64];
    sha512_final(&c, d);
    digest_hex(d, out);
}

int main(void) {
    char hex[129];
    hash_text("", hex);
    assert(strcmp(hex,
        "cf83e1357eefb8bdf1542850d66d8007d620e4050b5715dc83f4a921d36ce9ce"
        "47d0d13c5d85f2b0ff8318d2877eec2f63b931bd47417a81a538327af927da3e") == 0);
    hash_text("abc", hex);
    assert(strcmp(hex,
        "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a"
        "2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f") == 0);
    hash_text("hello", hex);
    assert(strcmp(hex,
        "9b71d224bd62f3785d96d46ad3ea3d73319bfbc2890caadae2dff72519673ca7"
        "2323c3d99ba5c11d7c7acc6e14b8c5da0c4663475c2e5c3adef46f73bcdec043") == 0);
    assert(sha512_hex_equal(hex, (const uint8_t *)0) == false);
    uint8_t digest[64];
    memset(digest, 0, sizeof(digest));
    assert(!sha512_hex_equal(hex, digest));
    // Chunked streaming over a >128-byte input matches one-shot.
    char data[500];
    for (int i = 0; i < (int)sizeof(data); i++)
        data[i] = (char)('a' + (i % 26));
    Sha512 one, chunked;
    sha512_init(&one);
    sha512_update(&one, data, sizeof(data));
    uint8_t d1[64], d2[64];
    sha512_final(&one, d1);
    sha512_init(&chunked);
    for (size_t off = 0; off < sizeof(data); off += 7)
        sha512_update(&chunked, data + off,
                      (sizeof(data) - off < 7) ? sizeof(data) - off : 7);
    sha512_final(&chunked, d2);
    assert(memcmp(d1, d2, sizeof(d1)) == 0);
    // Uppercase hex comparison is accepted; wrong length rejected.
    char upper[129];
    digest_hex(d1, upper);
    for (int i = 0; i < 128; i++)
        if (upper[i] >= 'a' && upper[i] <= 'f') upper[i] = (char)(upper[i] - 32);
    assert(sha512_hex_equal(upper, d1));
    assert(!sha512_hex_equal("abc", d1));
    printf("sha512_test: ok\n");
    return 0;
}
