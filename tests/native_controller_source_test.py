#!/usr/bin/env python3
"""Source contract checks for per-profile Native controller (mods) on 1.21.11."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def between(text, start, end):
    i = text.index(start)
    j = text.index(end, i)
    return text[i:j]


def main():
    pad = read("native/src/pad_state.h")
    sdl = read("native/src/sdl3_shim.c")
    glfw = read("native/src/glfw_shim.c")
    ui = read("src/launcher_ui.h")
    main_cpp = read("src/main.cpp")
    profiles = read("src/profiles.cpp")
    backup = read("src/settings_backup.cpp")
    whats_new = read("src/whats_new.cpp")
    makefile = read("Makefile")
    readme = read("README.md")
    features = read("docs/FEATURES.md")

    # Shared raw-pad ABI.
    assert "typedef struct TesselPadRawState" in pad
    assert "int tessel_sdl_pad_state(TesselPadRawState *out);" in pad
    assert '#include "pad_state.h"' in sdl
    assert '#include "pad_state.h"' in glfw
    assert '#include "display_modes.h"' in glfw

    # SDL3: opt-in only, raw axes without Tessel dead-zone/curve, neutral while
    # the PS4 IME owns the pad, and no synthetic pad->mouse/keyboard output.
    assert 'getenv("TESSEL_NATIVE_PAD")' in sdl
    assert 'strcmp(v, "1") == 0' in sdl
    helper_start = sdl.index("int tessel_sdl_pad_state(TesselPadRawState *out)")
    helper_end = sdl.index("static void native_pad_touch_ime(", helper_start)
    helper = sdl[helper_start:helper_end]
    assert "if (!native_pad_enabled()) return 0;" in helper
    assert "if (g_ime_running || g_ime_pending || g_ime_needs_neutral) return 1;" in helper
    assert "axis_norm(g_pad.leftStick.x)" in helper
    assert "stick_curve" not in helper
    assert "out->left_trigger = l2;" in helper
    assert "out->right_trigger = r2;" in helper
    assert "static void native_pad_touch_ime(bool touch)" in sdl
    touch_fn = between(sdl, "static void native_pad_touch_ime(bool touch)",
                       "static void pump_pad(void)")
    assert "SDL_StartTextInput(NULL)" in touch_fn
    assert "g_manual_ime_request = true;" in touch_fn
    pump = between(sdl, "static void pump_pad(void)",
                   "static bool g_poll_auto_pump")
    assert "const bool native_pad = native_pad_enabled();" in pump
    assert "if (!native_pad) menu_probe_poll(now);" in pump
    assert "if (native_pad) {" in pump
    assert "native_pad_touch_ime((b & ORBIS_PAD_BUTTON_TOUCH_PAD) != 0);" in pump
    assert pump.index("if (native_pad) {") < pump.index("bool cross =")
    assert pump.index("if (native_pad) {") < pump.index("if (!g_relative_mouse)")
    # Existing default path stays intact.
    assert "set_key(SDL_SCANCODE_W, w);" in pump
    assert "push_mouse_motion(dx, dy);" in pump
    assert "D-pad left: no Java emote equivalent" not in sdl

    # GLFW: off keeps old no-joystick responses; on exposes jid 0 as a standard
    # PS4 gamepad from the shared raw snapshot.
    assert 'getenv("TESSEL_NATIVE_PAD")' in glfw
    assert 'strcmp(v, "1") == 0' in glfw
    assert 'sceKernelDlsym(g_sdl_mod, "tessel_sdl_pad_state"' in glfw
    assert '#define TESSEL_PS4_PAD_NAME "PS4 Controller"' in glfw
    assert '#define TESSEL_PS4_PAD_GUID "' in glfw
    assert "int glfwJoystickPresent(int jid)" in glfw
    assert "if (jid != 0 || !native_pad_enabled()) return GLFW_FALSE;" in glfw
    assert "int glfwJoystickIsGamepad(int jid)" in glfw
    assert "return read_native_pad(&st) ? GLFW_TRUE : GLFW_FALSE;" in glfw
    assert "out[GLFW_GAMEPAD_BUTTON_A] = st->cross ? GLFW_PRESS : GLFW_RELEASE;" in glfw
    assert "out[GLFW_GAMEPAD_BUTTON_DPAD_UP]" in glfw
    assert "out[GLFW_GAMEPAD_AXIS_LEFT_X] = st->left_x;" in glfw
    assert "out[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] = st->left_trigger * 2.0f - 1.0f;" in glfw
    assert "fill_gamepad_buttons(&st, state->buttons);" in glfw
    assert "fill_gamepad_axes(&st, state->axes);" in glfw
    assert "if (!native_pad_enabled()) return GLFW_FALSE;\n    return GLFW_TRUE;" in glfw
    assert "static void native_pad_poll_connection(void)" in glfw
    assert "native_pad_poll_connection();" in glfw

    # Legacy4J fullscreen sizing uses a separate per-launch flag (installed
    # status), independent of Native controller mode; see
    # tests/legacy4j_fullscreen_source_test.py for the full contract.
    create_block = between(glfw, "GLFWwindow *glfwCreateWindow(", "void glfwDestroyWindow(")
    assert "if (monitor && legacy4j_fullscreen_fix_enabled())" in create_block
    assert "tessel_fullscreen_window_size(1, mode->width, mode->height," in create_block
    assert 'sdl.SDL_CreateWindow(title ? title : "", create_w, create_h, flags)' in create_block
    assert "native_pad_enabled()" not in create_block
    monitor_block = between(glfw, "void glfwSetWindowMonitor(", "int glfwGetWindowAttrib(")
    assert "const int legacy4j_fs = monitor != NULL && legacy4j_fullscreen_fix_enabled();" in monitor_block
    assert "tessel_fullscreen_window_size(1, mode->width, mode->height," in monitor_block
    assert "sdl.SDL_SetWindowSize(w->sdl, target_w, target_h);" in monitor_block
    assert "size_cb_invoke(w);" in monitor_block
    assert "w->width = width;\n        w->height = height;" in monitor_block
    assert "native_pad_enabled()" not in monitor_block

    # Launcher UI: exact 1.21.11 only, Experimental, off by default, warning.
    assert "A_PROFILE_NATIVE_CONTROLLER_CYCLE" in ui
    assert '"Native controller (mods)"' in ui
    assert "profile_native_controller_available" in ui
    assert "mc_version_id_supports_native_controller" in ui
    assert "item == 16 && !show_native_controller" in ui
    assert '"Native controller (mods): %s"' in ui
    assert '"On (Experimental)" : "Off (default)"' in ui
    assert "Native controller needs a controller mod (for example Legacy4J)." in ui
    assert "Without one, the PS4 pad will not work in game. Touchpad still opens the keyboard." in ui
    assert "Cross  Toggle native controller (experimental; requires a controller mod)" in ui
    assert "item == 17) hint = \"Cross  Back to profiles\"" in ui
    assert "PAGE_NITEMS[P_COUNT] = {5, 3, 1, 1, 18," in ui

    # Per-launch environment: explicit 0/1 on every launch, stale file removed
    # on failure, derived from the live profile/version only.
    assert "TESSEL_NATIVE_PAD=%d" in main_cpp
    assert "native_pad ? 1 : 0" in main_cpp
    assert "remove(LAUNCH_ENV_CFG);" in main_cpp
    assert "bool native_pad = profile->native_controller == 1 &&" in main_cpp
    assert "mc_version_id_supports_native_controller(version_id)" in main_cpp
    assert "write_launch_env(lwjgl3, resolution_w, resolution_h, modern_sdl," in main_cpp
    assert "profiles_set_native_controller" in main_cpp
    assert "profiles_next_native_controller" in main_cpp
    assert "profile native controller:" in main_cpp
    assert "Native controller (mods): On (Experimental)" in main_cpp

    # Profile persistence/backup: default off omitted, strict tokens, exact
    # 1.21.11 only, reset on version change.
    assert "native_controller=%s|%s" in profiles
    assert "p.native_controller != 0" in profiles
    assert "mc_version_id_supports_native_controller" in profiles
    assert "version_changed" in profiles
    assert "profile.native_controller" in backup
    assert "native controller setting for unsupported version" in backup

    # Docs/notes/test wiring.
    assert "Native controller (mods)" in whats_new
    assert "Legacy4J" in whats_new
    assert "Native controller (mods)" in readme
    assert "Native controller (mods)" in features
    assert "python3 tests/native_controller_source_test.py" in makefile
    assert "tests/native_controller_source_test.py" in makefile
    print("native_controller_source_test OK")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print(f"native_controller_source_test FAILED: {exc}", file=sys.stderr)
        sys.exit(1)
