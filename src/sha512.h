#pragma once

#include <cstddef>
#include <cstdint>

// Small SHA-512 (FIPS 180-4) for verifying Modrinth file digests.
// Host-testable and independent of libSceHttp/Orbis.
struct Sha512 {
    uint64_t h[8];
    uint64_t total_lo;
    uint64_t total_hi;
    uint8_t buf[128];
    size_t buf_len;
};

void sha512_init(Sha512 *c);
void sha512_update(Sha512 *c, const void *data, size_t len);
void sha512_final(Sha512 *c, uint8_t out[64]);

// Case-insensitive compare of a 128-hex-char string against a digest.
bool sha512_hex_equal(const char *expected_hex, const uint8_t digest[64]);
