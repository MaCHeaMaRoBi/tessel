#include "screenshots.h"
#include "fs_util.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <vector>

static bool ends_with_png_nocase(const char *name) {
    size_t n = strlen(name);
    if (n <= 4) return false;
    const char *ext = name + n - 4;
    char a = ext[0], b = ext[1], c = ext[2], d = ext[3];
    return (a == '.') &&
           (b == 'p' || b == 'P') &&
           (c == 'n' || c == 'N') &&
           (d == 'g' || d == 'G');
}

bool screenshots_valid_name(const char *name) {
    if (!name || !name[0]) return false;
    size_t n = strlen(name);
    if (n >= SCREENSHOT_NAME_MAX || n <= 4) return false;
    if (!ends_with_png_nocase(name)) return false;
    if (name[0] == '.') return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x20 || c == 0x7f || c == '/' || c == '\\') return false;
    }
    return true;
}

bool screenshots_path(const char *game_dir, const char *name, char *out,
                      size_t out_sz) {
    if (!game_dir || !game_dir[0] || !screenshots_valid_name(name) ||
        !out || out_sz == 0)
        return false;
    int n = snprintf(out, out_sz, "%s/screenshots/%s", game_dir, name);
    return n > 0 && (size_t)n < out_sz;
}

int screenshots_list(const char *game_dir, ScreenshotList *out) {
    if (out) {
        out->count = 0;
        memset(out->names, 0, sizeof(out->names));
    }
    if (!game_dir || !game_dir[0] || !out) return 0;
    char dir[420];
    int dn = snprintf(dir, sizeof(dir), "%s/screenshots", game_dir);
    if (dn <= 0 || (size_t)dn >= sizeof(dir)) return 0;
    DIR *d = opendir(dir);
    if (!d) return 0;
    std::vector<std::string> found;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (!screenshots_valid_name(e->d_name)) continue;
        char full[600];
        if (snprintf(full, sizeof(full), "%s/%s", dir, e->d_name) >=
            (int)sizeof(full))
            continue;
        // OpenOrbis lstat() is stubbed; tessel_lstat_mode avoids following
        // symlinks and masks the PS4 low-16-bit mode. Accept regular files only.
        unsigned short mode = 0;
        if (!tessel_lstat_mode(full, &mode)) continue;
        if (!S_ISREG((mode_t)mode)) continue;
        if (found.size() < 1024) found.push_back(e->d_name);
    }
    closedir(d);
    // Minecraft screenshot names are timestamped (YYYY-MM-DD_HH.MM.SS.png);
    // descending lexical order shows the newest first without st_mtime.
    std::sort(found.begin(), found.end(),
              [](const std::string &a, const std::string &b) {
                  return a > b;
              });
    int n = (int)found.size();
    if (n > MAX_SCREENSHOTS) n = MAX_SCREENSHOTS;
    for (int i = 0; i < n; i++) {
        if (found[(size_t)i].size() >= SCREENSHOT_NAME_MAX) continue;
        snprintf(out->names[out->count++], SCREENSHOT_NAME_MAX, "%s",
                 found[(size_t)i].c_str());
    }
    return out->count;
}

bool screenshots_dims_safe(int width, int height) {
    if (width <= 0 || height <= 0) return false;
    if (width > SCREENSHOT_MAX_DIM || height > SCREENSHOT_MAX_DIM) return false;
    long long pixels = (long long)width * (long long)height;
    return pixels > 0 && pixels <= (long long)SCREENSHOT_MAX_PIXELS;
}

void screenshot_fit(int img_w, int img_h, int box_x, int box_y,
                    int box_w, int box_h, int *dst_x, int *dst_y,
                    int *dst_w, int *dst_h) {
    int x = 0, y = 0, w = 0, h = 0;
    if (img_w > 0 && img_h > 0 && box_w > 0 && box_h > 0 &&
        screenshots_dims_safe(img_w, img_h)) {
        long long iw = img_w, ih = img_h, bw = box_w, bh = box_h;
        if (iw * bh > ih * bw) {
            w = box_w;
            h = (int)((ih * bw) / iw);
        } else {
            h = box_h;
            w = (int)((iw * bh) / ih);
        }
        if (w < 1) w = 1;
        if (h < 1) h = 1;
        if (w > box_w) w = box_w;
        if (h > box_h) h = box_h;
        x = box_x + (box_w - w) / 2;
        y = box_y + (box_h - h) / 2;
    }
    if (dst_x) *dst_x = x;
    if (dst_y) *dst_y = y;
    if (dst_w) *dst_w = w;
    if (dst_h) *dst_h = h;
}

bool screenshot_request_matches(uint64_t want_token, uint64_t job_token,
                                const char *want_name) {
    return want_token != 0 && job_token != 0 && want_token == job_token &&
           want_name && want_name[0];
}
