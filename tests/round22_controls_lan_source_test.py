#!/usr/bin/env python3
"""Round 22 source contract: controller remapping, LAN multicast patch and
fresh offline identity defaults.
"""
import hashlib
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MCAST_SRC = ROOT / "java" / "java" / "net" / "MulticastSocket.java"
BUNDLE = ROOT / "assets" / "jre-runtime.bundle"
MCAST_SHA = "b1798104cd348d9d24780ec1d089cbdecae1edeaf6a1a125966190eb9de7f750"
MCAST_CLASS_SHA = "fbe8142fff1fc2d6dcda73d2371e90f933732aa5974aa7f0d6232d563993a6fb"
BUNDLE_SHA = "63f05b90a555545a8170ed643e29bf17416415959d305680a16311bc7c1309bf"
LIB_SDL3_SHA = "3b63e538ba8c39eb8d1541400e5635243ff65e404d7f0265cca427820f7e0899"
LIB_GLFW340_SHA = "7e12dca49421aa851dd645c32c8eaf49349131a940098dae1a5db28da34f9d9f"


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def between(text, start, end):
    i = text.index(start)
    j = text.index(end, i)
    return text[i:j]


def quoted_list(block):
    return re.findall(r'"([^"]+)"', block)


def function_body(text, signature, end_signature):
    return between(text, signature, end_signature)


def norm_expr(expr):
    expr = " ".join(expr.split())
    expr = expr.replace("CTRL_BTN_", "").replace("PAD_BTN_", "")
    return expr


EXPECTED_MENU = {
    "menu_click": "CROSS",
    "menu_back": "OPTIONS",
    "menu_keyboard": "TOUCHPAD",
    "menu_secondary": "CIRCLE",
    "menu_cursor_up": "UP",
    "menu_cursor_down": "DOWN",
    "menu_cursor_left": "LEFT",
    "menu_cursor_right": "RIGHT",
    "menu_quick_move": "L2",
    "menu_inventory": "swap_face ? SQUARE : TRIANGLE",
    "menu_offhand": "swap_face ? TRIANGLE : SQUARE",
    "menu_scroll_up": "L1",
    "menu_scroll_down": "R1",
    "menu_chat_tab": "R3",
    "menu_chat_send": "R2",
}

EXPECTED_GAME = {
    "game_pause": "OPTIONS",
    "game_attack": "swap_triggers ? L2 : R2",
    "game_use": "swap_triggers ? R2 : L2",
    "game_jump": "CROSS",
    "game_sneak": "CIRCLE",
    "game_inventory": "swap_face ? SQUARE : TRIANGLE",
    "game_offhand": "swap_face ? TRIANGLE : SQUARE",
    "game_pick_block": "LEFT",
    "game_drop": "DOWN",
    "game_chat": "RIGHT",
    "game_perspective": "UP",
    "game_sprint": "L3",
    "game_debug": "R3",
    "game_tab": "TOUCHPAD",
    "game_scroll_up": "L1",
    "game_scroll_down": "R1",
}


