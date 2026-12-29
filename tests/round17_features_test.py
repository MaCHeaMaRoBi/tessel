#!/usr/bin/env python3
"""Round 17 source/doc checks: performance presets and USB import."""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def between(text, start, end):
    i = text.index(start)
    j = text.index(end, i)
    return text[i:j]


def main():
    ui = read("src/launcher_ui.h")
    main = read("src/main.cpp")
    launch = read("src/mc_launch.cpp")
    profiles = read("src/profiles.cpp")
    usb = read("src/usb_import.cpp")
    mgr = read("src/usb_import_manager.cpp")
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

    # USB import UI + background manager + read-only/atomic core.
    assert "A_PROFILE_USB_IMPORT" in ui
    assert "Import from USB" in ui
    assert "Overwrite existing items?" in ui
    assert "Circle  Cancel USB operation" in ui
    assert "usb_import_scan" in usb
    assert "usb_import_copy" in usb
    assert "usb_import_validate_zip" in usb
    assert "usb_import_find_usb" in usb
    assert "usb_import_discover_ex" in usb
    assert "usb_import_format_not_found" in usb
    assert "usb_import_errno_name" in usb
    assert "usb_import_valid_name" in usb
    assert "/mnt/usb0" in usb and "/mnt/usb7" in usb
    assert "usb: sandbox probe /mnt" in mgr
    assert "usb: probe mount=%s" in mgr
    assert "tessel_errno=%d" in mgr
    assert "usb_import_find_usb_ex" in mgr
    assert "usb_import_format_not_found" in mgr
    assert "not visible to the app sandbox" in usb
    assert "USB_IMPORT_RESERVE_BYTES" in usb
    assert "profile_perms_ensure_dir_under" in usb
    assert "usb_import_manager_scan_begin" in main
    assert "usb_import_manager_copy_begin" in main
    assert "usb_import_manager_cancel" in main
    assert "usb_import_manager_stop" in main
    assert "usb_import_manager_copy_begin" in mgr
    assert "usb_import_manager_scan_begin" in mgr
    # Enforces no st_size or raw lstat in the new code (PS4 ABI rules).
    for name, text in [("usb_import.cpp", usb), ("usb_import_manager.cpp", mgr)]:
        assert ".st_size" not in text, name
        assert "lstat(" not in text, name

    docs = read("docs/USB_IMPORT.md")
    for needle in [
        "tessel/",
        "mods/",
        "resourcepacks/",
        "shaderpacks/",
        "worlds/",
        "level.dat",
        "pack.mcmeta",
        "never writes, renames or deletes anything on the USB",
        "Overwrite and copy",
        "Circle cancels",
        "PS4 test checklist",
    ]:
        assert needle in docs, needle
    assert "docs/USB_IMPORT.md" in read("README.md")
    assert "test_usb_import" in makefile
    assert "test_usb_import_manager" in makefile
    print("round17_features_test OK")


if __name__ == "__main__":
    main()
