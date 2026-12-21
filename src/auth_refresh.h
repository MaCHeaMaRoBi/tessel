#pragma once

#include <cstdint>

// Pure (host-testable, no Orbis/HTTP) timing and state helpers for OAuth token
// refresh and device-code polling. All deadlines are monotonic milliseconds
// supplied by the caller; no wall-clock reads happen in these helpers.

enum AuthRefreshPhase {
    AUTH_REFRESH_IDLE = 0,       // no stored refresh token
    AUTH_REFRESH_WAIT = 1,       // token valid; refresh scheduled at deadline_ms
    AUTH_REFRESH_DUE = 2,        // refresh attempt should be performed now
    AUTH_REFRESH_IN_FLIGHT = 3,  // a worker is performing one refresh attempt
    AUTH_REFRESH_BACKOFF = 4,    // retryable failure; retry at deadline_ms
    AUTH_REFRESH_FAILED = 5,     // terminal failure (sign_in_required may be set)
};

enum AuthFailureClass {
    AUTH_FAIL_NONE = 0,
    AUTH_FAIL_RETRY = 1,         // network / HTTP 408 / 429 / 5xx
    AUTH_FAIL_PENDING = 2,       // authorization_pending (keep polling)
    AUTH_FAIL_SLOW_DOWN = 3,     // slow_down (increase poll interval)
    AUTH_FAIL_INVALID_GRANT = 4, // refresh token invalid; wipe/re-sign-in
    AUTH_FAIL_FATAL = 5,         // other non-retryable failure
};

struct AuthRefreshConfig {
    int max_attempts;            // attempts before terminal FAILED
    uint64_t base_backoff_ms;
    uint64_t max_backoff_ms;
    uint64_t slow_down_extra_ms;
};

struct AuthRefreshState {
    AuthRefreshPhase phase;
    uint64_t deadline_ms;
    int attempt;                 // consecutive retry/slow_down attempts
    uint64_t expires_in_s;       // last known token lifetime
    bool sign_in_required;       // terminal: saved credentials must be discarded
};

AuthRefreshConfig auth_refresh_default_config(void);

// Margin subtracted from expires_in before proactively refreshing. Capped at
// 300 s and at half the lifetime so short-lived tokens are still usable.
uint64_t auth_refresh_margin_ms(uint64_t expires_in_s);

// Refresh deadline from a monotonic issue time: issued_ms + expires_in - margin.
// expires_in_s == 0 means refresh immediately (issued_ms).
uint64_t auth_refresh_deadline_ms(uint64_t issued_ms, uint64_t expires_in_s);

// Cross-restart estimate: convert a persisted wall-clock expiry to a monotonic
// refresh deadline. Missing/past expiry or remaining <= margin => now_mono_ms.
uint64_t auth_refresh_deadline_wall(uint64_t now_mono_ms, uint64_t now_wall_s,
                                    uint64_t expires_at_wall_s, uint64_t expires_in_s);

// Exponential backoff for zero-based attempt index, capped at max_backoff_ms.
uint64_t auth_refresh_retry_delay_ms(int attempt, AuthRefreshConfig cfg);

// Device-code poll interval helpers (seconds), clamped to a 2 s minimum.
int auth_poll_interval_s(int interval_s);
int auth_slow_down_interval_s(int interval_s, int delta_s);

AuthFailureClass auth_classify_http(int http_status, const char *oauth_error);
bool auth_refresh_should_wipe(AuthFailureClass failure);

// Initialises from persisted credentials. has_refresh_token == false => IDLE.
// Otherwise schedules WAIT or becomes DUE immediately if expired/unknown.
void auth_refresh_init(AuthRefreshState *st, uint64_t now_mono_ms,
                       bool has_refresh_token, uint64_t now_wall_s,
                       uint64_t expires_at_wall_s, uint64_t expires_in_s);

// Non-blocking clock advance: WAIT/BACKOFF whose deadline passed => DUE.
void auth_refresh_tick(AuthRefreshState *st, uint64_t now_mono_ms);

// Claims a DUE state for one worker attempt; returns false unless DUE.
bool auth_refresh_begin(AuthRefreshState *st);

void auth_refresh_on_success(AuthRefreshState *st, uint64_t now_mono_ms,
                             uint64_t expires_in_s, AuthRefreshConfig cfg);

// interval_ms is the current polling interval for PENDING/SLOW_DOWN handling.
void auth_refresh_on_failure(AuthRefreshState *st, uint64_t now_mono_ms,
                             AuthFailureClass failure, uint64_t interval_ms,
                             AuthRefreshConfig cfg);
