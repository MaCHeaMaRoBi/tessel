#include "relaunch.h"

#include <cassert>
#include <cstdio>
#include <cstring>

static TesselPostGameAction act(int jvm_rc, int ra, int rrc, int ea, int erc) {
    return tessel_post_game_action(jvm_rc, ra, rrc, ea, erc);
}

int main() {
    const char *path = tessel_relaunch_path();
    assert(path != NULL);
    assert(path[0] == '/');
    assert(strcmp(path, "/app0/eboot.bin") == 0);

    // First step always requests relaunch, for normal or failed JVM return.
    assert(act(0, 0, -1, 0, -1) == TESSEL_POST_RELAUNCH);
    assert(act(-1, 0, -1, 0, -1) == TESSEL_POST_RELAUNCH);

    // Relaunch failures retry up to the cap, then fall back to clean exit.
    assert(act(0, 1, -1, 0, -1) == TESSEL_POST_RELAUNCH);
    assert(act(0, 2, -1, 0, -1) == TESSEL_POST_RELAUNCH);
    assert(act(0, 3, -1, 0, -1) == TESSEL_POST_CLEAN_EXIT);

    // A successful relaunch call that somehow returns falls to clean exit,
    // not an endless retry loop.
    assert(act(0, 1, 0, 0, -1) == TESSEL_POST_CLEAN_EXIT);
    assert(act(0, 2, 0, 0, -1) == TESSEL_POST_CLEAN_EXIT);

    // Clean "exit" failures retry up to the cap, then force _exit(0).
    assert(act(0, 3, -1, 1, -1) == TESSEL_POST_CLEAN_EXIT);
    assert(act(0, 3, -1, 4, -1) == TESSEL_POST_CLEAN_EXIT);
    assert(act(0, 3, -1, 5, -1) == TESSEL_POST_FORCE_EXIT);
    assert(act(-1, 3, -1, 5, -1) == TESSEL_POST_FORCE_EXIT);

    // A successful "exit" call that returns must still force termination
    // instead of sleeping forever (avoids the watchdog window).
    assert(act(0, 3, -1, 1, 0) == TESSEL_POST_FORCE_EXIT);
    assert(act(0, 3, -1, 4, 0) == TESSEL_POST_FORCE_EXIT);
    // A zero-relaunch followed by exit retries never loops back to relaunch.
    assert(act(0, 1, 0, 1, -1) == TESSEL_POST_CLEAN_EXIT);
    assert(act(0, 1, 0, 5, -1) == TESSEL_POST_FORCE_EXIT);

    std::printf("relaunch self-check OK\n");
    return 0;
}
