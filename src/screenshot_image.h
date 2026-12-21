#pragma once

#include <stddef.h>

// Decoded RGBA screenshot held only while the viewer is open. Uses stb_image
// (PNG only) from the OpenOrbis toolchain include tree; free with
// screenshot_image_clear() before changing selection or leaving the viewer.
struct ScreenshotImage {
    unsigned char *rgba;
    int width;
    int height;
};

void screenshot_image_clear(ScreenshotImage *img);
bool screenshot_image_load(const char *path, ScreenshotImage *out,
                           char *err, size_t err_sz);
