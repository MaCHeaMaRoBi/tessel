// Alpha-blended text rendering for the launcher Scene2D frame buffer.
// Own implementation; uses Scene2D's public frame-buffer layout via its
// declared private fields in this translation unit.
#include <cstddef>
#include <cstdint>
#include <cstring>

// Scene2D keeps its frame-buffer fields private with no accessor. Include the
// header with the class-key rewritten so this renderer can blend directly into
// the active scan-out buffer; layout and ABI are unchanged.
#define class struct
#include "graphics.h"
#undef class

#include "text_render.h"

void tessel_draw_text_blended(Scene2D *scene, const char *text, FT_Face face,
                             int x, int baselineY, Color fg) {
    if (!scene || !text || !text[0] || !face) return;
    if (!scene->frameBuffers) return;
    int active = scene->activeFrameBufferIdx;
    if (active < 0) active = 0;
    char *fb = scene->frameBuffers[active];
    if (!fb) return;
    uint32_t *px = (uint32_t *)fb;
    const int width = scene->width;
    const int height = scene->height;
    if (width <= 0 || height <= 0) return;

    FT_GlyphSlot slot = face->glyph;
    int xOffset = 0;
    int yOffset = 0;
    for (size_t n = 0; text[n]; n++) {
        unsigned char ch = (unsigned char)text[n];
        if (ch == '\n') {
            xOffset = 0;
            yOffset += (int)(face->size->metrics.height >> 6);
            continue;
        }
        FT_UInt gi = FT_Get_Char_Index(face, ch);
        if (gi == 0) continue;
        if (FT_Load_Glyph(face, gi, FT_LOAD_DEFAULT) != 0) continue;
        if (FT_Render_Glyph(slot, FT_RENDER_MODE_NORMAL) != 0) continue;

        const int rows = (int)slot->bitmap.rows;
        const int cols = (int)slot->bitmap.width;
        const int ox = x + xOffset + slot->bitmap_left;
        const int oy = baselineY + yOffset - slot->bitmap_top;
        for (int gy = 0; gy < rows; gy++) {
            int dy = oy + gy;
            if (dy < 0 || dy >= height) continue;
            const unsigned char *srow = slot->bitmap.buffer + (size_t)gy * slot->bitmap.pitch;
            uint32_t *drow = px + (size_t)dy * (size_t)width;
            for (int gx = 0; gx < cols; gx++) {
                int dx = ox + gx;
                if (dx < 0 || dx >= width) continue;
                unsigned a = srow[gx];
                if (a == 0) continue;
                uint32_t d = drow[dx];
                unsigned dr = (d >> 16) & 0xffu;
                unsigned dg = (d >> 8) & 0xffu;
                unsigned db = d & 0xffu;
                if (a >= 255) {
                    dr = fg.r; dg = fg.g; db = fg.b;
                } else {
                    unsigned ia = 255u - a;
                    dr = (fg.r * a + dr * ia + 127u) / 255u;
                    dg = (fg.g * a + dg * ia + 127u) / 255u;
                    db = (fg.b * a + db * ia + 127u) / 255u;
                }
                drow[dx] = 0x80000000u | (dr << 16) | (dg << 8) | db;
            }
        }
        xOffset += slot->advance.x >> 6;
    }
}

bool tessel_copy_active_framebuffer(Scene2D *scene, void *dst, size_t dst_cap,
                                    size_t *out_bytes) {
    if (out_bytes) *out_bytes = 0;
    if (!scene || !dst || !scene->frameBuffers) return false;
    int active = scene->activeFrameBufferIdx;
    if (active < 0) active = 0;
    char *fb = scene->frameBuffers[active];
    if (!fb) return false;
    const size_t width = (size_t)scene->width;
    const size_t height = (size_t)scene->height;
    if (width == 0 || height == 0) return false;
    const size_t bytes = width * height * 4u;
    if (bytes > dst_cap) return false;
    memcpy(dst, fb, bytes);
    if (out_bytes) *out_bytes = bytes;
    return true;
}
