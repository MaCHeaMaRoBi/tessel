#include "world_level.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

static const unsigned char fixed_gz[] = { 0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xe3, 0x62, 0x60, 0xe0, 0x62, 0x60, 0x71, 0x49, 0x2c, 0x49, 0xe4, 0x60, 0xe0, 0xf4, 0x49, 0x2d, 0x4b, 0xcd, 0xf1, 0x4b, 0xcc, 0x4d, 0x65, 0xe0, 0xf0, 0xad, 0x54, 0x08, 0xcf, 0x2f, 0xca, 0x49, 0x61, 0x61, 0xe0, 0xf2, 0x49, 0x2c, 0x2e, 0x09, 0xc8, 0x49, 0xac, 0x4c, 0x4d, 0x61, 0x60, 0x60, 0xec, 0x3e, 0xff, 0x34, 0x83, 0x81, 0x99, 0x81, 0xd5, 0xbf, 0x24, 0x23, 0xb5, 0x88, 0x81, 0x81, 0x81, 0x9d, 0x81, 0x01, 0x00, 0xc9, 0x1f, 0x65, 0x9a, 0x43, 0x00, 0x00, 0x00 };
    const unsigned fixed_gz_len = sizeof(fixed_gz);
static const unsigned char dynamic_gz[] = { 0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0x75, 0x52, 0x5d, 0x4e, 0xc4, 0x20, 0x10, 0x1e, 0xe3, 0xc6, 0x9f, 0x26, 0x7a, 0x06, 0x8e, 0xe2, 0xc3, 0xc6, 0x07, 0xb3, 0x31, 0xbe, 0xf9, 0x3c, 0x5b, 0x26, 0x2d, 0x91, 0x42, 0x43, 0x69, 0x37, 0x3d, 0x83, 0x87, 0xf3, 0x18, 0x5e, 0x43, 0xa0, 0x14, 0xfa, 0xb3, 0xbe, 0x50, 0xa0, 0xf3, 0xfd, 0x0d, 0x53, 0x00, 0x14, 0x70, 0x38, 0xa2, 0xc5, 0x07, 0x78, 0x3c, 0xd1, 0x40, 0xf2, 0x1d, 0x1b, 0x82, 0xa7, 0xe3, 0xa8, 0xb0, 0x11, 0x25, 0xfb, 0xd4, 0x46, 0xf2, 0x03, 0x14, 0x27, 0xec, 0xec, 0x87, 0xc4, 0x91, 0x38, 0xc0, 0xcd, 0xf7, 0xcf, 0xef, 0xdb, 0xcb, 0x3d, 0xdc, 0xbd, 0x0a, 0x29, 0xc9, 0x00, 0xdc, 0x3e, 0x73, 0x47, 0xc0, 0x0c, 0x55, 0x42, 0xab, 0xf9, 0x23, 0xd4, 0x40, 0xca, 0x6a, 0x33, 0xb2, 0xd6, 0xe3, 0x0c, 0xb3, 0xa2, 0x21, 0xd6, 0xb5, 0x78, 0x51, 0x8c, 0x14, 0x67, 0xad, 0xee, 0x84, 0xf5, 0x85, 0xfe, 0x10, 0xf0, 0x8a, 0x6c, 0xed, 0xea, 0x62, 0x79, 0x67, 0xd1, 0x32, 0xe4, 0x03, 0xaa, 0x92, 0x1a, 0xc7, 0xc4, 0x06, 0xa7, 0x86, 0x15, 0x2d, 0x88, 0x3b, 0x6b, 0xb4, 0xaa, 0x6a, 0x2d, 0x39, 0xeb, 0x4a, 0x6d, 0xe8, 0xac, 0xd1, 0xf0, 0x54, 0x37, 0x49, 0x05, 0x66, 0xe9, 0x83, 0x2d, 0x81, 0xb9, 0xfa, 0x42, 0x18, 0x54, 0x97, 0x4a, 0x41, 0x7a, 0xa6, 0x49, 0x76, 0x92, 0x56, 0xbc, 0x39, 0x0b, 0xed, 0x02, 0x4d, 0xeb, 0x24, 0x10, 0x7f, 0xcc, 0x94, 0xf1, 0x58, 0xd6, 0xbd, 0xfa, 0x4a, 0x74, 0xfb, 0x14, 0xc9, 0xef, 0x4e, 0x61, 0x61, 0x73, 0x65, 0x29, 0x63, 0x63, 0xcb, 0xf2, 0xc5, 0xd5, 0x8c, 0x91, 0x6e, 0x15, 0x71, 0xdf, 0xaf, 0x29, 0x89, 0x73, 0xd1, 0x97, 0xb6, 0x37, 0x73, 0xff, 0xf2, 0xf9, 0xff, 0x04, 0x4b, 0x9f, 0x79, 0xbb, 0x73, 0x79, 0xfd, 0xb9, 0xb2, 0xc0, 0x64, 0x60, 0xd3, 0x3d, 0x3f, 0x1d, 0x5b, 0x27, 0x61, 0x92, 0xc2, 0x72, 0xa5, 0x77, 0x5b, 0x9b, 0x9e, 0x20, 0x19, 0x70, 0x4d, 0x0c, 0xb8, 0x34, 0x7c, 0xfb, 0x78, 0xd9, 0xb6, 0x47, 0xc6, 0x61, 0x9e, 0x4d, 0xc5, 0x77, 0xce, 0xa3, 0x6b, 0x85, 0x1d, 0x57, 0xd3, 0xeb, 0xf7, 0x00, 0x7f, 0xf6, 0xe2, 0xff, 0x18, 0x57, 0x03, 0x00, 0x00 };
    const unsigned dynamic_gz_len = sizeof(dynamic_gz);

