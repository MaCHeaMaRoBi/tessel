#pragma once

#include "mc_version.h"

// Background install job for one Minecraft version: libraries, asset index,
// assets and log config, each SHA-1/size verified. Advance with install_tick()
// once per rendered frame.
enum InstallPhase {
    INST_IDLE = 0,
    INST_INDEX,
    INST_LOG_CONFIG,
    INST_LIBRARIES,
    INST_ASSETS,
    INST_DONE,
    INST_ERROR,
};

struct InstallStatus {
    InstallPhase phase;
    int done;
    int total;
    char version_id[64];
    char message[256];
};

// Loads the already-downloaded version JSON from /data/tessel/versions/<id>/
// and prepares the job. Returns 0 on success; on failure sets INST_ERROR.
int install_begin(const McVersion *v);

// Advances one file per call. Returns 1 while busy, 2 on the call that
// transitions to done/error, 0 when idle or already finished.
int install_tick(void);

bool install_busy(void);
const InstallStatus *install_status(void);
