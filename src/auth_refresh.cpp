#include "auth_refresh.h"

#include <cstring>

AuthRefreshConfig auth_refresh_default_config(void) {
    AuthRefreshConfig cfg;
    cfg.max_attempts = 5;
    cfg.base_backoff_ms = 1000;
    cfg.max_backoff_ms = 60000;
    cfg.slow_down_extra_ms = 5000;
    return cfg;
}

static uint64_t sat_add_ms(uint64_t a, uint64_t b) {
    if (a > UINT64_MAX - b) return UINT64_MAX;
    return a + b;
}

uint64_t auth_refresh_margin_ms(uint64_t expires_in_s) {
    if (expires_in_s == 0) return 0;
    uint64_t m = expires_in_s / 10;
    if (m < 30) m = 30;
    if (m > 300) m = 300;
    uint64_t half = expires_in_s / 2;
    if (m > half) m = half;
    if (m > UINT64_MAX / 1000) m = UINT64_MAX / 1000;
    return m * 1000;
}

uint64_t auth_refresh_deadline_ms(uint64_t issued_ms, uint64_t expires_in_s) {
    if (expires_in_s == 0) return issued_ms;
    uint64_t lifetime_ms;
    if (expires_in_s > (UINT64_MAX / 1000)) lifetime_ms = UINT64_MAX;
    else lifetime_ms = expires_in_s * 1000;
    uint64_t margin = auth_refresh_margin_ms(expires_in_s);
    uint64_t usable = lifetime_ms > margin ? lifetime_ms - margin : 0;
    return sat_add_ms(issued_ms, usable);
}

uint64_t auth_refresh_deadline_wall(uint64_t now_mono_ms, uint64_t now_wall_s,
                                    uint64_t expires_at_wall_s, uint64_t expires_in_s) {
    if (expires_at_wall_s == 0 || expires_at_wall_s <= now_wall_s)
        return now_mono_ms;
    uint64_t remaining_s = expires_at_wall_s - now_wall_s;
    uint64_t remaining_ms = remaining_s > (UINT64_MAX / 1000)
        ? UINT64_MAX : remaining_s * 1000;
    uint64_t margin = auth_refresh_margin_ms(expires_in_s);
    if (remaining_ms <= margin) return now_mono_ms;
    return sat_add_ms(now_mono_ms, remaining_ms - margin);
}

uint64_t auth_refresh_retry_delay_ms(int attempt, AuthRefreshConfig cfg) {
    if (attempt < 0) attempt = 0;
    uint64_t delay = cfg.base_backoff_ms ? cfg.base_backoff_ms : 1000;
    for (int i = 0; i < attempt; i++) {
        if (delay >= cfg.max_backoff_ms || delay > UINT64_MAX / 2) break;
        delay *= 2;
    }
    if (cfg.max_backoff_ms && delay > cfg.max_backoff_ms) delay = cfg.max_backoff_ms;
    return delay;
}

int auth_poll_interval_s(int interval_s) {
    return interval_s < 2 ? 2 : interval_s;
}

int auth_slow_down_interval_s(int interval_s, int delta_s) {
    int base = auth_poll_interval_s(interval_s);
    int delta = delta_s > 0 ? delta_s : 5;
    if (base > 86400 - delta) return 86400;
    return base + delta;
}

AuthFailureClass auth_classify_http(int http_status, const char *oauth_error) {
    if (oauth_error) {
        if (std::strcmp(oauth_error, "authorization_pending") == 0)
            return AUTH_FAIL_PENDING;
        if (std::strcmp(oauth_error, "slow_down") == 0)
            return AUTH_FAIL_SLOW_DOWN;
        if (std::strcmp(oauth_error, "invalid_grant") == 0 ||
            std::strcmp(oauth_error, "interaction_required") == 0 ||
            std::strcmp(oauth_error, "consent_required") == 0 ||
            std::strcmp(oauth_error, "login_required") == 0)
            return AUTH_FAIL_INVALID_GRANT;
    }
    if (http_status >= 200 && http_status < 300) return AUTH_FAIL_NONE;
    if (http_status == 0 || http_status == 408 || http_status == 429 ||
        (http_status >= 500 && http_status <= 599))
        return AUTH_FAIL_RETRY;
    return AUTH_FAIL_FATAL;
}

bool auth_refresh_should_wipe(AuthFailureClass failure) {
    return failure == AUTH_FAIL_INVALID_GRANT;
}

