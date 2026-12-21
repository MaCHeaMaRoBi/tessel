#pragma once

#include <stddef.h>
#include "worlds.h"

// Background world manager operations. One AsyncJob at a time; workers never
// touch UI objects and publish via mutex-protected snapshots. Call tick() once
// per UI frame and stop() before launch/teardown.
enum WorldJobOp {
    WORLD_OP_NONE = 0,
    WORLD_OP_SCAN_WORLDS,
    WORLD_OP_SCAN_BACKUPS,
    WORLD_OP_BACKUP,
    WORLD_OP_RESTORE,
    WORLD_OP_DELETE,
};

enum WorldJobPhase {
    WORLD_JOB_IDLE = 0,
    WORLD_JOB_RUNNING,
    WORLD_JOB_DONE,
    WORLD_JOB_ERROR,
    WORLD_JOB_CANCELLED,
};

struct WorldJobStatus {
    WorldJobOp op;
    WorldJobPhase phase;
    long long done_bytes;
    long long total_bytes;
    long long done_files;
    long long total_files;
    char world_folder[WORLD_FOLDER_MAX];
    char backup_id[WORLD_BACKUP_ID_MAX];
    char message[256];
    int stage;
};

int world_manager_scan_worlds(const char *game_dir);
int world_manager_scan_backups(const char *backup_root, const char *world_folder);
int world_manager_backup(const char *game_dir, const char *world_folder,
                         const char *profile_name, const char *backup_root);
int world_manager_restore(const char *game_dir, const char *world_folder,
                          const char *profile_name, const char *backup_root,
                          const char *backup_id);
int world_manager_delete(const char *game_dir, const char *world_folder,
                         const char *profile_name, const char *backup_root);

// Returns 1 while busy, 2 once on completion/cancel (event), 0 idle.
int world_manager_tick(void);
bool world_manager_busy(void);
void world_manager_snapshot(WorldJobStatus *out);
bool world_manager_result_worlds(WorldList *out);
bool world_manager_result_backups(WorldBackupList *out);
void world_manager_cancel(void);
// Cooperative cancel + join; call before launch/teardown.
void world_manager_stop(void);
