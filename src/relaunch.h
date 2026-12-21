// Fresh-process relaunch after Minecraft returns.
//
// The Orbis JVM is one-shot: after Minecraft's Main.main() returns, the JVM's
// non-daemon threads (including Minecraft's ClientShutdownWatchdog) remain in
// the process and can produce a post-main crash report after ~15 s. Scene2D
// and the FreeType face have already been torn down for the game, so instead
// of rebuilding the UI in-process we ask the system to load this eboot again.
// If relaunch cannot take over, fall back to the existing clean "exit" path and
// finally a forced _exit(0) rather than sleeping indefinitely.
#pragma once

enum TesselPostGameAction {
    TESSEL_POST_RELAUNCH,     // call sceSystemServiceLoadExec(eboot, NULL)
    TESSEL_POST_CLEAN_EXIT,   // call sceSystemServiceLoadExec("exit", NULL)
    TESSEL_POST_FORCE_EXIT,   // terminate immediately with _exit(0)
};

static const int TESSEL_RELAUNCH_MAX_ATTEMPTS = 3;
static const int TESSEL_EXIT_MAX_ATTEMPTS = 5;

// Path passed to sceSystemServiceLoadExec to restart installed Tessel.
const char *tessel_relaunch_path(void);

// Pure decision table shared with the host self-check.
// relaunch_attempts/exit_attempts count calls already made; the matching _rc
// is the result of the most recent call (-1 before the first call).
TesselPostGameAction tessel_post_game_action(int jvm_rc,
                                             int relaunch_attempts, int relaunch_rc,
                                             int exit_attempts, int exit_rc);

#ifndef TESSEL_HOST_TEST
// PS4-only: relaunch the launcher, falling back to clean exit then _exit(0).
// Returns only if the process was somehow not replaced/terminated.
void tessel_return_to_launcher_or_exit(int jvm_rc);
#endif
