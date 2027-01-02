// Alpha-blended text rendering for the launcher Scene2D frame buffer.
// Own implementation; uses Scene2D's public frame-buffer layout via its
// declared private fields in this translation unit.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

// Scene2D keeps its frame-buffer fields private with no accessor. Include the
// header with the class-key rewritten so this renderer can blend directly into
// the active scan-out buffer; layout and ABI are unchanged.
#define class struct
#include "graphics.h"
#undef class

#include "text_render.h"

namespace {

struct GlyphView {
    const unsigned char *bits;
    int rows;
    int cols;
    int pitch;
    int left;
    int top;
    int advance;
};

struct GlyphCacheEntry {
    unsigned char *bits;
    size_t bytes;
    int rows;
    int cols;
    int pitch;
    int left;
    int top;
    int advance;
    unsigned glyph;
    unsigned ppem;
    bool valid;
};

// Small bounded direct-mapped cache keyed by (face pixel size, glyph index).
// Launcher text uses only a limited set of sizes; 2048 slots and a 1 MiB
// bitmap budget keep memory bounded while avoiding per-frame re-rasterization.
const unsigned GLYPH_CACHE_SLOTS = 2048u;
const size_t GLYPH_CACHE_MAX_BYTES = 1024u * 1024u;
GlyphCacheEntry g_glyph_cache[GLYPH_CACHE_SLOTS];
size_t g_glyph_cache_bytes = 0;
FT_Face g_glyph_cache_face = NULL;

void glyph_entry_clear(GlyphCacheEntry &e) {
    if (e.bits) {
        free(e.bits);
        e.bits = NULL;
    }
    if (e.bytes > 0) {
        if (e.bytes <= g_glyph_cache_bytes)
            g_glyph_cache_bytes -= e.bytes;
        else
            g_glyph_cache_bytes = 0;
        e.bytes = 0;
    }
    e.rows = e.cols = e.pitch = 0;
    e.left = e.top = e.advance = 0;
    e.glyph = e.ppem = 0;
    e.valid = false;
}

void glyph_cache_prepare(FT_Face face) {
    if (g_glyph_cache_face == face) return;
    for (unsigned i = 0; i < GLYPH_CACHE_SLOTS; i++) {
        if (g_glyph_cache[i].bits) {
            free(g_glyph_cache[i].bits);
            g_glyph_cache[i].bits = NULL;
        }
        g_glyph_cache[i].bytes = 0;
        g_glyph_cache[i].rows = g_glyph_cache[i].cols = g_glyph_cache[i].pitch = 0;
        g_glyph_cache[i].left = g_glyph_cache[i].top = g_glyph_cache[i].advance = 0;
        g_glyph_cache[i].glyph = g_glyph_cache[i].ppem = 0;
        g_glyph_cache[i].valid = false;
    }
    g_glyph_cache_bytes = 0;
    g_glyph_cache_face = face;
}

unsigned glyph_cache_slot(unsigned glyph, unsigned ppem) {
    unsigned h = glyph * 2654435761u + ppem * 2246822519u;
    h ^= h >> 16;
    return h & (GLYPH_CACHE_SLOTS - 1u);
}

bool get_glyph_bitmap(FT_Face face, FT_UInt gi, GlyphView &out) {
    FT_GlyphSlot slot = face->glyph;
    if (!slot) return false;
    const unsigned ppem = face->size
        ? (unsigned)face->size->metrics.y_ppem : 0u;
    glyph_cache_prepare(face);
    GlyphCacheEntry &e = g_glyph_cache[glyph_cache_slot((unsigned)gi, ppem)];
    if (e.valid && e.glyph == (unsigned)gi && e.ppem == ppem) {
        out.bits = e.bits;
        out.rows = e.rows;
        out.cols = e.cols;
        out.pitch = e.pitch;
        out.left = e.left;
        out.top = e.top;
        out.advance = e.advance;
        return true;
    }

    if (FT_Load_Glyph(face, gi, FT_LOAD_DEFAULT) != 0) return false;
    if (FT_Render_Glyph(slot, FT_RENDER_MODE_NORMAL) != 0) return false;
    out.bits = slot->bitmap.buffer;
    out.rows = (int)slot->bitmap.rows;
    out.cols = (int)slot->bitmap.width;
    out.pitch = slot->bitmap.pitch;
    out.left = slot->bitmap_left;
    out.top = slot->bitmap_top;
    out.advance = (int)(slot->advance.x >> 6);

    // This slot is being reused; release any previous occupant first.
    glyph_entry_clear(e);
    if (out.rows <= 0 || out.cols <= 0) {
        // Cache empty glyphs (e.g. spaces) so their advance is cheap too.
        e.rows = out.rows > 0 ? out.rows : 0;
        e.cols = out.cols > 0 ? out.cols : 0;
        e.pitch = 0;
        e.left = out.left;
        e.top = out.top;
        e.advance = out.advance;
        e.glyph = (unsigned)gi;
        e.ppem = ppem;
        e.valid = true;
        return true;
    }

    const size_t need = (size_t)out.rows * (size_t)out.cols;
    if (out.bits && out.pitch >= out.cols &&
        need <= GLYPH_CACHE_MAX_BYTES &&
        g_glyph_cache_bytes + need <= GLYPH_CACHE_MAX_BYTES) {
        unsigned char *copy = (unsigned char *)malloc(need);
        if (copy) {
            for (int y = 0; y < out.rows; y++) {
                memcpy(copy + (size_t)y * (size_t)out.cols,
                       out.bits + (ptrdiff_t)y * (ptrdiff_t)out.pitch,
                       (size_t)out.cols);
            }
            e.bits = copy;
            e.bytes = need;
            e.rows = out.rows;
            e.cols = out.cols;
            e.pitch = out.cols;
            e.left = out.left;
            e.top = out.top;
            e.advance = out.advance;
            e.glyph = (unsigned)gi;
            e.ppem = ppem;
            e.valid = true;
            g_glyph_cache_bytes += need;
            out.bits = copy;
            out.pitch = out.cols;
        }
    }
    return true;
}

// Exact floor(v / 255) for 0 <= v <= 65534 (alpha blend passes <= 65152).
inline unsigned div255_u16(unsigned v) {
    return (v + 1u + (v >> 8)) >> 8;
}

} // namespace

