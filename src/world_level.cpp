#include "world_level.h"
#include "fs_util.h"

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

struct BitReader {
    const unsigned char *data;
    size_t size;
    size_t bit_pos;
    bool fail;

    BitReader(const unsigned char *d, size_t n)
        : data(d), size(n), bit_pos(0), fail(false) {}

    bool bit(unsigned *out) {
        if (fail || bit_pos >= size * 8) {
            fail = true;
            return false;
        }
        *out = (unsigned)((data[bit_pos >> 3] >> (bit_pos & 7)) & 1u);
        bit_pos++;
        return true;
    }

    bool bits(unsigned n, unsigned *out) {
        if (n > 16) {
            fail = true;
            return false;
        }
        unsigned v = 0;
        for (unsigned i = 0; i < n; i++) {
            unsigned b = 0;
            if (!bit(&b)) return false;
            v |= b << i;
        }
        *out = v;
        return true;
    }

    void align_byte() {
        size_t rem = bit_pos & 7u;
        if (rem) bit_pos += 8u - rem;
    }

    size_t byte_pos() const { return (bit_pos + 7u) / 8u; }
};

struct HuffTable {
    unsigned short count[16];
    unsigned short symbols[288];

    void reset() {
        memset(count, 0, sizeof(count));
        memset(symbols, 0, sizeof(symbols));
    }
};

int huff_decode(BitReader &br, const HuffTable &t) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= 15; len++) {
        unsigned b = 0;
        if (!br.bit(&b)) return -1;
        code |= (int)b;
        int count = (int)t.count[len];
        if (code - count < first) {
            int sym_index = index + (code - first);
            if (sym_index < 0 || sym_index >= (int)(sizeof(t.symbols) / sizeof(t.symbols[0])))
                return -1;
            return (int)t.symbols[sym_index];
        }
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

bool build_huff(HuffTable &t, const unsigned char *lengths, int n) {
    t.reset();
    if (n <= 0 || n > (int)(sizeof(t.symbols) / sizeof(t.symbols[0]))) return false;
    for (int i = 0; i < n; i++) {
        if (lengths[i] > 15) return false;
        t.count[lengths[i]]++;
    }
    int left = 1;
    for (int len = 1; len <= 15; len++) {
        left <<= 1;
        left -= (int)t.count[len];
        if (left < 0) return false;
    }
    unsigned short offs[16];
    offs[0] = 0;
    offs[1] = 0;
    for (int len = 1; len < 15; len++)
        offs[len + 1] = (unsigned short)(offs[len] + t.count[len]);
    for (int i = 0; i < n; i++) {
        if (!lengths[i]) continue;
        t.symbols[offs[lengths[i]]++] = (unsigned short)i;
    }
    return true;
}

bool emit_byte(std::vector<unsigned char> &out, unsigned char b) {
    if (out.size() >= WORLD_LEVEL_MAX_OUTPUT) return false;
    out.push_back(b);
    return true;
}

bool inflate_block_stored(BitReader &br, std::vector<unsigned char> &out) {
    br.align_byte();
    unsigned len = 0, nlen = 0;
    unsigned lo = 0, hi = 0;
    if (!br.bits(8, &lo) || !br.bits(8, &hi)) return false;
    len = lo | (hi << 8);
    if (!br.bits(8, &lo) || !br.bits(8, &hi)) return false;
    nlen = lo | (hi << 8);
    if (((~len) & 0xFFFFu) != nlen) return false;
    if (len > WORLD_LEVEL_MAX_OUTPUT - out.size()) return false;
    size_t pos = br.byte_pos();
    if (pos + (size_t)len > br.size) return false;
    for (unsigned i = 0; i < len; i++) out.push_back(br.data[pos + i]);
    br.bit_pos = (pos + len) * 8u;
    return true;
}

bool inflate_block_huff(BitReader &br, std::vector<unsigned char> &out,
                        const HuffTable &litlen, const HuffTable &dist) {
    static const unsigned short len_base[29] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
        35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
    };
    static const unsigned char len_extra[29] = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
        3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
    };
    static const unsigned short dist_base[30] = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
        257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
        8193, 12289, 16385, 24577
    };
    static const unsigned char dist_extra[30] = {
        0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
        7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
    };
    for (;;) {
        int sym = huff_decode(br, litlen);
        if (sym < 0) return false;
        if (sym < 256) {
            if (!emit_byte(out, (unsigned char)sym)) return false;
        } else if (sym == 256) {
            return true;
        } else {
            if (sym < 257 || sym > 285) return false;
            int li = sym - 257;
            unsigned extra = 0;
            if (!br.bits(len_extra[li], &extra)) return false;
            unsigned length = len_base[li] + extra;
            int dsym = huff_decode(br, dist);
            if (dsym < 0 || dsym > 29) return false;
            if (!br.bits(dist_extra[dsym], &extra)) return false;
            size_t distance = (size_t)dist_base[dsym] + extra;
            if (distance == 0 || distance > out.size()) return false;
            if (length > WORLD_LEVEL_MAX_OUTPUT - out.size()) return false;
            for (unsigned i = 0; i < length; i++) {
                unsigned char b = out[out.size() - distance];
                out.push_back(b);
            }
        }
    }
}

