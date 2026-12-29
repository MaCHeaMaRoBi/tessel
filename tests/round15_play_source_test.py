#!/usr/bin/env python3
"""Round 15 source checks: Play waits for the running file check."""
from pathlib import Path

root = Path(__file__).resolve().parent.parent
main = (root / "src/main.cpp").read_text()
mc_h = (root / "src/mc_install.h").read_text()
mc_cpp = (root / "src/mc_install.cpp").read_text()
ui = (root / "src/launcher_ui.h").read_text()

assert "bool mc_install_verify_running_for(const char *version_id)" in mc_h
assert "mc_install_verify_running_for(" in mc_cpp
assert "mc_install_verify_running_for(" in main
assert "g_verify_play_pending" in main
assert "Checking Minecraft %s files" in main
# The Play action must call the gated starter instead of launching from a
# marker check while startup verification is still running.
assert "request_play_file_check(" in main
play = main[main.index("if (a == A_PLAY || a == A_OFFLINE) {"):]
play = play[:play.index("} else switch (a)")]
assert "request_play_file_check(" in play
assert "start_install_check(ap->version" not in play
# Pending check resumes after the background verify tick and only launches
# through the normal install check once verification finished.
assert "poll_pending_play_check(" in main
assert "mc_install_verify_running_for(" in main
assert "mc_install_verify_snapshot(" in main
# Teardown clears the pending request.
stop = main[main.index("static void stop_all_background_jobs"):]
stop = stop[:stop.index("static int crash_collect_literals")]
assert "g_verify_play_pending = false" in stop
print("round15_play_source_test OK")
