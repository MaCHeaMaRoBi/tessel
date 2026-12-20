#pragma once

#include <cstddef>

#include "graphics.h"

// Renders UTF-8/ASCII text with FreeType into the active Scene2D frame buffer,
// alpha-blending each glyph coverage value over the existing pixel. The stock
// Scene2D::DrawText overwrites pixels with fg * coverage and ignores the
// background, which leaves dark/broken antialiased edges on coloured panels.
void tessel_draw_text_blended(Scene2D *scene, const char *text, FT_Face face,
                             int x, int baselineY, Color fg);

// Copies the active Scene2D frame buffer (width * height * 4 bytes) into dst.
// Used to hand the rendered loading screen to a small scan-out buffer before
// Scene2D is torn down for the JVM launch.
bool tessel_copy_active_framebuffer(Scene2D *scene, void *dst, size_t dst_cap,
                                    size_t *out_bytes);