bool inflate_raw(const unsigned char *data, size_t len,
                 std::vector<unsigned char> &out) {
    BitReader br(data, len);
    bool final_block = false;
    int blocks = 0;
    while (!final_block) {
        if (++blocks > 4096) return false;
        unsigned bfinal = 0, btype = 0;
        if (!br.bits(1, &bfinal) || !br.bits(2, &btype)) return false;
        final_block = bfinal != 0;
        if (btype == 0) {
            if (!inflate_block_stored(br, out)) return false;
        } else if (btype == 1 || btype == 2) {
            unsigned char litlen_lens[288];
            unsigned char dist_lens[32];
            memset(litlen_lens, 0, sizeof(litlen_lens));
            memset(dist_lens, 0, sizeof(dist_lens));
            int nlit = 0, ndist = 0;
            if (btype == 1) {
                for (int i = 0; i <= 143; i++) litlen_lens[i] = 8;
                for (int i = 144; i <= 255; i++) litlen_lens[i] = 9;
                for (int i = 256; i <= 279; i++) litlen_lens[i] = 7;
                for (int i = 280; i <= 287; i++) litlen_lens[i] = 8;
                for (int i = 0; i < 32; i++) dist_lens[i] = 5;
                nlit = 288;
                ndist = 32;
            } else {
                unsigned hlit = 0, hdist = 0, hclen = 0;
                if (!br.bits(5, &hlit) || !br.bits(5, &hdist) ||
                    !br.bits(4, &hclen))
                    return false;
                int nlit_dyn = (int)hlit + 257;
                int ndist_dyn = (int)hdist + 1;
                int nclen = (int)hclen + 4;
                if (nlit_dyn > 286 || ndist_dyn > 32) return false;
                static const unsigned char cl_order[19] = {
                    16, 17, 18, 0, 8, 7, 9, 6, 10, 5,
                    11, 4, 12, 3, 13, 2, 14, 1, 15
                };
                unsigned char cl_lens[19];
                memset(cl_lens, 0, sizeof(cl_lens));
                for (int i = 0; i < nclen; i++) {
                    unsigned v = 0;
                    if (!br.bits(3, &v)) return false;
                    cl_lens[cl_order[i]] = (unsigned char)v;
                }
                HuffTable cl;
                if (!build_huff(cl, cl_lens, 19)) return false;
                unsigned char lengths[288 + 32];
                memset(lengths, 0, sizeof(lengths));
                int total = nlit_dyn + ndist_dyn;
                int idx = 0;
                while (idx < total) {
                    int sym = huff_decode(br, cl);
                    if (sym < 0) return false;
                    if (sym <= 15) {
                        lengths[idx++] = (unsigned char)sym;
                    } else if (sym == 16) {
                        if (idx == 0) return false;
                        unsigned rep = 0;
                        if (!br.bits(2, &rep)) return false;
                        rep += 3;
                        unsigned char prev = lengths[idx - 1];
                        if (idx + (int)rep > total) return false;
                        for (unsigned j = 0; j < rep; j++) lengths[idx++] = prev;
                    } else if (sym == 17) {
                        unsigned rep = 0;
                        if (!br.bits(3, &rep)) return false;
                        rep += 3;
                        if (idx + (int)rep > total) return false;
                        for (unsigned j = 0; j < rep; j++) lengths[idx++] = 0;
                    } else if (sym == 18) {
                        unsigned rep = 0;
                        if (!br.bits(7, &rep)) return false;
                        rep += 11;
                        if (idx + (int)rep > total) return false;
                        for (unsigned j = 0; j < rep; j++) lengths[idx++] = 0;
                    } else {
                        return false;
                    }
                }
                nlit = nlit_dyn;
                ndist = ndist_dyn;
                memcpy(litlen_lens, lengths, (size_t)nlit);
                memcpy(dist_lens, lengths + nlit, (size_t)ndist);
            }
            HuffTable litlen, dist;
            if (!build_huff(litlen, litlen_lens, nlit)) return false;
            if (!build_huff(dist, dist_lens, ndist)) return false;
            if (!inflate_block_huff(br, out, litlen, dist)) return false;
        } else {
            return false;
        }
    }
    return true;
}