void tessel_text_cache_reset(void) {
    for (unsigned i = 0; i < GLYPH_CACHE_SLOTS; i++) {
        if (g_glyph_cache[i].bits) {
            free(g_glyph_cache[i].bits);
            g_glyph_cache[i].bits = NULL;
        }
        g_glyph_cache[i].bytes = 0;
        g_glyph_cache[i].rows = g_glyph_cache[i].cols = g_glyph_cache[i].pitch = 0;
        g_glyph_cache[i].left = g_glyph_cache[i].top = g_glyph_cache[i].advance = 0;
        g_glyph_cache[i].glyph = g_glyph_cache[i].ppem = 0;
        g_glyph_cache[i].valid = false;
    }
    g_glyph_cache_bytes = 0;
    g_glyph_cache_face = NULL;
}

void tessel_draw_text_blended(Scene2D *scene, const char *text, FT_Face face,
                             int x, int baselineY, Color fg) {
    if (!scene || !text || !text[0] || !face) return;
    if (!scene->frameBuffers || scene->frameBufferCount <= 0) return;
    int active = scene->activeFrameBufferIdx;
    if (active < 0) active = 0;
    if (active >= scene->frameBufferCount) return;
    char *fb = scene->frameBuffers[active];
    if (!fb) return;
    uint32_t *px = (uint32_t *)fb;
    const int width = scene->width;
    const int height = scene->height;
    if (width <= 0 || height <= 0) return;

    const int lineHeight = face->size
        ? (int)(face->size->metrics.height >> 6) : 0;
    const unsigned fr = fg.r;
    const unsigned fg_g = fg.g;
    const unsigned fb_c = fg.b;
    int xOffset = 0;
    int yOffset = 0;
    const size_t len = strlen(text);
    size_t pos = 0;
    while (pos < len) {
        const uint32_t cp = tessel_utf8_next(text, len, pos);
        if (cp == '\n') {
            xOffset = 0;
            yOffset += lineHeight;
            continue;
        }
        FT_UInt gi = FT_Get_Char_Index(face, (FT_ULong)cp);
        if (gi == 0) continue;

        GlyphView gb;
        if (!get_glyph_bitmap(face, gi, gb)) continue;
        const int nextX = xOffset + gb.advance;
        const int rows = gb.rows;
        const int cols = gb.cols;
        if (rows > 0 && cols > 0 && gb.bits) {
            const int ox = x + xOffset + gb.left;
            const int oy = baselineY + yOffset - gb.top;
            if (ox < width && oy < height && ox + cols > 0 && oy + rows > 0) {
                const int gy0 = oy < 0 ? -oy : 0;
                const int gy1 = (oy + rows > height) ? height - oy : rows;
                const int gx0 = ox < 0 ? -ox : 0;
                const int gx1 = (ox + cols > width) ? width - ox : cols;
                if (gy0 < gy1 && gx0 < gx1) {
                    for (int gy = gy0; gy < gy1; gy++) {
                        const unsigned char *srow =
                            gb.bits + (ptrdiff_t)gy * (ptrdiff_t)gb.pitch;
                        uint32_t *drow =
                            px + (size_t)(oy + gy) * (size_t)width;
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
                                dg = fg_g;
                                db = fb_c;
                            } else {
                                const unsigned ia = 255u - a;
                                dr = div255_u16(fr * a + dr * ia + 127u);
                                dg = div255_u16(fg_g * a + dg * ia + 127u);
                                db = div255_u16(fb_c * a + db * ia + 127u);
                            }
                            drow[dx] = 0x80000000u |
                                       (dr << 16) | (dg << 8) | db;
                        }
                    }
                }
            }
        }
        xOffset = nextX;
    }
}