static void put_u16(std::vector<unsigned char> &v, unsigned x) {
    v.push_back((unsigned char)(x >> 8));
    v.push_back((unsigned char)x);
}
static void put_u32(std::vector<unsigned char> &v, unsigned x) {
    v.push_back((unsigned char)(x >> 24));
    v.push_back((unsigned char)(x >> 16));
    v.push_back((unsigned char)(x >> 8));
    v.push_back((unsigned char)x);
}
static void put_u64(std::vector<unsigned char> &v, unsigned long long x) {
    for (int i = 7; i >= 0; i--) v.push_back((unsigned char)(x >> (i * 8)));
}
static void put_str(std::vector<unsigned char> &v, const char *s) {
    put_u16(v, (unsigned)strlen(s));
    for (const char *p = s; *p; p++) v.push_back((unsigned char)*p);
}
static std::vector<unsigned char> make_nbt(const char *name, long long last,
                                           bool include_data = true) {
    std::vector<unsigned char> v;
    v.push_back(10); put_str(v, "");
    if (include_data) {
        v.push_back(10); put_str(v, "Data");
        if (name) {
            v.push_back(8); put_str(v, "LevelName"); put_str(v, name);
        }
        if (last != 0) {
            v.push_back(4); put_str(v, "LastPlayed");
            put_u64(v, (unsigned long long)last);
        }
        v.push_back(3); put_str(v, "Other"); put_u32(v, 7);
        v.push_back(0);
    }
    v.push_back(0);
    return v;
}
static std::vector<unsigned char> make_stored_gzip(const std::vector<unsigned char> &payload, bool bad_isize = false) {
    std::vector<unsigned char> gz = {0x1f,0x8b,0x08,0x00,0,0,0,0,0,0xff};
    size_t off = 0;
    while (off < payload.size()) {
        size_t n = payload.size() - off;
        if (n > 65535) n = 65535;
        bool last = off + n == payload.size();
        gz.push_back(last ? 1 : 0);
        gz.push_back((unsigned char)(n & 0xff));
        gz.push_back((unsigned char)((n >> 8) & 0xff));
        unsigned nlen = (~(unsigned)n) & 0xffff;
        gz.push_back((unsigned char)(nlen & 0xff));
        gz.push_back((unsigned char)((nlen >> 8) & 0xff));
        gz.insert(gz.end(), payload.begin() + off, payload.begin() + off + n);
        off += n;
    }
    unsigned isize = (unsigned)payload.size();
    if (bad_isize) isize++;
    gz.push_back(0); gz.push_back(0); gz.push_back(0); gz.push_back(0);
    gz.push_back((unsigned char)isize);
    gz.push_back((unsigned char)(isize >> 8));
    gz.push_back((unsigned char)(isize >> 16));
    gz.push_back((unsigned char)(isize >> 24));
    return gz;
}