bool gzip_decompress(const unsigned char *data, size_t len,
                     std::vector<unsigned char> &out) {
    out.clear();
    if (!data || len < 18 || len > WORLD_LEVEL_MAX_INPUT) return false;
    if (data[0] != 0x1f || data[1] != 0x8b || data[2] != 8) return false;
    unsigned char flags = data[3];
    if (flags & 0xE0u) return false;
    size_t pos = 10;
    if (flags & 0x04u) { // FEXTRA
        if (pos + 2 > len) return false;
        size_t xlen = (size_t)data[pos] | ((size_t)data[pos + 1] << 8);
        pos += 2;
        if (xlen > len - pos) return false;
        pos += xlen;
    }
    if (flags & 0x08u) { // FNAME
        while (pos < len && data[pos] != 0) pos++;
        if (pos >= len) return false;
        pos++;
    }
    if (flags & 0x10u) { // FCOMMENT
        while (pos < len && data[pos] != 0) pos++;
        if (pos >= len) return false;
        pos++;
    }
    if (flags & 0x02u) { // FHCRC
        if (pos + 2 > len) return false;
        pos += 2;
    }
    if (pos >= len) return false;
    if (!inflate_raw(data + pos, len - pos, out)) return false;
    if (out.size() > WORLD_LEVEL_MAX_OUTPUT) return false;
    // Gzip trailers are the last 8 bytes of the stream (CRC32 + ISIZE); we only
    // need ISIZE for a cheap truncation/size sanity check.
    if (len < 8) return false;
    const unsigned char *tr = data + len - 8;
    uint32_t isize = (uint32_t)tr[4] | ((uint32_t)tr[5] << 8) |
                     ((uint32_t)tr[6] << 16) | ((uint32_t)tr[7] << 24);
    if (isize != (uint32_t)(out.size() & 0xFFFFFFFFu)) return false;
    return true;
}

struct NbtReader {
    const unsigned char *p;
    size_t len;
    size_t pos;

    NbtReader(const unsigned char *d, size_t n) : p(d), len(n), pos(0) {}

    bool byte(unsigned char *out) {
        if (pos >= len) return false;
        *out = p[pos++];
        return true;
    }
    bool u16(unsigned *out) {
        if (len - pos < 2) return false;
        *out = ((unsigned)p[pos] << 8) | (unsigned)p[pos + 1];
        pos += 2;
        return true;
    }
    bool u32(uint32_t *out) {
        if (len - pos < 4) return false;
        *out = ((uint32_t)p[pos] << 24) | ((uint32_t)p[pos + 1] << 16) |
               ((uint32_t)p[pos + 2] << 8) | (uint32_t)p[pos + 3];
        pos += 4;
        return true;
    }
    bool u64(uint64_t *out) {
        if (len - pos < 8) return false;
        uint64_t v = 0;
        for (int i = 0; i < 8; i++) v = (v << 8) | p[pos + i];
        pos += 8;
        *out = v;
        return true;
    }
    bool skip(size_t n) {
        if (n > len - pos) return false;
        pos += n;
        return true;
    }
    bool read_string_bounded(char *out, size_t out_sz, bool keep) {
        unsigned n = 0;
        if (!u16(&n)) return false;
        if (n > 65535 || n > len - pos) return false;
        if (keep) {
            size_t copy = n < out_sz - 1 ? n : out_sz - 1;
            for (size_t i = 0; i < copy; i++) {
                unsigned char c = p[pos + i];
                if (c < 0x20 || c == 0x7f) c = '?';
                out[i] = (char)c;
            }
            out[copy] = '\0';
        }
        pos += n;
        return true;
    }
};

bool skip_nbt_payload(NbtReader &r, unsigned char type, int depth);

bool skip_nbt_list(NbtReader &r, int depth) {
    unsigned char elem = 0;
    uint32_t count = 0;
    if (!r.byte(&elem) || !r.u32(&count)) return false;
    if (count > 1000000u) return false;
    if (elem == 0) return count == 0;
    if (count > 65536u && (elem == 7 || elem == 11 || elem == 12)) {
        // still bounded by input length checks in skip calls
    }
    for (uint32_t i = 0; i < count; i++)
        if (!skip_nbt_payload(r, elem, depth + 1)) return false;
    return true;
}

