#!/usr/bin/env python3
"""Source contract for optional USB keyboard/mouse input (Round 12 Item 3).

The feature is default-off via controls.cfg, uses the public PS4 keyboard and
mouse sysmodules only (never the internal keyboard module), merges with pad
input per source, and leaves the IME/pad paths untouched when no USB keyboard
is connected or the toggle is off.
"""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent


def main() -> int:
    sdl_src = (ROOT / "native/src/sdl3_shim.c").read_text()
    glfw_src = (ROOT / "native/src/glfw_shim.c").read_text()
    controls = (ROOT / "src/controls.h").read_text()
    controls_cpp = (ROOT / "src/controls.cpp").read_text()
    backup = (ROOT / "src/settings_backup.cpp").read_text()

    # Default-off launcher controls + persistence + backup allowlist.
    assert "int mouse_keyboard;" in controls
    assert "int mouse_sensitivity;" in controls
    assert "c->mouse_keyboard = 0;" in controls_cpp
    assert "c->mouse_sensitivity = 1;" in controls_cpp
    assert 'strcmp(key, "mouse_keyboard") == 0' in controls_cpp
    assert 'strcmp(key, "mouse_sensitivity") == 0' in controls_cpp
    assert "mouse_keyboard=%d" in controls_cpp
    assert "mouse_sensitivity=%s" in controls_cpp
    assert "controls.mouse_keyboard=%d" in backup
    assert "controls.mouse_sensitivity=%s" in backup
    assert 'key == "controls.mouse_keyboard"' in backup
    assert 'key == "controls.mouse_sensitivity"' in backup

    # Native shim reads the same controls.cfg keys, default off/normal.
    assert "static PadControls g_ctl = {1, 0, 0, 0, 0, 1, 0, 0, 1};" in sdl_src
    assert 'strcmp(key, "mouse_keyboard") == 0' in sdl_src
    assert 'strcmp(key, "mouse_sensitivity") == 0' in sdl_src
    assert "#include <orbis/Keyboard.h>" in sdl_src
    assert "ORBIS_SYSMODULE_KEYBOARD" in sdl_src
    assert "ORBIS_SYSMODULE_MOUSE" in sdl_src
    assert "ORBIS_SYSMODULE_INTERNAL_KEYBOARD" not in sdl_src

    # Public mouse ABI declared locally (OpenOrbis has no struct).
    assert "typedef struct TesselMouseOpenParam" in sdl_src
    assert "typedef struct TesselMouseData" in sdl_src
    assert "uint8_t reserved[8];" in sdl_src
    assert "sceMouseOpen" in sdl_src and "sceMouseRead" in sdl_src
    assert "sceMouseClose" in sdl_src and "sceMouseInit" in sdl_src
    assert "sceKeyboardOpen" in sdl_src and "sceKeyboardReadState" in sdl_src
    assert "sceKeyboardGetKey2Char" in sdl_src

    # Toggle keys are in the launcher backup allowlist too.
    assert "controls.mouse_keyboard" in backup
    assert "controls.mouse_sensitivity" in backup

    # The default-off path exits before loading/opening sysmodules.
    pump_pos = sdl_src.index("static void pump_usb(void)")
    pump_end = sdl_src.index("static float axis_norm(", pump_pos)
    pump = sdl_src[pump_pos:pump_end]
    assert "load_pad_controls();" in pump
    assert "if (!g_ctl.mouse_keyboard)" in pump
    assert "usb_init_modules();" in pump
    assert pump.index("if (!g_ctl.mouse_keyboard)") < pump.index("usb_init_modules();")

    # Per-source pad/USB merge prevents one source releasing the other.
    assert "g_pad_keys" in sdl_src and "g_usb_keys" in sdl_src
    assert "g_pad_mouse_buttons" in sdl_src and "g_usb_mouse_buttons" in sdl_src
    assert "g_pad_keys[sc] || g_usb_keys[sc]" in sdl_src
    assert "g_pad_mouse_buttons | g_usb_mouse_buttons" in sdl_src
    assert "static void set_usb_key(SDL_Scancode sc, bool down)" in sdl_src
    assert "static void set_usb_mouse_button(int button, bool down)" in sdl_src

    # Pad/mouse/wheel injection; HID usages 4..231 map to SDL scancodes,
    # including Escape (usage 41 == SDL_SCANCODE_ESCAPE).
    assert "sceMouseRead(g_mouse_handle, md, 8)" in sdl_src
    assert "push_mouse_motion(dx, dy);" in sdl_src
    assert "push_mouse_wheel(0.0f, wy);" in sdl_src
    assert "set_usb_mouse_button(1, (b & 1u) != 0);" in sdl_src
    assert "set_usb_mouse_button(3, (b & 2u) != 0);" in sdl_src
    assert "set_usb_mouse_button(2, (b & 4u) != 0);" in sdl_src
    assert "for (int u = 4; u < 232; u++)" in sdl_src
    assert "set_usb_key((SDL_Scancode)u, true);" in sdl_src
    assert "SDL_EVENT_TEXT_INPUT" in sdl_src
    assert "usb_emit_text_cp(cp);" in sdl_src
    assert "g_text_input_active" in sdl_src
    assert "static const float sens[3] = {0.6f, 1.0f, 1.6f};" in sdl_src

    # Hotplug/error cleanup: releases USB keys/buttons and closes handles.
    assert "usb_drop_keyboard" in sdl_src and "usb_drop_mouse" in sdl_src
    assert "sceKeyboardClose(g_kbd_handle)" in sdl_src
    assert "sceMouseClose(g_mouse_handle)" in sdl_src
    assert "usb_release_inputs();" in sdl_src
    assert "usb_shutdown();" in sdl_src
    assert "usb_shutdown();\n    g_usb_running = false;" in sdl_src

    # Direct typing when a USB keyboard is connected; Touchpad still opens the
    # default system IME (manual fallback), and no-USB keeps today's behavior.
    assert "g_manual_ime_request" in sdl_src
    assert "g_manual_ime_request = true;" in sdl_src
    assert "g_manual_ime_request = false;" in sdl_src
    start_pos = sdl_src.index("bool SDL_StartTextInput(SDL_Window *window)")
    start_end = sdl_src.index("bool SDL_StartTextInputWithProperties(", start_pos)
    start = sdl_src[start_pos:start_end]
    assert "!g_manual_ime_request && g_ctl.mouse_keyboard && g_kbd_connected" in start
    assert "!g_ime_running && !g_ime_pending" in start
    assert "StartTextInput (USB keyboard direct)" in start
    assert "g_ime_pending = true;" in start

    # GLFW shim tags USB key events so synthetic char callbacks are skipped and
    # text arrives once through SDL_EVENT_TEXT_INPUT.
    assert "#define TESSEL_USB_KEY_SRC 2" in sdl_src
    assert "#define TESSEL_USB_KEY_SRC 2" in glfw_src
    assert "ev->key.which == TESSEL_USB_KEY_SRC" in glfw_src
    assert "!chat_ime && !usb_key" in glfw_src

    print("native_usb_hid_test OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
