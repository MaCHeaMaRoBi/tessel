#!/usr/bin/env python3
"""Round 17 source/doc checks: Play merge and performance presets."""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def main():
    ui = read("src/launcher_ui.h")
    main = read("src/main.cpp")
    launch = read("src/mc_launch.cpp")
    profiles = read("src/profiles.cpp")
    whats_new = read("src/whats_new.cpp")
    play_mode = read("src/play_mode.h")
    makefile = read("Makefile")

    # Performance preset UI + persistence + options patch.
    assert "A_PROFILE_PERFORMANCE_CYCLE" in ui
    assert "Performance: %s" in ui
    assert "Far can crash on PS4, especially on Vulkan versions." in ui
    assert "Cross  Cycle performance (Low/Balanced/Far/Keep)" in ui
    assert "detail_item == 14" in main
    assert "profile performance:" in main
    assert "profiles_set_performance" in main
    assert "profiles_next_performance" in main
    assert "profile->performance" in main
    assert "PROFILE_PERF_BALANCED" in profiles
    assert "PROFILE_PERF_LOW" in profiles
    assert "PROFILE_PERF_FAR" in profiles
    assert "PROFILE_PERF_KEEP" in profiles
    assert 'performance=%s|%s' in profiles
    assert "profiles_performance_from_name" in profiles
    assert 'if (perf == PROFILE_PERF_LOW) return "4";' in launch
    assert 'if (perf == PROFILE_PERF_FAR) return "10";' in launch
    assert 'if (perf == PROFILE_PERF_LOW) return "3";' in launch
    assert 'if (perf == PROFILE_PERF_FAR) return "8";' in launch
    assert "perf_key_is_distance" in launch

    # Single Home Play button: one fewer row, online/offline choice shown under
    # Play, and explicit offline confirmation after sign-in/refresh failure.
    home_items = ui[ui.index("static const Item HOME_ITEMS[] = {"):
                    ui.index("};", ui.index("static const Item HOME_ITEMS[] = {"))]
    assert home_items.count('{"') == 5
    assert '{"Play", A_PLAY}' in home_items
    assert "Play Offline" not in ui
    assert "A_OFFLINE" not in ui
    assert "A_OFFLINE" not in main
    assert "static const int PAGE_NITEMS[P_COUNT] = {5," in ui
    assert "P_PLAY_OFFLINE_CONFIRM" in ui and "P_PLAY_OFFLINE_CONFIRM" in main
    assert "A_PLAY_OFFLINE_CONFIRM" in ui and "A_PLAY_OFFLINE_CONFIRM" in main
    assert "Couldn't sign in. Play offline?" in ui
    assert "Couldn't sign in. Play offline?" in main
    assert "Offline as %s" in play_mode
    assert "Online as %s" in play_mode
    assert "play_mode_text" in ui
    assert "play_launch_decision" in main
    assert "start_play_flow" in main
    assert "PLAY_DECISION_OFFLINE" in play_mode
    assert "PLAY_DECISION_ONLINE" in play_mode
    assert "PLAY_DECISION_WAIT_REFRESH" in play_mode
    assert "PLAY_DECISION_ASK_OFFLINE" in play_mode
    assert "play_mode_test" in makefile
    assert "tests/play_mode_test.cpp" in makefile
    assert "Play Offline" not in whats_new
    assert "Play Offline" not in read("README.md")
    assert "Play Offline" not in read("docs/INSTALL.md")
    assert "Play Offline" not in read("docs/SIGNIN.md")
    assert "Play Offline" not in read("docs/TROUBLESHOOTING.md")
    assert "Play Offline" not in read(".github/ISSUE_TEMPLATE/bug_report.yml")
    assert "Play (offline)" in read(".github/ISSUE_TEMPLATE/bug_report.yml")
    assert "Play (online)" in read(".github/ISSUE_TEMPLATE/bug_report.yml")
    assert "Play offline" in read("docs/RELEASES.md")
    assert "Performance presets" in read("README.md")

    # USB import was dropped: no UI/menu/code/tests/docs or What's New entry.
    assert "Import from USB" not in ui
    assert "P_USB_IMPORT" not in ui
    assert "A_PROFILE_USB_IMPORT" not in ui
    assert "usb_import" not in main
    assert "usb_import" not in makefile
    assert "Import from USB" not in whats_new
    assert "USB import" not in whats_new
    assert not (ROOT / "src/usb_import.cpp").exists()
    assert not (ROOT / "src/usb_import.h").exists()
    assert not (ROOT / "src/usb_import_manager.cpp").exists()
    assert not (ROOT / "src/usb_import_manager.h").exists()
    assert not (ROOT / "tests/usb_import_test.cpp").exists()
    assert not (ROOT / "tests/usb_import_manager_test.cpp").exists()
    assert not (ROOT / "docs/USB_IMPORT.md").exists()
    assert "USB_IMPORT.md" not in read("README.md")
    assert "Import from USB" not in read("README.md")
    assert "Import from USB" not in read("docs/FEATURES.md")
    assert "USB_IMPORT.md" not in read("docs/README.md")
    assert "USB_IMPORT.md" not in read("docs/RELEASES.md")
    assert "Import from USB" not in read("docs/RELEASES.md")
    assert "USB_IMPORT.md" not in read("HANDOFF.md")
    print("round17_features_test OK")


if __name__ == "__main__":
    main()
