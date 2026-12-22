#pragma once

#include <stddef.h>
#include <stdint.h>
#include <mutex>

#include "async_job.h"
#include "http_policy.h"

// Optional GitHub release update checker.
//
// Reads only the official GitHub "latest release" API for the configured
// repository over HTTPS (TLS verification stays enabled, no tokens/account
// data are sent, nothing is downloaded or installed). Pure parsing/version/
// settings helpers are host-testable; UpdateChecker runs the network call on
// an AsyncJob worker and is polled/stopped by the UI owner without blocking.
//
// Quiet-check preference: /data/tessel/update_check.cfg (default enabled),
// written atomically through fs_util.h helpers. The file contains only the
// non-secret quiet_check=0/1 setting and is intentionally excluded from the
// settings backup allowlist.

#define UPDATE_CHECK_REPO_OWNER TESSEL_UPDATE_REPO_OWNER
#define UPDATE_CHECK_REPO_NAME TESSEL_UPDATE_REPO_NAME
#define UPDATE_CHECK_API_URL TESSEL_UPDATE_API_URL
#define UPDATE_CHECK_CFG_PATH "/data/tessel/update_check.cfg"

#define UPDATE_CHECK_VERSION_MAX 32
#define UPDATE_CHECK_TAG_MAX 40
#define UPDATE_CHECK_URL_MAX 320
#define UPDATE_CHECK_CFG_MAX_BYTES 256
#define UPDATE_CHECK_MAX_RESPONSE_BYTES (64u * 1024u)

struct UpdateReleaseInfo {
    char tag[UPDATE_CHECK_TAG_MAX];                 // raw tag_name
    char version[UPDATE_CHECK_VERSION_MAX];         // normalized numeric version
    char release_url[UPDATE_CHECK_URL_MAX];         // validated release html_url
};

enum UpdateCheckDecision {
    UPDATE_CHECK_DECISION_NONE = 0,        // no valid release/current version
    UPDATE_CHECK_DECISION_UP_TO_DATE = 1,  // latest <= current
    UPDATE_CHECK_DECISION_AVAILABLE = 2    // latest > current
};

struct UpdateCheckResult {
    UpdateCheckDecision decision;
    bool update_available;
    char current_version[UPDATE_CHECK_VERSION_MAX];
    char latest_tag[UPDATE_CHECK_TAG_MAX];
    char latest_version[UPDATE_CHECK_VERSION_MAX];
    char release_url[UPDATE_CHECK_URL_MAX];
};

// Numeric semantic version validation: `major.minor` or `major.minor.patch`
// with 1-6 decimal digits per component (e.g. "1.12", "1.12.0").
bool update_version_valid(const char *version);

// Validates a release tag and copies the normalized numeric version to `out`.
// Accepts an optional single leading 'v'/'V' (e.g. "v1.12" -> "1.12", and
// plain "1.12" -> "1.12"). Rejects suffixes such as "-beta" or extra dots.
bool update_tag_normalize(const char *tag, char *out, size_t out_sz);

// Compares numeric versions; returns -1, 0 or 1. Invalid versions compare as
// less than valid ones (two invalid versions compare equal).
int update_version_compare(const char *a, const char *b);

// Parses a bounded GitHub release JSON body with cJSON. Requires an object
// with string tag_name (valid release tag format) and string html_url that is
// a release page URL for the exact configured owner/repo. Rejects malformed
// JSON, trailing non-whitespace bytes, embedded NULs and oversized bodies.
bool update_parse_release_json(const char *json, size_t json_len,
                               const char *owner, const char *repo,
                               UpdateReleaseInfo *out);

// Pure decision helper for a parsed release and installed launcher version.
UpdateCheckDecision update_decide(const char *current_version,
                                  const UpdateReleaseInfo *release);

// Quiet startup check preference (default enabled).
struct UpdateCheckSettings {
    bool quiet_check;
};

// Sets the default settings (quiet_check = true).
void update_check_settings_defaults(UpdateCheckSettings *out);

// Loads `quiet_check=0`/`quiet_check=1` from `path`. `out` is always reset to
// defaults first; missing/corrupt/oversized/symlinked/non-regular files leave
// the default enabled value and return false. Unknown keys are ignored and the
// last valid setting line wins.
bool update_check_settings_load(const char *path, UpdateCheckSettings *out);

// Atomically writes quiet_check=0/1 (unique temp via tessel_open_atomic_temp,
// 0644, fsync, rename). Returns false on validation/write/rename failure.
bool update_check_settings_save(const char *path,
                                const UpdateCheckSettings *in);

// Loads current settings (default enabled if missing/corrupt), toggles
// quiet_check, saves atomically, stores the new value in `out` and returns the
// save result.
bool update_check_settings_cycle(const char *path, UpdateCheckSettings *out);

enum UpdateCheckPhase {
    UPDATE_CHECK_IDLE = 0,
    UPDATE_CHECK_RUNNING = 1,
    UPDATE_CHECK_AVAILABLE = 2,  // latest > current
    UPDATE_CHECK_UP_TO_DATE = 3,  // latest <= current
    UPDATE_CHECK_FAILED = 4,      // offline/non-200/invalid response (silent)
    UPDATE_CHECK_CANCELLED = 5
};

// Reusable background checker. One worker at a time; UI calls start() then
// tick() each frame and stop() before launch/teardown. Workers never touch UI
// state; results are published under a mutex and stale/cancelled results are
// discarded.
class UpdateChecker {
public:
    UpdateChecker();
    ~UpdateChecker();

    UpdateChecker(const UpdateChecker &) = delete;
    UpdateChecker &operator=(const UpdateChecker &) = delete;

    // Starts a background check for `current_version` (usually TESSEL_VERSION).
    // Returns false when a worker is still active, the version/URL is invalid,
    // or the worker thread cannot be created. Never blocks on an active check.
    bool start(const char *current_version);

    // Non-blocking poll (UI thread). Joins a finished worker. Returns 1 while
    // busy, 2 once on transition to a terminal phase, 0 idle/already reported.
    int tick();

    bool busy() const;
    UpdateCheckPhase phase() const;

    // Copies the latest published result (current version is populated from
    // start(); latest_version/release_url are empty until a successful check).
    void snapshot(UpdateCheckResult *out) const;

    // Requests cooperative cancellation; an in-flight HTTP request still runs
    // until it returns, and its result is discarded (phase becomes CANCELLED).
    void cancel();

    // Cancels and joins the worker, returning the checker to IDLE. Call from
    // the owner thread before launch/teardown, never from the worker.
    void stop();

private:
    void worker_run(AsyncJob &job, uint64_t gen, const char *current_version);

    AsyncJob job_;
    mutable std::mutex mu_;
    UpdateCheckPhase phase_;
    UpdateCheckResult result_;
    bool event_pending_;
};
