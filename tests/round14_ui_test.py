#!/usr/bin/env python3
"""Source contract checks for Round 14 launcher UI text and wiring."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def main():
    ui = read("src/launcher_ui.h")
    readme = read("README.md")
    controls = ui[ui.index("void draw_controls(const UiModel &m)"):
                  ui.index("void draw_footer(const UiModel &m)")]
    assert "L2 (hold) = Shift quick-move" in controls
    assert "D-pad Left moves the cursor" in controls
    assert "Circle = sneak" in controls
    assert "L2 (hold) | Shift" in readme
    assert "D-pad Up / Down / Left / Right | Move the cursor up / down / left / right" in readme
    assert "Cross / Circle | Jump / fly up · Sneak / fly down (`Shift`)" in readme

    main = read("src/main.cpp")
    assert 'Couldn\'t apply performance options. The game may use heavy settings and run out of memory.' in main
    assert 'options patch: profile=%s gameDir=%s renderDistance=%s simulationDistance=%s' in main
    assert 'options patch: profile=%s gameDir=%s failed: %s' in main
    assert 'ui->draw_loading(ap->name, ap->version, offline,' in main
    assert 'options_failed ? OPTIONS_PATCH_NOTICE : NULL' in main
    # The options file and the game --gameDir both come from the same game_dir
    # variable for modern, Fabric and LWJGL 2/pre-1.6 specs.
    prep = main.index('profile_perms_prepare_file("/data/tessel", game_dir, "options.txt"')
    modern = main.index('mc_launch_spec(acct, version_id, asset_index, cp_str.c_str(),\n                       game_dir,', prep)
    lwjgl2 = main.index('mc_launch_spec_lwjgl2(acct, version_id, asset_index, cp_str.c_str(),\n                                   game_dir,', prep)
    assert prep < modern and prep < lwjgl2

    # Item 3: override visibility, settings action with confirmation, and
    # key-name-only crash/log/URL flow.
    assert '{"Disable runtime_env.cfg", A_DISABLE_OVERRIDES}' in ui
    assert '{"Disable runtime_env.cfg", A_DISABLE_OVERRIDES_CONFIRM}' in ui
    assert 'draw_override_disable_confirm' in ui
    assert 'Advanced overrides active' in ui
    assert 'runtime_env.cfg.disabled' in ui
    assert 'jvm_extra.txt is never changed' in ui
    assert 'refresh_overrides(true, "startup")' in main
    assert 'refresh_overrides(true, "launch")' in main
    assert 'logf("overrides: %s %s"' in main
    assert 'overrides_scan("/data/tessel"' in main
    assert 'overrides_disable_runtime_env("/data/tessel"' in main
    assert 'model.overrides = &g_overrides' in main
    assert 'refresh_overrides(false, NULL)' in main
    crash_h = read("src/crash_report.h")
    crash_cpp = read("src/crash_report.cpp")
    assert "const char *overrides_summary = NULL" in crash_h
    assert "Advanced overrides active:" in crash_cpp
    assert "overrides_active" in crash_h
    assert "VK_ERROR_OUT_OF_DEVICE_MEMORY" in crash_cpp
    assert "Failed to allocate descriptor pool" in crash_cpp
    assert "vulkan_oom_hint" in crash_h
    assert "try 720p, render distance 6, and keep memory at 768 MB." in ui
    assert "resetting preferred graphics API to Default" in crash_cpp
    assert "SPVC_ERROR_OUT_OF_MEMORY" in crash_cpp
    assert "opengl_fallback_hint" in crash_h
    assert "The game switched to OpenGL after a crash. Relaunch to retry with Vulkan." in ui
    assert "mc_version_id_requires_vulkan_launch_arg(version_id)" in read("src/mc_launch.cpp")
    assert "26.3" in read("src/mc_version.cpp")

    # Item 5: hide the Resolution row (item 12) for LWJGL 2/pre-1.6 profiles.
    assert "profile_resolution_available" in ui
    assert "mc_version_id_plan_estimate(p->version, NULL)" in ui
    assert "item == 12 && !show_resolution" in ui
    assert "Cross  Cycle resolution (1080p/720p)" in ui
    print("round14_ui_test OK")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print(f"round14_ui_test FAILED: {exc}", file=sys.stderr)
        sys.exit(1)
