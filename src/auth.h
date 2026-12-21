#pragma once

#include <cstddef>
#include "mc_launch.h"

// Microsoft device-code sign-in -> Xbox Live -> XSTS -> Minecraft services.
// Only legitimate accounts that own Minecraft: Java Edition are accepted.
// Tokens are persisted to /data/tessel/account.json (mode 0600) and never logged.

enum AuthState {
    AUTH_IDLE,     // nothing in progress (profile_name may hold a saved sign-in)
    AUTH_WAITING,  // showing user_code, polling Microsoft for the token
    AUTH_DONE,     // signed in during this run
    AUTH_ERROR,    // last attempt failed; message says why
};

struct AuthStatus {
    AuthState state;
    char user_code[32];
    char verify_uri[192];
    char message[256];
    char profile_name[64];
    char profile_id[64];
    char offline_name[64];
};

// Loads settings.cfg (client_id) and any saved account.json profile.
void auth_init(void);
bool auth_has_client_id(void);

// Starts the device-code flow on a background worker. No-op while already
// waiting.
void auth_begin(void);
// Cancels a pending flow (Circle on the Accounts page). Non-blocking; stale
// worker results are discarded by generation.
void auth_cancel(void);
// Call once per rendered frame; polls workers, starts pending sign-in/refresh
// work and advances refresh deadlines without blocking the UI.
void auth_tick(void);
// Cancels and joins auth workers (before launch/teardown). Safe to call when
// idle; clears in-memory tokens.
void auth_shutdown(void);

// Token refresh worker hooks. auth_refresh_pending() is a cheap non-blocking
// poll; when it returns true, call auth_refresh_step() from a worker thread
// (it performs one blocking OAuth refresh + Minecraft sign-in chain attempt and
// updates account.json atomically). Never call auth_refresh_step() on the UI
// thread.
bool auth_refresh_pending(void);
bool auth_refresh_step(void);
// True while a scheduled token refresh is due or running; online Play should
// wait briefly rather than cancelling the worker and launching stale tokens.
bool auth_refresh_waiting(void);

// Copies a consistent status snapshot for the UI thread.
void auth_snapshot(AuthStatus *out);

// Legacy UI-thread accessor (copies into a static snapshot).
const AuthStatus *auth_status(void);

// Local offline profile support
bool auth_is_offline(void);              // Are we in offline mode?
void auth_begin_offline(void);           // Initialize offline mode with default profile
bool auth_load_offline_profile(McAccount *out);  // Load or create the offline profile
// Renames the local offline profile (1-16 letters/numbers/underscore), preserving
// its player UUID and worlds. Returns false and fills err on failure.
bool auth_offline_rename(const char *name, char *err, size_t err_sz);
