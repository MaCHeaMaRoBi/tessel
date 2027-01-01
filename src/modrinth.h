#pragma once

#include <stddef.h>

#include "modrinth_codec.h"

// Background Modrinth browser worker for Tessel.
//
// All network requests (api.modrinth.com/cdn.modrinth.com only), SHA-512/SHA-1
// verification, atomic installs and manifest/removal file operations run on one
// AsyncJob worker with heap-allocated buffers (small PS4 worker stacks). The UI
// polls snapshots and never blocks; cancel is cooperative between requests,
// files and hash chunks. No tokens/account data/client ID are ever sent.

#define MODRINTH_UI_PROFILE_MAX 64
#define MODRINTH_UI_MC_MAX 64
#define MODRINTH_UI_MAX_RESULTS MODRINTH_MAX_SEARCH_HITS
#define MODRINTH_UI_MAX_VERSIONS MODRINTH_MAX_VERSIONS
#define MODRINTH_UI_MAX_INSTALLED 64
#define MODRINTH_UI_MESSAGE_MAX 256
#define MODRINTH_UI_WARNINGS 5

enum ModrinthPhase {
    MODRINTH_PHASE_IDLE = 0,
    MODRINTH_PHASE_REFRESHING,
    MODRINTH_PHASE_REFRESHED,
    MODRINTH_PHASE_SEARCHING,
    MODRINTH_PHASE_RESULTS,
    MODRINTH_PHASE_LOADING_VERSIONS,
    MODRINTH_PHASE_VERSIONS_READY,
    MODRINTH_PHASE_RESOLVING,
    MODRINTH_PHASE_DOWNLOADING,
    MODRINTH_PHASE_VERIFYING,
    MODRINTH_PHASE_COMMITTING,
    MODRINTH_PHASE_CONFIRM_REPLACE,
    MODRINTH_PHASE_INSTALLED,
    MODRINTH_PHASE_REMOVING,
    MODRINTH_PHASE_REMOVED,
    MODRINTH_PHASE_ERROR,
    MODRINTH_PHASE_CANCELLED,
};

struct ModrinthUiResult {
    char project_id[32];
    char slug[64];
    char title[128];
    char description[192];
    char project_type[16];
    unsigned long long downloads;
};

struct ModrinthUiVersion {
    char version_id[32];
    char version_number[64];
    char version_type[16];
    char date_published[40];
    char filename[192];
    long long size;
};

struct ModrinthUiInstalled {
    char type[16];
    char project_id[32];
    char title[128];
    char version_number[64];
    char filename[192];
    char relative_path[300];
};

struct ModrinthSnapshot {
    ModrinthPhase phase;
    ModrinthProjectType filter;
    bool sodium_iris; // true when the last operation is the pinned one-tap
    char profile_name[MODRINTH_UI_PROFILE_MAX];
    char mc_version[MODRINTH_UI_MC_MAX];
    bool is_fabric;
    char query[MODRINTH_MAX_QUERY + 1];
    char project_id[32];
    char project_slug[64];
    char project_title[128];
    char version_id[32];
    char version_number[64];
    char message[MODRINTH_UI_MESSAGE_MAX];
    char warnings[MODRINTH_UI_WARNINGS][MODRINTH_WARNING_LEN];
    int warning_count;
    int files_done;
    int files_total;
    unsigned long long bytes_done;
    unsigned long long bytes_total;
    ModrinthUiResult results[MODRINTH_UI_MAX_RESULTS];
    int result_count;
    ModrinthUiVersion versions[MODRINTH_UI_MAX_VERSIONS];
    int version_count;
    ModrinthUiInstalled installed[MODRINTH_UI_MAX_INSTALLED];
    int installed_count;
};

// All *_begin functions return 0 when the worker started, -1 with err set
// otherwise. Only one Modrinth worker runs at a time; existing worker jobs
// (install/download/Fabric/update) are not started concurrently by the UI.
int modrinth_refresh_begin(const char *profile_name, const char *mc_version,
                           bool is_fabric, ModrinthProjectType filter,
                           char *err, size_t err_sz);
int modrinth_search_begin(ModrinthProjectType filter, const char *profile_name,
                          const char *mc_version, bool is_fabric,
                          const char *query, char *err, size_t err_sz);
int modrinth_versions_begin(const char *project_id, const char *slug,
                            const char *title, ModrinthProjectType filter,
                            const char *profile_name, const char *mc_version,
                            bool is_fabric, char *err, size_t err_sz);
int modrinth_install_begin(const char *project_id, const char *slug,
                           const char *title, const char *version_id,
                           ModrinthProjectType filter,
                           const char *profile_name, const char *mc_version,
                           bool is_fabric, char *err, size_t err_sz);
int modrinth_remove_begin(const char *profile_name, const char *mc_version,
                          bool is_fabric, const char *relative_path,
                          char *err, size_t err_sz);
// Pinned one-tap Fabric API + Sodium + Iris install for a supported OpenGL
// Minecraft version on a Fabric profile. Rejects unsupported versions (Vulkan
// backend or no pinned build) and non-Fabric profiles before starting. Uses
// the same worker, allowlist, rate limiting, verification, manifest and
// progress/cancel snapshot as modrinth_install_begin.
int modrinth_sodium_iris_begin(const char *profile_name, const char *mc_version,
                               bool is_fabric, char *err, size_t err_sz);

// True while the current phase may still be cancelled. Once the final
// verified-file install (COMMITTING) starts, cancellation is not offered or
// accepted; the commit completes atomically with respect to cancel.
// After a normal install reports MODRINTH_PHASE_CONFIRM_REPLACE, confirms
// replacing the named Tessel-installed files with the required newer version.
// User-added files are never offered for replacement.
int modrinth_confirm_replace_begin(char *err, size_t err_sz);
void modrinth_dismiss_replace_prompt(void);

bool modrinth_phase_cancellable(ModrinthPhase phase);

// Non-blocking poll: 0 idle, 1 busy, 2 once on terminal transition.
int modrinth_tick(void);
bool modrinth_busy(void);
void modrinth_snapshot(ModrinthSnapshot *out);
// Requests cancellation only during a cancellable phase. Returns true when the
// request was accepted.
bool modrinth_cancel(void);
// Cancels and joins the worker. Call on the UI thread before launch/teardown.
void modrinth_stop(void);