bool skip_nbt_payload(NbtReader &r, unsigned char type, int depth) {
    if (depth > 16) return false;
    switch (type) {
    case 0: return true;
    case 1: return r.skip(1);
    case 2: return r.skip(2);
    case 3: return r.skip(4);
    case 4: return r.skip(8);
    case 5: return r.skip(4);
    case 6: return r.skip(8);
    case 7: {
        uint32_t n = 0;
        if (!r.u32(&n) || n > 16u * 1024u * 1024u) return false;
        return r.skip(n);
    }
    case 8: return r.read_string_bounded(NULL, 0, false);
    case 9: return skip_nbt_list(r, depth);
    case 10: {
        for (;;) {
            unsigned char t = 0;
            if (!r.byte(&t)) return false;
            if (t == 0) return true;
            if (t > 12) return false;
            if (!r.read_string_bounded(NULL, 0, false)) return false;
            if (!skip_nbt_payload(r, t, depth + 1)) return false;
        }
    }
    case 11: {
        uint32_t n = 0;
        if (!r.u32(&n) || n > 16u * 1024u * 1024u) return false;
        return r.skip((size_t)n * 4u);
    }
    case 12: {
        uint32_t n = 0;
        if (!r.u32(&n) || n > 16u * 1024u * 1024u) return false;
        return r.skip((size_t)n * 8u);
    }
    default: return false;
    }
}

bool parse_data_compound(NbtReader &r, int depth, WorldLevelMeta *meta) {
    if (depth > 16) return false;
    for (;;) {
        unsigned char t = 0;
        if (!r.byte(&t)) return false;
        if (t == 0) return true;
        if (t > 12) return false;
        unsigned name_len = 0;
        size_t name_pos = r.pos;
        if (!r.u16(&name_len)) return false;
        if (name_len > 65535 || name_len > r.len - r.pos) return false;
        r.pos += name_len;
        if (t == 8 && name_len == 9 && memcmp(r.p + name_pos + 2, "LevelName", 9) == 0) {
            if (!r.read_string_bounded(meta->name, sizeof(meta->name), true))
                return false;
            meta->has_name = meta->name[0] != '\0';
        } else if (t == 4 && name_len == 10 &&
                   memcmp(r.p + name_pos + 2, "LastPlayed", 10) == 0) {
            uint64_t v = 0;
            if (!r.u64(&v)) return false;
            int64_t sv = (int64_t)v;
            if (sv > 0) {
                meta->last_played_ms = (long long)sv;
                meta->has_last_played = true;
            }
        } else {
            if (!skip_nbt_payload(r, t, depth + 1)) return false;
        }
    }
}

bool parse_nbt_root(NbtReader &r, WorldLevelMeta *meta) {
    unsigned char root_type = 0;
    if (!r.byte(&root_type) || root_type != 10) return false;
    if (!r.read_string_bounded(NULL, 0, false)) return false;
    for (;;) {
        unsigned char t = 0;
        if (!r.byte(&t)) return false;
        if (t == 0) return true;
        if (t > 12) return false;
        unsigned name_len = 0;
        if (!r.u16(&name_len)) return false;
        if (name_len > 65535 || name_len > r.len - r.pos) return false;
        if (t == 10 && name_len == 4 && memcmp(r.p + r.pos, "Data", 4) == 0) {
            r.pos += name_len;
            if (!parse_data_compound(r, 1, meta)) return false;
        } else {
            r.pos += name_len;
            if (!skip_nbt_payload(r, t, 1)) return false;
        }
    }
}

} // namespace

bool world_level_parse(const unsigned char *data, size_t len,
                       WorldLevelMeta *out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    if (!data || len == 0) return false;
    std::vector<unsigned char> raw;
    if (!gzip_decompress(data, len, raw)) return false;
    NbtReader r(raw.data(), raw.size());
    WorldLevelMeta meta;
    memset(&meta, 0, sizeof(meta));
    if (!parse_nbt_root(r, &meta)) return false;
    *out = meta;
    return true;
}

bool world_level_read(const char *world_dir, WorldLevelMeta *out) {
    if (out) memset(out, 0, sizeof(*out));
    if (!world_dir || !world_dir[0] || !out) return false;
    char path[1024];
    int n = snprintf(path, sizeof(path), "%s/level.dat", world_dir);
    if (n <= 0 || (size_t)n >= sizeof(path)) return false;
    struct stat st;
    if (lstat(path, &st) != 0) return false;
    unsigned short mode = tessel_stat_mode_bits(&st);
    if (!S_ISREG((mode_t)mode)) return false;
    long long sz = 0;
    if (!tessel_file_size(path, &sz) || sz <= 0 ||
        (unsigned long long)sz > WORLD_LEVEL_MAX_INPUT)
        return false;
    int flags = O_RDONLY;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    int fd = open(path, flags);
    if (fd < 0) return false;
    std::vector<unsigned char> buf((size_t)sz);
    size_t got = 0;
    bool ok = true;
    while (got < buf.size()) {
        ssize_t r = read(fd, buf.data() + got, buf.size() - got);
        if (r < 0) {
            if (errno == EINTR) continue;
            ok = false;
            break;
        }
        if (r == 0) {
            ok = false;
            break;
        }
        got += (size_t)r;
    }
    if (close(fd) != 0) ok = false;
    if (!ok) return false;
    return world_level_parse(buf.data(), buf.size(), out);
}
