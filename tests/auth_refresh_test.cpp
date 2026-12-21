#include <cassert>
#include <cstdio>
#include <cstring>
#include "auth_refresh.h"

static AuthRefreshState due_state(uint64_t now) {
    AuthRefreshState st;
    std::memset(&st, 0, sizeof(st));
    st.phase = AUTH_REFRESH_DUE;
    st.deadline_ms = now;
    return st;
}

int main(void) {
    // Refresh margin from expires_in (10%, clamped to 30..300 s and half-life).
    assert(auth_refresh_margin_ms(0) == 0);
    assert(auth_refresh_margin_ms(5) == 2000);
    assert(auth_refresh_margin_ms(60) == 30000);
    assert(auth_refresh_margin_ms(900) == 90000);
    assert(auth_refresh_margin_ms(3600) == 300000);
    assert(auth_refresh_margin_ms(100000) == 300000);

    // Monotonic refresh deadline = issued + expires_in - margin.
    assert(auth_refresh_deadline_ms(1000, 0) == 1000);
    assert(auth_refresh_deadline_ms(1000, 3600) == 1000 + 3600000 - 300000);
    assert(auth_refresh_deadline_ms(1000, 900) == 1000 + 900000 - 90000);
    assert(auth_refresh_deadline_ms(1000, 5) == 1000 + 5000 - 2000);

    // Wall-clock expiry estimate converts to a monotonic deadline.
    assert(auth_refresh_deadline_wall(5000, 1000, 1900, 900) ==
           5000 + 900000 - 90000);
    assert(auth_refresh_deadline_wall(5000, 1000, 0, 900) == 5000);
    assert(auth_refresh_deadline_wall(5000, 1000, 900, 900) == 5000);
    assert(auth_refresh_deadline_wall(5000, 1000, 1050, 900) == 5000);
    // Exactly the margin remaining counts as due; one second more waits.
    assert(auth_refresh_deadline_wall(5000, 1000, 1090, 900) == 5000);
    assert(auth_refresh_deadline_wall(5000, 1000, 1091, 900) == 6000);

    // Monotonic arithmetic saturates instead of wrapping around zero.
    assert(auth_refresh_margin_ms(UINT64_MAX) == 300000);
    assert(auth_refresh_deadline_ms(UINT64_MAX - 10, 3600) == UINT64_MAX);
    assert(auth_refresh_deadline_wall(UINT64_MAX - 5, 1000, 1010, 5) ==
           UINT64_MAX);

    AuthRefreshConfig cfg = auth_refresh_default_config();
    // Exponential backoff capped at 60 s.
    assert(auth_refresh_retry_delay_ms(-1, cfg) == 1000);
    assert(auth_refresh_retry_delay_ms(0, cfg) == 1000);
    assert(auth_refresh_retry_delay_ms(1, cfg) == 2000);
    assert(auth_refresh_retry_delay_ms(2, cfg) == 4000);
    assert(auth_refresh_retry_delay_ms(3, cfg) == 8000);
    assert(auth_refresh_retry_delay_ms(4, cfg) == 16000);
    assert(auth_refresh_retry_delay_ms(6, cfg) == 60000);
    assert(auth_refresh_retry_delay_ms(20, cfg) == 60000);

    // Poll interval / slow_down helpers.
    assert(auth_poll_interval_s(0) == 2);
    assert(auth_poll_interval_s(1) == 2);
    assert(auth_poll_interval_s(5) == 5);
    assert(auth_slow_down_interval_s(5, 5) == 10);
    assert(auth_slow_down_interval_s(5, 0) == 10);
    assert(auth_slow_down_interval_s(0, -1) == 7);
    assert(auth_slow_down_interval_s(86400, 5) == 86400);

    // HTTP/OAuth failure classification.
    assert(auth_classify_http(200, NULL) == AUTH_FAIL_NONE);
    assert(auth_classify_http(0, NULL) == AUTH_FAIL_RETRY);
    assert(auth_classify_http(408, NULL) == AUTH_FAIL_RETRY);
    assert(auth_classify_http(429, NULL) == AUTH_FAIL_RETRY);
    assert(auth_classify_http(500, NULL) == AUTH_FAIL_RETRY);
    assert(auth_classify_http(503, NULL) == AUTH_FAIL_RETRY);
    assert(auth_classify_http(400, "authorization_pending") == AUTH_FAIL_PENDING);
    assert(auth_classify_http(400, "slow_down") == AUTH_FAIL_SLOW_DOWN);
    assert(auth_classify_http(400, "invalid_grant") == AUTH_FAIL_INVALID_GRANT);
    assert(auth_classify_http(400, "interaction_required") == AUTH_FAIL_INVALID_GRANT);
    assert(auth_classify_http(400, "consent_required") == AUTH_FAIL_INVALID_GRANT);
    assert(auth_classify_http(400, "login_required") == AUTH_FAIL_INVALID_GRANT);
    assert(auth_classify_http(400, "invalid_client") == AUTH_FAIL_FATAL);
    assert(auth_classify_http(400, NULL) == AUTH_FAIL_FATAL);
    assert(auth_classify_http(401, NULL) == AUTH_FAIL_FATAL);
    // Explicit OAuth error code wins over HTTP status.
    assert(auth_classify_http(429, "slow_down") == AUTH_FAIL_SLOW_DOWN);

    // Only invalid_grant (and re-auth equivalents) should wipe saved credentials.
    assert(auth_refresh_should_wipe(AUTH_FAIL_INVALID_GRANT));
    assert(!auth_refresh_should_wipe(AUTH_FAIL_NONE));
    assert(!auth_refresh_should_wipe(AUTH_FAIL_RETRY));
    assert(!auth_refresh_should_wipe(AUTH_FAIL_PENDING));
    assert(!auth_refresh_should_wipe(AUTH_FAIL_SLOW_DOWN));
    assert(!auth_refresh_should_wipe(AUTH_FAIL_FATAL));

    // Init: no refresh token => idle, never schedules work.
    AuthRefreshState st;
    auth_refresh_init(&st, 10000, false, 1000, 4600, 3600);
    assert(st.phase == AUTH_REFRESH_IDLE);
    auth_refresh_tick(&st, 99999999);
    assert(st.phase == AUTH_REFRESH_IDLE);
    assert(!auth_refresh_begin(&st));

    // Init: saved token with future wall expiry => WAIT at monotonic deadline.
    auth_refresh_init(&st, 10000, true, 1000, 3100, 3600);
    // remaining wall = 2100 s, margin = 300 s => +1800 s.
    assert(st.phase == AUTH_REFRESH_WAIT);
    assert(st.deadline_ms == 10000 + 1800000);
    assert(!st.sign_in_required);
    auth_refresh_tick(&st, st.deadline_ms - 1);
    assert(st.phase == AUTH_REFRESH_WAIT);
    auth_refresh_tick(&st, st.deadline_ms);
    assert(st.phase == AUTH_REFRESH_DUE);

    // Init: expired or missing expiry metadata => immediate refresh.
    auth_refresh_init(&st, 10000, true, 1000, 1000, 3600);
    assert(st.phase == AUTH_REFRESH_DUE);
    auth_refresh_init(&st, 10000, true, 1000, 0, 3600);
    assert(st.phase == AUTH_REFRESH_DUE);
    // Legacy account.json with a refresh token but no expiry also refreshes now.
    auth_refresh_init(&st, 10000, true, 1000, 0, 0);
    assert(st.phase == AUTH_REFRESH_DUE);

    // DUE -> IN_FLIGHT claim; duplicate worker call is rejected.
    st = due_state(20000);
    assert(auth_refresh_begin(&st));
    assert(st.phase == AUTH_REFRESH_IN_FLIGHT);
    assert(!auth_refresh_begin(&st));
    auth_refresh_tick(&st, 99999999);
    assert(st.phase == AUTH_REFRESH_IN_FLIGHT);

    // Success resets attempts and schedules from now using expires_in.
    auth_refresh_on_success(&st, 20000, 3600, cfg);
    assert(st.phase == AUTH_REFRESH_WAIT);
    assert(st.deadline_ms == 20000 + 3600000 - 300000);
    assert(st.attempt == 0 && !st.sign_in_required);
    auth_refresh_on_success(&st, 20000, 0, cfg);
    assert(st.phase == AUTH_REFRESH_DUE);

    // Retryable failures: backoff doubles, then terminal FAILED at max_attempts.
    st = due_state(1000);
    assert(auth_refresh_begin(&st));
    auth_refresh_on_failure(&st, 1000, AUTH_FAIL_RETRY, 5000, cfg);
    assert(st.phase == AUTH_REFRESH_BACKOFF && st.attempt == 1);
    assert(st.deadline_ms == 2000);
    auth_refresh_tick(&st, 1999);
    assert(st.phase == AUTH_REFRESH_BACKOFF);
    auth_refresh_tick(&st, 2000);
    assert(st.phase == AUTH_REFRESH_DUE);
    assert(auth_refresh_begin(&st));
    auth_refresh_on_failure(&st, 2000, AUTH_FAIL_RETRY, 5000, cfg);
    assert(st.phase == AUTH_REFRESH_BACKOFF && st.attempt == 2);
    assert(st.deadline_ms == 4000);
    assert(auth_refresh_begin(&st) == false);
    auth_refresh_tick(&st, 4000);
    assert(auth_refresh_begin(&st));
    auth_refresh_on_failure(&st, 4000, AUTH_FAIL_RETRY, 5000, cfg);
    assert(st.attempt == 3 && st.deadline_ms == 8000);
    auth_refresh_tick(&st, 8000);
    assert(auth_refresh_begin(&st));
    auth_refresh_on_failure(&st, 8000, AUTH_FAIL_RETRY, 5000, cfg);
    assert(st.attempt == 4 && st.deadline_ms == 16000);
    auth_refresh_tick(&st, 16000);
    assert(auth_refresh_begin(&st));
    auth_refresh_on_failure(&st, 16000, AUTH_FAIL_RETRY, 5000, cfg);
    assert(st.phase == AUTH_REFRESH_FAILED);
    assert(!st.sign_in_required);
    assert(!auth_refresh_begin(&st));

    // authorization_pending keeps polling at the interval without counting a
    // failure or becoming terminal.
    st = due_state(1000);
    assert(auth_refresh_begin(&st));
    auth_refresh_on_failure(&st, 1000, AUTH_FAIL_PENDING, 5000, cfg);
    assert(st.phase == AUTH_REFRESH_WAIT);
    assert(st.deadline_ms == 6000);
    assert(st.attempt == 0 && !st.sign_in_required);
    auth_refresh_on_failure(&st, 1000, AUTH_FAIL_PENDING, 500, cfg);
    assert(st.phase == AUTH_REFRESH_WAIT && st.deadline_ms == 3000);

    // slow_down adds extra delay to the current interval and counts toward the
    // retry cap.
    st = due_state(1000);
    assert(auth_refresh_begin(&st));
    auth_refresh_on_failure(&st, 1000, AUTH_FAIL_SLOW_DOWN, 5000, cfg);
    assert(st.phase == AUTH_REFRESH_BACKOFF && st.attempt == 1);
    assert(st.deadline_ms == 1000 + 5000 + 5000);
    assert(1000 + 5000 + 5000 == 11000);
    // A slow_down with a too-small interval is raised to the 2 s minimum
    // before the extra delay is added, and repeated slow_down reaches FAILED.
    st = due_state(1000);
    assert(auth_refresh_begin(&st));
    auth_refresh_on_failure(&st, 1000, AUTH_FAIL_SLOW_DOWN, 500, cfg);
    assert(st.deadline_ms == 1000 + 2000 + 5000);
    for (int i = st.attempt; i < cfg.max_attempts - 1; i++) {
        uint64_t at = st.deadline_ms;
        auth_refresh_tick(&st, at);
        assert(auth_refresh_begin(&st));
        auth_refresh_on_failure(&st, at, AUTH_FAIL_SLOW_DOWN, 5000, cfg);
    }
    assert(st.phase == AUTH_REFRESH_BACKOFF && st.attempt == cfg.max_attempts - 1);
    uint64_t last = st.deadline_ms;
    auth_refresh_tick(&st, last);
    assert(auth_refresh_begin(&st));
    auth_refresh_on_failure(&st, last, AUTH_FAIL_SLOW_DOWN, 5000, cfg);
    assert(st.phase == AUTH_REFRESH_FAILED && !st.sign_in_required);

    // invalid_grant is the wipe/sign-in-required transition.
    st = due_state(3000);
    assert(auth_refresh_begin(&st));
    auth_refresh_on_failure(&st, 3000, AUTH_FAIL_INVALID_GRANT, 5000, cfg);
    assert(st.phase == AUTH_REFRESH_FAILED);
    assert(st.sign_in_required);
    assert(st.attempt == 0);
    assert(auth_refresh_should_wipe(AUTH_FAIL_INVALID_GRANT));

    // Fatal non-auth failure is terminal but preserves saved credentials.
    st = due_state(3000);
    assert(auth_refresh_begin(&st));
    auth_refresh_on_failure(&st, 3000, AUTH_FAIL_FATAL, 5000, cfg);
    assert(st.phase == AUTH_REFRESH_FAILED);
    assert(!st.sign_in_required);

    printf("auth_refresh self-check OK\n");
    return 0;
}
