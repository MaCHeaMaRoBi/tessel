#include "relaunch.h"

#ifndef TESSEL_HOST_TEST
#include "log.h"

#include <orbis/SystemService.h>
#include <orbis/libkernel.h>
#include <unistd.h>
#endif

const char *tessel_relaunch_path(void) {
    return "/app0/eboot.bin";
}

TesselPostGameAction tessel_post_game_action(int jvm_rc,
                                             int relaunch_attempts, int relaunch_rc,
                                             int exit_attempts, int exit_rc) {
    // A fresh process is required whether Minecraft exited normally or the JVM
    // failed: Scene2D/FT are already gone and the JVM cannot be reused.
    (void)jvm_rc;

    if (relaunch_attempts <= 0) return TESSEL_POST_RELAUNCH;
    // A zero rc means the loader accepted the request; give it its bounded wait
    // and then fall through to clean exit if this process was not replaced.
    if (relaunch_rc != 0 && relaunch_attempts < TESSEL_RELAUNCH_MAX_ATTEMPTS)
        return TESSEL_POST_RELAUNCH;

    if (exit_attempts <= 0) return TESSEL_POST_CLEAN_EXIT;
    if (exit_rc != 0 && exit_attempts < TESSEL_EXIT_MAX_ATTEMPTS)
        return TESSEL_POST_CLEAN_EXIT;
    return TESSEL_POST_FORCE_EXIT;
}

#ifndef TESSEL_HOST_TEST
static void bounded_replace_wait(void) {
    // Give sceSystemServiceLoadExec a short window to replace/terminate the
    // image without letting the JVM watchdog reach its ~15 s timeout.
    for (int i = 0; i < 10; i++) sceKernelUsleep(10000);
}

void tessel_return_to_launcher_or_exit(int jvm_rc) {
    int relaunch_attempts = 0;
    int relaunch_rc = -1;
    int exit_attempts = 0;
    int exit_rc = -1;

    for (;;) {
        TesselPostGameAction action = tessel_post_game_action(
            jvm_rc, relaunch_attempts, relaunch_rc, exit_attempts, exit_rc);

        if (action == TESSEL_POST_RELAUNCH) {
            if (relaunch_attempts > 0) sceKernelUsleep(60000);
            relaunch_attempts++;
            logf("app: relaunching launcher via %s (attempt %d/%d)",
                 tessel_relaunch_path(), relaunch_attempts, TESSEL_RELAUNCH_MAX_ATTEMPTS);
            relaunch_rc = sceSystemServiceLoadExec(tessel_relaunch_path(), NULL);
            logf("app: SceSystemServiceLoadExec relaunch rc=%d", (int)relaunch_rc);
            if (relaunch_rc == 0) bounded_replace_wait();
        } else if (action == TESSEL_POST_CLEAN_EXIT) {
            if (exit_attempts > 0) sceKernelUsleep(60000);
            exit_attempts++;
            logf("app: requesting clean system exit (attempt %d/%d)",
                 exit_attempts, TESSEL_EXIT_MAX_ATTEMPTS);
            exit_rc = sceSystemServiceLoadExec("exit", NULL);
            logf("app: SceSystemServiceLoadExec exit rc=%d", (int)exit_rc);
            if (exit_rc == 0) bounded_replace_wait();
        } else {
            logf("app: relaunch and clean exit unavailable; terminating via _exit(0)");
            _exit(0);
        }
    }
}
#endif
