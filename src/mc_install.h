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

// Polls the background install worker. Returns 1 while busy, 2 once on the
// transition to done/error, 0 when idle or already finished.
int install_tick(void);

bool install_busy(void);
// Copies a consistent status snapshot for the UI thread.
void install_snapshot(InstallStatus *out);

// Cooperative cancel / cancel-and-join hooks. install_stop() may block until an
// in-flight HTTP request completes; call before launching or tearing down.
void install_cancel(void);
void install_stop(void);

// Legacy UI-thread accessor (copies into a static snapshot).
const InstallStatus *install_status(void);

// Install completion marker ------------------------------------------------
// A version counts as installed only after all required files have been
// verified and <data_root>/versions/<id>/.tessel-installed has been written
// atomically as the last install step.  A missing marker triggers a one-time
// legacy-layout migration: required files are verified by existence + exact
// size, then the marker is written.  A present-but-invalid marker is reported
// as corrupt and never trusted or automatically repaired.
#define MC_INSTALL_MARKER_NAME ".tessel-installed"
enum McInstallMarkerState {
    MC_INSTALL_MARKER_MISSING = 0,
    MC_INSTALL_MARKER_VALID,
    MC_INSTALL_MARKER_CORRUPT,
};

McInstallMarkerState mc_install_marker_check(const char *data_root, const char *version_id);
bool mc_install_marker_write(const char *data_root, const char *version_id);
void mc_install_marker_remove(const char *data_root, const char *version_id);
bool mc_install_required_files_ok(const char *data_root, const char *version_id);
bool mc_install_version_installed(const char *data_root, const char *version_id);
