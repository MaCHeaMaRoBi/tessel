#!/usr/bin/env python3
"""Source contract for Legacy4J fullscreen sizing independent of Native controller."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def between(text, start, end):
    i = text.index(start)
    j = text.index(end, i)
    return text[i:j]


def main():
    main_cpp = read("src/main.cpp")
    glfw = read("native/src/glfw_shim.c")
    modes = read("native/src/display_modes.h")
    makefile = read("Makefile")
    dev = read("docs/DEVELOPMENT.md")
    handoff = read("HANDOFF.md")
    readme = read("README.md")
    releases = read("docs/RELEASES.md")

    # write_launch_env always writes the separate flag, even when lwjgl3 is
    # false; a failed write removes the file to prevent stale carry-over.
    env_fn = between(main_cpp, "static void write_launch_env(", "static CrashReportView g_crash_view;")
    assert "bool legacy4j_fullscreen)" in env_fn
    assert 'fprintf(f, "TESSEL_LEGACY4J_FULLSCREEN=%d\\n",' in env_fn
    assert "legacy4j_fullscreen ? 1 : 0" in env_fn
    assert env_fn.index("TESSEL_LEGACY4J_FULLSCREEN=%d") < env_fn.index("fflush(f)")
    assert "remove(LAUNCH_ENV_CFG);" in env_fn

    # prepare_launch detects Legacy4J installed status independently of the
    # Native controller setting/version support and passes it on every launch.
    prep = between(main_cpp, "static bool prepare_launch(", "static int run_jvm(")
    assert "bool legacy4j_present = legacy4j_installed(game_dir);" in prep
    assert "write_launch_env(lwjgl3, resolution_w, resolution_h, modern_sdl,\n                     native_pad, legacy4j_present);" in prep
    assert "legacy4j_present" not in prep[prep.index("bool native_pad ="):prep.index("write_launch_env(",
                                                                                     prep.index("bool native_pad ="))]
    assert 'logf("play: legacy4j fullscreen fix enabled for %s", version_id);' in prep

    # GLFW uses a dedicated cached env helper reading TESSEL_LEGACY4J_FULLSCREEN,
    # never native_pad_enabled(), for fullscreen sizing.
    assert "static bool legacy4j_fullscreen_fix_enabled(void);" in glfw
    helper = between(glfw, "static bool legacy4j_fullscreen_fix_enabled(void) {", "static bool read_native_pad(")
    assert 'getenv("TESSEL_LEGACY4J_FULLSCREEN")' in helper
    assert 'strcmp(v, "1") == 0' in helper
    assert "tessel_launch_env_apply();" in helper
    create_block = between(glfw, "GLFWwindow *glfwCreateWindow(", "void glfwDestroyWindow(")
    assert "if (monitor && legacy4j_fullscreen_fix_enabled())" in create_block
    assert "native_pad_enabled()" not in create_block
    monitor_block = between(glfw, "void glfwSetWindowMonitor(", "int glfwGetWindowAttrib(")
    assert "const int legacy4j_fs = monitor != NULL && legacy4j_fullscreen_fix_enabled();" in monitor_block
    assert "native_pad_enabled()" not in monitor_block
    assert "tessel_fullscreen_window_size(1, mode->width, mode->height," in create_block
    assert "tessel_fullscreen_window_size(1, mode->width, mode->height," in monitor_block
    assert "tessel_legacy4j" not in modes  # helper remains generic
    assert "whenever Legacy4J is installed" in modes

    # Off/no-Legacy4J path unchanged: no env -> helper cached 0 -> old sizing.
    assert "cached = (v && strcmp(v, \"1\") == 0) ? 1 : 0;" in helper

    assert "python3 tests/legacy4j_fullscreen_source_test.py" in makefile
    assert "tests/legacy4j_fullscreen_source_test.py" in makefile
    for doc in (dev, handoff):
        assert "TESSEL_LEGACY4J_FULLSCREEN" in doc
        assert "Legacy4J" in doc
    assert "Legacy4J" in readme and "fullscreen" in readme.lower()
    assert "TESSEL_LEGACY4J_FULLSCREEN" in releases
    print("legacy4j_fullscreen_source_test OK")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print(f"legacy4j_fullscreen_source_test FAILED: {exc}", file=sys.stderr)
        sys.exit(1)
