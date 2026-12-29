#!/usr/bin/env python3
"""Round 16 checks: profile RAM warning line and screenshot viewer race fix."""
from pathlib import Path

root = Path(__file__).resolve().parent.parent


def read(rel):
    return (root / rel).read_text()


def between(text, start, end):
    i = text.index(start)
    j = text.index(end, i)
    return text[i:j]


def main():
    ui = read("src/launcher_ui.h")
    detail = between(ui, "void draw_profile_detail(const UiModel &m)",
                     "void draw_profile_fabric_api(const UiModel &m)")
    assert 'if (p.ram_mb > 1024)' in detail
    assert ('text_fit("More memory can cause crashes on PS4. '
            '768 or 1024 MB works best."') in detail
    assert "profiles_set_ram" not in detail

    main = read("src/main.cpp")
    shots = between(main, "// Screenshot viewer state:",
                    "static void screenshot_open_profile(")
    assert "g_shot_pending" not in main
    assert "static ScreenshotImage g_shot_result;" in shots
    start_fn = between(shots, "static void screenshot_start_want(void)",
                       "static void screenshot_select(const char *name)")
    assert "screenshot_image_load(\n                spath.c_str(), &g_shot_result" in start_fn
    assert "g_shot_job_token = g_shot_want_token;" in start_fn
    select_fn = between(shots, "static void screenshot_select(const char *name)",
                        "static void screenshot_leave_page(void)")
    assert "g_shot_result" not in select_fn
    assert "g_shot_want_token = ++g_shot_next_token;" in select_fn
    leave_fn = between(shots, "static void screenshot_leave_page(void)",
                       "static void poll_screenshot_job(void)")
    assert "g_shot_result" not in leave_fn
    assert "g_shot_want_token = ++g_shot_next_token;" in leave_fn
    poll_fn = shots[shots.index("static void poll_screenshot_job(void)"):]
    assert "screenshot_request_matches(g_shot_want_token," in poll_fn
    assert "g_shot_job_token, g_shot_want)" in poll_fn
    assert "screenshot_image_clear(&g_shot_result);" in poll_fn
    assert "if (g_shot_want[0])" in poll_fn
    stop = between(main, "static void stop_all_background_jobs",
                   "static int crash_collect_literals")
    assert stop.index("g_shot_job.stop();") < stop.index(
        "screenshot_image_clear(&g_shot_result);")
    # Token helper is implemented and covered by the host C++ screenshot test.
    shots_cpp = read("src/screenshots.cpp")
    assert "bool screenshot_request_matches(uint64_t want_token" in shots_cpp
    assert "screenshot_request_matches(" in read("tests/screenshots_test.cpp")
    print("round16_fixes_test OK")


if __name__ == "__main__":
    main()
