#pragma once

// Minimal host-side Scene2D replacement for rendering/profiling the launcher
// UI with the real launcher_ui.h drawing code. Only compiled when
// LAUNCHER_HOST_PREVIEW is defined; never part of the PS4 package.

#include <cstdint>
#include <cstring>
#include <vector>
#include <ft2build.h>
#include FT_FREETYPE_H

struct Color {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

class Scene2D {
public:
    int width;
    int height;
    std::vector<uint32_t> pixels;

    Scene2D(int w, int h, int depth = 4)
        : width(w), height(h), pixels((size_t)w * (size_t)h, 0) {
        (void)depth;
    }

    void DrawRectangle(int x, int y, int w, int h, Color color) {
        if (w <= 0 || h <= 0) return;
        int x0 = x < 0 ? 0 : x;
        int y0 = y < 0 ? 0 : y;
        int x1 = x + w;
        int y1 = y + h;
        if (x1 > width) x1 = width;
        if (y1 > height) y1 = height;
        uint32_t p = 0x80000000u | ((uint32_t)color.r << 16) |
                     ((uint32_t)color.g << 8) | (uint32_t)color.b;
        for (int yy = y0; yy < y1; yy++) {
            uint32_t *row = &pixels[(size_t)yy * (size_t)width];
            for (int xx = x0; xx < x1; xx++) row[xx] = p;
        }
    }

    void DrawText(char *txt, FT_Face face, int startX, int startY,
                  Color bgColor, Color fgColor) {
        (void)bgColor;
        if (!txt || !txt[0] || !face) return;

        // Same bounded direct-mapped glyph bitmap cache as the PS4
        // text_render.cpp path: text shape/blend cost stays representative
        // instead of re-rasterizing FreeType outlines every frame.
        struct GlyphSlot {
            FT_Face face = nullptr;
            FT_UInt glyph = 0;
            unsigned ppem = 0;
            int rows = 0, cols = 0, pitch = 0;
            int left = 0, top = 0, advance = 0;
            bool valid = false;
            std::vector<unsigned char> bits;
        };
        static GlyphSlot cache[2048];

        const unsigned ppem = face->size
            ? (unsigned)face->size->metrics.y_ppem : 0u;
        const int lineHeight =
            face->size ? (int)(face->size->metrics.height >> 6) : 0;
        const unsigned fr = fgColor.r;
        const unsigned fgg = fgColor.g;
        const unsigned fgb = fgColor.b;
        int penX = 0;
        int penY = 0;
        const size_t len = std::strlen(txt);
        size_t pos = 0;
        while (pos < len) {
            const unsigned char c0 = (unsigned char)txt[pos++];
            uint32_t cp = c0;
            if (c0 >= 0xC2u && c0 <= 0xDFu && pos < len) {
                cp = ((uint32_t)(c0 & 0x1Fu) << 6) |
                     ((uint32_t)(unsigned char)txt[pos] & 0x3Fu);
                pos++;
            } else if (c0 >= 0xE0u && c0 <= 0xEFu && pos + 1 < len) {
                cp = ((uint32_t)(c0 & 0x0Fu) << 12) |
                     (((uint32_t)(unsigned char)txt[pos] & 0x3Fu) << 6) |
                     ((uint32_t)(unsigned char)txt[pos + 1] & 0x3Fu);
                pos += 2;
            } else if (c0 >= 0xF0u && c0 <= 0xF4u && pos + 2 < len) {
                cp = ((uint32_t)(c0 & 0x07u) << 18) |
                     (((uint32_t)(unsigned char)txt[pos] & 0x3Fu) << 12) |
                     (((uint32_t)(unsigned char)txt[pos + 1] & 0x3Fu) << 6) |
                     ((uint32_t)(unsigned char)txt[pos + 2] & 0x3Fu);
                pos += 3;
            }
            if (cp == '\n') {
                penX = 0;
                penY += lineHeight;
                continue;
            }
            FT_UInt gi = FT_Get_Char_Index(face, (FT_ULong)cp);
            if (gi == 0) continue;
            unsigned hash = (unsigned)gi * 2654435761u + ppem * 2246822519u;
            hash ^= hash >> 16;
            GlyphSlot &slot = cache[hash & 2047u];
            if (!slot.valid || slot.face != face || slot.glyph != gi ||
                slot.ppem != ppem) {
                if (FT_Load_Glyph(face, gi, FT_LOAD_DEFAULT) == 0 &&
                    FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL) == 0) {
                    FT_GlyphSlot g = face->glyph;
                    slot.face = face;
                    slot.glyph = gi;
                    slot.ppem = ppem;
                    slot.rows = (int)g->bitmap.rows;
                    slot.cols = (int)g->bitmap.width;
                    slot.pitch = slot.cols;
                    slot.left = g->bitmap_left;
                    slot.top = g->bitmap_top;
                    slot.advance = (int)(g->advance.x >> 6);
                    slot.bits.resize((size_t)slot.rows * (size_t)slot.cols);
                    if (slot.rows > 0 && slot.cols > 0 && g->bitmap.buffer) {
                        for (int y = 0; y < slot.rows; y++) {
                            std::memcpy(
                                &slot.bits[(size_t)y * (size_t)slot.cols],
                                g->bitmap.buffer +
                                    (ptrdiff_t)y * (ptrdiff_t)g->bitmap.pitch,
                                (size_t)slot.cols);
                        }
                    }
                    slot.valid = true;
                } else {
                    continue;
                }
            }
            const int rows = slot.rows;
            const int cols = slot.cols;
            const int ox = startX + penX + slot.left;
            const int oy = startY + penY - slot.top;
            if (rows > 0 && cols > 0 && !slot.bits.empty()) {
                if (ox < width && oy < height && ox + cols > 0 && oy + rows > 0) {
                    const int gy0 = oy < 0 ? -oy : 0;
                    const int gy1 = (oy + rows > height) ? height - oy : rows;
                    const int gx0 = ox < 0 ? -ox : 0;
                    const int gx1 = (ox + cols > width) ? width - ox : cols;
                    if (gy0 < gy1 && gx0 < gx1) {
                        for (int gy = gy0; gy < gy1; gy++) {
                            const unsigned char *srow =
                                &slot.bits[(size_t)gy * (size_t)cols];
                            uint32_t *drow =
                                &pixels[(size_t)(oy + gy) * (size_t)width];
                            for (int gx = gx0; gx < gx1; gx++) {
                                const unsigned a = srow[gx];
                                if (a == 0) continue;
                                const int dx = ox + gx;
                                uint32_t d = drow[dx];
                                unsigned dr = (d >> 16) & 0xffu;
                                unsigned dg = (d >> 8) & 0xffu;
                                unsigned db = d & 0xffu;
                                if (a >= 255u) {
                                    dr = fr;
                                    dg = fgg;
                                    db = fgb;
                                } else {
                                    const unsigned ia = 255u - a;
                                    dr = (fr * a + dr * ia + 127u) / 255u;
                                    dg = (fgg * a + dg * ia + 127u) / 255u;
                                    db = (fgb * a + db * ia + 127u) / 255u;
                                }
                                drow[dx] = 0x80000000u | (dr << 16) |
                                           (dg << 8) | db;
                            }
                        }
                    }
                }
            }
            penX += slot.advance;
        }
    }

