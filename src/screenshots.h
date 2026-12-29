#pragma once

#include <stddef.h>
#include <stdint.h>

// Pure screenshot directory listing/fit helpers (host-testable, no image
// decoder linkage). Decoding lives in screenshot_image.{h,cpp}.
#define MAX_SCREENSHOTS 64
#define SCREENSHOT_NAME_MAX 128
#define SCREENSHOT_MAX_DIM 4096
#define SCREENSHOT_MAX_PIXELS (3840 * 2160)
#define SCREENSHOT_MAX_FILE_BYTES (32 * 1024 * 1024)

struct ScreenshotList {
    int count;
    char names[MAX_SCREENSHOTS][SCREENSHOT_NAME_MAX];
};

// Lists regular *.png files in <game_dir>/screenshots, newest-looking first
// (timestamped filenames sorted descending; never reads st_mtime). Returns the
// number of entries stored in out (0 on missing/empty directory or bad args).
int screenshots_list(const char *game_dir, ScreenshotList *out);

// Builds <game_dir>/screenshots/<name> after validating name as a direct .png
// child (no slashes/control chars, bounded length).
bool screenshots_path(const char *game_dir, const char *name, char *out,
                      size_t out_sz);
bool screenshots_valid_name(const char *name);
bool screenshots_dims_safe(int width, int height);

// Aspect-fit img into a box, centered, preserving aspect ratio. Outputs zeros
// for invalid inputs; guarantees at least 1x1 inside the box otherwise.
void screenshot_fit(int img_w, int img_h, int box_x, int box_y,
                    int box_w, int box_h, int *dst_x, int *dst_y,
                    int *dst_w, int *dst_h);

// True only when a completed decode belongs to the currently active request.
// The token changes on every selection, leave or profile switch so a stale
// completion with the same filename (for example another profile) is rejected.
bool screenshot_request_matches(uint64_t want_token, uint64_t job_token,
                                const char *want_name);
