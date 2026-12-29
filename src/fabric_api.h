#pragma once

#include <stddef.h>
#include "fabric_codec.h"

// Optional Fabric API install job for Fabric profiles. Fetches official Maven
// metadata, selects the highest Fabric API version matching the profile's
// exact "+<mc>" suffix, downloads the jar plus its .sha1 sidecar from
// maven.fabricmc.net only, verifies SHA-1, and atomically moves the verified
// jar into <profile_game_dir>/mods/. Runs on an AsyncJob worker; UI polls a
// snapshot. Never deletes user-supplied jars and never installs unverified data.
enum FabricApiPhase {
    FAB_API_IDLE = 0,
    FAB_API_METADATA,
    FAB_API_CHECKSUM,
    FAB_API_DOWNLOAD,
    FAB_API_INSTALLING,
    FAB_API_DONE,
    FAB_API_ERROR,
};

// True while the download/setup phases may be cancelled. Once the final jar
// install (FAB_API_INSTALLING) starts, cancellation is not offered or accepted.
static inline bool fabric_api_phase_cancellable(FabricApiPhase phase) {
    return phase == FAB_API_METADATA || phase == FAB_API_CHECKSUM ||
           phase == FAB_API_DOWNLOAD;
}

struct FabricApiStatus {
    FabricApiPhase phase;
    char mc_version[64];
    char profile_name[64];
    char version[FABRIC_API_VERSION_MAX];
    char message[256];
};

// Starts the Fabric API worker for a Fabric profile. profile_name is used to
// resolve <profile_game_dir>/mods. Returns 0 on success, -1 with err on failure.
int fabric_api_begin(const char *mc_version, const char *profile_name,
                     char *err, size_t err_sz);

// Polls the worker (UI thread). Returns 1 while busy, 2 once on the transition
// to done/error, 0 when idle or already reported.
int fabric_api_tick(void);
bool fabric_api_busy(void);
void fabric_api_snapshot(FabricApiStatus *out);
void fabric_api_cancel(void);
void fabric_api_stop(void);