    void DrawAlphaMask(const unsigned char *alpha, int mw, int mh,
                       int x, int y, Color fgColor) {
        if (!alpha || mw <= 0 || mh <= 0) return;
        int x0 = x < 0 ? 0 : x;
        int y0 = y < 0 ? 0 : y;
        int x1 = x + mw;
        int y1 = y + mh;
        if (x1 > width) x1 = width;
        if (y1 > height) y1 = height;
        if (x0 >= x1 || y0 >= y1) return;
        const unsigned fr = fgColor.r;
        const unsigned fgg = fgColor.g;
        const unsigned fgb = fgColor.b;
        for (int sy = y0 - y; sy < y1 - y; sy++) {
            const unsigned char *srow = alpha + (size_t)sy * (size_t)mw;
            uint32_t *drow = &pixels[(size_t)(y + sy) * (size_t)width];
            for (int sx = x0 - x; sx < x1 - x; sx++) {
                const unsigned a = srow[sx];
                if (a == 0) continue;
                uint32_t d = drow[x + sx];
                unsigned dr = (d >> 16) & 0xffu;
                unsigned dg = (d >> 8) & 0xffu;
                unsigned db = d & 0xffu;
                if (a >= 255u) {
                    dr = fr; dg = fgg; db = fgb;
                } else {
                    const unsigned ia = 255u - a;
                    dr = (fr * a + dr * ia + 127u) / 255u;
                    dg = (fgg * a + dg * ia + 127u) / 255u;
                    db = (fgb * a + db * ia + 127u) / 255u;
                }
                drow[x + sx] = 0x80000000u | (dr << 16) | (dg << 8) | db;
            }
        }
    }
};
