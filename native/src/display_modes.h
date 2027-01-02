#ifndef TESSEL_DISPLAY_MODES_H
#define TESSEL_DISPLAY_MODES_H

/* Pure display-mode table/selection helpers shared by the SDL3 shim and a
 * host self-check.  The PS4 scan-out is 1080p; the 720p mode is offered for
 * lower-resolution rendering on the Vulkan swapchain. */
typedef struct TesselDisplayModeSize {
    int width;
    int height;
} TesselDisplayModeSize;

static const TesselDisplayModeSize TESSEL_DISPLAY_MODES[] = {
    { 1920, 1080 },
    { 1280, 720 },
};
#define TESSEL_DISPLAY_MODE_COUNT \
    ((int)(sizeof(TESSEL_DISPLAY_MODES) / sizeof(TESSEL_DISPLAY_MODES[0])))

static inline int tessel_display_mode_closest(int width, int height) {
    if (width <= 0 || height <= 0) return 0;
    int best = 0;
    long best_diff = -1;
    for (int i = 0; i < TESSEL_DISPLAY_MODE_COUNT; i++) {
        long dw = (long)TESSEL_DISPLAY_MODES[i].width - (long)width;
        long dh = (long)TESSEL_DISPLAY_MODES[i].height - (long)height;
        long diff = dw * dw + dh * dh;
        if (diff == 0) return i;
        if (best_diff < 0 || diff < best_diff) {
            best_diff = diff;
            best = i;
        }
    }
    return best;
}

static inline void tessel_display_effective_size(
    int fullscreen, int has_fullscreen_mode,
    int mode_width, int mode_height,
    int window_width, int window_height,
    int *out_width, int *out_height) {
    int w = 1920, h = 1080;
    if (fullscreen && has_fullscreen_mode && mode_width > 0 && mode_height > 0) {
        w = mode_width;
        h = mode_height;
    } else if (window_width > 0 && window_height > 0) {
        w = window_width;
        h = window_height;
    }
    if (out_width) *out_width = w;
    if (out_height) *out_height = h;
}

/* GLFW fullscreen semantics: when a monitor is supplied, the window uses the
 * monitor video mode instead of the requested window size. Tessel enables this
 * whenever Legacy4J is installed (separate per-launch flag, independent of
 * Native controller mode) so Legacy4J's overrideWidth/Height (720x408) cannot
 * shrink the fullscreen framebuffer; other profiles keep the previous
 * behavior. */
static inline void tessel_fullscreen_window_size(
    int use_monitor_mode, int mode_width, int mode_height,
    int requested_width, int requested_height,
    int *out_width, int *out_height) {
    if (use_monitor_mode && mode_width > 0 && mode_height > 0) {
        if (out_width) *out_width = mode_width;
        if (out_height) *out_height = mode_height;
    } else {
        if (out_width) *out_width = requested_width;
        if (out_height) *out_height = requested_height;
    }
}

#endif /* TESSEL_DISPLAY_MODES_H */
