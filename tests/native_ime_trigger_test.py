#!/usr/bin/env python3
"""Source-level self-check for the PS4 IME menu trigger in native shims.

Legacy GLFW Minecraft clients have no text-input-start call for menu fields.
sdl3_shim.c must open the PS4 IME from the unbound Touchpad press in cursor
mode while keeping in-world Touchpad = Tab and the legacy GLFW chat trigger
(D-pad right / T or slash while cursor is disabled).
"""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent


def strip_comments_and_strings(src: str) -> str:
    out = []
    i = 0
    n = len(src)
    while i < n:
        c = src[i]
        if c == "/" and i + 1 < n and src[i + 1] == "/":
            while i < n and src[i] != "\n":
                i += 1
            out.append(" ")
        elif c == "/" and i + 1 < n and src[i + 1] == "*":
            i += 2
            while i + 1 < n and not (src[i] == "*" and src[i + 1] == "/"):
                i += 1
            i += 2
            out.append(" ")
        elif c in ('"', "'"):
            q = c
            i += 1
            while i < n:
                if src[i] == "\\":
                    i += 2
                    continue
                if src[i] == q:
                    i += 1
                    break
                i += 1
            out.append('""')
        else:
            out.append(c)
            i += 1
    return "".join(out)


def extract_block(src: str, start_brace: int) -> str:
    assert src[start_brace] == "{"
    depth = 0
    for i in range(start_brace, len(src)):
        if src[i] == "{":
            depth += 1
        elif src[i] == "}":
            depth -= 1
            if depth == 0:
                return src[start_brace : i + 1]
    raise AssertionError("unbalanced block")


def find_block_after(clean: str, marker: str, nth: int = 0) -> str:
    pos = -1
    for _ in range(nth + 1):
        pos = clean.find(marker, pos + 1)
        assert pos >= 0, f"missing {marker!r}"
    brace = clean.find("{", pos + len(marker))
    assert brace >= 0, f"missing block after {marker!r}"
    return extract_block(clean, brace)


def main() -> int:
    sdl_src = (ROOT / "native/src/sdl3_shim.c").read_text()
    glfw_src = (ROOT / "native/src/glfw_shim.c").read_text()
    sdl = strip_comments_and_strings(sdl_src)
    glfw = strip_comments_and_strings(glfw_src)

    # pump_pad menu/cursor branch vs in-world relative-mouse branch.
    pump_pos = sdl.find("static void pump_pad")
    assert pump_pos >= 0
    menu_marker = "if (!g_relative_mouse)"
    menu_clean_pos = sdl.find(menu_marker, pump_pos)
    assert menu_clean_pos >= 0
    menu_brace = sdl.find("{", menu_clean_pos)
    menu_block = extract_block(sdl, menu_brace)
    assert "touch != p_touch" in menu_block
    assert "SDL_StartTextInput(NULL)" in menu_block
    assert "SDL_SCANCODE_TAB, touch" not in menu_block
    assert "cross != p_menu_cross" in menu_block
    assert "if (cross && !g_ime_running && !g_ime_pending)" in menu_block
    assert "g_menu_probe_due_ns = now + 30000000ull" in menu_block
    # The menu click probe must inject Ctrl+A/C and convert a Minecraft
    # clipboard write into SDL_StartTextInput for the focused text field,
    # reusing the probe-captured text directly as prefill.
    probe_pos = sdl.find("static void menu_probe_poll")
    assert probe_pos >= 0
    probe_end = sdl.find("static void pump_pad", probe_pos)
    assert probe_end > probe_pos
    probe_block = sdl[probe_pos:probe_end]
    assert "set_key(SDL_SCANCODE_LCTRL, true)" in probe_block
    assert "set_key(SDL_SCANCODE_A, true)" in probe_block
    assert "set_key(SDL_SCANCODE_C, true)" in probe_block
    assert "menu click probe -> StartTextInput" in sdl_src
    assert "g_menu_probe_start_ime = true" in probe_block
    assert "SDL_StartTextInput(NULL)" in probe_block
    assert "g_menu_probe_changed = true" in sdl
    assert "g_menu_probe_prefill" in sdl
    assert "bool have_probe_prefill = g_menu_probe_start_ime" in sdl
    assert "g_ime_capture_active = false" in sdl
    assert "menu_probe_poll(now)" in sdl

    # Find the following else (in-world) block of the same if/else.
    after_menu = menu_brace + len(menu_block)
    rest = sdl[after_menu:]
    else_pos = rest.lstrip().find("else")
    assert else_pos == 0, "expected else after menu branch"
    else_abs = after_menu + len(rest) - len(rest.lstrip())
    else_brace = sdl.find("{", else_abs)
    inworld_block = extract_block(sdl, else_brace)
    assert "set_key(SDL_SCANCODE_TAB, touch)" in inworld_block
    assert "SDL_StartTextInput" not in inworld_block

    # Menu trigger logs and calls the existing deferred IME open helper.
    assert '[sdl] menu touchpad -> StartTextInput' in sdl_src
    assert "g_ime_pending = true" in sdl
    assert "g_ime_needs_neutral = true" in sdl

    # Legacy GLFW chat/command trigger remains in gameplay only.
    key_block_pos = glfw.find("case SDL_EVENT_KEY_DOWN:")
    assert key_block_pos >= 0
    chat_region = glfw[key_block_pos : key_block_pos + 2600]
    assert "GLFW_CURSOR_DISABLED" in chat_region
    assert "SDL_SCANCODE_T" in chat_region
    assert "SDL_SCANCODE_SLASH" in chat_region
    assert "SDL_StartTextInput" in chat_region
    assert "action == GLFW_PRESS" in chat_region
    # Modern GLFW clients (26.x) expose hovered EditBoxes via the standard
    # I-beam cursor; clicking one must open the IME directly in glfw_shim.
    assert "GLFW_IBEAM_CURSOR" in glfw
    assert "is_ibeam_cursor" in glfw
    assert "GLFW_STD_CURSOR_BASE 0x100000" in glfw_src
    assert "(unsigned)shape" in glfw
    assert "I-beam field click -> SDL_StartTextInput" in glfw_src
    assert "w->ibeam" in glfw
    assert "SDL_StartTextInput(w->sdl)" in glfw

    print("native_ime_trigger_test OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
