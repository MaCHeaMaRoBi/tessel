#include "screenshot_image.h"
#include "screenshots.h"
#include "fs_util.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include <stb/stb_image.h>

void screenshot_image_clear(ScreenshotImage *img) {
    if (!img) return;
    if (img->rgba) stbi_image_free(img->rgba);
    img->rgba = NULL;
    img->width = 0;
    img->height = 0;
}

static unsigned int be32(const unsigned char *p) {
    return ((unsigned int)p[0] << 24) | ((unsigned int)p[1] << 16) |
           ((unsigned int)p[2] << 8) | (unsigned int)p[3];
}

bool screenshot_image_load(const char *path, ScreenshotImage *out,
                           char *err, size_t err_sz) {
    if (out) {
        out->rgba = NULL;
        out->width = 0;
        out->height = 0;
    }
    if (!path || !path[0] || !out) {
        if (err && err_sz) snprintf(err, err_sz, "invalid screenshot path");
        return false;
    }
    long long fsz = 0;
    if (!tessel_is_regular(path) || !tessel_file_size(path, &fsz) ||
        fsz <= 24 || (unsigned long long)fsz >
                         (unsigned long long)SCREENSHOT_MAX_FILE_BYTES) {
        if (err && err_sz) snprintf(err, err_sz, "screenshot missing or too large");
        return false;
    }
    FILE *f = fopen(path, "rb");
    if (!f) {
        if (err && err_sz) snprintf(err, err_sz, "could not open screenshot");
        return false;
    }
    unsigned char *filebuf = (unsigned char *)malloc((size_t)fsz);
    if (!filebuf) {
        fclose(f);
        if (err && err_sz) snprintf(err, err_sz, "out of memory reading screenshot");
        return false;
    }
    size_t got = fread(filebuf, 1, (size_t)fsz, f);
    fclose(f);
    if (got != (size_t)fsz) {
        free(filebuf);
        if (err && err_sz) snprintf(err, err_sz, "could not read screenshot");
        return false;
    }
    // Validate PNG signature/IHDR dimensions before handing bytes to stb_image
    // so a malformed header can never trigger a huge allocation on the worker.
    static const unsigned char sig[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    if (memcmp(filebuf, sig, 8) != 0 || memcmp(filebuf + 12, "IHDR", 4) != 0 ||
        be32(filebuf + 8) != 13) {
        free(filebuf);
        if (err && err_sz) snprintf(err, err_sz, "not a valid PNG screenshot");
        return false;
    }
    int hdr_w = (int)be32(filebuf + 16);
    int hdr_h = (int)be32(filebuf + 20);
    if (!screenshots_dims_safe(hdr_w, hdr_h)) {
        free(filebuf);
        if (err && err_sz) snprintf(err, err_sz, "screenshot dimensions too large");
        return false;
    }
    int w = 0, h = 0, channels = 0;
    unsigned char *pixels = stbi_load_from_memory(filebuf, (int)fsz, &w, &h,
                                                   &channels, 4);
    free(filebuf);
    if (!pixels || w != hdr_w || h != hdr_h ||
        !screenshots_dims_safe(w, h)) {
        if (pixels) stbi_image_free(pixels);
        if (err && err_sz) snprintf(err, err_sz, "could not decode PNG screenshot");
        return false;
    }
    out->rgba = pixels;
    out->width = w;
    out->height = h;
    return true;
}
