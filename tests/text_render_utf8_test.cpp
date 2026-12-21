#include <cassert>
#include <cstdint>
#include <cstdio>

// Minimal host-side type stubs so text_render.h parses without the Orbis
// graphics/FreeType headers (only the inline UTF-8 decoder is exercised).
struct Scene2D;
typedef void *FT_Face;
struct Color { unsigned char r, g, b, a; };

#include "text_render.h"

int main(void) {
    size_t pos = 0;

    // ASCII.
    pos = 0;
    assert(tessel_utf8_next("A", 1, pos) == 0x41 && pos == 1);
    {
        const char *s = "abc";
        pos = 0;
        assert(tessel_utf8_next(s, 3, pos) == 'a' && pos == 1);
        assert(tessel_utf8_next(s, 3, pos) == 'b' && pos == 2);
        assert(tessel_utf8_next(s, 3, pos) == 'c' && pos == 3);
    }

    // Valid 2-byte.
    pos = 0;
    assert(tessel_utf8_next("\xC2\xA9", 2, pos) == 0x00A9 && pos == 2);
    pos = 0;
    assert(tessel_utf8_next("\xDF\xBF", 2, pos) == 0x07FF && pos == 2);

    // Valid 3-byte.
    pos = 0;
    assert(tessel_utf8_next("\xE2\x82\xAC", 3, pos) == 0x20AC && pos == 3);
    pos = 0;
    assert(tessel_utf8_next("\xEF\xBF\xBF", 3, pos) == 0xFFFF && pos == 3);

    // Valid 4-byte (including exact-size buffer without NUL terminator).
    pos = 0;
    assert(tessel_utf8_next("\xF0\x9F\x98\x80", 4, pos) == 0x1F600 && pos == 4);
    pos = 0;
    assert(tessel_utf8_next("\xF4\x8F\xBF\xBF", 4, pos) == 0x10FFFF && pos == 4);
    {
        const char raw[4] = {(char)0xF0, (char)0x9F, (char)0x98, (char)0x80};
        pos = 0;
        assert(tessel_utf8_next(raw, sizeof(raw), pos) == 0x1F600 && pos == 4);
    }

    // Truncated multi-byte sequences consume one byte and yield U+FFFD.
    pos = 0;
    assert(tessel_utf8_next("\xC2", 1, pos) == 0xFFFD && pos == 1);
    {
        const char s[] = "\xE2\x82";
        pos = 0;
        assert(tessel_utf8_next(s, 2, pos) == 0xFFFD && pos == 1);
        assert(tessel_utf8_next(s, 2, pos) == 0xFFFD && pos == 2);
    }
    {
        const char s[] = "\xF0\x9F\x98";
        pos = 0;
        assert(tessel_utf8_next(s, 3, pos) == 0xFFFD && pos == 1);
        assert(tessel_utf8_next(s, 3, pos) == 0xFFFD && pos == 2);
        assert(tessel_utf8_next(s, 3, pos) == 0xFFFD && pos == 3);
    }

    // Invalid leads, stray continuations, overlongs, surrogates, out of range.
    {
        const char s[] = "\xC0\x80";
        pos = 0;
        assert(tessel_utf8_next(s, 2, pos) == 0xFFFD && pos == 1);
        assert(tessel_utf8_next(s, 2, pos) == 0xFFFD && pos == 2);
    }
    {
        const char s[] = "\xC1\xBF";
        pos = 0;
        assert(tessel_utf8_next(s, 2, pos) == 0xFFFD && pos == 1);
        assert(tessel_utf8_next(s, 2, pos) == 0xFFFD && pos == 2);
    }
    {
        const char s[] = "\xE0\x80\x80";
        pos = 0;
        assert(tessel_utf8_next(s, 3, pos) == 0xFFFD && pos == 1);
        assert(tessel_utf8_next(s, 3, pos) == 0xFFFD && pos == 2);
        assert(tessel_utf8_next(s, 3, pos) == 0xFFFD && pos == 3);
    }
    {
        const char s[] = "\xED\xA0\x80"; // encodes U+D800 surrogate
        pos = 0;
        assert(tessel_utf8_next(s, 3, pos) == 0xFFFD && pos == 1);
        assert(tessel_utf8_next(s, 3, pos) == 0xFFFD && pos == 2);
        assert(tessel_utf8_next(s, 3, pos) == 0xFFFD && pos == 3);
    }
    {
        const char s[] = "\xF0\x80\x80\x80";
        pos = 0;
        assert(tessel_utf8_next(s, 4, pos) == 0xFFFD && pos == 1);
    }
    {
        const char s[] = "\xF4\x90\x80\x80"; // > U+10FFFF
        pos = 0;
        assert(tessel_utf8_next(s, 4, pos) == 0xFFFD && pos == 1);
    }
    {
        const char s[] = "\x80";
        pos = 0;
        assert(tessel_utf8_next(s, 1, pos) == 0xFFFD && pos == 1);
    }
    {
        const char s[] = "\xBF";
        pos = 0;
        assert(tessel_utf8_next(s, 1, pos) == 0xFFFD && pos == 1);
    }
    {
        const char s[] = "\xF5";
        pos = 0;
        assert(tessel_utf8_next(s, 1, pos) == 0xFFFD && pos == 1);
    }
    {
        const char s[] = "\xFF";
        pos = 0;
        assert(tessel_utf8_next(s, 1, pos) == 0xFFFD && pos == 1);
    }
    {
        const char s[] = "\xC2\x41"; // invalid continuation
        pos = 0;
        assert(tessel_utf8_next(s, 2, pos) == 0xFFFD && pos == 1);
        assert(tessel_utf8_next(s, 2, pos) == 0x41 && pos == 2);
    }
    {
        const char s[] = "\xE2\x28\xA1";
        pos = 0;
        assert(tessel_utf8_next(s, 3, pos) == 0xFFFD && pos == 1);
        assert(tessel_utf8_next(s, 3, pos) == 0x28 && pos == 2);
        assert(tessel_utf8_next(s, 3, pos) == 0xFFFD && pos == 3);
    }
    {
        const char s[] = "\xF0\x9F\x98\x41";
        pos = 0;
        assert(tessel_utf8_next(s, 4, pos) == 0xFFFD && pos == 1);
    }

    // Mixed string decode loop and truncated tail.
    {
        const char s[] = "A\xC2\xA9\xE2\x82\xAC\xF0\x9F\x98\x80\xFFZ";
        const uint32_t expect[] = {0x41, 0xA9, 0x20AC, 0x1F600, 0xFFFD, 'Z'};
        const size_t len = sizeof(s) - 1;
        pos = 0;
        for (size_t i = 0; i < sizeof(expect)/sizeof(expect[0]); i++) {
            assert(pos < len);
            assert(tessel_utf8_next(s, len, pos) == expect[i]);
            assert(pos <= len);
        }
        assert(pos == len);
    }
    {
        const char s[] = "A\xE2\x82";
        pos = 0;
        assert(tessel_utf8_next(s, 3, pos) == 'A' && pos == 1);
        assert(tessel_utf8_next(s, 3, pos) == 0xFFFD && pos == 2);
        assert(tessel_utf8_next(s, 3, pos) == 0xFFFD && pos == 3);
    }

    std::printf("text_render utf8 self-check OK\n");
    return 0;
}
