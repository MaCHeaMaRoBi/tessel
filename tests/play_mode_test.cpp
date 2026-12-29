#include "play_mode.h"

#include <cassert>
#include <cstring>

static AuthStatus base_status(void) {
    AuthStatus a;
    memset(&a, 0, sizeof(a));
    a.state = AUTH_IDLE;
    snprintf(a.offline_name, sizeof(a.offline_name), "LocalPlayer");
    return a;
}

int main() {
    AuthStatus a = base_status();
    // No saved Microsoft account: Play goes straight to the local profile.
    assert(play_launch_decision(&a, false, false) == PLAY_DECISION_OFFLINE);
    assert(play_launch_decision(&a, true, false) == PLAY_DECISION_OFFLINE);
    a.state = AUTH_ERROR;
    snprintf(a.message, sizeof(a.message), "Could not reach Microsoft sign-in.");
    assert(play_launch_decision(&a, false, false) == PLAY_DECISION_OFFLINE);
    char line[96];
    play_mode_text(&a, line, sizeof(line));
    assert(strcmp(line, "Offline as LocalPlayer") == 0);
    play_mode_text(NULL, line, sizeof(line));
    assert(strcmp(line, "Offline as OfflinePlayer") == 0);

    // Saved account: online normally, wait while refreshing, ask on failure.
    a = base_status();
    snprintf(a.profile_name, sizeof(a.profile_name), "Steve");
    assert(play_launch_decision(&a, false, true) == PLAY_DECISION_ONLINE);
    assert(play_launch_decision(&a, true, true) == PLAY_DECISION_WAIT_REFRESH);
    play_mode_text(&a, line, sizeof(line));
    assert(strcmp(line, "Online as Steve") == 0);

    a.state = AUTH_ERROR;
    snprintf(a.message, sizeof(a.message),
             "Could not refresh sign-in. Check network and try again.");
    assert(play_launch_decision(&a, false, true) == PLAY_DECISION_ASK_OFFLINE);
    // Retrying refresh failures are still failures for Play's decision.
    a.state = AUTH_IDLE;
    snprintf(a.message, sizeof(a.message),
             "Could not refresh sign-in; retrying...");
    assert(play_launch_decision(&a, false, true) == PLAY_DECISION_ASK_OFFLINE);

    // If a saved account was cleared by a failure, do not silently switch to
    // offline: ask before using the local profile.
    a = base_status();
    a.state = AUTH_ERROR;
    snprintf(a.message, sizeof(a.message), "Sign-in expired. Sign in again.");
    assert(play_launch_decision(&a, false, true) == PLAY_DECISION_ASK_OFFLINE);
    a.state = AUTH_IDLE;
    a.message[0] = '\0';
    assert(play_launch_decision(&a, false, true) == PLAY_DECISION_ASK_OFFLINE);

    printf("play_mode_test OK\n");
    return 0;
}
