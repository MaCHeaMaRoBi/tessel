// Host self-check for the shared SDL display-mode table/selection helpers.
#include "display_modes.h"
#include "launch_env.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

int main() {
    assert(TESSEL_DISPLAY_MODE_COUNT == 2);
    assert(TESSEL_DISPLAY_MODES[0].width == 1920 &&
           TESSEL_DISPLAY_MODES[0].height == 1080);
    assert(TESSEL_DISPLAY_MODES[1].width == 1280 &&
           TESSEL_DISPLAY_MODES[1].height == 720);

    assert(tessel_display_mode_closest(1920, 1080) == 0);
    assert(tessel_display_mode_closest(1280, 720) == 1);
    assert(tessel_display_mode_closest(0, 0) == 0);
    assert(tessel_display_mode_closest(-1, 720) == 0);
    // An unknown size maps to the nearest offered mode.
    assert(tessel_display_mode_closest(1300, 730) == 1);
    assert(tessel_display_mode_closest(1900, 1060) == 0);

    int w = 0, h = 0;
    // A selected fullscreen mode only applies while fullscreen is active.
    tessel_display_effective_size(0, 1, 1280, 720, 1920, 1080, &w, &h);
    assert(w == 1920 && h == 1080);
    tessel_display_effective_size(1, 1, 1280, 720, 1920, 1080, &w, &h);
    assert(w == 1280 && h == 720);
    tessel_display_effective_size(1, 1, 1920, 1080, 1920, 1080, &w, &h);
    assert(w == 1920 && h == 1080);
    // Borderless fullscreen (no selected mode) keeps the window size.
    tessel_display_effective_size(1, 0, 1280, 720, 1600, 900, &w, &h);
    assert(w == 1600 && h == 900);
    // Invalid sizes fall back to 1080p rather than zero.
    tessel_display_effective_size(0, 0, 0, 0, 0, 0, &w, &h);
    assert(w == 1920 && h == 1080);
    tessel_display_effective_size(1, 1, 0, 0, -1, -1, &w, &h);
    assert(w == 1920 && h == 1080);
    tessel_display_effective_size(1, 1, 1280, 720, 1920, 1080, NULL, NULL);

    // GLFW fullscreen monitor mode replaces the requested window size only
    // when the native-controller opt-in is active. Legacy4J writes
    // overrideWidth=720 / overrideHeight=408; fullscreen must keep the PS4
    // video mode instead of shrinking the framebuffer to 720x408.
    tessel_fullscreen_window_size(1, 1920, 1080, 720, 408, &w, &h);
    assert(w == 1920 && h == 1080);
    tessel_fullscreen_window_size(1, 1280, 720, 720, 408, &w, &h);
    assert(w == 1280 && h == 720);
    tessel_fullscreen_window_size(0, 1920, 1080, 720, 408, &w, &h);
    assert(w == 720 && h == 408);
    tessel_fullscreen_window_size(1, 0, 0, 720, 408, &w, &h);
    assert(w == 720 && h == 408);
    tessel_fullscreen_window_size(1, 1920, 1080, 800, 600, NULL, NULL);
    tessel_fullscreen_window_size(1, 1920, 1080, 800, 600, &w, NULL);
    assert(w == 1920);

    // Per-launch shim env file parser: KEY=VALUE lines with whitespace and
    // comments are applied to this image's environment; last value wins.
    {
        const char *path = "/tmp/tessel_launch_env_test.cfg";
        FILE *f = std::fopen(path, "wb");
        assert(f);
        std::fputs("# comment\n  TESSEL_TEST_LAUNCH_ENV = 720p  \r\n"
                   "TESSEL_TEST_LAUNCH_ENV=1080p\n"
                   "BADLINE\n", f);
        std::fclose(f);
        unsetenv("TESSEL_TEST_LAUNCH_ENV");
        assert(tessel_launch_env_apply_file(path));
        const char *v = std::getenv("TESSEL_TEST_LAUNCH_ENV");
        assert(v && std::strcmp(v, "1080p") == 0);
        remove(path);
        assert(!tessel_launch_env_apply_file(path));
    }

    std::printf("display_modes_test OK\n");
    return 0;
}
