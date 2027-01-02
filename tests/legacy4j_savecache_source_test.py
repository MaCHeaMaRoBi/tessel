#!/usr/bin/env python3
"""Source contract for disabling Legacy4J's saveCache before each launch."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def main():
    hdr = read("src/legacy4j_compat.h")
    cpp = read("src/legacy4j_compat.cpp")
    main_cpp = read("src/main.cpp")
    makefile = read("Makefile")
    dev = read("docs/DEVELOPMENT.md")
    handoff = read("HANDOFF.md")
    features = read("docs/FEATURES.md")
    releases = read("docs/RELEASES.md")
    readme = read("README.md")

    # Legacy4J code-path verification is documented in the header.
    assert "LegacySaveCache.getLevelStorageSource()" in hdr
    assert "ClientMinecraftServerMixin" in hdr
    assert "saveCache" in hdr
    assert "current-world" in hdr

    # Config implementation: canonical path, strict JSON object handling, only
    # modifies saveCache to false, atomically writes with 0666 under profile
    # perms, and never touches world folders.
    assert '"config/legacy/client_options.json"' in cpp
    assert 'cJSON_GetObjectItemCaseSensitive(root, "saveCache")' in cpp
    assert 'cJSON_ReplaceItemInObjectCaseSensitive(' in cpp
    assert 'cJSON_AddBoolToObject(root, "saveCache", 0)' in cpp
    assert 'cJSON_IsFalse(item)' in cpp
    assert 'profile_perms_prepare_file(data_root, game_dir, kConfigRel' in cpp
    assert 'tessel_open_atomic_temp(path, tmp, sizeof(tmp),' in cpp
    assert 'PROFILE_GAME_FILE_MODE' in cpp
    assert 'legacy4j_installed' in cpp
    assert 'ci_contains(e->d_name, "legacy4j")' in cpp
    assert 'ci_ends_with(e->d_name, ".jar")' in cpp
    # The config-writing function never references or modifies current-world/saves.
    cfg_start = cpp.index("int legacy4j_disable_save_cache(")
    scan_pos_early = cpp.index("int legacy4j_find_complete_current_world(")
    cfg_only = cpp[cfg_start:scan_pos_early]
    assert "current-world" not in cfg_only
    assert '"/saves' not in cfg_only and '"saves/' not in cfg_only

    # Called on every prepare_launch (both online and offline paths) before
    # the launch spec is built; no native-pad or version condition gates it.
    assert '#include "legacy4j_compat.h"' in main_cpp
    call = 'legacy4j_disable_save_cache("/data/tessel", game_dir,'
    assert call in main_cpp
    assert main_cpp.count(call) == 1
    prep = main_cpp[main_cpp.index("static bool prepare_launch("):
                    main_cpp.index("static int run_jvm(")]
    assert call in prep
    call_pos = prep.index(call)
    assert call_pos < prep.index("mc_launch_spec(")
    assert call_pos < prep.index("char opt_path[320];")
    assert 'logf("legacy4j: created config with saveCache=false for %s"' in main_cpp
    assert 'logf("legacy4j: disabled saveCache for %s"' in main_cpp
    assert 'legacy4j: saveCache already false for %s' in main_cpp
    assert 'legacy4j: saveCache config failed for %s' in main_cpp

    # Complete-world leftover warning: read-only scan in legacy4j_compat and
    # visible Home warning with the world name + full location.
    assert "legacy4j_find_complete_current_world" in hdr
    assert "regular level.dat" in hdr
    scan_pos = cpp.index("int legacy4j_find_complete_current_world(")
    scan = cpp[scan_pos:]
    assert '/level.dat"' in scan
    assert "S_ISREG" in scan
    assert "opendir" in scan and "closedir" in scan
    assert "rename" not in scan and "unlink" not in scan and "remove(" not in scan
    assert "legacy4j_find_complete_current_world(" in main_cpp
    assert "model.current_world_name" in main_cpp
    assert "model.current_world_path" in main_cpp
    assert "model.current_world_count" in main_cpp
    ui = read("src/launcher_ui.h")
    assert "current_world_name" in ui and "current_world_path" in ui
    assert "Complete world left in current-world: %s" in ui
    assert 'snprintf(wpath, sizeof(wpath), "Location: %s",' in ui
    assert "text_fit(wname, ix, top + 614, 19, warning(), 520);" in ui
    assert "text_fit(wpath, ix, top + 644, 17, warning(), 520);" in ui
    assert "tests/legacy4j_compat_test.cpp" in makefile

    # Unit test + test wiring.
    assert "tests/legacy4j_compat_test.cpp" in makefile
    assert "test_legacy4j_compat" in makefile
    assert "python3 tests/legacy4j_savecache_source_test.py" in makefile
    assert "tests/legacy4j_savecache_source_test.py" in makefile

    # User-facing documentation.
    assert "saveCache" in dev
    assert "Legacy4J" in dev and "utimensat" in dev
    assert "saveCache" in handoff
    assert "saveCache" in features
    assert "saveCache" in releases
    assert "saveCache" in readme
    print("legacy4j_savecache_source_test OK")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print(f"legacy4j_savecache_source_test FAILED: {exc}", file=sys.stderr)
        sys.exit(1)
