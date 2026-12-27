#!/usr/bin/env python3
"""Source contract for the SDL3 shim resolution selector (Video menu modes).

The shim must advertise the 720p/1080p modes to Minecraft's Monitor list,
resolve the closest mode for exclusive fullscreen, only resize Vulkan windows
(leaving the fixed GL/GLFW scan-out path unchanged), and queue SDL resize +
pixel-size events so Minecraft updates both window and framebuffer sizes.
"""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent


def main() -> int:
    sdl = (ROOT / "native/src/sdl3_shim.c").read_text()
    hdr = (ROOT / "native/src/display_modes.h").read_text()

    assert '#include "display_modes.h"' in sdl
    assert "TESSEL_DISPLAY_MODES[]" in hdr
    assert "{ 1280, 720 }" in hdr
    assert "tessel_display_mode_closest" in hdr
    assert "tessel_display_effective_size" in hdr

    # Display list exposes all modes, not a single hardcoded 1080p mode.
    list_pos = sdl.index("SDL_GetFullscreenDisplayModes(")
    list_end = sdl.index("SDL_GetClosestFullscreenDisplayMode(", list_pos)
    list_block = sdl[list_pos:list_end]
    assert "display_mode_count()" in list_block
    assert "malloc(" in list_block
    assert "modes[i] = &g_modes[i]" in list_block

    closest_pos = list_end
    closest_end = sdl.index("const char *SDL_GetCurrentVideoDriver", closest_pos)
    closest_block = sdl[closest_pos:closest_end]
    assert "tessel_display_mode_closest(w, h)" in closest_block

    # Only modern SDL/Vulkan windows follow the selected mode.
    assert "SDL_WINDOW_VULKAN" in sdl
    assert "window_can_resize_swapchain" in sdl

    # Extra modes stay behind the launcher's Modern SDL plan flag so legacy
    # GLFW/LWJGL clients keep their single 1080p mode list.
    assert "TESSEL_SDL_RESOLUTION_MODES" in sdl
    assert "resolution_modes_enabled" in sdl
    main_cpp = (ROOT / "src/main.cpp").read_text()
    assert 'setenv("TESSEL_SDL_RESOLUTION_MODES", "1", 1)' in main_cpp
    assert 'unsetenv("TESSEL_SDL_RESOLUTION_MODES")' in main_cpp
    assert "tessel_display_effective_size(" in sdl
    assert "SDL_EVENT_WINDOW_RESIZED" in sdl
    assert "SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED" in sdl
    for fn in ("SDL_SetWindowSize(", "SDL_SetWindowFullscreen(",
               "SDL_SetWindowFullscreenMode("):
        pos = sdl.index(fn)
        brace = sdl.index("{", pos)
        depth = 0
        end = brace
        for i in range(brace, len(sdl)):
            if sdl[i] == "{":
                depth += 1
            elif sdl[i] == "}":
                depth -= 1
                if depth == 0:
                    end = i + 1
                    break
        assert "notify_window_size_change" in sdl[brace:end], fn
    print("native_display_modes_test OK")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except AssertionError as exc:
        print(f"native_display_modes_test FAILED: {exc}", file=sys.stderr)
        sys.exit(1)
