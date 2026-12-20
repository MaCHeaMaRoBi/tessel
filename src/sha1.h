#pragma once

#include <cstddef>
#include <cstdint>

// Small SHA-1 (FIPS 180-4) for verifying files against Mojang's published
// digests. Not used for any security-sensitive secret.
struct Sha1 {
    uint32_t h[5];
    uint64_t bits;
    uint8_t buf[64];
    size_t buf_len;
};

void sha1_init(Sha1 *c);
void sha1_update(Sha1 *c, const void *data, size_t len);
void sha1_final(Sha1 *c, uint8_t out[20]);

// Case-insensitive compare of a 40-hex-char string against a digest.
bool sha1_hex_equal(const char *expected_hex, const uint8_t digest[20]);
