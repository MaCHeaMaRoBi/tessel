#pragma once

#include <stddef.h>
#include "fabric_codec.h"

// Fabric Loader install job: fetch Fabric Meta loader list + profile JSON and
// verify/download Fabric libraries from official Fabric/Mojang servers only.
// Runs on an AsyncJob worker; UI polls a snapshot. No mods are downloaded or
// bundled; the profile's mods folder is created for user-supplied mods.
enum FabricPhase {
    FAB_IDLE = 0,
    FAB_LOADER,
    FAB_PROFILE,
    FAB_LIBS,
    FAB_INSTALLING,
    FAB_DONE,
    FAB_ERROR,
};

// Only the download/setup phases may be cancelled. Once FAB_INSTALLING starts
// (moving verified staged files into place), cancellation is not offered or
// accepted and the install completes.
static inline bool fabric_phase_cancellable(FabricPhase phase) {
    return phase == FAB_LOADER || phase == FAB_PROFILE || phase == FAB_LIBS;
}

struct FabricStatus {
    FabricPhase phase;
    int done;
    int total;
    char mc_version[64];
    char profile_name[64];
    char loader_version[32];
    char message[256];
};

// Starts the Fabric install worker for mc_version. profile_name is used only
// to create <profile_game_dir>/mods. Returns 0 on success, -1 with err on
// failure.
int fabric_begin(const char *mc_version, const char *profile_name,
                 char *err, size_t err_sz);

// Polls the worker (UI thread). Returns 1 while busy, 2 once on the transition
// to done/error, 0 when idle or already reported.
int fabric_tick(void);
bool fabric_busy(void);
void fabric_snapshot(FabricStatus *out);
void fabric_cancel(void);
void fabric_stop(void);

// Loads and validates /data/tessel/fabric/<mc>/<loader>/profile.json.
bool fabric_load_profile(const char *mc_version, const char *loader,
                         FabricProfile *out, char *err, size_t err_sz);

// Resolves a Maven-relative library path under /data/tessel/fabric/<mc>/<loader>/libs/.
bool fabric_library_full_path(const char *mc_version, const char *loader,
                              const char *rel_path, char *out, size_t out_sz);

// True when the profile JSON parses for mc_version and every listed library is
// present (and matches its listed size when provided).
bool fabric_profile_ready(const char *mc_version, const char *loader,
                          char *err, size_t err_sz);