void tessel_draw_alpha_mask(Scene2D *scene, const unsigned char *alpha,
                            int width, int height, int x, int y, Color fg) {
    if (!scene || !alpha || width <= 0 || height <= 0) return;
    if (!scene->frameBuffers || scene->frameBufferCount <= 0) return;
    int active = scene->activeFrameBufferIdx;
    if (active < 0) active = 0;
    if (active >= scene->frameBufferCount) return;
    char *fb = scene->frameBuffers[active];
    if (!fb) return;
    uint32_t *px = (uint32_t *)fb;
    const int dw = scene->width;
    const int dh = scene->height;
    if (dw <= 0 || dh <= 0) return;
    const unsigned fr = fg.r;
    const unsigned fgg = fg.g;
    const unsigned fb_c = fg.b;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + width;
    int y1 = y + height;
    if (x1 > dw) x1 = dw;
    if (y1 > dh) y1 = dh;
    if (x0 >= x1 || y0 >= y1) return;
    for (int sy = y0 - y; sy < y1 - y; sy++) {
        const unsigned char *srow = alpha + (size_t)sy * (size_t)width;
        uint32_t *drow = px + (size_t)(y + sy) * (size_t)dw;
        for (int sx = x0 - x; sx < x1 - x; sx++) {
            const unsigned a = srow[sx];
            if (a == 0) continue;
            uint32_t d = drow[x + sx];
            unsigned dr = (d >> 16) & 0xffu;
            unsigned dg = (d >> 8) & 0xffu;
            unsigned db = d & 0xffu;
            if (a >= 255u) {
                dr = fr;
                dg = fgg;
                db = fb_c;
            } else {
                const unsigned ia = 255u - a;
                dr = div255_u16(fr * a + dr * ia + 127u);
                dg = div255_u16(fgg * a + dg * ia + 127u);
                db = div255_u16(fb_c * a + db * ia + 127u);
            }
            drow[x + sx] = 0x80000000u | (dr << 16) | (dg << 8) | db;
        }
    }
}