def check_default_tables():
    cpp = read("src/controls.cpp")
    shim = read("native/src/sdl3_shim.c")
    # Button names and action key names match exactly on both sides.
    cpp_names = quoted_list(between(cpp, "static const char *const k_button_names",
                                     "};"))
    shim_names = quoted_list(between(shim, "static const char *const k_pad_button_names",
                                      "};"))
    assert cpp_names == shim_names
    assert len(cpp_names) == 16
    assert cpp_names[0] == "cross" and cpp_names[-1] == "touchpad"
    cpp_menu = quoted_list(between(cpp, "static const char *const k_menu_keys", "};"))
    shim_menu = quoted_list(between(shim, "static const char *const k_pad_menu_keys", "};"))
    assert cpp_menu == shim_menu == list(EXPECTED_MENU)
    cpp_game = quoted_list(between(cpp, "static const char *const k_game_keys", "};"))
    shim_game = quoted_list(between(shim, "static const char *const k_pad_game_keys", "};"))
    assert cpp_game == shim_game == list(EXPECTED_GAME)

    # Default resolution tables are identical, including swap semantics.
    cpp_fn = function_body(cpp, "int controls_default_binding(",
                           "int controls_binding(")
    shim_fn = function_body(shim, "static int pad_default_binding(",
                            "static int pad_button_from_name(")
    for label, fn, marker, keys, expected in (
        ("controls.cpp menu", cpp_fn, "CTRL_PROFILE_GAME", cpp_menu, EXPECTED_MENU),
        ("sdl3_shim.c menu", shim_fn, "PAD_BIND_GAME", shim_menu, EXPECTED_MENU),
        ("controls.cpp game", cpp_fn, "CTRL_PROFILE_GAME", cpp_game, EXPECTED_GAME),
        ("sdl3_shim.c game", shim_fn, "PAD_BIND_GAME", shim_game, EXPECTED_GAME),
    ):
        part = fn[:fn.index(marker)] if "menu" in label else fn[fn.index(marker):]
        cases = re.findall(r"case\s+[A-Z0-9_]+:\s*return\s+([^;]+);", part)
        assert len(cases) == len(keys), (label, len(cases), len(keys))
        for key, expr in zip(keys, cases):
            assert norm_expr(expr) == expected[key], (label, key, expr)

    # Protected actions are the first entries in each table on both sides.
    cpp_prot = function_body(cpp, "bool controls_action_protected(",
                             "const char *controls_button_name(")
    assert "action >= CTRL_MENU_CLICK && action <= CTRL_MENU_SECONDARY" in cpp_prot
    assert "action >= CTRL_GAME_PAUSE && action <= CTRL_GAME_USE" in cpp_prot
    shim_prot = function_body(shim, "static bool pad_action_protected(",
                              "static int pad_default_binding(")
    assert "action >= PAD_M_CLICK && action <= PAD_M_SECONDARY" in shim_prot
    assert "action >= PAD_G_PAUSE && action <= PAD_G_USE" in shim_prot
    assert list(EXPECTED_MENU)[:4] == [
        "menu_click", "menu_back", "menu_keyboard", "menu_secondary"]
    assert list(EXPECTED_GAME)[:3] == ["game_pause", "game_attack", "game_use"]


