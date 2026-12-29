#!/usr/bin/env python3
"""Round 17 source/doc checks: performance presets only (USB import dropped)."""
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