bool tessel_blit_rgba_scaled(Scene2D *scene, const unsigned char *rgba,
                             int src_w, int src_h,
                             int dst_x, int dst_y, int dst_w, int dst_h) {
    if (!scene || !rgba || src_w <= 0 || src_h <= 0 || dst_w <= 0 ||
        dst_h <= 0 || !scene->frameBuffers || scene->frameBufferCount <= 0)
        return false;
    int active = scene->activeFrameBufferIdx;
    if (active < 0) active = 0;
    if (active >= scene->frameBufferCount) return false;
    char *fb = scene->frameBuffers[active];
    if (!fb) return false;
    const int width = scene->width;
    const int height = scene->height;
    if (width <= 0 || height <= 0) return false;
    uint32_t *px = (uint32_t *)fb;

    int x0 = dst_x < 0 ? 0 : dst_x;
    int y0 = dst_y < 0 ? 0 : dst_y;
    int x1 = dst_x + dst_w;
    int y1 = dst_y + dst_h;
    if (x1 > width) x1 = width;
    if (y1 > height) y1 = height;
    if (x0 >= x1 || y0 >= y1) return false;
    for (int y = y0; y < y1; y++) {
        long long sy = (long long)(y - dst_y) * src_h / dst_h;
        if (sy < 0) sy = 0;
        if (sy >= src_h) sy = src_h - 1;
        const unsigned char *srow = rgba + (size_t)sy * (size_t)src_w * 4u;
        uint32_t *drow = px + (size_t)y * (size_t)width;
        for (int x = x0; x < x1; x++) {
            long long sx = (long long)(x - dst_x) * src_w / dst_w;
            if (sx < 0) sx = 0;
            if (sx >= src_w) sx = src_w - 1;
            const unsigned char *sp = srow + (size_t)sx * 4u;
            unsigned sr = sp[0], sg = sp[1], sb = sp[2], sa = sp[3];
            if (sa >= 255u) {
                drow[x] = 0x80000000u | (sr << 16) | (sg << 8) | sb;
            } else if (sa > 0u) {
                uint32_t d = drow[x];
                unsigned dr = (d >> 16) & 0xffu;
                unsigned dg = (d >> 8) & 0xffu;
                unsigned db = d & 0xffu;
                unsigned ia = 255u - sa;
                dr = div255_u16(sr * sa + dr * ia + 127u);
                dg = div255_u16(sg * sa + dg * ia + 127u);
                db = div255_u16(sb * sa + db * ia + 127u);
                drow[x] = 0x80000000u | (dr << 16) | (dg << 8) | db;
            }
        }
    }
    return true;
}

bool tessel_copy_active_framebuffer(Scene2D *scene, void *dst, size_t dst_cap,
                                    size_t *out_bytes) {
    if (out_bytes) *out_bytes = 0;
    if (!scene || !dst || !scene->frameBuffers || scene->frameBufferCount <= 0)
        return false;
    int active = scene->activeFrameBufferIdx;
    if (active < 0) active = 0;
    if (active >= scene->frameBufferCount) return false;
    char *fb = scene->frameBuffers[active];
    if (!fb) return false;
    const int iw = scene->width;
    const int ih = scene->height;
    if (iw <= 0 || ih <= 0) return false;
    const size_t width = (size_t)iw;
    const size_t height = (size_t)ih;
    const size_t max_size = (size_t)-1;
    if (width > (max_size / 4u) / height) return false;
    const size_t bytes = width * height * 4u;
    if (bytes > dst_cap) return false;
    memcpy(dst, fb, bytes);
    if (out_bytes) *out_bytes = bytes;
    return true;
}
