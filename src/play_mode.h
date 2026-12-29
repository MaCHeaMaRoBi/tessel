#pragma once

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "auth.h"

// Pure Home-screen Play mode decision shared by the launcher and host tests.
// A saved Microsoft profile selects online play; without one Play uses the
// local offline profile. Sign-in/token-refresh failures never switch modes
// silently: the UI must show a confirmation before playing offline.
enum PlayLaunchDecision {
    PLAY_DECISION_OFFLINE = 0,
    PLAY_DECISION_ONLINE,
    PLAY_DECISION_WAIT_REFRESH,
    PLAY_DECISION_ASK_OFFLINE,
};

static inline bool play_has_saved_account(const AuthStatus *a) {
    return a && a->profile_name[0] != '\0';
}

static inline bool play_auth_failed(const AuthStatus *a) {
    if (!a) return false;
    if (a->state == AUTH_ERROR) return true;
    // auth.cpp publishes this message while refresh failures are retrying;
    // treat it as a failure so Play asks instead of launching with stale data.
    return a->message[0] &&
           strstr(a->message, "Could not refresh sign-in") != NULL;
}

static inline int play_launch_decision(const AuthStatus *a,
                                       bool refresh_waiting,
                                       bool had_saved_account_at_start) {
    bool saved = play_has_saved_account(a);
    if (!saved && !had_saved_account_at_start) return PLAY_DECISION_OFFLINE;
    if (play_auth_failed(a)) return PLAY_DECISION_ASK_OFFLINE;
    if (!saved) return PLAY_DECISION_ASK_OFFLINE;
    if (refresh_waiting) return PLAY_DECISION_WAIT_REFRESH;
    return PLAY_DECISION_ONLINE;
}

static inline void play_mode_text(const AuthStatus *a, char *out,
                                  size_t out_sz) {
    if (!out || out_sz == 0) return;
    if (play_has_saved_account(a)) {
        snprintf(out, out_sz, "Online as %s", a->profile_name);
    } else {
        const char *name = (a && a->offline_name[0]) ? a->offline_name
                                                     : "OfflinePlayer";
        snprintf(out, out_sz, "Offline as %s", name);
    }
}
