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

    # L2 is held as Shift in cursor/inventory mode for quick-move (Shift+click);
    # D-pad Left moves the cursor left again in menus and sends a middle click
    # (pick block) only in-world gameplay. In gameplay Circle remains sneak.
    assert "if (left) dx -= 8.0f * 60.0f * dt;" in menu_block
    assert "if (right) dx += 8.0f * 60.0f * dt;" in menu_block
    assert "set_key(SDL_SCANCODE_LSHIFT, left)" not in menu_block
    assert ("if (l2 != p_l2) { p_l2 = l2; "
            "set_key(SDL_SCANCODE_LSHIFT, l2); }") in menu_block
    assert "if (circle != p_circle) { p_circle = circle; set_key(SDL_SCANCODE_LSHIFT, circle); }" in inworld_block
    assert "set_key(SDL_SCANCODE_LSHIFT, circle || left)" not in inworld_block
    assert "set_mouse_button(2, left)" in inworld_block
    assert "set_mouse_button(2, left)" not in menu_block
    assert "set_mouse_button(2, false)" in menu_block
    assert "set_usb_mouse_button(2, false)" not in menu_block
    assert "D-pad left: no Java emote equivalent" not in sdl_src
    # D-pad Left's middle click uses the pad source and is refreshed every
    # frame, so menu open/close cannot leave it stuck. Clearing the synthetic
    # middle button never clears a middle button held on a USB mouse.
    assert "static void usb_release_mouse_except_middle(void)" in sdl_src
    side_pos = sdl.find("static void usb_release_mouse_except_middle")
    assert side_pos >= 0
    side_block = extract_block(sdl, sdl.find("{", side_pos))
    assert "set_usb_mouse_button(1, false);" in side_block
    assert "set_usb_mouse_button(3, false);" in side_block
    assert "set_usb_mouse_button(2, false)" not in side_block
    rel_pos_check = sdl.find("bool SDL_SetWindowRelativeMouseMode(")
    rel_block_check = extract_block(sdl, sdl.find("{", rel_pos_check))
    assert "usb_release_mouse_except_middle();" in rel_block_check
    assert "set_mouse_button(2, false);" in rel_block_check
    assert "usb_release_inputs();" not in rel_block_check
    assert "g_usb_mouse_buttons" in side_block
    assert "g_mouse_buttons &= ~2" not in sdl
    assert "g_mouse_buttons = 0;" not in sdl[sdl.find("static void pump_pad"):sdl.find("void SDL_PumpEvents")]
    # Shift state participates in modifier tracking and is released with all
    # keys. Modifier state is recomputed from the merged pad/USB key sources.
    assert "if (g_keys[SDL_SCANCODE_LSHIFT] || g_keys[SDL_SCANCODE_RSHIFT])" in sdl
    assert "static void recompute_modstate" in sdl
    ra_pos = sdl.find("static void release_all_keys")
    assert ra_pos >= 0
    ra_block = extract_block(sdl, sdl.find("{", ra_pos))
    assert "g_pad_keys[i] = false;" in ra_block
    assert "g_usb_keys[i] = false;" in ra_block
    assert "push_key((SDL_Scancode)i, false, 0);" in ra_block
    assert "static void reset_pad_edges" in sdl
    assert "p_up = p_down = p_left = p_right = p_l1 = p_r1 = p_l2 = false;" in sdl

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

    # ---- Opt-in chat/command IME confirm mode (default OFF) ----
    # Defaults and config parsing: the shim's PadControls default is all-off
    # and the launcher/backup default + persistence use ime_chat_confirm=0.
    assert "int ime_chat_confirm;" in sdl_src
    assert "static PadControls g_ctl = {1, 0, 0, 0, 0, 1, 0, 0, 1};" in sdl_src
    assert 'strcmp(key, "ime_chat_confirm") == 0' in sdl_src
    controls_src = (ROOT / "src/controls.cpp").read_text()
    assert "c->ime_chat_confirm = 0;" in controls_src
    assert 'strcmp(key, "ime_chat_confirm") == 0' in controls_src
    assert "ime_chat_confirm=%d" in controls_src
    backup_src = (ROOT / "src/settings_backup.cpp").read_text()
    assert "controls.ime_chat_confirm=%d" in backup_src
    assert 'key == "controls.ime_chat_confirm"' in backup_src

    # IME confirm: TEXT_INPUT is pushed first; synthetic Return only in the
    # default/else branch. Opt-in chat confirm keeps chat open and sets the
    # active shortcut context only when both flags are on.
    ime_pos = sdl.find("static void ime_poll")
    assert ime_pos >= 0
    ime_block = extract_block(sdl, sdl.find("{", ime_pos))
    opt_pos = ime_block.find("if (g_ctl.ime_chat_confirm && g_ime_chat_confirm)")
    assert opt_pos >= 0
    else_pos = ime_block.find("} else {", opt_pos)
    assert else_pos > opt_pos, "missing default Return else branch"
    opt_branch = ime_block[opt_pos:else_pos]
    default_branch = ime_block[else_pos:]
    assert "ev.type = SDL_EVENT_TEXT_INPUT;" in ime_block[:opt_pos]
    assert "push_event(&ev);" in ime_block[:opt_pos]
    assert "g_chat_confirm_active = true;" in opt_branch
    assert "g_chat_confirm_ns = SDL_GetTicksNS();" in opt_branch
    assert "SDL_SCANCODE_RETURN" not in opt_branch
    assert "set_key(SDL_SCANCODE_RETURN, true);" in default_branch
    assert "set_key(SDL_SCANCODE_RETURN, false);" in default_branch
    assert "set_key(SDL_SCANCODE_RETURN" not in ime_block[:opt_pos]

    # Chat scope: only a recent in-world D-pad right (T/chat) key or an
    # already-active chat confirm context marks a new IME session as chat.
    # Menu click probes/Touchpad text-field paths never set the hint.
    assert "if (right && g_ctl.ime_chat_confirm) g_chat_entry_hint_ns = now;" in inworld_block
    assert "g_chat_entry_hint_ns" not in probe_block
    assert "g_chat_entry_hint_ns" not in menu_block[:menu_block.find("if (chat_confirm)")]
    start_pos = sdl.find("bool SDL_StartTextInput(")
    assert start_pos >= 0
    start_block = extract_block(sdl, sdl.find("{", start_pos))
    assert "if (g_ctl.ime_chat_confirm)" in start_block
    assert "g_chat_entry_hint_ns" in start_block
    assert "bool chat = g_chat_confirm_active || recent;" in start_block
    assert "g_ime_chat_confirm = chat;" in start_block
    assert "g_ime_chat_confirm = false;" in start_block

    # Extra shortcuts exist only inside the gated active chat-confirm block in
    # cursor mode; the surrounding default menu/IME/cursor path is unchanged.
    chat_pos = menu_block.find("if (chat_confirm)")
    assert chat_pos >= 0
    chat_block = extract_block(menu_block, menu_block.find("{", chat_pos))
    assert "set_key(SDL_SCANCODE_TAB, true);" in chat_block
    assert "set_key(SDL_SCANCODE_TAB, false);" in chat_block
    assert "set_key(SDL_SCANCODE_UP, up);" in chat_block
    assert "set_key(SDL_SCANCODE_DOWN, down);" in chat_block
    assert "set_key(SDL_SCANCODE_RETURN, true);" in chat_block
    assert "set_key(SDL_SCANCODE_RETURN, false);" in chat_block
    assert "chat_confirm_clear();" in chat_block
    menu_rest = menu_block[:chat_pos] + menu_block[chat_pos + len(chat_block):]
    for token in ("p_chat_", "SDL_SCANCODE_TAB", "SDL_SCANCODE_UP",
                  "SDL_SCANCODE_DOWN", "SDL_SCANCODE_RETURN"):
        assert token not in menu_rest, f"opt-in token outside gate: {token}"
    # Default menu mappings stay intact.
    assert "set_mouse_button(1, cross)" in menu_block
    assert "set_mouse_button(3, circle)" in menu_block
    assert "set_key(SDL_SCANCODE_ESCAPE, options)" in menu_block
    assert "set_key(SDL_SCANCODE_F, off_btn)" in menu_block
    assert "set_key(SDL_SCANCODE_E, inv_btn)" in menu_block
    assert "if (touch && !g_ime_running && !g_ime_pending)" in menu_block

    # Clearing/release helpers cover Enter/Escape/StopTextInput, relative-mouse
    # restore, timeout and shutdown; all releases are no-ops when inactive.
    cc_pos = sdl.find("static void chat_confirm_clear(void) {")
    assert cc_pos >= 0
    cc_block = extract_block(sdl, sdl.find("{", cc_pos))
    assert "if (!g_chat_confirm_active && !p_chat_r2 && !p_chat_r3) return;" in cc_block
    assert "set_key(SDL_SCANCODE_UP, false)" in cc_block
    assert "set_key(SDL_SCANCODE_DOWN, false)" in cc_block
    assert "g_chat_confirm_active = false;" in cc_block
    assert "p_chat_r2 = false;" in cc_block
    assert "p_chat_r3 = false;" in cc_block
    stop_pos = sdl.find("bool SDL_StopTextInput(")
    stop_block = extract_block(sdl, sdl.find("{", stop_pos))
    assert "chat_confirm_clear();" in stop_block
    assert "g_ime_chat_confirm = false;" in stop_block
    assert "g_chat_entry_hint_ns = 0;" in stop_block
    rel_pos = sdl.find("bool SDL_SetWindowRelativeMouseMode(")
    rel_block = extract_block(sdl, sdl.find("{", rel_pos))
    assert "chat_confirm_clear();" in rel_block
    assert "g_chat_entry_hint_ns = 0;" in rel_block
    assert "if (options && g_chat_confirm_active)" in menu_block
    timeout_pos = sdl.find("CHAT_CONFIRM_TIMEOUT_NS")
    assert timeout_pos >= 0
    pump_pos2 = sdl.find("static void pump_pad")
    pump_block = extract_block(sdl, sdl.find("{", pump_pos2))
    assert "now - g_chat_confirm_ns > CHAT_CONFIRM_TIMEOUT_NS" in pump_block
    assert "chat confirm: context timeout; clearing shortcuts" in sdl_src
    quit_pos = sdl.find("void SDL_Quit(")
    quit_block = extract_block(sdl, sdl.find("{", quit_pos))
    assert "g_chat_entry_hint_ns = 0;" in quit_block
    assert "g_ime_chat_confirm = false;" in quit_block
    assert "g_chat_confirm_active = false;" in quit_block
    assert "p_chat_r2 = p_chat_r3 = false;" in quit_block

    # Default-off preservation: every new shortcut/Return-suppression path is
    # gated on g_ctl.ime_chat_confirm (default 0) and/or the active flag, which
    # starts false and is only set in the gated IME chat-confirm branch.
    assert sdl_src.count("g_chat_confirm_active = true;") == 1
    assert "if (g_ctl.ime_chat_confirm && g_chat_confirm_active" in pump_block
    assert "bool chat_confirm = g_ctl.ime_chat_confirm && g_chat_confirm_active;" in menu_block

    print("native_ime_trigger_test OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
