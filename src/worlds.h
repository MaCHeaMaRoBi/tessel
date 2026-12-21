#pragma once

#include <stddef.h>
#include "world_level.h"

// World listing, backup/restore/delete core helpers (host-testable; no UI).
#define MAX_WORLDS 64
#define WORLD_FOLDER_MAX 128
#define WORLD_NAME_MAX 128
#define MAX_WORLD_BACKUPS 64
#define WORLD_BACKUP_ID_MAX 32
#define WORLD_BACKUP_RESERVE_BYTES (64LL * 1024 * 1024)
#define WORLD_BACKUP_MANIFEST_MAX 4096
#define WORLD_BACKUP_PROFILE_MAX 96

struct WorldEntry {
    char folder[WORLD_FOLDER_MAX];
    char display_name[WORLD_NAME_MAX];
    long long size_bytes;
    long long last_played_ms; // 0 = unknown
    long long file_count;
};

struct WorldList {
    int count;
    WorldEntry items[MAX_WORLDS];
};

struct WorldBackup {
    char id[WORLD_BACKUP_ID_MAX];
    char world_folder[WORLD_FOLDER_MAX];
    char profile[WORLD_BACKUP_PROFILE_MAX];
    char display_name[WORLD_NAME_MAX];
    long long created_unix;
    long long size_bytes;
};

struct WorldBackupList {
    int count;
    WorldBackup items[MAX_WORLD_BACKUPS];
};

struct WorldProgress {
    long long done_bytes;
    long long total_bytes;
    long long done_files;
    long long total_files;
};

enum WorldFreeSpaceResult {
    WORLD_SPACE_OK = 0,
    WORLD_SPACE_INSUFFICIENT,
    WORLD_SPACE_UNKNOWN,
};

typedef bool (*WorldFreeSpaceFn)(const char *path, long long *out);
typedef void (*WorldProgressFn)(void *ctx, const WorldProgress *progress);
typedef bool (*WorldCancelFn)(void *ctx); // true = cancel requested

bool worlds_valid_folder_name(const char *name);
bool worlds_valid_backup_id(const char *id);
bool worlds_saves_dir(const char *game_dir, char *out, size_t out_sz);
bool worlds_world_dir(const char *game_dir, const char *folder, char *out,
                      size_t out_sz);
bool worlds_backup_root_default(char *out, size_t out_sz);
bool worlds_backup_dir(const char *backup_root, const char *id, char *out,
                       size_t out_sz);

void worlds_manifest_encode(const char *in, char *out, size_t out_sz);
bool worlds_manifest_decode(const char *in, char *out, size_t out_sz);
bool worlds_format_utc_timestamp(long long unix_seconds, char *out, size_t out_sz);
void worlds_format_utc_datetime(long long unix_seconds, char *out, size_t out_sz);

// Lists direct child world directories under <game_dir>/saves, parses level.dat
// metadata, measures sizes with seek-based helpers and sorts newest first.
// Returns number of entries stored in out (0 for missing/empty/bad args).
int worlds_list(const char *game_dir, WorldList *out);

// Lists valid timestamped backups for `world_folder` under `backup_root`.
int worlds_list_backups(const char *backup_root, const char *world_folder,
                        WorldBackupList *out);

// Preflight check: need_bytes + reserve <= free. Unknown free space returns
// WORLD_SPACE_UNKNOWN so callers can warn but still use ENOSPC-safe staging.
WorldFreeSpaceResult worlds_backup_preflight(const char *backup_root,
                                             long long need_bytes,
                                             WorldFreeSpaceFn space_fn,
                                             long long *free_out);

// Creates a timestamped backup under backup_root/<backup_id>/{world,manifest.txt}.
// disk_free_fn may be NULL (treated as unknown space). Progress/cancel callbacks
// may be NULL. On failure/cancel no final backup directory is left behind.
bool worlds_backup_create(const char *game_dir, const char *world_folder,
                          const char *profile_name, const char *backup_root,
                          long long now_unix, WorldFreeSpaceFn space_fn,
                          char *backup_id_out, size_t id_sz,
                          char *err, size_t err_sz,
                          WorldProgressFn progress, void *progress_ctx,
                          WorldCancelFn cancelled, void *cancel_ctx);

// Restores backup_root/<backup_id>/world into <game_dir>/saves/<world_folder>
// using a staged copy and folder swap. Existing data is restored on failure.
bool worlds_backup_restore(const char *game_dir, const char *world_folder,
                           const char *backup_root, const char *backup_id,
                           WorldFreeSpaceFn space_fn,
                           char *err, size_t err_sz,
                           WorldProgressFn progress, void *progress_ctx,
                           WorldCancelFn cancelled, void *cancel_ctx);

// Recursively deletes <game_dir>/saves/<world_folder> without following
// symlinks. Caller must confirm first; backups are never touched.
bool worlds_delete(const char *game_dir, const char *world_folder,
                   char *err, size_t err_sz,
                   WorldProgressFn progress, void *progress_ctx,
                   WorldCancelFn cancelled, void *cancel_ctx);
