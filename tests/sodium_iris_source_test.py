#!/usr/bin/env python3
"""Source-level wiring/security checks for one-tap Sodium + Iris install."""
from pathlib import Path

root = Path(__file__).resolve().parent.parent


def read(rel):
    return (root / rel).read_text()


def between(text, start, end):
    i = text.index(start)
    j = text.index(end, i)
    return text[i:j]


def main():
    hdr = read("src/sodium_iris.h")
    pure = read("src/sodium_iris.cpp")
    mod_h = read("src/modrinth.h")
    mod = read("src/modrinth.cpp")
    ui = read("src/launcher_ui.h")
    main = read("src/main.cpp")
    makefile = read("Makefile")

    # Exact pinned pairs from the audit.
    for version_id in (
        "eWibLX0f", "uGvVQBnw", "MwcLS51S",
        "tZQ3jqnf", "sZbVsl2Q",
        "aBAd8A8F", "rkdTcxoT", "ka9PDlsN",
        "BPX6fK06", "4GyXKCLd", "hq98tuSS",
        "yrEIcolH", "OihdIimA", "s5eFLITc",
        # Extended OpenGL-family pins (Stage A).
        "IQ3UGSc2", "YAGZ1cCS", "1turazSM",
        "qk28POfr", "74Y5Z8fo", "ogIRhnAJ",
        "nyAmoHlr", "b4hTi3mo", "wN6PuLPa",
        "GCdY4I8I", "IZskON6d", "JjUWi3Lj",
        "ocg4hG3t", "OwLQelEI", "1bvcmYOc",
        "oGwyXeEI", "u1OEbNKx", "zsoi0dso",
        "xAFIszFy", "UEjZZNue", "SzAjFUSx", "qyGMuaY6",
        "wLq4rGsB", "gXZfuKxx", "xQYJAYTI",
        "p96k10UR", "c3YkZvne", "Ca054sTe",
        "F5TVHWcE", "pJRT8Zxt", "Rhzf61g1",
        "JntuF9Ul", "g58ofrov",
        "vczmWJBj", "sFfidWgd", "a98UkgML",
        "tV4Gc0Zo",
        # Stage B: 26.4.1 opt-in Experimental OpenGL pins.
        "PBs6hru1", "Q5eO2uNw", "nBF8yX1c",
    ):
        assert f'"{version_id}"' in pure, version_id
    assert '"1.21.5"' not in pure
    assert "SODIUM_IRIS_RAM_TOO_LOW" in pure
    assert "mc26.1.1-0.8.9-fabric" in pure
    assert "1.10.9+26.1-fabric" in pure
    assert "mc26.1.2-0.9.2-fabric" in pure
    assert "1.11.4+26.1-fabric" in pure
    assert "sodium_iris_is_vulkan_version" in hdr and pure
    assert "Not supported for shaders" in pure and "Vulkan backend" in pure
    assert "SODIUM_IRIS_RAM_RECOMMENDED 1024" in hdr
    assert "SODIUM_IRIS_RAM_MINIMUM 1024" in hdr
    assert "sodium_iris_jar_conflicts" in hdr and pure
    assert "sodium-fabric-" in pure and "iris-fabric-" in pure
    assert "fabric-api-" in pure
    # Pure module must not perform I/O/network or hash work itself.
    for bad in ("http_get", "http_request", "modrinth", "AsyncJob", "fopen",
                "opendir", "sha512", "sha1", "unlink", "rename("):
        assert bad not in pure, bad

    # Worker API and shared Modrinth pipeline reuse.
    assert "modrinth_sodium_iris_begin(" in mod_h
    assert "bool sodium_iris" in mod_h
    assert "modrinth_sodium_iris_begin(" in mod
    assert "MR_OP_SODIUM_IRIS" in mod
    assert "sodium_iris_pin(" in mod
    assert "modrinth_version_check_pin(" in mod
    assert "modrinth_pin_required_dependency(" in mod
    assert "modrinth_resolve_dependencies(" in mod
    assert "sodium_iris_jar_conflicts" in pure  # helper used via kind check
    assert "pinned_jar_conflict_check(" in mod
    assert "sodium_iris_jar_kind(" in mod
    assert "pinned_jar_conflict_check(mods_dir, plan, plan_count" in mod
    assert "existing_fabric_api_jar_count(" in mod
    assert "keep_existing_fabric_api" in mod
    assert "http_modrinth_get(" in mod and "modrinth_file_verify(" in mod
    # Never duplicate raw network/hash logic in pinned work.
    assert "http_request(" not in mod
    assert "http_get(" not in mod
    assert "sha512_update" not in mod
    # Pinned operation creates both directories via profile_perms-backed helper.
    assert "profile_perms_ensure_dir(\"/data/tessel\", gd, NULL" in mod
    assert 'modrinth_game_subdir(gd, "shaderpacks", true' in mod
    assert 'modrinth_game_subdir(gd, "mods", true' in mod
    assert "PROFILE_GAME_DIR_MODE" in read("src/modrinth_manifest.cpp")
    assert "PROFILE_GAME_FILE_MODE" in read("src/modrinth_manifest.cpp")
    assert "http_get_impl(url, out_path, status, bytes, err, true, rate_limit," in read("src/http.cpp")
    # Unsupported gating cannot start install.
    begin = between(mod, "int modrinth_sodium_iris_begin", "int modrinth_remove_begin")
    assert "sodium_iris_support(" in begin
    assert "SODIUM_IRIS_SUPPORTED" in begin
    assert "return -1" in begin
    assert "sodium_iris_pin(" in begin
    assert "ctx->is_fabric = true" in begin

    # UI entry/confirm page and preserved profile-detail index mapping.
    assert "P_PROFILE_SODIUM_IRIS" in ui
    assert "A_PROFILE_INSTALL_SODIUM_IRIS" in ui
    assert "A_SODIUM_IRIS_CONFIRM" in ui
    detail_items = between(ui, "static const Item PROFILE_DETAIL_ITEMS[] = {",
                           "static const Item PROFILE_DELETE_ITEMS[] = {")
    # Existing indices 0..10 stay put; Sodium + Iris stays at 11, Resolution
    # is appended at 12, and Back is last at 13.
    order = [
        "A_PROFILE_SET_ACTIVE", "A_PROFILE_RAM_CYCLE", "A_PROFILE_JVM_EDIT",
        "A_PROFILE_RENAME", "A_PROFILE_DELETE", "A_PROFILE_WORLDS",
        "A_PROFILE_SCREENSHOTS", "A_PROFILE_INSTALL_FABRIC_API",
        "A_PROFILE_RESOURCE_PACKS", "A_PROFILE_COLOR_CYCLE",
        "A_OPEN_MODRINTH", "A_PROFILE_INSTALL_SODIUM_IRIS",
        "A_PROFILE_RESOLUTION_CYCLE", "A_PROFILE_GRAPHICS_CYCLE", "A_BACK",
    ]
    positions = [detail_items.index(a) for a in order]
    assert positions == sorted(positions)
    assert "Install Sodium + Iris" in detail_items
    # Stage B: Graphics backend row is dynamic and hidden except on 26.4.1;
    # default profile-detail layout keeps Back at index 13 for other versions.
    assert "profile_graphics_backend_available" in ui
    assert "profile_detail_row_count" in ui
    assert "profile_detail_row_item" in ui
    assert "A_PROFILE_GRAPHICS_CYCLE" in ui
    assert "mc_version_id_opengl_backend_viable" in ui
    assert "profile_graphics_backend_available" in read("src/mc_version.cpp") or "mc_version_id_opengl_backend_viable" in read("src/mc_version.cpp")
    assert "Graphics backend: %s" in ui
    assert "profile_graphics_backend_available(&pp)" in main
    assert "profiles_next_graphics_backend" in main
    assert "profile graphics backend:" in main
    # Stage B: confirm page switches 26.4.1 to OpenGL explicitly.
    assert "sodium_iris_requires_opengl_backend" in hdr and pure and main
    assert "sodium_iris_requires_opengl_backend(pp.version)" in main
    assert "PROFILE_GRAPHICS_OPENGL" in main
    assert "OpenGL (Experimental)" in read("src/profiles.cpp")
    assert "confirm switches this profile to OpenGL" in ui
    assert "P_PROFILE_SODIUM_IRIS" in ui and "draw_profile_sodium_iris" in ui
    assert "sodium_iris_page_supported" in ui
    assert "draw_sodium_iris_left" in ui
    assert "Sodium + Iris not supported" in ui
    assert "Performance: expect lower FPS and a long first shader compile." in ui
    assert "Use lightweight shader packs and render distance 4-6." in ui
    assert "sodium_iris_ram_advice" in ui
    assert "Suggested %d MB" in ui or "suggested %d MB" in ui
    assert "512/768 too low; 1280+ risks OOM" in ui
    # Stage C: explicit RAM raise offer on the Sodium + Iris confirmation page.
    assert "sodium_iris_should_offer_ram_raise" in hdr and pure
    assert "sodium_iris_should_offer_ram_raise" in ui and main
    assert "Raise RAM to %d MB + install" in ui
    assert "Raise RAM to %d MB + install" in main
    assert "Install without changing RAM" in ui and main
    assert "sodium_iris_page_offer_ram" in ui
    assert "profiles_set_ram(&next, detail_idx" in main
    # The offer never applies silently: only the confirmed install action
    # raises RAM, together with an atomic profile save; Cancel leaves it.
    sodium_block = main[main.rindex("if (page == P_PROFILE_SODIUM_IRIS) {"):]
    sodium_block = between(sodium_block,
                           "if (page == P_PROFILE_SODIUM_IRIS) {",
                           "if (page == P_CRASH_REPORT) {")
    assert "bool raise_ram = offer_ram && sel == 0" in sodium_block
    assert "bool do_install" in sodium_block
    assert "if (raise_ram || switch_opengl)" in sodium_block
    assert "profiles_set_ram(&next, detail_idx" in sodium_block
    assert "profiles_save(PROFILE_CFG, &next)" in sodium_block
    assert "SODIUM_IRIS_RAM_MINIMUM > PROFILE_RAM_MAX" in sodium_block
    assert "Shaderpacks are not downloaded" in ui
    assert "never overwritten" in ui
    assert "Pinned Modrinth versions (exact IDs, SHA-512 verified before install)" in ui
    assert "pin->fabric_api_version_id" in ui
    assert "pin->sodium_version_id" in ui
    assert "pin->iris_version_id" in ui
    assert "shaderpacks folder" in ui
    assert "Install Sodium + Iris" in ui
    assert "Confirm install of Fabric API + Sodium + Iris" in ui
    assert "Circle  Cancel installation" in ui

    # main.cpp wiring: profile detail entry, confirm action, busy/cancel guards.
    assert '#include "sodium_iris.h"' in main
    assert "sodium_iris_profile_state" in main
    assert "modrinth_sodium_iris_begin(" in main
    assert "page = P_PROFILE_SODIUM_IRIS" in main
    assert "page == P_PROFILE_SODIUM_IRIS" in main
    assert "sel == 11" in main  # new profile-detail index
    assert "P_PROFILE_FABRIC_API" in main and "sel = 7;" in main
    assert "sel = 10;" in main  # Browse Modrinth back mapping preserved
    assert "sel = 8;" in main and "sel = 6;" in main and "sel = 5;" in main
    assert "sel = 11;" in main and "sel = 4;" in main
    assert "modrinth_cancel()" in main
    assert "modrinth_busy()" in main
    circle = between(main, "if (in.circle && page != P_HOME)", "else if (in.cross)")
    assert "page == P_PROFILE_SODIUM_IRIS" in circle
    cross = between(main, "} else if (in.cross) {", "drawn:")
    assert "page == P_PROFILE_SODIUM_IRIS" in cross
    assert "sst != SODIUM_IRIS_SUPPORTED" in cross
    assert "sel == 0" in cross
    assert "modrinth_sodium_iris_begin(" in cross
    assert "Circle cancels" in cross
    # Profile detail action at index 11 opens page, index 12 falls through to Back.
    detail = main[main.rindex("if (page == P_PROFILE_DETAIL) {"):]
    detail = between(detail, "if (page == P_PROFILE_DETAIL) {",
                     "if (page == P_PROFILE_FABRIC_API) {")
    assert "sel == 10)" in detail and "sel == 11)" in detail
    assert "page = P_PROFILE_SODIUM_IRIS" in detail
    stop = between(main, "static void stop_all_background_jobs",
                   "static int crash_collect_literals")
    assert "modrinth_stop();" in stop
    busy = between(main, "static bool start_install_check", "static bool begin_fabric_job")
    assert "modrinth_busy()" in busy
    # Footer cancel hint covers the pinned page as well.
    assert "m.page == P_MODRINTH ||" in ui
    assert "m.page == P_PROFILE_SODIUM_IRIS" in ui

    # Makefile wiring.
    assert "sodium_iris.o" in makefile
    assert "src/sodium_iris.cpp" in makefile
    assert "tests/sodium_iris_test.cpp" in makefile
    assert "python3 tests/sodium_iris_source_test.py" in makefile
    print("sodium_iris_source_test: ok")


if __name__ == "__main__":
    main()