int main(void) {
    WorldLevelMeta m;
    // Fixed-Huffman fixture.
    memset(&m, 0x7f, sizeof(m));
    assert(world_level_parse(fixed_gz, fixed_gz_len, &m));
    assert(m.has_name && strcmp(m.name, "My World") == 0);
    assert(m.has_last_played && m.last_played_ms == 1700000000000LL);

    // Dynamic-Huffman fixture.
    assert(world_level_parse(dynamic_gz, dynamic_gz_len, &m));
    assert(m.has_name && strcmp(m.name, "Dynamic World") == 0);
    assert(m.has_last_played && m.last_played_ms == 1700000123456LL);

    // Stored-block gzip with control characters and empty metadata.
    auto nbt = make_nbt("A\nB", 12345);
    auto gz = make_stored_gzip(nbt);
    assert(world_level_parse(gz.data(), gz.size(), &m));
    assert(m.has_name && strcmp(m.name, "A?B") == 0);
    assert(m.last_played_ms == 12345);

    nbt = make_nbt(NULL, 0);
    gz = make_stored_gzip(nbt);
    assert(world_level_parse(gz.data(), gz.size(), &m));
    assert(!m.has_name && !m.has_last_played && m.last_played_ms == 0);

    // Missing Data is still a parsed root, with no metadata.
    nbt = make_nbt(NULL, 0, false);
    gz = make_stored_gzip(nbt);
    assert(world_level_parse(gz.data(), gz.size(), &m));
    assert(!m.has_name && !m.has_last_played);

    // Corrupt inputs fail cleanly.
    assert(!world_level_parse(NULL, 0, &m));
    assert(!world_level_parse(fixed_gz, 5, &m));
    std::vector<unsigned char> bad(fixed_gz, fixed_gz + fixed_gz_len);
    bad[0] = 0;
    assert(!world_level_parse(bad.data(), bad.size(), &m));
    bad.assign(fixed_gz, fixed_gz + fixed_gz_len);
    bad.resize(bad.size() - 3);
    assert(!world_level_parse(bad.data(), bad.size(), &m));
    nbt = make_nbt("Bad", 1);
    gz = make_stored_gzip(nbt, true);
    assert(!world_level_parse(gz.data(), gz.size(), &m));
    // Declared NBT string longer than remaining bytes.
    nbt = make_nbt("X", 1);
    // Truncate before root End by removing a byte from the decompressed payload.
    nbt.pop_back();
    gz = make_stored_gzip(nbt);
    assert(!world_level_parse(gz.data(), gz.size(), &m));

    // Decompressed output cap: 262145 bytes of valid-looking output must fail.
    std::vector<unsigned char> huge(262145, 0x41);
    gz = make_stored_gzip(huge);
    assert(!world_level_parse(gz.data(), gz.size(), &m));

    // File read path and symlink refusal.
    char root[] = "/tmp/tessel_world_level_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char world[512], lvl[600], link[600];
    snprintf(world, sizeof(world), "%s/w", root);
    assert(mkdir(world, 0755) == 0);
    snprintf(lvl, sizeof(lvl), "%s/level.dat", world);
    FILE *f = fopen(lvl, "wb");
    assert(f);
    assert(fwrite(fixed_gz, 1, fixed_gz_len, f) == fixed_gz_len);
    fclose(f);
    assert(world_level_read(world, &m));
    assert(m.has_name && strcmp(m.name, "My World") == 0);
    assert(m.last_played_ms == 1700000000000LL);
    // Missing level.dat.
    assert(!world_level_read("/tmp/tessel_world_level_no_such_dir", &m));
    // Symlink level.dat must be rejected.
    snprintf(link, sizeof(link), "%s/level.link", world);
    remove(lvl);
    assert(symlink("/etc/passwd", lvl) == 0);
    assert(!world_level_read(world, &m));
    remove(lvl);
    char cmd[600];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", root);
    assert(system(cmd) == 0);

    std::printf("world_level_test OK\n");
    return 0;
}
