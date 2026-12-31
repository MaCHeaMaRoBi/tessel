#pragma once

#include <stddef.h>
#include <stdint.h>
#include <mutex>

#include "async_job.h"
#include "http_policy.h"

// Background reachability probe for the opt-in per-profile "Online skins
// (needs internet)" setting. Only exact checked Minecraft versions have a
// known probe endpoint; the request is a small unauthenticated HTTPS GET to an
// official Mojang Services URL (no account token, no cookies, no redirects).
//
// The worker never touches UI state; the UI thread polls and toggles/launches
// only after reachable. If the probe fails or cannot run, the caller keeps
// --offlineDeveloperMode and tells the user.

#define ONLINE_SKINS_PROBE_TIMEOUT_MS 5000
#define ONLINE_SKINS_PROBE_MAX_BYTES (128u * 1024u)

enum OnlineSkinsCheckPhase {
    ONLINE_SKINS_CHECK_IDLE = 0,
    ONLINE_SKINS_CHECK_RUNNING = 1,
    ONLINE_SKINS_CHECK_REACHABLE = 2,
    ONLINE_SKINS_CHECK_UNREACHABLE = 3,
    ONLINE_SKINS_CHECK_CANCELLED = 4
};

// Returns the exact probe URL for a checked version, or NULL when unsupported.
const char *online_skins_probe_url(const char *version_id);

class OnlineSkinsChecker {
public:
    OnlineSkinsChecker();
    ~OnlineSkinsChecker();

    OnlineSkinsChecker(const OnlineSkinsChecker &) = delete;
    OnlineSkinsChecker &operator=(const OnlineSkinsChecker &) = delete;

    // Starts a probe for `version_id`. Returns false for unsupported versions,
    // an invalid/disallowed URL, an already-active worker or thread failure.
    // Never blocks on an active check.
    bool start(const char *version_id);

    // Non-blocking poll. Returns 1 while running, 2 once on a terminal
    // transition, 0 when idle or already reported.
    int tick();

    bool busy() const;
    OnlineSkinsCheckPhase phase() const;

    // Requests cooperative cancellation; an in-flight HTTP request still runs
    // until it returns, and its result is discarded as CANCELLED.
    void cancel();

    // Cancels and joins the worker, returning to IDLE. Owner thread only.
    void stop();

private:
    void worker_run(AsyncJob &job, uint64_t gen, const char *url);

    AsyncJob job_;
    mutable std::mutex mu_;
    OnlineSkinsCheckPhase phase_;
    bool event_pending_;
};