def check_controls_runtime_contract():
    shim = read("native/src/sdl3_shim.c")
    main_cpp = read("src/main.cpp")
    ui = read("src/launcher_ui.h")

    # Native controller (GLFW mod) path returns before any remap table lookup.
    pump = function_body(shim, "static void pump_pad(void)",
                         "static bool g_poll_auto_pump")
    native_pos = pump.index("if (native_pad) {")
    native_block = pump[native_pos:pump.index("bool raw[PAD_BTN_COUNT];", native_pos)]
    assert "native_pad_touch_ime((b & ORBIS_PAD_BUTTON_TOUCH_PAD) != 0);" in native_block
    assert "return;" in native_block
    assert "raw[" not in native_block and "resolve_pad_actions" not in native_block
    assert native_pos < pump.index("bool raw[PAD_BTN_COUNT];")
    assert native_pos < pump.index("resolve_pad_actions(PAD_BIND_MENU")

    # Launcher pad navigation is unchanged and never remapped.
    poll_once = function_body(main_cpp, "void poll_once()", "void run()")
    assert "raw_cross = (pressed & ORBIS_PAD_BUTTON_CROSS) != 0;" in poll_once
    assert "raw_circle = (pressed & ORBIS_PAD_BUTTON_CIRCLE) != 0;" in poll_once
    assert "raw_square = (pressed & ORBIS_PAD_BUTTON_SQUARE) != 0;" in poll_once
    assert "pressed & ORBIS_PAD_BUTTON_UP" in poll_once
    assert "pressed & ORBIS_PAD_BUTTON_DOWN" in poll_once
    assert "controls_binding" not in poll_once and "menu_bind" not in poll_once

    # Mode transitions release synthetic state and seed trackers for the new
    # profile so held buttons neither fire fresh presses nor stay latched.
    rel = function_body(shim, "bool SDL_SetWindowRelativeMouseMode(",
                        "bool SDL_GetWindowRelativeMouseMode(")
    assert "release_all_keys();" in rel
    assert "set_mouse_button(1, false);" in rel
    assert "set_mouse_button(2, false);" in rel
    assert "set_mouse_button(3, false);" in rel
    assert rel.index("g_pad_mode_reset = true;") < rel.index("g_relative_mouse = enabled;")
    assert pump.count("if (g_pad_mode_reset) {") == 2
    assert pump.count("g_pad_mode_reset = false;") == 2
    menu_switch = pump[pump.index("bool act[16];"):pump.index("} else {")]
    game_switch = pump[pump.index("} else {\n        /* In-world gameplay"):]
    for var in ("p_cross", "p_circle", "p_options", "p_up", "p_down",
                "p_left", "p_right", "p_square", "p_triangle", "p_touch",
                "p_l1", "p_r1"):
        assert f"{var} =" in menu_switch and f"{var} =" in game_switch
    assert "p_l2 = l2;" in menu_switch
    assert "p_l2 = false;" in game_switch
    assert "l1_repeat_ns = scroll_up ? now + 350000000ull : 0;" in menu_switch
    assert "r1_repeat_ns = scroll_down ? now + 350000000ull : 0;" in game_switch

    # IME owns the pad: releases everything and resets edge trackers; quit
    # clears any pending mode reset.
    ime = between(shim, "if (g_ime_running || g_ime_pending) {",
                  "if (g_ime_needs_neutral) {")
    assert "release_all_keys();" in ime
    assert "usb_release_inputs();" in ime
    assert "set_mouse_button(1, false);" in ime
    assert "set_mouse_button(2, false);" in ime
    assert "set_mouse_button(3, false);" in ime
    assert "reset_pad_edges();" in ime
    assert "g_pad_left_down = g_pad_right_down = false;" in ime
    assert "g_sprint_toggle_on = false;" in ime
    quit_fn = between(shim, "void SDL_Quit(void) {", "bool SDL_SetHint(")
    assert "g_pad_mode_reset = false;" in quit_fn

    # Remap resolution is deterministic first-listed-wins and protected
    # actions are first in table order; finalize resets only protected
    # overrides on a protected conflict and invalid buttons fall back.
    resolve = function_body(shim, "static void resolve_pad_actions(",
                            "static void set_key(")
    assert "bool used[PAD_BTN_COUNT];" in resolve
    assert "if (btn < 0 || btn >= PAD_BTN_COUNT || used[btn])" in resolve
    assert "used[btn] = true;" in resolve
    assert "act[a] = raw[btn];" in resolve
    finalize = function_body(shim, "static void pad_finalize_bindings(",
                             "static void load_pad_controls(")
    assert "over[a] = -1;" in finalize
    assert "out[a] = pad_default_binding(profile, a);" in finalize
    assert "first listed wins" in finalize
    load = function_body(shim, "static void load_pad_controls(",
                         "static void resolve_pad_actions(")
    assert "g_pad_bind_over[profile][a] = -1;" in load
    assert "pad_finalize_bindings();" in load
    assert "char buf[2048];" in load
    assert "pad_bind_key_lookup(key, &profile, &action)" in load

    # Remapped menu/game actions still drive the same synthetic events, and
    # release paths clear held keys/buttons.
    for needle in (
        "set_mouse_button(1, cross);",
        "set_mouse_button(3, circle);",
        "if (options != p_options) {\n            p_options = options;\n            set_key(SDL_SCANCODE_ESCAPE, options);",
        "if (off_btn != p_square) { p_square = off_btn; set_key(SDL_SCANCODE_F, off_btn); }",
        "if (inv_btn != p_triangle) { p_triangle = inv_btn; set_key(SDL_SCANCODE_E, inv_btn); }",
        "if (l2 != p_l2) { p_l2 = l2; set_key(SDL_SCANCODE_LSHIFT, l2); }",
        "set_mouse_button(1, attack_btn);",
        "set_mouse_button(2, left);",
        "set_mouse_button(3, use_btn);",
        "if (cross != p_cross) { p_cross = cross; set_key(SDL_SCANCODE_SPACE, cross); }",
        "if (circle != p_circle) { p_circle = circle; set_key(SDL_SCANCODE_LSHIFT, circle); }",
    ):
        assert needle in shim, needle

    # Both profiles are independently persisted/sanitized by launcher code
    # and the backup allowlist encodes only explicit binding overrides.
    cpp = read("src/controls.cpp")
    backup = read("src/settings_backup.cpp")
    assert "controls_binding_conflict_desc" in cpp
    assert "controls_sanitize_bindings(c);" in cpp
    assert "controls_sanitize_bindings(&safe_controls);" in backup
    assert '"controls.bind.%s=%s\\n"' in backup
    assert 'key.compare(0, 14, "controls.bind.") == 0' in backup
    assert "A_OPEN_CONTROLS_BINDINGS" in ui and "A_CONTROLS_BIND_RESET" in ui
    assert "Button remapping" in ui
    assert '{"Button remapping", A_OPEN_CONTROLS_BINDINGS}' in ui
    assert "controls_reset_bindings(&controls);" in main_cpp
    assert "controls_binding_conflict_desc(" in main_cpp
    assert "controls_save(\"/data/tessel/controls.cfg\"" in main_cpp


