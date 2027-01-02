#!/usr/bin/env python3
"""Source contract checks for the per-profile Online skins option."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def main():
    ui = read("src/launcher_ui.h")
    main_cpp = read("src/main.cpp")
    launch = read("src/mc_launch.cpp")
    profiles = read("src/profiles.cpp")
    online = read("src/online_skins.cpp")
    http = read("src/http.cpp")
    whats_new = read("src/whats_new.cpp")
    makefile = read("Makefile")
    readme = read("README.md")
    docs = read("docs/FEATURES.md")

    assert "A_PROFILE_ONLINE_SKINS_CYCLE" in ui
    assert '"Online skins (needs internet)"' in ui
    assert "profile_online_skins_available" in ui
    assert "mc_version_id_supports_online_skins" in ui
    assert "item == 15 && !show_online_skins" in ui
    assert "Online skins (needs internet): %s" in ui
    assert "Cross  Toggle online skins (checks Mojang, needs internet)" in ui
    assert "Offline LAN guests must join from the LAN world entry, not Add Server." in ui
    assert "Online skins keeps vanilla session checks; direct joins need a signed-in PC account." in ui
    assert "PAGE_NITEMS[P_COUNT] = {5, 3, 1, 1, 18," in ui

    assert "mc_version_id_supports_online_skins" in read("src/mc_version.cpp")
    assert 'strcmp(id, "1.21.11") == 0' in read("src/mc_version.cpp")
    assert 'strcmp(id, "26.4.1") == 0' in read("src/mc_version.cpp")

    assert "online_skins ? 1 : 0" in main_cpp
    assert "prepare_launch(ap, &acct, true, use_online_skins" in main_cpp
    assert "g_online_skins_checker.start(ap->version)" in main_cpp
    assert "ap->online_skins == 1" in main_cpp
    assert "poll_online_skins" in main_cpp
    assert "ONLINE_SKINS_UNREACHABLE_NOTICE" in main_cpp
    assert "online_skins_checked" in main_cpp
    assert "crash_hs_err_snapshot" in main_cpp
    assert "prev_hs_err" in main_cpp
    assert "normal_jvm_exit" in main_cpp
    assert "crash_marker_mark_normal_jvm_exit" in main_cpp
    assert "ignore_online_skins_key_pair" not in main_cpp
    assert "lm.offline" not in main_cpp
    jvm_runner = read("src/jvm_runner.cpp")
    assert "crash_marker_mark_normal_jvm_exit" in jvm_runner
    crash_report = read("src/crash_report.cpp")
    assert "line_is_minecraft_stopping" in crash_report
    assert "clean_exit" in crash_report
    assert "new_hs_err" in crash_report
    assert "Failed to retrieve profile key pair" not in crash_report
    assert "online_skins_keypair" not in crash_report
    assert "line_is_known_benign" not in crash_report
    assert "line_is_benign_log_block_start" not in crash_report
    assert "ignore_online_skins_key_pair" not in crash_report
    assert "out->offline" not in crash_report and "out->online_skins" not in crash_report
    assert "prepare_launch(ap, &acct, false, false" in main_cpp
    assert "profiles_set_online_skins" in main_cpp
    assert "profiles_next_online_skins" in main_cpp
    assert "profile online skins:" in main_cpp
    assert "online_skins=%s|%s" in profiles
    assert "p.online_skins != 0" in profiles
    assert "profile.online_skins" in read("src/settings_backup.cpp")

    assert "online_skins == 1" in launch
    assert "mc_version_id_supports_online_skins(version_id)" in launch
    assert "if (offline_mode && !omit_offline_developer_mode)" in launch
    assert "http_services_probe_get" in online
    assert "http_url_services_probe_allowed" in online
    assert '"Authorization"' not in online  # probe sends no auth/account headers
    assert "Bearer" not in online
    assert "http_services_probe_get" in http
    assert "http_url_services_probe_allowed" in http
    assert 'TESSEL_SERVICES_PUBLIC_KEYS_URL' in read("src/http_policy.h")
    assert 'TESSEL_SERVICES_DISCOVERY_URL' in read("src/http_policy.h")

    assert "Online skins (needs internet)" in whats_new
    assert "1.21.11 and 26.4.1" in whats_new
    assert "online_skins.o" in makefile
    assert "tests/online_skins_test.cpp" in makefile
    assert "tests/round21_online_skins_source_test.py" in makefile
    assert "Online skins (needs internet)" in readme
    assert "Online skins (needs internet)" in docs
    assert "1.21.11" in docs and "26.4.1" in docs
    assert "direct-IP entry" in docs
    troubleshooting = read("docs/TROUBLESHOOTING.md")
    assert "Failed to log in: Invalid session" in troubleshooting
    assert "Add Server" in troubleshooting
    assert "signed-in" in troubleshooting
    print("round21_online_skins_source_test OK")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print(f"round21_online_skins_source_test FAILED: {exc}", file=sys.stderr)
        sys.exit(1)
