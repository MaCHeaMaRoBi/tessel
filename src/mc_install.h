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
    INST_VIRTUAL,
    INST_VERIFY,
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
// verified by streaming SHA-1 + exact size and
// <data_root>/versions/<id>/.tessel-installed has been written atomically as
// the last install step.  A missing marker triggers a one-time legacy-layout
// migration: required files are verified by SHA-1 + exact size, then the marker
// is written.  A present-but-invalid marker is reported as corrupt and never
// trusted or automatically repaired.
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
// Full SHA-1 verification followed by atomic marker write only on success.
bool mc_install_verify_and_mark(const char *data_root, const char *version_id);

// Ensure one managed file exists with the expected size and SHA-1, downloading
// from url into path.part when needed (retrying once from scratch on a SHA-1
// mismatch). Used by the install worker and host tests.
bool mc_install_ensure_file(const char *path, const char *url, const char *sha1,
                            long long size);

// Virtual asset tree helpers (legacy asset indexes with "virtual": true).
// Paths are <data_root>/assets/virtual/<index_id>/<key>, sourced from the
// already-verified objects/<2>/<hash> files. Keys with traversal or unsafe
// characters are rejected; copies use atomic temp+rename.
bool mc_install_virtual_dir(const char *data_root, const char *index_id,
                            char *out, size_t out_sz);
bool mc_install_virtual_asset_path(const char *data_root, const char *index_id,
                                   const char *key, char *out, size_t out_sz);
bool mc_install_virtual_assets_materialize(const char *data_root,
                                           const char *index_id,
                                           const char *index_json,
                                           char *err, size_t err_sz);
bool mc_install_virtual_assets_verify(const char *data_root,
                                      const char *index_id,
                                      const char *index_json,
                                      char *err, size_t err_sz);

// Copies the materialized asset tree for a pre-1.6 map_to_resources index
// into <game_dir>/resources/<key>, preserving profile 0777/0666 permissions
// and verifying each target by size/SHA-1. Existing matching files are kept;
// missing/stale files are atomically replaced from the verified shared tree.
// Never follows symlinks or removes unrelated files.
bool mc_install_profile_resources_prepare(const char *data_root,
                                          const char *game_dir,
                                          const char *index_id,
                                          const char *index_json,
                                          char *err, size_t err_sz);

// Background full verification ----------------------------------------------
// Marker-valid launches return immediately; the launcher schedules a full
// SHA-1 re-verification on an AsyncJob worker while it is idle. A failure
// removes the marker only if no install/marker update superseded the check and
// no install is active, then clears caches so the next Play repairs the install.
// Missing-marker legacy layouts are verified on the worker and marked only on
// pass. Corrupt markers are never trusted or repaired.
enum InstallVerifyPhase {
    INSTALL_VERIFY_IDLE = 0,
    INSTALL_VERIFY_RUNNING,
    INSTALL_VERIFY_PASSED,
    INSTALL_VERIFY_FAILED,
    INSTALL_VERIFY_CANCELLED,
};

struct InstallVerifyStatus {
    InstallVerifyPhase phase;
    int done;
    int total;
    char version_id[64];
    char message[256];
};

// Starts a background full verification. Returns 0 when started, -1 if invalid
// or another verify/install job is active.
int mc_install_verify_start(const char *data_root, const char *version_id);
// Polls the worker: 1 while active, 2 once on transition to done/failed/cancel,
// 0 idle or already reported.
int mc_install_verify_tick(void);
void mc_install_verify_snapshot(InstallVerifyStatus *out);
void mc_install_verify_cancel(void);
// Cooperative cancel + join; call before install/launch/teardown.
void mc_install_verify_stop(void);
bool mc_install_verify_running(void);
// True while a running background verification targets this version.
bool mc_install_verify_running_for(const char *version_id);
