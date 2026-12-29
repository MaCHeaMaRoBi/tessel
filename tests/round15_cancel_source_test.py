#!/usr/bin/env python3
"""Round 15 source checks: Modrinth/Fabric cancel cleanup and final commit."""
from pathlib import Path

root = Path(__file__).resolve().parent.parent


def read(rel):
    return (root / rel).read_text()


def between(text, start, end):
    i = text.index(start)
    j = text.index(end, i)
    return text[i:j]


def main():
    mod_h = read("src/modrinth.h")
    mod = read("src/modrinth.cpp")
    main_cpp = read("src/main.cpp")
    ui = read("src/launcher_ui.h")
    fab_h = read("src/fabric.h")
    fab = read("src/fabric.cpp")
    api_h = read("src/fabric_api.h")
    api = read("src/fabric_api.cpp")

    # Modrinth: final verified-file commit is non-cancelable and atomic with
    # respect to cancel; the UI does not offer cancel during COMMITTING.
    assert "bool modrinth_phase_cancellable(ModrinthPhase phase)" in mod_h
    assert "bool modrinth_cancel(void)" in mod_h
    assert "MODRINTH_PHASE_COMMITTING" in mod
    cancel_fn = between(mod, "bool modrinth_cancel(void)", "void modrinth_stop")
    assert "std::lock_guard<std::mutex> lk(g_mu)" in cancel_fn
    assert "modrinth_phase_cancellable" in cancel_fn
    commit = mod[mod.index("modrinth_phase_cancellable"):]
    commit_gate = between(mod, "// Atomic cancel/commit gate", "for (int i = 0; i < plan_count; i++) {")
    assert "std::lock_guard<std::mutex> lk(g_mu)" in commit_gate
    assert "cancelled(job, gen)" in commit_gate
    assert "MODRINTH_PHASE_COMMITTING" in commit_gate

    # Fabric loader: staged downloads, hidden staging cleanup, non-cancelable
    # FAB_INSTALLING commit published under the cancel gate lock.
    assert "FAB_INSTALLING" in fab_h
    assert "fabric_phase_cancellable" in fab_h
    assert "stage_library_download" in fab and "g_stage_dir" in fab
    assert "cleanup_stage_files" in fab
    assert "FAB_INSTALLING" in fab
    assert "g_stage_dir" in fab
    commit_step = between(fab, "if (g_lib_index >= g_profile.n_libs) {",
                          "const FabricLibrary &lib = g_profile.libs[g_lib_index];")
    assert "std::lock_guard<std::mutex> lk(g_st_mu)" in commit_step
    assert "fabric_aborted(job, gen)" in commit_step
    assert "g_st.phase = FAB_INSTALLING" in commit_step
    cancel_fab = between(fab, "void fabric_cancel(void)", "void fabric_stop(void)")
    assert "fabric_phase_cancellable" in cancel_fab
    # No direct rename to the final destination inside the download helper.
    stage_fn = between(fab, "static int stage_library_download", "static bool write_text_atomic")
    assert "rename(" not in stage_fn
    assert "unlink(stage_file)" in stage_fn

    # Fabric API: .part is removed on cancel; final rename gated by
    # FAB_API_INSTALLING; stop clears stale event/phase.
    assert "FAB_API_INSTALLING" in api_h
    assert "fabric_api_phase_cancellable" in api_h
    cancelled = between(api, "cancelled:", "finished:")
    assert "unlink(part)" in cancelled
    assert "publish_final_event()" in cancelled
    assert "std::lock_guard<std::mutex> lk(g_st_mu)" in api
    assert "g_st.phase = FAB_API_INSTALLING" in api
    cancel_api = between(api, "void fabric_api_cancel(void)", "void fabric_api_stop(void)")
    assert "fabric_api_phase_cancellable" in cancel_api
    stop_api = between(api, "void fabric_api_stop(void)", "bool fabric_api_busy(void)")
    assert "g_api_event_pending = false" in stop_api
    assert "FAB_API_IDLE" in stop_api

    # UI/main never offer or route cancel during the final install phase.
    assert "modrinth_phase_cancellable" in main_cpp
    assert "modrinth_phase_cancellable" in ui
    assert "fabric_api_phase_cancellable" in main_cpp
    assert "fabric_api_phase_cancellable" in ui
    assert "Installing verified files..." in mod
    assert "Installing verified files - please wait" in main_cpp
    assert "Installing verified files - please wait" in ui
    footer = between(ui, "void draw_footer", "void draw_right_panel")
    assert "modrinth_phase_cancellable" in footer
    assert "fabric_api_phase_cancellable" in footer
    # Cancel during Fabric API final phase is a Back action, not cancel.
    circle = between(main_cpp, "if (in.circle && page != P_HOME)", "else if (in.cross)")
    assert "fabric_api_phase_cancellable(g_fabric_api_view.phase)" in circle
    assert "modrinth_phase_cancellable(g_modrinth_view.phase)" in circle
    assert "fabric_api_cancel();" in circle

    makefile = read("Makefile")
    assert "tests/fabric_cancel_test.cpp" in makefile
    assert "src/fabric.cpp src/fabric_api.cpp" in makefile
    assert "tests/modrinth_cancel_test.cpp" in makefile
    assert "tests/round15_cancel_source_test.py" in makefile
    print("round15_cancel_source_test OK")


if __name__ == "__main__":
    main()
