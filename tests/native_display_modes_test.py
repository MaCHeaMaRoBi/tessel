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

    # PRX images have their own static-musl environ, so the launcher writes
    # launch_env.cfg and each shim applies it before reading ORBIS_EGL_MODE /
    # TESSEL_* settings. Without this SDL falls back to a 1080p framebuffer
    # while Minecraft's logical window stays 1280x720, breaking cursor hit-testing.
    launch_env_h = (ROOT / "native/src/launch_env.h").read_text()
    assert "TESSEL_LAUNCH_ENV_PATH" in launch_env_h
    assert "/data/tessel/launch_env.cfg" in launch_env_h
    assert "tessel_launch_env_apply_file" in launch_env_h
    assert "setenv(key, val, 1)" in launch_env_h
    assert '#include "launch_env.h"' in sdl
    assert '#include "launch_env.h"' in (ROOT / "native/src/glfw_shim.c").read_text()
    assert "tessel_launch_env_apply();" in sdl
    assert "tessel_launch_env_apply();" in (ROOT / "native/src/glfw_shim.c").read_text()
    main_cpp = (ROOT / "src/main.cpp").read_text()
    assert "LAUNCH_ENV_CFG" in main_cpp
    assert "write_launch_env(" in main_cpp
    assert "TESSEL_DEFAULT_RESOLUTION=%dx%d" in main_cpp
    assert "ORBIS_EGL_MODE=%dx%d" in main_cpp
    assert "TESSEL_SDL_WINDOW_SIZE=1" in main_cpp
    assert "TESSEL_SDL_RESOLUTION_MODES=1" in main_cpp
    assert "TESSEL_NATIVE_PAD=%d" in main_cpp
    assert "TESSEL_LEGACY4J_FULLSCREEN=%d" in main_cpp
    assert "write_launch_env(lwjgl3, resolution_w, resolution_h, modern_sdl," in main_cpp

    # LWJGL 3 profiles follow the requested window size (720p/1080p);
    # Modern SDL profiles also expose the in-game mode list.
    assert "window_follows_requested_size" in sdl
    assert "current_window_size" in sdl
    assert "TESSEL_SDL_RESOLUTION_MODES" in sdl
    assert "TESSEL_SDL_WINDOW_SIZE" in sdl
    assert "TESSEL_DEFAULT_RESOLUTION" in sdl
    assert "resolution_modes_enabled" in sdl
    assert "default_display_mode_index" in sdl
    main_cpp = (ROOT / "src/main.cpp").read_text()
    assert 'setenv("TESSEL_SDL_RESOLUTION_MODES", "1", 1)' in main_cpp
    assert 'unsetenv("TESSEL_SDL_RESOLUTION_MODES")' in main_cpp
    assert 'setenv("TESSEL_DEFAULT_RESOLUTION", resolution_dims, 1)' in main_cpp
    assert 'setenv("ORBIS_EGL_MODE", resolution_dims, 1)' in main_cpp
    assert 'setenv("TESSEL_SDL_WINDOW_SIZE", "1", 1)' in main_cpp
    assert "mc_native_plan_uses_lwjgl3" in main_cpp
    assert "mc_launch_apply_resolution" in main_cpp
    # GLFW builds stay a single-mode list but match the profile resolution.
    glfw = (ROOT / "native/src/glfw_shim.c").read_text()
    assert "TESSEL_DEFAULT_RESOLUTION" in glfw
    assert "ensure_vidmode" in glfw

    # Software cursor scales with the scan-out/window height so 720p looks the
    # same on-screen size as 1080p (both WSI overlay and GL fallback).
    assert "float scale = (float)surf_h / 1080.0f;" in sdl
    assert "spans_scale != scale" in sdl
    assert "float inv_scale = 1.0f / scale;" in sdl
    mesa_patch = (ROOT / "docs/source-offer/mesa-ps4-local-orbis-patches.patch").read_text()
    assert "(float)height / 1080.0f" in mesa_patch
    assert "inv_scale = 1.0f / scale;" in mesa_patch
    # Profile setting persistence and UI cycle action.
    profiles_h = (ROOT / "src/profiles.h").read_text()
    profiles_cpp = (ROOT / "src/profiles.cpp").read_text()
    assert "resolution_h" in profiles_h
    assert "profiles_set_resolution" in profiles_cpp
    assert "profile.resolution" in (ROOT / "src/settings_backup.cpp").read_text()
    ui = (ROOT / "src/launcher_ui.h").read_text()
    assert "A_PROFILE_RESOLUTION_CYCLE" in ui
    assert "Resolution" in ui
    assert "Cycle resolution" in ui
    assert "profiles_next_resolution" in main_cpp
    assert "tessel_display_effective_size(" in sdl
    # SDL global mouse coordinates include the window offset so Minecraft's
    # resyncMousePosition() global-minus-window math returns the local cursor.
    gpos = sdl.index("SDL_GetGlobalMouseState(")
    gend = sdl.index("bool SDL_SetWindowRelativeMouseMode", gpos)
    gblock = sdl[gpos:gend]
    assert "win->x" in gblock and "win->y" in gblock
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