def check_lan_and_offline_contract():
    mcast = MCAST_SRC.read_text(encoding="utf-8")
    assert hashlib.sha256(mcast.encode("utf-8")).hexdigest() == MCAST_SHA
    assert "SPDX-License-Identifier: GPL-3.0-only" not in mcast
    assert "GNU General Public License version 2 only" in mcast
    assert 'subject to the "Classpath" exception' in mcast
    assert "SPDX-License-Identifier: GPL-2.0-only WITH Classpath-exception-2.0" in mcast
    assert "Oracle and/or its affiliates" in mcast
    assert "Modified for Tessel's Orbis OpenJDK runtime" in mcast
    low = mcast.lower()
    for forbidden in ("sessionserver", "hasjoined", "mojang", "accesstoken",
                      "signature", "setproperty", "preferipv4stack", "unsafe",
                      "processbuilder", "runtime.getruntime"):
        assert forbidden not in low, forbidden
    assert "package java.net;" in mcast
    assert "NetworkInterface.getNetworkInterfaces()" in mcast
    assert "syntheticWildcardInterface" in mcast

    # No launch flags/networking workaround elsewhere, no forbidden auth,
    # session or signature patching in owned Java/source.
    for d in (ROOT / "src", ROOT / "native" / "src", ROOT / "java", ROOT / "tools"):
        for path in d.rglob("*"):
            if not path.is_file() or path.suffix not in (
                ".c", ".cpp", ".h", ".java", ".py", ".sh"
            ):
                continue
            text = path.read_text(encoding="utf-8", errors="ignore")
            assert "preferIPv4Stack" not in text, path
            assert "sessionserver.mojang.com" not in text, path
            assert "sessionserver" not in text.lower() or path.name == "MulticastSocket.java", path
    auth = read("src/auth.cpp")
    assert "06d83ff4-0129-4a4b-b97c-5c0e8f7d1234" not in auth
    assert "DEFAULT_OFFLINE_UUID" not in auth
    assert 'const char prefix[] = "Player_";' in auth
    assert "if (stat(OFFLINE_PROFILE_PATH, &st) == 0) return true;" in auth
    assert "b[6] = (unsigned char)((b[6] & 0x0f) | 0x40);" in auth
    assert "b[8] = (unsigned char)((b[8] & 0x3f) | 0x80);" in auth
    assert "generate_offline_uuid(id, sizeof(id));" in auth
    assert "write_offline_profile(clean, id)" in auth
    assert "hasJoined" not in auth and "sessionserver" not in auth
    # No launch-argument changes; old patch-module lines stay unchanged.
    launch = read("src/mc_launch.cpp")
    assert "preferIPv4Stack" not in launch
    assert "MulticastSocket" not in launch

    # Runtime bundle tool/sync/test all require the new critical class entry.
    critical = "jdkpatch/base/java/net/MulticastSocket.class"
    assert critical in read("src/runtime_sync.cpp")
    assert critical in read("tools/make_runtime_bundle.py")
    assert critical in read("tests/runtime_sync_test.cpp")
    assert critical in read("tests/runtime_bundle_tool_test.py")
    makefile = read("Makefile")
    assert "tests/offline_profile_test.cpp" in makefile
    assert "python3 tests/multicast_patch_test.py" in makefile
    assert "python3 tests/round22_controls_lan_source_test.py" in makefile

    # Bundled class/hash contract (asset present in local/package workspace;
    # CI host tests skip binary asset checks when staged assets are absent).
    if BUNDLE.is_file():
        data = BUNDLE.read_bytes()
        assert hashlib.sha256(data).hexdigest() == BUNDLE_SHA
        assert data[:8] == b"TESSELB1"
        pos = 8
        entries = {}
        while pos < len(data):
            plen, size = struct.unpack_from("<IQ", data, pos)
            pos += 12
            name = data[pos:pos + plen].decode("utf-8")
            pos += plen
            entries[name] = data[pos:pos + size]
            pos += size
        assert pos == len(data)
        assert len(entries) == 292
        assert hashlib.sha256(entries[critical]).hexdigest() == MCAST_CLASS_SHA
    sdl = ROOT / "assets" / "libSDL3.so"
    glfw = ROOT / "assets" / "libglfw340.so"
    if sdl.is_file():
        assert hashlib.sha256(sdl.read_bytes()).hexdigest() == LIB_SDL3_SHA
    if glfw.is_file():
        assert hashlib.sha256(glfw.read_bytes()).hexdigest() == LIB_GLFW340_SHA

    # Legal/source-offer and docs hash/contract.
    legal = read("LEGAL.md")
    notices = read("THIRD_PARTY_NOTICES.md")
    offer = read("docs/source-offer/README.md")
    for label, text in (("LEGAL", legal), ("NOTICES", notices), ("OFFER", offer)):
        assert MCAST_SHA in text, label
        assert MCAST_CLASS_SHA in text, label
        assert "MulticastSocket" in text, label
        assert "OpenJDK-derived" in text, label
        assert ("GPLv2+CE" in text or "Classpath" in text or "Classpath-exception-2.0" in text), label
    assert "three project-owned patch sources and the" in offer
    assert "GPL-2.0-only WITH Classpath-exception-2.0" in notices
    assert "OpenJDK-derived" in notices
    assert "java/java/**" not in notices
    assert "project-owned GPL-3.0-only `java.base` LAN multicast" not in notices
    assert "java/java/net/MulticastSocket.java" in offer
    handoff = read("HANDOFF.md")
    nreadme = read("native/README.md")
    releases = read("docs/RELEASES.md")
    for text, label in ((handoff, "HANDOFF.md"), (nreadme, "native/README.md")):
        assert LIB_SDL3_SHA[:12] in text, label
        assert LIB_GLFW340_SHA[:12] in text, label
        assert BUNDLE_SHA[:12] in text, label
    assert LIB_SDL3_SHA[:12] in releases and BUNDLE_SHA[:12] in releases
    assert "Button remapping" in read("README.md")
    assert "Button remapping" in read("docs/CONTROLS.md")
    assert "java/java/net/MulticastSocket.java" in read("HANDOFF.md")
    assert "online-mode" in read("docs/TROUBLESHOOTING.md").lower()
    assert "1.29" in read("docs/DEVELOPMENT.md")


def main():
    check_default_tables()
    check_controls_runtime_contract()
    check_lan_and_offline_contract()
    print("round22_controls_lan_source_test OK")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print(f"round22_controls_lan_source_test FAILED: {exc}", file=sys.stderr)
        sys.exit(1)
