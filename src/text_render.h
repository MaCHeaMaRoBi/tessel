#pragma once

#include <cstddef>
#include <cstdint>

#ifndef LAUNCHER_HOST_PREVIEW
#include "graphics.h"
#endif

// Decodes one codepoint from s[pos] (pos < len), advancing pos by 1..4 bytes.
// Invalid/truncated UTF-8 consumes one byte and yields U+FFFD; never reads
// past len. ASCII bytes decode to themselves.
inline uint32_t tessel_utf8_next(const char *s, size_t len, size_t &pos) {
    const unsigned char c0 = (unsigned char)s[pos];
    if (c0 < 0x80u) {
        pos += 1;
        return (uint32_t)c0;
    }
    const size_t avail = len - pos;
    if (c0 >= 0xC2u && c0 <= 0xDFu) {
        if (avail >= 2) {
            const unsigned char c1 = (unsigned char)s[pos + 1];
            if ((c1 & 0xC0u) == 0x80u) {
                pos += 2;
                return ((uint32_t)(c0 & 0x1Fu) << 6) | (uint32_t)(c1 & 0x3Fu);
            }
        }
        pos += 1;
        return 0xFFFDu;
    }
    if (c0 >= 0xE0u && c0 <= 0xEFu) {
        if (avail >= 3) {
            const unsigned char c1 = (unsigned char)s[pos + 1];
            const unsigned char c2 = (unsigned char)s[pos + 2];
            if ((c1 & 0xC0u) == 0x80u && (c2 & 0xC0u) == 0x80u) {
                const uint32_t cp = ((uint32_t)(c0 & 0x0Fu) << 12) |
                                    ((uint32_t)(c1 & 0x3Fu) << 6) |
                                    (uint32_t)(c2 & 0x3Fu);
                if (cp >= 0x800u && !(cp >= 0xD800u && cp <= 0xDFFFu)) {
                    pos += 3;
                    return cp;
                }
            }
        }
        pos += 1;
        return 0xFFFDu;
    }
    if (c0 >= 0xF0u && c0 <= 0xF4u) {
        if (avail >= 4) {
            const unsigned char c1 = (unsigned char)s[pos + 1];
            const unsigned char c2 = (unsigned char)s[pos + 2];
            const unsigned char c3 = (unsigned char)s[pos + 3];
            if ((c1 & 0xC0u) == 0x80u && (c2 & 0xC0u) == 0x80u &&
                (c3 & 0xC0u) == 0x80u) {
                const uint32_t cp = ((uint32_t)(c0 & 0x07u) << 18) |
                                    ((uint32_t)(c1 & 0x3Fu) << 12) |
                                    ((uint32_t)(c2 & 0x3Fu) << 6) |
                                    (uint32_t)(c3 & 0x3Fu);
                if (cp >= 0x10000u && cp <= 0x10FFFFu) {
                    pos += 4;
                    return cp;
                }
            }
        }
        pos += 1;
        return 0xFFFDu;
    }
    pos += 1;
    return 0xFFFDu;
}

// Renders UTF-8/ASCII text with FreeType into the active Scene2D frame buffer,
// alpha-blending each glyph coverage value over the existing pixel. The stock
// Scene2D::DrawText overwrites pixels with fg * coverage and ignores the
// background, which leaves dark/broken antialiased edges on coloured panels.
void tessel_draw_text_blended(Scene2D *scene, const char *text, FT_Face face,
                             int x, int baselineY, Color fg);

// Drop all cached glyph bitmaps and the cached FT_Face. Call before destroying
// the face or starting a fresh launcher UI after a game relaunch so stale
// bitmaps from a prior face/process are never reused.
void tessel_text_cache_reset(void);

// Draws an 8-bit alpha mask (width*height bytes, row-major) in fg color with
// the same per-pixel alpha blend as text. Placement is exact whole-pixel x/y;
// used for pre-rasterized Lucide icons and anti-aliased controller rings.
void tessel_draw_alpha_mask(Scene2D *scene, const unsigned char *alpha,
                            int width, int height, int x, int y, Color fg);

// Blits an RGBA image (4 bytes/pixel) scaled with nearest-neighbor into the
// active Scene2D frame buffer at dst_x/dst_y/dst_w/dst_h, clipped to the
// screen. Alpha-less screenshots are opaque; any alpha < 255 is blended over
// the existing pixel. Used by the launcher screenshot viewer.
bool tessel_blit_rgba_scaled(Scene2D *scene, const unsigned char *rgba,
                             int src_w, int src_h,
                             int dst_x, int dst_y, int dst_w, int dst_h);

// Copies the active Scene2D frame buffer (width * height * 4 bytes) into dst.
// Used to hand the rendered loading screen to a small scan-out buffer before
// Scene2D is torn down for the JVM launch.
bool tessel_copy_active_framebuffer(Scene2D *scene, void *dst, size_t dst_cap,
                                    size_t *out_bytes);