static void set_scheduled(AuthRefreshState *st, AuthRefreshPhase phase,
                          uint64_t now_ms, uint64_t deadline_ms) {
    st->phase = phase;
    st->deadline_ms = deadline_ms;
    if (phase == AUTH_REFRESH_WAIT || phase == AUTH_REFRESH_BACKOFF) {
        if (deadline_ms <= now_ms) st->phase = AUTH_REFRESH_DUE;
    }
}

void auth_refresh_init(AuthRefreshState *st, uint64_t now_mono_ms,
                       bool has_refresh_token, uint64_t now_wall_s,
                       uint64_t expires_at_wall_s, uint64_t expires_in_s) {
    if (!st) return;
    std::memset(st, 0, sizeof(*st));
    st->phase = AUTH_REFRESH_IDLE;
    st->expires_in_s = expires_in_s;
    if (!has_refresh_token) return;
    uint64_t deadline = auth_refresh_deadline_wall(now_mono_ms, now_wall_s,
                                                   expires_at_wall_s, expires_in_s);
    if (deadline <= now_mono_ms) {
        st->phase = AUTH_REFRESH_DUE;
        st->deadline_ms = now_mono_ms;
    } else {
        st->phase = AUTH_REFRESH_WAIT;
        st->deadline_ms = deadline;
    }
}

void auth_refresh_tick(AuthRefreshState *st, uint64_t now_mono_ms) {
    if (!st) return;
    if ((st->phase == AUTH_REFRESH_WAIT || st->phase == AUTH_REFRESH_BACKOFF) &&
        now_mono_ms >= st->deadline_ms) {
        st->phase = AUTH_REFRESH_DUE;
        st->deadline_ms = now_mono_ms;
    }
}

bool auth_refresh_begin(AuthRefreshState *st) {
    if (!st || st->phase != AUTH_REFRESH_DUE) return false;
    st->phase = AUTH_REFRESH_IN_FLIGHT;
    return true;
}

void auth_refresh_on_success(AuthRefreshState *st, uint64_t now_mono_ms,
                             uint64_t expires_in_s, AuthRefreshConfig cfg) {
    (void)cfg;
    if (!st) return;
    st->attempt = 0;
    st->sign_in_required = false;
    st->expires_in_s = expires_in_s;
    uint64_t deadline = auth_refresh_deadline_ms(now_mono_ms, expires_in_s);
    set_scheduled(st, AUTH_REFRESH_WAIT, now_mono_ms, deadline);
}

void auth_refresh_on_failure(AuthRefreshState *st, uint64_t now_mono_ms,
                             AuthFailureClass failure, uint64_t interval_ms,
                             AuthRefreshConfig cfg) {
    if (!st) return;
    st->sign_in_required = false;
    switch (failure) {
        case AUTH_FAIL_NONE:
            return;
        case AUTH_FAIL_INVALID_GRANT:
            st->phase = AUTH_REFRESH_FAILED;
            st->attempt = 0;
            st->sign_in_required = true;
            st->deadline_ms = now_mono_ms;
            return;
        case AUTH_FAIL_FATAL:
            st->phase = AUTH_REFRESH_FAILED;
            st->deadline_ms = now_mono_ms;
            return;
        case AUTH_FAIL_PENDING:
            if (interval_ms < 2000) interval_ms = 2000;
            set_scheduled(st, AUTH_REFRESH_WAIT, now_mono_ms,
                          sat_add_ms(now_mono_ms, interval_ms));
            return;
        case AUTH_FAIL_SLOW_DOWN: {
            st->attempt++;
            if (cfg.max_attempts > 0 && st->attempt >= cfg.max_attempts) {
                st->phase = AUTH_REFRESH_FAILED;
                st->deadline_ms = now_mono_ms;
                return;
            }
            if (interval_ms < 2000) interval_ms = 2000;
            uint64_t delay = sat_add_ms(interval_ms, cfg.slow_down_extra_ms);
            set_scheduled(st, AUTH_REFRESH_BACKOFF, now_mono_ms,
                          sat_add_ms(now_mono_ms, delay));
            return;
        }
        case AUTH_FAIL_RETRY:
        default: {
            st->attempt++;
            if (cfg.max_attempts > 0 && st->attempt >= cfg.max_attempts) {
                st->phase = AUTH_REFRESH_FAILED;
                st->deadline_ms = now_mono_ms;
                return;
            }
            uint64_t delay = auth_refresh_retry_delay_ms(st->attempt - 1, cfg);
            set_scheduled(st, AUTH_REFRESH_BACKOFF, now_mono_ms,
                          sat_add_ms(now_mono_ms, delay));
            return;
        }
    }
}
